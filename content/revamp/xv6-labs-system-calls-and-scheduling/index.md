---
title: "xv6 Labs I: a New System Call and a New Scheduler"
slug: "xv6-labs-system-calls-and-scheduling"
date: "2026-12-22"
updated: "2026-12-22"
description: "Two kernel labs on xv6: a getreadcount system call whose counter every hart shares, and a new scheduler, first by priority with aging against starvation and then by lottery tickets."
tags: [xv6, risc-v, system-calls, scheduling, priority-scheduling, lottery-scheduling, aging, lab, kernel]
series: "xv6"
series_order: 36
teaches: [xv6-lab-getreadcount, xv6-lab-priority-scheduler, xv6-lab-lottery-scheduler]
mentions: [lottery-scheduling, priority-scheduling, aging, starvation, race-condition, xv6-adding-a-syscall, xv6-scheduler-loop]
prerequisites: [xv6-multicore, xv6-system-calls, xv6-scheduler-and-swtch, mlfq-hrrn-and-proportional-share]
merged_from: []
---

This chapter has two labs, and in both you change the kernel yourself. The first adds a system call, `getreadcount`, that returns how many times any process has called `read()` since boot. The second replaces xv6's round-robin scheduler, first with a priority scheduler and a call that sets a process's priority, then with a lottery scheduler and a call that sets its number of tickets. The two labs touch the two paths that earlier chapters read most closely: the way from `ecall` to a `sys_` function, and the loop that picks the next process to run.

