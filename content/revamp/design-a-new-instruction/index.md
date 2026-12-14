---
title: "Design Study: Adding a New Instruction to the Processor"
slug: "design-a-new-instruction"
date: "2026-12-13"
updated: "2026-12-13"
description: "A worked design that adds three instructions to the five-step processor: an indexed load that fits as it is, an indexed store that needs a small multiplexer and a register enable, and an autoincrement load that needs a sixth step. Each gets a step table, new control expressions, tests on slow memory and a cost against the instructions it replaces."
tags: ["computer-architecture", "datapath", "control-unit", "instruction-set-design", "risc-v", "addressing-modes"]
series: "coa"
series_order: 16
teaches: ["datapath-extension", "new-control-signals", "step-table-for-new-instruction", "cost-vs-benefit-of-new-instruction"]
mentions: ["register-file-ports", "stage-registers-ra-rb-rz-ry-rm", "step-tables", "waiting-for-memory-mfc", "signal-logic-expressions", "step-counter-and-decoder", "index-and-base-index-offset", "autoincrement-autodecrement", "performance-equation", "three-bus-organization", "microprogrammed-control", "risc-v-custom-opcodes", "load-store", "pipelining"]
prerequisites: ["instruction-execution-and-the-datapath", "fetch-and-execution-steps", "control-signals-and-hardwired-control"]
merged_from: []
---

The last few chapters built a processor that runs every instruction in five steps, and a control unit that drives it. The [single-cycle datapath](/mips-single-cycle-datapath) of the previous chapter returns only in the Arkitek practice near the end. This chapter adds instructions to it. The method is the one a processor designer follows: count what the new instruction needs, try it on the hardware as it stands, name the exact reason for every failure, make the smallest change that fixes it, and price that change against the instructions the new one replaces.

There are three candidates, taken from the addressing modes that RISC-V leaves out. One fits the datapath without any change, one needs a small multiplexer and an enable on one register, and one needs a sixth step. The instructions are written in RISC-V style, with notes where the textbook's format and MIPS differ.

**Prerequisites:** [Instruction execution and the datapath](/instruction-execution-and-the-datapath) for the five steps and the registers RA, RB, RZ, RM and RY, [Fetch and execution steps](/fetch-and-execution-steps) for step tables and waiting for memory, and [Control signals and hardwired control](/control-signals-and-hardwired-control) for the step counter, the decoder and the signal expressions.

## The datapath and its budget {#budget}

Every argument in this chapter rests on a short list of facts about the datapath, so it pays to collect them in one place. Figure 1 shows the datapath; the parts drawn in black are the hardware as it stands, and the green parts are added later in the chapter.

