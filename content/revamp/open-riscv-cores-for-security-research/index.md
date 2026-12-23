---
title: "The Open RISC-V Cores Security Research Uses: Ibex, CVA6, Rocket, BOOM, PicoRV32 and More"
slug: "open-riscv-cores-for-security-research"
date: "2026-12-23"
updated: "2026-12-23"
description: "A tour of the open RISC-V cores that hardware-security papers build on, from PicoRV32 and Ibex to CVA6, Rocket, BOOM and XiangShan: how to read a core description, what each core's security features defend, and why a result measured on one core rarely carries over to another."
tags: [hardware-security, riscv, ibex, cva6, rocket, boom, picorv32, xiangshan, open-hardware]
series: "hardware-security"
series_order: 6
teaches: [hws-core-classes-mcu-to-ooo, hws-ibex-security-features, hws-cva6-overview, hws-boom-overview, hws-picorv32-overview, hws-reading-a-core-description]
mentions: [multiple-issue, reorder-buffer]
prerequisites: [riscv-security-extensions-map, instruction-level-parallelism]
merged_from: []
---

Most hardware-security experiments on RISC-V run on a handful of open cores. Their source is public, so a researcher can read the pipeline, simulate it cycle by cycle, inject faults, fuzz it and change it to test a defence. The cores differ widely: one has no pipeline, another speculates out of order, and one name can stand for a 32-bit or a 64-bit design. A paper's result holds for the core and configuration it used.

This chapter introduces those cores, shows how to find a core's security knobs in its description, and times one small loop on several cores. You should know the RISC-V security extensions from [the previous chapter](/riscv-security-extensions-map) and how pipelines overlap instructions from [instruction-level parallelism](/instruction-level-parallelism).

## Three classes of open core {#core-classes}

A core's class decides which attacks a study on it can say anything about.

**Microcontroller cores** run firmware for one device or one job. PicoRV32, Ibex, CV32E40S and the small configurations of VexRiscv belong here. They have short pipelines or none, usually no data cache, little or no branch prediction, and at most two privilege modes, machine (M) and user (U), with physical memory protection (PMP) to keep them apart. With no cache to share and almost no speculation, cache-timing and transient-execution attacks have little to work with, while power, electromagnetic, fault-injection and interrupt-timing attacks apply fully. These cores are often the security processor of a larger chip and hold its keys.

**In-order application cores** run an operating system. Rocket and CVA6 are the open examples. They add caches, a memory management unit (MMU) for virtual memory, the supervisor (S) mode, and branch predictors that fetch down the predicted path. Cache-timing attacks now apply, because processes share the caches. A branch resolves a few stages after it is fetched, so wrong-path instructions have only a short window. Whether a wrong-path load can reach the data cache in that window must be checked in each design's source.

