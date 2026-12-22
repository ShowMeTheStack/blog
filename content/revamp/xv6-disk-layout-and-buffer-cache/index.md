---
title: "The File System I: Layers, the Disk Layout and the Buffer Cache"
slug: "xv6-disk-layout-and-buffer-cache"
date: "2026-12-22"
updated: "2026-12-22"
description: "The bottom of the xv6 file system: its seven layers, what each of the 2000 blocks of fs.img holds, the superblock, how mkfs writes the first image, how balloc() and bfree() use the bitmap, and the buffer cache of 30 buffers with its LRU ring, bget(), bread(), brelse() and per-buffer sleep-locks."
tags: [xv6, risc-v, file-system, disk-layout, superblock, mkfs, bitmap, buffer-cache, lru, kernel]
series: "xv6"
series_order: 23
teaches: [xv6-fs-seven-layers, xv6-disk-layout, xv6-superblock, xv6-mkfs, xv6-balloc-bfree, xv6-struct-buf, xv6-bcache-lru, xv6-bget-bread-brelse, xv6-buffer-sleeplock]
mentions: [layered-fs, boot-block-superblock, bitmaps, buffer-unified-cache, buffering-caching-spooling]
prerequisites: [xv6-sleeplocks-and-lock-ordering, file-system-implementation-and-allocation, free-space-performance-and-recovery]
merged_from: []
---

Everything the earlier chapters built lives in RAM and is gone when the machine stops. Files have to survive a reboot, so xv6 keeps them on a disk. This chapter names the seven layers of the file system, then reads the bottom of it: what each block of the disk image holds, how the superblock describes that layout, how the build program `mkfs` writes the first image, how the kernel hands out free blocks, and the buffer cache in `kernel/bio.c`, through which every disk block is read and written.

