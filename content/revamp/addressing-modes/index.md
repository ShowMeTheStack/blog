---
title: "Addressing Modes: How C Constructs Find Their Operands"
slug: "addressing-modes"
date: "2026-12-13"
updated: "2026-12-13"
description: "An addressing mode is the rule an instruction uses to find its operand. This chapter works through every classic mode on one small machine, ties each to the C construct that needs it, and then reads real RISC-V, x86-64 and MIPS compiler output to see which modes each machine has and how the missing ones are built."
tags: [computer-architecture, addressing-modes, effective-address, risc-v, x86-64, mips, stack, jump-table]
series: "coa"
series_order: 8
teaches: [immediate-register-absolute-modes, indirect-mode, index-and-base-index-offset, relative-mode, autoincrement-autodecrement, memory-indirect, scaled-index, stack-push-pop, jump-tables, mips-base-plus-offset-only, x86-64-rip-relative, addressing-modes]
mentions: [effective-address, byte-addressability, word-alignment, big-vs-little-endian, sign-and-zero-extension, load-store, risc-vs-cisc, register-conventions, branch-offset-pc-plus-4, lui-ori-32bit-constant, delayed-branch, position-independent-code, global-offset-table, zba-extension]
prerequisites: [demystifying-instruction-set-architecture, mips-instruction-set-architecture, numbers-in-a-computer]
merged_from: []
---

A C function touches data in many places at once. In a loop that adds up an array into a global, `s += A[i];` and then `total = s;`, the constants 0 and 1 are known at compile time. The locals `s`, `i` and `n` sit in registers, the fastest storage there is. The global `total` has one fixed address in memory. The element `A[i]` lives at an address that changes on every iteration, the start of the array plus $4i$. Struct fields, moving pointers, the stack and `switch` statements add more cases.

Each instruction therefore needs a rule that says where its operand is. That rule is the **addressing mode**. When the operand is in memory, the address the rule produces is the **effective address**, written EA. This chapter takes the classic modes one at a time on a single small machine, shows the C construct that each one serves, and then checks what real compilers emit for RISC-V, x86-64 and MIPS.

**Prerequisites:** [The instruction set architecture](/demystifying-instruction-set-architecture) for byte addressing, alignment and the load-store idea, [Instruction formats and encoding](/mips-instruction-set-architecture) for instruction fields and register conventions, and [Numbers in a computer](/numbers-in-a-computer) for sign extension.

## The notation and the example machine {#example-machine}

The modes are easiest to compare in the neutral notation of Hamacher and colleagues' *Computer Organization and Embedded Systems*, with the destination first. `Load R2, LOC` copies the contents of memory location LOC into R2, and `Store R2, LOC` copies R2 into LOC; Store is the one instruction that names its source first. Square brackets mean "contents of": $[R3]$ is the value held in R3, and $[\text{LOC}]$ is the word stored at address LOC.

