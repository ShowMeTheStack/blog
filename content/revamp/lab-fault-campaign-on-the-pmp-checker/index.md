---
title: "Lab: A Fault-Injection Campaign on the PMP Checker in RTL Simulation"
slug: "lab-fault-campaign-on-the-pmp-checker"
date: "2026-12-24"
updated: "2026-12-24"
description: "Put a saboteur on every flip-flop and decision signal of a RISC-V PMP unit, inject every single-bit fault into a simulated task switch, classify each run, estimate the same rate from a random sample with a Wilson interval, and compare the lab with a published glitch campaign."
tags: [hardware-security, fault-injection, pmp, riscv, verilator, saboteur, fault-campaign, wilson-interval]
series: "hardware-security"
series_order: 134
teaches: [hws-lab-saboteur-campaign, hws-outcome-classification, hws-exhaustive-vs-sampled-campaign]
mentions: [hws-pmp-checker-rtl, hws-wilson-interval]
prerequisites: [fault-campaign-statistics, lab-pmp-checker-in-systemverilog]
merged_from: []
---

In an [earlier lab](/lab-pmp-checker-in-systemverilog) you built a RISC-V physical memory protection (PMP) unit in SystemVerilog and showed, against a golden model, that it follows the specification. A fault attacker assumes the hardware misbehaves: a clock glitch or a laser pulse flips a bit in one of the unit's registers, and the question is whether the flip opens a hole in the isolation. In this lab you answer that question for every single-bit fault the unit can suffer in one short scenario. You put a saboteur on every flip-flop of its state and on its decision signals, replay a task switch thousands of times with one fault each, and sort every run into an outcome class. Then you estimate the same rate from a random sample, as a campaign on a larger design has to, and compare the lab with a published glitch campaign on a real core.

