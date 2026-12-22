---
title: "fork, exit, wait and kill in xv6"
slug: "xv6-fork-exit-wait-kill"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 creates, ends and collects processes: kfork() copying a process, kexit() turning it into a zombie and handing its children to init, kwait() collecting a zombie under wait_lock, and kkill() setting a flag that the victim acts on itself."
tags: [xv6, risc-v, process, fork, exit, wait, kill, zombie, locking, kernel]
series: "xv6"
series_order: 14
teaches: [xv6-kfork, xv6-kexit, xv6-reparent, xv6-kwait-wait-lock, xv6-kkill-killed-flag, xv6-zombie-slots]
mentions: [fork, fork-return-values, wait-waitpid, zombie, orphan-reparenting, exit-status-macros]
prerequisites: [xv6-struct-proc, processes-creating-processes, xv6-user-address-space]
merged_from: []
---

Every command typed at the xv6 shell passes through four system calls. The shell calls `fork()` to make a copy of itself, the copy calls `exec()` to become the command, the command calls `exit()` when it is done, and the shell's `wait()` collects it. A fifth call, `kill()`, asks another process to end. This chapter reads the kernel functions behind fork, exit, wait and kill: [`kfork()`](xv6:kernel/proc.c#kfork), [`kexit()`](xv6:kernel/proc.c#kexit) with its helper [`reparent()`](xv6:kernel/proc.c#reparent), [`kwait()`](xv6:kernel/proc.c#kwait), and [`kkill()`](xv6:kernel/proc.c#kkill) with the `killed` flag. `exec()` has [the next chapter](/xv6-exec) to itself.

Most of each function is bookkeeping on the fields of `struct proc`. The difficult part is the locking. A parent waiting for its children, a child exiting, and that child's own children being handed to a new parent can all happen at the same moment on different harts, and a single lock, `wait_lock`, keeps them from missing each other.