Memory is [byte-addressable](/demystifying-instruction-set-architecture#bytes-and-words) and a word is 4 bytes, so consecutive words sit at addresses 4 apart. Addresses are in hexadecimal and values are in decimal unless marked. For every mode we count **data accesses**, the memory reads and writes the instruction makes for its operands; fetching the instruction itself is not counted.

Every example starts from the state in Figure 1. R3 holds 0x2000, R4 holds 8 and R6 holds 3. Five words from 0x2000 to 0x2010 hold 15, 27, 34, 46 and 53; think of them as an int array A. The word at 0x3000, named P, holds an address, 0x2004. The word at 0x3004, named NUM, holds 80.

![Left, three registers: R3 holds 0x2000, R4 holds 8, R6 holds 3. Right, memory: 0x2000 to 0x2010 hold 15, 27, 34, 46, 53; P at 0x3000 holds 0x2004; NUM at 0x3004 holds 80. Arrows show (R3) reaching 0x2000, 12(R3) reaching 0x200C, and (P) going from 0x3000 to 0x2004 in two accesses.](figures/machine.svg)

*Figure 1. The example machine. Every mode in this chapter starts from this state.*

## Immediate and register modes {#immediate-register}

The cheapest operands need no memory at all. Take `Add R2, R4, #200`, which adds 200 to R4 and puts the sum in R2.

- `#200` is **immediate mode**: the operand is written inside the instruction. There is no EA and no data access.
- `R4` and `R2` are **register mode**: the operand is in a register named by the instruction. Again there is no data access.

R4 holds 8, so R2 receives $8 + 200 = 208$. In C this is `y = x + 200;` with `x` and `y` in registers.

An immediate must fit its field. RISC-V gives arithmetic and load instructions a 12-bit signed field, so a single `addi` can add anything from $-2048$ to $2047$; MIPS has a 16-bit field, from $-32768$ to $32767$. Larger constants take two instructions, as the section on [%hi and %lo](#hi-lo) shows.

## Absolute mode {#absolute}

`Load R2, NUM` names the operand's full memory address inside the instruction:

$$
\text{EA} = \text{NUM}.
$$

Hamacher calls this **absolute mode**; many other books call it **direct mode**. NUM is 0x3004, the word there is 80, so R2 receives 80 after one data access. In C this is how a global variable is read, because the linker fixes its address before the program runs.

The difficulty for a RISC machine is size. A 32-bit address cannot fit inside a 32-bit instruction that also needs an opcode and a register field. RISC machines therefore either build the address in two pieces or describe it as a distance from the program counter. Both appear in real compiler output later in the chapter.

## Indirect mode {#indirect}

In `Load R2, (R3)` the register holds the operand's address instead of the operand:

$$
\text{EA} = [R3].
$$

R3 holds 0x2000, so the EA is 0x2000, and R2 receives the 15 stored there, with one data access. R3 is acting as a pointer, and this is the code for `x = *p;` with `p` in R3.

When R3 changes, the same instruction reads a different word, so a loop can repeat one load while another instruction moves R3 along.

## How C lays out arrays and structs {#layout}

An array `int A[5]` starting at 0x2000 stores each element 4 bytes after the previous one, so `A[i]` is at $A + 4i$ and `A[2]` is at 0x2008.

A struct stores its fields one after another in the order written, and the compiler knows each field's **offset**, the number of bytes from the start of the struct. In `struct rec { int key; int val; }`, `key` is at offset 0, `val` at offset 4, and the struct is 8 bytes long. In an array of these structs every element is 8 bytes, so `r[i].val` is at $r + 8i + 4$; with $r$ = 0x2000 and $i = 1$ it is at 0x200C. A struct pointer `p` with a field `f` at offset 12 gives `p->f` at $p + 12$, also 0x200C when `p` is 0x2000.

Element size, field offset and base address are the numbers the next modes put into the instruction or into registers. (Compilers may pad between fields to keep each aligned; with only ints none is needed.)

## Index mode and its relatives {#index-modes}

**Index mode**, written `X(Ri)`, adds a constant from the instruction to a register:

$$
\text{EA} = X + [R_i].
$$

`Load R2, 12(R3)` gives $\text{EA} = 12 + \text{0x2000} = \text{0x200C}$ (12 is 0xC), and R2 receives 46. R3 itself does not change. This is `p->f`: the pointer is in the register and the compiler puts the field offset, 12, into the instruction. It is also called **base plus offset** or **displacement** mode. Names vary: Hennessy and Patterson call this displacement mode and use indexed for two registers added, the base with index mode below; a list giving "indexed (constant + register)" and "base plus offset" as two modes names one mode twice.

Index mode also works the other way round, with the array's address as the constant and the byte offset in the register. If a global array A starts at 0x2000 and R4 holds $2 \times 4 = 8$, then `Load R2, 0x2000(R4)` reaches 0x2008 and loads 34, which is `A[2]`. The register must hold the byte offset $4i$, because the instruction does no scaling.

**Base with index**, `(Ri,Rj)`, adds two registers:

$$
\text{EA} = [R_i] + [R_j].
$$

`Load R2, (R3,R4)` reaches $\text{0x2000} + 8 = \text{0x2008}$ and loads 34. This suits `a[i]` when `a` is itself a variable, for example a function argument: the array address is in R3 and $4i$ is in R4.

**Base with index and offset**, `X(Ri,Rj)`, adds a constant as well:

$$
\text{EA} = X + [R_i] + [R_j].
$$

`Load R2, 4(R3,R4)` reaches $4 + \text{0x2000} + 8 = \text{0x200C}$ and loads 46. This is `r[i].val` for the array of `struct rec`: the array address in R3, $8i$ in R4, and the field offset 4 in the instruction. With $i = 1$ the address is 0x200C, as computed in the previous section. Hamacher treats this as another form of index mode rather than a separate mode; this chapter keeps the longer name because it says what is added.

<Quiz id="q1" />

## Scaled index {#scaled-index}

The modes so far need the register to hold a byte offset, so a compiler must multiply $i$ by the element size first. **Scaled index** mode multiplies inside the address calculation:

$$
\text{EA} = X + [R_i] + [R_j] \times s.
$$

This mode is not in Hamacher's list; the best-known example is x86, where the scale $s$ may be 1, 2, 4 or 8. R6 holds 3, so `Load R2, (R3,R6*4)` reaches $\text{0x2000} + 3 \times 4 = \text{0x200C}$ and loads 46. This is again `a[i]`, but now the register holds $i$ itself.

The scale is the element size: 1 for `char`, 2 for `short`, 4 for `int` and 8 for `long` or a pointer on a 64-bit machine. Because the hardware does the multiplication, which is a shift by 0 to 3 bits, the program needs no separate shift instruction, and the real x86-64 output later in the chapter uses this mode for every array access.

## Relative mode {#relative}

Branches need a target address. Writing the full target into the instruction has the same size problem as absolute mode, and it would tie the code to one place in memory. **Relative mode** stores a distance instead and adds it to the program counter:

$$
\text{EA} = [PC] + X.
$$

In Hamacher's example a loop starts at LOOP, address 0x400, and the branch back to LOOP is at 0x410. When the branch executes, the PC has already moved on, because the processor increments the PC right after fetching each instruction. So $[PC]$ is 0x414, the address of the next instruction, and the assembler stores

$$
X = \text{0x400} - \text{0x414} = -20
$$

(0x14 is 20). At run time, $\text{EA} = \text{0x414} - 20 = \text{0x400}$. Hamacher lists relative mode among the CISC-style modes for data operands, but every RISC machine uses the same idea for its branches.

Two properties make relative mode the standard for branches: a loop moved to another address keeps the same distance, and targets are usually close, so a short field is enough.

Machines differ in where they count from, a classic off-by-one source.

- **Hamacher and MIPS** count from the updated PC, the address of the branch plus 4. MIPS also stores the distance in words, so this branch holds $-20 / 4 = -5$. The details are in [Instruction formats and encoding](/mips-instruction-set-architecture#branches).
- **RISC-V** counts from the address of the branch itself. The same branch holds $\text{0x400} - \text{0x410} = -16$, in bytes. The stored offset is always even, so its lowest bit is not kept, and a branch reaches from $-4096$ to $4094$ bytes.
- **x86-64** counts from the address of the next instruction, like Hamacher. Since x86 instructions have different lengths, "next" means the end of the current instruction.

![Six instruction words from 0x400 to 0x414. LOOP is at 0x400, the branch to LOOP at 0x410 and the next instruction at 0x414. A blue arrow from 0x414 back to 0x400 is labelled −20 for Hamacher and MIPS; an orange arrow from 0x410 back to 0x400 is labelled −16 for RISC-V.](figures/relative.svg)

*Figure 2. The same branch counted from two starting points.*

x86-64 also uses relative mode for data: a global is read at a fixed distance from the instruction pointer, which lets the program run at any load address. The [real x86-64 output](#compiler-output) shows this.

<Quiz id="q2" />

## Autoincrement and autodecrement {#autoincrement}

C code often reads through memory with a pointer that moves after each use. Two modes, which Hamacher places among the CISC-style modes, do the move as part of the access.

- **Autoincrement**, `(Ri)+`: the EA is $[R_i]$, and after the access $R_i$ grows by the operand size.
- **Autodecrement**, `-(Ri)`: $R_i$ first shrinks by the operand size, and the new value is the EA.

Start again from R3 = 0x2000. The first `Load R2, (R3)+` reads 0x2000, so R2 = 15, and R3 becomes 0x2004. Running the same instruction again reads 0x2004, so R2 = 27, and R3 becomes 0x2008. Now `Load R2, -(R3)` subtracts first: R3 becomes 0x2004 and the load reads 27 from there. The autodecrement has undone the last autoincrement step.

In C these are `*p++` and `*--p`. The step is the size of the operand, 1 for a byte and 4 for a word, just as C's pointer arithmetic moves an `int *` by 4 bytes.

<Quiz id="q3" />

## The stack: push and pop {#stack}

A **stack** is a region of memory in which the value stored last is the first one taken out. A register called the **stack pointer**, SP, holds the address of the top item. On most machines the stack grows toward lower addresses, so autodecrement and autoincrement are exactly push and pop.

- Push R2: `Move -(SP), R2`. SP drops by 4, then R2 is written at the new SP.
- Pop into R5: `Move R5, (SP)+`. The word at SP is read into R5, then SP rises by 4.

With SP = 0x7000, pushing R2 (15) moves SP to 0x6FFC and stores 15 there. Pushing R4 (8) moves SP to 0x6FF8 and stores 8. Popping into R5 reads 8 from 0x6FF8 and moves SP back to 0x6FFC. The 8 is still in memory, but that word is now free space and the next push will overwrite it.

![Three snapshots of the words at 0x7000, 0x6FFC and 0x6FF8. After push R2, 0x6FFC holds 15 and SP = 0x6FFC. After push R4, 0x6FF8 holds 8 and SP = 0x6FF8. After pop R5, R5 = 8, SP = 0x6FFC, and the 8 at 0x6FF8 is grey, marked free.](figures/stack.svg)

*Figure 3. Push, push, pop on a stack that grows down.*

RISC machines have no autodecrement, so a push is two instructions: subtract 4 (or 8) from SP, then store at offset 0 from SP. Compilers usually do better, moving SP once per function and storing several registers at fixed offsets from it, as the [stack frame](#stack-frame) section shows.

The x86 `push rbx` names neither the stack pointer nor an address; both are fixed by the opcode. An operand fixed by the opcode in this way is said to use **implied** (or implicit) addressing.

## Memory indirect {#memory-indirect}

In indirect mode the operand's address sits in a register. In **memory indirect** mode it sits in memory, at a location named by the instruction. `Load R2, (P)` works in two steps:

$$
\text{EA} = [P].
$$

The first access reads P, at 0x3000, and finds 0x2004; that value is the EA. The second access reads 0x2004 and finds 27, which goes into R2. One instruction makes two data accesses.

In C this happens when a pointer is itself a global, so its address is fixed but its value is not: `x = *gp;`. The expression `**pp` follows the same idea, one pointer read and then a second read through it. Hamacher notes that this mode is found only in CISC-style processors such as the VAX. A RISC machine uses two loads.

<Quiz id="q4" />

## Jump tables for switch {#jump-tables}

A `switch` with many dense cases would be slow as a chain of comparisons. Compilers instead build a **jump table**: an array in memory whose entry $k$ is the address of the code for case $k$. Choosing a case then takes one unsigned compare, which sends any k outside the table (a negative k too) to default, and one lookup, however many cases there are.

Suppose the table starts at 0x800 and holds 0x840, 0x860, 0x880 and 0x8A0, the addresses of cases 0 to 3, and $k = 2$, so R8 holds $k \times 4 = 8$.

1. `Load R7, 0x800(R8)` uses index mode: the EA is 0x808 and R7 receives 0x880.
2. A branch to the address held in R7 starts case 2. This is a **register indirect** branch: the target comes from a register instead of a distance.

![On the left R8 = 8 for k = 2. The jump table at 0x800 holds 0x840, 0x860, 0x880 and 0x8A0. The entry at 0x808 is highlighted and its contents 0x880 lead to the code of case 2. Below, the two steps: Load R7, 0x800(R8) gives R7 = 0x880, then a branch through R7 runs case 2.](figures/jump-table.svg)

*Figure 4. A switch through a jump table: one indexed load, then an indirect branch.*

[Return from a function](/fetch-and-execution-steps#call-return) uses the same kind of branch. In Hamacher's processor Call saves the return address in the **link register** and Return branches to the address in it. RISC-V's `jal` writes the return address into `ra`, and `jalr` jumps to the address in a register; `jr t2` and `ret` are short forms of `jalr`. x86 has a jump whose target is read straight from memory, so a program loaded at a fixed address can do both steps of the switch in one instruction.

In RISC-V on a 64-bit machine each table entry is an 8-byte address, so the index is multiplied by 8 with a shift, added to the table's address, and the entry is loaded with `ld` before `jr` jumps to it.

<ArkitekReplay input="verify/arkitek/jump-table.json" label="Replay this switch in Arkitek" />

## The modes side by side {#mode-table}

The table collects every mode with its effective address, its data accesses, where Hamacher places it, and a C construct that uses it. Relative mode costs one access when it reads data and none when it only computes a branch target.

| Mode | Syntax | EA | Accesses | Hamacher | C construct |
|:--|:--|:--|:--|:--|:--|
| Immediate | `#V` | none | 0 | RISC | constant |
| Register | `Ri` | none | 0 | RISC | local in a register |
| Absolute | `LOC` | LOC | 1 | RISC | global |
| Indirect | `(Ri)` | $[R_i]$ | 1 | RISC | `*p` |
| Index | `X(Ri)` | $X+[R_i]$ | 1 | RISC | `p->f`, `A[i]` |
| Base with index | `(Ri,Rj)` | $[R_i]+[R_j]$ | 1 | RISC | `a[i]` |
| Base, index, offset | `X(Ri,Rj)` | $X+[R_i]+[R_j]$ | 1 | RISC | `r[i].val` |
| Relative | `X(PC)` | $[PC]+X$ | 1 or 0 | CISC | branches |
| Autoincrement | `(Ri)+` | $[R_i]$, then $+$size | 1 | CISC | `*p++`, pop |
| Autodecrement | `-(Ri)` | $-$size, then $[R_i]$ | 1 | CISC | `*--p`, push |
| Memory indirect | `(LOC)` | $[LOC]$ | 2 | CISC only | global pointer |
| Scaled index | `X(Ri,Rj*s)` | $X+[R_i]+[R_j]s$ | 1 | not listed | `a[i]` |
| Implied | none | fixed by opcode | depends | not listed | x86 `push` |

**Problem.** R1 holds 0x4000 and R2 holds 8. Memory holds 0x400C at 0x4000, 9 at 0x4004, 21 at 0x4008, 30 at 0x400C and 0x4004 at 0x4010. Six loads run in order, each from the state the previous one left: `Load R3, 4(R1)`, `Load R4, 8(R1,R2)`, `Load R5, (R1)+`, `Load R6, (R1)+`, `Load R7, -(R1)` and `Load R8, (R5)`. Give the EA and the loaded value of each, the final R1, and the total number of data accesses.

> [!SOLUTION] Show solution
>
> 1. `Load R3, 4(R1)` is index mode: $\text{EA} = 4 + \text{0x4000} = \text{0x4004}$, so R3 = 9. R1 does not change.
> 2. `Load R4, 8(R1,R2)` is base with index and offset:
>
>    $$
>    \text{EA} = 8 + \text{0x4000} + 8 = \text{0x4010},
>    $$
>
>    so R4 = 0x4004. It looks like an address, but to this load it is just a value.
> 3. `Load R5, (R1)+` is autoincrement: the EA is the old R1, 0x4000, so R5 = 0x400C, and then R1 becomes 0x4004.
> 4. `Load R6, (R1)+` uses the new R1: EA 0x4004, R6 = 9, and R1 becomes 0x4008.
> 5. `Load R7, -(R1)` subtracts first: R1 becomes 0x4004, which is the EA, so R7 = 9.
> 6. `Load R8, (R5)` is indirect through the value loaded in step 3: EA 0x400C, so R8 = 30.
> 7. The final R1 is 0x4004. Each load makes one data access, 6 in total.
>
> The trap is step 5. Reading from the old R1, 0x4008, would give 21, but autodecrement subtracts before it reads.

## RISC-V and MIPS: one data mode, base plus offset {#base-plus-offset}

RISC-V loads and stores have exactly one way to form a memory address:

$$
\text{EA} = [rs1] + \text{sext}(imm_{12}),
$$

a base register plus a 12-bit signed offset, sign-extended to the register width. This is Hamacher's index mode. MIPS has the same single mode with a 16-bit offset. Besides it, both machines have immediate and register operands, relative mode for branches, and a register indirect jump (`jalr` in RISC-V, `jr` in MIPS). MIPS also has `j` and `jal`, whose 26-bit target, counted in words, replaces the low 28 bits of PC + 4 (pseudodirect addressing; see [Instruction formats and encoding](/mips-instruction-set-architecture#jumps)).

Arkitek assembles `lw t0, 12(a1)`, the index-mode load `Load R2, 12(R3)` in RISC-V form, as the word 00C5A283 in hex. Split into the I-format fields, from bit 31 down, it reads

$$
\begin{aligned}
&\text{imm}=12,\ \text{rs1}=11\ (\text{a1}),\\
&\text{funct3}=2\ (\text{lw}),\ \text{rd}=5\ (\text{t0}),\\
&\text{opcode}=3\ (\text{load}).
\end{aligned}
$$

The reasons are about hardware. With one kind of EA, a single adder computes every address. The instruction format stays fixed, so decoding is simple. Each instruction makes at most one memory access, which keeps the stages of a pipeline balanced, as later chapters on [pipelining](/towards-pipelining) show. The other modes are built from short sequences of simple instructions.

> [!DEEPER] Going deeper: MIPS encodes the same idea
>
> The MIPS load `lw $2, 4($5)` assembles to 8CA20004 in hex: opcode 35 (`lw`) in the top 6 bits, then the base register `rs` = 5, the destination `rt` = 2, and a 16-bit offset of 4. The two encodings differ in field order and width, but both instructions carry one base register and one signed constant.
>
> MIPS builds the other modes with the same sequences as the table below, using `sll`, `addu`, `addiu` and `lui`. It uses `addu` and `addiu` for address arithmetic because they never raise an overflow exception.

### Building the other modes from instructions {#building-modes}

In the RISC-V column below, `a1` plays the part of R3, `a2` holds the index or byte offset, `a0` receives the operand, and `t0` is a scratch register. Pointers on a 64-bit machine are 8 bytes, so a pointer is loaded with `ld`.

| Mode | Hamacher | RISC-V |
|:--|:--|:--|
| Indirect | `Load R2, (R3)` | `lw a0, 0(a1)` |
| Index | `Load R2, 12(R3)` | `lw a0, 12(a1)` |
| Absolute | `Load R2, LOC` | `lui t0, %hi(LOC)`, `lw a0, %lo(LOC)(t0)` |
| Base with index | `Load R2, (R3,R4)` | `add t0, a1, a2`, `lw a0, 0(t0)` |
| Scaled index | `Load R2, (R3,R6*4)` | `slli t0, a2, 2`, `add t0, a1, t0`, `lw a0, 0(t0)` |
| Autoincrement | `Load R2, (R3)+` | `lw a0, 0(a1)`, `addi a1, a1, 4` |
| Autodecrement | `Load R2, -(R3)` | `addi a1, a1, -4`, `lw a0, 0(a1)` |
| Memory indirect | `Load R2, (P)` | `ld t0, P`, `lw a0, 0(t0)` |

The replay below runs two rows in Arkitek on the example array: `lw t0, 12(a1)` for index mode and `slli`, `add`, `lw` for the scaled index with $i = 3$. Both find 46, so a0 ends as 92.

<ArkitekReplay input="verify/arkitek/index-modes.json" label="Replay the index and scaled-index loads in Arkitek" />

The autoincrement row and a relative branch give the usual array loop below, which walks a pointer over the five words, summing to 175. The `bne` sits 12 bytes after `loop`, so its stored offset is $-12$, counted from the branch itself.

```text
        .data
A:      .word   15, 27, 34, 46, 53
        .text
main:   la      t0, A           # p = &A[0]
        addi    t1, t0, 20      # end = &A[5]
        li      a0, 0           # sum = 0
loop:   lw      t2, 0(t0)       # *p ...
        addi    t0, t0, 4       # ... p++
        add     a0, a0, t2      # sum += value
        bne     t0, t1, loop
        ret
```

<ArkitekReplay input="verify/arkitek/pointer-walk.json" label="Replay the pointer walk in Arkitek" />

### A full address in two parts: %hi and %lo {#hi-lo}

To reach a global at a fixed address LOC, RISC-V splits LOC into an upper 20-bit part and a lower 12-bit part. `lui t0, %hi(LOC)` puts the upper part into bits 31 to 12 of t0, and `lw a0, %lo(LOC)(t0)` adds the lower part as its offset. The assembler and linker fill in both numbers.

The catch is that the load sign-extends its offset. Take LOC = 0x12810. Its low 12 bits are 0x810, whose top bit, bit 11, is 1, so the load reads the offset as $\text{0x810} - \text{0x1000} = -2032$. With the plain upper part 0x12, the address would come out wrong:

$$
\text{0x12000} - 2032 = \text{0x11810}.
$$

So whenever bit 11 of LOC is 1, `%hi` [adds 1 to the upper part](/mips-instruction-set-architecture#constants) to cancel the borrow:

$$
\begin{aligned}
\%hi(LOC) &= (LOC + \text{0x800}) \gg 12\\
&= \text{0x13},\\
\text{0x13000} - 2032 &= \text{0x12810}.
\end{aligned}
$$

![The address 0x12810 is split into an upper part 0x12 and a low 12-bit part 0x810, whose bit 11 is 1, so the load reads 0x810 as −2032. With upper part 0x12, lui gives 0x12000 and the result is 0x11810, wrong. With upper part 0x13, lui gives 0x13000 and the result is 0x12810, right.](figures/hi-lo.svg)

*Figure 5. Why %hi rounds up when bit 11 of the address is 1.*

MIPS does the same with a 16-bit low part, so its rule tests bit 15 and adds 0x8000 before shifting. For 0x12810 the MIPS low part is 0x2810, whose bit 15 is 0, so no correction is needed there. The rule depends on the width of the offset field.

Code that must run at any load address replaces `lui` with `auipc`, which adds its upper immediate to the address of the `auipc` instruction itself. The pair `auipc` and `lw` is then relative mode for data, and the same `%hi` rounding applies to the distance.

<Quiz id="q5" />

> [!ARKITEK] Practice in Arkitek
> - [Addressing modes and pc-relative reach](arkitek:topic/isa-addressing) shows each RISC-V form of address and how far a branch or jump reaches.
> - [Wide constants and how far a jump reaches](arkitek:lesson/isa3-wide) builds 32-bit constants with `lui` and `addi`, including the rounding of the upper part.
> - [How far can it go?](arkitek:exercise/isa3-x-reach) asks which targets a branch or jump can reach and checks the answer.

## What compilers emit {#compiler-output}

The program below has one short function per C construct from this chapter. The full program, with a `main` that calls each function, is underneath.

```c id="amodes-funcs"
struct rec { int key; int val; };
struct pt { int x, y, z; };
struct node { struct node *next; int len; };

int g = 7;
int tab[100];

int konst(void) { return 1000; }
int global(void) { return g; }
int deref(int *p) { return *p; }
int field(struct rec *r) { return r->val; }
int elem(int *a, long i) { return a[i]; }
int recval(struct rec *r, long i) { return r[i].val; }
int tabelem(long i) { return tab[i]; }
int tab5(void) { return tab[5]; }
int gety(struct pt *pts, long j) { return pts[j].y; }
int next(int **pp) { return *(*pp)++; }
int twice(int **pp) { return **pp; }
int nextlen(struct node *n) { return n->next->len; }
/* weak: the compiler may not inline helper into keep */
__attribute__((weak)) int helper(int x) { return 2 * x; }
int keep(int x) { return helper(x) + x; }
```

<details><summary>Full program</summary>

```c title="amodes.c"
#include <stdio.h>

struct rec { int key; int val; };
struct pt { int x, y, z; };
struct node { struct node *next; int len; };

int g = 7;
int tab[100];

int konst(void) { return 1000; }
int global(void) { return g; }
int deref(int *p) { return *p; }
int field(struct rec *r) { return r->val; }
int elem(int *a, long i) { return a[i]; }
int recval(struct rec *r, long i) { return r[i].val; }
int tabelem(long i) { return tab[i]; }
int tab5(void) { return tab[5]; }
int gety(struct pt *pts, long j) { return pts[j].y; }
int next(int **pp) { return *(*pp)++; }
int twice(int **pp) { return **pp; }
int nextlen(struct node *n) { return n->next->len; }
/* weak: the compiler may not inline helper into keep */
__attribute__((weak)) int helper(int x) { return 2 * x; }
int keep(int x) { return helper(x) + x; }

int main(void)
{
    int a[5] = {15, 27, 34, 46, 53};
    struct rec r[2] = {{1, 100}, {2, 200}};
    struct pt pts[3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
    struct node b = {NULL, 40}, n = {&b, 10};
    int *p = a;
    for (int i = 0; i < 100; i++)
        tab[i] = 11 * i;
    printf("%d %d %d %d\n", konst(), global(), deref(a), field(r));
    printf("%d %d %d %d\n", elem(a, 2), recval(r, 1), tabelem(3), tab5());
    int first = next(&p);
    int second = next(&p);
    printf("%d %d %d %d\n", first, second, twice(&p), keep(5));
    printf("%d %d\n", gety(pts, 2), nextlen(&n));
    return 0;
}
```

</details>

It prints the same four lines on x86-64 and RISC-V. `next` returns 15, then 27, `twice` then reads 34 through the moved pointer, and `keep(5)` is $2 \times 5 + 5 = 15$.

```text output-of="amodes.c"
1000 7 15 100
34 200 33 55
15 27 34 15
8 40
```

The arguments arrive in `a0`, `a1` and so on, and the result goes back in `a0`, following the RISC-V calling convention from [Instruction formats and encoding](/mips-instruction-set-architecture#registers). Compiled with optimisation for the base 64-bit RISC-V instruction set, the array and struct functions become:

```text
field:   lw    a0,4(a0)
elem:    slli  a1,a1,2
         add   a0,a0,a1
         lw    a0,0(a0)
recval:  slli  a1,a1,3
         add   a0,a0,a1
         lw    a0,4(a0)
deref:   lw    a0,0(a0)
```

`field` and `deref` are a single base-plus-offset load. `elem` is the scaled index built by hand, shift, add, load, exactly the row in the [table above](#building-modes). `recval` shifts by 3 because each `struct rec` is 8 bytes, and puts the field offset 4 into the load.

The pointer functions show the missing CISC modes being built:

```text
next:    ld    a5,0(a0)
         addi  a4,a5,4
         sd    a4,0(a0)
         lw    a0,0(a5)
twice:   ld    a5,0(a0)
         lw    a0,0(a5)
nextlen: ld    a5,0(a0)
         lw    a0,8(a5)
global:  lw    a0,.LANCHOR0
tab5:    lw    a0,.LANCHOR1+20
```

`next` is `*(*pp)++`: it loads the pointer, adds 4 because an `int` is 4 bytes, writes the new pointer back, and loads the int through the old one. That is autoincrement in four instructions. `twice`, `**pp`, takes two loads, the memory-indirect pattern with the pointer's own address in a register. `nextlen` also takes two loads, the second with offset 8 because the `next` pointer before `len` is 8 bytes on a 64-bit machine. `lw a0,.LANCHOR0` names a global directly; the assembler expands it into an `auipc` and a `lw`, the PC-relative pair from the [previous section](#hi-lo). `tab5` reads `tab[5]` at the fixed offset $5 \times 4 = 20$, so a constant index needs no index register at all.

Many recent RISC-V processors implement the **Zba** extension, which adds `sh1add`, `sh2add` and `sh3add`: shift one register left by 1, 2 or 3 and add another. With it, `elem` becomes `sh2add a1,a1,a0` followed by `lw a0,0(a1)`, a two-instruction scaled index.

<Quiz id="q6" />

### x86-64: scaled index and RIP-relative globals {#x86-64}

In the Intel syntax used here the destination comes first, as in Hamacher's notation. `rax` is a 64-bit register and `eax` is its low 32 bits, enough for an `int`. The first two arguments arrive in `rdi` and `rsi`, and the result goes in `eax`. Square brackets mean memory, and the expression inside them is the EA. `DWORD PTR` marks a 4-byte operand and `QWORD PTR` an 8-byte one. `lea`, load effective address, computes an EA and puts it in a register without touching memory. `rip` is the x86-64 program counter.

> [!REALRUN] On a real machine
>
> The same file compiled by gcc for x86-64 with optimisation (and the control-flow marker `endbr64` turned off) and disassembled:
>
> ```text
> field:   12c0: mov eax,DWORD PTR [rdi+0x4]
> elem:    12d0: mov eax,DWORD PTR [rdi+rsi*4]
> recval:  12e0: mov eax,DWORD PTR [rdi+rsi*8+0x4]
> gety:    1310: lea rax,[rsi+rsi*2]
>          1314: mov eax,DWORD PTR [rdi+rax*4+0x4]
> global:  12a0: mov eax,DWORD PTR [rip+0x2d6a]  # 4010 <g>
>          12a6: ret
> tab5:    1300: mov eax,DWORD PTR [rip+0x2d4e]  # 4054 <tab+0x14>
>          1306: ret
> tabelem: 12f0: lea rax,[rip+0x2d49]        # 4040 <tab>
>          12f7: mov eax,DWORD PTR [rax+rdi*4]
> next:    1320: mov rax,QWORD PTR [rdi]
>          1323: lea rdx,[rax+0x4]
>          1327: mov eax,DWORD PTR [rax]
>          1329: mov QWORD PTR [rdi],rdx
> ```
>
> In `global`, the next instruction starts at 0x12a6, and $\text{0x12a6} + \text{0x2d6a} = \text{0x4010}$, the address of `g`. In `tabelem`, $\text{0x12f7} + \text{0x2d49} = \text{0x4040}$, the start of `tab`.

`field` is index mode, `elem` is scaled index with scale 4, and `recval` combines base, scaled index (scale 8) and offset. Each construct became a single load.

`global` is relative mode for data: while the load executes, `rip` already holds the address of the next instruction, so the EA is that address plus the displacement stored in the instruction. `tab5` folds the constant offset 20 (0x14) into the same displacement. `tabelem` uses `lea` to compute the address of `tab` relative to `rip`, then indexes it with scale 4.

`gety` reads `pts[j].y`, at byte offset $12j + 4$. The scale cannot be 12, so the compiler writes $12j = 3j \times 4$: `lea` computes $3j$ as $j + 2j$, itself a base plus scaled index, and the load applies scale 4 and offset 4. x86 has no autoincrement for `mov`, so `next` is the same four steps as on RISC-V.

> [!DEEPER] Going deeper: globals in shared libraries, and ARM's modes
>
> **Shared libraries.** When code is compiled as position independent for a shared library, a global that another module might provide is reached through the **global offset table** (GOT): a PC-relative load first fetches the variable's address from the GOT, and a second load reads the variable. This is memory indirect built from two instructions. Only data known to stay inside the module is read directly with one PC-relative load.
>
> **ARM.** ARM's loads cover more modes than RISC-V's. `LDR R1, [R2, #4]!` is pre-indexed with writeback: the EA is R2 + 4 and R2 is updated to it, so `LDR R1, [R2, #-4]!` is autodecrement. `LDR R1, [R2], #4` is post-indexed: it reads at R2 and then adds 4, which is autoincrement. `LDR R1, [R2, R3, LSL #2]` is a scaled index. In 32-bit ARM, reading PC as a base gives the address of the current instruction plus 8, so `LDR R1, [PC, #100]` reads 108 bytes past the instruction. The assembler form `LDR R1, =0x1000` is not a load from address 0x1000: it puts the constant 0x1000 into R1, by a PC-relative load from a nearby pool of constants.

### PC-relative globals and gp on RISC-V {#pc-relative-globals}

Linking the RISC-V program shows the real numbers behind `lw a0,.LANCHOR0`, and one more trick.

> [!REALRUN] On a real machine
>
> The RISC-V build, linked statically and disassembled:
>
> ```text
> global:  1058a: auipc a0,0x77
>          1058e: lw    a0,-1410(a0) # 87008 <g>
> tab5:    105b8: lw    a0,-1964(gp) # 8887c <tab+0x14>
> tabelem: 105ac: slli  a0,a0,0x2
>          105ae: addi  a5,gp,-1984  # 88868 <tab>
>          105b2: add   a5,a5,a0
>          105b4: lw    a0,0(a5)
> ```
>
> In `global`, `auipc` adds 0x77000 to its own address: $\text{0x1058a} + \text{0x77000} = \text{0x8758a}$. The load then adds $-1410$ and reaches 0x87008, the address of `g`.

The `auipc` counts from its own address, while the x86 `rip` counts from the next instruction, the same split as for branches in [relative mode](#relative). In `tab5` and `tabelem` the linker went further. RISC-V keeps a **global pointer** register, `gp`, aimed at the middle of the small global data, and when a variable lies within 2 KiB of `gp` the linker rewrites the two-instruction access into one load with `gp` as the base. Both functions agree on `gp`: $\text{0x8887c} + 1964$ and $\text{0x88868} + 1984$ both give 0x89028. MIPS uses a `$gp` register in the same way, with a 16-bit reach.

### A stack frame: keep {#stack-frame}

`keep` calls `helper` and needs `x` again afterwards, but the callee may overwrite the argument registers. So `x` has to be kept in a [**callee-saved**](/mips-instruction-set-architecture#registers) register, and `keep` must restore that register's old value for its own caller before returning. Both compilers use the stack for this.

```text
x86-64                 RISC-V
push  rbx              addi  sp,sp,-16
mov   ebx,edi          sd    s0,0(sp)
call  helper           sd    ra,8(sp)
add   eax,ebx          mv    s0,a0
pop   rbx              call  helper
ret                    ld    ra,8(sp)
                       addw  a0,a0,s0
                       ld    s0,0(sp)
                       addi  sp,sp,16
                       jr    ra
```

On x86-64, `push rbx` is autodecrement on the stack pointer `rsp` and `pop rbx` is autoincrement, both in implied mode because `rsp` is not named. The `call` pushes the return address and `ret` pops it.

RISC-V has no push. `keep` moves `sp` down once by 16 bytes, its **stack frame**, and stores the callee-saved `s0` and the return address register `ra` with base-plus-offset stores at 0 and 8 from `sp`. It must save `ra` because `call`, a jump and link, overwrites `ra` with the return address into `keep`. At the end it reloads both, moves `sp` back up and returns with `jr ra`. The frame is 16 bytes because the RISC-V convention keeps `sp` a multiple of 16.

> [!DEEPER] Going deeper: the same frame on MIPS
>
> On 32-bit MIPS, clang gives `keep` a 24-byte frame: `addiu $sp, $sp, -24`, then `$ra` stored at 20 and the callee-saved `$16` (`$s0`) at 16. The lowest 16 bytes are reserved for `helper`: the MIPS calling convention makes every caller set aside space in which the callee may store its four argument registers. The listing also shows `move $16, $4` written after `jal helper`. MIPS executes the instruction right after a branch or jump before the jump takes effect, in the **branch delay slot**, so `x` reaches `$16` before `helper` runs. Delay slots are covered in [memory and branch delays](/memory-and-branch-delays#delayed-branch).

<Quiz id="q7" />

> [!ARKITEK] Practice in Arkitek
> - [Arrays against pointers](arkitek:topic/tc-arrays-pointers) compares the indexed loop with the pointer loop instruction by instruction.
> - [Index or pointer: count](arkitek:exercise/tc4-x-arr-count) asks how many instructions each version executes.
> - [Stack frames, the frame pointer and recursion](arkitek:topic/isa-frames) builds a frame like the one of `keep` and follows it through a recursive call.
> - [A push](arkitek:exercise/bus11-x-modes-adec) checks where a push writes and what SP becomes.

## Practice: effective-address traces {#practice}

These problems use the notation of the chapter. Unless a problem says otherwise, the machine is little-endian, int and pointer are 4 bytes, and only data accesses are counted.

**Problem 1: every mode once.** Each instruction starts from the same state. R2 holds 0x9C40, R3 holds 16 and R5 holds 6. Memory holds 71 at 0x9C40, 0x9C4C at 0x9C44 (named PTR), $-6$ at 0x9C48, 112 at 0x9C4C, 9 at 0x9C50 (named VAL), 0x9C48 at 0x9C54, 64 at 0x9C58 and 23 at 0x9C5C. The last instruction is stored at 0x9C20. For each of `Move R7, #VAL`, `Load R7, VAL`, `Load R7, (R2)`, `Load R7, 8(R2)`, `Load R7, (R2,R3)`, `Load R7, 4(R2,R3)`, `Load R7, (R2,R5*4)`, `Load R7, (PTR)` and `Load R7, 0x38(PC)`, give the EA, the value left in R7 and the data accesses.

> [!SOLUTION] Show solution
>
> 1. `Move R7, #VAL` is immediate: the operand is the address itself, so R7 = 0x9C50 with 0 accesses.
> 2. `Load R7, VAL`, without `#`, is absolute: EA 0x9C50, so R7 = 9.
> 3. `Load R7, (R2)` is indirect: EA 0x9C40, so R7 = 71.
> 4. `Load R7, 8(R2)` is index: EA $8 + \text{0x9C40} = \text{0x9C48}$, so R7 = $-6$. R2 does not change.
> 5. `Load R7, (R2,R3)` is base with index. 16 is 0x10, so the EA is 0x9C50 and R7 = 9.
> 6. `Load R7, 4(R2,R3)`: EA $4 + \text{0x9C40} + \text{0x10} = \text{0x9C54}$, so R7 = 0x9C48, a value that happens to be an address.
> 7. `Load R7, (R2,R5*4)` is scaled index: $6 \times 4 = 24$ = 0x18, so the EA is 0x9C58 and R7 = 64.
> 8. `Load R7, (PTR)` is memory indirect. The first access reads PTR at 0x9C44 and finds 0x9C4C, the EA; the second reads 0x9C4C and finds 112. That is 2 accesses.
> 9. `Load R7, 0x38(PC)` is relative. After the fetch the PC is $\text{0x9C20} + 4 = \text{0x9C24}$, so the EA is $\text{0x9C24} + \text{0x38} = \text{0x9C5C}$ and R7 = 23.
> 10. The accesses add up to $0 + 1 + 1 + 1 + 1 + 1 + 1 + 2 + 1 = 9$.
>
> Three traps are common: treating `#VAL` and `VAL` as the same, counting the relative EA from the instruction's own address (0x9C58, which would give 64), and counting memory indirect as one access.

**Problem 2: steps of different sizes.** R6 holds 0x8C20. The bytes at 0x8C20 to 0x8C27 are 41, 7F, 03, 4B, 10, 27, 00, 00 (hex), and the machine is little-endian. `LoadByte` fills the rest of its register with zeros. The program is `LoadByte R2, (R6)+`, `LoadByte R3, (R6)+`, `Add R6, R6, #2`, `Load R4, (R6)+`, `LoadByte R5, -(R6)` and `Load R8, -(R6)`. Trace R6 and the loaded values, and say what goes wrong at the last step.

> [!SOLUTION] Show solution
>
> 1. The first `LoadByte` reads 0x8C20, so R2 = 0x41. A byte operand moves R6 by 1, to 0x8C21.
> 2. The second reads 0x8C21, so R3 = 0x7F, and R6 becomes 0x8C22.
> 3. The `Add` moves R6 to 0x8C24, a word boundary.
> 4. `Load R4, (R6)+` reads the four bytes 10, 27, 00, 00 at 0x8C24. Little-endian puts the least significant byte first, so the word is 0x00002710:
>
>    $$
>    2 \times 4096 + 7 \times 256 + 16 = 10000.
>    $$
>
>    A word operand moves R6 by 4, to 0x8C28.
> 5. `LoadByte R5, -(R6)` subtracts 1 first, so R6 = 0x8C27, and reads 00: R5 = 0.
> 6. `Load R8, -(R6)` subtracts 4 from 0x8C27, giving 0x8C23, which is not a multiple of 4. A RISC machine that requires aligned words raises an exception here. A machine that allows unaligned access, such as x86, reads bytes 4B, 10, 27, 00 and gets 0x0027104B.
>
> R6 goes through 0x8C21, 0x8C22, 0x8C24, 0x8C28, 0x8C27 and 0x8C23. Mixing byte and word steps on one pointer is what made it unaligned; alignment itself is explained in [the instruction set architecture](/demystifying-instruction-set-architecture#alignment).

**Problem 3: which mode does each statement need?** On a 32-bit machine with all the modes of this chapter, `x` is in R2, `buf` (a `char *`) in R3, `k` in R4, `pts` (an array of the 12-byte `struct pt` above) in R5, `j` in R6, `n` (a `struct node *`, with `next` at offset 0 and `len` at offset 4) in R7 and `src` (an `int *`) in R8. `table` is a global int array. Give a mode and the data accesses for `x = 64;`, `x = table[5];`, `x = buf[k];`, `x = pts[j].y;`, `x = n->next->len;` and `x = *src++;`.

> [!SOLUTION] Show solution
>
> 1. `x = 64` is immediate, `Move R2, #64`: 0 accesses.
> 2. `table[5]` has a constant index, so its address $\text{table} + 5 \times 4 = \text{table} + 20$ is fixed at link time. It is absolute mode, 1 access. The gcc output for `tab5` above reads exactly `tab+0x14`.
> 3. `buf[k]` with 1-byte chars needs no scaling: base with index, `LoadByte R2, (R3,R4)`, 1 access.
> 4. `pts[j].y` is at $\text{pts} + 12j + 4$. With R9 = $12j$, it is base with index and offset, `Load R2, 4(R5,R9)`, 1 access. Problem 4 shows how compilers form $12j$.
> 5. `n->next->len` takes two loads: `Load R9, (R7)` reads `next` (offset 0) with indirect mode, then `Load R2, 4(R9)` reads `len` with index mode. That is 2 accesses.
> 6. `*src++` is autoincrement, `Load R2, (R8)+`, 1 access, and R8 grows by 4.
>
> Statement 5 is not memory indirect in Hamacher's sense, which reads its pointer from a fixed address written in the instruction. Here the pointer's address is in R7 and the second read adds the offset 4, so it is an indirect load followed by an index load.

**Problem 4: a scale of 12.** The function `gety` returns `pts[j].y`. Give the byte offset of `pts[j].y` from `pts` and its value for $j = 2$. Then predict how gcc on x86-64, where the scale may only be 1, 2, 4 or 8, and a compiler for base RISC-V, which has only base plus offset, form the address without a multiply instruction.

> [!SOLUTION] Show solution
>
> 1. Each `struct pt` is 12 bytes and `y` is the second int, so the offset is $12j + 4$; for $j = 2$ it is $24 + 4 = 28$.
> 2. On x86-64, 12 is not a legal scale, but $12j = 3j \times 4$. `lea rax,[rsi+rsi*2]` computes $3j$ as a base plus scaled index without touching memory, and `mov eax,DWORD PTR [rdi+rax*4+0x4]` adds `pts`, $4 \times 3j$ and 4 in one load. The real output in the x86-64 listing above is exactly these two instructions.
> 3. On base RISC-V, gcc computes $3j$ as $2j + j$ and then multiplies by 4 with a shift:
>
>    ```text
>    slli  a5,a1,1
>    add   a1,a5,a1
>    slli  a1,a1,2
>    add   a0,a0,a1
>    lw    a0,4(a0)
>    ```
>
>    With Zba, `sh1add a1,a1,a1` forms $3j$ and `sh2add a1,a1,a0` adds $4 \times 3j$ to `pts` in two instructions. Clang for MIPS takes another route, $12j = 4j + 8j$, with two shifts and an add.
> 4. No compiler multiplies. Shifts, adds and `lea` are cheaper.

<Quiz id="q8" />

Every operand in this chapter cost a known number of instructions and memory accesses. The next chapter, [the CPU performance equation](/the-cpu-performance-equation), turns such counts into running time.

## Sources {#sources}

- The modes, their names and notation, the RISC/CISC grouping and the relative-mode example follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th edition, McGraw-Hill, 2012, chapter 2.
- RISC-V formats, `auipc`, `jalr` and the Zba instructions are defined in *The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA*, RISC-V International; the `%hi`, `%lo` and `gp` conventions are in the RISC-V ELF psABI specification.
- MIPS encodings and `$gp` follow D. A. Patterson and J. L. Hennessy, *Computer Organization and Design: The Hardware/Software Interface*, MIPS edition.
