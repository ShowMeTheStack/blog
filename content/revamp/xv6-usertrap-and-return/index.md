---
title: "usertrap, prepare_return and userret: Handling a Trap and Going Back"
slug: "xv6-usertrap-and-return"
date: "2026-12-22"
updated: "2026-12-22"
description: "What xv6 does between uservec and the sret that ends a trap: how usertrap() sorts traps by scause, why the saved pc moves by 4 before a system call runs, where a killed process really exits, and how prepare_return() and userret put a process back in user mode."
tags: [xv6, risc-v, traps, usertrap, prepare-return, userret, sret, fence-i, system-calls, kill]
series: "xv6"
series_order: 10
teaches: [xv6-usertrap-dispatch, xv6-sepc-plus-4, xv6-killed-checks, xv6-yield-on-timer, xv6-prepare-return, xv6-userret, xv6-fence-i-on-return]
mentions: [mret-sret, fence-i, xie-xpie-xpp-stack, trap-lifecycle, page-fault-hardware-side, mcause-scause-codes]
prerequisites: [xv6-trampoline-and-uservec, riscv-trap-causes, riscv-csrs-fence-i-and-the-extension-landscape]
merged_from: []
---

At the end of [the previous chapter](/xv6-trampoline-and-uservec), `uservec` had saved every user register in the trapframe, switched to the kernel page table and jumped to `usertrap()`, the C function that handles every trap from user mode. This chapter follows the rest of the trip. We read how `usertrap()` decides what kind of trap arrived, what it does for each kind, where a process that has been killed finally exits, and how `prepare_return()` and the assembly routine `userret` put the process back in user mode.

