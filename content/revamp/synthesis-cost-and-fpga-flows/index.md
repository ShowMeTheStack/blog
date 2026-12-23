---
title: "What Security Costs in Silicon: Gate Equivalents, Yosys Synthesis and FPGA Flows"
slug: "synthesis-cost-and-fpga-flows"
date: "2026-12-23"
updated: "2026-12-23"
description: "How the area of a security feature is measured and compared: gate equivalents, Yosys cell counts turned into area, how a bounds checker grows with its number of regions, what a core overhead means for a whole chip, how an FPGA and its tool flow differ, and how bitstream encryption was broken on 7-series FPGAs."
tags: [hardware-security, synthesis, yosys, gate-equivalents, area, fpga, zynq, bitstream, starbleed]
series: "hardware-security"
series_order: 25
teaches: [hws-gate-equivalents, hws-yosys-stat, hws-area-scaling-of-checkers, hws-fpga-architecture-luts, hws-rtl-to-bitstream, hws-bitstream-security]
mentions: [fpga-devices, cad-flow-to-fpga, soft-vs-hard-processor-cores]
prerequisites: [verilator-and-iverilog-for-security-labs, embedded-design-and-fpgas]
merged_from: []
---

Every hardware defence is paid for in silicon. Papers on memory protection, lockstep cores or masking report their cost in a single line, such as "+42% area" or "2.28 times the gate count of the baseline core", and a designer decides from that line whether the defence fits the chip. This chapter explains what those numbers measure and how to produce one yourself. We synthesise a small bounds checker with Yosys, turn its cells into an area in gate equivalents, watch how the area grows with the number of regions, and carry the result up to a whole chip. The second half moves to FPGAs, where the same design becomes look-up tables and a bitstream, and to the attack that broke the encryption of that bitstream on a widely used FPGA family.

