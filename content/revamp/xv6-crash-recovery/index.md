---
title: "The File System III: Crashes, Recovery and Orphan Inodes"
slug: "xv6-crash-recovery"
date: "2026-12-22"
updated: "2026-12-22"
description: "What xv6's disk holds when the machine stops at each point of a commit, why the header write is the commit point, how recover_from_log() replays a committed transaction at boot and why replaying it twice is safe, how ireclaim() frees files deleted while still open, and what the log does not protect."
tags: [xv6, risc-v, file-system, logging, crash-recovery, journaling, orphan-inodes, kernel]
series: "xv6"
series_order: 25
teaches: [xv6-crash-points, xv6-commit-point, xv6-recover-from-log, xv6-idempotent-replay, xv6-orphan-inodes-ireclaim, xv6-log-limits]
mentions: [consistency-checking, journaling]
prerequisites: [xv6-logging]
merged_from: []
---

A crash can stop xv6 between any two instructions. When it does, everything in memory is gone: the buffer cache, the in-memory log header, the inode table and every process. Only the blocks that reached the disk survive. [The previous chapter](/xv6-logging) built a log so that the blocks changed by one operation reach the disk together. This chapter checks that promise. It stops xv6 at each point of a commit and follows what the next boot does with the disk it finds, reads the recovery code that runs before the first user program, explains why running that code twice does no harm, and then turns to two things the log does not handle by itself: files deleted while still open, and guarantees that span more than one transaction.

