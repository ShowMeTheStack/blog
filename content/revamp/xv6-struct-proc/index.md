---
title: "struct proc, the Process Table and allocproc"
slug: "xv6-struct-proc"
date: "2026-12-22"
updated: "2026-12-22"
description: "What xv6 keeps about a process and where: struct proc field by field, the six process states, the table of 64 slots, allocproc() and freeproc(), the lock that guards each field, and how mycpu() and myproc() find the running process."
tags: [xv6, risc-v, process, pcb, process-table, allocproc, locking, kernel]
series: "xv6"
series_order: 13
teaches: [xv6-struct-proc-fields, xv6-procstate-six, xv6-proc-table, xv6-allocpid, xv6-allocproc, xv6-freeproc, xv6-proc-pagetable, xv6-per-field-locking, xv6-mycpu-myproc]
mentions: [pcb, five-state-model, state-transitions, process-vs-program]
prerequisites: [xv6-device-interrupts-and-kerneltrap, process-states-pcb-and-context-switch]
merged_from: []
---

The chapters on traps kept referring to "the current process": its trapframe, its page table, its kernel stack. In the kernel a process is one entry in a fixed array of `struct proc`, and each of those phrases names a field of that entry. This chapter reads the structure field by field, follows a slot of the array from free to in use and back, and sorts the fields by the lock that protects them. It ends with `mycpu()` and `myproc()`, the two functions the rest of the kernel calls to find out which process it is working for.

