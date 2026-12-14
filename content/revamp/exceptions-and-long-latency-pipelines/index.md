---
title: "Exceptions, Multicycle Operations and Deeper Pipelines: Precise Traps, the FP Pipeline and the MIPS R4000"
slug: "exceptions-and-long-latency-pipelines"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a pipeline stops at a faulting instruction and restarts it as if nothing had overlapped, what goes wrong when floating-point operations take many cycles and finish out of order, and what an eight-stage pipeline such as the MIPS R4000 pays in load and branch delays."
tags: ["computer-architecture", "pipelining", "exceptions", "risc-v", "mips", "floating-point", "hazards"]
series: "coa"
series_order: 24
teaches: ["exception-classes", "restartable-pipelines", "precise-exceptions-in-5-stage", "exception-status-vector", "isa-complications-autoincrement-condition-codes", "latency-vs-initiation-interval", "fp-pipeline-structural-and-waw-hazards", "write-port-conflicts", "history-and-future-files", "r4000-superpipelining", "load-and-branch-delay-in-deep-pipelines"]
mentions: ["interrupts", "vectored-interrupts", "operand-forwarding", "load-use-interlock", "delayed-branch", "canceling-branch", "precise-vs-imprecise-exceptions", "out-of-order-completion", "reorder-buffer", "register-renaming", "cisc-pipelines-micro-ops", "autoincrement-autodecrement", "condition-codes-vs-compare-and-branch", "effective-cpi-with-stalls", "page-fault-hardware-side", "microprogrammed-control"]
prerequisites: ["delving-deeper-into-the-mips-pipeline", "memory-and-branch-delays", "superscalar-operation"]
merged_from: []
---

The pipelines so far assumed that every instruction needs one EX cycle and that nothing unexpected happens. Real programs break both: a load can touch a page that is not in memory, and a floating-point divide needs twenty or more cycles. This chapter shows how a pipeline stops cleanly at a faulting instruction and restarts it, what new hazards long operations bring, and what a deeper pipeline such as the MIPS R4000 pays for its faster clock.

