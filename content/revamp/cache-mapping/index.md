---
title: "Cache Mapping: Direct, Associative and Set-Associative"
slug: "cache-mapping"
date: "2026-12-13"
updated: "2026-12-13"
description: "Where a memory block may sit in a cache, and how the hardware finds it again. The chapter splits addresses into tag, index and offset, traces hits and misses through direct-mapped, fully associative and set-associative caches, prices the extra ways, and measures the sets of a real L1 cache."
tags: ["computer-architecture", "cache", "cache-mapping", "direct-mapped", "set-associative", "fully-associative", "memory-hierarchy"]
series: "coa"
series_order: 28
teaches: ["direct-mapping", "conflict-between-arrays", "associative-mapping", "set-associative-mapping", "tag-index-offset-calculation", "address-trace-simulation", "associativity-cost", "real-l1-cache-sets"]
mentions: ["cache-hit-miss", "spatial-locality", "temporal-locality", "byte-addressability", "binary-and-hex", "lru-with-counters", "three-cs-miss-model", "write-back-dirty-bit", "why-virtual-memory", "tlb", "virtually-indexed-physically-tagged"]
prerequisites: ["memory-systems-and-cache-basics", "numbers-in-a-computer", "demystifying-instruction-set-architecture"]
merged_from: []
---

A cache holds a few hundred blocks, and main memory holds millions. When the processor asks for a word, the cache has to answer two questions very quickly: which of its positions could hold the block containing that word, and is the block there now? The rule that answers the first question is the **mapping function**. It decides how fast the cache can be, how much hardware it needs, and how often two blocks that are both in use push each other out.

This chapter covers the three mapping functions, direct, associative and set-associative, by working through addresses bit by bit, tracing hits and misses, and measuring a real processor.

