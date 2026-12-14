---
title: "Fetch and Execution Steps for Every Instruction Class"
slug: "fetch-and-execution-steps"
date: "2026-12-13"
updated: "2026-12-13"
description: "The exact register transfers of all five steps for RISC-V arithmetic, immediate, load, store, branch, call and return instructions on the five-stage datapath, with MIPS and textbook differences, and what happens when memory needs more than one cycle."
tags: ["computer-architecture", "datapath", "risc-v", "register-transfer", "branches", "subroutine-calls", "memory-wait"]
series: "coa"
series_order: 12
teaches: ["step-tables", "load-store-steps", "branch-steps", "call-and-return-steps", "waiting-for-memory-mfc", "ir-field-positions"]
mentions: ["register-transfer-notation", "interstage-registers", "immediate-block", "sign-and-zero-extension", "pc-relative-branch-offset", "link-register", "lui-and-addi-constants", "equality-comparator", "cache-hit-miss", "mixed-cpi", "mips-branch-offset", "return-from-interrupt"]
prerequisites: ["instruction-execution-and-the-datapath", "mips-instruction-set-architecture", "the-cpu-performance-equation"]
merged_from: []
---

The previous chapter built a processor in which every instruction takes the same five steps, one clock cycle each. This chapter writes those steps down exactly. For each class of instruction (arithmetic, immediate, load, store, branch, call and return) it gives a **step table**: in each step, which register receives which value. Each table is then run on numbers, so you can watch the interstage registers fill and empty. The last part drops the assumption that memory always answers in one cycle.

**Prerequisites:** [Instruction execution and the five-stage datapath](/instruction-execution-and-the-datapath) for the register file, the interstage registers RA, RB, RZ, RM and RY, the multiplexers and the address generator; [Instruction formats and encoding](/mips-instruction-set-architecture) for the R, I and S formats; and [the CPU performance equation](/the-cpu-performance-equation) for cycles per instruction.

## Step notation and the two common steps {#common-steps}

