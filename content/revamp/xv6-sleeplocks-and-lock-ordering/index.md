---
title: "Sleep-Locks, Lock Ordering and the Races xv6 Avoids"
slug: "xv6-sleeplocks-and-lock-ordering"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 holds a lock across a disk read with its sleep-lock, when a sleep-lock is the right choice over a spinlock, every lock in the kernel and the order in which they are taken, how the file system avoids deadlock, and the races the locks prevent."
tags: [xv6, risc-v, sleeplock, locking, deadlock, lock-ordering, race-condition, kernel]
series: "xv6"
series_order: 22
teaches: [xv6-sleeplock, xv6-spin-vs-sleep-lock, xv6-lock-list, xv6-lock-order, xv6-fs-deadlock-avoidance, xv6-race-examples]
mentions: [blocking-mutex, lock-ordering-proof, resource-ordering, deadlock-definition, linux-spinlocks]
prerequisites: [xv6-spinlocks, deadlock-prevention]
merged_from: []
---

A spinlock suits a critical section that lasts a few instructions. Some critical sections in a kernel last much longer. A process that reads a file block must keep other processes away from that block until the disk has delivered it, and that takes as long as the disk takes. xv6 has a second kind of lock for such cases, the **sleep-lock**, in [sleeplock.c](xv6:kernel/sleeplock.c). A process that finds a sleep-lock held goes to sleep instead of spinning, and the holder may itself sleep while it holds the lock.

