---
title: "Time as a Signal: Variable-Latency Instructions, Cycle Counters and Measurement Noise"
slug: "timing-as-a-signal-and-cycle-counters"
date: "2026-12-23"
updated: "2026-12-23"
description: "Why a secret that changes how long code runs is a secret that leaks, which instructions and code patterns make time depend on data, how software reads time on RISC-V, x86 and Arm, how a fine clock is rebuilt from a coarse one, and how repetition, the median and a threshold turn noisy timings into reliable decisions."
tags: [hardware-security, timing-side-channel, cycle-counter, rdcycle, rdtsc, constant-time, measurement-noise, picorv32, ibex]
series: "hardware-security"
series_order: 9
teaches: [hws-timing-side-channel-root, hws-variable-latency-instructions, hws-cycle-counter-access, hws-timer-resolution-and-coarsening, hws-counting-thread-timer, hws-measurement-noise-and-repetition]
mentions: [zicntr-counters, mcounteren, cpu-time-vs-wall-time, benchmarking-pitfalls]
prerequisites: [open-riscv-cores-for-security-research, riscv-csrs-fence-i-and-the-extension-landscape]
merged_from: []
---

A processor that computes the right answer can still give a secret away through how long it takes. If a PIN check runs a little longer when the first digit is right, anyone who can start the check and watch a clock learns the first digit without ever seeing the PIN. Every attack in the later parts on cache attacks, transient execution and interrupt channels ends the same way: the attacker reads a clock and turns a duration into a bit. This chapter is about that step. It covers where secret-dependent time comes from, how software reads time on RISC-V, x86 and Arm, what an attacker does when a platform takes the fine clock away, and how noisy measurements become reliable decisions.

The examples run on two kinds of machine. A real RISC-V core, PicoRV32, runs the chapter's firmware in a cycle-by-cycle simulation of its hardware description, so its cycle counts are exact and the same on every run. Noise, which such a simulation does not have, comes from small Python models whose assumptions are stated with them.

