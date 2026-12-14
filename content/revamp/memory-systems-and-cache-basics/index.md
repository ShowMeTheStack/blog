---
title: "Memory Systems, ROM and Flash, and the Idea of a Cache"
slug: "memory-systems-and-cache-basics"
date: "2026-12-13"
updated: "2026-12-13"
description: "How memory chips are combined into a large main memory, what the memory controller and refresh cost, how ROM and flash keep data without power, and how a cache handles a read hit and a read miss."
tags: ["computer-architecture", "memory", "dram", "sram", "memory-controller", "refresh", "rom", "flash", "cache", "locality"]
series: "coa"
series_order: 27
teaches: ["static-memory-systems", "dynamic-memory-systems", "memory-controller", "refresh-overhead", "flash-memory", "hierarchy-recap", "cache-hit-miss"]
mentions: ["memory-chip-organization", "row-column-addressing", "ras-cas", "dram-cell-and-refresh", "sram-6t-cell", "sdram-burst", "rom-prom-eprom-eeprom", "nand-nor", "memory-hierarchy", "temporal-locality", "spatial-locality", "amat", "write-through", "write-back", "valid-bit", "critical-word-first-early-restart", "modified-harvard-split-l1", "structural-hazard-single-memory-port", "direct-mapping", "associative-mapping", "set-associative-mapping", "replacement-algorithm"]
prerequisites: ["the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory", "memory-and-io-around-the-processor"]
merged_from: []
---

A single memory chip holds far less than a processor needs. The chapter on [semiconductor RAM](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory) looked inside SRAM and DRAM chips, each organized as so many words of a few bits; a 1M × 8 chip, for instance, stores one million bytes, while a computer's main memory holds billions of words. This chapter first shows how many chips are wired together into one memory, what the memory controller between the processor and the DRAM does, and how much time refresh takes away. It then turns to the memories that keep their contents without power, ROM and flash, and ends with the cache: what happens on a read hit and on a read miss, and which questions every cache design has to answer.

**Prerequisites:** [Semiconductor RAM](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory) for memory chips, row and column addressing, RAS and CAS, DRAM refresh and the ROM family, and [Memory and I/O around the processor](/memory-and-io-around-the-processor) for the memory hierarchy, locality and the average access time. Chip sizes use binary prefixes: 1K is $2^{10}$, 1M is $2^{20}$ and 1G is $2^{30}$.

## Building a large memory from chips {#static-memory-systems}

A chip described as $C \times b$ stores $C$ words of $b$ bits each. To build a memory of $W$ words of $w$ bits, chips are placed side by side until together they supply $w$ bits, and stacked in rows until together they supply $W$ words. A row of chips that share their address lines acts as one wide chip, and only one row may answer at a time.

Hamacher's textbook builds a 2M × 32 memory from 512K × 8 static RAM chips. Four chips side by side give 32 bits, one byte each, and four rows give $4 \times 512\text{K} = 2\text{M}$ words, so the memory uses 16 chips. A word address has 21 bits, because $2^{21} = 2\text{M}$. The low 19 bits go to every chip and select one of its 512K locations. The top 2 bits, A20 and A19, go to a 2-to-4 decoder, whose four outputs drive the chip-select inputs of the four rows. Address bits 00 select row 0, 01 row 1, 10 row 2 and 11 row 3.

All chips are connected to the same data lines, which works because their outputs are **tri-state**: an output can drive 0, drive 1, or be disconnected from the line altogether. A chip without chip select stays disconnected, so the three unselected rows put nothing on the data lines. The R/W inputs of all chips are wired together.

**Problem.** A word-addressed memory of 4M words of 32 bits is to be built from 1M × 8 chips. How many chips does it need, how is the address divided, and which chips answer the word at address 0x2ABCDE?

