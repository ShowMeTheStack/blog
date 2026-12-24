---
title: "Design, Round 2, 12: Cache That Evicts the Least Used"
slug: "design-problems-12"
date: "2026-12-24"
updated: "2026-12-24"
description: "A cache that evicts the least frequently used key, with constant-time get and put, built from a hash map, one recency list for every use count, and one number that tracks the lowest count in use."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 251
teaches: [lc460-lfu-cache]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, design-problems-11]
merged_from: []
---

A design problem asks for a few operations on a stored collection, each with a promised cost, and the answer is a set of structures kept in step by one rule that every operation preserves. The [LRU cache](/design-problems-2#lc146) was the model case. It joined a [hash map with chaining](/hashing#chaining) to a [doubly linked list](/doubly-linked-lists-one-step-at-a-time#delete), so that the map finds a node and the list gives the age order. This chapter takes the harder relative of that problem, the cache that evicts the key with the fewest uses. The chapter has one problem, and its solution reuses the pieces of the LRU cache and adds one idea: one list for every use count.

## Evict the least used key {#lc460}

Practise it on LeetCode: 460. LFU Cache.

A cache holds at most `cap` pairs of a key and a value, where every value is 0 or more. The operation `put(key, value)` stores a pair, or replaces the value when the key is already present. The operation `get(key)` returns the value, or -1 when the key is absent. A successful `get` and every `put` of a key count as one use of that key. When `put` brings in a new key and the cache already holds `cap` pairs, the key with the fewest uses is evicted. If several keys tie on the fewest uses, the one whose last use is the oldest goes. The value of `cap` may be 0, in which case nothing is ever stored. Both operations must take constant time on average.

Our example uses `cap` equal to 2 and this sequence: `put(5,50)`, `put(7,70)`, `get(5)`, `get(5)`, `put(9,90)`, `get(7)`, `get(9)`, `put(9,99)`, `put(11,110)`, `get(5)`, `get(9)`, `get(11)`. After the two `get(5)` calls, key 5 has 3 uses and key 7 has 1, so `put(9,90)` evicts 7, although 5 is the older key. Then `get(9)` gives key 9 a second use, and `put(9,99)` on the present key counts as a third use and changes its value to 99. Keys 5 and 9 now tie at 3 uses, and key 5 was used longer ago, so `put(11,110)` evicts 5. The program prints the answers of the seven `get` calls, shown below the solution.

### Brute force {#lc460-brute}

Keep a plain array of entries. Each entry holds the key, the value, a use count and the time of the last use, taken from a counter that grows by one at every use. `get` and `put` scan the array for the key. To evict, a second scan looks for the entry with the smallest count and, among equal counts, the smallest time. Every call costs $O(\text{cap})$ steps. With `cap` equal to 10000 and 200000 calls, that is about 2000000000 steps in the worst case, which is too slow, although the program is correct. It is useful as a reference, because any faster design has to give the same answers on every sequence.

<details><summary>Brute force program</summary>

```c title="lfu_brute.c"
#include <stdio.h>

#define BMAX 64

/* The brute force: a plain array of entries
   with a use count and the time of the last
   use. get and put scan all entries, and an
   eviction scans for the smallest count,
   then the oldest time: O(cap) per call. */
typedef struct {
    int key, val, freq, last;
} BEntry;

typedef struct {
    BEntry e[BMAX];
    int cap, n, clock;
} Brute;

void brute_init(Brute *b, int cap)
{
    b->cap = cap;
    b->n = 0;
    b->clock = 0;
}

static int brute_scan(const Brute *b, int key)
{
    int i;
    for (i = 0; i < b->n; i++)
        if (b->e[i].key == key)
            return i;
    return -1;
}

int brute_get(Brute *b, int key)
{
    int i = brute_scan(b, key);
    if (i < 0)
        return -1;
    b->e[i].freq++;
    b->e[i].last = ++b->clock;
    return b->e[i].val;
}

void brute_put(Brute *b, int key, int val)
{
    int i = brute_scan(b, key), victim, j;
    if (b->cap == 0)
        return;
    if (i >= 0) {
        b->e[i].val = val;
        b->e[i].freq++;
        b->e[i].last = ++b->clock;
        return;
    }
    if (b->n == b->cap) {
        victim = 0;             /* least used, then oldest */
        for (j = 1; j < b->n; j++)
            if (b->e[j].freq < b->e[victim].freq ||
                (b->e[j].freq == b->e[victim].freq &&
                 b->e[j].last < b->e[victim].last))
                victim = j;
        b->e[victim] = b->e[b->n - 1];
        b->n--;
    }
    b->e[b->n].key = key;
    b->e[b->n].val = val;
    b->e[b->n].freq = 1;
    b->e[b->n].last = ++b->clock;
    b->n++;
}

int main(void)
{
    Brute b;
    brute_init(&b, 2);
    brute_put(&b, 5, 50);
    brute_put(&b, 7, 70);
    printf("get 5 -> %d\n", brute_get(&b, 5));
    printf("get 5 -> %d\n", brute_get(&b, 5));
    brute_put(&b, 9, 90);
    printf("get 7 -> %d\n", brute_get(&b, 7));
    printf("get 9 -> %d\n", brute_get(&b, 9));
    brute_put(&b, 9, 99);
    brute_put(&b, 11, 110);
    printf("get 5 -> %d\n", brute_get(&b, 5));
    printf("get 9 -> %d\n", brute_get(&b, 9));
    printf("get 11 -> %d\n", brute_get(&b, 11));
    return 0;
}
```

```text output-of="lfu_brute.c"
get 5 -> 50
get 5 -> 50
get 7 -> -1
get 9 -> 90
get 5 -> -1
get 9 -> 99
get 11 -> 110
```

</details>

### The key observation {#lc460-idea}

The LRU cache kept one list in order of recency, so the victim was always at the back. The least used key has to be found among the keys with the lowest use count, and among those the oldest. The same idea works one level down: keep one recency list for every use count. The list for count $f$ holds every key with exactly $f$ uses, the newest at the front and the oldest at the back. The victim is the back of the lowest list that is not empty. Within one list the order is the LRU order, and the choice of the list handles the counts.

To find the lowest non-empty list in constant time, the cache keeps one number, `minf`, the lowest use count of any key in the cache. A use moves a node from the list of $f$ to the front of the list of $f + 1$, which is an unlink and a push to the front, both constant time. The number `minf` changes in only two situations.

1. A node moved away from the list of `minf` and left it empty. Every key now has a count above the old `minf`, and the node that moved has exactly one more, so `minf` becomes `minf + 1`. No count lies strictly between.
2. A new key arrives. It has 1 use, which is the smallest possible count, so `minf` becomes 1.

Eviction never searches for `minf`. A cache that is full holds at least one key, and `minf` is by definition the count of some key, so the list of `minf` is not empty when an eviction happens.

The hash map is the chaining map of the LRU cache with $2\,\text{cap} + 1$ buckets, so the load factor stays below one half. The lists sit in an array indexed by use count. The array starts empty and doubles when a count beyond its size appears, the same [dynamic array](/dynamic-arrays-and-amortized-analysis) growth as elsewhere, so a list is created only when some key first reaches its count.

<Quiz id="q1" />

### The solution in C {#lc460-code}

A node holds the key, the value, its use count `freq`, the two links `prev` and `next` of the list it sits in, and `hnext` for its hash chain. A list `List` has two sentinels and a length `len`, and the cache `LFU` holds `cap`, `size`, `minf`, the buckets, and the array `lists`. The helpers `list_of`, `unlink_node`, `push_front`, `find` and `hash_remove` behave as in the LRU cache. The function `list_of(c, f)` returns the list for count `f` and creates it, or grows the array, when needed.

The function `touch` is the heart of the design. It unlinks the node from its list. If that list was the lowest one and is now empty, it raises `minf`. Then it increases the count of the node and pushes the node to the front of the next list. The function `lfu_get` is a `find` followed by a `touch`.

```c id="lc460-core"
/* One more use: x climbs to the next list.
   If it left the lowest list empty, the
   lowest frequency in use is one higher. */
static void touch(LFU *c, Node *x)
{
    List *l = c->lists[x->freq];
    unlink_node(l, x);
    if (l->len == 0 && c->minf == x->freq)
        c->minf++;
    x->freq++;
    push_front(list_of(c, x->freq), x);
}

/* The value of key, or -1 if missing. */
int lfu_get(LFU *c, int key)
{
    Node *x = find(c, key);
    if (x == NULL)
        return -1;
    touch(c, x);
    return x->val;
}
```

In `lfu_put`, a key that is present gets a new value and a `touch`, and the cache size does not change. For a new key on a full cache, the victim is the node before the tail sentinel of the list `minf`. It is removed from the list and from its hash chain, and then freed. The two excerpts below are `lfu_put`, first the update and the eviction, then the creation of the new node.

```c id="lc460-core2"
/* Values are 0 or more. A full cache drops
   the least used key; among equals, the one
   used longest ago. */
void lfu_put(LFU *c, int key, int val)
{
    Node *x;
    unsigned s;
    if (c->cap == 0)
        return;
    x = find(c, key);
    if (x != NULL) {         /* update */
        x->val = val;
        touch(c, x);
        return;
    }
    if (c->size == c->cap) { /* evict */
        List *l = c->lists[c->minf];
        Node *old = l->tail.prev;
        unlink_node(l, old);
        hash_remove(c, old);
        free(old);
        c->size--;
    }
```

The new node has 1 use, goes to the front of the list for count 1, and sets `minf` to 1. The structures, the helpers `list_new`, `list_of`, `lfu_init` and `lfu_free`, and the rest of the operations are in the full program in the box below.

```c id="lc460-core3"
    x = (Node *)malloc(sizeof(Node));
    if (x == NULL) exit(1);
    x->key = key;
    x->val = val;
    x->freq = 1;
    s = slot_of(c, key);
    x->hnext = c->bucket[s];  /* head */
    c->bucket[s] = x;
    push_front(list_of(c, 1), x);
    c->minf = 1;
    c->size++;
}
```

<details><summary>Full program</summary>

```c title="lfu.c"
#include <stdio.h>
#include <stdlib.h>

/* A node lives in two structures: the list
   of its frequency (prev, next) and a hash
   chain (hnext). */
typedef struct Node {
    int key, val, freq;
    struct Node *prev, *next, *hnext;
} Node;

typedef struct {
    Node head, tail;         /* sentinels */
    int len;
} List;

typedef struct {
    int cap, size;
    int minf;            /* lowest freq in use */
    unsigned M;          /* buckets */
    Node **bucket;
    List **lists;        /* lists[f]: freq f */
    int nl;              /* slots in lists */
} LFU;

static List *list_new(void)
{
    List *l = (List *)malloc(sizeof(List));
    if (l == NULL) exit(1);
    l->head.next = &l->tail;
    l->tail.prev = &l->head;
    l->len = 0;
    return l;
}

/* the list of frequency f, made on demand
   (the array of lists doubles as needed) */
static List *list_of(LFU *c, int f)
{
    if (f >= c->nl) {        /* grow */
        List **p;
        int i, nn = 2 * f;
        p = (List **)realloc(c->lists,
                nn * sizeof *p);
        if (p == NULL) exit(1);
        for (i = c->nl; i < nn; i++)
            p[i] = NULL;
        c->lists = p;
        c->nl = nn;
    }
    if (c->lists[f] == NULL)
        c->lists[f] = list_new();
    return c->lists[f];
}

void lfu_init(LFU *c, int cap)
{
    unsigned s;
    c->cap = cap;
    c->size = 0;
    c->minf = 0;
    c->M = 2 * (unsigned)cap + 1;
    c->bucket = (Node **)malloc(
        c->M * sizeof(Node *));
    if (c->bucket == NULL) exit(1);
    for (s = 0; s < c->M; s++)
        c->bucket[s] = NULL;
    c->lists = NULL;
    c->nl = 0;
}

static void unlink_node(List *l, Node *x)
{
    x->prev->next = x->next;
    x->next->prev = x->prev;
    l->len--;
}

static void push_front(List *l, Node *x)
{
    x->prev = &l->head;
    x->next = l->head.next;
    l->head.next->prev = x;
    l->head.next = x;
    l->len++;
}

static unsigned slot_of(const LFU *c,
                        int key)
{
    return (unsigned)key % c->M;
}

static Node *find(const LFU *c, int key)
{
    Node *x = c->bucket[slot_of(c, key)];
    while (x != NULL && x->key != key)
        x = x->hnext;
    return x;
}

static void hash_remove(LFU *c, Node *x)
{
    Node **pp =
        &c->bucket[slot_of(c, x->key)];
    while (*pp != x)
        pp = &(*pp)->hnext;
    *pp = x->hnext;
}

/* One more use: x climbs to the next list.
   If it left the lowest list empty, the
   lowest frequency in use is one higher. */
static void touch(LFU *c, Node *x)
{
    List *l = c->lists[x->freq];
    unlink_node(l, x);
    if (l->len == 0 && c->minf == x->freq)
        c->minf++;
    x->freq++;
    push_front(list_of(c, x->freq), x);
}

/* The value of key, or -1 if missing. */
int lfu_get(LFU *c, int key)
{
    Node *x = find(c, key);
    if (x == NULL)
        return -1;
    touch(c, x);
    return x->val;
}

/* Values are 0 or more. A full cache drops
   the least used key; among equals, the one
   used longest ago. */
void lfu_put(LFU *c, int key, int val)
{
    Node *x;
    unsigned s;
    if (c->cap == 0)
        return;
    x = find(c, key);
    if (x != NULL) {         /* update */
        x->val = val;
        touch(c, x);
        return;
    }
    if (c->size == c->cap) { /* evict */
        List *l = c->lists[c->minf];
        Node *old = l->tail.prev;
        unlink_node(l, old);
        hash_remove(c, old);
        free(old);
        c->size--;
    }
    x = (Node *)malloc(sizeof(Node));
    if (x == NULL) exit(1);
    x->key = key;
    x->val = val;
    x->freq = 1;
    s = slot_of(c, key);
    x->hnext = c->bucket[s];  /* head */
    c->bucket[s] = x;
    push_front(list_of(c, 1), x);
    c->minf = 1;
    c->size++;
}

void lfu_free(LFU *c)
{
    int f;
    for (f = 0; f < c->nl; f++) {
        List *l = c->lists[f];
        Node *x, *nx;
        if (l == NULL)
            continue;
        for (x = l->head.next; x != &l->tail;
             x = nx) {
            nx = x->next;
            free(x);
        }
        free(l);
    }
    free(c->lists);
    free(c->bucket);
}

int main(void)
{
    LFU c;
    lfu_init(&c, 2);
    lfu_put(&c, 5, 50);
    lfu_put(&c, 7, 70);
    printf("get 5 -> %d\n", lfu_get(&c, 5));
    printf("get 5 -> %d\n", lfu_get(&c, 5));
    lfu_put(&c, 9, 90);
    printf("get 7 -> %d\n", lfu_get(&c, 7));
    printf("get 9 -> %d\n", lfu_get(&c, 9));
    lfu_put(&c, 9, 99);
    lfu_put(&c, 11, 110);
    printf("get 5 -> %d\n", lfu_get(&c, 5));
    printf("get 9 -> %d\n", lfu_get(&c, 9));
    printf("get 11 -> %d\n", lfu_get(&c, 11));
    lfu_free(&c);
    return 0;
}
```

</details>

```text id="lc460-out" output-of="lfu.c"
get 5 -> 50
get 5 -> 50
get 7 -> -1
get 9 -> 90
get 5 -> -1
get 9 -> 99
get 11 -> 110
```

<SeeLink src="verify/see/lfu.c" output="lc460-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc460-trace}

The trace prints, after every call, each non-empty list from the front (newest) to the back (oldest) as `key:value`, followed by `minf` and `size`. The table has 5 buckets, since $2 \cdot 2 + 1 = 5$, and a key goes to the bucket equal to the key modulo 5.

The two puts create entries for keys 5 and 7 with 1 use each, and both sit in the list for count 1, with 7 in front: `[7:70 5:50]`. The first `get(5)` moves key 5 to the list for count 2, and the list for count 1 keeps key 7, so `minf` stays 1. The second `get(5)` moves it to the list for count 3, which empties the list for count 2. That list was not the lowest, so `minf` stays 1.

Now `put(9,90)` finds the cache full. The list for `minf`, count 1, holds only key 7, and that entry is evicted from the list and from bucket 2. The new entry for key 9 enters the list for count 1. The call `get(7)` finds nothing and changes nothing. The call `get(9)` moves key 9 to the list for count 2 and empties the list for count 1. Since that was the lowest list, `minf` becomes 2. The call `put(9,99)` is an update, which counts as a use: key 9 moves to the list for count 3, the list for count 2 is empty, and `minf` becomes 3.

The list for count 3 now reads `[9:99 5:50]`, with key 9 in front because it was used more recently. The call `put(11,110)` evicts the back of the list for `minf`, which is key 5. The new entry for key 11 goes to the list for count 1, and `minf` returns to 1. The call `get(5)` returns -1. The last two calls raise key 9 to count 4 and key 11 to count 2, and `minf` becomes 2 once more. The array of lists doubled twice during the run, from 2 slots to 4 and then to 8, because the list for count 2 needed a third slot, and later the list for count 4 needed a fifth.

<details><summary>Trace of the run</summary>

```text id="lc460-trace" output-of="lfu_trace.c"
init cap=2: M = 5 buckets, no lists yet
  minf = 0, size = 0
put(5,50): new node 5:50, freq 1, bucket 5 % 5 = 0, front of list 1, minf = 1
  list 1: [5:50]  minf = 1, size = 1
put(7,70): new node 7:70, freq 1, bucket 7 % 5 = 2, front of list 1, minf = 1
  list 1: [7:70 5:50]  minf = 1, size = 2
get(5): found (val 50), freq 1 -> 2: leaves list 1 (1 left), goes to the front of list 2
get(5) -> 50
  list 1: [7:70]  list 2: [5:50]  minf = 1, size = 2
get(5): found (val 50), freq 2 -> 3: leaves list 2 (now empty, minf 1 stays), goes to the front of list 3
get(5) -> 50
  list 1: [7:70]  list 3: [5:50]  minf = 1, size = 2
put(9,90): full, minf = 1, list 1 has 1 node, its back is key 7: evicted; new node 9:90, freq 1, bucket 9 % 5 = 4, front of list 1, minf = 1
  list 1: [9:90]  list 3: [5:50]  minf = 1, size = 2
get(7): not in the map, -1, nothing changes
get(7) -> -1
  list 1: [9:90]  list 3: [5:50]  minf = 1, size = 2
get(9): found (val 90), freq 1 -> 2: leaves list 1 (now empty, so minf becomes 2), goes to the front of list 2
get(9) -> 90
  list 2: [9:90]  list 3: [5:50]  minf = 2, size = 2
put(9,99): key present, val 90 -> 99, counts as a use: freq 2 -> 3: leaves list 2 (now empty, so minf becomes 3), goes to the front of list 3
  list 3: [9:99 5:50]  minf = 3, size = 2
put(11,110): full, minf = 3, list 3 has 2 nodes, its back is key 5: evicted; new node 11:110, freq 1, bucket 11 % 5 = 1, front of list 1, minf = 1
  list 1: [11:110]  list 3: [9:99]  minf = 1, size = 2
get(5): not in the map, -1, nothing changes
get(5) -> -1
  list 1: [11:110]  list 3: [9:99]  minf = 1, size = 2
get(9): found (val 99), freq 3 -> 4: leaves list 3 (now empty, minf 1 stays), goes to the front of list 4
get(9) -> 99
  list 1: [11:110]  list 4: [9:99]  minf = 1, size = 2
get(11): found (val 110), freq 1 -> 2: leaves list 1 (now empty, so minf becomes 2), goes to the front of list 2
get(11) -> 110
  list 2: [11:110]  list 4: [9:99]  minf = 2, size = 2
lists array has 8 slots (grown by doubling: 2, 4, 8)
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc460-cost}

Each of `get` and `put` is one `find` plus a constant number of pointer writes. A `touch` costs 2 writes for the unlink, 1 comparison for `minf` and 4 writes for the push to the front. An eviction adds 2 writes for the unlink, one chain walk for `hash_remove` and a `free`. The creation of a list or the doubling of the array happens rarely, and the doubling is constant amortised by the usual argument for dynamic arrays. The two chain walks are the only parts that depend on the data. With $2\,\text{cap} + 1$ buckets and at most `cap` nodes, the load factor is below one half, so a chain holds a fraction of a node on average. Every operation therefore takes constant expected time, against $O(\text{cap})$ for the brute force. If every key lands in one bucket, a chain walk costs $O(\text{cap})$, as for any chained table.

The space is `cap` nodes, $2\,\text{cap} + 1$ bucket pointers and the array of lists. That array has up to twice as many slots as the largest use count $F$ reached, and $F$ cannot exceed the number of calls, so the space is $O(\text{cap} + F)$. A map from use count to list, or a doubly linked list of the non-empty lists in increasing order of count, would keep the space at $O(\text{cap})$. The array is the simpler choice.

The edge cases to check are these.

- With `cap` equal to 0, nothing is stored and every `get` returns -1. The first line of `lfu_put` handles it, and without that line the first eviction would read a list that does not exist.
- With `cap` equal to 1, a new key evicts the only key, even if that key was used many times.
- Two keys with the same count are separated by recency. After `put(1,1)`, `put(2,2)`, `get(1)`, `get(2)`, both keys have 2 uses, and `put(3,3)` evicts key 1, which was used first.
- A `put` on an existing key counts as a use. It never evicts, even on a full cache.
- A `get` on a missing key changes nothing, and in particular it adds no use to anything.
- A stored value of 0 is a hit. This is why values must be 0 or more and a miss is -1.
- Keys that share a bucket, such as 1, 6 and 11 when there are 5 buckets, sit on one chain, and `hash_remove` has to find the exact node.
- A key used 4 times survives two newcomers: the newest of the keys with 1 use is evicted first.

> [!NOTE] Interview corner
> **Say aloud.** "A hash map finds a key in constant time. For eviction I keep one recency list for every use count, newest in front, and a number `minf`, the lowest count in use. A use unlinks the node and pushes it to the front of the next list. If the list it left was the lowest one and is now empty, `minf` goes up by 1. A new key resets `minf` to 1. Eviction removes the back of the list `minf` from the list and the map. Every step is constant time."
>
> **Usual follow-ups.** Why `minf` is never searched for: it rises by 1 when the lowest list empties and falls to 1 on an insertion, and no other change is possible. What if counts get very large: the array can be replaced by a map from count to list. How does LRU relate to this: LRU is the case where every key has the same count. What if a `put` on an existing key should not count as a use: drop the `touch` in the update branch, and say that the statement decides. How can an old, once-popular key be aged out: decay the counts over time, which is a further design. What about several threads: one lock around both structures.
>
> **Classic mistakes.** Evicting the front of the lowest list, which is the newest of the least used keys, instead of the back. Forgetting to raise `minf` when the lowest list becomes empty, so the next eviction reads an empty list. Forgetting to set `minf` to 1 after inserting a new key. Updating the value on a `put` of an existing key without counting the use. Forgetting the case of `cap` equal to 0. Freeing the victim before it is removed from its hash chain. Keeping one global recency list and scanning it for the lowest count, which brings back the cost of the brute force.

<Quiz id="q4" />

## One list for every use count {#summary}

The LRU cache needed an order of recency, and one list gave it. The least frequently used cache needs an order of use counts and, inside a count, an order of recency. One list for every count and the number `minf` give both, and a use is nothing more than moving a node one list up. The rule that keeps `minf` correct is short enough to say in one breath: it rises when the lowest list empties and it is 1 after every insertion.

A last exercise: write a function that prints the cache from the most used key to the least used. Walk the array of lists from the highest index down to 1, and print each list from the front to the back. Then change the statement so that a `put` on an existing key does not count as a use, and decide which line of `lfu_put` changes.

<Quiz id="q5" />
