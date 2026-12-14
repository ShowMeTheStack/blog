---
title: "Free-Space Management, Performance, Recovery and Backup"
slug: "free-space-performance-and-recovery"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a file system records which blocks are free, how caching, read-ahead and write policies make it fast, and how fsck, journaling, copy-on-write and backups keep it correct after a crash. It ends with mounting, which joins many file systems into one tree."
tags: [operating-systems, file-systems, free-space, bitmap, trim, page-cache, fsck, journaling, copy-on-write, backup, mounting]
series: "Operating Systems"
series_order: 48
teaches: [bitmaps, free-lists-grouping-counting, trim, buffer-unified-cache, consistency-checking, journaling, cow-filesystems, backup-mounting]
mentions: [space-maps, inode-exhaustion, relatime, double-caching, hit-ratio, synchronous-writes, free-behind, read-ahead, e2fsck-passes, ordered-mode, snapshots, incremental-backup, mount-point, mount-table, path-walk]
prerequisites: [file-system-implementation-and-allocation]
merged_from: []
---

[The previous chapter](/file-system-implementation-and-allocation) showed how an inode leads to a file's blocks. This chapter covers how the file system knows which blocks are free, how it stays fast on slow devices, and how it survives a crash or a lost disk. It ends with mounting, which joins many file systems into one tree.

**Prerequisites:** [File-system implementation](/file-system-implementation-and-allocation) for inodes, the superblock and block groups, and [page replacement](/page-replacement) for LRU.

## Keeping track of free blocks {#free-space-list}

The file system keeps a **free-space list**, a record of every block that belongs to no file: creating a file takes blocks from it and deleting one returns them. Despite the name, it need not be a list. For each representation we ask how much space it takes and how fast it finds one or many free blocks.

The pictures and the first examples use one small disk of 40 blocks, 0 to 39, with 11 free: 19, 20, 21, 25 to 30, 35 and 38.

## Bit vectors {#bit-vectors}

A **bit vector**, or **bitmap**, keeps one bit per block. In the textbook convention 1 means free and 0 allocated; Linux ext4 uses the opposite, 1 for in use, so a bitmap problem must state its convention. The 40-block disk needs 40 bits, 5 bytes, however many blocks are free. The CPU reads the bitmap a word at a time, here 8 bits, so word 0 holds blocks 0 to 7 and word 2 holds blocks 16 to 23.

![The 40-block disk as five 8-bit words w0 to w4. Each cell shows its block number and its bit; the free blocks 19, 20, 21, 25 to 30, 35 and 38 have bit 1. Words w0 and w1 are zero and are skipped. Word w2 is 00011100, and its first 1 is at offset 3, which is block 19.](figures/bitmap-scan.svg)

*Figure 1. Finding the first free block: skip zero words, then find the first 1 in the first nonzero word.*

A word equal to 0 holds no free block, so one comparison skips 8 blocks. Words 0 and 1 are 0; word 2 is 00011100, and its first 1 is at offset 3. The first free block is

$$
\begin{aligned}
&(\text{bits per word}) \times (\text{zero words})\\
&\quad + \text{offset} = 8 \times 2 + 3 = 19.
\end{aligned}
$$

In the figure, block 0 of a word is its leftmost bit. Processors find the first set bit of a word in one instruction (TZCNT or LZCNT on x86, depending on which end holds the lowest block), and a 64-bit CPU skips 64 blocks per comparison. The scan is fast only while the bitmap is in memory.

The program below uses the ext4 convention, with bit $i$ of byte $j$ as block $8j + i$. To find the first 0 bit it inverts the byte and calls the GCC and Clang builtin `__builtin_ctz`, which counts trailing zeros and compiles to that instruction.

```c title="firstfree.c"
#include <stdint.h>
#include <stdio.h>

static uint8_t map[5] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF};  /* 1 = in use */

static int first_free(void)
{
    for (int j = 0; j < 5; j++) {
        if (map[j] == 0xFF)         /* 8 used blocks: skip the byte */
            continue;
        unsigned free_bits = (uint8_t)~map[j];
        return 8 * j + __builtin_ctz(free_bits);
    }
    return -1;                      /* no free block */
}

int main(void)
{
    const int freeb[] = {19, 20, 21, 25, 26, 27, 28, 29, 30, 35, 38};
    for (int k = 0; k < 11; k++)
        map[freeb[k] / 8] &= (uint8_t)~(1u << freeb[k] % 8);
    for (int n = 0; n < 4; n++) {
        int b = first_free();
        printf("allocate block %d\n", b);
        map[b / 8] |= (uint8_t)(1u << b % 8);
    }
    return 0;
}
```

It allocates blocks 19, 20, 21 and 25, since each allocation sets a bit before the next scan.

**Problem.** A 2 TiB disk has 4 KiB blocks. How large is its bitmap, and how large if one bit covers a cluster of 8 blocks?

> [!SOLUTION] Show solution
>
> 1. Blocks: $2^{41} / 2^{12} = 2^{29} = 536\,870\,912$.
> 2. One bit each: $2^{29} / 8 = 2^{26}$ bytes, which is 64 MiB, or $16\,384$ blocks of 4 KiB on disk.
> 3. One bit per 8-block cluster: 8 times fewer bits, 8 MiB.

