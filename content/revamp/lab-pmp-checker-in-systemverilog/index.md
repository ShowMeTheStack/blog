---
title: "Lab: A PMP Checker in SystemVerilog, Verified with Verilator Against a Golden Model"
slug: "lab-pmp-checker-in-systemverilog"
date: "2026-12-23"
updated: "2026-12-23"
description: "Build an 8-entry RISC-V PMP unit in SystemVerilog, test it against an independent Python model of the specification with directed and random vectors, plant two bugs to see which tests catch them, and measure its size with Yosys."
tags: [hardware-security, riscv, pmp, systemverilog, verilator, yosys, verification, golden-model]
series: "hardware-security"
series_order: 33
teaches: [hws-pmp-checker-rtl, hws-pmp-checker-priority-encoder, hws-random-vector-campaign, hws-planted-bug-detection]
mentions: [hws-golden-model-testing, hws-verilator-flow, hws-yosys-stat, hws-pmp-partial-match-rule]
prerequisites: [lab-pmp-model-and-qemu, verilator-and-iverilog-for-security-labs]
merged_from: []
---

The rules of RISC-V physical memory protection (PMP) fill about five pages of the privileged specification. In a processor, every one of those rules becomes an address comparison, a bit mask or a choice of which entry wins, and a mistake in any of them is a hole in the isolation that firmware builds on top. In this lab you write a PMP unit in SystemVerilog, test it against an independent Python model of the specification, and then check the tests themselves by planting bugs and counting how many vectors notice.

The previous lab wrote a [PMP model in Python and checked it against QEMU](/lab-pmp-model-and-qemu). Here the same rules become hardware. You should know the PMP encodings from [the RISC-V PMP chapter](/riscv-pmp), the security rules (priority, partial matches, locking) from [PMP as a security boundary](/pmp-as-a-security-boundary), and how Verilator turns a design into a C++ model from [the Verilator and Icarus lab chapter](/verilator-and-iverilog-for-security-labs).

## What the unit must decide {#what-it-decides}

A PMP unit sits beside every memory port of a hart and answers one question per access: may this access go ahead?

The access is described by four inputs. The address is a 34-bit physical byte address, because on RV32 the PMP registers cover a 34-bit physical address space. The size is 1, 2, 4 or 8 bytes (an 8-byte access on RV32 comes from `FLD` or `FSD` in the D extension). The type is read, write or execute. The mode is M or U; our unit treats S like U, since the rules for S and U are the same. The outputs are `allow` and `hit`, the index of the entry that decided, with 31 meaning that no entry matched. The `hit` output is not part of the architecture; it is there so that the tests can see which entry the logic chose.

Each entry $i$ has an 8-bit configuration byte `pmpcfg[i]` and a 32-bit address register `pmpaddr[i]`. The address register holds bits 33 to 2 of a physical address, so it counts 4-byte words: `pmpaddr = 0x400` names byte address `0x1000`. The configuration byte has these fields.

| Bits | Field | Meaning |
|---|---|---|
| 0, 1, 2 | R, W, X | read, write and execute allowed; R=0 with W=1 is reserved |
| 4:3 | A | 0 OFF, 1 TOR (top of range), 2 NA4 (one 4-byte word), 3 NAPOT (aligned power of two, at least 8 bytes) |
| 6:5 | | reserved, read as zero |
| 7 | L | lock: the entry ignores writes until reset, and its R, W and X bits also bind M-mode |

The decision follows five rules from the specification, which the [security-boundary chapter](/pmp-as-a-security-boundary) explains in full.

1. The lowest-numbered entry that matches any byte of the access decides it.
2. That entry must match every byte of the access, or the access fails whatever the permission bits say. This is the [partial-match rule](/pmp-as-a-security-boundary).
3. If the deciding entry has L clear and the mode is M, the access succeeds.
4. Otherwise the R, W or X bit for the access type decides.
5. If no entry matches, an M-mode access succeeds and an S- or U-mode access fails, provided at least one entry is implemented.

![A block diagram of the PMP unit. A clocked register block holding cfg and addr for each entry feeds a region decode that turns each entry into a byte interval from lo to hi. Match units compare that interval with the access interval from s to e and produce touches and covers signals per entry. A priority stage picks the lowest entry that touches the access, and a decision stage combines covers, the lock bit, the mode and the permission bit into allow.](figures/checker-block.svg)
*Figure 1. The PMP unit. Only the register block is clocked; everything below it is combinational, so a check settles within one cycle.*

In Figure 1, the register block stores the entries and enforces the lock rules on writes. Everything below it is combinational: its outputs depend only on its present inputs, with no clock between the access and the answer. The decode, match and priority stages find the deciding entry, and the last stage applies rules 2 to 5.

## Regions as byte intervals {#byte-intervals}

The specification speaks about bytes: an entry matches a byte, and the access must have all its bytes matched. A direct translation would test every byte of the access against every entry, which for an 8-byte access and 8 entries is 64 parallel tests. There is a cheaper way. Every PMP region is one contiguous range of bytes, so the design turns each enabled entry into a half-open interval $[\mathit{lo}_i, \mathit{hi}_i)$ and the access into $[s, e)$ with $e = s + \mathit{size}$. Two facts then replace the byte loop.

$$
\begin{aligned}
\text{touches}_i &= (s < \mathit{hi}_i) \wedge (e > \mathit{lo}_i)\\
\text{covers}_i &= (s \ge \mathit{lo}_i) \wedge (e \le \mathit{hi}_i)
\end{aligned}
$$

The first says that the two intervals overlap in at least one byte; the second says that the access lies entirely inside the region. An entry that touches the access without covering it is a partial match. Each entry therefore needs four comparators against the access, whatever the access size.

The intervals come from the A field. For TOR, entry $i$ covers word addresses from `pmpaddr[i-1]` up to, but not including, `pmpaddr[i]`, whatever mode entry $i-1$ has; entry 0 uses zero as its bottom, and a TOR entry whose bottom is not below its top matches nothing. For NA4 the interval is the one word at `pmpaddr[i]`. For NAPOT the low bits of `pmpaddr` encode the size: a value ending in a 0 is an 8-byte region, one ending in `01` a 16-byte region, and in general $t$ trailing ones give a region of $2^{t+3}$ bytes.

Counting trailing ones looks like a loop, but hardware can do it with one adder. Adding 1 to a word $w$ turns its $t$ trailing ones into zeros and the first zero above them into a one. So $w \oplus (w+1)$, the bitwise XOR of $w$ and $w+1$, has exactly $t+1$ ones at the bottom: precisely the bits that encode the size. Clearing those bits from $w$ gives the base, and the mask plus one is the size in words.

![The NAPOT decode for pmpaddr 0x5FF shown bit by bit: the word w, w plus 1, their XOR with ten low ones, and the base word 0x400, which is byte address 0x1000, with a size of 0x400 words, 4096 bytes.](figures/napot-decode.svg)
*Figure 2. Decoding the NAPOT value `0x5FF` with one adder and one XOR. The nine trailing ones of $w$ become ten ones in the mask.*

