---
title: "Pipes in xv6: a Ring Buffer, Two Counters and Two Channels"
slug: "xv6-pipes"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 implements pipes: struct pipe with its 512-byte ring and two counters that only grow, pipealloc() and sys_pipe(), the writer that sleeps on a full pipe, the reader that takes what is there, and how closing the ends produces end of file."
tags: [xv6, risc-v, pipes, ipc, bounded-buffer, sleep-wakeup, file-descriptors, kernel]
series: "xv6"
series_order: 32
teaches: [xv6-struct-pipe, xv6-pipealloc, xv6-sys-pipe, xv6-pipewrite, xv6-piperead, xv6-pipeclose-eof]
mentions: [pipes-fifos, producer-consumer, condition-variable]
prerequisites: [xv6-disk-request-end-to-end, interprocess-communication, xv6-sleep-and-wakeup]
merged_from: []
---

A pipe is a one-way channel for bytes. What one process writes into the write end, another process reads from the read end, in the same order. The chapter on [interprocess communication](/interprocess-communication#pipes-fifos) describes pipes from the user's side, and the chapter on [creating processes](/processes-creating-processes#pipes) shows how `fork()` hands both ends to a child. This chapter reads the kernel side in xv6. The whole implementation is one short file, `kernel/pipe.c`, plus the system call `sys_pipe()`.

Inside, a pipe is the [bounded buffer](/bounded-buffer-problem#ring) of a producer and a consumer, built with one spinlock and two sleep channels in the role that [condition variables](/monitors#condition-variables) play in a monitor. Reading it shows the file layer, sleep and wakeup, and process exit working together on one small object.

**Prerequisites:** [files and file descriptors](/xv6-file-descriptors) for `struct file`, `filealloc()`, `fileclose()` and the descriptor table; [sleep and wakeup](/xv6-sleep-and-wakeup) for `sleep_prepare()`, `sleep()` and `wakeup()`; [copyin and copyout](/xv6-copyin-and-copyout) for moving bytes between user memory and the kernel.

## struct pipe: a ring and two counters {#struct-pipe}

Everything the kernel keeps for one pipe is in this structure:

```c id="struct-pipe-up"
#define PIPESIZE 512

struct pipe {
  struct spinlock lock;
  char data[PIPESIZE];
  uint nread;    // number of bytes read
  uint nwrite;   // number of bytes written
  int readopen;  // read fd is still open
  int writeopen; // write fd is still open
};
```

From [kernel/pipe.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L11-L20).

`data` is the buffer, 512 bytes long. `nread` counts every byte ever read from the pipe, and `nwrite` counts every byte ever written into it. `readopen` and `writeopen` say whether the read end and the write end are still open. `lock` protects all of these fields, and every function that uses a pipe after `pipealloc()` has built it takes the lock before it looks at any of them.

The two counters only grow. The kernel does not reset them when they pass the end of the array. A byte's place in `data` is its counter value modulo `PIPESIZE` instead: the next byte written goes into `data[nwrite % PIPESIZE]`, and the next byte to be read is `data[nread % PIPESIZE]`. Three facts follow, and the code relies on each of them.

- The pipe is **empty** when `nwrite == nread`.
- The pipe is **full** when `nwrite == nread + PIPESIZE`, that is, when the writer is a whole buffer ahead of the reader.
- The pipe holds `nwrite - nread` bytes at every moment.

Take a pipe into which 530 bytes have been written and from which 500 have been read. It holds $530 - 500 = 30$ bytes. The next byte to read is in slot $500 \bmod 512 = 500$, and the next byte written will go to slot $530 \bmod 512 = 18$. The 30 bytes sit in slots 500 to 511 and then 0 to 17: 12 at the end of the array and 18 at its start. The data has wrapped around, and no line of the code has to notice. The reader takes slots 500, 501 and so on, and after slot 511 the modulo brings it back to slot 0.

![Three rows of 16 boxes numbered 0 to 15, a pipe with 16 slots drawn small. Top row, empty: nread and nwrite are both 21, and both point at slot 5. Middle row: nread is 13 and nwrite is 19; the six bytes p, i, p, e, s and ! fill slots 13, 14, 15, 0, 1 and 2; nread points at slot 13 and nwrite at slot 3, and 19 − 13 = 6 bytes are in the pipe. Bottom row, full: nread is 4 and nwrite is 20, all 16 slots hold bytes, both counters point at slot 4, and 20 − 4 = 16.](figures/ring.svg)

*Figure 1. A ring of 16 slots instead of 512. In the empty row and the full row the read slot equals the write slot; only the counters tell the two apart.*

Free-running counters solve a problem that every ring buffer has. If the kernel kept only the two slot numbers, an empty pipe and a full pipe would look the same, because in both the read slot equals the write slot (the top and bottom rows of Figure 1). Rings that store slot numbers either leave one slot unused or keep a separate count of bytes. With counters, the difference is the count: 0 means empty and `PIPESIZE` means full.

The counters are 32-bit unsigned integers, so after $2^{32}$ bytes have passed through one pipe they wrap back to 0. Unsigned arithmetic in C is arithmetic modulo $2^{32}$, and 512 divides $2^{32}$, so the difference, the full test and the slot number all come out right across the wrap.

The bound of 512 bytes is also what gives a pipe its flow control. A writer that runs ahead of its reader fills the buffer and has to wait, and a reader that runs ahead finds the buffer empty and has to wait. The faster side is slowed to the pace of the slower one, and no program has to arrange it.

On RISC-V the structure takes 552 bytes: 24 for the spinlock, 512 for the data and 16 for the four 4-byte fields. Pipes get their memory from [`kalloc()`](/xv6-kalloc), which hands out whole 4096-byte pages, so each pipe occupies a page of which most stays unused.

> [!DEEPER] Going deeper
> The wrap is harmless only because `PIPESIZE` is a power of two. With a 500-byte buffer, the slot number would jump when `nwrite` wrapped: the last byte before the wrap would go to slot $(2^{32} - 1) \bmod 500 = 295$ and the next one to slot 0, skipping slots 296 to 499. The reader makes the same jump, because it uses the same formula, so the damage is elsewhere: the full test still lets the writer run a whole buffer ahead, and just after the wrap it reuses the slots at the start of the array while bytes written just before the wrap still sit there unread. Those bytes are overwritten, and the reader receives newer bytes in their place. The difference `nwrite - nread` would still be right, because it is computed modulo $2^{32}$ and never exceeds the buffer size. Testing this on xv6 would mean moving 4 GiB through one pipe, which takes a long time under QEMU, so it is a thought experiment best done on paper.

<Quiz id="q1" />

## pipealloc(): one pipe behind two files {#pipealloc}

A pipe needs three kernel objects: a `struct pipe` and two entries of the file table, one for each end. `pipealloc()` creates all three and connects them:

```c id="pipealloc-up"
int
pipealloc(struct file **f0, struct file **f1)
{
  struct pipe *pi;

  pi = 0;
  *f0 = *f1 = 0;
  if ((*f0 = filealloc()) == 0 || (*f1 = filealloc()) == 0)
    goto bad;
  if ((pi = (struct pipe *)kalloc()) == 0)
    goto bad;
  pi->readopen = 1;
  pi->writeopen = 1;
  pi->nwrite = 0;
  pi->nread = 0;
  initlock(&pi->lock, "pipe");
  (*f0)->type = FD_PIPE;
  (*f0)->readable = 1;
  (*f0)->writable = 0;
  (*f0)->pipe = pi;
  (*f1)->type = FD_PIPE;
  (*f1)->readable = 0;
  (*f1)->writable = 1;
  (*f1)->pipe = pi;
  return 0;
```

From [kernel/pipe.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L22-L46).

The function first takes two entries from the file table with `filealloc()`, then one page with `kalloc()` for the pipe. It marks both ends open, sets both counters to 0 and initialises the lock. Then it turns the two files into the two ends. `*f0` becomes the read end: type `FD_PIPE`, readable, not writable, pointing at the pipe. `*f1` becomes the write end, with the two flags the other way round. Both are handed back through the pointer arguments, and the caller decides which descriptors they get.

The flags in `struct file` are what make a pipe one-way. [`fileread()` and `filewrite()`](/xv6-file-descriptors#read-write) return -1 for a file whose `readable` or `writable` flag is 0, so a write to the read end fails before any code in `pipe.c` runs. A pipe file also has no use for the `off` field of `struct file`: a byte is consumed when it is read, so a pipe has no position to move.

If any of the three allocations fails, the code jumps to the label `bad:`, which frees the page if there is one and closes whichever files were allocated. Closing a half-built file is safe for a reason that is easy to miss. A free entry of the file table has type `FD_NONE`, because `fileclose()` sets that type when it frees an entry, and `filealloc()` changes only the reference count. A file becomes `FD_PIPE` only after the page exists. So when `bad:` closes a file that `filealloc()` just returned, `fileclose()` drops the reference to 0 and calls neither `pipeclose()` nor `iput()`. The whole function, with its cleanup, is [`pipealloc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L22-L56).

## sys_pipe(): two descriptors for the user {#sys-pipe}

The user calls `pipe(p)` with an array of two `int`s. The kernel side is [`sys_pipe()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L501-L530) in `kernel/sysfile.c`, shown here in two parts:

```c id="sys-pipe-a"
uint64
sys_pipe(void)
{
  uint64 fdarray; // user pointer to array of two integers
  struct file *rf, *wf;
  int fd0, fd1;
  struct proc *p = myproc();

  argaddr(0, &fdarray);
  if (pipealloc(&rf, &wf) < 0)
    return -1;
  fd0 = -1;
  if ((fd0 = fdalloc(rf)) < 0 || (fd1 = fdalloc(wf)) < 0) {
    if (fd0 >= 0)
      p->ofile[fd0] = 0;
    fileclose(rf);
    fileclose(wf);
    return -1;
  }
```

From [kernel/sysfile.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L501-L519).

`argaddr()` fetches the user's address without checking it; the check happens later, when `copyout()` writes through it. After `pipealloc()`, [`fdalloc()`](/xv6-file-descriptors#fd-table) puts each file into the lowest free slot of the process's descriptor table, which has 16 slots. In a program started by the shell, descriptors 0, 1 and 2 belong to the console, so the read end usually becomes descriptor 3 and the write end descriptor 4. If the table runs out after the first slot was taken, that slot is emptied again and both files are closed.

The last step copies the two numbers to the user:

```c id="sys-pipe-b"
  if (copyout(p->pagetable, p->sz, fdarray, (char *)&fd0, sizeof(fd0)) < 0 ||
      copyout(p->pagetable, p->sz, fdarray + sizeof(fd0), (char *)&fd1,
              sizeof(fd1)) < 0) {
    p->ofile[fd0] = 0;
    p->ofile[fd1] = 0;
    fileclose(rf);
    fileclose(wf);
    return -1;
  }
  return 0;
}
```

From [kernel/sysfile.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L520-L530).

The read end's number goes to the user's array at `fdarray`, and the write end's number 4 bytes further on, at `fdarray + sizeof(fd0)`. If the user passed a bad address, one of the two `copyout()` calls fails, and the system call undoes all of its work: both slots are emptied and both files closed. Closing the two files is also what frees the pipe. Closing the read end clears `readopen`, closing the write end clears `writeopen`, and `pipeclose()`, read [below](#close), frees the page once both are clear. The user sees -1 and no new descriptors.

![The objects after pipe(p) returns in a process started by the shell. At the top, the process's descriptor table: slots 0, 1 and 2 hold the console, slot 3 points to a struct file of type FD_PIPE with ref 1, readable 1 and writable 0, and slot 4 to a second struct file of type FD_PIPE with ref 1, readable 0 and writable 1. Both files point down to one struct pipe in a 4096-byte page, with nread 0, nwrite 0, readopen 1, writeopen 1, an empty 512-byte data array and the spinlock named pipe.](figures/objects.svg)

*Figure 2. After `pipe(p)`: two descriptors, two open files, one pipe. Both files point to the same `struct pipe`.*

The site xv6, line by line, shows [sys_pipe()](xv6:kernel/sysfile.c#sys_pipe) with every callee one click away.

<Quiz id="q2" />

## pipewrite(): copying in, sleeping when full {#pipewrite}

A `write()` on the write end reaches `filewrite()`, which passes the pipe, the user's buffer address and the byte count to [`pipewrite()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L76-L109). The first half of the function is the loop and its waiting:

```c id="pipewrite-a"
int
pipewrite(struct pipe *pi, uint64 addr, int n)
{
  int i = 0;
  struct proc *pr = myproc();

  acquire(&pi->lock);
  while (i < n) {
    if (pi->readopen == 0 || killed(pr)) {
      release(&pi->lock);
      return -1;
    }
    if (pi->nwrite == pi->nread + PIPESIZE) { //DOC: pipewrite-full
      wakeup(&pi->nread);
      sleep_prepare(&pi->nwrite);
      release(&pi->lock);
      sleep();
      acquire(&pi->lock);
```

From [kernel/pipe.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L76-L93).

`i` counts the bytes copied so far, and each turn of the loop moves at most one byte. Before every byte the writer checks two reasons to give up. If no read end is open, nobody will ever read what it writes, so the call returns -1. If the process has been [killed](/xv6-fork-exit-wait-kill#kkill), it should leave the kernel soon, so the call returns -1 as well. The checks run again after every sleep, because a writer can sleep for a long time on a full pipe, and in that time the reader may exit or someone may kill the writer. `kkill()` makes a sleeping process runnable, so a killed writer reaches the check on its next turn through the loop.

When the pipe is full, the writer waits for a reader to make room. This is the caller's pattern from [sleep and wakeup](/xv6-sleep-and-wakeup#sleep-prepare): while holding `pi->lock`, register on the channel `&pi->nwrite`, release the lock, sleep, and take the lock again. The `while` loop then tests everything again, because being woken only means that something happened to the pipe.

The `wakeup(&pi->nread)` just before the registration is easy to overlook, and the pipe cannot work without it. Readers are otherwise woken only at the end of a write. Take an empty pipe, a reader asleep on `&pi->nread`, and a writer that writes 600 bytes in one call. The writer copies 512 bytes, finds the pipe full and goes to sleep on `&pi->nwrite`. Without the early wakeup, the reader would still be asleep, waiting for bytes that are already there, and the writer would be asleep waiting for room that only the reader can make. Neither would run again. Figure 3 shows both versions side by side in time.

![Two panels, each with a writer lane on the left and a reader lane on the right and time running down. Top panel, the code as written: the reader's read() finds the pipe empty and sleeps on nread; the writer's write(600) copies 512 bytes and the pipe is full; the writer calls wakeup on nread and sleeps on nwrite, and an arrow from that box wakes the reader; the reader reads 512 bytes and calls wakeup on nwrite, and an arrow wakes the writer; the writer copies the last 88 bytes. Bottom panel, without the early wakeup: the same first two steps, then the writer sleeps on nwrite while the reader is still asleep on nread, and both lanes end in the words asleep for ever.](figures/wakeup.svg)

*Figure 3. The early `wakeup(&pi->nread)` in the full branch. Without it, a write larger than the free space leaves both processes asleep.*

The second half of the loop copies a byte when there is room:

```c id="pipewrite-b"
    } else {
      char ch;
      if (copyin(pr->pagetable, pr->sz, &ch, addr + i, 1) == -1) {
        if (i == 0)
          i = -1;
        break;
      }
      pi->data[pi->nwrite++ % PIPESIZE] = ch;
      i++;
    }
  }
  wakeup(&pi->nread);
  release(&pi->lock);

  return i;
}
```

From [kernel/pipe.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L94-L109).

[`copyin()`](/xv6-copyin-and-copyout#copyin) fetches one byte from the user's buffer, the byte goes into slot `nwrite % PIPESIZE`, and `nwrite` grows by one. If the user's address is bad, the copy fails and the loop stops: the call returns -1 when no byte was copied, and otherwise the number copied so far, a short write. When all `n` bytes are in, the writer wakes the readers, releases the lock and returns `n`.

Three properties of this loop come up often in interviews.

**The lock is held while user memory is read.** Holding a spinlock keeps interrupts off on this hart, so the code inside must not sleep. `copyin()` is allowed here because in xv6 it cannot sleep: it walks the page table in software, and when a lazily grown heap page is not mapped yet, `vmfault()` takes a fresh page from `kalloc()`, which does not sleep either. Copying one byte per call costs a page-table walk per byte, a price xv6 pays for simple code. A kernel in which touching user memory can wait for the disk cannot hold a spinlock across the copy: it either releases the lock around the copy or protects the pipe with a lock whose holder may sleep.

**A write is not one indivisible step.** While the writer sleeps on a full pipe it holds no lock, so another writer can put its own bytes in between. If two processes each write 600 bytes into one empty pipe, the reader can receive the first 512 bytes of one, then all 600 of the other, then the remaining 88 of the first. A write that fits into the free space when it starts is copied in one critical section, so it cannot be split.

**A process can block on its own pipe.** The kernel does not know which process will read. A program that writes 600 bytes into a pipe and only afterwards reads from the same pipe sleeps for ever inside its own `write()`: after 512 bytes the pipe is full, and the only process that could read is the writer, asleep. A single process can use a pipe as a buffer only for writes that fit.

> [!DEEPER] Going deeper
> POSIX promises more: a write of at most `PIPE_BUF` bytes is atomic, never interleaved with other writers even when it has to wait for room, and `PIPE_BUF` is at least 512. A kernel keeps that promise by waiting until all of a small write fits before copying any of it. xv6 makes no such promise, and its own programs do not depend on it. Linux pipes also hold much more than xv6's: 65536 bytes by default.
>
> Unix kernels also differ when the readers are gone. Linux sends the writer the signal `SIGPIPE`, which kills it unless it has asked otherwise, and the write fails with `EPIPE`. xv6 has no signals, so the write returns -1, and a writer that ignores the result keeps trying.
>
> Earlier releases of xv6 wrote the sleep as `sleep(&pi->nwrite, &pi->lock)`, and the two-argument sleep released the condition lock itself. The current code releases it in the caller, between `sleep_prepare()` and `sleep()`; the pipe logic is the same. The site xv6, line by line, shows [pipewrite()](xv6:kernel/pipe.c#pipewrite) with every caller and callee one click away.

<Quiz id="q3" />

## piperead(): taking what is there {#piperead}

A `read()` on the read end reaches `piperead()`. Its waiting loop was read line by line in [sleep and wakeup](/xv6-sleep-and-wakeup#piperead): while the pipe is empty and a write end is still open, the reader checks whether it was killed, registers on `&pi->nread`, releases the lock, sleeps and takes the lock again. When the loop ends, the pipe holds at least one byte, or no writer is left. Then the copy begins:

```c id="piperead-copy"
  for (i = 0; i < n; i++) { //DOC: piperead-copy
    if (pi->nread == pi->nwrite)
      break;
    ch = pi->data[pi->nread % PIPESIZE];
    if (copyout(pr->pagetable, pr->sz, addr + i, &ch, 1) == -1) {
      if (i == 0)
        i = -1;
      break;
    }
    pi->nread++;
  }
  wakeup(&pi->nwrite); //DOC: piperead-wakeup
  release(&pi->lock);
  return i;
}
```

From [kernel/pipe.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L129-L143).

The loop copies at most `n` bytes and stops early when the pipe becomes empty. A read therefore returns the bytes that are in the pipe, up to the count asked for, and does not wait for `n` bytes to arrive. A program that asks for 100 bytes from a pipe holding 30 gets 30 and must call `read()` again for more, which is why programs read pipes in a loop.

Inside the loop the byte is fetched into `ch`, copied out to the user, and only then is `nread` advanced. If `copyout()` fails, the byte stays in the pipe for the next read, and the call returns -1 if it copied nothing, or the count so far. After the loop the reader calls `wakeup(&pi->nwrite)`, since it may have made room for a sleeping writer, and returns `i`. Every byte that passes through a pipe is therefore copied twice, once by `copyin()` into the ring and once by `copyout()` into the reader's buffer; shared memory avoids both copies, and in exchange leaves the waiting and waking to the programs. The whole function is [`piperead()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L111-L143), and the site shows it as [piperead()](xv6:kernel/pipe.c#piperead).

**End of file** falls out of the same code. When the pipe is empty and `writeopen` is 0, the waiting loop's condition is false at once, the copy loop breaks before its first byte, and `piperead()` returns 0, which a program reads as end of file. Bytes still in the pipe when the last writer closes are not lost: the reader receives them first, and gets 0 only once the pipe is empty.

**Two channels** keep the two kinds of waiting apart. Readers sleep on `&pi->nread` and writers on `&pi->nwrite`, two addresses that belong to this pipe alone. With a single channel, each wakeup would wake the readers and the writers together. The `while` loops would send the wrong ones back to sleep, so the pipe would still work, with wasted trips through the scheduler. With two channels, each side wakes exactly the processes that wait for what it has just done, as a monitor would with two condition variables.

**Several readers** can share one read end after `fork()`, and several writers one write end. Each byte still goes to exactly one reader, the one holding the lock when it is copied, but how the bytes are split among the readers depends on the scheduler. A program that needs one orderly stream gives each end to a single process.

**Problem.** The shell runs `echo hello | cat`, with `echo`'s standard output on the write end of a fresh pipe and `cat`'s standard input on its read end (the [shell chapter](/xv6-shell-running-commands#pipeline) shows how it wires them). xv6's `echo` writes each argument with one `write()` and the newline with another, so it calls `write(1, "hello", 5)` and then `write(1, "\n", 1)`, and exits. `cat` reads with a 512-byte buffer. What values can `cat`'s calls to `read()` return, and what are `nwrite` and `nread` at the end?

> [!SOLUTION] Show solution
>
> 1. After `echo`'s first write, $\texttt{nwrite} = 5$; after its second, $\texttt{nwrite} = 5 + 1 = 6$. Each `pipewrite()` ends with `wakeup(&pi->nread)`.
> 2. If `cat` gets to run between the two writes, on another hart or after a timer interrupt, its first read finds 5 bytes and returns 5, and a later read returns 1. If it runs only after both writes, its first read returns 6. A read takes what is there, up to 512.
> 3. When `echo` exits, `kexit()` closes its descriptors. Once every descriptor for the write end is closed, `pipeclose()` sets `writeopen` to 0 and wakes the reader.
> 4. `cat`'s next read finds $\texttt{nread} = \texttt{nwrite} = 6$ with no writer, and returns 0. `cat` exits, having printed `hello` and a newline either way.

<Quiz id="q4" />

## Watching a pipe fill up {#full-run}

The program below fills a pipe on purpose. The child closes its own copy of the write end and pauses for 2 ticks before it reads anything, so the parent's write of 600 bytes runs into a pipe that nobody is reading:

```c title="pipefill.c"
#include "kernel/types.h"
#include "user/user.h"

char buf[1000];

int
main(void)
{
  int p[2], n;
  pipe(p);
  if (fork() == 0) {
    close(p[1]);
    pause(2);
    while ((n = read(p[0], buf, sizeof(buf))) > 0)
      printf("child: read returned %d\n", n);
    printf("child: read returned %d, end of file\n", n);
    exit(0);
  }
  close(p[0]);
  n = write(p[1], buf, 600);
  close(p[1]);
  wait(0);
  printf("parent: write returned %d\n", n);
  exit(0);
}
```

To show the moment the pipe fills, the kernel is patched to print both counters in the full branch of `pipewrite()`:

```diff id="full-diff"
--- a/kernel/pipe.c
+++ b/kernel/pipe.c
@@ -86,6 +86,7 @@
       return -1;
     }
     if (pi->nwrite == pi->nread + PIPESIZE) { //DOC: pipewrite-full
+      printk("pipe full: nwrite %d nread %d\n", pi->nwrite, pi->nread);
       wakeup(&pi->nread);
       sleep_prepare(&pi->nwrite);
       release(&pi->lock);
```

Booted on one hart with the program added to the file system, the patched kernel prints:

```text id="pipefill-out"
$ pipefill
pipe full: nwrite 512 nread 0
child: read returned 512
child: read returned 88
child: read returned 0, end of file
parent: write returned 600
```

On one hart the parent usually keeps running after `fork()`, so it reaches its `write()` before the child has run at all; if a timer interrupt lets the child go first, the child is pausing by the time the parent writes. Either way the parent copies 512 bytes, finds the pipe full, prints the counters, wakes nobody, since nobody is waiting on `&pi->nread`, and sleeps on `&pi->nwrite`. When the child's pause ends, it asks for 1000 bytes and receives 512, all that the pipe holds. Its `wakeup(&pi->nwrite)` makes the parent runnable, and the parent copies the remaining $600 - 512 = 88$ bytes into the now empty pipe. They fit, so the full branch does not run again. The parent's `write()` returns 600, and its `close(p[1])` drops the last reference to the write end, because the child closed its copy at the start. `pipeclose()` clears `writeopen` and wakes the child. The child's second read returns the 88 bytes and its third returns 0.

The child's second `read()` may run before or after the parent copies its 88 bytes. If it runs first, it finds the pipe empty with a writer still open and sleeps until the parent's final `wakeup(&pi->nread)`. Either way it gets 88, because the parent copies all 88 in one critical section, and either way the last read returns 0.

![Two columns, parent on the left as the writer and child on the right as the reader, with time running downward and the number of bytes in the pipe in the middle. The parent's write(600) copies 512 bytes, so the pipe holds 512; the pipe is full, the parent wakes readers and sleeps. The child closes p[1] and pauses for 2 ticks. Its read(1000) gets 512 and wakes the writer, and the pipe holds 0. The parent copies 88 bytes, so the pipe holds 88, and write returns 600; then close(p[1]) sets writeopen to 0. The child's read returns 88, the pipe holds 0, and its next read returns 0, end of file.](figures/timeline.svg)

*Figure 4. The run above as a timeline, in the order it usually takes on one hart. The middle column is `nwrite - nread`, the bytes in the pipe.*

<Quiz id="q5" />

## Closing an end: pipeclose() and end of file {#close}

The last function decides what the other side sees when an end goes away:

```c id="pipeclose-up"
void
pipeclose(struct pipe *pi, int writable)
{
  acquire(&pi->lock);
  if (writable) {
    pi->writeopen = 0;
    wakeup(&pi->nread);
  } else {
    pi->readopen = 0;
    wakeup(&pi->nwrite);
  }
  if (pi->readopen == 0 && pi->writeopen == 0) {
    release(&pi->lock);
    kfree((char *)pi);
  } else
    release(&pi->lock);
}
```

Full function: [`pipeclose()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L58-L74).

[`fileclose()`](xv6:kernel/file.c#fileclose) calls `pipeclose()` when the last reference to an end's `struct file` is dropped, and passes the file's `writable` flag to say which end it was. Closing the write end clears `writeopen` and wakes the readers: they take the bytes that are left, and then `read()` returns 0. Closing the read end clears `readopen` and wakes the writers, who find no reader and return -1. When both flags are 0, no file points to the pipe any more and its page goes back with `kfree()`. The lock is released before the page is freed, because the lock lives inside that page.

The flags are only 0 or 1, although many processes can hold descriptors for one end. The counting happens one level up. After `fork()` or `dup()`, every descriptor for an end points to the same `struct file`, and that file's `ref` counts them, as [shared files](/xv6-file-descriptors#sharing) explained. `pipeclose()` runs once per end, when `ref` reaches 0, so one flag per end is enough.

Every way of giving up a descriptor ends in `fileclose()`: `close()`, the cleanup in `sys_pipe()`, and process exit, where `kexit()` [closes every open descriptor](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L333-L340). A writer that exits or is killed without closing its end therefore still gives its readers end of file.

End of file needs every descriptor for the write end closed, in every process. The classic bug is a reader that inherits the write end through `fork()` and never closes it. The writer finishes and closes its copy, the write end's `ref` drops from 2 to 1, `pipeclose()` is not called, and the reader sleeps for ever in `piperead()`, waiting for a writer that is itself. In `pipefill` the child's `close(p[1])` before reading prevents exactly this, and the shell closes every end it does not use for the same reason ([closing the ends nobody uses](/xv6-shell-running-commands#closing)).

![Two cases, one above the other. Top, the bug: the child kept p[1]. The parent closes p[1], but the child's copy still points to the write end's struct file, whose ref goes from 2 to 1; pipeclose() is not called, writeopen stays 1 and the child sleeps on nread for ever. Bottom, the fix: the child closed p[1] at the start, so only the parent points to the write end, whose ref goes from 1 to 0; pipeclose() sets writeopen to 0 and calls wakeup on nread, and the child's read returns 0.](figures/eof.svg)

*Figure 5. End of file comes only when the last reference to the write end goes away. A forgotten copy in the reader keeps the pipe open.*

The other direction, writing with no reader, ends with -1 in xv6. The -1 can come after some bytes were already copied: if the reader goes away while the writer sleeps on a full pipe, the writer wakes, finds `readopen` 0 and returns -1, and the caller cannot tell how much was written. This small program tries each end:

```c title="pipeends.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int p[2], q[2];
  char c = 'x';

  pipe(p);
  printf("first pipe: read fd %d, write fd %d\n", p[0], p[1]);
  close(p[0]);
  printf("write, no reader left: %d\n", write(p[1], &c, 1));

  pipe(q);
  printf("second pipe: read fd %d, write fd %d\n", q[0], q[1]);
  printf("write to the read end: %d\n", write(q[0], &c, 1));
  close(q[1]);
  printf("read, no writer left: %d\n", read(q[0], &c, 1));
  exit(0);
}
```

On the unpatched kernel it prints:

```text id="pipeends-out"
$ pipeends
first pipe: read fd 3, write fd 4
write, no reader left: -1
second pipe: read fd 3, write fd 5
write to the read end: -1
read, no writer left: 0
```

The first pipe gets descriptors 3 and 4. Once its read end is closed, `pipewrite()` sees `readopen` 0 before copying anything and returns -1. The second pipe gets 3 and 5: slot 3 was freed by `close(p[0])`, and slot 4 still holds the first pipe's write end. The write to `q[0]` fails in `filewrite()`, because the read end is not writable. The last read returns 0 at once, because its pipe is empty and has no writer. When the program exits, `kexit()` closes the first pipe's write end, the last open end of that pipe, and `pipeclose()` frees its page.

The site's tour of [pipes](https://xv6.jyotiprakash.org/tours/39-pipes.html) follows one pipe from `pipe()` to the last close, and its concept page on [pipes and FIFOs](xv6:concept/pipes-fifos) links each step to the code.

<Quiz id="q6" />

<Quiz id="q7" />

## Lab: how often the writer waits {#lab}

This lab counts how many times a writer finds the pipe full, first with the 512-byte buffer and then with a 16-byte one.

**Read.** [pipewrite()](xv6:kernel/pipe.c#pipewrite) and [pipeclose()](xv6:kernel/pipe.c#pipeclose) in your checkout. Find the branch that runs when the pipe is full and the place where the pipe's page is freed.

**Change.** Apply the patch below to `kernel/pipe.c`. It adds a field `nfull` to `struct pipe`, sets it to 0 in `pipealloc()`, adds one to it each time `pipewrite()` enters the full branch, and prints it in `pipeclose()` just before the page is freed.

<details><summary>Full patch</summary>

```diff id="count-diff"
--- a/kernel/pipe.c
+++ b/kernel/pipe.c
@@ -17,6 +17,7 @@
   uint nwrite;   // number of bytes written
   int readopen;  // read fd is still open
   int writeopen; // write fd is still open
+  uint nfull;    // times a writer found the pipe full
 };
 
 int
@@ -34,6 +35,7 @@
   pi->writeopen = 1;
   pi->nwrite = 0;
   pi->nread = 0;
+  pi->nfull = 0;
   initlock(&pi->lock, "pipe");
   (*f0)->type = FD_PIPE;
   (*f0)->readable = 1;
@@ -68,6 +70,7 @@
   }
   if (pi->readopen == 0 && pi->writeopen == 0) {
     release(&pi->lock);
+    printk("pipe freed: a writer found it full %d times\n", pi->nfull);
     kfree((char *)pi);
   } else
     release(&pi->lock);
@@ -86,6 +89,7 @@
       return -1;
     }
     if (pi->nwrite == pi->nread + PIPESIZE) { //DOC: pipewrite-full
+      pi->nfull++;
       wakeup(&pi->nread);
       sleep_prepare(&pi->nwrite);
       release(&pi->lock);
```

</details>

**Run.** Add this program to `user/` as `pipecount.c` and `$U/_pipecount\` to `UPROGS` in the `Makefile`, as in [the workbench chapter](/xv6-workbench). The parent writes 2000 bytes in one call; the child reads with a 2000-byte buffer until end of file and reports what it got.

```c title="pipecount.c"
#include "kernel/types.h"
#include "user/user.h"
char buf[2000];

int
main(void)
{
  int p[2], n, reads = 0, total = 0;
  pipe(p);
  if (fork() == 0) {
    close(p[1]);
    while ((n = read(p[0], buf, sizeof(buf))) > 0) {
      reads++;
      total += n;
    }
    printf("reader: %d bytes in %d reads\n", total, reads);
    exit(0);
  }
  close(p[0]);
  n = write(p[1], buf, sizeof(buf));
  close(p[1]);
  wait(0);
  printf("writer: write returned %d\n", n);
  exit(0);
}
```

Boot with `make qemu CPUS=1` and run `pipecount`.

**Observe.**

```text id="count512-out"
$ pipecount
reader: 2000 bytes in 4 reads
pipe freed: a writer found it full 3 times
writer: write returned 2000
```

The writer copies 512 bytes with the lock held, finds the pipe full and sleeps. The reader takes all 512 in one read, because its buffer is larger than the pipe, and wakes the writer. This happens three times, for $3 \times 512 = 1536$ bytes. The last $2000 - 1536 = 464$ bytes fit, so the write ends without a fourth sleep, and the reader gets them in its fourth read. On one hart each read finds either a full pipe or the final 464 bytes, because the writer holds the lock for the whole of each turn, so the counts come out the same on every run. The three lines also come in a fixed order: the child prints, then its exit closes the read end, the last open end, which frees the pipe, and only then does the parent's `wait()` return.

**Change again.** Edit line 11 of `kernel/pipe.c` so that `PIPESIZE` is 16, rebuild and boot. Before you run `pipecount`, predict all three lines.

**Check.** Run it and compare.

> [!SOLUTION] Show solution
>
> ```text id="count16-out"
> $ pipecount
> reader: 2000 bytes in 125 reads
> pipe freed: a writer found it full 124 times
> writer: write returned 2000
> ```
>
> 1. Each turn of the writer now copies 16 bytes, and $2000 / 16 = 125$ exactly, so the write takes 125 turns.
> 2. The writer finds the pipe full after every turn except the last, because the last turn copies the final 16 bytes and leaves the loop with $i = n$. That gives $125 - 1 = 124$ sleeps.
> 3. Each of the 125 turns is taken by one read, so the reader needs 125 reads. Every byte still arrives, in order, and the write still returns 2000.
>
> In general a write of $n$ bytes into an empty pipe of size $s$, with a reader that always empties it, takes $\lceil n/s \rceil$ turns and sleeps $\lceil n/s \rceil - 1$ times. The size of a pipe decides how often the two sides take turns and nothing else: the counters, the full and empty tests and the wakeups do not depend on it, and 16 is a power of two, so even the wrap at $2^{32}$ stays harmless.

<Quiz id="q8" />

The next two chapters show the program that builds pipelines out of these pieces: [parsing a command line](/xv6-shell-parsing) into a tree, and [running it](/xv6-shell-running-commands#pipeline) with `pipe()`, two calls to `fork()` and `dup()`.
