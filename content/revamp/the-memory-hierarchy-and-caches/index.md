---
title: "The Memory Hierarchy, Caches and Hard Drives"
slug: "the-memory-hierarchy-and-caches"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why a computer keeps its data in layers, from a few tiny fast registers to huge slow drives, how a cache guesses what the processor will need next, and how a spinning hard drive stores bits as magnets."
tags: [how-computers-work, memory-hierarchy, cache, locality, cache-line, hit-rate, cache-coherence, hard-drive]
series: "how-computers-work"
series_order: 12
teaches: [hcw-memory-hierarchy, hcw-speed-size-cost-trade-off, hcw-cache, hcw-locality-of-reference, hcw-cache-line, hcw-cache-hit-and-miss, hcw-average-access-time, hcw-cache-levels, hcw-cache-coherence, hcw-hard-drive, hcw-tracks-sectors-cylinders, hcw-disk-access-time, hcw-non-volatile-memory]
mentions: [sram, dram, ssd, mesi-protocol, false-sharing, operating-system]
prerequisites: [registers-addresses-and-ram]
merged_from: []
---

The previous chapter built RAM: a long row of numbered boxes, each holding one byte, any of which the processor can reach in the same short time. A phone or laptop also has a second kind of memory, the storage that keeps your photos and apps while the power is off: either a hard drive, which stores bits on spinning magnetic discs, or an SSD (solid-state drive), which stores them in flash memory chips with no moving parts and is the subject of the next chapter. On top of that, the processor carries several small memories of its own, called caches. This chapter explains why a computer needs so many kinds of memory, how the caches decide what to keep, and what happens inside a hard drive, the slowest and largest layer of all.

## Why one kind of memory is not enough {#trade-off}

A designer would love a single memory that is as fast as the processor, big enough for every photo and app, cheap, and able to keep its contents without power. No such memory exists, and the reason is physical.

The fastest memory is built from flip-flops, the one-bit circuits that make up [registers](/registers-addresses-and-ram). A flip-flop answers almost instantly, but it needs several transistors for every bit it stores. More transistors per bit means more chip area per bit, more power drawn and more heat to remove. Cheaper memories pack bits far more tightly. The main memory of a phone stores each bit as a tiny electric charge guarded by a single transistor, and a hard drive stores each bit as a microscopic patch of magnetic coating. Those dense memories hold a great deal for little money, but they take much longer to answer.

So the rule is simple: memory can be fast, or it can be big and cheap. A computer that needs billions of bytes cannot build all of them out of flip-flops. A processor chip carrying billions of extra flip-flops would be enormous, it would run hot, it would cost a fortune, and a large chip is also more likely to contain a manufacturing flaw that ruins it. Size slows memory down as well, because a signal needs time to travel across a large circuit.

Better technology has moved the numbers over the decades, and every new kind of memory still lands somewhere on the same scale, from small and fast to large and slow. Computer designers respond with an engineering compromise that combines several kinds of memory.

## The memory hierarchy {#hierarchy}

> [!DEFINITION] Memory hierarchy
> The arrangement of a computer's memories in layers ordered by speed and size. The smallest and fastest layer sits right next to the processor, and each layer further away is larger, cheaper per byte and slower.

![A pyramid of five layers. From the narrow top: registers, cache (L1, L2, L3), RAM, SSD and hard drive at the wide base. Each layer is labelled with its typical time to answer, from under 1 nanosecond for registers to 5 to 10 milliseconds for a hard drive. An arrow on the left points up, marked faster and costlier per byte; an arrow on the right points down, marked bigger and cheaper.](figures/pyramid.svg)

*Figure 1. The memory hierarchy as a pyramid: each layer down is wider (it holds more) and slower to answer.*

The times in the figure are tiny, so it helps to name the units first.

> [!DEFINITION] Millisecond, microsecond, nanosecond
> A millisecond (ms) is a thousandth of a second, a microsecond (µs) is a millionth of a second, and a nanosecond (ns) is a billionth of a second. A nanosecond is so short that light, the fastest thing there is, travels only about 30 cm in one.

A kitchen makes a good picture of the hierarchy. A cook holds the one or two things being worked on right now in their hands: those are the registers. The counter in front of them holds the ingredients for today's dish and can be reached without taking a step; that is the first cache, called L1. The shelves above the counter hold more, a short reach away; those are the larger caches, L2 and L3. The pantry down the hall is RAM: it holds everything the household uses this week, but each trip takes a while. Storage is the supermarket across town, which has everything, at the cost of a long trip. A good cook keeps the counter stocked with what the recipe needs next, so that the trips down the hall and across town are rare. A computer does the same.

