---
title: "Traps II: mstatus Stacking, xtvec, mret and sret"
slug: "riscv-trap-entry-and-return"
date: "2026-12-22"
updated: "2026-12-22"
description: "What a RISC-V hart does to mstatus when it takes a trap, where mtvec and stvec send it, how a handler saves the interrupted registers, and how mret and sret undo it all. Bare-metal programs print every bit as it moves."
tags: [risc-v, traps, mstatus, mtvec, stvec, mret, sret, mscratch, mprv, privileged-architecture]
series: "RISC-V"
series_order: 21
teaches: [xie-xpie-xpp-stack, mtvec-direct-vectored, mret-sret, trap-handler-context-save, csr-trace-of-a-trap, mprv-and-tsr]
mentions: [trap-routing, mcause-scause-codes, nested-interrupts-and-stack]
prerequisites: [riscv-trap-causes]
merged_from: []
---

[Traps I](/riscv-trap-causes) answered two questions about every trap: what caused it, and which privilege mode takes it. This chapter follows the hardware through the rest of the trip. On entry the hart records where it was and what happened in three CSRs, moves three fields of `mstatus`, and jumps to the address in `mtvec` or `stvec`. The handler saves the interrupted program's registers, does its work and puts them back, and a single instruction, `mret` or `sret`, restores the program counter, the privilege mode and the interrupt enable in one step. Four small bare-metal programs on QEMU print every one of these moves.

**Prerequisites:** [Traps I](/riscv-trap-causes) for the cause codes, `mepc`, `mtval` and delegation, and [Privilege levels and machine mode](/riscv-privilege-levels) for M, S and U mode and a first look at `mstatus`. The CSR instructions `csrr`, `csrw`, `csrs`, `csrc` and `csrrw` are in [the chapter on CSRs](/riscv-csrs-fence-i-and-the-extension-landscape).

## mstatus, field by field {#mstatus}

`mstatus` is the machine status register. Most of what a hart remembers about traps, and about how it may touch memory, sits in this one 64-bit CSR, and a trap handler reads or writes it on almost every path. Figure 1 shows the whole register on RV64.

![Four rows of boxes, one for each field of mstatus, from bit 63 at the top left to bit 0 at the bottom right, each labelled with its bit numbers. Colours group the fields: the trap stack (MIE, SIE, MPIE, SPIE, MPP, SPP), memory access (MPRV, SUM, MXR), trapping S mode (TVM, TW, TSR), extension state (FS, VS, XS, SD), width and byte order (SXL, UXL, MBE, SBE, UBE), and reserved bits, which are drawn dashed.](figures/mstatus.svg)

*Figure 1. mstatus on RV64, grouped by purpose. The six gold fields form the trap stack this chapter follows.*

- **Interrupt enables.** MIE (bit 3) and SIE (bit 1) are the global interrupt enables of M and S mode. MIE matters only while the hart runs in M mode, and SIE only while it runs in S mode. While the hart runs in a less privileged mode, a mode's interrupts are always enabled, and while it runs in a more privileged mode they are always disabled, as [Traps I](/riscv-trap-causes) explained.
- **Previous state.** MPIE (bit 7) and SPIE (bit 5) hold the value the interrupt enable had before the last trap into M or S mode. MPP (bits 12 to 11) holds the mode the hart was in before the last trap into M mode, encoded as 0 for U, 1 for S and 3 for M, with 2 reserved. SPP (bit 8) does the same for S mode in one bit: 0 for U and 1 for S.
- **Memory access.** MPRV (bit 17) makes M mode's loads and stores behave as if they ran in the mode held in MPP; [a section below](#mprv-tsr) runs it. SUM (bit 18) and MXR (bit 19) change what page permissions mean, which [the chapter on page faults](/riscv-satp-tlb-and-page-faults) uses.
- **Trapping S mode.** TVM (bit 20) makes S mode's accesses to `satp` and its `sfence.vma` illegal, TW (bit 21) makes a long `wfi` below M mode illegal, and TSR (bit 22) makes `sret` illegal in S mode.
- **Extension state.** FS (bits 14 to 13), VS (bits 10 to 9) and XS (bits 16 to 15) record whether the floating-point, vector and other extension registers are Off, Initial, Clean or Dirty, and SD (bit 63) summarises them. [The floating-point chapter](/riscv-floating-point-f-and-d) explains how a kernel uses FS to skip saving registers nobody touched.
- **Width and byte order.** SXL (bits 35 to 34) and UXL (bits 33 to 32) give the register width of S and U mode, and MBE, SBE and UBE (bits 37, 36 and 6) select big-endian data accesses. On RV64 systems in practice they say 64 bits and little-endian.

The remaining bits are reserved, or belong to extensions such as the hypervisor extension of [Part V](/h-extension-modes-and-csrs). S mode sees part of the same register under the name `sstatus`, which shows the S-mode fields and hides the M-mode ones; [Supervisor mode](/riscv-supervisor-mode) looks at that window closely.

## The trap stack on entry {#entry-stack}

When a trap arrives, the interrupted code must stay exactly restorable, and the handler must be able to read the trap's details before anything disturbs them. The hardware arranges both in the same step as the jump. When a trap is taken into M mode, the hart

1. writes `mepc`, `mcause` and `mtval`, as [Traps I](/riscv-trap-causes) described;
2. copies MIE into MPIE and clears MIE;
3. writes the mode it was running in into MPP;
4. switches to M mode and continues at the address that `mtvec` gives.

A trap into S mode does the same with the S-mode names: SPIE gets SIE, SIE becomes 0, SPP becomes 0 for a trap from U mode or 1 for a trap from S mode, the hart writes `sepc`, `scause` and `stval`, and it continues at the address in `stvec`. A trap into S mode leaves the M-mode fields alone, and a trap into M mode leaves the S-mode fields alone.

The specification calls these moves a two-level stack, and writes x for M or S when a rule holds for both: xIE means MIE or SIE, xPIE means MPIE or SPIE, and xPP means MPP or SPP. For the interrupt enable, xIE is the top level and xPIE the one below it: a trap pushes a 0 (the old xIE moves down into xPIE), and the return pops it again. For the privilege mode, the current mode is the top level, which the hart keeps internally, and xPP is the one below. There is no third level, so a second push before the first pop loses the older value.

Clearing xIE turns off interrupts into the same mode, so no interrupt can overwrite the trap CSRs before the handler has read them. Interrupts into a more privileged mode still work: while an S-mode handler runs, M-mode interrupts stay enabled, which is harmless because M mode has its own set of trap CSRs.

