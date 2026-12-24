---
title: "Open Addressing: Probing, Clustering and Deletion"
slug: "open-addressing"
date: "2026-12-14"
updated: "2026-12-14"
description: "Hash tables that store every key in the array itself: linear probing, quadratic probing and double hashing, the clustering each one causes, why the table size should be prime, how to delete with tombstones, and how many probes to expect at a given load factor."
tags: [data-structures, algorithms, hashing, hash-table, open-addressing, linear-probing, double-hashing, c]
series: "Data Structures and Algorithms"
series_order: 24
teaches: [open-addressing, linear-probing, primary-clustering, quadratic-probing, secondary-clustering, double-hashing, table-size-prime, deletion-with-tombstones, expected-probes-open-addressing, robin-hood-and-cuckoo-hashing, perfect-hashing]
mentions: [hash-function, division-method, load-factor, separate-chaining, rehashing-and-resizing, universal-hashing, pigeonhole-collisions, expected-chain-length-1-plus-alpha, hash-set-hash-map-applications, amortized-analysis, strux-workbench]
prerequisites: [hashing]
merged_from: []
---

[Separate chaining](/hashing#chaining) keeps a linked list in every bucket of a hash table. Open addressing keeps no lists at all. Every key is stored in the array itself, one key per slot, and when a key's home slot is already taken, the table tries other slots in a fixed order until it finds a free one. This saves the pointer and the `malloc` that chaining spends on every key, and the probes usually touch memory that is close together. In exchange, open addressing brings three problems that chaining does not have: keys clump together, the table can fill up, and deleting a key needs care.

This chapter works through all three with a small table of 11 slots and the division-method hash function $h(k) = k \bmod 11$.

**Prerequisites:** [Hashing](/hashing) for hash functions, the division method, collisions, the load factor and separate chaining.

## Every key in the array itself {#one-array}

The table is an array of $M$ slots. A slot holds either a key or a marker. For now there is one marker, EMPTY, for a slot that has never held a key; a second marker, DELETED, arrives with deletion. In the C programs keys are non-negative `int` values, EMPTY is $-1$ and DELETED is $-2$, the same choice Strux makes.

When a key arrives, the table computes a whole sequence of slots for it, its **probe sequence**

$$
h(k, 0),\ h(k, 1),\ h(k, 2),\ \dots,\ h(k, M-1).
$$

The first entry, $h(k, 0) = h(k)$, is the key's **home slot**. Each look at a slot is one **probe**.

- **Insert** probes the slots in this order and puts the key in the first EMPTY one.
- **Search** probes the same slots in the same order. It stops with "found" when it meets the key, and with "not found" when it meets an EMPTY slot.

Stopping at EMPTY is what makes search fast, and it is correct for a simple reason. When the key was inserted, it went into the first EMPTY slot of its sequence. If the search meets an EMPTY slot first, that slot was also EMPTY at insertion time (slots only fill up while nothing is deleted), so the key would have been placed there. Since it is not there, the key was never inserted.

The probe sequence should visit every slot, so that it is a permutation of $0, 1, \dots, M-1$. Then an insert fails only when the table is really full. Because each slot holds at most one key, the [load factor](/hashing#load-factor) $\alpha = n/M$ of a table with $n$ keys can never exceed 1, and, as the rest of the chapter shows, the cost of every operation climbs steeply as $\alpha$ approaches 1. Practical tables therefore keep $\alpha$ well below 1 and [rebuild into a bigger array](/hashing#rehashing) when it passes a limit.

The three classic probe sequences differ only in how they move from one probe to the next:

- linear probing: $h(k, i) = (h(k) + i) \bmod M$,
- quadratic probing: $h(k, i) = (h(k) + i^2) \bmod M$,
- double hashing: $h(k, i) = (h(k) + i \cdot h_2(k)) \bmod M$.

## Linear probing {#linear-probing}

Linear probing is the simplest rule: if the home slot is taken, try the next slot, then the one after it, and wrap round from slot $M-1$ to slot 0.

Insert the keys 22, 13, 35, 46, 5, 16 and 27, in that order, into 11 empty slots.

- 22 has home $22 \bmod 11 = 0$. Slot 0 is free, so 22 goes there after 1 probe.
- 13 has home 2 and goes there after 1 probe.
- 35 also has home 2. Slot 2 is taken, slot 3 is free: 2 probes.
- 46 has home 2 as well. Slots 2 and 3 are taken, slot 4 is free: 3 probes.
- 5 has home 5 and goes there after 1 probe.
- 16 has home 5. Slot 5 is taken, slot 6 is free: 2 probes.
- 27 has home 5. Slots 5 and 6 are taken, slot 7 is free: 3 probes.

The program below does exactly this. Its `insert` returns the number of probes it used, or $-1$ when every slot is taken; the loop runs at most $M$ times, so a full table cannot make it spin forever.

```c title="linear.c"
#include <stdio.h>
#define M 11
#define EMPTY -1

int table[M];

int hash(int key) { return key % M; }

// Put key in the first EMPTY slot from its home on.
// Return the number of probes used, or -1 if the table is full.
int insert(int key) {
    for (int i = 0; i < M; i++) {
        int slot = (hash(key) + i) % M;
        if (table[slot] == EMPTY) {
            table[slot] = key;
            return i + 1;
        }
    }
    return -1;
}

int main(void) {
    int keys[] = {22, 13, 35, 46, 5, 16, 27};
    for (int s = 0; s < M; s++) table[s] = EMPTY;
    for (int j = 0; j < 7; j++)
        printf("insert %2d: home %d, probes %d\n", keys[j], hash(keys[j]), insert(keys[j]));
    for (int s = 0; s < M; s++) printf(" %d", table[s]);
    printf("\n");
}
```

```text output-of="linear.c"
insert 22: home 0, probes 1
insert 13: home 2, probes 1
insert 35: home 2, probes 2
insert 46: home 2, probes 3
insert  5: home 5, probes 1
insert 16: home 5, probes 2
insert 27: home 5, probes 3
 22 -1 13 35 46 5 16 27 -1 -1 -1
```

<StruxReplay input="verify/strux/oa-linear-run.json" label="Watch these inserts in Strux" />

Strux starts this replay with 22, 13 and 35 already in the table and animates the last four inserts, which take 3, 1, 2 and 3 probes.

A search retraces an insert. Searching for 27 probes slots 5, 6 and 7 and finds it after 3 probes. Searching for 57, which is not in the table, starts at its home $57 \bmod 11 = 2$ and probes slots 2, 3, 4, 5, 6, 7 and 8 before slot 8 turns out to be EMPTY: 7 probes to learn that 57 is absent.

The [`%` operator](/what-handles-operations-in-c#remainder) in C takes the sign of its left operand, so for a negative key it can give a negative result: `hash(-3)` is $-3$ and indexes outside the array. Tables that accept negative keys hash `(unsigned)key` or use `((key % M) + M) % M`.

<Quiz id="q1" />

## Primary clustering {#primary-clustering}

The search for 57 was slow because slots 2 to 7 are all filled: they form one **run** of 6 filled slots. Any key whose home lies inside a run has to walk to the end of it.

Worse, a run attracts more keys the longer it gets. Suppose the next key's home is equally likely to be any of the 11 slots. It lands in slot 8 if its home is any of slots 2, 3, 4, 5, 6, 7 or 8, so with probability $7/11$. It lands in slot 9 only if its home is slot 9, with probability $1/11$, and the same holds for slot 10. Slot 1 gets the keys with home 0 or 1, with probability $2/11$.

![An 11-slot table after linear probing. Slot 0 holds 22; slots 2 to 7 hold 13, 35, 46, 5, 16 and 27 as one shaded run of 6; slots 1, 8, 9 and 10 are empty. Under the empty slots are the chances that the next key lands there: 2/11 for slot 1, 7/11 for slot 8, and 1/11 for each of slots 9 and 10.](figures/linear-run.svg)

*Figure 1. After seven inserts with linear probing, one run covers slots 2 to 7, and the slot at its end catches the next key with probability 7/11.*

This rich-get-richer effect is called **primary clustering**: under linear probing, filled slots gather into long runs, a run of length $L$ grows on the next insert with probability at least $(L+1)/M$ (the next key's home lies in the run or in the free slot just after it), and two runs merge into one when the slot between them fills. Every key that hashes into a run pays for the whole run.

Linear probing is still widely used, because its probes walk through neighbouring slots. Several neighbouring slots share one cache line, so a probe after the first is often almost free on a real machine (the [cache chapter](/caching-and-performance-of-cpus) explains why). As long as the load factor stays moderate and the hash function spreads keys well, the runs stay short and this locality wins. The [section on expected probes](#expected-probes) puts numbers on "moderate".

<Quiz id="q2" />

## Quadratic probing and secondary clustering {#quadratic-probing}

Quadratic probing breaks up runs by jumping further each time: the offsets from the home slot are $0, 1, 4, 9, 16, \dots$, all taken modulo $M$.

Start again from the table holding 22 in slot 0, 13 in slot 2 and 35 in slot 3, and insert 46, 24 and 5.

- 46 has home 2. It probes $2$, $2 + 1 = 3$ and $2 + 4 = 6$. Slots 2 and 3 are taken and slot 6 is free: 3 probes.
- 24 also has home 2. It probes 2, 3 and 6 (now taken by 46), then $(2 + 9) \bmod 11 = 0$ (taken by 22), then $(2 + 16) \bmod 11 = 7$, which is free: 5 probes.
- 5 has home 5, which is free: 1 probe.

<StruxReplay input="verify/strux/oa-quad-same-home.json" label="Watch quadratic probing in Strux" />

The keys now sit in slots 0, 2, 3, 5, 6 and 7 with gaps between them, and no run grows the way it did under linear probing. Quadratic probing avoids primary clustering.

The replay also shows what remains. Key 24 followed exactly the path of 46, probe for probe, because both have home 2, and under quadratic probing the whole sequence depends only on the home slot. Keys with the same home therefore collide with each other again and again. This is **secondary clustering**: keys with equal home slots share one probe sequence. It is milder than primary clustering, since only keys with the same home interfere, but it means that linear and quadratic probing both have just $M$ different probe sequences, one per home slot.

<Quiz id="q3" />

## Why the table size should be prime {#prime-size}

Quadratic probing has a catch: its sequence need not visit every slot. With $M = 11$ the offsets $i^2 \bmod 11$ for $i = 0, 1, \dots, 10$ are

$$
0,\ 1,\ 4,\ 9,\ 5,\ 3,\ 3,\ 5,\ 9,\ 4,\ 1,
$$

so a key reaches only 6 of the 11 slots. With $M = 8$ it is worse. The offsets $i^2 \bmod 8$ are $0, 1, 4, 1, 0, 1, 4, 1$, only 3 different slots. Put 0, 1 and 4 into 8 slots and try to insert 8. Its home is 0, its sequence visits only slots 0, 1 and 4, all taken, and the insert fails although 5 slots are free.

For a prime table size the guarantee is exact.

> [!THEOREM] Quadratic probing in a prime table
> If $M$ is an odd prime, the first $(M+1)/2$ probes $h(k) + i^2$, for $i = 0, 1, \dots, (M-1)/2$, are all different slots. So if at most $(M-1)/2$ slots are filled, that is, if the table is less than half full, quadratic probing always finds a free slot.

> [!PROOF]
> Suppose two of these probes hit the same slot, for $0 \le j < i \le (M-1)/2$. Then $h(k) + i^2$ and $h(k) + j^2$ leave the same remainder modulo $M$, so $M$ divides
>
> $$
> i^2 - j^2 = (i - j)(i + j).
> $$
>
> A prime that divides a product divides one of its factors. But $0 < i - j < M$ and $0 < i + j \le M - 1$, so neither factor is a multiple of $M$, a contradiction. Hence the $(M+1)/2$ probes are distinct. If at most $(M-1)/2$ slots are filled, at least one of these $(M+1)/2$ different slots is free, and the insert finds it.

The bound cannot be improved: $i$ and $M - i$ give the same offset, because $(M - i)^2 = M^2 - 2Mi + i^2$ leaves the remainder of $i^2$. That is why exactly 6 of 11 slots appeared above. A table that uses quadratic probing therefore keeps $M$ prime and rebuilds before it becomes half full.

A prime $M$ also helps the division method itself, as the [hashing chapter](/hashing#division-method) explains: $k \bmod M$ then depends on all the digits of $k$, while a power of 2 keeps only the low bits.

> [!DEEPER] Going deeper
> Tables whose size is a power of 2 (cheap to index with a mask) can use the offsets $(i + i^2)/2$, the triangular numbers $0, 1, 3, 6, 10, \dots$. Modulo $2^m$ the first $2^m$ triangular numbers are all different, so this sequence visits every slot of a power-of-two table. Two keys with the same home still share their path, so secondary clustering remains.

<Quiz id="q4" />

## Double hashing {#double-hashing}

Double hashing removes secondary clustering by letting the key choose its own step. A second hash function gives the step size, and the probes are $h(k)$, $h(k) + h_2(k)$, $h(k) + 2h_2(k)$, and so on, modulo $M$. A common choice, and the one Strux uses, is

$$
h_2(k) = 1 + (k \bmod (M - 1)),
$$

which lies between 1 and $M - 1$. The $1 +$ matters: a step of 0 would probe the home slot forever.

For $M = 11$, key 46 has home 2 and step $1 + (46 \bmod 10) = 7$, so it probes $2, 9, 5, 1, 8, 4, \dots$. Key 24 has the same home but step $1 + (24 \bmod 10) = 5$, so it probes $2, 7, 1, 6, 0, 5, \dots$. The two keys share a home but follow different paths. In the table holding 22, 13 and 35, key 46 lands in slot 9 after 2 probes and 24 lands in slot 7 after 2 probes, where quadratic probing needed 3 and 5.

![Three rows of 11 slots with slots 0, 2 and 3 grey because they hold 22, 13 and 35. Each row marks the first six probes of 46 with the probe number. Linear probing visits slots 2, 3, 4, 5, 6, 7 and lands in slot 4; quadratic probing visits 2, 3, 6, 0, 7, 5 and lands in slot 6; double hashing with step 7 visits 2, 9, 5, 1, 8, 4 and lands in slot 9.](figures/probe-paths.svg)

*Figure 2. The first six probes of 46 under the three schemes. The number in a slot is $i$ for the probe that visits it, counting the first probe as $i = 0$, and the green slot is where 46 lands.*

The sequence visits every slot exactly when the step and $M$ have no common factor. With $M$ prime, every step from 1 to $M - 1$ qualifies. With $M = 10$ it fails: key 13 has home 3 and step $1 + (13 \bmod 9) = 5$, and it probes $3, 8, 3, 8, \dots$, two slots out of ten. (Another common choice is a power-of-two $M$ with an odd step, which also shares no factor with $M$.)

The program below prints the first six probes of 46 under each scheme and counts how many different slots each sequence reaches in $M$ probes, together with the two failures above. Its output confirms every sequence in this section: linear probing and double hashing reach all 11 slots, quadratic probing reaches 6, and the two non-prime tables reach 3 slots of 8 and 2 of 10.

<details><summary>Full program</summary>

```c title="probes.c"
#include <stdio.h>

// Slot of probe i for key in m slots: L linear, Q quadratic, D double hashing.
int probe(char kind, int key, int i, int m) {
    int h = key % m;
    if (kind == 'L') return (h + i) % m;
    if (kind == 'Q') return (h + i * i) % m;
    return (h + i * (1 + key % (m - 1))) % m;
}

// How many different slots do the first m probes of key reach?
int reach(char kind, int key, int m) {
    int seen[16] = {0}, count = 0;
    for (int i = 0; i < m; i++)
        if (!seen[probe(kind, key, i, m)]++) count++;   // first visit to this slot
    return count;
}

int main(void) {
    for (const char *k = "LQD"; *k; k++) {
        printf("%c  46, M = 11:", *k);
        for (int i = 0; i < 6; i++) printf(" %d", probe(*k, 46, i, 11));
        printf("  ... reaches %d slots\n", reach(*k, 46, 11));
    }
    printf("Q   8, M = 8:  reaches %d slots\n", reach('Q', 8, 8));
    printf("D  13, M = 10: reaches %d slots\n", reach('D', 13, 10));
}
```

```text output-of="probes.c"
L  46, M = 11: 2 3 4 5 6 7  ... reaches 11 slots
Q  46, M = 11: 2 3 6 0 7 5  ... reaches 6 slots
D  46, M = 11: 2 9 5 1 8 4  ... reaches 11 slots
Q   8, M = 8:  reaches 3 slots
D  13, M = 10: reaches 2 slots
```

</details>

Since the home slot can be any of $M$ values and the step any of $M - 1$, double hashing has $M(M-1)$ different probe sequences, 110 for $M = 11$, against 11 for linear or quadratic probing. That brings it close to the ideal analysed [below](#expected-probes). The price is a second hash computation per operation and probes that jump around memory, so each one tends to touch a new cache line.

> [!STRUX] Practice in Strux
> - [Linear probing against quadratic probing](strux:compare/oa-linear-insert,oa-quadratic) runs both side by side; type the keys 22, 13, 35 with M = 11 and insert 46, 5, 16, 27 into both, then compare the probe counts and the longest run.
> - [Double hashing against quadratic probing](strux:compare/oa-double,oa-quadratic) does the same for the two jumping schemes; type 22, 13, 35 with M = 11 and insert 46, 24, 5 to see the shared path split.
> - [Double hashing](strux:topic/oa-double) has an "M = 10 (not prime)" preset; predict which slots the key visits before pressing play.

<Quiz id="q5" />

## Deleting a key: tombstones {#deletion}

Deletion is where open addressing needs the most care. Insert 12, 23, 34 and 5 into 11 slots with linear probing. Keys 12, 23 and 34 all have home 1, so 12 takes slot 1, 23 slides to slot 2 and 34 slides to slot 3; 5 goes to its home, slot 5.

Now delete 23 the obvious way, by writing EMPTY into slot 2, and then search for 34. The search starts at slot 1, finds 12, moves to slot 2, finds EMPTY and stops: "not found". But 34 is still sitting in slot 3. Writing EMPTY cut the probe path that 34 used when it was inserted, and the argument for stopping at EMPTY no longer holds, because slot 2 was not empty when 34 arrived.

<StruxReplay input="verify/strux/oa-empty-loses.json" label="Watch the EMPTY mistake in Strux" />

The fix is a second marker. Deletion writes **DELETED**, often called a **tombstone**, and the three operations treat it differently:

- **Search** treats a tombstone as filled: it keeps going past it and stops only at EMPTY or at the key.
- **Insert** may reuse a tombstone, since no key lives there.
- **Delete** finds the key with an ordinary search and writes DELETED over it.

With the tombstone in slot 2, the search for 34 probes slots 1, 2 and 3 and finds it after 3 probes.

<StruxReplay input="verify/strux/oa-tombstone-keeps.json" label="Watch the tombstone in Strux" />

![Three rows of 11 slots. Top: 12 in slot 1, 23 in slot 2, 34 in slot 3 and 5 in slot 5. Middle: slot 2 has been set to EMPTY; the search for 34 goes from slot 1 to slot 2 and stops there, so 34 is never reached. Bottom: slot 2 holds DELETED; the search goes from slot 1 past the tombstone to slot 3 and finds 34.](figures/tombstone.svg)

*Figure 3. The same delete with two markers. EMPTY ends every probe path that ran through slot 2; a tombstone keeps those paths open.*

The program below builds that table, deletes 23 each way, and searches for 34.

```c title="delete.c"
#include <stdio.h>
#define M 11
#define EMPTY   -1   // never used: a search may stop here
#define DELETED -2   // a key was removed: a search must go on

int table[M];

int search(int key) {   // the slot holding key, or -1 if it is not there
    for (int i = 0; i < M; i++) {
        int slot = (key % M + i) % M;
        if (table[slot] == EMPTY) return -1;
        if (table[slot] == key) return slot;
    }
    return -1;
}

void build(void) {      // the table that inserting 12, 23, 34, 5 makes
    for (int s = 0; s < M; s++) table[s] = EMPTY;
    table[1] = 12; table[2] = 23; table[3] = 34; table[5] = 5;
}

int main(void) {
    build();
    table[search(23)] = EMPTY;      // the mistake
    printf("after EMPTY:   search(34) = %d\n", search(34));
    build();
    table[search(23)] = DELETED;    // a tombstone
    printf("after DELETED: search(34) = %d\n", search(34));
}
```

```text output-of="delete.c"
after EMPTY:   search(34) = -1
after DELETED: search(34) = 3
```

**Insert must not stop at the first tombstone.** Suppose the table above, with the tombstone in slot 2, is asked to insert 34 again. If insert simply took the first free-looking slot, it would put a second 34 into slot 2, and a later delete of 34 would remove only one copy. A correct insert remembers the first tombstone it passes and keeps probing until it either finds the key (then there is nothing to do) or reaches EMPTY (then the key is absent, and it goes into the remembered tombstone, or into the EMPTY slot if no tombstone was passed). Strux's insert topics take the first EMPTY or DELETED slot at once, which is safe there only because they never insert a key that is already present.

**Tombstones are not free.** A search walks past them exactly as it walks past keys, so the cost of an unsuccessful search depends on the number of slots that are not EMPTY, live keys plus tombstones, rather than on the live keys alone. After many deletions a table can have few keys and no EMPTY slot at all, and then every unsuccessful search probes all $M$ slots. This is why every loop in this chapter stops after $M$ probes. The cure is to **rebuild**: when live keys plus tombstones pass a limit, allocate a fresh array and insert the live keys into it, dropping every tombstone. A rebuild costs $\Theta(M)$, but it happens only after $\Theta(M)$ inserts or deletes since the previous one, so, as with a [growing dynamic array](/dynamic-arrays-and-amortized-analysis#aggregate), the cost per operation stays $O(1)$ amortized.

> [!DEEPER] Going deeper
> Linear probing can delete without tombstones. After emptying slot $j$, walk forward through the run that follows. A key in slot $s$ with home $h$ may move back into the hole when the hole lies on its probe path, that is, when $j$ comes cyclically at or after $h$ and before $s$. Move the first such key into the hole, make its old slot the new hole, and continue until an EMPTY slot ends the run. This is Knuth's Algorithm R. It leaves every remaining key reachable and no tombstone behind, so later searches do not pay for deleted keys. Java's `IdentityHashMap` deletes this way. It works only for linear probing, because quadratic probing and double hashing do not keep a key's path inside one contiguous run.

<Quiz id="q6" />

## A complete hash set {#hash-set}

Take a set of integers with `add`, `remove` and `contains`, built without any library hash table. Everything above fits into one small program. The set keeps four fields: the array `t`, its size `m` (a prime), the number of `live` keys, and `used`, the number of slots that are not EMPTY (live keys plus tombstones). The heart of it is one probing function that both search and insert use.

```c id="hashset-find"
// Probe for key. If it is there, set *found and return its slot. If not, return
// the slot an insert should use: the first DELETED slot passed, else the EMPTY
// slot that ended the search (-1 only if there is neither).
static int find(const HashSet *s, int key, bool *found) {
    int first_free = -1;
    *found = false;
    for (int i = 0; i < s->m; i++) {
        int slot = (key % s->m + i) % s->m;
        if (s->t[slot] == EMPTY)
            return first_free != -1 ? first_free : slot;
        if (s->t[slot] == DELETED) {
            if (first_free == -1) first_free = slot;
        } else if (s->t[slot] == key) {
            *found = true;
            return slot;
        }
    }
    return first_free;
}
```

`contains` calls `find` and reports `*found`. `remove` calls `find` and, if the key is there, writes DELETED and decrements `live`. `add` calls `find`; if the key is absent it stores the key in the returned slot, and `used` grows only when that slot was EMPTY. Before an `add` would make `used` exceed half of `m`, the set rebuilds into a table whose size is the smallest prime at least $4(\text{live} + 1)$, so the fresh table starts about a quarter full. The same rule grows the table when most used slots hold live keys, and keeps or shrinks it when most of them are tombstones. Since `used` stays at most half of `m`, some slot is always EMPTY, and every search ends.

The test program adds 22, 13, 35, 46 and 5 to an 11-slot set, removes 13 and 35, and adds 24 and 16.

```text output-of="hashset.c"
5 keys         m = 11, live = 5, used = 5: 22 . 13 35 46 5 . . . . .
remove 13, 35  m = 11, live = 3, used = 5: 22 . D D 46 5 . . . . .
contains 46: 1, contains 13: 0
add 24         m = 11, live = 4, used = 5: 22 . 24 D 46 5 . . . . .
rebuild: 11 -> 23 slots, tombstones dropped: 1
add 16         m = 23, live = 5, used = 5: 46 24 . . . 5 . . . . . . . . . . 16 . . . . . 22
```

The search for 46 after the two removals still works, because it walks past the tombstones in slots 2 and 3. Key 24 has home 2; `find` remembers the tombstone in slot 2, walks on to the EMPTY slot 6 to make sure 24 is not already present, and then reuses slot 2. Adding 16 would take an EMPTY slot and raise `used` to 6, more than half of 11, so the set rebuilds first: $4 \times (4 + 1) = 20$, the smallest prime from 20 up is 23, and the tombstone in slot 3 disappears.

<details><summary>Full program</summary>

```c title="hashset.c"
// A set of non-negative ints with open addressing: linear probing, tombstones,
// and a rebuild that keeps at least half of the slots EMPTY.
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define EMPTY   -1
#define DELETED -2

typedef struct {
    int *t;      // the slots
    int m;       // number of slots (a prime)
    int live;    // keys in the table
    int used;    // live keys plus tombstones: slots that are not EMPTY
} HashSet;       // keys must be non-negative: -1 and -2 are the markers

static bool is_prime(int n) {
    if (n < 2) return false;
    for (int d = 2; d * d <= n; d++)
        if (n % d == 0) return false;
    return true;
}

static bool init(HashSet *s, int m) {
    s->t = malloc(sizeof(int) * (size_t)m);
    if (s->t == NULL) return false;
    for (int i = 0; i < m; i++) s->t[i] = EMPTY;
    s->m = m;
    s->live = s->used = 0;
    return true;
}

// Probe for key. If it is there, set *found and return its slot. If not, return
// the slot an insert should use: the first DELETED slot passed, else the EMPTY
// slot that ended the search (-1 only if there is neither).
static int find(const HashSet *s, int key, bool *found) {
    int first_free = -1;
    *found = false;
    for (int i = 0; i < s->m; i++) {
        int slot = (key % s->m + i) % s->m;
        if (s->t[slot] == EMPTY)
            return first_free != -1 ? first_free : slot;
        if (s->t[slot] == DELETED) {
            if (first_free == -1) first_free = slot;
        } else if (s->t[slot] == key) {
            *found = true;
            return slot;
        }
    }
    return first_free;
}

// Move the live keys into a fresh table of m slots; the tombstones are dropped.
static bool rebuild(HashSet *s, int m) {
    HashSet fresh;
    if (!init(&fresh, m)) return false;
    for (int i = 0; i < s->m; i++) {
        if (s->t[i] < 0) continue;            // EMPTY or DELETED
        bool found;
        fresh.t[find(&fresh, s->t[i], &found)] = s->t[i];
        fresh.live++;
        fresh.used++;
    }
    printf("rebuild: %d -> %d slots, tombstones dropped: %d\n", s->m, m, s->used - s->live);
    free(s->t);
    *s = fresh;
    return true;
}

// Add key (non-negative). Returns false only if memory runs out.
static bool add(HashSet *s, int key) {
    bool found;
    int slot = find(s, key, &found);
    if (found) return true;                     // already in the set
    if (s->t[slot] == EMPTY && 2 * (s->used + 1) > s->m) {
        int m = 4 * (s->live + 1);              // rebuild to about a quarter full
        while (!is_prime(m)) m++;
        if (!rebuild(s, m)) return false;
        slot = find(s, key, &found);
    }
    if (s->t[slot] == EMPTY) s->used++;         // a tombstone reused keeps used
    s->t[slot] = key;
    s->live++;
    return true;
}

static void remove_key(HashSet *s, int key) {
    bool found;
    int slot = find(s, key, &found);
    if (!found) return;
    s->t[slot] = DELETED;                     // a tombstone keeps probe paths intact
    s->live--;
}

static bool contains(const HashSet *s, int key) {
    bool found;
    find(s, key, &found);
    return found;
}

static void show(const char *what, const HashSet *s) {
    printf("%-14s m = %2d, live = %d, used = %d:", what, s->m, s->live, s->used);
    for (int i = 0; i < s->m; i++) {
        if (s->t[i] == EMPTY) printf(" .");
        else if (s->t[i] == DELETED) printf(" D");
        else printf(" %d", s->t[i]);
    }
    printf("\n");
}

int main(void) {
    HashSet s;
    if (!init(&s, 11)) return 1;
    int keys[] = {22, 13, 35, 46, 5};
    for (int j = 0; j < 5; j++) add(&s, keys[j]);
    show("5 keys", &s);
    remove_key(&s, 13);
    remove_key(&s, 35);
    show("remove 13, 35", &s);
    printf("contains 46: %d, contains 13: %d\n", contains(&s, 46), contains(&s, 13));
    add(&s, 24);                              // reuses the tombstone in slot 2
    show("add 24", &s);
    add(&s, 16);
    show("add 16", &s);
    free(s.t);
    return 0;
}
```

</details>

A hash map is the same program with a value stored next to each key, in a second array or in a struct per slot. [A hash map built on one array](/design-problems-1#lc706) asks for exactly that.

> [!STRUX] Practice in Strux
> - [Linear probing: search](strux:topic/oa-linear-search) has the presets "Past a tombstone" and "Deleted key"; predict the number of probes and the answer before pressing play.
> - [Delete: tombstones](strux:topic/oa-delete) has a "Search for the deleted key" preset; say where the search stops and why.

<Quiz id="q7" />

## How many probes to expect {#expected-probes}

How fast is open addressing on average? The standard model is **uniform hashing**: each key's probe sequence is equally likely to be any of the $M!$ orders of the slots, independently of the other keys. No real scheme achieves this (linear and quadratic probing have only $M$ sequences, double hashing $M(M-1)$), but it describes what a very good scheme would do.

> [!THEOREM] Expected probes under uniform hashing
> In a table with load factor $\alpha = n/M < 1$, the expected number of probes is at most
>
> $$
> \frac{1}{1 - \alpha}
> $$
>
> for an unsuccessful search, and therefore for an insert, and at most
>
> $$
> \frac{1}{\alpha} \ln \frac{1}{1 - \alpha}
> $$
>
> for a successful search, averaged over the keys in the table.

The first bound has a short argument. The first probe hits a filled slot with probability $n/M = \alpha$. If it does, the second probe goes to one of the other $M - 1$ slots, of which $n - 1$ are filled, so it hits a filled slot with probability $(n-1)/(M-1)$, which is at most $\alpha$. Continuing, the probability that the first $i$ probes all hit filled slots is at most $\alpha^i$, and the search makes more than $i$ probes only in that case. Adding these probabilities for $i = 0, 1, 2, \dots$ gives the expected number of probes:

$$
1 + \alpha + \alpha^2 + \alpha^3 + \cdots = \frac{1}{1 - \alpha}.
$$

With friendly numbers: in a table three quarters full, $\alpha = 0.75$, an unsuccessful search expects at most $1/0.25 = 4$ probes. At $\alpha = 0.9$ it expects 10. An insert costs the same as an unsuccessful search, since it probes until it finds a free slot.

A successful search for a key retraces the insert of that key, which was cheaper because the table was emptier then. Averaging the insert costs over the keys gives the second bound.

> [!DEEPER] Going deeper
> The key inserted when $i$ keys were already present needed at most $M/(M - i)$ expected probes, by the first bound with load factor $i/M$. A successful search for a random key of the $n$ therefore expects at most
>
> $$
> \begin{aligned}
> &\frac{1}{n} \sum_{i=0}^{n-1} \frac{M}{M - i}\\
> &\quad = \frac{M}{n} \sum_{j = M-n+1}^{M} \frac{1}{j}\\
> &\quad \le \frac{1}{\alpha} \int_{M-n}^{M} \frac{dx}{x}\\
> &\quad = \frac{1}{\alpha} \ln \frac{1}{1 - \alpha}.
> \end{aligned}
> $$
>
> The inequality holds because $1/j$ is at most the area under $1/x$ between $j - 1$ and $j$.

Linear probing does worse than uniform hashing because of its runs. Knuth's analysis, for random home slots and a large table, gives about

$$
\frac{1}{2}\left(1 + \frac{1}{(1-\alpha)^2}\right)
$$

probes for an unsuccessful search and about

$$
\frac{1}{2}\left(1 + \frac{1}{1-\alpha}\right)
$$

for a successful one. The squared term is the price of primary clustering. The table compares both models at three load factors.

| | $\alpha = 0.5$ | $\alpha = 0.75$ | $\alpha = 0.9$ |
|---|---|---|---|
| uniform, not found | 2 | 4 | 10 |
| uniform, found | 1.39 | 1.85 | 2.56 |
| linear, not found | 2.5 | 8.5 | 50.5 |
| linear, found | 1.5 | 2.5 | 5.5 |

The program below measures the same quantities in a table of 10007 slots filled with pseudo-random keys, for linear probing and for double hashing. A successful search for a key costs what its insert cost, so the program adds up the insert probes for "found", and it runs 100000 searches for new keys for "not found". Its key generator never returns 0, so 0 marks an EMPTY slot there.

```c title="simulate.c"
#include <stdio.h>
#include <stdint.h>
#define M 10007                          // a prime number of slots

static uint32_t table[M], state = 2024;  // 0 marks an EMPTY slot

static uint32_t next_key(void) {         // xorshift32: the same keys on every machine
    state ^= state << 13; state ^= state >> 17; return state ^= state << 5;
}

static int probes(int dbl, uint32_t key, int put) {   // from home to the first EMPTY slot
    uint32_t slot = key % M, step = dbl ? 1 + key % (M - 1) : 1, n = 1;
    for (; table[slot] != 0; n++) slot = (slot + step) % M;
    if (put) table[slot] = key;
    return (int)n;
}

int main(void) {
    const double alphas[] = {0.5, 0.75, 0.9};
    for (int dbl = 0; dbl <= 1; dbl++)
        for (int a = 0; a < 3; a++) {
            long n = (long)(alphas[a] * M), hit = 0, miss = 0, trials = 100000;
            for (int s = 0; s < M; s++) table[s] = 0;
            for (long j = 0; j < n; j++) hit += probes(dbl, next_key(), 1);
            for (long j = 0; j < trials; j++) miss += probes(dbl, next_key(), 0);
            printf("%s alpha %.2f: found %.2f, not found %.2f\n", dbl ? "double" : "linear",
                   alphas[a], (double)hit / n, (double)miss / trials);
        }
}
```

```text output-of="simulate.c"
linear alpha 0.50: found 1.53, not found 2.61
linear alpha 0.75: found 2.49, not found 8.18
linear alpha 0.90: found 5.79, not found 51.24
double alpha 0.50: found 1.40, not found 1.99
double alpha 0.75: found 1.86, not found 4.01
double alpha 0.90: found 2.59, not found 9.99
```

Double hashing tracks the uniform-hashing column closely, and linear probing tracks Knuth's formulas. The practical rule follows: with linear probing keep $\alpha$ at or below about 0.5 to 0.7, since at 0.9 a miss costs around 50 probes; double hashing tolerates higher loads. All these are expected costs over random keys. In the worst case, for example when every key has the same home, a single operation probes $\Theta(n)$ slots, which is why tables exposed to untrusted input use the randomised hash functions of the [hashing chapter](/hashing#load-factor) (universal hashing).

<Quiz id="q8" />

## Chaining or open addressing {#chaining-vs-open}

Both designs give expected $O(1)$ operations at a bounded [load factor](/hashing#load-factor). They differ in everything around that.

| | separate chaining | open addressing |
|---|---|---|
| where keys live | list nodes hanging off the slots | the slots themselves |
| load factor | any $\alpha$, cost grows like $1 + \alpha$ | $\alpha < 1$, cost grows like $1/(1-\alpha)$ |
| extra memory | a pointer and an allocation per key | none per key, but empty slots |
| memory access | follows pointers to scattered nodes | neighbouring slots (linear probing) |
| deletion | unlink a node | tombstones or backward shifting |
| bad hash function | longer chains, still correct | clusters, very slow near full |

Open addressing is the better fit when keys are small (integers, pointers), memory is tight, and lookups dominate. Chaining is easier to get right, tolerates load factors above 1 and deletes cleanly. When records are large, an open-addressing table usually stores pointers to them, so that empty slots stay cheap.

> [!DEEPER] Going deeper
> Real libraries take both sides. In Java's library, `HashMap` uses chaining with a default load factor of 0.75 and turns a bin into a red-black tree when a ninth entry is added to a bin that already holds 8 (if the table has fewer than 64 slots, it doubles the table instead), while `IdentityHashMap` and the per-thread map behind `ThreadLocal` use linear probing (see [inside HashMap](/collections-in-java#hashmap-internals) and [IdentityHashMap](/collections-in-java#special-maps)). CPython's `dict` uses open addressing with a probe sequence that mixes in more and more high bits of the hash, and grows the table once it is two-thirds full.

## Robin Hood, cuckoo and perfect hashing {#beyond-probing}

Three refinements change where keys may sit, in exchange for better guarantees.

**Robin Hood hashing** is linear probing with one extra rule. Every key knows its **probe distance**, how far it sits from its home slot. When an inserting key meets a resident that is closer to its own home than the newcomer is to its home, the newcomer takes the slot and the resident moves on to find another. Keys that are far from home take slots from keys that are near home, which evens out the probe distances: their average stays about the same, while their spread drops sharply, so very long searches become rare.

**Cuckoo hashing** gives every key exactly two possible slots, one from each of two hash functions, so a search looks at no more than 2 slots, even in the worst case. An insert puts the key into its first slot; if a resident is there, it is kicked out to its other slot, which may kick out another key, and so on. If this chain of evictions runs too long, the table picks new hash functions and rebuilds. With two hash functions this works well only while the table stays less than half full.

**Perfect hashing** applies when the set of keys is fixed in advance, such as the keywords of a programming language. Then one can choose a hash function with no collisions at all on that set, so every lookup takes one probe in the worst case. The FKS scheme does this for any static set of $n$ keys in $O(n)$ space, and tools such as GNU gperf generate a perfect hash function for a list of keywords.

> [!DEEPER] Going deeper
> **Robin Hood in numbers.** Say slot 4 holds a key whose home is 4 (distance 0), and a key with home 2 arrives there at distance 2. Robin Hood hands slot 4 to the newcomer and moves the old key on to slot 5, where it has distance 1. A search can also stop early: if it reaches a slot whose resident is closer to home than the searched key would be at that point, the key cannot be further on.
>
> **Cuckoo hashing.** Pagh and Rodler's analysis uses two tables, each a little more than $n$ slots, so the total load stays below 1/2. An insert then succeeds without a rebuild with high probability and costs expected $O(1)$ amortized, and lookups and deletes are $O(1)$ in the worst case. More hash functions per key, or buckets holding several keys, push the usable load much higher.
>
> **FKS perfect hashing** (Fredman, Komlós and Szemerédi) has two levels. A [universal hash function](/hashing#load-factor) first splits the $n$ keys into $n$ buckets; bucket $j$ receives $n_j$ keys. Each bucket then gets its own table of $n_j^2$ slots and its own universal hash function. In $n_j^2$ slots the expected number of colliding pairs is at most $\binom{n_j}{2}/n_j^2 < 1/2$, so a random function is collision-free with probability more than 1/2, and a few tries find one. For the first level, universal hashing makes the expected total $\sum_j n_j^2$ less than $2n$, so the whole structure needs $O(n)$ expected space.

## Interview questions on open addressing {#interview}

The questions interviewers ask about open addressing are mostly about the parts that are easy to get wrong.

- **Why do deleted slots need a marker?** Because search stops at EMPTY. Writing EMPTY over a deleted key cuts the probe path of every key that was placed beyond it, as the [search for 34](#deletion) showed.
- **What load factor would you allow with linear probing?** About 0.5 to 0.7. Knuth's formula gives 2.5 probes for a miss at 0.5 and 8.5 at 0.75.
- **Why should the table size be prime?** Quadratic probing then reaches $(M+1)/2$ different slots, and double hashing reaches all $M$ with any step from 1 to $M - 1$.
- **Why is the worst case still linear?** All keys can share one home, or one long run, so a single operation may probe every filled slot.

**Problem.** Take the 11-slot table built by linear probing [above](#linear-probing), with 22 in slot 0 and 13, 35, 46, 5, 16, 27 in slots 2 to 7. Delete 13 with a tombstone, then insert 24. Where does 24 go, how many probes does its insert take, and how many probes does a search for 46 take afterwards?

> [!SOLUTION] Show solution
>
> 1. The home of 24 is $24 \bmod 11 = 2$. Slot 2 holds the tombstone of 13, so the insert remembers slot 2 and keeps probing to make sure 24 is not already present.
> 2. Slots 3 to 7 hold 35, 46, 5, 16 and 27. Slot 8 is EMPTY, so 24 is absent. The insert probed slots 2 to 8:
>
>    $$
>    8 - 2 + 1 = 7 \text{ probes}.
>    $$
>
> 3. 24 goes into the remembered tombstone, slot 2.
> 4. A search for 46 starts at its home, slot 2, and meets 24, then 35 in slot 3, then 46 in slot 4: 3 probes, the same as before the delete.

**Problem.** A table must hold up to 1000 keys with quadratic probing, and every insert must be guaranteed to find a free slot. What is the smallest table size you can use?

> [!SOLUTION] Show solution
>
> 1. The 1000th insert finds 999 keys already in the table. The theorem guarantees it a free slot when $M$ is prime and $999 \le (M-1)/2$, so
>
>    $$
>    \begin{aligned}
>    \frac{M-1}{2} &\ge 999,\\
>    M &\ge 1999.
>    \end{aligned}
>    $$
>
> 2. 1999 is prime, so the smallest table size is 1999.
> 3. With $M = 1997$ a key reaches only $(1997 + 1)/2 = 999$ different slots, and the 1000th key can find all of them taken.

The [next chapter](/prefix-sums-and-subarray-problems#subarray-sum-k) puts hash maps to work on subarray problems, where a map from prefix sums to counts turns a quadratic search into a single pass.

## Practice {#practice}

> [!NOTE] Practice
> - [A pair that sums to the target](/hash-maps-problems-1#lc1); [Does any value repeat?](/hash-maps-problems-1#lc217); [Same letters, new order?](/hash-maps-problems-1#lc242); [The first letter that stands alone](/hash-maps-problems-1#lc387)
> - [Values common to two arrays](/hash-maps-problems-2#lc349); [Letter by letter rewriting](/hash-maps-problems-2#lc205); [Words that follow a pattern](/hash-maps-problems-2#lc290)
> - [A note from magazine letters](/hash-maps-problems-3#lc383); [Counting pairs of equal values](/hash-maps-problems-3#lc1512); [Elements with the top count](/hash-maps-problems-3#lc3005)
> - [A palindrome from given letters](/hash-maps-problems-4#lc409); [The digit square walk](/hash-maps-problems-4#lc202); [The value that fills more than half](/hash-maps-problems-4#lc169)
> - [A message once in 10 seconds](/design-problems-1#lc359); [A hash map built on one array](/design-problems-1#lc706)
> - [A cache that forgets the oldest](/design-problems-2#lc146); [A set with a random pick](/design-problems-2#lc380)
> - [A store of every version](/design-problems-3#lc981); [Hits in the last 5 minutes](/design-problems-3#lc362)
> - [A queue in a ring of fixed size](/design-problems-4#lc622); [Back and forward in a browser](/design-problems-4#lc1472)
> - [Snapshots of an array](/design-problems-5#lc1146); [A small bank](/design-problems-5#lc2043)
> - [A memory allocator with first fit](/design-problems-6#lc2502); [Login tokens that expire](/design-problems-6#lc1797)
> - Harder: the all [19 Round 2 chapters](/hash-maps-problems-5) of this pattern.
