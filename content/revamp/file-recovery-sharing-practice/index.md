---
title: "File Systems Practice: Free Space, Recovery, Sharing and a Camera Design"
slug: "file-recovery-sharing-practice"
date: "2026-12-13"
updated: "2026-12-13"
description: "Graded file-system problems with step-by-step solutions on bitmaps and free lists, the page cache, fsck, journaling, snapshots and backups, shared open files, mounts and NFS. The chapter ends by designing the file system of a camera's memory card."
tags: [operating-systems, file-systems, journaling, fsck, nfs, exfat, practice-problems]
series: "Operating Systems"
series_order: 52
teaches: [free-space-recovery-questions, sharing-questions, fs-design]
mentions: [bitmaps, free-lists-grouping-counting, inode-ratio, buffer-unified-cache, fsync, consistency-checking, journaling, cow-filesystems, snapshots, incremental-differential-backup, open-file-table, dup, o-append, vfs-layer, mount-stacking, file-sharing-semantics, nfs, idempotent-requests, attribute-caching, exfat, f2fs, flash-translation-layer, write-amplification]
prerequisites: [files-and-access-methods, free-space-performance-and-recovery, vfs-nfs-and-modern-file-systems, file-systems-practice]
merged_from: []
---

This chapter continues the problem set of [File systems practice](/file-systems-practice) with free space and crash recovery, shared open files, mounts and NFS, and ends by designing the file system of a camera's memory card. Each problem hides one twist that a quick reading misses, and each solution names it. Several answers were checked on real file systems built inside image files on a Linux machine. Work each problem on paper before opening its solution.