**Prerequisites:** blocks, hits and misses from [Memory Systems and the Idea of a Cache](/memory-systems-and-cache-basics#hits-and-misses), binary and hex from [Numbers in a Computer](/numbers-in-a-computer), and byte addressing from [the instruction set architecture](/demystifying-instruction-set-architecture#bytes-and-words).

## Where can a block go? {#placement}

On a miss, the cache copies a whole **block** (also called a **line**) of contiguous words from memory. Memory is viewed as blocks numbered 0, 1, 2, and so on, and the cache as a small number of positions, each holding one block.

The running example is the textbook cache from [the previous chapter](/memory-systems-and-cache-basics#mapping-question): 128 positions of 16 words each, 2048 words in all. Memory uses 16-bit addresses, so it has $2^{16} = 65536$ words, or $65536 / 16 = 4096$ blocks. Here consecutive addresses name consecutive **words**; byte addresses come later in the chapter.

Now 4096 blocks compete for 128 positions. When block $j$ is loaded, where may it go, and how is it found again later? There are three answers:

- **Direct mapping:** each block has exactly one allowed position.
- **Associative mapping:** a block may go in any position.
- **Set-associative mapping:** the positions are grouped into sets, and a block may go in any position of one particular set.

## Direct mapping {#direct-mapping}

Direct mapping is the simplest rule. Memory block $j$ may go only into cache position

$$
j \bmod 128,
$$

the remainder when $j$ is divided by 128. Blocks 0, 128 and 256 all have remainder 0, so all of them go to position 0. Blocks 1, 129 and 257 go to position 1, and blocks 127, 255 and 4095 to position 127.

Since $4096 / 128 = 32$ memory blocks share each position, the cache stores a **tag** next to each block saying which of the 32 is there now. The tag is the quotient $\lfloor j / 128 \rfloor$, so $j = 128 \times \text{tag} + \text{position}$.

The rule has a weakness. If a program's instructions start in block 1 and, after a branch, continue in block 129, both blocks need position 1. Each fetch from one throws out the other, even though the other 127 positions may be empty. The book calls this **contention** for a cache position. Direct mapping resolves it in the simplest possible way: the new block overwrites the old one.

![Left, a column of cache positions 0, 1, dots and 127, each with a small tag box. Right, a column of memory blocks 0, 1, dots, 127, 128, 129, dots, 255, 256, dots, 4095. Blue arrows join blocks 0, 128 and 256 to position 0; orange arrows join blocks 1 and 129 to position 1; grey arrows join blocks 127, 255 and 4095 to position 127. Below, a bar splits the 16-bit word address into a 5-bit tag, a 7-bit block field and a 4-bit word field, with the caption: block j goes to position j mod 128.](figures/direct-mapping.svg)

*Figure 1. Direct mapping in the book's cache. Many memory blocks share each position; the tag tells them apart.*

### The address fields {#direct-fields}

The hardware computes $j \bmod 128$ without any division, because every size is a power of two. It cuts the 16-bit address into three fields:

- **Word**, the low 4 bits, since $2^4 = 16$ words per block. It selects the word inside the block.
- **Block**, the next 7 bits, since $2^7 = 128$ positions. These bits are exactly $j \bmod 128$.
- **Tag**, the remaining $16 - 7 - 4 = 5$ bits. They are $\lfloor j/128 \rfloor$, and $2^5 = 32$ matches the 32 blocks per position.

Dropping the low 4 bits of an address divides it by 16 and gives the block number $j$; the low 7 bits of $j$ are its remainder modulo 128 and the upper 5 bits its quotient, so the hardware needs no divider.

**The lookup.** The block field selects one position, say position $k$. The tag stored there is compared with the tag field of the address by a single **comparator**, a circuit that outputs 1 when two bit patterns are equal. If they match, the access is a **hit** and the word field picks one of the 16 words. If they differ, it is a **miss**: the block is read from memory into position $k$, and the address's tag becomes the new stored tag. Each position also has a [valid bit](/memory-systems-and-cache-basics#hits-and-misses), cleared at power-on, so that an empty position never matches by accident.

**Problem.** The processor reads the word at address 7A3C (hex) in the book's cache. Which position is checked, with which tag, and which word is chosen?

> [!SOLUTION] Show solution
>
> 1. Write the address in binary, one hex digit per 4 bits: 7 is 0111, A is 1010, 3 is 0011 and C is 1100.
> 2. Cut the 16 bits into 5, 7 and 4 bits from the left:
>
>    $$
>    \underbrace{01111}_{\text{tag}}\;
>    \underbrace{0100011}_{\text{block}}\;
>    \underbrace{1100}_{\text{word}}
>    $$
>
> 3. The tag is 15, the block field is $32 + 2 + 1 = 35$, and the word is 12.
> 4. Check with arithmetic. The block number is 7A3C / 16 = 7A3 (hex) = 1955, and
>
>    $$
>    \begin{aligned}
>    1955 &= 15 \times 128 + 35,
>    \end{aligned}
>    $$
>
>    so the position is 35 and the tag is 15.
> 5. Position 35 is checked. If it is valid with tag 15, word 12 of that block goes to the processor; otherwise block 1955 is loaded into position 35 with tag 15.

The word at 1234 (hex) has block field 35 too, with tag 2. The two words can never be in the cache at the same time.

<Quiz id="q1" />

### The address split for any cache {#address-split}

Real machines are **byte-addressed**: RISC-V, MIPS, ARM and x86 all give every byte its own address. The low field then selects a byte inside the block and is usually called the **offset**; the middle field is the **index**. For a cache with blocks of $B$ bytes and $S$ positions (later, sets), on an $n$-bit address:

$$
\begin{aligned}
\text{offset} &= \log_2 B,\\
\text{index} &= \log_2 S,\\
\text{tag} &= n - \text{index} - \text{offset}.
\end{aligned}
$$

Take a 32 KB direct-mapped cache with 64-byte blocks and 32-bit addresses. The offset is 6 bits, since $2^6 = 64$. There are $32768 / 64 = 512$ positions, so the index is 9 bits, and the tag is $32 - 9 - 6 = 17$ bits. That means $2^{17} = 131072$ memory blocks compete for each position. The tags also cost memory: $512 \times 17 = 8704$ bits, or 1088 bytes, on top of the 32 KB of data.

Figure 2 splits two addresses. Address 0x402F64 has tag 128 (0x80), index 189 (0xBD) and offset 36 (0x24): the byte is number 36, counting from 0, of the block at position 189. Address 0x40AF64 is exactly 0x8000 = 32768 bytes higher. Adding the cache size changes only bit 15, the lowest tag bit, so the second address has the same index 189 with tag 129, and the two blocks can never be cached together.

![Two rows of 32 bits under their hex digits. The first row is 0x402F64: the left 17 bits are shaded as the tag with value 128, the next 9 bits as the index with value 189, and the last 6 bits as the offset with value 36. The second row is 0x40AF64, which differs only in bit 15, highlighted; its tag is 129 and its index and offset are again 189 and 36.](figures/address-split.svg)

*Figure 2. The address split of a 32 KB direct-mapped cache with 64-byte blocks. Two addresses 32 KB apart differ only in the tag.*

A useful shortcut: when the block size is a power of 16, the offset is whole hex digits. With 16-byte blocks, dropping the last hex digit of an address gives the block number. The last hex digit is the byte within the block, so it never decides the position.

<Quiz id="q2" />

### A trace through a small cache {#direct-trace}

A trace shows contention as it happens. The cache has 8 blocks of 4 words, starts empty, and uses 8-bit word addresses, so the word field is 2 bits, the block field 3 bits and the tag 3 bits. For each address, the block number is $j = \lfloor a/4 \rfloor$, the position is $j \bmod 8$ and the tag is $\lfloor j/8 \rfloor$.

| # | Address | Block $j$ | Position | Tag | Result | Position then holds |
|--:|--:|--:|--:|--:|:--|:--|
| 1 | 12 | 3 | 3 | 0 | miss | block 3 |
| 2 | 13 | 3 | 3 | 0 | hit | block 3 |
| 3 | 40 | 10 | 2 | 1 | miss | block 10 |
| 4 | 14 | 3 | 3 | 0 | hit | block 3 |
| 5 | 108 | 27 | 3 | 3 | miss, evicts 3 | block 27 |
| 6 | 42 | 10 | 2 | 1 | hit | block 10 |
| 7 | 12 | 3 | 3 | 0 | miss, evicts 27 | block 3 |
| 8 | 109 | 27 | 3 | 3 | miss, evicts 3 | block 27 |
| 9 | 0 | 0 | 0 | 0 | miss | block 0 |
| 10 | 41 | 10 | 2 | 1 | hit | block 10 |
| 11 | 2 | 0 | 0 | 0 | hit | block 0 |
| 12 | 15 | 3 | 3 | 0 | miss, evicts 27 | block 3 |

Access 2 hits because address 13 lies in the block that access 1 just brought in; that is spatial locality paying off. The 12 reads give 5 hits and 7 misses, a hit rate of $5/12 \approx 41.7\%$.

Four of the misses, for blocks 3, 10, 27 and 0, happen on a block's first use; every cache has those. The other three, accesses 7, 8 and 12, happen only because blocks 3 and 27 both map to position 3 ($3 \bmod 8 = 27 \bmod 8 = 3$) and keep evicting each other. Positions 1 and 4 to 7 are never used. If blocks 3 and 27 could sit in two different positions, those three accesses would hit, giving 8 hits out of 12. The [three-Cs model](/caching-and-performance-of-cpus#three-cs) later names these two kinds compulsory and conflict misses.

### Two arrays that collide {#arrays-conflict}

The same effect hits real programs. Consider the loop `sum += A[i] + B[i]` for $i$ from 0 to 1023, over two arrays of 1024 four-byte ints, on the 32 KB direct-mapped cache with 64-byte blocks, starting empty. Array A starts at 0x10000 and array B at 0x18000.

Each array is $1024 \times 4 = 4096$ bytes, or 64 blocks of 16 ints. A[0] at 0x10000 has index 0 and tag 2; B[0] at 0x18000 has index 0 and tag 3, because the two arrays are 0x8000 bytes apart, exactly the cache size. So A[$i$] and B[$i$] always land in the same position:

1. A[0] misses and brings A[0..15] into position 0.
2. B[0] misses, needs position 0, and evicts A's block.
3. A[1] misses because its block was just evicted, and it evicts B's block.

Every one of the 2048 reads misses, and the hit rate is 0%. Only 64 of the 512 positions are ever used.

<ArkitekReplay input="verify/arkitek/arrays-conflict.json" label="Replay the first 64 iterations in Arkitek" />

Now move B to 0x19000, 4 KB (64 blocks) further. B's blocks then have indexes 64 to 127 while A keeps 0 to 63, so nothing collides. Each 16-int block misses once and hits 15 times: 128 misses and 1920 hits, a hit rate of $15/16 = 93.75\%$. The code is unchanged; one array's address moved the hit rate from 0% to 93.75%. Arrays whose distance is a multiple of the cache size are a classic trap, and padding one of them by a block or more is a classic fix. Associativity, the subject of the next sections, is the hardware fix.

Direct mapping is easy to build, needs one comparator, and has a trivial replacement rule, since the block already in the position is the one that leaves. Its weakness is the lack of choice.

<Quiz id="q3" />

> [!ARKITEK] Practice in Arkitek
> - [The direct-mapped cache](arkitek:topic/cache-direct) steps a trace of reads through a small cache, showing for each read its line, its tag and whether it hits.
> - [The address split for any cache](arkitek:topic/cache-addrsplit) splits an address of your choice for a cache size and block size of your choice (leave the placement at direct mapped for now).
> - [What is left?](arkitek:exercise/m16-x-contents-dm) asks which tag each line of a small direct-mapped cache holds after six reads.

## Associative mapping {#associative-mapping}

The opposite extreme lets any memory block go into **any** cache position. The address then has only two fields. In the book's cache, the low 4 bits are the word, and the upper 12 bits are the tag. Since $2^{12} = 4096$, the tag is the whole block number. No position field exists, because the position is not fixed.

To check for a hit, the address tag must be compared with all 128 stored tags. Comparing them one after another would take far too long, so the hardware has one 12-bit comparator per position, all working in the same cycle, and an OR gate whose output is 1 if any comparator matches. This parallel search is called an **associative search**, and memory searched this way is a content-addressable memory. A new block evicts an old one only when every position is full; which one leaves is decided by the [replacement algorithm](/replacement-and-write-policies#choosing-a-victim).

The flexibility is paid for in hardware: direct mapping needed one 5-bit comparator, while full freedom needs 128 comparators of 12 bits each.

> [!DEEPER] Going deeper: where fully associative structures are used
>
> Full associativity is practical only for small structures. The translation lookaside buffer, which caches page-table entries and is covered in [virtual memory](/virtual-memory#tlb), is often fully associative with a few dozen entries. Small victim caches that hold recently evicted lines are another example. Large caches do not use it: an L2 of 32768 lines would need 32768 comparators firing on every access.

## Set-associative mapping {#set-associative-mapping}

Set-associative mapping combines the two. The cache positions are grouped into **sets** of $k$ blocks each. A memory block maps to exactly one set, chosen as in direct mapping, and may occupy any of the $k$ positions, called **ways**, inside it. Such a cache is called **$k$-way set-associative**.

In the book's 2-way version, positions 0 and 1 form set 0, positions 2 and 3 form set 1, and so on up to set 63. Memory block $j$ goes to set $j \bmod 64$, so blocks 0, 64, 128, up to 4032, all go to set 0. Blocks 0 and 64 can now be in the cache together, one in each way. The address has a 4-bit word field, a 6-bit **set** field for the 64 sets, and a 6-bit tag.

All three mappings belong to one family. With 128 blocks of 16 words and a 16-bit address:

| Ways $k$ | Sets | Set bits | Tag bits | Name |
|--:|--:|--:|--:|:--|
| 1 | 128 | 7 | 5 | direct mapped |
| 2 | 64 | 6 | 6 | 2-way |
| 4 | 32 | 5 | 7 | 4-way |
| 8 | 16 | 4 | 8 | 8-way |
| 128 | 1 | 0 | 12 | fully associative |

Each doubling of $k$ halves the number of sets and moves one bit from the set field to the tag. Direct mapping and fully associative mapping are the two ends, $k = 1$ and $k = 128$.

### Looking up a word in a 2-way cache {#set-lookup}

A lookup in the 2-way cache takes four steps, drawn in Figure 3.

1. The set field selects one set, say set 2. No other set is searched.
2. The address tag is compared with the two tags of set 2 in parallel, using two comparators.
3. If one matches, it is a hit, and the word field picks the word in that way's block.
4. If neither matches, it is a miss. The block comes from memory and is placed in one of the two ways of set 2: an invalid way if there is one, otherwise the way chosen by the replacement rule.

![The address is split into a 6-bit tag, a 6-bit set field equal to 2 and a 4-bit word field. A blue wire from the set field selects set 2 in a table of sets with two ways, each way holding a tag and a 16-word block. Below set 2, each way's tag goes to a comparator drawn as a circle with an equals sign; the address tag goes to both comparators. Both comparator outputs feed an OR gate, whose output is labelled hit.](figures/set-assoc-lookup.svg)

*Figure 3. A 2-way lookup reads one set and compares its two tags at the same time.*

In the traces of this chapter a full set evicts its **least recently used** (LRU) block, the one whose last use lies furthest in the past; [the next chapter](/replacement-and-write-policies#lru-counters) covers LRU and its rivals.

Associativity also cures the two arrays. A 2-way cache of the same 32 KB has 256 sets; A[$i$] and B[$i$] still map to the same set, but the set has room for both blocks, and the loop gets 1920 hits with B at 0x18000.

### One address, three splits {#three-splits}

**Problem.** A cache has 64 blocks of 8 words, and memory uses 16-bit word addresses. Split the address 5A3D (hex) for a direct-mapped, a 4-way set-associative and a fully associative organization. For each, which other memory blocks can push this block out?

> [!SOLUTION] Show solution
>
> 1. In binary, 5A3D is 0101 1010 0011 1101. Eight words per block need a 3-bit word field, which is 101 = 5 in every organization. The block number is $5A3D / 8 = B47$ (hex) $= 2887$.
> 2. Direct mapped: 64 positions need 6 block bits, leaving $16 - 6 - 3 = 7$ tag bits. The fields are tag 0101101 = 45 (0x2D) and block 000111 = 7. Check: $2887 = 45 \times 64 + 7$.
> 3. 4-way: $64 / 4 = 16$ sets need 4 set bits, leaving 9 tag bits. The fields are tag 010110100 = 180 (0xB4) and set 0111 = 7. Check: $2887 = 180 \times 16 + 7$.
> 4. Fully associative: no set field, so the tag is all 13 upper bits, 2887 (0xB47).
> 5. Competitors. Memory has $2^{16}/8 = 8192$ blocks. In the direct-mapped cache, blocks 7, 71, 135, 199 and so on, $8192/64 = 128$ blocks in all, share position 7, and any of them evicts ours. In the 4-way cache, blocks 7, 23, 39, 55 and so on, $8192/16 = 512$ blocks, share set 7, but four of them fit at once. In the fully associative cache, the block leaves only when all 64 positions are full.
>
> The usual slip is to compute the set as $2887 \bmod 64$, the number of blocks, when it must be taken modulo the number of sets, 16. Here both happen to give 7; for block 2888 they give 8 and 8, and for block 2896 they give 16 and 0.

<Quiz id="q4" />

### What the extra ways cost {#associativity-cost}

For the same cache, 64 blocks of 8 words on a 16-bit address, count the tag bits stored and the comparators needed per lookup (valid bits are left out):

| Organization | Tag bits | Tag storage | Comparators |
|:--|--:|--:|--:|
| direct mapped | 7 | $64 \times 7 = 448$ | 1 of 7 bits |
| 4-way | 9 | $64 \times 9 = 576$ | 4 of 9 bits |
| fully associative | 13 | $64 \times 13 = 832$ | 64 of 13 bits |

More ways mean wider tags, more comparators, a multiplexer that picks the data of the matching way, and replacement logic that must choose among the ways. Each lookup also reads and compares more tags, which costs energy and can lengthen the hit time. In return, fewer blocks are evicted by contention. The textbook's verdict is that set-associative mapping is the practical compromise, and the L1 data caches of the processor measured later in this chapter use 8 and 12 ways.

Two facts are easy to get backwards in interviews. Associativity does not appear in the address as its own field: a $k$-way cache has fewer sets, so fewer index bits and more tag bits, and nothing else changes. And doubling the ways at the same set count doubles the cache without changing a single field.

<Quiz id="q5" />

> [!ARKITEK] Practice in Arkitek
> - [Set associativity: more places per block](arkitek:topic/cache-assoc) runs one trace through the same eight lines arranged from direct mapped up to fully associative, side by side, and counts the misses of each.
> - [Locating a block: one comparator per way](arkitek:topic/cache-locate) shows the comparators of a two-way or four-way set checking their tags at once for each read of a trace.
> - [An 8-way split](arkitek:exercise/m17-x-split-8way) asks for the tag, index and offset of one address in an eight-way cache and checks them.

## Sets in a real L1 cache {#real-l1}

The machine used for the measurements in this chapter, an Intel Core i9-13900K, has two kinds of cores, large performance cores (P-cores) and small efficiency cores (E-cores). Linux's `getconf` reports the cache of the core it runs on, as `sysconf` did in [the previous chapter](/memory-systems-and-cache-basics#hits-and-misses), and `taskset` pins it to one core.

> [!REALRUN] On a real machine
>
> CPU 2 is a thread of a P-core and CPU 20 a thread of an E-core:
>
> ```text
> $ taskset -c 2 getconf -a | grep LEVEL1_DCACHE
> LEVEL1_DCACHE_SIZE                  49152
> LEVEL1_DCACHE_ASSOC                 12
> LEVEL1_DCACHE_LINESIZE              64
> $ taskset -c 20 getconf -a | grep LEVEL1_DCACHE
> LEVEL1_DCACHE_SIZE                  32768
> LEVEL1_DCACHE_ASSOC                 8
> LEVEL1_DCACHE_LINESIZE              64
> $ taskset -c 2 getconf -a | grep LEVEL2_CACHE
> LEVEL2_CACHE_SIZE                   2097152
> LEVEL2_CACHE_ASSOC                  16
> LEVEL2_CACHE_LINESIZE               64
> ```
>
> The P-core's L1 data cache is 48 KB, 12-way, with 64-byte lines; the E-core's is 32 KB, 8-way, with the same lines. The E-core's L1 has exactly the size of the direct-mapped example above, but 8 ways, and so it does not suffer from the two-array collision. The P-core's L2 is 2 MB and 16-way.

The P-core's L1 has $49152 / (12 \times 64) = 64$ sets. Its offset is the low 6 bits of the address and its set field the next 6 bits, bits 6 to 11. Addresses 64 bytes apart fall in consecutive sets. Addresses $64 \times 64 = 4096$ bytes apart differ only in bit 12 and above, which is all tag, so they fall in the **same** set. A program that touches 12 blocks spaced 4096 bytes apart fills one set exactly; a 13th block cannot fit.

The program below tests this prediction. It builds a cycle of $k$ pointers, each stored in its own block and pointing to the next block, with the last one pointing back to the first. It then follows the cycle 40 million times. Each load needs the result of the previous one, so the time per load is the full latency of wherever the data sits.

> [!REALRUN] On a real machine
>
> The core of the program is the pointer chase:
>
> ```c id="chase-loop"
>     for (int i = 0; i < k; i++)
>         *(char **)(buf + i * stride) = buf + ((i + 1) % k) * stride;
>     char **p = (char **)buf;
>     for (long s = 0; s < 1000000; s++)      /* warm up */
>         p = (char **)*p;
>     struct timespec t0, t1;
>     clock_gettime(CLOCK_MONOTONIC, &t0);
>     for (long s = 0; s < STEPS; s++)
>         p = (char **)*p;                    /* each load waits for the last */
> ```
>
> Compiled with `gcc -O2` and run on CPU 2, a P-core, it printed:
>
> ```text
> blocks   ns per load    ns per load
>          64 B apart     4096 B apart
>    8       0.91           0.91
>    9       0.91           0.91
>   10       0.91           0.91
>   11       0.91           0.91
>   12       0.91           0.91
>   13       0.91           2.91
>   14       0.91           2.91
>   15       0.91           2.91
>   16       0.91           2.91
> ```
>
> With blocks 64 bytes apart, every count stays at 0.91 ns, an L1 hit, because the blocks spread over different sets. With blocks 4096 bytes apart, the time stays at 0.91 ns up to 12 blocks and jumps to 2.91 ns, the latency of the L2, at 13. Two more runs showed the same jump at 13; in one of them the times at 13 and 14 blocks were somewhat lower, 2.30 and 2.20 ns, a sign that the hardware's replacement only approximates LRU.

<details><summary>Full program</summary>

```c title="waysweep.c"
#define _POSIX_C_SOURCE 199309L  /* for clock_gettime under -std=c17 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define STEPS 40000000L

/* k blocks, stride bytes apart, each holding the address of the next */
static double chase(char *buf, int k, long stride)
{
    for (int i = 0; i < k; i++)
        *(char **)(buf + i * stride) = buf + ((i + 1) % k) * stride;
    char **p = (char **)buf;
    for (long s = 0; s < 1000000; s++)      /* warm up */
        p = (char **)*p;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (long s = 0; s < STEPS; s++)
        p = (char **)*p;                    /* each load waits for the last */
    clock_gettime(CLOCK_MONOTONIC, &t1);
    if (p == NULL)
        printf("!");
    double ns = (t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec);
    return ns / STEPS;
}

int main(void)
{
    char *buf = aligned_alloc(4096, 32 * 4096);
    if (buf == NULL)
        return 1;
    printf("blocks   ns per load    ns per load\n");
    printf("         64 B apart     4096 B apart\n");
    for (int k = 8; k <= 16; k++)
        printf("%4d     %6.2f         %6.2f\n", k, chase(buf, k, 64), chase(buf, k, 4096));
    free(buf);
    return 0;
}
```

</details>

Why does one extra block cost every load? Suppose the set evicts its LRU block. After blocks 0 to 11 fill the 12 ways, block 12 arrives and evicts block 0, the least recently used, which is exactly the block the cycle needs next. Block 0 then misses and evicts block 1, which is needed right after, and so on. Every load misses in L1 although the cache holds only 13 blocks of its 768. This is why a power-of-two stride over large arrays, such as walking down a column of a matrix with 1024 ints per row, can make even a 12-way cache behave like a tiny one.

<Quiz id="q6" />

> [!DEEPER] Going deeper: why L1 sizes follow the ways
>
> Both L1 caches above have 64 sets of 64-byte lines, so each way holds $64 \times 64 = 4096$ bytes, one page. The index and offset then come from the low 12 bits, which are the same in the virtual and the physical address. That lets the L1 start reading the set while the address is still being translated, a design called virtually indexed, physically tagged. To grow such an L1 without breaking the rule, the designers add ways: 8 ways give 32 KB and 12 ways give 48 KB. The constraint is $\text{cache size} / \text{ways} \le \text{page size}$, and it is discussed with the other tricks in [advanced cache optimizations](/advanced-cache-optimizations#vipt).

## The mappings compared on one program {#mappings-compared}

The textbook ends its treatment of mapping by comparing the three functions on a small program; the version here uses its idea with new numbers. A data cache holds 8 blocks of one word each, memory is word-addressed with 16-bit addresses, and a full set evicts its LRU block. An array A of 8 rows and 12 columns is stored column by column from 6C40 (hex) to 6C9F, so A(0,0) is at 6C40, A(1,0) at 6C41, and A(0,1) at 6C48. The task normalizes row 0:

```text
SUM := 0
for j := 0 to 11:        SUM := SUM + A(0,j)
AVG := SUM / 12
for i := 11 downto 0:    A(0,i) := A(0,i) / AVG
```

SUM, AVG, $i$ and $j$ live in registers, so only the 24 reads of row 0 reach the cache; the write after each read in the second loop always hits and is counted with its read.

Row 0 sits at 6C40, 6C48, 6C50, up to 6C98, 8 words apart. Every one of these addresses ends in three zero bits. With one-word blocks there is no word field, so the position in the direct-mapped cache is the low 3 bits, 0 for all twelve elements, and the set in the 2-way cache (4 sets) is the low 2 bits, again 0. The whole row competes for one position, or for one set.

- **Direct mapped.** All 12 reads of the first loop miss, each evicting the previous element. The second loop starts with $i = 11$, and A(0,11) is the one element still cached: one hit. Every later read misses. Result: 1 hit in 24, with positions 1 to 7 unused.
- **2-way.** Set 0 holds the two most recent elements. After the first loop they are A(0,10) and A(0,11), so the second loop hits at $i = 11$ and $i = 10$ and then misses. Result: 2 hits.
- **4-way** (2 sets of 4): 4 hits, for $i = 11$ down to 8.
- **Fully associative.** The first loop fills all 8 blocks with $j = 0$ to 7, and $j = 8$ to 11 evict elements 0 to 3. The second loop finds elements 11 down to 4, 8 hits, and then misses on 3, 2, 1 and 0. Result: 8 hits.

![Four rows show the same 8 cache blocks grouped as 8 sets of 1, 4 sets of 2, 2 sets of 4 and 1 set of 8. In each row the blocks of set 0 are shaded. The right side reads 1 hit of 24, 2 hits of 24, 4 hits of 24 and 8 hits of 24.](figures/mapping-family.svg)

*Figure 4. The same 8 blocks organized four ways. Row 0 can use only set 0, so the task keeps as many elements as set 0 has ways.*

The book concludes that associative mapping performs best, set-associative next and direct mapping worst, and that set-associative mapping is the practical compromise because full associativity is expensive. Two warnings come with that ranking. If the second loop also ran forward, from 0 to 11, every one of its reads would miss under every mapping, because the element needed next would always be one that had just been evicted. And the ranking comes from the stride: here the stride of 8 words sends the whole row into one set. The practice problems below show a stride for which all three mappings tie, and a trace on which the fully associative cache loses.

<Quiz id="q7" />

> [!ARKITEK] Practice in Arkitek
> - [A 2-way cache](arkitek:exercise/m17-x-hits-2way) asks you to mark each read of a six-read trace hit or miss on a small two-way cache with LRU.
> - [Fully associative](arkitek:exercise/m17-x-hits-full) asks the same for eight reads on a fully associative cache of four lines with LRU.
> - [Cache lab](arkitek:lab/cache) runs a trace of your own, or a small program, through a cache of any shape and marks every access.

## A cache simulator in Python {#simulator}

Tracing by hand is good practice, and a simulator checks it. The program below models a $k$-way set-associative cache with LRU replacement: each set is a list of tags ordered from least to most recently used. With `ways` equal to 1 it is direct mapped, and with one set it is fully associative.

```python id="sim-run"
def split(addr, block, sets):
    j = addr // block                # memory block number
    return j // sets, j % sets       # tag, set


def run(trace, block, sets, ways):
    cache = [[] for _ in range(sets)]  # tags, LRU first
    out = ""
    for a in trace:
        tag, s = split(a, block, sets)
        lines = cache[s]
        if tag in lines:
            lines.remove(tag)
            out += "H"
        else:
            if len(lines) == ways:
                lines.pop(0)             # evict the LRU block
            out += "M"
        lines.append(tag)                # now most recently used
    return out
```

On a hit, the tag moves to the end of its set's list; on a miss in a full set, the tag at the front, the least recently used, is dropped. Since a block number determines its tag and set, the simulator does not need the offset. The full program runs every trace of this chapter.

<details><summary>Full program</summary>

```python title="cachesim.py"
def split(addr, block, sets):
    j = addr // block                # memory block number
    return j // sets, j % sets       # tag, set


def run(trace, block, sets, ways):
    cache = [[] for _ in range(sets)]  # tags, LRU first
    out = ""
    for a in trace:
        tag, s = split(a, block, sets)
        lines = cache[s]
        if tag in lines:
            lines.remove(tag)
            out += "H"
        else:
            if len(lines) == ways:
                lines.pop(0)             # evict the LRU block
            out += "M"
        lines.append(tag)                # now most recently used
    return out


def show(name, r):
    print(f"{name:12} {r}  hits {r.count('H')}")


trace = [12, 13, 40, 14, 108, 42, 12, 109, 0, 41, 2, 15]
show("12 reads", run(trace, 4, 8, 1))

# sum += A[i] + B[i], 1024 ints each, 32 KB direct mapped
for b in (0x18000, 0x19000):
    t = [x + 4 * i for i in range(1024)
         for x in (0x10000, b)]
    r = run(t, 64, 512, 1)
    print(f"B at {b:#x}: hits {r.count('H')} of {len(r)}")

# row 0 of an 8 x 12 array, column order from 0x6C40
row = [0x6C40 + 8 * j for j in range(12)]
for ways in (1, 2, 4, 8):
    show(f"row {ways}-way", run(row + row[::-1], 1, 8 // ways, ways))

# 10 byte addresses, 4 blocks of 16 bytes
t = [0x148, 0x25C, 0x0A4, 0x3F0, 0x30C,
     0x14C, 0x254, 0x0A8, 0x3F8, 0x304]
for ways in (1, 2, 4):
    show(f"bytes {ways}-way", run(t, 16, 4 // ways, ways))
```

</details>

It prints one line per experiment, H for a hit and M for a miss:

```text output-of="cachesim"
12 reads     MHMHMHMMMHHM  hits 5
B at 0x18000: hits 0 of 2048
B at 0x19000: hits 1920 of 2048
row 1-way    MMMMMMMMMMMMHMMMMMMMMMMM  hits 1
row 2-way    MMMMMMMMMMMMHHMMMMMMMMMM  hits 2
row 4-way    MMMMMMMMMMMMHHHHMMMMMMMM  hits 4
row 8-way    MMMMMMMMMMMMHHHHHHHHMMMM  hits 8
bytes 1-way  MMMMMMHHHM  hits 3
bytes 2-way  MMMMMMHMHM  hits 2
bytes 4-way  MMMMMMMMMM  hits 0
```

The first line is the 12-read trace, the next two are the arrays, and the four "row" lines are the comparison above. The last three lines belong to practice problem 5.

## Practice problems {#practice}

Each problem can be solved by hand and checked with the simulator. The recipe is always the same: find the block number, then its set, then ask how many ways the set has.

**Problem 1 (three splits, with storage).** A cache holds 16 KB of data in blocks of 8 words, each word 32 bits. Memory is byte-addressed with 32-bit addresses. For direct-mapped, 4-way and fully associative organizations, give the field widths, the total tag bits, and the number and width of the comparators.

> [!SOLUTION] Show solution
>
> 1. A block is $8 \times 4 = 32$ bytes, so the offset is 5 bits. The cache has $16384 / 32 = 512$ blocks.
> 2. Direct mapped: index 9 bits, tag $32 - 9 - 5 = 18$ bits. Storage $512 \times 18 = 9216$ bits; one 18-bit comparator.
> 3. 4-way: $512/4 = 128$ sets, so 7 set bits and a 20-bit tag. Storage $512 \times 20 = 10240$ bits; four 20-bit comparators.
> 4. Fully associative: tag $32 - 5 = 27$ bits. Storage $512 \times 27 = 13824$ bits; 512 comparators of 27 bits.
> 5. Each row adds up to 32 bits, a quick check.
>
> The trap is a 3-bit word field for "8 words". The memory is byte-addressed, so the offset must select one of 32 bytes; with 3 bits the direct-mapped tag would come out as 20 bits and every address would be cut in the wrong place.

**Problem 2 (from the split back to the cache).** A cache uses 32-bit byte addresses split into an 18-bit tag, an 8-bit set field and a 6-bit offset, and holds 64 KB of data. (a) What are the block size and the number of sets? (b) How many ways does it have? (c) How many comparators of what width, and how many tag bits in total? (d) A second cache has exactly the same split but holds 128 KB. How many ways does it have?

> [!SOLUTION] Show solution
>
> 1. The offset gives blocks of $2^6 = 64$ bytes, and the set field gives $2^8 = 256$ sets.
> 2. The cache has $65536 / 64 = 1024$ blocks, so each set has $1024 / 256 = 4$ ways.
> 3. One lookup compares the 4 tags of a set: four 18-bit comparators. The tags take $1024 \times 18 = 18432$ bits, or 2304 bytes.
> 4. The 128 KB cache has $131072/64 = 2048$ blocks in the same 256 sets, so it is 8-way.
>
> The split gives the block size and the set count; the ways need the cache size as well. A common wrong answer reads the ways off the address, as if 8 set bits meant 8 ways. Doubling the ways at a fixed set count leaves every field unchanged.

**Problem 3 (rebuilding addresses).** In the cache of Problem 2, set 5C (hex) holds four valid blocks with tags 2B1F3, 00A17, 2B1F2 and 3FFC0 (hex) in ways 0 to 3. (a) Which byte addresses does the block in way 0 hold? (b) The processor reads the bytes at hex AC7C D725, AC7C 9725 and AC7C D765. Which set does each read look in, and which hit in set 5C?

> [!SOLUTION] Show solution
>
> 1. Write the fields in address order: tag, then set, then offset. The tag 2B1F3 has 18 bits, $18 = 2 + 4 \times 4$, so its first hex digit 2 contributes only the two bits 10:
>
>    $$
>    \begin{aligned}
>    \text{tag} &= 10\;1011\;0001\;1111\;0011,\\
>    \text{set} &= 0101\;1100,\\
>    \text{offset} &= 000000.
>    \end{aligned}
>    $$
>
> 2. Read the 32 bits again in groups of four from the left: 1010 1100 0111 1100 1101 0111 0000 0000, which is AC7C D700. With offset 111111 the last two digits become 3F. Way 0 holds the 64 bytes from AC7C D700 to AC7C D73F.
> 3. AC7C D725: tag 2B1F3, set 5C, offset 25 (hex). Way 0 has this tag, so it hits.
> 4. AC7C 9725: set 5C again, tag 2B1F2, offset 25. Way 2 has this tag, so it hits too.
> 5. AC7C D765: tag 2B1F3, but set 5D, because 64 bytes further increments the set field. Set 5C is not even looked at.
>
> The tag starts at bit 14, so addresses $2^{14}$ bytes (16 KB) apart differ only in the tag. Two traps: forgetting the set bits between tag and offset when rebuilding an address (the set number is part of the address even though the cache does not store it), and calling D765 a hit because its tag appears in set 5C, when tags are compared only in the set the address selects.

**Problem 4 (who can live together?).** A cache holds 8 KB in 64-byte blocks, with 32-bit byte addresses. Take the addresses X = 0x231C0, Y = 0x241C0 and Z = 0x251C0. (a) For a direct-mapped cache, give each address's line and tag. (b) For a 2-way cache, give each set and tag. (c) In each cache, can X and Y be cached together? X and Z? All three?

> [!SOLUTION] Show solution
>
> 1. Direct mapped: $8192/64 = 128$ lines, so 6 offset bits, 7 line bits and a 19-bit tag. 2-way: 64 sets, so 6 set bits and a 20-bit tag.
> 2. X = 143808, block $143808/64 = 2247$. Then $2247 \bmod 128 = 71$ and $\lfloor 2247/128 \rfloor = 17$; $2247 \bmod 64 = 7$ and $\lfloor 2247/64 \rfloor = 35$.
> 3. Direct: X is line 71, tag 17; Y is line 7, tag 18; Z is line 71, tag 18.
> 4. 2-way: X, Y and Z are all in set 7, with tags 35, 36 and 37.
> 5. Direct mapped: X and Y can coexist, X and Z cannot. 2-way: any two fit in set 7, but not all three. Neither cache holds all three.
>
> Lines repeat every 8 KB and sets every 4 KB; Y is 4 KB above X and Z is 8 KB above. Being in the same set is not a conflict by itself: a conflict needs more blocks than the set has ways.

**Problem 5 (a trace on three caches).** A cache has 4 blocks of 16 bytes, starts empty, and uses 12-bit byte addresses. The processor reads, in hex, 148, 25C, 0A4, 3F0, 30C, 14C, 254, 0A8, 3F8 and 304. Count the hits for a direct-mapped cache, a 2-way cache with LRU, and a fully associative cache with LRU.

> [!SOLUTION] Show solution
>
> 1. With 16-byte blocks the offset is the last hex digit, and the first two hex digits are the block number: 14, 25, 0A, 3F, 30, 14, 25, 0A, 3F, 30.
> 2. Direct mapped (line = block mod 4, the low 2 bits of the block): 14 and 30 both need line 0 and evict each other; 25, 0A and 3F sit in lines 1, 2 and 3. The second round hits on 25, 0A and 3F. **3 hits** (30%); the cache ends holding 30, 25, 0A and 3F.
> 3. 2-way (set = block mod 2): set 0 gets 14, 0A and 30, three blocks for two ways, and LRU always evicts the one needed next among them. Set 1 holds 25 and 3F. Hits on 25 and 3F only: **2 hits** (20%).
> 4. Fully associative: five blocks circulate through four places. Each miss evicts the least recently used block, which is always the one needed next. **0 hits**.
>
> More ways do not always mean more hits. Direct mapping kept lines 1 to 3 safe from the circulating blocks, while LRU in a full cache was beaten by a loop one block larger than the cache, a pathology studied in [the next chapter](/replacement-and-write-policies#lru-pathologies). Line numbers come from the block number; the last hex digit is the byte in the block. 148 and 14C are the same block, and 148 and 304 look unrelated, yet their blocks, 14 and 30, both need line 0.
>
> <ArkitekReplay input="verify/arkitek/trace-direct.json" label="Replay the direct-mapped trace in Arkitek" />
>
> <ArkitekReplay input="verify/arkitek/trace-2way.json" label="Replay the 2-way trace in Arkitek" />
>
> <ArkitekReplay input="verify/arkitek/trace-full.json" label="Replay the fully associative trace in Arkitek" />

**Problem 6 (when the stride changes the ranking).** Repeat the row-normalization task with an array of 5 rows and 10 columns, stored column by column from 3B00 (hex), on the same 8-block, one-word cache. The first loop runs $j = 0$ to 9 and the second $i = 9$ down to 0. (a) Count the hits in 20 accesses for direct mapping, 2-way (4 sets) and fully associative. (b) With 6 rows instead, how many hits does direct mapping get?

> [!SOLUTION] Show solution
>
> 1. A(0,$j$) is at $\text{3B00} + 5j$; the last one, $j = 9$, is at 3B00 + 45 = 3B2D.
> 2. Direct positions are the low 3 bits: 0, 5, 2, 7, 4, 1, 6, 3, 0, 5. Because the stride 5 is odd, the row spreads over all 8 positions, and only positions 0 and 5 receive two elements.
> 3. Direct: $j = 8$ and $9$ evict elements 0 and 1. The second loop hits for $i = 9$ down to 2 and misses on 1 and 0: **8 hits**.
> 4. 2-way: sets are the low 2 bits, cycling 0, 1, 2, 3. Set 0 needs elements 0, 4 and 8, so LRU evicts 0; set 1 likewise evicts 1. **8 hits**.
> 5. Fully associative: $j = 8$ and 9 evict elements 0 and 1 by LRU. **8 hits**.
> 6. With 6 rows the stride is 6, which is even, so only positions 0, 6, 4 and 2 are used. The second loop hits only for $i = 9, 8, 7, 6$: **4 hits**.
>
> Before ranking mappings, check which positions the addresses actually use.

**Problem 7 (a real L2).** The P-core's L2 is 2 MB, 16-way, with 64-byte lines. Assume it is indexed with the 46-bit physical address that this processor [reports](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#processor-view). (a) How many sets are there, and how wide are the tag, set and offset fields? (b) How many tag bits are stored, and how many comparators are used per lookup? (c) How far apart must two addresses be to fall in the same set?

> [!SOLUTION] Show solution
>
> 1. Blocks: $2097152 / 64 = 32768$. Sets: $32768 / 16 = 2048 = 2^{11}$.
> 2. Offset 6 bits, set 11 bits, tag $46 - 11 - 6 = 29$ bits.
> 3. Tag storage: $32768 \times 29 = 950272$ bits, or 118784 bytes (116 KB), about 5.7% of the 2 MB of data. One lookup uses 16 comparators of 29 bits.
> 4. Set and offset repeat every $2048 \times 64 = 131072$ bytes, 128 KB, which is also $2\ \text{MB} / 16$. Addresses a multiple of 128 KB apart share a set, and a loop over 17 such blocks would miss in the L2 on every read under LRU, as 13 blocks did in the 12-way L1.
>
> Two traps: using the 48-bit virtual address, which gives a 31-bit tag (the [virtual memory](/virtual-memory#translation) chapter explains why caches beyond L1 see physical addresses), and saying that same-set addresses are a whole cache size apart. That holds only for direct mapping; with 16 ways they are cache size / ways apart.

**Problem 8 (twenty address splits).** Give the tag, index and offset widths for each cache. "Full" means fully associative.

| # | Size | Block | Ways | Address bits |
|--:|--:|--:|:--|--:|
| a | 256 KB | 64 B | 1 | 32 |
| b | 256 KB | 32 B | 1 | 32 |
| c | 512 KB | 128 B | 4 | 36 |
| d | 512 KB | 128 B | 8 | 36 |
| e | 128 KB | 32 B | full | 40 |
| f | 128 KB | 64 B | full | 40 |
| g | 1 MB | 64 B | 2 | 48 |
| h | 1 MB | 64 B | 4 | 48 |
| i | 64 KB | 128 B | 1 | 32 |
| j | 64 KB | 256 B | 1 | 32 |
| k | 256 KB | 32 B | 2 | 34 |
| l | 256 KB | 32 B | 4 | 34 |
| m | 256 KB | 64 B | full | 40 |
| n | 256 KB | 64 B | 8 | 40 |
| o | 512 KB | 64 B | 1 | 48 |
| p | 256 KB | 64 B | 1 | 48 |
| q | 1 MB | 128 B | 4 | 44 |
| r | 1 MB | 64 B | 4 | 44 |
| s | 128 KB | 128 B | full | 32 |
| t | 128 KB | 128 B | 16 | 32 |

> [!SOLUTION] Show solution
>
> Sets = size / (block × ways), index = $\log_2$ sets, offset = $\log_2$ block, tag = the rest.
>
> | # | Sets | Tag | Index | Offset |
> |--:|--:|--:|--:|--:|
> | a | 4096 | 14 | 12 | 6 |
> | b | 8192 | 14 | 13 | 5 |
> | c | 1024 | 19 | 10 | 7 |
> | d | 512 | 20 | 9 | 7 |
> | e | 1 | 35 | 0 | 5 |
> | f | 1 | 34 | 0 | 6 |
> | g | 8192 | 29 | 13 | 6 |
> | h | 4096 | 30 | 12 | 6 |
> | i | 512 | 16 | 9 | 7 |
> | j | 256 | 16 | 8 | 8 |
> | k | 4096 | 17 | 12 | 5 |
> | l | 2048 | 18 | 11 | 5 |
> | m | 1 | 34 | 0 | 6 |
> | n | 512 | 25 | 9 | 6 |
> | o | 8192 | 29 | 13 | 6 |
> | p | 4096 | 30 | 12 | 6 |
> | q | 2048 | 26 | 11 | 7 |
> | r | 4096 | 26 | 12 | 6 |
> | s | 1 | 25 | 0 | 7 |
> | t | 64 | 19 | 6 | 7 |
>
> Pairs that change one parameter show the rules. Halving the block at a fixed size (a to b, q to r) moves a bit from the offset to the index, and the tag stays. Doubling the block (i to j) moves one back. Doubling the ways (c to d, g to h, k to l) moves a bit from the index to the tag. Halving a direct-mapped cache (o to p) moves a bit from the index to the tag.

**Problem 9 (which block is replaced?).** (a) A 2-way cache has 8 sets of 32-byte blocks (512 bytes) and LRU replacement, and starts empty. It reads 0x120, 0x1A0, 0x220, 0x1A0 and 0x320. Which block, if any, is evicted, and what happens on a following read of 0x1200? (b) A direct-mapped cache of 1 KB with 64-byte blocks reads 0x200, 0x280, 0x300, 0x200, 0x380, 0x400 and then 0x500. Is anything evicted, and does the choice of replacement policy matter?

> [!SOLUTION] Show solution
>
> 1. (a) Blocks and sets (block = address / 32, set = block mod 8): 0x120 is block 9, set 1; 0x1A0 is block 13, set 5; 0x220 is block 17, set 1; 0x1A0 hits; 0x320 is block 25, set 1.
> 2. Set 1 already holds blocks 9 and 17, so block 25 evicts the least recently used one, **block 9** (address 0x120). Set 1 ends with 17 and 25, and set 5 with 13.
> 3. 0x1200 is block 144, set 0, which is empty: a miss that evicts nothing.
> 4. (b) Lines (block mod 16): 8, 10, 12, 8 (a hit), 14, 0 and 4. Every block gets its own line, so nothing is evicted.
> 5. A direct-mapped cache has no replacement choice at all: a missing block always replaces whatever is in its one line, so FIFO, LRU and random all behave the same.
>
> Before asking which block a policy evicts, check that the set is actually full. Many published "which block is replaced" exercises spread their addresses over different sets, and then nothing is replaced.

<Quiz id="q8" />

How the replacement rule chooses its victim, and what happens to the block that leaves if it was written, is the subject of the next chapter, [Replacement Algorithms and Write Policies](/replacement-and-write-policies).

## Sources {#sources}

- The book's cache (128 blocks of 16 words), the three mapping functions and the comparison of the mappings on one program follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th edition, Chapter 8.
- The cache geometries of the Intel Core i9-13900K were read on the machine itself with `getconf` and `lscpu`.