**Prerequisites:** [the open RISC-V cores](/open-riscv-cores-for-security-research) for Ibex and PicoRV32, and [the counters section of the CSR chapter](/riscv-csrs-fence-i-and-the-extension-landscape#counters) for `cycle`, `time` and `instret`.

## When the secret moves the stopwatch {#root}

A **timing side channel** exists when the time a computation takes depends on a secret and someone who should not learn the secret can measure that time. Write the run time as

$$
T = f(s, x) + \varepsilon,
$$

where $s$ is the secret, $x$ is the input the attacker supplies or sees, and $\varepsilon$ is the noise of the measurement. The channel leaks when, for some input the attacker can choose, two different secrets give different distributions of $T$. Noise does not close the channel. It only means that the attacker needs more measurements, and [the section on noise](#noise) turns that into numbers.

Kocher showed in 1996 (CRYPTO) that this is enough to recover private keys. A square-and-multiply exponentiation does an extra multiplication for every 1 bit of the exponent, and the time of each multiplication varies with its operands. An attacker who times many exponentiations of known inputs can therefore predict, for each guess of the next key bit, which runs should be slower, and so recover the key bit by bit. [Timing attacks on software](/timing-attacks-on-software) works through that attack. The question here comes first: where does secret-dependent time come from? Five sources cover most cases, and Figure 1 places them on a simple pipeline.

- **Early-exit loops.** A comparison that stops at the first difference runs longer the more leading bytes are right.
- **Branches on secrets.** The two sides of an `if` usually run different instructions, and even sides of equal length can differ, because a taken branch costs more cycles than one that falls through.
- **Variable-latency instructions.** A divider that finishes at once for a zero divisor, a multiplier that stops when the remaining operand bits are zero, or a shifter that moves a few positions per cycle makes the time of a single instruction depend on its operands.
- **Cache hits and misses.** A load that hits in the cache takes a few cycles and a load that misses takes tens or hundreds, so an address that depends on a secret, such as a table lookup indexed by a key byte, leaks through time. [Caches for attackers](/caches-for-attackers) covers this source in depth.
- **Misaligned accesses.** On many small cores a load that crosses a word boundary becomes two bus transfers, so the alignment of a secret-dependent address changes the time.

![Four pipeline stages, fetch, decode, execute and memory, stacked with arrows between them, and a dashed box for the code itself. Beside each stage is what makes its time depend on data: instruction-cache hits and misses in fetch; taken branches costing 2 or more stall cycles on Ibex in decode; a divider that stalls 1 cycle for a zero divisor and 37 otherwise, and a multiplier and shifter whose time depends on an operand, in execute; data-cache hits and misses and misaligned accesses in memory; early-exit loops and secret-dependent branches or indices in the code.](figures/latency-sources.svg)

*Figure 1. Where secret-dependent time enters a simple pipeline.*

The defence has a precise name. Code is **constant time** when its run time and the sequence of addresses it fetches and accesses do not depend on secret data. The name is a little misleading, since the time may still depend on public values such as the length of a message. [Constant-time programming](/constant-time-programming) teaches how to write such code. This chapter shows what the hardware contributes and how a measurement tells the two kinds of code apart.

<Quiz id="q1" />

## Instructions whose latency depends on their operands {#variable-latency}

Variable-latency instructions are the source programmers most often miss, because the instruction looks harmless in the source code. Ibex, the small RISC-V core inside the OpenTitan security chip, documents the stall cycles of each instruction class. A stall of $X$ cycles means that the next instruction enters Ibex's decode and execute stage $X + 1$ cycles after this one did.

| Instruction | Stall cycles on Ibex | Decided by |
|---|---|---|
| `div`, `rem` | 1 or 37 | 1 when the divisor is zero, 37 otherwise |
| `mul`, slow multiplier | $\lceil \log_2 b \rceil$ | the value of operand $b$ |
| branch, not taken | 0 | the branch outcome |
| branch, taken | 2 or more | the outcome and the fetch latency |
| load or store | 1 or more | the memory's response time |

The divider's 37 cycles are a long division: it takes the absolute values of the operands, runs 31 cycles of shift and subtract, and fixes the sign of the result. A zero divisor skips all of that, because RISC-V defines the result of division by zero (the quotient has all bits set) and the divider can produce it at once. A `div` whose divisor might be secret therefore tells an observer whether the divisor was zero. The slow multiplier is subtler. It adds a shifted copy of operand $a$ for each bit of $b$ and stops when the remaining bits of $b$ are all zero, so multiplying by 3 finishes long before multiplying by $2^{31}$.

Ibex can switch most of this off. A build with its SecureIbex option has a data-independent timing bit in Ibex's custom control CSR at `0x7C0`. With the bit set, taken and not-taken branches take the same time, multiplication by 0 or 1 runs the full count, and division by zero runs the full long division. The documentation lists what the bit leaves alone: a misaligned load or store still makes two bus accesses, the instruction cache still hits or misses, and branch prediction has to be turned off separately.

PicoRV32, a RISC-V core built to be small, shows a third mechanism. Its default shifter moves a value by 4 bit positions per cycle and then by 1, so a shift by $s$ needs $\lfloor s/4 \rfloor + (s \bmod 4)$ cycles on top of a fixed cost. The chapter's firmware times `sll` with six shift amounts on the core's hardware description (the full program and its output are in [the PIN example](#pin)). Two `rdcycle` reads in a row differ by 4 cycles, and subtracting those 4 from each measurement leaves the cost of the `sll` alone. In every row that cost equals the formula $4 + \lfloor s/4 \rfloor + (s \bmod 4)$:

| Shift $s$ | measured | `sll` alone |
|---|---|---|
| 0 | 8 | 4 |
| 1 | 9 | 5 |
| 3 | 11 | 7 |
| 4 | 9 | 5 |
| 8 | 10 | 6 |
| 31 | 18 | 14 |

A cipher that rotates by a data-dependent amount, as RC5 and RC6 do, would leak the amount through time on this core. Built with its `BARREL_SHIFTER` option, PicoRV32 shifts in one ALU operation whatever the amount.

**What the ISA promises.** The RISC-V scalar cryptography extensions include Zkt, with which a core promises data-independent latency for a listed set of instructions: the integer arithmetic and logic instructions including every shift, the multiplications `mul`, `mulh`, `mulhsu`, `mulhu` and `mulw`, and the cryptography instructions. Division and remainder are left out on purpose, because cryptographic code already treats division as variable time, and so are loads, stores and conditional branches. The RVA22 and RVA23 application profiles make Zkt mandatory. A PicoRV32 with its default shifter could therefore not claim Zkt, and an Ibex with the slow multiplier could claim it only with that multiplier's early exit disabled. Zkt also says nothing about `div`, so a division on a Zkt core may still finish early.

> [!DEEPER] Going deeper
> Arm and Intel make a similar promise, but as a mode that software switches on. Armv8.4-A added a DIT bit to PSTATE: while it is set, a listed set of instructions takes a time that does not depend on the data it processes. Intel documents a Data Operand Independent Timing Mode, enabled by bit 0 of a model-specific register on processors that report it. Intel's guidance warns that the mode may cost performance, that power and frequency can still depend on data, and that it helps only code already written in constant-time style. In both architectures the mode covers instruction latency only; caches and branches remain the programmer's problem. [Crypto instructions and accelerators](/crypto-instructions-and-accelerators) compares these guarantees.

<Quiz id="q2" />

## A worked example: an early-exit PIN check {#pin}

A device that checks a 4-digit PIN is the classic victim of an early-exit loop. The firmware below holds the secret PIN 2705. `check_early` returns at the first wrong digit, as a natural first version does. `time_check` reads `cycle` before and after a call, which on this core is all a measurement needs.

```c id="pin-check"
static inline unsigned rdcycle(void)
{
    unsigned c;
    __asm__ volatile ("rdcycle %0" : "=r"(c) :: "memory");
    return c;
}

static unsigned time_check(int (*check)(const char *), const char *guess)
{
    unsigned t0 = rdcycle();
    int ok = check(guess);
    unsigned t1 = rdcycle();
    sink = ok;
    return t1 - t0;
}

static const char secret[4] = {'2', '7', '0', '5'};

__attribute__((noinline)) int check_early(const char *guess)
{
    for (int i = 0; i < 4; i++)
        if (guess[i] != secret[i])
            return 0;                     /* leaves at the first wrong digit */
    return 1;
}
```

The second check, `check_ct`, combines the differences of all four digits with OR and tests the result once, so its work never depends on where the first difference is:

```c id="pin-ct"
__attribute__((noinline)) int check_ct(const char *guess)
{
    unsigned diff = 0;
    for (int i = 0; i < 4; i++)
        diff |= (unsigned char)(guess[i] ^ secret[i]);   /* always 4 rounds */
    return diff == 0;
}
```

The firmware is compiled for RV32I and runs on the PicoRV32 hardware description in the Icarus Verilog simulator, with a memory that answers every request in one cycle. It first times two `rdcycle` reads in a row and the six shifts of the previous section, then times both checks on five guesses. A simulation has no interrupts and no other programs, so every run prints the same numbers:

```text id="pin-out"
two rdcycles: 4 cycles
sll by 0: 8 cycles
sll by 1: 9 cycles
sll by 3: 11 cycles
sll by 4: 9 cycles
sll by 8: 10 cycles
sll by 31: 18 cycles
guess 9999: early exit 41, constant time 79 cycles
guess 2999: early exit 56, constant time 79 cycles
guess 2799: early exit 71, constant time 79 cycles
guess 2709: early exit 79, constant time 79 cycles
guess 2705: early exit 79, constant time 79 cycles
```

Read the early-exit column from the top. A guess with no right digit takes 41 cycles, one right digit 56 and two right digits 71, so each correct leading digit adds 15 cycles: one more load, compare and branch that falls through. The guesses with three and four correct digits both take 79 cycles. The compiler unrolled the loop and turned the last comparison into a subtraction and a `seqz`, which has no branch, so the time reveals the first three digits and only the return value reveals the fourth. What leaks depends on the compiled code as well as on the C source. The constant-time column is 79 cycles for every guess. Figure 2 shows both columns.

![Bar chart of the cycles of each check for the guesses 9999, 2999, 2799, 2709 and 2705. The early-exit bars rise from 41 to 56 to 71 to 79 and stay at 79; the constant-time bars are all 79.](figures/pin-timing.svg)

*Figure 2. Cycles per check for each guess: the early exit leaks the number of correct leading digits.*

**The attack.** An attacker who does not know the PIN times the guesses 0000, 1000, up to 9000. The one with the right first digit takes 56 cycles instead of 41, so at most 10 guesses find the first digit. The same search with the first digit fixed finds the second, and so on, so the whole PIN falls to at most $4 \times 10 = 40$ guesses, where guessing blindly needs up to $10^4 = 10000$. For an $n$-digit PIN the attack needs at most $10n$ guesses against $10^n$: the timing turns an exponential search into a linear one.

**The defences and their cost.** The constant-time check removes the signal: every guess costs 79 cycles, which is the early version's worst case, so the price is the full comparison on every call. A retry counter that locks the device after a few wrong guesses is the second defence. It does not remove the leak, but it takes away the repeated guesses that the digit-by-digit search and every noisy measurement depend on. Real designs use both.

**Problem.** A 6-digit PIN is checked digit by digit with an early exit, and every digit's comparison leaks. On the attacker's device the 15-cycle step is buried in noise, so each guess must be timed 9 times and the median taken. How many timed runs does the digit-by-digit attack need in the worst case, and how does that compare with guessing blindly?

> [!SOLUTION] Show solution
>
> 1. Each position needs at most 10 guesses, and there are 6 positions:
>
>    $$
>    6 \times 10 = 60 \text{ guesses.}
>    $$
>
> 2. Each guess is timed 9 times:
>
>    $$
>    60 \times 9 = 540 \text{ timed runs.}
>    $$
>
> 3. Guessing blindly needs up to $10^6 = 1000000$ guesses, so timing makes the attack about 1852 times cheaper even after the repetitions.

<details><summary>Full program</summary>

The firmware, with the output helpers and the shift measurement:

```c id="pin-full" title="pin.c"
/* pin.c: firmware for PicoRV32. It times a shift and two PIN checks with rdcycle
   and writes the results to the testbench's output ports. */
#define OUT_CHAR (*(volatile unsigned *)0x8000)
#define OUT_NUM  (*(volatile unsigned *)0x8004)

volatile unsigned sink;

static void put_str(const char *s) { while (*s) OUT_CHAR = (unsigned char)*s++; }
static void put_num(unsigned n) { OUT_NUM = n; }

static inline unsigned rdcycle(void)
{
    unsigned c;
    __asm__ volatile ("rdcycle %0" : "=r"(c) :: "memory");
    return c;
}

static unsigned time_check(int (*check)(const char *), const char *guess)
{
    unsigned t0 = rdcycle();
    int ok = check(guess);
    unsigned t1 = rdcycle();
    sink = ok;
    return t1 - t0;
}

static const char secret[4] = {'2', '7', '0', '5'};

__attribute__((noinline)) int check_early(const char *guess)
{
    for (int i = 0; i < 4; i++)
        if (guess[i] != secret[i])
            return 0;                     /* leaves at the first wrong digit */
    return 1;
}

__attribute__((noinline)) int check_ct(const char *guess)
{
    unsigned diff = 0;
    for (int i = 0; i < 4; i++)
        diff |= (unsigned char)(guess[i] ^ secret[i]);   /* always 4 rounds */
    return diff == 0;
}

static unsigned time_empty(void)
{
    unsigned t0, t1;
    __asm__ volatile ("rdcycle %0\n\trdcycle %1" : "=&r"(t0), "=r"(t1));
    return t1 - t0;
}

static unsigned time_sll(unsigned x, unsigned amount)
{
    unsigned t0, t1, y;
    __asm__ volatile ("rdcycle %0\n\tsll %1, %3, %4\n\trdcycle %2"
                      : "=&r"(t0), "=&r"(y), "=r"(t1) : "r"(x), "r"(amount));
    sink = y;
    return t1 - t0;
}

int main(void)
{
    static const unsigned amounts[6] = {0, 1, 3, 4, 8, 31};
    static const char *const guesses[5] = {"9999", "2999", "2799", "2709", "2705"};

    put_str("two rdcycles: "); put_num(time_empty()); put_str(" cycles\n");
    for (int i = 0; i < 6; i++) {
        put_str("sll by "); put_num(amounts[i]); put_str(": ");
        put_num(time_sll(0x1234u, amounts[i])); put_str(" cycles\n");
    }
    for (int i = 0; i < 5; i++) {
        put_str("guess "); put_str(guesses[i]);
        put_str(": early exit "); put_num(time_check(check_early, guesses[i]));
        put_str(", constant time "); put_num(time_check(check_ct, guesses[i]));
        put_str(" cycles\n");
    }
    return 0;
}
```

A few lines of assembly set the stack pointer, call `main` and then write to the stop port. The testbench connects PicoRV32 to the memory and the output ports:

```systemverilog id="tb-full" title="tb_pin.sv"
// tb_pin.sv: PicoRV32 with 16 KiB of memory that answers in one cycle, and three output ports:
// 0x8000 prints a character, 0x8004 prints a number, 0x8008 ends the simulation.
`timescale 1 ns / 1 ps
module tb;
  logic clk = 1'b0, resetn = 1'b0;
  always #5 clk = ~clk;

  logic        mem_valid, mem_instr, mem_ready = 1'b0, trap;
  logic [31:0] mem_addr, mem_wdata, mem_rdata = 32'h0;
  logic [3:0]  mem_wstrb;
  logic [31:0] mem [0:4095];
  initial $readmemh("firmware.hex", mem);

  picorv32 cpu (
    .clk(clk), .resetn(resetn), .trap(trap),
    .mem_valid(mem_valid), .mem_instr(mem_instr), .mem_ready(mem_ready),
    .mem_addr(mem_addr), .mem_wdata(mem_wdata), .mem_wstrb(mem_wstrb), .mem_rdata(mem_rdata),
    .mem_la_read(), .mem_la_write(), .mem_la_addr(), .mem_la_wdata(), .mem_la_wstrb(),
    .pcpi_valid(), .pcpi_insn(), .pcpi_rs1(), .pcpi_rs2(),
    .pcpi_wr(1'b0), .pcpi_rd(32'h0), .pcpi_wait(1'b0), .pcpi_ready(1'b0),
    .irq(32'h0), .eoi(), .trace_valid(), .trace_data()
  );

  always @(posedge clk) begin
    mem_ready <= 1'b0;
    if (mem_valid && !mem_ready) begin
      mem_ready <= 1'b1;
      if (mem_addr == 32'h8000) $write("%c", mem_wdata[7:0]);
      else if (mem_addr == 32'h8004) $write("%0d", mem_wdata);
      else if (mem_addr == 32'h8008) $finish;
      else begin
        mem_rdata <= mem[mem_addr[13:2]];
        if (mem_wstrb[0]) mem[mem_addr[13:2]][ 7: 0] <= mem_wdata[ 7: 0];
        if (mem_wstrb[1]) mem[mem_addr[13:2]][15: 8] <= mem_wdata[15: 8];
        if (mem_wstrb[2]) mem[mem_addr[13:2]][23:16] <= mem_wdata[23:16];
        if (mem_wstrb[3]) mem[mem_addr[13:2]][31:24] <= mem_wdata[31:24];
      end
    end
    if (trap) begin
      $display("trap");
      $finish;
    end
  end

  initial begin
    repeat (4) @(posedge clk);
    resetn <= 1'b1;
    #2000000 $display("timeout");
    $finish;
  end
endmodule
```

</details>

<Quiz id="q3" />

## Reading time: cycle counters and who may read them {#reading-time}

Every measurement in the PIN example came from `rdcycle`. RISC-V gives user code three counters through Zicntr, introduced in [the CSR chapter](/riscv-csrs-fence-i-and-the-extension-landscape#counters): `cycle` counts clock cycles of the core, `time` counts ticks of a real-time clock whose period the platform reports, and `instret` counts retired instructions. For timing, two properties of a counter matter.

The first is **resolution**, the smallest step a reading can show. `cycle` moves in single cycles. `time` moves in ticks of the platform clock, which is usually far slower than the core: the specification's own example is a clock that reports 1 GHz ticks but updates only every 10 ns, in steps of 10, and on very simple platforms `time` may simply return the cycle count. The second is **overhead**: the reads take time themselves. On PicoRV32 two reads in a row already differ by 4 cycles, so every interval measured there includes 4 cycles that belong to the reads. Timing an empty region and subtracting its count is the standard correction, and the shift table did exactly that.

On an in-order core like PicoRV32 a counter read happens exactly where the program puts it. An out-of-order core can execute the read while older instructions are still in flight, or start younger ones before it, which is why x86 programs surround their reads with fences (below). [The next chapter](/out-of-order-execution-for-attackers#engine) explains the machinery behind this.

**Who may read the counters.** A cycle counter in user hands is a precise stopwatch, so RISC-V lets more privileged software withhold it, as Figure 3 shows. Machine mode controls supervisor and user access in `mcounteren`, and supervisor mode controls user access in `scounteren`. Both have one bit per counter: CY at bit 0, TM at bit 1, IR at bit 2 and the event counters at bits 3 to 31. When a bit of `mcounteren` is clear, reading that counter in S-mode or U-mode raises an illegal-instruction exception; a clear bit in `scounteren` does the same for U-mode only, so user code reads `cycle` only when CY is set in both. The counters keep counting either way; only the reading is withheld. [The timer chapter](/riscv-timers-clint-and-sstc#enable-bits) and [the supervisor-mode chapter](/riscv-supervisor-mode#scounteren) give the details.

![The layout shared by mcounteren and scounteren, with CY at bit 0, TM at bit 1, IR at bit 2 and HPM3 to HPM31 at bits 3 to 31, above machine, supervisor and user mode stacked with arrows. A clear bit in mcounteren makes reads of that counter in S-mode or U-mode trap; a clear bit in scounteren does the same for U-mode; user code reads cycle only if CY is set in both registers.](figures/counter-gating.svg)

*Figure 3. The counter-enable registers decide which privilege levels may read each counter.*

Real systems use these bits. Ibex implements `mcounteren` for `cycle`, `instret` and its event counters, with bit 1 always zero because Ibex has no `time` CSR. Recent Linux kernels, by default, let user programs read `time` but not `cycle` or `instret`: a direct `rdcycle` raises SIGILL (older kernels allowed it), and a program that needs cycle counts asks the kernel's performance-monitoring interface for them. Withholding `cycle` is a real but partial defence. The `time` CSR stays readable with a coarser tick, and the next section shows how a program builds a fine clock without any counter at all.

**x86.** The `rdtsc` instruction reads the time-stamp counter into EDX:EAX, from any privilege level unless the kernel sets the CR4.TSD flag, which restricts it to ring 0. On processors with an invariant TSC the counter runs at a constant rate in every power state, so it counts reference ticks rather than core cycles. A core running at 4 GHz against a 2 GHz TSC shows a 40-cycle difference as 20 ticks. `rdtsc` is not a serializing instruction: earlier instructions may still be running when it reads, and later ones may start before it. Intel's manual gives the fences in the table below. Paoloni's 2010 Intel white paper on benchmarking reaches the same ordering with the serializing `cpuid` instruction, placing `cpuid` before the first `rdtsc` and after the final `rdtscp`.

| Where | Sequence | Effect |
|---|---|---|
| start | `lfence; rdtsc; lfence` | earlier work has finished, timed work has not started |
| end | `rdtscp; lfence` | timed work has finished before the read, later work waits |

`rdtscp` waits until all earlier instructions have executed and earlier loads are globally visible. It also loads ECX from the IA32_TSC_AUX register, which operating systems set to the number of the processor, so a program can tell whether its thread moved to another core during the measurement.

**Arm.** AArch64 code reads the generic timer's virtual count `CNTVCT_EL0`, whose frequency `CNTFRQ_EL0` reports. User access depends on the EL0VCTEN bit that the kernel sets in `CNTKCTL_EL1`. Up to Armv8.5 the system designer chose the frequency, typically between 1 and 50 MHz; from Armv8.6 it is fixed at an effective 1 GHz, although the counter may still advance in larger steps. A 25 MHz counter ticks every 40 ns, which is 120 cycles of a 3 GHz core, so a 40-cycle difference is a third of one tick. The PMU's cycle counter `PMCCNTR_EL0` counts core cycles, but user code can read it only when the kernel allows it through `PMUSERENR_EL0`.

<Quiz id="q4" />

<Quiz id="q5" />

## Coarse timers and how a fine clock is rebuilt {#coarse-timers}

When a platform cannot remove every timing difference, it can make its clocks coarse. Web browsers did this, because a web page runs untrusted JavaScript on the user's machine. In 2017 the W3C High Resolution Time specification asked for `performance.now()` to be accurate to 5 µs and the Tor browser rounded to 100 ms. After the Spectre disclosure in January 2018, Firefox reduced `performance.now()` to 20 µs and disabled `SharedArrayBuffer`, the shared memory between JavaScript threads, by default. The current specification coarsens the timer to at least 100 µs, or 5 µs in pages that opt in to cross-origin isolation, and allows the browser to add jitter.

A coarse timer raises the attacker's cost. It does not remove the signal, as three techniques show.

**Amplification.** Repeating the operation $m$ times inside one timed region multiplies the difference by $m$. A 20 ns difference becomes one full tick of a 100 µs timer after $100 \text{ µs} / 20 \text{ ns} = 5000$ repetitions. Amplification needs an operation that the attacker can repeat back to back on the same secret.

**Clock-edge interpolation.** Schwarz, Maurice, Gruss and Mangard showed in 2017 (Financial Cryptography) how to recover a fine clock from a coarse one in JavaScript. The method relies on a tight loop that increments a counter at a steady rate, and Figure 4 shows its steps.

1. **Calibrate.** Count how many loop increments fit between two changes of the timer's reading. With a 100 µs tick and 10 ns increments that is 10000, so one increment is worth 10 ns.
2. **Align.** Spin until the reading changes. At that moment the true time is exactly a multiple of the tick.
3. **Run and pad.** Run the operation, then count increments until the reading changes again; call the count $n$.
4. **Interpolate.** The operation took one tick minus the padding, $d = 100 \text{ µs} - n \times 10 \text{ ns}$, so a count of 7000 means 30 µs.

The resolution is now one loop increment instead of one tick. The authors report that from a 5 µs `performance.now()` this recovers 500 ns in Firefox and Chrome, and from Tor's 100 ms timer it recovers 15 µs. A variant they call **edge thresholding** pads both operations so that only the slower one crosses one more edge; with a 10 µs timer it told apart two functions that differ by 0.9 µs, recognising the slower function in over 80% of its calls and never reporting the faster one as the slower.

**A counting thread.** A second thread increments a shared variable in an endless loop, and the measuring thread reads the variable before and after the operation. No timer is involved at all, and the resolution is one increment. With `SharedArrayBuffer`, Schwarz and colleagues report a resolution of 2 ns in Firefox, comparable to a few cycles of the CPU. That is why browsers disabled shared memory in 2018. A standard from 2020 brought it back only for pages that are cross-origin isolated, so that a page with a counting thread cannot load other sites' data into its own process, and the major browsers now follow it.

![Top: a coarse timer whose reading changes every 100 µs, with edges at 0, 100 and 200 µs. The measurer spins to the edge at 100, runs the operation for d = 30 µs, then counts n = 7000 increments of 10 ns until the next edge, so d = 100 µs − 7000 × 10 ns = 30 µs. Bottom: a counting thread adds 1 every 2 ns; the measurer reads c0 before and c1 after the operation, and d = (c1 − c0) × 2 ns.](figures/interpolation.svg)

*Figure 4. Clock-edge interpolation (top) and a counting thread (bottom).*

The simulation below tries both methods on two operations of 30000 and 30040 ns, a 40 ns difference under a timer that shows only multiples of 100 µs. Each loop increment takes 10 ns with a small random variation, and the counting thread counts every 2 ns. The timer comes in two versions: one whose reading changes exactly every 100 µs, and one whose edges are each moved by a random amount, which is the idea behind fuzzy time.

```python id="timers-core"
def interpolate(d, jitter):
    e = edges(jitter)
    start = e[0]                                         # 2. align: spin until the reading changes
    nxt = e[e > start + d][0]                            # 3. run the operation, then
    steps = np.cumsum(rng.normal(STEP, STEP_SD, 40_000)) # count increments until it changes again
    n = np.searchsorted(steps, nxt - (start + d))
    return TICK - n * (TICK / steps_per_tick)            # 4. one tick minus the counted padding

steps_per_tick = np.searchsorted(np.cumsum(rng.normal(STEP, STEP_SD, 40_000)), TICK)  # 1. calibrate
print(f"calibration: {steps_per_tick} increments per {TICK} ns tick")
```

```text id="timers-out"
calibration: 10000 increments per 100000 ns tick
interpolation, steady edges, A: median 30010 ns, sd 9 ns
interpolation, steady edges, B: median 30040 ns, sd 9 ns
interpolation, jittered edges, A: median 18690 ns, sd 36935 ns
interpolation, jittered edges, B: median 17020 ns, sd 40641 ns
counting thread, A: median 15000 counts = 30000 ns
counting thread, B: median 15020 counts = 30040 ns
```

With steady edges, interpolation measures both operations to within one 10 ns increment and separates them clearly. With jittered edges its estimates spread over tens of microseconds and the 40 ns difference disappears, which is what fuzzy time is for. The counting thread does not read the timer at all, so the jitter cannot touch it: 15000 against 15020 counts. Schwarz and colleagues observed the same on Fuzzyfox, a Firefox fork with fuzzy time, where interpolation failed but `SharedArrayBuffer` still gave 2 ns. A timer defence therefore has to cover every clock a program can build, including a counter shared between threads.

<details><summary>Full program</summary>

```python id="timers-full" title="timers.py"
# timers.py: measuring a 40 ns difference with a timer that only shows multiples of 100 us.
# Simulated: time in ns; the coarse timer reports floor(t / TICK) * TICK, or the same with every
# edge moved by a random amount (jittered edges); one loop increment costs 10 ns (+-0.1 ns);
# a counting thread adds 1 to a shared counter every 2 ns. Seeded, so every run is the same.
import numpy as np

rng = np.random.default_rng(2026)
TICK, STEP, STEP_SD, COUNT = 100_000, 10.0, 0.1, 2.0
A, B, RUNS = 30_000, 30_040, 101                         # the two operations, in ns

def edges(jitter):                                       # times at which the coarse reading changes
    k = np.arange(1, 200)
    return k * TICK + (rng.uniform(0, TICK, k.size) if jitter else 0)

def interpolate(d, jitter):
    e = edges(jitter)
    start = e[0]                                         # 2. align: spin until the reading changes
    nxt = e[e > start + d][0]                            # 3. run the operation, then
    steps = np.cumsum(rng.normal(STEP, STEP_SD, 40_000)) # count increments until it changes again
    n = np.searchsorted(steps, nxt - (start + d))
    return TICK - n * (TICK / steps_per_tick)            # 4. one tick minus the counted padding

steps_per_tick = np.searchsorted(np.cumsum(rng.normal(STEP, STEP_SD, 40_000)), TICK)  # 1. calibrate
print(f"calibration: {steps_per_tick} increments per {TICK} ns tick")
for jitter in (False, True):
    for name, d in (("A", A), ("B", B)):
        est = [interpolate(d, jitter) for _ in range(RUNS)]
        print(f"interpolation, {'jittered' if jitter else 'steady'} edges, {name}: "
              f"median {np.median(est):.0f} ns, sd {np.std(est):.0f} ns")
for name, d in (("A", A), ("B", B)):
    ticks = np.floor((rng.uniform(0, COUNT, RUNS) + d) / COUNT)
    print(f"counting thread, {name}: median {np.median(ticks):.0f} counts = {np.median(ticks) * COUNT:.0f} ns")
```

</details>

<Quiz id="q6" />

<Quiz id="q7" />

## Noise, repetition and a threshold {#noise}

The PicoRV32 simulation printed the same count every time. A real machine does not, for several reasons.

- **Interrupts and context switches** add thousands of cycles to the run they land in.
- **Frequency changes** alter how many constant-rate ticks a fixed number of cycles takes, so a timing taken with `rdtsc` or `rdtime` moves with the core's clock speed.
- **Other programs** share caches, memory bandwidth and, on a core with [simultaneous multithreading](/smt-and-shared-microarchitectural-state), the execution units.
- **Leftover state** from earlier code, such as cold caches and untrained branch predictors, makes the first runs slower than later ones.
- **The measurement itself** jitters: the overhead of the reads varies, and with a coarse timer the place where the operation falls between two ticks varies too.

The Python model below separates a fast path of 200 cycles from a slow path of 240 cycles, a 40-cycle signal. Every run gets Gaussian noise with a standard deviation of 20 cycles, and in 1% of runs an interrupt adds between 2000 and 6000 cycles. The model is simulated, and the numbers are chosen to be easy to follow; Figure 5 shows the histograms it draws.

```python id="noise-core"
rng = np.random.default_rng(2026)
FAST, SLOW, SD, P_IRQ, THRESHOLD = 200, 240, 20, 0.01, 220

def sample(mean, shape):
    t = rng.normal(mean, SD, shape)
    hit = rng.random(shape) < P_IRQ                       # an interrupt landed in this run
    return np.rint(t + hit * rng.uniform(2000, 6000, shape))

N = 100_000
fast, slow = sample(FAST, N), sample(SLOW, N)
print(f"fast: mean {fast.mean():.1f}, median {np.median(fast):.1f} cycles")
print(f"slow: mean {slow.mean():.1f}, median {np.median(slow):.1f} cycles")
e_fast, e_slow = (fast > THRESHOLD).mean(), (slow <= THRESHOLD).mean()
print(f"one run, threshold {THRESHOLD}: fast read as slow {100*e_fast:.1f}%, "
      f"slow read as fast {100*e_slow:.1f}%")

print("runs  error with mean  error with median")
for k in (1, 3, 9, 25):
    f, s = sample(FAST, (20_000, k)), sample(SLOW, (20_000, k))
    err = [((f.mean(1) > THRESHOLD).mean() + (s.mean(1) <= THRESHOLD).mean()) / 2,
           ((np.median(f, 1) > THRESHOLD).mean() + (np.median(s, 1) <= THRESHOLD).mean()) / 2]
    print(f"{k:4d}  {100*err[0]:13.2f}%  {100*err[1]:15.2f}%")
```

```text id="noise-out"
fast: mean 239.6, median 200.0 cycles
slow: mean 278.0, median 240.0 cycles
one run, threshold 220: fast read as slow 16.0%, slow read as fast 16.4%
runs  error with mean  error with median
   1          16.36%            16.36%
   3           5.26%             6.89%
   9           4.43%             0.78%
  25          11.09%             0.01%
```

![Two overlapping histograms of simulated run times with 5-cycle bins: the fast path centred on 200 cycles and the slow path centred on 240 cycles, each about 20 cycles wide, with a dashed threshold line at 220 between them. Interrupted runs lie far off the right edge.](figures/histogram.svg)

*Figure 5. One run of each path is often on the wrong side of the threshold.*

**The mean against the median.** The mean of the fast path is 239.6 cycles, almost exactly the slow path's true time. The 1% of interrupted runs add 4000 cycles on average, which moves the mean by about $0.01 \times 4000 = 40$ cycles, the whole signal. The median ignores a few extreme values and stays at 200. Timing noise is mostly one-sided, since a disturbance can delay a run but never speed it up, so the median or the minimum of many runs is a better summary of timing data than the mean.

**A threshold and its error rates.** A single run is classified as slow when it is above 220 cycles, halfway between the two paths. Write $Q(z)$ for the probability that a standard normal variable exceeds $z$. The model rounds each time to a whole cycle, so a fast run is read as slow when its noise exceeds 20.5 cycles, or whenever an interrupt hits it. Its probability $p_f$ is

$$
\begin{aligned}
p_f &= 0.99\,Q(20.5/20) + 0.01\\
&= 0.99 \times 0.1527 + 0.01\\
&= 0.161.
\end{aligned}
$$

A slow run is read as fast when its noise is below $-19.5$ cycles, and an interrupt can never cause that, so

$$
p_s = 0.99\,Q(19.5/20) = 0.163.
$$

The simulation's 16.0% and 16.4% agree with these to within the sampling error of 100000 runs. With equal noise in both classes and both classes equally likely, the midpoint gives equal error rates and the lowest total error; if one class is rarer or noisier, the best threshold moves.

**Repetition.** Each error in the table is the average of the two classes' error rates, so one run gives 16.36%, between the 16.0% and 16.4% above. Timing each decision over $k$ runs reduces the noise, but the summary matters. Without interrupts, the mean of $k$ runs has standard deviation $\sigma/\sqrt{k}$, and the error rate falls as $Q\big(\tfrac{\Delta/2}{\sigma/\sqrt{k}}\big)$, where $\Delta$ is the signal. With interrupts the mean gets worse as $k$ grows. The chance that at least one of 25 runs is interrupted is

$$
1 - 0.99^{25} = 0.222.
$$

Every fast decision that includes an interrupted run is wrong, while an interrupted slow run is still read as slow, so averaged over the two classes the mean errs in about half of 22.2%, the 11.09% in the table. The median of $k$ runs fails only when more than half of the runs are misread, so its error falls quickly: 0.78% with 9 runs, 0.01% with 25.

How many runs does a given error rate need? Setting the noise-only error equal to a target $Q(z)$ gives

$$
k \ge \left(\frac{2\sigma z}{\Delta}\right)^2 ,
$$

so the number of runs grows with the square of the noise-to-signal ratio: halving the signal quadruples the work. A statistical test turns the same reasoning into a yes-or-no verdict on whether code leaks at all; [testing for timing leaks](/testing-for-timing-leaks-welch-and-dudect) builds it from Welch's $t$-test.

**Problem.** Two paths differ by 10 cycles and the noise has a standard deviation of 20 cycles, with no interrupts. How many runs per decision does the mean need for an error rate of 0.1%, given $Q(3.09) = 0.001$?

> [!SOLUTION] Show solution
>
> 1. The signal is $\Delta = 10$, the noise $\sigma = 20$, and the target is $z = 3.09$.
>
> 2. Substitute into the bound:
>
>    $$
>    \begin{aligned}
>    k &\ge \left(\frac{2 \times 20 \times 3.09}{10}\right)^2\\
>    &= 12.36^2 = 152.8.
>    \end{aligned}
>    $$
>
> 3. Round up: 153 runs. The median of normal noise is less efficient than the mean by a factor of about $\pi/2 \approx 1.57$, so with the median about 240 runs give the same error, which is the price of its robustness to interrupts.

<details><summary>Full program</summary>

```python id="noise-full" title="noise.py"
# noise.py: two simulated latency classes, a threshold between them, and what repetition does.
# Model: fast path 200 cycles, slow path 240, Gaussian noise of 20 cycles, and in 1% of runs an
# interrupt that adds 2000 to 6000 cycles. Seeded, so every run prints the same numbers.
import numpy as np
from histsvg import draw

rng = np.random.default_rng(2026)
FAST, SLOW, SD, P_IRQ, THRESHOLD = 200, 240, 20, 0.01, 220

def sample(mean, shape):
    t = rng.normal(mean, SD, shape)
    hit = rng.random(shape) < P_IRQ                       # an interrupt landed in this run
    return np.rint(t + hit * rng.uniform(2000, 6000, shape))

N = 100_000
fast, slow = sample(FAST, N), sample(SLOW, N)
print(f"fast: mean {fast.mean():.1f}, median {np.median(fast):.1f} cycles")
print(f"slow: mean {slow.mean():.1f}, median {np.median(slow):.1f} cycles")
e_fast, e_slow = (fast > THRESHOLD).mean(), (slow <= THRESHOLD).mean()
print(f"one run, threshold {THRESHOLD}: fast read as slow {100*e_fast:.1f}%, "
      f"slow read as fast {100*e_slow:.1f}%")

print("runs  error with mean  error with median")
for k in (1, 3, 9, 25):
    f, s = sample(FAST, (20_000, k)), sample(SLOW, (20_000, k))
    err = [((f.mean(1) > THRESHOLD).mean() + (s.mean(1) <= THRESHOLD).mean()) / 2,
           ((np.median(f, 1) > THRESHOLD).mean() + (np.median(s, 1) <= THRESHOLD).mean()) / 2]
    print(f"{k:4d}  {100*err[0]:13.2f}%  {100*err[1]:15.2f}%")

draw("histogram.svg", fast, slow, THRESHOLD)
```

The helper `draw` writes the histogram of Figure 5 as an SVG file with 5-cycle bins.

</details>

<Quiz id="q8" />

## A measurement protocol {#protocol}

The pieces combine into a protocol, the same whether the goal is to find a leak or to show that a defence removed one.

1. **Fix the platform.** Pin the measuring thread to one core, fix the clock frequency or count core cycles instead of constant-rate ticks, and keep other work off that core.
2. **Warm up.** Run the code under test several times before recording, so that caches, TLBs and predictors are in a steady state, or flush them on purpose if the cold case is the one that matters.
3. **Bracket correctly.** Use a serialized read at both ends, time an empty region the same way, and subtract its count.
4. **Interleave the classes.** Alternate secret values in a random order instead of measuring all of one class and then all of the other, so that slow drifts such as temperature and frequency do not masquerade as a leak.
5. **Repeat and keep raw samples.** Record every run, summarise with the median and a spread such as the interquartile range, and state how many runs were taken and any rule used to drop outliers.
6. **Check the result.** Verify the output of the timed code, so that the compiler has not removed the work being timed.
7. **Name the platform.** A cycle-accurate simulation, an FPGA, silicon and an emulator give different kinds of numbers. An instruction-level emulator such as QEMU does not model the core's timing: its counters can reflect differences in the number of instructions executed, such as an early exit, but say nothing about variable-latency instructions, caches or the pipeline of a real core.

Benchmark suites ask for the same discipline. Embench, for example, requires timing with hardware inside the device, such as a cycle counter or another timer much faster than the benchmark, and brackets the region with start and stop functions supplied by the board's support code. [Measuring performance overhead](/measuring-performance-overhead) applies the protocol to the cost of a defence.

The two kinds of platform play complementary roles. A cycle-accurate simulation has no noise, so one run of each class proves that a mechanism leaks, as the PIN table did, but a difference of a few cycles may vanish into the noise of real hardware, and a model without caches or interrupts cannot show leaks through them. Silicon gives the true noise, and the statistics of [the noise section](#noise) decide whether a difference is real.

Everything in this chapter assumed that the counter is read where the program puts it and that the timed code has finished by the second read. On an out-of-order core neither holds without fences, and the core also runs instructions that the program never commits. [The next chapter](/out-of-order-execution-for-attackers) opens that machinery up.