> [!SOLUTION] Show solution
>
> 1. The memory holds $4\text{M} \times 32$ bits and one chip holds $1\text{M} \times 8$ bits, so it needs
>
>    $$
>    \frac{4\text{M} \times 32}{1\text{M} \times 8} = 16 \text{ chips},
>    $$
>
>    arranged as $32 / 8 = 4$ chips per row and $4\text{M} / 1\text{M} = 4$ rows.
>
> 2. 4M words need a 22-bit address, since $2^{22} = 4\text{M}$. Each chip needs 20 bits for its 1M locations, and the remaining 2 bits feed the decoder.
>
> 3. In 22 bits, 0x2ABCDE is 10 1010 1011 1100 1101 1110. The top two bits are 10, so the decoder selects row 2, the third row.
>
> 4. The low 20 bits, 0xABCDE, go to all 16 chips, but only the four chips of row 2 have chip select. Each of them supplies one byte of the 32-bit word.

![Sixteen chips of 1M × 8 in four rows of four. Each column supplies one byte of the 32-bit word: D31–24, D23–16, D15–8 and D7–0. The word address 0x2ABCDE is 22 bits: its top two bits, A21–A20 = 10, go to a 2-to-4 decoder, and its low 20 bits, A19–A0 = 0xABCDE, go to every chip together with R/W. Decoder output 10 selects the third row, which is highlighted; only its four chips drive the data lines.](figures/chip-array.svg)

*Figure 1. A 4M × 32 memory from sixteen 1M × 8 chips. The top address bits pick a row of chips, and the low bits pick a location inside every chip.*

The split is a shift and a mask, as this program shows for the same memory:

```c title="chips.c"
#include <stdio.h>

/* A 4M x 32 memory built from 1M x 8 chips, addressed by word */
int main(void) {
    unsigned long words = 4UL << 20, width = 32;  /* the memory */
    unsigned long chip_words = 1UL << 20, chip_width = 8;
    unsigned long per_row = width / chip_width, rows = words / chip_words;
    int abits = 0, cbits = 0;
    while ((1UL << abits) < words) abits++;
    while ((1UL << cbits) < chip_words) cbits++;
    printf("%lu chips: %lu rows of %lu\n", per_row * rows, rows, per_row);
    printf("%d address bits: %d to every chip, %d to the decoder\n",
           abits, cbits, abits - cbits);
    unsigned long addr[] = {0x2ABCDE, 0x000000, 0x100000, 0x3FFFFF};
    for (int i = 0; i < 4; i++)
        printf("word 0x%06lX: row %lu, chip address 0x%05lX\n", addr[i],
               addr[i] >> cbits, addr[i] & (chip_words - 1));
    return 0;
}
```

```text output-of="chips"
16 chips: 4 rows of 4
22 address bits: 20 to every chip, 2 to the decoder
word 0x2ABCDE: row 2, chip address 0xABCDE
word 0x000000: row 0, chip address 0x00000
word 0x100000: row 1, chip address 0x00000
word 0x3FFFFF: row 3, chip address 0xFFFFF
```