**Prerequisites:** fork, wait, zombies and orphans [as a programmer sees them](/processes-creating-processes#zombies-orphans); [struct proc](/xv6-struct-proc#fields) with [the lock that protects each field](/xv6-struct-proc#locking), [`allocproc()`](/xv6-struct-proc#allocproc) and [`freeproc()`](/xv6-struct-proc#freeproc); [where a killed process exits](/xv6-usertrap-and-return#killed); and [how a user address space is built and copied](/xv6-user-address-space).

## The calls as a program sees them {#user-view}

The operating systems series described what these calls promise. `fork()` [returns twice](/processes-creating-processes#fork): the child's PID in the parent and 0 in the child. `exit(status)` does not return, and the status is kept until the parent's `wait(&status)` returns the child's PID and stores the status. xv6 passes the status through as a plain `int`, so it needs no macros such as Linux's [`WEXITSTATUS`](/processes-creating-processes#exit-status). A child that has exited and has not yet been waited for is a zombie, and a child whose parent exits first is an orphan that `init` adopts. xv6 has no signals, so `kill(pid)` has one meaning only: the process should exit with status -1.

The system-call handlers are thin wrappers. [`sys_fork()`](xv6:kernel/sysproc.c#sys_fork), [`sys_exit()`](xv6:kernel/sysproc.c#sys_exit), [`sys_wait()`](xv6:kernel/sysproc.c#sys_wait) and [`sys_kill()`](xv6:kernel/sysproc.c#sys_kill) fetch their argument, if there is one, and call `kfork()`, `kexit()`, `kwait()` or `kkill()`. The `k` prefix marks the kernel function, and user programs keep the plain names.

The program below checks three of the promises at once. The child changes a variable, prints and exits with status 7, while the parent waits and prints what it got back:

```c title="forkwait.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int x = 100;
  int pid = fork();
  if (pid == 0) {
    x = x + 1;  // changes the child's copy only
    printf("child: fork() = %d, pid %d, x = %d\n", pid, getpid(), x);
    exit(7);
  }
  int status;
  int got = wait(&status);
  printf("parent: fork() = %d, wait() = %d, status %d, x = %d\n",
         pid, got, status, x);
  exit(0);
}
```

Added to the file system of a kernel booted on one hart, it prints:

```text id="forkwait-out"
$ forkwait
child: fork() = 0, pid 4, x = 101
parent: fork() = 4, wait() = 4, status 7, x = 100
```

`init` is PID 1 and the shell PID 2, so `forkwait` became PID 3 and its child PID 4. The same `fork()` call returned 0 in one process and 4 in the other. The child's `x = x + 1` changed only the child's copy of `x`, so the parent still sees 100, and the 7 passed from the child's `exit()` to the parent's `wait()`. The parent prints only after `wait()` returns, so the two lines appear in this order on every run, whichever process the scheduler runs first.

<Quiz id="q1" />

## kfork(): building the child {#kfork}

`kfork()` makes the new process in three steps: claim a slot and copy the memory, copy the registers and the open files, then attach the child to its parent and let it run. The first step:

```c id="kfork-alloc-up"
int
kfork(void)
{
  int i, pid;
  struct proc *np;
  struct proc *p = myproc();

  // Allocate process.
  if ((np = allocproc()) == 0) {
    return -1;
  }

  // Copy user memory from parent to child.
  if (uvmcopy(p->pagetable, np->pagetable, p->sz) < 0) {
    freeproc(np);
    release(&np->lock);
    return -1;
  }
  np->sz = p->sz;
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L258-L276).

`allocproc()` [claims an `UNUSED` slot](/xv6-struct-proc#allocproc), gives it the next PID, a trapframe page and a page table that maps only the trampoline and the trapframe, and sets the saved context so that the child's first switch lands in `forkret()`. It returns with the child's lock held and the child in state `USED`, which the scheduler skips. When no slot is free, or a page allocation fails, it returns 0, and `fork()` returns -1 to the parent. This limit is what stops a fork bomb, a program whose children fork again in a loop: once all 64 slots of the table are taken, every further `fork()` fails.

[`uvmcopy()`](xv6:kernel/vm.c#uvmcopy) then copies the parent's user memory, from address 0 up to `p->sz`, into newly allocated pages mapped at the same virtual addresses with the same permissions, as [the user address space chapter](/xv6-user-address-space#uvmcopy) showed. xv6 copies every page at once and has no copy-on-write. Pages that a lazy `sbrk()` has promised but that were never touched have no valid entry, so `uvmcopy()` skips them and the child faults them in itself. If memory runs out halfway, `uvmcopy()` frees what it copied, and `kfork()` calls `freeproc()`, which returns the slot to `UNUSED`. Only after a successful copy does the child get the parent's size.

The second step copies the registers and the open files:

```c id="kfork-copy-up"
  // copy saved user registers.
  *(np->trapframe) = *(p->trapframe);

  // Cause fork to return 0 in the child.
  np->trapframe->a0 = 0;

  // increment reference counts on open file descriptors.
  for (i = 0; i < NOFILE; i++)
    if (p->ofile[i])
      np->ofile[i] = filedup(p->ofile[i]);
  np->cwd = idup(p->cwd);

  safestrcpy(np->name, p->name, sizeof(p->name));
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L278-L290).

The structure assignment copies the whole trapframe: every user register the parent saved when it trapped into the kernel for `fork()`, and the saved program counter `epc`. `usertrap()` has already [added 4 to `epc`](/xv6-usertrap-and-return#syscall-branch), so both processes will resume at the instruction after the `ecall`. The trapframe also holds a few kernel fields, such as the top of the kernel stack, and the child receives the parent's values there. That does no harm, because `prepare_return()` rewrites those fields before every return to user mode.

The only register that differs is `a0`, which holds a system call's return value. The child's copy is set to 0 here. The parent's `a0` is written later by `syscall()`, which stores what `sys_fork()` returned, the child's PID, into the parent's trapframe.

Open files are shared rather than copied. `filedup()` increments the reference count of the parent's `struct file` and returns the same pointer, so parent and child use one file object with one read and write offset. This is why a child writing to a file continues where the parent left off. In the `forkwait` run, `init`, the shell and `forkwait` each hold descriptors 0, 1 and 2 on the same console file, so its count goes from 9 to 12. `idup()` does the same for the inode of the current directory, and `safestrcpy()` copies the name. Figure 1 shows the result.

![Two struct proc boxes side by side, parent PID 3 and child PID 4. Each has a trapframe with the same epc, the address after the ecall; the parent's a0 is 4 and the child's a0 is 0. The parent maps virtual addresses 0, 4096 and 8192 to its pages P1, P2 and P3, and the child maps the same addresses to new copies C1, C2 and C3. The ofile entries 0, 1 and 2 of both point to one struct file for the console, whose reference count goes from 9 to 12, and both cwd fields point to one inode, whose count grows by 1.](figures/kfork-copy.svg)

*Figure 1. After kfork(): memory and trapframe are copied, open files and the current directory are shared.*

The last step attaches the child and makes it runnable:

```c id="kfork-finish-up"
  pid = np->pid;

  release(&np->lock);

  acquire(&wait_lock);
  np->parent = p;
  release(&wait_lock);

  acquire(&np->lock);
  np->state = RUNNABLE;
  release(&np->lock);

  return pid;
}
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L292-L305).

`pid` is read while the child's lock is still held, because that lock protects the field. Then `kfork()` drops the child's lock, sets `parent` under `wait_lock`, and takes the child's lock again to set `RUNNABLE`. The detour follows xv6's lock order, in which `wait_lock` comes before any `p->lock`, and [a later section](#wait-lock) shows the deadlock it avoids. From the moment the state is `RUNNABLE`, any hart's scheduler may pick the child. Its first switch enters `forkret()`, which [returns to user mode](/xv6-usertrap-and-return#first-return) with the copied trapframe, and the child's `fork()` returns 0. The site's [tour of fork](https://xv6.jyotiprakash.org/tours/20-fork.html) walks the same path line by line.

**A worked example.** A small program has one page of code and data, a guard page and one stack page, so its `sz` is three pages, all of them present. How many physical pages does one `fork()` of this program allocate?

> [!SOLUTION] Show solution
> 1. `allocproc()` allocates the trapframe page: 1 page.
> 2. `proc_pagetable()` allocates the root of the child's page table and maps the trampoline and the trapframe at the top of the address space. Both pages sit under the same top-level and middle-level entries, so one middle-level and one last-level page are needed: 3 pages with the root.
> 3. `uvmcopy()` copies the three user pages: 3 pages. The guard page is copied too, because its entry is valid even though user code may not touch it.
> 4. Mapping those pages at addresses 0, 4096 and 8192 needs a middle-level and a last-level page for the bottom of the address space, which the top mappings did not create: 2 pages.
>
> $$
> 1 + 3 + 3 + 2 = 9 \text{ pages} = 36864 \text{ bytes}.
> $$
>
> The kernel stack is not among them. `proc_mapstacks()` allocated every slot's kernel stack at boot, and the stack [belongs to the slot](/xv6-struct-proc#table).

<Quiz id="q2" />

## kexit(): a process ends itself {#kexit}

A process calls `exit()`, or `usertrap()` calls `kexit(-1)` for it when it has been killed or has caused a trap it cannot handle. Either way the process ends itself, running on its own kernel stack. The first half of `kexit()` gives back what other processes can see:

```c id="kexit-close-up"
void
kexit(int status)
{
  struct proc *p = myproc();

  if (p == initproc)
    panic("init exiting");

  // Close all open files.
  for (int fd = 0; fd < NOFILE; fd++) {
    if (p->ofile[fd]) {
      struct file *f = p->ofile[fd];
      fileclose(f);
      p->ofile[fd] = 0;
    }
  }

  begin_op();
  iput(p->cwd);
  end_op();
  p->cwd = 0;
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L325-L345).

`initproc` may never exit, because it is the parent that orphans are given to, and the kernel stops with a panic if it tries. [Killing init](#kill-init) makes that happen.

Each open file is closed with [`fileclose()`](/xv6-file-descriptors#lifecycle), which drops one reference. A file that another process still holds survives with a smaller count. When the count reaches zero the file is really closed: the write end of a pipe closes, for example, so the reader sees end of file. The current directory is released with `iput()` inside `begin_op()` and `end_op()`, because `iput()` may write to the disk. If the directory was removed while the process was inside it, this can be the last reference, and freeing the inode on disk must happen inside a [file-system transaction](/xv6-logging#begin-op).

The second half turns the process into a zombie:

```c id="kexit-zombie-up"
  acquire(&wait_lock);

  // Give any children to init.
  reparent(p);

  // Parent might be sleeping in wait().
  wakeup(p->parent);

  acquire(&p->lock);

  p->xstate = status;
  p->state = ZOMBIE;

  release(&wait_lock);

  // Jump into the scheduler, never to return.
  sched();
  panic("zombie exit");
}
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L347-L365).

Under `wait_lock`, `reparent()` gives the process's children to `init`, and `wakeup(p->parent)` wakes the parent in case it sleeps in `wait()`. The order of the next lines is forced. `wakeup()` acquires the lock of every process in the table in turn, including the caller's own, and `acquire()` panics when a hart tries to take a lock it already holds. So the wakeup must come before `acquire(&p->lock)`. It also comes before the state becomes `ZOMBIE`, which looks too early, but the parent cannot act on it yet: to look at its children it needs `wait_lock`, which the exiting process holds until after the state change.

With its own lock held, the process stores its status in `xstate` and becomes a `ZOMBIE`. It releases `wait_lock` but keeps `p->lock` and calls `sched()`, which requires exactly that lock and switches to the hart's scheduler. The scheduler releases the lock after the switch, when this process's registers are saved and nothing runs on its kernel stack any more. A parent must take the same lock before it can see the `ZOMBIE` state, so it cannot free the slot, and no later `allocproc()` can start a new process on the slot's kernel stack, while the dying process still runs there. [The scheduler chapter](/xv6-scheduler-and-swtch#yield) follows this lock across the switch. Nothing ever switches back to a zombie, so the final `panic()` is never reached.

`kexit()` leaves most of the process in place. The user memory, the page table, the trapframe page and the slot stay allocated until the parent's `kwait()` calls `freeproc()`. The slot must survive in any case, because it carries `xstate` and the PID to the parent, and xv6 keeps all the freeing in one function. The kernel stack is never freed at all. It belongs to the slot, and the only danger was a new process starting on it too early, which the lock held across `sched()` rules out. The site's [tour of exit, wait and zombies](https://xv6.jyotiprakash.org/tours/21-exit-wait-and-zombies.html) follows both halves.

<Quiz id="q3" />

## reparent(): orphans go to init {#reparent}

An exiting process may still have children. They are not killed. They get a new parent:

```c id="reparent-up"
void
reparent(struct proc *p)
{
  struct proc *pp;

  for (pp = proc; pp < &proc[NPROC]; pp++) {
    if (pp->parent == p) {
      pp->parent = initproc;
      wakeup(initproc);
    }
  }
}
```

Full function: [`reparent()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L309-L320).

The loop visits all 64 slots and rewrites the `parent` field of every child to `initproc`, which is why the caller must hold `wait_lock`. For each child it also wakes `init`. A child may already be a zombie, and its old parent will never collect it now, so `init` has to look. Figure 2 shows a process with two children exiting.

![Two process trees. Before: init, PID 1, sleeps in wait; its child sh, PID 2, sleeps in wait; sh's child P, PID 5, is about to exit, and P has two children, PID 6, running, and PID 7, a zombie. After P's kexit(): PID 6 and PID 7 hang under init on orange edges set by reparent(), P is a zombie still under sh, init and sh have been woken, reparent() called wakeup(initproc) for each moved child, and kexit() called wakeup on P's parent, sh.](figures/kexit-reparent.svg)

*Figure 2. kexit() hands the children to init and wakes both init and its own parent.*

The adopted zombie, PID 7, is collected by `init` at once. PID 6 is collected when it exits, because its `kexit()` will then wake `init` as its parent. This works only because `init` [calls `wait()` in an endless loop](/xv6-first-process#init) and ignores every PID except the shell's. If `init` stopped waiting, every orphan would stay a zombie after it exited, holding its slot, until `fork()` failed for everyone.

## kwait(): collect a zombie or sleep {#kwait}

`kwait()` looks for a child that has exited, frees it and returns its PID. If it finds none, it sleeps until a child exits and looks again. It holds `wait_lock` for the whole search:

```c id="kwait-scan-up"
int
kwait(uint64 addr)
{
  struct proc *pp;
  int havekids, pid;
  struct proc *p = myproc();

  acquire(&wait_lock);

  for (;;) {
    // Scan through table looking for exited children.
    havekids = 0;
    for (pp = proc; pp < &proc[NPROC]; pp++) {
      if (pp->parent == p) {
        // make sure the child isn't still in exit() or swtch().
        acquire(&pp->lock);

        havekids = 1;
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L369-L386).

The test `pp->parent == p` reads another process's `parent` field, which `wait_lock` protects. Before reading a child's state, `kwait()` takes the child's lock as well. The comment gives the reason: the child might still be in `exit()` or halfway through switching away. A zombie keeps its lock until the scheduler has switched away from it, so once the parent holds the lock and sees `ZOMBIE`, the child is no longer running anywhere. A zombie is collected here:

```c id="kwait-zombie-up"
        if (pp->state == ZOMBIE) {
          // Found one.
          pid = pp->pid;
          if (addr != 0 &&
              copyout(p->pagetable, p->sz, addr, (char *)&pp->xstate,
                      sizeof(pp->xstate)) < 0) {
            release(&pp->lock);
            release(&wait_lock);
            return -1;
          }
          pp->parent = 0;
          freeproc(pp);
          release(&pp->lock);
          release(&wait_lock);
          return pid;
        }
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L387-L402).

`copyout()` writes `xstate` to the user's address. A program that does not want the status calls `wait(0)`, so `addr` is 0 and nothing is copied. If the address is bad, `kwait()` returns -1 and leaves the zombie in place, so a later `wait()` can still collect it. Otherwise it clears the child's `parent` under `wait_lock` and calls [`freeproc()`](/xv6-struct-proc#freeproc), which frees the trapframe, the page table and all user memory, clears the PID, the name, `chan`, `killed` and `xstate`, and makes the slot `UNUSED`.

When no child is a zombie, the end of the loop decides what to do:

```c id="kwait-sleep-up"
        release(&pp->lock);
      }
    }

    // No point waiting if we don't have any children.
    if (!havekids || killed(p)) {
      release(&wait_lock);
      return -1;
    }

    // Wait for a child to exit.
    sleep_prepare(p); //DOC: wait-sleep
    release(&wait_lock);
    sleep();
    acquire(&wait_lock);
  }
}
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L403-L419).

A process without children gets -1 at once. So does a process that has been killed, since its children might never exit, and it would otherwise sleep when it should be dying.

Otherwise the parent sleeps, using its own `struct proc` address as the channel. This is the address that a child's `kexit()` passes to `wakeup(p->parent)`. Sleeping takes two calls. `sleep_prepare(p)` records the channel in the process's `chan` field while `wait_lock` is still held. After `wait_lock` is released, `sleep()` gives up the hart, unless a `wakeup()` on that channel has cleared `chan` in the meantime, in which case it returns at once. [The sleep chapter](/xv6-sleep-and-wakeup#proof) shows why recording the channel first means that no wakeup can be lost. After waking, the parent takes `wait_lock` again and scans the whole table from the start, because a wakeup only says that something changed. `reparent()` and `kkill()` wake processes too, so a parent can be woken while none of its children is a zombie. Figure 3 shows the loop.

![A flowchart. acquire wait_lock, then scan the table for children. If a child is a ZOMBIE: copy out its xstate, set its parent to 0, call freeproc(), release the locks and return its PID. If there are no children or the process was killed: release wait_lock and return -1. Otherwise: sleep_prepare(p), release wait_lock, sleep(), acquire wait_lock, and back to the scan. A note says the sleeper is woken by a child's kexit(), by reparent() or by kkill().](figures/kwait-loop.svg)

*Figure 3. kwait() scans under wait_lock and either collects a zombie, gives up, or sleeps and scans again.*

Each call collects at most one child. A parent with three children that have all exited calls `wait()` three times and gets three PIDs, in table order, and a fourth call returns -1.

<Quiz id="q4" />

## Why wait_lock exists {#wait-lock}

Suppose `kwait()` used only the children's own locks and no `wait_lock`. One parent, one child, two harts:

1. On hart 0, the parent locks its child, sees `RUNNING`, releases the lock, and finds no zombie.
2. On hart 1, the child calls `wakeup(p->parent)`. The parent has not recorded a channel yet, so the wakeup changes nothing.
3. The child becomes a `ZOMBIE` and switches away for the last time.
4. On hart 0, the parent records its channel and sleeps.

The parent now waits for a wakeup on its address, and the only one that was ever going to arrive was spent in step 2. The child's lock did not help. The parent's condition, "one of my children is a zombie", is about several processes, and here it became true between the scan and the sleep, while the parent held no child's lock. Figure 4 shows the race on two lanes, and how `wait_lock` closes it.

![Two panels, each with a lane for the parent on hart 0 and a lane for the child on hart 1; time runs down. Without wait_lock: the parent scans and sees its child RUNNING; the child calls wakeup on the parent while nobody is registered; the child becomes a ZOMBIE; the parent registers and sleeps forever. With wait_lock: the parent holds wait_lock from the scan until sleep_prepare; the child's acquire of wait_lock waits; the child then wakes the parent, which clears the parent's chan, and becomes a ZOMBIE; the parent's sleep returns at once, and it takes wait_lock, scans again and collects the zombie. A purple bar marks the time the parent holds wait_lock.](figures/exit-wait-race.svg)

*Figure 4. The lost wakeup between exit and wait, and the same moment with wait_lock.*

With `wait_lock`, the parent holds the lock from the start of its scan until its channel is recorded, and the child holds it while it wakes the parent and becomes a zombie. The two sections cannot overlap. If the child's section comes first, the parent's scan finds the zombie. If the parent's comes first, the child's wakeup finds the channel recorded and clears it, and the parent's `sleep()` either returns at once or the parent is made runnable. In both orders the parent sees the zombie. `wait_lock` is the condition lock of `kwait()`, in the sense of [the sleep chapter](/xv6-sleep-and-wakeup#sleep-prepare).

The same lock serves two more purposes. It protects every `parent` field, which `reparent()` rewrites for many processes at once. And it makes a parent and a child that exit at the same moment take turns. Without it, an exiting child could read `p->parent` just before its exiting parent handed it to `init`. The child would then wake its old parent, which waits for nothing any more, while `init`, woken by `reparent()` a moment too early, might already have looked at the child, found it still running and gone back to sleep. `init` would sleep on beside an uncollected zombie: the same lost wakeup with a different parent.

The lock order completes the design: `wait_lock` is always taken before any `p->lock`, as [the struct proc chapter](/xv6-struct-proc#locking) noted. `kexit()` holds `wait_lock` while `wakeup()` takes every process's lock in turn. If `kfork()` held the new child's lock and then waited for `wait_lock`, while an exiting process on another hart held `wait_lock` and waited inside `wakeup()` for that same child's lock, each hart would wait for the other forever. That is why `kfork()` releases the child's lock before it takes `wait_lock`.

<Quiz id="q5" />

## Zombies hold their slots {#zombies}

A zombie in xv6 has given back its open files and its current directory, and keeps everything else: its slot in the table, its PID, its name, its exit status, its trapframe page, its page table and all of its user memory. Only its parent's `wait()`, or `init`'s after the parent has exited, frees it.

Because a zombie keeps its slot, a parent that does not wait uses up the table. The next program forks children that exit at once, without waiting for them, until `fork()` fails. Then it collects them all and forks once more:

```c title="forkfill.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int n = 0, reaped = 0, pid;
  while ((pid = fork()) >= 0) {
    if (pid == 0)
      exit(0); // the child exits at once
    n++;
  }
  printf("fork failed after %d children\n", n);
  while (wait(0) > 0)
    reaped++;
  printf("wait collected %d zombies\n", reaped);
  if ((pid = fork()) == 0)
    exit(0);
  printf("fork works again: pid %d\n", pid);
  wait(0);
  exit(0);
}
```

On one hart:

```text id="forkfill-out"
$ forkfill
fork failed after 61 children
wait collected 61 zombies
fork works again: pid 65
$ 
```

The table has 64 slots. `init`, the shell and `forkfill` hold three, so 61 children fit. Each child exited as soon as it ran but kept its slot as a zombie, so the 62nd `fork()` found no `UNUSED` slot and returned -1. The failed `fork()` used up no PID, because `allocproc()` takes a PID only after it has found a slot. The children had PIDs 4 to 64, and the fork after the waits got 65.

<Quiz id="q6" />

## kill() only sets a flag {#kkill}

`kill()` cannot stop another process directly. The victim may be running on another hart, or be halfway through a system call holding locks. So `kkill()` only marks it:

```c id="kkill-up"
int
kkill(int pid)
{
  struct proc *p;

  if (pid == 0)
    return -1;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->pid == pid) {
      p->killed = 1;
      if (p->state == SLEEPING) {
        // Wake process from sleep().
        p->state = RUNNABLE;
      }
      release(&p->lock);
      return 0;
    }
    release(&p->lock);
  }
  return -1;
}
```

Full function: [`kkill()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L600-L622).

After refusing PID 0, for a reason [the last section](#kill-zero) explains, `kkill()` finds the slot with the given PID, sets `killed` under that process's lock and returns 0, or returns -1 if no slot matches. If the victim is `SLEEPING`, `kkill()` also makes it `RUNNABLE`, so that it gets a hart back and notices. It leaves the victim's `chan` as it was. That is harmless: when the victim runs again it returns from `sleep()` into its caller's loop, and the next `sleep_prepare()` overwrites the field. Two small helpers read and set the flag under the lock:

```c id="killed-up"
void
setkilled(struct proc *p)
{
  acquire(&p->lock);
  p->killed = 1;
  release(&p->lock);
}

int
killed(struct proc *p)
{
  int k;

  acquire(&p->lock);
  k = p->killed;
  release(&p->lock);
  return k;
}
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L624-L641).

`usertrap()` calls `setkilled()` when a process causes a trap it cannot handle, and it tests `killed()` before a system call and again after handling any trap, calling `kexit(-1)` if the flag is set. Those are [the places where a killed process exits](/xv6-usertrap-and-return#killed). A victim running in user mode, even in an endless loop, dies at its next trap, at the latest at the next timer interrupt.

A sleeping victim needs its sleep loop to cooperate. Woken by `kkill()`, it is back in the loop that called `sleep()`, and the loops in which a process may wait without limit test the flag. The loop in `piperead()` is typical:

```c id="piperead-loop-up"
  acquire(&pi->lock);
  while (pi->nread == pi->nwrite && pi->writeopen) { //DOC: pipe-empty
    if (killed(pr)) {
      release(&pi->lock);
      return -1;
    }
    sleep_prepare(&pi->nread); //DOC: piperead-sleep
    release(&pi->lock);
    sleep();
    acquire(&pi->lock);
  }
```

Source: [`kernel/pipe.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L118-L128).

The same test sits in `pipewrite()`, in `consoleread()`, in `sys_pause()` and in `kwait()`. Each returns -1, the system call ends early, and `usertrap()`'s second check calls `kexit(-1)`. Other sleeps, such as waiting for [a sleep-lock](/xv6-sleeplocks-and-lock-ordering#acquiresleep), for [room in the log](/xv6-logging#begin-op) or for [a disk request](/xv6-disk-request-end-to-end#sleep), do not test the flag. They wait for something that will soon happen anyway, and giving up in the middle of a file-system operation could leave it half done. A victim woken from one of them finds its condition still false, sleeps again, and dies when its system call finishes. Figure 5 follows a victim sleeping in `piperead()`, and the site's [tour of kill](https://xv6.jyotiprakash.org/tours/23-kill.html) steps through the same path.

![A timeline with two lanes. The killer, PID 6, calls kill(5); kkill() sets killed = 1 for PID 5 and changes its state from SLEEPING to RUNNABLE, leaving chan set. Later the scheduler runs PID 5: sleep() returns into piperead's loop, killed() is 1, piperead returns -1, the system call returns, usertrap's check finds the flag and calls kexit(-1), and PID 5 becomes a ZOMBIE with exit status -1.](figures/kill-timeline.svg)

*Figure 5. kill() sets a flag and wakes the victim; the victim exits itself on the way back to user mode.*

<Quiz id="q7" />

### Killing init {#kill-init}

`kkill()` refuses only PID 0, so `kill 1` is accepted. On one hart:

```text id="killinit-out"
$ kill 1
panic: init exiting
```

`init` was sleeping in `wait()`, so `kkill()` set its flag and made it runnable. `init` woke up in `kwait()`, found no zombie child and the flag set, and returned -1. On the way back to user mode, `usertrap()` saw the flag and called `kexit(-1)`, whose first test stopped the kernel. Linux protects its first process instead: the kernel delivers to PID 1 only the signals for which it has installed a handler, so `kill -9 1` has no effect there.

## Why kill(0) must fail {#kill-zero}

PID 0 belongs to no process. `allocpid()` hands out PIDs from 1 upwards, and every free slot has PID 0, because the table starts out zeroed and `freeproc()` writes 0 into the PID of every slot it frees, which is [the picture of a free slot](/xv6-struct-proc#freeproc) that `allocproc()` relies on. Without the first test in `kkill()`, `kill(0)` matches the first `UNUSED` slot in the table, sets its `killed` flag and returns 0, as if it had killed something.

The flag then waits on a free slot. `freeproc()` clears `killed`, but `allocproc()` does not. Unless a slot earlier in the table is freed in between, the next `allocproc()` takes the first `UNUSED` slot, which is the marked one, so the next process created starts life already killed and dies at its first trap with status -1. Figure 6 follows the slot.

![Slot 4 of the process table in four states, top to bottom. First: UNUSED, pid 0, killed 0. kill(0) without the check matches it and sets killed to 1, still UNUSED and pid 0, and kill returns 0. Next, fork() calls allocproc(), which takes the first UNUSED slot, this one, and gives it pid 5 and state USED, but killed is still 1. Last: the child's first trap is its exit(7) system call; usertrap() sees killed and calls kexit(-1), so the parent's wait() receives -1. A side note says that with the check, kill(0) returns -1 and the slot keeps killed 0.](figures/kill-zero.svg)

*Figure 6. A kill flag left on a free slot kills the next process that gets the slot.*

The `killzero` test in `usertests` does exactly this:

```c id="killzero-test-up"
void
killzero(char *s)
{
  int pid, xst;

  kill(0);

  pid = fork();
  if (pid < 0) {
    printf("%s: fork failed\n", s);
    exit(1);
  }
  if (pid == 0) {
    exit(7);
  }
  if (wait(&xst) != pid) {
    printf("%s: wait wrong pid\n", s);
    exit(1);
  }
  if (xst != 7) {
    printf("%s: child exited with status %d, expected 7\n", s, xst);
    exit(1);
  }
  exit(0);
}
```

Full function: [`killzero()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/usertests.c#L828-L852).

To watch it fail, remove the check from `kkill()`:

```diff id="killzero-diff"
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -602,9 +602,6 @@
 {
   struct proc *p;
 
-  if (pid == 0)
-    return -1;
-
   for (p = proc; p < &proc[NPROC]; p++) {
     acquire(&p->lock);
     if (p->pid == pid) {
```

Rebuilt and booted on one hart, the test reports:

```text id="killzero-out"
$ usertests killzero
usertests starting
test killzero: killzero: child exited with status -1, expected 7
FAILED
SOME TESTS FAILED
$ 
```

The child was meant to exit with 7. It reached its `exit(7)` system call already marked killed, so `usertrap()`'s first check called `kexit(-1)` before `sys_exit()` ran, and the parent's `wait()` received -1. On the unchanged kernel the same command prints `test killzero: OK` followed by `ALL TESTS PASSED`, because `kill(0)` returns -1 and touches no slot. Making `allocproc()` clear `killed` would also have protected the next process, but `kill(0)` would still report success for a process that does not exist. Refusing PID 0 in `kkill()` fixes both.

<Quiz id="q8" />

> [!DEEPER] Going deeper
> **Older xv6.** Earlier versions ended `kwait()` with `sleep(p, &wait_lock)`, one call that released `wait_lock`, slept, and took the lock again before returning. The loop at this chapter's commit spells the same steps out as `sleep_prepare(p)`, `release(&wait_lock)`, `sleep()` and `acquire(&wait_lock)`, and the guarantee is the same. Those versions also cleared `parent` inside `freeproc()` instead of in `kwait()`, their `copyout()` took no process size, and their `kkill()` had no test for PID 0.
>
> **Linux.** A Linux task releases its memory during exit, so a zombie keeps little more than its `task_struct`, which holds the exit status and resource counts. A process can ask to adopt its orphaned descendants in place of `init` with `prctl(PR_SET_CHILD_SUBREAPER)`. `waitpid()` can wait for one particular child, and with `WNOHANG` it returns at once instead of sleeping. `kill()` sends signals, and `kill(0, sig)` means every process in the caller's process group. `SIGKILL` cannot be caught, but it still takes effect only when the victim next returns toward user mode, like xv6's flag. Sleeps that may not be interrupted show up as state `D` in `ps`, the counterpart of xv6's sleeps that do not test `killed`.

## Lab: catching a zombie with Ctrl-P {#lab}

**Read.** [`user/zombie.c`](xv6:user/zombie.c) forks. The child exits at once, and the parent calls `pause(5)` and then exits without ever calling `wait()`. For those five ticks, about half a second, the child is a zombie. Then the parent's `kexit()` hands it to `init` in `reparent()`, and `init`'s `wait()` collects it.

**Run.** Boot with `make qemu CPUS=1`, type `zombie &`, and press Ctrl-P. The console then prints one line per slot in use: the PID, the state and the name. Half a second leaves little time to press the key while the zombie exists.

**Change.** Make the parent pause for 50 ticks, about five seconds:

```diff id="zombie-diff"
--- a/user/zombie.c
+++ b/user/zombie.c
@@ -9,6 +9,6 @@
 main(void)
 {
   if (fork() > 0)
-    pause(5); // Let child exit before parent.
+    pause(50); // Let child exit before parent.
   exit(0);
 }
```

**Check.** Rebuild, boot again with `make qemu CPUS=1`, type `zombie &` and press Ctrl-P within five seconds.

> [!REALRUN] On a real machine
> The patched kernel under QEMU, one hart, about half a second after `zombie &`:
>
> ```text id="zombie-out"
> 1 sleep  init
> 2 sleep  sh
> 5 zombie zombie
> 4 sleep  zombie
> ```
>
> The middle column is the state, and the last is the name, which for both processes is `zombie`. The shell runs a background command through an extra child, PID 3, that forks the program and exits at once, so the program is PID 4 and its child PID 5. The child took the slot that PID 3 had held, which the shell's `wait()` had just freed, so it is listed before its parent. Your PIDs and the order of the lines can differ.

Press Ctrl-P again after the five seconds are over. Only `init` and `sh` remain: the parent woke, exited and gave its zombie to `init`, whose endless `wait()` loop collected it. The site's [concept page on kill](xv6:concept/kill) links the places where the flag is set and tested. In [the next chapter](/xv6-exec#entry), a child whose `fork()` has just returned 0 replaces its copied memory with a new program.
