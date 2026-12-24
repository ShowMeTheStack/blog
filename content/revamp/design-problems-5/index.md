---
title: "Design 5: Array with Snapshots and Bank System Simulation"
slug: "design-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two design problems on an array behind an interface. A snapshot array stores only the writes and answers old reads with a binary search, and a bank keeps a plain array of balances and checks every condition before it changes anything."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 71
teaches: [lc1146-snapshot-array, lc2043-simple-bank-system]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing, design-problems-4]
merged_from: []
---

A design problem asks for a small data structure with a few operations, and the work is to decide what the structure stores. The recipe from the earlier design chapters still applies: list the operations, find the one that is called most often, choose the layout that makes it cheap, and state the cost of every operation. [Design 3](/design-problems-3) stored every version of a value with its time and answered a query with a binary search, and [Design 4](/design-problems-4) built a queue and a history on top of a fixed array. Both problems in this chapter hide an array behind an interface, and the question in each is what that array should hold.

The first problem takes snapshots of an array. Copying the whole array at every snapshot is correct and wasteful, so the structure stores only what changed and finds old values with the [same binary search for the last entry not after a given point](/binary-search#lower-upper) that Design 3 used. The second problem simulates a small bank. One array of balances is enough, and the difficulty is to check everything before changing anything.

## Snapshots of an array {#lc1146}

Practise it on LeetCode: 1146. Snapshot Array.

An array of length $n$ starts with every element equal to 0. It supports three operations. `set(i, v)` writes the value `v` at index `i`. `snap()` freezes the current contents of the whole array and returns a snapshot id: 0 for the first snapshot, then 1, 2 and so on. `get(i, id)` returns the value that index `i` had when snapshot `id` was taken. Later calls to `set` never change what an old snapshot shows.

Our example uses an array of length 3. The calls are `set(0, 5)`, `snap()`, `set(0, 6)`, `snap()` and `set(1, 7)`. The two snapshots get the ids 0 and 1. Then `get(0, 0)` is 5, because index 0 held 5 when snapshot 0 was taken. `get(0, 1)` is 6. `get(1, 0)` is 0, because index 1 was written only after snapshot 0. Next come `set(0, 8)`, `set(0, 9)` and `snap()`, which returns 2. Now `get(0, 2)` is 9, since the second write overrides the first one before the snapshot. `get(1, 2)` is 7, and `get(2, 1)` is 0, because index 2 is never written at all. An old query such as `get(0, 1)` still returns 6.

The array can have up to 50000 elements and the calls can number up to 50000 in total.

### Brute force {#lc1146-brute}

The direct design keeps the live array. Each `snap()` allocates a new array of length $n$, copies all $n$ values into it and remembers it under the new snapshot id. Then `get(i, id)` reads `copy[id][i]` in constant time.

A snapshot costs $O(n)$ time and $O(n)$ new memory. With $n = 50000$ and 50000 snapshots, the copies hold $50000 \times 50000 = 2.5$ billion integers, which is 10 GB at 4 bytes each. Most of those numbers are repeated copies of values that did not change between two snapshots, and that repetition is what a better design removes.

<details><summary>Brute force program</summary>

```c title="snap_array_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXSNAP 1024

/* Brute force: every snapshot copies the whole
   array. Cost len per snap, len * snaps memory. */
typedef struct {
    int *cur;             /* the live array */
    int *copy[MAXSNAP];   /* copy[k] = array at snap k */
    int len, snaps;
} SnapB;

void snapb_init(SnapB *s, int len)
{
    int i;
    s->cur = (int *)malloc((size_t)len * sizeof(int));
    if (s->cur == NULL) exit(1);
    for (i = 0; i < len; i++)
        s->cur[i] = 0;
    s->len = len;
    s->snaps = 0;
}

void snapb_set(SnapB *s, int i, int v)
{
    s->cur[i] = v;
}

int snapb_take(SnapB *s)
{
    int i, *c = (int *)malloc((size_t)s->len * sizeof(int));
    if (c == NULL) exit(1);
    for (i = 0; i < s->len; i++)
        c[i] = s->cur[i];
    s->copy[s->snaps] = c;
    s->snaps++;
    return s->snaps - 1;
}

int snapb_get(const SnapB *s, int i, int sid)
{
    return s->copy[sid][i];
}

void snapb_free(SnapB *s)
{
    int k;
    for (k = 0; k < s->snaps; k++)
        free(s->copy[k]);
    free(s->cur);
}

int main(void)
{
    SnapB s;
    snapb_init(&s, 3);
    snapb_set(&s, 0, 5);
    printf("snap -> %d\n", snapb_take(&s));
    snapb_set(&s, 0, 6);
    printf("snap -> %d\n", snapb_take(&s));
    snapb_set(&s, 1, 7);
    printf("get(0, 0) -> %d\n", snapb_get(&s, 0, 0));
    printf("get(0, 1) -> %d\n", snapb_get(&s, 0, 1));
    printf("get(1, 0) -> %d\n", snapb_get(&s, 1, 0));
    snapb_set(&s, 0, 8);
    snapb_set(&s, 0, 9);
    printf("snap -> %d\n", snapb_take(&s));
    printf("get(0, 2) -> %d\n", snapb_get(&s, 0, 2));
    printf("get(1, 2) -> %d\n", snapb_get(&s, 1, 2));
    printf("get(2, 1) -> %d\n", snapb_get(&s, 2, 1));
    printf("get(0, 1) -> %d\n", snapb_get(&s, 0, 1));
    snapb_free(&s);
    return 0;
}
```

```text output-of="snap_array_brute.c"
snap -> 0
snap -> 1
get(0, 0) -> 5
get(0, 1) -> 6
get(1, 0) -> 0
snap -> 2
get(0, 2) -> 9
get(1, 2) -> 7
get(2, 1) -> 0
get(0, 1) -> 6
```

</details>

### The key observation {#lc1146-idea}

Only an index that has been written needs to remember anything. Index 2 in our example was never written, so every `get(2, id)` is 0, and storing a column of zeros for it in every snapshot would be wasted space.

For each index we therefore keep a short list of pairs (snapshot id, value), one pair for every snapshot in which the index received a write. A `set` appends a pair to the list of its index, and the pair carries the id of the snapshot that is still open, which is the current value of the counter `snaps`. Because the counter only grows, each list has increasing ids. The call `snap()` copies nothing; it increases the counter and returns the old value.

To answer `get(i, id)`, we want the value of index `i` as it was when snapshot `id` was taken. That is the value of the last write made in snapshot `id` or before it, which is the last pair in the list of `i` with an id at most `id`. If the list has no such pair, the index was not written yet and the answer is 0. The ids are sorted, so this is the search from Design 3, the newest entry not newer than the asked time, and a binary search finds it in $O(\log k)$ steps for a list of $k$ pairs.

One more detail keeps the lists short. When an index is written twice before the next `snap()`, the second write replaces the value in the last pair, because that pair already has the current id. Only the final value of each snapshot matters.

### The solution in C {#lc1146-code}

The data is two structs. `Hist` holds the two arrays `id` and `val` of one index, with the number of pairs `n` and the capacity `cap`. `SnapArr` holds one `Hist` per index, the length of the array and the counter `snaps`. The full program is below, and its pieces work as follows.

`snap_init` allocates the `Hist` structs and gives each an empty list, and `snap_take` increases `snaps` and returns the previous value. The two functions that carry the idea are `snap_set` and `snap_get`. The full program is below.

`snap_set` first looks at the last pair of the list. If it exists and carries the current id, `snap_set` overwrites its value and returns. Otherwise it appends a pair. When the list is full, `cap` is doubled from 2 with `realloc`, the usual [growth rule of dynamic arrays](/dynamic-arrays-and-amortized-analysis#growth-factor), so the copying adds a constant amount of work to each append on average. The new pair gets the id `s->snaps`.

```c id="lc1146-core"
/* set index i to v in the current snapshot */
void snap_set(SnapArr *s, int i, int v)
{
    Hist *h = &s->h[i];
    if (h->n > 0 &&
        h->id[h->n - 1] == s->snaps) {
        h->val[h->n - 1] = v;     /* overwrite */
        return;
    }
    if (h->n == h->cap) {         /* grow */
        h->cap = h->cap ? 2 * h->cap : 2;
        h->id = (int *)realloc(h->id,
            (size_t)h->cap * sizeof(int));
        h->val = (int *)realloc(h->val,
            (size_t)h->cap * sizeof(int));
        if (h->id == NULL || h->val == NULL)
            exit(1);
    }
    h->id[h->n] = s->snaps;
    h->val[h->n] = v;
    h->n++;
}
```

`snap_get` is the binary search. It keeps the position `ans` of the best pair found so far, starting at -1. When `id[mid] <= sid`, the pair at `mid` is a candidate, so `ans` is set to `mid` and the search continues to the right to look for a later one. Otherwise the pair is too new and the search goes left. When the range is empty, `ans` is the last pair with an id at most `sid`, or -1 if there is none, and the function returns 0 for -1.

```c id="lc1146-core2"
/* the value of index i in snapshot sid: the
   last pair with id <= sid, or 0 if none */
int snap_get(const SnapArr *s, int i,
             int sid)
{
    const Hist *h = &s->h[i];
    int lo = 0, hi = h->n - 1, mid, ans = -1;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (h->id[mid] <= sid) {
            ans = mid;
            lo = mid + 1;
        } else
            hi = mid - 1;
    }
    return ans < 0 ? 0 : h->val[ans];
}
```

<details><summary>Full program</summary>

```c title="snap_array.c"
#include <stdio.h>
#include <stdlib.h>

/* One index remembers only the snapshots in
   which it was written: pairs (snap id, value)
   with the ids increasing. */
typedef struct {
    int *id, *val;
    int n, cap;
} Hist;

typedef struct {
    Hist *h;      /* one history per index */
    int len;      /* array length */
    int snaps;    /* snapshots taken so far */
} SnapArr;

void snap_init(SnapArr *s, int len)
{
    int i;
    s->h = (Hist *)malloc(
        (size_t)len * sizeof(Hist));
    if (s->h == NULL) exit(1);
    for (i = 0; i < len; i++) {
        s->h[i].id = NULL;
        s->h[i].val = NULL;
        s->h[i].n = 0;
        s->h[i].cap = 0;
    }
    s->len = len;
    s->snaps = 0;
}

/* set index i to v in the current snapshot */
void snap_set(SnapArr *s, int i, int v)
{
    Hist *h = &s->h[i];
    if (h->n > 0 &&
        h->id[h->n - 1] == s->snaps) {
        h->val[h->n - 1] = v;     /* overwrite */
        return;
    }
    if (h->n == h->cap) {         /* grow */
        h->cap = h->cap ? 2 * h->cap : 2;
        h->id = (int *)realloc(h->id,
            (size_t)h->cap * sizeof(int));
        h->val = (int *)realloc(h->val,
            (size_t)h->cap * sizeof(int));
        if (h->id == NULL || h->val == NULL)
            exit(1);
    }
    h->id[h->n] = s->snaps;
    h->val[h->n] = v;
    h->n++;
}

/* take a snapshot; returns its id 0, 1, 2 ... */
int snap_take(SnapArr *s)
{
    s->snaps++;
    return s->snaps - 1;
}

/* the value of index i in snapshot sid: the
   last pair with id <= sid, or 0 if none */
int snap_get(const SnapArr *s, int i,
             int sid)
{
    const Hist *h = &s->h[i];
    int lo = 0, hi = h->n - 1, mid, ans = -1;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (h->id[mid] <= sid) {
            ans = mid;
            lo = mid + 1;
        } else
            hi = mid - 1;
    }
    return ans < 0 ? 0 : h->val[ans];
}

void snap_free(SnapArr *s)
{
    int i;
    for (i = 0; i < s->len; i++) {
        free(s->h[i].id);
        free(s->h[i].val);
    }
    free(s->h);
}

int main(void)
{
    SnapArr s;
    snap_init(&s, 3);
    snap_set(&s, 0, 5);
    printf("snap -> %d\n", snap_take(&s));
    snap_set(&s, 0, 6);
    printf("snap -> %d\n", snap_take(&s));
    snap_set(&s, 1, 7);
    printf("get(0, 0) -> %d\n", snap_get(&s, 0, 0));
    printf("get(0, 1) -> %d\n", snap_get(&s, 0, 1));
    printf("get(1, 0) -> %d\n", snap_get(&s, 1, 0));
    snap_set(&s, 0, 8);
    snap_set(&s, 0, 9);
    printf("snap -> %d\n", snap_take(&s));
    printf("get(0, 2) -> %d\n", snap_get(&s, 0, 2));
    printf("get(1, 2) -> %d\n", snap_get(&s, 1, 2));
    printf("get(2, 1) -> %d\n", snap_get(&s, 2, 1));
    printf("get(0, 1) -> %d\n", snap_get(&s, 0, 1));
    snap_free(&s);
    return 0;
}
```

</details>

```text id="lc1146-out" output-of="snap_array.c"
snap -> 0
snap -> 1
get(0, 0) -> 5
get(0, 1) -> 6
get(1, 0) -> 0
snap -> 2
get(0, 2) -> 9
get(1, 2) -> 7
get(2, 1) -> 0
get(0, 1) -> 6
```

<SeeLink src="verify/see/snap_array.c" output="lc1146-out" label="Step through this in See" />

### Trace on our example {#lc1146-trace}

The trace shows every list after each call and every step of the binary searches.

After `snap_init(3)` the three lists are empty. `set(0, 5)` appends the pair 0:5 to the list of index 0, since `snaps` is 0. `snap()` returns 0 and moves `snaps` to 1. `set(0, 6)` appends 1:6, and the next `snap()` returns 1 and moves `snaps` to 2. `set(1, 7)` goes into the list of index 1 as the pair 2:7. It carries the id 2 because snapshot 2 is the one still open, and snapshots 0 and 1 are closed.

Now the queries. For `get(0, 0)` the list of index 0 is 0:5, 1:6, so `lo` is 0 and `hi` is 1. The middle is 0 and its id 0 is at most 0, so `ans` becomes 0 and `lo` moves to 1. The middle is 1 and its id 1 is not at most 0, so `hi` becomes 0 and the loop ends. The answer is the value at position 0, which is 5. For `get(0, 1)` the same two steps both succeed: `ans` becomes 0 and then 1, the range empties, and the value is 6. For `get(1, 0)` the list of index 1 has the single pair 2:7. Its id 2 is larger than 0, so `hi` becomes -1, `ans` stays -1 and the answer is 0.

Then `set(0, 8)` appends 2:8, and `set(0, 9)` finds that the last pair already has the id 2, which equals `snaps`. It overwrites the value, so the list is 0:5, 1:6, 2:9, and `snap()` returns 2. For `get(0, 2)`, the range is 0 to 2 and the first middle is 1. Its id 1 is at most 2, so `ans` is 1 and `lo` is 2. The middle 2 has the id 2, which is also at most 2, so `ans` is 2 and the answer is 9. For `get(1, 2)` the single pair 2:7 passes the test and the answer is 7. For `get(2, 1)` the list is empty, the range is empty from the start and the answer is 0. The last call, `get(0, 1)`, repeats the earlier query on the longer list. The middle 1 passes the test, the middle 2 fails it because 2 is larger than 1, and the answer is the pair at position 1, which is 6. The old snapshot is unaffected by the later writes.

<details><summary>Trace of the run</summary>

```text id="lc1146-trace" output-of="snap_array_trace.c"
snap_init(3): 3 empty histories, snaps=0
  snaps=0  h[0]: (empty)  h[1]: (empty)  h[2]: (empty)
set(0, 5): append pair 0:5 to h[0]
  snaps=0  h[0]: 0:5  h[1]: (empty)  h[2]: (empty)
snap(): returns 0, snaps -> 1
  snaps=1  h[0]: 0:5  h[1]: (empty)  h[2]: (empty)
set(0, 6): append pair 1:6 to h[0]
  snaps=1  h[0]: 0:5 1:6  h[1]: (empty)  h[2]: (empty)
snap(): returns 1, snaps -> 2
  snaps=2  h[0]: 0:5 1:6  h[1]: (empty)  h[2]: (empty)
set(1, 7): append pair 2:7 to h[1]
  snaps=2  h[0]: 0:5 1:6  h[1]: 2:7  h[2]: (empty)
get(0, 0): search h[0] for the last id <= 0: lo=0 hi=1
  mid=0 id[mid]=0 <= 0 yes -> ans=0 lo=1
  mid=1 id[mid]=1 <= 0 no -> hi=0
  stop: ans=0, val[0]=5 -> 5
get(0, 1): search h[0] for the last id <= 1: lo=0 hi=1
  mid=0 id[mid]=0 <= 1 yes -> ans=0 lo=1
  mid=1 id[mid]=1 <= 1 yes -> ans=1 lo=2
  stop: ans=1, val[1]=6 -> 6
get(1, 0): search h[1] for the last id <= 0: lo=0 hi=0
  mid=0 id[mid]=2 <= 0 no -> hi=-1
  no pair: value 0 -> 0
set(0, 8): append pair 2:8 to h[0]
  snaps=2  h[0]: 0:5 1:6 2:8  h[1]: 2:7  h[2]: (empty)
set(0, 9): last pair of h[0] has id 2 == snaps, overwrite its value
  snaps=2  h[0]: 0:5 1:6 2:9  h[1]: 2:7  h[2]: (empty)
snap(): returns 2, snaps -> 3
  snaps=3  h[0]: 0:5 1:6 2:9  h[1]: 2:7  h[2]: (empty)
get(0, 2): search h[0] for the last id <= 2: lo=0 hi=2
  mid=1 id[mid]=1 <= 2 yes -> ans=1 lo=2
  mid=2 id[mid]=2 <= 2 yes -> ans=2 lo=3
  stop: ans=2, val[2]=9 -> 9
get(1, 2): search h[1] for the last id <= 2: lo=0 hi=0
  mid=0 id[mid]=2 <= 2 yes -> ans=0 lo=1
  stop: ans=0, val[0]=7 -> 7
get(2, 1): search h[2] for the last id <= 1: lo=0 hi=-1
  no pair: value 0 -> 0
get(0, 1): search h[0] for the last id <= 1: lo=0 hi=2
  mid=1 id[mid]=1 <= 1 yes -> ans=1 lo=2
  mid=2 id[mid]=2 <= 1 no -> hi=1
  stop: ans=1, val[1]=6 -> 6
```

</details>

### Cost and edge cases {#lc1146-cost}

A `set` looks at the last pair and either overwrites it or appends. The append costs $O(1)$ amortised because the list doubles when it is full. A `snap` changes one counter and costs $O(1)$. A `get` runs a binary search over the list of one index. If the list has $k$ pairs, each round keeps at most half of the candidates, so the loop runs at most $\lfloor \log_2 k \rfloor + 1$ times. In our example the longest list has 3 pairs, which gives at most 2 rounds, and the trace shows exactly that. A list of 500 pairs needs at most 9 rounds, and since $k$ never exceeds the number of calls to `set`, a `get` costs $O(\log q)$ for $q$ calls.

The memory is one `Hist` per index plus one pair for each `set` that opens a new entry, so $O(n + q)$ in total. For the limits above that is far below the 10 GB of the brute force, because a snapshot costs nothing and only writes are stored.

Edge cases:

- An index that is never written has an empty list, and every `get` on it returns 0.
- A `get` for a snapshot older than the first write of an index finds no pair with a small enough id and returns 0.
- Several `snap()` calls in a row, with no writes between them, add no pairs at all.
- Writing the value 0 still stores a pair. It is a real write that can hide an earlier value in later snapshots.
- Writing the same value again is also stored, which costs a little space and does no harm.
- A `get` for a snapshot id larger than any stored id returns the last value of the index.

> [!NOTE] Interview corner
> **What to say aloud.** "Copying the array at every snapshot costs $n$ per snapshot, so I store only the writes. Each index keeps a list of pairs of snapshot id and value in increasing id order. `snap` increases a counter. `get` runs a binary search for the last pair whose id is at most the asked id, and answers 0 if there is none. A repeated write in one snapshot overwrites the last pair."
>
> **Usual follow-ups.** Why the lists are sorted: the counter only grows, so appending keeps the order. How to save memory when most indices are never written: allocate the lists lazily, or keep the lists in a hash table keyed by the index. What changes if values can be read for a snapshot that is still open: `get` with the current counter would have to be allowed, and the search stays the same. How to delete old snapshots: drop the leading pairs of each list that no remaining snapshot can reach, keeping the last pair before the oldest kept id.
>
> **Classic mistakes.** Using the strict test `id[mid] < sid`, which misses a write made in snapshot `sid` itself. Returning the first pair at least `sid` instead of the last pair at most `sid`. Appending a second pair when the id is already current, which leaves two pairs with one id. Using the id `snaps - 1` for new writes, which files them under a snapshot that is already closed. Forgetting that an unwritten index answers 0.

<Quiz id="q1" />

<Quiz id="q2" />

## A small bank {#lc2043}

Practise it on LeetCode: 2043. Simple Bank System.

A bank has $n$ accounts numbered from 1 to $n$, each with a starting balance. It supports three operations, and each one returns 1 when it was carried out and 0 when it was refused. `transfer(from, to, money)` moves money from one account to another. `deposit(acc, money)` adds money to an account. `withdraw(acc, money)` takes money out of an account. An operation is refused when an account number is outside 1 to $n$, and a transfer or withdrawal is also refused when the paying account holds less than the amount. A refused operation changes nothing.

Our example has three accounts with the balances 100, 50 and 0. The calls and their results are as follows. `withdraw(3, 10)` returns 0 because account 3 holds 0. `transfer(1, 2, 30)` returns 1 and the balances become 70, 80 and 0. `deposit(4, 20)` returns 0 because there is no account 4. `transfer(2, 3, 90)` returns 0 because account 2 holds only 80. `transfer(2, 3, 80)` returns 1 and leaves 70, 0 and 80. `withdraw(1, 70)` returns 1 and takes account 1 to 0. `deposit(2, 5)` returns 1. Finally `transfer(3, 3, 80)` moves 80 from account 3 to itself, returns 1 and leaves the balances at 0, 5 and 80.

### Brute force {#lc2043-brute}

A bank can keep a ledger of the accepted operations and the starting balances, and compute a balance by replaying the ledger from the beginning. This is how real accounting records are kept, and it is easy to get right, because every balance is derived from the list of facts. Its cost is the problem. Every transfer and withdrawal must know the current balance of the paying account, and replaying costs one step for each accepted operation so far. If the ledger holds $10^5$ entries, one check reads $10^5$ entries, and the whole run of $10^5$ operations needs on the order of $10^{10}$ steps.

<details><summary>Brute force program</summary>

```c title="bank_brute.c"
#include <stdio.h>

#define MAXACC 64
#define MAXLOG 4096

/* Brute force: the bank keeps only the starting
   balances and a ledger of every accepted
   operation. A balance is found by replaying the
   whole ledger: cost the number of operations
   so far, for every check. */
typedef struct {
    long start[MAXACC];
    int n;
    char kind[MAXLOG];      /* 't' 'd' 'w' */
    int a1[MAXLOG], a2[MAXLOG];
    long amt[MAXLOG];
    int nlog;
} BankB;

void bankb_init(BankB *b, const long bal[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        b->start[i] = bal[i];
    b->n = n;
    b->nlog = 0;
}

/* the balance of account acc, by replaying the ledger */
long bankb_balance(const BankB *b, int acc)
{
    long bal = b->start[acc - 1];
    int k;
    for (k = 0; k < b->nlog; k++) {
        if (b->kind[k] == 't') {
            if (b->a1[k] == acc) bal -= b->amt[k];
            if (b->a2[k] == acc) bal += b->amt[k];
        } else if (b->kind[k] == 'd') {
            if (b->a1[k] == acc) bal += b->amt[k];
        } else {
            if (b->a1[k] == acc) bal -= b->amt[k];
        }
    }
    return bal;
}

static int bankb_valid(const BankB *b, int acc)
{
    return 1 <= acc && acc <= b->n;
}

static void bankb_log(BankB *b, char kind, int a1, int a2, long amt)
{
    b->kind[b->nlog] = kind;
    b->a1[b->nlog] = a1;
    b->a2[b->nlog] = a2;
    b->amt[b->nlog] = amt;
    b->nlog++;
}

int bankb_transfer(BankB *b, int from, int to, long money)
{
    if (!bankb_valid(b, from) || !bankb_valid(b, to))
        return 0;
    if (bankb_balance(b, from) < money)
        return 0;
    bankb_log(b, 't', from, to, money);
    return 1;
}

int bankb_deposit(BankB *b, int acc, long money)
{
    if (!bankb_valid(b, acc))
        return 0;
    bankb_log(b, 'd', acc, 0, money);
    return 1;
}

int bankb_withdraw(BankB *b, int acc, long money)
{
    if (!bankb_valid(b, acc))
        return 0;
    if (bankb_balance(b, acc) < money)
        return 0;
    bankb_log(b, 'w', acc, 0, money);
    return 1;
}

int main(void)
{
    long start[3] = {100, 50, 0};
    BankB b;
    bankb_init(&b, start, 3);
    printf("withdraw 3 10 -> %d\n", bankb_withdraw(&b, 3, 10));
    printf("transfer 1 2 30 -> %d\n", bankb_transfer(&b, 1, 2, 30));
    printf("deposit 4 20 -> %d\n", bankb_deposit(&b, 4, 20));
    printf("transfer 2 3 90 -> %d\n", bankb_transfer(&b, 2, 3, 90));
    printf("transfer 2 3 80 -> %d\n", bankb_transfer(&b, 2, 3, 80));
    printf("withdraw 1 70 -> %d\n", bankb_withdraw(&b, 1, 70));
    printf("deposit 2 5 -> %d\n", bankb_deposit(&b, 2, 5));
    printf("transfer 3 3 80 -> %d\n", bankb_transfer(&b, 3, 3, 80));
    printf("balances: %ld %ld %ld\n", bankb_balance(&b, 1), bankb_balance(&b, 2), bankb_balance(&b, 3));
    return 0;
}
```

```text output-of="bank_brute.c"
withdraw 3 10 -> 0
transfer 1 2 30 -> 1
deposit 4 20 -> 0
transfer 2 3 90 -> 0
transfer 2 3 80 -> 1
withdraw 1 70 -> 1
deposit 2 5 -> 1
transfer 3 3 80 -> 1
balances: 0 5 80
```

</details>

### The key observation {#lc2043-idea}

The ledger stores more than the checks need. Every operation asks only about the current balance of at most two accounts, and the balance of an account is a single number that each accepted operation changes by a fixed amount. So an array of balances, indexed by account number minus 1, holds everything the operations need, and each operation takes constant time.

The work in this design is the order of the steps. An operation must verify every condition first and change the array only when all of them hold. For a transfer the conditions are that both account numbers are in range and that the paying account holds at least the amount. If the program subtracted from the payer first and found afterwards that the receiver does not exist, the money would have vanished while the call reports a refusal. Checking first keeps a refused call free of side effects.

Two smaller decisions follow. The test is `balance >= money`, so a payer may spend the last unit. And the type of a balance is `long`, because balances and amounts can reach a trillion, which does not fit in a 32-bit `int`, where the largest value is 2147483647.

### The solution in C {#lc2043-code}

The structure `Bank` holds the pointer `bal` to the array of balances and the number of accounts `n`. The helper `valid` accepts an account number only when it lies between 1 and `n`. The full program is below.

`bank_transfer` returns 0 if either account is invalid, and returns 0 again if the balance of `from` is below `money`. Only after both checks does it subtract from `bal[from - 1]` and add to `bal[to - 1]`, and then it returns 1. All the operations use `acc - 1` as the position, because account numbers start at 1 and C arrays at 0.

```c id="lc2043-core"
static int valid(const Bank *b, int acc)
{
    return 1 <= acc && acc <= b->n;
}

/* 1 if done, 0 if an account is missing or
   the money is not there */
int bank_transfer(Bank *b, int from, int to,
                  long money)
{
    if (!valid(b, from) || !valid(b, to))
        return 0;
    if (b->bal[from - 1] < money)
        return 0;
    b->bal[from - 1] -= money;
    b->bal[to - 1] += money;
    return 1;
}
```

`bank_deposit` checks the account and adds. `bank_withdraw` checks the account, checks the balance and subtracts, in that order, so a refused call changes nothing.

```c id="lc2043-core2"
int bank_deposit(Bank *b, int acc,
                 long money)
{
    if (!valid(b, acc))
        return 0;
    b->bal[acc - 1] += money;
    return 1;
}

int bank_withdraw(Bank *b, int acc,
                  long money)
{
    if (!valid(b, acc))
        return 0;
    if (b->bal[acc - 1] < money)
        return 0;
    b->bal[acc - 1] -= money;
    return 1;
}
```

<details><summary>Full program</summary>

```c title="bank.c"
#include <stdio.h>
#include <stdlib.h>

/* n accounts numbered 1..n; bal[k - 1] is
   the balance of account k. Every operation
   checks first and changes only when every
   check passed. Balances are long. */
typedef struct {
    long *bal;
    int n;
} Bank;

void bank_init(Bank *b, const long bal[],
               int n)
{
    int i;
    b->bal = (long *)malloc(
        (size_t)n * sizeof(long));
    if (b->bal == NULL) exit(1);
    for (i = 0; i < n; i++)
        b->bal[i] = bal[i];
    b->n = n;
}

static int valid(const Bank *b, int acc)
{
    return 1 <= acc && acc <= b->n;
}

/* 1 if done, 0 if an account is missing or
   the money is not there */
int bank_transfer(Bank *b, int from, int to,
                  long money)
{
    if (!valid(b, from) || !valid(b, to))
        return 0;
    if (b->bal[from - 1] < money)
        return 0;
    b->bal[from - 1] -= money;
    b->bal[to - 1] += money;
    return 1;
}

int bank_deposit(Bank *b, int acc,
                 long money)
{
    if (!valid(b, acc))
        return 0;
    b->bal[acc - 1] += money;
    return 1;
}

int bank_withdraw(Bank *b, int acc,
                  long money)
{
    if (!valid(b, acc))
        return 0;
    if (b->bal[acc - 1] < money)
        return 0;
    b->bal[acc - 1] -= money;
    return 1;
}

void bank_free(Bank *b)
{
    free(b->bal);
}

int main(void)
{
    long start[3] = {100, 50, 0};
    Bank b;
    bank_init(&b, start, 3);
    printf("withdraw 3 10 -> %d\n", bank_withdraw(&b, 3, 10));
    printf("transfer 1 2 30 -> %d\n", bank_transfer(&b, 1, 2, 30));
    printf("deposit 4 20 -> %d\n", bank_deposit(&b, 4, 20));
    printf("transfer 2 3 90 -> %d\n", bank_transfer(&b, 2, 3, 90));
    printf("transfer 2 3 80 -> %d\n", bank_transfer(&b, 2, 3, 80));
    printf("withdraw 1 70 -> %d\n", bank_withdraw(&b, 1, 70));
    printf("deposit 2 5 -> %d\n", bank_deposit(&b, 2, 5));
    printf("transfer 3 3 80 -> %d\n", bank_transfer(&b, 3, 3, 80));
    printf("balances: %ld %ld %ld\n", b.bal[0], b.bal[1], b.bal[2]);
    bank_free(&b);
    return 0;
}
```

</details>

```text id="lc2043-out" output-of="bank.c"
withdraw 3 10 -> 0
transfer 1 2 30 -> 1
deposit 4 20 -> 0
transfer 2 3 90 -> 0
transfer 2 3 80 -> 1
withdraw 1 70 -> 1
deposit 2 5 -> 1
transfer 3 3 80 -> 1
balances: 0 5 80
```

<SeeLink src="verify/see/bank.c" output="lc2043-out" label="Step through this in See" />

### Trace on our example {#lc2043-trace}

The trace lists, for each call, which checks were made and the balances afterwards.

`withdraw(3, 10)`: the account is valid, but its balance 0 is less than 10, so the result is 0 and the balances stay 100, 50 and 0. `transfer(1, 2, 30)`: both accounts are valid and 100 is at least 30, so account 1 loses 30 and account 2 gains 30. The balances are 70, 80 and 0. `deposit(4, 20)`: account 4 is not in the range 1 to 3, so the call is refused before any array position is touched. `transfer(2, 3, 90)`: both accounts exist, but 80 is below 90, so nothing changes. `transfer(2, 3, 80)`: 80 is at least 80, so the transfer is accepted and the balances become 70, 0 and 80. A balance of exactly the amount is enough. `withdraw(1, 70)` empties account 1, and `deposit(2, 5)` brings account 2 to 5, which gives 0, 5 and 80. The last call is a transfer from account 3 to itself. The check passes because 80 is at least 80, the program subtracts 80 and then adds 80 to the same position, and the result is 1 with the balances unchanged. The order inside the transfer makes this case safe: the check happens before the subtraction, and the two updates together cancel.

<details><summary>Trace of the run</summary>

```text id="lc2043-trace" output-of="bank_trace.c"
bank_init: 3 accounts
  balances [100 50 0]
withdraw 3, 10: account ok, bal[2] = 0 < 10, result 0
  balances [100 50 0]
transfer 1 -> 2, 30: accounts ok, bal[0] = 100 >= 30, bal[0] -= 30, bal[1] += 30, result 1
  balances [70 80 0]
deposit 4, 20: account 4 not in 1..3, result 0
  balances [70 80 0]
transfer 2 -> 3, 90: accounts ok, bal[1] = 80 < 90, result 0
  balances [70 80 0]
transfer 2 -> 3, 80: accounts ok, bal[1] = 80 >= 80, bal[1] -= 80, bal[2] += 80, result 1
  balances [70 0 80]
withdraw 1, 70: account ok, bal[0] = 70 >= 70, bal[0] -= 70, result 1
  balances [0 0 80]
deposit 2, 5: account ok, bal[1] += 5, result 1
  balances [0 5 80]
transfer 3 -> 3, 80: accounts ok, bal[2] = 80 >= 80, bal[2] -= 80, bal[2] += 80, result 1
  balances [0 5 80]
```

</details>

### Cost and edge cases {#lc2043-cost}

Each operation checks a constant number of conditions and changes at most two array elements, so it costs $O(1)$ time. The structure uses $O(n)$ memory for $n$ accounts. The brute force pays $O(m)$ for each check, where $m$ is the number of accepted operations so far, so $q$ operations cost $O(q^2)$ in the worst case.

Edge cases:

- Account number 0 and account number $n + 1$ are both invalid. The test needs both bounds, since an account number of 0 would otherwise read the position before the array.
- A transfer whose receiver is invalid must be refused before the payer loses money.
- An amount of 0 is accepted whenever the accounts are valid, and it changes nothing.
- A transfer of exactly the whole balance leaves 0 in the payer and is accepted.
- A transfer from an account to itself is accepted when the balance is large enough and leaves the balances unchanged.
- Large balances need a 64-bit type, so `long` is used here, and the sum of two large balances must also fit.

> [!NOTE] Interview corner
> **What to say aloud.** "Every operation needs only current balances, so I keep an array of them indexed by account minus one. Each operation first validates every account number and every balance condition and mutates only after all checks pass, so a refused call leaves no trace. Everything is $O(1)$. Balances use a 64-bit type."
>
> **Usual follow-ups.** How to keep an audit trail: append each accepted operation to a log as well, and keep the array as the fast answer. How to handle two threads: guard each account with a lock and take the two locks of a transfer in a fixed order, for example by account number, to avoid a deadlock. What if a transfer can fail halfway, for instance when the system crashes: write the whole transfer as one record before applying it, so that it is either applied completely or not at all. How to reject overflow: compare the balance with the maximum value minus the amount before adding.
>
> **Classic mistakes.** Using the index `acc` instead of `acc - 1`. Writing `from < 1 || from > n` for one account and forgetting the receiver. Subtracting before the receiver is validated. Using `>` instead of `>=` when comparing the balance with the amount. Storing balances in `int`. Treating a transfer to the same account as an error without being asked.

<Quiz id="q3" />

<Quiz id="q4" />

## What to store, and when to check {#summary}

Both problems start from a plain array and ask what has to be stored. The snapshot array stores only the writes, as pairs of snapshot id and value, so a snapshot is free and a read is one binary search over the history of one index. The bank stores only the current balances, and its operations are fast once every check is done before the first change.

As an exercise, extend the bank with an operation `undo()` that reverses the last accepted operation. Decide what has to be remembered, and whether the array of balances is still enough. The next chapter carries on with a memory block allocator and with login tokens that expire.

<Quiz id="q5" />