The table gives typical sizes and times for a phone or laptop today. The exact figures vary from model to model, but the shape of the table does not.

| Level | Typical size | Time | Kept without power? |
|---|---|---|---|
| Registers | a few hundred bytes | under 1 ns | No |
| L1 cache | 32-128 KB | about 1 ns | No |
| L2 cache | 256 KB to 1 MB | about 4 ns | No |
| L3 cache | 4-64 MB | about 10 ns | No |
| RAM | 4-64 GB | 50-100 ns | No |
| SSD | 128 GB to 4 TB | 25-100 µs | Yes |
| Hard drive | 500 GB to 20+ TB | 5-10 ms | Yes |

Everything above the SSD is [volatile](/registers-addresses-and-ram): it forgets when the power goes. That is why an unsaved document vanishes when a laptop's battery dies, while the photos stored on its drive survive.

The gaps between the layers are huge. RAM is 50 to 100 times slower than the L1 cache. Measured against RAM at 100 ns, an SSD is 250 to 1,000 times slower again, and a hard drive at 10 ms is about 100,000 times slower than RAM.

Numbers this small are hard to feel. Stretch time so that every nanosecond lasts one full second, and the hierarchy looks like this:

| Level | Real time | If 1 ns took 1 s |
|---|---|---|
| L1 cache | 1 ns | 1 second |
| L2 cache | 4 ns | 4 seconds |
| L3 cache | 10 ns | 10 seconds |
| RAM | 100 ns | 100 seconds, under two minutes |
| SSD | 100 µs | about 28 hours, more than a day |
| Hard drive | 10 ms | about 116 days, almost four months |

On this scale, fetching a value from the L1 cache is like picking up a spoon from the counter, a trip to RAM is a walk down the hall, and a read from a hard drive is an expedition lasting months. Every design trick in the rest of this chapter exists to make the long trips rare.

<Quiz id="q1" />

## Caches and the habit of locality {#locality}

A cache works because programs are predictable in one particular way.

> [!DEFINITION] Cache
> A small, fast memory between the registers and RAM that holds copies of data the processor used recently. Real processors have several levels of cache, named L1, L2 and L3.

The cache works automatically. A program never asks for it, and a programmer does not need to know it is there. Every time the processor reads something from RAM, the cache keeps a copy, betting that the same data, or data close to it, will be wanted again soon. When the bet wins, the next read takes about 1 ns instead of a long wait for RAM.

> [!DEFINITION] Locality of reference
> The habit of programs to use the same data, and data stored close together, many times within a short stretch of time. It comes in two kinds.
>
> - **Temporal locality** (locality in time): a program that has just used some data tends to use the same data again shortly afterwards.
> - **Spatial locality** (locality in space): a program that has just used one address tends to need the addresses around it next.

Programs show locality because of how they are written. A program that adds up a list of numbers keeps a running total and a counter that says which item comes next. Both are used on every single step of the loop, which is temporal locality. The items of the list sit one after another in memory, so after item 5 comes item 6 at the next address, which is spatial locality. A photo editor that brightens an image walks along each row of pixels, and the pixels of a row are stored side by side, which is spatial locality again.

Locality is what makes a small cache worth having. If a program jumped to a completely random address on every step, the data it wanted would almost never be in the cache, and the cache would only add a small delay to every read. Real programs rarely behave that way, which is why caches work as well as they do.

<Quiz id="q2" />

## Cache lines: fetching a whole block {#lines}

When the processor asks for one byte that the cache does not have, the cache fetches more than that byte.

> [!DEFINITION] Cache line
> The block of memory that moves between RAM and the cache in one go. A cache line is typically 64 bytes; this chapter uses 64 bytes throughout, and a few processors use larger lines.

The reason is that a trip to RAM has a large fixed cost. Most of the wait goes into starting the read: finding the right row inside the memory chip and getting the first byte moving. Once the data is flowing, the next bytes follow very quickly. Fetching 64 bytes therefore takes about as long as fetching one. It is like ordering from a shop across town: the delivery trip is the slow part, so it makes sense to bring a full box instead of a single item. The extra bytes are a free bet on spatial locality.

Memory is divided into lines of 64 bytes, one after another from address 0. Line 0 holds addresses 0 to 63, line 1 holds addresses 64 to 127, line 2 holds addresses 128 to 191, and so on. In general, line number $k$ starts at address $64 \times k$ and ends at address $64 \times k + 63$.

To find the line of an address, divide the address by 64. The whole-number answer is the line number, and the remainder says how far into the line the byte sits. Take address 200:

$$200 \div 64 = 3 \text{ remainder } 8.$$

