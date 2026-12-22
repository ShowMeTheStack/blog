---
title: "xv6 in Interview Questions"
slug: "xv6-interview-questions"
date: "2026-12-22"
updated: "2026-12-22"
description: "Forty-four interview questions on xv6, from the boot stacks and Sv39 to traps, the scheduler, locks, the log, devices, pipes and the shell, each with a full answer that points into the code. One run on QEMU checks the answers you are asked to predict."
tags: [xv6, risc-v, interview-questions, kernel, operating-systems, practice]
series: "xv6"
series_order: 40
teaches: [xv6-question-bank]
mentions: [lost-wakeup, copy-on-write, journaling, context-switch-steps]
prerequisites: [xv6-capstone-projects, riscv-interview-questions]
merged_from: []
---

Interviews for kernel and systems roles often turn to xv6, because it is small enough to know line by line and real enough to have every hard problem of a kernel: traps, page tables, locks, sleeping, crashes. This chapter collects 44 questions in the order of the series, from boot to the shell. Each question is stated in a few lines and its full answer sits in a box underneath, so you can work it out first and then compare. The answers name the functions involved and link to the code, so you can check every claim in the source.

Answer each question aloud before you open the box, as you would in an interview. A good answer names the function, says what it does, and says what would break without it. Many questions were chosen because the obvious answer is incomplete, and the answers point out where the gap is. The last two questions, and one question about null pointers, ask you to predict what a short program prints; a run of the unmodified kernel on QEMU with one hart shows the real output.

**Prerequisites:** the chapters of this series up to [the capstone projects](/xv6-capstone-projects). The questions about the processor itself (trap CSRs, delegation, PMP, the PLIC) are in [the RISC-V interview chapter](/riscv-interview-questions) and are not repeated here.

## Boot {#boot}

Boot questions are about order: what must exist before what. They draw on [the entry code and start()](/xv6-boot-entry-and-start), [main() and the other harts](/xv6-main-and-the-other-harts) and [the first process](/xv6-first-process).

### Question 1. One stack per hart {#hart-stacks}

Why does each hart need its own stack before any C code runs? Where does hart 2's stack pointer start, relative to `stack0`, and which bytes of `stack0` does that hart use?

