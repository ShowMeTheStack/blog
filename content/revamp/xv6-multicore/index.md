---
title: "Multicore xv6: Harts, Per-CPU State, IPIs and Memory Ordering"
slug: "xv6-multicore"
date: "2026-12-22"
updated: "2026-12-22"
description: "How one xv6 kernel runs on several RISC-V harts at once: what each hart owns, how it finds its own struct cpu through tp, why per-CPU data needs no lock, what an idle hart waits for, why xv6 sends no inter-processor interrupts and needs no TLB shootdown, and how a value written on one hart reaches another."
tags: [xv6, risc-v, multicore, smp, per-cpu, memory-ordering, ipi, tlb, kernel]
series: "xv6"
series_order: 35
teaches: [xv6-what-each-hart-owns, xv6-struct-cpu, xv6-tp-across-user-mode, xv6-per-cpu-without-locks, xv6-no-ipis, xv6-no-tlb-shootdown, xv6-memory-ordering-harts, xv6-hart-life]
mentions: [msip-software-interrupt, rvwmo-memory-model, multiprocessor-scheduling, per-cpu-queues, wfi-and-mstatus-tw]
prerequisites: [xv6-shell-running-commands, scheduling-with-io-and-multiple-cpus, a-primer-on-cache-coherence-protocols]
merged_from: []
---

