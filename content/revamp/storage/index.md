---
title: "Mass Storage Structure and Disk Scheduling"
slug: "storage"
date: "2024-03-23T05:25:02.630Z"
updated: "2026-12-13"
description: "Where the milliseconds of a disk read go, how the operating system names a place on a drive, why a solid-state drive writes more than it is asked to, and how FCFS, SSTF, SCAN, C-SCAN, LOOK and C-LOOK order the requests waiting for one disk."
tags: [operating-systems, storage, hard-disk, ssd, flash, disk-scheduling, sstf, scan, c-scan, look, c-look]
series: "Operating Systems"
series_order: 40
teaches: [hdd-geometry, seek-rotation-transfer, lba-mapping, ssd-basics, fcfs-disk, sstf, scan, c-scan, look, c-look, disk-bandwidth]
mentions: [zoned-recording, chs-addressing, nand-flash, flash-translation-layer, garbage-collection, over-provisioning, wear-leveling, write-amplification, smart-log, nvme, pcie, sata, tmpfs, page-cache, o-direct, starvation, sjf, deadline-io-scheduler, command-queuing, trim]
prerequisites: [process-scheduling, priority-and-round-robin-scheduling, demand-paging-and-copy-on-write]
merged_from: [storage]
---

Main memory loses its contents when the power goes, so programs and files live on **secondary storage**, a hard disk drive (HDD) or a nonvolatile memory (NVM) device such as a solid-state drive (SSD), and are copied into memory when they are used. The CPU reads only registers and main memory directly; the operating system moves data between memory and the drives in blocks.

The second half of this chapter is disk scheduling. When many requests wait for one disk, the order in which the operating system sends them decides how far the disk arm travels.

