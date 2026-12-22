---
title: "The Scheduler and swtch: How a Hart Changes Processes"
slug: "xv6-scheduler-and-swtch"
date: "2026-12-22"
updated: "2026-12-22"
description: "Every hart in xv6 runs its own scheduler loop, and every switch from one process to another passes through it. This chapter reads scheduler(), swtch, sched() and yield() line by line, shows why 14 saved registers are enough, and follows a process lock that one thread acquires and another releases."
tags: [xv6, risc-v, scheduler, context-switch, swtch, spinlocks, round-robin, kernel]
series: "xv6"
series_order: 17
teaches: [xv6-scheduler-loop, xv6-struct-context, xv6-swtch-s, xv6-callee-saved-only, xv6-sched-checks, xv6-yield, xv6-lock-across-swtch, xv6-scheduler-intena-reset]
mentions: [round-robin, preemptive-vs-nonpreemptive, context-switch-steps, dispatch-latency, riscv-lp64-calling-convention, wfi-and-mstatus-tw, multiprocessor-scheduling]
prerequisites: [xv6-first-process, priority-and-round-robin-scheduling, process-states-pcb-and-context-switch]
merged_from: []
---

A user program that loops forever never makes a system call. Under cooperative scheduling, where a process keeps the processor until it gives it up, such a program would freeze its hart. xv6 schedules [preemptively](/priority-and-round-robin-scheduling#preemptive-priority): the timer interrupts the loop about ten times a second, and the trap handler gives the hart to another process. The policy is [round robin](/priority-and-round-robin-scheduling#round-robin). The mechanism is the [context switch](/process-states-pcb-and-context-switch#context-switch-steps), which saves the registers of the thread that stops and loads those of the thread that starts.

In xv6 the mechanism fits in four short pieces of code: `scheduler()`, the loop every hart runs forever; `swtch`, 29 instructions of assembly that change which kernel thread a hart runs; `sched()`, which checks a set of rules before a process gives up the hart; and `yield()`, its simplest caller. The subtle part is the locking: a process's lock is acquired by one thread and released by another, on the far side of the switch.

**Prerequisites:** [the first process](/xv6-first-process), for `userinit()` and for `forkret()`, which takes a new process to user mode; [giving up the hart on a timer tick](/xv6-usertrap-and-return#yield); and the OS series' [process states and the context switch](/process-states-pcb-and-context-switch#pcb).

## One scheduler loop per hart {#scheduler-loop}

When boot is finished, `main()` on each hart [calls `scheduler()`](/xv6-main-and-the-other-harts#becomes-scheduler), which never returns. From then on, the hart's slice of the boot stack `stack0`, 4096 bytes, is the scheduler's stack. Every hart runs the same loop over the same process table. There is no queue of ready processes and no priority. The function begins like this:

```c id="scheduler-head-up"
void
scheduler(void)
{
  struct proc *p;
  struct cpu *c = mycpu();

  c->proc = 0;
  for (;;) {
    // The most recent process to run may have had interrupts
    // turned off; enable them to avoid a deadlock if all
    // processes are waiting. Then turn them back off
    // to avoid a possible race between an interrupt
    // and wfi.
    intr_on();
    intr_off();
```

The start of `scheduler()` in [kernel/proc.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L428-L442).

`c` is this hart's `struct cpu`, and `c->proc` records the process the hart is running. `myproc()` reads it, so a zero there means that the scheduler itself is running and no process is current. The two lines `intr_on(); intr_off();` get a [section of their own](#interrupt-window). Then comes the scan:

```c id="scheduler-scan-up"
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

The scan inside `scheduler()`, in [kernel/proc.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L444-L464).

The scheduler visits all 64 slots of `proc[]` in order, taking each slot's lock to read `state`. When a slot is `RUNNABLE`, it marks it `RUNNING`, records it in `c->proc` and calls `swtch(&c->context, &p->context)`, which stores the scheduler's registers in the hart's `struct cpu` and loads the registers the process saved when it last stopped. From then on the hart runs the process's kernel code on the process's kernel stack.

This call to `swtch` returns only when the process gives the hart back by switching to `c->context`. Then `p` still points to the process that just stopped, which has set its own state to `RUNNABLE`, `SLEEPING` or `ZOMBIE` and, as the comment says, holds `p->lock` again. The scheduler clears `intena` (the [intena section](#intena-reset) explains why), sets `c->proc` to zero, notes that it found work, releases the lock and continues with the next slot. Figure 1 draws the whole loop.

![A flowchart of the scheduler loop. At the top, intr_on() then intr_off(). Then: take the next slot p, acquire its lock, and test whether it is RUNNABLE. If yes, set it RUNNING, set c->proc to p, swtch to the process, and on the way back set intena to 0, c->proc to 0 and found to 1. Either way, release p->lock. If this was not the last slot, go back to the next slot. After the last slot, if found is 0 execute wfi; then go back to the top.](figures/scheduler-loop.svg)

*Figure 1. One hart's scheduler loop. Interrupts are taken only in the window at the top.*

With several harts, every hart runs this loop over the same table at the same time. Two harts can reach the same `RUNNABLE` slot, but only one holds its lock at a time; the first marks the process `RUNNING`, and the second sees that and moves on. A process can therefore run on a different hart at each turn. This is the simplest form of [multiprocessor scheduling](/scheduling-with-io-and-multiple-cpus#multiprocessor): one shared table and no affinity. [Multicore xv6](/xv6-multicore#harts) looks at the harts side by side.

## Turns in slot order {#slot-order}

Because the scan carries on from the slot after the process that just ran, runnable processes take [turns in slot order](xv6:concept/round-robin). Each turn lasts until the process gives up the hart. For a process that computes and never sleeps, that happens at its next timer interrupt, about a tenth of a second later under QEMU.

Take a table in which slot 0 holds `init` and slot 1 the shell, both `SLEEPING`, and slots 2, 3 and 4 hold three programs A, B and C that never sleep. On one hart the scheduler runs A, B and C, finds nothing in the slots after C, starts a new pass at slot 0 and runs A, B and C again. Now suppose a key press wakes the shell while B is running. Slot 1 is behind the scan, so the first pass still ends with C. The next pass starts at slot 0 and reaches the shell before A, as Figure 2 shows. A process woken behind the scan waits for the rest of the pass; one woken ahead of it runs in the same pass.

![Top: five slots of the process table: init and sh SLEEPING in slots 0 and 1, A, B and C RUNNABLE in slots 2, 3 and 4. Middle: without wakeups, pass 1 runs A, B, C and pass 2 runs A, B, C again. Bottom: the shell wakes while B runs; pass 1 still ends with C, and pass 2 starts at slot 0 with the shell, then A and B.](figures/round-robin.svg)

*Figure 2. Turns follow the slots. A process woken behind the scan runs early in the next pass.*

The shares are less even than one tick each. The scheduler does not restart the timer when it switches, so a process that starts in the middle of a tick interval keeps the hart only until the next tick, and a process that sleeps early gives the rest of its interval to whoever runs next. xv6 keeps no record of the processor time each process has used. The policy is independent of the mechanism: picking by priority or by [lottery](/mlfq-hrrn-and-proportional-share#lottery) would change only the choice of `p`, and `swtch` would stay as it is.

**Problem.** On one hart, slots 2, 3 and 5 hold A, B and D, which never sleep, and slot 4 holds E, which is asleep. The scheduler has just switched to B when E is woken, and from then on E never sleeps either. In what order do the next five turns go?

> [!SOLUTION] Show solution
>
> 1. B is in slot 3. When its turn ends, the scan continues at slot 4, where E is now `RUNNABLE`, so E runs next.
> 2. The scan then reaches slot 5 and runs D. The slots after 5 are empty, so the pass ends with `found` set and a new pass starts at slot 0.
> 3. The new pass skips slots 0 and 1 and runs A, then B.
> 4. The next five turns are therefore E, D, A, B and E again. Because slot 4 was ahead of the scan, E did not have to wait for a new pass.

<Quiz id="q1" />

## Interrupts on, then off again {#interrupt-window}

The scheduler runs with interrupts off almost all the time: `main()` calls it that way, every `swtch` returns into it with a process lock held, and the reset of `intena` keeps the following `release()` from turning them on.

Now suppose every process is asleep, waiting for the disk or the keyboard. Only an interrupt can wake one of them. Without the window, the scheduler would loop forever: the scan finds nothing, `wfi` returns at once because the interrupt is pending, and the scan runs again with interrupts still off. `intr_on()` lets the pending interrupt in. The handler runs on the scheduler's stack, and `kerneltrap()` does not try to yield, because `myproc()` returns zero here ([traps that land on the scheduler stack](/xv6-device-interrupts-and-kerneltrap#scheduler-window)).

The second line turns them off again before the scan because of the way the loop ends:

```c id="scheduler-wfi-up"
    if (found == 0) {
      // nothing to run; stop running on this core until an interrupt.
      asm volatile("wfi");
    }
  }
}
```

The end of the loop, in [kernel/proc.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L465-L470).

`wfi` stops the hart until an interrupt is pending ([wfi](/riscv-privilege-levels#wfi)). If interrupts were on during the scan, a disk interrupt could arrive just after the scan had passed the slot of the process waiting for that disk. The handler would make the process `RUNNABLE`, the scan would end with `found` still zero, and `wfi` would idle the hart until a later interrupt, perhaps a tick later, adding to the process's [dispatch latency](/process-states-pcb-and-context-switch#dispatch-latency). With interrupts off during the scan, the interrupt stays pending instead. The RISC-V privileged specification requires `wfi` to resume when an interrupt that is enabled in `sie` is pending, even while the global `SIE` bit in `sstatus` is clear. So `wfi` falls straight through, the loop comes round, and the window takes the interrupt before the next scan.

<details><summary>Full function</summary>

```c id="scheduler-full-up"
void
scheduler(void)
{
  struct proc *p;
  struct cpu *c = mycpu();

  c->proc = 0;
  for (;;) {
    // The most recent process to run may have had interrupts
    // turned off; enable them to avoid a deadlock if all
    // processes are waiting. Then turn them back off
    // to avoid a possible race between an interrupt
    // and wfi.
    intr_on();
    intr_off();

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
    if (found == 0) {
      // nothing to run; stop running on this core until an interrupt.
      asm volatile("wfi");
    }
  }
}
```

Full function: [`scheduler()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L428-L470).

