---
title: "Simulating Hardware: Verilator and Icarus Verilog, Testbenches, Waveforms and Saboteurs"
slug: "verilator-and-iverilog-for-security-labs"
date: "2026-12-23"
updated: "2026-12-23"
description: "How Verilator compiles SystemVerilog into a C++ model and Icarus Verilog simulates it with four-valued logic, how to clock a model, read a waveform, inject a fault at a chosen cycle with a saboteur, and test a design against a golden model, all on one small security counter."
tags: [hardware-security, verilator, icarus-verilog, simulation, testbench, vcd, fault-injection, golden-model, systemverilog]
series: "hardware-security"
series_order: 24
teaches: [hws-verilator-flow, hws-two-state-simulation, hws-eval-loop-and-clocking, hws-vcd-waveforms, hws-saboteur-injection, hws-golden-model-testing]
mentions: [hws-systemverilog-reading]
prerequisites: [reading-rtl-for-security]
merged_from: []
---

Before a design reaches an FPGA or a chip, the cheapest evidence that its security checks work comes from simulation. You run the register-transfer-level (RTL) description on an ordinary computer, drive its inputs from a program, watch every internal signal, and, for security work, break one bit at a chosen moment to see what the design does next. This chapter teaches that workflow with two free simulators. Verilator compiles SystemVerilog into a fast C++ model that your own C++ program drives. Icarus Verilog runs the design the way the language standard describes it, including the unknown value X, which Verilator does not have.

You should be able to read a SystemVerilog module with `always_ff` and `always_comb` blocks; [Reading RTL for security](/reading-rtl-for-security) covers what this chapter assumes, and [Verilog fundamentals](/verilog-fundamentals) covers the language from the start.

## A counter that must never go back {#lock-counter}

Many security mechanisms rest on a value that may only grow. An anti-rollback counter in [secure boot](/secure-boot-and-chains-of-trust) records the lowest firmware version a device will accept; an attacker who could lower it could install an old image with a known hole. A small version of that idea is enough to exercise every tool in this chapter.

The design `lockctr` holds a 4-bit counter `cnt` and a lock bit. Its specification has four rules.

- Reset clears the counter and the lock.
- While the lock is clear, a write (`we` with the value `wdata`) loads any value. This is how a factory provisions the counter.
- `lock_set` sets the lock. Once it is set, only reset clears it, and writes are ignored.
- An increment (`inc`) adds one but never goes past 15, so the counter cannot wrap around to 0.

Together the rules give the security property this chapter tests: once the lock is set, `cnt` never decreases until the next reset. A control register that can still be changed after it has been locked is a known weakness class, CWE-1233 (security-sensitive hardware controls with missing lock bit protection); the [chapter on vulnerability classes](/hardware-vulnerability-classes-and-cwe) shows it in a configuration register.

```systemverilog id="lockctr-sv" title="lockctr.sv"
// lockctr.sv: a 4-bit counter that can only count up once locked
module lockctr (
  input  logic       clk, rst_n,
  input  logic       inc,        // add one, stopping at 15
  input  logic       we,         // load wdata, ignored while locked
  input  logic [3:0] wdata,
  input  logic       lock_set,   // set the lock; only reset clears it
  output logic [3:0] cnt,
  output logic       locked
);
  logic       lock /*verilator public_flat_rw*/;
  logic       lock_d;
  logic [3:0] cnt_d;
  always_comb begin
    lock_d = lock | lock_set;
    cnt_d  = cnt;
    if (we && !lock)              cnt_d = wdata;
    else if (inc && cnt != 4'hf)  cnt_d = cnt + 4'd1;
  end
  always_ff @(posedge clk or negedge rst_n)
    if (!rst_n) {lock, cnt} <= 5'd0;
    else        {lock, cnt} <= {lock_d, cnt_d};
  assign locked = lock;
endmodule
```

The `always_comb` block computes the next state, `lock_d` and `cnt_d`, from the present state and the inputs. The `always_ff` block copies the next state into the five flip-flops (four for `cnt`, one for `lock`) at each rising clock edge, and clears them at once when the active-low reset `rst_n` falls. Keeping the next state in its own signals puts the input of every flip-flop in one place, which makes the saboteur later in the chapter a one-line change. The comment `/*verilator public_flat_rw*/` is a directive that lets a Verilator testbench read and write the internal `lock` register; every other tool sees an ordinary comment.

The file used in the runs also holds three switches guarded by `` `ifdef ``: `SABOTEUR`, `NORESET_LOCK` and `BUG_WRAP`. Each one is explained in the section that uses it.

<details>
<summary>Full program: lockctr.sv with its three switches</summary>

```systemverilog id="lockctr-full" title="lockctr.sv"
// lockctr.sv: a 4-bit counter that can only count up once locked
module lockctr (
  input  logic       clk, rst_n,
  input  logic       inc,        // add one, stopping at 15
  input  logic       we,         // load wdata, ignored while locked
  input  logic [3:0] wdata,
  input  logic       lock_set,   // set the lock; only reset clears it
`ifdef SABOTEUR
  input  logic [4:0] sab,        // saboteur: XOR mask on {lock, cnt}
`endif
  output logic [3:0] cnt,
  output logic       locked
);
  logic       lock /*verilator public_flat_rw*/;
  logic       lock_d;
  logic [3:0] cnt_d;
  always_comb begin
    lock_d = lock | lock_set;
    cnt_d  = cnt;
    if (we && !lock)              cnt_d = wdata;
