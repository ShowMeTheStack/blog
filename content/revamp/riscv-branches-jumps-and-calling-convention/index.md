---
title: "Branches, Jumps and the RISC-V Calling Convention"
slug: "riscv-branches-jumps-and-calling-convention"
date: "2026-12-22"
updated: "2026-12-22"
description: "How RISC-V branches compare two registers, how far branches and jumps reach, how jal and jalr make calls and returns, and the LP64 calling convention with its prologues, epilogues and frame pointer, checked against real assembler and GCC output."
tags: [risc-v, assembly, branches, calling-convention, stack-frame, abi]
series: "riscv"
series_order: 4
teaches: [riscv-compare-and-branch, branch-and-jump-ranges, jal-jalr-linking, riscv-lp64-calling-convention, riscv-prologue-epilogue, frame-pointer-s0, compiling-c-to-riscv]
mentions: [calling-convention-overview, call-stack, stack-frame, return-address, branches-and-jumps, abi-register-names]
prerequisites: [riscv-registers-and-integer-instructions, how-do-functions-work-in-c]
merged_from: []
---

The instructions of the previous chapter compute a value and then continue with the next instruction. Programs also have to decide and to come back: an `if` runs one of two pieces of code, a loop returns to its start, and a function call goes somewhere else and later resumes where it left off. This chapter covers the RISC-V instructions that change the program counter, how far each of them reaches, and the calling convention, the set of rules that lets functions written by different people and compiled by different compilers call each other. It ends by reading what GCC makes of a recursive function, a call with nine arguments and a tail call.

