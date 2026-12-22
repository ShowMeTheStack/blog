---
title: "The Dance of Privilege I: Three Stacks, Two Page Tables and Every Transition"
slug: "xv6-stacks-page-tables-and-transitions"
date: "2026-12-22"
updated: "2026-12-22"
description: "At every instant an xv6 hart runs at one privilege level, on one stack, under one page table. This chapter maps the eight transitions that change them, follows a system call, a device interrupt and a timer tick through all three, and lists every combination that actually occurs."
tags: [xv6, risc-v, traps, stacks, page-tables, trampoline, sstc, kernel]
series: "xv6"
series_order: 19
teaches: [xv6-transition-map, xv6-three-stacks, xv6-two-page-tables, xv6-master-invariant, xv6-combinations-table, xv6-syscall-state-trace, xv6-trampoline-mixed-states]
mentions: [m-s-u-modes, mode-switch-vs-context-switch, user-kernel-mode-crossing, m-mode-timer-relay]
prerequisites: [xv6-sleep-and-wakeup, riscv-trap-entry-and-return]
merged_from: []
---

An xv6 hart is always somewhere. It runs at one privilege level, its `sp` register points into one stack, and its `satp` register names one page table. Most mistakes in reasoning about trap code, and many interview questions about xv6, come down to getting one of these three wrong. The earlier chapters followed one path at a time: [the trampoline](/xv6-trampoline-and-uservec), [usertrap() and the return](/xv6-usertrap-and-return), [interrupts](/xv6-device-interrupts-and-kerneltrap) and [the scheduler](/xv6-scheduler-and-swtch). This chapter puts all of them on one map. It names the eight transitions that move a hart from one state to another, follows a system call, a device interrupt and a timer tick through every state, and ends with the complete list of combinations that occur. A small patch at the end makes the kernel report its own position.