`make qemu` starts xv6 on three harts, and all three run the same kernel at the same time, in the same scheduler loop, over the same process table. Earlier chapters met the multicore pieces one at a time: [a stack per hart in `_entry`](/xv6-boot-entry-and-start#entry), [the `started` flag](/xv6-main-and-the-other-harts#started), [`mycpu()` behind `myproc()`](/xv6-struct-proc#mycpu), and [spinlocks that turn interrupts off](/xv6-spinlocks#push-off). This chapter puts them together. It asks what each hart owns, how a hart finds its own data without a lock, what an idle hart waits for, and how a value written on one hart becomes visible on another. It also shows why no xv6 hart ever needs to interrupt another.

**Prerequisites:** [the boot chapters](/xv6-main-and-the-other-harts), [spinlocks](/xv6-spinlocks) and [the scheduler](/xv6-scheduler-and-swtch); for the theory, [multiprocessor scheduling](/scheduling-with-io-and-multiple-cpus#multiprocessor) and [cache coherence](/a-primer-on-cache-coherence-protocols).

## What each hart owns {#harts}

A **hart** is RISC-V's name for a hardware thread: one program counter, one set of general registers, one set of CSRs and one current privilege level. A core that runs two hardware threads has two harts. QEMU's `-smp` option sets how many harts its virt machine has, and xv6's Makefile passes `-smp $(CPUS)` with `CPUS` set to 3 unless you choose another value, as in `make qemu CPUS=1`. xv6's own names say CPU where RISC-V says hart (`struct cpu`, `NCPU`, `cpuid()`), and this chapter uses both words for the same thing.

Figure 1 sorts a three-hart machine into what each hart has for itself and what all of them share.

![Three columns, one per hart, headed hart 0, hart 1 and hart 2. Each lists the hart's private state: pc, the registers x1 to x31, tp holding that hart's own number (0, 1 or 2), the privilege mode, and the CSRs satp, stvec, sstatus.SIE, sie and stimecmp. Below the columns, the PLIC box holds one S-mode context per hart and the CLINT box holds one msip register per hart. At the bottom, shared physical memory holds proc[] with its 64 slots and the free page list, and, drawn in each hart's colour, that hart's entry of cpus[] and its slice of stack0.](figures/per-hart-map.svg)

*Figure 1. Registers and CSRs belong to one hart. Memory belongs to all of them, including the entries that the kernel hands to one hart each.*

Everything in a hart's registers is private. Hart 0 can run kernel code in S-mode while hart 1 runs a user program in U-mode with a different page table in its `satp`. Writing `stvec` on one hart changes nothing on the others, which is why every hart runs `start()` and the per-hart half of `main()` for itself.

Memory is shared. Every hart reaches all of RAM and every device register through one physical address space. All of xv6's data lives there, including the structures the kernel gives to one hart each: a hart's boot stack and its `struct cpu` are ordinary memory that another hart could overwrite by mistake, and they stay private only because the code leaves other harts' entries alone.

Two devices sit on the line between the two worlds. The CLINT has one `mtime` counter for the whole machine and one software-interrupt register, `msip`, per hart ([the CLINT](/riscv-timers-clint-and-sstc#clint)). The PLIC has a context for each hart and privilege mode, each with its own enable bits, threshold and claim register ([the PLIC on several harts](/riscv-plic#harts)). The UART and the disk are simply shared, and only their locks keep two harts from driving them at once.

xv6 assumes that hart IDs count up from 0 without gaps and that there are at most `NCPU` of them, which is 8. It uses a hart's ID directly as an index: into `stack0` for the boot stack and into `cpus[]` for the `struct cpu`. QEMU numbers its harts that way.

> [!DEEPER] Going deeper
> The RISC-V specification requires only that some hart have ID 0; the other IDs need not be contiguous. On a board whose harts are numbered 0, 1, 4 and 5, xv6 would send hart 4 to `cpus[4]` and to the fifth slice of `stack0`. That still works while every ID is below `NCPU`, but nothing checks it: an ID of 8 or more would write past both arrays. Kernels for real hardware read the hart IDs from the device tree and give each hart a dense CPU number; [porting xv6 to a board](/xv6-on-real-hardware#boot) meets this problem.

## A hart's life from reset to idle {#life}

Every hart begins and ends the same way; only a short stretch in the middle differs between hart 0 and the rest. The boot chapters read each step line by line, and Figure 2 shows which state each step touches.

1. **Reset.** Every hart starts in QEMU's boot ROM, which jumps to the kernel's `_entry`.
2. **Its own stack.** `_entry` reads `mhartid` and points `sp` at the top of the hart's 4096-byte slice of `stack0`. The slices lie in hart order and a stack grows down, so hart 2 starts with `sp` at the top of the third slice, $3 \times 4096 = 12288$ bytes above `stack0` ([one stack per hart](/xv6-boot-entry-and-start#entry)).
3. **Its own machine-mode setup.** `start()` writes `mstatus`, `mepc`, `satp`, the delegation registers, `sie`, the PMP registers and `menvcfg`, asks for a first timer interrupt, copies `mhartid` into `tp` and executes `mret`. All of these are registers of the executing hart, so every hart runs all of `start()`.
4. **Waiting.** In `main()`, now in S-mode, every hart except hart 0 spins on `started` while hart 0 builds the shared kernel: the allocator, the kernel page table, the process table, the devices and the first process ([the waiting harts](/xv6-main-and-the-other-harts#started)).
5. **Its own supervisor setup.** Once released, a hart prints its `starting` line and calls `kvminithart()`, `trapinithart()` and `plicinithart()`, which write its `satp`, its `stvec` and its PLIC context.
6. **The scheduler, for ever.** The hart calls `scheduler()` and never returns from it. It runs processes when some are runnable and waits in `wfi` when none are.

![Three lanes with time running down: hart 1 on the left, hart 0 in the middle and hart 2 on the right. Each lane starts at reset in the boot ROM, then _entry points sp at the hart's own slice of stack0, then start() in M-mode writes the hart's own CSRs and tp, then mret enters main(). In the middle lane hart 0 builds the shared kernel, from kinit and kvminit to userinit, and ends with the release store started = 1. The side lanes spin on started; arrows from the release store reach their acquire loads that read 1. Harts 1 and 2 then print their starting line and set their own satp, stvec and PLIC context. All three lanes end in scheduler(), which runs a process or waits in wfi.](figures/hart-life.svg)

*Figure 2. A hart's life. Only the middle box of hart 0's lane builds state that all harts share; every other step writes the executing hart's own state.*

The stack from step 2 becomes the hart's scheduler stack. From step 6 on, all harts run the same code under the same locks. This is **symmetric multiprocessing** (SMP): no hart directs the others, and any hart may run any process, serve any system call and take any device interrupt ([SMP in the OS series](/scheduling-with-io-and-multiple-cpus#smp)).

One asymmetry remains, in the timer handler:

```c id="clockintr-up"
void
clockintr()
{
  if (cpuid() == 0) {
    acquire(&tickslock);
    ticks++;
    wakeup(&ticks);
    release(&tickslock);
  }

  // ask for the next timer interrupt. this also clears
  // the interrupt request. 1000000 is about a tenth
  // of a second.
  w_stimecmp(r_time() + 1000000);
}
```

Full function: [`clockintr()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L166-L180).

Every hart takes its own timer interrupt and sets its own `stimecmp`, but only hart 0 advances `ticks`. If all three did, `ticks` would advance three times per tenth of a second, and `pause(10)` would end after about a third of a second instead of a whole second.

> [!REALRUN] On a real machine
> Booting the unmodified kernel on three harts shows the two released harts racing for the console:
>
> ```text id="boot3-out"
> hart 2 starting
> hart 1 starting
> init: starting sh
> ```
>
> On another boot the two `starting` lines may come in the other order. `printk()` holds its lock for the whole call, so the characters of the two lines never mix. The site's [tour of console output from three harts](https://xv6.jyotiprakash.org/tours/38-console-output-from-three-harts.html) follows that lock.

## struct cpu: one entry per hart {#struct-cpu}

The kernel keeps what it needs to know about each hart in one structure:

```c id="struct-cpu-up"
// Per-CPU state.
struct cpu {
  struct proc *proc;      // The process running on this cpu, or null.
  struct context context; // swtch() here to enter scheduler().
  int noff;               // Depth of push_off() nesting.
  int intena;             // Were interrupts enabled before push_off()?
};
```

Source: [`kernel/proc.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.h#L21-L27).

The array is defined at [the top of proc.c](xv6:kernel/proc.c#L9) as `struct cpu cpus[NCPU]`, and hart $i$ owns entry $i$:

- `proc` points to the process the hart is running, or is 0 while the hart runs its scheduler.
- `context` holds the registers of the hart's scheduler thread. `swtch()` saves them here when the scheduler switches to a process and loads them when a process calls `sched()` ([struct context](/xv6-scheduler-and-swtch#struct-context)).
- `noff` counts how deeply calls to `push_off()` are nested on this hart, and `intena` records whether interrupts were on before the outermost one ([push_off() and pop_off()](/xv6-spinlocks#push-off)).

`struct context` holds 14 registers of 8 bytes each (`ra`, `sp` and `s0` to `s11`), 112 bytes in all, so one `struct cpu` takes $8 + 112 + 4 + 4 = 128$ bytes and the 8 entries take 1024 bytes. Spinlocks use the entries as hart identities: `acquire()` stores `mycpu()` in the lock's `cpu` field and `holding()` compares that field with `mycpu()`, so a spinlock is held by a hart rather than by a process.

## tp: which hart am I? {#tp}

Every use of `cpus` starts with the hart's own number:

```c id="cpuid-up"
// Must be called with interrupts disabled,
// to prevent race with process being moved
// to a different CPU.
int
cpuid()
{
  int id = r_tp();
  return id;
}

// Return this CPU's cpu struct.
// Interrupts must be disabled.
struct cpu *
mycpu(void)
{
  int id = cpuid();
  struct cpu *c = &cpus[id];
  return c;
}
```

Lines from [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L61-L79).

The ID is in the M-mode CSR `mhartid`, and reading it in S-mode raises an illegal-instruction exception. So `start()` copies it into `tp` while the hart is still in M-mode ([tp: remembering the hart's ID](/xv6-boot-entry-and-start#tp)), and `cpuid()` is then a single register move. `tp` is the thread pointer of the RISC-V calling convention. Compilers never use it for ordinary variables, and the kernel has no thread-local storage, so no compiled kernel code writes it.

<Quiz id="q1" />

### tp while user code runs {#tp-user}

User code is another matter. In U-mode `tp` is an ordinary register that a program may load with anything, and a C library with thread-local variables points it at the current thread's data. So the hart ID cannot stay in `tp` while user code runs, and the trap path restores it on every trap. Before each return to user mode, `prepare_return()` records the hart's ID in the process's trapframe, next to the other values the next trap will need:

```c id="prepare-return-tp-up"
  p->trapframe->kernel_satp = r_satp();         // kernel page table
  p->trapframe->kernel_sp = p->kstack + PGSIZE; // process's kernel stack
  p->trapframe->kernel_trap = (uint64)usertrap;
  p->trapframe->kernel_hartid = r_tp(); // hartid for cpuid()
```

Lines from [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L116-L119).

`userret` then loads the user's own `tp` from the trapframe, at offset 64, along with the other user registers. At the next trap, `uservec` saves the user's `tp` at that same offset and loads the hart ID from `kernel_hartid`, at offset 32:

```asm id="uservec-tp-up"
        # save the user registers in TRAPFRAME
        # ...
        sd tp, 64(a0)
        # ...
        # make tp hold the current hartid, from p->trapframe->kernel_hartid
        ld tp, 32(a0)
```

Lines from [`uservec`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L39-L79).

Figure 3 follows a process that moves from hart 0 to hart 1.

![Two lanes, hart 0 on the left and hart 1 on the right, with the process's trapframe in the middle and time running down. On hart 0, prepare_return writes kernel_hartid = 0 into the trapframe; userret loads tp from the trapframe's tp slot, so the process runs in user mode with tp = 0x1234; at the next trap uservec saves 0x1234 into the tp slot and sets tp = 0 from kernel_hartid. The process then sleeps in the kernel and hart 1 resumes it. On hart 1, prepare_return writes kernel_hartid = 1, the process runs in user mode with tp = 0x1234 again, and its next trap on hart 1 sets tp = 1.](figures/tp-trip.svg)

*Figure 3. The hart ID leaves `tp` while user code runs and comes back from the trapframe at every trap. A move to another hart happens inside the kernel, where `prepare_return()` records the new ID.*

The saved ID is still right when the next trap comes. A process in user mode runs on the hart that executed its `sret`, and a trap is taken where it happens, so the trap arrives on the hart whose ID `prepare_return()` stored. A process changes harts only inside the kernel, and the new hart runs `prepare_return()` before returning to user mode, overwriting `kernel_hartid` with its own ID.

This user program tests the round trip. It loads `0x1234` into `tp`, makes 1000 system calls, sleeps for 3 ticks, during which any hart may pick it up, and reads `tp` again:

```c title="tpkeep.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  uint64 mine = 0x1234, now;

  asm volatile("mv tp, %0" : : "r"(mine)); // tp is a user register too
  for (int i = 0; i < 1000; i++)
    getpid();                              // 1000 traps into the kernel
  pause(3);                                // sleep; may wake on another hart
  asm volatile("mv %0, tp" : "=r"(now));
  printf("tp = 0x%lx\n", now);
  exit(0);
}
```

Added to the user programs and run on three harts, it prints:

```text id="tpkeep-out"
$ tpkeep
tp = 0x1234
```

Every one of those traps ran the kernel with a hart ID in `tp`, and every return handed the program its own value back.

<Quiz id="q2" />

## Staying on one hart while using mycpu() {#one-hart}

The number `cpuid()` returns stays true only while the code stays on that hart. Kernel code with interrupts on can be interrupted by the timer, give up the hart in `yield()` and be resumed by another hart. Take a kernel thread on hart 1 that calls `mycpu()` and keeps the result, `&cpus[1]`. A timer interrupt arrives, the thread yields, and hart 2 resumes it. If the thread now writes `noff` through the pointer it kept, it changes hart 1's count while hart 1 runs something else. That is why the comments on `cpuid()` and `mycpu()` require interrupts to be off.

`myproc()` is the one any kernel code may call:

```c id="myproc-up"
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

Full function: [`myproc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L82-L90).

It turns interrupts off around the two lines that need the hart, and it returns a process pointer, which stays correct wherever the process runs later. A `struct cpu` pointer is good only on the hart that produced it ([mycpu() and myproc()](/xv6-struct-proc#mycpu) draws the failure).

Interrupts are per-hart state too: the enable bit `SIE` sits in each hart's own `sstatus`, which is why `noff` and `intena` live in `struct cpu`. `push_off()` clears this hart's `SIE` before it calls `mycpu()`, and `pop_off()` turns interrupts back on when `noff` drops to 0 and `intena` says they were on before. A hart that holds two spinlocks has `noff` equal to 2, and only the second `release()` turns its interrupts back on.

The two fields describe a hart, but the code that changes them runs in kernel threads, and a kernel thread can move. `sched()` carries the thread's own `intena` across a switch:

```c id="sched-intena-up"
  intena = mycpu()->intena;
  swtch(&p->context, &mycpu()->context);
  mycpu()->intena = intena;
```

Lines from [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L494-L496).

The local variable lives on the thread's kernel stack and travels with it. When the thread runs again, perhaps on another hart, it stores the value into the entry of the hart it is on now, calling `mycpu()` afresh. `noff` needs no saving: `sched()` panics unless `noff` is exactly 1, meaning only `p->lock` is held, and the scheduler on the other side of `swtch()` holds that same single lock ([the checks in sched()](/xv6-scheduler-and-swtch#sched)).

The same move is why no kernel path saves `tp`. `swtch()` saves only `ra`, `sp` and `s0` to `s11`, so a thread resumed on hart 2 finds hart 2's ID in `tp`. `kernelvec` leaves `tp` out of both its saves and its restores, with the comment "not tp (contains hartid), in case we moved CPUs": a timer interrupt in kernel code may `yield()`, and the trap may return on another hart ([kernelvec](/xv6-device-interrupts-and-kerneltrap#kernelvec)).

<Quiz id="q3" />

<Quiz id="q4" />

## Per-CPU data needs no lock {#no-locks}

`cpus` is a global array that any hart could index, yet no lock protects it. A lock is needed when two harts may access the same memory at the same time and at least one of them writes. Only hart $i$ reads or writes `cpus[i]`, so there is nothing to exclude. This is the **per-CPU pattern**: give each hart its own copy of some state, let only the owner touch it, and the common path needs no lock. It rests on the last two sections: code must know which entry is its own (`tp`), and it must not move to another hart between finding the entry and using it (interrupts off).

Counting context switches shows the difference. With one shared counter, every hart that switches must take a lock around `total_switches++`. With a per-hart array `int switches[NCPU]`, each hart executes `switches[cpuid()]++` with interrupts off and no lock, and a rare reader adds up the 8 entries. The reader races with the owners' increments. In C a race is well defined only if both sides are atomic accesses, so the owner increments with a relaxed atomic load and store (as the only writer, it gets the same `lw`, `addi` and `sw`) and the reader loads each entry with `__atomic_load_n()` and `__ATOMIC_RELAXED`. The sum may be slightly out of date, which is fine for statistics.

Not everything can be per-CPU. Any hart may need to allocate a page, open a file or wake a sleeping process, so the free page list, `proc[]`, the buffer cache, the inode table and the file table are shared and locked.

**Cache-line bouncing.** A lock costs more than its instructions. Each hart has its own cache, and the coherence protocol lets only one cache at a time hold a line in a writable state ([MESI](/a-primer-on-cache-coherence-protocols#mesi)). A spinlock's `locked` word is written by every hart that acquires it, so its line moves from cache to cache, and every move is a miss. The same happens to private data that shares a line. With 64-byte lines, `int switches[8]` takes $8 \times 4 = 32$ bytes and usually sits in a single line, so the eight private counters bounce exactly like one shared counter. This is **false sharing** ([false sharing](/a-primer-on-cache-coherence-protocols#false-sharing)), and the cure is to give each hart's counter a line of its own, for example by padding every entry to 64 bytes. Figure 4 shows both cases.

![Three panels, each with the caches of hart 0, hart 1 and hart 2. Top, a shared lock: the line holding the lock word is valid only in the cache of the hart that acquired last, here hart 2, and invalid in the others; arrows show it moving from hart 0's cache to hart 1's and on to hart 2's, one miss per acquire. Middle, int switches[8]: the eight 4-byte counters fill 32 bytes of one 64-byte line, and harts 0, 1 and 2 each write their own counter, so the whole line still moves between their caches. Bottom, padded counters: each hart's counter sits in a 64-byte line of its own, which stays in that hart's cache.](figures/cache-bounce.svg)

*Figure 4. A line written by several harts moves between their caches. Per-hart data avoids that only when each hart's part has a line of its own.*

xv6 does not pad `cpus`. Each entry is 128 bytes, two lines' worth, but nothing aligns the array to a line boundary, so the end of one entry may share a line with the start of the next, putting hart $i$'s `noff` beside hart $i+1$'s `proc`. QEMU does not model caches, so the cost never shows there; kernels for real machines align hot per-CPU data to cache lines.

<Quiz id="q5" />

## What an idle hart does {#idle}

Each hart's scheduler looks up its `struct cpu` once and keeps the pointer for the whole loop:

```c id="scheduler-up"
void
scheduler(void)
{
  struct proc *p;
  struct cpu *c = mycpu();

  c->proc = 0;
  for (;;) {
    intr_on();
    intr_off();
    int found = 0;
    for (p = proc; p < &proc[NPROC]; p++) {
      acquire(&p->lock);
      if (p->state == RUNNABLE) {
        // ...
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

Keeping `c` is safe because the scheduler thread is the one kernel thread that never moves: it runs on its hart's own slice of `stack0`, and its registers are saved only in that hart's `c->context`. All harts scan the same `proc[]`, and when two reach the same `RUNNABLE` process, `p->lock` decides: the first to acquire it marks the process `RUNNING`, and the other finds `RUNNING` and moves on. A process therefore runs on at most one hart at a time, which the TLB argument below relies on.

When a whole scan finds nothing, the hart executes `wfi`, wait for interrupt, and stops until an interrupt enabled in its own `sie` becomes pending. The global enable `sstatus.SIE` does not matter for waking, so the hart can wait with interrupts off, as it does here after `intr_off()`; the next round's `intr_on()` then takes the interrupt and the scan runs again ([wfi](/riscv-privilege-levels#wfi)). The specification also lets `wfi` return early for no reason, which costs only an extra scan.

Two kinds of event wake an idle xv6 hart:

- its own timer interrupt. `clockintr()` asks for the next one 1000000 counts of the `time` register ahead, and QEMU's virt machine counts at 10 MHz, so an idle hart wakes every $1000000 / 10^7 = 0.1$ seconds;
- a UART or disk interrupt. Every hart enabled both sources in its PLIC context in `plicinithart()`, so the PLIC signals all of them; the first hart to claim the interrupt handles it, and the others claim 0 and find nothing to do.

No hart ever wakes another. Suppose a writer on hart 0 [wakes a pipe reader](/xv6-pipes#pipewrite) while harts 1 and 2 wait in `wfi`. The reader becomes `RUNNABLE` at once, but nothing tells the waiting harts, so it runs when some hart next scans the table: hart 0 when the writer sleeps or its time slice ends, or hart 1 or 2 at its next timer interrupt, up to 0.1 seconds later. The site's [tour of one scheduler per hart](https://xv6.jyotiprakash.org/tours/12-one-scheduler-per-hart.html) steps through this loop on three harts.

## Inter-processor interrupts, and why xv6 sends none {#ipi}

An **inter-processor interrupt** (IPI) is an interrupt that one hart raises on another. On RISC-V the basic mechanism is the CLINT's `msip` registers, one 32-bit word per hart at address $\texttt{0x2000000} + 4h$ for hart $h$ on QEMU's virt machine. Hart 2's register is at $\texttt{0x2000000} + 4 \times 2 = \texttt{0x2000008}$. Storing 1 there sets the machine software-interrupt pending bit in hart 2's `mip`, and storing 0 clears it ([software interrupts through msip](/riscv-timers-clint-and-sstc#msip)). That is a machine-level interrupt, taken in M-mode, so an S-mode kernel needs M-mode code to pass it on. Under OpenSBI the kernel calls the SBI's IPI function ([the SBI extensions](/riscv-boot-sbi-and-device-trees#sbi-extensions)); the firmware writes the target's `msip`, and on the target it sets `SSIP`, which arrives in S-mode as a supervisor software interrupt, `scause` code 1.

Kernels use IPIs for three jobs: waking an idle hart when work arrives for it, asking another hart to run a function (to stop at a panic, for example), and flushing another hart's TLB. xv6 does none of them with an interrupt. Its memory layout defines the CLINT:

```c id="clint-up"
// core-local interrupt controller (CLINT)
#define CLINT_BASE  0x02000000L
#define CLINT(hart) (CLINT_BASE + (hart) * 4)
```

From [`kernel/memlayout.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/memlayout.h#L28-L30).

Nothing uses these macros. [`kvmmake()`](xv6:kernel/vm.c#kvmmake) leaves the CLINT out of the kernel page table, `start()` enables only external and timer interrupts in [`sie`](xv6:kernel/start.c#L33), and `devintr()` recognises only `scause` codes 9 and 5, supervisor external and timer ([devintr() decodes scause](/xv6-device-interrupts-and-kerneltrap#devintr)). A supervisor software interrupt would stay pending for ever. Sending one would need all three changed, plus M-mode code or firmware to forward it.

Each of the three jobs is covered another way.

- **Waking an idle hart.** The idle hart's own timer wakes it, at a cost of up to 0.1 seconds of delay.
- **Stopping the other harts at a panic.** `panic()` sets a flag once its message is out, and any other hart that then prints from the kernel (`printk()` or a console echo, both through `uartputc_sync()`) spins there for ever ([flags that publish nothing](#ordering)). User programs' output goes through `uartwrite()`, which does not test the flag. The goal is a readable panic message; a hart that never prints from the kernel keeps running.
- **Flushing another hart's TLB.** xv6 never needs to, for the reasons in the next section.

Figure 5 sets the pipe example of the previous section beside a kernel that has IPIs.

![Two panels. Top, xv6: hart 0 calls wakeup() and makes a reader RUNNABLE while hart 1 waits in wfi; the words no IPI stand between them. Hart 1's own timer fires up to 0.1 s later, and its scan finds the reader. Bottom, a kernel with IPIs under OpenSBI: hart 0 calls wakeup() and asks the SBI to send an IPI; the firmware stores 1 into hart 1's msip register in the CLINT; on hart 1 the firmware clears msip and sets SSIP; hart 1 traps in S-mode with scause code 1, and its scheduler finds the reader at once.](figures/ipi-path.svg)

*Figure 5. xv6 has no path from one hart to another, so a waiting hart learns of new work only at its next timer tick. With an IPI, the waking hart rings the target's doorbell through M-mode.*

<Quiz id="q6" />

## Why xv6 needs no TLB shootdown {#shootdown}

Each hart caches translations in its own TLB, and `sfence.vma` flushes only the TLB of the hart that executes it ([the forms of sfence.vma](/riscv-satp-tlb-and-page-faults#sfence-forms)). A kernel that removes or changes a mapping that another hart may have cached must make that hart flush too, usually by sending it an IPI and waiting for its answer. This handshake is a **TLB shootdown**. Linux performs one, for example, when a multithreaded program unmaps memory while its threads run on several harts.

xv6 never performs one. `sfence.vma` appears in two places only: in `kvminithart()`, which each hart runs once at boot, and in the trampoline, on both sides of each write of `satp`. The return path is typical:

```asm id="userret-up"
userret:
        # usertrap() returns here, with user satp in a0.
        # return from kernel to user.

        # flush icache, in case this is the first time
        # we're running this proc on this hart.
        fence.i

        # switch to the user page table.
        sfence.vma zero, zero
        csrw satp, a0
        sfence.vma zero, zero
```

Lines from [`kernel/trampoline.S`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L101-L112).

Four facts together cover every mapping the kernel ever changes.

1. **The kernel page table never changes after boot.** Hart 0 builds it in `kvmmake()` before it sets `started`, including the kernel stacks of all 64 process slots, and `kvmmap()` is ["only used when booting"](xv6:kernel/vm.c#L56). A cached kernel translation stays correct for ever.
2. **A user page table is in `satp` on at most one hart at a time**, the one running its process, because a process runs on at most one hart.
3. **Every `satp` switch flushes the hart's whole TLB.** `uservec` executes `sfence.vma zero, zero` before and after installing the kernel's table, and `userret` does the same around the user's. A hart drops a process's user translations as the process traps in, and flushes again before it runs the user code of any process.
4. **The kernel never reaches memory through user mappings.** `copyin()` and `copyout()` walk the user page table in software and copy through the kernel's direct map ([two page tables, one pointer](/xv6-copyin-and-copyout#two-page-tables)), so kernel code never puts a user translation into a TLB.

Take `sbrk(-4096)`, which shrinks a process by one page, as in Figure 6. The process traps into the kernel on, say, hart 1, whose `uservec` flushes its TLB. `uvmunmap()` clears the page's PTE, and the page goes back on the free list, where a process on hart 2 may get it at once. No hart can still translate the old address: the process runs nowhere else, every hart that ran it earlier flushed when it trapped in there, and hart 1 flushed in `uservec` and flushes again in `userret`.

![Three columns for hart 0, hart 1 and hart 2, each with its TLB. Hart 0's and hart 2's TLBs hold no entry for P's page, because P last left those harts by a trap whose uservec flushed them; hart 1 runs P. Four numbered steps follow. Step 1: P calls sbrk(-4096) on hart 1, and the trap runs uservec, which flushes hart 1's TLB. Step 2: uvmunmap() clears the PTE of P's last page and kfree() puts the page on the free list. Step 3: kalloc() on hart 2 gives the page to another process, Q, and no hart can reach it through P's old address. Step 4: userret on hart 1 flushes again before P returns to user mode.](figures/shootdown.svg)

*Figure 6. Shrinking a process by one page. Only the hart running the process could hold its translations, and that hart flushed on the way into the kernel.*

The argument breaks exactly where real kernels need shootdowns: threads that share one page table on several harts at once, kernel mappings that change while the system runs, and address-space identifiers (ASIDs), which let a TLB keep a process's translations across switches. Adding any of the three to xv6 would bring the need for IPIs with it.

<Quiz id="q7" />

## How a value crosses from one hart to another {#ordering}

Shared memory alone does not carry a value safely between harts. Under RISC-V's memory model, RVWMO, one hart's accesses to different addresses may become visible to other harts out of program order, and the compiler may reorder them too ([RVWMO](/riscv-loads-stores-and-memory-ordering#rvwmo)). The standard test is message passing, at the top of Figure 7. Hart 0 stores 42 into `data` and then 1 into `flag`; hart 1 waits until it reads 1 from `flag` and then reads `data`. With plain loads and stores, hart 1 may read 0.

The cure is a release store paired with an acquire load. When an acquire load returns the value that a release store wrote, everything the writing hart did before the release is visible to the reading hart after the acquire ([the aq and rl bits](/riscv-atomics-lr-sc-and-amos#aq-rl)). xv6 moves data between harts in exactly two ways, and both use this pair.

**The boot flag.** Hart 0 publishes the whole kernel with one release store, and the other harts wait with acquire loads:

```c id="started-up"
    userinit();         // first user process

    __atomic_store_n(&started, 1, __ATOMIC_RELEASE);
  } else {
    while (__atomic_load_n(&started, __ATOMIC_ACQUIRE) == 0)
      ;
```

Lines from [`kernel/main.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/main.c#L31-L36).

Once a hart's acquire load reads 1, everything hart 0 built, from the page table to the first process, is visible to it ([the waiting harts](/xv6-main-and-the-other-harts#started) shows the instructions).

**Spinlocks.** Everything else the harts share is guarded by a spinlock, and a spinlock is the same pair. `acquire()` sets `locked` with an atomic swap that has acquire ordering, `amoswap.w.aq`, and `release()` clears it with a release store, `fence rw,w` followed by `sw` ([how acquire and release order memory](/xv6-spinlocks#ordering)). Whatever a hart wrote inside a critical section is visible to the next hart that takes the same lock.

The most important case is a process moving between harts (Figure 7, bottom). Process P yields on hart 0: `swtch()` saves P's registers in `p->context` while `p->lock` is held, and hart 0's scheduler then releases the lock. Later hart 1's scheduler acquires `p->lock`, finds P `RUNNABLE`, and its `swtch()` loads `p->context` and continues on P's kernel stack, both written on hart 0. Hart 1 sees those values because its acquire read the value written by hart 0's release. Without that ordering, P could resume with registers left from an older switch.

![Three panels. Top, plain loads and stores: hart 0 stores data = 42 and then flag = 1; hart 1 waits until flag == 1 and then reads data. A note says flag may become visible first, so r may be 0. Middle, release and acquire: hart 0 stores data = 42 and then does a release store of flag = 1; an arrow leads to hart 1's acquire load that reads 1, after which r = data gives 42; a note says everything above the release is visible below the acquire. Bottom, in xv6: P yields on hart 0 and swtch saves its registers, hart 0's scheduler releases p->lock, hart 1's scheduler acquires p->lock, and swtch loads p->context, written on hart 0, so P runs on hart 1.](figures/message-passing.svg)

*Figure 7. Message passing. A release store paired with an acquire load that reads its value makes everything before the release visible after the acquire. Every handoff of `p->lock` between harts follows this pattern.*

**Flags that publish nothing.** A few flags are read without a lock, and none of them carries other data with it. The clearest pair stops console output after a panic:

```c id="panic-up"
void
panic(char *s)
{
  panicking = 1;
  printk("panic: ");
  printk("%s\n", s);
  panicked = 1; // freeze uart output from other CPUs
  for (;;)
    ;
}
```

Full function: [`panic()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/printk.c#L137-L146).

Both are `volatile int`. Any hart that then prints from the kernel finds `panicked` set in [`uartputc_sync()`](xv6:kernel/uart.c#uartputc_sync) and spins for ever. Nothing is published along with the flag, so it does not matter exactly when another hart sees it; `volatile` only makes every test read memory again and orders nothing between harts. The [`first` flag in `forkret()`](/xv6-first-process#first-flag) is a plain `static int` and is safe for a different reason: only the first process ever finds it set, and every later process reaches `forkret()` through a `p->lock` handoff, which orders the write before the read.

**Instruction fetch.** The `fence.i` at the top of `userret` handles the last cross-hart effect. When `kexec()` writes a program's instructions into memory, a hart that later runs the process may still fetch stale bytes: a hart's instruction fetch is guaranteed to see stores visible to it only after that hart executes `fence.i` ([fence.i](/riscv-csrs-fence-i-and-the-extension-landscape#fence-i)). The lock handoff makes the new bytes visible to the next hart as data, and `fence.i` on that hart lets its instruction fetch catch up. Any hart may be the first to run a process after `exec`, so xv6 executes `fence.i` on every return to user mode. The site's [tour of memory ordering across harts](https://xv6.jyotiprakash.org/tours/19-memory-ordering-across-harts.html) follows these paths through the code.

<Quiz id="q8" />

> [!DEEPER] Going deeper
> **Full fences in older xv6.** The xv6 that the RISC-V book describes ends hart 0's setup with `__sync_synchronize(); started = 1;` and has the other harts spin on a plain load followed by another `__sync_synchronize()`. A full fence on each side gives the same guarantee as the release-acquire pair, at the price of ordering more than the handshake needs. The spinlocks of that version are built the same way, from `__sync_lock_test_and_set` and `__sync_lock_release` with full fences.
>
> **Per-CPU data in Linux.** Linux keeps the same rule as `mycpu()`: its `__this_cpu` operations may be used only with preemption off, and the `this_cpu` forms make themselves safe, either because they compile to a single instruction that a move cannot split or because the generic version disables interrupts around the access, which also guards against an interrupt handler on the same CPU. Linux places each CPU's per-CPU variables in an area of its own, and on RISC-V it keeps a pointer to the current task in `tp`, with the task recording the number of the CPU it runs on.
>
> **Reading the code online.** xv6, line by line, has pages for [cpuid()](xv6:kernel/proc.c#cpuid), [mycpu()](xv6:kernel/proc.c#mycpu) and [scheduler()](xv6:kernel/proc.c#scheduler), and a concept page on [scheduling on several harts](xv6:concept/multiprocessor-scheduling).

## Lab: runs and idle waits per hart {#lab}

This lab adds two per-hart counters to `struct cpu` and watches every hart's scheduler at work, on your checkout of the series' commit.

**Read.** In [scheduler()](xv6:kernel/proc.c#scheduler), find the line after `swtch()` returns and the `wfi`. [procdump()](xv6:kernel/proc.c#procdump), the handler of Ctrl-P, reads `proc[]` without any lock, so that it works even on a stuck machine.

**Change.** Add two fields to `struct cpu`: `nrun` counts the processes the hart's scheduler has run, and `nidle` counts the times it found nothing and waited.

```diff id="percpu-h-diff"
--- a/kernel/proc.h
+++ b/kernel/proc.h
@@ -24,6 +24,8 @@
   struct context context; // swtch() here to enter scheduler().
   int noff;               // Depth of push_off() nesting.
   int intena;             // Were interrupts enabled before push_off()?
+  int nrun;               // Processes this hart has run.
+  int nidle;              // Times this hart found nothing and waited.
 };
 
 extern struct cpu cpus[NCPU];
```

The scheduler increments them,

```diff id="percpu-c-diff"
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -458,12 +458,14 @@
         // Process is done running for now.
         // It should have changed its p->state before coming back.
         c->proc = 0;
+        c->nrun++;
         found = 1;
       }
       release(&p->lock);
     }
     if (found == 0) {
       // nothing to run; stop running on this core until an interrupt.
+      c->nidle++;
       asm volatile("wfi");
     }
   }
```

and `procdump()` prints one line for every hart that has counted something:

```diff id="percpu-dump-diff"
@@ -690,6 +692,9 @@
   char *state;
 
   printk("\n");
+  for (int i = 0; i < NCPU; i++)
+    if (cpus[i].nrun + cpus[i].nidle > 0)
+      printk("hart %d: %d runs, %d idle\n", i, cpus[i].nrun, cpus[i].nidle);
   for (p = proc; p < &proc[NPROC]; p++) {
     if (p->state == UNUSED)
       continue;
```

Each counter is incremented only by its own hart's scheduler, through the `c` it looked up at the start, so `c->nrun++` needs neither a lock nor an atomic instruction. `procdump()` reads every entry while the owners may be incrementing. Strictly, in C that is a data race, which xv6 accepts in `procdump()` for `proc[]` as well; a printed value can be slightly out of date.

**Run.** Add the program below as `user/spin.c` and `$U/_spin\` to `UPROGS` in the `Makefile`. It forks three children that each count to 100 million and waits for them. Boot with `make qemu`, run `spin` once, and press Ctrl-P at the prompt.

<details><summary>Full program</summary>

```c title="spin.c"
#include "kernel/types.h"
#include "user/user.h"

// Three children each count to 100 million; the parent waits for them.
int
main(void)
{
  for (int i = 0; i < 3; i++) {
    if (fork() == 0) {
      volatile uint64 x = 0;
      for (uint64 j = 0; j < 100000000; j++)
        x += j;
      exit(0);
    }
  }
  for (int i = 0; i < 3; i++)
    wait(0);
  printf("spin: 3 children done\n");
  exit(0);
}
```

</details>

**Observe.** One line per hart appears above the usual process list.

> [!REALRUN] On a real machine
> The patched kernel on three harts under QEMU, after one `spin` and a Ctrl-P:
>
> ```text id="percpu-out"
> $ spin
> spin: 3 children done
> $ 
> hart 0: 15 runs, 68 idle
> hart 1: 31 runs, 46 idle
> hart 2: 12 runs, 29 idle
> 1 sleep  init
> 2 run    sh
> ```
>
> The counts change from run to run. Every hart has run processes, so each scheduler took some of the work, and every hart has waited in `wfi`, both during the boot and while the shell waited for input. The shell shows as `run` because Ctrl-P arrived just after the prompt, before the shell had gone to sleep in `read()`.

**Check.** Leave the machine alone at the prompt for about ten seconds and press Ctrl-P again. Which counts grow, and by roughly how much? Then boot with `make qemu CPUS=1` and repeat the experiment: what changes in the listing?

> [!SOLUTION] Show solution
>
> 1. While nothing runs, the `runs` counts stay where they were. `init` and the shell sleep, and Ctrl-P is handled inside the UART interrupt without waking the shell.
> 2. The `idle` counts grow. An idle hart wakes at every timer interrupt, rescans the table, finds nothing and waits again, so each hart adds about one idle wait per tick:
>
>    $$
>    \frac{10\ \text{s}}{0.1\ \text{s}} = 100 \text{ idle waits per hart.}
>    $$
>
>    A keystroke can add one more on each hart, since the PLIC signals all of them.
> 3. With one hart only the `hart 0` line appears, and it carries all the runs. While `spin`'s children compute, that hart is never idle, and the three children share it one time slice at a time.

The [next chapter](/xv6-labs-system-calls-and-scheduling) turns from reading the kernel to changing it: a new system call and a new scheduler, both of which must work on every hart at once.
