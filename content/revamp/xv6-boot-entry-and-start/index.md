---
title: "xv6 Boot I: _entry, stack0 and Machine-Mode Setup in start()"
slug: "xv6-boot-entry-and-start"
date: "2026-12-22"
updated: "2026-12-22"
description: "How every hart of xv6 gets from QEMU's boot ROM to main() in supervisor mode: the per-hart stacks that _entry sets up, each machine-mode register that start() writes and why, the Sstc timer, and the mret that drops the hart into supervisor mode."
tags: [xv6, risc-v, boot, machine-mode, mret, pmp, delegation, sstc, kernel]
series: "xv6"
series_order: 3
teaches: [xv6-entry-s, xv6-stack0-per-hart, xv6-start-c, xv6-delegate-all-to-s, xv6-pmp-open-all, xv6-menvcfg-adue, xv6-timerinit-sstc, xv6-tp-hartid, xv6-mret-to-main]
mentions: [qemu-virt-boot-rom, enter-s-from-m, medeleg-mideleg, pmpcfg-pmpaddr, tor-na4-napot, sstc-stimecmp, menvcfg-stce, mcounteren, pte-a-d-bits, mret-sret, misa-mhartid, medany-auipc, riscv-linker-scripts, boot-process]
prerequisites: [xv6-workbench, riscv-boot-sbi-and-device-trees, riscv-supervisor-mode, riscv-timers-clint-and-sstc, riscv-pmp, riscv-assembly-to-executable]
merged_from: []
---

When QEMU starts xv6, every hart begins in machine mode (M-mode) with no stack, no trap handler and address translation off. Two short pieces of code take each hart from there to the kernel's C function `main()` in supervisor mode (S-mode). The first is `_entry` in `kernel/entry.S`, a few instructions of assembly that give the hart a stack. The second is `start()` in `kernel/start.c`, which writes about a dozen machine-mode registers and then executes `mret`. This chapter reads both line by line, explains why each register write is there, and shows what happens when one of them is missing.

**Prerequisites:** [booting a RISC-V machine](/riscv-boot-sbi-and-device-trees) for QEMU's boot ROM and `-bios none`, [supervisor mode](/riscv-supervisor-mode#enter-s) for entering S-mode with `mret`, [timers](/riscv-timers-clint-and-sstc#sstc) for Sstc, [physical memory protection](/riscv-pmp), [from assembly to executable](/riscv-assembly-to-executable) for linker scripts and code models, and [the xv6 workbench](/xv6-workbench) for running xv6 under gdb.

## From power-on to _entry {#reset}