**Prerequisites:** the [process control block](/process-states-pcb-and-context-switch#pcb) and the [five-state model](/process-states-pcb-and-context-switch#five-states) from the operating systems series; [the kernel page table](/xv6-kernel-page-table#kstacks) with its kernel stacks and guard pages; [the user address space](/xv6-user-address-space#layout) with its trampoline and trapframe pages; and [interrupts in xv6](/xv6-device-interrupts-and-kerneltrap), where a timer tick makes a process call `yield()`.

## The fields of struct proc {#fields}

`struct proc` is xv6's process control block. All of it fits on one screen:

```c id="struct-proc-up"
struct proc {
  struct spinlock lock;

  // p->lock must be held when using these:
  enum procstate state; // Process state
  void *chan;           // If non-zero, sleeping on chan
  int killed;           // If non-zero, have been killed
  int xstate;           // Exit status to be returned to parent's wait
  int pid;              // Process ID

  // wait_lock must be held when using this:
  struct proc *parent; // Parent process

  // these are private to the process, so p->lock need not be held.
  uint64 kstack;               // Virtual address of kernel stack
  uint64 sz;                   // Size of process memory (bytes)
  pagetable_t pagetable;       // User page table
  struct trapframe *trapframe; // data page for trampoline.S
  struct context context;      // swtch() here to run process
  struct file *ofile[NOFILE];  // Open files
  struct inode *cwd;           // Current directory
  char name[16];               // Process name (debugging)
};
```

The whole structure: [`kernel/proc.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.h#L82-L104). The site shows the same lines as [xv6's PCB](xv6:concept/pcb).

The comments divide the fields into three groups by lock, and [a later section](#locking) explains that division. First, what each field is for, grouped the way a PCB is usually described:

- **Identity.** `pid` is the process ID. `parent` points at the parent's `struct proc`; xv6 keeps a pointer to the parent's structure rather than the parent's PID. `name` holds up to 15 characters and a terminating zero, only for debugging: `exec` stores the last part of the program's path there, `fork` copies the parent's name, and the Ctrl-P listing prints it.
- **Scheduling and waiting.** `state` is one of six values, described in [the next section](#states). `chan` is the address the process waits on, or 0; [sleep and wakeup](/xv6-sleep-and-wakeup#channels) are built on it. `killed` is a flag that `kill` sets; the process acts on it itself, in [`usertrap()`](/xv6-usertrap-and-return#killed) or in the loop around a sleep. `xstate` holds the exit status until the parent's `wait` collects it.
- **Registers.** `context` holds `ra`, `sp` and `s0` to `s11`, the kernel registers that `swtch` saves when the process is switched out. The user registers are not in the structure at all: `trapframe` points to a separate page that holds them, the page that is also mapped at `TRAPFRAME` in the user address space.
- **Memory.** `pagetable` is the root of the user page table and `sz` the size of user memory in bytes, counted from address 0. `kstack` is the kernel virtual address of this slot's kernel stack page.
- **Files.** `ofile` is the file-descriptor table: `ofile[3]` is file descriptor 3, and `NOFILE` is 16. `cwd` is the inode of the current directory. `fork` gives the child the parent's open files and directory; only the first process gets the root directory directly, from `userinit()`.

The structure also makes the difference between a program and a process concrete. A program is a file on disk. A process is a slot of this table together with the page table, memory, open files and kernel stack the slot points to, and `exec` can load a different program into the same process without changing its slot or its PID.

Some things a textbook PCB has are missing. There is no priority and no CPU-time counter, because the [scheduler](/xv6-scheduler-and-swtch) simply runs runnable processes in table order. There are no links into ready or waiting queues either. To find work, the kernel scans the whole table and looks at each `state`.

![Four bands, one per group of fields. The lock itself: a spinlock, one per process. Protected by p->lock: state, chan, killed, xstate and pid. Protected by wait_lock: parent. Private to the process: kstack, sz, pagetable, trapframe, context, ofile[16], cwd and name[16]. A line at the bottom gives the size of the structure, 360 bytes.](figures/struct-proc-groups.svg)

*Figure 1. struct proc, grouped by the lock that protects each field.*

On the 64-bit RISC-V target the structure is 360 bytes. Two members make up two thirds of it: `context` is 14 registers of 8 bytes, which is 112 bytes, and `ofile` is 16 pointers, which is 128 bytes.

<Quiz id="q1" />

## Six states {#states}

The state is an enumeration with six values:

```c id="procstate-up"
enum procstate { UNUSED, USED, SLEEPING, RUNNABLE, RUNNING, ZOMBIE };
```

Source: [`kernel/proc.h`, line 79](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.h#L79).

Four of them match states of the [five-state model](/process-states-pcb-and-context-switch#five-states) directly. The other two are bookkeeping for the table. `UNUSED` does not describe a process at all: it marks a free slot. `USED` marks a slot that `allocproc()` has claimed and whose setup is not finished. It is the closest thing to "new", but no scheduler ever picks it: the function that created it, `kfork()` or `userinit()`, makes it `RUNNABLE` as soon as the setup is done, or frees the slot again.

| xv6 state | Five-state model | Meaning in xv6 |
|---|---|---|
| `UNUSED` | none | the slot holds no process |
| `USED` | closest to new | `allocproc()` has claimed the slot and setup is not finished |
| `RUNNABLE` | ready | the scheduler may pick it |
| `RUNNING` | running | a hart is running it, and that hart's `c->proc` points at it |
| `SLEEPING` | waiting | it waits on `chan`, and the scheduler skips it |
| `ZOMBIE` | terminated | it has exited, and the slot is kept for the parent's `wait` |

`UNUSED` comes first, so its value is 0, the value of a slot full of zeros; `procinit()` also sets it explicitly at boot.

Figure 2 shows every move between the states and the function that makes it. Two moves are easy to overlook. A slot can fall from `USED` straight back to `UNUSED` when `allocproc()` or `kfork()` runs out of memory halfway through. And `kkill()` makes a `SLEEPING` process `RUNNABLE` without any `wakeup()`, so that the victim gets to run and notice that it was killed.

![Six boxes: UNUSED, USED, SLEEPING, RUNNABLE, ZOMBIE and RUNNING. Arrows: UNUSED to USED by allocproc(); USED back to UNUSED by freeproc() if setup fails; USED to RUNNABLE by kfork() or userinit(); RUNNABLE to RUNNING by scheduler(); RUNNING to RUNNABLE by yield(); RUNNING to SLEEPING by sleep(); SLEEPING to RUNNABLE by wakeup() or kkill(); RUNNING to ZOMBIE by kexit(); ZOMBIE to UNUSED when the parent's kwait() calls freeproc().](figures/proc-states.svg)

*Figure 2. The six states and the functions that move a process between them.*

A state records what the kernel has decided, and it can run a few instructions ahead of what the hart is doing. `yield()` sets its own state to `RUNNABLE` and only then calls `sched()`, so for a moment a `RUNNABLE` process is still executing on its hart. The scheduler of another hart cannot take it in that moment, because it must first acquire the process's lock, which the yielding process holds until the switch is complete. The [scheduler chapter](/xv6-scheduler-and-swtch#yield) follows that lock across `swtch`. In the same way, `kexit()` sets `ZOMBIE` and then switches away for the last time. The site's page on [the six states](xv6:concept/five-state-model) compares them with the textbook five.

To see the states on a running system, the user program below builds a small family. Its child forks two grandchildren and then never calls `wait()`: one grandchild exits at once, the other sleeps for 100 seconds. The original process only waits half a second, so that the child can finish forking, and exits.

```c title="family.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  if (fork() == 0) {
    // the child becomes a parent that never calls wait()
    if (fork() == 0)
      exit(0);     // first grandchild: exits at once
    if (fork() == 0) {
      pause(1000); // second grandchild: sleeps for 100 seconds
      exit(0);
    }
    pause(1000);
    exit(0);
  }
  pause(5);        // give the child half a second to set up
  exit(0);
}
```

On one hart, after `family` returns to the prompt, [Ctrl-P](/xv6-workbench#procdump) makes the kernel run [procdump()](xv6:kernel/proc.c#procdump), which prints every slot that is not `UNUSED` as PID, state and name:

```text id="family-out"
$ family
$ 
1 sleep  init
2 run    sh
4 sleep  family
5 zombie family
6 sleep  family
```

PID 3 was `family` itself. It exited after its pause, and the shell's `wait()` freed its slot. Its child, PID 4, was handed to `init` and sleeps in `pause`. PID 5 is a zombie, because its parent never waits for it. It keeps its slot, its PID, its name and its exit status, waiting for a `wait()` that its parent never makes. When the parent finally exits after its long pause, the zombie passes to `init`, whose `wait()` frees it. PID 6 sleeps like its parent. The shell is `run`, because the key press arrived just after the shell printed its prompt, while it was still running on its way to sleep in `read`; the console interrupt then ran on the shell's own kernel stack. Pressed a moment later, Ctrl-P shows the shell as `sleep`, no line says `run`, and the hart is waiting in the scheduler.

The site's [tour of exit, wait and zombies](https://xv6.jyotiprakash.org/tours/21-exit-wait-and-zombies.html) follows a process through the last two states.

<Quiz id="q2" />

## The process table {#table}

The table is one global array, `struct proc proc[NPROC]`, and [`NPROC`](xv6:kernel/param.h#L1) is 64. There is no dynamic allocation of process structures: 64 slots exist from boot to shutdown, and a process is a slot whose state is not `UNUSED`. `procinit()` prepares them once, during boot:

```c id="procinit-up"
void
procinit(void)
{
  struct proc *p;

  initlock(&pid_lock, "nextpid");
  initlock(&wait_lock, "wait_lock");
  for (p = proc; p < &proc[NPROC]; p++) {
    initlock(&p->lock, "proc");
    p->state = UNUSED;
    p->kstack = KSTACK((int)(p - proc));
  }
}
```

Full function: [`procinit()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L47-L59).

