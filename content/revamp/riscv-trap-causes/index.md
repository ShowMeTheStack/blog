---
title: "Traps I: Causes, Codes, Delegation and Routing"
slug: "riscv-trap-causes"
date: "2026-12-22"
updated: "2026-12-22"
description: "What a RISC-V trap is, how mcause, mepc and mtval describe it, which exception is reported when one instruction has several problems, and how delegation, the enable bits and the current mode decide which mode takes a trap or whether an interrupt waits. Two bare-metal programs on QEMU show the rules at work."
tags: [risc-v, traps, exceptions, interrupts, mcause, mepc, mtval, delegation, privileged-architecture]
series: "RISC-V"
series_order: 20
teaches: [trap-definition, trap-lifecycle, mcause-scause-codes, mepc-mtval, trap-routing, interrupt-enable-pending, exception-priority]
mentions: [exception-classes, precise-exceptions-in-5-stage, interrupts, medeleg-mideleg]
prerequisites: [riscv-privilege-levels]
merged_from: []
---

A program asks the operating system to open a file, a load touches an unmapped page, a disk finishes a transfer, and the timer decides that a process has run long enough. Each time, the hart stops what it was doing and runs other code. RISC-V calls every such transfer of control a **trap**. This chapter covers what causes traps, how three registers describe a trap to its handler (`mcause`, `mepc` and `mtval`, and the S-mode twins `scause`, `sepc` and `stval`), which exception is reported when an instruction has several problems, and which privilege mode takes a trap, or whether an interrupt must wait.

**Prerequisites:** [Privilege levels and machine mode](/riscv-privilege-levels) for M, S and U mode, `mstatus` and the delegation registers `medeleg` and `mideleg`, and [the chapter on CSRs](/riscv-csrs-fence-i-and-the-extension-landscape) for `csrr`, `csrw`, `csrs` and `csrc`.

## Exceptions and interrupts {#what-is-a-trap}

A trap is a transfer of control, made by the hardware, from the running instruction stream to a handler. RISC-V has two kinds of traps.

An **exception** is caused by the instruction the hart is executing: an illegal instruction, a load from an address with nothing behind it, a page fault, an `ecall` or an `ebreak`. Exceptions are **synchronous**. If the same program runs again on the same data, the exception happens at the same instruction.