**Prerequisites:** [RV64I: registers, instruction formats and integer arithmetic](/riscv-registers-and-integer-instructions) for the [ABI register names](/riscv-registers-and-integer-instructions#abi-names) and the [immediate formats](/riscv-registers-and-integer-instructions#immediates), and [how functions work in C](/how-do-functions-work-in-c#call-stack) for the call stack and stack frames in general.

## Compare and branch {#compare-and-branch}

Every `if`, `while` and `for` in C becomes at least one conditional branch: an instruction that either continues with the next instruction or jumps to a target, depending on a condition.

Many processors split this into two steps. On x86-64 or ARM, a compare instruction sets condition flags in a special register, and a later conditional jump reads the flags. RISC-V has no flags register. A branch names two registers, compares them and jumps if the comparison holds, all in one instruction. There are six of them.

| Instruction | Jumps to L when | Comparison |
|:--|:--|:--|
| `beq rs1, rs2, L` | rs1 = rs2 | equality |
| `bne rs1, rs2, L` | rs1 ≠ rs2 | equality |
| `blt rs1, rs2, L` | rs1 < rs2 | signed |
| `bge rs1, rs2, L` | rs1 ≥ rs2 | signed |
| `bltu rs1, rs2, L` | rs1 < rs2 | unsigned |
| `bgeu rs1, rs2, L` | rs1 ≥ rs2 | unsigned |

When the condition holds, the branch is **taken** and execution continues at the label L. When it does not hold, the branch **falls through** to the instruction after it. A RISC-V branch has no delay slot, unlike classic MIPS: after a taken branch, the instruction that follows it in memory does not run. The specification also asks software to assume that a processor meeting a branch for the first time [predicts](/branch-prediction#static-prediction) a backward branch as taken and a forward branch as not taken, so compilers place the common path straight after a forward branch and close loops with a backward one.

Greater-than and less-or-equal are missing because swapping the operands gives them: a > b is the same test as b < a, and a ≤ b is the same as b ≥ a. The assembler accepts `bgt`, `ble`, `bgtu` and `bleu` as **pseudo-instructions** and writes the real instruction with the operands swapped. A second group compares with zero by using `zero` (x0) as one operand.

| Pseudo-instruction | Real instruction |
|:--|:--|
| `bgt a, b, L` | `blt b, a, L` |
| `ble a, b, L` | `bge b, a, L` |
| `bgtu a, b, L` | `bltu b, a, L` |
| `bleu a, b, L` | `bgeu b, a, L` |
| `beqz a, L` and `bnez a, L` | `beq a, zero, L` and `bne a, zero, L` |
| `bltz a, L` and `bgez a, L` | `blt a, zero, L` and `bge a, zero, L` |
| `blez a, L` and `bgtz a, L` | `bge zero, a, L` and `blt zero, a, L` |

**Signed or unsigned.** The same 64 bits can be read in two ways, so the choice of branch matters. Take a0 = −1 and a1 = 1. In [two's complement](/numbers-in-a-computer#twos-complement), −1 is 64 one bits, and read as an unsigned number that is $2^{64} - 1$, the largest 64-bit value. So `blt a0, a1, L` is taken, because −1 < 1, while `bltu a0, a1, L` falls through, because $2^{64} - 1$ is larger than 1. A C compiler picks the branch from the types: comparisons of `long` use `blt` and `bge`, comparisons of `unsigned long` and of pointers use `bltu` and `bgeu`.

The unsigned reading gives a well-known trick. An array index i is valid when 0 ≤ i < n, which looks like two tests. A single `bgeu` does both: a negative i reads as a huge unsigned number, larger than any real array length n, so it is rejected together with every i ≥ n. The program below checks both observations with three small assembly functions. They call nothing, so they need no stack and return with `ret`.

```asm id="bounds" title="bounds.S"
# Leaf functions: they call nothing, so they need no stack frame.
    .text
    .globl below_signed, below_unsigned, in_bounds

below_signed:               # long below_signed(long a, long b)
    blt   a0, a1, 1f        # a < b as signed numbers?
    li    a0, 0
    ret
1:  li    a0, 1
    ret

below_unsigned:             # the same test with bltu
    bltu  a0, a1, 1f        # a < b as unsigned numbers?
    li    a0, 0
    ret
1:  li    a0, 1
    ret

in_bounds:                  # long in_bounds(long i, long n): 0 <= i < n?
    bgeu  a0, a1, 1f        # a negative i looks huge when unsigned
    li    a0, 1
    ret
1:  li    a0, 0
    ret
```

The label `1:` is a **local numeric label**, and `1f` means the nearest label `1` forward (`1b` would search backwards), so every function can reuse the same number; [the directives section](/riscv-assembly-to-executable#directives) of a later chapter lists the other kinds of label. The arguments arrive in a0 and a1 and the result leaves in a0, as the calling convention below requires. A small C program calls the three functions.

<details><summary>Full program</summary>

```c id="bounds-driver" title="bounds_main.c"
#include <stdio.h>

long below_signed(long a, long b);
long below_unsigned(long a, long b);
long in_bounds(long i, long n);

int main(void)
{
    printf("below_signed(-1, 1)   = %ld\n", below_signed(-1, 1));
    printf("below_unsigned(-1, 1) = %ld\n", below_unsigned(-1, 1));
    printf("in_bounds(4, 5)  = %ld\n", in_bounds(4, 5));
    printf("in_bounds(5, 5)  = %ld\n", in_bounds(5, 5));
    printf("in_bounds(-1, 5) = %ld\n", in_bounds(-1, 5));
    return 0;
}
```

</details>

Built with `riscv64-linux-gnu-gcc -static` from both files and run with `qemu-riscv64`, it prints:

```text id="bounds-out"
below_signed(-1, 1)   = 1
below_unsigned(-1, 1) = 0
in_bounds(4, 5)  = 1
in_bounds(5, 5)  = 0
in_bounds(-1, 5) = 0
```

<Quiz id="q1" />

## Where a branch can go {#branch-range}

A branch does not store the address of its target. It stores a distance, the **offset**, which the processor adds to the branch's own address, so the same machine code works wherever the program is loaded. RISC-V measures from the branch itself, while MIPS measures from the instruction after it ([the two side by side](/mips-instruction-set-architecture#branches)).

The B format has room for 12 immediate bits. They hold a 13-bit signed offset whose lowest bit is always zero and is therefore not stored, so every target is an even address. The offset ranges over

$$
-2^{12} = -4096 \;\text{ to }\; 2^{12} - 2 = 4094 \text{ bytes},
$$

which the specification calls ±4 KiB. [The previous chapter](/riscv-registers-and-integer-instructions#immediates) shows where the 12 bits sit in the instruction word.

Every base instruction is 4 bytes long, so counting in units of 2 bytes looks wasteful. The reason is the C extension, which adds 16-bit [compressed instructions](/riscv-compressed-instructions#ialign); with it a target may sit at any even address. The base encoding counts in 2-byte steps so that one format serves both kinds of machine.

![A horizontal address line. A beq instruction sits at 0x1000, and a shaded band around it runs from 0x0, which is 4096 bytes below, to 0x1ffe, which is 4094 bytes above: everything a branch at 0x1000 can reach. An arrow from the branch goes back 8 bytes to its target 0xff8, and below, a longer bar marks the reach of jal, about 1 MiB each way, drawn far shorter than its true length.](figures/branch-reach.svg)

*Figure 1. A branch reaches 4096 bytes back and 4094 bytes forward from its own address; jal reaches about 1 MiB each way.*

**An example.** A `beq` at address 0x1000 with offset −8 jumps, if taken, to $\text{0x1000} - 8 = \text{0xff8}$. A branch at 0x1000 can reach any even address from $\text{0x1000} - 4096 = \text{0x0}$ up to $\text{0x1000} + 4094 = \text{0x1ffe}$.

**Jumps reach farther.** `jal` (jump and link) uses the J format, which gives up a branch's second register field and its funct3 field to store a 21-bit offset, again with an implicit bit 0:

$$
\begin{aligned}
-2^{20} &= -1\,048\,576 \text{ bytes back, to}\\
2^{20} - 2 &= 1\,048\,574 \text{ bytes forward},
\end{aligned}
$$

or ±1 MiB.

**Misaligned targets.** Without the C extension, instructions must start at multiples of 4; the specification calls this IALIGN = 32. A taken branch or a jump whose target is not a multiple of 4 then raises an instruction-address-misaligned exception. The exception is reported on the branch or jump itself rather than on the target, which points the programmer at the instruction that computed the bad address. A branch that is not taken never raises it. With the C extension, IALIGN is 16, and since branch and `jal` targets are always even, the exception cannot happen at all. The exception and its cause number belong to the chapter on [trap causes](/riscv-trap-causes#cause-codes).

**Targets out of range.** When the target of a branch may be too far away, the assembler inverts the condition and branches over a jump. For example, `blt a0, a1, far` becomes `bge a0, a1` to the next-but-one instruction, followed by `j far`. The assembler does this whenever it cannot prove that the target is within ±4 KiB, which includes every label in another source file, since only the linker knows where that code will end up. The `j` then reaches ±1 MiB. Beyond that the code needs an address computed in a register, which `call` and `tail` provide in the next section; a `j` that cannot reach its target makes the link fail with the message "relocation truncated to fit".

> [!REALRUN] On a real machine
> The assembler shows all of this in a few lines. This file turns compressed instructions off, so that every instruction is 4 bytes long, and puts 8 KiB of zero bytes between the branches and the label `far`:
>
> ```asm id="enc" title="enc.S"
>     .option norvc           # 4-byte instructions only
>     .text
> start:
>     beq   a0, zero, near    # target 16 bytes ahead
>     blt   a0, a1, far       # far is more than 4 KiB away
>     addi  a0, a0, 1
> near:
>     jal   ra, start         # target 16 bytes back
>     call  helper
>     tail  helper
>     .space 8192             # 8 KiB of zero bytes
> far:
>     ret
> ```
>
> Assembled by the Ubuntu cross toolchain and disassembled with `objdump -d`:
>
> ```text id="enc-out"
> 0000000000000000 <start>:
>        0:	00050863          	beqz	a0,10 <near>
>        4:	00b55463          	bge	a0,a1,c <start+0xc>
>        8:	01c0206f          	j	2024 <far>
>        c:	00150513          	addi	a0,a0,1
>
> 0000000000000010 <near>:
>       10:	ff1ff0ef          	jal	0 <start>
>       14:	00000097          	auipc	ra,0x0
>       18:	000080e7          	jalr	ra # 14 <near+0x4>
>       1c:	00000317          	auipc	t1,0x0
>       20:	00030067          	jr	t1 # 1c <near+0xc>
> 	...
>
> 0000000000002024 <far>:
>     2024:	00008067          	ret
> ```
>
> The disassembler prints pseudo-instruction names where one fits: the `beq` with `zero` appears as `beqz`, `jal ra` as `jal`, and `jalr zero, 0(ra)` as `ret`. The `blt` became `bge` and `j`, which pushed `near` to 0x10, so the first branch jumps 16 bytes ahead and the `jal` 16 bytes back. `call` and `tail` are two instructions each, with offsets of zero that the linker fills in later.

<Quiz id="q2" />

<Quiz id="q3" />

## Jumps that link: jal and jalr {#jal-jalr}

A call must remember where to come back to. RISC-V has two jump instructions, and both write that return address, called the **link**, into a register of the programmer's choice:

- `jal rd, L` stores the address of the next instruction, PC + 4, in rd and jumps to L, which must lie within ±1 MiB.
- `jalr rd, imm(rs1)` adds the 12-bit signed immediate to rs1, clears bit 0 of the sum, stores PC + 4 in rd and jumps to the result.

Calls, returns and plain jumps are all one of these two instructions with a particular rd or rs1. The standard return-address register is `ra` (x1): a call links into `ra`, and a plain jump links into `zero`, which throws the address away. The assembler offers these names.

| Pseudo-instruction and use | Real instruction |
|:--|:--|
| `j L`: jump, ±1 MiB | `jal zero, L` |
| `jal L`: call, ±1 MiB | `jal ra, L` |
| `jr rs`: jump to an address in a register | `jalr zero, 0(rs)` |
| `jalr rs`: call through a function pointer | `jalr ra, 0(rs)` |
| `ret`: return | `jalr zero, 0(ra)` |
| `call f`: call, about ±2 GiB | `auipc ra, hi` and `jalr ra, lo(ra)` |
| `tail f`: jump to f, which returns to our caller | `auipc t1, hi` and `jalr zero, lo(t1)` |

`auipc` adds the upper 20 bits of the offset to the PC, as in [the previous chapter](/riscv-registers-and-integer-instructions#lui-auipc), and `jalr` adds the low 12 bits, so `call` reaches any address within about ±2 GiB of itself. In `jalr ra, lo(ra)` the processor reads `ra` before it writes the return address into it, so one register serves for both. `tail` uses `t1` (x6) instead, because `ra` must keep its value: the function that `tail` jumps to returns straight to our own caller. When the linker finds that the target of a `call` is within ±1 MiB, it may shrink the pair to a single `jal`; [the chapter on building executables](/riscv-assembly-to-executable#relocations) covers this linker relaxation.

**Bit 0 of a jalr target.** `jalr` clears the lowest bit of the address it computes instead of checking it. With t0 = 0x2001, `jalr ra, 0(t0)` jumps to 0x2000 and raises no exception. According to the specification this keeps the hardware slightly simpler and lets software keep a flag in the low bit of a function pointer. Bit 1 is not cleared, so on a machine without the C extension a target such as 0x2002 still raises the misaligned exception. Unlike branches and `jal`, the `jalr` immediate counts single bytes, from −2048 to 2047.

**Where jalr appears.** Besides returns and far calls, `jalr` performs every jump whose target is known only while the program runs: a call through a function pointer (`jalr t0`), and a `switch` compiled into a jump table, where the code loads the address of the right case from a table and jumps there with `jr`. The chapter on addressing modes builds [a jump table](/addressing-modes#jump-tables) step by step.

> [!DEEPER] Going deeper
> Fast processors predict where a return will go with a small hardware stack of return addresses. RISC-V has no separate call and return instructions to tell the predictor what is happening, so the specification encodes hints in the register numbers. `x1` (ra) and `x5` (t0) count as link registers; `x5` is the alternate link register, meant for small helper routines such as register-saving sequences in compressed code, which can then be called without disturbing `ra`. A `jal` or `jalr` whose rd is a link register should push the return address; a `jalr` whose rs1 is a link register and whose rd is not should pop it, which is what `ret` does. When rd and rs1 are two different link registers, the predictor should pop and then push, which suits coroutines that hand control back and forth; when they are the same register, it should only push, so that `auipc ra` followed by `jalr ra, lo(ra)` still counts as a call. These are hints: a program that ignores them still runs correctly, only its returns may be predicted worse. A compiler that used `t3` as its link register would produce correct code that the predictor treats as ordinary jumps.

<Quiz id="q4" />

## The calling convention {#calling-convention}

A function compiled today has to work when it is called from hand-written assembly, from a library built years ago, or from code produced by another compiler. The hardware decides almost none of this: `jal` writes whichever register it is told to, and nothing forces arguments into particular registers. The rules are a software agreement, the **calling convention**, written down in the RISC-V ELF psABI specification. On 64-bit Linux the default ABI is **LP64D**, the `-mabi=lp64d` of [the setup chapter](/riscv-toolchain-and-qemu-setup#march-mabi): `int` is 32 bits, `long` and pointers are 64 bits (the "LP64"), and floating-point arguments travel in floating-point registers (the "D"). The integer rules below are the same in every LP64 variant. Figure 2 shows the roles of the 32 integer registers.

![The 32 integer registers in a grid, each with its x number and ABI name. Callee-saved registers, shaded orange: sp (x2), s0 and s1 (x8 and x9), s2 to s11 (x18 to x27). Caller-saved registers, shaded blue: ra (x1), t0 to t2 (x5 to x7), a0 to a7 (x10 to x17), t3 to t6 (x28 to x31). Grey and fixed: zero (x0), gp (x3), tp (x4). Notes below say that a0 to a7 carry arguments, a0 and a1 results, and s0 is the frame pointer when one is used.](figures/register-roles.svg)

*Figure 2. Integer registers in the LP64 calling convention. A callee must give back the orange registers unchanged; any call may change the blue ones. The colours are those of [the register figure](/riscv-registers-and-integer-instructions#abi-names) in the previous chapter.*

**Arguments and results.** The first eight integer or pointer arguments go in a0 to a7, in order. The result comes back in a0, and a result of two 64-bit words, such as a 128-bit integer or a 16-byte struct of integers, comes back in a0 and a1. A call `sum6(10, 20, 30, 40, 50, 60)` therefore puts 10 in a0, 20 in a1 and so on up to 60 in a5, and the callee returns the sum, 210, in a0. The return address arrives in ra.

**Who saves what.** A call may change many registers, and the convention says which ones a caller can rely on afterwards.

- **Callee-saved** registers keep their values across a call: s0 to s11 and sp. A function that wants to use one of them must first save the old value and restore it before it returns, so that its caller sees no change.
- **Caller-saved** registers may be changed by any call: ra, t0 to t6 and a0 to a7. A caller that still needs such a value after a call copies it into a saved register or stores it on the stack before the call.
- **Fixed** registers are never allocated: gp, the global pointer, and tp, the thread pointer, are set up once by the start-up code or the operating system, and ordinary functions leave them alone. zero always reads as 0.

The split saves work on both sides. A function that calls nothing can do all its work in t and a registers and save nothing at all, like the three functions in `bounds.S`. A value that must survive many calls goes into an s register, which costs one save and one restore per function instead of one per call.

**The stack.** The stack grows towards lower addresses, and sp holds the address of the lowest byte in use. The standard ABI requires sp to be a multiple of 16 on entry to every function and to stay 16-byte aligned throughout, so every stack frame is a multiple of 16 bytes. Data below sp is not protected: a signal handler may overwrite it at any moment, so a function keeps nothing there.

**More than eight arguments.** Arguments that do not fit in registers go on the stack in 8-byte slots. The caller stores them at the bottom of its own frame, so that on entry to the callee the ninth argument is at 0(sp), the tenth at 8(sp), and so on upwards. The last section shows GCC doing exactly this.

**Structs.** A struct of integers of at most 8 bytes is passed in one register, its bytes laid out as in memory, and a struct of at most 16 bytes in two registers; if only a7 is left, the first 8 bytes go in a7 and the rest on the stack. A larger struct is passed by reference: the caller makes a copy and passes its address in its place. A function that returns such a large struct receives, as a hidden first argument in a0, the address where the caller wants the result, and its visible arguments then start at a1. Under LP64D two kinds of small struct follow a different rule, as long as enough registers are free. A struct of one or two floating-point fields travels in floating-point registers, so `struct { double x, y; }` goes in fa0 and fa1, and a struct of one integer and one floating-point field travels in one integer register and one floating-point register. The same rule decides where such a struct is returned.

**Floating point.** LP64D adds the registers fa0 to fa7 for `float` and `double` arguments, with results in fa0 and fa1, and makes fs0 to fs11 callee-saved. The chapter on [the F and D extensions](/riscv-floating-point-f-and-d#register-file) covers them.

> [!DEEPER] Going deeper
> Two rules of the psABI surprise people in interviews.
>
> **Narrow integers are sign-extended from bit 31, even when unsigned.** An argument narrower than 64 bits is first widened to 32 bits according to its type (a `char` with its sign, an `unsigned char` with zeros) and then sign-extended from bit 31 to 64 bits. So an `unsigned int` holding 0x80000000 arrives as 0xffffffff80000000 in its register. The W instructions of RV64 leave their 32-bit results in exactly this form, since they always sign-extend, so a 32-bit value never needs a separate extension step before it is passed.
>
> **Variadic arguments use the integer registers.** For a function such as `printf`, the floating-point rules apply only to the named arguments. In `printf("%f\n", x)` the `double` x goes in a1, the next integer register, rather than fa0. A variadic argument of 16 bytes with 16-byte alignment, such as a `long double` or an `__int128`, goes in an aligned pair whose first register is even-numbered (a2 and a3, for example), even if that skips a register.

<Quiz id="q5" />

<Quiz id="q6" />

## Prologue and epilogue {#prologue-epilogue}

A function that calls nothing is a **leaf** function. Its return address stays in ra the whole time, and if it needs only temporaries, it needs no stack at all. A function that calls another function is a non-leaf function, and its own `call` overwrites ra. It must therefore save ra before the first call, and it must save every s register it uses, because it promised its caller to give them back unchanged.

Those saved registers, and any local variables that do not fit in registers, live in the function's **stack frame**. The **prologue** at the start of the function moves sp down to make room and stores the registers; the **epilogue** at the end loads them back, moves sp up by exactly the same amount and returns.

The recursive function below computes $n + (n - 1) + \dots + 1$. It needs n after its recursive call, so it keeps n in s1, and it sets up s0 as a frame pointer, which the next section explains. Three registers of 8 bytes each make 24 bytes, and the frame is rounded up to 32, the next multiple of 16.

```asm id="sum" title="sum.S"
# long sum_to(long n): n + (n - 1) + ... + 1, computed recursively
    .text
    .globl sum_to
sum_to:
    addi  sp, sp, -32       # 3 saved registers = 24 bytes, rounded up to 32
    sd    ra, 24(sp)        # the call below overwrites ra
    sd    s0, 16(sp)        # the caller's frame pointer
    sd    s1, 8(sp)         # the caller's s1
    addi  s0, sp, 32        # our frame pointer: sp as it was on entry
    mv    s1, a0            # keep n in s1, which survives the call
    li    t0, 1
    ble   a0, t0, 1f        # n <= 1: return n itself
    addi  a0, a0, -1
    call  sum_to            # a0 = sum_to(n - 1)
    add   a0, a0, s1        # a0 = sum_to(n - 1) + n
1:  ld    s1, 8(sp)
    ld    s0, 16(sp)
    ld    ra, 24(sp)
    addi  sp, sp, 32        # sp is back where it was on entry
    ret
```

Figure 3 shows the frame with friendly numbers, for a call that enters with sp = 1024. The prologue moves sp to 992 and stores ra at 1016, the old s0 at 1008 and the old s1 at 1000; the slot at 992 is padding. The base case $n \le 1$ skips the call and goes straight to the epilogue, with a0 still holding n.

![Two stack frames drawn as columns of 8-byte slots, addresses growing upwards. The frame of sum_to(3) occupies 992 to 1023: ra (back into main) at 1016, main’s s0 at 1008, main’s s1 at 1000, padding at 992. Below it, the frame of sum_to(2) occupies 960 to 991: ra (back into sum_to(3)) at 984, the saved s0 value 1024 at 976, the saved s1 value 3 at 968, padding at 960. Its s0 holds 992, and sp holds 960. An arrow from the slot at 976 points up to address 1024, the top of the frame above: the saved frame pointers form a chain.](figures/frames.svg)

*Figure 3. The frames of `sum_to(3)` and `sum_to(2)`. Each frame pointer is the sp its function received, and the slot 16 bytes below it holds the frame pointer of the caller.*

<details><summary>Full program</summary>

```c id="sum-driver" title="sum_main.c"
#include <stdio.h>

long sum_to(long n);

int main(void)
{
    long ns[] = {1, 3, 10, 100};
    for (int i = 0; i < 4; i++)
        printf("sum_to(%ld) = %ld\n", ns[i], sum_to(ns[i]));
    return 0;
}
```

</details>

Built and run like the first program:

```text id="sum-out"
sum_to(1) = 1
sum_to(3) = 6
sum_to(10) = 55
sum_to(100) = 5050
```

**One call, step by step.** Figure 4 follows `sum_to(3)`. The call from main enters with sp = 1024, and the prologue moves sp to 992. Since 3 > 1, the function calls `sum_to(2)`, which moves sp to 960, and that calls `sum_to(1)`, which moves sp to 928. Three frames of 32 bytes are now live, 96 bytes of stack below the 1024 where it started. `sum_to(1)` is the base case and returns 1. `sum_to(2)` finds its n, 2, in s1 and returns $1 + 2 = 3$; `sum_to(3)` returns $3 + 3 = 6$. Each epilogue restores the s1 of the function above, which is why every level still sees its own n.

![A timeline from left to right with the stack depth drawn downwards. main calls sum_to(3) at sp 1024; its prologue leaves sp at 992. sum_to(3) calls sum_to(2), whose prologue leaves sp at 960. sum_to(2) calls sum_to(1), whose prologue leaves sp at 928, the deepest point, 96 bytes below 1024. Return arrows go back up carrying the values 1, then 3, then 6, and sp returns to 960, 992 and 1024.](figures/timeline.svg)

*Figure 4. The calls and returns of `sum_to(3)`, with sp after each prologue.*

**Two classic bugs.** If a non-leaf function forgets to save ra, its inner `call` replaces ra with an address inside the function itself, so its `ret` jumps back to the instruction after that call, again and again. If the epilogue adds a different amount to sp than the prologue subtracted, the caller finds its own saved registers at the wrong addresses after the return.

**Tail calls.** When the last thing a function does is call another function and return that result, the frame is no longer needed during the call. The function can run its epilogue first and then jump with `tail`, so that the callee returns directly to the original caller and the stack does not grow. `sum_to` adds n after its call, so its recursive call is not a tail call. The last section shows what GCC does with it anyway.

<Quiz id="q7" />

## The frame pointer s0 {#frame-pointer}

Inside a function, sp may move after the prologue, for example when the function allocates a variable-length array. A **frame pointer** is a register that keeps pointing at a fixed place in the frame while the function runs. The psABI makes it optional, and when a frame pointer is used it must be s0 (x8), which also goes by the name `fp` and stays callee-saved.

GCC and Clang lay out the frame pointer the way `sum.S` does. s0 holds the value sp had on entry, the top of the frame. The return address is at s0 − 8 and the caller's s0 at s0 − 16. In Figure 3, the s0 of `sum_to(2)` is 992; its return address is at 984 and the caller's frame pointer, 1024, is stored at 976. The saved frame pointers form a linked list through the stack, from the current frame to its caller's frame and on to main. A debugger, a profiler or a crash handler can walk this list and read one return address per frame, which gives a backtrace without any tables that describe each function.

The frame pointer costs a register and a few instructions in every function. GCC therefore keeps it at `-O0`, where debugging comes first, and drops it at `-O1` and above unless the program is compiled with `-fno-omit-frame-pointer`. With that flag even a leaf function gets the four-instruction setup: move sp, store ra and s0, and point s0 at the top of the frame.

<Quiz id="q8" />

## Reading compiler output {#compiler-output}

The quickest way to learn what a compiler expects from the calling convention is to read what it writes. The C file below holds the recursive sum, a function that passes nine arguments, and a function that ends in a call.

```c id="calls" title="calls.c"
long sum9(long a, long b, long c, long d, long e,
          long f, long g, long h, long i);
long g(long x);

long sum_to(long n)
{
    if (n <= 1)
        return n;
    return n + sum_to(n - 1);
}

long call9(void)
{
    return sum9(10, 20, 30, 40, 50, 60, 70, 80, 90) + 1;
}

long add1_then_g(long x)
{
    return g(x + 1);
}
```

The cross compiler stops after writing assembly when it is given `-S`. The listings below come from `riscv64-linux-gnu-gcc` with `-march=rv64gc -mabi=lp64d` and the optimisation level named in the text, with the assembler directives removed. At `-O0` the compiler translates each line of C on its own:

```asm id="o0-out"
sum_to:
    addi  sp,sp,-32
    sd    ra,24(sp)
    sd    s0,16(sp)
    addi  s0,sp,32
    sd    a0,-24(s0)
    ld    a4,-24(s0)
    li    a5,1
    bgt   a4,a5,.L2
    ld    a5,-24(s0)
    j     .L3
.L2:
    ld    a5,-24(s0)
    addi  a5,a5,-1
    mv    a0,a5
    call  sum_to
    mv    a4,a0
    ld    a5,-24(s0)
    add   a5,a4,a5
.L3:
    mv    a0,a5
    ld    ra,24(sp)
    ld    s0,16(sp)
    addi  sp,sp,32
    jr    ra
```

The frame has the shape of `sum.S`: 32 bytes, ra at 24(sp), the old s0 at 16(sp), and s0 set to the old sp. At `-O0` every variable lives in memory, so n is stored at s0 − 24 and loaded again for each use. The test `n <= 1` became `bgt`, the opposite condition, which jumps over the "then" part to the label `.L2`; compilers invert conditions like this so that the code for the "then" part can follow the branch directly. The function ends with `jr ra`, which is the same instruction as `ret`, `jalr zero, 0(ra)`, under another name.

At `-O2` the result looks very different:

```asm id="o2-out"
sum_to:
    li    a3,1
    li    a5,0
    ble   a0,a3,.L1
.L2:
    add   a5,a5,a0
    addi  a0,a0,-1
    bne   a0,a3,.L2
    addi  a0,a5,1
.L1:
    ret
add1_then_g:
    addi  a0,a0,1
    tail  g@plt
```

GCC noticed that the additions can be done in a loop with a running total, so `sum_to` no longer calls itself, needs no frame and saves nothing. The total in a5 collects n, n − 1, ..., 2, and the final `addi` adds the last 1. The loop has its test at the bottom (`bne`), so each pass runs one branch, and a single test before the loop handles $n \le 1$. This time GCC wrote `ret`; the instruction is the same as `jr ra`. `add1_then_g` adds 1 to its argument in a0 and passes it on with `tail`, so g returns directly to whoever called `add1_then_g`. The suffix `@plt` appears because Ubuntu's GCC builds position-independent executables by default, and a function defined in another file might come from a shared library; the linker sends the call through the procedure linkage table only if g turns out to live in a shared library, and calls g directly when it is part of the program itself. [The relocations section](/riscv-assembly-to-executable#relocations) of a later chapter shows the record that a `call` leaves for the linker.

The call with nine arguments shows the stack rule from the calling convention:

```asm id="call9-out"
call9:
    addi  sp,sp,-32
    li    a5,90
    sd    a5,0(sp)
    li    a7,80
    li    a6,70
    li    a5,60
    li    a4,50
    li    a3,40
    li    a2,30
    li    a1,20
    li    a0,10
    sd    ra,24(sp)
    call  sum9@plt
    ld    ra,24(sp)
    addi  a0,a0,1
    addi  sp,sp,32
    jr    ra
```

The first eight arguments, 10 to 80, are loaded into a0 to a7, and the ninth, 90, is stored at 0(sp), which is where `sum9` finds it on entry. `call9` is not a leaf, so it saves ra at 24(sp) and loads it back after the call. The frame is 32 bytes because GCC keeps the outgoing argument at the bottom of the frame and the saved ra in a separate 16-byte area above it. Linked with a `sum9` that adds its arguments, `call9()` returns $10 + 20 + \dots + 90 + 1 = 451$.

**A last exercise.** `sum.S` is called as `sum_to(100)` with sp = 10000. How many frames are live at the deepest point, what is sp there, and at which addresses does that deepest frame keep its saved ra and the caller's s0?

> [!SOLUTION] Show solution
>
> 1. Every call with $n > 1$ calls again with $n - 1$, so the calls `sum_to(100)`, `sum_to(99)`, ..., `sum_to(1)` are live at the same time: 100 frames.
> 2. Each frame is 32 bytes, so the stack holds
>
>    $$
>    100 \times 32 = 3200 \text{ bytes},
>    $$
>
>    and the deepest sp is $10000 - 3200 = 6800$.
> 3. That frame was entered with sp = 6832, which is also its s0. Its ra is at $s0 - 8 = 6824$, which is 24(sp), and the caller's s0 is at $s0 - 16 = 6816$, which is 16(sp).
> 4. The value stored at 6816 is the caller's own s0, 6864, the top of the frame above.

The next chapter, on [loads, stores and the memory model](/riscv-loads-stores-and-memory-ordering#widths), looks closely at the `sd` and `ld` instructions that every prologue and epilogue uses, and at what RISC-V promises about the order in which other harts see them.