Each lab follows the same plan: the objective, the files to change, hints, a test program, and a reference solution shown as its key changes, with the output it produces. Start each lab from a clean [checkout of the series commit](/xv6-getting-the-source#checkout), and boot with one hart, `make qemu CPUS=1`, so that the output comes out the same on every run.

**Prerequisites:** [system calls in xv6](/xv6-system-calls) for the dispatch path and [the five edits that add a call](/xv6-system-calls#lab), [the scheduler and swtch](/xv6-scheduler-and-swtch) for the loop that the second lab replaces, [spinlocks](/xv6-spinlocks) for `acquire()` and `release()`, and [lottery scheduling](/mlfq-hrrn-and-proportional-share#lottery) for the policy itself.

## Lab 1: counting calls to read() {#readcount-spec}

**Objective.** Add a system call `getreadcount` that returns the total number of times any process has called `read()` since the kernel booted. Write a test program, `user/testreadcount.c`, that calls `read()` several times and then prints what `getreadcount` returns, and list every file you changed with one sentence for each.

**Hints.** Follow an existing call through the tree: `grep` for `getpid` and you find its number in `kernel/syscall.h`, its table entry in `kernel/syscall.c`, its handler in `kernel/sysproc.c`, its stub line in `user/usys.pl` and its prototype in `user/user.h`. The new call needs the same five kinds of edit, which the [getppid lab](/xv6-system-calls#lab) walks through one by one. The new number is 23, the first one after `sync` (22).

What makes this lab more than a copy of `getppid` is the counter. Before writing code, settle three questions about it.

1. **Where does the counter live?** It counts calls by every process, so it is one variable for the whole system. A field of `struct proc` would count each process separately and lose the count of every process that exits. The variable goes into `kernel/sysfile.c` next to `sys_read()`, declared `static` so that no other file can change it. The handler then has to live in the same file, although the handlers of `getpid` and `getppid` are in `sysproc.c`.
2. **Which calls count?** Every call, including a call that fails because its file descriptor is not open. So the increment comes first in `sys_read()`, before [`argfd()`](xv6:kernel/sysfile.c#argfd) can return -1.
3. **What protects it?** A lock, for the reasons in the next section.

```c id="sys-read-up"
uint64
sys_read(void)
{
  struct file *f;
  int n;
  uint64 p;

  argaddr(1, &p);
  argint(2, &n);
  if (argfd(0, 0, &f) < 0)
    return -1;
  return fileread(f, p, n);
}
```

Full function: [`sys_read()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L68-L80).

This is the function to change. Its early return of -1 is a call that a counter placed further down would miss.

![Six boxes, one per file. user/user.h gets the prototype int getreadcount(void). user/usys.pl gets entry("getreadcount"), from which the build makes the stub. kernel/syscall.h gets #define SYS_getreadcount 23. kernel/syscall.c gets the extern declaration and the table line. kernel/sysfile.c, highlighted, gets the counter, its lock, the increment at the top of sys_read() and the handler. The Makefile gets the test program in UPROGS.](figures/readcount-files.svg)

*Figure 1. The six files of the lab. Five are the usual edits for a new call; the counter and its lock are the new part.*

## Why the counter needs a lock {#lost-update}

The statement `readcount++` looks like one step, but an ordinary add on RISC-V works only on registers, so the compiler emits three instructions: a load of the counter into a register, an add, and a store back. Under [xv6 on several harts](/xv6-multicore#harts), two processes can be inside `sys_read()` at the same moment, and nothing stops their three instructions from interleaving.

Suppose the counter holds 100 and two processes call `read()` at the same time on harts 0 and 1. Hart 0 loads 100, and before it stores, hart 1 also loads 100. Each adds 1 and each stores 101. Two calls were made and the counter rose by one, as the top half of Figure 2 shows. This is a lost update, the textbook [race condition](/synchronization#bank-race).

Booting with one hart makes the race rare but does not remove it. `usertrap()` turns interrupts on [just before it calls `syscall()`](xv6:kernel/trap.c#L66), so a timer interrupt can arrive between the load and the store. [`kerneltrap()`](/xv6-device-interrupts-and-kerneltrap#kerneltrap) then [calls `yield()`](xv6:kernel/trap.c#L158), another process runs and calls `read()`, and when the first process resumes it stores a value that is out of date.

The fix is a spinlock that every access to the counter takes:

```diff id="readcount-lock-diff"
+// Calls to read() since boot, by every process. Several harts
+// can run sys_read() at once, so the count has its own lock.
+static struct spinlock readcount_lock = {.name = "readcount"};
+static int readcount;
+
+uint64
+sys_getreadcount(void)
+{
+  int n;
+
+  acquire(&readcount_lock);
+  n = readcount;
+  release(&readcount_lock);
+  return n;
+}
```

```diff id="readcount-incr-diff"
   int n;
   uint64 p;
 
+  acquire(&readcount_lock); // count the call, even if it fails
+  readcount++;
+  release(&readcount_lock);
+
   argaddr(1, &p);
   argint(2, &n);
   if (argfd(0, 0, &f) < 0)
```

`acquire()` does two things here, both described in [the spinlock chapter](/xv6-spinlocks#acquire). Its atomic swap keeps every other hart out until `release()`, and its `push_off()` turns interrupts off on this hart, which closes the one-hart window as well. The lock is declared with a static initializer that sets the name and leaves `locked` and `cpu` at 0, which is exactly what [`initlock()`](xv6:kernel/spinlock.c#initlock) would do at run time, so the lab needs no call in `main()`. The handler reads the counter under the same lock. That follows the simplest rule for shared data: every access goes through its lock, and nobody has to argue about which accesses could do without it.

![Two columns, hart 0 and hart 1, time running downwards. Top, without a lock: hart 0 loads 100, hart 1 loads 100, both add 1 and get 101, hart 0 stores 101 and hart 1 stores 101. Two read calls were made and the counter rose by one. Bottom, with readcount_lock: hart 0 acquires the lock, loads 100 and stores 101, while hart 1 spins in acquire; hart 0 releases, and hart 1 loads 101, stores 102 and releases. The counter rose by two.](figures/lost-update.svg)

*Figure 2. The lost update and the same two calls under `readcount_lock`.*

> [!DEEPER] Going deeper
> **One atomic instruction instead of a lock.** A counter that orders nothing else can also be kept with a single atomic add: `__atomic_fetch_add()` with `__ATOMIC_RELAXED` ordering in `sys_read()`, and `__atomic_load_n()` in the handler. On RISC-V the add compiles to one `amoadd.w`, which reads, adds and writes the word as one indivisible step, as [the RISC-V atomics chapter](/riscv-atomics-lr-sc-and-amos#amo) shows. Relaxed ordering is enough because no other memory access depends on the count. The lock is the better first answer in a lab, because it is the pattern the rest of xv6 uses and because it extends to an update of two variables at once, which a single atomic instruction cannot do.

<Quiz id="q2" />

<Quiz id="q3" />

## The reference solution and its test {#readcount-solution}

The remaining edits are the four that every new call needs, the same as for `getppid`:

- `kernel/syscall.h`: `#define SYS_getreadcount 23`.
- `kernel/syscall.c`: the `extern` declaration of `sys_getreadcount` and the table line `[SYS_getreadcount] = sys_getreadcount,`.
- `user/usys.pl`: `entry("getreadcount");`, so that the build generates the stub.
- `user/user.h`: the prototype `int getreadcount(void);`.

<details><summary>The whole patch</summary>

```diff id="readcount-full"
--- a/kernel/syscall.h
+++ b/kernel/syscall.h
@@ -21,3 +21,4 @@
 #define SYS_mkdir  20
 #define SYS_close  21
 #define SYS_sync   22
+#define SYS_getreadcount 23
--- a/kernel/syscall.c
+++ b/kernel/syscall.c
@@ -103,6 +103,7 @@
 extern uint64 sys_mkdir(void);
 extern uint64 sys_close(void);
 extern uint64 sys_sync(void);
+extern uint64 sys_getreadcount(void);
 
 // An array mapping syscall numbers from syscall.h
 // to the function that handles the system call.
@@ -130,6 +131,7 @@
   [SYS_mkdir]   = sys_mkdir,
   [SYS_close]   = sys_close,
   [SYS_sync]    = sys_sync,
+  [SYS_getreadcount] = sys_getreadcount,
   // clang-format on
 };
 
--- a/user/usys.pl
+++ b/user/usys.pl
@@ -43,3 +43,4 @@
 entry("pause");
 entry("uptime");
 entry("sync");
+entry("getreadcount");
--- a/user/user.h
+++ b/user/user.h
@@ -25,6 +25,7 @@
 int pause(int);
 int uptime(void);
 int sync(void);
+int getreadcount(void);
 
 // ulib.c
 int stat(const char *, struct stat *);
--- a/kernel/sysfile.c
+++ b/kernel/sysfile.c
@@ -64,7 +64,23 @@
   filedup(f);
   return fd;
 }
 
+// Calls to read() since boot, by every process. Several harts
+// can run sys_read() at once, so the count has its own lock.
+static struct spinlock readcount_lock = {.name = "readcount"};
+static int readcount;
+
+uint64
+sys_getreadcount(void)
+{
+  int n;
+
+  acquire(&readcount_lock);
+  n = readcount;
+  release(&readcount_lock);
+  return n;
+}
+
 uint64
 sys_read(void)
 {
@@ -72,6 +88,10 @@
   int n;
   uint64 p;
 
+  acquire(&readcount_lock); // count the call, even if it fails
+  readcount++;
+  release(&readcount_lock);
+
   argaddr(1, &p);
   argint(2, &n);
   if (argfd(0, 0, &f) < 0)
```

</details>

The test program calls `read()` four times on `README` and once on descriptor 99, which is not open, and prints the count before and after. Save it as `user/testreadcount.c`, add `$U/_testreadcount\` to `UPROGS` in the `Makefile`, and run it twice:

```text id="readcount-out"
$ testreadcount
before 14, after 19
$ testreadcount
before 33, after 38
```

<details><summary>Full program</summary>

```c title="testreadcount.c"
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

// Call read() five times, once with a descriptor that is not
// open, and print how far getreadcount() moved.
int
main(void)
{
  char buf[8];
  int fd, before, after;

  before = getreadcount();
  fd = open("README", O_RDONLY);
  for (int i = 0; i < 4; i++)
    read(fd, buf, sizeof(buf));
  close(fd);
  read(99, buf, sizeof(buf)); // fails, and still counts
  after = getreadcount();
  printf("before %d, after %d\n", before, after);
  exit(0);
}
```

</details>

The count rose by 5 in each run, so the call on the closed descriptor was counted too. The first value needs a closer look. Before the test program starts, the shell has already read its command line, and it reads it with [`gets()`](xv6:user/ulib.c#gets), which calls `read()` once for each byte. `testreadcount` is 13 letters, and with the newline that makes 14 calls. The second run starts from 19, the value the first run left, plus the 14 reads of the second command line, which gives 33.

**Problem.** Suppose the increment is placed just before the final `return fileread(f, p, n);` instead of at the top of `sys_read()`. What does the first run of `testreadcount` print after a fresh boot?

> [!SOLUTION] Show solution
>
> 1. The shell's 14 reads of the command line all succeed, so they are still counted, and `before` is 14 as before.
> 2. The four reads of `README` reach `fileread()` and are counted.
> 3. The read on descriptor 99 returns -1 from `argfd()` before it reaches the increment, so it is not counted.
> 4. The program therefore prints `before 14, after 18`. The placement decides what the number means: at the top it counts calls, and after the check it counts calls that reached a file.

<Quiz id="q1" />

## Lab 2: a priority scheduler {#prio-spec}

**Objective.** Replace xv6's round-robin scheduler with a scheduler of your choice, either by priority or by lottery, and add a system call that lets a process set its own priority or ticket count. Write a test that forks several children with different values and shows what each receives. This chapter builds the priority version first and the lottery version afterwards.

[`scheduler()`](xv6:kernel/proc.c#scheduler) treats every process alike. It scans the process table and runs each `RUNNABLE` process in turn, as [turns in slot order](/xv6-scheduler-and-swtch#slot-order) describes. The lab gives processes priorities, in the sense of [priority scheduling](/priority-and-round-robin-scheduling#priority-scheduling), under these rules:

- Every process has a priority from 0 to 9, and a smaller number is more important.
- The first process starts at priority 5, and a child starts with its parent's priority.
- The scheduler always runs the most important `RUNNABLE` process, and processes of the same priority take turns.
- `setpriority(prio)` sets the caller's priority and returns the old one, or -1 if `prio` is out of range.

The priority is a new field of `struct proc`. Other harts' schedulers read it at any moment, so it belongs to the group of fields that `p->lock` protects:

```c id="proc-locked-up"
  // p->lock must be held when using these:
  enum procstate state; // Process state
  void *chan;           // If non-zero, sleeping on chan
  int killed;           // If non-zero, have been killed
  int xstate;           // Exit status to be returned to parent's wait
  int pid;              // Process ID
```

These are [lines 85-90 of `kernel/proc.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.h#L85-L90).

The lab adds `int priority;` after `pid`, and two constants to `kernel/param.h`: `NPRIO`, which is 10, and `DEFPRIO`, which is 5. [`allocproc()`](xv6:kernel/proc.c#allocproc) sets `p->priority = DEFPRIO;` while it holds the new slot's lock, and [`kfork()`](xv6:kernel/proc.c#kfork) copies the parent's value next to the name. `kfork()` reads the parent's priority without the parent's lock, which is safe because only the parent itself ever writes it, and the parent is busy inside `fork()`. The handler goes in `kernel/sysproc.c`, next to `sys_getpid()`, and takes the lock to write:

```diff id="setpriority-diff"
+// Set the caller's priority. Return the old one, or -1
+// if prio is not between 0 and NPRIO - 1.
+uint64
+sys_setpriority(void)
+{
+  struct proc *p = myproc();
+  int prio, old;
+
+  argint(0, &prio);
+  if (prio < 0 || prio >= NPRIO)
+    return -1;
+  acquire(&p->lock);
+  old = p->priority;
+  p->priority = prio;
+  release(&p->lock);
+  yield(); // a more important process may run now
+  return old;
+}
```

The call to [`yield()`](xv6:kernel/proc.c#yield) at the end matters when a process lowers its own priority. Without it, the process would keep the hart until the next timer interrupt, up to a tenth of a second later, even if a more important process were waiting. With it, the scheduler decides again at once. `yield()` acquires `p->lock` itself, which is why the handler releases the lock before calling it. The number, stub, prototype and table line are the usual four edits, with the number 23 again, because each lab starts from a clean tree. Besides those four files, Lab 2 changes `kernel/param.h`, `kernel/proc.h`, `kernel/proc.c` and `kernel/sysproc.c`, and each test program goes into `UPROGS` in the `Makefile`.

## Choosing the process in two passes {#prio-pick}

The upstream loop, the one in unmodified xv6, runs each `RUNNABLE` process as soon as it meets it. A priority scheduler cannot do that, because it must know the best priority among all the runnable processes before it chooses one. Reading a slot requires that slot's lock, and holding all 64 locks of the table at once would stop every other hart from touching any process while one hart decides, and two harts that start their scans at different slots would take the locks in different orders and could deadlock each other. So the new loop makes two passes, as Figure 3 shows. The first visits every slot, taking and releasing each lock in turn, and remembers the best candidate:

```diff id="pass1-diff"
+    // Pass 1: find the best priority among RUNNABLE processes.
+    // Ties go to the first one at or after slot next.
+    best = 0;
+    bestprio = NPRIO;
+    for (i = 0; i < NPROC; i++) {
+      p = &proc[(next + i) % NPROC];
+      acquire(&p->lock);
+      if (p->state == RUNNABLE && p->priority < bestprio) {
+        best = p;
+        bestprio = p->priority;
+      }
+      release(&p->lock);
+    }
+    if (best == 0) {
+      // nothing to run; stop running on this core until an interrupt.
+      asm volatile("wfi");
+      continue;
+    }
```

The scan starts at slot `next`, one past the slot of the process this hart ran last, and wraps around the table. The comparison is a strict `<`, so among processes of the best priority the first one found wins, and equal priorities are served in slot order after the one that ran last, which is round robin among equals. `bestprio` starts at `NPRIO`, worse than any real priority, so any `RUNNABLE` process beats it. If no slot is `RUNNABLE`, the hart waits for an interrupt with `wfi` and starts again, as the upstream code does ([what an idle hart does](/xv6-multicore#idle)).

The second pass is the upstream switch with two changes. It acquires only the chosen process's lock and checks again that the process is still `RUNNABLE`, because no lock was held between the passes, and in that gap another hart may have picked the same process, or the process may have been killed. If the check fails, the scheduler releases the lock and starts a new round. If it succeeds, the lock protocol is exactly [the upstream one](/xv6-scheduler-and-swtch#yield): the scheduler holds `best->lock` across `swtch()`, the process releases it, and the process acquires it again before it switches back. When the process gives the hart back, the scheduler sets `next = best - proc + 1`, the slot after it.

![Top, the upstream loop in one pass: for each slot in table order, acquire its lock, run the process if it is RUNNABLE with the lock held across swtch, and release the lock; if none ran, wfi. Bottom, the priority loop in two passes. Pass 1 visits every slot from next, wrapping around, takes each lock in turn and remembers the best RUNNABLE process; if there is none, wfi and start again. Pass 2 acquires only the chosen process's lock, checks that it is still RUNNABLE, runs it with the lock held, sets next to its slot plus one, and releases the lock.](figures/sched-loop.svg)

*Figure 3. The scheduler loop before and after the lab. Only pass 2 holds a lock across the switch.*

A small example shows the rotation. Say slots 2 to 6 hold processes A to E with priorities 3, 1, 0, 1 and 4, and C is asleep. B in slot 3 ran last, so `next` is 4. Pass 1 visits slots 4, 5, 6 and then wraps through slots 0 to 3. It skips the sleeping C and picks D in slot 5, the first `RUNNABLE` process at priority 1. In the next round `next` is 6, the scan reaches B before D, and B runs. B and D alternate while A and E wait.

The priority can also change between the passes, if the process runs `setpriority` on another hart. This hart may then run it once at a priority it no longer has, which is harmless, because the next round reads the new value.

Each decision now costs a scan of all 64 slots, where one upstream scan runs every runnable process once. For a table of 64 slots that is cheap. A kernel with thousands of processes keeps a queue for each priority level instead, so that the cost of a choice does not grow with the number of processes.

<details><summary>The whole new scheduler loop</summary>

```diff id="prio-sched-full"
@@ -428,8 +430,9 @@
 void
 scheduler(void)
 {
-  struct proc *p;
+  struct proc *p, *best;
   struct cpu *c = mycpu();
+  int i, bestprio, next = 0;
 
   c->proc = 0;
   for (;;) {
@@ -441,31 +444,44 @@
     intr_on();
     intr_off();
 
-    int found = 0;
-    for (p = proc; p < &proc[NPROC]; p++) {
-      acquire(&p->lock);
-      if (p->state == RUNNABLE) {
-        // Switch to chosen process.  It is the process's job
-        // to release its lock and then reacquire it
-        // before jumping back to us.
-        p->state = RUNNING;
-        c->proc = p;
-        swtch(&c->context, &p->context);
-
-        // Don't re-enable interrupts on release.
-        mycpu()->intena = 0;
-
-        // Process is done running for now.
-        // It should have changed its p->state before coming back.
-        c->proc = 0;
-        found = 1;
-      }
-      release(&p->lock);
-    }
-    if (found == 0) {
-      // nothing to run; stop running on this core until an interrupt.
-      asm volatile("wfi");
-    }
+    // Pass 1: find the best priority among RUNNABLE processes.
+    // Ties go to the first one at or after slot next.
+    best = 0;
+    bestprio = NPRIO;
+    for (i = 0; i < NPROC; i++) {
+      p = &proc[(next + i) % NPROC];
+      acquire(&p->lock);
+      if (p->state == RUNNABLE && p->priority < bestprio) {
+        best = p;
+        bestprio = p->priority;
+      }
+      release(&p->lock);
+    }
+    if (best == 0) {
+      // nothing to run; stop running on this core until an interrupt.
+      asm volatile("wfi");
+      continue;
+    }
+
+    // Pass 2: run it, unless another hart got there first.
+    acquire(&best->lock);
+    if (best->state == RUNNABLE) {
+      // Switch to chosen process.  It is the process's job
+      // to release its lock and then reacquire it
+      // before jumping back to us.
+      best->state = RUNNING;
+      c->proc = best;
+      swtch(&c->context, &best->context);
+
+      // Don't re-enable interrupts on release.
+      mycpu()->intena = 0;
+
+      // Process is done running for now.
+      // It should have changed its p->state before coming back.
+      c->proc = 0;
+      next = best - proc + 1;
+    }
+    release(&best->lock);
   }
 }
```

</details>

<Quiz id="q4" />

## Testing the order {#prio-test}

A good test makes the policy visible in output that is the same on every run. The test program `schedtest` forks three children that do the same amount of work, a busy loop of 200 million iterations, at priorities 3, 1 and 2, created in that order. Each child prints a line when it finishes.

The parent first sets its own priority to 0, the highest. Without that, the first child could become more important than its parent, still at 5, as soon as it called `setpriority(3)`, and the parent would not run again to fork the other two until that child had finished. Each child inherits 0 from the parent and lowers itself as soon as it runs. When all three exist and the parent waits, strict priority runs the child at priority 1 to the end, then the child at 2, then the child at 3:

```text id="schedtest-out"
$ schedtest
child 1 (priority 1) done
child 2 (priority 2) done
child 0 (priority 3) done
```

<details><summary>Full program</summary>

```c title="schedtest.c"
#include "kernel/types.h"
#include "user/user.h"

#define WORK 200000000

// Three children do the same work at priorities 3, 1 and 2.
int
main(void)
{
  int prio[3] = {3, 1, 2};

  setpriority(0); // stay ahead of the children while forking
  for (int i = 0; i < 3; i++) {
    if (fork() == 0) {
      setpriority(prio[i]);
      for (volatile int j = 0; j < WORK; j++)
        ;
      printf("child %d (priority %d) done\n", i, prio[i]);
      exit(0);
    }
  }
  for (int i = 0; i < 3; i++)
    wait(0);
  exit(0);
}
```

</details>

Under the upstream scheduler the three children would take turns, one timer tick each, and finish close together. Here the order follows the priorities, although child 0 was created first. Figure 4 draws the two timelines for children that each need four ticks of work.

![Two timelines of one hart, each twelve ticks long, for three children that each need four ticks of work. Top, round robin: the ticks go to child 0, 1, 2, 0, 1, 2 and so on, and the children finish at ticks 10, 11 and 12. Bottom, priority: child 1 at priority 1 runs ticks 1 to 4, child 2 at priority 2 runs ticks 5 to 8, and child 0 at priority 3 runs ticks 9 to 12.](figures/prio-timeline.svg)

*Figure 4. The same three children under round robin and under strict priority.*

## Starvation and aging {#aging}

Strict priority has a well-known weakness. A process with a poor priority runs only when no better process is runnable, and if a better one is always runnable, it never runs. This is [starvation](/priority-and-round-robin-scheduling#starvation-aging), and on one hart it is easy to produce. The program `agetest` forks two children that each count loop iterations until the clock reaches the same tick, 40 ticks after the start, about four seconds. One child runs at priority 1 and the other at priority 5. On the strict scheduler the child at priority 5 counts nothing: the child at priority 1 is runnable for all 40 ticks, and by the time it exits the time is up.

<details><summary>Full program</summary>

```c title="agetest.c"
#include "kernel/types.h"
#include "user/user.h"

#define TICKS 40

// Two children count loops for the same TICKS clock ticks,
// one at priority 1 and one at priority 5.
int
main(void)
{
  int prio[2] = {1, 5};
  int end = uptime() + TICKS;

  setpriority(0);
  for (int i = 0; i < 2; i++) {
    if (fork() == 0) {
      setpriority(prio[i]);
      int n = 0;
      while (uptime() < end)
        n++;
      printf("priority %d: %d loops\n", prio[i], n);
      exit(0);
    }
  }
  wait(0);
  wait(0);
  exit(0);
}
```

</details>

Starvation reaches further than the test. The shell also runs at priority 5, so on one hart a program at priority 4 or better that never sleeps, started in the background with `&`, keeps the shell from ever reading another command. Ctrl-P still prints the process list, because the console's interrupt handler [calls `procdump()` directly](xv6:kernel/console.c#L153) and does not need the scheduler.

**Aging** is the standard remedy: the longer a process waits, the better its priority becomes. The lab version counts rounds, the scheduling decisions in which a process was `RUNNABLE`. A new field `p->waited`, protected by `p->lock` like the priority, goes up by one each time pass 1 finds the process `RUNNABLE`, and pass 2 sets it to 0 when the process is chosen. Pass 1 compares effective priorities instead of the stored ones:

$$
\text{eff} = \max\left(0,\ p - \left\lfloor \frac{w}{\text{AGE}} \right\rfloor\right)
$$

where $p$ is the stored priority, $w$ is `p->waited`, and `AGE` is 2, set in `kernel/param.h`. The stored priority never changes, so a process returns to its own level as soon as it has run.

```diff id="aging-diff"
@@ -451,9 +452,16 @@
     for (i = 0; i < NPROC; i++) {
       p = &proc[(next + i) % NPROC];
       acquire(&p->lock);
-      if (p->state == RUNNABLE && p->priority < bestprio) {
-        best = p;
-        bestprio = p->priority;
+      if (p->state == RUNNABLE) {
+        // Aging: every AGE rounds of waiting is worth one step.
+        p->waited++;
+        prio = p->priority - p->waited / AGE;
+        if (prio < 0)
+          prio = 0;
+        if (prio < bestprio) {
+          best = p;
+          bestprio = prio;
+        }
       }
       release(&p->lock);
     }
```

Work out what this does to `agetest`. Call the children A, at priority 1, and B, at priority 5, with B in the slot after A. On one hart with two busy processes, every round is one timer tick.

- B's `waited` rises by one per round. In rounds 1 to 8 after B last ran, its effective priority is 5, 4, 4, 3, 3, 2, 2 and 1.
- A runs in almost every round, so its `waited` is 1 at each decision and its effective priority stays 1. In the round right after B has run, A has waited two rounds and is at 0, which only helps A.
- In round 8, B ties with A at 1. The scan starts at the slot after A, so it reaches B first, and B runs for one tick.
- B's `waited` returns to 0, and the cycle starts again.

B therefore gets one round in every 8, a share of $1/8 = 12.5\%$, and A gets the other 7. In general, with AGE of 2 or more and ties going to the waiting process as here, a process $g$ levels below a process that is always runnable gets one round in $g \times \text{AGE}$, here $4 \times 2 = 8$. If the tie went to A instead, B would have to reach effective priority 0 and would run once in 10 rounds. Figure 5 draws the cycle.

![A step chart over rounds 1 to 9; the vertical axis is the effective priority, 0 at the top and 5 at the bottom, and smaller is better. B starts at 5 in round 1 and improves by one step every two rounds: 4 in rounds 2 and 3, 3 in rounds 4 and 5, 2 in rounds 6 and 7, and 1 in round 8, where it ties with A. A is at 0 in round 1, the round after B last ran, and at 1 in rounds 2 to 8. B wins round 8 because the scan reaches it first, and in round 9 B is back at 5 and A at 0. A row of boxes along the bottom shows who ran: A in rounds 1 to 7, B in round 8, A in round 9.](figures/aging.svg)

*Figure 5. Aging on one hart: B wins one round in eight.*

> [!REALRUN] On a real machine
> `agetest` on the strict kernel and then on the kernel with aging, each booted on one hart under QEMU:
>
> ```text id="age-strict-out"
> $ agetest
> priority 1: 359088 loops
> priority 5: 0 loops
> ```
>
> ```text id="age-aging-out"
> $ agetest
> priority 1: 317868 loops
> priority 5: 46204 loops
> ```
>
> With aging, the child at priority 5 made 12.7% of all the loops, close to the 12.5% that the count of rounds predicts. The counts depend on the speed of the host, and with aging the two lines can come in either order, because both children stop at the same tick.

Priorities also bring the risk of **priority inversion**, described in general in [the scheduling chapter](/priority-and-round-robin-scheduling#priority-inversion). Suppose a process at priority 8 holds the [sleep-lock](/xv6-sleeplocks-and-lock-ordering) of an inode, and a process at priority 1 opens the same file and sleeps in `acquiresleep()` until the lock is free. A third process at priority 4 that never sleeps is now always the best runnable process, so on the strict scheduler with one hart the holder never runs to release the lock, and the most important process waits for the least important one. Spinlocks cannot cause this in xv6, because a process never gives up the hart while it holds one: [`sched()` panics](/xv6-scheduler-and-swtch#sched) if any lock other than `p->lock` is held. The usual remedies are priority inheritance, where the holder runs at the waiter's priority until it releases the lock, and aging, which lets the holder run eventually, as it let B run above.

<Quiz id="q5" />

## The lottery alternative {#lottery}

The same lab can be done with a [lottery scheduler](/mlfq-hrrn-and-proportional-share#lottery) instead. Each process holds a number of tickets, set with a `settickets(n)` system call, and at every decision the scheduler draws one ticket at random and runs its holder. The pieces follow the priority scheduler closely:

- `tickets` is a field protected by `p->lock`. `allocproc()` sets it to `DEFTICKETS`, which is 10, and `kfork()` copies the parent's value.
- `settickets(n)` refuses any `n` below 1 or above `MAXTICKETS`, which is 10000. The lower bound keeps every process in the draw. The upper bound keeps the sum of the tickets in an `int`: 64 processes with 10000 tickets each hold 640000.
- Pass 1 adds up the tickets of every `RUNNABLE` process, taking each lock in turn, into `total`.
- The scheduler draws a number `r` from 0 to $\text{total} - 1$.
- Pass 2 walks the table again, adding up the tickets of `RUNNABLE` processes until the running sum exceeds `r`, and runs that process.

The draw uses a linear congruential generator, one multiply and one add per draw: `seed = seed * a + c` on a 64-bit `seed`, and then `r = (seed >> 33) % total`. The draws only have to be spread evenly over the tickets and free of short patterns. A user process cannot read the seed, so nothing cryptographic is needed, and one multiply and one add are enough. The shift keeps the high bits, because the low bits of such a generator are far from random: with an odd multiplier and an odd increment, the lowest bit simply alternates between 0 and 1. Each hart keeps its own `seed` in a local variable of `scheduler()`, started from its hart number, so the harts never share the generator and need no lock for it.

Pass 2 is where the lottery differs from the priority loop. It holds each lock only while it looks at that slot, and keeps the lock of the winner across the switch:

```diff id="lottery-pass2-diff"
+    // Pass 2: walk the table to the holder of ticket r.
+    sum = 0;
+    for (p = proc; p < &proc[NPROC]; p++) {
+      acquire(&p->lock);
+      if (p->state == RUNNABLE) {
+        sum += p->tickets;
+        if (sum > r) {
+          // Switch to chosen process.  It is the process's job
+          // to release its lock and then reacquire it
+          // before jumping back to us.
+          p->state = RUNNING;
+          c->proc = p;
+          swtch(&c->context, &p->context);
+
+          // Don't re-enable interrupts on release.
+          mycpu()->intena = 0;
+          c->proc = 0;
+          release(&p->lock);
+          break;
+        }
+      }
+      release(&p->lock);
+    }
```

Figure 6 follows one draw. Three processes hold 30, 20 and 10 tickets, 60 in all, and the draw is $r = 42$. After A the running sum is 30, which does not exceed 42. After B it is 50, which does, so B runs. Ticket numbers 0 to 29 belong to A, 30 to 49 to B and 50 to 59 to C, so each process wins with a probability equal to its share of the tickets.

![A strip of 60 tickets numbered 0 to 59, split among three RUNNABLE processes in slot order: A holds 30 (tickets 0 to 29), B holds 20 (tickets 30 to 49) and C holds 10 (tickets 50 to 59). The draw is r = 42. Pass 2 adds up the tickets: after A the sum is 30, not greater than 42; after B it is 50, which is, so B runs. Below, the expected shares of the hart: A one half, B one third, C one sixth.](figures/lottery.svg)

*Figure 6. One draw, and the shares that the draws give on average.*

Between the two passes a process may go to sleep or exit. Then the running sum in pass 2 may never exceed `r`, the walk ends without a winner, and the scheduler simply draws again in the next round. A process that became `RUNNABLE` in the gap is counted in pass 2 although it was missing from `total`, so it may win a draw it was not part of, which is equally harmless. Every process with at least one ticket has a chance in every draw, so none can starve. A process can still be unlucky for a while: C, with 10 of the 60 tickets, loses 20 draws in a row with probability $(5/6)^{20} \approx 2.6\%$.

<details><summary>The whole new scheduler loop</summary>

```diff id="lottery-sched-full"
@@ -430,6 +432,8 @@
 {
   struct proc *p;
   struct cpu *c = mycpu();
+  uint64 seed = cpuid(); // each hart draws from its own sequence
+  int total, sum, r;
 
   c->proc = 0;
   for (;;) {
@@ -441,31 +445,48 @@
     intr_on();
     intr_off();
 
-    int found = 0;
+    // Pass 1: count the tickets of the RUNNABLE processes.
+    total = 0;
     for (p = proc; p < &proc[NPROC]; p++) {
       acquire(&p->lock);
-      if (p->state == RUNNABLE) {
-        // Switch to chosen process.  It is the process's job
-        // to release its lock and then reacquire it
-        // before jumping back to us.
-        p->state = RUNNING;
-        c->proc = p;
-        swtch(&c->context, &p->context);
-
-        // Don't re-enable interrupts on release.
-        mycpu()->intena = 0;
-
-        // Process is done running for now.
-        // It should have changed its p->state before coming back.
-        c->proc = 0;
-        found = 1;
-      }
+      if (p->state == RUNNABLE)
+        total += p->tickets;
       release(&p->lock);
     }
-    if (found == 0) {
+    if (total == 0) {
       // nothing to run; stop running on this core until an interrupt.
       asm volatile("wfi");
+      continue;
     }
+
+    // Draw a ticket from 0 to total - 1 with a linear
+    // congruential generator; use its high bits.
+    seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
+    r = (seed >> 33) % total;
+
+    // Pass 2: walk the table to the holder of ticket r.
+    sum = 0;
+    for (p = proc; p < &proc[NPROC]; p++) {
+      acquire(&p->lock);
+      if (p->state == RUNNABLE) {
+        sum += p->tickets;
+        if (sum > r) {
+          // Switch to chosen process.  It is the process's job
+          // to release its lock and then reacquire it
+          // before jumping back to us.
+          p->state = RUNNING;
+          c->proc = p;
+          swtch(&c->context, &p->context);
+
+          // Don't re-enable interrupts on release.
+          mycpu()->intena = 0;
+          c->proc = 0;
+          release(&p->lock);
+          break;
+        }
+      }
+      release(&p->lock);
+    }
   }
 }
```

</details>

<Quiz id="q6" />

## Measuring the shares {#lottery-shares}

The test program `lotterytest` forks three children with 30, 20 and 10 tickets. Each child counts loop iterations during the same 200 ticks, about 20 seconds, and the loop counts measure how much of the hart each child received. The parent raises its own tickets to 1000 before forking, so that it wins the draws until all three children exist, and every child starts counting at the same tick.

The expected shares are $30/60 = 1/2$, $20/60 = 1/3$ and $10/60 = 1/6$. The measured shares come close but rarely match exactly, because each of the 200 ticks is an independent draw. If a process wins each draw with probability $q$, its measured share over $N$ draws has a standard deviation of

$$
\sigma = \sqrt{\frac{q\,(1-q)}{N}},
$$

which for $q = 1/2$ and $N = 200$ is about 0.035, or 3.5 percentage points. A test of a lottery scheduler must therefore accept a range around each share instead of exact values. Because $N$ sits under a square root, halving the error takes four times as many ticks, which is why [luck evens out only over many draws](/mlfq-hrrn-and-proportional-share#lottery-convergence). Stride scheduling removes the luck and gives the exact shares over every few rounds; the site's page on [round robin in xv6](xv6:concept/round-robin) links a stride-scheduling lab built on the same loop.

> [!REALRUN] On a real machine
> One run of `lotterytest` on one hart under QEMU:
>
> ```text id="lottery-out"
> $ lotterytest
> 20 tickets: 673684 loops
> 30 tickets: 867145 loops
> 10 tickets: 269348 loops
> ```
>
> The children with 30, 20 and 10 tickets made 47.9%, 37.2% and 14.9% of the loops, against expected shares of 50.0%, 33.3% and 16.7%. Each measured share lies within 1.2 standard deviations of its expected value. The children stop at the same tick, so the lines come in any order, and another run gives other counts.

<details><summary>Full program</summary>

```c title="lotterytest.c"
#include "kernel/types.h"
#include "user/user.h"

#define TICKS 200

// Three children with 30, 20 and 10 tickets count loops
// during the same TICKS clock ticks.
int
main(void)
{
  int tickets[3] = {30, 20, 10};
  int start, end;

  settickets(1000); // win the draws while forking
  start = uptime() + 2;
  end = start + TICKS;
  for (int i = 0; i < 3; i++) {
    if (fork() == 0) {
      settickets(tickets[i]);
      while (uptime() < start)
        ;
      int n = 0;
      while (uptime() < end)
        n++;
      printf("%d tickets: %d loops\n", tickets[i], n);
      exit(0);
    }
  }
  for (int i = 0; i < 3; i++)
    wait(0);
  exit(0);
}
```

</details>

<Quiz id="q7" />

## Further exercises {#exercises}

These go beyond the reference solutions. Predict each result before you run it.

1. **A trace call.** Add `trace(mask)`, which makes the kernel print one line for each system call of the caller whose number is a set bit of `mask`, with the call's return value. The mask is a field of `struct proc` that `kfork()` copies and `exec` keeps, and the line is printed in [`syscall()`](xv6:kernel/syscall.c#syscall) after the handler returns. The site's page on [the system-call table](xv6:concept/syscall-table) links a trace lab with the full specification and a test.
2. **Three harts.** Boot the strict priority kernel with `make qemu CPUS=3` and run `agetest`. Does the child at priority 5 still count nothing? Explain the answer from the number of runnable processes and the number of harts. Then boot the aging kernel with three harts and say how fast `waited` grows when three harts run pass 1.
3. **Waking up a better process.** When [`wakeup()`](/xv6-sleep-and-wakeup#wakeup) makes a process `RUNNABLE` whose priority beats the running process, xv6 does not switch until the next timer interrupt. How long can that delay be, and what would the kernel have to do to switch at once?
4. **Another process's priority.** Let `setpriority` take a pid as a second argument, so that a parent can change a child's priority. Which lock must the handler hold while it finds the target in the table, and what happens if the target exits at the same moment?
5. **Reads per process.** Add a second call that returns how many times the caller itself has called `read()`. Where does that counter live, who writes it, and does it need a lock?

The next lab chapter, [lazy allocation and copy-on-write fork](/xv6-labs-virtual-memory), moves from the system-call and scheduling paths to the page-fault path.