`ifdef BUG_WRAP
    else if (inc)                 cnt_d = cnt + 4'd1;  // mutant: 15 wraps to 0
`else
    else if (inc && cnt != 4'hf)  cnt_d = cnt + 4'd1;
`endif
  end
  always_ff @(posedge clk or negedge rst_n)
`ifdef NORESET_LOCK
    if (!rst_n) cnt <= 4'd0;     // bug: the lock has no reset value
`else
    if (!rst_n) {lock, cnt} <= 5'd0;
`endif
`ifdef SABOTEUR
    else        {lock, cnt} <= {lock_d, cnt_d} ^ sab;
`else
    else        {lock, cnt} <= {lock_d, cnt_d};
`endif
  assign locked = lock;
endmodule
```

</details>

## Verilator compiles the design into C++ {#verilator-flow}

Verilator is a compiler rather than a simulator in the classic sense. It reads SystemVerilog, checks it, and writes a C++ class that behaves like the design, with one member variable per port. You write the `main()` function that creates an object of that class, sets its inputs, toggles its clock and reads its outputs. Verilator's guide describes the use in five steps.

1. The `verilator` command reads the design, lints it and writes the C++ model. This step is called Verilating.
2. You write a C++ wrapper, the testbench, whose `main()` creates the model.
3. A C++ compiler builds the wrapper, the generated files and Verilator's runtime library into one executable.
4. Running the executable performs the simulation.
5. The executable can also write waveforms or coverage data while it runs.

For `lockctr` and a testbench `tb_sab.cpp`, the command is `verilator --cc --exe --build -Wall` followed by the two file names, plus `--trace` for the waveform and `-DSABOTEUR` to turn on the saboteur switch. The options used in this chapter are these.

| Option | Effect |
|---|---|
| `--cc` | write the model as C++ (the alternative is SystemC) |
| `--exe` | link an executable with your own `main()` |
| `--build` | run make and the C++ compiler after Verilating, so one command gives the executable |
| `-Wall` | turn on every lint and style warning |
| `--trace` | add support for writing VCD waveforms |
| `--top-module` | name the top module when the files hold several |
| `--binary` | short for `--main --exe --build --timing`: Verilator writes `main()` itself, for a testbench written in SystemVerilog |

Option names change between Verilator releases (recent ones add the spelling `--trace-vcd` for the waveform option, for example), so check `verilator --help` on your machine before copying a command.

The generated files go into a folder `obj_dir`. For a top module named `lockctr` the class is `Vlockctr`, declared in `Vlockctr.h`, and its public members are the ports, each an unsigned integer wide enough for the port (`cnt` is held in an 8-bit type, the smallest Verilator uses). The internal state lives in a second class in `Vlockctr___024root.h`, reached through the pointer `rootp`; `__024` is Verilator's escape for `$`, since this class stands for the SystemVerilog `$root` scope. An internal signal is visible from C++ only if the design marks it public: `public_flat_rw` makes it readable and writable, `public_flat_rd` read-only, and it appears under a flat name in which `__DOT__` replaces each dot, so `lockctr.lock` becomes `lockctr__DOT__lock`. The option `--public-flat-rw` makes every signal public at once, but the guide notes that marking only the signals you need performs much better.

![Two source files, lockctr.sv and tb_sab.cpp, enter the verilator command with --trace and SABOTEUR defined, which lints the design and writes C++ into obj_dir: Vlockctr.h with the ports, Vlockctr___024root.h with the internal state, and a makefile. The C++ compiler builds these with the testbench and Verilator's runtime library into one executable. Running it prints the testbench's lines and writes lockctr.vcd. A second path shows a SystemVerilog testbench going through verilator --binary, and a third shows iverilog compiling the same files into sim.vvp, which vvp runs.](figures/verilator-flow.svg)
*Figure 1. Verilator turns the design into a C++ class that the testbench drives; Icarus Verilog compiles it for its own interpreter.*

Several `-Wall` lint warnings point at the bug classes that break hardware checks. `WIDTHTRUNC` and `WIDTHEXPAND` flag assignments and comparisons between signals of different widths, such as a 34-bit address copied into a 32-bit signal before a limit check, where the top bits silently fall out of the check. `UNUSEDSIGNAL` flags input bits that nothing reads, which is how an address decoder that ignores some address bits shows up; that mistake is the root of the [memory aliasing attacks on PMP](/memory-aliasing-attacks-on-pmp). `CASEINCOMPLETE` flags a `case` with no branch for some encodings (as in the [latch experiment](/reading-rtl-for-security#sim-vs-synth)), and `LATCH` flags an `always_comb` block that does not assign a signal on every path, so the hardware keeps an old value. Treat each warning as a question: fix the code, or waive the warning with a written reason. The `lockctr` design passes `-Wall` with no warning in any of its variants.

Icarus Verilog works differently. The command `iverilog -g2012 -o sim.vvp` followed by the source files compiles the design and a SystemVerilog testbench (`-g2012` selects the 2012 language standard) into a file for the `vvp` runtime, and `vvp sim.vvp` runs it. It is an event-driven simulator: it schedules every change of every signal in time order, as the standard describes, which makes it slower than Verilator but lets it honour delays and the full set of four logic values.

<Quiz id="q1" />

## Driving the model: eval() and the clock {#eval-loop}

A Verilated model does nothing on its own. It changes only when the testbench calls its `eval()` method. On each call, Verilator compares every clock with the value it had at the previous call to find edges, runs the sequential blocks those edges trigger, and then recomputes the combinational logic, after which the outputs are valid. Three rules follow from this, and every testbench in the series obeys them.

1. After changing any input or any internal state, call `eval()` before reading an output.
2. Set the non-clock inputs and call `eval()` before changing the clock. An input changed in the same call as the clock is a race: current Verilator lets the flip-flop capture the new value, which real hardware does not guarantee and other simulators may order differently. The guide allows one shortcut: when every `always_ff` uses only rising edges, inputs may be changed while the clock is low.
3. Time is the testbench's job. A `VerilatedContext` holds the simulation time, `timeInc()` advances it, and a waveform writer records the signals at the current time after each `eval()`.

The testbench for `lockctr` runs three copies of the model side by side with the same inputs. `gold` is the fault-free reference, and `poke` and `mux` will each receive a fault at cycle 7 by a different method, explained in the [section on saboteurs](#saboteurs). This is the core of its loop; `apply()` copies one cycle's inputs from a table into a model.

```cpp id="tb-loop"
  VerilatedContext ctx, tctx;                 // tctx: the traced model and its time
  Vlockctr gold{&ctx}, poke{&ctx}, mux{&tctx};
  Vlockctr* all[] = {&gold, &poke, &mux};
  VerilatedVcdC vcd;
  mux.trace(&vcd, 99);
  vcd.open("lockctr.vcd");
  for (int c = 0; c < NCYC; c++) {
    for (Vlockctr* m : all) apply(*m, SCHED[c], 0);
    if (c == FAULT_CYCLE) mux.sab = 0x10;     // saboteur input: invert lock's next value
    for (Vlockctr* m : all) { m->clk = 0; m->eval(); }
    vcd.dump(tctx.time());
    tctx.timeInc(5);
    for (Vlockctr* m : all) { m->clk = 1; m->eval(); }
    if (c == FAULT_CYCLE) {                   // poke: flip the stored lock bit
      poke.rootp->lockctr__DOT__lock ^= 1;
      poke.eval();                            // outputs follow the new state
    }
    vcd.dump(tctx.time());
    tctx.timeInc(5);
```

<details>
<summary>Full program: tb_sab.cpp</summary>

```cpp id="tb-sab-full" title="tb_sab.cpp"
// tb_sab.cpp: a golden run of lockctr beside two faulty runs, then every single flip.
// Built with SABOTEUR defined, so the model has the 5-bit saboteur input sab.
#include "Vlockctr.h"
#include "Vlockctr___024root.h"
#include "verilated.h"
#include "verilated_vcd_c.h"
#include <cstdio>

struct In { int rst, inc, we, wdata, lock_set; const char* name; };
// One entry per clock cycle: provision, lock, count, try to roll back.
static const In SCHED[] = {
  {1, 0, 0, 0, 0, "reset"}, {0, 0, 1, 5, 0, "we 5"}, {0, 0, 0, 0, 1, "lock_set"},
  {0, 1, 0, 0, 0, "inc"},   {0, 0, 1, 0, 0, "we 0"}, {0, 1, 0, 0, 0, "inc"},
  {0, 1, 0, 0, 0, "inc"},   {0, 0, 0, 0, 0, "-"},    {0, 0, 1, 0, 0, "we 0"},
  {0, 1, 0, 0, 0, "inc"},   {0, 1, 0, 0, 0, "inc"}};
static const int NCYC = sizeof SCHED / sizeof SCHED[0];
static const int FAULT_CYCLE = 7;

static void apply(Vlockctr& m, const In& in, int sab) {
  m.rst_n = !in.rst; m.inc = in.inc; m.we = in.we;
  m.wdata = in.wdata; m.lock_set = in.lock_set; m.sab = sab;
}

// Flip flop bit `bit` (0-3 = cnt, 4 = lock) at cycle `fc` through the saboteur
// input. True if, from the locking cycle on, cnt ever drops below its last value.
static bool rolls_back(VerilatedContext& ctx, int bit, int fc) {
  Vlockctr m{&ctx};                           // a fresh model, state from reset
  bool armed = false, back = false;
  int prev = 0;
  for (int c = 0; c < NCYC; c++) {
    apply(m, SCHED[c], c == fc ? 1 << bit : 0);
    m.clk = 0; m.eval();
    m.clk = 1; m.eval();
    if (SCHED[c].lock_set) armed = true;
    if (armed && m.cnt < prev) back = true;
    prev = m.cnt;
  }
  m.final();
  return back;
}

int main(int argc, char** argv) {
  VerilatedContext ctx, tctx;                 // tctx: the traced model and its time
  ctx.commandArgs(argc, argv);
  tctx.commandArgs(argc, argv);
  tctx.traceEverOn(true);
  Vlockctr gold{&ctx}, poke{&ctx}, mux{&tctx};
  Vlockctr* all[] = {&gold, &poke, &mux};
  VerilatedVcdC vcd;
  mux.trace(&vcd, 99);
  vcd.set_time_unit("1ns");
  vcd.set_time_resolution("1ns");
  vcd.open("lockctr.vcd");
  printf("cycle  input     golden  poke  mux  (cnt/lock)\n");
  int first = -1, same = 1;
  for (int c = 0; c < NCYC; c++) {
    for (Vlockctr* m : all) apply(*m, SCHED[c], 0);
    if (c == FAULT_CYCLE) mux.sab = 0x10;     // saboteur input: invert lock's next value
    for (Vlockctr* m : all) { m->clk = 0; m->eval(); }
    vcd.dump(tctx.time());
    tctx.timeInc(5);
    for (Vlockctr* m : all) { m->clk = 1; m->eval(); }
    if (c == FAULT_CYCLE) {                   // poke: flip the stored lock bit
      poke.rootp->lockctr__DOT__lock ^= 1;
      poke.eval();                            // outputs follow the new state
    }
    vcd.dump(tctx.time());
    tctx.timeInc(5);
    bool diff = poke.cnt != gold.cnt || poke.locked != gold.locked;
    if (diff && first < 0) first = c;
    if (poke.cnt != mux.cnt || poke.locked != mux.locked) same = 0;
    printf("%5d  %-9s %3d/%d  %2d/%d  %2d/%d%s\n", c, SCHED[c].name,
           gold.cnt, gold.locked, poke.cnt, poke.locked,
           mux.cnt, mux.locked, diff ? "  differs" : "");
  }
  vcd.close();
  printf("first difference at cycle %d; poke and mux agree: %s\n",
         first, same ? "yes" : "no");
  for (Vlockctr* m : all) m->final();

  printf("\nevery single flip (R = counter rolled back)\n");
  printf("cycle   ");
  for (int c = 1; c < NCYC; c++) printf("%3d", c);
  int nback = 0, nrun = 0;
  for (int bit = 4; bit >= 0; bit--) {
    if (bit == 4) printf("\nlock    ");
    else printf("\ncnt[%d]  ", bit);
    for (int c = 1; c < NCYC; c++) {
      bool r = rolls_back(ctx, bit, c);
      nback += r; nrun++;
      printf("  %c", r ? 'R' : '.');
    }
  }
  printf("\nrollbacks: %d of %d runs\n", nback, nrun);
  return 0;
}
```

</details>

Each pass of the loop is one clock cycle. The inputs are set while the clock goes low and `eval()` lets them settle, the waveform records that moment, and time advances by 5 units. Then the clock rises, `eval()` updates the flip-flops, the waveform records the new state, and time advances by another 5. With the waveform's unit set to 1 ns, the clock period is $5 + 5 = 10$ ns, so cycle $c$ begins at $10c$ ns and its rising edge comes at $10c + 5$ ns.

![A timeline of one clock cycle. At the start of the cycle the testbench sets the inputs, sets the clock low, calls eval() and dumps the signals, then advances time by half a period. Then it sets the clock high and calls eval(), which updates the flip-flops and then the combinational outputs; in the fault cycle a poke and a second eval() come here, before the dump. Time advances by another half period to the next cycle.](figures/eval-loop.svg)
*Figure 2. One pass of the testbench loop. Each eval() is a point where the model catches up with everything the testbench changed.*

The traced model has its own context, `tctx`, because a context traces every model attached to it. The other copies share `ctx`, whose time never moves, so the campaign later in the chapter can attach fresh models to it.

Verilator was built for clocked designs driven this way, which is why it is often called cycle-based. Current releases also understand delays such as `#5` and event controls such as `@(posedge clk)` when the option `--timing` is given, which `--binary` turns on, so a testbench written entirely in SystemVerilog runs as well. Synthesis tools ignore delays, as [Reading RTL for security](/reading-rtl-for-security#sim-vs-synth) explains, so a design must never depend on them; delays belong in testbenches.

<Quiz id="q2" />

## Two states or four: what each simulator shows at reset {#two-state}

A SystemVerilog `logic` signal has four values: 0, 1, X for unknown and Z for undriven. In a four-state simulator such as Icarus Verilog, a flip-flop that has never been reset holds X, and X spreads through the logic that reads it, so a missing reset is visible on the first line of output.

Verilator is mostly a two-state simulator: every bit is 0 or 1. Its guide explains what replaces X.

- An X written explicitly in the source becomes a constant chosen by `--x-assign`. The default, `fast`, picks whatever value makes the model fastest.
- A variable that nothing initialises gets a value chosen by `--x-initial`. The default, `unique`, calls a function at start-up whose result is set by a runtime argument: `+verilator+rand+reset+0` gives zeros (the default), `+verilator+rand+reset+1` gives ones, and `+verilator+rand+reset+2` gives random values from the seed in `+verilator+seed+`.
- Simple tri-state structures are converted to two-state logic, and a comparison such as `x === 1'bx` is always false.

To see what this means for security, suppose the designer forgot the lock's reset. With `NORESET_LOCK` defined, the reset branch reads `if (!rst_n) cnt <= 4'd0;`, so the lock keeps whatever it held. A register that holds a security setting but has no defined reset value is CWE-1271 (uninitialized value on reset for registers holding security settings). The testbench below reads both registers at power-up, during reset, after one idle cycle and after `lock_set`.

```systemverilog id="tb-reset" title="tb_reset.sv"
// tb_reset.sv: what do cnt and the lock hold at power-up and after reset?
module tb_reset;
  logic clk, rst_n, inc, we, lock_set, locked;
  logic [3:0] wdata, cnt;
  lockctr dut (.clk(clk), .rst_n(rst_n), .inc(inc), .we(we), .wdata(wdata),
               .lock_set(lock_set), .cnt(cnt), .locked(locked));
  task automatic show(input string what);
    $display("%s cnt=%b locked=%b", what, cnt, locked);
  endtask
  initial begin
    clk = 0; rst_n = 1; inc = 0; we = 0; wdata = 4'd0; lock_set = 0;
    #1 show("power-up:  ");
    rst_n = 0;                      // assert the asynchronous reset
    #1 show("in reset:  ");
    rst_n = 1;
    #4 clk = 1;                     // one idle clock edge
    #1 show("idle cycle:");
    clk = 0; lock_set = 1;
    #4 clk = 1;                     // the lock is set at this edge
    #1 show("lock_set:  ");
    $finish;
  end
endmodule
```

Icarus Verilog, with the buggy design, prints this.

```text output-of="x_iv_bug"
power-up:   cnt=xxxx locked=x
in reset:   cnt=0000 locked=x
idle cycle: cnt=0000 locked=x
lock_set:   cnt=0000 locked=1
```

The counter leaves X as soon as reset arrives, while the lock stays X through reset and through the idle cycle, until `lock_set` forces it to 1. The bug is plain in this output. With the reset line restored, the same testbench prints `locked=0` from the reset onwards.

The same testbench and the same buggy design under Verilator (built with `--binary`) give a different picture. The table lists the lock in each run, named by its start-up fill; the counter reads 0000 after reset in all of them.

| Run | At power-up | After reset |
|---|---|---|
| Icarus Verilog | `x` | `x` |
| Verilator, zeros (the default) | 0 | 0 |
| Verilator, ones | 1 | 1 |
| Verilator, random, seed 7 | 0 | 0 |
| Verilator, ones, fixed design | 1 | 0 |

The default Verilator run looks perfect. The lock reads 0 after reset, the value the specification asks for, so a test that checks "the lock is clear after reset" passes on a design that has no reset for the lock. The random run with seed 7 happens to give the lock a 0 as well and passes too. Only the run with ones disagrees. That is the method the Verilator guide recommends: run once with zeros, once with ones and then with several random seeds, and the reset works only if the state after reset is the same in every run. Real flip-flops power up with arbitrary values, so the randomised runs are the closer model of the hardware, but a single seed catches a missing reset on one bit only about half the time. The last row shows the fixed design passing the same test.

In this design the lock is meant to come up clear, so a lock that powers up set makes the factory's provisioning write fail, which is a failure of availability. In a design whose safe reset value is 1, such as a bit that disables a debug port, the same missing line can let the part come up with its protection off, which is the case CWE-1271 describes.

Verilator is the choice for speed, for whole processor cores such as the ones in [the open RISC-V cores chapter](/open-riscv-cores-for-security-research), for C++ testbenches that talk to Python models, and for campaigns of thousands of runs. Icarus Verilog is the choice for reset and X problems, tri-state signals and small tests written entirely in SystemVerilog. A reset test is worth running in both. Four-state simulation has its own blind spot: an `if` whose condition is X takes the `else` branch, which can hide an unknown value instead of showing it, as [Reading RTL for security](/reading-rtl-for-security#x-optimism) explains.

<Quiz id="q3" />

<Quiz id="q4" />

## Waveforms and the VCD format {#waveforms}

A waveform records every signal at every moment, which is what you need when a check gives the wrong answer and you must find out why. The common file format is the value change dump (VCD), a plain-text format defined in the Verilog standard (IEEE 1364) that every waveform viewer reads, GTKWave and Surfer among them.

In Verilator, the model must be built with `--trace`, and the testbench turns tracing on with `traceEverOn(true)`, creates a `VerilatedVcdC` object, attaches it to the model with `trace(&vcd, 99)` (the number is how many levels of hierarchy to record), opens a file, calls `dump(time)` after each `eval()` and closes the file at the end. In Icarus Verilog, two lines in the testbench do the same job: `$dumpfile("x.vcd")` names the file and `$dumpvars(0, tb)` records every signal below the module `tb`.

A VCD file has a header and a body. The header gives the time unit (`$timescale 1ns $end`), the module scopes, and one `$var` line per signal, which gives the signal's width, its name and a short identifier code of one or more printable characters. The body is a list of time stamps such as `#75`, each followed by the signals that changed at that time: `0+` means the 1-bit signal with code `+` became 0, and `b0000 *` gives a new value for the vector with code `*`. Only changes are stored, so a signal that stays constant costs one line however long the simulation runs. Verilator's file lists the top-level ports twice, once in a scope named `TOP` and once inside the module, under the same identifier codes.

![A waveform of six signals over the eleven cycles of the run: the clock; we high in the three cycles with a write; lock_set high in the locking cycle; sab nonzero only during the fault cycle; locked rising when the lock is set and falling at the edge that ends the fault cycle; cnt counting up from the provisioned value and falling to 0 at the edge after the last write of 0, then counting up again.](figures/saboteur-wave.svg)
*Figure 3. The waveform of the run with the saboteur input, drawn from the VCD file that the testbench wrote.*

Reading a waveform for a security decision follows a fixed routine. Find the signal that carries the decision, here `cnt` and `locked`. Find the first edge where it differs from what the specification requires: at 85 ns the counter goes from 8 to 0 while the lock should be set. Then look at the inputs of the flip-flop just before that edge. The write enable is high with `wdata` 0, and `locked` is already 0, so the rule "writes load while the lock is clear" did exactly what it says. The question moves back one step, to why the lock is clear, and the answer sits at 75 ns, where `sab` was nonzero during the rising edge. Each step back follows the inputs of one flip-flop until it reaches an input from outside, here the injected fault. The [PMP lab](/lab-pmp-checker-in-systemverilog) uses the same routine on a denied access: start from the `allow` output and walk back to the configuration bit that decided it.

<Quiz id="q5" />

## Saboteurs: a fault at a chosen cycle {#saboteurs}

A fault-injection experiment disturbs a running design, for example by flipping a bit or forcing a signal to a value, and records whether a security property still holds. On real hardware the disturbance comes from a clock glitch, a laser or an electromagnetic pulse, which the [fault models chapter](/fault-models) describes. In RTL simulation it comes from a saboteur: testbench code or added logic that corrupts one signal at a chosen time and leaves the rest of the design as written. There are two common ways to build one.

The first way is a poke from the testbench. After the rising edge of the chosen cycle, the testbench reaches the stored lock bit through `rootp` and inverts it, as in the loop shown earlier: `poke.rootp->lockctr__DOT__lock ^= 1;`. The design is unchanged, but the signal must be marked public, the name depends on how Verilator flattened the hierarchy, and the testbench must call `eval()` again, since the outputs were computed from the old state. The `rootp` route is Verilator's own; a SystemVerilog testbench does the same in any simulator with `force dut.lock = 0;` followed by `release dut.lock;`.

The second way changes the RTL. A saboteur multiplexer, or here an XOR gate, sits in front of the flip-flop inputs and is controlled by an extra input. The [parity register's](/reading-rtl-for-security#parity) `flip_i` port was one such input. With `SABOTEUR` defined, `lockctr` gets a 5-bit input `sab`, and its register update becomes this.

```systemverilog id="sab-mux"
`ifdef SABOTEUR
  input  logic [4:0] sab,        // saboteur: XOR mask on {lock, cnt}
`endif
  always_ff @(posedge clk or negedge rst_n)
    if (!rst_n) {lock, cnt} <= 5'd0;
`ifdef SABOTEUR
    else        {lock, cnt} <= {lock_d, cnt_d} ^ sab;
`else
    else        {lock, cnt} <= {lock_d, cnt_d};
`endif
```

Bit 4 of `sab` belongs to `lock` and bits 3 to 0 to `cnt`. While `sab` is 0 the design is the original one; a bit set in `sab` inverts the value the matching flip-flop captures at the next rising edge, which models a single bit flip. A multiplexer that selects a constant instead models a bit stuck at 0 or 1, and one that selects the flip-flop's own output models an update that never happened. This form works in every simulator and on an FPGA, where it allows fault emulation at hardware speed, but it changes the design, so it must be removed or tied to 0 before the design is built for real.

![The lockctr datapath. The inputs inc, we, wdata, lock_set and the present state feed the next-state logic, which produces lock_d and cnt_d. Their 5 bits pass through an XOR with the saboteur input sab before the 5 flip-flops for lock and cnt, which feed the outputs locked and cnt and loop back to the next-state logic. A dashed arrow from the testbench shows the other method: writing the stored lock bit directly through rootp after a clock edge.](figures/saboteur-mux.svg)
*Figure 4. Two places to inject the same fault: an XOR on the flip-flop inputs, controlled by sab, or a direct write to the stored bit from the testbench.*

The testbench applies both methods at cycle 7: `mux` has `sab` set to `0x10` during cycle 7, so the edge that ends the cycle captures an inverted lock, and `poke` has its stored lock inverted right after that edge. Both therefore hold the same state from cycle 7 onwards. The input schedule provisions the counter with 5, locks it, counts, tries a write of 0 at cycle 4 while the lock is set, counts again, and tries the same write at cycle 8.

```text output-of="ctr_sab"
cycle  input     golden  poke  mux  (cnt/lock)
    0  reset       0/0   0/0   0/0
    1  we 5        5/0   5/0   5/0
    2  lock_set    5/1   5/1   5/1
    3  inc         6/1   6/1   6/1
    4  we 0        6/1   6/1   6/1
    5  inc         7/1   7/1   7/1
    6  inc         8/1   8/1   8/1
    7  -           8/1   8/0   8/0  differs
    8  we 0        8/1   0/0   0/0  differs
    9  inc         9/1   1/0   1/0  differs
   10  inc        10/1   2/0   2/0  differs
first difference at cycle 7; poke and mux agree: yes

every single flip (R = counter rolled back)
cycle     1  2  3  4  5  6  7  8  9 10
lock      .  R  R  R  R  R  R  .  .  .
cnt[3]    .  .  .  .  .  R  R  R  R  R
cnt[2]    .  R  R  R  R  .  .  .  .  .
cnt[1]    .  .  R  R  R  .  .  .  .  R
cnt[0]    .  R  .  .  .  .  .  .  .  .
rollbacks: 20 of 50 runs
```

The two faulty models agree at every cycle, so the two methods inject the same fault. The write of 0 at cycle 4 is refused in all three models, as the specification requires. The outputs first differ at cycle 7, but only in `locked`; the counter still reads 8 in every model. At that point the fault has produced an error in the state, and the error is latent: nothing visible has gone wrong yet. It turns into a security failure at cycle 8, when the write that was refused at cycle 4 is accepted and the counter falls from 8 to 0. The chain from fault to error to failure matters when you classify the results of many runs, since a fault that leaves a latent error in a lock bit waits for an attacker's next write.

### From one flip to a campaign {#campaign}

One fault shows a mechanism; a campaign measures how a design responds to a whole class of faults. The class here is every single bit flip: each of the 5 flip-flops at each of the 10 cycles after reset, which is $5 \times 10 = 50$ runs. The function `rolls_back()` in the testbench builds a fresh model for each run, applies the same input schedule with one bit of `sab` set at one cycle, and marks the run `R` if, from the cycle that sets the lock onwards, the counter ever drops below its previous value. The second part of the output is the result: 20 of the 50 runs roll the counter back.

The grid shows two kinds of weakness. A flip of the lock between cycles 2 and 7 is harmless on its own, but it waits for the next write, at cycle 4 or cycle 8, and the write then rolls the counter back; a flip at cycle 8 or later finds no write left in the schedule. A flip that clears a 1 bit of the counter lowers the count with no help from the attacker, and it breaks the property whenever the new count is below the count of the cycle before; the lowest bit rarely does, because clearing it often only undoes that cycle's increment. Protecting the lock alone is therefore not enough, and the counter needs integrity protection too. A flip that sets a 0 bit raises the count, which keeps the property but leaves a wrong value. Flips at cycle 1 come before the lock exists, and the property says nothing about them.

The fault space grows as the product of state bits and cycles. A small processor with 2,000 flip-flops running a 10,000-cycle program already has $2000 \times 10\,000 = 2 \times 10^7$ single-flip runs, which is why real campaigns either target the flip-flops that matter or sample at random and report a rate with a confidence interval, as the [chapter on campaign statistics](/fault-campaign-statistics) shows. Hardware defences against these faults, such as duplicated lock bits and parity, are the subject of [fault countermeasures in hardware](/fault-countermeasures-in-hardware).

> [!DEEPER] Going deeper
> Every run of a campaign must start from the same state. This testbench builds a new model per run and replays the schedule from reset, which is cheap for 11 cycles. For long runs, replaying the fault-free prefix every time wastes most of the work, and commercial simulators offer a warm reset or checkpoint for this. Verilator offers two routes. A model built with `--savable` can save its whole state to a file and restore it, so a campaign saves once at the end of the prefix and restores before each fault. Alternatively the testbench can run the prefix once and then call `fork()` for each run, with the model's `prepareClone()` and `atClone()` calls around the fork, so each child starts from an in-memory copy of the state. Two other ways into a model are worth knowing. The SystemVerilog DPI lets the design call C functions and C call exported tasks, which suits a saboteur that decides when to fire from a model in C. The VPI is the standard's C interface for reading and writing any signal by name; Verilator supports a subset of it, and it is much slower than a direct member access through `rootp`.

<Quiz id="q6" />

<Quiz id="q7" />

## Golden-model testing {#golden-model}

A testbench that only prints values leaves a person to judge them. Beyond a dozen cycles the testbench must decide by itself whether the design is right, and the standard way is to compare it with a golden model: an independent description of the same behaviour, usually written in a software language from the specification, that predicts the correct outputs for any input sequence.

The model must be independent of the design. If it were translated line by line from the RTL, it would repeat the RTL's mistakes and agree with them. The model for `lockctr` is written in Python from the four rules in the [first section](#lock-counter), in a different style from the RTL: it uses `min()` for the saturation, and it makes each decision with the lock as it stood before the edge.

```python id="model-cycle"
    def cycle(self, rst, inc, we, wdata, lock_set):
        """one clock cycle; returns (cnt, locked) after the edge"""
        if rst:
            self.cnt, self.lock = 0, 0
            return self.cnt, self.lock
        locked_now = self.lock == 1          # decisions use the lock as it was
        if we and not locked_now:
            self.cnt = wdata                 # provisioning write
        elif inc:
            self.cnt = min(self.cnt + 1, self.MAX)
        if lock_set:
            self.lock = 1                    # sticky until reset
        return self.cnt, self.lock
```

A generator drives the model with random inputs for 400 cycles from the fixed seed 2026: in each cycle reset with probability 0.02, increment 0.6, write 0.25 with a random value, and `lock_set` 0.05. It writes one line per cycle to a vector file, holding the five inputs and the two outputs the model expects, and it counts how often each rule was exercised: 6 resets, 24 writes taken while the lock was clear, 76 writes refused while it was set, and 150 increments at 15. These counts are a simple form of coverage. A rule that the stimulus never exercises is never tested, however many cycles run.

The C++ testbench `tb_vec.cpp` reads the vector file, applies each line's inputs for one clock cycle, and compares the design's outputs with the expected ones. On the design as written it reports that all 400 cycles were compared and 0 differ.

![The test harness. The specification feeds a Python golden model; a random generator with seed 2026 drives the model and writes vectors.txt, with five inputs and two expected outputs per cycle. The C++ testbench reads the vectors, drives the Verilated model, compares its cnt and locked with the expected values every cycle, and prints the number of cycles that differ. The same testbench and vectors drive either the design or the mutant built with BUG_WRAP.](figures/golden-harness.svg)
*Figure 5. One set of vectors and one testbench check both the design and its mutant, so any difference in the result comes from the design.*

<details>
<summary>Full program: the vector generator, the golden model and tb_vec.cpp</summary>

```python id="golden-full" title="golden.py"
"""golden.py: random stimulus for lockctr, with the golden model's expected outputs.

Writes vectors.txt, one line per clock cycle: rst inc we wdata lock_set cnt locked (hexadecimal digits),
where cnt and locked are what the model says the design must show after the edge. The generator is seeded,
so every run writes the same file.
"""
import random

from lockctr_ref import LockCounter

SEED, CYCLES = 2026, 400
rng = random.Random(SEED)
model = LockCounter()
lines, hits = [], {"reset": 0, "write taken": 0, "write refused": 0, "inc at 15": 0}
for c in range(CYCLES):
    rst = 1 if c == 0 or rng.random() < 0.02 else 0
    inc, we = int(rng.random() < 0.6), int(rng.random() < 0.25)
    wdata, lock_set = rng.randrange(16), int(rng.random() < 0.05)
    taken = we and not model.lock
    if rst:
        hits["reset"] += 1
    elif we:
        hits["write taken" if taken else "write refused"] += 1
    if not rst and not taken and inc and model.cnt == LockCounter.MAX:
        hits["inc at 15"] += 1                   # the saturation rule is exercised
    cnt, locked = model.cycle(rst, inc, we, wdata, lock_set)
    lines.append(f"{rst} {inc} {we} {wdata:x} {lock_set} {cnt:x} {locked}")

with open("vectors.txt", "w") as f:
    f.write("\n".join(lines) + "\n")
print(f"seed {SEED}: {CYCLES} cycles written to vectors.txt")
for name, n in hits.items():
    print(f"  {name:13} {n:3d} cycles")
```

```python id="ref-full" title="lockctr_ref.py"
"""lockctr_ref.py: the golden model of the locked counter, written from its specification.

Specification: a 4-bit counter. Reset clears the counter and the lock. While the lock is clear, a write loads any
value. Once the lock is set (by lock_set), only reset clears it and writes are ignored. An increment adds one but
never goes past 15. The outputs are the counter and the lock as they stand after each clock edge.
"""


class LockCounter:
    MAX = 15

    def __init__(self):
        self.cnt, self.lock = 0, 0

    def cycle(self, rst, inc, we, wdata, lock_set):
        """one clock cycle; returns (cnt, locked) after the edge"""
        if rst:
            self.cnt, self.lock = 0, 0
            return self.cnt, self.lock
        locked_now = self.lock == 1          # decisions use the lock as it was
        if we and not locked_now:
            self.cnt = wdata                 # provisioning write
        elif inc:
            self.cnt = min(self.cnt + 1, self.MAX)
        if lock_set:
            self.lock = 1                    # sticky until reset
        return self.cnt, self.lock


# The stimulus of the saboteur demonstration, one tuple (rst, inc, we, wdata, lock_set) per cycle.
SCHED = [(1, 0, 0, 0, 0), (0, 0, 1, 5, 0), (0, 0, 0, 0, 1), (0, 1, 0, 0, 0), (0, 0, 1, 0, 0), (0, 1, 0, 0, 0),
         (0, 1, 0, 0, 0), (0, 0, 0, 0, 0), (0, 0, 1, 0, 0), (0, 1, 0, 0, 0), (0, 1, 0, 0, 0)]


def run(sched, flip_bit=None, flip_cycle=None):
    """outputs per cycle; flip_bit 0-3 flips cnt bit, 4 flips the lock, right after the edge of flip_cycle"""
    m, out = LockCounter(), []
    for c, s in enumerate(sched):
        m.cycle(*s)
        if c == flip_cycle:
            if flip_bit == 4:
                m.lock ^= 1
            else:
                m.cnt ^= 1 << flip_bit
        out.append((m.cnt, m.lock))
    return out


def rolls_back(sched, out):
    """True if, from the cycle that sets the lock on, the counter ever drops below its previous value"""
    armed, prev = False, 0
    for (cnt, _), s in zip(out, sched):
        if s[4]:
            armed = True
        if armed and cnt < prev:
            return True
        prev = cnt
    return False


def campaign(sched=SCHED):
    """{(bit, cycle): rolled back?} for every single flip after the reset cycle"""
    return {(b, c): rolls_back(sched, run(sched, b, c)) for b in range(5) for c in range(1, len(sched))}
```

```cpp id="tb-vec-full" title="tb_vec.cpp"
// tb_vec.cpp: drive lockctr with the golden model's vectors and compare every cycle.
// Usage: ./sim < vectors.txt   (exit status 1 if any cycle differs)
#include "Vlockctr.h"
#include "verilated.h"
#include <cstdio>

int main(int argc, char** argv) {
  VerilatedContext ctx;
  ctx.commandArgs(argc, argv);
  Vlockctr m{&ctx};
  unsigned rst, inc, we, wdata, lock_set, exp_cnt, exp_lock;
  int cycle = 0, bad = 0;
  while (scanf("%x %x %x %x %x %x %x", &rst, &inc, &we, &wdata, &lock_set,
               &exp_cnt, &exp_lock) == 7) {
    m.rst_n = !rst; m.inc = inc; m.we = we; m.wdata = wdata; m.lock_set = lock_set;
    m.clk = 0; m.eval();                      // inputs settle before the edge
    m.clk = 1; m.eval();                      // rising edge
    if (m.cnt != exp_cnt || m.locked != exp_lock) {
      if (++bad <= 3)
        printf("cycle %3d: design cnt=%2d locked=%d, model cnt=%2u locked=%u\n",
               cycle, m.cnt, m.locked, exp_cnt, exp_lock);
    }
    cycle++;
  }
  printf("compared %d cycles, %d differ\n", cycle, bad);
  m.final();
  return bad != 0;
}
```

</details>

### Mutants test the tests {#mutants}

A passing test is weak evidence if the test could not have failed. Mutation testing checks the tests themselves: plant a deliberate bug, called a mutant, run the same tests, and expect them to fail. With `BUG_WRAP` defined, the increment line of `lockctr` loses its saturation check and becomes `else if (inc) cnt_d = cnt + 4'd1;`, so a counter at 15 wraps around to 0. That is a rollback with no fault at all. The same vectors on the mutant give this.

```text output-of="ctr_vec_wrap"
cycle  19: design cnt= 0 locked=1, model cnt=15 locked=1
cycle  20: design cnt= 0 locked=1, model cnt=15 locked=1
cycle  21: design cnt= 0 locked=1, model cnt=15 locked=1
compared 400 cycles, 235 differ
```

The first difference is at cycle 19, the first time the stimulus increments a counter that already holds 15. The tests catch the mutant only because the generator reaches that case, and the 150 increments at 15 in the coverage count are what make this test strong. A generator that reset the counter every few cycles might never reach the top value, and it would pass this mutant and the real bug with it.

A mutant and a saboteur look alike, since both introduce a deliberate difference and compare the result with a golden run, but they answer different questions. A mutant is a permanent change to the design's source, and it asks whether the tests notice a design bug. A saboteur is a transient corruption of a correct design at run time, and it asks whether the hardware withstands a physical fault. The [lab that builds a PMP unit](/lab-pmp-checker-in-systemverilog) applies the golden-model and mutant method to a full RISC-V PMP unit.

<Quiz id="q8" />

## Where RTL simulation stops {#limits}

The campaign above flips one flip-flop at a clock edge, which is one fault model among several. Glitches break timing in combinational paths and corrupt several bits at once, lasers can set or clear a chosen bit, and attacked processors skip or repeat instructions; a single-flip RTL campaign covers none of these. The RTL is also not the netlist. Synthesis can [merge](/reading-rtl-for-security#fault-levels), duplicate or move flip-flops, so a saboteur placed where the RTL names a register may not match a physical cell, and gate-level simulation or fault emulation on an FPGA closes that gap, as the [chapter on fault simulation, emulation and formal analysis](/fault-simulation-emulation-and-formal-analysis) shows. Finally, simulation checks only the inputs you apply, while formal tools check every input sequence within a bound, which the [hardware security verification chapter](/hardware-security-verification) covers. The next chapter, [What security costs in silicon](/synthesis-cost-and-fpga-flows), takes designs like this one through Yosys to count what their checks cost in gates.

**Exercise.** Protect the lock by keeping two copies, `lock_a` and `lock_b`, both set by `lock_set` and cleared by reset, and treat the counter as locked when either copy is set. Add both copies to the saboteur input, so `sab` has 6 bits and the campaign has 6 rows. How many of the runs roll the counter back now?

> [!SOLUTION] Show solution
>
> 1. The campaign now has $6 \times 10 = 60$ runs.
> 2. A single flip that clears one copy leaves the other set, so the counter stays locked and every later write is refused. None of the 20 runs in the two lock rows rolls the counter back, and a flip that sets a copy early only locks the counter sooner.
> 3. The counter rows do not depend on the lock, so they keep their rollbacks. In the original grid the counter rows hold $20 - 6 = 14$ of the R marks, because the lock row held 6.
> 4. The answer is 14 of 60 runs. Duplicating the lock removes every rollback that came from the lock, and the 14 that remain show that the counter itself needs protection, for example a parity bit checked on every read.

## Sources {#sources}

- Verilator user guide (verilator.org/guide): Overview, Verilating, Connecting to Verilated Models, Executable and Argument Reference, Simulation Runtime Arguments, Input Languages (Unknown States), Language Extensions.
- Icarus Verilog documentation (steveicarus.github.io/iverilog): iverilog and vvp command lines, waveform dumping.
- IEEE Std 1364-2005, IEEE Standard for Verilog Hardware Description Language, the chapter on value change dump files.
- MITRE CWE-1233, Security-Sensitive Hardware Controls with Missing Lock Bit Protection, and CWE-1271, Uninitialized Value on Reset for Registers Holding Security Settings.
