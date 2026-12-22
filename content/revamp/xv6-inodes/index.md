---
title: "The File System IV: Inodes, bmap, readi and writei"
slug: "xv6-inodes"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 turns numbered disk blocks into files: the on-disk inode, the inode table, iget, ilock and iput with the new ifree, the difference between ref and nlink, bmap with its indirect block, itrunc, readi and writei, and the largest file xv6 can hold."
tags: [xv6, risc-v, file-system, inode, indirect-block, reference-counting, kernel]
series: "xv6"
series_order: 26
teaches: [xv6-dinode, xv6-inode-table, xv6-iget-ilock-iput, xv6-ref-vs-nlink, xv6-ialloc-ifree, xv6-bmap-indirect, xv6-itrunc, xv6-readi-writei, xv6-max-file-size]
mentions: [inode, indexed-allocation, inode-max-file-size]
prerequisites: [xv6-crash-recovery, file-system-implementation-and-allocation]
merged_from: []
---

The layers below this chapter deal in numbered blocks. The buffer cache keeps copies of blocks in memory, and the log makes a group of block writes reach the disk together. A file is a different kind of object: a sequence of bytes that can grow, with a type, a size and a count of the names it has. The inode layer turns blocks into files. This chapter reads it in `kernel/fs.c`, from the record on disk to `readi()` and `writei()`, together with the reference counting that decides when a file's blocks may be freed.

