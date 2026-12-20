---
title: "Timer and Software Interrupts: CLINT, mtimecmp and Sstc"
slug: "riscv-timers-clint-and-sstc"
date: "2026-12-22"
updated: "2026-12-22"
description: "Where a RISC-V hart's timer and software interrupts come from: the CLINT's mtime, mtimecmp and msip registers, the machine-mode relay that supervisor kernels once needed, and the Sstc extension with the two bits that let supervisor mode set its own deadlines."
tags: [risc-v, timer-interrupt, clint, mtime, mtimecmp, msip, ipi, sstc, stimecmp, menvcfg, mcounteren, privileged-architecture]
series: "RISC-V"
series_order: 22
teaches: [clint-mtime-mtimecmp, msip-software-interrupt, periodic-timer-reprogramming, m-mode-timer-relay, sstc-stimecmp, menvcfg-stce, mcounteren]
mentions: [interrupt-enable-pending, zicntr-counters, mepc-mtval]
prerequisites: [riscv-trap-entry-and-return]
merged_from: []
---

A kernel that shares a hart between programs must be able to take the hart back from a program that never gives it up. [The timer interrupt](/why-os#timer-interrupt) does that job: a clock interrupts the hart at a deadline the kernel chose, and the kernel decides who runs next. This chapter shows where that interrupt comes from on RISC-V.

The classic source is the CLINT, a small memory-mapped device that holds one clock for the whole machine and, for every hart, a deadline register and a doorbell for software interrupts. Its interrupts arrive in machine mode, so a kernel running in supervisor mode needed machine-mode code to pass every tick on. The Sstc extension removes that detour by giving supervisor mode a deadline register of its own, and machine mode decides with two bits whether supervisor mode may use it. Four bare-metal programs on QEMU's virt machine show each mechanism at work.

**Prerequisites:** [Traps I](/riscv-trap-causes) for interrupt codes, `mepc` and the pending and enable bits in `mip` and `mie`, and [Traps II](/riscv-trap-entry-and-return) for `mret`, `sret` and the `mscratch` swap at the start of a handler.

## The CLINT: one clock, and a deadline and a doorbell per hart {#clint}

A timer for a machine with several harts has three jobs. All harts must agree on the time, each hart must be able to ask for an interrupt at a deadline of its own, and one hart must be able to interrupt another. CSRs cannot do the first and the third, because a CSR belongs to the hart that executes the CSR instruction: no hart can write another hart's CSRs, and separate counters in separate harts could drift apart. An accurate clock also needs its own oscillator and keeps running when the cores sleep, so a system usually has one, outside the cores. RISC-V platforms therefore put these registers in a device on the bus, the **CLINT** (core-local interruptor), and software reaches them with ordinary loads and stores.

The CLINT holds three kinds of registers:

- `mtime`, one 64-bit counter shared by all harts, which counts up at a constant rate;
- `mtimecmp[h]`, one 64-bit deadline register for each hart $h$;
- `msip[h]`, one 32-bit software-interrupt register for each hart $h$, of which only bit 0 does anything.

The privileged specification defines `mtime` and `mtimecmp` as memory-mapped machine-mode registers and leaves their addresses to the platform. On QEMU's virt machine the CLINT starts at physical address 0x2000000, and the registers sit at fixed offsets from that base:

| Register | Offset from the base | Width in bits |
|---|---|---|
| `msip[h]` | $4h$ | 32 |
| `mtimecmp[h]` | $\text{0x4000} + 8h$ | 64 |
| `mtime` | 0xBFF8 | 64 |

For hart 2, `msip[2]` is at $\text{0x2000000} + 4 \cdot 2 = \text{0x2000008}$ and `mtimecmp[2]` is at $\text{0x2000000} + \text{0x4000} + 8 \cdot 2 = \text{0x2004010}$. Any hart may load or store any of these addresses, which is what lets one hart ring another hart's doorbell. On RV64 one `ld` or `sd` reads or writes a whole 64-bit register, and the specification makes such naturally aligned accesses atomic.

![The CLINT of a four-hart virt machine, from its base 0x2000000 at the top: four 32-bit msip registers for harts 0 to 3 at 0x2000000, 0x2000004, 0x2000008 and 0x200000C; a reserved gap; four 64-bit mtimecmp registers for harts 0 to 3 at 0x2004000, 0x2004008, 0x2004010 and 0x2004018; another gap; and one shared 64-bit mtime at 0x200BFF8 at the end.](figures/clint-map.svg)

*Figure 1. The CLINT of a four-hart virt machine. Each hart has a doorbell and a deadline; all harts read the same clock.*

To the hart the CLINT is just a range of physical addresses, so the usual protections apply to it. Machine-mode firmware normally keeps it out of reach of supervisor mode with [physical memory protection](/riscv-pmp#why-pmp), because a kernel that could write `mtimecmp` could switch off the firmware's own timer and that of every other hart. Only one piece of the clock is visible as a CSR: `time`, a read-only shadow of `mtime` that the `rdtime` instruction reads, which [the chapter on CSRs and counters](/riscv-csrs-fence-i-and-the-extension-landscape#counters) introduced.

> [!DEEPER] Going deeper
> **Other boards and the ACLINT.** Another board may place its CLINT at another address, and the device tree that firmware passes to the kernel names the base ([booting a RISC-V machine](/riscv-boot-sbi-and-device-trees#device-tree)). The CLINT began as a SiFive design that most platforms copied. The ACLINT specification splits it into separate devices: an MTIMER with `mtime` and the `mtimecmp` array, an MSWI with the `msip` array, and an optional SSWI whose registers raise a supervisor software interrupt on another hart directly. QEMU builds the virt machine's CLINT from an MSWI at the base and an MTIMER right after it, which gives exactly the classic offsets of the table.

<Quiz id="q1" />

## mtime, mtimecmp and the pending level {#compare}

Most mistakes in timer handlers come from treating the timer interrupt as an event that happens once. The hardware computes it again and again from two registers, and it stays up until software changes one of them.

`mtime` counts at a constant rate fixed by the platform, which need not be the clock rate of the cores. The specification asks for wall-clock time so that a core can change its frequency to save power without disturbing the timer. QEMU's virt machine counts at 10 MHz, so one unit is 100 ns and 1,000,000 units are 0.1 s. The platform publishes the rate in the device tree as `timebase-frequency`, which QEMU's tree gives as 0x989680, that is 10,000,000. The specification lets `mtime` wrap around, but a 64-bit counter at 10 MHz wraps after $2^{64} / 10^{7}$ seconds, about 58,000 years. It does not promise that `mtime` starts at 0, so a program reads the clock instead of assuming a value. Machine mode may write `mtime`, but on a machine with several harts that would shift every hart's deadlines at once, so firmware leaves it alone.

For each hart $h$, the CLINT drives the hart's machine timer interrupt-pending bit, MTIP, which is bit 7 of `mip`:

$$\text{MTIP} = \big(\,\texttt{mtime} \ge \texttt{mtimecmp}[h]\,\big)$$

The comparison is unsigned. Three consequences follow, and each is a classic interview question.

- **MTIP is a level.** It is 1 for as long as the inequality holds. Taking the interrupt does not lower it, and nothing counts how many deadlines have passed.
- **Software cannot clear MTIP through `mip`.** The bit is read-only there, because it shows the comparator's output. Software lowers it by storing a value greater than `mtime` into `mtimecmp[h]`; moving `mtime` back would also do it, but firmware leaves `mtime` alone. Clearing MTIE in `mie` masks the interrupt and leaves MTIP at 1.
- **A handler that does not move the deadline runs again at once.** `mret` turns interrupts back on, MTIP is still 1, and the hart traps again before it executes one instruction of the interrupted code. The hart then spends all its time entering and leaving the handler, which is called an interrupt storm.

Whether a pending MTIP is taken follows the rules of [Traps I](/riscv-trap-causes#pending-and-enabled): MTIE in `mie` must be set, and in M-mode so must `mstatus.MIE`, while in S-mode or U-mode a machine-level interrupt is taken whatever MIE says. Since `mtimecmp` may hold anything after reset, a program stores its first deadline before it sets MTIE. To stop the interrupts, it clears MTIE or stores all ones into `mtimecmp`, a deadline that `mtime` will not reach in practice.

The specification adds one subtlety. A change in the comparison reaches MTIP eventually, though not necessarily at once, so a handler that stores the next deadline and returns immediately may now and then take one spurious interrupt. Software should tolerate that, which costs less than polling MTIP until it falls. QEMU lowers MTIP on the store itself, as the program below shows.

![A time axis of mtime from 0 to 3000. Top row: mtimecmp holds 1000 until mtime 1200, 2000 until mtime 2300, then 3000. Middle row: MTIP for a handler that stores the next deadline is high from 1000 to 1200 and from 2000 to 2300, falling at each store. Bottom row: for a handler that stores nothing, MTIP rises at 1000 and stays high, and the hart traps again after every mret.](figures/mtip-level.svg)

*Figure 2. MTIP follows the comparison. It falls only when the handler stores a later deadline; a handler that stores nothing keeps it high for good.*

> [!DEEPER] Going deeper
> **Writing mtimecmp on RV32.** On RV32 a store writes one 32-bit half of `mtimecmp`. Between two stores the register holds a mix of old and new halves, which may lie below `mtime` and fire a spurious interrupt. The specification's sequence stores all ones into the low half first, then the new high half, then the new low half, so the register never drops below the smaller of the old and new deadlines. On RV64 a single `sd` does the job.

<Quiz id="q2" />

## Periodic ticks from a one-shot comparator {#periodic}

The comparator gives one interrupt per deadline, so it is called a one-shot timer. A scheduler wants a tick at a steady rate, and the handler makes one by storing the next deadline every time it runs. It has two natural choices: add the interval to the deadline that has just passed, or add it to the current value of the clock.

Take an interval of 1000 units, a first deadline at 1000, and a handler that starts 30, 50 and 20 units late on the first three interrupts.

- **Add to the old deadline.** The deadlines are 1000, 2000, 3000 and 4000. A late handler does not move the next deadline.
- **Add to the clock.** The first handler reads 1030 and sets 2030. The second runs 50 late, at 2080, and sets 3080. The third runs 20 late, at 3100, and sets 4100. After three ticks the schedule is $30 + 50 + 20 = 100$ units behind.

![Two rows of deadlines on the same mtime axis, interval 1000, handlers 30, 50 and 20 units late. Top row, adding the interval to the old deadline: deadlines at 1000, 2000, 3000 and 4000, handlers at 1030, 2050 and 3020. Bottom row, adding the interval to the clock the handler reads: handlers at 1030, 2080 and 3100 set deadlines at 2030, 3080 and 4100, so the fourth deadline is 100 units behind the top row.](figures/drift.svg)

*Figure 3. Adding to the deadline keeps the ticks on a fixed grid. Adding to the clock lets every handler's delay push all later ticks back.*

The first rule keeps the long-run rate exact, which a kernel that keeps time by counting ticks needs. It has a corner case of its own, which the [closing exercise](#exercise) works through: a hart delayed by more than one interval stores a deadline that has already passed, so MTIP stays 1 and the hart takes several interrupts back to back until the deadlines catch up with the clock. The second rule never schedules a deadline in the past, and a kernel that uses the tick only to preempt can live with its drift.

**Problem.** The interval is 1,000,000 units, the first deadline is at 1,000,000, and every handler starts 250 units after its deadline. Under the add-to-the-clock rule, where is the tenth deadline, how far is it behind the fixed grid, and how long is the real period?

> [!SOLUTION] Show solution
>
> 1. Each handler reads the clock 250 units after its deadline and adds the interval, so consecutive deadlines are $1{,}000{,}000 + 250 = 1{,}000{,}250$ units apart.
> 2. The tenth deadline comes nine periods after the first:
>
>    $$
>    \begin{aligned}
>    D_{10} &= 1{,}000{,}000 + 9 \cdot 1{,}000{,}250\\
>    &= 10{,}002{,}250.
>    \end{aligned}
>    $$
>
> 3. On the fixed grid the tenth deadline is $10 \cdot 1{,}000{,}000 = 10{,}000{,}000$, so the drift is $9 \cdot 250 = 2{,}250$ units, which is 225 µs at 100 ns per unit.
> 4. The real period is 1,000,250 units, or 100.025 ms, so the timer fires 9.9975 times per second where 10 were intended.

<Quiz id="q3" />

## A machine-mode timer on bare metal {#bare-metal}

The next program runs alone on QEMU's virt machine in M-mode, with no firmware and no kernel. Its setup stores a first deadline 100 ms ahead in `mtimecmp[0]`, sets MTIE in `mie` and MIE in `mstatus`, and waits in a `wfi` loop. The registers `s0` and `s1` hold the addresses of `mtime` and `mtimecmp[0]`. This is its trap handler:

```asm id="clint-trap"
trap:                                         # M-mode; mstatus.MIE is now 0
        csrr s4, mcause
        bgez s4, bad                          # an exception: not expected
        slli t0, s4, 1
        srli t0, t0, 1                        # the code, without the interrupt bit
        li   t1, 7
        bne  t0, t1, soft
        ld   t1, 0(s1)                        # the deadline that has passed
        ld   t0, 0(s0)                        # mtime now
        sub  a0, t0, t1
        call record                           # keep the lateness for the end
        addi s2, s2, 1                        # one more timer interrupt
        csrr t0, mepc
        la   t2, wait
        sub  s9, t0, t2                       # where the hart stopped, from wfi
        csrr s5, mip                          # MTIP (bit 7) is 1: mtime >= mtimecmp
        li   t0, INTERVAL
        add  t1, t1, t0
        sd   t1, 0(s1)                        # next deadline: old deadline + 100 ms
        csrr s6, mip                          # MTIP is 0 again
        call report                           # print one line
        mret
```

The handler follows the add-to-the-deadline rule, reads `mip` on both sides of the store, and works out where `mepc` points relative to the `wfi`. After three timer interrupts the program rings its own doorbell, which the [next section](#msip) explains, and prints these lines:

```text id="clint-out"
timer interrupt 1: mcause code 7, mepc = wfi + 4, MTIP 1, after the write 0
timer interrupt 2: mcause code 7, mepc = wfi + 4, MTIP 1, after the write 0
timer interrupt 3: mcause code 7, mepc = wfi + 4, MTIP 1, after the write 0
msip[0] reads 0x1 after writing 0xffffffff; mip.MSIP 1
software interrupt: mcause code 3, MSIP after clearing msip[0] 0
```

`mcause` has its top bit set, which marks an interrupt, and code 7, a machine timer interrupt. MTIP is 1 when the handler starts and 0 right after the store into `mtimecmp[0]`, with nothing written to `mip`. `mepc` holds the address 4 bytes past the `wfi`. When an interrupt wakes a hart that is stalled in `wfi`, the specification has the trap taken on the following instruction, so a plain `mret` continues after the `wfi`, here at the loop test. On entry the hart also copied MIE into MPIE and recorded M-mode in MPP, as [Traps II](/riscv-trap-entry-and-return#entry-stack) described. The handler saves no registers because the main loop keeps nothing in the registers it uses; a real handler saves every register it touches.

<details><summary>Full program</summary>

```asm id="clint-full"
# Timer and software interrupts from the CLINT, taken in machine mode
# on QEMU's virt machine with one hart.
        .equ UART,      0x10000000
        .equ MSIP0,     0x2000000             # msip[0]
        .equ MTIMECMP0, 0x2004000             # mtimecmp[0]
        .equ MTIME,     0x200bff8
        .equ INTERVAL,  1000000               # 100 ms at 10 MHz
        .equ NTICKS,    3

        .option norvc
        .section .text.init
        .globl _start
_start:
        la   sp, _stack_top
        la   t0, trap
        csrw mtvec, t0
        li   s0, MTIME
        li   s1, MTIMECMP0
        li   s2, 0                            # timer interrupts taken so far
        li   s3, NTICKS
        ld   t0, 0(s0)                        # mtime now
        li   t1, INTERVAL
        add  t0, t0, t1
        sd   t0, 0(s1)                        # first deadline: 100 ms from now
        li   t0, 1 << 7
        csrs mie, t0                          # MTIE: timer interrupts enabled
        csrsi mstatus, 1 << 3                 # MIE: interrupts on in M-mode
wait:   wfi
        blt  s2, s3, wait
        csrci mstatus, 1 << 3                 # MIE off for the next part
        li   t0, 1 << 7
        csrc mie, t0                          # MTIE off

        li   t0, 1 << 3
        csrs mie, t0                          # MSIE: software interrupts enabled
        li   t1, MSIP0
        li   t0, 0xffffffff
        sw   t0, 0(t1)                        # every bit of msip[0] set
        lw   s7, 0(t1)
        csrr s8, mip
        la   a0, m_msip
        call puts
        mv   a0, s7
        call puthex
        la   a0, m_pend
        call puts
        srli a0, s8, 3
        andi a0, a0, 1
        call putdec
        la   a0, m_nl
        call puts
        csrsi mstatus, 1 << 3                 # MIE on: the software interrupt is taken now

        la   a0, m_late                       # how late each timer interrupt came
        call puts
        ld   a0, late
        call putdec
        la   a0, m_comma
        call puts
        ld   a0, late + 8
        call putdec
        la   a0, m_comma
        call puts
        ld   a0, late + 16
        call putdec
        la   a0, m_units
        call puts
        j    pass

        .align 2
trap:                                         # M-mode; mstatus.MIE is now 0
        csrr s4, mcause
        bgez s4, bad                          # an exception: not expected
        slli t0, s4, 1
        srli t0, t0, 1                        # the code, without the interrupt bit
        li   t1, 7
        bne  t0, t1, soft
        ld   t1, 0(s1)                        # the deadline that has passed
        ld   t0, 0(s0)                        # mtime now
        sub  a0, t0, t1
        call record                           # keep the lateness for the end
        addi s2, s2, 1                        # one more timer interrupt
        csrr t0, mepc
        la   t2, wait
        sub  s9, t0, t2                       # where the hart stopped, from wfi
        csrr s5, mip                          # MTIP (bit 7) is 1: mtime >= mtimecmp
        li   t0, INTERVAL
        add  t1, t1, t0
        sd   t1, 0(s1)                        # next deadline: old deadline + 100 ms
        csrr s6, mip                          # MTIP is 0 again
        call report                           # print one line
        mret

record:                                       # late[s2] = a0; uses only a1 and a2
        la   a1, late
        slli a2, s2, 3
        add  a1, a1, a2
        sd   a0, 0(a1)
        ret

report: addi sp, sp, -16
        sd   ra, 8(sp)
        la   a0, m_tick
        call puts
        mv   a0, s2
        call putdec
        la   a0, m_code
        call puts
        slli a0, s4, 1
        srli a0, a0, 1
        call putdec
        la   a0, m_mepc
        call puts
        mv   a0, s9
        call putdec
        la   a0, m_mtip
        call puts
        srli a0, s5, 7
        andi a0, a0, 1
        call putdec
        la   a0, m_after
        call puts
        srli a0, s6, 7
        andi a0, a0, 1
        call putdec
        la   a0, m_nl
        call puts
        ld   ra, 8(sp)
        addi sp, sp, 16
        ret

soft:   li   t1, 3
        bne  t0, t1, bad
        li   t1, MSIP0
        sw   zero, 0(t1)                      # clear msip[0]: MSIP drops
        csrr s6, mip
        la   a0, m_soft
        call puts
        slli a0, s4, 1
        srli a0, a0, 1
        call putdec
        la   a0, m_msip0
        call puts
        srli a0, s6, 3
        andi a0, a0, 1
        call putdec
        la   a0, m_nl
        call puts
        mret

bad:    li   a0, 3
        j    fail

# ---------------------------------------------------------------- printing
puts:                                         # a0: string
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

putdec: li   a1, 10
        j    putnum
puthex: addi sp, sp, -16
        sd   ra, 8(sp)
        sd   a0, 0(sp)
        la   a0, m_0x
        call puts
        ld   a0, 0(sp)
        ld   ra, 8(sp)
        addi sp, sp, 16
        li   a1, 16
putnum:                                       # a0: value, a1: base
        addi sp, sp, -48
        sd   ra, 40(sp)
        addi t2, sp, 32
        sb   zero, 0(t2)
        la   t4, digits
1:      remu t3, a0, a1
        add  t3, t3, t4
        lbu  t3, 0(t3)
        addi t2, t2, -1
        sb   t3, 0(t2)
        divu a0, a0, a1
        bnez a0, 1b
        mv   a0, t2
        call puts
        ld   ra, 40(sp)
        addi sp, sp, 48
        ret

        .section .rodata
digits: .string "0123456789abcdef"
m_0x:   .string "0x"
m_nl:   .string "\n"
m_comma: .string ", "
m_tick: .string "timer interrupt "
m_code: .string ": mcause code "
m_mepc: .string ", mepc = wfi + "
m_mtip: .string ", MTIP "
m_after: .string ", after the write "
m_msip: .string "msip[0] reads "
m_pend: .string " after writing 0xffffffff; mip.MSIP "
m_soft: .string "software interrupt: mcause code "
m_msip0: .string ", MSIP after clearing msip[0] "
m_late: .string "late by "
m_units: .string " mtime units\n"

        .section .data
        .align 3
late:   .dword 0, 0, 0

        .section .text
        .include "exit.S"
```

</details>

> [!REALRUN] On a real machine
> The program prints one more line at the end: how many `mtime` units each timer interrupt arrived after its deadline. On QEMU on a Linux desktop, one run gave:
>
> ```text id="clint-late"
> late by 5525, 4281, 4016 mtime units
> ```
>
> These numbers change from run to run. QEMU checks its timers only when the host lets it run, so in this run each interrupt came about half a millisecond late, and on a busy laptop it can be several milliseconds. Because the handler adds to the old deadline, none of that lateness moved the later deadlines.

<Quiz id="q4" />

## Software interrupts through msip {#msip}

A hart that changes something another hart depends on often has to tell that hart at once. The other hart may be asleep in `wfi`, or it may hold a stale translation in its [TLB](/riscv-satp-tlb-and-page-faults#tlb). Polling a shared variable wastes the other hart's time, so the platform provides an interrupt that one hart raises on another, an **inter-processor interrupt** (IPI).

On the CLINT, the IPI is a store. When hart A stores 1 into `msip[B]`, the MSIP bit (bit 3 of `mip`) of hart B becomes 1, and hart B takes a machine software interrupt, code 3, as soon as its MSIE and global enable allow. Hart B's handler stores 0 into `msip[B]`, which lowers MSIP; like MTIP, MSIP is read-only in `mip`. MSIP is a level too, so an IPI sent while hart B has interrupts off is not lost: it waits. Two IPIs sent before hart B clears the bit give only one interrupt, so a kernel keeps the reason for each IPI in memory, for example as a bit in a per-hart mask, and the handler deals with every pending reason.

The next program shows an IPI between two harts of a virt machine. Both harts start at the same address and read `mhartid`. Hart 1 installs a trap handler, sets MSIE and MIE, raises a flag in memory and sleeps in `wfi`. Hart 0 waits for the flag and rings hart 1's doorbell, which sits 4 bytes above `msip[0]`:

```asm id="ipi-ring"
hart0:  ld   t0, ready                        # wait until hart 1 has interrupts on
        beqz t0, hart0
        la   a0, m_ring
        call puts
        li   t1, MSIP0
        li   t0, 1
        sw   t0, 4(t1)                        # msip[1] = 1: the IPI
1:      ld   t0, done                         # wait for hart 1's answer
        beqz t0, 1b
        la   a0, m_answer
        call puts
        j    pass
```

Hart 1's handler reads `mcause` and `mip`, stores 0 into `msip[1]`, reads `mip` again, prints a line and raises a second flag, which hart 0 is waiting for. The two flags put the three lines in a fixed order, so every run prints the same:

```text id="ipi-out"
hart 0: hart 1 is ready; storing 1 into msip[1]
hart 1: mcause code 3, MSIP 1, after storing 0 into msip[1] 0
hart 0: hart 1 answered
```

Hart 1 took a machine software interrupt, code 3, from a store that another hart made, and its own store of 0 lowered MSIP. Had the store landed before hart 1 reached `wfi`, the result would be the same, since MSIP would have stayed 1 until the hart took the interrupt.

<details><summary>Full program</summary>

```asm id="ipi-full"
# An inter-processor interrupt through the CLINT on QEMU's virt machine with
# two harts: hart 0 rings msip[1], and hart 1 takes a machine software interrupt.
        .equ UART,      0x10000000
        .equ MSIP0,     0x2000000             # msip[0]; msip[h] is at MSIP0 + 4h

        .option norvc
        .section .text.init
        .globl _start
_start:
        csrr a0, mhartid
        la   sp, _stack_top
        slli t0, a0, 12
        sub  sp, sp, t0                       # 4 KiB of stack per hart
        bnez a0, hart1

hart0:  ld   t0, ready                        # wait until hart 1 has interrupts on
        beqz t0, hart0
        la   a0, m_ring
        call puts
        li   t1, MSIP0
        li   t0, 1
        sw   t0, 4(t1)                        # msip[1] = 1: the IPI
1:      ld   t0, done                         # wait for hart 1's answer
        beqz t0, 1b
        la   a0, m_answer
        call puts
        j    pass

hart1:  la   t0, h1trap
        csrw mtvec, t0
        li   t0, 1 << 3
        csrs mie, t0                          # MSIE
        csrsi mstatus, 1 << 3                 # MIE
        li   t0, 1
        la   t1, ready
        sd   t0, 0(t1)                        # tell hart 0 we are ready
2:      wfi
        j    2b

        .align 2
h1trap:                                       # hart 1, M-mode
        csrr s4, mcause
        csrr s5, mip                          # MSIP is 1
        li   t1, MSIP0
        sw   zero, 4(t1)                      # msip[1] = 0
        csrr s6, mip                          # MSIP is 0
        la   a0, m_got
        call puts
        slli a0, s4, 1
        srli a0, a0, 1
        call putdec
        la   a0, m_msip
        call puts
        srli a0, s5, 3
        andi a0, a0, 1
        call putdec
        la   a0, m_after
        call puts
        srli a0, s6, 3
        andi a0, a0, 1
        call putdec
        la   a0, m_nl
        call puts
        csrci mie, 1 << 3                     # no more software interrupts
        li   t0, 1
        la   t1, done
        sd   t0, 0(t1)                        # answer hart 0
        mret

# ---------------------------------------------------------------- printing
puts:                                         # a0: string
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

putdec: li   a1, 10
        addi sp, sp, -48
        sd   ra, 40(sp)
        addi t2, sp, 32
        sb   zero, 0(t2)
        la   t4, digits
1:      remu t3, a0, a1
        add  t3, t3, t4
        lbu  t3, 0(t3)
        addi t2, t2, -1
        sb   t3, 0(t2)
        divu a0, a0, a1
        bnez a0, 1b
        mv   a0, t2
        call puts
        ld   ra, 40(sp)
        addi sp, sp, 48
        ret

        .section .rodata
digits: .string "0123456789"
m_nl:   .string "\n"
m_ring: .string "hart 0: hart 1 is ready; storing 1 into msip[1]\n"
m_got:  .string "hart 1: mcause code "
m_msip: .string ", MSIP "
m_after: .string ", after storing 0 into msip[1] "
m_answer: .string "hart 0: hart 1 answered\n"

        .section .data
        .align 3
ready:  .dword 0
done:   .dword 0

        .section .text
        .include "exit.S"
```

</details>

The last two lines of the first bare-metal output show the same register on a single hart. The program stored all ones into `msip[0]` with MIE off and read back 1, since bits 31 to 1 are hard-wired to 0. MSIP was then pending but not taken. Setting MIE let the interrupt in, with code 3, and the handler's store of 0 lowered MSIP. A platform with a single hart, or one that delivers IPIs as external interrupts, may wire MSIP to 0.

The CLINT has no doorbell for supervisor mode. The supervisor software interrupt, SSIP (bit 1), is a bit that software sets: machine mode may write it in `mip`, and supervisor mode may write it in [`sip`](/riscv-supervisor-mode#sie-sip) when the interrupt is delegated, which lets a supervisor interrupt itself. A supervisor that wants to interrupt another hart asks machine-mode firmware to ring that hart's `msip`. On the target hart the firmware's handler clears `msip`, sets SSIP and returns, and the kernel there takes a supervisor software interrupt. The request itself is a call into the firmware's IPI service, part of the Supervisor Binary Interface (SBI) between a kernel and its firmware, which [booting a RISC-V machine](/riscv-boot-sbi-and-device-trees#sbi-extensions) covers.

Kernels use IPIs to make other harts flush their TLBs after a page table changes (a TLB shootdown), to wake an idle hart when work arrives, and to run a function on a particular hart.

<Quiz id="q5" />

## The machine-mode timer relay {#relay}

A kernel runs in S-mode, but the CLINT's comparator drives MTIP, a machine-level interrupt. Which bits of `mideleg` are writable is up to the implementation, and on QEMU the MTI bit stays 0 even when all ones are written to it, as the [Sstc program](#sstc) shows. Even where it could be delegated, S-mode could not lower MTIP without writing `mtimecmp`, which firmware protects. The supervisor timer interrupt, STIP (bit 5), can be delegated, but before Sstc no hardware drove it: it was a bit that machine mode wrote in `mip`. The specification's own note describes the plan: lower modes have no comparator, and machine-mode software multiplexes all of their timers onto the one `mtimecmp`.

The **timer relay** carries each tick down to the kernel in six steps:

1. `mtime` reaches `mtimecmp[h]`, MTIP rises, and the hart traps to M-mode, whatever mode it was running in.
2. The M-mode handler masks MTIE, because MTIP stays 1 until a new deadline is stored, and sets STIP in `mip`.
3. `mret` returns to U-mode, where supervisor interrupts are always enabled, so the pending and delegated STIP traps the hart again at once, this time to the kernel's `stvec`.
4. The kernel handles the tick. It cannot clear STIP, which is read-only in `sip`, so it asks machine mode for the next deadline with an `ecall`.
5. M-mode stores the deadline into `mtimecmp[h]`, clears STIP, unmasks MTIE and returns with `mret`.
6. The kernel returns to the interrupted program with `sret`.

On a real system the `ecall` of step 4 is the SBI's [set-timer call](/riscv-boot-sbi-and-device-trees#sbi-extensions), which firmware such as OpenSBI implements. The next program is the relay in miniature. M-mode switches Sstc off, delegates only the supervisor timer interrupt, and drops to S-mode, which asks for a deadline 100 ms ahead with an `ecall` that carries the deadline in `a0`. The M-mode handler first swaps `t0` with `mscratch` to reach a save area, saves two registers and counts the trap. Then it does the relay:

```asm id="relay-m"
        csrr t1, mcause
        bgez t1, setnext                      # ecall from S: "set the timer"
        li   t1, MTIE
        csrc mie, t1                          # timer interrupt: MTIP stays 1, so mask it
        li   t1, STIP
        csrs mip, t1                          # and pass the tick down as STIP
        j    mdone
setnext:
        li   t1, MTIMECMP0
        sd   a0, 0(t1)                        # the new deadline: MTIP falls
        li   t1, STIP
        csrc mip, t1                          # retire the tick S has handled
        li   t1, MTIE
        csrs mie, t1                          # watch the new deadline again
        csrr t1, mepc
        addi t1, t1, 4
        csrw mepc, t1                         # return after the ecall
```

The S-mode handler reads `sip`, tries to clear STIP through `sip`, reads it again, makes the `ecall` with the next deadline and reads `sip` once more. The program stops after three ticks:

```text id="relay-out"
S tick 1: scause code 5, STIP 1, after csrc sip 1, after the ecall 0
S tick 2: scause code 5, STIP 1, after csrc sip 1, after the ecall 0
S tick 3: scause code 5, STIP 1, after csrc sip 1, after the ecall 0
traps into M: 7 (timer interrupts 3, ecalls 4); traps into S: 3
```

STIP is 1 when the S-mode handler starts and is still 1 after `csrc sip`; only the `ecall` lowers it. The last line gives the cost. Each tick took two traps into M-mode and one into S-mode; the one remaining `ecall` is the kernel's first, which set the first deadline. Every trap drains the pipeline and runs a few dozen instructions of saving and restoring, and the firmware must stay resident with a trap vector for the purpose. In a virtual machine it costs more again, because the guest kernel's call into its firmware becomes a trap into the hypervisor.

![Two lane diagrams with lanes for M, S and U mode and time running left to right. Top, without Sstc: step 1, MTIP rises and the hart traps from U to M; step 2, M masks MTIE and sets STIP; step 3, mret, and the pending STIP traps to S at once; step 4, the kernel handles the tick and makes an ecall; step 5, M stores mtimecmp, clears STIP, unmasks MTIE and returns with mret; step 6, sret back to the user program. Bottom, with Sstc: step 1, STIP rises when time reaches stimecmp and the hart traps from U to S; step 2, the handler stores stimecmp and returns with sret. M-mode is not entered.](figures/relay-vs-sstc.svg)

*Figure 4. One timer tick on each path. Without Sstc, every tick crosses into M-mode twice; with Sstc, M-mode takes no part.*

<details><summary>Full program</summary>

```asm id="relay-full"
# The machine-mode timer relay on QEMU's virt machine: M-mode owns the CLINT
# and hands each tick to supervisor mode as STIP. Sstc is switched off.
        .equ UART,      0x10000000
        .equ MTIMECMP0, 0x2004000             # mtimecmp[0]
        .equ MENVCFG,   0x30a
        .equ INTERVAL,  1000000               # 100 ms at 10 MHz
        .equ NTICKS,    3
        .equ MTIE,      1 << 7
        .equ STIP,      1 << 5

        .option norvc
        .section .text.init
        .globl _start
_start:                                       # M-mode
        la   sp, _stack_top
        la   t0, mtrap
        csrw mtvec, t0
        la   t0, msave
        csrw mscratch, t0                     # the M handler's save area
        li   t0, 0x3fffffffffffff
        csrw pmpaddr0, t0
        li   t0, 0xf
        csrw pmpcfg0, t0                      # S may reach all of memory (TOR, RWX)
        csrw medeleg, zero                    # every exception comes to M
        li   t0, STIP
        csrw mideleg, t0                      # only the supervisor timer goes to S
        csrw MENVCFG, zero                    # STCE = 0: no Sstc, STIP belongs to M
        li   t0, 1 << 1
        csrw mcounteren, t0                   # TM: S may read time
        li   t0, -1
        li   t1, MTIMECMP0
        sd   t0, 0(t1)                        # no deadline yet
        li   t0, MTIE | STIP
        csrw mie, t0                          # MTIE for M, STIE for S
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                      # MPP = S
        la   t0, s_main
        csrw mepc, t0
        mret

s_main:                                       # S-mode: the "kernel"
        la   t0, strap
        csrw stvec, t0
        li   s2, 0                            # ticks taken so far
        li   s3, NTICKS
        csrr a0, time
        li   t0, INTERVAL
        add  a0, a0, t0
        ecall                                 # ask M for the first deadline
        csrsi sstatus, 1 << 1                 # SIE: interrupts on in S-mode
wait:   wfi
        blt  s2, s3, wait
        csrci sstatus, 1 << 1
        la   a0, m_sum
        call puts
        ld   a0, msave + 16
        call putdec
        la   a0, m_sum2
        call puts
        ld   a0, msave + 24
        call putdec
        la   a0, m_sum3
        call puts
        ld   a0, msave + 16
        ld   t0, msave + 24
        sub  a0, a0, t0
        call putdec
        la   a0, m_sum4
        call puts
        mv   a0, s2
        call putdec
        la   a0, m_nl
        call puts
        j    pass

        .align 2
strap:                                        # S-mode, supervisor timer interrupt
        csrr s4, scause
        bgez s4, sbad
        addi s2, s2, 1
        csrr s5, sip                          # STIP is 1: M set it
        li   t0, STIP
        csrc sip, t0                          # S cannot clear it itself
        csrr s6, sip
        csrr a0, time
        li   t0, INTERVAL
        add  a0, a0, t0
        ecall                                 # "set timer": M stores mtimecmp
        csrr s7, sip                          # STIP is 0: M cleared it
        call sreport
        sret

        .align 2
mtrap:                                        # M-mode
        csrrw t0, mscratch, t0                # t0: save area, mscratch: old t0
        sd   t1, 0(t0)
        sd   t2, 8(t0)
        ld   t1, 16(t0)
        addi t1, t1, 1
        sd   t1, 16(t0)                       # one more trap into M
        csrr t1, mcause
        li   t2, 9
        beq  t1, t2, 1f                       # an ecall from S
        li   t2, 1
        slli t2, t2, 63
        addi t2, t2, 7
        bne  t1, t2, mbad                     # else only the machine timer is expected
        ld   t1, 24(t0)
        addi t1, t1, 1
        sd   t1, 24(t0)                       # one more machine timer interrupt
1:
        csrr t1, mcause
        bgez t1, setnext                      # ecall from S: "set the timer"
        li   t1, MTIE
        csrc mie, t1                          # timer interrupt: MTIP stays 1, so mask it
        li   t1, STIP
        csrs mip, t1                          # and pass the tick down as STIP
        j    mdone
setnext:
        li   t1, MTIMECMP0
        sd   a0, 0(t1)                        # the new deadline: MTIP falls
        li   t1, STIP
        csrc mip, t1                          # retire the tick S has handled
        li   t1, MTIE
        csrs mie, t1                          # watch the new deadline again
        csrr t1, mepc
        addi t1, t1, 4
        csrw mepc, t1                         # return after the ecall
mdone:  ld   t1, 0(t0)
        ld   t2, 8(t0)
        csrrw t0, mscratch, t0
        mret
mbad:   li   a0, 3
        j    fail

sreport:
        addi sp, sp, -16
        sd   ra, 8(sp)
        la   a0, m_tick
        call puts
        mv   a0, s2
        call putdec
        la   a0, m_scode
        call puts
        slli a0, s4, 1
        srli a0, a0, 1
        call putdec
        la   a0, m_stip
        call puts
        srli a0, s5, 5
        andi a0, a0, 1
        call putdec
        la   a0, m_csrc
        call puts
        srli a0, s6, 5
        andi a0, a0, 1
        call putdec
        la   a0, m_ecall
        call puts
        srli a0, s7, 5
        andi a0, a0, 1
        call putdec
        la   a0, m_nl
        call puts
        ld   ra, 8(sp)
        addi sp, sp, 16
        ret
sbad:   li   a0, 4
        j    fail

# ---------------------------------------------------------------- printing
puts:                                         # a0: string
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

putdec: li   a1, 10
putnum:                                       # a0: value, a1: base
        addi sp, sp, -48
        sd   ra, 40(sp)
        addi t2, sp, 32
        sb   zero, 0(t2)
        la   t4, digits
1:      remu t3, a0, a1
        add  t3, t3, t4
        lbu  t3, 0(t3)
        addi t2, t2, -1
        sb   t3, 0(t2)
        divu a0, a0, a1
        bnez a0, 1b
        mv   a0, t2
        call puts
        ld   ra, 40(sp)
        addi sp, sp, 48
        ret

        .section .rodata
digits: .string "0123456789abcdef"
m_nl:   .string "\n"
m_tick: .string "S tick "
m_scode: .string ": scause code "
m_stip: .string ", STIP "
m_csrc: .string ", after csrc sip "
m_ecall: .string ", after the ecall "
m_sum:  .string "traps into M: "
m_sum2: .string " (timer interrupts "
m_sum3: .string ", ecalls "
m_sum4: .string "); traps into S: "

        .section .data
        .align 3
msave:  .dword 0, 0, 0, 0                     # t1, t2, traps into M, timer interrupts

        .section .text
        .include "exit.S"
```

</details>

> [!DEEPER] Going deeper
> **A relay through SSIP.** Some kernels ran the relay with a supervisor software interrupt in place of STIP. The M-mode handler stored the next deadline itself, adding a fixed interval to `mtimecmp`, set SSIP and returned, and the kernel cleared SSIP through `sip` without any call into M-mode. The price is that machine mode, rather than the kernel, chooses the interval. The teaching kernel xv6 worked this way until it moved to Sstc in 2024. A guest kernel under the hypervisor extension gets its own comparator, `vstimecmp`, which [a later chapter](/virtual-interrupts-and-guest-timers#vstimecmp) covers.

<Quiz id="q6" />

## Sstc: a comparator for supervisor mode {#sstc}

The Sstc extension gives supervisor mode a comparator of its own. It adds one CSR, `stimecmp` (CSR number 0x14D), with the same rule as `mtimecmp`:

$$\text{STIP} = \big(\,\texttt{time} \ge \texttt{stimecmp}\,\big)$$

`time` is the CSR shadow of the platform clock, and on QEMU it reads the same value as `mtime`. When Sstc is on, the comparison drives STIP, which becomes read-only in `mip` as well as in `sip`, so machine mode can no longer write it. Everything from the [pending level](#compare) carries over: STIP is a level, the handler lowers it only by storing a later deadline, a handler that forgets is entered again at once, and a change may take a moment to reach STIP. Because `stimecmp` is a CSR of the hart that uses it, no device address, PMP entry or page-table mapping is needed, and M-mode is never entered (Figure 4). Firmware that offers the set-timer call keeps offering it on such a hart and simply writes `stimecmp`, so an older kernel still runs while a newer one writes the CSR itself.

The next program shows each step. Machine mode writes all ones into the low 16 bits of `mideleg` and sets STIE through `sie` before and after that write. It clears the [two enable bits](#enable-bits) that Sstc depends on and enters S-mode with `mret`. Supervisor mode then tries to read `time` and to write `stimecmp`. Each refused attempt traps to M-mode as an illegal instruction. QEMU writes the faulting instruction into `mtval`, which the specification allows (it also allows 0), and the M-mode handler takes the CSR number from bits 31:20 of that instruction. Supervisor mode then asks M-mode, with an `ecall`, to set the bits one at a time. The part that runs once both are set is:

```asm id="sstc-s"
        csrr s0, time
        call result                           # prints ok, or the CSR M-mode refused
        li   t0, INTERVAL
        add  t0, s0, t0
        csrw STIMECMP, t0                     # first deadline: time + 100 ms
        csrsi sstatus, 1 << 1                 # SIE: interrupts on in S-mode
wait:   wfi
        blt  s2, s3, wait
        j    pass
strap:                                        # S-mode, from a supervisor timer interrupt
        csrr s4, scause
        bgez s4, sbad
        addi s2, s2, 1                        # one more timer interrupt
        csrr s5, sip                          # STIP is 1: time >= stimecmp
        li   t0, STIP
        csrc sip, t0                          # try to clear it through sip
        csrr s6, sip                          # still 1
        csrr t0, time
        li   t1, INTERVAL
        add  t0, t0, t1
        csrw STIMECMP, t0                     # next deadline: time + 100 ms
        csrr s7, sip                          # STIP is 0 again
        call sreport                          # print one line
        sret
```

Its output:

```text id="sstc-out"
M sets sie.STIE before mideleg: sie.STIE 0
M writes 0xffff to mideleg: STI bit 1, MTI bit 0
M sets sie.STIE after mideleg: sie.STIE 1
S reads time: illegal instruction, CSR 0xc01
S writes stimecmp: illegal instruction, CSR 0x14d
M sets menvcfg.STCE
S writes stimecmp: illegal instruction, CSR 0x14d
M sets mcounteren.TM
S reads time: ok
S tick 1: scause code 5, STIP 1, after csrc sip 1, after the write 0
S tick 2: scause code 5, STIP 1, after csrc sip 1, after the write 0
S tick 3: scause code 5, STIP 1, after csrc sip 1, after the write 0
```

The first three lines come from M-mode. The STI bit of `mideleg` took the 1 and the MTI bit did not, and STIE could be set through `sie` only after STI was delegated, because `sie` shows only delegated interrupts. CSR 0xC01 is `time`. The first write to `stimecmp` fails with both bits clear and the second with only TM clear, which the next section explains. Once both are set, the ticks arrive in S-mode with `scause` code 5, the supervisor timer interrupt, and the handler makes no call into M-mode. Clearing STIP through `sip` changes nothing; the store into `stimecmp` lowers it. This handler adds the interval to the clock, the second rule of the [periodic section](#periodic).

<details><summary>Full program</summary>

```asm id="sstc-full"
# Sstc on QEMU's virt machine: M-mode sets the two enable bits one at a time,
# then supervisor mode programs stimecmp and takes its own timer interrupts.
        .equ UART,     0x10000000
        .equ STIMECMP, 0x14d
        .equ MENVCFG,  0x30a
        .equ INTERVAL, 1000000                # 100 ms at 10 MHz
        .equ NTICKS,   3
        .equ STIP,     1 << 5

        .option norvc
        .section .text.init
        .globl _start
_start:                                       # M-mode
        la   sp, _stack_top
        la   t0, mtrap
        csrw mtvec, t0
        li   t0, 0x3fffffffffffff
        csrw pmpaddr0, t0
        li   t0, 0xf
        csrw pmpcfg0, t0                      # S may reach all of memory (TOR, RWX)
        csrw medeleg, zero                    # every exception comes to M
        li   t0, STIP
        csrs sie, t0                          # STIE through sie, before mideleg
        csrr s8, sie
        li   t0, 0xffff
        csrw mideleg, t0                      # delegate what can be delegated
        csrr s9, mideleg
        li   t0, STIP
        csrs sie, t0                          # STIE through sie again
        csrr s10, sie
        la   a0, m_sie0
        call puts
        srli a0, s8, 5
        andi a0, a0, 1
        call putdec
        la   a0, m_deleg
        call puts
        srli a0, s9, 5
        andi a0, a0, 1
        call putdec
        la   a0, m_mti
        call puts
        srli a0, s9, 7
        andi a0, a0, 1
        call putdec
        la   a0, m_sie1
        call puts
        srli a0, s10, 5
        andi a0, a0, 1
        call putdec
        la   a0, m_nl
        call puts
        csrw MENVCFG, zero                    # STCE = 0
        csrw mcounteren, zero                 # TM = 0
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                      # MPP = S
        la   t0, s_main
        csrw mepc, t0
        mret

s_main:                                       # S-mode
        la   t0, strap
        csrw stvec, t0
        li   s2, 0                            # timer interrupts taken so far
        li   s3, NTICKS
        la   a0, m_rtime
        call puts
        li   s11, 0
        csrr a0, time                         # read the time CSR
        call result
        la   a0, m_wcmp
        call puts
        li   s11, 0
        csrw STIMECMP, zero                   # write stimecmp
        call result
        li   a0, 1
        ecall                                 # M-mode sets menvcfg.STCE
        la   a0, m_wcmp
        call puts
        li   s11, 0
        csrw STIMECMP, zero
        call result
        li   a0, 2
        ecall                                 # M-mode sets mcounteren.TM
        la   a0, m_rtime
        call puts
        li   s11, 0
        csrr s0, time
        call result                           # prints ok, or the CSR M-mode refused
        li   t0, INTERVAL
        add  t0, s0, t0
        csrw STIMECMP, t0                     # first deadline: time + 100 ms
        csrsi sstatus, 1 << 1                 # SIE: interrupts on in S-mode
wait:   wfi
        blt  s2, s3, wait
        j    pass
strap:                                        # S-mode, from a supervisor timer interrupt
        csrr s4, scause
        bgez s4, sbad
        addi s2, s2, 1                        # one more timer interrupt
        csrr s5, sip                          # STIP is 1: time >= stimecmp
        li   t0, STIP
        csrc sip, t0                          # try to clear it through sip
        csrr s6, sip                          # still 1
        csrr t0, time
        li   t1, INTERVAL
        add  t0, t0, t1
        csrw STIMECMP, t0                     # next deadline: time + 100 ms
        csrr s7, sip                          # STIP is 0 again
        call sreport                          # print one line
        sret

sreport:
        addi sp, sp, -16
        sd   ra, 8(sp)
        la   a0, m_tick
        call puts
        mv   a0, s2
        call putdec
        la   a0, m_scode
        call puts
        slli a0, s4, 1
        srli a0, a0, 1
        call putdec
        la   a0, m_stip
        call puts
        srli a0, s5, 5
        andi a0, a0, 1
        call putdec
        la   a0, m_csrc
        call puts
        srli a0, s6, 5
        andi a0, a0, 1
        call putdec
        la   a0, m_wrote
        call puts
        srli a0, s7, 5
        andi a0, a0, 1
        call putdec
        la   a0, m_nl
        call puts
        ld   ra, 8(sp)
        addi sp, sp, 16
        ret
sbad:   li   a0, 4
        j    fail

result:                                       # S-mode: did the last CSR access trap?
        addi sp, sp, -16
        sd   ra, 8(sp)
        la   a0, m_ok
        beqz s11, 1f
        la   a0, m_ill
        call puts
        mv   a0, s11
        call puthex
        la   a0, m_nl
1:      call puts
        ld   ra, 8(sp)
        addi sp, sp, 16
        ret

        .align 2
mtrap:                                        # M-mode
        csrr t0, mcause
        li   t1, 2
        beq  t0, t1, illegal
        li   t1, 9
        bne  t0, t1, mbad
        li   t1, 1                            # ecall from S: set one enable bit
        bne  a0, t1, 1f
        li   t1, 1
        slli t1, t1, 63
        csrs MENVCFG, t1                      # menvcfg.STCE (bit 63)
        la   a0, m_stce
        j    2f
1:      li   t1, 1 << 1
        csrs mcounteren, t1                   # mcounteren.TM (bit 1)
        la   a0, m_tm
2:      call puts
        j    skip
illegal:                                      # the CSR number is in bits 31:20 of the instruction
        csrr t0, mtval
        srli s11, t0, 20
skip:   csrr t0, mepc
        addi t0, t0, 4
        csrw mepc, t0
        mret
mbad:   li   a0, 3
        j    fail

# ---------------------------------------------------------------- printing
puts:                                         # a0: string
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

putdec: li   a1, 10
        j    putnum
puthex: addi sp, sp, -16
        sd   ra, 8(sp)
        sd   a0, 0(sp)
        la   a0, m_0x
        call puts
        ld   a0, 0(sp)
        ld   ra, 8(sp)
        addi sp, sp, 16
        li   a1, 16
putnum:                                       # a0: value, a1: base
        addi sp, sp, -48
        sd   ra, 40(sp)
        addi t2, sp, 32
        sb   zero, 0(t2)
        la   t4, digits
1:      remu t3, a0, a1
        add  t3, t3, t4
        lbu  t3, 0(t3)
        addi t2, t2, -1
        sb   t3, 0(t2)
        divu a0, a0, a1
        bnez a0, 1b
        mv   a0, t2
        call puts
        ld   ra, 40(sp)
        addi sp, sp, 48
        ret

        .section .rodata
digits: .string "0123456789abcdef"
m_0x:   .string "0x"
m_nl:   .string "\n"
m_rtime: .string "S reads time: "
m_wcmp: .string "S writes stimecmp: "
m_ok:   .string "ok\n"
m_ill:  .string "illegal instruction, CSR "
m_sie0: .string "M sets sie.STIE before mideleg: sie.STIE "
m_deleg: .string "\nM writes 0xffff to mideleg: STI bit "
m_mti:  .string ", MTI bit "
m_sie1: .string "\nM sets sie.STIE after mideleg: sie.STIE "
m_stce: .string "M sets menvcfg.STCE\n"
m_tm:   .string "M sets mcounteren.TM\n"
m_tick: .string "S tick "
m_scode: .string ": scause code "
m_stip: .string ", STIP "
m_csrc: .string ", after csrc sip "
m_wrote: .string ", after the write "

        .section .text
        .include "exit.S"
```

</details>

<Quiz id="q7" />

## Two enable bits: menvcfg.STCE and mcounteren.TM {#enable-bits}

Machine mode keeps control over whether supervisor mode may use Sstc. Two bits in M-mode CSRs decide it, and firmware sets both once per hart before it starts the kernel.

**`menvcfg.STCE`**, bit 63 of the machine environment configuration register `menvcfg` (CSR 0x30A), turns Sstc on for the modes below M. While STCE is 0, an access to `stimecmp` from S-mode is an illegal instruction, and STIP behaves as if Sstc did not exist: a bit that M-mode writes in `mip`, which is what the relay program relied on. Setting STCE connects STIP to the comparator. On a hart without Sstc the bit is hard-wired to 0, so firmware can set it and read it back to learn whether the extension is there. `menvcfg` holds switches for other extensions as well, each described with its extension.

**`mcounteren.TM`**, bit 1 of the 32-bit machine counter-enable register `mcounteren`, lets the next lower mode read the `time` CSR. Its neighbours are CY (bit 0) for `cycle`, IR (bit 2) for `instret` and bits 3 to 31 for the hardware performance counters. A 0 makes the read an illegal instruction, which lets machine mode hide a counter or emulate it in its trap handler. The bits control access only, and the counters keep counting either way. Sstc gives TM a second job: while it is 0, S-mode access to `stimecmp` is refused even with STCE set. That is why the program's second write failed, and a supervisor that may not read the clock could not compute a deadline anyway.

User mode needs one more bit. A U-mode read of `time` is allowed only when TM is set both in `mcounteren` and in the supervisor's own copy, `scounteren`, which [the next chapter](/riscv-supervisor-mode#scounteren) treats with the other S-mode CSRs. On a hart without S-mode, `mcounteren` alone decides for U-mode.

![Three register strips. menvcfg: bit 63 is STCE, which lets S-mode use stimecmp and connects STIP to the comparator; bits 62 to 0 hold other fields. mcounteren, 32 bits: bit 0 CY, bit 1 TM, which lets S-mode read time and use stimecmp, bit 2 IR, and bits 31 to 3 for the hardware performance counters. mip and mie, bits 11 down to 0: SSI at bit 1, MSI at 3, STI at 5, MTI at 7, SEI at 9 and MEI at 11, with STI and MTI highlighted.](figures/enable-bits.svg)

*Figure 5. The bits this chapter uses. Machine mode sets STCE and TM once per hart; the comparators drive MTIP and STIP.*

<Quiz id="q8" />

## Exercise: a hart that fell behind {#exercise}

A hart takes a timer interrupt every 1,000,000 units under the add-to-the-deadline rule. Its deadline is 5,000,000 when it turns interrupts off for a long operation, and it turns them back on when `mtime` reads 7,600,000. Each run of the handler takes 1,000 units. How many timer interrupts does the hart take back to back, and what is the deadline after the last of them? How would you change the handler so that it catches up in one interrupt?

> [!SOLUTION] Show solution
>
> 1. When interrupts come back on, $7{,}600{,}000 \ge 5{,}000{,}000$, so MTIP is 1 and the hart traps at once. The handler stores $5{,}000{,}000 + 1{,}000{,}000 = 6{,}000{,}000$ and returns at 7,601,000. That is still at least the new deadline, so MTIP stays 1 and the hart traps again.
> 2. The second handler stores 7,000,000 and returns at 7,602,000, again past the deadline, so a third interrupt follows.
> 3. The third handler stores 8,000,000, which is greater than 7,603,000, and MTIP falls. The hart took 3 interrupts back to back, and the deadline is back on the original grid at 8,000,000.
> 4. To catch up in one interrupt, the handler counts the whole intervals that have passed since the old deadline $D$ and skips them:
>
>    $$
>    \begin{aligned}
>    k &= \left\lfloor \frac{\texttt{mtime} - D}{I} \right\rfloor + 1,\\
>    D' &= D + k I.
>    \end{aligned}
>    $$
>
>    Here $k = \lfloor 2{,}600{,}000 / 1{,}000{,}000 \rfloor + 1 = 3$, so one interrupt stores 8,000,000. A kernel that keeps time by counting ticks adds $k = 3$ to its count instead of 1.