The general problem and its classic remedies are in the operating systems series: [what a crash leaves behind](/free-space-performance-and-recovery#crash-consistency), [the consistency check](/free-space-performance-and-recovery#fsck) and [journaling](/free-space-performance-and-recovery#journaling). Here the subject is how xv6 implements the remedy and why each line of it is needed.

**Prerequisites:** [the log](/xv6-logging) for `begin_op()`, `end_op()`, `log_write()` and the four steps of `commit()`, and [the buffer cache](/xv6-disk-layout-and-buffer-cache#bread-brelse) for `bread()`, `bwrite()` and [pinned buffers](/xv6-disk-layout-and-buffer-cache#pinning).

## What a crash leaves on the disk {#crash-model}

To argue that xv6 survives every crash, we need a precise picture of what a crash does. xv6's design rests on three assumptions.

1. A crash loses all of memory and leaves the disk exactly as it was at that instant.
2. The disk writes a single 512-byte sector completely or not at all. The [commit point](#commit-point) section shows that this is all xv6 needs.
3. Writes reach the disk in the order xv6 issues them. `bwrite()` returns only after the disk has reported the write complete, and the log issues its next write only after that.

A small example shows what is at stake. A process appends `hello` to an empty file `f`. Three blocks change: the bitmap block 46, which marks a new data block as used; the new data block itself, say block 700, which receives the 5 bytes; and inode block 34, which holds `f`'s inode with its new size and the address 700 in its first block pointer. Suppose the kernel wrote these blocks straight to their homes, one after another, and the crash fell between two of the writes.

- If only block 46 reached the disk, block 700 is marked used, but no file owns it. It is leaked for good.
- If only block 34 reached the disk, `f` points at block 700 while the bitmap calls it free. A later allocation can hand block 700 to a second file, and the two files then share it.
- If only block 700 reached the disk, nothing refers to it and nothing is wrong, but the append is lost.

No order of the three writes is safe, just as for the create in [the log chapter's opening](/xv6-logging#several-blocks). The log removes these cases by writing none of the three home blocks until all three are safe in the log. Two rules from the previous chapter make that possible: only `log.c` calls `bwrite()`, and `log_write()` pins each changed buffer so that the cache cannot drop it before the commit ([log_write()](/xv6-logging#log-write) explains both). The rest of this chapter checks the claim at every instant of a commit.

## The commit and its crash points {#crash-points}

A file-system call ends with `end_op()`, and the last running call to end runs `commit()`:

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

[The log occupies](/xv6-disk-layout-and-buffer-cache#disk-layout) blocks 2 to 32: the header in block 2 and 30 slots in blocks 3 to 32. For the append of `hello`, the in-memory header lists the three blocks in the order `log_write()` first saw them: 46 from `balloc()`, 700 from zeroing the new block, and 34 from `iupdate()`. `commit()` then issues $2n + 2 = 8$ block writes for $n = 3$:

1. `write_log()` copies the three blocks into slots 3, 4 and 5.
2. `write_head()` writes block 2 with $n = 3$ and the list 46, 700, 34.
3. `install_trans(0)` writes blocks 46, 700 and 34 to their homes.
4. The second `write_head()` writes block 2 with $n = 0$.

The crash can come before, between or during any of these writes. Figure 1 marks six places, A to F.

![A time line running down the page with the writes of a three-block commit as five boxes: the system call, which only calls log_write; write_log writing slots 3, 4 and 5; write_head writing block 2 with n = 3; a dashed line marked commit point; install_trans writing blocks 46, 700 and 34; and write_head writing block 2 with n = 0. Six crash points are marked beside the boxes. A, during the system call: no write yet, the call never happened. B, during write_log: the header still says 0 and the slots are ignored. C, during the first write_head: the old header or the new one, nothing in between. D, during install_trans: the header says 3 and recovery replays all three blocks. E, before the clearing write_head: replayed again with the same result. F, after it: nothing to do. The part above the commit point is shaded gray, meaning a reboot finds the disk as before the call; the part below is shaded blue, meaning as after the call.](figures/commit-timeline.svg)

*Figure 1. The eight writes of a three-block commit and six crash points. A crash above the commit point leaves the disk as before the call; a crash below it leaves it as after the call.*

**A: during the system call.** The call has changed buffers in the cache and called `log_write()`, which only recorded block numbers and pinned the buffers. Nothing was written. After the reboot the file system is as it was before the call.

**B: during `write_log()`, or after it and before `write_head()`.** Some or all of slots 3 to 5 hold new blocks, but the header in block 2 still says $n = 0$, as the previous commit left it. Recovery reads $n = 0$ and ignores the slots, and the next commit overwrites them.

**C: during the first `write_head()`.** By the second assumption, block 2 holds either the old header with $n = 0$, which makes this case B, or the new one with $n = 3$, which makes it case D. There is no outcome in between.

**D: after the first `write_head()`, before or during `install_trans()`.** The header says 3, and the three slots hold the new blocks in full, because `write_log()` finished before `write_head()` began. Some home blocks may already be new and others still old. Recovery copies all three slots to their homes, and the append is complete.

**E: after `install_trans()`, before or during the second `write_head()`.** All three home blocks are new, and the header still says 3 (a torn second header write also leaves 3 or 0). Recovery copies the same three blocks home again, which changes nothing.

**F: after the second `write_head()`.** The header says 0 and the homes are new. There is nothing to do.

Figure 2 lists what the disk holds at each point.

![A table with one row per crash point, A to F, and columns for the header in block 2, the log slots 3, 4 and 5, the home blocks 46, 700 and 34, and the result after the reboot. A: header 0, slots old, homes old, before the call. B: header 0, slots 3 and 4 new and slot 5 old, homes old, before. C: header 0 or 3, slots new, homes old, either before or after. D: header 3, slots new, home 46 new and 700 and 34 old, after. E: header 3, slots new, homes new, after. F: header 0, slots new, homes new, after. New contents are shaded blue, old contents gray.](figures/log-states.svg)

*Figure 2. The disk at each crash point of the three-block commit. Only the header decides which way recovery goes.*

Every row ends with the file system either entirely before the call or entirely after it. That is what atomic means for a file-system call: its blocks change together, or none of them does. Note also what the table does not depend on. Recovery never looks at the home blocks or compares them with the slots; it reads one number, `n`, and acts on it.

<Quiz id="q1" />

## Why write_head() is the commit point {#commit-point}

One write separates the two outcomes. Before it, the slots are scratch space that recovery ignores. After it, they are a committed transaction that recovery must finish. `write_head()` copies the in-memory header, a count and a list of block numbers, into the buffer of block 2 and writes it:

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

Full function: [`write_head()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L104-L116). The comment above it in the source calls it "the true point at which the current transaction commits".

For this single write to be a clean switch, two things must hold.

**What the header vouches for is already on the disk.** The header says that slots 3 to 5 hold the new contents of blocks 46, 700 and 34. That must be true the moment the header lands. `write_log()` calls `bwrite()` for each slot, and `bwrite()` returns only when the disk has reported the write complete, so all three slots are on the disk before `write_head()` starts. This is the third assumption at work. A disk that acknowledged writes early and wrote them later in another order would break it, because the header could land before a slot.

**The header write cannot be half done in a way that matters.** A block is 1024 bytes, which the virtio disk stores as [two 512-byte sectors](/xv6-disk-layout-and-buffer-cache#disk-layout), so a crash could in principle write one sector of block 2 and not the other. The header is one `int` for `n` and 30 more for the list, $4 + 30 \times 4 = 124$ bytes, and all of it lies in the first sector (Figure 3). Either that sector was written and the whole new header is there, or it was not and the old one is. The second sector holds nothing that recovery reads. So xv6 needs only sector-sized atomic writes, which disks are designed to provide.

![A block of 1024 bytes drawn as two sectors of 512 bytes each. Top row, xv6's header: bytes 0 to 4 hold n, bytes 4 to 124 hold block[0] to block[29], and the rest of sector 0 and all of sector 1 are unused. Bottom row, a hypothetical header with 200 slots: sector 0 holds n and block[0] to block[126], and sector 1 holds block[127] to block[199], ending at byte 804. A torn write can update one sector and not the other.](figures/header-sectors.svg)

*Figure 3. The 124-byte header fits in the first sector. A 200-slot header would straddle two sectors.*

From the moment `write_head()` returns, the transaction will survive any later crash, although not one home block has been written yet. The caller of `commit()` still has work to do, but its result is decided.

**Problem.** Suppose `LOGBLOCKS` were 200, so that the header is $4 + 200 \times 4 = 804$ bytes, and that `NBUF` were raised with it so that the cache can pin that many buffers. A transaction of 150 blocks commits, and the power fails while block 2 is being written. The disk wrote the first sector of block 2 and not the second. What does recovery do?

> [!SOLUTION] Show solution
>
> 1. The first sector holds $512 / 4 = 128$ integers: `n` and the entries `block[0]` to `block[126]`.
> 2. Recovery therefore reads the new $n = 150$ and the new home numbers `block[0]` to `block[126]`.
> 3. The entries `block[127]` to `block[149]` lie in the second sector, which still holds whatever an earlier header left there, perhaps zeros.
> 4. `install_trans(1)` copies the 23 log blocks those entries describe to wrong home blocks (with zeros, 23 times over block 0), and the 23 blocks that should have changed keep their old contents.
>
> The header is no longer committed by one atomic write. xv6's header fits in one sector only because `LOGBLOCKS` is 30, and nothing checks it: `initlog()` panics only when the header fills a whole block, so this 200-slot kernel would boot without complaint. A design with a larger header would need a checksum over it, so that recovery can tell a torn header from a whole one.

> [!DEEPER] Going deeper
> **Write caches.** Most disks keep a volatile write cache and may report a write complete while the data is still in it, then write cached blocks out later in another order. Such a disk breaks the third assumption, so journaling file systems send a flush command, or a write with force-unit-access, around their commit record. xv6's virtio driver declines the [flush feature](xv6:kernel/virtio_disk.c#L89) during [feature negotiation](/xv6-virtio-queues#features) and simply treats a completed write as durable.
>
> **A commit record with a checksum.** Linux's ext4 journal, jbd2, writes a separate commit block after the logged blocks and, with journal checksums enabled, stores a checksum of the transaction in it. Recovery recomputes it and replays only a transaction whose commit block verifies, which also catches a torn or reordered write. xv6's commit record is the header itself and carries no checksum.

<Quiz id="q2" />

## recover_from_log() at boot {#recovery}

Recovery has to run before anything else uses the file system. It runs in [`fsinit()`](/xv6-disk-layout-and-buffer-cache#superblock), which the first process calls from [`forkret()`](/xv6-first-process#forkret) before it executes `/init`. [A process is needed](/xv6-first-process#fsinit) because reading the disk [sleeps until the disk interrupt arrives](/xv6-disk-request-end-to-end#sleep), which `main()` cannot do:

```c id="fsinit-up"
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

Full function: [`fsinit()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L41-L49).

At that moment the first process is the only process in the system. The other harts sit in their schedulers with nothing to run, and no system call can start until `/init` exists, so recovery has the disk to itself. `initlog()` checks that the header fits in a block, records where the log starts, and recovers at once:

```c id="initlog-up"
void
initlog(int dev, struct superblock *sb)
{
  if (sizeof(struct logheader) >= BSIZE)
    panic("initlog: too big logheader");

  initlock(&log.lock, "log");
  log.start = sb->logstart;
  log.dev = dev;
  recover_from_log();
}
```

Full function: [`initlog()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L54-L64).

```c id="recover-up"
static void
recover_from_log(void)
{
  read_head();
  install_trans(1); // if committed, copy from log to disk
  log.lh.n = 0;
  write_head(); // clear the log
}
```

Full function: [`recover_from_log()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L118-L125).

The function makes no decision of its own. [`read_head()`](xv6:kernel/log.c#read_head) copies the header from block 2 into `log.lh`. `install_trans(1)` copies the log block at `log.start + tail + 1` (slots 3, 4 and 5 for `tail` 0, 1 and 2) to block `log.lh.block[tail]` for every `tail` below `log.lh.n`, so with $n = 0$ its loop runs zero times. Finally the header is written with $n = 0$. A clean boot therefore costs one read and one write of block 2, and a boot after a crash in D or E costs $n$ more reads of slots, $n$ reads of home blocks and $n$ home writes.

```c id="install-trans-up"
static void
install_trans(int recovering)
{
  int tail;

  for (tail = 0; tail < log.lh.n; tail++) {
    if (recovering) {
      printk("recovering tail %d dst %d\n", tail, log.lh.block[tail]);
    }
    struct buf *lbuf = bread(log.dev, log.start + tail + 1); // read log block
    struct buf *dbuf = bread(log.dev, log.lh.block[tail]);   // read dst
    memmove(dbuf->data, lbuf->data, BSIZE); // copy block to dst
    bwrite(dbuf);                           // write dst to disk
    if (recovering == 0)
      bunpin(dbuf);
    brelse(lbuf);
    brelse(dbuf);
  }
}
```

Full function: [`install_trans()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L67-L85).

This is the same function the commit uses. The argument `recovering` changes two things. Recovery prints a line per block, which is where the `recovering tail` lines of the [lab](#lab) come from. It also skips `bunpin()`, because nothing pinned these buffers in this boot, and unpinning would drop a reference that was never taken. At boot the slot read by `bread()` comes from the disk and is the only copy of the new contents. Using one function for both paths means that the code which repairs the disk after a crash is the code that runs on every ordinary commit, and so it is well tested.

The log holds at most one transaction. `begin_op()` admits no operation while a commit runs, and a commit installs its blocks and clears the header before it ends. Recovery therefore never has to decide which of several transactions came first. Logs that keep many transactions in a ring, such as jbd2, must replay them in order.

`fsinit()` calls `ireclaim()` only after `initlog()`. The order matters for two reasons: `ireclaim()` must see the inodes as the replay left them, since a committed but uninstalled transaction may have changed an inode block, and it frees inodes with transactions of its own, which need a working log. The [orphans](#orphans) section reads it.

The annotated pages [recover_from_log()](xv6:kernel/log.c#recover_from_log) and [install_trans()](xv6:kernel/log.c#install_trans) on the xv6 site show the same code, and the site's [tour of crash recovery](https://xv6.jyotiprakash.org/tours/32-crash-recovery.html) follows one crash through it.

<Quiz id="q3" />

## Why replaying twice is safe {#idempotent}

Crash point E, and any crash during `install_trans()`, lead recovery to write blocks that may already hold their new contents. A crash can also strike during recovery itself. In each case recovery must still produce the right disk. It does, because replay is **idempotent**: replaying a committed transaction once, twice or ten times leaves the same disk.

The reason is what xv6 puts in the log. The comment at the top of `log.c` calls it "a physical re-do log containing disk blocks": each slot holds the complete new contents of one block, and `install_trans()` overwrites the home block with those contents. The result depends only on the slot, never on what the home block held before. Writing the same 1024 bytes to block 46 a second time leaves block 46 as it was after the first time.

A log of operations would not have this property for free. Suppose the log recorded "add 1 to the link count of inode 24" instead of the new inode block. A replay interrupted by a crash and then repeated would add 2. Such a log needs extra machinery, typically a sequence number stored in every block and compared on replay, so that each record is applied exactly once. Logging whole blocks costs log space and a second write of every block, but it needs none of that.

A crash during recovery is covered by the same rule. `recover_from_log()` clears the header only after `install_trans(1)` has written every block home. If the machine stops halfway through the replay, the header on disk still says 3, and the next boot starts the replay from the first slot again. Figure 4 follows one such history.

![Four columns show the three home blocks 46, 700 and 34 and the header at successive moments. Crash in install: block 46 new, 700 and 34 old, header n = 3. Recovery 1, crash again: the replay rewrote 46 and wrote 700, then the machine stopped; 46 and 700 new, 34 old, header still 3. Recovery 2 completes: it replays all three slots from the start; all three blocks new and the header cleared to 0. Commit with no crash: the same three new blocks and header 0, joined to the previous column by an equals sign. A note says each recovery copies every slot home again, and blocks already new are overwritten with the same contents, so the end state is the same.](figures/replay-idempotent.svg)

*Figure 4. Two crashes, one during the commit and one during recovery. Replaying from the start each time ends with the same disk as an uninterrupted commit.*

A redo log has a second requirement, and xv6 meets it in the buffer cache. Recovery can only redo: the log holds no copy of a block's old contents, so it cannot undo anything. Therefore no home block of an uncommitted transaction may reach the disk. If block 34 had been written home during the system call and the crash came at point B, recovery would see $n = 0$ and leave the new block 34 beside the old blocks 46 and 700, which is exactly the inconsistency of the opening example. The rule that only the log calls `bwrite()` prevents this: xv6's buffer cache [never writes a buffer back on its own](/xv6-disk-layout-and-buffer-cache#bread-brelse), it only discards it. [The pins](/xv6-disk-layout-and-buffer-cache#pinning) solve the opposite problem: they keep each changed buffer in the cache until `write_log()` has copied it, because a discarded buffer would take its change with it. Database texts call this combination a redo log with a no-steal policy.

> [!DEEPER] Going deeper
> **Sequence numbers.** Recovery schemes that log operations instead of blocks, such as ARIES in databases, store in every page the log sequence number of the last record applied to it. On replay a record is applied only if the page's number is older than the record's, which makes the replay idempotent again. Their reward is a much smaller log, and the ability to undo as well as redo, which lets them write uncommitted pages home early.
>
> **Why not undo?** An undo log would record old contents and let uncommitted blocks reach their homes early, freeing the cache. Each xv6 operation changes only a few blocks, so the buffers pinned until a commit are usually a small part of the 30-buffer cache, and xv6 keeps the simpler redo-only scheme. The margin is thin: a transaction that filled all 30 log slots would pin every buffer, and the next `bread()` of a block not in the cache [would panic](/xv6-disk-layout-and-buffer-cache#pinning).

<Quiz id="q4" />

## Orphan inodes and ireclaim() {#orphans}

A crash can also leave a problem behind when every transaction committed correctly: a file that was deleted while a process still had it open.

An inode carries two counts. `nlink`, stored on disk, counts the directory entries that name the inode. `ref`, kept only in memory, counts the references to its in-memory copy: open files, current directories, and kernel code in the middle of using it. [ref and nlink](/xv6-inodes#ref-nlink) in the inode chapter explains both in full. `unlink()` removes a name and lowers `nlink`. When `nlink` reaches 0 the file has no name left, but its inode and data blocks cannot be freed while some process still has the file open, because that process may go on reading and writing it. The freeing happens in [`iput()`](/xv6-inodes#iput), when the last reference goes away:

```c id="iput-up"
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

  ip->ref--;
  release(&itable.lock);

  if (last)
    ifree(dev, inum); // now clear type on disk: inum becomes allocatable
}
```

From [kernel/fs.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L357-L378), the end of [`iput()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L349-L378).

When the last reference to an inode with no links is dropped, [`itrunc()`](/xv6-inodes#itrunc) frees the data blocks and writes the inode back with size 0, and `ifree()` then sets the type on disk to 0, which makes the inode number free:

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

All of this happens inside the caller's transaction, which is why every call to `iput()` must sit between `begin_op()` and `end_op()`, and why `close()` and `exit()` open transactions.

Now let the machine crash between the `unlink()` and the last `close()`. Both the unlink and every write committed correctly, yet the disk holds an inode with a nonzero type, `nlink` 0 and allocated data blocks. No directory names it, and nothing will ever call `iput()` on it, because the processes and their references died with memory. Such an inode is an **orphan**. The log cannot prevent it: the freeing was waiting on state that existed only in memory. A consistency check would report it as an unattached inode. xv6 cleans up at boot instead:

```c id="ireclaim-up"
void
ireclaim(int dev)
{
  for (int inum = 1; inum < sb.ninodes; inum++) {
    struct inode *ip = 0;
    struct buf *bp = bread(dev, IBLOCK(inum, sb));
    struct dinode *dip = (struct dinode *)bp->data + inum % IPB;
    if (dip->type != 0 && dip->nlink == 0) { // is an orphaned inode
      printk("ireclaim: orphaned inode %d\n", inum);
      ip = iget(dev, inum);
    }
    brelse(bp);
    if (ip) {
      begin_op();
      ilock(ip);
      iunlock(ip);
      iput(ip);
      end_op();
    }
  }
}
```

Full function: [`ireclaim()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L388-L408).

`ireclaim()` reads every on-disk inode, numbers 1 to 199 of the 200 ([inode 0 is never used](/xv6-disk-layout-and-buffer-cache#find)). After a reboot nothing has any file open, so an inode in use with no links can only be an orphan. For each one it takes an in-memory reference with `iget()`, which sets `ref` to 1 without reading the disk. `ilock()` then reads the inode from disk and sets `valid`, which `iput()`'s test needs; without it, `iput()` would not trust `nlink` and would free nothing. The final `iput()` sees `ref` 1, `valid` 1 and `nlink` 0, so it frees the blocks and the inode, all within one transaction per orphan.

The test relies on one more property of the rest of the file system: no committed state has a fresh inode with a type and no link. `create()` allocates the inode with `ialloc()`, which writes the type, and sets `nlink` to 1 in the same transaction, so a crash in the middle of a create leaves neither change on the disk. Figure 5 shows both ways an orphan can end.

![A state diagram of one inode. In use: nlink 1, ref 1. An arrow labelled unlink() while open leads to Orphan: nlink 0, ref 1. From there two arrows. Left, labelled last close(): iput(), where itrunc() frees the blocks and ifree() frees the inode. Right, labelled power fails: on disk the inode has type file, nlink 0 and its blocks still allocated; an arrow leads to next boot, where ireclaim() frees it. Both paths end in Free: type 0, blocks free.](figures/orphan-lifecycle.svg)

*Figure 5. An inode unlinked while open. The last iput() frees it, or, after a crash, ireclaim() does at the next boot.*

The following program makes an orphan on purpose. It creates `tmp`, writes 10 bytes, unlinks it, prints what `fstat()` reports, and leaves behind a child process that holds the file open:

```c title="orphan.c"
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int
main(void)
{
  struct stat st;
  int fd = open("tmp", O_CREATE | O_RDWR);

  write(fd, "some data\n", 10);
  unlink("tmp");
  fstat(fd, &st);
  printf("inode %d: nlink %d, size %d, still open\n", st.ino, st.nlink,
         (int)st.size);
  if (fork() == 0) {
    for (;;)
      pause(100); // the child keeps the file open
  }
  exit(0);
}
```

Saved as `user/orphan.c`, with `$U/_orphan\` added to `UPROGS` in the `Makefile`, it runs on an unchanged kernel booted with `make qemu CPUS=1`:

```text id="orphan-boot1"
$ orphan
inode 25: nlink 0, size 10, still open
$
```

Every system call of the program committed, and the file is now nameless but alive. Quit QEMU with [Ctrl-a x](/riscv-toolchain-and-qemu-setup#quitting), which is a crash as far as the disk can tell, and boot again:

```text id="orphan-boot2"
xv6 kernel is booting

ireclaim: orphaned inode 25
init: starting sh
$
```

No `recovering` line appears, because the log was empty. `ireclaim()` found inode 25 with no links and freed it and its data block before `init` started.

xv6 ships its own tests of these paths. `user/forphan.c` makes an orphaned file in the same way, and `user/dorphan.c` an orphaned directory: it creates `dd`, changes into it and removes `../dd`, so that only its current-directory reference keeps the directory alive. The [Python test script](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/test-xv6.py#L131-L196) in the top directory of the source, which drives QEMU without a person at the keyboard, has a `crash` mode that runs each program until it prints its `wait` line, kills QEMU, boots again and waits for a line starting with `ireclaim`. The same mode first runs a log test: `logstress f0 f1 f2 f3 f4 f5` starts 6 processes that each write a file, QEMU is killed after 2 seconds, and the next boot must print a `recovering` line. A kill may land between commits, when the log is empty, so the script tries up to 20 times.

> [!DEEPER] Going deeper
> **An orphan without a crash.** An earlier `iput()` wrote type 0 to the disk inode inside the `if (last)` block, before it decremented `ref` and without `itable.lock` held. In that gap another process's `ialloc()` could find the inode free and claim it, and its `iget()` would find the old in-memory entry still holding the same number and raise `ref` to 2. If that process then unlinked its new file, its own `iput()` saw `ref` 2 and freed nothing, and the first `iput()` then dropped `ref` to 0 without freeing anything either. The disk was left with an orphan made without any crash. The current code records `dev`, `inum` and the decision `last` while it holds `itable.lock`, decrements `ref`, and only then calls `ifree()`, so the number cannot be handed out while this reference still exists. Because `ip` may be recycled for another inode once `ref` is 0, `ifree()` takes the saved `dev` and `inum` rather than `ip`.
>
> **Real file systems.** ext4 keeps an orphan list anchored in its superblock: an inode unlinked while open joins the list in the unlink's transaction and leaves it when it is finally freed. Recovery walks the list instead of reading every inode, which matters when there are millions. xv6, with 199 usable inodes in 13 blocks, can afford to read them all on every boot.

<Quiz id="q5" />

## What the log does not protect {#limits}

The log makes each transaction atomic. Three stronger guarantees are easy to assume, and xv6 gives none of them.

**"A `write()` is atomic."** One operation may change at most `MAXOPBLOCKS`, 10, blocks, but a single `write()` can ask for far more. `filewrite()` therefore cuts a large write into pieces of at most 3072 bytes, a budget worked out in [the log chapter](/xv6-logging#write-budget), and runs each piece as an operation of its own, from `begin_op()` to `end_op()`. When no other process is using the file system, each piece commits before the next begins.

A write of 8000 bytes to an empty file becomes three transactions, of 3072, 3072 and 1856 bytes. If the machine crashes after the second has committed, the file holds the first 6144 bytes after the reboot, with a size of 6144, because each piece's `writei()` updated the size inside its own transaction. The program never learned how far its call got, since `write()` did not return. Each piece is atomic, but the call as a whole can be cut short (Figure 6).

![A bar of 8000 bytes with marks at 0, 3072, 6144 and 8000, split into piece 1, piece 2 and piece 3. Under them three transaction boxes: T1, 3072 bytes, commits; T2, 3072 bytes, commits; T3, 1856 bytes, no commit. A red dashed line marks the crash after T2. After the reboot the file holds 6144 bytes, with size 6144, and the last 1856 bytes are lost. A note says write() never returned, yet two of its three transactions are on the disk.](figures/write-chunks.svg)

*Figure 6. One write() of 8000 bytes is three transactions. A crash after the second leaves the first 6144 bytes.*

**"A program's file operations are atomic together."** Each system call is one or more transactions, and nothing ties two calls together. xv6 has no rename system call. Moving a file is a [`link()`](/xv6-directories-and-paths#link) followed by an [`unlink()`](/xv6-directories-and-paths#unlink), two transactions, and a crash between them leaves the file with both names. The [lab](#lab) loses a newline the same way.

**"When `write()` returns, the data is on the disk."** That is true only when the call's `end_op()` was the last outstanding one. With [group commit](/xv6-logging#group-commit) the commit runs when the last running file-system operation ends. While another process is inside an operation, `end_op()` only lowers the count and returns, and a crash before that other operation ends loses the write although it returned. A program that needs its data on the disk calls [`sync()`](/xv6-logging#sync), which returns only when every operation that ended before the call has been committed.

> [!DEEPER] Going deeper
> **Data is logged too.** xv6 sends file data through the log like metadata: the data block of the `hello` example was a slot of the transaction. After a crash, a file never shows a newly allocated block full of stale bytes from an earlier file. ext4's default ordered mode logs only metadata and instead writes data blocks home before committing the metadata that points at them, which halves the data writes. Its journal mode logs data as xv6 does.
>
> **The disk itself.** The log assumes the disk returns what was written. A sector that decays, a firmware bug or a misdirected write goes unnoticed, because xv6 stores no checksums on its blocks. File systems such as ZFS and btrfs checksum every block for that reason.

<Quiz id="q6" />

<Quiz id="q7" />

## Lab: crash a commit and watch the replay {#lab}

This lab puts a crash at point D on purpose and boots a second time on the same disk image.

**Read.** [`commit()`](xv6:kernel/log.c#commit), [`recover_from_log()`](xv6:kernel/log.c#recover_from_log) and [`install_trans()`](xv6:kernel/log.c#install_trans), and the [`echo` program](xv6:user/echo.c#main), which writes each argument and the final newline with separate `write()` calls.

**Change.** Patch a `panic()` into `commit()` right after the first `write_head()`. The test of the process name limits the crash to a commit made by `echo`, so that the commits made while the system boots and while the shell creates the file go through:

```diff id="crash-after-diff"
--- a/kernel/log.c
+++ b/kernel/log.c
@@ -6,6 +6,7 @@
 #include "sleeplock.h"
 #include "fs.h"
 #include "buf.h"
+#include "proc.h"
 
 // Simple logging that allows concurrent FS system calls.
 //
@@ -205,6 +206,8 @@
   if (log.lh.n > 0) {
     write_log();      // Write modified blocks from cache to log
     write_head();     // Write header to disk -- the real commit
+    if (strncmp(myproc()->name, "echo", 16) == 0)
+      panic("crash after write_head");
     install_trans(0); // Now install writes to home locations
     log.lh.n = 0;
     write_head(); // Erase the transaction from the log
```

**Run.** Remove any old disk image with `rm -f fs.img`, so that the file numbers match a fresh disk, boot the patched kernel with `make qemu CPUS=1`, and run one command:

```text id="after-boot1"
$ echo hello > f
panic: crash after write_head
```

The shell forks a child, and the child, still named `sh`, opens `f` with `O_CREATE`. Creating the file is a transaction of its own, and it commits normally. The child then executes `echo`, which takes the program's name, and `echo`'s first `write()` puts `hello` into the file. That is the three-block transaction of this chapter: the bitmap block, a new data block and `f`'s inode block. `commit()` writes the three slots and the header, then panics before installing anything.

**Observe.** Quit QEMU with Ctrl-a x and run `make qemu CPUS=1` again. Nothing that `fs.img` is built from has changed, so `make` keeps the disk image as the crash left it.

> [!REALRUN] On a real machine
> The second boot of the patched kernel under QEMU with one hart:
>
> ```text id="after-boot2"
> xv6 kernel is booting
>
> recovering tail 0 dst 46
> recovering tail 1 dst 973
> recovering tail 2 dst 34
> init: starting sh
> $ cat f
> hello$
> ```
>
> The data block in the second `recovering` line depends on the sizes of the programs that `mkfs` copied onto the disk, and so on the compiler that built them.

Recovery found $n = 3$ and copied the three slots home in the order the header lists them: the bitmap block 46, the file's data block, and inode block 34. With 16 inodes per block and inodes 1 to 22 taken by [the root directory, the README and the 20 user programs](/xv6-disk-layout-and-buffer-cache#mkfs), `init` creates the console device as inode 23 on the first boot and `f` gets inode 24, which lies in block $24 / 16 + 33 = 34$ (integer division).

`cat` prints `hello`, and the shell's prompt follows on the same line, because the file has no newline. `echo` writes its argument and the newline with two `write()` calls, and the second call, a transaction of its own, never ran. The log made the first call atomic; it promises nothing about a sequence of calls.

**Check.** Move the two added lines above `write_head()`, change the message to `crash before write_head`, rebuild, and repeat both boots from a fresh image. The crash now comes at point B: the slots hold the new blocks in full, but the header on disk still says 0. The second boot prints no `recovering` line, and the file is there but empty:

```text id="before-boot2"
$ cat f
$
```

The create committed before the crash, so `f` exists. The append was in the log but never committed, so recovery ignored it.

<Quiz id="q8" />

Recovery has now been seen from the log's side and from the inode's. [The inode chapter](/xv6-inodes) opens the inode layer itself: `iget()`, `ilock()` and `iput()` in full, and the `ref` and `nlink` counts that decided above when a file becomes an orphan.
