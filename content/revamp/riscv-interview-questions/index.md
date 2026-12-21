---
title: "RISC-V ISA and Privileged Architecture in Interview Questions"
slug: "riscv-interview-questions"
date: "2026-12-22"
updated: "2026-12-22"
description: "Twenty interview questions on RV64, the M and A extensions, memory ordering, CSRs, traps, Sv39, PMP, timers, the PLIC and SBI, each with a worked answer. Two small programs on QEMU confirm the answers a machine can show."
tags: [risc-v, interview-questions, rv64, atomics, memory-model, traps, sv39, pmp, plic, sbi, privileged-architecture]
series: "RISC-V"
series_order: 31
teaches: [riscv-isa-question-bank]
mentions: [rv64-word-ops, riscv-division-semantics, lr-sc, aq-rl-bits, fence-i, trap-routing, xie-xpie-xpp-stack, tlb-and-sfence-vma, tor-na4-napot, sbi-calling-convention]
prerequisites: [riscv-bare-metal-labs-2]
merged_from: []
---

Interviews for CPU, firmware and kernel roles return to a small set of RISC-V questions: why the instruction set looks the way it does, what a given instruction leaves in a register, which mode takes a given trap, and what a handler must write to which CSR. This chapter collects twenty of them, from the base integer instructions to the boot chain. Each question is stated in a few lines, and its full answer sits in a box underneath, so you can work it out first and then compare. The answers use only what earlier chapters taught, and each one links back to the chapter that teaches the idea in depth. Two short programs on QEMU confirm the answers that a machine can show: a Linux user-mode program for the integer and atomic questions, and a bare-metal program for the trap questions.

**Prerequisites:** Parts I, II and IV of this series, ending with [Bare-Metal Labs II](/riscv-bare-metal-labs-2). Every question assumes RV64, so registers are 64 bits wide.

## The base integer instructions {#base}

The first four questions are about RV64I and the M extension. Interviewers like them because each one has a short answer that only makes sense once you know the reason behind the design.

### Question 1. What is x0 for, and where are the flags? {#x0-flags}

RISC-V has a register, `x0`, that always reads 0. What is it good for? RISC-V also has no carry, overflow or zero flags. How does a program add two 64-bit numbers and find out whether the unsigned sum carried out, or whether the signed sum overflowed?