**Prerequisites:** [the trampoline and uservec](/xv6-trampoline-and-uservec) for the trapframe and the page-table switch, [Traps II](/riscv-trap-entry-and-return#xret) for what `sret` does with `sstatus`, [Traps I](/riscv-trap-causes#cause-codes) for the codes in `scause`, and [fence.i](/riscv-csrs-fence-i-and-the-extension-landscape#fence-i) for instruction fetches after stores.

## The first lines of usertrap() {#entry}

We follow one example through the whole chapter. A user program calls `write(1, "hi\n", 3)`. The library stub loads the system call number into `a7` and executes `ecall`, and for the example we place that `ecall` at address 0x1000 in the program's code. The hart traps, `uservec` runs, and `usertrap()` begins:

```c id="usertrap-head-up"
uint64
usertrap(void)
{
  int which_dev = 0;

  if ((r_sstatus() & SSTATUS_SPP) != 0)
    panic("usertrap: not from user mode");

  // send interrupts and exceptions to kerneltrap(),
  // since we're now in the kernel.
  w_stvec((uint64)kernelvec); //DOC: kernelvec

  struct proc *p = myproc();

  // save user program counter.
  p->trapframe->epc = r_sepc();
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L37-L52).

The function returns a `uint64`. That value is the `satp` setting for the user page table, and it is how `usertrap()` hands the process back to the trampoline at the end. Before it looks at the cause, it does four things.

1. **It checks where the trap came from.** The SPP bit of `sstatus` records the mode the hart was in before the trap, 0 for user mode. Only `uservec` calls `usertrap()`, and the kernel points `stvec` at `uservec` only on its way back to user mode, with interrupts off, so SPP = 1 here would mean the kernel's own bookkeeping is broken. xv6 panics rather than continue.
2. **It points `stvec` at `kernelvec`.** From now on the hart runs kernel code, and any trap it takes should go to the vector for traps from supervisor mode. Interrupts are still off, because the trap cleared `sstatus.SIE`, but the kernel will turn them on during a system call, and a bug in kernel code can raise an exception at any time. If `stvec` still held `uservec`, either one would enter code written for a trap from user mode.
3. **It finds the current process.** `myproc()` reads this hart's `struct cpu`, which it locates through `tp`. `uservec` loaded `tp` with the hart number from the trapframe.
4. **It saves `sepc` in the trapframe.** `sepc` holds 0x1000, the address of the `ecall`. There is one `sepc` per hart, and the next trap on this hart overwrites it. While this process is in the kernel it may sleep or be preempted, other processes then trap on the same hart, and later this process may continue on a different hart whose `sepc` holds someone else's value. The trapframe belongs to the process, so the copy in `p->trapframe->epc` survives all of that.

## Dispatch on scause {#dispatch}

The rest of `usertrap()` is one `if`-`else` chain on `scause` followed by a common tail. Here are the branches, with the body of the first one left out for the next section:

```c id="usertrap-chain-up"
  if (r_scause() == 8) {
    // system call

  // ...
    syscall();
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

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L54-L79).

The branches are tried in order, and the table lists the causes each one takes. For an interrupt, `scause` has bit 63 set and holds the interrupt's code in the low bits.

| `scause` | Meaning | What happens |
|---|---|---|
| 8 | `ecall` from user mode | `syscall()` runs the call |
| interrupt, code 9 | external interrupt | `devintr()` asks the PLIC which device, returns 1 |
| interrupt, code 5 | timer interrupt | `devintr()` handles the tick, returns 2 |
| 13 or 15 | load or store page fault | `vmfault()` maps a fresh page; the instruction runs again |
| anything else | for example 2, 3 or 12 | print the trap registers, mark the process killed |

The system-call test comes first and is a plain comparison. `devintr()` reads `scause` itself: it returns 1 for an external interrupt, 2 for a timer interrupt, and 0 for anything that is not one of those, which sends exceptions on down the chain. The assignment inside the condition keeps that result in `which_dev` for later. [Interrupts in xv6](/xv6-device-interrupts-and-kerneltrap) reads `devintr()` in full.

The page-fault branch needs two things at once. The cause must be a load page fault (13) or a store page fault (15), and `vmfault()` must succeed. `vmfault()` maps a zeroed page only for an address below `p->sz` that has no mapping yet, which is the first touch of memory granted by `sbrklazy()`, the call that raises `p->sz` without mapping anything (plain `sbrk()` maps its pages at once) ([a user address space](/xv6-user-address-space) reads it). It returns 0 when the address lies at or above `p->sz`, when the page is already mapped and the fault was about permissions (a store into the program's code, a touch of the stack's guard page), and when no physical page is free. In each of those cases the chain falls through to the last branch. The last argument says whether the access was a load, but `vmfault()` does not use it. The general idea, a fault that the kernel repairs so that the instruction can run again, is [demand paging](/demand-paging-and-copy-on-write#page-fault-steps).

The last branch is the catch-all. An illegal instruction (2), a breakpoint (3), an instruction page fault (12) and every refused page fault end here. xv6 prints `scause`, `sepc` and `stval` and calls `setkilled()`. That only sets a flag; the process exits a few lines later, at a check described [below](#killed). [The lab](#lab) at the end of the chapter makes two of these messages appear.

![A decision tree drawn top to bottom. A box at the top reads usertrap reads scause. Four condition boxes follow down the left, joined by arrows marked no, and each has an arrow marked yes to an action on the right: scause is 8, an ecall from user mode, leads to the killed check, epc plus 4, intr_on and syscall; devintr returns 1 for a device or 2 for the timer, leads to handled, with which_dev keeping the result; scause 13 or 15 with vmfault mapping a page leads to nothing more, the instruction runs again; anything else leads to printing the trap registers and setkilled. All four actions join one tail of three boxes: if killed, kexit with status -1; if which_dev is 2, yield; then prepare_return and return the user satp.](figures/dispatch.svg)

*Figure 1. usertrap() as a decision tree. Every branch ends in the same tail.*

<Quiz id="q1" />

## The system-call branch {#syscall-branch}

Here is the first branch in full:

```c id="usertrap-syscall-up"
  if (r_scause() == 8) {
    // system call

    if (killed(p))
      kexit(-1);

    // sepc points to the ecall instruction,
    // but we want to return to the next instruction.
    p->trapframe->epc += 4;

    // an interrupt will change sepc, scause, and sstatus,
    // so enable only now that we're done with those registers.
    intr_on();

    syscall();
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L54-L68).

**Moving past the `ecall`.** For an exception, the hart sets `sepc` to the address of the instruction that caused it, so the saved pc is 0x1000, the `ecall` itself. Returning there would execute the `ecall` again, the kernel would run the same `write` again, and the program would print "hi" forever. The kernel must resume at the next instruction. `ecall` is always 4 bytes long, since the compressed instruction set has no 16-bit form of it, so the next instruction is at $\texttt{0x1000} + 4 = \texttt{0x1004}$.

The increment goes to the saved copy, `p->trapframe->epc`, and the `sepc` register is left alone. `prepare_return()` copies the saved value into `sepc` just before the return.

Only this branch adds 4. A device or timer interrupt leaves `sepc` pointing at an instruction that has not run yet, so the process must resume exactly there. A page fault that `vmfault()` repaired must run the faulting load or store again, so it too resumes at the saved address.

**Why before `syscall()`.** Two system calls read or replace the saved pc. `kfork()` copies the parent's whole trapframe into the child and sets only the child's `a0` to 0. Because the increment has already happened, the child starts at 0x1004, right after the `ecall`, and sees `fork()` return 0. If the increment came after `syscall()`, the parent would still resume at 0x1004, but the child would start at the `ecall` with `a7` still holding the number of `fork`, and would fork again, and so would every child after it. `kexec()` replaces the saved pc with the entry point of the new program; adding 4 after `syscall()` would skip the new program's first instruction.

**Turning interrupts on.** Every trap overwrites `sepc`, `scause` and `sstatus`, as the comment says. By this line `usertrap()` has read all three: `sstatus` for the SPP check, `sepc` for the copy, and `scause` for the test. An interrupt can no longer destroy anything it still needs, so `intr_on()` sets `sstatus.SIE`. The increment itself could sit on either side of `intr_on()`, since no interrupt handler touches the trapframe; what matters is that it comes before `syscall()`. Interrupts are needed here because a system call may take a long time: a `read` of the disk waits for the disk's interrupt, and the timer has to keep ticking. Any interrupt from now on enters `kernelvec`, which saves registers on this process's kernel stack, and `kerneltrap()` saves and restores `sepc` and `sstatus` around its own work. The other three branches are short and leave interrupts off.

Then `syscall()` reads the number from `trapframe->a7`, calls the handler, and stores the handler's result in `trapframe->a0`, where `userret` will find it. [System calls end to end](/xv6-system-calls) covers that table.

![A table with six rows and three columns: the step, the sepc register and the epc field of the trapframe. The ecall traps: sepc is 0x1000 and the trapframe holds an old value; usertrap copies sepc, so both are 0x1000; epc plus 4 gives sepc 0x1000 and epc 0x1004; a timer interrupt taken in the kernel leaves a kernel pc in sepc while epc is still 0x1004; prepare_return writes sepc from epc, so both are 0x1004; sret makes the pc equal to sepc, 0x1004, in user mode. The cells that changed at each step are shaded.](figures/saved-pc.svg)

*Figure 2. The register sepc and the saved copy in the trapframe during one system call. Only the copy is safe from other traps.*

<Quiz id="q2" />

## Where a killed process dies {#killed}

The `kill` system call does very little. Its kernel side, `kkill()`, finds the process with the given PID, sets `p->killed` to 1, and if the process is sleeping, makes it runnable. It does not stop the victim, free its memory or close its files ([fork, exit, wait and kill](/xv6-fork-exit-wait-kill) reads it).

The victim has to end itself, because nobody else can do it safely. It may be running on another hart at that moment, or be in the middle of a system call holding locks or halfway through a file-system transaction. The safe moment is when it crosses between user mode and the kernel, because then it holds nothing. `usertrap()` therefore checks the flag twice and calls `kexit(-1)`, which never returns, when the flag is set:

- **Before a system call** (the check at the top of the first branch). A killed process should not start new work, which might even block.
- **After every branch** (the check after the chain). This one catches a kill that arrived while the process was in a system call, a kill noticed when a timer interrupt brought a spinning process into the kernel, and the `setkilled()` of the catch-all branch.

A sleeping victim needs one more step. `kkill()` makes it runnable, and it wakes up inside its sleep loop. The loops that can wait without limit, for console input, for a pipe, for a child or for a number of ticks, test `killed()` each time around and return -1 instead of sleeping again; the system call ends early, and the check after the chain ends the process. The short waits for a sleep-lock, the log or the disk do not test it, so a victim woken there goes back to sleep until that wait ends. A process that waited without limit and never tested the flag could not be killed, which is why those loops all test it.

To see the checks at work, the kernel can say which one fires. This patch adds a `printk` to each:

```diff id="killwhere-diff"
--- a/kernel/trap.c
+++ b/kernel/trap.c
@@ -54,8 +54,10 @@
   if (r_scause() == 8) {
     // system call
 
-    if (killed(p))
+    if (killed(p)) {
+      printk("pid %d dies before its system call\n", p->pid);
       kexit(-1);
+    }
 
     // sepc points to the ecall instruction,
     // but we want to return to the next instruction.
@@ -78,8 +80,10 @@
     setkilled(p);
   }
 
-  if (killed(p))
+  if (killed(p)) {
+    printk("pid %d dies after the trap, which_dev %d\n", p->pid, which_dev);
     kexit(-1);
+  }
 
   // give up the CPU if this is a timer interrupt.
   if (which_dev == 2)
```

A user program then creates three children and kills each one in a different state. Child 0 is killed before it has run at all. Child 1 spins in user mode, and its parent waits three ticks before the kill. Child 2 sleeps in `pause()`, a system call that waits a number of timer ticks:

```c title="killwhere.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  for (int kind = 0; kind < 3; kind++) {
    int pid = fork(), status;
    if (pid == 0) {
      while (kind == 0)
        getpid();     // killed before it ever runs
      while (kind == 1)
        ;             // spins in user mode
      pause(1000);    // sleeps in the kernel
      exit(0);
    }
    if (kind > 0)
      pause(3);
    kill(pid);
    wait(&status);
    printf("kind %d: pid %d exited with status %d\n", kind, pid, status);
  }
  exit(0);
}
```

With the patch applied and the program added, the kernel booted on one hart prints:

```text id="killwhere-out"
$ killwhere
pid 4 dies before its system call
kind 0: pid 4 exited with status -1
pid 5 dies after the trap, which_dev 2
kind 1: pid 5 exited with status -1
pid 6 dies after the trap, which_dev 0
kind 2: pid 6 exited with status -1
```

Each line has a reason.

- **Child 0** never ran before the kill, because on one hart the parent goes straight on from `fork()` to `kill()`. When the scheduler later runs the child, its first return to user mode has no killed check, as [the section on the first return](#first-return) explains, so the child really does execute user code: it returns from `fork()` with 0 and enters its loop. Its first `ecall` meets the check before the system call.
- **Child 1** was preempted by a timer interrupt while it spun, so at the kill it was runnable, parked inside `yield()`. That call comes after the second check, so when the child runs again it continues to `prepare_return()` and goes back to user mode. It dies at its next trap, the next timer interrupt, with `which_dev` = 2.
- **Child 2** was asleep. `kkill()` woke it, `sys_pause()` saw the flag and returned -1, and the check after the chain caught it with `which_dev` = 0.

![Three rows, one per child of killwhere. Child 0 was runnable and had never run when it was killed; it dies at its first ecall, in the check before the system call. Child 1 was runnable, parked in yield(); it goes back to user mode once and dies at the next timer trap, with which_dev 2. Child 2 was asleep in pause(); it is woken, pause() returns -1, and it dies in the check after the chain, with which_dev 0.](figures/kill-points.svg)

*Figure 3. The state of each child when it was killed, and the check in usertrap() that ended it.*

Each exit status is -1, the argument of `kexit()`. The PIDs are 4, 5 and 6 because `init` is 1, the shell is 2, and the shell's child that runs `killwhere` is 3. The site's annotated [kkill()](xv6:kernel/proc.c#kkill) shows where the flag is set.

> [!DEEPER] Going deeper
> **Linux makes the same checks.** On its way back to user mode, the RISC-V Linux kernel looks at a set of per-task flags before it restores the registers: a pending signal (which is how a kill is delivered), a request to reschedule, and a few others. If any is set, it handles them and checks again, so a signal that arrives while the task is being rescheduled is still noticed before the task reaches user mode. xv6's killed check after the chain and its `yield()` on a timer interrupt are the smallest version of that loop, without the second look.

<Quiz id="q3" />

## Giving up the hart on a timer tick {#yield}

After the killed check, a timer interrupt (`which_dev` = 2) makes `usertrap()` call `yield()`. The process becomes runnable and the hart switches to its scheduler, which may run other processes. This is how xv6 preempts a program that never makes a system call. Its user state stays in the trapframe and its kernel state on its kernel stack, and when the scheduler picks it again, possibly on another hart, `yield()` returns and `usertrap()` continues. [The scheduler chapter](/xv6-scheduler-and-swtch) reads `yield()` and `swtch`, and [one time slice](/xv6-one-time-slice) traces the whole hand-over.

The time slice is therefore one timer tick. Each time it runs, [clockintr()](xv6:kernel/trap.c#clockintr) asks for the next timer interrupt about a tenth of a second later, and every tick that finds the process in user mode sends it through this `yield()`. A tick that arrives while the process is inside a system call is taken by `kerneltrap()`, which makes the same decision. Inside `yield()`, `acquire()` turns interrupts off, and `sched()` insists that the process holds exactly one lock, its own `p->lock`. That holds here because `usertrap()` itself holds no locks.

The chance that the process resumes on a different hart shapes the next function. Everything `prepare_return()` writes into a CSR or into the trapframe's kernel fields must be correct for the hart that is running *now*, which may not be the hart that took the trap. There is also no third killed check after `yield()`, which is why child 1 went back to user mode once more.

<Quiz id="q4" />

## prepare_return() {#prepare-return}

`prepare_return()` sets up everything that the trampoline and `sret` will need, while the code is still ordinary C running on the kernel page table. Its first half:

```c id="prepare-return-head-up"
void
prepare_return(void)
{
  struct proc *p = myproc();

  // we're about to switch the destination of traps from
  // kerneltrap() to usertrap(). because a trap from kernel
  // code to usertrap would be a disaster, turn off interrupts.
  intr_off();

  // send syscalls, interrupts, and exceptions to uservec in trampoline.S
  uint64 trampoline_uservec = TRAMPOLINE + (uservec - trampoline);
  w_stvec(trampoline_uservec);

  // set up trapframe values that uservec will need when
  // the process next traps into the kernel.
  p->trapframe->kernel_satp = r_satp();         // kernel page table
  p->trapframe->kernel_sp = p->kstack + PGSIZE; // process's kernel stack
  p->trapframe->kernel_trap = (uint64)usertrap;
  p->trapframe->kernel_hartid = r_tp(); // hartid for cpuid()
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L100-L119).

**Interrupts off, then `stvec`.** After `w_stvec()`, a trap goes to `uservec`, which is written for a trap from user mode. Consider an interrupt that arrives after that write while the hart is still in the kernel. The hart enters `uservec` in supervisor mode with the kernel page table live. `uservec` parks `a0` in `sscratch` and stores the first register at `TRAPFRAME`, but under the kernel page table that address is an unmapped guard page. The store faults, the fault enters `uservec` again, the same store faults again, and the hart loops for ever. Even a trap that got through `uservec` would end in `usertrap()`'s panic, because SPP would say supervisor mode. So `intr_off()` comes first, and interrupts stay off until `sret` turns them on in the same step that enters user mode. Figure 5 marks that window. After a system call, interrupts are on when `prepare_return()` starts, because the system-call branch turned them on.

The address written into `stvec` is `uservec`'s address inside the `TRAMPOLINE` page, the high mapping that every page table shares. `uservec` is the first byte of the trampoline, so the value is `TRAMPOLINE` itself.

**The four kernel fields.** Next come the values that `uservec` will load on the next trap: the kernel's `satp`, the top of this process's kernel stack (one page above `p->kstack`), the address of `usertrap()` and the hart number from `tp`. They are written before every return because the process may now be on a different hart than at its last return, and because a process returning for the first time has never had them filled in. Then come the two registers that `sret` reads:

```c id="prepare-return-tail-up"
  // set up the registers that trampoline.S's sret will use
  // to get to user space.

  // set S Previous Privilege mode to User.
  unsigned long x = r_sstatus();
  x &= ~SSTATUS_SPP; // clear SPP to 0 for user mode
  x |= SSTATUS_SPIE; // enable interrupts in user mode
  w_sstatus(x);

  // set S Exception Program Counter to the saved user pc.
  w_sepc(p->trapframe->epc);
}
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L121-L132).

- **SPP (bit 8) is cleared**, so `sret` enters user mode.
- **SPIE (bit 5) is set**, so `sret` copies 1 into SIE (bit 1) as it leaves.
- **`sepc` gets the saved pc**, 0x1004 in the example.

The values are set explicitly instead of being trusted from the trap that brought this process in. Since that trap the process may have slept, and meanwhile other processes, and traps taken inside the kernel, which record SPP = 1, used the same registers on this hart. A new process has never trapped at all.

`prepare_return()` does not touch `satp`. The kernel page table stays live until the trampoline switches it, because C code cannot run under a user page table, which does not map the kernel. Back in `usertrap()`, the last statements compute the value for the switch and return it:

```c id="usertrap-tail-up"
  prepare_return();

  // the user page table to switch to, for trampoline.S
  uint64 satp = MAKE_SATP(p->pagetable);

  // return to trampoline.S; satp value in a0.
  return satp;
}
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L88-L95).

