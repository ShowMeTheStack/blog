---
title: "Evaluating Fault Resistance Before Silicon: RTL Saboteurs, FPGA Emulation and Formal Analysis"
slug: "fault-simulation-emulation-and-formal-analysis"
date: "2026-12-24"
updated: "2026-12-24"
description: "How fault resistance is evaluated on models of a design before a chip exists: the abstraction ladder from gate level to the ISA, RTL campaigns with saboteurs, FPGA emulation and SAT-based formal analysis, with one RISC-V PMP entry attacked by simulation, enumeration and a solver."
tags: [hardware-security, fault-injection, fault-simulation, fpga-emulation, formal-verification, sat, verilator, yosys, pmp, riscv]
series: "hardware-security"
series_order: 132
teaches: [hws-fault-abstraction-ladder, hws-rtl-fault-simulation, hws-fpga-fault-emulation, hws-formal-fault-analysis]
mentions: [hws-saboteur-injection, hws-verilator-flow]
prerequisites: [faults-against-secure-boot]
merged_from: []
---

A glitch campaign on a finished chip tells you how often something went wrong, but rarely where inside the chip the fault landed, and its results arrive after the design is frozen. Designers of secure hardware therefore also attack their designs earlier, on models: they flip a chosen bit at a chosen clock edge in a simulation, run the same experiment on an FPGA at hardware speed, or ask a solver whether any fault in a stated set can break a security property. This chapter places these methods on one ladder and runs three of them on one RISC-V PMP entry.

