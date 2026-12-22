---
title: "xv6 Boot II: main(), the Waiting Harts and the Hand-Off to the Scheduler"
slug: "xv6-main-and-the-other-harts"
date: "2026-12-22"
updated: "2026-12-22"
description: "What xv6 does between the mret into main() and the first scheduler loop: hart 0 builds the shared kernel while the other harts wait on a release/acquire flag, kvminithart() turns paging on in each hart, main() becomes the scheduler on its boot stack, and the common boot failures are traced to the place where each one stops."
tags: [xv6, risc-v, boot, main, paging, satp, memory-ordering, acquire-release, scheduler, multicore]
series: "xv6"
series_order: 4
teaches: [xv6-main-init-order, xv6-started-flag, xv6-kvminithart-paging-on, xv6-main-becomes-scheduler, xv6-boot-failures]
mentions: [rvwmo-memory-model, aq-rl-bits, satp-format, tlb-and-sfence-vma, plic-per-hart-context-map]
prerequisites: [xv6-boot-entry-and-start, riscv-satp-tlb-and-page-faults, riscv-loads-stores-and-memory-ordering]
merged_from: []
---

When `start()` executes `mret`, every hart of the machine arrives at the first line of `main()` in supervisor mode. Paging is off, interrupts are off, each hart runs on [its own slice of `stack0`](/xv6-boot-entry-and-start#entry), and its hart ID sits in [the `tp` register](/xv6-boot-entry-and-start#tp). A moment later the console shows a `$` prompt. This chapter reads the part of that path that belongs to `main()`: hart 0 builds the kernel while the other harts wait, one flag tells them it has finished, one register write per hart turns on paging, and `main()` turns into the scheduler without ever returning. The last sections trace the common boot failures to the place where each one stops, and a lab watches `main()` at work and then breaks it.

**Prerequisites:** [xv6 Boot I](/xv6-boot-entry-and-start) for `_entry`, `stack0` and `start()`; [the satp register](/riscv-satp-tlb-and-page-faults#satp) and [when sfence.vma is needed](/riscv-satp-tlb-and-page-faults#sfence-forms); [the RISC-V memory model](/riscv-loads-stores-and-memory-ordering#rvwmo) and [acquire and release in C](/riscv-atomics-lr-sc-and-amos#c11).

## What the boot prints {#boot-output}

`make qemu` boots xv6 on three harts unless you set `CPUS` to another number. Before the first prompt the console shows:

```text id="boot-out"
xv6 kernel is booting

hart 2 starting
hart 1 starting
init: starting sh
$ 
```

Hart 0 prints the banner from `main()`. Harts 1 and 2 each print one line when hart 0 lets them go. They race for the console, so on another boot the two lines may appear in the other order. `printk()` holds a lock while it prints, so the two lines never mix their characters. `init: starting sh` is the first output of a user program, the first process, and the `$` comes from the shell that it starts; [the first process](/xv6-first-process) follows that part of the story. Everything before those two lines happens in `main()`, and Figure 1 places it on a timeline of the three harts.

![Two lanes with time running down: hart 0 on the left, and on the right what harts 1 and 2 each do. Both lanes start at mret into main. Hart 0 prints the banner and runs the initialization calls from consoleinit to userinit, with kvminithart marked as paging on, then stores started = 1 with release ordering and calls scheduler. Harts 1 and 2 spin on started with acquire loads until that store, then each prints hart N starting, runs kvminithart, trapinithart and plicinithart, and calls scheduler. At the bottom, one of the three schedulers runs process 1.](figures/boot-timeline.svg)

*Figure 1. One hart builds the shared kernel; the others wait, then set up only their own registers. All three end in the scheduler.*

## Hart 0 builds the kernel {#hart0}

`main()` first asks which hart it is running on. [cpuid()](xv6:kernel/proc.c#cpuid) returns the value of `tp`, which `start()` set to the hart's ID. Hart 0 takes the first branch and initializes the kernel, one subsystem at a time:

```c id="main-hart0"
void
main()
{
  if (cpuid() == 0) {
    consoleinit();
    printkinit();
    printk("\n");
    printk("xv6 kernel is booting\n");
    printk("\n");
    kinit();            // physical page allocator
    kvminit();          // create kernel page table
    kvminithart();      // turn on paging
    procinit();         // process table
    trapinit();         // trap vectors
    trapinithart();     // install kernel trap vector
    plicinit();         // set up interrupt controller
    plicinithart();     // ask PLIC for device interrupts
    binit();            // buffer cache
    iinit();            // inode table
    fileinit();         // file table
    virtio_disk_init(); // emulated hard disk
    userinit();         // first user process

    __atomic_store_n(&started, 1, __ATOMIC_RELEASE);
```

Hart 0's branch, from [kernel/main.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/main.c#L10-L33).

Each call sets up one piece of the kernel, and most of them need something that an earlier call built. The table lists what each one does and what it relies on. Later chapters open each call in turn; here the order is the lesson.

| Call | What it sets up | What it needs first |
|---|---|---|
| `consoleinit()` | the UART, and the console's read and write functions in `devsw` | nothing |
| `printkinit()` | the name of the lock that keeps lines of `printk()` whole | nothing |
| `kinit()` | the free list of physical pages, from the end of the kernel to `PHYSTOP` | nothing |
| `kvminit()` | the kernel page table, including a kernel stack for each of the 64 process slots | pages from `kalloc()` |
| `kvminithart()` | paging on, for hart 0 | the kernel page table |
| `procinit()` | each slot's lock, the state `UNUSED`, the slot's kernel-stack address | nothing |
| `trapinit()` | the lock of the tick counter | nothing |
| `trapinithart()` | `stvec` pointing at `kernelvec`, for hart 0 | nothing |
| `plicinit()` | priority 1 for the UART (IRQ 10) and the disk (IRQ 1) | nothing |
| `plicinithart()` | hart 0's enable bits and threshold in the PLIC | nothing |
| `binit()`, `iinit()`, `fileinit()` | the buffer cache, the inode table, the file table | nothing |
| `virtio_disk_init()` | the disk's queues, and the device told that the driver is ready | pages from `kalloc()` |
| `userinit()` | the first process, runnable, with no user memory yet | the process table, `kalloc()`, the inode table |

Some of these orders are strict. `kvminit()` builds the page table out of pages that `kalloc()` hands out, so `kinit()` must run first. If it did not, the first `kalloc()` would find an empty list and return 0, and `kvmmake()` would try to build the page table at address 0, where there is no memory. `kvminithart()` can load the table into `satp` only after it exists. `virtio_disk_init()` takes pages for the disk's queues from `kalloc()`. `userinit()` needs almost everything: a process slot, pages for the trapframe and the page table, and a reference to the root directory's slot in the inode table. Other orders are loose. `procinit()` only computes where each slot's kernel stack lives (the stacks themselves were mapped inside `kvminit()`), and `binit()`, `iinit()` and `fileinit()` initialize locks and empty tables, so they could trade places.

Two calls deserve a closer look. `consoleinit()` comes first because it programs the UART that `printk()` writes to, so every call after it can report a problem. `printkinit()`, on the other hand, does almost nothing: it calls `initlock()` on the print lock, which sets the lock's name and sets `locked` and `cpu` to 0. The lock is a global variable, so it already held zeros, and a spinlock full of zeros is a free spinlock. The lock would work even without the call.

Two things never happen in `main()`. Nothing reads the disk, and nothing turns on interrupts. `start()` set the enable bits for external and timer interrupts in `sie`, but the global switch, the SIE bit of `sstatus`, stays 0 for the whole function, so supervisor interrupts stay disabled. Both facts come back when the first process needs the file system. The site's tour of [main(): one hart builds the kernel](https://xv6.jyotiprakash.org/tours/03-main-one-hart-builds-the-kernel.html) walks the same calls with links into each one.

<Quiz id="q1" />

## The other harts wait for a flag {#started}

Every hart other than hart 0 takes the second branch:

```c id="main-others"
  } else {
    while (__atomic_load_n(&started, __ATOMIC_ACQUIRE) == 0)
      ;

    printk("hart %d starting\n", cpuid());
    kvminithart();  // turn on paging
    trapinithart(); // install kernel trap vector
    plicinithart(); // ask PLIC for device interrupts
  }

  scheduler();
}
```

The other harts' branch and the end of the function, from [kernel/main.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/main.c#L34-L45).

Such a hart spins until `started` becomes 1, prints its line and then runs only the three calls whose effect lives in the hart itself rather than in shared memory. `kvminithart()` writes this hart's `satp`: each hart has its own `satp`, so each one turns on paging for itself, and all of them load the same kernel page table. `trapinithart()` writes this hart's `stvec`. `plicinithart()` writes this hart's own entries in the interrupt controller:

```c id="plicinithart-up"
void
plicinithart(void)
{
  int hart = cpuid();

  // set enable bits for this hart's S-mode
  // for the uart and virtio disk.
  *(uint32 *)PLIC_SENABLE(hart) = (1 << UART0_IRQ) | (1 << VIRTIO0_IRQ);

  // set this hart's S-mode priority threshold to 0.
  *(uint32 *)PLIC_SPRIORITY(hart) = 0;
}
```

Full function: [`plicinithart()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/plic.c#L19-L30).

The PLIC keeps a separate set of enable bits and a separate threshold for each hart's supervisor mode, so every hart must write its own; [the PLIC chapter](/riscv-plic#harts) explains these per-hart contexts. Everything else, from the free list to the file table, is shared memory that hart 0 has already built. Running those calls a second time would wipe it: a second `kinit()`, for example, would put every page back on the free list, including the pages that now hold the kernel page table.

A waiting hart spins because nothing else is available to it. It cannot sleep, because sleeping needs a process and a scheduler, and waiting for an interrupt would not help, because interrupts are off and nothing would send one. So it reads the flag in a tight loop for as long as hart 0 needs. Systems with firmware avoid the busy wait by leaving the other harts parked in the firmware until the kernel asks the SBI to start them, as [the RISC-V course's boot chapter](/riscv-boot-sbi-and-device-trees#sbi) describes. xv6 boots with no firmware at all, so every hart runs the kernel from its first instruction and the kernel must hold the extra harts back itself. [Multicore xv6](/xv6-multicore#life) returns to these harts once they all run processes.

> [!DEEPER] Going deeper
> **Where the per-hart words live.** On QEMU's virt board the PLIC gives every hart two contexts, one for machine mode and one for supervisor mode, numbered $2h$ and $2h + 1$ for hart $h$. The PLIC specification places the enable bits of context $c$ at offset `0x2000 + 0x80*c` and its threshold at `0x200000 + 0x1000*c`. For the supervisor context of hart $h$ these are `0x2080 + 0x100*h` and `0x201000 + 0x2000*h`, the offsets in `PLIC_SENABLE(hart)` and `PLIC_SPRIORITY(hart)`.
>
> **More harts than slots.** `stack0` and `cpus[]` each have `NCPU` = 8 entries, and nothing in `_entry`, `start()` or `main()` checks the hart ID against that limit; [xv6 Boot I](/xv6-boot-entry-and-start#entry) follows what a ninth hart would overwrite. The Makefile's default of 3 harts stays well inside the limit.

### Release and acquire {#release-acquire}

The flag is written and read with GCC's atomic builtins. Hart 0 stores 1 with `__atomic_store_n()` and release ordering, and the waiting harts load it with `__atomic_load_n()` and acquire ordering. A release store keeps every earlier load and store of its hart before it, and an acquire load keeps every later load and store of its hart after it. Together the pair gives one guarantee: if a hart's acquire load returns the 1 that hart 0's release store wrote, then every store that hart 0 made before the release is visible to everything that hart does after the acquire. Figure 2 shows the two sides.

![Two lanes. Hart 0 on the left makes ordinary stores while it initializes: kernel_pagetable, the process table, devsw[1], the PLIC priorities. Below them a thick line marks the release store started = 1. Hart 1 on the right loads started with acquire ordering and reads 0, 0, then 1. An arrow from the release store to the load that returns 1 is labelled synchronizes with. Below the acquire, hart 1 reads kernel_pagetable in kvminithart and sees the value hart 0 stored. A note at the bottom says that every store above the release is visible to every access below the acquire.](figures/started-handshake.svg)

*Figure 2. The release store and the acquire load that reads it carry all of hart 0's earlier stores across to the waiting hart.*

Suppose the pair were replaced by a plain store and a plain loop. RISC-V's memory model lets another hart observe one hart's stores to different addresses in a different order from the program's. Hart 1 could see `started` become 1 before it sees the store that set `kernel_pagetable`. It would leave the loop, read a page-table pointer of 0 in `kvminithart()` and point `satp` at a root table at physical address 0, where there is none. Its very next instruction fetch would fail, and since hart 1 has not yet set its `stvec`, the failure would be silent. The compiler adds a second risk. `started` is declared `volatile`, which stops the compiler from reading it once and spinning on a register copy, but `volatile` orders nothing else: the compiler may still move hart 0's ordinary stores below a volatile store to the flag. The release and acquire orderings constrain the compiler and the hardware together.

The handshake orders hart 0 against each waiting hart and nothing more. Harts 1 and 2 are not ordered against each other, which is why their lines appear in either order. The site's tour of [memory ordering across harts](https://xv6.jyotiprakash.org/tours/19-memory-ordering-across-harts.html) follows the same pair and the spinlocks that rely on it.

> [!DEEPER] Going deeper
> **The instructions.** The ISA manual's mapping from C atomics to RISC-V turns an acquire load into `lw` followed by `fence r,rw`, and a release store into `fence rw,w` followed by `sw`. Each side needs only a one-sided fence. Older versions of xv6 put a full `__sync_synchronize()` fence before a plain `started = 1` and after a plain spin loop, which orders more than the boot needs and relies on `volatile` to keep the loop reading memory. At this commit the declaration still says `volatile`, although the atomics would work without it.
>
> **What the acquire does not cover.** Fences order the hart's explicit loads and stores. The page-table walks that the hardware makes after `csrw satp` are implicit reads, and a `fence r,rw` does not order them. That is one reason `kvminithart()` begins with its own `sfence.vma`, as the next section shows.

> [!REALRUN] On a real machine
> In a kernel built with the RISC-V GCC cross-compiler, the build's disassembly of `main()`, which interleaves source lines with instructions, shows the spin loop of the waiting harts and, further down, hart 0's store:
>
> ```text id="main-asm"
>     while (__atomic_load_n(&started, __ATOMIC_ACQUIRE) == 0)
>     80000e18:	431c                	lw	a5,0(a4)
>     80000e1a:	0230000f          	fence	r,rw
>     80000e1e:	2781                	sext.w	a5,a5
>     80000e20:	dfe5                	beqz	a5,80000e18 <main+0x16>
>     __atomic_store_n(&started, 1, __ATOMIC_RELEASE);
>     80000ea4:	00007797          	auipc	a5,0x7
>     80000ea8:	9c878793          	addi	a5,a5,-1592 # 8000786c <started>
>     80000eac:	4705                	li	a4,1
>     80000eae:	0310000f          	fence	rw,w
>     80000eb2:	c398                	sw	a4,0(a5)
> ```
>
> The load is followed by `fence r,rw` and the store is preceded by `fence rw,w`, the one-sided fences of the mapping. The `sext.w` and `beqz` are the loop's test against 0, and the addresses depend on the compiler.

<Quiz id="q2" />

<Quiz id="q3" />

## Paging on: kvminithart() {#paging-on}

Hart 0 turns paging on in the middle of its list, and every other hart does it right after the flag. The function is short:

```c id="kvminithart-up"
void
kvminithart()
{
  // wait for any previous writes to the page table memory to finish.
  sfence_vma();

  w_satp(MAKE_SATP(kernel_pagetable));

  // flush stale entries from the TLB.
  sfence_vma();
}
```

Full function: [`kvminithart()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L74-L84).

The value written to `satp` comes from a macro in `kernel/riscv.h`:

```c id="make-satp-up"
// use riscv's sv39 page table scheme.
#define SATP_SV39 (8L << 60)

#define MAKE_SATP(pagetable) (SATP_SV39 | (((uint64)pagetable) >> 12))
```

Lines of [`kernel/riscv.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/riscv.h#L245-L248) that build a `satp` value.

On RV64, `satp` has three fields, shown at the top of Figure 3. The top 4 bits hold the mode, and 8 selects Sv39. The next 16 bits hold the address-space identifier, which xv6 leaves at 0. The low 44 bits hold the physical page number (PPN) of the root page table, which is the table's physical address shifted right by 12 bits, since a page is 4096 bytes. One `csrw` writes all three fields at once.

A friendly example first. If the root page table sat at physical address 0x80400000, the macro would shift it right by 12 bits to get the PPN 0x80400 and add the mode:

$$
\texttt{satp} = 8 \cdot 2^{60} + \texttt{0x80400}.
$$

The real root page table is the first page that `kalloc()` ever handed out, at the top of `kvmmake()`. [`kinit()`](/xv6-kalloc#kinit) frees the pages from the lowest address upward, and each freed page goes to the head of the list, so the head is the highest page of RAM, the one just below `PHYSTOP` (0x88000000). That page starts at `PHYSTOP` − 4096, and its PPN is 0x87fff, the number `satp` should hold in its low bits. The patched kernel of [the lab](#lab) prints `satp` on both sides of the call: `satp 0` before, which is the Bare mode that `start()` wrote, and `satp 8000000000087fff` after, which is mode 8 followed by the PPN 0x87fff in the low bits.

![Top: the 64 bits of satp drawn as three fields, MODE in bits 63 to 60 holding 8, ASID in bits 59 to 44 holding 0, and PPN in bits 43 to 0 holding 0x87fff, the root page table at PHYSTOP minus 4096. Bottom: two columns, virtual addresses on the left and physical addresses on the right. The range from 0x80000000 to PHYSTOP, 0x88000000, maps straight across to the same physical range, and the UART page at 0x10000000 maps across in the same way. A note at the bottom says that the pc after csrw satp holds the same number as before, now a virtual address that maps to itself.](figures/paging-on.svg)

*Figure 3. satp after kvminithart(), and the direct mapping that lets the next instruction run.*

The hart keeps running after the `csrw` because of how the kernel page table is built. Just before the write, the program counter holds a physical address a little above 0x80000000, inside the kernel's code. Right after it, the same number is used as a virtual address. The kernel page table maps everything from 0x80000000 up to `PHYSTOP` to the same physical addresses, a direct mapping, so the next instruction is found where it was. The same holds for the stack in `stack0`, for every global variable, and for the UART registers at 0x10000000 that `printk()` writes. That is why hart 1 can print `hart 1 starting` with paging still off and then switch it on in the middle of its run without noticing: the addresses it uses mean the same thing before and after. [The kernel page table](/xv6-kernel-page-table#kvmmake) builds this mapping in detail.

The two `sfence.vma` instructions do different jobs, as [the satp and TLB chapter](/riscv-satp-tlb-and-page-faults#sfence-forms) explains. The first orders the stores that built the table before the page-table walks that follow. On hart 0 these are its own stores from a moment earlier; on a waiting hart they are hart 0's stores, which the acquire load has made visible to it. The second drops any translations the hart has cached, so that nothing from before the `satp` write is used after it. Writing `satp` does neither of these by itself, and both fences act only on the hart that executes them, which is one more reason every hart runs `kvminithart()` for itself. The site's tour of [the kernel page table and paging on](https://xv6.jyotiprakash.org/tours/24-kernel-page-table-and-paging-on.html) shows the same function from the page-table side.

<Quiz id="q4" />

## main() becomes the scheduler {#becomes-scheduler}

The last line of `main()` on every hart is `scheduler();`, and `scheduler()` never returns. Its first lines:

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

The start of the scheduler, from [kernel/proc.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L428-L442); the site shows [the whole function](xv6:kernel/proc.c#scheduler).

The call changes nothing about the state of the hart. The mode stays supervisor, `satp` keeps the kernel page table, and the stack pointer stays where it was, on the hart's 4096-byte slice of `stack0`. Only the role of the code changes. From here on, that slice of the boot stack is the hart's scheduler stack, for as long as the machine runs. No separate stack is ever allocated for the scheduler, and the per-hart structure has no field for one:

```c id="struct-cpu-up"
struct cpu {
  struct proc *proc;      // The process running on this cpu, or null.
  struct context context; // swtch() here to enter scheduler().
  int noff;               // Depth of push_off() nesting.
  int intena;             // Were interrupts enabled before push_off()?
};
```

The whole of [`struct cpu`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.h#L22-L27).

`context` holds the scheduler's saved registers: the return address, the stack pointer and the 12 callee-saved registers `s0` to `s11`, 14 in all. When the scheduler first switches to a process with [swtch()](xv6:kernel/proc.c#L453), it saves its own registers there ([the scheduler chapter](/xv6-scheduler-and-swtch#struct-context) reads the switch), and the saved stack pointer points into `stack0`. When the process later gives up the hart, `swtch()` loads that context and the scheduler continues on the same slice of the boot stack. A friendly example: if `stack0` began at address $S$, hart 2's stack pointer started at $S + 4096 \cdot 3 = S + 12288$ in `_entry`, and every frame of `start()`, `main()` and `scheduler()` on hart 2 lies just below that address. Figure 4 draws the three slices and what each becomes.

![stack0 drawn as three 4096-byte slices stacked upward from address S, one per hart: hart 0's slice from S to S + 4096, hart 1's from S + 4096 to S + 8192, hart 2's from S + 8192 to S + 12288, where hart 2's first stack pointer sits. Each slice is labelled boot stack, then scheduler stack. A box on the right, cpus[2].context, holds a saved sp with an arrow into hart 2's slice, and a note says that struct cpu has no stack memory. At the bottom, a separate box shows process 1's kernel stack, a separate page at KSTACK(0).](figures/stack-roles.svg)

*Figure 4. Each hart's slice of stack0 serves first as its boot stack and then, without any copy or switch, as its scheduler stack.*

The scheduler is also where supervisor interrupts are enabled for the first time. Each pass of its loop calls `intr_on()` and at once `intr_off()`, so an interrupt that is already pending is taken between the two calls. Such an interrupt [lands on the scheduler stack](/xv6-device-interrupts-and-kerneltrap#scheduler-window): `kernelvec` saves its registers on whatever stack the hart is using, here the slice of `stack0`. That is why `kerneltrap()` yields on a timer tick only when `myproc()` is not 0, since the scheduler has no process that could give up the hart. A hart that finds nothing to run waits for the next interrupt with `wfi`. The patched kernel of the lab prints the interrupt state just before the call, and on hart 0 it reads `interrupts off`.

When the schedulers start scanning, the process table holds exactly one `RUNNABLE` process, the one that `userinit()` made in slot 0. Each scheduler takes a slot's lock before it looks at the state, so only one of them can run it, and whichever gets there first does. The first process may therefore start on any hart.

That first process has no user memory at all. Its first run begins in [forkret()](xv6:kernel/proc.c#forkret), which calls `fsinit()` to read the file system's superblock and then loads `/init` with `kexec()`. Reading the superblock [has to happen there](/xv6-first-process#fsinit) and cannot happen in `main()`: the disk driver waits for the disk's interrupt by sleeping, and sleeping needs a process and enabled interrupts, which `main()` has neither of. The lab shows what goes wrong if you try. [The first process](/xv6-first-process) reads `userinit()` and `forkret()` in full, and the site's page on [the boot process](xv6:concept/boot-process) links every step from `_entry` to the first process.

<Quiz id="q5" />

<Quiz id="q6" />

## When the boot goes wrong {#failures}

Boot failures are hard to read because the system often dies before it can say anything. The question to ask is how far the boot got before the failure: anything that goes wrong before `consoleinit()` runs is silent, a fault before the hart's `trapinithart()` is silent too, because `stvec` does not yet point at a handler, and a wait that never ends prints nothing either. A failure that strikes later can end in `panic()`, which prints its message on the console.

The table lists the common failures, each checked against the code of this commit. The first two rows are mistakes in how QEMU is started rather than in the kernel.

| Mistake | Where it goes wrong | What you see |
|---|---|---|
| QEMU started by hand with a board other than `virt`, such as `sifive_u` | in `start()`, before `mret`: that board's cores follow an older privileged specification with no `menvcfg` register (its first hart has no supervisor mode and lacks even `satp`), so `start()` takes an illegal-instruction trap and no machine-mode handler exists; the board also has no UART of this kind at 0x10000000 and no virtio disk | nothing at all |
| a wrong `-kernel` path | before any hart runs | QEMU's own error message naming the file |
| no PMP entry in `start()` | at the first instruction fetch of `main()` after `mret`: an instruction access fault | nothing at all |
| `medeleg` and `mideleg` left at 0 | in the first process, which waits forever for a disk interrupt that S-mode never receives | the banner, the hart lines, then a hang |
| QEMU started without the disk | in `virtio_disk_init()`, which finds no virtio disk | `panic: could not find virtio disk` |
| `fsinit()` called from `main()` | in `fsinit()`, as it locks a buffer for its first disk read | a kernel trap message and `panic: kerneltrap` (the lab) |

A few rows need a word. `make qemu` always passes `-machine virt`, the kernel file and the disk options, and it rebuilds `kernel/kernel` and `fs.img` first if they are missing, so the first, second and fifth rows happen only when QEMU is started by hand. The PMP row is silent because the banner comes from `main()`, which runs in supervisor mode, after the `mret` that faults. With delegation switched off, the write to `sie` in `start()` has no effect, so neither the disk's interrupt nor the timer's ever reaches the kernel; nothing faults, and the first process simply sleeps forever inside `fsinit()` waiting for its first block. [xv6 Boot I](/xv6-boot-entry-and-start) explains [the PMP entry](/xv6-boot-entry-and-start#pmp) and [the delegation registers](/xv6-boot-entry-and-start#delegation). Figure 5 places every row on the boot path.

![The boot path drawn top to bottom as boxes: QEMU loads the kernel; _entry and start; mret; consoleinit; printkinit and the banner; kinit to plicinithart; binit to fileinit; virtio_disk_init; a dashed box, fsinit moved here; userinit and started; scheduler on each hart; forkret and fsinit in the first process; init, sh and the prompt. A shaded band marked silent covers the boxes from QEMU loading the kernel to consoleinit. Six numbered markers point at the box where each failure stops: 2, a wrong -kernel path, at QEMU loading the kernel; 1, a board other than virt, at _entry and start; 3, no PMP entry, at mret; 5, no disk, a panic at virtio_disk_init; 6, the lab's change, a panic at fsinit moved into main; 4, no delegation, a hang at forkret's fsinit.](figures/failures.svg)

*Figure 5. Where each boot failure stops. Above the console's setup every failure is silent; below it a failure can print a panic, unless it is a wait that never ends.*

For the silent cases the tools are the ones from [the workbench chapter](/xv6-workbench): [QEMU's log of every trap](/xv6-workbench#trap-log), and [gdb attached through a socket file](/xv6-workbench#gdb) with breakpoints at `_entry`, `start` and `main`, which show quickly how far each hart got.

> [!DEEPER] Going deeper
> **Two ways to lose the disk.** `virtio_disk_init()` checks four registers of the disk's register page, `VIRTIO0`: a magic value, the interface version 2, the device type 2 (a block device) and QEMU's vendor id. With no disk attached, QEMU still answers at that address, but with device type 0, so the check fails. The version check fails too if the option `-global virtio-mmio.force-legacy=false` is left out, because QEMU's virtio-mmio devices then present the legacy interface, version 1. Both cases end in the same panic.

<Quiz id="q7" />

## Lab: watch main() work, then break it {#lab}

This lab runs on your own checkout of the series' commit. It first makes hart 0 report each step of `main()` and then moves one call where it does not belong.

**Read.** Read [main()](xv6:kernel/main.c#main) again, then [fsinit()](xv6:kernel/fs.c#fsinit) and the sleep-lock function [acquiresleep()](xv6:kernel/sleeplock.c#acquiresleep).

**Run.** Add a `printk()` after each initialization call, print `satp` around `kvminit()` and `kvminithart()`, and print the interrupt state just before `scheduler()`. The patch starts like this:

```diff id="steps-diff-head"
--- a/kernel/main.c
+++ b/kernel/main.c
@@ -17,18 +17,31 @@
     printk("xv6 kernel is booting\n");
     printk("\n");
     kinit();            // physical page allocator
+    printk("kinit done\n");
     kvminit();          // create kernel page table
+    printk("kvminit done, satp %lx\n", r_satp());
     kvminithart();      // turn on paging
+    printk("kvminithart done, satp %lx\n", r_satp());
```

<details><summary>Full patch</summary>

```diff id="steps-diff"
--- a/kernel/main.c
+++ b/kernel/main.c
@@ -17,18 +17,31 @@
     printk("xv6 kernel is booting\n");
     printk("\n");
     kinit();            // physical page allocator
+    printk("kinit done\n");
     kvminit();          // create kernel page table
+    printk("kvminit done, satp %lx\n", r_satp());
     kvminithart();      // turn on paging
+    printk("kvminithart done, satp %lx\n", r_satp());
     procinit();         // process table
+    printk("procinit done\n");
     trapinit();         // trap vectors
+    printk("trapinit done\n");
     trapinithart();     // install kernel trap vector
+    printk("trapinithart done\n");
     plicinit();         // set up interrupt controller
+    printk("plicinit done\n");
     plicinithart();     // ask PLIC for device interrupts
+    printk("plicinithart done\n");
     binit();            // buffer cache
+    printk("binit done\n");
     iinit();            // inode table
+    printk("iinit done\n");
     fileinit();         // file table
+    printk("fileinit done\n");
     virtio_disk_init(); // emulated hard disk
+    printk("virtio_disk_init done\n");
     userinit();         // first user process
+    printk("userinit done\n");
 
     __atomic_store_n(&started, 1, __ATOMIC_RELEASE);
   } else {
@@ -41,5 +54,7 @@
     plicinithart(); // ask PLIC for device interrupts
   }
 
+  printk("hart %d: interrupts %s, calling scheduler()\n", cpuid(),
+         intr_get() ? "on" : "off");
   scheduler();
 }
```

</details>

Boot it on one hart with `make qemu CPUS=1`, so that the output does not depend on which hart wins a race.

**Observe.** The console shows:

```text id="steps-out"
xv6 kernel is booting

kinit done
kvminit done, satp 0
kvminithart done, satp 8000000000087fff
procinit done
trapinit done
trapinithart done
plicinit done
plicinithart done
binit done
iinit done
fileinit done
virtio_disk_init done
userinit done
hart 0: interrupts off, calling scheduler()
init: starting sh
$ 
```

Every call returns in the order of the source, `satp` changes exactly once, from Bare mode to the Sv39 value worked out earlier, and interrupts are still off when the scheduler starts. With `make qemu` on three harts, the lines from harts 1 and 2 appear after `userinit done`, because they are released only by the store that follows it.

**Change.** Now remove the patch and move the file system's initialization into `main()`, right after the disk driver is ready:

```diff id="fsinit-early-diff"
--- a/kernel/main.c
+++ b/kernel/main.c
@@ -28,6 +28,7 @@
     iinit();            // inode table
     fileinit();         // file table
     virtio_disk_init(); // emulated hard disk
+    fsinit(ROOTDEV);
     userinit();         // first user process
 
     __atomic_store_n(&started, 1, __ATOMIC_RELEASE);
```

**Predict.** The disk driver is initialized at that point, and the buffer cache and the inode table are ready. Before you boot, write down what you expect to happen and why.

**Check.** Booted with `make qemu CPUS=1`, the kernel stops right after the banner:

```text id="fsinit-early-out"
xv6 kernel is booting

scause=0xd sepc=0x... stval=0x30
panic: kerneltrap
```

The value of `sepc` is an address in the kernel's code and depends on the compiler, so it is left out here. Explain the other two values before you open the solution.

> [!SOLUTION] Show solution
> 1. `fsinit()` starts with `readsb()`, which calls `bread()` for block 1. `bread()` finds a free buffer and locks it with `acquiresleep()`:
>
>    ```c id="acquiresleep-up"
>    void
>    acquiresleep(struct sleeplock *lk)
>    {
>      acquire(&lk->lk);
>      while (lk->locked) {
>        sleep_prepare(lk);
>        release(&lk->lk);
>        sleep();
>        acquire(&lk->lk);
>      }
>      lk->locked = 1;
>      lk->pid = myproc()->pid;
>      release(&lk->lk);
>    }
>    ```
>
>    Full function: [`acquiresleep()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sleeplock.c#L21-L34).
> 2. The lock is free, so the loop is skipped, and the function records the owner with `myproc()->pid`. In `main()` no process is running: `myproc()` returns `cpus[0].proc`, which is 0. The load of `pid` therefore reads address $0 + 48 = 48$, the offset of `pid` in `struct proc`: a 24-byte spinlock, a 4-byte `state` padded to 8, the 8-byte `chan`, then `killed` and `xstate` of 4 bytes each.
> 3. Address 48 is not mapped in the kernel page table, so the load raises a load page fault, `scause` 13, printed as `0xd`, and `stval` holds the address, printed as `0x30`. The hart is in supervisor mode with `stvec` pointing at `kernelvec`, so the trap reaches `kerneltrap()`, which prints the three registers and panics because the trap is not a device interrupt.
> 4. Even with an owner to record, the read could not finish. `virtio_disk_rw()` starts the request and then sleeps until the disk's completion interrupt, and in `main()` there is no process to put to sleep and interrupts are off. That is why the call lives in `forkret()`, the first code that runs in a process.

<Quiz id="q8" />

The next chapter opens the first call that hart 0 made with memory, [kinit()](/xv6-kalloc#kinit), and the free list that put the kernel's root page table on the highest page of RAM.
