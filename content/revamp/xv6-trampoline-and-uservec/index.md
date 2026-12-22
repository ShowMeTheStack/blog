---
title: "The Trampoline and uservec: Entering the Kernel from User Mode"
slug: "xv6-trampoline-and-uservec"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 gets from a user instruction into its own C code: the three kinds of traps, the trampoline page mapped at the same address in every page table, the trapframe and its offsets, sscratch, and uservec read line by line up to the page-table switch."
tags: [xv6, risc-v, traps, trampoline, trapframe, uservec, sscratch, satp, kernel]
series: "xv6"
series_order: 9
teaches: [xv6-three-kinds-of-traps, xv6-trampoline-page, xv6-trapframe-layout, xv6-sscratch-trapframe, xv6-uservec, xv6-satp-switch-on-entry]
mentions: [stvec-sepc-scause-stval, sscratch, xie-xpie-xpp-stack, trap-handler-context-save, user-kernel-mode-crossing, mode-switch-vs-context-switch]
prerequisites: [xv6-copyin-and-copyout, riscv-trap-entry-and-return, riscv-supervisor-mode]
merged_from: []
---

A user program asks the kernel for something by executing `ecall`. A timer or a disk can also interrupt it between any two instructions, and a bad pointer can make it fault. Each time, the hart has to stop running user code and start running kernel code without losing a single bit of the user program's state. In xv6 the first instructions on that path are about forty lines of assembly called `uservec`, on a page of their own called the trampoline. This chapter reads them line by line and explains why each one is where it is.

