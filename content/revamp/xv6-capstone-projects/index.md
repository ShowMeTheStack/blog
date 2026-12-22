---
title: "Capstone Projects on xv6"
slug: "xv6-capstone-projects"
date: "2026-12-22"
updated: "2026-12-22"
description: "How to choose, plan and test a substantial xv6 project, with one project, files larger than xv6 allows, carried from a failing test to a finished change, and the design questions behind symbolic links, rename, mmap, kernel threads, signals, drivers and lock contention."
tags: [xv6, risc-v, capstone, projects, file-system, threads, signals, mmap, kernel]
series: "xv6"
series_order: 39
teaches: [xv6-capstone-shape, xv6-capstone-bigfile-worked, xv6-capstone-options]
mentions: [indexed-allocation, mmap, kernel-level-threads, futex]
prerequisites: [xv6-on-real-hardware]
merged_from: []
---

The labs before this chapter each changed one mechanism along a path the lab laid out. A capstone project asks for the same skills with the path left to you. You pick a feature xv6 lacks, plan it as a series of milestones that each end in a passing test, build it over a few weeks, and explain it to other people.

This chapter first describes the shape such a project takes and the projects that fit xv6 well. It then carries one project, files larger than xv6 allows, from the test that fails on the unmodified kernel to the finished change, so that you can see the shape the other projects should take. The remaining sections show, for each other project, where the change starts in the code and which part is hard. The lab at the end finds and fixes the bug the worked project leaves behind.

**Prerequisites:** the chapters on [inodes](/xv6-inodes), [the log](/xv6-logging), [the trampoline](/xv6-trampoline-and-uservec) and [usertrap()](/xv6-usertrap-and-return), the two lab chapters on [system calls and scheduling](/xv6-labs-system-calls-and-scheduling) and [virtual memory](/xv6-labs-virtual-memory), and [the port to a real board](/xv6-on-real-hardware).

## How a capstone project is shaped {#shape}

A course that ends with a capstone usually asks for four things: a one-page proposal, approved before the work starts; the source in a git repository, with a README that says how to build and run it; a report of 3 to 5 pages on the design, the difficulties and what you learned; and a 10-minute live demonstration. A typical estimate is 20 to 30 hours of work spread over two or three weeks.

The proposal is where most projects succeed or fail. It names the feature, the interface a user program sees (the new system calls, their arguments, and what they return on error), the files you expect to change, and what you will leave out. It also lists the milestones. A milestone is a change you can test on its own, and its test is written first:

