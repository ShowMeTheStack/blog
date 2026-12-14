---
title: "Replacement Algorithms and Write Policies"
slug: "replacement-and-write-policies"
date: "2026-12-13"
updated: "2026-12-13"
description: "Which block leaves a full set, and when does a written word reach memory? This chapter works through LRU counters, FIFO, random and LFU, the cases where LRU fails, write-through and write-back, write allocation, stale data under DMA, and inclusive and exclusive cache hierarchies."
tags: [computer-architecture, cache, replacement-policy, lru, write-back, write-through, dma, cache-hierarchy]
series: "coa"
series_order: 29
teaches: [lru-with-counters, fifo-and-random, lfu, lru-pathologies, write-through, write-back-dirty-bit, write-allocate-vs-no-write-allocate, stale-data-and-dma, inclusive-vs-exclusive-hierarchies]
mentions: [optimal-replacement, mru-replacement, pseudo-lru, valid-bit, write-buffer, cache-coherence, belady-anomaly, back-invalidation, cache-flush, burst-transfer, risc-v-zicbom]
prerequisites: [cache-mapping, memory-systems-and-cache-basics, memory-and-io-around-the-processor]
merged_from: []
---

A set-associative cache leaves two decisions open that a direct-mapped cache never faces in the same way. When a set is full and a new block must come in, one of the blocks already there has to leave. When the processor writes a word, the cache must decide when that new value reaches main memory. This chapter answers both questions: first the write policies, then the replacement algorithms, then a trace that uses every rule at once, and finally what goes wrong when a device or another cache level holds a copy of the same data.