</details>

The site's [scheduler()](xv6:kernel/proc.c#scheduler) page annotates the loop line by line, and its tour [one scheduler per hart](https://xv6.jyotiprakash.org/tours/12-one-scheduler-per-hart.html) runs it on several harts at once.

> [!DEEPER] Going deeper
> The scan costs a visit to every slot even when only one process exists, and every hart's scan takes every slot's lock in turn. With a table of a few dozen slots this is cheap. Kernels with thousands of processes keep a run queue per hart and pick from it in constant or logarithmic time; Linux's fair scheduling class keeps each CPU's runnable tasks in a red-black tree: CFS ordered it by weighted virtual runtime, and EEVDF, which replaced it in late 2023, picks the eligible task with the earliest virtual deadline. Machine mode can forbid long waits in supervisor mode: when the TW bit of `mstatus` is set, a supervisor-mode `wfi` that does not complete within an implementation-specific time raises an illegal-instruction exception. xv6's `start()` changes only the MPP field of `mstatus`, so the bit stays as the machine reset it.

<Quiz id="q2" />

## struct context: what a switch saves {#struct-context}

A kernel thread stopped inside `swtch` needs little to be resumed. Its call chain is on its own kernel stack, its user registers are in its trapframe, and its state is in `struct proc`. What is missing is its registers at the moment it stopped, or rather the ones that matter:

