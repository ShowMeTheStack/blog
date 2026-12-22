---
title: "The File System II: the Log, Transactions and Group Commit"
slug: "xv6-logging"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 makes the several block writes of one file-system call reach the disk together: the log header, begin_op() and its reservation of log space, log_write() and absorption, the four steps of commit(), group commit, the 3072-byte pieces of filewrite() and the sync() system call."
tags: [xv6, risc-v, file-system, logging, journaling, transactions, group-commit, kernel]
series: "xv6"
series_order: 24
teaches: [xv6-log-header, xv6-begin-op-end-op, xv6-log-reservation, xv6-log-write-absorption, xv6-commit-four-steps, xv6-group-commit, xv6-filewrite-chunking, xv6-sys-sync]
mentions: [journaling, consistency-checking]
prerequisites: [xv6-disk-layout-and-buffer-cache, free-space-performance-and-recovery]
merged_from: []
---

A file-system call such as `open()` with `O_CREATE` changes several disk blocks, and the machine can lose power between any two of those writes. This chapter reads `kernel/log.c`, the layer that makes the blocks of one operation reach the disk together or not at all. It covers how a system call opens and closes a transaction, how the log reserves room for it, how `log_write()` records a changed block, and how `commit()` writes the blocks in an order that a crash cannot spoil. What happens after a crash, and how xv6 repairs the disk at boot, is the subject of [the next chapter](/xv6-crash-recovery).

