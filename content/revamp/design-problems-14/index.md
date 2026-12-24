---
title: "Design, Round 2, 14: Counters with Smallest and Largest Keys"
slug: "design-problems-14"
date: "2026-12-24"
updated: "2026-12-24"
description: "A table of counted keys that returns a key with the smallest count or the largest count, with every operation in constant expected time, built from a hash map and a doubly linked list of count groups."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 253
teaches: [lc432-all-oone-data-structure]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing, design-problems-13]
merged_from: []
---

Design problems ask for a data structure whose operations all meet a time bound, and a single textbook structure rarely does that. The usual answer is to combine two structures, give each the job it does in constant time, and keep them in step with one invariant. Earlier chapters built several such combinations. The [LRU cache](/hashing#lru-cache) pairs a hash map with a [doubly linked list](/doubly-linked-lists-one-step-at-a-time), and the [least-frequently-used cache](/design-problems-12#lc460) already grouped its keys by use count. The previous chapter, [Random Pick with Duplicates](/design-problems-13), kept a value that occurs many times in a set.

This chapter has one problem. It asks for a table of counters that can name a key with the smallest count and a key with the largest count, and the answer uses a [hash map with chaining](/hashing#chaining) for lookup and a list of groups for order.

## A counter table that knows its least and most counted key {#lc432}

Practise it on LeetCode: 432. All O`one Data Structure.

Build a table of string keys, each with a count. The table supports four operations.

- `inc(key)` adds 1 to the count of the key. A key that is not in the table enters with count 1.
- `dec(key)` subtracts 1 from the count of the key. A key whose count reaches 0 leaves the table. The call is made only for keys that are present.
- `maxkey()` returns any key with the largest count.
- `minkey()` returns any key with the smallest count.

Both queries return the empty string when the table is empty. Every operation has to run in $O(1)$ time on average.

Our example uses the keys `cat`, `dog` and `owl` and a sequence of 19 calls: `inc(cat)`, `inc(dog)`, `inc(cat)`, `inc(owl)`, then both queries, then `inc(cat)`, `inc(dog)`, `dec(cat)`, both queries, `dec(owl)`, `minkey`, `dec(dog)`, `dec(dog)`, `maxkey`, `dec(cat)`, `dec(cat)` and a last `maxkey`. After the first four calls `cat` has count 2, and `dog` and `owl` have count 1. Because two keys share the smallest count, `minkey` may return either of them. Any key with the extreme count is a correct answer, so the two programs in this chapter may disagree on a tie and both be right.

### Brute force {#lc432-brute}

The simplest table is an array of (key, count) pairs. `inc` scans the array for the key and appends a new pair when the scan fails. `dec` scans for the key, subtracts 1, and when the count reaches 0 shifts every later pair one place to the left. `maxkey` and `minkey` scan all counts and remember the best one.

With $n$ keys in the table, every one of these operations takes $O(n)$ time. A hash map would make `inc` and `dec` fast, since it finds a key in $O(1)$ on average, but the question "which key has the largest count" would still need a scan over all keys. Remembering the current maximum in one variable does not help either. If the key holding the maximum is decremented, nothing tells us which key is second, and finding it is another scan.

<details><summary>Brute force program</summary>

```c title="count_table_brute.c"
/* Brute force for the counter table: a plain array of (key, count) pairs.
   inc and dec scan for the key (O(n)); maxkey and minkey scan every count (O(n)). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXK 16
#define CAP 100

typedef struct {
    char name[CAP][MAXK];
    int count[CAP];
    int n;
} BTable;

void bt_init(BTable *t) { t->n = 0; }

static int bt_find(const BTable *t, const char *s)
{
    int i;
    for (i = 0; i < t->n; i++)
        if (strcmp(t->name[i], s) == 0)
            return i;
    return -1;
}

void bt_inc(BTable *t, const char *s)
{
    int i = bt_find(t, s);
    if (i < 0) {
        i = t->n++;
        strcpy(t->name[i], s);
        t->count[i] = 0;
    }
    t->count[i]++;
}

void bt_dec(BTable *t, const char *s)
{
    int i = bt_find(t, s), j;
    if (--t->count[i] == 0) {
        for (j = i + 1; j < t->n; j++) {
            strcpy(t->name[j - 1], t->name[j]);
            t->count[j - 1] = t->count[j];
        }
        t->n--;
    }
}

const char *bt_maxkey(const BTable *t)
{
    int i, best = 0;
    if (t->n == 0)
        return "";
    for (i = 1; i < t->n; i++)
        if (t->count[i] > t->count[best])
            best = i;
    return t->name[best];
}

const char *bt_minkey(const BTable *t)
{
    int i, best = 0;
    if (t->n == 0)
        return "";
    for (i = 1; i < t->n; i++)
        if (t->count[i] < t->count[best])
            best = i;
    return t->name[best];
}

int main(void)
{
    BTable t;
    bt_init(&t);
    bt_inc(&t, "cat");
    bt_inc(&t, "dog");
    bt_inc(&t, "cat");
    bt_inc(&t, "owl");
    printf("max %s, min %s\n", bt_maxkey(&t), bt_minkey(&t));
    bt_inc(&t, "cat");
    bt_inc(&t, "dog");
    bt_dec(&t, "cat");
    printf("max %s, min %s\n", bt_maxkey(&t), bt_minkey(&t));
    bt_dec(&t, "owl");
    printf("max %s, min %s\n", bt_maxkey(&t), bt_minkey(&t));
    bt_dec(&t, "dog");
    bt_dec(&t, "dog");
    printf("max %s, min %s\n", bt_maxkey(&t), bt_minkey(&t));
    bt_dec(&t, "cat");
    bt_dec(&t, "cat");
    printf("max \"%s\", min \"%s\"\n", bt_maxkey(&t), bt_minkey(&t));
    return 0;
}
```

```text output-of="count_table_brute.c"
max cat, min dog
max cat, min owl
max cat, min cat
max cat, min cat
max "", min ""
```

</details>

### The key observation {#lc432-idea}

Group the keys by count: all keys with count 1 form one group, all keys with count 2 form the next group, and so on. A count changes by exactly 1 in each call, so a key only ever moves to the neighbouring group, from count $c$ to $c + 1$ or to $c - 1$. If the groups sit in a doubly linked list in increasing order of count, a move is a step to the next or the previous group in the list.

Three consequences follow, and they are what an interviewer wants to hear.

- The neighbour of a group is one pointer away, so moving a key needs no search through the groups. If the neighbouring group is missing, it is created between the two groups it belongs between. If the key leaves a group empty, the group is removed from the list.
- The smallest count is in the first group and the largest in the last group. `minkey` and `maxkey` read the two ends of the list.
- A hash map from key to its node gives the node in $O(1)$ on average, and the node points to its group. The key stores no count of its own, because its count is the count of its group.

The invariant is that the group list is strictly increasing in count, that it never holds an empty group, and that every key is in exactly one group. The two sentinel groups `head` and `tail` mark the ends, and `head` plays the role of "count 0" for a key that is new.

<Quiz id="q1" />

### The solution in C {#lc432-code}

The code uses three pieces: a node for a key, a node for a group, and the table itself. A key sits in a doubly linked list inside its group, and it also hangs on a chain of its hash bucket. The table has 11 buckets, which is small enough to see collisions in the trace.

```c id="lc432-core"
typedef struct Group Group;
typedef struct Key Key;

struct Key {
    char name[MAXK];
    Group *g;            /* the group it sits in */
    Key *prev, *next;    /* its place in the group */
    Key *hnext;          /* next key in the hash chain */
};

struct Group {           /* all keys with one count */
    int count;
    Key *first;          /* its keys, newest first */
    Group *prev, *next;  /* neighbours by count */
};

typedef struct {
    Group head, tail;    /* sentinels, counts go up */
    Key *chain[M];
} CTable;
```

`Key` has two sets of links: `prev` and `next` for its place in the group, and `hnext` for the bucket chain. `Group` has its count, the first key of its members, and `prev` and `next` for the neighbouring groups. The table holds the two sentinel groups and the array of bucket heads. The hash function, `ct_init`, `find` (a walk along one bucket chain) and `ct_free` follow the chaining code from the hashing chapter, and they are in the Full program box below, together with the remaining operations in full.

Two helpers create a group and put a key into it.

```c id="lc432-core-2"
/* a new empty group with this count, right after p */
static Group *group_after(Group *p, int count)
{
    Group *g = (Group *)malloc(sizeof(Group));
    if (g == NULL) exit(1);
    g->count = count;
    g->first = NULL;
    g->prev = p;
    g->next = p->next;
    p->next->prev = g;
    p->next = g;
    return g;
}

/* k joins group g at the front */
static void attach(Key *k, Group *g)
{
    k->g = g;
    k->prev = NULL;
    k->next = g->first;
    if (g->first != NULL)
        g->first->prev = k;
    g->first = k;
}
```

`group_after(p, count)` makes an empty group with the given count and links it right after the group `p` with four pointer writes. `attach` puts a key at the front of a group, which also means that the newest key of a group is the one the queries return.

Taking a key out of a group is the reverse step, and it also removes a group that becomes empty.

```c id="lc432-core-3"
/* k leaves its group; an empty group is freed */
static void detach(Key *k)
{
    Group *g = k->g;
    if (k->prev != NULL)
        k->prev->next = k->next;
    else
        g->first = k->next;
    if (k->next != NULL)
        k->next->prev = k->prev;
    if (g->first == NULL) {
        g->prev->next = g->next;
        g->next->prev = g->prev;
        free(g);
    }
}
```

The first `if` repairs the two links around the key. A key at the front of its group has no `prev`, so the group's `first` pointer is updated instead. The second `if` repairs the links of the neighbouring groups when the group has no members left, and then frees the group. This is the same two-write unlink as in [deleting a node you already hold](/doubly-linked-lists-one-step-at-a-time#delete), applied once to the key and once to the group.

Now the two update operations. `ct_inc` first finds the key.

```c id="lc432-core-4"
void ct_inc(CTable *t, const char *s)
{
    Key *k = find(t, s);
    Group *g, *nx;
    if (k == NULL) {             /* a new key */
        unsigned h = hash(s);
        k = (Key *)malloc(sizeof(Key));
        if (k == NULL) exit(1);
        strcpy(k->name, s);
        k->hnext = t->chain[h];
        t->chain[h] = k;
        g = &t->head;            /* count 0 */
        k->g = NULL;
    } else
        g = k->g;
    nx = g->next;
    if (nx == &t->tail || nx->count != g->count + 1)
        nx = group_after(g, g->count + 1);
    if (k->g != NULL)
        detach(k);
    attach(k, nx);
}
```

For a new key, the code allocates a node, puts it at the front of its bucket chain and starts from `head`, the group of count 0. For an existing key it starts from the key's own group. In both cases `nx` is the group after the starting one. If `nx` does not have the count one larger, the code makes the group with `group_after`. This step happens before `detach` because `detach` may free the old group, and its `next` pointer is needed first. A new key has no group yet, so only an existing key is detached.

`ct_dec` is the mirror image, with the extra case of a key that disappears.

```c id="lc432-core-5"
/* s must be in the table */
void ct_dec(CTable *t, const char *s)
{
    Key *k = find(t, s), **pp;
    Group *g = k->g, *pv;
    if (g->count > 1) {
        pv = g->prev;
        if (pv == &t->head || pv->count != g->count - 1)
            pv = group_after(pv, g->count - 1);
        detach(k);
        attach(k, pv);
        return;
    }
    detach(k);                   /* count 1 -> 0: gone */
    pp = &t->chain[hash(s)];
    while (*pp != k)
        pp = &(*pp)->hnext;
    *pp = k->hnext;
    free(k);
}
```

When the count is above 1, the target group is the previous one, created after the group before it if it is missing. When the count is 1, the key is detached, then removed from its bucket chain by walking with a pointer to the link that points at it (`pp`), and freed. The walk with `pp` removes the key from the head and from the middle of a chain with the same lines.

The queries read the two ends of the group list.

```c id="lc432-core-6"
const char *ct_maxkey(const CTable *t)
{
    const Group *g = t->tail.prev;
    return g == &t->head ? "" : g->first->name;
}

const char *ct_minkey(const CTable *t)
{
    const Group *g = t->head.next;
    return g == &t->tail ? "" : g->first->name;
}
```

The group before `tail` is the last group, and the group after `head` is the first. When the list is empty, these are the sentinels themselves, and the functions return the empty string.


<details><summary>Full program</summary>

```c title="count_table.c"
/* A counter table that always knows its least and most counted key.
   inc(key): count + 1 (a new key starts at 1); dec(key): count - 1, a key
   at 0 leaves the table; maxkey() / minkey(): any key with the largest /
   smallest count, "" when the table is empty. Every operation O(1) on
   average: a hash map from key to its node, and a doubly linked list of
   count groups kept in increasing order of count. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXK 16          /* longest key, with the '\0' */
#define M 11             /* hash buckets */

typedef struct Group Group;
typedef struct Key Key;

struct Key {
    char name[MAXK];
    Group *g;            /* the group it sits in */
    Key *prev, *next;    /* its place in the group */
    Key *hnext;          /* next key in the hash chain */
};

struct Group {           /* all keys with one count */
    int count;
    Key *first;          /* its keys, newest first */
    Group *prev, *next;  /* neighbours by count */
};

typedef struct {
    Group head, tail;    /* sentinels, counts go up */
    Key *chain[M];
} CTable;

static unsigned hash(const char *s)
{
    unsigned h = 0;
    while (*s != '\0')
        h = h * 31u + (unsigned char)*s++;
    return h % M;
}

void ct_init(CTable *t)
{
    int i;
    t->head.count = 0;
    t->head.first = NULL;
    t->head.prev = NULL;
    t->head.next = &t->tail;
    t->tail.count = 0;
    t->tail.first = NULL;
    t->tail.prev = &t->head;
    t->tail.next = NULL;
    for (i = 0; i < M; i++)
        t->chain[i] = NULL;
}

static Key *find(const CTable *t, const char *s)
{
    Key *k = t->chain[hash(s)];
    while (k != NULL && strcmp(k->name, s) != 0)
        k = k->hnext;
    return k;
}

/* a new empty group with this count, right after p */
static Group *group_after(Group *p, int count)
{
    Group *g = (Group *)malloc(sizeof(Group));
    if (g == NULL) exit(1);
    g->count = count;
    g->first = NULL;
    g->prev = p;
    g->next = p->next;
    p->next->prev = g;
    p->next = g;
    return g;
}

/* k joins group g at the front */
static void attach(Key *k, Group *g)
{
    k->g = g;
    k->prev = NULL;
    k->next = g->first;
    if (g->first != NULL)
        g->first->prev = k;
    g->first = k;
}

/* k leaves its group; an empty group is freed */
static void detach(Key *k)
{
    Group *g = k->g;
    if (k->prev != NULL)
        k->prev->next = k->next;
    else
        g->first = k->next;
    if (k->next != NULL)
        k->next->prev = k->prev;
    if (g->first == NULL) {
        g->prev->next = g->next;
        g->next->prev = g->prev;
        free(g);
    }
}

void ct_inc(CTable *t, const char *s)
{
    Key *k = find(t, s);
    Group *g, *nx;
    if (k == NULL) {             /* a new key */
        unsigned h = hash(s);
        k = (Key *)malloc(sizeof(Key));
        if (k == NULL) exit(1);
        strcpy(k->name, s);
        k->hnext = t->chain[h];
        t->chain[h] = k;
        g = &t->head;            /* count 0 */
        k->g = NULL;
    } else
        g = k->g;
    nx = g->next;
    if (nx == &t->tail || nx->count != g->count + 1)
        nx = group_after(g, g->count + 1);
    if (k->g != NULL)
        detach(k);
    attach(k, nx);
}

/* s must be in the table */
void ct_dec(CTable *t, const char *s)
{
    Key *k = find(t, s), **pp;
    Group *g = k->g, *pv;
    if (g->count > 1) {
        pv = g->prev;
        if (pv == &t->head || pv->count != g->count - 1)
            pv = group_after(pv, g->count - 1);
        detach(k);
        attach(k, pv);
        return;
    }
    detach(k);                   /* count 1 -> 0: gone */
    pp = &t->chain[hash(s)];
    while (*pp != k)
        pp = &(*pp)->hnext;
    *pp = k->hnext;
    free(k);
}

const char *ct_maxkey(const CTable *t)
{
    const Group *g = t->tail.prev;
    return g == &t->head ? "" : g->first->name;
}

const char *ct_minkey(const CTable *t)
{
    const Group *g = t->head.next;
    return g == &t->tail ? "" : g->first->name;
}

void ct_free(CTable *t)
{
    Group *g = t->head.next, *gn;
    while (g != &t->tail) {
        Key *k = g->first, *kn;
        while (k != NULL) {
            kn = k->next;
            free(k);
            k = kn;
        }
        gn = g->next;
        free(g);
        g = gn;
    }
    ct_init(t);
}

int main(void)
{
    CTable t;
    ct_init(&t);
    ct_inc(&t, "cat");
    ct_inc(&t, "dog");
    ct_inc(&t, "cat");
    ct_inc(&t, "owl");
    printf("max %s, min %s\n", ct_maxkey(&t), ct_minkey(&t));
    ct_inc(&t, "cat");
    ct_inc(&t, "dog");
    ct_dec(&t, "cat");
    printf("max %s, min %s\n", ct_maxkey(&t), ct_minkey(&t));
    ct_dec(&t, "owl");
    printf("max %s, min %s\n", ct_maxkey(&t), ct_minkey(&t));
    ct_dec(&t, "dog");
    ct_dec(&t, "dog");
    printf("max %s, min %s\n", ct_maxkey(&t), ct_minkey(&t));
    ct_dec(&t, "cat");
    ct_dec(&t, "cat");
    printf("max \"%s\", min \"%s\"\n", ct_maxkey(&t), ct_minkey(&t));
    ct_free(&t);
    return 0;
}
```

</details>

```text id="lc432-out" output-of="count_table.c"
max cat, min owl
max cat, min owl
max cat, min cat
max cat, min cat
max "", min ""
```

<SeeLink src="verify/see/count_table.c" output="lc432-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc432-trace}

The output above has one line for each of the five places in the sequence where a query is made. The first line, after `inc(owl)`, shows the tie described earlier: this table answers `owl` for the minimum, where the plain array version answers `dog`, and both are correct.

The trace below prints the group list after every call as `[count: keys]`, with the newest key first. Reading it in order:

1. `inc(cat)`, `inc(dog)`: `cat` is new and makes group 1, since `head` has no successor with count 1. Then `dog` is new and joins the existing group 1 at its front. The list is `[1: dog cat]`.
2. `inc(cat)`: the count of `cat` goes from 1 to 2. Group 2 does not exist, so it is created after group 1, and `cat` moves into it. The list is `[1: dog] [2: cat]`.
3. `inc(owl)`: `owl` is new and joins group 1 in front of `dog`. The map shows that `dog` and `owl` share bucket 6, a chain of two keys. `maxkey` reads the last group and returns `cat`, and `minkey` reads the first group and returns `owl`, the newest key of group 1.
4. `inc(cat)`: the count goes from 2 to 3. Group 3 is created, `cat` moves, and group 2 is empty, so it is freed. `inc(dog)` then moves `dog` from group 1 to a new group 2, giving `[1: owl] [2: dog] [3: cat]`.
5. `dec(cat)`: the count goes from 3 to 2. Group 2 exists, so `cat` joins it, and group 3 is freed. The list is `[1: owl] [2: cat dog]`, and the queries again say `cat` and `owl`.
6. `dec(owl)`: the count goes from 1 to 0. The key leaves its group and its bucket chain, and group 1 is freed. One group remains, `[2: cat dog]`, so `minkey` and `maxkey` both return `cat`.
7. `dec(dog)` makes a group 1 before group 2, since the previous group is the head sentinel, and `dec(dog)` again removes `dog` for good. Only `cat` is left in group 2.
8. `dec(cat)` moves `cat` into a new group 1 and frees group 2, and the last `dec(cat)` removes it. The list is empty, and both queries return the empty string.

Groups 2 and 3 were created and freed more than once during the run. The list never keeps an empty group, which is what makes the ends reliable.

<Quiz id="q3" />

<details><summary>Trace of the run</summary>

```text id="lc432-trace" output-of="count_table_trace.c"
init
  groups: (empty)
  map (M=11):
inc(cat): new key, hash 10, no group 1 yet: make it after head
  groups: [1: cat]
  map (M=11): [10]cat->count 1
inc(dog): new key, hash 6, group 1 exists
  groups: [1: dog cat]
  map (M=11): [6]dog->count 1 [10]cat->count 1
inc(cat): count 1 -> 2, no group 2: make it after group 1
  groups: [1: dog] [2: cat]
  map (M=11): [6]dog->count 1 [10]cat->count 2
inc(owl): new key, hash 6, group 1 exists
  groups: [1: owl dog] [2: cat]
  map (M=11): [6]owl->count 1 [6]dog->count 1 [10]cat->count 2
maxkey() = cat (first key of the last group, count 2), minkey() = owl (first key of the first group, count 1)
inc(cat): count 2 -> 3, no group 3: make it after group 2, group 2 empties and is freed
  groups: [1: owl dog] [3: cat]
  map (M=11): [6]owl->count 1 [6]dog->count 1 [10]cat->count 3
inc(dog): count 1 -> 2, no group 2: make it after group 1
  groups: [1: owl] [2: dog] [3: cat]
  map (M=11): [6]owl->count 1 [6]dog->count 2 [10]cat->count 3
dec(cat): count 3 -> 2, group 2 exists, group 3 empties and is freed
  groups: [1: owl] [2: cat dog]
  map (M=11): [6]owl->count 1 [6]dog->count 2 [10]cat->count 2
maxkey() = cat (first key of the last group, count 2), minkey() = owl (first key of the first group, count 1)
dec(owl): count 1 -> 0, key leaves the table and its chain, group 1 empties and is freed
  groups: [2: cat dog]
  map (M=11): [6]dog->count 2 [10]cat->count 2
maxkey() = cat (first key of the last group, count 2), minkey() = cat (first key of the first group, count 2)
dec(dog): count 2 -> 1, no group 1: make it before group 2
  groups: [1: dog] [2: cat]
  map (M=11): [6]dog->count 1 [10]cat->count 2
dec(dog): count 1 -> 0, key leaves the table and its chain, group 1 empties and is freed
  groups: [2: cat]
  map (M=11): [10]cat->count 2
maxkey() = cat (first key of the last group, count 2), minkey() = cat (first key of the first group, count 2)
dec(cat): count 2 -> 1, no group 1: make it before group 2, group 2 empties and is freed
  groups: [1: cat]
  map (M=11): [10]cat->count 1
dec(cat): count 1 -> 0, key leaves the table and its chain, group 1 empties and is freed
  groups: (empty)
  map (M=11):
maxkey() = "" and minkey() = "": the list is empty
```

</details>

### Cost and edge cases {#lc432-cost}

Each operation does a fixed number of steps apart from two searches.

- The hash of a key reads its letters once. Keys have at most 15 letters, so this is a constant.
- `find` walks one bucket chain. With a table that grows with the number of keys, a chain has $O(1)$ keys on average, which is the usual expected cost of [chaining](/hashing#load-factor). In the worst case all keys collide in one bucket and the walk takes $O(n)$.
- `group_after`, `attach` and `detach` each do a constant number of pointer writes, plus at most one `malloc` or `free`.
- `maxkey` and `minkey` follow two pointers.

So `inc` and `dec` take $O(1)$ expected time, and the queries take $O(1)$ time. The space is one key node for each key, one group for each distinct count, which is at most $n$ groups, and the bucket array, so $O(n + M)$ for $M$ buckets. Compared with the brute force, which takes $O(n)$ for every operation, the only price is the extra memory for the groups.

A balanced search tree keyed by count would give $O(\log n)$ for everything. The list does better because a count moves by exactly 1, so the target group is always the neighbour and no search is needed. For general priority changes, where a key can jump to any value, this does not apply and $O(\log n)$ is the usual bound.

Edge cases to check by hand:

- An empty table answers the empty string for both queries, before any call and after the last `dec`.
- With one key, the key is both the maximum and the minimum.
- When all counts are equal there is a single group, and any of its keys is a correct answer.
- A decrement that makes a count 0 must also remove the key from its bucket chain. A key left in the chain would be found later and point into freed memory.
- Keys that share a bucket form a chain, and `dec` has to unlink from the head or from the middle of it.
- A key of the maximum length of 15 letters fits in the 16 bytes of `name`.

> [!NOTE] Interview corner
> **Say aloud.** A hash map alone gives a count in $O(1)$ but not the extremes, and one stored maximum breaks when that key is decremented. Counts change by 1, so I keep the keys in groups by count, in a doubly linked list sorted by count. A key moves only to the neighbouring group, and the two ends of the list are the minimum and the maximum. The invariant is that the groups are strictly increasing in count and none is empty.
>
> **Follow-ups.** What if `dec` may be called with an absent key: return as soon as `find` gives `NULL`. How to return all keys with the largest count: walk the key list of the last group, which costs time proportional to the answer. What if increments are not 1: the neighbour trick fails and a balanced tree or a heap with $O(\log n)$ operations is the fallback. How does this relate to the LFU cache: the cache uses the same count groups and adds a recency order inside each group to choose the key to evict. How to make it safe for threads: one lock around the table, or a lock for each group.
>
> **Classic mistakes.** Storing a count in the key as well as in the group, so that the two drift apart. Forgetting to free an emptied group, after which a query reads the first key of an empty group. Creating a group when the neighbour already exists, which gives two groups with one count. Detaching before the new group is made in `inc`, which may free the group whose `next` is still needed. Forgetting to remove a dying key from its hash chain. Comparing the key returned with the one a reference program returns in a test, when any key with the extreme count is correct.

<Quiz id="q4" />

## Hash map for lookup, count groups for order {#summary}

The table stores each key once, in a hash chain for lookup and in a doubly linked group for order. A call changes a count by 1, so a key steps to the neighbouring group, which is created when it is missing and freed when it empties. The first group holds the smallest count, the last group holds the largest, and the two queries read those ends in constant time.

For practice, change `maxkey` so that it returns every key with the largest count in time proportional to their number. Then write a function that prints the groups from the smallest count to the largest and compare its output with the trace above.

<Quiz id="q5" />
