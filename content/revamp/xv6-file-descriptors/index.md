---
title: "The File System VI: Files, File Descriptors and the open/read/write/close Calls"
slug: "xv6-file-descriptors"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 turns the small integers that open() returns into files: struct file and the global file table, each process's descriptor table, filealloc(), filedup() and fileclose(), fileread() and filewrite(), sys_open() and its flags, and device files with mknod() and devsw, read line by line."
tags: [xv6, risc-v, file-system, file-descriptor, open-file-table, system-calls, kernel]
series: "xv6"
series_order: 28
teaches: [xv6-struct-file, xv6-ftable, xv6-fd-table, xv6-filealloc-dup-close, xv6-fileread-filewrite, xv6-sys-open-flags, xv6-devsw-mknod]
mentions: [open-file-table, file-operations, pipes-dup2-redirection]
prerequisites: [xv6-directories-and-paths, files-and-access-methods, processes-creating-processes]
merged_from: []
---

A user program never sees an inode. It calls `open("README", O_RDONLY)`, gets back a small integer such as 3, and passes that integer to `read()`, `write()` and `close()`. This chapter reads the code that gives those integers their meaning: `kernel/file.c` and the descriptor half of `kernel/sysfile.c`. It is the top layer of the xv6 file system, and the only layer that also deals with pipes and devices.