The general technique is [journaling](/free-space-performance-and-recovery#journaling), which the operating systems series introduces together with [crash consistency](/free-space-performance-and-recovery#crash-consistency). xv6's version is a redo log of whole blocks, and its commit record is the log's header block itself.

**Prerequisites:** [the disk layout and the buffer cache](/xv6-disk-layout-and-buffer-cache) for the block numbers of the log, the inodes and the bitmap, and for `bread()`, `brelse()` and pinned buffers; [sleep and wakeup](/xv6-sleep-and-wakeup) for `sleep_prepare()` and `sleep()`.

## One operation, several blocks {#several-blocks}

When the shell runs `echo hi > f` in the root directory, its `open()` creates the file `f`. On a freshly built disk image, creating it changes three blocks:

- inode block 34, where `ialloc()` marks a free inode as a file and `create()` sets its link count to 1;
- block 47, the root directory's data block, which receives the entry for `f`;
- inode block 33, which holds the root directory's own inode, rewritten by `writei()` after the entry is added.

Suppose the kernel wrote these blocks straight to their places, one after another, and the power failed in between. If block 34 reached the disk and block 47 did not, the new inode is in use but no directory names it, so its space is lost for good. If block 47 reached the disk first, the directory names an inode that the disk still marks free. A later `create()` may hand out that inode again, and two unrelated names then share it. No order of the three writes is safe, because a crash can stop the sequence after any of them.

xv6 makes the three writes atomic with a write-ahead log: an area of the disk that receives new block contents before they go to their home locations. A commit follows four steps:

1. Write a copy of every changed block into the log.
2. Write the log header, which lists the home block number of each copy. This single block write is the commit.
3. Copy each block from the log to its home location.
4. Write the header again with a count of zero, which empties the log.

At boot, xv6 reads the header. A count of zero means that no committed transaction is waiting, and the home locations were never touched by an uncommitted one. A nonzero count means that a transaction committed and may not have been fully copied, so boot repeats step 3. Either way the file system ends up with all of an operation's changes or none of them. [Crash recovery](/xv6-crash-recovery) walks through every point at which a crash can strike.

The log occupies blocks 2 to 32 of the disk, between the superblock and the inodes. `mkfs` gives it `LOGBLOCKS + 1` = 31 blocks: block 2 holds the header, and blocks 3 to 32 are 30 slots, one per logged block. Slot $i$, counting from 0, is block $2 + i + 1$, so the create above lands in blocks 3, 4 and 5.

![A strip of disk blocks: block 0 boot, block 1 superblock, blocks 2 to 32 the log, blocks 33 to 45 the inodes, block 46 the bitmap and data from block 47. Below, the log is enlarged. Block 2, the header, shows n = 3 and block[] = 34, 47, 33. Slots 3, 4 and 5 hold copies of blocks 34, 47 and 33, with arrows from each slot to its home block. Slots 6 to 32 are unused. A note says the header uses 124 of its 1024 bytes.](figures/log-layout.svg)

*Figure 1. The log region with the committed three-block create in it. The header names each slot's home block.*

## The log header and struct log {#structures}

The header and the kernel's record of the log are two small structures at the top of `log.c`:

```c id="log-structs-up"
// Contents of the header block, used for both the on-disk header block
// and to keep track in memory of logged block# before commit.
struct logheader {
  int n;
  int block[LOGBLOCKS];
};

struct log {
  struct spinlock lock;
  int start;
  int outstanding; // how many FS sys calls are executing.
  int committing;  // in commit(), please wait.
  int dev;
  int ncommit;
  struct logheader lh;
};
struct log log;
```

From [kernel/log.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L33-L49).

`struct logheader` has two roles. On disk it is the content of the header block: `n` is the number of logged blocks and `block[i]` is the home block number of slot $i$. In memory, `log.lh` is the list of blocks that the current transaction has changed so far. It grows while system calls run and is copied to the header block at the commit. The header takes $4 + 4 \times 30 = 124$ bytes, and `initlog()` panics if it would not fit in one block, since the commit must be a single block write.

The other fields of `struct log` are:

- `lock`, a spinlock that guards all the fields;
- `start`, the block number of the header, 2, taken from the superblock;
- `outstanding`, the number of file-system operations that have called `begin_op()` and not yet `end_op()`;
- `committing`, set while a commit is writing to the disk;
- `dev`, the device that holds the log;
- `ncommit`, the number of commits since boot, used by [`sync()`](#sync).

The kernel has exactly one `log`, so exactly one transaction is open at a time. Every operation that runs between two commits adds its blocks to the same `log.lh`, and all of them commit together.

## Which calls open a transaction {#callers}

Every kernel path that may change a block brackets its work with `begin_op()` and `end_op()`. Between the two, it reads blocks with `bread()`, changes their data, records each changed block with `log_write()` and releases it with `brelse()`. `log_write()` panics with `log_write outside of trans` when no operation is open. The test is on the global count, though, so a write that forgets the bracket is caught only when no other process happens to be inside an operation; otherwise its block quietly joins the open transaction.

The callers are `sys_open()`, `sys_mkdir()`, `sys_mknod()`, `sys_link()`, `sys_unlink()` and `sys_chdir()` in `sysfile.c`, `filewrite()` and `fileclose()` in `file.c`, `kexec()`, `kexit()`, and `ireclaim()`, which runs once at boot. Several of them look like pure reads: `chdir()`, `close()`, `exec()` and `exit()` change nothing on disk in the common case. They are wrapped because each may drop the last reference to an inode with `iput()`. When that inode belongs to a file that was unlinked while still open, `iput()` frees it, which truncates the file, clears its blocks in the bitmap and writes the inode back ([iput()](/xv6-inodes) shows the code). `read()` and `fstat()` run without a transaction, because they take and release the inode lock but never drop a reference to the inode.

<Quiz id="q1" />

## begin_op(): waiting for room in the log {#begin-op}

A system call opens its operation with `begin_op()`:

```c id="begin-op-up"
void
begin_op(void)
{
  acquire(&log.lock);
  while (1) {
    if (log.committing) {
      sleep_prepare(&log);
      release(&log.lock);
      sleep();
      acquire(&log.lock);
    } else if (log.lh.n + (log.outstanding + 1) * MAXOPBLOCKS > LOGBLOCKS) {
      // this op might exhaust log space; wait for commit.
      sleep_prepare(&log);
      release(&log.lock);
      sleep();
      acquire(&log.lock);
    } else {
      log.outstanding += 1;
      release(&log.lock);
      break;
    }
  }
}
```

Full function: [`begin_op()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L128-L150).

The operation waits in two cases. The first is a commit in progress. `commit()` is copying `log.lh` and the pinned buffers to the disk, and a new operation must not add blocks to a transaction that is already being written.

The second case is a log that might overflow. Every operation promises to change at most `MAXOPBLOCKS` = 10 distinct blocks. To admit a new operation, the log must still have 10 free slots for it and 10 for every operation already running, beyond the slots that are already filled. With $u$ = `log.lh.n` slots in use and $k$ = `log.outstanding` operations running, the new operation may start only if

$$
u + (k + 1) \times 10 \le 30 .
$$

On an empty log, the first operation needs $0 + 1 \times 10 = 10$, the second $0 + 2 \times 10 = 20$ and the third $0 + 3 \times 10 = 30$, which still fits. A fourth would need 40 and waits. At most 3 operations can therefore be inside a transaction at the same moment, which is why `LOGBLOCKS` is defined as `MAXOPBLOCKS * 3`.

An operation that has finished counts with the blocks it really logged, which is usually far fewer than 10. Its reservation is gone, and its blocks stay in `log.lh.n` until the commit. Figure 2 shows how the slots are counted.

![A row of 30 log slots drawn three times. Top: three operations running, no slots filled, 30 slots reserved, so a fourth operation waits because 0 + 4 × 10 = 40 is more than 30. Middle: operation A has ended after logging 3 blocks; 3 slots are filled and two running operations reserve 20, so a newcomer would need 3 + 3 × 10 = 33 and still waits. Bottom: B has ended too, adding no new slots; 3 filled plus one running operation's 10, so a newcomer needs 3 + 2 × 10 = 23, which fits.](figures/reservation.svg)

*Figure 2. Slots in use plus 10 for every running operation and the newcomer must fit in 30.*

In both cases the operation sleeps on the channel `&log` with the protocol from [sleep and wakeup](/xv6-sleep-and-wakeup): `sleep_prepare(&log)` while holding `log.lock`, then release the lock, then `sleep()`. `sleep_prepare()` records the channel before the lock is free, so a `wakeup(&log)` from `end_op()` that comes between the release and `sleep()` clears the record, and `sleep()` then returns at once instead of sleeping. The wakeup only says that something changed, so the loop tests both conditions again before admitting the operation.

The reservation counts the worst case because an operation cannot know beforehand how many blocks it will change. A write may or may not need a new data block, and that depends on where the file currently ends. Nothing checks the promise of 10 per operation, though. `log_write()` only panics when all 30 slots are in use, and an operation that changed more blocks than it reserved would quietly use slots that belong to others. The [lab](#lab) breaks the promise on purpose.

**Problem.** The log holds 7 blocks from operations that have already ended, and 2 operations are running. Can a new operation start? If not, can it start after one of the two running operations ends, having logged 4 new blocks?

> [!SOLUTION] Show solution
>
> 1. Now: $u = 7$ and $k = 2$, so the newcomer needs $7 + 3 \times 10 = 37 > 30$. It sleeps.
> 2. After one operation ends: $u = 7 + 4 = 11$ and $k = 1$. The newcomer needs $11 + 2 \times 10 = 31 > 30$, so it sleeps again after the wakeup.
> 3. It starts only after the last running operation ends. That `end_op()` commits, `log.lh.n` drops to 0, and the wakeup at the end of the commit lets the newcomer in with $0 + 1 \times 10 = 10 \le 30$.
>
> The reservation is conservative: the running operation might log only one more block, yet the newcomer waits for a whole commit.

> [!DEEPER] Going deeper
> **The older sleep call.** Earlier releases of xv6 write each wait in `begin_op()` as the single call `sleep(&log, &log.lock)`, which releases the lock inside `sleep()` and takes it again before returning. The split into `sleep_prepare()` and `sleep()` moves the release into the caller, and every sleeper in the kernel changed the same way. The waiting conditions and the wakeups are the same in both forms.
>
> **Why the log is three operations deep.** `LOGBLOCKS` is a compile-time choice, and `mkfs` builds the log region from the same constant. A larger log admits more operations at once and lets more blocks accumulate between commits, at the price of a longer commit for the process that ends last. With `LOGBLOCKS` below `MAXOPBLOCKS`, no operation could ever start: the first `begin_op()`, made when the first process loads `/init`, would wait forever for a commit that nothing will make.

<Quiz id="q2" />

## log_write(): recording a changed block {#log-write}

Between `begin_op()` and `end_op()`, a change to a block follows the pattern in the comment above `log_write()`: `bread()` the block, change its data, call `log_write()`, call `brelse()`. The function does no disk I/O at all:

```c id="log-write-up"
void
log_write(struct buf *b)
{
  int i;

  acquire(&log.lock);
  if (log.lh.n >= LOGBLOCKS)
    panic("too big a transaction");
  if (log.outstanding < 1)
    panic("log_write outside of trans");

  for (i = 0; i < log.lh.n; i++) {
    if (log.lh.block[i] == b->blockno) // log absorption
      break;
  }
  log.lh.block[i] = b->blockno;
  if (i == log.lh.n) { // Add new block to log?
    bpin(b);
    log.lh.n++;
  }
  release(&log.lock);
}
```

Full function: [`log_write()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L223-L244).

The loop looks for the block number in the slots already used. If the block is there, because this transaction changed it before, the loop stops at its slot. Storing the same number again changes nothing, and no new slot is taken. This is **absorption**: however often a transaction changes a block, it occupies one slot and is written to the log once, with the contents it has at the commit. That works because the log never copies data at `log_write()` time. The buffer in the cache holds the latest contents, and `write_log()` reads it during the commit.

The second write of the command, which writes `hi` into the new file, shows absorption at work. `writei()` asks `bmap()` for the file's first block, and `balloc()` sets a bit in the bitmap and zeroes the new block. Then `writei()` copies the two bytes into that block and finally updates the inode. That is four calls to `log_write()` for three blocks, as Figure 3 shows.

![Four log_write calls in order on the left: bitmap block 46 from balloc, the new data block from bzero, the same data block from writei, and inode block 34 from iupdate. On the right, the header's slots after the calls: slot 0 holds 46, slot 1 the data block, slot 2 block 34, so n = 3. The first, second and fourth calls draw arrows to new slots; the third call's arrow goes to slot 1, which is already taken, and is marked absorbed.](figures/absorption.svg)

*Figure 3. Writing `hi` into the new file: four calls to `log_write()`, three slots.*

A block that takes a new slot is pinned with `bpin()`, which raises its `refcnt` so that the caller's `brelse()` leaves it at 1 or more and `bget()` cannot recycle the buffer ([pinning](/xv6-disk-layout-and-buffer-cache) shows both functions). Until the commit, the pinned buffer is the only place where the new contents exist. The cache never writes a buffer back on its own, and the only calls to `bwrite()` in the kernel are in `log.c`. A changed block therefore cannot reach its home location before the transaction commits. This rule matters as much as the log itself: the log keeps only the new contents of a block, so a home block overwritten before the commit could not be put back after a crash.

The size check comes before the absorption loop. Once all 30 slots are used, even a call for a block that is already in the log panics, although it would need no new slot. In normal operation the reservation keeps `log.lh.n` far below 30.

<Quiz id="q3" />

## end_op(): the last operation commits {#end-op}

A system call closes its operation with `end_op()`. The first half decides whether this call must commit:

```c id="end-op-top-up"
void
end_op(void)
{
  int do_commit = 0;

  acquire(&log.lock);
  log.outstanding -= 1;
  if (log.committing)
    panic("log.committing");
  if (log.outstanding == 0) {
    do_commit = 1;
    log.committing = 1;
  } else {
    // begin_op() may be waiting for log space,
    // and decrementing log.outstanding has decreased
    // the amount of reserved space.
    wakeup(&log);
  }
  release(&log.lock);
```

From [kernel/log.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L154-L172).

`committing` cannot be set while this operation is still counted in `outstanding`: a commit starts only when `outstanding` reaches 0, and `begin_op()` admits nobody while it runs. The panic is a check of that invariant. If this was the last running operation, the process takes the job of committing and sets `committing` while it still holds the lock, so that every later `begin_op()` waits. Otherwise it calls `wakeup(&log)`, because its 10 reserved slots are free again and a waiting `begin_op()` may now fit.

The second half commits:

```c id="end-op-bottom-up"
  if (do_commit) {
    // call commit w/o holding locks, since not allowed
    // to sleep with locks.
    commit();
    acquire(&log.lock);
    log.committing = 0;
    log.ncommit += 1;
    wakeup(&log);
    release(&log.lock);
  }
}
```

From [kernel/log.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L174-L184), the end of [`end_op()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L154-L184).

`commit()` runs without `log.lock`. It writes blocks with `bwrite()`, and each write sleeps until the disk interrupt reports completion; a process may not sleep while it holds a spinlock, which `sched()` checks with its "sched locks" panic. The `committing` flag keeps other operations out instead. When the commit is done, the process clears the flag, counts the commit and wakes every process sleeping on `&log`: operations waiting in `begin_op()` and callers of `sync()`.

The process whose `end_op()` brings `outstanding` to 0 pays for the whole commit, and its system call returns only after the log and the home locations have been written. A call whose operation ends while others are still running returns at once. Its changes then exist only in pinned buffers and reach the disk when the last of the other operations ends. A program that needs its data on the disk before it continues calls [`sync()`](#sync).

## commit() in four steps {#commit}

`commit()` is the four steps of the [first section](#several-blocks), one function each:

```c id="commit-up"
static void
commit()
{
  if (log.lh.n > 0) {
    write_log();      // Write modified blocks from cache to log
    write_head();     // Write header to disk -- the real commit
    install_trans(0); // Now install writes to home locations
    log.lh.n = 0;
    write_head(); // Erase the transaction from the log
  }
}
```

Full function: [`commit()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L202-L212).

A transaction whose operations changed nothing, such as the one around `exec()`, skips all four steps. Step 1 copies each logged block from the cache into its slot:

```c id="write-log-up"
static void
write_log(void)
{
  int tail;

  for (tail = 0; tail < log.lh.n; tail++) {
    struct buf *to = bread(log.dev, log.start + tail + 1); // log block
    struct buf *from = bread(log.dev, log.lh.block[tail]); // cache block
    memmove(to->data, from->data, BSIZE);
    bwrite(to); // write the log
    brelse(from);
    brelse(to);
  }
}
```

Full function: [`write_log()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L187-L200).

The `bread()` of the home block is a hit on the pinned buffer, so it costs no disk read. The `bread()` of the slot reads the old slot contents from the disk if the slot is not cached, only for `memmove()` to overwrite them; the cache has no call that hands out an empty buffer without reading. Step 2 writes the header:

```c id="write-head-up"
static void
write_head(void)
{
  struct buf *buf = bread(log.dev, log.start);
  struct logheader *hb = (struct logheader *)(buf->data);
  int i;
  hb->n = log.lh.n;
  for (i = 0; i < log.lh.n; i++) {
    hb->block[i] = log.lh.block[i];
  }
  bwrite(buf);
  brelse(buf);
}
```

Full function: [`write_head()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L104-L116).

This `bwrite()` is the **commit point**. Before it, the header on the disk says $n = 0$, left so by the end of the previous commit, and a crash leaves the slots ignored however many of them were written. After it, the header lists every block, and all the slots it names already hold their data, because `write_log()` finished first. The order of the calls is also the order on the disk, since every `bwrite()` waits until the disk reports the write complete.

Step 3, [`install_trans(0)`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L67-L85), reads each slot and its home block, copies the slot into the home buffer, writes the home block with `bwrite()` and unpins it. During a normal commit both buffers already hold the same data, so the copy changes nothing; it exists for recovery at boot, where the slot on disk is the only copy. Step 4 sets `log.lh.n` to 0 and writes the header again, which ends the transaction on the disk.

![Four boxes in a row: write_log writing n slots, write_head writing the header with the block list, install_trans writing n home blocks, and write_head writing the header with n = 0. A dashed vertical line after the first write_head is labelled commit point. Under the first box: a crash here leaves the header at n = 0, so nothing happened. Under the third: a crash here finds the header listing the blocks, so boot replays them. Under each box its count of disk writes: n, 1, n, 1, summed as 2n + 2.](figures/commit-steps.svg)

*Figure 4. The four steps of `commit()` and the commit point, reached when the write of step 2 completes.*

A commit of $n$ blocks writes $n + 1 + n + 1 = 2n + 2$ blocks. The create of `f` logs 3 blocks and costs $2 \times 3 + 2 = 8$ writes. The whole command `echo hi > f` commits three transactions of 3, 3 and 2 blocks, which is $8 + 8 + 6 = 22$ block writes for 8 logged blocks, only 5 of them distinct. Writing every block twice, plus two header writes per commit, is the price of atomicity. Absorption and group commit reduce it.

> [!DEEPER] Going deeper
> **One block, two sectors.** The commit point relies on the header write being atomic. A virtio disk works in 512-byte sectors, and `virtio_disk_rw()` sends block $b$ as the two sectors starting at sector $2b$. The header uses only the first 124 bytes of its block, which lie in the first sector, so the commit is atomic as long as a single sector write is. xv6 assumes, as most file systems do, that a disk writes one sector entirely or not at all.
>
> **No write cache.** While it negotiates features with the device, the driver declines the virtio cache-flush feature; the change that added this line describes it as disabling writeback caching. A device that cannot be told to flush is expected to report a write complete only once it is on stable storage, so the order of the `bwrite()` calls is the order on the disk. File systems on disks with a write cache send explicit flush or force-unit-access commands around the commit record instead.
>
> **Redo only.** In database terms xv6's log is a redo log with a no-steal policy: uncommitted data never reaches a home location, so recovery never has to undo anything, only redo. Linux's ext4 journal (jbd2) adds a separate commit block with a checksum, writes the journal as a ring of many transactions, and copies blocks to their homes later in the background.


<Quiz id="q4" />

<Quiz id="q5" />

## Group commit {#group-commit}

`end_op()` commits only when no operation is running. The comment at the top of `log.c` gives the reason: there is then never any question of whether a commit might write the changes of a system call that has not finished. A consequence is that every operation that starts while another is still running joins the same transaction, and one commit carries all of them. This is **group commit**.

Figure 5 follows four processes that each create a file in the root directory. A, B and C start one after another and take the three places the reservation allows. D's `begin_op()` needs $0 + 4 \times 10 = 40$ slots and sleeps. A ends, having logged blocks 34, 47 and 33. Its `end_op()` wakes D, which now needs $3 + 3 \times 10 = 33$ and sleeps again. B ends: its blocks are the same three, all absorbed, so `log.lh.n` stays at 3. D needs $3 + 2 \times 10 = 23$ and starts. C and D end too, and D's `end_op()` brings `outstanding` to 0 and commits.

![A timeline with four lanes, A, B, C and D. A, B and C each start with begin_op one after another; D's begin_op starts later and sleeps, marked waiting, until B ends. A ends first, then B, then C, then D. A row under the lanes gives outstanding after each event: 1, 2, 3, then 2 when A ends, 1 when B ends, 2 when D starts, 1 when C ends and 0 when D ends. Another row gives lh.n: 3 after A and still 3 after B, C and D, because every create changes blocks 34, 47 and 33. At the right, one commit box: 3 blocks, 2 × 3 + 2 = 8 writes for four creates.](figures/group-commit.svg)

*Figure 5. Four creates in one transaction. D waits for room, then joins before the commit.*

The four creates commit with $2 \times 3 + 2 = 8$ writes. Committed one at a time they would cost $4 \times 8 = 32$. Group commit saves the two header writes of every commit it merges, and absorption across operations saves more: every create in the same directory changes the same directory block and the same parent inode, and creates of nearby inodes share an inode block.

Group commit also keeps the log from running out. Every operation that changes blocks adds to `log.lh.n` when it ends. Once enough have accumulated, `begin_op()` stops admitting newcomers, the running operations finish, the last one commits, and the log is empty again. The cost falls on the process that ends last, and on the waiters, whose system calls sleep through someone else's commit.

On one hart, transactions overlap whenever a process sleeps inside one, for example while `bread()` waits for the disk, and whenever a timer interrupt preempts a process that is between `begin_op()` and `end_op()`. The program below starts three children that each create four files in the root directory, on a kernel whose `commit()` prints a line per commit (the [patch](#watching) is shown in the next section).

<details><summary>Full program</summary>

```c title="together.c"
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

// Three children each create four files at the same time.
int
main(void)
{
  for (int c = 0; c < 3; c++) {
    if (fork() == 0) {
      char name[3] = {'a' + c, '0', 0};
      for (int i = 0; i < 4; i++) {
        name[1] = '0' + i;
        close(open(name, O_CREATE | O_WRONLY));
      }
      exit(0);
    }
  }
  for (int c = 0; c < 3; c++)
    wait(0);
  printf("12 files created\n");
  exit(0);
}
```

</details>

> [!REALRUN] On a real machine
> One run of `together` on one hart. Every run groups the operations differently, because timer interrupts and disk completions fall at different moments:
>
> ```text id="together-out"
> $ together
> commit: 1 ops, 4 log_writes, 3 blocks
> commit: 1 ops, 4 log_writes, 3 blocks
> commit: 1 ops, 4 log_writes, 3 blocks
> commit: 1 ops, 4 log_writes, 3 blocks
> commit: 1 ops, 4 log_writes, 3 blocks
> commit: 1 ops, 4 log_writes, 3 blocks
> commit: 6 ops, 12 log_writes, 3 blocks
> commit: 1 ops, 4 log_writes, 3 blocks
> commit: 1 ops, 4 log_writes, 3 blocks
> commit: 1 ops, 4 log_writes, 3 blocks
> 12 files created
> ```
>
> In this run most creates committed on their own, and one commit grouped several operations; other runs group more or fewer. Each create makes 4 calls to `log_write()`, so the 48 calls in the commits are the 12 creates, and the operation counts also include `close()` and `exit()` calls that changed nothing. However many operations a commit carries, it logs at most 4 blocks: the root directory's block 47, the root's inode in block 33, and the one or two inode blocks that receive the 12 new inodes.

The annotated xv6 site, xv6 line by line, shows the same code with notes: [begin_op()](xv6:kernel/log.c#begin_op), [log_write()](xv6:kernel/log.c#log_write), [commit()](xv6:kernel/log.c#commit) and a [concept page on journaling](xv6:concept/journaling), which leads on to the site's guided tour of the log and group commit.

<Quiz id="q6" />

## Watching every commit {#watching}

The traces in this chapter come from a kernel that counts, for every transaction, the calls to `begin_op()` and `log_write()`, and prints the counts with the number of slots used when `commit()` starts:

```diff id="commits-diff"
--- a/kernel/log.c
+++ b/kernel/log.c
@@ -49,2 +49,3 @@
 struct log log;
+static int nops, nwrites; // trace: operations and log_write calls
 
@@ -145,2 +146,3 @@
       log.outstanding += 1;
+      nops += 1;
       release(&log.lock);
@@ -205,2 +207,4 @@
   if (log.lh.n > 0) {
+    printk("commit: %d ops, %d log_writes, %d blocks\n", nops, nwrites,
+           log.lh.n);
     write_log();      // Write modified blocks from cache to log
@@ -211,2 +215,3 @@
   }
+  nops = nwrites = 0;
 }
@@ -232,2 +237,3 @@
     panic("log_write outside of trans");
+  nwrites += 1;
 
```

The counters need no lock of their own in `commit()`: while `committing` is set, no operation is running, so nobody calls `begin_op()` or `log_write()`. A small program, `big`, creates a file and fills it with one `write()` call of a given size:

```c title="big.c"
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define MAXBYTES 40000
char buf[MAXBYTES];

int
main(int argc, char *argv[])
{
  if (argc != 3 || atoi(argv[2]) < 0 || atoi(argv[2]) > MAXBYTES) {
    fprintf(2, "usage: big file bytes (at most %d)\n", MAXBYTES);
    exit(1);
  }
  int n = atoi(argv[2]);
  memset(buf, 'x', n);
  int fd = open(argv[1], O_CREATE | O_WRONLY);
  printf("write returned %d\n", write(fd, buf, n));
  close(fd);
  exit(0);
}
```

Booted with `make qemu CPUS=1`, the patched kernel runs four commands:

```text id="commits-out"
$ echo hi > f
commit: 1 ops, 5 log_writes, 3 blocks
commit: 1 ops, 4 log_writes, 3 blocks
commit: 1 ops, 2 log_writes, 2 blocks
$ sync
$ mkdir d
commit: 1 ops, 11 log_writes, 5 blocks
$ big b 10000
commit: 1 ops, 4 log_writes, 3 blocks
commit: 1 ops, 10 log_writes, 5 blocks
commit: 1 ops, 10 log_writes, 5 blocks
commit: 1 ops, 10 log_writes, 5 blocks
commit: 1 ops, 4 log_writes, 3 blocks
write returned 10000
```

Each line is one transaction:

- `echo hi > f` commits three times. The shell's `open()` creates `f` with 5 calls on blocks 34, 47 and 33; the extra calls rewrite inode block 34, once in `create()` and once for `O_TRUNC`. `echo` then writes `hi` with the 4 calls of Figure 3 and the newline with 2: the data block and the inode block. The `exec()` and the final `close()` and `exit()` change nothing, so their transactions print nothing.
- `sync` prints nothing. Its `exec()` and `exit()` change no block, and `sys_sync()` finds no operation running and no commit in progress, so it returns at once. On one hart with one command at a time, every transaction has already committed when the next command starts.
- `mkdir d` changes 5 blocks with 11 calls: the new inode's block, the bitmap block 46, the new directory's data block with its entries `.` and `..`, the root directory's block 47 and the root inode's block 33. More calls than `MAXOPBLOCKS` is no problem, because the reservation counts distinct blocks.
- `big b 10000` creates `b` (4 calls; `big` opens without `O_TRUNC`) and then writes 10000 bytes in four transactions, explained in the next section.

## The budget of one write() {#write-budget}

A single `write()` of 10000 bytes would change at least 10 data blocks, the bitmap and the inode, more than one operation may reserve. `filewrite()` therefore cuts a large write into pieces and wraps each piece in its own `begin_op()` and `end_op()`:

```c id="filewrite-loop-up"
    // write a few blocks at a time to avoid exceeding
    // the maximum log transaction size, including
    // i-node, indirect block, allocation blocks,
    // and 2 blocks of slop for non-aligned writes.
    int max = ((MAXOPBLOCKS - 1 - 1 - 2) / 2) * BSIZE;
    int i = 0;
    while (i < n) {
      int n1 = n - i;
      if (n1 > max)
        n1 = max;

      begin_op();
      ilock(f->ip);
      if ((r = writei(f->ip, 1, addr + i, f->off, n1)) > 0)
        f->off += r;
      iunlock(f->ip);
      end_op();

      if (r != n1) {
        // error from writei
        break;
      }
      i += r;
    }
    ret = (i == n ? n : -1);
```

From [kernel/file.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L149-L173), inside [`filewrite()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L134-L179).

The size of a piece comes from the reservation. Out of the 10 blocks, one goes to the inode and one to an indirect block, which `bmap()` changes when it allocates a block past the 12 direct ones. Two more cover a piece that does not start on a block boundary: it touches one block more than its length suggests, and that block may need a bitmap change too. Each remaining data block may need a bitmap block besides itself, so the rest is halved:

$$
\begin{aligned}
\text{max} &= \left\lfloor \frac{10 - 1 - 1 - 2}{2} \right\rfloor \times 1024\\
&= 3 \times 1024 = 3072 \text{ bytes.}
\end{aligned}
$$

The 10000-byte write becomes pieces of 3072, 3072, 3072 and 784 bytes. Each full piece allocates 3 new blocks in the direct part of the file. With absorption it logs 5 distinct blocks, the bitmap block, the 3 data blocks and the inode, out of 10 calls: 3 for each data block (the bitmap, zeroing the block, writing the data) and 1 for the inode. The last piece fills one more block and logs 3. A piece in the indirect part also logs the indirect block, 6 blocks in all, which still leaves 4 of the 10 slots unused.

Each piece takes the inode lock inside its transaction and releases it before `end_op()`. Between two pieces, another process may write the same file or read it, so a reader can see the first pieces of a large write without the rest. The order of the calls also matters: `begin_op()` comes before `ilock()`, so a process never sleeps in `begin_op()` while it holds an inode lock that the operations already running might need. Every path in the file system takes the two in this order.

Cutting a write into pieces has a second cost: a `write()` larger than 3072 bytes is not atomic as a whole. Each piece commits on its own, so a crash in the middle can leave the first pieces in the file and not the rest. The same holds when a piece fails. If `writei()` writes less than asked, because the disk is full or the file has reached its largest size, the loop stops and `write()` returns -1, although the pieces before it are already in the file and stay there. [Crash recovery](/xv6-crash-recovery) returns to what a crash leaves behind.

<Quiz id="q7" />

## sync(): waiting for the next commit {#sync}

`sync()` is system call number 22, the last entry of [the system-call table](/xv6-system-calls), and `user/sync.c` is a two-line program that calls it. It returns when every file-system operation that ended before the call has been committed:

```c id="sys-sync-up"
uint64
sys_sync(void)
{
  acquire(&log.lock);
  if (log.committing || log.outstanding > 0) {
    int n = log.ncommit + 1;
    while (log.ncommit < n) {
      sleep_prepare(&log);
      release(&log.lock);
      sleep();
      acquire(&log.lock);
    }
  }
  release(&log.lock);
  return 0;
}
```

Full function: [`sys_sync()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L246-L261). The annotated page is [sys_sync()](xv6:kernel/log.c#sys_sync).

If no operation is running and no commit is in progress, `sync()` returns at once: the last operation that ended found `outstanding` at 0 and committed before its system call returned, so nothing is waiting in the log. If a commit is in progress, it holds every operation that has ended, because `begin_op()` admitted nobody since it started, so `sync()` waits for that commit, the next increment of `ncommit`. If operations are running, the blocks of those that have already ended sit in `log.lh` and go to the disk with the next commit, which again is the next increment. Either way, waiting until `ncommit` passes its current value is enough.

`sys_sync()` does not call `begin_op()`. If it did, it would count as a running operation itself, and the commit it waits for could start only after its own `end_op()`, which comes after the wait. Its own count would keep `outstanding` above 0, so the test at the top would always send it into the wait, and the call would sleep forever every time, even with no other operation running.

<Quiz id="q8" />

## Lab: one transaction for a whole write {#lab}

The reservation trusts every operation to change at most 10 blocks. This lab removes the chunking from `filewrite()`, so that a whole `write()` becomes one transaction, and watches the promise break.

**Read.** [The piece loop](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L149-L173) in `filewrite()`, [the size check](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L228-L232) at the top of `log_write()` and [the indirect branch](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L437-L456) of `bmap()`.

**Run.** Add `big.c` from [Watching every commit](#watching) to `user/`, add `$U/_big\` to `UPROGS` in the `Makefile`, apply the commit trace to `kernel/log.c`, and boot with `make qemu CPUS=1`.

**Change.** Make the whole write one piece:

```diff id="onetxn-diff"
--- a/kernel/file.c
+++ b/kernel/file.c
@@ -152,3 +152,3 @@
     // and 2 blocks of slop for non-aligned writes.
-    int max = ((MAXOPBLOCKS - 1 - 1 - 2) / 2) * BSIZE;
+    int max = n;
     int i = 0;
```

**Observe.** Write 20000 bytes into one file and 40000 into another:

```text id="onetxn-out"
$ big b 20000
commit: 1 ops, 4 log_writes, 3 blocks
commit: 1 ops, 71 log_writes, 23 blocks
write returned 20000
$ big c 40000
commit: 1 ops, 4 log_writes, 3 blocks
panic: too big a transaction
```

The 20000-byte write succeeds as one transaction of 23 blocks: the bitmap block, 12 direct data blocks, the indirect block, 8 more data blocks and the inode. That is more than twice the 10 slots the operation reserved. Nothing complained, because no other operation was running to need the slots. With three writers at once, the transaction would have reached 30 slots and panicked inside one of them.

The 40000-byte write needs 40 data blocks. The slots fill in the order of the first `log_write()` of each block: the bitmap, 12 direct blocks, the indirect block, then one slot per further data block. When `bzero()` logs the 28th data block, all 30 slots are taken. The next call is `bmap()`'s `log_write()` of the indirect block, which records the 28th block's address. That block is already in the log, yet `log_write()` panics, because the size check runs before the absorption loop. The panic struck in the middle of a transaction, before any of its blocks reached the disk, so the file `c` exists, empty, from its own committed create.

**Check.** Undo the change and run `make qemu CPUS=1` again. The same command now commits 14 pieces of the write, the fifth of which, the first in the indirect part, logs 6 blocks:

```text id="check-out"
$ big c 40000
commit: 1 ops, 4 log_writes, 3 blocks
commit: 1 ops, 10 log_writes, 5 blocks
commit: 1 ops, 10 log_writes, 5 blocks
commit: 1 ops, 10 log_writes, 5 blocks
commit: 1 ops, 10 log_writes, 5 blocks
commit: 1 ops, 15 log_writes, 6 blocks
commit: 1 ops, 13 log_writes, 6 blocks
commit: 1 ops, 13 log_writes, 6 blocks
commit: 1 ops, 13 log_writes, 6 blocks
commit: 1 ops, 13 log_writes, 6 blocks
commit: 1 ops, 13 log_writes, 6 blocks
commit: 1 ops, 13 log_writes, 6 blocks
commit: 1 ops, 13 log_writes, 6 blocks
commit: 1 ops, 13 log_writes, 6 blocks
commit: 1 ops, 5 log_writes, 4 blocks
write returned 40000
```

**Problem.** In the unchanged kernel, why does the fifth piece make 15 calls to `log_write()` while the sixth makes only 13, although both log 6 blocks?

> [!SOLUTION] Show solution
>
> 1. Both pieces write 3072 bytes starting at a block boundary, so each covers 3 data blocks in the indirect part of the file: blocks 12 to 14 for the fifth piece and 15 to 17 for the sixth.
> 2. Each such data block costs 4 calls: `balloc()` logs the bitmap, `bzero()` logs the new block, `bmap()` logs the indirect block after storing the new address in it, and `writei()` logs the data. With the inode at the end, a piece makes $3 \times 4 + 1 = 13$ calls.
> 3. The fifth piece is the first to need the indirect block, so `bmap()` allocates it first: one more bitmap call and one call from `bzero()` for the indirect block, $13 + 2 = 15$.
> 4. The distinct blocks are the same for both: the bitmap, the indirect block, 3 data blocks and the inode, 6 in all.

The panic of the changed kernel struck in the middle of a transaction. [Crash recovery](/xv6-crash-recovery) takes up the general question: when the machine stops during an operation or a commit, what does the next boot find in the log, and what does it do with it?
