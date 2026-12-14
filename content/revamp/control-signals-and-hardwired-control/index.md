---
title: "Control Signals and Hardwired Control"
slug: "control-signals-and-hardwired-control"
date: "2026-12-13"
updated: "2026-12-13"
description: "The enables and selects that make each step of a RISC-V instruction happen on the five-step processor, their values step by step, the logic expressions behind them, and the hardwired control unit that produces them from a step counter, an instruction decoder and MFC."
tags: ["computer-architecture", "control-unit", "hardwired-control", "risc-v", "datapath", "control-signals"]
series: "coa"
series_order: 13
teaches: ["enables-and-selects", "per-step-control-signals", "signal-logic-expressions", "step-counter-and-decoder", "hardwired-control-unit", "memory-delay-handling", "pc-enable-logic"]
mentions: ["mips-regdst", "microprogrammed-control", "end-signal", "single-bus-organization", "cpi", "interrupts", "risc-v-opcode-field"]
prerequisites: ["instruction-execution-and-the-datapath", "fetch-and-execution-steps"]
merged_from: []
---

[Fetch and execution steps](/fetch-and-execution-steps) wrote down what happens in each of the five steps of every instruction: which register receives which value. Those transfers do not happen by themselves. In every clock cycle the control unit drives a set of wires, the **control signals**, which decide which registers load, which input each multiplexer passes on, and whether memory reads or writes. This chapter names those signals for the five-step processor, works out their values step by step for RISC-V's `add`, `lw`, `sw`, `beq` and `jalr`, turns the tables into logic expressions, and builds the circuit that produces them, a **hardwired control unit**. The last part deals with memory that answers late, where the control unit has to wait.

Keep one question in mind while reading. In `add x5, x6, x7`, the sum reaches RZ at the end of step 3. Why exactly step 3?

**Prerequisites:** [The five-stage datapath](/instruction-execution-and-the-datapath) for the registers and multiplexers, and [Fetch and execution steps](/fetch-and-execution-steps) for the register transfers of each step and for MFC.

## Enables and selects {#enables-selects}

Control signals come in two kinds.

An **enable** decides whether a register loads its input at the next clock edge. The interstage registers RA, RB, RZ, RM and RY, and PC-Temp, have no enable. They load at every edge, because in every cycle their data must move on to the next stage. PC, IR and the register file must change only in the right step, so each has its own enable: PC_enable for PC, IR_enable for IR, and RF_write for the register file. With IR_enable = 0, IR keeps the instruction it holds. If IR loaded at every edge, the data word that a load reads from memory in step 4 would arrive on the same wires and replace the instruction while it is still being executed.

A **select** chooses which input of a multiplexer reaches its output. MuxB's select is called B_select. With B_select = 0, the value in RB reaches the ALU's second input InB; with B_select = 1, the immediate value from the instruction does. A multiplexer with two inputs needs one select bit, and one with three or four inputs needs two.

Besides enables and selects, memory takes two commands, MEM_read and MEM_write, and the ALU takes an operation code, ALU_op.

This answers the opening question. RZ has no enable, so it loads the ALU's output at every edge. The operands reach RA and RB at the edge that ends step 2, so the ALU first sees them during step 3, and the edge that ends step 3 is the first at which RZ captures their sum. No signal says "load RZ now": the timing comes from where RZ sits in the chain of stages.

<Quiz id="q1" />

## The signals of the datapath {#datapath-signals}

Figure 1 shows the datapath with its control signals in orange.

![The datapath of the five-step processor with its control signals in orange: RF_write on the register file, B_select on MuxB, ALU_op into the ALU and condition signals out of it, and Y_select on MuxY. The register file takes its addresses from IR; RA and RB feed the ALU, RB through MuxB; the ALU result goes to RZ and RB is copied to RM; MuxY chooses RZ, memory data or PC-Temp for RY, which returns to input C.](figures/datapath-signals.svg)

*Figure 1. The datapath and its control signals. Registers without an orange input have no enable.*

- **Register addresses.** Address A and Address B of the register file are wired to the rs1 field (bits 19–15) and the rs2 field (bits 24–20) of IR, so two registers are read in every cycle and reading needs no signal. Address C is wired to rd, bits 11–7.
- **RF_write.** The register named by rd is written only when RF_write is 1.
- **B_select.** It controls MuxB: 0 for RB, 1 for the immediate value.
- **ALU_op.** With $k$ bits it can name up to $2^k$ operations, such as add, subtract, AND, OR and XOR. The ALU, or a comparator beside it, also sends **condition signals** back to the control unit, for example whether the values in RA and RB are equal. Branches need them.
- **Y_select.** MuxY has three inputs: 0 is RZ, 1 is the data read from memory, and 2 is the return address held in PC-Temp. Three inputs need a 2-bit select.

Hamacher's processor, which this machine follows, needs one more select. Its instruction formats place the destination register in bits 26–22 in some instructions and in bits 21–17 in others, and its call instruction writes a fixed register called LINK. A multiplexer, **MuxC**, therefore sits in front of Address C with three inputs, steered by a 2-bit **C_select**. MIPS has the same problem: rt (bits 20–16) is the destination of I-format instructions, rd (bits 15–11) of R-format ones, and `jal` writes register 31. MIPS calls this select RegDst, as [the MIPS single-cycle datapath](/mips-single-cycle-datapath#fetch-r-type) shows. RISC-V keeps rd in bits 11–7 in every format that writes a register, and its calls name their link register in rd as well, so Address C is wired directly and C_select disappears.

## Memory, IR and the address generator {#fetch-signals}

Figure 2 shows the rest of the hardware and its control signals.