This chapter reads the sleep-lock line by line, says when to use each kind of lock, lists every lock in xv6 and the order in which they are taken, and shows how the file system avoids deadlock and which races the locks prevent. The general ideas come from the operating systems series: the [blocking mutex](/mutexes#blocking-mutex), the [definition of deadlock](/deadlock#definition) and the proof that [a global lock order prevents it](/deadlock-prevention#ordering-proof).

**Prerequisites:** [Spinlocks in xv6](/xv6-spinlocks) for [`acquire()`](/xv6-spinlocks#acquire), [`release()`](/xv6-spinlocks#release) and [the rule that a hart keeps interrupts off while it holds a spinlock](/xv6-spinlocks#why-interrupts-off), and [sleep and wakeup](/xv6-sleep-and-wakeup#sleep-prepare) for `sleep_prepare()`, `sleep()` and `wakeup()`.

## Why a second kind of lock {#why-sleep}

Holding a spinlock has two costs that grow with the length of the critical section. While a hart holds one, its interrupts are off, so the timer cannot preempt the holder and the hart runs nothing else, and every other hart that wants the lock spins in `acquire()`. The holder also may not sleep: `sched()` [panics with `sched locks`](/xv6-spinlocks#debugging) when a process gives up the CPU while it holds any spinlock other than its own `p->lock`.

A disk read is exactly the kind of wait that must not happen under a spinlock. Suppose a read takes 1 ms, as on a hard disk, and the hart runs at 1 GHz. A hart that spins for the whole read wastes $10^{6}$ cycles, and the holder's hart wastes as many, because it cannot switch to another process while it waits. Worse, the holder cannot wait at all in the way a disk read requires: the disk driver puts the reading process to sleep until the completion interrupt arrives, and a process that holds a spinlock may not sleep.

A sleep-lock removes both costs. A process that finds it held calls `sleep()`, so its hart runs some other process. The holder keeps interrupts on and may sleep while it holds the lock, for example inside the disk driver. Figure 1 compares the two.

![Two panels, each with rows for hart 0, hart 1 and the disk, and time running to the right. Top panel, a spinlock held across a disk read: on hart 0, P holds the lock and waits for the disk with interrupts off, running nothing else; on hart 1, Q spins in acquire() for the same stretch; both bars are red. Bottom panel, a sleep-lock: on hart 0, P locks and starts the read, then other processes run, then P wakes and releases; on hart 1, Q finds the lock held and sleeps, then other processes run, then Q takes the lock. The disk is busy reading the block in the middle of both panels.](figures/why-sleep.svg)

*Figure 1. A disk read under a spinlock and under a sleep-lock. With the sleep-lock, both harts keep doing useful work while the disk is busy.*

The price is that a sleep-lock costs more to take and release, and it can only be used where sleeping is allowed, which rules out interrupt handlers.

## struct sleeplock and acquiresleep() {#acquiresleep}

The lock is a small structure:

```c id="sleeplock-h-up"
// Long-term locks for processes
struct sleeplock {
  uint locked;        // Is the lock held?
  struct spinlock lk; // spinlock protecting this sleep lock

  // For debugging:
  char *name; // Name of lock.
  int pid;    // Process holding lock
};
```

The whole file: [`kernel/sleeplock.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sleeplock.h#L1-L9).

`locked` is the lock itself: 1 while some process holds it, 0 when it is free. `lk` is an ordinary spinlock that protects `locked` and `pid`. It is held only for the few instructions that test or change those fields, never for as long as the sleep-lock is held. `name` labels the lock for debugging, and `pid` records which process holds it. A spinlock [records its holder as a CPU](/xv6-spinlocks#struct-spinlock), because it belongs to a hart for a short stretch with interrupts off. A sleep-lock belongs to a process, which may move from hart to hart while it holds the lock.

Taking the lock follows the waiting pattern of [sleep and wakeup](/xv6-sleep-and-wakeup#sleep-prepare), with the inner spinlock `lk->lk` as the condition lock, "`locked` is 0" as the condition, and the address of the sleep-lock as the channel:

```c id="acquiresleep-up"
void
acquiresleep(struct sleeplock *lk)
{
  acquire(&lk->lk);
  while (lk->locked) {
    sleep_prepare(lk);
    release(&lk->lk);
    sleep();
    acquire(&lk->lk);
  }
  lk->locked = 1;
  lk->pid = myproc()->pid;
  release(&lk->lk);
}
```

Full function: [`acquiresleep()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sleeplock.c#L21-L34).

The process takes `lk->lk` and tests `locked`. While the lock is held, it registers on the channel `lk` with `sleep_prepare()`, releases the spinlock, sleeps, takes the spinlock again and tests once more. When it finds `locked` equal to 0, it sets it to 1, records its pid and releases the spinlock. From then on it holds the sleep-lock but no spinlock: interrupts are back on, the timer can preempt it, and it may sleep for other reasons.

The inner spinlock makes the test and the set one step. Two processes on two harts cannot both see `locked` equal to 0, because each tests and sets it while holding `lk->lk`. Registering before the release is what keeps the wakeup from being lost. If the holder releases the sleep-lock between this process's `release(&lk->lk)` and its `sleep()`, the holder's `wakeup()` clears this process's channel, and `sleep()` returns at once.

<Quiz id="q1" />

## releasesleep() and holdingsleep() {#releasesleep}

The other two functions are just as short:

```c id="releasesleep-up"
void
releasesleep(struct sleeplock *lk)
{
  acquire(&lk->lk);
  lk->locked = 0;
  lk->pid = 0;
  wakeup(lk);
  release(&lk->lk);
}

int
holdingsleep(struct sleeplock *lk)
{
  int r;

  acquire(&lk->lk);
  r = lk->locked && (lk->pid == myproc()->pid);
  release(&lk->lk);
  return r;
}
```

Both functions: [the end of sleeplock.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sleeplock.c#L36-L55).

`releasesleep()` clears `locked` and `pid` and wakes the channel, all under `lk->lk`. `wakeup()` makes every process waiting on that channel runnable. If three processes wait for the lock, all three wake up. Whichever of them takes `lk->lk` first finds `locked` equal to 0 and gets the sleep-lock; the other two find it set again and go back to sleep. A process that calls `acquiresleep()` at the right moment can even take the lock before any of the woken ones runs. The lock is therefore unfair: it makes no promise about who gets it next, and in principle one waiter can lose every time.

`holdingsleep()` answers "does the calling process hold this lock?" by comparing pids. The file-system code uses it for sanity checks: `iunlock()` panics unless the caller holds the inode's lock, and `bwrite()` and `brelse()` panic unless the caller holds the buffer's lock. `releasesleep()` itself checks nothing, so these callers check first.

Figure 2 collects the states of one sleep-lock.

![A state diagram drawn as four boxes from top to bottom. Free: locked = 0, pid = 0. An arrow labelled P calls acquiresleep() leads to Held: locked = 1, pid = the holder. An arrow labelled Q, R call acquiresleep(): sleep leads to Held by P, with waiters: locked = 1, pid = P, and Q and R SLEEPING with chan = lk. An arrow labelled P calls releasesleep(): wakeup(lk) leads to Free, waiters woken: locked = 0, pid = 0, Q and R RUNNABLE. From there an arrow loops back up to Held. A note says that the first of Q and R to take lk->lk holds the lock, and the other finds locked = 1 and sleeps again.](figures/sleeplock-states.svg)

*Figure 2. The states of a sleep-lock. Releasing it wakes all waiters, and they race for it again.*

Two consequences of this design come up often in interviews.

- **A sleep-lock is not recursive.** A process that calls `acquiresleep()` on a lock it already holds finds `locked` set, goes to sleep, and waits for a release that only it could perform. Nothing panics; the process sleeps forever. The spinlock's `acquire()` catches the same mistake with [`panic: acquire`](/xv6-spinlocks#acquire), because it compares the recorded hart with the caller's. `acquiresleep()` records a pid but never compares it with the caller's.
- **Waiting for a sleep-lock ignores kill.** The loop in `acquiresleep()` never calls `killed()`. When [`kkill()`](/xv6-fork-exit-wait-kill#kkill) makes a waiting process runnable, the process finds the lock still held and sleeps again. A killed process therefore waits for the lock first and notices the kill later, on its way back to user space.

The site's [tour of sleep-locks](https://xv6.jyotiprakash.org/tours/17-sleep-locks.html) covers [acquiresleep()](xv6:kernel/sleeplock.c#acquiresleep) and `releasesleep()` on the annotated source.

<Quiz id="q2" />

## Choosing a spinlock or a sleep-lock {#spin-vs-sleep}

The two locks differ in what a waiter does, what the holder may do, and where they may be used.

| | Spinlock | Sleep-lock |
|---|---|---|
| A waiter | spins in `acquire()` with interrupts off | sleeps; its hart runs another process |
| Interrupts while held | off on the holder's hart | on |
| The holder may sleep | no (`sched locks`) | yes |
| Usable in an interrupt handler | yes | no |
| Holder recorded as | a CPU (`lk->cpu`) | a process (`lk->pid`) |
| Taking it twice | `panic: acquire` | sleeps forever |
| Cost when free | one atomic swap and `push_off()` | a spinlock taken and released |

The rule of thumb follows from the first three rows. Use a spinlock when the critical section is short and never waits: a list update, a counter, a process's state. Use a sleep-lock when the critical section may wait a long time, above all for a device. xv6 has exactly three kinds of sleep-lock:

- one in each of the 30 buffers of the [buffer cache](/xv6-disk-layout-and-buffer-cache#sleeplock), held while a process reads or changes a block, which may include waiting for the disk to read it;
- one in each of the 50 entries of the [inode table](/xv6-inodes#iget-ilock), held while a process reads or changes an inode and its file, which may take several block reads;
- `tx_lock` in the [UART driver](/xv6-console-and-uart#uartwrite), held by a process while it sends a batch of bytes and sleeps whenever the UART cannot take the next one.

That makes $30 + 50 + 1 = 81$ sleep-locks, each with its own spinlock inside. The third one is the clearest example of why the choice matters:

```c id="uartwrite-up"
void
uartwrite(char buf[], int n)
{
  acquiresleep(&tx_lock);

  int i = 0;
  while (i < n) {
    sleep_prepare(&tx_chan);
    if (ReadReg(LSR) & LSR_TX_IDLE) {
      WriteReg(THR, buf[i]);
      i += 1;
    } else {
      sleep();
    }
  }

  releasesleep(&tx_lock);
}
```

Full function: [`uartwrite()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/uart.c#L79-L96).

`consolewrite()` passes the bytes of a `write()` to `uartwrite()` in batches of at most 32. The lock keeps two writers from mixing their bytes inside one batch, and it must stay held while its holder sleeps between bytes, waiting for the UART's transmit interrupt. A spinlock could do the first job but not the second.

The other rule is about nesting. A process must never call `acquiresleep()` while it holds a spinlock: if the sleep-lock is held, `sleep()` takes `p->lock` on top of the spinlock and `sched()` panics with `sched locks`. The reverse is normal. A process that holds a sleep-lock takes spinlocks all the time, for example `bcache.lock` or the disk driver's lock while it holds a buffer.

<Quiz id="q3" />

### Never in an interrupt handler {#no-interrupts}

An interrupt handler must not call `acquiresleep()`, for three reasons.

1. **There may be no process to put to sleep.** The [scheduler loop turns interrupts on](/xv6-scheduler-and-swtch#interrupt-window) for a moment with no current process, so an interrupt can arrive while `myproc()` returns 0. A handler there would reach `lk->pid = myproc()->pid` and dereference a null pointer, or, if the lock were held, `sleep_prepare()` would do the same.
2. **The wrong process would sleep.** If a process is running, the handler runs on that process's kernel stack, and sleeping would stop that process for a reason that has nothing to do with it. If that process holds the very sleep-lock the handler wants, it waits for itself forever.
3. **The device would fall silent.** `devintr()` [completes an interrupt at the PLIC](/xv6-device-interrupts-and-kerneltrap#plic) only after the handler returns. A handler asleep inside `uartintr()` or `virtio_disk_intr()` keeps that device's interrupt claimed, so no further interrupt from it is delivered.

This is why every lock that a handler takes is a spinlock: `tickslock` in `clockintr()`, `cons.lock` in `consoleintr()`, `disk.vdisk_lock` in `virtio_disk_intr()`, and the `p->lock` of every process in the `wakeup()` calls they make. The comment above `uartwrite()` says the same about `tx_lock`: the function blocks, "so it cannot be called from interrupts, only from write() system calls."

<Quiz id="q4" />

### The one sleep-lock taken under a spinlock {#iput}

There is one place where xv6 calls `acquiresleep()` with a spinlock held, and it shows what makes such a call safe. [`iput()`](/xv6-inodes#iput) drops a reference to an in-memory inode, and when the last reference to a file with no links goes away, it frees the file:

```c id="iput-up"
void
iput(struct inode *ip)
{
  acquire(&itable.lock);
  // ...
  int last = (ip->ref == 1 && ip->valid && ip->nlink == 0);
  // ...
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
  // ...
}
```

Full function: [`iput()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L349-L378).

The call to `acquiresleep()` happens with `itable.lock` held, yet it never sleeps. A process can lock an inode only through a reference it holds, and `ref == 1` says that the only reference is the caller's. So the sleep-lock is free, `acquiresleep()` passes its loop without sleeping, and `sched()` is never reached. The code then releases `itable.lock` before `itrunc()`, which reads and writes disk blocks and may really sleep. Holding `itable.lock` from the test of `ref` through the locking matters: no other hart can find the inode in the table and take a new reference in between.

## Every lock in xv6 {#lock-list}

A lock protects data only by convention: every piece of code that touches the data must hold the lock. The source says in comments which data each lock covers, as in `struct inode`, where the comment on the sleep-lock reads "protects everything below here". The table lists the spinlocks of the kernel.

| Lock | Protects | Taken in a handler |
|---|---|---|
| `kmem.lock` | the free-page list | no |
| `pid_lock` | `nextpid` | no |
| `wait_lock` | every `p->parent`; condition lock of `kwait()` | no |
| `p->lock`, one per process | `state`, `chan`, `killed`, `xstate`, `pid` | yes, in `wakeup()` |
| `tickslock` | `ticks` | yes, `clockintr()` |
| `cons.lock` | the console's input buffer and indices | yes, `consoleintr()` |
| `pr.lock` | the console during one `printk()` | yes, `devintr()` on an unexpected interrupt |
| `disk.vdisk_lock` | the virtio rings and descriptors | yes, `virtio_disk_intr()` |
| `pi->lock`, one per pipe | the pipe's buffer, counters and open flags | no |
| `ftable.lock` | allocation and `ref` of open-file entries | no |
| `itable.lock` | the inode table's `ref`, `dev`, `inum` | no |
| `log.lock` | the log header and its counters | no |
| `bcache.lock` | the buffer list, `refcnt` and block identities | no |

The three kinds of sleep-lock complete the list, and no handler takes any of them: a buffer's `lock` protects the block's `data` and `valid`, an inode's `lock` protects the inode's fields from `valid` on and its file, and `tx_lock` lets one writer at a time use the UART transmitter. The inner `lk` of every sleep-lock is a spinlock as well.

Each lock also carries a name, the string passed to `initlock()` or `initsleeplock()`, which is what `lk->name` shows in a debugger. Most names repeat the variable, as `ftable` and `log` do. The others are `nextpid` for `pid_lock`, `proc` for every `p->lock`, `time` for `tickslock`, `virtio_disk` for `disk.vdisk_lock`, `pipe` for every `pi->lock`, `buffer` and `inode` for the two sleep-locks of the file system, `uart` for `tx_lock`, and `sleep lock` for the inner `lk`.

Two things are missing from the list on purpose. The per-hart `struct cpu` has no lock, because only its own hart touches it, with interrupts off. And `begin_op()` is not a lock, but it behaves like one for ordering: a process inside a file-system operation holds a reservation of log space, and another process may have to wait until that reservation is given back.

<Quiz id="q5" />

## The order of the locks {#lock-order}

Holding one lock while taking another is common in xv6, and every such pair is a chance for deadlock. If one path takes A and then B while another takes B and then A, each can end up holding one lock and waiting for the other. The cure, [resource ordering](/deadlock-prevention#circular-wait), is a global order: if every path takes locks in the same order, the waits can never form a cycle. xv6 has no document that states its order, but the code follows one, and Figure 3 draws it.

![Locks drawn in four bands from top to bottom, with arrows pointing down to show that a lock in a higher band may be held while a lock in a lower band is taken. Band 1, waits that may sleep: begin_op's log reservation, then a directory inode's sleep-lock, then a child inode's sleep-lock, then a buffer's sleep-lock, with tx_lock, the UART's sleep-lock, beside them. Band 2, condition locks: wait_lock, tickslock, cons.lock, pi->lock, lk->lk (the spinlock inside every sleep-lock), vdisk_lock and log.lock. Band 3: p->lock. Band 4, leaf locks that take nothing inside: itable.lock, pid_lock, ftable.lock, bcache.lock, kmem.lock and pr.lock. An arrow labelled log_write() skips from log.lock past p->lock to bcache.lock. One dashed red arrow goes up from itable.lock to lk->lk, labelled iput(): free lock.](figures/lock-order.svg)

*Figure 3. The order in which xv6 takes its locks. Locks are taken downward; the one upward edge is the free sleep-lock in iput().*

Read from the top, the bands come from these rules in the code.

- **Sleep-locks before spinlocks.** Sleeping with a spinlock held panics, so every sleep-lock (and `begin_op()`, which may sleep) comes before every spinlock. Among the file-system waits, a process calls `begin_op()` first, then locks inodes, then buffers: `filewrite()` calls `begin_op()` and then `ilock()`, and `ilock()` calls `bread()`. When it needs two inodes, it locks the directory before the entry in it, as the next section explains.
- **Condition locks before `p->lock`.** `sleep_prepare()` and `wakeup()` take `p->lock` while the caller holds its condition lock, so every condition lock comes before every `p->lock`. That includes `wait_lock`, whose comment in `proc.c` says it "must be acquired before any p->lock": [`kexit()`](xv6:kernel/proc.c#kexit) holds it while it calls `wakeup()` and then takes its own `p->lock`, and [`kwait()`](xv6:kernel/proc.c#kwait) holds it while it takes each child's lock. `kfork()` keeps the same order the long way round: it releases the child's `p->lock`, takes `wait_lock` to set `np->parent`, releases it, and only then takes the child's lock again to make it runnable.
- **`p->lock` before the leaf locks.** `allocproc()` holds the new process's lock while it calls `allocpid()` and `kalloc()`, and `kfork()` holds it while `filedup()` takes `ftable.lock` and `idup()` takes `itable.lock`.
- **Some condition locks before leaf locks.** [`log_write()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/log.c#L223-L244) holds `log.lock` while `bpin()` takes `bcache.lock`. `pipewrite()` holds `pi->lock` while `copyin()` runs, and `copyin()` may allocate a page of a [lazily grown heap](/xv6-user-address-space#vmfault), which takes `kmem.lock`.
- **Leaf locks take nothing.** `kalloc()`, `allocpid()`, `filealloc()`, `bget()` and `printk()` release their lock without taking another one inside it. `bget()` releases `bcache.lock` before it calls `acquiresleep()` on the buffer, as the first rule demands.

Interrupt handlers fit the same order: they take a condition lock and then `p->lock` inside `wakeup()`. Their locks are never nested inside the spinlocks of the code they interrupt, because [a hart that holds any spinlock has its interrupts off](/xv6-spinlocks#why-interrupts-off), so no interrupt arrives there.

The one edge against the order is the dashed one from the [iput section](#iput): `itable.lock` held while the inode's inner spinlock is taken. If you draw one node per kind of lock, that edge closes a cycle: `kfork()` holds a `p->lock` while `idup()` takes `itable.lock`, `iput()` holds `itable.lock` while it takes an inner `lk`, and `releasesleep()` holds an inner `lk` while `wakeup()` takes `p->lock`. A tool that records only kinds of locks would report it. The cycle cannot become a deadlock, because the inode in question has a single reference, so no other process holds or waits for its sleep-lock. An order argument is about individual locks, and here an invariant of the data rules out the bad case.

The site's [tour of lock ordering](https://xv6.jyotiprakash.org/tours/18-lock-ordering.html) follows `wait_lock` and `p->lock` through `kexit()` and `kwait()`, and its [measured lock-order graph](https://xv6.jyotiprakash.org/tours/51-the-lock-order-graph-measured.html) records the nestings of a real boot.

<Quiz id="q6" />

## Deadlock in the file system {#fs-deadlock}

The file system is where a process most often wants two locks of the same kind, two inodes. A global order needs a rule for that too, and xv6's rule comes from the directory tree: lock a directory before an entry in it. Only two places in xv6 hold two inode locks at once.

- [`create()`](xv6:kernel/sysfile.c#create), called by `open()` with `O_CREATE`, by `mkdir()` and by `mknod()`, holds the parent directory's lock while it allocates and locks the new inode and adds the entry.
- [`sys_unlink()`](xv6:kernel/sysfile.c#sys_unlink) holds the parent's lock while it locks the inode it removes, so that it can check that a directory is empty and update both link counts.

xv6 refuses hard links to directories, so every directory has one parent. Locks taken "parent, then child" therefore always go down the tree, and two processes going down the tree can never wait for each other in a cycle. `sys_link()` needs two inodes too, the file and the directory that gets the new name, and they are in no such relation, so it avoids holding both. It locks the file, raises its link count, releases it, and only then looks up and locks the directory. If that second step fails, it locks the file once more and lowers the count again. All of this happens inside one transaction, so a crash between the steps leaves nothing behind.

Path lookup must be careful for a different reason: the names `.` and `..`. The loop of [`namex()`](/xv6-directories-and-paths#namex) holds one directory lock at a time:

```c id="namex-loop-up"
  while ((path = skipelem(path, name)) != 0) {
    ilock(ip);
    if (ip->type != T_DIR) {
      iunlockput(ip);
      return 0;
    }
    if (ip->nlink == 0) {
      iunlockput(ip);
      return 0;
    }
    if (nameiparent && *path == '\0') {
      // Stop one level early.
      iunlock(ip);
      return ip;
    }
    if ((next = dirlookup(ip, name, 0)) == 0) {
      iunlockput(ip);
      return 0;
    }
    iunlockput(ip);
    ip = next;
  }
```

The loop in [`kernel/fs.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L701-L722); the whole function is [`namex()`](xv6:kernel/fs.c#namex).

`dirlookup()` returns `next` with a new reference but no lock. `namex()` then releases the current directory with `iunlockput()`, and the next pass locks `next`. What passes from hand to hand is the reference: the walk takes the reference to the next inode before it drops the one to the current inode, but it never holds two locks. Figure 4 follows the lookup of `/a/b/c`.

![A grid with one column per inode, root, a, b and c, and one row per call of namex() on /a/b/c, time running down. iget(root): a reference to root. ilock(root): root locked. dirlookup(root, "a"): root locked, a reference to a. iunlockput(root): only the reference to a. ilock(a): a locked. dirlookup(a, "b"): a locked, a reference to b. iunlockput(a): only the reference to b. The same three steps for b and c follow, ending with a reference to c and no lock, which namex() returns. A note says that references overlap from one row to the next while at most one inode is locked at any time.](figures/namex-walk.svg)

*Figure 4. namex() on /a/b/c. The references are handed over; the locks are never held two at a time.*

A walk that held the parent while locking the child, the classic lock coupling of a tree walk, would deadlock twice over in a file system:

- On `.`, `next` is `ip` itself. The walk would call `acquiresleep()` on a lock it holds and, as the [releasesleep section](#releasesleep) showed, sleep forever.
- On `..`, `next` is the parent of `ip`. Holding the child while locking the parent goes up the tree, the opposite of `create()` and `sys_unlink()`, so a lookup of `b/..` and an unlink of `a/b` could each hold one of the two locks and wait for the other.

Figure 5 shows the first case.

![Two panels for the path a/. starting at directory a, each a list of calls with what they do. Lock coupling: ilock(a), P holds the lock of a; dirlookup(a, ".") returns a itself; ilock(next), P waits for a lock it holds, marked in red, with the note that P sleeps forever because nothing will ever release a. xv6's namex(): ilock(a); dirlookup(a, ".") gives a new reference to a; iunlockput(a) releases the lock and keeps the reference; ilock(next) finds a free and succeeds, marked in green. A note says the reference keeps a in memory between the two locks.](figures/namex-dot.svg)

*Figure 5. Looking up "." with lock coupling and with xv6's namex(). Releasing the directory before locking the next inode makes "." harmless.*

The reference is what makes the gap between the two locks safe. While no lock is held, another process may remove the name, but it cannot free the inode, because `next` still holds a reference to it.

[`create()`](/xv6-directories-and-paths#create) uses the same trick when the name already exists:

```c id="create-exists-up"
  if ((ip = dirlookup(dp, name, 0)) != 0) {
    iunlockput(dp);
    ilock(ip);
    if (type == T_FILE && (ip->type == T_FILE || ip->type == T_DEVICE))
      return ip;
    iunlockput(ip);
    return 0;
  }
```

The branch of `create()` in [`kernel/sysfile.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L280-L287).

Here the name may be `.` or `..`, as in `open("a/.", O_CREATE)`, so `ip` may be `dp` itself or its parent, and `create()` releases `dp` before it locks `ip`. Only when it has just allocated a fresh inode with `ialloc()` does it lock the child while holding the parent. That inode has no name in any directory yet, so no other process can hold it or wait for it. [`sys_unlink()`](/xv6-directories-and-paths#unlink) refuses the names `.` and `..` before it looks the entry up, for the same reason.

The log adds one more rule: `begin_op()` must come before any inode lock. Suppose a process held inode 7's lock and then called `begin_op()`, and found too little free log space, so that it had to [wait for a commit](/xv6-logging#begin-op). The commit starts only when every operation in progress has called `end_op()`. If one of those operations is waiting for inode 7, it never ends, the commit never starts, and the first process never gets past `begin_op()`. Every system call that changes the file system therefore calls `begin_op()` before it looks up or locks anything. `read()` and `fstat()` lock an inode without a transaction, which is safe because they never call `begin_op()` while they hold the lock.

xv6 has no rename system call. A rename moves a name from one directory to another, and two directories need not be parent and child of each other, so the tree gives no order for them. Real kernels need an extra rule for that case, as the box below describes.

> [!DEEPER] Going deeper
> **How real kernels order a rename.** Linux takes a per-file-system rename mutex before it locks the two parent directories, so that only one cross-directory rename at a time decides an order, and then locks an ancestor before its descendant, or, when neither contains the other, the two in a fixed order. Without such a rule, `rename("a/x", "b/y")` and `rename("b/z", "a/w")` on two harts would lock `a` and `b` in opposite orders. Adding a rename call to xv6 is a good exercise in exactly this problem.
>
> **Several buffers at once.** The band of sleep-locks has an order inside the buffers too. `bmap()` holds a file's indirect block while `balloc()` reads the bitmap block and `bzero()` reads the newly allocated block, and `itrunc()` holds the indirect block while `bfree()` reads the bitmap. Both go indirect block, then bitmap, then a block nobody else can reach yet, so they never wait for each other in a cycle. The commit's copying of log blocks to their homes holds two buffers as well, but it runs only when no operation is in progress.
>
> **Checking an order automatically.** Linux's lockdep records, for every class of lock, which classes were held when it was taken, and reports the first acquisition that would close a cycle, even if no deadlock happened in that run. Run over xv6, such a tool would flag the `iput()` edge, which is safe only because of the reference count. The site's [concept page on lock ordering](xv6:concept/lock-ordering) collects the order rules of `kexit()` and `kwait()`.
>
> **The older sleep-lock.** Earlier xv6 releases write the loop of `acquiresleep()` with a single call, `sleep(lk, &lk->lk)`, the older form of sleeping that received the condition lock as an argument and released it itself. The protocol is the same: test under `lk->lk`, sleep on the lock's address, test again. Linux's `struct mutex` refines the same idea: a waiter whose lock holder is running on another CPU spins for a while before it sleeps, because the holder will probably release the lock soon. The operating systems series compares the [kernel's spinlock rules](/synchronization-in-real-systems#kernel-spinlock) with these.

<Quiz id="q7" />

## Races the locks prevent {#races}

A missing lock seldom produces a panic or a hang. It produces wrong data, sometimes, on some runs. Each race below is what would happen in xv6 without one particular lock.

**Two harts get the same page.** `kalloc()` pops the head of the free list:

```c id="kalloc-up"
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if (r)
    kmem.freelist = r->next;
  release(&kmem.lock);

  if (r)
    memset((char *)r, 5, PGSIZE); // fill with junk
  return (void *)r;
}
```

Full function: [`kalloc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kalloc.c#L68-L82).

Without `kmem.lock`, two harts could both read the same head `r` before either stores `r->next`. Both would return the same page, perhaps one as a page table and the other as a process's stack, and each would overwrite the other's data. With the lock, the second hart reads the head only after the first has moved it. [The kalloc chapter](/xv6-kalloc#kmem-lock) has the details.

**A parent sleeps although its child has exited.** Without `wait_lock`, a child could exit and call `wakeup()` between its parent's scan of the process table and the parent's `sleep_prepare()`, and the parent would sleep beside a zombie it never collects. `wait_lock` closes that gap: the parent holds it from the scan through `sleep_prepare()`, and `kexit()` holds it while it calls `wakeup()` and becomes a `ZOMBIE`. [Why wait_lock exists](/xv6-fork-exit-wait-kill#wait-lock) follows the race step by step.

**Two buffers for one block.** If `bget()` released `bcache.lock` between finding no cached copy of a block and claiming a free buffer for it, two processes could each claim a buffer for the same block, and the changes made through one would be lost when the other was written back. [The buffer cache chapter](/xv6-disk-layout-and-buffer-cache#atomic) explains why the lookup and the claim sit in one critical section.

**Two lines mixed into one.** `printk()` holds `pr.lock` while it sends one message, so two harts printing `hello` at the same moment print two clean lines rather than something like `hheelllloo`. Each character is a single store to the UART, which is atomic, but the message as a whole is not. `cons.lock` is a different lock; it protects the line of typed input.

### A shared file offset {#offset}

After `fork()` or `dup()`, two descriptors can point to [one open-file entry](/xv6-file-descriptors#sharing), and the entry holds the offset `f->off` that `read()` and `write()` advance. The entry has no lock of its own for the offset. Instead, `fileread()` reads and updates the offset while it holds the inode's sleep-lock:

```c id="fileread-inode-up"
  } else if (f->type == FD_INODE) {
    ilock(f->ip);
    if ((r = readi(f->ip, 1, addr, f->off, n)) > 0)
      f->off += r;
    iunlock(f->ip);
```

The inode branch of `fileread()` in [`kernel/file.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L120-L124).

Suppose instead that the update came after `iunlock()`. Figure 6 follows two processes, A and B, that share an entry at offset 0 and each ask for 100 bytes.

![Two lanes, process A on the left and process B on the right, with time running down and the value of the shared f->off in a column between them. A calls readi() at offset 0 and gets bytes 0-99; the offset is 0. B calls readi() at offset 0 and gets bytes 0-99; the offset is still 0. A runs f->off += 100 and the offset becomes 100. B runs f->off += 100 and the offset becomes 200. A red box at the bottom says bytes 0-99 were delivered twice, bytes 100-199 were delivered to nobody, and the next read starts at byte 200.](figures/offset-race.svg)

*Figure 6. The offset race that would follow if fileread() updated f->off outside the inode lock. Bytes 0-99 are read twice and bytes 100-199 are skipped.*

Both processes read bytes 0-99, because each read the offset before the other had moved it. The offset then advances twice, to 200, so bytes 100-199 reach nobody. Because xv6 reads `f->off`, calls `readi()` and updates `f->off` inside one critical section of the inode lock, the second read always starts where the first stopped. `filewrite()` does the same for each piece it writes. A large write is split into [pieces of at most 3072 bytes](/xv6-logging#write-budget), each its own transaction, so each piece lands in its own place, but two large writes through one shared entry can interleave piece by piece.

The program below tests this on two harts. It writes the integers 0 to 999 to a file `nums`, opens the file once and forks. Parent and child then read through the shared descriptor one 4-byte integer at a time, and each counts its records and adds up their values:

```c id="shareoff-loop"
  fd = open("nums", O_RDONLY);
  pipe(p);
  int pid = fork();
  while (read(fd, &v, sizeof(v)) == sizeof(v)) { // shared offset
    n++;
    s += v;
  }
```

<details><summary>Full program</summary>

```c title="shareoff.c"
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int a[1000];

int
main(void)
{
  int p[2], v, n = 0, s = 0, m[2];
  for (int i = 0; i < 1000; i++)
    a[i] = i;
  int fd = open("nums", O_CREATE | O_WRONLY);
  write(fd, a, sizeof(a));
  close(fd);
  fd = open("nums", O_RDONLY);
  pipe(p);
  int pid = fork();
  while (read(fd, &v, sizeof(v)) == sizeof(v)) { // shared offset
    n++;
    s += v;
  }
  if (pid == 0) {
    m[0] = n, m[1] = s;
    write(p[1], m, sizeof(m));
    exit(0);
  }
  read(p[0], m, sizeof(m));
  wait(0);
  printf("records: %d, sum: %d\n", n + m[0], s + m[1]);
  exit(0);
}
```

</details>

The child sends its count and sum to the parent through a pipe, and the parent prints the totals:

```text id="shareoff-out"
$ shareoff
records: 1000, sum: 499500
```

How the records are split between parent and child changes from run to run, but together they always get 1000 records summing to $0 + 1 + \dots + 999 = 499500$. The sum is needed because the count alone cannot reveal the race. In the race of Figure 6, each record read twice is paired with one that is skipped, so the count still comes out right, but the sum drops by 1 for each such pair.

<Quiz id="q8" />

## Lab: a spinlock held across a disk read {#lab}

This lab breaks the [nesting rule](#spin-vs-sleep) on purpose and shows that the bug hides until a disk read actually happens.

**Read.** [`fileread()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/file.c#L106-L130), [`bread()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/bio.c#L91-L102) and [the sleep in the disk driver](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L285-L292). Find the path from `read()` to `sleep()` when a block is not in the cache.

**Change.** In your checkout, wrap the inode branch of `fileread()` in the spinlock `ftable.lock`:

```diff id="spinread-diff"
--- a/kernel/file.c
+++ b/kernel/file.c
@@ -118,10 +118,12 @@
       return -1;
     r = devsw[f->major].read(1, addr, n);
   } else if (f->type == FD_INODE) {
+    acquire(&ftable.lock);
     ilock(f->ip);
     if ((r = readi(f->ip, 1, addr, f->off, n)) > 0)
       f->off += r;
     iunlock(f->ip);
+    release(&ftable.lock);
   } else {
     panic("fileread");
   }
```

**Run.** Boot with `make qemu CPUS=1`, write a small file, read it back, and then read `README`:

```text id="spinread-out"
$ echo hi > x
$ cat x
hi
$ cat README
panic: sched locks
```

**Observe.** `cat x` works. The block of `x` was written a moment earlier and is still in the buffer cache, so `bread()` finds it, `ilock()` and `acquiresleep()` find their locks free, and nothing sleeps. `cat README` asks for a block that is not cached. `bread()` calls `virtio_disk_rw()`, which sleeps until the disk interrupt. `sleep()` takes `p->lock` on top of `ftable.lock`, and `sched()` finds two spinlocks held and panics. With interrupts off on the only hart, the disk's completion interrupt could not even have been delivered.

**Check.** Explain why the patched kernel would pass a test that only reads files written moments before. Then move the two added lines below `iunlock()`, so that the spinlock is taken and released after the inode lock is gone, and confirm that `cat README` works again: the spinlock no longer surrounds anything that can sleep.

The buffer sleep-lock that this lab trips over is the subject of [the next chapter](/xv6-disk-layout-and-buffer-cache), which opens the file system from the bottom: the layout of the disk, and the cache of 30 buffers through which every block passes.
