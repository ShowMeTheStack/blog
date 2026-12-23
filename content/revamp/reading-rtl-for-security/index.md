---
title: "Reading RTL for Security: SystemVerilog You Must Know, Simulation vs Synthesis and Where Faults Enter"
slug: "reading-rtl-for-security"
date: "2026-12-23"
updated: "2026-12-23"
description: "How to read SystemVerilog as hardware and find the state that matters for security, why a simulator and a synthesis tool can disagree about the same text, and at which level of a design a fault model attaches, worked on a parity-protected register and on Ibex's PMP and CSR code."
tags: [hardware-security, systemverilog, rtl, simulation, synthesis, x-propagation, fault-injection, ibex, chisel]
series: "hardware-security"
series_order: 23
teaches: [hws-systemverilog-reading, hws-sim-vs-synth-semantics, hws-parameters-and-generate-for-security, hws-rtl-fault-entry-points, hws-chisel-in-brief]
mentions: [modules-and-ports, always-blocks, blocking-vs-nonblocking, generate-loops, fsm-coding, synthesizable-subset]
prerequisites: [verilog-fundamentals, open-riscv-cores-for-security-research]
merged_from: []
---

Hardware security papers expect the reader to follow a few dozen lines of SystemVerilog: the address match of a PMP unit, a lock register, a control register with a protective copy. A mistake in such lines is present in every chip built from them, and fault-injection papers name the register they corrupted and the level of the design at which they did it. This chapter covers the SystemVerilog constructs that open cores use beyond plain Verilog, the places where a simulator and a synthesis tool read the same text differently, and the levels at which faults are modelled. A parity-protected register is simulated and synthesised as a worked example, a protected register in the Ibex core shows the same ideas in production code, and the chapter ends with Chisel, the language of Rocket and BOOM.

**Prerequisites:** [Verilog fundamentals](/verilog-fundamentals) for modules, always blocks, blocking and nonblocking assignment, generate loops and the synthesizable subset, and [the open RISC-V cores chapter](/open-riscv-cores-for-security-research) for Ibex and its top-level parameters.

## Read the registers first {#registers-first}

RTL, the register-transfer level, describes a circuit as registers plus the combinational logic between them. At each rising clock edge every register loads the value that its logic computed during the cycle before. A SystemVerilog file at this level is therefore a list of things that all exist at the same time. A clocked block is a bank of flip-flops, a combinational block or an `assign` is a network of logic gates, and the order of the blocks in the file has no meaning.

A security review starts from the state. Find every register, and ask three questions of each: what value it takes at reset, which logic computes its next value, and who can make that logic change it. The registers to read most carefully are those that hold security state: lock bits, the current privilege mode, the PMP configuration, key registers, the life-cycle state and debug enables. A lock bit that reset leaves undefined, or that some path can clear after it is set, is a weakness with its own entry in MITRE's catalogue, as the [chapter on vulnerability classes](/hardware-vulnerability-classes-and-cwe) shows.

Naming conventions make the state easy to find. lowRISC, which maintains the Ibex core and the OpenTitan chip, uses these in its Verilog style guide:

- `_i` and `_o` mark input and output ports, and `_n` marks an active-low signal, so `rst_ni` is an active-low reset input.
- `_q` is the output of a register and `_d` its next-state input, so `data_d` is the combinational value that the flip-flops holding `data_q` load at the next edge.
- Clock and reset come first in every port list, and `logic` is used instead of `wire` and `reg`.

Searching a module for `_q <=` then lists its registers, and the logic that assigns each `_d` shows how it can change.

## The SystemVerilog you will meet {#sv-constructs}

The [Verilog chapter](/verilog-fundamentals) uses `wire`, `reg`, `always @(*)` and `always @(posedge clk)`. Open cores are written in SystemVerilog, defined by the IEEE 1800 standard, which keeps all of that and adds constructs that state what the designer intends, so that tools can check the intent.

**The `logic` type.** One four-state type replaces both `wire` and `reg`. A `logic` signal may be driven by a single `assign` or written by procedural code, and tools reject a signal that has two continuous drivers or a mix of both kinds.

**`always_ff`, `always_comb` and `always_latch`.** These replace the plain `always` and say which kind of hardware the block describes. An `always_ff` block has exactly one event control, such as `@(posedge clk_i or negedge rst_ni)`, and describes flip-flops; lowRISC uses only nonblocking `<=` inside it. An `always_comb` block has no sensitivity list, and the standard gives it three guarantees that `always @(*)` lacks:

1. It is sensitive to every signal it reads, including signals read inside functions it calls.
2. It runs once at time zero, so its outputs are valid even if no input ever changes.
3. No other process may write the variables it writes.

The standard also asks tools to warn when an `always_comb` block does not describe combinational logic, for example when a forgotten branch would create a latch, and to do the same for an `always_ff` block that does not describe flip-flops. `always_latch` declares that a latch is intended. Ibex's latch-based register file is one of the few places that uses it.

**Enumerations and packed structs.** `typedef enum logic [1:0] {...}` gives names to the values of a field with a fixed width and fixed encodings. A `struct packed` lays named fields side by side in one bit vector, with the first field in the most significant bits. Ibex describes the configuration of a PMP region this way:

```verilog id="ibex-pmp-cfg"
  // PMP cfg structures
  typedef enum logic [1:0] {
    PMP_MODE_OFF   = 2'b00,
    PMP_MODE_TOR   = 2'b01,
    PMP_MODE_NA4   = 2'b10,
    PMP_MODE_NAPOT = 2'b11
  } pmp_cfg_mode_e;

  typedef struct packed {
    logic          lock;
    pmp_cfg_mode_e mode;
    logic          exec;
    logic          write;
    logic          read;
  } pmp_cfg_t;
```

Both types: [`pmp_cfg_mode_e` and `pmp_cfg_t`](https://github.com/lowRISC/ibex/blob/85b41d552f14f17c3ef7e45d49f92fa216289785/rtl/ibex_pkg.sv#L411-L425) in Ibex's `ibex_pkg.sv`.

The struct is $1 + 2 + 1 + 1 + 1 = 6$ bits wide, so `read` is bit 0, `write` bit 1, `exec` bit 2, `mode` bits 4:3 and `lock` bit 5. In the specification's `pmpcfg` byte the lock bit L is bit 7, because bits 6:5 are reserved. Ibex does not store bits that always read as zero, and its CSR logic moves L from bit 7 of the written value to bit 5 of the struct. A reviewer checking a decode by bit position must know which layout a line uses, while code that names the field, as in `csr_pmp_cfg_i[r].lock`, cannot pick the wrong bit.

**`unique case` and `priority case`.** A plain `case` takes the first item that matches. `unique case` adds the claim that exactly one item matches every time the statement runs, and `priority case` the claim that at least one matches and the first one wins. A simulator reports a broken claim as a warning. A synthesis tool may use the claim to build smaller logic, treating values that no item lists as "don't care", and if such a value occurs in the chip, the netlist does something no simulation showed. This is why lowRISC's style guide asks for a `default` item in every `case`, and why the Ibex code below has one even though its four items already cover every two-bit value.

**Parameters and generate.** A parameter is a constant fixed when a module is instantiated, and a `generate` construct uses it to decide how much hardware exists. A `for` loop over a `genvar` makes one copy of its body per iteration, and an `if` on a parameter includes a piece of hardware or leaves it out. Each generated block has a name, such as `begin : g_regions`, which becomes part of the hierarchical name of every signal inside it. This is the heart of the address matching in Ibex's PMP module:

```verilog id="ibex-pmp-match"
  for (genvar c = 0; c < PMPNumChan; c++) begin : g_access_check
    for (genvar r = 0; r < PMPNumRegions; r++) begin : g_regions
      // Comparators are sized according to granularity
      assign region_match_eq[c][r] =
        (pmp_req_addr_i[c][PMP_ADDR_MSB:PMPGranularity+PMP_ADDR_LSB] & region_addr_mask[r]) ==
        (region_start_addr[r][PMP_ADDR_MSB:PMPGranularity+PMP_ADDR_LSB] & region_addr_mask[r]);
      // ...
      always_comb begin
        region_match_all[c][r] = 1'b0;
        unique case (csr_pmp_cfg_i[r].mode)
          PMP_MODE_OFF:   region_match_all[c][r] = 1'b0;
          PMP_MODE_NA4:   region_match_all[c][r] = region_match_eq[c][r];
          PMP_MODE_NAPOT: region_match_all[c][r] = region_match_eq[c][r];
          PMP_MODE_TOR: begin
            region_match_all[c][r] = (region_match_eq[c][r] | region_match_gt[c][r]) &
                                     region_match_lt[c][r];
          end
          default:        region_match_all[c][r] = 1'b0;
        endcase
      end
```

Full loop: [the access-check generate loops](https://github.com/lowRISC/ibex/blob/85b41d552f14f17c3ef7e45d49f92fa216289785/rtl/ibex_pmp.sv#L188-L213) in Ibex's `ibex_pmp.sv`.

Read it from the outside in. The outer loop makes one copy per access channel `c`, and the inner loop one per PMP region `r`. Each copy compares the request address with the region's address (the equality test is shown; greater-than and less-than tests are left out). The `always_comb` block then switches on the region's `mode`, the enum from the package above: no match when the region is off, the equality test for NA4 and NAPOT, and the range test for TOR. Its first line assigns a value before the `case`, so no path leaves the output unassigned.

Every `[c][r]` index is a separate piece of hardware, and nothing iterates while the chip runs. Ibex's core instantiates the PMP with 3 channels: one for data accesses and two for instruction fetch, the second checking the address 2 bytes higher, because a 4-byte instruction can start in the middle of a word. With the default of 4 regions, the loop body therefore exists $3 \times 4 = 12$ times, and with 16 regions $3 \times 16 = 48$ times (Figure 1).

![A grid of match units: four PMP regions, r = 0 to r = 3, across the top, and three access channels down the left: c = 0 for instruction fetch, c = 1 for the fetch address plus 2, and c = 2 for data. Each of the 12 cells is one copy of the generate body. Each row feeds a priority block on the right that drives that channel's error output.](figures/ibex-pmp-generate.svg)

*Figure 1. The two generate loops of Ibex's PMP build one match unit per channel and region: 12 units for 3 channels and 4 regions.*

Two habits follow for a security reviewer. First, read a generate loop as a count. Its bounds say how many copies of a check exist, and so how many places a fault campaign must cover. Second, follow every parameter up to the top module. `PMPNumRegions` and `PMPEnable` are set at Ibex's top level, and with `PMPEnable` at its default of 0 the core has no PMP at all, whatever the PMP file contains. A security result about "Ibex" holds only for the parameter values it states.

**Interfaces and assertions.** An `interface` bundles the signals of a bus into one port, with a `modport` for each side that gives every signal's direction. Ibex's RTL uses none and connects its buses signal by signal, but many SoC designs use them. An assertion states a property that must hold. An immediate assertion such as `assert (!$isunknown(en))` checks a condition when it runs, and a concurrent assertion, clocked by `@(posedge clk_i)`, checks a relation across cycles. Ibex wraps assertions in macros such as `ASSERT_KNOWN`, which appears in its CSR code [later in this chapter](#ibex-shadow). Simulators and formal tools check assertions, and synthesis ignores them.

<Quiz id="q1" />

<Quiz id="q2" />

## Simulation and synthesis read the same text {#sim-vs-synth}

The [Verilog chapter](/verilog-fundamentals#two-uses) introduced the two tools that read a design. A simulator executes it as an event-driven program over four values: 0, 1, `x` for unknown and `z` for an undriven wire. A synthesis tool reads it as a structure and builds logic gates and flip-flops, which in silicon hold only 0 or 1. Most text means the same to both. Where it does not, verification approves behaviour that the chip does not have. MITRE lists this as a weakness of its own, CWE-1461, a hardware simulation/synthesis mismatch.

These constructs are the usual sources of a mismatch:

- **Delays.** `#5 q = d;` waits 5 time units in simulation. Synthesis ignores the delay, so a design that depends on it for the order of events works only in simulation. lowRISC's style guide forbids delays in design code.
- **`initial` blocks.** They give variables a starting value in simulation. ASIC synthesis ignores them, so the real flip-flop powers up at 0 or 1 by chance. FPGA flows may load the value into the configuration.
- **Incomplete sensitivity lists.** `always @(a) y = a & b;` does not run when only `b` changes, so the simulator keeps a stale `y`, while synthesis builds an AND gate that follows `b`. `always_comb` removes this class of mismatch.
- **Promises to the synthesis tool.** An `x` assigned as a "don't care" value, and the `full_case` and `parallel_case` pragmas, tell synthesis something that the simulator never checks. The style guide bans the pragmas and discourages `x` assignments.
- **Missing branches in combinational code.** In hardware they create a latch. In simulation the output silently keeps its old value.

The tools react to the last case in very different ways, as this experiment shows.

> [!REALRUN] On a real machine
> A combinational block that handles two of the four values of `sel_i` and forgets the other two:
>
> ```verilog id="lat-sv"
> module lat (input logic [1:0] sel_i, input logic a_i, b_i, output logic y_o);
>   always_comb
>     case (sel_i)
>       2'b00: y_o = a_i;
>       2'b01: y_o = b_i;
>     endcase
> endmodule
> ```
>
> The same file goes to Icarus Verilog, to Verilator's linter and to Yosys:
>
> ```text id="latch-out"
> == iverilog -g2012 -Wall
> exit status 0
> == verilator --lint-only -Wall
> %Warning-CASEINCOMPLETE: lat.sv:3:5: Case values incompletely covered (example pattern 0x2)
> %Error: Exiting due to 1 warning(s)
> == yosys synth
> ERROR: Latch inferred for signal `\lat.\y_o' from always_comb process `\lat.$proc$lat.sv:0$1'.
> exit status 1
> ```
>
> The simulator accepts the block without a word. The linter reports the missing values of `sel_i`, and Yosys refuses to build a latch from a block declared `always_comb`. With a plain `always @(*)` Yosys builds the latch and carries on, as the [Verilog chapter](/verilog-fundamentals#comb-always) shows.

The keyword `always_comb` made the intent checkable. A team that simulates without linting tests a design that synthesis rejects, or, with the older keyword, one whose netlist holds a latch that no test saw.

<Quiz id="q3" />

## An unknown that looks safe {#x-optimism}

Four-state simulation is meant to be honest about what it does not know. A register that nothing has reset holds `x`, and `x` spreads through logic: an AND of `x` and 1 is `x`, while an AND of `x` and 0 is 0, because the result is 0 whatever `x` is. Procedural code breaks this honesty. The standard says that an `if` whose condition is `x` takes the `else` branch, and that a `case` whose expression is `x` matches no ordinary item and so falls to `default`. The simulator then shows a clean 0 or 1 where the hardware could produce either value. This is called **X-optimism**, and it can hide a security bug.

The module below decides whether a write to a debug register may pass. It may only when `auth_q` is 1, which should happen only after the debugger has authenticated. The designer forgot to reset the register behind `auth_q`, so after power-up its value is unknown. The module computes the same decision twice, once with `if` and `else` and once with the conditional operator `?:`, and the testbench prints both for an unknown `auth_q` and then for 0 and 1.

```verilog id="xopt" title="xopt.sv"
// A debug-write check. The register that drives auth_q was never reset.
module dbg_wr (input  logic auth_q, wr_i,
               output logic we_if_o, we_mux_o);
  always_comb begin
    if (auth_q) we_if_o = wr_i;     // authenticated: pass the write
    else        we_if_o = 1'b0;     // otherwise: block it
  end
  assign we_mux_o = auth_q ? wr_i : 1'b0;
endmodule

module tb;
  logic auth, wr = 1'b1, we_if, we_mux;   // auth starts as x
  dbg_wr dut (.auth_q(auth), .wr_i(wr), .we_if_o(we_if), .we_mux_o(we_mux));
  initial begin
    #1 $display("auth=%b: if/else we=%b, ?: we=%b", auth, we_if, we_mux);
    auth = 1'b0;
    #1 $display("auth=%b: if/else we=%b, ?: we=%b", auth, we_if, we_mux);
    auth = 1'b1;
    #1 $display("auth=%b: if/else we=%b, ?: we=%b", auth, we_if, we_mux);
  end
endmodule
```

Icarus Verilog, a four-state simulator, prints:

```text id="xopt-out" output-of="xopt"
auth=x: if/else we=0, ?: we=x
auth=0: if/else we=0, ?: we=0
auth=1: if/else we=1, ?: we=1
```

In the first line the `if` version reports that the write is blocked, so a test that checks "writes are refused after power-up" passes. The `?:` version reports `x`. The standard defines a conditional whose condition is unknown as the bit-by-bit merge of its two results, and here those are 1 and 0, so the result is `x`. In silicon, `auth_q` comes from a flip-flop that powers up as 0 or 1, and the last line shows what happens when it wakes up as 1: the debug register can be written without authentication (Figure 2). MITRE's CWE-1271, an uninitialised value on reset for registers holding security settings, describes exactly this bug.

![Two panels. Top, simulation: auth_q is x, the if statement treats x as false and takes the else branch, we is 0, and the test passes. Bottom, silicon: the same code became an AND gate of auth_q and wr. The auth_q flip-flop has no reset and powers up as 0 or 1. If it is 0, we is 0. If it is 1, we follows wr and writes pass without authentication.](figures/x-optimism.svg)

*Figure 2. X-optimism: the simulator resolves the unknown in the safe direction, while the chip may resolve it either way.*

The opposite effect, **X-pessimism**, appears mostly when the synthesised netlist is simulated: an `x` reaches logic whose output in silicon does not depend on it. A multiplexer with an unknown select and both data inputs at 1 always outputs 1, but its AND-OR gates compute an `x` in simulation. Pessimism costs debugging time, while optimism hides bugs, which makes optimism the larger risk for security.

The defences are cheap:

1. Reset every register that holds security state to its safe value, here `auth_q <= 1'b0`. In Ibex's secure configuration, a parameter called `ResetAll` adds a reset to registers that otherwise have none, such as the stored fetch addresses, so that both lockstep copies start from the same state.
2. Assert that security signals are never unknown, as Ibex's `ASSERT_KNOWN` macro does.
3. Write security decisions so that unknown inputs reach the output, as the `?:` form does, and simulate with random starting values. Verilator, a two-state simulator, can fill every register with random bits at start, as the [chapter on Verilator and Icarus Verilog](/verilator-and-iverilog-for-security-labs#two-state) shows.

<Quiz id="q4" />

## Where faults enter a design {#fault-levels}

A fault attack or a particle strike changes a bit that the design did not intend to change. To study one, you inject a model of it into a representation of the design, and the representation decides which faults you can express. Yosys's manual names the levels of abstraction that a design passes through on its way to silicon, and four of them matter for fault work (Figure 3).

![Four bands from top to bottom, each with what it contains and the faults that attach to it. Behavioural model: corrupted variables and skipped statements. RTL: flips or forced values on a named register at a chosen cycle. Synthesis leads to the netlist: stuck-at nets, single-event upsets in flip-flops and single-event transients on combinational nets. Place and route leads to the layout: a laser spot over neighbouring cells and glitches that violate setup time. A side box notes that FPGA emulation flips registers or configuration bits of the design running on an FPGA.](figures/fault-levels.svg)

*Figure 3. Levels of abstraction and the fault models that attach to each. Lower levels are more faithful and slower to simulate.*

- **Behavioural.** A model in C or Python, or high-level HDL with loops and arithmetic. Faults are corrupted variables and skipped statements, the models used for software fault analysis.
- **RTL.** Registers and named signals. A fault flips or forces a named register or wire at a chosen cycle. The `flip_i` port in the [next section](#parity) is such an injection point built into the design; the [Verilator chapter](/verilator-and-iverilog-for-security-labs#saboteurs) forces signals from the testbench instead.
- **Netlist.** After synthesis, every cell and every net between cells. Faults are nets stuck at 0 or 1, single-event upsets (SEU) that flip one flip-flop, and single-event transients (SET), short pulses on a combinational net that matter only if a flip-flop samples them. The netlist contains nets that the RTL never named, such as the inside of an XOR tree or each bit of a multiplexer select.
- **Layout.** Placed cells and wires with real delays. Physical attacks act here: a laser spot can upset several neighbouring flip-flops at once, and a [clock or voltage glitch](/why-faults-happen-timing-violations) can make a long path miss its setup time, so that a register captures an old or half-computed value.

**FPGA emulation** runs the synthesised design on an FPGA and flips registers or configuration bits. It is fast, but it disturbs the FPGA's cells, which are not those of the final chip.

In the series' notation a [fault model](/fault-models) is (location, timing, multiplicity, effect), and the level fixes the vocabulary for the location. An RTL campaign can say "bit 3 of `data_q` at cycle 7", a netlist campaign "the output of one XOR cell for one cycle", and only a physical model can say "every flip-flop within a laser spot". Lower levels are more faithful and much slower: in a netlist the fault space is every net times every cycle, far too large to enumerate for a processor running a benchmark, so such campaigns sample it at random.

Synthesis also changes what is there to fault. It removes logic that it can prove redundant, and redundancy is exactly what fault countermeasures add. Two Yosys runs show the effect on an 8-bit register with a second copy and an alarm `err_o` that fires when the copies differ. The full design is below.

| Second copy | Cells after synthesis | Flip-flops | Alarm in the netlist |
|---|---|---|---|
| identical, `b_q <= d_i` | 8 | 8 | none, `err_o` is tied to 0 |
| inverted, `b_q <= ~d_i` | 39 | 16 | yes |

*Table 1. Yosys output for a register with a redundant copy and a mismatch alarm.*

With an identical copy, Yosys finds two banks of flip-flops with the same inputs and merges them into one. The comparison then compares a signal with itself, so Yosys replaces the alarm by a constant 0, leaving only the 8 flip-flops. A simulation of the RTL shows a working alarm, and the chip would have none. The inverted copy stores `~d_i` and resets to all ones, so no two flip-flops share their inputs and both banks survive, with 8 inverters and an 8-bit comparison. Designers who duplicate logic for fault detection therefore store a transformed copy, or mark the duplicate with an attribute that forbids the optimisation, and then check the netlist.

<details><summary>Full program</summary>

```verilog id="dup-reg" title="dup_reg.sv"
// A register with a redundant copy b_q and a mismatch alarm err_o.
// Default: b_q is an identical copy. With INVERTED: b_q stores ~d_i.
module dup_reg (
  input  logic       clk_i, rst_ni, we_i,
  input  logic [7:0] d_i,
  output logic [7:0] q_o,
  output logic       err_o
);
  logic [7:0] a_q, b_q;
`ifdef INVERTED
  always_ff @(posedge clk_i or negedge rst_ni)
    if (!rst_ni)   begin a_q <= '0;  b_q <= '1;   end
    else if (we_i) begin a_q <= d_i; b_q <= ~d_i; end
  assign err_o = (a_q != ~b_q);
`else
  always_ff @(posedge clk_i or negedge rst_ni)
    if (!rst_ni)   begin a_q <= '0;  b_q <= '0;  end
    else if (we_i) begin a_q <= d_i; b_q <= d_i; end
  assign err_o = (a_q != b_q);
`endif
  assign q_o = a_q;
endmodule
```

</details>

<Quiz id="q5" />

## Worked example: a parity-protected register {#parity}

A parity bit is the smallest fault detector. The register below stores an 8-bit word and one parity bit, raises `err_o` when the stored bits disagree with the parity, and has a port, `flip_i`, through which a testbench can flip stored bits to model a fault.

```verilog id="par-reg" title="par_reg.sv"
// An 8-bit register with one even-parity bit and a fault-injection port.
module par_reg #(parameter int W = 8) (
  input  logic         clk_i, rst_ni, we_i,
  input  logic [W-1:0] d_i,
  input  logic [W-1:0] flip_i,     // fault port: each 1 flips a stored bit
  output logic [W-1:0] q_o,
  output logic         err_o
);
  logic [W-1:0] data_q, data_d;
  logic         par_q, par_d;

  always_comb begin
    data_d = data_q ^ flip_i;      // hold the word, or flip masked bits
    par_d  = par_q;
    if (we_i) begin
      data_d = d_i;
      par_d  = ^d_i;               // XOR of all bits: 1 if d_i has odd ones
    end
  end

  always_ff @(posedge clk_i or negedge rst_ni)
    if (!rst_ni) begin data_q <= '0;     par_q <= 1'b0;  end
    else         begin data_q <= data_d; par_q <= par_d; end

  assign q_o   = data_q;
  assign err_o = ^{data_q, par_q}; // 1 if word + parity hold odd ones
endmodule
```

Read it as hardware (Figure 4):

- The `always_ff` block is 9 flip-flops, 8 for `data_q` and 1 for `par_q`, with an asynchronous active-low reset.
- The `always_comb` block is a row of 8 XOR gates that apply the fault mask, a tree of XOR gates over `d_i`, and two multiplexers controlled by `we_i`, one 8 bits wide and one 1 bit wide. The later assignment wins, so a write takes precedence over the fault mask.
- `^d_i` is the XOR of all bits of `d_i`, which is 1 when `d_i` holds an odd number of ones. Storing it makes the 9 stored bits always hold an even number of ones, which is called even parity.
- `err_o` is the XOR of all 9 stored bits. It is 0 while the number of ones is even and becomes 1 after any change that makes it odd.

![Block diagram. The input d_i goes to a parity tree that computes the XOR of its bits and to the data multiplexer. The data multiplexer chooses between d_i, when we_i is 1, and data_q XOR flip_i, when it is 0, and feeds 8 flip-flops that hold data_q. The parity multiplexer chooses between the parity of d_i and the old par_q and feeds 1 flip-flop. data_q and par_q go into a 9-input XOR that drives err_o. The flip_i input is marked as the fault-injection point.](figures/parity-reg.svg)

*Figure 4. The parity register as hardware: 9 flip-flops, two multiplexers, the fault mask and two XOR trees.*

The port `flip_i` is an RTL fault model built into the design. Each 1 bit flips the matching stored bit at the next clock edge, so a mask chooses the location and multiplicity, and the cycle in which the testbench applies it chooses the timing. The testbench below prints the outputs before reset, applies reset, and then for each mask stores 0xA5 again and applies the mask for one cycle. 0xA5 is 1010 0101, with four ones, so its parity bit is 0.

<details><summary>Full program</summary>

```verilog id="tb-par" title="tb_par.sv"
// Testbench: store 0xA5, flip bits for one cycle, report the alarm.
module tb;
  logic clk = 1'b0, rst_n = 1'b1, we = 1'b0, err;
  logic [7:0] d = '0, flip = '0, q;
  par_reg dut (.clk_i(clk), .rst_ni(rst_n), .we_i(we), .d_i(d),
               .flip_i(flip), .q_o(q), .err_o(err));
  always #5 clk = ~clk;

  task automatic hit(input logic [7:0] m);
    @(negedge clk) begin we = 1'b1; d = 8'hA5; end   // store 0xA5
    @(negedge clk) begin we = 1'b0; flip = m;  end   // one cycle of fault
    @(negedge clk) flip = '0;
    $display("flip %h (%0d bits): q=%h err=%b", m, $countones(m), q, err);
  endtask

  initial begin
    #1 $display("before reset:        q=%h err=%b", q, err);
    rst_n = 1'b0;
    #1 rst_n = 1'b1;
    $display("after reset:         q=%h err=%b", q, err);
    hit(8'h00); hit(8'h08); hit(8'h09); hit(8'h0B); hit(8'h0F);
    $finish;
  end
endmodule
```

</details>

```text id="par-out" output-of="par_sim"
before reset:        q=xx err=x
after reset:         q=00 err=0
flip 00 (0 bits): q=a5 err=0
flip 08 (1 bits): q=ad err=1
flip 09 (2 bits): q=ac err=0
flip 0b (3 bits): q=ae err=1
flip 0f (4 bits): q=aa err=0
```

Before reset every stored bit is `x`, and so is the alarm: the simulator honestly cannot tell whether the word is valid. After reset the word is 0 and the alarm is quiet. The mask 0x08 flips one bit, 0xA5 becomes 0xAD with five ones, and the alarm fires. The mask 0x09 flips two bits, 0xAC has four ones, and the alarm stays quiet although the word is wrong. Three flips are caught and four are missed.

One parity bit gives a code of distance 2: it detects every odd number of flipped bits, including a flip of the parity bit itself, and misses every even number. Among the $2^9 - 1 = 511$ non-empty sets of flipped bits over the 9 stored bits, 256 have an odd size and are detected, and 255 are missed. Parity therefore suits its fault model, a single upset from a particle strike, and gives no protection against an attacker who can choose to flip two bits.

> [!REALRUN] On a real machine
> Yosys synthesises `par_reg` into generic cells. The cell lines of its statistics:
>
> ```text id="par-stat"
>    Number of cells:                 40
>      $_DFFE_PN0P_                    1
>      $_DFF_PN0_                      8
>      $_MUX_                          8
>      $_XNOR_                         6
>      $_XOR_                         17
> ```
>
> `$_DFF_PN0_` is a flip-flop on the positive clock edge with a reset to 0 that is active when low, and `$_DFFE_PN0P_` adds an enable that is active when high.

The 40 cells are the hardware that the reading predicted. There are 9 flip-flops: 8 without an enable for the data, because `data_d` is recomputed in every cycle, and 1 with an enable for the parity, which changes only when `we_i` is 1. The 8 multiplexers select the written data. The 23 XOR and XNOR gates are the 8 of the fault mask, the 7 that combine 8 bits of `d_i` into one parity bit, and the 8 that combine the 9 stored bits into `err_o`. In total, $9 + 8 + 23 = 40$. The split between XOR and XNOR is the tool's choice; the count of 23 follows from the design.

The census also measures the fault space. For a fault campaign this netlist has 9 storage elements that can take an SEU and 31 combinational cells whose outputs can take an SET, while the RTL named only the 9 register bits and a few signals.

> [!DEEPER] Going deeper
> **Two-dimensional parity and SECDED.** Arrange stored bits in a grid and keep one parity bit per row and one per column. Two flips in the same row leave that row's parity unchanged, but they change the parity of two columns, so the error is seen. Four flips at the corners of a rectangle change no row and no column and escape, so the smallest undetected pattern has 4 flips: the code has distance 4. A Hamming code goes further. With $m$ data bits it needs $r$ check bits such that $2^r \ge m + r + 1$, which for $m = 32$ gives $r = 6$, since $2^6 = 64 \ge 39$. One more overall parity bit gives 7 check bits and a SECDED code (single error correction, double error detection) over 39 bits. Ibex protects its register file with a SECDED code of exactly this width, 32 + 7 bits, when its secure configuration turns the code on.

<Quiz id="q6" />

## A protected register in a real core {#ibex-shadow}

Ibex builds its control and status registers from one small module, `ibex_csr`. Here is its storage, with an optional protective copy:

```verilog id="ibex-csr"
  logic [Width-1:0] rdata_q;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      rdata_q <= ResetValue;
    end else if (wr_en_i) begin
      rdata_q <= wr_data_i;
    end
  end

  assign rd_data_o = rdata_q;

  if (ShadowCopy) begin : gen_shadow
    logic [Width-1:0] shadow_q;

    always_ff @(posedge clk_i or negedge rst_ni) begin
      if (!rst_ni) begin
        shadow_q <= ~ResetValue;
      end else if (wr_en_i) begin
        shadow_q <= ~wr_data_i;
      end
    end

    assign rd_error_o = rdata_q != ~shadow_q;

  end else begin : gen_no_shadow
    assign rd_error_o = 1'b0;
  end

  `ASSERT_KNOWN(IbexCSREnValid, wr_en_i)
```

Full module: [`ibex_csr`](https://github.com/lowRISC/ibex/blob/85b41d552f14f17c3ef7e45d49f92fa216289785/rtl/ibex_csr.sv#L26-L55) in Ibex's `ibex_csr.sv`.

The first `always_ff` block is the register, reset to a parameter `ResetValue`. The generate `if` on the parameter `ShadowCopy` adds a second register only when the parameter is 1, and the generated block `gen_shadow` gives its signals hierarchical names such as `gen_shadow.shadow_q`. The shadow stores the bitwise complement of every write and resets to the complement of the reset value, and `rd_error_o` is 1 whenever `shadow_q` is not the complement of `rdata_q` (Figure 5). The last line asserts that the write enable is never `x`, the defence against X-optimism from earlier.

![Block diagram of ibex_csr. wr_data_i goes directly into the register rdata_q, which drives rd_data_o. Inside a dashed box labelled gen_shadow, present only if ShadowCopy is 1, wr_data_i passes through an inverter into the register shadow_q. A comparator checks rdata_q against the inverse of shadow_q and drives rd_error_o. Both registers share the clock, reset and write enable. A note says the inverted copy shares no input with rdata_q, so a merge of identical registers cannot remove it.](figures/shadow-csr.svg)

*Figure 5. Ibex's CSR with its shadow copy. The copy holds the complement, so Yosys keeps it and a fault that forces both registers to the same value is detected.*

Storing the complement does three jobs. The registers share no inputs, so a merge of identical cells, the optimisation of Table 1, cannot remove the copy. A tool that moves inverters across flip-flops or proves registers equal up to inversion could still relate them, so production designs also mark such registers to be kept and check the netlist. A single upset in either copy breaks the complement relation, and so does a fault that forces both registers to the same value, for example all zeros after a disturbed reset, because no value is its own complement.

Now follow the parameter chain. The CSR file instantiates `ibex_csr` for `mstatus`, `mtvec`, the PMP registers and a few others with `.ShadowCopy(ShadowCSR)`, and for the remaining registers with a constant 0. `ShadowCSR` comes from the core, and at the version this course pins the core sets it with [`localparam bit ShadowCSR = 1'b0;`](https://github.com/lowRISC/ibex/blob/85b41d552f14f17c3ef7e45d49f92fa216289785/rtl/ibex_core.sv#L193-L197). Every shadow copy is therefore compiled out, whatever the top-level `SecureIbex` setting says. In its secure configuration the core relies on other fault defences, chief among them a [lockstep copy](/fault-countermeasures-in-hardware): a second instance of the whole core runs one or more cycles behind the first, and the outputs of the two are compared. Someone who read only `ibex_csr.sv` would have concluded that Ibex's CSRs are duplicated.

<Quiz id="q7" />

<Quiz id="q8" />

## Chisel in brief {#chisel}

Rocket and BOOM, the RISC-V cores from Berkeley, are written in Chisel, a hardware construction language embedded in Scala. A Chisel program is a generator: Scala code runs, decides from its parameters how many units to build, and produces a circuit. A compiler, firtool from the CIRCT project, turns that circuit into Verilog, which simulators and synthesis tools read and which a security reviewer is often handed.

Chisel's documentation shows a counter that wraps at `max`. The register is created by `RegInit(0.U(w.W))`, with reset value 0 and a width `w` taken from `max`, and its update is `x := Mux(x === max, 0.U, x + 1.U)`. Table 2 maps the pieces to SystemVerilog.

| Chisel | Meaning | SystemVerilog equivalent |
|---|---|---|
| `RegInit(v)` | register with reset value `v` | `always_ff` with a reset branch |
| `Reg(t)`, `RegNext(in)` | register without a reset value | `always_ff` without a reset branch |
| `x := e` | `e` is the next value of `x` | `x_d = e` and `x_q <= x_d` |
| `Wire`, `when` / `otherwise` | combinational node, conditional connections, last one wins | `always_comb` with defaults first |
| `Mux(c, a, b)`, `===` | 2-way multiplexer, equality | `c ? a : b`, `==` |

*Table 2. Chisel constructs and their SystemVerilog counterparts.*

The clock and reset are implicit, which removes the `always_ff` boilerplate. On the right of `:=` the name `x` means the register's output and on the left its input, so one name plays the roles of `_q` and `_d`. Three points matter when reading Chisel for security.

- **Missing resets look different.** A register made with `Reg` or `RegNext` does not change when reset is asserted, so the CWE-1271 bug of the [X-optimism section](#x-optimism) appears in Chisel as a `Reg` where a `RegInit` was needed.
- **The reset type is inferred.** For backwards compatibility, the implicit reset of a top-level module is a `Bool`, which gives a synchronous reset. A module that mixes in `RequireAsyncReset` gets an asynchronous one. A reviewer checking when a lock bit becomes valid after power-up must know which it is.
- **Generated Verilog carries simulation-only code.** CIRCT writes registers as plain `always` blocks, because a variable assigned in `always_ff` may not also be given a value in an `initial` block, and adds such an `initial` block, guarded by `` `ifndef SYNTHESIS ``, that fills the registers with random values when the macro `RANDOMIZE_REG_INIT` is defined. Simulation of the generated Verilog may therefore start such a register at a random value, at `x`, or at 0 depending on the macros, while synthesis ignores the block. This is the simulation/synthesis split of this chapter, built in by the compiler.

Generated Verilog also gives temporary signals machine-made names, so read the Chisel source for the designer's intent and the Verilog for what was built.

## A last exercise {#exercise}

**Problem.** A privilege decoder in a small core takes the 2-bit mode, encoded as in Ibex (`2'b11` M-mode, `2'b01` S-mode, `2'b00` U-mode, `2'b10` reserved), and drives `can_csr_o`, which allows access to machine-level CSRs. The designer writes it as an `always_comb` block with a `unique case` that has three items: M-mode sets `can_csr_o` to 1, and S-mode and U-mode set it to 0. There is no `default` and no assignment before the `case`. Every test passes. What can a simulator and a synthesis tool each do with the mode `2'b10`, and how should the block be written?

> [!SOLUTION] Show solution
>
> 1. In simulation, the mode `2'b10` matches no item. `unique case` reports a warning, and because nothing assigns `can_csr_o` on that path, the output keeps its previous value. If the core reaches `2'b10` right after M-mode, the simulator shows access still allowed.
> 2. In synthesis, `unique` tells the tool that one of the three items always matches, so the value `2'b10` is a "don't care". The tool may map it to whatever logic is smallest. Allowing access only when the mode is `2'b11` needs both mode bits, while allowing it whenever the top bit is 1 needs one, so the tool may grant machine-level CSR access to the reserved mode.
> 3. A tool that ignores the promise sees a path that leaves `can_csr_o` unassigned, the latch of the experiment above, which a linter reports and Yosys refuses in an `always_comb` block. Which of these outcomes a tool picks is its own choice, and none of them is the intended logic.
> 4. The fix assigns the safe value `can_csr_o = 1'b0;` before the `case`, keeps an item for M-mode only, and adds a `default` that leaves the 0 in place. Unlisted encodings, today's reserved one and any added later, are then denied in simulation and in silicon alike.
> 5. A concurrent assertion that the mode is never `2'b10` and never `x` turns a later decoding bug into a failing test.

The [next chapter](/verilator-and-iverilog-for-security-labs) turns a locked counter into a fault campaign: it builds the design with Verilator, forces faults from a C++ testbench, and reads the results as waveforms.

## Sources {#sources}

- IEEE Standard for SystemVerilog, IEEE 1800-2017: procedures (`always_comb`, `always_ff`, `always_latch`), conditional and case statements, `unique` and `priority`, the conditional operator with an unknown condition, assertions.
- S. Sutherland, *RTL Modeling with SystemVerilog for Simulation and Synthesis*, 2017.
- lowRISC, *Verilog Coding Style Guide*.
- YosysHQ, *Yosys manual*: a primer on digital circuit synthesis, and the synthesis starter.
- W. Snyder et al., *Verilator User's Guide*: input languages, errors and warnings.
- MITRE, CWE-1271, "Uninitialized Value on Reset for Registers Holding Security Settings", and CWE-1461, "Hardware Simulation / Synthesis Mismatch".
- Chisel documentation: sequential circuits and reset. CIRCT documentation: the Seq dialect rationale, on register initialisation.
- lowRISC, Ibex source code: `ibex_pkg.sv`, `ibex_pmp.sv`, `ibex_csr.sv`, `ibex_cs_registers.sv`, `ibex_core.sv` and `ibex_top.sv`.