The general ideas are in the operating systems series: [layered file systems](/file-system-implementation-and-allocation#layers), [free-space bitmaps](/free-space-performance-and-recovery#bit-vectors) and [caching disk blocks](/free-space-performance-and-recovery#unified-cache).

**Prerequisites:** [sleep-locks](/xv6-sleeplocks-and-lock-ordering#acquiresleep) for a lock that a process may hold while it sleeps, and [sleep and wakeup](/xv6-sleep-and-wakeup) for how a process waits for the disk.

## Seven layers {#layers}

A call such as `write()` starts with a file descriptor and ends with a disk controller copying 1024 bytes. Between those ends xv6 has seven layers, each offering one abstraction and using only the layer below it.

| Layer and file | What it provides |
|---|---|
| File descriptor (`file.c`, `sysfile.c`) | an integer that names an open file, pipe or device |
| Pathname (`fs.c`) | a path such as `/usr/a` turned into an inode |
| Directory (`fs.c`) | an inode whose data is a list of names and inode numbers |
| Inode (`fs.c`) | a file as a numbered object with a size and a list of blocks |
| Logging (`log.c`) | a group of block writes that reaches the disk entirely or not at all |
| Buffer cache (`bio.c`) | one in-memory copy of a block, used by one process at a time |
| Disk (`virtio_disk.c`) | a block read from or written to the virtio disk |

![Seven stacked boxes, top to bottom: file descriptor (file.c, sysfile.c), pathname (fs.c), directory (fs.c), inode (fs.c), logging (log.c), buffer cache (bio.c) and disk (virtio_disk.c). On the right, an arrow follows one write call down the stack: filewrite at the file-descriptor layer, writei, bmap and balloc at the inode layer, log_write and the commit in end_op at the logging layer, bwrite at the buffer cache and virtio_disk_rw at the disk.](figures/layers.svg)

*Figure 1. The seven layers and the files that implement them. The arrow on the right follows one `write()` down to the disk.*

Follow `echo hi > a` down the stack. The shell's `open()` finds the parent directory, sees no entry `a`, allocates a fresh inode and adds an entry for it. Then `echo` writes its bytes: `filewrite()` calls `writei()`, which asks `bmap()` for the block that holds byte 0 of the file. The file has no block yet, so `bmap()` calls `balloc()`, which marks a bit in the bitmap block and records the change with `log_write()`. None of these steps writes to the disk. Here `open()` and each small `write()` run as one transaction each (a large `write()` is split into several), and only when [`end_op()` commits](/xv6-logging#end-op) does `bwrite()` send the blocks to `virtio_disk_rw()`.

Three details of this map matter later.

- **Only the log writes to the disk.** In the whole kernel, `bwrite()` is called only from `log.c`. Every other layer changes a block in the buffer cache and calls `log_write()`, so every change to the disk goes through a transaction.
- **The block allocator sits inside `fs.c`.** `balloc()` and `bfree()` work on raw blocks below the inodes. The comment at the top of `fs.c` counts them as a layer of their own and speaks of five layers: blocks, log, files, directories and names, leaving out the file-descriptor, buffer-cache and disk layers.
- **Pipes and devices stop at the top.** A descriptor that names a pipe or the console goes straight to `pipe.c` or the console driver.

The site's concept page on [the layered file system](xv6:concept/layered-fs) links every layer to its code.

<Quiz id="q1" />

## Blocks and the disk layout {#disk-layout}

The unit of the file system is the block, and [`BSIZE`](xv6:kernel/fs.h#L5) fixes it at 1024 bytes. The disk is the file `fs.img` on your computer, which QEMU presents as a virtio block device. Block $b$ is bytes $1024b$ to $1024b + 1023$ of that file, so block 46 starts at byte $46 \times 1024 = 47104$. The virtio protocol counts in sectors of 512 bytes, so the driver turns a block number into [a sector number](xv6:kernel/virtio_disk.c#L218) by multiplying by $1024 / 512 = 2$, and block 46 is sectors 92 and 93.

The size of the disk is a build-time constant in `kernel/param.h`, next to the sizes of the log and of the buffer cache:

```c id="param-up"
#define MAXOPBLOCKS 10                // max # of blocks any FS op writes
#define LOGBLOCKS   (MAXOPBLOCKS * 3) // max data blocks in on-disk log
#define NBUF        (MAXOPBLOCKS * 3) // size of disk block cache
#define FSSIZE      2000              // size of file system in blocks
```

From [`kernel/param.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/param.h#L9-L12).

With 2000 blocks of 1024 bytes, `fs.img` is 2048000 bytes long. The kernel never reads `FSSIZE`; `mkfs` writes it into the superblock, where the kernel learns the size of its disk. `mkfs` divides the 2000 blocks into six regions, always in the same order (Figure 2).

![A vertical strip of the 2000 blocks of 1024 bytes, divided into six regions from top to bottom: block 0, the unused boot block; block 1, the superblock; blocks 2 to 32, the log, a header and 30 log blocks; blocks 33 to 45, the inodes, 13 blocks of 16 inodes each; block 46, the bitmap, one bit per block; and blocks 47 to 1999, the 1953 data blocks. A brace on the left marks the first 47 blocks as metadata.](figures/disk-layout.svg)

*Figure 2. The layout of the default `fs.img`. The first 47 blocks are metadata; the other 1953 hold the contents of files and directories.*

- **Block 0, the boot block.** Unused: QEMU loads the kernel straight into memory.
- **Block 1, the superblock.** Eight numbers that describe the layout.
- **Blocks 2 to 32, the log.** A header block and `LOGBLOCKS` = 30 slots, where a transaction's blocks are written before they go home. [The next chapter](/xv6-logging#structures) reads this region.
- **Blocks 33 to 45, the inodes.** The on-disk inodes, 16 to a block.
- **Block 46, the bitmap.** One bit per block of the disk: 1 if the block is in use, 0 if it is free.
- **Blocks 47 to 1999, the data blocks.** Contents of files and directories, and indirect blocks.

The sizes come from a few lines at the top of `mkfs/mkfs.c`:

```c id="mkfs-sizes-up"
#define NINODES 200

// Disk layout:
// [ boot block | sb block | log | inode blocks | free bit map | data blocks ]

int nbitmap = FSSIZE / BPB + 1;
int ninodeblocks = NINODES / IPB + 1;
int nlog = LOGBLOCKS + 1; // Header followed by LOGBLOCKS data blocks.
int nmeta;   // Number of meta blocks (boot, sb, nlog, inode, bitmap)
int nblocks; // Number of data blocks
```

From [`mkfs/mkfs.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/mkfs/mkfs.c#L23-L32).

`IPB` is the number of inodes per block. An on-disk inode, [`struct dinode`](/xv6-inodes#dinode), holds four `short` fields, a `uint` size and 13 `uint` block addresses, so it takes $4 \times 2 + 4 + 13 \times 4 = 64$ bytes, and a block holds $1024 / 64 = 16$ of them. `BPB` is the number of bitmap bits per block, $1024 \times 8 = 8192$. With these values:

$$
\begin{aligned}
\text{nlog} &= 30 + 1 = 31\\
\text{ninodeblocks} &= \lfloor 200/16 \rfloor + 1 = 13\\
\text{nbitmap} &= \lfloor 2000/8192 \rfloor + 1 = 1\\
\text{nmeta} &= 2 + 31 + 13 + 1 = 47\\
\text{nblocks} &= 2000 - 47 = 1953
\end{aligned}
$$

The 2 in `nmeta` counts the boot block and the superblock. The `+ 1` rounds up cheaply, at the cost of a wasted block when the division has no remainder. `mkfs` then sets the log's start to block 2, the inodes' to $2 + 31 = 33$ and the bitmap's to $33 + 13 = 46$, and the data blocks begin right after the bitmap, at block 47. Each region starts at a block that depends only on the regions before it, so a change to the number of inodes never moves the log.

**Problem.** Suppose `FSSIZE` is 50000 and `NINODES` is 2000, with the log unchanged. Compute the number of inode blocks and bitmap blocks, `nmeta`, `nblocks`, and the first block of the inode area and of the bitmap.

> [!SOLUTION] Show solution
>
> 1. The log is unchanged: $\text{nlog} = 31$, in blocks 2 to 32.
> 2. Inode blocks: $\lfloor 2000/16 \rfloor + 1 = 125 + 1 = 126$. The division has no remainder, so one of these blocks is never needed.
> 3. Bitmap blocks: $\lfloor 50000/8192 \rfloor + 1 = 6 + 1 = 7$. Six blocks would cover only $6 \times 8192 = 49152$ blocks, fewer than 50000, so the seventh is needed.
> 4. The metadata and the data:
>
>    $$
>    \begin{aligned}
>    \text{nmeta} &= 2 + 31 + 126 + 7 = 166\\
>    \text{nblocks} &= 50000 - 166 = 49834
>    \end{aligned}
>    $$
>
> 5. The inode area starts at block $2 + 31 = 33$, as before, and the bitmap at $33 + 126 = 159$. The data blocks begin at block 166.

<Quiz id="q2" />

## The superblock {#superblock}

The kernel is compiled once, but a disk image could be made with any size. The superblock is how the image tells the kernel what it looks like. It fills the first 32 bytes of block 1:

```c id="superblock-up"
struct superblock {
  uint magic;      // Must be FSMAGIC
  uint size;       // Size of file system image (blocks)
  uint nblocks;    // Number of data blocks
  uint ninodes;    // Number of inodes.
  uint nlog;       // Number of log blocks
  uint logstart;   // Block number of first log block
  uint inodestart; // Block number of first inode block
  uint bmapstart;  // Block number of first free map block
};
```

From [`kernel/fs.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.h#L13-L22).

![Block 1 drawn as a table of eight 4-byte fields at byte offsets 0 to 28, followed by bytes 32 to 1023, 992 bytes of zeros. The fields and their values on the default image are magic (FSMAGIC), size 2000, nblocks 1953, ninodes 200, nlog 31, logstart 2, inodestart 33 and bmapstart 46. To the right, a small strip of the disk shows each region with its first block, and arrows from logstart, inodestart and bmapstart point to the log at block 2, the inodes at block 33 and the bitmap at block 46.](figures/superblock.svg)

*Figure 3. The superblock of the default image. Three of its fields are block numbers that point into the disk.*

The magic number, [`FSMAGIC`](xv6:kernel/fs.h#L24), is a sanity check: its bytes from the most significant down are 0x10, 0x20, 0x30 and 0x40, and a disk whose block 1 does not begin with that value was not written by `mkfs`. Reading the superblock and checking it are the first things the file system does at boot:

```c id="fsinit-up"
// Read the super block.
static void
readsb(int dev, struct superblock *sb)
{
  struct buf *bp;

  bp = bread(dev, 1);
  memmove(sb, bp->data, sizeof(*sb));
  brelse(bp);
}

// Init fs
void
fsinit(int dev)
{
  readsb(dev, &sb);
  if (sb.magic != FSMAGIC)
    panic("invalid file system");
  initlog(dev, &sb);
  ireclaim(dev);
}
```

From [`kernel/fs.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L29-L49).

`readsb()` copies the first 32 bytes of block 1 into the global `sb`, which the rest of `fs.c` consults. `initlog()` replays a committed transaction if a crash left one behind, and `ireclaim()` frees inodes that a crash left without a name; [crash recovery](/xv6-crash-recovery#recovery) reads both. A disk read sleeps until the disk interrupt arrives, and only a process can sleep, so `fsinit()` runs in [the first process](/xv6-first-process#fsinit), inside `forkret()`, before `/init` is loaded.

Not every field is used. `magic` is checked in `fsinit()`, `size` bounds `balloc()`, `ninodes` bounds the inode scans of [`ialloc()`](/xv6-inodes#ialloc) and [`ireclaim()`](/xv6-crash-recovery#orphans), `logstart` is read by `initlog()`, and `inodestart` and `bmapstart` appear in the macros of the next section. `nblocks` and `nlog` are never read: the kernel takes the log's length from the constant `LOGBLOCKS`, so an image with a different log length would be misread. The same `make` builds both programs from the same `param.h`, which keeps them in agreement.

## Finding an inode and a bitmap bit {#find}

Two small macros in `fs.h` turn the superblock's start blocks into the block that holds a given inode or a given bitmap bit:

```c id="macros-up"
// Inodes per block.
#define IPB (BSIZE / sizeof(struct dinode))

// Block containing inode i
#define IBLOCK(i, sb) ((i) / IPB + sb.inodestart)

// Bitmap bits per block
#define BPB (BSIZE * 8)

// Block of free map containing bit for block b
#define BBLOCK(b, sb) ((b) / BPB + sb.bmapstart)
```

From [`kernel/fs.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.h#L41-L51).

**Inode 20.** `IBLOCK(20, sb)` is $\lfloor 20/16 \rfloor + 33 = 34$. Inside block 34 the inode is entry $20 \bmod 16 = 4$ of the array of 16, so it starts at byte $4 \times 64 = 256$ of the block. Every function that reads or writes an inode on disk computes exactly this.

**Block 1003.** `BBLOCK(1003, sb)` is $\lfloor 1003/8192 \rfloor + 46 = 46$, the only bitmap block. Within that block the bit index is $1003 \bmod 8192 = 1003$, which lies in byte $\lfloor 1003/8 \rfloor = 125$ at bit $1003 \bmod 8 = 3$, so the mask is $1 \ll 3 = 8$.

![Two panels, one above the other. Top: inode 20. Block 34 is drawn as 16 slots numbered 0 to 15, holding inodes 16 to 31; slot 4 is highlighted, with the formulas 20 / 16 + 33 = 34 and 20 % 16 = 4, at byte 4 × 64 = 256. Bottom: the bitmap bit of block 1003. Bitmap block 46 is drawn as a row of bytes 0 to 1023; byte 125 is expanded into its eight bits, numbered 7 down to 0, with bit 3 highlighted, the formulas 1003 / 8192 + 46 = 46, 1003 / 8 = 125 and 1003 % 8 = 3, and the mask 1 << 3 = 8.](figures/find.svg)

*Figure 4. Where inode 20 and the bitmap bit of block 1003 live on the default image.*

Two facts about numbering follow.

- **The bitmap covers the whole disk.** Bit $b$ describes block $b$, for metadata blocks as well as data blocks. `mkfs` sets the bits of blocks 0 to 46 so that the allocator never hands out a metadata block. The default image uses only the first 2000 of the 8192 bits in block 46.
- **Inode 0 is never used.** `ialloc()` searches from inode 1 to `sb.ninodes - 1`, and a directory entry with inode number 0 marks an empty slot. The default image therefore offers 199 inodes, numbered 1 to 199, and the root directory takes the first. The 13 inode blocks have room for $13 \times 16 = 208$ entries, so slot 0 and slots 200 to 207 stay unused.

<Quiz id="q3" />

## mkfs: writing the first image {#mkfs}

The kernel cannot format its own disk: it expects a superblock, a root directory and the programs `init` and `sh` to be there at boot. `mkfs` is an ordinary program that runs on your computer during the build and writes all of this into `fs.img` with `lseek()` and `write()`, without any of the kernel's code. In order, it:

1. writes zeros over all 2000 blocks, which also gives every inode the type 0 that means "free";
2. writes the superblock into block 1;
3. allocates inode 1 as the root directory and appends the entries `.` and `..`, both naming inode 1, since the root is its own parent;
4. for each file named on its command line, allocates the next inode, appends a directory entry to the root and appends the file's bytes to the new inode;
5. rounds the root directory's size up to the end of its last block and writes the bitmap.

Its allocator is two counters: inodes are handed out from 1 upwards and blocks from `nmeta` = 47 upwards. Nothing is freed while `mkfs` runs, so when it finishes, blocks 0 to $u - 1$ are exactly the ones in use, where $u$ is the next block it would have handed out, and it sets their bits in one pass (an `assert` checks that they fit in the first bitmap block).

The Makefile runs `mkfs fs.img README` followed by the 20 user programs. The root directory gets 23 entries, `.`, `..`, `README` and the 20 programs. A directory entry is a 2-byte inode number and a 14-byte name, 16 bytes in all, so the entries take $23 \times 16 = 368$ bytes and fit in block 47, the first block `mkfs` allocated, and the root's size becomes 1024. `README` comes next: it is 2441 bytes long, so it gets inode 2 and the three blocks 48, 49 and 50. The programs follow, each with one inode and consecutive blocks. The site's tour from [make to the disk image and the kernel](https://xv6.jyotiprakash.org/tours/01-make-to-disk-image-and-kernel.html) follows the same build.

> [!REALRUN] On a real machine
> Building the tree prints the layout line of `mkfs`, then the two lines of its bitmap writer:
>
> ```text id="mkfs-out"
> nmeta 47 (boot, super, log blocks 31, inode blocks 13, bitmap blocks 1) blocks 1953 total 2000
> balloc: first 973 blocks have been allocated
> balloc: write bitmap block at sector 46
> ```
>
> The first line matches the arithmetic of the layout section. The count of allocated blocks depends on the size of the user programs, and therefore on the compiler that built them; after boot, the first free block is the one whose number that line reports. `mkfs` calls a 1024-byte block a sector.

## balloc() and bfree() {#balloc}

After boot, `mkfs`'s counters are gone, and the kernel has only the bitmap to tell it which blocks are free. xv6 takes the first free block from the start of the disk:

```c id="balloc-up"
static uint
balloc(uint dev)
{
  int b, bi, m;
  struct buf *bp;

  bp = 0;
  for (b = 0; b < sb.size; b += BPB) {
    bp = bread(dev, BBLOCK(b, sb));
    for (bi = 0; bi < BPB && b + bi < sb.size; bi++) {
      m = 1 << (bi % 8);
      if ((bp->data[bi / 8] & m) == 0) { // Is block free?
        bp->data[bi / 8] |= m;           // Mark block in use.
        log_write(bp);
        brelse(bp);
        bzero(dev, b + bi);
        return b + bi;
      }
    }
    brelse(bp);
  }
  printk("balloc: out of blocks\n");
  return 0;
}
```

Full function: [`balloc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L67-L90).

The outer loop visits one bitmap block per pass, with `b` the first block it describes: 0, then 8192, and so on. The inner loop tests its bits with the same arithmetic as for block 1003. The bound `b + bi < sb.size` keeps the search away from the unused tail of the last bitmap block. At the first 0 bit the function sets it, records the changed bitmap block with `log_write()`, releases the buffer, zeroes the new block and returns its number. Four properties of this short function are worth knowing well.

- **It needs no lock of its own.** `bread()` returns the bitmap block locked with its sleep-lock until `brelse()`, so two processes calling `balloc()` at once cannot both find the same 0 bit. The second waits inside `bread()` and then sees the bit set.
- **It must run inside a transaction.** The bitmap change and the zeroing both go through `log_write()`, which works only between [`begin_op()`](/xv6-logging#begin-op) and `end_op()`. The allocation and the inode or indirect block that points to the new block then reach the disk in the same commit, so a crash cannot leave [a block marked used that nothing points to](/xv6-crash-recovery#crash-model).
- **It zeroes the new block.** A freed block keeps its old contents, so zeroing keeps a new file from showing another file's old data, and a new indirect block starts with all entries 0, which `bmap()` reads as "no block yet".
- **It returns 0 when the disk is full.** Block 0 is the boot block, and its bit is always set, so 0 is never a real answer. Callers such as `bmap()` test for it, and the same convention lets an inode use 0 for "not allocated".

Freeing is the reverse, with one check added:

```c id="bfree-up"
static void
bfree(int dev, uint b)
{
  struct buf *bp;
  int bi, m;

  bp = bread(dev, BBLOCK(b, sb));
  bi = b % BPB;
  m = 1 << (bi % 8);
  if ((bp->data[bi / 8] & m) == 0)
    panic("freeing free block");
  bp->data[bi / 8] &= ~m;
  log_write(bp);
  brelse(bp);
}
```

Full function: [`bfree()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L93-L107).

A block whose bit is already 0 means that the kernel's records disagree, for example after a double free, and the kernel stops before the damage spreads. `bfree()` leaves the block's contents alone; `balloc()` clears them when the block is used again. Its only caller is `itrunc()`, which frees all of a file's blocks when an unlinked file loses its last reference or when `open()` truncates a file. The inode chapter reads both callers, [`bmap()`](/xv6-inodes#bmap) and [`itrunc()`](/xv6-inodes#itrunc). The site shows [`balloc()`](xv6:kernel/fs.c#balloc) with every symbol linked.

> [!DEEPER] Going deeper
> **Why a bitmap and not a free list.** Early Unix kept free blocks in a list stored in the free blocks themselves. A bitmap costs 250 bytes for the whole default disk, and one bitmap block covers 8192 blocks, 8 MiB of disk. Allocating or freeing changes one bit in one block, a single block in the log, while a free list often needs the list head and a list block changed together. Its cost is the search: `balloc()` starts at block 0 every time and tests one bit for every used block below the first free one. When the disk is full it tests all 2000 bits before returning 0. With one bitmap block that stays in the cache, that is a short loop in memory.
>
> **How larger file systems do it.** With 4 KiB blocks, ext4 splits the disk into block groups of 32768 blocks, each with its own block bitmap, inode bitmap and inode table, and keeps backup copies of the superblock in several groups. Its allocator starts the search near a goal block, usually just after the file's last block, which keeps files contiguous. xv6 has one superblock with no copy, no inode bitmap (a free inode is one whose type is 0) and a first-fit search from block 0.
>
> **Byte order.** `mkfs` runs on the host and writes numbers that a RISC-V kernel will read. RISC-V is little-endian, so `xint()` and `xshort()` store each value least significant byte first, whatever the host's order. One field escapes: `sb.magic = FSMAGIC` is stored without `xint()`. On the little-endian hosts that build xv6 today the result is the same, but on a big-endian host the kernel would read the magic number byte-swapped and stop with "invalid file system".

<Quiz id="q4" />

## struct buf and the two invariants {#struct-buf}

Every function so far reads blocks with `bread()`. Disk blocks are slow to fetch and often needed again soon, so the first job of the buffer cache is to keep recent blocks in memory. The second job matters as much. Suppose two processes each allocate a block for a different file at the same time, and each reads bitmap block 46 into private memory, sets its bit and writes the block back. The second write replaces the whole block, the first bit is lost, and the same block can later be handed to two files. xv6 prevents this lost update by keeping two invariants:

1. Each disk block is cached in at most one buffer.
2. At most one process at a time uses the data of a buffer.

Each cached block lives in a `struct buf`:

```c id="buf-h-up"
struct buf {
  int valid; // has data been read from disk?
  int disk;  // does disk "own" buf?
  uint dev;
  uint blockno;
  struct sleeplock lock;
  uint refcnt;
  struct buf *prev; // LRU cache list
  struct buf *next;
  uchar data[BSIZE];
};
```

From [`kernel/buf.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/buf.h#L1-L11).

- `dev` and `blockno` name the block the buffer holds. They change only in `bget()`, when a buffer is recycled for another block.
- `data` holds the block's 1024 bytes, and `valid` is 1 when `data` holds what is on the disk.
- `refcnt` counts the processes that obtained the buffer and have not released it, including those waiting for its lock, plus one while the log holds the block. A buffer with `refcnt` 0 may be recycled, but until then a lookup can still find its valid data.
- `lock` is a sleep-lock, held by the process that is using `data`.
- `disk` is 1 while the driver has a request for this buffer in flight, as [one disk read end to end](/xv6-disk-request-end-to-end#sleep) shows.
- `prev` and `next` link the buffer into the cache's ring.

A spinlock, `bcache.lock`, guards the first invariant together with `dev`, `blockno`, `refcnt`, `prev` and `next` of every buffer. Each buffer's sleep-lock guards the second invariant and the fields `data` and `valid`.

## The cache and its LRU ring {#lru-ring}

The whole cache is one static structure:

```c id="bcache-up"
struct {
  struct spinlock lock;
  struct buf buf[NBUF];

  // Linked list of all buffers, through prev/next.
  // Sorted by how recently the buffer was used.
  // head.next is most recent, head.prev is least.
  struct buf head;
} bcache;
```

From [`kernel/bio.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/bio.c#L25-L33).

`NBUF` is 30, so the cache holds $30 \times 1024 = 30720$ bytes of block data, 1.5% of the 2000-block disk. `head` never holds a block. It is the sentinel of a circular doubly linked list: `head.next` is the most recently used buffer (the MRU end) and `head.prev` the least recently used (the LRU end). Every buffer has a neighbour on both sides, so inserting and unlinking need no special cases. `binit()` builds the list at boot:

```c id="binit-up"
void
binit(void)
{
  struct buf *b;

  initlock(&bcache.lock, "bcache");

  // Create linked list of buffers
  bcache.head.prev = &bcache.head;
  bcache.head.next = &bcache.head;
  for (b = bcache.buf; b < bcache.buf + NBUF; b++) {
    b->next = bcache.head.next;
    b->prev = &bcache.head;
    initsleeplock(&b->lock, "buffer");
    bcache.head.next->prev = b;
    bcache.head.next = b;
  }
}
```

Full function: [`binit()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/bio.c#L35-L52).

Each pass inserts one buffer right after `head`, so the buffer inserted last ends up at the MRU end. With 5 buffers, b0 to b4 for `bcache.buf[0]` to `bcache.buf[4]`, the ring read from `head.next` is b4, b3, b2, b1, b0 and back to `head` (Figure 5). All buffers start with `refcnt` 0 and `valid` 0, because `bcache` is a global and starts zeroed. Buffers never leave the ring; only `brelse()` changes their order.

![A vertical ring of six boxes: head at the top, then b4, b3, b2, b1 and b0. Arrows labelled next run down from each box to the one below, and arrows labelled prev run back up. From b0 a next arrow wraps around the left side back to head, and from head a prev arrow wraps around the right side to b0. b4 is labelled MRU end, head.next; b0 is labelled LRU end, head.prev. A downward arrow on the left says the lookup scan starts at the MRU end, and an upward arrow on the right says the recycling scan starts at the LRU end.](figures/lru-ring.svg)

*Figure 5. The ring after `binit()` with 5 buffers. Lookups walk it from the MRU end, and recycling walks it from the LRU end.*

<Quiz id="q5" />

## bget(): find the block or recycle a buffer {#bget}

[`bget()`](xv6:kernel/bio.c#bget) is the heart of the cache. It returns a buffer for `(dev, blockno)` with the buffer's sleep-lock held. The first half looks for the block:

```c id="bget-hit-up"
static struct buf *
bget(uint dev, uint blockno)
{
  struct buf *b;

  acquire(&bcache.lock);

  // Is the block already cached?
  for (b = bcache.head.next; b != &bcache.head; b = b->next) {
    if (b->dev == dev && b->blockno == blockno) {
      b->refcnt++;
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
```

From [`kernel/bio.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/bio.c#L57-L72).

The scan starts at the MRU end, where a block in demand is likely to be. On a match, `bget()` increments `refcnt` while it still holds `bcache.lock`, releases the spinlock, and only then waits for the buffer's sleep-lock. The increment is a reservation: a buffer with `refcnt` above 0 cannot be recycled, so while this process sleeps in `acquiresleep()`, the buffer keeps holding the block it asked for. If no buffer holds the block, the second half recycles one:

```c id="bget-miss-up"
  // Not cached.
  // Recycle the least recently used (LRU) unused buffer.
  for (b = bcache.head.prev; b != &bcache.head; b = b->prev) {
    if (b->refcnt == 0) {
      b->dev = dev;
      b->blockno = blockno;
      b->valid = 0;
      b->refcnt = 1;
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  panic("bget: no buffers");
}
```

From [`kernel/bio.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/bio.c#L74-L88). Full function: [`bget()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/bio.c#L57-L88).

This scan runs backwards from the LRU end and takes the first buffer with `refcnt` 0. It gives the buffer its new identity, marks the old data invalid and sets `refcnt` to 1 for the caller. Changing the identity without the sleep-lock is safe, because `refcnt` 0 means that no process holds the sleep-lock or waits for it: every waiter incremented `refcnt` first, and `brelse()` gives up the sleep-lock before it decrements `refcnt`. If every buffer has `refcnt` above 0, `bget()` panics. A larger kernel would wait for a free buffer; [the lab](#lab) shows when xv6 panics.

![Two panels with the same ring of five buffers, read from the MRU end: block 47 with refcnt 1, block 33 with refcnt 0, block 48 with refcnt 0, block 12 with refcnt 0 and block 20 with refcnt 1. Top panel, a hit on block 33: the lookup visits 47 and then finds 33 in the second buffer, raises its refcnt from 0 to 1, keeps valid at 1 and reads nothing from the disk. Bottom panel, a miss on block 50: the lookup visits all five buffers without a match; the recycling scan starts at the LRU end, skips block 20 because its refcnt is 1, and takes the buffer holding block 12, which becomes block 50 with valid 0 and refcnt 1, so bread will read it from the disk.](figures/bget-paths.svg)

*Figure 6. `bget()` on a hit and on a miss. A miss recycles the least recently used buffer that nobody holds.*

### Why the lookup and the recycling share one lock {#atomic}

Both loops run inside one critical section of `bcache.lock`. Suppose instead that `bget()` released the spinlock after the lookup and took it again for the recycling. Two processes asking for block 47 at the same time could both finish the lookup without finding it, and each would then recycle a different buffer for block 47. The cache would hold two copies of one block, which breaks the first invariant and lets the lost update happen again. With one critical section, the answer "block 47 is not cached" is still true at the moment a buffer is given block 47, so the second process's lookup finds that buffer.

<Quiz id="q6" />

## bread(), bwrite() and brelse() {#bread-brelse}

The functions that other layers call are short:

```c id="bread-bwrite-up"
// Return a locked buf with the contents of the indicated block.
struct buf *
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if (!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
// Only the log calls bwrite.
void
bwrite(struct buf *b)
{
  if (!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}
```

From [`kernel/bio.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/bio.c#L90-L112).

`bread()` gets a locked buffer from `bget()`. If the data is not valid, it asks the driver to read the block and marks the buffer valid. The read is synchronous: the driver sleeps until the disk interrupt, so `bread()` returns only when the block is in memory. On a hit with valid data there is no disk access at all.

`bwrite()` panics unless the caller holds the buffer's sleep-lock, for two reasons. While the request is in flight, the device copies `data` out of memory by DMA, and a change by another process during that time would send the disk a block that is part old and part new. And a write from code that has already released the buffer is caught at once, instead of silently writing whatever block the buffer holds by then. As its comment says, only the log calls `bwrite()`, during [the commit](/xv6-logging#commit): `write_log()` copies changed blocks into the log, `write_head()` writes the log header, and `install_trans()` writes blocks to their home locations. The cache has no dirty bit and never writes a buffer back on its own.

A process that is done with a buffer calls [`brelse()`](xv6:kernel/bio.c#brelse):

```c id="brelse-up"
// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if (!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  acquire(&bcache.lock);
  b->refcnt--;
  if (b->refcnt == 0) {
    // no one is waiting for it.
    b->next->prev = b->prev;
    b->prev->next = b->next;
    b->next = bcache.head.next;
    b->prev = &bcache.head;
    bcache.head.next->prev = b;
    bcache.head.next = b;
  }

  release(&bcache.lock);
}
```

From [`kernel/bio.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/bio.c#L114-L137).

`brelse()` releases the sleep-lock first, which wakes a waiting process, and only then decrements `refcnt` under `bcache.lock`. When `refcnt` reaches 0 the sleep-lock is therefore already free, which the recycling path of `bget()` relies on. At 0 the buffer moves to the MRU end, right after `head`; if others still hold or wait for it, it stays put. The ring is thus ordered by the last release that brought `refcnt` to 0. Blocks used again soon stay near the MRU end, and blocks nobody has released for a long time drift to the LRU end, where the next miss recycles them. This is the [LRU policy](/page-replacement#lru), applied to the release order, and like every LRU cache it does badly on a scan through more blocks than it holds.

**Problem.** Start from the 5-buffer ring of Figure 5, all buffers free. One process calls `bread(dev, 10)`, then `bread(dev, 20)`, then releases block 10's buffer, then calls `bread(dev, 10)` again. Which buffers do the two misses take, what is the ring afterwards, and is the last call a hit?

> [!SOLUTION] Show solution
>
> 1. `bread(dev, 10)` misses. The recycling scan starts at the LRU end and takes b0 for block 10, with `refcnt` 1. The order does not change.
> 2. `bread(dev, 20)` misses. The scan skips b0, whose `refcnt` is 1, and takes b1.
> 3. Releasing block 10's buffer brings b0's `refcnt` to 0, so b0 moves to the MRU end: b0 (block 10), b4, b3, b2, b1 (block 20).
> 4. `bread(dev, 10)` finds b0 at the first position: a hit with valid data, so `refcnt` becomes 1 and nothing is read from the disk.

<Quiz id="q7" />

## The buffer's sleep-lock {#sleeplock}

A process holds a buffer's lock while it works on the block, and that can include a disk read, during which the driver sleeps. A spinlock cannot be held across a sleep, because `sched()` panics if a process holds any spinlock other than its own `p->lock`, and a held spinlock keeps interrupts off on its hart. A sleep-lock lets a waiting process sleep instead, as [the sleep-lock chapter](/xv6-sleeplocks-and-lock-ordering#why-sleep) explains.

The cache therefore has two levels of locking. `bcache.lock` is a spinlock held only for a scan of the ring or a few pointer changes. Each buffer's sleep-lock is held for as long as the block is in use. `bget()` releases `bcache.lock` before it calls `acquiresleep()`, because that call may sleep.

Consider two processes on two harts reading block 47 at about the same time. P1 misses, gets a recycled buffer with `refcnt` 1 and its lock, and sleeps while the disk reads the block. P2 then hits the buffer P1 is filling, because P1 already gave it its block number, raises `refcnt` to 2 and sleeps in `acquiresleep()`. When the read completes, P1 uses the data and calls `brelse()`, which wakes P2 and lowers `refcnt` to 1. P2 gets the lock, finds `valid` already 1 and skips the disk, so one read served both.

Three consequences follow for every caller.

- A process must not call `bread()` for a block it already holds. [`acquiresleep()`](/xv6-sleeplocks-and-lock-ordering#acquiresleep) does not check who holds the lock, so the process would sleep forever waiting for itself.
- While one process holds a buffer, every other process that needs the block waits, which is why the comment at the top of `bio.c` asks callers to release buffers quickly.
- `refcnt` and the lock answer different questions. `refcnt` says how many processes hold or wait for the buffer, which decides whether it may be recycled. The lock says which one may use the data now.

## Pinning: bpin() and bunpin() {#pinning}

A system call that changes a block follows the pattern written above `log_write()`: `bread()` the block, change `data`, call `log_write()`, call `brelse()`. After that `brelse()`, the change exists only in the buffer. If the release brought `refcnt` to 0, the next miss could recycle the buffer, and the change would vanish before the log saw it. The log prevents this by pinning the buffer with two functions that only change `refcnt`:

```c id="bpin-up"
void
bpin(struct buf *b)
{
  acquire(&bcache.lock);
  b->refcnt++;
  release(&bcache.lock);
}

void
bunpin(struct buf *b)
{
  acquire(&bcache.lock);
  b->refcnt--;
  release(&bcache.lock);
}
```

From [`kernel/bio.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/bio.c#L139-L153).

[`log_write()`](/xv6-logging#log-write) calls `bpin()` the first time a block joins the current transaction, so the caller's `brelse()` leaves `refcnt` at 1 or more. `install_trans()` calls `bunpin()` after [the commit](/xv6-logging#commit) has written the block to its home location. In between, readers of the block hit the pinned buffer and see the new data. A commit needs room beyond the pinned buffers: `write_log()` reads each log slot into a buffer of its own while the home block sits pinned in another. A commit of a transaction that pins $n$ blocks therefore needs a buffer with `refcnt` 0 besides the $n$ pinned ones. The lab below makes that requirement fail.

> [!DEEPER] Going deeper
> **NBUF and the log.** `NBUF` and `LOGBLOCKS` are both `MAXOPBLOCKS * 3`, which is 30. `begin_op()` admits up to three operations at once, each reserving 10 log slots, so a group commit whose operations really used all 30 slots would pin all 30 buffers, and `write_log()` would find no free buffer for the first log slot. Real operations write far fewer blocks than they reserve (creating a directory writes 5 of its 10), so this does not happen in practice, but nothing in the code checks the margin.
>
> **Real kernels.** A scan of 30 buffers is cheap; a cache of millions of blocks needs a hash table to find a block, and per-bucket locks so that lookups on different harts do not all wait for one spinlock. Splitting `bcache.lock` into hash buckets is a classic xv6 exercise. The site's [concept page on the buffer cache](xv6:concept/buffer-unified-cache) and its [tour of the buffer cache](https://xv6.jyotiprakash.org/tours/30-the-buffer-cache.html) walk through the code of this chapter step by step. Linux caches file data in the page cache, indexed per file, and when no page is free it reclaims one or makes the process wait instead of panicking.

## Watching bget() at work {#watching}

This patch prints one line per `bget()` lookup made by a process named `wc`:

```diff id="bgettrace-diff"
--- a/kernel/bio.c
+++ b/kernel/bio.c
@@ -23,3 +23,12 @@
 #include "buf.h"
+#include "proc.h"
 
+static void
+trace(uint blockno, char *what)
+{
+  struct proc *p = myproc();
+  if (p != 0 && strncmp(p->name, "wc", sizeof(p->name)) == 0)
+    printk("bget: block %d %s\n", blockno, what);
+}
+
 struct {
@@ -67,2 +76,3 @@
       b->refcnt++;
+      trace(blockno, "hit");
       release(&bcache.lock);
@@ -81,2 +91,3 @@
       b->refcnt = 1;
+      trace(blockno, "miss");
       release(&bcache.lock);
```

A process takes its program's name near the end of `exec`, after the program is loaded, so the reads that load `wc` itself are not traced. Booted with `make qemu CPUS=1`, the patched kernel counts the words of the README twice:

```text id="trace-out"
$ wc README
bget: block 47 hit
bget: block 47 hit
bget: block 47 hit
bget: block 33 hit
bget: block 48 miss
bget: block 48 hit
bget: block 49 miss
bget: block 49 hit
bget: block 50 miss
48 336 2441 README
$ wc README
bget: block 47 hit
bget: block 47 hit
bget: block 47 hit
bget: block 33 hit
bget: block 48 hit
bget: block 48 hit
bget: block 49 hit
bget: block 49 hit
bget: block 50 hit
48 336 2441 README
```

As the [mkfs section](#mkfs) showed, block 47 is the root directory and the README is inode 2 with its data in blocks 48, 49 and 50.

- The three hits on block 47 come from `dirlookup()` searching the root directory for `README`. It reads one 16-byte entry at a time, each with its own `bread()` and `brelse()`, and stops at the third entry. The block was already cached because the shell had just searched the same directory for `wc`.
- The hit on block 33 is `ilock()` reading inode 2, which sits in the first inode block.
- `wc` reads 512 bytes per `read()`, so its reads at offsets 0, 512, 1024, 1536 and 2048 look up block 48 twice, block 49 twice and block 50 once. The first lookup of each block misses; the second finds the buffer just released at the MRU end.

The first run has 6 hits and 3 misses. The second finds all 9 lookups in the cache and reads nothing from the disk, because 30 buffers are enough to keep everything the shell and `wc` touched in between.

## Lab: a cache that is too small {#lab}

This lab finds out how small the cache can be before `bget()` panics.

**Read.** The recycling loop of `bget()`, the pinning in [`log_write()`](xv6:kernel/log.c#log_write), and [`write_log()`](xv6:kernel/log.c#write_log), which reads a log slot for every logged block during a commit.

**Run.** On the unchanged kernel (`make qemu CPUS=1`), create a file, read it back and create a directory. All three work.

**Change.** Shrink the cache to 5 buffers. `mkfs` includes `param.h` too, so the next `make qemu CPUS=1` rebuilds the kernel and a fresh `fs.img`:

```diff id="nbuf5-diff"
--- a/kernel/param.h
+++ b/kernel/param.h
@@ -8,7 +8,7 @@
 #define MAXARG      32                // max exec arguments
 #define MAXOPBLOCKS 10                // max # of blocks any FS op writes
 #define LOGBLOCKS   (MAXOPBLOCKS * 3) // max data blocks in on-disk log
-#define NBUF        (MAXOPBLOCKS * 3) // size of disk block cache
+#define NBUF        5                 // size of disk block cache
 #define FSSIZE      2000              // size of file system in blocks
 #define MAXPATH     128               // maximum file path name
 #define USERSTACK   1                 // user stack pages
```

**Observe.** The file still works and the directory does not:

```text id="nbuf5-out"
$ echo hi > a
$ cat a
hi
$ mkdir d
panic: bget: no buffers
```

`mkdir d` is one transaction that changes five blocks: the inode block that receives the new inode, bitmap block 46 for the directory's first data block, that data block with the entries `.` and `..`, the root directory's block 47 for the new name, and inode block 33, where the root's link count changes. `log_write()` pins each of them, so after their `brelse()` calls all five buffers still have `refcnt` 1. Then `end_op()` commits, and `write_log()` calls `bread()` for block 3, the first log slot after the header in block 2. Block 3 is not cached, the recycling scan finds no buffer with `refcnt` 0, and `bget()` panics. `echo hi > a` survives because none of its transactions pins more than three blocks.

**Check.** Set `NBUF` to 6 and run `make qemu CPUS=1` again. The five pinned buffers now leave one free buffer for the log slots, and the directory works:

```text id="nbuf6-out"
$ mkdir d
$ echo hi > d/b
$ cat d/b
hi
```

**Problem.** On its first boot, `init` creates the console device file, and creating a file pins three blocks. Predict what happens with `NBUF` set to 3, then try it.

> [!SOLUTION] Show solution
>
> 1. The create pins the new inode's block, the root directory's block 47 and the root inode's block 33, so all 3 buffers have `refcnt` 1 when `end_op()` commits.
> 2. `write_log()` then needs a fourth buffer for log slot 3, and `bget()` panics before the shell starts:
>
>    ```text id="nbuf3-out"
>    xv6 kernel is booting
>
>    panic: bget: no buffers
>    ```

Put `NBUF` back to `(MAXOPBLOCKS * 3)` when you are done. The rule this lab uncovers, one free buffer beyond the pinned blocks, is the cache's side of the log, and [the log and its transactions](/xv6-logging) start where `log_write()` left off.

<Quiz id="q8" />
