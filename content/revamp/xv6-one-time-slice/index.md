---
title: "The Dance of Privilege II: Context Switch, Kernel Traps, Boot and One Complete Time Slice"
slug: "xv6-one-time-slice"
date: "2026-12-22"
updated: "2026-12-22"
description: "One time slice in xv6, step by step: a timer interrupt takes the hart from process A, the scheduler hands it to B, B sleeps in a system call and A runs again. Along the way, traps taken inside the kernel, the boot path that returns from traps that never happened, where a stopped process keeps its state, and the rules that keep the whole trip safe."
tags: [xv6, risc-v, time-slice, context-switch, kernel-trap, boot, scheduler, invariants]
series: "xv6"
series_order: 20
teaches: [xv6-context-switch-t6, xv6-kernel-trap-t7, xv6-boot-t8, xv6-time-slice-trace, xv6-where-state-lives, xv6-invariants, xv6-privilege-misconceptions]
mentions: [context-switch-steps, mode-switch-vs-context-switch, race-condition]
prerequisites: [xv6-stacks-page-tables-and-transitions]
merged_from: []
---

The [previous chapter](/xv6-stacks-page-tables-and-transitions#transition-map) drew the map of xv6: three stacks, two page tables and the eight transitions between them, and it followed the transitions that cross between user and supervisor mode. This chapter covers the other three, the context switch (T6), the trap taken inside the kernel (T7) and boot (T8), and follows one route across the whole map. Process A is running in user mode when the timer fires. The hart passes through the trampoline, `usertrap()`, `yield()` and the scheduler into process B. B returns to user mode, makes a system call and goes to sleep, and the hart comes back to A, which carries on with the instruction the timer interrupted. At every step we can say which privilege level, which page table and which stack are in use.

**Prerequisites:** [three stacks, two page tables and every transition](/xv6-stacks-page-tables-and-transitions), [the scheduler and swtch](/xv6-scheduler-and-swtch), and [sleep and wakeup](/xv6-sleep-and-wakeup).

## The starting state {#starting-state}

The machine has one hart, so one thing runs at a time. Four processes matter, and their slots in the process table fix the order in which the scheduler meets them:

- **init** is in slot 0, `SLEEPING` in `wait()`.
- **A** is in slot 1, `RUNNING` in user mode.
- **C** is in slot 2, `SLEEPING` on an event that does not happen during the trace.
- **B** is in slot 3, `RUNNABLE`. A timer interrupt took the hart away from it earlier, along the path this chapter follows, so B is frozen inside `sched()`, called from `yield()`.

The other 60 of the 64 slots (`NPROC`) are `UNUSED`.

B's situation is the normal one. A `RUNNABLE` process that has run before is always frozen inside `sched()`, reached through `yield()` if it was preempted or through `sleep()` if it slept and was woken. A process that has never run, a child of `kfork()` or the first process, starts at `forkret()`. So a process the scheduler switches to wakes up either at the end of `sched()` or at the start of `forkret()`.

A trap into the kernel and back is a mode switch; handing the hart from one process to another is a context switch. The [process-states chapter](/process-states-pcb-and-context-switch#mode-vs-context) separates the two. One time slice contains four changes of privilege level and four calls of `swtch`, which make two context switches, A to B and B to A. Figure 1 shows the whole slice before we follow it.

![Time runs from top to bottom in two columns, user mode on the left and supervisor mode on the right. A runs in user mode. A timer interrupt arrow leads to A's kernel code in supervisor mode (usertrap, yield, sched); swtch 1 leads to the scheduler and swtch 2 to B's kernel code (sched, yield, usertrap). An sret arrow leads to B in user mode, which calls read(); an ecall arrow leads back to B's kernel code (syscall, sleep, sched). swtch 3 leads to the scheduler, swtch 4 to A's kernel code (sched, yield, usertrap), and a last sret arrow returns A to user mode.](figures/slice-timeline.svg)

*Figure 1. One time slice. Privilege changes only at the four arrows between the columns; the four `swtch` calls happen entirely in supervisor mode.*

## The timer interrupts A {#timer-trap}

Under the Sstc extension, which `start()` enables at boot, the hart raises a supervisor timer interrupt once the `time` CSR reaches `stimecmp`. In user mode a supervisor interrupt that `sie` enables is taken whatever `sstatus.SIE` says, so the hart traps before A's next instruction. The hardware does only this:

- `sepc` gets the address of the instruction A was about to execute.
- `scause` gets the interrupt bit and cause 5, the supervisor timer.
- In `sstatus`, SPP is cleared because the trap came from user mode, SPIE gets the old SIE, and SIE is cleared.
- The privilege level becomes supervisor, and the pc becomes `stvec`, which points at `uservec` in the trampoline.

`satp`, `sp` and the 31 general registers still hold A's values. `uservec` saves the registers in A's trapframe, installs the kernel page table and calls `usertrap()` with `jalr`, which leaves the address of `userret` in `ra`. `usertrap()` points `stvec` at `kernelvec`, copies `sepc` into `p->trapframe->epc` and calls `devintr()`, which calls `clockintr()`. On hart 0 that increments `ticks` and wakes its sleepers; on every hart it sets `stimecmp` about a tenth of a second ahead, which also clears the pending interrupt. `devintr()` returns 2, meaning "timer", and `usertrap()` reaches its last lines:

```c id="usertrap-end-up"
  if (killed(p))
    kexit(-1);

  // give up the CPU if this is a timer interrupt.
  if (which_dev == 2)
    yield();

  prepare_return();

  // the user page table to switch to, for trampoline.S
  uint64 satp = MAKE_SATP(p->pagetable);

  // return to trampoline.S; satp value in a0.
  return satp;
}
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L81-L95).

Interrupts are still off: trap entry cleared SIE, and `usertrap()` turns them on only for system calls. Because the cause was the timer, `yield()` runs. It returns only after A has been chosen again, and then `prepare_return()` and `userret` take A back to user mode, as the [usertrap chapter](/xv6-usertrap-and-return#yield) showed.

> [!DEEPER] Going deeper
> **Before Sstc.** Older xv6 kernels took the timer interrupt in machine mode and relayed it to supervisor mode through a handler called `timervec`; [the previous chapter](/xv6-stacks-page-tables-and-transitions#timer) and the [timer chapter of the RISC-V course](/riscv-timers-clint-and-sstc#relay) describe the relay. In the xv6 this series reads, the relay is gone, and machine mode appears only at boot.
>
> The site's tour [from timer tick to context switch](https://xv6.jyotiprakash.org/tours/11-timer-tick-to-context-switch.html) follows this path through [clockintr()](xv6:kernel/trap.c#clockintr) and [yield()](xv6:kernel/proc.c#yield).

<Quiz id="q1" />

## T6: from A to the scheduler to B {#t6}

A context switch, transition T6, changes neither the privilege level nor the page table. It changes which kernel thread runs on the hart, and with it the stack, `ra`, the callee-saved registers and `c->proc`, the process the hart works for. xv6 switches in two halves, process to scheduler and scheduler to process, each one call of `swtch`. The first half starts in `yield()`:

```c id="yield-up"
void
yield(void)
{
  struct proc *p = myproc();
  acquire(&p->lock);
  p->state = RUNNABLE;
  sched();
  release(&p->lock);
}
```

Full function: [`yield()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L500-L508).

`yield()` takes A's own lock, marks A `RUNNABLE` and calls `sched()`. `acquire()` begins with `push_off()`, which turns interrupts off on this hart and counts the locks the hart holds in `mycpu()->noff`.

```c id="sched-up"
void
sched(void)
{
  int intena;
  struct proc *p = myproc();

  if (!holding(&p->lock))
    panic("sched p->lock");
  if (mycpu()->noff != 1)
    panic("sched locks");
  if (p->state == RUNNING)
    panic("sched RUNNING");
  if (intr_get())
    panic("sched interruptible");

  intena = mycpu()->intena;
  swtch(&p->context, &mycpu()->context);
  mycpu()->intena = intena;
}
```

Full function: [`sched()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L479-L497).

`sched()` checks four conditions: A's lock is held, it is the only lock this hart holds, A is no longer `RUNNING`, and interrupts are off; [the invariants](#invariants) explain each. It keeps `mycpu()->intena`, which records whether interrupts were on before the outermost `push_off()`, in a local variable, because the flag describes A's code and must travel with A. Then `swtch(&p->context, &mycpu()->context)` stores 14 registers, `ra`, `sp` and `s0` to `s11`, into A's `struct context` and loads the same 14 from the hart's own context, where the scheduler left them. The final `ret` jumps to the loaded `ra`, just after the scheduler's own call to `swtch`, and the loaded `sp` points into the scheduler's stack. This is the first `swtch` of the slice. The [scheduler chapter](/xv6-scheduler-and-swtch#callee-saved) explains why 14 registers suffice.

The scheduler resumes in the middle of its scan:

```c id="scheduler-loop-up"
    int found = 0;
    for (p = proc; p < &proc[NPROC]; p++) {
      acquire(&p->lock);
      if (p->state == RUNNABLE) {
        // Switch to chosen process.  It is the process's job
        // to release its lock and then reacquire it
        // before jumping back to us.
        p->state = RUNNING;
        c->proc = p;
        swtch(&c->context, &p->context);

        // Don't re-enable interrupts on release.
        mycpu()->intena = 0;

        // Process is done running for now.
        // It should have changed its p->state before coming back.
        c->proc = 0;
        found = 1;
      }
      release(&p->lock);
    }
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L444-L464).

Here `p` still points at A. The scheduler [clears `intena`](/xv6-scheduler-and-swtch#intena-reset) so that its own `release()` leaves interrupts off, sets `c->proc` to zero and releases `p->lock`: the lock A took in `yield()` is released by a different kernel thread. The scan takes C's lock in slot 2, sees `SLEEPING` and releases it. Slot 3 holds B, which is `RUNNABLE`, so the scheduler marks B `RUNNING`, records it in `c->proc` and calls `swtch(&c->context, &p->context)` with B's lock held. This second `swtch` saves the scheduler's registers and loads B's, which puts the hart on B's kernel stack, inside B's `sched()`.

A's lock was taken by A and released by the scheduler; B's lock was taken by the scheduler and will be released by B. Figure 2 shows the lock each of the four switches carries. Every switch goes through the scheduler, and [Problem 3](#problems) asks why. The site's tour of [swtch and the lock handoff](https://xv6.jyotiprakash.org/tours/13-swtch-and-the-lock-handoff.html) steps through the same code.

![A vertical chain of five stacks: A's kernel stack, the scheduler stack, B's kernel stack, the scheduler stack and A's kernel stack again, joined by arrows for swtch 1 to swtch 4. Beside each arrow is the lock it carries. swtch 1: A's lock, taken by yield() in A, released by the scheduler. swtch 2: B's lock, taken by the scheduler, released by yield() in B. swtch 3: B's lock, taken by sleep() in B, released by the scheduler. swtch 4: A's lock, taken by the scheduler, released by yield() in A.](figures/four-switches.svg)

*Figure 2. The four `swtch` calls of the slice. Each process lock is acquired on one side of a switch and released on the other.*

<Quiz id="q2" />

## B runs, sleeps, and hands the hart back {#b-blocks}

The second `swtch` lands in B's `sched()`, which restores `mycpu()->intena` from its local variable and returns to `yield()`, which releases B's lock. Back in B's `usertrap()`, `prepare_return()` turns interrupts off, points `stvec` back at `uservec`, fills the trapframe's `kernel_` fields for B's next trap, clears SPP and sets SPIE in `sstatus`, and copies B's saved user pc into `sepc`. `usertrap()` returns the `satp` value of B's user page table to the address `jalr` left when B last entered the kernel, `userret`, which installs that page table, restores the 31 user registers and executes `sret`. B carries on where its own earlier timer interrupt stopped it.

Now B calls `read()` on the console before anything has been typed, as a waiting shell does. The `ecall` traps with `scause` = 8 and enters the kernel through `uservec` and `usertrap()`, which adds 4 to the saved pc, turns interrupts on and calls `syscall()`. The call reaches `consoleread()`, which finds the input buffer empty:

```c id="consoleread-wait-up"
    while (cons.r == cons.w) {
      if (killed(myproc())) {
        release(&cons.lock);
        return -1;
      }
      sleep_prepare(&cons.r);
      release(&cons.lock);
      sleep();
      acquire(&cons.lock);
    }
```

Source: [`kernel/console.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L99-L108).

[`sleep_prepare()`](/xv6-sleep-and-wakeup#sleep-prepare) records `&cons.r` as B's channel, the console lock is released, and `sleep()` takes `p->lock`, marks B `SLEEPING` and calls `sched()`. Interrupts were on during the system call, so the `acquire()` in `sleep()` recorded 1 in `intena`, and `sched()` keeps that value; when B someday returns, the `release()` in `sleep()` turns interrupts back on. The third `swtch` moves the hart from B's kernel stack to the scheduler's.

The scheduler resumes after the `swtch` it made for slot 3 and releases B's lock. No later slot holds a `RUNNABLE` process. Because it ran a process during this pass, it skips `wfi`, starts a new pass with `intr_on(); intr_off();` and scans again from slot 0. `init` is asleep, and A in slot 1 is `RUNNABLE`. The fourth `swtch` puts the hart inside A's `sched()`, and A leaves the way B did: `sched()` restores A's `intena` (0, since A entered through a trap), `yield()` releases A's lock, `prepare_return()` and `userret` run, and `sret` drops to user mode at the pc saved in A's trapframe. An interrupt leaves that pc unchanged, so A now executes the instruction the timer kept from running.

<Quiz id="q3" />

## The state at every step {#state-table}

The first table lists the slice in 16 steps with the privilege level ("Mode") at each one. The second follows the page table in `satp` and the stack in `sp` through the same steps. An arrow inside a cell means the value changes during that step.

| Step | What happens | Mode |
|---|---|---|
| 1 | A runs user code | U |
| 2 | timer trap, uservec | U→S |
| 3 | usertrap, clockintr | S |
| 4 | yield, sched | S |
| 5 | first swtch | S |
| 6 | scheduler picks B | S |
| 7 | second swtch | S |
| 8 | B: yield returns, prepare_return | S |
| 9 | B: userret, sret | S→U |
| 10 | B: ecall, uservec | U→S |
| 11 | B: consoleread, sleep, sched | S |
| 12 | third swtch | S |
| 13 | scheduler picks A | S |
| 14 | fourth swtch | S |
| 15 | A: yield returns, prepare_return | S |
| 16 | A: userret, sret | S→U |

| Step | satp | sp |
|---|---|---|
| 1 | A user | A user |
| 2 | A user → kernel | A user → A kernel |
| 3 | kernel | A kernel |
| 4 | kernel | A kernel |
| 5 | kernel | A kernel → sched |
| 6 | kernel | sched |
| 7 | kernel | sched → B kernel |
| 8 | kernel | B kernel |
| 9 | kernel → B user | B kernel → B user |
| 10 | B user → kernel | B user → B kernel |
| 11 | kernel | B kernel |
| 12 | kernel | B kernel → sched |
| 13 | kernel | sched |
| 14 | kernel | sched → A kernel |
| 15 | kernel | A kernel |
| 16 | kernel → A user | A kernel → A user |

The hart's `c->proc` is A through step 5, B from step 6 through step 12, and A again from step 13. The scheduler clears `c->proc` as soon as each `swtch` returns to it, so steps 6 and 13 start with no process at all and set it only when the scheduler picks one. Counting down the columns: the privilege level changes 4 times (steps 2, 9, 10 and 16), `satp` is written 4 times (by `uservec` and `userret`, two of each), and `swtch` runs 4 times without touching either. Every row in supervisor mode away from the trampoline says "kernel": one kernel page table serves whichever process the hart is working for.

### Watching the switches on a real kernel {#real-log}

A small patch makes the kernel report the slice as it happens. It adds three `printk` calls: in `usertrap()` before `yield()`, in `usertrap()` after `yield()` returns, and in `scheduler()` just before it switches to a process. They fire only for processes named `slice` and stop after eleven lines.

<details><summary>The patch</summary>

```diff id="slice-diff"
--- a/kernel/defs.h
+++ b/kernel/defs.h
@@ -144,6 +144,7 @@
 void            trapinithart(void);
 extern struct spinlock tickslock;
 void            prepare_return(void);
+int             slicetrace(struct proc *);
 
 // uart.c
 void            uartinit(void);
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -450,6 +450,8 @@
         // before jumping back to us.
         p->state = RUNNING;
         c->proc = p;
+        if (slicetrace(p))
+          printk("[%d] scheduler: pick pid %d\n", ticks, p->pid);
         swtch(&c->context, &p->context);
 
         // Don't re-enable interrupts on release.
--- a/kernel/trap.c
+++ b/kernel/trap.c
@@ -29,6 +29,17 @@
   w_stvec((uint64)kernelvec);
 }
 
+int slicelog = 11; // log lines left for processes named "slice"
+
+int
+slicetrace(struct proc *p)
+{
+  if (slicelog <= 0 || strncmp(p->name, "slice", 5) != 0)
+    return 0;
+  slicelog--;
+  return 1;
+}
+
 //
 // handle an interrupt, exception, or system call from user space.
 // called from, and returns to, trampoline.S
@@ -82,8 +93,13 @@
     kexit(-1);
 
   // give up the CPU if this is a timer interrupt.
-  if (which_dev == 2)
+  if (which_dev == 2) {
+    if (slicetrace(p))
+      printk("[%d] pid %d: timer interrupt in user mode, yield()\n", ticks, p->pid);
     yield();
+    if (slicetrace(p))
+      printk("[%d] pid %d: back from yield(), return to user\n", ticks, p->pid);
+  }
 
   prepare_return();
 
```

</details>

The test program forks, and then parent and child each count to 300 million in user mode, which takes many timer ticks and makes no system call on the way:

```c title="slice.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int pid = fork();
  for (volatile int i = 0; i < 300000000; i++)
    ;
  if (pid > 0)
    wait(0);
  exit(0);
}
```

> [!REALRUN] On a real machine
> The patched kernel under QEMU with one hart, with `slice` added to the file system. The number in brackets is `ticks` when the line was printed, and it depends on how long the boot took:
>
> ```text id="slice-out"
> $ slice
> [2] pid 3: timer interrupt in user mode, yield()
> [2] scheduler: pick pid 4
> [3] pid 4: timer interrupt in user mode, yield()
> [3] scheduler: pick pid 3
> [3] pid 3: back from yield(), return to user
> [4] pid 3: timer interrupt in user mode, yield()
> [4] scheduler: pick pid 4
> [4] pid 4: back from yield(), return to user
> [5] pid 4: timer interrupt in user mode, yield()
> [5] scheduler: pick pid 3
> [5] pid 3: back from yield(), return to user
> ```
>
> The parent is pid 3 and the child pid 4. An ordinary switch prints three lines with the same tick: a timer interrupt in user mode, the scheduler's choice, and the chosen process coming back from `yield()`. The first switch prints only two, because the child had never run: a new process starts in `forkret()`, which returns to user mode without passing through `usertrap()`. The pids alternate because the scheduler resumes its scan after the slot it just ran, and only these two processes are runnable. A tick that found a process inside a system call would go through `kerneltrap()`, which also yields but which the patch leaves alone, so it would print only the scheduler's line.

## T7: a trap taken inside the kernel {#t7}

In the slice every interrupt found the hart in user mode. When one arrives while the hart runs kernel code, `stvec` points at `kernelvec`, which `usertrap()` installed on entry, and the trap takes a simpler path, transition T7. The hardware acts as before, except that SPP becomes 1. The kernel page table is already in `satp` and `sp` already points into a valid kernel stack, so no trapframe and no `sscratch` swap are needed.

A is inside `read()` on a file, and `readi()` is copying bytes from a cached disk block out to A's buffer. Interrupts are on, because `usertrap()` enabled them for the system call and `readi()` holds only sleep-locks. A key is pressed, and the UART raises an interrupt.

1. The hardware puts the address of the interrupted kernel instruction in `sepc`, sets SPP to 1, clears SIE and jumps to `kernelvec`. Mode, `satp` and `sp` are unchanged: supervisor mode, the kernel page table, A's kernel stack.
2. `kernelvec` moves `sp` down by 256 bytes, stores `ra`, `gp` and the `t` and `a` registers in that space, and calls `kerneltrap()`. The callee-saved registers need no saving, since `kerneltrap()` is a C function and preserves them itself.
3. `kerneltrap()` copies `sepc` and `sstatus` into local variables and calls `devintr()`, which claims the interrupt from the PLIC and runs the UART's handler.
4. `kerneltrap()` writes `sepc` and `sstatus` back and returns. `kernelvec` reloads the registers, moves `sp` back up and executes `sret`. SPP is 1, so the hart stays in supervisor mode and resumes the copy in `readi()`.

```c id="kerneltrap-up"
void
kerneltrap()
{
  int which_dev = 0;
  uint64 sepc = r_sepc();
  uint64 sstatus = r_sstatus();
  uint64 scause = r_scause();
  // ...
  // give up the CPU if this is a timer interrupt.
  if (which_dev == 2 && myproc() != 0)
    yield();

  // the yield() may have caused some traps to occur,
  // so restore trap registers for use by kernelvec.S's sepc instruction.
  w_sepc(sepc);
  w_sstatus(sstatus);
}
```

Full function: [`kerneltrap()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L136-L164).

Had the interrupt been the timer, `kerneltrap()` would have called `yield()`, a T6 inside a T7. A's kernel stack then holds the system call's frames, the 256 bytes of `kernelvec`, `kerneltrap()`, `yield()` and `sched()`, and the copy continues only when the scheduler picks A again, possibly on another hart. That is why `kerneltrap()` saves `sepc` and `sstatus` before anything else: while A is switched out, other traps on this hart overwrite both. It is also why `kernelvec` neither saves nor restores `tp`. In the kernel `tp` holds the hart's number, and after a move to another hart it must keep the new one.

The second place a kernel trap can land is [the scheduler's stack](/xv6-device-interrupts-and-kerneltrap#scheduler-window). At the top of every pass the scheduler turns interrupts on and straight off again, and an interrupt pending at that moment is taken there, with `kernelvec`'s frame on the hart's slice of `stack0`. Because `c->proc` is zero, `myproc()` returns 0 and `kerneltrap()` does not yield; there is no process to switch away from. Such an interrupt usually wakes a process, the reader of a finished disk block for example, and the next scan finds it `RUNNABLE`. Figure 3 shows both landing sites.

![Two columns. On the left, A's kernel stack, growing downwards: the frames of usertrap, syscall, sys_read and fileread, readi and copyout, then a 256-byte kernelvec frame and kerneltrap; a dashed box below them holds yield and sched, present only for a timer tick. On the right, the scheduler stack, the hart's slice of stack0: the frames of main and scheduler, then a 256-byte kernelvec frame and kerneltrap, with the note that myproc() is 0 there, so kerneltrap never yields. An arrow labelled interrupt points into each kernelvec frame.](figures/t7-two-stacks.svg)

*Figure 3. A kernel trap pushes its frame on whatever kernel stack is in use: a process's kernel stack, or the scheduler's stack in the brief window when the scheduler allows interrupts.*

Exceptions are the dangerous case. A load through a null pointer in kernel code also enters `kernelvec`, but `devintr()` returns 0, since the cause is no interrupt, and `kerneltrap()` prints `scause`, `sepc` and `stval` and panics. The kernel has no way to repair its own bad memory access, and the printed `sepc` is where debugging starts. The [interrupts chapter](/xv6-device-interrupts-and-kerneltrap#kernelvec) reads `kernelvec` and `devintr()` line by line, and the site's tour of [traps inside the kernel](https://xv6.jyotiprakash.org/tours/08-traps-inside-the-kernel.html) follows the same path.

<Quiz id="q4" />

## T8: boot, a return that never happened {#t8}

Every drop in privilege in the slice was a return from a trap. RISC-V has no instruction that simply enters a lower mode: `mret` and `sret` return to the mode recorded in MPP or SPP. Boot therefore pretends twice that a trap is ending, once to get from machine mode to supervisor mode and once to get the first process into user mode.

Each hart starts in machine mode. On QEMU's virt machine a small boot ROM at 0x1000 jumps to 0x80000000, where `_entry` gives each hart its own 4096-byte slice of `stack0` and calls `start()`:

```c id="start-mret-up"
void
start()
{
  // set M Previous Privilege mode to Supervisor, for mret.
  unsigned long x = r_mstatus();
  x &= ~MSTATUS_MPP_MASK;
  x |= MSTATUS_MPP_S;
  w_mstatus(x);

  // set M Exception Program Counter to main, for mret.
  // requires gcc -mcmodel=medany
  w_mepc((uint64)main);
  // ...
  // switch to supervisor mode and jump to main().
  asm volatile("mret");
}
```

Full function: [`start()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L14-L52).

`start()` writes into MPP the mode it wants to return to and into `mepc` the address, `main`. The elided lines write 0 to `satp`, delegate all traps to supervisor mode, open physical memory with PMP, enable the Sstc timer and store the hart number in `tp`, as the [boot chapter](/xv6-boot-entry-and-start#start-plan) shows. `mret` takes the pc from `mepc` and the privilege level from MPP, and the hart runs `main()` in supervisor mode. That is T8, the only entry into supervisor mode that is not a trap. Three more moves follow before the first user instruction, none of them one of the eight transitions:

1. **Paging turns on.** `main()` runs with `satp` = 0 until [`kvminithart()`](/xv6-main-and-the-other-harts#paging-on) writes the kernel page table into `satp` between two `sfence.vma` instructions. This is the only `satp` write outside the trampoline after `start()`; [move B](/xv6-stacks-page-tables-and-transitions#outside-moves) of the previous chapter explains why the next instruction fetch still works.
2. **`main()` becomes the scheduler.** `main()` ends by [calling `scheduler()`](/xv6-main-and-the-other-harts#becomes-scheduler), which never returns, and from this call on the hart's slice of `stack0` is its scheduler stack, as move C of the previous chapter described.
3. **The first process returns to user mode without having trapped.** `userinit()` made the first process with `allocproc()`, which sets `p->context.ra` to `forkret` and `p->context.sp` to the top of the slot's kernel stack, an empty stack. The scheduler's first `swtch` to it therefore lands at the start of `forkret()`:

```c id="forkret-up"
void
forkret(void)
{
  extern char userret[];
  static int first = 1;
  struct proc *p = myproc();

  // Still holding p->lock from scheduler.
  release(&p->lock);
  // ...
  // return to user space, mimicing usertrap()'s return.
  prepare_return();
  uint64 satp = MAKE_SATP(p->pagetable);
  uint64 trampoline_userret = TRAMPOLINE + (userret - trampoline);
  ((void (*)(uint64))trampoline_userret)(satp);
}
```

Full function: [`forkret()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L512-L543).

`forkret()` releases the lock the scheduler took. On the first call only, the elided lines initialise the file system, which sleeps on disk reads and so must run in a process, and load `/init` with `kexec()`. Then `forkret()` does what the end of `usertrap()` does, [with no trap to return from](/xv6-first-process#first-return): `prepare_return()` sets `stvec`, the trapframe's kernel fields, `sstatus`, and `sepc` from the entry point that `kexec()` stored, and the last line calls `userret` at its trampoline address with the user `satp`. The `sret` there is a return to user mode with no trap before it. Every child made by `kfork()` takes the same path on its first run, without the first-time work. Figure 4 draws the whole boot path, and the [first-process chapter](/xv6-first-process#init) follows `/init` to the shell.

![Eight boxes from top to bottom, each tagged with its privilege mode. Machine mode: _entry sets sp to the top of the hart's stack0 slice; start() sets MPP to S and mepc to main. An arrow labelled mret (T8) leads to supervisor mode: main() with satp 0 on the stack0 slice; kvminithart() writes the kernel page table into satp; scheduler() on the same stack, which is now the scheduler stack. A swtch arrow leads to forkret() on the first process's empty kernel stack, then prepare_return() and userret. An sret arrow leads to user mode, where /init runs. No arrow goes back up.](figures/boot-path.svg)

*Figure 4. Boot drops privilege twice, with `mret` and with `sret`, and neither drop is preceded by a trap.*

> [!DEEPER] Going deeper
> **The first interrupt a hart takes.** No code before the scheduler sets `sstatus.SIE`: `start()` only enables the timer and external interrupts in `sie`, `pop_off()` restores the `intena` that `push_off()` recorded, which is 0 throughout boot, and `forkret()` runs with interrupts off. On a one-hart machine, therefore, the first interrupt the kernel takes arrives in the scheduler's `intr_on(); intr_off();` window, as a T7 on the scheduler stack: the first process sleeps on a disk read before it can reach user mode. With several harts this is the usual case, but a hart that picks up a process before any interrupt reaches it takes its first one in user mode.
>
> **What mret does to the M-mode fields.** Besides the pc and the privilege level, `mret` copies MPIE into MIE, sets MPIE to 1, and sets MPP to the least-privileged supported mode, user mode on this machine, so that a second `mret` cannot return to supervisor mode by accident. The [RISC-V course](/riscv-trap-entry-and-return#xret) covers the rules for `mret` and `sret`.
>
> The site's tours [from power-on to main](https://xv6.jyotiprakash.org/tours/02-power-on-to-main.html) and [from the first process to the shell prompt](https://xv6.jyotiprakash.org/tours/04-first-process-to-shell-prompt.html) step through [start()](xv6:kernel/start.c#start), [main()](xv6:kernel/main.c#main) and [forkret()](xv6:kernel/proc.c#forkret).

<Quiz id="q5" />

## Where a suspended process's state lives {#where-state-lives}

Stop the slice at step 10, while B is in the kernel and A waits. Everything needed to resume A is in memory, spread over four places, each filled by different code.

| Where: what | Saved by | Restored by |
|---|---|---|
| **trapframe**: A's user registers `x1` to `x31` | uservec | userret |
| **trapframe, `epc` field**: A's user pc | usertrap | prepare_return, into sepc |
| **A's kernel stack**: the call chain `usertrap`, `yield`, `sched` | the compiled code of those functions | the same functions as they return |
| **`A->context`**: `ra`, `sp`, `s0` to `s11` in the kernel | first swtch | fourth swtch |
| **`struct proc`**: A's state, `RUNNABLE` | yield | the scheduler, which sets `RUNNING` |
| **`struct proc`**: A's user page table | kfork or kexec | usertrap, with MAKE_SATP |
| **`struct proc`**: A's kernel stack address | procinit at boot | prepare_return |

`usertrap()`'s frame on the kernel stack contains its saved return address, `userret`, and `sched()`'s frame holds the `intena` flag, unless the compiler kept it in a callee-saved register, in which case it sits in `A->context`. Either way it survives.

Several pieces of A's machine state are saved nowhere, because the kernel can rebuild them:

- the user `satp` value, which `usertrap()` computes from `p->pagetable` with `MAKE_SATP`;
- `stvec`, `sstatus` and `sepc`, which `prepare_return()` writes from constants and from `trapframe->epc`;
- `scause` and `stval`, which are consumed while the trap is handled;
- the kernel's `a0` to `a7` and `t0` to `t6`, which hold nothing `sched()` needs after its call to `swtch()`;
- `tp`, which holds the number of the hart.

The last item is deliberate. A may resume on a different hart, and `mycpu()` must then find that hart's `struct cpu`, so `swtch` leaves `tp` alone and it keeps the number of whichever hart runs A. On the way in from user mode, `uservec` loads `tp` from `kernel_hartid`, which `prepare_return()` filled on the hart that last returned A to user mode.

![Four boxes. struct proc for A holds state RUNNABLE, pagetable and sz, the trapframe pointer, kstack, and its lock, which is free. The trapframe page holds the user registers x1 to x31, epc (the user pc) and the kernel_ fields for the next trap. A->context holds ra, which points into sched(), sp, which points at A's kernel stack, and s0 to s11. A's kernel stack holds three frames from the top down: usertrap with its return address userret, yield, and sched with its intena flag. Arrows lead from the trapframe pointer to the trapframe page, from kstack to the kernel stack, and from the context's sp to the kernel stack.](figures/where-state-lives.svg)

*Figure 5. Where A's state lives while B runs. Each box is filled by different code: `uservec`, the compiled C functions, `swtch`, and `yield()`.*

<Quiz id="q6" />

## The invariants {#invariants}

The trace works because a handful of rules hold at every step. Each is enforced by a panic or by the order of a few lines, and each protects against a specific failure.

1. **Interrupts are off while a process lock is held, and across `swtch`.** `acquire()` turns them off, and `sched()` panics with `sched interruptible` if they are on. The danger is the lock. `sched()` holds `p->lock`, and a timer interrupt arriving then would run `kerneltrap()`. On hart 0 its `clockintr()` calls `wakeup()`, which acquires every process's lock in turn, and on any hart it then calls `yield()`, which acquires `p->lock` directly. This hart already holds that lock, so `acquire()` panics. The [lab](#lab) makes it happen.
2. **Exactly one lock, `p->lock`, is held across `swtch`.** `sched()` checks `noff` and panics with `sched locks` otherwise. A process switched out while holding another lock keeps it while it is off the hart, and the next thread on this hart to want that lock spins with interrupts off; on one hart nothing could ever release it.
3. **`p->lock` is held from the state change until the other side of `swtch`, and the other side releases it.** If `yield()` released A's lock before `swtch` had saved A's registers, the scheduler on another hart could pick A, load a context that is not yet saved, and run on the kernel stack this hart is still using. `sched()` also panics with `sched RUNNING` if the state was not changed first.
4. **The trampoline is at the same virtual address in every page table.** `TRAMPOLINE`, the top page below `MAXVA`, is mapped in the kernel page table and in every user page table, and `TRAPFRAME` is at the same address in every user page table. The instruction after `csrw satp` is fetched through the new page table, so it must find the same code there.
5. **`sepc` is saved before another trap can happen.** Every trap overwrites `sepc`. `usertrap()` copies it to the trapframe before it turns interrupts on for a system call and before `yield()` lets other code run, and `kerneltrap()` keeps it in a local variable.
6. **`stvec` matches the mode.** In the kernel it points at `kernelvec`, in user mode at `uservec`. Trap entry clears SIE, so the instructions before `usertrap()` sets `kernelvec` cannot be interrupted, and `prepare_return()` turns interrupts off before it sets `uservec` and leaves them off until `sret`.
7. **The scheduler runs on its own stack, with no current process.** A process's kernel stack belongs to that process: once the process exits its slot can be reused, and when nothing is runnable there is no process stack to stand on. The scheduler uses its hart's slice of `stack0`, and with `c->proc` zero, an interrupt taken in its window never tries to switch away from it.

Figure 6 collects the rules with the code that enforces each one. When xv6 crashes or hangs after a change to the trap or switch path, first ask which of these rules the change broke.

![A checklist table with seven rows and three columns: the rule, the code that enforces it, and what goes wrong without it. Interrupts off while p->lock is held: push_off and the "sched interruptible" check; otherwise the handler takes p->lock again. Only p->lock held across swtch: the "sched locks" check; otherwise a thread spins on that lock forever. p->lock crosses swtch: yield, the scheduler and the "sched RUNNING" check; otherwise two harts run A on one stack. Trampoline at one address everywhere: kvmmake and proc_pagetable; otherwise the fetch after csrw satp faults. sepc saved before the next trap: usertrap and kerneltrap; otherwise the return goes to a wrong address. stvec matches the mode: usertrap and prepare_return; otherwise a kernel trap enters uservec. Scheduler on its own stack: the stack0 slice and the myproc check; otherwise it stands on a stack that can be reused.](figures/invariants.svg)

*Figure 6. The seven rules of the time slice and the code that enforces them.*

The site's concept page on [why the scheduler holds p->lock across swtch](xv6:concept/race-condition) starts from the third rule.

<Quiz id="q7" />

## Misconceptions about privilege {#misconceptions}

**"The hardware switches page tables on a trap."** It changes the privilege level, the pc and a few fields of the trap CSRs, and leaves `satp` alone. The first instructions of `uservec` run in supervisor mode under the user page table, which is why the trampoline must be mapped there.

**"`swtch` changes the privilege level."** `swtch` is an ordinary function called in supervisor mode, and its `ret` returns in supervisor mode. It touches no CSR. Privilege goes up only on a trap and comes down only with `sret`, or `mret` at boot.

**"Every process has its own kernel page table."** In xv6 one kernel page table serves all processes and all harts. Each process has its own user page table and its own kernel stack, which is mapped at `KSTACK(slot)` in the shared kernel page table.

**"The trapframe is on the kernel stack."** It is a separate page per process, mapped at `TRAPFRAME` in the user page table without the user bit. `uservec` needs it because at trap entry no trustworthy stack exists: the user `sp` cannot be trusted, and the kernel `sp` is still in the trapframe.

**"A context switch saves all 32 registers."** `swtch` saves 14. The user's 31 registers were saved in the trapframe on the way into the kernel, and the kernel's caller-saved registers hold nothing that is needed after the call.

**"SPP tells the kernel which mode it is in."** SPP records the mode the hart came from at the last trap into supervisor mode. No supervisor CSR reports the current mode; xv6 knows it is in supervisor mode because it is running kernel code.

**"A timer interrupt means another process runs next."** If A is the only `RUNNABLE` process, the hart still goes from A to the scheduler and back to A: two `swtch` calls and no change of process.

**"The scheduler is a process."** It has no `struct proc`, no user memory and no pid. It is one kernel thread per hart, made from the code `main()` was running at boot, and while it runs `myproc()` returns 0.

<Quiz id="q8" />

## Practice problems {#problems}

**Problem 1.** For the slice in the table, count the changes of privilege level from step 1 until B is `SLEEPING`, and the writes to `satp` over all 16 steps.

> [!SOLUTION] Show solution
>
> 1. Privilege changes happen only at trap entry and at `sret`. Up to the moment B is `SLEEPING` (step 11) there are three: the timer trap at step 2, B's `sret` at step 9, and B's `ecall` at step 10.
> 2. The first two `swtch` calls fall in this range and change nothing about privilege.
> 3. `satp` is written only in the trampoline, by `uservec` at steps 2 and 10 and by `userret` at steps 9 and 16. That is
>
>    $$
>    2 + 2 = 4
>    $$
>
>    writes, one per crossing of the boundary between user and kernel.

**Problem 2.** Suppose `sched()` lost its interrupt check and some path reached it with interrupts on. Construct a run that goes wrong. Hint: follow the timer interrupt into `kerneltrap()`. Which lock does the handler need, and who already holds it?

> [!SOLUTION] Show solution
>
> 1. A process calls `sched()` holding `p->lock`, with interrupts on.
> 2. Before `swtch`, the timer fires. The hart is in supervisor mode, so the trap goes through `kernelvec` to `kerneltrap()`, on the process's kernel stack.
> 3. `devintr()` calls `clockintr()`. On hart 0 that calls `wakeup(&ticks)`, which acquires every process's lock in turn, this process's included. On other harts `kerneltrap()` goes on to `yield()`, which acquires `p->lock` directly.
> 4. Either way `acquire()` finds the lock held by this hart and panics with "acquire". The register state at the moment of the interrupt is no problem: `kernelvec` only needs a valid `sp`, and `sp` is valid before and after every instruction in `swtch`.

**Problem 3.** Why does xv6 switch from A to the scheduler and then to B, instead of letting `yield()` in A switch straight to B?

> [!SOLUTION] Show solution
>
> 1. A direct switch would have A's `yield()` search the table for B while holding A's lock, so it would acquire B's lock with A's lock held.
> 2. On two harts, A could be yielding on one and D on the other. A holds its lock and wants D's; D holds its lock and wants A's. Neither can proceed: a deadlock caused by taking two process locks in no fixed order.
> 3. In xv6 a yielding process holds only its own lock, and the scheduler holds one process lock at a time, so this cycle cannot form.
> 4. The scheduler also gives the hart somewhere to run when nothing is runnable, a case a direct switch has no answer for.
> 5. [The scheduler chapter](/xv6-scheduler-and-swtch#why-scheduler) gives both reasons, with a third: the release of the old process's lock.

**Problem 4.** Suppose `usertrap()` called `intr_on()` right after pointing `stvec` at `kernelvec`, before copying `sepc` into the trapframe, and a timer interrupt arrived at once. Where does the process go when it returns to user mode?

> [!SOLUTION] Show solution
>
> 1. The interrupt is taken in supervisor mode, so the hardware writes into `sepc` the address of the interrupted instruction inside `usertrap()`, a kernel address. The user pc that was in `sepc` is lost.
> 2. `kerneltrap()` saves and restores `sepc`, but the value it restores is the kernel address it found.
> 3. `usertrap()` then copies that kernel address into `p->trapframe->epc`, and `prepare_return()` puts it back into `sepc`.
> 4. `sret` jumps to the kernel address in user mode. The user page table has no mapping there, so the fetch causes an instruction page fault, `scause` = 12. `usertrap()` treats only 13 and 15 as page faults it may repair, so it prints "unexpected scause" and kills the process.

## Lab: turn interrupts on inside sched() {#lab}

This lab breaks the first rule on purpose and reads the result. It runs on your checkout of the series' commit.

**Read.** Read `sched()` above and the start of `acquire()`:

```c id="acquire-start-up"
void
acquire(struct spinlock *lk)
{
  push_off(); // disable interrupts to avoid deadlock.
  if (holding(lk))
    panic("acquire");
```

Source: [`kernel/spinlock.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/spinlock.c#L21-L26).

**Change.** Replace the interrupt check in `sched()` with code that turns interrupts on and waits for the next timer tick, so that an interrupt is certain to arrive inside the window:

```diff id="intr-on-diff"
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -488,8 +488,10 @@
     panic("sched locks");
   if (p->state == RUNNING)
     panic("sched RUNNING");
-  if (intr_get())
-    panic("sched interruptible");
+  intr_on(); // break the rule, then wait for the next timer interrupt
+  uint t0 = ticks;
+  while (__atomic_load_n(&ticks, __ATOMIC_RELAXED) == t0)
+    ;
 
   intena = mycpu()->intena;
   swtch(&p->context, &mycpu()->context);
```

**Run.** Build and boot with one hart, `make qemu CPUS=1`, and [quit QEMU](/riscv-toolchain-and-qemu-setup#quitting) when you have seen the result.

**Observe.** The kernel never reaches the shell:

```text id="intr-on-out"
panic: acquire
```

**Check.** The first call to `sched()` comes early in boot, when the first process, still in `forkret()`, sleeps on a disk read. While it waits in the patched loop with `p->lock` held and interrupts on, an interrupt arrives from the disk or the timer, and `kerneltrap()` runs on the process's kernel stack. Both handlers call `wakeup()`, `virtio_disk_intr()` for the finished block and `clockintr()` for `ticks`. `wakeup()` acquires the lock of every slot in turn, reaches the interrupted process, and `acquire()` finds a lock this hart already holds. A handler that got as far as `yield()` would fail the same way. Figure 7 follows the timer's path.

![A vertical chain of boxes. First, in the process's code, sched() holds p->lock and turns interrupts on. A timer interrupt leads into the handler: kernelvec and kerneltrap(), then devintr() and clockintr(), then wakeup(&ticks), which calls acquire() on every slot, then acquire(&p->lock), which finds that this hart already holds the lock, and finally panic: acquire. A dashed branch from kerneltrap() leads to a box saying that yield() would acquire the lock too.](figures/broken-rule.svg)

*Figure 7. Why turning interrupts on inside `sched()` panics: the interrupt handler needs the lock that the interrupted code holds.*

Undo the change with `git checkout kernel/proc.c`. The lock that this lab took twice is the subject of the [next chapter](/xv6-spinlocks), which reads `acquire()`, `release()`, `push_off()` and `pop_off()` in full and shows how `noff` and `intena`, which `sched()` relied on throughout this chapter, are kept.
