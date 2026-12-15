---
title: "Hashing: Hash Functions, Chaining and Hash Maps in Practice"
slug: "hashing"
date: "2024-01-03T11:40:51.496Z"
updated: "2026-12-14"
description: "How a hash table finds a key in expected constant time: hash functions for integers and strings, why collisions cannot be avoided, separate chaining and its 1 + α cost, rehashing, and the hash map patterns interviews ask for, up to an LRU cache."
tags: [data-structures, algorithms, hashing, hash-table, separate-chaining, load-factor, lru-cache, c]
series: "Data Structures and Algorithms"
series_order: 23
teaches: [hash-function, division-method, multiplication-method, string-hashing-djb2, universal-hashing, pigeonhole-collisions, separate-chaining, load-factor, expected-chain-length-1-plus-alpha, rehashing-and-resizing, cryptographic-vs-table-hashes, hash-set-hash-map-applications, frequency-counting, lru-cache-hash-plus-dll]
mentions: [amortized-analysis, growth-by-doubling, open-addressing, rolling-hash, perfect-hashing, hashmap-internals-and-treeification, equals-hashcode-contract, hashes-macs, password-hashing-salting, lru, doubly-linked-node, header-sentinel-node, pointer-to-pointer-head-update, insert-at-head, big-theta, best-worst-average-case, two-sum-sorted, subarray-sum-equals-k-with-hashmap, strux-workbench]
prerequisites: [performance-of-algorithms, introduction-to-linked-lists, doubly-linked-lists-one-step-at-a-time, dynamic-arrays-and-amortized-analysis]
merged_from: [hashing, introduction-to-hashing]
---

A contact list, a compiler's table of variable names and a word processor that marks misspelled words all answer the same question many times a second: is this key present, and what goes with it? A sorted array answers with [binary search](/binary-search#probe-bound) in about $\log_2 n$ comparisons. A hash table answers in an expected constant number of steps, however many keys it holds, because it computes from the key itself where the key must be and looks only there.

This chapter builds hash tables that resolve collisions with linked lists, a method called separate chaining. It covers the hash functions that compute the bucket, the analysis that makes "expected constant time" precise, the growing of a table that fills up, and the hash map patterns that appear in almost every interview.

