---
title: "Design 6: Memory Block Allocator and Tokens with Expiry"
slug: "design-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two design problems solved by choosing what the stored elements are: a memory allocator that stores only its blocks and reads the free space from the gaps, and a login-token manager that keeps tokens in expiry order next to a hash map."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 72
teaches: [lc2502-design-memory-allocator, lc1797-design-authentication-manager]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing, design-problems-5]
merged_from: []
---

A design problem asks for a small set of operations on a stored collection, and the work is to choose the structure whose cheap operations match the frequent ones. The routine from the earlier chapters is the same each time: list the operations, find the one that is called most, pick the structure that makes it cheap, and state the cost of every operation. The [rate limiter and hash map](/design-problems-1) used a table and an array, the [LRU cache](/design-problems-2) paired a hash map with a doubly linked list, and the [snapshot array and bank](/design-problems-5) kept history cheaply. This chapter adds one more decision to the routine: what the stored elements are, and in what order they are kept. The first problem is a memory allocator that stores its allocated blocks instead of its memory cells. The second is a login-token manager that keeps tokens in a list ordered by expiry time, with a hash map beside it, which is the pair of structures from the LRU cache in a new role.

## A memory allocator with first fit {#lc2502}

Practise it on LeetCode: 2502. Design Memory Allocator.

A memory has $n$ units numbered 0 to $n - 1$, all free at the start. The call `allocate(size, id)` looks for the leftmost run of `size` consecutive free units, marks them as owned by `id`, and returns the first unit of the run, or $-1$ when no run is long enough. This rule is called first fit. The ids are positive numbers, and one id may own several blocks. The call `free(id)` releases every unit owned by `id` and returns how many units it released, which is 0 for an id that owns nothing.

Our example uses a memory of 10 units. The first call, `allocate(3, 1)`, returns 0 and takes units 0 to 2. The next two calls, `allocate(2, 2)` and `allocate(1, 3)`, take units 3 to 4 and unit 5. Then `free(2)` releases units 3 and 4, and `allocate(2, 4)` returns 3, because the leftmost run of two free units is exactly that hole. The output below lists all eleven calls and their answers.

### Brute force {#lc2502-brute}

The direct solution keeps one cell per unit, with 0 for a free unit and the owner's id otherwise. For `allocate`, it scans the units from the left while counting the length of the current run of free cells, and when the run reaches `size` it marks the cells and returns the start of the run. For `free`, it scans all the cells and clears those owned by the id. Every call costs about $n$ steps. With 1000 units and 1000 calls that is about a million cell visits, which is fine for the stated limits, but the interviewer's usual follow-up is what happens with a billion units. A table of a billion cells would not fit in memory, and scanning it for each call would take far too long.

<details><summary>Brute force program</summary>

```c title="block_alloc_brute.c"
#include <stdio.h>

#define MAXN 1000

/* Brute force: one cell per memory unit,
   owner[u] = 0 when free, else the id.
   allocate scans every unit for a run of
   size free cells, free scans every unit:
   cost n per call. */
typedef struct {
    int owner[MAXN];
    int n;
} Cells;

void cells_init(Cells *c, int n)
{
    int u;
    for (u = 0; u < n; u++)
        c->owner[u] = 0;
    c->n = n;
}

int cells_get(Cells *c, int size, int id)
{
    int u, run = 0, t;
    for (u = 0; u < c->n; u++) {
        run = c->owner[u] == 0 ? run + 1 : 0;
        if (run == size) {
            for (t = u - size + 1; t <= u; t++)
                c->owner[t] = id;
            return u - size + 1;
        }
    }
    return -1;
}

int cells_release(Cells *c, int id)
{
    int u, freed = 0;
    for (u = 0; u < c->n; u++)
        if (c->owner[u] == id) {
            c->owner[u] = 0;
            freed++;
        }
    return freed;
}

int main(void)
{
    static Cells c;
    cells_init(&c, 10);
    printf("allocate 3 for 1 -> %d\n", cells_get(&c, 3, 1));
    printf("allocate 2 for 2 -> %d\n", cells_get(&c, 2, 2));
    printf("allocate 1 for 3 -> %d\n", cells_get(&c, 1, 3));
    printf("free 2 -> %d\n", cells_release(&c, 2));
    printf("allocate 2 for 4 -> %d\n", cells_get(&c, 2, 4));
    printf("allocate 5 for 5 -> %d\n", cells_get(&c, 5, 5));
    printf("free 1 -> %d\n", cells_release(&c, 1));
    printf("allocate 4 for 5 -> %d\n", cells_get(&c, 4, 5));
    printf("allocate 3 for 4 -> %d\n", cells_get(&c, 3, 4));
    printf("free 4 -> %d\n", cells_release(&c, 4));
    printf("free 9 -> %d\n", cells_release(&c, 9));
    return 0;
}
```