The tables use [register transfer notation](/introduction-to-computer-organization-and-architecture#rtn). $[\text{PC}]$ means the contents of PC, and $[[\text{PC}]]$ means the contents of the memory word whose address is in PC. An arrow, as in $\text{RZ} \leftarrow [\text{RA}] + [\text{RB}]$, means that the value on the right is loaded into the register on the left at the clock edge that ends the step. Everything on the right side is read during the step, before that edge, so a step may read a register and load it in the same step.

Steps 1 and 2 are the same for every instruction.

1. **Fetch.** $\text{IR} \leftarrow [[\text{PC}]]$, $\text{PC} \leftarrow [\text{PC}] + 4$. MuxMA selects PC as the memory address, memory is read, and the word goes into IR. In the same step the address generator adds 4 to PC, so that after step 1 PC points at the next word. A RISC-V version of the processor also copies the old value of PC into a register called OldPC at this edge, for a reason the [section on branches](#branch-steps) explains.
2. **Decode and read.** The control circuitry decodes IR. At the same time the register file reads the two registers named by the source fields of IR and loads them into RA and RB.

Steps 3 to 5 depend on the class: step 3 uses the ALU or changes PC, step 4 accesses memory, and step 5 writes the register file.

Three timing rules hold throughout, and the step tables depend on them.

- RA, RB, RZ, RM, RY and PC-Temp are loaded at every clock edge, whether or not the instruction needs their new values. PC, IR and the register file change only when the control circuitry enables them.
- The register file is read in step 2 and written only at the edge that ends step 5. One instruction runs at a time, so the write of one instruction always comes before the read of the next.
- Every memory access takes one clock cycle. This holds when the word is in the cache, and the [section on waiting for memory](#mfc) removes it.

> [!NOTE]
> The second rule is the textbook's (Hamacher's) convention, and this series uses it. Once instructions overlap in a pipeline, the order of a write and a read in the same cycle matters. Arkitek's pipeline, like Patterson and Hennessy's, writes the register file in the first half of the cycle and reads it in the second half; [Data dependencies: stalls, forwarding and load delays](/delving-deeper-into-the-mips-pipeline#split-cycle) counts stalls under both conventions.

## Where the register fields sit in IR {#field-positions}

As [the register file section](/instruction-execution-and-the-datapath#register-file) of the previous chapter showed, step 2 reads registers before decoding has finished. That is possible only if the register numbers sit at the same bit positions in every instruction, so that IR can be wired straight to the register file's address inputs. In RISC-V:

- bits 19–15 hold **rs1** and go to Address A, so RA receives $[\text{rs1}]$;
- bits 24–20 hold **rs2** and go to Address B, so RB receives $[\text{rs2}]$;
- bits 11–7 hold **rd** and go to Address C, the register written in step 5.

Each field is 5 bits because $2^5 = 32$ registers. The wiring never changes, so the register file reads two registers in step 2 of every instruction, including those that need one register or none. In `lw x4, 24(x6)` there is no rs2: bits 24–20 hold the low five bits of the offset 24, which are 11000, so port B reads x24, and RB receives a value that nobody uses. Ignoring an unwanted value costs nothing, while waiting for the decoder before reading would lengthen step 2 of every instruction.

Hamacher's textbook processor, whose organisation this series follows, places its fields differently, as Figure 1 shows. Its register format, as in `Add R7, R2, R3`, has the first source in bits 31–27, the second source in bits 26–22, the destination in bits 21–17 and the operation code in bits 16–0. Its immediate format, as in `Load R4, 24(R6)`, has the source in bits 31–27, the destination in bits 26–22, a 16-bit constant in bits 21–6 and the operation code in bits 5–0. The two source fields stay in place, which is what step 2 needs, but the destination moves. Two consequences follow. A multiplexer, MuxC, must choose the destination field for Address C. And in a load, port B reads the destination register itself, R4, because its field sits where the second source sits in the register format. MIPS is similar: rs is in bits 25–21 and rt in bits 20–16 in both the R and the I format, but the destination is rd (bits 15–11) in the R format and rt in the I format, so the MIPS datapath has a destination multiplexer as well, which [the MIPS single-cycle datapath](/mips-single-cycle-datapath#fetch-r-type) calls RegDst. RISC-V keeps rd in bits 11–7 in every format that writes a register, so Address C is wired directly.

![Six instruction bars, 32 bits each, two per instruction set. RISC-V R format (add): funct7, rs2 in bits 24 to 20, rs1 in bits 19 to 15, funct3, rd in bits 11 to 7, opcode. RISC-V I format (lw): imm[11:0] in bits 31 to 20, whose low five bits 24 to 20 are read by port B anyway, rs1, funct3, rd, opcode. Textbook register format: source 1 in bits 31 to 27, source 2 in 26 to 22, destination in 21 to 17, OP code in 16 to 0. Textbook immediate format: source in 31 to 27, destination in 26 to 22, immediate in 21 to 6, OP code in 5 to 0. MIPS R format: op, rs, rt, rd, shamt, funct. MIPS I format: op, rs, rt as the destination, immediate. Fields wired to Address A are blue, to Address B orange and to Address C green.](figures/fields.svg)

*Figure 1. Register fields in three instruction sets. Blue fields drive Address A, orange Address B and green Address C. Only RISC-V keeps all three in place.*

<Quiz id="q1" />

## Add: the reference step table {#add-steps}

`add x7, x2, x3` adds the contents of x2 and x3 and puts the sum in x7. Its step table is the reference for all the others:

| Step | Action |
|---|---|
| 1 | $\text{IR} \leftarrow [[\text{PC}]]$, $\text{PC} \leftarrow [\text{PC}] + 4$ |
| 2 | Decode; $\text{RA} \leftarrow [\text{x2}]$, $\text{RB} \leftarrow [\text{x3}]$ |
| 3 | $\text{RZ} \leftarrow [\text{RA}] + [\text{RB}]$ |
| 4 | $\text{RY} \leftarrow [\text{RZ}]$ |
| 5 | $\text{x7} \leftarrow [\text{RY}]$ |

In step 3 MuxB selects input 0, so RB reaches the ALU, and the ALU adds. In step 4 there is no memory operand; MuxY selects input 0 and the sum simply moves on to RY. In step 5 the destination number, 7, comes from bits 11–7 of IR. Step 4 has no real work, but it is kept so that every instruction follows the same five steps, which keeps the control simple and, later, lets the steps become [pipeline stages](/towards-pipelining).

Now run it. The instruction is at address 0x1000, x2 holds 25, x3 holds 17, and x7 holds 0.

- **Step 1.** The word at 0x1000 goes into IR, and PC becomes 0x1004.
- **Step 2.** RA receives 25 and RB receives 17.
- **Step 3.** The ALU computes $25 + 17 = 42$, and RZ receives 42.
- **Step 4.** RY receives 42.
- **Step 5.** x7 becomes 42. The instruction took five cycles.

## Load and store {#load-store}

`lw x4, 24(x6)` adds 24 to the contents of x6 and loads the word at that address into x4, the base-plus-offset mode that the textbook calls [index mode](/addressing-modes#index-modes):

| Step | Action |
|---|---|
| 1 | $\text{IR} \leftarrow [[\text{PC}]]$, $\text{PC} \leftarrow [\text{PC}] + 4$ |
| 2 | Decode; $\text{RA} \leftarrow [\text{x6}]$ |
| 3 | $\text{RZ} \leftarrow [\text{RA}] + 24$ |
| 4 | $\text{RY} \leftarrow [[\text{RZ}]]$ |
| 5 | $\text{x4} \leftarrow [\text{RY}]$ |

In step 3 MuxB selects input 1, the immediate, which the immediate block has sign-extended to 32 bits, and the ALU forms the effective address. In step 4 MuxMA selects input 0, so RZ gives memory its address, and MuxY selects input 1, so the data read from memory reach RY.

Let the load sit at 0x1004, with x6 = 0x2000, the word at 0x2018 holding 93, x4 holding 5 and x24 holding 30. Step 1 leaves PC at 0x1008. In step 2 RA receives 0x2000, and RB receives 30 from x24 as explained in the [previous section](#field-positions). In step 3 the ALU adds 24, which is 0x18, so RZ receives 0x2018; RM copies RB's 30, which no one uses either. In step 4 memory returns 93 and RY receives it, and in step 5 x4 changes from 5 to 93. On the textbook's format RB would have received 5, the old value of R4 itself, for the same reason.

`sw x8, 12(x9)` stores the contents of x8 at address 12 + [x9]:

| Step | Action |
|---|---|
| 1 | $\text{IR} \leftarrow [[\text{PC}]]$, $\text{PC} \leftarrow [\text{PC}] + 4$ |
| 2 | Decode; $\text{RA} \leftarrow [\text{x9}]$, $\text{RB} \leftarrow [\text{x8}]$ |
| 3 | $\text{RZ} \leftarrow [\text{RA}] + 12$, $\text{RM} \leftarrow [\text{RB}]$ |
| 4 | $[\text{RZ}] \leftarrow [\text{RM}]$ (memory write) |
| 5 | No action |

The data register x8 sits in the rs2 field of the S format, so port B reads it in step 2. The data then moves one register per step: RB after step 2, RM after step 3, memory in step 4. RM exists because memory in step 4 can take its inputs only from the registers just before it, RZ and RM. Step 5 is empty because a store writes no register.

With the store at 0x1008, x8 = 61, x9 = 0x3000 and the word at 0x300C holding 0: PC becomes 0x100C, RA receives 0x3000 and RB 61, RZ receives $0\text{x}3000 + 12 = 0\text{x}300\text{C}$ and RM 61, and in step 4 the word at 0x300C becomes 61. In step 5 nothing changes.

The step tables are mechanical enough to program. The function below executes one RISC-V instruction word on a model of the datapath and prints what each step's clock edge loads; the program takes the words of the chapter's nine instructions on its command line, as the assembler produced them. The first three steps:

```c id="steps-core"
    printf("%s at %s\n", text, show(pc));
    pc += 4;                                          /* T1: fetch */
    printf("  T1 IR <- word, PC=%s\n", show(pc));
    ra = x[(ir >> 15) & 31];                          /* T2: rs1, rs2 */
    rb = x[(ir >> 20) & 31];
    printf("  T2 RA=%s RB=%s\n", show(ra), show(rb));
    if (op == 0x63) {                                 /* T3: beq */
        if (ra == rb)
            pc = old + (uint32_t)imm;
        printf("  T3 %s, PC=%s\n", ra == rb ? "equal" : "unequal", show(pc));
    } else if (op == 0x67) {                          /* T3: jalr */
        pctemp = pc;
        pc = (ra + (uint32_t)imm) & ~1u;
        printf("  T3 PC-Temp=%s PC=%s\n", show(pctemp), show(pc));
    } else {                                          /* T3: the ALU */
        uint32_t inb = op == 0x33 ? rb : (uint32_t)imm;
        rz = ((ir >> 12) & 7) == 6 ? (ra | inb) : ra + inb;
        rm = rb;
        printf("  T3 RZ=%s RM=%s\n", show(rz), show(rm));
    }
```

<details><summary>Full program</summary>

```c title="steps.c"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

static uint32_t x[32];                      /* the register file */
static uint32_t maddr[4], mval[4];          /* a few words of memory */
static int nmem;

static uint32_t mem_read(uint32_t a)
{
    for (int i = 0; i < nmem; i++)
        if (maddr[i] == a)
            return mval[i];
    return 0;
}

static void mem_write(uint32_t a, uint32_t v)
{
    for (int i = 0; i < nmem; i++)
        if (maddr[i] == a) {
            mval[i] = v;
            return;
        }
    maddr[nmem] = a;
    mval[nmem++] = v;
}

/* Small values in decimal, addresses and large values in hex. */
static const char *show(uint32_t u)
{
    static char buf[4][16];
    static int k;
    char *s = buf[k++ % 4];
    int32_t v = (int32_t)u;
    if (v >= -4096 && v < 4096)
        snprintf(s, sizeof buf[0], "%d", (int)v);
    else
        snprintf(s, sizeof buf[0], "0x%X", (unsigned)u);
    return s;
}

/* The immediate block: pick the bits for the format, extend bit 31. */
static int32_t imm_of(uint32_t w)
{
    uint32_t op = w & 0x7F;
    if (op == 0x23)                         /* S: stores */
        return ((int32_t)(w & 0xFE000000) >> 20) | ((w >> 7) & 0x1F);
    if (op == 0x63)                         /* B: branches */
        return ((int32_t)(w & 0x80000000) >> 19) | ((w & 0x80) << 4)
               | ((w >> 20) & 0x7E0) | ((w >> 7) & 0x1E);
    return (int32_t)w >> 20;                /* I: loads, addi, ori, jalr */
}

/* One instruction, five steps; each line shows what the step's edge loads. */
static void run(uint32_t pc, uint32_t ir, const char *text)
{
    uint32_t op = ir & 0x7F, rd = (ir >> 7) & 31, old = pc;
    uint32_t ra, rb, rz = 0, rm = 0, ry = 0, pctemp = 0;
    int32_t imm = imm_of(ir);

    printf("%s at %s\n", text, show(pc));
    pc += 4;                                          /* T1: fetch */
    printf("  T1 IR <- word, PC=%s\n", show(pc));
    ra = x[(ir >> 15) & 31];                          /* T2: rs1, rs2 */
    rb = x[(ir >> 20) & 31];
    printf("  T2 RA=%s RB=%s\n", show(ra), show(rb));
    if (op == 0x63) {                                 /* T3: beq */
        if (ra == rb)
            pc = old + (uint32_t)imm;
        printf("  T3 %s, PC=%s\n", ra == rb ? "equal" : "unequal", show(pc));
    } else if (op == 0x67) {                          /* T3: jalr */
        pctemp = pc;
        pc = (ra + (uint32_t)imm) & ~1u;
        printf("  T3 PC-Temp=%s PC=%s\n", show(pctemp), show(pc));
    } else {                                          /* T3: the ALU */
        uint32_t inb = op == 0x33 ? rb : (uint32_t)imm;
        rz = ((ir >> 12) & 7) == 6 ? (ra | inb) : ra + inb;
        rm = rb;
        printf("  T3 RZ=%s RM=%s\n", show(rz), show(rm));
    }
    if (op == 0x03)                                   /* T4: memory */
        ry = mem_read(rz);
    else if (op == 0x67)
        ry = pctemp;
    else
        ry = rz;
    if (op == 0x23) {
        mem_write(rz, rm);
        printf("  T4 word at %s <- %s\n", show(rz), show(rm));
    } else if (op == 0x63)
        printf("  T4 no action\n");
    else
        printf("  T4 RY=%s\n", show(ry));
    if (op == 0x63 || op == 0x23)                     /* T5: write */
        printf("  T5 no action\n");
    else if (rd == 0)
        printf("  T5 write to x0 discarded\n");
    else {
        x[rd] = ry;
        printf("  T5 x%u=%s\n", (unsigned)rd, show(x[rd]));
    }
}

/* The instruction words come from the command line, as the assembler made them. */
int main(int argc, char *argv[])
{
    uint32_t w[9];
    if (argc != 10)
        return 1;
    for (int i = 0; i < 9; i++)
        w[i] = (uint32_t)strtoul(argv[i + 1], NULL, 16);
    x[2] = 25; x[3] = 17; x[7] = 0;
    run(0x1000, w[0], "add x7, x2, x3");
    x[6] = 0x2000; x[4] = 5; x[24] = 30; mem_write(0x2018, 93);
    run(0x1004, w[1], "lw x4, 24(x6)");
    x[8] = 61; x[9] = 0x3000;
    run(0x1008, w[2], "sw x8, 12(x9)");
    x[4] = 11;
    run(0x1020, w[3], "addi x5, x4, -12");
    run(0x1024, w[4], "ori x5, x4, -12");
    run(0x1040, w[5], "beq x0, x0, LOOP");
    x[3] = 7; x[8] = 7;
    run(0x1050, w[6], "beq x3, x8, DONE");
    x[8] = 9;
    run(0x1050, w[6], "beq x3, x8, DONE");
    x[12] = 0x4000;
    run(0x1060, w[7], "jalr x1, 0(x12)");
    run(0x4020, w[8], "jalr x0, 0(x1)");
    return 0;
}
```

</details>

The first part of its output follows the three examples so far:

```text id="out-add-load-store"
add x7, x2, x3 at 0x1000
  T1 IR <- word, PC=0x1004
  T2 RA=25 RB=17
  T3 RZ=42 RM=17
  T4 RY=42
  T5 x7=42
lw x4, 24(x6) at 0x1004
  T1 IR <- word, PC=0x1008
  T2 RA=0x2000 RB=30
  T3 RZ=0x2018 RM=30
  T4 RY=93
  T5 x4=93
sw x8, 12(x9) at 0x1008
  T1 IR <- word, PC=0x100C
  T2 RA=0x3000 RB=61
  T3 RZ=0x300C RM=61
  T4 word at 0x300C <- 61
  T5 no action
```

The tables hide two assumptions. Each memory access fits in one cycle, which holds for a cache hit, since the cache is on the processor chip and nearly as fast as the register file. And step 2 always reads two registers, although a table names only those the instruction uses; the load's RB and RM above show the unused values.

<ArkitekReplay input="verify/arkitek/arka-steps.json" label="Run the add, the load and the store on Arkitek's five-stage machine" />

Arkitek's Multi-stage lab runs the same machine on Arka, its teaching instruction set written in the textbook's style, so the replay shows these three instructions as `Add R7, R2, R3`, `Load R4, 24(R6)` and `Store R8, 12(R9)`, after six `Move` instructions that set up the registers. Each instruction takes five steps of one cycle, and the replay stops at the load's step 3, where RZ receives 0x2018.

<Quiz id="q2" />

**Problem.** `lw x14, -40(x19)` is at address 0x7A0C. Before it is fetched, x19 holds 0x9C50, x14 holds 33 and x24 holds 33. Memory holds 860 at 0x9C10, 1207 at 0x9C28 and 45 at 0x9C78. Give PC, RA, RB, RZ, RM and RY at the end of each step, and the final value of x14.

> [!SOLUTION] Show solution
>
> 1. Step 1: the instruction goes into IR and PC becomes $0\text{x}7\text{A}0\text{C} + 4 = 0\text{x}7\text{A}10$.
> 2. Step 2: RA receives 0x9C50 from x19. The offset −40 is 0xFD8 in 12 bits, whose low five bits are 11000, so port B reads x24 and RB receives 33.
> 3. Step 3: the ALU adds the sign-extended −40. Since 40 is 0x28, RZ receives $0\text{x}9\text{C}50 - 0\text{x}28 = 0\text{x}9\text{C}28$. RM loads at every edge, so it receives RB's 33, which nothing uses.
> 4. Step 4: MuxMA selects RZ, memory returns 1207 from 0x9C28, and MuxY passes it to RY.
> 5. Step 5: x14 becomes 1207. Its old value 33 changes only at the edge that ends step 5.
> 6. Answer: PC 0x7A10, RA 0x9C50, RB and RM 33, RZ 0x9C28, RY and x14 1207.
> 7. Two traps. Leaving RB and RM empty ignores that both ports read in step 2 and that the interstage registers load at every edge. Reading −40 as −0x40 gives the address 0x9C10 and the wrong value 860; forgetting the sign gives 0x9C78 and 45.

**Problem.** A student writes this step table for `sw x13, 8(x20)`, with x20 = 0x8A30 and x13 = 0x51: step 1 normal fetch; step 2 $\text{RA} \leftarrow [\text{x13}]$, $\text{RB} \leftarrow [\text{x20}]$; step 3 $\text{RZ} \leftarrow [\text{RA}] + 8$, $\text{RM} \leftarrow [\text{RB}]$; step 4 memory address from RZ and memory data from RB; step 5 $\text{x13} \leftarrow [\text{RY}]$. Which steps are wrong, what would each mistake do, and what is the correct result?

> [!SOLUTION] Show solution
>
> 1. Step 1 is right.
> 2. Step 2 is wrong. The base register x20 is in the rs1 field and must reach the ALU through RA; the data register x13 is in rs2 and arrives in RB. The wiring makes this automatic, so the student's version cannot even happen in hardware; if it did, 0x8A30 would be stored at $0\text{x}51 + 8 = 0\text{x}59$.
> 3. Step 3 is right once step 2 is fixed: RZ receives $0\text{x}8\text{A}30 + 8 = 0\text{x}8\text{A}38$ and RM receives 0x51.
> 4. Step 4 is wrong. There is no path from RB to memory; the data come from RM, so the action is $[\text{RZ}] \leftarrow [\text{RM}]$.
> 5. Step 5 is wrong. A store writes no register, so step 5 has no action. RY loads at every edge and holds 0x8A38 (MuxY passes RZ), so a write in step 5 would change a register. In RISC-V it would not even be x13: Address C takes bits 11–7, which in the S format hold the low offset bits, 01000, so x8 would receive 0x8A38.
> 6. The correct run writes 0x51 into the word at 0x8A38 and changes no register.

## Immediate operands and extension {#immediates}

`addi x5, x4, -12` differs from `add` in two steps only: step 2 needs just x4, and in step 3 MuxB selects input 1, so the ALU receives the immediate in place of RB. The 12-bit field holds 0xFF4. The immediate block copies its top bit into all the upper bits, producing 0xFFFFFFF4, which is −12. With x4 = 11 the result is $11 + (-12) = -1$.

`ori x5, x4, -12` has the same field and the same steps. RISC-V sign-extends every immediate, logical ones included, so the OR operand is again 0xFFFFFFF4, and $11 \lor \text{0xFFFFFFF4} = \text{0xFFFFFFFF}$, which is −1 again. The textbook processor and MIPS treat the two instructions differently: arithmetic immediates are sign-extended, logical ones are zero-extended. Their 16-bit field 0xFFF4 becomes 0xFFFFFFF4 for an add, giving −1, and 0x0000FFF4 for an OR, giving $11 \lor \text{0x0000FFF4} = \text{0x0000FFFF}$. In those machines the immediate block must look at the operation code to choose the extension; in RISC-V it only chooses the bit positions, which depend on the format. The program's output for the two RISC-V instructions:

```text id="out-immediates"
addi x5, x4, -12 at 0x1020
  T1 IR <- word, PC=0x1024
  T2 RA=11 RB=0
  T3 RZ=-1 RM=0
  T4 RY=-1
  T5 x5=-1
ori x5, x4, -12 at 0x1024
  T1 IR <- word, PC=0x1028
  T2 RA=11 RB=0
  T3 RZ=-1 RM=0
  T4 RY=-1
  T5 x5=-1
```

<Quiz id="q3" />

**Problem.** Put the constant 0x7E5BA9C into x11 with two RISC-V instructions, [`lui` followed by `addi`](/mips-instruction-set-architecture#constants). `lui rd, U` places the 20-bit U in bits 31–12 of rd and zeros below. (a) What must U and the `addi` immediate be? (b) What goes wrong if U is simply the upper 20 bits, 0x7E5B? (c) Would `ori` in place of `addi` help? (d) How does MIPS do the same job with `lui` and `ori`?

> [!SOLUTION] Show solution
>
> 1. Split the constant: the low 12 bits are 0xA9C and the upper bits are 0x7E5B. Bit 11 of 0xA9C is 1, because 0xA is 1010 in binary.
> 2. `addi` sign-extends its 12 bits, so the field 0xA9C means $\text{0xA9C} - \text{0x1000} = 2716 - 4096 = -1380$. To compensate, U must be one larger: $U = \text{0x7E5C}$, and
>
>    $$
>    \text{0x7E5C000} - 1380 = \text{0x7E5BA9C}.
>    $$
>
> 3. (b) With $U = \text{0x7E5B}$ the result is $\text{0x7E5B000} - 1380 = \text{0x7E5AA9C}$, which is 0x1000 too small.
> 4. (c) No. RISC-V's `ori` also sign-extends, so the operand is 0xFFFFFA9C and the OR sets every upper bit: x11 becomes 0xFFFFFA9C, which is −1380.
> 5. (d) MIPS splits 16 and 16: `lui $11, 0x7E5` and then `ori $11, $11, 0xBA9C`. MIPS `ori` zero-extends, so no correction is needed. With `addiu` in place of `ori` the same trap appears: 0xBA9C has its top bit set and means −17764, and the result is 0x7E4BA9C, with the upper half one too small.
> 6. On the datapath, `lui` needs an immediate block that can place a field in the upper 20 bits, and an ALU operation that passes its B input through, because `lui` has no source register: its bits 19–15 are part of the constant, so whatever RA receives must be ignored.

> [!REALRUN] On a real machine
>
> The GNU assembler's `li x11, 0x7E5BA9C` makes exactly the corrected pair, and on a 64-bit RISC-V Linux run under QEMU the three versions of part (a) to (c), and the two immediates of this section, give:
>
> ```text
> 6b3c:	07e5c5b7          	lui	x11,0x7e5c
> 6b40:	a9c58593          	addi	x11,x11,-1380 # 7e5ba9c <LOOP2+0x7e54fac>
>
> li 0x7E5BA9C          -> 0x7e5ba9c
> lui 0x7E5B, addi -1380 -> 0x7e5aa9c
> lui 0x7E5B, ori -1380  -> -1380
> addi -12 on 11 -> -1
> ori  -12 on 11 -> -1
> ```

## Branches {#branch-steps}

An unconditional branch only changes PC. Take a loop whose first instruction, LOOP, is at 0x1010, and a branch back to it at 0x1040. RISC-V has no separate unconditional branch in the B format; `beq x0, x0, LOOP` compares x0 with itself and is always taken. (Assemblers usually write `j LOOP`, a jump-and-link whose link goes to x0; the [call section](#call-return) shows what that means.)

| Step | Action |
|---|---|
| 1 | $\text{IR} \leftarrow [[\text{PC}]]$, $\text{OldPC} \leftarrow [\text{PC}]$, $\text{PC} \leftarrow [\text{PC}] + 4$ |
| 2 | Decode; the immediate block extends the offset |
| 3 | $\text{PC} \leftarrow [\text{OldPC}] + \text{offset}$ |
| 4 | No action |
| 5 | No action |

The offset is the distance from the branch to the target, and the instruction sets [disagree about where that distance starts](/addressing-modes#relative). By step 3, PC already holds 0x1044, the address after the branch. The textbook's processor and MIPS measure the offset from there, so their offset is $\text{0x1010} - \text{0x1044} = -\text{0x34} = -52$, and step 3 is simply $\text{PC} \leftarrow [\text{PC}] + \text{offset}$, with MuxINC selecting the offset in place of 4. MIPS stores the offset in words, −13. RISC-V measures from the branch's own address, so the offset is $\text{0x1010} - \text{0x1040} = -48$. Since PC has moved on by then, a RISC-V version of the processor needs the branch's address in step 3. It keeps it in OldPC, a register loaded from PC at the same edge that loads IR; Harris and Harris's multicycle RISC-V processor has exactly this register. Adding −48 to 0x1040 gives 0x1010.

![An address line from 0x1010 to 0x1044 with LOOP at 0x1010, the branch at 0x1040 and the next instruction at 0x1044. An upper arc from 0x1040 back to 0x1010 is labelled RISC-V: offset −48, measured from the branch itself. A lower arc from 0x1044 back to 0x1010 is labelled textbook and MIPS: offset −52 bytes (−13 words in MIPS), measured from the updated PC. A note shows the trap: −48 added to 0x1044 lands on 0x1014, and −52 added to 0x1040 lands on 0x100C.](figures/branch-offset.svg)

*Figure 2. One branch, two conventions for its offset. Using one machine's offset on the other lands one instruction away from the target.*

The classic mistake is to mix the conventions. On the textbook's machine an offset of −48 sends the branch to $\text{0x1044} - 48 = \text{0x1014}$, one instruction too far; on RISC-V an offset of −52 lands on 0x100C, one instruction too early.

A conditional branch adds a test. `beq x3, x8, DONE` sits at 0x1050 and DONE at 0x1080, so its RISC-V offset is $\text{0x1080} - \text{0x1050} = 48$ (the textbook's would be $\text{0x1080} - \text{0x1054} = 44$).

| Step | Action |
|---|---|
| 1 | $\text{IR} \leftarrow [[\text{PC}]]$, $\text{OldPC} \leftarrow [\text{PC}]$, $\text{PC} \leftarrow [\text{PC}] + 4$ |
| 2 | Decode; $\text{RA} \leftarrow [\text{x3}]$, $\text{RB} \leftarrow [\text{x8}]$ |
| 3 | Compare $[\text{RA}]$ and $[\text{RB}]$; if equal, $\text{PC} \leftarrow [\text{OldPC}] + \text{offset}$ |
| 4 | No action |
| 5 | No action |

If x3 and x8 both hold 7, PC becomes $\text{0x1050} + 48 = \text{0x1080}$. If x8 holds 9, PC is not loaded in step 3, keeps the 0x1054 it received in step 1, and the next instruction in sequence runs. The program shows the three branches:

```text id="out-branches"
beq x0, x0, LOOP at 0x1040
  T1 IR <- word, PC=0x1044
  T2 RA=0 RB=0
  T3 equal, PC=0x1010
  T4 no action
  T5 no action
beq x3, x8, DONE at 0x1050
  T1 IR <- word, PC=0x1054
  T2 RA=7 RB=7
  T3 equal, PC=0x1080
  T4 no action
  T5 no action
beq x3, x8, DONE at 0x1050
  T1 IR <- word, PC=0x1054
  T2 RA=7 RB=9
  T3 unequal, PC=0x1054
  T4 no action
  T5 no action
```

Step 3 must compare the registers and then decide whether to load PC, all within one clock cycle. Subtracting and testing for zero would work, but a subtraction must propagate carries across all 32 bits (bit 0 to bit 31 in a ripple-carry adder; a carry-lookahead adder is shallower but still deeper than a comparator) and then test the result for zero. An equality **comparator** is faster: an XNOR gate for each bit position outputs 1 when the two bits are the same, and a 32-input AND of those outputs is 1 exactly when all bits agree. All 32 bits are checked at once, with no carry chain.

> [!REALRUN] On a real machine
>
> The GNU assembler for RISC-V and the LLVM assembler for MIPS32, with each branch placed at the chapter's addresses, encode the offsets as follows; the first two lines are RISC-V and the last two MIPS, whose words are shown byte by byte:
>
> ```text
> 1040:	fc0008e3          	beq	x0,x0,1010 <LOOP>
> 1050:	02818863          	beq	x3,x8,1080 <DONE>
> 1040: 10 00 ff f3  	b	0x1010 <LOOP>
> 1050: 10 68 00 0b  	beq	$3, $8, 0x1080 <DONE>
> ```
>
> The MIPS fields are 0xfff3, which is −13 words or −52 bytes from 0x1044, and 0x000b, which is 11 words or 44 bytes from 0x1054. The RISC-V words hold −48 and 48 in the B format's scattered bits.

<ArkitekReplay input="verify/arkitek/riscv-classes.json" label="Encode and run these branches, a call and a return in Arkitek" />

In Arkitek's Instruction lab the program starts at an address the lab chooses, so the replay builds the same distances with filler instructions: a branch back 12 words carries −48, a branch forward 12 words carries 48, and both are measured from the branch itself.

<Quiz id="q4" />

<Quiz id="q5" />

> [!DEEPER] Going deeper: other conditions and where the decision moves
>
> `blt` and `bge` compare signed values and `bltu` and `bgeu` unsigned ones. Equality needs only the XNOR-and-AND comparator, but an order comparison needs a subtraction: for signed values the sign of the difference XORed with the overflow bit, for unsigned values its carry out. That is why these branches cost more logic. The textbook's processor decides every branch in step 3. When the steps become pipeline stages, a later instruction is fetched while the branch is still being decided, so designers move the comparison and the target addition into the decode stage; [Memory delays and branch delays](/memory-and-branch-delays#target-in-decode) works out the cycles this saves.

**Problem.** A RISC-V `blt x20, x13, LOOP` carries the offset −72, and LOOP is at 0x6AF0. (a) At what address is the branch? (b) Give PC at the end of each step when x20 = 5 and x13 = 12, and again when x20 = 15. (c) Where would the branch be on the textbook's processor, whose offsets are measured from the updated PC?

> [!SOLUTION] Show solution
>
> 1. (a) RISC-V measures from the branch itself, so $A + (-72) = \text{0x6AF0}$. Since 72 is 0x48, $A = \text{0x6AF0} + \text{0x48} = \text{0x6B38}$.
> 2. (b) First case: $5 < 12$, so the branch is taken. Step 1 leaves PC at 0x6B3C, step 2 does not change it, step 3 loads $[\text{OldPC}] + (-72) = \text{0x6AF0}$, and steps 4 and 5 leave it there: 0x6B3C, 0x6B3C, 0x6AF0, 0x6AF0, 0x6AF0.
> 3. Second case: $15 < 12$ is false, PC is not loaded in step 3, and it stays 0x6B3C for all five steps; the next instruction comes from 0x6B3C.
> 4. The two cases differ only in whether PC is loaded in step 3. The target is computed either way.
> 5. (c) On the textbook's processor $A + 4 - 72 = \text{0x6AF0}$, so $A = \text{0x6B34}$. MIPS gives the same address with the word offset −18.
> 6. The traps: computing 0x6AF0 + 72 on a machine that measures from the updated PC puts the branch one instruction too late, and reading the offset field as an unsigned number turns a short backward branch into a long forward one.

## Calls and returns {#call-return}

A call jumps to a subroutine and saves the address of the next instruction, the **return address**, so that the subroutine can come back. RISC-V's call through a register is `jalr x1, 0(x12)`: jump to the address in x12 and put the return address in x1, which the [calling convention](/mips-instruction-set-architecture#registers) reserves for it and also names ra. Let it sit at 0x1060, with the subroutine SUB at 0x4000 = [x12].

| Step | Action |
|---|---|
| 1 | $\text{IR} \leftarrow [[\text{PC}]]$, $\text{PC} \leftarrow [\text{PC}] + 4$ |
| 2 | Decode; $\text{RA} \leftarrow [\text{x12}]$ |
| 3 | $\text{PC-Temp} \leftarrow [\text{PC}]$, $\text{PC} \leftarrow [\text{RA}]$ |
| 4 | $\text{RY} \leftarrow [\text{PC-Temp}]$ |
| 5 | $\text{x1} \leftarrow [\text{RY}]$ |

Step 1 leaves PC at 0x1064, the return address, and step 2 puts 0x4000 in RA. In step 3, at one clock edge, PC-Temp receives 0x1064 and PC receives 0x4000 through MuxPC's input 0. In step 4 MuxY selects input 2 and RY receives 0x1064; in step 5 x1 becomes 0x1064. The next fetch comes from 0x4000, the first instruction of SUB.

PC-Temp exists because of the register file's timing. The register file is written only in step 5, but PC must receive the subroutine's address in step 3, and its old value would be lost at that edge. PC-Temp holds the return address for one step, RY for the next, and step 5 writes it into x1.

The return is `jalr x0, 0(x1)`, which assemblers write as `ret`. At 0x4020, with x1 = 0x1064:

| Step | Action |
|---|---|
| 1 | $\text{IR} \leftarrow [[\text{PC}]]$, $\text{PC} \leftarrow [\text{PC}] + 4$ |
| 2 | Decode; $\text{RA} \leftarrow [\text{x1}]$ |
| 3 | $\text{PC-Temp} \leftarrow [\text{PC}]$, $\text{PC} \leftarrow [\text{RA}]$ |
| 4 | $\text{RY} \leftarrow [\text{PC-Temp}]$ |
| 5 | $\text{x0} \leftarrow [\text{RY}]$, which has no effect |

In step 3 PC receives 0x1064, the word after the call. RISC-V uses one instruction for both jobs: the return is a call whose return address goes to x0, and since x0 always reads 0, the write in step 5 is discarded. `j LOOP`, which is `jal x0, LOOP`, uses the same trick with a PC-relative target. The program shows both:

```text id="out-call-return"
jalr x1, 0(x12) at 0x1060
  T1 IR <- word, PC=0x1064
  T2 RA=0x4000 RB=0
  T3 PC-Temp=0x1064 PC=0x4000
  T4 RY=0x1064
  T5 x1=0x1064
jalr x0, 0(x1) at 0x4020
  T1 IR <- word, PC=0x4024
  T2 RA=0x1064 RB=0
  T3 PC-Temp=0x4024 PC=0x1064
  T4 RY=0x4024
  T5 write to x0 discarded
```

The textbook's processor does the same with separate `Call_Register` and `Return` instructions and a general-purpose register named LINK. Its call has no destination field: the control circuitry supplies LINK's address through MuxC in step 5, after decoding is long finished. Its `Return` has no write and steps 4 and 5 are empty. Its return must read LINK in step 2, while decoding is still under way, so the encoding of `Return` puts LINK's number in bits 31–27, the field wired to Address A. MIPS's `jal` likewise writes a fixed register, `$31`. In RISC-V the link register is named in rd and the return reads it through rs1, so the fixed wiring of Figure 1 serves both without special cases.

Returning from an interrupt works like a return through another register. The textbook's processor saves the interrupted PC in a general-purpose register called IRA and returns through it. RISC-V saves it in a control and status register, mepc, and returns with `mret`, which [Exceptions, multicycle operations and deeper pipelines](/exceptions-and-long-latency-pipelines#exception-classes) covers.

> [!DEEPER] Going deeper: a nonzero offset in jalr
>
> The general `jalr rd, imm(rs1)` jumps to $([\text{rs1}] + \text{imm})$ with bit 0 cleared. The calls and returns here use offset 0, so the target is simply RA, as in the textbook's datapath. With an offset, the target is the ALU's sum of RA and the immediate, available late in step 3, so a RISC-V datapath sends the ALU output to MuxPC (or loads PC in step 4 from RZ). The program above computes $([\text{RA}] + \text{imm})$ with bit 0 cleared, which equals RA in these examples.

<Quiz id="q6" />

**Problem.** The main program calls SUB1 with `jalr x1, 0(x17)` at 0x58F8, where x17 holds 0xA300; x1 holds an old value, 0x6D24. Inside SUB1, `jalr x1, 0(x21)` at 0xA310 calls SUB2 at 0xB040 = [x21]. SUB2 ends with `ret` at 0xB07C and SUB1 with `ret` at 0xA35C. Neither subroutine saves x1. (a) Give PC, PC-Temp, RY and x1 at the end of each step of the first call. (b) Where does each `ret` go, and what happens to the main program?

> [!SOLUTION] Show solution
>
> 1. (a) Step 1: PC becomes 0x58FC. Step 2: RA receives 0xA300. Step 3: PC-Temp receives 0x58FC and PC 0xA300. Step 4: RY receives 0x58FC. Step 5: x1 becomes 0x58FC, and the old 0x6D24 is gone.
> 2. (b) The call at 0xA310 writes $\text{0xA310} + 4 = \text{0xA314}$ into x1 in its step 5, overwriting 0x58FC.
> 3. SUB2's `ret` reads x1 and goes to 0xA314, which is correct.
> 4. SUB1's `ret` also reads x1, which still holds 0xA314, so it goes to 0xA314 too. SUB1 runs again from there, reaches its `ret` and goes to 0xA314 once more: an endless loop. The main program never gets back to 0x58FC.
> 5. The fix: a subroutine that makes a call saves x1 on the stack first, for example with `sw x1, 12(sp)` after making room, and restores it before its own `ret`.
> 6. Two traps: the return address is 0x58FC, the address after the call (PC was incremented in step 1, and PC-Temp copies that value), and x1 changes only at the end of step 5, because the register file is written only then.

> [!ARKITEK] Practice in Arkitek
> - [The address generator, branches and calls](arkitek:topic/ms-iag) steps PC, MuxINC, MuxPC and PC-Temp through a call with its return and through a loop; its Arka branches measure from the updated PC, as the textbook does, but count the offset in words, as MIPS does (target = PC + 4 + 4 × offset).
> - [The next PC: branches and calls](arkitek:lesson/ms12-iag) is a short lesson that asks where a call keeps its return address between the jump and the register write.
> - [A branch target](arkitek:exercise/ms12-x-iag-target) gives a branch address and a word offset and asks what PC holds after step 3 if the branch is taken.

## Waiting for memory {#mfc}

So far every memory access has taken one cycle. When the word is in the cache that is realistic, but when it is not (a [cache miss](/memory-and-io-around-the-processor#hits-and-misses)), the word comes from main memory and takes several cycles. The processor must then wait, and the step tables say where.

The processor-memory interface tells the processor when an access is done with a signal called **MFC**, Memory Function Completed: the interface asserts MFC (sets it to 1) when a read has delivered its data or a write has been completed. A step that starts a memory access is marked **Wait for MFC** (WMFC). Such a step lasts until MFC arrives; then its actions complete at the next clock edge and the following step begins. Step 1 of every instruction reads memory, so it always waits for MFC. Step 4 of a load or a store waits for MFC as well. In the tables:

- step 1: $\text{IR} \leftarrow [[\text{PC}]]$, $\text{PC} \leftarrow [\text{PC}] + 4$, Wait for MFC;
- step 4 of `lw`: $\text{RY} \leftarrow [[\text{RZ}]]$, Wait for MFC;
- step 4 of `sw`: $[\text{RZ}] \leftarrow [\text{RM}]$, Wait for MFC.

In the textbook's design only the step counter is held. The interstage registers keep loading at every edge of a stretched step, which does no harm because their inputs do not change; for a load, RY's load at the edge that ends the cycle in which MFC arrives is the one that counts. Arkitek instead holds the step's clock, so no register loads during a held cycle. Both give the same result.

A load whose fetch and data access both hit takes 5 cycles. Suppose instead that its data word is missing from the cache and arrives from main memory 4 cycles after the read starts. Step 4 begins in cycle 4 and lasts through cycle 7; MFC arrives in cycle 7, and the data go into RY at the edge that ends it. Step 5 runs in cycle 8, so the load takes 8 cycles. The data access took 4 cycles where one was planned, 3 more, and $5 + 3 = 8$. A fetch that misses stretches step 1 in the same way, for any instruction. PC is still incremented once, at the edge that ends the stretched step 1.

![Two rows of clock cycles numbered 1 to 8. Top row, a load whose accesses all hit: T1 to T5 in cycles 1 to 5, with MFC at the end of cycle 1 and of cycle 4. Bottom row, a load whose data miss: T1 in cycle 1, T2 in cycle 2, T3 in cycle 3, T4 stretched over cycles 4 to 7 with the read starting in cycle 4 and MFC arriving in cycle 7, and T5 in cycle 8.](figures/mfc-timeline.svg)

*Figure 3. Wait for MFC stretches the step that accesses memory. A data miss of 4 cycles makes the load take 8 cycles.*

How the control circuitry holds a step until MFC, by stopping the step counter, belongs to [Control signals and hardwired control](/control-signals-and-hardwired-control#memory-delay).

**Worked example.** A processor uses this five-step sequence with a 2 GHz clock. Of the instructions executed, 25 percent are loads, 15 percent stores, 15 percent branches and 45 percent arithmetic or logic instructions. 96 percent of fetches take one cycle and 4 percent take 6 cycles. Data accesses of loads and stores take 3 cycles on average. How many instructions does it execute per second?

> [!SOLUTION] Show solution
>
> 1. Without waits every instruction takes 5 cycles.
> 2. Every instruction is fetched. A slow fetch takes $6 - 1 = 5$ extra cycles, and 4 percent of fetches are slow, so fetches add $0.04 \times 5 = 0.2$ cycles per instruction on average.
> 3. Only loads and stores access data, $25 + 15 = 40$ percent of instructions, and each data access takes $3 - 1 = 2$ extra cycles, so data add $0.40 \times 2 = 0.8$ cycles per instruction.
> 4. The average is
>
>    $$
>    \begin{aligned}
>    \text{CPI} &= 5 + 0.2 + 0.8 = 6,\\
>    \text{rate} &= \frac{2 \times 10^9}{6}\\
>    &\approx 333\text{ million per second}.
>    \end{aligned}
>    $$
>
> 5. Without waiting it would be $2 \times 10^9 / 5 = 400$ million per second.
> 6. Two traps: charging the data wait to every instruction (only 40 percent access data) gives 7.2 cycles, and adding all 6 cycles of a slow fetch (only 5 are extra) gives 6.04 cycles.

<ArkitekReplay input="verify/arkitek/arka-wait.json" label="Run the add, the load and the store with three wait states in Arkitek" />

Arkitek's Multi-stage lab adds the same number of wait states to every memory access. With 3 wait states every access takes 4 cycles, as the data access above did, but the fetches are slow too: the `Add` takes $5 + 3 = 8$ cycles, and the `Load` and `Store` take $5 + 3 + 3 = 11$, one stretched step 1 and one stretched step 4 each.

<Quiz id="q7" />

<Quiz id="q8" />

**Problem.** `sw x25, 12(x26)` is at 0x3E5C. Its fetch hits, so MFC arrives in the same cycle; its write takes 3 cycles, so MFC arrives in the third cycle of that step. The fetch of the next instruction misses and MFC arrives in its fourth cycle. Every other step takes one cycle. Numbering cycles from 1, give the step in each cycle until the next instruction reaches step 2, and the cycles after which PC changes.

> [!SOLUTION] Show solution
>
> 1. Cycle 1: step 1 of the store; MFC arrives at once, so at the end of cycle 1 IR is loaded and PC becomes 0x3E60.
> 2. Cycles 2 and 3: steps 2 and 3.
> 3. Cycles 4, 5 and 6: step 4. The write starts in cycle 4 and MFC arrives in cycle 6, so step 4 ends with cycle 6.
> 4. Cycle 7: step 5, with no action. The store took 7 cycles.
> 5. Cycles 8 to 11: step 1 of the next instruction, waiting for the slow fetch; MFC arrives in cycle 11, IR is loaded and PC becomes 0x3E64 at the end of cycle 11.
> 6. Cycle 12: the next instruction is in step 2.
> 7. PC changes only after cycles 1 and 11. The trap is to increment PC in every cycle of a slow fetch; the step is stretched, but its actions happen once, at the edge that ends it.

**Problem.** A five-step processor runs at 1.5 GHz with every memory access taking one cycle. The executed instructions are 22 percent loads, 8 percent stores, 18 percent branches and 52 percent arithmetic or logic instructions. (a) How many instructions and how many memory accesses per second? (b) The designers connect the ALU output directly to a new input of MuxY, so that an arithmetic or logic instruction can write its result in step 4 and finish in 4 cycles. What is the new rate, and how much faster is the processor?

> [!SOLUTION] Show solution
>
> 1. (a) Every instruction takes 5 cycles: $1.5 \times 10^9 / 5 = 300$ million instructions per second.
> 2. Every instruction is fetched once, and loads and stores make one more access: $1 + 0.22 + 0.08 = 1.30$ accesses per instruction, so $1.30 \times 300 = 390$ million accesses per second.
> 3. (b) 52 percent of instructions now take 4 cycles and 48 percent still take 5:
>
>    $$
>    \begin{aligned}
>    \text{CPI} &= 0.52 \times 4 + 0.48 \times 5\\
>    &= 2.08 + 2.40 = 4.48.
>    \end{aligned}
>    $$
>
> 4. The new rate is $1.5 \times 10^9 / 4.48 \approx 334.8$ million per second, and $5 / 4.48 \approx 1.116$, so the processor is about 11.6 percent faster.
> 5. The trap is to answer 25 percent from "5 steps become 4". Only the arithmetic and logic instructions gain a step; loads, stores and branches still take 5. The control must also write the register file in step 4 for these instructions and send the step counter back to step 1 after it, which [Control signals and hardwired control](/control-signals-and-hardwired-control#saving-a-step) works out.

> [!ARKITEK] Practice in Arkitek
> - [Wait states in fetch and memory](arkitek:topic/ms-wait) shows WMFC holding a step until MFC arrives, for a load, a store or an add with the wait states you choose.
> - [Memory that answers late](arkitek:lesson/ms12-wait) is a short lesson that predicts a load's cycles with two wait states and then runs slow memory in the Multi-stage lab.
> - [A whole program, slow memory](arkitek:exercise/ms12-x-wait-prog) asks for the clock cycles of a five-instruction program, Halt included, with two wait states.

## Every class side by side {#all-classes}

Figure 4 collects steps 3 to 5 of every table in this chapter. Steps 1 and 2 are the same for all of them. Every instruction takes five steps; after step 1 only branches, calls and returns change PC, and only instructions with a destination register write it, always in step 5.

![A table with one row per instruction and columns for steps 3, 4 and 5; a header says that steps 1 and 2 are common: fetch with PC plus 4 and OldPC, then decode and read rs1 into RA and rs2 into RB. add x7, x2, x3: RZ gets RA plus RB; RY gets RZ; x7 gets RY. addi x5, x4, −12: RZ gets RA plus the immediate; RY gets RZ; x5 gets RY. lw x4, 24(x6): RZ gets RA plus 24; RY gets the memory word at RZ; x4 gets RY. sw x8, 12(x9): RZ gets RA plus 12 and RM gets RB; the memory word at RZ gets RM; no action. beq x0, x0, LOOP: PC gets OldPC plus the offset; no action; no action. beq x3, x8, DONE: if RA equals RB, PC gets OldPC plus the offset; no action; no action. jalr x1, 0(x12): PC-Temp gets PC and PC gets RA; RY gets PC-Temp; x1 gets RY. jalr x0, 0(x1): the same, and the write to x0 is discarded. Empty cells are shaded.](figures/all-classes.svg)

*Figure 4. Steps 3 to 5 for every instruction class. Shaded cells are steps with no action.*

As a last exercise, write the step table of `jal x1, SUB` with SUB 0x200 bytes after the `jal`, which is at 0x1100. Which step loads PC, from which register, and what does x1 hold after step 5? The next chapter, [Control signals and hardwired control](/control-signals-and-hardwired-control), turns each row of these tables into the enable and select signals that make the hardware carry it out, and [Design study: adding a new instruction](/design-a-new-instruction) writes a table for an instruction the processor does not yet have.

## Sources {#sources}

- The five-step sequences, the field positions of the textbook's formats, the call and return through LINK, and the MFC handshake are from C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, 2012, Sections 5.4 to 5.6.
- RISC-V formats, offsets measured from the branch's address, `jalr`, `lui` and the sign extension of every immediate are from The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA, RISC-V International.
- OldPC in a multicycle RISC-V processor is from S. Harris and D. Harris, Digital Design and Computer Architecture, RISC-V Edition, Morgan Kaufmann, 2021, Chapter 7.
- MIPS branch offsets in words from the updated PC, `jal` writing `$31`, and the zero extension of logical immediates are from the MIPS32 Architecture for Programmers, Volume II, MIPS Technologies.