```c id="context-up"
struct context {
  uint64 ra;
  uint64 sp;

  // callee-saved
  uint64 s0;
  uint64 s1;
  uint64 s2;
  uint64 s3;
  uint64 s4;
  uint64 s5;
  uint64 s6;
  uint64 s7;
  uint64 s8;
  uint64 s9;
  uint64 s10;
  uint64 s11;
};
```

Full structure: [`struct context`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.h#L2-L19).

There are 14 fields of 8 bytes, so a context is 112 bytes, with `ra` at offset 0, `sp` at 8, `s0` at 16 and `s11` at 104. Contexts live in two kinds of places. Each process has one in its `struct proc`, `p->context`. Each hart has one in its `struct cpu`, `c->context`, which belongs to the hart's scheduler:

```c id="cpu-up"
struct cpu {
  struct proc *proc;      // The process running on this cpu, or null.
  struct context context; // swtch() here to enter scheduler().
  int noff;               // Depth of push_off() nesting.
  int intena;             // Were interrupts enabled before push_off()?
};
```

Full structure: [`struct cpu`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.h#L22-L27).

Every switch goes between a process context and a hart context, in one direction or the other; none goes from one process context straight to another.

## swtch, line by line {#swtch}

`swtch` takes two pointers, `old` and `new`, to the context to save and the context to load. C code calls it like any other function, so the calling convention passes `old` in `a0` and `new` in `a1`:

```asm id="swtch-up"
swtch:
        sd ra, 0(a0)
        sd sp, 8(a0)
        sd s0, 16(a0)
        # ...
        sd s11, 104(a0)

        ld ra, 0(a1)
        ld sp, 8(a1)
        ld s0, 16(a1)
        # ...
        ld s11, 104(a1)
        
        ret
```

Full routine: [`swtch`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/swtch.S#L9-L40).

The routine has three parts and no branches. Fourteen `sd` instructions store `ra`, `sp` and `s0` to `s11` into the old context at offsets 0 to 104. Fourteen `ld` instructions load the same registers from the new context. Then `ret` jumps to the address in `ra`. That makes $14 + 14 + 1 = 29$ instructions. Nothing touches a CSR: the hart stays in supervisor mode, `satp` keeps the kernel page table, and interrupts stay off, as they were on entry. Figure 3 shows the two halves.

![Three columns. The middle column lists the 14 registers ra, sp and s0 to s11. The left column is the old context, pointed to by a0, and the right column the new context, pointed to by a1, each with byte offsets 0, 8, 16 and so on up to 104. An arrow labelled 1, sd, goes from the registers to the old context, and an arrow labelled 2, ld, goes from the new context to the registers. Below: 3, ret jumps to the ra just loaded; 14 fields of 8 bytes make 112 bytes.](figures/context-layout.svg)

*Figure 3. `swtch` stores 14 registers into the old context, loads 14 from the new one, and returns.*

The hart changes stacks at `ld sp, 8(a1)`. The final `ret` is where the switch shows: it jumps to the `ra` just loaded, so this call to `swtch` returns into whichever call of `swtch` stored that context earlier, in a different function from the one that called it. For any context in xv6, the saved `ra` is one of three places:

1. a process that gave up the hart: in `sched()`, just after its call to `swtch`;
2. a hart's scheduler: in `scheduler()`, just after its call to `swtch`;
3. a process that has never run: the first instruction of `forkret()`.

The third case is prepared by `allocproc()` when it fills a new slot:

```c id="allocproc-context-up"
  // Set up new context to start executing at forkret,
  // which returns to user space.
  memset(&p->context, 0, sizeof(p->context));
  p->context.ra = (uint64)forkret;
  p->context.sp = p->kstack + PGSIZE;
```

The end of `allocproc()`, in [kernel/proc.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L143-L147).

The saved `sp` is the top of the process's kernel stack, which is empty, so the first `swtch` into a new process lands at the start of `forkret()` with nothing beneath it. `forkret()` then leaves for user mode and never returns ([the first return to user mode](/xv6-first-process#first-return)).

A timer preemption from A to B takes two calls. The first, in A's `sched()`, saves A and loads the hart's scheduler. The second, in `scheduler()`, saves the scheduler and loads B, which resumes inside its own `sched()`, where it stopped the last time it gave up a hart. Figure 4 shows the three stacks involved. A's stack is frozen with the frames of `usertrap()`, `yield()` and `sched()` on it until some hart picks A again.

![Three dashed stacks. A's kernel stack holds the frames usertrap(), yield() and sched(). The scheduler stack, a slice of stack0, holds scheduler(). B's kernel stack holds usertrap(), yield() and sched(). Arrow 1 goes from A's sched() to scheduler(), arrow 2 from scheduler() to B's sched(). Under the stacks are A->context, c->context and B->context, with ra pointing into sched(), scheduler() and sched(). Below: 1 is swtch(&A->context, &c->context) in A's sched(), after which the scheduler resumes; 2 is swtch(&c->context, &B->context) in scheduler(), after which B resumes in its sched().](figures/two-phase.svg)

*Figure 4. A switch from A to B goes through the hart's scheduler: two calls to `swtch`, three stacks.*

The site's [swtch](xv6:kernel/swtch.S#swtch) page shows the routine instruction by instruction.

<Quiz id="q3" />

## Why 14 registers are enough {#callee-saved}

A RISC-V hart has 31 general registers besides `zero`, and `swtch` saves 14 of them. The other 17 are safe for reasons that differ by group.

The [calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention) splits the registers into two groups. A called function may destroy the caller-saved registers, `a0` to `a7` and `t0` to `t6`. It must return with the callee-saved registers, `s0` to `s11` and `sp`, holding what they held at the call. The compiler that built `sched()` and `scheduler()` therefore keeps any value either function needs after its call to `swtch` in a callee-saved register or in its stack frame, and leaves nothing it needs in an `a` or `t` register. The stack frame survives because the thread's stack is left alone while it is switched out and `sp` comes back with the context. The callee-saved registers survive because `swtch` saves and restores them. When `swtch` finally returns into `sched()`, everything `sched()` relied on is as it was, exactly as after any other function call.

`ra` is caller-saved in the convention, yet `swtch` saves it, because it is the resume address: the `ret` at the end needs the new thread's `ra`, and the old thread's `ra` must be kept for the day it resumes.

Two more registers are left out on purpose. The kernel's C code never uses `gp`. `tp` holds the number of the hart, which `mycpu()` uses to find the hart's `struct cpu`. That number belongs to the hart and must stay with it when a thread moves. A process can stop on hart 0 and be resumed by the scheduler of hart 2, and it must then see `tp` equal to 2. If `swtch` saved and restored `tp`, the process would carry hart 0's number onto hart 2 and use the wrong `struct cpu`.

So the 17 registers that `swtch` leaves alone are the 8 `a` registers, the 7 `t` registers, `gp` and `tp`. The user's registers are another matter: `uservec` saved them in the trapframe when the process entered the kernel, and `swtch` never touches them.

**Problem.** Suppose `swtch` also saved and restored `a0` to `a7` and `t0` to `t6`. How large would `struct context` be, and how many instructions would `swtch` execute?

> [!SOLUTION] Show solution
>
> 1. The context would hold the 14 registers it has now plus 8 `a` and 7 `t` registers:
>
>    $$
>    14 + 8 + 7 = 29 \text{ registers}.
>    $$
>
> 2. At 8 bytes each, that is
>
>    $$
>    29 \times 8 = 232 \text{ bytes}.
>    $$
>
> 3. `swtch` would store 29 registers, load 29 and return:
>
>    $$
>    29 + 29 + 1 = 59 \text{ instructions}.
>    $$
>
> 4. The extra stores would save values that nobody reads. The caller kept nothing it needs in those registers, and `swtch` itself needs only `a0` and `a1`, which it reads before the loads.

> [!DEEPER] Going deeper
> The kernel is compiled with `-fno-omit-frame-pointer`, so `s0` is the frame pointer of the function that called `swtch`. Saving it in the context keeps the chain of frames on a stopped thread's stack intact, which is what lets a debugger or a backtrace function walk a stopped thread's calls. The RISC-V calling convention itself is the subject of the RISC-V course's [prologue and epilogue](/riscv-branches-jumps-and-calling-convention#prologue-epilogue) section.

<Quiz id="q4" />

## sched(): four checks before the switch {#sched}

Every way out of a running process goes through `sched()`: `yield()` for a timer tick, `sleep()` for a wait, and `kexit()` for the end. The comment above the function states its contract: the caller must hold only `p->lock` and must already have changed the process's state.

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

Each panic protects against a specific failure:

- **`sched p->lock`.** The caller must hold its own process lock. That lock keeps every other hart away from this process until the switch is complete, as the [next section](#yield) shows.
- **`sched locks`.** `noff` counts the spinlocks this hart holds, and it must be exactly 1, for `p->lock` alone. If the process still held, say, the console's spinlock while switched out, a thread on another hart wanting it would spin with interrupts off until this process ran again, perhaps forever, and a thread on this hart would panic in `acquire()`, because the lock is marked as held by this hart. Long waits use a [sleep-lock](/xv6-sleeplocks-and-lock-ordering#why-sleep), which may be held across `sched()`.
- **`sched RUNNING`.** The caller must already have changed the state: `RUNNABLE` in `yield()`, `SLEEPING` in `sleep()`, `ZOMBIE` in `kexit()`. A process left `RUNNING` would never be picked again, since the scheduler picks only `RUNNABLE` ones.
- **`sched interruptible`.** Interrupts must be off, as they are whenever a spinlock is held; the check catches code that turned them on by hand. A timer interrupt here would enter `kerneltrap()` and `yield()`, which would try to acquire `p->lock` a second time on the same hart, and `acquire()` would panic. [One complete time slice](/xv6-one-time-slice#lab) makes this happen on purpose.

The last three lines handle `intena`. `acquire()` begins with `push_off()`, which turns interrupts off and, for the hart's outermost lock, records in `intena` whether they were on; `release()` ends with `pop_off()`, which turns them back on when the count drops to zero and `intena` says so ([spinlocks](/xv6-spinlocks#push-off) reads both). The value describes the thread that took the lock, but the field sits in the hart's `struct cpu`. A process that sleeps inside a system call took `p->lock` with interrupts on, so its `intena` is 1. A process preempted by the timer took `p->lock` inside `usertrap()`, where interrupts are off, so its `intena` is 0. `sched()` keeps its thread's value in the local variable `intena` across the switch and writes it back into the hart's `struct cpu` when the thread resumes, perhaps on another hart, so the thread's own `release()` of `p->lock` turns interrupts on only if they were on before. As the comment above `sched()` puts it, `intena` is a property of the kernel thread rather than of the CPU.

> [!DEEPER] Going deeper
> Without the save, a thread would resume with whatever `intena` the scheduler's own `acquire()` recorded, and at this commit that is always 0, because the scheduler takes every process lock with interrupts off. A process that slept inside a system call, whose own value is 1, would then come back from `sleep()` with interrupts still off and run the rest of its system call that way: no timer preemption and no device interrupts until it returns to user mode. The comment also admits that `intena` and `noff` would naturally be fields of `struct proc`, but a hart also holds locks when no process is current (in the scheduler, for one), so they stay per hart and `sched()` carries the value across. Read it in the [sched()](xv6:kernel/proc.c#sched) page.

<Quiz id="q5" />

## yield() and the lock handed across swtch {#yield}

`yield()` is the shortest caller of `sched()`. `usertrap()` and `kerneltrap()` call it on a timer interrupt:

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

The `release()` on the last line runs only when the process has been chosen again, perhaps on another hart, and by then the lock has changed hands twice. Follow A's lock through one preemption:

1. A's `yield()` on hart 0 acquires A's lock and sets `RUNNABLE`.
2. `sched()` switches to hart 0's scheduler, which releases A's lock.
3. Some hart's scheduler, perhaps hart 1's, acquires A's lock, sees `RUNNABLE`, sets `RUNNING` and switches to A.
4. A resumes on that hart inside `sched()`, returns to `yield()` and releases A's lock.

Every acquire is matched by a release from a different kernel thread. Each pair still happens on one hart, though, and that is all a spinlock checks:

```c id="holding-up"
int
holding(struct spinlock *lk)
{
  int r;
  r = (lk->locked && lk->cpu == mycpu());
  return r;
}
```

Full function: [`holding()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/spinlock.c#L80-L86).

A spinlock's owner is the hart recorded in `lk->cpu`, so when hart 0's scheduler releases the lock that A's `yield()` took on hart 0, `release()` is satisfied.

The reason to hold the lock across the switch lies between step 1 and the end of step 2. Once `yield()` has set `RUNNABLE`, A looks ready to run, yet its registers are not saved until `swtch` has run, and hart 0 uses A's kernel stack until the `ld sp` inside `swtch`. If `yield()` released the lock before calling `sched()`, hart 1's scheduler could pick A in that gap, load a context that has not been saved yet, and run A on the stack that hart 0 is still using. Holding the lock closes the gap. Hart 1 cannot even read A's state until hart 0's scheduler releases the lock, and by then A is completely off hart 0. Figure 5 shows hart 1 waiting for exactly that moment.

![Time runs down; hart 0 on the left, hart 1 on the right. Hart 0: A's yield() acquires and sets RUNNABLE; A's sched() calls swtch to the scheduler; the scheduler releases A's lock; the scheduler goes on to the next slot. Hart 1: its scheduler tries to acquire A's lock and spins until hart 0 releases it; then it gets the lock, sees RUNNABLE, sets RUNNING and calls swtch; A's sched() returns on hart 1; A's yield() releases A's lock. A bar beside each column shows A's lock held by that hart: on hart 0 from yield() to the scheduler's release, on hart 1 from its acquire to A's release.](figures/lock-handoff.svg)

*Figure 5. A's lock is held by hart 0 from `yield()` until the scheduler has switched away from A, and only then can hart 1 take it.*

The handover in the other direction protects the state and the context in the same way. The scheduler sets `RUNNING` and `c->proc` while it holds the lock and keeps holding it through `swtch`, so no other hart sees the new state until the process is really running on its own stack.

`yield()` is one of three places where a process releases the lock that a scheduler acquired for it. The second is `sleep()`, after its call to `sched()` returns ([sleep and wakeup](/xv6-sleep-and-wakeup#sleep-prepare)). The third is `forkret()`, for a process that is running for the first time:

```c id="forkret-head-up"
void
forkret(void)
{
  extern char userret[];
  static int first = 1;
  struct proc *p = myproc();

  // Still holding p->lock from scheduler.
  release(&p->lock);
```

The start of `forkret()`, in [kernel/proc.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L512-L520).

`kexit()` acquires its lock, sets `ZOMBIE` and calls `sched()`, which never returns there ([the last lines of kexit](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L355-L365)). After the scheduler's release that follows, the zombie is off its stack and the parent's `wait()` may free the slot. The site's tour [swtch and the lock handoff](https://xv6.jyotiprakash.org/tours/13-swtch-and-the-lock-handoff.html) steps through the same handover.

<Quiz id="q6" />

## From A's user code to B's user code {#user-to-user}

The pieces so far join into one path. A computes in user mode, B was preempted earlier and is `RUNNABLE`, and a timer interrupt arrives. Figure 6 draws the path:

1. **Trap.** `uservec` in the trampoline saves A's 31 user registers in A's trapframe, switches to the kernel page table and A's kernel stack, and calls `usertrap()`.
2. **Timer.** `usertrap()` learns from `devintr()` that the timer fired, and calls `yield()`.
3. **First swtch.** `sched()` checks its four rules and calls `swtch(&A->context, &c->context)`, which lands on the scheduler stack inside `scheduler()`.
4. **Scheduler.** It clears `intena` and `c->proc`, releases A's lock, scans on, takes B's lock, marks B `RUNNING` and calls `swtch(&c->context, &B->context)`.
5. **Second swtch.** On B's kernel stack, B's `sched()` writes back B's `intena` and returns to `yield()`, which releases B's lock and returns to `usertrap()`.
6. **Return.** `prepare_return()` turns interrupts off, points `stvec` at `uservec`, fills B's trapframe with this hart's kernel values and sets `sstatus` and `sepc`; `usertrap()` returns B's user `satp`, and `userret` switches to B's page table, restores B's user registers and executes `sret`.

![Time runs downwards through three lanes: user mode on the left, supervisor mode on a process kernel stack in the middle, supervisor mode on the scheduler stack on the right. A's user code is interrupted by the timer; uservec, usertrap(), yield() and sched() run on A's stack; swtch 1 moves to the scheduler stack, where scheduler() releases A's lock and takes B's; swtch 2 moves to B's stack, where sched(), yield(), usertrap(), prepare_return() and userret run; sret enters B's user code.](figures/user-to-user.svg)

*Figure 6. One preemption from A's user code to B's user code. The hart spends only the middle of the path on the scheduler stack.*

A never notices: when some hart picks it again, A resumes inside its own `sched()` and leaves by steps 5 and 6. Steps 1 and 6 are a [mode switch](/process-states-pcb-and-context-switch#mode-vs-context), as in every system call; steps 3 to 5 are the context switch. The site's tour [from a timer tick to a context switch](https://xv6.jyotiprakash.org/tours/11-timer-tick-to-context-switch.html) walks the same path, and [three stacks, two page tables](/xv6-stacks-page-tables-and-transitions#transition-map) maps every such transition.

## Why every switch goes through the scheduler {#why-scheduler}

A switch from A to B costs two calls to `swtch`. A's `sched()` could instead pick B itself and call `swtch(&A->context, &B->context)` once. xv6 has three reasons for the detour.

**A place to wait.** When nothing is runnable, the hart has to wait somewhere, and waiting needs a stack. A's kernel stack is not available, because once A is woken, another hart may resume it on that very stack. The scheduler stack belongs to the hart and to no process, so the hart can wait there as long as it likes, which is what `wfi` does.

**Someone to release the old lock.** A's lock must stay held until A's registers are saved and the hart has left A's stack, so the release has to come from code that runs after the switch. With the scheduler in between, that code is always the scheduler, and it has `p` at hand. After a direct switch, it would be B's code, resuming inside `sched()` or `forkret()`, which knows nothing about A and would have to be told which lock to release.

**One process lock at a time.** To pick B, A's `sched()` would scan the table while still holding A's lock, taking other processes' locks as it goes. Hart 0, holding A's lock, could wait for C's lock while hart 1, holding C's lock, waits for A's. The scheduler never holds more than one process lock at a time, so such a cycle cannot form.

The detour also makes exit simple: once the scheduler releases a zombie's lock, the hart is off the zombie's stack, and the parent can free the slot.

The price is a second `swtch`, another 29 instructions, and the scan, small next to the trap that started the preemption.

> [!DEEPER] Going deeper
> Linux switches directly. Its `schedule()` picks the next task while the previous one is still current, and `context_switch()` moves from one task's kernel stack to the other's. The run-queue lock taken before the switch is released by the next task, in `finish_task_switch()`, which is told which task came before it. That is the same handover as xv6's `p->lock`, with the previous task passed along. When nothing is runnable, each CPU switches to its own idle task, which plays the part of xv6's scheduler stack.

<Quiz id="q7" />

## The intena reset {#intena-reset}

When `swtch` returns into the scheduler, the hart's `intena` still holds the value that the departing thread's outermost `push_off()` recorded; `sched()` saved it for its own thread but left the field alone. The scheduler took `p->lock` with interrupts off, so its correct value is 0. Without the line `mycpu()->intena = 0;`, the `release()` that follows would act on the process's value in `pop_off()`:

```c id="pop-off-up"
void
pop_off(void)
{
  struct cpu *c = mycpu();
  if (intr_get())
    panic("pop_off - interruptible");
  if (c->noff < 1)
    panic("pop_off");
  c->noff -= 1;
  if (c->noff == 0 && c->intena)
    intr_on();
}
```

Full function: [`pop_off()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/spinlock.c#L105-L116).

Follow process A, which goes to sleep inside a `read()` system call. `usertrap()` turned interrupts on for the system call, so when `sleep()` acquires A's lock, `push_off()` records `intena` = 1. A switches out, and the scheduler releases A's lock. `pop_off()` brings `noff` to zero, finds `intena` = 1 and turns interrupts on, in the middle of the scan. From there, every later `acquire()` in that pass records 1 again, and every `release()` turns interrupts back on. When the scan reaches a process that has never run, its `forkret()` releases its lock with that 1 and starts with interrupts on as well.

The line `mycpu()->intena = 0;` is the scheduler's version of the last line of `sched()`: after the switch, it puts back its own thread's value. Since the scheduler always acquires with interrupts off, that value is always 0, and no local variable is needed.

The effect can be counted. A patch removes the line and adds two counters to `proc.c`: one for each `release()` in the scheduler that leaves interrupts on, and one for each `forkret()` that starts with interrupts on. [Ctrl-P](/xv6-workbench#procdump) prints them before the process list.

<details><summary>The patch</summary>

```diff id="noreset-diff"
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -25,6 +25,9 @@
 // memory model when using p->parent.
 // must be acquired before any p->lock.
 struct spinlock wait_lock;
+
+int sched_leaks;   // scheduler: interrupts on after a release
+int forkret_leaks; // forkret: interrupts on after its release
 
 // Allocate a page for each process's kernel stack.
 // Map it high in memory, followed by an invalid
@@ -451,9 +454,6 @@
         p->state = RUNNING;
         c->proc = p;
         swtch(&c->context, &p->context);
-
-        // Don't re-enable interrupts on release.
-        mycpu()->intena = 0;
 
         // Process is done running for now.
         // It should have changed its p->state before coming back.
@@ -461,6 +461,8 @@
         found = 1;
       }
       release(&p->lock);
+      if (intr_get())
+        sched_leaks++;
     }
     if (found == 0) {
       // nothing to run; stop running on this core until an interrupt.
@@ -518,6 +520,8 @@
 
   // Still holding p->lock from scheduler.
   release(&p->lock);
+  if (intr_get())
+    forkret_leaks++;
 
   if (first) {
     first = 0;
@@ -690,6 +694,8 @@
   char *state;
 
   printk("\n");
+  printk("interrupts on after release: scheduler %d, forkret %d\n",
+         sched_leaks, forkret_leaks);
   for (p = proc; p < &proc[NPROC]; p++) {
     if (p->state == UNUSED)
       continue;
```

</details>

Booted on one hart, the patched kernel runs one command, and then Ctrl-P is pressed. One run printed:

```text id="noreset-out"
$ echo hi
hi
$ 
interrupts on after release: scheduler 1520, forkret 2
1 sleep  init
2 run    sh
```

The scheduler's count changes from run to run; it is large because once interrupts are on, every later release in that pass counts again. With the same counters and the reset kept in place, both counts stay at zero:

```text id="count-out"
$ echo hi
hi
$ 
interrupts on after release: scheduler 0, forkret 0
1 sleep  init
2 run    sh
```

Without the reset, the two processes that started after a sleep in a system call, the shell (after `init` slept in `wait()`) and the child that ran `echo` (after the shell slept in `wait()`), both began `forkret()` with interrupts on. The kernel kept working: the scheduler holds no lock between two slots, `kerneltrap()` never yields while `c->proc` is zero, and `prepare_return()` turns interrupts off before any return to user mode. Even so, the scheduler's interrupt state was being decided by whichever thread had run before it. The reset restores the rule from the comment above `sched()`: interrupt state belongs to the kernel thread.

**Problem.** Hart 0 runs process A, which goes to sleep in a system call, with interrupts on before `sleep()` takes A's lock. The scheduler then switches to process B, which was preempted by the timer at its last turn. Give the hart's `intena` (a) just after `sleep()` acquires A's lock, (b) just after the scheduler's `swtch` returns, (c) after the reset, (d) just after B's `sched()` writes back its saved value, and (e) when A is later resumed and its `sched()` writes back.

> [!SOLUTION] Show solution
>
> 1. (a) Interrupts were on and A held no other lock, so `push_off()` records `intena` = 1.
> 2. (b) Nothing has changed the hart's field during the switch, so it is still 1.
> 3. (c) The reset sets it to 0, so the scheduler's `release()` leaves interrupts off. The scheduler's next `acquire()`, for B's slot, records 0 as well, because interrupts are off.
> 4. (d) B took its lock in `yield()` inside `usertrap()`, with interrupts off, so B's local variable holds 0, and the hart's field becomes 0.
> 5. (e) A's local variable holds 1, so the field becomes 1, and the `release()` at the end of `sleep()` turns interrupts back on for the rest of A's system call.

<Quiz id="q8" />

## Two processes on one hart {#race}

In the program below, a parent and its child each print a letter six times, `p` and `c`, with a busy loop after each. The parent waits for the child and then ends the line, so the line always holds six letters of each kind.

```c title="race.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  char c = fork() == 0 ? 'c' : 'p';
  for (int k = 0; k < 6; k++) {
    write(1, &c, 1);
    for (volatile int i = 0; i < 40000000; i++)
      ;
  }
  if (c == 'p') {
    wait(0);
    write(1, "\n", 1);
  }
  exit(0);
}
```

> [!REALRUN] On a real machine
> The unpatched kernel under QEMU on one hart, with `race` added to the file system and run twice in a row:
>
> ```text id="race1-out"
> $ race
> ppccpccppcpc
> $ race
> ppccppcpccpc
> $ 
> ```
>
> Other runs give other orders.

On one hart, a process keeps the hart until its next timer interrupt or until it sleeps, so the letters come in runs; a run ends where a tick fell, or where the parent finished and slept in `wait()`. On three harts, parent and child run at the same time, and the letters interleave as fast as the two loops produce them. The number of each letter is fixed, but the order changes from run to run, even on a single hart.

## Lab: counting switches per hart {#lab}

This lab counts, on each hart, how often a process gave the hart up and why, on your checkout of the series' commit.

**Read.** In [sched()](xv6:kernel/proc.c#sched), the state a caller sets before the call says which caller it is: `RUNNABLE` from `yield()`, `SLEEPING` from `sleep()`, `ZOMBIE` from `kexit()`. Find the three callers in [proc.c](xv6:kernel/proc.c).

**Change.** Apply the patch below to `kernel/proc.c`. In `sched()`, after the four checks, it adds one to `nyield`, `nsleep` or `nexit` for the current hart according to the state the caller set, and `procdump()` prints one line per hart. Each hart writes only its own entries, so the counters need no lock.

<details><summary>The patch</summary>

```diff id="switches-diff"
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -26,6 +26,8 @@
 // must be acquired before any p->lock.
 struct spinlock wait_lock;
 
+int nyield[NCPU], nsleep[NCPU], nexit[NCPU]; // calls of sched() per hart
+
 // Allocate a page for each process's kernel stack.
 // Map it high in memory, followed by an invalid
 // guard page.
@@ -491,6 +493,13 @@
   if (intr_get())
     panic("sched interruptible");
 
+  if (p->state == RUNNABLE)
+    nyield[cpuid()]++;
+  else if (p->state == SLEEPING)
+    nsleep[cpuid()]++;
+  else
+    nexit[cpuid()]++;
+
   intena = mycpu()->intena;
   swtch(&p->context, &mycpu()->context);
   mycpu()->intena = intena;
@@ -690,6 +699,10 @@
   char *state;
 
   printk("\n");
+  for (int i = 0; i < NCPU; i++)
+    if (nyield[i] + nsleep[i] + nexit[i] > 0)
+      printk("hart %d: yield %d, sleep %d, exit %d\n", i, nyield[i],
+             nsleep[i], nexit[i]);
   for (p = proc; p < &proc[NPROC]; p++) {
     if (p->state == UNUSED)
       continue;
```

</details>

**Run.** Add `race.c` from the previous section as `user/race.c` and `$U/_race\` to `UPROGS` in the `Makefile`, boot on three harts with `make qemu CPUS=3`, run `race` once and press Ctrl-P.

**Observe.** One run printed:

```text id="switches-out"
$ race
pcpccpcppcpc
$ 
hart 0: yield 3, sleep 10, exit 2
hart 1: yield 3, sleep 30, exit 0
hart 2: yield 2, sleep 10, exit 0
```

Your numbers will differ, and a hart whose counts are all zero is left out. The yields come from timer ticks that fell while `race` computed, so they grow with the busy loops. The sleeps come from processes waiting for something: `init` and the shell in `wait()`, the shell for input, the parent of `race` for its child, and every writer to the console, which sleeps whenever the UART is still busy with the previous byte. A process can appear in several harts' counts, because every hart scans the same table.

**Check.** Run `race` a second time and press Ctrl-P again. Which counts grow by an amount you can predict, and what is the sum of the exit counts over all harts now?

> [!SOLUTION] Show solution
>
> 1. Exactly two processes exit in each `race`: the child, and the parent, which is the process the shell forked and `exec` turned into `race`. `init` and the shell never exit. After two runs the exit counts on all harts add up to 4, however they are spread across the harts.
> 2. The yields and the sleeps grow too, but by amounts that depend on where the timer ticks fall and on which hart picks which process, so they cannot be predicted.
> 3. While no command runs, the yields stay put: the timer still ticks, but `kerneltrap()` yields only when `myproc()` is not zero, and an idle hart sits in its scheduler with `c->proc` equal to zero.
> 4. On one hart, with `make qemu CPUS=1`, only the hart 0 line would appear, carrying all the counts.

The [next chapter](/xv6-sleep-and-wakeup) follows the other way a process leaves the hart: `sleep()`, which calls `sched()` with the state `SLEEPING` and waits for a `wakeup()`.