```text output-of="block_alloc_brute.c"
allocate 3 for 1 -> 0
allocate 2 for 2 -> 3
allocate 1 for 3 -> 5
free 2 -> 2
allocate 2 for 4 -> 3
allocate 5 for 5 -> -1
free 1 -> 3
allocate 4 for 5 -> 6
allocate 3 for 4 -> 0
free 4 -> 5
free 9 -> 0
```

</details>

### The key observation {#lc2502-idea}

Memory is a few blocks with gaps between them, and storing every cell records the same information many times. Store only the allocated blocks, each as a triple of start, size and id, in an array sorted by start. The free space is then implied: it is the gap before the first block, the gaps between neighbouring blocks, and the gap after the last block. The gap before a block starts where the previous block ended, so its length is the start of the next block minus the end of the previous one.

For `allocate`, walk through the blocks from left to right, compute each gap, and put the new block into the first gap that is large enough. Because the array is sorted by start, the first gap that fits in this order is the leftmost one, which is the gap first fit requires. Inserting the block at that position keeps the array sorted. For `free`, one pass copies every block whose id differs from the given id towards the front and sums the sizes of the others. The array stays sorted because the blocks that remain keep their relative order. The cost of a call follows the number of live blocks $b$, whatever $n$ is.

The invariant to state aloud is that the blocks are sorted by start and never overlap. Each operation preserves it, and every gap computed from it is at least 0.

### The solution in C {#lc2502-code}

The structure `Alloc` holds a pointer to the block array, the number of blocks in use `nb`, and the memory size `n`. The array is allocated with room for `n` blocks. That is enough because every block has at least one unit and blocks do not overlap, so there can never be more than $n$ of them.

In `alloc_get`, the variable `end` is the first unit after the previous block, and it starts at 0. The loop runs `j` from 0 up to and including `nb`. For `j` below `nb`, the gap is `b[j].start - end`. For `j` equal to `nb`, there is no next block, so the right edge is the end of memory, `n`, and the loop looks at the final gap. If the gap is at least `size`, the blocks from `j` onwards move one place to the right to make room, the new block is stored at position `j` with start `end`, and `end` is returned. Otherwise `end` moves past block `j`, and the loop tries the next gap. Falling out of the loop means no gap was large enough, so the answer is $-1$.

```c id="lc2502-core"
/* first fit: the leftmost gap of at least
   size units gets the block; returns its
   first unit, or -1 when no gap is big enough */
int alloc_get(Alloc *m, int size, int id)
{
    int j, t, end = 0;    /* end of the last block */
    for (j = 0; j <= m->nb; j++) {
        int gap = (j < m->nb ? m->b[j].start
                             : m->n) - end;
        if (gap >= size) {
            for (t = m->nb; t > j; t--)
                m->b[t] = m->b[t - 1];
            m->b[j].start = end;
            m->b[j].size = size;
            m->b[j].id = id;
            m->nb++;
            return end;
        }
        if (j < m->nb)
            end = m->b[j].start + m->b[j].size;
    }
    return -1;
}
```

In `alloc_release`, `w` is the write position. A block with the given id adds its size to `freed`, and every other block is copied to position `w`, which then advances. Afterwards `nb` becomes `w`. This is the standard way to delete several items from an array in one pass.

```c id="lc2502-core2"
/* free every block of id; returns the units */
int alloc_release(Alloc *m, int id)
{
    int j, w = 0, freed = 0;
    for (j = 0; j < m->nb; j++) {
        if (m->b[j].id == id)
            freed += m->b[j].size;
        else
            m->b[w++] = m->b[j];
    }
    m->nb = w;
    return freed;
}
```

<details><summary>Full program</summary>