In Figure 2, `pmpaddr = 0x5FF` has nine trailing ones, so the region is $2^{9+3} = 4096$ bytes. The XOR gives the mask `0x3FF`; the base word is `0x5FF & ~0x3FF = 0x400`, which is byte address `0x1000`, and the size is `0x3FF + 1 = 0x400` words, again 4096 bytes. The region is $[\texttt{0x1000}, \texttt{0x2000})$. Here is the decode in SystemVerilog, inside an `always_comb` block that loops over the entries.

```verilog id="rtl-decode"
      w    = {2'b0, addr[i]};
      ones = w ^ (w + 34'd1);            // trailing ones of w, plus one more bit
      unique case (cfg[i][4:3])
        TOR:   begin lo[i] = (i == 0) ? '0 : {2'b0, addr[i-1], 2'b00};
                     hi[i] = {w, 2'b00}; end
        NA4:   begin lo[i] = {w, 2'b00}; hi[i] = lo[i] + 36'd4; end
        NAPOT: begin lo[i] = {w & ~ones, 2'b00};
                     hi[i] = lo[i] + {ones + 34'd1, 2'b00}; end
        default: begin lo[i] = '0; hi[i] = '0; end
      endcase
      on[i] = (cfg[i][4:3] != OFF) && (lo[i] < hi[i]);
```

The braces join bit vectors, so `{w, 2'b00}` multiplies a word address by 4. The interval bounds are 36 bits wide for a reason that is easy to miss. With `pmpaddr` all ones, a NAPOT entry has 32 trailing ones and covers $2^{35}$ bytes, the whole 34-bit space and more. Its top, $2^{35}$, needs bit 35, so 34 or 35 bits would wrap it to zero and the largest region would match nothing. The access end $e$ is widened to 36 bits as well, because an access in the last bytes of the address space ends at $2^{34}$, beyond 34 bits, and is compared with the 36-bit bounds.

> [!DEEPER] Going deeper: the one region TOR cannot describe
> A TOR top is a 32-bit word address, so the highest top it can express is word $2^{32} - 1$, byte $2^{34} - 4$. The uppermost word of the 34-bit space can therefore never be inside a TOR region, because the rule $y < \texttt{pmpaddr}_i$ excludes it; a NAPOT entry with `pmpaddr` all ones covers it instead. Our 36-bit arithmetic handles this correctly without a special case: for TOR, `hi` is at most $2^{34} - 4$, and only NAPOT can reach beyond it.

<Quiz id="q1" />

## Lock rules as write enables {#lock-logic}

The lock bit is the one rule that lives in the clocked part. A locked entry ignores writes to its own `pmpcfg` and `pmpaddr`, and a locked TOR entry also protects `pmpaddr[i-1]`, because that register is its bottom. In hardware, both rules become a write enable: the register is written only when it is not frozen.

```verilog id="rtl-regs"
  logic [N-1:0] frozen;                  // pmpaddr[i] ignores writes
  always_comb
    for (int i = 0; i < N; i++)
`ifdef BUG_TORLOCK
      frozen[i] = cfg[i][7];
