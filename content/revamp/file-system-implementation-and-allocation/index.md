---
title: "File-System Structure, Allocation Methods and the Unix Inode"
slug: "file-system-implementation-and-allocation"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a file system turns a byte offset into a disk block: the layers, the superblock and inodes on disk, the open-file tables in memory, directory lists and hash tables, contiguous, linked, FAT and indexed allocation, the Unix inode with its maximum file size, and ext4 extents."
tags: [operating-systems, file-systems, inode, superblock, fat, indexed-allocation, extents, ext4]
series: "Operating Systems"
series_order: 47
teaches: [layered-fs, boot-block-superblock, inode, contiguous-allocation-files, linked-allocation-fat, indexed-allocation, inode-max-file-size, extents]
mentions: [file-control-block, open-file-table, buffer-cache, directory-implementation, hash-table-directory, htree, mount-table, first-best-worst-fit, external-vs-internal-fragmentation, sparse-files, multi-level-paging, vfs-layer, bitmaps, journaling]
prerequisites: [files-and-access-methods, directories-links-and-file-protection, storage, understanding-memory-in-computing-from-physical-to-virtual]
merged_from: []
---

A program asks for "100 bytes at offset 5000", and the disk offers only numbered blocks. This chapter follows such a request down to the sectors, and then answers the central design question of a file system: which blocks a file gets, and how block $i$ of a file is found again.

**Prerequisites:** [Files and access methods](/files-and-access-methods) for file operations and the open-file table, [Directories and links](/directories-links-and-file-protection) for directories and hard links, [Mass storage](/storage) for sectors, and [Contiguous memory allocation](/understanding-memory-in-computing-from-physical-to-virtual) for first fit, best fit and fragmentation. Here KB, MB, GB and TB mean $2^{10}$, $2^{20}$, $2^{30}$ and $2^{40}$ bytes.

## Blocks and the layered file system {#layers}

A disk suits a file system because a block can be read, changed in memory and written back in place, and because any block can be reached directly. Data moves between memory and disk in whole **blocks** of one or more **sectors**, and a sector is 512 or 4096 bytes. In the running example a block is 4096 bytes and a sector 512, so a block spans 8 sectors. For this chapter a disk is a numbered array of blocks.

The file system is built in layers, each using the one below it.

