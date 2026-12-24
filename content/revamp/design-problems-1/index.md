---
title: "Design 1: Allowing Messages by Time Gap and Building a Hash Map"
slug: "design-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two small design problems solved with a struct and a few functions: a logger that lets each message print once in ten seconds, and a hash map built on one array with linear probing and tombstones."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 67
teaches: [lc359-logger-rate-limiter, lc706-design-hashmap]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing]
merged_from: []
---

A design problem asks for a small data structure instead of a single function. You write a struct that holds some state and one function for each operation, and the state survives from one call to the next. The chapters on [hashing](/hashing#chaining) and [open addressing](/open-addressing#linear-probing) showed how a key becomes a slot: take the key modulo the table size $M$, then either hang a chain on that slot or probe forward to the next free slot. A search in an open-addressing table stops at an empty slot, and a deleted key leaves a marker called a [tombstone](/open-addressing#deletion) so that the search can walk over it. Both problems below use these ideas. The first is a logger that lets a message print only once in 10 seconds, and the second builds a hash map for whole numbers on top of two plain arrays.

## How to recognise this pattern {#recognise}

A problem belongs to this pattern when the statement has these signs.

- It asks you to design a class or a data structure with a list of operations. In C this becomes a struct and a function per operation, with the state kept between calls.
- A cost is asked for each operation, usually $O(1)$ on average, instead of for one run over the whole input.
- The right structure follows from the operations. Finding by key suggests a hash map, order suggests a list or an array, and "the latest" of something suggests storing one number per key.
- When one structure cannot serve every operation, two structures are combined and kept in step with each other.

A one-shot function over an array, where nothing has to be remembered between calls, is a different pattern. In an interview, start by listing the operations, the limits on the calls, and what must be remembered from one call to the next.

## A message once in 10 seconds {#lc359}

Practise it on LeetCode: 359. Logger Rate Limiter.

A logger receives calls `allow(t, msg)`. Here `t` is the time in seconds, never smaller than the time of the previous call, and `msg` is a short word of at most 31 letters. The call returns 1 when the message may be printed and 0 when it must be skipped because the same message was printed less than 10 seconds ago. A print at time $s$ blocks that message from time $s$ up to time $s + 9$, and at time $s + 10$ it may print again. Different messages never affect each other.

Our example uses these nine calls, in order: (0, alarm), (3, alarm), (5, backup), (9, alarm), (10, alarm), (12, backup), (15, backup), (18, alarm), (20, alarm). The alarm message prints at time 0, so the calls at times 3 and 9 are too soon, the call at time 10 is exactly 10 seconds later and prints, and the call at time 18 is skipped before the final print at time 20. The backup message prints at times 5 and 15 and is skipped at time 12. The answers are print, skip, print, skip, print, skip, print, skip, print, which is 5 prints and 4 skips.

### Brute force {#lc359-brute}

The direct method keeps every message it has printed together with its time. On each call it scans the whole list and looks for the same message printed less than 10 seconds ago. If it finds one the call is skipped, otherwise the message is appended to the list and printed. This is correct, but a call costs $O(P)$ when $P$ prints are stored, and the list grows for as long as the program runs. For 10000 calls the scans add up to about 50 million string comparisons.

<details><summary>Brute force program</summary>

```c title="rate_log_brute.c"
#include <stdio.h>
#include <string.h>

#define GAP 10
#define MAXP 4096

/* The brute force keeps every message it
   printed, with its time, and scans the
   whole list on each call: cost O(P). */
typedef struct {
    int t;
    char msg[32];
} Print;

typedef struct {
    Print p[MAXP];
    int n;
} BruteLog;

void brute_init(BruteLog *b)
{
    b->n = 0;
}

int brute_allow(BruteLog *b, int t,
                const char *msg)
{
    int i;
    for (i = 0; i < b->n; i++)
        if (strcmp(b->p[i].msg, msg) == 0 &&
            t - b->p[i].t < GAP)
            return 0;
    b->p[b->n].t = t;
    strcpy(b->p[b->n].msg, msg);
    b->n++;
    return 1;
}

int main(void)
{
    static BruteLog b;
    static const int t[9] =
        {0, 3, 5, 9, 10, 12, 15, 18, 20};
    static const char *m[9] =
        {"alarm", "alarm", "backup", "alarm", "alarm",
         "backup", "backup", "alarm", "alarm"};
    int i;
    brute_init(&b);
    for (i = 0; i < 9; i++)
        printf("t=%2d %-6s -> %s\n", t[i], m[i],
               brute_allow(&b, t[i], m[i]) ? "print" : "skip");
    return 0;
}
```

```text output-of="rate_log_brute.c"
t= 0 alarm  -> print
t= 3 alarm  -> skip
t= 5 backup -> print
t= 9 alarm  -> skip
t=10 alarm  -> print
t=12 backup -> skip
t=15 backup -> print
t=18 alarm  -> skip
t=20 alarm  -> print
```

</details>

### The key observation {#lc359-idea}

The times never go backwards, so for each message only its last print matters. An older print is earlier than the last one, so if the last print is already far enough in the past, the older ones are too. Instead of a log of everything, the logger keeps one number per distinct message: `until`, the time from which the message may print again, which equals the last print time plus 10.

A call then becomes a lookup in a hash map from message to `until`. If the message is new, or if `t >= until`, the call prints and sets `until = t + 10`. Otherwise it skips and leaves `until` as it is. The map takes strings as keys, so the hash function walks over the letters. Each call is expected to cost $O(1)$, and the memory grows with the number of distinct messages and not with the number of calls.

### The solution in C {#lc359-code}

The program has four parts. An `Entry` holds one message, its `until` value and a pointer to the next entry of the same bucket, so the buckets are chains as in [separate chaining](/hashing#chaining). The `Logger` is an array of 101 bucket pointers. The function `hash_str` computes `h = h * 31 + letter` over the characters of the word and returns the result modulo 101, the same style of [string hash](/hashing#string-hashing) as in the hashing chapter. The function `logger_allow` is the operation. It finds the bucket, walks the chain with `strcmp` until it meets the message or the end, and has three outcomes. When the message is missing it makes a new entry at the head of the chain, copying the word with `strcpy` because the caller's buffer may change later, and falls through to the print. When the entry exists and `t < e->until` it returns 0 at once, without touching `until`. Otherwise it sets `e->until = t + GAP` and returns 1. The block below is `logger_allow`, the function that carries the idea.

```c id="lc359-core"
/* 1 if msg may be printed at time t,
   0 if it printed less than GAP ago */
int logger_allow(Logger *g, int t,
                 const char *msg)
{
    unsigned b = hash_str(msg);
    Entry *e = g->bucket[b];
    while (e != NULL && strcmp(e->msg, msg) != 0)
        e = e->next;
    if (e == NULL) {            /* new message */
        e = (Entry *)malloc(sizeof(Entry));
        if (e == NULL) exit(1);
        strcpy(e->msg, msg);
        e->next = g->bucket[b];
        g->bucket[b] = e;
    } else if (t < e->until) {
        return 0;               /* too soon */
    }
    e->until = t + GAP;
    return 1;
}
```

<details><summary>Full program</summary>

```c title="rate_log.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NB 101            /* buckets */
#define GAP 10            /* seconds */
#define MAXLEN 31

/* One entry per distinct message: the
   time from which it may print again.
   Entries of one bucket form a chain. */
typedef struct Entry {
    char msg[MAXLEN + 1];
    int until;
    struct Entry *next;
} Entry;

typedef struct {
    Entry *bucket[NB];
} Logger;

void logger_init(Logger *g)
{
    int b;
    for (b = 0; b < NB; b++)
        g->bucket[b] = NULL;
}

static unsigned hash_str(const char *s)
{
    unsigned h = 0;
    while (*s != '\0')
        h = h * 31u + (unsigned char)*s++;
    return h % NB;
}

/* 1 if msg may be printed at time t,
   0 if it printed less than GAP ago */
int logger_allow(Logger *g, int t,
                 const char *msg)
{
    unsigned b = hash_str(msg);
    Entry *e = g->bucket[b];
    while (e != NULL && strcmp(e->msg, msg) != 0)
        e = e->next;
    if (e == NULL) {            /* new message */
        e = (Entry *)malloc(sizeof(Entry));
        if (e == NULL) exit(1);
        strcpy(e->msg, msg);
        e->next = g->bucket[b];
        g->bucket[b] = e;
    } else if (t < e->until) {
        return 0;               /* too soon */
    }
    e->until = t + GAP;
    return 1;
}

void logger_free(Logger *g)
{
    int b;
    Entry *e, *nx;
    for (b = 0; b < NB; b++)
        for (e = g->bucket[b]; e != NULL; e = nx) {
            nx = e->next;
            free(e);
        }
}

int main(void)
{
    Logger g;
    static const int t[9] =
        {0, 3, 5, 9, 10, 12, 15, 18, 20};
    static const char *m[9] =
        {"alarm", "alarm", "backup", "alarm", "alarm",
         "backup", "backup", "alarm", "alarm"};
    int i;
    logger_init(&g);
    for (i = 0; i < 9; i++)
        printf("t=%2d %-6s -> %s\n", t[i], m[i],
               logger_allow(&g, t[i], m[i]) ? "print" : "skip");
    logger_free(&g);
    return 0;
}
```

</details>

```text id="lc359-out" output-of="rate_log.c"
t= 0 alarm  -> print
t= 3 alarm  -> skip
t= 5 backup -> print
t= 9 alarm  -> skip
t=10 alarm  -> print
t=12 backup -> skip
t=15 backup -> print
t=18 alarm  -> skip
t=20 alarm  -> print
```

<SeeLink src="verify/see/rate_log.c" output="lc359-out" label="Step through this in See" />

### Trace on our example {#lc359-trace}

The trace prints the bucket, the comparison with `until`, and the whole map after every call. The word alarm hashes to bucket 65 and the word backup to bucket 28, so only two of the 101 buckets are ever used in this example.

- Time 0, alarm: bucket 65 is empty, so the message is new. It prints and `until` becomes $0 + 10 = 10$.
- Time 3, alarm: $3 < 10$, so the call is skipped and `until` stays 10.
- Time 5, backup: bucket 28 is empty. It prints and `until` becomes $5 + 10 = 15$.
- Time 9, alarm: $9 < 10$, skipped.
- Time 10, alarm: now $10 \ge 10$, so it prints and `until` becomes $10 + 10 = 20$.
- Time 12, backup: $12 < 15$, skipped.
- Time 15, backup: $15 \ge 15$, so it prints and `until` becomes 25.
- Time 18, alarm: $18 < 20$, skipped.
- Time 20, alarm: $20 \ge 20$, so it prints and `until` becomes 30.

The two final entries are alarm with `until` 30 and backup with `until` 25. The equal signs in the tests at times 10, 15 and 20 are what the rule "10 seconds later may print again" requires.

<details><summary>Trace of the run</summary>

```text id="lc359-trace" output-of="rate_log_trace.c"
allow(0, alarm): bucket 65, not in the map -> print
  until = 0 + 10 = 10
  map: [65]alarm:until=10
allow(3, alarm): bucket 65, until=10, 3 < 10 -> skip
  map: [65]alarm:until=10
allow(5, backup): bucket 28, not in the map -> print
  until = 5 + 10 = 15
  map: [28]backup:until=15 [65]alarm:until=10
allow(9, alarm): bucket 65, until=10, 9 < 10 -> skip
  map: [28]backup:until=15 [65]alarm:until=10
allow(10, alarm): bucket 65, until=10, 10 >= 10 -> print
  until = 10 + 10 = 20
  map: [28]backup:until=15 [65]alarm:until=20
allow(12, backup): bucket 28, until=15, 12 < 15 -> skip
  map: [28]backup:until=15 [65]alarm:until=20
allow(15, backup): bucket 28, until=15, 15 >= 15 -> print
  until = 15 + 10 = 25
  map: [28]backup:until=25 [65]alarm:until=20
allow(18, alarm): bucket 65, until=20, 18 < 20 -> skip
  map: [28]backup:until=25 [65]alarm:until=20
allow(20, alarm): bucket 65, until=20, 20 >= 20 -> print
  until = 20 + 10 = 30
  map: [28]backup:until=25 [65]alarm:until=30
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc359-cost}

Computing the hash takes time proportional to the length of the word, at most 31 letters, which is a constant. The chain walk looks at the entries of one bucket. With $d$ distinct messages in 101 buckets the load factor is $\alpha = d / 101$, and the expected chain length is about $\alpha$ for a miss, so while $d$ stays near a hundred the walk is a few comparisons. A logger that expects many more messages would grow the table, as in [rehashing](/hashing#rehashing). After the walk there is one comparison and one write. Each call is therefore $O(1)$ expected. If every message landed in one bucket the walk would cost $O(d)$. The memory is one entry per distinct message, which is $O(d)$ and does not depend on how many calls were made, while the brute force grows with the number of prints.

Edge cases:

- The same second twice: the second call has $t < until$, so it is skipped. Exactly 10 seconds later the message prints, and 9 seconds later it is skipped.
- A skip must not move `until`. For a message that is called at times 0, 2, 4, 6, 8 and 10, the print at time 0 sets `until` to 10, the four skips leave it there, and the call at time 10 prints.
- Two messages in one bucket do not disturb each other. The words backup and smtp both hash to bucket 28, and the chain walk with `strcmp` keeps their entries apart.
- A one-letter message, a very large gap between calls, and a run with no calls at all need no special code.

> [!NOTE] Interview corner
> **What to say aloud.** "The timestamps never decrease, so for each message only its last print matters. I keep a hash map from message to the time at which it may print again. A call looks the message up, prints if it is new or if `t` has reached that time, and then stores `t + 10`. A skip changes nothing. Each call is $O(1)$ expected and the memory is one entry per distinct message."
>
> **Usual follow-ups.** Bounding the memory: keep a queue of (time, message) pairs for the last 10 seconds together with a set of the messages in it, and pop the front while its time is at most `t - 10`, which works because the times are non-decreasing. Timestamps that can arrive out of order. Rate limiting in servers, where a counter per time window or a token bucket does the same job for a limit of several calls instead of one. A logger shared by many machines, where the map has to live in a shared store.
>
> **Classic mistakes.** Testing `t - last > 10`, which is off by one because a message exactly 10 seconds later must print; moving `until` on a skip, so that a message that is called often never prints again; comparing strings with `==` instead of `strcmp`; storing the caller's pointer instead of a copy of the word; and keeping the whole log.

<Quiz id="q2" />

## A hash map built on one array {#lc706}

Practise it on LeetCode: 706. Design HashMap.

Build a map from whole-number keys to whole-number values, both 0 or more, with three operations. `put(key, value)` stores the pair or replaces the value of an existing key. `get(key)` returns the value, or $-1$ when the key is absent. `remove(key)` deletes the key if it is there and does nothing otherwise. Keys go up to a million and there are at most 10000 calls. No library map may be used; the structure is a plain array with open addressing and linear probing.

Our example uses a small table of 11 slots so that keys collide. The calls are put(5, 50), put(16, 160), put(27, 270), get(16), remove(16), get(27), put(38, 380), get(38), get(16), put(5, 55), get(5) and remove(99). The keys 5, 16, 27 and 38 all have the home slot $k \bmod 11 = 5$, which is deliberate. The gets return 160, 270, 380, $-1$ and 55, and at the end the map holds 3 keys.

### Brute force {#lc706-brute}

The direct method keeps two plain arrays, one for keys and one for values, and a count $n$. Every operation scans all $n$ pairs to find the key, and `remove` moves the last pair into the hole. Each call costs $O(n)$, so 10000 calls cost up to about 50 million comparisons.

<details><summary>Brute force program</summary>

```c title="int_map_brute.c"
#include <stdio.h>

#define MAXK 20000

/* The brute force: two plain arrays, no
   hashing. Every call scans all n pairs,
   so each call costs O(n). */
typedef struct {
    int key[MAXK], val[MAXK];
    int n;
} BMap;

void bmap_init(BMap *b)
{
    b->n = 0;
}

static int bmap_scan(const BMap *b, int key)
{
    int i;
    for (i = 0; i < b->n; i++)
        if (b->key[i] == key)
            return i;
    return -1;
}

int bmap_get(const BMap *b, int key)
{
    int i = bmap_scan(b, key);
    return i < 0 ? -1 : b->val[i];
}

void bmap_put(BMap *b, int key, int val)
{
    int i = bmap_scan(b, key);
    if (i < 0)
        i = b->n++;
    b->key[i] = key;
    b->val[i] = val;
}

void bmap_remove(BMap *b, int key)
{
    int i = bmap_scan(b, key);
    if (i >= 0) {           /* last pair fills the hole */
        b->n--;
        b->key[i] = b->key[b->n];
        b->val[i] = b->val[b->n];
    }
}

int main(void)
{
    static BMap b;
    bmap_init(&b);
    bmap_put(&b, 5, 50);
    bmap_put(&b, 16, 160);
    bmap_put(&b, 27, 270);
    printf("get 16 -> %d\n", bmap_get(&b, 16));
    bmap_remove(&b, 16);
    printf("get 27 -> %d\n", bmap_get(&b, 27));
    bmap_put(&b, 38, 380);
    printf("get 38 -> %d\n", bmap_get(&b, 38));
    printf("get 16 -> %d\n", bmap_get(&b, 16));
    bmap_put(&b, 5, 55);
    printf("get 5 -> %d\n", bmap_get(&b, 5));
    bmap_remove(&b, 99);
    printf("%d keys\n", b.n);
    return 0;
}
```

```text output-of="int_map_brute.c"
get 16 -> 160
get 27 -> 270
get 38 -> 380
get 16 -> -1
get 5 -> 55
3 keys
```

</details>

### The key observation {#lc706-idea}

Hashing turns the scan into a jump. Because the keys are small whole numbers, the hash is the key itself and the home slot is `key % M`. A key that finds its home slot taken moves to the next slot, wrapping from the last slot to slot 0, and a search stops when it reaches an `EMPTY` slot, because a key that was inserted would have been placed before the first empty slot on its path.

Removal needs care. If `remove` wrote `EMPTY` into the slot, a later key that had been pushed past that slot would become unreachable, because its search would stop too early. So `remove` writes a tombstone, and a search walks over tombstones as if they were occupied. An insert may reuse the first tombstone on its path, but only after it has continued to an `EMPTY` slot and made sure that the key is not stored further along. If the table is kept less than half full, with $M$ a prime above twice the number of calls, every operation looks at a few slots and costs $O(1)$ expected. In the code `EMPTY` is $-1$ and the tombstone `GONE` is $-2$ in the key array; keys are 0 or more, so neither value can be a real key.

<Quiz id="q3" />

### The solution in C {#lc706-code}

The `Map` struct holds the number of slots `M`, the number of live keys `n`, and two arrays `key` and `val`. The function `map_init` allocates both arrays and marks every key slot `EMPTY`. The helper `find` starts at `key % M` and looks at the slots one after another. It returns -1 on an `EMPTY` slot, returns the slot number when it sees the key, and otherwise moves to `(s + 1) % M`. The loop runs at most $M$ times, so even a table with no `EMPTY` slot left ends the search. `map_get` calls `find` and returns the stored value, or $-1$ for a missing key. `map_put` walks the same path and has three outcomes. If it sees the key it overwrites the value and returns. It remembers the first `GONE` slot in the variable `tomb`. When it reaches an `EMPTY` slot the key is new, and it stores the pair in `tomb` if one was seen and in the empty slot otherwise. `map_remove` calls `find` and writes `GONE` into the slot it returns. The first block below is `find` with `map_get`, and the second is `map_put`.

```c id="lc706-core"
/* the slot holding key, or -1 */
static int find(const Map *h, int key)
{
    int i, s = key % h->M;
    for (i = 0; i < h->M; i++) {
        if (h->key[s] == EMPTY)
            return -1;      /* the run ended */
        if (h->key[s] == key)
            return s;
        s = (s + 1) % h->M; /* next slot */
    }
    return -1;
}

int map_get(const Map *h, int key)
{
    int s = find(h, key);
    return s < 0 ? -1 : h->val[s];
}
```

`map_put` is the operation that uses the tombstone, so it gets its own block.

```c id="lc706-core2"
void map_put(Map *h, int key, int val)
{
    int i, s = key % h->M, tomb = -1;
    for (i = 0; i < h->M; i++) {
        if (h->key[s] == key) {
            h->val[s] = val;    /* update */
            return;
        }
        if (h->key[s] == EMPTY)
            break;              /* key is new */
        if (h->key[s] == GONE && tomb < 0)
            tomb = s;           /* remember it */
        s = (s + 1) % h->M;
    }
    if (tomb >= 0)
        s = tomb;               /* reuse */
    else if (i == h->M)
        exit(1);                /* table full */
    h->key[s] = key;
    h->val[s] = val;
    h->n++;
}
```

<details><summary>Full program</summary>

```c title="int_map.c"
#include <stdio.h>
#include <stdlib.h>

#define EMPTY -1          /* never held a key */
#define GONE -2           /* a tombstone */

/* Open addressing with linear probing:
   every key lives in the array itself.
   Keys and values are 0 or more. */
typedef struct {
    int M, n;             /* slots, live keys */
    int *key, *val;
} Map;

void map_init(Map *h, int M)
{
    int i;
    h->M = M;
    h->n = 0;
    h->key = (int *)malloc(M * sizeof(int));
    h->val = (int *)malloc(M * sizeof(int));
    if (h->key == NULL || h->val == NULL)
        exit(1);
    for (i = 0; i < M; i++)
        h->key[i] = EMPTY;
}

/* the slot holding key, or -1 */
static int find(const Map *h, int key)
{
    int i, s = key % h->M;
    for (i = 0; i < h->M; i++) {
        if (h->key[s] == EMPTY)
            return -1;      /* the run ended */
        if (h->key[s] == key)
            return s;
        s = (s + 1) % h->M; /* next slot */
    }
    return -1;
}

int map_get(const Map *h, int key)
{
    int s = find(h, key);
    return s < 0 ? -1 : h->val[s];
}

void map_put(Map *h, int key, int val)
{
    int i, s = key % h->M, tomb = -1;
    for (i = 0; i < h->M; i++) {
        if (h->key[s] == key) {
            h->val[s] = val;    /* update */
            return;
        }
        if (h->key[s] == EMPTY)
            break;              /* key is new */
        if (h->key[s] == GONE && tomb < 0)
            tomb = s;           /* remember it */
        s = (s + 1) % h->M;
    }
    if (tomb >= 0)
        s = tomb;               /* reuse */
    else if (i == h->M)
        exit(1);                /* table full */
    h->key[s] = key;
    h->val[s] = val;
    h->n++;
}

void map_remove(Map *h, int key)
{
    int s = find(h, key);
    if (s >= 0) {
        h->key[s] = GONE;       /* not EMPTY */
        h->n--;
    }
}

void map_free(Map *h)
{
    free(h->key);
    free(h->val);
}

int main(void)
{
    Map h;
    map_init(&h, 11);
    map_put(&h, 5, 50);
    map_put(&h, 16, 160);
    map_put(&h, 27, 270);
    printf("get 16 -> %d\n", map_get(&h, 16));
    map_remove(&h, 16);
    printf("get 27 -> %d\n", map_get(&h, 27));
    map_put(&h, 38, 380);
    printf("get 38 -> %d\n", map_get(&h, 38));
    printf("get 16 -> %d\n", map_get(&h, 16));
    map_put(&h, 5, 55);
    printf("get 5 -> %d\n", map_get(&h, 5));
    map_remove(&h, 99);
    printf("%d keys\n", h.n);
    map_free(&h);
    return 0;
}
```

</details>

```text id="lc706-out" output-of="int_map.c"
get 16 -> 160
get 27 -> 270
get 38 -> 380
get 16 -> -1
get 5 -> 55
3 keys
```

<SeeLink src="verify/see/int_map.c" output="lc706-out" label="Step through this in See" />

### Trace on our example {#lc706-trace}

The trace prints the probe path before each call, then all 11 slots after it. A dot is an empty slot and an x is a tombstone.

- put(5, 50): the home slot 5 is empty, so the pair goes there.
- put(16, 160): the home slot 5 holds key 5, so the probe moves to slot 6, which is empty.
- put(27, 270): slots 5 and 6 are taken, and the pair lands in slot 7. The three keys now form a run of length 3 starting at slot 5.
- get(16): slot 5 holds 5, slot 6 holds 16, so the answer is 160.
- remove(16): the key is found in slot 6, which becomes a tombstone, and $n$ drops to 2.
- get(27): the probes are slot 5, the tombstone in slot 6, and slot 7 where key 27 is found, giving 270. This is the point of the tombstone: with `EMPTY` in slot 6 the search would have stopped there and answered $-1$.
- put(38, 380): slot 5 is taken, slot 6 is a tombstone and is remembered, slot 7 holds 27, and slot 8 is empty. Key 38 is not in the table, so the pair goes into the remembered slot 6.
- get(38): slot 5, then slot 6, which holds 38, so the answer is 380.
- get(16): slots 5, 6 and 7 hold other keys, and slot 8 is empty, so the answer is $-1$.
- put(5, 55): slot 5 holds key 5, so the value is replaced and $n$ stays 3.
- get(5): slot 5 holds key 5, and the answer is 55.
- remove(99): the home slot is $99 \bmod 11 = 0$, which is empty, so the key is absent and nothing changes.

At the end the table holds the keys 5, 38 and 27 in slots 5, 6 and 7, which is 3 keys.

<details><summary>Trace of the run</summary>

```text id="lc706-trace" output-of="int_map_trace.c"
init M=11
  slots: 0:. 1:. 2:. 3:. 4:. 5:. 6:. 7:. 8:. 9:. 10:.  (n = 0)
  home 5 % 11 = 5, probes: 5(EMPTY)
put(5, 50)
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=50 6:. 7:. 8:. 9:. 10:.  (n = 1)
  home 16 % 11 = 5, probes: 5(5) 6(EMPTY)
put(16, 160)
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=50 6:16=160 7:. 8:. 9:. 10:.  (n = 2)
  home 27 % 11 = 5, probes: 5(5) 6(16) 7(EMPTY)
put(27, 270)
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=50 6:16=160 7:27=270 8:. 9:. 10:.  (n = 3)
  home 16 % 11 = 5, probes: 5(5) 6(16)
get(16) -> 160
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=50 6:16=160 7:27=270 8:. 9:. 10:.  (n = 3)
  home 16 % 11 = 5, probes: 5(5) 6(16)
remove(16)
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=50 6:x 7:27=270 8:. 9:. 10:.  (n = 2)
  home 27 % 11 = 5, probes: 5(5) 6(tomb) 7(27)
get(27) -> 270
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=50 6:x 7:27=270 8:. 9:. 10:.  (n = 2)
  home 38 % 11 = 5, probes: 5(5) 6(tomb) 7(27) 8(EMPTY)
put(38, 380): first tombstone on the path reused
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=50 6:38=380 7:27=270 8:. 9:. 10:.  (n = 3)
  home 38 % 11 = 5, probes: 5(5) 6(38)
get(38) -> 380
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=50 6:38=380 7:27=270 8:. 9:. 10:.  (n = 3)
  home 16 % 11 = 5, probes: 5(5) 6(38) 7(27) 8(EMPTY)
get(16) -> -1
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=50 6:38=380 7:27=270 8:. 9:. 10:.  (n = 3)
  home 5 % 11 = 5, probes: 5(5)
put(5, 55): update
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=55 6:38=380 7:27=270 8:. 9:. 10:.  (n = 3)
  home 5 % 11 = 5, probes: 5(5)
get(5) -> 55
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=55 6:38=380 7:27=270 8:. 9:. 10:.  (n = 3)
  home 99 % 11 = 0, probes: 0(EMPTY)
remove(99): absent, nothing changes
  slots: 0:. 1:. 2:. 3:. 4:. 5:5=55 6:38=380 7:27=270 8:. 9:. 10:.  (n = 3)
3 keys
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc706-cost}

A probe is one comparison, and each operation is a single probe sequence, with two writes at the end of a put. The cost therefore depends on how long the sequences are. With $M = 20011$, a prime above $2 \times 10000$, and at most 10000 calls, the number of live keys plus tombstones is at most the number of puts, which is at most 10000. That is less than $M / 2$, so the load factor $\alpha$ stays below $1/2$, the table never has to be rebuilt, and an `EMPTY` slot always ends a search. For linear probing the [expected number of probes](/open-addressing#expected-probes) is about $\tfrac12\left(1 + \tfrac{1}{(1-\alpha)^2}\right)$ for a miss and $\tfrac12\left(1 + \tfrac{1}{1-\alpha}\right)$ for a hit. At $\alpha = \tfrac12$ these are 2.5 and 1.5 probes. Each operation is $O(1)$ expected. The worst case is a single run that holds all the keys, which costs $O(n)$. The space is two arrays of 20011 ints, which is 40022 ints in total.

Edge cases:

- A get or a remove of a missing key changes nothing. The value 0 is a real value, which is why a miss is reported as $-1$ and values are 0 or more.
- A run can wrap past the last slot. With $M = 11$ the keys 10, 21 and 32 all have home slot 10, so 10 is stored in slot 10, 21 in slot 0 and 32 in slot 1.
- When every slot of a small table has become a tombstone, a get still returns $-1$ after exactly $M$ probes and a put reuses a tombstone. The code stays correct with no `EMPTY` slot left, only slower, which is the reason a real table is rebuilt when it fills with tombstones.
- The largest key, a million, and the smallest key, 0, need no special handling.

> [!NOTE] Interview corner
> **What to say aloud.** "The keys are small whole numbers, so the hash is `key % M` with $M$ prime and above twice the number of calls. I use open addressing with linear probing, an array of keys and an array of values, and two markers, `EMPTY` and a tombstone. A get probes until it finds the key or an `EMPTY` slot. A put probes to the key and updates it, or to an `EMPTY` slot and inserts, at the first tombstone it passed if there was one. A remove writes the tombstone. The table stays under half full, so each operation is $O(1)$ expected."
>
> **Usual follow-ups.** Why not a direct array of a million values: it works here and is $O(1)$, but it does not scale to large or string keys. Chaining instead of probing, where a delete is an unlink and no tombstone is needed. When to rebuild: when live keys plus tombstones pass $M / 2$, rehash the live keys into a larger prime table, which is amortised $O(1)$. Quadratic probing or double hashing to break up runs. String keys, hashed as in the first problem.
>
> **Classic mistakes.** Writing `EMPTY` in `remove`, which makes later keys of the run unreachable; inserting at the first tombstone without continuing to an `EMPTY` slot, which can store a key twice; a probe loop with no bound, which never ends on a full table; forgetting to wrap `s + 1` around $M$; using the value array to mark an empty slot, so that the values 0 and $-1$ break; and returning 0 for a miss.

<Quiz id="q5" />

## Choosing the structure from the operations {#design-habits}

Both problems were solved by asking which operation is expensive and which structure makes it cheap. In the logger, the question "was this message printed recently?" is a lookup by key, and the observation that only the last print matters cut the stored data from a log of prints to one number per message. In the map, the structure itself is the point: an array indexed by a hash, a rule for collisions, and a marker that keeps a search from stopping too early after a delete. In both, the first step in an interview is the same: list the operations, state what must be remembered between calls, and pick the structure that makes each call a short walk. The costs then follow from the load factor, which is 101 buckets for the logger and a table kept under half full for the map.

As a last exercise, take the table with 11 slots and call put(10, 1), put(21, 2) and put(32, 3). Work out the slot of each key, then call remove(10) and get(32), and list the slots that get(32) examines before it finds the key.