xv6's Makefile starts QEMU with `-machine virt -bios none` and three harts. On the `virt` machine every hart leaves reset in a small boot ROM at address 0x1000, which puts the hart's ID in register `a0` and the address of a device tree in `a1` and jumps to 0x80000000, the first byte of RAM; the RISC-V course [reads the ROM word by word](/riscv-boot-sbi-and-device-trees#boot-rom). Because of `-bios none` there is no firmware in between ([what the option changes](/riscv-boot-sbi-and-device-trees#bios-none)). QEMU has already copied the kernel's ELF image to 0x80000000, so the kernel's first instruction runs in M-mode, the most privileged mode.

The kernel's linker script places the kernel's code at 0x80000000:

```ld id="kernel-ld"
OUTPUT_ARCH( "riscv" )
ENTRY( _entry )

SECTIONS
{
  // ...
  . = 0x80000000;

  .text : {
    kernel/entry.o(_entry)
    *(.text .text.*)
```

The top of [`kernel/kernel.ld`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kernel.ld#L1-L14).

The location counter starts at 0x80000000, so `.text`, the first output section, begins there ([linker scripts](/riscv-assembly-to-executable#linker-script) explains the syntax). `ENTRY(_entry)` only records `_entry`'s address in the ELF header; the boot ROM ignores it and jumps to 0x80000000 whatever is there. The line `kernel/entry.o(_entry)` asks for an input section named `_entry`, but `entry.S` puts its code in the ordinary `.text` section, so that line matches nothing. What actually puts `_entry` first is the order of the object files. The pattern `*(.text .text.*)` takes the `.text` sections in link order, and `entry.o` is the first object in the Makefile's list:

```makefile id="objs"
OBJS = \
  $K/entry.o \
  $K/start.o \
```

The start of the object list in the [Makefile](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/Makefile#L4-L6).

Every hart runs this path at the same time. With three harts, all three execute the ROM, all three jump to 0x80000000, and all three run `_entry` and `start()` in parallel. The code is the same for all of them; only the value of the read-only register `mhartid` differs. No variable in this chapter's code is written by two harts, so nothing here needs a lock. The harts first coordinate in `main()`. xv6 also ignores the device tree: `_entry` overwrites `a0` and `a1` in its first instructions, and the kernel takes the addresses of the UART, the disk and the interrupt controller from constants in `kernel/memlayout.h`.

Figure 1 shows the whole path from reset to the shell. This chapter covers it up to the first instruction of `main()`, which is the general [boot process](xv6:concept/boot-process) made concrete.

![A vertical flow of six boxes. In M-mode: the boot ROM at 0x1000 sets a0 to the hart ID and a1 to the device tree address and jumps to 0x80000000; _entry in entry.S sets sp to stack0 + 4096 times (hartid + 1) and calls start; start() in start.c sets up the CSRs, PMP, the timer and tp. An arrow labelled mret crosses from M-mode to S-mode. In S-mode: main() in main.c, where hart 0 builds the kernel; kvminithart() turns paging on; scheduler() runs the first process, which becomes init and then the shell. A bracket marks the M-mode boxes as this chapter and the S-mode boxes as the next chapter.](figures/boot-path.svg)

*Figure 1. The boot path of every hart. This chapter ends at the first instruction of `main()`.*

## _entry: one stack per hart {#entry}

C code needs a stack from its first instruction. A compiled function saves its return address and callee-saved registers on the stack and keeps its locals there, so `start()` will store below `sp` in its prologue. At reset `sp` holds no meaningful address, and nothing in M-mode would catch the fault that a bad store causes. [`_entry`](xv6:kernel/entry.S#_entry) therefore does exactly one thing before calling C: it points `sp` at a stack.

```asm id="entry-up"
_entry:
        # set up a stack for C.
        # stack0 is declared in start.c,
        # with a 4096-byte stack per CPU.
        # sp = stack0 + ((hartid + 1) * 4096)
        la sp, stack0
        li a0, 1024*4
        csrr a1, mhartid
        addi a1, a1, 1
        mul a0, a0, a1
        add sp, sp, a0
        # jump to start() in start.c
        call start
spin:
        j spin
```

Full listing: [`_entry`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/entry.S#L7-L21).

The stacks themselves are one array in `start.c`:

```c id="stack0-up"
// entry.S needs one stack per CPU.
__attribute__((aligned(16))) char stack0[4096 * NCPU];
```

Declaration: [`stack0`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L10-L11).

`NCPU` is 8 in `kernel/param.h`, so the array holds 8 slices of 4096 bytes each, 32768 bytes in all. The instructions compute $\texttt{sp} = \texttt{stack0} + 4096 \times (\textit{hartid} + 1)$:

- `la sp, stack0` loads the array's address. The assembler expands it into an `auipc` and an `addi`, which form the address relative to the pc.
- `li a0, 1024*4` loads 4096; the assembler does the multiplication.
- `csrr a1, mhartid` reads the hart's ID. `mhartid` is an M-mode register, which is fine here because the hart is still in M-mode.
- `addi`, `mul` and `add` form $4096 \times (\textit{hartid} + 1)$ and add it to the base.

The "+ 1" is there because RISC-V stacks grow downward. A push first decrements `sp` and then stores, so a fresh stack pointer must sit at the high end of its slice, one byte past the last usable byte.

The formula also assumes that hart IDs run 0, 1, 2 and so on without gaps. The RISC-V specification promises less: IDs are unique and some hart has ID 0, but they need not be contiguous. QEMU numbers its harts from 0 upwards, so the assumption holds there; boards where it does not are a topic of [the real-hardware chapter](/xv6-on-real-hardware#boards).

Here is an example with a friendly address. Suppose `stack0` is at 0x8000, so that hart 0's slice runs from 0x8000 to 0x8fff, and its `sp` starts at $0x8000 + 0x1000 = 0x9000$. Hart 1's `sp` starts at 0xa000 and hart 2's at 0xb000 (Figure 2). When hart 2 pushes its first 16 bytes, `sp` drops to 0xaff0, which is inside its own slice and nowhere near hart 1's.

![The stack0 array drawn as a vertical bar, addresses increasing upwards, with the friendly base address 0x8000 at the bottom. The slice from 0x8000 to 0x9000 is hart 0's stack, 0x9000 to 0xa000 hart 1's and 0xa000 to 0xb000 hart 2's. The slices of harts 3 to 7, from 0xb000 to 0x10000, are unused with three harts. An arrow at the top of each used slice marks the initial sp: 0x9000 for hart 0, 0xa000 for hart 1 and 0xb000 for hart 2. A note says that addresses grow upwards and stacks grow down.](figures/stack0-slices.svg)

*Figure 2. `stack0` with a friendly base address. Each hart's `sp` starts at the top of its own 4096-byte slice and grows down into it.*

The stacks must be separate because the harts run `_entry` at the same moment. With one shared stack, two harts would write their frames over each other within a few instructions, and no lock could prevent it, since taking a lock in C already needs a stack. The array is aligned to 16 bytes because the RISC-V calling convention requires `sp` to be a multiple of 16 at every call, and adding a multiple of 4096 keeps that alignment.

`call start` jumps to `start()` and leaves a return address in `ra`. `start()` never returns, because it leaves through `mret`, so the `spin` loop after the call is never reached. It is there so that a `start()` that did return would spin instead of running whatever bytes follow.

These 4096-byte stacks outlive the boot. Each hart keeps running on its slice through `main()`, and when `main()` calls the scheduler, the slice becomes that hart's scheduler stack, as [the next chapter](/xv6-main-and-the-other-harts#becomes-scheduler) shows.

> [!DEEPER] Going deeper
> xv6 never checks that the number of harts fits `NCPU`. Started with nine harts (`make qemu CPUS=9`), the ninth, with hart ID 8, would compute `sp` = `stack0` + 36864, which is 4096 bytes past the end of the 32768-byte array. Its whole stack would lie beyond `stack0`, and its frames would overwrite whatever the linker placed there. The same hart would later index `cpus[8]` in an 8-element array. The Makefile's default of three harts stays well inside the limit.

<Quiz id="q1" />

## What start() has to do {#start-plan}

RISC-V has no instruction that simply switches to supervisor mode. A hart lowers its privilege only by returning from a trap: `mret` switches to the mode stored in the `MPP` field of `mstatus` and jumps to the address in `mepc` ([entering S-mode](/riscv-supervisor-mode#enter-s) shows the pattern on bare metal). [`start()`](xv6:kernel/start.c#start) uses this. No trap has happened, but it fills in `MPP` and `mepc` as if one had, and its last instruction is an `mret` that returns to `main()` in S-mode. From this instruction on the kernel runs in S-mode, and later user programs run in U-mode, the [dual-mode](xv6:concept/dual-mode) arrangement that the rest of the series builds on.

Before that `mret`, `start()` must do everything that only M-mode can do, because once the hart is in S-mode those registers are out of reach. In order, `start()`:

1. sets `mstatus.MPP` to S and `mepc` to `main`, so that `mret` goes to `main()` in S-mode;
2. writes 0 to `satp`, so that S-mode starts with paging off;
3. delegates exceptions and interrupts to S-mode (`medeleg`, `mideleg`) and enables the supervisor timer and external interrupts in `sie`;
4. configures one PMP entry that lets S-mode use all of physical memory;
5. lets the hardware maintain the accessed and dirty bits of page-table entries (`menvcfg.ADUE`);
6. calls `timerinit()`, which turns on the Sstc timer, lets S-mode read the time, and asks for the first timer interrupt;
7. copies `mhartid` into the register `tp`;
8. executes `mret`.

The next sections take these steps one at a time.

## MPP and mepc: where mret will go {#mpp-mepc}

```c id="start-mpp-up"
  // set M Previous Privilege mode to Supervisor, for mret.
  unsigned long x = r_mstatus();
  x &= ~MSTATUS_MPP_MASK;
  x |= MSTATUS_MPP_S;
  w_mstatus(x);

  // set M Exception Program Counter to main, for mret.
  // requires gcc -mcmodel=medany
  w_mepc((uint64)main);

  // disable paging for now.
  w_satp(0);
```

The beginning of `start()` in [`kernel/start.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L17-L28).

`r_mstatus()` and `w_mstatus()` are one-instruction wrappers around `csrr` and `csrw` in `kernel/riscv.h`. The `MPP` field is bits 12 and 11 of `mstatus`, and the header names its values:

```c id="mpp-defs-up"
#define MSTATUS_MPP_MASK (3L << 11) // previous mode.
#define MSTATUS_MPP_M    (3L << 11)
#define MSTATUS_MPP_S    (1L << 11)
#define MSTATUS_MPP_U    (0L << 11)
```

The field definitions in [`kernel/riscv.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/riscv.h#L14-L17).

The code is a read-modify-write. It reads `mstatus`, clears both `MPP` bits with the inverted mask, sets the pattern 01 for S-mode, and writes the result back, so every other field of `mstatus` keeps its value. Writing a constant instead would also overwrite unrelated fields such as `MIE` and `MPIE`.

`w_mepc((uint64)main)` stores the address of `main()`. The comment about `-mcmodel=medany` is there because the kernel is linked at 0x80000000, which is $2^{31}$. Under GCC's default code model, `medlow`, the address of a symbol is built with `lui`, whose sign-extended result reaches only the lowest and the highest 2 GiB of the address space, so 0x80000000 is just out of reach and the link fails. Under `medany` the compiler uses `auipc`, relative to the pc, and the Makefile adds `-mcmodel=medany` to `CFLAGS` for this reason. The RISC-V course shows [both code models side by side](/riscv-assembly-to-executable#medany).

## Paging off: satp = 0 {#satp}

`w_satp(0)` sets the `MODE` field of `satp` to 0, which is Bare: no translation. M-mode never translates its own addresses through `satp`, so the write has no effect until the `mret`. It is for the S-mode code that follows. `main()` runs its first steps on physical addresses and turns on Sv39 paging itself in `kvminithart()`, once it has built the kernel page table. Because that page table maps the kernel's addresses to the same physical addresses, the pc stays valid across the switch. That later write to `satp` happens in S-mode, in [the next chapter](/xv6-main-and-the-other-harts#paging-on), and it is where the kernel's paging is turned on.

The RISC-V specification fixes only a few registers at reset (the mode is M, and `mstatus.MIE` and `mstatus.MPRV` are 0) and leaves the rest unspecified, `satp` among them. Writing 0 costs one instruction and makes sure that S-mode does not start with a stale page table left by an earlier boot stage.

<Quiz id="q2" />

## Handing traps to S-mode {#delegation}

By default every trap on RISC-V goes to M-mode, to the handler whose address is in `mtvec`. xv6 has no M-mode trap handler at all; it never writes `mtvec`. Every trap after boot, from system calls to page faults and device interrupts, must therefore reach the S-mode kernel, and that is what the delegation registers are for.

```c id="start-deleg-up"
  // delegate all interrupts and exceptions to supervisor mode.
  w_medeleg(0xffff);
  w_mideleg(0xffff);
  w_sie(r_sie() | SIE_SEIE | SIE_STIE);
```

Delegation in [`kernel/start.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L30-L33).

Bit $i$ of `medeleg` sends exception code $i$ to S-mode when it happens in S-mode or U-mode, and bit $i$ of `mideleg` does the same for interrupt code $i$ ([the delegation rules](/riscv-trap-causes#delegation)). A delegated trap goes to the handler in `stvec` and records its cause in `scause` without involving M-mode. A trap taken in M-mode always stays in M-mode, because a trap never lowers the privilege level.

The value 0xffff sets bits 0 to 15. For exceptions this covers every standard code from 0 (instruction address misaligned) to 15 (store page fault), including the system call code 8 (`ecall` from U-mode) and the page faults 12, 13 and 15. For interrupts it covers the supervisor software, timer and external interrupts, codes 1, 5 and 9. A 1 written to a bit that cannot be delegated does no harm. The machine-level interrupts, codes 3, 7 and 11, stay with M-mode, and QEMU keeps their bits in `mideleg` at 0, as the gdb run in [the mret section](#mret) shows. `medeleg` bit 11, for an `ecall` from M-mode, is read-only zero in the specification, because that exception can only happen in M-mode, where delegation never applies. In effect, 0xffff means "delegate everything that can be delegated".

One consequence is easy to overlook. Because code 9 is delegated as well, even an `ecall` executed in S-mode traps to S-mode. Once `start()` has run, xv6 has no way back into M-mode, and it does not need one.

The third line enables two interrupts in `sie`, the S-mode interrupt-enable register: `SEIE` (bit 9) for external interrupts from the PLIC, such as the UART and the disk, and `STIE` (bit 5) for the timer. `sie` is not a separate register. It is a view of `mie` that shows only the bits of delegated interrupts, and the bits of interrupts that are not delegated read as zero and ignore writes ([`sie` and `sip`](/riscv-supervisor-mode#sie-sip)). The order of the lines matters for that reason: `mideleg` is written first, and only then does the write to `sie` take effect. From then on `sie` reads $2^9 + 2^5 = 512 + 32 = 544$, written 0x220 in hexadecimal.

Enabling an interrupt in `sie` does not yet let it in. An S-mode interrupt is taken only when the global enable `sstatus.SIE` is also set, and that bit stays 0 through `main()` until the scheduler calls `intr_on()`. A delegated interrupt is also never taken while the hart is in M-mode. The timer interrupt that `timerinit()` asks for below can therefore become pending during boot without disturbing anything.

<Quiz id="q3" />

## PMP: opening memory to S-mode {#pmp}

Physical memory protection (PMP) is M-mode's way of limiting which physical addresses S-mode and U-mode may use. On a hart that implements PMP, an S-mode or U-mode access that matches no PMP entry fails, and right after reset every entry is off. So until M-mode configures an entry, S-mode may touch nothing at all, and that includes the instruction at `main`. `start()` writes the single [open entry](/riscv-pmp#open-entry) that the RISC-V course describes:

```c id="start-pmp-up"
  // configure Physical Memory Protection to give supervisor mode
  // access to all of physical memory.
  w_pmpaddr0(0x3fffffffffffffull);
  w_pmpcfg0(0xf);
```

PMP setup in [`kernel/start.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L35-L38).

The lowest byte of `pmpcfg0` configures entry 0. The value 0xf is the byte 0000 1111: read, write and execute are granted (bits 0, 1 and 2), the address-matching field `A` in bits 3 and 4 holds 01, which selects TOR ("top of range"), and the lock bit `L` (bit 7) is 0, so the entry does not restrict M-mode itself. A TOR entry 0 covers the addresses from 0 up to, but not including, `pmpaddr0` times 4, because PMP address registers hold an address divided by 4. With `pmpaddr0` = 0x3fffffffffffff, which is $2^{54} - 1$, the range ends at

$$
\begin{aligned}
(2^{54} - 1) \times 4 &= 2^{56} - 4 \\
&= \texttt{0xfffffffffffffc}.
\end{aligned}
$$

Physical addresses on RV64 have at most 56 bits, so entry 0 covers the whole physical address space except its last four bytes, where QEMU has nothing. Figure 3 shows the configuration byte and the range ([the PMP address modes](/riscv-pmp#modes) compare TOR with NA4 and NAPOT).

![Top: the configuration byte of PMP entry 0 as eight boxes, bit 7 to bit 0: L = 0 (lock off), two reserved bits 0 and 0, A = 0 1 meaning TOR, X = 1, W = 1, R = 1; the byte reads 0xf in hex. Bottom: the physical address space as a bar from 0 to 2^56. Entry 0 covers everything from 0 up to 0xfffffffffffffc, which is pmpaddr0 times 4 = (2^54 − 1) times 4, with read, write and execute for S-mode and U-mode; only the last four bytes lie outside. Dashed marks show the boot ROM at 0x1000, the UART at 0x10000000 and the start of RAM and the kernel at 0x80000000 on the bar.](figures/pmp-entry.svg)

*Figure 3. xv6's single PMP entry: TOR with read, write and execute, from 0 to just below $2^{56}$.*

What happens without the entry is easiest to see on bare metal. The program below does what `start()` does in miniature: it sets `MPP` to S, puts the address of `s_main` in `mepc` and executes `mret`, first without any PMP entry. Unlike xv6, it installs an M-mode trap handler, which prints the trap's cause and the mode the trap came from. After the first trap the handler writes xv6's two PMP values and tries again. If the S-mode code runs, its `ecall` traps back to M-mode with cause 9.

```asm id="pmp-key"
_start:                                 # M mode, as in start()
        la   t0, m_trap
        csrw mtvec, t0                  # traps from S come back here
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S
        la   t0, s_main
        csrw mepc, t0                   # mret will jump to s_main
leave:  mret                            # try 1: no PMP entry yet

s_main:                                 # S mode
        ecall                           # cause 9, if S mode gets here
```

<details><summary>Full program</summary>

```asm id="pmp-full"
# start() in miniature: M mode prepares an mret into S mode, first
# without a PMP entry and then with the one entry xv6 writes.
        .equ UART, 0x10000000
        .option norvc
        .section .text.init
        .globl _start
_start:                                 # M mode, as in start()
        la   t0, m_trap
        csrw mtvec, t0                  # traps from S come back here
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S
        la   t0, s_main
        csrw mepc, t0                   # mret will jump to s_main
leave:  mret                            # try 1: no PMP entry yet

s_main:                                 # S mode
        ecall                           # cause 9, if S mode gets here

m_trap:                                 # M mode again
        csrr s1, mcause
        la   a0, m_cause
        mv   a1, s1
        call show
        csrr a1, mstatus
        srli a1, a1, 11
        andi a1, a1, 3                  # MPP: the mode the trap came from
        la   a0, m_from
        call show
        li   t0, 9
        beq  s1, t0, done
        csrr a1, mepc
        la   t0, leave
        sub  a1, a1, t0                 # 0: the trap is on the mret itself
        la   a0, m_epc
        call show
        li   t0, 0x3fffffffffffff
        csrw pmpaddr0, t0               # xv6's entry 0: TOR, all memory
        li   t0, 0xf
        csrw pmpcfg0, t0                # A = TOR, X = W = R = 1
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S again
        la   t0, s_main
        csrw mepc, t0
        mret                            # try 2, with the PMP entry

done:   j    pass

show:                                   # print the string at a0, then a1 in hex
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      li   t1, '0'
        sb   t1, 0(t0)
        li   t1, 'x'
        sb   t1, 0(t0)
        li   t2, 60                     # shift of the current digit
        li   t3, 0                      # 1 once a digit is printed
3:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 4f
        bnez t3, 4f
        bnez t2, 6f                     # a leading zero: skip it
4:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 5f
        addi t1, t1, 'a' - '0' - 10
5:      addi t1, t1, '0'
        sb   t1, 0(t0)
6:      addi t2, t2, -4
        bgez t2, 3b
        li   t1, '\n'
        sb   t1, 0(t0)
        ret

        .include "exit.S"

        .section .rodata
m_cause: .asciz "mcause         "
m_from:  .asciz "came from mode "
m_epc:   .asciz "mepc - leave   "
```

</details>

It prints:

```text id="pmp-out"
mcause         0x1
came from mode 0x3
mepc - leave   0x0
mcause         0x9
came from mode 0x1
```

The first attempt ends in cause 1, an instruction access fault. QEMU checks for a configured PMP entry when an `mret` would leave M-mode, so it raises the fault on the `mret` itself: the trap comes from mode 3 (M), and `mepc` points at the `mret`. The specification places the fault one step later, on the first instruction fetch in S-mode. Either way, S-mode never executes a single instruction. With xv6's entry in place, the second attempt reaches `s_main`, and its `ecall` arrives as cause 9 from mode 1 (S).

In xv6 the same mistake is completely silent. The fault comes before `main()` has run, and `main()` is where the console is set up, so nothing is printed at all. On QEMU the fault is raised in M-mode, where delegation does not apply, and `mtvec` was never written, so the hart jumps to an address with no handler and keeps faulting there. The kernel appears to hang before printing a single character.

<Quiz id="q4" />

## Hardware A and D bits: menvcfg.ADUE {#adue}

```c id="start-adue-up"
  // enable hardware updates of page table A and D bits
  w_menvcfg(r_menvcfg() | MENVCFG_ADUE);
```

Svadu in [`kernel/start.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L40-L41).

```c id="menvcfg-defs-up"
#define MENVCFG_STCE (1L << 63)
#define MENVCFG_ADUE (1L << 61)
```

The two `menvcfg` bits that xv6 uses, in [`kernel/riscv.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/riscv.h#L213-L214).

Every Sv39 page-table entry has an accessed bit `A` (bit 6) and a dirty bit `D` (bit 7), described with the [PTE format](/riscv-sv39-page-tables#a-d-bits). The RISC-V specification allows two behaviours for them. With the Svadu extension and `ADUE` (bit 61 of `menvcfg`) set, the hart sets `A` itself when it uses a mapping and `D` when it writes through one. With `ADUE` clear, the hart raises a page fault whenever it meets `A` = 0, or `D` = 0 on a store, and leaves it to software to set the bit and retry.

xv6 never sets `A` or `D` when it builds page tables; `kernel/riscv.h` does not even name those bits. Under the second behaviour, the kernel's first access through its own page table would page-fault, and xv6 has no code that handles such a fault. Setting `ADUE` asks the hardware to do the bookkeeping instead, so the page-table code in the coming chapters can leave both bits clear and never look at them. On a hart without Svadu the bit is read-only zero, and the write changes nothing. `menvcfg` is accessed by its CSR number, 0x30a, in `riscv.h`, because older assemblers do not know its name.

<Quiz id="q5" />

## timerinit(): a timer for S-mode {#timerinit}

```c id="timerinit-up"
void
timerinit()
{
  // enable the sstc extension (i.e. stimecmp).
  w_menvcfg(r_menvcfg() | MENVCFG_STCE);

  // allow supervisor to use stimecmp and time.
  w_mcounteren(r_mcounteren() | 2);

  // ask for the very first timer interrupt.
  w_stimecmp(r_time() + 1000000);
}
```

Full function: [`timerinit()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L55-L66).

A preemptive kernel needs a periodic interrupt, and xv6 gets it from the Sstc extension. Sstc adds the register `stimecmp`: whenever the free-running counter `time` is at least `stimecmp`, the hart raises a supervisor timer interrupt (interrupt code 5) by itself, with no M-mode code involved ([Sstc](/riscv-timers-clint-and-sstc#sstc)). [`timerinit()`](xv6:kernel/start.c#timerinit) prepares this with three writes, and every hart runs it, because every hart runs `start()` and every hart has its own `stimecmp`.

- `STCE`, bit 63 of `menvcfg`, turns Sstc on. While it is 0, `stimecmp` raises no interrupt, and an S-mode access to it is an illegal instruction.
- Bit 1 of `mcounteren`, called `TM`, allows S-mode to read `time` and, with Sstc, to access `stimecmp`. Without it, an S-mode `csrr` of `time` is an illegal instruction (exception code 2). The [lab](#lab) at the end of this chapter removes this line.
- The last line asks for the first interrupt 1,000,000 counts from now.

The RISC-V course lists [these enable bits](/riscv-timers-clint-and-sstc#enable-bits) with the rest of the timer registers. Figure 4 shows how the three writes and the two enables from the previous sections combine before a tick reaches the kernel.

![A flow from top to bottom. Three boxes written in M-mode by timerinit(): menvcfg.STCE = 1 (bit 63) lets S-mode use stimecmp; mcounteren.TM = 1 (bit 1) lets S-mode read time; stimecmp = time + 1,000,000 sets the first deadline. An arrow leads from the last box to a comparator, time ≥ stimecmp, and from there down to STIP = 1, the pending interrupt. STIP and two enables, sie.STIE = 1 set in start() and sstatus.SIE = 1 set by the scheduler, lead into a box that reads all three are 1. Its output is a trap to stvec with scause = interrupt 5.](figures/sstc-setup.svg)

*Figure 4. What has to be true before a supervisor timer interrupt is taken. `timerinit()` provides the left column; the global enable comes much later.*

On QEMU's `virt` machine `time` counts at 10 MHz, so 1,000,000 counts are 0.1 s. For a friendly example, suppose `time` reads 2,000,000 when hart 0 runs `timerinit()`. Then `stimecmp` becomes 3,000,000, and the interrupt becomes pending 1,000,000 counts later, when `time` reaches 3,000,000. It is not taken at that moment unless S-mode interrupts are on, which happens only when the scheduler calls `intr_on()`. From then on, [`clockintr()`](xv6:kernel/trap.c#clockintr) in `kernel/trap.c` keeps the ticks coming:

```c id="clockintr-rearm-up"
  // ask for the next timer interrupt. this also clears
  // the interrupt request. 1000000 is about a tenth
  // of a second.
  w_stimecmp(r_time() + 1000000);
```

The end of `clockintr()` in [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L176-L179).

Writing a value larger than `time` into `stimecmp` makes the comparison false again, which clears the pending interrupt. If the handler runs at 3,000,000, the next deadline is 4,000,000 (Figure 5). On a busy machine the handler may run a little late, and since the next deadline is counted from the moment the handler reads `time`, the delay is not made up later. xv6 does not need exact ticks, so this is acceptable.

![A horizontal time axis in counts of the 10 MHz time register, with marks at 2,000,000, 3,000,000 and 4,000,000. At 2,000,000 start() in M-mode writes stimecmp = 3,000,000. Between 2,000,000 and 3,000,000 main() runs with interrupts off; 1,000,000 counts are 0.1 s. At 3,000,000 the supervisor timer interrupt becomes pending (STIP = 1) and is taken once sstatus.SIE = 1; clockintr() in S-mode then writes stimecmp = 4,000,000, where the next tick comes.](figures/timer-timeline.svg)

*Figure 5. The first two timer deadlines with a friendly starting time. The first is set in M-mode by `timerinit()`, every later one in S-mode by `clockintr()`.*

`stimecmp` is also accessed by its number, 0x14d, in `riscv.h`. The timer interrupt's path through the kernel is the subject of [the interrupts chapter](/xv6-device-interrupts-and-kerneltrap#timer-path).

> [!DEEPER] Going deeper
> Before Sstc, S-mode had no timer of its own. The machine timer, `mtimecmp` in the CLINT, raises a machine-level interrupt, and machine-level interrupts cannot be delegated. Older xv6 therefore kept a small M-mode handler, `timervec`, installed through `mtvec`, with a per-hart scratch area in `mscratch`. On each machine timer interrupt it wrote the next `mtimecmp` and raised a supervisor software interrupt, which S-mode then handled as its tick. The current `start()` has none of this: no `mtvec`, no `mscratch` and no M-mode code after `mret`. The price is that this xv6 needs a hart with Sstc; QEMU's default CPU has it. The RISC-V course describes [the relay](/riscv-timers-clint-and-sstc#relay) in full.

<Quiz id="q6" />

## tp: remembering the hart's ID {#tp}

```c id="start-tp-up"
  // keep each CPU's hartid in its tp register, for cpuid().
  int id = r_mhartid();
  w_tp(id);
```

The hart ID in [`kernel/start.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L46-L48).

The kernel often needs to know which hart it runs on, for example to find this hart's `struct cpu`. The hart ID is in `mhartid`, but that is an M-mode register, and reading it in S-mode is an illegal instruction. So `start()` reads it while it still can and parks a copy in `tp`, an ordinary register. From then on [`cpuid()`](xv6:kernel/proc.c#cpuid) simply returns `tp`:

```c id="cpuid-up"
int
cpuid()
{
  int id = r_tp();
  return id;
}
```

Full function: [`cpuid()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L64-L69).

`tp` is the calling convention's thread pointer. The kernel has no thread-local variables, so compiled kernel code never uses `tp` for anything else and never overwrites it. User programs, on the other hand, may put anything in `tp`. The trampoline handles this on every trap from user mode: it saves the user's `tp` in the process's trapframe, loads the kernel's copy of the hart ID from the trapframe field `kernel_hartid`, and restores the user's `tp` on the way out, as [the trampoline chapter](/xv6-trampoline-and-uservec#kernel-values) shows.

## mret: into main() in supervisor mode {#mret}

```c id="start-mret-up"
  // switch to supervisor mode and jump to main().
  asm volatile("mret");
}
```

The end of `start()` in [`kernel/start.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L50-L52).

`mret` does four things in one step, as [trap return](/riscv-trap-entry-and-return#xret) describes:

1. The privilege mode becomes `MPP`, which `start()` set to S.
2. The pc becomes `mepc`, the address of `main()`.
3. `MIE` gets the value of `MPIE`, and `MPIE` becomes 1.
4. `MPP` becomes the least privileged mode the hart supports, which is U. Because the new mode is not M, `MPRV` is also cleared.

Everything else that `start()` wrote stays as it was: `mepc` still holds the address of `main()`, `satp` is still 0, and the delegation, `sie`, PMP, `menvcfg`, `mcounteren` and `stimecmp` values remain in force. Figure 6 compares the state just before and just after the `mret`. Since `MPP` now holds U, a stray second `mret` could only lower the privilege further, and in S-mode it would not even execute, because `mret` is an illegal instruction outside M-mode. From here on the hart runs only in S-mode and U-mode.

![A table with the value before mret, in M-mode at the mret in start(), and after mret, in S-mode at the first instruction of main(). Rows that change, shaded: mode M becomes S; pc goes from the mret to main; mstatus.MPP goes from 1 (S) to 0 (U); mstatus.MPIE goes from 0 to 1. Rows that stay: mstatus.MIE 0, mepc main, satp 0, sie 0x220, pmpcfg0 0xf, tp the hart ID.](figures/csr-mret.svg)

*Figure 6. One hart's state across `mret`. Only the mode, the pc and two fields of `mstatus` change.*

The `mret` lands on [`main()`](xv6:kernel/main.c#main), whose comment describes exactly this arrival:

```c id="main-head-up"
// start() jumps here in supervisor mode on all CPUs.
void
main()
{
  if (cpuid() == 0) {
```

The top of `main()` in [`kernel/main.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/main.c#L9-L13).

Every hart arrives here on its own `stack0` slice, in S-mode, with paging off and interrupts globally disabled. Hart 0 builds the kernel; the others wait for a flag that hart 0 sets when it is done. [That handshake](/xv6-main-and-the-other-harts#started) and [the page table](/xv6-main-and-the-other-harts#paging-on) are the subject of the next chapter. The site's tour [from power-on to main](https://xv6.jyotiprakash.org/tours/02-power-on-to-main.html) walks the same path with every line annotated.

> [!REALRUN] On a real machine
> The pinned kernel on QEMU with one hart, stopped by gdb at the first instruction of `start()` and then at `main()`. These are selected lines of gdb's output:
>
> ```text id="gdb-out"
> Breakpoint 1, start () at kernel/start.c:16
> sp             0x80008890	0x80008890 <stack0+4096>
> mstatus        0xa00000000	SD:0 VM:00 MXR:0 PUM:0 MPRV:0 XS:0 FS:0 MPP:0 HPP:0 SPP:0 MPIE:0 HPIE:0 SPIE:0 UPIE:0 MIE:0 HIE:0 SIE:0 UIE:0
> mtvec          0x0	0
> menvcfg        0x2000000000000000	2305843009213693952
> Breakpoint 2, main () at kernel/main.c:13
> priv           0x1	prv:1 [Supervisor]
> mstatus        0xa00000080	SD:0 VM:00 MXR:0 PUM:0 MPRV:0 XS:0 FS:0 MPP:0 HPP:0 SPP:0 MPIE:1 HPIE:0 SPIE:0 UPIE:0 MIE:0 HIE:0 SIE:0 UIE:0
> medeleg        0xbfff	49151
> mideleg        0x3666	13926
> sie            0x220	544
> menvcfg        0xa000000000000000	-6917529027641081856
> ```
>
> At the first instruction of `start()`, `sp` is `stack0+4096`, the top of hart 0's slice. `mstatus` still holds its reset value, with `MPP` at `0`, so an `mret` without `start()`'s write would have entered U-mode. `mtvec` is `0`, and QEMU has already set `ADUE` in `menvcfg` at reset, so on QEMU that line of `start()` changes nothing.
>
> In `main()` the hart is in S-mode, and `mstatus` shows `MPP` = `0` and `MPIE` = `1`, as Figure 6 says. `medeleg` reads `0xbfff`: every bit of `0xffff` stuck except bit 14, a reserved code. Bit 11 stuck too, although the specification makes it read-only zero; it does no harm, because a trap taken in M-mode is never delegated. `mideleg` reads `0x3666`: the supervisor bits 1, 5 and 9, plus bits 2, 6, 10 and 12 of the hypervisor extension, which QEMU's default CPU implements, and bit 13, the counter-overflow interrupt of the Sscofpmf extension. The machine-level bits 3, 7 and 11 are 0.

<Quiz id="q7" />

## Silent and noisy failures {#failures}

Most boot mistakes in this code are silent. Until `main()` has set up the console the kernel cannot print anything, so a hart that faults in `_entry` or `start()`, or right after the `mret`, simply stops making progress. Mistakes whose effects appear only after `main()` has started can at least end in a panic message. The table lists what each step protects against.

| Step left out | What goes wrong | What you see |
|---|---|---|
| a separate stack per hart | harts overwrite each other's frames in `start()` | random crashes or nothing |
| the PMP entry | S-mode may not fetch `main()`; on QEMU the `mret` faults | nothing at all |
| `medeleg` and `mideleg` | the `sie` write has no effect, so the disk's interrupt is never enabled; a system call traps to M-mode, which has no handler | a hang after the boot messages |
| `mcounteren` bit 1 | the first `clockintr()` reads `time` illegally | a panic in `kerneltrap` |

For the silent cases the tools are [QEMU's trap log](/xv6-workbench#trap-log) and [gdb](/xv6-workbench#gdb), both introduced in the workbench chapter. A breakpoint at `_entry`, at `start` and at `main` shows quickly how far a hart got. [The next chapter's table](/xv6-main-and-the-other-harts#failures) adds the failures that strike after `main()` has started.

## Lab: take away the time counter {#lab}

This lab runs on your own checkout of the pinned commit. It removes one line of `timerinit()` and asks you to predict, observe and explain the result.

**Read.** Read [`timerinit()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L55-L66) and [`clockintr()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L166-L180) again. Which instruction in `clockintr()` reads `time`, and in which mode does it run?

**Change.** Delete the `mcounteren` line:

```diff id="nocounter-diff"
--- a/kernel/start.c
+++ b/kernel/start.c
@@ -58,8 +58,5 @@
   // enable the sstc extension (i.e. stimecmp).
   w_menvcfg(r_menvcfg() | MENVCFG_STCE);
 
-  // allow supervisor to use stimecmp and time.
-  w_mcounteren(r_mcounteren() | 2);
-
   // ask for the very first timer interrupt.
   w_stimecmp(r_time() + 1000000);
 }
```

**Predict.** `timerinit()` itself still works, because it runs in M-mode, where `time` and `stimecmp` are always accessible. Before you run the kernel, write down what you expect the first timer interrupt to do.

**Run.** Build and boot with one hart, `make qemu CPUS=1`, and wait a moment. Quit QEMU with Ctrl-A x.

**Observe.** The boot banner appears, and the first timer interrupt that the kernel takes ends the boot with a panic. The last line is:

```text id="nocounter-out"
panic: kerneltrap
```

**Check.** Explain the panic, and work out which `scause` value `kerneltrap()` printed on the line before it.

> [!SOLUTION] Show solution
> 1. The first deadline was set in M-mode, so the first supervisor timer interrupt arrives normally, about 0.1 s after `start()`.
> 2. The trap reaches `devintr()`, which sees interrupt code 5 and calls `clockintr()`. Its last line computes `r_time() + 1000000`, and `r_time()` is a `csrr` of `time` executed in S-mode.
> 3. With `mcounteren.TM` = 0 that read is an illegal instruction, exception code 2. The exception is delegated, so it traps to `kernelvec` in S-mode while the hart is still inside the timer handler.
> 4. `kerneltrap()` asks `devintr()` whether the trap was a device interrupt. Exception 2 is not, so it prints `scause=0x2` with the faulting pc and `stval`, and panics. On QEMU `stval` holds the bits of the illegal instruction, whose top 12 bits are 0xc01, the CSR number of `time`.
> 5. Restoring the line fixes it. Removing the `STCE` line instead fails differently: with Sstc switched off, `stimecmp` raises no interrupt at all, so `clockintr()` never runs and nothing panics. The shell works, but `ticks` stays 0, there is no preemption, and anything that waits for ticks waits forever.

> [!REALRUN] On a real machine
> The patched kernel on QEMU with one hart. Whether the panic comes before or after the shell's prompt depends on how long the boot takes; in this run the first tick was already pending when the scheduler first enabled interrupts:
>
> ```text id="nocounter-real"
> xv6 kernel is booting
>
> scause=0x2 sepc=0x80002488 stval=0xc01027f3
> panic: kerneltrap
> ```
>
> `stval` is the instruction itself: `0xc01027f3` is `csrr a5, time`, with the CSR number of `time`, `0xc01`, in its top 12 bits and register 15 (`a5`) as the destination. `sepc` is the address of that instruction, and searching `kernel/kernel.asm` for it lands in `clockintr()`. The address depends on the compiler, so yours will differ.

<Quiz id="q8" />

In [the next chapter](/xv6-main-and-the-other-harts) the harts are in `main()`: hart 0 initialises the kernel and turns on paging, the other harts wait for its signal, and each boot stack becomes a scheduler stack.