The design is the Unix inode from [the file-system implementation chapter](/file-system-implementation-and-allocation#unix-inode): one fixed-size record per file, holding its attributes and an index of its blocks. xv6 keeps the smallest useful version of it, with twelve direct block pointers and a single indirect block.

**Prerequisites:** [the disk layout and the buffer cache](/xv6-disk-layout-and-buffer-cache) for the superblock, the inode area, `bread()` and `brelse()`; [the log](/xv6-logging) for `begin_op()`, `end_op()` and `log_write()`; and [crash recovery](/xv6-crash-recovery#orphans), which introduced orphan inodes. This chapter shows how orphans arise.

## The on-disk inode {#dinode}

Every file, directory and device in xv6 has exactly one inode on disk. Its number, the **i-number**, is its position in the inode area, and the layers below directories know a file by nothing else. The [next chapter](/xv6-directories-and-paths) maps names to i-numbers.

```c id="fsh-up"
#define NDIRECT   12
#define NINDIRECT (BSIZE / sizeof(uint))
#define MAXFILE   (NDIRECT + NINDIRECT)
#define NLINK_MAX 32767 // nlink is a short; refuse links past its maximum

// On-disk inode structure
struct dinode {
  short type;              // File type
  short major;             // Major device number (T_DEVICE only)
  short minor;             // Minor device number (T_DEVICE only)
  short nlink;             // Number of links to inode in file system
  uint size;               // Size of file (bytes)
  uint addrs[NDIRECT + 1]; // Data block addresses
};

// Inodes per block.
#define IPB (BSIZE / sizeof(struct dinode))

// Block containing inode i
#define IBLOCK(i, sb) ((i) / IPB + sb.inodestart)
```

Source: [`kernel/fs.h:26-45`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.h#L26-L45).

The fields of `struct dinode` are:

- `type` says what the inode is: `T_DIR` (1), `T_FILE` (2) or `T_DEVICE` (3), defined in [`kernel/stat.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/stat.h#L1-L3). A type of 0 marks a free inode, and that is how the allocator finds one.
- `major` and `minor` are used only by device inodes. The major number selects the driver; the console is major 1.
- `nlink` counts the directory entries that name this inode. It is a `short`, so it cannot count past 32767. `NLINK_MAX` names that limit, and the code that adds names, [`sys_link()`](/xv6-directories-and-paths#link) and [`create()`](/xv6-directories-and-paths#create) in the next chapter, refuses to go past it.
- `size` is the length of the file in bytes.
- `addrs` holds 13 block numbers. The first 12 are **direct**: `addrs[k]` is the disk block holding bytes $1024k$ to $1024k + 1023$ of the file. The last one names the **indirect block**, a block full of further block numbers.

The record has no owner, no permission bits and no timestamps, because xv6 has neither users nor file times. Four `short` fields, one `uint` and 13 `uint` block numbers make

$$
4 \times 2 + 4 + 13 \times 4 = 64 \text{ bytes,}
$$

so one 1024-byte block holds $\text{IPB} = 1024 / 64 = 16$ inodes. `IBLOCK(i, sb)` divides the i-number by 16 and adds the first block of the inode area. In the image that `mkfs` builds ([the disk layout](/xv6-disk-layout-and-buffer-cache#disk-layout) derives these numbers), block 0 is the boot block, block 1 the superblock and blocks 2 to 32 the log, so the inode area starts at block 33 and runs for 13 blocks.

Take inode 20. It lives in block $33 + \lfloor 20/16 \rfloor = 34$, in slot $20 \bmod 16 = 4$, which is bytes $4 \times 64 = 256$ to 319 of that block (Figure 1).

![Left: the 64-byte struct dinode as a column of fields with their byte offsets: type at 0, major at 2, minor at 4, nlink at 6, size at 8, the twelve direct block numbers from 12, and addrs[12], the indirect block number, at 60. Right: block 34 of the disk drawn as a stack of 16 slots holding inodes 16 to 31. Slot 4, inode 20, is highlighted and labelled bytes 256 to 319. A line under both says IBLOCK(20) = 33 + 20/16 = 34.](figures/dinode.svg)

*Figure 1. A dinode is 64 bytes, so an inode block holds 16 of them. Inode 20 is slot 4 of block 34.*

Inode 0 is never used. A directory entry with i-number 0 marks an empty entry, so the allocator starts its search at 1, and the root directory is inode 1 (`ROOTINO`). The superblock records 200 inodes, so the usable i-numbers are 1 to 199.

<Quiz id="q1" />

## The in-memory inode and the inode table {#in-memory}

Reading a dinode from its buffer every time a field is needed would be slow, and two processes changing the same file would have no shared copy to synchronize on. The kernel therefore keeps an in-memory `struct inode` for every inode in use.

```c id="inode-up"
// in-memory copy of an inode
struct inode {
  uint dev;              // Device number
  uint inum;             // Inode number
  int ref;               // Reference count
  struct sleeplock lock; // protects everything below here
  int valid;             // inode has been read from disk?

  short type; // copy of disk inode
  short major;
  short minor;
  short nlink;
  uint size;
  uint addrs[NDIRECT + 1];
};
```

Source: [`kernel/file.h:16-30`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.h#L16-L30).

The second half is a copy of the dinode. The first half is bookkeeping that never reaches the disk:

- `dev` and `inum` say which inode this entry holds.
- `ref` counts the pointers to this entry held in kernel memory: open files, the current directories of processes, and the temporary pointers of code in the middle of a system call.
- `lock` is a sleep-lock that guards the copied fields.
- `valid` is 1 once the copied fields have been read from disk.

All the entries live in one array:

```c id="itable-up"
struct {
  struct spinlock lock;
  struct inode inode[NINODE];
} itable;
```

Source: [`kernel/fs.c:178-181`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L178-L181).

`NINODE` is 50. Two locks split the work, as the long comment above the table in [fs.c](xv6:kernel/fs.c) states. The spinlock `itable.lock` protects `ref`, `dev` and `inum` of every entry, so finding, claiming and releasing an entry are atomic. Each entry's sleep-lock protects everything else, including `valid`. It has to be a [sleep-lock](/xv6-sleeplocks-and-lock-ordering#spin-vs-sleep) because its holder waits for the disk: reading the dinode, an indirect block or file data all sleep in the disk driver, and a process may not sleep while holding a spinlock.

An entry whose `ref` is 0 is free, and the next lookup of any inode may take it over. The table is therefore a table of inodes in use. It does not keep inodes that nobody references; their contents may still sit in the buffer cache, which is the only cache below it.

## Allocating an inode: ialloc() {#ialloc}

Creating a file or directory starts by finding a free dinode.

```c id="ialloc-up"
struct inode *
ialloc(uint dev, short type)
{
  int inum;
  struct buf *bp;
  struct dinode *dip;

  for (inum = 1; inum < sb.ninodes; inum++) {
    bp = bread(dev, IBLOCK(inum, sb));
    dip = (struct dinode *)bp->data + inum % IPB;
    if (dip->type == 0) { // a free inode
      memset(dip, 0, sizeof(*dip));
      dip->type = type;
      log_write(bp); // mark it allocated on the disk
      brelse(bp);
      return iget(dev, inum);
    }
    brelse(bp);
  }
  printk("ialloc: no inodes\n");
  return 0;
}
```

Full function: [`ialloc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L200-L221).

The loop visits every i-number from 1 to 199 and reads the block that holds it. Consecutive i-numbers share a block, so after the first `bread()` of a block the reads for the rest of its i-numbers are buffer-cache hits. When it finds `type == 0`, it clears the whole record, stores the new type and calls `log_write()`, so the allocation becomes part of the caller's transaction. When no inode is free it prints a message and returns 0.

Two processes cannot claim the same inode. `bread()` returns the buffer locked, so the test of `type` and the store of the new type happen while no other process can hold that block. Notice that the on-disk type is the allocation record: xv6 has no bitmap for inodes.

`ialloc()` returns the result of `iget()`: a referenced entry that is neither locked nor valid. The caller, `create()` in `kernel/sysfile.c`, then locks it, which reads back the dinode just written (the buffer cache holds the new version), sets `nlink` to 1 and calls `iupdate()`, and only then adds the directory entry. That function, [`iupdate()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L227-L243), copies the in-memory fields into the dinode's slot of its buffer and calls `log_write()`. Every change to a field that lives on disk must be followed by `iupdate()`, with the inode locked and inside a transaction.

## Referencing and locking: iget() and ilock() {#iget-ilock}

[`iget()`](xv6:kernel/fs.c#iget) finds the table entry for an inode, or claims a free one for it.

```c id="iget-up-1"
static struct inode *
iget(uint dev, uint inum)
{
  struct inode *ip, *empty;

  acquire(&itable.lock);

  // Is the inode already in the table?
  empty = 0;
  for (ip = &itable.inode[0]; ip < &itable.inode[NINODE]; ip++) {
    if (ip->ref > 0 && ip->dev == dev && ip->inum == inum) {
      ip->ref++;
      release(&itable.lock);
      return ip;
    }
    if (empty == 0 && ip->ref == 0) // Remember empty slot.
      empty = ip;
  }
```

Source: [`kernel/fs.c:248-265`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L248-L265).

If the inode already has an entry, `iget()` adds a reference and returns it. Only entries with `ref > 0` can match, which is the table-of-inodes-in-use rule in code. While scanning, it remembers the first free entry. If there was no match, that entry is recycled:

```c id="iget-up-2"
  // Recycle an inode entry.
  if (empty == 0)
    panic("iget: no inodes");

  ip = empty;
  ip->dev = dev;
  ip->inum = inum;
  ip->ref = 1;
  ip->valid = 0;
  release(&itable.lock);

  return ip;
}
```

Source: [`kernel/fs.c:267-279`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L267-L279).

With all 50 entries in use, xv6 panics. A production kernel would return an error, but a teaching kernel keeps the code short. Setting `valid` to 0 is what makes the recycled entry safe: whatever fields the previous inode left behind will be overwritten by the next `ilock()`.

`iget()` neither locks the inode nor reads it, and that separation is deliberate:

- `iget()` runs under the spinlock `itable.lock`, and reading a dinode means waiting for the disk. A process holding a spinlock may not sleep, so the read has to happen somewhere else.
- An open file holds its reference for as long as it is open, and a process holds a reference to its current directory for its whole life. Each of them locks the inode only for the length of one operation, such as one `read()`. Holding the lock for the whole lifetime would stop every other process from using the file.
- Path lookup holds a reference to a directory, locks it to search it, releases the lock and only then locks the next directory. Looking up `.` returns the directory itself; if `iget()` also locked, that lookup would deadlock against its own lock. The [next chapter](/xv6-directories-and-paths#namex-locks) follows this walk.

`idup()` is the shortest way to add a reference to an entry you already have: it increments `ref` under `itable.lock`. [`kfork()`](/xv6-fork-exit-wait-kill#kfork) uses it to give the child the parent's current directory.

[`ilock()`](xv6:kernel/fs.c#ilock) takes the sleep-lock and fills in the copy if it is not valid yet.

```c id="ilock-up"
void
ilock(struct inode *ip)
{
  // ...
  if (ip == 0 || ip->ref < 1)
    panic("ilock");

  acquiresleep(&ip->lock);

  if (ip->valid == 0) {
    bp = bread(ip->dev, IBLOCK(ip->inum, sb));
    dip = (struct dinode *)bp->data + ip->inum % IPB;
    ip->type = dip->type;
    ip->major = dip->major;
    ip->minor = dip->minor;
    ip->nlink = dip->nlink;
    ip->size = dip->size;
    memmove(ip->addrs, dip->addrs, sizeof(ip->addrs));
    brelse(bp);
    ip->valid = 1;
    if (ip->type == 0)
      panic("ilock: no type");
  }
}
```

Full function: [`ilock()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L294-L319).

The first `ilock()` after `iget()` costs a `bread()` of the inode block; later ones find `valid` set and only take the lock. A type of 0 after the read means the caller holds a reference to a free inode, a kernel bug, so xv6 panics. `iunlock()` releases the sleep-lock and panics if the caller does not hold it.

The usual sequence is `iget()`, `ilock()`, work on the fields, `iunlock()` and finally `iput()`. Reading a file follows it exactly: `open()` looks the name up, which ends in an `iget()`, and stores the reference in an open file; each `read()` takes the inode's lock, calls `readi()` and releases the lock; `close()` gives the reference back with `iput()`. Many functions of `fs.c`, such as `readi()`, `writei()` and `iupdate()`, expect the caller to hold the lock, so a caller can make several of them one atomic step. Figure 2 shows the states an entry passes through.

![Four states of an inode table entry as boxes. Free slot, with ref 0. Referenced, with ref at least 1 and valid 0. Locked, with the sleep-lock held and valid 1. Valid and not locked, with ref at least 1 and valid 1. Arrows: iget goes from free slot to referenced; ilock goes from referenced to locked and reads the dinode; iunlock goes from locked to valid; ilock goes from valid back to locked without a disk read; iput that drops ref to 0 goes from valid or referenced back to free slot; when nlink is 0 that last iput calls itrunc before the entry becomes free and ifree after it. A note says iget and idup on an entry in use only increment ref.](figures/inode-states.svg)

*Figure 2. The life of one inode table entry. References and the lock are separate: `iget()` never locks and `ilock()` never adds a reference.*

<Quiz id="q2" />

## Dropping a reference: iput() and ifree() {#iput}

[`iput()`](xv6:kernel/fs.c#iput) gives a reference back. Usually it only decrements `ref`. When the reference is the last one and no directory entry names the inode, it also frees the inode and its blocks on disk.

```c id="iput-up-1"
void
iput(struct inode *ip)
{
  acquire(&itable.lock);

  // Last reference of an unlinked inode?  Capture dev/inum before ref--,
  // since once ref hits 0, ip may be recycled by a concurrent iget()
  // for a different inum.
  int last = (ip->ref == 1 && ip->valid && ip->nlink == 0);
  uint dev = ip->dev, inum = ip->inum;

  if (last) {
    // ip->ref == 1 means no other process can have ip locked.
    acquiresleep(&ip->lock);
    release(&itable.lock);

    itrunc(ip); // free the data blocks (type stays nonzero on disk)
    ip->valid = 0;

    releasesleep(&ip->lock);

    acquire(&itable.lock);
  }
```

Source: [`kernel/fs.c:349-371`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L349-L371).

The decision `last` is made under `itable.lock`. It needs three things: `ref` is 1, so this is the only reference; `valid` is 1, so `nlink` holds a value read from disk; and `nlink` is 0. When it holds, no other process can hold the sleep-lock, because any holder would also hold a reference, so `acquiresleep()` does not wait; [the sleep-lock chapter](/xv6-sleeplocks-and-lock-ordering#iput) looked at this one sleep-lock taken under a spinlock. The spinlock is released before `itrunc()` because freeing blocks reads and writes the disk, and a process must not sleep while holding a spinlock. `itrunc()` frees the data blocks and sets the size to 0, and `valid = 0` makes the entry read from disk again if it is ever reused for this inode. The end of the function finishes the job:

```c id="iput-up-2"
  ip->ref--;
  release(&itable.lock);

  if (last)
    ifree(dev, inum); // now clear type on disk: inum becomes allocatable
}
```

Source: [`kernel/fs.c:373-378`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L373-L378); full function: [`iput()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L349-L378).

The last step marks the dinode free, in a small helper:

```c id="ifree-up"
static void
ifree(uint dev, uint inum)
{
  struct buf *bp = bread(dev, IBLOCK(inum, sb));
  struct dinode *dip = (struct dinode *)bp->data + inum % IPB;
  dip->type = 0;
  log_write(bp);
  brelse(bp);
}
```

Full function: [`ifree()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L332-L340).

The order matters. The type becomes 0 only after `ref` has dropped and the table entry is free. Once the type is 0, `ialloc()` on another hart may hand the same i-number to a new file, and its `iget()` must then find no entry still holding the old inode; it claims a fresh one and reads the new dinode. If the type were cleared first, the new file could share the dying entry, and the old `iput()` would then drop the reference that the new file depends on. The `dev` and `inum` are copied before `ref--` for a related reason: once `ref` is 0, `iget()` may recycle the entry for a different inode, and `ifree()` must still free the right one.

Because `iput()` may write to the disk, every call must be inside a transaction; `log_write()` panics with `log_write outside of trans` otherwise. That is why [`fileclose()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L59-L83), read in full in [the file-descriptor chapter](/xv6-file-descriptors#lifecycle), wraps its `iput()` in `begin_op()` and `end_op()` even for a file that was only read: the close may drop the last reference to a file that was unlinked while it was open. `kexit()` does the same for the current directory, and `sys_chdir()` for the directory it leaves. `iunlockput()` combines the two calls that end most uses, `iunlock()` and then `iput()`.

> [!DEEPER] Going deeper
> **The race that the order of `ifree()` closes.** The `iput()` of the RISC-V xv6 book set `ip->type = 0` and called `iupdate()` while still holding the sleep-lock, then released it and took `itable.lock` to decrement `ref`. Between the two, process P1 held no lock, with `ref` still 1. Then:
>
> 1. P2 creates a file. `ialloc()` finds the dinode's type 0 and claims the same i-number.
> 2. P2's `iget()` finds P1's entry, still referenced and with the same `dev` and `inum`, and makes `ref` 2.
> 3. P2 unlinks and closes its file. Its last `iput()` sees `ref` 2, so it only decrements it to 1.
> 4. P1 finally decrements `ref` to 0.
>
> On disk the inode now has a nonzero type and `nlink` 0, and nobody references it. Its blocks are lost until the next boot, when `ireclaim()` finds it as an orphan. Clearing the type after the entry is released removes step 2: an i-number becomes allocatable only when no entry holds it.

<Quiz id="q3" />

## ref and nlink {#ref-nlink}

An inode has two counts, and they answer different questions. `nlink` lives on disk and counts names: directory entries that point to the inode. `ref` lives in memory and counts users: open files, current directories and pointers held for the length of a system call. The inode is freed at the `iput()` that drops `ref` to 0 while `nlink` is 0.

| `nlink` | `ref` | The inode is |
|---|---|---|
| at least 1 | at least 1 | named and in use |
| at least 1 | 0 | named and not in use; it lives only on disk |
| 0 | at least 1 | unlinked but still open: an orphan |
| 0 | 0 | freed by the last `iput()` |

The third row is the classic Unix behaviour described in [deleted but still open](/directories-links-and-file-protection#open-but-unlinked): removing a name does not remove a file that someone is using. Programs rely on it for scratch files: create a file, unlink it at once so no other process can find it, and keep using it through the descriptor. The storage goes away by itself when the last descriptor is closed, even if the program crashes. The program below opens one file twice, for writing and for reading, and unlinks it while both descriptors are open. `fstat()` reaches `stati()`, which copies the type, i-number, `nlink` and size out of the locked inode.

```c title="stillopen.c"
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int main(void)
{
  struct stat st;
  char buf[8] = {0};
  int w = open("tmp", O_CREATE | O_WRONLY);
  int r = open("tmp", O_RDONLY);
  write(w, "hello", 5);
  unlink("tmp");
  fstat(r, &st);
  printf("unlinked: inode %d, nlink %d, size %d\n", st.ino, st.nlink, (int)st.size);
  printf("open by name: %d\n", open("tmp", O_RDONLY));
  read(r, buf, 5);
  printf("read back: %s\n", buf);
  close(w);
  printf("closed fd %d\n", w);
  close(r);
  printf("closed fd %d\n", r);
  exit(0);
}
```

Added to the file system of the pinned xv6 and run on one hart, it prints:

```text id="stillopen-out"
$ stillopen
unlinked: inode 25, nlink 0, size 5
open by name: -1
read back: hello
closed fd 3
closed fd 4
```

After `unlink()` the inode has no name, so opening `tmp` again fails. It still has its data, because the two open files hold two references. Figure 3 follows both counts. During `unlink()` itself, `ref` briefly rises to 3, because the lookup inside the system call holds a reference of its own until its `iunlockput()`.

![A timeline of the stillopen program with five steps and the values of nlink and ref after each. open with O_CREATE: nlink 1, ref 1. open for reading: nlink 1, ref 2. unlink: nlink 0, ref 2. close of fd 3: nlink 0, ref 1. close of fd 4: nlink 0, ref 0, and this iput calls itrunc and ifree. The rows with nlink 0 and ref above 0 are marked as an orphan, readable through fd 4 only.](figures/ref-nlink.svg)

*Figure 3. `nlink` reaches 0 at `unlink()`, but the inode is freed only at the second `close()`.*

If the machine crashes between the `unlink()` and the last `close()`, the disk holds an inode with a nonzero type and `nlink` 0 that no directory names. At the next boot, [`ireclaim()`](xv6:kernel/fs.c#ireclaim) from [the crash-recovery chapter](/xv6-crash-recovery#orphans) finds such inodes and frees them. It calls `ilock()` before `iput()` so that `valid` is 1; without that, `iput()` would not trust `nlink` and would keep the inode.

<Quiz id="q4" />

## From a file block to a disk block: bmap() {#bmap}

A read or write names a byte offset in the file. Dividing by the block size gives the **logical block number** `bn = off / BSIZE`, and [`bmap()`](xv6:kernel/fs.c#bmap) turns that into a disk block number. One block of 4-byte block numbers holds

$$
\text{NINDIRECT} = 1024 / 4 = 256
$$

entries, so a file has at most `MAXFILE` $= 12 + 256 = 268$ blocks: logical blocks 0 to 11 are direct, and 12 to 267 go through the indirect block.

```c id="bmap-up-1"
static uint
bmap(struct inode *ip, uint bn)
{
  uint addr, *a;
  struct buf *bp;

  if (bn < NDIRECT) {
    if ((addr = ip->addrs[bn]) == 0) {
      addr = balloc(ip->dev);
      if (addr == 0)
        return 0;
      ip->addrs[bn] = addr;
    }
    return addr;
  }
  bn -= NDIRECT;
```

Source: [`kernel/fs.c:420-435`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L420-L435).

A direct block is allocated the first time it is needed. `balloc()` from [the disk-layout chapter](/xv6-disk-layout-and-buffer-cache#balloc) finds a free block in the bitmap, zeroes it and returns its number, or returns 0 when the disk is full, and `bmap()` passes the 0 on to its caller. The new number is stored only in the in-memory `ip->addrs`; the caller writes the inode back with `iupdate()`. For the indirect range, `bmap()` subtracts 12 and works one level down:

```c id="bmap-up-2"
  if (bn < NINDIRECT) {
    // Load indirect block, allocating if necessary.
    if ((addr = ip->addrs[NDIRECT]) == 0) {
      addr = balloc(ip->dev);
      if (addr == 0)
        return 0;
      ip->addrs[NDIRECT] = addr;
    }
    bp = bread(ip->dev, addr);
    a = (uint *)bp->data;
    if ((addr = a[bn]) == 0) {
      addr = balloc(ip->dev);
      if (addr) {
        a[bn] = addr;
        log_write(bp);
      }
    }
    brelse(bp);
    return addr;
  }

  panic("bmap: out of range");
}
```

Source: [`kernel/fs.c:437-459`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L437-L459); full function: [`bmap()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L420-L459).

The indirect block itself is allocated on first use, just like a data block. A new entry in it is a change to a disk block, so that block goes through `log_write()`. A logical block of 268 or more cannot be mapped and panics; `writei()` refuses such offsets before they reach `bmap()`.

Take byte 20000. The logical block is $\lfloor 20000 / 1024 \rfloor = 19$, which is past the 12 direct blocks, so `bmap()` reads entry $19 - 12 = 7$ of the indirect block. The byte is at offset $20000 - 19 \times 1024 = 544$ within the data block that entry names (Figure 4). With the inode already locked and valid, this costs two block reads, the indirect block and the data block, when neither is cached; a byte in the first 12 KiB costs one.

![Left: the addrs array of an inode, thirteen slots. Slots 0 to 11 are direct and point to data blocks; slot 0 covers bytes 0 to 1023 and slot 11 covers bytes 11264 to 12287. Slot 12 points to the indirect block, drawn in the middle as a column of 256 entries numbered 0 to 255. Entry 0 covers bytes 12288 to 13311, entry 7 is highlighted and covers bytes 19456 to 20479, and entry 255 covers bytes 273408 to 274431. An arrow from entry 7 leads to a data block in which byte 20000 is marked at offset 544.](figures/bmap.svg)

*Figure 4. Byte 20000 is logical block 19, reached through entry 7 of the indirect block.*

The same arithmetic, written as a small C program with xv6's constants, places a few offsets:

```c title="where.c"
#include <stdio.h>

#define BSIZE 1024
#define NDIRECT 12
#define NINDIRECT (BSIZE / sizeof(unsigned int))
#define MAXFILE (NDIRECT + NINDIRECT)

static void where(unsigned off)
{
  unsigned bn = off / BSIZE;
  if (bn < NDIRECT)
    printf("byte %6u: block %3u, addrs[%u], offset %u\n", off, bn, bn, off % BSIZE);
  else if (bn < MAXFILE)
    printf("byte %6u: block %3u, indirect[%u], offset %u\n", off, bn, bn - NDIRECT, off % BSIZE);
  else
    printf("byte %6u: beyond the largest file\n", off);
}

int main(void)
{
  unsigned offs[] = {700, 12287, 12288, 20000, 274431, 274432};
  for (int i = 0; i < 6; i++) where(offs[i]);
  printf("largest file: %zu bytes\n", MAXFILE * BSIZE);
  return 0;
}
```

```text id="where-out"
byte    700: block   0, addrs[0], offset 700
byte  12287: block  11, addrs[11], offset 1023
byte  12288: block  12, indirect[0], offset 0
byte  20000: block  19, indirect[7], offset 544
byte 274431: block 267, indirect[255], offset 1023
byte 274432: beyond the largest file
largest file: 274432 bytes
```

**Problem.** A file is exactly 13 KiB long. How many disk blocks does it occupy, counting the indirect block, and how many of the 256 indirect entries are nonzero?

> [!SOLUTION] Show solution
>
> 1. The file has $13 \times 1024 = 13312$ bytes, so its last byte is 13311 and its last logical block is
>
>    $$
>    \lfloor 13311 / 1024 \rfloor = 12.
>    $$
>
> 2. Logical blocks 0 to 11 are the 12 direct blocks. Logical block 12 is entry $12 - 12 = 0$ of the indirect block, so exactly one indirect entry is nonzero.
>
> 3. The file has 13 data blocks plus the indirect block:
>
>    $$
>    13 + 1 = 14 \text{ blocks.}
>    $$
>
>    Growing past 12 KiB costs one extra block for the index. A 12 KiB file needs only 12.

<Quiz id="q5" />

## Freeing a file's blocks: itrunc() {#itrunc}

`itrunc()` discards a file's contents. `iput()` calls it when it frees an inode, and [`sys_open()`](/xv6-file-descriptors#sys-open) calls it for `O_TRUNC`. Its body:

```c id="itrunc-up"
  for (i = 0; i < NDIRECT; i++) {
    if (ip->addrs[i]) {
      bfree(ip->dev, ip->addrs[i]);
      ip->addrs[i] = 0;
    }
  }

  if (ip->addrs[NDIRECT]) {
    bp = bread(ip->dev, ip->addrs[NDIRECT]);
    a = (uint *)bp->data;
    for (j = 0; j < NINDIRECT; j++) {
      if (a[j])
        bfree(ip->dev, a[j]);
    }
    brelse(bp);
    bfree(ip->dev, ip->addrs[NDIRECT]);
    ip->addrs[NDIRECT] = 0;
  }

  ip->size = 0;
  iupdate(ip);
```

Source: [`kernel/fs.c:470-490`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L470-L490); full function: [`itrunc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L463-L491).

The direct blocks go first. Then the indirect block is read, every block it names is freed, and finally the indirect block itself. The read must come before the indirect block is freed, because afterwards `balloc()` could hand that block to another file and its contents would change. The size becomes 0 and `iupdate()` writes the emptied inode. The caller holds the inode's lock and is inside a transaction.

`bfree()` only clears a bit in the bitmap; the freed blocks keep their old bytes. No data leaks to the next owner, because `balloc()` zeroes every block it allocates.

Freeing even the largest file fits in one transaction. The 269 blocks of a 268-block file are all recorded in one bitmap block, since the whole 2000-block disk needs only 2000 of the 8192 bits a block holds. [Log absorption](/xv6-logging#log-write) records that bitmap block once however many bits change. The indirect block is only read, and `iupdate()` writes one inode block, so the truncate itself adds two blocks to the transaction.

## Reading and writing: readi() and writei() {#readi-writei}

Everything above exists so that these two functions can work. Both take a flag that says whether the other address is a user virtual address (1) or a kernel address (0). `fileread()` and `filewrite()`, read in [the file-descriptor chapter](/xv6-file-descriptors#read-write), pass 1; the directory code and [`kexec()`](/xv6-exec#segments) pass 0 to read directory entries and program headers into kernel memory. The copy goes through [`either_copyout()` or `either_copyin()`](/xv6-copyin-and-copyout#either-copy), which use `copyout()` and `copyin()` with the process's page table for user addresses and `memmove()` otherwise.

```c id="readi-up"
int
readi(struct inode *ip, int user_dst, uint64 dst, uint off, uint n)
{
  // ...
  if (off > ip->size || off + n < off)
    return 0;
  if (off + n > ip->size)
    n = ip->size - off;

  for (tot = 0; tot < n; tot += m, off += m, dst += m) {
    uint addr = bmap(ip, off / BSIZE);
    if (addr == 0)
      break;
    bp = bread(ip->dev, addr);
    m = min(n - tot, BSIZE - off % BSIZE);
    if (either_copyout(user_dst, dst, bp->data + (off % BSIZE), m) == -1) {
      brelse(bp);
      tot = -1;
      break;
    }
    brelse(bp);
  }
  return tot;
}
```

Full function: [`readi()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L509-L534).

The checks come first. Reading at or past the end returns 0, which `read()` reports as end of file. The test `off + n < off` catches a request whose end wraps around the 32-bit `uint`. A read that runs past the end is cut to stop at `size`. The loop then handles one block per iteration. `m` is the smaller of the bytes still wanted and the bytes left in the current block, so the first and last iterations can be partial. A copy to a bad user address makes `readi()` return -1.

`readi()` calls `bmap()`, which can allocate, yet a read never allocates a block. `writei()` refuses to leave holes, so every block below `size` already exists.

`writei()` has the same loop with the copy reversed and a few differences:

```c id="writei-up-1"
  if (off > ip->size || off + n < off)
    return -1;
  if (off + n > MAXFILE * BSIZE)
    return -1;

  for (tot = 0; tot < n; tot += m, off += m, src += m) {
    uint addr = bmap(ip, off / BSIZE);
    if (addr == 0)
      break;
    bp = bread(ip->dev, addr);
    m = min(n - tot, BSIZE - off % BSIZE);
    if (either_copyin(bp->data + (off % BSIZE), user_src, src, m) == -1) {
      // Might have partially updated the block, so we need to log it.
      log_write(bp);
      brelse(bp);
      break;
    }
    log_write(bp);
    brelse(bp);
  }
```

Source: [`kernel/fs.c:549-568`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L549-L568).

- A write may start at most at the current end of the file. `off > ip->size` is an error, so xv6 has no sparse files.
- A write whose end would pass `MAXFILE * BSIZE` is refused as a whole, and nothing is written.
- Each modified buffer goes to `log_write()` instead of the disk.
- When `either_copyin()` fails partway, the block is logged anyway. A copy from user memory that crosses into an unmapped page may already have changed the first part of the buffer, and a cached block that differs from what the log will install must be part of the transaction.
- When `bmap()` returns 0 because the disk is full, the loop stops and `writei()` returns fewer bytes than asked for.

```c id="writei-up-2"
  if (off > ip->size)
    ip->size = off;

  // write the i-node back to disk even if the size didn't change
  // because the loop above might have called bmap() and added a new
  // block to ip->addrs[].
  iupdate(ip);

  return tot;
```

Source: [`kernel/fs.c:570-578`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L570-L578); full function: [`writei()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L543-L579).

After the loop, `off` is the end of what was written, and the size grows to it if the file got longer. The inode is written back even when the size did not change, because `bmap()` may have added block numbers to `ip->addrs`.

Take a file of 1000 bytes and append 2500 bytes at offset 1000. The first iteration fills the end of block 0 with $1024 - 1000 = 24$ bytes. The next two fill blocks 1 and 2 with 1024 bytes each. The last writes the remaining $2500 - 24 - 2 \times 1024 = 428$ bytes at the start of block 3. The new size is $1000 + 2500 = 3500$ (Figure 5).

![Four disk blocks of a file drawn as horizontal bars, block 0 covering bytes 0 to 1023, block 1 bytes 1024 to 2047, block 2 bytes 2048 to 3071 and block 3 bytes 3072 to 4095. The written range from byte 1000 to byte 3499 is shaded. Beside each bar the number of bytes that iteration copies: m = 24 for block 0, 1024 for blocks 1 and 2, and 428 for block 3. A note says the size goes from 1000 to 3500.](figures/writei-chunks.svg)

*Figure 5. A 2500-byte write at offset 1000 copies 24, 1024, 1024 and 428 bytes in four iterations.*

Callers hold the inode's lock for both functions and, for `writei()`, a transaction. A transaction has room for only a few blocks, so `filewrite()` cuts a large `write()` into pieces of at most three blocks, each with its own `begin_op()` and `end_op()`, as [the logging chapter](/xv6-logging#write-budget) explains. The site's tour of [reading and writing a file](https://xv6.jyotiprakash.org/tours/36-reading-and-writing-a-file.html) follows one `read()` and one `write()` through these layers.

## The largest file {#max-size}

With 268 blocks of 1024 bytes, the largest file is

$$
(12 + 256) \times 1024 = 274432 \text{ bytes,}
$$

which is 268 KiB. It occupies 269 disk blocks, counting the indirect block. The program below writes 1024 zero bytes at a time until `write()` fails, then removes the file.

```c title="bigfile.c"
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

char buf[1024];

int main(void)
{
  struct stat st;
  int total = 0;
  int fd = open("big", O_CREATE | O_WRONLY);
  while (write(fd, buf, 1024) == 1024)
    total += 1024;
  fstat(fd, &st);
  printf("wrote %d bytes in %d blocks, size %d\n", total, total / 1024, (int)st.size);
  close(fd);
  printf("unlink: %d\n", unlink("big"));
  exit(0);
}
```

> [!REALRUN] On a real machine
> The pinned xv6 under QEMU with one hart, with `bigfile` added to the file system:
>
> ```text id="bigfile-out"
> $ bigfile
> wrote 274432 bytes in 268 blocks, size 274432
> unlink: 0
> ```
>
> Each 1024-byte write is its own transaction with its own commit, and the final `unlink()` frees the whole file in one more.

The 269th write starts at offset 274432 and would end past the limit, so `writei()` returns -1 before calling `bmap()`, and `filewrite()` reports the failure. The final `unlink()` drops the last reference to a file with no other name, so its `iput()` frees all 269 blocks inside the unlink's transaction, as the section on `itrunc()` showed it can.

> [!DEEPER] Going deeper
> **Larger files.** The classic exercise for this chapter gives up one direct pointer for a double-indirect one: 11 direct entries, then the single-indirect entry, then an entry naming a block whose 256 entries each name an indirect block. The dinode keeps its 13 entries and its 64 bytes, and the largest file grows to $11 + 256 + 256^2 = 65803$ blocks, or 67382272 bytes. `bmap()` gains a second level, `itrunc()` must free two levels, and the disk image must grow well beyond its 2000 blocks before such a file fits. The site's lab list has the same exercise as its large-files lab. Real file systems go further with triple-indirect blocks or, like ext4, with extents that describe a run of consecutive blocks in one entry.

<Quiz id="q6" />

## Lab: the moment an inode is freed {#lab}

This lab runs on your checkout of xv6 at the series' commit and shows that the inode of `stillopen` is freed at the second `close()`, while `unlink()` only removes its name. The site's tour of [the life of an inode](https://xv6.jyotiprakash.org/tours/33-the-life-of-an-inode.html) and its [concept page on the inode](xv6:concept/inode) are good companions.

**Read.** [`iput()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L349-L378), [`sys_unlink()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L201-L256) and [`fileclose()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L59-L83). In `sys_unlink()`, find the line that decrements `nlink` and the `iunlockput()` after it, and work out what `ref` is at that call.

**Run.** Copy `stillopen.c` from [the section on ref and nlink](#ref-nlink) into `user/`, add `$U/_stillopen\` to `UPROGS` in the `Makefile`, start xv6 with `make qemu` and run `stillopen`.

**Observe.** The output matches the one shown earlier. Nothing tells you yet when the blocks were freed.

**Change.** Make `iput()` announce the moment it frees an inode:

```diff id="lab-diff"
--- a/kernel/fs.c
+++ b/kernel/fs.c
@@ -362,6 +362,7 @@
     acquiresleep(&ip->lock);
     release(&itable.lock);
 
+    printk("iput: freeing inode %d\n", inum);
     itrunc(ip); // free the data blocks (type stays nonzero on disk)
     ip->valid = 0;
 
```

**Check.** Rebuild, boot and run `stillopen` again:

```text id="lab-out"
$ stillopen
unlinked: inode 25, nlink 0, size 5
open by name: -1
read back: hello
closed fd 3
iput: freeing inode 25
closed fd 4
```

The kernel's line appears between the two closes. The `iput()` inside `unlink()` saw `ref` 3 and the one at the first `close()` saw 2, so neither was the last. Only the second `close()` found `ref` 1 with `nlink` 0. Try swapping the two `close()` calls: the line moves with whichever close comes second. Then remove the `unlink()` call and run the program again: the line never appears, and `ls` still lists `tmp`, because its `nlink` stays 1.

<Quiz id="q7" />

The next chapter, [directories and path lookup](/xv6-directories-and-paths), builds names on top of this layer: a directory is an inode of type `T_DIR` whose contents, read and written with `readi()` and `writei()`, are an array of 16-byte entries.