```c title="block_alloc.c"
#include <stdio.h>
#include <stdlib.h>

/* Memory of n units, 0..n-1. Only the
   allocated blocks are stored, sorted by
   start; the free space is the gaps
   between them. */
typedef struct {
    int start, size, id;
} Block;

typedef struct {
    Block *b;     /* b[0..nb-1], by start */
    int nb, n;
} Alloc;

void alloc_init(Alloc *m, int n)
{
    m->b = (Block *)malloc(
        (size_t)n * sizeof(Block));
    if (m->b == NULL) exit(1);
    m->nb = 0;
    m->n = n;
}

/* first fit: the leftmost gap of at least
   size units gets the block; returns its
   first unit, or -1 when no gap is big enough */
int alloc_get(Alloc *m, int size, int id)
{
    int j, t, end = 0;    /* end of the last block */
    for (j = 0; j <= m->nb; j++) {
        int gap = (j < m->nb ? m->b[j].start
                             : m->n) - end;
        if (gap >= size) {
            for (t = m->nb; t > j; t--)
                m->b[t] = m->b[t - 1];
            m->b[j].start = end;
            m->b[j].size = size;
            m->b[j].id = id;
            m->nb++;
            return end;
        }
        if (j < m->nb)
            end = m->b[j].start + m->b[j].size;
    }
    return -1;
}

/* free every block of id; returns the units */
int alloc_release(Alloc *m, int id)
{
    int j, w = 0, freed = 0;
    for (j = 0; j < m->nb; j++) {
        if (m->b[j].id == id)
            freed += m->b[j].size;
        else
            m->b[w++] = m->b[j];
    }
    m->nb = w;
    return freed;
}

void alloc_free(Alloc *m)
{
    free(m->b);
}

int main(void)
{
    Alloc m;
    alloc_init(&m, 10);
    printf("allocate 3 for 1 -> %d\n", alloc_get(&m, 3, 1));
    printf("allocate 2 for 2 -> %d\n", alloc_get(&m, 2, 2));
    printf("allocate 1 for 3 -> %d\n", alloc_get(&m, 1, 3));
    printf("free 2 -> %d\n", alloc_release(&m, 2));
    printf("allocate 2 for 4 -> %d\n", alloc_get(&m, 2, 4));
    printf("allocate 5 for 5 -> %d\n", alloc_get(&m, 5, 5));
    printf("free 1 -> %d\n", alloc_release(&m, 1));
    printf("allocate 4 for 5 -> %d\n", alloc_get(&m, 4, 5));
    printf("allocate 3 for 4 -> %d\n", alloc_get(&m, 3, 4));
    printf("free 4 -> %d\n", alloc_release(&m, 4));
    printf("free 9 -> %d\n", alloc_release(&m, 9));
    alloc_free(&m);
    return 0;
}
```

</details>

```text id="lc2502-out" output-of="block_alloc.c"
allocate 3 for 1 -> 0
allocate 2 for 2 -> 3
allocate 1 for 3 -> 5
free 2 -> 2
allocate 2 for 4 -> 3
allocate 5 for 5 -> -1
free 1 -> 3
allocate 4 for 5 -> 6
allocate 3 for 4 -> 0
free 4 -> 5
free 9 -> 0
```

<SeeLink src="verify/see/block_alloc.c" output="lc2502-out" label="Step through this in See" />

### Trace on our example {#lc2502-trace}

The trace below shows, for every call, the gaps that `allocate` examined with their lengths, the block list, and the ten units. We follow several of the calls.

The first call finds one gap, units 0 to 9 with 10 units, and 10 is at least 3, so the block goes to position 0 and the answer is 0. The second call first sees an empty gap before the block at 0 and then the gap from unit 3 to unit 9 with 7 units, so the answer is 3. After the third call and `free(2)`, the blocks are the ones for ids 1 and 3, with a hole of two units between them. The call `allocate(2, 4)` skips the empty gap before the first block and takes the hole, giving the answer 3.

Then `allocate(5, 5)` looks at the gaps of 0, 0, 0 and 4 units. None has 5 units, so the answer is $-1$, although 4 units are free at the right end. After `free(1)`, units 0 to 2 are free as well. The call `allocate(4, 5)` finds the gap 0 to 2, which has only 3 units, and moves on to the gap from unit 6 with 4 units, so the answer is 6. The gap at 0 is skipped because it is too small, even though it is further left.

The call `allocate(3, 4)` fits the first gap exactly, with 3 units, and returns 0. Now the id 4 owns two blocks, units 0 to 2 and units 3 to 4. The call `free(4)` drops both blocks in one pass and returns $3 + 2 = 5$. The last call, `free(9)`, finds no block with that id and returns 0.

<details><summary>Trace of the run</summary>