1. **Milestone 0** is a user program that shows the missing feature or the limit on the unmodified kernel. It fails now and must pass at the end.
2. **Milestone 1** is the smallest change that makes the simplest case of that test pass.
3. **The middle milestones** handle the edge cases one at a time: boundaries, error returns, running out of a resource, two processes at once. Each gets its own test.
4. **The last milestone** is about regressions. The existing [usertests](/xv6-workbench#tests) still pass, and running your own test many times in a row loses no memory or disk blocks.

Commit after every milestone. When something breaks two milestones later, `git bisect` finds the commit that broke it in a few steps, and small commits make the report easy to write. The tools from [the workbench chapter](/xv6-workbench), `printk()`, Ctrl-P and gdb over a socket file, are all you need for debugging.

Keep the scope small. A modest feature that works, with tests that show it works, makes a better project than an ambitious one that does not boot. This holds most of all for work on real hardware, where a single bug that leaves the board silent can take a weekend to find.

![A column of six boxes joined by arrows: the proposal (interface, files, milestones, what is left out); milestone 0, a test that fails on the unmodified kernel; milestone 1, the simplest case passes; the edge-case milestones (boundaries, errors, exhaustion); the regression milestone (usertests pass and repeated runs leak nothing); and the report with the live demonstration. Every milestone box ends with one commit.](figures/milestones.svg)

*Figure 1. The shape of a capstone project. Every milestone ends with a passing test and one commit.*

## Choosing a project {#options}

Capstone lists usually offer four kinds of project. The first is porting xv6 to [a real RISC-V board](/xv6-on-real-hardware#boards). The second is adding a significant feature to xv6 itself. The third is writing a small kernel from scratch, and the fourth is contributing a patch to a RISC-V tool such as QEMU, Spike or the GNU toolchain. Most of this chapter is about the second kind, because it fits the time best and builds most directly on the code you have read. The other three are described in [the last section](#beyond).

A good feature project changes one subsystem deeply. The table lists the classic choices, where each starts in the code, and which part usually takes the most time. On [xv6, line by line](https://xv6.jyotiprakash.org/), the pages on [the block map](xv6:concept/indexed-allocation), [hard and soft links](xv6:concept/hard-vs-soft-links), [directory operations](xv6:concept/directory-operations) and [the buffer cache](xv6:concept/buffer-unified-cache) lead to the labs that start the larger-files, symbolic-link, rename and lock projects; the mmap, threads, sigalarm, e1000 and swap labs are in the site's list of labs.

| Project | Starts in | Hard part |
|---|---|---|
| Larger files | `bmap()`, `itrunc()` | two levels |
| Symbolic links | `sys_open()` | loops, locks |
| `rename` | `sys_link()` | atomicity |
| `mmap` | `usertrap()` | write-back |
| Kernel threads | `kfork()` | trapframes |
| Signals | `usertrap()` | the return |
| A network driver | `virtio_disk.c` | testing |
| Lock contention | `bget()`, `kalloc()` | deadlock |
| Swapping | `kalloc()` | the victim |

One suggestion that appears on some project lists is a buffer cache with LRU replacement. xv6 already has one: [bget()](xv6:kernel/bio.c#bget) recycles the least recently used free buffer, scanning its list from the tail, and [brelse()](xv6:kernel/bio.c#brelse) moves every released buffer to the head, as [the buffer-cache chapter](/xv6-disk-layout-and-buffer-cache#lru-ring) shows. The project that remains in this area is a cache with a hash table and one lock per bucket, so that processes reading different blocks stop waiting for the same lock.

![Four subsystem boxes in a two by two grid. File system: larger files, symbolic links, rename. Devices and locks: a network driver, a hashed buffer cache, a per-CPU allocator. Memory: mmap and swapping. Processes and traps: signals. A box for kernel threads hangs below Memory and Processes and traps, joined to both. At the bottom a dashed strip lists the projects that leave xv6 itself: a real board, a kernel from scratch, a patch to a RISC-V tool.](figures/project-map.svg)

*Figure 2. Where the projects change xv6. The strip at the bottom holds the three kinds of project that leave xv6 itself.*

<Quiz id="q1" />

## Milestone 0: a test that fails {#bigfile-test}

The rest of this section and the next three carry one project through its milestones. xv6 files are small. An inode holds 12 direct block numbers and one indirect block of 256 more, so a file has at most $12 + 256 = 268$ blocks of 1024 bytes, or 274432 bytes, as [the inode chapter](/xv6-inodes#max-size) works out. The limit comes from these definitions:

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
```

Source: [`kernel/fs.h:26-39`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.h#L26-L39).

Milestone 0 is a test program. It writes $n$ blocks of 1024 bytes, stamps each block with its own number, and stops at the first write that fails. Then it reads the file back, counts the blocks whose stamp is wrong, and removes the file. Checking the contents matters. A broken `bmap()` that returns the same disk block for two file blocks still lets every write succeed, and only the read-back notices that one block holds the stamp of another.

```c id="maxfile.c" title="user/maxfile.c"
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int buf[256]; // one 1024-byte block

int main(int argc, char *argv[])
{
  int n = argc > 1 ? atoi(argv[1]) : 1000, b, bad = 0;
  int fd = open("big", O_CREATE | O_WRONLY);
  for (b = 0; b < n; b++) {
    buf[0] = b; // stamp each block with its number
    if (write(fd, buf, sizeof(buf)) != sizeof(buf))
      break;
  }
  close(fd);
  fd = open("big", O_RDONLY);
  for (int i = 0; i < b; i++)
    if (read(fd, buf, sizeof(buf)) != sizeof(buf) || buf[0] != i)
      bad++;
  close(fd);
  unlink("big");
  printf("wrote %d of %d blocks, %d read back wrong\n", b, n, bad);
  exit(0);
}
```

Added to `UPROGS` in the Makefile as `$U/_maxfile\` and run on the unmodified kernel, it stops at the limit:

```text id="stock-out"
$ maxfile 1000
wrote 268 of 1000 blocks, 0 read back wrong
```

The next write would end past `MAXFILE * BSIZE`, so [writei()](xv6:kernel/fs.c#writei) returns -1 before it allocates anything. The goal of the project is for the same command to print `wrote 1000 of 1000 blocks`.

## The layout: a doubly indirect block {#bigfile-layout}

The design gives up one direct entry for a doubly indirect one. Entries 0 to 10 of `addrs` stay direct, entry 11 names the single indirect block, and entry 12 names a block of 256 block numbers, each of which names an indirect block of 256 data blocks. Figure 3 shows the two layouts.

Adding a fourteenth entry looks simpler, but then the on-disk inodes would no longer pack evenly into blocks. A `dinode` has four shorts and one `uint`, 12 bytes, plus 13 entries of 4 bytes, so it is $12 + 13 \times 4 = 64$ bytes, and 16 of them fill a 1024-byte block. With 14 entries it would be 68 bytes, and 1024 is not a multiple of 68. Some inodes would then straddle two blocks, which the inode code never expects, and [mkfs checks for exactly this](xv6:mkfs/mkfs.c#L88) with an assertion that would fail.

With 11 direct entries, the largest file becomes

$$
11 + 256 + 256^2 = 65803 \text{ blocks,}
$$

which is 67382272 bytes, a little over 64 MiB.

![Two rows of 13 inode entries, numbered 0 to 12. Top, the unmodified inode: entries 0 to 11 are direct and hold file blocks 0 to 11, and entry 12 points to an indirect block for file blocks 12 to 267. Bottom, the new inode: entries 0 to 10 are direct and hold file blocks 0 to 10, entry 11 points to an indirect block for file blocks 11 to 266, and entry 12 points to a doubly indirect block with 256 entries. Its first entry points to an indirect block for file blocks 267 to 522, its second to one for 523 to 778, and 254 more reach file block 65802.](figures/block-map.svg)

*Figure 3. The inode's 13 entries before and after the change. Both inodes are 64 bytes.*

The header change follows. The in-memory inode in `kernel/file.h` gets the same `addrs[NDIRECT + 2]`, and the patch also raises `FSSIZE`, the size of the disk image in blocks, from 2000 to 4000, for a reason the lab at the end of the chapter explains.

```diff id="fsh-diff"
--- a/kernel/fs.h
+++ b/kernel/fs.h
@@ -25,5 +25,6 @@
 
-#define NDIRECT   12
+#define NDIRECT   11
 #define NINDIRECT (BSIZE / sizeof(uint))
-#define MAXFILE   (NDIRECT + NINDIRECT)
+#define NDINDIRECT (NINDIRECT * NINDIRECT)
+#define MAXFILE   (NDIRECT + NINDIRECT + NDINDIRECT)
 #define NLINK_MAX 32767 // nlink is a short; refuse links past its maximum
@@ -37,3 +38,3 @@
   uint size;               // Size of file (bytes)
-  uint addrs[NDIRECT + 1]; // Data block addresses
+  uint addrs[NDIRECT + 2]; // Data block addresses
 };
```

The new layout changes the format on disk, so an old `fs.img` cannot be used with the new kernel. `make` rebuilds the image, because `mkfs` includes `fs.h`.

<Quiz id="q2" />

## Milestone 1: bmap() with two levels {#bigfile-bmap}

The single-indirect case of [bmap()](xv6:kernel/fs.c#bmap), read line by line in [the inode chapter](/xv6-inodes#bmap), reads the indirect block, looks up one entry, and allocates a data block if the entry is empty. The doubly indirect case does that twice, so the patch first moves the work into a helper, `ientry`:

```diff id="ientry-diff"
+// Return entry i of indirect block blk, allocating a block
+// for that entry if it is empty. Returns 0 if out of disk space.
+static uint
+ientry(uint dev, uint blk, uint i)
+{
+  struct buf *bp = bread(dev, blk);
+  uint *a = (uint *)bp->data;
+  uint addr = a[i];
+  if (addr == 0) {
+    addr = balloc(dev);
+    if (addr) {
+      a[i] = addr;
+      log_write(bp);
+    }
+  }
+  brelse(bp);
+  return addr;
+}
```

The new branch of `bmap()` takes the file block number that remains after the direct and single-indirect ranges. Its quotient by 256 picks the indirect block and its remainder picks the entry:

```diff id="bmap-diff"
@@ -454,7 +473,21 @@
     brelse(bp);
     return addr;
   }
+  bn -= NINDIRECT;
 
+  if (bn < NDINDIRECT) {
+    if ((addr = ip->addrs[NDIRECT + 1]) == 0) {
+      addr = balloc(ip->dev);
+      if (addr == 0)
+        return 0;
+      ip->addrs[NDIRECT + 1] = addr;
+    }
+    addr = ientry(ip->dev, addr, bn / NINDIRECT);
+    if (addr == 0)
+      return 0;
+    return ientry(ip->dev, addr, bn % NINDIRECT);
+  }
+
   panic("bmap: out of range");
 }
 
```

Take file block 999, the last one `maxfile 1000` writes. It lies past the first $11 + 256 = 267$ blocks, so `bn` becomes $999 - 267 = 732$. Entry $\lfloor 732 / 256 \rfloor = 2$ of the doubly indirect block names the third indirect block below it, and entry $732 \bmod 256 = 220$ of that block names the data block.

Three properties of this code are worth checking in a review. Each call of `ientry` releases its index block before the next one reads, so the code never holds two index blocks at once; while it holds one, `balloc()` briefly locks a bitmap block and then the new block, exactly as the original single-indirect path does. A failed `balloc()` returns 0 at every level, so a full disk makes `writei()` stop early instead of panicking. And every block the code changes goes through `log_write()`, while the new `addrs` entry reaches the disk through the `iupdate()` at the end of `writei()`, so the change stays inside the caller's transaction.

A test for this milestone should cross every boundary of the layout: file blocks 10 and 11, where the direct range ends; 266 and 267, where the doubly indirect range begins; and 522 and 523, where the second indirect block below it begins. `maxfile 1000` crosses all of them. On the patched kernel:

```text id="big-out"
$ maxfile 1000
wrote 1000 of 1000 blocks, 0 read back wrong
```

The milestone 0 test now passes, boundaries included, but the project is not finished. Nothing yet frees the blocks below the doubly indirect entry, and the lab at the end of the chapter finds that bug with a test.

> [!DEEPER] Going deeper
> **Does one write still fit in one transaction?** [filewrite()](xv6:kernel/file.c#filewrite) splits a large write into chunks of $((10 - 1 - 1 - 2) / 2) \times 1024 = 3072$ bytes, so that each chunk's transaction stays within `MAXOPBLOCKS`, which is 10, as [the logging chapter](/xv6-logging#write-budget) explains. Its formula counts one indirect block. After the change, a chunk that starts in the middle of a block covers four data blocks. Where it crosses from the single-indirect range into the doubly indirect range, it also changes three index blocks: the single indirect block, the new doubly indirect block and the first indirect block below it. The chunk also allocates five new blocks: three data blocks and two index blocks. `balloc()` takes the lowest free bit, so on a disk whose free blocks are scattered these five can lie in five different bitmap blocks, which makes $4 + 3 + 5 + 1 = 13$ blocks, three more than `MAXOPBLOCKS`. xv6's own formula budgets one bitmap block for each new data block for this reason. On the lab's 4000-block disk there is a single bitmap block and the count is 9, so the runs never hit the problem. A design meant for large disks writes one block per transaction, at most $2 + 2 + 3 + 1 = 8$ blocks, or derives a new chunk formula from this count.
>
> **Freeing a large file.** `itrunc()` frees all of a file's blocks inside the transaction of the `unlink()` or `close()` that drops the last reference. Each bitmap block covers $1024 \times 8 = 8192$ disk blocks, and a full-size file occupies $65803 + 1 + 1 + 256 = 66061$ blocks counting its index blocks, so freeing it dirties at least 9 bitmap blocks. Together with the directory and the inodes, that is more than the 10 blocks `begin_op()` reserves for one operation. xv6 checks only the total of 30 blocks in [log_write()](xv6:kernel/log.c#log_write), so a lone `unlink()` works, but enough other operations in the same transaction could make the log overflow and panic. File systems with very large files truncate in several transactions.

<Quiz id="q3" />

## A crash milestone {#crash-test}

A file-system feature is finished only when a crash at any moment leaves the disk consistent. The log provides that for every block written through `log_write()`, which is why the review above checked that `bmap()` and `ientry` use it. A test makes the check concrete, and it follows the method of [the crash-recovery lab](/xv6-crash-recovery#lab). A small patch makes the kernel panic at a chosen point of `commit()`, a test writes a large file, and the machine boots a second time on the same disk image.

Two [crash points](/xv6-crash-recovery#crash-points) tell you the most. If the kernel stops right after the log header is written, which is [the commit point](/xv6-crash-recovery#commit-point), recovery must install the whole transaction, so after the reboot the file must read back with every stamp correct up to the last completed chunk. If it stops just before that point, the last chunk must be absent entirely, with no block allocated in the bitmap that no inode points to. A leaked block shows up later as a disk that fills sooner than it should, which is exactly the symptom the lab at the end of this chapter uses.

<Quiz id="q4" />

## Symbolic links and rename {#symlinks}

A hard link is a second directory entry for the same inode. A symbolic link is a small file whose contents are a path, which `open()` follows to reach the real file. The [operating systems series](/directories-links-and-file-protection#hard-and-symbolic-links) compares the two, and xv6 has only hard links.

The design needs a new inode type, `T_SYMLINK`, next to `T_DIR`, `T_FILE` and `T_DEVICE` in `kernel/stat.h`, and a system call `symlink(target, path)` that creates an inode of that type with [create()](xv6:kernel/sysfile.c#create) and writes the target string into it with `writei()`. The target does not have to exist. Following links happens in [sys_open()](xv6:kernel/sysfile.c#sys_open), in the branch that opens an existing file:

```c id="open-up"
  } else {
    if ((ip = namei(path)) == 0) {
      end_op();
      return -1;
    }
    ilock(ip);
    if (ip->type == T_DIR && omode != O_RDONLY) {
      iunlockput(ip);
      end_op();
      return -1;
    }
  }
```

Source: [`kernel/sysfile.c:349-360`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L349-L360), the branch of `sys_open()` that opens an existing file.

After `ilock(ip)`, a loop checks whether `ip` is a symbolic link. If it is, the loop reads the target with `readi()`, releases the link with `iunlockput(ip)`, looks the target up with `namei()`, locks the result and checks again. Three details decide whether it works.

- **Release before you follow.** The link's lock must be dropped before `namei()` runs. [namex()](xv6:kernel/fs.c#namex) locks each directory on the path in turn, and holding a second inode lock while it does so lets two processes wait for each other, as [the directories chapter](/xv6-directories-and-paths#namex-locks) explains.
- **Stop after a fixed depth.** If link `a` points to `b` and `b` points back to `a`, the loop would run forever. Remembering every inode seen would catch the cycle, but a depth limit is simpler and also stops very long chains: after a fixed number of links, such as 10, `open()` fails. Linux uses the same idea with a limit of 40 and the error `ELOOP`.
- **Decide which calls follow.** `open()` follows links unless a new flag such as `O_NOFOLLOW` asks it not to. `unlink()` removes the link itself and leaves its target alone. Under POSIX a relative target is resolved from the directory that contains the link, while `namei()` resolves it from the current directory; a short project may accept the difference if the report says so.

The tests follow from these rules: a link to a file opens the file, a chain of links works, a cycle fails and returns instead of hanging, a link whose target was removed fails cleanly, and `unlink()` of a link leaves its target in place.

![A flowchart. namei(path) finds the inode and ilock locks it. A check asks whether it is a symbolic link and the caller did not pass O_NOFOLLOW. If not, open continues and allocates a file descriptor. If it is, a second check asks whether the depth has reached 10; if so, open fails and returns -1. Otherwise the target is read with readi, iunlockput releases the link, the depth goes up by 1, namei(target) and ilock find and lock the next inode, and an arrow returns to the first check.](figures/symlink-loop.svg)

*Figure 4. Following symbolic links in open(). The depth counter stops a cycle.*

`rename(old, new)` makes a good second half for this project. Doing it as `link()` followed by `unlink()` from user space leaves a moment in which the file has both names, and a crash between the two calls leaves both. Inside the kernel, the new entry and the removal of the old one go into one transaction, so after a crash either both happened or neither did. Renaming a directory adds two rules. Its `..` entry and the link counts of both parents change, and a directory must not move into its own subtree. The check walks up from the new parent through `..` to the root and refuses the rename if it meets the directory being moved. Two renames in opposite directions can also deadlock on the two parent locks. The order must agree with the parent-before-child order the rest of xv6 uses: if one parent is an ancestor of the other, lock the ancestor first. One global lock held by every rename that moves an entry between directories, as Linux does, stops two renames from choosing opposite orders and keeps the subtree check valid while it walks up.

<Quiz id="q5" />

## Memory-mapped files {#mmap}

`mmap` makes a file's contents appear in a process's address space, and the [operating systems series](/memory-mapped-files-and-kernel-memory#mmap) explains what it promises. In xv6 the project builds on the lazy allocation that [the first touch](/xv6-user-address-space#vmfault) introduced and [the virtual-memory labs](/xv6-labs-virtual-memory#lazy-sbrk) studied. Every load or store page fault in user space (scause 13 or 15) passes this branch of `usertrap()`; an instruction page fault, scause 12, does not, so a mapping with execute permission must add it:

```c id="fault-up"
  } else if ((r_scause() == 15 || r_scause() == 13) &&
             vmfault(p->pagetable, p->sz, r_stval(),
                     (r_scause() == 13) ? 1 : 0) != 0) {
    // page fault on lazily-allocated page
```

Source: [`kernel/trap.c:71-74`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L71-L74), the fault branch of `usertrap()`.

The usual design adds a small table of regions to `struct proc`, for example 16 entries, each with a start address, a length, the protection, the flag `MAP_SHARED` or `MAP_PRIVATE`, the open file and the offset. `mmap` only records a region and reads nothing. A fault on an address inside a region allocates a page, reads the file's data into it with `readi()` and maps it with the region's permissions. The milestones then work outward from that fault.

- **Where regions live.** [growproc()](xv6:kernel/proc.c#growproc) lets the heap grow up to `TRAPFRAME`. If regions are placed below `TRAPFRAME`, growing down, `sbrk()` must stop at the lowest region.
- **The kernel's own accesses.** [vmfault()](xv6:kernel/vm.c#vmfault) refuses any address at or above `p->sz`, and `copyin()` and `copyout()` call it when a page is missing. A `read()` into a mapped page that was never touched would fail, so both paths must consult the region table too. Copy-on-write fork sets the same trap, as [the previous lab chapter](/xv6-labs-virtual-memory#copyout) shows.
- **Writing back.** `munmap` of a shared region writes the changed pages back to the file. [start()](xv6:kernel/start.c#start) enables hardware updating of the accessed and dirty bits, so the processor sets the D bit, bit 7 of the page-table entry, on the first store to a page, and `munmap` can write back only the pages whose D bit is set. A board without that hardware support needs the kernel to track writes itself, as [the real-hardware chapter](/xv6-on-real-hardware#ad-bits) explains. Each page is four blocks, so the write-back must be split into transactions the way `filewrite()` splits a large write.
- **fork and exit.** The child gets a copy of the region table and a new reference to each file with `filedup()`. `kexit()` unmaps every region, writing back shared ones, before the files are closed.

The tests read a file through a mapping and compare it with `read()`, write through a shared mapping, unmap and read the file, check that a private mapping leaves the file unchanged, fork with a mapping, and map more pages than the machine has free memory for while touching only a few. The site's swap lab is a natural continuation, since a page that came from a file can be dropped and read again instead of being written to swap.

## Kernel threads {#threads}

A thread project adds a `clone` system call that creates a new process sharing its parent's page table, plus `join` to wait for it. The new thread gets its own kernel stack, `struct proc` and trapframe, and starts at a function the caller names, on a user stack the caller has allocated. The [operating systems series](/threads#kernel-level-threads) discusses the model. The first obstacle is in the trampoline, in [the first step of `uservec`](/xv6-trampoline-and-uservec#sscratch):

```asm id="uservec-up"
        # save user a0 in sscratch so
        # a0 can be used to get at TRAPFRAME.
        csrw sscratch, a0

        # each process has a separate p->trapframe memory area,
        # but it's mapped to the same virtual address
        # (TRAPFRAME) in every process's user page table.
        li a0, TRAPFRAME
```

Source: [`kernel/trampoline.S:30-37`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L30-L37), at the start of `uservec`.

Every trap saves the user registers at the fixed virtual address `TRAPFRAME`. Two processes have two page tables, so the same address reaches two different pages. Two threads share one page table, so it reaches one page. A thread's user registers stay in that page for as long as the thread is in the kernel, including while it waits for the CPU after a timer interrupt or sleeps. If the other thread traps in the meantime, even on the same hart, its registers overwrite them, and the first thread later returns to user space with the other's registers. Two harts only make the collision more frequent.

The fix gives each thread a trapframe at its own address, for example one page lower per thread, mapped in the shared page table. `userret` then leaves that address in `sscratch` before `sret`, and `uservec` starts with `csrrw a0, sscratch, a0`, which swaps the user's `a0` into `sscratch` and the trapframe address into `a0` in one instruction.

![Two panels. Top, the unmodified uservec, which loads the constant TRAPFRAME: thread 1 and thread 2, each with its own struct proc and kernel stack, both point at the one TRAPFRAME slot of their shared page table, marked both save here. Bottom, the fixed design: thread 1 points at TRAPFRAME and thread 2 at TRAPFRAME - 4096 in the shared page table, and a note says sscratch holds each thread's address.](figures/thread-trapframes.svg)

*Figure 5. One page table, two threads. Each thread needs its own trapframe address.*

The remaining milestones are about lifetime and sleeping.

- **Exit.** A thread that exits must not free the page table while another thread still uses it. A reference count on the shared address space, dropped by each exit, decides who frees it. `exec` in a multithreaded process and `kill` of one thread each need a decision in the proposal.
- **Waiting for a value.** Threads that share memory need a lock that sleeps. A futex-style call `futex_wait(addr, val)` sleeps only if the word at `addr` still holds `val`, and `futex_wake(addr)` wakes the sleepers on that address. The test of the value and the sleep must be atomic with respect to the wakeup. That is the lost-wakeup problem, which [sleep and wakeup](/xv6-sleep-and-wakeup#sleep-prepare) solve with `sleep_prepare()`, and the [mutex chapter](/mutexes#futex) shows how a user-space lock uses such a call.

The tests check that two threads incrementing a shared counter under a futex lock reach the exact total, that a thread exiting while others run leaves them unharmed, and that creating and joining a thousand threads in a loop loses no pages.

A user-level thread library is a different and smaller project. It switches between threads inside one process with a user-space version of `swtch`, needs no kernel change at all, and stops every thread whenever one of them blocks in a system call, as [the threads chapter](/threads#blocking-problem) explains. It uses neither `clone` nor futexes.

<Quiz id="q6" />

## Signals {#signals}

In xv6, `kill(pid)` can only end a process. [kkill()](xv6:kernel/proc.c#kkill) sets `p->killed` and wakes the process if it sleeps, and the process [ends itself](/xv6-usertrap-and-return#killed) at the end of its next trap, here in `usertrap()`:

```c id="killed-up"
  if (killed(p))
    kexit(-1);

  // give up the CPU if this is a timer interrupt.
  if (which_dev == 2)
    yield();

  prepare_return();
```

Source: [`kernel/trap.c:81-88`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L81-L88), the end of `usertrap()`.

A signal project turns this flag into a set of pending signals, each with an action that a new `sigaction` call can set to a handler function in the program. A pending signal is delivered at the same place, just before `prepare_return()`, when the kernel is about to return to user space and the trapframe holds the registers the program will resume with.

Delivering a signal means changing that return. The kernel saves a copy of the whole trapframe, sets `trapframe->epc` to the handler's address and `a0` to the signal number, and returns. The program then runs the handler as if it had called it. When the handler finishes, a `sigreturn` system call copies the saved trapframe back, and the program continues exactly where the signal interrupted it. The site's sigalarm lab builds exactly this path for a timer-driven handler, and the lab linked from its page on [console input](xv6:concept/console-input) connects Ctrl-C to `kill`, which makes a good demonstration.

![Two columns, user mode on the left and the kernel on the right, with time running down. The program runs; a trap enters usertrap(). A signal is pending, so the kernel saves the trapframe and sets epc to the handler and a0 to the signal number. The return lands in the handler, which runs and then calls sigreturn() with an ecall. sys_sigreturn() restores the saved trapframe, and the return lands back in the program, which resumes.](figures/signal-path.svg)

*Figure 6. Delivering a signal by editing the trapframe on the way out of the kernel.*

The details are where the project is tested.

- **The return value of sigreturn().** [syscall()](xv6:kernel/syscall.c#syscall) writes every system call's return value into `trapframe->a0`. After `sigreturn` has restored the saved registers, that write would replace the program's `a0`. The usual fix is for `sys_sigreturn` to return the saved `a0`, so the write puts back the same value.
- **How the handler returns.** A handler is an ordinary function that ends with `ret`, so something must call `sigreturn` afterwards. The simplest design asks the handler to call it. A better one points `ra` at a few instructions that the kernel maps into every process and that make the call.
- **One at a time.** While a handler runs, further signals wait until its `sigreturn`. Otherwise a second delivery would overwrite the saved trapframe of the first.
- **Default actions.** A signal with no handler still ends the process, which keeps the existing behaviour of `kill`.

The tests check that a handler runs and the interrupted loop continues with correct results, that a signal sent to a process sleeping in `read()` on the console wakes it, that two signals in a row run the handler twice, and that a process without a handler still dies.

## Drivers, performance and projects beyond xv6 {#beyond}

**A network driver.** The site's e1000 lab writes a driver for the Intel network card that QEMU emulates, plus UDP sockets. A virtio network card is the other choice, and [virtio_disk_init()](xv6:kernel/virtio_disk.c#virtio_disk_init) is then the model: find the device, negotiate features, and set up a receive queue and a transmit queue. Milestones: send one frame and see it on the other side, receive one frame, then a small protocol such as answering ARP and UDP. This project is the hardest to test, because its tests need a network device that every other project leaves out. Plan the test bench in the proposal. Two QEMU instances connected to each other through a socket file give a closed network with no route to the host's own network, and no port on the host needs to be opened.

**Less waiting for locks.** With several harts, `kalloc()` and `bget()` each funnel through one spinlock, whose cache line [moves from hart to hart](/xv6-multicore#no-locks) on every acquire. A per-CPU free list and a hashed buffer cache remove that contention, and the site's pages on [the free list of pages](xv6:concept/frame-table) and [the buffer cache](xv6:concept/buffer-unified-cache) lead to labs for both. The test is a measurement: add a counter of failed attempts to `acquire()`, and compare the counts for each lock before and after with a workload that runs on all harts. The pages on [spinlocks](xv6:concept/spinlock), [lock ordering](xv6:concept/lock-ordering) and [round robin](xv6:concept/round-robin) lead to related labs: ticket locks, a tool that reports lock-order violations, and stride scheduling. A smaller project in the same spirit is a page that the kernel shares read-only with every process, so that `getpid()` needs no trap, as the lab linked from the page on [shared pages](xv6:concept/shared-pages) describes.

**Leaving xv6 itself.** The other three kinds of capstone take the skills of this series elsewhere.

- Port xv6 to a real RISC-V board. [The previous chapter](/xv6-on-real-hardware#platform) lists what changes: the UART, the memory map, booting under firmware in supervisor mode, the timer, and a storage driver to replace the virtio disk.
- Write a small kernel from scratch for QEMU's `virt` machine, with context switching, a scheduler and page tables. The [bare-metal labs](/riscv-bare-metal-labs-1) are its first milestones.
- Contribute a patch to QEMU, Spike or the GNU toolchain, and document how it was reviewed. Here the milestones are a reproducible test case, the patch, and the reviewers' requests.

<Quiz id="q7" />

## Lab: freeing the doubly indirect blocks {#lab}

The worked project stopped after `bmap()`. This lab runs on your checkout of xv6 with the header and `bmap()` changes applied, and it finds the missing piece with a test before fixing it.

**Read.** [itrunc()](xv6:kernel/fs.c#itrunc) and [iput()](xv6:kernel/fs.c#iput), as [the inode chapter](/xv6-inodes#itrunc) reads them. Find where `itrunc()` frees the direct blocks and the single-indirect range, and notice which entry of `addrs` it never looks at.

**Run.** The patch set `FSSIZE` to 4000, which leaves room for one file of 2000 blocks but not for two. That makes leaked blocks visible: if `unlink()` does not free a file completely, the next file of the same size cannot be written. Rebuild with `make clean` and `make qemu`, and run `maxfile 2000` twice.

**Observe.** The first run passes and the second runs out of disk.

> [!REALRUN] On a real machine
> The pinned xv6 under QEMU with one hart, with the header and `bmap()` changes applied and `itrunc()` unchanged:
>
> ```text id="noitrunc-out"
> $ maxfile 2000
> wrote 2000 of 2000 blocks, 0 read back wrong
> $ maxfile 2000
> balloc: out of blocks
> wrote 1242 of 2000 blocks, 0 read back wrong
> ```
>
> The first file used 2000 data blocks, the single indirect block, the doubly indirect block and 7 indirect blocks below it, since its last 1733 blocks fill 7 indirect blocks of 256 entries. Its `unlink()` freed only the first 267 data blocks and the single indirect block, and leaked the other $1733 + 7 + 1 = 1741$. The second run then had 1248 free blocks, enough for 1242 data blocks and their 6 index blocks. The exact numbers depend on the size of the programs in `fs.img`.

**Change.** Extend `itrunc()` to free the doubly indirect tree: each data block, each indirect block below the doubly indirect block, and finally the doubly indirect block itself, then clear `addrs[NDIRECT + 1]`. Every `bread()` needs its `brelse()`.

> [!SOLUTION] Show solution
>
> 1. After the single-indirect range, read the doubly indirect block, and for every nonzero entry read that indirect block and free its nonzero entries.
> 2. Release each indirect block, then free it. After the loop, release and free the doubly indirect block and clear the entry:
>
> ```diff id="itrunc-diff"
> +  if (ip->addrs[NDIRECT + 1]) {
> +    bp = bread(ip->dev, ip->addrs[NDIRECT + 1]);
> +    a = (uint *)bp->data;
> +    for (j = 0; j < NINDIRECT; j++) {
> +      if (a[j] == 0)
> +        continue;
> +      struct buf *bp2 = bread(ip->dev, a[j]);
> +      uint *a2 = (uint *)bp2->data;
> +      for (int k = 0; k < NINDIRECT; k++) {
> +        if (a2[k])
> +          bfree(ip->dev, a2[k]);
> +      }
> +      brelse(bp2);
> +      bfree(ip->dev, a[j]);
> +    }
> +    brelse(bp);
> +    bfree(ip->dev, ip->addrs[NDIRECT + 1]);
> +    ip->addrs[NDIRECT + 1] = 0;
> +  }
> ```
>
> 3. Up to three buffers are locked at once here: the doubly indirect block, one indirect block, and the bitmap block inside `bfree()`. That is safe because only code holding this inode's lock reaches its index blocks, and a bitmap block is always locked last and released before any other buffer is requested.

**Check.** Rebuild with `make clean` and `make qemu`, so that `mkfs` writes a fresh `fs.img` (the old image still has the leaked blocks marked in use, and a change to `fs.c` alone does not remake it), and run `maxfile 2000` three times. Every run must pass:

```text id="big-repeat-out"
$ maxfile 2000
wrote 2000 of 2000 blocks, 0 read back wrong
$ maxfile 2000
wrote 2000 of 2000 blocks, 0 read back wrong
$ maxfile 2000
wrote 2000 of 2000 blocks, 0 read back wrong
```

The regression milestone comes last, and it holds one more lesson. The existing usertests include `writebig`, which writes `MAXFILE` blocks, and `MAXFILE` has just grown to 65803.

> [!REALRUN] On a real machine
> The same kernel with the complete patch, `FSSIZE` still 4000:
>
> ```text id="writebig-out"
> $ usertests writebig
> usertests starting
> test writebig: balloc: out of blocks
> writebig: error: write big file failed i=2976
> FAILED
> SOME TESTS FAILED
> ```
>
> The disk is too small for the test, and the change has no bug here. A file of 2976 data blocks needs 13 index blocks, and $2976 + 13 = 2989$ blocks were free.

To run the full usertests, raise `FSSIZE` until a full-size file of 66061 blocks fits next to the programs, for example to 70000, and expect `writebig` to take a while, since every 1024-byte write is its own transaction. Then write the proposal for your own project in the same shape: the failing test first, and for each bug you expect to make, the test that would catch it.

<Quiz id="q8" />