**Out-of-order cores** issue instructions as soon as their operands are ready and use a [reorder buffer](/instruction-level-parallelism#reorder-buffer) to commit them in program order. BOOM and XiangShan are the open examples, and T-Head published the source of its out-of-order C910 core. Many instructions can be in flight behind an unresolved branch, which gives the long transient windows that [Spectre-style attacks](/spectre-bounds-check-bypass) need.

![Three stacked boxes, one per class of core. Microcontroller: PicoRV32, Ibex, CV32E40S, VexRiscv; no data cache, little or no prediction, M and U modes with PMP. In-order application: Rocket and CVA6; caches, MMU, S-mode, branch prediction with a short wrong-path window. Out-of-order: BOOM, XiangShan, T-Head C910; reorder buffer and long transient windows. Below them, bars show which attack families apply: power, electromagnetic and fault attacks span all three classes, cache-timing attacks start at the application class, and transient-execution attacks mainly need the out-of-order class; an in-order core is exposed only if a wrong-path load can reach its cache.](figures/core-classes.svg)

*Figure 1. The three classes of open core and the attack families each class exposes.*


<Quiz id="q1" />

## How to read a core description {#reading-a-core}

Papers name a core in a word or two, and its documentation runs to hundreds of pages. When you meet a core, answer seven questions.

1. **Which instruction set?** The [ISA string](/riscv-security-extensions-map#isa-string) lists it. In `RV32EMCB`, RV32 means 32-bit registers, E is the reduced base with 16 integer registers instead of the 32 of I, M adds multiply and divide, C adds 16-bit compressed instructions and B adds bit manipulation.
2. **Which pipeline?** The number of stages, how many instructions issue per cycle, whether execution is in order, and in which stage a taken branch redirects fetch.
3. **Which memory system?** Caches, their sizes and policies, and whether an MMU exists.
4. **Which privilege modes?** M only, M and U, or M, S and U. PicoRV32 has no privilege modes at all.
5. **Which protection?** Whether PMP exists, how many regions it has, its granularity, and whether it supports [Smepmp](/riscv-security-extensions-map#isolation), the extension that restricts machine mode as well.
6. **Which security hardening?** Features beyond the ISA, such as lockstep, error-correcting codes and data-independent timing.
7. **Which exact version?** The commit of the source, the configuration, and the version of the documentation you read. Feature names and defaults change between releases.

For an open core most answers sit in the [parameters of the top-level module](/reading-rtl-for-security#sv-constructs). Here are those of Ibex at the commit this course pins.

```systemverilog id="ibex-params"
module ibex_top import ibex_pkg::*; import ibex_cheriot_pkg::*; #(
  parameter ibex_pkg::base_isa_e    BaseIsa                      = ibex_pkg::BaseIsaRV32I,
  parameter bit                     PMPEnable                    = 1'b0,
  parameter int unsigned            PMPGranularity               = 0,
  parameter int unsigned            PMPNumRegions                = 4,
  // ...
  parameter bit                     RV32E                        = 1'b0,
  parameter rv32m_e                 RV32M                        = RV32MFast,
  parameter rv32b_e                 RV32B                        = RV32BNone,
  // ...
  parameter bit                     BranchTargetALU              = 1'b0,
  parameter bit                     WritebackStage               = 1'b0,
  parameter bit                     ICache                       = 1'b0,
  parameter bit                     ICacheECC                    = 1'b0,
  parameter bit                     BranchPredictor              = 1'b0,
  // ...
  parameter bit                     SecureIbex                   = 1'b0,
  parameter int unsigned            LockstepOffset               = 1,
  parameter bit                     MemECC                       = SecureIbex,
  parameter int unsigned            MemDataWidth                 = MemECC ? 32 + 7 : 32,
  parameter bit                     ICacheScramble               = 1'b0,
  // ...
  parameter bit                     ICacheTweakInfection         = SecureIbex,
```

Full parameter list: [`ibex_top`](https://github.com/lowRISC/ibex/blob/85b41d552f14f17c3ef7e45d49f92fa216289785/rtl/ibex_top.sv#L15-L45).

Three lessons sit in these lines. First, `PMPEnable` defaults to 0, so a default Ibex has no PMP; with PMP on, the default is 4 regions. Second, the security hardening is one switch, `SecureIbex`, and other parameters follow it: `MemECC` turns on with it and widens each memory word from 32 bits to 39, the 7 extra bits being check bits. Third, `WritebackStage` and `BranchTargetALU` change the timing of every program, so a cycle count means nothing until they are stated.

A paper that reports "Ibex RV32EMCB with the writeback stage and a branch-target ALU" has answered questions 1 and 2; one that says only "Ibex" leaves you to guess.

<Quiz id="q2" />

## Ibex: a small core with security options {#ibex}

Ibex is a 32-bit microcontroller core from lowRISC, written in SystemVerilog under the Apache 2.0 licence, and the main processor of OpenTitan, the open silicon root of trust. It implements the machine and user modes of version 1.12 of the privileged specification.

**Pipeline.** The default Ibex has two stages. Instruction fetch (IF) reads instructions through a prefetch buffer. Instruction decode and execute (ID/EX) decodes, reads the registers, executes and writes the result in one stage. Every instruction spends at least one cycle in each stage, so the best rate is one instruction per cycle (IPC of 1). An instruction that cannot finish in one cycle stalls in ID/EX, and a stall of $X$ cycles means that $X + 1$ cycles pass before the next instruction enters. A third, writeback stage is a build option whose timing the documentation does not yet describe; the stall counts below hold for the two-stage form.

| Instruction | Stall cycles in ID/EX |
|---|---|
| Integer computation, CSR access | 0 |
| Load or store | 1 or more (waits for the memory response) |
| Branch not taken | 0 |
| Branch taken | 2 or more; 1 or more with `BranchTargetALU` |
| Jump | 1 or more |
| Divide or remainder | 37, or 1 for division by zero |

The divide row already shows a timing leak: a division keeps ID/EX busy for 38 cycles by this table, or 37 by the documentation's divider page, unless the divisor is zero, when it takes 2.

**PMP.** When `PMPEnable` is set, Ibex checks accesses against 1 to 16 regions, with a minimum region size of $2^{G+2}$ bytes for granularity $G$, and always includes Smepmp. A load or store leaves the core only if the PMP allows it, because reading a memory-mapped device can have side effects. Instruction fetches go out on the bus regardless, and the PMP error is raised only when the core would use the instruction, so a device whose state changes when read must stay off the instruction bus. Most CSR writes flush the pipeline, so the next fetch is checked against the new PMP settings.

![The two-stage Ibex pipeline. The IF stage with its prefetch buffer feeds the ID/EX stage with the decoder, register file, ALU, multiplier and divider and load-store unit; an optional writeback stage is dashed. The PMP check sits between the load-store unit and the data bus and decides whether a data request goes out; the instruction bus from IF passes beside the PMP unchecked. Tags mark where each security feature acts: data-independent timing and dummy instructions in ID/EX, register-file ECC on the register file, hardened PC in IF, I-cache ECC and scrambling in IF, bus integrity on both buses, and a shadow core in dual-core lockstep beside the whole pipeline.](figures/ibex-pipeline.svg)

*Figure 2. The two-stage Ibex pipeline with its PMP check and the places where the SecureIbex features act.*

**Area.** Riedel and colleagues (lowRISC, a 2025 preprint) synthesised Ibex in FreePDK45, an open 45 nm cell library, and report area in thousands of gate equivalents (kGE), where one gate equivalent is the area of a two-input NAND gate, 0.798 µm² in that library. Their baseline, RV32EMCB with the writeback stage and a branch-target ALU, measures 57.3 kGE, which is about

$$
57.3 \times 1000 \times 0.798\ \mu\text{m}^2 \approx 0.046\ \text{mm}^2.
$$

Adding a 16-region PMP with Smepmp gives 81.4 kGE, an increase of 24.1 kGE or 42.1%. A PMP unit costs nearly half a small core, because every region needs comparators that check every access in parallel. Its comparison with CHERIoT is in [the CHERIoT chapter](/cheriot-for-microcontrollers).

## What each Ibex security feature defends {#ibex-security}

Setting `SecureIbex` turns on a group of countermeasures, several of them enabled at run time by bits of the custom `cpuctrl` CSR. For each one, know which attack it defends against.

| Feature | What it does | Defends against |
|---|---|---|
| Data-independent timing | Branches take the same time taken or not; no early finish for multiply by 0 or 1 or divide by zero | Timing side channels |
| Dummy instruction insertion | Inserts harmless multiplies and divides at random intervals, at most 4, 8, 16 or 32 real instructions apart | Power analysis that aligns traces, and precisely timed fault injection |
| Dual-core lockstep | A shadow core runs the same inputs a cycle or more later; any output mismatch raises a major alert | Fault injection on the core logic |
| Register-file ECC | A second register file, driven by the shadow core, holds check bits for every register | Faults on the register file |
| ICache ECC, tweak infection and scrambling | Check bits on the cache banks; data mixed with its address; optional encryption of the contents | Faults on the instruction cache; reading its contents out |
| Hardened PC | Checks that each fetch address equals the previous one plus the right increment | Faults that make the program counter skip |
| Bus integrity (`MemECC`) | Check bits travel with every instruction and data word; bad load data is not written | Faults on the buses and memories |
| Shadow CSRs | Inverted copies of `mstatus`, `mtvec`, `cpuctrl`, `pmpcfg` and `pmpaddr`, checked continuously | Glitches on the CSRs that hold the security configuration |

Only the first row is about side channels; dummy instructions help against side channels and faults alike, and the rest detect faults. None of them stops power analysis of a cryptographic computation, which needs masking in software or in an accelerator. [Data-independent timing](/timing-as-a-signal-and-cycle-counters#variable-latency) has stated limits: an unaligned load can become two bus accesses, and the instruction cache and the experimental branch predictor make fetch timing vary, so constant-time code should use aligned accesses and run with both off. Shadow CSRs are unused when `SecureIbex` is set, because lockstep already covers those registers.

**How strong is the register-file ECC?** Each 32-bit register has 7 check bits, a 39-bit code word split across the two register files; the check bits are written by the shadow core, so a fault on the data leaves them unchanged. The documentation states that any fault that changes up to 3 bits is detected. A larger fault is missed only if the faulty value has the same 7 check bits as the correct one. The check bits are a linear function of the data, so this depends only on which bits flipped, and exactly one in $2^7$ of all possible changes leaves all 7 check bits the same. The chance is

$$
2^{-7} = \frac{1}{128},
$$

which matches the documentation's statement that 1 out of 128 possible differences, including flipping every bit, goes undetected. Detection is all the feature does: the core raises a major alert and leaves the response to the system.

The OpenHW Group's CV32E40S follows the same approach in a 4-stage core. Its Xsecure features include data-independent timing, dummy instructions (at most 4 to 64 real instructions apart, by a setting), register-file ECC, a hardened PC and hardened CSRs, and bus integrity checks, but no lockstep. It also has PMP with Smepmp and a physical memory attribute unit. Hardened registers cost time: a CSR access to `pmpcfg`, `pmpaddr`, `mseccfg` or `cpuctrl` takes 4 cycles instead of 1. Larmann and colleagues (DATE 2026) built fast, fault-resilient PMP reconfiguration on this core.

<Quiz id="q3" />

## PicoRV32: one instruction at a time {#picorv32}

PicoRV32, by Claire Wolf and released by YosysHQ under the ISC licence, is a size-optimised core written in Verilog. It can be built as RV32E, RV32I, RV32IC, RV32IM or RV32IMC, has an optional interrupt controller of its own design, and is no longer under active development. It has no privilege modes, no PMP, no caches and no pipeline: a state machine takes each instruction through fetch, decode, register read, execute and memory access in turn.

Its documentation gives these costs for the default dual-port register file and a memory that answers within the cycle of the request.

| Instruction | Cycles |
|---|---|
| ALU with an immediate, direct jump (`jal`) | 3 |
| ALU register with register, branch not taken | 3 |
| Load, store, branch taken | 5 |
| Indirect jump (`jalr`) | 6 |
| Shift (default build, no barrel shifter) | 4 to 14, depending on the shift amount |

The average is about 4 cycles per instruction (CPI), which is slow and for some experiments an advantage. Each instruction's cycles are fixed by the state machine: they depend on its type and, for shifts in the default build, on the shift amount, with no cache, predictor or pipeline hazard in between. When an interrupt arrives, the delay until the handler starts depends on which instruction was running, how far it had got and, for a shift, its amount. That is why [the interrupt-latency lab](/lab-interrupt-latency-on-picorv32) of this course uses it: every cycle of a latency difference can be traced to a cause.

**Size, and how to read a size.** The documentation reports 917 lookup tables (LUTs) and 583 registers for the default core on a Xilinx 7-series FPGA, and between 761 and 2019 LUTs from the smallest to the largest configuration. Synthesising the same Verilog with the open Yosys flow for generic 6-input LUTs gives a different picture.

> [!REALRUN] On a real machine
> Yosys maps the default PicoRV32 to 2192 LUTs and 1597 flip-flops. The flip-flop count is 1014 more than the 583 registers of the vendor flow, close to the 1024 bits of the 32-entry register file, which the vendor flow keeps in LUT memory and the generic flow builds from flip-flops and multiplexers.

The same source gives more than twice the LUT count under a different tool flow. Area numbers in papers, whether LUTs or kGE, compare only when the tool flow, the library and what was counted are the same.

<Quiz id="q4" />

## The same loop on three cores {#same-loop}

Security parameters are often counted in cycles: a fault-injection window, the delay from a trigger to a glitch, a latency an attacker measures. To see how much the core changes such a number, time a loop that sums an array.

```asm id="loop-body"
loop: lw   t0, 0(a0)       # load the next word
      add  a1, a1, t0      # add it to the sum
      addi a0, a0, 4       # advance the pointer
      addi a2, a2, -1      # count down
      bne  a2, zero, loop  # repeat while the count is not zero
```

Each core's documentation gives per-instruction costs for memory that answers at once. The CV32E40S adds one cycle when an instruction uses the result of the load just before it, as the `add` does. The program adds the documented costs for an iteration that branches back, for the last one, which falls through, and for 100 iterations.

```python id="loop-model" title="loop_model.py"
# Cycles of one 5-instruction loop, from each core's documented timing.
# Loop: lw t0,0(a0); add a1,a1,t0; addi a0,a0,4; addi a2,a2,-1; bne a2,zero,loop
# Each entry: cycles for lw, add (the load-use penalty included), addi,
# addi, then bne taken and bne not taken. Memory answers at once.
CORES = {
    "Ibex, default":            (2, 1, 1, 1, 3, 1),
    "Ibex, BranchTargetALU=1":  (2, 1, 1, 1, 2, 1),
    "CV32E40S":                 (1, 2, 1, 1, 3, 1),
    "CV32E40S, data-ind. time": (1, 2, 1, 1, 3, 3),
    "PicoRV32":                 (5, 3, 3, 3, 5, 3),
}
N = 100                                     # iterations; the last falls through

print(f"{'core':26}{'taken':>6}{'last':>6}{'total':>7}{'IPC':>7}")
for name, (lw, add, a1, a2, taken, fall) in CORES.items():
    body = lw + add + a1 + a2
    total = (N - 1) * (body + taken) + body + fall
    ipc = 5 * N / total
    print(f"{name:26}{body + taken:6}{body + fall:6}{total:7}{ipc:7.3f}")
```

```text output-of="loop_model"
core                       taken  last  total    IPC
Ibex, default                  8     6    798  0.627
Ibex, BranchTargetALU=1        7     6    699  0.715
CV32E40S                       8     6    798  0.627
CV32E40S, data-ind. time       8     8    800  0.625
PicoRV32                      19    17   1898  0.263
```

Ibex and CV32E40S reach 8 cycles by different routes. Ibex stalls one cycle for the load and two for the taken branch. CV32E40S takes one cycle for the load, one of load-use penalty, and three for a branch taken in its third stage. The branch-target ALU of Ibex computes the target while the main ALU evaluates the condition and saves one cycle per iteration.

The PicoRV32 row can be checked in simulation. The firmware below runs the loop for 10 iterations and for 20, reading the cycle counter around each run, on the PicoRV32 source simulated with Verilator with a memory that answers in the cycle of the request.

```asm id="pico-loop" title="loop.S"
timed:                       # sum s1 words; store the cycles taken
    la    a0, data
    mv    a2, s1
    li    a1, 0
    rdcycle t1
loop: lw   t0, 0(a0)       # load the next word
      add  a1, a1, t0      # add it to the sum
      addi a0, a0, 4       # advance the pointer
      addi a2, a2, -1      # count down
      bne  a2, zero, loop  # repeat while the count is not zero
    rdcycle t2
    sub   t2, t2, t1
    sw    t2, 0(s0)
    ret
```

<details><summary>Full program</summary>

```asm id="pico-loop-full"
# Time one 5-instruction loop on the core: 10 iterations, then 20.
    .section .text.init
    .globl _start
_start:
    li    s0, 0x10000000     # a store here prints the stored word
    li    s1, 10
    jal   ra, timed
    li    s1, 20
    jal   ra, timed
    sw    zero, 4(s0)        # a store to the next word ends the run
1:  j     1b

timed:                       # sum s1 words; store the cycles taken
    la    a0, data
    mv    a2, s1
    li    a1, 0
    rdcycle t1
loop: lw   t0, 0(a0)       # load the next word
      add  a1, a1, t0      # add it to the sum
      addi a0, a0, 4       # advance the pointer
      addi a2, a2, -1      # count down
      bne  a2, zero, loop  # repeat while the count is not zero
    rdcycle t2
    sub   t2, t2, t1
    sw    t2, 0(s0)
    ret

data:                        # 20 words, each 1, kept with the code
    .rept 20
    .word 1
    .endr
```

The testbench gives PicoRV32 a 16 KiB memory; a store to the first output address prints the word, and one to the second stops the run.

```systemverilog id="tb-pico"
// Testbench: PicoRV32 with a memory that answers in the same cycle.
// A store to the output word prints it; one to the next word stops.
/* verilator lint_off PINMISSING */
module tb_pico;
  logic        clk, resetn;
  logic        mem_valid, trap;
  logic [31:0] mem_addr, mem_wdata, mem_rdata;
  logic [3:0]  mem_wstrb;
  logic [31:0] mem [0:4095];
  int          cyc;

  picorv32 cpu (
    .clk, .resetn, .trap, .mem_valid, .mem_ready(mem_valid),
    .mem_addr, .mem_wdata, .mem_wstrb, .mem_rdata,
    .pcpi_wr(1'b0), .pcpi_rd(32'b0), .pcpi_wait(1'b0), .pcpi_ready(1'b0),
    .irq(32'b0)
  );

  assign mem_rdata = mem[mem_addr[13:2]];

  initial begin
    clk = 1'b0;
    resetn = 1'b0;
    cyc = 0;
    $readmemh("firmware.hex", mem);
  end
  always #5 clk = ~clk;

  always @(posedge clk) begin
    cyc <= cyc + 1;
    if (cyc == 4) resetn <= 1'b1;
    if (mem_valid && mem_wstrb != 4'b0) begin
      if (mem_addr == 32'h1000_0000) $display("cycles %0d", mem_wdata);
      else if (mem_addr == 32'h1000_0004) $finish;
      else mem[mem_addr[13:2]] <= mem_wdata;
    end
    if (trap || cyc > 100000) begin
      $display("trap or timeout");
      $finish;
    end
  end
endmodule
```

</details>

```text output-of="pico_loop"
cycles 192
cycles 382
```

Both runs share the fixed costs of reading the counter and of the final iteration, which falls through. The difference is the 10 extra taken iterations, $382 - 192 = 190$ cycles, or 19 cycles per iteration, exactly the documented figure. When documentation and simulation disagree, believe a simulation of the exact source you use.

![Three horizontal timelines on one scale, with ticks marking cycles, for one taken iteration of the loop. Ibex: lw 2 cycles, add 1, addi 1, addi 1, bne 3, total 8. CV32E40S: lw 1, add 2 including the load-use penalty, addi 1, addi 1, bne 3, total 8. PicoRV32: lw 5, add 3, addi 3, addi 3, bne 5, total 19.](figures/loop-timeline.svg)

*Figure 3. One taken iteration of the loop on three cores, cycle by cycle.*

Two consequences follow. First, a window measured in cycles covers different work on different cores: a fault-injection campaign that sweeps 152 cycles after a trigger covers $152 / 8 = 19$ iterations on Ibex and $152 / 19 = 8$ on PicoRV32, so a glitch delay that hits the branch on one core hits a load or nothing useful on another.

Second, the CV32E40S rows show what data-independent timing costs and buys. Without it, a branch costs 3 cycles when taken and 1 when not, so the time of any branch whose direction depends on a secret reveals that direction; in this loop it shows as a last iteration 2 cycles shorter than the others. With it, every branch costs 3 cycles, every iteration takes 8 cycles, and the price is 2 cycles per not-taken branch. The total, 8 cycles per iteration, still reveals how many iterations ran: data-independent timing hides branch directions, and a loop count that depends on a secret still leaks.

**Problem.** An Ibex core is built with `BranchTargetALU` set and runs the loop for 10 iterations from memory that answers at once. How many cycles does the loop take, and what is its IPC?

> [!SOLUTION] Show solution
>
> 1. The first 9 iterations branch back. Each costs the body plus a taken branch with one stall:
>
>    $$
>    2 + 1 + 1 + 1 + 2 = 7 \text{ cycles}.
>    $$
>
> 2. The 10th iteration falls through, and a not-taken branch has no stall:
>
>    $$
>    2 + 1 + 1 + 1 + 1 = 6 \text{ cycles}.
>    $$
>
> 3. The total and the IPC for the 50 instructions are
>
>    $$
>    \begin{aligned}
>    9 \times 7 + 6 &= 69 \text{ cycles},\\
>    \text{IPC} &= 50 / 69 \approx 0.725.
>    \end{aligned}
>    $$

<Quiz id="q5" />

## Application cores: Rocket and CVA6 {#rocket-cva6}

**Rocket** comes from Berkeley's Rocket Chip generator, described in a 2016 technical report by Asanović and colleagues. Rocket Chip, written in Chisel, a hardware construction language embedded in Scala, emits the Verilog of a whole system on chip. Rocket is its 5-stage in-order scalar core for RV32G and RV64G. It has an MMU with page-based virtual memory, a non-blocking data cache, the M, S and U modes, and configurable branch prediction with a branch target buffer, a branch history table and a return address stack. Cache sizes, TLB sizes and the M, A, F and D extensions are parameters, so "Rocket" names a family and a paper must name its configuration. Rocket is a common fuzzing target: DifuzzRTL (Hur and colleagues, IEEE S&P 2021) fuzzed Rocket, BOOM and the OpenRISC core mor1kx against a reference model and found 16 previously unknown bugs in mor1kx, BOOM, Rocket Chip and the Spike reference simulator itself.

**CVA6**, first released as Ariane by ETH Zurich and the University of Bologna and now maintained by the OpenHW Group, is a family of application cores in SystemVerilog. The name CVA6 marks a CORE-V application core with six stages, built as a 32-bit (CV32A6) or a 64-bit (CV64A6) core. Its user manual shows it running embedded Linux, FreeRTOS and Zephyr. The six stages are PC generation (with the branch predictors), instruction fetch, decode, issue, execute and commit. It issues one instruction per cycle in order, but a scoreboard lets functional units finish out of order, so a load waiting on the data cache does not hold up an independent addition. Only the commit stage changes architectural state, and stores wait in a store buffer until they commit. The design document gives a 1-cycle hit time for the instruction cache and 3 cycles for the data cache. Zaruba and Benini (IEEE TVLSI 2019) measured a 64-bit Ariane in GlobalFoundries 22 nm FDSOI running at up to 1.7 GHz.

CVA6's PMP shows why the configuration questions matter. It supports at most 16 entries, and only a granularity of 8 bytes ($G = 1$), so the 4-byte NA4 mode cannot be selected. Ibex defaults to $G = 0$, where a 4-byte region is legal. A firmware PMP setup that protects one 4-byte word works on a default Ibex and cannot be expressed on CVA6.

CVA6 is also common in timing-channel research. Wistoff and colleagues (DATE 2021) added an instruction, `fence.t`, that resets all non-architectural on-core state (caches, predictors, buffers) and pads the switch to a fixed time, so an operating system can make one process's timing independent of the previous one. It removed every on-core timing channel they measured, for 0.4% more area. Clock-glitch studies by Quénéhervé and colleagues corrupted the PMP configuration of CVA6 (DSD 2024) and later compared CVA6, Ibex and VexRiscv (a 2026 paper), and CVA6 received prototype Zicfiss and Zicfilp units for [control-flow integrity](/riscv-security-extensions-map#cfi) (Manoni and colleagues, ISCAS 2026). The [faults against PMP](/faults-against-pmp-and-isolation) chapter covers the glitch studies.

<Quiz id="q6" />

## Out-of-order cores: BOOM and XiangShan {#boom-xiangshan}

**BOOM**, the Berkeley Out-of-Order Machine, is a superscalar out-of-order RV64 core generator in Chisel that replaces a Rocket tile in Rocket Chip and reuses Rocket's components. Its fetch, decode, issue and commit widths are parameters, and so is its branch predictor. The third version, SonicBOOM, was presented by Zhao and colleagues at the CARRV workshop in 2020. It added a TAGE branch predictor, a load-store unit that can perform several loads per cycle and a new data cache. The authors report 6.2 CoreMark/MHz and twice the IPC on SPEC CPU benchmarks of any earlier open out-of-order core. Its documentation divides the pipeline into the 10 conceptual stages of Figure 4; the implementation merges some of them into 7 stages and does not count commit, which happens asynchronously.

![The BOOM pipeline in two rows of stages: fetch with the branch predictor, decode, rename, dispatch, issue queues, then register read, execute with the load-store unit, memory, writeback, and commit from the reorder buffer. A shaded band from the issue queues to writeback marks the transient window, where instructions after a mispredicted branch execute and fill cache lines before the reorder buffer squashes them. A note marks a proposed mitigation, not part of stock BOOM, in which the load-store unit holds speculative refills in a buffer until the load is known to be on the correct path.](figures/boom-pipeline.svg)

*Figure 4. The BOOM pipeline and the transient window that makes it the open target for Spectre research.*

BOOM became the standard open core for transient-execution research because dozens of wrong-path instructions can execute and change the cache before the reorder buffer discards them, its RTL shows each change cycle by cycle, and a defence can be built and measured on the same design.

Gonzalez and colleagues showed this in 2019 (CARRV workshop) on the second version of BOOM. Their threat model was an attacker who runs code on the same core as the victim and can time its own memory accesses. They trained the branch predictor, made a bounds check mispredict, let a wrong-path load bring a secret-dependent cache line into the L1 data cache, and recovered the secret by timing loads after the squash, running the core in FPGA-accelerated simulation. As a mitigation they held the refill data of speculative load misses in a small separate buffer and wrote it into the L1 only once the load was known to be on the correct path. That closes the L1 data-cache channel the attack used; predictor state, the TLB and other shared structures can still carry information, as [transient execution on RISC-V cores](/transient-execution-on-riscv-cores) shows. SonicBOOM's line-fill buffers can be modified in the same way.

Two more points matter. BOOM's first two versions used Rocket's data cache, and SonicBOOM replaced it, so a cache-timing result on the second version may not hold on the third. And fuzzers build on BOOM: SpecDoctor (Hur and colleagues, ACM CCS 2022) searched BOOM and NutShell-Argo for transient-execution bugs, and DejaVuzz (Xu and colleagues, ASPLOS 2025) tested BOOM and XiangShan and reported 5 previously unknown transient-execution vulnerabilities, with 6 CVEs assigned.

**XiangShan** is a high-performance out-of-order RV64 core in Chisel from the Institute of Computing Technology of the Chinese Academy of Sciences and partners, under the Mulan PSL v2 licence. Its generations are named after lakes: Yanqihu, Nanhu and Kunminghu, the current one. Xu and colleagues (MICRO 2022) described the first two generations and the agile development platform behind them.

**Open source and real silicon.** T-Head published the source of its XuanTie C906 (in order) and C910 (out of order) in October 2021. The C906 is the core of the Allwinner D1, and the C910 and its relative the C920 appear in chips such as the TH1520 and SG2042. Gerlach and colleagues (IEEE S&P 2023) evaluated microarchitectural attacks on the C906 and on SiFive's U74 in real boards, and the differential fuzzer RISCover (ACM CCS 2025) found GhostWrite, an instruction bug in the C910 and C920 that lets unprivileged code write to physical memory. Licensed commercial cores without published source can be tested only as black boxes.

<Quiz id="q7" />

## More cores you will meet {#more-cores}

**VexRiscv** is an FPGA-oriented core written in SpinalHDL, a hardware description library embedded in Scala, under the MIT licence. Built from plugins, it yields RV32I cores with optional M, A, F, D and C extensions, from 2 to more than 5 pipeline stages, and optional caches and MMU; its README reports 1.44 DMIPS/MHz with nearly all features on. Its `PmpPlugin` follows version 1.12 of the privileged specification without Smepmp, and a smaller `PmpPluginNapot` supports only NAPOT regions.

**CV32E40P** is the 4-stage ancestor of CV32E40S. Its manual states that it no longer supports atomics, user mode or PMP, so it cannot isolate an application from firmware.

**SHAKTI** is a family of cores from IIT Madras written in Bluespec SystemVerilog under a BSD licence and named by class. The E-class is a 3-stage in-order microcontroller core; the C-class is a 64-bit in-order core with Sv39 virtual memory that runs Linux and seL4. Its sources disagree on the C-class pipeline, 6 stages in the user manual and overview and 5 on the tape-out page, so cite the one that matches the design you used.

**OpenTitan Earl Grey**, a whole root-of-trust chip with Ibex as its main processor, puts the core in proportion. Riedel and colleagues report 2190 kGE of logic for Earl Grey; with their baseline Ibex in place of the original core the total becomes 2061 kGE, of which Ibex is $57.3 / 2061 \approx 2.8\%$, while 63% goes to security peripherals such as the big-number accelerator and the Keccak engine. The [OpenTitan case study](/case-study-opentitan) looks at the rest of that attack surface.

## The comparison table {#comparison}

| Core | ISA | Pipeline | Issue | Order | Caches, MMU | Privilege, PMP | Language, licence | Used in security work for |
|---|---|---|---|---|---|---|---|---|
| PicoRV32 | RV32E or I, optional M, C | none (about 4 CPI) | 1 (multi-cycle) | in order | none | none | Verilog, ISC | interrupt-latency labs, formal checking |
| Ibex | RV32I or E, optional M, B; C | 2, optional 3rd | 1 | in order | optional I-cache, no MMU | M, U; optional PMP, 1-16 regions, Smepmp | SystemVerilog, Apache 2.0 | OpenTitan, PMP glitches, PMP and CHERIoT area |
| CV32E40S | RV32I or E, optional M, B; C | 4 | 1 | in order | none | M, U; PMP with Smepmp, PMA | SystemVerilog, Solderpad | fault-resilient PMP reconfiguration |
| VexRiscv | RV32I, optional M, A, F, D, C | 2 to 5+ | 1 | in order | optional | plugin PMP without Smepmp | SpinalHDL, MIT | clock-glitch studies of PMP |
| Rocket | RV32G or RV64G | 5 | 1 (scalar) | in order | L1 caches, Sv39 MMU | M, S, U; PMP | Chisel, BSD and Apache 2.0 | fuzzing, accelerators |
| CVA6 | 32- or 64-bit, many options | 6 | 1 | in-order issue, out-of-order writeback | L1 caches, optional MMU | M, S, U; up to 16 PMP entries, 8-byte grain, no Smepmp | SystemVerilog, Solderpad | timing channels (`fence.t`), PMP glitches, CFI units |
| BOOM | RV64GC | 10 conceptual, 7 built | configurable (superscalar) | out of order | L1 caches, MMU | M, S, U; PMP | Chisel, BSD | Spectre, transient-execution fuzzing |
| XiangShan | RV64GC and more | deep | wide (superscalar) | out of order | full hierarchy, MMU | M, S, U; PMP | Chisel, Mulan PSL v2 | transient-execution fuzzing |

The rows give documented defaults and ranges; a paper's configuration overrides them.

## Choosing a core for an experiment {#choosing}

Start from what the experiment needs and rule cores out.

- **A PMP experiment** can use Ibex with `PMPEnable` set, CV32E40S, or CVA6 (with its 8-byte grain); **a Smepmp experiment** needs Ibex or CV32E40S, because CVA6 and VexRiscv do not implement Smepmp, and PicoRV32 and CV32E40P have no PMP.
- **A fault countermeasure** to compare against built-in ones suggests Ibex with `SecureIbex` (lockstep, ECC, dummy instructions) or CV32E40S (ECC, hardened CSRs, no lockstep).
- **A timing or latency lab** wants cycles that can be explained, which favours PicoRV32 or a two-stage Ibex without the cache.
- **Cache-timing or operating-system work** needs caches, an MMU and S-mode: Rocket or CVA6.
- **Transient execution** needs an out-of-order core: BOOM or XiangShan.

Then record the seven answers from [reading a core description](#reading-a-core) for the configuration you built, so that others can repeat the result and tell whether it transfers.

**Problem.** A paper reports that a glitch 38 cycles after a trigger skips a `bne` of the loop above on a default two-stage Ibex. The trigger fires in the first cycle of the first `lw`, counted as cycle 0, and the loop repeats with no gaps. Which instruction does the same 38-cycle delay hit on PicoRV32?

> [!SOLUTION] Show solution
>
> 1. On Ibex an iteration takes 8 cycles: `lw` in cycles 0 and 1 of the iteration, `add`, `addi` and `addi` in cycles 2, 3 and 4, and `bne` in cycles 5 to 7. Cycle 38 is
>
>    $$
>    38 = 4 \times 8 + 6,
>    $$
>
>    cycle 6 of the fifth iteration, which is inside the `bne`, as the paper reports.
>
> 2. On PicoRV32 an iteration takes 19 cycles, and
>
>    $$
>    38 = 2 \times 19 + 0,
>    $$
>
>    so cycle 38 is the first cycle of the third iteration, the first cycle of its `lw`.
>
> 3. The same delay therefore hits a load on PicoRV32 instead of a branch, in a different iteration. The paper's success rate says nothing about PicoRV32 until the campaign is repeated there with a delay chosen for that core.

<Quiz id="q8" />

[The next chapter](/cortex-m-exceptions-and-mpu) compares Arm Cortex-M with RISC-V.

## Sources {#sources}

- lowRISC, *Ibex Documentation* (commit 85b41d5); OpenHW Group, *CV32E40S*, *CV32E40P* and *CVA6* user manuals and the CVA6 design document; READMEs of PicoRV32, VexRiscv and XiangShan; SHAKTI documentation.
- Asanović et al., *The Rocket Chip Generator*, UC Berkeley report, 2016. Zhao et al., "SonicBOOM", CARRV 2020. Gonzalez et al., "Replicating and Mitigating Spectre Attacks on an Open Source RISC-V Microarchitecture", CARRV 2019.
- Zaruba and Benini, IEEE TVLSI 2019. Xu et al., MICRO 2022. Wistoff et al., DATE 2021.
- Hur et al., "DifuzzRTL", IEEE S&P 2021, and "SpecDoctor", ACM CCS 2022. Xu et al., "DejaVuzz", ASPLOS 2025.
- Gerlach et al., "A Security RISC", IEEE S&P 2023. Thomas et al., "RISCover", ACM CCS 2025.
- Riedel et al., "Area Comparison of CHERIoT and PMP in Ibex", arXiv:2505.08541, 2025.