```text id="lc2502-trace" output-of="block_alloc_trace.c"
alloc_init(10): no blocks
  blocks: (none)  units: . . . . . . . . . .
allocate 3 units for id 1: gap 0..9 (10) >= 3: fits, insert at position 0, result 0
  blocks: [0..2 id 1]  units: 1 1 1 . . . . . . .
allocate 2 units for id 2: gap 0..-1 (0) gap 3..9 (7) >= 2: fits, insert at position 1, result 3
  blocks: [0..2 id 1] [3..4 id 2]  units: 1 1 1 2 2 . . . . .
allocate 1 units for id 3: gap 0..-1 (0) gap 3..2 (0) gap 5..9 (5) >= 1: fits, insert at position 2, result 5
  blocks: [0..2 id 1] [3..4 id 2] [5..5 id 3]  units: 1 1 1 2 2 3 . . . .
free id 2: drop [3..4], result 2
  blocks: [0..2 id 1] [5..5 id 3]  units: 1 1 1 . . 3 . . . .
allocate 2 units for id 4: gap 0..-1 (0) gap 3..4 (2) >= 2: fits, insert at position 1, result 3
  blocks: [0..2 id 1] [3..4 id 4] [5..5 id 3]  units: 1 1 1 4 4 3 . . . .
allocate 5 units for id 5: gap 0..-1 (0) gap 3..2 (0) gap 5..4 (0) gap 6..9 (4), result -1
  blocks: [0..2 id 1] [3..4 id 4] [5..5 id 3]  units: 1 1 1 4 4 3 . . . .
free id 1: drop [0..2], result 3
  blocks: [3..4 id 4] [5..5 id 3]  units: . . . 4 4 3 . . . .
allocate 4 units for id 5: gap 0..2 (3) gap 5..4 (0) gap 6..9 (4) >= 4: fits, insert at position 2, result 6
  blocks: [3..4 id 4] [5..5 id 3] [6..9 id 5]  units: . . . 4 4 3 5 5 5 5
allocate 3 units for id 4: gap 0..2 (3) >= 3: fits, insert at position 0, result 0
  blocks: [0..2 id 4] [3..4 id 4] [5..5 id 3] [6..9 id 5]  units: 4 4 4 4 4 3 5 5 5 5
free id 4: drop [0..2] drop [3..4], result 5
  blocks: [5..5 id 3] [6..9 id 5]  units: . . . . . 3 5 5 5 5
free id 9: no block has it, result 0
  blocks: [5..5 id 3] [6..9 id 5]  units: . . . . . 3 5 5 5 5
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc2502-cost}

A call of `allocate` visits at most $b + 1$ gaps and, once it has found one, shifts at most $b$ blocks, so it takes $O(b)$ time. A call of `free` makes one pass over $b$ blocks, which is $O(b)$ as well. Since $b \le n$, this is never worse than the $O(n)$ of the brute force, and it is much better when only a few blocks are live. The program reserves room for $n$ blocks, so its space is proportional to $n$, but only the first $b$ entries are used. A version that grows its array as blocks are added would use space proportional to $b$ and would not depend on the memory size at all.

The edge cases to check are these.

- A request longer than the whole memory finds no gap and returns $-1$.
- On an empty memory the only gap is the whole memory, so the first request starts at 0.
- A gap of exactly the requested size is a fit: the test is `gap >= size`, and a strict comparison would reject it.
- The gap before the first block and the gap after the last block are real gaps, and the loop includes both. Forgetting the last one makes requests at the right end of memory fail.
- An id may own several blocks, and `free` must remove all of them. Stopping at the first match would return too few units.
- Freeing an unknown id changes nothing and returns 0.
- Ids must be positive in the cell version, because 0 marks a free unit there.

> [!NOTE] Interview corner
> **Say aloud.** "Memory is mostly empty space and a few blocks, so I store only the allocated blocks as start, size and id, sorted by start. The free gaps are the spaces between neighbouring blocks, plus the space before the first and after the last. To allocate, I walk the blocks once, compute each gap, and insert at the first gap that is large enough, which is first fit. To free, I make one pass that keeps the blocks with a different id. Both take time proportional to the number of live blocks, and the cost does not depend on the size of the memory."
>
> **Usual follow-ups.** What if the memory has a billion units: the block list does not care, but the array must then grow instead of being sized for $n$ blocks. What about best fit, which takes the smallest gap that is large enough: the same walk, remembering the best gap seen so far. What if blocks are freed one at a time and neighbouring gaps must merge: the gaps merge by themselves here, because a gap is only the space between two blocks. Finding the first big enough gap faster than a walk needs extra information about the gaps, which is a larger design.
>
> **Classic mistakes.** Leaving out the gap after the last block. Using `gap > size` instead of `gap >= size`. Forgetting to shift the later blocks when inserting in the middle. Stopping `free` at the first block with the id. Not updating `end` after a block that is skipped.

<Quiz id="q2" />

## Login tokens that expire {#lc1797}

Practise it on LeetCode: 1797. Design Authentication Manager.

A login server gives out tokens that live for `ttl` seconds. The call `generate(id, now)` creates a token named `id` that expires at time `now + ttl`. The call `renew(id, now)` gives an unexpired token with that id a fresh expiry of `now + ttl`, and does nothing when the id is unknown or already expired. The call `count(now)` returns how many tokens are unexpired at time `now`. A token whose expiry equals `now` is already expired. The time given with each call is larger than the time of the call before it.

Our example uses `ttl` equal to 5. The call `generate aaa` at time 1 makes a token that expires at 6, and `generate bbb` at time 2 makes one that expires at 7. The call `renew aaa` at time 3 moves the expiry of aaa to 8. Then `count` at time 6 returns 2, and `generate ccc` at time 7 makes a token that expires at 12. Token bbb expired at time 7, so `count` at time 7 still returns 2. The remaining calls, which end with a count of 0 at time 15, are in the output below.

### Brute force {#lc1797-brute}

The direct solution keeps an array of pairs of id and expiry. `generate` scans for the id and either replaces its expiry or appends a pair, `renew` scans for the id and checks that its expiry is larger than `now`, and `count` scans all pairs and counts those whose expiry is larger than `now`. Every call costs about $t$ steps, where $t$ is the number of tokens ever created, because the array never shrinks. For a few thousand calls this is fine. A server with millions of sessions would scan all of them on every `count`, and the expired ones would stay in the array forever.

<details><summary>Brute force program</summary>

```c title="tokens_brute.c"
#include <stdio.h>
#include <string.h>

