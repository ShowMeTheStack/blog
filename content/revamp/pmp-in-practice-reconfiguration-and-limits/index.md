---
title: "PMP in Practice: Context Switches, Entry Budgets, Area and Fault-Resilient Reconfiguration"
slug: "pmp-in-practice-reconfiguration-and-limits"
date: "2026-12-23"
updated: "2026-12-23"
description: "The PMP rules are settled; this chapter is about living with them. It counts what a context switch has to write and what that costs in cycles, finds the window in which the configuration is half old and half new, budgets the sixteen entries for a monitor, an RTOS and a boot ROM, prices the entries in silicon, and explains two answers to the costs: a hardware snapshot engine and the S-mode PMP."
tags: [hardware-security, risc-v, pmp, context-switch, isolation, fault-injection, spmp, area]
series: "Hardware Security"
series_order: 31
teaches: [hws-pmp-switch-cost, hws-pmp-entry-budget, hws-pmp-snapshot-reconfiguration, hws-spmp-proposal]
mentions: [hws-compartment-switch-cost, hws-area-scaling-of-checkers]
prerequisites: [smepmp-machine-mode-lockdown, synthesis-cost-and-fpga-flows]
merged_from: []
---

Three earlier chapters settled what a PMP entry means: [how an entry is encoded](/riscv-pmp), [which entry decides and when a partial match fails](/pmp-as-a-security-boundary#rules), and [how Smepmp makes machine mode obey the rules](/smepmp-machine-mode-lockdown#mml). This chapter is about using PMP in a running system, where the rules meet three limits: time, count and area. Every switch between tasks or enclaves rewrites entries, and a rewrite is a sequence of control and status register writes that takes cycles and, for a moment, leaves the configuration half old and half new. A core has at most sixteen entries in practice, and a monitor, an operating system and a boot ROM all want some. And every entry is comparators and flip-flops that the chip pays for whether the entry is used or not.

The chapter measures each limit with a small model or a program, then looks at two answers: a hardware snapshot engine that restores a whole configuration in one cycle and checks it for faults, and the S-mode PMP, which moves the same mechanism down one privilege level.

**Prerequisites:** [Smepmp](/smepmp-machine-mode-lockdown) for locked entries and the boot order, and [synthesis cost](/synthesis-cost-and-fpga-flows) for the kGE unit and how a protection unit's area grows with its regions. The compartment-switch costs of MPU designs, and the instruction count of a PMP switch on a small core, are in [the isolation primitives chapter](/isolation-primitives-mpu-pmp-mmu#switch-cost).

## What a switch has to write {#csr-writes}

A PMP entry is one address register, `pmpaddr`, and one 8-bit configuration byte. The bytes are packed into the `pmpcfg` registers, as [the RISC-V PMP chapter](/riscv-pmp#csrs) showed: four per register on RV32 (`pmpcfg0` to `pmpcfg15` for 64 entries) and eight per register on RV64, where only the even-numbered `pmpcfg0`, `pmpcfg2` and so on exist. The specification says the packing is there to make context switches cheaper, and this section counts how much it helps.

Suppose a task's view of memory is $N$ entries, and the scheduler installs it from a table in the task's control block. Each entry needs its own `pmpaddr` write, and the configuration bytes need one write per `pmpcfg` register they fall in:

$$
\begin{aligned}
\text{writes}(N) &= N + \left\lceil \frac{N}{4} \right\rceil \text{ on RV32},\\
\text{writes}(N) &= N + \left\lceil \frac{N}{8} \right\rceil \text{ on RV64}.
\end{aligned}
$$

For a full set of 16 entries that is $16 + 4 = 20$ writes on RV32 and $16 + 2 = 18$ on RV64. A CSR write takes its value from a general register, so each write is preceded by a load (or by the two instructions that build a 32-bit constant), which doubles the count: 40 instructions for 16 entries on RV32. Larmann and colleagues, whose snapshot engine is the subject of a later section, report exactly 40 instructions for the 16-region rewrite in their real-time kernel.

![Sixteen PMP entries drawn as a column of address registers pmpaddr0 to pmpaddr15 on the left and, on the right, the four RV32 configuration registers pmpcfg0 to pmpcfg3, each holding four one-byte fields. An arrow from a table in memory leads to each column; a count below reads 16 + 4 = 20 CSR writes, 40 instructions with the loads. A smaller panel for RV64 shows two pmpcfg registers holding eight bytes each, 16 + 2 = 18 writes.](figures/csr-layout.svg)

*Figure 1. The registers a full rewrite of 16 entries has to write, on RV32 and RV64.*

A TOR entry adds a subtlety that will matter in the window section: its lower bound is the previous entry's address register, so a region defined by two TOR entries costs two address writes even though one of them belongs to an entry whose own configuration may be OFF.

<Quiz id="q1" />

## Cycles on a small core {#cycles}

An instruction count is the first step towards a cycle count, and the second step depends on the core. On Ibex, the small in-order core that OpenTitan uses (two pipeline stages by default, three with the writeback stage that OpenTitan's configuration enables), a CSR instruction issues in one cycle, but every CSR write except to `mscratch` and `mepc` flushes the pipeline so that a changed PMP rule applies to the very next fetch. The instruction after a `csrw` is therefore fetched again, which costs about as much as a taken jump. The model below charges 3 cycles per CSR write (one to issue, two to refetch with an instruction memory that answers in one cycle) and 2 cycles per load, and it is a model: a real core with caches and a slower memory will differ, as the next paragraph shows.

```python id="switch-model"
CFG_PER_CSR = {'RV32': 4, 'RV64': 8}   # pmpcfg bytes packed per CSR
LOAD, CSRW = 2, 3                        # cycles: a load with a one-cycle
                                         # memory; a CSR write plus the
                                         # two-cycle refetch after it


def rewrite(n, xlen):
    """CSR writes to install N entries from a table in memory."""
    return n + ceil(n / CFG_PER_CSR[xlen])


def toggle(n, xlen):
    """pmpcfg writes to switch between two preset tasks of N entries each."""
    return ceil(2 * n / CFG_PER_CSR[xlen])


def cycles(writes):
    return writes * (LOAD + CSRW)        # one load and one csrw per write
```

The program prints the cost of the three strategies this chapter compares: rewriting every entry, toggling entries that were set up in advance (the next section), and restoring a hardware snapshot (the section after the budgets).

```text id="switch-model-out"
entries  rewrite RV32  rewrite RV64  toggle RV32  snapshot
         writes cycles  writes cycles  writes cycles  cycles
      4       5     25       5     25       2     10       5
      8      10     50       9     45       4     20       5
     12      15     75      14     70       -      -       5
     16      20    100      18     90       -      -       5
instructions for a 16-entry rewrite on RV32: 40
```

<details><summary>Full program</summary>

```python title="switch_cost.py"
# A model of what a PMP context switch costs, for N entries per task.
# Three strategies: rewrite every entry, toggle preset entries through
# their pmpcfg bytes, or restore a hardware snapshot. Instructions are
# counted exactly; cycles come from a small in-order core model whose
# assumptions are stated below. The script prints a table and draws
# figures/switch-cost.svg.
from math import ceil

CFG_PER_CSR = {'RV32': 4, 'RV64': 8}   # pmpcfg bytes packed per CSR
LOAD, CSRW = 2, 3                        # cycles: a load with a one-cycle
                                         # memory; a CSR write plus the
                                         # two-cycle refetch after it


def rewrite(n, xlen):
    """CSR writes to install N entries from a table in memory."""
    return n + ceil(n / CFG_PER_CSR[xlen])


def toggle(n, xlen):
    """pmpcfg writes to switch between two preset tasks of N entries each."""
    return ceil(2 * n / CFG_PER_CSR[xlen])


def cycles(writes):
    return writes * (LOAD + CSRW)        # one load and one csrw per write


print('entries  rewrite RV32  rewrite RV64  toggle RV32  snapshot')
print('         writes cycles  writes cycles  writes cycles  cycles')
for n in (4, 8, 12, 16):
    w32, w64 = rewrite(n, 'RV32'), rewrite(n, 'RV64')
    t32 = toggle(n, 'RV32') if 2 * n <= 16 else None
    tog = f'{t32:>6} {cycles(t32):>6}' if t32 else '     -      -'
    print(f'{n:>7}  {w32:>6} {cycles(w32):>6}  {w64:>6} {cycles(w64):>6}'
          f'  {tog}  {cycles(1):>6}')
print(f'instructions for a 16-entry rewrite on RV32: {2 * rewrite(16, "RV32")}')
```

The rest of the file draws Figure 2 from the same functions.

</details>

![Line plot of model cycles against entries per task. Rewriting on RV32 rises in steps to 100 cycles at 16 entries and rewriting on RV64 to 90; toggling preset entries rises from 5 to 20 cycles at 8 entries and stops there, because two tasks of more than 8 entries do not fit in 16; a snapshot restore is a flat line at 5 cycles.](figures/switch-cost.svg)

*Figure 2. Model cycles of a switch for the three strategies, drawn by the program.*

Measured numbers run higher than the model. Larmann and colleagues measured the 40-instruction rewrite on a CV32E40S, a four-stage core with 8 kB caches that answer in two cycles and a main memory 30 cycles away: 283 cycles, about 7 cycles per instruction. The paper gives no breakdown. On that core a write to a PMP register alone takes 4 cycles, a load occupies two stages, and any miss waits on the 30-cycle memory, so the model's 5 cycles per load-and-write pair is the floor for a two-stage core with a one-cycle memory and no more. A whole context switch (save the registers, pick the next task, rewrite the PMP, restore the registers) took 757 cycles on their kernel, so the PMP rewrite was $283 / 757 = 37\%$ of the switch.

<Quiz id="q2" />

## Cheaper switches without new hardware {#toggle}

If the entries of two tasks can live in the PMP at the same time, a switch does not have to move any address. Set both tasks' entries up once, with the idle task's entries switched OFF in their `pmpcfg` bytes, and switch by rewriting the configuration bytes alone: the outgoing task's bytes go to OFF and the incoming task's bytes to their address mode. On RV32, entries 0 to 3 share `pmpcfg0`, so two small tasks whose entries all sit in those four slots switch with a single CSR write. Keystone, whose table [the boundary chapter](/pmp-as-a-security-boundary#monitor) described, switches this way: an enclave's region is turned on and the operating system's default entry turned off at enclave entry, and the reverse at exit, so the switch touches configuration bytes only, while creating or destroying an enclave is the rare operation that writes addresses.

The price is entries. A toggled task keeps its entries while it is idle, so $k$ tasks of $n$ entries each need $kn$ entries at once (where [the isolation primitives chapter](/isolation-primitives-mpu-pmp-mmu#switch-cost) let $N$ count the whole table, here it counts the entries of one task), and the model's toggle line in Figure 2 stops at 8 entries per task for that reason. The program below runs both strategies on QEMU's 32-bit `virt` machine in machine mode, with two user-mode tasks A and B that each own one 4 KiB data page, a shared code page the user-mode probes execute from, and fourteen filler entries so that the rewrite really moves sixteen entries. It counts the instructions of each switch sequence by subtracting two labels, then performs each switch and lets user mode read both data pages. The plain rewrite is 40 instructions; a safer variant that first switches every entry OFF, so that the entries are OFF while their addresses move, is 44; the toggle is 2.

```asm id="switch-asm"
rewrite_safe:                           # the rewrite, after switching every entry off
        csrw pmpcfg0, zero
        csrw pmpcfg1, zero
        csrw pmpcfg2, zero
        csrw pmpcfg3, zero
rewrite:                                # a0 = 16 pmpaddr values, then 4 pmpcfg words
        lw   t0, 0(a0)
        csrw pmpaddr0, t0
        lw   t0, 4(a0)
        csrw pmpaddr1, t0
        # pmpaddr2 to pmpaddr15 and the four pmpcfg words follow the same pattern: 36 more instructions
rewrite_end:
        ret
toggle:                                 # a1 = the one pmpcfg0 word that selects the task
        lw   t0, 0(a1)
        csrw pmpcfg0, t0
toggle_end:
        ret
```

```text id="switch-out"
plain rewrite of 16 entries:        40 instructions
rewrite with entries switched off:  44 instructions
toggle inside pmpcfg0:              2 instructions
rewritten for A: U reads A data ok, U reads B data mcause 5
rewritten for B: U reads A data mcause 5, U reads B data ok
toggled to A:    U reads A data ok, U reads B data mcause 5
toggled to B:    U reads A data mcause 5, U reads B data ok
```

The isolation is the same each time: the running task reads its own page and gets a load access fault, cause 5, on the other task's page. QEMU is not a cycle model, so the program counts instructions and leaves cycles to the model above. On any implementation with page-based virtual memory the specification requires one `sfence.vma` after the PMP writes, because translations and the PMP checks made for them may be cached, so each sequence is one instruction longer there ([the fence rule](/pmp-as-a-security-boundary#paging)). QEMU's virt machine has paging, and the program gets away without the fence only because QEMU discards its cached translations whenever a PMP register is written.

<details><summary>Full program</summary>

```asm title="switch.S"
# Two U-mode tasks, A and B, on QEMU's 32-bit virt machine, run in M mode
# with no firmware. The program counts the instructions of three ways to
# switch the PMP from one task to the other, then performs each switch and
# lets U mode probe both tasks' data pages, so the output shows that every
# way gives the same isolation. QEMU is not a cycle model, so only
# instructions are counted (as the difference of two labels, all
# instructions being 4 bytes wide).
        .equ UART, 0x10000000
        .equ RAM, 0x8010 << 16          # RAM above the program image
        .equ ADATA, RAM                 # task A's data page
        .equ BDATA, RAM + 0x1000        # task B's data page
        .equ SPARE, RAM + 0x2000        # 14 more 4 KiB pages, used as filler entries
        .equ NAPOT4K, 0x1ff             # NAPOT encoding of a 4 KiB region
        .equ CFG_X,  0x1c               # NAPOT, X
        .equ CFG_RW, 0x1b               # NAPOT, R W
        .equ CFG_NONE, 0x18             # NAPOT, no permission

        .option norvc
        .option norelax
        .section .text.init
        .globl _start
_start:
        la   t0, trap
        csrw mtvec, t0
        la   sp, _stack_top
        call build_tables

        la   a0, m_full                 # 1. the plain rewrite of all 16 entries
        la   a1, rewrite
        la   a2, rewrite_end
        call count
        la   a0, m_safe                 # 2. entries switched off first
        la   a1, rewrite_safe
        la   a2, rewrite_end
        call count
        la   a0, m_toggle               # 3. one pmpcfg write
        la   a1, toggle
        la   a2, toggle_end
        call count

        la   a0, table_a                # switch to A by rewriting, then probe
        call rewrite
        la   a0, m_task_a
        call probe_both
        la   a0, table_b
        call rewrite
        la   a0, m_task_b
        call probe_both

        la   a0, table_t                # preset both tasks' entries, then toggle
        call rewrite_safe
        la   a1, cfg_t_a
        call toggle
        la   a0, m_tog_a
        call probe_both
        la   a1, cfg_t_b
        call toggle
        la   a0, m_tog_b
        call probe_both
        j    pass

# ---- the three switch sequences --------------------------------------------
rewrite_safe:                           # the rewrite, after switching every entry off
        csrw pmpcfg0, zero
        csrw pmpcfg1, zero
        csrw pmpcfg2, zero
        csrw pmpcfg3, zero
rewrite:                                # a0 = 16 pmpaddr values, then 4 pmpcfg words
        lw   t0, 0(a0)
        csrw pmpaddr0, t0
        lw   t0, 4(a0)
        csrw pmpaddr1, t0
        # pmpaddr2 to pmpaddr15 and the four pmpcfg words follow the same pattern: 36 more instructions
        lw   t0, 8(a0)
        csrw pmpaddr2, t0
        lw   t0, 12(a0)
        csrw pmpaddr3, t0
        lw   t0, 16(a0)
        csrw pmpaddr4, t0
        lw   t0, 20(a0)
        csrw pmpaddr5, t0
        lw   t0, 24(a0)
        csrw pmpaddr6, t0
        lw   t0, 28(a0)
        csrw pmpaddr7, t0
        lw   t0, 32(a0)
        csrw pmpaddr8, t0
        lw   t0, 36(a0)
        csrw pmpaddr9, t0
        lw   t0, 40(a0)
        csrw pmpaddr10, t0
        lw   t0, 44(a0)
        csrw pmpaddr11, t0
        lw   t0, 48(a0)
        csrw pmpaddr12, t0
        lw   t0, 52(a0)
        csrw pmpaddr13, t0
        lw   t0, 56(a0)
        csrw pmpaddr14, t0
        lw   t0, 60(a0)
        csrw pmpaddr15, t0
        lw   t0, 64(a0)
        csrw pmpcfg0, t0
        lw   t0, 68(a0)
        csrw pmpcfg1, t0
        lw   t0, 72(a0)
        csrw pmpcfg2, t0
        lw   t0, 76(a0)
        csrw pmpcfg3, t0
rewrite_end:
        ret

toggle:                                 # a1 = the one pmpcfg0 word that selects the task
        lw   t0, 0(a1)
        csrw pmpcfg0, t0
toggle_end:
        ret

# ---- the tables ---------------------------------------------------------------
build_tables:                           # fill table_a, table_b and table_t in RAM
        la   t0, table_a
        la   t1, table_b
        la   t2, table_t
        la   t3, upage                  # entry 0: the U-mode code page, X only
        srli t3, t3, 2
        ori  t3, t3, NAPOT4K
        sw   t3, 0(t0)
        sw   t3, 0(t1)
        sw   t3, 0(t2)
        li   t3, (ADATA >> 2) | NAPOT4K # entry 1: A's data (B's data in table_b)
        sw   t3, 4(t0)
        sw   t3, 4(t2)
        li   t4, (BDATA >> 2) | NAPOT4K
        sw   t4, 4(t1)
        li   t3, (SPARE >> 2) | NAPOT4K # entries 2..15: 14 filler pages, no permission
        li   t5, 8
1:      add  t4, t0, t5
        sw   t3, 0(t4)
        add  t4, t1, t5
        sw   t3, 0(t4)
        add  t4, t2, t5
        sw   t3, 0(t4)
        addi t3, t3, 0x400              # next 4 KiB page
        addi t5, t5, 4
        li   t6, 64
        blt  t5, t6, 1b
        li   t4, (BDATA >> 2) | NAPOT4K
        sw   t4, 8(t2)                  # table_t entry 2: B's data
        li   t3, (CFG_NONE << 24) | (CFG_NONE << 16) | (CFG_RW << 8) | CFG_X
        sw   t3, 64(t0)                 # pmpcfg0: entries 0 and 1 on, 2 and 3 filler
        sw   t3, 64(t1)
        li   t3, (CFG_NONE << 24) | (CFG_NONE << 16) | (CFG_NONE << 8) | CFG_NONE
        sw   t3, 68(t0)                 # pmpcfg1..3: filler
        sw   t3, 72(t0)
        sw   t3, 76(t0)
        sw   t3, 68(t1)
        sw   t3, 72(t1)
        sw   t3, 76(t1)
        sw   t3, 68(t2)
        sw   t3, 72(t2)
        sw   t3, 76(t2)
        li   t3, (CFG_NONE << 24) | (CFG_RW << 8) | CFG_X
        sw   t3, 64(t2)                 # table_t: A on, B off
        la   t4, cfg_t_a
        sw   t3, 0(t4)
        li   t3, (CFG_NONE << 24) | (CFG_RW << 16) | CFG_X
        la   t4, cfg_t_b                # B on, A off
        sw   t3, 0(t4)
        ret

# ---- counting and probing --------------------------------------------------
count:                                  # print a0 (label), then (a2 - a1) / 4
        mv   s2, ra
        call puts
        sub  a1, a2, a1
        srli a1, a1, 2
        call putdec
        la   a0, m_instr
        call puts
        mv   ra, s2
        ret

probe_both:                             # print a0, then U reads A's and B's page
        mv   s3, ra
        call puts
        la   a0, m_reads_a
        call puts
        li   a0, ADATA
        call uread
        la   a0, m_reads_b
        call puts
        li   a0, BDATA
        call uread
        call newline
        mv   ra, s3
        ret

uread:                                  # U mode loads from a0; prints ok or the cause
        mv   s1, ra
        li   t0, 3 << 11
        csrc mstatus, t0                # MPP = U
        la   t0, upage
        csrw mepc, t0
        mret
        .balign 4
trap:   csrr s4, mcause
        li   t0, 8                      # ecall from U: the load worked
        bne  s4, t0, 1f
        la   a0, m_ok
        call puts
        j    2f
1:      la   a0, m_cause
        call puts
        mv   a1, s4
        call putdec
2:      mv   ra, s1
        ret

putc:   li   t0, UART
        sb   a1, 0(t0)
        ret

puts:                                   # print the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

putdec:                                 # print a1 in decimal (a1 < 1000)
        li   t0, UART
        li   t2, 100
        li   t3, 0
1:      li   t4, 0
2:      blt  a1, t2, 3f
        sub  a1, a1, t2
        addi t4, t4, 1
        j    2b
3:      bnez t4, 4f
        bnez t3, 4f
        li   t5, 1
        beq  t2, t5, 4f
        j    5f
4:      li   t3, 1
        addi t4, t4, '0'
        sb   t4, 0(t0)
5:      li   t5, 10
        beq  t2, t5, 6f
        li   t5, 1
        beq  t2, t5, 7f
        li   t2, 10
        j    1b
6:      li   t2, 1
        j    1b
7:      ret

newline:
        li   t0, UART
        li   t1, '\n'
        sb   t1, 0(t0)
        ret

        .balign 4096
upage:  lw   t0, 0(a0)                  # the U-mode code: one load, then ecall
        ecall
        .balign 4096

        .include "exit.S"

        .section .rodata
m_full:    .asciz "plain rewrite of 16 entries:        "
m_safe:    .asciz "rewrite with entries switched off:  "
m_toggle:  .asciz "toggle inside pmpcfg0:              "
m_instr:   .asciz " instructions\n"
m_task_a:  .asciz "rewritten for A: "
m_task_b:  .asciz "rewritten for B: "
m_tog_a:   .asciz "toggled to A:    "
m_tog_b:   .asciz "toggled to B:    "
m_reads_a: .asciz "U reads A data "
m_reads_b: .asciz ", U reads B data "
m_ok:      .asciz "ok"
m_cause:   .asciz "mcause "

        .section .bss
        .balign 4
table_a: .space 80
table_b: .space 80
table_t: .space 80
cfg_t_a: .space 4
cfg_t_b: .space 4
```

</details>

## The inconsistent window {#window}

Between the first and the last CSR write of a rewrite, the PMP holds a mixture: some entries already describe the incoming task, the rest still describe the outgoing one, and a TOR entry whose lower bound (the previous entry's address) has already been written while its own upper bound has not covers whatever lies between the next task's stack start and the previous task's stack end: nothing, if the new stack sits above the old one, or both stacks and everything between them if it sits below, a region no task was ever granted. Figure 3 draws the window for a 40-instruction rewrite of sixteen entries, with the stale addresses in grey.

![A horizontal timeline of the 40 instructions of a plain rewrite, from the first load to the last pmpcfg write. Above it, sixteen small boxes for the entries turn from grey (old task) to green (new task) one by one as the pmpaddr writes pass; the configuration bytes turn last. A bracket marks the whole span as the inconsistent window. A callout below the timeline describes a TOR pair in the middle of the window: lower bound new, the next task's stack start; upper bound old, the previous task's stack end, so that, when the new stack lies below the old one, it covers both stacks and the gap between them, a region no task was granted.](figures/window.svg)

*Figure 3. During a rewrite the entries are a mixture of old and new, and a TOR pair can briefly cover both tasks' stacks at once.*

In normal operation nobody can exploit the window: the rewrite runs in machine mode with interrupts off, and user code only runs again after the last write. The window matters in two other cases. One is a machine-mode interrupt handler that is allowed to run during the rewrite and returns to user mode; the fix is to keep interrupts masked across the sequence, which real-time kernels do anyway. The other is a fault. [The fault-injection part of this course](/faults-against-pmp-and-isolation) treats glitches that skip an instruction; here it is enough to ask what a single skipped instruction does to the switch from task A to task B. The model below writes the matching rules for NA4 and TOR, lays out two tasks the way a small real-time kernel might (a shared region in entries 0 and 1, each task's stack in entries 2 and 3 as an NA4 lower bound and a TOR upper bound, its code in entries 4 and 5), and skips each instruction of that six-entry rewrite in turn: a load and a write for each of the six address registers and for the two configuration words, 16 instructions, against the 40 of the full sixteen-entry rewrite. A skip counts as a successful attack only if task B can still execute its code and write its stack, because a task that faults at once never gets to read anything.

```python id="skip-model"
def allowed(entries, addr, perm):
    """Lowest-numbered matching entry decides; no match denies U mode."""
    for i, (top, mode, perms) in enumerate(entries):
        if mode == NA4 and top <= addr < top + 4:
            return perm in perms
        if mode == TOR and (entries[i - 1][0] if i else 0) <= addr < top:
            return perm in perms
    return False


def rewrite(old, new, skip):
    """Run the 16 instructions (lw, csrw per entry; lw, csrw per cfg word),
    skipping instruction number `skip`; return the resulting entries."""
    entries, t0, pc = list(old), 0, 0        # t0 holds 0 before the sequence
    for i in range(6):
        for op in ('lw', 'csrw'):
            if pc != skip:
                if op == 'lw':
                    t0 = new[i][0]
                else:
                    entries[i] = (t0, entries[i][1], entries[i][2])
            pc += 1
```

```text id="skip-out"
skip  4 (lw pmpaddr2  ): secret exposed
skip  5 (csrw pmpaddr2): secret exposed
skip  6 (lw pmpaddr3  ): B cannot run
skip  7 (csrw pmpaddr3): B cannot run
skip  8 (lw pmpaddr4  ): secret safe
2 of 16 single skips expose the secret
```

Two of the sixteen skips expose A's secret, and both hit entry 2, the lower bound of the stack region. Skipping the `csrw` leaves A's stack start in `pmpaddr2`, so B's TOR entry 3 covers everything from A's stack start to B's stack end. Skipping the `lw` is subtler: the register still holds the value loaded for `pmpaddr1`, the end of the shared region, so the stack region now starts there and again includes A's stack. Skipping either instruction of entry 3 leaves B without a usable stack, so B faults before it can read anything, and the other skips change nothing that matters to the secret (skipping the load for entry 4, for example, lets B execute A's code, which this model does not count). Larmann and colleagues ran the same experiment exhaustively on their kernel: of the 40 instructions of the 16-region rewrite, skipping 2 opened the attack, and in the task-creation sequence a single skip did.

<details><summary>Full program</summary>

```python title="skip_model.py"
# Which single skipped instruction, during a PMP rewrite from task A to
# task B, lets B read A's secret? A model of the TOR and NA4 matching rules
# and of the 16-instruction rewrite of a six-entry configuration.
OFF, TOR, NA4 = 0, 1, 2
PAGE = 0x1000
SHARED = 0x8000 << 16                    # the shared region, then the stacks and code
A_STACK, B_STACK, A_CODE, B_CODE = (SHARED + 2 * PAGE, SHARED + 3 * PAGE,
                                    SHARED + 4 * PAGE, SHARED + 5 * PAGE)
SECRET = A_STACK + 0x800                 # a word in A's stack


def config(stack, code):
    """(pmpaddr, mode, perms) for entries 0..5 of one task; cfg words shared."""
    return [(SHARED, OFF, ''), (SHARED + PAGE, TOR, 'rwx'),
            (stack, NA4, 'rw'), (stack + PAGE, TOR, 'rw'),
            (code, NA4, 'x'), (code + PAGE, TOR, 'x')]


def allowed(entries, addr, perm):
    """Lowest-numbered matching entry decides; no match denies U mode."""
    for i, (top, mode, perms) in enumerate(entries):
        if mode == NA4 and top <= addr < top + 4:
            return perm in perms
        if mode == TOR and (entries[i - 1][0] if i else 0) <= addr < top:
            return perm in perms
    return False


def rewrite(old, new, skip):
    """Run the 16 instructions (lw, csrw per entry; lw, csrw per cfg word),
    skipping instruction number `skip`; return the resulting entries."""
    entries, t0, pc = list(old), 0, 0        # t0 holds 0 before the sequence
    for i in range(6):
        for op in ('lw', 'csrw'):
            if pc != skip:
                if op == 'lw':
                    t0 = new[i][0]
                else:
                    entries[i] = (t0, entries[i][1], entries[i][2])
            pc += 1
    for word in (0, 1):                  # the cfg words: identical for A and B
        for op in ('lw', 'csrw'):
            pc += 1
    return entries


A, B = config(A_STACK, A_CODE), config(B_STACK, B_CODE)
names = [f'{op} {reg}' for reg in [f'pmpaddr{i}' for i in range(6)] + ['pmpcfg0', 'pmpcfg1']
         for op in ('lw', 'csrw')]
wins = 0
for skip in range(16):
    e = rewrite(A, B, skip)
    runs = allowed(e, B_CODE, 'x') and allowed(e, B_STACK + 0x10, 'w')
    leak = allowed(e, SECRET, 'r')
    verdict = 'secret exposed' if runs and leak else (
        'B cannot run' if not runs else 'secret safe')
    wins += runs and leak
    print(f'skip {skip:>2} ({names[skip]:<13}): {verdict}')
print(f'{wins} of 16 single skips expose the secret')
```

</details>

The ordering rule that follows is the one the safe rewrite in the switch program uses: switch the entries OFF before moving addresses, and switch them on last. An interrupt handler that returns to user mode in the middle of the sequence then finds a task with no permissions, which faults rather than leaks. Against a skipped instruction this order does nothing, because the final configuration write turns a stale address back on: the model above already writes the configuration last and still finds the two dangerous skips. The software answer is to write each register, read it back and compare it with a second copy, as the snapshot engine's initialisation routine does; the engine itself is the hardware answer.

<Quiz id="q3" />

## Entry budgets {#entry-budget}

The specification allows an implementation 0, 16 or 64 entries, and the cores this course uses have at most 16: Ibex offers 1 to 16 with a default of 4, QEMU's `virt` machine has 16, and the Rocket core defaults to 8. Every layer of software wants some, and the budget decides which switching strategy is even possible. Four real layouts:

- **A monitor with enclaves (Keystone).** As [the boundary chapter](/pmp-as-a-security-boundary#monitor) described, at boot the security monitor takes the first entry, highest priority, for its own code and data with no permissions for lower modes, and the last entry, lowest priority, for all of memory with every permission, so the operating system has access to anything no other entry covers. Each enclave then needs one entry for its private memory and one for the buffer it shares with the host. With 16 entries, $(16 - 2) / 2 = 7$ enclaves can exist at once; with Rocket's 8 entries, 3. The free entries, and nothing else, bound the number of concurrent enclaves; [the Keystone chapter](/riscv-enclaves-keystone-and-penglai#scaling) follows the consequences.
- **A real-time kernel with TOR pairs.** A kernel that spends 2 entries on the shared region and 4 on each task (the layout of the window section: an NA4 and a TOR entry for the stack, the same for the code) can preset at most $(16 - 2) / 4 = 3$ tasks for toggling with 16 entries, and a kernel with more tasks must rewrite on every switch. The same regions as NAPOT entries cost 1 each: 2 shared plus 2 per task, which presets 7 tasks.
- **A boot ROM (OpenTitan).** The ROM locks entries 1, 2, 5, 11, 14 and 15 (its own text and data, flash, the device registers, a stack guard and RAM), uses entries 0 and 10 as the lower bounds of two TOR regions, and adds entries 3 and 4 for the next stage's text once its signature has been checked. Eight entries are taken at boot and ten by the time the second stage runs, and locked entries stay until reset, so every later layer shares the remaining six.
- **A separation kernel (MultiZone).** [MultiZone](/microcontroller-tees#pmp-monitor) runs up to 4 zones with up to 8 memory-mapped resources each, which would be 32 regions if all were resident, so it rewrites the PMP on each zone switch instead.

![Four horizontal bars, each 16 cells wide for the 16 PMP entries. Keystone: one cell for the monitor, fourteen cells in seven pairs for enclaves, one cell for the operating system default. RTOS with TOR pairs: two shared cells, three groups of four task cells, two unused cells. OpenTitan ROM: ten cells drawn at their entry positions, the locked entries 1, 2, 5, 11, 14 and 15 in orange, entries 0, 3 and 10 as TOR bounds and entry 4 for the next stage's text in a paler orange, and six free. The legend reads: also set by the boot ROM. MultiZone: four zones of eight resources drawn as 32 cells, extending past the 16-cell line.](figures/budgets.svg)

*Figure 4. How four software layers spend the sixteen entries.*

What happens when the entries run out depends on the layer. A compiler-driven compartmentaliser merges regions: ACES (USENIX Security 2018), the Armv7-M design of [the isolation primitives chapter](/isolation-primitives-mpu-pmp-mmu#compartments), has four of its eight MPU regions left for data and peripherals and merges regions until each compartment fits, at the price of giving compartments access to memory they do not use. A monitor refuses the request. A kernel rewrites on every switch and pays the cycles of Figure 2. And a platform designer asks for more domains than any region table offers: Pinto and colleagues (a 2024 preprint on automotive microcontrollers) estimate 16, 43 and 82 isolated partitions for small, medium and large configurations, counting every core, privilege level and DMA channel, against the 32 world identifiers that [WorldGuard](/worldguard-and-world-ids) allows and the 16 entries of a PMP. DMA engines and other bus initiators are checked by an [IOPMP](/iopmp-protection-for-bus-initiators), which has its own entry budget.

<Quiz id="q4" />

## What the entries cost in silicon {#area}

Each entry is a set of comparators against the access address, a decoder for its address mode, 38 flip-flops of state (32 address bits and the 6 configuration bits that are not fixed to zero on RV32), and one stage of the priority chain, so the area grows linearly with the count. [The synthesis chapter](/synthesis-cost-and-fpga-flows#scaling) fits that line for a toy bounds unit, and [the PMP unit lab](/lab-pmp-checker-in-systemverilog#cost) measures it in Yosys cells for 4, 8 and 16 entries. The production numbers come from Riedel and colleagues at lowRISC (a 2025 preprint), who synthesised Ibex for the open FreePDK45 process: a 16-region PMP with Smepmp grew the core from 57.3 to 81.4 kGE, an increase of $81.4 - 57.3 = 24.1$ kGE or 42%, made of a 17.5 kGE PMP block and a control-and-status-register block that grew from 7.4 to 13.7 kGE to hold the entries. Spread evenly, that is $24.1 / 16 \approx 1.5$ kGE per region, and a 4-region Ibex would pay about 6 kGE.

The storage share is what a snapshot engine multiplies. On RV32 an entry is 40 bits of configuration, 32 of address and 8 of configuration byte, so 16 entries are 640 bits. A snapshot engine that holds 8 full configurations stores $8 \times 640 = 5120$ bits, eight times the state of the PMP itself, and keeps it in SRAM rather than in flip-flops because SRAM cells are far smaller. Larmann and colleagues price it in their 40 nm process at 0.242 µm² per SRAM cell times a factor of 1.4 for the surrounding logic: $5120 \times 0.242 \times 1.4 \approx 1735$ µm², or 0.0017 mm², against a core area of 0.0612 mm² with 16 regions, so the slots themselves are under 3% of the core and the rest of the engine's cost is logic.

<Quiz id="q5" />

## The snapshot engine {#snapshot-engine}

In 2026 Larmann, Aljuffri, Marotzke, Garza, Hamdioui and Taouil (TU Delft, KACST and NXP; Design, Automation and Test in Europe) proposed the PMP Snapshot Engine, a small unit inside the CSR block that answers both the time cost and the fault problem of the rewrite. Their threat model is a user-mode attacker who can also inject faults: flip bits in the PMP registers or in the engine's memory, or skip single instructions during the switch, but who has no control over machine-mode code.

The engine holds slots in a small SRAM. A slot is a snapshot of a complete PMP configuration, all $N$ entries at once, 40 bits each on RV32. Machine mode fills a slot once, when it creates a task or enclave, through a few custom CSRs. A context switch then becomes one write of the slot number: the engine copies the whole slot into the `pmpaddr` and `pmpcfg` registers in a single cycle, so there is no sequence of writes and therefore no inconsistent window and nothing for a skipped instruction to leave half done. While the core runs in user mode the engine also compares the live PMP registers with the active slot every cycle and raises a fault on any difference, so a flipped bit in a `pmpaddr` or `pmpcfg` register is caught before an access can use it.

![Block diagram. On the left, the PMP registers, 16 pmpaddr and 4 pmpcfg. In the middle, the snapshot engine: an SRAM with four slots, each a row holding all entries plus parity bits; a slot-id register chosen by machine mode; a wide one-cycle path from the selected slot into the PMP registers; a comparator fed by the registers and the active slot, active only in user mode; and parity logic on the SRAM. Outputs on the right: a fault signal to the trap logic.](figures/snapshot-engine.svg)

*Figure 5. The snapshot engine: slots in SRAM, a one-cycle restore path, a comparator for the live registers and parity over the slots.*

The slots are memory and memory can be faulted too, so each slot carries two-dimensional parity: the bits are laid out as a grid with one parity bit per row and one or more per column. A code's strength is its minimum distance $D$, the fewest flips that turn one valid word into another valid word, and a code of distance $D$ detects every pattern of up to $D - 1$ flips. Row parity alone has distance 2 and misses any even number of flips; a product of row and column parities has the product of the distances, $2 \times 2 = 4$, so one, two or three flips anywhere are always detected and the smallest pattern that slips through is four flips at the corners of a rectangle, which keeps every row and every column even. The model below lays a 16-entry snapshot out as 16 rows of 40 bits plus a parity row and column, 697 bits in all, counts the rectangles, and then injects random flips.

```python id="parity-model"
def detected(flips):
    """A set of flipped positions goes unnoticed only if every row and
    every column of the (R x C) grid has an even number of flips."""
    rows = [0] * R
    cols = [0] * C
    for pos in flips:
        rows[pos // C] ^= 1
        cols[pos % C] ^= 1
    return any(rows) or any(cols)


print(f'code word: {ROWS}x{COLS} data bits + parity = {N} bits')
rectangles = comb(R, 2) * comb(C, 2)      # the undetectable 4-bit patterns
print(f'undetectable 4-flip patterns: {rectangles} of {comb(N, 4)} '
      f'(probability {rectangles / comb(N, 4):.2e})')
TRIALS = 100000
for k in (1, 2, 3, 4):
    missed = sum(not detected(rng.sample(range(N), k)) for _ in range(TRIALS))
    print(f'{k} random flips: {TRIALS - missed} of {TRIALS} detected')
```

```text id="parity-out"
code word: 16x40 data bits + parity = 697 bits
undetectable 4-flip patterns: 111520 of 9749336290 (probability 1.14e-05)
1 random flips: 100000 of 100000 detected
2 random flips: 100000 of 100000 detected
3 random flips: 100000 of 100000 detected
4 random flips: 99999 of 100000 detected
16 entries, 1 column parity bit(s), distance 4: 691 bits per slot
16 entries, 2 column parity bit(s), distance 8: 712 bits per slot
```

Of the 9.7 billion ways to flip four of the 697 bits, 111,520 form rectangles, a probability of about one in 90,000 for a random four-bit fault, and the seeded run of 100,000 four-flip trials met exactly one of them. The paper adds more parity bits per column and counts the code's distance as the product of the row and column distances, 8 with two column bits and 32 with four; the simulation above models only the single-bit case. The last two lines reproduce the paper's slot sizes. It arranges the 640 bits in blocks of a width $b$ chosen to minimise the parity overhead, $b = \sqrt{\text{width} / N_c}$ for $N_c$ column bits, which gives 691 bits per slot at distance 4 and 712 at distance 8, the values in the paper's table.

<details><summary>Full program</summary>

```python title="parity_sim.py"
# Two-dimensional parity over one stored PMP snapshot: what it detects,
# what it misses, and how many parity bits it costs. The snapshot holds
# 16 entries of 40 bits (a 32-bit pmpaddr and an 8-bit pmpcfg), one entry
# per row. Seeded, so every run prints the same numbers.
import random
from math import comb, isqrt

ROWS, COLS = 16, 40                       # data grid: one row per entry
R, C = ROWS + 1, COLS + 1                 # plus a parity row and column
N = R * C                                 # bits in the code word
rng = random.Random(2026)


def detected(flips):
    """A set of flipped positions goes unnoticed only if every row and
    every column of the (R x C) grid has an even number of flips."""
    rows = [0] * R
    cols = [0] * C
    for pos in flips:
        rows[pos // C] ^= 1
        cols[pos % C] ^= 1
    return any(rows) or any(cols)


print(f'code word: {ROWS}x{COLS} data bits + parity = {N} bits')
rectangles = comb(R, 2) * comb(C, 2)      # the undetectable 4-bit patterns
print(f'undetectable 4-flip patterns: {rectangles} of {comb(N, 4)} '
      f'(probability {rectangles / comb(N, 4):.2e})')
TRIALS = 100000
for k in (1, 2, 3, 4):
    missed = sum(not detected(rng.sample(range(N), k)) for _ in range(TRIALS))
    print(f'{k} random flips: {TRIALS - missed} of {TRIALS} detected')


def slot_bits(width, ncbits):
    """Bits of a slot laid out in blocks of the optimal width b = sqrt(width / ncbits),
    with one parity bit per row and ncbits parity bits per column."""
    b = round((width / ncbits) ** 0.5)
    rows = -(-width // b)
    return width + rows + ncbits * b


for ncbits, d in ((1, 4), (2, 8)):
    print(f'16 entries, {ncbits} column parity bit(s), distance {d}: '
          f'{slot_bits(16 * 40, ncbits)} bits per slot')
```

</details>

**What the paper measured.** The engine was added to the CV32E40S core and run on an FPGA. The PMP rewrite fell from 283 cycles to 12 (one write of the slot number and the instructions around it), and the whole context switch from 757 to 486 cycles, 1.56 times faster. Task creation got slower, from 1,212 to 1,808 cycles, because the engine does not protect the instructions that fill a slot; the paper's initialisation routine writes each register from one copy of the configuration, reads it back and compares it with a second copy, and only then saves the snapshot, so that a skipped write or load is caught by the comparison and a skipped save leaves an empty slot that faults at the first use.

**Faults.** In the fault campaign, run in RTL simulation with 100,000 randomised trials per scenario, random corruption of the PMP registers let the attacking task read the other task's secret in 3.30% of trials on the plain core and in 0.00% with the engine's comparator; corruption of an idle slot succeeded in 3.40% of trials without parity and 0.00% with distance 4 or 8.

**Area.** Synthesised in a 40 nm process at 100 MHz, the core with 16 regions measured 0.0612 mm²; eight slots added 5.4%, parity at distance 4 brought the total to 11.7%, and four column bits (distance 32) to 15.8%. For comparison, duplicating the PMP registers, the shadow-register defence many cores offer, cost 6.4% on the same core and does nothing about skipped instructions.

**Limits.** The engine's comparator only runs in user mode, so a fault while machine mode holds the PMP is caught later, when the task resumes. The parity detects random faults; a coordinated flip of four bits in a rectangle, or a fault in the comparator itself, defeats it, and the authors say so. The slots cost area in proportion to slots times entries, and a system with more tasks than slots is back to filling a slot at each switch. Nothing here helps against attacks that do not touch the configuration: [aliasing](/memory-aliasing-attacks-on-pmp), side channels, and bus initiators the PMP never sees.

<Quiz id="q6" />

## sPMP: the same idea one level down {#spmp}

Everything so far assumed that machine mode owns the PMP and switches it for everyone below. On a system with an operating system in supervisor mode but no MMU, that leaves the operating system unable to isolate its own user tasks without a call into firmware for every switch. The S-mode Physical Memory Protection extension gives supervisor mode its own entries. It was ratified in August 2026 as version 1.0 under three names: `Sspmp` for the entries and rules, `Sspmpen` for a fast switch, and `Smpmpdeleg` for the way machine mode hands entries down.

An sPMP entry is a pair `spmpcfg` and `spmpaddr` with the same address encodings as PMP, from 1 to 64 entries, accessed indirectly through the `siselect` and `sireg` registers rather than through sixty-four named CSRs. Its permission bits carry the lesson of Smepmp from the start: a `U` bit says whether a rule belongs to user mode or to supervisor mode only, a `SHARED` bit marks regions both may use, and an `L` bit lets machine mode lock high-priority entries so that a compromised kernel cannot undo the limits it was given. Checks apply only while paging is off; with `satp` set to a page-table mode, page permissions take over.

The switch cost is addressed directly. `Sspmpen` adds a register `spmpen` with one enable bit per entry (a second register holds the upper bits on RV32), and an entry takes part in matching only when its bit is set and its address mode is on. An operating system with enough entries for all its tasks presets them once and switches with a single write to `spmpen`, which disables the outgoing task's entries and enables the incoming task's in the same cycle: the toggle strategy of this chapter, with one register for all 64 entries instead of a byte per entry spread over `pmpcfg` registers. The specification also states that a TOR entry's lower bound is the preceding address register whether or not that entry is enabled, so a preset TOR pair survives being switched off and on; and because a switch through `spmpen` moves no address, there is no stale lower bound of the kind the window section described. The entry budget returns in a new form with `Smpmpdeleg`, because the hardware entries are shared: machine mode delegates some of the physical entries to supervisor mode, and what it keeps for itself is what is left.

Supervisor domains, the RISC-V answer for systems that do have an MMU and want several isolated supervisor-level worlds, use a memory tracking table instead of entries; that specification was still a draft at version 0.9 in December 2026. The chapters on [Keystone and Penglai](/riscv-enclaves-keystone-and-penglai#pmp-wall) and on [microcontroller TEEs](/microcontroller-tees#pmp-monitor) show both mechanisms in use.

<Quiz id="q7" />

## Exercise: a budget for an RTOS {#exercise}

A real-time kernel on an RV32 core with 16 PMP entries runs four tasks. Each task needs a NAPOT region for its code and a NAPOT region for its data and stack; all tasks share a UART window and a message buffer, two more NAPOT regions. The kernel wants to switch by toggling rather than rewriting.

1. How many entries does the preset layout use?
2. The layout puts the shared regions in entries 0 and 1 and task $i$ in entries $2i + 2$ and $2i + 3$. How many CSR writes does a switch from task A (entries 2 and 3) to task C (entries 6 and 7) take, and how many instructions with the loads?
3. How many tasks could the kernel preset at most, and what does it do with an eighth task?

> [!SOLUTION] Show solution
>
> 1. Two shared regions and two per task:
>
>    $$
>    2 + 4 \times 2 = 10 \text{ entries}.
>    $$
>
> 2. Entries 2 and 3 lie in `pmpcfg0` (entries 0 to 3) and entries 6 and 7 in `pmpcfg1` (entries 4 to 7), so the switch rewrites two configuration registers: 2 CSR writes, 4 instructions with the loads. On RV64 all eight entries share `pmpcfg0`, and the switch is 1 write.
> 3. With 2 entries per task and 2 shared,
>
>    $$
>    \frac{16 - 2}{2} = 7 \text{ tasks}
>    $$
>
>    can be preset. An eighth task needs 18 entries, so one task's entries must be rewritten when it is scheduled: 2 address writes and 1 configuration write, 3 CSR writes, still far below the 20 of a full rewrite, and with the window that section described.

The [next chapter](/lab-pmp-model-and-qemu#model) is a lab: it writes the matching rules as a Python model and checks the model access by access against QEMU.

<Quiz id="q8" />

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, the Physical Memory Protection section (CSR layout, 0, 16 or 64 entries, the packing of the configuration bytes).
- *RISC-V S-level Physical Memory Protection (SPMP)*, version 1.0, ratified August 2026: the `Sspmp`, `Sspmpen` and `Smpmpdeleg` extensions.
- C. Larmann, A. Aljuffri, A. Marotzke, A. Garza, S. Hamdioui and M. Taouil, "The PMP Snapshot Engine: Fast and Fault-Resilient PMP Reconfiguration for RISC-V", Design, Automation and Test in Europe (DATE), 2026.
- D. Lee, D. Kohlbrenner, S. Shinde, K. Asanović and D. Song, "Keystone: An Open Framework for Architecting Trusted Execution Environments", EuroSys 2020, and the Keystone documentation.
- S. Riedel, M. van der Maas, J. Thomson, A. Kurth and P. Vogel, "Area Comparison of CHERIoT and PMP in Ibex", preprint, 2025.
- A. A. Clements, N. S. Almakhdhub, S. Bagchi and M. Payer, "ACES: Automatic Compartments for Embedded Systems", USENIX Security Symposium, 2018.
- S. Pinto and colleagues, "RISC-V Needs Secure 'Wheels': the MCU Initiator-Side Perspective", preprint, 2024.
- Ibex documentation: Physical Memory Protection and Pipeline Details; the MultiZone SDK documentation; the OpenTitan ROM memory-protection documentation.