Address 0x100000 is the first word of row 1, so consecutive addresses fill row 0 completely before row 1 is used. That is the high-order arrangement of the [interleaving](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#interleaving) discussion in the semiconductor RAM chapter; putting the decoder on the low address bits instead would spread consecutive words over the rows.

In general, a memory of $W \times w$ bits from $C \times b$ chips needs $w/b$ chips per row, $W/C$ rows and $\log_2(W/C)$ decoder input bits, and every chip receives the low $\log_2 C$ address bits.

<Quiz id="q1" />

## Memory modules for main memory {#dynamic-memory-systems}

Main memory is built from DRAM, today almost always synchronous DRAM (SDRAM). DRAM is slower than SRAM, but it uses less power per bit and costs far less per bit, which is what a memory of many gigabytes needs.

The same DRAM die is sold in several organizations. A 1 Gbit chip can be a 256M × 4 chip or a 128M × 8 chip; both store $2^{30}$ bits and differ only in how many data pins they have. Chips are not soldered one by one onto the main board. They sit on a small board called a **memory module**, a SIMM or DIMM (single or dual in-line memory module), which typically carries 16 to 32 chips. Modules of different sizes fit the same socket, so a computer's memory can be enlarged by plugging in a larger module.

**Problem.** A 2 GB module organized as 256M × 64 is to be built from 1 Gbit chips. How many chips are needed with 128M × 8 chips, and with 256M × 4 chips? How many address bits select a 64-bit word?

> [!SOLUTION] Show solution
>
> 1. With 128M × 8 chips, $64 / 8 = 8$ chips side by side give 64 bits, and $256\text{M} / 128\text{M} = 2$ rows give 256M words, so the module has $8 \times 2 = 16$ chips.
>
> 2. With 256M × 4 chips, $64 / 4 = 16$ chips side by side give 64 bits, and one row already holds 256M words, so the module again has 16 chips.
>
> 3. Either way the capacity is $16 \times 1$ Gbit $= 16$ Gbit $= 2$ GB.
>
> 4. 256M words need 28 address bits, because $2^{28} = 256\text{M}$.

The same rules as for SRAM chips apply, with one difference: a DRAM chip takes its address in two halves on the same pins, [row first and column second](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#ras-cas). Something has to produce those halves and the RAS and CAS strobes, and that is the job of the memory controller.

> [!DEEPER] Going deeper: ranks, ECC and today's modules
>
> On a real module, a set of chips that together drive all 64 data bits is called a **rank**. The 128M × 8 version above is a dual-rank module, and the 256M × 4 version is single-rank. Server modules add 8 data bits for an error-correcting code, so each rank is 72 bits wide and the controller can correct a single flipped bit in a word. DDR5 modules split the 64 bits into two independent 32-bit subchannels, so that one module serves two requests at once.

<Quiz id="q2" />

## The memory controller {#memory-controller}

The processor issues a complete address together with a read or write request and expects the data a little later. A DRAM chip wants something else: first the row address with RAS, then the column address with CAS, each with the right timing. The **memory controller** sits between the two and translates.

![The processor sends the whole address, R/W, a request and the clock to the memory controller. The controller sends the address to the DRAM in two parts, row then column, on shared pins, together with RAS, CAS, chip select, R/W and the clock, and it starts refresh cycles. The data lines bypass the controller and connect the processor and the memory directly.](figures/memory-controller.svg)

*Figure 2. The memory controller splits the processor's address into a row and a column and generates the DRAM's control signals. The data lines connect processor and memory directly.*

The controller has four jobs:

- **Multiplexing the address.** It sends the row part of the address, asserts RAS, then sends the column part on the same pins and asserts CAS.
- **Selecting the module.** The high-order address bits decide which module or rank holds the word, and the controller asserts that one's chip select, just as the decoder did in Figure 1.
- **Timing.** It waits the number of cycles each DRAM step needs before it issues the next one, and it signals the processor when the data are ready.
- **Refresh.** With asynchronous DRAM, the controller also starts the refresh cycles. SDRAM chips contain their own refresh counter, which supplies the row addresses, so the controller only issues a refresh command at regular intervals.

The data lines go straight between the processor side and the memory, as in Figure 2; the controller handles addresses and control signals only.

> [!DEEPER] Going deeper: where the controller lives today
>
> In older PCs the memory controller was a separate chip on the main board. Since the 2000s it has been integrated on the processor die, which removes a chip crossing from every miss to memory. A modern controller also reorders requests. A DRAM bank keeps its most recently opened row in a row buffer, so a request to the open row needs only a column access, while a request to another row must first close the open one. The controller therefore prefers requests that hit an open row, as long as no other request waits too long.

## Refresh overhead {#refresh-overhead}

A DRAM cell stores its bit as charge on a capacitor, and [the charge leaks away](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#dram-cell), so every row has to be read and rewritten within a fixed **refresh period**. While a row is being refreshed, the chip cannot serve reads or writes, and requests that arrive then must wait. The fraction of time lost is the **refresh overhead**:

$$
\begin{aligned}
\text{overhead} &= \frac{\text{rows} \times t_{\text{row}}}{T_{\text{refresh}}},
\end{aligned}
$$

where $t_{\text{row}}$ is the time to refresh one row and $T_{\text{refresh}}$ is the refresh period.

Hamacher's example uses a refresh period of 64 ms, a row refresh of 50 ns and 8192 rows to refresh. One full pass takes $8192 \times 0.050\ \mu\text{s} = 409.6\ \mu\text{s}$, about 0.41 ms, and the overhead is $0.41 / 64 = 0.0064$, under 1% of the time.

**Problem.** A DRAM chip has 16384 rows, a refresh period of 32 ms, and refreshing one row takes 60 ns. Find the refresh overhead, and how often one row must be refreshed if the refreshes are spread evenly over the period.

> [!SOLUTION] Show solution
>
> 1. Refreshing every row once takes
>
>    $$
>    \begin{aligned}
>    16384 \times 60\ \text{ns} &= 983\,040\ \text{ns}\\
>    &\approx 0.983\ \text{ms}.
>    \end{aligned}
>    $$
>
> 2. This happens once per 32 ms, so the overhead is
>
>    $$
>    \frac{0.983\ \text{ms}}{32\ \text{ms}} \approx 3.07\%.
>    $$
>
> 3. Spread evenly, one row is refreshed every
>
>    $$
>    \frac{32\ \text{ms}}{16384} \approx 1.95\ \mu\text{s}.
>    $$
>
> 4. The overhead is still small, but it is almost five times that of the textbook example, because there are twice as many rows, each takes a little longer, and the period is half as long.

The overhead grows with the number of rows and shrinks with the refresh period, so larger and denser chips pay more. Two ways of scheduling the work give the same overhead and different delays. **Burst refresh** refreshes all rows back to back, which here would block the chip for almost a millisecond at a time. **Distributed refresh** refreshes one row every 1.95 µs, so a request waits at most one row time of 60 ns. Main memories use distributed refresh.

> [!DEEPER] Going deeper: refresh in DDR4
>
> A DDR4 chip receives one refresh command every $64\ \text{ms} / 8192 = 7.8125\ \mu\text{s}$, and each command refreshes several rows in every bank. For an 8 Gbit chip a refresh command keeps the chip busy for 350 ns, so the overhead is $350 / 7812.5 \approx 4.5\%$. Above 85 °C cells leak faster, the interval halves to about 3.9 µs, and the overhead doubles to about 9%. Refresh cost is one reason DRAM makers keep looking for ways to refresh less often.

<Quiz id="q3" />

## SRAM or DRAM {#sram-vs-dram}

The two kinds of RAM from [semiconductor RAM](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#sram) fill different places in a computer, and the reasons follow from their cells.

| | SRAM | DRAM |
|:--|:--|:--|
| Cell | a latch of several transistors | one transistor and one capacitor |
| Speed | very fast | slower |
| Density | lower | higher |
| Cost per bit | higher | lower |
| Refresh | not needed | needed |
| Used for | small, very fast memories: caches | main memory |

Hamacher names four factors that decide the choice of memory chip for a design: cost, speed, power and size. SRAM wins on speed, DRAM on cost and size, and the hierarchy uses each where it fits.

## Read-only memory and flash {#rom-and-flash}

SRAM and DRAM are **volatile**: their contents vanish when the power goes off. When a computer is switched on, a small **bootstrap** program must already be in memory to load the operating system from disk, and embedded systems keep their whole program in memory that survives power loss. Memory of this kind is read in the normal way, but writing it is special or impossible, so it is called **read-only memory (ROM)**.

### The ROM family {#rom-family}

The [semiconductor RAM chapter](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#rom) describes the ROM cell, a transistor between a bit line and a point P whose connection to ground decides the bit, and the family built on it: mask **ROM**, whose connections the maker sets during manufacturing; **PROM** (programmable ROM), written once by burning fuses; **EPROM** (erasable PROM), whose cells trap charge and whose whole chip is erased by ultraviolet light; and **EEPROM** (electrically erasable PROM), erased and programmed electrically, inside the circuit and selectively, though it needs different voltages for erasing, writing and reading. EEPROM has replaced EPROM in most uses. The same chapter covers the [NAND and NOR organizations](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#nor-nand) of flash.

### Flash memory {#flash}

A flash cell is also a single transistor holding trapped charge, like an EEPROM cell, but the chip is organized in **blocks**. Reads and writes work on small units: a page of a few kilobytes in [NAND flash](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#nor-nand), a byte or word in NOR flash. A write (program) can only turn 1s into 0s, though, and erasing, which sets every bit back to 1, works only on a whole block. With 128 KB blocks, changing one byte in place therefore means reading out the block, erasing it and programming all $128 \times 1024 = 131\,072$ bytes back.

![Three strips of 16 cells, each cell 8 KB of a 128 KB flash block. In the first strip the block holds data and one cell is outlined because one of its bytes must change. In the second strip the whole block has been erased, so every bit is 1. In the third strip all 131 072 bytes have been programmed back, with the one changed byte highlighted. Reading needs no erase.](figures/flash-block.svg)

*Figure 3. Changing one byte of a flash block in place costs an erase and a rewrite of the whole block, while a read touches only the byte it needs.*

Giving up EEPROM's cell-by-cell erase makes the flash cell smaller. Flash therefore has higher density, lower cost per bit and lower power than EEPROM, which makes it the storage of battery-powered devices such as phones, cameras and music players.

Flash comes in two packages. **Flash cards** carry flash chips on a small card with a standard interface; cards that plug into a USB port are called memory keys. Hamacher estimates that a 32 GB card holds about 500 hours of MP3 music: at roughly 1 MB per minute, 32 GB is $32 \times 1024 = 32\,768$ minutes, about 546 hours. **Flash drives**, today called solid-state drives (SSDs), replace hard disks. They have no moving parts, so they answer much faster than a disk, use less power and are not disturbed by vibration. Their cost per bit is still higher than a disk's.

> [!DEEPER] Going deeper: how an SSD avoids rewriting whole blocks
>
> A NAND block holds many **pages**, and a programmed page cannot be written again until its whole block has been erased. A controller inside the drive, the flash translation layer, therefore does not rewrite data in place. It writes the new version of a page to an already erased page elsewhere, updates a table that maps logical pages to physical ones, and marks the old page as stale. Later, garbage collection copies the still-valid pages out of a mostly stale block and erases it. Each block survives only a limited number of erase cycles, a few thousand for common cells, so the controller also spreads the erases evenly over all blocks, which is called wear leveling. The extra copying means the drive writes more bytes than the host asked for, a ratio called write amplification.

> [!ARKITEK] Practice in Arkitek
> - [Flash: erase before write](arkitek:topic/mem-flash) replays a stream of page writes on five blocks of four pages, once written elsewhere and once rewritten in place, and shows how many erases each block collects.
> - [Why write elsewhere?](arkitek:exercise/m16-x-flash-why) asks why a flash translation layer does not overwrite a page where it stands.
> - [Write amplification](arkitek:exercise/m16-x-flash-amp) gives the page writes a host makes and the pages the device programs in all, and asks for the ratio.

<Quiz id="q4" />

## The hierarchy, once more {#hierarchy-recap}

The memories of this chapter take their places in the [memory hierarchy](/memory-and-io-around-the-processor#hierarchy). At the top are the processor's registers. Below them comes the primary cache, L1, then the secondary cache, L2, and in many computers a third level, L3. Then comes main memory, and at the bottom secondary storage: a magnetic disk or a flash drive. Going up, memories are faster and cost more per bit; going down, they are larger.

Caches are built from SRAM. L1 is always on the processor chip, and in current processors L2 and L3 are on the chip as well. Main memory is DRAM. For a processor running at 2 GHz or faster, Hamacher notes that a main-memory access can take up to 100 times as long as an L1 access.

The key idea of the whole hierarchy fits in one sentence: the instructions and data that are about to be used should be brought as close to the processor as possible. The cache is the part that does this between the processor and main memory. The typical sizes and latencies, [locality](/memory-and-io-around-the-processor#locality) and the [average access time](/memory-and-io-around-the-processor#hits-and-misses) were measured and derived in the earlier chapter; this chapter adds what happens inside the cache.

## The idea of a cache {#cache-idea}

The cache sits between the processor and main memory. Its purpose is to make the slow main memory appear to the processor almost as fast as the cache itself. That works because of **locality of reference**. An item used now is likely to be used again soon (temporal locality), and items near it are likely to be used soon (spatial locality).

To use spatial locality, a miss brings in more than the one word asked for. The cache copies a whole **block** of neighbouring words from main memory, a set of contiguous addresses also called a **cache line**. Two design questions follow at once:

- The cache holds only a few blocks at a time, while main memory holds very many. Where in the cache may a given memory block be placed, and how is it found again? The rule is the **mapping function**.
- When the cache is full and a new block must come in, which block leaves? The rule is the **replacement algorithm**, the subject of [replacement and write policies](/replacement-and-write-policies#choosing-a-victim).

**A loop over an array.** A C loop adds up `int arr[1000]`, reading `arr[0]` to `arr[999]` in order. An int is 4 bytes and a block is 64 bytes, so one block holds 16 ints. Suppose a main-memory access, and therefore a miss, takes 50 ns in all, a cache hit takes 1 ns, the cache starts empty and is large enough to keep all the blocks, and `arr` starts at the beginning of a block.

- **Without a cache**, each of the 1000 reads goes to main memory: $1000 \times 50 = 50\,000$ ns, or 50 µs.
- **With the cache**, the first read of each block misses and brings in the next 15 ints. The array takes 4000 bytes, which is $1000/16 = 62.5$ blocks, so the loop touches 63 blocks: 63 misses and 937 hits. The time is $63 \times 50 + 937 \times 1 = 4087$ ns, about 4.1 µs, about 12 times faster.

Spatial locality did all the work here: each int is read once, yet only one read in 16 goes to memory. Temporal locality shows when the array is used twice. If one loop first writes `arr[i] = i` and a second loop then sums the array, there are 2000 accesses. Assuming that a write miss also brings the block in (the usual policy, explained in [replacement and write policies](/replacement-and-write-policies#write-misses)), the first loop has the same 63 misses, and every access of the second loop hits, because all 63 blocks are still in the cache. The time is $63 \times 50 + 1937 \times 1 = 5087$ ns, against $2000 \times 50 = 100\,000$ ns without a cache.

The count of 63 assumed that `arr` starts on a block boundary. If it starts 60 bytes into a block, `arr[0]` is the only int of the array in its block, and the 4000 bytes straddle 64 blocks. The program below models the cache as a table that records which blocks are present, and counts both cases and the two-loop version:

```c title="sumcache.c"
#include <stdio.h>
#include <string.h>
#define BLOCK 64                     /* bytes per cache block */
static unsigned char present[256];   /* present[b] = 1: block b is cached */
static long hits, misses;

static void touch(unsigned long addr) {
    unsigned long b = addr / BLOCK;  /* the block that holds addr */
    if (present[b]) hits++;
    else { misses++; present[b] = 1; }   /* bring in the whole block */
}

static void run(const char *what, unsigned long start, int passes) {
    memset(present, 0, sizeof present); hits = misses = 0;
    for (int p = 0; p < passes; p++)
        for (int i = 0; i < 1000; i++)
            touch(start + 4 * i);    /* arr[i] is an int of 4 bytes */
    printf("%-20s %3ld misses %5ld hits %6ld ns\n", what, misses, hits,
           misses * 50 + hits * 1);  /* miss 50 ns in all, hit 1 ns */
}

int main(void) {
    printf("%-20s %6d ns\n", "no cache", 1000 * 50);
    run("one pass, start 0", 0, 1);
    run("one pass, start 60", 60, 1);
    run("two passes, start 0", 0, 2);
    return 0;
}
```

```text output-of="sumcache"
no cache              50000 ns
one pass, start 0     63 misses   937 hits   4087 ns
one pass, start 60    64 misses   936 hits   4136 ns
two passes, start 0   63 misses  1937 hits   5087 ns
```

The second pass of the two-pass run hits on every access and adds only 1000 ns, one nanosecond per access. Arkitek's cache can replay the first 400 reads of the loop: with `arr` at address 0x1000, a block boundary, every 16th read misses, 25 misses and 375 hits, and with a 1 ns cycle the average access takes 4.0625 cycles.

<ArkitekReplay input="verify/arkitek/sum-400.json" label="Replay the first 400 reads in Arkitek" />

Started at 0x103c instead, 60 bytes into a block, the same 400 reads straddle 26 blocks, and the second read already misses.

<ArkitekReplay input="verify/arkitek/sum-400-offset.json" label="Replay the misaligned array in Arkitek" />

> [!ARKITEK] Practice in Arkitek
> - [Loop interchange](arkitek:lesson/m17-interchange) sums the same matrix by columns and by rows and counts the misses of each order.
> - [A stride of one block](arkitek:exercise/m16-x-loc-stride) asks what share of the fetched bytes a loop that reads one word per block really uses.

<Quiz id="q5" />

## Read hits, read misses and load-through {#hits-and-misses}

The processor does not know that a cache exists. It issues ordinary read and write requests with ordinary memory addresses, and the **cache control circuitry** decides whether the requested word is currently in the cache.

- **Read hit.** The word is in the cache. It is read from the cache, and main memory takes no part in the access.
- **Read miss.** The word is not in the cache. The whole block that contains it is copied from main memory into the cache, and then the word is delivered to the processor.

To tell a real block from leftover bits, every block position in the cache has a **valid bit**. At power-on the cache is empty and all valid bits are 0, so every first access misses; a block's valid bit becomes 1 when the block is loaded. The valid bit and its other uses are treated in [replacement and write policies](/replacement-and-write-policies#block-bits).

A read miss can be shortened. Instead of waiting until the whole block is in the cache, the cache can pass the requested word on to the processor the moment it arrives from memory. This is called **load-through** or **early restart**. The processor waits less, at the cost of more complex control circuitry.

**Problem.** A block has 16 words. On a miss, main memory delivers word 0 of the block 10 cycles after the miss is detected and one further word in each following cycle, in order. A cache access takes 1 cycle. The processor asked for word 5. When does it get the word without load-through and with it? What is the average over all 16 word positions with load-through?

> [!SOLUTION] Show solution
>
> 1. Word $k$ arrives in cycle $10 + k$, so the last word, word 15, arrives in cycle 25.
>
> 2. Without load-through, the processor waits for the whole block and then reads the cache once:
>
>    $$
>    25 + 1 = 26 \text{ cycles}.
>    $$
>
> 3. With load-through, word 5 goes to the processor as it arrives, in cycle $10 + 5 = 15$.
>
> 4. If every word is equally likely to be the one requested, the average with load-through is
>
>    $$
>    \begin{aligned}
>    \frac{1}{16}\sum_{k=0}^{15} (10 + k) &= 10 + 7.5\\
>    &= 17.5 \text{ cycles},
>    \end{aligned}
>    $$
>
>    which saves 8.5 cycles on every miss compared with 26 cycles.

![A time axis from cycle 0 to 26. The 16 words of the block arrive one per cycle, word 0 in cycle 10 and word 15 in cycle 25; word 5, the one the processor asked for, arrives in cycle 15 and is highlighted. Without load-through, the processor gets word 5 at cycle 26, after the whole block is in the cache and one cache access. With load-through, it gets word 5 at cycle 15, as soon as the word arrives.](figures/load-through.svg)

*Figure 4. A read miss for word 5 of a 16-word block. Load-through hands the word over as soon as it arrives.*

A further step, asking memory for the requested word first and the rest of the block afterwards, makes every miss as short as the word-0 case; it is described in [critical word first and early restart](/advanced-cache-optimizations#critical-word-first). Writes raise their own questions: whether a write goes to main memory at once (write-through) or only when the block leaves the cache (write-back), and what a write miss does. They are the subject of [replacement and write policies](/replacement-and-write-policies#write-hits). This chapter treats reads.

**Separate caches for instructions and data.** In a pipeline, the fetch of one instruction and the load or store of another may need memory in the same cycle. With a single memory port one of them must stall, the [structural hazard](/delving-deeper-into-the-mips-pipeline#structural) of the pipelining chapters. Many processors therefore have a separate instruction cache and data cache at level 1, the [modified Harvard arrangement](/introduction-to-computer-organization-and-architecture#modified-harvard). Lower levels usually hold instructions and data together.

> [!REALRUN] On a real machine
> The C library on Linux can report the caches of the core a program runs on. On one performance core of an Intel Core i9-13900K the program below prints the first block of output, and pinned to one of the chip's efficiency cores it prints the second:
>
> ```text
> L1 instruction      32768 bytes, block 64 bytes
> L1 data             49152 bytes, block 64 bytes
> L2                2097152 bytes, block 64 bytes
> L3               37748736 bytes, block 64 bytes
> ```
>
> ```text
> L1 instruction      65536 bytes, block 64 bytes
> L1 data             32768 bytes, block 64 bytes
> L2                4194304 bytes, block 64 bytes
> L3               37748736 bytes, block 64 bytes
> ```
>
> Both kinds of core have split L1 caches, 32 KB of instructions and 48 KB of data on the performance core, 64 KB and 32 KB on the efficiency core. Every level uses 64-byte blocks. The 36 MB L3 is one cache shared by all cores, so it reports the same size on both; the efficiency core's 4 MB L2 is shared by a cluster of four such cores.
>
> ```c title="cacheinfo.c"
> #define _GNU_SOURCE              /* the cache queries are a glibc extension */
> #include <stdio.h>
> #include <unistd.h>
>
> int main(void) {
>     struct { const char *name; int size, line; } c[] = {
>         {"L1 instruction", _SC_LEVEL1_ICACHE_SIZE, _SC_LEVEL1_ICACHE_LINESIZE},
>         {"L1 data", _SC_LEVEL1_DCACHE_SIZE, _SC_LEVEL1_DCACHE_LINESIZE},
>         {"L2", _SC_LEVEL2_CACHE_SIZE, _SC_LEVEL2_CACHE_LINESIZE},
>         {"L3", _SC_LEVEL3_CACHE_SIZE, _SC_LEVEL3_CACHE_LINESIZE},
>     };
>     for (int i = 0; i < 4; i++)
>         printf("%-15s %9ld bytes, block %ld bytes\n", c[i].name,
>                sysconf(c[i].size), sysconf(c[i].line));
>     return 0;
> }
> ```

> [!DEEPER] Going deeper: split caches and code that writes code
>
> With split caches, a store goes to the data cache, while instruction fetches read the instruction cache. A program that writes instructions and then runs them, as a just-in-time compiler or a program loader does, could therefore fetch stale instructions. RISC-V provides the `fence.i` instruction for this case: after it, instruction fetches see every store the same hart made before it. MIPS32 offers `synci`, which brings the instruction cache up to date for one block of addresses. x86 processors keep the instruction cache consistent with stores in hardware, so programs there need no such instruction.

> [!ARKITEK] Practice in Arkitek
> - [Hits, misses and the miss penalty](arkitek:lesson/m16-hitmiss) runs a short address trace against a small cache, marks each access as a hit or a miss, and adds up the cycles to an average.
> - [A far memory](arkitek:exercise/m16-x-amat-penalty) gives a hit time, a miss rate and a far-away memory and asks for the average access time.

<Quiz id="q6" />

<Quiz id="q7" />

## Where may a block go? {#mapping-question}

Hamacher introduces mapping functions with a small cache, which the next chapter uses as its running example. The cache has 128 blocks of 16 words each, so it holds $128 \times 16 = 2048$ words. Main memory is addressed with 16-bit addresses, which gives $2^{16} = 65\,536$ words, or 64K words. To keep the example simple, the textbook lets consecutive addresses refer to consecutive words, so in this example every address names a whole word.

Seen in blocks of 16 words, main memory has $65\,536 / 16 = 4096$ blocks. Block $j$ holds the words with addresses $16j$ to $16j + 15$, so for a word address $A$

$$
\begin{aligned}
j &= \lfloor A / 16 \rfloor,\\
\text{word in block} &= A \bmod 16.
\end{aligned}
$$

Because 16 is a power of 2, this is again a shift and a mask: the low 4 bits of the address pick the word inside the block, and the upper 12 bits are the block number. Address 0x1234, for example, is word 4 of block 0x123, which is block 291.

Now 4096 memory blocks compete for 128 places in the cache, 32 blocks for every place. When block $j$ is loaded, where may it go, and how will the cache find it again on the next access? There are three answers. **Direct mapping** allows exactly one place for each block, **associative mapping** allows any place, and **set-associative mapping** allows any place within one small group. Each answer divides the address into fields in its own way and needs a different number of tag comparisons per access. The next chapter, [cache mapping](/cache-mapping), works out all three on this cache, starting with [direct mapping](/cache-mapping#direct-mapping), and traces addresses through each of them.

<Quiz id="q8" />

## Sources {#sources}

- The memory organizations of Figure 1, the module and refresh examples from the textbook, the ROM cell, the flash discussion and the 128-block cache follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, chapter 8, from the sections on large memories through the first sections on caches.
- The DDR4 refresh interval and refresh times are those of the JEDEC DDR4 SDRAM standard, JESD79-4.