#define LEN 8
#define MAXT 512

/* Brute force: an array of (id, expiry) pairs.
   Every operation scans the whole array:
   cost the number of tokens ever made. */
typedef struct {
    char id[MAXT][LEN];
    int exp[MAXT];
    int n, ttl;
} AuthB;

void authb_init(AuthB *a, int ttl)
{
    a->n = 0;
    a->ttl = ttl;
}

static int authb_find(const AuthB *a, const char *id)
{
    int i;
    for (i = 0; i < a->n; i++)
        if (strcmp(a->id[i], id) == 0)
            return i;
    return -1;
}

void authb_generate(AuthB *a, const char *id, int now)
{
    int i = authb_find(a, id);
    if (i < 0) {
        i = a->n++;
        strcpy(a->id[i], id);
    }
    a->exp[i] = now + a->ttl;
}

void authb_renew(AuthB *a, const char *id, int now)
{
    int i = authb_find(a, id);
    if (i >= 0 && a->exp[i] > now)
        a->exp[i] = now + a->ttl;
}

int authb_count(const AuthB *a, int now)
{
    int i, c = 0;
    for (i = 0; i < a->n; i++)
        c += a->exp[i] > now;
    return c;
}

int main(void)
{
    static AuthB a;
    authb_init(&a, 5);
    authb_generate(&a, "aaa", 1);
    authb_generate(&a, "bbb", 2);
    authb_renew(&a, "aaa", 3);
    printf("count at 6 -> %d\n", authb_count(&a, 6));
    authb_generate(&a, "ccc", 7);
    printf("count at 7 -> %d\n", authb_count(&a, 7));
    authb_renew(&a, "bbb", 8);
    authb_renew(&a, "ccc", 10);
    printf("count at 14 -> %d\n", authb_count(&a, 14));
    printf("count at 15 -> %d\n", authb_count(&a, 15));
    return 0;
}
```

```text output-of="tokens_brute.c"
count at 6 -> 2
count at 7 -> 2
count at 14 -> 1
count at 15 -> 0
```

</details>

### The key observation {#lc1797-idea}

The times only increase. Therefore the new expiry `now + ttl` of a generated or renewed token is larger than the expiry of every token already stored, since each of those was set at an earlier time with the same `ttl`. Keep the tokens in a doubly linked list ordered by expiry. Then a new or renewed token always goes to the back, and the tokens that have expired are always at the front. Before every operation, remove tokens from the front while the front token has expiry at most `now`. After that purge, every token in the list is unexpired, so `count` is just the size of the list.

The list alone cannot find a token by its id, and `renew` needs that. A hash map from the id to the token's node answers it, using chains as in the [chapter on hashing](/hashing#chaining). Renewing is then a lookup, an unlink, and an append at the back. This is the same arrangement as the [LRU cache](/design-problems-2#lc146), where each node sits in a list and in a hash chain at the same time.

Each token enters the list once, is moved once for each renewal, and is purged at most once. A purge step that removes a token is paid for by the `generate` that created it, so the purge work over all calls is at most the number of tokens created. Cost shared out in this way is called amortised: a single call may purge many tokens, but the average over a sequence of calls is a constant.

### The solution in C {#lc1797-code}

Each token is a node `Tok` with its id, its expiry, the list links `prev` and `next`, and the chain link `hnext`. The structure `Auth` holds the `ttl`, the live size, the array of chain heads, and two sentinel nodes, `head` and `tail`, which stand at the two ends of the list. With sentinels, unlinking a node and appending at the back never need a special case for an empty list. The function `slot_of` turns an id into a bucket number, and `find` walks that bucket's chain with `strcmp`. The helper `unlink_tok` removes a node from the list with two pointer writes, and `push_back` inserts a node just before the tail sentinel with four.

The function `purge`, shown first below, is the heart of the design. It looks at the node after the head sentinel and, while its expiry is at most `now`, it unlinks it from the list, removes it from its hash chain by walking the chain with a pointer to the link that points at the node, frees it, and decrements `size`. The loop stops at the first token that is still alive, because everything behind it expires later.

```c id="lc1797-core"
/* drop every token expired at time now:
   they are all at the front of the list */