> [!SOLUTION] Show solution
>
> 1. QEMU starts every hart at the same address, where `_entry` lies. C code needs a stack for return addresses, saved registers and local variables. If two harts shared one stack, their frames would overwrite each other within the first few instructions of `start()`.
> 2. `start.c` declares [`stack0`](/xv6-boot-entry-and-start#entry) as `4096 * NCPU` bytes, aligned to 16 bytes, and [the first instructions of `_entry`](xv6:kernel/entry.S#L12) set
>
>    $$\mathit{sp} = \texttt{stack0} + 4096 \times (\mathit{hartid} + 1).$$
>
>    For hart 2 this is $\texttt{stack0} + 4096 \times 3 = \texttt{stack0} + 12288$.
> 3. A stack grows downwards, so hart 2 uses the bytes from $\texttt{stack0} + 8192$ up to $\texttt{stack0} + 12288$. The $+1$ matters: without it hart 0 would start at `stack0` itself, and its first push would write below the array, into whatever the linker placed there.
> 4. These stacks are not temporary. `main()` ends by calling `scheduler()`, so each hart's scheduler runs on its slice of `stack0` for as long as the machine is up.

### Question 2. The `started` flag {#started}

Hart 0 sets `started` with a release store, and the other harts wait for it with an acquire load. What do these orderings guarantee that a plain store and a plain load would not?

> [!SOLUTION] Show solution
>
> 1. Before it sets `started`, hart 0 builds the console, the page allocator, the kernel page table, the process table, the trap vector, the PLIC, the buffer cache, the inode and file tables, the disk driver and the first process ([`main()`](xv6:kernel/main.c#main)). The other harts use that state at once: they install the kernel page table with `kvminithart()` and enter the scheduler, which reads the process table.
> 2. RISC-V's memory model lets one hart see another hart's stores in a different order from the one in which they were made. With plain accesses, a hart could see `started` equal to 1 before it sees the entries of the kernel page table, and turn paging on with a half-written table.
> 3. [The release store](xv6:kernel/main.c#L33) keeps every earlier memory access of hart 0 before the store to `started`. [The acquire load](/xv6-main-and-the-other-harts#release-acquire) keeps every later access of the waiting hart after the load. Together they guarantee that a hart which has read 1 also sees everything hart 0 wrote before it.
> 4. The compiler is constrained too. `started` is `volatile`, which stops the compiler from deleting the load from the loop, but `volatile` says nothing about the order of the other memory accesses. The atomic builtins order both the compiler's view and the hardware's view. [The RISC-V chapter on memory ordering](/riscv-loads-stores-and-memory-ordering#rvwmo) has the rules.

### Question 3. The first process {#first-process}

Why is the file system initialised in `forkret()` and not in `main()` with the other subsystems? Which PID does the first process get, and why does `init` call `wait()` in an endless loop?

> [!SOLUTION] Show solution
>
> 1. [`fsinit()`](/xv6-first-process#fsinit) reads the superblock, replays the log and frees orphaned inodes, and all of that reads disk blocks. A disk read ends in `virtio_disk_rw()`, which starts the request and then waits with `sleep_prepare()` and `sleep()` until the disk interrupt marks it done.
> 2. Sleeping needs a process: `sleep()` marks `myproc()` SLEEPING and calls `sched()` to switch to the scheduler. `main()` runs on the boot stack with no current process and no scheduler yet, so there is nothing to put to sleep and nothing to switch to.
> 3. [`forkret()`](xv6:kernel/proc.c#forkret) is the first code the first process runs in the kernel, and there a sleep works. A static flag `first` makes only the first call initialise the file system. Plain accesses to it are enough, because no second process exists until `init` forks one. The same call then runs `/init` with `kexec()` and stores its result, `argc`, in the trapframe's a0.
> 4. `userinit()` runs on hart 0 and calls `allocproc()`, which takes the PID from `nextpid`, a counter that starts at 1. The first process is PID 1.
> 5. `init` opens the console as descriptors 0, 1 and 2, forks a shell and then waits in an inner loop ([`init`'s `main()`](xv6:user/init.c#main)). When any process exits, `kexit()` hands its children to `init` with `reparent()`. Those orphans become zombies when they exit, and a zombie's slot is freed only when its parent's `kwait()` collects it. The endless loop is what frees orphaned zombies. Without it each one would keep one of the 64 slots of the process table, and in the end `fork()` would fail for everyone.
> 6. If the wait returns the shell's PID, `init` starts a new shell. `init` itself must never exit: `kexit()` panics with "init exiting" if it tries.

<Quiz id="q1" />

## Virtual memory {#vm}

Memory questions are where interviewers ask for numbers: an address split into fields, a page count, a stack pointer. Work them out on paper. They draw on [Sv39](/riscv-sv39-page-tables), [the kernel page table](/xv6-kernel-page-table), [the user address space](/xv6-user-address-space) and [copyin and copyout](/xv6-copyin-and-copyout).

### Question 4. Splitting TRAMPOLINE {#sv39-split}

Why does Sv39 use 9-bit indices? Split TRAMPOLINE, the address $2^{38} - 4096$, into its three page-table indices and its offset, and explain why xv6's MAXVA is $2^{38}$ when Sv39 translates 39 bits.

> [!SOLUTION] Show solution
>
> 1. A page-table page is one 4096-byte page and a PTE is 8 bytes, so a page holds $4096 / 8 = 512 = 2^{9}$ entries. A 9-bit index selects exactly one of them. Three levels of 9 bits plus a 12-bit offset make 39 bits.
> 2. TRAMPOLINE is MAXVA minus one page, $2^{38} - 2^{12}$: bits 37 to 12 are ones and all other bits are zero.
>    - Bits 11 to 0 are zero, so the offset is 0.
>    - Bits 29 to 12 are ones, so the level-1 and level-0 indices are both 511.
>    - Of bits 38 to 30, bit 38 is 0 and the other eight are ones, so the level-2 index is 255.
>
>    Figure 1 shows the split.
> 3. Sv39 requires bits 63 to 39 of an address to equal bit 38. An address with bit 38 set lies in the upper half and must be sign-extended. xv6 avoids sign extension by never setting bit 38: the comment in `riscv.h` says MAXVA is one bit less than the maximum. That is why the trampoline sits in level-2 entry 255 rather than 511, and why `walk()` panics for any address at or above MAXVA.
>
> ![A 64-bit virtual address drawn as five fields from left to right. Bits 63 to 39, 25 bits, must be zero and are 0. Bits 38 to 30, the level-2 index, hold 255. Bits 29 to 21, the level-1 index, hold 511. Bits 20 to 12, the level-0 index, hold 511. Bits 11 to 0, the 12-bit offset, hold 0. Notes below explain that bit 38 is 0 and bits 37 to 30 are ones, giving 255, and that bits 29 to 12 are all ones, giving 511 twice.](figures/sv39-trampoline.svg)
>
> *Figure 1. TRAMPOLINE split into the Sv39 fields.*

### Question 5. One page, two page tables {#trampoline-mapping}

The trampoline page is mapped at the same virtual address in the kernel page table and in every user page table, and its entry does not have the U bit. Explain both choices.

> [!SOLUTION] Show solution
>
> 1. `uservec` switches satp from the user page table to the kernel page table in the middle of a run of instructions. The very next instruction is fetched through the new table. If the trampoline sat at different addresses in the two tables, the program counter would now point at whatever the kernel table maps at the old address. Mapping the same physical page at the same virtual address in both tables makes the switch invisible to instruction fetch, and `userret` relies on the same mapping when it switches back.
> 2. [`proc_pagetable()`](xv6:kernel/proc.c#proc_pagetable) maps the trampoline with only `PTE_R | PTE_X`. A fetch in user mode from a page without U faults, so user code cannot jump into the trampoline. Kernel code is entered only through a trap, after the hardware has switched to S-mode and filled in sepc and scause.
> 3. S-mode may execute a page without U, and it can never execute a page with U, whatever SUM says. So the trampoline must lack U for the kernel to run it at all. The site's [tour of the trampoline and the trapframe](https://xv6.jyotiprakash.org/tours/07-trampoline-and-trapframe.html) walks the same path.

### Question 6. Guard pages {#guard-pages}

Where is the kernel stack of process slot 0, and what happens when a kernel stack overflows? How does `exec` guard the user stack, and why is the user guard page mapped at all, when the kernel's guard pages are not?

> [!SOLUTION] Show solution
>
> 1. [`KSTACK(p)`](/xv6-kernel-page-table#kstacks) is `TRAMPOLINE - (p + 1) * 2 * PGSIZE`, so slot 0's stack starts at $2^{38} - 3 \times 4096$, three pages below the top of the address space. Each slot takes two pages of virtual addresses, and [`proc_mapstacks()`](xv6:kernel/proc.c#proc_mapstacks) maps only the upper one. The page below each stack stays unmapped as a guard.
> 2. A kernel stack is one 4096-byte page. If deep recursion or a large local array runs past its bottom, the next store lands in the guard page and raises a store page fault in S-mode, scause 15. The trap enters [`kernelvec`](xv6:kernel/kernelvec.S#L14), which saves registers on the current stack, the overflowed one, so its own stores fault again, and each nested trap moves sp down by another 256 bytes. Once sp has left the guard page it points into the page below, which for every slot but the last is the next slot's kernel stack. The stores succeed there, and `kerneltrap()` runs at last. It does not handle page faults: `devintr()` returns 0, and the kernel prints scause, sepc and stval and panics.
> 3. So the guard turns an overflow into a panic instead of a silent overwrite of the neighbouring stack, although the dying kernel scribbles a little on that stack first. A guard costs virtual addresses only, because an unmapped page has no physical page behind it.
> 4. `kexec()` allocates `USERSTACK + 1` pages above the program, two pages, and calls [`uvmclear()`](xv6:kernel/exec.c#L95) on the lower one, which clears its `PTE_U`. The upper page is the stack and the lower page is the guard.
> 5. A program that pushes past the bottom of its stack touches the guard. The page is valid but not accessible from user mode, so the access raises a load or store page fault, scause 13 or 15. `usertrap()` offers the fault to `vmfault()`, which returns 0 because the page is already mapped, and `usertrap()` prints "unexpected scause" and kills the process.
> 6. [The user guard](/xv6-user-address-space#guard) has to be a mapped page without U because of lazy allocation. [`vmfault()`](xv6:kernel/vm.c#vmfault) allocates a page for any unmapped address below `p->sz`, and the guard lies below `p->sz`. An unmapped guard would be filled in quietly by the first fault, and the overflow would go unnoticed. The kernel has no lazy allocation, so its guards can stay unmapped.

<Quiz id="q2" />

### Question 7. A null pointer in xv6 {#null-pointer}

What does the program below print in xv6 when it is run with no argument, so that it uses address 0? What happens with the argument 1048576, an address 1 MiB from the bottom? Predict both before opening the answer.

```c title="nullptr.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  char *p = (char *)(uint64)atoi(argc > 1 ? argv[1] : "0");

  char c = *(volatile char *)p;  // a load from address p
  printf("load from address %d worked\n", (int)(uint64)p);
  *(volatile char *)p = c;       // a store of the same byte
  printf("store to address %d worked\n", (int)(uint64)p);
  exit(0);
}
```

> [!SOLUTION] Show solution
>
> 1. Address 0 is mapped in every xv6 process. User programs are linked to start at address 0, so the first page holds the program's own code, and `kexec()` maps text with R, X and U but without W. The load from address 0 therefore succeeds and reads the first byte of the program's code. A null-pointer read does not crash in xv6.
> 2. The store hits a present page without W, which is a store page fault, scause 15. `vmfault()` returns 0 because the page is mapped, so `usertrap()` prints its message and kills the process before the second `printf()`. stval holds the faulting address, 0.
> 3. With 1048576 the address lies far above `p->sz`, since this small program occupies a few pages. Nothing is mapped there. The load raises a load page fault, scause 13, `vmfault()` refuses because the address is not below `p->sz`, and the process dies before it prints anything.
> 4. On Linux a null read crashes because Linux leaves the lowest pages of every process unmapped on purpose. xv6 does not, and this surprises many students.
>
> > [!REALRUN] On a real machine
> > The unmodified kernel booted in QEMU with one hart, with this program added to the file system:
> >
> > ```text id="nullptr-out"
> > $ nullptr
> > load from address 0 worked
> > usertrap(): unexpected scause 0xf pid=3
> >             sepc=0x3a stval=0x0
> > $ nullptr 1048576
> > usertrap(): unexpected scause 0xd pid=4
> >             sepc=0x24 stval=0x100000
> > ```
> >
> > The first run is PID 3 because `init` is PID 1 and the shell PID 2; the second command gets the next PID. scause `0xf` is 15 and `0xd` is 13, and stval `0x100000` is 1048576. The values of sepc are the offsets of the store and the load inside the program, which depend on the compiler.

### Question 8. A copy that crosses pages {#copyout-pages}

`copyout()` copies 5000 bytes to a user address whose offset within its page is 4000. How many times does its loop call `walkaddr()`? What happens if the destination was added with `sbrklazy()` and has never been touched, and what if it lies in the program's text?

> [!SOLUTION] Show solution
>
> 1. Counting from the start of the first page, the copy covers offsets 4000 to $4000 + 5000 - 1 = 8999$. Pages begin at 0, 4096 and 8192, so the bytes lie in three pages, and [the loop](/xv6-copyin-and-copyout#copyout) runs three times. The pieces are
>
>    $$\begin{aligned} 4096 - 4000 &= 96,\\ &\phantom{=}\ 4096,\\ 5000 - 96 - 4096 &= 808. \end{aligned}$$
> 2. Dividing 5000 by 4096 and rounding up gives two, which is the trap in the question: the number of pages depends on where the copy starts.
> 3. A never-touched lazy page has no valid entry, so `walkaddr()` returns 0. [`copyout()`](xv6:kernel/vm.c#copyout) then calls `vmfault()` itself, which allocates a zeroed page, maps it with R, W and U and returns its physical address, and the copy goes on. `copyin()` does the same, so a `write()` from an untouched lazy buffer succeeds and writes zero bytes, that is, bytes whose value is 0.
> 4. The kernel must call `vmfault()` itself because no page fault happens here. The kernel reaches the physical page through its own direct mapping, so the hardware never sees a user-mode access that `usertrap()` could handle. Without these calls a system call on lazily allocated memory would fail, although the same access from user code works.
> 5. Text pages are mapped without W. `copyout()` checks [`PTE_W`](xv6:kernel/vm.c#L364) and returns -1 when it is clear, so a `read()` into the program's own code fails instead of overwriting the code. A destination in the stack guard fails as well: `walkaddr()` refuses the page because U is clear, and `vmfault()` refuses it because it is mapped.

### Question 9. Fork without copying {#cow}

xv6's `fork()` copies every page of the parent. What does that cost for a parent of 100 pages that calls `exec()` right after forking, and what would you change to make `fork()` copy-on-write?

> [!SOLUTION] Show solution
>
> 1. `kfork()` calls [`uvmcopy()`](xv6:kernel/vm.c#uvmcopy), which, for every page below `p->sz` that has a valid entry, allocates a new page with `kalloc()`, copies 4096 bytes into it and maps it in the child with the same flags. Lazy pages that were never touched have no entry and are skipped; the child faults them in later.
> 2. For 100 pages that is 100 allocations and $100 \times 4096 = 409600$ bytes copied. If the child calls `exec()` at once, all of it is freed again without ever being read. That is the common case, since a shell forks for every command. The general idea is in [the operating-systems chapter on copy-on-write](/demand-paging-and-copy-on-write#copy-on-write).
> 3. A [copy-on-write fork for xv6](/xv6-labs-virtual-memory#cow-plan) needs four changes.
>    - `uvmcopy()` maps the child's entry to the parent's physical page instead of a copy, clears `PTE_W` in both entries, and marks both with one of the two RSW bits that the hardware leaves to software, so the kernel can tell a copy-on-write page from a read-only one.
>    - Each physical page gets a reference count, an array indexed by the physical address divided by 4096. `kalloc()` sets it to 1, `uvmcopy()` increments it, and `kfree()` decrements it and frees the page only at 0.
>    - `usertrap()` handles a store page fault, scause 15, on a marked page: it allocates a page, copies the old one, maps the copy with `PTE_W` and drops one reference to the old page.
>    - `copyout()` does the same before it writes, because kernel writes go through the direct map and never fault. Without this, its `PTE_W` check would make every `read()` into a shared page fail.
> 4. The parent's entries change while it is in the kernel, and [`userret` flushes the TLB](/xv6-labs-virtual-memory#uvmcopy) before it returns to user space, so no stale writable entry survives. The site's page on [copy-on-write](xv6:concept/copy-on-write) leads to a lab that builds this design step by step.

## Traps and system calls {#traps}

These questions follow one system call from the `ecall` to the `sret`. They draw on [the trampoline](/xv6-trampoline-and-uservec), [usertrap and the return to user space](/xv6-usertrap-and-return), [system calls](/xv6-system-calls) and [device interrupts](/xv6-device-interrupts-and-kerneltrap).

### Question 10. Why sscratch {#sscratch}

The first instruction of `uservec` is `csrw sscratch, a0`. Why does `uservec` need sscratch at all, and how can it find the trapframe with one `li` instruction?

> [!SOLUTION] Show solution
>
> 1. When the trap arrives, all general-purpose registers hold user values that must be saved before anything else happens. A store needs an address in a register, and `uservec` has no free register. It [parks the user's a0 in sscratch](/xv6-trampoline-and-uservec#sscratch), a CSR that user code cannot touch, which frees a0 to hold an address:
>
> ```asm id="uservec-top"
>         # save user a0 in sscratch so
>         # a0 can be used to get at TRAPFRAME.
>         csrw sscratch, a0
>
>         # each process has a separate p->trapframe memory area,
>         # but it's mapped to the same virtual address
>         # (TRAPFRAME) in every process's user page table.
>         li a0, TRAPFRAME
> ```
>
> [The start of `uservec`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trampoline.S#L30-L37).
>
> 2. The address must be a constant, because there is no memory it could be read from yet. xv6 maps every process's trapframe page at the same virtual address, TRAPFRAME, just below the trampoline, in every user page table. The same instruction works for every process, while the physical page behind it differs.
> 3. After saving the other registers, `uservec` reads the user's a0 back from sscratch and stores it in the trapframe's `a0` slot with `sd t0, 112(a0)`. Then it loads the kernel stack pointer, the hart id, the address of `usertrap()` and the kernel satp from the start of the trapframe. `prepare_return()` wrote those four values on the previous return to user space.

### Question 11. How many satp writes? {#satp-writes}

During one system call, how many times is satp written, and which page table is in use while the first instructions of `uservec` run? Why is every satp write surrounded by two `sfence.vma` instructions, and why does `userret` begin with `fence.i`?

> [!SOLUTION] Show solution
>
> 1. Twice. `uservec` [installs the kernel page table](/xv6-trampoline-and-uservec#satp-switch) before it calls `usertrap()`, and `userret` installs the user page table again before `sret`. Figure 2 shows the whole path.
> 2. The trap itself does not change satp. The first instructions of `uservec` run in S-mode with the user page table still installed. That is why the trampoline and the trapframe must both be mapped in every user page table, and why neither has the U bit.
> 3. Between the two writes the kernel runs on the kernel page table. If the system call blocks, the scheduler and other processes' kernel code run on the same kernel page table, so a context switch inside the kernel never touches satp.
> 4. The first `sfence.vma` makes earlier memory accesses complete before the switch, including stores to page-table memory, which the hardware walker is not otherwise guaranteed to see. The second discards every translation cached under the old satp. [`kvminithart()`](xv6:kernel/vm.c#kvminithart) uses the same pair when each hart turns paging on.
> 5. `fence.i` makes the hart's instruction fetches see earlier stores to memory. `kexec()` writes a new program's code through the kernel's direct map, with ordinary stores, and the process may then run for the first time on a hart whose instruction cache holds stale bytes. The comment in [`userret`](xv6:kernel/trampoline.S#L107) gives exactly this reason. [The RISC-V chapter on fence.i](/riscv-csrs-fence-i-and-the-extension-landscape#fence-i) explains the instruction.
>
> ![A table of eight steps of a write system call, top to bottom, with the privilege mode on the left and the page table in use on the right. The ecall in the user stub runs in U-mode on the user table. uservec saving registers runs in S-mode, still on the user table. The csrw satp in uservec switches to the kernel table and is highlighted as the first satp write. usertrap, syscall and sys_write run in S-mode on the kernel table, as does prepare_return setting stvec to uservec. The csrw satp in userret switches back to the user table and is highlighted as the second write. Restoring the registers and sret run in S-mode on the user table, and the stub then returns in U-mode.](figures/trap-path.svg)
>
> *Figure 2. One system call, with the two writes of satp highlighted.*

### Question 12. Arguments in, result out {#write-trace}

A user program calls `write(1, buf, 5)`. Trace how the three arguments and the system-call number reach `sys_write()`, and how the return value gets back to the program. What would happen if `usertrap()` forgot to add 4 to the saved program counter?

> [!SOLUTION] Show solution
>
> 1. The C compiler passes the arguments in a0, a1 and a2, as the calling convention requires. The stub that `usys.pl` generates loads `SYS_write`, which is 16, into a7 and executes `ecall`.
> 2. `uservec` saves every register in the trapframe. [`usertrap()`](xv6:kernel/trap.c#usertrap) sees scause 8, checks `killed()`, [adds 4 to `p->trapframe->epc`](/xv6-usertrap-and-return#syscall-branch), turns interrupts on and calls [`syscall()`](xv6:kernel/syscall.c#syscall). That reads the number from `p->trapframe->a7`, checks that it is in range and has an entry, and calls entry 16 of the `syscalls` array, `sys_write()`.
> 3. `sys_write()` fetches its arguments with `argint()` and `argaddr()`, which read `p->trapframe->a0` to `a5` through `argraw()`. It does not trust them. The pointer is checked later, when `copyin()` walks the page table.
> 4. `syscall()` stores the return value in `p->trapframe->a0`. `userret` restores every register from the trapframe, a0 last, so the stub returns that value. Writing the result into the a0 register itself would be useless, because `userret` overwrites all registers from the trapframe.
> 5. sepc points at the `ecall` itself. Without the 4, `sret` would return to the same `ecall`, and the program would make the same system call again and again for ever. Interrupts come on only after `usertrap()` has saved sepc and read scause, because an interrupt would overwrite both.

<Quiz id="q3" />

### Question 13. A new system call {#add-syscall}

What does xv6 do with a system-call number it does not know? Which files do you change to add a system call named `hello`?

> [!SOLUTION] Show solution
>
> 1. `syscall()` prints the PID, the process name and the number with "unknown sys call", and returns -1 in a0. The process carries on. xv6 has 22 system calls, numbered 1 to 22, the last being `sync`. Number 0 is never valid, because the test is `num > 0`.
> 2. Adding `hello` touches [five files](/xv6-system-calls#lab):
>    - `kernel/syscall.h` gets the next number, 23;
>    - `kernel/syscall.c` gets an `extern` declaration and an entry in `syscalls`;
>    - `kernel/sysproc.c` or `kernel/sysfile.c` gets the implementation, `sys_hello`, which fetches its arguments with `argint()` and its relatives;
>    - `user/usys.pl` gets one `entry("hello")` line, which generates the stub;
>    - `user/user.h` gets the prototype.
> 3. A user program that tests the call also needs a line in `UPROGS` in the Makefile. The site's page on [the system-call table](xv6:concept/syscall-table) leads to a lab that adds a system call this way, and [the first lab chapter](/xv6-labs-system-calls-and-scheduling#readcount-spec) adds `getreadcount` with the same five edits.

### Question 14. Traps inside the kernel {#kerneltrap-sepc}

Why must `kerneltrap()` keep sepc and sstatus in local variables and write them back at the end? And why does only hart 0 increment `ticks`?

> [!SOLUTION] Show solution
>
> 1. A timer interrupt in the kernel makes [`kerneltrap()`](xv6:kernel/trap.c#kerneltrap) call `yield()` when a process is running, and another process runs on this hart. That process can take its own traps, and [every trap overwrites sepc and sstatus](/xv6-device-interrupts-and-kerneltrap#kerneltrap). When the yielding process resumes, possibly much later, the two CSRs hold someone else's values. So `kerneltrap()` copies them to its own stack at entry and writes them back just before it returns to `kernelvec`, whose `sret` needs them.
> 2. Every hart takes its own timer interrupts. If every hart incremented `ticks`, the counter would advance once per interrupt on each of them, and on a machine with three harts `pause()` would sleep for a third of the time it asked for. [`clockintr()`](xv6:kernel/trap.c#clockintr) lets [only hart 0 update the counter](/xv6-device-interrupts-and-kerneltrap#clockintr), so `ticks` counts tenths of a second whatever the number of harts. The other harts only set their own next interrupt in stimecmp.

### Question 15. The window before sret {#intr-off-window}

`prepare_return()` turns interrupts off before it writes stvec. What would go wrong without `intr_off()`?

> [!SOLUTION] Show solution
>
> 1. [`prepare_return()`](xv6:kernel/trap.c#prepare_return) points stvec at `uservec`, because the next trap will come from user space. From that moment until `sret`, the hart is still in S-mode, running kernel code on the kernel page table.
> 2. Most of the window runs on the kernel page table: the rest of `prepare_return()`, the return to `usertrap()` or `forkret()`, and `userret` up to its `csrw satp`. An interrupt there would jump to `uservec`, whose first store into the trapframe faults, because the kernel page table does not map TRAPFRAME. Since stvec still points at `uservec`, that fault enters `uservec` again, and the hart loops on the same fault for ever without printing a word. In the last instructions of `userret`, after the user page table is installed, the stores would succeed: `uservec` would overwrite the trapframe with half-restored registers, switch to the kernel stack and call `usertrap()`, which finds SPP set to S and panics with "usertrap: not from user mode". The comment in the code calls a trap from kernel code to `usertrap()` a disaster.
> 3. With interrupts off [no trap can happen in the window](/xv6-usertrap-and-return#prepare-return). `prepare_return()` sets SPIE, and `sret` copies SPIE into SIE, so interrupts come back on exactly when the hart enters user mode.

## Processes and scheduling {#processes}

These questions draw on [struct proc](/xv6-struct-proc), [fork, exit, wait and kill](/xv6-fork-exit-wait-kill), [exec](/xv6-exec), [the scheduler](/xv6-scheduler-and-swtch) and [sleep and wakeup](/xv6-sleep-and-wakeup). The best answers say who holds which lock at each moment.

### Question 16. Two return values {#fork-returns}

`fork()` returns 0 in the child and the child's PID in the parent. Where in the kernel do the two values come from? Trace the child's first trip from the scheduler to user space.

> [!SOLUTION] Show solution
>
> 1. [`kfork()`](xv6:kernel/proc.c#kfork) copies the parent's trapframe into the child's, so the child will resume at the same user pc with the same registers, and then sets the child's `trapframe->a0` to 0. The parent's value is the return value of `kfork()`, the child's PID, which `syscall()` stores in the parent's `trapframe->a0`.
> 2. The child never executes `kfork()`, so its 0 must be placed in its trapframe in advance. [`allocproc()`](xv6:kernel/proc.c#allocproc) set the child's `context.ra` to `forkret` and `context.sp` to the top of its kernel stack.
> 3. The scheduler finds the child RUNNABLE while holding its `p->lock`, marks it RUNNING and calls `swtch()`. `swtch()` loads sp with the top of the child's empty kernel stack and ra with `forkret`, and its final `ret` jumps there.
> 4. [`forkret()`](/xv6-first-process#forkret) releases `p->lock`, which the scheduler acquired (Question 18 explains why it is still held), calls `prepare_return()` and jumps to `userret` with the child's satp. `userret` switches page tables, restores the registers from the copied trapframe, with a0 equal to 0, and executes `sret`.
> 5. The child resumes after the parent's `ecall`, because the parent's `usertrap()` had already added 4 to `epc` before `kfork()` copied the trapframe.

### Question 17. What swtch saves {#swtch-registers}

`swtch` saves only ra, sp and s0 to s11. How many registers does `struct context` hold? Why does `swtch` leave out the other registers, including the program counter and tp?

> [!SOLUTION] Show solution
>
> 1. `swtch` is called as an ordinary function from `sched()` and `scheduler()`. Under the calling convention a caller must assume that a call destroys the caller-saved registers, t0 to t6 and a0 to a7, so the compiler has already saved any it still needs. `swtch` only has to preserve what a callee must preserve: the 12 registers s0 to s11, and sp. It also saves ra, the address it will return to. `struct context` holds [these 14 registers](/xv6-scheduler-and-swtch#callee-saved) ([proc.h](xv6:kernel/proc.h#L2)).
> 2. The program counter is not saved separately, because ra plays its role. The final `ret` of `swtch` jumps to the restored ra, so `swtch` returns into whichever function called it on the other side.
> 3. tp holds the id of the hart, which `mycpu()` reads. It belongs to the hart, not to the thread: a process that switched out on hart 0 may resume on hart 1, and there tp must say 1. The kernel's own code never uses gp, so there is nothing to preserve.
> 4. User registers are a different matter. `uservec` saves all of them in the trapframe on every trap. `swtch` switches between kernel threads, which are always in the middle of a function call. The site's concept page on [the context switch](xv6:concept/context-switch-steps) walks the code.

### Question 18. The lock held across swtch {#lock-handoff}

Why must a process hold `p->lock` when it calls `sched()`, and who releases that lock?

> [!SOLUTION] Show solution
>
> 1. A process that gives up the CPU first changes its state, to RUNNABLE in `yield()`, SLEEPING in `sleep()` or ZOMBIE in `kexit()`, and then calls [`sched()`](xv6:kernel/proc.c#sched), which panics unless `p->lock` is held. The lock stays held across `swtch()` and is released on the other side: by `scheduler()` after its `swtch()` returns, or by `forkret()` for a new process. Figure 3 shows the handoff.
> 2. Consider `yield()` without that rule. As soon as the state is RUNNABLE, the scheduler on another hart could pick the process and switch to its context while this hart is still inside `swtch()`, saving registers into that same context and still running on the process's kernel stack. Two harts would run on one stack. Holding `p->lock` [until the switch is complete](/xv6-scheduler-and-swtch#yield) makes the other hart wait in `acquire()`.
> 3. The same lock protects `sleep()`. `wakeup()` needs `p->lock` to change SLEEPING to RUNNABLE, so it cannot act while a process is halfway into sleeping. The site's tour of [swtch and the lock handoff](https://xv6.jyotiprakash.org/tours/13-swtch-and-the-lock-handoff.html) steps through it.
>
> ![Two lanes with time running down, hart 0 on the left and hart 1 on the right. On hart 0, process P in yield acquires p->lock, sets RUNNABLE and calls sched, then swtch to hart 0's scheduler, which releases p->lock. On hart 1, the scheduler reaches P during that time and spins in acquire on p->lock; only after hart 0's release does it get the lock, mark P RUNNING and swtch to P, which returns from sched and releases p->lock in yield. A bar beside hart 0 shows p->lock held from yield's acquire until the scheduler's release.](figures/lock-handoff.svg)
>
> *Figure 3. p->lock is acquired by the process and released by the scheduler on the other side of swtch.*

### Question 19. Through the scheduler {#scheduler-thread}

Why does xv6 switch from one process to the next through a per-hart scheduler thread, instead of directly? And why can a process not free its own kernel stack in `exit()`?

> [!SOLUTION] Show solution
>
> 1. Each hart's `scheduler()` runs on that hart's slice of `stack0`, with its own context in `struct cpu`. [Switching through it](/xv6-scheduler-and-swtch#why-scheduler) means the old process is completely off its kernel stack, and its `p->lock` released, before any decision about the next one is made.
> 2. The scheduler also gives the hart something to run when no process is RUNNABLE: the scheduler loop itself, which waits with `wfi`. A direct switch would always need a process to switch to.
> 3. [`kexit()`](xv6:kernel/proc.c#kexit) runs on the exiting process's own kernel stack, so it cannot free that stack, or the page table and trapframe, while it is still using them. It closes the files, gives the children to `init`, sets ZOMBIE and switches away for the last time.
> 4. The parent's `kwait()` later calls `freeproc()` on the zombie from the parent's own stack, which frees the trapframe and the user memory and marks the slot UNUSED. The kernel stack itself is never freed: `proc_mapstacks()` gave every slot its page at boot, and the slot keeps it.

<Quiz id="q4" />

### Question 20. A global wait_lock {#wait-lock}

`p->parent` is protected by the global `wait_lock` instead of by `p->lock`. Why?

> [!SOLUTION] Show solution
>
> 1. `kexit()` and `kwait()` must both look at two processes at once, a child and its parent. With only per-process locks, an exiting child would hold its own lock and want its parent's, while the parent in `kwait()` holds its own and inspects the child's. Two locks taken in opposite orders can deadlock.
> 2. [`wait_lock`](/xv6-fork-exit-wait-kill#wait-lock) is one lock that both take first; the comment above [its declaration](xv6:kernel/proc.c#L27) says it "must be acquired before any p->lock". Under it, `kexit()` reparents the children, wakes the parent and sets its own state to ZOMBIE, and [`kwait()`](xv6:kernel/proc.c#kwait) scans for children.
> 3. The wakeup cannot be lost: `kwait()` calls `sleep_prepare()` before it releases `wait_lock`, and `kexit()` calls `wakeup()` while holding it. `kfork()` also sets the child's `parent` field under `wait_lock`.

### Question 21. Interrupts in the scheduler loop {#scheduler-wfi}

The scheduler loop begins with `intr_on()` followed at once by `intr_off()`, and it executes `wfi` when it finds nothing to run. After each `swtch()` returns it also sets `mycpu()->intena` to 0. Explain all three.

> [!SOLUTION] Show solution
>
> 1. The scheduler runs with interrupts off almost all the time, because it holds a `p->lock` while it examines each process. If interrupts stayed off for good while every process waited for the disk or the console, the interrupt that would wake one of them could never be taken, and the machine would hang. The [short `intr_on()`](/xv6-scheduler-and-swtch#interrupt-window) lets a pending interrupt in once per round ([`scheduler()`](xv6:kernel/proc.c#scheduler)).
> 2. `wfi` stops the hart until an interrupt is pending, instead of spinning through the process table. The RISC-V privileged specification requires `wfi` to wake up for a pending interrupt that is enabled in sie even while SIE is clear, so an interrupt that arrived after the scan ends the wait at once, and the next round's `intr_on()` takes it.
> 3. Interrupts must stay off from the scan to the `wfi`. If an interrupt were taken in between, its handler could make a process RUNNABLE after the scan had found none, and `wfi` would then sleep with nothing pending, until some later interrupt. The comment calls this the race between an interrupt and `wfi`.
> 4. The [intena reset](xv6:kernel/proc.c#L456) protects the same window, as [its section](/xv6-scheduler-and-swtch#intena-reset) of the scheduler chapter shows. When the process gave up the CPU, the `push_off()` in its `acquire(&p->lock)` recorded in `mycpu()->intena` whether interrupts were on, which is 1 for a process that sleeps inside a system call, so after the scheduler's `swtch()` returns, `intena` may say 1. (`sched()` saves `intena` before its `swtch()` and puts it back only when the process runs again.) The scheduler's `release(&p->lock)` would then turn interrupts on in the middle of the scan. Setting `intena` to 0 makes that release leave them off.

### Question 22. Building the argument stack {#exec-stack}

`exec` copies the arguments "a" and "bc" onto a new stack whose top is at address 12288. What is sp after the strings and the argv array are pushed? What happens if `exec` fails after it has started building the new image?

> [!SOLUTION] Show solution
>
> 1. Each string is [pushed with its terminating zero byte](/xv6-exec#stack), and sp is then rounded down to a multiple of 16:
>
> ```c id="exec-stack"
>   // Copy argument strings into new stack, remember their
>   // addresses in ustack[].
>   for (argc = 0; argv[argc]; argc++) {
>     sp -= strlen(argv[argc]) + 1;
>     sp -= sp % 16; // riscv sp must be 16-byte aligned
>     if (sp < stackbase)
>       goto bad;
>     if (copyout(pagetable, sz, sp, argv[argc], strlen(argv[argc]) + 1) < 0)
>       goto bad;
>     ustack[argc] = sp;
>   }
>   ustack[argc] = 0;
>
>   // push a copy of ustack[], the array of argv[] pointers.
>   sp -= (argc + 1) * sizeof(uint64);
>   sp -= sp % 16;
> ```
>
> [The argument copy](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L99-L114) in `kexec()`.
>
> 2. "a" needs 2 bytes: $12288 - 2 = 12286$, rounded down to 12272. "bc" needs 3 bytes: $12272 - 3 = 12269$, rounded down to 12256.
> 3. The array holds three pointers of 8 bytes each, the two arguments and a terminating 0: $12256 - 24 = 12232$, rounded down to 12224. So sp is 12224, and the same value becomes a1, the `argv` of `main()`.
> 4. Up to its [commit point](/xv6-exec#commit) `kexec()` builds everything in a new page table and leaves the process's old image alone. Any failure jumps to `bad`, which frees the new page table and returns -1, and the caller carries on in its old program. After the commit, where `p->pagetable` is replaced, nothing can fail, so the old image is freed.
> 5. The number of arguments is bounded before `kexec()` runs: `sys_exec()` copies at most `MAXARG` pointers, the last of which must be the terminating 0.

### Question 23. The lost wakeup {#lost-wakeup}

A wakeup arrives after `sleep_prepare()` has registered the channel but before the process calls `sleep()`. Prove that the wakeup is not lost. Then explain why every caller wraps the sleep in a `while` loop that tests its condition again.

> [!SOLUTION] Show solution
>
> 1. `sleep_prepare(chan)` sets `p->chan` under `p->lock` while the caller still holds its condition lock, for a pipe `pi->lock`. The caller then releases the condition lock and calls `sleep()`.
> 2. The waker changes the condition under the condition lock and then calls `wakeup(chan)`. For every process, under its `p->lock`, [`wakeup()`](xv6:kernel/proc.c#wakeup) clears `p->chan` if it equals `chan`, and makes the process RUNNABLE if it is SLEEPING. In the window the sleeper is still RUNNING, so `wakeup()` only clears its `p->chan`.
> 3. `sleep()` takes `p->lock` and tests `p->chan`:
>
> ```c id="sleep-up"
> void
> sleep(void)
> {
>   struct proc *p = myproc();
>
>   acquire(&p->lock);
>   if (p->chan != 0) {
>     p->state = SLEEPING;
>     sched();
>   }
>   release(&p->lock);
> }
> ```
>
> Full function: [`sleep()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L561-L572).
>
> 4. The channel is 0, so `sleep()` returns at once without sleeping. The caller loops, takes the condition lock, finds the condition true and goes on. The wakeup was recorded in `p->chan`. Figure 4 shows this order.
> 5. The other two orders are safe as well. A wakeup before `sleep_prepare()` happened while the waker held the condition lock, and the sleeper tests the condition under that lock before registering, so it sees the change and never sleeps. A wakeup after `sleep()` has set SLEEPING finds the process SLEEPING and makes it RUNNABLE. Because `sleep()` tests and sets under `p->lock`, and `wakeup()` tests and clears under the same lock, [no fourth order exists](/xv6-sleep-and-wakeup#proof).
> 6. The `while` loop is needed because a return from `sleep()` does not mean the condition holds. `wakeup()` wakes every process registered on the channel: if two readers wait on an empty pipe and one byte arrives, both wake, the first takes the byte, and the second finds the pipe empty again. With an `if`, the second reader would go on as if data were there, and `piperead()` would return 0 bytes, which the program takes for end of file. `kkill()` also makes a sleeper RUNNABLE without any wakeup, and the loop is where the callers check `killed()`. The site's tour of [sleep and wakeup](https://xv6.jyotiprakash.org/tours/16-sleep-and-wakeup.html) shows the same interleavings.
>
> ![Two lanes with time running down, the sleeper on the left and the waker on the right. The sleeper acquires the pipe lock, finds the pipe empty, calls sleep_prepare, which sets chan to the address of nread, and releases the lock. In the window that follows, the waker acquires the lock, adds a byte and calls wakeup on the same channel, which clears chan to 0 and leaves the state RUNNING, and releases the lock. Then the sleeper calls sleep, sees that chan is 0 and returns without sleeping, takes the lock again, finds a byte and reads it.](figures/sleep-window.svg)
>
> *Figure 4. A wakeup in the window between sleep_prepare() and sleep() is recorded by clearing the channel.*

### Question 24. Where a killed process dies {#kill}

`kill(pid)` returns at once. Where does the victim actually die, and what if it is asleep? What would go wrong if `kkill(0)` were allowed?

> [!SOLUTION] Show solution
>
> 1. [`kkill()`](xv6:kernel/proc.c#kkill) only sets `p->killed` and, if the victim is SLEEPING, makes it RUNNABLE. It does not touch the victim's memory or files, because the victim may be in the middle of a system call, holding locks or halfway through a file-system transaction.
> 2. The victim [ends itself in `usertrap()`](/xv6-usertrap-and-return#killed). On entry for a system call, and again before returning to user space, it checks `killed(p)` and, if it is set, calls `kexit(-1)`. At both points it holds no locks.
> 3. A sleeping victim returns from `sleep()` into its caller's loop, and the loops that can wait for a long time check `killed()`: `piperead()`, `pipewrite()`, `kwait()` and `consoleread()` return -1. The system call then returns, and `usertrap()` finishes the job. The disk wait in `virtio_disk_rw()` does not check, because abandoning a request would leave the file system half updated; the process dies after the operation completes.
> 4. Every UNUSED slot of the process table has PID 0. A search for PID 0 would find one and set its `killed` flag, and `allocproc()` does not clear that flag, so the next process created in that slot would die at its first trap. `kkill()` therefore [returns -1 for PID 0](xv6:kernel/proc.c#L605) before it searches, as [the fork chapter](/xv6-fork-exit-wait-kill#kill-zero) shows.

## Locks and multicore {#locks}

Lock questions usually come with a scenario: two harts, an interrupt, a particular order of events. They draw on [spinlocks](/xv6-spinlocks), [sleep-locks and lock ordering](/xv6-sleeplocks-and-lock-ordering) and [multicore xv6](/xv6-multicore).

### Question 25. A lost list node {#list-race}

A function inserts node `n` at the head of a shared list with two statements, `n->next = *head;` and then `*head = n;`. Two harts run it at the same time. Describe an interleaving that loses a node, and fix the function with xv6's locks.

> [!SOLUTION] Show solution
>
> 1. Let `head` point at node X. Hart A runs the first statement for its node A, so A's `next` is X. Before A runs the second statement, hart B runs both statements for its node B: B's `next` is X and `head` is B. Then A sets `head` to A. The list is now A then X. Node B is lost, although both insertions completed.
> 2. The two statements form a read-modify-write of `head` that must happen as one step. Put a spinlock next to the list, and call [`acquire()`](/xv6-spinlocks#acquire) on it before the first statement and `release()` after the second. [`kfree()`](xv6:kernel/kalloc.c#kfree) does exactly this with `kmem.lock` when it pushes a page onto the free list.
> 3. The lock also orders memory. `acquire()` uses an atomic swap with acquire ordering and `release()` a store with release ordering, so the next hart to take the lock sees both the new `head` and the new node's `next`. Question 27 explains why the release needs that ordering.

### Question 26. Interrupts and nested locks {#push-off}

Why does `acquire()` disable interrupts, and why with `push_off()` rather than `intr_off()`? A hart with interrupts enabled acquires three locks: what are `noff` and `intena`? And why does `myproc()` call `push_off()` too?

> [!SOLUTION] Show solution
>
> 1. Suppose a system call on hart 0 holds `tickslock`, as `sys_pause()` does while it reads `ticks`, and a timer interrupt arrives on the same hart. `clockintr()` tries to acquire `tickslock` and spins for ever, because the holder is the code it interrupted, which cannot run again until the handler returns. Keeping interrupts off while a spinlock is held rules this out.
> 2. Locks nest. If `acquire()` called `intr_off()` and `release()` called `intr_on()`, releasing the inner of two locks would turn interrupts on while the outer one is still held, and the deadlock would be back. [`push_off()`](/xv6-spinlocks#push-off) counts the nesting and remembers whether interrupts were on before the outermost call:
>
> ```c id="push-pop-up"
> void
> push_off(void)
> {
>   // disable interrupts to prevent an involuntary context
>   // switch while using mycpu().
>   uint64 flags = rc_sstatus(SSTATUS_SIE);
>   int old = !!(flags & SSTATUS_SIE);
>
>   if (mycpu()->noff == 0)
>     mycpu()->intena = old;
>   mycpu()->noff += 1;
> }
>
> void
> pop_off(void)
> {
>   struct cpu *c = mycpu();
>   if (intr_get())
>     panic("pop_off - interruptible");
>   if (c->noff < 1)
>     panic("pop_off");
>   c->noff -= 1;
>   if (c->noff == 0 && c->intena)
>     intr_on();
> }
> ```
>
> [The two functions](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/spinlock.c#L92-L116).
>
> 3. After three acquires that began with interrupts on, `noff` is 3 and `intena` is 1. After the three releases `noff` is back at 0, and interrupts are turned on again. Had interrupts been off at the first acquire, `intena` would be 0 and they would stay off.
> 4. [`myproc()`](xv6:kernel/proc.c#myproc) reads tp to find this hart's `struct cpu` and then reads its `proc` field. A timer interrupt between the two reads could make the process yield and resume on another hart, and it would then read the entry of the hart it left, whose current process may by now be a different one. With interrupts off the process [cannot move between the reads](/xv6-multicore#one-hart). The pointer stays right afterwards, because a process is the same `struct proc` on every hart.

### Question 27. Releasing with a plain store {#release-store}

`release()` clears `lk->locked` with `__atomic_store_n` and release ordering instead of a plain assignment. What could go wrong with `lk->locked = 0`?

> [!SOLUTION] Show solution
>
> 1. Two things could reorder the code. The compiler may move ordinary loads and stores of the critical section past a plain assignment, since nothing tells it that the assignment is special. And the RISC-V memory model allows the hardware to make the store to `locked` visible to other harts before earlier stores of the critical section.
> 2. Either way, another hart could take the lock and read the protected data before the previous holder's updates are visible. For the free list, it could read a stale pointer and hand out the same page twice.
> 3. The [release store](/xv6-spinlocks#ordering) forbids both reorderings. On RISC-V it compiles to `fence rw,w` followed by the store of zero, as the comment in [`release()`](xv6:kernel/spinlock.c#release) shows, and the matching `amoswap.w.aq` in `acquire()` keeps later accesses after the swap. The comment also notes that the C standard allows a plain assignment to be carried out by several stores, which a lock word cannot tolerate. [The RISC-V chapter on atomics](/riscv-atomics-lr-sc-and-amos#aq-rl) covers the aq and rl bits.

### Question 28. Spin or sleep {#sleeplock-rules}

Why may an interrupt handler never acquire a sleep-lock? Why is `bcache.lock` a spinlock while each buffer's lock is a sleep-lock? And what does `sched()` check to catch a process that sleeps while holding a spinlock?

> [!SOLUTION] Show solution
>
> 1. [`acquiresleep()`](xv6:kernel/sleeplock.c#acquiresleep) sleeps while the lock is held, and sleeping marks `myproc()` SLEEPING and calls `sched()`. An interrupt handler runs on whatever thread it interrupted, often with spinlocks held by that thread, and sometimes with no process at all, when it interrupts the scheduler. It would put an unrelated process to sleep, or find no process to put to sleep.
> 2. [`sched()`](xv6:kernel/proc.c#sched) panics with "sched locks" unless `mycpu()->noff` is exactly 1, that is, unless `p->lock` is the only spinlock held. Sleeping with another spinlock held would leave interrupts off and make every other hart that wants the lock spin until this process runs again.
> 3. A buffer is held for a long time, across a disk read or write that sleeps until the disk interrupt. A spinlock cannot be held while sleeping, and spinning for the length of a disk access would waste the CPU. So each `struct buf` has a sleep-lock.
> 4. `bcache.lock` protects only the list of buffers and their reference counts, and `bget()` holds it for a short scan. A sleep-lock is itself built from a spinlock and a sleep, so it would only add cost here. [Choosing a spinlock or a sleep-lock](/xv6-sleeplocks-and-lock-ordering#spin-vs-sleep) gives the general rule.

<Quiz id="q5" />

### Question 29. Locks along a path {#namex-locks}

`namex()` releases the lock on a directory before it locks the next component of the path. Show the deadlocks this avoids.

> [!SOLUTION] Show solution
>
> 1. In each step [`namex()`](xv6:kernel/fs.c#namex) locks the current directory, calls `dirlookup()`, which returns the next inode with a reference but without a lock, then calls `iunlockput()` on the current directory. Only in the next step does it lock the next one.
> 2. For the path element ".", the next inode is the current directory itself. Locking it while still holding the same lock would make the process wait for itself.
> 3. For "..", one process resolving `a/b/..` would hold b and want a, while another walking from a down to b holds a and wants b. If each kept its lock, the two would deadlock. Because `namex()` releases the parent first, a process holds [at most one directory lock at a time](/xv6-directories-and-paths#namex-locks) here, and no cycle can form.
> 4. The reference returned by `dirlookup()` keeps the next inode's table entry from being reused while it is not locked. The lock protects only its contents.

### Question 30. No TLB shootdown {#no-shootdown}

xv6 runs on several harts but never sends a TLB shootdown to another hart. Why is that safe?

> [!SOLUTION] Show solution
>
> 1. A shootdown is needed when one hart changes a page table that another hart may have cached in its TLB. xv6 has two kinds of page table. The kernel page table is built once at boot and never changes afterwards.
> 2. A user page table belongs to one process, and a process runs on at most one hart at a time, since xv6 has no threads that share an address space. The table changes only in that process's own system calls, such as `sbrk()` and `exec()`, or in `vmfault()` from its own traps, on the hart where it is running.
> 3. Every entry to the kernel installs the kernel page table, and every return to user space installs the user page table, each with `sfence.vma` around the write. A hart that ran the process earlier flushed its TLB when it left user mode, and the hart that changes the table flushes before returning to user space. No hart can use a stale entry.
> 4. [The multicore chapter](/xv6-multicore#shootdown) checks this argument against the code. A kernel with threads, or with shared memory between processes, loses this argument and must send an interrupt to every hart that may cache the changed entry.

## The file system {#fs}

File-system questions mix arithmetic on the disk layout with reasoning about crashes. They draw on [the disk layout and the buffer cache](/xv6-disk-layout-and-buffer-cache), [the log](/xv6-logging), [crash recovery](/xv6-crash-recovery), [inodes](/xv6-inodes), [directories](/xv6-directories-and-paths) and [file descriptors](/xv6-file-descriptors).

### Question 31. Finding an inode {#inode-block}

On the default xv6 disk, which block holds inode 20, and where in that block is it? Where does the data area begin?

> [!SOLUTION] Show solution
>
> 1. `mkfs` puts the boot block at 0 and the superblock at 1, then the log from block 2: `LOGBLOCKS` = 30 data blocks plus one header block, so `nlog` is 31. The inodes start right after the log, at $2 + 31 = 33$.
> 2. `struct dinode` holds four shorts, a `uint` size and 13 block addresses:
>
>    $$4 \times 2 + 4 + 13 \times 4 = 64 \text{ bytes}.$$
>
>    A 1024-byte block therefore holds $1024 / 64 = 16$ inodes, which is `IPB`.
> 3. [`IBLOCK(20)`](/xv6-disk-layout-and-buffer-cache#find) is $\lfloor 20 / 16 \rfloor + 33 = 34$. Inode 20 is entry $20 - 16 = 4$ of block 34, at byte offset $4 \times 64 = 256$.
> 4. `mkfs` makes 200 inodes in $\lfloor 200 / 16 \rfloor + 1 = 13$ blocks, 33 to 45. One bitmap block follows at 46, since 2000 blocks need fewer than the 8192 bits of one block, and the data area begins at block 47.

### Question 32. How full can the log get? {#log-capacity}

How many file-system operations can be inside the log at once? How many disk writes does a commit of n logged blocks take, and why does a large `write()` become several transactions?

> [!SOLUTION] Show solution
>
> 1. [`begin_op()`](xv6:kernel/log.c#begin_op) reserves the worst case for every operation in progress. It admits a new one only if the blocks already logged, plus `MAXOPBLOCKS` = 10 for each running operation and for the new one, still fit in `LOGBLOCKS` = 30. With an empty log the test is
>
>    $$(\mathit{outstanding} + 1) \times 10 \le 30,$$
>
>    so up to 3 operations run together, and a fourth [sleeps until a commit frees the log](/xv6-logging#begin-op).
> 2. [`commit()`](xv6:kernel/log.c#commit) writes the n blocks into the log (n writes), the header with their block numbers (one write, the commit point), the n blocks to their home locations (n writes) and the header again with a count of zero (one write): $2n + 2$ writes in all.
> 3. Each operation must stay within [its budget of 10 blocks](/xv6-logging#write-budget). [`filewrite()`](xv6:kernel/file.c#filewrite) therefore splits a large `write()` into pieces of at most
>
>    $$\frac{10 - 1 - 1 - 2}{2} \times 1024 = 3072 \text{ bytes},$$
>
>    one transaction each, leaving room for the inode, an indirect block, bitmap blocks and two blocks of slop for writes that do not start on a block boundary. A crash can then leave a large write partly done, although each piece is all or nothing.

<Quiz id="q6" />

### Question 33. The commit point {#commit-point}

Why is the first `write_head()` in `commit()` the commit point? Say what recovery does if the machine crashes (a) after `write_log()` but before `write_head()`, (b) after `write_head()` but before `install_trans()`, (c) halfway through `install_trans()`, and (d) after `install_trans()` but before the second `write_head()`. Finally, (e) the machine crashes again while it is recovering: is the file system still safe, and which property makes it so?

> [!SOLUTION] Show solution
>
> 1. The header on disk holds a count and the list of logged block numbers. Before the first `write_head()` the count on disk is zero, and recovery ignores the log. After it, the count says how many logged blocks to install. Writing that one block is [the single moment](/xv6-crash-recovery#commit-point) at which the transaction becomes durable. xv6 relies on the disk to write a block entirely or not at all.
> 2. Case (a): the header still says zero blocks. Recovery installs nothing, and the file system looks as if the operation never happened. That is consistent.
> 3. Case (b): the header lists the blocks. [`recover_from_log()`](xv6:kernel/log.c#recover_from_log) copies every logged block to its home location and clears the header. The operation is complete.
> 4. Case (c): some home blocks are new and some old. Recovery copies all of them again, which rewrites the new ones with the same data and fixes the old ones. The operation is complete.
> 5. Case (d): every home block is new, but the header still lists them. Recovery copies them once more, which changes nothing, and clears the header.
> 6. Case (e): recovery installs the logged blocks and only then clears the header. If the crash comes before the header is cleared, the next boot runs the same recovery again. That is safe because installing is [idempotent](/xv6-crash-recovery#idempotent): each step copies a whole logged block over its home block, so doing it twice gives the same result as doing it once. A log of operations such as "add 1 to this counter" would not have this property, because a crash during recovery would apply some of them twice.
> 7. Only in case (a) is the operation lost, and then it is lost entirely. Figure 5 lays out the first four cases, and the site's tour of [crash recovery](https://xv6.jyotiprakash.org/tours/32-crash-recovery.html) replays them. The general idea is [journaling](/free-space-performance-and-recovery#journaling).
>
> ![The four steps of commit drawn top to bottom on the left: write_log copies the logged blocks into the log; write_head writes the count, marked as the commit point; install_trans copies the blocks to their home locations; write_head writes a count of zero. Crash points a to d sit between and beside the steps, each with its outcome on the right: a, the header says zero blocks, nothing is replayed and the operation is lost; b, recovery replays all blocks and the operation is done; c, recovery replays all blocks again and the operation is done; d, recovery replays the blocks once more, harmlessly, and clears the header.](figures/log-crash.svg)
>
> *Figure 5. The crash points of a commit and what recovery does after each.*

### Question 34. The largest file {#max-file}

What is the largest file xv6 can store, and which block of the file holds byte 20000? How would a doubly-indirect block change the limit?

> [!SOLUTION] Show solution
>
> 1. An inode has `NDIRECT` = 12 direct block addresses and one indirect block. A 1024-byte indirect block holds $1024 / 4 = 256$ addresses. [`MAXFILE`](/xv6-inodes#max-size) is $12 + 256 = 268$ blocks, which is $268 \times 1024 = 274432$ bytes, or 268 KiB.
> 2. Byte 20000 lies in file block $\lfloor 20000 / 1024 \rfloor = 19$, at offset $20000 - 19 \times 1024 = 544$. Block 19 is past the 12 direct ones, so [`bmap()`](xv6:kernel/fs.c#bmap) finds it in entry $19 - 12 = 7$ of the indirect block.
> 3. The on-disk inode must stay 64 bytes, so a doubly-indirect block replaces one direct address. With 11 direct addresses, one indirect and one doubly-indirect block, a file can have
>
>    $$11 + 256 + 256 \times 256 = 65803$$
>
>    blocks, a little over 64 MiB. [The capstone chapter](/xv6-capstone-projects#bigfile-layout) builds this change.

### Question 35. ref and nlink {#ref-nlink}

What is the difference between `ip->ref` and `ip->nlink`? Why can `iput()` write to the disk, and why must every call to it sit inside a transaction?

> [!SOLUTION] Show solution
>
> 1. [`nlink`](/xv6-inodes#ref-nlink) counts the directory entries that name the inode, and it is stored on disk. `ref` counts references in memory: open files, current directories and kernel code that is using the inode. A file can be unlinked, with `nlink` 0, while a process still has it open, with `ref` above 0. Its data must survive until the last reference goes away.
> 2. When [`iput()`](xv6:kernel/fs.c#iput) drops the last reference to an inode whose `nlink` is 0, it frees the file. `itrunc()` frees its data blocks, then the reference count drops, and only then `ifree()` clears the type on disk, which makes the inode number available to `ialloc()` again. Both write through `log_write()`, which panics outside a transaction.
> 3. So every path that may drop the last reference wraps it in `begin_op()` and `end_op()`: `fileclose()` does, and `kexit()` does for the current directory.
> 4. If the machine crashes between the unlink and the last close, the inode stays allocated on disk with `nlink` 0. At the next boot [`ireclaim()`](/xv6-crash-recovery#orphans), called from `fsinit()`, finds such orphans and frees them.

### Question 36. Out of buffers {#bget}

All 30 buffers of the cache are in use and another block is needed. What does `bget()` do? Why must the cache lookup and the recycling of a buffer happen under one lock?

> [!SOLUTION] Show solution
>
> 1. `NBUF` is 30. [`bget()`](xv6:kernel/bio.c#bget) first looks for a cached copy of the block, then scans from the least recently used end for a buffer whose reference count is 0. If every buffer is in use, it panics with "bget: no buffers". xv6 treats running out as a bug and does not wait for a buffer.
> 2. If [lookup and recycling](/xv6-disk-layout-and-buffer-cache#atomic) were separate critical sections, two processes could both miss block 42, both recycle a buffer for it, and the cache would hold two copies of one block. Each copy would be changed on its own, and one of the updates would be lost.
> 3. Holding `bcache.lock` from the miss until the buffer is labelled with its block number keeps at most one buffer per block. That in turn is what makes a buffer's sleep-lock a lock on the block.

## Devices {#devices}

Device questions are about who may sleep, who may spin and where the data lives. They draw on [the console and the UART](/xv6-console-and-uart), [the virtio queues](/xv6-virtio-queues) and [one disk request from start to end](/xv6-disk-request-end-to-end).

### Question 37. Two ways to print {#uart-paths}

`printk()` sends characters with `uartputc_sync()`, which spins, while `write()` to the console uses `uartwrite()`, which sleeps. Why are there two paths? And why is `tx_lock` a sleep-lock?

> [!SOLUTION] Show solution
>
> 1. [`printk()`](/xv6-console-and-uart#output-paths) may be called from anywhere: from interrupt handlers, with spinlocks held, and from `panic()`. None of those callers may sleep, and during a panic much of the kernel may be broken. [`uartputc_sync()`](xv6:kernel/uart.c#uartputc_sync) turns interrupts off, spins until the UART can take a byte and writes it. It depends on nothing but the UART's registers.
> 2. A `write()` from a program may send many bytes, and the UART is slow. Spinning for every byte would waste the CPU. [`uartwrite()`](xv6:kernel/uart.c#uartwrite) registers on `tx_chan` with `sleep_prepare()`, writes a byte if the transmitter is idle and otherwise calls `sleep()` until `uartintr()` reports that it is. Registering first means an interrupt between the test and the sleep is not lost.
> 3. `tx_lock` keeps the bytes of one `write()` together, so two programs' output does not interleave character by character. Its holder [sleeps while holding it](/xv6-console-and-uart#uartwrite), and a spinlock may not be held across a sleep. A sleep-lock may, so `tx_lock` is one.

### Question 38. Editing a line {#console-edit}

In `consoleintr()`, what does Ctrl-U do? Why does the console keep three indices, r, w and e, into its 128-byte input buffer?

> [!SOLUTION] Show solution
>
> 1. The buffer is a ring of `INPUT_BUF_SIZE` = 128 bytes with three counters. r is the next byte `consoleread()` will hand out. w marks the end of the finished input, the completed lines. e marks the end of everything typed so far, including the line still being edited.
> 2. [Editing](/xv6-console-and-uart#consoleintr) happens only between w and e. Backspace removes one character if e is ahead of w, and Ctrl-U removes characters back to the last newline, but never past w ([`consoleintr()`](xv6:kernel/console.c#consoleintr)). A completed line can no longer be edited, because a reader may already have taken part of it.
> 3. `consoleread()` waits while r equals w, so it sees only completed lines. `consoleintr()` moves w up to e and wakes the readers when a newline or Ctrl-D arrives, or when the buffer is full. If no process reads, typed characters pile up until 128 are waiting, and further characters are dropped.

### Question 39. Three descriptors {#virtio-descs}

A virtio block request uses three descriptors. What does each describe, why do they hold physical addresses, and how many requests can be in flight with `NUM` = 8? At which sector does block 42 start?

> [!SOLUTION] Show solution
>
> 1. The first descriptor points at a request header with the operation, read or write, and the sector. The second points at the buffer's data, 1024 bytes, marked device-writable for a read. The third points at a one-byte status that the device writes when it is done ([`virtio_disk_rw()`](xv6:kernel/virtio_disk.c#virtio_disk_rw)). The legacy virtio block interface wants header, data and status in separate descriptors.
> 2. The device reads and writes memory by DMA, which does not go through the hart's page tables, so it needs physical addresses. xv6 can pass kernel pointers unchanged because the kernel maps RAM at virtual addresses equal to the physical ones.
> 3. With 8 descriptors and 3 per request, at most $\lfloor 8 / 3 \rfloor = 2$ requests can be outstanding. A third request [sleeps in `virtio_disk_rw()`](/xv6-virtio-queues#alloc) until a completion frees descriptors.
> 4. A sector is 512 bytes and a block 1024, so block 42 starts at sector $42 \times 2 = 84$.
> 5. Before it increases the available index, the driver executes `io_fence()`. Without the fence, the device could see the new index before the ring entry and the descriptors that it announces.

<Quiz id="q7" />

## Pipes and the shell {#shell}

The last group comes from [pipes](/xv6-pipes), [the shell's parser](/xv6-shell-parsing) and [the shell running commands](/xv6-shell-running-commands), where descriptors, `fork()` and `exec()` meet.

### Question 40. Pipe counters {#pipe-counters}

A pipe has `nwrite` = 1300 and `nread` = 900. How many bytes does it hold, where will the next byte written go, and why does xv6 not wrap the counters at `PIPESIZE`?

> [!SOLUTION] Show solution
>
> 1. The pipe holds $1300 - 900 = 400$ bytes. `PIPESIZE` is 512, so the next byte written goes to `data[276]`, since $1300 \bmod 512 = 276$, and the next byte read comes from `data[388]`, since $900 \bmod 512 = 388$.
> 2. Because [the counters only grow](/xv6-pipes#struct-pipe), the pipe is empty when `nread` equals `nwrite` and full when `nwrite` equals `nread + PIPESIZE` ([`pipewrite()`](xv6:kernel/pipe.c#pipewrite)). If the counters were wrapped into 0 to 511, both states would show equal indices, and the pipe would need a separate count or one unused slot.
> 3. The counters are 32-bit unsigned numbers and wrap after 4 GiB. The difference stays right, because unsigned subtraction is modular, and the slot stays right, because 512 divides $2^{32}$.

### Question 41. Two commands, one pipe {#pipeline}

For the command `a | b`, how many processes does the shell create? Why must the process that sets up the pipe close both ends after forking? When does `b`'s `read()` return 0, and what happens to `a` if `b` exits early?

> [!SOLUTION] Show solution
>
> 1. The shell's main loop forks a child to run every command. That child runs [the pipe case](/xv6-shell-running-commands#pipeline) of `runcmd()`:
>
> ```c id="runcmd-pipe-up"
>   case PIPE:
>     pcmd = (struct pipecmd *)cmd;
>     if (pipe(p) < 0)
>       panic("pipe");
>     if (fork1() == 0) {
>       close(1);
>       dup(p[1]);
>       close(p[0]);
>       close(p[1]);
>       runcmd(pcmd->left);
>     }
>     if (fork1() == 0) {
>       close(0);
>       dup(p[0]);
>       close(p[0]);
>       close(p[1]);
>       runcmd(pcmd->right);
>     }
>     close(p[0]);
>     close(p[1]);
>     wait(0);
>     wait(0);
>     break;
> ```
>
> [The pipe case](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L101-L123) of `runcmd()`.
>
> 2. It forks one child for `a`, with its standard output on the pipe, and one for `b`, with its standard input on the pipe, then closes both ends and waits for both. That makes three processes, and the middle one never runs `exec()`; it only waits. Figure 6 shows the descriptors.
> 3. [`piperead()`](xv6:kernel/pipe.c#piperead) sleeps while the pipe is empty and a write end is open. It returns 0 only when the pipe is empty and every write descriptor has been closed, in every process that had a copy. The middle process got a copy of `p[1]` from `pipe()`. If it kept that copy, `b` would wait for ever after `a` had finished ([closing the ends nobody uses](/xv6-shell-running-commands#closing)).
> 4. `pipewrite()` checks before each byte whether the read end is still open, and returns -1 if it is not. xv6 has no signals, so there is no SIGPIPE: the writer just sees an error, and xv6's `cat`, for example, prints "cat: write error" and exits. That is why the middle process also closes `p[0]`: a stray read end would keep `a` writing into a pipe nobody reads, until it fills and `a` sleeps for ever. The site's [tour of pipes](https://xv6.jyotiprakash.org/tours/39-pipes.html) follows the bytes.
>
> ![Three process boxes. The shell's child for the pipe node has closed both pipe ends and only waits. Process a has descriptor 0 on the console, descriptor 1 on the pipe's write end and descriptor 2 on the console. Process b has descriptor 0 on the pipe's read end and descriptors 1 and 2 on the console. Between a and b, a pipe buffer of 512 bytes with arrows from a's descriptor 1 into the pipe and from the pipe to b's descriptor 0.](figures/pipeline-fds.svg)
>
> *Figure 6. The descriptors of `a | b` after the setup: one writer, one reader, and nobody else holding an end.*

### Question 42. cd and longer pipelines {#cd-builtin}

Why is `cd` built into the shell? Why does the parser turn `a | b | c` into a right-nested tree, and how many processes does that pipeline use?

> [!SOLUTION] Show solution
>
> 1. The current directory belongs to a process, in `p->cwd`. If the shell forked a child to run `cd`, the child would change its own directory and exit, and the shell's would stay where it was. So [the shell's `main()`](xv6:user/sh.c#main) [recognises a line](/xv6-shell-running-commands#cd) that starts with "cd " and calls `chdir()` itself.
> 2. [`parsepipe()`](xv6:user/sh.c#parsepipe) parses one command, and if the next token is `|`, it calls itself for the rest of the line and builds a pipe node of the command and that result. For `a | b | c` the result is a pipe of `a` and the pipe of `b` and `c`.
> 3. The shell forks one child for the outer pipe node. That child forks a process for `a` and one for the inner pipe node, which forks processes for `b` and `c`. That is [five processes](/xv6-shell-running-commands#process-count), of which three run programs.

<Quiz id="q8" />

## Predict, then run {#lab}

Two short programs end the chapter. Add each to `UPROGS` in the Makefile of your checkout, for example as a line `$U/_limits\`, rebuild with `make qemu`, and run it from the shell. Write your prediction down first. The answers show the output of the unmodified kernel with one hart.

### Question 43. Two limits {#limits}

What two numbers does `limits` print? Which descriptor does each successful `open()` return?

```c title="limits.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int nfiles = 0, nkids = 0, pid, p[2];
  char c;

  pipe(p);
  while ((pid = fork()) > 0)
    nkids++;
  if (pid == 0) {   // a child: block until the parent closes the pipe
    close(p[1]);
    read(p[0], &c, 1);
    exit(0);
  }
  close(p[0]);
  close(p[1]);
  while (wait(0) > 0)
    ;
  printf("fork() succeeded %d times\n", nkids);

  while (open("README", 0) >= 0)
    nfiles++;
  printf("open() succeeded %d times\n", nfiles);
  exit(0);
}
```

> [!SOLUTION] Show solution
>
> 1. `NPROC` is 64. While `limits` runs, the table holds `init`, the shell and `limits` itself, so 61 slots are free. `fork()` succeeds 61 times, and then `allocproc()` finds no UNUSED slot and `fork()` returns -1. Each child blocks in `read()` until the parent closes the pipe, so all of them stay alive while the parent forks. The parent then closes both ends, every child reads end of file and exits, and the parent collects them all with `wait()`.
> 2. [`fdalloc()`](xv6:kernel/sysfile.c#fdalloc) returns [the lowest free slot](/xv6-file-descriptors#fd-table) of `p->ofile`. A program starts with descriptors 0, 1 and 2 open, inherited from `init` through the shell, and `NOFILE` is 16. With the pipe closed, `open()` returns 3, then 4, and so on up to 15, which is 13 times. The shell relies on the same rule for redirection: it closes descriptor 0 and opens a file, which lands in slot 0.
>
> ```text id="limits-out"
> $ limits
> fork() succeeded 61 times
> open() succeeded 13 times
> ```

### Question 44. A shared offset {#offset}

What does `offset` print? What would it print if `fork()` gave the child its own copy of the file offset?

```c title="offset.c"
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int
main(void)
{
  char buf[32];
  int fd = open("out", O_CREATE | O_WRONLY | O_TRUNC);

  if (fork() == 0) {
    write(fd, "child\n", 6);
    exit(0);
  }
  wait(0);
  write(fd, "parent\n", 7);
  close(fd);

  fd = open("out", O_RDONLY);
  int n = read(fd, buf, sizeof(buf));
  write(1, buf, n);
  exit(0);
}
```

> [!SOLUTION] Show solution
>
> 1. `fork()` copies the descriptor table, but both copies of descriptor 3 point at [the same `struct file`](/xv6-file-descriptors#sharing), and the offset lives in that `struct file`. The child writes 6 bytes at offset 0 and moves the shared offset to 6. The parent waits, then writes 7 bytes at offset 6, which leaves the offset at 13. The file holds both lines:
>
> ```text id="offset-out"
> $ offset
> child
> parent
> ```
>
> 2. With private offsets, the parent's write would start at offset 0 and overwrite the child's 6 bytes, and the file would hold only the parent's line. The shared offset is what lets two commands in a row, run by one shell with its output redirected to a file, write one after the other into that file.
> 3. When the child exits, `kexit()` closes its descriptor 3, which only drops the reference count of the shared `struct file` from 2 to 1. [`fileclose()`](xv6:kernel/file.c#fileclose) releases the inode only at the last close, the parent's.

If you can answer these without opening the boxes, the [RISC-V interview questions](/riscv-interview-questions) cover the machine underneath, and [the capstone projects](/xv6-capstone-projects) ask you to extend xv6 yourself.