**Prerequisites:** [Traps II](/riscv-trap-entry-and-return#entry-stack) for what the hart does on a trap, [supervisor mode](/riscv-supervisor-mode#trap-csrs) for `stvec`, `sepc`, `scause` and `sscratch`, [satp and the TLB](/riscv-satp-tlb-and-page-faults#satp) for `satp` and `sfence.vma`, and [the previous chapter](/xv6-copyin-and-copyout#two-page-tables) for the two kinds of page table xv6 builds.

## Three kinds of traps, two ways in {#three-kinds}

Every entry into the xv6 kernel after boot is a trap. Traps come in three kinds, and xv6 meets all three.

1. **A system call.** The program executes `ecall` on purpose. The trap is synchronous: it happens at a known instruction, and `scause` is 8, "environment call from U-mode".
2. **An exception.** An instruction cannot complete, for example a load from an unmapped page (`scause` 13), a store to one (15) or an illegal instruction (2). This is also synchronous, and `sepc` records the instruction that failed.
3. **A device interrupt.** The timer, the UART or the disk asks for attention. The trap is asynchronous: it arrives between two instructions that have nothing to do with it. `scause` has its top bit set, with code 5 for the supervisor timer and 9 for an external device behind the PLIC. xv6 uses the Sstc extension, so [timer interrupts arrive directly in supervisor mode](/riscv-timers-clint-and-sstc#sstc) like any other.

The hart treats all three the same way: it jumps to the address in `stvec`. What differs for xv6 is where the hart was when the trap arrived, and so xv6 has two entry points, shown in Figure 1. A trap taken while the kernel is running goes to `kernelvec`, which can simply push registers on the current kernel stack, because the kernel page table and a kernel stack are already in use. That path belongs to [the chapter on interrupts](/xv6-device-interrupts-and-kerneltrap#kernelvec). A trap from user mode goes to `uservec`, and that path is harder, because at that moment the page table and the stack pointer still belong to the user program.

![Three boxes at the top, a system call, an exception and a device interrupt, all lead to one box: the hart jumps to stvec. Below it the path splits. Left, for a trap from user mode: stvec holds TRAMPOLINE, uservec runs, then usertrap(), then prepare_return() and userret end in sret. Right, for a trap in the kernel: stvec holds kernelvec, which saves registers on the kernel stack, then kerneltrap(), then sret back to the kernel code.](figures/two-paths.svg)

*Figure 1. Three kinds of traps, one vector register, two paths into the kernel.*

xv6 keeps `stvec` pointing at the right entry. Each hart sets it to `kernelvec` at boot in [`trapinithart()`](xv6:kernel/trap.c#trapinithart). Just before a return to user mode, [`prepare_return()`](xv6:kernel/trap.c#prepare_return) points it at `uservec`, with interrupts off. One of the first things [`usertrap()`](xv6:kernel/trap.c#usertrap) does is [point it back at `kernelvec`](xv6:kernel/trap.c#L47). So `stvec` names `uservec` while the hart runs user code, and also during two short kernel stretches on either side of it: from `prepare_return()` to the `sret` at the end of `userret`, and from the trap until `usertrap()` resets it. Interrupts are off in both stretches, so only a trap from user mode can arrive there.

`uservec` runs the same instructions for all three kinds. It does not look at `scause`; the C function `usertrap()` reads it later. Whatever the cause, `uservec` must save every register and reach C code safely, and the rest of this chapter is about how it does that.

<Quiz id="q1" />

## What the hardware does {#hardware}

Take a user program that calls `write(1, "hi\n", 3)`. The library stub puts the arguments in registers, the system call number in `a7`, and executes `ecall`. At the moment of the trap `a0` holds 1, `a1` holds the address of the string, `a2` holds 3 and `a7` holds 16, the number of `SYS_write` ([the system-call numbers](/xv6-system-calls#numbers)). The kernel must read those values, and the program expects every register except `a0` to be unchanged when it continues.

Because `start()` [delegates traps to supervisor mode](xv6:kernel/start.c#L31) at boot ([handing traps to S-mode](/xv6-boot-entry-and-start#delegation)), the hart does the following, all in one step:

1. `sepc` gets the address of the trapping instruction, here the `ecall` itself.
2. `scause` gets the reason, 8 in this case.
3. `stval` gets extra information, such as the faulting address of a page fault.
4. In `sstatus`, `SPP` is set to 0 to record that the hart came from user mode, `SPIE` gets the old value of `SIE`, and `SIE` is cleared, so interrupts are off.
5. The privilege level becomes supervisor and the program counter becomes the address in `stvec`.

Everything else stays as it was. The hart does not change `satp`, so the user page table still translates every address. It does not touch `sp`, which still points into the user stack, and it does not save or clear any of the 31 general-purpose registers.

That leaves the handler two problems. The first is about addresses: the handler's first instruction is fetched from `stvec` through the *user* page table, so the handler's code must be mapped there. The second is about registers: the handler must store 31 registers in memory, a store needs an address in a register, and every register still holds a user value that must not be lost.

## A page mapped twice {#trampoline-page}

Suppose `stvec` held the address of `usertrap()`, somewhere above 0x80000000 in kernel text. The user page table maps nothing there. The first fetch would fail with an instruction page fault, and that fault is itself a trap, which sends the hart to `stvec` again. The same fetch fails again, and the hart loops forever without executing one instruction of the handler. Nothing resets it; it simply makes no progress.

Turning translation off is no way out. Supervisor mode has no instruction that disables paging and jumps in one step, and writing 0 to `satp` from code that is not mapped at its own physical address sends the next fetch to the wrong memory.

xv6 solves the address problem with one page of code that is mapped at the same virtual address in every page table, user and kernel alike. That page is the **trampoline**. The handler starts on it under the user page table, switches `satp` to the kernel page table, and keeps running, because the next instruction is found at the same virtual address in the new page table and comes from the same physical page.

The code lives in `kernel/trampoline.S`, in a section named `trampsec`, and the page holds exactly two routines: `uservec` for the way in and `userret` for the way out. Both are pure assembly that never uses a stack. The kernel's linker script places the section on a page of its own at the end of the kernel text:

```ld id="kernel-ld-up"
  .text : {
    kernel/entry.o(_entry)
    *(.text .text.*)
    . = ALIGN(0x1000);
    _trampoline = .;
    *(trampsec)
    . = ALIGN(0x1000);
    ASSERT(. - _trampoline == 0x1000, "error: trampoline larger than one page");
    PROVIDE(etext = .);
  }
```

Source: [`kernel/kernel.ld`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kernel.ld#L12-L21).

`ALIGN(0x1000)` starts the trampoline on a page boundary, the symbol `_trampoline` marks the start, and the `ASSERT` stops the build if the code ever grows past one page. Because the page lies before `etext`, the kernel's direct map already maps it at its physical address, with read and execute permission, like the rest of the kernel text.

The second mapping is the one that matters for traps. xv6 defines

$$\texttt{TRAMPOLINE} = \texttt{MAXVA} - \texttt{PGSIZE} = 2^{38} - 4096,$$

the last page below `MAXVA`. Sv39 virtual addresses have 39 bits, and an address with bit 38 set must be sign-extended into the upper bits. xv6 sets `MAXVA` to $2^{38}$ and uses only the lower half, which avoids sign extension. `kvmmake()` [maps the trampoline at `TRAMPOLINE`](xv6:kernel/vm.c#L47) in the kernel page table ([the trampoline at the top](/xv6-kernel-page-table#trampoline)), and every process gets the same mapping when its page table is created:

```c id="proc-pagetable-up"
  // map the trampoline code (for system call return)
  // at the highest user virtual address.
  // only the supervisor uses it, on the way
  // to/from user space, so not PTE_U.
  if (mappages(pagetable, TRAMPOLINE, PGSIZE, (uint64)trampoline,
               PTE_R | PTE_X) < 0) {
    uvmfree(pagetable, 0);
    return 0;
  }

  // map the trapframe page just below the trampoline page, for
  // trampoline.S.
  if (mappages(pagetable, TRAPFRAME, PGSIZE, (uint64)(p->trapframe),
               PTE_R | PTE_W) < 0) {
    uvmunmap(pagetable, TRAMPOLINE, 1, 0);
    uvmfree(pagetable, 0);
    return 0;
  }
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L185-L202), part of [`proc_pagetable()`](xv6:kernel/proc.c#proc_pagetable).

The kernel page table therefore holds the trampoline's physical page twice, once at its physical address and once at `TRAMPOLINE`, and every user page table holds it once, at `TRAMPOLINE`. Figure 2 shows the top of both address spaces.

![Three columns: the virtual address, a process's page table, and the kernel page table. At TRAMPOLINE, the top page, both tables map the trampoline code with R and X. At TRAPFRAME, the page below it, the process maps its trapframe with R and W, and the kernel table has an unmapped guard page. One page lower the kernel table maps the kernel stack of process slot 0, and the process table maps nothing. At 0x80000000 the kernel table maps kernel text, which contains the trampoline page a second time. At the low addresses the process maps its text, data, stack and heap with the U bit set, and the kernel maps the registers of the PLIC, the UART and the virtio disk.](figures/trampoline-two-tables.svg)

*Figure 2. The top of a user address space and of the kernel address space. The trampoline page appears at the same address in both.*

The flags are `PTE_R | PTE_X`, without `PTE_U`, and the hardware requires that: RISC-V never lets supervisor mode execute an instruction from a page whose `U` bit is set, whatever else is configured. With `PTE_U` on the trampoline, the first supervisor fetch from it through a user page table would fault, and the hart would be back in the endless loop described above. Leaving `U` clear also keeps user code out. A jump to `TRAMPOLINE` from user mode is an instruction page fault, and the kernel kills the process.

<Quiz id="q2" />

## The trapframe {#trapframe}

The handler needs a place to put the user registers before it has a usable stack. xv6 gives each process one page for this, the **trapframe**. [`allocproc()`](xv6:kernel/proc.c#allocproc), which [the chapter on struct proc](/xv6-struct-proc#allocproc) reads in full, gets it from `kalloc()` and keeps its kernel address in `p->trapframe`, and `proc_pagetable()` above maps it at

$$\texttt{TRAPFRAME} = \texttt{TRAMPOLINE} - \texttt{PGSIZE} = 2^{38} - 8192,$$

directly under the trampoline, with `PTE_R | PTE_W` and again without `PTE_U`. Every process has its own physical trapframe page, and every process sees it at the same virtual address. The layout is a C struct in `kernel/proc.h`:

```c id="trapframe-up"
struct trapframe {
  /*   0 */ uint64 kernel_satp;   // kernel page table
  /*   8 */ uint64 kernel_sp;     // top of process's kernel stack
  /*  16 */ uint64 kernel_trap;   // usertrap()
  /*  24 */ uint64 epc;           // saved user program counter
  /*  32 */ uint64 kernel_hartid; // saved kernel tp
  /*  40 */ uint64 ra;
  /*  48 */ uint64 sp;
  /*  56 */ uint64 gp;
  /*  64 */ uint64 tp;
  /*  72 */ uint64 t0;
  /*  80 */ uint64 t1;
  /*  88 */ uint64 t2;
  /*  96 */ uint64 s0;
  /* 104 */ uint64 s1;
  /* 112 */ uint64 a0;
  // ...
  /* 280 */ uint64 t6;
};
```

Full struct: [`struct trapframe`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.h#L40-L77).

Every field is a `uint64`, so field number $i$, counting from 0, sits at offset $8i$. The first five fields belong to the kernel:

- `kernel_satp`, `kernel_sp`, `kernel_trap` and `kernel_hartid` are written by the kernel before every return to user mode. They are what `uservec` needs to reach the kernel: its page table, the top of this process's kernel stack, the address of `usertrap()`, and the hart number.
- `epc` holds the user program counter. `usertrap()` copies `sepc` into it, because a later trap on this hart would overwrite `sepc` before the process returns.

After them come the 31 general-purpose registers `x1` to `x31` in register-number order: `ra` is `x1`, `sp` is `x2`, and so on up to `t6`, which is `x31`. Register `x0` is always zero, so it needs no slot. Register $x_N$ is field $4 + N$, which gives a formula worth remembering when reading the assembly:

$$\text{offset}(x_N) = 32 + 8N.$$

For `a0`, which is `x10`, that is $32 + 80 = 112$, the number in the struct's comment. The whole struct is $36 \times 8 = 288$ bytes, so most of its 4096-byte page is unused. Figure 3 shows the layout.

![The trapframe drawn as a column of 8-byte slots with offsets. Offsets 0 to 32 hold kernel_satp, kernel_sp, kernel_trap, epc and kernel_hartid, written by the kernel and read by uservec. Offsets 40 to 280 hold ra, sp, gp, tp, t0 to t2, s0, s1, a0 to a7, s2 to s11 and t3 to t6, which are registers x1 to x31; a0 at offset 112 is highlighted. A note gives the rule offset of xN = 32 + 8N and the size, 288 bytes.](figures/trapframe-layout.svg)

*Figure 3. struct trapframe. Five kernel fields, then the user registers in register-number order.*

The kernel never uses the virtual address `TRAPFRAME` itself. In the kernel page table that address is the unmapped guard page between the trampoline and the kernel stack of process slot 0 (Figure 2, and [kernel stacks and guard pages](/xv6-kernel-page-table#kstacks)), so C code reaches the page through `p->trapframe`, its address in the direct map. Only the trampoline code, running under the user page table, uses `TRAPFRAME`.

The missing `PTE_U` matters here for two reasons. A user program that could write its trapframe could store any address in `kernel_trap`, and the next trap would jump there in supervisor mode. And xv6 runs with `sstatus.SUM` clear, which forbids supervisor loads and stores on user pages, so `uservec` could not save registers into a page with `U` set.

<Quiz id="q3" />

## Step 1: freeing one register {#sscratch}

The register problem is solved by a CSR that user code cannot touch. `sscratch` is a supervisor register with no hardware meaning: the hart never reads or writes it on its own, and an access from user mode is an illegal instruction. The kernel can therefore park one user register in it. Here is the start of the trampoline:

```riscv id="uservec-head-up"
trampoline:
.align 4
.globl uservec
uservec:    
	#
        # trap.c sets stvec to point here, so
        # traps from user space start here,
        # in supervisor mode, but with a
        # user page table.
        #

        # save user a0 in sscratch so
        # a0 can be used to get at TRAPFRAME.
        csrw sscratch, a0

        # each process has a separate p->trapframe memory area,
        # but it's mapped to the same virtual address
        # (TRAPFRAME) in every process's user page table.
        li a0, TRAPFRAME
```

Source: [`kernel/trampoline.S`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L19-L37).

The label `trampoline` marks the start of the page and `uservec` follows it. `.align 4` asks for a 16-byte boundary, since the assembler counts alignment in powers of two, and the page boundary already satisfies that, so `uservec` is the first byte of the page. Before each return to user mode, `prepare_return()` writes `TRAMPOLINE + (uservec - trampoline)` into `stvec` (in [`prepare_return()`](xv6:kernel/trap.c#prepare_return)), and that sum is `TRAMPOLINE` itself.

Two instructions do the work. `csrw sscratch, a0` copies the user's `a0` into `sscratch`. Now `a0` may be overwritten, and `li a0, TRAPFRAME` loads the trapframe's address. The constant needs 38 bits, so the assembler expands `li` into a short sequence of real instructions, but the result is one fixed number. The same constant is right for every process, because every user page table maps that process's own trapframe at `TRAPFRAME`. No per-process pointer has to be found before a register is free.

The scheme also works with several harts. Each hart has its own `sscratch`, so two harts that trap at the same moment park their `a0` values in different registers. And each hart runs a different process, whose page table maps a different physical trapframe at `TRAPFRAME`, so the same constant leads the two harts to two different pages, and neither hart needs a lock.

In the `write` example, `a0` holds 1 when the trap arrives and `t0` holds whatever the user program left there, say 9. Figure 4 follows both values through the first few instructions.

![A table with one row per step and columns a0, sscratch, t0, trapframe offset 72 and trapframe offset 112. At the trap a0 is 1 and t0 is 9. After csrw sscratch, a0 the scratch register is 1. After li a0, TRAPFRAME, a0 holds TRAPFRAME. The 30 stores put 9 at offset 72. csrr t0, sscratch makes t0 equal to 1, and sd t0, 112(a0) puts 1 at offset 112. Both user values end in the trapframe.](figures/a0-juggle.svg)

*Figure 4. The user's a0 waits in sscratch while a0 serves as the base register, then reaches its slot through t0.*

<Quiz id="q4" />

## Step 2: saving 31 registers {#save}

With `a0` as the base, `uservec` stores the user registers at the offsets of `struct trapframe`:

```riscv id="uservec-save-up"
        # save the user registers in TRAPFRAME
        sd ra, 40(a0)
        sd sp, 48(a0)
        sd gp, 56(a0)
        sd tp, 64(a0)
        sd t0, 72(a0)
        sd t1, 80(a0)
        sd t2, 88(a0)
        sd s0, 96(a0)
        sd s1, 104(a0)
        sd a1, 120(a0)
        # ...
        sd t6, 280(a0)

	# save the user a0 in p->trapframe->a0
        csrr t0, sscratch
        sd t0, 112(a0)
```

Source: [`kernel/trampoline.S`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L39-L73).

There are 30 stores in the run, one for each register except `a0`, whose slot at 112 is skipped. Each offset follows the formula: `sd s1, 104(a0)` writes `x9` at $32 + 72 = 104$, and the last, `sd t6, 280(a0)`, writes `x31` at $32 + 248 = 280$. Then the user's `a0` comes back out of `sscratch` into `t0`. Using `t0` is safe at this point because its user value is already stored at offset 72. The 31st store puts the user's `a0` at 112.

All of these stores go through the user page table, which maps `TRAPFRAME` with `R` and `W`. Supervisor mode may store to a page without `U`, so they succeed.

The handler could not have used a stack instead. The only stack pointer in hand is the user's `sp`, a value the user program chose, so it might point anywhere or nowhere. A kernel that pushed registers through it would let a user program decide where the kernel writes.

The offsets are written by hand in the assembly and again in the comments of the C struct, and nothing checks that they agree. If someone reorders the fields of `struct trapframe`, the assembly keeps saving `a0` at 112 while C code reads `a0` from wherever the field moved, and system calls receive the wrong arguments.

> [!DEEPER] Going deeper
> **Why all 31 registers, even for a system call.** The calling convention says that a called function preserves `s0` to `s11`, so one might think the kernel need only save the caller-saved registers. Three things rule that out. `uservec` runs for interrupts and faults as well as for `ecall`, and an interrupt can arrive between any two user instructions, when every register is live. `uservec` cannot tell which case it is in, because `scause` is read later, in C. And some system calls produce a complete user register state: [`kfork()`](/xv6-fork-exit-wait-kill#kfork) copies the parent's whole trapframe into the child and sets only the child's `a0` to 0, so the child resumes with the parent's `s` registers, which therefore have to be in the trapframe. `kexec()` likewise sets the new program's `epc` and `sp` in the trapframe.
>
> **No floating-point registers.** xv6 never enables the floating-point unit (`sstatus.FS` stays Off), so a user floating-point instruction is an illegal instruction and the trapframe needs no slots for `f0` to `f31`.

## Step 3: loading the kernel's values {#kernel-values}

Next, `uservec` reads four of the five kernel fields of the trapframe into registers:

```riscv id="uservec-load-up"
        # initialize kernel stack pointer, from p->trapframe->kernel_sp
        ld sp, 8(a0)

        # make tp hold the current hartid, from p->trapframe->kernel_hartid
        ld tp, 32(a0)

        # load the address of usertrap(), from p->trapframe->kernel_trap
        ld t0, 16(a0)

        # fetch the kernel page table address, from p->trapframe->kernel_satp.
        ld t1, 0(a0)
```

Source: [`kernel/trampoline.S`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L75-L85).

The kernel put them there the last time this process returned to user mode:

```c id="prepare-return-fill-up"
  // set up trapframe values that uservec will need when
  // the process next traps into the kernel.
  p->trapframe->kernel_satp = r_satp();         // kernel page table
  p->trapframe->kernel_sp = p->kstack + PGSIZE; // process's kernel stack
  p->trapframe->kernel_trap = (uint64)usertrap;
  p->trapframe->kernel_hartid = r_tp(); // hartid for cpuid()
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L114-L119).

- `sp` becomes `p->kstack + PGSIZE`, the top of this process's kernel stack. Stacks grow down, so the first push lands just below it.
- `tp` becomes the hart number. In the kernel `tp` always holds it, and [`cpuid()`](xv6:kernel/proc.c#cpuid) simply returns `tp`. User code may use `tp` for anything, so the value is restored from the trapframe. It is fresh: a process in user mode runs on the hart that returned it there, and if the kernel later moves it to another hart, `prepare_return()` runs again on that hart and writes the new number.
- `t0` becomes the address of `usertrap()`, an ordinary kernel text address.
- `t1` becomes the value of `satp` for the kernel page table, read by `r_satp()` while the kernel was running.

The order matters. Every load uses `a0`, which holds `TRAPFRAME`, and that virtual address means the trapframe only under the user page table; under the kernel page table it is the guard page. So everything `uservec` needs from the trapframe must be loaded before `satp` changes.

From `ld sp, 8(a0)` until the switch, the hart is in an unusual state: `sp` holds a kernel-stack address that the current, user page table does not map. Nothing uses the stack in those few instructions, so nothing goes wrong.

### Why uservec is never interrupted {#no-nesting}

While `uservec` runs, `stvec` still points at `uservec`. A second trap at this point would start it again from the top, overwrite `sscratch`, which holds the only copy of the user's `a0`, and overwrite `sepc`, which holds the user's program counter. The process could never be resumed correctly.

Two facts rule that out. The trap cleared `sstatus.SIE`, so interrupts stay pending until the kernel enables them, which it does only later, in C. And no instruction of `uservec` can raise an exception: it fetches from the trampoline and loads and stores only in the trapframe, two pages that every user page table maps with the right permissions. Before `usertrap()` turns interrupts back on, it has already pointed `stvec` at [`kernelvec`](/xv6-device-interrupts-and-kerneltrap#kernelvec), which needs no page-table switch, because `satp` then holds the kernel page table and `sp` points at a kernel stack.

<Quiz id="q5" />

## Step 4: switching page tables {#satp-switch}

Now the handler changes address spaces and calls into C:

```riscv id="uservec-switch-up"
        # wait for any previous memory operations to complete, so that
        # they use the user page table.
        sfence.vma zero, zero

        # install the kernel page table.
        csrw satp, t1

        # flush now-stale user entries from the TLB.
        sfence.vma zero, zero

        # call usertrap()
        jalr t0
```

Source: [`kernel/trampoline.S`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L87-L98).

`csrw satp, t1` is the instruction that switches page tables. The value in `t1` was built by `MAKE_SATP()`: mode 8 (Sv39) in bits 60 to 63 and the physical page number of the kernel's root page table in the low 44 bits. The ASID field in between is 0, because xv6 does not use address-space identifiers. For example, if the kernel's root page table is physical page 0x87fff, the top page of xv6's 128 MiB of RAM, then `t1` holds 8 shifted left by 60 with 0x87fff in the low bits, and the hart will look up the root of every translation in that page.

From the next instruction on, every fetch and every load and store is translated by the kernel page table. The next instruction is at the next address inside the `TRAMPOLINE` page, and the kernel page table maps that page to the same physical trampoline code, so the hart simply continues. Making this one step safe is the purpose of the trampoline.

The two `sfence.vma zero, zero` instructions around the switch deal with the TLB, the hart's cache of translations. Both operands are `zero`, which means all addresses and all address spaces. The second fence is essential. The TLB may still hold translations from the user page table, and since every xv6 address space uses ASID 0, the hart cannot tell them from kernel translations. Without the flush, the kernel could reach a user page through a stale entry. The first fence, in the words of the comment, makes earlier memory operations complete while the user page table is still in force. The RISC-V specification says that writing `satp` neither flushes cached translations nor orders them, and that a fence may be needed after the write and in some cases before it. xv6 fences on both sides, which is always safe.

Figure 5 follows the whole of `uservec` and shows which page table is live and what `sp` holds at each step.

![A timeline of uservec, one row per step, with two state columns: the page table in satp and the stack in sp. From the trap through the 31 stores, satp is the user table and sp the user stack. From ld sp, 8(a0) through the first sfence.vma, satp is still the user table but sp holds the kernel stack, which that table does not map; these rows are shaded as a transient state. From csrw satp, t1 on, satp is the kernel table and sp the kernel stack, and jalr t0 enters usertrap. A second part shows the mirror at the end of userret: after csrw satp, a0 the user table is live while sp still holds the kernel stack, until ld sp, 48(a0).](figures/satp-timeline.svg)

*Figure 5. Which page table is live during uservec, and the matching moment in userret.*

The return path has the same moment in reverse. At the end of a trap, `usertrap()` returns the user `satp` value, and the trampoline code `userret` switches back:

```riscv id="userret-switch-up"
        # switch to the user page table.
        sfence.vma zero, zero
        csrw satp, a0
        sfence.vma zero, zero

        li a0, TRAPFRAME

        # restore all but a0 from TRAPFRAME
        ld ra, 40(a0)
        ld sp, 48(a0)
```

Source: [`kernel/trampoline.S`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L109-L118).

After `csrw satp, a0` the user page table is live, but `sp` still holds the kernel stack pointer until `ld sp, 48(a0)` restores the user's. As on the way in, no instruction in between touches the stack. The full return path, including the `fence.i` at the top of `userret`, belongs to [the next chapter](/xv6-usertrap-and-return#userret).

> [!DEEPER] Going deeper
> **The price of the flushes.** Every trap from user mode empties the whole TLB on the way in, with the two `sfence.vma zero, zero` of `uservec`, and again on the way out, with the two of `userret`, so the first memory accesses after each crossing miss in the TLB and walk the page table. RISC-V offers two ways to avoid that. A kernel can give every address space its own ASID, so that translations of different address spaces can live in the TLB together, and it can mark kernel mappings global with the `G` bit of the page-table entry, so that they serve every address space. xv6 uses neither, which keeps its page tables simple at the cost of these flushes.

<Quiz id="q6" />

## Step 5: calling usertrap() {#call}

The last instruction of `uservec` is `jalr t0`, short for `jalr ra, 0(t0)`: jump to the address in `t0` and put the address of the next instruction in `ra`. The next instruction is the first one of `userret`, at its address inside the `TRAMPOLINE` page. So `usertrap()` is entered as if `userret` had called it. When it finishes, its ordinary `ret` jumps to `ra`, and the C function's return value, the user `satp`, arrives in `a0`, exactly where `userret` expects it. No extra call is needed to get from C back into assembly.

Why not write `call usertrap`? The assembler turns `call` into an `auipc` and a `jalr` that add a fixed offset to the program counter. The linker computes that offset for the address where the trampoline was linked, inside kernel text. At run time the same bytes execute at `TRAMPOLINE`, so the offset would lead to an address that is not `usertrap()` at all. The trampoline therefore takes `usertrap()`'s absolute address from the trapframe. For the same reason, [`forkret()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L512-L543) computes `TRAMPOLINE + (userret - trampoline)` when it sends a new process to user mode for the first time, a return with no trap before it ([the first return to user mode](/xv6-first-process#first-return)).

> [!REALRUN] On a real machine
> The unmodified kernel, booted under QEMU with one hart and with gdb attached to QEMU's debugging stub. A breakpoint at the address `TRAMPOLINE` stops the hart at the first instruction of the first trap from user mode, which is `init`'s first system call. A second breakpoint stops it at the first instruction of `usertrap()`:
>
> ```text id="gdb-out"
> Breakpoint 1, 0x0000003ffffff000 in ?? ()
> scause         0x8	8
> sepc           0x3c6	966
> satp           0x8000000000087f52	-9223372036854218926
> => 0x3ffffff000:	csrw	sscratch,a0
>    0x3ffffff004:	lui	a0,0x2000
> Breakpoint 2, usertrap () at kernel/trap.c:39
> 39	{
> satp           0x8000000000087fff	-9223372036854218753
> sp             0x3fffffe000	0x3fffffe000
> ra             0x3ffffff09c	0x3ffffff09c
> tp             0x0	0x0
> ```
>
> At the first stop, `scause` is 8 and `satp` holds `init`'s page table. The two instructions at `TRAMPOLINE` are `csrw sscratch, a0` and the first of the instructions that `li a0, TRAPFRAME` became. At the second stop, `satp` holds the kernel page table, whose root is the top page of RAM, the first page `kalloc()` handed out. `sp` is the top of the kernel stack of slot 0, where `init` lives, and that number happens to equal `TRAPFRAME`. `ra` lies in the trampoline page at the same distance from its start as `userret` from `trampoline` in `kernel.sym`, and `tp` is 0, the hart number.
>
> QEMU's interrupt log records the same trap from the hardware's side, with the same `epc`:
>
> ```text id="trace-out"
> riscv_cpu_do_interrupt: hart:0, async:0, cause:0000000000000008, epc:0x00000000000003c6, tval:0x0000000000000000, desc=user_ecall
> ```

At the first instruction of `usertrap()` the hart is in supervisor mode with interrupts off, on the process's kernel stack, under the kernel page table, and with every user register in the trapframe. That is all a C function needs. What `usertrap()` then does with `scause`, and how `prepare_return()` and `userret` take the process back, is the subject of [the next chapter](/xv6-usertrap-and-return#dispatch). The trip so far is a [mode switch](/process-states-pcb-and-context-switch#mode-vs-context): the same process is still running, now in supervisor mode, and a context switch to another process happens only if the kernel later decides to call the scheduler.

The site's tour of [the trampoline and the trapframe](https://xv6.jyotiprakash.org/tours/07-trampoline-and-trapframe.html) walks the same path step by step. The annotated [`uservec`](xv6:kernel/trampoline.S#uservec) and the concept page on [the user-kernel crossing](xv6:concept/user-kernel-mode-crossing) are good companions to this chapter.

> [!DEEPER] Going deeper
> **An older uservec.** Earlier versions of xv6 kept the trapframe's address in `sscratch` while a process ran in user mode, and began with `csrrw a0, sscratch, a0`, which swaps the two registers in one instruction. The return path had to put `TRAPFRAME` back into `sscratch` before every `sret`, with a final `csrrw a0, sscratch, a0` in `userret`. The address was the same constant then, so the newer code simply parks `a0` in `sscratch` and loads `TRAPFRAME` with `li`, and the way out no longer touches `sscratch`.
>
> **Linux does it differently.** The RISC-V Linux kernel maps itself into every process's address space, so its trap entry needs no page-table switch and no trampoline. It uses `sscratch` to tell where a trap came from: while a task runs in user mode, `sscratch` holds the task's kernel pointer, and in the kernel it holds 0. The entry code swaps `tp` and `sscratch`, and a zero result means the trap came from the kernel. That saves the page-table switch and its two TLB flushes on every crossing, at the price of keeping kernel memory in every page table, kept from user code only by the `U` bit.

<Quiz id="q7" />

## Lab: reading the trapframe from usertrap() {#lab}

This lab uses your checkout of xv6 and checks, from C, what `uservec` left behind.

**Read.** [`uservec`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L22-L98) and [`struct trapframe`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.h#L40-L77). For each `sd`, check that the offset is $32 + 8N$ for the register's number $N$.

**Change.** In `usertrap()`, at the top of the system-call branch, print the first three system calls as the trapframe shows them: the number in `a7`, the first two arguments, and whether `satp` now equals the `kernel_satp` that `uservec` loaded.

```diff id="ecalls-diff"
--- a/kernel/trap.c
+++ b/kernel/trap.c
@@ -53,6 +53,13 @@
 
   if (r_scause() == 8) {
     // system call
+    static int seen;
+    if (seen < 3) {
+      seen++;
+      printk("ecall %d: a7=%ld a0=0x%lx a1=%ld same satp: %d\n", seen,
+             p->trapframe->a7, p->trapframe->a0, p->trapframe->a1,
+             r_satp() == p->trapframe->kernel_satp);
+    }
 
     if (killed(p))
       kexit(-1);
```

**Run.** Start from a fresh disk image, because `init` behaves differently once the console device exists: run `make clean`, then rebuild and boot with one hart, `make qemu CPUS=1`. The three lines appear before the shell starts:

```text id="ecalls-out"
ecall 1: a7=15 a0=0x950 a1=2 same satp: 1
ecall 2: a7=17 a0=0x950 a1=1 same satp: 1
ecall 3: a7=15 a0=0x950 a1=2 same satp: 1
init: starting sh
```

**Observe.** These are the first three system calls of `init`, the first user process. A fresh disk image has no `console` file, so the first `open("console", O_RDWR)` fails, `init` creates the device with `mknod("console", CONSOLE, 0)`, and opens it again. The numbers 15 and 17 are `SYS_open` and `SYS_mknod`. In all three calls `a0` is the same address, that of the string `"console"` in `init`'s memory (the exact value depends on your compiler). The second argument is `O_RDWR`, which is 2, for `open`, and `CONSOLE`, which is 1, for `mknod`. `same satp: 1` confirms that `usertrap()` runs under the page table whose `satp` value `uservec` read from offset 0.

**Check.** Predict before you run. Raise the limit from 3 to 5 and boot again from a fresh image (`make clean` first): the two new lines are the `dup(0)` calls that give `init` its standard output and error, so they show `a7=10` and `a0=0x0`, and their `a1` is whatever `init` left in that register, since `dup` reads only one argument. Then print `p->trapframe->sp` as well and compare it with `r_sp()`: the first is a small user stack address, and the second lies on the process's kernel stack, near the top of the address space. Remove the patch when you are done.

<Quiz id="q8" />