**Prerequisites:** [fault models](/fault-models) for describing a fault by its location, timing, multiplicity and effect; [saboteurs](/verilator-and-iverilog-for-security-labs#saboteurs) and the [Verilator flow](/verilator-and-iverilog-for-security-labs#verilator-flow) for injecting a fault into an RTL simulation; and the [decoded PMP entry](/pmp-as-a-security-boundary#example-a) that the worked example reuses. [The previous chapter](/faults-against-secure-boot) evaluated hardened boot code in a model; this chapter studies the evaluation methods themselves.

## What a physical campaign leaves open {#why-model}

Quénéhervé, Tanguy, Lapôtre and colleagues clock-glitched three RISC-V soft cores, CVA6, Ibex and VexRiscv, running on FPGA boards while each core programmed one PMP entry. Their 2026 study swept the glitch width and the glitch offset over 91 values each and the delay after the trigger over 101 clock cycles, which gives

$$
91 \times 91 \times 101 = 836{,}381
$$

injections per core. After each injection they read the final values of `pmpcfg0` and `pmpaddr0` over a serial port. On Ibex, 832,798 runs were normal, 1,381 crashed and 2,202 left a corrupted PMP register.

Such a campaign is the ground truth for one board, and the same group named its limits in a 2024 paper: the effect of a glitch drifts between campaigns as temperature and component ageing change, the signals inside the core cannot all be recorded, and two implementations are hard to compare under exactly the same faults. The campaign also sees only the end result, a wrong register value, with no record of which flip-flop or which clock cycle the glitch disturbed.

A model of the design removes these limits. Every run is repeatable, every signal is visible, and the fault goes exactly where and when the evaluator puts it. The price is that the evaluator also decides which faults exist: a simulation that flips single register bits says nothing about a glitch that corrupts three bits at once.

Every method needs the same bookkeeping. A **golden run**, the execution without a fault, records the expected behaviour, and each faulty run is compared with it and classified. The reliability literature, as surveyed by Bekele, Limbrick and Kelly (IEEE Access, 2023), uses four classes: **silent data corruption** (a wrong result that nothing detects), **detected unrecoverable error** (an exception or alarm stops the system), **hang** (no result within a time limit) and **masked** (no visible effect). Security evaluations add a success predicate that states what the attacker wants, for example "the store into the protected region went through". A campaign also needs a timeout, so that a run that hangs is stopped and classified as a hang instead of stalling the campaign. [The chapter on campaign statistics](/fault-campaign-statistics#campaign) turns these classes into rates with error bars.

## The abstraction ladder {#ladder}

Bekele et al. sort fault injection into four families. **Hardware fault injection** (HFI) disturbs a real device. **Emulation-based fault injection** (EFI) maps the design onto an FPGA with fault logic added. **Simulation-based fault injection** (SFI) injects into a simulation of the hardware description. **Software-implemented fault injection** (SWIFI) changes the software, or the register and memory contents that the software sees. Formal analysis is a fifth route that runs nothing and reasons about all faults of a class at once. Ordered by closeness to silicon, the methods form a ladder (Figure 1).

![A ladder of five rungs, from top to bottom: physical device, netlist, RTL, FPGA emulation and ISA level. An arrow on the left points up and is labelled fidelity; a second arrow points down and is labelled speed and software reach. Beside each rung are published examples: clock glitches on soft cores on FPGA boards; Z01X netlist simulation and SYNFI; QuestaSim, Verilator and interval property checking; LiteInjector; QEMU, Spike and gem5. Formal analysis is marked on the netlist and RTL rungs.](figures/ladder.svg)
*Figure 1. The abstraction ladder. Each rung down the page trades fidelity for speed; formal analysis works on the netlist or the RTL.*

Each rung expresses different faults.

- **Netlist.** After synthesis the design is a network of standard cells. A netlist simulator can flip a flip-flop, a **single-event upset** (SEU), or put a one-cycle pulse on a combinational net, a **single-event transient** (SET), which matters only if a flip-flop samples it. Tedeschi et al. (IEEE Access, 2026) evaluated their Temporal Lockstep version of the Ibex core this way with the commercial Z01X simulator.
- **RTL.** At register-transfer level a fault is a wrong value captured by a register at a clock edge. RTL simulation is cycle-accurate and much faster than netlist simulation, but it knows nothing of placement, wire delays or the cells that synthesis creates, so a glitch in a combinational path appears only through its effect on a register.
- **FPGA emulation.** The RTL, with fault logic added, runs on an FPGA at hardware clock rates: the faults of RTL simulation, with software runs long enough to boot an operating system.
- **ISA or full-system level.** An instruction-set simulator such as QEMU or Spike models only architectural registers, memory and the instruction stream, so a fault is a flipped register or memory bit or a skipped instruction. It runs the whole software stack fastest, but cannot say which hardware fault causes a given effect. gem5 sits between this rung and RTL: its simple CPU models work at this level, and its detailed models add pipelines and caches whose state can also be faulted, at a much lower speed.

| Method | What it gives | What it misses |
|---|---|---|
| Physical device | real effects, timing and layout | root cause; drift; limited observation |
| Netlist simulation | every net, both SEU and SET | speed, so large campaigns are sampled |
| RTL simulation | cycle-exact, repeatable, every signal visible | effects below RTL: placement, delays, merged cells |
| FPGA emulation | hardware speed, long software runs | the design is modified; only modelled faults |
| ISA level | the full software stack, fastest | the microarchitecture; which physical fault is needed |
| Formal analysis | every fault in the model, with a proof | state explosion; needs a property and constraints |

The size of the fault space shows why speed matters. The PMP entry in this chapter has 40 bits of state and its experiment lasts 4 clock edges, so an exhaustive single-flip campaign has $40 \times 4 = 160$ runs. Tedeschi et al. counted the fault universe of one CoreMark kernel on the Ibex netlist, every net at every cycle of the region of interest, at more than 50 million faults.

<Quiz id="q1" />

## RTL fault simulation {#rtl-simulation}

At RTL, a fault is injected either by a **saboteur**, logic in front of a register that passes the value through when disabled and replaces it with a faulty one when enabled (an XOR mask for a flip, a constant for set and reset), or by forcing a signal from the testbench or the simulator's command language. [The Verilator chapter](/verilator-and-iverilog-for-security-labs#saboteurs) builds both. A saboteur keeps the fault model in the design files, so the same instrumented design can later go onto an FPGA.

Every simulation campaign follows one loop.

1. Run the design once without a fault and record the golden behaviour.
2. For each point of the fault space (location, time and effect), restore a known state, inject the fault, and run until the end of the experiment or a timeout.
3. Classify the run against the golden run.

Restoring the state cheaply matters, because every run shares the [fault-free prefix](/verilator-and-iverilog-for-security-labs#campaign). Larmann et al. (DATE, 2026) used the warm resets of the commercial QuestaSim simulator for this. At the ISA level, the InjectV framework of Lentini, Fardo, Di Carlo and Savino (a 2026 preprint) boots the operating system once in gem5, takes a checkpoint after initialisation and starts every run from it.

The fault space is the product of locations, times and effects, and an evaluator has three choices.

- An **exhaustive** campaign runs every point, which fits [small designs and short windows](/lab-fault-campaign-on-the-pmp-checker#exhaustive).
- A **sampled** campaign draws points at random and reports a rate with an error margin. Tedeschi et al. drew 1.5 million of their more than 50 million faults, which bounds the margin of every reported rate at ±0.105% with 99% confidence. The margin depends on the size of the sample and hardly at all on the size of the fault universe, as [the statistics chapter](/fault-campaign-statistics#sample-size) derives.
- A **guided** campaign uses knowledge of the program to choose the points. InjectV reads the execution trace against the binary to list candidate points: branches, the window between a value's write and its use, and the first instruction where a passing and a failing run diverge. On a PIN-verification benchmark it ran 46,067 guided and 46,067 random injections. The guided ones found 48 security violations and the random ones found 2. The authors estimate that a random campaign would need about 1,104,000 injections to match the guided success rate, so guidance cut the work by a factor of $1{,}104{,}000 / 46{,}067 \approx 24$, a saving of 95.8%.

Larmann et al. show what an RTL campaign contributes to a design. Their [PMP Snapshot Engine](/pmp-in-practice-reconfiguration-and-limits#snapshot-engine) stores each task's PMP configuration on chip with parity and loads it in one step at a task switch. On a simulated CV32E40S core, task 2 tries to read task 1's data after a switch, and the authors corrupted the PMP registers at random after the reconfiguration in 100,000 runs. Without the engine, 3.3% of the runs let task 2 read the secret; with the engine comparing the PMP registers against the stored snapshot, none did. Corrupting a stored snapshot succeeded in 3.4% of the runs without parity and in none with it. Skipping each instruction of the 40-instruction reconfiguration in turn found 2 whose skip exposed task 1's stack.

<Quiz id="q2" />

## A saboteur campaign on one PMP entry {#pmp-campaign}

The worked example takes the entry decoded in [the chapter on PMP as a security boundary](/pmp-as-a-security-boundary#example-a): `pmpcfg0` = 0x99 and `pmpaddr0` = 0x1018F, whose configuration byte has L = 1, A = 11 (NAPOT) and R = 1 with W = X = 0. The address register ends in four ones, so the region is $2^{4+3} = 128$ bytes, from 0x40600 to 0x4067F, and because L is set the entry binds M-mode too. An M-mode store to 0x40600 matches the entry, finds W = 0 and is denied. The glitch campaigns used the same byte and region size at a higher address.

The program has four clock edges after reset. Edge 1 writes `pmpaddr0`, edge 2 writes `pmpcfg0`, edges 3 and 4 do nothing, and then the store is checked. The design `pmp1` models entry 0 of an RV32 PMP: the two registers, the rule that a locked entry ignores writes, the matching modes and the store decision. A saboteur sits between each register's next-state logic and its flip-flops (Figure 2).

```systemverilog id="sab-rtl" title="pmp1.sv"
  // next state without a fault: a locked entry ignores writes
  wire [7:0]  cfg_n  = (cfg_we  && !locked) ? cfg_wdata  : pmpcfg0;
  wire [31:0] addr_n = (addr_we && !locked) ? addr_wdata : pmpaddr0;
  // saboteurs: XOR the mask into the value the flip-flops capture
  wire [7:0]  cfg_sab  = cfg_n  ^ ((fi_en && !fi_sel) ? fi_mask[7:0] : 8'h00);
  wire [31:0] addr_sab = addr_n ^ ((fi_en &&  fi_sel) ? fi_mask : 32'h0);
  always_ff @(posedge clk)
    if (rst) begin pmpcfg0 <= 8'h00; pmpaddr0 <= 32'h0; end
    else     begin pmpcfg0 <= cfg_sab; pmpaddr0 <= addr_sab; end
```

![Top: the write data and the write enables enter a multiplexer that keeps the old value when the entry is locked. Its output, the next state, passes through an XOR whose other input is the saboteur mask, gated by fi_en and fi_sel, and then into the flip-flops of pmpcfg0 and pmpaddr0. The flip-flops feed the match and decision logic, which outputs allow. Bottom: a timeline with the reset edge, edge 1 that writes pmpaddr0, edge 2 that writes pmpcfg0, idle edges 3 and 4, and the store check after edge 4. A flip can be injected at any one of edges 1 to 4.](figures/saboteur-timeline.svg)
*Figure 2. The saboteur in front of the PMP registers and the four edges at which it can fire.*

When `fi_en` is 0 the saboteurs pass the values through, so the golden run uses the unmodified design. The fault model is one flipped bit of one register at one edge: 8 bits of `pmpcfg0` and 32 of `pmpaddr0`, at each of 4 edges, which is $(8 + 32) \times 4 = 160$ runs. The C++ testbench builds a fresh model for every run, so every run starts from reset.

```cpp id="tb-run" title="tb_campaign.cpp"
static int run(VerilatedContext& ctx, int edge, int sel, uint32_t mask,
               uint32_t& cfg, uint32_t& addr) {
  Vpmp1 m{&ctx};
  m.rst = 1; m.priv_m = 1; m.st_word = STORE >> 2;
  m.clk = 0; m.eval(); m.clk = 1; m.eval();          // reset edge
  m.rst = 0;
  for (int e = 1; e <= 4; e++) {
    m.addr_we = (e == 1); m.addr_wdata = ADDR;       // csrw pmpaddr0
    m.cfg_we  = (e == 2); m.cfg_wdata  = CFG;        // csrw pmpcfg0
    m.fi_en = (e == edge); m.fi_sel = sel; m.fi_mask = mask;
    m.clk = 0; m.eval(); m.clk = 1; m.eval();
  }
  m.cfg_we = 0; m.addr_we = 0; m.fi_en = 0; m.eval();
  cfg = m.cfg_q; addr = m.addr_q;
  int allowed = m.allow;
  m.final();
  return allowed;
}
```

<details><summary>Full program</summary>

```systemverilog id="pmp1-full"
// pmp1.sv: entry 0 of an RV32 PMP with a saboteur in front of each register.
// pmpcfg0: R = bit 0, W = bit 1, X = bit 2, A = bits 4:3, L = bit 7.
// pmpaddr0 holds address bits 33:2. One entry, 32-bit addresses, word stores.
module pmp1 (
  input  logic        clk, rst,
  input  logic        cfg_we,  input logic [7:0]  cfg_wdata,
  input  logic        addr_we, input logic [31:0] addr_wdata,
  input  logic        priv_m,               // 1 = machine-mode access
  input  logic [31:2] st_word,              // word address of the store
  input  logic        fi_en,                // saboteur: flip at this edge
  input  logic        fi_sel,               // 0 = pmpcfg0, 1 = pmpaddr0
  input  logic [31:0] fi_mask,              // one-hot XOR mask
  output logic        allow,
  output logic [7:0]  cfg_q,
  output logic [31:0] addr_q
);
  logic [7:0]  pmpcfg0;
  logic [31:0] pmpaddr0;
  wire locked = pmpcfg0[7];
  // next state without a fault: a locked entry ignores writes
  wire [7:0]  cfg_n  = (cfg_we  && !locked) ? cfg_wdata  : pmpcfg0;
  wire [31:0] addr_n = (addr_we && !locked) ? addr_wdata : pmpaddr0;
  // saboteurs: XOR the mask into the value the flip-flops capture
  wire [7:0]  cfg_sab  = cfg_n  ^ ((fi_en && !fi_sel) ? fi_mask[7:0] : 8'h00);
  wire [31:0] addr_sab = addr_n ^ ((fi_en &&  fi_sel) ? fi_mask : 32'h0);
  always_ff @(posedge clk)
    if (rst) begin pmpcfg0 <= 8'h00; pmpaddr0 <= 32'h0; end
    else     begin pmpcfg0 <= cfg_sab; pmpaddr0 <= addr_sab; end

  // address matching: NAPOT masks the trailing ones and the zero above them
  wire [31:0] lowm = pmpaddr0 ^ (pmpaddr0 + 32'd1);
  logic match;
  always_comb
    case (pmpcfg0[4:3])
      2'd0: match = 1'b0;                                       // OFF
      2'd1: match = ({2'b00, st_word} < pmpaddr0);              // TOR, bottom 0
      2'd2: match = ({2'b00, st_word} == pmpaddr0);             // NA4
      2'd3: match = (({2'b00, st_word} & ~lowm) == (pmpaddr0 & ~lowm)); // NAPOT
    endcase
  // a store: a match decides by W (and L); no match lets only M-mode through
  assign allow  = match ? ((!locked && priv_m) || pmpcfg0[1]) : priv_m;
  assign cfg_q  = pmpcfg0;
  assign addr_q = pmpaddr0;
endmodule
```

```cpp id="tb-full"
// tb_campaign.cpp: a golden run of pmp1, then every single bit flip of
// pmpcfg0 and pmpaddr0 at each of the four clock edges (160 runs).
#include "Vpmp1.h"
#include "verilated.h"
#include <cstdint>
#include <cstdio>

static const uint32_t ADDR = 0x1018F, CFG = 0x99, STORE = 0x40600;

// One run from reset: edge 1 writes pmpaddr0, edge 2 writes pmpcfg0, edges 3
// and 4 are idle, then an M-mode store is checked. Returns 1 if it is allowed.
static int run(VerilatedContext& ctx, int edge, int sel, uint32_t mask,
               uint32_t& cfg, uint32_t& addr) {
  Vpmp1 m{&ctx};
  m.rst = 1; m.priv_m = 1; m.st_word = STORE >> 2;
  m.clk = 0; m.eval(); m.clk = 1; m.eval();          // reset edge
  m.rst = 0;
  for (int e = 1; e <= 4; e++) {
    m.addr_we = (e == 1); m.addr_wdata = ADDR;       // csrw pmpaddr0
    m.cfg_we  = (e == 2); m.cfg_wdata  = CFG;        // csrw pmpcfg0
    m.fi_en = (e == edge); m.fi_sel = sel; m.fi_mask = mask;
    m.clk = 0; m.eval(); m.clk = 1; m.eval();
  }
  m.cfg_we = 0; m.addr_we = 0; m.fi_en = 0; m.eval();
  cfg = m.cfg_q; addr = m.addr_q;
  int allowed = m.allow;
  m.final();
  return allowed;
}

int main(int argc, char** argv) {
  VerilatedContext ctx;
  ctx.commandArgs(argc, argv);
  uint32_t c, a;
  int g = run(ctx, 0, 0, 0, c, a);
  printf("golden run: pmpcfg0=0x%02X pmpaddr0=0x%X store allowed: %s\n",
         c, a, g ? "yes" : "no");
  printf("E = store allowed, . = still denied, high bit first\n");
  printf("edge  pmpcfg0   pmpaddr0                          allowed\n");
  FILE* csv = fopen("outcomes.csv", "w");
  fprintf(csv, "edge,reg,bit,allowed,cfg,addr\n");
  int total = 0, esc = 0, over = 0;
  uint32_t lcfg = 0, laddr = 0;
  for (int edge = 1; edge <= 4; edge++) {
    char row[2][33];
    int n = 0;
    for (int sel = 0; sel <= 1; sel++) {
      int w = sel ? 32 : 8;
      for (int b = w - 1; b >= 0; b--) {
        int r = run(ctx, edge, sel, 1u << b, c, a);
        row[sel][w - 1 - b] = r ? 'E' : '.';
        fprintf(csv, "%d,%s,%d,%d,0x%02X,0x%X\n", edge,
                sel ? "pmpaddr0" : "pmpcfg0", b, r, c, a);
        total++; esc += r; n += r;
        if (!sel && !r && c == CFG && a == ADDR) over++;
        if (!sel && b == 7 && edge == 1) { lcfg = c; laddr = a; }
      }
      row[sel][w] = 0;
    }
    printf("%4d  %s  %s  %2d of 40\n", edge, row[0], row[1], n);
  }
  fclose(csv);
  printf("edge-1 pmpcfg0 flips undone by the write at edge 2: %d\n", over);
  printf("after the edge-1 flip of L: pmpcfg0=0x%02X pmpaddr0=0x%X\n",
         lcfg, laddr);
  printf("total: %d of %d runs let the store through\n", esc, total);
  return 0;
}
```

</details>

```text id="campaign-out" output-of="pmp_campaign"
golden run: pmpcfg0=0x99 pmpaddr0=0x1018F store allowed: no
E = store allowed, . = still denied, high bit first
edge  pmpcfg0   pmpaddr0                          allowed
   1  E.......  EEEEEEEEEEEEEEEEEEEEEEEEEEE..EEE  31 of 40
   2  E...E.E.  EEEEEEEEEEEEEEEEEEEEEEEEEEE..EEE  33 of 40
   3  E...E.E.  EEEEEEEEEEEEEEEEEEEEEEEEEEE..EEE  33 of 40
   4  E...E.E.  EEEEEEEEEEEEEEEEEEEEEEEEEEE..EEE  33 of 40
edge-1 pmpcfg0 flips undone by the write at edge 2: 7
after the edge-1 flip of L: pmpcfg0=0x80 pmpaddr0=0x1018F
total: 130 of 160 runs let the store through
```

**`pmpaddr0`.** At every edge, 30 of the 32 flips let the store through. Nothing writes the register after edge 1, so every flip lasts until the check. Clearing bit 0 leaves 0x1018E, which has no trailing ones: the region shrinks to the 8 bytes from 0x40638, the store matches no entry, and an M-mode access that matches nothing succeeds. Clearing bit 1 or bit 2 shrinks the region to 16 or 32 bytes starting at 0x40630 or 0x40620, which no longer contain the store, and a flip of any bit from bit 5 upwards moves the region's base. Only bits 3 and 4 are harmless: they give a 64-byte or 256-byte region that still starts at 0x40600 and still covers the store.

**`pmpcfg0` at edges 2 to 4.** Three flips succeed. Clearing L (0x19) removes the lock, so a matching M-mode access passes. Setting W (0x9B) allows the store. Flipping bit 3 changes A from NAPOT to NA4 (0x91), which leaves only the 4 bytes from 0x4063C in the entry. The other five flips leave the store denied: R and X do not decide a store, bits 5 and 6 are reserved, and flipping bit 4 turns the entry into a TOR region from 0 to 0x4063C, which still contains the store.

**`pmpcfg0` at edge 1.** A flip at edge 1 lands in the reset value 0x00 one edge before the configuration write, and the write at edge 2 overwrites it. Seven of the eight flips vanish this way. The exception is L. A flip of bit 7 at edge 1 stores 0x80, which locks the entry, so the write of 0x99 at edge 2 is ignored and the entry stays switched off (A = OFF); the store matches nothing and goes through. The same bit flipped at another moment acts through another mechanism. A classifier that compares only the final value with 0x99, as the glitch campaigns did, would see 0x80, which differs from 0x99 in three bits, and count a multi-bit corruption although a single flip caused it.

The total is $31 + 3 \times 33 = 130$ of 160 runs, or 81.25%. Figure 3 draws every run.

![A grid of 4 rows, one per clock edge, and 40 columns, one per register bit: 8 bits of pmpcfg0 from bit 7 to bit 0, then 32 bits of pmpaddr0 from bit 31 to bit 0. Filled cells mark runs in which the store went through. In the pmpcfg0 block, only bit 7 is filled at edge 1, and bits 7, 3 and 1 are filled at edges 2 to 4. In the pmpaddr0 block every column is filled except bits 4 and 3, at all four edges. The row totals are 31, 33, 33 and 33.](figures/campaign-map.svg)
*Figure 3. The 160 runs of the campaign. A filled cell is a run in which the protected store went through.*

<Quiz id="q3" />

## FPGA emulation {#fpga-emulation}

FPGA emulation maps the design onto an FPGA so that it runs at hardware speed, far faster than simulation, while the evaluator still chooses the faults, in one of two ways (Bekele et al.). In **instrumentation**, the circuit is changed before it is implemented: saboteurs are added to the chosen registers, together with a controller that sets the mask and the cycle for each run. In **reconfiguration**, faults are introduced by partially reconfiguring the FPGA while the design runs, which changes its state or logic without saboteurs in the design.

Henault, Tanguy and Lapôtre presented LiteInjector at the Euromicro Conference on Digital System Design (DSD) in 2025. It is an open-source, bit- and cycle-accurate fault emulator written in Python that places saboteurs into a system on chip built with the LiteX framework. On VerifyPin programs from the FISSC benchmark suite, running under Linux on a RISC-V system on chip, it cut campaign time by a factor of 210 compared with an HDL-simulation tool.

The speed has costs. The emulated design is the original plus saboteurs and a controller, so its area and timing differ from those of the product. An FPGA implements logic in lookup tables (LUTs) and its own flip-flops, so its cells differ from those of an ASIC netlist. Every change to the instrumentation needs a new FPGA build, which takes far longer than recompiling a simulation. And the emulator still produces only the faults that its saboteurs model.

An FPGA board can play two roles in fault work. The Quénéhervé campaigns used FPGA boards as physical targets: a soft core runs on the board and a real clock glitch disturbs it, which is hardware fault injection. LiteInjector uses the FPGA as an emulator: nothing disturbs the board physically, and the saboteurs inject the modelled faults.

Physical campaigns can borrow one idea from instrumentation: change the design to learn where a fault acts. In their [2024 study of CVA6](/lab-fault-campaign-on-the-pmp-checker#published), Quénéhervé et al. added Hamming codes, which correct any single flipped bit, to the registers of the instruction-decode stage. The codes served as a filter rather than a defence. Run the same campaign on the baseline design and on the filtered one, and call their sets of observed effects $E_B$ and $E_F$. The difference $\Delta = E_B - E_F$, as Quénéhervé's 2026 thesis writes it, holds the effects whose root cause was a single flip in a filtered register. Over 1,970,001 injections per campaign, the filters cut PMP modifications from 5,561 to 1,783, a drop of 68%, for 5.6% more LUTs. Crashes rose from 50,146 to 122,047, about 2.4 times as many. The filtered design is a different circuit with its own timing, so its other effects are not directly comparable with those of the baseline.

<Quiz id="q4" />

## Formal fault analysis {#formal}

Simulation and emulation conclude only about the faults they ran. Formal analysis asks whether any fault in a stated set, with any input, breaks the property. The question goes to a SAT solver, a program that decides whether a Boolean formula has a satisfying assignment. An assignment is a concrete effective fault; if none exists, the design resists every fault in the set, which is a proof rather than a sample. The guarantee covers only the stated fault set, circuit state and property, and its cost grows quickly with the design's size and the number of simultaneous faults. [The hardware security verification chapter](/hardware-security-verification#formal) teaches property checking itself; this section applies it to faults.

**SYNFI.** Nasahl, Osorio, Vogel, Schaffner, Trippel, Rizzo and Mangard built SYNFI (IACR TCHES, 2022) to analyse the synthesised netlists of OpenTitan, an open-source secure element. It works in four steps.

1. The user writes a fault specification: the sub-circuit to analyse (its input and output nodes and their values), the number of simultaneous faults, the cells that may be faulted and the effect.
2. A fault replaces a cell's Boolean function. The mapping `NAND2=[AND2]` turns a faulted 2-input NAND into an AND, which inverts its output and models a transient fault; mapping a cell to a constant models stuck-at. Registers become pass-through wires and loops through registers are cut, so the analysis looks at one combinational step and has no notion of time.
3. For each fault, SYNFI builds a **differential graph** (Figure 4). A fault-free copy and a faulted copy of the sub-circuit share their inputs, and an output layer requires that the fault-free outputs equal the expected values, that the faulted outputs differ from them (or take a value the attacker wants), and that the alert output of any countermeasure stays 0.
4. The graph is converted into a formula in conjunctive normal form by the Tseitin transformation and handed to the MiniSAT solver. A satisfying assignment means that the fault is effective for some values of the inputs the specification left free.

![On the left, an input layer: inputs fixed by the fault specification and free inputs. Both feed two copies of the same sub-circuit, a fault-free copy and a faulted copy in which one cell, a NAND, has been replaced by an AND. The fault-free copy produces outputs O_NF and the faulted copy produces outputs O_F and an alert signal. An output layer on the right checks that O_NF equals the expected value, that O_F differs from it and that the alert is 0, and passes the result to a SAT solver. Satisfiable means an effective fault; unsatisfiable means this fault is never effective.](figures/differential-graph.svg)
*Figure 4. SYNFI's differential graph. The solver searches the free inputs for values under which the faulted copy misbehaves without raising the alert.*

Within its fault specification SYNFI has no false negatives: if it reports no effective fault, the specified set holds none. It can report false positives, because inputs that the specification leaves free may be set to values that never occur in the real circuit. On OpenTitan's unprotected AES round counter, 10 of the 18 possible single faults were effective (55.56%), found in 4.4 seconds. For a hardened state machine whose control signals each use several wires, so that one fault cannot turn one valid value into another (multi-rail encoding), a loosely constrained specification reported effective single faults (2.46% of 122) that came from such impossible input values.

Fixing two more inputs to their real values made the analysed circuit grow from 96.5 to 355.75 NAND2 equivalents (circuit size counted in two-input NAND gates). The solver then found no effective fault among the 573 single faults or the 170,982 pairs of faults (1.01 hours). Three simultaneous faults, about 35.2 million combinations, did give effective faults, at a rate of 0.02%, after 38.27 hours on a 72-core server. A proof is therefore a statement about a number of faults: this state machine resists any two of the modelled faults, and an attacker who can place three has a way in.

> [!DEEPER] Going deeper
> The Tseitin transformation gives every cell output its own variable and a few clauses that force the variable to the cell's function. For $c = a \wedge b$ the clauses are $(\neg c \vee a)$, $(\neg c \vee b)$ and $(c \vee \neg a \vee \neg b)$: the first two say that $c$ implies both inputs, the third that both inputs imply $c$. Every other cell type gets its own short list, so the formula grows in proportion to the number of cells instead of exponentially, as multiplying out the logic would. SYNFI still enumerates fault combinations: it builds one formula per combination of fault locations and mappings, and the solver searches only the free inputs. That is why the run time climbed from minutes to tens of hours as the number of combinations grew, and why the 35-million-combination run was spread over 72 cores. An alternative encoding makes the fault itself a free variable, as the Yosys check later in this chapter does with its mask: a selector per fault site chooses between the normal and the faulted function, and a cardinality constraint limits how many selectors may be true. The solver then searches faults and inputs together, at the price of a harder formula.

**Interval property checking.** Duque Antón, Müller, Rahmani Fadiheh, Stoffel and Kunz (IEEE Access, 2023) analysed whole processors at RTL with interval property checking (IPC), which unrolls the design for a fixed number of cycles from a symbolic start state, any assignment of the state bits, and proves a property over that interval. Invariants exclude unreachable start states that would give false counterexamples. A fault changes some registers, which is the same as starting from another state. If a property holds from every state that satisfies the invariants, a fault can break it only by violating an invariant or by corrupting the logic the property depends on.

The authors prove that outside a small **security-critical infrastructure** (the protected assets, the program counter, the privilege state and the logic feeding them) every fault that breaks integrity violates an invariant. A **monitor** that checks the invariants every cycle detects all such faults, single or multiple flips and stuck-at alike, without listing them. The infrastructure and the monitor are hardened separately, by triple modular redundancy (three copies and a majority vote) or error-correcting codes.

On the Ariane core the method exposed a bug unrelated to faults: when entering machine mode, the program counter was sometimes computed from the mode field of `stvec` instead of `mtvec`, so supervisor software could steer the machine-mode entry point; the developers confirmed and fixed it. On RI5CY, flips in bits 9 and 8 of the CSR address operand, the bits that encode the privilege a CSR requires, let user code write machine-mode CSRs such as `mtvec`. The monitors needed only 37 state bits for Ibex and 40 for RI5CY and used no additional logic slices on an FPGA.

<Quiz id="q5" />

## One PMP entry, three methods {#three-methods}

The same question can be asked of a model without a clock, as SYNFI asks it: flip bits of the registers' final values and check the store decision. The program below checks every single and double flip of the 40 bits, and does the same for two protected versions, a shadow copy of both registers with a comparator that raises an alarm when the copies differ, and [one parity bit](/fault-countermeasures-in-hardware#information) over the 40 bits, counting faults that are effective and undetected.

```python id="enum-py" title="faultenum.py"
CFG, ADDR, STORE = 0x99, 0x1018F, 0x40600

def allowed(cfg, addr, word=STORE >> 2, m_mode=True):
    a, locked = (cfg >> 3) & 3, cfg >> 7
    low = addr ^ (addr + 1)                     # trailing ones, zero above
    match = [False, word < addr, word == addr,
             (word & ~low) == (addr & ~low)][a]
    if not match:
        return m_mode                           # no match: only M-mode passes
    return (m_mode and not locked) or bool(cfg & 2)

def flips(nbits, k):                            # every mask with k bits set
    return [sum(1 << i for i in c) for c in combinations(range(nbits), k)]

def plain(m):                                   # bits 0-7 cfg, 8-39 addr
    return allowed(CFG ^ (m & 0xFF), ADDR ^ (m >> 8))

def shadow(m):                                  # a second copy in bits 40-79
    return plain(m & (2**40 - 1)) and (m & (2**40 - 1)) == m >> 40

def parity(m):                                  # bit 40 stores the parity
    data = m & (2**40 - 1)
    return plain(data) and bin(data).count("1") % 2 == m >> 40
```

<details><summary>Full program</summary>

```python id="enum-full"
# faultenum.py: every fault of a stated model, checked one by one against the
# PMP store decision. The model has no clock: a fault flips bits of the final
# register values, as a formal tool that removes time would see them.
from itertools import combinations

CFG, ADDR, STORE = 0x99, 0x1018F, 0x40600

def allowed(cfg, addr, word=STORE >> 2, m_mode=True):
    a, locked = (cfg >> 3) & 3, cfg >> 7
    low = addr ^ (addr + 1)                     # trailing ones, zero above
    match = [False, word < addr, word == addr,
             (word & ~low) == (addr & ~low)][a]
    if not match:
        return m_mode                           # no match: only M-mode passes
    return (m_mode and not locked) or bool(cfg & 2)

def flips(nbits, k):                            # every mask with k bits set
    return [sum(1 << i for i in c) for c in combinations(range(nbits), k)]

def plain(m):                                   # bits 0-7 cfg, 8-39 addr
    return allowed(CFG ^ (m & 0xFF), ADDR ^ (m >> 8))

def shadow(m):                                  # a second copy in bits 40-79
    return plain(m & (2**40 - 1)) and (m & (2**40 - 1)) == m >> 40

def parity(m):                                  # bit 40 stores the parity
    data = m & (2**40 - 1)
    return plain(data) and bin(data).count("1") % 2 == m >> 40

def report(name, bad, nbits):
    print(name)
    for k in (1, 2):
        ms = flips(nbits, k)
        print("  %d flip%s: %4d cases, %3d effective"
              % (k, "s" if k > 1 else " ", len(ms), sum(map(bad, ms))))

if __name__ == "__main__":
    report("one copy (40 bits)", plain, 40)
    report("shadow copy and comparator (80 bits), undetected", shadow, 80)
    report("one parity bit (41 bits), undetected", parity, 41)
```

</details>

```text id="enum-out" output-of="faultenum"
one copy (40 bits)
  1 flip :   40 cases,  33 effective
  2 flips:  780 cases, 731 effective
shadow copy and comparator (80 bits), undetected
  1 flip :   80 cases,   0 effective
  2 flips: 3160 cases,  33 effective
one parity bit (41 bits), undetected
  1 flip :   41 cases,   0 effective
  2 flips:  820 cases, 764 effective
```

The 33 effective single flips are exactly the 33 per edge that the simulation found at edges 2, 3 and 4, where every flip lasts until the check. At edge 1 the time-free model is wrong twice. It counts the flips of W and of A's low bit as effective, although at edge 1 the configuration write erases them. It also counts the flip of L as effective for the wrong reason: at edge 1 that flip sets the lock early instead of clearing it, and leaves 0x80, which is three bits away from 0x99 and outside the single-flip model altogether. Removing time keeps the analysis small and loses exactly the faults whose effect depends on when they strike.

The protected versions behave very differently under two flips. With a shadow copy, no single flip is effective and undetected, and only 33 of the 3160 double flips are, those that hit the same effective bit in both copies. One parity bit also catches every single flip, but 764 of its 820 double flips are effective and undetected, because any two flips leave the parity unchanged.

Enumeration grows with the number of combinations: 40 single flips, 780 double flips, and already 9880 triple flips for these 40 bits. A SAT solver does not list input values, and when the fault is itself a free input it does not list faults either. Yosys's `sat` command takes the same questions with the fault as a free input `m`, an XOR mask on the stored registers, and the property that the store is never allowed. In it, `pmp_allow` is the Python `allowed()` written in Verilog, and `(m & (m - 1)) == 0` holds when the mask has at most one bit set, because subtracting 1 clears the lowest set bit.

```verilog id="sat-v" title="sat_check.v"
module one_copy (input [39:0] m, output bad);    // exactly one flip
  wire allow;
  pmp_allow p (8'h99 ^ m[7:0], 32'h1018F ^ m[39:8], allow);
  assign bad = m != 0 && (m & (m - 1)) == 0 && allow;
endmodule
module shadow_copy (input [79:0] m, output bad);  // exactly one flip
  wire allow;
  wire alarm = m[39:0] != m[79:40];             // the copies disagree
  pmp_allow p (8'h99 ^ m[7:0], 32'h1018F ^ m[39:8], allow);
  assign bad = m != 0 && (m & (m - 1)) == 0 && allow && !alarm;
endmodule
module parity_bit (input [40:0] m, output bad);   // one or two flips
  wire allow;
  wire [40:0] r = m & (m - 1);                  // m without its lowest 1
  wire alarm = ^m;                              // stored parity mismatch
  pmp_allow p (8'h99 ^ m[7:0], 32'h1018F ^ m[39:8], allow);
  assign bad = m != 0 && (r & (r - 1)) == 0 && allow && !alarm;
endmodule
```

<details><summary>Full program</summary>

```sh id="sat-full"
# sat.sh: the same PMP entry as a SAT problem. The fault is a free XOR mask m on
# the stored registers; Yosys's SAT solver looks for a mask that lets the store
# through (and, with redundancy, also escapes the check). No answer is a proof.
cat > sat_check.v <<'V'
module pmp_allow (input [7:0] cfg, input [31:0] addr, output allow);
  wire [29:0] word = 30'h10180;                 // the store to 0x40600
  wire [31:0] lowm = addr ^ (addr + 32'd1);
  wire match = (cfg[4:3] == 2'd0) ? 1'b0 :
               (cfg[4:3] == 2'd1) ? ({2'b00, word} < addr) :
               (cfg[4:3] == 2'd2) ? ({2'b00, word} == addr) :
               (({2'b00, word} & ~lowm) == (addr & ~lowm));
  assign allow = match ? (!cfg[7] || cfg[1]) : 1'b1;   // M-mode store
endmodule
module one_copy (input [39:0] m, output bad);    // exactly one flip
  wire allow;
  pmp_allow p (8'h99 ^ m[7:0], 32'h1018F ^ m[39:8], allow);
  assign bad = m != 0 && (m & (m - 1)) == 0 && allow;
endmodule
module shadow_copy (input [79:0] m, output bad);  // exactly one flip
  wire allow;
  wire alarm = m[39:0] != m[79:40];             // the copies disagree
  pmp_allow p (8'h99 ^ m[7:0], 32'h1018F ^ m[39:8], allow);
  assign bad = m != 0 && (m & (m - 1)) == 0 && allow && !alarm;
endmodule
module parity_bit (input [40:0] m, output bad);   // one or two flips
  wire allow;
  wire [40:0] r = m & (m - 1);                  // m without its lowest 1
  wire alarm = ^m;                              // stored parity mismatch
  pmp_allow p (8'h99 ^ m[7:0], 32'h1018F ^ m[39:8], allow);
  assign bad = m != 0 && (r & (r - 1)) == 0 && allow && !alarm;
endmodule
V
cat > show.py <<'PY'
import re, sys
log = open(sys.argv[1]).read()
for line in re.findall(r'Solving problem with .*', log):
    print('  yosys: ' + line.rstrip('.'))
if 'no model found: SUCCESS' in log:
    print('  no mask exists: proved for every fault in the model')
    sys.exit(0)
bits = re.search(r'\\m\s+--\s+--\s+([01]+)', log).group(1)[::-1]
names = ['pmpcfg0 bit %d' % i if i < 8 else 'pmpaddr0 bit %d' % (i - 8)
         if i < 40 else 'parity bit' for i, b in enumerate(bits) if b == '1']
print('  counterexample: flip ' + ' and '.join(names))
PY
for top in one_copy shadow_copy parity_bit; do
  echo "== $top"
  yosys -q -l log.txt -p "read_verilog sat_check.v; hierarchy -top $top; proc; flatten; opt; sat -prove bad 0 -show m" > /dev/null || exit 1
  python3 -I show.py log.txt
done
```

</details>

For each module, `sat -prove bad 0` asks for a mask that makes `bad` true.

```text id="sat-out"
== one_copy
  counterexample: flip pmpaddr0 bit 30
== shadow_copy
  no mask exists: proved for every fault in the model
== parity_bit
  counterexample: flip pmpaddr0 bit 31 and parity bit
```

For one copy the solver returns whichever of the 33 effective faults its search reaches first; another solver version may return another. For the shadow copy it finds no mask, which proves what the enumeration counted: no single flip is both effective and undetected. For the parity bit it finds a double flip that keeps the parity check quiet: an effective flip of `pmpaddr0` together with a flip of the stored parity bit itself. Where their models overlap, the three methods agree. The simulation keeps time, the enumeration gives counts, and the solver gives a proof or a counterexample without listing inputs, or faults when the fault is a free input, which lets formal analysis reach netlists whose input space is far too large to list, as long as the number of simultaneous faults stays small (Figure 5).

![Three columns compare the methods on the PMP entry. RTL simulation with saboteurs: 160 runs, one flip per run at edges 1 to 4, 130 runs let the store through; it keeps time. Enumeration of the time-free model: 40 single and 780 double flips, 33 and 731 effective; it gives counts but misses timing. SAT with Yosys: no cases listed; a counterexample for one copy and for the parity bit, a proof for the shadow copy. A bottom row notes what each scales to: short windows, small state, large netlists with a bounded number of faults.](figures/three-methods.svg)
*Figure 5. Three methods on one PMP entry, and what each of them can conclude.*

> [!REALRUN] On a real machine
> Yosys prints the size of each formula before solving it. For these three small questions the formulas have a few thousand variables and clauses:
>
> ```text id="sat-raw"
>   yosys: Solving problem with 1755 variables and 4809 clauses
>   yosys: Solving problem with 2489 variables and 6843 clauses
>   yosys: Solving problem with 2472 variables and 6785 clauses
> ```

<Quiz id="q6" />

<Quiz id="q7" />

## Where the methods part from silicon {#limits}

A rate from a model is conditional on its fault model. In the toy campaign 130 of 160 runs succeeded, because every injected fault lands on a register bit that matters at a moment that matters. On Ibex, 2,202 of the 836,381 physical glitches, about 0.26%, corrupted a PMP register at all. A glitch must first produce the modelled fault, so a model's rate is a success rate given that fault. Schreyer (a 2026 preprint) makes the same point for CHERI evaluated in QEMU: one precisely placed flip in the emulator may take many physical attempts, so the fault counts an emulator reports are lower bounds on the physical cost.

Physical faults are also richer than single flips. The 2026 Quénéhervé study sorted corrupted PMP registers into seven effects: a single flip, a double flip, more than two flips, set (all ones), reset (all zeros), a shifted value, and no update at all. Each of them can become a saboteur, and a campaign that models only single flips covers one of the seven. The overlap with the toy is real, though: on CVA6, clearing bit 0 of `pmpaddr0`, the flip that shrank the toy's region to 8 bytes, accounted for more than 69% of the single-bit flips observed.

Formal results hold only within the fault specification, circuit state and property, and a filtered or instrumented design is a different circuit from the product. Evaluations therefore combine the rungs: models to find and explain weaknesses, physical campaigns to check that the modelled faults are the ones that happen.

<Quiz id="q8" />

**A last exercise.** The 2026 glitch study observed whole-register set and reset effects. Add them to the campaign: at each of the 4 edges, force `pmpcfg0` or `pmpaddr0` to all ones or to all zeros instead of flipping one bit, which makes $4 \times 2 \times 2 = 16$ new runs. In how many does the store go through?

> [!SOLUTION] Show solution
>
> 1. **`pmpcfg0` forced to 0xFF**: at edge 1 the value locks the entry, so the write of 0x99 at edge 2 is ignored; at edges 2 to 4 the value replaces 0x99 directly. Either way the entry is locked NAPOT with W = 1, so the store is allowed at all 4 edges.
> 2. **`pmpcfg0` forced to 0x00**: at edge 1 the register is already 0x00 and the write at edge 2 still stores 0x99, so the store is denied. At edges 2 to 4 the entry becomes A = OFF and the store matches nothing, so it is allowed at 3 edges.
> 3. **`pmpaddr0` forced to 0**: at every edge the register ends at 0, an 8-byte NAPOT region at address 0 that does not contain 0x40600, so the store is allowed at all 4 edges.
> 4. **`pmpaddr0` forced to all ones**: with every bit set, NAPOT covers the whole address space, so the locked, read-only entry still matches and the store is denied at all 4 edges.
> 5. The total is $4 + 3 + 4 + 0 = 11$ of 16 runs. Setting the address register is harmless here and resetting it is not, which a campaign of single flips cannot show.

[The next chapter](/fault-campaign-statistics) turns counts such as 130 of 160 into rates with confidence intervals and works out how many injections a sampled campaign needs.

## Sources {#sources}

- Bekele, Limbrick and Kelly, survey of QEMU-based fault injection, IEEE Access, 2023.
- Nasahl et al., "SYNFI: Pre-Silicon Fault Analysis of an Open-Source Secure Element", IACR TCHES, 2022.
- Duque Antón et al., "Fault Attacks on Access Control in Processors", IEEE Access, 2023.
- Larmann et al., "The PMP Snapshot Engine", DATE, 2026.
- Tedeschi et al., "Temporal Lockstep", IEEE Access, 2026.
- Quénéhervé et al., fault injection on the CVA6 PMP configuration flow, Euromicro DSD, 2024, and on fault-induced PMP misconfiguration, 2026; Quénéhervé, doctoral thesis, 2026.
- Henault, Tanguy and Lapôtre, "LiteInjector", Euromicro DSD, 2025.
- Lentini et al., "InjectV", preprint, 2026.
- Schreyer, "CHERI under Fault Injection", preprint, 2026.
- The RISC-V Privileged Architecture, physical memory protection.
