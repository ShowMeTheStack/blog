---
title: "A Second Look: The Single-Cycle Datapath and Its Control, in RISC-V with MIPS Differences"
slug: "mips-single-cycle-datapath"
date: "2024-08-28T06:42:15.283Z"
updated: "2026-12-13"
description: "A processor that finishes every instruction in one clock cycle: the RISC-V single-cycle datapath, its main control truth table, the two-level ALU control, branch and jump targets, the clock period it forces, and how it compares with the multi-cycle design, with the MIPS version alongside."
tags: ["computer-architecture", "datapath", "control-unit", "risc-v", "mips32", "single-cycle"]
series: "coa"
series_order: 15
teaches: ["single-cycle-datapath", "multi-cycle-vs-single-cycle", "regdst-alusrc-memtoreg", "aluop-and-alu-control", "funct-decoding", "branch-target-adder", "jump-address-formation", "main-control-truth-table"]
mentions: ["risc-v-instruction-formats", "immediate-generator", "register-file-ports", "sign-extension", "critical-path", "cpi", "performance-equation", "hardwired-control", "multicycle-fsm-control", "pipelining", "split-cycle-register-file", "dont-care-conditions"]
prerequisites: ["instruction-execution-and-the-datapath", "control-signals-and-hardwired-control", "mips-instruction-set-architecture", "the-cpu-performance-equation"]
merged_from: ["mips-single-cycle-datapath"]
---

The processor of [instruction execution and the five-stage datapath](/instruction-execution-and-the-datapath), [fetch and execution steps](/fetch-and-execution-steps) and [control signals and hardwired control](/control-signals-and-hardwired-control) runs every instruction in five steps of one clock cycle each, with registers such as IR, RA and RZ holding the values between steps. This chapter builds the other classic design, in which every instruction starts and finishes within a single clock cycle. It is the design of Patterson and Hennessy's textbook, shown here for RISC-V, which the [Arkitek workbench](/arkitek-the-architecture-workbench) runs, with notes wherever MIPS, the ISA of the classic version, does something differently.

**Prerequisites:** [Instruction execution and the five-stage datapath](/instruction-execution-and-the-datapath) for the register file, ALU and immediate block, [Control signals and hardwired control](/control-signals-and-hardwired-control) for enables, selects and control written as logic expressions, [Instruction formats and encoding](/mips-instruction-set-architecture) for the RISC-V and MIPS formats, and [the CPU performance equation](/the-cpu-performance-equation) for CPI and clock period.

## One clock cycle per instruction {#one-cycle}

A **single-cycle datapath** executes each instruction completely, from fetch to the register write, in one clock cycle. Its CPI is exactly 1. A **multi-cycle datapath** splits each instruction into steps of one clock cycle each, as the five-step processor of [instruction execution and the five-stage datapath](/instruction-execution-and-the-datapath) does, so its CPI is the average number of steps.

Doing everything in one cycle changes the hardware in three ways.

**No registers between the steps.** The PC changes only at the clock edge, so the instruction memory's output stays valid for the whole cycle, and the opcode and register fields are wired straight from that output to the control unit and the register file. The single-cycle design therefore needs no IR. The values RA, RB, RZ and RY of the five-step processor become plain wires: each value travels from one unit to the next within the cycle.

**Every unit is used at most once per instruction.** A load reads memory twice, once for the instruction and once for the data, so the design has a separate instruction memory and data memory. The ALU computes the operation, so the two other additions of an instruction, $\text{PC}+4$ and the branch target, need two adders of their own.

**Only a few elements hold state.** The PC, the register file and the data memory are written at the rising clock edge that ends the cycle. Everything else (adders, multiplexers, the ALU, the control unit and reading the memories and the register file) is combinational logic: its outputs follow its inputs after a delay.