The counting rules are [those of that chapter](/file-systems-practice#conventions). KiB, MiB, GiB and TiB are powers of two (1 KiB is 1024 bytes); the camera design uses decimal MB and GB, as card makers do, and says so. Blocks, bits and bytes are numbered from 0. A disk read is one block read from the disk, and an open file has its inode in memory.

## Free-space and recovery questions {#free-space-recovery}

These problems practise [free space, performance and recovery](/free-space-performance-and-recovery): [bitmaps](/free-space-performance-and-recovery#bit-vectors) and [free lists](/free-space-performance-and-recovery#lists-grouping-counting), [inode counts](/free-space-performance-and-recovery#inode-exhaustion), [the page cache](/free-space-performance-and-recovery#unified-cache) and [write-back](/free-space-performance-and-recovery#sync-writes), [consistency checking](/free-space-performance-and-recovery#fsck), [journaling](/free-space-performance-and-recovery#journaling), [snapshots](/free-space-performance-and-recovery#copy-on-write) and [backups](/free-space-performance-and-recovery#backup).

**Problem 1.** A bit vector keeps one bit per block. (a) A 3 TiB disk uses 8 KiB blocks. How many bytes and how many blocks does its bitmap take? (b) On a volume with 2 KiB blocks the bitmap fills exactly 640 blocks. What is the largest disk it can describe? (c) The same disk is reformatted with 8 KiB blocks. How many blocks does the bitmap take now?

> [!SOLUTION] Show solution
>
> 1. (a) Blocks: $3 \times 2^{40}/2^{13} = 3 \times 2^{27} = 402653184$. One bit each, 8 bits per byte: $3 \times 2^{24}$ bytes, 48 MiB, which is $48\text{ MiB}/8\text{ KiB} = 6144$ blocks.
> 2. (b) $640 \times 2048 \times 8 = 10485760$ bits, one per block, so 10,485,760 blocks of 2 KiB: 20 GiB.
> 3. (c) $20\text{ GiB}/8\text{ KiB} = 2621440$ blocks and bits, $2621440/8$ bytes = 320 KiB, which is $320/8 = 40$ blocks.
>
> From 640 to 40 is a factor of 16. Blocks 4 times larger mean 4 times fewer bits, and each bitmap block, also 4 times larger, holds 4 times more bits. The trap is a factor of 4 (160 blocks); forgetting the 8 bits per byte in (b) gives 2.5 GiB. The bitmap's size does not depend on how full the disk is.

**Problem 2.** In an [ext4 block bitmap](/free-space-performance-and-recovery#ext4-bitmap), 1 means in use, byte $j$ covers blocks $8j$ to $8j + 7$, and block $8j$ is bit 0, the least significant bit. The first 8 bytes, in hex, are FF FF FF FF 3F F8 FF 07. Which is the first free block? List the free blocks among 0 to 63 in counting form, as (first block, count) entries.

> [!SOLUTION] Show solution
>
> 1. Bytes 0 to 3 are FF: blocks 0 to 31 are all in use.
> 2. Byte 4 is 3F, binary 0011 1111. Read from bit 0, the blocks 32 to 39 carry 1, 1, 1, 1, 1, 1, 0, 0: blocks 32 to 37 are in use and 38 and 39 are free. The first free block is 38.
> 3. Byte 5 is F8, binary 1111 1000: bits 0 to 2 are 0, so 40, 41 and 42 are free and 43 to 47 in use. Blocks 38 to 42 form one run of 5.
> 4. Byte 6 is FF. Byte 7 is 07, binary 0000 0111: blocks 56, 57 and 58 are in use and 59 to 63 are free.
> 5. Counting form: (38, 5) and (59, 5), 10 free blocks.
>
> Reading a byte from left to right gives block 32, the wrong order; treating 1 as free gives block 0. Before scanning, ask which bit is which block and what 1 means.

**Problem 3.** Blocks are 1 KiB and block addresses 4 bytes; 2,000 blocks are free. A program needs 600 free blocks, and no part of the free list is in memory. How many disk reads does it take to learn 600 free addresses with (a) a linked free list, (b) grouping, (c) counting with 8-byte entries when the free space forms 40 runs of 50 blocks, and (d) counting when every other block is free? How much space does each list take?

> [!SOLUTION] Show solution
>
> 1. **Linked list:** memory holds the first free block's address, and each free block holds the next. Learning address $i + 1$ requires reading block $i$, so the 600 addresses take 599 reads, and allocating the last of the 600 blocks costs one more read, to find the new head. The pointers live in the free blocks, so the list costs no extra space.
> 2. **Grouping:** a block holds $1024/4 = 256$ addresses, 255 free blocks and a pointer to the next group block. Reads give 255, 510, 765 addresses: 3 reads. This list also lives in free blocks.
> 3. **Counting, long runs:** an entry is a 4-byte start and a 4-byte count, so a block holds $1024/8 = 128$ entries. All 40 entries fit in one block: 1 read, and 600 blocks are just 12 runs.
> 4. **Counting, every other block:** no two free blocks touch, so each is its own run: 2,000 entries, a list of 16 blocks. 600 entries take $\lceil 600/128 \rceil = 5$ reads, worse than grouping's 3.
>
> Counting is only as good as the free space is contiguous. The traps are to call counting always best, and to forget that a grouping block holds 256 addresses but hands out only 255.

**Problem 4.** The ext4 defaults on a Linux machine are 4096-byte blocks, 256-byte inodes and one inode per 16,384 bytes. A mail server gets a 40 GiB volume with these defaults; each mail is about 3 KiB, one block. What runs out first, and how full does `df` show the volume at that moment? Which ratio makes both run out together, and how large is the inode table then?

> [!SOLUTION] Show solution
>
> 1. Inodes: $40 \times 2^{30}/2^{14} = 2621440$, fixed when the file system is created.
> 2. Blocks: $40\text{ GiB}/4\text{ KiB} = 10485760$.
> 3. Each mail takes one inode and one block, so the inodes run out after about 2.6 million mails, minus the few inodes the file system uses itself (12 on a fresh image of this kind). At that moment only $2621440/10485760 = 25\%$ of the blocks are used: `df` shows the volume 75% free while every new file fails with "No space left on device".
> 4. The inode table: $2621440 \times 256$ bytes = 640 MiB, 1.56% of the volume.
> 5. Both run out together with one inode per block, an inode ratio of 4096 (`mkfs.ext4 -i 4096`): 10,485,760 inodes and a table of 2.5 GiB, 6.25% of the volume, four times as much.
>
> The inode ratio is a guess at the average file size made once, at format time. Too large and inodes run out with blocks to spare; too small and a 2.5 GiB inode table sits unused under large files. Formatting a 256 MiB image both ways gave 16,384 inodes and then 65,536 for the same 65,536 blocks. The trap is to divide space by mail size (about 14 million mails); check `df -i` as well as `df`.

**Problem 5.** A 4 KB random read takes 2.01 µs when it hits the page cache and 44.88 µs when it misses (measured on a Linux machine with an NVMe SSD, as in [cache hits and misses](/free-space-performance-and-recovery#hit-ratio)). A program's reads average 10 µs. What is the hit ratio? Upgrade A doubles the cache and halves the miss ratio. Upgrade B, a faster SSD, halves the miss time. Which is better?

> [!SOLUTION] Show solution
>
> 1. Weight each time by its frequency:
>
>    $$
>    \begin{aligned}
>    2.01h + 44.88(1-h) &= 10,\\
>    44.88 - 42.87h &= 10.
>    \end{aligned}
>    $$
>
>    So $h = 34.88/42.87 = 0.8136$: 81.4% hits and 18.6% misses.
> 2. The 10 µs split into $0.8136 \times 2.01 = 1.64$ µs of hits and $0.1864 \times 44.88 = 8.36$ µs of misses. Most of the time is misses.
> 3. **A:** the miss ratio becomes 9.32%, hits 90.68%. Hits cost $0.9068 \times 2.01 = 1.82$ and misses $0.0932 \times 44.88 = 4.18$, about 6.0 µs.
> 4. **B:** misses stay at 18.64% but cost 22.44 µs, again 4.18; hits stay at 1.64. Total about 5.8 µs.
>
> B wins narrowly: under A the converted misses still cost 2.01 µs as hits. Neither halves the 10 µs, because the hit part is untouched. The trap is to assume that halving misses halves the time.

**Problem 6.** On the same machine a 4 KB buffered write takes 3.3 µs and an `O_SYNC` write 711.5 µs. The flusher thread wakes every 5 s and writes dirty data older than 30 s. A logger writes 1,000 records per second, either with `O_SYNC` on every record, as plain buffered writes, or as buffered writes with an `fsync` after every 100 records, which costs 1 ms. For each, what is the write time per second, and how many records can a crash lose at most?

> [!SOLUTION] Show solution
>
> 1. **O_SYNC:** $1000 \times 711.5$ µs = 711.5 ms per second, and no record is lost, since each write returns only once its data is on the device. But 71% of every second is spent waiting, and the ceiling is $1/711.5\text{ µs} \approx 1405$ records per second, so a load 1.5 times higher fails.
> 2. **Buffered:** $1000 \times 3.3$ µs = 3.3 ms per second. A record written at time 0 expires at 30 s; if the flusher woke at 29.9 s, it next wakes at 34.9 s. A record can stay only in memory for about 35 s, so up to $35 \times 1000 = 35000$ records are at risk.
> 3. **fsync every 100:** each record costs 3.3 µs plus a hundredth of 1 ms, $3.3 + 10 = 13.3$ µs, so 13.3 ms per second. A crash loses at most the last 100 records.
>
> The third option is $711.5/13.3 \approx 53$ times cheaper than `O_SYNC` and loses 100 records instead of 35,000; databases call this group commit. Two traps: answering 30 s instead of 35, and calling `O_SYNC` fine because 1,000 is below 1,405.

**Problem 7.** An 8 MiB ext2 image with 4 KiB blocks is checked after a crash. The root directory holds `lost+found` (inode 11), `a` (12) and `b` (13). Inode 12 has link count 1 and blocks 138 and 139. Inode 13 has link count 2 and blocks 139 and 141. Inode 14 is marked in use with block 142, but no directory names it. The block bitmap marks 138 to 142 as used. What does `fsck` report, in which pass, and what does it change? Which error can corrupt data, and which only waste space?

> [!SOLUTION] Show solution
>
> 1. `fsck` reads all metadata and cross-checks it, pass by pass.
> 2. **Pass 1** reads every inode and builds the list of blocks in use. Inodes 12 and 13 both claim block 139: a multiply-claimed block. The repair copies 139 to a free block (143, say) and gives one file the copy. `fsck` cannot know whose data 139 really is; `b` now starts with a copy of `a`'s data.
> 3. **Pass 4** compares link counts with the names found. Inode 13 says 2 but has one name, `b`: set it to 1. Otherwise, after `rm b` the count would stay at 1 and the inode would never be freed. Inode 14 is in use with no name: its data exists but has no path, so `fsck` links it into `lost+found` under the name `#14`.
> 4. **Pass 5** compares the bitmap with the blocks actually claimed. Block 140 is marked used but nobody claims it: free it. On its own that is a leak.
> 5. Only the shared block 139 is dangerous: writing to `a` would change `b`. The others waste space.
>
> The trap is to believe that `b` is healthy after `fsck`. `fsck` matches metadata and knows nothing about data: here block 140 was `b`'s real first block, and `fsck` frees it.

> [!REALRUN] On a real machine
>
> The damaged image was made from a fresh ext2 image file with three small files, then three edits with `debugfs`: `b`'s first block pointer set to 139, `b`'s link count set to 2 and the name of the third file removed. `e2fsck -fn` (check everything, change nothing) printed, among its prompts:
>
> ```text
> Pass 1B: Rescanning for multiply-claimed blocks
> Multiply-claimed block(s) in inode 12: 139
> Multiply-claimed block(s) in inode 13: 139
> Clone multiply-claimed blocks? no
> Pass 4: Checking reference counts
> Inode 13 ref count is 2, should be 1.  Fix? no
> Unattached inode 14
> Connect to /lost+found? no
> Pass 5: Checking group summary information
> Block bitmap differences:  -140
> ```

**Problem 8.** A journal holds, in log order: transaction T21 writing X1 to block 70 and Z1 to block 72, with its commit record; T22 writing Y1 to 71 and X2 to 70, with its commit; T23 writing W1 to 73, whose commit never reached the disk because the drive's write cache reordered the writes; and T24 writing Z2 to 72 and Y2 to 71, with its commit. The home blocks 70 to 73 hold X0, Y0, Z0 and W0. Recovery replays a transaction only if its commit is in the log. What do blocks 70 to 73 hold after recovery? What happens if the power fails again during the replay?

![A horizontal log of records in order: T21 descriptor, data for blocks 70 and 72, T21 commit; T22 descriptor, data for 71 and 70, T22 commit; T23 descriptor, data for 73, then a dashed red box marked gap where T23's commit should be; T24 descriptor, data for 72 and 71 and T24 commit, greyed out and labelled "T24, never read". An arrow along the top is labelled "recovery reads the log in this order", and under the gap the text says "recovery stops here". Below, the home blocks 70 to 73 show X2, Y1, Z1 and W0 after recovery.](figures/journal-replay.svg)

*Figure 1. Problem 8. Recovery stops at the first transaction without a commit, so T24 is never replayed although its commit is in the log.*

> [!SOLUTION] Show solution
>
> 1. Recovery reads the log from the start, in order. T21 has its commit: replay it, so block 70 gets X1 and 72 gets Z1.
> 2. T22 has its commit: 71 gets Y1, and 70 is written again with X2, because T22 came after T21.
> 3. T23 has a descriptor and the data for 73, but the next log block, where its commit should be, still holds stale contents from an earlier pass round the log. Each descriptor and commit block carries a magic number and its transaction number; recovery expected a commit numbered 23, found none, and concludes that the log ends here.
> 4. T24 has a commit, but it lies beyond the gap, and recovery never reads that far. So 71 keeps Y1 and 72 keeps Z1.
> 5. After recovery: 70 holds X2, 71 Y1, 72 Z1 and 73 W0.
> 6. If power fails during the replay, the next boot replays again from T21. The same blocks get the same values, so the result is the same: replay is idempotent.
>
> The trap is to replay T24 because its commit is present: recovery stops at the first transaction without one. And replaying in the wrong order would leave the older X1 in block 70.

**Problem 9.** A [ZFS-like](/vfs-nfs-and-modern-file-systems#zfs-snapshots) copy-on-write file system stores a 1 GiB file in 128 KiB data blocks ("records"); each indirect block holds 1,024 pointers, and one top block points to the indirect blocks. A snapshot S is taken, then records 5, 900 and 5000 are rewritten. How many new blocks are written? How much data does S alone hold? Then record 5 is rewritten once more: what happens to S?

> [!SOLUTION] Show solution
>
> 1. The file has $2^{30}/2^{17} = 8192$ records, so 8 level-1 blocks; the 8 pointers fit in one level-2 block, the top. L1 block 0 covers records 0 to 1023 (so 5 and 900), and L1 block 4 covers 4096 to 5119 (so 5000).
> 2. Each rewritten record goes to a new place. L1 block 0 gets a new copy (two of its pointers changed), L1 block 4 gets a new copy, and the top gets a new copy: $3 + 2 + 1 = 6$ new blocks.
> 3. S keeps the old tree. The old records 5, 900 and 5000 now belong only to S: $3 \times 128$ KiB = 384 KiB of data, plus the old L1 blocks 0 and 4 and the old top. The other 8,189 records and 6 L1 blocks are shared by both trees and cost S nothing.
> 4. Rewriting record 5 again writes 3 new blocks: the record, L1 block 0 and the top. The previous live copies of those three are now referenced by nobody and are freed. S still holds 384 KiB, because it keeps only the versions from its own moment.
>
> Two traps: thinking that a snapshot grows with every overwrite, and counting 3 new indirect blocks, when records 5 and 900 share one L1 block.

**Problem 10.** A full backup of 500 GB is taken on day 1. On days 2 to 6, different files change each day (apart from the small file `report.doc` below, whose size can be ignored): 20, 35, 10, 25 and 30 GB. An incremental tape M holds the changes since the previous backup of any kind; a differential tape D holds all changes since the last full backup. What is each tape's size and the week's total under each scheme? The disk dies after the day 6 backup: which tapes are needed, in which order? The file `report.doc` was created on day 3, changed on day 5 and deleted before the day 6 backup. Where is its day 3 version?

> [!SOLUTION] Show solution
>
> 1. Day 1, the full backup M1, is 500 GB under both schemes.
> 2. **Incremental:** each tape holds that day's changes, 20, 35, 10, 25 and 30 GB; the week totals $500 + 120 = 620$ GB.
> 3. **Differential:** each tape holds everything since the full, and each day changes different files, so the tapes grow: 20, 55, 65, 90 and 120 GB; the week totals 850 GB.
> 4. **Restore:** incremental needs M1 and then M2 to M6 in order, 6 tapes and 620 GB. Differential needs M1 and D6 only, 2 tapes and the same 620 GB. The bytes are equal and only the number of tapes differs.
> 5. **The day 3 version** is on M3 under the incremental scheme (the file did not change on day 4). Under the differential scheme it is on D3 and D4, since D4 holds every file changed since the full. No day 6 tape has the file at all.
>
> The traps: restoring only the full and the last incremental loses days 2 to 5, and differential backup reads fewer tapes but the same number of bytes.

> [!DEEPER] Going deeper: a log in xv6
>
> xv6 keeps one small write-ahead log. [commit()](xv6:kernel/log.c#commit) copies the modified blocks into the log, writes the log header with the number of blocks, which is the commit point, copies the blocks to their home places and finally writes the header again with a count of zero. At boot, [recover_from_log()](xv6:kernel/log.c#recover_from_log) reads the header: a nonzero count means a committed transaction, which is copied home again, and a zero count means nothing to replay. Copying twice is harmless, which is why a second power cut during recovery does no damage, as in Problem 8.

> [!PROSES] Practice in Proses
> - [The order of updates, and fsck](proses:topic/fsi-fsck) cuts the power after any write and shows what the check finds, as in Problem 7.
> - [Journal: data journaling, replayed whole](proses:setup/fs/12) cuts the power after the commit and replays the log.
> - [Journal: ordered, cut before the commit](proses:setup/fs/10) cuts it earlier, so nothing is replayed.
> - [COW: a snapshot keeps the old tree](proses:setup/fs/24) shows which blocks two trees share, as in Problem 9.

<Quiz id="q1" />

<Quiz id="q2" />

## Sharing questions: open files, mounts and NFS {#sharing}

These problems use the [open-file tables of Unix](/files-and-access-methods#unix-tables), [mounting](/free-space-performance-and-recovery#mounting), and the [VFS objects](/vfs-nfs-and-modern-file-systems#vfs-objects), [consistency semantics](/vfs-nfs-and-modern-file-systems#consistency-semantics) and [NFS caching](/vfs-nfs-and-modern-file-systems#nfs-caching) of [VFS, NFS and modern file systems](/vfs-nfs-and-modern-file-systems). Each process has a descriptor table; `open` creates an entry in the system-wide open-file table, which holds the offset and the flags and points to the inode. `dup` and `fork` copy descriptors, so the copies share one entry and its offset.

**Problem 11.** A Linux process works on a local file `f.txt`; its calls receive descriptors 3, 4 and 5. It opens the file with `O_TRUNC` as `a` and writes `AAAA`; sets `b = dup(a)` and writes `BB` through `b`; opens the same file again as `c` and writes `CCC` through `c`; finally writes `DD` through `a`. What does the file contain, how long is it, and what are the offsets of descriptors 3, 4 and 5?

![Left: the process's descriptor table with entries 3, 4 and 5. Descriptors 3 and 4 point to one entry A of the open-file table, which shows offset 8 and refs 2; descriptor 5 points to a second entry B with offset 3 and refs 1. Both entries point to the same inode of f.txt. Bottom: the file's 8 bytes C C C A B B D D, with brackets showing that CCC came through B at offset 0, BB through A at 4 and DD through A at 6.](figures/fd-tables.svg)

*Figure 2. Problem 11. `dup` shares entry A and its offset; the second `open` creates entry B with its own offset.*

> [!SOLUTION] Show solution
>
> 1. `open` creates entry A with offset 0, and `O_TRUNC` empties the file. `AAAA` goes to bytes 0 to 3; A's offset is 4.
> 2. `dup` returns the lowest free descriptor, 4, pointing to the same entry A. `BB` uses A's offset: bytes 4 and 5, and A moves to 6, for descriptor 3 as well.
> 3. The second `open` creates entry B with its own offset 0. `CCC` overwrites bytes 0 to 2; the file does not grow, and B moves to 3.
> 4. `DD` through A lands at 6 and 7, and A moves to 8.
> 5. The file is `CCCABBDD`, 8 bytes. Descriptors 3 and 4 are at 8 (entry A), descriptor 5 at 3 (entry B).
>
> The trap is to treat `dup` like a new `open`: then `BB` would land at 0 and the file would be `CCCADD`, 6 bytes. `dup`, like `fork`, copies a descriptor and shares the entry.

```c id="dupwrite-main"
int main(void)
{
    int a = open("f.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    put(a, "AAAA");
    int b = dup(a);
    put(b, "BB");
    int c = open("f.txt", O_WRONLY);
    put(c, "CCC");
    put(a, "DD");
    printf("fd %d at %ld, fd %d at %ld, fd %d at %ld\n",
           a, at(a), b, at(b), c, at(c));
    char buf[16];
    int r = open("f.txt", O_RDONLY);
    ssize_t n = read(r, buf, sizeof buf);
    printf("file: %.*s (%zd bytes)\n", (int)n, buf, n);
    return 0;
}
```

<details><summary>Full program</summary>

```c title="dupwrite.c"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void put(int fd, const char *s)
{
    if (write(fd, s, strlen(s)) < 0)
        perror("write");
}

static long at(int fd) { return (long)lseek(fd, 0, SEEK_CUR); }

int main(void)
{
    int a = open("f.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    put(a, "AAAA");
    int b = dup(a);
    put(b, "BB");
    int c = open("f.txt", O_WRONLY);
    put(c, "CCC");
    put(a, "DD");
    printf("fd %d at %ld, fd %d at %ld, fd %d at %ld\n",
           a, at(a), b, at(b), c, at(c));
    char buf[16];
    int r = open("f.txt", O_RDONLY);
    ssize_t n = read(r, buf, sizeof buf);
    printf("file: %.*s (%zd bytes)\n", (int)n, buf, n);
    return 0;
}
```

</details>

```text output-of="dupwrite"
fd 3 at 8, fd 4 at 8, fd 5 at 3
file: CCCABBDD (8 bytes)
```

Proses draws both tables for this sequence but numbers descriptors from 0, so descriptors 3, 4 and 5 appear there as 0, 1 and 2.

<ProsesReplay input="verify/proses/dup-open.json" label="Watch the two open-file entries in Proses" />

**Problem 12.** The file `g.txt` holds the ten digits `0123456789`. Descriptor 3 opens it with `O_APPEND` and descriptor 4 without. Then: write `aaaaa` through 3; write `bbbb` through 4; `lseek` 3 to 0 and write `ccc`; `lseek` 4 to 20 and write `dd`; write `e` through 3. What is descriptor 3's offset right after the opens? Where does each write land, what is the size after each, and what does the file finally hold?

> [!SOLUTION] Show solution
>
> 1. After the opens descriptor 3 is at 0. `O_APPEND` does not move the offset at open time; it moves it to the end just before every write.
> 2. `aaaaa`: the offset jumps to the end, 10, and the bytes land at 10 to 14; size 15.
> 3. `bbbb` through the plain descriptor 4 at offset 0 overwrites the first four digits; size 15.
> 4. `lseek` puts descriptor 3 at 0, but before the write the kernel moves it to the end again, now 15: `ccc` lands at 15 to 17, size 18. The `lseek` had no effect on where the write went.
> 5. Descriptor 4 is at 20 while the end is 18: `dd` lands at 20 and 21, and bytes 18 and 19 are a [hole](/file-system-implementation-and-allocation#sparse-files) that reads as zeros; size 22.
> 6. `e` through descriptor 3 goes to the end, 22; size 23.
>
> Writes land at 10, 0, 15, 20 and 22; sizes are 15, 15, 18, 22 and 23. The trap is to think `ccc` lands at 0 after the `lseek`.

The program below makes these calls and prints where each write landed; its last line shows each zero byte as a dot.

```text output-of="appseek.c"
fd 3 starts at 0
aaaaa landed at 10, size 15
bbbb  landed at  0, size 15
ccc   landed at 15, size 18
dd    landed at 20, size 22
e     landed at 22, size 23
bbbb456789aaaaaccc..dde
```

<details><summary>Full program</summary>

```c title="appseek.c"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void put(int fd, const char *s)
{
    long len = (long)strlen(s);
    struct stat st;
    if (write(fd, s, len) != len)
        perror("write");
    fstat(fd, &st);
    printf("%-5s landed at %2ld, size %2ld\n", s,
           (long)lseek(fd, 0, SEEK_CUR) - len, (long)st.st_size);
}

int main(void)
{
    int fd = open("g.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (write(fd, "0123456789", 10) != 10)
        return 1;
    close(fd);
    int a = open("g.txt", O_WRONLY | O_APPEND);   /* fd 3 */
    int b = open("g.txt", O_WRONLY);              /* fd 4 */
    printf("fd %d starts at %ld\n", a, (long)lseek(a, 0, SEEK_CUR));
    put(a, "aaaaa");
    put(b, "bbbb");
    lseek(a, 0, SEEK_SET);
    put(a, "ccc");
    lseek(b, 20, SEEK_SET);
    put(b, "dd");
    put(a, "e");
    char buf[32];
    int r = open("g.txt", O_RDONLY);
    ssize_t n = read(r, buf, sizeof buf);
    for (ssize_t i = 0; i < n; i++)
        putchar(buf[i] ? buf[i] : '.');
    putchar('\n');
    return 0;
}
```

</details>

**Problem 13.** The file `data` is 100 bytes long. Process P opens it as descriptor 3 and reads 30 bytes, then forks a child C. C calls `dup(3)`, getting descriptor 4, and reads X bytes through it. C then opens `data` itself as descriptor 5 and reads 10 bytes. Finally P reads 15 bytes through descriptor 3. Now `/proc/P/fdinfo/3` shows `pos: 61` (fdinfo gives the entry's offset, as in [shared offsets in a real program](/files-and-access-methods#sharepos)). What is X? What positions do C's descriptors 3, 4 and 5 show? How many open-file entries exist for `data`, and how many references does each have?

> [!SOLUTION] Show solution
>
> 1. P's `open` creates entry A; after 30 bytes A is at 30.
> 2. `fork` gives C a copy of descriptor 3 pointing to A (2 references), and `dup` adds descriptor 4 to A (3 references). After X bytes, A is at $30 + X$.
> 3. C's own `open` creates entry B; its 10 bytes move only B, to 10.
> 4. P's 15 bytes move A to $45 + X$. P's descriptor 3 points to A, so $45 + X = 61$ and $X = 16$.
> 5. C's descriptors 3 and 4 show 61 (entry A); descriptor 5 shows 10 (entry B).
> 6. Two entries: A with 3 references (P's 3, C's 3 and C's 4) and B with 1 (C's 5).
>
> The trap is to subtract C's 10 bytes too and get $X = 6$. C's `open` created a separate entry; only the descriptors that `fork` and `dup` made share A.

**Problem 14.** On Linux, `/m1` is an ext4 file system in which `b.txt` is a [hard link](/directories-links-and-file-protection#hard-and-symbolic-links) to `a.txt` and `s.txt` is a symbolic link to `a.txt`; `/m2` is a tmpfs holding `c.txt`. Process P opens `a.txt` (descriptor 3) and `b.txt` (4), calls `dup(3)` (5), and opens `s.txt` (6) and `c.txt` (7). Then P forks Q, and Q opens `c.txt` again (8). How many file objects exist, how many distinct dentries and inodes do they refer to, and how many superblocks are involved? How many references does the file object of descriptor 3 have? If P now reads 10 bytes through descriptor 3, where do Q's descriptor 5 and P's descriptor 6 read from next?

> [!SOLUTION] Show solution
>
> 1. In the [VFS](/vfs-nfs-and-modern-file-systems#vfs-objects), every `open` creates a file object holding the offset; it points to a dentry (a name), which points to an inode (a file); each mounted file system has a superblock object.
> 2. File objects: one per `open` call, 4 by P and 1 by Q, so 5. `dup` and `fork` create none.
> 3. Dentries: opening `s.txt` follows the link, so its file object points to the dentry of `a.txt`. `b.txt` is a separate name with its own dentry. With `c.txt` the file objects refer to 3 dentries. (The lookup also brings the link's own dentry and inode into the cache, but no file object points to them.)
> 4. Inodes: `a.txt` and `b.txt` are one file, one inode; `c.txt` is another on tmpfs. 2 inodes, and 2 superblocks for the two mounts.
> 5. The file object of descriptor 3 is used by P's descriptors 3 and 5 and by Q's copies of both: 4 references.
> 6. After P reads 10 bytes through descriptor 3, that file object's offset is 10, so Q's descriptor 5 reads from 10. P's descriptor 6 has its own file object, so it reads from 0, although the inode is the same.
>
> The trap is one file object per descriptor, which gives 11. `dup` and `fork` multiply descriptors and leave the number of file objects unchanged.

**Problem 15.** Disk A has `/srv/data/old.txt`. USB stick U holds `u.txt` and stick V holds `v.txt`. Two shells, S1 and S2, run these steps: (1) S1 runs `cd /srv/data`; (2) S2 mounts U on `/srv/data`; (3) S1 runs `ls`; (4) S1 runs `ls ../data`; (5) S2 mounts V on `/srv/data`; (6) S2 runs `ls /srv/data`; (7) S1 runs `touch new.txt`; (8) S2 unmounts `/srv/data` and lists it; (9) S2 unmounts `/srv/data` again and lists it. What does each listing show, where is `new.txt` created, and does the second unmount succeed?

> [!SOLUTION] Show solution
>
> 1. After step 1, S1's current directory is disk A's `data`, a direct reference held by the kernel.
> 2. Step 3: `ls` without a path starts at that reference. The walk never reaches the mount point by name, so no crossing happens: `old.txt`.
> 3. Step 4: `..` goes from A's `data` to A's `srv`, then the name `data` is a mount point, so the walk enters U's root: `u.txt`. The same directory name, reached two ways.
> 4. Steps 5 and 6: mounts stack, and a walk by name reaches the topmost: `v.txt`.
> 5. Step 7: S1's current directory is still on disk A, so `new.txt` is created in the hidden directory of disk A.
> 6. Step 8: unmount removes only the top mount, V: the listing shows `u.txt`.
> 7. Step 9: an unmount fails only if a process holds the file system busy, with its current directory or an open file on it. S1 holds disk A, not U, so the unmount succeeds and the listing shows `new.txt` and `old.txt`.
>
> A real run with two small tmpfs mounts gave exactly these listings. The trap is to expect `u.txt` in step 3: a mount changes only walks that arrive at the mount point by name.

**Problem 16.** File F holds two fields, `x0 y0`. Machines A, B, C and D share it. In time order: A and B open F; A changes x to x1 and closes; C opens F; B changes y to y2; C reads; B closes; C reads again; D opens F and reads. What do the three reads return under [Unix semantics](/vfs-nfs-and-modern-file-systems#unix-semantics) and under [session semantics](/vfs-nfs-and-modern-file-systems#session-semantics)?

> [!SOLUTION] Show solution
>
> 1. **Unix semantics:** there is one image, and a write is visible at once. After B's change every read sees `x1 y2`, all three times.
> 2. **Session semantics:** `open` takes a copy, and `close` publishes the whole copy. A's close publishes `x1 y0`.
> 3. C opened after A's close, so C's copy is `x1 y0`; its first read returns `x1 y0`.
> 4. B's copy was taken before A's close, so it was `x0 y0`, and B changed only y: `x0 y2`. B's close publishes the whole copy, so F becomes `x0 y2`, and A's x1 is lost.
> 5. C's session started earlier, so its second read still returns `x1 y0`. D opened after B's close and reads `x0 y2`.
>
> The trap is to expect a merge because A and B changed different fields. Session semantics knows nothing of fields: the last close wins.

**Problem 17.** F holds v0, and machines A and B share it. Three logs were recorded. Log 1: B sees A's v1 before A closes the file. Log 2: B keeps getting v0 even after A closes, and gets v1 after reopening. Log 3: A writes v1; after that B reads v0, later reads v1 without reopening, and A never closes the file. Could each log come from Unix semantics? From session semantics?

> [!SOLUTION] Show solution
>
> 1. **Log 1** fits Unix semantics (a write is visible at once) and does not fit session semantics, where B's copy from its open would still say v0.
> 2. **Log 2** does not fit Unix semantics, which would show v1 as soon as A wrote it. It fits session semantics: B's old copy says v0, and a new open after A's close gives v1.
> 3. **Log 3** fits neither. Unix would already show v1 at B's first read. Under session semantics B's copy is fixed at its open and A never closed, so v1 could never appear without a new open.
>
> A value that changes late and without a new open is what an NFS client's cache produces, as Problem 19 shows. The trap is to call log 3 session semantics because the first read was stale.

**Problem 18.** An NFSv3 server S1 [keeps no state](/vfs-nfs-and-modern-file-systems#nfs-protocol) about its clients. It performs a request, the reply is lost, and client U sends the same request again. What does the program see for a READ, a REMOVE of `old.txt` and a MKDIR of `out`? And if client V deletes `a.txt` while U has it open, what happens when U reads it?

> [!SOLUTION] Show solution
>
> 1. **READ** names the file and the offset. Doing it twice returns the same bytes: the request is idempotent, and the program sees no problem.
> 2. **REMOVE**: the first attempt deleted the file, and U never learned it. The retry finds no `old.txt` and returns NOENT (no such file or directory), so the program sees `unlink` fail although the file is gone.
> 3. **MKDIR**: the retry finds `out` already there and returns EXIST.
> 4. A stateless server cannot tell a retry from a new request. READ, and WRITE with an explicit offset, are safe; REMOVE, MKDIR and RENAME are not. Many servers keep a [duplicate request cache](/vfs-nfs-and-modern-file-systems#idempotence) in memory that answers a retry with the saved result, but a server crash erases it.
> 5. After V's delete, U's READ gets a [stale file handle](/vfs-nfs-and-modern-file-systems#generation) error: S1 never knew that U had the file open. On a local Linux file system, [an open file stays readable](/directories-links-and-file-protection#open-but-unlinked) after its name is removed.
>
> The trap is to equate stateless with idempotent. Stateless only means that the server cannot recognise a retry.

**Problem 19.** Clients U and V use file F on server S1 over NFS. Each client trusts cached attributes for 20 s; after that, a read first asks S1 for the attributes (GETATTR), and if the modification time (mtime) has changed, the cached blocks are dropped. A written block is sent to S1 30 s later or at close, whichever comes first. Every `open` does a GETATTR. V opens and reads F at time 0; U writes at time 5; V reads at 14, 24, 41 and 47. Which of V's reads return the new data? And if U closes at 9 and V reopens at 16?

> [!SOLUTION] Show solution
>
> 1. At 0, V's open caches the block with mtime m0. U's write at 5 sits dirty in U's cache.
> 2. At 14 the attributes are 14 s old: trusted, old data.
> 3. At 24 they are 24 s old, so V sends GETATTR. U has not sent its write yet, so S1 still reports m0 and V keeps its block: old data. The 20 s clock restarts at 24.
> 4. At 35 U sends the write and S1's mtime becomes m1.
> 5. At 41 the attributes are 17 s old: V does not ask, and returns old data although S1 has the new data.
> 6. At 47 they are 23 s old: GETATTR returns m1, the block is dropped and read again: new data, 42 s after the write. Two delays add up, U's 30 s write-back and V's attribute cache of up to 20 s.
> 7. If U closes at 9, the close sends the data; V's open at 16 does a GETATTR, sees m1 and reads the new data at 16.
>
> The trap is to expect fresh data from the GETATTR at 24: asking the server finds only writes that have reached it. Close followed by open ([close-to-open consistency](/vfs-nfs-and-modern-file-systems#nfs-caching)) is the way to make a change visible promptly.

> [!DEEPER] Going deeper: shared offsets in xv6
>
> The system-wide open-file table of xv6 is an array of `struct file`, each with a reference count and an offset, handed out by [filealloc()](xv6:kernel/file.c#filealloc). [sys_dup()](xv6:kernel/sysfile.c#sys_dup) puts the same pointer into a new descriptor and calls [filedup()](xv6:kernel/file.c#filedup), which raises the count, and [kfork()](xv6:kernel/proc.c#kfork) copies the child's descriptors the same way. That is why a duplicated descriptor and a forked one share an offset, while a second `open` takes a fresh entry with an offset of its own.

> [!PROSES] Practice in Proses
> - [Flush on close, and the last writer wins](proses:topic/dfs-close) runs two clients through open, write and close, as in Problem 16.
> - [Requests that are not idempotent](proses:topic/dfs-dupcache) loses the reply to a remove and retries, as in Problem 18.
> - [Cached attributes and stale reads](proses:topic/dfs-attr) changes the attribute timeout and counts the stale reads, as in Problem 19.

<Quiz id="q3" />

## Design: a file system for a camera {#design}

The design problem runs backwards: given a device and a workload, choose the file system. It takes four decisions in order, and each answer becomes a given for the next. Each decision starts with the obvious answer, shows where its numbers fail, and then gives a design that works. Sizes and speeds here are decimal (1 MB is $10^6$ bytes) unless written in MiB or KiB.

**The camera.** A photo is a JPEG of about 8 MiB, and burst mode takes 6 photos per second. Video is 4K at 100 Mbit/s, 12.5 MB per second, with clips up to 30 minutes. The battery can be pulled at any moment, and a photo the camera has called saved must survive that. The card must also show its photos in any PC, on Windows, macOS or Linux, without extra software.

**The card.** A 128 GB SDXC card holds NAND flash behind its own [flash translation layer](/storage#ftl), which maps each logical block to a flash page. Assume 4 MiB erase blocks, 16 KiB pages, 1,000 erase cycles per block, 60 MB/s sequential writes and 90 MB/s reads, and 500 small random writes per second (the minimum of application class A1), so one small write costs 2 ms. A day of use is 1,000 photos and 30 minutes of video, and the camera must be ready to shoot within 1 s of power-on.

### Decision 1: the format {#d-format}

**Problem 20.** FAT32, exFAT, ext4 with its journal, or f2fs, a log-structured file system built for flash? Two conditions are fixed: any PC must read the card, and a 30-minute clip at 12.5 MB/s must be recorded. Which format, and what rules out each of the others?

> [!SOLUTION] Show solution
>
> 1. **The obvious answer** is ext4: its journal replays in seconds after a crash, with no full check. But Windows and macOS do not mount ext4 without extra software; the card goes into a laptop and no photo appears. f2fs fails the same way. Both are still measured below, to see what is given up.
> 2. **The other obvious answer** is FAT32, which every machine reads. It stores a file's size in [4 bytes of the directory entry](/file-system-implementation-and-allocation#fat), so the largest file is $2^{32} - 1 = 4294967295$ bytes. At 12.5 MB/s that is 343.6 s, only 5.7 minutes of 4K video per file.
> 3. A 30-minute clip is $1800 \times 12.5$ MB = 22.5 GB, 5.24 times the limit, so it would be cut into 6 files that someone must join later. The SD standard itself formats every card above 32 GB (SDXC) as exFAT.
> 4. **Design: exFAT.** Windows, macOS and Linux read it, and it stores the size in 8 bytes, so the clip is one 22.5 GB file.
>
> The traps: choosing ext4 for its journal, although a file system the laptop cannot read is useless here, and choosing FAT32 for being oldest, although its 4 GiB limit cuts the clip at 5.7 minutes. Safety against power loss will come from how the camera writes, in Decision 4.

> [!DEEPER] Going deeper: exFAT on disk
>
> The boot region holds the volume's sizes and a dirty flag. The FAT has a 4-byte entry per cluster, and the cluster heap holds all files and directories, including the root directory and an allocation bitmap with one bit per cluster (1 means in use). Each file has a directory entry set of 32-byte entries: a file entry with attributes and times, a stream entry with FirstCluster and the size, and name entries. When the flag NoFatChain is set, the file's clusters are contiguous from FirstCluster and its FAT entries are never written; only a fragmented file needs a chain. DataLength is the size, and ValidDataLength says how many bytes from the start were really written; anything past it reads as zeros.

### Decision 2: the cluster size {#d-cluster}

**Problem 21.** exFAT allows clusters from 512 bytes to 32 MiB, and the photos are 6 to 10 MiB. A file's last cluster is on average half empty (slack, a form of [internal fragmentation](/files-and-access-methods#packing)), each cluster takes one bit in the bitmap, and a file that needs a chain takes 4 bytes per cluster in the FAT. Copying 32 sample photos onto exFAT image files on a Linux machine gave this slack: 0.03% with 4 KiB clusters, 0.21% with 32 KiB, 0.86% with 128 KiB, 5.72% with 1 MiB and 27.49% with 4 MiB. Writing 32 photos of 8 MiB, each followed by an `fsync` of the file and its directory, with FAT32 chains (written for every file, in two FAT copies) gave per photo 50.2 write requests, 36.3 of them small (under 64 KiB), with 4 KiB clusters, and 23.8 requests, 8.1 small, with 32 KiB clusters. Small or large clusters?

> [!SOLUTION] Show solution
>
> 1. **The obvious answer** is one cluster per erase block, 4 MiB, so that the flash never mixes two files in one block. But the average slack is half a cluster, 2 MiB on an 8 MiB photo: 25% of each photo wasted. On a 128 GB card that is about 26 GB, one photo in five that does not fit. The measured slack, 27.49%, agrees with the model.
> 2. **The opposite obvious answer** is 4 KiB, with almost no slack. Then the card has $128\text{ GB}/4\text{ KiB} = 31250000$ clusters, a FAT of 125 MB and a bitmap of 3.9 MB. One photo is 2,048 clusters, and its chain is 8 KiB, 16 FAT sectors.
> 3. **The burst.** Six photos per second are $6 \times 8$ MiB = 50.33 MB of data, which take 0.839 s at 60 MB/s. That leaves 0.161 s, room for 80 small writes per second, 13.4 per photo.
> 4. With 4 KiB clusters and chains, the small writes take $6 \times 36.3 \times 2$ ms = 0.436 s, so each second of burst needs $0.839 + 0.436 = 1.274$ s of card time. The card manages only $6/1.274 \approx 4.7$ photos per second, the buffer fills and the burst stops.
> 5. With 32 KiB clusters: $6 \times 8.1 \times 2$ ms = 0.097 s, a total of 0.936 s, under 1 s. It fits.
> 6. **Design: 128 KiB clusters**, with the cluster heap aligned to the 4 MiB erase block (`mkfs.exfat -b 4M`). Slack is 0.86%, and a chain, if ever needed, has $8\text{ MiB}/128\text{ KiB} = 64$ entries, 256 bytes.
>
> The traps: matching the cluster to the erase block, when the flash translation layer already fills whole blocks with a large sequential file and the cluster only sets the slack; and choosing the least slack, when 4 KiB clusters with a chain per file hold the burst to 4.7 photos per second.

### Decision 3: metadata writes and wear {#d-wear}

**Problem 22.** Every photo also changes metadata: the bitmap and directories on exFAT, the journal on ext4, node blocks and checkpoints on f2fs. [Flash cannot overwrite a page](/storage#ssd), so even a 512-byte change costs at least one 16 KiB page, and a block survives 1,000 erases. A block-level trace of the same 32 photos, with 128 KiB exFAT clusters, gave per photo:

| Format | Requests | Small | Extra KiB | Hottest sector |
|:--|:--|:--|:--|:--|
| exFAT | 17.7 | 3.3 | 1.6 | 32 writes |
| ext4 | 10.4 | 2.4 | 34.2 | 7 writes |
| f2fs | 19.3 | 6.5 | 51.2 | 18 writes |

"Extra KiB" is what was written beyond the photo data, and the last column counts the writes, during the 32 photos, to the single most-written sector. Which format writes least per photo, and which keeps hitting the same place? Does that hot spot kill the card?

> [!SOLUTION] Show solution
>
> 1. **The obvious answer** is f2fs, which never overwrites in place and appends to logs, as flash prefers. But the measurement says otherwise: f2fs wrote 51.2 KiB beyond the data per photo, 32 times exFAT's 1.6, and ext4 wrote 34.2, 21.4 times as much.
> 2. **Count flash pages, not bytes.** Rounding every small write in the traces up to whole 16 KiB pages gives 53 KiB of flash per photo for exFAT, 54 KiB for ext4 and 107.5 KiB for f2fs. exFAT's 512-byte writes each consume a whole page, ext4 writes fewer but larger blocks, and they come out equal, about 0.65% of a photo. f2fs is twice as much, because each `fsync` of a new file made it write a checkpoint (which alternates between two places, hence 18 of 32).
> 3. **The hot spot.** On a FAT32 image with 32 KiB clusters, the most-written sector was sector 320, 32 times in 32 photos. The [FAT32 layout](/file-systems-practice#fat-inside) explains it: 64 reserved sectors, FAT 1 at 64 to 191, FAT 2 at 192 to 319, and cluster 2, the root directory, from sector 320. The root holds the entry of the folder DCIM with its modification time, which changes with every photo. The FAT sectors, by contrast, move on as the card fills. On exFAT the bitmap sector plays the same role.
> 4. **Without a translation layer**, rewriting in place would cost one erase per photo, and $1000/1 = 1000$ photos, one day of shooting, would wear the block out.
> 5. **With the card's translation layer**, each rewrite goes to a fresh page and [wear levelling](/storage#ftl) spreads the erases over all $128\text{ GB}/4\text{ MiB} \approx 30518$ blocks. A day writes $1000 \times 8\text{ MiB} + 1800 \times 12.5\text{ MB} = 30.89$ GB, plus 54.3 MB of metadata. The card's budget is $128\text{ GB} \times 1000 = 128$ TB, which lasts $128\text{ TB}/30.94\text{ GB} \approx 4137$ days, 11.3 years. This assumes the translation layer [copies little](/storage#write-amplification), which holds because large photos fill whole blocks and are deleted whole.
>
> The traps: believing that log-structured always writes less (a large photo is already sequential, and f2fs adds node blocks and checkpoints on top), and believing that the FAT hot spot kills the card in a day, which is true only of raw flash without a translation layer. Every SD card has one.

### Decision 4: power loss {#d-power}

**Problem 23.** The battery can go during a 6-per-second burst or during 12.5 MB/s video. Linux holds dirty pages for up to 30 s before writing them, and the flusher wakes every 5 s ([Problem 6](#free-space-recovery)). The camera must be ready within 1 s of power-on. When may the camera say "saved"? What does a cut do to each file system, and how long does recovery take? A cut was simulated on each format: photos 1 to 4 written with `fsync`, then video at 12.5 MB/s without `fsync`, photo 5 with `fsync` 2 s later, and 1 s after that every write was silently dropped while the video went on for another second. After the cut, every file was compared with what had been written:

| Format | Video written | After the cut |
|:--|:--|:--|
| FAT32 | 51,250,000 bytes | 5 photos intact, video 0 bytes, 763 clusters (24,416 KiB) owned by no file |
| exFAT | 52,500,000 bytes | 5 photos intact, video 0 bytes, 25,728 KiB owned by no file; `fsck.exfat -n` reported the volume clean |
| ext4 | 52,500,000 bytes | 5 photos intact, video 0 bytes, nothing lost; the journal replayed at mount |
| f2fs | 52,500,000 bytes | 5 photos intact, video 26,250,000 bytes, every byte zero |

With an [`fdatasync`](/storage-and-io-practice#design) of the video every second, the same cut on FAT32 and exFAT, after 50,000,000 bytes of video had been written, left a video of 37,500,000 bytes, all real data, with nothing lost; exFAT's entry showed ValidDataLength and DataLength of 37,500,000 and FirstCluster 262.

> [!SOLUTION] Show solution
>
> 1. **The obvious answer** is to say "saved" once the photo is in RAM: the write returns at once, and the burst never waits for the card. But writing can be delayed for up to 35 s (30 s of age plus the flusher's 5 s interval), so $35 \times 6 = 210$ photos marked saved, and $35 \times 12.5$ MB = 437.5 MB of video, can vanish in one cut.
> 2. **The rule for photos:** say "saved" only after `fsync` of the file and of its directory. On exFAT this costs 3.3 small writes, $3.3 \times 2$ ms = 6.6 ms per photo.
> 3. **What the cut did.** On FAT32 the photo's `fsync` wrote every dirty FAT sector, so the video's new chain of 763 clusters reached the card, while the video's directory entry still said 0 bytes and cluster 0: leaked clusters. exFAT did the same with its bitmap, and `fsck.exfat -n` called the volume clean. On ext4, [delayed allocation](/vfs-nfs-and-modern-file-systems#delalloc) had not yet given the video any block, so its size on disk was 0 and nothing leaked. On f2fs, the `fsync` of a new file wrote a checkpoint that recorded the video's inode with its size at that moment, but none of its data: 26.25 MB of zeros, 2.1 s worth.
> 4. All four teach one lesson: whatever was not synced is lost, or worse, appears to exist. A journal or a log keeps metadata consistent; it does not save unsynced data.
> 5. **The fix for video:** `fdatasync` every second. It writes the data and the metadata needed to read it back, such as the size, and skips the rest, such as the modification time. The cut then keeps 37.5 MB of the 50 MB, 3 of 4 seconds, and loses only the last second, 12.5 MB, with no leak. On FAT32 only the free-cluster hint in the FSInfo sector is stale.
> 6. **Recovery time.** At power-on with the dirty flag set, the camera reads the allocation data, matches it against the directories and frees clusters that no file owns. exFAT with 128 KiB clusters has a bitmap of 976,562 bits, 122.1 KB, read in 1.36 ms at 90 MB/s; its FAT for fragmented files, 3.91 MB, takes 0.043 s. FAT32 with 4 KiB clusters would read two FATs of 125 MB, 2.78 s, and miss the 1 s target; with 32 KiB clusters, 31.25 MB in 0.347 s. ext4 replays only its journal and f2fs rolls forward from its last checkpoint, both bounded by the log's length rather than the card's size. Because `fsck.exfat -n` called a leaking volume clean, the camera needs its own check.
>
> **The design.** exFAT, readable by every PC, with each 30-minute clip one file; 128 KiB clusters aligned to 4 MiB, slack 0.86%; wear left to the translation layer, 11.3 years; photos saved after `fsync` of file and directory, 6.6 ms; video synced every second, so a cut costs at most 12.5 MB; at power-on, a bitmap check in 1.36 ms that frees orphaned clusters. The burst still fits: $0.839 + 6 \times 3.3 \times 2$ ms = 0.878 s of each second.
>
> The traps: trusting a journal or log to save unsynced data (ext4 kept a 0-byte video, f2fs a 26 MB video of zeros), and trusting `fsck.exfat -n`, which called a volume with 25,728 KiB of orphaned clusters clean.

<Quiz id="q4" />

<Quiz id="q5" />

## Where the camera design stops {#limits}

The design depends on the card being read by other machines. A camera that records to its own soldered flash, never shown to a PC, would choose differently: ext4 or f2fs recover by replaying a bounded log, and the any-PC condition that ruled them out no longer applies. The measured numbers also come from one machine's drivers and one set of image files; a real card's translation layer, with its own caching and garbage collection, can change both the write counts and the power-loss behaviour, so a camera maker would repeat the cut test on the actual card.

The next chapter turns from keeping data intact to keeping it safe from attackers: [the security problem and program threats](/the-security-problem-and-program-threats).