**Prerequisites:** [the Verilator and Icarus chapter](/verilator-and-iverilog-for-security-labs) for simulating a design, [reading RTL](/reading-rtl-for-security#sim-vs-synth) for what synthesis does with SystemVerilog, and [embedded design and FPGAs](/embedded-design-and-fpgas#fpga-devices) for what an FPGA is and how a [CAD flow](/embedded-design-and-fpgas#cad-flow) configures it.

## Measuring area in NAND gates {#gate-equivalents}

A chip is built from standard cells. Each cell is one of the logic gates or a flip-flop with a fixed layout, and the foundry or library vendor publishes a library file (a Liberty file) that lists every cell with its area, timing and power. Synthesis turns RTL into a netlist of these cells, and the area of the logic is the sum of the cell areas.

Areas in square micrometres depend on the process: the same design is tens of times smaller in a 28 nm process than in a 180 nm one (ideal scaling gives $(180/28)^2 \approx 41$). To compare designs across processes, papers divide the area by the area of the simplest useful cell in the same library, the two-input NAND gate. The result is the size in **gate equivalents** (GE), and 1 kGE is 1000 GE.

$$
\text{GE} = \frac{\text{area of the design}}{\text{area of one NAND2 cell}}
$$

A static CMOS NAND gate has 4 transistors, so a gate equivalent is roughly "4 transistors' worth" of area. The open FreePDK45 kit, a 45 nm teaching process that does not correspond to any real fab, comes with the Nangate cell library, in which the smallest NAND2 measures 0.798 µm². Other cells are then multiples of it (Figure 1).

- An inverter is 0.532 µm², or $0.532 / 0.798 = 0.67$ GE.
- A two-input XOR is 1.596 µm², exactly 2 GE.
- A two-input multiplexer is 1.862 µm², 2.33 GE.
- A D flip-flop is 4.522 µm², 5.67 GE.

![Five standard cells from the FreePDK45 library drawn as boxes whose widths are proportional to their areas: inverter 0.532 square micrometres (0.67 GE), NAND2 0.798 (1 GE), XOR2 1.596 (2 GE), MUX2 1.862 (2.33 GE) and D flip-flop 4.522 (5.67 GE). The NAND2 box is marked as the unit, built from 4 transistors.](figures/ge-cells.svg)

*Figure 1. Cell areas in FreePDK45, and the same areas in GE.*

The flip-flop is the expensive part. One stored bit in a register costs 5.67 GE, while Riedel and colleagues at lowRISC, in a 2025 study of the Ibex core (a small 32-bit RISC-V processor) in this same kit, estimate that a 4 KiB SRAM macro is about 63 kGE, or 1.94 GE per bit. A bit in a register therefore costs about $5.67 / 1.94 = 2.9$ times a bit in SRAM, which is why security state that must be read every cycle (region bounds, keys, capability tags) is a large share of the cost of a defence.

Converting back is a multiplication. Their baseline Ibex core is 57.3 kGE, so in FreePDK45 its logic covers $57\,300 \times 0.798 = 45\,725$ µm², about 0.046 mm². GE is a ratio for comparing designs, and it carries only approximate information across libraries. The relative sizes of cells differ between libraries, and even within FreePDK45 a flip-flop is 5.67 GE without a reset and 6.67 GE with one (5.320 µm²), so two GE figures from different libraries agree only roughly.

<Quiz id="q1" />

## Counting cells with Yosys {#yosys-stat}

Yosys is an open synthesis tool. It reads Verilog and SystemVerilog, optimises the logic, and maps it either to its own generic cells or to the cells of a target. Its `stat` command counts the result, as it did for the [parity register](/reading-rtl-for-security#parity). We use it on a toy version of the hardware that memory protection needs: $N$ regions, each with a 32-bit base and a 32-bit limit register, and an output `allow` that is 1 when the address lies inside some region.

```systemverilog title="rc.sv"
// N regions; an access is allowed if base[i] <= addr < limit[i] for some i.
module rc #(parameter int N = 4) (
  input  logic                 clk, rst,       // rst: synchronous, active high
  input  logic                 we,             // write region widx
  input  logic [$clog2(N)-1:0] widx,
  input  logic [31:0]          wbase, wlimit, addr,
  output logic                 allow
);
  logic [N-1:0][31:0] base, limit;

  for (genvar i = 0; i < N; i++) begin : g_region
    always_ff @(posedge clk)
      if (rst) begin
        base[i] <= '0; limit[i] <= '0;         // limit 0: the region is empty
      end else if (we && widx == i) begin
        base[i] <= wbase; limit[i] <= wlimit;
      end
  end

  always_comb begin
    allow = 1'b0;
    for (int i = 0; i < N; i++)
      if (addr >= base[i] && addr < limit[i]) allow = 1'b1;
  end
endmodule
```

Reset clears every limit to 0, and no address is below 0, so after reset nothing is allowed until software writes a region. A bounds checker whose registers come up with random contents could allow anything at power-on, so the reset is part of the security design and part of its cost.

Yosys's generic synthesis (`synth -flatten -top rc`) of the 8-region version reports these cells:

```text id="stat-n8"
Number of cells:               3020
  $_ANDNOT_                    1276
  $_AND_                         52
  $_NAND_                        79
  $_NOR_                         25
  $_NOT_                          1
  $_ORNOT_                      420
  $_OR_                         151
  $_SDFFE_PP0P_                 512
  $_XNOR_                       233
  $_XOR_                        271
Estimated number of transistors:      17860+
```

The 512 cells of type `$_SDFFE_PP0P_` are flip-flops with a synchronous reset to 0 and an enable, one per stored bit: 8 regions times 64 bits. Everything else is two-input logic gates for the 16 comparisons of 32 bits and the write enables. This census is the right tool for questions about structure (how many flip-flops hold the secret, how many cells a fault campaign must cover), and it is the wrong tool for area. A cell count treats a 1 GE NAND and a 2 GE XOR alike, and Yosys's generic gates (an AND with one inverted input, for example) are not cells that any library sells.

The last line is the result of `stat -tech cmos`, which multiplies each generic cell by a typical CMOS transistor count of logic gates: 4 for NAND and NOR, 6 for AND, OR and their inverted-input forms, 12 for XOR and XNOR, 16 for a plain D flip-flop. The `+` warns that some cells had no entry. Here the missing cells are all 512 flip-flops, because the table knows only flip-flops without reset and enable, so $17\,860 / 4 = 4465$ GE would count the comparators and leave out the registers. Ignoring the `+` would undercount the design by more than a third, as the next section shows.

## From cells to area {#cells-to-area}

To get an area, the generic cells must be mapped to cells that exist. A commercial flow maps to the foundry's Liberty file. Our flow does the same in two steps that need no library file. First, `dfflegalize` turns every flip-flop into a plain D flip-flop and moves its reset and enable into logic. Then `abc -g cmos` maps all logic to the logic gates that every CMOS library contains: inverters, NAND, NOR, the AND-OR-invert and OR-AND-invert gates with 3 and 4 inputs, XOR, XNOR and multiplexers. Each of these except the inverting multiplexer has a direct counterpart in the Nangate library; a short Python program prices that one as a MUX2 plus an inverter and adds up the areas.

```python id="area-key"
SCRIPT = """read_verilog -sv rtl/rc.sv; chparam -set N {n} rc
synth -flatten -top rc; tee -q -o generic{n}.txt stat
dfflegalize -cell $_DFF_P_ 0; abc -g cmos; opt_clean
tee -q -o cmos{n}.txt stat; tee -q -o tr{n}.txt stat -tech cmos"""

# FreePDK45 (Nangate) cell for each Yosys CMOS gate, area in square micrometres
AREA = {'$_NOT_': 0.532, '$_NAND_': 0.798, '$_NOR_': 0.798, '$_AOI3_': 1.064,
        '$_OAI3_': 1.064, '$_AOI4_': 1.330, '$_OAI4_': 1.330, '$_XOR_': 1.596,
        '$_XNOR_': 1.596, '$_MUX_': 1.862, '$_NMUX_': 2.394, '$_DFF_P_': 4.522}
GE = 0.798                                   # NAND2_X1: one gate equivalent
```

The script reads the design, synthesises it to generic cells and saves their statistics, then turns every flip-flop into a plain one, maps all logic to CMOS logic gates and counts again. The table gives each mapped cell its FreePDK45 area. The program runs the script for 4, 8 and 16 regions, adds up the areas and fits a line.

<details><summary>Full program</summary>

```python id="area-full"
"""Synthesise the bounds checker with Yosys for N = 4, 8, 16, map it to CMOS gates, and turn the
gate counts into FreePDK45 area and gate equivalents."""
import re
import subprocess
from svgplot import scaling_svg

SCRIPT = """read_verilog -sv rtl/rc.sv; chparam -set N {n} rc
synth -flatten -top rc; tee -q -o generic{n}.txt stat
dfflegalize -cell $_DFF_P_ 0; abc -g cmos; opt_clean
tee -q -o cmos{n}.txt stat; tee -q -o tr{n}.txt stat -tech cmos"""

# FreePDK45 (Nangate) cell for each Yosys CMOS gate, area in square micrometres
AREA = {'$_NOT_': 0.532, '$_NAND_': 0.798, '$_NOR_': 0.798, '$_AOI3_': 1.064,
        '$_OAI3_': 1.064, '$_AOI4_': 1.330, '$_OAI4_': 1.330, '$_XOR_': 1.596,
        '$_XNOR_': 1.596, '$_MUX_': 1.862, '$_NMUX_': 2.394, '$_DFF_P_': 4.522}
GE = 0.798                                   # NAND2_X1: one gate equivalent


def cells(name):
    text = open(name).read()
    pairs = re.findall(r'^\s+(\d+)\s+(\$_\w+_)\s*$|^\s+(\$_\w+_)\s+(\d+)\s*$', text, re.M)
    return {a or d2: int(n or c) for n, a, d2, c in pairs}


rows = []
for n in (4, 8, 16):
    subprocess.run(['yosys', '-q', '-p', SCRIPT.format(n=n)], check=True)
    gen, cm = cells('generic%d.txt' % n), cells('cmos%d.txt' % n)
    tr = int(re.search(r'transistors:\s+(\d+)', open('tr%d.txt' % n).read()).group(1))
    area = sum(AREA[c] * k for c, k in cm.items())
    rows.append((n, sum(gen.values()), cm['$_DFF_P_'], sum(cm.values()), tr, area, area / GE))
    print('N=%-2d generic %5d  ff %4d  cmos gates %5d  transistors %6d  '
          'area %8.1f um2  %6.0f GE' % rows[-1])

# least-squares line GE = a + b*N through the three runs
xs, ys = [r[0] for r in rows], [r[6] for r in rows]
mx, my = sum(xs) / 3, sum(ys) / 3
b = sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / sum((x - mx) ** 2 for x in xs)
a = my - b * mx
print('fit: GE = %.0f + %.1f N   (N=32 predicts %.0f GE)' % (a, b, a + b * 32))
print('per region: flip-flops %.0f GE, logic %.0f GE' % (64 * AREA['$_DFF_P_'] / GE, b - 64 * AREA['$_DFF_P_'] / GE))
open('scaling.svg', 'w').write(scaling_svg(rows, a, b))
```

A small helper module draws Figure 2 from the same numbers.

</details>

```text id="area-out"
N=4  generic  1507  ff  256  cmos gates  1712  transistors  12424  area   2852.3 um2    3574 GE
N=8  generic  3020  ff  512  cmos gates  3409  transistors  24690  area   5686.8 um2    7126 GE
N=16 generic  6039  ff 1024  cmos gates  6827  transistors  49528  area  11386.1 um2   14268 GE
fit: GE = 3 + 891.4 N   (N=32 predicts 28528 GE)
per region: flip-flops 363 GE, logic 529 GE
```

For 8 regions the mapped design covers 5686.8 µm², which is $5686.8 / 0.798 = 7126$ GE, or 7.1 kGE. The transistor count of the mapped logic gates is now complete (no `+`), and dividing it by 4 gives a second estimate, $24\,690 / 4 = 6173$ GE. The two methods differ by about 15% because area is not proportional to transistor count: the table counts a flip-flop as 16 transistors, or 4 GE, but DFF_X1 is 5.67 GE, and the 512 flip-flops alone account for $512 \times (5.67 - 4) \approx 853$ of the 953 GE difference. A cost figure is useful only with its method, so a report should say "7.1 kGE, generic CMOS gates weighted by FreePDK45 cell areas, no timing constraint".

> [!DEEPER] Going deeper
> **What a real ASIC flow adds.** With a foundry library, Yosys runs `dfflibmap -liberty` to choose flip-flop cells, `abc -liberty` to map logic using every cell and its timing, and `stat -liberty` to sum areas. Commercial tools (Synopsys Design Compiler, Cadence Genus) do the same with timing constraints: given a clock period, they enlarge logic gates and duplicate logic on the critical path until it is met, so the area of a design rises as the target frequency rises. Place and route then adds buffers, clock-tree cells and wiring space, and the die area is the cell area divided by the utilisation, the fraction of the die that cells cover. A cell area of 1.0 mm² at a utilisation of 0.7 needs about 1.43 mm² of silicon. A cost table that omits the clock target, the corner and whether the number is before or after layout cannot be reproduced.

## How the cost grows with the number of regions {#scaling}

A memory-protection unit is sold with a number of regions, and the integrator picks it. The runs above show what each region costs (Figure 2). The three points lie on a straight line, and the least-squares fit through them is

$$
\text{GE}(N) \approx 3 + 891.4\,N .
$$

The intercept is almost zero because the design has no shared logic worth mentioning: one OR of $N$ match signals and a small decoder for `widx`. Each region costs 891 GE, made of 64 flip-flops at 5.67 GE (363 GE) and 529 GE of logic, mostly the two 32-bit comparators and the multiplexers that choose between holding a register and loading it.

![Line plot of kGE against the number of regions N from 0 to 16. Three red points at N = 4, 8 and 16 sit on a dashed straight line through the origin; the points are labelled 3.6, 7.1 and 14.3 kGE, and the line is labelled with its slope in GE per region.](figures/scaling.svg)

*Figure 2. Area of the bounds checker from three Yosys runs, with the fitted line.*

The line is a model of this design only. Three things bend it in real units. RISC-V's physical memory protection (PMP), the region table that Ibex checks on every access, lets the lowest-numbered matching region win, which adds a priority chain, and supports several address encodings, each of which adds decoders per region. The OR tree and priority chain get deeper as $N$ grows, so at a fixed clock target the tool must use larger, faster cells, and the cost per region rises. And a core usually checks more than one access per cycle: Ibex has [three check channels](/reading-rtl-for-security#sv-constructs) (two for instruction fetch and one for data), each with its own comparators.

Published numbers show the effect. Riedel and colleagues synthesised Ibex for FreePDK45 with a commercial tool. A 16-region PMP with Smepmp (the extension that also restricts machine mode) added 24.1 kGE: 17.5 kGE for the PMP block and 6.3 kGE of control and status registers, or CSRs (from 7.4 to 13.7 kGE), to hold the configuration and addresses, which is about $24.1 / 16 = 1.5$ kGE per region if the cost is spread evenly. Amar and colleagues (Microsoft and partners, MICRO 2023) report, in TSMC's 28 nm process, an RV32E Ibex of 26,988 gates (gate equivalents, counted in NAND gates) growing to 55,905 gates with a 16-region PMP, which is $(55\,905 - 26\,988) / 16 \approx 1.8$ kGE per region. Our toy checker, at 0.9 kGE per region, has none of the extra channels, encodings or permission logic, so it shows the shape of the scaling with a smaller slope.

CHERIoT, the capability extension studied in both papers, behaves differently. Its cost in Riedel's synthesis is 33.0 kGE for the whole core, and it does not grow with the number of protected objects, because the bounds travel with each pointer instead of sitting in a fixed table of regions. A rough comparison follows from the per-region figure: 33.0 kGE is the price of about $33.0 / 1.5 \approx 22$ PMP regions, if the PMP cost were exactly linear. The point for a designer is the shape: a region table costs area for every region, and a capability scheme costs a fixed amount plus wider registers and memory tags. The [CHERIoT chapter](/cheriot-for-microcontrollers) explains what those extra bits buy.

<Quiz id="q2" />

## From a block to the whole chip {#system-overhead}

A 42% larger core sounds expensive. Whether it is depends on what else is on the chip, and Riedel and colleagues work this out for OpenTitan Earl Grey, a security microcontroller built around Ibex. The steps below use their numbers.

1. The core overhead of PMP is $81.4 - 57.3 = 24.1$ kGE, and $24.1 / 57.3 = 42.1\%$.
2. Earl Grey's logic is 2190 kGE, including its own Ibex of 187 kGE. Replacing that core by the 57.3 kGE baseline gives $2190 - 187 + 57.3 = 2060.3$ kGE; the paper reports 2061 kGE from unrounded values. The baseline core is $57.3 / 2061 = 2.8\%$ of the logic.
3. The memories (SRAM, ROM, flash and fuses) are macros excluded from the logic figure, and the authors assume they take about as much area as the logic. The whole chip is then about $2 \times 2061 = 4122$ kGE-equivalent, and the core is 1.4% of it.
4. PMP adds $24.1 / 4122 = 0.58\%$, about 0.6% of the chip. CHERIoT's 33.0 kGE adds 0.8%, and widening the main and retention SRAMs from 32 to 33 bits for its tag bits adds about 0.2% more, about 1% in total.

The same core overhead is therefore 42% of a core and 0.6% of a chip. Both numbers are correct; they answer different questions. The core figure matters for a tiny sensor node whose chip is little more than the core; the chip figure matters for an SoC full of accelerators. A paper that reports only one of them leaves the reader to guess which question it answers.

**Problem.** An IoT chip has a 30 kGE core and 970 kGE of other logic, and its memories take about the same area as its logic. You add our 8-region bounds checker, 7.1 kGE, to the core. What are the core and chip overheads?

> [!SOLUTION] Show solution
>
> 1. Core overhead: the bounds checker is compared with the core alone.
>
>    $$
>    \frac{7.1}{30} = 23.7\%
>    $$
>
> 2. The logic of the chip is $30 + 970 = 1000$ kGE, and memories of the same size make the chip about 2000 kGE-equivalent.
> 3. Chip overhead:
>
>    $$
>    \frac{7.1}{2000} = 0.355\%
>    $$
>
> 4. A reviewer who reads "+23.7%" and one who reads "+0.355%" are looking at the same 7.1 kGE.

<Quiz id="q3" />

## Reading an overhead figure {#reading-overheads}

Before you compare two cost numbers, check five things.

- **Library and process.** GE travels between processes only roughly, and absolute areas do not travel at all.
- **Tool and constraints.** The same RTL gives different areas at different clock targets, and pre-layout and post-layout numbers differ.
- **Scope.** Riedel's figures cover the core and its instruction-cache logic, without the cache SRAM. A "core" in another paper may include the caches, the debug module or the register file in SRAM.
- **Baseline.** An overhead is relative to something: no protection, a PMP-only core, or a core that already has lockstep. Two percentages with different baselines cannot be compared.
- **Ratio or percentage.** "$\times 2.29$ area" means an overhead of $+129\%$, and "$+42\%$" means a ratio of 1.42.

The two Ibex papers show why this matters. Amar and colleagues give 2.07 times the baseline for a 16-region PMP and 2.28 times for full CHERIoT (a gate count of 61,422), while Riedel and colleagues give 1.42 and 1.58 times. Both conclude that CHERIoT costs a little more than PMP, but the ratios differ by more than half of a baseline core, because the baselines differ: both are RV32E Ibex cores, but the MICRO baseline is about half the size (a gate count of 26,988 against 57.3 kGE; Riedel's RV32EMCB core includes a single-cycle multiplier, the bit-manipulation extension and instruction-cache logic), and the two papers use different processes and tools. Amar and colleagues also note that their pre-silicon power numbers come from a model with a large margin of error. Power estimates made before silicon exists are less reliable than area estimates, so they need their method stated even more clearly.

<Quiz id="q4" />

## Inside an FPGA {#fpga-fabric}

An FPGA prototype reports its cost in a different currency. As the [embedded design chapter](/embedded-design-and-fpgas#fpga-devices) introduced, an FPGA is a grid of configurable blocks joined by programmable routing. The basic element is the **look-up table** (LUT): a $k$-input LUT is a $2^k$-bit memory whose address is the inputs, so it implements any Boolean function of $k$ inputs. A 6-input LUT holds 64 bits and a 4-input LUT holds 16.

In AMD's 7-series devices, which include the programmable logic of the Zynq-7000, a configurable logic block (CLB) holds two slices, and each slice holds four 6-input LUTs, eight flip-flops and a fast carry chain four bits tall, the `CARRY4` (Figure 3). Around the CLBs sit block RAMs of 36 Kb each, DSP slices (a 25 × 18-bit multiplier with a 48-bit accumulator), clock managers and I/O blocks. All of the configuration, every LUT bit and every routing switch, is held in SRAM cells, which forget it when the power goes.

![Left: a grid of configurable logic blocks with switch boxes between them and I/O blocks on the edge, plus a column of block RAM and a column of DSP slices. Right: one slice enlarged, with four 6-input LUTs, each a 64-bit memory, feeding a 4-bit carry chain and eight flip-flops. Every LUT bit and routing switch is marked as an SRAM configuration cell.](figures/fpga-fabric.svg)

*Figure 3. FPGA fabric: logic blocks in a sea of routing (left) and one 7-series slice (right).*

Yosys can also map to FPGA cells. The same 8-region bounds checker, mapped to the 7-series and to a Gowin family:

```sh title="fpga.sh"
# The same 8-region bounds checker mapped by Yosys to two FPGA families.
yosys -q -p "read_verilog -sv rtl/rc.sv; chparam -set N 8 rc
  synth_xilinx -flatten -top rc -family xc7; tee -q -o xc7.txt stat" || exit 1
yosys -q -p "read_verilog -sv rtl/rc.sv; chparam -set N 8 rc
  synth_gowin -top rc; tee -q -o gowin.txt stat" || exit 1
python3 -E -s py/cells.py xc7.txt gowin.txt
```

```text id="fpga-out"
xc7    CARRY4 48  FDRE 512  LUT2 17  LUT4 32  LUT6 324  MUXF7 2  MUXF8 1
gowin  ALU 512  DFFRE 512  LUT1 1  LUT2 2  LUT4 12  MUX2_LUT5 1
```

On the 7-series the 512 register bits become 512 `FDRE` flip-flops, whose built-in synchronous reset and clock enable absorb the write logic. The comparisons use the carry chain: a LUT6 can look at 3 bits of each operand, so a 32-bit comparison needs $\lceil 32/3 \rceil = 11$ carry stages, which fit in 3 `CARRY4` blocks, and the 16 comparisons need 48. The whole design is $324 + 32 + 17 = 373$ LUTs. On the Gowin family the comparisons map to 512 `ALU` cells, Gowin's arithmetic cell with carry logic, one per compared bit, and only 15 ordinary LUTs remain.

Three lessons follow. A LUT count and a GE count are different units: 373 LUTs and 7.1 kGE describe the same RTL, and no factor converts one into the other, because a LUT may hold one of the logic gates or forty of them. LUT counts from different families are not comparable either, as the two lines show. Nor are counts from different tools for the same family: Vivado, the vendor's synthesiser, packs the same checker into a different number of LUTs than Yosys does. Gowin's Arora V family is built from 4-input LUTs, 138,240 in its largest member, and a LUT4 does less than a LUT6, so that count cannot be set against the 53,200 LUT6s of a Zynq-7020 either. And the scarcest resource decides whether a design fits: the Zynq-7020 has 53,200 LUTs, 106,400 flip-flops, 140 block RAMs and 220 DSP slices, so our checker uses $373 / 53\,200 = 0.70\%$ of the LUTs and $512 / 106\,400 = 0.48\%$ of the flip-flops, while a design with many memories can run out of block RAM with most of its LUTs free.

<Quiz id="q5" />

## From RTL to a bitstream {#rtl-to-bitstream}

An ASIC flow ends with a layout sent to a foundry. An FPGA flow ends with a **bitstream**, the file of configuration bits that sets every LUT, flip-flop option and routing switch (Figure 4). The steps, in AMD's Vivado tool, each have a Tcl command.

1. Read the RTL and the constraints (`read_verilog`, `read_xdc`). The constraint file names the pin of every port and the period of every clock.
2. Synthesise to LUTs, flip-flops, carry chains, block RAMs and DSP slices (`synth_design -top rc -part ...`).
3. Optimise the netlist (`opt_design`).
4. Place every cell on a site of the chip (`place_design`).
5. Route every net through the programmable switches (`route_design`) and check timing on the routed design.
6. Write the bitstream (`write_bitstream`).

Gowin's tools for its FPGAs, such as the Tang boards, follow the same order: choose the exact device, package and speed grade, add the RTL and the pin constraints, synthesise, place and route, generate the bitstream and download it over JTAG. Open tools cover parts of the path: Yosys synthesises for both families, as above, and open place-and-route and programming tools exist for some devices.

![Flow diagram. RTL plus constraints enters synthesis, which splits into two paths. The ASIC path: map to library cells, place and route, layout to the foundry, reported as kGE or square millimetres. The FPGA path: map to LUTs and flip-flops, place on sites, route through switches, generate the bitstream, which is loaded into the configuration SRAM at every power-up, reported as LUTs, flip-flops and block RAMs.](figures/rtl-to-bitstream.svg)

*Figure 4. One RTL, two flows: an ASIC ends as a layout, an FPGA as a bitstream loaded at every power-up.*

The bitstream is large and it is loaded at every power-up. For the Zynq-7020 the uncompressed, unencrypted bitstream is 32,364,512 bits, which is $32\,364\,512 / 8 = 4\,045\,564$ bytes, about 3.9 MiB. It travels from a flash chip, a processor or a JTAG cable into the FPGA each time, and bitstream security has to protect it on that path.

## Zynq: processors and fabric on one chip {#zynq}

The Zynq-7000 combines a **processing system** (PS), one or two hard Arm Cortex-A9 cores (two on the Zynq-7020) with on-chip memory, a DDR controller and peripherals, with **programmable logic** (PL), the 7-series fabric. The [soft-versus-hard core](/embedded-design-and-fpgas#soft-vs-hard) distinction applies: the PS is fixed silicon, and any RISC-V core you put in the PL is a soft core built from LUTs.

The PS boots first. Its BootROM copies a first-stage boot loader into on-chip memory, and that loader (or later software) configures the PL through the PCAP, a port with its own DMA engine and an AES and HMAC unit for encrypted bitstreams. The PL can therefore be loaded, and reloaded, by software.

Nine AXI ports join the two halves (Figure 5).

- Two **general-purpose master** ports, `M_AXI_GP0` and `M_AXI_GP1`, let the CPUs read and write registers in the PL through two 1 GiB address windows, one at 0x40000000 and one at 0x80000000 just above it.
- Two **general-purpose slave** ports let a PL master reach the PS's memories and peripherals.
- Four **high-performance** slave ports give PL masters a path to DDR and on-chip memory, estimated at 1,200 MB/s each.
- One **accelerator coherency port** lets a PL master read and write through the CPUs' caches.

![The Zynq-7020. Left: the processing system with two Cortex-A9 cores and their L2 cache, on-chip memory, the DDR controller, the device-configuration block with PCAP and its AES and HMAC unit, and the central interconnect. Right: the programmable logic with a user design. Between them, arrows for the two general-purpose master ports (CPU to PL), the two general-purpose slave ports and the four high-performance ports (PL to memory), and the coherency port into the cache system; the high-performance and coherency arrows are marked as reaching DDR.](figures/zynq-ps-pl.svg)

*Figure 5. The PS and the PL of a Zynq-7020 and the AXI ports between them.*

For security, the slave ports matter most. A bus master in the PL, such as a DMA engine or a buggy or malicious accelerator, can read and write DDR through a high-performance port without the CPUs' MMU in the way. Whoever controls the bitstream therefore controls a device with direct memory access, the subject of [DMA attacks and IOMMUs](/dma-attacks-and-iommus). Secure designs on such chips restrict what PL masters can reach, and they protect the bitstream itself.

## Protecting the bitstream {#bitstream-security}

A bitstream is the design. Anyone who can read it can clone the product or reverse-engineer the logic, and anyone who can change it can insert a hardware Trojan or disable a check. FPGA vendors therefore offer three protections.

- **Encryption.** The bitstream is stored encrypted and decrypted inside the FPGA during configuration. On the 7-series the cipher is AES-256 in CBC mode, with a 256-bit key held in battery-backed RAM (BBRAM) or in one-time-programmable eFUSEs inside the chip; the Zynq-7000 manual describes the same 256-bit AES protection and key storage for its PL.
- **Authentication.** A MAC or signature over the bitstream lets the FPGA reject a modified one. The 7-series and the Zynq-7000 use [HMAC-SHA-256](/hashes-macs-and-lightweight-aead#hmac); the Zynq-7000 and the newer UltraScale families can also check a public-key signature.
- **Readback protection.** An FPGA can normally read its configuration back for debugging. With encryption enabled, the configuration engine refuses to read the bitstream back.

Encryption is a security feature for the same reason disk encryption is. The bitstream lives outside the chip, in a flash memory or in a processor's firmware that an attacker can copy, and the key lives inside the chip where it is hard to reach. The chip then acts as the only place where the design exists in plain form.

That last sentence is also the weak point. The FPGA holds the key and decrypts on demand, so an attacker who can send it data and watch what it does may be able to use the FPGA itself to decrypt.

<Quiz id="q6" />

## Starbleed: the FPGA as a decryption oracle {#starbleed}

In 2020, Ender, Moradi and Paar (USENIX Security) showed that the bitstream encryption of all AMD (then Xilinx) 7-series FPGAs, and partly of the older Virtex-6, could be broken without the key. The attack became known as Starbleed.

**Threat model.** The attacker has the encrypted bitstream and access to a configuration interface (JTAG or SelectMAP) of a device whose key is already programmed, which is the normal state of a deployed product. If a microcontroller configures the FPGA, compromising that microcontroller's firmware is enough, possibly remotely.

**Mechanism.** Three facts combine (Figure 6).

1. The configuration logic interprets commands in the decrypted stream before the HMAC at the end is checked. A wrong HMAC causes a reset, but only after the commands have run.
2. CBC decryption is [malleable](/crypto-essentials-for-hardware-security#integrity). Each plaintext block is $P_i = D_k(C_i) \oplus C_{i-1}$, so flipping bits in ciphertext block $C_{i-1}$ flips the same bits in $P_i$ (and scrambles $P_{i-1}$). Without the key, the attacker can change any known plaintext word into a chosen one.
3. One configuration register, WBSTAR (the warm-boot start address), is not cleared by a reset, because the next boot needs it, and it can be read back even when encryption is on.

The encrypted header of every bitstream contains a command "write 1 word to WBSTAR". Its length field is known plaintext, so XOR-ing $\Delta = \texttt{0xC}$ into the corresponding bits of the previous ciphertext block turns the length 1 into $1 \oplus 12 = 13$. The configuration logic now writes the next 13 decrypted words into WBSTAR, keeping only the last, and the attacker arranges for the last one to be a 32-bit word from the decryption of any 128-bit ciphertext block they choose, placed with its predecessor so that CBC decrypts it correctly. The HMAC check fails and the device resets, but WBSTAR keeps the decrypted word, and a second small bitstream reads it out. One cycle reveals one 32-bit word.

![Top: CBC decryption of two blocks; flipping bits in ciphertext block C0 by delta flips the same bits in plaintext block P1, where the length field of the write-WBSTAR command changes from 1 to 13. Bottom: the attack loop: send the modified bitstream; the FPGA decrypts the chosen block into WBSTAR; the HMAC check fails and the FPGA resets, but WBSTAR survives; a readout bitstream reads WBSTAR and returns one 32-bit plaintext word; repeat for the next word.](figures/starbleed.svg)

*Figure 6. Starbleed: CBC malleability redirects one decrypted word into a register that survives the reset.*

**Numbers.** With a microcontroller driving JTAG, the authors read one word in 7.9 ms. A Kintex-7 XC7K160T bitstream has 53,540,576 bits, which is $53\,540\,576 / 32 = 1\,673\,143$ words, and $1\,673\,143 \times 7.9\text{ ms} \approx 13\,218$ s, about 3.7 hours. The paper reports 3 hours 42 minutes. The largest device in their table needs about 26 hours. On Virtex-6 the top 2 bits of each word cannot be read, so the recovered design is incomplete.

**Authenticity falls too.** The HMAC key is not stored in the device; it travels inside the encrypted bitstream. Once the attacker can decrypt, they can also use the oracle with CBC malleability to encrypt chosen blocks, and they can compute a valid HMAC with the key they recovered. They can therefore build a modified bitstream that the FPGA accepts, for example one carrying a Trojan.

**Defences and their cost.** The root cause is a protocol that acts on data before authenticating it, built into silicon, so no update can fix existing devices; the vendor confirmed the flaw and that it could not be patched without new silicon. The paper's recommendations follow from that. New designs should authenticate before interpreting anything, which is what an authenticated mode such as [AES-GCM](/cipher-modes-for-memory-and-storage#gcm) over the whole stream allows; the UltraScale and UltraScale+ families use AES-GCM and the attack did not work on them. A patchable scheme loads a small authenticated first design that decrypts the rest with a key from a PUF, so the decryption engine lives in the fabric and can be fixed. For devices already in the field only raise-the-bar measures remain: obfuscating the design, for which the paper cites an area budget of about 5% as realistic, and board-level tricks that reset the device and clear the BBRAM key when an attack pattern is seen. For a 7-series part already in the field, a designer should therefore treat the bitstream as readable by an attacker who has a configuration port.

<Quiz id="q7" />

## A last exercise {#last-exercise}

A paper reports that its new memory bounds checker "adds 11 kGE, only 3% overhead", and a second paper reports that its checker "uses 600 LUTs, 9% of a small core". Before you decide which is cheaper, list what you would need to know, and say which of the two numbers could be compared with our 7.1 kGE checker.

> [!SOLUTION] Show solution
>
> 1. For the first paper: the library and process (GE across processes is only approximate), the clock target and whether the area is before or after layout, and the baseline of the 3%. Since $11 / 0.03 \approx 367$ kGE, the baseline is far larger than a small core, so the 3% is probably an SoC-level figure.
> 2. For the second paper: the FPGA family (LUT6 or LUT4), the tool, and what the 9% is relative to. LUTs cannot be converted to GE.
> 3. Only the first number, in kGE, is in the same unit as our bounds checker, and only roughly, unless it comes from FreePDK45 with a comparable mapping. The second must be compared with our 373 LUTs on the 7-series, and only if the paper used a 7-series device and the same synthesis tool.

The [next chapter](/measuring-performance-overhead) turns from area to time: how to measure the cycles a defence costs, and how to report the overhead honestly.

## Sources {#sources}

- S. Riedel, M. van der Maas, J. Thomson, A. Kurth and P. Vogel, "Area Comparison of CHERIoT and PMP in Ibex", arXiv preprint 2505.08541, 2025.
- S. Amar et al., "CHERIoT: Complete Memory Safety for Embedded Devices", MICRO 2023.
- M. Ender, A. Moradi and C. Paar, "The Unpatchable Silicon: A Full Break of the Bitstream Encryption of Xilinx 7-Series FPGAs", USENIX Security 2020.
- AMD, *Zynq 7000 SoC Technical Reference Manual* (UG585); *7 Series FPGAs Configurable Logic Block User Guide* (UG474); *Vivado Design Suite User Guide: Design Flows Overview* (UG892).
- Gowin Semiconductor, Arora V product information.
- mflowgen FreePDK45 kit with the Nangate Open Cell Library; Yosys manual (`synth`, `abc`, `stat`, `synth_xilinx`, `synth_gowin`).