`else
      frozen[i] = cfg[i][7] || (i + 1 < N && cfg[(i+1) % N][7]
                                          && cfg[(i+1) % N][4:3] == TOR);
`endif

  always_ff @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
      for (int i = 0; i < N; i++) begin cfg[i] <= '0; addr[i] <= '0; end
    end else if (we && int'(widx) < N) begin
      if (!we_is_addr && !cfg[widx[IW-1:0]][7])
        cfg[widx[IW-1:0]] <= wdata[7:0] & 8'h9F;   // bits 6:5 read as zero
      if (we_is_addr && !frozen[widx[IW-1:0]])
        addr[widx[IW-1:0]] <= wdata;
    end
  end
```

The `ifdef BUG_TORLOCK` branch is a planted bug that the tests must find later: it forgets the second half of the rule. The mask `8'h9F` keeps bit 7 and bits 4 to 0 and clears bits 6 and 5, so each entry stores 6 configuration bits and 32 address bits. Real cores add one more write rule that this lab leaves out: with a grain $G \ge 1$, NA4 cannot be selected, and the low bits of `pmpaddr` read back as zeros or ones depending on the mode.

## The priority encoder {#priority-encoder}

Rule 1 says that the lowest-numbered entry that touches the access decides. In hardware this is a priority encoder: a circuit that takes one request bit per entry and reports the lowest index whose bit is set. Here the request bit of entry $i$ is $\text{on}_i \wedge \text{touches}_i$.

The decision block below writes the priority encoder as a loop that runs from the highest index down. Each iteration may overwrite `allow` and `hit`, so the last write, which comes from the lowest touching entry, is the one that remains. Before the loop, the outputs hold the no-match answer: `allow` equals the M-mode flag and `hit` is 31.

```verilog id="rtl-decide"
  always_comb begin
    allow = a_m;  hit = 5'd31;           // no match: only M succeeds
    full = 1'b0;  perm = 1'b0;
    for (int i = N - 1; i >= 0; i--) begin
      if (on[i] && s < hi[i] && e > lo[i]) begin   // touches some byte
        full = (s >= lo[i]) && (e <= hi[i]);       // covers every byte
`ifdef BUG_ANYBYTE
        full = 1'b1;
`endif
        perm  = cfg[i][{1'b0, a_type}];            // R bit 0, W 1, X 2
        hit   = i[4:0];
        allow = full && ((a_m && !cfg[i][7]) || perm);
      end
    end
  end
```

The last line is rules 2 to 4 in one expression. An access that the deciding entry only partly covers has `full` at 0 and fails at once; an entry with L clear lets M-mode through; otherwise the permission bit picked by `a_type` decides. The other planted bug, `BUG_ANYBYTE`, sets `full` to 1 for every touching entry, which is exactly the mistake of checking only that some byte matches.

![The priority loop drawn as a chain of four multiplexers. The no-match default, allow equal to the M flag and hit 31, enters the multiplexer of entry 3 at the top. Each multiplexer passes its input down unless its entry touches the access, in which case it substitutes that entry's own result. Entry 0's multiplexer is last and drives the outputs, so the lowest touching entry wins.](figures/priority-chain.svg)
*Figure 3. What the loop synthesises to, for four entries: a chain of multiplexers. The last one in the chain, entry 0, has the final say.*

Figure 3 shows what a synthesis tool builds from that loop: a chain of 2-to-1 multiplexers, one per entry, with entry 0 nearest the output. The chain is correct, but its depth grows with $N$, so a 16-entry unit has 16 multiplexers in a row on its critical path. A designer who needs speed writes the encoder in a parallel form instead. Entry $i$ wins when it requests and no lower entry does:

$$
\text{win}_i = r_i \wedge \neg (r_0 \vee r_1 \vee \dots \vee r_{i-1})
$$

The prefix ORs can be computed as a tree in about $\log_2 N$ levels, after which the winner's result is selected with an AND-OR of one-hot signals. Both forms compute the same function; they differ only in delay and area. Ibex, which we look at [below](#real-cores), uses a third form: a forward loop with a `matched` flag, which describes the same chain in the other direction.

<details>
<summary>Full program: pmp_check.sv</summary>

```verilog id="rtl-full"
// pmp_check.sv: an RV32 PMP unit with N entries, granularity G = 0, no Smepmp.
// Registers pmpcfg[i] and pmpaddr[i] with the lock rules, and a combinational
// checker: OFF/TOR/NA4/NAPOT matching, lowest-index priority, the all-bytes
// rule and the M/U decision. Physical addresses are 34 bits.
// Planted bugs for the test campaign:
//   BUG_ANYBYTE  an entry that matches some bytes of the access counts as full
//   BUG_TORLOCK  a locked TOR entry does not freeze the pmpaddr below it
module pmp_check #(parameter int N = 8) (
  input  logic        clk, rst_n,
  input  logic        we, we_is_addr,   // CSR write port (M-mode software)
  input  logic [3:0]  widx,
  input  logic [31:0] wdata,
  input  logic [3:0]  ridx,             // read-back port
  output logic [7:0]  rcfg,
  output logic [31:0] raddr,
  input  logic [33:0] a_addr,           // the access: byte address,
  input  logic [3:0]  a_size,           // 1, 2, 4 or 8 bytes,
  input  logic [1:0]  a_type,           // 0 read, 1 write, 2 execute,
  input  logic        a_m,              // 1 M-mode, 0 U-mode
  output logic        allow,
  output logic [4:0]  hit               // deciding entry, 31 = none
);
  localparam logic [1:0] OFF = 2'd0, TOR = 2'd1, NA4 = 2'd2, NAPOT = 2'd3;
  localparam int IW = $clog2(N);
  logic [7:0]  cfg  [N];
  logic [31:0] addr [N];

  // ---------------- registers and the lock rules ----------------
  logic [N-1:0] frozen;                  // pmpaddr[i] ignores writes
  always_comb
    for (int i = 0; i < N; i++)
`ifdef BUG_TORLOCK
      frozen[i] = cfg[i][7];
`else
      frozen[i] = cfg[i][7] || (i + 1 < N && cfg[(i+1) % N][7]
                                          && cfg[(i+1) % N][4:3] == TOR);
`endif

  always_ff @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
      for (int i = 0; i < N; i++) begin cfg[i] <= '0; addr[i] <= '0; end
    end else if (we && int'(widx) < N) begin
      if (!we_is_addr && !cfg[widx[IW-1:0]][7])
        cfg[widx[IW-1:0]] <= wdata[7:0] & 8'h9F;   // bits 6:5 read as zero
      if (we_is_addr && !frozen[widx[IW-1:0]])
        addr[widx[IW-1:0]] <= wdata;
    end
  end
  assign rcfg  = (int'(ridx) < N) ? cfg[ridx[IW-1:0]]  : '0;
  assign raddr = (int'(ridx) < N) ? addr[ridx[IW-1:0]] : '0;

  // ---------------- region decode: entry i covers bytes [lo, hi) ----------------
  logic [35:0] lo [N], hi [N];           // 36 bits: the largest NAPOT ends at 2^35
  logic        on [N];
  logic [33:0] w, ones;
  always_comb begin
    for (int i = 0; i < N; i++) begin
      w    = {2'b0, addr[i]};
      ones = w ^ (w + 34'd1);            // trailing ones of w, plus one more bit
      unique case (cfg[i][4:3])
        TOR:   begin lo[i] = (i == 0) ? '0 : {2'b0, addr[i-1], 2'b00};
                     hi[i] = {w, 2'b00}; end
        NA4:   begin lo[i] = {w, 2'b00}; hi[i] = lo[i] + 36'd4; end
        NAPOT: begin lo[i] = {w & ~ones, 2'b00};
                     hi[i] = lo[i] + {ones + 34'd1, 2'b00}; end
        default: begin lo[i] = '0; hi[i] = '0; end
      endcase
      on[i] = (cfg[i][4:3] != OFF) && (lo[i] < hi[i]);
    end
  end

  // ---------------- decision: the lowest-numbered touching entry wins ----------------
  logic [35:0] s, e;
  assign s = {2'b0, a_addr};
  assign e = s + {32'd0, a_size};        // one past the last byte

  logic full, perm;
  always_comb begin
    allow = a_m;  hit = 5'd31;           // no match: only M succeeds
    full = 1'b0;  perm = 1'b0;
    for (int i = N - 1; i >= 0; i--) begin
      if (on[i] && s < hi[i] && e > lo[i]) begin   // touches some byte
        full = (s >= lo[i]) && (e <= hi[i]);       // covers every byte
`ifdef BUG_ANYBYTE
        full = 1'b1;
`endif
        perm  = cfg[i][{1'b0, a_type}];            // R bit 0, W 1, X 2
        hit   = i[4:0];
        allow = full && ((a_m && !cfg[i][7]) || perm);
      end
    end
  end
endmodule
```

</details>

<Quiz id="q2" />

## The golden model and the testbench {#golden-model}

A design is tested by comparing it with something trusted. In hardware verification that reference is called a golden model, and the [Verilator chapter](/verilator-and-iverilog-for-security-labs) introduced the pattern. The model is only useful if it is independent of the design: a model that copies the RTL's interval trick would copy its mistakes too. Our model therefore follows the specification word for word and tests bytes one at a time.

```python id="ref-check"
    def check(self, addr, size, typ, m_mode):
        """typ 0 read, 1 write, 2 execute -> (allow, hit, reason)"""
        for i in range(self.n):              # lowest-numbered entry first
            hits = sum(self.match_byte(i, b) for b in range(addr, addr + size))
            if hits == 0:
                continue                     # entry i touches no byte
            if hits < size:
                return 0, i, "partial"       # some bytes only: fails
            if m_mode and not self.locked(i):
                return 1, i, "M-unlocked"
            perm = (self.cfg[i] >> typ) & 1
            return perm, i, "full-allow" if perm else "full-deny"
        return (1, 31, "none-M") if m_mode else (0, 31, "none-U")
```

The helper `match_byte(i, b)` applies the TOR inequality or the NAPOT mask to the word address $b \gg 2$ (the byte address shifted right by two places). For NAPOT it counts trailing ones in a plain loop, which is the obvious reading of the specification's table and shares nothing with the XOR trick. The model also returns a reason, which the campaign uses to measure what the tests exercised.

The model writes its predictions into a vector file with four kinds of line, all numbers in hexadecimal: `R` resets the unit; `C i value readback` writes `pmpcfg[i]` and gives the value the model expects to read back; `A i value readback` does the same for `pmpaddr[i]`; and `K addr size type m allow hit` checks one access and gives the expected outputs. Because writes carry their expected read-back, the lock rules are tested as carefully as the checks.

The testbench is a short C++ program around the class that Verilator generates. A CSR write is one clock edge, followed by a read-back; a check needs no clock at all, because the check logic is combinational, so the testbench sets the inputs and calls `eval()` once.

```cpp id="tb-check"
      if (scanf("%lx %lx %lx %lx %lx %lx", &a, &sz, &ty, &m, &ea, &eh) != 6) break;
      t->a_addr = a; t->a_size = sz; t->a_type = ty; t->a_m = m; t->eval();
      n++;
      bool ok = t->allow == ea && t->hit == eh;
      if (!ok) bad++;
```

![The test flow. The golden model in Python feeds a vector generator with a fixed seed, which writes the worked example and the random campaign as vector files with expected results. A C++ testbench reads a vector file, drives the Verilated model of the SystemVerilog design, compares every read-back and every allow and hit pair, and prints the mismatch count. The same SystemVerilog built with BUG_ANYBYTE or BUG_TORLOCK defined gives two buggy models that run on the same vectors.](figures/harness.svg)
*Figure 4. One testbench and one set of vectors drive three builds, so any difference in the mismatch count comes from the design.*

<details>
<summary>Full program: tb.cpp</summary>

```cpp id="tb-full"
// tb.cpp: Verilator testbench for pmp_check.sv.
// Reads vectors made by the golden model from standard input, drives the
// Verilated model, and compares every read-back and every allow/hit pair.
// Usage: ./sim [-v] < vectors.txt   (exit status 1 if anything differs)
#include "Vpmp_check.h"
#include "verilated.h"
#include <cstdio>
#include <cstring>

static Vpmp_check* t;
static void tick() { t->clk = 0; t->eval(); t->clk = 1; t->eval(); }

int main(int argc, char** argv) {
  VerilatedContext ctx;
  t = new Vpmp_check{&ctx};
  bool verbose = argc > 1 && !strcmp(argv[1], "-v");
  char op;
  unsigned long n = 0, bad = 0, i, v, exp, a, sz, ty, m, ea, eh;
  t->rst_n = 1; t->we = 0; t->eval();
  while (scanf(" %c", &op) == 1) {
    if (op == 'R') {                                   // asynchronous reset
      t->rst_n = 0; t->eval(); t->rst_n = 1; t->eval();
    } else if (op == 'C' || op == 'A') {               // CSR write, then read back
      if (scanf("%lx %lx %lx", &i, &v, &exp) != 3) break;
      t->we = 1; t->we_is_addr = (op == 'A'); t->widx = i; t->wdata = v;
      tick(); t->we = 0; t->ridx = i; t->eval();
      unsigned long got = (op == 'A') ? t->raddr : t->rcfg;
      n++; if (got != exp) bad++;
      if (verbose || (got != exp && bad <= 3))
        printf("%s %s%lu <= %lx, reads back %lx (model %lx)\n", got == exp ? "  " : "!!",
               op == 'A' ? "pmpaddr" : "pmpcfg", i, v, got, exp);
    } else if (op == 'K') {                            // check one access
      if (scanf("%lx %lx %lx %lx %lx %lx", &a, &sz, &ty, &m, &ea, &eh) != 6) break;
      t->a_addr = a; t->a_size = sz; t->a_type = ty; t->a_m = m; t->eval();
      n++;
      bool ok = t->allow == ea && t->hit == eh;
      if (!ok) bad++;
      if (verbose || (!ok && bad <= 3))
        printf("%s %c%c addr=%lx size=%lu -> %s hit=%d (model %s hit=%lu)\n",
               ok ? "  " : "!!", m ? 'M' : 'U', "RWX"[ty], a, sz,
               t->allow ? "ALLOW" : "DENY", t->hit, ea ? "ALLOW" : "DENY", eh);
    }
  }
  printf("compared %lu results, mismatches %lu\n", n, bad);
  t->final();
  delete t;
  return bad != 0;
}
```

</details>

## A worked example, traced through the logic {#worked-example}

A directed test with known answers comes first: it shows that the harness works and that you can predict the unit by hand. The example programs four entries. Decode them yourself first.

- Entry 0: `pmpaddr0 = 0x5FF`, `pmpcfg0 = 0x1D`, which is `0001 1101`: L=0, A=3 (NAPOT), X=1, W=0, R=1. As decoded above, the region is $[\texttt{0x1000}, \texttt{0x2000})$, readable and executable: a code region.
- Entry 1: `pmpaddr1 = 0x800`, `pmpcfg1 = 0x00` (OFF). It matches nothing, yet its address register is the bottom of entry 2.
- Entry 2: `pmpaddr2 = 0xC00`, `pmpcfg2 = 0x0B`: TOR with R and W. The region runs from word `0x800` to word `0xC00`, which is bytes $[\texttt{0x2000}, \texttt{0x3000})$: a data region.
- Entry 3: `pmpaddr3 = 0x40`, `pmpcfg3 = 0x93`, which is `1001 0011`: L=1, NA4, R and W. The region is the word at byte `0x100`, a device register, and because L is set the rules bind M-mode too.

![A memory map of the worked example, addresses growing upward. Entry 3 is a locked NA4 word at address 0x100, entry 0 is a NAPOT region from 0x1000 to 0x2000 with R and X. Entry 2 is a TOR region from 0x2000 to 0x3000 with R and W. An 8-byte read at 0x1FFC straddles the boundary at 0x2000, and address 0x5000 is matched by no entry. Entry 1 is OFF and only provides the bottom of entry 2.](figures/worked-map.svg)
*Figure 5. The worked example's memory map (not to scale). The red access straddles two regions.*

Ten accesses probe this map, and Table 1 lists what the specification requires for each. Mode and type are written together, so UR is a U-mode read and MX an M-mode instruction fetch.

| Access | Address | Size | Result | `hit` | Deciding rule |
|---|---|---|---|---|---|
| UR | `0x1100` | 4 | allow | 0 | R=1 |
| UW | `0x1100` | 4 | deny | 0 | W=0 |
| MW | `0x1100` | 4 | allow | 0 | M with L=0 |
| UW | `0x2FFC` | 4 | allow | 2 | W=1 |
| UR | `0x1FF8` | 8 | allow | 0 | all 8 bytes in entry 0 |
| UR | `0x1FFC` | 8 | deny | 0 | partial match |
| MW | `0x100` | 4 | allow | 3 | locked, W=1 |
| MX | `0x100` | 4 | deny | 3 | locked, X=0 |
| UR | `0x5000` | 4 | deny | 31 | no match, U |
| MR | `0x5000` | 4 | allow | 31 | no match, M |

*Table 1. The ten checks of the worked example.*

The sixth row is the specification's own partial-match example moved to a region edge, and it is worth tracing through the logic. The access covers bytes `0x1FFC` to `0x2003`, so $s = \texttt{0x1FFC}$ and $e = \texttt{0x2004}$. Entry 0 has $\mathit{hi}_0 = \texttt{0x2000}$: it touches the access because $s < \mathit{hi}_0$, but it does not cover it because $e > \mathit{hi}_0$. Entry 1 is off. Entry 2 also touches the access, since $e > \mathit{lo}_2 = \texttt{0x2000}$, and does not cover it either. Entry 3 lies far below. The priority encoder picks entry 0, the lowest touching entry, so `hit` is 0 and `full` is 0, and the access is denied. Entry 2 would allow the upper four bytes and entry 0 the lower four, but no single entry covers all eight, and a later entry never rescues an access that an earlier one decided.

After the checks, the example tries the lock rules: it writes zeros to the locked entry 3, then locks TOR entry 2 by writing `0x8B` to `pmpcfg2`, and finally tries to move entry 2's bottom by writing `0x700` to `pmpaddr1`. Here is the testbench's verbose run of the correct design.

```text output-of="pmp_example"
   pmpaddr0 <= 5ff, reads back 5ff (model 5ff)
   pmpcfg0 <= 1d, reads back 1d (model 1d)
   pmpaddr1 <= 800, reads back 800 (model 800)
   pmpcfg1 <= 0, reads back 0 (model 0)
   pmpaddr2 <= c00, reads back c00 (model c00)
   pmpcfg2 <= b, reads back b (model b)
   pmpaddr3 <= 40, reads back 40 (model 40)
   pmpcfg3 <= 93, reads back 93 (model 93)
   UR addr=1100 size=4 -> ALLOW hit=0 (model ALLOW hit=0)
   UW addr=1100 size=4 -> DENY hit=0 (model DENY hit=0)
   MW addr=1100 size=4 -> ALLOW hit=0 (model ALLOW hit=0)
   UW addr=2ffc size=4 -> ALLOW hit=2 (model ALLOW hit=2)
   UR addr=1ff8 size=8 -> ALLOW hit=0 (model ALLOW hit=0)
   UR addr=1ffc size=8 -> DENY hit=0 (model DENY hit=0)
   MW addr=100 size=4 -> ALLOW hit=3 (model ALLOW hit=3)
   MX addr=100 size=4 -> DENY hit=3 (model DENY hit=3)
   UR addr=5000 size=4 -> DENY hit=31 (model DENY hit=31)
   MR addr=5000 size=4 -> ALLOW hit=31 (model ALLOW hit=31)
   pmpcfg3 <= 0, reads back 93 (model 93)
   pmpaddr3 <= 0, reads back 40 (model 40)
   pmpcfg2 <= 8b, reads back 8b (model 8b)
   pmpaddr1 <= 700, reads back 800 (model 800)
compared 22 results, mismatches 0
```

The 22 compared results are 12 read-backs and 10 checks. The last four lines show the lock rules at work. Entry 3 ignores both writes. Locking entry 2 succeeds, because its L bit was still clear when the write arrived, and from then on `pmpaddr1` refuses the write even though entry 1 is OFF and has no lock of its own.

<Quiz id="q3" />

## A random campaign of 500 scenarios {#random-campaign}

Ten directed checks cannot cover the combinations of eight entries, four address-matching modes (OFF, TOR, NA4, NAPOT), a lock bit, two privilege modes and four access sizes. In a random campaign, a generator draws configurations and accesses at random, the golden model predicts every answer, and the design must agree with all of them. The generator is seeded, so the same seed always produces the same vectors and any failure can be replayed exactly.

Our campaign runs 500 scenarios with seed 2026. Each scenario resets the unit, makes 24 random CSR writes and then checks 40 random accesses. Purely uniform random values would rarely produce the interesting cases, so the generator is biased in five ways.

- A configuration write picks the matching mode TOR or NAPOT with probability 2 in 6 each and OFF or NA4 with 1 in 6 each, sets L with probability 5%, and never writes the reserved combination R=0, W=1, whose legal handling this lab does not model.
- Most address writes land in a 4 KiB window at `0x1000`, so that regions overlap and compete, with 0 to 6 trailing ones so that NAPOT entries of 8 to 512 bytes appear. Writes that are extreme values (`0`, `0x7FFFFFFF`, `0xFFFFFFFF`) make up 5%.
- Half of the accesses are aimed at a region edge: the generator asks the model where some entry's region starts or ends and adds an offset from $-8$ to $+8$ bytes. These are the accesses that can straddle an edge.
- 80% of accesses are aligned to their size, as most real accesses are; the rest are misaligned.
- 3% of accesses go anywhere in the 34-bit address space.

The 500 scenarios give 12,000 writes and 20,000 checks, so the testbench compares 32,000 results. For the correct design the testbench reports `compared 32000 results, mismatches 0`.

Agreement is only as convincing as the cases it covers, so the generator also counts how the golden model classified each check. This is functional coverage: a record of which behaviours the tests actually exercised.

| Outcome of a check | Count |
|---|---|
| no match, M-mode (allow) | 4,682 |
| no match, U-mode (deny) | 4,740 |
| M-mode, deciding entry has L clear (allow) | 4,735 |
| all bytes matched, permission set (allow) | 2,840 |
| all bytes matched, permission clear (deny) | 2,577 |
| partial match (deny) | 426 |

*Table 2. How the golden model classified the 20,000 random checks.*

![A horizontal bar chart of the six outcome classes of the random campaign with their counts. The partial-match bar is by far the shortest.](figures/coverage.svg)
*Figure 6. The campaign's coverage. Partial matches, the rule most likely to be implemented wrongly, are the rarest outcome.*

Every rule was exercised many times, and the deciding entries were in TOR mode 7,153 times, NAPOT 2,921 times and NA4 504 times. The weak spot is visible in Figure 6. Only 426 checks, about 2.1% of the total, were partial matches, even though half of all accesses were aimed at edges. Without that aiming there would be far fewer, and the next section shows why that number matters.

<details>
<summary>Full program: the golden model</summary>

```python id="ref-full"
"""pmp_ref.py: golden model of RV32 PMP (RISC-V privileged specification,
physical memory protection), granularity G = 0, no Smepmp.

Written byte by byte from the rules in the specification, on purpose unlike
the RTL (which compares byte intervals), so that the two are independent."""
OFF, TOR, NA4, NAPOT = 0, 1, 2, 3


class PMP:
    def __init__(self, n=8):
        self.n = n
        self.reset()

    def reset(self):
        self.cfg = [0] * self.n
        self.addr = [0] * self.n

    def locked(self, i):
        return (self.cfg[i] >> 7) & 1

    def mode(self, i):
        return (self.cfg[i] >> 3) & 3

    # CSR writes with the lock rules; each returns the value read back
    def write_cfg(self, i, v):
        if not self.locked(i):
            self.cfg[i] = v & 0x9F           # bits 6:5 read as zero
        return self.cfg[i]

    def addr_frozen(self, i):
        nxt = i + 1 < self.n and self.locked(i + 1) and self.mode(i + 1) == TOR
        return self.locked(i) or nxt

    def write_addr(self, i, v):
        if not self.addr_frozen(i):
            self.addr[i] = v & 0xFFFFFFFF
        return self.addr[i]

    # does entry i match byte address b?
    def match_byte(self, i, b):
        y = b >> 2                           # pmpaddr holds address bits 33:2
        m, a = self.mode(i), self.addr[i]
        if m == TOR:
            lo = self.addr[i - 1] if i > 0 else 0
            return lo <= y < a
        if m == NA4:
            return y == a
        if m == NAPOT:
            t = 0                            # count the trailing ones
            while t < 32 and (a >> t) & 1:
                t += 1
            mask = (1 << (t + 1)) - 1        # the low t+1 bits encode the size
            return (y & ~mask) == (a & ~mask)
        return False

    def check(self, addr, size, typ, m_mode):
        """typ 0 read, 1 write, 2 execute -> (allow, hit, reason)"""
        for i in range(self.n):              # lowest-numbered entry first
            hits = sum(self.match_byte(i, b) for b in range(addr, addr + size))
            if hits == 0:
                continue                     # entry i touches no byte
            if hits < size:
                return 0, i, "partial"       # some bytes only: fails
            if m_mode and not self.locked(i):
                return 1, i, "M-unlocked"
            perm = (self.cfg[i] >> typ) & 1
            return perm, i, "full-allow" if perm else "full-deny"
        return (1, 31, "none-M") if m_mode else (0, 31, "none-U")
```

</details>

<details>
<summary>Full program: the vector generator</summary>

```python id="campaign-full"
"""campaign.py: test vectors for pmp_check.sv from the golden model pmp_ref.py.

Writes example.txt (the worked example) and vectors.txt (the random campaign),
prints the coverage tally, replays the vectors through two planted-bug models
to predict what the buggy RTL builds must report, and draws coverage.svg.
Vector lines (numbers in hex):
  R                         reset
  C i value readback        write pmpcfg i, expect the read-back
  A i value readback        write pmpaddr i, expect the read-back
  K addr size type m allow hit   check one access (type 0 R, 1 W, 2 X; m 1 = M)
"""
import hashlib
import random
from collections import Counter
from pmp_ref import PMP, OFF, TOR, NA4, NAPOT

N, SEED, SCENARIOS, WRITES, ACCESSES = 8, 2026, 500, 24, 40


class Vectors:
    def __init__(self, model):
        self.p, self.out, self.tally = model, [], Counter()

    def reset(self):
        self.p.reset()
        self.out.append("R")

    def cfg(self, i, v):
        self.out.append("C %x %x %x" % (i, v, self.p.write_cfg(i, v)))

    def addr(self, i, v):
        self.out.append("A %x %x %x" % (i, v, self.p.write_addr(i, v)))

    def check(self, a, size, typ, m):
        allow, hit, why = self.p.check(a, size, typ, m)
        self.tally[why] += 1
        if hit != 31:
            self.tally["mode-" + ["OFF", "TOR", "NA4", "NAPOT"][self.p.mode(hit)]] += 1
        self.out.append("K %x %x %x %x %x %x" % (a, size, typ, m, allow, hit))


def example():
    v = Vectors(PMP(N))
    v.reset()
    v.addr(0, 0x5FF); v.cfg(0, 0x1D)    # NAPOT 4 KiB at 0x1000: R, X
    v.addr(1, 0x800); v.cfg(1, 0x00)    # OFF: only the bottom of entry 2
    v.addr(2, 0xC00); v.cfg(2, 0x0B)    # TOR [0x2000, 0x3000): R, W
    v.addr(3, 0x040); v.cfg(3, 0x93)    # NA4 at 0x100: R, W, locked
    for a, size, typ, m in [(0x1100, 4, 0, 0), (0x1100, 4, 1, 0), (0x1100, 4, 1, 1),
                            (0x2FFC, 4, 1, 0), (0x1FF8, 8, 0, 0), (0x1FFC, 8, 0, 0),
                            (0x100, 4, 1, 1), (0x100, 4, 2, 1),
                            (0x5000, 4, 0, 0), (0x5000, 4, 0, 1)]:
        v.check(a, size, typ, m)
    v.cfg(3, 0x00); v.addr(3, 0x000)    # entry 3 is locked: both ignored
    v.cfg(2, 0x8B); v.addr(1, 0x700)    # lock TOR entry 2, then move its bottom
    return v


def rand_cfg(rng):
    rwx = rng.choice([0, 1, 3, 4, 5, 7])                 # never R=0, W=1
    a = rng.choice([OFF, TOR, TOR, NA4, NAPOT, NAPOT])
    lock = 1 if rng.random() < 0.05 else 0
    return (lock << 7) | (a << 3) | rwx


def rand_addr(rng):
    if rng.random() < 0.05:
        return rng.choice([0, 0xFFFFFFFF, 0x7FFFFFFF])  # extreme values
    word = 0x400 + rng.randrange(0x400)                  # bytes 0x1000-0x1FFF
    k = rng.randrange(7)                                 # NAPOT: k trailing ones
    return ((word >> (k + 1)) << (k + 1)) | ((1 << k) - 1)


def edges(p, i):
    """byte addresses where entry i's region starts or ends"""
    a, m = p.addr[i], p.mode(i)
    if m == NAPOT:
        size = (a ^ (a + 1)) + 1                         # in words
        base = a & ~(size - 1)
        return [base << 2, (base + size) << 2]
    if m == TOR:
        return [(p.addr[i - 1] << 2) if i else 0, a << 2]
    return [a << 2, (a << 2) + 4]                        # NA4, and OFF as a TOR bottom


def campaign(small_aligned=False):
    rng, v = random.Random(SEED), Vectors(PMP(N))
    for _ in range(SCENARIOS):
        v.reset()
        for _ in range(WRITES):
            i = rng.randrange(N)
            if rng.random() < 0.5:
                v.cfg(i, rand_cfg(rng))
            else:
                v.addr(i, rand_addr(rng))
        for _ in range(ACCESSES):
            size = rng.choice([1, 2, 4] if small_aligned else [1, 2, 4, 8])
            if rng.random() < 0.5:                       # aim at a region edge
                a = rng.choice(edges(v.p, rng.randrange(N))) + rng.randrange(-8, 9)
            else:
                a = 0x1000 + rng.randrange(0x1000)
            if rng.random() < 0.8:
                a &= ~(size - 1)                         # mostly aligned
            if rng.random() < 0.03:
                a = rng.randrange(1 << 34)               # anywhere
            a = max(0, min(a, (1 << 34) - 8))
            if small_aligned:
                a &= ~(size - 1)                         # every access aligned
            v.check(a, size, rng.randrange(3), rng.randrange(2))
    return v


class AnyByte(PMP):            # planted bug 1: a partial match counts as full
    def check(self, addr, size, typ, m_mode):
        allow, hit, why = super().check(addr, size, typ, m_mode)
        if why == "partial":
            allow = int((m_mode and not self.locked(hit)) or (self.cfg[hit] >> typ) & 1)
        return allow, hit, why


class TorLock(PMP):            # planted bug 2: a locked TOR entry does not freeze its bottom
    def addr_frozen(self, i):
        return self.locked(i)


def replay(lines, p):
    """mismatches a model would report against the expected values in the vectors"""
    bad = 0
    for f in (ln.split() for ln in lines):
        x = [int(t, 16) for t in f[1:]]
        if f[0] == "R":
            p.reset()
        elif f[0] == "C":
            bad += p.write_cfg(x[0], x[1]) != x[2]
        elif f[0] == "A":
            bad += p.write_addr(x[0], x[1]) != x[2]
        else:
            allow, hit, _ = p.check(*x[:4])
            bad += (allow, hit) != (x[4], x[5])
    return bad


def svg(t):
    rows = [("no match, M-mode", t["none-M"]), ("no match, U-mode", t["none-U"]),
            ("M-mode, L clear", t["M-unlocked"]), ("covered, bit set", t["full-allow"]),
            ("covered, bit clear", t["full-deny"]), ("partial match", t["partial"])]
    top = max(c for _, c in rows)
    s = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 500 330" font-family="Helvetica, Arial, sans-serif">',
         '<title>How the golden model classified the campaign checks</title>',
         '<desc>Horizontal bars, one per outcome class, with the number of checks in each class.</desc>',
         '<rect id="background" x="0" y="0" width="500" height="330" fill="#ffffff"/>']
    for k, (name, c) in enumerate(rows):
        w = round(220 * c / top)
        colour = "#c0392b" if name.startswith("partial") else "#2e6da4"
        s.append('<rect x="176" y="%d" width="%d" height="26" fill="%s"/>' % (44 + 46 * k, w, colour))
    for k, (name, c) in enumerate(rows):
        y, w = 44 + 46 * k, round(220 * c / top)
        s.append('<text x="168" y="%d" font-size="16" text-anchor="end" fill="#222">%s</text>' % (y + 19, name))
        s.append('<text x="%d" y="%d" font-size="16" fill="#222">%d</text>' % (184 + w, y + 19, c))
    s.append('<text x="250" y="26" font-size="16" text-anchor="middle" fill="#222">Checks per outcome, seed %d</text>' % SEED)
    s.append('</svg>')
    return "\n".join(s) + "\n"


def main():
    ex, camp = example(), campaign()
    for name, v in (("example.txt", ex), ("vectors.txt", camp)):
        text = "\n".join(v.out) + "\n"
        with open(name, "w") as f:
            f.write(text)
        print("%s lines %d sha256 %s" % (name, len(v.out), hashlib.sha256(text.encode()).hexdigest()))
    t = camp.tally
    writes = sum(1 for ln in camp.out if ln[0] in "CA")
    checks = sum(1 for ln in camp.out if ln[0] == "K")
    print("seed %d: %d scenarios, %d writes, %d checks, %d compared results"
          % (SEED, SCENARIOS, writes, checks, writes + checks))
    for k in sorted(t):
        print("%-12s %6d" % (k, t[k]))
    granted = replay(camp.out, AnyByte(N))
    print("partial matches %d, of which permissions alone would allow %d"
          % (t["partial"], granted))
    print("predicted mismatches: BUG_ANYBYTE %d, BUG_TORLOCK %d"
          % (granted, replay(camp.out, TorLock(N))))
    print("aligned 1/2/4-byte campaign: partial matches %d" % campaign(True).tally["partial"])
    with open("coverage.svg", "w") as f:
        f.write(svg(t))


if __name__ == "__main__":
    main()
```

</details>

## Planting bugs to test the tests {#planted-bugs}

Zero mismatches says that the design and the model agree on these vectors. It does not say that the vectors would have caught a mistake. The standard way to measure that is to plant one: change the design in a small, realistic way, run the same vectors, and see whether any of them fails. A planted bug that the tests catch is said to be killed. This idea, applied systematically to many small changes, is called mutation testing, and the fraction of mutants killed is a measure of how good a test set is.

The first mutant, `BUG_ANYBYTE`, treats a partial match as a full one. You can construct a failing case by hand from the definition: you need an access that the deciding entry only partly covers, and whose permission bits would allow it. The sixth row of Table 1 is such a case. Entry 0 touches only half of the 8-byte read at `0x1FFC`, and entry 0 has R=1, so the mutant allows a read that the specification denies. A read of the same bytes from an entry with R=0 would be denied by both designs, and the bug would stay hidden.

On the 32,000 random results, the mutant reports this:

```text output-of="pmp_anybyte"
!! MW addr=1f38 size=8 -> ALLOW hit=4 (model DENY hit=4)
!! MR addr=3fffffff8 size=8 -> ALLOW hit=5 (model DENY hit=5)
!! MW addr=1250 size=8 -> ALLOW hit=1 (model DENY hit=1)
compared 32000 results, mismatches 312
```

The testbench prints the first three mismatches and the total. All three are 8-byte accesses, and so are 252 of the 312. That is no accident: an access of 1, 2 or 4 bytes that is aligned to its size lies inside one 4-byte word, and since every region boundary is a multiple of 4 bytes, such an access is either fully inside a region or fully outside it. Only misaligned accesses and 8-byte accesses can straddle a boundary.

The count can be predicted before the RTL runs. Replaying the vectors through a copy of the golden model with the same mistake gives 312 mismatches, the same number. Of the 426 partial matches in Table 2, 312 had permission bits (or M-mode with L clear) that would grant the access, and in the other 114 the deciding entry denies the access type anyway, so the mutant gives the correct answer by luck. The bug is caught, but by only 312 vectors out of 32,000, about 1%. A campaign without edge aiming, or with smaller accesses, might not have caught it at all.

The second mutant, `BUG_TORLOCK`, lets software move the bottom of a locked TOR region. This matters for security: the lock exists so that even compromised M-mode software cannot change the policy set at boot, and a movable bottom lets it shrink or stretch a locked region. The campaign kills this mutant too, with 314 mismatches, again exactly the number the mutated model predicts. Its first mismatch is a read-back: the design accepted a write to `pmpaddr0` that the model expected to be ignored, and later checks then disagree because the region boundaries differ. Writes with read-backs are what catch it; a testbench that compared only `allow` would have seen it later or not at all.

Suppose the generator produced only aligned accesses of 1, 2 or 4 bytes, and was otherwise unchanged. How many mismatches would the `BUG_ANYBYTE` build report?

> [!SOLUTION] Show solution
> 1. With $G = 0$, every region starts and ends on a multiple of 4 bytes: TOR and NA4 bounds are word addresses, and NAPOT regions are at least 8 bytes and aligned.
> 2. An aligned access of 1, 2 or 4 bytes lies inside one aligned 4-byte word. So for every entry, the access is either entirely inside the region or entirely outside it.
> 3. Hence no check is a partial match. Running the modified generator confirms it: its campaign contains 0 partial matches.
> 4. The mutant differs from the correct design only on partial matches, so it reports 0 mismatches. The tests would pass a design that violates the all-bytes rule.

<Quiz id="q4" />

## What the unit costs {#cost}

A PMP unit is not free, and its cost grows with the number of entries, which is why cores offer between 0 and 64 and integrators usually choose a small number. Yosys, an open synthesis tool, can turn the design into generic logic cells and count them, as the [synthesis chapter](/synthesis-cost-and-fpga-flows) shows. These are technology-independent logic gates and flip-flops such as `$_AND_`, `$_XOR_` and `$_DFFE_PN0P_` (a flip-flop with enable and asynchronous reset), counted before mapping to any real cell library.

| Entries $N$ | 4 | 8 | 16 |
|---|---|---|---|
| Cells | 7,400 | 14,896 | 29,641 |
| Flip-flops | 152 | 304 | 608 |

*Table 3. Size of the design from Yosys for three values of the parameter N.*

The flip-flop count is exactly 38 per entry: 32 address bits and the 6 configuration bits that are not forced to zero. The total grows almost exactly linearly, at about 1,853 cells per entry between 4 and 16 entries. Per entry, the design has the region decode with its adder, four 36-bit comparisons against the access, the check that the bottom is below the top, and one stage of the priority chain. A coarser grain shrinks this logic: with $G > 0$ the low address bits drop out of every comparison.

> [!REALRUN] On a real machine
> Yosys reports the cell types for the 8-entry design like this (an excerpt of its statistics):
>
> ```text id="yosys-n8"
>    Number of cells:              14896
>      $_ANDNOT_                    7265
>      $_DFFE_PN0P_                  304
>      $_OR_                        2403
>      $_XOR_                       2076
> ```
>
> Most cells are two-input AND-NOT, OR and XOR gates from the comparators and the adders; the 304 flip-flops are the entries' registers.

Generic cell counts show the trend but are not an area. Area is measured in gate equivalents (GE), the area of one two-input NAND gate in the target process, and published numbers exist for a production core. In a 2025 preprint, Riedel and colleagues at lowRISC synthesised Ibex for the open FreePDK45 process with a commercial tool. With 16 PMP regions and Smepmp, the PMP block alone was 17.5 kGE (thousands of NAND gate equivalents), comparable to the core's ALU, the CSR block grew from 7.4 to 13.7 kGE to hold the PMP registers, and the core as a whole grew from 57.3 to 81.4 kGE, an increase of 42%. Our unit models plain PMP with one check port, so the comparison is only indicative, but the lesson carries: for a small core, memory protection costs a large fraction of the core. The [PMP in practice chapter](/pmp-in-practice-reconfiguration-and-limits) puts these numbers next to the cost of reconfiguring the entries.

<Quiz id="q5" />

## Where real cores differ {#real-cores}

Our unit is a teaching model with four deliberate simplifications: grain $G = 0$, no Smepmp, one check port, and accesses that arrive as single operations of up to 8 bytes. Ibex, the open 32-bit core from lowRISC, makes different choices in each place, and its PMP module shows them. Here is its priority logic.

```verilog id="ibex-priority"
    // When MSECCFG.MMWP is set default deny always, otherwise allow for M-mode, deny for other
    // modes. Also deny unmatched for M-mode whe MSECCFG.MML is set and request type is EXEC.
    logic access_fail = csr_pmp_mseccfg_mmwp | (priv_mode != PRIV_LVL_M) |
                        (csr_pmp_mseccfg_mml && (pmp_req_type == PMP_ACC_EXEC));
    logic matched = 1'b0;

    // PMP entries are statically prioritized, from 0 to N-1
    // The lowest-numbered PMP entry which matches an address determines accessibility
    for (int r = 0; r < PMPNumRegions; r++) begin
      if (!matched && match_all[r]) begin
        access_fail = ~final_perm_check[r];
        matched = 1'b1;
      end
    end
    return access_fail;
```

Full function: [`access_fault_check`](https://github.com/lowRISC/ibex/blob/85b41d552f14f17c3ef7e45d49f92fa216289785/rtl/ibex_pmp.sv#L136-L150) in Ibex's `ibex_pmp.sv`.

The default before the loop is the no-match rule, extended by Smepmp: with the `mseccfg` bit MMWP set, even M-mode is denied when nothing matches, and with MML set, M-mode may not execute from unmatched memory. The [Smepmp chapter](/smepmp-machine-mode-lockdown) explains both. The loop is the priority encoder written forwards, with a `matched` flag instead of a reversed index.

The more surprising difference is what is missing. Ibex's PMP has no access size input and no partial-match logic at all. Its check takes only a word address, because Ibex's load-store unit splits any access that crosses a word boundary into two word requests, each checked on its own, and Ibex has no 8-byte data accesses. As we saw, an access that stays within one word can never be a partial match, so the logic would never fire. Instruction fetch gets two check channels, one for the fetch address and one for the address 2 bytes higher, because a 4-byte instruction can start halfway through a word. The specification allows exactly this: a misaligned access, or a store wider than XLEN such as `FSD` on RV32, may be split into several memory operations that are checked independently. The price is visible behaviour: one half of a split store may be written to memory while the other half faults.

Ibex differs in four more ways that a test plan must cover.

- The number of regions is a parameter from 1 to 16, default 4, and `PMPGranularity` sets the grain $G$. With $G > 0$, NA4 is treated as OFF and the comparators shrink.
- Smepmp is always included when PMP is enabled, so the permission logic has a second path for MML with the shared-region encodings.
- The data request is blocked when the check fails, because a read can have side effects on a device. A fetch request is not blocked; the error is recorded and acted on when the instruction would be used. Ibex's documentation therefore tells integrators to keep devices with read side effects off the instruction bus.
- In debug mode, accesses to the debug module's address range are always allowed, as the RISC-V debug specification requires.

<Quiz id="q6" />

## How you would prove it {#formal}

Random vectors sample the behaviour; they cannot cover it. The 8-entry design stores 304 bits of PMP state, and an access adds 41 input bits, so the space of situations has about $2^{345}$ points, against our 20,000 checks. The usual next step, and a common interview question, is formal verification: state properties such as "if `allow` is 1 for a U-mode access, the entry `hit` covers every byte and has the permission bit set", or "a locked TOR entry's bottom never changes", and let a solver prove them for every input or produce a counterexample. An equivalence check against a second implementation, such as a synthesisable version of the byte-wise model, is the same idea at full strength. The [hardware security verification chapter](/hardware-security-verification) teaches assertions and formal properties; the planted bugs of this lab make good targets for them.

This unit believes the address it is given. If the memory controller ignores some address bits, two different addresses reach the same memory cell, and an access that the PMP sends to an unprotected alias still lands in protected memory. The [next chapter](/memory-aliasing-attacks-on-pmp) explains that attack, published against real RISC-V platforms, and why no amount of testing the PMP logic itself would find it. Later, the [fault-campaign lab](/lab-fault-campaign-on-the-pmp-checker) flips bits inside this very design to see which faults break isolation.

<Quiz id="q7" />

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, version 20250508, the section on physical memory protection.
- lowRISC, *Ibex Documentation*, "Physical Memory Protection (PMP)", and the Ibex source code (`rtl/ibex_pmp.sv`, `rtl/ibex_core.sv`, `rtl/ibex_load_store_unit.sv`).
- S. Riedel, M. van der Maas, J. Thomson, A. Kurth and P. Vogel, "Area Comparison of CHERIoT and PMP in Ibex", arXiv preprint 2505.08541, 2025.
- Verilator user guide, "Example C++ Execution" and "Connecting to Verilated Models".
- Yosys manual, the `synth` and `stat` commands.