![The datapath drawn from top to bottom. The register file's Address A comes from rs1, Address B through a new MuxAB from rs2 or bits 11 to 7, and Address C through a new MuxC from rd or rs1. Outputs A and B load RA and RB. RA feeds the ALU, RB goes through MuxB, whose other input is the immediate. The ALU result goes to RZ, which has a new enable; RB is copied to RM. MuxMA picks the memory address from RZ, PC, or a new input RA. MuxY picks the return address, the memory data or RZ for RY, and RY returns to input C. A step counter box gains T6 and End. New parts are green and dashed.](figures/datapath.svg)

*Figure 1. The five-step datapath. Black parts exist already; green parts are added in this chapter.*

- **Two read ports, used in step 2.** Address A is wired to rs1 (bits 19 to 15 of IR) and Address B to rs2 (bits 24 to 20). Because the fields sit at fixed positions in every format, both registers are read while the instruction is still being decoded.
- **One write port, used in step 5.** Its data come from RY, and its address is rd (bits 11 to 7), wired directly. RISC-V keeps rd in the same place in every format that writes a register, so the datapath needs no multiplexer there.
- **Interstage registers without enables.** RA, RB, RZ, RM, RY and PC-Temp load a new value at every clock edge, and RM can load only from RB.
- **One memory access per step.** MuxMA gives memory one of two addresses, PC or RZ, and a step that uses memory ends only when memory answers with MFC (Memory Function Completed). Until then WMFC holds the step counter, and the step repeats.
- **Five steps.** The step counter runs T1 to T5 and starts again, so every instruction takes five steps.

**The register-file convention.** A register is written at the clock edge that ends its step, and a read during that same cycle sees the old value. Only one instruction is in the processor at a time here, so the convention matters only inside one instruction, as it will in the last steps of the autoincrement load. Arkitek's pipeline writes in the first half of a cycle and reads in the second half; the difference starts to matter once instructions overlap, in [the pipelining chapters](/towards-pipelining#data-hazard), which compare the two in [the split-cycle register file](/delving-deeper-into-the-mips-pipeline#split-cycle).

Counted per instruction, the five steps offer two register reads, one register write, one data memory access and one ALU result that can reach a later step. A new instruction that stays inside this budget can usually be added with nothing more than new terms in the [control expressions](/control-signals-and-hardwired-control#expressions).

### The method {#method}

The design of each candidate follows five tasks.

1. Count the instruction's needs: register reads, register writes, memory accesses and ALU results.
2. Try the five steps as they are, and mark the step that fails.
3. Write the exact reason for every failure. A reason is a port, an interstage register or the number of steps.
4. Make the smallest change, either more hardware or more steps, and write the new step table and the new control expressions.
5. Compute the cost in hardware and cycles, and compare it with the two existing instructions that do the same work.

## Three candidates {#candidates}

The candidates come from [addressing modes](/addressing-modes) that a load/store RISC normally leaves out. None of them is a standard RISC-V instruction; they are invented for this design.

- **`lwx x12, (x9, x10)`**, an indexed load: x12 ← M[x9 + x10]. This is [base-with-index mode](/addressing-modes#index-modes), EA = [Ri] + [Rj].
- **`swx x6, (x7, x8)`**, an indexed store: M[x7 + x8] ← x6.
- **`lwpi x7, (x5)+`**, a load with [autoincrement](/addressing-modes#autoincrement): x7 ← M[x5], and then x5 ← x5 + 4, because the operand is a 4-byte word.

Each one would replace two existing instructions. `lwx` replaces `add` then `lw`, `swx` replaces `add` then `sw`, and `lwpi` replaces `lw` then `addi`.

RISC-V reserves a block of opcodes, called custom-0, for instructions that a designer adds, and all three are placed there. Figure 2 shows where each instruction keeps its registers.

![Three 32-bit words on the same bit columns. lwx has x10 in bits 24 to 20, x9 in bits 19 to 15 and x12 in bits 11 to 7. swx has x8, x7 and the data register x6 in bits 11 to 7, highlighted, with the note that x6 sits where only writes are named. lwpi has the immediate 4 in bits 31 to 20, x5 in bits 19 to 15, highlighted, and x7 in bits 11 to 7, with the note that x5 must be written but rs1 is read-only. Labels above the columns say that bits 24 to 20 feed port B, bits 19 to 15 port A and bits 11 to 7 Address C.](figures/fields.svg)

*Figure 2. The three instructions in the custom-0 opcode space. Red fields are the ones the datapath cannot serve as wired.*

The first task is to count the needs against the budget.

| Instruction | Reads | Writes | Memory | ALU results |
|:--|:--|:--|:--|:--|
| budget | 2 | 1 | 1 | 1 |
| `lwx x12, (x9, x10)` | 2 (x9, x10) | 1 (x12) | 1 | 1 (address) |
| `swx x6, (x7, x8)` | 3 (x7, x8, x6) | 0 | 1 | 1 (address) |
| `lwpi x7, (x5)+` | 1 (x5) | 2 (x7, x5) | 1 | 2 (x5 and x5 + 4) |

Only `lwx` fits. The indexed store needs a third read, and the autoincrement load needs a second write. The autoincrement load also needs two values of x5 at once: the old value is the address, and the old value plus 4 is the new contents of x5.

<Quiz id="q1" />

## lwx: the instruction that fits {#lwx}

`lwx x12, (x9, x10)` uses the register format: x9 sits in rs1 and is read through port A, x10 sits in rs2 and is read through port B, and x12 sits in rd, where an `add` keeps its destination. With x9 = 0x2800, x10 = 8 and the word 19 at 0x2808, the five steps are:

| Step | Action |
|:--|:--|
| T1 | IR ← [[PC]], PC ← [PC] + 4 |
| T2 | decode; RA ← [x9] = 0x2800, RB ← [x10] = 8 |
| T3 | RZ ← [RA] + [RB] = 0x2808 |
| T4 | read memory at [RZ]; RY ← 19 |
| T5 | x12 ← [RY] = 19 |

This is the step table of an `add` with the memory step of a `lw`. Nothing in the hardware changes. The decoder gets one new output, LoadX, which is 1 while IR holds an `lwx`, and LoadX joins the OR terms of the signals a load already uses. Writing a dot for AND and + for OR, as in the control chapter:

- MEM_read = T1 + T4·(Load + LoadX), and WMFC gains the same T4·LoadX term;
- Y_select = 1 for Load + LoadX, so that RY takes the memory data;
- RF_write = T5·(ALU + ALUI + Load + JAL + JALR + LoadX).

B_select stays 0 for LoadX, because LoadX is not in the immediate group, so the ALU adds RB.

> [!WARNING] Three register names are not three reads
>
> A common mistake is to see three registers in the instruction and count three reads. x12 is the destination; it is written through port C in step 5 and never read.

<Quiz id="q2" />

## swx: a third register to read {#swx}

### Why five plain steps store the wrong value {#swx-naive}

`swx x6, (x7, x8)` has x7 in rs1, x8 in rs2, and the data register x6 in bits 11 to 7, the only field left. Take x7 = 0x3000, x8 = 36 and x6 = 77, so the address is 0x3000 + 36 = 0x3024, and try the five steps of a store.

- T2 reads x7 into RA and x8 into RB. No port is left to read x6.
- T3 puts 0x3024 in RZ, and RM receives RB, which holds x8's 36.
- T4 writes 36 at 0x3024 where 77 was meant.

There are three separate reasons. There are only two read ports, and their addresses are fixed to bits 19 to 15 and bits 24 to 20. RM can be loaded only from RB. And bits 11 to 7 go only to Address C, the address of the register to write, so whatever register they name is never read.

### Reading x6 later through port B {#swx-port-b}

There are two ways to get x6 into the datapath.

- **A third read port.** Give the register file a port whose address comes from bits 11 to 7, add an interstage register RC for its output, and put a multiplexer in front of RM that chooses RB or RC. All three reads then happen in T2.
- **Reuse port B.** Keep two ports, and read x6 through port B one step later. This needs only a 5-bit multiplexer, called MuxAB, on port B's address: AB_select = 0 gives bits 24 to 20, as before, and AB_select = 1 gives bits 11 to 7.

The second option is far smaller. But RA, RB, RZ and RM load at every clock edge, so switching port B in step 3 has side effects. Follow the registers edge by edge:

- After T2, RB holds 36.
- In T3 port B reads x6, so after T3 RB holds 77. RM copies the old RB, 36, and RZ gets the address 0x3024.
- In T4 RM copies RB again and now holds the right data, 77. But the ALU also adds again, RA + RB = 0x3000 + 77 = 0x304D (77 is 0x4D), and RZ loads that sum. The address is lost.

The fix is an enable on RZ. RZ_enable = 0 in T4 and T5 keeps 0x3024 in RZ, and RZ_enable stays 1 for every other instruction, which therefore behaves as before.

Port B switches in T3 because of how the register file is read. In T2 the registers are read while the instruction is decoded, which works only because the addresses come straight from fixed fields. AB_select is 0 in T2 for every instruction; if it depended on the decoder in T2, the read would have to wait for decoding and T2 would get longer.

### The step table and the control signals {#swx-control}

With MuxAB and RZ_enable in place, the store runs as follows. The instruction sits at 0x1200, so PC is 0x1204 after T1.

| Step | Action | Values after the step |
|:--|:--|:--|
| T1 | IR ← [[PC]], PC ← [PC] + 4 | PC = 0x1204 |
| T2 | decode; RA ← [x7], RB ← [x8] | RA = 0x3000, RB = 36 |
| T3 | RZ ← [RA] + [RB]; port B reads x6 | RZ = 0x3024, RB = 77, RM = 36 |
| T4 | RM ← [RB]; RZ holds | RM = 77, RZ = 0x3024 |
| T5 | write [RM] to memory at [RZ] | M[0x3024] = 77 |

The memory write has moved from T4 to T5. A store's T5 was empty before, so `swx` still takes five steps and costs no extra cycle. Figure 3 shows the registers after each edge, together with the two traps of this section.

![Top table: port B reads x8 in T2 and x6 in T3, T4 and T5. RB is 36 after T2 and 77 afterwards. RM is 36 after T3 and 77 after T4. RZ is 0x3024 after T3 and held there in T4 and T5. Without the hold RZ becomes 0x304D after T4, and the write lands at 0x304D. Bottom table: RM in the four cycles of a slow write in T5 is 77, 77, 77, 77 when AB_select is on in T3 to T5, so memory stores 77, and 77, 36, 36, 36 when it is on only in T3, so memory stores 36.](figures/swx-edges.svg)

*Figure 3. `swx x6, (x7, x8)` edge by edge. Green cells are held by RZ_enable; red cells show the two ways the store goes wrong.*

These are the signals of each step. ALU_op is Add and B_select is 0 throughout; Y_select and C_select do not matter because `swx` writes no register. A dash means the value does not matter.

| Step | MA_select | MEM_write | WMFC | IR_enable | PC_enable | AB_select | RZ_enable | RF_write |
|:--|:--|:--|:--|:--|:--|:--|:--|:--|
| T1 | 1 | 0 | 1 | 1 | 1 | 0 | 1 | 0 |
| T2 | – | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| T3 | – | 0 | 0 | 0 | 0 | 1 | 1 | 0 |
| T4 | – | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| T5 | 0 | 1 | 1 | 0 | 0 | 1 | 0 | 0 |

The decoder gets an output StoreX, and the expressions of the control chapter gain these terms:

```text
MEM_write = T4·Store + T5·StoreX
WMFC      = T1 + T4·(Load + Store + LoadX)
               + T5·StoreX
AB_select = StoreX·(T3 + T4 + T5)
RZ_enable = NOT[ StoreX·(T4 + T5) ]
```

MA_select, MEM_read, B_select and RF_write are unchanged. The datapath gains two control lines, AB_select and RZ_enable.

<Quiz id="q3" />

### A slow write and a signal that stops too early {#swx-miss}

Suppose the write in T5 misses in the cache and takes 4 cycles, with MFC arriving in the fourth. A designer notices that x6 is read in T3 and writes AB_select = StoreX·T3. What is stored at 0x3024?

On a hit this design works. On the slow write it fails, because port B returns to bits 24 to 20 in T4, so RB reloads 36 at the end of T4. RM copies RB at every edge, so during the first cycle of T5 RM holds 77, and one edge later it holds 36. The step is held, but the interstage registers keep loading, and when MFC arrives the memory takes 36. Arkitek's five-stage machine stops the clock of every register during a wait, a different design in which this early release, and the early + 4 of plan 1 for `lwpi` below, would both go unnoticed. The trap belongs to the textbook's interstage registers, which have no enable. With AB_select on in T3, T4 and T5, port B keeps reading x6, RM holds 77 in all four cycles, and the store takes 5 + 3 = 8 cycles and writes 77.

The program below follows the four registers from step 2 to the end of step 5, one clock edge at a time, for the full design, the design without the hold, the full design with a slow write, and the design with AB_select only in T3.

```python title="swx_edges.py"
# swx x6, (x7, x8) from step 2 on, edge by edge
def swx(ab_steps, rz_hold, write_cycles):
    x = {6: 77, 7: 0x3000, 8: 36}
    RA = RB = RZ = RM = 0
    mem, seen = {}, []
    for T in (2, 3, 4, 5):
        n = write_cycles if T == 5 else 1
        for c in range(1, n + 1):
            if T == 5:
                seen.append(RM)      # data at memory
                if c == n:           # MFC: write done
                    mem[hex(RZ)] = RM
            port_b = x[6] if T in ab_steps else x[8]
            alu = RA + RB
            # clock edge: all load at once
            RM, RA, RB = RB, x[7], port_b
            if not (rz_hold and T >= 4):
                RZ = alu
    return mem, seen

print(swx({3, 4, 5}, True, 1))
print(swx({3, 4, 5}, False, 1))
print(swx({3, 4, 5}, True, 4))
print(swx({3}, True, 4))
```

Each line shows the memory after the store and the data that memory saw in each cycle of the write:

```text output-of="swx_edges.py"
({'0x3024': 77}, [77])
({'0x304d': 77}, [77])
({'0x3024': 77}, [77, 77, 77, 77])
({'0x3024': 36}, [77, 36, 36, 36])
```

The lesson reaches beyond this instruction. A select signal must hold its value for as long as some register still copies through it, and a step held by WMFC is exactly where an early release shows up. A test that uses only cache hits passes the broken design.

<Quiz id="q4" />

### What swx costs {#swx-cost}

The three ways of storing x6 at x7 + x8 compare as follows.

| | Third read port | MuxAB and RZ_enable | `add x9, x7, x8` then `sw x6, 0(x9)` |
|:--|:--|:--|:--|
| new hardware | read port, register RC, 32-bit mux before RM | 5-bit 2-input mux, enable on RZ | none |
| cycles | 5 | 5 | 10 |
| words of code | 1 | 1 | 2 |
| spare register | no | no | x9 |

The design with MuxAB costs no extra cycle and saves 5 cycles at every use. A third read port costs far more than a 5-bit multiplexer: it selects one of 32 registers for each of 32 bits, and its wiring reaches every register cell.

## lwpi: a second register to write {#lwpi}

### Four reasons five steps fail {#lwpi-reasons}

`lwpi x7, (x5)+` uses the immediate format: x5 in rs1, x7 in rd, and 4 in the immediate field. Let x5 = 0x2400, let the word at 0x2400 be 58, and let x7 hold 9. Five steps run as fetch, RA ← [x5], RZ ← address, read memory, x7 ← data. Then the question is when x5 + 4 gets written.

The answer is that it never does, for four separate reasons.

1. **Ports.** There is one write port. Its address is wired to bits 11 to 7, and it is written only in T5. The instruction needs two writes, and x5 is named in bits 19 to 15, which never name a register to write.
2. **Interstage registers.** Both the address, x5, and the new value, x5 + 4, must come out of the ALU side of the datapath. RZ holds one value, and RY carries one value to port C.
3. **Steps.** The second write needs a step of its own, and the step counter wraps after T5.
4. **MuxMA.** Memory can take its address only from PC or RZ. So in T4 the address must be in RZ, which means T3 computes x5 + 0, and nothing computes x5 + 4.

So the five-step version is really `lw x7, 0(x5)`: x7 receives 58, and x5 stays 0x2400.

### Where to keep two values {#lwpi-plans}

There are two values and one RZ, which leaves two plans.

- **Plan 1: RZ holds the address.** The ALU computes x5 + 0 in T3 and x5 + 4 later. One immediate field cannot hold both 0 and 4, so MuxB needs a new constant input 4. The + 4 cannot happen in T4, because RZ still supplies the address then and loads at every edge; on a slow read the address would change to 0x2404 before MFC, and the load would read the wrong word. The + 4 must wait until T5, and then the writes take two more steps: seven in all.
- **Plan 2: RZ holds x5 + 4.** T3 computes x5 + 4 with the immediate 4, and the address comes from RA through a new input 2 of MuxMA. RA reloads x5 at every edge, and x5 is written only in the last step, so RA holds 0x2400 throughout T4, slow read included. Plan 2 needs six steps.

![Three columns of steps T2 to T7. Plan 1, + 4 in T5: RA gets x5, RZ gets RA + 0, read at RZ, x7 gets RY while RZ gets RA + 4, RY gets RZ, x5 gets RY: seven steps. Plan 1 squeezed into six steps, + 4 in T4: the T4 cell, read at RZ while RZ gets RA + 4, is red, and on a miss the read goes to 0x2404. Plan 2, + 4 in T3: RZ gets RA + 4, read at RA in T4, both green, then x7 gets RY while RY gets RZ, then x5 gets RY: six steps, and the address stays 0x2400 through a miss.](figures/lwpi-plans.svg)

*Figure 4. Three schedules for `lwpi`. Only plan 2 is both six steps long and safe on a slow read.*

Plan 2 is chosen.

### The new hardware and the step table {#lwpi-steps}

Plan 2 needs three changes, all green in Figure 1.

1. **MuxMA input 2 is RA.** MA_select now needs two bits.
2. **A multiplexer in front of Address C.** C_select = 0 gives bits 11 to 7, as before, and C_select = 1 gives bits 19 to 15, so that x5 can be written.
3. **A step T6 and a signal End.** The step counter gains T6, and End, which is 1 in an instruction's last step, sends the counter back to T1. End is the same idea as the end bit of a microroutine in [microprogrammed control](/datapath-and-control#microprogrammed). The decoder output for the new instruction is LoadInc.

The instruction sits at 0x1204.

| Step | Action | Values after the step |
|:--|:--|:--|
| T1 | IR ← [[PC]], PC ← [PC] + 4 | PC = 0x1208 |
| T2 | decode; RA ← [x5] | RA = 0x2400 |
| T3 | RZ ← [RA] + 4 | RZ = 0x2404 |
| T4 | read memory at [RA]; RY ← memory data | RY = 58 |
| T5 | x7 ← [RY]; RY ← [RZ] | x7 = 58, RY = 0x2404 |
| T6 | x5 ← [RY] | x5 = 0x2404 |

T5 uses the register-file convention stated at the start. The register file writes the old contents of RY, 58, into x7 at the clock edge that ends T5, and at that same edge RY loads RZ. The instruction takes 6 cycles.

> [!NOTE] MIPS and the textbook's format
>
> In MIPS, and in the textbook's own instruction format, the destination field moves between formats, so the datapath already has a multiplexer in front of Address C (RegDst in MIPS, MuxC in the textbook), and the textbook's version has a spare input. There `lwpi` costs one new control line, the second bit of MA_select. RISC-V's fixed rd field removed that multiplexer, and `lwpi` brings it back, so here it costs two new lines.

### Control signals that depend on the step {#lwpi-control}

ALU_op is Add and B_select is 1, so the ALU adds the immediate 4. Again a dash means the value does not matter.

| Step | MA_select | MEM_read | WMFC | IR_enable | PC_enable | Y_select | C_select | RF_write | End |
|:--|:--|:--|:--|:--|:--|:--|:--|:--|:--|
| T1 | 1 | 1 | 1 | 1 | 1 | – | – | 0 | 0 |
| T2 | – | 0 | 0 | 0 | 0 | – | – | 0 | 0 |
| T3 | – | 0 | 0 | 0 | 0 | – | – | 0 | 0 |
| T4 | 2 | 1 | 1 | 0 | 0 | 1 | – | 0 | 0 |
| T5 | – | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 |
| T6 | – | 0 | 0 | 0 | 0 | – | 1 | 1 | 1 |

MA_select = 2, Y_select = 0 in T5 and C_select = 1 are new values, and End is a new signal. The expressions become:

```text
MA_select = 1 if T1; 2 if T4·LoadInc; else 0
MEM_read  = T1 + T4·(Load + LoadX + LoadInc)
Y_select  = 1 if Load + LoadX + T4·LoadInc;
            2 if JAL + JALR; else 0
C_select  = T6·LoadInc
RF_write  = T5·(ALU + ALUI + Load + JAL + JALR
                + LoadX + LoadInc) + T6·LoadInc
End       = T5·NOT(LoadInc) + T6
B_select  = ALUI + Load + Store + LoadInc
```

WMFC gains the same T4·LoadInc term as MEM_read. Before this change, Y_select depended only on the instruction, so for a load it stayed 1 in every step. For LoadInc it now depends on the step as well, and that is where the next trap comes from.

### Testing lwpi beyond the clean case {#lwpi-traps}

Three tests catch what a single clean run would miss.

- **Y_select held at 1, as for a load.** In T5 no memory read takes place, so RY loads whatever is on the memory data lines, and T6 writes that value into x5.
- **`lwpi x5, (x5)+`.** T5 writes the loaded 58 into x5, and T6 overwrites it with 0x2404, so the loaded value is lost. The assembler should reject any `lwpi` whose destination equals its address register. ARM has the same rule for its post-indexed loads, and LLVM's assembler refuses such an ARM instruction.
- **A slow read.** If T4 takes 3 cycles, the address stays 0x2400 in all three, because it comes from RA. x7 gets 58, x5 gets 0x2404, and the instruction takes 6 + 2 = 8 cycles.

The program of the previous section extends to `lwpi`: the full version below also runs steps 2 to 4 of plan 1 with the + 4 in T4 and of plan 2, on a fast and a 3-cycle read.

<details><summary>Full program</summary>

```python title="edges.py"
# swx x6, (x7, x8) from step 2 on, edge by edge
def swx(ab_steps, rz_hold, write_cycles):
    x = {6: 77, 7: 0x3000, 8: 36}
    RA = RB = RZ = RM = 0
    mem, seen = {}, []
    for T in (2, 3, 4, 5):
        n = write_cycles if T == 5 else 1
        for c in range(1, n + 1):
            if T == 5:
                seen.append(RM)      # data at memory
                if c == n:           # MFC: write done
                    mem[hex(RZ)] = RM
            port_b = x[6] if T in ab_steps else x[8]
            alu = RA + RB
            # clock edge: all load at once
            RM, RA, RB = RB, x[7], port_b
            if not (rz_hold and T >= 4):
                RZ = alu
    return mem, seen

# lwpi x7, (x5)+ steps 2 to 4: plan 1 keeps the address
# in RZ and adds 4 in T4; plan 2 adds 4 in T3 and sends
# the address from RA through MuxMA's new input 2
def lwpi(plan, read_cycles):
    x = {5: 0x2400, 7: 9}
    mem = {0x2400: 58, 0x2404: 99}
    RA = RZ = 0
    seen = []
    for T in (2, 3, 4):
        n = read_cycles if T == 4 else 1
        for c in range(1, n + 1):
            if T == 4:
                addr = RZ if plan == 1 else RA
                seen.append(hex(addr))
                if c == n:           # MFC: data arrives
                    data = mem[addr]
            if plan == 1:
                alu = RA + (0 if T == 3 else 4)
            else:
                alu = RA + 4
            # clock edge: RA and RZ load
            RA, RZ = x[5], alu
    return data, seen

print(swx({3, 4, 5}, True, 1))
print(swx({3, 4, 5}, False, 1))
print(swx({3, 4, 5}, True, 4))
print(swx({3}, True, 4))
print(lwpi(1, 1), lwpi(1, 3))
print(lwpi(2, 1), lwpi(2, 3))
```

The last two lines show the loaded word and the address memory saw in each cycle. Plan 1 with the + 4 in T4 reads 99, the word at 0x2404, when the read is slow:

```text output-of="edges.py"
({'0x3024': 77}, [77])
({'0x304d': 77}, [77])
({'0x3024': 77}, [77, 77, 77, 77])
({'0x3024': 36}, [77, 36, 36, 36])
(58, ['0x2400']) (99, ['0x2400', '0x2404', '0x2404'])
(58, ['0x2400']) (58, ['0x2400', '0x2400', '0x2400'])
```

</details>

<Quiz id="q5" />

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [Why memory operands do not fit](arkitek:lesson/ms12-cisc) shows the five-stage machine refusing instructions that need a second memory access or a second register write.
> - [Which ones fit?](arkitek:exercise/ms12-x-cisc-which) asks you to sort instructions by whether they fit the five steps.
> - [A whole program, slow memory](arkitek:exercise/ms12-x-wait-prog) asks how many cycles a program takes when every fetch and data access waits.
> - [A load with slow memory](arkitek:exercise/ms12-x-wait-load) counts the cycles of a load whose memory step waits.

## Is it worth it? Two programs {#worth-it}

Saving cycles on one instruction matters only if programs use it. Two small programs show how much the new instructions save. All accesses are cache hits, so every instruction takes its number of steps in cycles.

### Summing a list {#sum-loop}

The loop below adds 64 words starting at 0x4000. x5 points at the next word, x6 counts the words left, and x10 accumulates the sum.

```asm title="sum-old.s"
loop:   lw      x7, 0(x5)       # x7 <- next word
        addi    x5, x5, 4       # advance the pointer
        add     x10, x10, x7    # add it to the sum
        addi    x6, x6, -1      # one word fewer
        bgtz    x6, loop        # repeat while x6 > 0
```

With `lwpi` the load and the pointer step become one instruction:

```asm title="sum-new.s"
loop:   lwpi    x7, (x5)+       # x7 <- word, x5 += 4
        add     x10, x10, x7
        addi    x6, x6, -1
        bgtz    x6, loop
```

The old loop runs 5 instructions of 5 cycles per pass, 25 cycles, and the new one runs 6 + 5 + 5 + 5 = 21:

$$
\begin{aligned}
\text{old: } 64 \times 25 &= 1600 \text{ cycles},\\
\text{new: } 64 \times 21 &= 1344 \text{ cycles}.
\end{aligned}
$$

The new loop saves 256 cycles, 16% of the old time, and its code is 4 words instead of 5. If the list holds 1, 4, 7, …, 190, the values $3i + 1$ for $i = 0, \dots, 63$, both loops leave 6112 in x10.

Arkitek's Multi-stage lab runs the old loop on this five-step machine in Arka, its teaching instruction set, which is written in the textbook's style. Three `Move` instructions set up the registers and a `Halt` ends the run, so Arkitek counts 324 instructions and 1620 cycles; the 320 instructions of the loop take the 1600 cycles above. Arka has no `lwpi`, since the instruction is our own invention.

<ArkitekReplay input="verify/arkitek/sum-loop.json" label="Replay the old loop on Arkitek's five-stage machine" />

### A histogram update {#histogram}

A program keeps counts in an array of words at 0x5000 and adds 1 to count number 7. x7 holds the base 0x5000 and x8 holds $7 \times 4 = 28$, so the word is at 0x501C and holds 12.

```asm title="histogram.s"
# with existing instructions: 4 instructions
        add     x9, x7, x8      # x9 <- 0x501C
        lw      x10, 0(x9)
        addi    x10, x10, 1
        sw      x10, 0(x9)
# with lwx and swx: 3 instructions
        lwx     x10, (x7, x8)
        addi    x10, x10, 1
        swx     x10, (x7, x8)
```

Both versions change count 7 from 12 to 13. The old one takes 4 × 5 = 20 cycles and uses the spare register x9; the new one takes 3 × 5 = 15 cycles, a saving of 25%. Each new instruction saves 5 cycles when it replaces a pair, yet the two together save only one instruction here, because the old code computed the address once and both the load and the store used it.

Arkitek counts 7 instructions and 35 cycles for it, because two `Move` instructions set up x7 and x8 and a `Halt` ends the run; the four instructions of the update itself take the 20 cycles above.

<ArkitekReplay input="verify/arkitek/histogram.json" label="Replay the old update in Arkitek" />

> [!REALRUN] On a real machine
>
> The old summing loop and the old histogram update, assembled for 64-bit RISC-V and run under QEMU on Linux, print:
>
> ```text
> sum = 6112
> count[7] = 13
> ```
>
> The GNU assembler accepts the three invented instructions through its `.insn` directive, which builds a word from an opcode and fields. In the custom-0 opcode with funct3 values 0, 1 and 2 it produces 0x00A4860B for `lwx x12, (x9, x10)`, 0x0083930B for `swx x6, (x7, x8)` and 0x0042A38B for `lwpi x7, (x5)+`. A real RISC-V core raises an illegal-instruction exception on these words unless its designer has built them in.

### Cycles against clock period {#break-even}

Fewer cycles help only if the clock period stays the same. The [performance equation](/the-cpu-performance-equation) says that time is cycles times clock period, so a change that shortens the cycle count but stretches the clock can lose.

**Problem.** Suppose the multiplexers added for `lwpi` sit on a critical path and stretch the clock period. By how much can the period grow before the new processor runs the summing loop more slowly than the old one? How much faster is it if the period grows by 10%?

> [!SOLUTION] Show solution
>
> 1. Let $\tau$ be the old clock period and $\tau'$ the new one. The two machines take the same time when
>
>    $$
>    1344\,\tau' = 1600\,\tau .
>    $$
>
> 2. So the break-even period is
>
>    $$
>    \begin{aligned}
>    \frac{\tau'}{\tau} &= \frac{1600}{1344}\\
>    &\approx 1.1905 .
>    \end{aligned}
>    $$
>
>    The period may grow by up to about 19.0% before the new machine loses.
>
> 3. With $\tau' = 1.1\,\tau$ the new loop takes $1344 \times 1.1 = 1478.4$ old cycles of time, so the speedup is
>
>    $$
>    \frac{1600}{1478.4} \approx 1.082 .
>    $$
>
>    The 16% cycle saving shrinks to a 7.6% saving in time, a speedup of 1.08 instead of 1.19.
>
> 4. The histogram update has a larger margin: $20 / 15 \approx 1.333$, so its period could grow by a third. The loop, where the program spends most of its time, decides the matter.

<Quiz id="q7" />

## The verdict, and what pipelining will say {#verdict}

On this processor all three instructions pay for themselves.

| Instruction | New hardware | Cycles | Replaces | Saves |
|:--|:--|:--|:--|:--|
| `lwx` | none | 5 | `add` + `lw`, 10 cycles | 5 cycles |
| `swx` | MuxAB, RZ_enable | 5 | `add` + `sw`, 10 cycles | 5 cycles |
| `lwpi` | MuxMA input 2, MuxC, T6, End | 6 | `lw` + `addi`, 10 cycles | 4 cycles |

The hardware is small, the cycle counts drop, and the code shrinks. Yet the textbook deliberately keeps every instruction to the same five steps, and RISC-V and MIPS left both modes out of their base instruction sets. `swx` keeps RZ fixed for two steps while other values move on, and `lwpi` adds a sixth step and a second register write. On a machine that runs one instruction at a time those are harmless. [Pipelining](/towards-pipelining#ideal-pipeline) overlaps instructions so that every step is busy with a different one, and there an instruction that holds a register, takes an extra step or needs a second write port disturbs every instruction around it.

> [!DEEPER] Going deeper: who did add these modes
>
> Instruction sets that kept these modes pay for them in other ways.
>
> - **x86** has base-plus-scaled-index addressing for loads and stores, and its cores split complex instructions into simpler internal operations, which [superscalar processors](/superscalar-operation) explain.
> - **ARM** has register-offset loads and stores, such as `str x6, [x7, x8]`, and post-indexed loads that update the base register, such as `ldr x7, [x5], #8`. An ARM core therefore needs a third read port or a second write path, or it splits such an instruction internally. The architecture declares the case where the loaded register is also the base unpredictable, the same rule found for `lwpi` above.
> - **MIPS32** has no integer indexed load in its base set. Release 2 has indexed loads for the floating-point registers (`lwxc1`), whose data go to a separate register file, and the DSP extension adds `lwx` for integer registers.
> - **RISC-V** keeps base-plus-offset only. Its custom-0 and custom-1 opcodes exist precisely so that a designer can add instructions like these to one core without colliding with future standard extensions.
>
> In a [microprogrammed control unit](/datapath-and-control#microprogrammed) the cost moves from logic circuits to the control store: each new instruction adds a microroutine of words for its steps after decode, and each new control line widens every word of the store by a bit.

> [!REALRUN] On a real machine
>
> LLVM's assembler accepts the instructions the box above names, and checks the rules it mentions. For AArch64 it encodes `ldr x12, [x9, x10]`, `str x6, [x7, x8]` and `ldr x7, [x5], #8`, and it refuses `ldr x5, [x5], #8` with "unpredictable LDR instruction, writeback base is also a source". For MIPS32 Release 2 it accepts `lwxc1 $f0, $10($9)`, and refuses `lwx $12, $10($9)` with "instruction requires a CPU feature not currently enabled" until the DSP extension is switched on. For x86-64 it encodes `movl (%rbx,%rcx), %eax` and `movl %eax, (%rbx,%rcx)`.

> [!ARKITEK] Practice in Arkitek
> - [Adding an instruction](arkitek:topic/dp-extend) adds parts and a control row to Arkitek's single-cycle datapath and tests the result; one of its recipes is an indexed load, the same idea as `lwx`.
> - [The row of a new instruction](arkitek:exercise/dp11-x-ext-row) asks for the control row of an instruction added to that datapath.
> - [The Datapath lab](arkitek:lab/datapath) lets you set the control by hand and break a signal to see which instruction fails.

## Practice {#practice}

**Problem 1: autodecrement on the three-bus machine.** On the [three-bus processor](/datapath-and-control#three-bus), `Load R21, -(R16)` first subtracts 4 from R16 and then loads the word at the new address into R21. PC holds 0x6A00, R16 holds 0x9000 and R21 holds 9; the word at 0x8FFC is −42 and the word at 0x9000 is 17. Assume the ALU can subtract the constant 4. The postincrement form, `Load R21, (R16)+`, is worked in that chapter.

(a) Write the steps, and give R21, R16 and PC at the end.

(b) The new address leaves the ALU on bus C. A student wants it to go straight to memory, so that the decrement and the read share one step. Why does the three-bus hardware refuse this?

> [!SOLUTION] Show solution
>
> 1. Step 1 fetches the instruction word, which is one memory access, and PC becomes $\text{0x6A00} + 4 = \text{0x6A04}$. Step 2 decodes it.
> 2. Step 3: R16 goes from register-file output A over bus A to the ALU, which subtracts 4, and the difference 0x8FFC returns over bus C into R16.
> 3. Step 4: R16 now holds the new address and gives it over bus A to the memory interface. The word −42 comes back on bus C to input C of the register file and is written into R21.
> 4. So the instruction takes 4 steps and 2 memory accesses, and ends with R21 = −42, R16 = 0x8FFC and PC = 0x6A04.
> 5. (b) A value the ALU puts on bus C arrives only at the end of the step, where a register stores it; a read in the same step needs its address from the start. That is why Add X(R4), R2 formed its address in Temp2 one step before reading. Here R16 needs the new value anyway, so it serves as that register. A merged step would also end with two values for bus C and the one write port: 0x8FFC for R16 and the loaded word for R21.
> 6. Two traps: reading at the old address 0x9000 loads 17, the word the postincrement form would read. And subtracting 1 gives 0x8FFF, the last byte of the word at 0x8FFC, so the decrement must be the operand size, 4.

The same reason, one write per cycle, gave `lwpi` its sixth step on the five-step machine.

**Problem 2: a store with predecrement.** A designer who has already built `lwpi`, with its MuxC, now wants `swpd x6, -(x5)`, which subtracts 4 from x5 and then stores x6 at the new address: the push of a stack that grows downward. Does it need a sixth step or any further hardware? Write its step table, and run it with x5 = 0x7000 and x6 = 31.

> [!SOLUTION] Show solution
>
> 1. Count the needs. Reads: x5 and x6, two. Writes: x5, one. Memory: one write. ALU results: one, because the new value of x5 is also the address. Everything fits the budget, unlike `lwpi`, whose address and new register value differ.
> 2. Encode it like `sw`: x5 in rs1 (port A), x6 in rs2 (port B), and the immediate −4.
> 3. The steps:
>    - T1: fetch.
>    - T2: RA ← [x5] = 0x7000, RB ← [x6] = 31.
>    - T3: RZ ← [RA] + (−4) = 0x6FFC, RM ← [RB] = 31.
>    - T4: write [RM] = 31 at [RZ] = 0x6FFC; RY ← [RZ].
>    - T5: x5 ← [RY] = 0x6FFC, with C_select = 1 so that MuxC names x5.
> 4. The signals are those of a store, plus Y_select = 0, C_select = 1 and RF_write = 1 in T5. No new hardware and no sixth step are needed, and the instruction takes 5 cycles.
> 5. On a slow write of 3 cycles, RZ reloads $[RA] - 4$ at every held edge, and RA still reads the old x5, because x5 is written only in T5. The address stays 0x6FFC, and the store takes 7 cycles.
>
> The sixth step of `lwpi` comes from its second register write. A store that updates its address register writes only that register, so it fits five steps whether it decrements first or increments afterwards; the postincrement store takes its address from RA through MuxMA's input 2, as `lwpi` does.

<Quiz id="q8" />

## Sources {#sources}

- The datapath, its signal names, the step tables and the remark that every instruction is kept to the same number of steps follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th edition, chapter 5; problem 5.15 there asks why the autoincrement load does not fit.
- RISC-V formats and the custom opcode space: *The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA*, RISC-V International.
- ARM's post-indexed and register-offset addressing: *Arm Architecture Reference Manual for A-profile architecture*, Arm Ltd.