- **Application programs** call `open`, `read` and `write` with names and file descriptors.
- The **logical file system** manages metadata: directories, protection, and each file's **file control block** (FCB), which holds its attributes and the location of its data. It turns a name into an FCB and never touches file data.
- The **file-organization module** maps a file's logical blocks 0, 1, 2, ... to physical disk blocks, and manages free space.
- The **basic file system** asks the driver for "block 9473" and keeps buffers and [caches of blocks](/free-space-performance-and-recovery#unified-cache).
- **I/O control**, the device drivers and interrupt handlers, turns that request into commands for the disk controller, above the **devices** themselves.

![Six stacked layers, from application programs at the top to the disk at the bottom, with arrows pointing down. Next to each layer is its step in reading 100 bytes at offset 5000: the logical file system finds the FCB through the file descriptor, the file-organization module computes 5000 = 1 × 4096 + 904 and maps logical block 1 to physical block 9473, the basic file system finds no buffer for block 9473 and asks the driver, and I/O control asks the controller for sectors 75784 to 75791.](figures/layers.svg)

*Figure 1. The layers of a file system, annotated with one read request.*

**Problem.** A process reads 100 bytes from a file whose offset is 5000. The FCB maps logical block 0 to physical block 7120, block 1 to 9473 and block 2 to 9474. Which sectors does the driver finally request?

> [!SOLUTION] Show solution
>
> 1. **Logical file system.** The descriptor leads to the open-file entry and the FCB; the offset is 5000.
> 2. **File-organization module.** $5000 = 1 \times 4096 + 904$, so the first byte is byte 904 of logical block 1. The last byte, $5000 + 100 - 1 = 5099$, is below 8192, so one block suffices. Logical block 1 is physical block 9473.
> 3. **Basic file system.** Block 9473 is in no buffer, so it asks the driver.
> 4. **I/O control.** Block 9473 starts at sector $9473 \times 8 = 75784$, so sectors 75784 to 75791 are requested.
> 5. Going back up, bytes 904 to 1003 of the buffer are copied out and the offset becomes 5100. Only the lowest layer knew about sectors.

The lower layers are shared: one I/O control and one basic file system serve every file system on the machine, and each file system supplies only its logical file system and file-organization module. Each layer adds work to every request, so real systems keep few layers. A machine often runs several file systems at once, such as ext4, FAT, NTFS, ISO 9660 and ZFS, and with FUSE a file system even runs as a user process. Linux hides them behind one interface, the subject of [VFS, NFS and modern file systems](/vfs-nfs-and-modern-file-systems#vfs).

<Quiz id="q1" />

## What lives on the disk {#on-disk}

A volume holds four kinds of structure.

- The **boot control block** holds code to [boot](/disk-management-swap-space-and-raid#boot) an operating system from the volume, and is empty on a volume without one. UFS calls it the boot block, NTFS the partition boot sector.
- The **volume control block** describes the volume: number and size of blocks, the free-block count and where free blocks are recorded, and the free-FCB count and where free FCBs are recorded. UFS and ext4 call it the **superblock**; NTFS keeps this in its master file table (MFT).
- The **directory structure** pairs each name with its FCB. In UFS a directory holds (name, inode number) pairs.
- **One FCB per file**, with a unique number. In UFS it is the **inode**; in NTFS a row of the MFT.

An FCB stores the permissions, owner, group and access-control list, the dates, the size, and the pointers to the data blocks. A classic Unix inode keeps `atime` (last access), `mtime` (last change of data) and `ctime` (last change of the inode itself, such as a `chmod`); [the c stands for change](/files-and-access-methods#stat). ext4 adds `crtime`, the creation time. The file's **name** is not in the FCB. It lives in a [directory entry](/directories-links-and-file-protection#inside-a-directory) that points to the FCB, which is why two [hard links](/directories-links-and-file-protection#hard-and-symbolic-links) can share one inode.

> [!IMPORTANT] What the superblock actually holds
>
> In UFS and ext2/ext3/ext4 the superblock records geometry and counts. Which blocks and inodes are free is kept in separate [**bitmaps**](/free-space-performance-and-recovery#bit-vectors), and the inodes sit in separate **inode tables**, one set per block group. Early Unix (Version 6) cached up to 100 free block numbers and 100 free inode numbers inside the superblock, but the full lists lived elsewhere even there.

### Inside a real ext4 volume {#real-ext4}

Consider a 200 MB ext4 volume made by mkfs.ext4 with 4096-byte blocks and otherwise default settings (e2fsprogs 1.47): 51200 blocks of 4096 bytes and 51200 inodes of 256 bytes, holding a directory `docs` with a 52-byte `note.txt`, and a file `todo.txt`. ext4 splits a volume into **block groups** of 32768 blocks, so there are 2 groups, the second shorter.

- **Block 0**: bytes 0 to 1023 are left for a boot loader and are zero here. The superblock starts at byte 1024, and its byte 56, volume byte 1080, holds the magic number 0xEF53, stored low byte first as `53 ef`. Tools check it first.
- **Blocks 1 to 29**: the group descriptors in block 1 say where each group's parts are, blocks 2 to 25 are reserved for that table to grow, and 26 to 29 are the block and inode bitmaps.
- **Blocks 30 to 3229**: the two inode tables of 1600 blocks each, both at the start of group 0. A block holds $4096/256 = 16$ inodes, so a group has $1600 \times 16 = 25600$.
- **Data**: the root directory is block 3230, `docs` is 7364 and the data of `note.txt` is 7365.
- **Block 32768**, the start of group 1, holds a backup superblock in case block 0 is damaged.

![Two stacks of boxes, one per block group; the boxes are not to scale. Group 0 spans blocks 0 to 32767: block 0 holds the empty boot area (bytes 0 to 1023) and the superblock at byte 1024 with magic EF53 at byte 1080; block 1 holds the group descriptors; blocks 2 to 25 are reserved for them; blocks 26 to 29 are the block and inode bitmaps; blocks 30 to 1629 are the inode table of group 0 and 1630 to 3229 that of group 1; then data blocks, with the root directory at 3230, docs at 7364 and note.txt at 7365. Group 1 spans blocks 32768 to 51199 and begins with a backup superblock and group descriptors, followed by data blocks.](figures/volume-layout.svg)

*Figure 2. The layout of the example ext4 volume.*

Although the files hold only a few bytes, 7393 of the 51200 blocks are in use, mostly by the inode tables (3200 blocks) and the journal (4096). Like UFS, ext4 creates every inode at format time; 51185 are free. Inodes are numbered from 1: inode 2 is always the root, 1 to 10 are reserved, 11 is `lost+found`, and here `docs`, `note.txt` and `todo.txt` are 13, 14 and 15. Inode 14 read from disk shows mode 0644, the owner, size 52, four times and a map from logical block 0 to block 7365, and no name.

### Finding an inode by its number {#inode-lookup}

**Problem.** With 256-byte inodes, 4096-byte blocks, 25600 inodes per group, and inode tables at blocks 30 to 1629 (group 0) and 1630 to 3229 (group 1), in which block and at which offset is inode 30000?

> [!SOLUTION] Show solution
>
> 1. Numbering starts at 1, so the index is $30000 - 1 = 29999$.
> 2. $29999 = 1 \times 25600 + 4399$: entry 4399 of group 1.
> 3. The entry starts $4399 \times 256 = 1126144$ bytes into group 1's table.
> 4. $1126144 = 274 \times 4096 + 3840$, so the inode is in block $1630 + 274 = 1904$ at offset 3840 (0xF00). The file-system debugger reports the same place.
>
> Forgetting to subtract 1 gives $30000 \bmod 25600 = 4400$, block 1905, offset 0, which is where inode 30001 lives.

> [!PROSES] Practice in Proses
> - [The on-disk layout](proses:topic/fsi-layout) lays out the superblock, bitmaps and inode table from the block size and the counts you choose.
> - [Commands and the blocks they change](proses:topic/fsi-commands) runs file commands one at a time and shows which blocks each one writes.
> - [The disk, block by block](proses:lesson/fi-disk) is a short lesson on how `mkfs` lays out a disk and what each command changes.

<Quiz id="q2" />

## In-memory structures and the life of an open file {#in-memory}

These structures are loaded at mount time and as files are used, and dropped at unmount.

- The [**mount table**](/free-space-performance-and-recovery#mounting) lists each mounted volume, its mount point and type. Mounting reads the superblock into memory; it is written back later, so its mount count changes from 0 to 1 after the first mount.
- The **directory-structure cache** keeps recently used directories.
- The **system-wide open-file table** holds, per open file, a copy of the FCB and a count of processes using it.
- The **per-process open-file table** holds, per file the process opened, a pointer to the system-wide entry, the current offset and the access mode. (Unix splits this further into [three tables](/files-and-access-methods#unix-tables) and keeps the offset in the shared middle one; the two-table model is enough here.)
- [**Buffers**](/the-kernel-io-subsystem#buffering) hold blocks in transit.

**Create.** To create `plan.txt`, the logical file system takes a free FCB from the pool made at format time, say inode 16, reads the directory, checks that the name is new, adds (plan.txt, 16) and writes the directory back. Unix treats a directory as a file whose type says "directory"; Windows uses separate system calls for directories.

**Open.** For `open("/docs/note.txt", O_RDONLY)` the kernel first checks the system-wide table. If the file is open already, it only raises the count. Otherwise it searches the root (`docs` is 13) and `docs` (`note.txt` is 14), copies FCB 14 into a new system-wide entry with count 1, and fills the lowest free slot of the process's table, slot 3 since 0 to 2 are the terminal, with offset 0, mode read and a pointer. The slot number is the **file descriptor** (a **file handle** in Windows).

**Read and close.** `read(3, buf, 20)` follows slot 3 to the FCB copy, finds block 7365, copies 20 bytes and sets the offset to 20. After `open`, only data blocks come from disk. `close(3)` removes slot 3 and drops the count to 0, and only then is the FCB written back, if it changed, and its entry removed. If another process still had the file open, the count would drop to 1 and nothing else would happen.

The program below does this on a real system. The offset lives in the open-file entry, so each `read` continues where the last stopped, and `fstat` returns the kernel's in-memory copy of the inode.

```c title="openread.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
    const char *text = "Directories map names to inodes, inodes map blocks.\n";
    int w = open("note.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (w < 0 || write(w, text, strlen(text)) < 0) return 1;
    close(w);

    int fd = open("note.txt", O_RDONLY);
    printf("open returned fd %d\n", fd);
    char buf[20];
    for (int i = 0; i < 2; i++) {
        ssize_t n = read(fd, buf, sizeof buf);
        long off = (long)lseek(fd, 0, SEEK_CUR);
        printf("read %zd bytes, offset now %ld\n", n, off);
    }
    struct stat st; fstat(fd, &st);
    printf("size %lld bytes, %ld link(s)\n",
           (long long)st.st_size, (long)st.st_nlink);
    close(fd);
    return 0;
}
```

```text output-of="openread.c"
open returned fd 3
read 20 bytes, offset now 20
read 20 bytes, offset now 40
size 52 bytes, 1 link(s)
```

### Counting disk reads for an open {#open-reads}

**Problem.** After mount only the superblock is in memory, and each directory fits in one block. Inodes 2, 13 and 14 are all in block 30, and the root, `docs` and the data of `note.txt` are blocks 3230, 7364 and 7365. How many disk reads do `open("/docs/note.txt")` and a read of its first 20 bytes take with no cache, and with a buffer cache that keeps every block read?

> [!SOLUTION] Show solution
>
> 1. Inode 2 (block 30), then the root directory (block 3230), which maps `docs` to 13.
> 2. Inode 13 (block 30 again), then `docs` (block 7364), which maps `note.txt` to 14.
> 3. Inode 14 (block 30 again). The open is done.
> 4. The data block 7365.
>
> With no cache that is **6** reads. With a buffer cache block 30 is read once, so **4**. Counting one read per inode is the trap: a block holds 16 inodes, and 2, 13 and 14 share block 30. A second process opening the file later needs no read for the FCB at all.

<Quiz id="q3" />

## Implementing a directory {#directory-implementation}

A directory maps names to FCB numbers, for example (notes.txt, 1043). [Each path component](/directories-links-and-file-protection#inside-a-directory) costs one directory search; `create` searches first, since the name must be new; and `delete` searches, removes the entry and frees its space.

### Linear list {#linear-list}

A **linear list** keeps the entries one after another. Search compares names in order; create reads the whole list and appends; delete marks the entry unused, moves the last entry into the gap, or puts the slot on a free list. A sorted list allows binary search but must shift entries on every create and delete. The linear search on every open is the cost, which is why systems cache recent directory entries.

**Problem.** A linear list holds 3000 entries of 32 bytes in 4 KB blocks. How many blocks does it use, and how many block reads do a successful lookup and a create need?

> [!SOLUTION] Show solution
>
> 1. A block holds $4096/32 = 128$ entries, and $3000/128 \approx 23.4$, so 24 blocks, the last holding 56 entries.
> 2. A successful lookup stops about halfway on average, after roughly 12 blocks.
> 3. A create must first prove the name absent, which means reading all 24 blocks. Create is the most expensive operation of the three.

### Hash table {#hash-table}

A **hash table** hashes the name to a slot that points into the list, so a search becomes one calculation and one probe. Two names hashing to one slot **collide**; with **chained overflow** each slot heads a list, and long chains slow searches again. The table size is also fixed: a table of 64 slots uses $h \bmod 64$, and growing to 128 means rehashing every name with $h \bmod 128$.

The program below hashes names by the sum of their character codes mod 8 and inserts cat, dog, emu, act and owl.

```c title="dirhash.c"
#include <stdio.h>
#include <string.h>

#define SLOTS 8
static const char *chain[SLOTS][4];   /* slot h heads a short chain */
static int len[SLOTS];

static int hash(const char *s) {      /* sum of character codes, mod 8 */
    int sum = 0;
    while (*s) sum += (unsigned char)*s++;
    return sum % SLOTS;
}

int main(void) {
    const char *add[] = {"cat", "dog", "emu", "act", "owl"};
    for (int i = 0; i < 5; i++) {
        int h = hash(add[i]);
        chain[h][len[h]++] = add[i];   /* append at the chain's end */
        printf("%s -> slot %d\n", add[i], h);
    }
    const char *find[] = {"owl", "god"};
    for (int i = 0; i < 2; i++) {
        int h = hash(find[i]), c = 0, found = 0;
        while (c < len[h] && !found) found = !strcmp(chain[h][c++], find[i]);
        printf("%s: %s after %d compares\n", find[i], found ? "found" : "absent", c);
    }
    return 0;
}
```

```text output-of="dirhash.c"
cat -> slot 0
dog -> slot 2
emu -> slot 7
act -> slot 0
owl -> slot 2
owl: found after 2 compares
god: absent after 2 compares
```

The sums are 312, 314, 327, 312 and 338. Act collides with cat in slot 0 and owl ($338 = 42 \times 8 + 2$) joins dog in slot 2. Owl is found in 2 compares where the list needs 5, and the absent god (also 314) is rejected in 2 where the list reads all 5. A sum ignores letter order, so anagrams always collide; real file systems use hashes that mix bits well.

> [!DEEPER] Going deeper: the ext4 hash tree
>
> ext4's `dir_index` feature avoids rehashing with a **hash tree** (htree). Each name gets a 32-bit hash with a per-volume seed. The first block of a large directory is a root of sorted hash ranges, each naming a leaf block, and names inside a leaf are unordered. A lookup hashes the name, binary-searches the root and reads one leaf, 2 blocks as long as one root can index every leaf; a larger directory adds a level of interior index blocks, one more read per level. A full leaf splits in two and the root gains a range, so nothing is rehashed. A small directory stays a one-block list. Indexing a directory of 1000 names on a test volume gave a root with 5 ranges (room for 507) and 5 leaves, and the lookup of `f0500` read the root and leaf 5.
>
> xv6 keeps the plain linear list. [`dirlookup`](xv6:kernel/fs.c#dirlookup) reads a directory's 16-byte entries (a 2-byte inode number and a 14-byte name) one after another until a name matches, which suits its small directories.

<Quiz id="q4" />

## Allocation methods {#allocation}

The file-organization module decides which blocks each file gets, balancing good use of space against fast access to any block. **Contiguous** allocation gives a file one run of blocks, **linked** allocation chains blocks anywhere (the FAT is its table form), and **indexed** allocation gathers a file's pointers in an index block. Below, the FCB is always in memory.

### Contiguous allocation {#contiguous}

On a 32-block disk the directory says `notes` starts at block 3 with length 2, `photo` at 10 with length 6, `song` at 20 with length 3 and `log` at 25 with length 2. Only start and length are stored. Sequential access barely moves the head, and block $i$ of a file is disk block $\text{start} + i$, one addition. With 1024-byte blocks, byte 4500 of `photo` is byte 404 of logical block 4 ($4500 = 4 \times 1024 + 404$), disk block 14, one read. Byte 6200 is in logical block 6, past the end of a 6-block file; answering block 16 is a classic slip.

**Choosing a hole.** The free space forms holes of 3 blocks at 0, 5 at 5, 4 at 16, 2 at 23 and 5 at 27, 19 blocks in all. New files need 4, 5 and 5 blocks, in that order. The strategies are those of [contiguous memory allocation](/understanding-memory-in-computing-from-physical-to-virtual#fits).

- **First fit** takes the first large-enough hole: the 4-block file goes to 5 (leaving block 9 alone), the first 5-block file to 27, and the second fails. Ten blocks are free, in holes of 3, 1, 4 and 2.
- **Best fit** takes the smallest large-enough hole: 4 into the exact hole at 16, 5 into the exact hole at 5, and 5 into 27. All fit.

![Three copies of a 32-block disk drawn as four rows of eight blocks. The top copy shows notes in blocks 3 to 4, photo in 10 to 15, song in 20 to 22 and log in 25 to 26, with the five free holes. The middle copy shows first fit: file A in blocks 5 to 8, file B in 27 to 31, and file C failing although 10 blocks are free. The bottom copy shows best fit: A in 16 to 19, B in 5 to 9 and C in 27 to 31.](figures/contiguous-fits.svg)

*Figure 3. Contiguous allocation on a 32-block disk under first fit and best fit.*

The failure is [**external fragmentation**](/understanding-memory-in-computing-from-physical-to-virtual#fragmentation): enough free blocks, in pieces too small. Best fit does not always win, and first fit is faster. [**Compaction**](/understanding-memory-in-computing-from-physical-to-virtual#compaction) merges the holes by moving files, which is slow on a disk. Contiguous allocation also needs the size at creation: a copy knows it, a log file does not. Reserve too little and the file must be moved to a larger hole; reserve too much and space sits idle. A fix is to add another contiguous chunk, an **extent**, when the first fills, each recorded as start, count and a link, such as 3 blocks at 40, then 2 at 12, then 4 at 25. [Extents return in ext4](#extents).

### Linked allocation {#linked}

In **linked allocation** each block's last 4 bytes hold the next block's number, and the directory holds the first and last block. In Figure 4, `song` runs 6 → 19 → 3 → 27 → 12, and block 12 holds $-1$ for the end. Any free block will do, so there is no external fragmentation, and a file grows without declaring its size. Only sequential access is efficient: reaching block $i$ means reading blocks $0$ to $i-1$ first, since each holds the next address. And every block gives 4 bytes to the pointer.

**Problem.** Blocks are 512 bytes and pointers 4 bytes. How many blocks does a 4096-byte file need, and how many reads does byte 3000 take?

> [!SOLUTION] Show solution
>
> 1. Each block carries $512 - 4 = 508$ data bytes.
> 2. $4096/508 \approx 8.06$, so **9** blocks. Dividing by 512 gives 8 and forgets the pointers.
> 3. $3000 = 5 \times 508 + 460$: byte 460 of chain block 5.
> 4. Blocks 0 to 4 must be read to find block 5: **6** reads. The pointers use $4/512 \approx 0.78\%$ of the disk.

Proses can walk a linked file to block 5 on a small demonstration disk, one hop at a time. It also counts the read of the inode, so it shows 7 reads where the count above is 6.

<ProsesReplay topic="fsi-reach" input="verify/proses/linked-walk.json" label="Replay the walk to block 5 of a linked file in Proses" />

**Clusters** of 4 blocks with one pointer each cut the overhead to $4/2048 \approx 0.2\%$ and mean fewer seeks, at the cost of [internal fragmentation](/files-and-access-methods#packing) in a half-empty last cluster. **Reliability** is the other weakness: one bad pointer loses the rest of the file or splices it into another chain. Doubly linked blocks, or the file's identity and block number in every block, allow repair but cost more space.

<Quiz id="q5" />

### The file allocation table {#fat}

The **file allocation table** (FAT) of MS-DOS, still used on USB drives and memory cards, moves the pointers into a table at the start of the volume. Entry $n$ belongs to block (cluster) $n$ and holds the next cluster, an end-of-file mark, or 0 for free; entries 0 and 1 are reserved. In Figure 4 the entries 6 → 19 → 3 → 27 → 12 → EOF form the `song` chain, and `memo` uses 14 → 15 → 22. A file grows by linking in an entry that holds 0.

![Top: the linked allocation of song as five disk blocks, 6, 19, 3, 27 and 12, each with the next block number in its last four bytes and -1 in block 12; the directory entry gives first block 6 and last block 12. Bottom: a FAT drawn as a grid of entries 0 to 27. Entries 0 and 1 are reserved, entry 6 holds 19, 19 holds 3, 3 holds 27, 27 holds 12 and 12 holds EOF, highlighted as the song chain; entries 14, 15 and 22 form the chain of memo; the other entries hold 0 for free.](figures/linked-fat.svg)

*Figure 4. One file in linked allocation (top) and in a FAT (bottom).*

With the FAT cached, the chain is walked in memory and only the wanted cluster is read, so direct access is fast again. Uncached, the head returns to the FAT before every block. The FAT itself is the weak spot, so volumes keep two copies.

**Problem.** `map.dat` starts at cluster 11, clusters are 2048 bytes, and the cached FAT holds 11 → 4, 4 → 14, 14 → 7, 7 → 9 and 9 → EOF. Give the chain, the possible sizes, the cluster of byte 7000 and the disk reads.

> [!SOLUTION] Show solution
>
> 1. The chain is 11, 4, 14, 7, 9: five clusters, so the file has 8193 to 10240 bytes.
> 2. $7000 = 3 \times 2048 + 856$: byte 856 of chain index 3, cluster 7.
> 3. The walk 11 → 4 → 14 → 7 is in memory; only cluster 7 is read: **1** read. Counting 4 reads, as in linked allocation, is the trap.

<details><summary>Full program</summary>

```c title="fatwalk.c"
#include <stdio.h>

#define EOC (-1)                      /* end-of-chain mark */

int main(void) {
    int fat[16] = {0};                /* 0 means the cluster is free */
    fat[11] = 4; fat[4] = 14; fat[14] = 7; fat[7] = 9; fat[9] = EOC;
    int first = 11, cluster_size = 2048;   /* first cluster from the directory */

    int n = 0;
    printf("chain:");
    for (int c = first; c != EOC; c = fat[c], n++) printf(" %d", c);
    printf(" (%d clusters, %d to %d bytes)\n", n,
           (n - 1) * cluster_size + 1, n * cluster_size);

    long byte = 7000;
    long k = byte / cluster_size, off = byte % cluster_size;
    int c = first;
    for (long i = 0; i < k; i++) c = fat[c];   /* walk the table in memory */
    printf("byte %ld: chain index %ld, cluster %d, offset %ld\n", byte, k, c, off);
    return 0;
}
```

```text output-of="fatwalk.c"
chain: 11 4 14 7 9 (5 clusters, 8193 to 10240 bytes)
byte 7000: chain index 3, cluster 7, offset 856
```

</details>

> [!DEEPER] Going deeper: a real FAT16 volume
>
> A 16 MB FAT16 image with 512-byte sectors and 2-sector clusters has 2 reserved sectors (the first is the boot sector holding these numbers), 2 FATs of 64 sectors and a fixed root directory of 512 entries of 32 bytes. So FAT 1 is at byte 1024, FAT 2 at $66 \times 512 = 33792$, the root at $130 \times 512 = 66560$ and the data at $66560 + 16384 = 82944$, which is cluster 2; cluster $n$ starts at $82944 + (n-2) \times 1024$.
>
> A directory entry has the 8.3 name in bytes 0 to 10, attributes in byte 11 (0x20 is the archive bit of a new file), the first cluster in bytes 26 to 27 and the size in bytes 28 to 31, low byte first. After copying two 2048-byte files `a.txt` and `b.txt`, deleting `a.txt` and copying the 5000-byte `c.txt`, its entry ends in `02 00 88 13 00 00`: cluster 2 and size 0x1388, 5000. The FAT gives the chain 2, 3, 6, 7, 8: `c.txt` reused the hole of `a.txt`, skipped `b.txt` at 4 and 5, and continued at 6. Large volumes make caching harder: an 8 GB FAT32 volume with 4 KB clusters has an 8 MB table.

### Indexed allocation {#indexed}

**Indexed allocation** aims for direct access without fragmentation: a file's pointers go into its own **index block**, whose number is in the directory entry. If `notes` has index block 14 holding 6, 21, 3, 17 and 30, then logical block 0 is disk block 6, and so on; a $-1$ marks an unused slot. With 2 KB blocks and 4-byte pointers an index block has 512 slots. To read logical block $i$, read the index block and then the block in entry $i$. Any free block will do.

**Problem.** With 2048-byte blocks and that index block (not yet in memory), which disk block holds byte 9000, and how many reads does it take?

> [!SOLUTION] Show solution
>
> 1. $9000 = 4 \times 2048 + 808$: byte 808 of logical block 4.
> 2. Entry 4 holds 30, so it is byte 808 of disk block 30; the blocks in between are never touched.
> 3. Index block, then block 30: **2** reads, and 1 once the index is cached. Linked allocation would need 5. Entry 4 is the fifth pointer; counting from 1 is the trap.

The cost is a whole index block per file. A 2-block file uses 2 of 512 slots and wastes 510 slots, 2040 bytes, where linked allocation spends 8 bytes. A large file needs more than one index block, and there are three ways to provide them.

### Index blocks for large files {#large-index}

**Linked scheme.** Slots 0 to 510 point to data and slot 511 links to the next index block. A 1500-block file needs $\lceil 1500/511 \rceil = 3$ index blocks, A, B and C, with 511, 511 and 478 pointers. The file can grow without limit, but reaching its end walks the chain.

**Problem.** With the FCB holding A's address, which index block and entry serve logical block 1200, and how many reads are needed?

> [!SOLUTION] Show solution
>
> 1. $\lfloor 1200/511 \rfloor = 2$, so the third index block, C.
> 2. A and B cover 1022 blocks, so the entry is $1200 - 1022 = 178$.
> 3. A gives B's address, B gives C's, C gives the data address: A, B, C and data, **4** reads.
>
> Dividing by 512 finds C but gives entry 176, a wrong pointer, because one slot per block is the link.

**Multilevel index.** An outer block points to second-level blocks, which point to data. Two levels of 512 reach $512^2 = 262144$ blocks, 512 MB at 2 KB. Block 1200 uses outer entry $\lfloor 1200/512 \rfloor = 2$ and inner entry $1200 \bmod 512 = 176$, and every block costs 3 reads. Three levels reach 256 GB, one more read. It is the idea of a [multi-level page table](/page-table-structures-and-sharing#two-level-paging).

> [!PROSES] Practice in Proses
> - [Five ways to allocate blocks](proses:topic/fsi-alloc) runs the same files under each method and shows the fragmentation, the moves and the failures.
> - [Finding block k: the cost of each method](proses:topic/fsi-reach) walks to one block under each method and counts the disk reads.
> - [Linked allocation, the walk hops](proses:setup/fs/4) is a disk setup where you follow the chain of a linked file.
> - [Five methods side by side](proses:exercise/fi-x-alloc-table) is a table to fill in, one row per method.

<Quiz id="q6" />

## The Unix inode: the combined scheme {#unix-inode}

The **combined scheme** of UFS keeps 15 block pointers in the inode, after the mode, owners, times and size.

- **12 direct** pointers lead straight to data blocks 0 to 11.
- The **single indirect** pointer leads to an index block of data pointers.
- The **double indirect** pointer leads to an index block of pointers to index blocks.
- The **triple indirect** pointer adds a third level.

A small file needs no index block, and a large one gains levels only as it grows.

![An inode drawn as a tall box with the attributes at the top and fifteen pointer slots below. The twelve direct slots point straight to data blocks. The single indirect slot points to one index block of 512 pointers, which point to data blocks. The double indirect slot points to an index block whose 512 entries point to further index blocks, which point to data. The triple indirect slot has three levels of index blocks above the data. With 2 KB blocks and 4-byte pointers the capacities are 24 KB direct, 1 MB single, 512 MB double and 256 GB triple.](figures/inode-tree.svg)

*Figure 5. The Unix inode and the capacity of each part for 2 KB blocks.*

### The maximum file size {#max-file-size}

**Problem.** An inode has 12 direct, 1 single, 1 double and 1 triple indirect pointer, with 2 KB blocks and 4-byte pointers. What is the largest file?

> [!SOLUTION] Show solution
>
> 1. A block holds $2048/4 = 512$ pointers.
> 2. Direct: $12 \times 2\text{ KB} = 24\text{ KB}$.
> 3. Single: $512 \times 2\text{ KB} = 1\text{ MB}$.
> 4. Double: $512^2 \times 2\text{ KB} = 512\text{ MB}$.
> 5. Triple: with $512 = 2^9$ and $2\text{ KB} = 2^{11}$ bytes,
>
>    $$
>    512^3 \times 2^{11} = 2^{38} = 256\text{ GB}.
>    $$
>
> 6. In all
>
>    $$
>    \begin{aligned}
>    &24\text{ KB} + 1\text{ MB}\\
>    &\ + 512\text{ MB} + 256\text{ GB}\\
>    &\approx 256.5\text{ GB},
>    \end{aligned}
>    $$
>
>    exactly 275415851008 bytes, almost all from the triple indirect pointer.

With block size $B$ and $a$-byte pointers, $p = B/a$ and

$$
\text{max} = B\,(12 + p + p^2 + p^3).
$$

The usual slips are forgetting the 12 direct blocks and taking a KB as 1000 bytes. Also check the disk: a 4-byte block number names only $2^{32}$ blocks, 8 TB at 2 KB, which is above 256.5 GB, so here the tree is the limit.

> [!DEEPER] Going deeper: the field that runs out first
>
> ext2 uses exactly this inode. Its tree allows about 16 GB with 1 KB blocks and 256 GB with 2 KB blocks, its documented limits. With 4 KB blocks the tree allows about 4 TB, yet the limit is 2 TB, because the inode counts allocated space in 512-byte units in a 32-bit field. A complete interview answer names whichever runs out first: the tree, the block-number width or a size counter.

### From a byte offset to a block {#offset-to-block}

**Problem.** With 2 KB blocks, 512 pointers per block and the inode in memory, where is byte 5,000,000 and how many reads does it take?

> [!SOLUTION] Show solution
>
> 1. $5000000 = 2441 \times 2048 + 832$: byte 832 of logical block 2441.
> 2. Subtract the direct blocks, $2441 - 12 = 2429$, then the single indirect ones, $2429 - 512 = 1917$. That is below $512^2$, so the block is under the double indirect pointer.
> 3. $1917 = 3 \times 512 + 381$: entry 3 of the double indirect block, entry 381 of that second-level block.
> 4. Double indirect block, second-level block, data block: **3** reads.
>
> Subtracting only the 12 direct blocks gives $2429 = 4 \times 512 + 381$, entry 4, the wrong second-level block.

The program below applies this rule: subtract 12, then $p$, then $p^2$, and stop at the first level whose range contains the block.

```c title="inode_map.c"
#include <stdio.h>
#define NDIRECT 12

/* Pointer that serves logical block lb, index per level, reads (inode in memory). */
static int locate(long lb, long p, long idx[3], const char **kind) {
    if (lb < NDIRECT) { *kind = "direct"; idx[0] = lb; return 1; }
    lb -= NDIRECT;
    if (lb < p) { *kind = "single"; idx[0] = lb; return 2; }
    lb -= p;
    if (lb < p * p) { *kind = "double"; idx[0] = lb / p; idx[1] = lb % p; return 3; }
    lb -= p * p;
    *kind = "triple"; idx[0] = lb / (p * p); idx[1] = lb / p % p; idx[2] = lb % p;
    return 4;
}

int main(void) {
    long block = 2048, p = block / 4;            /* 2 KB blocks, 4-byte pointers */
    long long max = (NDIRECT + p + p * p + (long long)p * p * p) * block;
    printf("%ld pointers per block, largest file %lld bytes\n", p, max);
    long bytes[] = {10240, 2048000, 5000000};
    for (int i = 0; i < 3; i++) {
        long lb = bytes[i] / block, idx[3] = {0}; const char *kind;
        int reads = locate(lb, p, idx, &kind);
        printf("byte %ld: block %ld offset %ld, %s [%ld %ld], reads %d\n",
               bytes[i], lb, bytes[i] % block, kind, idx[0], idx[1], reads);
    }
}
```

```text output-of="inode_map.c"
512 pointers per block, largest file 275415851008 bytes
byte 10240: block 5 offset 0, direct [5 0], reads 1
byte 2048000: block 1000 offset 0, double [0 476], reads 3
byte 5000000: block 2441 offset 832, double [3 381], reads 3
```

### Counting index blocks {#index-block-count}

**Problem.** In the same scheme, how many index blocks does a file of exactly 3 MB use, and how many blocks in all?

> [!SOLUTION] Show solution
>
> 1. $3\text{ MB}/2\text{ KB} = 1536$ data blocks; minus 12 direct leaves 1524.
> 2. The single indirect block covers 512, leaving 1012.
> 3. $1012/512 \approx 1.98$, so 2 second-level blocks, plus the double indirect block itself.
> 4. Index blocks: $1 + 1 + 2 = 4$; all blocks: $1536 + 4 = 1540$. Forgetting the double indirect block itself is the trap.

The full program adds `index_blocks`, which counts the index blocks of an $n$-block file the same way.

<details><summary>Full program</summary>

```c title="inode_blocks.c"
#include <stdio.h>
#define NDIRECT 12

/* Pointer that serves logical block lb, index per level, reads (inode in memory). */
static int locate(long lb, long p, long idx[3], const char **kind) {
    if (lb < NDIRECT) { *kind = "direct"; idx[0] = lb; return 1; }
    lb -= NDIRECT;
    if (lb < p) { *kind = "single"; idx[0] = lb; return 2; }
    lb -= p;
    if (lb < p * p) { *kind = "double"; idx[0] = lb / p; idx[1] = lb % p; return 3; }
    lb -= p * p;
    *kind = "triple"; idx[0] = lb / (p * p); idx[1] = lb / p % p; idx[2] = lb % p;
    return 4;
}

/* Index (indirect) blocks a file of n data blocks needs. */
static long index_blocks(long n, long p) {
    long t = 0;
    n -= NDIRECT; if (n <= 0) return 0;
    t += 1; n -= p; if (n <= 0) return t;                   /* single indirect */
    long d = n < p * p ? n : p * p;
    t += 1 + (d + p - 1) / p; n -= d; if (n <= 0) return t; /* double and children */
    return t + 1 + (n + p * p - 1) / (p * p) + (n + p - 1) / p;   /* triple */
}

int main(void) {
    long block = 2048, p = block / 4;            /* 2 KB blocks, 4-byte pointers */
    long long max = (NDIRECT + p + p * p + (long long)p * p * p) * block;
    printf("%ld pointers per block, largest file %lld bytes\n", p, max);
    long bytes[] = {10240, 2048000, 5000000};
    for (int i = 0; i < 3; i++) {
        long lb = bytes[i] / block, idx[3] = {0}; const char *kind;
        int reads = locate(lb, p, idx, &kind);
        printf("byte %ld: block %ld offset %ld, %s [%ld %ld], reads %d\n",
               bytes[i], lb, bytes[i] % block, kind, idx[0], idx[1], reads);
    }
    long files[][2] = {{1536, 512}, {300, 256}, {3072, 256}};   /* {blocks, p} */
    for (int i = 0; i < 3; i++) {
        long n = files[i][0], ib = index_blocks(n, files[i][1]);
        printf("%ld data blocks, %ld pointers per block: %ld index blocks, %ld in all\n",
               n, files[i][1], ib, n + ib);
    }
}
```

```text output-of="inode_blocks.c"
512 pointers per block, largest file 275415851008 bytes
byte 10240: block 5 offset 0, direct [5 0], reads 1
byte 2048000: block 1000 offset 0, double [0 476], reads 3
byte 5000000: block 2441 offset 832, double [3 381], reads 3
1536 data blocks, 512 pointers per block: 4 index blocks, 1540 in all
300 data blocks, 256 pointers per block: 3 index blocks, 303 in all
3072 data blocks, 256 pointers per block: 13 index blocks, 3085 in all
```

</details>

Its second file is a prediction for ext2, which still uses this block map. With 1 KB blocks a block holds 256 pointers, so a 300-block file uses 12 direct blocks, 256 under the single indirect block and 32 under the double indirect block with one second-level block: 3 index blocks, 303 in all.

> [!REALRUN] On a real machine
>
> A 32 MB ext2 image with 1 KB blocks, holding a 300 KB file of random bytes, was built in an ordinary file and the file's inode printed with the ext2 debugger (file blocks in parentheses, disk blocks after the colon):
>
> ```text
> Size: 307200   Blockcount: 606
> (0-11):658-669
> (IND):670
> (12-267):671-926
> (DIND):927
> (IND):928
> (268-299):929-960
> TOTAL: 303
> ```
>
> IND is the single indirect block, covering file blocks 12 to 267. DIND is the double indirect block, and the IND below it covers 268 to 299. The total is 300 data blocks plus 3 index blocks, and the block count is in 512-byte units, 303 KB.

The last byte of that file, byte 307,199, is in logical block 299, since $307199 = 299 \times 1024 + 1023$. After the 12 direct blocks and the 256 of the single indirect block, $299 - 12 - 256 = 31$, so it is reached through entry 0 of the double indirect block and entry 31 of the block below: 3 reads with the inode in memory. Proses walks to this byte and counts the read of the inode as well, so it shows 4.

<ProsesReplay topic="fsi-inode" input="verify/proses/inode-walk.json" label="Replay the walk to byte 307,199 in Proses" />

![Screenshot of Proses at the end of a walk through an inode's double indirect pointer. A table lists the file block, the offset and the pointers per block. Below it the inode points to an index block, an entry of which points to a second index block, an entry of which points to the data block that holds the byte.](figures/proses-inode-walk.png)

*Figure 6. The walk to the last byte of the example file, in Proses (proses.jyotiprakash.org).*

> [!DEEPER] Going deeper: the inode in xv6
>
> xv6, a small teaching kernel, uses a shortened form of this inode. Its [on-disk inode](xv6:kernel/fs.h#L32) has 12 direct pointers and one single indirect pointer, no double or triple level. With 1024-byte blocks and 4-byte pointers a block holds 256 pointers, so [`MAXFILE`](xv6:kernel/fs.h#L28) is $12 + 256 = 268$ blocks, 268 KB. [`bmap`](xv6:kernel/fs.c#bmap) applies the rule of this section: it subtracts 12 from the block number, looks in the single indirect block next, allocates a block when the slot is empty, and panics beyond the end. The disk layout in [`fs.h`](xv6:kernel/fs.h#L13) agrees with the ext volumes above: a boot block, the superblock, a log, the inode blocks, a free bitmap and then the data blocks, so the inodes and the bitmap are separate from the superblock.

> [!PROSES] Practice in Proses
> - [Walking an inode to byte N](proses:topic/fsi-inode) walks from the inode through its indirect blocks to a byte you choose.
> - [Byte N through double indirect](proses:setup/fs/3) is a disk setup where a file reaches into its double indirect block.
> - [Through the single-indirect block](proses:exercise/fi-x-walk-single) asks you to do the walk to one byte yourself.
> - [The largest file, wide pointers](proses:exercise/fi-x-max-2) asks for the largest file when the pointers are wider.

<Quiz id="q7" />

### Comparing the methods {#performance}

With the FCB, inode and FAT in memory and nothing else cached, reading logical blocks 5 and 1000 of a large file with 2 KB blocks takes:

| Method | Block 5 | Block 1000 |
|:--|--:|--:|
| Contiguous | 1 | 1 |
| Linked | 6 | 1001 |
| FAT (cached) | 1 | 1 |
| Chained index blocks (511 pointers) | 2 | 3 |
| Two-level index | 3 | 3 |
| Unix inode | 1 | 3 |

Linked allocation needs $i + 1$ reads for block $i$. With chained index blocks, block 1000 is in B, since $\lfloor 1000/511 \rfloor = 1$. In the inode, block 5 is direct and $1000 - 12 - 512 = 476$ puts block 1000 under the double indirect pointer. The inode gives small files contiguous speed and still handles large ones. Some systems choose per file (contiguous for direct access with a declared size, linked for sequential files), and some start small files contiguous and switch to indexed as they grow. A hard-disk read costs as much time as millions of instructions, so spending instructions to save reads pays; on SSDs reads are fast and the code path must be short too.

## Extents {#extents}

A block map spends one pointer per block: an 8 MB file of 4 KB blocks needs 2048 pointers and, with 1024 pointers per block, 3 index blocks. If the blocks are consecutive, one record suffices: logical 0, length 2048, physical start. Such a run is an **extent**, and a file becomes a list of extents, contiguous allocation in pieces. Holes and fragmentation mean more extents. [ext4](/vfs-nfs-and-modern-file-systems#ext4-extents), XFS and btrfs use extents.

### The extent tree in ext4 {#extent-tree}

ext4 reuses the inode's 60-byte area, ext2's 15 pointers of 4 bytes, for a 12-byte **header** and four 12-byte **extents**: $12 + 4 \times 12 = 60$.

- The **header** holds the magic number 0xF30A, the entries in use, the maximum (4 in the inode), the **depth** and a 4-byte generation field.
- An **extent** holds its first logical block (4 bytes), its length (2 bytes) and its physical start (6 bytes, a 48-bit block number). An initialized extent covers at most 32768 blocks, 128 MB with 4 KB blocks.

A fifth extent does not fit. ext4 then allocates a **leaf** block, moves the four extents into it with the fifth, and leaves in the inode a header of depth 1 and one 12-byte **index entry**: first logical block (4 bytes), leaf block number (6 bytes), 2 unused bytes. Depth 0 means the entries are extents; above 0 they are index entries. A 4 KB leaf holds $(4096 - 12)/12 = 340$ extents. Reading a block then costs the leaf plus the data block, 2 reads with the inode in memory.

![Left: an ext4 inode's 60-byte block area with depth 0, a 12-byte header and four 12-byte extents for file g4, each one block long: logical 0 at 2097, 2 at 2098, 4 at 2099 and 6 at 2100. Right: file g5 with a fifth extent; the inode area now has a header with depth 1 and one index entry covering logical 0 onward and pointing to leaf block 2106. The leaf has a header with 5 entries and room for 340, and five extents: logical 0 at 2101, 2 at 2102, 4 at 2103, 6 at 2104 and 8 at 2105.](figures/extent-tree.svg)

*Figure 7. Four extents fit in the inode; a fifth moves them into a leaf block.*

### Holes and sparse files {#sparse-files}

A block that was never written is a **hole**: it has no disk block and reads as zeros, and in a block map it is a pointer of 0. A file made mostly of holes is **sparse**. Its size says how far it extends and its allocated blocks how much disk it uses. The program below writes 4 KB blocks only at the listed positions: `g4` gets blocks 0, 2, 4 and 6, `g5` also block 8, and `sparse` only block 100000. Holes separate the written blocks, so each becomes its own extent.

```c title="holes.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Write 4 KiB blocks only at the logical block numbers listed; the rest are holes. */
static void make(const char *name, const long *blocks, int n) {
    char buf[4096];
    memset(buf, 'x', sizeof buf);
    int fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    for (int i = 0; i < n; i++)
        if (pwrite(fd, buf, sizeof buf, blocks[i] * 4096) < 0) perror(name);
    close(fd);
    struct stat st; stat(name, &st);
    printf("%-6s size %9lld bytes, allocated %3lld KiB\n", name,
           (long long)st.st_size, (long long)st.st_blocks / 2);
}

int main(void) {
    long g4[] = {0, 2, 4, 6}, g5[] = {0, 2, 4, 6, 8}, sp[] = {100000};
    make("g4", g4, 4);
    make("g5", g5, 5);
    make("sparse", sp, 1);
}
```

> [!REALRUN] On a real machine
>
> On the test machine's working file system the program prints:
>
> ```text
> g4     size     28672 bytes, allocated  16 KiB
> g5     size     36864 bytes, allocated  20 KiB
> sparse size 409604096 bytes, allocated   4 KiB
> ```
>
> Copied with an 8 MB random file `movie` into a fresh 64 MB ext4 image with 4 KB blocks, the debugger shows `movie` as one extent (logical 0 to 2047 at 2107 to 4154), `g4` as four one-block extents at depth 0, and `g5` at depth 1:
>
> ```text
> Level Entries       Logical      Physical Length Flags
>  0/ 1   1/  1     0 -     8  2106              9
>  1/ 1   1/  5     0 -     0  2101 -  2101      1
>  1/ 1   2/  5     2 -     2  2102 -  2102      1
>  1/ 1   3/  5     4 -     4  2103 -  2103      1
>  1/ 1   4/  5     6 -     6  2104 -  2104      1
>  1/ 1   5/  5     8 -     8  2105 -  2105      1
> ```
>
> The first row is the inode's index entry pointing to leaf 2106, and the five below are the leaf's extents, so `g5` occupies 24 KB in the image (5 data blocks and the leaf) against 16 KB for `g4`. `sparse` is a single extent at logical 100000, with size $100001 \times 4096$ bytes and 4 KB allocated.
>
> On ext4 itself `stat` would report 24 KiB for `g5`, because `st_blocks` also counts the leaf block (`debugfs` shows Blockcount 48, in 512-byte units).

<Quiz id="q8" />

## Free space comes next {#free-space-next}

Every method above began with "take a free block", and the superblock only counts them. [Bitmaps](/free-space-performance-and-recovery#bit-vectors), free lists, grouping, counting and TRIM, the buffer and page caches, and repair after a crash by [consistency checking](/free-space-performance-and-recovery#fsck) or [journaling](/free-space-performance-and-recovery#journaling) are the subject of [Free-space management, performance and recovery](/free-space-performance-and-recovery). Mixed numericals on all these methods are in [File systems practice](/file-systems-practice#allocation).

## Sources {#sources}

- The layers, on-disk and in-memory structures, directory implementations and allocation methods follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, chapter "File-System Implementation".
- The ext2 and ext4 formats follow the Linux kernel documentation, "ext4 Data Structures and Algorithms" and the ext2 documentation; the FAT layout follows Microsoft's FAT32 File System Specification.