**Prerequisites:** [singly linked lists](/introduction-to-linked-lists) ([inserting at the head](/introduction-to-linked-lists#insert-front), [deleting by key](/introduction-to-linked-lists#delete)), [doubly linked lists](/doubly-linked-lists-one-step-at-a-time) for the LRU cache, [amortized analysis](/dynamic-arrays-and-amortized-analysis) for growing a table, and expected-case costs from [Measuring algorithms](/performance-of-algorithms). The animations come from [Strux](/strux-the-dsa-workbench), which runs the same C code as this chapter.

## Direct addressing and its limit {#direct-addressing}

Suppose every key is a small non-negative integer, such as a roll number from 0 to 99. An array of 100 slots then answers every question in one step: the record for roll number 42 lives in slot 42. This is **direct addressing**. Search, insert and delete each take $\Theta(1)$ time in the worst case, and no key is ever compared with another.

Direct addressing needs one slot for every possible key, and that is where it fails. For 10-digit phone numbers there are $10^{10}$ possible keys, and with an 8-byte pointer per slot the array takes $8 \times 10^{10}$ bytes, or 80 GB, to hold a contact list of perhaps 500 numbers. For strings the set of possible keys has no bound at all.

A **hash table** keeps the array small and computes the slot instead. A **hash function** $h$ maps every possible key to a bucket number in $\{0, 1, \dots, M-1\}$, where $M$ is the number of buckets, and the key is stored in bucket $h(k)$. With $M = 1000$ buckets, the contact list needs 8000 bytes of bucket pointers plus its 500 entries. The price is that two different keys can land in the same bucket, so the table must store the keys themselves and compare them. The rest of the chapter is about keeping those comparisons few.

> [!DEFINITION] Hash table vocabulary
>
> A table has $M$ **buckets** and holds $n$ keys. The **hash function** $h$ sends a key $k$ to its **home bucket** $h(k)$. Two different keys with the same home bucket form a **collision**. The **load factor** is $\alpha = n/M$, the average number of keys per bucket.

## Hash functions {#hash-functions}

A hash function has three jobs.

- **Be deterministic and agree with equality.** The same key must give the same bucket every time, and two keys that the program treats as equal must give the same bucket, or a lookup searches the wrong place. In Java this is the [hashCode contract](/java-object-methods#hashcode-contract).
- **Be fast.** The hash runs on every operation, so it should cost about as much as a few comparisons.
- **Spread the keys.** The keys an application really uses should fall evenly over the $M$ buckets. The ideal is **simple uniform hashing**: each key is equally likely to land in any bucket, independently of where the other keys land. No fixed function achieves this for every possible input, but good functions behave this way on real data, and the analysis later in the chapter assumes it.

A table hash does not need the properties of a cryptographic hash, such as the avalanche effect, where changing one input bit flips about half of the output bits. The [last section](#crypto-vs-table) compares the two kinds. A key is first turned into an integer (from a string's characters or a record's fields), and the integer is then reduced to a bucket number. The two classic reductions are the division method and the multiplication method.

### The division method {#division-method}

The **division method** takes the remainder:

$$
h(k) = k \bmod M .
$$

With $M = 7$, the key 36 goes to bucket 1, since $36 = 5 \times 7 + 1$. The method costs a single division, but the choice of $M$ matters. If $M = 2^p$, then $k \bmod M$ is just the lowest $p$ bits of $k$, and all the other bits are ignored. Keys that agree in their low bits then collide, and real keys often do: the addresses of 16-byte aligned memory blocks are all multiples of 16, so with $M = 8$ every one of them lands in bucket 0. Decimal keys show the same effect with $M = 10$, where 15, 25, 35, 45 and 55 all go to bucket 5. A prime $M$ that is not close to a power of 2 makes the remainder depend on every bit of $k$. Table sizes just below a power of 2 have a weakness of their own with string keys. With $M = 2^8 - 1 = 255$, a string read as a base-256 number leaves the same remainder as the sum of its characters, because $256 \bmod 255 = 1$, so anagrams collide. For integer keys like these, $M = 7$ works well. The program below hashes the multiples of 16 from 16 to 128.

```c title="modbits.c"
#include <stdio.h>
#include <stdint.h>

unsigned div_hash(unsigned k, unsigned m) {
    return k % m;
}

// multiplication method with M = 2^p buckets: the top p bits
unsigned mul_hash(uint32_t k, int p) {
    uint32_t prod = k * 2654435769u;  // k * A * 2^32, wraps mod 2^32
    return prod >> (32 - p);
}

int main(void) {
    printf("key  mod 8  mod 7  mul 8\n");
    for (unsigned k = 16; k <= 128; k += 16)
        printf("%3u  %5u  %5u  %5u\n", k, div_hash(k, 8),
               div_hash(k, 7), mul_hash(k, 3));
    return 0;
}
```

```text output-of="modbits.c"
key  mod 8  mod 7  mul 8
 16      0      2      7
 32      0      4      6
 48      0      6      5
 64      0      1      4
 80      0      3      3
 96      0      5      2
112      0      0      1
128      0      2      0
```

With $M = 8$ all eight keys share bucket 0, and every lookup has to walk past the others. With $M = 7$ they use all seven buckets, and only 16 and 128 share one. Figure 1 draws both tables. The last column comes from the multiplication method of the next section, which spreads the same keys over 8 buckets.

![Two hash tables for the keys 16, 32, 48, 64, 80, 96, 112 and 128. Above, with 8 buckets and k mod 8, all eight keys are stacked in bucket 0 and buckets 1 to 7 are empty. Below, with 7 buckets and k mod 7, bucket 0 holds 112, bucket 1 holds 64, bucket 2 holds 16 and 128, bucket 3 holds 80, bucket 4 holds 32, bucket 5 holds 96 and bucket 6 holds 48.](figures/division-buckets.svg)

*Figure 1. The same eight keys with a power-of-2 table size and with a prime table size.*

Hardware caches make the same choice on purpose: a cache takes the set for a memory address from a few bits just above the block offset ([cache mapping](/cache-mapping#direct-fields)), which costs nothing to compute but is also why an array walked with a power-of-2 stride can keep landing in the same few sets.

One trap in C concerns negative keys. The [`%` operator](/what-handles-operations-in-c#remainder) takes the sign of the dividend, so `-3 % 7` is $-3$, an index outside the table. Hash functions in C therefore work on unsigned integers, or correct the sign with `((k % M) + M) % M`.

<Quiz id="q1" />

### The multiplication method {#multiplication-method}

The **multiplication method** picks a constant $A$ with $0 < A < 1$, multiplies, and keeps the fractional part:

$$
h(k) = \bigl\lfloor M \cdot \operatorname{frac}(kA) \bigr\rfloor .
$$

Knuth suggests $A = (\sqrt{5} - 1)/2 \approx 0.618$. For $k = 16$, $16A \approx 9.889$, the fractional part is about $0.889$, and with $M = 8$ the bucket is $\lfloor 7.11 \rfloor = 7$, as in the last column above.

The value of $M$ is not critical here, so $M = 2^p$ is the usual choice, and then the method needs no division at all. Store $A$ as the 32-bit integer $s = \lfloor A \cdot 2^{32} \rfloor = 2654435769$. The product $k \cdot s$ computed in 32-bit unsigned arithmetic keeps only its low 32 bits, which approximate the fractional part of $kA$ scaled by $2^{32}$, and the top $p$ of those bits are the bucket. Those bits depend on every bit of $k$, so keys that share their low bits still spread out. Unsigned arithmetic in C wraps modulo $2^{32}$ by definition, which is exactly what the method needs; signed overflow is undefined behaviour, which is why hash code uses unsigned types.

### Hashing strings {#string-hashing}

A string has to become a number that depends on all of its characters. Adding the character codes is the obvious idea and a poor one. Anagrams collide: "listen" and "silent" both add up to 655. The sums also crowd into a narrow range, since a six-letter lowercase word sums to between 582 and 732, so most buckets of a large table would never be used.

A **polynomial hash** weights each character by its position. For a string $s_0 s_1 \dots s_{L-1}$ and a base $B$,

$$
\begin{aligned}
h &= s_0 B^{L-1} + s_1 B^{L-2}\\
&\quad + \dots + s_{L-1},
\end{aligned}
$$

computed one character at a time with Horner's rule, $h \leftarrow hB + c$, in unsigned arithmetic that wraps. Java's `String.hashCode` is this hash with $B = 31$. The **djb2** hash by Daniel J. Bernstein starts from $h = 5381$ and uses $B = 33$, so its loop body is $h \leftarrow 33h + c$, often written `(h << 5) + h + c`. The table index is then $h \bmod M$.

```c title="strhash.c"
#include <stdio.h>
#include <stdint.h>

uint32_t sum_hash(const char *s) {     // adds the character codes
    uint32_t h = 0;
    while (*s)
        h += (unsigned char)*s++;
    return h;
}

uint32_t djb2(const char *s) {         // h = 33h + c, starting at 5381
    uint32_t h = 5381;
    while (*s)
        h = h * 33 + (unsigned char)*s++;
    return h;
}

int main(void) {
    const char *w[] = {"listen", "silent", "ab", "ac"};
    for (int i = 0; i < 4; i++)
        printf("%-6s  sum %3lu  djb2 %9lu\n", w[i],
               (unsigned long)sum_hash(w[i]), (unsigned long)djb2(w[i]));
    return 0;
}
```

```text output-of="strhash.c"
listen  sum 655  djb2 192495636
silent  sum 655  djb2 466175796
ab      sum 195  djb2   5863208
ac      sum 196  djb2   5863209
```

The two anagrams now get different hashes. The last two lines show what djb2 does not do: changing the last character by one changes the hash by exactly one, because the last character is added with weight 1. Two consecutive hash values still go to different buckets for every $M \ge 2$, so this is harmless in a table, but djb2 has no avalanche effect and gives no protection against anyone who chooses keys on purpose. The same polynomial, updated as a window slides along a text, is the [rolling hash](/string-matching#rolling-hash) of the Rabin-Karp string search.

<Quiz id="q2" />

## Collisions cannot be avoided {#collisions}

When there are more possible keys than buckets, some keys must share a bucket. This is the **pigeonhole principle**: if more than $M$ items go into $M$ boxes, some box gets at least two. It holds for every hash function, so a table must be ready to store several keys in one bucket.

Collisions also come much earlier than intuition suggests. Under simple uniform hashing, the probability that $n$ keys all land in different buckets is

$$
\begin{aligned}
P &= \Bigl(1 - \frac{1}{M}\Bigr)\Bigl(1 - \frac{2}{M}\Bigr)\\
&\quad \cdots \Bigl(1 - \frac{n-1}{M}\Bigr),
\end{aligned}
$$

since the second key must avoid one bucket, the third must avoid two, and so on. With $M = 365$ this is the birthday problem: among 23 keys a collision has probability about 0.507. With a million buckets a collision is already more likely than not after 1178 keys, about $1.18\sqrt{M}$. A table with plenty of free buckets will therefore still see collisions almost at once.

The smallest example is two keys. With $M = 10$, the keys 15 and 25 both have home bucket 5.

<StruxReplay input="verify/strux/chain-collide-10.json" label="Watch 25 collide with 15 in Strux" />

There are two ways to store colliding keys. **Separate chaining**, the subject of the rest of this chapter, gives every bucket a linked list. **Open addressing**, the subject of the [next chapter](/open-addressing#one-array), stores every key in the array itself and looks for another free slot.

<Quiz id="q3" />

## Separate chaining {#chaining}

In a chained table each bucket holds the head pointer of a singly linked list of the entries whose home is that bucket. The three operations follow from the list operations.

- **Insert** computes the bucket and puts a new entry at the front of its chain, in $\Theta(1)$ time.
- **Search** computes the bucket and walks its chain, comparing keys, until it finds the key or reaches the end.
- **Delete** searches the chain and unlinks the entry, keeping a pointer to the link that points at the current entry.

The code below is the version Strux animates, with a counter for the key comparisons made by the last search.

```c id="chain-key"
#define M 7

struct entry {
    int key;
    struct entry *next;
};

struct entry *table[M];   // every bucket starts empty (NULL)
int comps;                // key comparisons made by the last search

int hash(int key) { return key % M; }   // keys are non-negative here

void insert(int key) {                  // at the front of its chain
    struct entry *e = malloc(sizeof *e);
    if (e == NULL) exit(1);
    int h = hash(key);
    e->key = key;
    e->next = table[h];
    table[h] = e;
}

struct entry *search(int key) {
    comps = 0;
    for (struct entry *p = table[hash(key)]; p != NULL; p = p->next) {
        comps++;
        if (p->key == key) return p;
    }
    return NULL;
}
```

The running example inserts 15, 8, 22, 29, 3, 11 and 40 into 7 buckets. The first four keys all leave remainder 1 when divided by 7, so they were chosen to collide, and bucket 1 holds the chain 29, 22, 8, 15, newest first because every insert goes to the front. A search for 8 goes to bucket 1 and finds 8 at the third entry, after 3 comparisons. A search for 36 also goes to bucket 1, compares with all 4 entries and reports that 36 is missing. A search for 13 goes to bucket 6, which is empty, and makes no comparisons at all.

<StruxReplay input="verify/strux/chain-search-deep.json" label="Watch the search for 8 in Strux" />

Inserting 36 then puts it at the front of bucket 1, which now holds 5 of the 8 keys, as Figure 2 shows.

![A table of 7 buckets drawn as a column of boxes numbered 0 to 6. Bucket 1 points to a chain of five entries, 36, 29, 22, 8 and 15, linked by arrows. Bucket 3 holds 3, bucket 4 holds 11 and bucket 5 holds 40. Buckets 0, 2 and 6 are empty. The new entry for 36 is highlighted at the front of bucket 1.](figures/chaining.svg)

*Figure 2. The table after inserting 36. New keys go to the front of their chain.*

<StruxReplay input="verify/strux/chain-insert-default.json" label="Watch 36 go to the front of its chain in Strux" />

The full program adds deletion and prints the table. Its `erase` walks a [pointer to the link](/introduction-to-linked-lists#interview) that points at the current entry, so unlinking the first entry of a chain needs no special case; Strux's delete topic keeps a second pointer one step behind instead, which does the same job.

<details><summary>Full program</summary>

```c title="chain.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#define M 7

struct entry {
    int key;
    struct entry *next;
};

struct entry *table[M];   // every bucket starts empty (NULL)
int comps;                // key comparisons made by the last search

int hash(int key) { return key % M; }   // keys are non-negative here

void insert(int key) {                  // at the front of its chain
    struct entry *e = malloc(sizeof *e);
    if (e == NULL) exit(1);
    int h = hash(key);
    e->key = key;
    e->next = table[h];
    table[h] = e;
}

struct entry *search(int key) {
    comps = 0;
    for (struct entry *p = table[hash(key)]; p != NULL; p = p->next) {
        comps++;
        if (p->key == key) return p;
    }
    return NULL;
}

bool erase(int key) {                   // unlink the entry, then free it
    struct entry **pp = &table[hash(key)];
    while (*pp != NULL && (*pp)->key != key)
        pp = &(*pp)->next;
    if (*pp == NULL) return false;
    struct entry *dead = *pp;
    *pp = dead->next;
    free(dead);
    return true;
}

void print_table(void) {
    for (int b = 0; b < M; b++) {
        printf("%d:", b);
        for (struct entry *p = table[b]; p != NULL; p = p->next)
            printf(" %d", p->key);
        printf("\n");
    }
}

void report(int key) {
    bool found = search(key) != NULL;
    printf("search %d: %s after %d comparisons\n", key,
           found ? "found" : "missing", comps);
}

int main(void) {
    int keys[] = {15, 8, 22, 29, 3, 11, 40};
    for (int i = 0; i < 7; i++)
        insert(keys[i]);
    report(8);
    report(36);
    report(13);
    insert(36);
    print_table();
    erase(22);
    report(15);
    for (int b = 0; b < M; b++)          // free every chain
        while (table[b] != NULL) erase(table[b]->key);
    return 0;
}
```

```text output-of="chain.c"
search 8: found after 3 comparisons
search 36: missing after 4 comparisons
search 13: missing after 0 comparisons
0:
1: 36 29 22 8 15
2:
3: 3
4: 11
5: 40
6:
search 15: found after 4 comparisons
```

</details>

Two details separate this table from a real hash map. A **map** stores a value with each key, and its insert must first search the chain, because putting a key that is already present should replace its value rather than add a second entry; that search costs as much as any other. A **set** stores keys only and also refuses duplicates. Strux's insert and the program above assume that each key is new. The table uses $\Theta(M + n)$ space in total: $M$ bucket pointers and one entry per key.

## Load factor and the cost of a search {#load-factor}

The load factor $\alpha = n/M$ is the average chain length. After inserting 36 the example table holds 8 keys in 7 buckets, so $\alpha = 8/7 \approx 1.14$. Under [open addressing](/open-addressing#one-array) $\alpha$ can never exceed 1, but with chaining it can be any value.

> [!THEOREM] Cost of a search with chaining
>
> Under simple uniform hashing, in a chained table with load factor $\alpha$:
>
> - an unsuccessful search makes $\alpha$ key comparisons on average;
> - a successful search for one of the $n$ keys, chosen uniformly, makes $1 + \alpha/2 - \alpha/(2n)$ key comparisons on average.
>
> Both take expected $\Theta(1 + \alpha)$ time, where the 1 covers computing the hash and reading the bucket.

The reason is simple. A key that is not in the table hashes to a uniformly random bucket, and the search walks that whole chain, whose expected length is $n/M = \alpha$. A search for a key that is present walks only the part of its chain in front of it. With insertion at the head, that part consists of the keys inserted after it into the same bucket, about half of the chain on average. The 1 in the time bound matters: even a search that lands on an empty bucket has to compute the hash.

So if the number of buckets grows in proportion to the number of keys, $\alpha$ stays below a constant and every operation takes expected $\Theta(1)$ time. If $M$ stays at 7 while 7000 keys arrive, $\alpha = 1000$, and the table is no better than 7 linked lists.

The theorem is about averages over random hash values, and a particular set of keys can do worse. In the example table, finding each of the 8 keys once costs $1 + 2 + 3 + 4 + 5$ comparisons in bucket 1 and one comparison in each of buckets 3, 4 and 5, so 18 in total, or 2.25 per key. The theorem predicts 1.5 for random keys at this load. The difference comes from the keys, five of which were chosen to share a bucket.

In the worst case all $n$ keys share one bucket, and a search takes $\Theta(n)$. No fixed hash function can rule this out, because by the pigeonhole principle some bucket is the home of at least $1/M$ of all possible keys, and an input made only of those keys collides completely. A poor hash function on unlucky data does the same by accident.

<Quiz id="q4" />

> [!DEEPER] Going deeper: where 1 + α/2 − α/(2n) comes from
>
> Let the keys be $x_1, \dots, x_n$ in the order they were inserted. Because each insert goes to the front of its chain, a search for $x_i$ compares with $x_i$ itself and with every later key $x_j$, $j > i$, that has the same home bucket. Under simple uniform hashing each such $j$ shares the bucket with probability $1/M$. Averaging over the $n$ keys,
>
> $$
> \begin{aligned}
> &\frac{1}{n} \sum_{i=1}^{n} \Bigl(1 + \sum_{j=i+1}^{n} \frac{1}{M}\Bigr)\\
> &\quad= 1 + \frac{1}{nM} \sum_{i=1}^{n} (n - i)\\
> &\quad= 1 + \frac{n-1}{2M}\\
> &\quad= 1 + \frac{\alpha}{2} - \frac{\alpha}{2n}.
> \end{aligned}
> $$
>
> For the unsuccessful case, the expected length of the chain in a random bucket is the sum over the $n$ keys of the probability $1/M$ that each lives there, which is $\alpha$.

> [!DEEPER] Going deeper: hash flooding and universal hashing
>
> Since every fixed hash function has a set of keys that all collide, an attacker who knows the function can send exactly those keys. Inserting $n$ of them costs $0 + 1 + \dots + (n-1)$ comparisons when each insert first checks for a duplicate, which is $\Theta(n^2)$ in total. Crosby and Wallach described such algorithmic complexity attacks in 2003, and in 2011 Klink and Wälde showed that a single web request carrying many colliding form-field names could keep a server's processor busy far longer than any normal request, in several popular languages.
>
> The defence is to choose the hash function at random when the table is created, so the attacker cannot know it. A family $H$ of functions is **universal** if for every two different keys $x \ne y$, a function drawn at random from $H$ gives $\Pr[h(x) = h(y)] \le 1/M$. Carter and Wegman gave the classic family for integer keys: pick a prime $p$ larger than every key and set
>
> $$
> h_{a,b}(k) = \bigl((ak + b) \bmod p\bigr) \bmod M,
> $$
>
> with $a$ drawn from $\{1, \dots, p-1\}$ and $b$ from $\{0, \dots, p-1\}$. With a universal family the chain holding any given key has expected length at most $1 + \alpha$ for every input, because the average is now taken over the random choice of $h$ instead of over the keys. Today the usual tool is a keyed hash: Python hashes strings and bytes with SipHash under a random key chosen when the interpreter starts, and Java's `HashMap` turns a long chain into a red-black tree, so for comparable keys such as strings a flooded bucket costs $O(\log n)$ per search ([inside HashMap](/collections-in-java#hashmap-internals)).

## Rehashing when the table fills {#rehashing}

A table that keeps $M$ fixed loses its constant time as $n$ grows, so a hash table grows the way a [dynamic array](/dynamic-arrays-and-amortized-analysis#aggregate) does. When $\alpha$ passes a limit, it allocates twice as many buckets and moves every entry into the new array. Every entry has to be rehashed, because a key's bucket depends on $M$: $k \bmod 2M$ equals either $k \bmod M$ or $k \bmod M + M$, so each old chain splits between two new buckets.

Strux's version grows when the table holds more than 2 keys per bucket. Because the size now changes, the bucket array is allocated with `calloc` and reached through the pointer `buckets`, its size is kept in the variable `m`, and `moves` counts relinked entries. `grow` moves the existing entries without allocating new ones: it unlinks each entry from its old chain and links it at the front of its new chain.

```c id="grow-key"
void grow(void) {                // twice the buckets; relink every entry
    int new_m = 2 * m;
    struct entry **fresh = calloc(new_m, sizeof *fresh);
    if (fresh == NULL) exit(1);
    for (int b = 0; b < m; b++) {
        struct entry *e = buckets[b];
        while (e != NULL) {
            struct entry *next = e->next;
            int h = e->key % new_m;      // the bucket changes with m
            e->next = fresh[h];          // front of its new chain
            fresh[h] = e;
            e = next;
            moves++;
        }
    }
    free(buckets);
    buckets = fresh;
    m = new_m;
}
```

In the example, the keys 3, 7, 10, 12, 17 and 26 fill 3 buckets with exactly 2 keys each. Inserting 21 makes 7 keys, more than $2 \times 3 = 6$, so the table grows to 6 buckets and all 7 entries move. Old bucket 0 held 21, 12 and 3; under $k \bmod 6$, 12 stays in bucket 0 while 21 and 3 move to bucket 3. The chain lengths become 1, 1, 1, 2, 1 and 1.

![Two tables. Above, the old table with 3 buckets after inserting 21: bucket 0 holds 21, 12 and 3, bucket 1 holds 10 and 7, bucket 2 holds 26 and 17, and a label says that 7 keys in 3 buckets is more than 2 per bucket, so the table grows. Below, the new table with 6 buckets: bucket 0 holds 12, bucket 1 holds 7, bucket 2 holds 26, bucket 3 holds 3 and 21, bucket 4 holds 10 and bucket 5 holds 17. The keys of old bucket 0, 21, 12 and 3, are highlighted in both tables.](figures/rehash.svg)

*Figure 3. Growing from 3 to 6 buckets. Each old chain splits between bucket b and bucket b + 3.*

<StruxReplay input="verify/strux/chain-rehash-grow.json" label="Watch the table grow in Strux" />

One insert that triggers a grow costs $\Theta(n)$, but grows are rare. Starting from one bucket, the table grows when the count reaches 3, 5, 9, 17 and so on, and each grow moves about twice as many keys as the one before, so the total stays below about two moves per insert. The program below inserts 1000 keys into a table that starts with one bucket: 9 grows move 1031 entries, about one move per insert. So an insert costs amortized $O(1)$ time, by the same argument as for doubling an array.

<details><summary>Full program</summary>

```c title="rehash.c"
#include <stdio.h>
#include <stdlib.h>
#define MAX_LOAD 2               // grow when keys > 2 per bucket

struct entry {
    int key;
    struct entry *next;
};

struct entry **buckets;          // the table in use
int m;                           // how many buckets it has
int count;                       // how many keys it holds
long moves;                      // entries relinked by grow()

void grow(void) {                // twice the buckets; relink every entry
    int new_m = 2 * m;
    struct entry **fresh = calloc(new_m, sizeof *fresh);
    if (fresh == NULL) exit(1);
    for (int b = 0; b < m; b++) {
        struct entry *e = buckets[b];
        while (e != NULL) {
            struct entry *next = e->next;
            int h = e->key % new_m;      // the bucket changes with m
            e->next = fresh[h];          // front of its new chain
            fresh[h] = e;
            e = next;
            moves++;
        }
    }
    free(buckets);
    buckets = fresh;
    m = new_m;
}

void insert(int key) {           // at the front, then grow if too full
    struct entry *e = malloc(sizeof *e);
    if (e == NULL) exit(1);
    e->key = key;
    e->next = buckets[key % m];
    buckets[key % m] = e;
    count++;
    if (count > MAX_LOAD * m)
        grow();
}

void start(int buckets_wanted) {
    buckets = calloc(buckets_wanted, sizeof *buckets);
    if (buckets == NULL) exit(1);
    m = buckets_wanted;
    count = 0;
    moves = 0;
}

void finish(void) {
    for (int b = 0; b < m; b++)
        while (buckets[b] != NULL) {
            struct entry *dead = buckets[b];
            buckets[b] = dead->next;
            free(dead);
        }
    free(buckets);
}

void print_table(void) {
    for (int b = 0; b < m; b++) {
        printf("%d:", b);
        for (struct entry *e = buckets[b]; e != NULL; e = e->next)
            printf(" %d", e->key);
        printf("\n");
    }
}

int main(void) {
    int keys[] = {3, 7, 10, 12, 17, 26, 21};
    start(3);
    for (int i = 0; i < 7; i++)
        insert(keys[i]);
    printf("%d keys, %d buckets, %ld moves\n", count, m, moves);
    print_table();
    finish();

    start(1);
    for (int k = 0; k < 1000; k++)
        insert(k);
    printf("%d keys, %d buckets, %ld moves\n", count, m, moves);
    finish();
    return 0;
}
```

```text output-of="rehash.c"
7 keys, 6 buckets, 7 moves
0: 12
1: 7
2: 26
3: 3 21
4: 10
5: 17
1000 keys, 512 buckets, 1031 moves
```

</details>

Three practical points come with growing. Doubling a prime $M$ gives an even size, so tables that use the division method usually grow to the next prime after $2M$ from a stored list, while tables with power-of-2 sizes mix the bits of the hash before using its low bits. A table that shrinks a lot can halve its size when $\alpha$ falls far below the limit, as [dynamic arrays do](/dynamic-arrays-and-amortized-analysis#shrinking). And because one unlucky insert pauses for a whole grow, systems that need steady response times, such as the Redis database, rehash incrementally, moving a few buckets on every operation until the old table is empty.

> [!DEEPER] Going deeper: Java's HashMap
>
> Java's `HashMap` chains, keeps its table size a power of 2 (16 by default) and doubles it when $n$ exceeds 0.75 times the table size. Because a power-of-2 size keeps only the low bits, it first mixes the high 16 bits of `hashCode()` into the low 16 with `h ^ (h >>> 16)`. When an insert finds 8 entries already in its bin and the table has at least 64 buckets, the bin becomes a red-black tree; a smaller table doubles instead. [Inside HashMap](/collections-in-java#hashmap-internals) traces these steps.

<Quiz id="q5" />

> [!STRUX] Practice in Strux
> - [Hashing](strux:course/hashing) is a guided course through insert, search, delete and growing a chained table, with a note on what to watch at each step.
> - [Delete with chaining](strux:topic/chain-delete) has presets for the first, the middle, the last and the only entry of a chain; predict which arrow changes before pressing play.
> - [Delete with chaining against search with chaining](strux:compare/chain-delete,chain-search) runs both side by side; type the keys 15 8 22 29 3 11 40 with 7 buckets and the key 22 into both and compare how far each walks.

## Hash sets and hash maps in practice {#in-practice}

A **hash set** stores keys and answers "is this key present?". A **hash map** stores a value with each key and answers "what is stored under this key?". Both insert, look up and delete in expected $O(1)$ time, but they keep no order: iterating over a hash map visits the buckets in turn. When sorted order or range queries matter, a [binary search tree](/binary-search-trees) is the right structure. C has no hash map in its standard library, but [GLib](/what-is-the-c-library#glib) provides `GHashTable`; Java has `HashMap` and `HashSet` ([Collections](/collections-in-java#maps)), and Python has `dict` and `set`.

Most interview uses of a hash map follow three patterns: count things, remember what has been seen, and group items under a computed key.

### Counting with a map {#frequency-counting}

To count how often each word occurs, map each word to a counter: look the word up, add 1 if it is there, and insert it with count 1 if it is not. The function below does this on a chained table of strings, hashed with djb2.

```c id="freq-key"
void add_word(const char *w) {           // find the word, or insert it
    uint32_t h = djb2(w) % M;
    for (struct item *p = table[h]; p != NULL; p = p->next)
        if (strcmp(p->word, w) == 0) {
            p->count++;                  // seen before: one more
            return;
        }
    struct item *it = malloc(sizeof *it);
    if (it == NULL) exit(1);
    snprintf(it->word, sizeof it->word, "%s", w);
    it->count = 1;                       // first time: count 1
    it->next = table[h];
    table[h] = it;
}
```

On the text "the cat and the hat and the bat sat" the table ends up with 6 words: "the" with count 3, "and" with count 2, and four words with count 1. The program prints them in bucket order, which has nothing to do with the order of the text. Keys that are strings must be compared with `strcmp`; comparing the pointers with `==` would only test whether two pointers name the same array.

<details><summary>Full program</summary>

```c title="freq.c"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define M 7

struct item {
    char word[16];
    int count;
    struct item *next;
};

struct item *table[M];

uint32_t djb2(const char *s) {
    uint32_t h = 5381;
    while (*s)
        h = h * 33 + (unsigned char)*s++;
    return h;
}

void add_word(const char *w) {           // find the word, or insert it
    uint32_t h = djb2(w) % M;
    for (struct item *p = table[h]; p != NULL; p = p->next)
        if (strcmp(p->word, w) == 0) {
            p->count++;                  // seen before: one more
            return;
        }
    struct item *it = malloc(sizeof *it);
    if (it == NULL) exit(1);
    snprintf(it->word, sizeof it->word, "%s", w);
    it->count = 1;                       // first time: count 1
    it->next = table[h];
    table[h] = it;
}

int main(void) {
    char text[] = "the cat and the hat and the bat sat";
    for (char *w = strtok(text, " "); w != NULL; w = strtok(NULL, " "))
        add_word(w);
    for (int b = 0; b < M; b++)
        for (struct item *p = table[b]; p != NULL; p = p->next)
            printf("bucket %d: %s %d\n", b, p->word, p->count);
    for (int b = 0; b < M; b++)
        while (table[b] != NULL) {
            struct item *dead = table[b];
            table[b] = dead->next;
            free(dead);
        }
    return 0;
}
```

```text output-of="freq.c"
bucket 1: bat 1
bucket 2: the 3
bucket 4: hat 1
bucket 4: and 2
bucket 5: cat 1
bucket 6: sat 1
```

</details>

Counting answers a family of questions. Two strings are anagrams when their letter counts agree, the first unique character of a string is the first one whose count is 1, and the $k$ most frequent elements come from the counts, as the [interview section](#interview) shows.

### Remembering what has been seen: two-sum {#two-sum}

The **two-sum** problem gives an array and a target and asks for two positions $i < j$ with $a[i] + a[j]$ equal to the target. Trying every pair takes $\Theta(n^2)$ time. One pass with a hash map from value to position takes expected $\Theta(n)$ time: for each $a[j]$, look up the complement, the target minus $a[j]$, among the values already seen; if it is there, the pair is found, and otherwise store $a[j]$ with its position $j$.

Take $a = [3, 1, 4, 6]$ and target 7. At position 0 the complement 4 has not been seen, so 3 is stored. At position 1 the complement 6 has not been seen, so 1 is stored. At position 2 the complement of 4 is 3, which was stored at position 0, so the answer is the pair of positions 0 and 2. The lookup comes before the store so that a value cannot pair with itself: with target 6, a single 3 must not count as $3 + 3$. If the array is sorted, two pointers moving inward solve the same problem in $O(1)$ extra space ([array patterns](/array-problem-patterns#two-sum-sorted)).

A set of seen values also decides whether an array contains a duplicate, and a map from prefix sums to counts finds the subarrays with a given sum ([prefix sums](/prefix-sums-and-subarray-problems#subarray-sum-k)).

## An LRU cache: a hash map plus a doubly linked list {#lru-cache}

A cache keeps a limited number of recently used items. When it is full and a new item arrives, a **least recently used (LRU)** cache evicts the item that was used longest ago. The interview version asks for `get(key)`, which returns the value and counts as a use, and `put(key, value)`, which inserts or updates and may evict, both in $O(1)$ time.

Neither structure alone is enough. A hash map finds a key in $O(1)$ expected time but knows nothing about the order of use. A list kept in order of use can move a node to the front and find the least recent node at the back in $O(1)$ time, but finding a key in a list takes $\Theta(n)$. The LRU cache uses both: the map sends each key to its node, and a doubly linked list orders the nodes from most recent at the front to least recent at the back. The list must be doubly linked because a node found through the map has to be [unlinked in $O(1)$ time](/doubly-linked-lists-one-step-at-a-time#delete) without walking the list to find its predecessor, and a sentinel node removes the special cases at both ends.

```c id="lru-key"
bool get(int key, int *value) {
    struct node *n = find(key);
    if (n == NULL) return false;
    move_to_front(n);              // now the most recently used
    *value = n->value;
    return true;
}

void evict(void) {                 // the back of the list is least recent
    struct node *old = head.prev;
    printf("evict %d\n", old->key);
    unlink_node(old);
    map_remove(old);               // the node knows its own key
    free(old);
    size--;
}

void put(int key, int value) {
    struct node *n = find(key);
    if (n != NULL) {               // present: new value, most recent
        n->value = value;
        move_to_front(n);
        return;
    }
    if (size == cap) evict();      // full: drop the least recent
    add_node(key, value);          // into the map, at the front
}
```

The `get` here returns `false` for a missing key and passes the value through a pointer, since any integer, including $-1$, could be a stored value. Each node stores its key as well as its value, so that eviction, which reaches the node from the back of the list, can also delete the key from the map.

With capacity 2, the sequence `put(1, 1)`, `put(2, 2)`, `get(1)` leaves the list as 1, 2, since key 1 was just used. Then `put(3, 3)` finds the cache full and evicts 2, the least recently used key, and `get(2)` misses. Next `put(4, 4)` evicts 1, so `get(1)` misses while `get(3)` and `get(4)` return 3 and 4. The program below prints exactly this, and Figure 4 shows the two structures after `put(3, 3)`.

![Two parts. On the left, a hash map with 7 buckets drawn as a column: bucket 1 points to the list entry for key 1 and bucket 3 points to the list entry for key 3. On the right, a doubly linked list through a sentinel: the sentinel, then the entry with key 3 and value 3, then the entry with key 1 and value 1, then back to the sentinel, with next arrows to the right and prev arrows to the left. Labels mark key 3 as most recent and key 1 as least recent, and a dashed red entry for key 2 below them is marked as evicted by put(3, 3).](figures/lru.svg)

*Figure 4. The LRU cache after put(3, 3) with capacity 2. The map finds a node; the list orders the nodes by use.*

<details><summary>Full program</summary>

```c title="lru.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#define M 7                       // buckets of the key -> node map

struct node {
    int key, value;
    struct node *prev, *next;     // the recency list
    struct node *chain;           // the map's bucket chain
};

struct node *bucket[M];
struct node head = {0, 0, &head, &head, NULL};  // sentinel of the list
int size, cap = 2;

struct node *find(int key) {
    for (struct node *n = bucket[key % M]; n != NULL; n = n->chain)
        if (n->key == key) return n;
    return NULL;
}

void map_add(struct node *n) {
    n->chain = bucket[n->key % M];
    bucket[n->key % M] = n;
}

void map_remove(struct node *n) {
    struct node **pp = &bucket[n->key % M];
    while (*pp != n)
        pp = &(*pp)->chain;
    *pp = n->chain;
}

void unlink_node(struct node *n) {
    n->prev->next = n->next;
    n->next->prev = n->prev;
}

void push_front(struct node *n) {  // right after the sentinel
    n->prev = &head;
    n->next = head.next;
    head.next->prev = n;
    head.next = n;
}

void move_to_front(struct node *n) {
    unlink_node(n);
    push_front(n);
}

void add_node(int key, int value) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) exit(1);
    n->key = key;
    n->value = value;
    map_add(n);
    push_front(n);
    size++;
}

bool get(int key, int *value) {
    struct node *n = find(key);
    if (n == NULL) return false;
    move_to_front(n);              // now the most recently used
    *value = n->value;
    return true;
}

void evict(void) {                 // the back of the list is least recent
    struct node *old = head.prev;
    printf("evict %d\n", old->key);
    unlink_node(old);
    map_remove(old);               // the node knows its own key
    free(old);
    size--;
}

void put(int key, int value) {
    struct node *n = find(key);
    if (n != NULL) {               // present: new value, most recent
        n->value = value;
        move_to_front(n);
        return;
    }
    if (size == cap) evict();      // full: drop the least recent
    add_node(key, value);          // into the map, at the front
}

void show_get(int key) {
    int v;
    if (get(key, &v))
        printf("get %d -> %d\n", key, v);
    else
        printf("get %d -> miss\n", key);
}

int main(void) {
    put(1, 1);
    put(2, 2);
    show_get(1);
    put(3, 3);
    show_get(2);
    put(4, 4);
    show_get(1);
    show_get(3);
    show_get(4);
    printf("most to least recent:");
    for (struct node *n = head.next; n != &head; n = n->next)
        printf(" %d", n->key);
    printf("\n");
    while (head.next != &head) {
        struct node *n = head.next;
        unlink_node(n);
        free(n);
    }
    return 0;
}
```

```text output-of="lru.c"
get 1 -> 1
evict 2
get 2 -> miss
evict 1
get 1 -> miss
get 3 -> 3
get 4 -> 4
most to least recent: 4 3
```

</details>

Operating systems face the same problem when they choose a page to evict, but they cannot move a list node on every memory access, so they approximate LRU ([page replacement](/page-replacement#exact-lru)). In Java, a `LinkedHashMap` created in access order, with `removeEldestEntry` overridden, is an LRU cache in a few lines.

<Quiz id="q6" />

## Table hashes and cryptographic hashes {#crypto-vs-table}

Both kinds of hash map data of any length to a fixed-size value, but they serve different purposes.

A **table hash**, such as djb2 or the multiplication method, produces an index into a table of $M$ buckets. It must be as fast as possible and spread typical keys. Collisions are expected and handled by the table, so nothing is lost when two keys collide.

A **cryptographic hash**, such as SHA-256 with its 256-bit output, must make three things infeasible: finding an input with a given hash (preimage resistance), finding a second input with the same hash as a given one (second-preimage resistance), and finding any two inputs with the same hash (collision resistance). It also shows the avalanche effect. These hashes check downloads and stored files, are what digital signatures sign, and are a building block of password storage, which adds a salt and a deliberately slow function ([hash functions](/cryptography-for-operating-systems#hashes)). They are many times slower than djb2, so an ordinary table gains nothing from them.

A cryptographic hash counts as broken once collisions can be found in practice. MD5, with 128-bit output, is broken: Xiaoyun Wang and her colleagues announced MD5 collisions in 2004, and by 2006 a laptop could find one in under a minute. SHA-1 followed in 2017, when the SHAttered attack produced two different PDF files with the same SHA-1 hash. MD5 still works as a checksum against accidental corruption, but it must not be used where someone may tamper with the data on purpose.

Between the two kinds sit keyed hashes such as SipHash, used by the flooding defences above. They are fast enough for a hash table, and a random secret key stops an attacker from computing collisions in advance.

<Quiz id="q7" />

## Interview questions {#interview}

**How does a hash map work?** It computes a hash of the key, reduces it to a bucket index, and searches that bucket's chain, comparing keys with equality. Insert adds the key there when it is new and replaces the value otherwise. When the load factor passes a limit, the table doubles and rehashes every entry. Under a good hash function each operation takes expected $O(1)$ time, and amortized $O(1)$ including the growing.

**What happens when two keys collide?** Both are stored, in the same chain under chaining or in different slots under open addressing, and a lookup tells them apart by comparing the keys. This is why equal keys must have equal hashes and why the key itself must be stored.

**Why is the worst case $\Theta(n)$?** All $n$ keys can land in one bucket, by bad luck, with a poor hash function, or by an attacker. Random or keyed hash functions make this unlikely, and Java's tree bins bound a crowded bucket at $O(\log n)$ when the keys are comparable.

**When is a hash map the wrong choice?** When the keys must be visited in sorted order, when queries ask for ranges or the nearest key, or when a guaranteed worst case is required. A balanced search tree gives all three at $O(\log n)$ per operation.

**Problem (LeetCode 49, Group Anagrams).** Given a list of words, group the words that are anagrams of each other.

> [!SOLUTION] Show solution
>
> 1. Two words are anagrams exactly when they have the same letters with the same counts, so give each word a key that depends only on its letters: the word with its letters sorted ("eat", "tea" and "ate" all become "aet"), or its 26 letter counts.
> 2. Use a hash map from that key to a list of words. For each word, compute the key, and append the word to the list stored under the key, creating the list if the key is new.
> 3. The lists in the map are the groups. With sorted keys the time is $O(n\,L \log L)$ for $n$ words of length at most $L$; with count keys it is $O(nL)$.

**Problem (LeetCode 128, Longest Consecutive Sequence).** Given an unsorted array of integers, find the length of the longest run of consecutive values, such as 1, 2, 3, 4, in $O(n)$ expected time.

> [!SOLUTION] Show solution
>
> 1. Put every value in a hash set.
> 2. For each value $x$ in the set, start counting only if $x - 1$ is not in the set, so that $x$ is the first value of its run. Then look up $x + 1$, $x + 2$, and so on, while they are present, and record the length of the run.
> 3. Each value is looked up as a successor at most once, inside the walk of the single run that contains it, and every run is walked only from its first value. The total work is therefore $O(n)$ expected, although the inner loop looks quadratic. Sorting the array first would cost $O(n \log n)$.

**Problem (LeetCode 347, Top K Frequent Elements).** Return the $k$ most frequent values of an array.

> [!SOLUTION] Show solution
>
> 1. Count each value with a hash map, as in the word counter, in expected $O(n)$ time.
> 2. A count lies between 1 and $n$, so make an array of $n + 1$ lists and put each value in the list at index equal to its count.
> 3. Walk the lists from index $n$ down to 1, collecting values until $k$ have been collected. The total time is expected $O(n)$. A [min-heap of size $k$](/heaps-priority-queues-and-heapsort#top-k) over the counts also works in $O(n \log k)$ time.

LeetCode 146 (LRU Cache) is the cache of the [previous section](#lru-cache), and LeetCode 1 (Two Sum) is the [two-sum](#two-sum) pattern. The same three patterns solve 217 (Contains Duplicate), 242 (Valid Anagram), 349 (Intersection of Two Arrays), 387 (First Unique Character in a String), 205 (Isomorphic Strings) and 290 (Word Pattern), which map each character or word to its partner. For 202 (Happy Number) a set of seen values detects the repeating cycle, for 136 (Single Number) a set works but an XOR of all values needs no extra space, and 138 (Copy List with Random Pointer) maps each old node to its copy.

<Quiz id="q8" />

Every table in this chapter has room for any number of keys, because a chain can always grow. [Open addressing](/open-addressing) stores the keys in the bucket array itself and follows a probe sequence when the home slot is taken, which saves the pointers but brings clustering and a delicate delete operation.