`MAKE_SATP` puts mode 8 (Sv39) in the top four bits and the physical page number of the root page table, its address divided by 4096, in the low 44 bits. If the root page table is physical page 0x87f5e, the value is

$$8 \cdot 2^{60} + \texttt{0x87f5e}.$$

A C function returns its value in `a0`, and `usertrap()` was entered by `jalr` from the trampoline with `ra` pointing at `userret`. So the `ret` at the end of `usertrap()` lands in `userret` with the user `satp` in `a0`.

![Three groups of boxes. CSRs: stvec holds TRAMPOLINE, the address of uservec; sepc holds the saved epc, 0x1004; in sstatus, SPP (bit 8) is 0, SPIE (bit 5) is 1 and SIE (bit 1) is 0. The trapframe's kernel fields at offsets 0, 8, 16 and 32: kernel_satp, kernel_sp, kernel_trap and kernel_hartid. a0 when usertrap returns: mode 8 and root page number 0x87f5e; a box at the bottom says what sret does with them: the pc becomes sepc, the mode becomes user because SPP is 0, and SIE becomes 1 from SPIE.](figures/return-state.svg)

*Figure 4. What prepare_return() and usertrap() leave for userret and sret.*

![A table of six steps at the end of a system call, with the value of stvec and of SIE after each: syscall returns, kernelvec, 1; intr_off, kernelvec, 0; w_stvec to uservec, uservec, 0; the trapframe, sstatus and sepc writes, uservec, 0; the return into userret, uservec, 0; sret, now in user mode, uservec, 1. The three middle steps are shaded. A note below says that in the shaded steps stvec already points at uservec while the hart is still in the kernel, so an interrupt would enter uservec in supervisor mode with the kernel page table, its first store to TRAPFRAME would hit the kernel's guard page, and the fault would enter uservec again.](figures/stvec-window.svg)

*Figure 5. Why interrupts go off before stvec changes. The shaded window must contain no trap.*

The site's [prepare_return()](xv6:kernel/trap.c#prepare_return) page annotates each of these lines.

<Quiz id="q5" />

## userret {#userret}

`userret` is the second half of the trampoline. It starts with the user `satp` in `a0`:

```riscv id="userret-head-up"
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

        li a0, TRAPFRAME
```

Source: [`kernel/trampoline.S`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L101-L114).

**`fence.i`.** A hart may keep an instruction cache that does not see ordinary stores. The kernel writes user code with ordinary stores: `kexec()` copies a program from the disk into fresh pages, and `kfork()` copies the parent's pages for the child. Either may have run on another hart, and even on this hart the stores are invisible to instruction fetch until a `fence.i`. A physical page that now holds this program's code may also have held another program's code that is still in this hart's instruction cache. `fence.i` makes this hart's later instruction fetches agree with what its loads would see. It acts only on the hart that executes it, so the trampoline executes it on every return, on exactly the hart that is about to run user code. The comment names one case that needs it, a process running on this hart for the first time; a return after `kexec()` on the same hart is another. Executing it on every return is the simple way to miss none of them.

**The switch.** `csrw satp, a0` installs the user page table, and the `sfence.vma` on each side flushes stale translations, as in `uservec` but in the other direction. The next instruction is fetched from the same `TRAMPOLINE` address, which the user page table maps to the same code. For a few instructions the hart now runs under the user page table while `sp` still holds a kernel stack address that the user table does not map; nothing uses the stack until `ld sp, 48(a0)` restores the user's.

**The restores.** `li a0, TRAPFRAME` gives `a0` the address of this process's trapframe, valid now that the user page table is live. Then 30 loads restore every register except `a0`, each from the offset its store used in `uservec`. The end of `userret` is:

```riscv id="userret-tail-up"
        ld t6, 280(a0)

	# restore user a0
        ld a0, 112(a0)
        
        # return to user mode and user pc.
        # prepare_return() sets up sstatus and sepc.
        sret
```

Source: [`kernel/trampoline.S`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L146-L153).

The last load uses `a0` as both base and destination. The hart computes the address from the old `a0` before it writes the new value, so this is legal, and afterwards no register holds `TRAPFRAME` any more. For a system call the value at offset 112 is the result that `syscall()` stored there, so this load is how a return value reaches the program. In the example `write` returns 3.

**`sret`** does several things in one step. The pc becomes `sepc`, which holds 0x1004, and the mode becomes the one in SPP, which is user mode. SIE takes the value of SPIE, which is 1, SPIE is set to 1, and SPP is reset to user mode. In supervisor mode no other instruction can lower the privilege to user mode; a plain jump to 0x1004 would run user code with kernel privilege. The user program continues after its `ecall` with every register as it left them, except `a0`, which now holds the result.

`userret` is the mirror image of `uservec`. `uservec` switches from the user page table to the kernel's, and `userret` switches back. `uservec` saves the registers into the trapframe, and `userret` loads them out. `uservec` parks the user `a0` in `sscratch` first because it needs `a0` as a base register, and `userret` restores `a0` last for the same reason. The hardware's trap entry and `sret` frame the whole sequence.

> [!REALRUN] On a real machine
> The unmodified kernel, booted on one hart under QEMU with gdb attached and a breakpoint at `userret`'s address inside the `TRAMPOLINE` page, was asked for `a0`, `satp`, `stvec`, `sepc` and `sstatus` at the first stop. That stop is the first process on its way to user mode for the first time:
>
> ```text id="userret-gdb-out"
> Breakpoint 1, 0x0000003ffffff09c in ?? ()
> a0             0x8000000000087f52	-9223372036854218926
> satp           0x8000000000087fff	-9223372036854218753
> stvec          0x3ffffff000	274877902848
> sepc           0xbc	188
> sstatus        0x200000020	8589934624
> ```
>
> gdb prints each register in hex and then as a signed decimal. `a0` holds the user `satp` of process 1, mode 8 in the top bits, while `satp` itself still holds the kernel's, whose root page table is the last page below the top of RAM. `stvec` already points at `uservec` at `TRAMPOLINE`, and `sepc` holds the entry point of `/init`, where `kexec()` put it. In `sstatus` = 0x200000020 the low byte 0x20 is SPIE, bit 5, while SPP and SIE are clear; the 2 in the upper half is the UXL field, which says that user mode runs 64-bit code.

> [!DEEPER] Going deeper
> **What SPIE really controls.** While a hart runs in user mode, supervisor interrupts are always enabled, whatever SIE says, as [Traps I](/riscv-trap-causes#pending-and-enabled) explained. So the SPIE bit that `prepare_return()` sets does not decide whether a user program can be interrupted, despite the comment "enable interrupts in user mode". What it decides is the SIE value that `sret` leaves behind, and with it the SPIE value that the next trap from user mode records. xv6 sets it so that `sstatus` always reads as if interrupts were enabled in user mode.
>
> **An instruction page fault is never lazy.** The page-fault branch takes only causes 13 and 15. A jump into heap memory that `sbrklazy()` granted but never mapped raises an instruction page fault, cause 12, which goes to the catch-all branch, so the process is killed although the address is below `p->sz`. It would not help to add 12: `vmfault()` maps pages readable and writable but not executable.
>
> **The older return path.** Earlier versions of xv6 did this work in a function called `usertrapret()`, which also computed the address of `userret` and jumped there itself, and their `userret` had no `fence.i`. In the current code `usertrap()` returns the `satp` value and the jump is its own `ret`.

<Quiz id="q6" />

## The whole round trip {#round-trip}

Figure 6 puts the two chapters together: the trip from the `ecall` at 0x1000 to the instruction at 0x1004, with the mode, the live page table and the stack at each stage.

![A table of seven stages of a system call, with the mode, the page table in satp and the stack in sp at each. User code, ecall at 0x1000: U, user, user. uservec saves the user registers: S, user, user. uservec from ld sp to csrw satp: S, user table, kernel stack. usertrap and syscall: S, kernel, kernel. prepare_return, interrupts off: S, kernel, kernel. userret from csrw satp to ld sp: S, user table, kernel stack. After sret, next pc 0x1004: U, user, user. The two rows where the page table and the stack disagree are shaded. A box below counts the work per round trip: 2 satp writes, 4 sfence.vma, 1 fence.i, 2 stvec writes, 1 sret.](figures/round-trip.svg)

*Figure 6. One system call from U to S and back. The two shaded rows are the moments when the page table and the stack disagree.*

One round trip with no context switch writes `satp` twice, once in each direction, and executes `sfence.vma` four times, a pair around each write. It executes `fence.i` once, in `userret`. It writes `stvec` twice, to `kernelvec` in `usertrap()` and to `uservec` in `prepare_return()`, and ends in a single `sret`. All of this is a [mode switch](/process-states-pcb-and-context-switch#mode-vs-context): the same process runs the whole time, first in user mode, then in supervisor mode on its kernel stack, then in user mode again. A context switch happens only when the kernel calls `yield()` or sleeps along the way. On the site, [uservec](xv6:kernel/trampoline.S#uservec) and [userret](xv6:kernel/trampoline.S#userret) sit one after the other in the same file, which makes the two directions easy to compare.

<Quiz id="q7" />

## The first return to user mode {#first-return}

A new process has never trapped, so there is no `usertrap()` frame for it to return from. Its first run begins in [forkret()](xv6:kernel/proc.c#forkret), which ends the way `usertrap()` does: it calls `prepare_return()`, computes `MAKE_SATP(p->pagetable)`, and then calls `userret` at its `TRAMPOLINE` address ([this line](xv6:kernel/proc.c#L542)) as if it were a function of one argument, so the `satp` value arrives in `a0`. The plain symbol `userret` would not do, because it is an address in kernel text, and the instruction after `csrw satp` would be fetched through the user page table, which maps only the `TRAMPOLINE` copy of that code. This path has two consequences for this chapter: `prepare_return()` fills the trapframe's kernel fields here for the first time, and there is no killed check on the way out, which is why child 0 above still reached user mode once. [The first process](/xv6-first-process) reads `forkret()` in full.

## Lab: an illegal instruction and a store to address 0 {#lab}

This lab makes the catch-all branch fire on purpose, on your own checkout of the series' commit.

**Read.** Find the last branch of [usertrap()](xv6:kernel/trap.c#usertrap) and its two `printk` calls, and the first checks in [vmfault()](xv6:kernel/vm.c#vmfault).

**Run.** Save this program as `user/badtrap.c`, add `$U/_badtrap\` to `UPROGS` in the `Makefile`, and boot with `make qemu`. Without an argument the program executes a zero word, which is an illegal instruction. With the argument `s` it stores to address 0, and with `l` it loads from address 0.

```c title="badtrap.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  if (argc > 1 && argv[1][0] == 'l') {
    printf("loading from address 0\n");
    asm volatile("lw t0, 0(zero)" ::: "t0");
  } else if (argc > 1) {
    printf("storing to address 0\n");
    asm volatile("sw zero, 0(zero)");
  } else {
    printf("executing the word 0\n");
    asm volatile(".word 0");
  }
  printf("still running\n");
  exit(0);
}
```

**Observe.** Run `badtrap`, then `badtrap s`. On one hart the console shows:

```text id="badtrap-out"
$ badtrap
executing the word 0
usertrap(): unexpected scause 0x2 pid=3
            sepc=0x... stval=0x0
$ badtrap s
storing to address 0
usertrap(): unexpected scause 0xf pid=4
            sepc=0x... stval=0x0
```

The `sepc` values are addresses inside `main()` and depend on your compiler, so they are elided here. Neither process prints "still running": each is marked killed in the catch-all branch and exits at the check after the chain, and the shell prints its next prompt.

The second message needs an explanation. A user program in xv6 is linked at address 0, so address 0 holds the program's first instruction, in a page mapped readable and executable but not writable. The store raises a store page fault, cause 15, printed as 0xf, and `stval` holds the faulting address, 0. The page-fault branch calls `vmfault()`, which finds the page already mapped and returns 0, so the chain falls through to the catch-all.

**Change.** Now run `badtrap l`, which loads from the same address. Predict the output before you run it.

**Check.**

> [!SOLUTION] Show solution
>
> 1. Address 0 is mapped with read permission, because every user page is mapped readable. The load is allowed, so no trap happens at all and `usertrap()` never runs for it.
> 2. The load copies the first four bytes of the program's code into `t0`, and the program goes on:
>
> ```text id="badtrap-load-out"
> $ badtrap l
> loading from address 0
> still running
> ```
>
> 3. On many other systems address 0 is left unmapped so that a null pointer faults. xv6 places program code there, so a null-pointer read in an xv6 program returns code bytes instead of failing.

The next chapter, [system calls end to end](/xv6-system-calls), opens the first branch of `usertrap()` and follows `syscall()` into the handlers.

<Quiz id="q8" />