SPP needs only one bit because a trap into S mode can only come from U or S mode: a trap never moves the hart to a less privileged mode. A trap into M mode can come from any of the three modes, so MPP needs two bits.

**A worked example.** Suppose code is running in S mode with MIE = 1, MPIE = 0 and MPP = 0, and every other bit that a trap or a return can change is 0. Leaving out SXL and UXL, which read 2 on RV64 and add 0xa00000000 to every value here, only bit 3 is set, so `mstatus` is $2^3 = 8$ (0x8 in hexadecimal). An exception arrives that M mode handles, for example an `ecall` from S mode with no delegation. After trap entry MIE = 0, MPIE = 1 and MPP = 1 (S):

$$
\begin{aligned}
\texttt{mstatus} &= 1 \cdot 2^{7} + 1 \cdot 2^{11}\\
&= 128 + 2048 = 2176 = \texttt{0x880}.
\end{aligned}
$$

When the handler ends with `mret`, the hart returns to S mode, MIE gets MPIE (1), MPIE becomes 1 and MPP becomes 0, so `mstatus` is $2^3 + 2^7 = 136$ (0x88). Figure 2 shows the three snapshots.

![Three snapshots of MPP, MPIE and MIE, top to bottom. Before the trap, in S mode: MPP 0, MPIE 0, MIE 1 (mstatus 0x8). An arrow labelled "trap into M: MPIE gets MIE, MIE gets 0, MPP gets S" leads to the second snapshot, in M mode: MPP 1, MPIE 1, MIE 0 (mstatus 0x880). An arrow labelled "mret: MIE gets MPIE, MPIE gets 1, MPP gets U" leads to the third, back in S mode: MPP 0, MPIE 1, MIE 1 (mstatus 0x88). Fields that changed in a step are shaded.](figures/stack.svg)

*Figure 2. The two-level stack in action. The return leaves MPIE at 1, so the final value differs from the starting one.*

Because `mret` always leaves MPIE at 1, code that compares `mstatus` before and after a trap has to allow for the difference.

**Nesting.** Because the stack has only two levels, a second trap into the same mode, taken before the handler has saved the trap CSRs, overwrites them, and the first trap's way back is lost. Interrupts cannot cause this while xIE is 0, but exceptions can: a page fault or an illegal instruction inside the handler is taken whatever xIE says. The privileged specification therefore asks that a handler neither enable interrupts nor cause exceptions until it has saved `xepc`, `xcause`, `xtval` and the xPP and xPIE bits to memory. A handler that wants nested interrupts, or that may switch to another task before it returns, saves them first and only then sets xIE again. A simpler processor does the same when it pushes its status register and program counter before enabling interrupts again ([Saving IPS and the PC on the stack](/arbitration-and-interrupts#nesting-stack)).

> [!DEEPER] Going deeper
> **Catching the second trap in hardware.** The Smdbltrp extension adds an MDT bit to `mstatus` (bit 42 on RV64). Trap entry into M mode sets it, the handler clears it once it has saved its state, and `mret` or `sret` executed in M mode clears it in any case. A trap into M mode while MDT is still 1 is an unexpected trap: the hart does not overwrite `mepc`, but enters a resumable non-maskable interrupt handler if it has one, or stops in a critical-error state that the platform handles, for example by a reset. The Ssdbltrp extension does the same for S mode with an SDT bit (bit 24), and reports the unexpected trap to M mode as a double trap, cause 16. Both give a broken handler a clean failure instead of an endless loop of traps.

<Quiz id="q1" />

## Where the hart jumps: mtvec and stvec {#xtvec}

The hardware also needs to know where the handler starts. `mtvec` holds that address for traps into M mode and `stvec` for traps into S mode. Both have the same layout: a BASE field in bits 63 to 2 and a MODE field in bits 1 to 0.

![Top: the layout of mtvec and stvec, with BASE in bits 63 to 2 and MODE in bits 1 to 0. MODE 0, direct: every trap jumps to BASE. MODE 1, vectored: exceptions jump to BASE, interrupt cause n to BASE plus 4 times n. Bottom: a table for mtvec equal to 0x1001 (BASE 0x1000, vectored): exceptions enter at 0x1000; cause 1, S software, at 0x1004; cause 3, M software, at 0x100c; cause 5, S timer, at 0x1014, highlighted; cause 7, M timer, at 0x101c; cause 9, S external, at 0x1024; cause 11, M external, at 0x102c (the last entry).](figures/xtvec.svg)

*Figure 3. mtvec and stvec, and the entry points of a vectored table whose BASE is 0x1000, with cause 5 highlighted.*

Because the low two bits hold MODE, the handler address is BASE with two zero bits appended, which makes it a multiple of 4. MODE selects one of two ways to find the handler, and the values 2 and 3 are reserved.

- **Direct (MODE = 0).** Every trap jumps to BASE. The handler reads the cause register and dispatches in software.
- **Vectored (MODE = 1).** Synchronous exceptions still jump to BASE. An interrupt with cause code $n$ jumps to BASE + $4n$, so each interrupt has its own entry point and software does not need to dispatch.

**A worked example.** A table starts at 0x1000 and the hart should use it in vectored mode, so software writes 0x1001 into `mtvec`. A supervisor timer interrupt has cause code 5, so the hart fetches from

$$
\begin{aligned}
\texttt{0x1000} + 4 \times 5 &= \texttt{0x1000} + \texttt{0x14}\\
&= \texttt{0x1014}.
\end{aligned}
$$

An illegal instruction is an exception, so it enters at 0x1000 itself even though its cause is 2.