![The memory interface, IR and the address generator with their control signals in orange. MuxMA, steered by MA_select, chooses PC or RZ as the address; the processor-memory interface takes MEM_read and MEM_write and returns MFC; IR loads under IR_enable; the immediate block, steered by Extend, feeds MuxB and MuxINC. MuxINC chooses 4 or the offset under INC_select, an adder adds it to PC, MuxPC chooses the adder or RA under PC_select, and PC loads under PC_enable. PC-Temp keeps the previous PC.](figures/fetch-signals.svg)

*Figure 2. The memory interface, IR and the instruction address generator with their control signals.*

- **MA_select** steers MuxMA. With MA_select = 1 the address is PC, as a fetch needs; with MA_select = 0 it is RZ, as the data access of a load or store needs.
- **MEM_read** and **MEM_write** start a memory operation. When memory finishes, the processor-memory interface raises **MFC**, memory function completed. MFC travels the other way, from the interface into the control unit.
- **IR_enable** loads IR. The instruction word is on the data lines only once MFC has arrived, so in the fetch step IR_enable must be 1 exactly when MFC is 1.
- **Extend** tells the immediate block what to produce. In Hamacher's machine it is 2 bits wide for three cases: a 16-bit value sign-extended, a 16-bit value zero-extended, and the 26-bit value of a call. RISC-V always sign-extends but has five layouts (I, S, B, U and J). The immediate block of [the five-stage datapath](/instruction-execution-and-the-datapath) picks the layout from the opcode bits itself, so it needs no line from the control unit.
- **INC_select** steers MuxINC: 0 adds the constant 4 to PC, 1 adds the branch offset.
- **PC_select** steers MuxPC: 1 takes the adder's output, 0 takes RA, which a jump through a register needs.
- **PC_enable** loads PC. PC-Temp has no enable; it copies PC at every edge, so it always holds the value PC had one cycle earlier.

**Problem.** How many control lines run from the control unit to the hardware of Figures 1 and 2 in Hamacher's processor, which has MuxC and a 2-bit Extend? Assume the ALU performs 16 operations, and do not count register addresses or the clock.

> [!SOLUTION] Show solution
>
> 1. Datapath and IR: RF_write 1, C_select 2, B_select 1, Y_select 2, Extend 2 and IR_enable 1, which is 9 lines.
> 2. Memory and PC: MA_select, MEM_read, MEM_write, INC_select, PC_select and PC_enable, one line each, which is 6 lines.
> 3. ALU_op needs $k$ bits with $2^k = 16$, so $k = 4$.
> 4. In all, $9 + 6 + 4 = 19$ control lines.
> 5. MFC is not counted: it runs into the control unit from the memory interface. The register addresses come straight from IR and need no control line.

The RISC-V version of the machine drops C_select and Extend, so with the same ALU it needs $19 - 2 - 2 = 15$ lines. Ten operations cover RV32I's arithmetic, logic, shift and set-less-than instructions, and those still need 4 bits.

<Quiz id="q2" />

## Reading a control table {#reading-tables}