A 64 MiB bitmap is a lot of memory, and it grows with the disk, whatever the files are. Clusters shrink it at the cost of [internal fragmentation](/files-and-access-methods#packing) in each file's last cluster.

> [!DEEPER] Going deeper: the bitmap in xv6
> The teaching kernel xv6 keeps a bitmap with the same bit order as the program above: a set bit means in use. [balloc()](xv6:kernel/fs.c#balloc) reads each bitmap block in turn and scans it bit by bit for the first clear bit, with no word skipping, since the disk is small. It sets the bit, records the changed bitmap block in the [log](#journaling), and zeroes the new block before returning it. [bfree()](xv6:kernel/fs.c#bfree) clears the bit and panics if the block was already free.

<Quiz id="q1" />

## Linked lists, grouping and counting {#lists-grouping-counting}

The other representations store the free blocks in the free space itself.

**Linked list.** Each free block holds the number of the next one, and the operating system keeps only the head, 19. Taking 3 blocks reads 19 to learn that 20 is next, then 20, then 21: three disk reads, and the head becomes 25. Walking the whole list reads all 11 blocks. The list needs no extra space. FAT needs no separate structure at all: a free cluster has the value 0 in the same table that chains each file's clusters.

**Grouping.** The first free block holds $n$ free addresses: the first $n - 1$ can be handed out, and the last names the next group block. With $n = 4$, block 19 holds 20, 21, 25 and 26; block 26 holds 27 to 30; block 30 holds 35 and 38. The group blocks themselves are handed out last. One read now yields 4 addresses. Early Unix file systems kept free blocks this way.

**Counting.** A deleted file returns its blocks together, so free blocks come in runs. Counting stores one (first block, count) entry per run: (19, 3), (25, 6), (35, 1) and (38, 1), 4 entries for 11 blocks, kept in a balanced tree for fast search. Long runs make it compact, as with extents; if every second block is free, every block is a run of its own.

![Three panels on the same free blocks. Top: a linked list from head 19 to 20, 21, 25 and on to 38 and nil. Middle: grouping with n = 4; block 19 holds 20, 21, 25 and 26, block 26 holds 27 to 30, block 30 holds 35 and 38, and the last entry of each full group points to the next group block. Bottom: counting with four entries (19, 3), (25, 6), (35, 1) and (38, 1).](figures/free-lists.svg)

*Figure 2. The same 11 free blocks as a linked list, as groups of 4 addresses, and as runs.*

Proses draws the same four records on a small disk of its own, with free space you can change, and counts the reads each record needs to hand out a request. Its disk is not the 40-block example, so its byte counts differ from the ones here.

<ProsesReplay input="verify/proses/free-holes.json" label="Replay the four free-space records in Proses" />

**Problem.** Blocks are 4 KiB and addresses 4 bytes. How many free blocks does one group block list, and how many reads find 1000 free blocks with a linked list and with grouping?

> [!SOLUTION] Show solution
>
> 1. A group block holds $4096 / 4 = 1024$ addresses: 1023 free blocks and the next group block.
> 2. A list block names only its successor, so 1000 blocks need 1000 reads.
> 3. One read of a group block yields 1023 addresses, more than 1000: 1 read.

**Problem.** On the 2 TiB disk with its 64 MiB bitmap, counting entries take 8 bytes. How large is the counting structure on a new disk, and when every second block is free? Up to how many runs is counting smaller?

> [!SOLUTION] Show solution
>
> 1. A new disk is one run: 8 bytes, against 64 MiB.
> 2. With every second block free there are $2^{29} / 2 = 2^{28}$ runs, and $2^{28} \times 8 = 2^{31}$ bytes, 2 GiB, which is 32 times the bitmap.
> 3. Equal size when runs $\times\, 8 = 2^{26}$, at $2^{23} = 8\,388\,608$ runs; with fewer runs counting is smaller, with more the bitmap is.

A bitmap's size is fixed by the disk; a counting structure's size depends on how fragmented the free space is.

### Space maps in ZFS {#space-maps}

ZFS joins many disks into one **pool**, too large for an in-memory bitmap, and freeing a big file would touch bits all over it. ZFS divides the pool into a few hundred **metaslabs**, each with a **space map**: a log, appended at its end, of every allocation and free in counting form. To allocate in a metaslab, ZFS replays its log into a balanced tree of free runs in memory, where adjacent runs merge into one entry. When the on-disk log grows much longer than the tree it describes, ZFS **condenses** it by writing the tree out as a new, short log. The log is updated inside ZFS transactions, which reach the disk completely or not at all.

**Problem.** A metaslab has blocks 0 to 99, all free. Its log is: alloc 0 40, alloc 50 30, free 10 15, alloc 85 10, free 50 10, alloc 10 5, where "alloc 0 40" means blocks 0 to 39. What is free at the end?

> [!SOLUTION] Show solution
>
> | Entry | Free runs | Blocks |
> |:--|:--|--:|
> | alloc 0 40 | 40–99 | 60 |
> | alloc 50 30 | 40–49, 80–99 | 30 |
> | free 10 15 | 10–24, 40–49, 80–99 | 45 |
> | alloc 85 10 | 10–24, 40–49, 80–84, 95–99 | 35 |
> | free 50 10 | 10–24, 40–59, 80–84, 95–99 | 45 |
> | alloc 10 5 | 15–24, 40–59, 80–84, 95–99 | 40 |
>
> 1. "alloc 85 10" takes 85 to 94 from inside 80–99, which splits in two.
> 2. "free 50 10" returns 50 to 59, adjacent to 40–49, and the tree keeps one run 40–59.
> 3. Free at the end: 15–24, 40–59, 80–84 and 95–99, $10 + 20 + 5 + 5 = 40$ blocks in 4 entries.

> [!PROSES] Practice in Proses
> - [Remembering the free blocks](proses:lesson/fi-free) compares the bitmap, the list, grouping and counting on one disk, in space and in reads.
> - [The same player with other patterns](proses:topic/fsi-free) lets you choose two long runs, then scattered single blocks, and watch what counting costs.
> - [Four records of the same free blocks](proses:exercise/fi-x-free-table) asks you to write all four records for one set of free blocks.

## The ext4 block bitmap on a real image {#ext4-bitmap}

A file-system image is an ordinary file holding a whole file system; `dumpe2fs` prints its superblock and group descriptors, `debugfs` reads and changes it, and `xxd` prints bytes in hex. Below, a 64 MiB ext4 image with 4 KiB blocks has 16 384 blocks, all in group 0, and the files `f10` and `g5` hold 10 and 5 blocks of random bytes.

```console
$ mkfs.ext4 -q -b 4096 bm.img 64M
$ dumpe2fs bm.img 2>/dev/null |
>   grep -E 'at [0-9]|^  Free b' | cut -d, -f1
  Primary superblock at 0
  Reserved GDT blocks at 2-8
  Block bitmap at 9 (+9)
  Inode bitmap at 25 (+25)
  Inode table at 41-1064 (+41)
  Free blocks: 2097-16383
$ xxd -s 0x9100 -l 8 bm.img
00009100: ffff ffff ffff 0100                      ........
$ debugfs -w -R 'write f10 f' bm.img 2>/dev/null
Allocated inode: 13
$ debugfs -R 'blocks f' bm.img 2>/dev/null
2097 2098 2099 2100 2101 2102 2103 2104 2105 2106
$ xxd -s 0x9100 -l 8 bm.img
00009100: ffff ffff ffff ff07                      ........
$ debugfs -w -R 'write g5 g' bm.img 2>/dev/null
Allocated inode: 14
$ debugfs -w -R 'rm f' bm.img 2>/dev/null
$ debugfs -R 'blocks g' bm.img 2>/dev/null
2107 2108 2109 2110 2111
$ xxd -s 0x9100 -l 8 bm.img
00009100: ffff ffff ffff 01f8                      ........
```

Block 0 is the superblock, block 1 the [group descriptors](/file-system-implementation-and-allocation#real-ext4) (where each group's bitmaps and inode table are), and blocks 2 to 8 room for that table to grow. Block 9 is the block bitmap and block 25 the inode bitmap; the blocks between are reserved for future groups' bitmaps. The inode table holds 16 384 inodes of 256 bytes, $16\,384 \times 256 / 4096 = 1024$ blocks, 41 to 1064. Blocks 1065 to 2096 hold the journal and the first directories, and blocks 2097 to 16 383, $16\,383 - 2097 + 1 = 14\,287$ blocks, are free. `dumpe2fs` prints free blocks in counting form.

Offset 0x9100 is $9 \times 4096 + 256$, byte 256 of the bitmap. Byte $j$ covers blocks $8j$ to $8j + 7$, so bytes 256 to 261 (all ff) mark blocks 2048 to 2095 used.

**Problem.** In the fresh image, byte 262 is 01. Which blocks does it describe, and which are free?

> [!SOLUTION] Show solution
>
> 1. 01 in hex is 0000 0001 in binary: only bit 0 is set.
> 2. Byte 262 covers blocks $8 \times 262 = 2096$ to 2103, bit $i$ being block $2096 + i$.
> 3. In ext4 a 1 means in use, so 2096 is in use and 2097 to 2103 are free, as `Free blocks: 2097-16383` says.

Writing `f` takes the first ten free blocks, 2097 to 2106: byte 262 becomes ff and byte 263 becomes 07, binary 00000111 (blocks 2104 to 2106), $7 + 3 = 10$ new bits. After `g` takes 2107 to 2111 and `f` is deleted, byte 262 is 01 again and byte 263 is f8, 11111000: 2104 to 2106 are free and the high five bits are `g`. The free space is now two runs, 2097–2106 and 2112–16383.

## Telling the device: TRIM {#trim}

Deleting a file changes only the file system's records. Flash memory, however, cannot overwrite a page in place; it must erase first, and only whole erase blocks of many pages. An SSD writes new data elsewhere, and its **garbage collection** later copies the valid pages out of an erase block and erases it ([mass storage](/storage#ftl)). Not knowing that a deleted file's blocks are dead, the drive keeps copying them, which costs time and wears the flash.

**TRIM** tells the device that a range of blocks is free. SATA calls it TRIM, SCSI UNMAP and NVMe Deallocate. Linux sends it on every delete with the `discard` mount option, or for all free space at once with `fstrim`, which Ubuntu runs weekly from a timer; ext4 remembers which block groups it has trimmed and skips them until blocks there are freed again.

An image file shows the effect. It is sparse, so never-written blocks take no space, and a file deleted inside it keeps its space on the outer disk until the free blocks are discarded, which for a file means punching holes. `du -k` prints the space really used, and `e2fsck -E discard` discards all free blocks.

```console
$ mkfs.ext4 -q -b 4096 tr.img 256M
$ du -k tr.img
312	tr.img
$ debugfs -w -R 'write big big' tr.img 2>/dev/null
Allocated inode: 13
$ du -k tr.img
153912	tr.img
$ debugfs -w -R 'rm big' tr.img 2>/dev/null
$ du -k tr.img
153912	tr.img
$ e2fsck -fy -E discard tr.img >/dev/null 2>&1
$ du -k tr.img
312	tr.img
```

The 150 MiB file `big` is 153 600 KiB plus metadata. After `rm` the image is empty inside, but only the discard returns the space, as TRIM does for an SSD.

## Running out of inodes {#inode-exhaustion}

Every file also needs an [inode](/file-system-implementation-and-allocation#on-disk), even an empty one. ext4 creates all its inodes at `mkfs` time, one per so many bytes or a fixed number, and tracks free ones in the inode bitmap. Running out of blocks or of inodes gives the same error, `ENOSPC`, "No space left on device", and millions of tiny files can exhaust the inodes while most blocks are free. `df` reports blocks and `df -i` inodes. XFS and btrfs create inodes as needed.

**Problem.** A 16 MiB ext4 image has 4 KiB blocks, one inode per 256 KiB, and 256-byte inodes; inodes 1 to 12 are taken at creation. How many inodes are there, how many blocks does the inode table fill, and how many empty files fit?

> [!SOLUTION] Show solution
>
> 1. $16\,384\ \text{KiB} / 256\ \text{KiB} = 64$ inodes.
> 2. $64 \times 256 = 16\,384$ bytes, which is 4 blocks.
> 3. $64 - 12 = 52$ empty files. The 53rd fails however many blocks are free. Inodes 1 to 10 are reserved (2 is the root directory, 8 the journal), 11 is `lost+found`, and 12 is the orphan file, which lists files deleted while still open.
>
> The trap is dividing free space by a file size: an empty file needs an inode and no data block.

Here `-i 262144` asks for one inode per 256 KiB, and `debugfs` creates empty files `f1` to `f60` until the first failure.

```console
$ mkfs.ext4 -q -b 4096 -i 262144 in.img 16M
$ dumpe2fs -h in.img 2>/dev/null | grep -E '^Inode c|^Free'
Inode count:              64
Free blocks:              3025
Free inodes:              52
$ : > empty
$ for i in $(seq 60); do echo "write empty f$i"; done > mk.cmd
$ debugfs -w -f mk.cmd in.img 2>&1 | grep -B1 -m1 Could
debugfs: write empty f53
write: Could not allocate inode in ext2 filesystem
$ dumpe2fs -h in.img 2>/dev/null | grep -E '^Inode c|^Free'
Inode count:              64
Free blocks:              3025
Free inodes:              0
```

File 53 fails with 3025 blocks free, yet existing files can still grow. Removing one empty file frees an inode, and a 5 MiB file then fits, leaving $3025 - 1280 = 1745$ blocks.

<Quiz id="q2" />

## Efficiency: what the metadata costs {#efficiency}

How metadata is laid out decides what bookkeeping costs.

- **Preallocated inodes.** Unix spreads inodes over the disk in advance so data sits near its inode, but an empty volume has spent that space.
- **Cluster size.** Large clusters suit large files but waste the end of small ones; BSD Unix split a file's last block into small **fragments**.
- **Pointer size.** 32-bit block numbers with 4 KiB blocks reach $2^{32} \times 2^{12} = 2^{44}$ bytes, only 16 TiB; 64-bit numbers enlarge every inode and index block.
- **Fixed tables.** Old kernels had fixed-size process and open-file tables that wasted memory or filled up; today's grow as needed.

**Access times.** If every read updates the last-access time in the inode, every read also writes the inode. Linux mounts with `relatime` by default: the access time is written only if it is older than the [modification or change time](/files-and-access-methods#stat), or over a day old. (Modification time changes with the data, change time with the inode.) `noatime` stops these writes and `strictatime` writes on every read.

## The page cache and the unified buffer cache {#unified-cache}

Speed comes mostly from [caching](/the-kernel-io-subsystem#caching) in main memory. Older systems had two caches: a **buffer cache** of disk blocks, used by `read()` and `write()`, and a **page cache** of file pages, used by [memory-mapped files](/memory-mapped-files-and-kernel-memory#mmap). Mapped data went into the page cache and was then written through the buffer cache.

This **double caching** keeps the same data twice, copies it between the caches, and corrupts the file if the copies disagree. If program A maps a 600 MB file and program B reads it with `read()`, separate caches use $600 + 600 = 1200$ MB. A **unified buffer cache**, one page cache for `read()`, `write()` and `mmap()`, uses 600 MB, and both programs see the same pages. Linux has one page cache: the program below stores through a shared mapping and reads the bytes back with `pread()`, without `msync()`, the call that pushes mapped pages to the file.

```c title="onecache.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

int main(void)
{
    int fd = open("shared.txt", O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "hello, cache", 12) != 12)
        return 1;
    char *p = mmap(NULL, 12, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED)
        return 1;
    memcpy(p, "HELLO", 5);              /* a store into the mapping */
    char buf[13] = {0};
    if (pread(fd, buf, 12, 0) != 12)    /* read() path, no msync */
        return 1;
    printf("read() sees: %s\n", buf);
    munmap(p, 12);
    close(fd);
    return 0;
}
```

It prints `read() sees: HELLO, cache`: both paths use the same page.

> [!DEEPER] Going deeper: double caching with a loop device
>
> A **loop device** is a block device whose blocks live in a file, so a file system image can be mounted. The inner file system caches a file's pages, and the outer one caches the same bytes again as pages of the image: a 64 MiB file read inside the image fills about 64 MiB of each cache. With `losetup --direct-io=on` the loop device bypasses the outer page cache, and the data is in memory once.

> [!DEEPER] Going deeper: the buffer cache in xv6
> xv6 has a single cache of disk blocks, so no second cache can disagree with it. [bget()](xv6:kernel/bio.c#bget) walks the list of buffers for the requested block and returns it if it is there; otherwise it recycles the least recently used buffer that nobody holds and marks it not valid. [bread()](xv6:kernel/bio.c#bread) reads the block from the disk into a buffer that is not valid, and [brelse()](xv6:kernel/bio.c#brelse) puts a released buffer at the most recently used end of the list. This is the LRU policy of [page replacement](/page-replacement), applied to blocks.

## Cache hits and misses {#hit-ratio}

A read that finds its page in the cache is a **hit**; one that must go to the device is a **miss**.

> [!REALRUN] On a real machine
>
> On a desktop with an NVMe SSD, a C program read 10 000 random 4 KiB blocks of a 256 MiB file with read-ahead off, first after evicting the file from the page cache, then with it cached:
>
> ```text
> miss: 10000 reads of 4 KB in 448.8 ms = 44.88 us per read
> hit:  10000 reads of 4 KB in 20.1 ms = 2.01 us per read
> ```
>
> The cached reads were about 22 times faster. Repeated runs gave 45 to 68 µs per miss and 1.2 to 2 µs per hit.

**Problem.** A hit takes 2 µs and a miss 45 µs. What is the average read time at 90% hits, and what hit ratio gives an average of 3 µs?

> [!SOLUTION] Show solution
>
> 1. Weight each time by how often it occurs:
>
>    $$
>    \begin{aligned}
>    T &= h\,t_{\text{hit}} + (1-h)\,t_{\text{miss}}\\
>    &= 0.9 \times 2 + 0.1 \times 45\\
>    &= 1.8 + 4.5 = 6.3\ \mu\text{s}.
>    \end{aligned}
>    $$
>
> 2. Set $T = 3$:
>
>    $$
>    \begin{aligned}
>    2h + 45(1-h) &= 3\\
>    45 - 43h &= 3\\
>    h &= 42/43 \approx 0.977.
>    \end{aligned}
>    $$
>
>    At least 97.7% of reads must hit.
>
> The trap is the plain mean of 2 and 45, 23.5 µs.

The 10% of misses contribute 4.5 of the 6.3 µs; misses decide the average, as in the effective access time of [paging with a TLB](/paging-and-the-tlb#emat).

<Quiz id="q3" />

## Synchronous and asynchronous writes {#sync-writes}

An **asynchronous** write copies data into the cache and returns. A **synchronous** write returns once the data is on the device, as database commits and older file systems' metadata require. A program asks for it with the `O_SYNC` flag of `open()`, which makes every `write()` wait, or with `fsync()`, which writes the file's changed data now.

Changed data not yet on the device is [**dirty**](/the-kernel-io-subsystem#caching). By default Linux's flusher threads wake every 5 seconds and write back dirty data older than 30 seconds, so a crash can lose about the last 30 seconds of asynchronous writes.

> [!REALRUN] On a real machine
>
> On the same desktop, a program wrote 1000 records of 4 KiB to a file on the SSD, normally and with `O_SYNC`:
>
> ```text
> async: 1000 writes of 4 KB in 3.3 ms = 3.3 us per write
> O_SYNC: 1000 writes of 4 KB in 711.5 ms = 711.5 us per write
> ```
>
> That is a factor of about 216: a 500-record log takes about 1.65 ms one way and about 356 ms the other, but each `O_SYNC` record survives a crash. On tmpfs, which has no device, a similar test took about 1 µs or less per write in both modes.

## Free-behind and read-ahead {#free-behind-read-ahead}

Sequential access defeats [LRU](/page-replacement#lru). Take 4 frames, two holding another program's hot pages H1 and H2 (H1 older), while a program reads blocks b1 to b6 of a file once, in order.

| Read | LRU | Free-behind |
|:--|:--|:--|
| b1 | H1 H2 b1 – | H1 H2 b1 – |
| b2 | H1 H2 b1 b2 | H1 H2 b2 – |
| b3 | b3 H2 b1 b2 | H1 H2 b3 – |
| b4 | b3 b4 b1 b2 | H1 H2 b4 – |
| b5 | b3 b4 b5 b2 | H1 H2 b5 – |
| b6 | b3 b4 b5 b6 | H1 H2 b6 – |

LRU evicts the hot pages to keep b3 to b6, which will not be read again. **Free-behind** frees a page as soon as the next is requested, so the file uses one frame and the hot pages survive. Its partner, **read-ahead**, reads the next several pages of a sequential file in one request and caches them before they are asked for.

**Problem.** A program reads a 64 MiB file with 4 KiB `read()` calls. How many device reads are needed without read-ahead, and with a 128 KiB window?

> [!SOLUTION] Show solution
>
> 1. Without read-ahead every call misses: $64\ \text{MiB} / 4\ \text{KiB} = 16\,384$ reads.
> 2. Each 128 KiB request brings $128 / 4 = 32$ pages, so the next 31 calls hit: $64\ \text{MiB} / 128\ \text{KiB} = 512$ reads, 32 times fewer.

Counted on Linux with a 128 KiB window, the 16 384 calls caused 517 device reads with read-ahead and 16 384 without; the extra 5 come from a smaller starting window that grows.

> [!DEEPER] Going deeper: how Linux protects hot pages
>
> Linux does not free behind by default. Its page cache keeps an inactive and an active list: a page read once enters the inactive list and is promoted only if used again, so a streamed file is evicted from the inactive list while hot pages stay on the active one. A program can also declare its pattern with `posix_fadvise()`: `POSIX_FADV_SEQUENTIAL` enlarges read-ahead, `POSIX_FADV_RANDOM` disables it, and `POSIX_FADV_DONTNEED` drops a range from the cache.

<Quiz id="q4" />

## What a crash leaves behind {#crash-consistency}

[Creating a file](/file-system-implementation-and-allocation#in-memory) changes five blocks: the inode bitmap, the inode, the directory block, the block bitmap and the data block, and the cache writes them back in any order. If power fails when only the directory and data blocks are on disk, the directory names an inode that is free on disk. Other orders leave a **leak**, a used-marked block that no file owns, or an inode whose blocks are marked free and may go to another file.

So the superblock has a state flag. ext4 without a journal sets it to "not clean" at mount and back to "clean" at a clean unmount; finding "not clean" at boot means the volume must be checked before use.

Proses lets you choose an operation (an append, a create, an unlink or a mkdir), the order in which its writes reach the disk, and the write after which the power fails, and then runs `fsck` on what is left. If the inode is written first and the power fails right after it, the inode names a block that the bitmap still calls free.

<ProsesReplay input="verify/proses/crash-order.json" label="Replay a crash after the inode write in Proses" />

## The consistency check: fsck {#fsck}

A **consistency check**, `fsck` on Unix, reads all the metadata, compares records of the same facts, and repairs disagreements, taking hours on large disks. With linked allocation a chain can be rebuilt from the directory entry; if an indexed file's inode is lost, nothing says which blocks were its. Older Unix systems wrote metadata synchronously in a deliberate order, so a crash left only repairable damage such as a leak.

The ext2, ext3 and ext4 version, `e2fsck`, runs five named passes, each comparing two records of one fact.

- **Pass 1** reads every inode, notes the blocks in use, and checks sizes.
- **Pass 2** checks that every directory entry names an inode in use.
- **Pass 3** checks that every directory is reachable from the root.
- **Pass 4** checks that each [link count](/directories-links-and-file-protection#deleting-shared-files) equals the number of names; an inode in use with no name goes to `lost+found`.
- **Pass 5** makes the bitmaps and free counts match what passes 1 to 4 found.

**Problem.** After a crash, one directory holds entries a and c naming inode 3, b naming inode 5, and d naming inode 7. Inode 3 has blocks 20 and 21 and link count 1; inode 4 has block 22; inode 5 has block 23; inode 7 is not in use. The block bitmap marks 20, 21, 22 and 24 used and 23 free. What does `fsck` do?

> [!SOLUTION] Show solution
>
> 1. **Pass 1** reads inodes 3, 4 and 5 and notes blocks 20 to 23 as used.
> 2. **Pass 2** removes entry d, because inode 7 is not in use.
> 3. **Pass 3** finds nothing in a single directory.
> 4. **Pass 4** sets inode 3's count to 2, since it has two names; otherwise deleting one name would free a file that still has another. Inode 4 is in use with no name, so it is linked into `lost+found`.
> 5. **Pass 5** marks block 23 used, since it is used but marked free and could be given to a second file, and frees block 24, a leak.
>
> The trap is thinking that `fsck` recovers data. It only makes the metadata consistent.

The same damage can be made in a real image. `ck.img` holds files a, b and x in inodes 12, 13 and 14, with data in blocks 9, 10 and 11; inode 15 was used and freed. The `debugfs` commands in `dmg.cmd` add a name c for a without raising its link count, remove the name x but leave its inode, add an entry d for the free inode 15, mark b's block 10 free, and mark the unused block 20 used. With `-n`, `e2fsck` answers "no" to every question and only reports.

```console
$ cat dmg.cmd
ln a c
unlink x
ln <15> d
freeb 10
setb 20
$ debugfs -w -f dmg.cmd ck.img >/dev/null 2>&1
$ e2fsck -fn ck.img 2>/dev/null
Pass 1: Checking inodes, blocks, and sizes
Pass 2: Checking directory structure
Entry 'd' in / (2) has deleted/unused inode 15.  Clear? no

Pass 3: Checking directory connectivity
Pass 4: Checking reference counts
Inode 12 ref count is 1, should be 2.  Fix? no

Unattached inode 14
Connect to /lost+found? no

Pass 5: Checking group summary information
Block bitmap differences:  +10 -20
Fix? no


ck.img: ********** WARNING: Filesystem still has errors **********

ck.img: 14/32 files (0.0% non-contiguous), 15/2048 blocks
```

Inode 12 plays inode 3, inode 14 plays inode 4, and in pass 5 `+10` means "should be marked used" and `-20` "should be marked free". With `-y`, `e2fsck` makes all four repairs and files inode 14 in `lost+found` as `#14`; a third run finds nothing.

<Quiz id="q5" />

## Journaling {#journaling}

A better remedy came from databases. The metadata changes of an operation form a **transaction**, written in order to a **journal** area and followed by a **commit record**. The commit record is written only after the logged blocks are on the device, with a cache flush between, because a disk may reorder writes and a commit record that arrived first would vouch for garbage. Once the commit record is on disk the transaction is **committed**. In the simplest design each system call waits for its commit; ext4 instead gathers the operations of up to 5 seconds into one transaction, so a call returns at once and `fsync()` forces the commit. Later the **checkpoint** writes the blocks to their home locations and frees that part of the circular journal. After a crash, recovery replays committed transactions in order and ignores the rest, in seconds where `fsck` takes hours, and sequential journal writes are fast in normal operation too.

In Figure 3, **D** is a descriptor block naming the home block of each following logged block, **M** a logged metadata block and **C** a commit record. The **head** is where the next block goes, and the **tail** is the oldest transaction not yet checkpointed.

![Four rows show an 8-block journal. T1 writes D1, two metadata blocks and C1 in blocks 0 to 3, with the tail at 0 and the head at 4. T2 adds D2, one metadata block and C2 in blocks 4 to 6, and the head moves to 7. After T1 is checkpointed, blocks 0 to 3 are free and the tail moves to 4. T3 writes D3 in block 7 and wraps to blocks 0, 1 and 2 for two metadata blocks and C3; the head is at 3. A crash now replays from the tail, T2 then T3.](figures/journal-ring.svg)

*Figure 3. Transactions in an 8-block circular journal. A checkpoint moves the tail and frees space.*

**Problem.** Block 40 holds A1, block 41 B1 and block 55 C0. The journal holds T8, writing A2 to 40 and B2 to 41, committed; T9, writing A3 to 40 and C1 to 55, committed; and T10, writing B3 to 41, with no commit record. What do the three blocks hold after recovery?

> [!SOLUTION] Show solution
>
> 1. T8 and T9 have commit records; T10 does not.
> 2. Replay T8: block 40 becomes A2, block 41 B2.
> 3. Replay T9: block 40 becomes A3, since T9 came later, and block 55 C1.
> 4. Skip T10, so block 41 stays B2. In a journal like ext4's an uncommitted transaction never reached its home blocks, so nothing is undone.
> 5. Result: A3, B2, C1.
>
> Reverse order would leave the older A2 in block 40, and applying T10 would expose half an operation. A crash during recovery is harmless: replaying again writes the same blocks and gives the same result.

ext4's default **ordered** mode journals only metadata and writes a file's data blocks home before its metadata commits, so metadata never points at garbage. After a crash the superblock says "needs recovery", and the next mount replays the journal. An **orphan list** records files deleted while still open, freed at the last close; after a crash, recovery frees them. Without a journal such a file shows up in `e2fsck` as a deleted but allocated inode with leaked blocks.

Proses cuts the power after every write of an overwrite that spans two blocks, in each journaling mode, replays the journal and judges what the file then holds. In ordered mode one cut point leaves the file half old and half new; data journaling leaves none.

<ProsesReplay input="verify/proses/journal-overwrite.json" label="Replay a cut in an ordered-mode overwrite in Proses" />

> [!DEEPER] Going deeper: what the journal does not promise
>
> Ordered mode protects the file system's structure; the contents of a file being rewritten are the program's responsibility. A classic interview question is how to replace a file atomically: write the new contents to a temporary file in the same directory, `fsync()` it, `rename()` it over the old name, and `fsync()` the directory. `rename()` replaces the name in one step, so after a crash the name refers to the old file or the complete new one. ext4 also offers `data=journal`, which journals data too and writes it twice, and `data=writeback`, which drops the ordering of data before metadata.

> [!DEEPER] Going deeper: the log in xv6
> xv6 has a journal of its own, simpler than ext4's. A file-system call brackets its work with [begin_op()](xv6:kernel/log.c#begin_op) and [end_op()](xv6:kernel/log.c#end_op), and every block it changes goes through [log_write()](xv6:kernel/log.c#log_write), which only notes the block number. When the last running call ends, [commit()](xv6:kernel/log.c#commit) copies the changed blocks into the log with [write_log()](xv6:kernel/log.c#write_log), then writes the log header with [write_head()](xv6:kernel/log.c#write_head). That header write is the commit point; xv6 has no separate commit record. [install_trans()](xv6:kernel/log.c#install_trans) then copies each block to its home location and a final header write empties the log. At boot, [recover_from_log()](xv6:kernel/log.c#recover_from_log) reads the header: if it names blocks, they are installed, and an empty header means there is nothing to replay. xv6 logs data blocks as well as metadata and checkpoints at once, and since the log holds whole blocks, replaying it twice gives the same result.

<Quiz id="q6" />

> [!PROSES] Practice in Proses
> - [Checkpoint and replay, round the log](proses:topic/fsi-checkpoint) lets the log wrap and cuts the power with committed transactions still waiting; replay redoes them in order.
> - [Journaling](proses:lesson/fi-journal) compares writeback, ordered and data journaling, with exercises on what a cut leaves behind.
> - [Three orders, two cut points](proses:exercise/fi-x-fsck-table) asks what `fsck` finds for each order of writes and each cut.
> - [Crash: no journal, fsck finds a block marked free](proses:setup/fs/8) is a file-system lab setup where the power fails after the inode write and `fsck` sees a used block marked free.

## Copy-on-write file systems {#copy-on-write}

Another approach never overwrites a block in place. The file system is a tree with a **live pointer** to its root. When data block D3 changes, its new contents go to a free block, D3′; its parent I2 must point there, so it gets a new copy I2′, and so does the root. One write, issued after the new blocks are on the device, then moves the live pointer to the new root R′. A crash leaves either the old tree or the new one, each complete, so no consistency check is needed. Keeping the old root gives a **snapshot**, which shares all unchanged blocks with the live tree.

![A tree with root R, indirect blocks I1 and I2, and data blocks D1, D2 under I1 and D3, D4 under I2. Changing D3 writes D3 prime, a new I2 prime that points to D4 and D3 prime, and a new root R prime that points to I1 and I2 prime; these three blocks are green. The live pointer moves to R prime, and the old root R remains as a snapshot sharing I1, D1, D2 and D4.](figures/cow-tree.svg)

*Figure 4. Changing one data block copies the path from that block to the root, here 3 new blocks.*

NetApp's WAFL (Write Anywhere File Layout), ZFS and btrfs work this way; [the next chapter](/vfs-nfs-and-modern-file-systems) looks at [ZFS](/vfs-nfs-and-modern-file-systems#zfs) and [btrfs](/vfs-nfs-and-modern-file-systems#btrfs) in detail.

Proses runs an overwrite on a copy-on-write disk: it writes the three new blocks first and the single root write last. Cut the power before that last write and the old tree mounts whole, with nothing to repair.

<ProsesReplay input="verify/proses/cow-crash.json" label="Replay a crash before the root write in Proses" />

**Problem.** A root points to 64 indirect blocks, which point to data blocks. After a snapshot, 2 data blocks change. How many new blocks are written if both are under one indirect block, and if under different ones?

> [!SOLUTION] Show solution
>
> 1. One parent: 2 data, 1 indirect, 1 root, so 4.
> 2. Different parents: 2 data and 2 indirect blocks; the root lies on both paths but is copied once, so 5.
>
> The snapshot keeps the 4 or 5 old blocks, as much as changed. A snapshot copies nothing, yet even a small change rewrites the path to the root.

<Quiz id="q7" />

> [!PROSES] Practice in Proses
> - [Copy-on-write trees and checksums](proses:topic/fsi-cow) offers an overwrite, an append, a delete and a snapshot, with a flipped bit that a checksum catches.
> - [COW: crash before the flip](proses:setup/fs/22) is a file-system lab setup that cuts the power after the new blocks and before the root moves.
> - [Before the flip](proses:exercise/fi-x-cow-crash) asks which tree a crash before the root write leaves.

## Backup and restore {#backup}

Disks fail and people delete files, so data must also be copied to other media. A **full backup** copies everything; an **incremental backup** copies what changed since the previous backup. A cycle of N days takes a full backup on day 1 and incremental ones after it, then starts again. A restore applies the full backup and then every incremental in order. A larger N copies less each day but needs more media to restore, and some full backups should be kept for ever.

**Problem.** With N = 7, medium M1 holds day 1's full backup and M2 to M7 the incrementals of days 2 to 7. The disk fails after day 6's backup: which media are needed? A file created on day 3 and deleted on day 4: until when can it be restored?

> [!SOLUTION] Show solution
>
> 1. M1, then M2 to M6 in order, 6 media. Each incremental holds one day's changes, so none can be skipped.
> 2. The file did not exist at day 2's backup and was gone by day 4's, so it is only on M3.
> 3. Days 8, 9 and 10 reuse M1, M2 and M3, so after day 10's backup the file is gone for good. That is why some full backups leave the cycle.

GNU `tar` makes incremental backups with `--listed-incremental`, whose snapshot file records what was saved and when. The flags are `c` create, `x` extract, `v` list and `f` archive file; `proj` holds `main.c`, `notes.txt` and a `Makefile`.

```console
$ tar -cvf day1.tar --listed-incremental=snap proj
tar: proj: Directory is new
proj/
proj/Makefile
proj/main.c
proj/notes.txt
$ echo v2 > proj/notes.txt; rm proj/Makefile
$ tar -cvf day2.tar --listed-incremental=snap proj
proj/
proj/notes.txt
$ tar -tvv --incremental -f day2.tar | grep '^[NY] '
N main.c
Y notes.txt
$ mkdir r && cd r
$ tar -xf ../day1.tar --listed-incremental=/dev/null
$ tar -xvf ../day2.tar --listed-incremental=/dev/null
proj/
tar: Deleting ‘proj/Makefile’
proj/notes.txt
$ ls proj; cat proj/notes.txt
main.c
notes.txt
v2
```

The day-2 archive stores only `notes.txt`. Its directory record lists day 2's names, Y if stored in this archive and N if in an earlier one; the absent `Makefile` is deleted on extraction. With `/dev/null` as snapshot file, `tar` applies deletions without keeping a snapshot.

> [!DEEPER] Going deeper: differential backups and snapshots
>
> A **differential** backup copies everything changed since the last full backup. It grows each day, but a restore needs only two media, the full and the latest differential. Interviewers also ask whether snapshots are backups: a copy-on-write snapshot lives on the same disks as the data, so it undoes a mistaken delete, but a failed disk or pool takes the snapshots with it.

## Mounting: many file systems, one tree {#mounting}

Users see one tree from `/`, built from many file systems. ext4 on a partition and vfat on a USB stick live on block devices; tmpfs keeps files in RAM and proc shows kernel data as files, so neither needs a device; NFS, the Network File System, keeps files on another machine. Linux's `/proc/filesystems` marks device-less types `nodev`, among them sysfs, overlay and FUSE, which runs a file system in a user process.

**Partitions.** A disk is divided into **partitions**, listed in a table at its start ([disk management](/disk-management-swap-space-and-raid#formatting)). A small vfat partition holds the boot loader, which reads just enough of a file system to load the kernel, and may offer several operating systems (dual boot). The root partition, mounted first, holds the kernel and system files. A partition with a file system is **cooked**; a **raw** one is used directly, by swap space or some databases. Before mounting, the OS checks the superblock, and a damaged volume needs `fsck` first.

**Mount points.** Mounting attaches a file system's tree at a directory, the **mount point**: with `sdb1` mounted on `/home`, `/home/ana/notes.txt` is a file on `sdb1`, and the user cannot tell. A mount needs a device, a mount point and usually a type. The rules differ between systems.

- Files already in the mount point are hidden until unmount; some systems refuse to mount over a non-empty directory.
- Some systems allow one file system at several mount points.
- In Unix and Linux any directory can be a mount point; a list such as `/etc/fstab` is mounted at boot.
- Windows gives each volume a drive letter such as `C:`, and can also mount one on a directory.
- macOS mounts a newly attached disk under `/Volumes` automatically.

Merging two directories is the job of a **union mount**, such as Linux's overlay file system, which container systems like Docker use.

**The mount table.** The kernel flags the in-memory copy of the mount-point directory (on Unix its inode, on Linux its [**dentry**](/vfs-nfs-and-modern-file-systems#vfs-objects), the in-memory object for one directory name); the disk is unchanged, so volumes are remounted after a reboot. A **mount table** has one entry per mounted file system, with the device, the mount point, the type and a pointer to its superblock, from which its root directory is found. A path walk that reaches a flagged directory follows the table to the mounted root; `..` at that root goes back to the mount point and then to its parent. On Linux, `findmnt` prints the table from `/proc/self/mountinfo`.

**Problem.** File system A (ext4 on `sda2`) is mounted on `/`, B (ext4 on `sdb1`) on `/home`, and C (a vfat stick) on `/home/ana/usb`. Follow `/home/ana/usb/trip/../../notes.txt`: which file system handles each name, where are the crossings, and where is the file?

> [!SOLUTION] Show solution
>
> 1. `/`: an absolute path starts in A.
> 2. `home` is found in A and is flagged, so the walk moves to B's root: crossing 1.
> 3. `ana` is a directory in B.
> 4. `usb` is in B and is a mount point, so the walk moves to C's root: crossing 2.
> 5. `trip` is a directory on the stick.
> 6. The first `..` goes from `trip` to C's root, still in C.
> 7. The second `..` is at C's root, so the table leads back to the mount point `usb` in B and on to its parent `ana`: crossing 3.
> 8. `notes.txt` is in `ana`, so the file is on B, at `/ana/notes.txt` inside `sdb1`, and the ext4 code reads it.
>
> The trap: `..` at the stick's own root points to itself, so a walk that read only the stick would stay in C and fail. The walk must consult the mount table at `..` as well.

![Three file systems as boxes. A, ext4 on sda2, has root with bin, home and etc; home is a mount point. B, ext4 on sdb1, has root with ana and ravi; ana holds usb, a mount point, and notes.txt. C, vfat on a USB stick, has root with trip. Reaching home jumps to the root of B (crossing 1); reaching usb jumps to the root of C (crossing 2); the second .. at C's root goes back via usb to ana (crossing 3); notes.txt is found on B.](figures/mount-walk.svg)

*Figure 5. The walk of `/home/ana/usb/trip/../../notes.txt` makes three mount crossings over two mount points and ends on B.*

<Quiz id="q8" />

How a single `read()` call then works on ext4, vfat, tmpfs and NFS alike is the job of the virtual file system layer in [the next chapter](/vfs-nfs-and-modern-file-systems). Further problems are in [File systems practice](/file-recovery-sharing-practice#free-space-recovery).