> [!SOLUTION] Show solution
>
> 1. Reads of `x0` return 0, and writes to it are discarded. That gives every instruction a free constant 0 as an operand and a place to throw a result away, so many common operations need no opcode of their own. [The chapter on RV64I](/riscv-registers-and-integer-instructions#pseudo) lists the pseudo-instructions; the ones interviewers ask about are
>    - `mv rd, rs` is `addi rd, rs, 0`, and `nop` is `addi x0, x0, 0`;
>    - `neg rd, rs` is `sub rd, x0, rs`, and `beqz rs, L` is `beq rs, x0, L`;
>    - `j L` is `jal x0, L`, and `ret` is `jalr x0, 0(ra)`, which discard the return address;
>    - `csrr rd, csr` is `csrrs rd, csr, x0`, a CSR read that writes nothing.
> 2. Comparisons write their result into an ordinary register (`slt` and `sltu` write 0 or 1), or a branch compares two registers directly. The carry of an unsigned addition is the comparison "the sum is smaller than one of the operands":
>    - `add t0, a0, a1` computes the sum modulo $2^{64}$;
>    - `sltu t1, t0, a0` sets `t1` to 1 exactly when the sum wrapped.
>
>    With $a_0 = 2^{64} - 1$ and $a_1 = 1$, the sum wraps to 0, which is smaller than $a_0$, so the carry is 1.
> 3. Signed overflow happens when the sign of the result is wrong. The unprivileged specification gives this test for an addition with a1 of either sign: after `add t0, a0, a1`, compute `slti t1, a1, 0` (is a1 negative?) and `slt t2, t0, a0` (did the sum get smaller?), and branch with `bne t1, t2, overflow`. Adding a negative number must make the value smaller, and adding a non-negative one must not; when the two answers differ, the addition overflowed.
> 4. Flags were left out because they are a hidden extra result of almost every instruction. Each flag write is a dependency that an out-of-order core has to rename and track, and the flags are one more piece of state to save on a context switch. Without them, every integer instruction reads at most two registers and writes at most one, and all its inputs and outputs are visible in its encoding. The cost shows in multi-word arithmetic. Each limb after the first needs `add`, `sltu`, an `add` of the incoming carry, a second `sltu` and an `or` to combine the two carries, five instructions where x86 uses one `adc`.

### Question 2. What does addw leave in a 64-bit register? {#word-ops}

`a0` holds 0x7fffffff, the largest 32-bit signed integer, and `a1` holds 1. What is in `a0` after `addw a0, a0, a1`? Why does RV64 sign-extend the results of its 32-bit instructions, even when the C type is `unsigned int`?

> [!SOLUTION] Show solution
>
> 1. `addw` adds the low 32 bits of the operands and sign-extends the 32-bit sum to 64 bits. The 32-bit sum is 0x80000000, whose bit 31 is 1, so all upper bits become 1:
>
>    $$
>    \begin{aligned}
>    &\texttt{0x7fffffff} + 1\\
>    &\quad = \texttt{0x80000000},\\
>    &\text{a0} = \texttt{0xffffffff80000000}\\
>    &\quad = -2^{31}.
>    \end{aligned}
>    $$
>
>    In decimal that is −2147483648, the smallest 32-bit integer, which is what wrapping 32-bit arithmetic produces (in C, overflow of a signed `int` is undefined behaviour, as Question 4 notes). A 64-bit `add` would have produced $2^{31} = 2147483648$, a value that does not fit in an `int`.
> 2. That is why the W instructions exist ([the RV64I chapter](/riscv-registers-and-integer-instructions#word-ops) covers them): C's `unsigned int` arithmetic must wrap at 32 bits, and every 32-bit result, signed or unsigned, must stay in the sign-extended form of step 3. One `addw` does in one instruction what an `add` followed by a sign extension would do in two. RV64I has `addw`, `subw`, `addiw` and the six 32-bit shifts, and the M extension adds `mulw`, `divw`, `divuw`, `remw` and `remuw`. There is no `andw`, `orw` or `xorw`, because a bitwise operation on two sign-extended values already gives a sign-extended result.
> 3. The RISC-V calling convention (the psABI) keeps every 32-bit value sign-extended in its 64-bit register, for signed and unsigned types alike. One convention for both means that a single 64-bit `beq`, `blt` or `bltu` compares two 32-bit values correctly, whatever their C type. For `bltu` this works because sign extension keeps unsigned order: the values 0 to $2^{31} - 1$ stay where they are, and the values $2^{31}$ to $2^{32} - 1$ move to the top of the 64-bit range in the same order.
> 4. Loads follow the same rule. `lw` sign-extends the 32-bit word it loads, which gives the canonical form of an `int` or an `unsigned int`. `lwu` zero-extends, which is what C needs when it converts an `unsigned int` to a 64-bit `unsigned long`. A `uint32_t` holding 0xffffffff therefore sits in its register as all 64 bits set.

> [!DEEPER] Going deeper
> RV32 has no W instructions, because there every register is 32 bits wide and `add` already wraps at 32 bits. Zero-extending a 32-bit value in RV64I takes two shifts (`slli` by 32, then `srli` by 32); the Zba extension adds `zext.w` (an alias of `add.uw` with `x0`) to do it in one. The assembler's `sext.w rd, rs` is `addiw rd, rs, 0`.

<Quiz id="q1" />

### Question 3. How does li build a 32-bit constant? {#immediates}

The assembler turns `li a0, 0x1234fff` into two instructions. Which two, with which immediates, and why does the second immediate look wrong at first sight? While you are at it: how far can an I-type immediate, a conditional branch and a `jal` reach?

> [!SOLUTION] Show solution
>
> 1. `lui` writes a 20-bit immediate into bits 31:12 and clears bits 11:0; the following `addiw` (or `addi`) adds a 12-bit immediate that is sign-extended. The low 12 bits of the constant are 0xfff, which as a signed 12-bit number is −1. Adding −1 subtracts one from the upper part, so the upper part has to be one larger to compensate:
>
>    $$
>    \begin{aligned}
>    \text{lo} &= \texttt{0xfff} \to -1,\\
>    \text{hi} &= \texttt{0x1234} + 1 = \texttt{0x1235}.
>    \end{aligned}
>    $$
>
>    The pair is `lui a0, 0x1235` followed by `addiw a0, a0, -1`, and $\texttt{0x1235000} - 1 = \texttt{0x1234fff}$. The rule is $\text{hi} = (x + \texttt{0x800}) \gg 12$ and $\text{lo} = x - \text{hi} \cdot 2^{12}$: the upper part is rounded up whenever bit 11 of the constant is set.
> 2. The reaches follow from the widths. A 12-bit signed immediate covers −2048 to 2047. A conditional branch stores a 13-bit signed byte offset whose bit 0 is always 0, so it reaches −4096 to +4094 bytes, about ±4 KiB. `jal` stores a 21-bit offset in the same way and reaches −1048576 to +1048574 bytes, about ±1 MiB. Anything farther takes `auipc` plus `jalr`, which together reach about ±2 GiB; the `call` pseudo-instruction expands to this pair. [Branches and jumps](/riscv-branches-jumps-and-calling-convention#branch-range) works these ranges out bit by bit.
> 3. The odd bit order of the B and J immediates is the price of two simpler decoder rules. The sign of every immediate is always instruction bit 31, so sign extension can start before the hardware knows the format, and `rs1`, `rs2` and `rd` sit in the same places in every format, so register reads can start early too. Within those rules the immediate bits are placed so that most of them occupy the same instruction bits in every format, which saves multiplexers in the immediate generator.

<Quiz id="q2" />

### Question 4. What does division by zero do? {#divide}

What do `div`, `divu`, `rem` and `remu` return when the divisor is 0? What does `div` return when the most negative 64-bit integer is divided by −1? Why does RISC-V not trap in either case?

> [!SOLUTION] Show solution
>
> 1. The M extension defines both cases ([Multiply and divide](/riscv-multiply-and-divide#no-traps) has the full table). With $x$ the dividend:
>
>    | Case | `divu` | `remu` | `div` | `rem` |
>    |---|---|---|---|---|
>    | $x / 0$ | $2^{64} - 1$ | $x$ | −1 | $x$ |
>    | $-2^{63} / -1$ | | | $-2^{63}$ | 0 |
>
>    The quotient of a division by zero has all bits set, which is $2^{64} - 1$ read as unsigned and −1 read as signed, and the remainder is the dividend. The overflow case returns the dividend as the quotient and 0 as the remainder. The W versions behave the same way at 32 bits and sign-extend.
> 2. These results keep the identity dividend = divisor × quotient + remainder true even in the special cases: $0 \cdot (-1) + x = x$, and $(-1)(-2^{63}) + 0$ wraps to $-2^{63}$ in 64 bits.
> 3. The specification explains the choice. A divide-by-zero trap would be the only arithmetic trap in the standard ISA (floating-point exceptions only set flags), and every language runtime would have to deal with the execution environment's trap handler for it. A language that requires an exception, such as Java, adds one branch after the divide, `beqz` on the divisor, which is almost never taken and so costs little. Returning all ones also simplifies the divider circuit, since it is what a simple unsigned divider produces anyway.
> 4. In C both cases are undefined behaviour, so a compiler may assume they never happen. The hardware result matters for compilers of other languages, for emulators and for interview questions.

### Checking Questions 2 and 4 on QEMU {#int-run}

The answers above can be checked on QEMU in Linux user mode. Each instruction sits in a tiny assembly function, and a C program calls the functions and prints what they return. The same program also calls the compare-and-swap and spinlock routines of Questions 5 and 6.

```asm id="ops-asm"
# Four integer instructions that interview questions ask about,
# each wrapped as a C-callable function (arguments in a0 and a1).
        .text
        .globl  add32, div64, divu64, rem64
add32:  addw    a0, a0, a1      # 32-bit add, result sign-extended to 64 bits
        ret
div64:  div     a0, a0, a1      # signed divide
        ret
divu64: divu    a0, a0, a1      # unsigned divide
        ret
rem64:  rem     a0, a0, a1      # signed remainder
        ret
```

<details><summary>Full program</summary>

```c title="intops.c"
/* Calls the routines in ops.S and atomics.S and prints what they return. */
#include <stdint.h>
#include <stdio.h>

long add32(long a, long b);
long div64(long a, long b);
unsigned long divu64(unsigned long a, unsigned long b);
long rem64(long a, long b);
long cas64(long *p, long expected, long desired);
void lock(int *l);
void unlock(int *l);

int main(void)
{
    long s = add32(0x7fffffff, 1);
    printf("addw 0x7fffffff + 1 = %ld = 0x%lx\n", s, (unsigned long)s);
    printf("div  42 / 0 = %ld\n", div64(42, 0));
    printf("divu 42 / 0 = %lu\n", divu64(42, 0));
    printf("rem  42 %% 0 = %ld\n", rem64(42, 0));
    printf("div  INT64_MIN / -1 = %ld\n", div64(INT64_MIN, -1));
    printf("rem  INT64_MIN %% -1 = %ld\n", rem64(INT64_MIN, -1));

    long x = 5;
    long r1 = cas64(&x, 5, 9);
    printf("cas(&x, 5, 9) = %ld, x = %ld\n", r1, x);
    long r2 = cas64(&x, 5, 7);
    printf("cas(&x, 5, 7) = %ld, x = %ld\n", r2, x);

    int l = 0;
    lock(&l);
    printf("after lock: l = %d\n", l);
    unlock(&l);
    printf("after unlock: l = %d\n", l);
    return 0;
}
```

</details>

The program prints:

```text id="intops-out"
addw 0x7fffffff + 1 = -2147483648 = 0xffffffff80000000
div  42 / 0 = -1
divu 42 / 0 = 18446744073709551615
rem  42 % 0 = 42
div  INT64_MIN / -1 = -9223372036854775808
rem  INT64_MIN % -1 = 0
cas(&x, 5, 9) = 1, x = 9
cas(&x, 5, 7) = 0, x = 9
after lock: l = 1
after unlock: l = 0
```

The first six lines are the answers to Questions 2 and 4: 18446744073709551615 is $2^{64} - 1$ and −9223372036854775808 is $-2^{63}$. The last four lines belong to the next two questions.

## Atomics, ordering and the instruction stream {#atomics}

Questions 5 to 10 move from single instructions to the rules that govern several harts sharing memory, and a hart that rewrites its own code or its own control registers.

### Question 5. LR/SC or compare-and-swap? {#lr-sc}

Most instruction sets offer an atomic compare-and-swap (CAS). The RISC-V A extension builds its read-modify-write sequences from load-reserved and store-conditional instead. Write CAS with them, explain what the pair can detect that CAS cannot, and say what the specification promises about forward progress.

> [!SOLUTION] Show solution
>
> 1. `lr.d` loads a doubleword and registers a reservation on the memory around it; `sc.d` stores only if the reservation is still valid and writes 0 to its destination register on success and a nonzero value on failure. CAS then takes four instructions in its loop:
>
>    ```asm id="cas-asm"
>    # long cas64(long *p, long expected, long desired): 1 if *p was swapped, else 0
>    cas64:  lr.d.aqrl t0, (a0)       # load *p and reserve it
>            bne     t0, a1, 1f       # not the expected value: fail
>            sc.d.rl t1, a2, (a0)     # store only if the reservation still holds
>            bnez    t1, cas64        # reservation lost: try again
>            li      a0, 1
>            ret
>    1:      li      a0, 0
>            ret
>    ```
>
>    The `.aqrl` and `.rl` suffixes give the sequence the ordering of a sequentially consistent C11 compare-exchange, as [the atomics chapter](/riscv-atomics-lr-sc-and-amos#c11) explains. The run above shows the two outcomes: `cas(&x, 5, 9)` succeeds and returns 1 with `x` = 9, and a second `cas(&x, 5, 7)` fails and returns 0 because `x` is no longer 5.
> 2. The first reason for the split is the instruction format. CAS needs three source operands (the address, the expected value and the new value), while each of LR and SC reads at most two registers, like every instruction in the base integer formats. (The floating-point fused multiply-adds have a special R4 format with three sources, and Zacas's amocas, step 5, reads rd as its third source.)
> 3. The second reason is the ABA problem. CAS compares values, so if another thread changes a pointer from A to B and back to A between the load and the CAS, the CAS succeeds although the structure has changed underneath it. An SC fails if any other hart has written to the reserved memory since the LR, even if it wrote the old value back. SC may also fail for reasons of its own (the reservation may cover more than the one doubleword, and an interrupt can clear it), so every SC sits in a retry loop.
> 4. Forward progress is promised only for a [constrained LR/SC loop](/riscv-atomics-lr-sc-and-amos#constrained): at most 16 instructions placed one after another in memory, with only base-ISA instructions between the LR and the SC (no loads, stores, backward jumps, taken backward branches, `jalr`, fences or system instructions), and an SC to the same address and size as the LR. The loop above qualifies. For such a loop the hardware guarantees that the SC eventually succeeds; an unconstrained sequence might never succeed on some implementations.
> 5. Later extensions added what LR/SC does not give. Zacas adds `amocas.w`, `amocas.d` and `amocas.q`, a real CAS, which helps when translating code written for CAS machines and for double-width CAS on two registers.

<Quiz id="q3" />

### Question 6. A spinlock with aq and rl {#spinlock}

Write acquire and release functions for a spinlock. What do the aq and rl bits on an atomic instruction promise, and what goes wrong if the release is a plain `sw zero, 0(a0)`?

> [!SOLUTION] Show solution
>
> 1. The specification's own example is a test-and-test-and-set lock built from `amoswap`:
>
>    ```asm id="lock-asm"
>    # void lock(int *l): spin until *l goes from 0 to 1 here
>    lock:   li      t0, 1
>    1:      lw      t1, (a0)         # wait until the lock looks free
>            bnez    t1, 1b
>            amoswap.w.aq t1, t0, (a0) # try to take it
>            bnez    t1, 1b           # another hart took it first
>            ret
>
>    # void unlock(int *l): store 0, after everything the critical section did
>    unlock: amoswap.w.rl zero, zero, (a0)
>            ret
>    ```
>
>    The plain `lw` loop spins on a cached copy of the lock and only tries the atomic swap when the lock looks free, which keeps the cache line from bouncing between harts. The run above prints `l = 1` after `lock` and `l = 0` after `unlock`.
> 2. An atomic with [aq set](/riscv-atomics-lr-sc-and-amos#aq-rl) is an acquire: no later memory operation of this hart can be observed before it. With rl set it is a release: it cannot be observed before any earlier memory operation of this hart. With both set it is sequentially consistent. So nothing in the critical section can move above the `amoswap.w.aq`, and nothing can move below the `amoswap.w.rl`.
> 3. A plain `sw zero, 0(a0)` has no ordering. Under the RISC-V memory model the store that frees the lock may become visible to other harts before the stores of the critical section, and even before its loads have read their values. Another hart can then take the lock and read data that the first hart has not finished writing, or write new data that the first hart's late loads then read.
> 4. The fence forms are equivalent but order more than necessary: `fence rw, w` before a plain store gives a release, and `fence r, rw` after a plain atomic gives an acquire. The specification notes that the aq and rl bits were added so that C11 acquire and release map onto single instructions.

### Question 7. RVWMO against TSO {#rvwmo}

Two harts share two doublewords, `data` and `flag`, both 0 at the start. Hart 0 writes `data` and then `flag`; hart 1 reads `flag` and then `data`:

| Hart 0 | Hart 1 |
|---|---|
| store 1 to `data` | load `flag` into r1 |
| store 1 to `flag` | load `data` into r2 |

Can hart 1 end with r1 = 1 and r2 = 0 on RISC-V? On x86? What is the cheapest fix, and what does the Ztso extension change?

> [!SOLUTION] Show solution
>
> 1. On RISC-V the outcome r1 = 1, r2 = 0 is allowed. The RVWMO memory model ([Loads, stores and the memory model](/riscv-loads-stores-and-memory-ordering#rvwmo)) lets two stores to different addresses become visible in either order, and lets two loads from different addresses be satisfied in either order. Either reordering alone produces the outcome.
> 2. On x86, which follows total store order (TSO), the outcome is forbidden. TSO keeps stores in order with stores and loads in order with loads; the only reordering it allows is a later load passing an earlier store, through the store buffer.
> 3. The fix on RISC-V is a `fence w, w` between hart 0's two stores and a `fence r, r` between hart 1's two loads. A release store for `flag` and an acquire load for `flag` (as in Question 6) do the same job.
> 4. The [store-buffering test](/riscv-loads-stores-and-memory-ordering#litmus) is the classic follow-up: hart 0 stores 1 to `x` and loads `y`, hart 1 stores 1 to `y` and loads `x`, and both loads return 0. TSO allows that outcome as well, because each store can wait in its store buffer while the following load goes ahead. Forbidding it requires ordering each hart's store before its own later load. On RISC-V `fence w, r` between the two is enough (compilers emit the stronger `fence rw, rw` for a sequentially consistent access), and on x86 it takes `mfence` or a locked instruction.
> 5. [Ztso](/riscv-loads-stores-and-memory-ordering#fence-tso) is an extension under which the hardware guarantees TSO for all memory accesses. Binary translators that run x86 code, and code compiled for Ztso, can then leave out the fences that TSO makes unnecessary. Code written for RVWMO runs correctly on a Ztso machine; code that relies on Ztso does not run correctly on an ordinary RVWMO machine.

<Quiz id="q4" />

### Question 8. fence.i and a JIT compiler {#fence-i}

A JIT compiler writes machine code into a buffer with ordinary stores and then jumps into the buffer. What instruction must come in between, and why? What changes when the program runs threads on several harts?

> [!SOLUTION] Show solution
>
> 1. On RISC-V, instruction fetch is not required to see the stores the same hart has just made: the instruction cache may hold old bytes, and the fetch unit may already have fetched past the jump. `fence.i` makes all of this hart's earlier stores visible to its own later instruction fetches. The sequence is: store the code, `fence.i`, jump. [The CSR and fence.i chapter](/riscv-csrs-fence-i-and-the-extension-landscape#fence-i) covers it in detail.
> 2. `fence.i` is local to one hart. If another hart may run the new code, the writing hart executes a data `fence` and then asks every such hart to execute `fence.i`. User code cannot do that itself. Linux offers the `riscv_flush_icache` system call (which GCC's `__builtin___clear_cache` calls), and the kernel uses inter-processor interrupts or the SBI remote `fence.i` call to reach the other harts. The kernel also has to handle a thread that moves to another hart after its own `fence.i`.
> 3. `fence.i` belongs to its own extension, Zifencei, which the G in RV64GC includes. The specification gives two reasons for moving it out of the base ISA: on machines whose instruction cache does not snoop the data cache it means flushing whole caches, which is expensive, and since it only synchronises the local hart it is too weak for user code that the operating system may move between harts.

### Question 9. Two-byte instructions and the trap return address {#compressed}

A machine-mode handler for breakpoints finds `mepc` = 0x2000 and wants to return to the instruction after the breakpoint. Why is `mepc + 4` not always right, and what should the handler compute? Also: what happens when `jalr` jumps to an address that is a multiple of 2 but not of 4, with and without the C extension?

> [!SOLUTION] Show solution
>
> 1. `mepc` points at the `ebreak` itself, and with the C extension the breakpoint may be the 2-byte `c.ebreak`. [The compressed-instructions chapter](/riscv-compressed-instructions#two-lengths) shows how the length is encoded: if the two lowest bits of the first halfword are 11, the instruction is 4 bytes long, and otherwise it is 2 bytes. The handler reads the halfword at `mepc` and adds 2 or 4. The trap handler of [Bare-Metal Labs I](/riscv-bare-metal-labs-1#lab4) computes the length this way.
> 2. `c.ebreak` encodes as 0x9002, whose two lowest bits are 10, so it is 2 bytes long and the handler sets `mepc` to 0x2002 before its `mret`. A 4-byte `ebreak` (0x00100073, low bits 11) would give 0x2004 instead. An `ecall` has no compressed form, so after an `ecall` the step is always 4.
> 3. With the [C extension](/riscv-compressed-instructions#ialign), IALIGN is 16: instructions may start at any even address, so a `jalr` to an address that is 2 more than a multiple of 4 is fine. Without the C extension, IALIGN is 32, and a taken branch or jump to an address that is not 4-byte aligned raises an instruction-address-misaligned exception, cause 0. The exception is reported on the jump, with `mepc` pointing at the jump, so the handler knows where the bad target came from. `jalr` itself always clears bit 0 of the computed target.

> [!DEEPER] Going deeper
> With 2-byte alignment, a 4-byte instruction can start 2 bytes before the end of a page and straddle into the next one. If fetching the second half faults, `mepc` (or `sepc`) still points at the start of the instruction, while `mtval` (or `stval`), if the hart writes it, holds the address of the part that faulted, which is in the second page. A page-fault handler that maps the page named by `stval` and returns therefore does the right thing without special code.

### Question 10. Reading and writing a CSR in one instruction {#csr-rmw}

A kernel function must turn off supervisor interrupts, do some work, and then restore the interrupt-enable bit to whatever it was before. Which CSR instructions does it use? Then: CSR 0xc00 is `cycle`. What happens on `csrr t0, cycle` and on `csrw cycle, t0`, and how can you tell from the number alone?

> [!SOLUTION] Show solution
>
> 1. SIE is bit 1 of `sstatus`, so its mask is $2^1 = 2$. `csrrci t0, sstatus, 2` reads the old `sstatus` into `t0` and clears SIE in the same instruction. To restore, the function keeps only the SIE bit of the saved value, `andi t0, t0, 2`, and sets it again with `csrs sstatus, t0`. Every CSR instruction reads the old value and writes the new one atomically, so no interrupt can arrive between the read and the write. A separate read, modify and write would leave a window in which an interrupt handler could change `sstatus` and have its change undone. [Zicsr](/riscv-csrs-fence-i-and-the-extension-landscape#csr-instructions) has the full set of six instructions.
> 2. The CSR instructions skip the read or the write when the register operand is `x0`. `csrr rd, csr` is `csrrs rd, csr, x0`, which does not write the CSR at all, so it is legal on a read-only CSR and causes no write side effects. `csrw csr, rs` is `csrrw x0, csr, rs`, which does not read the CSR and so causes no read side effects.
> 3. [The CSR number](/riscv-csrs-fence-i-and-the-extension-landscape#csr-address) encodes access rights. Bits 11:10 are 11 for a read-only CSR, and bits 9:8 give the lowest privilege that may access it (0 U, 1 S, 2 hypervisor, 3 M). For 0xc00 bits 11:10 are 3 and bits 9:8 are 0: `cycle` is a read-only user CSR. `csrr t0, cycle` works in U-mode (if M-mode and S-mode allow it through `mcounteren` and `scounteren`), and `csrw cycle, t0` raises an illegal-instruction exception, cause 2, in every mode. The trap handler of [Bare-Metal Labs I](/riscv-bare-metal-labs-1#lab4) used `csrw cycle, zero` as its illegal instruction for this reason. For `mstatus`, 0x300, bits 11:10 are 0 and bits 9:8 are 3, so it is read/write but only from M-mode, and `csrr t0, mstatus` in S-mode is illegal.
> 4. Many CSR fields are [WARL](/riscv-csrs-fence-i-and-the-extension-landscape#field-rules) (write any values, reads legal values): software writes a value and reads the register back to learn what the hart supports. `misa`, the MODE fields of `mtvec` and `satp`, and the PMP address registers are probed this way.

## Traps and the trap CSRs {#traps}

The next two questions follow traps through `medeleg`, `mstatus` and `mtvec`. [Traps I](/riscv-trap-causes) and [Traps II](/riscv-trap-entry-and-return) teach the rules; here they are applied to puzzles.

### Question 11. Who takes each trap, and what does mstatus hold? {#routing}

A hart starts in M-mode. Firmware sets `medeleg` to 0x100 (only bit 8 is set), leaves `mie` at 0 and sets `mstatus.MIE` to 1. Then:

1. M-mode code executes `ecall`. What are `mcause`, MPP, MPIE and MIE inside the handler, and MPP, MPIE and MIE after the handler's `mret`?
2. The firmware drops to S-mode with `mret`, and S-mode drops to U-mode with `sret`. U-mode code executes `ecall`. Which mode takes the trap, and with which cause?
3. The handler for that trap executes `ecall` itself. Which mode takes this one?
4. Back in U-mode, the program executes `ebreak`. Which mode takes it, and where does the exception program counter point?

The program below runs this sequence on QEMU's virt machine without firmware (`-bios none`).

```asm id="route-main"
        la   t0, mtrap
        csrw mtvec, t0                  # direct mode: every trap into M at mtrap
        la   t0, strap
        csrw stvec, t0
        li   t0, 1 << 8
        csrw medeleg, t0                # delegate cause 8 only
        csrsi mstatus, 8                # MIE = 1 (mie is 0: nothing can interrupt)
        ecall                           # Question 11, part 1
        la   a0, s_after
        call puts
        call fields                     # MPP, MPIE and MIE after the mret
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = 1 (S)
        la   t0, kmain
        csrw mepc, t0
        mret                            # to S mode at kmain

umain:  la   sp, ustack_top             # U mode
        ecall                           # Question 11, part 2
        ebreak                          # Question 11, part 4
```

Each handler prints its cause and the fields of the trap stack. The M-mode handler stops the machine after the `ebreak`, and the S-mode handler appears in full in [Question 20](#kernel-entry).

<details><summary>Full program</summary>

```asm id="route-full"
# Traps in all three modes on one hart, for Question 11.
        .equ UART, 0x10000000

        # SAVE and RESTORE: the ten registers the handlers and helpers use
        .macro SAVE
        addi sp, sp, -80
        sd   ra, 0(sp)
        sd   a0, 8(sp)
        sd   a1, 16(sp)
        sd   t0, 24(sp)
        sd   t1, 32(sp)
        sd   t2, 40(sp)
        sd   t3, 48(sp)
        sd   t4, 56(sp)
        sd   s10, 64(sp)
        sd   s11, 72(sp)
        .endm
        .macro RESTORE
        ld   ra, 0(sp)
        ld   a0, 8(sp)
        ld   a1, 16(sp)
        ld   t0, 24(sp)
        ld   t1, 32(sp)
        ld   t2, 40(sp)
        ld   t3, 48(sp)
        ld   t4, 56(sp)
        ld   s10, 64(sp)
        ld   s11, 72(sp)
        addi sp, sp, 80
        .endm

        .option norvc                   # every instruction is 4 bytes
        .option norelax
        .section .text.init
        .globl _start
_start:                                 # M mode, after reset
        li   t0, -1
        csrw pmpaddr0, t0               # PMP: S and U mode may reach all memory
        li   t0, 0x1f
        csrw pmpcfg0, t0
        la   t0, mstack_top
        csrw mscratch, t0               # stack for the M-mode handler
        la   t0, kstack_top
        csrw sscratch, t0               # stack for the S-mode handler
        la   t0, mtrap
        csrw mtvec, t0                  # direct mode: every trap into M at mtrap
        la   t0, strap
        csrw stvec, t0
        li   t0, 1 << 8
        csrw medeleg, t0                # delegate cause 8 only
        csrsi mstatus, 8                # MIE = 1 (mie is 0: nothing can interrupt)
        ecall                           # Question 11, part 1
        la   a0, s_after
        call puts
        call fields                     # MPP, MPIE and MIE after the mret
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = 1 (S)
        la   t0, kmain
        csrw mepc, t0
        mret                            # to S mode at kmain

kmain:  la   t0, umain                  # S mode
        csrw sepc, t0
        li   t0, 1 << 8
        csrc sstatus, t0                # SPP = 0 (U)
        sret                            # to U mode at umain

umain:  la   sp, ustack_top             # U mode
        ecall                           # Question 11, part 2
        ebreak                          # Question 11, part 4

# ---- the S-mode trap handler: a minimal kernel entry
        .balign 4
strap:  csrrw sp, sscratch, sp          # sp = kernel stack, sscratch = user sp
        SAVE                            # the registers this handler uses
        la   a0, s_s
        call puts
        csrr a1, scause
        call hex
        call sfields                    # " SPP=n" and a newline
        ecall                           # Question 11, part 3
        csrr t0, sepc
        addi t0, t0, 4
        csrw sepc, t0                   # return past the ecall
        RESTORE
        csrrw sp, sscratch, sp          # back to the user stack
        sret

# ---- the M-mode trap handler
        .balign 4
mtrap:  csrrw sp, mscratch, sp          # sp = M stack, mscratch = old sp
        SAVE
        la   a0, s_m
        call puts
        csrr a1, mcause
        call hex
        call fields
        csrr t0, mcause
        li   t1, 3
        beq  t0, t1, brk                # the ebreak from U mode: report and stop
        csrr t0, mepc
        addi t0, t0, 4
        csrw mepc, t0                   # return past the ecall
        RESTORE
        csrrw sp, mscratch, sp
        mret
brk:    la   a0, s_brk
        call puts
        csrr a1, mepc
        la   t0, umain
        sub  a1, a1, t0
        call hex
        li   a1, '\n' - '0'
        call digit
        j    pass

# ---- printing through the UART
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

sfields:                                # " SPP=n" from sstatus, newline
        mv   s11, ra
        csrr s10, sstatus
        la   a0, s_spp
        call puts
        srli a1, s10, 8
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
s_m:     .asciz "M: mcause="
s_s:     .asciz "S: scause="
s_after: .asciz "M after mret:"
s_brk:   .asciz "ebreak at umain+"
s_mpp:   .asciz " MPP="
s_mpie:  .asciz " MPIE="
s_mie:   .asciz " MIE="
s_spp:   .asciz " SPP="

        .section .bss
        .balign 16
        .space 1024
mstack_top:
        .space 1024
kstack_top:
        .space 1024
ustack_top:
```

</details>

> [!SOLUTION] Show solution
>
> 1. An `ecall` from M-mode has cause 11 (0xb), and `medeleg` bit 11 is read-only zero, so an M-mode `ecall` can never be delegated. Trap entry copies MIE into MPIE, clears MIE and writes the old mode, 3, into MPP: inside the handler MPP = 3, MPIE = 1 and MIE = 0. The `mret` returns to M-mode (the mode in MPP), copies MPIE back into MIE, sets MPIE to 1 and sets MPP to the least privileged mode the hart supports, which is U, 0. After it MPP = 0, MPIE = 1 and MIE = 1, the second line of the output below.
> 2. The U-mode `ecall` has cause 8. Bit 8 of `medeleg` is set and the trap comes from a mode below M, so it is taken in S-mode, with `scause` = 8 and SPP = 0 because it came from U-mode.
> 3. The `ecall` in the S-mode handler has cause 9, and bit 9 of `medeleg` is clear, so M-mode takes it, with MPP = 1 (S). Had bit 9 been set, the trap would have gone to S-mode, a horizontal trap. Delegation can never send a trap to a less privileged mode than the one it came from: an exception in M-mode is always taken in M-mode, whatever `medeleg` says.
> 4. The `ebreak` has cause 3, bit 3 is clear, so M-mode takes it with MPP = 0. `mepc` points at the `ebreak` itself, 12 bytes after `umain`: the `la` before the `ecall` is two 4-byte instructions and the `ecall` is a third. That is why the last line of the run below prints `umain+0xc`.
> 5. The general rule for exceptions, from [delegation in Traps I](/riscv-trap-causes#delegation): a trap from mode y with cause c is taken in S-mode when y is S or U and bit c of `medeleg` is set, and in M-mode otherwise. Interrupts follow `mideleg` in the same way, and the interrupt's own bit in `mie` (or `sie`) must be set. The global enable matters only when the hart already runs in the target mode: in a less privileged mode the interrupt is taken whatever SIE or MIE says, and an interrupt delegated to S-mode is never taken while the hart runs in M-mode.

QEMU prints the following, and Figure 1 draws the trip.

```text id="route-out"
M: mcause=0xb MPP=3 MPIE=1 MIE=0
M after mret: MPP=0 MPIE=1 MIE=1
S: scause=0x8 SPP=0
M: mcause=0x9 MPP=1 MPIE=1 MIE=0
M: mcause=0x3 MPP=0 MPIE=1 MIE=0
ebreak at umain+0xc
```

![A timeline with three horizontal lanes, M at the top, S in the middle and U at the bottom, and a thick line showing which mode the hart is in over time. It starts in M, takes a trap into M itself marked 11, drops to S and then to U, rises to S on a trap marked 8, rises to M on a trap marked 9, drops back to S and then to U, and finally rises from U to M on a trap marked 3. Traps are drawn as red upward arrows labelled with their cause codes, and mret and sret as blue downward arrows.](figures/route.svg)

*Figure 1. The four traps of Question 11. Only cause 8 is delegated, so it is the only trap taken in S-mode.*

<Quiz id="q5" />

### Question 12. Where does a vectored mtvec send each trap? {#vectored}

`mtvec` holds 0x2001 on a hart that implements vectored mode. Where does the hart jump for a machine timer interrupt, a machine external interrupt, an illegal-instruction exception and an `ecall`? What does `mcause` hold for the timer interrupt?

> [!SOLUTION] Show solution
>
> 1. The low two bits of [`mtvec`](/riscv-trap-entry-and-return#xtvec) are MODE and the rest is BASE. Here MODE = 1, which means vectored, and BASE = 0x2000 with the low bits cleared.
> 2. In vectored mode an interrupt with cause $c$ enters at $\text{BASE} + 4c$, and every exception enters at BASE:
>
>    $$
>    \begin{aligned}
>    \text{timer, } c = 7&: \texttt{0x2000} + 28\\
>    &\quad = \texttt{0x201c},\\
>    \text{external, } c = 11&: \texttt{0x2000} + 44\\
>    &\quad = \texttt{0x202c}.
>    \end{aligned}
>    $$
>
>    The illegal-instruction exception and the `ecall` both enter at 0x2000, and the handler there reads `mcause` to tell them apart.
> 3. For the timer interrupt, `mcause` has its top bit, bit 63, set to mark an interrupt and the code 7 in the low bits, so as a signed number it is negative. A handler tests that with `bltz` before it looks at the code.
> 4. BASE must be at least 4-byte aligned, and an implementation may demand more in vectored mode; software aligns the table generously and reads `mtvec` back after writing it. Each table entry is one 4-byte instruction, usually a `j`. If the assembler compresses some entries to 2-byte `c.j`, the table no longer has 4-byte slots, which is why vector tables are assembled with compression turned off.

<Quiz id="q6" />

## Virtual memory and protection {#memory}

Questions 13 to 16 cover Sv39 translation, the TLB, the two `sstatus` bits that change page permissions, and physical memory protection.

### Question 13. Splitting an Sv39 address, and a misaligned superpage {#sv39}

1. Split the Sv39 virtual address 0x403123 into its three VPN fields and its page offset. How many page-table entries does the hardware read to translate it, and which entry of each table?
2. Is 0x4000000000 a valid Sv39 virtual address?
3. A kernel writes a leaf PTE at level 1, a 2 MiB megapage, whose PPN points at physical address 0x80100000 in RAM. What happens on the first access through it?

> [!SOLUTION] Show solution
>
> 1. Take 12 bits for the offset and 9 bits for each VPN, from the low end:
>
>    $$
>    \begin{aligned}
>    \text{offset} &= \texttt{0x403123} \bmod 2^{12}\\
>    &= \texttt{0x123},\\
>    \text{VPN}[0] &= (\texttt{0x403123} \gg 12)\\
>    &\quad \bmod 2^{9} = 3,\\
>    \text{VPN}[1] &= (\texttt{0x403123} \gg 21)\\
>    &\quad \bmod 2^{9} = 2,\\
>    \text{VPN}[2] &= \texttt{0x403123} \gg 30\\
>    &= 0.
>    \end{aligned}
>    $$
>
>    The walk reads three PTEs: entry 0 of the root table (whose page number is in `satp`), entry 2 of the level-1 table it points to, and entry 3 of the level-0 table, which is the leaf. The physical address is 0x123 plus the leaf's PPN times 4096. Each table fills one 4 KiB page with 512 entries of 8 bytes, which is why each index has 9 bits. [Sv39 page tables](/riscv-sv39-page-tables#walk) works through the walk step by step.
> 2. 0x4000000000 is $2^{38}$: bit 38 is 1, but bits 63 to 39 are 0. Sv39 requires bits 63 to 39 to equal bit 38, so this address is invalid, and any access to it raises a page fault. The valid addresses form two halves of 256 GiB each: 0 to 0x3fffffffff at the bottom and 0xffffffc000000000 upward at the top.
> 3. A leaf at level 1 maps 2 MiB, so its PPN must be a multiple of 512 pages: PPN[0], the low 9 bits of the PPN, must be 0. Here the PPN is $\texttt{0x80100000} \gg 12 = \texttt{0x80100}$, and its low 9 bits are 0x100, so the PTE is a misaligned [superpage](/riscv-sv39-page-tables#superpages). The walk stops and raises a page fault of the access type: cause 13 for a load, 15 for a store, 12 for an instruction fetch. The address 0x80100000 is 1 MiB aligned, which is not enough. The fix is a 2 MiB-aligned physical address such as 0x80000000 or 0x80200000, or 512 ordinary 4 KiB pages.

Figure 2 draws the split and the walk from part 1.

![A 64-bit virtual address drawn as five boxes from bit 63 on the left to bit 0 on the right: bits 63 to 39 must copy bit 38 (25 bits, here 0), VPN[2] in bits 38 to 30 (9 bits, here 0), VPN[1] in bits 29 to 21 (9 bits, here 2), VPN[0] in bits 20 to 12 (9 bits, here 3) and the page offset in bits 11 to 0 (12 bits, here 0x123). Below, four boxes joined by arrows show the walk: entry 0 of the root table, entry 2 of the level-1 table, entry 3 of the level-0 table, and the byte at offset 0x123 in the page.](figures/sv39-split.svg)

*Figure 2. The Sv39 address 0x403123 split into its fields, and the walk it drives: one entry from each of three tables, then the offset into the page.*

### Question 14. In what order do the page table, satp and sfence.vma go? {#satp-sfence}

S-mode code has built an Sv39 page table in memory and wants to turn translation on. Give the instruction sequence and say why each fence is there. Then: the kernel unmaps a page that a thread on another hart may have used. What must happen before the physical page can be reused?

> [!SOLUTION] Show solution
>
> 1. The sequence is: the stores that build the tables, `sfence.vma zero, zero`, `csrw satp, t0`, `sfence.vma zero, zero`. `satp` holds MODE in bits 63:60 (8 for Sv39), the ASID in bits 59:44 and the root table's physical page number in bits 43:0, so a root table at page number 0x80001 with ASID 0 gives MODE 8 and PPN 0x80001 in `satp`.
> 2. The privileged specification says that writing `satp` neither orders earlier page-table stores before later translations nor invalidates cached translations. The first `sfence.vma` makes the stores that built the table visible to the hardware walker, and the second removes any stale translations for the address space. [satp, the TLB and page faults](/riscv-satp-tlb-and-page-faults#tlb) explains both, and [Bare-Metal Labs II](/riscv-bare-metal-labs-2#pt-satp) compares this with turning translation on from M-mode.
> 3. The instruction after `csrw satp` is fetched through the new translation. The code that turns translation on must therefore be mapped at the same virtual address in the new table, which is why kernels identity-map their start-up code or jump through a page mapped at the same address in both worlds.
> 4. To unmap a page, the kernel clears the PTE and runs `sfence.vma` with the page's virtual address and the ASID on its own hart. Other harts may still hold the old translation, so the kernel asks them to fence too, with an inter-processor interrupt or the SBI remote `sfence.vma` call, and waits until all of them have done it. Only then may the physical page be freed. If it is reused earlier, a thread on another hart can still write through its stale TLB entry into memory that now belongs to someone else. This is a TLB shootdown.
> 5. With [ASIDs](/riscv-satp-tlb-and-page-faults#asid), switching `satp` between processes that have different ASIDs needs no flush, because the TLB tags each entry with its ASID.

### Question 15. SUM, MXR and the user pointer {#sum-mxr}

A system call passes the kernel a pointer to a user buffer. The kernel's load from that buffer raises a load page fault, although the page is mapped and readable. Why, and what is the right fix? What does MXR do, and can S-mode code ever execute from a user page?

> [!SOLUTION] Show solution
>
> 1. The page's PTE has U = 1, and with `sstatus.SUM` = 0 every S-mode load or store to a U page faults: a load page fault, cause 13, or a store page fault, cause 15. SUM is bit 18, so its mask is 0x40000, which is $2^{18}$.
> 2. The fix is to set SUM only around the copy and clear it straight after, as Linux does in its user-copy functions. Leaving SUM set all the time would let a kernel bug follow a user-supplied pointer without any fault, the attack that SMAP blocks on x86.
> 3. S-mode can never execute code from a U page, whatever SUM says, much like SMEP on x86. SUM only affects loads and stores.
> 4. MXR (make executable readable, bit 19) lets loads succeed on pages that are executable but not readable. An emulator for a trapped instruction uses it to read the instruction from an execute-only page.
> 5. Neither bit changes PMP or PMA checks: they only change how the permission bits in PTEs are read. [The page-fault chapter](/riscv-satp-tlb-and-page-faults#sum-mxr) has the full rules.

### Question 16. A NAPOT PMP region {#pmp}

M-mode firmware wants to give S-mode and U-mode read, write and execute access to the 64 KiB starting at 0x80000000, using PMP entry 0 in NAPOT mode. What goes into `pmpaddr0`, and what into the low byte of `pmpcfg0`? What would a TOR version need? What happens to an S-mode access outside the region?

> [!SOLUTION] Show solution
>
> 1. A `pmpaddr` register holds a physical address shifted right by 2. In NAPOT mode the low bits also encode the size: $k$ trailing ones mean a region of $2^{k+3}$ bytes, aligned to its size. For 64 KiB, $2^{16} = 2^{k+3}$ gives $k = 13$, thirteen ones, which is 0x1fff:
>
>    $$
>    \begin{aligned}
>    &\texttt{0x80000000} \gg 2\\
>    &\quad = \texttt{0x20000000},\\
>    &65536 / 8 - 1 = 8191\\
>    &\quad = \texttt{0x1fff}.
>    \end{aligned}
>    $$
>
>    `pmpaddr0` holds the OR of the two, 0x20000000 with 0x1fff in its low bits. The base must be aligned to the size, and 0x80000000 is.
> 2. The configuration byte has R in bit 0, W in bit 1, X in bit 2 and the address-matching mode A in bits 4:3, where NAPOT is 3. That gives 0x1f, which is $1 + 2 + 4 + 3 \cdot 8 = 31$. With the lock bit L (bit 7) clear, M-mode is not checked against this entry. Setting L, 0x9f, makes the entry apply to M-mode as well and freezes it until reset.
> 3. A TOR entry $i$ matches addresses $a$ with $\texttt{pmpaddr}_{i-1} \cdot 4 \le a < \texttt{pmpaddr}_i \cdot 4$, so a TOR version uses two entries: entry 0 holds the base shifted right by 2 with A = OFF, and entry 1 holds the end (the base plus 64 KiB) shifted right by 2 with A = TOR and the permissions. TOR suits regions whose size is not a power of two or whose base is not aligned to its size.
> 4. The lowest-numbered entry that matches decides. When no entry matches, an M-mode access succeeds, but an S- or U-mode access fails as soon as the hart implements at least one PMP entry: an instruction access fault (cause 1), a load access fault (5) or a store access fault (7). That is why every bare-metal program in this series [opens a PMP entry](/riscv-bare-metal-labs-2#harness) before its first `mret` to S-mode or U-mode. [Physical memory protection](/riscv-pmp#modes) has the full matching rules.

<Quiz id="q7" />

## Timers, interrupts and boot {#platform}

The last group of questions is about the devices around the hart on QEMU's virt machine and about the firmware that starts the kernel.

### Question 17. A 100 Hz tick with the CLINT and with Sstc {#timer}

On QEMU's virt machine, `mtime` counts at 10 MHz. An M-mode kernel wants a timer interrupt every 10 ms on hart 3. Which address does it write, which value goes there, and how does the handler clear the interrupt? How does an S-mode kernel get the same tick with the Sstc extension, and how without it?

> [!SOLUTION] Show solution
>
> 1. One tick lasts $10\,000\,000 / 100 = 100\,000$ timer counts. On QEMU's virt machine the CLINT sits at 0x2000000, `mtime` at 0x200bff8, and hart $h$'s `mtimecmp` at $\texttt{0x2004000} + 8h$, so hart 3's `mtimecmp` is at 0x2004018 in the CLINT. [Timers](/riscv-timers-clint-and-sstc#clint) has the layout.
> 2. The machine timer interrupt is pending while `mtime` ≥ `mtimecmp`. `mip.MTIP` is read-only, so the only way to clear it is to write a later value to `mtimecmp`. If `mtime` reads 1000000 when the kernel starts, it writes 1100000, and each handler adds 100000 to the previous compare value: 1200000, 1300000 and so on. Adding to the old compare value, rather than to the `mtime` the handler reads, keeps the handler's own delay from building up into drift.
> 3. With [Sstc](/riscv-timers-clint-and-sstc#sstc), S-mode writes its own compare register, the `stimecmp` CSR, and the supervisor timer interrupt is pending while `time` ≥ `stimecmp`. M-mode must first set `menvcfg.STCE` (bit 63) and allow S-mode to read `time` through `mcounteren`.
> 4. Without Sstc, the kernel calls the SBI timer extension's `set_timer` function. The firmware writes `mtimecmp`, takes the machine timer interrupt itself, and sets `mip.STIP` to pass it on to S-mode, which calls `set_timer` again to clear it. Every tick then costs two extra trips into M-mode, which is the reason Sstc exists. [The timer chapter's relay](/riscv-timers-clint-and-sstc#relay) shows these steps, and the timer lab of [Bare-Metal Labs II](/riscv-bare-metal-labs-2#lab-timer) builds both paths, with a relay that passes the tick as SSIP.

### Question 18. The PLIC claim and complete handshake {#plic}

The UART on QEMU's virt machine is PLIC source 10. Hart 1's S-mode kernel takes a supervisor external interrupt. What does the handler read and write, at which address, and what happens if it forgets the last step?

> [!SOLUTION] Show solution
>
> 1. QEMU gives every hart two PLIC contexts, M-mode first and S-mode second, so hart $h$'s S-mode context is $2h + 1$, context 3 for hart 1.
> 2. Each context has a 4 KiB page of registers starting at offset 0x200000 from the PLIC base, with the priority threshold at offset 0 and the claim/complete register at offset 4. With the PLIC at 0xc000000:
>
>    $$
>    \begin{aligned}
>    \text{claim} &= \texttt{0xc000000}\\
>    &\quad + \texttt{0x200000}\\
>    &\quad + 3 \cdot \texttt{0x1000} + 4\\
>    &= \texttt{0xc203004}.
>    \end{aligned}
>    $$
>
>    Source 10's priority is at $\texttt{0xc000000} + 4 \cdot 10$, and its enable bit for context 3 is bit 10 of the word at $\texttt{0xc000000} + \texttt{0x2000} + 3 \cdot \texttt{0x80} = \texttt{0xc002180}$.
> 3. The handler reads the claim register and gets 10, the highest-priority pending source enabled for this context; the read also clears its pending bit. It services the UART, reading characters until the UART's own interrupt condition is gone, and then writes 10 back to the same register to signal completion. A claim can return 0 when another hart has already claimed the interrupt, and the handler must then simply return.
> 4. Until the completion arrives, the PLIC forwards no further request from that source. A handler that forgets to complete therefore silences the UART for good, while the other sources keep working. A source with priority 0 never interrupts, and a context ignores every source whose priority is at or below its threshold. [The PLIC chapter](/riscv-plic#claim-complete) covers gateways and priorities.

<Quiz id="q8" />

### Question 19. From reset to the kernel's first instruction {#boot}

On QEMU's virt machine with its default firmware, follow hart 0 from reset to the first instruction of an S-mode kernel. Which addresses and modes does it pass through, and what does the kernel find in `a0` and `a1`? How does the kernel then print a character through the firmware, and what changes with `-bios none`?

> [!SOLUTION] Show solution
>
> 1. Every hart resets in M-mode at 0x1000, in [QEMU's boot ROM](/riscv-boot-sbi-and-device-trees#boot-rom). The few instructions there load `a0` with the hart ID and `a1` with the address of the device tree and jump to 0x80000000, the start of RAM.
> 2. At 0x80000000 runs the firmware, OpenSBI, in M-mode. It sets up PMP, delegates the usual exceptions and interrupts to S-mode, and enters the kernel with an `mret` to S-mode at 0x80200000, the next 2 MiB boundary after itself, passing the hart ID in `a0` and the physical address of the device tree in `a1`. [The boot chapter](/riscv-boot-sbi-and-device-trees#bios-none) follows each step.
> 3. The kernel talks to the firmware through [the SBI](/riscv-boot-sbi-and-device-trees#sbi) with `ecall` from S-mode: `a7` holds the extension ID, `a6` the function ID and `a0` to `a5` the arguments, and the call returns an error code in `a0` (0 for success, −2 when the call is not supported) and a value in `a1`. To print a character, the kernel calls function 2 of the debug console extension, `console_write_byte`, with the byte in `a0`. Old kernels use the legacy `console_putchar`, extension ID 1, which is deprecated.
> 4. With `-bios none`, the boot ROM jumps straight to the program at 0x80000000, which then runs in M-mode with no firmware underneath it and no SBI to call. Every bare-metal program in this series starts that way.

## Question 20. Design a minimal kernel trap entry {#kernel-entry}

The last question is a design question. Design the S-mode code that runs first on every trap from U-mode in a small kernel. Where does `stvec` point, how does the code get a stack without overwriting a user register, what does it save, and how does it return? The S-mode handler of Question 11 is a cut-down version:

```asm id="route-strap"
        .balign 4
strap:  csrrw sp, sscratch, sp          # sp = kernel stack, sscratch = user sp
        SAVE                            # the registers this handler uses
        la   a0, s_s
        call puts
        csrr a1, scause
        call hex
        call sfields                    # " SPP=n" and a newline
        ecall                           # Question 11, part 3
        csrr t0, sepc
        addi t0, t0, 4
        csrw sepc, t0                   # return past the ecall
        RESTORE
        csrrw sp, sscratch, sp          # back to the user stack
        sret
```

The closing exercise of [Bare-Metal Labs II](/riscv-bare-metal-labs-2#tasks-switch) is a fuller one, which saves every register in a frame per task.

> [!SOLUTION] Show solution
>
> 1. `stvec` points, in direct mode, at an entry routine aligned to at least 4 bytes. The hardware has already saved the user pc in `sepc`, the cause in `scause` and `stval`, the old SIE in SPIE and the old mode in SPP, and it has cleared SIE, so no interrupt into S-mode can arrive yet.
> 2. Every general register still holds a user value, so the entry has no free register to work with. [`sscratch`](/riscv-trap-entry-and-return#context-save) solves that: while the hart runs user code, it holds the top of this thread's kernel stack (or a pointer to a per-thread area). `csrrw sp, sscratch, sp` swaps the two in one instruction, so `sp` becomes the kernel stack and `sscratch` keeps the user's `sp`.
> 3. A real kernel then saves all 31 general registers (`x0` needs no saving), which is $31 \cdot 8 = 248$ bytes, rounded up to 256 bytes to keep `sp` 16-byte aligned as the calling convention requires. It also saves `sepc` and `sstatus`, because a later trap or a switch to another thread overwrites them. The program above saves only the ten registers its handler and helpers use, since it never switches threads.
> 4. It calls a C function with a pointer to the saved frame in `a0`. For a system call the handler adds 4 to the saved `sepc`, so that the return lands after the `ecall`.
> 5. On the way out it restores `sepc`, `sstatus` and the registers, swaps `sp` and `sscratch` back, and executes `sret`, which returns to the mode in SPP and restores SIE from SPIE.
> 6. Traps that arrive while the kernel itself runs need one more decision, because `sscratch` then does not hold a stack for the swap. Linux keeps `sscratch` at 0 while the kernel runs and tests the swapped value for zero; other kernels check `sstatus.SPP` or point `stvec` at a separate kernel-mode entry while in the kernel. Interrupts stay off until the handler has saved `sepc`, `scause` and `sstatus`; only then may it set SIE again to allow nested interrupts.

The same design question comes back in [Part V](/h-extension-modes-and-csrs) with one more mode in play: on a hart with the hypervisor extension, the trap entry must also find out whether the hart was running a guest, which is the subject of the next chapter.
