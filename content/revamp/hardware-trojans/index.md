---
title: "Hardware Trojans: Triggers, Payloads, Insertion Points and Detection"
slug: "hardware-trojans"
date: "2026-12-24"
updated: "2026-12-24"
description: "A hardware Trojan is a malicious change to a chip, hidden behind a rare trigger. This chapter classifies Trojans by where they enter, how they trigger and what they do, computes why random testing misses them, and studies the detection methods and the A2 analog Trojan."
tags: [hardware-security, hardware-trojans, supply-chain, trust, side-channel-fingerprinting, a2, verification, iverilog]
series: "hardware-security"
series_order: 144
teaches: [hws-trojan-taxonomy, hws-trojan-triggers-payloads, hws-trojan-detection-methods, hws-a2-analog-trojan]
mentions: [hws-hardware-design-flow-stages]
prerequisites: [lab-authenticated-memory-encryption]
merged_from: []
---

Most chapters of this series assume that the chip does what its designers wrote. A hardware Trojan breaks that assumption: someone in the chain of companies that design, build and test a chip adds a small circuit that the designers never asked for, which sleeps through every test and wakes when its author sends a signal. This chapter asks who can insert one, how it hides, what it can do, and how a defender can find it. A Trojan is the deliberate version of the bugs in [where bugs enter the design flow](/hardware-vulnerability-classes-and-cwe#design-flow). The examples use a small SystemVerilog design simulated with Icarus Verilog, as in [the RTL lab chapter](/verilator-and-iverilog-for-security-labs), and three short Python models.

**Prerequisites:** [Threat models and the trusted computing base](/threat-models-and-the-tcb) for the idea of a malicious designer or foundry, and the previous chapter, [the authenticated memory-encryption lab](/lab-authenticated-memory-encryption), which ends Part XIV.

## What a hardware Trojan is {#what-is-a-trojan}

> [!DEFINITION] Hardware Trojan
> A **hardware Trojan** is a deliberate, hidden modification of an integrated circuit that changes its behaviour or its physical properties in a way its owner did not intend. Most Trojans have two parts. The **trigger** watches some condition and stays inactive until the condition occurs; the **payload** is the harmful action the trigger enables. A Trojan without a trigger, active all the time, is called **always-on**.

A bug and a Trojan can produce the same faulty circuit. The difference is intent: a Trojan's author picks a trigger that tests will almost certainly not produce and a payload that is useful to them, and keeps the circuit small so that it does not show up in area, power or timing.

An example shows how little hardware this needs. In 2008, King, Tucek, Cozzie, Grier, Jiang and Zhou (USENIX LEET) modified the open-source Leon3 SPARC processor, which runs Linux on an FPGA. Their trigger was a sequence of bytes on the data bus, which any unprivileged program can produce by loading the right values. Their payload made the memory-management unit ignore privilege levels, so the program could then read and write the kernel's memory. The circuit added 959 logic gates to a processor of 1,787,958, about 0.05%, and a second variant that ran hidden attack code in a "shadow mode" added 1,341 logic gates, about 0.08%. A reviewer searching almost two million gates for that change, like a tester, must know where to look.

## Who inserts Trojans, and where {#taxonomy}

A Trojan can enter wherever someone outside the design team touches the chip, and each party can change different things.

| Party | What it sees | What it can change |
|---|---|---|
| Third-party IP vendor | its own block's RTL or netlist | anything inside the block |
| Rogue insider at the design house | the RTL | the RTL, before verification or after it |
| Design tools | every form they process | the netlist or layout they output |
| Foundry | the layout (masks) | geometry, extra cells, doping |
| Test, assembly and distribution | packaged parts | swap or modify parts |

An insider or an IP vendor works at the RTL, where the Trojan is ordinary code and can be arbitrarily clever but remains visible to the design team's reviews and verification. A foundry receives only the layout, after verification is finished; it cannot easily change the logic, but nothing it adds is ever seen by the designers' RTL tools.

Two survey papers from 2010 sort Trojans into classes. Tehranipoor and Koushanfar (IEEE Design & Test) classify a Trojan by its **physical** characteristics (size, distribution over the die, whether it changes function or only parameters such as delay), its **activation** (always-on, or triggered from inside or outside the chip) and its **action**. Karri, Rajendran, Rosenfeld and Tehranipoor (IEEE Computer) use five attributes: **insertion phase**, **abstraction level**, **activation mechanism**, **effect** and **location**. Figure 1 combines them into one tree.

![A tree with the root "hardware Trojan" and five branches. Insertion phase: specification, design (RTL or third-party IP), fabrication, test and assembly. Abstraction level: system, RTL, gate level, transistor, layout. Trigger: always-on, combinational, sequential, analog or physical. Payload: change function, leak data, deny service, degrade. Location: processor, memory, input/output, power supply, clock network.](figures/taxonomy.svg)

*Figure 1. The attributes used to classify a hardware Trojan, after Karri et al. and Tehranipoor and Koushanfar. A Trojan has one value on each branch.*

The abstraction level matters for detection. A Trojan written in RTL is visible in the source. At the other extreme, Becker, Regazzoni, Paar and Burleson (CHES 2013) showed **dopant-level Trojans**: the foundry changes the doping of a few existing transistors so that a logic gate's output is stuck at 0 or 1. No logic gate or wire is added and the metal layers look unchanged. In a design derived from the random-number generator of Intel's Ivy Bridge processors, they made the output depend on only 32 unknown bits while it still passed the NIST statistical tests. Such a Trojan is **parametric**: it changes the properties of existing circuits rather than adding logic.

<Quiz id="q1" />

## Triggers and payloads {#triggers-payloads}

The trigger decides how well a Trojan hides; the payload decides what it is worth to its author. Figure 2 shows the common kinds.

![Four kinds of trigger at the top. Always-on: no condition, acts from power-on. Combinational: a rare value on a bus or on rare internal nodes. Sequential: a counter, the time bomb, or values in order. Analog or physical: charge, temperature or supply voltage. All four feed a box "trigger fires: payload acts", which leads to four kinds of payload. Change function: set a privilege bit, corrupt a result. Leak information: through a pin, a radio or the power supply. Deny service: disable a block, a kill switch. Degrade: slower, less reliable, early wear-out.](figures/trigger-payload.svg)

*Figure 2. Triggers at the top, payloads at the bottom. Any trigger can be combined with any payload.*

**Triggers.**

- An **always-on** Trojan has no trigger. Its effect is present during every test, so it is the easiest to notice, unless its payload only leaks information or adds a little power.
- A **combinational** trigger fires when some signals take a particular value at the same moment: a 32-bit bus equals a constant, or a few rarely active internal nodes are all 1.
- A **sequential** trigger has state. A **time bomb** is a counter that fires after a number of clock cycles or after a number of rare events; a **sequence detector** fires only after several values arrive in order, as King et al.'s byte sequence did. Requiring two 32-bit values in consecutive cycles makes a trigger as unlikely as one 64-bit value. A detector that waits indefinitely for the second value is only about twice as hard to hit as one 32-bit value ($2^{33}$ random vectors), so the author makes it reset on any other value.
- An **analog** or **physical** trigger is not visible in the logic at all: a capacitor that charges when a wire toggles quickly, or a sensor that fires at an unusual temperature or supply voltage.

**Payloads.**

- **Change function**: set a privilege bit, disable a memory-protection check, or inject a fault into a cryptographic computation. One faulty RSA signature [computed with the Chinese remainder theorem](/public-key-operations-in-hardware#crt) reveals the key, so a Trojan in an RSA engine needs to corrupt only one result.
- **Leak information**: send a key out through a pin, a radio, or a side channel. Lin, Kasper, Güneysu, Paar and Burleson (CHES 2009) built a **Trojan side channel**: a few logic gates add a tiny key-dependent current to the chip's power consumption, spread over many clock cycles with a code that only the attacker knows, so only the attacker can read the key from power measurements.
- **Deny service**: disable a block or the whole chip on command, the "kill switch".
- **Degrade**: make the chip slower or less reliable, for example by speeding up transistor ageing so that parts fail early in the field.

The location follows from the payload. A privilege escalation needs to reach the processor's mode bit, a leak needs a path to an output or to the power supply, and a kill switch needs the clock, the reset or the power network.

<Quiz id="q2" />

## A Trojan in a watchdog timer {#toy-trojan}

A watchdog timer protects a system against software that hangs. Firmware must "kick" the watchdog, by writing to one of its registers, at least once every so many cycles; if it does not, the watchdog "barks" and resets the system. A Trojan that silences the watchdog turns a hang that the hardware would have repaired into a permanent denial of service, and lets an attacker who has stopped the firmware keep it stopped.

The design below counts down from 100 after every kick and barks when the count reaches 0. With the parameter `TROJAN` set to 1 it also contains a Trojan whose trigger is a combinational 16-bit comparator on the kick data: a kick with the value `0xD00D` arms a hidden flag, and from then on the watchdog never barks. Only the lines that compute and use `trig` and `mute` differ from a clean watchdog.

```systemverilog id="watchdog" title="watchdog.sv"
// A watchdog: firmware must kick it within every 100 cycles, or it barks.
module watchdog #(parameter bit TROJAN = 1'b0) (
  input  logic        clk, rst_n,
  input  logic        kick,              // firmware writes the kick register
  input  logic [15:0] kdata,             // the value written with the kick
  output logic        bark               // 1: reset the system
);
  logic [7:0] cnt;                       // cycles left before the bark
  logic       mute;                      // Trojan state, 0 after reset
  wire trig = TROJAN && kick && (kdata == 16'hD00D);   // rare trigger
  always_ff @(posedge clk or negedge rst_n)
    if (!rst_n) begin cnt <= 8'd100; mute <= 1'b0; end
    else begin
      if (trig) mute <= 1'b1;            // payload, part 1: arm the mute
      if (kick) cnt <= 8'd100;
      else if (cnt != 8'd0) cnt <= cnt - 8'd1;
    end
  assign bark = (cnt == 8'd0) && !mute;  // payload, part 2: stay silent
endmodule
```

A testbench drives the clean and the Trojan watchdog side by side with the same inputs. In the random test, each cycle kicks with probability 1/64 and carries a random 16-bit value, drawn from a seeded generator so that every run is the same. It counts the cycles in which each watchdog barks and in which the two disagree. A directed test then sends the trigger value once and stops kicking.

<details><summary>Full testbench</summary>

```systemverilog id="tb-watchdog" title="tb_watchdog.sv"
// Testbench: the clean and the Trojan watchdog side by side on the same inputs.
module tb;
  logic clk = 0, rst_n = 0, kick = 0, bark_c, bark_t;
  logic [15:0] kdata = 0;
  logic [31:0] s = 32'd2026;             // xorshift32 state, seeded
  int kicks = 0, hits = 0, barks_c = 0, barks_t = 0, diffs = 0;
  watchdog #(.TROJAN(1'b0)) clean (.clk, .rst_n, .kick, .kdata, .bark(bark_c));
  watchdog #(.TROJAN(1'b1)) troj  (.clk, .rst_n, .kick, .kdata, .bark(bark_t));
  always #5 clk = ~clk;
  task automatic step(input logic k, input logic [15:0] d);
    @(negedge clk) begin kick = k; kdata = d; end
    @(posedge clk) #1;                     // let the outputs settle
    kicks += k; hits += (k && d == 16'hD00D);
    barks_c += bark_c; barks_t += bark_t; diffs += (bark_c != bark_t);
  endtask
  initial begin
    #12 rst_n = 1;
    repeat (1000000) begin                 // random test
      s ^= s << 13; s ^= s >> 17; s ^= s << 5;
      step(s[5:0] == 6'd0, s[31:16]);      // kick with probability 1/64
    end
    $display("random test: 1000000 cycles, %0d kicks, %0d carried 0xd00d",
             kicks, hits);
    $display("  cycles with a bark: clean %0d, trojan %0d, differences %0d",
             barks_c, barks_t, diffs);
    barks_c = 0; barks_t = 0; diffs = 0;
    step(1'b1, 16'hD00D);                  // directed test: the trigger value
    repeat (150) step(1'b0, 16'h0000);     // then no kicks for 150 cycles
    $display("directed test: one kick with 0xd00d, then 150 cycles without kicks");
    $display("  cycles with a bark: clean %0d, trojan %0d, differences %0d",
             barks_c, barks_t, diffs);
    $finish;
  end
endmodule
```

</details>

```text id="watchdog-out" output-of="watchdog_iv"
random test: 1000000 cycles, 15549 kicks, 0 carried 0xd00d
  cycles with a bark: clean 208145, trojan 208145, differences 0
directed test: one kick with 0xd00d, then 150 cycles without kicks
  cycles with a bark: clean 51, trojan 0, differences 51
```

A million random cycles exercised the watchdog thoroughly: it barked in 208,145 cycles, so both paths were covered many times over. The two designs never disagreed, because none of the 15,549 random kicks carried the value `0xD00D`. One directed kick with that value is enough to separate them: the clean watchdog's count reaches 0 on the 100th quiet cycle and it barks from then until the end of the test, 51 cycles in all, while the Trojan watchdog stays silent. Such a directed test is easy to write only for someone who already knows the trigger value.

## Why random testing misses rare triggers {#rare-triggers}

How lucky was the random test? Suppose each test vector puts a uniformly random value on the n bits that a comparator watches. The trigger fires on one value out of $2^n$, so

$$
P(\text{hit per vector}) = 2^{-n}.
$$

Vectors are independent, so the probability that all $N$ of them miss is

$$
P_{\text{miss}}(N) = \left(1 - 2^{-n}\right)^{N} \approx e^{-N/2^{n}},
$$

using $1 - x \approx e^{-x}$ for small $x$. Setting $P_{\text{miss}} = 1 - p$ and solving gives the number of vectors needed to hit the trigger with probability $p$:

$$
N_p = \frac{\ln(1-p)}{\ln\!\left(1-2^{-n}\right)} \approx 2^{n} \ln\frac{1}{1-p}.
$$

For $p = 0.99$, $\ln 100 \approx 4.6$, so a defender needs about 4.6 times $2^n$ random vectors. The program below evaluates these formulas for the watchdog and for wider triggers.

```python id="miss-prob" title="miss_prob.py"
# How often does random testing hit an n-bit comparator trigger?
import math

def p_miss(n, N):                  # N uniformly random vectors all miss
    return math.exp(N * math.log1p(-2.0 ** -n))

def vectors_for(n, p_hit):         # vectors needed to hit with probability p_hit
    return math.log1p(-p_hit) / math.log1p(-2.0 ** -n)

def duration(secs):
    hour, year = 3600, 365.25 * 86400
    if secs < hour:
        return "%.3g seconds" % secs
    return "%.3g hours" % (secs / hour) if secs < year else "%.3g years" % (secs / year)

print("watchdog run: 15549 kicks, n = 16, P(miss) = %.3f" % p_miss(16, 15549))
print(" n  P(hit) per vector  vectors for 99%  time at 1e6 vectors/s")
for n in (8, 16, 32, 48, 64):
    N = vectors_for(n, 0.99)
    print("%2d  %-17.3g  %-15.3g  %s" % (n, 2.0 ** -n, N, duration(N / 1e6)))
print("1e9 random vectors against n = 32: P(hit) = %.4f" % (1 - p_miss(32, 1e9)))
```

```text id="miss-prob-out" output-of="miss_prob"
watchdog run: 15549 kicks, n = 16, P(miss) = 0.789
 n  P(hit) per vector  vectors for 99%  time at 1e6 vectors/s
 8  0.00391            1.18e+03         0.00118 seconds
16  1.53e-05           3.02e+05         0.302 seconds
32  2.33e-10           1.98e+10         5.49 hours
48  3.55e-15           1.3e+15          41.1 years
64  5.42e-20           8.5e+19          2.69e+06 years
1e9 random vectors against n = 32: P(hit) = 0.2077
```

The watchdog's random test had a 78.9% chance of missing a 16-bit trigger, so a miss was the likely outcome. A 16-bit trigger is still too small to be safe for an attacker: about 302,000 random kicks find it with probability 99%. Each extra bit doubles the work. At a million vectors per second, a fast rate for RTL simulation of a small block, a 32-bit trigger needs hours, a 48-bit trigger decades and a 64-bit trigger millions of years. Figure 3 shows the whole family of curves.

![Probability that random testing has hit an n-bit comparator trigger, against the number of random vectors on a logarithmic axis from 1 to 10 to the 12. Four S-shaped curves for n = 8, 16, 24 and 32 bits rise from 0 to 1. Each curve crosses one half near 0.69 times 2 to the n vectors, so each step of 8 bits moves the curve 256 times further right. The 32-bit curve reaches only about 0.21 at 10 to the 9 vectors.](figures/miss-curve.svg)

*Figure 3. Probability of hitting an n-bit trigger after N random vectors, computed from the formula above. Each extra trigger bit doubles the number of vectors needed for the same probability.*

Three things make the real situation worse for the defender.

- **Internal nodes are not uniformly random.** A trigger built from internal signals that are each rarely 1 is rarer still. If a trigger is the AND of four independent internal nodes that are each 1 in one cycle out of ten, it fires in one cycle out of $10^4$ (correlated nodes can make it rarer or more common), even though it watches only four wires.
- **Sequences multiply.** A sequential trigger that needs $k$ rare events in consecutive cycles has probability close to the product of their probabilities. If its detector waits between events, the expected numbers of vectors only add.
- **Seeing the payload needs a check.** A test that activates the Trojan fails only if something compares the right output at the right time. The watchdog's payload is visible only after 100 cycles without a kick; a test that keeps kicking would activate the Trojan and still pass.

> [!WARNING] Coverage holes as clues
> A coverage report of the random test would show that the line `mute <= 1'b1` never ran and that `trig` never became 1. In a large design such reports list hundreds of unexercised lines and signals, most of them harmless error paths, and a Trojan's author writes the trigger to look like one of them. Coverage tells a defender where to look; it does not say which hole is malicious.

<Quiz id="q3" />

## Detecting Trojans before fabrication {#pre-silicon}

Detection methods split by when they run and what they need. Figure 4 arranges them along the design flow.

![Three bands from top to bottom. Before fabrication, on the RTL and netlist: code review and functional verification, structural analysis with UCI and FANCI, formal equivalence and security properties. After fabrication, on the chips: logic tests on rare nodes with MERO, fingerprints of power, delay and EM, destructive reverse engineering. In the field, at run time: monitors on security invariants, periodic resets against time bombs, scrambled inputs against cheat codes. A bracket on the right marks that a design-house Trojan can be found in all three bands; a second bracket marks that a foundry Trojan can be found only in the last two.](figures/detection-map.svg)

*Figure 4. Trojan detection methods, grouped by when they run. A foundry Trojan never appears in the RTL, so only the post-fabrication and run-time methods can see it.*

**Verification and review.** An RTL Trojan is source code, so it can be read, but a third-party block may have tens of thousands of lines and the Trojan may be one comparison that looks like a debug feature. Functional verification helps only when its tests drive the rare values.

**Structural analysis** looks for logic that almost never matters. In 2010, Hicks, Finnicum, King, Martin and Smith (IEEE S&P) proposed **unused circuit identification (UCI)**. During verification, UCI records pairs of signals connected through some logic; if the two carry the same value in every test, the logic between them never mattered and is flagged. In the watchdog, `mute` is 0 in every random test, so `bark` always equals `cnt == 0`, and UCI would flag the `!mute` term. Sturton, Hicks, Wagner and King (IEEE S&P 2011) then built Trojans in which no such pair stays equal during tests, and UCI missed them: a defence that relies on the defender's tests inherits the weakness of those tests.

Waksman, Suozzo and Sethumadhavan (ACM CCS 2013) removed the dependence on tests with **FANCI**. For each wire, FANCI considers the Boolean function that computes it from its inputs and measures each input's **control value**: the fraction of input combinations for which flipping that input changes the output. In an adder, flipping an input bit always changes the corresponding sum bit, a control value of 1. In an n-bit equality comparator, flipping one input matters only when the other $n-1$ inputs already match the constant, so

$$
\text{control value} = 2^{-(n-1)}.
$$

The watchdog's 16-bit comparator gives $2^{-15} \approx 3.05 \times 10^{-5}$ for each input, and the paper's example of a 64-bit comparator gives $2^{-63}$. FANCI estimates control values by sampling input combinations and flags wires whose inputs have very low values. On the Trust-Hub benchmark suite, a public collection of designs with inserted Trojans, it flagged the logic of every Trojan and, in most designs, fewer than 1% of all wires. A human must still examine the flagged wires, because legitimate wide comparators such as address decoders look the same. FANCI was evaded in turn: Zhang, Yuan and Xu (ACM CCS 2014, DeTrust) split a trigger's comparison into small pieces separated by registers, so that no single wire's function has a very low control value.

**Formal methods** prove properties instead of sampling behaviour. Equivalence checking proves that a netlist computes the same function as the RTL, which catches a Trojan added during synthesis. Properties can state security rules directly, such as "the privilege bit changes only on a trap" or "the key register never influences an output pin"; [verifying hardware security](/hardware-security-verification#properties) treats them. They check a design against a specification, so a Trojan written into the specification passes them.

<Quiz id="q4" />

## Detecting Trojans in the finished chips {#post-silicon}

After fabrication the defender has chips and no reliable view of what is inside them. Three families of methods remain.

**Logic testing aimed at rare nodes.** Chakraborty, Wolff, Paul, Papachristou and Bhunia (CHES 2009) proposed **MERO** (multiple excitation of rare occurrence). Random simulation of the netlist identifies the rare nodes, those that take one of their values only in a small fraction of cycles, and MERO builds a test set that drives each rare node to its rare value many times. If a trigger combines several rare nodes, this raises the chance that they line up together. It is weak against wide comparators on data that the tester cannot steer.

**Side-channel fingerprinting.** Transistors draw current when they switch and leak current when they do not, so a Trojan changes the chip's power consumption, electromagnetic emission and path delays even while dormant. In 2007, Agrawal, Baktir, Karakoyunlu, Rohatgi and Sunar (IEEE S&P) turned the tools of [power analysis](/correlation-power-analysis) around to detect Trojans.

- *Threat model.* The foundry or a distributor may add a Trojan to some chips. The defender measures a few chips from a batch and then verifies them destructively by delayering and imaging; these become the **golden chips**.
- *The obstacle.* Process variation changes transistor dimensions and thresholds from chip to chip, which alters power far more than a small Trojan does, so comparing total power fails.
- *The mechanism.* Process variation shifts the current of many transistors together, so genuine traces vary mostly along a few directions. The Karhunen-Loève expansion, which statisticians call principal component analysis, finds those directions from the golden traces. A Trojan adds current when its own logic switches, a different pattern, so what is left after projecting out the process directions reveals it.

The program below does this on simulated traces of 40 samples. A genuine trace is the circuit's signal, plus process variation along three fixed shapes (standard deviation 5% of the signal on the main one), plus small measurement noise. A Trojan adds a current of a given size, relative to the circuit's average, in every fourth sample. Thirty golden chips define the process subspace; thirty more set thresholds at the mean plus or minus four standard deviations, the envelope Agrawal et al. used.

```python id="fingerprint-core"
golden = chips(60)                               # trusted chips (checked destructively)
fit, calib = golden[:30], golden[30:]            # learn from 30, set thresholds on 30
mean = fit.mean(axis=0)
P = np.linalg.svd(fit - mean, full_matrices=False)[2][:K]   # process subspace

def residual(x):                                 # energy outside that subspace
    d = x - mean
    return np.sum((d - (d @ P.T) @ P) ** 2, axis=1)

def total(x):                                    # the naive test: total energy
    return x.sum(axis=1)
```

<details><summary>Full program</summary>

```python id="fingerprint-full" title="fingerprint.py"
# Side-channel fingerprinting on simulated power traces (seed 2026).
import numpy as np

rng = np.random.default_rng(2026)
T, K = 40, 3                                     # samples per trace, process directions
t = np.arange(T)
signal = 1.0 + 0.5 * np.sin(2 * np.pi * t / 10)  # the genuine circuit's power
basis = np.array([signal, np.cos(2 * np.pi * t / 20), (t - 20) / 20])
shape = (t % 4 == 1).astype(float)               # when the Trojan's gates switch

def chips(n, trojan=0.0):
    z = rng.normal(0, [0.05, 0.03, 0.03], size=(n, K))  # process variation
    noise = rng.normal(0, 0.002, size=(n, T))           # averaged measurement noise
    return signal + z @ basis + noise + trojan * shape

golden = chips(60)                               # trusted chips (checked destructively)
fit, calib = golden[:30], golden[30:]            # learn from 30, set thresholds on 30
mean = fit.mean(axis=0)
P = np.linalg.svd(fit - mean, full_matrices=False)[2][:K]   # process subspace

def residual(x):                                 # energy outside that subspace
    d = x - mean
    return np.sum((d - (d @ P.T) @ P) ** 2, axis=1)

def total(x):                                    # the naive test: total energy
    return x.sum(axis=1)

def flagged(score, x, two_sided):                # outside mean +- 4 sd of calib
    c = score(calib)
    lo, hi = c.mean() - 4 * c.std(), c.mean() + 4 * c.std()
    s = score(x)
    return int(np.sum((s > hi) | (two_sided & (s < lo))))

print("Trojan size  total power  KL residual   (chips flagged of 50)")
for a in (0.0, 0.01, 0.003, 0.001):
    x = chips(50, a)
    print("%-11s  %11d  %11d" % (a, flagged(total, x, True), flagged(residual, x, False)))
```

</details>

```text id="fingerprint-out" output-of="fingerprint"
Trojan size  total power  KL residual   (chips flagged of 50)
0.0                    0            0
0.01                   0           50
0.003                  0            2
0.001                  0            0
```

The Trojan of size 0.01 adds 1% of the circuit's average current in a quarter of the samples, raising a chip's total energy by 0.25%, a twentieth of the 5% process spread. The total-power test flags none of the 50 chips; the residual test flags all 50 and none of the 50 genuine chips. At size 0.003 the Trojan's leftover energy is comparable to the remaining measurement noise and only 2 chips are flagged; at 0.001 none are.

Agrawal et al. ran the same analysis on power traces simulated from synthesised RSA circuits with the area of about 27,909 two-input NAND gates. Their three Trojans were a 16-bit counter the size of 406 NAND gates, about 1.5% of the circuit; an 8-bit comparator with a register, 33 NAND gates or 0.12%; and a 3-bit combinational comparator of 3 NAND gates, about 0.01%. They modelled process variation by varying the cell library's parameters randomly by up to ±2%, ±5% and ±7.5%. The two larger Trojans separated clearly. For the smallest, with ±7.5% variation, they split each trace into 70 time windows and flagged a chip if any projection fell outside the $\mu \pm 4\sigma$ envelope in any window: all 49 Trojan chips were flagged, and 1 of 49 genuine chips was flagged by mistake, about 2%. These are simulation results; the paper notes that chips with hundreds of millions of transistors would need design-process changes.

The method needs golden chips, which are costly to obtain; process variation grows as transistors shrink while a Trojan stays small; and a dormant Trojan that draws almost no current leaves little to find. Jin and Makris (HOST 2008) fingerprinted **path delays** instead: extra load on a wire slows the paths through it. **Self-referencing** methods compare regions or time windows of the same chip and need no golden chip.

**Destructive reverse engineering** removes the package and then the metal layers one at a time, images each layer with an electron microscope and reconstructs the netlist. It finds extra cells and, with suitable imaging, changed doping: Sugawara and colleagues (CHES 2014) showed on a test chip that dopant-level circuits of the kind Becker et al. proposed can be made visible. It destroys the chip it checks and takes weeks per design.

> [!DEEPER] Going deeper
> Why does projecting out a few directions work? Write a trace as $x = s + V z + \tau u + e$, where $s$ is the genuine signal, the columns of $V$ are the shapes along which process variation moves the trace, $z$ is each chip's random variation, $u$ is the Trojan's current pattern with size $\tau$, and $e$ is measurement noise. Let the columns of $P$ be the leading principal components of the golden chips, which span the columns of $V$; then the projection $(I - PP^\top)$ removes $Vz$ however large it is. The program stores the same components as the rows of `P`, which is why it writes this projection as `d - (d @ P.T) @ P`. What remains is $\tau (I - PP^\top) u + (I - PP^\top) e$. The Trojan is detectable when $\tau^2 \lVert (I - PP^\top) u \rVert^2$ is large compared with the spread of the noise energy. Two lessons follow. A Trojan whose pattern happens to lie inside the process subspace, for example one that simply scales all currents, is invisible to this test. And reducing noise by averaging more measurements helps directly, which is why the paper speaks of averaged traces.

<Quiz id="q5" />

## A2: an analog Trojan in one cell {#a2}

The detection methods above assume that a Trojan is digital logic that occupies area and draws current. In 2016, Yang, Hicks, Dong, Austin and Sylvester (IEEE S&P) built a Trojan that breaks this assumption and fabricated it in a real processor. They called it **A2**, for analog attack.

**Threat model.** The attacker is the foundry, which receives the verified layout. It can extract a netlist from the layout with its everyday physical-verification tools, simulate it, and add a few transistors in empty space. Layouts are rarely full: empty space holds filler cells with no logic, which can be replaced without affecting function or timing. The design A2 attacked used 80% of its area.

**Mechanism.** The trigger is a **charge pump** attached to a victim wire. Every time the wire toggles, a small capacitor $C_\text{unit}$ is charged and then shares its charge with a larger capacitor $C_\text{main}$, raising the voltage on $C_\text{main}$ by a step

$$
\Delta V = \left(V_{DD} - V\right) \frac{C_\text{unit}}{C_\text{unit} + C_\text{main}},
$$

which shrinks as $V$ approaches the supply voltage $V_{DD}$. Leakage drains $C_\text{main}$ all the time. If the wire toggles rarely, leakage wins and the voltage stays near zero. If it toggles fast for many cycles in a row, the voltage climbs past the threshold of a **Schmitt trigger**, a comparator with a higher threshold for rising inputs than for falling ones, whose output forces a victim flip-flop to a chosen value through its set or reset input. When the toggling stops, the voltage leaks away and the trigger releases after a **retention time**. Pumps can be chained, each watching a different wire, so that the attack needs several fast-toggling phases in order.

**The attack on the OR1200 processor.** The victim flip-flop was the supervisor-mode bit. The victim wire was a signal that ordinary programs almost never toggle, such as the divide-by-zero flag, but that a user-mode program toggles every few cycles with a tight loop of divisions by zero. The program runs the loop, the capacitor charges, and the program finds itself in supervisor mode.

The program below models the trigger with friendly numbers: each toggle shares 15% of the remaining gap to the supply, leakage removes 1% of the voltage each cycle, and the trigger fires at 0.60 of the supply and releases at 0.30.

```python id="a2-model" title="a2_model.py"
# A toy model of A2's charge-pump trigger (voltages as fractions of the supply).
SHARE, LEAK = 0.15, 0.01      # charge shared per toggle, fraction leaked per cycle
ON, OFF = 0.60, 0.30          # Schmitt trigger: fires above ON, releases below OFF

def run(period, cycles=2000, v=0.0):
    """The victim wire toggles once every `period` cycles. Returns (fire cycle, peak)."""
    peak = 0.0
    for c in range(1, cycles + 1):
        if c % period == 0:
            v += SHARE * (1.0 - v)        # charge sharing: a smaller step as v rises
        v *= 1.0 - LEAK                   # leakage every cycle
        peak = max(peak, v)
        if v > ON:
            return c, v
    return None, peak

for period in (1, 2, 4, 8, 16, 64):
    fire, v = run(period)
    print("toggle every %2d cycles: " % period +
          ("fires after %d cycles" % fire if fire else "never fires, peak %.2f" % v))

v, c = ON, 0                              # retention: toggling stops just after firing
while v >= OFF:
    v, c = v * (1.0 - LEAK), c + 1
print("after the toggling stops the trigger stays on for %d cycles" % c)
```

```text id="a2-model-out" output-of="a2_model"
toggle every  1 cycles: fires after 6 cycles
toggle every  2 cycles: fires after 14 cycles
toggle every  4 cycles: fires after 28 cycles
toggle every  8 cycles: fires after 72 cycles
toggle every 16 cycles: never fires, peak 0.54
toggle every 64 cycles: never fires, peak 0.27
after the toggling stops the trigger stays on for 69 cycles
```

![Capacitor voltage, as a fraction of the supply, against clock cycles from 0 to 150, from the toy model. A dashed line at 0.60 marks the firing threshold and a dotted line at 0.30 the release threshold. With a toggle every cycle the voltage rises steeply and crosses 0.60 at cycle 6. With a toggle every 4 cycles it climbs in a staircase and crosses at cycle 28. With a toggle every 16 cycles it saw-tooths up to 0.51 by cycle 150 and stays below the threshold.](figures/a2-charge.svg)

*Figure 5. The toy charge pump. Only a wire that toggles fast enough for long enough lifts the voltage past the threshold; a slower wire settles below it however long it runs.*

What fires the trigger is a high toggle rate sustained for a few dozen cycles. Ordinary software never produces that rate on the victim wire; the author's loop does.

> [!DEEPER] Going deeper
> Each toggle rate has an equilibrium. If the wire toggles every $r$ cycles, the voltage just before a toggle settles where the charge added by one toggle equals the charge leaked over $r$ cycles. With $a$ the shared fraction and $q = (1 - \ell)^r$ the fraction that survives $r$ cycles of leakage at rate $\ell$, that voltage is
>
> $$
> V^{*} = \frac{a q}{1 - (1-a) q}.
> $$
>
> For $r = 16$ in the model this gives 0.46 before a toggle and a peak of 0.54 just after it, below the threshold of 0.60, so the trigger never fires. The real circuit's designers set $a$ with the ratio of the two capacitors and the leakage with the transistors they chose, which is how they tuned the toggle rate the trigger needs and its retention time.

**What the fabricated chips showed.** The processor was built in a 65 nm CMOS process in an area of 2.1 mm², and A2 took less than 0.08% of the chip's area. The trigger made of core transistors fired after 7.4 cycles of its input on average across 10 chips with the input toggling at 120 MHz, close to the 7 that circuit simulation predicted, and its retention time was about 1 µs; a variant built from larger input/output transistors held its charge for about 5 µs. On all 10 chips, at 6 temperatures from −25 °C to 100 °C, both attack programs overwrote their target bits: the one-stage attack set the supervisor bit, and the two-stage attack flipped a second status bit used as a test target; five programs from the MiBench embedded benchmark suite never fired the triggers. A digital counter-based trigger with the same behaviour needed 91 cells and 382 µm², about two orders of magnitude more; the smallest earlier digital privilege-escalation Trojan the authors cite needed 25 logic gates and 80 µm².

**Why the known defences miss it.**

- *Side-channel fingerprinting.* The trigger's power was estimated at 5.3 nW for the input/output variant and 0.5 µW for the core-only one, while the processor's measured power differed by milliwatts between programs. The added load delayed the victim wire by about 1.2 ps, about 0.03% of the 4 ns clock period.
- *Logic testing.* Ordinary code does not reach the toggle rate; the authors needed long runs of inline assembly. A test would also have to check the privilege bit at the right moment.
- *Visual inspection.* A2 is one cell among about 100,000 and looks like the others.
- *Pre-silicon analysis.* UCI, FANCI and formal checks see the RTL and the netlist, which A2 never touches.
- [*Split manufacturing*](/supply-chain-counterfeits-and-split-manufacturing#split-manufacturing), as proposed at the time, hides upper-layer wires from the untrusted foundry, while A2 needs one wire and one flip-flop in the lowest layers, which that foundry still builds.

The authors concluded that the most promising defence works at run time in the digital domain: check that security-critical state changes only through legal paths. A monitor that raises an alarm when the supervisor bit becomes 1 without a trap catches A2's payload whatever its trigger.

<Quiz id="q6" />

## Defences at run time and by design {#runtime-and-design}

Detection is never complete, so the remaining defences assume a Trojan may be present and make it harmless, or make insertion harder.

**Run-time monitors.** Small monitors from a trusted team watch invariants of the untrusted design: the privilege bit changes only on a trap or a return from trap, a bus transaction carries the requester's real identity, the watchdog barks when its counter reaches 0. A monitor must be small enough to [verify formally](/hardware-security-verification#formal) and out of the attacker's reach. Its cost is area, an extra path to the security state, and the work of choosing invariants that cover the payloads that matter.

**Silencing triggers.** Waksman and Sethumadhavan (IEEE S&P 2011) assumed an untrusted designer of a block whose triggers arrive through its inputs. **Power resets** defeat time bombs: if the block is reset more often than the longest run the validation team has tested, a counter-based trigger is cleared before it fires. A 32-bit cycle counter at 100 MHz wraps after about 43 seconds, so a block reset every few seconds never reaches it. **Data obfuscation** defeats single-value cheat codes: values entering the block are encrypted or masked in a way its computation tolerates, so the attacker cannot predict what its comparator sees. **Sequence breaking** reorders or interleaves independent operations so that a planned sequence does not arrive intact. None of these helps against an always-on or analog Trojan.

**Making insertion hard.** A foundry Trojan needs empty space and an understanding of the layout. **Built-in self-authentication** (Xiao and Tehranipoor, HOST 2013) fills unused space with small logic cells wired into a self-test with a fixed signature, which changes if any cell is removed or altered. **Split manufacturing** keeps part of the wiring away from the untrusted foundry, and **logic locking** adds key-controlled logic gates so that the foundry's copy does not work without a key loaded after fabrication; [split manufacturing](/supply-chain-counterfeits-and-split-manufacturing#split-manufacturing) and [logic locking and the SAT attack](/logic-locking-and-the-sat-attack#key-gates) treat both. A **trusted foundry**, owned or audited by the customer, removes the fabrication threat at a high price and usually at older process nodes.

No single method covers every branch of Figure 1. A practical programme combines review and formal properties against design-house Trojans, structural analysis of third-party IP, fingerprinting and sampled reverse engineering against the foundry, and run-time monitors on the few state bits whose corruption would be catastrophic.

<Quiz id="q7" />

## A last exercise {#last-exercise}

**Problem.** A verification team can afford $10^{10}$ random test vectors on a block. An attacker wants a combinational comparator trigger that this campaign misses with probability at least 0.99, assuming the comparator's inputs are uniformly random during testing. What is the smallest trigger width n that achieves this, and how does the answer change if the team learns to steer the comparator's input bus and can try one value per vector in order?

> [!SOLUTION] Show solution
>
> 1. The miss probability is $P_{\text{miss}} = (1 - 2^{-n})^{N} \approx e^{-N/2^n}$ with $N = 10^{10}$.
> 2. The attacker needs $e^{-N/2^n} \ge 0.99$, that is $N/2^n \le -\ln 0.99 \approx 0.01005$.
> 3. So $2^n \ge 10^{10} / 0.01005 \approx 9.95 \times 10^{11}$, and $n \ge \log_2(9.95 \times 10^{11}) \approx 39.86$.
> 4. The smallest width is therefore 40 bits. Check: $2^{40} \approx 1.1 \times 10^{12}$ gives $P_{\text{miss}} \approx e^{-0.0091} \approx 0.991$, while 39 bits gives about 0.982.
> 5. With steering, the team tries $N$ distinct values, so $P_{\text{miss}} = 1 - N/2^n$. The condition $1 - 10^{10}/2^n \ge 0.99$ gives $2^n \ge 10^{12}$, again $n \ge 39.86$ and 40 bits; for 40 bits, $P_{\text{miss}} = 1 - 10^{10}/2^{40} \approx 0.991$.
> 6. Random and steered testing differ only when $N$ approaches $2^n$. Against a wide trigger, neither is enough, and the defender needs structural analysis, monitors or the physical methods of this chapter.

The next chapter, [the hardware supply chain](/supply-chain-counterfeits-and-split-manufacturing), turns from added circuits to whole chips that are not what they claim to be: recycled, remarked, overproduced and cloned parts, and the split-manufacturing and provenance techniques that answer them.
