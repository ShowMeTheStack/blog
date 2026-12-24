---
title: "Design 2: Cache That Evicts the Oldest Use and Random Pick in Constant Time"
slug: "design-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two design problems where one structure is not enough: an LRU cache built from a hash map and a doubly linked list, and a set with insert, remove and random pick in constant time built from an array and a hash map."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 68
teaches: [lc146-lru-cache, lc380-insert-delete-getrandom-o1]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, design-problems-1]
merged_from: []
---

Design problems ask for a data structure with a short list of operations, each of which must run in constant time on average. Often one structure serves some of the operations and is slow for the others, and the answer is to keep two structures in step. The previous chapter ([Design 1](/design-problems-1)) built a hash map on one array and used it to limit how often a message is printed. A hash map finds a key quickly, either with probing as in [open addressing](/open-addressing) or with chains as in [hashing](/hashing#chaining), but it keeps no order and cannot return a random element. A [doubly linked list](/doubly-linked-lists-one-step-at-a-time#delete) keeps an order and removes a node it already holds with two pointer writes, but finding a node in it takes a walk. An array gives any element by index, which is what a random pick needs.

This chapter pairs the hash map with each of the other two. The first problem, an LRU cache, pairs it with a doubly linked list. The second, a set with a random pick, pairs it with an array. In both, the hash map answers the question "where is this item?" and the partner structure answers the question the map cannot.

## A cache that forgets the oldest {#lc146}

Practise it on LeetCode: 146. LRU Cache.

A cache stores at most `cap` pairs of a key and a value, where every value is 0 or more. The operation `put(key, value)` stores a pair, or replaces the value if the key is present. The operation `get(key)` returns the value, or -1 if the key is absent. A successful `get` and every `put` count as a use of that key. When `put` brings in a new key and the cache already holds `cap` pairs, the pair whose key was used longest ago is evicted first. This policy is called least recently used, or LRU. Both operations must take constant time on average.

Take a cache with `cap` equal to 3 and run this sequence: `put(1,10)`, `put(2,20)`, `put(3,30)`, `get(2)`, `put(4,40)`, `get(1)`, `put(3,33)`, `get(3)`, `put(5,50)`, `get(2)`, `get(4)`, `get(5)`. After the three puts the cache is full. `get(2)` returns 20 and makes key 2 the most recent. `put(4,40)` then has to evict, and the oldest use belongs to key 1, so `get(1)` afterwards returns -1. Later `put(5,50)` evicts key 2, which is why the second `get(2)` also returns -1.

### Brute force {#lc146-brute}

Keep each pair in an array together with the time of its last use, a counter that grows by 1 on every operation. `get` scans the array for the key and refreshes its time. `put` scans for the key, and when it is new and the array is full, scans again for the smallest time, which is the oldest use, and overwrites that slot. Every call looks at up to `cap` slots, so one call costs about `cap` steps. For a cache of 1000 pairs and 100,000 calls that is about 100 million steps, and real caches are far larger. The program below does exactly this and prints the same six answers as the fast version.

<details><summary>Brute force program</summary>

```c title="lru_brute.c"
#include <stdio.h>

/* A plain array of slots, each with the time
   it was last used. Every get and put scans
   the whole array: cost cap per call. */
typedef struct {
    int key, val;
    long stamp;
} Slot;

typedef struct {
    int cap, size;
    long clock;
    Slot slot[64];
} Brute;

void brute_init(Brute *b, int cap)
{
    b->cap = cap;
    b->size = 0;
    b->clock = 0;
}

static int brute_find(const Brute *b, int key)
{
    int i;
    for (i = 0; i < b->size; i++)
        if (b->slot[i].key == key)
            return i;
    return -1;
}

int brute_get(Brute *b, int key)
{
    int i = brute_find(b, key);
    if (i < 0)
        return -1;
    b->slot[i].stamp = ++b->clock;
    return b->slot[i].val;
}

void brute_put(Brute *b, int key, int val)
{
    int i = brute_find(b, key), j, old = 0;
    if (i < 0 && b->size == b->cap) {
        /* the smallest stamp is the oldest */
        for (j = 1; j < b->size; j++)
            if (b->slot[j].stamp <
                b->slot[old].stamp)
                old = j;
        i = old;
    } else if (i < 0) {
        i = b->size++;
    }
    b->slot[i].key = key;
    b->slot[i].val = val;
    b->slot[i].stamp = ++b->clock;
}

int main(void)
{
    Brute b;
    brute_init(&b, 3);
    brute_put(&b, 1, 10);
    brute_put(&b, 2, 20);
    brute_put(&b, 3, 30);
    printf("get 2 -> %d\n", brute_get(&b, 2));
    brute_put(&b, 4, 40);
    printf("get 1 -> %d\n", brute_get(&b, 1));
    brute_put(&b, 3, 33);
    printf("get 3 -> %d\n", brute_get(&b, 3));
    brute_put(&b, 5, 50);
    printf("get 2 -> %d\n", brute_get(&b, 2));
    printf("get 4 -> %d\n", brute_get(&b, 4));
    printf("get 5 -> %d\n", brute_get(&b, 5));
    return 0;
}
```

```text output-of="lru_brute.c"
get 2 -> 20
get 1 -> -1
get 3 -> 33
get 2 -> -1
get 4 -> 40
get 5 -> 50
```

</details>

### The key observation {#lc146-idea}

Two questions have to be answered quickly. Where is the pair for this key? And which pair is the oldest? A hash map answers the first one in constant time but knows nothing about age. A list ordered by recency answers the second one: if the newest use sits at the front and the oldest at the back, the victim is always the last node. The list has two weaknesses. Finding a key in it takes a walk, and moving a node to the front requires cutting it out of the middle.

The map repairs the first weakness, because it gives the node directly. A doubly linked list repairs the second, because a node that is already held can be unlinked with two writes, as shown in [the chapter on doubly linked lists](/doubly-linked-lists-one-step-at-a-time#delete). A singly linked list would need the previous node, and finding it is a walk. So the design is that every pair lives in one node that belongs to both structures: it has `prev` and `next` links for the recency list and an `hnext` link for the hash chain. The map stores nodes and the list orders those same nodes.

Two sentinel nodes, `head` and `tail`, sit at the ends of the list and never hold data. Because of them every real node always has a neighbour on each side, so unlinking and inserting need no special cases for the first, last or only node. The newest node is `head.next` and the oldest is `tail.prev`.

<Quiz id="q1" />

### The solution in C {#lc146-code}

The node holds `key`, `val`, the two list links and `hnext`. The structure `LRU` holds `cap`, the current `size`, the bucket array with `M` buckets, and the two sentinels. `lru_init` chooses `M = 2 * cap + 1`, so with at most `cap` nodes the average chain stays shorter than 1, and makes the empty list by pointing `head.next` at `tail` and `tail.prev` at `head`. The helper `unlink_node` rewires the two neighbours around a node, and `push_front` splices a node in directly after `head`. The helper `find` walks one chain of the hash map, and `hash_remove` takes a node out of its chain with a pointer to the link that points at it, which avoids a special case for the first node of a chain.

`lru_get` calls `find`. If the node is missing it returns -1. Otherwise it unlinks the node, pushes it to the front, and returns the value. `lru_put` calls `find` as well. If the key exists it changes the value and moves the node to the front, and the cache size does not change. If the key is new and the cache is full, it takes `tail.prev`, unlinks it from the list, removes it from its hash chain, and frees it. Then it allocates a node, links it at the head of its chain, and pushes it to the front of the list. The eviction removes the node from both structures, because a node left in either one would be found later. The two excerpts below show `lru_get` with the first half of `lru_put`, and then the second half. The helpers and `lru_free`, which frees every node and the bucket array at the end of the program, are in the full program in the box under them.

```c id="lc146-core"
/* The value of key, or -1 if missing. */
int lru_get(LRU *c, int key)
{
    Node *x = find(c, key);
    if (x == NULL)
        return -1;
    unlink_node(x);      /* now newest */
    push_front(c, x);
    return x->val;
}

/* Values are 0 or more. A full cache
   drops its oldest. */
void lru_put(LRU *c, int key, int val)
{
    Node *x = find(c, key);
    unsigned s;
    if (x != NULL) {         /* update */
        x->val = val;
        unlink_node(x);
        push_front(c, x);
        return;
    }
```

The second half of `lru_put` handles the new key.

```c id="lc146-core2"
    if (c->size == c->cap) { /* evict */
        Node *old = c->tail.prev;
        unlink_node(old);
        hash_remove(c, old);
        free(old);
        c->size--;
    }
    x = (Node *)malloc(sizeof(Node));
    if (x == NULL) exit(1);
    x->key = key;
    x->val = val;
    s = slot_of(c, key);
    x->hnext = c->bucket[s];  /* head */
    c->bucket[s] = x;
    push_front(c, x);
    c->size++;
}
```

<details><summary>Full program</summary>

```c title="lru.c"
#include <stdio.h>
#include <stdlib.h>

/* A node lives in two structures: the
   recency list (prev, next) and a hash
   chain (hnext). */
typedef struct Node {
    int key, val;
    struct Node *prev, *next, *hnext;
} Node;

typedef struct {
    int cap, size;
    unsigned M;              /* buckets */
    Node **bucket;
    Node head, tail;         /* sentinels */
} LRU;

void lru_init(LRU *c, int cap)
{
    unsigned s;
    c->cap = cap;
    c->size = 0;
    c->M = 2 * (unsigned)cap + 1;
    c->bucket = (Node **)malloc(
        c->M * sizeof(Node *));
    if (c->bucket == NULL) exit(1);
    for (s = 0; s < c->M; s++)
        c->bucket[s] = NULL;
    c->head.next = &c->tail; /* empty */
    c->tail.prev = &c->head;
}

static void unlink_node(Node *x)
{
    x->prev->next = x->next;
    x->next->prev = x->prev;
}

static void push_front(LRU *c, Node *x)
{
    x->prev = &c->head;
    x->next = c->head.next;
    c->head.next->prev = x;
    c->head.next = x;
}

static unsigned slot_of(const LRU *c,
                        int key)
{
    return (unsigned)key % c->M;
}

static Node *find(const LRU *c, int key)
{
    Node *x = c->bucket[slot_of(c, key)];
    while (x != NULL && x->key != key)
        x = x->hnext;
    return x;
}

static void hash_remove(LRU *c, Node *x)
{
    Node **pp =
        &c->bucket[slot_of(c, x->key)];
    while (*pp != x)
        pp = &(*pp)->hnext;
    *pp = x->hnext;
}

/* The value of key, or -1 if missing. */
int lru_get(LRU *c, int key)
{
    Node *x = find(c, key);
    if (x == NULL)
        return -1;
    unlink_node(x);      /* now newest */
    push_front(c, x);
    return x->val;
}

/* Values are 0 or more. A full cache
   drops its oldest. */
void lru_put(LRU *c, int key, int val)
{
    Node *x = find(c, key);
    unsigned s;
    if (x != NULL) {         /* update */
        x->val = val;
        unlink_node(x);
        push_front(c, x);
        return;
    }
    if (c->size == c->cap) { /* evict */
        Node *old = c->tail.prev;
        unlink_node(old);
        hash_remove(c, old);
        free(old);
        c->size--;
    }
    x = (Node *)malloc(sizeof(Node));
    if (x == NULL) exit(1);
    x->key = key;
    x->val = val;
    s = slot_of(c, key);
    x->hnext = c->bucket[s];  /* head */
    c->bucket[s] = x;
    push_front(c, x);
    c->size++;
}

void lru_free(LRU *c)
{
    Node *x = c->head.next, *nx;
    while (x != &c->tail) {
        nx = x->next;
        free(x);
        x = nx;
    }
    free(c->bucket);
}

int main(void)
{
    LRU c;
    lru_init(&c, 3);
    lru_put(&c, 1, 10);
    lru_put(&c, 2, 20);
    lru_put(&c, 3, 30);
    printf("get 2 -> %d\n", lru_get(&c, 2));
    lru_put(&c, 4, 40);
    printf("get 1 -> %d\n", lru_get(&c, 1));
    lru_put(&c, 3, 33);
    printf("get 3 -> %d\n", lru_get(&c, 3));
    lru_put(&c, 5, 50);
    printf("get 2 -> %d\n", lru_get(&c, 2));
    printf("get 4 -> %d\n", lru_get(&c, 4));
    printf("get 5 -> %d\n", lru_get(&c, 5));
    lru_free(&c);
    return 0;
}
```

</details>

```text id="lc146-out" output-of="lru.c"
get 2 -> 20
get 1 -> -1
get 3 -> 33
get 2 -> -1
get 4 -> 40
get 5 -> 50
```

<SeeLink src="verify/see/lru.c" output="lc146-out" label="Step through this in See" />

### Trace on our example {#lc146-trace}

The trace prints the recency list, newest first, and the non-empty buckets after every call. The map has 7 buckets here, since `2 * 3 + 1` is 7, and keys 1 to 5 land in buckets 1 to 5 because a key is reduced modulo 7.

The three puts build the list `3:30 2:20 1:10`, with the newest on the left. `get(2)` returns 20 and moves the node of key 2 to the front, giving `2:20 3:30 1:10`; the buckets do not change because the map holds the same nodes. `put(4,40)` finds the cache full, so the node at the tail, key 1, is evicted: it leaves the list and bucket 1, and the list becomes `4:40 2:20 3:30`. That is why `get(1)` prints -1 and nothing changes.

`put(3,33)` finds key 3 present. This is an update, so there is no eviction even though the cache is full. The node moves to the front and the list is `3:33 4:40 2:20`, and `get(3)` confirms 33. `put(5,50)` evicts the tail, which is now key 2, and the list becomes `5:50 3:33 4:40`. So `get(2)` prints -1. `get(4)` returns 40 and moves the node of key 4 to the front, giving `4:40 5:50 3:33`, and the last `get(5)` returns 50 and gives `5:50 4:40 3:33`. The buckets change only when a node enters or leaves the cache. They show that the cache never holds more than 3 pairs.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc146-trace" output-of="lru_trace.c"
put 1 10
  list (newest first): 1:10
  buckets (M=7): [1]1
put 2 20
  list (newest first): 2:20 1:10
  buckets (M=7): [1]1 [2]2
put 3 30
  list (newest first): 3:30 2:20 1:10
  buckets (M=7): [1]1 [2]2 [3]3
get 2 -> 20
  list (newest first): 2:20 3:30 1:10
  buckets (M=7): [1]1 [2]2 [3]3
put 4 40 (full: evict the oldest)
  list (newest first): 4:40 2:20 3:30
  buckets (M=7): [2]2 [3]3 [4]4
get 1 -> -1
  list (newest first): 4:40 2:20 3:30
  buckets (M=7): [2]2 [3]3 [4]4
put 3 33 (key exists: update)
  list (newest first): 3:33 4:40 2:20
  buckets (M=7): [2]2 [3]3 [4]4
get 3 -> 33
  list (newest first): 3:33 4:40 2:20
  buckets (M=7): [2]2 [3]3 [4]4
put 5 50 (full: evict the oldest)
  list (newest first): 5:50 3:33 4:40
  buckets (M=7): [3]3 [4]4 [5]5
get 2 -> -1
  list (newest first): 5:50 3:33 4:40
  buckets (M=7): [3]3 [4]4 [5]5
get 4 -> 40
  list (newest first): 4:40 5:50 3:33
  buckets (M=7): [3]3 [4]4 [5]5
get 5 -> 50
  list (newest first): 5:50 4:40 3:33
  buckets (M=7): [3]3 [4]4 [5]5
```

</details>

### Cost and edge cases {#lc146-cost}

Each of `get` and `put` does a constant number of steps besides one `find` and, on eviction, one `hash_remove`. Unlinking costs 2 writes and pushing to the front costs 4. The two chain walks are the only parts that depend on the data. Since there are `2 * cap + 1` buckets and at most `cap` nodes, the load factor is below one half, so a chain holds a fraction of a node on average and both walks take constant expected time. The cost per call is therefore constant on average, against about `cap` steps for the brute force. The space is one node per stored pair plus the bucket array, which is proportional to `cap`.

The edge cases are mostly about the structure staying consistent.

- With `cap` equal to 1, every new key evicts the single stored pair, and the sentinels make this work with no special code.
- A `get` on a missing key returns -1 and changes nothing, and in particular it is not a use.
- A `put` on an existing key updates the value, refreshes its recency, and never evicts.
- A value of 0 is legal and is different from a miss. That is why the statement requires values of 0 or more and uses -1 for a miss.
- Keys that share a bucket, such as 1, 8 and 15 when there are 7 buckets, sit in one chain, and the eviction must remove the right one. This is the reason `hash_remove` searches the chain for the exact node.

> [!NOTE] Interview corner
> **Say aloud.** "A hash map gives me the node in constant time, but it cannot tell me which entry is oldest. A list ordered by recency can, and with doubly linked nodes I can unlink a node I already hold in constant time. So each entry is one node in both structures. Get moves the node to the front, put adds at the front, and eviction removes the node before the tail sentinel from the list and from the map."
>
> **Follow-ups.** What if the cache is shared between threads: protect both structures with one lock, since they must change together. What if entries expire after a time limit: store an expiry time in the node and check it in `get`. What about evicting the least frequently used entry instead: that needs a count per node and a way to find the smallest count in constant time, which is a different design. Why a doubly linked list: the unlink needs the previous node without a walk.
>
> **Classic mistakes.** Evicting from the list but leaving the node in the hash chain. Forgetting that `get` counts as a use. Moving the node on `put` of a new key but not on an update. Evicting before checking whether the key already exists, which throws away a pair for no reason. Returning 0 for a miss when 0 is a valid value.

## A set with a random pick {#lc380}

Practise it on LeetCode: 380. Insert Delete GetRandom O(1).

Build a set of integers with three operations. `insert(v)` adds `v` and returns 1, or returns 0 if `v` was already in the set. `remove(v)` deletes `v` and returns 1, or returns 0 if `v` was absent. `random()` returns one of the values currently in the set, each equally likely, and is called only when the set is not empty. Every operation must take constant time on average. The set never holds more than `maxn` values, which is given when it is created.

Our example uses `maxn` equal to 8 and the calls `insert(10)`, `insert(20)`, `insert(30)`, `insert(20)`, `remove(10)`, `remove(40)`, `insert(40)`, `remove(30)`, followed by six calls of `random()`. The results are 1, 1, 1, 0, 1, 0, 1, 1: the second `insert(20)` and the `remove(40)` change nothing, and the rest succeed. The set ends as {20, 40}, so every random pick must be 20 or 40.

### Brute force {#lc380-brute}

Keep the values in a plain array. `insert` scans the array for a duplicate and appends at the end. `remove` scans for the value and then shifts every later value one place to the left to close the gap. `random` picks a random index of the used part. The scans and the shift make `insert` and `remove` cost about `n` steps on a set of `n` values. With 100,000 calls on a set of 100,000 values the total is on the order of 10 billion steps. The brute force below prints the same eight results. Its array ends as 20 40, because it keeps the order of insertion, while the fast version ends as 40 20. Both hold the same set, so both are correct.

<details><summary>Brute force program</summary>

```c title="rand_set_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define BMAX 4096

/* The brute force: a plain array and no
   map. insert and remove scan all n
   values, so each one costs O(n). */
typedef struct {
    int a[BMAX];
    int n;
} BSet;

static unsigned bs_seed = 7u;

static unsigned bs_rand(void)
{
    bs_seed = bs_seed * 1103515245u + 12345u;
    return (bs_seed >> 16) % 32768u;
}

void bset_init(BSet *s)
{
    s->n = 0;
}

static int bset_scan(const BSet *s, int v)
{
    int i;
    for (i = 0; i < s->n; i++)
        if (s->a[i] == v)
            return i;
    return -1;
}

int bset_insert(BSet *s, int v)
{
    if (bset_scan(s, v) >= 0)
        return 0;
    s->a[s->n++] = v;
    return 1;
}

int bset_remove(BSet *s, int v)
{
    int i = bset_scan(s, v), j;
    if (i < 0)
        return 0;
    for (j = i + 1; j < s->n; j++)
        s->a[j - 1] = s->a[j];  /* shift left */
    s->n--;
    return 1;
}

int bset_random(const BSet *s)
{
    return s->a[bs_rand() % (unsigned)s->n];
}

int main(void)
{
    static BSet s;
    int i;
    bset_init(&s);
    printf("insert 10 -> %d\n", bset_insert(&s, 10));
    printf("insert 20 -> %d\n", bset_insert(&s, 20));
    printf("insert 30 -> %d\n", bset_insert(&s, 30));
    printf("insert 20 -> %d\n", bset_insert(&s, 20));
    printf("remove 10 -> %d\n", bset_remove(&s, 10));
    printf("remove 40 -> %d\n", bset_remove(&s, 40));
    printf("insert 40 -> %d\n", bset_insert(&s, 40));
    printf("remove 30 -> %d\n", bset_remove(&s, 30));
    printf("a =");
    for (i = 0; i < s.n; i++)
        printf(" %d", s.a[i]);
    printf("\nrandom:");
    for (i = 0; i < 6; i++)
        printf(" %d", bset_random(&s));
    printf("\n");
    return 0;
}
```

```text output-of="rand_set_brute.c"
insert 10 -> 1
insert 20 -> 1
insert 30 -> 1
insert 20 -> 0
remove 10 -> 1
remove 40 -> 0
insert 40 -> 1
remove 30 -> 1
a = 20 40
random: 20 20 20 20 40 40
```

</details>

### The key observation {#lc380-idea}

Each of the three operations wants a different structure. A random pick wants the values packed in an array `a[0..n-1]`, because then one random index in `0..n-1` hits a value, and every value is equally likely. Insertion into such an array is easy: write at `a[n]` and increase `n`. Removal is the difficulty. Shifting the later values closes the hole but costs `n` steps, and leaving the hole breaks the packing, so a random index could land on it.

The way out is to fill the hole with the last value. If the value to remove sits at index `i`, copy `a[n-1]` into `a[i]` and decrease `n` by 1. The array stays packed and no shifting happens, because a set has no order that has to be kept. To find index `i` without a scan, a hash map stores for each value its index. When the last value moves, its entry in the map must be updated to the new index.

The invariant is that `a[idx(v)] == v` for every value `v` in the set, where `idx(v)` is the index stored in the map. The array answers the random pick and the map answers where a value is, and every operation restores the invariant before it returns.

<Quiz id="q3" />

### The solution in C {#lc380-code}

The structure `RSet` holds the array `a` with its count `n`, and a chained hash map: `M` buckets, each a chain of `Item` nodes holding `val`, `idx` and a `next` link. The table size is `2 * maxn + 1`, which keeps chains short. The function `rs_find` walks one chain looking for a value. The file has its own small random generator, `rs_rand`, a linear congruential step that gives the same numbers on every run, so the output can be checked. The pick is `rs_rand()` reduced modulo `n`. Using the remainder makes some indices very slightly more likely, because 32768 is not a multiple of `n`, and for small `n` this difference is negligible.

`rset_insert` first calls `rs_find` and returns 0 if the value is present. Otherwise it writes the value at `a[n]`, creates an `Item` that records that index, links it at the head of its chain, and increases `n`. `rset_remove` returns 0 if the value is absent. Otherwise it reads the last value, writes it into the hole at `a[x->idx]`, looks up the last value's own `Item` and gives it the new index, decreases `n`, unlinks `x` from its chain with a pointer to the link, and frees it. When the removed value is itself the last one, the lookup finds `x` itself and assigns an index to its own old value, which does no harm, and the decrease of `n` drops it. The excerpts below show `rset_insert`, then `rset_remove` and `rset_random`. The helpers, `rset_init` and `rset_free` are in the full program in the box under them.

```c id="lc380-core"
/* 1 if v was added, 0 if it was there */
int rset_insert(RSet *s, int v)
{
    Item *x;
    unsigned b;
    if (rs_find(s, v) != NULL)
        return 0;
    if (s->n == s->maxn)
        exit(1);                /* full */
    x = (Item *)malloc(sizeof(Item));
    if (x == NULL) exit(1);
    x->val = v;
    x->idx = s->n;              /* the end */
    s->a[s->n] = v;
    s->n++;
    b = (unsigned)v % s->M;
    x->next = s->bucket[b];
    s->bucket[b] = x;
    return 1;
}
```

Removal is where the array and the map have to be kept in step, and the random pick is one line.

```c id="lc380-core2"
/* 1 if v was removed, 0 if it was absent */
int rset_remove(RSet *s, int v)
{
    Item *x = rs_find(s, v), **pp;
    int last;
    if (x == NULL)
        return 0;
    last = s->a[s->n - 1];      /* fills the hole */
    s->a[x->idx] = last;
    rs_find(s, last)->idx = x->idx;
    s->n--;
    pp = &s->bucket[(unsigned)v % s->M];
    while (*pp != x)
        pp = &(*pp)->next;
    *pp = x->next;              /* out of the chain */
    free(x);
    return 1;
}

/* any of the n values, each equally likely */
int rset_random(const RSet *s)
{
    return s->a[rs_rand() % (unsigned)s->n];
}
```

<details><summary>Full program</summary>

```c title="rand_set.c"
#include <stdio.h>
#include <stdlib.h>

/* A set of ints with insert, remove and a
   random pick, each O(1): the values sit
   packed in an array, and a hash map (one
   chain per bucket) tells where each one is. */
typedef struct Item {
    int val, idx;         /* a[idx] == val */
    struct Item *next;    /* same bucket */
} Item;

typedef struct {
    int *a, n, maxn;      /* values a[0..n-1] */
    unsigned M;
    Item **bucket;
} RSet;

static unsigned rs_seed = 7u;

/* our own small random, same on every run */
static unsigned rs_rand(void)
{
    rs_seed = rs_seed * 1103515245u + 12345u;
    return (rs_seed >> 16) % 32768u;
}

void rset_init(RSet *s, int maxn)
{
    unsigned b;
    s->n = 0;
    s->maxn = maxn;
    s->a = (int *)malloc(maxn * sizeof(int));
    s->M = 2 * (unsigned)maxn + 1;
    s->bucket = (Item **)malloc(
        s->M * sizeof(Item *));
    if (s->a == NULL || s->bucket == NULL)
        exit(1);
    for (b = 0; b < s->M; b++)
        s->bucket[b] = NULL;
}

static Item *rs_find(const RSet *s, int v)
{
    Item *x = s->bucket[(unsigned)v % s->M];
    while (x != NULL && x->val != v)
        x = x->next;
    return x;
}

/* 1 if v was added, 0 if it was there */
int rset_insert(RSet *s, int v)
{
    Item *x;
    unsigned b;
    if (rs_find(s, v) != NULL)
        return 0;
    if (s->n == s->maxn)
        exit(1);                /* full */
    x = (Item *)malloc(sizeof(Item));
    if (x == NULL) exit(1);
    x->val = v;
    x->idx = s->n;              /* the end */
    s->a[s->n] = v;
    s->n++;
    b = (unsigned)v % s->M;
    x->next = s->bucket[b];
    s->bucket[b] = x;
    return 1;
}

/* 1 if v was removed, 0 if it was absent */
int rset_remove(RSet *s, int v)
{
    Item *x = rs_find(s, v), **pp;
    int last;
    if (x == NULL)
        return 0;
    last = s->a[s->n - 1];      /* fills the hole */
    s->a[x->idx] = last;
    rs_find(s, last)->idx = x->idx;
    s->n--;
    pp = &s->bucket[(unsigned)v % s->M];
    while (*pp != x)
        pp = &(*pp)->next;
    *pp = x->next;              /* out of the chain */
    free(x);
    return 1;
}

/* any of the n values, each equally likely */
int rset_random(const RSet *s)
{
    return s->a[rs_rand() % (unsigned)s->n];
}

void rset_free(RSet *s)
{
    unsigned b;
    Item *x, *nx;
    for (b = 0; b < s->M; b++)
        for (x = s->bucket[b]; x != NULL; x = nx) {
            nx = x->next;
            free(x);
        }
    free(s->bucket);
    free(s->a);
}

int main(void)
{
    RSet s;
    int i;
    rset_init(&s, 8);
    printf("insert 10 -> %d\n", rset_insert(&s, 10));
    printf("insert 20 -> %d\n", rset_insert(&s, 20));
    printf("insert 30 -> %d\n", rset_insert(&s, 30));
    printf("insert 20 -> %d\n", rset_insert(&s, 20));
    printf("remove 10 -> %d\n", rset_remove(&s, 10));
    printf("remove 40 -> %d\n", rset_remove(&s, 40));
    printf("insert 40 -> %d\n", rset_insert(&s, 40));
    printf("remove 30 -> %d\n", rset_remove(&s, 30));
    printf("a =");
    for (i = 0; i < s.n; i++)
        printf(" %d", s.a[i]);
    printf("\nrandom:");
    for (i = 0; i < 6; i++)
        printf(" %d", rset_random(&s));
    printf("\n");
    rset_free(&s);
    return 0;
}
```

</details>

```text id="lc380-out" output-of="rand_set.c"
insert 10 -> 1
insert 20 -> 1
insert 30 -> 1
insert 20 -> 0
remove 10 -> 1
remove 40 -> 0
insert 40 -> 1
remove 30 -> 1
a = 40 20
random: 40 40 40 40 20 20
```

<SeeLink src="verify/see/rand_set.c" output="lc380-out" label="Step through this in See" />

### Trace on our example {#lc380-trace}

The trace prints the array and the map after every call. With `maxn` equal to 8 the map has 17 buckets, and a value goes to the bucket given by the remainder modulo 17. The values 10, 20 and 30 go to buckets 10, 3 and 13, and the array is `10 20 30` with indices 0, 1 and 2. The second `insert(20)` finds it in bucket 3 and nothing changes.

`remove(10)` is the interesting step. The map says 10 is at index 0, and the last value is `a[2]`, which is 30. The value 30 moves into `a[0]`, the map entry of 30 changes from index 2 to index 0, and `n` falls to 2. The array is `30 20`. `remove(40)` looks in bucket 6, which is empty, so it returns 0. `insert(40)` goes to bucket 6 and index 2, giving `30 20 40`. `remove(30)` finds 30 at index 0, moves the last value, 40, into index 0, and updates the entry of 40 to index 0. The array ends as `40 20` and the map has 20 at index 1 and 40 at index 0.

The six random picks use the generator output reduced modulo 2. The first four numbers are 19564, 9806, 10868 and 22674, all even, so the index is 0 and the value is 40. The next two, 32531 and 3365, are odd, so the index is 1 and the value is 20. Every pick is a member of the set, as required.

<Quiz id="q4" />

<details><summary>Trace of the run</summary>

```text id="lc380-trace" output-of="rand_set_trace.c"
init maxn=8
  a[0..-1] =   (n = 0)
  map (M=17):
insert(10) -> 1: 10 % 17 = 10, new, a[0] = 10
  a[0..0] = 10   (n = 1)
  map (M=17): [10]10->idx 0
insert(20) -> 1: 20 % 17 = 3, new, a[1] = 20
  a[0..1] = 10 20   (n = 2)
  map (M=17): [3]20->idx 1 [10]10->idx 0
insert(30) -> 1: 30 % 17 = 13, new, a[2] = 30
  a[0..2] = 10 20 30   (n = 3)
  map (M=17): [3]20->idx 1 [10]10->idx 0 [13]30->idx 2
insert(20) -> 0: found in bucket 3, nothing changes
  a[0..2] = 10 20 30   (n = 3)
  map (M=17): [3]20->idx 1 [10]10->idx 0 [13]30->idx 2
remove(10): idx 0, last = a[2] = 30 moves to a[0], its idx becomes 0
remove(10) -> 1
  a[0..1] = 30 20   (n = 2)
  map (M=17): [3]20->idx 1 [13]30->idx 0
remove(40) -> 0: bucket 6 has no 40, nothing changes
  a[0..1] = 30 20   (n = 2)
  map (M=17): [3]20->idx 1 [13]30->idx 0
insert(40) -> 1: 40 % 17 = 6, new, a[2] = 40
  a[0..2] = 30 20 40   (n = 3)
  map (M=17): [3]20->idx 1 [6]40->idx 2 [13]30->idx 0
remove(30): idx 0, last = a[2] = 40 moves to a[0], its idx becomes 0
remove(30) -> 1
  a[0..1] = 40 20   (n = 2)
  map (M=17): [3]20->idx 1 [6]40->idx 0
random: rs_rand() = 19564, 19564 % 2 = 0, a[0] = 40
random: rs_rand() = 9806, 9806 % 2 = 0, a[0] = 40
random: rs_rand() = 10868, 10868 % 2 = 0, a[0] = 40
random: rs_rand() = 22674, 22674 % 2 = 0, a[0] = 40
random: rs_rand() = 32531, 32531 % 2 = 1, a[1] = 20
random: rs_rand() = 3365, 3365 % 2 = 1, a[1] = 20
```

</details>

### Cost and edge cases {#lc380-cost}

Each operation does a constant number of steps besides one or two chain walks. The chains are short because the table has `2 * maxn + 1` buckets for at most `maxn` values, so `insert`, `remove` and `random` all take constant expected time. The space is proportional to `maxn`: one array cell and one `Item` per value, plus the buckets.

Edge cases to check:

- Inserting a value that is already present returns 0 and changes nothing, so the array never holds duplicates.
- Removing an absent value returns 0 and changes nothing.
- Removing the last value of the array, or the only value, takes the self-move path described above and still works.
- After removing everything the set is empty, and `random` must not be called then, because the remainder by 0 is undefined. A real interface should state that or return an error value.
- Negative values need care in the bucket computation. The program casts to `unsigned` before the remainder, so a negative value still gives a valid bucket.
- Calling `insert` more than `maxn` times without removals overruns the array. The program stops with an error in that case, and a growable array would lift the limit.

> [!NOTE] Interview corner
> **Say aloud.** "A random pick needs the values in an array so that one random index selects one value. Insertion appends. To remove without shifting, I move the last value into the hole and shrink the array by one. To find the hole in constant time I keep a hash map from value to index, and when the last value moves I update its index in the map. The invariant is that the array cell at the stored index holds the value."
>
> **Follow-ups.** What if duplicates are allowed: the map must hold a set of indices per value, and removal takes any one index. What if the pick must be weighted: a prefix sum over weights and a binary search replace the plain index. What if the array must grow: double its size when it is full, which keeps insertion constant on average, as in the chapter on [dynamic arrays](/dynamic-arrays-and-amortized-analysis).
>
> **Classic mistakes.** Forgetting to update the index of the moved value in the map. Removing the entry from the map before reading the index. Handling the case where the removed value is the last one wrongly, for example by updating a map entry that was already deleted. Calling `random` on an empty set.

<Quiz id="q5" />

## What the two designs share {#summary}

Both problems keep two structures in step, with one of them being a hash map that tells where an item is. In the LRU cache the partner is a doubly linked list. It holds the order of use, and a node that the map has found can be moved to the front with a few pointer writes, while eviction takes the node before the tail. In the random set the partner is an array. It holds the values packed, so one random index picks one value, and removal fills the hole with the last value so nothing shifts.

The common check is the invariant that ties the two structures together: every node is in the list and in the map, or every value in the array has exactly one correct entry in the map. Each operation ends by restoring it, and the classic bugs are all cases where one structure was updated and the other was not. Both solutions take constant time on average, against a cost proportional to the size for the brute force.