**Prerequisites:** [CPU scheduling basics](/process-scheduling) for shortest-job-first, which disk scheduling borrows, [starvation and aging](/priority-and-round-robin-scheduling#starvation-aging), and [demand paging](/demand-paging-and-copy-on-write#effective-access-time) for why a page fault waits on a drive.

## Inside a hard disk {#hdd-geometry}

A hard disk stores bits magnetically on **platters**, flat circular disks of aluminium or glass coated with magnetic material on both sides. All platters sit on one **spindle** and spin together at a constant speed. Each surface has its own **read-write head**, which flies just above the surface on a thin cushion of air (helium in many large drives). The heads are mounted on one **disk arm**, so they all move together.

Each surface is divided into concentric rings called **tracks**, and each track into **sectors**. A sector is the smallest unit the drive reads or writes: 512 bytes on older drives and 4096 bytes on newer ones. When the arm stops at one position, every head is over the track at the same radius on its own surface. That set of tracks is a **cylinder**, and a whole cylinder can be read without moving the arm.

![Left, a side view: three platters on a spindle, a read-write head above and below each platter, all six heads on arms joined to one actuator, and a dashed vertical line through the same track on every surface, which is a cylinder. Right, a top view of one platter with concentric tracks; one track is drawn as a blue ring and a short red arc on it is one sector.](figures/hdd.svg)

*Figure 1. A hard disk from the side and from above. The dashed line marks one cylinder.*

A **block** is the unit that the operating system or a file system transfers, often several sectors: a 4 KiB block covers eight 512-byte sectors. If a head touches the spinning surface, the **head crash** scrapes off the magnetic layer under it, and the data there is gone for good.

## Where the time goes: seek, rotation and transfer {#access-time}

Common drives spin at 5400, 7200, 10,000 or 15,000 revolutions per minute (rpm). A read spends its time in three parts.

1. **Seek time.** The arm moves the heads to the right cylinder. This takes milliseconds.
2. **Rotational latency.** The head waits for the wanted sector to rotate under it.
3. **Transfer time.** The sector passes under the head and its bits are read.

Seek time plus rotational latency is the **positioning time**, also called the **random-access time**. Once the head is in place, data flows at the drive's **transfer rate**.

$$
t_{\text{access}} = t_{\text{seek}} + t_{\text{rot}} + t_{\text{xfer}}
$$

A minute has 60,000 ms, so one revolution takes $60000/\text{rpm}$ milliseconds. When a request arrives, its sector can be anywhere from zero to one full revolution away, every position equally likely, so the average wait is half a revolution:

$$
t_{\text{rot}} = \frac{1}{2} \cdot \frac{60000}{\text{rpm}}\ \text{ms}.
$$

| rpm | one revolution | average latency |
|--:|--:|--:|
| 5400 | 11.11 ms | 5.56 ms |
| 7200 | 8.33 ms | 4.17 ms |
| 10,000 | 6.00 ms | 3.00 ms |
| 15,000 | 4.00 ms | 2.00 ms |

Transfer time comes from the revolution too. If a track holds $S$ sectors and a request reads $n$ consecutive sectors of it, the head needs $n/S$ of a revolution:

$$
t_{\text{xfer}} = \frac{n}{S} \cdot \frac{60000}{\text{rpm}}\ \text{ms}.
$$

Real drives add a small controller overhead, which the examples leave out. Seek time grows with the distance the arm travels, though not in proportion: even a short seek must accelerate the arm, stop it and let the head settle on the track. Data sheets quote an average over random requests.

**Problem.** A disk spins at 12,000 rpm and has an average seek time of 6 ms. Its outer tracks hold 2048 sectors of 512 bytes. The operating system reads 256 consecutive sectors from one outer track, starting at a random place. What is the average access time, and what fraction of the drive's full transfer rate does the program get? Rates use MB for $10^6$ bytes.

> [!SOLUTION] Show solution
>
> 1. One revolution takes $60000 / 12000 = 5$ ms, so the average latency is half of that, 2.5 ms.
> 2. The read covers $256/2048 = 1/8$ of the track, so the transfer takes $5/8 = 0.625$ ms.
> 3. Add the three parts:
>
>    $$
>    6 + 2.5 + 0.625 = 9.125\ \text{ms}.
>    $$
>
> 4. The read delivers $256 \times 512 = 131072$ bytes in 9.125 ms, which is 14.4 MB/s.
> 5. The full rate is one track per revolution: $2048 \times 512$ bytes in 5 ms, which is 209.7 MB/s.
> 6. The program gets
>
>    $$
>    \frac{14.4}{209.7} \approx 6.9\%
>    $$
>
>    of the full rate. For more than 93 percent of the time the arm is moving or the head is waiting.
>
> Charging a full revolution as the latency gives 11.625 ms, but the average wait is half a revolution. Reading 12,000 rpm as revolutions per second makes every time 60 times too small.

A random 4 KiB read on the same disk transfers only 8 sectors, $8/2048 \times 5 = 0.0195$ ms, so it takes $6 + 2.5 + 0.0195 \approx 8.52$ ms, and the disk manages about $1000 / 8.52 \approx 117$ random reads per second.

**Disk bandwidth** is the total number of bytes transferred divided by the total time from the first request until the last transfer completes. The 14.4 MB/s above is the bandwidth of one request. For a queue of requests, most of the time between transfers is positioning, and the operating system can shrink it by choosing the order in which it serves them, the subject of the [second half of this chapter](#disk-scheduling).

<Quiz id="q1" />

## Zones: outer tracks hold more {#zones}

An outer track is longer than an inner one. A drive can use the extra length in two ways. With **constant linear velocity** (CLV), every track has the same bit density and the drive changes its rotation speed, slower on the outer tracks, so that bits pass under the head at a constant rate. CDs and DVDs work this way. With **constant angular velocity** (CAV), the rpm stays fixed and every track has the same number of sectors, so the outer tracks hold their bits less densely.

Hard disks keep the rpm fixed but divide the tracks into **zones**, and an outer zone has more sectors per track than an inner one. At 12,000 rpm a track of 2048 sectors delivers 209.7 MB/s, while an inner track of 1024 sectors delivers 104.9 MB/s, so one disk has two transfer rates. Block 0 lies on the outermost cylinder, so the low block numbers are the fast part of the disk.

## Logical block addresses {#lba}

To the operating system a drive is a large one-dimensional array of **logical blocks**, numbered from 0. This is **logical block addressing** (LBA). A logical block is the smallest unit of transfer, usually 512 bytes; some drives can be formatted with a larger logical block, such as 4096 bytes.

On a hard disk the array is laid onto the sectors in a fixed order. Block 0 is the first sector of the first track of the outermost cylinder. The rest of that track follows, then the other tracks of the same cylinder, which need only a different head and no arm movement, and then the next cylinder inwards.

The older scheme named a sector by its cylinder, head and sector, written (c, h, s) and called **CHS**; the head number selects the surface. Cylinders and heads are numbered from 0, and sectors from 1 by tradition. Figure 2 shows the LBA order on a toy disk with 3 cylinders, 2 heads and 4 sectors per track. To find the LBA of (1, 1, 3), count the blocks before it: cylinder 0 holds $2 \times 4 = 8$ blocks, head 0 of cylinder 1 holds 4 more, and sectors 1 and 2 of the target track add 2, so the LBA is $8 + 4 + 2 = 14$.

![A grid with one row per track and one column per sector. Rows are cylinder 0 head 0, cylinder 0 head 1, cylinder 1 head 0, cylinder 1 head 1, cylinder 2 head 0 and cylinder 2 head 1, and they hold LBAs 0 to 3, 4 to 7, 8 to 11, 12 to 15, 16 to 19 and 20 to 23. Thick lines separate the cylinders. The cell for cylinder 1, head 1, sector 3 is highlighted and holds 14, and the formula below computes it.](figures/lba-grid.svg)

*Figure 2. LBA order on a disk with 3 cylinders, 2 heads and 4 sectors per track.*

With $H$ heads and $S$ sectors per track, the same counting gives

$$
\text{LBA} = (c \cdot H + h) \cdot S + (s - 1).
$$

To go back, divide the LBA by $H \cdot S$: the quotient is the cylinder. Divide the remainder by $S$: the quotient is the head, and the new remainder plus 1 is the sector.

**Problem.** A disk has 6 heads and 50 sectors per track. What is the LBA of (7, 3, 20), and which (c, h, s) has LBA 4000?

> [!SOLUTION] Show solution
>
> 1. One cylinder holds $6 \times 50 = 300$ blocks.
> 2. Before cylinder 7 lie 7 whole cylinders, $7 \times 300 = 2100$ blocks. Before head 3 inside it lie 3 tracks, $3 \times 50 = 150$ blocks. Before sector 20 lie 19 sectors, because sectors start at 1.
> 3. So
>
>    $$
>    2100 + 150 + 19 = 2269.
>    $$
>
> 4. Backwards: $4000 = 13 \times 300 + 100$, so the cylinder is 13. Then $100 = 2 \times 50 + 0$, so the head is 2, and the sector is $0 + 1 = 1$. LBA 4000 is (13, 2, 1).
>
> Forgetting that sectors start at 1 gives 2270 for the first part and the nonexistent sector 0 for the second.

The program below converts in both directions and checks that every LBA up to 99,999 survives the round trip.

```c title="lba.c"
#include <stdio.h>

#define HEADS 6   /* tracks per cylinder */
#define SPT 50    /* sectors per track, numbered from 1 */

static long to_lba(long c, long h, long s)
{
    return (c * HEADS + h) * SPT + (s - 1);
}

int main(void)
{
    printf("(7,3,20) -> LBA %ld\n", to_lba(7, 3, 20));
    for (long b = 0; b < 100000; b++) {
        long c = b / (HEADS * SPT);        /* whole cylinders before b */
        long h = b % (HEADS * SPT) / SPT;  /* whole tracks before b in it */
        long s = b % SPT + 1;              /* sectors count from 1 */
        if (b == 4000)
            printf("LBA 4000 -> (%ld,%ld,%ld)\n", c, h, s);
        if (to_lba(c, h, s) != b)
            return printf("mismatch at %ld\n", b), 1;
    }
    printf("round trip ok for LBA 0 to 99999\n");
    return 0;
}
```

```text output-of="lba.c"
(7,3,20) -> LBA 2269
LBA 4000 -> (13,2,1)
round trip ok for LBA 0 to 99999
```

Operating systems stopped using CHS for two reasons. With zones, the number of sectors per track changes across the disk, so no single $S$ fits. And the drive quietly replaces a failing sector with a [spare sector](/disk-management-swap-space-and-raid#bad-blocks) somewhere else. Only the drive's firmware knows where a block physically lives, so the interface is the LBA. Nearby LBAs are still usually close together on the platter, which disk scheduling relies on.

<Quiz id="q2" />

> [!REALRUN] On a real machine
>
> `lsblk` lists the whole drives of a desktop machine with three NVMe SSDs (sizes in bytes):
>
> ```text
> NAME    ROTA          SIZE LOG-SEC PHY-SEC TRAN   MODEL
> zd0        0   34359738368     512    4096        
> nvme2n1    0 1000204886016     512     512 nvme   GIGABYTE GP-AG70S1TB
> nvme0n1    0 1024209543168     512     512 nvme   KINGSTON SKC3000S1024G
> nvme1n1    0 1024209543168     512     512 nvme   XPG GAMMIX S5
> ```
>
> ROTA 0 means the device does not rotate, so none of these has a seek or a rotational latency. `zd0` is a virtual disk that the ZFS file system builds in software, a ZFS volume. LOG-SEC is the block size the operating system addresses and PHY-SEC the physical block size the device reports. In the name `nvme0n1`, `nvme0` is the drive's NVMe controller and `n1` is its namespace 1, a range of logical blocks that the controller presents as one disk. The Kingston drive holds $1024209543168 / 512 = 2000409264$ logical blocks, so to the operating system it is simply the array LBA 0 to 2,000,409,263, with no cylinders or heads anywhere. The same drive also offers a 4096-byte logical block, but switching to it means reformatting, which erases the drive.

> [!PROSES] Practice in Proses
> - [Where a block lives: cylinder, head and sector](proses:topic/disk-geometry) maps a block to its place.
> - [From place to block number](proses:exercise/ms-x-lba) asks for the LBA.
>
> Proses numbers sectors from 0, so there $\text{LBA} = (c \cdot H + h) \cdot S + s$, with no $-1$.

## Solid-state drives and flash {#ssd}

NVM devices are electrical instead of mechanical, and most of them are built from NAND flash. An SSD is flash packaged like a disk or as an M.2 card. Nothing moves, so there is no seek and no rotational latency, and power use is lower. In return, flash costs more per gigabyte and wears out as it is written.

Flash has unusual write rules, which make the controller do work the operating system never sees.

1. Reads and writes happen a **page** at a time. Writing a flash page is called **programming** it.
2. A programmed page cannot be overwritten. Programming can only change bits from 1 to 0; only an erase sets them back to 1.
3. Erasing works only on a whole **erase block** of many pages, and it is slow. The examples here use 8 pages per block; real blocks hold hundreds.

Every erase wears the cells a little. The Silberschatz textbook quotes about 100,000 program-erase cycles, from older one-bit-per-cell flash. Today's consumer drives store three or four bits per cell and are rated for a few thousand cycles. Drive endurance is quoted as **drive writes per day** (DWPD): how many times the whole capacity may be written each day during the warranty.

### The flash translation layer {#ftl}

Because a page cannot be overwritten, the controller writes new data for an LBA into a free page and records the new location in a table, the **flash translation layer** (FTL). Suppose page A0 of block A holds LBA 0 and the operating system writes LBA 0 again. The controller programs the new data into a free page, say A3, and the FTL now maps LBA 0 to A3. A3 is **valid**, because an LBA points to it, and A0 is **invalid**, an old copy that no LBA points to. The operating system notices nothing; for it the data is still LBA 0.

Every overwrite leaves an invalid page behind, so free pages run out. **Garbage collection** reclaims them: the controller picks a block, copies its valid pages into a free block, and erases the whole block. The copying needs free space even when the drive looks full, so drives **over-provision**: they keep some pages hidden from the operating system (the textbook's example hides 20 percent). **Wear leveling** spreads the erases: new data goes to lightly worn blocks, and cold data, written once and rarely changed, is moved off lightly worn blocks so that those blocks take their share of writes too.

The copies made by garbage collection are writes that the host never asked for.

### Write amplification {#write-amplification}

**Problem.** Block X has 8 pages, of which only L2, L5 and L7 are valid. All 8 pages of block Y are valid. Block Z is empty and is the only free block, reserved for garbage collection. The host now writes 5 new pages, and the controller cleans the block with the fewest valid pages first. How many pages does the flash program, and what is the **write amplification**, the ratio of flash writes to host writes?

> [!SOLUTION] Show solution
>
> 1. Choose the victim. Cleaning X copies 3 pages and frees 5. Cleaning Y copies 8 and frees nothing. The controller picks X.
> 2. Copy L2, L5 and L7 into Z: 3 flash writes, and the host has written nothing yet.
> 3. Erase X. All 8 of its pages are free again, and X becomes the spare block for the next round.
> 4. The host's 5 pages go into the 5 remaining pages of Z: 5 more flash writes.
> 5. The flash programmed $3 + 5 = 8$ pages for 5 host pages:
>
>    $$
>    \text{WA} = \frac{8}{5} = 1.6.
>    $$
>
> The usual mistakes are answering 5 (only the host's writes) and dividing valid by invalid pages, $3/5 = 0.6$.

![Before: block X holds three valid pages L2, L5 and L7 and five invalid pages, block Y holds eight valid pages, and block Z is free. After: L2, L5 and L7 have been copied into Z, X has been erased and is free, and the host's five new pages N1 to N5 fill the rest of Z. Flash writes are 3 + 5 = 8, host writes are 5 and there is one erase, so the write amplification is 8 / 5 = 1.6.](figures/gc.svg)

*Figure 3. One round of garbage collection. Three copies make room for five host pages.*

The example gives a general formula. Suppose every victim block has $N$ pages, a fraction $u$ of which are valid. Garbage collection copies $uN$ valid pages into the spare block and erases the victim, which becomes the next spare. The old spare has $(1-u)N$ free pages left, and the host fills them. So each round programs $uN + (1-u)N = N$ pages for $(1-u)N$ host pages:

$$
\text{WA} = \frac{N}{(1-u)N} = \frac{1}{1-u}.
$$

For $u = 3/8$ this is $8/5 = 1.6$, as above; if 6 of the 8 pages were valid, it would be $8/2 = 4$. More over-provisioning leaves victims with fewer valid pages and lowers the write amplification, while random writes to a nearly full drive raise it. Without compression in the controller it is never below 1.

> [!DEEPER] Going deeper: watching write amplification grow
>
> The formula assumes that every victim has the same valid fraction. A small simulation of a flash drive with 128 blocks of 64 pages checks it under random writes. It first fills a given share of the drive with logical pages, then overwrites random logical pages twenty times over, cleaning the block with the fewest valid pages whenever fewer than two blocks are free. It prints the measured write amplification, the average valid fraction $u$ of the victims, and $1/(1-u)$:
>
> ```text output-of="ftl.c"
> logical/physical    WA   mean u  1/(1-u)
>       0.50          1.24    0.204     1.26
>       0.75          2.23    0.554     2.24
>       0.90          5.55    0.821     5.57
> ```
>
> The formula matches the measurement once the average $u$ is used. Shrinking the hidden spare area from half the drive to a tenth multiplies the write amplification by more than four, which is why drives over-provision and why the file system tells an SSD which blocks it has deleted (the **TRIM** command, covered in [free-space management](/free-space-performance-and-recovery#trim)): a deleted block that the drive knows about need not be copied.
>
> <details><summary>Full program</summary>
>
> ```c title="ftl.c"
> /* ftl.c: a toy flash translation layer with greedy garbage collection */
> #include <stdio.h>
> #include <stdlib.h>
>
> #define NB 128  /* erase blocks */
> #define NP 64   /* pages per block */
>
> static int owner[NB][NP];   /* logical page held by each flash page, -1 if invalid */
> static int fill[NB];        /* pages programmed in each block; 0 means erased */
> static int nvalid[NB];      /* valid pages in each block */
> static int loc[NB * NP];    /* logical page -> flash page b * NP + p, or -1 */
> static int cur, nfree;      /* the open block and the number of erased blocks */
> static long flash, host, victims;
> static double usum;         /* sum of the victims' valid fractions */
>
> static void program(int lpn)
> {
>     if (fill[cur] == NP) {  /* open block is full: open an erased one */
>         cur = 0;
>         while (fill[cur] != 0)
>             cur++;
>         nfree--;
>     }
>     owner[cur][fill[cur]] = lpn;
>     loc[lpn] = cur * NP + fill[cur];
>     fill[cur]++;
>     nvalid[cur]++;
>     flash++;
> }
>
> /* greedy: erase the full block with the fewest valid pages */
> static void collect(void)
> {
>     int v = -1;
>     for (int b = 0; b < NB; b++)
>         if (fill[b] == NP && b != cur && (v < 0 || nvalid[b] < nvalid[v]))
>             v = b;
>     usum += (double)nvalid[v] / NP;
>     victims++;
>     for (int p = 0; p < NP; p++)
>         if (owner[v][p] >= 0)
>             program(owner[v][p]);  /* copy a valid page */
>     fill[v] = nvalid[v] = 0;       /* erase */
>     nfree++;
> }
>
> static void host_write(int lpn)
> {
>     if (loc[lpn] >= 0) {  /* the old copy becomes invalid */
>         owner[loc[lpn] / NP][loc[lpn] % NP] = -1;
>         nvalid[loc[lpn] / NP]--;
>     }
>     while (nfree < 2)
>         collect();
>     program(lpn);
>     host++;
> }
>
> int main(void)
> {
>     const double full[] = {0.50, 0.75, 0.90};
>     srand(1);
>     printf("logical/physical    WA   mean u  1/(1-u)\n");
>     for (int k = 0; k < 3; k++) {
>         int lp = (int)(full[k] * NB * NP);
>         for (int b = 0; b < NB; b++)
>             fill[b] = nvalid[b] = 0;
>         for (int i = 0; i < NB * NP; i++)
>             loc[i] = -1;
>         cur = 0;
>         nfree = NB - 1;
>         for (int i = 0; i < lp; i++)  /* fill the drive once */
>             host_write(i);
>         flash = host = victims = 0;
>         usum = 0;
>         for (long i = 0; i < 20L * lp; i++)  /* then random overwrites */
>             host_write(rand() % lp);
>         double u = usum / victims;
>         printf("%10.2f      %8.2f %8.3f %8.2f\n", full[k],
>                (double)flash / host, u, 1 / (1 - u));
>     }
>     return 0;
> }
> ```
>
> </details>

<Quiz id="q3" />

### Wear on real drives {#wear}

Every drive keeps a health log, the **SMART** log (Self-Monitoring, Analysis and Reporting Technology). An NVMe drive reports in it a **percentage used**, its own estimate of how much of its rated life is gone, and the **data units written** by the host, where one unit is $1000 \times 512$ bytes.

On the desktop above, the Kingston drive had written 183,734,673 units, that is $183734673 \times 512000$ bytes or 94.07 TB with TB meaning $10^{12}$ bytes. That is about 92 times its own capacity, and the drive reported 9 percent used. The XPG drive had written 55.02 TB at 2 percent, and the Gigabyte drive only 39.48 TB, yet it reported 100 percent used.

The drive that was written least is the most worn, and the host's count cannot explain why. Wear depends on how much the flash itself wrote, which includes the write amplification, and on how many cycles the maker rated the flash for, and either can differ between drives. A value of 100 percent means that the rated endurance is used up; the drive keeps working and reports failing blocks through other fields of the same log.

> [!PROSES] Practice in Proses
> - [Flash pages and the translation layer](proses:topic/ssd-ftl) shows each overwrite landing in a fresh page.
> - [Garbage collection and write amplification](proses:topic/ssd-gc) lets you pick victims and count the copies.
> - [Wear levelling](proses:topic/ssd-wear) shows writes spread over the blocks so that none wears out first.

## How fast is an SSD? {#ssd-speed}

To measure the drive itself, a program must read around the **page cache**, the copies of file pages that the kernel keeps in memory (see [read and mmap](/memory-mapped-files-and-kernel-memory#read-vs-mmap) and [caching](/the-kernel-io-subsystem#caching)). Opening a file with the Linux flag [`O_DIRECT`](/page-replacement#raw-io) does that: every `pread`, a read at a given file offset, goes to the drive. The program below times 20,000 reads of 4 KiB at random offsets of a large file, 20,000 sequential 4 KiB reads, and 1000 sequential reads of 1 MiB, with one request outstanding at a time.

<details><summary>Full program</summary>

```c title="ssdread.c"
/* ssdread.c: random and sequential reads that bypass the page cache */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

/* n reads of bs bytes: at random block numbers, or one after another */
static void bench(int fd, off_t size, const char *what, size_t bs,
                  int n, int rnd, void *buf)
{
    off_t blocks = size / (off_t)bs;
    double t0 = now();
    for (int i = 0; i < n; i++) {
        off_t b = rnd ? random() % blocks : i % blocks;
        if (pread(fd, buf, bs, b * (off_t)bs) != (ssize_t)bs) {
            perror("pread");
            exit(1);
        }
    }
    double t = now() - t0;
    printf("%-7s %6.0f reads/s %7.1f MB/s %6.1f us per read\n",
           what, n / t, n * (double)bs / t / 1e6, t / n * 1e6);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s bigfile\n", argv[0]);
        return 1;
    }
    int fd = open(argv[1], O_RDONLY | O_DIRECT);
    if (fd < 0) {
        perror("open");
        return 1;
    }
    off_t size = lseek(fd, 0, SEEK_END);
    void *buf;
    if (posix_memalign(&buf, 4096, 1 << 20) != 0)
        return 1;
    srandom(1);
    bench(fd, size, "rand4k", 4096, 20000, 1, buf);
    bench(fd, size, "seq4k", 4096, 20000, 0, buf);
    bench(fd, size, "seq1m", 1 << 20, 1000, 0, buf);
    free(buf);
    close(fd);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> Run on a 704 MB library file stored on the Kingston NVMe drive, the program printed:
>
> ```text
> rand4k   14356 reads/s    58.8 MB/s   69.7 us per read
> seq4k    25024 reads/s   102.5 MB/s   40.0 us per read
> seq1m      803 reads/s   842.3 MB/s 1244.9 us per read
> ```
>
> Over four runs the random 4 KiB rate stayed between 13,230 and 14,356 reads per second, while the sequential 4 KiB rate varied from 17,990 to 25,024, because the same drive also holds the system's root file system and other programs were using it.

Random 4 KiB reads take about 70 µs each, roughly 14,000 per second. The example hard disk managed about 117 per second, so the SSD is more than a hundred times faster on random reads. On the hard disk a random read costs 8.5 ms while the next sequential sector arrives almost at once; on the SSD, random and sequential 4 KiB reads fall in the same range, because there is no seek. Large requests help on both kinds of drive: 1 MiB reads deliver 842 MB/s, about 14 times the bandwidth of random 4 KiB reads, because every command has a fixed cost and a large one pays it once. The drive is rated for several gigabytes per second, which needs many requests in flight at once.

Reordering requests to save seeks therefore matters mainly for hard disks.

**RAM drives** turn the idea around: the operating system presents part of main memory as a device or a file system, very fast but lost when the power goes, which suits temporary files and sharing between programs. Linux offers `/dev/ram` devices and the `tmpfs` file system; on the machine above, `/tmp` and `/dev/shm` (home of [POSIX shared-memory objects](/memory-mapped-files-and-kernel-memory#shared-memory)) are both `tmpfs`, emptied at every reboot.

### How drives attach {#attachment}

A drive connects to the computer through a **host controller** on the computer's side and a **device controller** inside the drive, with a bus between them; the device controller has its own cache. Common buses are SATA (Serial ATA, 6 Gb/s), SAS (Serial Attached SCSI), USB and Fibre Channel, where Gb means $10^9$ bits. NVMe drives skip these buses and talk to the CPU over **PCI Express** ([PCIe](/io-hardware-interrupts-and-dma#pcie)), the bus that also carries graphics cards and other fast devices.

The Kingston drive's link runs at 16 GT/s (billions of transfers per second, one bit each on a lane in each direction) on 4 lanes. PCIe 4.0 carries 128 data bits in every 130 bits on the wire, and SATA 8 data bits in every 10:

$$
\begin{aligned}
\text{PCIe: } 16 \times 4 &= 64\ \text{Gb/s},\\
64 \times \tfrac{128}{130} &\approx 63\ \text{Gb/s},\\
63 / 8 &\approx 7.9\ \text{GB/s};\\
\text{SATA: } 6 \times \tfrac{8}{10} / 8 &= 0.6\ \text{GB/s}.
\end{aligned}
$$

The 842 MB/s measured above with 1 MiB reads is already more than a SATA link can carry. Controllers and buses are the subject of [I/O hardware](/io-hardware-interrupts-and-dma#ports-buses-controllers), and network-attached storage is covered in [disk management and RAID](/disk-management-swap-space-and-raid#attachment).

## Disk scheduling {#disk-scheduling}

Take a hard disk that spins at 7200 rpm, transfers 150 MB/s and needs 5 ms for a typical seek. A 4 KiB read costs 5 ms of seek and 4.17 ms of average latency, and its transfer takes $4096 / (150 \times 10^6)$ s, about 0.027 ms. Almost all of the time goes into mechanical movement.

A process asks for I/O with a system call, and the request names four things: input or output, the open file or disk address, the memory address for the transfer, and the amount of data. If the drive is busy, the request joins that drive's queue, and each time the drive finishes a request the operating system picks the next one by a **disk-scheduling algorithm**.

A longer seek takes longer, so an order is judged by the total distance the head travels, counted in cylinders. The operating system actually sees LBAs, but nearby LBAs are usually close on the platter, so the algorithms treat block numbers like cylinder numbers.

Every example in this chapter follows the same rules.

- Cylinders are numbered 0 to 199.
- A move from cylinder $a$ to cylinder $b$ costs $|a - b|$, and the moves are added up, starting from the head's position.
- Only the requests in the queue at the start are served, unless the problem gives arrival times.
- When SSTF finds two requests equally close, it goes the way the head was moving; if no direction is given, it takes the lower cylinder.
- SCAN and C-SCAN go all the way to cylinder 0 or 199 before turning or jumping. LOOK and C-LOOK turn at the last request.
- C-SCAN jumps from one end to the other, 199 to 0. C-LOOK jumps from the last request to the lowest pending request. The jump counts in the total unless the problem says otherwise, and the answers give both numbers.

## First come, first served {#fcfs}

FCFS serves the requests in the order in which they arrived and ignores everything else. It is simple and fair: each request waits only for those that arrived before it, so none waits forever. It also ignores the head's position, so between two requests that are close on the disk the arm may make a long trip to the other side.

**Problem.** The head is at cylinder 59, and eight requests arrived in the order 125, 109, 68, 149, 45, 136, 191, 159. In what order does FCFS serve them, and how far does the head travel in total?

> [!SOLUTION] Show solution
>
> 1. The order is the arrival order. The moves are $59 \to 125$, 66 cylinders; $125 \to 109$, 16; $109 \to 68$, 41; $68 \to 149$, 81; $149 \to 45$, 104; $45 \to 136$, 91; $136 \to 191$, 55; $191 \to 159$, 32.
> 2. The total is
>
>    $$
>    \begin{aligned}
>    &66 + 16 + 41 + 81\\
>    &+ 104 + 91 + 55 + 32 = 486.
>    \end{aligned}
>    $$
>
> The arm reverses five times; 68 and 45 are close together, but the trip to 149 lies between them. Starting the sum at the first request instead of at the head gives 420, and the first move from 59 to 125 is lost.

## Shortest seek time first {#sstf}

SSTF serves the pending request closest to the head's current position. It is the disk version of [shortest job first](/process-scheduling#sjf), with the seek distance playing the part of the CPU burst. After every request the distances are measured again from the head's new position.

**Problem.** For the same head position and queue, in what order does SSTF serve the requests, and what is the total head movement?

> [!SOLUTION] Show solution
>
> 1. From 59, the nearest request is 68 (9 away; 45 is 14 away). Total 9.
> 2. From 68, 45 is 23 away and 109 is 41 away, so the head goes down to 45. Total 32.
> 3. No request lies below 45, so the nearest is 109, 64 away, and the head crosses 68 again. Total 96.
> 4. Then 125 (16), 136 (11), 149 (13), 159 (10) and 191 (32), for totals 112, 123, 136, 146 and 178.
>
> SSTF travels 178 cylinders against 486 for FCFS, which is $308/486 \approx 63$ percent less. On this queue, ranking by distance from 59 gives the same order only by chance; SSTF measures from the head's current position.

![Two panels, one per algorithm, each with a cylinder axis from 0 to 199 on top and the head's path below it, one row per request. FCFS goes 59, 125, 109, 68, 149, 45, 136, 191, 159 with moves 66, 16, 41, 81, 104, 91, 55 and 32, total 486, and turns five times. SSTF goes 59, 68, 45, 109, 125, 136, 149, 159, 191 with moves 9, 23, 64, 16, 11, 13, 10 and 32, total 178.](figures/fcfs-sstf.svg)

*Figure 4. The head's path under FCFS and SSTF. Each row is one request, and the right-hand column gives the move.*

<ProsesReplay input="verify/proses/q59.json" label="Replay this queue under all six algorithms in Proses" />

The heart of an SSTF implementation is a search for the nearest unserved request; `visit` appends a cylinder to the head's path.

```c id="sstf-core"
/* nearest pending request; a tie goes the way the head moves */
static void sstf(const int *q, int n, int head, int dir)
{
    int done[MAXQ] = {0};
    for (int k = 0; k < n; k++) {
        int b = -1;
        for (int i = 0; i < n; i++) {
            if (done[i])
                continue;
            int d = abs(q[i] - head), db = b < 0 ? 0 : abs(q[b] - head);
            if (b < 0 || d < db || (d == db && (q[i] - q[b]) * dir > 0))
                b = i;
        }
        done[b] = 1;
        if (q[b] != head)
            dir = q[b] > head ? 1 : -1;
        head = q[b];
        visit(head);
    }
}
```

Each of the $n$ rounds scans all $n$ requests, so this version costs $O(n^2)$; a kernel keeps its queue sorted by position and finds the nearest neighbours in logarithmic time.

### Is 178 the shortest path? {#sstf-greedy}

Every step of SSTF is the shortest available, but that does not make the total the shortest. SSTF is **greedy**: it takes the cheapest step now, and a cheap step now can force a long one later.

**Problem.** Find an order for the same queue with less head movement than 178, and show that no order does better.

> [!SOLUTION] Show solution
>
> 1. Serve 45 first (14 cylinders), then sweep upwards without turning: 68, 109, 125, 136, 149, 159, 191. The moves are 14, 23, 41, 16, 11, 13, 10 and 32, a total of 160.
> 2. Any order must visit both 45 and 191, which are 146 cylinders apart. If the head reaches 45 first, it travels at least $|59 - 45| + 146$; if it reaches 191 first, at least $|191 - 59| + 146$:
>
>    $$
>    \begin{aligned}
>    14 + 146 &= 160,\\
>    132 + 146 &= 278.
>    \end{aligned}
>    $$
>
> 3. So no order travels less than 160, and the order in step 1 reaches it. SSTF's cheap first step, 9 cylinders to 68, made the head cross the stretch from 59 to 68 three times.

Finding the best order in general means considering the whole queue, and every new request changes the answer. Operating systems therefore use simple rules instead of a search.

### Starvation under SSTF {#sstf-starvation}

The queue does not stand still while the head moves. If new requests keep arriving near the head, they are always closer than a request at the far end of the disk, which loses every time. With a steady stream of nearby requests it can wait without limit. This is **starvation**, exactly as with shortest job first on a CPU.

**Problem.** The head is at cylinder 100. At time 0 the queue holds 88, 118 and 185. Later requests arrive for 107 at time 6, 79 at 20, 95 at 35, 127 at 50, 70 at 75 and 137 at 95 (times in ms). The head moves one cylinder per millisecond, and transfer time is ignored. When does SSTF serve 185, and how many requests go before it? At each decision only the requests that have already arrived can be chosen.

> [!SOLUTION] Show solution
>
> Each row is one decision: the time, the head's position, the distances to the waiting requests, and the choice.
>
> | time | head | waiting (distance) | next |
> |--:|--:|:--|--:|
> | 0 | 100 | 88 (12), 118 (18), 185 (85) | 88 |
> | 12 | 88 | 107 (19), 118 (30), 185 (97) | 107 |
> | 31 | 107 | 118 (11), 79 (28), 185 (78) | 118 |
> | 42 | 118 | 95 (23), 79 (39), 185 (67) | 95 |
> | 65 | 95 | 79 (16), 127 (32), 185 (90) | 79 |
> | 81 | 79 | 70 (9), 127 (48), 185 (106) | 70 |
> | 90 | 70 | 127 (57), 185 (115) | 127 |
> | 147 | 127 | 137 (10), 185 (58) | 137 |
> | 157 | 137 | 185 (48) | 185 |
>
> 1. At time 12, 107 has arrived but 79 has not; at time 90, 137 has not arrived yet, so the head goes to 127.
> 2. 185 is served at time $157 + 48 = 205$, last of all nine requests. Six of the eight requests served before it arrived after it.
> 3. A head that kept moving upwards from 100 without turning, which is what SCAN does, would reach 185 at time $185 - 100 = 85$, whatever else arrived.

<ProsesReplay input="verify/proses/starvation.json" label="Replay the starving request in Proses" />

<Quiz id="q4" />

## SCAN, the elevator algorithm {#scan}

SCAN moves the head in one direction across the whole disk, serving every request it reaches, and reverses at the end of the disk to serve the requests on the other side. A lift in a building works the same way: it does not turn back for a call from a floor it has just passed. SCAN is therefore also called the **elevator algorithm**. To trace it, two facts are needed: where the head is and which way it is moving.

**Problem.** For the same queue with the head at 59, find the SCAN order and total (a) when the head is moving towards 0 and (b) when it is moving towards 199.

> [!SOLUTION] Show solution
>
> 1. **(a) Towards 0.** The head serves 45 (14 cylinders), goes on to the end at 0 (45), turns and serves 68 (68), 109 (41), 125 (16), 136 (11), 149 (13), 159 (10) and 191 (32). The total is 250, or with a shortcut, $59 + 191 = 250$: down from 59 to 0, then up from 0 to the highest request.
> 2. **(b) Towards 199.** The head serves 68 (9), 109 (41), 125 (16), 136 (11), 149 (13), 159 (10) and 191 (32), goes on to 199 (8), and comes back to 45 in one move of 154. The total is $140 + 154 = 294$.
>
> The same queue and head position give 250 or 294, so the direction is part of the problem. Turning at 45 or 191 gives 160 and 278, but that rule is LOOK, which comes later.

In SCAN a request just ahead of the head is served almost at once, while one just behind it waits for the head to reach the end and come back. That wait never exceeds two sweeps, $2 \times 199 = 398$ cylinders of travel, so no request starves. The waits are uneven, though. When the head turns at 199, the cylinders near 199 have just been served, while the requests that have waited longest sit at the far end near 0 and are served last.

SSTF beats SCAN on this queue (178 against 250 or 294), but SSTF can starve a request and SCAN cannot, which matters more under heavy load.

<Quiz id="q5" />

## C-SCAN: one direction only {#c-scan}

**C-SCAN** (circular SCAN) serves requests only while the head moves in one direction, say from 0 to 199. At 199 it does not turn back: it returns at once to 0, serving nothing on the way, and sweeps upwards again. The cylinders are treated as a circular list in which 0 follows 199, and each sweep begins at the end where the longest-waiting requests have gathered.

**Problem.** The head is at cylinder 84, moving towards 199, and the queue is 132, 21, 160, 57, 190, 95, 40, 118. In what order does C-SCAN serve the requests, and how far does the head travel, with and without the jump?

> [!SOLUTION] Show solution
>
> 1. Upwards: 95 (11), 118 (23), 132 (14), 160 (28) and 190 (30), a running total of 106.
> 2. No request lies above 190, but C-SCAN still goes to 199 (9), for 115.
> 3. The jump from 199 to 0 serves nothing and costs 199, for 314.
> 4. Upwards again: 21 (21), 40 (19) and 57 (17), for 371.
>
> The order is 95, 118, 132, 160, 190, 21, 40, 57. With the jump counted the head travels $115 + 199 + 57 = 371$ cylinders, and without it 172. Jumping already at 190 is C-LOOK, and serving 57, 40 and 21 on the way down is SCAN.

> [!DEEPER] Going deeper: why C-SCAN evens out the waits
>
> Suppose the arm moves at constant speed and requests are spread over the whole disk. Under SCAN, the head passes cylinder $x$ going up and again going down. After an upward pass it returns $2(199 - x)$ cylinders of travel later, and after a downward pass $2x$ later. A middle cylinder is visited every 199 cylinders or so, but a cylinder near 0 is visited twice in quick succession and then not for almost 398. Under C-SCAN every cylinder is passed exactly once per cycle of 199 cylinders of sweep and 199 of return, so the gap is always the same. The average gap is longer than under SCAN, but no position on the disk is treated worse than another. In practice the return is one long seek without stops, which is much faster than a sweep, so the real cycle is shorter than 398 cylinders of sweeping would suggest.

<Quiz id="q6" />

## LOOK and C-LOOK {#look}

SCAN and C-SCAN travel to cylinder 0 or 199 even when no request is there. **LOOK** is SCAN that turns at the last request in each direction. **C-LOOK** is C-SCAN that goes only as far as the highest request, then jumps straight to the lowest pending request and sweeps upwards again. The order in which requests are served stays the same as under SCAN and C-SCAN; only the empty trips to the ends are cut. LOOK is sometimes loosely called the elevator algorithm as well, since a real lift also turns at its last call.

**Problem.** With the same queue and the head at 84 moving towards 199, find the LOOK order and total, and the C-LOOK order and total with and without the jump.

> [!SOLUTION] Show solution
>
> 1. **LOOK.** Upwards through 95, 118, 132, 160 and 190 costs 106, as for C-SCAN. 190 is the last request upwards, so the head turns there and moves down: 57 (133), 40 (17) and 21 (19). The total is $106 + 169 = 275$. SCAN would go from 190 to 199 and back, 18 cylinders more, for 293.
> 2. **C-LOOK.** The same 106 upwards. No request lies above 190, so the head jumps to the lowest pending request, 21, which is 169 cylinders away, and then serves 40 (19) and 57 (17). The total is $106 + 169 + 36 = 311$ with the jump and 142 without it.
>
> C-LOOK jumps to the lowest pending request, 21; jumping to 0 or to the nearest request below the head, 57, are both wrong. C-LOOK does not travel less than LOOK, because its total includes one long jump, here 169 cylinders. It is chosen for its even waits.

![Four panels with the same queue. SCAN serves 95, 118, 132, 160, 190, goes on to the end at 199, turns and serves 57, 40, 21: total 293. C-SCAN serves the same five, goes to 199, jumps to 0 (a dashed line, 199 cylinders) and serves 21, 40, 57: total 371, or 172 without the jump. LOOK turns at 190 and serves 57, 40, 21: total 275. C-LOOK jumps from 190 straight to 21 (169 cylinders, dashed) and serves 40 and 57: total 311, or 142 without the jump.](figures/scan-family.svg)

*Figure 5. The four sweeping algorithms on one queue. Dashed lines are jumps, and grey dots mark ends of the disk where no request was waiting.*

<ProsesReplay input="verify/proses/q84.json" label="Replay the sweeping algorithms on this queue in Proses" />

All four sweeping algorithms fit one function. It sorts the queue, serves the requests ahead of the head in increasing order, and then either turns back or jumps; `to_end` selects SCAN and C-SCAN, and `circular` selects C-SCAN and C-LOOK. A head moving down is handled by mirroring every cylinder number $c$ to $199 - c$ and calling the same function.

```c id="sweep-core"
/* the SCAN family, head moving up (towards MAXCYL) */
static void sweep(const int *q, int n, int head, int to_end, int circular)
{
    int s[MAXQ], k = 0;
    for (int i = 0; i < n; i++)
        s[i] = q[i];
    qsort(s, n, sizeof s[0], cmp);
    while (k < n && s[k] < head)
        k++;                      /* s[k..n-1] lie ahead */
    for (int i = k; i < n; i++)
        visit(s[i]);
    if (k == 0) return;           /* nothing behind the head */
    if (to_end)
        visit(MAXCYL);
    if (!circular)                /* SCAN, LOOK: turn back */
        for (int i = k - 1; i >= 0; i--)
            visit(s[i]);
    else {                        /* C-SCAN, C-LOOK: jump */
        jump = nstop;
        if (to_end)
            visit(0);
        for (int i = 0; i < k; i++)
            visit(s[i]);
    }
}
```

The complete program prints each total and the head's path for all six algorithms on the chapter's three queues:

```text output-of="sched"
head 59, moving down
FCFS     486: 125 109 68 149 45 136 191 159
SSTF     178: 68 45 109 125 136 149 159 191
SCAN     250: 45 0 68 109 125 136 149 159 191
C-SCAN   389 (190 without the jump): 45 0 199 191 159 149 136 125 109 68
LOOK     160: 45 68 109 125 136 149 159 191
C-LOOK   283 (137 without the jump): 45 191 159 149 136 125 109 68
head 84, moving up
FCFS     762: 132 21 160 57 190 95 40 118
SSTF     275: 95 118 132 160 190 57 40 21
SCAN     293: 95 118 132 160 190 199 57 40 21
C-SCAN   371 (172 without the jump): 95 118 132 160 190 199 0 21 40 57
LOOK     275: 95 118 132 160 190 57 40 21
C-LOOK   311 (142 without the jump): 95 118 132 160 190 21 40 57
head 109, moving up
FCFS     561: 104 187 56 127 50 116 167 90
SSTF     242: 104 116 127 90 56 50 167 187
SCAN     239: 116 127 167 187 199 104 90 56 50
C-SCAN   393 (194 without the jump): 116 127 167 187 199 0 50 56 90 104
LOOK     215: 116 127 167 187 104 90 56 50
C-LOOK   269 (132 without the jump): 116 127 167 187 50 56 90 104
```

<details><summary>Full program</summary>

```c title="sched.c"
/* sched.c: head movement of six disk-scheduling algorithms */
#include <stdio.h>
#include <stdlib.h>

#define MAXCYL 199
#define MAXQ 32

static int stop[MAXQ + 2], nstop; /* the head's path, in order */
static int jump;                  /* index of the jump landing, or -1 */

static void visit(int c) { stop[nstop++] = c; }

static int total(int head, int count_jump)
{
    int sum = 0;
    for (int i = 0; i < nstop; i++) {
        if (i != jump || count_jump)
            sum += abs(stop[i] - head);
        head = stop[i];
    }
    return sum;
}

/* nearest pending request; a tie goes the way the head moves */
static void sstf(const int *q, int n, int head, int dir)
{
    int done[MAXQ] = {0};
    for (int k = 0; k < n; k++) {
        int b = -1;
        for (int i = 0; i < n; i++) {
            if (done[i])
                continue;
            int d = abs(q[i] - head), db = b < 0 ? 0 : abs(q[b] - head);
            if (b < 0 || d < db || (d == db && (q[i] - q[b]) * dir > 0))
                b = i;
        }
        done[b] = 1;
        if (q[b] != head)
            dir = q[b] > head ? 1 : -1;
        head = q[b];
        visit(head);
    }
}

static int cmp(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

/* the SCAN family, head moving up (towards MAXCYL) */
static void sweep(const int *q, int n, int head, int to_end, int circular)
{
    int s[MAXQ], k = 0;
    for (int i = 0; i < n; i++)
        s[i] = q[i];
    qsort(s, n, sizeof s[0], cmp);
    while (k < n && s[k] < head)
        k++;                      /* s[k..n-1] lie ahead */
    for (int i = k; i < n; i++)
        visit(s[i]);
    if (k == 0) return;           /* nothing behind the head */
    if (to_end)
        visit(MAXCYL);
    if (!circular)                /* SCAN, LOOK: turn back */
        for (int i = k - 1; i >= 0; i--)
            visit(s[i]);
    else {                        /* C-SCAN, C-LOOK: jump */
        jump = nstop;
        if (to_end)
            visit(0);
        for (int i = 0; i < k; i++)
            visit(s[i]);
    }
}

static const char *name[] = {"FCFS", "SSTF", "SCAN", "C-SCAN", "LOOK", "C-LOOK"};

/* run algorithm a; moving down is moving up with every cylinder mirrored */
static void run(int a, const int *q, int n, int head, int dir)
{
    int m[MAXQ], flip = a >= 2 && dir < 0;
    for (int i = 0; i < n; i++)
        m[i] = flip ? MAXCYL - q[i] : q[i];
    nstop = 0;
    jump = -1;
    if (a == 0)
        for (int i = 0; i < n; i++)
            visit(q[i]);
    else if (a == 1)
        sstf(q, n, head, dir);
    else
        sweep(m, n, flip ? MAXCYL - head : head, a == 2 || a == 3, a == 3 || a == 5);
    for (int i = 0; i < nstop && flip; i++)
        stop[i] = MAXCYL - stop[i];
    printf("%-7s %4d", name[a], total(head, 1));
    if (jump >= 0)
        printf(" (%d without the jump)", total(head, 0));
    printf(":");
    for (int i = 0; i < nstop; i++)
        printf(" %d", stop[i]);
    printf("\n");
}

int main(void)
{
    static const int qa[] = {125, 109, 68, 149, 45, 136, 191, 159};
    static const int qb[] = {132, 21, 160, 57, 190, 95, 40, 118};
    static const int qc[] = {104, 187, 56, 127, 50, 116, 167, 90};
    printf("head 59, moving down\n");
    for (int a = 0; a < 6; a++)
        run(a, qa, 8, 59, -1);
    printf("head 84, moving up\n");
    for (int a = 0; a < 6; a++)
        run(a, qb, 8, 84, 1);
    printf("head 109, moving up\n");
    for (int a = 0; a < 6; a++)
        run(a, qc, 8, 109, 1);
    return 0;
}
```

</details>

<Quiz id="q7" />

## Six algorithms on one queue {#side-by-side}

**Problem.** The head is at cylinder 109, moving towards 199, and the queue is 104, 187, 56, 127, 50, 116, 167, 90. Find the total head movement under all six algorithms. Which is lowest, and does SSTF win as it did on the first queue?

> [!SOLUTION] Show solution
>
> The last block of the program's output above gives the paths. The totals are:
>
> | algorithm | path after 109 | total |
> |:--|:--|--:|
> | FCFS | arrival order | 561 |
> | SSTF | 104, 116, 127, 90, 56, 50, 167, 187 | 242 |
> | SCAN | up to 187, end 199, down to 50 | 90 + 149 = 239 |
> | C-SCAN | up to 199, jump to 0, up to 104 | 90 + 199 + 104 = 393 (194) |
> | LOOK | up to 187, down to 50 | 78 + 137 = 215 |
> | C-LOOK | up to 187, jump to 50, up to 104 | 78 + 137 + 54 = 269 (132) |
>
> 1. LOOK is lowest with 215 and FCFS highest with 561.
> 2. SSTF loses to both LOOK and SCAN. Its first step went to 104, only 5 cylinders away but behind the head, and afterwards the head had to cross 109 three more times.
> 3. The best possible order is 196: LOOK starting downwards, $109 - 50 = 59$ down and then $187 - 50 = 137$ up.
> 4. Together with the first queue, this shows that no rule is best on every queue, and that totals with a jump depend on whether the jump is counted, which a problem should state.

<ProsesReplay input="verify/proses/q109.json" label="Replay all six algorithms on this queue in Proses" />

## Choosing an algorithm {#choosing}

**Load.** Under light load the queue rarely holds more than one request, so every algorithm behaves like FCFS. Under heavy load SSTF gives short seeks but can starve a request, while SCAN and C-SCAN cannot.

**Deadlines.** Linux's [deadline scheduler](/disk-management-swap-space-and-raid#linux-schedulers) keeps the waiting requests sorted by block number and serves them in increasing order, much like C-LOOK, and also gives each one a deadline. When a request's deadline expires, it is served next, wherever it lies on the disk, so no request starves. For NVMe SSDs Linux uses [no reordering scheduler](/disk-management-swap-space-and-raid#nvm-scheduling) by default, since there is no seek to save. I/O schedulers inside the kernel are covered in [the kernel I/O subsystem](/the-kernel-io-subsystem#io-scheduling).

**File layout.** The requests depend on where files lie. A file stored in consecutive blocks produces nearby requests; a file whose blocks are linked by pointers, or listed in an index block, can be scattered over the whole disk. The [file-system chapter](/file-system-implementation-and-allocation#allocation) covers these allocation methods. Directories and index blocks are read on every open, so placing them in the middle cylinders, rather than at one end, shortens their average seek.

**Rotation.** All six algorithms consider only the seek, yet the rotational latency can be about as large, and only the drive knows which sector is under the head at a given moment. Modern drives therefore schedule internally: the operating system sends several requests at once and the drive picks the order. The operating system still orders requests for its own reasons, for example to serve a page-fault read before ordinary writes, or to make the file system's writes reach the disk in the order its consistency needs.

> [!PROSES] Practice in Proses
> - [Sweeps: SCAN, LOOK and the circular ones](proses:lesson/ms-sweep) walks through the four sweeping algorithms.
> - [C-SCAN, with the return](proses:exercise/ms-x-cscan) and [C-LOOK](proses:exercise/ms-x-clook) ask for the service order.
> - [Every policy on one queue](proses:topic/disk-arm-compare) runs all six on a queue you type.

<Quiz id="q8" />

## A last exercise {#last-exercise}

The head is at cylinder 50 and moving towards 199, and the queue is 35, 90, 130, 15, 145, with cylinders 0 to 199. Find the total head movement for FCFS, SSTF, SCAN, C-SCAN, LOOK and C-LOOK, and the best possible order.

> [!SOLUTION] Show solution
>
> | algorithm | path after 50 | total |
> |:--|:--|--:|
> | FCFS | 35, 90, 130, 15, 145 | 15 + 55 + 40 + 115 + 130 = 355 |
> | SSTF | 35, 15, 90, 130, 145 | 15 + 20 + 75 + 40 + 15 = 165 |
> | SCAN | 90, 130, 145, end 199, 35, 15 | 149 + 184 = 333 |
> | C-SCAN | 90, 130, 145, end 199, jump to 0, 15, 35 | 149 + 199 + 35 = 383 (184) |
> | LOOK | 90, 130, 145, 35, 15 | 95 + 130 = 225 |
> | C-LOOK | 90, 130, 145, jump to 15, 35 | 95 + 130 + 20 = 245 (115) |
>
> The best possible order is 165, going down first to 15 and then up to 145: $35 + 130$. On this queue SSTF happens to find it, because its first step already goes down. More problems of this kind are in [storage and I/O practice](/storage-and-io-practice#forward).

## Sources {#sources}

- A. Silberschatz, P. B. Galvin and G. Gagne, *Operating System Concepts*, 10th edition, chapter 11 (Mass-Storage Structure): disk structure, CLV and CAV, the LBA mapping, NVM devices, garbage collection, over-provisioning and the disk-scheduling algorithms.
- NVM Express Base Specification, the SMART / Health Information log page: percentage used, and data units written counted in thousands of 512-byte units.
- PCI Express Base Specification 4.0: 16 GT/s per lane and 128b/130b encoding. Serial ATA revision 3.0: 6 Gb/s with 8b/10b encoding.
- The Linux kernel documentation, block layer: the deadline I/O scheduler and the `none` scheduler for multi-queue devices.