static void purge(Auth *a, int now)
{
    Tok *x = a->head.next, **pp;
    while (x != &a->tail && x->exp <= now) {
        unlink_tok(x);
        pp = &a->bucket[slot_of(x->id)];
        while (*pp != x)
            pp = &(*pp)->hnext;
        *pp = x->hnext;
        free(x);
        a->size--;
        x = a->head.next;
    }
}
```

The function `auth_generate` purges first, and then looks for the id. If the id is in use, the token is unlinked, given the new expiry and appended again. Otherwise a new node is allocated, linked into its bucket, and appended. The function `auth_renew` purges, finds the token, and moves it to the back if it exists, and `auth_count` purges and returns `size`. Purging first in every call is what makes the expiry test exact: a token that expired at this very time is gone before the call does anything else.

```c id="lc1797-core2"
void auth_generate(Auth *a, const char *id,
                   int now)
{
    Tok *x;
    unsigned s;
    purge(a, now);
    x = find(a, id);
    if (x != NULL) {          /* id in use */
        unlink_tok(x);
        x->exp = now + a->ttl;
        push_back(a, x);
        return;
    }
    x = (Tok *)malloc(sizeof(Tok));
    if (x == NULL) exit(1);
    strcpy(x->id, id);
    x->exp = now + a->ttl;
    s = slot_of(id);
    x->hnext = a->bucket[s];
    a->bucket[s] = x;
    push_back(a, x);
    a->size++;
}
```

<details><summary>Full program</summary>

```c title="tokens.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LEN 8      /* a token id, up to 7 chars */
#define M 101      /* hash buckets */

/* A token sits in two structures: the list
   ordered by expiry time (prev, next) and a
   hash chain on its id (hnext). */
typedef struct Tok {
    char id[LEN];
    int exp;                 /* expiry time */
    struct Tok *prev, *next, *hnext;
} Tok;

typedef struct {
    int ttl, size;
    Tok *bucket[M];
    Tok head, tail;          /* sentinels */
} Auth;

void auth_init(Auth *a, int ttl)
{
    int s;
    a->ttl = ttl;
    a->size = 0;
    for (s = 0; s < M; s++)
        a->bucket[s] = NULL;
    a->head.next = &a->tail;
    a->tail.prev = &a->head;
}

static unsigned slot_of(const char *id)
{
    unsigned h = 0;
    while (*id)
        h = h * 31 + (unsigned char)*id++;
    return h % M;
}

static Tok *find(const Auth *a, const char *id)
{
    Tok *x = a->bucket[slot_of(id)];
    while (x != NULL && strcmp(x->id, id) != 0)
        x = x->hnext;
    return x;
}

static void unlink_tok(Tok *x)
{
    x->prev->next = x->next;
    x->next->prev = x->prev;
}

/* the newest expiry is the largest: append */
static void push_back(Auth *a, Tok *x)
{
    x->next = &a->tail;
    x->prev = a->tail.prev;
    a->tail.prev->next = x;
    a->tail.prev = x;
}

