---
title: "Design, Round 2, 13: Random Pick with Duplicates"
slug: "design-problems-13"
date: "2026-12-24"
updated: "2026-12-24"
description: "A bag of integers where a value may appear many times, with insert, remove and a random pick that favours values with more copies, all in constant time on average. The solution keeps one cell per copy in a packed array and, for each value, a list of the cells that hold it."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 252
teaches: [lc381-insert-delete-getrandom-o1-duplicates-allowed]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing, design-problems-12]
merged_from: []
---

Design problems ask for a data structure with a short list of operations that must all run in constant time on average. The usual answer keeps two structures in step and ties them together with an invariant. The earlier chapter [Design 2](/design-problems-2#lc380) built a set with a random pick from a packed array and a hash map: the array makes one random index select one value, the map says where a value sits, and removal fills the hole with the last value so that nothing shifts. The hash map there uses chains, as described in [hashing](/hashing#chaining), and the lists of indices below grow by doubling, as in [dynamic arrays](/dynamic-arrays-and-amortized-analysis). The idea of tombstones from [open addressing](/open-addressing#deletion) is not needed here, because removal never leaves a gap.

This chapter has one problem, the same set when a value may be present several times. One index per value is no longer enough, so the design needs a second level of bookkeeping. We build it step by step.

## A bag with a fair random pick {#lc381}

Practise it on LeetCode: 381. Insert Delete GetRandom O(1) - Duplicates allowed.

A bag is a set in which a value may appear several times. Build a bag of integers with three operations. The call `insert(v)` adds one copy of `v` and returns 1 if `v` was not in the bag before, or 0 if the bag already held a copy. The call `remove(v)` removes one copy of `v` and returns 1, or returns 0 if `v` is absent. The call `random()` returns one of the copies, each copy equally likely, so a value with 3 copies is returned three times as often as a value with 1 copy. It is called only when the bag is not empty. Every operation must take constant time on average. The bag never holds more than `maxn` copies at a time, and values may be negative.

Our example uses `maxn` equal to 8 and the calls `insert(10)`, `insert(20)`, `insert(10)`, `insert(30)`, `remove(20)`, `remove(40)`, `insert(10)`, `remove(10)`, followed by six calls of `random()`. The results are 1, 1, 0, 1, 1, 0, 0, 1. The second `insert(10)` returns 0 because a copy of 10 is already there, `remove(40)` returns 0 because 40 was never inserted, and the last `insert(10)` returns 0 for the same reason as the second. At the end the bag holds two copies of 10 and one copy of 30, so every pick must be 10 or 30, and 10 should come up about twice as often.

### Brute force {#lc381-brute}

Keep the copies in a plain array in insertion order, with no map. `insert` scans the array for an earlier copy, which decides whether to return 1 or 0, and then appends. `remove` scans for the first copy and shifts every later element one place to the left. `random` picks a random index of the used part, which already gives each copy the same chance. The scans and the shift make `insert` and `remove` cost about `n` steps on a bag of `n` copies. With 100,000 calls on a bag of 100,000 copies that is about 10 billion steps. The program below prints the same results and the same final contents as the fast version.

<details><summary>Brute force program</summary>

```c title="rand_bag_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define BMAX 4096

/* The brute force: a plain array with the
   copies in insertion order and no map.
   insert scans for an earlier copy, remove
   scans and shifts: each O(n). */
typedef struct {
    int a[BMAX];
    int n;
} BBag;

static unsigned bs_seed = 7u;

static unsigned bs_rand(void)
{
    bs_seed = bs_seed * 1103515245u + 12345u;
    return (bs_seed >> 16) % 32768u;
}

void bbag_init(BBag *s)
{
    s->n = 0;
}

static int bbag_scan(const BBag *s, int v)
{
    int i;
    for (i = 0; i < s->n; i++)
        if (s->a[i] == v)
            return i;
    return -1;
}

int bbag_insert(BBag *s, int v)
{
    int fresh = bbag_scan(s, v) < 0;
    s->a[s->n++] = v;
    return fresh;
}

int bbag_remove(BBag *s, int v)
{
    int i = bbag_scan(s, v), j;
    if (i < 0)
        return 0;
    for (j = i + 1; j < s->n; j++)
        s->a[j - 1] = s->a[j];  /* shift left */
    s->n--;
    return 1;
}

int bbag_random(const BBag *s)
{
    return s->a[bs_rand() % (unsigned)s->n];
}

int main(void)
{
    static BBag s;
    int i;
    bbag_init(&s);
    printf("insert 10 -> %d\n", bbag_insert(&s, 10));
    printf("insert 20 -> %d\n", bbag_insert(&s, 20));
    printf("insert 10 -> %d\n", bbag_insert(&s, 10));
    printf("insert 30 -> %d\n", bbag_insert(&s, 30));
    printf("remove 20 -> %d\n", bbag_remove(&s, 20));
    printf("remove 40 -> %d\n", bbag_remove(&s, 40));
    printf("insert 10 -> %d\n", bbag_insert(&s, 10));
    printf("remove 10 -> %d\n", bbag_remove(&s, 10));
    printf("a =");
    for (i = 0; i < s.n; i++)
        printf(" %d", s.a[i]);
    printf("\nrandom:");
    for (i = 0; i < 6; i++)
        printf(" %d", bbag_random(&s));
    printf("\n");
    return 0;
}
```

```text output-of="rand_bag_brute.c"
insert 10 -> 1
insert 20 -> 1
insert 10 -> 0
insert 30 -> 1
remove 20 -> 1
remove 40 -> 0
insert 10 -> 0
remove 10 -> 1
a = 10 30 10
random: 30 10 10 10 10 10
```

</details>

### The key observation {#lc381-idea}

The solution has two parts, and an interviewer likes to hear them in this order.

First, the fair pick. If every copy sits in its own cell of a packed array `a[0..n-1]`, then a uniform random index selects each copy with the same chance. A value with `c` copies owns `c` of the `n` cells, so it is picked with probability `c / n`, which is exactly what the problem asks. Insertion writes a new cell at `a[n]`. Removal must not shift the later cells, so it fills the hole with the last cell and decreases `n`, as in the set without duplicates. Because all copies of a value are equal, it does not matter which copy we remove, so we remove the cheapest one.

Second, the map. A value now needs the list of all its cells, so the map entry of `v` holds `pos[0..cnt-1]`, a small array of indices that grows by doubling. Removal creates a new difficulty: when the last cell moves into the hole, its own value has an index list that still contains the old index `n-1`, and that entry must be changed to the hole's index. Searching the list for the old index would cost as many steps as the value has copies. The fix is to let every cell remember its slot, the position of its own index inside its value's list. The invariant is that for every cell `i`, the list of value `a[i].val` has the number `i` at position `a[i].slot`. With it, the moved cell is re-indexed with one write.

Removal of `v` pops the last index in the list of `v`. Popping the last entry costs one step and leaves no gap in the list, while removing an entry from the middle would need a shift. When the list becomes empty, the entry of `v` leaves the map, so that `insert` reports a fresh value correctly the next time.

<Quiz id="q1" />

### The solution in C {#lc381-code}

The map is a chained hash table with `2 * maxn + 1` buckets, and a negative value is converted to `unsigned` before the remainder so that its bucket is always valid. The three structures are these.

```c id="lc381-types"
typedef struct Entry {
    int val;
    int *pos, cnt, room;  /* its indexes */
    struct Entry *next;   /* same bucket */
} Entry;

typedef struct {
    int val;
    int slot;   /* pos[slot] of val's entry
                   is this index */
} Cell;

typedef struct {
    Cell *a;
    int n, maxn;          /* a[0..n-1] used */
    unsigned M;
    Entry **bucket;
} Bag;
```

An `Entry` holds a value, its index list `pos` with `cnt` indices in use and room for `room`, and a link to the next entry in its bucket. A `Cell` is one copy: its value and its slot. The `Bag` holds the array of cells and the table of buckets. The helper `bag_find` walks one chain and returns the entry of a value or `NULL`; `entry_new` creates an entry with room for one index.

The function `bag_insert` finds the entry, creates it when the value is new, doubles `pos` when it is full, and then writes the new cell at the end.

```c id="lc381-core"
/* 1 if v was not in the bag before */
int bag_insert(Bag *s, int v)
{
    Entry *e = bag_find(s, v);
    int fresh = e == NULL;
    if (s->n == s->maxn)
        exit(1);                /* full */
    if (fresh)
        e = entry_new(s, v);
    if (e->cnt == e->room) {    /* grow */
        e->room *= 2;
        e->pos = (int *)realloc(e->pos,
                 e->room * sizeof(int));
        if (e->pos == NULL) exit(1);
    }
    e->pos[e->cnt] = s->n;    /* the end */
    s->a[s->n].val = v;
    s->a[s->n].slot = e->cnt;
    e->cnt++;
    s->n++;
    return fresh;
}
```

The two lines that write the cell and the index list record the invariant: the cell at index `n` has slot `cnt`, and the list holds `n` at position `cnt`. The function `bag_remove` is the heart of the design.

```c id="lc381-core2"
int bag_remove(Bag *s, int v)
{
    Entry *e = bag_find(s, v), **pp;
    int p, last;
    if (e == NULL)
        return 0;
    p = e->pos[e->cnt - 1];   /* the hole */
    e->cnt--;
    last = s->n - 1;
    if (p != last) {          /* fill it */
        Cell c = s->a[last];
        s->a[p] = c;
        bag_find(s, c.val)->pos[c.slot] = p;
    }
    s->n--;
    if (e->cnt == 0) {        /* v is gone */
        pp = &s->bucket[(unsigned)v % s->M];
        while (*pp != e)
            pp = &(*pp)->next;
        *pp = e->next;
        free(e->pos);
        free(e);
    }
    return 1;
}
```

The line `p = e->pos[e->cnt - 1]` pops the last index of `v` and names the hole. If the hole is not the last cell, the last cell `c` is copied into it, and one more lookup finds the entry of `c.val` so that `pos[c.slot]` can be set to `p`. This also works when `c` is another copy of `v`: the entry is then the same one, and `c.slot` is a slot below the new `cnt`, because the popped slot was the last one and the hole was not the last cell. Then `n` shrinks, and an entry whose count reached zero is unlinked from its chain and freed.

The function `bag_random` is short. It computes `rs_rand() % n` and returns `a[r].val`, where `rs_rand` is a small generator that gives the same numbers on every run, so that the output below can be checked. As in the set without duplicates, the remainder favours some indices very slightly, because 32768 is not a multiple of `n`, and for small `n` the difference is negligible.

The remaining functions, `bag_find`, `entry_new`, `bag_init`, `bag_free`, the generator and `main`, are in the Full program box.

<details><summary>Full program</summary>

```c title="rand_bag.c"
#include <stdio.h>
#include <stdlib.h>

/* A bag of ints (a value may be in it many
   times) with insert, remove and a random
   pick, each O(1). The copies sit packed in
   a[0..n-1]; the map says, for each value,
   at which indexes its copies sit. */
typedef struct Entry {
    int val;
    int *pos, cnt, room;  /* its indexes */
    struct Entry *next;   /* same bucket */
} Entry;

typedef struct {
    int val;
    int slot;   /* pos[slot] of val's entry
                   is this index */
} Cell;

typedef struct {
    Cell *a;
    int n, maxn;          /* a[0..n-1] used */
    unsigned M;
    Entry **bucket;
} Bag;

static unsigned rs_seed = 7u;

/* our own small random, same every run */
static unsigned rs_rand(void)
{
    rs_seed = rs_seed * 1103515245u + 12345u;
    return (rs_seed >> 16) % 32768u;
}

void bag_init(Bag *s, int maxn)
{
    unsigned b;
    s->n = 0;
    s->maxn = maxn;
    s->a = (Cell *)malloc(
        maxn * sizeof(Cell));
    s->M = 2 * (unsigned)maxn + 1;
    s->bucket = (Entry **)malloc(
        s->M * sizeof(Entry *));
    if (s->a == NULL || s->bucket == NULL)
        exit(1);
    for (b = 0; b < s->M; b++)
        s->bucket[b] = NULL;
}

static Entry *bag_find(const Bag *s, int v)
{
    unsigned b = (unsigned)v % s->M;
    Entry *e = s->bucket[b];
    while (e != NULL && e->val != v)
        e = e->next;
    return e;
}

/* a new entry for v, room for 1 index */
static Entry *entry_new(Bag *s, int v)
{
    unsigned b = (unsigned)v % s->M;
    Entry *e;
    e = (Entry *)malloc(sizeof(Entry));
    if (e == NULL) exit(1);
    e->val = v;
    e->cnt = 0;
    e->room = 1;
    e->pos = (int *)malloc(sizeof(int));
    if (e->pos == NULL) exit(1);
    e->next = s->bucket[b];
    s->bucket[b] = e;
    return e;
}

/* 1 if v was not in the bag before */
int bag_insert(Bag *s, int v)
{
    Entry *e = bag_find(s, v);
    int fresh = e == NULL;
    if (s->n == s->maxn)
        exit(1);                /* full */
    if (fresh)
        e = entry_new(s, v);
    if (e->cnt == e->room) {    /* grow */
        e->room *= 2;
        e->pos = (int *)realloc(e->pos,
                 e->room * sizeof(int));
        if (e->pos == NULL) exit(1);
    }
    e->pos[e->cnt] = s->n;    /* the end */
    s->a[s->n].val = v;
    s->a[s->n].slot = e->cnt;
    e->cnt++;
    s->n++;
    return fresh;
}

/* 1 if one copy of v was removed */
int bag_remove(Bag *s, int v)
{
    Entry *e = bag_find(s, v), **pp;
    int p, last;
    if (e == NULL)
        return 0;
    p = e->pos[e->cnt - 1];   /* the hole */
    e->cnt--;
    last = s->n - 1;
    if (p != last) {          /* fill it */
        Cell c = s->a[last];
        s->a[p] = c;
        bag_find(s, c.val)->pos[c.slot] = p;
    }
    s->n--;
    if (e->cnt == 0) {        /* v is gone */
        pp = &s->bucket[(unsigned)v % s->M];
        while (*pp != e)
            pp = &(*pp)->next;
        *pp = e->next;
        free(e->pos);
        free(e);
    }
    return 1;
}

/* any of the n copies, each equally likely:
   a value with 2 copies is picked twice as
   often as one with 1 */
int bag_random(const Bag *s)
{
    unsigned r = rs_rand() % (unsigned)s->n;
    return s->a[r].val;
}

void bag_free(Bag *s)
{
    unsigned b;
    Entry *e, *ne;
    for (b = 0; b < s->M; b++)
        for (e = s->bucket[b]; e != NULL; e = ne) {
            ne = e->next;
            free(e->pos);
            free(e);
        }
    free(s->bucket);
    free(s->a);
}

int main(void)
{
    Bag s;
    int i;
    bag_init(&s, 8);
    printf("insert 10 -> %d\n", bag_insert(&s, 10));
    printf("insert 20 -> %d\n", bag_insert(&s, 20));
    printf("insert 10 -> %d\n", bag_insert(&s, 10));
    printf("insert 30 -> %d\n", bag_insert(&s, 30));
    printf("remove 20 -> %d\n", bag_remove(&s, 20));
    printf("remove 40 -> %d\n", bag_remove(&s, 40));
    printf("insert 10 -> %d\n", bag_insert(&s, 10));
    printf("remove 10 -> %d\n", bag_remove(&s, 10));
    printf("a =");
    for (i = 0; i < s.n; i++)
        printf(" %d", s.a[i].val);
    printf("\nrandom:");
    for (i = 0; i < 6; i++)
        printf(" %d", bag_random(&s));
    printf("\n");
    bag_free(&s);
    return 0;
}
```

</details>

```text id="lc381-out" output-of="rand_bag.c"
insert 10 -> 1
insert 20 -> 1
insert 10 -> 0
insert 30 -> 1
remove 20 -> 1
remove 40 -> 0
insert 10 -> 0
remove 10 -> 1
a = 10 30 10
random: 30 10 10 10 10 10
```

<SeeLink src="verify/see/rand_bag.c" output="lc381-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc381-trace}

The trace shows, after every call, the array as `value(slot)` for each cell and the map as the list of indices of each value. The table has 17 buckets because `maxn` is 8. The value 10 falls in bucket 10, 20 in bucket 3 and 30 in bucket 13.

1. `insert(10)`: there is no entry, so one is created in bucket 10 and `a[0]` becomes 10 with slot 0. The list of 10 is `[0]`.
2. `insert(20)`: a new entry in bucket 3, `a[1]` is 20. The array is `10(0) 20(0)`.
3. `insert(10)`: the entry exists with one index and room for 1, so the list doubles to room 2. The cell `a[2]` is 10 with slot 1, and the list of 10 is `[0 2]`. The call returns 0.
4. `insert(30)`: a new entry in bucket 13, `a[3]` is 30. Now `n` is 4 and the array is `10(0) 20(0) 10(1) 30(0)`.
5. `remove(20)`: the last listed index of 20 is 1, so the hole is `a[1]`. The last cell, `a[3]` holding 30 with slot 0, moves into it, and the list of 30 changes from `[3]` to `[1]`. Now `n` is 3, and the entry of 20 has no copies left, so it leaves its chain. The array is `10(0) 30(0) 10(1)`.
6. `remove(40)`: bucket 6 holds no entry for 40, so the call returns 0 and nothing changes.
7. `insert(10)`: the list of 10 is full with room 2, so it doubles to room 4. The new cell `a[3]` is 10 with slot 2, and the list becomes `[0 2 3]`.
8. `remove(10)`: the last listed index is 3, which is also the last cell, so nothing moves. Only `n` drops back to 3, and the list of 10 is `[0 2]` again with room still 4.

The array ends as `10 30 10`. The random picks work on `n` equal to 3. The generator gives 19564 first, and 19564 modulo 3 is 1, so the pick is `a[1]`, which is 30. The next five values of the generator leave the remainders 2, 2, 0, 2 and 2, and the cells `a[2]` and `a[0]` both hold 10, so those five picks are all 10. The six picks are 30, 10, 10, 10, 10, 10. Over many picks the value 30 would appear about once in three, because it owns one cell out of three.

<details><summary>Trace of the run</summary>

```text id="lc381-trace" output-of="rand_bag_trace.c"
init maxn=8
  a[0..-1] =   (n = 0)
  map (M=17):
insert(10): no entry, 10 % 17 = 10, new entry, a[0] = 10, pos gets 0
insert(10) -> 1
  a[0..0] = 10(0)   (n = 1)
  map (M=17): [10]10->[0] room 1
insert(20): no entry, 20 % 17 = 3, new entry, a[1] = 20, pos gets 1
insert(20) -> 1
  a[0..1] = 10(0) 20(0)   (n = 2)
  map (M=17): [3]20->[1] room 1 [10]10->[0] room 1
insert(10): entry found with 1 copy, pos is full (room 1), grows to 2, a[2] = 10, pos gets 2
insert(10) -> 0
  a[0..2] = 10(0) 20(0) 10(1)   (n = 3)
  map (M=17): [3]20->[1] room 1 [10]10->[0 2] room 2
insert(30): no entry, 30 % 17 = 13, new entry, a[3] = 30, pos gets 3
insert(30) -> 1
  a[0..3] = 10(0) 20(0) 10(1) 30(0)   (n = 4)
  map (M=17): [3]20->[1] room 1 [10]10->[0 2] room 2 [13]30->[3] room 1
remove(20): last listed index p = 1, last cell a[3] = 30(slot 0) moves to a[1], entry 30's pos[0] becomes 1; n -> 3; last copy, entry 20 leaves its chain
remove(20) -> 1
  a[0..2] = 10(0) 30(0) 10(1)   (n = 3)
  map (M=17): [10]10->[0 2] room 2 [13]30->[1] room 1
remove(40): bucket 6 has no 40, nothing changes
remove(40) -> 0
  a[0..2] = 10(0) 30(0) 10(1)   (n = 3)
  map (M=17): [10]10->[0 2] room 2 [13]30->[1] room 1
insert(10): entry found with 2 copies, pos is full (room 2), grows to 4, a[3] = 10, pos gets 3
insert(10) -> 0
  a[0..3] = 10(0) 30(0) 10(1) 10(2)   (n = 4)
  map (M=17): [10]10->[0 2 3] room 4 [13]30->[1] room 1
remove(10): last listed index p = 3, it is the last cell, nothing moves; n -> 3
remove(10) -> 1
  a[0..2] = 10(0) 30(0) 10(1)   (n = 3)
  map (M=17): [10]10->[0 2] room 4 [13]30->[1] room 1
random: rs_rand() = 19564, 19564 % 3 = 1, a[1] = 30
random: rs_rand() = 9806, 9806 % 3 = 2, a[2] = 10
random: rs_rand() = 10868, 10868 % 3 = 2, a[2] = 10
random: rs_rand() = 22674, 22674 % 3 = 0, a[0] = 10
random: rs_rand() = 32531, 32531 % 3 = 2, a[2] = 10
random: rs_rand() = 3365, 3365 % 3 = 2, a[2] = 10
```

</details>

### Cost and edge cases {#lc381-cost}

**Time.** The map is a chained table with at most `maxn` copies in `2 * maxn + 1` buckets, so the load factor is below one half and a chain walk takes constant time on average. `insert` makes one chain walk, perhaps one `malloc` for a new entry, an append to the index list and three writes. The append is constant except when the list doubles. A list with `c` copies has been doubled at most about $\log_2 c$ times and the copying during all doublings adds up to less than twice `c` elements, so the cost per append is constant on average, by the same argument as for dynamic arrays. `remove` makes two chain walks, one for `v` and one for the moved cell, plus one read, one cell copy, one index write and maybe the unlinking of an entry. `random` makes one step of the generator, one remainder and one read. All three are constant on average. If every value landed in a single bucket the cost would grow to proportional to the number of distinct values, which a good hash function makes very unlikely.

**Space.** There are `n` cells, one entry per distinct value, index lists whose total room is at most twice the number of copies, and `2 * maxn + 1` bucket pointers. The total is proportional to `maxn`.

Edge cases to check:

- Removing an absent value returns 0 and changes nothing, as in `remove(40)` above.
- A second copy of a value makes `insert` return 0, and removing the last copy deletes the entry, so a later `insert` of the same value returns 1 again.
- Inserting one value four times and removing it four times leaves an empty bag, and `random` must not be called then, because a remainder by 0 is undefined. The interface should state this.
- When the removed copy is the last cell, as in the final call of our example, nothing moves.
- When the moved cell is another copy of the removed value, the same entry is updated, and no special case is needed.
- Negative values and 0 need the cast to `unsigned` before the remainder.
- Inserting more than `maxn` copies overruns the array, so the program stops with an error. A growable array would lift the limit.

> [!NOTE] Interview corner
> **Say aloud.** "I keep one cell per copy in a packed array, so a random index picks each copy with equal chance. Insert appends. Remove pops the last listed index of the value, moves the last cell into that hole and shrinks the array. The map holds, for each value, the list of its indices, and each cell stores its slot in that list, so the moved cell is re-indexed in constant time. The invariant is that the list of a cell's value has the cell's index at the cell's slot. When a value's count reaches 0, I delete its entry."
>
> **Follow-ups.** Why a list and not a set of indices: a hash set of indices also works and is common in solutions, while the list with a slot needs no second hash table. Why pop the last index: it costs one step and leaves no gap. What if the pick must choose a value with equal odds whatever its count: keep the distinct values packed in a second array in the same way. What if each copy has a weight: a prefix sum with a binary search replaces the plain index. What if the lists should shrink: halve one when it is a quarter full.
>
> **Classic mistakes.** Not re-indexing the moved cell. Re-indexing it by searching the value's list for the old index, which costs as many steps as there are copies. Removing an index from the middle of the list by shifting. Forgetting to delete the entry at count 0, so that `insert` returns 0 for a value that is gone. Returning 1 from `insert` when the value already had a copy. Hashing a negative value without the cast to `unsigned`.

<Quiz id="q3" />

## One invariant for three structures {#summary}

The bag keeps three things in step: the packed array of cells, the hash map from values to entries, and the index list inside each entry. One invariant ties them together, and every operation ends by restoring it. The array gives the fair pick, because each copy owns one cell. The map and its lists say where the copies of a value are. The slot stored in each cell lets removal re-index the moved cell without a search. Each operation takes constant time on average, against a cost proportional to the size for the brute force.

A natural exercise is a function `count(v)` that returns the number of copies of `v` in constant time: the field `cnt` of the entry already holds it.

<Quiz id="q4" />

<Quiz id="q5" />