For the register file this gives a precise rule. Reads are combinational and happen during the cycle, and the write happens at the edge that ends it. So `add x5, x5, x6` reads the old x5, and the new value is visible to the next instruction. A pipeline needs a sharper rule, because a later instruction reads a register in the same cycle in which an earlier one writes it. Arkitek's pipeline, like Patterson and Hennessy's, writes the register file in the first half of a cycle and reads it in the second half; the Hamacher pipeline that this series uses for its stall counts writes at the end of the write-back step. The pipelining chapters, starting with [the first data hazard](/towards-pipelining#data-hazard), count stalls under both rules, and [the split-cycle register file](/delving-deeper-into-the-mips-pipeline#split-cycle) sets the two counts side by side.

The price of one cycle per instruction is the clock period. It has to be long enough for the slowest instruction, and every other instruction waits out the rest of the cycle even when it finishes early. The section on [the clock period](#clock-period) works out how much that costs.

<Quiz id="q1" />

## Fetch and the R-type path {#fetch-r-type}

The datapath is easiest to build one instruction class at a time, adding a unit or a multiplexer when an instruction needs one. Figure 1 shows the result.

**Fetch.** The PC addresses the instruction memory, which returns the 32-bit instruction. An adder computes $\text{PC}+4$, the address of the next instruction, at the same time.

**R-type.** An instruction such as `add x7, x3, x12` needs the register file and the ALU. The register file has two read ports and one write port, so it can read rs1 and rs2 and write rd for the same instruction. The register numbers come straight from fixed bit positions of the instruction: rs1 from bits 19 to 15, rs2 from bits 24 to 20 and rd from bits 11 to 7. The two values go to the ALU, the ALU result goes back to the register file's write data input, and the signal **RegWrite** enables the write at the clock edge.

In RISC-V, rd sits in bits 11 to 7 in every format that has one. MIPS is different. Its R format puts the destination rd in bits 15 to 11, but its I format has no rd, and a load writes the register named by rt in bits 20 to 16. The MIPS datapath therefore has a multiplexer in front of the register file's write address, controlled by **RegDst**: 1 selects rd for R-format instructions and 0 selects rt for loads. RISC-V keeps rd in the same bits in every format, so it needs no RegDst.

![The RISC-V single-cycle datapath drawn top to bottom. At the top, the PC feeds the instruction memory, a PC + 4 adder and a PC + imm adder; a PCSrc multiplexer on the right chooses PC + 4, PC + imm or the ALU result as the next PC and feeds it back to the PC. The instruction's fields go to the Control unit (opcode), the register file (rs1, rs2, rd), the immediate generator and the ALU control (funct3 and bit 30). The register file's first value goes to the ALU; its second value goes to the ALUSrc multiplexer and to the data memory's write data input. The ALUSrc multiplexer chooses between the second register value and the immediate. The ALU result addresses the data memory and goes to the ResultSrc multiplexer, which chooses the ALU result, the memory data or PC + 4 and sends it back to the register file's write data input. Control signals are drawn in blue: RegWrite, ImmSel, ALUSrc, ALUOp, MemRead, MemWrite, ResultSrc and PCSrc.](figures/datapath.svg)

*Figure 1. The RISC-V single-cycle datapath. Black wires carry data, blue labels are control signals from the Control unit.*

<Quiz id="q2" />

## Loads and stores {#loads-stores}

A load such as `lw x8, 20(x4)` adds a constant to a register, reads memory at that address and writes the word into rd. Four pieces of hardware make that possible.

- The **immediate generator** (Imm Gen) builds a 32-bit value from the immediate bits of the instruction and sign-extends it. RISC-V scatters the immediate differently in its I, S, B, U and J formats, so the control unit tells the generator which format to assemble with **ImmSel**.
- The **ALUSrc** multiplexer chooses the ALU's second input: 0 selects the rs2 value, for R-type instructions and branches, and 1 selects the immediate, for loads, stores and the I-type ALU instructions such as `addi`.
- The **data memory** is read when **MemRead** is 1 and written at the clock edge when **MemWrite** is 1. Its address is the ALU result, and the data it writes is the rs2 value, so the register file's second output goes both to the ALUSrc multiplexer and to the memory's write data input.
- The **ResultSrc** multiplexer chooses what the register file writes: 0 selects the ALU result and 1 selects the word read from memory.

A store such as `sw x10, 12(x4)` uses the same address path with the S-format immediate, writes the rs2 value to memory and writes no register.

In a load, bits 24 to 20 belong to the immediate. The register file still reads the register those bits name, because it reads both ports for every instruction; the value is simply never selected. In `lw x8, 20(x4)` the low five immediate bits are 10100, so the second port reads x20 and nobody uses it. This costs nothing, and it is the same thing that happened to RB in the five-step processor.

**MIPS.** The ResultSrc multiplexer is called **MemtoReg** in the MIPS datapath and has only two inputs, the ALU result (0) and the memory data (1). RISC-V widens it to three inputs, because `jal` and `jalr` write the return address $\text{PC}+4$ into rd, as the next section shows.

## Branches and jumps: the next PC {#branches-jumps}

A conditional branch compares two registers and, if the condition holds, moves the PC by a signed offset. Two things happen in the same cycle.

**The comparison.** For `beq` the ALU subtracts rs2 from rs1, and its **Zero** output is 1 when the result is 0, that is, when the registers are equal. Zero is a status output of the ALU; it is an input to the branch decision, and the control unit does not set it.

**The branch target adder.** A separate adder computes $\text{PC} + \text{imm}$ while the ALU compares. The B-format immediate encodes the offset in units of 2 bytes and its bit 0 is always 0, so the immediate generator outputs the offset in bytes and no shift is needed. The offset counts from the branch itself: a branch at 0x2010 that goes back to 0x2000 has offset $-16$.

A **branch logic** block combines **Branch** from the control unit, Zero and funct3 into the select of the PC multiplexer, **PCSrc**. For `beq` the branch is taken when Zero is 1, and for `bne` when Zero is 0. For `blt` and `bltu` the ALU computes set-less-than, which is 1 when the condition holds, so the branch is taken when Zero is 0, and `bge` and `bgeu` are taken when Zero is 1.

**Jumps.** `jal rd, label` always jumps to $\text{PC}+\text{imm}$ with a J-format immediate, which reaches $\pm 1$ MiB, and writes the return address $\text{PC}+4$ into rd through input 2 of the ResultSrc multiplexer. `jalr rd, imm(rs1)` jumps to a target computed by the ALU as $\text{rs1}+\text{imm}$, with bit 0 cleared, so the PC multiplexer needs a third input, the ALU result. The control signals **Jump** and **JumpReg** tell the branch logic about these two. In all:

$$
\text{PCSrc} =
\begin{cases}
2 & \text{Jump}\cdot\text{JumpReg},\\
1 & \text{Jump} + \text{Branch}\cdot\text{taken},\\
0 & \text{otherwise.}
\end{cases}
$$

Here input 0 is $\text{PC}+4$, input 1 is $\text{PC}+\text{imm}$ and input 2 is the ALU result; the first case that applies wins.

### MIPS: offsets from PC + 4, and a 26-bit jump {#mips-targets}

MIPS branches count their 16-bit offset in words and from $\text{PC}+4$. The hardware sign-extends the field to 32 bits, shifts the result left by 2 and adds it to $\text{PC}+4$:

$$
\text{target} = (\text{PC}+4) + 4 \cdot \operatorname{sext}(\text{imm}_{16}).
$$

What matters is that the field is sign-extended. The same branch from 0x2010 back to 0x2000 is $-20$ bytes from $\text{PC}+4 = \text{0x2014}$, so its field holds $-5$, which is 0xFFFB. Sign-extended and shifted, it gives $-20$ and the target 0x2000. Read as the unsigned number $65531$, the field would add 0x3FFEC and send the branch to 0x42000. The datapath extends first and then shifts; shifting first gives the same offset as long as the 18-bit result is sign-extended from its bit 17.

The MIPS `j` instruction has a 26-bit word address and no offset. The hardware shifts it left by 2, which gives 28 bits, and takes the top four bits from $\text{PC}+4$:

$$
\text{target} = (\text{PC}+4)_{31..28} \;\Vert\; \text{address}_{26} \;\Vert\; 00 .
$$

A `j` therefore reaches any instruction in the same 256 MiB region as $\text{PC}+4$, and the MIPS datapath has a third candidate for the next PC, chosen by a **Jump** multiplexer after the branch multiplexer. RISC-V has no instruction of this kind; `jal` is PC-relative.

![Three bit-level diagrams of target formation. Top, RISC-V beq or jal: the PC plus the immediate, whose bit 0 is already 0. Middle, MIPS beq: the 16-bit field is sign-extended to 32 bits, shifted left by 2 and added to PC + 4. Bottom, MIPS j: the top 4 bits of PC + 4, then the 26-bit address field, then two zero bits, giving 32 bits.](figures/targets.svg)

*Figure 2. How the target of a branch or jump is formed in RISC-V and in MIPS.*

**Problem.** A MIPS `j` at 0x0040_0018 has the word 0x0810_000F. Where does it jump? And where would the same word jump if it sat at 0x0FFF_FFFC?

> [!SOLUTION] Show solution
>
> 1. The opcode is the top six bits, 000010, so this is `j`, and the address field is the low 26 bits:
>
>    $$
>    \begin{aligned}
>    &\text{0x0810\_000F} \mathbin{\&} \text{0x03FF\_FFFF}\\
>    &\quad = \text{0x010\_000F}.
>    \end{aligned}
>    $$
>
> 2. Shifting left by 2 gives the low 28 bits of the target, 0x040_003C.
>
> 3. At 0x0040_0018, $\text{PC}+4 = \text{0x0040\_001C}$, whose top four bits are 0000, so the target is 0x0040_003C. An assembler and linker given this program at 0x0040_0000 produce exactly this word for a jump to the label at 0x0040_003C.
>
> 4. At 0x0FFF_FFFC, $\text{PC}+4 = \text{0x1000\_0000}$, whose top four bits are 0001, so the target is 0x1040_003C. The region is that of $\text{PC}+4$, which differs from the region of the jump itself when the jump is the last word of a 256 MiB region.

<Quiz id="q3" />

## The control signals {#control-signals}

The control unit reads the 7-bit opcode and sets every multiplexer select and write enable for the cycle. In this design it sets ten signals; the table gives what each one does.

| Signal | Bits | Effect |
|:--|:--|:--|
| RegWrite | 1 | 1: write rd at the clock edge |
| ALUSrc | 1 | ALU input B: 0 the rs2 value, 1 the immediate |
| ImmSel | 3 | immediate format for Imm Gen: I, S, B, U or J |
| MemRead | 1 | 1: read the data memory |
| MemWrite | 1 | 1: write the rs2 value to memory at the edge |
| ResultSrc | 2 | rd gets 0 the ALU result, 1 the memory data, 2 PC + 4 |
| Branch | 1 | 1: a conditional branch |
| Jump | 1 | 1: `jal` or `jalr`, the PC always takes the target |
| JumpReg | 1 | 1: the target is the ALU result (`jalr`) |
| ALUOp | 2 | for the ALU control: 00 add, 01 compare, 10 R-type, 11 I-type |

PCSrc is computed from Branch, Jump, JumpReg, Zero and funct3 by the branch logic, and the 4-bit operation of the ALU is computed by the ALU control from ALUOp and two instruction fields. Neither comes from the main control unit directly.

Signals come in two kinds, as in [hardwired control](/control-signals-and-hardwired-control#enables-selects). **Enables** (RegWrite, MemWrite, MemRead) decide whether something happens, and **selects** (ALUSrc, ResultSrc, ImmSel) decide which input a multiplexer passes on. The difference matters for don't-cares, as the truth table will show.

## Five instructions through the datapath {#walkthrough}

The program below exercises every path with small numbers: 25 and 17 make 42, the word at offset 20 holds 77, and 55 is stored at offset 12. In Arkitek, data starts at 0x1000_0000 and the program at 0x10000, and the program stops when it runs past its last instruction.

```asm title="walk.s"
        .data
buf:    .word 0, 0, 0, 0, 0, 77   # the word at buf + 20 is 77
        .text
main:   lui  x4, 0x10000          # x4 = 0x1000_0000, the address of buf
        addi x3, x0, 25
        addi x12, x0, 17
        addi x10, x0, 55
        add  x7, x3, x12          # 0x10010: x7 = 25 + 17 = 42
        lw   x8, 20(x4)           # 0x10014: x8 = 77
        sw   x10, 12(x4)          # 0x10018: the word at x4 + 12 = 55
        beq  x7, x8, done         # 0x1001c: 42 is not 77, not taken
        jal  x1, done             # 0x10020: x1 = 0x10024
        addi x9, x0, 1            # skipped by the jal
done:   sub  x11, x8, x7          # 0x10028: x11 = 77 - 42 = 35
```

The table follows the five interesting instructions through one cycle each.

| Instruction | ALU inputs | ALU result | Memory | Register write | Next PC |
|:--|:--|:--|:--|:--|:--|
| `add x7, x3, x12` | 25, 17 | 42 | none | x7 = 42 | 0x10014 |
| `lw x8, 20(x4)` | 0x1000_0000, 20 | 0x1000_0014 | reads 77 | x8 = 77 | 0x10018 |
| `sw x10, 12(x4)` | 0x1000_0000, 12 | 0x1000_000C | writes 55 | none | 0x1001C |
| `beq x7, x8, done` | 42, 77 | $-35$, Zero = 0 | none | none | 0x10020 |
| `jal x1, done` | not used | not used | none | x1 = 0x10024 | 0x10028 |

The signals for each row follow from the paths it uses.

- **add.** RegWrite = 1, ALUSrc = 0, ResultSrc = 00, ALUOp = 10. The immediate generator produces some value, but ALUSrc ignores it, so ImmSel is a don't-care.
- **lw.** RegWrite = 1, ALUSrc = 1, ImmSel = I, MemRead = 1, ResultSrc = 01, ALUOp = 00. This is the longest path of all: instruction memory, register file, ALU, data memory and back to the register file. Figure 3 highlights it.
- **sw.** MemWrite = 1, ALUSrc = 1, ImmSel = S, RegWrite = 0. ResultSrc does not matter, since nothing is written to a register.
- **beq.** Branch = 1, ALUSrc = 0, ImmSel = B, ALUOp = 01. The target adder computes $\text{0x1001C} + 12 = \text{0x10028}$, but Zero is 0, so PCSrc stays 0 and the PC becomes $\text{PC}+4$.
- **jal.** Jump = 1, ImmSel = J, ResultSrc = 10, RegWrite = 1. The ALU is not used, so ALUSrc and ALUOp are don't-cares, and PCSrc = 1 selects the target $\text{0x10020} + 8$.

![The same datapath as Figure 1 with the path of lw x8, 20(x4) drawn thick in orange: PC to instruction memory; rs1 to the register file, whose first value 0x1000_0000 goes to the ALU; the instruction to Imm Gen, whose immediate 20 passes the ALUSrc multiplexer on input 1; the ALU result 0x1000_0014 to the data memory address; the memory data 77 through input 1 of the ResultSrc multiplexer back to the register file; and PC + 4 through input 0 of the PCSrc multiplexer back to the PC. Unused parts are grey.](figures/datapath-lw.svg)

*Figure 3. The cycle of `lw x8, 20(x4)`. Orange wires carry the values this load needs.*

<ArkitekReplay input="verify/arkitek/walk-single.json" label="Run this program on Arkitek's single-cycle datapath" />

> [!ARKITEK] Practice in Arkitek
> - [The datapath, piece by piece](arkitek:lesson/dp11-build) assembles the fifteen parts one at a time, from the register file to the result multiplexer.
> - [The paths of each class, and one instruction through it](arkitek:lesson/dp11-classes) follows a load through the datapath with every value on its wires.
> - [The Datapath lab](arkitek:lab/datapath) runs any program and shows the live wires and the critical path of every cycle.

## The main control truth table {#truth-table}

Since every signal depends only on the opcode, the main control unit is a combinational circuit with seven inputs. Its truth table has one row per instruction class.

| Class | opcode | RegWrite | ALUSrc | ImmSel | ALUOp |
|:--|:--|:-:|:-:|:-:|:-:|
| R-type | 0110011 | 1 | 0 | X | 10 |
| I-type ALU | 0010011 | 1 | 1 | I | 11 |
| load | 0000011 | 1 | 1 | I | 00 |
| store | 0100011 | 0 | 1 | S | 00 |
| branch | 1100011 | 0 | 0 | B | 01 |
| `jal` | 1101111 | 1 | X | J | XX |
| `jalr` | 1100111 | 1 | 1 | I | 00 |

| Class | MemRead | MemWrite | ResultSrc | Branch | Jump | JumpReg |
|:--|:-:|:-:|:-:|:-:|:-:|:-:|
| R-type | 0 | 0 | 00 | 0 | 0 | 0 |
| I-type ALU | 0 | 0 | 00 | 0 | 0 | 0 |
| load | 1 | 0 | 01 | 0 | 0 | 0 |
| store | 0 | 1 | XX | 0 | 0 | 0 |
| branch | 0 | 0 | XX | 1 | 0 | 0 |
| `jal` | 0 | 0 | 10 | 0 | 1 | 0 |
| `jalr` | 0 | 0 | 10 | 0 | 1 | 1 |

An X is a **don't-care**: the instruction works whatever value the signal has, so the logic designer may pick whichever value makes the circuit smaller. Only selects can be don't-cares, and only when the selected value is not used. An enable is never X. If MemWrite were X for a branch and the circuit happened to produce 1, the branch would overwrite a word of memory; if RegWrite were X for a store, the store would corrupt a register.

**Logic equations.** Hardwired control in the five-step processor needed the step counter in most expressions, such as $\text{RF\_write} = T_5 \cdot (\text{ALU} + \text{ALUI} + \text{Load} + \text{JAL} + \text{JALR})$. Here there are no steps, so RegWrite is the same OR without the $T_5$, and each signal is a function of the opcode bits alone. Writing $b_6 \dots b_0$ for the opcode bits:

$$
\begin{aligned}
\text{RegWrite} &= \overline{b_5} + b_4 + b_2,\\
\text{MemWrite} &= \overline{b_6}\, b_5\, \overline{b_4},\\
\text{Branch} &= b_6\, \overline{b_2}.
\end{aligned}
$$

These are correct only for the opcodes in the table, since the other opcodes were treated as don't-cares while simplifying. The program below holds the truth table as data, checks the three equations against every row and prints the table.

```python title="control.py"
X = None
NAMES = ["RegWrite", "ALUSrc", "MemRead", "MemWrite",
         "ResultSrc", "Branch", "Jump"]
MAIN = {  # opcode: class, then the signals in the order of NAMES
    0b0110011: ("R-type", 1, 0, 0, 0, 0, 0, 0),
    0b0010011: ("I-ALU", 1, 1, 0, 0, 0, 0, 0),
    0b0000011: ("load", 1, 1, 1, 0, 1, 0, 0),
    0b0100011: ("store", 0, 1, 0, 1, X, 0, 0),
    0b1100011: ("branch", 0, 0, 0, 0, X, 1, 0),
    0b1101111: ("jal", 1, X, 0, 0, 2, 0, 1),
    0b1100111: ("jalr", 1, 1, 0, 0, 2, 0, 1),
}
print("opcode  class ", *NAMES, "equations")
for op, (cls, *sig) in MAIN.items():
    b = [op >> k & 1 for k in range(7)]       # b[k] is opcode bit k
    regwrite = int(not b[5] or b[4] or b[2])
    memwrite = int(not b[6] and b[5] and not b[4])
    branch = int(b[6] and not b[2])
    ok = (regwrite, memwrite, branch) == (sig[0], sig[3], sig[5])
    cells = ["X" if v is None else str(v) for v in sig]
    print(f"{op:07b} {cls:6}", *(c.center(len(n)) for c, n in zip(cells, NAMES)),
          "agree" if ok else "DISAGREE")
```

```text output-of="control"
opcode  class  RegWrite ALUSrc MemRead MemWrite ResultSrc Branch Jump equations
0110011 R-type    1       0       0       0         0       0     0   agree
0010011 I-ALU     1       1       0       0         0       0     0   agree
0000011 load      1       1       1       0         1       0     0   agree
0100011 store     0       1       0       1         X       0     0   agree
1100011 branch    0       0       0       0         X       1     0   agree
1101111 jal       1       X       0       0         2       0     1   agree
1100111 jalr      1       1       0       0         2       0     1   agree
```

> [!DEEPER] Going deeper: lui, auipc and one more select
>
> `lui rd, imm` writes the U-format immediate (the upper 20 bits, with 12 zero bits below) into rd, and `auipc rd, imm` writes $\text{PC}+\text{imm}$. Both can use the ALU's adder if its first input can be something other than rs1. Arkitek adds a select **ALUSrcA** with three inputs: 0 the rs1 value, 1 the PC (for `auipc`) and 2 the constant 0 (for `lui`, which then computes $0 + \text{imm}$). Their rows are RegWrite = 1, ALUSrc = 1, ImmSel = U, ResultSrc = 00 and ALUOp = 00, with ALUSrcA = 2 for `lui` (opcode 0110111) and 1 for `auipc` (0010111). The three equations above still hold with these two rows added. ALUSrcA is 0 in every row of the main table except `jal`, where it is X. The first instruction of the program above is a `lui`; with the delays of the section on the clock period its path takes 500 ps, because the ALU still adds.

### The MIPS truth table {#mips-truth-table}

The classic MIPS single-cycle control has fewer rows, because the classic subset is R-format, `lw`, `sw`, `beq` and `j`, and its signals are RegDst and MemtoReg where RISC-V has no RegDst and a wider ResultSrc.

| Instruction | RegDst | ALUSrc | MemtoReg | RegWrite | MemRead | MemWrite | Branch | Jump | ALUOp |
|:--|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| R-format | 1 | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 10 |
| `lw` | 0 | 1 | 1 | 1 | 1 | 0 | 0 | 0 | 00 |
| `sw` | X | 1 | X | 0 | 0 | 1 | 0 | 0 | 00 |
| `beq` | X | 0 | X | 0 | 0 | 0 | 1 | 0 | 01 |
| `j` | X | X | X | 0 | 0 | 0 | 0 | 1 | XX |

The opcodes are 000000 for every R-format instruction, 100011 for `lw`, 101011 for `sw`, 000100 for `beq` and 000010 for `j`. RegDst and MemtoReg are don't-cares for `sw` and `beq` for the same reason as ResultSrc above: no register is written.

**Problem.** A manufacturing fault leaves ResultSrc stuck at 00, whatever the opcode. Which instructions of the program in the walkthrough now leave a wrong value in a register, and what does `lw x8, 20(x4)` write?

> [!SOLUTION] Show solution
>
> 1. ResultSrc matters only when RegWrite is 1, and 00 is already the correct value for `lui`, the `addi` instructions, `add` and `sub`. They all work.
>
> 2. `sw` and `beq` write no register, so they work too.
>
> 3. The load wants ResultSrc = 01. With 00 it writes the ALU result, which is the address, so x8 receives 0x1000_0014 in place of 77.
>
> 4. `jal` wants ResultSrc = 10. With 00 it writes the ALU result into x1 in place of the return address 0x10024. The ALU's inputs for `jal` are don't-cares, so the wrong value depends on how the designer filled them, and in general it is not the return address. The jump itself still works, because PCSrc does not depend on ResultSrc.
>
> 5. The faulty instructions are `lw` and `jal`, and `lw` writes 0x1000_0014.

<Quiz id="q4" />

## ALUOp and the ALU control {#alu-control}

The ALU needs a 4-bit operation code. For a load or store it must add, for a branch it must compare, and for an R-type instruction the operation is named by funct3 (bits 14 to 12) together with bit 30, which is 1 for `sub` and `sra` and 0 for `add` and `srl`. The design decodes this in two levels, as Figure 4 shows.

1. The **main control** looks only at the opcode and produces the 2-bit **ALUOp**: 00 means add, 01 means compare for a branch, 10 means the operation is given by the R-type fields, and 11 means an I-type ALU instruction.
2. A small **ALU control** unit combines ALUOp with funct3 and bit 30 and produces the 4-bit ALU operation.

![Two-level decoding. The 7-bit opcode enters the main control, which outputs the 2-bit ALUOp along with the other signals. ALUOp, the 3-bit funct3 and instruction bit 30 enter the ALU control, which outputs a 4-bit operation code to the ALU.](figures/two-level.svg)

*Figure 4. Two-level decoding. The main control never looks at funct3 or bit 30.*

In Arkitek's encoding the 4-bit code of an R-type operation is just bit 30 followed by funct3, so ALUOp 10 needs no translation at all: add is 0000, sub 1000, sll 0001, slt 0010, sltu 0011, xor 0100, srl 0101, sra 1101, or 0110 and and 0111. Any other assignment of codes works as long as the ALU and the ALU control agree.

| ALUOp | bit 30 | funct3 | ALU operation | Used by |
|:-:|:-:|:-:|:--|:--|
| 00 | X | XXX | add (0000) | loads, stores, `jalr` |
| 01 | X | 00X | sub (1000) | `beq`, `bne` |
| 01 | X | 10X | slt (0010) | `blt`, `bge` |
| 01 | X | 11X | sltu (0011) | `bltu`, `bgeu` |
| 10 | b | fff | b followed by fff | R-type |
| 11 | X | fff (not 101) | 0 followed by fff | I-type, except shifts right |
| 11 | b | 101 | b followed by 101 | `srli`, `srai` |

The row for ALUOp 11 is the interesting one. In an I-type instruction, bit 30 belongs to the immediate, so it must be ignored, except in `srli` and `srai`, whose immediate is a 5-bit shift amount and whose bit 30 picks the shift. The program below decodes five words of the walkthrough with both levels and also shows what the R-type rule would give if ALUOp did not tell the two cases apart.

```python title="alucontrol.py"
ALU = {0b0000: "add", 0b1000: "sub", 0b0010: "slt", 0b0011: "sltu",
       0b0001: "sll", 0b0100: "xor", 0b0101: "srl", 0b1101: "sra",
       0b0110: "or", 0b0111: "and"}
ALUOP = {0b0110011: 0b10, 0b0010011: 0b11,   # R-type, I-type ALU
         0b0000011: 0b00, 0b0100011: 0b00,   # load, store
         0b1100011: 0b01}                    # branch

def alu_control(aluop, bit30, f3):
    if aluop == 0b00:
        return 0b0000                        # add, for an address
    if aluop == 0b01:                        # compare, for a branch
        return [0b1000, 0, 0b0010, 0b0011][f3 >> 1]
    if aluop == 0b10 or f3 == 0b101:         # R-type, or a shift right
        return bit30 << 3 | f3
    return f3                                # I-type: bit 30 is immediate

words = {"add x7,x3,x12": 0x00C1_83B3, "sub x11,x8,x7": 0x4074_05B3,
         "addi x5,x6,-1": 0xFFF3_0293, "lw x8,20(x4)": 0x0142_2403,
         "beq x7,x8,done": 0x0083_8663}
for text, w in words.items():
    op, f3, bit30 = w & 0x7F, w >> 12 & 7, w >> 30 & 1
    code = alu_control(ALUOP[op], bit30, f3)
    as_r = ALU[alu_control(0b10, bit30, f3)]
    print(f"{text:15} ALUOp {ALUOP[op]:02b} -> {code:04b} {ALU[code]:4}"
          f" (R-type rule: {as_r})")
```

```text output-of="alucontrol"
add x7,x3,x12   ALUOp 10 -> 0000 add  (R-type rule: add)
sub x11,x8,x7   ALUOp 10 -> 1000 sub  (R-type rule: sub)
addi x5,x6,-1   ALUOp 11 -> 0000 add  (R-type rule: sub)
lw x8,20(x4)    ALUOp 00 -> 0000 add  (R-type rule: slt)
beq x7,x8,done  ALUOp 01 -> 1000 sub  (R-type rule: add)
```

The third line is the classic trap. The immediate $-1$ is 0xFFF in 12 bits, so every immediate bit is 1, bit 30 included. An ALU control that read every ALU instruction with the R-type rule would turn `addi x5, x6, -1` into a subtraction. That is why RISC-V needs a fourth value of ALUOp for the I-type ALU instructions.

<ArkitekReplay input="verify/arkitek/alu-words.json" label="Encode these words and addi x5, x6, -1 in Arkitek" />

**Why two levels.** The main control has seven inputs and the ALU control has six, while a single decoder would need the opcode, funct3 and bit 30 together, eleven inputs feeding every signal. Splitting it keeps both circuits small, and it keeps the ALU control off the critical path: funct3 and bit 30 are available as soon as the instruction is, in parallel with the main control's work.

**MIPS.** MIPS uses the same two levels with a 6-bit **funct** field (bits 5 to 0) in place of funct3 and bit 30. ALUOp 00 means add (for `lw` and `sw`), 01 means subtract (for `beq`) and 10 means look at funct. In the textbook's coding, funct 100000 (add) gives ALU control 0010, 100010 (sub) gives 0110, 100100 (and) gives 0000, 100101 (or) gives 0001 and 101010 (slt) gives 0111. The same trap exists in MIPS, because in an I-format word bits 5 to 0 belong to the immediate: `addi` with an immediate ending in 100010 would subtract if it were decoded with ALUOp 10. The classic subset avoids the question, since its only I-format instructions are `lw`, `sw` and `beq`; a MIPS design that adds `addi` sends ALUOp 00, and one that adds `andi`, `ori` and `slti` needs more ALUOp values, just as RISC-V does.

> [!ARKITEK] Practice in Arkitek
> - [The main control unit](arkitek:lesson/dp11-control) builds the truth table row by row and ends with a control signal stuck at the wrong value, so that you see which instructions fail.
> - [ALU control: a two-level decode](arkitek:topic/dp-aluctl) steps through ALUOp, funct3 and bit 30 for each class.
> - [Control for a branch](arkitek:exercise/dp11-x-ctl-beq) asks for the signals of a `beq`, don't-cares included.
> - [Control for jal](arkitek:exercise/dp11-x-ctl-jal) asks for the row that writes PC + 4 and jumps.

<Quiz id="q5" />

<Quiz id="q6" />

## How long is the clock cycle? {#clock-period}

Each instruction class uses a different chain of units, and the clock period must cover the longest chain. To see the effect, take the delays of the textbook example:

- instruction memory 200 ps, register file read 100 ps, ALU 200 ps,
- data memory read 200 ps, data memory write 200 ps,
- register file write 100 ps, each adder 100 ps,
- multiplexers, control, Imm Gen and the branch logic 0 ps.

Here 100 ps of "register file write" is the time the write data must be ready before the clock edge. [Fast adders](/computer-arithmetic-from-fast-adders-to-floating-point#cla-4) shorten the ALU's share. Each class then needs the following time.

$$
\begin{aligned}
\text{R-type} &= 200 + 100 + 200 + 100 = 600,\\
\text{load} &= 200 + 100 + 200\\
&\quad + 200 + 100 = 800,\\
\text{store} &= 200 + 100 + 200 + 200 = 700,\\
\text{branch} &= 200 + 100 + 200 = 500,\\
\text{jal} &= 200 + 100 = 300 \text{ ps}.
\end{aligned}
$$

A branch ends when the PC multiplexer has its select, after the ALU's Zero. A `jal` ends after the target adder, which waits for the instruction, and its write of $\text{PC}+4$ is ready just as early. The I-type ALU instructions take 600 ps like R-type, and `jalr` takes 500 ps. The load is the slowest, so the clock period is 800 ps: the clock runs at 1.25 GHz and every instruction takes 800 ps, including a `jal` that is done after 300.

![Horizontal bars, one per instruction class, on a time axis from 0 to 800 ps. Each bar is split into the units it passes: R-type 600 ps (instruction memory 200, registers 100, ALU 200, register write 100); load 800 ps (instruction memory, registers, ALU, data memory 200, register write); store 700 ps; branch 500 ps; jal 300 ps (instruction memory and adder). A vertical line at 800 ps marks the clock period, and the part of each bar between its end and 800 ps is shaded as idle time.](figures/class-timing.svg)

*Figure 5. The critical path of each class. The load sets the clock period, and every other class idles for the rest of the cycle.*

The same delays can be entered in Arkitek's Datapath lab, which then reports a clock period of 800 ps and 8.00 ns for the ten instructions of the walkthrough. With Arkitek's own default delays, which give every multiplexer, the control and the PC's clock-to-output a few tens of picoseconds, the load path comes to 820 ps.

**Problem.** In a program mix of 25% loads, 10% stores, 45% R-type and I-type ALU instructions, 15% branches and 5% `jal`, how much faster would a clock be that could stretch each cycle to exactly the instruction's own path?

> [!SOLUTION] Show solution
>
> 1. With a variable cycle, the average time per instruction is the weighted mean of the class times:
>
>    $$
>    \begin{aligned}
>    &0.25(800) + 0.10(700) + 0.45(600)\\
>    &\quad + 0.15(500) + 0.05(300)\\
>    &= 200 + 70 + 270 + 75 + 15\\
>    &= 630 \text{ ps}.
>    \end{aligned}
>    $$
>
> 2. With the fixed clock every instruction takes 800 ps, so the speedup would be
>
>    $$
>    \frac{800}{630} \approx 1.27 .
>    $$
>
> 3. A clock cannot stretch per instruction, so the single-cycle design gives up these 27%. The multi-cycle design and pipelining recover it in different ways.

The single-cycle design gets worse as instructions are added. A multiply unit taking 1000 ps where the ALU takes 200 would make a multiply's path $200 + 100 + 1000 + 100 = 1400$ ps, and every instruction, including the loads and adds that never multiply, would then take 1400 ps.

<Quiz id="q7" />

## Single-cycle against multi-cycle {#vs-multicycle}

A multi-cycle design gives each step its own clock cycle, so the clock period only has to cover the slowest step. With the delays above, the slowest steps are the memory accesses and the ALU, 200 ps each.

**The five-step processor.** Every instruction takes five steps, so every instruction takes $5 \times 200 = 1000$ ps, which is slower than the single-cycle design's 800 ps. Equal step counts give away the advantage of short steps.

**Variable step counts.** The multi-cycle design of Patterson and Hennessy, which Arkitek's multicycle datapath follows, stops each instruction as soon as it is done: a load takes 5 cycles, a store or ALU instruction 4, and a branch or `jal` 3. For the mix of the last problem,

$$
\begin{aligned}
\text{CPI} &= 0.25(5) + 0.10(4) + 0.45(4)\\
&\quad + 0.15(3) + 0.05(3) = 4.05,
\end{aligned}
$$

and the average instruction takes $4.05 \times 200 = 810$ ps, slightly more than 800. The registers between the steps also cost time: if each adds 20 ps, the cycle becomes 220 ps and the average instruction $4.05 \times 220 = 891$ ps. On the ten instructions of the walkthrough, the multicycle datapath takes 39 cycles, a CPI of 3.90, which is $39 \times 200 = 7800$ ps against $10 \times 800 = 8000$ ps for the single-cycle design.

<ArkitekReplay input="verify/arkitek/walk-multi.json" label="Run the same program on Arkitek's multicycle datapath" />

On speed alone the two designs are therefore close, and the choice between them rests on the differences in the table.

| | Single-cycle | Multi-cycle |
|:--|:--|:--|
| CPI | 1 | 3 to 5 per instruction |
| Clock period | slowest instruction | slowest step |
| Memory | separate instruction and data memories | one memory, used in different steps |
| Adders | ALU plus two adders | one ALU, reused for $\text{PC}+4$ and the target |
| Registers between steps | none | IR and the step registers (RA, RB, RZ, RY in Hamacher's names) |
| Control | combinational, from the opcode | a state machine or step counter |

The multi-cycle design wins clearly when some operations are much slower than others. The 1000 ps multiply that stretches every single-cycle instruction to 1400 ps costs a multi-cycle processor four extra cycles on each multiply, whose execute step lasts five 200 ps cycles in place of one, and nothing on the other instructions. A pipeline gives such a unit stages of its own, as in [operations that take many cycles](/exceptions-and-long-latency-pipelines#multicycle). A memory that sometimes needs several cycles, as with a cache miss, is handled by waiting in one step for the memory-function-completed signal, as in [hardwired control](/control-signals-and-hardwired-control#memory-delay). A single-cycle clock cannot stretch for one instruction, so it would have to be as long as the slowest memory access.

A common way of putting the single-cycle cost is that every instruction passes through stages it does not need. The add does skip the data memory, though; what it cannot skip is the rest of the clock period. Neither design keeps its hardware busy: in a single-cycle processor the instruction memory sits idle for 600 of the load's 800 ps, and in a multi-cycle processor most units are idle in most steps. [Pipelining](/towards-pipelining#assembly-line) overlaps the steps of different instructions, which keeps the short clock of the multi-cycle design and brings the CPI back towards 1.

<Quiz id="q8" />

> [!ARKITEK] Practice in Arkitek
> - [Units beside the ALU, and why single-cycle is not used](arkitek:lesson/dp11-cycle) compares clock periods as units are added.
> - [Why single-cycle is not used](arkitek:topic/dp-cycle) steps through the critical paths class by class.

## Extending the datapath {#extending}

Every new instruction asks the same three questions of this datapath: which existing paths it can use, which new unit or multiplexer input it needs, and which row it adds to the truth table. The next chapter, [Adding a new instruction to the processor](/design-a-new-instruction), answers them for instructions that the five-step processor of the earlier chapters does not have yet, and [the pipelining chapters](/towards-pipelining) cut this datapath into five stages.

**Problem.** Suppose the ALU becomes slower and takes 300 ps, while everything else keeps the delays above. What is the new clock period, and which class sets it?

> [!SOLUTION] Show solution
>
> 1. Every class that uses the ALU grows by 100 ps: R-type to 700, load to 900, store to 800 and branch to 600 ps. A `jal` does not use the ALU and stays at 300 ps.
>
> 2. The load is still the slowest:
>
>    $$
>    \begin{aligned}
>    &200 + 100 + 300 + 200 + 100\\
>    &\quad = 900 \text{ ps}.
>    \end{aligned}
>    $$
>
> 3. The clock period becomes 900 ps, set by the load.

## Sources {#sources}

- The single-cycle and multi-cycle datapaths, the main control and ALU control tables for MIPS, and the delays 200, 100, 200, 200 and 100 ps follow D. A. Patterson and J. L. Hennessy, Computer Organization and Design, MIPS edition (chapter 4 and its online multicycle section) and RISC-V edition (chapter 4).
- The five-step processor and its register names follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, chapter 5.
- RISC-V formats and the B and J immediates: The RISC-V Instruction Set Manual, Volume I, Unprivileged ISA.