It initialises two global locks, which the next sections explain, and then gives each slot its lock, the state `UNUSED` and the address of its kernel stack. The stacks themselves already exist. While [the kernel page table was being built](/xv6-kernel-page-table#kstacks), [proc_mapstacks()](xv6:kernel/proc.c#proc_mapstacks) took 64 pages from the allocator and mapped the page for slot $i$ at `KSTACK(i)`, which is $2(i+1)$ pages below the trampoline. Slot 0's stack is 2 pages below it, slot 2's is 6 pages below, and the unmapped page under each stack is its guard page. A kernel stack therefore belongs to a slot for the whole life of the system. `allocproc()` does not allocate one and `freeproc()` does not free one. Each process that lands in slot 2 uses the same stack page.

![Left: slots 0 to 5 of the process table in the family example. Slot 0 pid 1 init, slot 1 pid 2 sh, both sleeping; slot 2 UNUSED with pid 0; slot 3 pid 4 sleeping; slot 4 pid 5 zombie; slot 5 pid 6 sleeping; slots 6 to 63 UNUSED. Right: the top of the kernel address space page by page: trampoline, an unmapped page, the stack of slot 0, a guard page, the stack of slot 1, a guard page, the stack of slot 2, a guard page. Arrows join slots 0, 1 and 2 to their stacks.](figures/proc-table.svg)

*Figure 3. The table during the family example, a moment after the listing above, when the shell is asleep in read, and the stacks of the first three slots.*

The table itself is small: 64 slots of 360 bytes are 23040 bytes. The stacks take 64 pages, 262144 bytes, more than ten times as much.

Every search in xv6 walks the whole array. `allocproc()` looks for a free slot, the scheduler for a `RUNNABLE` process, `wakeup()` for sleepers on a channel, `kwait()` for children, `kkill()` for a PID, and Ctrl-P for every slot in use. With 64 slots, each scan visits at most 64 entries, which is cheap enough for a teaching kernel. When all 64 slots are in use, `allocproc()` fails and `fork()` returns -1.

PIDs come from a separate counter:

```c id="allocpid-up"
int
allocpid()
{
  int pid;

  acquire(&pid_lock);
  pid = nextpid;
  nextpid = nextpid + 1;
  release(&pid_lock);

  return pid;
}
```

Full function: [`allocpid()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L92-L103).

`allocpid()` returns the counter's current value and then increments it. `nextpid` starts at 1, so `init` is PID 1 and the shell PID 2. Two harts can run `allocproc()` at the same time, each holding the lock of a different slot, and both then need the one shared counter. Without `pid_lock` both could read 7 before either stored 8, and two processes would share PID 7. A slot is reused as soon as it is free, but a PID is never handed out twice. The counter is an `int`, so after 2147483647 PIDs it would overflow, which is undefined behaviour in C; xv6 does not guard against it. At a thousand forks per second that would take about 24.9 days. PID 0 is never allocated, and [freeproc()](#freeproc) uses it to mark a free slot.

A short patch makes slot reuse visible. It prints the size of the table at boot, and the slot and PID in `allocproc()` and `freeproc()`:

```diff id="slots-diff"
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -56,6 +56,7 @@
     p->state = UNUSED;
     p->kstack = KSTACK((int)(p - proc));
   }
+  printk("procinit: %d slots of %d bytes\n", NPROC, (int)sizeof(struct proc));
 }
 
 // Must be called with interrupts disabled,
