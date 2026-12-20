---
title: "Supervisor Mode: the S CSRs, the ecall Ladder and Entering S-mode"
slug: "riscv-supervisor-mode"
date: "2026-12-22"
updated: "2026-12-22"
description: "The registers a RISC-V kernel uses in supervisor mode: sstatus, sie and sip as views of machine-mode registers, the trap CSRs and sscratch, the ecall ladder from user code to the kernel to firmware, how machine mode hands the hart to the kernel with mret, and scounteren."
tags: [risc-v, supervisor-mode, privileged-architecture, csr, sstatus, traps, ecall, sbi, scounteren]
series: "RISC-V"
series_order: 23
teaches: [s-csr-mirror, sstatus-view, sie-sip, stvec-sepc-scause-stval, sscratch, ecall-ladder, enter-s-from-m, scounteren]
mentions: [mstatus-overview, medeleg-mideleg, xie-xpie-xpp-stack, mcounteren]
prerequisites: [riscv-timers-clint-and-sstc]
merged_from: []
---

Machine mode can reach every register, every address and every instruction. An operating system kernel should not have that much power, because a bug in the kernel would then also be a bug in the layer that protects the platform. RISC-V therefore runs the kernel one level lower, in supervisor mode (S-mode), and leaves machine mode (M-mode) to a small layer of firmware. This chapter covers what S-mode gets in return: its own trap registers, three registers that are views of M-mode registers rather than registers of their own, a scratch register, a register that decides which counters user code may read, and the `ecall` instruction, which climbs from user code to the kernel and from the kernel to the firmware. It also shows the steps M-mode takes to hand the hart to a kernel at boot.

Most S-mode registers have an M-mode twin from the previous chapters, so for each one the chapter asks the same question: is it a register of its own, or a view of the M-mode one?