**Prerequisites:** [sleep and wakeup](/xv6-sleep-and-wakeup), the last chapter of the scheduling part, and [Traps II](/riscv-trap-entry-and-return#entry-stack) for what the hardware does on a trap and on `sret`. The general difference between a mode switch and a context switch is explained in [the chapter on process states](/process-states-pcb-and-context-switch#mode-vs-context); here it becomes exact for one kernel.

## The eight transitions {#transition-map}

A transition is an event that changes at least one of three things: the privilege level, the stack or the page table. xv6 has eight kinds, numbered T1 to T8 in this series. Figure 1 draws them between user mode (U), supervisor mode (S) and machine mode (M).

![Three horizontal bands. At the top, M-mode holds _entry and start(). In the middle, the S-mode band holds two boxes: the scheduler on the hart's stack0 slice on the left, and a process's kernel thread on its kernel stack on the right. At the bottom, U-mode holds user code. A dotted arrow T8, mret, runs from M-mode down to the scheduler side. A thick arrow labelled T1 to T4 runs up from user code to the kernel thread, and a thin arrow T5, sret, runs back down. Two dashed arrows T6, swtch, connect the two S-mode boxes. Each S-mode box has a small loop labelled T7. Four green letters mark moves outside the eight: A next to T5, B and C under the scheduler box, D next to the scheduler's T7 loop; a legend below explains them.](figures/transition-map.svg)

*Figure 1. The eight transitions of a running xv6 kernel, and the four moves outside them (A to D).*

- **T1, system call (U to S).** User code executes `ecall`. The hart enters S-mode at the address in `stvec`, which is `uservec` in the trampoline, and `usertrap()` sees `scause` 8 and calls `syscall()`.
- **T2, exception (U to S).** A user instruction faults and enters the same way. `usertrap()` gives load and store page faults (`scause` 13 and 15) to [`vmfault()`](/xv6-user-address-space#vmfault), which maps the page when it belongs to heap that was grown lazily, and the faulting instruction then runs again. Any other exception, an illegal instruction for example, prints `usertrap(): unexpected scause` and marks the process as killed.
- **T3, device interrupt (U to S).** The PLIC raises a supervisor external interrupt. `devintr()` claims it and calls `uartintr()` or `virtio_disk_intr()`.
- **T4, timer interrupt (U to S).** The `time` counter has reached `stimecmp`, and the Sstc extension delivers a supervisor timer interrupt directly to S-mode. `devintr()` calls `clockintr()` and returns 2, and `usertrap()` calls `yield()`.
- **T5, return to user space (S to U).** `prepare_return()` sets `stvec`, the kernel fields of the trapframe, `sstatus` and `sepc`. `usertrap()` then returns the user `satp` value into `userret`, which switches page tables, restores the user registers and executes `sret`.
- **T6, context switch (S to S).** `swtch()` saves one kernel thread's `ra`, `sp` and `s0` to `s11` and loads another's. It moves the hart between a process's kernel stack and the scheduler's stack and changes neither the privilege level nor the page table.
- **T7, kernel trap (S to S).** An interrupt arrives while the hart is already in S-mode. `stvec` then points at `kernelvec`, which saves registers on the current stack, calls `kerneltrap()`, restores them and executes `sret`. An exception in S-mode arrives the same way, and `kerneltrap()` panics, because a fault in the kernel is a bug.
- **T8, boot (M to S).** Once per hart, `start()` sets the previous-privilege field `mstatus.MPP` to S and `mepc` to the address of `main`, then executes `mret`.

T1 to T4 enter through the same door, `uservec` and `usertrap()`, and all four leave through T5. They differ in the branch that `usertrap()` takes on `scause` and in what happens to the saved user program counter. A system call adds 4 to it, so that the program resumes after the `ecall`. An interrupt leaves it alone, so the interrupted instruction runs when the process resumes, and a handled page fault leaves it alone so that the faulting instruction is tried again.

A process does not always come back through T5. When it calls `exit`, or when `usertrap()` finds it killed, `kexit()` makes it a zombie and calls `sched()`. That is a T6 from which the process never returns.

The eight describe a kernel that is up and running. Four more moves complete the picture, marked A to D in Figure 1: a new process's first return to user mode, paging turned on during boot, `main()` turning into the scheduler, and a kernel trap that lands on a stack belonging to no process. The [section on these moves](#outside-moves) explains each. Machine mode appears only at boot. `start()` delegates every exception and interrupt to S-mode, and the timer reaches S-mode through Sstc, so after T8 a hart never enters M-mode again.

<Quiz id="q1" />

## Three stacks {#three-stacks}

Every C function needs a stack, so at each moment the question is whose stack the hart is using. xv6 has three kinds.

**The user stack.** `kexec()` gives a program one page of stack (`USERSTACK` is 1) directly above its text and data. Below it sits a guard page whose entry lacks `PTE_U`, so a user stack overflow faults instead of overwriting data, and the heap grows upward above the stack. [The user address space](/xv6-user-address-space#guard) reads this stack and its guard page. The user stack exists only in the user page table. The kernel does not run on it and does not use the user's `sp` as a pointer; when it needs user memory, it calls `copyin()` or `copyout()`, which walk the user page table.

**A process's kernel stack.** Each of the 64 slots of the process table has one page of kernel stack. `proc_mapstacks()` allocates all of them at boot, while `kvmmake()` builds the kernel page table, as [kernel stacks and guard pages](/xv6-kernel-page-table#kstacks) showed.

The page belongs to its slot for the life of the system. `allocproc()` reuses it for every new process in the slot and only points the saved `sp` at its top. Slot `i` is mapped at `KSTACK(i)`, defined in [memlayout.h](xv6:kernel/memlayout.h#L52) as TRAMPOLINE − (i + 1) × 2 × 4096, so each slot takes two pages of address space, one mapped stack page and one unmapped guard page. Slot 0's stack starts 8192 bytes below the trampoline, slot 1's 16384 bytes below it, and slot 2's 24576 bytes below it. A kernel stack that overflows runs into the unmapped page beneath it and faults. This stack is in use whenever the kernel works for a process: in `usertrap()`, in every system call, in `yield()` and `sched()`, and in `forkret()`.

**The scheduler stack.** Each hart's scheduler runs on that hart's 4096-byte slice of `stack0`, an array in the kernel's data that [`_entry`](/xv6-boot-entry-and-start#entry) uses before any C code runs.

Hart `h` starts with `sp` = `stack0` + (h + 1) × 4096, the top of its own slice, because a RISC-V stack grows down. Hart 0 starts at `stack0` + 4096 and hart 2 at `stack0` + 12288. The same slice serves as the boot stack: `start()` and `main()` run on it, and `main()` ends by calling `scheduler()`, which never returns. From that call on, the boot stack is the hart's scheduler stack. `struct cpu` does not contain a stack. It holds `proc`, `context`, `noff` and `intena`, and `context.sp` records where the scheduler's stack pointer was when it last switched to a process.

Why does the scheduler need a stack of its own? A process's kernel stack belongs to that process. Once the process exits, its parent's `wait` frees the slot and a later `fork` reuses it, and when nothing is runnable there is no process stack to stand on at all. The scheduler needs a stack that stays valid while no process is running, which is the first of the reasons [the scheduler chapter](/xv6-scheduler-and-swtch#why-scheduler) gave for switching through it.

Two pages are often mistaken for stacks. The trampoline is one page of code, `uservec` and `userret`, mapped at the same virtual address in every page table. The trapframe is one page of data per process, where `uservec` saves the user registers. Neither is used through `sp`. Figure 2 puts the three real stacks side by side.

![Three columns. The left column, the user address space, shows from the bottom: text and data, a guard page without PTE_U, the one-page user stack, the heap above it, and at the top the trapframe and the trampoline; it is used by user code. The middle column, the top of the kernel address space, shows from the top: the trampoline page, an unmapped guard page, the kernel stack of slot 0, a guard page, the kernel stack of slot 1, a guard page, the kernel stack of slot 2, and so on down to slot 63, with the direct map of RAM far below; it is used for kernel work on behalf of one process. The right column shows the stack0 array in kernel data, divided into one page per hart, hart 0 at the bottom up to hart 7; it is used at boot and then by the scheduler.](figures/three-stacks.svg)

*Figure 2. The three stacks of one xv6 system. The user stack lives in each process's user page table, the kernel stacks are mapped high in the kernel page table with guard pages between them, and the scheduler stacks are the per-hart slices of stack0.*

<Quiz id="q2" />

## Two page tables {#two-page-tables}

Each process has its own user page table, `p->pagetable`. There is one kernel page table, `kernel_pagetable`, shared by every hart. A hart translates through exactly one table at a time, the one whose root `satp` names. The macro `MAKE_SATP` builds that value from the mode 8 (Sv39) in the top four bits and the physical page number of the root table, as [the satp chapter](/riscv-satp-tlb-and-page-faults#satp) describes.

The **user page table** maps text, data, the guard page, the stack and the heap upward from address 0. At its very top it maps two more pages, the trampoline in the highest page and the trapframe one page below it, both without `PTE_U`, so user code cannot touch them although they are in its table.

The **kernel page table** maps the devices and all of RAM at virtual address equal to physical address, the 64 kernel stacks below the trampoline, and the trampoline itself. It does not map the trapframe address. The kernel reaches a process's trapframe through `p->trapframe`, which holds the page's physical address and therefore works through the direct map of RAM.

Two physical pages are thus reachable from both tables, in different ways. The trampoline page is mapped at the same virtual address in both, and that is why the instructions that write `satp` live there: the next instruction fetch must succeed whichever table is in force. The trapframe page appears at the fixed address TRAPFRAME in each user table and at its physical address in the kernel table.

In the whole kernel, `satp` is written in four places:

1. `start()` writes 0 in M-mode, so that S-mode code at first runs without translation.
2. `kvminithart()` writes the kernel page table once per hart during boot.
3. `uservec` writes the kernel page table on every entry from user space.
4. `userret` writes a user page table on every return to user space.

After boot, every change of page table happens inside the trampoline.

> [!DEEPER] Going deeper
> **One table per process in Linux.** Linux on RISC-V and most other kernels map the kernel into the upper half of every process's address space, without the user bit. A system call then changes only the privilege level and the stack, because the kernel's addresses already translate. The kernel page-table isolation added against the Meltdown attack gives each process two tables on affected processors, a full one for the kernel and a user one that maps only a small kernel entry area, much like xv6's split and its trampoline, and pays for a page-table switch on every kernel entry and exit. xv6 keeps the two tables apart because it makes the user and kernel address spaces easy to read, and the trampoline is the only page that has to bridge them.

## Three questions about every instant {#master-invariant}

The two sections above give the rule that the rest of this chapter applies. At every instruction xv6 executes, three questions have definite answers: which privilege level the hart runs at, which stack `sp` points into, and which page table `satp` names. If you can answer all three for a line of code, you know what that line may safely do. It may call a function only if `sp` points into a mapped stack, it may follow a kernel pointer only under the kernel page table, and it may touch a user address directly only under that user's table.

The three answers do not change together. A trap changes only the privilege level, the program counter and a few CSR fields, so the first instructions of `uservec` run in S-mode with the user's `sp` and the user's page table. Software changes `sp` and `satp` afterwards, one instruction at a time. A fourth bit of state decides whether these in-between moments are safe: `SIE` in `sstatus`, which says whether an interrupt may arrive. The sections that follow track all of them through the common transitions.

## A system call, step by step {#syscall-steps}

The system call is the canonical round trip. Take process A calling `write(1, "hi", 2)`. Figure 3 shows the three lanes over eight steps, and the table says what the code does in each.

![A chart with three horizontal lanes, labelled mode, page table and stack, over eight numbered steps. The mode lane is U at step 1, S from step 2 to step 7, and U at step 8. The page-table lane is user at steps 1 and 2, changes to kernel late in step 3, stays kernel through step 6, changes back to user early in step 7, and is user at step 8. The stack lane is user at steps 1 and 2, changes to kernel in step 3 slightly before the page table does, stays kernel through step 6, and changes back to user in step 7 slightly after the page table does.](figures/syscall-lanes.svg)

*Figure 3. Mode, page table and stack during one system call. The page table and the stack change inside the trampoline, at steps 3 and 7, but not at the same instruction.*

| Step | Code | What happens |
|---|---|---|
| 1 | `write` stub | `li a7, SYS_write` and `ecall` |
| 2 | hardware | enters S-mode; sets `sepc`, `scause` = 8, SPP = U, clears SIE; jumps to `stvec` |
| 3 | `uservec` | saves user registers; loads the kernel `sp` and `tp`, then switches `satp` to the kernel table |
| 4 | `usertrap()` | `stvec` = `kernelvec`; saves `sepc`; adds 4; interrupts on |
| 5 | `sys_write()` | writes the bytes; result 2 in the trapframe's `a0` |
| 6 | `prepare_return()` | interrupts off; `stvec` = `uservec`; sets `sstatus`, `sepc` |
| 7 | `userret` | `fence.i`; switches `satp` to the user table, then restores the user registers, `a0` last |
| 8 | `sret` | `pc` = `sepc`; mode = SPP (U); SIE = SPIE |

At step 2 the hart is in S-mode with the user's page table and the user's `sp`. Software must do the rest, and `uservec` does it:

```asm id="uservec-up"
uservec:    
        # ...
        csrw sscratch, a0
        # ...
        li a0, TRAPFRAME
        # ...
        sd ra, 40(a0)
        sd sp, 48(a0)
        # ...
        ld sp, 8(a0)
        # ...
        ld tp, 32(a0)
        # ...
        ld t0, 16(a0)
        # ...
        ld t1, 0(a0)
        # ...
        sfence.vma zero, zero
        # ...
        csrw satp, t1
        # ...
        sfence.vma zero, zero
        # ...
        jalr t0
```

Full routine: [`uservec`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L22-L98).

The order is forced. TRAPFRAME is mapped only in the user page table, so `uservec` must save the user registers and read `kernel_sp`, `kernel_hartid`, `kernel_trap` and `kernel_satp` from the trapframe before it writes `satp`. After the switch it touches no data at all. The last instruction, `jalr t0`, jumps to `usertrap()` and leaves in `ra` the address of the instruction after it, which is the label `userret`. That is how a plain C `return` from `usertrap()` arrives back in the trampoline:

```c id="usertrap-tail-up"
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

Source: [the last lines of usertrap](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L84-L95), in [`usertrap()`](xv6:kernel/trap.c#usertrap).

`prepare_return()` turns interrupts off before it points `stvec` back at `uservec`, because from that moment until `sret` a trap would go to code that expects to come from user space. `userret` is the mirror image of `uservec`:

```asm id="userret-up"
userret:
        # ...
        fence.i
        # ...
        sfence.vma zero, zero
        csrw satp, a0
        sfence.vma zero, zero

        li a0, TRAPFRAME
        # ...
        ld ra, 40(a0)
        ld sp, 48(a0)
        # ...
        ld a0, 112(a0)
        # ...
        sret
```

Full routine: [`userret`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L101-L153).

This time the page table changes first, because the user registers are in the trapframe, which only the user table maps. The `fence.i` at the start makes the hart's instruction fetches see the latest contents of memory, in case this process last ran on another hart or its program was just loaded by `exec`. One system call therefore writes `satp` twice, executes `sfence.vma` four times and `fence.i` once. The site's tour of [the life of a system call](https://xv6.jyotiprakash.org/tours/05-life-of-a-system-call.html) walks the same path one line at a time.

<Quiz id="q3" />

## The trampoline's mixed states {#mixed-states}

Inside `uservec` and `userret`, the stack pointer and the page table do not change at the same instruction. Figure 4 lists the instructions where they change.

![Two short instruction lists, each with two state columns, satp and sp. On the way in, uservec: when the trap is taken, satp is user and sp is user; after csrw sscratch and the register saves, still user and user; after ld sp, 8(a0), satp is still user but sp holds the kernel stack address, a highlighted row; after the loads of tp, t0 and t1 and the first sfence.vma, the same; after csrw satp, t1, both are kernel; then jalr t0 enters usertrap(). On the way out, userret: after fence.i and sfence.vma both are kernel; after csrw satp, a0, satp is user but sp still holds the kernel stack address, highlighted; the same after the next sfence.vma, li a0 and ld ra; after ld sp, 48(a0), both are user; then the rest of the registers are restored and sret enters U-mode.](figures/trampoline-windows.svg)

*Figure 4. On the way in, sp changes before satp; on the way out, satp changes before sp. In the highlighted rows the hart runs under the user page table with the kernel stack's address in sp.*

On the way in, `ld sp, 8(a0)` loads the top of A's kernel stack while the user page table is still in force, and that table does not map the kernel stack. On the way out, `csrw satp, a0` installs the user table while `sp` still holds the kernel stack's address, until `ld sp, 48(a0)` replaces it. These mixed states are safe for three reasons:

1. No instruction in them uses `sp` as an address. Every data access goes through `a0`, which holds TRAPFRAME, and happens only under the user table.
2. Instructions are fetched from the trampoline, which both tables map at the same address to the same physical page.
3. Interrupts are off. The hardware cleared SIE when the trap was taken, and `prepare_return()` cleared it before the return. This matters because in both windows `stvec` still points at `uservec`: an interrupt would enter `uservec` a second time, overwrite `sepc` and the registers saved in the trapframe, and leave SPP set to S, so `usertrap()` would panic.

The same holds at the two ends of the trampoline, where the hart is in S-mode with the user's `sp` and the user's table: nothing there uses `sp` either. The [trampoline and trapframe tour](https://xv6.jyotiprakash.org/tours/07-trampoline-and-trapframe.html) on the site shows both pages in both tables.

<Quiz id="q4" />

## Exceptions and device interrupts: T2 and T3 {#t2-t3}

A page fault and a device interrupt use exactly the states of the system call. They enter through `uservec`, run `usertrap()` on the process's kernel stack under the kernel page table, and leave through `prepare_return()` and `userret`. What changes is the middle of `usertrap()`, the [dispatch on `scause`](/xv6-usertrap-and-return#dispatch):

```c id="dispatch-up"
  } else if ((which_dev = devintr()) != 0) {
    // ok
  } else if ((r_scause() == 15 || r_scause() == 13) &&
             vmfault(p->pagetable, p->sz, r_stval(),
                     (r_scause() == 13) ? 1 : 0) != 0) {
    // page fault on lazily-allocated page
  } else {
    printk("usertrap(): unexpected scause 0x%lx pid=%d\n", r_scause(), p->pid);
    printk("            sepc=0x%lx stval=0x%lx\n", r_sepc(), r_stval());
    setkilled(p);
  }
```

Source: [the dispatch in usertrap](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L69-L79).

For a device interrupt, `scause` has its top bit set, which marks an interrupt, and the code 9, which marks a supervisor external interrupt. [devintr()](/xv6-device-interrupts-and-kerneltrap#devintr) asks [the PLIC](/xv6-device-interrupts-and-kerneltrap#plic) which device interrupted, calls the UART or disk handler, and tells the PLIC that the device may interrupt again. Three details differ from a system call. The saved program counter is not advanced, because the interrupted instruction did not cause the trap and must still run. `usertrap()` does not call `intr_on()` on this branch, so the whole handler runs with interrupts off. And the process that happened to be running pays for the interrupt with a little of its time, although the data may belong to a different process, which the handler wakes.

A page fault takes the second branch. If `vmfault()` maps the page, `usertrap()` returns through T5 with the program counter still on the faulting instruction, which then runs again and succeeds. If it does not, the last branch marks the process killed, and the killed check after the chain sends it to `kexit()` instead of T5.

Seen from the three questions, T1, T2 and T3 are the same trip: one entry path, one exit path, and different dispatch in between. The site's tour of [device interrupts and the PLIC](https://xv6.jyotiprakash.org/tours/09-device-interrupts-and-the-plic.html) follows a UART interrupt through these lines.

## The timer interrupt: T4 under Sstc {#timer}

The timer interrupt is what makes the scheduler preemptive, and it is the one transition whose path depends on the hardware. On a RISC-V hart with the Sstc extension, S-mode has its own compare register, `stimecmp`. When the `time` counter reaches it, the hart raises a supervisor timer interrupt, which traps straight from U-mode into S-mode through `uservec`. `start()` turns this on for each hart while it is still in M-mode, in [`timerinit()`](/xv6-boot-entry-and-start#timerinit): it sets `MENVCFG_STCE` in `menvcfg`, lets S-mode use `stimecmp` and `time`, and asks for the very first timer interrupt.

The trap then follows the device-interrupt path with code 5 in `scause`. `devintr()` recognises it, calls [`clockintr()`](/xv6-device-interrupts-and-kerneltrap#clockintr), and returns 2.

Writing a new deadline into `stimecmp` both clears the pending interrupt and arranges the next one, 1000000 units of `time` later. Only hart 0 counts `ticks`, so the global tick counter does not run faster on a machine with more harts. Back in `usertrap()`, `which_dev` is 2, so it calls `yield()`, and the hart leaves process A through T6. The states do not change for this: `yield()` and `sched()` run on A's kernel stack under the kernel page table, and the switch to the scheduler's stack, read in [the scheduler chapter](/xv6-scheduler-and-swtch#user-to-user), is T6, which [the next chapter](/xv6-one-time-slice#t6) follows. When A is chosen again, possibly on another hart, `yield()` returns, and A leaves through `prepare_return()` and `userret` exactly as after a system call. That is why `prepare_return()` stores the current hart's `tp` into the trapframe each time, and why `userret` needs its `fence.i`.

![Three levels, M, S and U, against time. A thick line runs along U while process A runs, rises to S at T4 when time reaches stimecmp, runs along S through uservec, usertrap(), devintr(), clockintr(), which sets stimecmp to time + 1000000, and yield(), during which other processes may run, then drops back to U at T5, the sret in userret. The M level is dashed and labelled not visited after boot.](figures/timer-sstc.svg)

*Figure 5. One timer interrupt under Sstc. The hart moves between U and S only; M-mode is not involved after boot.*

A timer interrupt that arrives while the hart is already in S-mode, during a system call or in the scheduler, takes T7 through `kernelvec` instead. `kerneltrap()` then yields just as `usertrap()` does, except in the scheduler, where no process is running and it returns without yielding ([move D](#outside-moves) below). Under Sstc every tick lives entirely in S-mode, so the interrupt-enable bits of `sstatus` decide whether a tick may interrupt kernel code, as they do for every other device. If you boot xv6 under QEMU with its trap log turned on (`-d int`), every timer interrupt in the log is a supervisor timer interrupt, and no machine timer interrupt appears.

> [!DEEPER] Going deeper
> **The timer relay of older kernels.** Before Sstc, S-mode had no timer compare register of its own, and the machine timer interrupt was taken in M-mode. Older xv6 therefore kept a tiny M-mode handler, `timervec`, which used a small per-hart scratch area pointed to by `mscratch` to park a few registers and to find the CLINT's `mtimecmp` and the interval. It re-armed the timer, set the supervisor software interrupt pending bit, and executed `mret` back to whatever was running. The pending software interrupt then entered S-mode as a T3-like trap, and `devintr()` cleared it and returned 2. Every tick thus made an extra trip, U or S to M and back, before the ordinary path began, and the relay was the only reason xv6 ever returned to M-mode after boot. [The timer chapter](/riscv-timers-clint-and-sstc#relay) of the RISC-V course draws both designs. Firmware such as OpenSBI still relays the timer in a similar way on harts without Sstc: it takes the machine timer interrupt and sets the supervisor timer pending bit on the kernel's behalf.

<Quiz id="q5" />

## Four moves outside the eight {#outside-moves}

The four moves marked A to D in Figure 1 do not fit any of T1 to T8, and each one shows up in the combinations below.

**A. A return with no trap before it.** T5 normally undoes an earlier T1 to T4 on the same kernel stack. A process that has never run has never trapped in. `allocproc()` sets its saved `ra` to `forkret` and its saved `sp` to the top of the slot's kernel stack, so the scheduler's `swtch()` lands it in `forkret()` on an empty stack. `forkret()` releases the process lock and then does by hand what the end of `usertrap()` does: it calls `prepare_return()` and then `userret` at its trampoline address with the user `satp`, as [the first return to user mode](/xv6-first-process#first-return) showed.

A child of `fork` finds a copy of its parent's trapframe with `a0` set to 0 by [`kfork()`](/xv6-fork-exit-wait-kill#kfork), so it appears to return from a `fork` call it never made. [The first process](/xv6-first-process#forkret) reads the rest of `forkret()`.

**B. Paging turns on.** `main()` begins with `satp` equal to 0, so its addresses are physical. [kvminithart()](/xv6-main-and-the-other-harts#paging-on) writes the kernel page table into `satp` between two `sfence.vma` instructions, without a trap and outside the trampoline. This works because the kernel page table maps the kernel's text and data at their physical addresses, so the next instruction fetch and the memory under `sp` mean the same bytes before and after.

**C. main() becomes the scheduler.** [The last line of main()](xv6:kernel/main.c#L44) calls `scheduler()`, which never returns. The privilege level, the page table and the memory under `sp` all stay as they were, but from this call on the hart's `stack0` slice is its scheduler stack. This is a change of role with no transition at all, as [the second boot chapter](/xv6-main-and-the-other-harts#becomes-scheduler) showed.

**D. A kernel trap on the scheduler stack.** `scheduler()` opens a short window for interrupts at the top of every pass over the process table, with `intr_on(); intr_off();` ([interrupts on, then off again](/xv6-scheduler-and-swtch#interrupt-window)).

An interrupt that is pending when `intr_on()` runs is taken between these two calls, and `kernelvec` pushes its frame onto the hart's slice of `stack0`. No process is running there, so `myproc()` returns 0, and `kerneltrap()` must not yield ([traps that land on the scheduler stack](/xv6-device-interrupts-and-kerneltrap#scheduler-window)):

```c id="kerneltrap-yield-up"
  // give up the CPU if this is a timer interrupt.
  if (which_dev == 2 && myproc() != 0)
    yield();
```

Source: [the yield test in kerneltrap](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L156-L158).

The other landing site of T7 is a process's kernel stack, for example when a disk or UART interrupt arrives while `sys_read()` is copying a file's bytes out to the user. [The next chapter](/xv6-one-time-slice) follows T6, T7 and T8 in full.

<Quiz id="q6" />

## The combinations that occur {#combinations}

With three privilege levels, three kinds of stack and two page tables plus "no paging", many combinations are conceivable. These are the ones that occur:

1. **U, user stack, user table.** User code runs.
2. **S, user `sp` (unused), user table.** The start of `uservec` and the end of `userret`.
3. **S, kernel stack address in `sp` (unused), user table.** `uservec` from `ld sp` to `csrw satp`; `userret` from `csrw satp` to `ld sp`.
4. **S, process kernel stack, kernel table.** `usertrap()`, system calls, `yield()`, `forkret()`, and T7 on that stack.
5. **S, scheduler stack, kernel table.** `scheduler()`, and T7 in its interrupt window.
6. **S, boot stack, no paging and then the kernel table.** `main()` before it calls `scheduler()`.
7. **M, boot stack, no paging.** `_entry` and `start()`.

The boot stack and the scheduler stack are the same memory, one `stack0` slice per hart, in two roles. States 2 and 3 last a few instructions each and only inside the trampoline. States 6 and 7 happen once per hart; before state 7, QEMU's virt machine starts every hart in a small boot ROM at address 0x1000, which jumps to `_entry` at address `0x80000000`. In steady state a hart is almost always in state 1, 4 or 5. Figure 6 draws the same facts as a grid, which makes the empty cells easy to see.

![A grid with three rows for the stack that sp points into (user stack, kernel stack, stack0 slice) and three columns for the page table (no paging, user table, kernel table). Five cells are shaded as occurring. User stack and user table: U for user code, S at the ends of the trampoline. Kernel stack and user table: S inside the trampoline, sp not used. Kernel stack and kernel table: S in usertrap(), system calls, forkret() and T7 on that stack. stack0 slice and no paging: M in _entry and start(), S in main() before paging. stack0 slice and kernel table: S in the rest of main(), the scheduler, and T7 in its window. The four remaining cells read never.](figures/combinations.svg)

*Figure 6. Which stack and page table occur together, and in which mode. Four of the nine cells never occur.*

The empty cells are worth learning. User mode never runs under the kernel page table or on a kernel stack, because the only way into U-mode is the `sret` at the end of `userret`, after it has installed the user table and the user `sp`. S-mode C code never runs under a user page table, because the trampoline switches tables before it calls `usertrap()` and after `usertrap()` returns. Nothing runs in M-mode after boot. To answer "where is the hart now?", find the code it is executing, then find its state in the list.

<Quiz id="q7" />

<Quiz id="q8" />

## Lab: ask the kernel where it is {#lab}

This lab runs on your checkout of xv6 at the series' commit. It adds a function `whereami` that a kernel function can call to print which stack its `sp` lies in and which page table `satp` names. Kernel C code always runs in S-mode, so the mode needs no report.

**Read.** The heart of the patch is the function itself, added to `kernel/proc.c`:

```diff id="whereami-diff"
+// Print which stack sp is in and which page table satp names.
+void
+whereami(char *who)
+{
+  extern char stack0[];
+  extern pagetable_t kernel_pagetable;
+  uint64 sp = r_sp(), satp = r_satp(), s0 = (uint64)stack0;
+  struct proc *p = myproc();
+  char *pt = satp == 0 ? "satp 0, no paging" :
+             satp == MAKE_SATP(kernel_pagetable) ? "kernel page table" : "?";
+
+  if (sp >= s0 && sp < s0 + 4096 * NCPU)
+    printk("%s: stack0 slice of hart %d, %s\n", who,
+           (int)((sp - s0) / 4096), pt);
+  else if (p != 0 && sp >= p->kstack && sp < p->kstack + PGSIZE)
+    printk("%s: kernel stack of slot %d at %p, %s\n", who,
+           (int)(p - proc), (void *)p->kstack, pt);
+  else
+    printk("%s: sp %p, %s\n", who, (void *)sp, pt);
+}
```

The rest of the patch declares it in `kernel/defs.h` and calls it in six places: in `main()` just before and just after `kvminithart()`, at the start of `scheduler()`, in `forkret()` on the first call only, in `kerneltrap()` the first time it runs with no process, and in `sys_getpid()`.

<details><summary>Full patch</summary>

```diff id="whereami-full"
diff --git a/kernel/defs.h b/kernel/defs.h
index 0ae6896..3fbe145 100644
--- a/kernel/defs.h
+++ b/kernel/defs.h
@@ -100,6 +100,7 @@ void            userinit(void);
 int             kwait(uint64);
 void            wakeup(void*);
 void            yield(void);
+void            whereami(char *);
 int             either_copyout(int user_dst, uint64 dst, void *src, uint64 len);
 int             either_copyin(void *dst, int user_src, uint64 src, uint64 len);
 void            procdump(void);
diff --git a/kernel/main.c b/kernel/main.c
index df58e32..cace70b 100644
--- a/kernel/main.c
+++ b/kernel/main.c
@@ -18,7 +18,9 @@ main()
     printk("\n");
     kinit();            // physical page allocator
     kvminit();          // create kernel page table
+    whereami("main, before kvminithart");
     kvminithart();      // turn on paging
+    whereami("main, after kvminithart");
     procinit();         // process table
     trapinit();         // trap vectors
     trapinithart();     // install kernel trap vector
diff --git a/kernel/proc.c b/kernel/proc.c
index 31f23a3..8a3091f 100644
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -432,6 +432,7 @@ scheduler(void)
   struct cpu *c = mycpu();
 
   c->proc = 0;
+  whereami("scheduler");
   for (;;) {
     // The most recent process to run may have had interrupts
     // turned off; enable them to avoid a deadlock if all
@@ -507,6 +508,27 @@ yield(void)
   release(&p->lock);
 }
 
+// Print which stack sp is in and which page table satp names.
+void
+whereami(char *who)
+{
+  extern char stack0[];
+  extern pagetable_t kernel_pagetable;
+  uint64 sp = r_sp(), satp = r_satp(), s0 = (uint64)stack0;
+  struct proc *p = myproc();
+  char *pt = satp == 0 ? "satp 0, no paging" :
+             satp == MAKE_SATP(kernel_pagetable) ? "kernel page table" : "?";
+
+  if (sp >= s0 && sp < s0 + 4096 * NCPU)
+    printk("%s: stack0 slice of hart %d, %s\n", who,
+           (int)((sp - s0) / 4096), pt);
+  else if (p != 0 && sp >= p->kstack && sp < p->kstack + PGSIZE)
+    printk("%s: kernel stack of slot %d at %p, %s\n", who,
+           (int)(p - proc), (void *)p->kstack, pt);
+  else
+    printk("%s: sp %p, %s\n", who, (void *)sp, pt);
+}
+
 // A fork child's very first scheduling by scheduler()
 // will swtch to forkret.
 void
@@ -521,6 +543,7 @@ forkret(void)
 
   if (first) {
     first = 0;
+    whereami("forkret");
 
     // File system initialization must be run in the context of a
     // regular process (e.g., because it calls sleep), and thus cannot
diff --git a/kernel/sysproc.c b/kernel/sysproc.c
index cd25557..41bef5b 100644
--- a/kernel/sysproc.c
+++ b/kernel/sysproc.c
@@ -19,6 +19,7 @@ sys_exit(void)
 uint64
 sys_getpid(void)
 {
+  whereami("sys_getpid");
   return myproc()->pid;
 }
 
diff --git a/kernel/trap.c b/kernel/trap.c
index 00e99bc..64f642f 100644
--- a/kernel/trap.c
+++ b/kernel/trap.c
@@ -153,6 +153,10 @@ kerneltrap()
     panic("kerneltrap");
   }
 
+  static int shown;
+  if (myproc() == 0 && shown++ == 0)
+    whereami("kerneltrap, no process");
+
   // give up the CPU if this is a timer interrupt.
   if (which_dev == 2 && myproc() != 0)
     yield();
```

</details>

A one-line user program calls `getpid()`, so that `sys_getpid()` reports from inside a system call:

```c title="pid.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  printf("pid %d\n", getpid());
  exit(0);
}
```

**Run.** Save the patch as `whereami.patch` in the top directory of your checkout and apply it with `git apply whereami.patch`. Copy `pid.c` into `user/`, add a line `$U/_pid\` to `UPROGS` in the `Makefile`, and boot with one hart using `make qemu CPUS=1`. At the shell prompt, type `pid`. Quit QEMU with Ctrl-A, then x.

**Observe.** Before you look, predict each line from the list of [combinations](#combinations): which stack and which page table for each of the six callers, and which slot `pid` runs in.

> [!REALRUN] On a real machine
> The patched kernel, booted under QEMU with one hart:
>
> ```text id="whereami-out"
> main, before kvminithart: stack0 slice of hart 0, satp 0, no paging
> main, after kvminithart: stack0 slice of hart 0, kernel page table
> scheduler: stack0 slice of hart 0, kernel page table
> kerneltrap, no process: stack0 slice of hart 0, kernel page table
> forkret: kernel stack of slot 0 at 0x0000003fffffd000, kernel page table
> init: starting sh
> $ pid
> sys_getpid: kernel stack of slot 2 at 0x0000003fffff9000, kernel page table
> pid 3
> ```
>
> The first two lines come from the same memory, before and after paging is turned on. The `kerneltrap` line can appear a little earlier or later in the boot, depending on when the first interrupt finds the scheduler idle.

The first process, `init`, has slot 0 and pid 1, so its kernel stack is the first below the trampoline. The shell is slot 1 and pid 2, and `pid` is slot 2 and pid 3. Slot 2's stack starts 24576 bytes below the trampoline, which is the address printed.

**Change.** Move the `whereami("forkret")` call out of the first-call block, so that every new process reports its first moment in the kernel:

```diff id="every-diff"
   // Still holding p->lock from scheduler.
   release(&p->lock);
+  whereami("forkret");
 
   if (first) {
     first = 0;
-    whereami("forkret");
```

Predict the new lines first. Which processes now pass through `forkret()`, and in which slots?

**Check.** Rebuild and run `pid` again.

> [!REALRUN] On a real machine
> The same kernel with the change, one hart:
>
> ```text id="every-out"
> init: starting sh
> forkret: kernel stack of slot 1 at 0x0000003fffffb000, kernel page table
> $ pid
> forkret: kernel stack of slot 2 at 0x0000003fffff9000, kernel page table
> sys_getpid: kernel stack of slot 2 at 0x0000003fffff9000, kernel page table
> pid 3
> ```

All three processes now report. `init` reports slot 0 early in the boot, as in the first run, before it prints `init: starting sh`. The shell, forked by `init`, reports slot 1 on its way to its first `sret`, and the `pid` process reports slot 2 twice: first in `forkret()` on its empty kernel stack, then inside its own system call on the same stack. The `exec` in between replaced the user program and its page table and left the kernel stack alone. As a last exercise, call `whereami` from `kerneltrap()` when `myproc()` is not 0, and run a command that prints a lot, such as `cat README`. Decide in advance which state in the list of combinations the new line must come from.