Each entry has room for one 4-byte instruction, usually a jump to the real handler. The assembler must not shrink a jump to a 2-byte compressed instruction there, since that would move every later entry, so the programs in this chapter turn compressed instructions off. The specification requires BASE to be a multiple of 4 in both modes and allows a hart to demand stronger alignment in vectored mode, which spares the hardware an adder; since the specification sets no upper limit, software aligns the table at least to its own size rounded up to a power of two (64 bytes for this chapter's causes 0 to 11, 256 bytes if causes up to 63 can occur) and reads `mtvec` back after writing it. [The chapter on the processor and its devices](/memory-and-io-around-the-processor#vectored) explains why vectored interrupts lower the latency.

`mtvec` is a WARL register, and it may even be read-only. Firmware that needs a particular handler address writes it and reads it back before relying on it. Most kernels use direct mode and one entry point, because they read the cause register anyway.

<Quiz id="q2" />

<Quiz id="q3" />

## mret and sret {#xret}

A return from a trap has to restore the program counter, the privilege mode and the interrupt enable in one indivisible step. If the mode dropped first, a few instructions of the handler would run with too little privilege; if the jump came first, user code would run with kernel privilege. RISC-V does all of it in one instruction, and in normal execution `mret` and `sret` are the only instructions that lower the privilege mode.

> [!DEFINITION] mret and sret
> `mret`, executed in M mode:
>
> 1. sets the program counter to `mepc`;
> 2. sets the privilege mode to MPP;
> 3. sets MIE to MPIE;
> 4. sets MPIE to 1;
> 5. sets MPP to U, the least privileged mode the hart supports (M on a hart that has no U mode);
> 6. clears MPRV if the new mode is not M.
>
> `sret`, executed in S or M mode, does the same with `sepc`, SPP, SIE and SPIE, sets SPP to 0 (U), and clears MPRV, since it never returns to M mode.

Executing `mret` in S or U mode, or `sret` in U mode, raises an illegal-instruction exception, cause 2. With TSR set, `sret` in S mode is illegal too. In M mode `sret` is always legal on a hart that has S mode.

**Why xPP is reset to U.** Trap entry always writes xPP, so a return that follows a trap uses the right value whatever xPP held before. The reset matters for a return that no trap prepared: a second `mret` without a trap in between, or code that forgets to set MPP. Such a return goes to U mode, the mode with the least power, and cannot climb back into S or M mode by accident. The specification gives the same reason: the reset helps find bugs in software that manages the stack.

**Why sret needs SPP.** The same instruction ends a trap from user code and a trap from kernel code. A kernel's `sret` goes back to U mode after a system call and back to S mode after an interrupt that arrived while the kernel itself was running. The hardware cannot tell the two apart, so SPP, written at trap entry, carries the answer.

**The first entry into a lower mode.** At reset the hart is in M mode, and no trap has brought it there, so firmware that wants to start a kernel in S mode fakes the record a trap would have left: it writes MPP = S, as if the trap had come from S mode, and `mepc` = the kernel's entry point, as if that instruction had been interrupted, and then executes `mret`. A kernel that starts a new user program does the same with SPP = 0, SPIE = 1 (so that SIE will be 1 in U mode) and `sepc`, and executes `sret`. Both programs below begin this way.

<Quiz id="q4" />

## A round trip from M mode to U mode and back {#round-trip}

The first program runs on QEMU's virt machine with no firmware (`-bios none`), so it starts in M mode on hart 0 and owns the whole machine. It sets `mtvec` to a vectored table and turns MIE on; the `mie` register, which enables each interrupt source, is still 0, so nothing can interrupt yet. It then takes four traps. Trap 1 is an `ecall` in M mode itself. After the handler's `mret`, the program prints `mstatus` again and uses a second `mret` to drop to U mode, where trap 2 is an `ecall`. The handler for that trap turns on the machine software interrupt, by writing 1 to the hart's `msip` register in the CLINT and setting MSIE in `mie`, and returns past the `ecall`. The interrupt is taken as trap 3, and the second `ecall` in U mode is trap 4, after which the program powers QEMU off. Here is the main path:

```asm id="roundtrip-main"
        la   t0, vectors
        ori  t0, t0, 1                  # MODE = 1: vectored
        csrw mtvec, t0
        li   t0, 0x1888
        csrc mstatus, t0                # MPP = 0, MPIE = 0, MIE = 0
        csrsi mstatus, 8                # MIE = 1 (mie is 0: nothing can interrupt)
        la   a0, s_start
        call puts
        call fields
mcall:  ecall                           # trap 1: an ecall from M mode itself
        la   a0, s_back
        call puts
        call fields
        la   t0, user
        csrw mepc, t0
        mret                            # MPP is U: drop to U mode at user

user:                                   # U mode
        ecall                           # trap 2: a system call from U mode
        ecall                           # trap 4, after the interrupt (trap 3)
```

The handler prints one line per trap: the entry point it came in at, `mcause`, `mepc` as an offset from a label, and the three fields of the stack. For an exception it adds 4 to `mepc` before `mret`; for the interrupt it lowers the request and returns with `mepc` unchanged.

<details><summary>Full program</summary>

```asm id="roundtrip-full"
# M mode traps into itself, drops to U mode with mret, and U mode traps back.
# mtvec is vectored: exceptions enter at BASE, interrupt i at BASE + 4 * i.
        .equ UART,  0x10000000
        .equ MSIP0, 0x2000000           # CLINT: hart 0's software-interrupt bit

        .option norvc                   # every instruction is 4 bytes
        .section .text.init
        .globl _start
_start:                                 # M mode, after reset
        li   t0, -1
        csrw pmpaddr0, t0               # PMP: U mode may reach all memory
        li   t0, 0x1f
        csrw pmpcfg0, t0
        la   t0, vectors
        ori  t0, t0, 1                  # MODE = 1: vectored
        csrw mtvec, t0
        li   t0, 0x1888
        csrc mstatus, t0                # MPP = 0, MPIE = 0, MIE = 0
        csrsi mstatus, 8                # MIE = 1 (mie is 0: nothing can interrupt)
        la   a0, s_start
        call puts
        call fields
mcall:  ecall                           # trap 1: an ecall from M mode itself
        la   a0, s_back
        call puts
        call fields
        la   t0, user
        csrw mepc, t0
        mret                            # MPP is U: drop to U mode at user

user:                                   # U mode
        ecall                           # trap 2: a system call from U mode
        ecall                           # trap 4, after the interrupt (trap 3)

        .balign 64
vectors:                                # one instruction per entry
        j    exc                        # BASE + 0: every exception
        j    stray                      # BASE + 4: cause 1
        j    stray                      # BASE + 8: cause 2
        j    msi                        # BASE + 12: cause 3, M software interrupt
        j    stray                      # BASE + 16: cause 4
        j    stray                      # BASE + 20: cause 5
        j    stray                      # BASE + 24: cause 6
        j    stray                      # BASE + 28: cause 7
        j    stray                      # BASE + 32: cause 8
        j    stray                      # BASE + 36: cause 9
        j    stray                      # BASE + 40: cause 10
        j    stray                      # BASE + 44: cause 11
exc:    li   a2, 0
        j    report
msi:    li   a2, 12
        j    report
stray:  li   a0, 1
        j    fail

report:                                 # a2 = the entry's offset from BASE
        la   a0, s_entry
        call puts
        mv   a1, a2
        call hex
        la   a0, s_cause
        call puts
        csrr a1, mcause
        call hex
        csrr s9, mepc                   # print mepc as label + offset
        la   t0, user
        la   a0, s_user
        bgeu s9, t0, 1f
        la   t0, mcall
        la   a0, s_mcall
1:      sub  s9, s9, t0
        call puts
        mv   a1, s9
        call hex
        call fields

        csrr t0, mcause
        bltz t0, irq                    # bit 63 set: an interrupt
        csrr t0, mepc
        la   t1, user + 4
        beq  t0, t1, done               # the second ecall from U: power off
        addi t0, t0, 4
        csrw mepc, t0                   # return past the ecall
        csrr t1, mcause
        li   t2, 8
        bne  t1, t2, 2f                 # only the ecall from U arms the interrupt
        li   t0, 1 << 3
        csrs mie, t0                    # MSIE: allow the software interrupt
        li   t0, MSIP0
        li   t1, 1
        sw   t1, 0(t0)                  # and raise it
2:      mret
irq:    li   t0, MSIP0
        sw   zero, 0(t0)                # lower the request
        mret                            # mepc unchanged
done:   j    pass

fields:                                 # " MPP=n MPIE=n MIE=n" from mstatus, newline
        mv   s11, ra
        csrr s10, mstatus
        la   a0, s_mpp
        call puts
        srli a1, s10, 11
        andi a1, a1, 3
        call digit
        la   a0, s_mpie
        call puts
        srli a1, s10, 7
        andi a1, a1, 1
        call digit
        la   a0, s_mie
        call puts
        srli a1, s10, 3
        andi a1, a1, 1
        call digit
        li   a1, '\n' - '0'
        call digit
        mv   ra, s11
        ret

digit:  li   t0, UART                   # print the character '0' + a1
        addi t1, a1, '0'
        sb   t1, 0(t0)
        ret

puts:   li   t0, UART                   # print the string at a0
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

hex:    li   t0, UART                   # print a1 as 0x... without leading zeros
        li   t1, '0'
        sb   t1, 0(t0)
        li   t1, 'x'
        sb   t1, 0(t0)
        li   t2, 60
        li   t3, 0
3:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 4f
        bnez t3, 4f
        bnez t2, 6f
4:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 5f
        addi t1, t1, 'a' - '0' - 10
5:      addi t1, t1, '0'
        sb   t1, 0(t0)
6:      addi t2, t2, -4
        bgez t2, 3b
        ret

        .include "exit.S"

        .section .rodata
s_start: .asciz "M mode, start:"
s_back:  .asciz "M mode, after mret:"
s_entry: .asciz "BASE+"
s_cause: .asciz " mcause="
s_user:  .asciz " mepc=user+"
s_mcall: .asciz " mepc=mcall+"
s_mpp:   .asciz " MPP="
s_mpie:  .asciz " MPIE="
s_mie:   .asciz " MIE="
```

</details>

Each program ends by jumping to `pass`, a few lines in a file `exit.S` that store 0x5555 into QEMU's test device at 0x100000 and so power the machine off; `fail` stores `(code << 16) | 0x3333` instead, and QEMU exits with that code. [The chapter on assembly to executable](/riscv-assembly-to-executable) shows the file, the link script these programs use and the command that builds them. The first lines also give U mode access to all of memory through a PMP entry, which [Physical memory protection](/riscv-pmp) explains.

> [!REALRUN] On a real machine
> The program on QEMU's virt machine with one hart:
>
> ```text id="roundtrip-out"
> M mode, start: MPP=0 MPIE=0 MIE=1
> BASE+0x0 mcause=0xb mepc=mcall+0x0 MPP=3 MPIE=1 MIE=0
> M mode, after mret: MPP=0 MPIE=1 MIE=1
> BASE+0x0 mcause=0x8 mepc=user+0x0 MPP=0 MPIE=1 MIE=0
> BASE+0xc mcause=0x8000000000000003 mepc=user+0x4 MPP=0 MPIE=1 MIE=0
> BASE+0x0 mcause=0x8 mepc=user+0x4 MPP=0 MPIE=1 MIE=0
> ```

Line by line:

- **Start.** M mode has MIE = 1 and MPIE = 0, and MPP is 0.
- **Trap 1.** The `ecall` in M mode is an exception, cause 11, so it enters at BASE. MPP = 3 records that the trap came from M mode itself, and MPIE = 1 holds the old MIE.
- **After mret.** The return goes back to M mode, because MPP said so. MIE is 1 again, MPIE is 1, and MPP has been reset to 0. The program's next `mret` therefore drops to U mode without anyone writing MPP.
- **Trap 2.** The `ecall` from U mode, cause 8, enters at BASE with `mepc` at the `ecall` itself. MPIE = 1 shows that MIE was 1 in U mode: the earlier `mret` copied it from MPIE.
- **Trap 3.** The handler raised the software interrupt while MIE was 0, so it waited. The `mret` entered U mode, where M-mode interrupts are always enabled, and the hart took it before running the instruction at user + 4. The cause has bit 63 set and code 3, and the entry point is BASE + 12, as vectored mode promises. `mepc` is user + 4, the instruction that has not run yet.
- **Trap 4.** The handler returned with `mepc` unchanged, so the instruction at user + 4, the second `ecall`, ran and trapped.

![Time runs downward, with a lane for U mode on the left and M mode on the right. Start in M mode with MIE 1. Trap 1, an ecall in M mode with MPP 3, stays in M mode. An mret returns to M mode with MPP reset to 0. Another mret drops to U mode at user. Trap 2, an ecall, enters M mode at BASE. An mret returns to user + 4. Trap 3, the interrupt, enters M mode at BASE + 12. An mret returns to user + 4 again. Trap 4, an ecall, enters M mode and the program powers off.](figures/roundtrip.svg)

*Figure 4. The round trip as privilege mode over time. Arrows across the lanes are traps and returns.*

<Quiz id="q5" />

## Three traps from start to finish {#three-traps}

An operating system kernel takes its traps in S mode, so the second program sets the machine up that way. M mode delegates illegal instructions and `ecall` from U mode through `medeleg` and the supervisor timer interrupt through `mideleg`. It switches on the S-mode timer, `stimecmp`, through the STCE bit of `menvcfg` and the TM bit of `mcounteren` (the subject of [the timer chapter](/riscv-timers-clint-and-sstc)), and enters S mode with `mret`. S mode then prepares a return to U mode by hand, as a kernel does before it starts a user program:

```asm id="threetraps-main"
s_main:                                 # S mode: prepare a return to U mode
        la   t0, s_trap
        csrw stvec, t0                  # direct mode
        li   t0, 1 << 5
        csrs sie, t0                    # STIE: the timer may interrupt
        li   t0, 1 << 8
        csrc sstatus, t0                # SPP = 0: sret goes to U mode
        li   t0, 1 << 5
        csrs sstatus, t0                # SPIE = 1: SIE will be 1 in U mode
        la   t0, user
        csrw sepc, t0
        sret

user:                                   # U mode
        sret                            # trap 1: privileged, so illegal here
        li   a7, 64                     # trap 2, the timer, comes before this
        ecall                           # trap 3: a system call
        ecall                           # trap 4: report and power off
```

The user code is four instructions long. The first, `sret`, is privileged, so it is illegal in U mode. The handler, in direct mode, prints `scause`, `sepc` as an offset from `user`, `stval` and the three S-mode fields, then dispatches on the cause:

```asm id="threetraps-dispatch"
        csrr t0, scause
        bltz t0, timer                  # bit 63 set: an interrupt
        csrr t1, sepc
        li   t2, 2
        beq  t0, t2, illegal
        la   t2, user + 12
        beq  t1, t2, done               # the last ecall: power off
        addi t1, t1, 4
        csrw sepc, t1                   # a system call returns past the ecall
        sret
illegal:
        csrw STIMECMP, zero             # time >= 0: the timer is pending now
        addi t1, t1, 4
        csrw sepc, t1                   # skip the bad instruction
        sret
timer:  li   t0, -1
        csrw STIMECMP, t0               # clears the pending timer interrupt
        sret                            # sepc unchanged
```

<details><summary>Full program</summary>

```asm id="threetraps-full"
# Traps from U mode into S mode, the way a Unix-like kernel takes them: an illegal
# instruction, a timer interrupt and a system call.
        .equ UART,     0x10000000
        .equ STIMECMP, 0x14d
        .equ MENVCFG,  0x30a

        .option norvc                   # every instruction is 4 bytes
        .section .text.init
        .globl _start
_start:                                 # M mode: set up, then enter S mode
        li   t0, -1
        csrw pmpaddr0, t0               # PMP: S and U may reach all memory
        li   t0, 0x1f
        csrw pmpcfg0, t0
        li   t0, (1 << 2) | (1 << 8)
        csrw medeleg, t0                # illegal instruction, ecall from U: to S
        li   t0, 1 << 5
        csrw mideleg, t0                # supervisor timer interrupt: to S
        li   t0, 1
        slli t0, t0, 63
        csrs MENVCFG, t0                # STCE: S mode has the stimecmp timer
        csrsi mcounteren, 2             # TM: S mode may use time and stimecmp
        li   t0, -1
        csrw STIMECMP, t0               # no timer interrupt yet
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S
        la   t0, s_main
        csrw mepc, t0
        mret

s_main:                                 # S mode: prepare a return to U mode
        la   t0, s_trap
        csrw stvec, t0                  # direct mode
        li   t0, 1 << 5
        csrs sie, t0                    # STIE: the timer may interrupt
        li   t0, 1 << 8
        csrc sstatus, t0                # SPP = 0: sret goes to U mode
        li   t0, 1 << 5
        csrs sstatus, t0                # SPIE = 1: SIE will be 1 in U mode
        la   t0, user
        csrw sepc, t0
        sret

user:                                   # U mode
        sret                            # trap 1: privileged, so illegal here
        li   a7, 64                     # trap 2, the timer, comes before this
        ecall                           # trap 3: a system call
        ecall                           # trap 4: report and power off

        .balign 4
s_trap:                                 # S mode, every trap (direct mode)
        la   a0, s_cause
        call puts
        csrr a1, scause
        call hex
        la   a0, s_epc
        call puts
        csrr a1, sepc
        la   t0, user
        sub  a1, a1, t0
        call hex
        la   a0, s_tval
        call puts
        csrr a1, stval
        call hex
        call fields

        csrr t0, scause
        bltz t0, timer                  # bit 63 set: an interrupt
        csrr t1, sepc
        li   t2, 2
        beq  t0, t2, illegal
        la   t2, user + 12
        beq  t1, t2, done               # the last ecall: power off
        addi t1, t1, 4
        csrw sepc, t1                   # a system call returns past the ecall
        sret
illegal:
        csrw STIMECMP, zero             # time >= 0: the timer is pending now
        addi t1, t1, 4
        csrw sepc, t1                   # skip the bad instruction
        sret
timer:  li   t0, -1
        csrw STIMECMP, t0               # clears the pending timer interrupt
        sret                            # sepc unchanged
done:   j    pass

fields:                                 # " SPP=n SPIE=n SIE=n" from sstatus, newline
        mv   s11, ra
        csrr s10, sstatus
        la   a0, s_spp
        call puts
        srli a1, s10, 8
        andi a1, a1, 1
        call digit
        la   a0, s_spie
        call puts
        srli a1, s10, 5
        andi a1, a1, 1
        call digit
        la   a0, s_sie
        call puts
        srli a1, s10, 1
        andi a1, a1, 1
        call digit
        li   a1, '\n' - '0'
        call digit
        mv   ra, s11
        ret

digit:  li   t0, UART                   # print the character '0' + a1
        addi t1, a1, '0'
        sb   t1, 0(t0)
        ret

puts:   li   t0, UART                   # print the string at a0
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

hex:    li   t0, UART                   # print a1 as 0x... without leading zeros
        li   t1, '0'
        sb   t1, 0(t0)
        li   t1, 'x'
        sb   t1, 0(t0)
        li   t2, 60
        li   t3, 0
3:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 4f
        bnez t3, 4f
        bnez t2, 6f
4:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 5f
        addi t1, t1, 'a' - '0' - 10
5:      addi t1, t1, '0'
        sb   t1, 0(t0)
6:      addi t2, t2, -4
        bgez t2, 3b
        ret

        .include "exit.S"

        .section .rodata
s_cause: .asciz "scause="
s_epc:   .asciz " sepc=user+"
s_tval:  .asciz " stval="
s_spp:   .asciz " SPP="
s_spie:  .asciz " SPIE="
s_sie:   .asciz " SIE="
```

</details>

> [!REALRUN] On a real machine
> The program on QEMU's virt machine with one hart:
>
> ```text id="threetraps-out"
> scause=0x2 sepc=user+0x0 stval=0x10200073 SPP=0 SPIE=1 SIE=0
> scause=0x8000000000000005 sepc=user+0x4 stval=0x0 SPP=0 SPIE=1 SIE=0
> scause=0x8 sepc=user+0x8 stval=0x0 SPP=0 SPIE=1 SIE=0
> scause=0x8 sepc=user+0xc stval=0x0 SPP=0 SPIE=1 SIE=0
> ```

Every line shows SPP = 0, because each trap came from U mode, SPIE = 1, because SIE was 1 in U mode, and SIE = 0, as trap entry leaves it.

**Trap 1, an illegal instruction.** `scause` is 2 and `sepc` points at the faulting instruction itself. Here `stval` holds the instruction's bits, the 32-bit encoding of `sret`, which a handler could decode to see what went wrong. The specification lets a hart write either those bits or 0 for an illegal instruction; QEMU writes the bits, which is one allowed choice. This handler skips the instruction by adding 4 to `sepc`. It also sets `stimecmp` to 0, a time that has already passed, which makes the timer interrupt pending at once. In S mode with SIE = 0 that interrupt has to wait. A real kernel would usually end the process instead, or send it a signal.

**Trap 2, a timer interrupt.** The `sret` of trap 1 entered U mode, where S-mode interrupts are always enabled, and the waiting timer interrupt was taken before the instruction at user + 4 ran. `scause` has bit 63 set, which marks an interrupt, and holds code 5, and `sepc` is user + 4, the instruction to run next. The handler must remove the cause of the interrupt: a timer interrupt stays pending as long as the time has reached `stimecmp`, so it writes the largest possible value into `stimecmp`. It returns with `sepc` untouched so that the instruction at user + 4 runs normally. A kernel would use this moment to switch to another process; when this one is scheduled again, an `sret` resumes it at the same instruction, and it never notices.

**Trap 3, a system call.** `scause` is 8 and `sepc` is user + 8, the address of the `ecall` itself. A return to that address would run the `ecall` again, so the handler adds 4; `ecall` has no compressed form, so the step is always 4. The fourth line confirms it: the next trap comes from user + 12. A kernel whose system call may sleep keeps its own copy of `sepc` and adds 4 to the copy, because other traps on the same hart overwrite `sepc` in the meantime.

<Quiz id="q6" />

## Saving the interrupted registers {#context-save}

Nothing in trap entry saves the 31 general registers. They still hold the interrupted program's values when the first instruction of the handler runs, and that program expects every one of them back. An interrupt can arrive between any two instructions, so the program had no chance to put its temporaries away: the `t` and `a` registers that a function call may destroy ([the calling convention](/riscv-branches-jumps-and-calling-convention)) are as live as the `s` registers. A handler that calls a C function must therefore save at least every register that function may destroy: `ra`, `t0` to `t6` and `a0` to `a7`. The C function keeps the `s` registers intact itself, as the calling convention requires. The handler below still saves all 31, as a kernel does, so that the frame is a complete record of the interrupted program, one the kernel can inspect or switch away from.

To save anything the handler needs a register that holds a memory address, and every register belongs to the program. Its stack pointer cannot be trusted either: user code may have set `sp` to anything. RISC-V solves this with a scratch CSR, `mscratch` for M mode and `sscratch` for S mode, which code in a less privileged mode cannot read or write. The handler keeps the address of its own stack or save area there while the program runs, and its first instruction, `csrrw sp, mscratch, sp`, swaps the two. This one instruction reads `mscratch` into `sp` and writes the old `sp` into `mscratch`. Now `sp` points at the handler's stack, and the program's stack pointer waits in `mscratch` until the handler stores it. [MIPS](/mips-instruction-set-architecture#registers) reserved two general registers, `k0` and `k1`, for the kernel, which user code then could not use; the scratch CSR costs the program nothing.

The third program is a small kernel of this kind. Its handler stack starts at `_stack_top`, a symbol the link script places 16 KiB past the end of the program, and the user stack 8 KiB below it. M mode keeps the top of a handler stack in `mscratch`, drops to U mode, and U mode makes three system calls with the number in `a7`: print a string, print a number, power off. Before the first call it puts 20 in `t0` and 22 in `t1`, and after the call it adds them. The entry code builds a frame of 32 slots of 8 bytes, $32 \times 8 = 256$ bytes, in which slot $n$ at offset $8n$ holds register x$n$, so `a0` (x10) lands at offset 80 and `a7` (x17) at 136. Slot 0 stays empty because x0 is always zero, and slot 2 gets the program's `sp` from `mscratch`:

```asm id="savearea-entry"
trap_entry:
        csrrw sp, mscratch, sp          # sp = handler stack, mscratch = user sp
        addi  sp, sp, -256              # a frame of 32 slots of 8 bytes
        .irp n, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        sd    x\n, 8*\n(sp)             # slot n holds register xn
        .endr
        csrr  t0, mscratch
        sd    t0, 16(sp)                # slot 2: the user's sp
        mv    a0, sp                    # handle(frame, mcause, mepc)
        csrr  a1, mcause
        csrr  a2, mepc
        call  handle
        csrw  mepc, a0                  # handle() returns where to resume
        .irp n, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ld    x\n, 8*\n(sp)
        .endr
        addi  sp, sp, 256
        csrrw sp, mscratch, sp          # sp = user sp, mscratch = handler stack
        mret
```

The `.irp` directive repeats the line between it and `.endr` once for each listed number, so the assembler writes out the 30 stores and the 30 loads. The C function sees the frame as an array: it reads the call number from slot 17 and the argument from slot 10, writes the return value into slot 10, and returns `mepc` + 4. The loads then hand the changed `a0` to the program. The final swap puts the program's `sp` back and leaves the handler's stack address in `mscratch`, ready for the next trap.

![Left: two register pairs. Before the swap, sp holds the user stack address and mscratch the handler stack top. After csrrw sp, mscratch, sp they are exchanged. Right: the 256-byte frame on the handler stack, drawn with the higher addresses on top. From the bottom: offset 0, slot 0, unused; offset 8, slot 1, ra; offset 16, slot 2, the user's sp copied from mscratch; offset 24, slot 3, gp; then the slots up to offset 80, slot 10, a0, which carries the argument in and the return value out; offset 136, slot 17, a7, the call number; and offset 248, slot 31, t6. The frame ends at offset 256, the handler stack top.](figures/savearea.svg)

*Figure 5. The scratch swap and the save area. Slot n of the frame sits at offset 8n.*

<details><summary>Full program</summary>

```asm id="savearea-full"
# A trap handler of your own: U mode makes three system calls, and the M-mode
# entry code saves every register, calls a C function and restores them.
        .option norvc                   # every instruction is 4 bytes
        .section .text.init
        .globl _start
_start:                                 # M mode, after reset
        li   t0, -1
        csrw pmpaddr0, t0               # PMP: U mode may reach all memory
        li   t0, 0x1f
        csrw pmpcfg0, t0
        la   t0, trap_entry
        csrw mtvec, t0                  # direct mode
        la   t0, _stack_top             # free memory past the program
        csrw mscratch, t0               # the handler's stack, kept in mscratch
        li   t0, 3 << 11
        csrc mstatus, t0                # MPP = U
        la   t0, user
        csrw mepc, t0
        la   sp, _stack_top - 8192      # the user's stack, 8 KiB lower
        mret

user:                                   # U mode
        li   t0, 20
        li   t1, 22                     # live across the traps below
        la   a0, msg
        li   a7, 1
        ecall                           # call 1: print the string at a0
        add  a0, t0, t1                 # 42, but only if t0 and t1 survived
        li   a7, 2
        ecall                           # call 2: print a0 in decimal
        li   a7, 3
        ecall                           # call 3: power off

        .balign 4
trap_entry:
        csrrw sp, mscratch, sp          # sp = handler stack, mscratch = user sp
        addi  sp, sp, -256              # a frame of 32 slots of 8 bytes
        .irp n, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        sd    x\n, 8*\n(sp)             # slot n holds register xn
        .endr
        csrr  t0, mscratch
        sd    t0, 16(sp)                # slot 2: the user's sp
        mv    a0, sp                    # handle(frame, mcause, mepc)
        csrr  a1, mcause
        csrr  a2, mepc
        call  handle
        csrw  mepc, a0                  # handle() returns where to resume
        .irp n, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ld    x\n, 8*\n(sp)
        .endr
        addi  sp, sp, 256
        csrrw sp, mscratch, sp          # sp = user sp, mscratch = handler stack
        mret

        .include "exit.S"

        .section .rodata
msg:    .asciz "hello from U mode\n"
```

```c id="savearea-c"
/* The C half of the trap handler: frame->x[i] holds register xi. */
struct frame { unsigned long x[32]; };
enum { A0 = 10, A7 = 17 };

void pass(void);                        /* powers QEMU off */
void fail(unsigned long code);          /* powers it off with an error code */

static void putch(char c) { *(volatile unsigned char *)0x10000000 = c; }

static void print_str(const char *s) { while (*s) putch(*s++); }

static void print_dec(unsigned long n)
{
    char buf[20];
    int i = 0;
    do buf[i++] = (char)('0' + n % 10); while (n /= 10);
    while (i > 0) putch(buf[--i]);
    putch('\n');
}

unsigned long handle(struct frame *f, unsigned long mcause, unsigned long mepc)
{
    if (mcause != 8)                    /* only ecall from U mode is expected */
        fail(1);
    switch (f->x[A7]) {
    case 1: print_str((const char *)f->x[A0]); break;
    case 2: print_dec(f->x[A0]); break;
    case 3: pass();
    }
    f->x[A0] = 0;                       /* the call's return value */
    return mepc + 4;                    /* resume after the ecall */
}
```

</details>

The program prints:

```text id="savearea-out"
hello from U mode
42
```

The 42 is the sum the program computed after the first call returned, so `t0` and `t1` came back intact although the C code was free to use both.

> [!DEEPER] Going deeper
> **Traps from the handler's own mode.** This handler only ever sees traps from U mode. A kernel also takes traps while it runs in S mode itself, and then a blind swap would hand it whatever `sscratch` holds at that moment instead of a usable stack. Linux swaps `tp` rather than `sp` with `sscratch`, and keeps `sscratch` at 0 while the kernel runs: if the swap produced 0, the trap came from the kernel, so the entry code takes `tp` back from `sscratch` and stays on the kernel stack it is already using. xv6 avoids the question differently, by pointing `stvec` at one handler while user code runs and at another while the kernel runs.
>
> **Saving less.** A handler that returns without calling C code needs to save only the registers it touches; one that calls C but never switches tasks can skip the `s` registers. The floating-point registers are a larger cost, 32 more of them; kernels save them only when FS says Dirty, as [the floating-point chapter](/riscv-floating-point-f-and-d) explains, and the vector registers likewise with VS.
>
> **The frame as a record.** A kernel that switches processes keeps this frame per process, together with the saved `mepc` or `sepc`, so that the frame and the trap CSRs together describe exactly where the process stopped.

<Quiz id="q7" />

## MPRV and TSR {#mprv-tsr}

Two bits of `mstatus` let M mode act on behalf of, or keep watch over, the modes below it.

**MPRV, modify privilege.** With MPRV = 1, loads and stores in M mode use the address translation, the protection checks and the byte order of the mode held in MPP. Instruction fetches are not affected, so the code keeps running with M mode's rights. Firmware uses this to emulate an instruction that trapped, for example a misaligned load that the hardware does not support: it sets MPP to the mode that executed the load and MPRV to 1, and a plain `ld` then reads memory exactly as that mode would have, through its page table and its PMP rules, with no software page walk. MPRV is read-only 0 on a hart without U mode, and any `mret` or `sret` that leaves M mode clears it.

**TSR, trap sret.** With TSR = 1, `sret` in S mode raises an illegal-instruction exception. As long as M mode leaves that cause undelegated, every return of the S-mode kernel lands in M mode, which can emulate it. Firmware that emulates the hypervisor extension on a hart without it uses this, together with TVM for `satp` and `sfence.vma` and TW for `wfi`.

The fourth program shows both. No PMP entry exists at first, so U mode may touch no memory, while M mode, which PMP does not restrict without a locked entry, may touch all of it. The program sets MPP = U and MPRV = 1 and loads a word. Later it gives S mode a PMP entry, sets TSR, enters S mode with `mret`, and executes `sret` there:

```asm id="mprv-main"
        li   t0, 3 << 11
        csrc mstatus, t0                # MPP = U
        li   t0, MPRV
        csrs mstatus, t0                # loads and stores now act as U mode
        la   t1, word
        ld   t2, 0(t1)                  # U mode may not read it: trap
        csrr s0, mstatus                # back in M mode after the handler
        li   t0, MPRV
        csrc mstatus, t0                # MPRV = 0, so the UART works again
        # (print the line, give S mode a PMP entry, print the next prefix)
        li   t0, TSR | MPRV | (1 << 11)
        csrs mstatus, t0                # TSR = 1, MPRV = 1, MPP = S
        la   t0, smode
        csrw mepc, t0
        mret                            # to S mode, which clears MPRV
smode:  sret                            # S mode, TSR = 1: illegal
```

The handler prints `mcause` and the two fields, skips the load by adding 4 to `mepc`, and powers off after the second trap.

<details><summary>Full program</summary>

```asm id="mprv-full"
# MPRV and TSR: M mode loads with U mode's permissions, then S mode tries sret
# with TSR set. No PMP entry exists at first, so U mode may touch no memory.
        .equ UART, 0x10000000
        .equ MPRV, 1 << 17
        .equ TSR,  1 << 22

        .option norvc                   # every instruction is 4 bytes
        .section .text.init
        .globl _start
_start:                                 # M mode, no PMP entry yet
        la   t0, handler
        csrw mtvec, t0                  # direct mode
        la   a0, s_load
        call puts                       # print before MPRV is set
        li   t0, 3 << 11
        csrc mstatus, t0                # MPP = U
        li   t0, MPRV
        csrs mstatus, t0                # loads and stores now act as U mode
        la   t1, word
        ld   t2, 0(t1)                  # U mode may not read it: trap
        csrr s0, mstatus                # back in M mode after the handler
        li   t0, MPRV
        csrc mstatus, t0                # MPRV = 0, so the UART works again
        # (print the line, give S mode a PMP entry, print the next prefix)
        la   a0, s_back
        call puts
        mv   s10, s0
        call fields                     # the mstatus read right after the mret
        li   t0, -1
        csrw pmpaddr0, t0               # PMP: S mode may reach all memory
        li   t0, 0x1f
        csrw pmpcfg0, t0
        la   a0, s_tsr
        call puts
        li   t0, TSR | MPRV | (1 << 11)
        csrs mstatus, t0                # TSR = 1, MPRV = 1, MPP = S
        la   t0, smode
        csrw mepc, t0
        mret                            # to S mode, which clears MPRV
smode:  sret                            # S mode, TSR = 1: illegal

handler:                                # M mode, every trap (direct mode)
        la   a0, s_cause
        call puts
        csrr a1, mcause
        call hex
        csrr s10, mstatus
        call fields
        csrr t0, mcause
        li   t1, 5
        bne  t0, t1, done               # only the load fault returns
        csrr t0, mepc
        addi t0, t0, 4
        csrw mepc, t0                   # skip the load
        mret
done:   j    pass

fields:                                 # " MPP=n MPRV=n" from s10, newline
        mv   s11, ra
        la   a0, s_mpp
        call puts
        srli a1, s10, 11
        andi a1, a1, 3
        call digit
        la   a0, s_mprv
        call puts
        srli a1, s10, 17
        andi a1, a1, 1
        call digit
        li   a1, '\n' - '0'
        call digit
        mv   ra, s11
        ret

digit:  li   t0, UART                   # print the character '0' + a1
        addi t1, a1, '0'
        sb   t1, 0(t0)
        ret

puts:   li   t0, UART                   # print the string at a0
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

hex:    li   t0, UART                   # print a1 as 0x... without leading zeros
        li   t1, '0'
        sb   t1, 0(t0)
        li   t1, 'x'
        sb   t1, 0(t0)
        li   t2, 60
        li   t3, 0
3:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 4f
        bnez t3, 4f
        bnez t2, 6f
4:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 5f
        addi t1, t1, 'a' - '0' - 10
5:      addi t1, t1, '0'
        sb   t1, 0(t0)
6:      addi t2, t2, -4
        bgez t2, 3b
        ret

        .include "exit.S"

        .section .rodata
s_load:  .asciz "ld with MPRV=1, MPP=U:"
s_back:  .asciz "after mret to M:"
s_tsr:   .asciz "sret in S with TSR=1:"
s_cause: .asciz " mcause="
s_mpp:   .asciz " MPP="
s_mprv:  .asciz " MPRV="

        .balign 8
word:   .dword 42
```

</details>

```text id="mprv-out"
ld with MPRV=1, MPP=U: mcause=0x5 MPP=3 MPRV=1
after mret to M: MPP=0 MPRV=1
sret in S with TSR=1: mcause=0x2 MPP=1 MPRV=0
```

The first line is a load access fault, cause 5: the load ran with U mode's rights, and U mode has no PMP entry. Inside the handler MPRV is still 1, yet the handler can print, because trap entry wrote MPP = 3. With MPP = M, MPRV changes nothing, so a handler never runs with borrowed rights.

The second line is the trap to watch for. The `mret` returned to M mode, so it did not clear MPRV, and it reset MPP to U. Until the program cleared MPRV, every load and store in M mode acted as U mode again; a `call puts` in that window would have faulted on its first load, the `lbu` that reads the string, with the same load access fault. Firmware that sets MPRV clears it again as soon as the access is done.

The third line is the `sret` in S mode with TSR = 1: an illegal instruction, cause 2, taken into M mode with MPP = 1 because it came from S mode. MPRV is 0 because the `mret` into S mode cleared it.

<Quiz id="q8" />

## Exercise: a return that cannot tell {#exercise}

In the second program, S mode clears SPP before its `sret`, so that the hart enters U mode. Suppose the line `csrc sstatus, t0` that clears it is changed to `csrs sstatus, t0`, which sets SPP to 1 instead. What does the program print?

> [!SOLUTION] Show solution
>
> 1. The first `sret` now returns to S mode, because SPP = 1. It still jumps to `sepc`, which is `user`, sets SIE to SPIE (1), sets SPIE to 1 and resets SPP to 0.
> 2. The instruction at `user` is `sret`. In S mode it is legal, so it is not trapped. It runs as a second return: the program counter becomes `sepc`, still `user`, and the mode becomes SPP, which the first return reset to U. SIE becomes SPIE, which is 1.
> 3. The hart is now in U mode at `user` with SIE = 1, SPIE = 1 and SPP = 0, the state the unchanged program reaches with one `sret`. From here on everything happens as before, so the program prints the same four lines.
>
> The reset of SPP to U by the first return is what makes the second return land in U mode.

The timer interrupt in these programs was armed by hand. [Timer interrupts](/riscv-timers-clint-and-sstc) shows where the real one comes from, how `stimecmp` replaced the older M-mode timer relay, and why every timer handler must move `stimecmp` forward before it returns.