**Prerequisites:** [Privilege levels](/riscv-privilege-levels) for the three modes, `mstatus` and the delegation registers [`medeleg` and `mideleg`](/riscv-privilege-levels#delegation); [Traps I](/riscv-trap-causes) for cause codes and routing; [Traps II](/riscv-trap-entry-and-return) for the xIE, xPIE and xPP stack, `mret` and `sret`; and [the timer chapter](/riscv-timers-clint-and-sstc) for `mcounteren` and the Sstc timer.

## The S-mode CSRs and their M-mode twins {#s-csr-mirror}

A trap handler needs the same few things in every privilege mode: an address to jump to, the pc of the interrupted instruction, the reason for the trap, any extra detail, a place to park a register, and the state to restore on the way out. M-mode keeps these in `mtvec`, `mepc`, `mcause`, `mtval`, `mscratch` and `mstatus`. S-mode has a parallel set whose names start with s, so an S-mode handler is written the same way as an M-mode one. Figure 1 puts the two sets side by side.

![A table with three columns: the M-mode CSR with its number, the S-mode CSR with its number, and how they relate. mstatus 0x300 and sstatus 0x100, mie 0x304 and sie 0x104, mip 0x344 and sip 0x144 are views. mtvec 0x305 and stvec 0x105, mepc 0x341 and sepc 0x141, mcause 0x342 and scause 0x142, mtval 0x343 and stval 0x143, mscratch 0x340 and sscratch 0x140, mcounteren 0x306 and scounteren 0x106 are separate registers. medeleg 0x302 and mideleg 0x303 exist only in M-mode, satp 0x180 only in S-mode. Each S-mode number is 0x200 less than its M-mode twin.](figures/csr-mirror.svg)

*Figure 1. The S-mode CSRs beside their M-mode twins. Three are views; the others are separate registers.*

The twins come in two kinds.

- **Separate registers.** `stvec`, `sepc`, `scause`, `stval`, `sscratch` and `scounteren` have storage of their own. Writing `sepc` leaves `mepc` alone, so a trap into M-mode can arrive while an S-mode handler runs without destroying the S-mode handler's state. Each has the layout of its M-mode twin: `scause` uses the cause codes of `mcause`, and `stvec` the BASE and MODE fields of `mtvec`.
- **Views.** `sstatus`, `sie` and `sip` hold no bits of their own. Reading `sstatus` returns some of the bits of `mstatus`, and writing it changes those bits of `mstatus`. `sie` and `sip` relate to `mie` and `mip` in the same way.

Three registers have no twin. `satp`, which turns on address translation, exists only for S-mode: M-mode fetches its instructions at physical addresses and translates its loads and stores only when it asks for that with the [MPRV bit](/riscv-trap-entry-and-return#mprv-tsr). `medeleg` and `mideleg` exist only in M-mode, because only M-mode decides which traps S-mode may handle.

**Why S-mode needs views.** The CSR number carries the access rule. As [the chapter on CSRs](/riscv-csrs-fence-i-and-the-extension-landscape#csr-address) showed, bits 9:8 of the 12-bit number give the lowest mode that may access the register, and an access from a less privileged mode raises an illegal-instruction exception. `sepc` is 0x141, whose bits 9:8 hold 1, so S-mode may use it. `mepc` is 0x341, whose bits 9:8 hold 3, so only M-mode may. Every S-mode trap CSR sits 0x200 below its M-mode twin, which clears bit 9 and turns the 3 into a 1. S-mode therefore cannot name `mstatus` (0x300) at all, and it reaches its own part of that register through `sstatus` (0x100).

<Quiz id="q1" />

## sstatus: a window onto mstatus {#sstatus-view}

`mstatus` holds the trap stack and other state for both M-mode and S-mode. S-mode needs its half of that state, while M-mode must stay in control of all of it. RISC-V solves this with a mask: `sstatus` is `mstatus` with the M-mode fields hidden. Figure 2 is the third version of the running `mstatus` diagram, with the `sstatus` window shaded.

![Three rows of boxes, one per field of mstatus with its bit numbers. Shaded boxes are visible through sstatus: SIE 1, SPIE 5, UBE 6, SPP 8, VS 10:9, FS 14:13, XS 16:15, SUM 18, MXR 19, SPELP 23, SDT 24, UXL 33:32 and SD 63. White boxes are M-mode only: MIE 3, MPIE 7, MPP 12:11, MPRV 17, TVM 20, TW 21, TSR 22, SXL 35:34, SBE 36 and MBE 37. A note says that bits 62:38, 31:25, 4, 2 and 0 are reserved or belong to other extensions.](figures/sstatus-window.svg)

*Figure 2. mstatus with the sstatus window shaded. S-mode reads and writes only the shaded fields.*

[Traps II](/riscv-trap-entry-and-return#mstatus) went through `mstatus` field by field. Sorted by owner, the fields fall into two groups.

- **Visible through `sstatus`.** S-mode's trap stack: SIE (bit 1), SPIE (bit 5) and SPP (bit 8). Its memory-access bits SUM (bit 18) and MXR (bit 19), which [the page-fault chapter](/riscv-satp-tlb-and-page-faults#sum-mxr) uses. The extension states FS, VS and XS with their summary bit SD (bit 63), so that a kernel can save floating-point and vector registers only when they changed. UXL (bits 33:32), the register width of U-mode, and UBE (bit 6), its byte order. Two newer extensions add SPELP (bit 23) for landing pads and SDT (bit 24) for double traps.
- **Hidden.** M-mode's trap stack MIE, MPIE and MPP; the memory bit MPRV; the bits TVM, TW and TSR, with which M-mode traps S-mode's use of `satp`, `wfi` and `sret`; the width SXL; and the byte-order bits MBE and SBE.

A kernel can therefore manage its own interrupt enable, its access to user memory and its lazy saving of registers, and it can neither see nor change anything that would let it escape M-mode's control. The privileged specification goes further and keeps every trace of the more privileged modes out of the S-mode CSRs, so that a kernel cannot even tell whether a machine mode exists above it. That is what later lets a hypervisor run a kernel in a virtual machine. SPP is one bit where MPP is two, because a trap into S-mode can come only from U-mode (0) or S-mode (1).

**Watching the window.** A bare-metal program on QEMU's virt machine makes the view visible. In M-mode it sets SIE and SUM in `mstatus`, sets MPP to S and prints `mstatus`. It then drops to S-mode, prints `sstatus`, clears SIE through `sstatus`, and later makes an `ecall` back to M-mode, which prints `mstatus` once more. The program prints its numbers in hexadecimal with an underscore between groups of four digits. These are the lines about the window:

```text id="views-status"
M: mstatus at reset        0xa_0000_0000
M: mstatus before mret     0xa_0004_0802
S: sstatus                 0x2_0004_0002
M: mstatus                 0xa_0004_0800
```

At reset only UXL and SXL are set, each to 2 (64 bits), which puts ones in bits 33 and 35. Those two bits make the leading a, binary 1010, of the first line. Before the `mret`, bits 1 (SIE), 11 (the low bit of MPP, which now holds 1) and 18 (SUM) are set as well. Read from S-mode, the same register shows only bits 1, 18 and 33. The `mret` has already reset MPP to U (0), which removes the 8 from the last group, and the view hides SXL, which turns the a into a 2. After S-mode cleared SIE through `sstatus`, M-mode finds bit 1 clear in `mstatus`, because it is one bit seen through two names. The `ecall` itself set MPP to S again and copied MIE, which was 0, into MPIE. The full program and its complete output are at the end of the [next section](#sie-sip).

The view gives M-mode the last word. Firmware can read or change S-mode's interrupt enable at any time through `mstatus`, while S-mode cannot reach M-mode's.

> [!DEEPER] Going deeper
> **Reset values.** The specification resets only a few `mstatus` fields: MIE and MPRV to 0, MBE to 0 on a hart that supports little-endian accesses, and, on a hart with the double-trap extension Smdbltrp, MDT to 1. SIE, SPIE and SPP start with whatever the hardware chooses. QEMU starts them at 0, as the first line of the run shows, but a kernel that needs interrupts off should clear SIE itself rather than trust the firmware or the reset.
>
> **How loose the view may be.** The specification says only that `sstatus` is a subset of `mstatus`, and that in a straightforward implementation reading or writing a field of `sstatus` reads or writes the field of `mstatus` with the same name. The hypervisor extension of [Part V](/h-extension-modes-and-csrs#vs-csrs) is where that freedom is used: while a virtual machine runs, its kernel's accesses to `sstatus` go to a separate register, `vsstatus`, so the guest kernel's SIE is not the host kernel's.

<Quiz id="q2" />

## sie and sip: views through mideleg {#sie-sip}

S-mode has three interrupt sources of its own: software (bit 1), timer (bit 5) and external (bit 9). `mie` and `mip` hold the enable and pending bits for these and for M-mode's three (bits 3, 7 and 11). `sie` and `sip` are views of `mie` and `mip`, and the mask that forms the view is `mideleg`: bit $i$ of `sie` or `sip` exists only if M-mode has delegated interrupt $i$ to S-mode. For an interrupt that is not delegated, both bits are read-only zero.

The rule from [Traps I](/riscv-trap-causes#pending-and-enabled) says when a delegated interrupt is taken. Its bit must be set in both `sip` and `sie`, and the hart's current mode decides the rest.

- In S-mode, the interrupt is taken only if `sstatus.SIE` is 1.
- In U-mode, it is always taken, whatever SIE says, so a user program cannot hold off the kernel's timer.
- In M-mode, it is never taken. A delegated interrupt waits until the hart leaves M-mode.

![Two panels showing bits 11, 9, 7, 5, 3 and 1 of the interrupt registers, labelled MEI, SEI, MTI, STI, MSI and SSI. In each panel code writes 0x220 through sie, which sets bits 9 and 5. Top panel, mideleg is 0: the bits are not delegated, the write is lost, and mie stays 0x0. Bottom panel, mideleg is 0x222, bits 1, 5 and 9: the write sets bits 9 and 5 of mie, and 0x220 is what both mie and sie read afterwards.](figures/sie-mideleg.svg)

*Figure 3. sie is mie seen through mideleg. A write to a bit that is not delegated is lost.*

The order of setup therefore matters. `sie` is a view even when M-mode writes it, so firmware that enables S-mode interrupts through `sie` before it writes `mideleg` writes bits that do not exist yet, and the write is lost. The program from the previous section tries both orders. Then, from S-mode, it tries to set all three S-level pending bits with one write to `sip`:

```text id="views-sie"
M: mideleg 0,     sie |= 0x220: mie 0x0
M: mideleg 0x222, sie |= 0x220: mie 0x220
S: sip after sip |= 0x222  0x2
```

0x220 is bits 9 and 5, the external and timer enables, and 0x222 adds bit 1. With `mideleg` still 0, the write to `sie` changed nothing. Once the three S-level interrupts were delegated, the same write set both bits of `mie`.

Only SSIP stuck in `sip`. S-mode may set and clear its own software-interrupt bit, which lets a hart post an interrupt to itself, for example to run deferred work once it enables interrupts again. To interrupt another hart, a kernel asks the firmware with an SBI call or writes a memory-mapped software-interrupt device. STIP and SEIP are read-only in `sip`, because the execution environment sets and clears them. With the Sstc extension turned on, STIP is set whenever `time` has reached `stimecmp` and clears when S-mode writes a later `stimecmp` ([the timer chapter](/riscv-timers-clint-and-sstc#sstc)). SEIP follows the interrupt controller's request for this hart's S-mode context, and S-mode clears it by claiming and completing the interrupt ([the PLIC chapter](/riscv-plic#claim-complete)).

> [!DEEPER] Going deeper
> **Which interrupts exist.** Every bit of `sie` and `sip` is WARL. A kernel learns which S-level interrupts a hart implements by writing ones to every bit of `sie` and reading back which stayed set. Bit 13, the local counter-overflow interrupt of the Sscofpmf extension, is a fourth S-level source on harts that have it. When several delegated interrupts are pending and enabled at once, S-mode takes them in the order external, software, timer, then counter overflow.
>
> **Beyond the mask.** The Advanced Interrupt Architecture adds two registers, `mvien` and `mvip`, with which M-mode can give S-mode a software-controlled interrupt bit for an interrupt that `mideleg` does not delegate. This chapter keeps to the base rule, where `mideleg` alone decides what S-mode sees.

<details><summary>Full program</summary>

```asm id="views-full"
# sstatus, sie and sip are views of M-mode registers, and mideleg,
# medeleg and mcounteren decide what S-mode may see and do.
# QEMU virt, -bios none: M-mode sets things up, S-mode looks from below.
        .equ UART, 0x10000000
        .option norvc
        .section .text.init
        .globl _start
_start:                                 # M mode, after reset
        li   t0, 0x3fffffffffffff
        csrw pmpaddr0, t0
        li   t0, 0xf
        csrw pmpcfg0, t0
        la   t0, m_trap
        csrw mtvec, t0
        la   a0, t_reset
        csrr a1, mstatus
        call show
        csrw medeleg, zero              # every exception from S goes to M
        li   t0, 0x220                  # SEIE | STIE, before delegating
        csrs sie, t0
        la   a0, t_sie0
        csrr a1, mie
        call show
        li   t0, 0x222
        csrw mideleg, t0                # delegate SSI, STI and SEI
        li   t0, 0x220                  # the same write, after delegating
        csrs sie, t0
        la   a0, t_sie1
        csrr a1, mie
        call show
        li   t0, 2
        csrw mcounteren, t0             # S may read time, not cycle
        li   t0, (1 << 1) | (1 << 18)
        csrs mstatus, t0                # SIE and SUM, set from M
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S
        la   a0, t_mstatus
        csrr a1, mstatus
        call show
        la   t0, s_main
        csrw mepc, t0
        mret

s_main:                                 # S mode
        la   t0, s_trap
        csrw stvec, t0
        la   a0, t_sstatus
        csrr a1, sstatus
        call show
        csrci sstatus, 2                # S clears SIE
        li   t0, 0x222
        csrs sip, t0                    # try to raise SSIP, STIP and SEIP
        la   a0, t_sip
        csrr a1, sip
        call show
        csrci sip, 2
        rdtime t0                       # allowed: mcounteren.TM = 1
        la   a0, t_time
        call puts
        rdcycle t0                      # mcounteren.CY = 0: illegal in S
        ecall                           # medeleg bit 9 clear: to M
        ecall                           # M set bit 9: stays in S

s_trap:
        la   a0, t_scause
        csrr a1, scause
        call show
        j    pass

m_trap:                                 # M mode, entered from S
        la   a0, t_mcause
        csrr a1, mcause
        call show
        la   a0, t_mtval
        csrr a1, mtval
        call show
        csrr t0, mcause
        li   t1, 9
        bne  t0, t1, 1f
        la   a0, t_mstatus2
        csrr a1, mstatus
        call show
        li   t0, 1 << 9
        csrs medeleg, t0                # delegate ecall from S to S
1:      csrr t0, mepc
        addi t0, t0, 4
        csrw mepc, t0
        mret

puts:                                   # print the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

show:                                   # print the string at a0, a1 in hex, newline
        mv   t5, ra
        call puts
        li   t0, UART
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
6:      beqz t3, 7f                     # nothing printed yet
        beqz t2, 7f                     # the last digit
        andi t1, t2, 15
        bnez t1, 7f
        li   t1, '_'
        sb   t1, 0(t0)                  # _ between groups of 4 digits
7:      addi t2, t2, -4
        bgez t2, 3b
        li   t1, '\n'
        sb   t1, 0(t0)
        mv   ra, t5
        ret

        .include "exit.S"

        .section .rodata
t_reset:    .asciz "M: mstatus at reset        "
t_sie0:     .asciz "M: mideleg 0,     sie |= 0x220: mie "
t_sie1:     .asciz "M: mideleg 0x222, sie |= 0x220: mie "
t_mstatus:  .asciz "M: mstatus before mret     "
t_sstatus:  .asciz "S: sstatus                 "
t_sip:      .asciz "S: sip after sip |= 0x222  "
t_time:     .asciz "S: rdtime ok\n"
t_mcause:   .asciz "M: mcause                  "
t_mtval:    .asciz "M: mtval                   "
t_mstatus2: .asciz "M: mstatus                 "
t_scause:   .asciz "S: scause                  "
```

It prints:

```text id="views-out"
M: mstatus at reset        0xa_0000_0000
M: mideleg 0,     sie |= 0x220: mie 0x0
M: mideleg 0x222, sie |= 0x220: mie 0x220
M: mstatus before mret     0xa_0004_0802
S: sstatus                 0x2_0004_0002
S: sip after sip |= 0x222  0x2
S: rdtime ok
M: mcause                  0x2
M: mtval                   0xc000_22f3
M: mcause                  0x9
M: mtval                   0x0
M: mstatus                 0xa_0004_0800
S: scause                  0x9
```

</details>

<Quiz id="q3" />

## stvec, sepc, scause and stval {#trap-csrs}

When a trap goes to S-mode (an `ecall` from user code, a page fault, a timer interrupt that M-mode delegated), the hardware does [the same five things](/riscv-trap-causes#lifecycle) it does for M-mode, with the S-mode registers:

1. `sepc` gets the pc of the instruction that trapped (for an interrupt, the instruction that would have run next).
2. `scause` gets the cause: bit 63 is 1 for an interrupt and 0 for an exception, and the low bits hold the code.
3. `stval` gets extra information, or 0.
4. In `sstatus`, SPIE gets SIE, SIE becomes 0, and SPP gets the mode the hart was in.
5. The mode becomes S, and the pc becomes the address that `stvec` gives.

`sret` undoes the last two steps: the pc gets `sepc`, the mode becomes SPP, SIE gets SPIE, SPIE becomes 1 and SPP becomes 0 (U). [Traps II](/riscv-trap-entry-and-return#entry-stack) works through this stack bit by bit. Here are the S-mode specifics.

**`stvec`** holds the handler's address in BASE (bits 63:2) and a MODE in bits 1:0: 0 for direct, where every trap goes to BASE, and 1 for vectored, where interrupt $n$ goes to BASE + $4n$ and every exception still goes to BASE. Most kernels use direct mode and dispatch on `scause` in software.

**`sepc`** holds a full virtual address. For an `ecall` it is the address of the `ecall` itself, so a system call handler must add 4 before `sret`, or the `ecall` runs again forever. Bit 0 of `sepc` always reads 0, since every instruction starts on an even address.

**`scause`** uses the codes of [Traps I](/riscv-trap-causes#cause-codes). These are the ones a kernel meets most often:

| scause | Meaning | stval holds |
|---|---|---|
| 2 | illegal instruction | the instruction bits |
| 3 | breakpoint (`ebreak`) | the address of the `ebreak` |
| 5, 7 | load or store access fault | the faulting address |
| 8 | `ecall` from U-mode | 0 |
| 9 | `ecall` from S-mode, if delegated | 0 |
| 12, 13, 15 | instruction, load or store page fault | the faulting virtual address |
| interrupt 1, 5, 9 | S software, timer, external | 0 |

**`stval`** is what makes a page fault recoverable: it names the virtual address the kernel must map in. The specification lets a platform write 0 instead of the values in the last column, but a paging kernel depends on the addresses of page faults, and QEMU provides them. For an illegal instruction QEMU reports the instruction bits, as a run [further down](#scounteren) shows.

**A user system call, step by step.** Suppose a user program has an `ecall` at address 0x1000, `sstatus.SIE` is 1, and `medeleg` bit 8 is set, so that the trap goes to S-mode. When the `ecall` executes:

- `sepc` = 0x1000, `scause` = 8 and `stval` = 0;
- SPIE = 1 (the old SIE), SIE = 0 and SPP = 0 (the trap came from U-mode);
- the hart is in S-mode at the address in `stvec`.

The handler adds 4 to `sepc`, so `sret` resumes the program at 0x1004 in U-mode with SIE back at 1. A handler that may be interrupted, or may switch to another process before it returns, first copies `sepc` to memory, because the next trap into S-mode overwrites it.

<Quiz id="q4" />

## sscratch: the handler's one free register {#sscratch}

A trap from user code arrives with all 31 general registers holding the program's values. As [Traps II](/riscv-trap-entry-and-return#context-save) showed for M-mode, the handler must save them before it can use any, it needs a register that holds an address before it can store anything, and it cannot trust the program's `sp`. `sscratch` is S-mode's way out. It is a 64-bit CSR that the hardware never reads or writes on a trap, and that U-mode cannot access, since its number 0x140 has 1 in bits 9:8. The specification suggests a use, and kernels follow one of two designs.

**Keep a pointer in it.** While user code runs, `sscratch` holds the address of something the kernel needs: the top of this hart's kernel stack, a per-hart save area, or the current task's structure. The handler's first instruction swaps it with a general register. The ladder program of the next section keeps the kernel stack there:

```asm id="s-trap-entry"
s_trap:                                 # S-mode, entered from U
        csrrw sp, sscratch, sp          # sp = kernel stack, sscratch = user sp
        addi sp, sp, -256
        .irp r, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        sd   x\r, \r*8(sp)              # save the user's registers
        .endr
s_ret:
        sd   s5, 10*8(sp)               # the result goes back in a0
        csrr t0, sepc
        addi t0, t0, 4
        csrw sepc, t0                   # resume after the ecall
        .irp r, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ld   x\r, \r*8(sp)
        .endr
        addi sp, sp, 256
        csrrw sp, sscratch, sp          # user sp back, kernel stack in sscratch
        sret
```

`csrrw sp, sscratch, sp` reads `sscratch` into `sp` and writes the user's `sp` into `sscratch` in one instruction, so no register is lost. The handler then saves the other registers on the kernel stack, register x$n$ at offset $8n$. The serving code, shown in the next section, sits between the two parts. On the way out the handler stores the result in the slot of `a0` (x10, offset 80), adds 4 to `sepc`, reloads the registers and swaps again. The second swap puts the user's `sp` back and leaves the top of the kernel stack in `sscratch`, ready for the next trap.

**Park a register in it.** If the save area sits at an address that one or two instructions can build from a constant, for example the same virtual address in every process's address space, `sscratch` only has to hold one user register for a moment. The handler starts with `csrw sscratch, a0`, which frees `a0`; it loads the constant address into `a0` and saves the other registers through it; then `csrr t0, sscratch` fetches the parked value, and the handler stores it in the save area too. Nothing has to be left in `sscratch` for the next trap.

Both designs must also handle traps that arrive while the kernel itself runs, when `sscratch` does not hold what a user trap expects. One answer switches `stvec`: the kernel points it at a separate handler for kernel traps, which can use the current kernel stack directly, and points it back at the user handler just before each `sret` to U-mode. The other answer keeps a marker in `sscratch`. Linux holds the current task's pointer there while user code runs and 0 while the kernel runs, so a swap that yields 0 tells the handler that the trap came from the kernel. The ladder program needs neither, because every trap it takes into S-mode comes from U-mode.

<Quiz id="q5" />

## The ecall ladder {#ecall-ladder}

RISC-V has one `ecall` instruction, and what it means depends on the mode that executes it. The cause code records the mode: 8 for an `ecall` from U-mode, 9 from S-mode and 11 from M-mode. Delegation decides where each one goes, and a trap never goes to a less privileged mode than the one it came from (Figure 4).

- **U to S: a system call.** With `medeleg` bit 8 set, the trap goes to S-mode. On Linux, `a7` holds the system call number and `a0` to `a5` the arguments, and the kernel puts the result in `a0`; `write` is number 64 and `exit` is 93.
- **S to M: a firmware call.** With `medeleg` bit 9 clear, the trap goes to M-mode. This is how a kernel calls the Supervisor Binary Interface (SBI) that firmware such as OpenSBI provides. `a7` holds an extension ID, `a6` a function ID and `a0` to `a5` the arguments. The firmware returns an error code in `a0` and a value in `a1`, and it preserves every other register. [The boot chapter](/riscv-boot-sbi-and-device-trees#sbi-extensions) lists the SBI extensions.
- **M to M.** An `ecall` from M-mode traps into M-mode itself. `medeleg` bit 11 is read-only zero, since that trap could never move to a less privileged mode anyway (QEMU keeps the bit writable, which [changes nothing](/riscv-trap-causes#delegation)).

![Three boxes stacked: M-mode firmware at the top, S-mode kernel in the middle, U-mode program at the bottom. An arrow from U up to S: ecall from U, cause 8, delegated because medeleg bit 8 is 1; a7 holds the system call number, a0 to a5 the arguments, and the result comes back in a0. An arrow from S up to M: ecall from S, cause 9, goes to M because medeleg bit 9 is 0; a7 holds the extension, a6 the function, and a0 returns an error and a1 a value. Next to M: an ecall from M, cause 11, stays in M. Arrows down are labelled mret and sret.](figures/ecall-ladder.svg)

*Figure 4. The ecall ladder. Each rung is the same instruction; the cause code and medeleg decide where it lands.*

**The ladder in a bare-metal program.** The next program plays all three roles on QEMU, with no firmware. M-mode makes one `ecall` of its own, delegates only cause 8 and drops to S-mode, and the kernel drops to U-mode. The user program asks for the two bytes "hi" to be written, with Linux's numbering and arguments, `write(1, msg, 2)`, and then calls `exit`. The kernel serves the write one byte at a time with the write-byte function (function 2) of the SBI debug console extension, DBCN. It serves the exit with function 0 of the system reset extension, SRST, and reset type 0, which shuts the machine down. Each extension ID is its name in four ASCII letters, packed into one number. This is the kernel's side:

```asm id="ladder-serve"
sys_write:                              # a1 = buffer, a2 = count
        ld   s6, 11*8(sp)               # the user's a1
        ld   s7, 12*8(sp)               # the user's a2
        li   s8, 0
1:      bgeu s8, s7, 2f
        add  t0, s6, s8
        lbu  a0, 0(t0)                  # the next byte
        li   a7, DBCN
        li   a6, 2                      # function 2: write one byte
        call sbi_call
        addi s8, s8, 1
        j    1b
2:      mv   s5, s7                     # the result: bytes written
        j    s_ret
sbi_call:                               # a7 = extension, a6 = function
        ecall                           # cause 9: to the firmware
        ret
```

`s6` and `s7` hold the user's `a1` and `a2`, read back from the save area, since the handler's own printing has used the registers meanwhile. Each `call sbi_call` is a second trap, into M-mode. The firmware's handler adds 4 to `mepc` before its `mret`, just as the kernel adds 4 to `sepc`: each level advances its own saved pc, because each `ecall` is its own trap. Every level also prints a trace line for each trap it takes, straight to the UART, so the run shows the whole climb. The two stacks lie in free memory above the program: the firmware's starts at `_stack_top`, a symbol [the link script](/riscv-assembly-to-executable#linker-script) places 16 KiB past the end of the program, and the kernel's 4 KiB lower.

<details><summary>Full program</summary>

```asm id="ladder-full"
# The ecall ladder on QEMU's virt machine with -bios none (no firmware).
# M-mode plays the firmware, S-mode a tiny kernel and U-mode a program.
# U asks S to write two bytes and then to exit; S serves both requests
# with SBI calls to M. Every level prints one trace line per trap.
        .equ UART, 0x10000000
        .equ DBCN, ('D'<<24)|('B'<<16)|('C'<<8)|'N'  # SBI debug console
        .equ SRST, ('S'<<24)|('R'<<16)|('S'<<8)|'T'  # SBI system reset
        .option norvc                   # 4-byte instructions only
        .section .text.init
        .globl _start
_start:                                 # M-mode, after reset
        la   t0, m_trap
        csrw mtvec, t0
        la   t0, _stack_top
        csrw mscratch, t0               # the firmware's stack, at the top
mcall:  ecall                           # cause 11: stays in M-mode
        li   t0, 0x3fffffffffffff
        csrw pmpaddr0, t0               # PMP entry 0 covers all memory
        li   t0, 0xf
        csrw pmpcfg0, t0                # and lets S and U read, write, execute
        li   t0, 1 << 8
        csrw medeleg, t0                # delegate the ecall from U, nothing else
        csrw satp, zero                 # S starts with translation off
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S
        la   t0, kernel
        csrw mepc, t0
        mret                            # "return" to S-mode at kernel

kernel:                                 # S-mode
        la   t0, s_trap
        csrw stvec, t0
        la   t0, _stack_top - 4096
        csrw sscratch, t0               # kernel stack, 4 KiB lower
        li   t0, 1 << 8
        csrc sstatus, t0                # SPP = U
        la   t0, user
        csrw sepc, t0
        sret                            # "return" to U-mode at user

user:                                   # U-mode
        li   a7, 64                     # write(1, msg, 2)
        li   a0, 1
        la   a1, msg
        li   a2, 2
        ecall
        li   a7, 93                     # exit(a0): a0 holds write's result
        ecall

s_trap:                                 # S-mode, entered from U
        csrrw sp, sscratch, sp          # sp = kernel stack, sscratch = user sp
        addi sp, sp, -256
        .irp r, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        sd   x\r, \r*8(sp)              # save the user's registers
        .endr
        mv   s4, a7                     # the system call number
        mv   s5, a0                     # its first argument
        la   a0, t_scause
        csrr a1, scause
        call dec
        la   a0, t_sepc
        csrr a1, sepc
        la   t0, user
        sub  a1, a1, t0
        call dec
        la   a0, t_spp
        csrr a1, sstatus
        srli a1, a1, 8
        andi a1, a1, 1                  # SPP: 0, the trap came from U
        call dec
        la   a0, t_a7
        mv   a1, s4
        call dec
        la   a0, t_a0
        mv   a1, s5
        call dec
        la   a0, t_nl
        call puts
        li   t0, 64
        beq  s4, t0, sys_write
        li   t0, 93
        beq  s4, t0, sys_exit
        li   s5, -38                    # ENOSYS: no such system call
        j    s_ret

sys_write:                              # a1 = buffer, a2 = count
        ld   s6, 11*8(sp)               # the user's a1
        ld   s7, 12*8(sp)               # the user's a2
        li   s8, 0
1:      bgeu s8, s7, 2f
        add  t0, s6, s8
        lbu  a0, 0(t0)                  # the next byte
        li   a7, DBCN
        li   a6, 2                      # function 2: write one byte
        call sbi_call
        addi s8, s8, 1
        j    1b
2:      mv   s5, s7                     # the result: bytes written
        j    s_ret

sys_exit:
        li   a0, 0                      # reset type 0: shut down
        li   a1, 0                      # reason 0: none
        li   a7, SRST
        li   a6, 0                      # function 0: system reset
        call sbi_call                   # does not return

s_ret:
        sd   s5, 10*8(sp)               # the result goes back in a0
        csrr t0, sepc
        addi t0, t0, 4
        csrw sepc, t0                   # resume after the ecall
        .irp r, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ld   x\r, \r*8(sp)
        .endr
        addi sp, sp, 256
        csrrw sp, sscratch, sp          # user sp back, kernel stack in sscratch
        sret

sbi_call:                               # a7 = extension, a6 = function
        ecall                           # cause 9: to the firmware
        ret

m_trap:                                 # M-mode: the firmware
        csrrw sp, mscratch, sp          # sp = firmware stack
        addi sp, sp, -256
        .irp r, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        sd   x\r, \r*8(sp)
        .endr
        csrr s1, mcause
        csrr s2, mepc
        csrr s3, mstatus
        srli s3, s3, 11
        andi s3, s3, 3                  # MPP: the mode the trap came from
        mv   s4, a0
        la   a0, t_mcause
        mv   a1, s1
        call dec
        la   a0, t_m_user               # name mepc by the code it is in
        la   t0, user
        beqz s3, 1f
        la   a0, t_m_sbi
        la   t0, sbi_call
        li   t1, 1
        beq  s3, t1, 1f
        la   a0, t_m_mcall
        la   t0, mcall
1:      sub  a1, s2, t0
        call dec
        la   a0, t_mpp
        mv   a1, s3
        call dec
        li   t0, 11
        beq  s1, t0, m_ret              # its own ecall: nothing to do
        li   t0, 9
        bne  s1, t0, m_stop             # not an SBI call: stop
        la   a0, t_a7
        ld   a1, 17*8(sp)
        call name                       # the extension, as four letters
        la   a0, t_a6
        ld   a1, 16*8(sp)
        call dec
        ld   t0, 17*8(sp)
        li   t1, SRST
        beq  t0, t1, m_reset
        la   a0, t_a0q
        call puts
        li   t0, UART
        sb   s4, 0(t0)                  # the service: write the byte
        la   a0, t_q
        call puts
        sd   zero, 10*8(sp)             # a0 = 0: success
        sd   zero, 11*8(sp)             # a1 = 0: no value

m_ret:
        la   a0, t_nl
        call puts
        addi s2, s2, 4
        csrw mepc, s2                   # resume after the ecall
        .irp r, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ld   x\r, \r*8(sp)
        .endr
        addi sp, sp, 256
        csrrw sp, mscratch, sp
        mret

m_reset:
        la   a0, t_a0
        mv   a1, s4
        call dec
        la   a0, t_nl
        call puts
        j    pass                       # shut down: power off

m_stop:
        la   a0, t_stop
        call puts
        j    pass

puts:                                   # print the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

dec:                                    # print the string at a0, then a1 in decimal
        mv   t3, ra
        call puts
        li   t0, UART
        li   t2, 10
        li   t1, 1
1:      divu t4, a1, t1                 # find the highest power of 10 in a1
        bltu t4, t2, 2f
        mul  t1, t1, t2
        j    1b
2:      divu t4, a1, t1
        addi t4, t4, '0'
        sb   t4, 0(t0)
        remu a1, a1, t1
        divu t1, t1, t2
        bnez t1, 2b
        mv   ra, t3
        ret

name:                                   # print the string at a0, then a1 as 4 letters
        mv   t3, ra
        call puts
        li   t0, UART
        li   t2, 24
1:      srl  t1, a1, t2
        sb   t1, 0(t0)
        addi t2, t2, -8
        bgez t2, 1b
        mv   ra, t3
        ret

        .include "exit.S"

        .section .rodata
msg:        .ascii "hi"
t_scause:   .asciz "S: scause="
t_sepc:     .asciz " sepc=user+"
t_spp:      .asciz " SPP="
t_a7:       .asciz " a7="
t_a6:       .asciz " a6="
t_a0:       .asciz " a0="
t_a0q:      .asciz " a0='"
t_q:        .asciz "'"
t_mcause:   .asciz "M: mcause="
t_m_user:   .asciz " mepc=user+"
t_m_sbi:    .asciz " mepc=sbi_call+"
t_m_mcall:  .asciz " mepc=mcall+"
t_mpp:      .asciz " MPP="
t_stop:     .asciz ": not an SBI call, stop\n"
t_nl:       .asciz "\n"
```

</details>

> [!REALRUN] On a real machine
> On QEMU's virt machine the program prints six lines, one per trap, and powers off:
>
> ```text id="ladder-out"
> M: mcause=11 mepc=mcall+0 MPP=3
> S: scause=8 sepc=user+20 SPP=0 a7=64 a0=1
> M: mcause=9 mepc=sbi_call+0 MPP=1 a7=DBCN a6=2 a0='h'
> M: mcause=9 mepc=sbi_call+0 MPP=1 a7=DBCN a6=2 a0='i'
> S: scause=8 sepc=user+28 SPP=0 a7=93 a0=2
> M: mcause=9 mepc=sbi_call+0 MPP=1 a7=SRST a6=0 a0=0
> ```

The first line is M-mode's own `ecall`: cause 11, with MPP = 3 because it came from M-mode. The user's `write` arrives in S-mode with cause 8 and SPP = 0. Its `sepc` is user + 20 because the `ecall` is the sixth instruction of `user` and `la` assembles into two instructions, so five instructions of 4 bytes come before it. `a7` = 64 names `write`, and `a0` = 1 is its file descriptor. The kernel's two SBI calls then arrive in M-mode with cause 9 and MPP = 1, both from the one `ecall` in `sbi_call`, and the firmware writes the two bytes between the quotes. The user's `exit` arrives at user + 28 with `a0` = 2, the byte count that `write` returned, and the kernel's reset call powers the machine off.

**When nobody is above the kernel.** With `-bios none`, nothing runs in M-mode unless the program put it there. A kernel's `ecall` then reaches whatever `mtvec` points to, or, if M-mode has set `medeleg` bit 9, the kernel's own `stvec` handler, because a delegated trap from S-mode stays in S-mode. The views program shows both cases at its end. It makes an S-mode `ecall` with bit 9 clear, its M-mode handler then sets bit 9, and it makes one more:

```text id="views-deleg"
M: mcause                  0x9
M: mtval                   0x0
M: mstatus                 0xa_0004_0800
S: scause                  0x9
```

The first `ecall` reached M-mode with `mcause` 9 and `mtval` 0. The second never left S-mode, and the S-mode handler saw `scause` 9. Delegating bit 9 is useful mainly in a system with no firmware at all, where a stray `ecall` should reach the kernel's own handler. Under firmware the bit stays clear, so that SBI calls reach it.

<Quiz id="q6" />

## Entering S-mode from M-mode {#enter-s}

Every hart starts in M-mode, and the kernel must run in S-mode. RISC-V has no instruction that enters S-mode. M-mode instead fakes a return from a trap: `mret` goes to the mode in MPP and the address in `mepc`, and it does not check whether a trap ever happened. The hand-over takes three steps:

1. Set MPP in `mstatus` to 1 (S).
2. Put the kernel's entry address in `mepc`.
3. Execute `mret`.

`mret` also sets MIE to MPIE, MPIE to 1 and MPP to U, as [Traps II](/riscv-trap-entry-and-return#xret) described. S-mode enters U-mode for the first time in the same way, with SPP = 0, `sepc` and `sret`, although no trap from U-mode has happened yet.

Before the `mret`, firmware prepares what the kernel will need, because S-mode cannot do some of it for itself.

- **Memory through PMP.** Once a hart implements at least one PMP entry, an S-mode or U-mode access that matches no entry fails. Without an entry, the kernel's first instruction fetch raises an instruction access fault, cause 1, which goes back to M-mode (on QEMU the `mret` itself faults, as [`nopmp.S`](/riscv-privilege-levels#firmware) showed). Firmware therefore opens at least one entry, as [the PMP chapter](/riscv-pmp#open-entry) shows.
- **Delegation.** `medeleg` and `mideleg` send the kernel's traps to S-mode: system calls, page faults and the S-level interrupts. The exceptions from S-mode that the firmware must see, above all the `ecall` from S-mode, stay undelegated.
- **Interrupts and counters.** The firmware delegates the S-level interrupts, so that the kernel can enable them through `sie`. It sets `mcounteren` and, with Sstc, `menvcfg.STCE`, so that the kernel may read `time` and program `stimecmp`.
- **Translation off.** `satp` = 0 starts the kernel with physical addresses. The kernel builds its [page tables](/riscv-sv39-page-tables) and turns paging on itself.
- **What only M-mode can read.** `mhartid` is an M-mode CSR, so firmware passes the hart number in a register, by convention `a0`, with the address of the device tree in `a1`.

The ladder program does the M-mode part with a PMP entry over all of memory, one delegated exception and the three steps, and then the S-mode part, the drop to U-mode:

```asm id="enter-s"
        li   t0, 0x3fffffffffffff
        csrw pmpaddr0, t0               # PMP entry 0 covers all memory
        li   t0, 0xf
        csrw pmpcfg0, t0                # and lets S and U read, write, execute
        li   t0, 1 << 8
        csrw medeleg, t0                # delegate the ecall from U, nothing else
        csrw satp, zero                 # S starts with translation off
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S
        la   t0, kernel
        csrw mepc, t0
        mret                            # "return" to S-mode at kernel
kernel:                                 # S-mode
        la   t0, s_trap
        csrw stvec, t0
        la   t0, _stack_top - 4096
        csrw sscratch, t0               # kernel stack, 4 KiB lower
        li   t0, 1 << 8
        csrc sstatus, t0                # SPP = U
        la   t0, user
        csrw sepc, t0
        sret                            # "return" to U-mode at user
```

`csrc` with 3 shifted left by 11 clears both MPP bits, and `csrs` with 1 shifted left by 11 sets the low one, so MPP holds binary 01. The two steps are needed because a CSR instruction can set or clear bits but cannot write a field in one go without also writing the rest of `mstatus`. [The first pass over `mstatus`](/riscv-privilege-levels#mstatus) showed why setting only the low bit of MPP is not enough. In S-mode, `csrc` with 1 shifted left by 8 clears SPP, `sepc` gets the address of `user`, and the `sret` lands there in U-mode. The kernel also sets `stvec` and `sscratch` before it lets user code run, because the first `ecall` may come at once.

> [!DEEPER] Going deeper
> **Under firmware.** On a board with OpenSBI, or on QEMU without `-bios none`, the firmware does all of the M-mode work above and then enters the kernel with `mret` in S-mode: on QEMU's virt machine at 0x80200000, with the hart number in `a0` and the device-tree address in `a1`. The kernel then asks the firmware for timer interrupts (unless Sstc lets it program `stimecmp` itself), for inter-processor interrupts and for shutdown through SBI calls. [The boot chapter](/riscv-boot-sbi-and-device-trees#bios-none) follows this path. The teaching kernel xv6 runs with `-bios none` instead and does the M-mode work itself, in a short C function that ends with `mret` into the kernel's `main()` and never returns to M-mode.
>
> **Why not run the kernel in M-mode?** It could, and small embedded systems do. A separate firmware layer keeps the platform's own protection (PMP entries with the lock bit, the M-level interrupts) out of the kernel's reach, gives every kernel the same SBI interface on every board, and leaves room for a hypervisor, which needs the kernel to believe it runs in S-mode.

<Quiz id="q7" />

## scounteren: which counters user code may read {#scounteren}

RISC-V has three counters that every mode can name as CSRs: `cycle` (0xC00) counts clock cycles, `time` (0xC01) is the real-time clock, and `instret` (0xC02) counts retired instructions. Bits 9:8 of these numbers are 0, so by the number rule even U-mode may read them. Two registers decide whether it actually can. [The timer chapter](/riscv-timers-clint-and-sstc#enable-bits) introduced the first, `mcounteren`, whose bit 0 (CY), bit 1 (TM) and bit 2 (IR) let S-mode read `cycle`, `time` and `instret`. The same bits of `scounteren` let U-mode read them, but only where `mcounteren` allows it as well (Figure 5). A read that is not allowed raises an illegal-instruction exception, which lets a more privileged mode hide a counter or emulate it. Both registers are 32 bits wide, and bits 3 to 31 do the same for the 29 hardware performance counters `hpmcounter3` to `hpmcounter31`.

![A table for one counter bit. mcounteren 0, scounteren 0: S denied, U denied. mcounteren 0, scounteren 1: S denied, U denied. mcounteren 1, scounteren 0: S allowed, U denied. mcounteren 1, scounteren 1: S allowed, U allowed. Bit 0 is cycle, bit 1 time, bit 2 instret. Below: with mcounteren 2 and scounteren 0, S-mode may read time only and U-mode may read no counter; that row is drawn with a thick border.](figures/counteren.svg)

*Figure 5. Two enable bits in series. mcounteren controls S-mode, and U-mode needs both bits.*

The views program sets `mcounteren` to 2, which is TM alone, so S-mode may read `time` and nothing else. It shows both outcomes:

```text id="views-counters"
S: rdtime ok
M: mcause                  0x2
M: mtval                   0xc000_22f3
```

`rdtime` worked. `rdcycle` raised an illegal-instruction exception, cause 2, which went to M-mode because the program delegates no exceptions, and `mtval` holds the instruction: CSR number 0xC00 in bits 31:20, `rs1` = 0 in bits 19:15, the function code 2 of `csrrs` in bits 14:12, destination register 5 (`t0`) in bits 11:7, and the SYSTEM opcode 0x73 in bits 6:0. So `rdcycle t0` is `csrrs t0, cycle, x0`.

The specification lets an implementation provide `time` in hardware, as a copy of the memory-mapped `mtime`, or trap the read and let M-mode emulate it; software sees the same clock either way. Which counters to open is the kernel's policy. Linux lets user code read `time`, because its vDSO answers `clock_gettime()` by reading `time` in user mode, without a system call ([the vDSO](/system-calls#vdso)). Exact cycle and instruction counts carry more risk, because fine-grained timing is one ingredient of cache side-channel attacks, so a kernel opens `cycle` and `instret` to user code only when it has a reason.

**Problem.** The firmware sets `mcounteren` to 2, as the views program does. The kernel writes 7 to `scounteren`, and a user program reads `instret`. Does the read succeed? If not, what must change, and who can change it?

> [!SOLUTION] Show solution
>
> 1. With `scounteren` = 7, bits 0, 1 and 2 are set, so `scounteren` allows all three counters. U-mode may read a counter only when the same bit is also set in `mcounteren`.
> 2. `mcounteren` = 2 has only bit 1 (TM) set. IR, bit 2, is 0 there, so the `instret` read raises an illegal-instruction exception, cause 2. It goes to the kernel if `medeleg` bit 2 is set, and to the firmware otherwise.
> 3. The fix is to set IR in `mcounteren` too, for example by writing 7 there, which opens all three counters to S-mode and, through `scounteren`, to U-mode. Only M-mode can make that change, because `mcounteren` is an M-mode CSR. A read of `time` from U-mode works already, since TM is set in both registers.

<Quiz id="q8" />

## Exercise: firmware that delegates nothing {#exercise}

Change one line of the ladder program: M-mode writes 0 to `medeleg` instead of bit 8. Predict what the run prints, and explain why the user's `write` never reaches the kernel, although S-mode exists and `stvec` points at a handler.

> [!SOLUTION] Show solution
>
> 1. M-mode's own `ecall` is unaffected. Cause 11 is taken in M-mode whatever `medeleg` says, so the first line stays the same.
> 2. The user's `ecall` has cause 8. With `medeleg` bit 8 clear the trap is not delegated, so it goes to M-mode. Whether S-mode exists and has a handler does not matter: only `medeleg` decides. MPP records 0, the mode the trap came from, and `mepc` points at the `ecall`, user + 20.
> 3. The firmware's handler serves only cause 9 as an SBI call, so it reports the trap and stops:
>
> ```text id="nodeleg-out"
> M: mcause=11 mepc=mcall+0 MPP=3
> M: mcause=8 mepc=user+20 MPP=0: not an SBI call, stop
> ```
>
> 4. Firmware could still pass such a trap down by hand: copy `mepc`, `mcause` and `mtval` into `sepc`, `scause` and `stval`, set SPP, SPIE and SIE as a trap into S-mode would, put the address from `stvec` in `mepc`, set MPP to S and execute `mret`. Every system call would then cost two traps, which is why firmware delegates cause 8 instead and keeps this forwarding for the rare exceptions it must see first.