**Prerequisites:** [Data dependencies](/delving-deeper-into-the-mips-pipeline#load-use) for forwarding and the load interlock, [memory and branch delays](/memory-and-branch-delays#delayed-branch) for the delay slot, [superscalar operation](/superscalar-operation#ooo-completion) for out-of-order completion, and [memory and I/O](/memory-and-io-around-the-processor#interrupts) for interrupts.

**Conventions.** The examples are RISC-V, with MIPS differences noted. The stages are Hennessy and Patterson's IF, ID, EX, MEM and WB, as in Arkitek. The register file is written in the first half of WB and read in the second half of ID, and hazards are resolved by forwarding into the execution stages or by holding the instruction in ID. With the end-of-Write convention of [the basic pipelining chapter](/towards-pipelining#hazards), a read in ID during the producer's WB cycle would need one more cycle or a forwarding path from WB.

## Exceptions: many events, one mechanism {#exception-classes}

An **exception** is any event that makes the processor leave the normal instruction sequence and run a handler:

- an I/O device asking for service, a power failure or a hardware malfunction (for example a memory word whose error-checking bits show it is corrupted);
- a system call (`ecall` in RISC-V, `syscall` in MIPS), tracing (a trap after every instruction) and breakpoints (`ebreak`);
- integer overflow (MIPS `add` traps; RISC-V `add` never does) and floating-point anomalies such as division by zero;
- a page fault, a misaligned access where alignment is required, and a protection violation;
- an undefined or [privileged instruction](/interface-circuits-and-exceptions#privilege), for example a user program writing a control register reserved for the operating system, which usually ends the program.

RISC-V calls synchronous events caused by an instruction **exceptions**, external events **interrupts**, and the transfer to the handler for either a **trap**. This chapter says "exception" where the difference does not matter.

All of them use the interrupt mechanism: save the PC and status, run a handler, return. They differ in timing. An I/O interrupt can wait until the current instruction finishes. An error inside instruction $i$, such as a divide by zero on a machine that traps on it, means $i$ cannot finish, so processing starts at once; the handler recovers if it can, or reports the error. Five questions classify an exception:

1. **Synchronous or asynchronous?** A synchronous one happens at the same instruction whenever the program runs with the same data and memory layout. Asynchronous events come from outside.
2. **User requested or coerced?** `ecall` is requested; a page fault is coerced.
3. **Maskable by the user program?** A program may turn off its own overflow or FP traps, but not page faults or device interrupts. Only the operating system masks device interrupts, and a non-maskable interrupt cannot be masked at all.
4. **Within or between instructions?** One raised part way through an instruction must stop it there, which is much harder.
5. **Resume or terminate?** After a page fault the program continues; after an illegal instruction it usually ends.

| Event | Sync? | Requested? | User-maskable? | Within? | Resume? |
|---|---|---|---|---|---|
| I/O device request | no | no | no | between | resume |
| `ecall` (OS service) | yes | yes | no | between | resume |
| trace, breakpoint | yes | yes | yes | between | resume |
| integer or FP overflow (when it traps) | yes | no | yes | within | resume |
| page fault | yes | no | no | within | resume |
| misaligned access | yes | no | yes | within | resume |
| protection violation | yes | no | no | within | resume |
| illegal instruction | yes | no | no | within | terminate |
| hardware malfunction, power failure | no | no | no | within | terminate |

The hardest combination is **synchronous, within the instruction and resumable**, as for a page fault: the operating system must save the state, fix the cause, restore the state and rerun the faulting instruction without the program being able to tell.

**Breakpoints.** To stop at instruction $i$ at address 1C40 (hex), [a debugger](/interface-circuits-and-exceptions#debugging) saves $i$ and writes `ebreak` in its place. The program runs at full speed until the trap. To continue, the debugger puts $i$ back and writes a temporary trap at 1C44. After the return, $i$ runs, the trap at 1C44 fires, and the debugger restores 1C44 and plants the trap at 1C40 again, so the breakpoint stays set.

<Quiz id="q1" />

## Stopping and restarting the pipeline {#restartable}

Without pipelining, a load's page fault is simple: the load has changed nothing, so [the handler fixes the page](/virtual-memory#page-fault) and the load runs again. In a pipeline the fault is found in MEM, while three younger instructions are in EX, ID and IF. A pipeline is **restartable** if it can take such an exception, save the state and restart so that the program gives exactly the same results. On an exception the control does three things.

1. **Force a trap into the pipeline.** On the next IF, fetch from the handler's address (`stvec` in RISC-V) instead of the next instruction.
2. **Turn off all writes for the faulting instruction and every younger one,** most simply by clearing their pipeline registers so they become bubbles. Older instructions complete.
3. **Save the PC of the faulting instruction.** RISC-V writes it into `sepc`, the cause into `scause` (13 for a load page fault, 4 for a misaligned load) and the faulting address into `stval`.

The handler fixes the cause and returns with `sret` (`mret` from machine mode), which reloads the PC from `sepc`, so the faulting instruction runs again in full.

![A pipeline diagram over cycles 1 to 7. I1, a load, runs IF, ID and EX in cycles 1 to 3, raises a page fault in MEM in cycle 4 (red) and is in WB in cycle 5 (red), where it writes nothing. In cycle 5, I2 in MEM, I3 in EX, I4 in ID and I5 in IF are drawn grey and dashed: they are squashed. The handler's first instruction H1 is fetched in cycle 6 and the second, H2, in cycle 7.](figures/trap-flush.svg)

*Figure 1. A load page fault. The trap is taken when the load reaches WB; the four younger instructions become bubbles and the handler starts in cycle 6.*

**[Precise exceptions](/superscalar-operation#exceptions).** Exceptions are **precise** if, when the handler starts, every instruction before the faulting one has completed and neither it nor any later instruction has changed any state: exactly what an unpipelined machine would show. A page fault needs this, because the instruction is rerun from scratch.

**Delayed branches.** If the instruction in a MIPS [delay slot](/memory-and-branch-delays#delayed-branch) faults, restarting at its PC would lose the branch, whose outcome decides what follows the slot. MIPS saves the branch's PC in EPC and sets the BD bit in the Cause register, so the branch and its slot both rerun. RISC-V has no delay slots, so `sepc` suffices. MIPS32 and MIPS64 return with `eret`; MIPS I (R2000, R3000) used `rfe`, which only restores the status bits and sits in the delay slot of a jump to the saved PC.

In the program below the second load reads a doubleword at an address that is not a multiple of 8. RISC-V lets hardware either handle such accesses or trap; Arkitek traps with cause 4. The handler counts the trap and returns past the load; one that emulates the access would also fill `t2`. The program runs in supervisor mode, as Arkitek's programs do, so it may set `stvec` itself; in a user program that `csrw` would be an illegal instruction, and the operating system would install the handler.

```asm title="trap.s"
        .data
buf:    .dword  5, 6
        .text
main:   la      t0, handler
        csrw    stvec, t0       # where traps go
        la      s0, buf
        ld      t1, 0(s0)
        ld      t2, 3(s0)       # address not a multiple of 8: traps
        addi    t3, t1, 1
        li      a7, 10
        ecall
handler:
        csrr    a1, scause      # 4: load address misaligned
        csrr    a2, sepc        # PC of the faulting ld
        addi    a2, a2, 4
        csrw    sepc, a2        # resume after it
        addi    s1, s1, 1       # count the trap
        sret
```

<ArkitekReplay input="verify/arkitek/trap.json" label="Run the misaligned load in Arkitek's pipeline" />

In Arkitek the faulting `ld` is in MEM in cycle 13 and the trap is taken in its WB, cycle 14: the three younger instructions in MEM, EX and ID are squashed and the handler is fetched in cycle 15. After `sret`, the squashed `addi` is fetched again in cycle 34; the handler is slow because Arkitek lets each CSR instruction finish before fetching the next.

> [!REALRUN] On a real machine
> Every first touch of a fresh page is a page fault that the operating system serves and then restarts. This program maps 256 pages and stores one byte into each, twice, counting the faults the kernel reports.
>
> ```c title="faults.c"
> #define _DEFAULT_SOURCE
> #include <stdio.h>
> #include <sys/mman.h>
> #include <sys/resource.h>
> #include <unistd.h>
>
> static long faults(void) {
>     struct rusage u;
>     getrusage(RUSAGE_SELF, &u);
>     return u.ru_minflt;          /* page faults the kernel served */
> }
>
> int main(void) {
>     long page = sysconf(_SC_PAGESIZE), n = 256;
>     char *p = mmap(NULL, n * page, PROT_READ | PROT_WRITE,
>                    MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
>     if (p == MAP_FAILED) return 1;
>     for (int pass = 1; pass <= 2; pass++) {
>         long before = faults();
>         for (long i = 0; i < n; i++) p[i * page] = (char)pass;
>         long after = faults();
>         printf("pass %d: %ld stores, %ld page faults\n", pass, n, after - before);
>     }
>     return p[0] == 2 ? 0 : 1;
> }
> ```
>
> On an Intel Core i9-13900K under Linux:
>
> ```text output-of="faults.c"
> pass 1: 256 stores, 256 page faults
> pass 2: 256 stores, 0 page faults
> ```
>
> Each of the first 256 stores trapped in the middle of its execution, the kernel mapped a zeroed page, and the store ran again. The program cannot tell, apart from the time it took and the counter.

<Quiz id="q2" />

## Precise exceptions in the five-stage pipeline {#five-stage-precise}

Each kind of exception belongs to the stage that detects it.

| Stage | Exceptions raised there |
|---|---|
| IF | instruction page fault, instruction access fault |
| ID | illegal instruction, `ecall`, `ebreak` |
| EX | arithmetic exceptions (MIPS integer overflow; none for RISC-V integer instructions) |
| MEM | load or store page fault, misaligned access, protection violation |

**Several exceptions in one cycle.** A load can page-fault in MEM in the same cycle that the next instruction, a MIPS `add`, overflows in EX. The older instruction goes first: handle the page fault and restart from the load. A real overflow happens again when the `add` reruns.

**Exceptions out of order.** A younger instruction can raise its exception earlier in time. If the load faults in MEM in cycle 4, the next instruction may have raised an instruction page fault in IF in cycle 2. Handling exceptions in time order would break precision.

**The exception status vector.** Each instruction carries an **exception status vector** in its pipeline registers. A stage that detects an exception records the cause there and turns off all the instruction's later register and memory writes. The vector is examined as the instruction leaves MEM for WB, where it commits. Instructions reach WB in program order, so the oldest exception is always seen first.

A store writes memory in MEM, before its vector is examined, so the write must be suppressed in that cycle if the store faults in MEM or if the instruction ahead of it, now in WB, carries an exception.

![A pipeline diagram over cycles 1 to 5 with three instructions. I3 raises a fetch page fault in IF in cycle 3 and I2 raises an illegal instruction in ID in cycle 3 (both cells red). I1 raises a load page fault in MEM in cycle 4 and reaches WB in cycle 5 (red). Beside each row a red box shows the cause in that instruction's status vector. Below: detected in cycle 3 (I2, I3), then cycle 4 (I1); handled: I1, the oldest, when it reaches WB in cycle 5; sepc is the PC of I1, and I2 and I3 are squashed and refetched.](figures/status-vector.svg)

*Figure 2. Exceptions are recorded when they are detected and acted on in program order.*

**Problem.** Three instructions enter the five-stage pipeline in cycles 1, 2 and 3 with no stalls. I1 is `ld x5, 0(x10)` and raises a load page fault. I2 is an illegal instruction word. I3 is the first instruction on a page that is not in memory, so its fetch faults. In which cycle is each exception detected, which one does the handler see, in which cycle is the trap taken, and what is saved in `sepc`?

> [!SOLUTION] Show solution
>
> 1. Instruction $k$ is in stage $s$ (IF = 1, ..., WB = 5) during cycle $k + s - 1$. So I3's fetch fault is detected in cycle $3 + 1 - 1 = 3$, I2's illegal instruction in ID in cycle $2 + 2 - 1 = 3$, and I1's page fault in MEM in cycle $1 + 4 - 1 = 4$.
> 2. Each cause goes into its own instruction's status vector. Nothing is handled yet.
> 3. I1 is the oldest, so it reaches WB first, in cycle $1 + 5 - 1 = 5$. Its vector holds the load page fault, so the trap is taken in cycle 5 and the handler's first instruction is fetched in cycle 6.
> 4. `sepc` holds the PC of I1 and `scause` is 13. I2, I3 and anything younger are squashed.
> 5. After the handler brings in the page, the load runs again and completes. I2 then reaches WB with its illegal-instruction cause, and that trap is taken; I3's fetch fault is found again only if execution ever gets that far.

[Superscalar machines](/superscalar-operation#commitment) use the same principle: results become permanent only in program order, so the oldest exception wins.

> [!ARKITEK] Practice in Arkitek
> - [Precise exceptions](arkitek:lesson/haz14-except) follows a misaligned load that is found in MEM and taken at WB, with the younger instructions squashed.
> - [Several exceptions at once](arkitek:lesson/haz14-multi) marks a load and an illegal instruction in the same cycle and shows which the handler meets first.
> - [Two at once](arkitek:exercise/haz14-x-oldest) asks which of two simultaneous exceptions is taken first.
> - [Precise](arkitek:exercise/haz14-x-precise) asks what makes an exception precise, in terms of older and younger instructions.

<Quiz id="q3" />

## Instruction-set complications {#isa-complications}

Precise exceptions are easy in the five-stage pipeline because no RISC-V instruction changes state before it commits at the end of MEM, each writes at most one general-purpose register (CSR instructions, which also write a control register, are usually serialized, as in Arkitek), and only loads and stores touch memory. MIPS is almost as simple, except that `mult` and `div` write two registers, HI and LO; RISC-V splits a full 64 × 64-bit product into `mulh` for the high half and `mul` for the low half.

**Autoincrement.** `Move R3, (R9)+` from [the addressing-modes chapter](/addressing-modes#autoincrement) reads the operand at the address in R9 and then adds 4 to R9, a second result written part way through. If the instruction faults afterwards, R9 has already moved and a rerun would use the wrong address. The processor must delay the update until the instruction commits, which is hard when later parts of the instruction use the new R9, or **back out** the change on an exception by restoring every register the instruction modified. VAX instructions could autoincrement one register several times, and VAX processors kept such a record. A superscalar processor must also [rename the hidden second result](/superscalar-operation#cisc).

**Long instructions that change memory as they go.** A string copy such as the VAX `MOVC3` or x86 `rep movsb` may move thousands of bytes; restarting it from scratch would redo work and backing it out is impractical. Instead it keeps its progress in general registers (on x86 the source in RSI, the destination in RDI, the count in RCX), which an exception saves, so on return it continues where it stopped.

**Condition codes.** If arithmetic instructions set flags, a branch depends on the last flag-setting instruction before it. The flags become an operand that the hazard logic must check for RAW hazards, flag-setting instructions cannot be moved freely between the compare and the branch, and a machine issuing several ALU operations per cycle must rename the flags. RISC-V branches compare two registers, as in `beq x5, x6, loop`, and leave no state behind.

**Several memory accesses.** A memory-to-memory `Move (R6), (R7)` needs a read and a write, so a following `Move R8, (R10)` stalls for the memory stage. VAX instructions such as `ADDL3 42(R1), 56(R1)+, @(R1)` take from one to hundreds of cycles and memory accesses, with hazards between and inside instructions. The VAX 8800 pipelined its microinstructions instead, and from 1995 Intel's IA-32 processors translated instructions into micro-operations and pipelined those, the route the [superscalar chapter](/superscalar-operation#cisc) follows to the Core i7.

> [!DEEPER] Going deeper
> The VAX recorded in its status word whether a long instruction had already started changing memory (the first-part-done bit), so after an exception the processor knew whether to restart such an instruction from the beginning or from the state saved in its working registers. IBM System/370's MVCL (move long) instruction solved the same problem with general registers. The x86 string loop also shows why the interrupt is taken between iterations: each iteration is like a separate small instruction that updates RSI, RDI and RCX, so the state is precise at every iteration boundary.

<Quiz id="q4" />

## Operations that take many cycles {#multicycle}

Finishing a double-precision multiply or divide in one cycle would need a much longer clock period or an enormous amount of logic. Instead EX may take as many cycles as the operation needs, in separate functional units. Hennessy and Patterson's version, used from here on, has four: the **integer unit** (loads, stores, ALU operations, branches; one cycle), an **FP and integer multiplier** pipelined in stages M1 to M7, an **FP adder** (add, subtract, convert) pipelined in A1 to A4, and an **FP and integer divider** that takes 25 cycles and is not pipelined.

RISC-V's F and D extensions add 32 floating-point registers, `f0` to `f31`, and instructions such as `fld`, `fsd`, `fadd.d`, `fmul.d` and `fdiv.d`; MIPS has the same split. Integer `mul` and `div` use the same multiplier and divider.

![A block diagram. IF and ID on the left. From ID, four paths fan out: the integer unit EX, latency 0; the FP and integer multiplier M1 to M7, latency 6, interval 1; the FP adder A1 to A4 for add, subtract and convert, latency 3, interval 1; and the divider DIV, 25 cycles with one operation at a time, latency 24, interval 25. All four paths join at MEM, followed by WB. A note says one instruction leaves ID per cycle and all hazards are checked there.](figures/fp-pipeline.svg)

*Figure 3. The pipeline with long-latency units. Up to 4 adds, 7 multiplies and 1 divide can be in progress at once.*

> [!DEFINITION] Latency and initiation interval
> The **latency** of a unit is the number of cycles that must come between an instruction that produces a result and an instruction that uses it, if the user is to proceed without stalling. The **initiation interval** (or repeat interval) is the number of cycles that must pass between issuing two operations to the same unit.

Operands are used at the start of the first execution cycle and a result is forwarded at the end of the last, so the latency is the number of execution cycles minus 1. A load's result appears at the end of MEM, giving latency 1.

| Unit | Execution cycles | Latency | Initiation interval |
|---|---|---|---|
| Integer ALU | 1 | 0 | 1 |
| Data memory (integer and FP loads) | 1 + MEM | 1 | 1 |
| FP add, subtract, convert | 4 | 3 | 1 |
| FP and integer multiply | 7 | 6 | 1 |
| FP and integer divide | 25 | 24 | 25 |

A store needs its data only at the start of MEM, so for the stored value the latency is one less: an `fsd` right after the `fadd.d` that produces its data waits 2 cycles. Deeper units mean longer latencies, the price of a faster clock with fewer logic levels per stage. Arkitek counts latency from issue to result instead: its `fadd.d` takes 4 cycles, `fmul.d` 5 and `fdiv.d` 22.

**A dependent chain.** Each instruction here needs the result of the one before it.

```text
cycle            1   2   3   4   5   6   7   8   9  10  11  12  13  14  15  16  17
fld f4,0(x2)     IF  ID  EX  MEM WB
fmul.d f0,f4,f6      IF  ID  s   M1  M2  M3  M4  M5  M6  M7  MEM WB
fadd.d f2,f0,f8          IF  s   ID  s   s   s   s   s   s   A1  A2  A3  A4  MEM WB
fsd f2,0(x2)                     IF  s   s   s   s   s   s   ID  s   s   EX  MEM WB
```

The multiply waits one cycle for the load (latency 1). The add waits six cycles in ID (latency 6) and starts A1 in cycle 12, right after M7. The store waits two cycles in ID so that its MEM in cycle 16 follows A4. Four instructions take 17 cycles, 9 of them stalls in ID: long latencies make RAW stalls longer and more frequent.

> [!ARKITEK] Practice in Arkitek
> - [A pipelined floating-point unit](arkitek:topic/pipe-fp) lets you edit a short list of FP operations and watch each wait for an operand or a busy sub-unit.
> - [A dependent pair](arkitek:exercise/pip13-x-fp-chain) asks in which cycle an add is ready when it needs the result of a multiply.
> - [Long operations and out-of-order completion](arkitek:lesson/pip13-units) runs slow multiply and divide units beside EX, then opens the Pipeline lab with them.

<Quiz id="q5" />

## New hazards in the longer pipeline {#fp-hazards}

Besides longer RAW stalls, the long pipeline has hazards the five-stage one could not have:

1. **Structural hazards on a unit.** Of two independent `fdiv.d` in a row, the second waits 24 extra cycles in ID, until the divider is free 25 cycles after the first started.
2. **Several register writes in one cycle,** from instructions of different lengths.
3. **WAW hazards,** since a younger instruction can now write a register before an older one.
4. **Out-of-order completion,** which threatens precise exceptions ([next section](#out-of-order-completion)).

**WAR hazards still cannot happen:** every instruction reads its registers in ID, in program order, before any younger instruction can write them.

**Register write conflicts.** The FP register file has one write port, yet here three FP instructions reach WB in cycle 11 (the `addi` instructions write the integer file).

| Instruction | IF | ID | Execution | MEM | WB |
|---|---|---|---|---|---|
| `fmul.d f0, f4, f6` | 1 | 2 | M1-M7: 3-9 | 10 | 11 |
| `addi x5, x5, 8` | 2 | 3 | 4 | 5 | 6 |
| `addi x6, x6, 8` | 3 | 4 | 5 | 6 | 7 |
| `fadd.d f2, f4, f6` | 4 | 5 | A1-A4: 6-9 | 10 | 11 |
| `addi x7, x7, 8` | 5 | 6 | 7 | 8 | 9 |
| `addi x8, x8, 8` | 6 | 7 | 8 | 9 | 10 |
| `fld f8, 0(x2)` | 7 | 8 | 9 | 10 | 11 |

Only the load uses the data memory in cycle 10, so MEM is no problem, but three writes cannot share one port. More ports would be expensive for a rare event, since one write per cycle suffices in steady state. The usual fix reserves the port in ID: a shift register marks the cycles in which issued instructions will write, and an instruction whose WB would collide waits in ID. Alternatively a conflicting instruction is stalled when it tries to enter MEM or WB. The control can then favour, say, the longest unit, but stalls arise in two places and ripple back through the pipeline.

**Problem.** Apply the ID-stage reservation to the sequence above. Which instructions stall, in which cycles do the three FP instructions write, and when does the sequence finish?

> [!SOLUTION] Show solution
>
> 1. `fmul.d` leaves ID in cycle 2 and reserves the write port for cycle 11.
> 2. `fadd.d` reaches ID in cycle 5. Leaving then would put its WB in cycle 11, which is taken, so it waits one cycle: A1 to A4 in cycles 7 to 10, MEM in 11, WB in 12. The `addi` behind it waits in IF for that cycle.
> 3. The two `addi` instructions write the integer file, which has its own port. `fld` then reaches ID in cycle 9; leaving at once would put its WB in cycle 12, now taken by the add, so it waits one cycle and writes in cycle 13.
> 4. The FP writes happen in cycles 11, 12 and 13, one per cycle, at the cost of two stall cycles. The sequence ends in cycle 13 instead of 11.

**WAW hazards.** Here a load writes the register an earlier add writes.

| Instruction | IF | ID | Execution | MEM | WB |
|---|---|---|---|---|---|
| `fadd.d f2, f4, f6` | 1 | 2 | A1-A4: 3-6 | 7 | 8 |
| `addi x5, x5, 8` | 2 | 3 | 4 | 5 | 6 |
| `fld f2, 0(x2)` | 3 | 4 | 5 | 6 | 7 |

Without a check, the load writes `f2` in cycle 7 and the add overwrites it in cycle 8, leaving the older value. Such code is rare, since nothing reads the add's result, but it occurs, for example when a branch skips the reader. One fix holds the load in ID until its write comes after the add's: two stalls, and the load writes in cycle 9. The other lets the load go and cancels the add's write. Both are decided in ID.

<ArkitekReplay input="verify/arkitek/waw.json" label="See the WAW stall on f2 in Arkitek" />

In Arkitek the adder writes `f2` in cycle 12; the following `fld f2` is held in ID in cycle 8 for the WAW hazard and in cycle 9 for the write port, and writes `f2` in cycle 13.

**The issue checks.** Before an instruction leaves ID, the hazard logic checks:

1. **Structural:** its unit can accept it and the FP write port is free in its WB cycle.
2. **RAW:** no source is the destination of an instruction in flight whose result cannot be forwarded in time.
3. **WAW:** no instruction in A1 to A4, M1 to M7 or the divider writes the same register in the same or a later cycle.

Forwarding now has more sources: the registers after EX, A4, M7 and the divider, and MEM/WB.

<Quiz id="q6" />

## Out-of-order completion and precise exceptions {#out-of-order-completion}

Even independent instructions cause trouble:

| Instruction | IF | ID | Execution | MEM | WB |
|---|---|---|---|---|---|
| `fdiv.d f0, f2, f4` | 1 | 2 | DIV: 3-27 | 28 | 29 |
| `fadd.d f10, f10, f8` | 2 | 3 | A1-A4: 4-7 | 8 | 9 |
| `fsub.d f12, f12, f14` | 3 | 4 | A1-A4: 5-8 | 9 | 10 |

There is no hazard, and the add and subtract finish about 20 cycles before the divide. If the divide raises an exception at the end of cycle 27, the younger add and subtract have already changed `f10` and `f12`, a state no unpipelined machine could produce: the exception is **imprecise**. So is a fault in the subtract while the divide is still running.

<ArkitekReplay input="verify/arkitek/ooo.json" label="Watch the add finish before the divide in Arkitek" />

The replay loads 8.0, 2.0, 1.5, 0.25, 3.0 and 0.5 first; then, with Arkitek's 22-cycle divider, the add leaves the adder in cycle 15 and the subtract in 16, while the divide runs until cycle 32. [The superscalar chapter](/superscalar-operation#ooo-completion) met the same problem: a later add finished while a load waited on a cache miss, and then [the load's address turned out to be misaligned](/superscalar-operation#exceptions). There are five answers.

1. **Accept imprecise exceptions,** as some early supercomputers did. Some processors offer a fast mode with imprecise FP exceptions and a slower precise mode, used for debugging, that limits FP overlap. Neither works when an exception must be resumed, as with virtual memory, or when IEEE trap handlers must see the exact faulting operation.
2. **Buffer results** that finish early until all older instructions finish. The buffer must forward to later instructions, which takes many comparators and multiplexers; the [reorder buffer](/instruction-level-parallelism#reorder-buffer) is the general form.
3. **Keep a history file or a future file** (below).
4. **Let software finish.** The hardware records the PCs of the instructions in flight, and the handler emulates the unfinished older ones before restarting at the faulting one. This suits a few simple FP operations.
5. **Issue only when safe:** an instruction proceeds only once every older one is known not to fault. FP units can test most causes in their first cycles, so issue stalls only briefly.

**History file and future file.** Both keep a second copy of state to recover a precise one.

- A **history file** lets results go straight into the register file but first logs each register's old value. On an exception the old values are copied back, newest first.
- A **future file** receives results as they finish, and later instructions read from it, while the **architectural** register file is updated only in program order. On an exception the architectural file is already precise, and the future file is discarded.

![Two panels. Top, history file: the register file already holds f10 = 1.75 and f12 = 2.5, and the history file holds f10 was 1.5 and f12 was 3.0, with an arrow back to the register file labelled copy back, newest first. Bottom, future file: the future file holds f10 = 1.75 and f12 = 2.5, the architectural file still holds f10 = 1.5 and f12 = 3.0, with a dashed arrow from future to architectural file labelled in program order, only after fdiv.d completes; on the exception the future file is discarded.](figures/history-future.svg)

*Figure 4. The state at cycle 27, when the divide faults.*

**Problem.** Before the three instructions above, `f2` = 8.0, `f4` = 2.0, `f10` = 1.5, `f8` = 0.25, `f12` = 3.0 and `f14` = 0.5. The divide faults in cycle 27. What do the register file and the history file hold at that moment, and what does the register file hold after recovery? What would a future-file design hold instead? What happens if the divide does not fault?

> [!SOLUTION] Show solution
>
> 1. The add writes $1.5 + 0.25 = 1.75$ into `f10` in cycle 9 and the subtract writes $3.0 - 0.5 = 2.5$ into `f12` in cycle 10.
> 2. History file: at cycle 27 the register file holds `f10` = 1.75 and `f12` = 2.5, and the history file holds (`f10`, 1.5) and (`f12`, 3.0). Recovery copies them back, newest first: `f12` = 3.0, then `f10` = 1.5. Together with `f0`, which the divide never wrote, the registers are exactly as before the divide, and `sepc` points at the divide.
> 3. Future file: the future file holds 1.75 and 2.5, while the architectural file still holds `f10` = 1.5 and `f12` = 3.0, because the older divide had not completed. On the exception the future file is simply discarded.
> 4. With no fault, the divide gives $8.0 / 2.0 = 4.0$ in cycle 27. Then `f0` = 4.0, `f10` = 1.75 and `f12` = 2.5 become architectural in program order.

**FP exceptions are usually masked.** By default IEEE 754 gives an exceptional operation, such as division by zero, a defined result (here infinity) and [sets a sticky flag](/floating-point-arithmetic#flags); it traps only if the program enables that. RISC-V goes further: its F and D extensions have no FP traps, only flags in `fcsr`, and integer division by zero returns −1 as the quotient and the dividend as the remainder, so a RISC-V pipeline has no arithmetic exceptions to make precise. x86 can trap on both.

> [!REALRUN] On a real machine
> This program divides 1.0 by 0.0 twice, first with the trap masked and then with it enabled.
>
> ```c title="fpflags.c"
> #define _GNU_SOURCE
> #include <fenv.h>
> #include <signal.h>
> #include <stdio.h>
> #include <unistd.h>
>
> static const char msg[] = "unmasked: the divide trapped (SIGFPE)\n";
>
> static void on_fpe(int sig) {
>     (void)sig;
>     if (write(1, msg, sizeof msg - 1) < 0) _exit(2);
>     _exit(0);
> }
>
> int main(void) {
>     volatile double one = 1.0, zero = 0.0;
>     feclearexcept(FE_ALL_EXCEPT);
>     double r = one / zero;                 /* masked: sets a flag only */
>     printf("masked: result %f, divide-by-zero flag %s\n", r,
>            fetestexcept(FE_DIVBYZERO) ? "set" : "clear");
>     fflush(stdout);
>     signal(SIGFPE, on_fpe);
>     feenableexcept(FE_DIVBYZERO);          /* unmask: the same divide traps */
>     r = one / zero;
>     printf("not reached: %f\n", r);
>     return 1;
> }
> ```
>
> On the Core i9-13900K:
>
> ```text output-of="fpflags.c"
> masked: result inf, divide-by-zero flag set
> unmasked: the divide trapped (SIGFPE)
> ```
>
> Built for RISC-V and run under an emulator, the same program prints the first line and then `not reached: inf`, because the C library reports that it cannot enable FP traps there.

> [!ARKITEK] Practice in Arkitek
> - [Multiply and divide units, and out-of-order completion](arkitek:topic/pipe-multicycle) lets you set multiply and divide latencies and see a quick add write before a multiply.
> - [Which finishes first?](arkitek:exercise/pip13-x-fp-first) asks whether a divide or a later independent add is ready first.
> - [Exception flags and fcsr](arkitek:topic/fp-flags) steps seven FP instructions that raise sticky flags in `fcsr` with no trap, under a rounding mode you choose.
> - [Division that never traps](arkitek:exercise/isa3-x-div) asks what `div` and `rem` leave in registers, for an ordinary divisor and for zero.

<Quiz id="q7" />

## Deeper pipelines: the MIPS R4000 {#r4000}

The MIPS R4000 (1991), the first 64-bit MIPS processor, used eight stages instead of five to raise the clock rate, mainly by spreading each cache access over two stages. Such a deeper pipeline is called **superpipelined**.

| Stage | Work |
|---|---|
| IF | PC selection, start of instruction cache access |
| IS | instruction cache access completes |
| RF | decode, register read, hazard check, instruction cache hit check |
| EX | ALU operation, address, branch target and condition |
| DF, DS | first and second half of data cache access |
| TC | data cache tag check: hit or miss? |
| WB | register write |

A load's data leaves the cache at the end of DS and is forwarded before TC checks the tag. If TC reports a miss, the forwarded value was wrong: the pipeline backs up one cycle and stalls until the data arrives.

**Load delay of 2.** With data ready at the end of DS, two stages after EX, an immediate use of a load's result stalls 2 cycles, a use in the second instruction after it stalls 1, and later uses do not stall.

**Branch delay of 3.** The condition is known at the end of EX, when three more instructions have been fetched. MIPS defines one delay slot, which always runs; for the other two the R4000 predicts not taken, so a taken branch adds 2 stall cycles. **Branch-likely** instructions (`beql` and others, from MIPS II) [cancel the slot instruction](/memory-and-branch-delays#canceling-branch) when the branch is not taken, so the slot can be filled from the target.

![Top: a load runs IF IS RF EX DF DS TC WB in cycles 1 to 8, with DS in cycle 6 highlighted green as the cycle at whose end the data is ready. An add using the result is fetched in cycle 2, runs IS and RF in cycles 3 and 4, stalls in cycles 5 and 6, and runs EX in cycle 7. Bottom: a branch i has its EX in cycle 4, highlighted. The delay slot instruction is fetched in cycle 2 and continues. Instructions i+2 and i+3, fetched in cycles 3 and 4, are grey and dashed: squashed when the branch is taken. The target is fetched in cycle 5.](figures/r4000-delays.svg)

*Figure 5. The R4000's 2-cycle load delay and 3-cycle branch delay.*

**More forwarding.** An ALU result can now be forwarded from four pipeline registers, EX/DF, DF/DS, DS/TC and TC/WB, instead of two, so the multiplexers and comparators grow.

**The R4000's FP unit** has a divider, a multiplier and an adder whose logic also finishes multiplies and divides. Its eight kinds of stage (U unpack, S shift, A add, R round, E exception test, M and N multiply, D divide) exist once each, and each operation uses them in its own order, sometimes two per cycle. A double-precision add takes 4 cycles (U, S+A, A+R, R+S) and can start every 3; a multiply takes 8 (U, E+M, M, M, M, N, N+A, R) and can start every 4; a divide takes 36, a square root 112, negate and absolute value 2. Because stages are shared, an operation can stall when a *different* operation holds a stage it needs.

**Problem.** An R4000 `mul.d` issues in cycle 0. When may an independent `add.d` issue without a conflict, and how long does an add ready in cycle 4 or 5 stall? Does a multiply after an add ever stall?

> [!SOLUTION] Show solution
>
> 1. The multiply uses A in cycle 6 (N+A) and R in cycle 7. An add issued in cycle $k$ uses A in cycles $k+1$ and $k+2$, R in $k+2$ and $k+3$, S in $k+1$ and $k+3$, and U in $k$.
> 2. For $k = 1, 2, 3$ the add uses A no later than cycle 5 and R no later than cycle 6, so it misses the multiply's A in cycle 6 and R in cycle 7. For $k \ge 6$ it uses A and R only from cycle 7 and 8 on. No conflict.
> 3. For $k = 4$ the add needs A in cycle 6 and R in cycle 7, both taken. For $k = 5$ it needs A in 6 and R in 7 again. In both cases the first conflict-free cycle is 6, so an add ready in cycle 4 stalls for 2 cycles and one ready in cycle 5 stalls for 1.
> 4. Add first, then multiply: the add has finished with A and R by cycle 3, and the multiply issued in cycle $k \ge 1$ needs them only in cycles $k + 6$ and $k + 7$. A multiply after an add never stalls.
> 5. The same check with two adds gives the initiation interval: a second add in cycle 1 would need A in cycle 2 and one in cycle 2 would need S in cycle 3, both taken, so the next add can start in cycle 3.

**Performance.** Hennessy and Patterson measured an R4000 pipeline CPI between about 1.2 and 2.8 on SPEC92 with a perfect cache (historical data). Branch stalls and empty delay slots dominated the integer programs, and FP result stalls the FP programs, well ahead of FP structural stalls. Any deep pipeline shows the pattern: a faster clock buys longer load and branch delays, a trade-off worked out in [pipeline performance](/pipeline-performance#pipeline-depth).

**Problem.** 25% of a program's instructions are loads; 40% of them are used by the very next instruction and 20% first by the second one after. 15% are branches; 60% of them are taken and 50% of their delay slots hold a no-op. Compare the [CPI](/pipeline-performance#cpi-with-stalls) of the five-stage pipeline (1-cycle load delay, branches resolved in ID with one delay slot) with the R4000's, and find the speedup if the R4000's clock period is 0.65 of the five-stage one.

> [!SOLUTION] Show solution
>
> 1. An empty delay slot wastes one cycle in both pipelines. In the R4000 a load with an immediate use costs 2 cycles and one with the use second costs 1, and a taken branch costs 2 more:
>
>    $$
>    \begin{aligned}
>    \text{CPI}_8 &= 1 + 0.25\,(0.4 \cdot 2 + 0.2 \cdot 1)\\
>    &\quad + 0.15\,(0.6 \cdot 2 + 0.5 \cdot 1)\\
>    &= 1 + 0.25 + 0.255 = 1.505.
>    \end{aligned}
>    $$
>
> 2. In the five-stage pipeline only an immediate use costs a cycle, and branches cost only their empty slots:
>
>    $$
>    \begin{aligned}
>    \text{CPI}_5 &= 1 + 0.25 \cdot 0.4 + 0.15 \cdot 0.5\\
>    &= 1.175.
>    \end{aligned}
>    $$
>
> 3. Time per instruction, in units of the five-stage clock period: $1.175$ against $1.505 \times 0.65 = 0.97825$.
> 4. Speedup: $1.175 / 0.97825 \approx 1.20$. The deeper pipeline wins only because its clock is much faster; it breaks even when its period is $1.175 / 1.505 \approx 0.78$ of the five-stage one.

<Quiz id="q8" />

The [design study](/design-a-pipeline-for-a-workload) that follows chooses stages, forwarding paths and a branch scheme for a given instruction mix and estimates its CPI.

## Sources {#sources}

- J. L. Hennessy and D. A. Patterson, *Computer Architecture: A Quantitative Approach*, Appendix C (exceptions, instruction-set complications, the FP pipeline and the R4000).
- C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, the sections on exceptions and on superscalar operation.
- *The RISC-V Instruction Set Manual*, Volumes I and II (trap causes, `sepc`, `scause`, `sret`, the F and D extensions and division by zero).