Address 200 therefore sits at position 8 inside line 3, the line that runs from 192 to 255. When the processor reads address 200 and misses, all 64 bytes from 192 to 255 come into the cache together. If the next read is address 201, it is already there and takes about 1 ns instead of a full trip to RAM.

![A strip of memory addresses from 0 to 255, divided into four blocks of 64 bytes labelled line 0 (0 to 63), line 1 (64 to 127), line 2 (128 to 191) and line 3 (192 to 255). Address 200 is marked inside line 3, and a bracket shows that the whole of line 3 is copied into the cache when 200 is read.](figures/cache-lines.svg)

*Figure 2. Memory cut into 64-byte lines. Reading address 200 brings the whole of line 3, addresses 192 to 255, into the cache.*

<Quiz id="q3" />

## Hits, misses and the hit rate {#hits}

Every read the processor makes ends in one of two ways.

> [!DEFINITION] Cache hit, cache miss and hit rate
> A **hit** means the data is already in the cache, so the processor gets it quickly. A **miss** means it is not there, so the request goes on to the next, slower level, and the line that comes back is copied into the cache for next time. The **hit rate** is the fraction of all reads that are hits:
>
> $$\text{hit rate} = \frac{\text{hits}}{\text{total reads}}.$$

For the examples in this chapter, a hit in the L1 cache takes 1 ns and a miss costs 80 ns in all, a typical trip to RAM. Follow a cache that starts empty while the processor reads six addresses in turn:

| Step | Address | Line | Result | Cache holds | Reason |
|---|---|---|---|---|---|
| 1 | 200 | 3 | miss | 3 | empty |
| 2 | 201 | 3 | hit | 3 | spatial |
| 3 | 202 | 3 | hit | 3 | spatial |
| 4 | 100 | 1 | miss | 3, 1 | new line |
| 5 | 101 | 1 | hit | 3, 1 | spatial |
| 6 | 200 | 3 | hit | 3, 1 | temporal |

Two misses and four hits. Step 1 misses because the cache starts empty, and step 4 misses because address 100 lies in line 1, which covers 64 to 127 and has not been fetched yet. Steps 2, 3 and 5 hit because of spatial locality: their bytes arrived with the line fetched one step earlier. Step 6 hits because of temporal locality: the same address was used a moment ago and its line is still in the cache.

Six reads is a very short run. Over millions of reads, well-written programs reach hit rates of 95% or more, which means 19 out of every 20 reads are hits and only 1 in 20 has to wait for RAM. The average time for one read is each kind of read's time, weighted by how often it happens:

$$
\begin{aligned}
\text{average} &= 0.95 \times 1 + 0.05 \times 80 \\
&= 0.95 + 4 = 4.95 \text{ ns}.
\end{aligned}
$$

About 5 ns per read on average, which is about 16 times faster than going to RAM at 80 ns every time. The cache holds only a sliver of what RAM holds, yet it makes memory look almost as fast as the cache itself.

The misses dominate that average. The slow 5% of reads contribute 4 ns, while the fast 95% contribute less than 1 ns. Small changes in the hit rate therefore matter a great deal:

| Hit rate | Average time per read |
|---|---|
| 99% | 1.79 ns |
| 95% | 4.95 ns |
| 90% | 8.90 ns |
| 80% | 16.80 ns |
| 50% | 40.50 ns |

Falling from 99% to 90% hits looks like a small slip, yet it makes the average read about 5 times slower. Programmers who care about speed arrange their data so that the processor walks through memory in order, keeping the hit rate high.

A practice trace: a cache with 64-byte lines starts empty, and the processor reads the addresses 120, 127, 128, 60, 130 and 121 in that order. Mark each read as a hit or a miss and count both. Two of the addresses are next-door neighbours, yet one of them misses: find out why.

> [!SOLUTION] Show solution
> 1. Find each address's line by dividing by 64: 120 is in line 1, 127 in line 1, 128 in line 2, 60 in line 0, 130 in line 2 and 121 in line 1.
> 2. Address 120: the cache is empty, so it is a miss, and line 1 (64 to 127) is fetched.
> 3. Address 127: line 1 is in the cache, so it is a hit.
> 4. Address 128: line 2 (128 to 191) has not been fetched, so it is a miss. Addresses 127 and 128 are neighbours, but 127 is the last byte of line 1 and 128 is the first byte of line 2.
> 5. Address 60: line 0 has not been fetched, so it is a miss.
> 6. Address 130: line 2 arrived at step 4, so it is a hit. Address 121: line 1 is still there, so it is a hit.
>
> The run has 3 misses and 3 hits. Spatial locality only helps inside a line: a neighbour across a line boundary costs a fetch of its own.

