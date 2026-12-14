---
title: "Appendix: Describing Hardware in Verilog"
slug: "verilog-fundamentals"
date: "2025-06-12T18:52:20.223Z"
updated: "2026-12-13"
description: "Verilog for the circuits of this series: modules and ports, wire and reg, continuous assignment, combinational and clocked always blocks, blocking and nonblocking assignment, generate loops, parameters, state machines, a UART transmitter, and which constructs synthesize."
tags: ["verilog", "hdl", "digital-design", "fpga", "computer-architecture", "state-machines", "uart"]
series: "coa"
series_order: 54
teaches: ["modules-and-ports", "wire-vs-reg", "continuous-assign", "always-blocks", "blocking-vs-nonblocking", "generate-loops", "fsm-coding", "parameters", "synthesizable-subset", "uart-transmitter"]
mentions: ["full-adder", "ripple-carry-delay", "add-sub-unit-with-xor", "overflow-from-carries", "step-counter-and-decoder", "hardwired-control-unit", "memory-delay-handling", "pc-enable-logic", "asynchronous-start-stop-format", "receiver-sampling-16x", "fpga-devices", "cad-flow-to-fpga", "latch-inference", "testbench", "four-valued-logic", "metastability", "register-file-ports", "fixed-vs-round-robin-priority", "tri-state-bus-driving"]
prerequisites: ["embedded-design-and-fpgas", "computer-arithmetic-from-fast-adders-to-floating-point", "control-signals-and-hardwired-control", "serial-interfaces-and-usb"]
merged_from: ["verilog-fundamentals"]
---

The chapters of this series drew circuits as diagrams and logic expressions: a full adder, a ripple-carry adder, the step counter and signal generator of a hardwired control unit, the start-stop format of a serial line. [The previous chapter](/embedded-design-and-fpgas) showed that an FPGA turns such circuits into working hardware without fabricating a chip, and that designers describe them in a hardware description language. This appendix teaches the one most used in teaching and in industry, Verilog, by writing those same circuits in it and running them.