The design is the Unix model of three tables described in [the chapter on files](/files-and-access-methods#open-file-table): a descriptor table in each process, one system-wide table of open files that holds the offsets, and [the inode table](/xv6-inodes#in-memory). Here we follow each table into the code, see who increments and decrements each reference count, and find out which lock protects a file offset.

**Prerequisites:** [the sys_ handlers](/xv6-system-calls#handlers) for how a handler fetches its arguments, [either_copyout()](/xv6-copyin-and-copyout#either-copy), [begin_op() and end_op()](/xv6-logging#begin-op), [iget() and ilock()](/xv6-inodes#iget-ilock) with `readi()`, `writei()` and `iput()`, and [create()](/xv6-directories-and-paths#create) with `namei()`.

## Three tables from a descriptor to an inode {#three-tables}

A descriptor could have pointed straight at an inode. The middle table exists because of the file offset. Two descriptors that should move through a file together, such as a descriptor and its copy made by `dup()`, must reach one shared object that holds the position. Two independent opens of the same file must reach two objects, so that each keeps its own position. The inode cannot hold the offset, since every opener shares it. The middle object is `struct file`, made once per successful `open()` and twice per `pipe()`.

```c id="file-struct-up"
struct file {
  enum { FD_NONE, FD_PIPE, FD_INODE, FD_DEVICE } type;
  int ref; // reference count
  char readable;
  char writable;
  struct pipe *pipe; // FD_PIPE
  struct inode *ip;  // FD_INODE and FD_DEVICE
  uint off;          // FD_INODE
  short major;       // FD_DEVICE
};
```

Source: [`kernel/file.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.h#L1-L10).

The fields are:

- `type` says what the open file is. `FD_NONE` marks a free entry, `FD_PIPE` one end of a pipe, `FD_INODE` a regular file or a directory, and `FD_DEVICE` a device such as the console.
- `ref` counts the descriptor slots, in any process, that point to this entry. An entry whose `ref` is 0 is free.
- `readable` and `writable` record the access mode chosen at `open()`. Every read and write checks them, so the mode belongs to the open file. Neither the descriptor nor the inode has a mode of its own.
- `pipe` points to the pipe of an `FD_PIPE` file.
- `ip` points to the in-memory inode of an `FD_INODE` or `FD_DEVICE` file. The open file owns one of the inode's references for its whole life.
- `off` is the byte offset of the next read or write. Only `FD_INODE` files use it: a pipe has no position, and a device ignores it.
- `major` is the device's major number, copied from the inode at `open()`.

Every open file in the system lives in one array, [`ftable`](xv6:kernel/file.c#L20):

```c id="ftable-up"
struct {
  struct spinlock lock;
  struct file file[NFILE];
} ftable;
```

Source: [`kernel/file.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L17-L20).

`NFILE` is 100, so at most 100 open files can exist at once across all processes. The spinlock `ftable.lock` protects the `ref` field of every entry, which is what allocation, duplication and release change. The other fields are set while the entry is being opened, before the system call returns, and then stay fixed, with one exception: `off` changes on every read and write, and a later section shows that the inode's lock protects it.

The first table is a field of `struct proc`: `struct file *ofile[NOFILE]`, with `NOFILE` equal to 16 ([`kernel/proc.h`](xv6:kernel/proc.h#L101)). A descriptor is an index into this array, and a free slot holds a null pointer. Descriptors 0, 1 and 2 are standard input, output and error only by convention. The kernel treats them like any other slot.

Figure 1 shows the three tables with friendly numbers. Process A opened `README` and got descriptor 3, then called `dup(3)` and got 4. Process B opened `README` on its own and got 3. A's two descriptors lead to entry 5 of the file table, which has `ref` 2 and offset 100, so A has read 100 bytes through one of them. B's descriptor leads to entry 9, with `ref` 1 and offset 0. Both entries point to inode 2, `README`, whose `ref` is 2: one reference for each open file, however many descriptors lead to it.

![Three columns. Left: process A's ofile array, with slots 3 and 4 holding arrows, and process B's ofile array, with slot 3 holding an arrow. Middle: the file table, with entry 5 (FD_INODE, ref 2, off 100) reached by both of A's arrows, and entry 9 (FD_INODE, ref 1, off 0) reached by B's arrow. Right: the inode table, with inode 2, README, ref 2, reached by arrows from both entries.](figures/fd-chain.svg)

*Figure 1. Two descriptors that share entry 5 share its offset. B's independent open made entry 9 with an offset of its own. The inode counts open files, and the file entry counts descriptors.*

If A now reads 50 bytes through descriptor 4, entry 5's offset becomes 150, and the next read through descriptor 3 starts there. B's next read still starts at 0.

xv6, line by line, has [a page on the open-file table](xv6:concept/open-file-table) that links each of these structures to its definition.

<Quiz id="q1" />

## Allocating, duplicating and closing an entry {#lifecycle}

Three functions in `kernel/file.c` manage the life of an entry. They are short, and the order of their steps carries the design.

```c id="filealloc-up"
struct file *
filealloc(void)
{
  struct file *f;

  acquire(&ftable.lock);
  for (f = ftable.file; f < ftable.file + NFILE; f++) {
    if (f->ref == 0) {
      f->ref = 1;
      release(&ftable.lock);
      return f;
    }
  }
  release(&ftable.lock);
  return 0;
}
```

Full function: [`filealloc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L29-L44).

[`filealloc()`](xv6:kernel/file.c#filealloc) scans for the first entry with `ref` equal to 0 and claims it by setting `ref` to 1. The test and the claim happen under `ftable.lock`, so two harts can never claim the same entry. The function leaves every other field as the previous user left it, and its callers, `sys_open()` and `pipealloc()`, fill them in. When all 100 entries are in use it returns 0, and the `open()` or `pipe()` that asked for an entry fails.

```c id="filedup-up"
struct file *
filedup(struct file *f)
{
  acquire(&ftable.lock);
  if (f->ref < 1)
    panic("filedup");
  f->ref++;
  release(&ftable.lock);
  return f;
}
```

Full function: [`filedup()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L47-L56).

`filedup()` adds one reference. Duplicating a free entry would mean the kernel had lost track of its own counts, so it panics instead of continuing with a corrupt table.

```c id="fileclose-up"
void
fileclose(struct file *f)
{
  struct file ff;

  acquire(&ftable.lock);
  if (f->ref < 1)
    panic("fileclose");
  if (--f->ref > 0) {
    release(&ftable.lock);
    return;
  }
  ff = *f;
  f->ref = 0;
  f->type = FD_NONE;
  release(&ftable.lock);

  if (ff.type == FD_PIPE) {
    pipeclose(ff.pipe, ff.writable);
  } else if (ff.type == FD_INODE || ff.type == FD_DEVICE) {
    begin_op();
    iput(ff.ip);
    end_op();
  }
}
```

Full function: [`fileclose()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L59-L83).

`fileclose()` works in two phases. Under the lock it drops one reference. If other descriptors still point to the entry, that is all it does: the offset, the mode and the inode reference stay as they were. If this was the last reference, it copies the entry into the local variable `ff`, marks the entry free and releases the lock. Then, without the lock, it lets go of what the entry pointed to: one end of a pipe, or the inode of a file or device.

The split is forced by `iput()`. Dropping the last reference to an inode whose link count is 0 truncates the file and frees the inode, as [the inode chapter](/xv6-inodes#iput) showed, and that means taking the inode's sleep-lock and reading bitmap and inode blocks from the disk, either of which may sleep. A process must not sleep while it holds a spinlock. Once `ftable.lock` is released, another hart may claim the entry in `filealloc()` and overwrite it, which is why the second phase reads only the copy `ff`.

Any `iput()` might be the one that frees an inode and writes to the disk, so every call sits inside a transaction, even when a process closes a file it only read. That is why `fileclose()` appears in [the list of callers of begin_op()](/xv6-logging#callers). For a pipe, `pipeclose()` receives `ff.writable` to know which end was closed, so that it can tell a reader that no writer is left; [the pipes chapter](/xv6-pipes#close) has the details.

One more property matters later: every free entry has type `FD_NONE`. The entries start that way, since the table is zero-filled at boot, and `fileclose()` puts the type back whenever it frees an entry.

<Quiz id="q2" />

<Quiz id="q3" />

## The descriptor table: fdalloc() and argfd() {#fd-table}

A `struct file` becomes reachable from user space when a descriptor slot points to it.

```c id="fdalloc-up"
static int
fdalloc(struct file *f)
{
  int fd;
  struct proc *p = myproc();

  for (fd = 0; fd < NOFILE; fd++) {
    if (p->ofile[fd] == 0) {
      p->ofile[fd] = f;
      return fd;
    }
  }
  return -1;
}
```

Full function: [`fdalloc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L39-L52).

`fdalloc()` returns the lowest-numbered free slot. It does not touch `ref`. The comment above it says that it "takes over file reference from caller": the reference that `filealloc()` or `filedup()` created now belongs to the slot. No lock is needed, because only the process itself changes its own table, and a process runs on one hart at a time.

The lowest-free rule is a promise that programs rely on. After `close(1)`, the next `open()` returns 1, so whatever the program then writes to standard output goes to the new file. This is how [redirection](/processes-creating-processes#redirection) works, and the xv6 shell builds its `<` and `>` from exactly this pair of calls, as [the shell chapter](/xv6-shell-running-commands#redirection) shows. This works because [`exec()`](/xv6-exec) replaces the program's memory but leaves its descriptor table alone, so the new program finds the file in slot 1.

Every system call that takes a descriptor converts it with `argfd()`:

```c id="argfd-up"
static int
argfd(int n, int *pfd, struct file **pf)
{
  int fd;
  struct file *f;

  argint(n, &fd);
  if (fd < 0 || fd >= NOFILE || (f = myproc()->ofile[fd]) == 0)
    return -1;
  if (pfd)
    *pfd = fd;
  if (pf)
    *pf = f;
  return 0;
}
```

Full function: [`argfd()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L21-L35).

The descriptor is a number chosen by the user, so the kernel checks it before using it as an index. A negative number, a number of 16 or more and a free slot all make the system call return -1. On success `argfd()` hands back the descriptor, the `struct file`, or both. This is the only place where a user's descriptor number becomes a kernel pointer.

`close()` uses both results:

```c id="sysclose-up"
uint64
sys_close(void)
{
  int fd;
  struct file *f;

  if (argfd(0, &fd, &f) < 0)
    return -1;
  myproc()->ofile[fd] = 0;
  fileclose(f);
  return 0;
}
```

Full function: [`sys_close()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L97-L108).

The slot is cleared and the reference dropped. A process that exits without closing its files loses nothing either, because [`kexit()`](/xv6-fork-exit-wait-kill#kexit) calls `fileclose()` on every open slot and clears it.

The program below opens `README`, duplicates the descriptor, closes standard input, and then opens `README` until `open()` fails.

```c title="fdtable.c"
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int
main(void)
{
  int fd = open("README", O_RDONLY);
  printf("open: %d\n", fd);
  printf("dup: %d\n", dup(fd));
  close(0);
  printf("after close(0), open: %d\n", open("README", O_RDONLY));
  int n = 0;
  while (open("README", O_RDONLY) >= 0)
    n++;
  printf("%d more opens, then -1\n", n);
  printf("close(16): %d, close(-1): %d\n", close(16), close(-1));
  exit(0);
}
```

> [!REALRUN] On a real machine
> The pinned xv6 under QEMU with one hart, with `fdtable` added to the file system:
>
> ```text id="fdtable-out"
> $ fdtable
> open: 3
> dup: 4
> after close(0), open: 0
> 11 more opens, then -1
> close(16): -1, close(-1): -1
> ```

The program starts with descriptors 0, 1 and 2 open, inherited from the shell, so its first `open()` gets 3 and `dup()` gets 4. After `close(0)` the lowest free slot is 0. Slots 0 to 4 are then in use, which leaves 11 of the 16, and the twelfth `open()` of the loop fails in `fdalloc()`. The file table was never the limit here: the program used 13 entries of the 100. The last line shows `argfd()` refusing a descriptor past the end of the table and a negative one.

<Quiz id="q4" />

## Sharing an entry: dup() and fork() {#sharing}

Two operations make a second descriptor for an existing entry. The first is `dup()`:

```c id="sysdup-up"
uint64
sys_dup(void)
{
  struct file *f;
  int fd;

  if (argfd(0, 0, &f) < 0)
    return -1;
  if ((fd = fdalloc(f)) < 0)
    return -1;
  filedup(f);
  return fd;
}
```

Full function: [`sys_dup()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L54-L66).

The order matters. `fdalloc()` runs first, and `filedup()` adds the reference only after a slot was found, so a full descriptor table leaves nothing to undo.

The second is `fork()`. While building the child, [`kfork()`](/xv6-fork-exit-wait-kill#kfork) copies every slot of the parent's table with `filedup()` and takes a reference to the current directory with `idup()` ([the loop in `kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L284-L288)). The child gets a copy of the table of pointers and no new entries. Each open file of the parent gains one reference for every parent descriptor that points to it, and parent and child share every offset.

![Three stages from top to bottom. After open: process P's slot 3 points to a file entry with ref 1, which points to an inode with ref 1. After dup: P's slots 3 and 4 both point to the entry, now ref 2. After fork: P's slots 3 and 4 and child C's slots 3 and 4 all point to the one entry, now ref 4; the inode still has ref 1.](figures/sharing.svg)

*Figure 2. `dup()` and `fork()` add references to one entry. The inode's count does not change, because there is still one open file.*

Figure 2 counts the references. Process P opens a file and gets descriptor 3, calls `dup(3)` and gets 4, and then forks. The entry ends with `ref` 4, two descriptors in each process, while the inode keeps `ref` 1 because one open file points to it. If the child closes one descriptor, the entry drops to 3 and nothing else happens. The inode loses its reference only when all four descriptors are closed, and it is freed only if its link count is 0 at that moment.

The next program writes through a shared entry from both processes, then through a `dup()`, and finally through a second, independent open.

```c title="shareoff.c"
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int
main(void)
{
  char buf[32] = {0};
  int fd = open("f", O_CREATE | O_RDWR);
  write(fd, "aaaa", 4);
  if (fork() == 0) {
    write(fd, "bbbb", 4);
    exit(0);
  }
  wait(0);
  int fd2 = dup(fd);
  write(fd2, "cccc", 4);
  int fd3 = open("f", O_RDWR);
  write(fd3, "XY", 2);
  printf("fd %d, dup %d, second open %d\n", fd, fd2, fd3);
  read(open("f", O_RDONLY), buf, sizeof(buf) - 1);
  printf("f holds %s\n", buf);
  exit(0);
}
```

Added to the file system of the pinned xv6 and run on one hart, it prints:

```text id="shareoff-out"
$ shareoff
fd 3, dup 4, second open 5
f holds XYaabbbbcccc
```

The parent writes `aaaa` at bytes 0 to 3, which moves the shared offset to 4. The child's `bbbb` goes to bytes 4 to 7, because the child's descriptor 3 leads to the same entry, and the child's write moves that entry's offset to 8. When the parent continues after `wait()`, it sees 8. Its `dup()` shares the entry again, so `cccc` lands at bytes 8 to 11. The second `open()` makes a new entry with offset 0, and `XY` overwrites bytes 0 and 1. A last open reads all 12 bytes from the start.

The `wait()` fixes the order of the child's and the parent's writes. Without it, the scheduler would decide which of `bbbb` and `cccc` comes first, but neither would overwrite the other; the next section shows why. The site's page on [pipes, dup and redirection](xv6:concept/pipes-dup2-redirection) shows the shell using the same sharing to connect a pipeline.

<Quiz id="q5" />

## Reading and writing: fileread() and filewrite() {#read-write}

`sys_read()` and `sys_write()` are thin. Each fetches the buffer address and the count, converts the descriptor with `argfd()` and calls into `kernel/file.c`; [the system-call chapter](/xv6-system-calls#write-chain) followed one `write()` through them. The work is in `fileread()` and `filewrite()`.

```c id="fileread-up"
int
fileread(struct file *f, uint64 addr, int n)
{
  int r = 0;

  if (f->readable == 0 || n < 0)
    return -1;

  if (f->type == FD_PIPE) {
    r = piperead(f->pipe, addr, n);
  } else if (f->type == FD_DEVICE) {
    if (f->major < 0 || f->major >= NDEV || !devsw[f->major].read)
      return -1;
    r = devsw[f->major].read(1, addr, n);
  } else if (f->type == FD_INODE) {
    ilock(f->ip);
    if ((r = readi(f->ip, 1, addr, f->off, n)) > 0)
      f->off += r;
    iunlock(f->ip);
  } else {
    panic("fileread");
  }

  return r;
}
```

Full function: [`fileread()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L106-L130).

The first test enforces the access mode and refuses a negative count. Without the count test, a count of -1 would reach `readi()`, whose count parameter is unsigned, as a huge number. Then the function dispatches on the type: a pipe goes to `piperead()`, a device to the read function that its major number selects (the last section of this chapter), and an inode to `readi()` at the current offset. The 1 passed to the driver and to `readi()` says that `addr` is a user virtual address, so the copy goes through `either_copyout()` and the process's page table. The return value is the number of bytes read, 0 at the end of the file, or -1.

**The offset and the inode lock.** For an inode, the read of `f->off`, the call to `readi()` and the update of `f->off` all happen while the inode's sleep-lock is held. Suppose a parent and a child share an entry with offset 0 and both call `read(fd, buf, 100)` at the same moment on two harts. One of them takes the lock first, reads bytes 0 to 99 and leaves the offset at 100. The other then reads bytes 100 to 199 and leaves it at 200. If the offset were read before taking the lock, both could read 0, both could copy bytes 0 to 99, and both could set the offset to 100, so both reads would return the same 100 bytes and the offset would end at 100 instead of 200: one read's advance would be lost. `struct file` has no lock of its own, and `ftable.lock` covers only `ref`, so the inode lock is what protects the offset. The sleep-lock chapter ran [a variant of the same race](/xv6-sleeplocks-and-lock-ordering#offset), with the update moved after `iunlock()`. Figure 3 draws both orders.

![Two panels, each with a lane for hart 0 (the parent) and a lane for hart 1 (the child), time running left to right. Top panel, as xv6 does it: hart 0 holds the inode lock, copies bytes 0 to 99 and sets off to 100, while hart 1 waits in ilock(); then hart 1 holds the lock, copies bytes 100 to 199 and sets off to 200. Bottom panel, with the offset read before the lock: both harts read off and get 0, then hart 0 copies bytes 0 to 99 and sets off to 100, and hart 1 copies bytes 0 to 99 again and sets off to 100.](figures/offset-race.svg)

*Figure 3. Two reads through one shared entry. Because the offset is read and advanced under the inode lock, the second read continues where the first ended.*

`filewrite()` has the same checks and the same dispatch:

```c id="filewrite-up"
int
filewrite(struct file *f, uint64 addr, int n)
{
  int r, ret = 0;

  if (f->writable == 0 || n < 0)
    return -1;

  if (f->type == FD_PIPE) {
    ret = pipewrite(f->pipe, addr, n);
  } else if (f->type == FD_DEVICE) {
    if (f->major < 0 || f->major >= NDEV || !devsw[f->major].write)
      return -1;
    ret = devsw[f->major].write(1, addr, n);
  } else if (f->type == FD_INODE) {
    // ...
      begin_op();
      ilock(f->ip);
      if ((r = writei(f->ip, 1, addr + i, f->off, n1)) > 0)
        f->off += r;
      iunlock(f->ip);
      end_op();
    // ...
    ret = (i == n ? n : -1);
  // ...
  return ret;
}
```

Full function: [`filewrite()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L134-L179).

For an inode, a write goes through the log, and one transaction may change at most `MAXOPBLOCKS` blocks, which is 10. [`filewrite()`](xv6:kernel/file.c#filewrite) therefore cuts a long write into pieces of at most 3072 bytes, three blocks, and gives each piece its own `begin_op()` and `end_op()`; [the logging chapter](/xv6-logging#write-budget) derives that size from the block budget. A `write()` of 10000 bytes becomes pieces of 3072, 3072, 3072 and 784 bytes. Each piece takes the inode lock, writes at the current offset, advances it and releases the lock. Two consequences are worth knowing for interviews.

- **A long write is several atomic steps.** The inode lock is released between pieces, so another process's write can land between two pieces of this one, even through the same shared entry. After a crash, the file may hold the first pieces of a write and not the rest, as [what the log does not protect](/xv6-crash-recovery#limits) shows.
- **A partial failure reports -1.** If `writei()` writes fewer bytes than asked, for example because the file reached its maximum size, the loop stops and `filewrite()` returns -1, although earlier pieces are on disk and the offset has moved past them.

A write of 3072 bytes or less is done under one lock hold, so the two 4-byte writes of the previous program could never mix. Each would land after the other, in whatever order the scheduler chose. For a pipe or a device, `filewrite()` passes the whole count to `pipewrite()` or to the driver, and neither touches the log.

`fstat()` is the last call on an open file. [`filestat()`](xv6:kernel/file.c#filestat) accepts only inode and device files: it locks the inode, copies its type, link count, size and numbers into a `struct stat` with `stati()`, releases the lock, and copies the result out to the user. For a pipe it returns -1. The site's tour of [reading and writing a file](https://xv6.jyotiprakash.org/tours/36-reading-and-writing-a-file.html) follows a `read()` and a `write()` through every layer, and its page on [file operations](xv6:concept/file-operations) connects `fileread()`, `filewrite()` and `sys_open()`.

<Quiz id="q6" />

## Opening a file: sys_open() and its flags {#sys-open}

`open()` takes a path and a mode word made of these flags from `kernel/fcntl.h`:

| Flag | Value | Meaning |
|---|---|---|
| `O_RDONLY` | 0x000 | read only |
| `O_WRONLY` | 0x001 | write only |
| `O_RDWR` | 0x002 | read and write |
| `O_CREATE` | 0x200 | create the file if it does not exist |
| `O_TRUNC` | 0x400 | truncate a regular file to length 0 |

That is the complete list. xv6 has no `O_APPEND` and no `O_EXCL`, and `open()` has no permission argument because xv6 has no users. Bits that no flag uses are ignored, except that a directory opens only when the whole mode word is 0. [`sys_open()`](xv6:kernel/sysfile.c#sys_open) is read here in three parts.

```c id="sysopen-1-up"
  begin_op();

  if (omode & O_CREATE) {
    ip = create(path, T_FILE, 0, 0);
    if (ip == 0) {
      end_op();
      return -1;
    }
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

Source: [`kernel/sysfile.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L341-L360), inside [`sys_open()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L328-L395).

Before this part, `sys_open()` copied the path in with `argstr()` and fetched the mode word. The whole open runs inside one transaction, because creating a file allocates an inode and writes a directory entry, and truncating one frees blocks. Both paths end with a locked inode and a reference to it.

- With `O_CREATE`, [`create()`](/xv6-directories-and-paths#create) makes a new file, or returns the existing one if the name already belongs to a file or a device. Opening an existing file with `O_CREATE` is therefore not an error, and it does not truncate the file. If the name belongs to a directory, `create()` returns 0 and the open fails.
- Without it, `namei()` looks the path up and `ilock()` reads the inode. A directory may only be opened with the mode word exactly `O_RDONLY`, so any write mode, and even `O_TRUNC` on its own, is refused. Programs such as `ls` read directories through a descriptor, and the kernel changes them only inside system calls such as `mkdir()`, `link()`, `unlink()` and an `open()` that creates a file.

```c id="sysopen-2-up"
  if (ip->type == T_DEVICE && (ip->major < 0 || ip->major >= NDEV)) {
    iunlockput(ip);
    end_op();
    return -1;
  }

  if ((f = filealloc()) == 0 || (fd = fdalloc(f)) < 0) {
    if (f)
      fileclose(f);
    iunlockput(ip);
    end_op();
    return -1;
  }
```

Source: [`kernel/sysfile.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L362-L374).

A device inode whose major number lies outside the device table is refused here. Then come the two allocations, an entry and a slot. If the entry was claimed but all 16 slots are full, `fileclose()` gives the entry back: its `ref` goes from 1 to 0, and since a newly claimed entry still has type `FD_NONE`, `fileclose()` does nothing else. `iunlockput()` releases the lock and the reference that `namei()` or `create()` returned, because no open file took it over.

```c id="sysopen-3-up"
  if (ip->type == T_DEVICE) {
    f->type = FD_DEVICE;
    f->major = ip->major;
  } else {
    f->type = FD_INODE;
    f->off = 0;
  }
  f->ip = ip;
  f->readable = !(omode & O_WRONLY);
  f->writable = (omode & O_WRONLY) || (omode & O_RDWR);

  if ((omode & O_TRUNC) && ip->type == T_FILE) {
    itrunc(ip);
  }

  iunlock(ip);
  end_op();

  return fd;
}
```

Source: [`kernel/sysfile.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L376-L395).

The entry is filled in field by field. A regular file or directory starts at offset 0. The reference to the inode moves into `f->ip`, so the final `iunlock()` releases only the lock. `O_TRUNC` applies only to regular files: [`itrunc()`](/xv6-inodes#itrunc) frees the data blocks and sets the size to 0 inside the open's transaction, and on a device the flag is ignored.

The two access bits are tested separately, which gives this table for the low bits of the mode word:

| Low bits | `readable` | `writable` |
|---|---|---|
| `O_RDONLY` (0) | 1 | 0 |
| `O_WRONLY` (1) | 0 | 1 |
| `O_RDWR` (2) | 1 | 1 |
| both set (3) | 0 | 1 |

![A flowchart of sys_open. Start: begin_op. Decision O_CREATE? Yes: create(), which fails for an existing directory. No: namei() and ilock(), then a decision "directory and mode not O_RDONLY?" that fails. Both paths join at a decision "device with a bad major?" that fails. Then filealloc() and fdalloc(), failing if either fails. Then fill in type, off, ip, readable and writable; a decision "O_TRUNC and regular file?" leads to itrunc(). Finally iunlock(), end_op() and return fd. Every failure box says: drop the inode, end_op(), return -1.](figures/open-flow.svg)

*Figure 4. The path through `sys_open()`. Every failure releases what was taken and ends the transaction.*

The program below tries each check.

```c title="flags.c"
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int
main(void)
{
  struct stat st;
  char c;
  int fd = open("g", O_CREATE | O_WRONLY);
  printf("write: %d\n", write(fd, "hello", 5));
  printf("read on write-only fd: %d\n", read(fd, &c, 1));
  fd = open("g", O_RDONLY);
  printf("write on read-only fd: %d\n", write(fd, "x", 1));
  printf("read of -1 bytes: %d\n", read(fd, &c, -1));
  fd = open("g", O_RDWR | O_TRUNC);
  fstat(fd, &st);
  printf("size after O_TRUNC: %d\n", (int)st.size);
  printf("open . for writing: %d\n", open(".", O_RDWR));
  exit(0);
}
```

> [!REALRUN] On a real machine
> The pinned xv6 under QEMU with one hart:
>
> ```text id="flags-out"
> $ flags
> write: 5
> read on write-only fd: -1
> write on read-only fd: -1
> read of -1 bytes: -1
> size after O_TRUNC: 0
> open . for writing: -1
> ```

The two mode errors come from the first test in `fileread()` and `filewrite()`, the negative count from the same test, the size from `itrunc()`, and the last line from the directory check in the first part of `sys_open()`.

<Quiz id="q7" />

## One open(), read() and close() end to end {#end-to-end}

Interviewers often ask for the whole path of a small program through the file system. Take a process whose descriptors 0, 1 and 2 are open and whose current directory is `/`, and let it call `open("README", O_RDONLY)`, then `read(fd, buf, 100)` and `close(fd)`.

1. **open.** `sys_open()` copies the path in with `argstr()` and calls `begin_op()`. Unless the log is committing or full, `begin_op()` holds `log.lock` just long enough to count one more outstanding operation.
2. `namei("README")` starts from a new reference to the current directory, the root, inode 1. `namex()` locks it, `dirlookup()` reads its entries with `readi()`, finds `README` with inode 2 and returns a reference to it from `iget()`, which holds `itable.lock` only briefly. Then `namex()` releases the root's lock and drops its reference.
3. `ilock()` locks inode 2 and, the first time, reads it from the disk. It is a regular file, so the directory check passes.
4. `filealloc()` claims a free entry under `ftable.lock` and sets its `ref` to 1, and `fdalloc()` puts it in slot 3, the lowest free one.
5. The entry becomes `FD_INODE` with offset 0, `readable` 1 and `writable` 0, and takes over the reference to inode 2. `iunlock()` and `end_op()` follow. This was the only outstanding operation, so `end_op()` calls [`commit()`](/xv6-logging#commit), which finds no logged blocks and writes nothing. `open()` returns 3.
6. **read.** `argfd()` turns 3 into the entry. `fileread()` locks inode 2 and calls `readi()` at offset 0 for 100 bytes. `readi()` maps block 0 of the file to a disk block with `bmap()`, gets the buffer with [`bread()`](/xv6-disk-layout-and-buffer-cache#bread-brelse), which takes `bcache.lock` and then the buffer's sleep-lock and reads the disk on a miss, copies 100 bytes to `buf` with `either_copyout()`, and gives the buffer back with `brelse()`. The offset becomes 100, `iunlock()` releases the inode, and `read()` returns 100.
7. **close.** `sys_close()` clears slot 3, and `fileclose()` drops `ref` from 1 to 0, marks the entry free and calls `iput()` inside a transaction. Inode 2 still has a link, from the root directory, so `iput()` only drops the reference, and the inode stays cached until its slot is needed.

Every lock held while the disk is read is a sleep-lock: an inode's lock in steps 2, 3 and 6, and a buffer's lock whenever `bread()` misses in the cache. The spinlocks `log.lock`, `itable.lock`, `ftable.lock` and `bcache.lock` are each held for a few instructions and never across a disk read.

## Devices: mknod() and the devsw table {#devices}

A device in xv6 is an inode of type `T_DEVICE`. It has a major and a minor number and no data blocks. `sys_mknod()` creates one with `create(path, T_DEVICE, major, minor)` inside a transaction and then drops the inode ([`sys_mknod()`](xv6:kernel/sysfile.c#sys_mknod)). The kernel maps major numbers to drivers with a table of function pointers:

```c id="devsw-up"
// map major device number to device functions.
struct devsw {
  int (*read)(int, uint64, int);
  int (*write)(int, uint64, int);
};

extern struct devsw devsw[];

#define CONSOLE 1
```

Source: [`kernel/file.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.h#L32-L40).

The array `devsw` has `NDEV` entries, which is 10, and only entry 1 is filled. At boot, `consoleinit()` stores `consoleread` and `consolewrite` in `devsw[CONSOLE]` ([the first of the two lines](xv6:kernel/console.c#L201)). A driver function receives a flag saying whether the address is a user address, the address and the count. It receives no offset and no minor number, so a device has no position in xv6, and all minor numbers of a major number reach the same driver.

![On the left, a struct file with type FD_DEVICE and major 1. An arrow goes to fileread(), which branches three ways by type: FD_PIPE to piperead(), FD_INODE to readi() under ilock(), and FD_DEVICE to devsw[1].read. The devsw table on the right has 10 rows numbered 0 to 9; row 1 holds consoleread and consolewrite, and the other rows are null, so a read through them returns -1.](figures/devsw.svg)

*Figure 5. `fileread()` dispatches on the type of the open file; for a device, the major number selects a row of `devsw`.*

The console file itself is made by the first user program:

```c id="init-up"
  if (open("console", O_RDWR) < 0) {
    mknod("console", CONSOLE, 0);
    open("console", O_RDWR);
  }
  dup(0); // stdout
  dup(0); // stderr
```

Source: [`user/init.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/init.c#L19-L24).

On the first boot of a fresh disk image the name `console` does not exist, so the first `open()` fails, `mknod()` creates the device inode, and the second `open()` succeeds. On later boots the first `open()` succeeds. Either way init has no descriptors yet, so the open returns 0, and the two `dup()` calls return 1 and 2. All three descriptors share one entry of type `FD_DEVICE`, readable and writable, with `ref` 3. Every other process descends from init through `fork()`, so its descriptors 0, 1 and 2 lead to this same entry until it closes or replaces them. While the shell runs a simple command such as `cat README`, with no redirection, that single entry has a `ref` of 9: three each for init, the shell and the command.

The checks give two different failures for a missing driver. A device with major number 7 opens successfully, because 7 is below 10, but every `read()` and `write()` on it returns -1, because `devsw[7]` holds null pointers. A device with major number 12 cannot even be opened. The console driver itself, with its line editing and the UART, is the subject of [the next chapter](/xv6-console-and-uart#consoleread).

> [!DEEPER] Going deeper
> **How many open files.** `NFILE` limits open-file entries, and descriptors that share an entry through `dup()` or `fork()` do not use more of them. A single process cannot fill the table, because it has only 16 slots. Even a process that closes its inherited descriptors holds at most 16 entries, so at least $\lceil 100/16 \rceil = 7$ processes, each opening files independently, are needed before `filealloc()` returns 0. If each keeps the three console descriptors, it has 13 slots left, and the count rises to $\lceil 100/13 \rceil = 8$.
>
> **Negative counts in older xv6.** The `n < 0` tests in `fileread()` and `filewrite()` are recent. In earlier versions of xv6-riscv, such as commit 5474d4b, the first test is only `f->readable == 0` or `f->writable == 0`. A negative count then reaches `readi()` as a huge unsigned number, and at offset 0 `readi()` cuts it down to the file size, so `read(fd, &c, -1)` in the `flags` program would return 5 and copy all 5 bytes of `hello` over the single byte `c`. For a file, the write side was already safe by accident: the piece loop of `filewrite()` never runs for a negative count, and the call returns -1.
>
> **Linux.** The same three tables appear as each task's `files_struct` with its descriptor table, `struct file` (one per open), and the inode. Linux adds a close-on-exec bit per descriptor, `lseek()` to move the offset (xv6 has no system call that sets it), `pread()` and `pwrite()`, which take an explicit offset and leave the shared one alone, and an `O_APPEND` that moves the offset to the end of the file under the inode lock before every write, which is the lab below.

<Quiz id="q8" />

## Lab: appending with O_APPEND {#lab}

This lab runs on your checkout of xv6. It shows that the shell's `>>` overwrites the start of a file, because xv6 has no append mode, and then adds one.

**Read.** The inode case of `filewrite()` ([the piece loop](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L153-L173)), the end of `sys_open()` above, and [`parseredirs()`](xv6:user/sh.c#parseredirs) in the shell. Find the flags the shell passes for `>` and for `>>`.

**Run.** Start xv6 with `make qemu` and type:

```text id="lab-before-out"
$ echo hello > log
$ echo hi >> log
$ cat log
hi
lo
```

**Observe.** `>>` opens `log` with `O_WRONLY | O_CREATE` and no truncation, so the new open file starts at offset 0. `echo` writes `hi` and a newline over the first three of the six bytes of `hello` and its newline, and `lo` with the old newline survives.

**Change.** Add the flag, a field of `struct file` to remember it, and a line in `filewrite()` that moves the offset to the end of the file while the inode is locked. Then let the shell ask for the flag:

```diff id="lab-diff-1"
--- a/kernel/fcntl.h
+++ b/kernel/fcntl.h
@@ -5 +5,2 @@
 #define O_TRUNC  0x400
+#define O_APPEND 0x800
--- a/kernel/file.h
+++ b/kernel/file.h
@@ -5,2 +5,3 @@
   char writable;
+  char append;
   struct pipe *pipe; // FD_PIPE
--- a/kernel/sysfile.c
+++ b/kernel/sysfile.c
@@ -385,2 +385,3 @@
   f->writable = (omode & O_WRONLY) || (omode & O_RDWR);
+  f->append = (omode & O_APPEND) != 0;
 
```

```diff id="lab-diff-2"
--- a/kernel/file.c
+++ b/kernel/file.c
@@ -161,2 +161,4 @@
       ilock(f->ip);
+      if (f->append)
+        f->off = f->ip->size;
       if ((r = writei(f->ip, 1, addr + i, f->off, n1)) > 0)
--- a/user/sh.c
+++ b/user/sh.c
@@ -397,3 +397,3 @@
     case '+': // >>
-      cmd = redircmd(cmd, q, eq, O_WRONLY | O_CREATE, 1);
+      cmd = redircmd(cmd, q, eq, O_WRONLY | O_CREATE | O_APPEND, 1);
       break;
```

**Check.** Rebuild, boot and repeat the commands:

```text id="lab-after-out"
$ echo hello > log
$ echo hi >> log
$ cat log
hello
hi
```

Each write through the `>>` descriptor now starts at the current size, read under the same lock hold as the write. Setting `f->off` once in `sys_open()` would not be enough: two processes appending to one file would each start from the size they saw at open, and the second would overwrite the first. As a last exercise, predict what `cat log` prints when the kernel part of the patch is applied but the shell still passes the old flags, then try it.
