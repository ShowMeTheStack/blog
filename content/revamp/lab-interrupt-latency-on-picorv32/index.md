---
title: "Lab: Measuring Interrupt Latency on a Small RISC-V Core in RTL Simulation"
slug: "lab-interrupt-latency-on-picorv32"
date: "2026-12-24"
updated: "2026-12-24"
description: "A lab on the PicoRV32 core in cycle-accurate simulation: fire one interrupt at every cycle of a short program, watch each instruction leave a sawtooth in the latency, see a secret shift amount and a branch balanced to the cycle leak through it, and add a padding unit that removes the leak at a measured cost."
tags: [hardware-security, interrupt-latency, nemesis, picorv32, verilator, rtl-simulation, side-channel, interrupt-padding]
series: "hardware-security"
series_order: 102
teaches: [hws-lab-latency-measurement-rtl, hws-sawtooth-latency-pattern, hws-balanced-branch-leak]
mentions: [hws-nemesis-mechanism, hws-verilator-flow, hws-interrupt-padding]
prerequisites: [defending-against-interrupt-attacks, verilator-and-iverilog-for-security-labs]
merged_from: []
---

[Interrupt latency as a side channel](/interrupt-latency-side-channels) explained Nemesis with a model: a simple core finishes the instruction it is executing before it takes an interrupt, so the time until the first handler instruction tells an attacker how many cycles that instruction still had to run. [The defence chapter](/defending-against-interrupt-attacks) answered with padding, which makes every interrupt take the same time. This lab puts both ideas on real hardware description code. A small open RISC-V core, PicoRV32, runs the lab's firmware in a cycle-accurate simulation, and a testbench fires one interrupt at every cycle of a short program and records how long the core takes to reach its handler.

Four results come out of the same setup. Every instruction leaves a sawtooth in the latencies whose width is the instruction's cycle count. A shift by a secret amount moves the latency by a number of cycles that depends on the secret. A branch whose two paths take exactly the same total time still gives different latencies for the two values of the secret. Finally, a small padding unit added to the design makes the latency identical for both secrets, and the lab measures what that costs.

Everything here is a simulation of the lab's own design. There is no board, no clock jitter, and the attacker knows the exact cycle of every event. That makes every number exact and repeatable, and it is also the lab's main limit, which the last section discusses.