**Prerequisites:** [Cache mapping](/cache-mapping) for blocks, sets, tags and how an address picks its set; [Memory systems and the idea of a cache](/memory-systems-and-cache-basics#hits-and-misses) for hits and misses; [Memory and I/O around the processor](/memory-and-io-around-the-processor#dma) for direct memory access (DMA).

**Conventions.** In the traces, addresses are word addresses. With $W$ words per block and $S$ sets, word address $a$ lies in block $j = \lfloor a / W \rfloor$, and block $j$ goes to set $j \bmod S$. When a trace names blocks directly, it gives the block numbers $j$.

## Write hits: write-through and write-back {#write-hits}

Suppose word 60 holds 5, its block is in the cache, and the processor stores 9 into it. This is a **write hit**, and there are two standard ways to handle it.

> [!DEFINITION] Write-through and write-back
> Under **write-through**, a write hit updates the cache copy and the main-memory copy together, so memory always holds the latest value. Under **write-back** (also called copy-back), a write hit updates only the cache copy and sets a flag bit of the block, the **dirty bit** (or modified bit). Memory is updated later, when the block is evicted to make room for another block, and only if its dirty bit is 1.

![Two panels. Left, write-through: the cache holds word 60 = 9 and an arrow labelled "at once" leads to main memory, which also holds word 60 = 9; the copies agree. Right, write-back: the cache holds word 60 = 9 with D = 1, a dashed arrow labelled "on eviction" leads to main memory, which still holds word 60 = 5; the memory copy is old.](figures/write-hit.svg)

*Figure 1. One write hit under the two policies. Under write-back, memory catches up only when the dirty block leaves the cache.*

Neither policy is free of wasted traffic. Take blocks of 8 words and count the words written to memory while one block stays in the cache and then leaves.

- A counter word is updated 40 times. Write-through sends every update to memory, 40 words. Write-back keeps the updates in the cache and writes the whole block once at eviction, 8 words.
- One word is written once. Write-through sends that 1 word. Write-back knows only that the block changed, so it writes all 8 words.

In general, if a block of $B$ words receives $w \ge 1$ writes during one stay in the cache, the words written to memory are

$$
\begin{aligned}
\text{write-through} &: w,\\
\text{write-back} &: B .
\end{aligned}
$$

Write-back sends fewer words exactly when $w > B$. Even when it sends more words, write-back is the common choice for the caches closest to the processor, because it sends a whole block as one burst transfer, which memory chips handle far faster than the same number of separate word writes (see [synchronous DRAM bursts](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#sdram)), and because a block written many times costs memory nothing until it leaves.

**Problem.** Blocks hold 16 words. A loop runs 64 times; each iteration writes `c[i]` (the array `c` of 64 words starts at a block boundary) and adds 1 to a variable `count`, which sits in a block of its own. No block is evicted during the loop, and every dirty block is written back once at the end. (a) For a block that receives $w$ writes, when does write-back send fewer words? (b) Count the words each policy writes for the whole loop. (c) The compiler keeps `count` in a register and stores it once after the loop. Count again.

> [!SOLUTION] Show solution
> 1. Write-through writes $w$ words and write-back writes 16, so write-back wins when $w > 16$; at $w = 16$ they tie.
> 2. Array `c` spans $64/16 = 4$ blocks, and each of its words is written once, so each block gets exactly 16 writes. Both policies send 64 words for `c`.
> 3. The `count` block gets 64 writes. Write-through sends 64 words; write-back sends one block, 16 words. In total
>
>    $$
>    \begin{aligned}
>    \text{write-through} &= 64 + 64 = 128,\\
>    \text{write-back} &= 64 + 16 = 80 .
>    \end{aligned}
>    $$
>
> 4. With `count` in a register there is one store to it. Write-through sends $64 + 1 = 65$ words. Write-back still writes back 5 dirty blocks, $5 \times 16 = 80$ words, so now write-through sends fewer. The whole advantage of write-back in part (b) came from the one word written 64 times.

<Quiz id="q1" />

## Write misses: allocate or not {#write-misses}

A **write miss** is a store to a word whose block is not in the cache. Again there are two answers.

> [!DEFINITION] Write-allocate and no-write-allocate
> Under **write-allocate** (fetch on write), the cache first reads the block from memory, as for a read miss, and then performs the write as a hit. Under **no-write-allocate** (write-around), the word is written to main memory only, and the cache is left unchanged.

The two choices are independent of the write-hit policy, but two pairings are the usual ones, and they are the ones the classic textbook treatment assumes. **Write-back goes with write-allocate**: the block is brought in, the word is written into it, and its dirty bit becomes 1, so later writes to the same block become hits that stay in the cache. **Write-through goes with no-write-allocate**: since every write goes to memory anyway, loading the block would only help if the program later reads it. A read miss fetches its block the same way under every write policy; under write-back, if the victim is dirty, it is written back first.

Write-through has a cost the traffic count hides: if the processor waited for memory on every store, stores would run at memory speed. Real write-through caches put a small **write buffer** between the cache and memory, which holds stores while the processor continues; its sizing and its interaction with reads are studied with [cache performance](/caching-and-performance-of-cpus#read-priority).

> [!DEEPER] Going deeper
> RISC-V stores come in widths `sb`, `sh`, `sw` and `sd`, so a store usually changes only part of a block. Under write-allocate the rest of the block must come from memory before the cache can hold the block, which is why the miss reads the whole block even though the store will overwrite some of it. Some caches avoid that read when a store sequence overwrites a whole block (for example, a `memset` of a large buffer), by keeping a valid bit per word or byte; the general name is write-validate or no-fetch-on-write. A write-through cache can send a partial word to memory directly with byte enables, which is another reason it pairs well with no-write-allocate.

## Choosing a victim {#choosing-a-victim}

In a direct-mapped cache each block has one possible place, so on a miss the block in that place leaves and nothing is chosen. In an associative or set-associative cache, the new block may go to any place in its set, and when all of them are occupied the cache controller must pick a **victim**.

The goal is to keep the blocks that will be referenced soon. The future is unknown, so the controller uses locality of reference as a guide: a block referenced recently is likely to be referenced again soon. It therefore overwrites the block that has gone longest without a reference, the **least recently used** block. This is the **LRU replacement algorithm**.

A useful benchmark is the **optimal** policy (OPT, also called Belady's or MIN): evict the block whose next reference lies farthest in the future. No hardware can run it, since it needs the future, but a simulator can run it on a recorded trace, and no policy has fewer misses on that trace. The page-replacement algorithms of operating systems use the same three names, OPT, LRU and FIFO, for the same ideas applied to pages in memory frames; see [page replacement](/page-replacement).

## LRU with counters {#lru-counters}

To run LRU, the controller must track the order of references within each set. The textbook scheme gives each block of a 4-way set a 2-bit counter, with values 0 to 3. Counter 0 marks the most recently used block, and counter 3 the least recently used one.

> [!DEFINITION] The counter rules for a set of $k$ places
> 1. **Hit.** The referenced block's counter becomes 0. Counters that were smaller than its old value go up by 1; the others do not change.
> 2. **Miss, set not full.** The new block goes into an empty place with counter 0, and every other counter goes up by 1.
> 3. **Miss, set full.** The block with counter $k-1$ is removed, the new block takes its place with counter 0, and the other $k-1$ counters go up by 1.

The counters of the occupied blocks are always different, so when the set is full exactly one block has counter $k - 1$, and that block leaves. A set of $k$ places needs $\log_2 k$ bits per counter: 2 bits for 4 ways, 3 bits for 8 ways.

The rules are easiest to understand as a queue. Write the blocks in order of their counters: a block's counter is its place in a **recency queue**, with the most recent block at the front.

![Three rows of four boxes labelled with counters 0 to 3, most recent on the left and LRU on the right. Start: C, A, D, B. Hit on D: D, C, A, B, with D highlighted at the front. Miss on E: E, D, C, A, with E highlighted at the front and B leaving on the right.](figures/recency-queue.svg)

*Figure 2. Counters as places in a recency queue. A hit moves one block to the front; a miss in a full set drops the block at the back.*

At the start, C, A, D and B have counters 0, 1, 2 and 3. A hit on D moves D to the front. C and A were in front of D (their counters, 0 and 1, were smaller than D's 2), so each moves back one place and its counter rises by 1. B was behind D, so its place and its counter 3 stay the same. That is rule 1. On a miss in the full set, B at the back leaves, E enters at the front, and the three others move back one place, which is rule 3. Since the counters are just places in a queue, they are always distinct and always $0, 1, \dots, m - 1$ for a set holding $m$ blocks.

**A trace.** A 4-way set-associative cache has 8 sets. The references are to blocks 11, 27, 3, 43, 27, 11, 19, 27, 35, 11, all of which go to set $j \bmod 8 = 3$. The program below applies the three rules and prints each block with its counter after every reference.

```c id="lru-reference"
/* One reference to block b. Returns 1 on a hit; *out is the evicted block or -1. */
int reference(int b, int *out)
{
    int i, p = -1;
    *out = -1;
    for (i = 0; i < WAYS; i++)
        if (valid[i] && block[i] == b) p = i;
    if (p >= 0) {                                /* hit */
        for (i = 0; i < WAYS; i++)
            if (valid[i] && counter[i] < counter[p]) counter[i]++;
        counter[p] = 0;
        return 1;
    }
    for (i = WAYS - 1; i >= 0; i--)              /* miss: lowest empty place */
        if (!valid[i]) p = i;
    if (p < 0) {                                 /* set full: counter WAYS-1 leaves */
        for (i = 0; i < WAYS; i++)
            if (counter[i] == WAYS - 1) p = i;
        *out = block[p];
    }
    for (i = 0; i < WAYS; i++)
        if (valid[i]) counter[i]++;
    block[p] = b, counter[p] = 0, valid[p] = 1;
    return 0;
}
```

<details><summary>Full program</summary>

```c title="lru_counters.c"
#include <stdio.h>

#define WAYS 4

int block[WAYS], counter[WAYS], valid[WAYS];

/* One reference to block b. Returns 1 on a hit; *out is the evicted block or -1. */
int reference(int b, int *out)
{
    int i, p = -1;
    *out = -1;
    for (i = 0; i < WAYS; i++)
        if (valid[i] && block[i] == b) p = i;
    if (p >= 0) {                                /* hit */
        for (i = 0; i < WAYS; i++)
            if (valid[i] && counter[i] < counter[p]) counter[i]++;
        counter[p] = 0;
        return 1;
    }
    for (i = WAYS - 1; i >= 0; i--)              /* miss: lowest empty place */
        if (!valid[i]) p = i;
    if (p < 0) {                                 /* set full: counter WAYS-1 leaves */
        for (i = 0; i < WAYS; i++)
            if (counter[i] == WAYS - 1) p = i;
        *out = block[p];
    }
    for (i = 0; i < WAYS; i++)
        if (valid[i]) counter[i]++;
    block[p] = b, counter[p] = 0, valid[p] = 1;
    return 0;
}

int main(void)
{
    int trace[] = {11, 27, 3, 43, 27, 11, 19, 27, 35, 11};
    int n = sizeof trace / sizeof trace[0], hits = 0;
    for (int r = 0; r < n; r++) {
        int out, hit = reference(trace[r], &out);
        hits += hit;
        printf("%2d: block %2d %s", r + 1, trace[r], hit ? "hit " : "miss");
        for (int i = 0; i < WAYS; i++)
            if (valid[i]) printf("  %2d/%d", block[i], counter[i]);
        if (out >= 0) printf("   out %d", out);
        printf("\n");
    }
    printf("hits: %d of %d\n", hits, n);
    return 0;
}
```

</details>

Each entry is block/counter, listed by place 0 to 3:

```text output-of="lru_counters"
 1: block 11 miss  11/0
 2: block 27 miss  11/1  27/0
 3: block  3 miss  11/2  27/1   3/0
 4: block 43 miss  11/3  27/2   3/1  43/0
 5: block 27 hit   11/3  27/0   3/2  43/1
 6: block 11 hit   11/0  27/1   3/3  43/2
 7: block 19 miss  11/1  27/2  19/0  43/3   out 3
 8: block 27 hit   11/2  27/0  19/1  43/3
 9: block 35 miss  11/3  27/1  19/2  35/0   out 43
10: block 11 hit   11/0  27/2  19/3  35/1
hits: 4 of 10
```

The first four references fill the empty places. At reference 5, block 27 hits with old counter 2; blocks 3 and 43, with counters 1 and 0, move up, and block 11, with counter 3, stays. Reference 6 hits block 11, whose old counter 3 is the largest, so all three others move up and block 3 reaches 3. Block 19 then misses in the full set and replaces block 3, and block 35 later replaces block 43. Four of the ten references hit.

<ArkitekReplay input="verify/arkitek/lru-trace.json" label="Replay this LRU trace in Arkitek" />

Arkitek's cache lab uses byte addresses, so the replay enters block $j$ as byte address $16j$ in a cache with 16-byte blocks; the sets and the order of hits and evictions are the same.

**Problem.** A 4-way set-associative cache has 16 sets, and set 5 is full: block 21 has counter 2, block 37 counter 0, block 53 counter 3 and block 69 counter 1. The processor references blocks 69, 85, 21, 53, 37, 101. (a) Which references hit, and which block leaves on each miss? (b) What are the final counters?

> [!SOLUTION] Show solution
> 1. Every block number leaves remainder 5 when divided by 16, so all go to set 5.
> 2. 69 hits with old counter 1. Only block 37 (counter 0) is smaller, so it becomes 1, and 69 becomes 0. Counters: 21/2, 37/1, 53/3, 69/0.
> 3. 85 misses in the full set. Block 53 (counter 3) leaves, 85 enters with 0, the others rise: 21/3, 37/2, 69/1, 85/0.
> 4. 21 hits with old counter 3, so all three others rise: 37/3, 69/2, 85/1, 21/0.
> 5. 53 misses, block 37 (counter 3) leaves: 69/3, 85/2, 21/1, 53/0.
> 6. 37 misses, block 69 leaves: 85/3, 21/2, 53/1, 37/0.
> 7. 101 misses, block 85 leaves: 21/3, 53/2, 37/1, 101/0.
> 8. Two of six references hit (69 and 21); the victims are 53, 37, 69 and 85. Raising every counter on a hit is the common mistake: at step 2 it would push block 53 to 4, a value a 2-bit counter cannot hold.

**Problem.** A 4-way set is empty at power-on, and only blocks A, B, C and D are referenced. Which of these counter states can occur? (a) A 1, B 3, C 0, D 2. (b) A 0, B 1, C 1, D 3. (c) A 2, B 0, C 1, one place empty. (d) A 3, B 0, C 1, one place empty. For each reachable full state, give the shortest reference sequence that produces it.

> [!SOLUTION] Show solution
> 1. A set holding $m$ blocks always has the counters $0, 1, \dots, m - 1$, one each, because the counters are places in the recency queue.
> 2. (a) has four blocks with counters 0 to 3: reachable. (b) gives B and C the same counter: unreachable. (c) has three blocks with 0, 1, 2: reachable. (d) has three blocks but a counter of 3: unreachable, even though its counters are distinct.
> 3. For (a), the block with the largest counter must have been referenced longest ago. Reading the queue from the back gives the order B (3), D (2), A (1), C (0). The sequence B, D, A, C produces it, and no shorter sequence can, because loading four blocks takes four misses.

<Quiz id="q2" />

> [!DEEPER] Going deeper
> Exact LRU state grows quickly with associativity. The counter scheme stores $k \log_2 k$ bits per set: 8 bits for 4 ways, 24 for 8 ways, 64 for 16 ways. The least possible is $\lceil \log_2 k! \rceil$ bits, since a set can be in any of $k!$ orders (24 orders and 5 bits for 4 ways, 16 bits for 8 ways, 45 for 16 ways), but decoding such a compact code is slow. Most real caches therefore approximate LRU. **Tree pseudo-LRU** keeps $k - 1$ bits arranged as a binary tree over the ways (3 bits for 4 ways); each bit points toward the half that was used less recently, and a reference flips the bits on its path to point away from it. It usually agrees with LRU but not always: after references A, B, C, D, C, A in a 4-way set, LRU evicts B, while the tree evicts D, because the tree only remembers that the pair (C, D) was used before the pair (A, B) and that C was used after D. **Not recently used** (NRU) keeps one reference bit per block, set on each use and cleared periodically, and evicts a block whose bit is 0; the clock algorithm of operating systems is the same idea.

## FIFO, random and LFU {#fifo-random-lfu}

The textbook gives a second rule: when the set is full, remove the block that has been in the set longest. This is **first-in, first-out** (FIFO), also called oldest first. Its order is the order in which blocks were loaded, so a hit changes nothing, and the hardware needs only a pointer per set that steps round the ways, $\log_2 k$ bits.

On the same 10 references, the first four fill the set as before, and references 5 and 6 hit. Block 19 then misses, and FIFO removes block 11, the first block loaded, although it was used one reference earlier. Block 27 still hits at reference 8. Block 35 misses and removes 27, now the oldest. Block 11 misses at the end and removes 3. FIFO gets 3 hits against LRU's 4, because it ignores the recent references.

<ArkitekReplay input="verify/arkitek/fifo-trace.json" label="Replay the same trace with FIFO in Arkitek" />

The simplest rule is **random replacement**: choose the victim at random among the places of the set, usually with a cheap pseudo-random generator such as a linear-feedback shift register. It keeps no state about the blocks at all, and in practice it has been found to work quite well, especially at high associativity, where the difference in miss rate between LRU and random shrinks.

**Least frequently used** (LFU) counts the references to each block since it was loaded and evicts the block with the smallest count. It protects blocks that are used often, but its counts remember the distant past. In a 2-way set, consider the references A, A, A, A, A, then B, C, B, C, B, C. LRU hits on the four repeats of A, then replaces A when C arrives and hits on every later B and C, for 8 hits. LFU also hits on the four repeats of A, but A's count of 5 keeps it in the set forever, so B and C keep replacing each other: 6 misses in a row and 4 hits in all. Practical LFU variants age the counts, for example by halving all of them periodically, so that old popularity fades.

| Policy | Uses | State per $k$-way set | Hit updates state |
|---|---|---|---|
| LRU (counters) | recency | $k \log_2 k$ bits | yes |
| Tree pseudo-LRU | approximate recency | $k-1$ bits | yes |
| FIFO | load order | $\log_2 k$ bits | no |
| Random | nothing | a shared generator | no |
| LFU | reference counts | a count per block | yes |

<Quiz id="q3" />

## When LRU does badly {#lru-pathologies}

LRU assumes that the recent past predicts the near future. A loop that touches a few more blocks than a set can hold breaks that assumption completely. Take blocks 3, 11, 19, 27 and 35, all in one set of a 4-way cache, referenced in a cycle.

![A grid with one column per reference: 3, 11, 19, 27, 35, 3, 11, 19, 27, 35, every result a miss. Four rows show the contents of places 0 to 3 after each reference. A bottom row shows the evicted block from reference 5 on: 3, 11, 19, 27, 35, 3. Each evicted block equals the reference in the next column.](figures/lru-cycle.svg)

*Figure 3. Five blocks cycling through four places. LRU always evicts the block that will be needed next, so nothing ever hits.*

The first four references fill the set. Block 35 misses, and LRU removes block 3, the least recently used. The cycle starts again with block 3, which has just left, so it misses and removes 11, which is needed next, and so on. Every victim is the next block referenced, and LRU gets no hits at all. FIFO behaves the same on this cycle. The textbook warns about exactly this case: an array slightly larger than the cache, accessed sequentially and repeatedly, gives LRU poor results.

Other policies do better here. Random replacement sometimes keeps the block that is needed next, so it gets some hits. **Most recently used** (MRU) replacement, which evicts the block used last, keeps the older blocks and loses only the newest one, which on a cycle is the one needed furthest in the future. On this cycle MRU behaves exactly like OPT. The program below runs the four policies on the cycle for 10 and for 5000 references, and on one more trace used in a problem below.

<details><summary>Full program</summary>

```c title="policies.c"
#include <stdio.h>

enum { LRU, FIFO, MRU, RANDOM };
const char *name[] = {"LRU", "FIFO", "MRU", "random"};
unsigned seed = 12345;

unsigned next_random(void)                     /* xorshift: a small, repeatable generator */
{
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return seed;
}

/* Hits of one set with `ways` places on the references r[0..n-1]. */
int run(int policy, int ways, const int *r, int n)
{
    int block[16], loaded[16], used[16], full = 0, hits = 0;
    for (int t = 0; t < n; t++) {
        int p = -1;
        for (int i = 0; i < full; i++)
            if (block[i] == r[t]) p = i;
        if (p >= 0) { hits++; used[p] = t; continue; }
        if (full < ways) p = full++;           /* a free place */
        else {
            p = 0;
            for (int i = 1; i < ways; i++) {
                if (policy == LRU  && used[i]   < used[p])   p = i;
                if (policy == FIFO && loaded[i] < loaded[p]) p = i;
                if (policy == MRU  && used[i]   > used[p])   p = i;
            }
            if (policy == RANDOM) p = next_random() % ways;
        }
        block[p] = r[t], loaded[p] = t, used[p] = t;
    }
    return hits;
}

int main(void)
{
    int cycle[5000], twoway[] = {14, 30, 14, 46, 30, 14, 46, 30};
    for (int i = 0; i < 5000; i++)
        cycle[i] = 3 + 8 * (i % 5);            /* 3, 11, 19, 27, 35, 3, 11, ... */
    printf("policy  10 refs  5000 refs  2-way trace\n");
    for (int p = LRU; p <= RANDOM; p++) {
        seed = 12345;
        int a = run(p, 4, cycle, 10), b = run(p, 4, cycle, 5000);
        printf("%-6s  %7d  %9d  %11d\n", name[p], a, b, run(p, 2, twoway, 8));
    }
    return 0;
}
```

</details>

```text output-of="policies"
policy  10 refs  5000 refs  2-way trace
LRU           0          0            1
FIFO          0          0            3
MRU           4       3747            3
random        3       2978            3
```

Over 5000 references, MRU hits on about three references in four, random on about three in five, and LRU and FIFO on none. The random column depends on the generator's seed; another seed gives other counts but the same picture. No single policy is best on every trace, and MRU, so good here, is a poor general-purpose choice, since most programs do reuse what they used last.

> [!REALRUN] On a real machine
> The same pathology appears in hardware. One fast core of an Intel Core i9-13900K has a 48 KB, 12-way L1 data cache with 64-byte blocks, so it has 64 sets, and addresses 4096 bytes apart fall in the same set. A program followed a cycle of $k$ pointers, one per block, with the blocks either 64 bytes apart (different sets) or 4096 bytes apart (one set), and timed one load. Each load needs the previous one's result, so the loads cannot overlap.
>
> | $k$ | 64 B apart | 4096 B apart |
> |---|---|---|
> | 11 | 1.88 ns | 1.84 ns |
> | 12 | 1.86 ns | 1.93 ns |
> | 13 | 1.84 ns | 5.89 ns |
> | 14 | 1.86 ns | 5.75 ns |
>
> Thirteen blocks, 832 bytes of data, do not fit in a 48 KB cache when they all compete for one 12-way set, and every load misses L1 and pays the time of the next level, about three times longer. A second compiler gave the same jump at $k = 13$; one run on a slower clock gave larger times with the same jump.

<details><summary>Full program</summary>

```c title="setchase.c"
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define LOADS 50000000L

/* Average time of one load while chasing a cycle of k blocks, gap bytes apart. */
double chase(char *buf, int k, long gap)
{
    for (int i = 0; i < k; i++)                 /* block i points to block i + 1, the last to 0 */
        *(char **)(buf + i * gap) = buf + ((i + 1) % k) * gap;
    char **p = (char **)buf;
    for (long n = 0; n < LOADS / 10; n++) p = (char **)*p;    /* warm up */
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (long n = 0; n < LOADS; n++) p = (char **)*p;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    if (p == NULL) printf("unreachable\n");     /* keeps the loop */
    return ((t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec)) / LOADS;
}

int main(void)
{
    char *buf = aligned_alloc(4096, 32 * 4096);
    if (buf == NULL) return 1;
    printf(" k   gap 64 B   gap 4096 B   (ns per load)\n");
    for (int k = 8; k <= 16; k++)
        printf("%2d   %8.2f   %10.2f\n", k, chase(buf, k, 64), chase(buf, k, 4096));
    free(buf);
    return 0;
}
```

</details>

**Problem.** A 2-way set-associative cache has 8 sets and starts empty. The processor references blocks 14, 30, 14, 46, 30, 14, 46, 30. (a) Count the hits under LRU. (b) Count them under FIFO. (c) The textbook says FIFO is generally less effective than LRU. Is it wrong?

> [!SOLUTION] Show solution
> 1. All three blocks leave remainder 6 when divided by 8, so they share set 6, which has two places.
> 2. LRU: 14 and 30 miss and fill the set; 14 hits. 46 misses and removes 30, the least recently used. 30 misses and removes 14; 14 misses and removes 46; 46 misses and removes 30; 30 misses and removes 14. One hit.
> 3. FIFO: 14 and 30 miss; 14 hits. 46 misses and removes 14, the oldest. 30 hits. 14 misses and removes 30, now the oldest. 46 hits. 30 misses and removes 46. Three hits.
> 4. The textbook is speaking of typical programs. On this trace the block LRU throws out is always the next one needed. Policies should be compared on real traces, and no fixed policy wins on all of them.

**Problem.** A 2-way cache has 32 sets, and blocks 10, 42 and 74 all go to set 10. The references are 10, 42, 74, 10, 42, 74. (a) How many hits do LRU and FIFO get? (b) Under random replacement, each of the two blocks in the set is the victim with probability $1/2$. What is the probability that reference 4 hits? (c) What are the most and the fewest hits random can get, and with what probabilities?

> [!SOLUTION] Show solution
> 1. LRU and FIFO both evict, on every miss, exactly the block that is needed next, so both get 0 hits.
> 2. After references 1 and 2 the set holds 10 and 42. Reference 3 (74) misses and evicts 42 or 10 with probability $1/2$ each. Reference 4 (10) hits exactly when 42 was evicted:
>
>    $$
>    P(\text{reference 4 hits}) = \tfrac{1}{2}.
>    $$
>
> 3. Follow the branch where 42 was evicted: the set holds 10 and 74, reference 4 hits, and reference 5 (42) misses. If that miss evicts 10 (probability $1/2$), the set holds 42 and 74 and reference 6 (74) hits. So the most is 2 hits, with probability $\tfrac{1}{2} \cdot \tfrac{1}{2} = \tfrac{1}{4}$.
> 4. No hit at all requires the wrong choice at three misses in a row (references 3, 4 and 5, each with probability $1/2$), so
>
>    $$
>    P(0 \text{ hits}) = \left(\tfrac{1}{2}\right)^3 = \tfrac{1}{8}.
>    $$
>
>    The remaining probability, $5/8$, gives exactly one hit, so random gets $9/8$ hits on average where LRU gets none. On other traces random can just as well throw out a block that LRU would have kept.

**Problem.** A fully associative instruction cache holds 256 bytes in 16-byte blocks and uses LRU. RISC-V instructions are 4 bytes, so a block holds 4 instructions. A loop runs for many iterations. (a) What is the long-run instruction miss rate for a 128-byte loop? (b) For 256-byte and 512-byte loops? (c) With MRU replacement, which loop size gains? (d) Which other policies could beat LRU here?

> [!SOLUTION] Show solution
> 1. The cache has $256 / 16 = 16$ blocks. A 128-byte loop is 8 blocks; after the first iteration it is entirely in the cache, so the long-run miss rate is 0.
> 2. A 256-byte loop is exactly 16 blocks and also fits: 0. A 512-byte loop is 32 blocks cycling through 16 places, the pathology above: every block fetch misses. Each miss brings 4 instructions, and the other 3 hit, so the instruction miss rate is
>
>    $$
>    \frac{1}{4} = 25\% .
>    $$
>
>    Counted per block fetch, it is 100%.
> 3. The 128-byte and 256-byte loops already have no misses, so only the 512-byte loop can gain. Under MRU, 15 blocks stay put and the 16th place rotates; in the long run 16 of every 31 block fetches miss (16 or 17 per iteration), about 51.6%, or about 12.9% per instruction. That equals OPT on this loop.
> 4. Random replacement keeps part of a large loop. Policies that insert new blocks at the LRU end of the recency order (so a block used once leaves first) also do, but only in a cache that sees one reference per block, such as a last-level cache behind L1 or a fetch unit that reads a whole block at once. Here each block is referenced four times in a row, so its second instruction would promote it and the cache would behave like LRU. Modern last-level caches use such insertion and re-reference prediction policies, which resist scans and large loops.

**Problem.** A direct-mapped cache and a 4-way set-associative cache both hold 4 blocks of 16 bytes, so the 4-way cache is one set. Construct a trace of block references that misses more often in the 4-way LRU cache than in the direct-mapped one. Then do the same when the 4-way cache uses MRU.

> [!SOLUTION] Show solution
> 1. Use blocks 0, 1, 2, 3, 4 (byte addresses 0, 16, 32, 48, 64) in a repeating cycle.
> 2. Direct-mapped: block $j$ goes to line $j \bmod 4$. Blocks 1, 2 and 3 have lines of their own and always hit after the first pass. Blocks 0 and 4 share line 0 and evict each other, so each cycle of 5 references has 2 misses.
> 3. 4-way LRU: five blocks cycle through four places, so every reference misses, 5 misses per cycle. Higher associativity loses.
> 4. For MRU, the cycle is a poor choice (MRU does well on it). Use 0, 1, 2, 3, 4, then 3, 4, 3, 4, and so on. MRU removes 3 to load 4, then 4 to load 3, then 3 again, so every reference misses. The direct-mapped cache keeps 3 in line 3 and 4 in line 0 and misses only on the first 5 references.

<Quiz id="q4" />

> [!DEEPER] Going deeper
> LRU has a property FIFO lacks: on any trace, a set with $k + 1$ places under LRU holds every block that a set with $k$ places would hold, so adding ways never adds misses. Policies with this property are called stack algorithms. FIFO is not one, and the reference string 1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5 gives it 9 misses with 3 places but 10 with 4, which is Belady's anomaly, studied with [page replacement](/page-replacement). The associativity pathology in the last problem is a different effect. The two caches compared there spread blocks over sets in different ways, so the stack property, which compares sets of different sizes fed the same references, does not apply.

> [!ARKITEK] Practice in Arkitek
> - [Replacement: LRU, pseudo-LRU, FIFO, random](arkitek:topic/cache-replace) steps one set through a string of blocks under the policy you pick, then totals the misses of all four; type your own string.
> - [Which block leaves?](arkitek:lesson/m17-replace) predicts the victim in a full set and compares tree pseudo-LRU with true LRU, FIFO and random.
> - [Bits of a pseudo-LRU tree](arkitek:exercise/m17-x-plru-bits) asks how many bits of state a tree keeps for a set of sixteen ways and checks the answer.

## The bits beside each block {#block-bits}

Each block in the cache carries its **tag** and its data, and next to them a few control bits.

- The **valid bit** says that the place holds a real copy of a memory block. At power-on every valid bit is 0, and the processor uses a block only if its valid bit is 1.
- The **dirty bit** says that the block was written in the cache and the memory copy is out of date. Only write-back caches need it. The two must not be confused: a valid block can be clean or dirty, and an invalid place has no meaningful dirty bit.
- The **replacement state**, here the LRU counter: 2 bits per block for 4 ways, 1 bit for 2 ways.

For the trace in the next section, addresses are 8 bits wide and blocks hold 4 words, so the word field has 2 bits; the cache has 4 sets of 2 blocks, so the set field has 2 bits, and the remaining 4 bits are the tag. Each of the 8 blocks carries a 4-bit tag, a valid bit, a dirty bit and a 1-bit counter, 7 bits in all, so the cache stores $8 \times 7 = 56$ bits beside its data.

**Problem.** An 8 KB data cache is 4-way set-associative with 32-byte blocks and 32-bit byte addresses. It is write-back and uses LRU counters. (a) How many bits does each block carry beside its data, and how many does the whole cache carry? (b) What changes if the cache is write-through? (c) What if the 8 KB write-back cache is 8-way?

> [!SOLUTION] Show solution
> 1. Blocks and sets:
>
>    $$
>    \begin{aligned}
>    \text{blocks} &= 8192 / 32 = 256,\\
>    \text{sets} &= 256 / 4 = 64 .
>    \end{aligned}
>    $$
>
> 2. The byte field has 5 bits ($2^5 = 32$), the set field 6 bits, and the tag $32 - 6 - 5 = 21$ bits. Each block carries the tag, V, D and a 2-bit counter: $21 + 1 + 1 + 2 = 25$ bits.
> 3. The whole cache carries $256 \times 25 = 6400$ bits, or 800 bytes, about 9.8% of the 65,536 data bits.
> 4. Write-through needs no dirty bit: 24 bits per block, 6144 bits, 768 bytes. The valid bit stays; every cache needs it.
> 5. 8-way: 32 sets, so the set field has 5 bits and the tag grows to 22 bits. The counter needs values 0 to 7, 3 bits. Each block carries $22 + 1 + 1 + 3 = 27$ bits, and the cache $256 \times 27 = 6912$ bits, 864 bytes.

<Quiz id="q5" />

## One trace with every rule {#full-trace}

A 2-way set-associative cache has 4 sets and 4-word blocks. It is write-back with write-allocate and LRU, and all valid bits start at 0. Ten accesses follow (R is a read, W a write); block $j = \lfloor a/4 \rfloor$ and set $j \bmod 4$.

| # | Access | Block | Set | Result | What happens |
|---|---|---|---|---|---|
| 1 | R 21 | 5 | 1 | miss | block 5 read into way 0 |
| 2 | W 22 | 5 | 1 | hit | written in the cache only; D of block 5 = 1 |
| 3 | R 37 | 9 | 1 | miss | block 9 read into way 1; block 5 is now LRU |
| 4 | W 10 | 2 | 2 | miss | block 2 read, then written; D = 1 |
| 5 | R 52 | 13 | 1 | miss | LRU block 5 is dirty: written back, then block 13 read |
| 6 | W 38 | 9 | 1 | hit | D of block 9 = 1; block 13 is now LRU |
| 7 | R 23 | 5 | 1 | miss | LRU block 13 is clean: overwritten, block 5 read |
| 8 | R 9 | 2 | 2 | hit | |
| 9 | W 54 | 13 | 1 | miss | LRU block 9 is dirty: written back; block 13 read, written, D = 1 |
| 10 | R 39 | 9 | 1 | miss | clean block 5 is replaced by block 9 |

Three accesses hit. Memory supplied 7 blocks, 28 words, and received 2 written-back blocks, 8 words. Blocks 2 and 13 are still dirty at the end and will be written back when they leave.

<ArkitekReplay input="verify/arkitek/wb-trace.json" label="Replay the write-back trace in Arkitek" />

Now run the same accesses through a write-through cache with no-write-allocate. The program below simulates both policies.

<details><summary>Full program</summary>

```c title="writetrace.c"
#include <stdio.h>

#define SETS 4
#define WAYS 2
#define WORDS 4                                 /* words per block */

struct line { int valid, dirty, block, used; } cache[SETS][WAYS];

/* Runs the trace; back = 1: write-back + write-allocate, 0: write-through + no-write-allocate. */
void run(int back, const char *op, const int *addr, int n)
{
    int reads = 0, backs = 0, words_written = 0;
    for (int s = 0; s < SETS; s++)
        for (int w = 0; w < WAYS; w++) cache[s][w].valid = 0;
    printf("%s:", back ? "write-back   " : "write-through");
    for (int t = 0; t < n; t++) {
        int j = addr[t] / WORDS, s = j % SETS, w = -1, write = op[t] == 'W';
        struct line *set = cache[s];
        for (int i = 0; i < WAYS; i++)
            if (set[i].valid && set[i].block == j) w = i;
        printf(" %c", w >= 0 ? 'H' : 'M');
        if (w < 0 && write && !back) {          /* no-write-allocate: word to memory only */
            words_written++;
            continue;
        }
        if (w < 0) {                            /* allocate: empty way or LRU way */
            w = !set[0].valid ? 0 : !set[1].valid ? 1 : set[0].used < set[1].used ? 0 : 1;
            if (set[w].valid && set[w].dirty) { backs++; words_written += WORDS; }
            set[w] = (struct line){1, 0, j, t};
            reads++;
        }
        set[w].used = t;
        if (write && back) set[w].dirty = 1;
        if (write && !back) words_written++;
    }
    printf("\n  blocks read %d (%d words), blocks written back %d, words written %d\n",
           reads, reads * WORDS, backs, words_written);
}

int main(void)
{
    const char op[] = "RWRWRWRRWR";
    int addr[] = {21, 22, 37, 10, 52, 38, 23, 9, 54, 39};
    run(1, op, addr, 10);
    run(0, op, addr, 10);
    return 0;
}
```

</details>

```text output-of="writetrace"
write-back   : M H M M M H M H M M
  blocks read 7 (28 words), blocks written back 2, words written 8
write-through: M H M M M H M M M H
  blocks read 5 (20 words), blocks written back 0, words written 4
```

Both get 3 hits, but on different accesses. Under write-through the write misses at accesses 4 and 9 send one word to memory and do not load blocks 2 and 13. So block 2 is absent at access 8, which misses, while block 9 survives in set 1 and access 10 hits. Write-through read 5 blocks, 20 words, and wrote 4 single words. In this trace the writes are few and fall in different blocks, so write-through sent less data; with the counter that is written 40 times, write-back sends far less.

<ArkitekReplay input="verify/arkitek/wt-trace.json" label="Replay the write-through version in Arkitek" />

**Problem.** A direct-mapped write-back cache with write-allocate has 4 block positions of 8 words; all valid bits start at 0, block $j = \lfloor a/8 \rfloor$ and position $j \bmod 4$. The trace is R 5, W 3, R 40, W 70, R 44, W 98, R 18, W 41, R 7, R 75. (a) Which accesses hit, and what does memory do on each miss? (b) Count the blocks read, the blocks written back and the total words moved. (c) Repeat for write-through with no-write-allocate.

> [!SOLUTION] Show solution
> 1. Blocks and positions: R 5 is block 0 (position 0); W 3 block 0; R 40 block 5 (position 1); W 70 block 8 (position 0); R 44 block 5; W 98 block 12 (position 0); R 18 block 2 (position 2); W 41 block 5; R 7 block 0; R 75 block 9 (position 1).
> 2. Write-back: 1 miss, read block 0. 2 hit, D = 1. 3 miss, read block 5. 4 is a write miss on position 0, where block 0 is dirty: write block 0 back, read block 8, write the word, D = 1. 5 hit. 6 misses: write back dirty block 8, read block 12, D = 1. 7 miss into the empty position 2. 8 hit, block 5 becomes dirty. 9 is a read miss, but position 0 holds dirty block 12, so it is written back before block 0 is read. 10 misses: write back dirty block 5, read block 9.
> 3. Hits: accesses 2, 5 and 8. Traffic:
>
>    $$
>    \begin{aligned}
>    \text{read} &= 7 \times 8 = 56 \text{ words},\\
>    \text{written} &= 4 \times 8 = 32 \text{ words},\\
>    \text{total} &= 88 \text{ words}.
>    \end{aligned}
>    $$
>
> 4. Write-through: the write misses 4 and 6 send one word each and leave block 0 in position 0. So access 9 (block 0) now hits, giving 4 hits (2, 5, 8, 9). Access 10 replaces clean block 5 with no write-back. Memory supplies 4 blocks, 32 words, and receives 4 single words, 36 words in all against 88.
> 5. The usual mistakes are sending only the word on write miss 4 under write-back, forgetting the write-backs on read misses 9 and 10, and copying the hit column from the write-back answer: the write policy changes what the cache holds.

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [Writes: through, back, allocate or not](arkitek:topic/cache-writes) runs four write-hit and write-miss combinations on the same stores and counts what each sends to memory.
> - [Writes and the write buffer](arkitek:lesson/m16-writes) predicts which policy sends the fewest bytes to memory, then shows a write buffer filling and making stores wait.
> - [No-write-allocate](arkitek:exercise/m16-x-hits-writes) gives a short trace for a small write-through cache without write allocation, and you mark each access hit or miss.

## Stale data, DMA and flushing {#stale-data}

The cache is not the only part of the system that reads and writes memory. With [direct memory access](/memory-and-io-around-the-processor#dma), a device controller moves blocks between a device and main memory without the processor, and such transfers normally bypass the cache. Two copies of the same block can then disagree, in either direction.

![Two panels. Input, disk to memory: an arrow labelled DMA goes from the disk to memory, which holds new data for block 9, while the cache still holds old block 9; fix: clear block 9's valid bit so the next read misses and gets new data. Output, memory to disk, with a write-back cache: the cache holds new block 13 with D = 1, memory holds old block 13, and an arrow labelled DMA goes from memory to the disk; fix: flush dirty blocks before the transfer starts.](figures/dma-stale.svg)

*Figure 4. DMA bypasses the cache, so either copy of a block can be the old one.*

**Input.** After the trace above, the cache holds block 9 with its valid bit 1. A disk transfer now writes new data into block 9 of memory. The cache copy is stale, and a read of word 37 would return old data. The fix is to clear the valid bit of any cached block that the DMA transfer overwrites. Since the processor uses only blocks whose valid bit is 1, the next read of word 37 misses and fetches the new block. Under write-back the invalidation must also cover a dirty copy, and must come before the transfer, or that copy could later be written back over the new data. Invalidation is needed under write-through as well: memory is up to date, but the cache is not.

**Output.** At access 9 of the trace, word 54 was written into block 13 in the cache only, so block 13 is dirty and memory's copy is stale. If the operating system now started a DMA transfer of block 13 to the disk, the disk would receive old data. The textbook remedy is to **flush** the cache before the transfer: the operating system tells the cache to write back every dirty block. Disk transfers are infrequent, so the flushes cost little. A write-through cache never needs this step, since memory is never behind.

Keeping the processor's copy and the DMA controller's copy identical is a case of the **cache coherence problem**. It returns in a larger form when several processors each have a cache; see [thread-level parallelism and cache coherence](/thread-level-parallelism-a-focus-on-cache-coherence#coherence-problem).

**Problem.** A write-back cache has 16-word blocks. It holds block 40 (dirty), blocks 41 and 63 (clean) and block 77 (dirty). Three steps follow: the operating system sends memory blocks 40 to 43 to the disk by DMA; a DMA transfer then brings new data from the disk into memory blocks 76 to 79; finally the processor reads a word of block 77. (a) What must happen before step 1, and how many words go to memory? (b) What changes in the cache at step 2? (c) What does step 3 read? (d) Which of these actions would a write-through cache still need?

> [!SOLUTION] Show solution
> 1. Block 40 is dirty, so memory's copy is stale and step 1 would send old data. Before it, the operating system flushes the cache; following the textbook, every dirty block is written back, blocks 40 and 77, so $2 \times 16 = 32$ words go to memory and both dirty bits become 0.
> 2. Step 2 writes blocks 76 to 79 in memory, bypassing the cache, so the cached copy of block 77 is now stale and its valid bit is cleared. Blocks 76, 78 and 79 are not cached, so nothing else changes.
> 3. Block 77's valid bit is 0, so the read misses and the new block 77 comes from memory with valid bit 1. The processor sees the new data.
> 4. Write-through needs no flush, since memory is never behind, but it still needs step 2's invalidation: input DMA makes the cache copy stale under every write policy. A finer flush that writes back only the blocks being sent, here block 40 alone, would move 16 words instead of 32.

<Quiz id="q7" />

> [!DEEPER] Going deeper
> Processors handle this in two ways today. Many systems make DMA **coherent in hardware**: the cache controller watches DMA traffic, supplies dirty data to device reads and invalidates its copies on device writes, so software does nothing; desktop and server x86 machines work this way. Elsewhere, especially in embedded systems, software must do what the textbook describes, block by block, with cache-maintenance instructions. RISC-V provides them in the Zicbom extension: `cbo.clean` writes a dirty block back and keeps it, `cbo.inval` invalidates it, and `cbo.flush` does both. MIPS32 has one `CACHE` instruction whose operation field selects similar actions, ARM has `DC CVAC` (clean), `DC IVAC` (invalidate) and `DC CIVAC` (both), and x86 has `CLWB` and `CLFLUSH`. A driver cleans a buffer before an output transfer. For an input transfer it invalidates (or cleans) the buffer before the device starts writing, so no dirty block can later be written back over the new data, and invalidates it again before reading the data, since the processor may have fetched blocks of it in the meantime.

## Inclusive and exclusive hierarchies {#inclusion}

Modern processors have two or three cache levels, so the same block may sit in L1, L2 and L3 at once. An **inclusion policy** decides whether it may.

> [!DEFINITION] Inclusive, exclusive and non-inclusive
> In an **inclusive** hierarchy, every block in L1 is also in L2 (and every block in L2 is also in L3). In an **exclusive** hierarchy, a block is in at most one level at a time. A **non-inclusive** (NINE) hierarchy enforces neither rule: a block brought into L1 is usually also placed in L2, but L2 may evict it without touching L1.

![Two columns, each with boxes L1, L2 and L3. Inclusive: X is in L1, L2 and L3, the victim V is in L2 and L3; X is copied into L1 and dirty V is written to L2. Exclusive: X is in L1 only and V in L2 only, L3 holds neither; X moves up from L2 and V moves down to L2.](figures/inclusion.svg)

*Figure 5. An L1 miss on block X that hits in L2, where L1 must evict block V.*

**On an L1 miss under inclusion,** the block is found in L2 (or L3, or memory) and copied into every level that lacks it. L1's victim is already in L2, so if it is clean it is simply dropped, and if it is dirty its data is written into L2's copy, which becomes dirty. When L2 evicts a block, inclusion forces L1 to give up its copy too, a **back-invalidation**; if the L1 copy is dirty its data goes down first. Back-invalidation can remove a block that L1 is using heavily, because L2 sees only L1's misses and may consider that block cold.

**On an L1 miss under exclusion,** a block found in L2 moves to L1 and leaves L2. L1's victim, clean or dirty, moves down into L2, because no other level holds a copy; L2 in turn pushes its own victim into L3. Clean and dirty differ only at the last level: a clean block leaving L3 is dropped, and a dirty one is written to memory. A block that comes from memory goes straight to L1.

The trade-off is capacity against simplicity. Take L1 = 16 KB, L2 = 256 KB and L3 = 4 MB, with 64-byte blocks. An exclusive hierarchy stores $16 + 256 + 4096 = 4368$ KB of distinct data. An inclusive one stores only 4096 KB of distinct data, since the 272 KB of L1 and L2 are duplicated in L3, about 6.6% of it. In return, inclusion makes the last level a complete directory of everything cached above it: to learn whether any core's private caches might hold a block, another core or a device needs to check only the L3 tags.

> [!DEEPER] Going deeper
> Real designs mix the three. Intel's client processors long used an inclusive L3, and later server parts switched to a non-inclusive L3 with a separate [snoop filter](/thread-level-parallelism-a-focus-on-cache-coherence#snoop-limits) to track the private caches. AMD's Zen cores use an L3 that is filled mainly by blocks evicted from L2, a victim cache close to exclusive. An inclusive L2 must also be able to hold everything in L1, so in practice it is much larger, and when its blocks are larger than L1's (say 128 bytes against 64), one L2 eviction must back-invalidate every L1 block inside it, here two.

**Problem.** A three-level write-back hierarchy has L1 16 KB, L2 256 KB and L3 4 MB, with 64-byte blocks. Describe what happens on an L1 miss (a) in an inclusive hierarchy and (b) in an exclusive one, (c) when the L1 victim is clean and when it is dirty.

> [!SOLUTION] Show solution
> 1. Inclusive: look in L2, then L3, then memory. The block is copied into L1 and into every level that missed (L2 and L3 also take a copy if it came from memory), so each of those levels may evict a block. An eviction from L3 back-invalidates the block in L2 and L1, and an eviction from L2 back-invalidates it in L1.
> 2. Exclusive: if L2 hits, the block moves from L2 to L1; if L3 hits, it moves from L3 to L1; if both miss, it comes from memory straight into L1. The L1 victim always moves down into L2, and an L2 victim moves down into L3.
> 3. Clean victim, inclusive: dropped, since L2 holds a copy. Dirty victim, inclusive: its data is written into L2's copy. Under back-invalidation, a dirty L1 copy must be written down before it is removed.
> 4. Clean or dirty victim, exclusive: moved to L2 either way, since it is the only copy in the caches. Only at L3 does the state matter: a clean block leaving L3 is dropped and a dirty one is written to memory.

<Quiz id="q8" />

> [!ARKITEK] Practice in Arkitek
> - [Cache lab](arkitek:lab/cache) lets you choose one to three cache levels, switch inclusion on or off and run a trace through them.
> - [The dirty bit](arkitek:exercise/m16-x-dirty) asks what a dirty bit means in a write-back cache, the flag a flush looks for.

The next chapter, [cache performance](/caching-and-performance-of-cpus), puts numbers on these choices: miss rates, miss penalties, the write buffer and the average memory access time of a multilevel hierarchy.