/* drop every token expired at time now:
   they are all at the front of the list */
static void purge(Auth *a, int now)
{
    Tok *x = a->head.next, **pp;
    while (x != &a->tail && x->exp <= now) {
        unlink_tok(x);
        pp = &a->bucket[slot_of(x->id)];
        while (*pp != x)
            pp = &(*pp)->hnext;
        *pp = x->hnext;
        free(x);
        a->size--;
        x = a->head.next;
    }
}

void auth_generate(Auth *a, const char *id,
                   int now)
{
    Tok *x;
    unsigned s;
    purge(a, now);
    x = find(a, id);
    if (x != NULL) {          /* id in use */
        unlink_tok(x);
        x->exp = now + a->ttl;
        push_back(a, x);
        return;
    }
    x = (Tok *)malloc(sizeof(Tok));
    if (x == NULL) exit(1);
    strcpy(x->id, id);
    x->exp = now + a->ttl;
    s = slot_of(id);
    x->hnext = a->bucket[s];
    a->bucket[s] = x;
    push_back(a, x);
    a->size++;
}

/* an unexpired token gets a fresh expiry */
void auth_renew(Auth *a, const char *id,
                int now)
{
    Tok *x;
    purge(a, now);
    x = find(a, id);
    if (x == NULL)
        return;
    unlink_tok(x);
    x->exp = now + a->ttl;
    push_back(a, x);
}

int auth_count(Auth *a, int now)
{
    purge(a, now);
    return a->size;
}

void auth_free(Auth *a)
{
    Tok *x = a->head.next, *nx;
    while (x != &a->tail) {
        nx = x->next;
        free(x);
        x = nx;
    }
}

int main(void)
{
    Auth a;
    auth_init(&a, 5);
    auth_generate(&a, "aaa", 1);
    auth_generate(&a, "bbb", 2);
    auth_renew(&a, "aaa", 3);
    printf("count at 6 -> %d\n", auth_count(&a, 6));
    auth_generate(&a, "ccc", 7);
    printf("count at 7 -> %d\n", auth_count(&a, 7));
    auth_renew(&a, "bbb", 8);
    auth_renew(&a, "ccc", 10);
    printf("count at 14 -> %d\n", auth_count(&a, 14));
    printf("count at 15 -> %d\n", auth_count(&a, 15));
    auth_free(&a);
    return 0;
}
```

</details>

```text id="lc1797-out" output-of="tokens.c"
count at 6 -> 2
count at 7 -> 2
count at 14 -> 1
count at 15 -> 0
```

<SeeLink src="verify/see/tokens.c" output="lc1797-out" label="Step through this in See" />

### Trace on our example {#lc1797-trace}

The trace shows the call, the purge, and the list from front to back after each call. In the list, each entry is `id:expiry`.

After `generate aaa` at time 1 and `generate bbb` at time 2, the list is aaa:6 and bbb:7. The call `renew aaa` at time 3 finds aaa with expiry 6, gives it expiry $3 + 5 = 8$, and moves it behind bbb, so the list becomes bbb:7 and aaa:8. Order by expiry has changed, and this move to the back is what keeps the list ordered. The call `count` at time 6 purges nothing, because the front token has expiry 7, which is larger than 6, and the size is 2.

At time 7, `generate ccc` first purges. The front token bbb has expiry 7, which is at most 7, so it is dropped. The next front token is aaa with expiry 8, so the purge stops. Then ccc is appended with expiry $7 + 5 = 12$, and the list is aaa:8 and ccc:12. The following `count` at time 7 purges nothing and returns 2.

At time 8, `renew bbb` purges first and drops aaa, whose expiry is 8. Then bbb is not found, because it was removed at time 7, so nothing is renewed. The list holds only ccc:12. At time 10, `renew ccc` finds the token and gives it expiry $10 + 5 = 15$. The count at time 14 is 1. At time 15 the front token has expiry 15, so it is purged, and the count is 0.

<details><summary>Trace of the run</summary>

```text id="lc1797-trace" output-of="tokens_trace.c"
auth_init(ttl 5): empty list
  list (front to back): (empty)  size=0  buckets:
generate aaa at 1: purge(1): nothing expired; new token aaa, exp = 1 + 5 = 6, append at the back
  list (front to back): aaa:6  size=1  buckets: [68]aaa
generate bbb at 2: purge(2): nothing expired; new token bbb, exp = 2 + 5 = 7, append at the back
  list (front to back): aaa:6 bbb:7  size=2  buckets: [51]bbb [68]aaa