For each instruction one table lists, step by step, the signals that change with the step. Its rows are named T1 to T5: Tk means step k, and the names come from the step counter met [later in the chapter](#control-unit). The entries mean the following.

- **1**: the signal is on in this step.
- **0**: the signal is off and must stay off. With IR_enable = 0, IR keeps the instruction it has.
- **WMFC**, wait for MFC, is a signal of its own. It is 1 in every step that reads or writes memory, and while it is 1 the control unit does not let the step end until MFC arrives. WMFC never reaches the datapath; it stays inside the control unit and holds the step counter, as the section on [waiting for memory](#memory-delay) explains.
- **–** means don't care: the value makes no difference, because nothing uses that path in this step. In T2 no memory access happens, so MA_select may be 0 or 1.
- **cond** means the signal is 1 only when the branch condition is true, as the comparator reports it.

Signals that depend only on the instruction are listed once beside the table. For `lw x9, 20(x8)` they are B_select = 1 (the offset 20 is an immediate), ALU_op = Add and Y_select = 1 (the result comes from memory). The step-dependent signals are:

| Signal | T1 | T2 | T3 | T4 | T5 |
|---|---|---|---|---|---|
| MA_select | 1 | – | – | 0 | – |
| MEM_read | 1 | 0 | 0 | 1 | 0 |
| MEM_write | 0 | 0 | 0 | 0 | 0 |
| IR_enable | 1 | 0 | 0 | 0 | 0 |
| WMFC | 1 | 0 | 0 | 1 | 0 |
| INC_select | 0 | – | – | – | – |
| PC_select | 1 | – | – | – | – |
| PC_enable | 1 | 0 | 0 | 0 | 0 |
| RF_write | 0 | 0 | 0 | 0 | 1 |

Read it column by column.

- **T1** is the fetch, the same for every instruction. MA_select = 1 makes PC the address, MEM_read starts the read, WMFC waits for the word, and IR_enable loads it. INC_select = 0, PC_select = 1 and PC_enable = 1 add 4 to PC.
- **T2** sets nothing. RA and RB load by themselves, and RA receives the contents of x8.
- **T3** sets nothing either. The ALU adds 20 to the contents of x8, and RZ captures the effective address.
- **T4** is the second memory access. MA_select = 0 takes the address from RZ, MEM_read and WMFC read and wait, and the data pass through MuxY's input 1 into RY.
- **T5** sets RF_write, and RY's value is written into x9.

In their memory signals the two memory steps, T1 and T4, differ only in MA_select; T1 also loads IR and adds 4 to PC.

## Signals for each instruction {#per-instruction}

T1 is always the fetch and T2 never sets a signal, so the table below shows only steps 3 to 5: the signals that are 1, and any select that must be 0.

| Instruction | T3 | T4 | T5 |
|---|---|---|---|
| `add x5, x6, x7` | none | none | RF_write |
| `lw x9, 20(x8)` | none | MA_select = 0, MEM_read, WMFC | RF_write |
| `sw x9, 24(x8)` | none | MA_select = 0, MEM_write, WMFC | none |
| `beq x6, x7, found` | INC_select, PC_select, PC_enable = cond | none | none |
| `jalr x1, 0(x12)` | PC_select = 0, PC_enable | none | RF_write |
| `jal x1, f` | INC_select, PC_select, PC_enable | none | RF_write |

**The add.** Its instruction-only signals are B_select = 0 (the second operand comes from RB), ALU_op = Add and Y_select = 0 (RY takes RZ). In Hamacher's machine C_select = 1 as well, because the destination of a three-register instruction is in bits 21–17 there. Steps 2, 3 and 4 need no enable at all, because the interstage registers carry the data forward on their own: RA and RB receive x6 and x7, RZ receives the sum, and RY receives RZ's value. Only T5 sets RF_write.

**The store.** B_select = 1, ALU_op = Add, and Y_select does not matter because a store writes no register. In T2, RA receives x8 and RB receives x9. In T3, RZ receives the address, and RM, which also loads at every edge, receives the value to store. In T4, MA_select = 0, MEM_write = 1 and WMFC = 1 write RM's value at RZ's address. T5 has RF_write = 0. Copying the load's table out of habit and leaving RF_write = 1 in T5 would write whatever RY holds, the address if MuxY passes RZ, into the register named by bits 11–7. In a store those bits are the low five bits of the offset, so this store would overwrite x24.

**The branch.** B_select = 0 and ALU_op = compare, since the comparator looks at RA and RB. The work happens in T3: INC_select = 1 makes the adder add the offset, PC_select = 1 takes the adder's output, and PC_enable equals cond, so PC loads only if x6 and x7 are equal. Otherwise PC keeps the value it got in T1, the address of the next instruction. A RISC-V offset counts from the branch's own address, while PC already holds that address plus 4. The step tables of [Fetch and execution steps](/fetch-and-execution-steps#branch-steps) therefore add the offset to OldPC, the copy of the branch's address made in T1; Figure 2 draws the equivalent design that adds the offset minus 4 to PC. The control signals are the same either way, provided the adder's choice between PC and OldPC follows INC_select.

**The call through a register.** `jalr x1, 0(x12)` jumps to the address in x12 and saves the return address in x1; with an offset of 0 the target is simply RA's value. Y_select = 2. In T3, PC_select = 0 and PC_enable = 1 load RA's value into PC, and at the same edge PC-Temp captures the old PC, the address after the `jalr`. In T4, MuxY's input 2 moves it into RY, and in T5 RF_write writes it into x1. If x12 holds 0x800 and the `jalr` sits at 0x100, PC becomes 0x800 and x1 becomes 0x104.

**Returns and `jal`.** RISC-V's return, `ret`, is `jalr x0, 0(x1)`, so it has exactly the same table. Its T5 writes x0, and the register file ignores every write to x0. A RISC-V control unit therefore needs no separate return line, while Hamacher's Return instruction has RF_write = 0 in T5. `jal x1, f` is PC-relative: in T3 it uses the adder like a taken branch, unconditionally, and in T4 and T5 it saves the return address like `jalr`.

<Quiz id="q3" />

> [!ARKITEK] Practice in Arkitek
> These run on Arkitek's Arka machines, whose instruction names differ from RISC-V.
> - [Signals from a step table](arkitek:topic/cu-table) lights the cells that are on in each step of an instruction.
> - [T3 of a store](arkitek:exercise/ms12-x-ctl-store-t3) asks which control lines are on in a store's third step.
> - [T5 of a call](arkitek:exercise/ms12-x-ctl-call-t5) asks the same for the last step of a call.
> - [T3 of a branch taken](arkitek:exercise/ms12-x-ctl-br) asks the same for a taken branch.

## From tables to logic expressions {#expressions}

The tables show that the signals fall into two groups.

**Signals that depend only on the instruction.** B_select, ALU_op and Y_select, and in Hamacher's machine also C_select and Extend. The ALU is used only in step 3, so MuxB's choice matters only then; holding B_select at the same value for all five steps keeps the circuit simple, because it then needs no step input at all. The textbook writes this as B_select = Immediate.

**Signals that depend on the instruction and the step.** MA_select, MEM_read, MEM_write, IR_enable, WMFC, INC_select, PC_select, PC_enable and RF_write. MA_select, for example, is 1 in T1 and 0 in T4 of a load or store, so it must change from step to step.

Each signal can be written as a logic expression. A dot means AND and a plus means OR. T1 to T5 are the step lines. ALU, ALUI, Load, Store, Branch, JAL and JALR are the RISC-V **instruction groups**: register-register arithmetic, register-immediate arithmetic, loads, stores, conditional branches, `jal` and `jalr`. Each name is a line that is 1 when IR holds an instruction of that group. Reading the tables row by row gives

$$
\begin{aligned}
\text{MA\_select} &= T_1\\
\text{MEM\_read} &= T_1 + T_4 \cdot \text{Load}\\
\text{MEM\_write} &= T_4 \cdot \text{Store}\\
\text{WMFC} &= T_1 + T_4 \cdot (\text{Load} + \text{Store})\\
\text{IR\_enable} &= T_1 \cdot \text{MFC}\\
\text{RF\_write} &= T_5 \cdot (\text{ALU} + \text{ALUI} + \text{Load}\\
&\qquad + \text{JAL} + \text{JALR})\\
\text{B\_select} &= \text{ALUI} + \text{Load} + \text{Store}
\end{aligned}
$$

The textbook writes out only RF_write and B_select, with RF_write = T5 · (ALU + Load + Call) for its own instruction set, whose ALU group includes the immediate forms; the other expressions come from the tables in the same way. Signals for the program counter come in [their own section](#pc-enable).

The function below is the whole generator for the step-dependent signals, one line per expression.

```c id="gen-core"
/* The control signal generator: one AND-OR expression per signal. */
static void gen(int g, int T, int mfc, int cond, int s[9])
{
    int T1 = T == 1, T3 = T == 3, T4 = T == 4, T5 = T == 5;
    int ld = g == LOAD, st = g == STORE, br = g == BRANCH;
    int jal = g == JAL, jalr = g == JALR, alu = g == ALU || g == ALUI;
    int BR = (br && cond) || jal || jalr;

    s[0] = T1;                                  /* MA_select  */
    s[1] = T1 || (T4 && ld);                    /* MEM_read   */
    s[2] = T4 && st;                            /* MEM_write  */
    s[3] = T1 || (T4 && (ld || st));            /* WMFC       */
    s[4] = T1 && mfc;                           /* IR_enable  */
    s[5] = T3 && (br || jal);                   /* INC_select */
    s[6] = !(T3 && jalr);                       /* PC_select  */
    s[7] = (T1 && mfc) || (T3 && BR);           /* PC_enable  */
    s[8] = T5 && (alu || ld || jal || jalr);    /* RF_write   */
}
```

<details><summary>Full program</summary>

```c title="signals.c"
#include <stdio.h>

enum { ALU, ALUI, LOAD, STORE, BRANCH, JAL, JALR };

/* The control signal generator: one AND-OR expression per signal. */
static void gen(int g, int T, int mfc, int cond, int s[9])
{
    int T1 = T == 1, T3 = T == 3, T4 = T == 4, T5 = T == 5;
    int ld = g == LOAD, st = g == STORE, br = g == BRANCH;
    int jal = g == JAL, jalr = g == JALR, alu = g == ALU || g == ALUI;
    int BR = (br && cond) || jal || jalr;

    s[0] = T1;                                  /* MA_select  */
    s[1] = T1 || (T4 && ld);                    /* MEM_read   */
    s[2] = T4 && st;                            /* MEM_write  */
    s[3] = T1 || (T4 && (ld || st));            /* WMFC       */
    s[4] = T1 && mfc;                           /* IR_enable  */
    s[5] = T3 && (br || jal);                   /* INC_select */
    s[6] = !(T3 && jalr);                       /* PC_select  */
    s[7] = (T1 && mfc) || (T3 && BR);           /* PC_enable  */
    s[8] = T5 && (alu || ld || jal || jalr);    /* RF_write   */
}

int main(void)
{
    static const char *name[] = {"MA_select", "MEM_read", "MEM_write",
        "WMFC", "IR_enable", "INC_select", "PC_select", "PC_enable",
        "RF_write"};
    static const int g[] = {ALU, LOAD, STORE, BRANCH, BRANCH, JALR};
    static const int cond[] = {0, 0, 0, 1, 0, 0};

    printf("%-11s%-6s%-6s%-6s%-6s%-6s%s\n", "signal",
           "add", "lw", "sw", "beq1", "beq0", "jalr");
    for (int k = 0; k < 9; k++) {
        printf("%-11s", name[k]);
        for (int i = 0; i < 6; i++) {
            char on[6] = "";
            int n = 0, s[9];
            for (int T = 1; T <= 5; T++) {
                gen(g[i], T, 1, cond[i], s);
                if (s[k])
                    on[n++] = (char)('0' + T);
            }
            printf(i < 5 ? "%-6s" : "%s\n", n ? on : "-");
        }
    }
    return 0;
}
```

</details>

The program evaluates the generator for every step of six cases, with MFC = 1 (memory answers at once), and prints the steps in which each signal is 1. The columns beq1 and beq0 are the branch with its condition true and false.

```text id="signals-output"
signal     add   lw    sw    beq1  beq0  jalr
MA_select  1     1     1     1     1     1
MEM_read   1     14    1     1     1     1
MEM_write  -     -     4     -     -     -
WMFC       1     14    14    1     1     1
IR_enable  1     1     1     1     1     1
INC_select -     -     -     3     3     -
PC_select  12345 12345 12345 12345 12345 1245
PC_enable  1     1     1     13    1     13
RF_write   5     5     -     -     -     5
```

Every entry agrees with the tables. Two rows show something the tables hid. PC_select is 1 almost everywhere, because the expression makes it 0 only where it must be 0; elsewhere it is a don't-care, which the circuit is free to fill with 1. And INC_select is 1 in T3 of the untaken branch too, which does no harm because PC_enable is 0 there.

Arkitek's five-stage machine runs Arka, its textbook-style instruction set, with a control unit built from the same kind of table. Its equation for MEM_read has three terms: T1, and one T4 term for each of Arka's two load instructions, a word load and a byte load. Its whole control unit comes to 172 logic gates, three levels deep.

<ArkitekReplay input="verify/arkitek/memread-load.json" label="Evaluate MEM_read step by step in Arkitek" />

**Problem.** In the RISC-V version, which MuxY input does each instruction group need? Write the two bits of Y_select, Y1 (high) and Y0 (low), as the shortest expressions in the group lines. Then take MIPS, where MuxC has input 0 for rt (bits 20–16), input 1 for rd (bits 15–11) and input 2 for register 31: write C1 and C0 for the groups R-format arithmetic, I-format arithmetic, Load, Store, Branch and JAL. Finally, a designer sets C_select = 1 for every arithmetic instruction. What does `addi $9, $24, 0x0C40` do?

> [!SOLUTION] Show solution
>
> 1. ALU and ALUI take their result from RZ, so they need MuxY input 0. Load needs input 1, the memory data. JAL and JALR need input 2, the return address.
> 2. Store and Branch never write a register (RF_write is 0 in all their steps), so their Y_select is a don't-care.
> 3. In binary the inputs are 00, 01 and 10. Y1 must be 1 for JAL and JALR and 0 for ALU, ALUI and Load; the don't-cares can be 0. The decoder line JAL is 1 only for `jal`, and JALR only for `jalr`, so Y1 = JAL + JALR. Y0 is 1 only for loads, so Y0 = Load.
> 4. MIPS: R-format arithmetic needs input 1, I-format arithmetic and Load need input 0, and JAL needs input 2. Store and Branch are don't-cares. So C1 = JAL and C0 = R. Like B_select, these depend only on the instruction.
> 5. `addi` is I-format, with its 16-bit immediate in bits 15–0. With C_select = 1, Address C comes from bits 15–11, which here are the top five bits of the immediate. 0x0C40 is 0000 1100 0100 0000 in binary, whose top five bits are 00001.
> 6. The contents of register 24 plus 3136 are therefore written into register 1, and register 9 does not change. The trap is to treat every arithmetic instruction alike: only the R format keeps its destination in bits 15–11.

**Problem.** Two instructions arrive with their tables but no names. T1 and T2 are the usual fetch and decode in both.

- **X**: in T3 and T4 every step-dependent signal is 0; in T5, RF_write = 1. The instruction-only signals are B_select = 1, ALU_op = Or and Y_select = 0.
- **Y**: in T3, PC_select = 0 and PC_enable = 1; T4 sets nothing; in T5, RF_write = 1. Y_select = 2, and B_select and ALU_op are don't-cares.

What kind of instruction is X, and which instruction is Y?

> [!SOLUTION] Show solution
>
> 1. X touches neither memory (MEM_read, MEM_write and WMFC are 0 in T4) nor PC (PC_enable is 0 in T3). It writes a register in T5 with RZ's value, since Y_select = 0.
> 2. B_select = 1 makes the second operand an immediate, and ALU_op = Or. So X is a logical instruction with an immediate operand, `ori rd, rs1, imm`.
> 3. Y loads PC from RA in T3, since PC_select = 0 selects MuxPC's input 0, and in T5 it writes the return address from MuxY's input 2. That is `jalr`, a call through a register. `ret`, which is `jalr x0, 0(x1)`, has the same table.
> 4. Two traps. X is not `addi`, whose ALU_op would be Add. And Y is not `jal`: `jal` reaches its target through the adder, with INC_select = 1 and PC_select = 1 in T3.

<Quiz id="q4" />

## The hardwired control unit {#control-unit}

Figure 3 shows the circuit that computes the expressions.

![Top: IR's opcode feeds the instruction decoder, which turns on one group line such as ALU or Load. The step counter, driven by the clock and gated by Counter_enable, turns on one of T1 to T5. The control signal generator, built from AND and OR gates, takes the group lines, the step lines, the condition signals, MFC and an interrupt request and produces the control signals. Bottom: RF_write as gates, an OR of ALU, ALUI, Load, JAL and JALR followed by an AND with T5.](figures/control-unit.svg)

*Figure 3. The hardwired control unit (top) and one control signal built from logic gates (bottom).*

- **The instruction decoder** reads the opcode bits of IR and turns on exactly one output line, the one for the group of the instruction in IR. In RISC-V the 7-bit opcode, bits 6–0, names the group directly: 0110011 for ALU, 0010011 for ALUI, 0000011 for Load, 0100011 for Store, 1100011 for Branch, 1101111 for JAL and 1100111 for JALR. The funct3 and funct7 fields then choose ALU_op and the branch condition.
- **The step counter** advances by one at each clock edge while its input Counter_enable is 1, and turns on one of its outputs T1 to T5. Exactly one T line is 1 at any time. Every instruction here takes five steps, so it is a modulo-5 counter: after T5 it returns to T1.
- **The control signal generator** is a combinational circuit. It takes the decoder's lines and the step lines and produces every control signal. Two more kinds of input reach it: the condition signals from the comparator, and external inputs such as an interrupt request.

So the control signals depend on four things: the step, the instruction in IR, the condition signals and the external inputs.

Freeze one moment. The counter is at T4 and IR holds `lw x9, 20(x8)`, so the lines T4 and Load are 1 and all other step and group lines are 0. Then MA_select = T1 = 0, so the address comes from RZ. MEM_read = T1 + T4 · Load = 0 + 1 = 1, and WMFC = 1 as well, since a load waits for its data in T4. RF_write = 0, because T5 is 0 and an AND with 0 gives 0, and PC_enable and IR_enable are 0. Each signal is a small AND-OR circuit on these few lines, as the bottom of Figure 3 shows for RF_write: an OR of five group lines and an AND with T5.

In the replay below, Arkitek assembles the example instructions; the `add` is an R-format word with opcode 0110011, the `lw` an I-format word with 0000011, the `sw` an S-format word with 0100011, the `beq` a B-format word with 1100011, and both the call and the return are `jalr` words with 1100111.

<ArkitekReplay input="verify/arkitek/decoder-lines.json" label="Encode the example instructions in Arkitek" />

Nothing in this control unit is a program. There is no memory of control words, only logic gates whose wiring encodes the tables, which is why it is called hardwired. A signal passes through about three levels of logic, an inverter, an AND and an OR, so the control unit is fast. [The price is rigidity](/datapath-and-control#hardwired-vs-microprogrammed). Changing what an instruction does means changing the circuit, and the amount of logic grows with the number of instructions and steps. RISC processors, with few instruction groups and the same five steps for all of them, suit this style well. The alternative, a control unit that reads its signals out of a small memory, is microprogrammed control, the subject of [bus datapaths and microprogrammed control](/datapath-and-control#microprogrammed).

> [!DEEPER] Going deeper: instructions of different lengths and the End signal
>
> A modulo-5 counter works because every instruction here takes exactly five steps. Processors whose instructions take different numbers of steps reset the counter with one more signal, **End**, which is 1 in the last step of each instruction and sends the counter back to T1 at the next edge. Arkitek's five-stage machine is built this way. End is an expression like any other.
>
> The one-bus processor of [bus datapaths and microprogrammed control](/datapath-and-control#one-bus) shows why it is needed. There, adding two registers takes six steps and loads the ALU's result register Z in steps 1 and 5, while an unconditional branch takes five steps and loads Z in steps 1 and 4. The expressions for those two instructions are
>
> $$
> \begin{aligned}
> Z_{in} &= T_1 + T_5 \cdot \text{ADD} + T_4 \cdot \text{BR} + \cdots\\
> \text{End} &= T_6 \cdot \text{ADD} + T_5 \cdot \text{BR} + \cdots
> \end{aligned}
> $$
>
> The terms $T_6 \cdot \text{ADD}$ for $Z_{in}$ and $T_7 \cdot \text{ADD}$ for End, which often appear in textbooks, belong to a longer add whose operand comes from memory, `Add (R3), R1`, which needs seven steps. A conditional branch can even end at different steps depending on its condition: for a branch on negative, BRN, that skips its last step when the N flag is 0, the term is $(T_5 \cdot N + T_4 \cdot \overline{N}) \cdot \text{BRN}$.

## PC_enable and branches {#pc-enable}

PC must load in two situations: at the end of the fetch, when the instruction word has arrived, and in T3 of an instruction that changes the flow of control. Call the instructions that do so in this cycle BR. A conditional branch belongs to BR only when its condition is true, which is why the condition signals feed the generator. The textbook gives PC_enable = T1 · MFC + T3 · BR, and for the RISC-V groups

$$
\begin{aligned}
\text{BR} &= \text{Branch} \cdot \text{cond}\\
&\qquad + \text{JAL} + \text{JALR}\\
\text{PC\_enable} &= T_1 \cdot \text{MFC} + T_3 \cdot \text{BR}\\
\text{INC\_select} &= T_3 \cdot (\text{Branch} + \text{JAL})\\
\text{PC\_select} &= \overline{T_3 \cdot \text{JALR}}
\end{aligned}
$$

INC_select is 1 only where an offset must be added. The bar over PC_select's expression means NOT: PC_select is 0, choosing RA, only in T3 of a `jalr`.

Check the untaken branch. In `beq x6, x7, found` with 9 in x6 and 8 in x7, cond is 0 in T3, so BR = 0 and PC_enable = 0. INC_select is 1 and the adder computes the target, but PC does not load it, and the next fetch uses the PC + 4 from T1.

A second example with a backward branch: `blt x20, x13, loop` sits at 0x6B38, and `loop` is at 0x6AF0, so the offset is −72. With 5 in x20 and 12 in x13, 5 < 12 and the branch is taken. PC becomes 0x6B3C in T1, stays there in T2, and becomes 0x6AF0 in T3. With 15 in x20 the condition fails and PC stays at 0x6B3C. In T3 both cases have INC_select = 1 and PC_select = 1; only PC_enable differs. In Hamacher's processor and in MIPS the offset counts from the updated PC, so the same branch with offset −72 would sit 4 bytes earlier, at 0x6B34.

A tempting simplification is PC_enable = T1 · MFC + T3 · Branch. It loads the target in T3 of every branch, so every conditional branch would be taken, whatever its condition.

<Quiz id="q5" />

## Waiting for memory {#memory-delay}

So far every memory access finished in one cycle. A cache miss can make it take several, and then a step that reads or writes memory must last until MFC arrives. The step counter provides the wait. Its enable is

$$
\text{Counter\_enable} = \overline{\text{WMFC}} + \text{MFC}.
$$

In a step without memory access WMFC is 0, so $\overline{\text{WMFC}}$ is 1 and the counter advances at every edge. In a step with WMFC = 1, the counter advances only in the cycle in which MFC is 1. While it waits, the counter stays at the same T line, so every signal of that step stays as it is, and the read or write continues undisturbed.

Take `lw x9, 20(x8)` at address 0x2000 again. Its fetch misses in the cache and takes four cycles, while its data read in T4 hits and takes one. Figure 4 shows the signals cycle by cycle.

![Waveforms over eight clock cycles for the load at 0x2000. T1 lasts cycles 1 to 4 and T2, T3, T4 and T5 one cycle each. MEM_read and WMFC are 1 in cycles 1 to 4 and 7. MFC is 1 in cycles 4 and 7. Counter_enable is 0 in cycles 1 to 3 and 1 afterwards. PC_enable and IR_enable are 1 only in cycle 4. PC holds 0x2000 in cycles 1 to 4 and 0x2004 from cycle 5.](figures/wait-waveform.svg)

*Figure 4. A load whose fetch takes four cycles. The shaded cycles are the ones in which the step counter is held.*

- MEM_read and WMFC are 1 in the four cycles of T1 and in T4, the cycles in which memory is busy and the step must wait.
- MFC comes in cycle 4, when the instruction word arrives, and in cycle 7, because the data read hits.
- Counter_enable is 0 in cycles 1 to 3, so the counter stays at T1, and 1 from cycle 4 on.
- PC_enable and IR_enable are 1 only in cycle 4, the cycle in which MFC arrives.

This is why both carry the factor MFC. Suppose a designer writes PC_enable = T1. Then PC loads in each of the four cycles of T1 and passes through 0x2004, 0x2008 and 0x200C to 0x2010, 12 bytes too far, so three instructions are skipped. Worse, MA_select = 1 in T1, so the address sent to memory changes in the middle of the read. With PC_enable = T1 · MFC, PC loads once, in the cycle in which the word arrives.

The program below adds a step counter to the generator: it runs an instruction cycle by cycle, with the latency of each memory access given in a table, and lets the counter advance only when Counter_enable is 1.

```c id="counter-core"
/* One instruction, cycle by cycle; the step counter moves on when
   Counter_enable = !WMFC + MFC is 1. */
static int run(int g, int show)
{
    int T = 1, waited = 0, start = cyc;
    while (T <= 5) {
        int wmfc = T == 1 || (T == 4 && (g == LOAD || g == STORE));
        int mfc = wmfc && waited + 1 >= lat[nacc];
        int cen = !wmfc || mfc;                  /* Counter_enable */
        int pce = T == 1 && (mfc || wrong);      /* PC_enable      */
        cyc++;
        if (pce)
            pc += 4;
        if (show)
            printf("%3d   T%d   %d    %d    %d    %d   %X\n",
                   cyc, T, wmfc, mfc, cen, pce, pc);
        waited = mfc ? 0 : waited + wmfc;      /* cycles waited so far */
        nacc += mfc;                           /* next access          */
        if (cen)
            T++;
    }
    return cyc - start;
}
```

<details><summary>Full program</summary>

```c title="counter.c"
#include <stdio.h>

enum { ALU, LOAD, STORE };
static int lat[16], nacc, cyc, wrong;  /* lat[k]: cycles of access k */
static unsigned pc;

/* One instruction, cycle by cycle; the step counter moves on when
   Counter_enable = !WMFC + MFC is 1. */
static int run(int g, int show)
{
    int T = 1, waited = 0, start = cyc;
    while (T <= 5) {
        int wmfc = T == 1 || (T == 4 && (g == LOAD || g == STORE));
        int mfc = wmfc && waited + 1 >= lat[nacc];
        int cen = !wmfc || mfc;                  /* Counter_enable */
        int pce = T == 1 && (mfc || wrong);      /* PC_enable      */
        cyc++;
        if (pce)
            pc += 4;
        if (show)
            printf("%3d   T%d   %d    %d    %d    %d   %X\n",
                   cyc, T, wmfc, mfc, cen, pce, pc);
        waited = mfc ? 0 : waited + wmfc;      /* cycles waited so far */
        nacc += mfc;                           /* next access          */
        if (cen)
            T++;
    }
    return cyc - start;
}

int main(void)
{
    pc = 0x2000;
    lat[0] = 4;                   /* the fetch takes 4 cycles */
    printf("cyc step WMFC MFC  CE  PCen PC after\n");
    run(LOAD, 1);

    pc = 0x2000; nacc = 0; cyc = 0; wrong = 1;
    run(LOAD, 0);
    printf("with PC_enable = T1: PC = %X\n", pc);

    pc = 0x300; nacc = 0; cyc = 0; wrong = 0;
    lat[0] = 1; lat[1] = 5; lat[2] = 5;   /* lw data, add fetch miss */
    int a = run(LOAD, 0), b = run(ALU, 0), c = run(STORE, 0);
    printf("lw %d + add %d + sw %d = %d cycles, PC = %X\n",
           a, b, c, cyc, pc);
    return 0;
}
```

</details>

The first eight lines are Figure 4 in numbers, with CE for Counter_enable and PC shown after each cycle; the next line is the faulty design, and the last line is the problem that follows.

```text id="counter-output"
cyc step WMFC MFC  CE  PCen PC after
  1   T1   1    0    0    0   2000
  2   T1   1    0    0    0   2000
  3   T1   1    0    0    0   2000
  4   T1   1    1    1    1   2004
  5   T2   0    0    1    0   2004
  6   T3   0    0    1    0   2004
  7   T4   1    1    1    0   2004
  8   T5   0    0    1    0   2004
with PC_enable = T1: PC = 2010
lw 9 + add 9 + sw 5 = 23 cycles, PC = 30C
```

**Problem.** A memory access that hits takes one cycle; on a miss, MFC arrives in the fifth cycle of the step. Three instructions run from 0x300: `lw x9, 20(x8)`, whose data read misses; `add x5, x9, x6`, whose fetch misses; and `sw x5, 24(x8)`, whose accesses all hit. How many clock cycles do the three take, and how often does PC load?

> [!SOLUTION] Show solution
>
> 1. The load: T4 waits five cycles and the other four steps take one each, so it needs $1 + 1 + 1 + 5 + 1 = 9$ cycles.
> 2. The `add`: T1 waits five cycles and the other four steps take one each, again 9 cycles.
> 3. The store: every access hits, so its five steps take 5 cycles.
> 4. In all, $9 + 9 + 5 = 23$ cycles. Without misses the three would take $3 \times 5 = 15$; each miss stretches one step from 1 cycle to 5, adding 4 cycles, and $15 + 2 \times 4 = 23$.
> 5. PC still loads only three times, once per fetch, in the cycle in which MFC arrives, and goes from 0x300 to 0x30C.

Arkitek's five-stage machine applies the same rule with a fixed number of wait states on every memory access. With three wait states, the fetch of a load and its data read each last four cycles, so the load takes $4 + 1 + 1 + 4 + 1 = 11$ cycles, 6 of them held.

<ArkitekReplay input="verify/arkitek/load-wait3.json" label="Watch the step counter wait in Arkitek" />

**Problem.** This is the store of [Waiting for memory](/fetch-and-execution-steps#mfc), now with its signals. `sw x25, 12(x26)` sits at 0x3E5C. Its fetch hits, so MFC comes in the same cycle. Its write takes three cycles, with MFC in the third. The fetch of the next instruction misses, with MFC in the fourth cycle. Every other step takes one cycle. (a) For each cycle until the next instruction reaches T2, give the step, WMFC, MFC, Counter_enable, PC_enable and PC. (b) A designer removes WMFC and sets Counter_enable = MFC. What happens?

> [!SOLUTION] Show solution
>
> 1. The store runs in cycles 1 to 7: T1 in cycle 1, T2 and T3 in cycles 2 and 3, T4 in cycles 4 to 6, and T5 in cycle 7. The next instruction's T1 lasts cycles 8 to 11, and it reaches T2 in cycle 12.
> 2. In the table, CE is Counter_enable, PCen is PC_enable, and PC is its value at the end of the cycle.
>
>    | Cycle | Step | WMFC | MFC | CE | PCen | PC |
>    |---|---|---|---|---|---|---|
>    | 1 | T1 | 1 | 1 | 1 | 1 | 0x3E60 |
>    | 2 | T2 | 0 | 0 | 1 | 0 | 0x3E60 |
>    | 3 | T3 | 0 | 0 | 1 | 0 | 0x3E60 |
>    | 4 | T4 | 1 | 0 | 0 | 0 | 0x3E60 |
>    | 5 | T4 | 1 | 0 | 0 | 0 | 0x3E60 |
>    | 6 | T4 | 1 | 1 | 1 | 0 | 0x3E60 |
>    | 7 | T5 | 0 | 0 | 1 | 0 | 0x3E60 |
>    | 8 | T1 | 1 | 0 | 0 | 0 | 0x3E60 |
>    | 9 | T1 | 1 | 0 | 0 | 0 | 0x3E60 |
>    | 10 | T1 | 1 | 0 | 0 | 0 | 0x3E60 |
>    | 11 | T1 | 1 | 1 | 1 | 1 | 0x3E64 |
>    | 12 | T2 | 0 | 0 | 1 | 0 | 0x3E64 |
>
> 3. Counter_enable is 0 in cycles 4, 5, 8, 9 and 10, where WMFC is 1 and MFC has not yet come. PC_enable is 1 only in cycles 1 and 11, the fetch cycles in which MFC arrives.
> 4. The store takes 7 cycles, and its write completes in cycle 6.
> 5. (b) With Counter_enable = MFC, the counter advances only when memory answers. T2 has no memory access, so MFC never comes and the counter stays in T2 forever. The term $\overline{\text{WMFC}}$ exists to let steps without memory move on.
> 6. The trap in (a) is to set PC_enable in every cycle of the slow fetch, or to count the whole miss as extra cycles on top of the step. The step only lasts until MFC, and PC advances once.

<Quiz id="q6" />

<Quiz id="q7" />

> [!ARKITEK] Practice in Arkitek
> - [The step counter and its gating](arkitek:topic/cu-counter) runs a load with wait states and shows the AND gate that holds the step clock.
> - [The step counter and its gating](arkitek:lesson/cud13-counter) is the guided lesson on the same circuit.
> - [Equations and the gate circuit](arkitek:topic/cu-equations) turns a row of the table into AND and OR gates and evaluates it step by step.
> - [The equation of MEM_write](arkitek:exercise/cud13-x-eq-memw) asks you to write one expression and checks it.

## Saving a step {#saving-a-step}

The empty step 4 of an arithmetic instruction costs a cycle. Hamacher's textbook asks what happens when the processor skips it, and the control unit has to follow.

**Problem.** The last problem of [Waiting for memory](/fetch-and-execution-steps#mfc) gave the ALU's output its own input on MuxY, so that an arithmetic instruction finishes in four steps. At 1.5 GHz, with 52% of the executed instructions arithmetic and logic, the rate rose from 300 million to about 334.8 million instructions per second, 11.6% more and not 25%, because loads, stores and branches still take five steps. What changes in RF_write and in the step counter?

> [!SOLUTION] Show solution
>
> 1. With the ALU's output on a new MuxY input 3, the sum reaches RY at the end of step 3, so the copy from RZ to RY in step 4 is no longer needed, and arithmetic instructions write in T4. Then RF_write = T4 · (ALU + ALUI) + T5 · (Load + JAL + JALR). Four inputs still fit a 2-bit Y_select.
> 2. The step counter must also return to T1 after T4 of an arithmetic instruction; otherwise an empty T5 still follows. The modulo-5 counter needs a reset input driven by T4 · (ALU + ALUI), which is the End signal of the [Going deeper box above](#control-unit) in a small form.
> 3. This speedup applies only while instructions run one at a time. In a [pipeline](/towards-pipelining), every instruction must pass through the same stages, and two instructions writing the register file in different stages would collide.

<Quiz id="q8" />

## Where control goes next {#next}

The control unit of this chapter is small because the processor is regular: five steps, few instruction groups and fixed field positions. Processors built around internal buses, with instructions that take different numbers of steps, need many more signals and the End signal, and some of them generate their signals from a control memory. [Bus datapaths and microprogrammed control](/datapath-and-control) takes up both. As a last exercise, extend the generator for `lui rd, imm`, which writes its upper immediate into rd. Which MuxY input carries the value, what do B_select, ALU_op and RF_write become, and what does Address A read, given that bits 19–15 of a `lui` hold part of the immediate?

## Sources {#sources}

- The control signals, the step tables, the expressions for RF_write, B_select, PC_enable and Counter_enable, and the hardwired control unit with its step counter and decoder are from C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, 2012, Sections 5.5 and 5.6.
- The one-bus expressions for $Z_{in}$ and End follow the single-bus control sequences of the same authors' earlier editions (Computer Organization, 5th edition, McGraw-Hill, 2002, Chapter 7).
- RISC-V opcodes, formats and the rule that writes to x0 are ignored are from The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA, RISC-V International.
- MIPS formats and RegDst are from the MIPS32 Architecture for Programmers, Volume II, MIPS Technologies, and D. Patterson and J. Hennessy, Computer Organization and Design.