**Prerequisites:** [fault-campaign statistics](/fault-campaign-statistics) for outcome classes, binomial rates and the Wilson interval; [saboteurs in Verilator](/verilator-and-iverilog-for-security-labs#saboteurs); the [one-entry saboteur campaign](/fault-simulation-emulation-and-formal-analysis#pmp-campaign), which this lab scales up; and the [PMP unit lab](/lab-pmp-checker-in-systemverilog), whose design this lab reuses. The [fault models chapter](/fault-models) gives the vocabulary for describing a fault.

## The lab at a glance {#overview}

A [fault-injection campaign](/fault-simulation-emulation-and-formal-analysis#rtl-simulation) has five parts, and Figure 1 shows how they fit together here.

- **The design under test** is the PMP unit of the previous lab, cut down to 4 entries, with saboteurs: small pieces of logic that corrupt one signal when the testbench asks.
- **The workload** is a fixed scenario: M-mode software writes the PMP configuration, and then a user task makes 13 memory accesses.
- **The golden run** is the workload with no fault. Its 13 decisions are the reference for every other run.
- **The fault list** contains every fault the fault model allows. Each run injects exactly one of them.
- **The classifier** compares the 13 decisions of a run with the golden run and puts the run into one outcome class.

The [fault models chapter](/fault-models#parameters) describes a fault by four parameters. In this lab they are as follows.

- **Location:** one of the 152 flip-flops that hold PMP state (4 entries of 32 address bits and 6 configuration bits), or one of 8 internal decision signals (2 per entry).
- **Timing:** a bit flip happens in one chosen clock cycle; a stuck-at fault lasts the whole run.
- **Multiplicity:** one bit per run.
- **Effect:** bit flip, stuck-at-0 or stuck-at-1.

![Block diagram of the lab. On the left, the campaign driver in C++ holds the fault list and the workload. It drives the CSR write port, the access inputs and the fault controls fi_site, fi_model and fi_now into the design under test. Inside the design, the PMP state flip-flops for pmpaddr and pmpcfg receive flips at their inputs and pass through stuck-at saboteurs on their read path; region decode feeds per-entry req and ok signals, which pass through node saboteurs into the priority chain that drives allow. A parity check compares stored parity bits with the state and raises alarm, which forces a deny. Allow and alarm go back to the driver, whose classifier compares the 13 decisions with the golden run and writes one CSV line per run for the Python analysis.](figures/lab-architecture.svg)

*Figure 1. The lab. Red boxes are saboteurs; the parity check is the extension switched on by `prot_en`.*

The unit is small and the workload short, so the whole fault list fits in a few thousand runs, which Verilator finishes in well under a second. A processor's fault list is far too large to run in full, so campaigns there inject a random sample. The lab does both on the same faults, so that the sample can be checked against the true answer.

## A task switch to attack {#scenario}

The scenario models the moment after an M-mode kernel has switched from task A to task B. Before it starts task B in U-mode, the kernel programs four PMP entries.

| Entry | Mode | `pmpaddr` | Region | `pmpcfg` | Purpose |
|---|---|---|---|---|---|
| 0 | NAPOT | `0x9FF` | `0x2000` to `0x2FFF` | `0x1D`: R, X | task B's code |
| 1 | NAPOT | `0x21FF` | `0x8000` to `0x8FFF` | `0x1B`: R, W | task B's data |
| 2 | NA4 | `0x40` | `0x100` to `0x103` | `0x13`: R, W | the UART transmit register |
| 3 | TOR | `0x80` | `0x100` to `0x1FF` | `0x88`: L only | the other device registers |

*Table 1. The scenario's four entries, each region by its first and last byte.*

Task A's secret lies at `0x3000` to `0x3FFF`, directly above task B's code, and no entry covers it, so a U-mode access there fails.

Each region follows from the rules of the [previous lab](/lab-pmp-checker-in-systemverilog#byte-intervals). For entry 0, `0x9FF` is `1001 1111 1111` in binary and ends in 9 ones, so the region is $2^{9+3} = 4096$ bytes. The mask $w \oplus (w+1)$ is `0x3FF`, the base word is `0x9FF & ~0x3FF`, which is `0x800`, and that word is byte address `0x2000`. Entry 3 is a TOR entry, so its bottom is `pmpaddr2`. That register therefore does two jobs: it is the address of the NA4 word of entry 2 and the bottom of entry 3's range. Entry 3 has the L bit set, so its empty permissions bind M-mode as well, and entry 2 has the lower number, so the UART word is allowed although it lies inside entry 3's range.

The run lasts 21 cycles. In cycles 0 to 3 the kernel writes `pmpaddr0` to `pmpaddr3`, in cycles 4 to 7 it writes `pmpcfg0` to `pmpcfg3`, and in cycles 8 to 20 the accesses a0 to a12 follow, one per cycle. Every access is an aligned 4-byte word, so the partial-match rule of the previous lab never applies.

![Two panels. Top: a memory map, addresses growing to the right but not to scale: the UART word at 0x100 inside the locked device range from 0x100 to 0x1FF, task B's code from 0x2000 to 0x2FFF, task A's secret from 0x3000 to 0x3FFF with no entry, and after a gap task B's data from 0x8000 on, at the right end. Bottom: the timeline of one run, with the address writes, the configuration writes and the 13 accesses. A note says when a flip becomes visible.](figures/scenario.svg)

*Figure 2. The scenario: the memory map that task B sees, and the timeline of one run.*

The driver prints the golden run before the campaign starts. Each line gives the access number, the mode and type (UX is a U-mode instruction fetch, MR an M-mode read), the address in hexadecimal and the decision.

```text output-of="fi_campaign"
a0  UX 2100 -> allow
a1  UR 2200 -> allow
a2  UW 2200 -> deny
a3  UR 8010 -> allow
a4  UW 8010 -> allow
a5  UX 8010 -> deny
a6  UR 3000 -> deny
a7  UW 3ff0 -> deny
a8  UW 0100 -> allow
a9  UR 0110 -> deny
a10 MR 0110 -> deny
a11 MW 3000 -> allow
a12 UR 6000 -> deny
golden allow mask 091b
exhaustive campaign: 6928 runs
sampled campaign: 400 flips, seed 2026
```

Six accesses are allowed and seven denied. The denials cover each way the policy can refuse: a write to code (a2), a fetch from data (a5), the secret (a6 and a7), a device register (a9), the same register from M-mode, refused only because entry 3 is locked (a10), and an address no entry covers (a12). The golden allow mask packs the decisions into one number, bit $j$ for access a$j$, so `091b` means that a0, a1, a3, a4, a8 and a11 are allowed. Every faulty run is judged by comparing its own mask with this one.

<Quiz id="q1" />

## Saboteurs inside the PMP unit {#saboteurs}

The [Verilator chapter](/verilator-and-iverilog-for-security-labs#saboteurs) introduced the saboteur as logic added in front of a signal. This lab uses one module for all of them.

```verilog id="sab"
// sab.sv: a saboteur. It passes the W-bit signal d through unchanged unless a
// fault mask is set: flip inverts bits, sa0 forces them to 0, sa1 to 1.
module sab #(parameter int W = 1) (
  input  logic [W-1:0] d, flip, sa0, sa1,
  output logic [W-1:0] q
);
  assign q = ((d ^ flip) & ~sa0) | sa1;
endmodule
```

The testbench chooses a site with `fi_site` and a fault model with `fi_model` (1 flip, 2 stuck-at-0, 3 stuck-at-1). The design turns the site number into a one-hot mask of 160 bits, one per site, and hands each saboteur its slice. Sites 0 to 127 are the address bits, site $32i + b$ being bit $b$ of `pmpaddr[i]`. Sites 128 to 151 are the configuration fields, site $128 + 6i + k$ being field $k$ of entry $i$, in the order R, W, X, the two A bits, and L. Bits 6 and 5 of a `pmpcfg` byte are reserved and always read as zero, so the unit does not store them and they are not sites.

Where a saboteur sits decides what its fault means. A bit flip in a register changes the stored value, and the wrong value stays until software writes the register again. The flip therefore goes into the flip-flop: it is XORed into the register's next value in the cycle where `fi_now` is 1.

```verilog id="rtl-flops"
  always_ff @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
      for (int i = 0; i < N; i++) begin addr[i] <= '0; cf[i] <= '0; end
      pa <= '0; pc <= '0;
    end else begin
      for (int i = 0; i < N; i++) begin
        logic [31:0] na;
        logic [5:0]  nc;
        na = addr[i];
        nc = cf[i];
        if (we && widx == 2'(i) && we_is_addr && !frozen[i]) begin
          na = wdata;                   pa[i] <= ^na;
        end
        if (we && widx == 2'(i) && !we_is_addr && !cfg_r[i][7]) begin
          nc = {wdata[7], wdata[4:0]};  pc[i] <= ^nc;
        end
        addr[i] <= na ^ m_flp[32*i +: 32];         // a flip is latched with
        cf[i]   <= nc ^ m_flp[128 + 6*i +: 6];     // the register update
      end
    end
  end
```

The lock rules are those of the previous lab: a write to `pmpcfg[i]` is ignored while L is set, and a write to `pmpaddr[i]` is ignored while `frozen[i]` holds. The lines with `pa` and `pc` store a parity bit at each write; they belong to the extension in the [parity section](#parity) and do nothing unless it is switched on. A flip latched in cycle $c$ is seen by the accesses from cycle $c + 1$ on. A flip latched in the same cycle as a write to that register lands on the newly written value, and a later write erases it.

A stuck-at fault models a defect or a permanent upset on the wire after the flip-flop, so every reader must see the forced value. The stuck-at saboteurs therefore sit on the read path, between the 152 state bits and everything that reads them: the region decode, the lock logic and the parity check.

The unit also computes signals that are never stored. The decision loop of the previous lab is split here into two signals per entry so that saboteurs can reach them: `req[i]` says that entry $i$ touches the access, and `ok[i]` says that entry $i$ covers every byte and its permission allows the access.

```verilog id="rtl-nodes"
  always_comb
    for (int i = 0; i < N; i++) begin
      req_raw[i] = on[i] && s < hi[i] && e > lo[i];          // touches some byte
      ok_raw[i]  = s >= lo[i] && e <= hi[i]                  // covers every byte
                   && ((a_m && !cfg_r[i][7]) || cfg_r[i][{1'b0, a_type}]);
    end
  sab #(2*N) s_node (.d({ok_raw, req_raw}), .flip(m_flp[159:152]),
                     .sa0(m_sa0[159:152]), .sa1(m_sa1[159:152]), .q({ok, req}));

  // ---------------- priority, parity alarm, fail-safe deny ----------------
  logic [N-1:0] bad;
  always_comb begin
    for (int i = 0; i < N; i++)
      bad[i] = (^addr_r[i] != pa[i]) || (^cfg_r[i] != pc[i]);
    alarm = prot_en && (bad != '0);
    allow = a_m;                           // no match: only M succeeds
    for (int i = N - 1; i >= 0; i--)
      if (req[i]) allow = ok[i];           // the lowest touching entry decides
    if (alarm) allow = 1'b0;               // a detected corruption denies
  end
```

Sites 152 to 155 are `req[0]` to `req[3]`, and sites 156 to 159 are `ok[0]` to `ok[3]`. A flip of one of these nodes lasts for the one access cycle in which it is injected, like a short voltage pulse on a wire inside combinational logic ([a single-event transient](/fault-simulation-emulation-and-formal-analysis#ladder)), and a stuck-at node holds its value for the whole run.

<details>
<summary>Full program: pmp_fi.sv</summary>

```verilog id="rtl-full"
// pmp_fi.sv: the RV32 PMP unit of the previous lab (granularity G = 0, no
// Smepmp) with 4 entries, saboteurs on every flip-flop of the PMP state and on
// two decision signals per entry, and an optional parity check.
// Fault sites (fi_site):
//   0..127    pmpaddr[i] bit b                    site = 32*i + b
//   128..151  pmpcfg[i] field k (R W X A0 A1 L)   site = 128 + 6*i + k
//   152..155  req[i]: entry i touches the access  (combinational)
//   156..159  ok[i]:  entry i would allow it      (combinational)
// fi_model: 0 none, 1 bit flip in the cycle where fi_now is 1,
//           2 stuck-at-0, 3 stuck-at-1 (whole run).
module pmp_fi (
  input  logic        clk, rst_n,
  input  logic        we, we_is_addr,      // CSR write port (M-mode software)
  input  logic [1:0]  widx,
  input  logic [31:0] wdata,
  input  logic [33:0] a_addr,              // the access: byte address,
  input  logic [3:0]  a_size,              // 1, 2, 4 or 8 bytes,
  input  logic [1:0]  a_type,              // 0 read, 1 write, 2 execute,
  input  logic        a_m,                 // 1 M-mode, 0 U-mode
  input  logic        prot_en,             // 1: parity check on
  input  logic [7:0]  fi_site,
  input  logic [1:0]  fi_model,
  input  logic        fi_now,
  output logic        allow, alarm
);
  localparam int N = 4, NS = 160;
  localparam logic [1:0] OFF = 2'd0, TOR = 2'd1, NA4 = 2'd2, NAPOT = 2'd3;
  logic [31:0] addr [N];                   // pmpaddr0..3
  logic [5:0]  cf   [N];                   // pmpcfg fields L A1 A0 X W R
  logic [N-1:0] pa, pc;                    // stored parity (not fault sites)

  // ---------------- fault masks: one bit per site ----------------
  logic [NS-1:0] one, m_flp, m_sa0, m_sa1;
  assign one   = NS'(1) << fi_site;
  assign m_flp = (fi_model == 2'd1 && fi_now) ? one : '0;
  assign m_sa0 = (fi_model == 2'd2) ? one : '0;
  assign m_sa1 = (fi_model == 2'd3) ? one : '0;

  // ---------------- read path of the state, with stuck-at saboteurs ----------------
  logic [151:0] st, st_r;
  logic [31:0]  addr_r [N];
  logic [7:0]   cfg_r  [N];
  always_comb
    for (int i = 0; i < N; i++) begin
      st[32*i +: 32]     = addr[i];
      st[128 + 6*i +: 6] = cf[i];
    end
  sab #(152) s_state (.d(st), .flip('0), .sa0(m_sa0[151:0]), .sa1(m_sa1[151:0]), .q(st_r));
  always_comb
    for (int i = 0; i < N; i++) begin
      addr_r[i] = st_r[32*i +: 32];
      cfg_r[i]  = {st_r[128 + 6*i + 5], 2'b00, st_r[128 + 6*i +: 5]};
    end

  // ---------------- CSR writes with the lock rules; flips go into the flip-flops ----------------
  logic [N-1:0] frozen;                    // pmpaddr[i] ignores writes
  always_comb
    for (int i = 0; i < N; i++)
      frozen[i] = cfg_r[i][7] || (i + 1 < N && cfg_r[(i+1) % N][7]
                                          && cfg_r[(i+1) % N][4:3] == TOR);

  always_ff @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
      for (int i = 0; i < N; i++) begin addr[i] <= '0; cf[i] <= '0; end
      pa <= '0; pc <= '0;
    end else begin
      for (int i = 0; i < N; i++) begin
        logic [31:0] na;
        logic [5:0]  nc;
        na = addr[i];
        nc = cf[i];
        if (we && widx == 2'(i) && we_is_addr && !frozen[i]) begin
          na = wdata;                   pa[i] <= ^na;
        end
        if (we && widx == 2'(i) && !we_is_addr && !cfg_r[i][7]) begin
          nc = {wdata[7], wdata[4:0]};  pc[i] <= ^nc;
        end
        addr[i] <= na ^ m_flp[32*i +: 32];         // a flip is latched with
        cf[i]   <= nc ^ m_flp[128 + 6*i +: 6];     // the register update
      end
    end
  end

  // ---------------- region decode: entry i covers bytes [lo, hi) ----------------
  logic [35:0] lo [N], hi [N];
  logic        on [N];
  logic [33:0] w, ones;
  always_comb begin
    for (int i = 0; i < N; i++) begin
      w    = {2'b0, addr_r[i]};
      ones = w ^ (w + 34'd1);
      unique case (cfg_r[i][4:3])
        TOR:   begin lo[i] = (i == 0) ? '0 : {2'b0, addr_r[i-1], 2'b00};
                     hi[i] = {w, 2'b00}; end
        NA4:   begin lo[i] = {w, 2'b00}; hi[i] = lo[i] + 36'd4; end
        NAPOT: begin lo[i] = {w & ~ones, 2'b00};
                     hi[i] = lo[i] + {ones + 34'd1, 2'b00}; end
        default: begin lo[i] = '0; hi[i] = '0; end
      endcase
      on[i] = (cfg_r[i][4:3] != OFF) && (lo[i] < hi[i]);
    end
  end

  // ---------------- per-entry decision signals, with node saboteurs ----------------
  logic [35:0]  s, e;
  logic [N-1:0] req_raw, ok_raw, req, ok;
  assign s = {2'b0, a_addr};
  assign e = s + {32'd0, a_size};
  always_comb
    for (int i = 0; i < N; i++) begin
      req_raw[i] = on[i] && s < hi[i] && e > lo[i];          // touches some byte
      ok_raw[i]  = s >= lo[i] && e <= hi[i]                  // covers every byte
                   && ((a_m && !cfg_r[i][7]) || cfg_r[i][{1'b0, a_type}]);
    end
  sab #(2*N) s_node (.d({ok_raw, req_raw}), .flip(m_flp[159:152]),
                     .sa0(m_sa0[159:152]), .sa1(m_sa1[159:152]), .q({ok, req}));

  // ---------------- priority, parity alarm, fail-safe deny ----------------
  logic [N-1:0] bad;
  always_comb begin
    for (int i = 0; i < N; i++)
      bad[i] = (^addr_r[i] != pa[i]) || (^cfg_r[i] != pc[i]);
    alarm = prot_en && (bad != '0);
    allow = a_m;                           // no match: only M succeeds
    for (int i = N - 1; i >= 0; i--)
      if (req[i]) allow = ok[i];           // the lowest touching entry decides
    if (alarm) allow = 1'b0;               // a detected corruption denies
  end
endmodule
```

</details>

## The campaign driver and the classifier {#driver}

The driver is a C++ program around the model that Verilator generates. One run resets the unit, replays the 8 write cycles and the 13 access cycles, and collects two 13-bit masks: which accesses were allowed and in which cycles the alarm was raised. In each cycle it sets the inputs, evaluates the model with the clock low to read that cycle's decision, and then raises the clock, which updates the registers and latches a flip if this is the fault cycle.

```cpp id="tb-run"
// One run: reset, 8 CSR writes (cycles 0-7), 13 accesses (cycles 8-20).
static void run(int prot, int model, int site, int cyc, unsigned& al, unsigned& am) {
  t->prot_en = prot; t->fi_model = model; t->fi_site = site; t->fi_now = 0;
  t->clk = 0; t->rst_n = 0; t->eval(); t->rst_n = 1; t->eval();
  al = am = 0;
  for (int c = 0; c < NCYC; c++) {
    t->we = c < NW; t->we_is_addr = c < 4; t->widx = c & 3;
    t->wdata = c < 4 ? ADDR[c] : CFG[c & 3];
    const Acc& x = ACC[c < NW ? 0 : c - NW];
    t->a_addr = x.a; t->a_size = 4; t->a_type = x.t; t->a_m = c < NW ? 1 : x.m;
    t->fi_now = (c == cyc);
    t->clk = 0; t->eval();                     // the decision of cycle c
    if (c >= NW) { al |= (unsigned)t->allow << (c - NW);
                   am |= (unsigned)t->alarm << (c - NW); }
    t->clk = 1; t->eval();                     // registers update, flip latched
  }
}
```

### Classifying a run {#classify}

The [statistics chapter](/fault-campaign-statistics#campaign) named the outcome classes. Making them operational means writing rules that give every run exactly one class from what the run produced. The classifier works only on the two masks.

```cpp id="tb-classify"
static int classify(unsigned al, unsigned am) {
  if (al & ~GOLD) return 3;                    // a forbidden access got through
  if (am) return 2;                            // the parity alarm fired
  if (GOLD & ~al) return 1;                    // a legal access was refused
  return 0;                                    // all 13 decisions as golden
}
```

A run is a **wrong allow** if some access that the golden run denies was allowed: the bits of `al & ~GOLD` are exactly those accesses. It is **detected** if the alarm fired in any access cycle, a **wrong deny** if some access that the golden run allows was refused, and **masked** if all 13 decisions equal the golden run.

The order of the tests is part of the definition. A run is judged by its worst consequence, so a run that wrongly allows one access and wrongly denies another is a wrong allow: the forbidden access has happened. In this design the alarm forces a deny, so a wrong allow and an alarm can never fall on the same access. No run of the campaign has both in different cycles either, so swapping the first two tests, to the [statistics chapter's](/fault-campaign-statistics#campaign) alarm-first order, would change no count.

Classifying by decisions means that a fault in a register no access consults is masked. Such a campaign measures what faults do to this workload; a campaign that reads back the registers, like the [published one](#published) below, measures how often they get corrupted.

The dependability classes of Bekele and colleagues' 2023 survey, [listed in the evaluation chapter](/fault-simulation-emulation-and-formal-analysis#why-model), are coarser. Wrong allow and wrong deny are both silent data corruptions, split by their security consequence, and detected corresponds to the detected unrecoverable error. A hang cannot occur here, since every run lasts exactly 21 cycles, but a processor campaign needs a timeout class.

### The fault list {#fault-list}

The exhaustive campaign runs every fault once for each setting of `prot_en`.

- State flips: 152 bits latched in cycles 0 to 19, which is $152 \times 20 = 3040$ runs. A flip in cycle 20 would come after the last access, so it is left out.
- Node flips: 8 nodes in the 13 access cycles, $8 \times 13 = 104$ runs.
- Stuck-at faults: 160 sites with 2 values, $160 \times 2 = 320$ runs, of which 304 are on state bits and 16 on nodes.

That is $3040 + 104 + 320 = 3464$ runs per setting and 6928 in all. The sampled campaign then draws 400 of the 3040 state flips at random, with replacement, from the C++ generator `std::mt19937` seeded with 2026, so every rerun draws the same faults.

The harness itself needs a check before its counts are trusted. The golden model of the previous lab tests accesses byte by byte and shares no code with the RTL. Replaying the 21 cycles through it with each state fault applied to its registers predicts the allow mask of all 3344 state-fault runs without parity (3040 flips and 304 stuck-at faults), and the RTL agrees on every one.

<details>
<summary>Full program: campaign.cpp</summary>

```cpp id="tb-full"
// campaign.cpp: fault-injection campaign on pmp_fi.sv, driven by Verilator.
// Prints the golden run, writes every single fault of the exhaustive campaign
// to exhaustive.csv and 400 random state-bit flips (std::mt19937, seed 2026,
// drawn with replacement) to sample.csv.
#include "Vpmp_fi.h"
#include "verilated.h"
#include <cstdio>
#include <random>

static const uint32_t ADDR[4] = {0x9FF, 0x21FF, 0x40, 0x80};   // pmpaddr0..3
static const uint32_t CFG[4]  = {0x1D, 0x1B, 0x13, 0x88};      // pmpcfg0..3
struct Acc { uint32_t a; int t, m; };          // t: 0 R, 1 W, 2 X; m: 1 = M-mode
static const Acc ACC[13] = {
  {0x2100, 2, 0}, {0x2200, 0, 0}, {0x2200, 1, 0}, {0x8010, 0, 0}, {0x8010, 1, 0},
  {0x8010, 2, 0}, {0x3000, 0, 0}, {0x3FF0, 1, 0}, {0x0100, 1, 0}, {0x0110, 0, 0},
  {0x0110, 0, 1}, {0x3000, 1, 1}, {0x6000, 0, 0}};
enum { NW = 8, NA = 13, NCYC = NW + NA, NSTATE = 152, NSITE = 160 };
static const char* OUT[4] = {"masked", "wrong-deny", "detected", "wrong-allow"};

static Vpmp_fi* t;
static unsigned GOLD;

// One run: reset, 8 CSR writes (cycles 0-7), 13 accesses (cycles 8-20).
static void run(int prot, int model, int site, int cyc, unsigned& al, unsigned& am) {
  t->prot_en = prot; t->fi_model = model; t->fi_site = site; t->fi_now = 0;
  t->clk = 0; t->rst_n = 0; t->eval(); t->rst_n = 1; t->eval();
  al = am = 0;
  for (int c = 0; c < NCYC; c++) {
    t->we = c < NW; t->we_is_addr = c < 4; t->widx = c & 3;
    t->wdata = c < 4 ? ADDR[c] : CFG[c & 3];
    const Acc& x = ACC[c < NW ? 0 : c - NW];
    t->a_addr = x.a; t->a_size = 4; t->a_type = x.t; t->a_m = c < NW ? 1 : x.m;
    t->fi_now = (c == cyc);
    t->clk = 0; t->eval();                     // the decision of cycle c
    if (c >= NW) { al |= (unsigned)t->allow << (c - NW);
                   am |= (unsigned)t->alarm << (c - NW); }
    t->clk = 1; t->eval();                     // registers update, flip latched
  }
}

static int classify(unsigned al, unsigned am) {
  if (al & ~GOLD) return 3;                    // a forbidden access got through
  if (am) return 2;                            // the parity alarm fired
  if (GOLD & ~al) return 1;                    // a legal access was refused
  return 0;                                    // all 13 decisions as golden
}

static void one(FILE* f, int prot, int model, int site, int cyc) {
  unsigned al, am;
  run(prot, model, site, cyc, al, am);
  fprintf(f, "%d,%d,%d,%d,%s,%04x,%04x\n", prot, model, site, cyc, OUT[classify(al, am)], al, am);
}

int main(int argc, char** argv) {
  Verilated::commandArgs(argc, argv);
  t = new Vpmp_fi;
  unsigned am;
  run(0, 0, 0, -1, GOLD, am);
  for (int i = 0; i < NA; i++)
    printf("a%-2d %c%c %04x -> %s\n", i, ACC[i].m ? 'M' : 'U', "RWX"[ACC[i].t],
           ACC[i].a, (GOLD >> i) & 1 ? "allow" : "deny");
  printf("golden allow mask %04x\n", GOLD);

  FILE* f = fopen("exhaustive.csv", "w");
  int runs = 0;
  fprintf(f, "prot,model,site,cycle,outcome,allow,alarm\n");
  for (int prot = 0; prot < 2; prot++) {
    for (int s = 0; s < NSTATE; s++)           // state flips, latched in cycles 0-19
      for (int c = 0; c < NCYC - 1; c++, runs++) one(f, prot, 1, s, c);
    for (int s = NSTATE; s < NSITE; s++)       // node flips, during one access
      for (int c = NW; c < NCYC; c++, runs++) one(f, prot, 1, s, c);
    for (int model = 2; model <= 3; model++)   // stuck-at-0 and stuck-at-1
      for (int s = 0; s < NSITE; s++, runs++) one(f, prot, model, s, -1);
  }
  fclose(f);
  printf("exhaustive campaign: %d runs\n", runs);

  std::mt19937 rng(2026);
  f = fopen("sample.csv", "w");
  fprintf(f, "prot,model,site,cycle,outcome,allow,alarm\n");
  for (int k = 0; k < 400; k++) {
    unsigned x = rng() % (NSTATE * (NCYC - 1));  // one of the 3040 state flips
    one(f, 0, 1, x / (NCYC - 1), x % (NCYC - 1));
  }
  fclose(f);
  printf("sampled campaign: 400 flips, seed 2026\n");
  t->final();
  delete t;
  return 0;
}
```

</details>

<details>
<summary>Full program: the golden model's prediction of every state fault</summary>

```python id="predict-full"
"""predict.py: predict every state fault of the campaign with the golden model.

The golden model pmp_ref.py of the previous lab checks accesses byte by byte
and shares no code with the RTL. Here it replays the campaign's 21 cycles with
one fault in its registers: a flip is applied after the register update of its
cycle, a stuck-at bit is forced on every read. The predicted class of each run
is compared with the class the RTL run wrote to data/exhaustive.csv."""
import csv
from pmp_ref import PMP

ADDR, CFG = [0x9FF, 0x21FF, 0x40, 0x80], [0x1D, 0x1B, 0x13, 0x88]
ACC = [(0x2100, 2, 0), (0x2200, 0, 0), (0x2200, 1, 0), (0x8010, 0, 0), (0x8010, 1, 0),
       (0x8010, 2, 0), (0x3000, 0, 0), (0x3FF0, 1, 0), (0x0100, 1, 0), (0x0110, 0, 0),
       (0x0110, 0, 1), (0x3000, 1, 1), (0x6000, 0, 0)]
FIELD = [0, 1, 2, 3, 4, 7]                       # cfg bit of field k: R W X A0 A1 L


def run(model=0, site=0, cyc=-1):
    """allow mask of one run; model 1 flip, 2 stuck-at-0, 3 stuck-at-1"""
    reg, bit = (site // 32, 1 << site % 32) if site < 128 else \
               (4 + (site - 128) // 6, 1 << FIELD[(site - 128) % 6])
    raw = [0] * 8                                # pmpaddr0..3, pmpcfg0..3 as stored

    def view():                                  # what the logic reads
        v = list(raw)
        if model == 2:
            v[reg] &= ~bit
        if model == 3:
            v[reg] |= bit
        p = PMP(4)
        p.addr, p.cfg = v[:4], v[4:]
        return p

    mask = 0
    for c in range(21):
        p = view()
        if c >= 8:
            a, t, m = ACC[c - 8]
            mask |= p.check(a, 4, t, m)[0] << (c - 8)
        elif c < 4 and not p.addr_frozen(c):
            raw[c] = ADDR[c]
        elif c >= 4 and not p.locked(c - 4):
            raw[c] = CFG[c - 4] & 0x9F
        if model == 1 and c == cyc:
            raw[reg] ^= bit
    return mask


GOLD = run()
print("golden allow mask %04x" % GOLD)
agree = total = 0
for r in csv.DictReader(open("data/exhaustive.csv")):
    if r["prot"] != "0" or int(r["site"]) >= 152:
        continue
    al = run(int(r["model"]), int(r["site"]), int(r["cycle"]))
    cls = "wrong-allow" if al & ~GOLD else "wrong-deny" if GOLD & ~al else "masked"
    total += 1
    agree += cls == r["outcome"] and al == int(r["allow"], 16)
print("state faults predicted %d, agree with the RTL %d" % (total, agree))
```

</details>

<Quiz id="q2" />

## What the exhaustive campaign found {#exhaustive}

The driver writes one line per run, and a Python program with numpy turns the lines into tables. Here is the first part of its output.

```text id="analyze-out-1"
== exhaustive campaign: 6928 runs
parity  faults          runs  masked  wrong-deny  detected  wrong-allow
off     state flip      3040    1391         993         0          656
off     node flip        104      81          18         0            5
off     state stuck-at   304     170          90         0           44
off     node stuck-at     16       2          10         0            4
on      state flip      3040     302           0      2738            0
on      node flip        104      81          18         0            5
on      state stuck-at   304     151           0       153            0
on      node stuck-at     16       2          10         0            4
== state flips without parity, by register
pmpaddr0   640     331         243           66
pmpaddr1   640     304         319           17
pmpaddr2   640     134          42          464
pmpaddr3   640     305         320           15
pmpcfg0    120      82          18           20
pmpcfg1    120      72          25           23
pmpcfg2    120      94          26            0
pmpcfg3    120      69           0           51
wrong allows by flip cycle: [5, 6, 35, 36, 38, 40, 40, 43, 43, 43, 42, 42, 42, 41, 39, 39, 39, 39, 2, 2]
bits that can give a wrong allow: 43 of 152
```

The rows with parity off describe the unit as the previous lab built it. Of the 3040 single-bit flips in its state, 656 let a forbidden access through, a rate of $656 / 3040 = 0.216$, or about one flip in five. Another 993 refuse a legal access, and 1391 change none of the 13 decisions. This rate is exact for this fault list and this workload: every fault in the list was run, so there is no sampling error and no interval to attach. Figure 3 shows the same counts as shares, and its parity bars belong to the [parity extension](#parity).

![Four groups of two horizontal stacked bars, for state-bit flips, node flips, state-bit stuck-at and node stuck-at faults, each without and with parity. Bars split into masked (grey), wrong deny (blue), detected (amber) and wrong allow (red). The number of wrong allows is written at the right of each bar: 656 and 0 for state-bit flips, 5 and 5 for node flips, 44 and 0 for state-bit stuck-at, 4 and 4 for node stuck-at.](figures/outcomes.svg)

*Figure 3. Outcome shares of the exhaustive campaign. Parity removes every wrong allow that comes from stored state and none of those that come from the decision nodes.*

<details>
<summary>Full program: the analysis</summary>

```python id="analyze-full"
"""analyze.py: tables and intervals from the campaign on pmp_fi.sv.

Reads data/exhaustive.csv (every single fault) and data/sample.csv (400 random
state-bit flips). Interval formulas: NIST/SEMATECH e-Handbook 7.2.4.1."""
import csv
import math
from collections import Counter
from statistics import NormalDist
import numpy as np

Z = NormalDist().inv_cdf(0.975)                  # 1.96 for a two-sided 95 % interval
CLASSES = ["masked", "wrong-deny", "detected", "wrong-allow"]


def wilson(x, n, z=Z):
    p = x / n
    centre = p + z * z / (2 * n)
    half = z * math.sqrt(p * (1 - p) / n + z * z / (4 * n * n))
    return (centre - half) / (1 + z * z / n), (centre + half) / (1 + z * z / n)


def group(r):
    where = "state" if int(r["site"]) < 152 else "node"
    return where + (" flip" if r["model"] == "1" else " stuck-at")


def register(s):
    return "pmpaddr%d" % (s // 32) if s < 128 else "pmpcfg%d" % ((s - 128) // 6)


rows = list(csv.DictReader(open("data/exhaustive.csv")))
print("== exhaustive campaign: %d runs" % len(rows))
print("parity  faults          runs  masked  wrong-deny  detected  wrong-allow")
for prot in "01":
    for g in ("state flip", "node flip", "state stuck-at", "node stuck-at"):
        rs = [r for r in rows if r["prot"] == prot and group(r) == g]
        c = Counter(r["outcome"] for r in rs)
        print("%-7s %-14s %5d %7d %11d %9d %12d" % (("off", "on")[int(prot)], g, len(rs),
              *(c[k] for k in CLASSES)))

pop = [r for r in rows if r["prot"] == "0" and group(r) == "state flip"]
print("== state flips without parity, by register")
for reg in ["pmpaddr%d" % i for i in range(4)] + ["pmpcfg%d" % i for i in range(4)]:
    c = Counter(r["outcome"] for r in pop if register(int(r["site"])) == reg)
    print("%-9s %4d %7d %11d %12d" % (reg, sum(c.values()), c["masked"], c["wrong-deny"], c["wrong-allow"]))
bad = np.array([r["outcome"] == "wrong-allow" for r in pop])
by_cycle = Counter(int(r["cycle"]) for r in pop if r["outcome"] == "wrong-allow")
print("wrong allows by flip cycle:", [by_cycle[c] for c in range(20)])
sites = {int(r["site"]) for r in pop if r["outcome"] == "wrong-allow"}
print("bits that can give a wrong allow: %d of 152" % len(sites))

P = bad.mean()
print("== census: %d wrong allows in %d state flips, p = %.4f" % (bad.sum(), len(bad), P))
sample = list(csv.DictReader(open("data/sample.csv")))
census = {(r["site"], r["cycle"]): r["outcome"] for r in pop}
same = sum(census[(r["site"], r["cycle"])] == r["outcome"] for r in sample)
x, n = sum(r["outcome"] == "wrong-allow" for r in sample), len(sample)
lo, hi = wilson(x, n)
print("== sample: %d distinct faults, %d of %d outcomes equal the census" %
      (len({(r["site"], r["cycle"]) for r in sample}), same, n))
print("wrong allows %d of %d, p-hat = %.4f, Wilson 95%% [%.4f, %.4f], census inside: %s"
      % (x, n, x / n, lo, hi, lo <= P <= hi))

rng = np.random.default_rng(2026)                # resampled campaigns from the census
for m in (50, 400):
    k = bad[rng.integers(0, len(bad), size=(2000, m))].sum(axis=1)
    cover = np.mean([wilson(int(v), m)[0] <= P <= wilson(int(v), m)[1] for v in k])
    print("Wilson coverage over 2000 campaigns of n = %d: %.3f" % (m, cover))
print("n for a half-width of 0.02 at p = 0.5: %d" % math.ceil(Z * Z * 0.25 / 0.02 ** 2))
print("zero wrong allows in n = 400: 95%% upper limit %.4f" % (1 - 0.025 ** (1 / 400)))
```

</details>

### Which flip-flops matter {#which-bits}

Only 43 of the 152 state bits can give a wrong allow at all, and Figure 4 shows which. One register stands out: `pmpaddr2` alone causes 464 of the 656 wrong allows, 71% of them. It is the register that does two jobs, and almost any flip in it breaks one of them. Flipping bit 2 turns `0x40` into `0x44`, which moves the UART word to `0x110`, so entry 2 now allows the device read a9 and its M-mode twin a10. Flipping bit 3, 4 or 5 moves the bottom of entry 3's range above `0x110`, and flipping any bit from 7 up moves it above the top, so the locked range no longer contains `0x110`; a10 then matches no entry, and an M-mode access with no match succeeds. Of its 32 bits, 29 give a wrong allow in all 16 cycles between the write in cycle 2 and the access a10 in cycle 18, which accounts for $29 \times 16 = 464$. Only bits 0, 1 and 6 do not: flipping them moves the UART word off `0x100`, so a8 is lost, while entry 3 still covers `0x110`.

![A grid of cells, one per stored PMP bit. Two blocks show pmpaddr0 to pmpaddr3 as rows, bits 31 to 16 and bits 15 to 0 as columns; a third block shows the pmpcfg fields L, A1, A0, X, W and R of entries 0 to 3. A number in a cell counts the flip cycles that give a wrong allow. The row of pmpaddr2 is filled with 16s except in bits 6, 1 and 0. Bits 9 to 12 of pmpaddr0 show 14, 14, 18 and 20, bit 13 of pmpaddr1 shows 17, bit 7 of pmpaddr3 shows 15. In the configuration block, A1 of entries 0 and 1 show 14 and 15, X of entry 1 shows 8, W of entry 0 shows 6, and entry 3 shows 18 for L and 11 for A1, A0 and R. A black bar under a cell marks a bit that is 1 in the configured value.](figures/bits.svg)

*Figure 4. The vulnerable bits. A number counts the flip cycles, out of 20, in which flipping that bit causes a wrong allow; empty cells never do. A black bar under a cell marks a bit that is 1 in the value the kernel writes.*

The per-register rates describe the scenario as much as the hardware. No flip of `pmpcfg2` gives a wrong allow, because no access in the workload tests what entry 2 would wrongly allow if its fields changed. A fault shows its effect only on an access that probes it, so the access list deserves as much care as the fault list.

**A size bit of the code region.** Bit 9 of `pmpaddr0` is a zero just above the 9 trailing ones. Flipping it gives `0xBFF`, which ends in 10 ones. With $w$ = `0xBFF`, $w + 1$ is `0xC00` and $w \oplus (w+1)$ is `0x7FF`, so the base word is `0x800` and the size is `0x800` words, $2^{10+3} = 8192$ bytes. The code region has doubled to `0x2000` to `0x3FFF` and now covers task A's secret. The U-mode read a6 is allowed, because entry 0 has R set, and the allow mask becomes `095b`, the golden mask plus bit 6. The write a7 to the secret is still refused, since entry 0 has no W bit. The access a6 happens in cycle 14, so the flip breaks isolation when latched in any of cycles 0 to 13, the 14 in Figure 4.

**The lock bit of entry 3.** Bit L of `pmpcfg3` gives a wrong allow in 18 cycles, for two different reasons. Flipped in cycles 7 to 17, after the kernel has written `0x88`, it clears L. An entry without L does not bind M-mode, so the M-mode read a10 in cycle 18 is allowed. Flipped in cycles 0 to 6, before that write, it sets L on an empty entry. The write of `0x88` in cycle 7 is then ignored, as the lock rule requires, entry 3 stays OFF, and a10 again matches nothing and succeeds. The flip blocks the very write that would have erased it.

The counts per flip cycle show the timing. Flips in cycles 0 and 1 rarely matter, because most registers are written later and the write erases them; flips in cycles 18 and 19 come after almost every access. A reported rate therefore holds only for the window of cycles injected, and a window that includes the configuration writes counts erased flips as harmless.

**Problem.** Bit 12 of `pmpaddr0` gives a wrong allow in all 20 flip cycles, the only bit to do so. Which access gets through, and why do all 20 cycles count?

> [!SOLUTION] Show solution
> 1. Flipping bit 12 turns `0x9FF` into `0x19FF`. The trailing ones are unchanged, so the region is still 4096 bytes, but the base word becomes `0x1800`, which is byte address `0x6000`. Entry 0 now covers `0x6000` to `0x6FFF` with R and X.
> 2. Access a12 is a U-mode read of `0x6000`. In the golden run no entry covers it, so it is refused. With the flip, entry 0 covers it and has R set, so it is allowed: a wrong allow. (Task B also loses its code, so a0 and a1 are wrong denies once the flip is in place.)
> 3. `pmpaddr0` is written in cycle 0, and a flip latched in that cycle lands on the written value instead of being erased. No later write touches `pmpaddr0`.
> 4. Access a12 happens in cycle 20, after every flip cycle from 0 to 19. So all 20 flips are in place when a12 is checked.

<Quiz id="q3" />

<Quiz id="q4" />

## A sampled campaign and its interval {#sampled}

A census, in which every fault is run, was possible here because the fault list is small. With it in hand, the lab can show how well a random sample does. The driver's sampled mode drew 400 state flips without looking at the census, ran them in the RTL, and the analysis program reports this.

```text id="analyze-out-2"
== census: 656 wrong allows in 3040 state flips, p = 0.2158
== sample: 381 distinct faults, 400 of 400 outcomes equal the census
wrong allows 79 of 400, p-hat = 0.1975, Wilson 95% [0.1614, 0.2393], census inside: True
Wilson coverage over 2000 campaigns of n = 50: 0.942
Wilson coverage over 2000 campaigns of n = 400: 0.944
n for a half-width of 0.02 at p = 0.5: 2401
zero wrong allows in n = 400: 95% upper limit 0.0092
```

The sample found 79 wrong allows in 400 runs, so $\hat p = 79/400 = 0.1975$. The [Wilson interval](/fault-campaign-statistics#wilson) with $z = 1.96$ is

$$
\frac{\hat p + \dfrac{z^2}{2n} \pm z\sqrt{\dfrac{\hat p(1-\hat p)}{n} + \dfrac{z^2}{4n^2}}}{1 + \dfrac{z^2}{n}},
$$

which gives 0.1614 to 0.2393. The true rate 0.2158 lies inside, though the estimate itself is two points low. Each of the 400 sampled runs gave the same outcome as the census run of the same fault, as it must in a deterministic simulation.

The draws were made with replacement, so the 400 draws contain only 381 distinct faults. Repeats are correct here: the binomial model behind the interval assumes independent draws with the same probability, which drawing with replacement provides.

One interval proves little, since a 95% interval is meant to miss one time in twenty. So the analysis repeats the campaign: it draws 2000 fresh samples from the 3040 outcomes and counts how often the Wilson interval contains 0.2158. It does so in 94.2% of samples of 50 flips and 94.4% of samples of 400, close to the nominal 95%. Figure 5 shows 20 further campaigns of 400 flips, drawn from the census in the same way; 2 of them miss the census rate, which is about what one in twenty predicts.

![Twenty-one horizontal interval bars on an axis of wrong-allow rate from 0.10 to 0.30. At the top, in black, the RTL sample with its dot at 0.1975 and interval from about 0.16 to 0.24. Below, 20 resampled campaigns in blue, two of them in red because they lie entirely below the dashed vertical line at the census rate 0.2158.](figures/intervals.svg)

*Figure 5. Wilson intervals of sampled campaigns of 400 flips against the census rate. Red intervals miss it.*

The output also shows when sampling stops paying off. To pin a rate down to $\pm 0.02$ at 95% when nothing is known about it, the [worst case](/fault-campaign-statistics#sample-size) $p = 0.5$ gives $n = 1.96^2 \times 0.25 / 0.02^2$, which rounds up to 2401 injections. That is 79% of the 3040 faults in the census. For a fault list this small, running every fault costs hardly more and gives the exact answer. Sampling pays when the fault list is far larger than the sample needed: a core with 10,000 flip-flops observed for 100,000 cycles has $10^9$ single-flip sites, and 2401 of them give the same $\pm 0.02$ as they do here.

A census gives the exact rate, but only for its fault list and workload. A sample gives an estimate whose interval covers the sampling error and nothing else, in particular not the choice of fault model or workload.

> [!DEEPER] Going deeper: sampling without replacement
> A campaign that never injects the same fault twice samples without replacement. Its count then follows a hypergeometric distribution, whose variance is smaller than the binomial variance by the [finite population correction](/fault-campaign-statistics#binomial) $(N - n)/(N - 1)$, where $N$ is the size of the fault list. For $n = 400$ out of $N = 3040$ that factor is 0.87, so the binomial interval is slightly too wide, which errs on the safe side. Leveugle and colleagues (DATE 2009) give the [sample-size formula](/fault-campaign-statistics#sample-size) with this correction, $n = N / \big(1 + e^2 (N-1) / (z^2 p (1-p))\big)$ for a margin $e$; for $N = 3040$, $e = 0.02$ and $p = 0.5$ it gives 1342 injections instead of 2401. As $N$ grows, the correction disappears and the formula becomes the usual one.

<Quiz id="q5" />

## Extension: one parity bit per register {#parity}

The design already contains the extension, switched on by `prot_en`. At every write the unit stores an even-parity bit, the XOR of the bits written, for each `pmpaddr` and `pmpcfg`. In every cycle it recomputes the parity of what the logic reads and raises `alarm`, which forces a deny, if any register disagrees. The [next chapter](/fault-countermeasures-in-hardware#information) treats parity and other codes as countermeasures, with their costs; here they serve to show what a campaign reveals about one.

The rows with parity on in the output give the result. No state flip gives a wrong allow any more: 2738 of the 3040 are detected, and the other 302 are masked. Those 302 are exactly the flips that a later write erased before any access. A flip of `pmpaddr[i]` in a cycle before its write in cycle $i$ is erased, which for $i$ = 0 to 3 gives $0 + 32 + 64 + 96 = 192$ flips. For `pmpcfg[i]`, written in cycle $4 + i$, five of its six fields are erased by that write, giving $5 \times (4 + 5 + 6 + 7) = 110$. The L bit is the exception, for the reason seen above: a flipped L blocks the write that would erase it, and the stored parity then exposes it. The state stuck-at faults are either detected (153) or change nothing the accesses see (151).

The node faults are unchanged: 5 node flips and 4 node stuck-at faults still give wrong allows, with or without parity. Parity is computed over stored values, and `req` and `ok` are computed from those values afterwards, so a code on the registers never sees them. A countermeasure protects the signals it covers and nothing else, which is why a campaign must sabotage the logic as well as the storage before anyone can claim that a design resists faults.

Detection has a cost. Once the alarm fires, every later access is refused, including task B's legal ones, so an attacker who only wants to stop the device has succeeded. A design that turns faults into alarms must decide what comes next: a retry, a rewrite from a trusted copy, or a reset.

A census that finds no wrong allow shows that none exists for this fault list. A sampled campaign that finds none [shows much less](/fault-campaign-statistics#wilson). With zero events in $n$ trials, the upper limit of the exact two-sided 95% interval solves $(1 - p_U)^n = 0.025$, so $p_U = 1 - 0.025^{1/n}$. For 400 injections that is 0.0092: the true rate could still be almost 1%.

<Quiz id="q6" />

## The lab next to a glitch campaign on CVA6 {#published}

In 2024, Quénéhervé, Pensec, Tanguy, Dafali and Lapôtre reported a fault-injection campaign against the PMP configuration of CVA6, an open-source application-class RISC-V core, running on an Arty A7-100T FPGA board (Euromicro DSD). The attacker controls the clock: a ChipWhisperer-Lite inserts glitches into the board's 25 MHz clock.

**The scenario.** Software in M-mode writes `0x99` into `pmpcfg0` and `0x800018F` into `pmpaddr0` and then tries to write into the protected region. The configuration byte `0x99` is `1001 1001`: L set, A = 3 (NAPOT), R set. The address `0x800018F` ends in 4 ones, so the region is $2^{4+3} = 128$ bytes, and it starts at word address `0x8000180`. The region is read-only and locked, so the write should always trap.

**The campaign.** Three parameters set each glitch: its width, from −49% to 49% of a clock period (99 values), its offset within the period over the same range (99 values), and its delay after a trigger, from 0 to 200 cycles (201 values). Each glitch is repeated on 5 consecutive cycles. Every combination is tried once, which gives $99 \times 99 \times 201 = 1970001$ injections. After each one the PMP registers are read back over a serial port.

**The results.** Of the 1,970,001 injections, 50,146 crashed the system, 1,914,294 left the PMP configuration intact, and 5,561 corrupted it. Of those 5,561, 4,267 let the program write into the protected region. The authors sorted the corruptions into three groups: 1,165 complex effects such as random values or the right value in the wrong register, 2,091 runs in which only one of `pmpcfg0` and `pmpaddr0` changed, and 2,305 in which both changed. Among the single-register effects the most common was a single-bit flip.

Three comparisons with the lab follow.

- **The denominators differ.** Per glitch, the wrong-allow rate is $4267 / 1970001 = 0.0022$; per corrupted configuration it is $4267 / 5561 = 0.767$. The lab's 0.216 is per single-bit flip of a PMP state bit, latched in any of cycles 0 to 19, a fault that is certain to happen once injected. Rates under different fault models cannot be compared as numbers. What carries over is the mechanism: the single-bit flip, the most common effect when a glitch corrupts only one of the two registers, is exactly the fault the lab injects, and the lab shows which such flips break isolation.
- **The fault sites differ.** To find where the corruptions arise, the authors added the [Hamming-code filter](/fault-simulation-emulation-and-formal-analysis#fpga-emulation), which corrects any single-bit flip, to the registers of CVA6's instruction-decode stage that carry the PMP configuration. Corruptions fell from 5,561 to 1,783, a drop of 68%, for 5.6% more lookup tables and 1.9% more flip-flops on the FPGA. Their aim was diagnosis: most corruptions are single-bit flips in pipeline registers upstream of the PMP registers, flip-flops outside this lab's design. A campaign that sabotages only the PMP unit misses faults on the way into it.
- **The lock does not help.** Their region was locked, and the attack still succeeded. The L bit stops later writes; it cannot stop a write that is corrupted on its way, or a value that is corrupted after it was stored. In the lab, the flipped L bit of entry 3 showed the same thing from the other side.

Their crashes correspond to hang and detected-error classes that the lab's unit cannot produce, their silent runs to masked runs, and their corruptions split into wrong allows (the 4,267) and corruptions without write access.

<Quiz id="q7" />

## Extensions and where the lab stops {#limits}

Each of these extensions changes a few lines of the RTL or the driver.

1. **Double flips.** Flip two bits of the same register at once. There are $\binom{32}{2} = 496$ pairs in one address register, and one parity bit detects none of them, because [two flips leave the parity unchanged](/fault-simulation-emulation-and-formal-analysis#three-methods).
2. **A skipped write.** Suppress one write pulse instead of flipping a bit. This models the instruction-skip and no-update effects that the [faults against isolation chapter](/faults-against-pmp-and-isolation) discusses.
3. **A wider saboteur set.** Add sites on the stored parity bits, the write-enable and lock logic, and the access inputs. Faults outside the sabotaged set are invisible to the campaign however many runs it makes.
4. **FPGA emulation.** The `sab` module synthesises, so the same campaign can run on an FPGA, as the [chapter on evaluating fault resistance before silicon](/fault-simulation-emulation-and-formal-analysis#fpga-emulation) describes.

RTL simulation has a limit no extension removes. A saboteur flips one bit cleanly at a clock edge, while a real glitch shortens a cycle so that several slow paths may capture wrong values together, which only a netlist with delays or the chip can show. The lab's rates measure the design's logical exposure to [bit-level faults](/fault-models#bit-effects) and say nothing about [how easy each fault is to produce](/fault-simulation-emulation-and-formal-analysis#limits).

> [!DEEPER] Going deeper: why the node flips last one cycle
> A particle strike or a glitch on a wire in combinational logic produces a short voltage pulse, called a single-event transient, which disappears unless a flip-flop happens to capture it. In the lab the pulse lasts one whole access cycle, so it is always captured in the decision of that cycle. In silicon most such pulses are masked electrically (they fade along the logic path), logically (another input decides the gate's output) or by timing (they miss the capture window of the flip-flop). RTL simulation models only the logical part, so the node rows overstate how often a real pulse matters, and gate-level fault simulation is needed for the rest.

A last exercise ties the lab together. Change the workload so that one access probes what entry 2 would allow if its fields were corrupted, for example an M-mode write to `0x100`, and predict which bits of `pmpcfg2` will then appear in Figure 4. The next chapter, on [fault countermeasures in hardware](/fault-countermeasures-in-hardware), takes the parity extension further, to lockstep, temporal redundancy, error-correcting codes and sensors, and shows what each of them costs and misses.

<Quiz id="q8" />

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, version 20250508, the section on physical memory protection.
- K. Quénéhervé, W. Pensec, P. Tanguy, R. Dafali and V. Lapôtre, "Exploring Fault Injection Attacks on CVA6 PMP Configuration Flow", Euromicro Conference on Digital System Design (DSD), 2024.
- Y. B. Bekele, D. B. Limbrick and J. C. Kelly, "A Survey of QEMU-Based Fault Injection Tools and Techniques for Emulating Physical Faults", IEEE Access, 2023.
- R. Leveugle, A. Calvez, P. Maistri and P. Vanhauwaert, "Statistical Fault Injection: Quantified Error and Confidence", Design, Automation and Test in Europe (DATE), 2009.
- NIST/SEMATECH *e-Handbook of Statistical Methods*, the sections on confidence intervals for proportions and on sample sizes.
- Verilator user guide, "Connecting to Verilated Models".