<Quiz id="q4" />

## Three levels of cache {#levels}

A single cache faces the same trade-off as memory itself: a bigger cache would catch more reads, but it would also be slower. So processors build a small hierarchy of caches inside the chip.

Today's processors contain several cores. A core is a complete processing unit with its own registers and arithmetic circuits, so a chip with four cores can run four programs at once. The cache levels are arranged around the cores like this:

- **L1** sits closest to the core. It typically holds 32-128 KB per core and answers in about 1 ns. Each core has its own L1, usually split in two: one part for the program's instructions and one for its data.
- **L2** is larger, typically 256 KB to 1 MB per core, and answers in about 4 ns. It usually belongs to one core.
- **L3** is the largest, typically 4-64 MB, and answers in about 10 ns. It is shared by all the cores on the chip.

![Two cores side by side, core A and core B. Under each core sits its own L1 cache (32 to 128 KB) and its own L2 cache (256 KB to 1 MB). Both L2 caches connect down to one shared L3 cache (4 to 64 MB), which connects down to RAM (4 to 64 GB). Numbered arrows on core A's side show the search order: 1 L1, 2 L2, 3 L3, 4 RAM.](figures/cache-levels.svg)

*Figure 3. Each core has a private L1 and L2; all cores share one L3, and RAM sits below them all. A read searches downwards until it finds the data.*

When a core needs a byte, it looks in its L1 first. If L1 misses, it asks L2; if L2 misses, it asks L3; only when L3 also misses does the request go out to RAM. Usually each level that missed keeps a copy of the line as it passes back up, so the next read of that line stops higher up.

> [!DEEPER] Going deeper
> A second level of cache improves the average even when L1 alone is already good. Keep the L1 hit rate of 95% at 1 ns. Suppose that of the reads L1 misses, L2 finds 60% at 4 ns in all, and the other 40% go to RAM at 80 ns in all. A read that misses L1 then costs on average $0.6 \times 4 + 0.4 \times 80 = 34.4$ ns instead of 80 ns, and the average over all reads becomes
>
> $$0.95 \times 1 + 0.05 \times 34.4 = 2.67 \text{ ns},$$
>
> compared with 4.95 ns with L1 alone. The same reasoning repeats for every level added, which is why three levels are now standard.

<Quiz id="q5" />

## Keeping copies in agreement {#coherence}

Private caches raise a problem as soon as two cores work on the same data. Each core holds its own copy, and a copy can go out of date.

Suppose memory address 1000 holds the number 42, and both core A and core B have read it, so each has a copy of its line in its own L1. Then core A writes 99 to address 1000. The new value goes into core A's cache, but core B's cache still holds 42. If core B now reads address 1000, its L1 reports a hit and hands back 42, a value that is no longer true. Nothing crashes; the program simply computes with a wrong number. Two cooks with their own copy of the recipe card face the same problem: when one changes the amount of salt, the other's card is suddenly wrong.

> [!DEFINITION] Cache coherence
> The guarantee that all cores see one consistent memory, even though each keeps private copies in its own caches.

The usual way to keep caches coherent is invalidation.

> [!DEFINITION] Invalidation
> When a core writes to a line, it sends a message telling every other cache that holds a copy of that line to throw its copy away.

With invalidation the story changes. When core A writes 99, core B's copy of the line is discarded. The next time core B reads address 1000, its L1 misses, and the request fetches the fresh line, which now holds 99, from L3, from RAM or, on many processors, straight from core A's cache. The miss costs some time, but core B reads the correct value.

The last two columns of the table show what core B reads without and with invalidation.

| Step | Event | Without | With |
|---|---|---|---|
| 1 | A and B read 1000 | 42 | 42 |
| 2 | A writes 99 to 1000 | | |
| 3 | B reads 1000 again | 42 (stale) | 99 |

Coherence has a price. The invalidation messages and the extra misses take time and use the connections between the cores. If several cores keep writing to the same data, its line is fetched and thrown away again and again, and a program split across many cores can end up running slower than on one. The fastest parallel programs give each core its own private data to work on, and combine the results only at the end.

> [!DEEPER] Going deeper
> Coherence works on whole lines: two variables that happen to share one 64-byte line behave as if they were shared, even when each core only touches its own variable: every write by one core invalidates the line in the other. This slowdown is called false sharing, and programmers avoid it by placing data written by different cores in different lines. Real processors keep track of each cached line's state with a protocol; the best known, MESI, gives every line one of four states (modified, exclusive, shared or invalid).

<Quiz id="q6" />

## Inside a hard drive {#hdd}

At the bottom of the hierarchy is storage. Phones and most laptops now use SSDs, the subject of the next chapter, but hard drives still hold much of the world's data, because they store it more cheaply per byte than SSDs.

> [!DEFINITION] Hard disk drive (HDD)
> A storage device that keeps data on spinning metal or glass discs, called platters, coated with a thin magnetic layer. A read/write head on a moving arm reads and changes the magnetism as the platter turns beneath it.

A hard drive stores bits as magnetism. The coating on a platter is divided into millions of tiny regions, each a microscopic magnet that can point one way or the other. One direction stands for 1 and the opposite direction for 0. To write, the head acts as a small electromagnet and flips a region to the direction it needs. To read, the head senses which way each region points as it passes underneath.

![Left: a top view of a platter with a centre spindle, three concentric tracks, lines dividing the platter into wedges, one highlighted sector on the outer track, and an arm reaching from the corner with the head at its tip over the outer track. A curved arrow shows the direction of spin. Right: a zoom on eight magnetic regions along a track, drawn as arrows pointing up or down, read as the bits 1 0 1 1 0 1 0 0.](figures/hard-drive.svg)

*Figure 4. A platter seen from above, with tracks, sectors and the head on its arm. The zoom shows one byte stored as eight tiny magnets.*

The head never touches the platter. It flies on a thin cushion of air (or helium, in some large drives) a few nanometres above the surface, far thinner than a human hair or a speck of dust. This is why a sharp knock while a hard drive is running is dangerous: if the head strikes the spinning surface, it can scrape the coating off and destroy the data there. Desktop and laptop drives commonly spin their platters at 5,400 or 7,200 revolutions per minute (RPM).

The surface is organised so that every piece of data has a place.

> [!DEFINITION] Track, sector and cylinder
> A **track** is one ring on the platter's surface; a modern platter has hundreds of thousands of them, one inside the other. Each track is cut into **sectors**, the smallest pieces the drive reads or writes, typically 512 or 4,096 bytes. A drive with several platters stacked on one spindle has a head for each surface, carried on arms that move together; the tracks at the same position on every surface form a **cylinder**, which the drive can read without moving the arm.

Because the drive always reads or writes whole sectors, changing a single byte means reading its sector, changing the byte and writing the whole sector back.

> [!DEFINITION] Non-volatile memory
> Memory that keeps its data without power. Hard drives, SSDs and the flash memory in phones and memory cards are non-volatile.

A hard drive is non-volatile for the same reason a fridge magnet stays magnetic overnight: once a region is magnetised, it stays that way without any power, for years.

## Reading from a hard drive: seek, spin, transfer {#hdd-timing}

Every read from a hard drive goes through three steps, and the first two are slow because they involve moving parts.

1. **Seek.** The arm swings the head to the right track. This takes a few milliseconds.
2. **Rotational wait.** The head waits for the wanted sector to come round underneath it.
3. **Transfer.** The sector passes under the head and its bits are read.

The rotational wait follows from the spin speed. A drive turning at 7,200 RPM makes $7200 \div 60 = 120$ turns every second, so one turn takes

$$1000 \div 120 = 8.33 \text{ ms}.$$

Sometimes the sector arrives just as the head gets there, and sometimes it has just gone past and needs almost a full turn to come back. On average the wait is half a turn, about 4.17 ms.

The transfer is quick by comparison. Suppose a track holds 500 sectors. One sector then passes under the head in $8.33 \div 500$ ms, about 0.017 ms, a tiny part of the total. A seek of 4 ms plus the average wait of 4.17 ms comes to about 8.17 ms before the data even starts to flow. In general seek and rotation together come to about 5-10 ms, and they, not the transfer, decide how fast a hard drive feels.

In the processor's terms that wait is enormous. A processor whose clock ticks 3 billion times a second could take 30 million steps in 10 ms. A computer therefore does not simply sit and wait for a hard drive: the operating system, the subject of a later chapter, sets another program running while the head moves and the platter turns. The other approach is to remove the moving parts altogether, which is what an SSD does.

<Quiz id="q7" />

<Quiz id="q8" />

## Going further {#going-further}

The next chapter, [SSDs, file systems and where your data lives](/ssds-file-systems-and-the-data-journey), replaces the spinning platter with flash memory and shows how a file system turns a drive full of sectors into named files and folders. The toy cache in this chapter could keep any line anywhere; real caches restrict where each line may sit, and the computer organization chapters on [memory systems and cache basics](/memory-systems-and-cache-basics) and [cache mapping](/cache-mapping) work through how an address is split to find its place. How an operating system orders a queue of hard-drive requests to cut down on seeking is the topic of the operating systems chapter on [storage](/storage).
