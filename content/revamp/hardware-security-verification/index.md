---
title: "Verifying Hardware Security: Assertions, Formal Properties, Information Flow and Fuzzing"
slug: "hardware-security-verification"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to turn a security requirement into a property, check it with SystemVerilog assertions in simulation, prove it or get a counterexample from a formal tool, check secrecy by comparing two runs, and search for violations with coverage-guided fuzzing, all on small designs with planted bugs."
tags: [hardware-security, verification, systemverilog-assertions, formal-verification, model-checking, noninterference, information-flow, fuzzing, coverage]
series: "hardware-security"
series_order: 150
teaches: [hws-security-assertions, hws-formal-security-properties, hws-hardware-fuzzing, hws-verification-coverage-for-security]
mentions: [hws-glift, hws-transient-fuzzing, hws-cwe-hardware-view]
prerequisites: [true-random-number-generators]
merged_from: []
---

A bug that reaches silicon cannot be patched like software: a firmware or microcode workaround may hide it, or else the chip must be replaced. Security bugs are also hard to find by ordinary testing. A test suite is written to show that the design does what its specification says, while an attacker looks for one sequence of inputs that makes it do something the specification forbids. In the [HardFails study](/hardware-vulnerability-classes-and-cwe#hardfails), industrial formal tools, aimed by the people who had inserted the bugs, detected 15 of 31 of them.

This chapter teaches four methods that verification engineers use to close that gap: assertions checked in every simulated cycle, formal checks against every possible input, information-flow checks that compare runs with different secrets, and fuzzing guided by coverage. Each runs here on small designs with planted bugs, so you can see what it finds and what it misses.

**Prerequisites:** the lock register with an aliased address from [the CWE chapter](/hardware-vulnerability-classes-and-cwe#alias-bug), and [simulation with Verilator](/verilator-and-iverilog-for-security-labs), including testbenches, golden models and mutants. [Reading RTL for security](/reading-rtl-for-security) covers the SystemVerilog used here.

## Four methods and what each one examines {#methods}

Every verification method answers two questions: which input sequences does it examine, and what does it check on each of them? A directed test examines the few sequences someone wrote down and checks the expected outputs, which is weak for security because the attacker's sequence is usually one nobody wrote down.

| Method | Input sequences examined | What is checked | Result |
|---|---|---|---|
| Simulation with assertions | the tests you run | properties, in every cycle | a failing cycle, or silence |
| Formal property checking | all of them, up to a bound or without one | properties | a counterexample or a proof |
| Information-flow checking | pairs of runs, or tagged signals | where a secret can go | a flow from a source to a sink |
| Fuzzing | tests generated from coverage feedback | properties or a reference model | a failing test |

*Table 1. The four methods of this chapter.*

The methods trade the share of the input space they cover against the size of design they can handle (Figure 1). Simulation runs a whole system-on-chip but sees a vanishing fraction of its inputs. A formal proof covers every input but works on blocks, because the effort grows quickly with the number of state bits. Fuzzing and information-flow tracking sit in between, and real projects use all of them.

![A chart with two axes. The horizontal axis is the share of input sequences examined, from a few hand-written tests on the left to all of them on the right. The vertical axis is the size of design the method handles, from one block at the bottom to a whole system-on-chip at the top. Directed tests sit at the top left. Simulation with assertions sits at the top, a little further right. Coverage-guided fuzzing and information-flow tracking in simulation sit in the middle. Formal property checking and self-composition sit at the bottom right.](figures/verification-methods.svg)

*Figure 1. Where each method sits: more inputs examined usually means a smaller design.*

## Writing a security requirement as a property {#properties}

A specification states requirements for people: "once the configuration is locked, it cannot be changed until the next reset." A tool needs the same rule as a statement about signals and clock cycles that is true or false on every run. Most of the work of security verification is this translation.

The [lock register from the CWE chapter](/hardware-vulnerability-classes-and-cwe#alias-bug) shows why the wording matters. CFG sits at offset 0x0 and LOCK at offset 0x4, but the decoder looks only at address bit 2, so CFG also answers at offset 0x8, while the lock check compares the whole offset with 0x0 alone. A test that writes 0x0 after locking checks one address and passes. The property "while `locked` is 1, `cfg` keeps its value at the next clock edge" mentions no address at all. It fails whichever path changes the register, including one the test writer never imagined. A good security property describes the asset and leaves the attacker's method open.

Properties come in two kinds. A **safety property** says that something bad never happens; any violation shows up in a finite piece of a run, such as the cycle in which `cfg` changes. A **liveness property** says that something good eventually happens, such as a request being answered. Most security rules are safety properties. Availability rules are liveness properties, usually checked in a bounded form, "within 8 cycles", which turns them back into safety properties. Table 2 lists typical rules, each with the [CWE hardware view](/hardware-vulnerability-classes-and-cwe#cwe-view) entry it guards against.

| Requirement | Property in words | CWE weakness |
|---|---|---|
| A lock, once set, stays set | if `locked` is 1 at one edge, it is 1 at the next, unless reset | CWE-1231 |
| A locked register cannot be written | while `locked` is 1, the register keeps its value | CWE-1233 |
| Secrets are cleared at reset | in the cycle after reset, the key register is 0 | CWE-1239 |
| Debug reads need authorisation | a debug read without authorisation returns 0 | CWE-1191 |
| A state machine stays in legal states | the state register always holds one of the encoded states | CWE-1245 |
| Every request is answered | each `req` is followed by `ack` within 8 cycles | availability |

*Table 2. Security requirements as properties.*

One important kind of rule is missing from the table: "the key never influences what the debug port shows" cannot be decided from one run, however long, and the [section on secrecy](#noninterference) shows what to do instead.

<Quiz id="q1" />

## SystemVerilog assertions {#sva}

The SystemVerilog standard, IEEE 1800, includes a property language called SystemVerilog Assertions (SVA) that simulators and formal tools both read. It has two forms. An **immediate assertion**, `assert (expr);`, sits in procedural code and is checked when the statement runs, like `assert` in C. A **concurrent assertion**, `assert property (...)`, is checked at every edge of a clock and can describe behaviour over several cycles. Here are the first two rows of Table 2 for the lock register.

```systemverilog id="lockreg-props" title="lockreg_props.sv"
// Security properties of the lock register, attached to every instance.
module lockreg_props (
  input logic       clk, rst_n,
  input logic [3:0] addr,
  input logic [7:0] wdata, cfg,
  input logic       locked
);
  // P1: once set, the lock stays set until reset.
  p_lock_sticky: assert property (@(posedge clk) disable iff (!rst_n)
                   locked |=> locked);
  // P2: while locked, cfg keeps its value.
  p_cfg_frozen:  assert property (@(posedge clk) disable iff (!rst_n)
                   locked |=> $stable(cfg))
    else $error("cfg 0x%h -> 0x%h after a write of 0x%h to offset 0x%h",
                $past(cfg), cfg, $past(wdata), $past(addr));
endmodule

bind lockreg lockreg_props props (.*);
```

Each piece has a precise meaning.

- `@(posedge clk)` is the clock. The property looks at **sampled** values, the values the signals had just before each rising edge, so it never sees a signal halfway through changing.
- `disable iff (!rst_n)` abandons the check while reset is active, since reset is allowed to clear the lock.
- `a |-> b` is overlapping implication: at every edge where `a` holds, `b` must hold at the same edge. `a |=> b` is non-overlapping: `b` must hold at the next edge. It is shorthand for `a |-> ##1 b`, where `##1` means one clock cycle later.
- `$stable(cfg)` is true when the sampled `cfg` equals its value at the previous edge, `$past(x)` is that previous value, and `$rose` and `$fell` detect a change of a 1-bit signal.
- The labels name the assertions in reports, and the `else` branch is the action taken on failure.
- `bind` inserts the property module into every instance of `lockreg` without editing its source, so the design and its properties live in separate files, often owned by separate teams.

Figure 2 follows P2 through five edges. The lock is set at edge 2, so the sampled `locked` at edge 3 is 1, and at edge 4 the sampled `cfg` must still be 0x5a, its sample at edge 3. A write to offset 0x8 changes `cfg` to 0x38 at edge 3, so the sample at edge 4 differs and the assertion fails there.

![A timing diagram with a clock and five rising edges numbered 1 to 5. The signal locked is 0 until edge 2 and 1 afterwards. The signal cfg holds 0x5a until edge 3, where a write to offset 0x8 changes it to 0x38, and in the row for the check the sampled locked at edge 3 is 1, so an arrow points to edge 4, where the sampled cfg differs from its sample at edge 3 and the check fails.](figures/sva-timing.svg)

*Figure 2. How `locked |=> $stable(cfg)` is checked: the left side is sampled at one edge, the right side at the next.*

A testbench configures CFG to 0x5a, sets the lock, and then runs 200 random bus cycles, about half of them word writes, drawn from a linear-feedback shift register with a fixed seed so that every run is the same. It contains no expected values; the bound properties do the checking. On the buggy register, P2 fails after the sixth random cycle, whose write is only the fourth of the run and the first to go to offset 0x8 and so reach CFG. On the [fixed register](/hardware-vulnerability-classes-and-cwe#alias-bug), which decodes every address bit, the same 200 cycles finish with `cfg = 0x5a, locked = 1` and no assertion fires.

<details><summary>Full testbench</summary>

```systemverilog id="tb-rand" title="tb_rand.sv"
// Configure, lock, then 200 random word writes; the bound assertions watch.
module tb_rand;
  logic clk, rst_n, we, locked;
  logic [3:0] addr;
  logic [7:0] wdata, cfg;
  logic [15:0] lfsr;
  lockreg dut (.*);
  initial clk = 1'b0;
  always #5 clk = ~clk;
  initial begin
    rst_n = 1'b0; we = 1'b0; addr = 4'h0; wdata = 8'h00;
    lfsr = 16'hace1;                          // fixed seed: the same run every time
    #12 rst_n = 1'b1;
    @(negedge clk) begin we = 1'b1; addr = 4'h0; wdata = 8'h5a; end  // configure
    @(negedge clk) begin addr = 4'h4; wdata = 8'h01; end              // lock
    for (int n = 1; n <= 200; n++) begin
      @(negedge clk);
      lfsr = {lfsr[14:0], lfsr[15] ^ lfsr[13] ^ lfsr[12] ^ lfsr[10]};
      we = lfsr[0]; addr = {lfsr[3:2], 2'b00}; wdata = lfsr[15:8];
    end
    $display("200 random writes done, cfg = 0x%h, locked = %0d", cfg, locked);
    $finish;
  end
endmodule
```

</details>

> [!REALRUN] On a real machine
> Verilator compiles the design, the bound properties and the testbench into one program. On the buggy register it prints this and stops:
>
> ```text id="sva-bug-out"
> [105] %Error: lockreg_props.sv:14: Assertion failed in tb_rand.dut.props.p_cfg_frozen: cfg 0x5a -> 0x38 after a write of 0x38 to offset 0x8
> %Error: lockreg_props.sv:14: Verilog $stop
> Aborting...
> ```
>
> The number in brackets is the simulation time. The clock period is 10 time units, so time 105 is the edge after the one at which the write to offset 0x8 took effect, as in Figure 2.

Random stimulus found this bug quickly because it is shallow: half of the cycles write, and a quarter of the writes go to offset 0x8, so about one cycle in 8 can trigger it. Without the property, the testbench would have needed a golden model.

SVA has two more directives that matter for security work. `assume property` states what the environment does, for example that the bus makes only word-aligned accesses; formal tools treat it as a constraint and simulators check it like an assertion. `cover property` asks whether a scenario ever happens, such as `locked && we && addr == 4'h8`. Covers protect against **vacuity**: an implication whose left side never holds passes without checking anything. If a testbench never set the lock, P2 would pass in every run and prove nothing. Each implication therefore needs a cover on its left side, and a report showing that it was hit.

<Quiz id="q2" />

## Formal property checking {#formal}

Simulation checks the runs you give it. A formal tool, also called a model checker, treats every input in every cycle as an unknown and asks a solver whether any choice of values breaks the property. If one exists, the tool returns it as a **counterexample**, a concrete trace you can replay in a simulator. If none exists, the property holds for every input.

### Bounded model checking {#bmc}

Bounded model checking (BMC) makes $k$ copies of the design's next-state logic, one per clock cycle, and chains them: the state after cycle 1 feeds cycle 2, and so on, starting from the reset state. The inputs of every cycle are free variables. The tool adds the condition "the property fails in some cycle up to $k$" and hands the whole formula to a [SAT solver](/logic-locking-and-the-sat-attack#sat-attack) (Figure 3, top). A satisfying assignment is a counterexample of at most $k$ cycles; an unsatisfiable formula means that no run of $k$ cycles from reset breaks the property.

The lock register has 13 input bits per cycle besides reset: the write enable, 4 address bits and 8 data bits. A check of 3 cycles therefore covers

$$
\left(2^{13}\right)^{3} = 2^{39} \approx 5.5 \times 10^{11}
$$

input sequences. The solver does not try them one by one; it reasons about the logic and rules out whole sets of values at once.

### Induction: from a bound to a proof {#induction}

A bounded check says nothing about cycle $k + 1$. **Induction** closes the gap with two checks (Figure 3, bottom).

1. **Base case.** The property holds in the first $k$ cycles after reset. This is BMC with bound $k$.
2. **Induction step.** From any $k$ consecutive states in which the property holds, reachable or not, one more cycle with any input keeps it holding.

If both succeed, the property holds in every cycle of every run, by the same argument as induction over the natural numbers. The step starts from arbitrary states, including states the design can never reach, so it can fail even when the property is true: the tool reports a "counterexample" that begins in an unreachable state. The remedies are a longer $k$, which forces the starting states to be consistent for longer, or a helper property that rules the unreachable states out, called strengthening the induction.

![Two rows of boxes. Top row, bounded model checking: a box for the reset state, then three boxes labelled next-state logic for cycles 1, 2 and 3, each fed from below by free inputs, with the property checked after each cycle and the question whether any check can fail. Bottom row, the induction step: a box for an arbitrary state in which the property holds, then one box of next-state logic fed by a free input, then the question whether the property can fail in the next state.](figures/bmc-induction.svg)

*Figure 3. Bounded model checking unrolls the design from reset; the induction step starts from any state in which the property holds.*

### The lock register under a formal tool {#formal-run}

The open-source synthesis tool Yosys includes a SAT-based model checker that does BMC and induction. Its own front end reads immediate assertions in an `always_comb` block, so the two properties are written in that form, with registers that hold the previous cycle's values. The wrapper also contains the assumption about the bus, switched on for three of the four runs.

<details><summary>Full program</summary>

```systemverilog id="lockreg-formal" title="lockreg_formal.sv"
// The two properties in the form Yosys's own front end reads, plus the bus rule.
module lockreg_formal (
  input logic       clk, rst_n, we,
  input logic [3:0] addr,
  input logic [7:0] wdata
);
  logic [7:0] cfg, cfg_q;
  logic       locked, locked_q, rst_q;
  logic       past_ok = 1'b0;                 // 1 once a previous cycle exists
  lockreg dut (.*);
  always_ff @(posedge clk) begin              // last cycle's values
    past_ok <= 1'b1; rst_q <= rst_n; locked_q <= locked; cfg_q <= cfg;
  end
`ifdef ALIGNED
  always_comb assume (addr[1:0] == 2'b00);    // the bus makes word accesses only
`endif
  always_comb
    if (past_ok && rst_q && rst_n && locked_q) begin
      p_lock_sticky: assert (locked);
      p_cfg_frozen:  assert (cfg == cfg_q);
    end
endmodule
```

</details>

The fourth design is the fixed register with a second planted bug, a factory test path that nobody removed. Three consecutive writes of 0xa5, 0x5a and 0xc3 to the undocumented offset 0xc clear the lock. This is the CWE-1191 pattern, a test feature without access control.

```systemverilog id="lockreg-tm" title="lockreg.sv (with the test path)"
// The fixed lock register, plus a factory test path that was never removed.
module lockreg (
  input  logic       clk, rst_n, we,
  input  logic [3:0] addr,
  input  logic [7:0] wdata,
  output logic [7:0] cfg,
  output logic       locked
);
  wire sel_cfg  = (addr == 4'h0);
  wire sel_lock = (addr == 4'h4);
  wire sel_test = (addr == 4'hc);             // undocumented test register
  logic [1:0] tm;                             // magic bytes matched so far
  wire  [7:0] magic = (tm == 2'd0) ? 8'ha5 : (tm == 2'd1) ? 8'h5a : 8'hc3;
  always_ff @(posedge clk or negedge rst_n)
    if (!rst_n) begin cfg <= 8'h00; locked <= 1'b0; tm <= 2'd0; end
    else if (we && sel_test) begin
      if (wdata != magic)  tm <= 2'd0;
      else if (tm == 2'd2) begin tm <= 2'd0; locked <= 1'b0; end  // clears the lock
      else                 tm <= tm + 2'd1;
    end
    else if (we && sel_cfg && !locked) cfg <= wdata;
    else if (we && sel_lock && wdata[0]) locked <= 1'b1;
endmodule
```

The four runs print this. Each trace starts from reset; a row shows the state at the start of a cycle and the write made during it.

```text id="formal-out" output-of="formal"
== buggy decoder, any 4-bit offset
FAIL: counterexample of 3 cycles from reset
cycle  locked  cfg   write during the cycle
    1       0  0x00  offset 0x4 <- 0x01
    2       1  0x00  offset 0x1 <- 0xff
    3       1  0xff  (assertion fails)
== buggy decoder, word offsets only
FAIL: counterexample of 3 cycles from reset
cycle  locked  cfg   write during the cycle
    1       0  0x00  offset 0x4 <- 0x01
    2       1  0x00  offset 0x8 <- 0xff
    3       1  0xff  (assertion fails)
== fixed decoder, word offsets only
PROVED: induction succeeds at length 1
== fixed decoder with the test path
FAIL: counterexample of 5 cycles from reset
cycle  locked  cfg   write during the cycle
    1       0  0x00  offset 0xc <- 0xa5
    2       0  0x00  offset 0x4 <- 0x25
    3       1  0x00  offset 0xc <- 0x5a
    4       1  0x00  offset 0xc <- 0xc3
    5       0  0x00  (assertion fails)
```

The first counterexample writes to offset 0x1, which the bus never produces. The solver is right about the RTL: bit 2 of 0x1 is 0, so the write selects CFG, and the lock check compares the offset with 0x0 and lets it through. The bus, though, makes only word accesses, so this trace cannot happen in the system. The engineer can harden the design to reject misaligned offsets, or state the environment's rule as an assumption. Assumptions are dangerous: one that excludes a real behaviour hides real bugs, and contradictory assumptions make every property pass, which is why formal tools also check that the covers stay reachable.

With the assumption, the solver returns the alias: lock in cycle 1, write to offset 0x8 in cycle 2, and `cfg` has changed in cycle 3. That is the shortest possible attack, found without anyone guessing the address. The fixed decoder passes the induction step at length 1: from any state in which the lock was set and the properties held, no write can change `cfg` or clear the lock. That proof covers every write sequence of any length.

The test path is found in 5 cycles. The solver placed the lock write between the magic bytes, which shows that writes to other offsets do not reset the sequence.

Formal checking has its own limits. Each extra state bit doubles the state space, so engineers prove properties of blocks, replace parts of the design with simpler abstract models, or settle for deep bounded checks. HardFails showed what is lost at block boundaries: bugs that need several modules, cache state, timing or particular firmware. Commercial model checkers such as Cadence JasperGold, Siemens Questa Formal and Synopsys VC Formal read full SVA; SymbiYosys is an open-source front end that combines Yosys with SMT solvers.

<Quiz id="q3" />

## Secrecy is a property of two runs {#noninterference}

Some security rules are not about what one run does. Consider a debug-access unit that compares a 3-byte guess with a secret key, one byte per cycle, starting with the lowest byte, and stops at the first wrong byte.

```systemverilog id="pwcheck" title="pwcheck.sv"
// Compares a 3-byte guess with the key, one byte per cycle.
module pwcheck (input  logic clk, rst_n, start, input logic [23:0] guess, key,
                output logic done, ok);
  logic       busy, bad;
  logic [1:0] i;                                 // byte being compared
  wire  miss = guess[8*i +: 8] != key[8*i +: 8];
  always_ff @(posedge clk or negedge rst_n)
    if (!rst_n) begin busy <= 0; bad <= 0; done <= 0; ok <= 0; i <= 0; end
    else begin
      done <= 0;
      if (start && !busy) begin busy <= 1; bad <= 0; i <= 0; end
      else if (busy) begin
`ifdef CONSTANT_TIME
        bad <= bad | miss;                       // remember, keep going
        if (i == 2) begin busy <= 0; done <= 1; ok <= !(bad | miss); end
`else
        if (miss) begin busy <= 0; done <= 1; ok <= 0; end   // early exit
        else if (i == 2) begin busy <= 0; done <= 1; ok <= 1; end
`endif
        i <= i + 2'd1;
      end
    end
endmodule
```

Its functional property, "when `done` rises, `ok` is 1 exactly when the guess equals the key", is proved by induction (first result below). The design is nevertheless broken. The cycle in which `done` rises tells an attacker how many leading bytes were right. Trying all 256 values of the lowest byte reveals it as the value that delays `done`, then the next byte, and so on, so at most $3 \times 256 = 768$ attempts recover the key instead of up to $2^{24} = 16\,777\,216$. An attacker sees it in the response latency of the debug port.

The requirement itself cannot be written as a property of single runs. Taken alone, every run of the early-exit design looks like a run of some design whose latency depends only on the guess, which leaks nothing; the leak is in how runs with *different keys* differ. A single-run rule such as "`done` rises a fixed number of cycles after `start`" catches this particular leak, but only because someone already knew which output leaks, and it also forbids harmless latency that depends on public inputs. Properties that relate pairs of runs are called **hyperproperties**, and the one needed here is **noninterference**: any two runs that agree on the public inputs must agree on the public outputs. A design may be allowed to reveal some information on purpose, here whether the guess was right, which is called declassification. So the rule compares only runs in which both guesses are wrong.

The standard way to check it is **self-composition**: build a product circuit, often called a [miter](/logic-locking-and-the-sat-attack#sat-attack), that contains two copies of the design, feed both the same public inputs and different secrets, and assert that the public outputs agree (Figure 4). That turns a property of two runs into an ordinary property of one run of the product, which any formal tool can check.

```systemverilog id="pw-miter" title="pw_miter.sv"
// Two copies with the same public inputs and different keys.
module pw_miter (input logic clk, rst_n, start);
  (* anyconst *) logic [23:0] guess, key_a, key_b;
  logic done_a, ok_a, done_b, ok_b;
  pwcheck a (.clk, .rst_n, .start, .guess, .key(key_a), .done(done_a), .ok(ok_a));
  pwcheck b (.clk, .rst_n, .start, .guess, .key(key_b), .done(done_b), .ok(ok_b));
  always_comb begin
    assume (guess != key_a && guess != key_b);   // both guesses are wrong
    if (rst_n) assert (done_a == done_b);        // so the timing must agree
  end
endmodule
```

The attribute `(* anyconst *)` tells Yosys that the solver may choose any value for the signal, which then stays constant for the whole run, as a stored key does.

<details><summary>Full program: the functional check</summary>

```systemverilog id="pw-func" title="pw_func.sv"
// One copy: the answer must be right whenever done is raised.
module pw_func (input logic clk, rst_n, start);
  (* anyconst *) logic [23:0] guess, key;
  logic done, ok;
  pwcheck u (.clk, .rst_n, .start, .guess, .key, .done, .ok);
  always_comb if (rst_n && done) assert (ok == (guess == key));
endmodule
```

</details>

```text id="miter-out" output-of="miter"
== early exit, one copy: the answer is right
PROVED: induction succeeds at length 3
== early exit, two copies: the timing agrees
FAIL: counterexample of 3 cycles from reset
guess = 0xffffc0, key_a = 0x000000, key_b = 0x0000c0
cycle  start  done_a  done_b
    1      1       0       0
    2      0       0       0
    3      1       1       0
== constant time, two copies: the timing agrees
PROVED: induction succeeds at length 5
```

The solver picked keys that make the point. Both are wrong, but `key_b` shares its lowest byte 0xc0 with the guess and `key_a` does not, so copy a finishes in cycle 3 while copy b is still comparing. With `CONSTANT_TIME` defined, the unit remembers a mismatch and always compares all three bytes, and the same miter is proved. This is the hardware form of [constant-time programming](/constant-time-programming), and its cost is that a wrong first byte no longer ends the check early.

![Two copies of the password unit, labelled copy a and copy b. The inputs start and guess come from the left and go to both copies. Copy a receives key_a and copy b receives key_b, both chosen freely by the solver and held constant. The outputs done_a and done_b go to an equality comparator on the right, whose result feeds an assertion. An assumption box states that the guess differs from both keys.](figures/miter.svg)

*Figure 4. Self-composition: two copies share the public inputs, get different secrets, and must produce the same public outputs.*

**The same idea on a processor.** In 2019, Mohammad Rahmani Fadiheh, Dominik Stoffel, Clark Barrett, Subhasish Mitra and Wolfgang Kunz, from TU Kaiserslautern and Stanford, applied self-composition to a whole processor in Unique Program Execution Checking, UPEC (DATE). The threat model is an unprivileged program that tries to learn a secret held in a protected memory location; it can observe its own architectural state, including when each value is written. UPEC builds two copies of the system-on-chip whose memories are identical except for the secret, and proves with a commercial model checker that the architectural state of the two copies is equal in every clock cycle. A difference that reaches only microarchitectural registers is reported for an engineer to follow; a difference in architectural state is a leak.

On RocketChip variants changed to be vulnerable, UPEC found a [Meltdown](/meltdown-and-fault-based-transients)-style leak and a new channel the authors called Orc, a read-after-write hazard between the core and its cache, which the authors inserted with 17 changed lines in a design of about 250,000 lines without breaking any functional test. On the original RocketChip it found a real bug: the start address of a [locked PMP range](/pmp-as-a-security-boundary#lock) could still be changed, against the RISC-V specification. For the case with the secret in the cache, the proof took 3 hours of computation and analysing the alerts took 10 person-days.

**Tags instead of copies.** Information-flow tracking (IFT) answers the same question with one copy: it attaches a tag to every secret bit and adds shadow logic that propagates tags, and a tag that reaches an observable output is a flow. Gate-level and cell-level tracking are taught in the [information-flow tracking chapter](/dynamic-information-flow-tracking#glift). The survey by Wei Hu, Armaiti Ardeshiricham and Ryan Kastner (ACM Computing Surveys, 2021) organises the field by the level at which tags are kept, from logic gates to the instruction set, and by precision: precise tracking adds more logic, while conservative tracking reports flows that cannot happen. Tracking can run in simulation, where it sees only the executed paths, or under a formal tool, where commercial "security path verification" proves that no path exists from a source to a destination, the method HardFails used. Self-composition doubles the design but is exact, and timing leaks like the one above appear in it naturally. IFT needs only one copy. At the gate level it flags this leak too, because the tagged key decides through `miss` when `done` rises, but it reports an ordinary flow; separating timing flows from flows of values needs extra tracking logic.

<Quiz id="q4" />

<Quiz id="q5" />

## Fuzzing a design {#fuzzing}

Full proofs rarely finish on a whole processor, and nobody can write enough directed tests. Fuzzing, borrowed from software testing, generates tests automatically and steers them with feedback (Figure 5).

1. Keep a **corpus** of tests, starting from a few seeds.
2. Pick a test from the corpus and **mutate** it: change a value, flip a bit, copy a part.
3. **Run** it on the design in an RTL simulator.
4. Measure **coverage** and run the **oracle**, the check that decides whether the run is wrong: an assertion, or a comparison with a reference model of the specification.
5. If the oracle fails, report the test. If the run reached coverage no earlier test reached, add the test to the corpus.

![A loop of five boxes. The corpus of tests leads to pick a parent, then mutate, then run on the RTL simulator, then measure coverage and check the oracle. From the last box, one arrow labelled property broken leads out to report the test; another labelled new coverage leads back to the corpus, which keeps the test; a third labelled nothing new returns to pick a parent.](figures/fuzz-loop.svg)

*Figure 5. The fuzzing loop. Tests that reach new coverage become parents of later tests.*

The coverage metric decides what counts as progress. **Line** and **branch** coverage record which statements and branches of the RTL ran. **Toggle** coverage records, for each bit, whether it went from 0 to 1 and from 1 to 0. **FSM** coverage records the states and transitions of each state machine. Two metrics were invented for fuzzing. RFUZZ counts each 2:1 multiplexer whose select signal was both 0 and 1 within one test, and DifuzzRTL records the values of the registers that drive those select signals.

**An experiment on the test path.** The factory test path is a good target, because it needs three exact bytes in order. Each test is the boot sequence, which configures CFG and sets the lock, followed by 8 word writes chosen by the fuzzer. A C++ harness applies the test to a freshly reset Verilator model, records toggle coverage of the 11 state bits (`tm`, `locked` and `cfg`, so 22 points), and checks P1 and P2 after every write. A Python fuzzer drives the harness through a pipe. Random testing makes a fresh random test every time. The guided fuzzer replaces one write or flips one bit of a test it has kept, choosing the newest kept test three times in four, and keeps every test that toggles a bit in a direction no earlier test did. This is the heart of it:

```python id="fuzz-loop"
def fuzz(seed, guided, curve):
    rng = random.Random(seed)
    corpus, seen = [rand_test(rng)], 0
    for n in range(1, BUDGET + 1):
        if guided:                                # mutate a kept test, the newest most often
            parent = corpus[-1] if rng.random() < 0.75 else rng.choice(corpus)
            test = mutate(rng, parent)
        else:                                     # a fresh random test every time
            test = rand_test(rng)
        cov, bad = run(test)
        if bad:
            return n, bin(seen | cov).count('1')
        if cov & ~seen:                           # new coverage: keep this test
            seen |= cov
            corpus.append(test)
            curve.append((n, bin(seen).count('1')))
    return None, bin(seen).count('1')
```

<details><summary>Full program</summary>

```python id="fuzz-full" title="fuzz.py"
"""Coverage-guided fuzzing against random testing on the lock register with the test path.
Each test is the boot sequence (configure, lock) followed by 8 word writes chosen by the fuzzer.
Every run is seeded, so the output is the same every time."""
import random, subprocess

CYCLES, BUDGET, SEEDS = 8, 100000, range(1, 11)
sim = subprocess.Popen(['./obj_dir/sim'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)


def run(test):
    """One test on a freshly reset model: (coverage bit mask, property broken?)."""
    sim.stdin.write(' '.join('%x' % w for w in test) + '\n')
    sim.stdin.flush()
    cov, bad = sim.stdout.readline().split()
    return int(cov, 16), bad == '1'


def rand_write(rng):
    return rng.getrandbits(10)                    # word offset (2 bits), data (8 bits)


def rand_test(rng):
    return [rand_write(rng) for _ in range(CYCLES)]


def mutate(rng, test):
    t = list(test)
    i = rng.randrange(CYCLES)
    if rng.random() < 0.75:
        t[i] = rand_write(rng)                    # replace one write
    else:
        t[i] ^= 1 << rng.randrange(10)            # flip one bit of it
    return t


def fuzz(seed, guided, curve):
    rng = random.Random(seed)
    corpus, seen = [rand_test(rng)], 0
    for n in range(1, BUDGET + 1):
        if guided:                                # mutate a kept test, the newest most often
            parent = corpus[-1] if rng.random() < 0.75 else rng.choice(corpus)
            test = mutate(rng, parent)
        else:                                     # a fresh random test every time
            test = rand_test(rng)
        cov, bad = run(test)
        if bad:
            return n, bin(seen | cov).count('1')
        if cov & ~seen:                           # new coverage: keep this test
            seen |= cov
            corpus.append(test)
            curve.append((n, bin(seen).count('1')))
    return None, bin(seen).count('1')


print('%d tests per run; each test: configure, lock, %d random word writes' % (BUDGET, CYCLES))
print('seed  random testing           coverage-guided')
found = {False: [], True: []}
rows = []
for s in SEEDS:
    cells = []
    for guided in (False, True):
        curve = []
        n, pts = fuzz(s, guided, curve)
        cells.append('%s, %d points' % ('found at test %d' % n if n else 'not found', pts))
        if n:
            found[guided].append(n)
        if s == 1:
            name = 'guided' if guided else 'random'
            rows += ['%s,%d,%d,0' % (name, m, p) for m, p in curve]
            rows.append('%s,%d,%d,%d' % (name, n or BUDGET, pts, 1 if n else 0))
    print('%4d  %-24s %s' % (s, cells[0], cells[1]))
for guided, name in ((False, 'random testing'), (True, 'coverage-guided')):
    f = sorted(found[guided])
    print('%s: test path found in %d of %d runs' % (name, len(f), len(SEEDS)), end='')
    print(', median %d tests' % f[len(f) // 2] if len(f) % 2 else '')
with open('curve.csv', 'w') as out:
    out.write('method,test,points,found\n' + '\n'.join(rows) + '\n')
```

```cpp id="harness-full" title="harness.cpp"
// Runs one test per input line on a freshly reset model and replies "<coverage> <broken>".
// Coverage is toggle coverage of the 11 state bits: bit b rose (point b) or fell (point 11 + b).
#include "Vlockreg.h"
#include "Vlockreg___024root.h"
#include "verilated.h"
#include <cstdint>
#include <cstdio>

static Vlockreg *m;

static void write(unsigned addr, unsigned data) {     // one bus write, one clock cycle
    m->we = 1; m->addr = addr; m->wdata = data;
    m->clk = 1; m->eval(); m->clk = 0; m->eval();
}

static uint32_t state() {                              // tm, locked, cfg
    return (uint32_t(m->rootp->lockreg__DOT__tm) << 9) | (uint32_t(m->locked) << 8) | m->cfg;
}

int main(int argc, char **argv) {
    Verilated::commandArgs(argc, argv);
    m = new Vlockreg;
    char line[512];
    while (fgets(line, sizeof line, stdin)) {
        m->clk = 0; m->we = 0; m->rst_n = 0; m->eval();
        m->rst_n = 1; m->eval();
        write(0x0, 0x5a);                              // boot: configure ...
        write(0x4, 0x01);                              // ... and lock
        uint32_t prev = state(), cov = 0;
        int broken = 0, used;
        unsigned w;
        for (const char *p = line; sscanf(p, "%x%n", &w, &used) == 1; p += used) {
            write(((w >> 8) & 3) << 2, w & 0xff);      // word offset, data
            uint32_t now = state();
            cov |= (~prev & now) | ((prev & ~now) << 11);
            bool was_locked = prev >> 8 & 1, is_locked = now >> 8 & 1;
            if (was_locked && (!is_locked || (now & 0xff) != (prev & 0xff)))
                broken = 1;                            // P1 or P2 does not hold
            prev = now;
        }
        printf("%x %d\n", cov, broken);
        fflush(stdout);
    }
    delete m;
    return 0;
}
```

</details>

Each method gets 10 seeded runs of 100,000 tests.

```text id="fuzz-out" output-of="fuzz"
100000 tests per run; each test: configure, lock, 8 random word writes
seed  random testing           coverage-guided
   1  not found, 4 points      found at test 15772, 9 points
   2  not found, 4 points      found at test 7371, 5 points
   3  not found, 4 points      found at test 6759, 5 points
   4  not found, 3 points      found at test 28844, 5 points
   5  not found, 3 points      found at test 18177, 5 points
   6  not found, 3 points      not found, 3 points
   7  not found, 3 points      found at test 56434, 5 points
   8  not found, 4 points      found at test 2713, 16 points
   9  not found, 3 points      found at test 7116, 5 points
  10  not found, 3 points      found at test 11044, 5 points
random testing: test path found in 0 of 10 runs
coverage-guided: test path found in 9 of 10 runs, median 11044 tests
```

A random write puts one particular byte at offset 0xc with probability $\tfrac{1}{4} \times \tfrac{1}{256} = \tfrac{1}{1024}$, and opening the test path needs three such writes in order, with no wrong write to 0xc between them. Over 8 writes that happens with probability about $2.8 \times 10^{-8}$, once in about 36 million tests, so the 1,000,000 random tests had only about a 2.7% chance of a hit. Only the two bits of `tm` can toggle while the lock holds, so 3 or 4 points mean that random testing matched the second magic byte in every run and never the third.

The guided fuzzer turns one search for three bytes into three searches for one byte. Matching the first byte toggles a bit of `tm` for the first time, so that test is kept, and its mutations need only one more correct write. Figure 6 shows the coverage of seed 1 climbing in steps until the lock falls at test 15,772. Formal checking found the same path in 5 cycles, but on a design too large for formal tools, fuzzing is what finds it.

![A step plot of covered toggle points against the number of tests, on a logarithmic axis from 1 to 100,000 tests, for seed 1. The random-testing line reaches 2 points after a few hundred tests and 4 points after about 75,000, and stays there until 100,000. The coverage-guided line reaches 2 points after a few hundred tests and 4 points after a few thousand, and ends with a marker at test 15,772, where the test path is found with 9 points.](figures/coverage-curve.svg)

*Figure 6. Coverage of seed 1 for both methods. Each step of the guided line is a kept test.*

The guidance worked only because `tm` is a register whose bits record progress. Had the design shifted the last three bytes into a register and compared all 24 bits in one cycle, no coverage point would separate a test with two right bytes from one with none, and the guided fuzzer would be as blind as random testing. Magic values and checksums are the classic blind spot of fuzzing, and the place where formal tools are strongest.

**The published fuzzers.** In 2018, Kevin Laeufer, Jack Koenig, Donggyu Kim, Jonathan Bachrach and Koushik Sen at UC Berkeley brought coverage-guided mutational fuzzing to RTL with RFUZZ (ICCAD). It makes any design quick to reset between tests, measures multiplexer-select coverage, and can run the design on an FPGA: a Rocket core simulated at 6.89 kHz in Verilator ran at 1.46 MHz on the FPGA, 212 times faster. On every benchmark the random baseline saturated while RFUZZ kept gaining coverage.

In 2021, Jaewon Hur, Suhwan Song, Dongup Kwon, Eunjin Baek, Jangwoo Kim and Byoungyoung Lee at Seoul National University presented DifuzzRTL (IEEE S&P). Its tests are instruction sequences with interrupts, its coverage is the register coverage described above, and its oracle compares the processor's results with an instruction-set simulator such as Spike. On the mor1kx, Rocket and BOOM cores it found 16 new bugs, 6 of which received CVE numbers. It ran 40 times faster than RFUZZ and reached a vulnerable state 6.4 times faster.

In 2022, TheHuzz by Rahul Kande and colleagues at Texas A&M University and TU Darmstadt (USENIX Security) used the code coverage of a commercial simulator (statement, branch, expression, toggle and FSM) and a golden reference model, reached coverage 1.98 times faster than random regression testing and 3.33 times faster than DifuzzRTL, and found 11 bugs in four processors, 8 of them new. Fuzzers that look for transient-execution leaks instead of functional bugs are covered in [transient execution on RISC-V cores](/transient-execution-on-riscv-cores).

Fuzzing buys earlier discovery with computation: campaigns run for hours to days on many cores or on FPGAs. A fuzzer finds only what its oracle can see. A reference model catches wrong architectural results and an assertion catches a broken rule, and neither sees a timing leak unless the oracle compares timing.

<Quiz id="q6" />

## Coverage when the goal is security {#coverage}

Code coverage measures what the tests exercised and says nothing about what was checked. A test suite with full toggle coverage and no assertions would have passed both planted bugs. Security verification therefore tracks coverage on three further levels.

- **Assets.** Every asset in the threat model, such as each lock, key, debug path and privilege boundary, needs at least one property, written from a list such as Table 2. A security test plan lists the assets and what covers each.
- **Vacuity and reachability.** Every implication needs a cover on its left side that is reached; in formal work, a cover the tool reports as unreachable warns that the assumptions exclude real behaviour.
- **The checks themselves.** Planting bugs and confirming that the checks catch them, the [mutation testing](/verilator-and-iverilog-for-security-labs#mutants) of the simulation chapter, measures the properties as well as the stimulus. Formal tools add a related measure, the cone of influence: the set of signals that can affect a proved property. A register that lies outside every property's cone is not checked at all.

The two planted bugs of this chapter show how the methods divide the work.

| Method | Aliased CFG | Factory test path |
|---|---|---|
| Directed test at offset 0x0 | missed | missed |
| Random writes with assertions | fails after the sixth random cycle | 0 of 10 runs |
| Coverage-guided fuzzing | not run | 9 of 10 runs |
| Formal check | 3-cycle counterexample | 5-cycle counterexample |

*Table 3. Which method caught which planted bug.*

<Quiz id="q7" />

## A last exercise {#exercise}

A key register `key[127:0]` can be read through a debug port: when `dbg_rd` is 1, `dbg_rdata` returns the selected word of the key. The requirement is that the debug port reveals nothing about the key unless `dbg_auth` is 1. Write a single-run property for the value returned, say what it misses, and say how you would check the requirement completely.

> [!SOLUTION] Show solution
>
> 1. The single-run property: whenever a debug read happens without authorisation, the data returned in the next cycle is 0. In SVA, `dbg_rd && !dbg_auth |=> dbg_rdata == 0`, with a cover on `dbg_rd && !dbg_auth` so that the check is not vacuous.
> 2. What it misses: the key can still influence anything else the debug port shows, for example how many cycles a read takes, an error flag, or a status bit that depends on the key. The property constrains one output value only.
> 3. The complete requirement is noninterference: build a miter with two copies that receive the same debug commands with `dbg_auth = 0` and different keys, and assert that every output of the debug port, in every cycle, is equal in the two copies.
> 4. If the design is too large for a formal tool, track the flow instead: tag the key bits, simulate unauthorised debug reads, and report any tag that reaches the debug outputs, remembering that simulation sees only the reads you run.

The [next chapter](/hardware-threat-modelling-in-practice) starts one step earlier, from the threat model, and shows how each threat in it becomes a concrete experiment of the kind this chapter ran.

## Sources {#sources}

- IEEE Std 1800, *SystemVerilog: Unified Hardware Design, Specification, and Verification Language*, the clauses on assertions.
- G. Dessouky et al., "HardFails: Insights into Software-Exploitable Hardware Bugs", USENIX Security 2019.
- M. R. Fadiheh, D. Stoffel, C. Barrett, S. Mitra and W. Kunz, "Processor Hardware Security Vulnerabilities and their Detection by Unique Program Execution Checking", DATE 2019.
- W. Hu, A. Ardeshiricham and R. Kastner, "Hardware Information Flow Tracking", ACM Computing Surveys, 2021.
- K. Laeufer, J. Koenig, D. Kim, J. Bachrach and K. Sen, "RFUZZ: Coverage-Directed Fuzz Testing of RTL on FPGAs", ICCAD 2018.
- J. Hur, S. Song, D. Kwon, E. Baek, J. Kim and B. Lee, "DifuzzRTL: Differential Fuzz Testing to Find CPU Bugs", IEEE Symposium on Security and Privacy 2021.
- R. Kande, A. Crump, G. Persyn, P. Jauernig, A.-R. Sadeghi, A. Tyagi and J. Rajendran, "TheHuzz: Instruction Fuzzing of Processors Using Golden-Reference Models for Finding Software-Exploitable Vulnerabilities", USENIX Security 2022.