renew aaa at 3: purge(3): nothing expired; found aaa (exp 6), exp = 3 + 5 = 8, move to the back
  list (front to back): bbb:7 aaa:8  size=2  buckets: [51]bbb [68]aaa
count at 6: purge(6): nothing expired; size = 2 -> 2
  list (front to back): bbb:7 aaa:8  size=2  buckets: [51]bbb [68]aaa
generate ccc at 7: purge(7): drop bbb (exp 7 <= 7); new token ccc, exp = 7 + 5 = 12, append at the back
  list (front to back): aaa:8 ccc:12  size=2  buckets: [34]ccc [68]aaa
count at 7: purge(7): nothing expired; size = 2 -> 2
  list (front to back): aaa:8 ccc:12  size=2  buckets: [34]ccc [68]aaa
renew bbb at 8: purge(8): drop aaa (exp 8 <= 8); bbb not found, nothing to do
  list (front to back): ccc:12  size=1  buckets: [34]ccc
renew ccc at 10: purge(10): nothing expired; found ccc (exp 12), exp = 10 + 5 = 15, move to the back
  list (front to back): ccc:15  size=1  buckets: [34]ccc
count at 14: purge(14): nothing expired; size = 1 -> 1
  list (front to back): ccc:15  size=1  buckets: [34]ccc
count at 15: purge(15): drop ccc (exp 15 <= 15); size = 0 -> 0
  list (front to back): (empty)  size=0  buckets:
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc1797-cost}

Every call costs a constant number of steps plus the purge. The lookup by id walks one chain, which holds a fraction of a node on average while the number of live tokens stays below the number of buckets, so it takes constant expected time. The list work is a few pointer writes. The purge is constant amortised, as argued above. The cost per call is therefore constant on average, against $t$ for the brute force. If the live tokens grow far beyond the number of buckets, the chains grow too, and the table would have to be enlarged by [rehashing](/hashing#rehashing). The space is one node per live token plus the bucket array.

This solution relies on chains. With open addressing, removing a token from the table would need a tombstone, as in the [chapter on open addressing](/open-addressing#deletion), and chains avoid that cost.

The edge cases to check are these.

- A token with expiry equal to `now` is expired, so the purge condition is `<=`. Using `<` would make `count` return too many.
- Renewing an expired token does nothing, because the purge removes it before the lookup.
- Renewing an unknown id does nothing and must not create a token.
- Generating an id that is still alive replaces its expiry, so the list never holds two nodes with the same id. Generating an id that has already expired creates a fresh token, because the purge removed the old one first.
- A count on an empty list returns 0.
- The ids are at most 7 characters, so each fits in an 8-byte field with its terminator. A longer id would overflow the field.
- The design depends on the times increasing. If a call could carry an earlier time than a previous call, a new expiry could be smaller than one already stored and the list would no longer be ordered.

> [!NOTE] Interview corner
> **Say aloud.** "Times only move forward, so every new or renewed expiry is the largest so far. I keep the tokens in a doubly linked list ordered by expiry, with a hash map from id to node. Generate and renew append at the back, and expired tokens are always at the front, so before each call I drop tokens from the front while their expiry is at most now. Then count is the size of the list. Each token is added once and dropped once, so the cost is constant amortised."
>
> **Usual follow-ups.** What if the time limit differs per token: then the new expiry is no longer the largest, and the list would need a sorted insert or a different structure, such as a heap that orders tokens by expiry. What if several threads call it: one lock around the pair of structures. What if memory is tight and counts are rare: purge only in `count` and check the expiry in `renew`. What about the cost of one very large purge: it is paid for by the tokens it removes.
>
> **Classic mistakes.** Treating expiry equal to `now` as alive. Purging in `count` but not before `renew` or `generate`. Removing a node from the list but leaving it in the hash chain. Appending a renewed token without unlinking it first, which leaves the list with a loop or a duplicate. Forgetting that `renew` of an expired id must be ignored.

<Quiz id="q4" />

## Choosing what to store {#summary}

Both problems became cheap after a decision about the elements. The allocator stores the allocated blocks and derives the free space from the gaps, so its cost follows the number of blocks and is independent of the memory size. The token manager keeps its tokens in expiry order, which holds automatically because time only increases, so that the expired tokens are always at one end and each is removed once. The hash map beside the list is the same helper as in the LRU cache.

A last exercise: change the token statement so that `renew` takes a new lifetime of its own for each token. Find which operation breaks the ordering of the list, and decide what structure would replace the list.

<Quiz id="q5" />