@@ -124,6 +125,7 @@
 found:
   p->pid = allocpid();
   p->state = USED;
+  printk("allocproc: slot %d pid %d\n", (int)(p - proc), p->pid);
 
   // Allocate a trapframe page.
   if ((p->trapframe = (struct trapframe *)kalloc()) == 0) {
@@ -155,6 +157,7 @@
 static void
 freeproc(struct proc *p)
 {
+  printk("freeproc: slot %d pid %d\n", (int)(p - proc), p->pid);
   if (p->trapframe)
     kfree((void *)p->trapframe);
   p->trapframe = 0;
```

Booted on one hart, with `echo hi` typed twice:

```text id="slots-out"
procinit: 64 slots of 360 bytes
allocproc: slot 0 pid 1
init: starting sh
allocproc: slot 1 pid 2
$ echo hi
allocproc: slot 2 pid 3
hi
freeproc: slot 2 pid 3
$ echo hi
allocproc: slot 2 pid 4
hi
freeproc: slot 2 pid 4
$ 
```

`init` takes slot 0 and the shell slot 1. Each `echo` gets slot 2, because the scan takes the first free slot, but it gets a new PID each time. The `freeproc` line comes from inside the shell's `wait()`, after `echo` has exited.

<Quiz id="q3" />

## allocproc(): claiming a slot {#allocproc}

Both ways to create a process, `kfork()` and `userinit()`, start with [allocproc()](xv6:kernel/proc.c#allocproc). Its first half finds a slot:

```c id="allocproc-scan-up"
static struct proc *
allocproc(void)
{
  struct proc *p;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->state == UNUSED) {
      goto found;
    } else {
      release(&p->lock);
    }
  }
  return 0;

found:
  p->pid = allocpid();
  p->state = USED;
```

Lines 109-126 of [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L109-L126).

The lock is taken before the state is tested. If two harts tested first and locked afterwards, both could see slot 5 as `UNUSED` and both could claim it. With the lock held across the test and the change to `USED`, the second hart finds the slot taken and moves on. The function returns with `p->lock` still held, so the caller can finish the setup before any other code can look at the new process under its lock.

The second half gives the process the pieces it needs to run:

```c id="allocproc-setup-up"
  // Allocate a trapframe page.
  if ((p->trapframe = (struct trapframe *)kalloc()) == 0) {
    freeproc(p);
    release(&p->lock);
    return 0;
  }

  // An empty user page table.
  p->pagetable = proc_pagetable(p);
  if (p->pagetable == 0) {
    freeproc(p);
    release(&p->lock);
    return 0;
  }

  // Set up new context to start executing at forkret,
  // which returns to user space.
  memset(&p->context, 0, sizeof(p->context));
  p->context.ra = (uint64)forkret;
  p->context.sp = p->kstack + PGSIZE;

  return p;
}
```

Lines 128-150 of [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L128-L150); the whole function is [`allocproc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L109-L150).