**Prerequisites:** the [full adder and ripple-carry adder](/computer-arithmetic-from-fast-adders-to-floating-point#ripple-carry), the [hardwired control unit](/control-signals-and-hardwired-control#control-unit) and the [start-stop format](/serial-interfaces-and-usb#start-stop). The designs are plain Verilog-2001 unless a sentence says otherwise, the testbenches use a few SystemVerilog conveniences, and every output shown comes from simulating them with Icarus Verilog.

## One description, two uses {#two-uses}

A Verilog file looks like a program, but it describes a circuit. Two kinds of tools read it, as Figure 1 shows.

![A Verilog description feeds two paths. Simulation: a testbench drives the inputs, the simulator computes every signal over time, and the result is printed values and waveforms. Synthesis: the description becomes logic gates, adders and flip-flops, these are mapped to 4-input lookup tables and flip-flops, and a configuration file programs the FPGA.](figures/flow.svg)

*Figure 1. The same description is simulated to check it and synthesized to build it.*

A **simulator** computes the value of every signal over time, with inputs supplied by a separate Verilog module called a **testbench**. Simulation is how a design is debugged: it shows every internal wire at every instant, which no oscilloscope can do on a chip.

A **synthesis tool** turns the description into logic gates and flip-flops. For an FPGA these are then mapped onto its [logic elements](/embedded-design-and-fpgas#fpga-devices). A logic element holds a lookup table (LUT) of 4 to 6 inputs plus a flip-flop. A 4-input LUT is a 16-entry memory, so it can produce any function of its 4 inputs. Place-and-route chooses which elements to use and how to wire them, and the result is the [configuration file](/embedded-design-and-fpgas#cad-flow) that programs the FPGA at power-on.

The two tools accept different subsets of the language. Everything synthesizable can be simulated, but much of what a testbench uses (delays, printing, waiting) has no hardware meaning. Knowing which constructs belong to which tool is a basic Verilog skill, and the [section on synthesis](#synthesis) collects the rules.

## Modules, ports and gates {#modules}

A **module** is a circuit with named terminals, its **ports**. Each port has a direction (`input`, `output` or `inout`) and a width. Here is one stage of an adder, written with Verilog's built-in logic gates.

```verilog title="full_adder.v"
`timescale 1ns/1ns
// One stage of an adder, built from gates. Each gate takes 1 time unit.
module full_adder (
    input  x, y, cin,
    output s, cout
);
    wire xy, xc, yc;              // the three pair terms of the carry

    xor #1 g_sum (s, x, y, cin);  // 1 when an odd number of inputs are 1
    and #1 g_xy  (xy, x, y);
    and #1 g_xc  (xc, x, cin);
    and #1 g_yc  (yc, y, cin);
    or  #1 g_cy  (cout, xy, xc, yc); // majority: at least two inputs are 1
endmodule
```

This is the circuit of $s_i = x_i \oplus y_i \oplus c_i$ and $c_{i+1} = x_i y_i + x_i c_i + y_i c_i$, line for line.

- A built-in logic gate is written `type #delay name (output, inputs...)`. The output comes first, and `and`, `or` and `xor` accept any number of inputs.
- `#1` is a delay of one time unit, which the `` `timescale `` line sets to 1 ns. Counting a 3-input XOR as one gate delay matches the gate delay model of the adder chapter. Delays matter only to the simulator; synthesis ignores them.
- `xy`, `xc` and `yc` are internal wires, visible only inside the module.
- `g_sum` and the other names are **instance names**. Every piece of hardware in a design has a path such as `top.stage[2].fa.g_cy`, and a simulator can display any of them.

A width is written as a range, MSB first: `input [7:0] data` is 8 bits with `data[7]` the most significant. Constants carry a size, a base and a value: `4'b1011` is 4 binary digits, `8'hFF` is 255 in 8 bits, `16'd300` is decimal, and underscores may separate digits, as in `50_000_000`. A constant without a size, such as `300`, is treated as a 32-bit signed number.

Each bit can take one of four values. Besides 0 and 1 there is `x`, unknown, and `z`, high impedance: a wire that nothing drives, or the floating state of a [tri-state bus driver](/datapath-and-control#buses). A simulator starts every variable at `x`, so a register that is never reset stays `x`, and `x` spreads through every logic gate whose output depends on it.

## Nets and variables: wire and reg {#wire-reg}

Verilog has two kinds of signals, and the rules for each are a classic source of confusion.

A **net**, usually declared `wire`, is a connection. It has no memory. Its value is set at every instant by whatever drives it: the output of a logic gate, a module output, or a continuous `assign`. A wire with no driver is `z`. A wire with two drivers that disagree is `x` in simulation and a short circuit in hardware.

A **variable**, usually declared `reg`, is written only inside procedural blocks (`always` and `initial`) and keeps the last value assigned to it until the next assignment. Ports are wires unless declared otherwise, so a module that assigns an output inside an `always` block declares it `output reg`.

The name `reg` misleads. A `reg` assigned in a combinational block becomes plain logic gates, and a `reg` assigned in a clocked block becomes a flip-flop. The kind of block decides what hardware results; the keyword only says which statements may assign the signal. SystemVerilog adds `logic`, which may be used in either role and avoids the misleading name.

Vectors can be sliced and joined:

- `data[31:24]` is a **part-select** and `data[i]` a **bit-select**. A bit-select with a variable index is legal and becomes a multiplexer. A part-select needs constant bounds, so a byte chosen at run time is written with the **indexed part-select** `data[k*8 +: 8]`, "8 bits starting at bit $8k$". For `data = 32'hDEADBEEF` and $k = 2$ it gives `8'hAD`.
- `{a, b}` **concatenates** and `{4{a}}` **replicates**. Together they sign-extend: the I-format immediate of RISC-V is `{{20{ir[31]}}, ir[31:20]}`, twenty copies of the sign bit followed by the 12 immediate bits. The immediate of `lw x9, 20(x8)` becomes 20, and an offset of $-20$ (12 bits 0xFEC) becomes 0xFFFFFFEC.

A memory is an array of vectors, `reg [31:0] regs [0:31]`: 32 words of 32 bits. Such an **unpacked** array is accessed one element at a time, as `regs[5]`. It cannot be assigned to a 1024-bit wire in one step.

> [!WARNING]
> An identifier used without a declaration on the left of an `assign` or in a port connection silently becomes a 1-bit wire. A misspelled 32-bit signal then quietly carries 1 bit. Putting `` `default_nettype none `` at the top of each file turns this into an error.

> [!DEEPER] Going deeper: packed arrays and multiple drivers
> SystemVerilog adds **packed** arrays, such as `logic [15:0][7:0] pa`. That is 16 bytes laid out as one 128-bit vector: `pa[1]` is bits 15 to 8, and `pa` can be assigned to a 128-bit wire directly. Plain Verilog has no packed arrays of more than one dimension; there a flat view is built with a generate loop or a concatenation.
>
> Several drivers on one net are legal, and Verilog resolves them bit by bit: `z` loses to any driven value, and 0 against 1 gives `x`. Tri-state buses rely on this, with every driver but one at `z`. A plain `wire` with two always-active drivers is a mistake, and lint tools flag it.

<Quiz id="q1" />

## Continuous assignment and expression width {#assign}

A **continuous assignment** describes combinational logic as an expression, as in `assign sum = a + b;`. The simulator re-evaluates the right side whenever any operand changes, and the wire follows. Without a delay, the new value appears in the same simulation time step. A real circuit takes its propagation delay, which the `#1` of the full adder models. The conditional operator gives a multiplexer, `assign y = sel ? in1 : in0;`, and nested conditionals give a chain of multiplexers.

The operators resemble C's, with additions for hardware. The **reduction** operators apply to all bits of one vector: `&v` is 1 when every bit is 1, `|v` when any bit is 1, and `^v` gives the parity. `>>>` is an arithmetic shift for signed values. `==` gives `x` when an `x` or `z` bit makes the answer uncertain, while the simulation-only `===` compares `x` and `z` bits literally.

The rule that trips up most people is **expression width**. Verilog first finds the width of the whole expression, the largest operand or the target of the assignment, and evaluates every operand at that width. A carry out written as `(a + b + cin) > 8'hFF` with 8-bit `a` and `b` is always 0. The comparison's operands are all 8 bits wide, so `a + b + cin` is computed in 8 bits and wraps. With $a = 200$ and $b = 100$ the sum is 44, and 44 is not greater than 255. The correct form makes the target 9 bits wide, `assign {cout, sum} = a + b + cin;`. Now the expression is evaluated in 9 bits, giving 300, so `cout` is 1 and `sum` is 44. The same rule makes `wire [8:0] s9 = a + b;` hold 300.

<Quiz id="q2" />

## Hierarchy, parameters and generate loops {#generate}

Large circuits are built by **instantiating** smaller modules. A ripple-carry adder is $N$ full adders in a row, and a **generate loop** writes them for any $N$:

```verilog title="rca.v"
`timescale 1ns/1ns
// An N-bit ripple-carry adder: N full adders in a row.
module rca #(parameter N = 4) (
    input  [N-1:0] x, y,
    input          c0,
    output [N-1:0] s,
    output         cn,
    output         v               // signed overflow
);
    wire [N:0] c;                  // c[i] is the carry into stage i
    assign c[0] = c0;
    assign cn   = c[N];
    xor #1 g_v (v, c[N], c[N-1]);  // overflow = c_n XOR c_(n-1)

    genvar i;
    generate
        for (i = 0; i < N; i = i + 1) begin : stage
            full_adder fa (.x(x[i]), .y(y[i]), .cin(c[i]),
                           .s(s[i]), .cout(c[i+1]));
        end
    endgenerate
endmodule
```

- **Parameters.** `N` is a constant of the module with a default of 4. Each instance may override it: `rca #(.N(16)) u16 (...)` builds a 16-bit adder from the same text. A `localparam` is a constant that cannot be overridden, used for values derived from parameters.
- **Generate loops.** The loop variable is a `genvar` and exists only while the design is elaborated. The loop does not run at simulation time; it stamps out $N$ copies of its body, each a real full adder. The label `stage` names the copies, so the third adder is `stage[2].fa`.
- **Port connections by name.** `.x(x[i])` connects port `x` of the full adder to bit `i` of this module's `x`. Connections can also be listed by position, in the order of the ports. That form breaks silently when someone reorders the ports, so named connections are the norm.

The testbench applies 1011 + 0101 (11 + 5) after all inputs have been 0, and prints every change, with time counted from the moment the inputs change:

```text output-of="tb_rca"
t=1  s=1110  c4..c1=0000
t=2  s=1110  c4..c1=0001
t=3  s=1100  c4..c1=0001
t=4  s=1100  c4..c1=0011
t=5  s=1000  c4..c1=0011
t=6  s=1000  c4..c1=0111
t=7  s=0000  c4..c1=0111
t=8  s=0000  c4..c1=1111
1011 + 0101 = 0000, carry out 1
FFFF + 0001 = 0000, c16 = 1, settled 32 after the change
3A7F + 12C5 = 4d44, c16 = 0, settled 9 after the change
```

This is the [staircase of the ripple-carry adder](/computer-arithmetic-from-fast-adders-to-floating-point#ripple-carry), produced by the logic gates themselves: $c_i$ arrives at time $2i$ and $s_i$ is final at $2i + 1$, so $c_4$ comes at 8. The simulation also shows something a timing chart hides. At time 1, bits 1, 2 and 3 of the sum are 1, because each stage first adds without its carry. They fall to 0 one by one as the carries arrive. A circuit that read the sum before time 8 would see these false values, which is why the clock must allow for the longest path. In 16 bits, FFFF + 0001 ripples a carry through every stage and settles at $2 \times 16 = 32$, while 3A7F + 12C5 settles after 9 because its longest carry chain is short. The adder has no way to report which case occurred.

<ArkitekReplay input="verify/arkitek/ripple-11-plus-5.json" label="Replay 1011 + 0101 in Arkitek" />

Arkitek draws the same adder from generate and propagate gates and treats a constant carry in of 0 as no gate at all, so for four bits it counts 7 gate delays where the full adders above take 8. The sum and the carries are the same.

<details><summary>Full program</summary>

```verilog title="tb_rca.v"
`timescale 1ns/1ns
// Testbench: apply 1011 + 0101 at t = 10 and print every change after it.
module tb_rca;
    reg  [3:0] x, y;
    reg        c0;
    wire [3:0] s;
    wire       c4, v4;
    reg  [15:0] p, q;
    wire [15:0] s16;
    wire        c16, v16;
    integer t0, last;

    rca #(.N(4))  u4  (.x(x), .y(y), .c0(c0), .s(s), .cn(c4), .v(v4));
    rca #(.N(16)) u16 (.x(p), .y(q), .c0(1'b0), .s(s16), .cn(c16), .v(v16));

    always @(u4.s or u4.c)
        if ($time >= t0 && t0 > 0)
            $display("t=%0d  s=%b  c4..c1=%b", $time - t0, s, u4.c[4:1]);
    always @(s16 or c16) last = $time;

    initial begin
        t0 = 0; x = 0; y = 0; c0 = 0; p = 0; q = 0;
        #10 t0 = 10; x = 4'b1011; y = 4'b0101;      // 11 + 5
        #20 $display("1011 + 0101 = %b, carry out %b", s, c4);
        t0 = 0;
        #10 p = 16'hFFFF; q = 16'h0001; t0 = $time; // worst case
        #50 $display("FFFF + 0001 = %h, c16 = %b, settled %0d after the change", s16, c16, last - t0);
        p = 0; q = 0;
        #50 p = 16'h3A7F; q = 16'h12C5; t0 = $time;
        #50 $display("3A7F + 12C5 = %h, c16 = %b, settled %0d after the change", s16, c16, last - t0);
        $finish;
    end
endmodule
```

</details>

**Problem.** Turn `rca` into the [add/subtract unit](/computer-arithmetic-from-fast-adders-to-floating-point#add-sub-unit): an input `sub` makes it compute $x - y$, with one XOR gate per bit in front of the adder, each with a delay of 1. Compute $2 - 5$ and $-6 - 4$ in 4 bits with their overflow flags, and say when the overflow output $V$ is final in the worst case.

> [!SOLUTION] Show solution
>
> 1. The XOR gates are one line with the replication operator, `assign #1 yp = y ^ {N{sub}};`. The adder gets `yp` in place of `y`, and its carry in is `.c0(sub)`, which adds the 1 of the two's complement.
> 2. $2 - 5$: $y' = 1010$, and $0010 + 1010 + 1 = 1101$, which is $-3$. Both $c_4$ and $c_3$ are 0, so $V = 0$. The simulation prints `0010 - 0101 = 1101 (-3), v=0`.
> 3. $-6 - 4$: $y' = 1011$, and $1010 + 1011 + 1$ gives 0110 with $c_4 = 1$ and $c_3 = 0$, so $V = 1$. The true answer $-10$ does not fit in 4 bits, and the simulation prints `v=1`.
> 4. Timing: $y'$ is ready at 1, each stage adds 2, so $c_n$ is ready at $2n + 1$ and $V$, one XOR later, at
>
>    $$
>    2n + 2 = 2 \times 4 + 2 = 10.
>    $$
>
>    Subtracting 0000 from 0000 right after an all-zero addition shows it: $y'$ becomes 1111 and a carry ripples through all four stages. The simulated $V$ goes to 1 at time 8, when $c_3$ has arrived but $c_4$ has not, and back to 0 at time 10.

<Quiz id="q3" />

> [!ARKITEK] Practice in Arkitek
> - [The carry that ripples](arkitek:lesson/add6-ripple) steps a carry through a ripple adder one gate delay at a time and compares it with a faster adder.
> - [The worst operands](arkitek:exercise/add6-x-worst-operands) asks which operands make a ripple-carry adder take longest.
> - [The Adder lab](arkitek:lab/adder) draws adders of 4 to 64 bits down to their logic gates and marks the path the carry takes.

## Testbenches {#testbench}

A testbench is a module with no ports. It declares a `reg` for each input of the design under test, which it drives, and a `wire` for each output, which it watches. It uses constructs that exist only in simulation:

- `initial begin ... end` runs once, starting at time 0. Inside it, `#10` waits 10 time units and `@(negedge clk)` waits for a falling clock edge.
- `always #5 clk = ~clk;` makes a clock with a period of 10 units.
- `$display` prints like `printf`, with `%b`, `%h` and `%d` (and `%0d` without padding); `$monitor` prints whenever one of its arguments changes; `$time` is the current time; `$finish` ends the run.
- `$dumpfile("w.vcd"); $dumpvars;` writes every signal to a file that a waveform viewer such as GTKWave displays.
- `$readmemh("words.hex", mem)` loads a memory from a file of hex numbers.

A testbench should change inputs away from the clock edge the design samples, for example on the falling edge. Inputs changed at the same instant as the rising edge race against the flip-flops that read them (the [section on assignments](#blocking) explains why).

The testbench for the [decoder below](#comb-always) loads seven instruction words produced by the RISC-V assembler, `add`, `addi`, `lw`, `sw`, `beq`, `jal` and `jalr`, and checks that each turns on the right line.

A **task** groups testbench steps under a name, can wait for clock edges, and is called like a statement: a task `write_word(addr, data)` that waits for two edges is a handy way to drive a bus. A **function** computes a value in zero time, has no timing controls, and is synthesizable, so it appears in designs as well as testbenches. A task that waits for clock edges cannot be synthesized, even when it is called from inside a clocked block.

## Combinational always blocks {#comb-always}

Logic that is awkward as one expression, such as a decoder, is written as an `always @(*)` block. The `@(*)` makes the block rerun whenever any signal it reads changes, so it behaves like logic gates. Here is the instruction decoder of the [hardwired control unit](/control-signals-and-hardwired-control#control-unit), which turns on one line for the group of the RISC-V instruction in IR:

```verilog title="decoder.v"
// The instruction decoder of a hardwired control unit: one output line per group.
module decoder (
    input      [6:0] opcode,     // bits 6-0 of a RISC-V instruction
    output reg [6:0] grp         // one-hot: ALU, ALUI, Load, Store, Branch, JAL, JALR
);
    localparam ALU = 0, ALUI = 1, LOAD = 2, STORE = 3,
               BRANCH = 4, JAL = 5, JALR = 6;

    always @(*) begin
        grp = 7'b0;              // default first: no line is on
        case (opcode)
            7'b0110011: grp[ALU]    = 1'b1;
            7'b0010011: grp[ALUI]   = 1'b1;
            7'b0000011: grp[LOAD]   = 1'b1;
            7'b0100011: grp[STORE]  = 1'b1;
            7'b1100011: grp[BRANCH] = 1'b1;
            7'b1101111: grp[JAL]    = 1'b1;
            7'b1100111: grp[JALR]   = 1'b1;
        endcase
    end
endmodule
```

Fed the assembled words, it prints `0000001` for `add` (opcode 0110011), `0000100` for `lw` (0000011), `0010000` for `beq` (1100011), and `0000000` for the word 0, which is not a valid instruction.

The rule for a combinational block is: **every output is assigned on every path through the block.** If some path leaves `grp` unassigned, the block must remember the old value, and the only hardware that remembers without a clock is a **latch**. The line `grp = 7'b0;` before the `case` guarantees an assignment. The case arms then set one bit each; without that first line, every opcode would leave six of the seven bits unassigned. A `default:` arm or a final `else` covers only the cases no branch lists. It prevents a latch only when every branch assigns every output, which these arms do not, because each sets one bit. That is why the assignment before the `case` is the safer habit. Latches are almost always a bug in such logic: their output follows their input while enabled, which makes timing hard to analyse.

> [!REALRUN] On a real machine
> A cut-down decoder with two opcodes and no default line was given to the Yosys synthesis tool. It reports the latch and builds two latch cells:
>
> ```text
> Latch inferred for signal `\decoder_latch.\grp' from process `\decoder_latch.$proc$latch.v:7$1': $auto$proc_dlatch.cc:432:proc_dlatch$22
>      $_DLATCH_N_                     2
> ```
>
> For the complete decoder above it reports `No latch inferred for signal`.

The `case` statement compares its expression with each item in order and takes the first that matches. When the items are distinct, as here, the order does not matter and synthesis builds a parallel decoder. An `if`/`else if` chain always has priority, since the first true condition wins. The `casez` variant of `case` treats `?` in an item as "any bit", which writes a fixed-priority arbiter compactly. With the items `4'b1???`, `4'b?1??`, `4'b??1?` and `4'b???1` in that order, each granting one requester, the items overlap and their order is the priority: `1100` matches the first two, the first match wins, and requester 3 wins whenever it asks, as in the [fixed-priority bus arbiter](/arbitration-and-interrupts#fixed-vs-round-robin). A `default:` arm gives no grant for `0000`, the only value no item matches.

> [!DEEPER] Going deeper: sensitivity lists and x in conditions
> Verilog-1995 required a list such as `always @(a or b)`. A signal missing from the list made the simulator hold a stale output while synthesis built ordinary logic gates, so simulation and hardware disagreed. `@(*)` builds the list automatically; SystemVerilog's `always_comb` also checks that the block is truly combinational.
>
> An `if (sel)` with `sel` equal to `x` takes the `else` branch in simulation, which can hide an unreset signal. Hardware has no `x`: it takes one of the branches, unpredictably. This optimism of `if` and `case` toward `x` is a known way for a simulation to pass while the hardware fails.

<Quiz id="q4" />

## Clocked always blocks {#clocked}

`always @(posedge clk)` runs once at each rising clock edge, and every variable it assigns becomes a flip-flop clocked by `clk`. Three patterns cover almost every register:

- **Synchronous reset**: `if (rst) q <= 0; else q <= d;` resets at a clock edge while `rst` is 1.
- **Asynchronous reset**: `always @(posedge clk or posedge rst)` with the same body resets the moment `rst` rises, without waiting for the clock.
- **Enable**: `else if (en) q <= d;` with no final `else`. The flip-flop keeps its value when `en` is 0. Unlike the combinational case, a missing assignment here is intended. It gives a flip-flop with an enable input, which is what the PC, IR and register file of the [control chapter](/control-signals-and-hardwired-control) need.

The [FPGA chapter](/embedded-design-and-fpgas#pio) described the edge-capture register of a parallel input port: a bit becomes 1 when its pushbutton line falls from 1 to 0, and stays 1, even after the button is released, until the processor writes 0 to it. Here it is in Verilog:

```verilog title="edge_capture.v"
// Edge-capture register of a parallel input port. A bit becomes 1 when its
// line falls from 1 to 0, and stays 1 until the processor clears it.
module edge_capture #(parameter W = 2) (
    input              clk, rst,
    input      [W-1:0] line,      // pushbutton lines, 0 while pressed
    input              wr,        // the processor writes the register
    input      [W-1:0] wdata,
    output reg [W-1:0] data,      // the lines as sampled at the last edge
    output reg [W-1:0] capture
);
    always @(posedge clk) begin
        if (rst) begin
            data    <= {W{1'b1}};
            capture <= {W{1'b0}};
        end else begin
            data    <= line;
            // keep (or overwrite) the old bits, then set those that fell
            capture <= (wr ? wdata : capture) | (data & ~line);
        end
    end
endmodule
```

`data` holds the lines as they were at the previous edge, so `data & ~line` is 1 in each bit that was 1 then and is 0 now: a falling edge. The OR keeps bits that are already set, and an edge that arrives in the same cycle as a processor write still wins. In the simulation the Hour button (bit 1) is pressed before edge 4 and released before edge 6, and the processor writes 0 at edge 8:

| Clock edge | line | data | capture |
|---|---|---|---|
| 3 | 11 | 11 | 00 |
| 4 | 01 | 01 | 10 |
| 5 | 01 | 01 | 10 |
| 6 | 11 | 11 | 10 |
| 8 (write 0) | 11 | 11 | 00 |

The captured bit outlives the press, so a polling program cannot miss a short one.

<details><summary>Full program</summary>

```verilog title="tb_edge.v"
`timescale 1ns/1ns
module tb_edge;
    reg clk = 0, rst = 1, wr = 0;
    reg  [1:0] line = 2'b11, wdata = 2'b00;
    wire [1:0] data, capture;
    integer cyc = 0;
    edge_capture #(.W(2)) pio (.clk(clk), .rst(rst), .line(line), .wr(wr),
                               .wdata(wdata), .data(data), .capture(capture));
    always #5 clk = ~clk;
    always @(posedge clk) begin
        cyc <= cyc + 1;
        #1 $display("edge %0d: line=%b wr=%b -> data=%b capture=%b", cyc, line, wr, data, capture);
    end
    initial begin
        @(negedge clk) rst = 0;              // edge 1 resets
        @(negedge clk);                      // edge 2: idle
        @(negedge clk) line = 2'b01;         // Hour (bit 1) pressed
        @(negedge clk);
        @(negedge clk) line = 2'b11;         // released
        @(negedge clk);
        @(negedge clk) wr = 1;               // processor writes 0
        @(negedge clk) wr = 0;
        @(negedge clk) $finish;
    end
endmodule
```

```text output-of="tb_edge"
edge 1: line=11 wr=0 -> data=11 capture=00
edge 2: line=11 wr=0 -> data=11 capture=00
edge 3: line=11 wr=0 -> data=11 capture=00
edge 4: line=01 wr=0 -> data=01 capture=10
edge 5: line=01 wr=0 -> data=01 capture=10
edge 6: line=11 wr=0 -> data=11 capture=10
edge 7: line=11 wr=0 -> data=11 capture=10
edge 8: line=11 wr=1 -> data=11 capture=00
edge 9: line=11 wr=0 -> data=11 capture=00
```

</details>

> [!DEEPER] Going deeper: asynchronous inputs and metastability
> A pushbutton is not synchronized to the clock. If its line changes just before a clock edge, inside the flip-flop's setup and hold window, the flip-flop can hang between 0 and 1 for a while, a state called **metastability**. Real port logic therefore passes each asynchronous input through two flip-flops in series, a **synchronizer**, before using it. The second flip-flop gives the first a whole clock period to settle. Mechanical buttons also bounce, producing several edges per press, which a counter or the software has to filter.

## Blocking and nonblocking assignment {#blocking}

Procedural blocks have two assignment operators, and choosing the wrong one changes the circuit.

- A **blocking** assignment `a = b;` takes effect at once. The next statement sees the new value, as in C.
- A **nonblocking** assignment `a <= b;` evaluates `b` at once but updates `a` only after every block triggered in the same time step has read its inputs.

So at a clock edge every `<=` reads the values from before the edge, and all registers change together, which is exactly how flip-flops sharing a clock behave. The module below writes a 3-stage shift register both ways:

```verilog title="shift3.v"
// The same three-stage shift register written twice.
module shift3 (
    input      clk, d,
    output reg a1, a2, a3,       // written with blocking =
    output reg b1, b2, b3        // written with nonblocking <=
);
    always @(posedge clk) begin
        a1 = d;                  // each statement sees the value
        a2 = a1;                 // the previous one just wrote
        a3 = a2;
    end

    always @(posedge clk) begin
        b1 <= d;                 // all right-hand sides are read first,
        b2 <= b1;                // the registers change together
        b3 <= b2;                // at the end of the time step
    end
endmodule
```

The simulation holds `d` at 0 for two edges, at 1 for edge 3 and at 0 afterwards:

| Edge | d | a1 a2 a3 (blocking) | b1 b2 b3 (nonblocking) |
|---|---|---|---|
| 1 | 0 | 000 | 0xx |
| 2 | 0 | 000 | 00x |
| 3 | 1 | 111 | 100 |
| 4 | 0 | 000 | 010 |
| 5 | 0 | 000 | 001 |

The nonblocking version shifts the 1 one stage per clock. The blocking version copies `d` into all three outputs at one edge: it is a single flip-flop whose output drives three names, and synthesis builds exactly that (Yosys reports 1 flip-flop for it and 3 for the other). The `x` values show that `b2` and `b3` start unknown until a value has shifted into them, since nothing resets them.

![Top: with blocking assignments a1 = d, a2 = a1, a3 = a2 run in order, so with d = 1 all three become 1 at one edge, and the circuit is one flip-flop whose output drives a1, a2 and a3. Bottom: with nonblocking assignments all right-hand sides are read first (d = 1, b1 = 0, b2 = 0), then b1 = 1, b2 = 0, b3 = 0 are written together, which is three flip-flops in a chain.](figures/nba.svg)

*Figure 2. One clock edge with blocking (top) and nonblocking (bottom) assignments.*

Two rules follow, and they prevent most simulation-versus-hardware surprises:

1. In a clocked block, use `<=` for every register. Then the order of the statements does not matter, and `a <= b; b <= a;` swaps two registers.
2. In a combinational block, use `=`, so that each statement sees the results of the ones before it, as a chain of logic gates would.

Each variable should be assigned from one `always` block only, and with one kind of operator. Two clocked blocks with `x = y;` in one and `y = x;` in the other form a **race**. Both run at the same edge, the language does not fix their order, and different simulators may give different answers. With `<=` the result is a clean swap whatever the order.

<details><summary>Full program</summary>

```verilog title="tb_shift3.v"
`timescale 1ns/1ns
module tb_shift3;
    reg clk = 0, d = 0;
    wire a1, a2, a3, b1, b2, b3;
    integer e = 0;
    shift3 u (.clk(clk), .d(d), .a1(a1), .a2(a2), .a3(a3), .b1(b1), .b2(b2), .b3(b3));
    always #5 clk = ~clk;
    always @(posedge clk) begin
        e = e + 1;
        #1 $display("edge %0d, d=%b: blocking a1a2a3=%b%b%b  nonblocking b1b2b3=%b%b%b",
                    e, d, a1, a2, a3, b1, b2, b3);
    end
    initial begin
        @(negedge clk); @(negedge clk);   // edges 1 and 2 with d = 0
        d = 1; @(negedge clk);            // edge 3 sees d = 1
        d = 0; @(negedge clk);            // edges 4 to 6 see d = 0
        @(negedge clk); @(negedge clk);
        $finish;
    end
endmodule
```

```text output-of="tb_shift3"
edge 1, d=0: blocking a1a2a3=000  nonblocking b1b2b3=0xx
edge 2, d=0: blocking a1a2a3=000  nonblocking b1b2b3=00x
edge 3, d=1: blocking a1a2a3=111  nonblocking b1b2b3=100
edge 4, d=0: blocking a1a2a3=000  nonblocking b1b2b3=010
edge 5, d=0: blocking a1a2a3=000  nonblocking b1b2b3=001
edge 6, d=0: blocking a1a2a3=000  nonblocking b1b2b3=000
```

</details>

<Quiz id="q5" />

## Finite-state machines: the step counter {#fsm}

Every sequential controller is a **finite-state machine** with three parts: a **state register**, **next-state logic** that computes the following state from the present state and the inputs, and **output logic**. Outputs that depend only on the state are **Moore** outputs; outputs that also depend on the inputs are **Mealy** outputs, which react within the same cycle.

The step counter of the [hardwired control unit](/control-signals-and-hardwired-control#memory-delay) is such a machine. Its states are the steps T1 to T5, it advances when Counter_enable is 1, and the control signal generator is its output logic. The version below handles the Load group; the expressions are the ones derived in that chapter.

```verilog title="step_ctrl.v"
// Step counter and part of the control signal generator of the hardwired
// control unit (Load group only). WRONG_PCE = 1 builds PC_enable = T1.
module step_ctrl #(parameter WRONG_PCE = 0) (
    input            clk, rst,
    input            load,       // decoder line: IR holds a load
    input            mfc,        // memory function completed
    output reg [5:1] T,          // one-hot step counter, T[1] .. T[5]
    output           ma_select, mem_read, wmfc, ir_enable,
    output           pc_enable, rf_write, cen
);
    assign ma_select = T[1];
    assign mem_read  = T[1] | (T[4] & load);
    assign wmfc      = T[1] | (T[4] & load);
    assign ir_enable = T[1] & mfc;
    assign pc_enable = WRONG_PCE ? T[1] : (T[1] & mfc);
    assign rf_write  = T[5] & load;
    assign cen       = ~wmfc | mfc;            // Counter_enable

    always @(posedge clk)
        if (rst)      T <= 5'b00001;           // start in T1
        else if (cen) T <= {T[4:1], T[5]};     // rotate: T5 goes back to T1
endmodule
```

The state register uses **one-hot** encoding: five flip-flops, exactly one of them 1. The next-state logic is a rotation, `{T[4:1], T[5]}`, which moves the 1 up one position and wraps T5 to T1. The `if (cen)` without an `else` holds the state while memory has not answered. `ma_select` is a Moore output, and `ir_enable` and `pc_enable` are Mealy outputs, because they depend on the input MFC. The alternative, **binary** encoding, names the states with `localparam` and stores them in $\lceil \log_2 5 \rceil = 3$ flip-flops; it uses fewer flip-flops but needs a decoder to produce the T lines. FPGAs have a flip-flop in every logic element, so synthesis tools there often choose one-hot.

Binary-encoded machines are usually written in the **two-process** style. A clocked block does nothing but load the state register, `state <= next`, and a separate `always @(*)` block computes `next`. That block starts with `next = state`, so a state whose `case` arm leaves `next` unassigned simply holds, and no latch can appear. A single clocked process is shorter and keeps each transition beside its actions, as the UART below does; two processes separate the flip-flops from the logic, make the next state a signal you can watch in a waveform, and are the layout most style guides and interviewers expect. The program below is the step counter written this way, with the T lines decoded from the binary state. It keeps the module's name and ports, so this section's testbench runs it unchanged and prints the same table.

<details><summary>Full program</summary>

```verilog title="step_binary.v"
// The step counter of step_ctrl.v with binary-encoded states, in the
// two-process style. Same module name and ports, so tb_step.v runs it as is.
module step_ctrl #(parameter WRONG_PCE = 0) (
    input            clk, rst,
    input            load,       // decoder line: IR holds a load
    input            mfc,        // memory function completed
    output     [5:1] T,          // T lines decoded from the state
    output           ma_select, mem_read, wmfc, ir_enable,
    output           pc_enable, rf_write, cen
);
    localparam T1 = 3'd0, T2 = 3'd1, T3 = 3'd2, T4 = 3'd3, T5 = 3'd4;
    reg [2:0] state, next;

    always @(posedge clk)                      // state register only
        if (rst) state <= T1;
        else     state <= next;

    always @(*) begin                          // next-state logic
        next = state;                          // hold unless an arm moves on
        case (state)
            T1: if (cen) next = T2;
            T2: if (cen) next = T3;
            T3: if (cen) next = T4;
            T4: if (cen) next = T5;
            T5: if (cen) next = T1;
            default:     next = T1;            // codes 5, 6, 7 recover
        endcase
    end

    assign T = 5'b00001 << state;              // decoder: T1 is state 0
    assign ma_select = T[1];
    assign mem_read  = T[1] | (T[4] & load);
    assign wmfc      = T[1] | (T[4] & load);
    assign ir_enable = T[1] & mfc;
    assign pc_enable = WRONG_PCE ? T[1] : (T[1] & mfc);
    assign rf_write  = T[5] & load;
    assign cen       = ~wmfc | mfc;            // Counter_enable
endmodule
```

</details>

![Five states T1 to T5 in a row, labelled fetch, decode, ALU, memory and write. A black arrow leads from each state to the next and from T5 back to T1, taken at a clock edge when Counter_enable (cen) is 1. T1 and T4 have orange self-loops labelled cen = 0: the counter holds there while a memory access waits for MFC.](figures/step-counter.svg)

*Figure 3. The step counter as a state machine. The self-loops are the waits for memory.*

The testbench runs `lw x9, 20(x8)` at address 0x2000. Its fetch misses in the cache and takes four cycles, and its data read hits. It runs a second copy of the module built with `WRONG_PCE = 1` beside the first:

| Cycle | Step | MEM_read | WMFC | MFC | Counter_enable | PC_enable | PC | PC if PC_enable = T1 |
|---|---|---|---|---|---|---|---|---|
| 1 | T1 | 1 | 1 | 0 | 0 | 0 | 2000 | 2000 |
| 2 | T1 | 1 | 1 | 0 | 0 | 0 | 2000 | 2004 |
| 3 | T1 | 1 | 1 | 0 | 0 | 0 | 2000 | 2008 |
| 4 | T1 | 1 | 1 | 1 | 1 | 1 | 2000 | 200C |
| 5 | T2 | 0 | 0 | 0 | 1 | 0 | 2004 | 2010 |
| 6 | T3 | 0 | 0 | 0 | 1 | 0 | 2004 | 2010 |
| 7 | T4 | 1 | 1 | 1 | 1 | 0 | 2004 | 2010 |
| 8 | T5 | 0 | 0 | 0 | 1 | 0 | 2004 | 2010 |

These are the waveforms of the control chapter, now produced by the circuit itself. The counter stays at T1 for four cycles, the instruction takes 8 cycles, and the correct PC moves once, to 0x2004. With PC_enable = T1, the PC advances in each cycle of the long fetch and ends at 0x2010, 12 bytes too far.

<details><summary>Full program</summary>

```verilog title="tb_step.v"
`timescale 1ns/1ns
// lw x9, 20(x8) at 0x2000: the fetch misses and takes 4 cycles, the data read hits.
module tb_step;
    reg clk = 0, rst = 1, load = 0;
    reg  [15:0] pc_ok = 16'h2000, pc_bad = 16'h2000;
    integer cyc = 0, waited = 0, access = 0;
    wire [5:1] T, T2;
    wire ma, mr, wm, ire, pce, rfw, cen;
    wire ma2, mr2, wm2, ire2, pce2, rfw2, cen2;
    wire mfc = mr && ((access == 0) ? (waited == 3) : 1'b1);  // latency 4, then 1
    step_ctrl #(.WRONG_PCE(0)) ok  (clk, rst, load, mfc, T,  ma,  mr,  wm,  ire,  pce,  rfw,  cen);
    step_ctrl #(.WRONG_PCE(1)) bad (clk, rst, load, mfc, T2, ma2, mr2, wm2, ire2, pce2, rfw2, cen2);
    always #5 clk = ~clk;
    initial $display("cyc  T  MA MEMr WMFC MFC cen PCe IRe RFw   PC  | PC if PC_enable = T1");
    always @(posedge clk) if (!rst) begin
        cyc = cyc + 1;  // printed before the edge's updates take effect
        $display("%3d  T%0d  %b   %b    %b    %b   %b   %b   %b   %b  %h | %h", cyc,
                 (T[1] ? 1 : T[2] ? 2 : T[3] ? 3 : T[4] ? 4 : 5),
                 ma, mr, wm, mfc, cen, pce, ire, rfw, pc_ok, pc_bad);
        if (pce)  pc_ok  <= pc_ok + 4;
        if (pce2) pc_bad <= pc_bad + 4;
        if (ire) load <= 1;                        // IR now holds the load
        if (mr) begin
            if (mfc) begin access <= access + 1; waited <= 0; end
            else waited <= waited + 1;
        end
        if (T[5]) begin #1 $display("next fetch at %h; with PC_enable = T1 it would be %h", pc_ok, pc_bad); $finish; end
    end
    initial begin @(negedge clk) rst = 0; end
endmodule
```

```text output-of="tb_step"
cyc  T  MA MEMr WMFC MFC cen PCe IRe RFw   PC  | PC if PC_enable = T1
  1  T1  1   1    1    0   0   0   0   0  2000 | 2000
  2  T1  1   1    1    0   0   0   0   0  2000 | 2004
  3  T1  1   1    1    0   0   0   0   0  2000 | 2008
  4  T1  1   1    1    1   1   1   1   0  2000 | 200c
  5  T2  0   0    0    0   1   0   0   0  2004 | 2010
  6  T3  0   0    0    0   1   0   0   0  2004 | 2010
  7  T4  0   1    1    1   1   0   0   0  2004 | 2010
  8  T5  0   0    0    0   1   0   0   1  2004 | 2010
next fetch at 2004; with PC_enable = T1 it would be 2010
```

</details>

A one-hot register that somehow held two 1s, or none, would stay wrong forever, since the rotation preserves the number of 1s. Reset is what makes the machine start in a legal state. Binary-encoded machines add a `default:` arm to their `case` that sends unused codes back to a known state.

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [The step counter and its gating](arkitek:lesson/cud13-counter) shows a load held in its step while the memory has not answered, and released when it has.
> - [What holds the counter](arkitek:exercise/cud13-x-gate) asks in which cycle the gated step clock stays low.
> - [Steps and held cycles](arkitek:exercise/cud13-x-held) asks how many clock cycles a load takes when every memory access adds 2 wait states.

## A UART transmitter {#uart}

A UART sends a byte in the [start-stop format](/serial-interfaces-and-usb#start-stop): the idle line is 1, a start bit 0 announces the character, 8 data bits follow with the least significant first, and a stop bit 1 ends it. The transmitter below is a state machine with named, binary-encoded states, plus two counters and a shift register. Its parameters are the clock frequency and the baud rate, and a `localparam` derives the number of clock cycles per bit, $50\,000\,000 / 115\,200 = 434$ with integer division, the divisor that the [simple microcontroller](/embedded-systems-and-microcontrollers#serial-interface) keeps in its DIV register when its transmit clock ticks once per bit. The function `$clog2`, part of the language since its 2005 revision, gives the width of the counter that counts 0 to 433: `$clog2(434)` is 9. The heart of it is the clocked block:

```verilog title="uart_tx.v (state machine)"
    wire last = (ticks == CLKS_PER_BIT - 1);   // the final clock of a bit
    assign busy = (state != IDLE);

    always @(posedge clk) begin
        if (rst) begin
            state <= IDLE; tx <= 1'b1; ticks <= 0; nbit <= 0;
        end else begin
            ticks <= (state == IDLE || last) ? 0 : ticks + 1;
            case (state)
                IDLE:  if (send) begin
                           shreg <= data; tx <= 1'b0; state <= START;
                       end
                START: if (last) begin
                           tx <= shreg[0]; state <= DATA;
                       end
                DATA:  if (last) begin
                           shreg <= shreg >> 1;
                           nbit  <= nbit + 1;
                           if (nbit == 7) begin tx <= 1'b1; state <= STOP; end
                           else           tx <= shreg[1];
                       end
                STOP:  if (last) state <= IDLE;
            endcase
        end
    end
```

- `ticks` counts the clock cycles of the current bit, and `last` marks the final one. Every state except IDLE waits for `last` before moving on, so every bit lasts exactly `CLKS_PER_BIT` cycles.
- In DATA, `shreg` shifts right after each bit, so the next bit to send is always `shreg[1]` at the moment of the shift. `nbit` counts the data bits, and the 3-bit counter wraps from 7 to 0, ready for the next byte.
- `tx` is a register. Driving the line from a flip-flop means it changes only at clock edges and never glitches, which matters on a wire leaving the chip.

The testbench overrides the parameters to give 4 clock cycles per bit and sends K, 0x4B. Sampled in the middle of each bit time, the line reads `0 1 1 0 1 0 0 1 0 1 1`: the start bit, the bits of 0100 1011 from the least significant end, the stop bit and the idle line, as in Figure 4. A second instance with the default parameters stays busy for 4340 clock cycles, which at 50 MHz is 86.8 µs.

![The tx line over twelve bit slots: idle at 1, the start bit S at 0, the data bits b0 to b7 of K = 0x4B, which are 1, 1, 0, 1, 0, 0, 1, 0 (least significant bit first), the stop bit P at 1, and idle at 1 again. Each bit lasts CLKS_PER_BIT clock cycles.](figures/uart-frame.svg)

*Figure 4. The line while the transmitter sends K.*

<details><summary>Full program</summary>

```verilog title="uart_tx.v"
// UART transmitter: 1 start bit (0), 8 data bits LSB first, 1 stop bit (1).
module uart_tx #(
    parameter CLOCK_HZ = 50_000_000,
    parameter BAUD     = 115_200
) (
    input            clk, rst,
    input            send,       // start a frame with the byte on data
    input      [7:0] data,
    output reg       tx,         // the serial line, 1 when idle
    output           busy
);
    localparam CLKS_PER_BIT = CLOCK_HZ / BAUD;
    localparam CW = $clog2(CLKS_PER_BIT);   // bits to count 0 .. CLKS_PER_BIT-1
    localparam IDLE = 2'd0, START = 2'd1, DATA = 2'd2, STOP = 2'd3;

    reg [1:0]    state;
    reg [CW-1:0] ticks;          // clocks spent in the current bit
    reg [2:0]    nbit;           // which data bit is on the line
    reg [7:0]    shreg;          // the byte, shifted right after each bit
    wire last = (ticks == CLKS_PER_BIT - 1);   // the final clock of a bit
    assign busy = (state != IDLE);

    always @(posedge clk) begin
        if (rst) begin
            state <= IDLE; tx <= 1'b1; ticks <= 0; nbit <= 0;
        end else begin
            ticks <= (state == IDLE || last) ? 0 : ticks + 1;
            case (state)
                IDLE:  if (send) begin
                           shreg <= data; tx <= 1'b0; state <= START;
                       end
                START: if (last) begin
                           tx <= shreg[0]; state <= DATA;
                       end
                DATA:  if (last) begin
                           shreg <= shreg >> 1;
                           nbit  <= nbit + 1;
                           if (nbit == 7) begin tx <= 1'b1; state <= STOP; end
                           else           tx <= shreg[1];
                       end
                STOP:  if (last) state <= IDLE;
            endcase
        end
    end
endmodule
```

```verilog title="tb_uart.v"
`timescale 1ns/1ns
// Send 'K' (0x4B) with 4 clocks per bit and sample tx in the middle of each bit;
// then time one frame at 50 MHz and 115200 baud.
module tb_uart;
    reg clk = 0, rst = 1, send = 0;
    reg [7:0] data = 8'h4B;
    wire tx, busy, tx2, busy2;
    integer k, tstart, tidle;
    uart_tx #(.CLOCK_HZ(400), .BAUD(100)) demo (clk, rst, send, data, tx, busy);
    uart_tx full (clk, rst, send, data, tx2, busy2);   // defaults: 50 MHz, 115200 baud
    always #10 clk = ~clk;                            // 20 ns period: 50 MHz
    initial begin
        $display("clocks per bit: %0d and %0d; tick counter widths %0d and %0d bits",
                 demo.CLKS_PER_BIT, full.CLKS_PER_BIT, $bits(demo.ticks), $bits(full.ticks));
        @(negedge clk) rst = 0;
        @(negedge clk) send = 1;
        @(negedge clk) send = 0;
        #(2 * 20);                      // now half a bit into the start bit
        $write("tx sampled mid-bit:");
        for (k = 0; k < 11; k = k + 1) begin
            $write(" %b", tx);
            #(4 * 20);
        end
        $display("");
        @(negedge busy2) tidle = $time;
        $display("frame at 115200 baud: busy for %0d ns = %0d clocks", tidle - tstart, (tidle - tstart) / 20);
        $finish;
    end
    initial @(negedge tx) $display("tx falls at t=%0d ns (start bit)", $time);
    initial @(posedge busy2) tstart = $time;
endmodule
```

```text output-of="tb_uart"
clocks per bit: 4 and 434; tick counter widths 2 and 9 bits
tx falls at t=50 ns (start bit)
tx sampled mid-bit: 0 1 1 0 1 0 0 1 0 1 1
frame at 115200 baud: busy for 86800 ns = 4340 clocks
```

</details>

**Problem.** The transmitter runs from a 50 MHz clock. (a) What baud rate does it actually produce for a nominal 115200, and how large is the error? (b) For 9600 baud, what are `CLKS_PER_BIT` and the width of `ticks`?

> [!SOLUTION] Show solution
>
> 1. Integer division gives `CLKS_PER_BIT` $= \lfloor 50\,000\,000 / 115\,200 \rfloor = \lfloor 434.03 \rfloor = 434$.
> 2. One bit then lasts 434 cycles, so the real rate is
>
>    $$
>    \frac{50\,000\,000}{434} \approx 115\,207.4\ \text{baud},
>    $$
>
>    which is $7.4 / 115\,200 \approx 0.0064\%$ fast. A receiver that [samples at 16 times the bit rate](/serial-interfaces-and-usb#clock-tolerance) tolerates a few percent, so this is negligible.
> 3. For 9600 baud, $\lfloor 50\,000\,000 / 9600 \rfloor = 5208$. The counter must hold 0 to 5207, and $2^{12} = 4096 < 5208 \le 8192 = 2^{13}$, so `$clog2(5208)` is 13 and `ticks` has 13 bits. The parameter change alone resizes it.

<Quiz id="q7" />

## What synthesizes {#synthesis}

Synthesis accepts the subset of Verilog that describes hardware with a fixed structure:

- modules, ports, parameters and generate loops;
- `assign`, and `always @(*)` blocks that assign every output on every path;
- `always @(posedge clk)` blocks with nonblocking assignments, with or without reset and enable;
- `if`, `case`, all operators, and functions;
- `for` loops with constant bounds, which are unrolled;
- arrays, which become registers or, when read and written in the patterns RAM supports, a block of on-chip memory.

Simulation-only constructs are `initial` blocks (many FPGA tools do accept them to give registers and memories their power-on contents), `#` delays, which synthesis ignores, system tasks such as `$display`, `===`, tasks that wait for clock edges, and loops whose number of iterations depends on data. A `while` loop that shifts a value until it is zero, or `repeat (shift_amount)` with a variable count, describes an unbounded amount of hardware, and synthesis tools reject it.

A loop does not run over time in hardware. It is unrolled into one copy of its body per iteration. A combinational block that sets `p = 1'b0;` and then runs `p = p ^ data[i];` for $i$ from 0 to 7 computes the parity of 8 bits, and synthesis turns it into 7 two-input XOR operations. As written each iteration feeds the next, a chain 7 deep, but XOR is associative, so the tool is free to rearrange it as a tree $\lceil \log_2 8 \rceil = 3$ levels deep. The reduction `^data` says the same thing in one expression.

Memories deserve a note of their own. A clocked block that runs `if (we) mem[addr] <= data_in;` and then `data_out <= mem[addr];` writes a word and reads one at every edge. Both assignments are nonblocking, so a read of the address being written returns the old word. In simulation, writing 11 and then 22 to the same word makes `data_out` show 11 at the second write and 22 one clock later. FPGA block RAMs offer this read-first behaviour, and a synthesizer recognizes the pattern as one.

> [!REALRUN] On a real machine
> Yosys synthesized the chapter's circuits for an iCE40 FPGA, whose logic elements are a 4-input LUT and a flip-flop. The full adder became 2 LUTs, one for the sum and one for the carry, each a function of 3 inputs. The UART transmitter became:
>
> ```text
>    Number of cells:                 69
>      SB_CARRY                        8
>      SB_DFFE                         7
>      SB_DFFESR                       6
>      SB_DFFESS                       1
>      SB_DFFSR                        9
>      SB_LUT4                        38
> ```
>
> The four SB_DFF kinds, with enable, set and reset variants, add up to 23 flip-flops: 2 for the state, 1 for `tx`, 9 for `ticks`, 3 for `nbit` and 8 for `shreg`. The SB_CARRY cells belong to the FPGA's dedicated carry chain, which makes adders and counters fast.

<Quiz id="q8" />

## A last exercise: the register file {#exercise}

**Problem.** Write the RISC-V register file as a module: 32 registers of 32 bits, two read ports that work combinationally, as in the [register file of the datapath](/instruction-execution-and-the-datapath#register-file), and one write port clocked at the rising edge. Register x0 must always read 0, even after a write to it. What does a register that was never written read in simulation?

> [!SOLUTION] Show solution
>
> 1. The storage is an unpacked array, `reg [31:0] regs [0:31];`.
> 2. Each read port is a continuous assignment with a multiplexer for x0: `rd1` gets `32'b0` when `ra1 == 0` and `regs[ra1]` otherwise, and `rd2` likewise.
> 3. The write port is a clocked block that ignores x0: `if (we && wa != 0) regs[wa] <= wd;` inside `always @(posedge clk)`.
> 4. In simulation, writing 42 to x9 and 7 to x0 and then reading gives `x9 = 42, x0 = 0`. A register never written reads `xxxxxxxx`, because variables start at `x`. A real register file powers up with arbitrary contents; x0 reads 0 because the multiplexer forces it, whatever its storage holds.

The receiver is the natural next exercise. It is a state machine that waits for the falling edge of the start bit, counts half a bit time to reach the middle of it, and then samples once per bit time, the job that the [16-times sampling of the serial chapter](/serial-interfaces-and-usb#sampling) does more robustly.