**Prerequisites:** [Nemesis and interrupt latency](/interrupt-latency-side-channels) for the attack, [padding](/defending-against-interrupt-attacks#entry-padding) for the defence, and [the Verilator chapter](/verilator-and-iverilog-for-security-labs#verilator-flow) for how a Verilog design becomes a C++ simulator driven by a testbench.

## The lab setup {#setup}

Figure 1 shows the three parts. The design is PicoRV32 ([introduced with the other open cores](/open-riscv-cores-for-security-research#picorv32)), taken from its repository at a fixed commit, built with its interrupt logic and its hardware divider and without its multiplier. Around the core sits a 16 KiB RAM that answers a request in the same cycle, which is the memory PicoRV32's documentation assumes when it lists cycle counts, and two read-only words at address 0x20000000 that hand the firmware a secret and the number of the program to run. A padding unit, switched off for the first three results, sits on the bus between the two.

![Three stacked boxes. Top: the firmware, RV32IM assembly with the victims and the handler, turned into a hex image that is loaded into the RAM. Middle: the design that Verilator turns into C++, with the PicoRV32 core and its custom IRQ logic, a RAM with zero wait states, the padding unit that can hold the handler's first fetch, and the input words for the secret and the scenario. Bottom: the C++ testbench, which runs one simulation from reset per offset d, pulses an IRQ line at START plus d, watches the bus for the START, END and q0 stores, and computes the latency. One arrow carries the IRQ pulse, T and the secret into the design; another carries the bus activity back.](figures/setup.svg)

*Figure 1. The lab. The firmware runs on the simulated core; the testbench decides when the interrupt arrives and reads every bus transfer.*

The firmware is RV32IM assembly. It is assembled with the RISC-V GNU toolchain for `-march=rv32im`, without a C library, linked so that its first instruction sits at address 0 where PicoRV32 starts, and converted into a text file with one 32-bit word per line, which the design reads into its RAM with `$readmemh`. Verilator compiles the design, the PicoRV32 source and the C++ testbench into one simulator program (`verilator --cc --exe --build`). That program runs the whole experiment and prints the tables shown in this chapter.

The firmware tells the testbench where things happen by storing to three marker words, the first at address 0x10000000 and the other two right after it. The first marks START, the moment just before the code under test begins; the second carries a value from the interrupt handler; the third marks END. The measurements use these definitions:

- **Cycle $n$** is the $n$-th rising clock edge of the simulation.
- **START** is the cycle in which the store to the START marker completes on the bus.
- **The offset $d$** places the interrupt: the testbench holds one IRQ line high for exactly one cycle, cycle START $+ d$.
- **The latency $L$** is the cycle in which the core fetches the first handler instruction minus the cycle of the IRQ pulse.

Van Bulck, Piessens and Strackx, who described Nemesis at ACM CCS in 2018, define interrupt latency as the number of clock cycles between the arrival of the interrupt request and the execution of the first instruction of the handler. The lab stops the clock at the fetch of that instruction instead. On this core the first handler instruction always executes a fixed number of cycles after its fetch, so the two definitions differ by a constant and show the same differences.

Each offset is a fresh simulation from reset. The firmware does the same thing on every run until the interrupt arrives, so the runs differ only in where the interrupt lands.

## How PicoRV32 takes an interrupt {#picorv32-irq}

PicoRV32 does not implement the standard RISC-V interrupt mechanism of the privileged specification, with its `mtvec`, `mepc` and `mcause` registers and its [trap causes](/riscv-trap-causes). Its README says so and describes a small custom scheme instead.

- The core has 32 interrupt inputs. The first three can also be raised inside the core: by its countdown timer, by `EBREAK`, `ECALL` or an illegal instruction, and by a misaligned memory access.
- Every input is latched by default: a pulse that is high for a single cycle marks the interrupt as pending until the handler is called.
- The handler starts at a fixed address, `PROGADDR_IRQ`, which is 0x10 by default.
- Four extra registers, q0 to q3, serve the handler. On entry q0 holds the address where the program will resume and q1 a bitmask of the interrupts to serve.
- Six custom instructions under the `custom0` opcode manage the scheme: `getq` and `setq` copy between q-registers and ordinary registers, `retirq` returns, `maskirq` writes the mask register, `waitirq` sleeps until an interrupt is pending, and `timer` loads the countdown timer. The core starts with every interrupt masked.

The assembler does not know these instructions, so the firmware writes the two it needs, `getq a0, q0` and `maskirq x0, x0`, with the generic `.insn` directive.

The decision to take an interrupt is made in one place of the core's state machine, in the state that fetches and decodes the next instruction:

```verilog id="pico-irq-entry"
				if (ENABLE_IRQ && ((decoder_trigger && !irq_active && !irq_delay && |(irq_pending & ~irq_mask)) || irq_state)) begin
					irq_state <=
						irq_state == 2'b00 ? 2'b01 :
						irq_state == 2'b01 ? 2'b10 : 2'b00;
```

Source: [the interrupt decision in `picorv32.v`](https://github.com/YosysHQ/picorv32/blob/ef203c2b0a3fb793280f5114941416c425c5b461/picorv32.v#L1538-L1541).

`decoder_trigger` is high when the next instruction word has arrived and the core is about to launch it, which is the boundary between two instructions. `irq_active` is set while a handler runs. `irq_delay` is set when an instruction is launched while a handler is active, which guarantees that after `retirq` at least one instruction of the program runs before the next interrupt is taken. The last term asks whether an unmasked interrupt is pending. When all of this holds, the core does not launch the next instruction. `irq_state` leaves its idle value 0 and passes through two entry states instead: in the first the core loads the handler address and writes the return address into q0, in the second it writes the pending mask into q1, and then it fetches the handler's first instruction.

The test is evaluated only at an instruction boundary. An interrupt that arrives while an instruction is executing waits until that instruction has finished, which is exactly the behaviour Nemesis relies on. Figure 2 shows one run with the interrupt pulse two cycles before the end of a 40-cycle divide.

![A waveform of six signals over eleven clock cycles, drawn at 10 ns per cycle. After the IRQ pulse, irq_pending is set one cycle later, in the same cycle as the divider's done signal pcpi_div_ready. decoder_trigger rises two cycles after that, when the core could launch the next instruction. irq_state then shows its two entry states, and the handler fetch follows, six cycles after the IRQ pulse.](figures/entry-wave.svg)

*Figure 2. Interrupt entry for an IRQ that arrives two cycles before the divide ends. Each 10 ns step is one clock cycle, and a value drawn in a step is the value at that cycle's rising edge.*

`irq_pending` is a bitmask with one bit per interrupt line. The testbench drives line 4, clear of lines 0 to 2, which the core raises itself. The pending value is therefore bit 4 alone, 0x10, and it equals the handler address only by coincidence. The pulse is at 30 ns and the handler fetch at 90 ns, so this run has a latency of 6 cycles, and they split into two parts. The divide still needs 2 cycles after the IRQ cycle (the edges at 40 and 50 ns). The boundary edge at 60 ns is the first at which the core may decide; it is followed by the edges of the two entry states and the fetch, which makes 4 cycles. If the interrupt had arrived in the last cycle of the divide, only those 4 would remain. Writing $r$ for the number of cycles the interrupted instruction still needs after the IRQ cycle, the prediction for this core and this memory is

$$
\begin{aligned}
L &= L_0 + r, \qquad L_0 = 4,\\
0 &\le r \le \mathrm{CPI} - 1,
\end{aligned}
$$

where CPI is the instruction's cycle count. The README lists those counts for a core with its default dual-ported register file and a memory that answers within one cycle:

| Instruction class | Cycles |
|---|---:|
| direct jump (`jal`), ALU with immediate or register, branch not taken | 3 |
| load, store, branch taken | 5 |
| indirect jump (`jalr`) | 6 |
| shift (no barrel shifter) | 4 to 14 |
| `DIV`, `DIVU`, `REM`, `REMU` with the divider | 40 |
| `MUL` with the multiplier | 40 |
| `MULH`, `MULHSU`, `MULHU` with the multiplier | 72 |

The lab's design leaves the multiplier out, so its slowest instruction is the 40-cycle divide. The $r$ here starts counting after the IRQ cycle, so it is one less than the $r = t_2 - t_1$ of the [defence chapter's model](/defending-against-interrupt-attacks#leaky-check), which counts the IRQ cycle as well. That one cycle is the same for every interrupt, so it changes no difference between them. The next sections test the prediction against every offset.

> [!DEEPER] Going deeper
> The `irq_delay` rule matters for attacks that interrupt a victim after every instruction. Because one instruction always runs after `retirq`, a handler that returns and is interrupted again at once advances the victim by exactly one instruction, which is the basis of [single-stepping](/single-stepping-enclaves-and-mcus). Cores that implement the privileged specification also take interrupts at instruction boundaries, but a pipelined core may discard instructions that were already in flight behind the interrupted one and restart them after the handler, so its latency depends on more than the remaining cycles of one instruction. Those cores have to be measured; the formula above belongs to PicoRV32.

<Quiz id="q1" />

## The firmware and the testbench {#firmware}

The firmware begins with the handler and the first victim. The `START` macro stores the address of the next instruction to the START marker, so the testbench also learns where the code under test begins.

```asm id="fw-victim0"
        .macro START
        la   t5, 9f
        sw   t5, 0(t6)          # START marker
9:
        .endm

        .section .text.init
        .globl _start
_start: j    reset

        .org 0x10               # PROGADDR_IRQ
isr:    GETQ_A0_Q0              # a0 = q0, the address where the program resumes
        sw   a0, 4(t6)          # report q0
1:      j    1b

mix:                            # the mix (scenario 0): one instruction of each class
        START
        add  a0, a0, a2         # ALU, 3 cycles
        lw   a3, 0(s0)          # load, 5 cycles
        sll  a0, a0, a2         # shift by 8
        div  a4, a0, a5         # divide, 40 cycles
        sw   a4, 4(s0)          # store, 5 cycles
        beq  zero, zero, 2f     # taken branch, 5 cycles
        nop
2:      sw   zero, 8(t6)        # END marker
3:      j    3b
```

The handler copies q0 into `a0`, reports it through the second marker word, and stops in a loop. It does not return, because each run measures a single interrupt. The first program, called the mix here, runs one instruction of each class: an `add`, a load, a shift by 8, a divide, a store, a taken branch, the END store and the final jump to itself.

The testbench's core is the function that simulates one run:

```cpp id="tb-run"
// one simulation from reset; d = 0 means no IRQ; pad is the padding unit's target T (0 = off)
static Run run(unsigned scen, unsigned secret, long d, unsigned pad, VerilatedVcdC *vcd = nullptr) {
  Vtop t;
  Run r;
  open_trace(t, vcd);
  t.scenario = scen; t.secret = secret; t.pad_to = pad; t.irq_pulse = 0;
  for (long n = 0; n < 3000; n++) {
    t.resetn = n >= 10;
    bool fire = d > 0 && r.start >= 0 && n == r.start + d;
    t.irq_pulse = fire;                              // a one-cycle pulse on IRQ line 4
    if (fire) r.irq = n;
    t.clk = 0; t.eval();                             // the signals below belong to edge n
    dump_edge(vcd, n, r.start, d);
    if (t.bus_fire) {
      unsigned a = t.bus_addr;
      if (t.handler_fetch && r.isr < 0) r.isr = n;
      if (t.bus_wstrb && a == MARK) { r.start = n; r.first = t.bus_wdata; }
      if (t.bus_wstrb && a == MARK + 4) { r.q0 = t.bus_wdata; break; }
      if (t.bus_wstrb && a == MARK + 8 && r.end < 0) { r.end = n; if (d == 0) break; }
    }
    t.clk = 1; t.eval();                             // rising edge n
  }
  close_trace(t, vcd);
  return r;
}
```

Each loop iteration is one clock cycle. The testbench sets the inputs, evaluates the design with the clock low, reads the bus signals that belong to the coming rising edge, and then raises the clock. `bus_fire` is high when the core and the memory complete a transfer at that edge, and `handler_fetch` is high when that transfer fetches the handler's first instruction. The pulse goes out at cycle START $+ d$, and the latency is `r.isr - r.irq`. The `dump_edge` call writes a waveform for the run in Figure 2 and does nothing in the other runs.

<details><summary>Full program</summary>

```asm id="fw-full" title="lab.S"
# lab.S: firmware for the interrupt-latency lab (RV32IM plus PicoRV32's custom IRQ instructions).
# PicoRV32 starts at address 0 and enters the interrupt handler at 0x10.
# Stores the testbench watches: 0x1000_0000 START (the data is the address of the first victim instruction),
# 0x1000_0004 the handler reports q0, 0x1000_0008 END. Inputs: 0x2000_0000 secret, 0x2000_0004 scenario.
#define GETQ_A0_Q0   .insn r 0x0B, 0, 0, a0, x0, x0   /* getq a0, q0    */
#define MASKIRQ_ZERO .insn r 0x0B, 0, 3, x0, x0, x0   /* maskirq x0, x0 */

        .macro START
        la   t5, 9f
        sw   t5, 0(t6)          # START marker
9:
        .endm

        .section .text.init
        .globl _start
_start: j    reset

        .org 0x10               # PROGADDR_IRQ
isr:    GETQ_A0_Q0              # a0 = q0, the address where the program resumes
        sw   a0, 4(t6)          # report q0
1:      j    1b

mix:                            # the mix (scenario 0): one instruction of each class
        START
        add  a0, a0, a2         # ALU, 3 cycles
        lw   a3, 0(s0)          # load, 5 cycles
        sll  a0, a0, a2         # shift by 8
        div  a4, a0, a5         # divide, 40 cycles
        sw   a4, 4(s0)          # store, 5 cycles
        beq  zero, zero, 2f     # taken branch, 5 cycles
        nop
2:      sw   zero, 8(t6)        # END marker
3:      j    3b

shift:                          # the shift (scenario 1): shift by a secret amount
        START
        sll  a0, a0, a1
        sw   zero, 8(t6)        # END marker
4:      j    4b

branch:                         # the branch (scenario 2): balanced in total time
        START
        beqz a1, zero_path      # taken (secret 0): 5 cycles; not taken: 3
one_path:
        lw   a3, 0(s0)          # 5
        add  a0, a0, a0         # 3
        j    join               # 3
zero_path:
        add  a0, a0, a0         # 3
        add  a0, a0, a0         # 3
        add  a0, a0, a0         # 3
join:   sw   zero, 8(t6)        # END marker
5:      j    5b

reset:  li   t6, 0x10000000     # marker base
        li   s0, 0x3000         # a small data area
        li   t0, 0x20000000
        lw   a1, 0(t0)          # a1 = secret
        lw   t1, 4(t0)          # t1 = scenario
        li   a0, 1
        li   a2, 8
        li   a5, 3
        MASKIRQ_ZERO            # unmask every IRQ line
        beqz t1, mix
        li   t2, 1
        beq  t1, t2, shift
        j    branch
```

```systemverilog id="top-full" title="top.sv"
// top.sv: PicoRV32 (IRQs and the divider on), 16 KiB of memory that answers in the same cycle, two input words
// (secret, scenario) and a padding unit that can hold the handler's first fetch until a fixed time after the IRQ.
`timescale 1 ns / 1 ps
module top (
    input  logic        clk,
    input  logic        resetn,
    input  logic        irq_pulse,  // IRQ line 4, driven by the testbench
    input  logic [31:0] secret,     // read by the firmware at 0x2000_0000
    input  logic [31:0] scenario,   // read by the firmware at 0x2000_0004
    input  logic [7:0]  pad_to,     // 0: padding off; T: the handler starts T cycles after the IRQ
    output logic        bus_fire,   // a memory handshake happens at this clock edge
    output logic        bus_instr,
    output logic [31:0] bus_addr,
    output logic [31:0] bus_wdata,
    output logic [3:0]  bus_wstrb,
    output logic        handler_fetch  // the core fetches the handler's first instruction at this edge
);
  logic        mem_valid, mem_instr, mem_ready;
  logic [31:0] mem_addr, mem_wdata, mem_rdata;
  logic [3:0]  mem_wstrb;
  logic [31:0] ram [0:4095];
  initial $readmemh("firmware.hex", ram);

  // padding unit: count the cycles since the IRQ and stall the fetch at 0x10 until pad_to cycles have passed
  logic       armed;
  logic [7:0] since;
  always_ff @(posedge clk)
    if (!resetn) begin
      armed <= 1'b0;
      since <= 8'd0;
    end else if (!armed && irq_pulse) begin
      armed <= 1'b1;
      since <= 8'd1;
    end else if (armed && since != 8'hff) begin
      since <= since + 8'd1;
    end
  logic hold;
  assign hold = armed && mem_instr && mem_addr == 32'h10 && since < pad_to;

  assign mem_ready = mem_valid && !hold;    // zero wait states unless the padding unit holds the fetch
  always_comb begin
    if (mem_addr == 32'h2000_0000)      mem_rdata = secret;
    else if (mem_addr == 32'h2000_0004) mem_rdata = scenario;
    else                                mem_rdata = ram[mem_addr[13:2]];
  end
  always_ff @(posedge clk)
    if (mem_valid && mem_ready && mem_addr < 32'h0000_4000)
      for (int b = 0; b < 4; b++)
        if (mem_wstrb[b]) ram[mem_addr[13:2]][8*b +: 8] <= mem_wdata[8*b +: 8];

  assign bus_fire  = mem_valid && mem_ready;
  assign bus_instr = mem_instr;
  assign bus_addr  = mem_addr;
  assign bus_wdata = mem_wdata;
  assign bus_wstrb = mem_wstrb;
  assign handler_fetch = bus_fire && mem_instr && mem_addr == 32'h10;

  // the core's other outputs (trap, eoi, look-ahead bus, PCPI, trace) are not used in this lab
  /* verilator lint_off PINCONNECTEMPTY */
  picorv32 #(.ENABLE_IRQ(1), .ENABLE_DIV(1),
             .PROGADDR_RESET(32'h0), .PROGADDR_IRQ(32'h10)) cpu (
    .clk(clk), .resetn(resetn), .trap(),
    .mem_valid(mem_valid), .mem_instr(mem_instr), .mem_ready(mem_ready),
    .mem_addr(mem_addr), .mem_wdata(mem_wdata), .mem_wstrb(mem_wstrb), .mem_rdata(mem_rdata),
    .mem_la_read(), .mem_la_write(), .mem_la_addr(), .mem_la_wdata(), .mem_la_wstrb(),
    .pcpi_valid(), .pcpi_insn(), .pcpi_rs1(), .pcpi_rs2(),
    .pcpi_wr(1'b0), .pcpi_rd(32'h0), .pcpi_wait(1'b0), .pcpi_ready(1'b0),
    .irq({27'd0, irq_pulse, 4'd0}), .eoi(), .trace_valid(), .trace_data());
  /* verilator lint_on PINCONNECTEMPTY */
endmodule
```

```cpp id="tb-full" title="tb_lab.cpp"
// tb_lab.cpp: fires one IRQ at each cycle offset d after the START store, measures the interrupt latency and
// writes the per-offset results to CSV files. Cycle n is the n-th rising clock edge. The latency L is the cycle
// of the handler's first fetch (address 0x10) minus the cycle of the IRQ pulse. Every run starts from reset,
// so nothing carries over between offsets.
#include "Vtop.h"
#include "verilated.h"
#include <cstdio>
#include <cstring>
#include <vector>
#if VM_TRACE
#include "verilated_vcd_c.h"
static void open_trace(Vtop &t, VerilatedVcdC *v) {
  if (v) { t.trace(v, 99); v->set_time_resolution("1ns"); v->open("entry.vcd"); }
}
static void dump_edge(VerilatedVcdC *v, long n, long start, long d) {   // from 3 cycles before the IRQ, 10 ns a cycle
  if (v && start >= 0 && n >= start + d - 3) v->dump(static_cast<uint64_t>(10 * (n - (start + d - 3))));
}
static void close_trace(Vtop &t, VerilatedVcdC *v) { t.final(); if (v) v->close(); }
#else
struct VerilatedVcdC;
static void open_trace(Vtop &, VerilatedVcdC *) {}
static void dump_edge(VerilatedVcdC *, long, long, long) {}
static void close_trace(Vtop &t, VerilatedVcdC *) { t.final(); }
#endif

static const unsigned MARK = 0x10000000u;   // START at MARK, the handler's q0 report at MARK + 4, END at MARK + 8
struct Run { long start = -1, irq = -1, isr = -1, end = -1; unsigned first = 0, q0 = 0; };

// one simulation from reset; d = 0 means no IRQ; pad is the padding unit's target T (0 = off)
static Run run(unsigned scen, unsigned secret, long d, unsigned pad, VerilatedVcdC *vcd = nullptr) {
  Vtop t;
  Run r;
  open_trace(t, vcd);
  t.scenario = scen; t.secret = secret; t.pad_to = pad; t.irq_pulse = 0;
  for (long n = 0; n < 3000; n++) {
    t.resetn = n >= 10;
    bool fire = d > 0 && r.start >= 0 && n == r.start + d;
    t.irq_pulse = fire;                              // a one-cycle pulse on IRQ line 4
    if (fire) r.irq = n;
    t.clk = 0; t.eval();                             // the signals below belong to edge n
    dump_edge(vcd, n, r.start, d);
    if (t.bus_fire) {
      unsigned a = t.bus_addr;
      if (t.handler_fetch && r.isr < 0) r.isr = n;
      if (t.bus_wstrb && a == MARK) { r.start = n; r.first = t.bus_wdata; }
      if (t.bus_wstrb && a == MARK + 4) { r.q0 = t.bus_wdata; break; }
      if (t.bus_wstrb && a == MARK + 8 && r.end < 0) { r.end = n; if (d == 0) break; }
    }
    t.clk = 1; t.eval();                             // rising edge n
  }
  close_trace(t, vcd);
  return r;
}

static long latency(unsigned scen, unsigned secret, long d, unsigned pad) {
  Run r = run(scen, secret, d, pad);
  return r.isr - r.irq;
}

// the firmware image, to name the interrupted instructions
static std::vector<unsigned> image;
static const char *name_at(unsigned pc) {
  unsigned w = pc / 4 < image.size() ? image[pc / 4] : 0;
  unsigned op = w & 0x7f, f3 = (w >> 12) & 7, f7 = w >> 25, rd = (w >> 7) & 31;
  if (op == 0x33 && f7 == 1 && f3 == 4) return "div";
  if (op == 0x33 && f7 == 0 && f3 == 0) return "add";
  if (op == 0x33 && f7 == 0 && f3 == 1) return "sll";
  if (op == 0x03 && f3 == 2) return "lw";
  if (op == 0x23 && f3 == 2) return "sw";
  if (op == 0x63 && f3 == 0) return "beq";
  if (op == 0x6f) return rd == 0 ? "j" : "jal";
  return "?";
}

static FILE *csv(const char *name, const char *header) {
  FILE *f = fopen(name, "w");
  if (f) fprintf(f, "%s\n", header);
  return f;
}

struct Tooth { unsigned pc; long lo, hi, lmax, lmin; };

static long sawtooth(long dmax) {
  printf("== the mix: one IRQ at each offset d = 1..%ld\n", dmax);
  printf("pc      instr  d range  width  L max  L min\n");
  std::vector<long> L(dmax + 1);
  std::vector<unsigned> q(dmax + 1);
  FILE *f = csv("sawtooth.csv", "d,latency,q0");
  for (long d = 1; d <= dmax; d++) {
    Run r = run(0, 0, d, 0);
    L[d] = r.isr - r.irq; q[d] = r.q0;
    if (f) fprintf(f, "%ld,%ld,0x%04x\n", d, L[d], q[d]);
  }
  if (f) fclose(f);
  // a new tooth starts where q0 changes or the latency rises; its instruction starts at the previous q0
  std::vector<Tooth> teeth;
  unsigned pc = run(0, 0, 0, 0).first;
  for (long d = 1; d <= dmax; d++) {
    if (d == 1 || q[d] != q[d - 1] || L[d] >= L[d - 1]) {
      if (d > 1) pc = q[d - 1];
      teeth.push_back({pc, d, d, L[d], L[d]});
    }
    teeth.back().hi = d; teeth.back().lmin = L[d];
  }
  long worst = 0, worst_d = 0;
  for (long d = 1; d <= dmax; d++)
    if (L[d] > worst) { worst = L[d]; worst_d = d; }
  for (const Tooth &t : teeth)
    printf("0x%04x  %-5s  %2ld-%-2ld   %5ld  %5ld  %5ld\n", t.pc, name_at(t.pc), t.lo, t.hi, t.hi - t.lo + 1, t.lmax, t.lmin);
  printf("largest latency: %ld cycles (d = %ld)\n\n", worst, worst_d);

  return worst;
}

static void shift() {
  static const unsigned shown[] = {0, 1, 3, 4, 5, 8, 13, 31};
  printf("== the shift: sll by a secret amount s, IRQ at d = 3\n");
  printf(" s  START->END   L\n");
  FILE *f = csv("shift.csv", "s,total,latency");
  for (unsigned s = 0; s < 32; s++) {
    Run r = run(1, s, 0, 0);
    long L = latency(1, s, 3, 0);
    if (f) fprintf(f, "%u,%ld,%ld\n", s, r.end - r.start, L);
    for (unsigned x : shown)
      if (x == s) printf("%2u  %10ld  %2ld\n", s, r.end - r.start, L);
  }
  if (f) fclose(f);
  printf("\n");
}

static void branch(long dmax) {
  printf("== the branch: balanced in total time\n");
  for (unsigned s = 0; s < 2; s++) {
    Run r = run(2, s, 0, 0);
    printf("secret %u: START->END = %ld cycles\n", s, r.end - r.start);
  }
  printf(" d  L(s=0)  L(s=1)\n");
  FILE *f = csv("branch.csv", "d,L0,L1");
  for (long d = 1; d <= dmax; d++) {
    long a = latency(2, 0, d, 0), b = latency(2, 1, d, 0);
    if (f) fprintf(f, "%ld,%ld,%ld\n", d, a, b);
    printf("%2ld  %6ld  %6ld%s\n", d, a, b, a != b ? "  differ" : "");
  }
  if (f) fclose(f);
  printf("\n");
}

static void padding(long dmax, long worst) {
  const unsigned pads[] = {0, 6, 8, static_cast<unsigned>(worst)};
  printf("== padding unit on the branch, d = 1..%ld\n", dmax);
  printf("  T  L(s=0)  L(s=1)  offsets that differ\n");
  FILE *f = csv("padding.csv", "T,d,L0,L1");
  for (int k = 0; k < 4; k++) {
    unsigned T = pads[k];
    long lo0 = 999, hi0 = 0, lo1 = 999, hi1 = 0;
    char diff[160] = "";
    int len = 0;
    for (long d = 1; d <= dmax; d++) {
      long a = latency(2, 0, d, T), b = latency(2, 1, d, T);
      if (f) fprintf(f, "%u,%ld,%ld,%ld\n", T, d, a, b);
      lo0 = a < lo0 ? a : lo0; hi0 = a > hi0 ? a : hi0;
      lo1 = b < lo1 ? b : lo1; hi1 = b > hi1 ? b : hi1;
      if (a != b && len < 150) len += snprintf(diff + len, sizeof diff - len, " %ld", d);
    }
    if (T) printf("%3u", T); else printf("off");
    printf("  %2ld..%-2ld  %2ld..%-2ld  %s\n", lo0, hi0, lo1, hi1, len ? diff + 1 : "none");
  }
  if (f) fclose(f);
}

int main(int argc, char **argv) {
  Verilated::commandArgs(argc, argv);
#if VM_TRACE
  if (argc > 1 && !strcmp(argv[1], "wave")) {     // one run with a waveform: the mix, IRQ at d = 52
    Verilated::traceEverOn(true);
    VerilatedVcdC vcd;
    Run r = run(0, 0, 52, 0, &vcd);
    printf("wave: IRQ at d = 52 (cycle %ld), handler fetch at cycle %ld, latency %ld\n", r.irq, r.isr, r.isr - r.irq);
    return 0;
  }
#endif
  FILE *h = fopen("firmware.hex", "r");
  unsigned w;
  while (h && fscanf(h, "%x", &w) == 1) image.push_back(w);
  if (h) fclose(h);
  long worst = sawtooth(72);
  shift();
  branch(18);
  padding(18, worst);
  return 0;
}
```

</details>

## One sawtooth per instruction {#sawtooth}

The first experiment fires an interrupt at each offset from 1 to 72 in the mix, one run per offset. The testbench groups the offsets into runs of falling latency and names the instruction each group interrupted:

```text id="out-saw"
== the mix: one IRQ at each offset d = 1..72
pc      instr  d range  width  L max  L min
0x0028  add     1-3        3      6      4
0x002c  lw      4-8        5      8      4
0x0030  sll     9-14       6      9      4
0x0034  div    15-54      40     43      4
0x0038  sw     55-59       5      8      4
0x003c  beq    60-64       5      8      4
0x0044  sw     65-69       5      8      4
0x0048  j      70-72       3      6      4
largest latency: 43 cycles (d = 15)
```

Figure 3 plots the same latencies.

![A scatter plot of latency against IRQ offset. The points form eight falling teeth, one per instruction, labelled add, lw, sll, div, sw, beq, sw and j. Every tooth falls by one cycle per offset and ends on a dashed floor line. The divide's tooth is by far the widest and the tallest.](figures/sawtooth.svg)

*Figure 3. Latency against offset in the mix. Each tooth is one interrupted instruction; its width is the instruction's cycle count.*

Three regularities hold for every tooth.

1. Inside a tooth the latency falls by exactly one cycle per cycle of offset and ends at 4. It never goes below 4.
2. The width of a tooth equals the instruction's cycle count from the README table: 3 for `add` and the jump, 5 for the load, the stores and the taken branch, 40 for the divide. The shift by 8 gives a width of 6, inside the README's range of 4 to 14; the next section explains the 6.
3. The highest latency in a tooth is the cycle count plus 3: 6 for a 3-cycle instruction, 8 for a 5-cycle one, 43 for the divide.

All three follow from $L = 4 + r$. The offsets of a tooth are the cycles the instruction occupies, so an interrupt in its first cycle leaves $r = \mathrm{CPI} - 1$ and one in its last cycle leaves $r = 0$.

The first column needs care. The handler reports q0, the address where execution would resume, which is the instruction after the interrupted one. After the taken branch at 0x003c it is the branch target 0x0044, which is two words further on. The testbench therefore names each tooth's instruction from the previous tooth's q0, where that instruction began. Reading q0 as the address of the interrupted instruction is a common mistake.

**Problem.** In the mix, an interrupt arrives at offset 40. Predict the latency and the value the handler reports in q0.

> [!SOLUTION] Show solution
>
> 1. The divide occupies offsets 15 to 54, so offset 40 falls inside it.
> 2. The cycles it still needs after the IRQ cycle are
>
>    $$
>    r = 54 - 40 = 14.
>    $$
>
> 3. The latency is
>
>    $$
>    L = 4 + 14 = 18 \text{ cycles}.
>    $$
>
> 4. The divide completes before the handler runs, so q0 is 0x0038, the address of the next instruction (the store). The sweep's data for offset 40 records exactly these two values: q0 = 0x0038 and a latency of 18.

An attacker who knows $d$ and reads $L$ learns $r$, the position of the interrupt inside the instruction. The latency itself is not the instruction's cycle count; only the width of a tooth, or its highest latency minus 3, gives that. Sweeping $d$ shows more. Every jump upwards between neighbouring offsets marks the start of a new instruction, so the sawtooth reveals the sequence of instruction lengths of the code under attack. A [single-stepping](/single-stepping-enclaves-and-mcus) attacker reads the same picture to calibrate its timer: a rise in latency tells it that the victim has moved on to its next instruction. The next two results use the sawtooth to read secrets.

<Quiz id="q2" />

<Quiz id="q3" />

## A shift by a secret amount {#shift}

PicoRV32 has no barrel shifter in its default configuration. It shifts in steps: by 4 bits per cycle while at least 4 remain, then by 1 bit per cycle. A shift by $s$ therefore takes

$$
\mathrm{steps}(s) = \left\lfloor s/4 \right\rfloor + (s \bmod 4)
$$

steps, and the shift's cycle count is $4 + \mathrm{steps}(s)$. For the shift by 8 in the mix that is $4 + 2 = 6$, the width of its tooth.

The second program, the shift, runs one instruction, `sll a0, a0, a1`, with a secret shift amount $s$ in `a1`, and fires the interrupt at offset 3. Every shift takes at least 4 cycles, so offset 3 always lands inside it. The testbench ran all 32 amounts; the rows it prints are these:

| $s$ | START to END (no IRQ) | $L$ at $d = 3$ |
|---:|---:|---:|
| 0 | 9 | 5 |
| 1 | 10 | 6 |
| 3 | 12 | 8 |
| 4 | 10 | 6 |
| 5 | 11 | 7 |
| 8 | 11 | 7 |
| 13 | 13 | 9 |
| 31 | 19 | 15 |

An interrupt at offset 3 hits the third cycle of the shift, so $r = (4 + \mathrm{steps}(s)) - 3$ and

$$
L = 4 + r = 5 + \mathrm{steps}(s).
$$

For $s = 13$ the shift needs $3 + 1 = 4$ steps and $L = 9$, as measured. The formula matches all 32 rows of the sweep.

The channel does not give the secret itself. It gives $\mathrm{steps}(s)$, and different amounts share a step count: $s = 1$ and $s = 4$ both need one step, $s = 5$ and $s = 8$ both need two. The 32 possible amounts produce 11 different latencies, from 5 to 15. Here the total time from START to END, $9 + \mathrm{steps}(s)$, leaks the same value, as [variable-latency instructions](/timing-as-a-signal-and-cycle-counters#variable-latency) always do. What the interrupt adds is a measurement of one instruction, taken in the middle of a program, without the noise of everything that runs before and after it.

**Problem.** Which secret shift amounts give a latency of 7 cycles at offset 3?

> [!SOLUTION] Show solution
>
> 1. A latency of 7 means $\mathrm{steps}(s) = 7 - 5 = 2$.
> 2. Two steps are either two 4-bit steps, one 4-bit and one 1-bit step, or two 1-bit steps:
>
>    $$
>    \begin{aligned}
>    \lfloor 8/4 \rfloor + 0 &= 2,\\
>    \lfloor 5/4 \rfloor + 1 &= 2,\\
>    \lfloor 2/4 \rfloor + 2 &= 2.
>    \end{aligned}
>    $$
>
> 3. The amounts are 2, 5 and 8, and the sweep over all 32 amounts gives a latency of 7 for exactly these three.

<Quiz id="q4" />

## A balanced branch that still leaks {#balanced-branch}

A classic fix for a timing leak in a branch is to balance it: pad the shorter path with dummy instructions until both paths take the same time. Nemesis tested this on the password check of the MSP430 bootstrap loader, running in a [Sancus](/microcontroller-tees#sancus) enclave, a research design for small MSP430-class microcontrollers. The check had been balanced with no-op compensation code, yet an interrupt in the first cycle after the conditional jump landed either in a two-cycle instruction or in a one-cycle no-op, and the latency differed by one cycle depending on whether a password byte was correct.

The third program, the branch, rebuilds that situation on PicoRV32. It branches on the secret bit in `a1`, and both paths were chosen so that the total time is the same:

```asm id="fw-branch"
branch:                         # the branch (scenario 2): balanced in total time
        START
        beqz a1, zero_path      # taken (secret 0): 5 cycles; not taken: 3
one_path:
        lw   a3, 0(s0)          # 5
        add  a0, a0, a0         # 3
        j    join               # 3
zero_path:
        add  a0, a0, a0         # 3
        add  a0, a0, a0         # 3
        add  a0, a0, a0         # 3
join:   sw   zero, 8(t6)        # END marker
5:      j    5b
```

For secret 0 the branch is taken (5 cycles) and three `add` instructions follow (3 each), which makes 14 cycles. For secret 1 the branch falls through (3 cycles), and a load (5), an `add` (3) and a jump (3) follow, again 14 cycles. With the 5-cycle END store that follows, both secrets take 19 cycles from START to END. The testbench confirms this and then sweeps the first 18 offsets for both secrets:

```text id="out-branch"
== the branch: balanced in total time
secret 0: START->END = 19 cycles
secret 1: START->END = 19 cycles
 d  L(s=0)  L(s=1)
 1       8       6  differ
 2       7       5  differ
 3       6       4  differ
 4       5       8  differ
 5       4       7  differ
 6       6       6
 7       5       5
 8       4       4
 9       6       6
10       5       5
11       4       4
12       6       6
13       5       5
14       4       4
15       8       8
16       7       7
17       6       6
18       5       5
```

![A plot of latency against offset for the two values of the secret, one drawn as filled dots and the other as rings. The first five offsets are shaded and labelled latencies differ; there the dots and rings sit at different heights. At every later offset each dot sits inside its ring.](figures/branch.svg)

*Figure 4. The balanced branch. Both secrets take 19 cycles from START to END, but their latencies differ at the first five offsets.*

The sawtooth explains the table. Write each instruction as the range of offsets it occupies:

| Secret | Instructions and their offsets |
|---|---|
| 0 | `beqz` taken 1 to 5, `add` 6 to 8, `add` 9 to 11, `add` 12 to 14, END store 15 to 19 |
| 1 | `beqz` not taken 1 to 3, `lw` 4 to 8, `add` 9 to 11, `j` 12 to 14, END store 15 to 19 |

An interrupt at offset $d$ waits for the end of the instruction that contains $d$. If that instruction's last cycle is $b$, then $r = b - d$ and $L = 4 + b - d$. The latency at an offset therefore depends only on where the next instruction boundary lies. Secret 0 has boundaries after cycles 5, 8, 11, 14 and 19, secret 1 after cycles 3, 8, 11, 14 and 19. The two sets differ in their first element only, so only the offsets up to 5 can tell the secrets apart. At offset 1, for example, secret 0 waits for the boundary at 5 and secret 1 for the one at 3, which gives $4 + 4 = 8$ against $4 + 2 = 6$. At offsets 6 to 8 secret 0 is in an `add` and secret 1 in the last three cycles of the load, and both wait for the boundary at 8.

This is the general rule behind the leak. Balancing makes the sums of the two paths' cycle counts equal. A single latency measurement compares the positions of instruction boundaries, which are partial sums, so two paths look the same to it only when they have the same sequence of instruction lengths. On PicoRV32 a branch on a secret cannot meet that condition, because the branch itself takes 5 cycles when taken and 3 when not: the first boundary differs whatever follows. The software answer is to remove the branch with [branchless selection](/constant-time-programming#select). The hardware answer is padding, in the next section.

Nemesis also points out a second channel that survives a constant latency: [counting](/defending-against-interrupt-attacks#counting) how many times the victim can be interrupted before it finishes. In its bootloader example the two paths had 2 and 4 instructions, so counting tells them apart. Here both paths execute 4 instructions from the branch up to the END store, so counting would not separate them, while the latency does.

<Quiz id="q5" />

## Padding the interrupt entry {#padding}

[Padding](/defending-against-interrupt-attacks#entry-padding) gives every interrupt the same latency. The hardware cannot know $r$ in advance, but it knows when the interrupt arrived, so it can hold the handler back until a fixed number of cycles $T$ after the arrival. The lab's padding unit does this on the bus: it counts the cycles since the IRQ pulse and refuses to complete the fetch at 0x10 until $T$ cycles have passed.

```systemverilog id="pad-unit"
  // padding unit: count the cycles since the IRQ and stall the fetch at 0x10 until pad_to cycles have passed
  logic       armed;
  logic [7:0] since;
  always_ff @(posedge clk)
    if (!resetn) begin
      armed <= 1'b0;
      since <= 8'd0;
    end else if (!armed && irq_pulse) begin
      armed <= 1'b1;
      since <= 8'd1;
    end else if (armed && since != 8'hff) begin
      since <= since + 8'd1;
    end
  logic hold;
  assign hold = armed && mem_instr && mem_addr == 32'h10 && since < pad_to;

  assign mem_ready = mem_valid && !hold;    // zero wait states unless the padding unit holds the fetch
```

At a rising edge $m$, `since` equals $m - n$, where $n$ is the cycle of the pulse, and the fetch at 0x10 completes only once `since` has reached `pad_to`. The padded latency is therefore $\max(L, T)$. This $T$ counts the whole latency, including the fixed entry cycles $L_0$, whereas the defence chapter's $T$ leaves the fixed entry cost out. With `pad_to` set to 0 the unit never holds anything, which is how the earlier sections ran. The testbench repeats the sweep of the branch with four settings:

```text id="out-pad"
== padding unit on the branch, d = 1..18
  T  L(s=0)  L(s=1)  offsets that differ
off   4..8    4..8   1 2 3 4 5
  6   6..8    6..8   1 2 4 5
  8   8..8    8..8   none
 43  43..43  43..43  none
```

![Three rows of bars, one per setting, showing the latency for one secret minus the latency for the other at each offset. Without padding the first five offsets have bars, three up and two down. With the smaller target four bars remain, shorter than before. With the target that covers the divide every bar is zero.](figures/padding.svg)

*Figure 5. The latency difference between the secrets at each offset. Padding to 6 cycles removes only part of it; padding to 43 removes all of it.*

A target of 6 cycles is too small. It lifts every latency below 6 up to 6 and leaves the larger ones alone, so offsets 1, 2, 4 and 5 still differ. Offset 3 happens to agree, because both secrets now read 6. A target of 8 removes the difference for this victim, because 8 is the largest latency any of its instructions can cause.

The padding unit does not know which code is running, however. The target has to cover the slowest instruction the core can be executing when an interrupt arrives, and for this design that is the divide, with the largest latency in the sawtooth: $40 + 3 = 43$ cycles. With $T = 43$ every offset gives 43 cycles for both secrets.

This bound covers an interrupt that arrives while the program runs. An interrupt already pending when the handler executes `retirq` is held back by `irq_delay` until one whole instruction has run, so it waits $\mathrm{CPI} + 4$ cycles from the resume, up to 44 before the divide. A second version of the firmware, whose handler returns while a new pulse is pending, measures exactly this: a pulse in the last cycle of `retirq` reaches the handler 44 cycles later, where a pulse in the last cycle of an ordinary instruction needs 4. Counted from the pulse, the wait also includes however long the handler ran before returning, so a unit that counts from the pulse cannot cover it with any fixed $T$.

The price is paid on every interrupt. In the mix the latency averaged over its 72 offsets was 15.7 cycles; padded, it is 43, so each interrupt there waits 27.3 cycles longer on average. In the branch, where no latency exceeded 8 cycles, the padded latency is 5.4 times the worst case without padding. A design with the multiplier enabled would need $72 + 3 = 75$ cycles, because a `MULH` takes 72. This is why padded designs avoid long multi-cycle instructions while a protected program runs, or make them interruptible.

Padding the entry is only half of a complete defence. To hide the instruction that a single-stepping handler lets through, a padding unit has to count from the resume as well. That is the resume half of the [double padding](/defending-against-interrupt-attacks#double-padding) of Busi and colleagues, which the defence chapter works through together with the [gaps that later work found in it](/defending-against-interrupt-attacks#evaluation). This lab pads and measures only the entry. Entry padding also does nothing against [interrupt counting](/defending-against-interrupt-attacks#counting), and it does not stop a handler from single-stepping the victim.

<Quiz id="q6" />

<Quiz id="q7" />

## Where the lab stops {#limits}

The lab gives the attacker more than a real one has. The testbench sees every clock edge and places the pulse on an exact cycle. An attacker on a real chip programs a timer and reads a cycle counter when its handler starts. On PicoRV32 that means the `timer` instruction, whose counter raises interrupt 0 when it steps from 1 to 0, and a cycle counter read in the handler, which adds a fixed number of cycles to every measurement without changing the differences between them.

The memory answers in the same cycle. With wait states the floor of 4 cycles and the cycle counts both change, and so do the teeth. Other cores differ more. A pipelined core such as Ibex has several instructions in flight, and some cores abandon a long instruction when an interrupt arrives and restart it later, so their latency is not simply the remaining cycles of one instruction. Each core has to be measured like this one. [Randomising the delay](/defending-against-interrupt-attacks#random-delay) before the handler, the other defence of the previous chapter, would shift every point of Figure 3 by an unknown amount, so a single latency would no longer fix $r$.

**Problem.** An engineer builds PicoRV32 without the divider and without the multiplier, and proposes a padding target of 9 cycles, the largest latency seen for the shift by 8. Is that enough? If not, what is the smallest target that hides every instruction from an interrupt arriving while the program runs?

> [!SOLUTION] Show solution
>
> 1. For an interrupt that arrives while the program runs, the target must cover the largest latency any instruction can cause, which is that instruction's cycle count plus 3.
> 2. Without the divider and the multiplier, the slowest instructions are the shifts, up to 14 cycles. The shift by 31 needs
>
>    $$
>    \lfloor 31/4 \rfloor + (31 \bmod 4) = 7 + 3 = 10
>    $$
>
>    steps, so it takes $4 + 10 = 14$ cycles.
> 3. An interrupt in its first cycle waits
>
>    $$
>    L = 4 + (14 - 1) = 17 \text{ cycles}.
>    $$
>
>    The sweep agrees: at offset 3, two cycles later, it measured 15.
> 4. A target of 9 leaves every shift longer than 6 cycles visible. The smallest target that covers an interrupt arriving while the program runs is 17 cycles. An interrupt pending at `retirq` would need $14 + 4 = 18$, counted from the resume.

The next chapter, [bus contention channels](/bus-contention-and-dma-timing-channels), moves the attacker from the interrupt controller to the bus, where a second initiator such as a DMA engine measures the delays that a victim's own memory accesses cause.

<Quiz id="q8" />

## Sources {#sources}

- J. Van Bulck, F. Piessens and R. Strackx, "Nemesis: Studying Microarchitectural Timing Leaks in Rudimentary CPU Interrupt Logic", ACM CCS 2018.
- YosysHQ, PicoRV32 README and `picorv32.v`, at the commit linked above.
- Verilator user guide, on building a model with a C++ testbench.