An **interrupt** is caused by an event outside the instruction stream: the timer reaching its deadline, a device asking for attention, or another hart sending a signal. Interrupts are **asynchronous**. They can arrive between any two instructions, and the instruction they arrive before has nothing to do with them. The COA chapters introduced [exceptions as one mechanism with many causes](/exceptions-and-long-latency-pipelines#exception-classes) and [interrupts from devices](/memory-and-io-around-the-processor#interrupts); here we see how RISC-V implements them.

Textbooks often divide exceptions further. A **fault** is an exception after which the same instruction should run again once the handler has removed the cause, as with a page fault. A **trap** in the narrow sense is followed by the next instruction, as after `ecall`. An **abort** cannot be recovered from. RISC-V does not mark the difference in hardware. It reports every exception with the address of the instruction that caused it, and the handler decides whether to run that instruction again, step past it or stop the program. This series uses "trap" only in the broad sense.

RISC-V exceptions are **precise**, and the specification recommends that every trap be precise where it can be. When the handler starts, every instruction before the trapping one has completed, and no instruction after it has changed a register or memory; an interrupt is also taken between two instructions. When a device reports an error too late to tie it to one instruction, the platform reports it as a bus-error interrupt. Precision makes a restart possible: after the handler maps the missing page, the faulting load simply runs again. How hardware keeps traps precise is covered in [precise exceptions in the five-stage pipeline](/exceptions-and-long-latency-pipelines#five-stage-precise) and, for out-of-order cores, in [precise and imprecise exceptions](/superscalar-operation#exceptions).

Interrupts come from three kinds of sources, and each kind exists once for M-mode and once for S-mode, which gives six standard interrupts:

- A **software interrupt** is raised by writing a register, usually by another hart that wants this hart's attention (an inter-processor interrupt).
- A **timer interrupt** is raised when a time counter reaches a compare value, as [the timer chapter](/riscv-timers-clint-and-sstc#clint) shows.
- An **external interrupt** comes from a device such as a UART or a disk, through the platform's interrupt controller, the subject of [the PLIC chapter](/riscv-plic).

<Quiz id="q1" />

## The life of a trap {#lifecycle}

Every trap, exception or interrupt, goes through the same six steps (Figure 1).

1. **Detect.** An instruction cannot complete, or an interrupt is pending and allowed to be taken.
2. **Choose the mode.** The hardware decides whether M-mode or S-mode handles the trap. For an interrupt it may also decide that the trap cannot be taken yet. The rules are in [the section on delegation](#delegation) and [the section on enable bits](#pending-and-enabled).
3. **Record.** In the chosen mode x, the hardware writes the address of the instruction that trapped or was interrupted into `xepc`, a code for the cause into `xcause`, and an extra clue, such as the faulting address, into `xtval`. It also saves the old interrupt state in [the status register](/riscv-trap-entry-and-return#entry-stack): the bit xPIE takes the value of the interrupt-enable bit xIE, xIE becomes 0, and xPP records the mode the hart was in.
4. **Jump.** The hart switches to mode x and sets the pc to the handler address held in `xtvec`.
5. **Handle.** The handler, which is ordinary software, saves registers, reads `xcause` and does the work.
6. **Return.** The handler executes `mret` or `sret`, which sets the pc from `xepc` and the mode from xPP.

![Six boxes from top to bottom, joined by arrows. 1 Detect: an instruction cannot complete, or an interrupt is pending and enabled. 2 Choose the mode: M or S, decided by the delegation registers and the enable bits. 3 Record: xepc gets the pc, xcause the code, xtval the clue; xPIE gets xIE, xIE becomes 0, xPP gets the old mode. 4 Jump: the mode becomes x and the pc becomes xtvec. A bracket beside steps 2 to 4 says they are one step, done by the hart. 5 Handle, in software: save registers, read xcause, do the work, maybe fix xepc. 6 Return: mret or sret sets the pc from xepc and the mode from xPP.](figures/trap-lifecycle.svg)

*Figure 1. The six steps of every trap. Steps 2 to 4 are a single step of the hart.*

No instruction runs between steps 2 and 4, so no code ever sees a half-recorded trap. Clearing xIE means the handler starts with its own mode's interrupts off, so a second interrupt cannot overwrite `xepc` before it is saved. [Traps II](/riscv-trap-entry-and-return) covers the status bits and the return; this chapter covers steps 1 to 3.

Here is the sequence with friendly numbers. A program in U-mode executes an illegal instruction at address 1000, and M-mode has handed illegal-instruction exceptions to S-mode. The hart writes 1000 into `sepc`, 2 (the code for an illegal instruction) into `scause` and the instruction's bits into `stval`. It copies SIE into SPIE, clears SIE, sets SPP to 0 to record U-mode, switches to S-mode and jumps to the address in `stvec`. `mepc`, `mcause`, `mtval`, MPIE and MPP keep their old values: a trap writes only the registers of the mode that takes it.

The registers come in pairs:

| Purpose | M-mode | S-mode |
|---|---|---|
| where the trap happened | `mepc` | `sepc` |
| why it happened | `mcause` | `scause` |
| the extra clue | `mtval` | `stval` |
| the handler's address | `mtvec` | `stvec` |
| enable, saved enable, saved mode | MIE, MPIE, MPP | SIE, SPIE, SPP |
| return instruction | `mret` | `sret` |

The two sets behave alike, so the rest of this chapter writes `mcause`, `mepc` and `mtval` and means either set.

## mcause: one bit and a code {#cause-codes}

`mcause` is 64 bits wide on RV64 (Figure 2). Bit 63, the Interrupt bit, is 1 for an interrupt and 0 for an exception. The remaining bits hold the exception code. On RV32 the Interrupt bit is bit 31.

![Top: mcause, also scause, is 64 bits. Bit 63 is the Interrupt bit and bits 62 to 0 hold the exception code. Two example values: an illegal instruction has Interrupt 0 and code 2; a supervisor timer interrupt has Interrupt 1 and code 5. Bottom: the six standard interrupt codes as a grid, code equals 4 times kind plus level. Rows software (kind 0), timer (kind 1), external (kind 2); columns S level (1) and M level (3). Software: 1 and 3. Timer: 5 and 7. External: 9 and 11. Bit i of mip and mie belongs to interrupt code i.](figures/mcause-layout.svg)

*Figure 2. The layout of `mcause` and the codes of the six standard interrupts.*

The privileged specification defines these exception codes:

| Code | Exception | A typical cause |
|---|---|---|
| 0 | instruction address misaligned | a jump to an address that is not a multiple of 4, without the C extension |
| 1 | instruction access fault | a fetch from no memory, or one PMP forbids |
| 2 | illegal instruction | an unknown encoding, or an instruction or CSR the mode may not use |
| 3 | breakpoint | `ebreak`, or a debug trigger |
| 4 | load address misaligned | a misaligned load or `lr` the hart does not complete |
| 5 | load access fault | a load from no memory, or one PMP forbids |
| 6 | store/AMO address misaligned | the same for a store, `sc` or AMO |
| 7 | store/AMO access fault | the same for a store, `sc` or AMO |
| 8 | environment call from U-mode | `ecall` in a user program: a system call |
| 9 | environment call from S-mode | `ecall` in a kernel: a call to firmware |
| 10 | environment call from VS-mode | [Part V](/h-extension-modes-and-csrs) |
| 11 | environment call from M-mode | `ecall` in M-mode |
| 12 | instruction page fault | a fetch the page table refuses |
| 13 | load page fault | a load the page table refuses |
| 14 | reserved | |
| 15 | store/AMO page fault | a store the page table refuses |
| 16 | double trap | a trap into S-mode while its handler is still saving the last one (Ssdbltrp); taken in M-mode |
| 17 | reserved | |
| 18 | software check | a broken control-flow rule, such as a bad return address |
| 19 | hardware error | corrupted data that could not be corrected |
| 20 | instruction guest-page fault | [Part V](/guest-page-faults-and-hlv) |
| 21 | load guest-page fault | [Part V](/guest-page-faults-and-hlv) |
| 22 | virtual instruction | [Part V](/hypervisor-sbi-and-virtual-instructions) |
| 23 | store/AMO guest-page fault | [Part V](/guest-page-faults-and-hlv) |

Codes 10 and 20 to 23 belong to the hypervisor extension of Part V and are reserved without it. Codes 24 to 31 and 48 to 63 are left for custom extensions, and the rest are reserved. Loads and `lr` report load exceptions; stores, `sc` and atomic memory operations (AMOs) report store/AMO exceptions.

Access faults and page faults are easy to confuse. A page fault comes from address translation, so it needs paging: the page table refused the access. An access fault comes from the physical address: nothing answers there, or [physical memory protection](/riscv-pmp#why-pmp) forbids the access. It can happen in any mode, with paging on or off. [The chapter on page faults](/riscv-satp-tlb-and-page-faults#page-faults) takes the page-fault codes apart.

The three `ecall` codes record the mode the call came from, so one instruction serves as a system call (code 8) and as a call from the kernel to firmware (code 9). There is no separate code for a privileged instruction: `sret` in U-mode, or a read of `mstatus` in S-mode, is an illegal instruction, code 2.

The interrupt codes are these:

| Code | Interrupt | Short name |
|---|---|---|
| 1 | supervisor software | SSI |
| 3 | machine software | MSI |
| 5 | supervisor timer | STI |
| 7 | machine timer | MTI |
| 9 | supervisor external | SEI |
| 11 | machine external | MEI |
| 13 | local counter overflow (Sscofpmf extension) | LCOFI |
| 2, 6, 10 | virtual supervisor software, timer, external | [Part V](/virtual-interrupts-and-guest-timers) |
| 12 | supervisor guest external | [Part V](/virtual-interrupts-and-guest-timers) |

The six standard codes follow a pattern: each is 4 times the kind (software 0, timer 1, external 2) plus the level (1 for S, 3 for M). Level 2 holds the virtual-supervisor interrupts (codes 2, 6 and 10). Codes 0, 4, 8, 14 and 15 are reserved, and codes 16 and up are left to the platform. The same numbers index the bits of the interrupt registers `mip` and `mie`: interrupt 7 owns bit 7 of both.

A handler first tests bit 63. Because that is the sign bit, one `bltz` does it, as [the handler below](#bare-metal-run) shows. To recognise a particular interrupt, it compares the whole register, Interrupt bit included. A supervisor timer interrupt leaves $2^{63} + 5$ in `scause`. Comparing `scause` with 5 alone would match a load access fault.

<Quiz id="q2" />

## mepc: where the trap happened {#mepc}

`mepc` tells the handler where the trap happened, and `mret` returns there. For an exception it holds the address of the instruction that caused it (Figure 3, top). That is where a fault should return, so the repaired instruction runs again.

For `ecall` it is the wrong place: returning there would make the same call again, forever. The handler therefore adds 4, the length of `ecall`, before it returns (Figure 3, middle). `ecall` has no compressed 2-byte form, so 4 is always the right step for it. `ebreak` does have one, `c.ebreak`, so a debugger that steps past a breakpoint must look at the instruction to know whether to add 2 or 4.

For an interrupt, `mepc` holds the address of the first instruction that has not run. In Figure 3, bottom, the interrupt arrives after the instruction at 1000 has completed. `mepc` is 1004, and the return runs the instruction at 1004 as if nothing had happened. An interrupt handler leaves `mepc` alone.

![Three lanes, each with instructions at 1000, 1004 and 1008. A fault at 1004: the trap leaves mepc = 1004 and the return runs 1004 again, so 1004 has a thick green outline. An ecall at 1004: mepc = 1004 and the handler adds 4, so the return goes to 1008, outlined in green. An interrupt after 1000, drawn as a red line between 1000 and 1004: mepc = 1004, the first instruction not run, outlined in green.](figures/mepc-timeline.svg)

*Figure 3. What `mepc` holds after a fault, an `ecall` and an interrupt. The green box is where the return goes.*

One exception points somewhere surprising. A taken branch or jump to a misaligned target raises instruction address misaligned on the jump itself: `mepc` holds the jump's address and `mtval` the bad target, which is never fetched.

The hardware writes `mepc` only on a trap into M-mode, and `sepc` only on a trap into S-mode; software may write either, which is how a handler moves the return point. Instructions start at even addresses, so bit 0 of `mepc` is always 0, and without the C extension bit 1 is 0 as well.

<Quiz id="q3" />

## mtval: the extra clue {#mtval}

The cause says what went wrong. `mtval`, the trap value register, says where, or with what. The privileged specification fixes what it holds when the hart writes a nonzero value:

| Cause | `mtval` holds |
|---|---|
| breakpoint, address misaligned, access fault, page fault | the faulting virtual address |
| illegal instruction | the bits of the instruction, right-justified |
| software check | a small code: 2 for a landing-pad fault, 3 for a shadow-stack fault |
| hardware error | the virtual address that was accessed |
| `ecall`, interrupts and every other cause | 0 |

The platform decides which causes must fill in `mtval` and which may write 0, and a hart may even make `mtval` read-only zero, so a handler that relies on the clue has to know its hardware. QEMU fills in every clue that [the run below](#bare-metal-run) tries. For an illegal instruction a 0 is ambiguous: the hart may not report the bits, or the instruction really was all zeros. A load from `mepc` tells the two apart.

The address matters because the instruction does not keep it. A load such as `ld a0, 8(a1)` computes its address from a register that the handler may already have changed, while `mtval` holds the address as it was at the trap. For a page fault it says which page to map. For an illegal instruction, the bits let firmware emulate an instruction the hardware lacks without reading memory.

Two finer rules complete the picture. If a misaligned access spans two pages and only the second part fails, `mtval` holds the address of the part that failed. With paging on, `mtval` holds the virtual address even for an access fault, which comes from the physical address.

Misaligned accesses show how much the architecture leaves to the implementation. A hart may complete a misaligned load in hardware, raise an address-misaligned exception with the address in `mtval`, or raise an access fault instead. A misaligned `lr` or `sc` always traps, with one of the same two causes. QEMU, [below](#bare-metal-run), completes a misaligned `ld` but traps on a misaligned `lr.w`.

> [!DEEPER] Going deeper
> **One instruction, two addresses.** With the C extension, a 4-byte instruction can start 2 bytes before the end of a page. If the second page is not mapped, the fetch fails with an instruction page fault in which `mepc` holds the start of the instruction and `mtval` the address of the part that failed, on the next page. A handler that mapped only the page at `mepc` would fix nothing and fault again.

<Quiz id="q4" />

## Which exception wins {#priority}

An instruction can have more than one reason to trap. A load may be misaligned and aimed at an address where nothing answers; a jump target may be misaligned and its page unmapped. The hart reports exactly one cause in `mcause`, chosen by a fixed priority. The order follows the life of an instruction: problems with fetching it come first, then problems with the instruction itself, then problems with its data access. From highest to lowest:

1. an instruction address breakpoint, a debug trigger on the fetch address (code 3);
2. a page fault or access fault while translating the fetch address, whichever the walk meets first (codes 12 and 1);
3. an instruction access fault on the physical fetch address (code 1);
4. illegal instruction (2), instruction address misaligned (0), environment call (8, 9, 11), environment break (3) and a data address breakpoint (3), in that order;
5. optionally here: load or store/AMO address misaligned (4, 6);
6. a page fault or access fault while translating the data address (13, 15, 5, 7);
7. a load or store/AMO access fault on the physical data address (5, 7);
8. load or store/AMO address misaligned (4, 6), if it was not reported at step 5.

Three points come up often. Instruction address misaligned sits below the fetch faults because it belongs to the jump that computed the bad target, and the jump itself was fetched without trouble. An illegal instruction outranks every data problem, since a hart that cannot decode an instruction does not know what it would access. And data address misaligned appears twice because the implementation chooses. Hardware that never handles misaligned accesses can report it at once, without translating the address; hardware that handles some must translate and check first, and then a page fault or access fault is the better report. A handler that emulates misaligned accesses byte by byte must therefore be ready for a page fault on any byte.

The run in the next section gives an `lr.w` both problems at once: a misaligned address with nothing behind it.

<Quiz id="q5" />

## Seven traps on a bare machine {#bare-metal-run}

The program below runs on QEMU's `virt` machine with [no firmware](/riscv-assembly-to-executable#virt-map), so it starts in M-mode at 0x80000000 and every trap comes back to M-mode. It points `mtvec` at its handler, writes all ones into `medeleg` and `mideleg` and prints what they kept. Then it runs eight experiments, printing each instruction's address just before it runs:

1. an `ecall` (code 11 in M-mode), an `ebreak`, and `unimp`, an instruction that is guaranteed to be illegal (a write to the read-only `cycle` counter);
2. a load from 0x200000, where the `virt` board has neither memory nor a device;
3. an 8-byte `ld` from 1 byte past an aligned address, an `lr.w` from 2 bytes past one, and an `lr.w` from 0x200002, which is misaligned and has nothing behind it;
4. a timer interrupt. The program sets the timer to fire almost at once and enables it in `mie`, but leaves `mstatus.MIE` at 0. It waits until the pending bit appears in `mip`, prints `mip`, and only then sets MIE.

The handler prints `mcause`, `mepc` and `mtval`. For an exception it adds 4 to `mepc`, so the program continues after the trapping instruction; for the interrupt it disables the timer in `mie` and returns to `mepc` unchanged.

```asm id="traps-handler"
handler:                                # every trap lands here, in M-mode
        csrr s2, mcause
        csrr s3, mepc
        csrr s4, mtval
        la   a0, m_mcause
        mv   a1, s2
        call show
        la   a0, m_mepc
        mv   a1, s3
        call show
        la   a0, m_mtval
        mv   a1, s4
        call show
        bltz s2, 1f                     # bit 63 set: an interrupt
        addi s3, s3, 4                  # an exception: skip the instruction
        csrw mepc, s3
        mret
1:      li   t0, 1 << 7
        csrc mie, t0                    # no more timer interrupts
        mret
```

<details><summary>Full program</summary>

```asm id="traps-full"
# Seven traps in M-mode on QEMU's virt machine, and one misaligned
# load that does not trap, with what mcause, mepc and mtval say
# about each. Every trap comes back to M-mode.
        .equ UART,     0x10000000
        .equ MTIME,    0x200bff8
        .equ MTIMECMP, 0x2004000

        .option norvc                   # 4-byte instructions only
        .section .text.init
        .globl _start
_start:
        la   sp, _stack_top
        la   t0, handler
        csrw mtvec, t0
        li   t0, -1
        csrw medeleg, t0                # write all ones: which bits stay?
        csrw mideleg, t0
        la   a0, m_medeleg
        csrr a1, medeleg
        call show
        la   a0, m_mideleg
        csrr a1, mideleg
        call show

        la   a0, m_ecall
        la   a1, 1f
        call show
1:      ecall                           # cause 11: ecall from M-mode

        la   a0, m_ebreak
        la   a1, 1f
        call show
1:      ebreak                          # cause 3: breakpoint

        la   a0, m_unimp
        la   a1, 1f
        call show
1:      unimp                           # cause 2: illegal instruction

        li   s0, 0x200000               # no memory and no device here
        la   a0, m_load
        la   a1, 1f
        call show
1:      ld   t1, 0(s0)                  # cause 5: load access fault

        la   s0, buf
        addi s0, s0, 1
        la   a0, m_ldmis
        la   a1, 1f
        call show
1:      ld   t1, 0(s0)                  # misaligned: does it trap?
        la   a0, m_done
        mv   a1, t1
        call show

        la   s0, buf
        addi s0, s0, 2
        la   a0, m_lr
        la   a1, 1f
        call show
1:      lr.w t1, (s0)                   # cause 4: load address misaligned

        li   s0, 0x200002               # misaligned, and nothing there
        la   a0, m_both
        la   a1, 1f
        call show
1:      lr.w t1, (s0)                   # two problems: which one wins?

        li   t0, MTIME                  # a timer interrupt, made pending
        ld   t1, 0(t0)
        addi t1, t1, 100
        li   t0, MTIMECMP
        sd   t1, 0(t0)
        li   t0, 1 << 7
        csrs mie, t0                    # MTIE = 1, but mstatus.MIE = 0
2:      csrr t0, mip
        andi t0, t0, 1 << 7
        beqz t0, 2b                     # wait until MTIP is pending
        la   a0, m_mip
        csrr a1, mip
        call show
        la   a0, m_timer
        la   a1, 1f
        call show
        csrsi mstatus, 8                # MIE = 1: the trap comes now
1:      nop
        la   a0, m_back
        li   a1, 0
        call show
        j    pass

handler:                                # every trap lands here, in M-mode
        csrr s2, mcause
        csrr s3, mepc
        csrr s4, mtval
        la   a0, m_mcause
        mv   a1, s2
        call show
        la   a0, m_mepc
        mv   a1, s3
        call show
        la   a0, m_mtval
        mv   a1, s4
        call show
        bltz s2, 1f                     # bit 63 set: an interrupt
        addi s3, s3, 4                  # an exception: skip the instruction
        csrw mepc, s3
        mret
1:      li   t0, 1 << 7
        csrc mie, t0                    # no more timer interrupts
        mret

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
m_medeleg: .asciz "medeleg      "
m_mideleg: .asciz "mideleg      "
m_ecall:   .asciz "ecall    at  "
m_ebreak:  .asciz "ebreak   at  "
m_unimp:   .asciz "unimp    at  "
m_load:    .asciz "ld 2 MB  at  "
m_ldmis:   .asciz "ld +1    at  "
m_done:    .asciz "  no trap, t1 "
m_lr:      .asciz "lr.w +2  at  "
m_both:    .asciz "lr.w 2MB+2 at "
m_mip:     .asciz "mip          "
m_timer:   .asciz "MIE=1    at  "
m_back:    .asciz "back in main "
m_mcause:  .asciz "  mcause     "
m_mepc:    .asciz "  mepc       "
m_mtval:   .asciz "  mtval      "
        .balign 8
buf:    .byte 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
```

</details>

The handler uses only registers that the main program does not need across a trap, which is why it can skip saving them. A real handler saves every register it touches, as [Traps II](/riscv-trap-entry-and-return#context-save) shows.

> [!REALRUN] On a real machine
> Assembled with the RISC-V GNU toolchain and run under QEMU's `virt` machine with `-bios none`, the program prints:
>
> ```text id="traps-out"
> medeleg      0xf4bfff
> mideleg      0x3666
> ecall    at  0x80000054
>   mcause     0xb
>   mepc       0x80000054
>   mtval      0x0
> ebreak   at  0x8000006c
>   mcause     0x3
>   mepc       0x8000006c
>   mtval      0x8000006c
> unimp    at  0x80000084
>   mcause     0x2
>   mepc       0x80000084
>   mtval      0xc0001073
> ld 2 MB  at  0x800000a0
>   mcause     0x5
>   mepc       0x800000a0
>   mtval      0x200000
> ld +1    at  0x800000c4
>   no trap, t1 0x908070605040302
> lr.w +2  at  0x800000f8
>   mcause     0x4
>   mepc       0x800000f8
>   mtval      0x8000036a
> lr.w 2MB+2 at 0x80000118
>   mcause     0x4
>   mepc       0x80000118
>   mtval      0x200002
> mip          0x80
> MIE=1    at  0x80000170
>   mcause     0x8000000000000007
>   mepc       0x80000170
>   mtval      0x0
> back in main 0x0
> ```
>
> - Every exception's `mepc` equals the address printed just before it.
> - `ecall` gives 0xb although bit 11 of `medeleg` reads as 1: a trap in M-mode stays in M-mode.
> - `ebreak` leaves its own address in `mtval`, `unimp` its encoding 0xc0001073, the load from 0x200000 that address.
> - The `ld` did not trap: `t1` holds the bytes 2 to 9 of the buffer, byte 2 lowest. Both `lr.w` reported code 4.
> - `mip` read 0x80, MTIP pending, and the interrupt came only after the `csrsi`, with `mepc` at the `nop`.

Seven of the eight experiments trapped, each with the code, `mepc` and `mtval` that the last three sections predict. Three results are QEMU's choices among those the specification allows. It fills in `mtval` for every exception that has a clue to give. It completes a misaligned `ld` but traps on a misaligned `lr.w`. And for the `lr.w` from 0x200002 it reported load address misaligned, code 4, with 0x200002 in `mtval`: it checks alignment before it looks for memory, while a hart that checked the address first would report a load access fault, code 5. The timer showed an interrupt that was pending and enabled in `mie` but held back by MIE = 0 in M-mode until the `csrsi` set it; `mepc` then pointed at the `nop`, the first instruction that had not run. The two delegation registers kept different bits, which the next section explains.

## Who takes a trap: delegation {#delegation}

By default every trap goes to M-mode. M-mode can hand traps to S-mode with the registers from [the chapter on privilege levels](/riscv-privilege-levels#delegation): bit n of `medeleg` delegates the exception with code n, and bit n of `mideleg` the interrupt with code n. A kernel wants its system calls, page faults and timer to come straight to S-mode without a detour through firmware.

For an exception with code n, raised while the hart runs in mode P, the rule has two parts (Figure 4).

1. If P is M, M-mode takes the trap. A trap never moves to a less privileged mode than the one the hart is running in.
2. If P is S or U, S-mode takes the trap when bit n of `medeleg` is 1, and M-mode takes it when the bit is 0.

U-mode never takes a trap, which is what lets the kernel stop a faulty program. Traps may stay at the same level: with bit 2 set, an illegal instruction in S-mode is taken by S-mode itself.

![A flowchart. An exception with code n while the hart runs in mode P. Decision: P equals M? Yes: M-mode handles it. No, P is S or U: decision: medeleg bit n equals 1? Yes: S-mode handles it, with sepc, scause, stval and stvec. No: M-mode handles it, with mepc, mcause, mtval and mtvec. A note below: no enable bit, an exception is always taken.](figures/exception-routing.svg)

*Figure 4. Where an exception goes. Only the mode that raised it and one bit of `medeleg` matter.*

**Which bits exist.** A hart need not let every trap be delegated. The specification's way to find out is the one the program above used: write ones to every bit and read back which stayed. `medeleg` read back as 0xf4bfff: bits 0 to 13 and 15, every standard exception except reserved code 14, plus bits 18 and 20 to 23 for QEMU's software-check and hypervisor extensions. Bit 16 stayed 0, since a double trap reports a failure of S-mode's own trap handling and may not be delegated. Bit 11 stayed 1, although the specification makes it read-only zero; on QEMU the stray bit changes nothing because of rule 1. Bit 9 can be set, but then a kernel would receive its own calls to firmware, so firmware leaves it clear.

`mideleg` read back as 0x3666, bits 1, 2, 5, 6, 9, 10, 12 and 13: the S-level interrupts 1, 5 and 9, the counter-overflow interrupt 13, and the hypervisor bits 2, 6, 10 and 12, which are read-only one on a hart with that extension and guest external interrupts. The M-level bits 3, 7 and 11 stayed 0. The specification lets a platform make them delegatable, but most platforms, QEMU among them, keep M-level interrupts in M-mode.

The second program checks the rule from all three modes. M-mode sets `medeleg` to bit 8 only and `mideleg` to bit 1 only, opens a [PMP](/riscv-pmp#open-entry) entry so that S-mode and U-mode may reach memory, and enables the supervisor software interrupt in `mie` while SIE stays 0. S-mode makes an `ecall`; U-mode makes an `ecall`, runs an illegal instruction and a `nop`. Each handler prints which mode took the trap, the cause, the mode it came from (MPP or SPP) and the label at the saved pc. On the illegal instruction the M-mode handler also sets SSIP in `mip`, making interrupt 1 pending.

```asm id="route-main"
        li   t0, 1 << 8
        csrw medeleg, t0                # only code 8 goes to S
        li   t0, 1 << 1
        csrw mideleg, t0                # only interrupt 1 goes to S
        csrw mie, t0                    # and it is enabled; SIE stays 0
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S
        la   t0, s_ecall
        csrw mepc, t0
        mret                            # drop to S-mode at s_ecall

s_ecall: ecall                          # S-mode: code 9, not delegated
        la   t0, u_ecall
        csrw sepc, t0
        li   t0, 1 << 8
        csrc sstatus, t0                # SPP = U
        sret                            # drop to U-mode at u_ecall
u_ecall: ecall                          # U-mode: code 8, delegated
u_unimp: unimp                          # U-mode: code 2, not delegated
u_nop:  nop
        j    pass
```

<details><summary>Full program</summary>

```asm id="route-full"
# Where traps go. medeleg sends only the ecall from U-mode to S-mode,
# and mideleg only the supervisor software interrupt. Each trap is
# reported by the mode that takes it.
        .equ UART, 0x10000000

        .option norvc                   # 4-byte instructions only
        .section .text.init
        .globl _start
_start:                                 # M-mode, after reset
        la   sp, _stack_top
        li   t0, -1
        csrw pmpaddr0, t0               # PMP: S and U may use all memory
        li   t0, 0x1f
        csrw pmpcfg0, t0
        la   t0, mtrap
        csrw mtvec, t0
        la   t0, strap
        csrw stvec, t0
        li   t0, 1 << 8
        csrw medeleg, t0                # only code 8 goes to S
        li   t0, 1 << 1
        csrw mideleg, t0                # only interrupt 1 goes to S
        csrw mie, t0                    # and it is enabled; SIE stays 0
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S
        la   t0, s_ecall
        csrw mepc, t0
        mret                            # drop to S-mode at s_ecall

s_ecall: ecall                          # S-mode: code 9, not delegated
        la   t0, u_ecall
        csrw sepc, t0
        li   t0, 1 << 8
        csrc sstatus, t0                # SPP = U
        sret                            # drop to U-mode at u_ecall
u_ecall: ecall                          # U-mode: code 8, delegated
u_unimp: unimp                          # U-mode: code 2, not delegated
u_nop:  nop
        j    pass

mtrap:                                  # every trap into M-mode
        csrr s0, mcause
        csrr s1, mepc
        csrr s2, mstatus
        la   a0, t_mtook
        call puts
        mv   a0, s0
        srli a1, s2, 11
        andi a1, a1, 3                  # MPP: the mode it came from
        mv   a2, s1
        call report
        addi s1, s1, 4                  # only exceptions come here
        csrw mepc, s1
        li   t0, 2
        bne  s0, t0, 1f
        csrsi mip, 2                    # SSIP = 1: interrupt 1 pending
        la   a0, t_ssip
        call puts
1:      mret

strap:                                  # every trap into S-mode
        csrr s0, scause
        csrr s1, sepc
        csrr s2, sstatus
        la   a0, t_stook
        call puts
        mv   a0, s0
        srli a1, s2, 8
        andi a1, a1, 1                  # SPP: the mode it came from
        mv   a2, s1
        call report
        bltz s0, 1f
        addi s1, s1, 4                  # an exception: step past it
        csrw sepc, s1
        sret
1:      csrci sip, 2                    # an interrupt: clear SSIP
        sret

report:                                 # a0 = cause, a1 = mode, a2 = epc
        addi sp, sp, -32
        sd   ra, 0(sp)
        sd   s3, 8(sp)
        sd   s4, 16(sp)
        sd   s5, 24(sp)
        mv   s3, a0
        mv   s4, a1
        mv   s5, a2
        la   a0, t_exc
        bgez s3, 1f
        la   a0, t_int
1:      call puts                       # "exception " or "interrupt "
        slli a0, s3, 1
        srli a0, a0, 1                  # the code, bit 63 removed
        call dec
        la   a0, t_from
        call puts
        la   a0, t_modes
        slli t0, s4, 1
        add  a0, a0, t0
        call puts                       # U, S or M
        la   a0, t_at
        call puts
        la   t0, names                  # the label at the saved pc
2:      ld   t1, 0(t0)
        ld   a0, 8(t0)
        addi t0, t0, 16
        beqz t1, 3f
        bne  t1, s5, 2b
3:      call puts
        la   a0, t_nl
        call puts
        ld   ra, 0(sp)
        ld   s3, 8(sp)
        ld   s4, 16(sp)
        ld   s5, 24(sp)
        addi sp, sp, 32
        ret

puts:   li   t0, UART                   # print the string at a0
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

dec:    li   t0, UART                   # print a0 (0 to 99) in decimal
        li   t1, 10
        blt  a0, t1, 1f
        divu t2, a0, t1
        remu a0, a0, t1
        addi t2, t2, '0'
        sb   t2, 0(t0)
1:      addi a0, a0, '0'
        sb   a0, 0(t0)
        ret

        .include "exit.S"

        .section .rodata
t_mtook:   .asciz "M-mode took "
t_stook:   .asciz "S-mode took "
t_exc:     .asciz "exception "
t_int:     .asciz "interrupt "
t_from:    .asciz " from "
t_at:      .asciz " at "
t_nl:      .asciz "\n"
t_ssip:    .asciz "M-mode sets SSIP and returns\n"
t_modes:   .asciz "U"
           .asciz "S"
           .asciz "?"
           .asciz "M"
n_s_ecall: .asciz "s_ecall"
n_u_ecall: .asciz "u_ecall"
n_u_unimp: .asciz "u_unimp"
n_u_nop:   .asciz "u_nop"
n_other:   .asciz "?"
        .balign 8
names:  .dword s_ecall, n_s_ecall
        .dword u_ecall, n_u_ecall
        .dword u_unimp, n_u_unimp
        .dword u_nop, n_u_nop
        .dword 0, n_other
```

</details>

```text id="route-out"
M-mode took exception 9 from S at s_ecall
S-mode took exception 8 from U at u_ecall
M-mode took exception 2 from U at u_unimp
M-mode sets SSIP and returns
S-mode took interrupt 1 from U at u_nop
```

The `ecall` from S-mode went to M-mode (bit 9 clear) and the one from U-mode to S-mode (bit 8 set). The illegal instruction in U-mode skipped S-mode and went to M-mode, because bit 2 is clear: delegation is decided per cause. The last two lines belong to [the next section](#pending-and-enabled).

**Problem.** A machine has `medeleg` = 0xb1ff, which delegates codes 0 to 8, 12, 13 and 15. Which mode takes each trap?

1. An illegal instruction in a user program.
2. An illegal instruction in the S-mode kernel.
3. An illegal instruction in M-mode code.
4. A load page fault in the kernel.
5. An `ecall` in a user program.
6. An `ecall` in the kernel.

> [!SOLUTION] Show solution
>
> 1. U-mode is below M, and bit 2 of `medeleg` is 1, so S-mode takes it, with `scause` 2 and SPP recording U-mode.
> 2. The kernel runs in S-mode and bit 2 is set, so S-mode takes it: the kernel traps into itself. SPP is 1, which is how the handler knows the fault happened in the kernel.
> 3. A trap in M-mode stays in M-mode, whatever `medeleg` says.
> 4. Bit 13 is set and the kernel runs in S-mode, so S-mode takes it.
> 5. Bit 8 is set, so S-mode takes it: a system call.
> 6. Bit 9 is clear, so M-mode takes it with `mcause` 9: a call to firmware.

<Quiz id="q6" />

<Quiz id="q7" />

## Pending, enabled and the current mode {#pending-and-enabled}

An exception cannot be masked: its instruction cannot complete, so the hart cannot continue except through a handler, and there is no enable bit for exceptions. An interrupt is not tied to an instruction, so it can wait, and three conditions decide whether it does.

The first two are per-interrupt bits in two registers with the same layout, indexed by the interrupt code:

- `mip`, interrupt pending: bit i is 1 while interrupt i is requested. Usually the source sets and clears it: the machine timer's bit stays set until software writes a new compare value, an external interrupt's until the handler claims it at the interrupt controller. M-mode can write a few bits, such as SSIP and STIP, to raise S-level interrupts.
- `mie`, interrupt enable: bit i is 1 if software wants interrupt i at all. In the first program, MTIE is bit 7 of `mie`.

The third condition is the global enable of the target mode, and it depends on the mode the hart is running in. First, `mideleg` decides the target mode x: S if bit i is 1, M otherwise. Then the hart compares its current mode with x (Figure 5):

- **Below x**, the interrupt is taken, whatever xIE says. A user program cannot block the kernel's interrupts, since otherwise a program stuck in a loop could never be preempted. In the same way, an M-level interrupt arriving while the hart runs in S-mode or U-mode is taken even with MIE = 0.
- **Equal to x**, the interrupt is taken only if xIE is 1. This is the switch a handler or a kernel uses to protect a critical section from its own interrupts.
- **Above x**, the interrupt waits. A delegated interrupt is masked while the hart runs in M-mode, whatever SIE says; it stays pending until the hart returns to S-mode or U-mode.

![Three steps. 1, pending and enabled: mip bit i equals 1 and mie bit i equals 1. 2, the target mode x: x is S if mideleg bit i is 1, else M. 3, the hart now runs in a mode that is below x: taken now, xIE does not matter; equal to x: taken if xIE is 1, else waits; above x: waits, the interrupt stays pending. Examples with x equal to S, a delegated timer interrupt: U-mode running, taken at once; S-mode running with SIE equal to 1, taken; S-mode running with SIE equal to 0, waits; M-mode running, waits until it leaves M.](figures/interrupt-routing.svg)

*Figure 5. The three conditions on an interrupt. MIE holds back M-level interrupts only while the hart is in M-mode, and SIE holds back S-level interrupts only while it is in S-mode.*

Both programs showed these cases. In the first, the timer interrupt waited in M-mode, its target, until MIE was set. In the second, the M-mode handler made interrupt 1 pending while running above its target S, and the interrupt waited while the handler printed its last line. The moment `mret` returned to U-mode, below S, the interrupt was taken, although SIE was 0 throughout, with `sepc` at `u_nop`, the first instruction that had not run.

The rule has a mirror image that surprises people. If bit i of `mideleg` is clear, interrupt i targets M-mode even when it is an S-level interrupt: an undelegated supervisor timer interrupt is taken into M-mode from S-mode or U-mode at once, and from M-mode when MIE is 1.

S-mode sees these bits through two restricted views, `sie` and `sip`, which show only the delegated bits; [the supervisor-mode chapter](/riscv-supervisor-mode#sie-sip) covers them. The second program's S-mode handler cleared SSIP through `sip`.

When several interrupts are pending and enabled, the hart takes one and leaves the others pending. Interrupts for M-mode go first, and the fixed order is MEI, MSI, MTI, SEI, SSI, STI, LCOFI, highest first. External interrupts lead because devices often need a quick answer; software interrupts beat the timer because they carry messages between harts, while the timer usually only slices time. The rest are taken after the handler returns, or earlier if it sets its xIE again.

The hart evaluates these conditions within a bounded time after an interrupt becomes pending, and immediately after an `mret`, an `sret` or a write to `mip`, `mie`, `mstatus` or `mideleg`. That is why the traps came right after the `csrsi` and right after the `mret`.

**Problem.** A machine has `mideleg` = 0x222, which delegates interrupts 1, 5 and 9, and `mie` enables all six standard interrupts. What happens in each case?

1. The hart runs a user program with SIE = 0, and the supervisor timer interrupt becomes pending.
2. The hart runs the kernel with SIE = 0, and the supervisor external interrupt becomes pending.
3. The hart runs the kernel with MIE = 0, and the machine timer interrupt becomes pending.
4. The hart runs M-mode code with SIE = 1, and the supervisor timer interrupt becomes pending.
5. The hart runs a user program, and the supervisor external and supervisor timer interrupts are both pending.

> [!SOLUTION] Show solution
>
> 1. The target is S (bit 5 of `mideleg` is set) and U is below S, so the trap is taken at once, with `scause` equal to $2^{63} + 5$. SIE does not matter.
> 2. The target is S and the hart is in S with SIE = 0, so the interrupt waits until the kernel sets SIE or returns to user mode.
> 3. Bit 7 of `mideleg` is 0, so the target is M, and S is below M: the trap is taken into M-mode even though MIE = 0.
> 4. The target is S and the hart is in M, above it, so the interrupt waits until the hart leaves M-mode. SIE does not matter.
> 5. Both go to S. External comes before timer, so code 9 is taken first; the timer interrupt stays pending and is taken after the return to user mode.

> [!DEEPER] Going deeper
> **wfi with interrupts off.** `wfi` stalls the hart until an interrupt is pending. It ignores the global enables MIE and SIE and the delegation in `mideleg`, but it should honour the per-interrupt enables in `mie`. A kernel's idle loop can use this: it executes `wfi` with SIE = 0, the hart wakes when the timer or a device interrupt becomes pending, no trap is taken, and the loop sets SIE at a point it chose. The architecture also allows `wfi` to do nothing at all, so the code around it must work as a plain loop.
>
> **A trap inside a handler.** A second trap into the same mode overwrites `sepc`, `scause` and `stval`. A handler that wants to allow nested interrupts must save those registers, and SPP and SPIE, before it sets SIE again. The double-trap code 16 exists for the case where a handler is hit by a trap before it has saved them.
>
> **Changing `mideleg` with an interrupt pending.** The target mode is computed from `mideleg` each time. If M-mode clears the delegation bit of an interrupt that is pending and enabled in `mie`, its target becomes M at once. It is taken in M-mode as soon as MIE is 1, and in any case the moment the hart returns to S-mode or U-mode, which are below M.

<Quiz id="q8" />

## A last exercise: one interrupt, three moments {#exercise}

The routing rules are easiest to remember by running them by hand. On a machine that delegates the supervisor timer interrupt and enables it in `mie`, the interrupt becomes pending at three moments: while a user program loops, while the kernel holds a spinlock (which turns SIE off), and while M-mode firmware runs. For each moment, decide whether the trap is taken and, if it is, which values `scause`, `sepc` and `stval` receive when the interrupted instruction is at address 1000.

> [!SOLUTION] Show solution
>
> 1. The user program runs in U-mode, below the target S, so the trap is taken at once. `scause` is $2^{63} + 5$, `sepc` is 1000, the instruction that had not yet run, and `stval` is 0.
> 2. The kernel runs in S-mode with SIE = 0, so the interrupt stays pending. It is taken when the spinlock is released and SIE is set again, with `sepc` pointing at the first kernel instruction that had not run at that moment.
> 3. M-mode is above S, so the interrupt waits until M-mode returns to a lower mode, whatever SIE says.

The handler has now been chosen and told what happened. How the hart saves its old interrupt state and privilege on the way in, what `mtvec` and `stvec` may contain, and exactly what `mret` and `sret` restore is the subject of [Traps II](/riscv-trap-entry-and-return).