The trapframe page comes first, because the page table needs its physical address. Then `proc_pagetable()` builds a user page table that maps nothing but the trampoline and the trapframe. If either step runs out of memory, `freeproc()` undoes what was done and the slot becomes `UNUSED` again. Notice what is not on the list: no kernel stack is allocated here, because the slot already has one.

The last three lines prepare the process's first context switch. The scheduler runs a process with `swtch(&c->context, &p->context)`, which loads the saved registers and returns, and the return jumps to the address in `ra`. A process that has run before returns into the `sched()` call that switched it out. A new process has never called `sched()`, so `allocproc()` writes a context by hand. With `ra` set to `forkret`, the first switch lands at the start of `forkret()`. With `sp` set to `kstack + PGSIZE`, it lands on an empty kernel stack: if the stack page starts at 20480, then `sp` is 24576, the address just above the page, and the first value pushed goes just below it. The callee-saved registers `s0` to `s11` start as zeros, and nothing reads them.

`forkret()` releases the process lock that the scheduler acquired and returns to user space through `prepare_return()` and `userret`, the same exit `usertrap()` takes, as [the return chapter](/xv6-usertrap-and-return#first-return) showed. The first process also loads `/init` there, which [the first-process chapter](/xv6-first-process#forkret) traces.

![Left, the struct proc after allocproc: state USED, pid 3, a trapframe pointer, a pagetable pointer, kstack 20480, context.ra = forkret, context.sp = 24576, s0 to s11 zero. Right: a new trapframe page from kalloc; a user page table of 3 pages (root, middle and leaf) mapping only the trampoline and the trapframe; the kernel stack page, mapped at boot and empty, from 20480 up to sp = 24576. A note says the first swtch to this process loads ra and sp and returns into forkret at the top of an empty kernel stack.](figures/allocproc-result.svg)

*Figure 4. A slot just after allocproc(). The context makes the first switch look like a return into forkret().*

A new process therefore costs 4 pages before it has any user memory: the trapframe and the 3 pages of its page table, 16384 bytes. `kfork()` then copies the parent's memory with [`uvmcopy()`](/xv6-user-address-space#uvmcopy), and the first process gets its memory from `exec`.

<Quiz id="q4" />

## proc_pagetable(): the two pages every process has {#proc-pagetable}

Every user page table starts with the same two mappings at the top of the address space:

```c id="proc-pagetable-up"
pagetable_t
proc_pagetable(struct proc *p)
{
  pagetable_t pagetable;
  // ...
  pagetable = uvmcreate();
  if (pagetable == 0)
    return 0;
  // ...
  if (mappages(pagetable, TRAMPOLINE, PGSIZE, (uint64)trampoline,
               PTE_R | PTE_X) < 0) {
    uvmfree(pagetable, 0);
    return 0;
  }
  // ...
  if (mappages(pagetable, TRAPFRAME, PGSIZE, (uint64)(p->trapframe),
               PTE_R | PTE_W) < 0) {
    uvmunmap(pagetable, TRAMPOLINE, 1, 0);
    uvmfree(pagetable, 0);
    return 0;
  }

  return pagetable;
}
```

Full function: [`proc_pagetable()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L175-L205), annotated on the site as [proc_pagetable()](xv6:kernel/proc.c#proc_pagetable).

`uvmcreate()` allocates a zeroed root page, as [the user address space chapter](/xv6-user-address-space#uvmcreate) showed. The trampoline is mapped readable and executable, the trapframe readable and writable, and neither has `PTE_U`, so user code can touch neither page. The trampoline page is the kernel's own code page and is shared by every process; the trapframe page is this process's own. That is the reason for the order in `allocproc()`: `p->trapframe` must exist before this function can map it. The two pages sit next to each other at the top of the address space, so they share one middle-level and one leaf page-table page, and with the root that makes 3 page-table pages.

`exec` calls `proc_pagetable()` as well, to build the page table of the new program image [before it gives up the old one](/xv6-exec#commit).

The error path shows a rule that the teardown follows too. When the second mapping fails, the trampoline mapping is removed with the last argument of `uvmunmap()`, `do_free`, equal to 0, because the trampoline page belongs to the kernel and must never be freed. The normal teardown does the same:

```c id="proc-freepagetable-up"
void
proc_freepagetable(pagetable_t pagetable, uint64 sz)
{
  uvmunmap(pagetable, TRAMPOLINE, 1, 0);
  uvmunmap(pagetable, TRAPFRAME, 1, 0);
  uvmfree(pagetable, sz);
}
```

Full function: [`proc_freepagetable()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L209-L215).

Both special pages are unmapped without being freed. Then `uvmfree()` frees the user pages from 0 to `sz` and the page-table pages. The trapframe page is not in that range, so `freeproc()` frees it separately, with `kfree()`.

## freeproc(): returning a slot {#freeproc}

`freeproc()` is the inverse of `allocproc()`:

```c id="freeproc-up"
static void
freeproc(struct proc *p)
{
  if (p->trapframe)
    kfree((void *)p->trapframe);
  p->trapframe = 0;
  if (p->pagetable)
    proc_freepagetable(p->pagetable, p->sz);
  p->pagetable = 0;
  p->sz = 0;
  p->pid = 0;
  p->name[0] = 0;
  p->chan = 0;
  p->killed = 0;
  p->xstate = 0;
  p->state = UNUSED;
}
```

Full function: [`freeproc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L155-L171).

The caller holds `p->lock`. Three places call it: `kwait()`, when a parent collects a zombie child, and the failure paths of `allocproc()` and `kfork()`, when a process under construction cannot be finished. The `if` tests matter for the failure paths, where the trapframe or the page table may not exist yet.

Several fields are left alone. `kstack` belongs to the slot. `context` is rewritten by the next `allocproc()`. `ofile` and `cwd` are empty already, because `kexit()` closed the files and released the directory, and a process that failed during `fork` never had them.

`parent` is left alone too, because of its lock. It may only be written while holding `wait_lock`, and the failure paths in `allocproc()` and `kfork()` hold only `p->lock`. So the code that frees a zombie clears the field itself, under `wait_lock`, just before it calls `freeproc()`: inside `kwait()`, the line `pp->parent = 0;` comes right before `freeproc(pp);`, as [the next chapter's reading of kwait()](/xv6-fork-exit-wait-kill#kwait) shows.

The result is a fixed picture of every free slot: `pid`, `chan`, `killed`, `xstate` and `parent` are 0, and there is no trapframe and no page table. `allocproc()` relies on that picture and sets only the fields it needs. In particular it never clears `killed`.

The same division of work shows what a zombie still owns. `kexit()` closes the files and the directory, but the trapframe, the page table and all user memory stay allocated until the parent's `kwait()` calls `freeproc()`. In xv6 a zombie therefore holds its slot and all its memory, and a parent that never waits keeps both in use.

**Problem.** A zombie's user memory is 3 pages, `sz` = 12288, all of them mapped and all below 2 MB, so a single leaf page-table page covers them. When its parent's `kwait()` calls `freeproc()`, how many pages go back to the allocator, and how many bytes is that?

> [!SOLUTION] Show solution
>
> 1. `freeproc()` frees the trapframe with `kfree()`: 1 page.
> 2. `proc_freepagetable()` unmaps the trampoline and the trapframe without freeing them, and `uvmfree()` frees the user pages from 0 to `sz`: 3 pages.
> 3. `freewalk()` then frees every page-table page. The user pages need the root, one middle-level page and one leaf page; the trampoline and trapframe at the top need one more middle-level page and one more leaf page: 5 pages.
> 4. In total
>
>    $$
>    \begin{aligned}
>    1 + 3 + 5 &= 9 \text{ pages},\\
>    9 \times 4096 &= 36864 \text{ bytes}.
>    \end{aligned}
>    $$
>
> 5. The kernel stack is not among them: it belongs to the slot, and the next process in the slot uses it again.

The picture of a free slot explains [the first two lines of kkill()](xv6:kernel/proc.c#L605), which return -1 at once when the PID is 0. `kkill()` finds its victim by comparing PIDs in every slot, `UNUSED` ones included, and every free slot has PID 0. Without that test, `kill(0)` would match the first free slot and set its `killed` flag, and because `allocproc()` trusts the picture, the next process placed in that slot would die at its first trap. [The fork, exit, wait and kill chapter](/xv6-fork-exit-wait-kill#kill-zero) removes the test and watches it happen.

<Quiz id="q5" />

## Which lock protects which field {#locking}

The three groups in `struct proc` follow one question: which code, running on which hart, touches the field?

| Fields | Lock | Who touches them besides the process |
|---|---|---|
| `state`, `chan`, `killed`, `xstate`, `pid` | `p->lock` | the scheduler of every hart, `wakeup()`, `kkill()`, the parent's `kwait()` |
| `parent` | `wait_lock` | `kwait()` scanning for children, `kexit()` handing children to `init` |
| `kstack`, `sz`, `pagetable`, `trapframe`, `context`, `ofile`, `cwd`, `name` | none | only code that runs while the process cannot run |

**The `p->lock` fields** are read and written for this process by code that runs for other processes, often on other harts: hart 1's scheduler tests `state` while hart 0's `wakeup()` changes it. Each process has its own lock, so two harts that work on different processes never wait for each other. The lock has a second job: a process holds it across `swtch`, which keeps another hart from running it before the switch is complete. The [scheduler chapter](/xv6-scheduler-and-swtch#yield) is about that hand-off. The PID is in this group as well, although only `allocproc()` and `freeproc()` change it, because `kkill()` and `kwait()` read the PIDs of other processes.

**`parent`** has a lock of its own for three reasons, all in `kexit()` and `kwait()`, which the [next chapter](/xv6-fork-exit-wait-kill#wait-lock) reads in full.

1. A parent in `kwait()` finds its children by reading the `parent` field of all 64 slots. A process in `kexit()` rewrites the `parent` field of each of its children to `init`. Under per-process locks, both would have to take many locks, and holding several of them at once invites deadlock. One global lock covers every `parent` field at once.
2. The parent sleeps until "one of my children is a zombie", a condition about several processes. The parent must test that condition and go to sleep as one step: if a child could exit and send its wakeup between the test and the sleep, the parent would miss it and sleep on. So the parent holds one lock while it tests and goes to sleep, and every exiting child takes the same lock before it wakes the parent; [the sleep chapter](/xv6-sleep-and-wakeup#sleep-prepare) calls this the condition lock. `wait_lock` is that lock: the parent tests and registers under it, and an exiting child wakes the parent and becomes a zombie under it.
3. An exiting child reads `p->parent` to wake its parent, and the parent may be exiting at the same moment and handing the child to `init`. Holding `wait_lock` makes the two exits take turns, so the wakeup goes to the process that really is the parent.

The comment above `wait_lock` fixes the lock order: it [must be acquired before any `p->lock`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L23-L27). [`kfork()`](/xv6-fork-exit-wait-kill#kfork) shows the rule at work. It has the child's lock from `allocproc()`, but it [releases that lock, takes `wait_lock` to set `np->parent`, and only then takes the child's lock again](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L294-L302) to make it `RUNNABLE`.

**The private fields** are used by the process itself while it runs. Other code touches them only when the process cannot run: `allocproc()` and `kfork()` fill them in while the new process is `USED`, and `freeproc()` clears them when the process is a zombie or never ran. The scheduler reads `context` only inside `swtch`, with `p->lock` held. Ctrl-P breaks the rules on purpose: `procdump()` reads `pid`, `state` and `name` with no lock at all, because it must work on a machine whose locks are stuck.

**`pid_lock`**, the remaining lock in `proc.c`, protects only `nextpid`, as [the table section](#table) showed.

<Quiz id="q6" />

## mycpu() and myproc() {#mycpu}

Kernel code often needs the current process, to find its trapframe, its page table or its open files. The kernel finds it through a per-hart structure:

```c id="struct-cpu-up"
// Per-CPU state.
struct cpu {
  struct proc *proc;      // The process running on this cpu, or null.
  struct context context; // swtch() here to enter scheduler().
  int noff;               // Depth of push_off() nesting.
  int intena;             // Were interrupts enabled before push_off()?
};

extern struct cpu cpus[NCPU];
```

Source: [`kernel/proc.h`, lines 21-29](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.h#L21-L29).

`proc` is the process this hart is running, or 0 while the hart is in the scheduler. `context` holds the scheduler's own registers, which a process switches back to in `sched()`. `noff` and `intena` count nested `push_off()` calls and remember whether interrupts were on before the first one; the [spinlock chapter](/xv6-spinlocks#push-off) uses them. `NCPU` is 8, so `cpus` has 8 entries of 128 bytes. The structure has no lock, because each hart reads and writes only its own entry; [the multicore chapter](/xv6-multicore#struct-cpu) returns to it.

The functions that find the entry are short:

```c id="mycpu-myproc-up"
// Return this CPU's cpu struct.
// Interrupts must be disabled.
struct cpu *
mycpu(void)
{
  int id = cpuid();
  struct cpu *c = &cpus[id];
  return c;
}

// Return the current struct proc *, or zero if none.
struct proc *
myproc(void)
{
  push_off();
  struct cpu *c = mycpu();
  struct proc *p = c->proc;
  pop_off();
  return p;
}
```

Lines 71-90 of [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L71-L90).

[cpuid()](xv6:kernel/proc.c#cpuid) returns the register `tp`, which holds the hart's number in the kernel. `start()` copied `mhartid` into `tp` at boot. User code may use `tp` for its own purposes, so [`uservec` reloads it](/xv6-trampoline-and-uservec#kernel-values) on every trap from the trapframe's `kernel_hartid`, which `prepare_return()` filled in on the hart that last returned to user mode.

The comment on `mycpu()` asks for interrupts to be off, and Figure 5 shows why. Process A runs in the kernel on hart 0 and calls `mycpu()`, which reads 0 from `tp`. Suppose a timer interrupt arrives right after, and A yields. Later the scheduler of hart 1 resumes A, while hart 0 runs process C. A now holds a pointer to `cpus[0]`, whose `proc` field names C. A would treat C as itself, or change hart 0's `noff` and `intena`. With interrupts off, no timer interrupt can move A to another hart between reading `tp` and using the pointer.

![Top: hart 0 with tp = 0 points to cpus[0].proc, which points to process A; hart 1 with tp = 1 points to cpus[1].proc, which points to process B. Below, four steps: A on hart 0 reads tp and gets 0; a timer interrupt makes A call yield(); hart 1 resumes A while hart 0 now runs C; A uses its pointer to cpus[0] and finds C. A note: push_off() before reading tp keeps both steps on the same hart.](figures/mycpu-hazard.svg)

*Figure 5. A pointer from mycpu() is only good on the hart that produced it.*

[myproc()](xv6:kernel/proc.c#myproc) does exactly that: `push_off()` turns interrupts off for the two lines that read `c->proc`, and `pop_off()` restores the previous state. Its result stays correct after interrupts come back on, because it names the process, and the process is the same on whichever hart it continues. So kernel code calls `myproc()` anywhere, while it uses `mycpu()` only with interrupts already off, inside a spinlock or between `push_off()` and `pop_off()`.

<Quiz id="q7" />

> [!DEEPER] Going deeper
> **The older freeproc().** Older versions of xv6 cleared `p->parent` inside `freeproc()`. On the failure paths of `allocproc()` and `kfork()` that write happened without `wait_lock`, while another hart's `kwait()` could be reading `parent` fields under `wait_lock`. The value written was 0 over a 0, so nothing visibly broke, but it was a data race under the rule in `proc.h`, and xv6 moved the write into `kwait()`.
>
> **Linux.** Linux's process control block, `task_struct`, is allocated dynamically, linked into lists, and found by PID through an index instead of a scan. Linux also reuses PIDs: the counter wraps around below a configurable maximum. An exiting Linux task gives up its memory at once and leaves only a small record for the parent's `wait`, so a Linux zombie is much cheaper than an xv6 one.

## Lab: a table of four slots {#lab}

This lab runs on your own checkout of xv6 at the series' commit. It shrinks the process table to see where `fork` starts to fail.

**Read.** The [`NPROC` line](xv6:kernel/param.h#L1) in `kernel/param.h`, `procinit()` and the scan at the top of `allocproc()`. Every array and loop sized by `NPROC` follows the change: the table, the kernel stacks that `proc_mapstacks()` maps, and every scan.

**Change.** Give the kernel four slots:

```diff id="lab-diff"
--- a/kernel/param.h
+++ b/kernel/param.h
@@ -1,4 +1,4 @@
-#define NPROC       64                // maximum number of processes
+#define NPROC       4                 // maximum number of processes
 #define NCPU        8                 // maximum number of CPUs
 #define NOFILE      16                // open files per process
 #define NFILE       100               // open files per system
```

**Run.** Boot with `make qemu CPUS=1` and type a plain command and a pipeline.

**Observe.**

```text id="lab-out"
$ echo hi
hi
$ echo hi | cat
fork
$ 
```

**Check.** `echo hi` needs one slot besides `init` and the shell, so it still works. The pipeline needs three: the shell's child takes slot 2, the process for `echo` takes slot 3, and the fork for `cat` finds the table full. `fork()` returns -1, and the shell's child prints `fork` and exits. Before you raise `NPROC` again, predict the smallest value for which the pipeline works, then try it. Put 64 back afterwards.

The site's [tour of fork](https://xv6.jyotiprakash.org/tours/20-fork.html) walks through `kfork()`, which begins with `allocproc()`. The next chapter, [fork, exit, wait and kill](/xv6-fork-exit-wait-kill#kfork), uses every field of this chapter: it fills a slot in `kfork()`, empties most of it in `kexit()`, and frees it in `kwait()`.

<Quiz id="q8" />
