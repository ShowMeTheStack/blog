---
title: "Why Faults Happen: Setup-Time Violations, Clock and Voltage Glitches"
slug: "why-faults-happen-timing-violations"
date: "2026-12-24"
updated: "2026-12-24"
description: "Most fault injection works by making a register sample its input before the input has settled. This chapter derives the timing budget of a path, shows how a shortened clock cycle or a lowered supply voltage breaks it, and fixes the vocabulary used for faults."
tags: [hardware-security, fault-injection, setup-time, clock-glitch, voltage-glitch, timing-analysis]
series: "hardware-security"
series_order: 121
teaches: [hws-setup-time-violation, hws-clock-glitch-mechanism, hws-voltage-glitch-mechanism, hws-fault-vocabulary]
mentions: [propagation-setup-hold]
prerequisites: [software-visible-power-channels]
merged_from: []
---

A digital chip computes correctly only under conditions its designers checked before the chip was made: the clock never ticks faster than a certain rate, the supply voltage stays inside a stated range, and the temperature stays within limits. Under those conditions every signal reaches its destination register before the clock edge at which the register samples it. A fault injection attack breaks one of these conditions on purpose, at a moment the attacker chooses, so that the chip stores a wrong value and the software running on it skips a check or computes a wrong result.

This chapter explains the mechanism behind the cheapest and most common techniques. Overclocking, clock glitches, underfeeding, voltage glitches and overheating all produce the same event inside the chip: a register samples its input before the input has settled.

**Prerequisites:** setup time, hold time and propagation delay as introduced for [synchronous buses](/bus-structure-and-operation#prop-setup-hold). [Software-visible power channels](/software-visible-power-channels) treated the supply as something to measure; in this part of the series it becomes something to disturb.

## Registers sample their inputs at a clock edge {#register-timing}

Every fault in this chapter comes down to a register sampling its input at the wrong moment, so the timing of a register needs precise terms.

A synchronous circuit is built from registers, made of flip-flops that each store one bit, separated by combinational logic such as adders and multiplexers. One clock signal reaches every register. At each rising edge, every flip-flop copies the value at its input D to its output Q and holds it there until the next edge. Between edges the combinational logic computes the next values from the register outputs, and those values must be ready at the register inputs before the next edge arrives.

Three times describe a flip-flop and two describe the logic between flip-flops:

- **Clock-to-Q delay** $t_{cq}$: the new value appears at Q this long after the edge.
- **Setup time** $t_{su}$: the input must be stable for at least this long before the edge.
- **Hold time** $t_h$: the input must stay stable for at least this long after the edge.
- **Propagation delay** $t_{\max}$: the longest time the logic takes to produce its final output after its inputs change.
- **Contamination delay** $t_{\min}$: the shortest time after which the logic output can start to change.

Setup and hold time together define a small window around each edge in which the input must not change. The [bus chapter](/bus-structure-and-operation#prop-setup-hold) used this window to set the speed of a bus; here the same window decides whether a chip under attack computes correctly. The delays below are friendly numbers in nanoseconds; real flip-flops are much faster, but the inequalities are the same.

## The timing budget of a path {#timing-budget}

A register pair A, B feeds an 8-bit ripple-carry adder, and the sum is stored in register R (Figure 1). Everything starts at a rising edge, the **launch edge**. The sum must be stable at R's input one setup time before the next rising edge, the **capture edge**. With clock period $T$ the requirement is

$$
T \ge t_{cq} + t_{\max} + t_{su}.
$$

The longest path through the logic is the **critical path**, and the amount by which $T$ exceeds the right-hand side is the **slack**. Positive slack means the path fits, with that much time to spare.

The model uses these delays: $t_{cq} = 0.5$ ns, an XOR gate 0.5 ns, the carry logic of one bit 1.0 ns, and $t_{su} = 0.5$ ns. Bit $i$ of the sum is $s_i = a_i \oplus b_i \oplus c_i$. The carry into the next bit equals $c_i$ when $a_i \ne b_i$ (the bit **propagates** the carry), and it is known from $a_i$ and $b_i$ alone when they are equal (the bit **generates** or **kills** a carry). The longest path forms $a_0 \oplus b_0$, passes the carry through the carry logic of bits 0 to 6, and forms $s_7$:

$$
t_{\max} = 0.5 + 7 \times 1.0 + 0.5 = 8.0 \text{ ns}.
$$

The minimum period is $0.5 + 8.0 + 0.5 = 9.0$ ns, so the highest clock frequency is $1/(9.0\text{ ns}) \approx 111$ MHz. Clocked at 100 MHz, a period of 10 ns, the path has 1.0 ns of slack.

![Registers A and B feed an 8-bit ripple-carry adder whose sum goes to register R. Below, a time line from the launch edge to the capture edge 10 ns later, split into clock-to-Q, adder logic, setup and slack.](figures/critical-path.svg)

*Figure 1. The budget of the adder path at a 10 ns clock. The path uses 9.0 ns and leaves 1.0 ns of slack.*

The clock does not reach every register at exactly the same instant, and the difference is called **skew**. If the capture clock arrives $\delta$ later than the launch clock, the path gains that time and the requirement becomes $T \ge t_{cq} + t_{\max} + t_{su} - \delta$; if it arrives earlier, $\delta$ is negative and the path loses time. Edge-to-edge variation of the clock, called **jitter**, is subtracted as a further margin. Designers also check the inequality at the slow corner: the lowest allowed supply, the worst temperature and the slowest transistors that manufacturing can produce; in older processes the hottest temperature is slowest, while in many recent ones at low supply the coldest is, an effect called temperature inversion. The slack left over at normal conditions is the **guardband**, and a timing fault attack works by using it up.

The hold time gives a second constraint, on the same edge. Data launched at an edge must not reach the next register before that register's hold time has passed:

$$
t_{cq} + t_{\min} \ge t_h + \delta.
$$

The period $T$ does not appear. A chip with a hold violation fails at every clock frequency, whereas a setup violation always disappears when the clock is slowed down. Fault injection by clock and voltage works on the setup side, because the attacker can shorten the period or lengthen the delays.

**Problem.** A 16-bit ripple-carry adder built from the same logic gates sits between the same kind of registers. What is its minimum clock period, and what is its highest clock frequency?

> [!SOLUTION] Show solution
>
> 1. The longest path forms $a_0 \oplus b_0$, passes the carry through the carry logic of bits 0 to 14 and forms $s_{15}$:
>
>    $$
>    \begin{aligned}
>    t_{\max} &= 0.5 + 15 \times 1.0 + 0.5\\
>    &= 16.0 \text{ ns}.
>    \end{aligned}
>    $$
>
> 2. Add clock-to-Q and setup:
>
>    $$
>    T_{\min} = 0.5 + 16.0 + 0.5 = 17.0 \text{ ns}.
>    $$
>
> 3. The highest frequency is $1/(17.0\text{ ns}) \approx 58.8$ MHz. Doubling the width almost halves the frequency, because the carry chain is the critical path. Carry-lookahead adders exist to shorten exactly this chain.

<Quiz id="q1" />

<Quiz id="q2" />

## What a register latches when setup is violated {#violated-setup}

When data arrive late, a flip-flop samples whatever its input shows during the window, and each bit can end up in one of three ways. A bit that has not yet started to change still shows its old value, so the flip-flop keeps the old value. A bit that has finished changing is captured correctly. A bit that changes inside the window can leave the flip-flop **metastable**, with its output between 0 and 1 for a while before it falls to one side. The model uses the simplest rule that covers the first two cases: a bit that has not settled by the deadline $T - t_{su}$ keeps the value the register held before.

Which bits settle late depends on the operands. A carry ripples only as far as a run of propagating bits lets it, so 0x10 + 0x01 settles within a few nanoseconds, while 0x7F + 0x01 = 0x80 must carry from bit 0 all the way to bit 7. In this model a propagating bit's carry out is final only when its carry in is, even a carry of 0, so the worst case is a pair whose bits all propagate, such as 0xFF + 0x00, where bit 7 settles at $t_{cq} + t_{\max} = 8.5$ ns. In 0x7F + 0x01, bit 0 generates its carry from $a_0$ and $b_0$ alone, so bit 7 settles 0.5 ns sooner, at 8.0 ns. The function `settle_times` computes, for given operands, when each sum bit settles, and `capture` returns what R latches. It counts a bit as settled when every signal the bit depends on is final.

```python title="timing.py" id="timing-core"
# When does each bit of an 8-bit ripple-carry sum settle?
T_CQ, D_XOR, D_CARRY, T_SU = 0.5, 0.5, 1.0, 0.5   # delays in ns

def settle_times(a, b, n=8, scale=1.0):
    """Time after the clock edge at which each sum bit holds its final value."""
    t_p = (T_CQ + D_XOR) * scale        # a_i XOR b_i is ready
    t_c, times = 0.0, []                # the carry into bit 0 is a constant 0
    for i in range(n):
        times.append(max(t_p, t_c) + D_XOR * scale)
        if (a >> i & 1) != (b >> i & 1):     # propagate: wait for the carry in
            t_c = max(t_p, t_c) + D_CARRY * scale
        else:                                # generate or kill: known early
            t_c = (T_CQ + D_CARRY) * scale
    return times

def capture(a, b, old, period, n=8, scale=1.0):
    """What the result register latches at the next edge; late bits keep old."""
    new = (a + b) % (1 << n)
    deadline = period - T_SU * scale
    late = [i for i, t in enumerate(settle_times(a, b, n, scale)) if t > deadline]
    got = new
    for i in late:
        got = (got & ~(1 << i)) | (old & (1 << i))
    return got, late
```

A short driver prints three additions at the normal 10 ns period and at a glitched 7 ns period, with R holding 0x55 before each addition. It also finds the slowest bit over all 65,536 operand pairs.

<details><summary>Full program</summary>

```python title="adder.py" id="adder"
from timing import T_SU, capture, settle_times

OLD = 0x55                                   # what the result register held
PAIRS = [(0x10, 0x01), (0x3F, 0x01), (0x7F, 0x01)]

worst = max(max(settle_times(a, b)) for a in range(256) for b in range(256))
print(f"slowest bit over all 65536 pairs: {worst} ns, "
      f"minimum period {worst + T_SU} ns")
for period in (10.0, 7.0):
    print(f"clock period {period} ns, register held 0x{OLD:02X}")
    for a, b in PAIRS:
        got, late = capture(a, b, OLD, period)
        slow = max(settle_times(a, b))
        print(f"  0x{a:02X} + 0x{b:02X} = 0x{(a + b) % 256:02X}"
              f"  latched 0x{got:02X}  slowest {slow} ns  late {late}")
```

</details>

```text id="adder-out"
slowest bit over all 65536 pairs: 8.5 ns, minimum period 9.0 ns
clock period 10.0 ns, register held 0x55
  0x10 + 0x01 = 0x11  latched 0x11  slowest 3.0 ns  late []
  0x3F + 0x01 = 0x40  latched 0x40  slowest 7.0 ns  late []
  0x7F + 0x01 = 0x80  latched 0x80  slowest 8.0 ns  late []
clock period 7.0 ns, register held 0x55
  0x10 + 0x01 = 0x11  latched 0x11  slowest 3.0 ns  late []
  0x3F + 0x01 = 0x40  latched 0x40  slowest 7.0 ns  late [6]
  0x7F + 0x01 = 0x80  latched 0x40  slowest 8.0 ns  late [6, 7]
```

The worst pair settles at 8.5 ns, so the minimum period is 9.0 ns, as derived above. At 10 ns every sum is right. At 7 ns the deadline is $7.0 - 0.5 = 6.5$ ns, and the three additions behave differently.

- 0x10 + 0x01 settles by 3.0 ns and is captured correctly.
- In 0x3F + 0x01 = 0x40, bit 6 settles at 7.0 ns, too late, so R keeps its old bit 6. The old value 0x55 has bit 6 set, and so does the correct sum, so R still holds the right answer. The timing was violated, yet the stored result is correct.
- In 0x7F + 0x01 = 0x80, bits 6 and 7 are late. R keeps bit 6 = 1 and bit 7 = 0 from 0x55 and latches 0x40 where 0x80 was due.

Three properties of timing faults show up already in this example. They hit the ends of the longest paths first, here the high bits of the sum. Whether they occur depends on the data being processed. And the wrong value depends on what the register held before, so a timing fault is often neither a clean bit flip nor a random value.

> [!DEEPER] Going deeper
>
> **Metastability.** A flip-flop stores its bit in latches, each a pair of cross-coupled inverters with a balance point between 0 and 1. An input that changes inside the window can leave it near that point, and it drifts away at a rate set by the gain of the inverters. The probability that it is still undecided after a time $t$ falls exponentially in $t$, which is why circuits that sample signals from another clock domain use two flip-flops in a row (a synchroniser). Under a glitch, a metastable bit may resolve either way, so repeated identical glitches do not always give identical faults.
>
> **Hazards.** Real logic can show short false transitions, called hazards, before it settles, because signals reach a logic gate along paths of different length. A late bit can therefore be captured as neither its old nor its new value. The model ignores hazards; they make real fault behaviour noisier than the model's.
>
> **Fault sensitivity.** Because the deadline at which a bit fails depends on the data, the intensity at which a fault first appears is itself data dependent. Li and co-authors turned this into an attack in 2010 (CHES), fault sensitivity analysis: the attacker records only the glitch intensity at which the output first goes wrong, and that threshold correlates with key-dependent intermediate values. The faulty output value is not needed.

## Clock glitches: one short cycle at a chosen moment {#clock-glitch}

An attacker who supplies the clock controls $T$ directly, and many microcontrollers and smart cards take their clock from an external pin. **Overclocking** feeds a faster clock for the whole run, so every cycle is shortened; its intensity is the frequency. A **clock glitch** shortens one cycle or a few, for example by inserting an extra edge, so the fault lands in a chosen cycle; its intensity is how short that cycle is. Yuce, Schaumont and Witteman compare these techniques in their 2018 survey of fault attacks on embedded software (Journal of Hardware and Systems Security).

Figure 2 shows a glitch on the adder. The cycle that begins at 10 ns is cut to 7 ns, so the capture edge arrives at 17 ns instead of 20 ns. Bit 7 of 0x7F + 0x01 settles at $10 + 8.0 = 18.0$ ns, after the early edge, and R keeps the old bit.

![Nominal and glitched clocks over 0 to 30 ns, and bit 7 of the sum below them. The glitched clock rises early at 17 ns instead of 20 ns, while bit 7 settles only at 18 ns.](figures/clock-glitch.svg)

*Figure 2. A glitched edge at 17 ns, 3 ns early. Bit 7 of 0x7F + 0x01 settles at 18 ns, so the early edge latches the old bit. The orange mark is the setup window before that edge.*

Values launched at the early edge have a full period before the following edge, so a single glitch produces one cycle of wrong captures. The spatial precision is low, because the clock reaches every register. On a processor, however, the chosen cycle picks an instruction, and the registers with long paths in that cycle fail: the instruction word arriving from memory, a comparison result that decides a branch, or a loaded value. Boulifa, Di Natale and Maistri point out in their 2025 review that this is how timing precision partly turns into spatial precision. How such a wrong bit becomes a skipped or altered instruction is the subject of [the fault models chapter](/fault-models#instruction-skip).

To see how the glitch intensity sets the size of the fault, the next program glitches one addition per trial, 10,000 random additions per setting, and sweeps the length of the shortened cycle from 10 ns down to 2 ns. Before each trial R holds the previous sum. The seed is fixed, so every run gives the same numbers.

```python title="sweep.py" id="sweep"
import numpy as np
from timing import capture

SEED, N = 2026, 10_000
OPS = [(int(a), int(b)) for a, b in
       np.random.default_rng(SEED).integers(0, 256, size=(N, 2))]

def campaign(period):
    """Glitch one addition per trial; count faulted results and wrong bits."""
    old, faulted, bits = 0, 0, 0
    for a, b in OPS:
        got, _ = capture(a, b, old, period)
        wrong = got ^ ((a + b) % 256)
        faulted += wrong != 0
        bits += bin(wrong).count("1")
        old = (a + b) % 256           # the register holds the previous sum
    return faulted, bits

if __name__ == "__main__":
    print(f"seed {SEED}, {N} random additions, one glitched cycle each")
    print("period  faulted  wrong bits per faulted sum")
    for p in (10.0, 9.0, 8.5, 8.0, 7.5, 7.0, 6.0, 5.0, 4.0, 3.0, 2.0):
        f, bits = campaign(p)
        print(f"{p:5.1f}  {100 * f / N:6.2f}%  {bits / f if f else 0:.2f}")
```

```text id="sweep-out"
seed 2026, 10000 random additions, one glitched cycle each
period  faulted  wrong bits per faulted sum
 10.0    0.00%  0.00
  9.0    0.00%  0.00
  8.5    0.23%  1.00
  8.0    0.68%  1.00
  7.5    1.17%  1.08
  7.0    2.52%  1.12
  6.0    7.79%  1.21
  5.0   19.38%  1.28
  4.0   45.37%  1.38
  3.0   82.54%  1.82
  2.0   99.18%  3.53
```

Figure 3 plots the second column. At 9.0 ns and above nothing fails. Just below it the faults are rare and small: at 8.5 ns, 0.23% of the additions go wrong and every one of them in exactly one bit, because only operand pairs in which bits 0 to 6 all propagate miss the deadline, and only in the top bit. As the cycle shrinks, more operand pairs fail and each failure involves more bits: 7.79% at 6 ns with 1.21 wrong bits on average, 45.37% at 4 ns, and 99.18% at 2 ns with 3.53 wrong bits.

![The percentage of glitched additions that latch a wrong sum against the glitched clock period from 2 to 10 ns: zero down to the minimum period of 9.0 ns, then rising steeply to nearly all additions at 2 ns.](figures/glitch-sweep.svg)

*Figure 3. Share of glitched additions that latch a wrong sum in the sweep. Faults start just below the 9.0 ns minimum period and grow as the cycle gets shorter.*

A gradual change in intensity gives a gradual change in the faults. Yuce and co-authors call this **biased fault behaviour**, and they name the intensity at which faults first appear the **fault sensitivity** of the hardware. Agoyan and co-authors observed the same relation between the duration of the clock disturbance and the number of faulty bits on an AES circuit in an FPGA (CARDIS 2010). An attacker therefore starts mild and strengthens the glitch until faults confined to one bit or one byte appear, which is what [differential fault analysis](/differential-fault-analysis-on-aes) needs.

The technique needs an external clock input: a chip that generates its clock internally, from an oscillator or a phase-locked loop, cannot be glitched through a pin, as Yuce and co-authors and Breier and Hou (IEEE Access, 2022) both point out.

<Quiz id="q3" />

## Lower voltage, slower logic {#voltage-delay}

The supply voltage sets the speed of every logic gate, so an attacker who controls the supply controls $t_{\max}$. A CMOS logic gate switches by charging or discharging the capacitance of the wires and gate inputs it drives, through its transistors. The current a transistor delivers grows with how far the supply $V_{DD}$ exceeds its **threshold voltage** $V_{th}$, the voltage at which it starts to conduct. A lower supply means less current and a slower charge, so every logic gate, and therefore every path, gets slower. Sakurai and Newton's alpha-power law (IEEE Journal of Solid-State Circuits, 1990) describes the gate delay $t_d$ as

$$
t_d \propto \frac{V_{DD}}{(V_{DD} - V_{th})^{\alpha}}.
$$

The exponent $\alpha$ is 2 in the classic square-law model of a long-channel transistor and smaller for short-channel transistors, whose carriers reach a saturation velocity. The model in this chapter uses $V_{th} = 0.35$ V, $\alpha = 1.3$ and a nominal supply of 1.0 V, values picked for the example, and scales every delay of the adder, including the setup time, by the factor $t_d(V)/t_d(1.0\text{ V})$. At 0.90 V the factor is 1.118, so the critical path's 9.0 ns budget (clock-to-Q, logic and setup) grows to 10.06 ns and no longer fits in a 10 ns period.

**Underfeeding** holds the supply low for the whole run; like overclocking it is global, with the voltage level as its intensity. Yuce and co-authors list overheating among the techniques that cause setup-time violations in the same way, with the ambient temperature as intensity.

The next program computes, at five supply voltages, the delay factor, the critical-path delay, the slack and what R latches for 0x7F + 0x01, and then finds by bisection where the critical path and this addition fail. Its sensor column belongs to the [defences](#defences), and the function `factor` it imports is the alpha-power law, added to the model file.

<details><summary>Full program</summary>

```python title="timing.py" id="timing-full"
# When does each bit of an 8-bit ripple-carry sum settle?
T_CQ, D_XOR, D_CARRY, T_SU = 0.5, 0.5, 1.0, 0.5   # delays in ns

def settle_times(a, b, n=8, scale=1.0):
    """Time after the clock edge at which each sum bit holds its final value."""
    t_p = (T_CQ + D_XOR) * scale        # a_i XOR b_i is ready
    t_c, times = 0.0, []                # the carry into bit 0 is a constant 0
    for i in range(n):
        times.append(max(t_p, t_c) + D_XOR * scale)
        if (a >> i & 1) != (b >> i & 1):     # propagate: wait for the carry in
            t_c = max(t_p, t_c) + D_CARRY * scale
        else:                                # generate or kill: known early
            t_c = (T_CQ + D_CARRY) * scale
    return times

def capture(a, b, old, period, n=8, scale=1.0):
    """What the result register latches at the next edge; late bits keep old."""
    new = (a + b) % (1 << n)
    deadline = period - T_SU * scale
    late = [i for i, t in enumerate(settle_times(a, b, n, scale)) if t > deadline]
    got = new
    for i in late:
        got = (got & ~(1 << i)) | (old & (1 << i))
    return got, late


# Gate delay against supply voltage: the alpha-power law (Sakurai and Newton).
V_NOM, V_TH, ALPHA = 1.0, 0.35, 1.3


def factor(v):
    """Delay at supply v relative to the delay at V_NOM."""
    d = lambda x: x / (x - V_TH) ** ALPHA
    return d(v) / d(V_NOM)
```

</details>

```python title="undervolt.py" id="undervolt"
from timing import T_SU, capture, factor, settle_times

PERIOD, SENSOR = 10.0, 9.4              # clock period, replica path at 1.0 V (ns)
CRIT = max(settle_times(0xFF, 0x00)) + T_SU     # critical path: 9.0 ns at 1.0 V

print("V     factor  path ns  slack  sensor  0x7F+0x01")
for v in (1.00, 0.95, 0.90, 0.85, 0.80):
    s = factor(v)
    got, _ = capture(0x7F, 0x01, 0x55, PERIOD, scale=s)
    alarm = "ALARM" if SENSOR * s > PERIOD else "quiet"
    print(f"{v:.2f}  {s:.3f}   {CRIT * s:5.2f}  {PERIOD - CRIT * s:5.2f}"
          f"  {alarm}   0x{got:02X}")


def lowest(ok, lo=0.5, hi=1.0):         # lowest voltage at which ok(v) holds
    for _ in range(60):
        mid = (lo + hi) / 2
        lo, hi = (lo, mid) if ok(mid) else (mid, hi)
    return hi


add_ok = lambda v: capture(0x7F, 0x01, 0x55, PERIOD, scale=factor(v))[0] == 0x80
print(f"path fails below {lowest(lambda v: CRIT * factor(v) <= PERIOD):.3f} V")
print(f"0x7F + 0x01 fails below {lowest(add_ok):.3f} V")
print(f"sensor alarms below {lowest(lambda v: SENSOR * factor(v) <= PERIOD):.3f} V")
```

```text id="undervolt-out"
V     factor  path ns  slack  sensor  0x7F+0x01
1.00  1.000    9.00   1.00  quiet   0x80
0.95  1.054    9.49   0.51  quiet   0x80
0.90  1.118   10.06  -0.06  ALARM   0x80
0.85  1.195   10.76  -0.76  ALARM   0x00
0.80  1.290   11.61  -1.61  ALARM   0x00
path fails below 0.905 V
0x7F + 0x01 fails below 0.861 V
sensor alarms below 0.942 V
```

The slack falls from 1.00 ns at 1.0 V to 0.51 ns at 0.95 V and is negative at 0.90 V; the critical path fails below 0.905 V. The addition 0x7F + 0x01 still computes correctly at 0.90 V, however, and fails only below 0.861 V. At 0.85 V it latches 0x00, because bit 7 keeps the 0 that 0x55 has in that position. Just below the threshold only the rare operands that exercise the longest paths fail, in one or a few bits. Selmane, Guilley and Danger used this effect in 2008 (EDCC): by underpowering a smart card computing AES they reproduced the fault model that Piret and Quisquater's differential fault analysis assumes.

![Budget of the critical path (clock-to-Q, logic, setup) and delay of a slightly slower sensor path against supply voltage. Both rise as the voltage falls and cross the dashed clock-period line below the shaded operating range, the sensor first.](figures/delay-voltage.svg)

*Figure 4. Delay against supply voltage in the alpha-power model. The critical path crosses the 10 ns period at 0.905 V; the sensor path, used as a defence later in the chapter, crosses it at 0.942 V.*

**Problem.** In the same model the factor at 0.85 V is $0.85/(0.85 - 0.35)^{1.3}$ divided by $1.0/(1.0 - 0.35)^{1.3}$. Does the critical path's 9.0 ns budget fit in a 10 ns period at 0.85 V, and what is the highest clock frequency at that voltage?

> [!SOLUTION] Show solution
>
> 1. Compute the two delay terms:
>
>    $$
>    \begin{aligned}
>    \frac{0.85}{0.50^{1.3}} &= \frac{0.85}{0.4061} = 2.093,\\
>    \frac{1.0}{0.65^{1.3}} &= \frac{1.0}{0.5712} = 1.751.
>    \end{aligned}
>    $$
>
> 2. The factor is $2.093 / 1.751 = 1.195$, so the critical path takes $9.0 \times 1.195 = 10.76$ ns. That is more than 10 ns, so the path fails, as the program's row for 0.85 V shows.
>
> 3. The highest safe frequency at 0.85 V is $1/(10.76\text{ ns}) \approx 92.9$ MHz. A chip that must work at 0.85 V has to be clocked about 7% slower.

<Quiz id="q4" />

## Voltage glitches: depth, width and timing {#voltage-glitch}

A **voltage glitch** lowers the supply only briefly, so like a clock glitch it can be aimed at one cycle. Yuce and co-authors describe its intensity by three parameters: the glitch voltage (how deep the dip goes), its width and its offset from the clock edge. Saß, Mitev and Sadeghi (USENIX Security 2023) define a voltage fault as leaving the specified operating range for a controlled time; for a chip specified for 3.0 to 3.5 V, any drop into the range from 0.0 to 2.9 V qualifies. Breier and Hou rate voltage glitching the cheapest technique, needing little more than wires and a power source, provided the attacker can reach the supply line. Decoupling capacitors on that line smooth fast changes, and Yuce and co-authors note that removing them makes glitching more effective, so they are part of the defence. A disturbed supply can also corrupt a memory read, and a deep enough dip resets the chip.

A path does not need the supply to stay low for the whole cycle to fail. Suppose the path needs $d$ ns at full voltage and the dip, at voltage $V$, overlaps its cycle for $L$ ns. During the overlap the path makes progress at the rate $1/s(V)$, where $s(V)$ is the delay factor, and at the full rate for the rest of the cycle. The path finishes in time if

$$
(T - L) + \frac{L}{s(V)} \ge d.
$$

The next program applies this to eight 10 ns cycles of a toy routine. The fifth cycle carries a 9 ns path, for example the comparison that decides a branch, and the other cycles need 4 ns. Dips of 6 ns at four depths start at offsets from 30 to 55 ns in 1 ns steps. The chip has a sampling brown-out detector that reads the supply at 10, 30, 50 and 70 ns and resets the chip if it reads less than 0.85 V.

```python title="window.py" id="window"
from timing import factor

PERIOD, WIDTH = 10.0, 6.0             # clock period and dip width (ns)
PATHS = [4, 4, 4, 4, 9, 4, 4, 4]      # path delay in each cycle at 1.0 V (ns)
SAMPLES, TRIP = (10, 30, 50, 70), 0.85   # brown-out detector: samples (ns), trip (V)

def faulted(offset, v):
    """Cycles whose path misses the edge when the supply dips to v."""
    bad = []
    for k, d in enumerate(PATHS):
        start = k * PERIOD
        inside = max(0.0, min(start + PERIOD, offset + WIDTH) - max(start, offset))
        if (PERIOD - inside) + inside / factor(v) < d:   # progress made in time
            bad.append(k + 1)
    return bad

print("dip offset 30 to 55 ns; F = fault, D = detected, . = no effect")
for v in (0.90, 0.80, 0.70, 0.60):
    row = ""
    for off in range(30, 56):
        seen = v < TRIP and any(off <= t <= off + WIDTH for t in SAMPLES)
        row += "D" if seen else ("F" if faulted(off, v) else ".")
    print(f"{v:.2f} V  {row}")
print("faulted cycles at 0.70 V, offset 41 ns:", faulted(41, 0.70))
```

```text id="window-out"
dip offset 30 to 55 ns; F = fault, D = detected, . = no effect
0.90 V  ..........................
0.80 V  D........FFFFFDDDDDDD.....
0.70 V  D......FFFFFFFDDDDDDD.....
0.60 V  D.....FFFFFFFFDDDDDDD.....
faulted cycles at 0.70 V, offset 41 ns: [5]
```

A dip to 0.90 V never causes a fault, because even 6 ns at a factor of 1.118 leaves $4 + 6/1.118 = 9.37$ ns of progress, more than 9 ns. Deeper dips fault the fifth cycle, which runs from 40 to 50 ns, when they overlap it long enough. At 0.80 V, where the factor is 1.290, the condition gives

$$
L > \frac{1}{1 - 1/1.2903} = 4.44 \text{ ns},
$$

so dips starting at 39 to 43 ns fault the cycle. Dips starting at 44 to 50 ns overlap it as well, but they cover the detector's sample at 50 ns and reset the chip, and the dip starting at 30 ns covers the sample at 30 ns. The 4 ns paths never fail in this model, because $L(1 - 1/s(V))$ would have to exceed 6 ns with $L$ at most 6 ns. Deeper dips widen the window of offsets that fault, from 39 to 43 ns at 0.80 V to 36 to 43 ns at 0.60 V.

The grid shows two things. The attacker must hit a window a few nanoseconds wide in one particular cycle, which is why published campaigns sweep offset and width over a grid much like this one. And a detector that samples leaves gaps between its samples. Saß and co-authors exploited such a gap: against a brown-out detector that sampled the supply periodically, they split one wide glitch, which the detector caught, into two narrower ones that got through. A continuous comparator closes the gap but draws more power, which is why low-power chips often sample.

<Quiz id="q5" />

## One root, several techniques {#common-root}

Zussa and co-authors demonstrated in 2012 (DCIS) that overclocking, clock glitching, voltage glitching, underfeeding and overheating all exploit the same mechanism, the violation of setup-time constraints. Korak and co-authors later found (FDTC 2014) that heating and voltage glitches make clock glitches more effective, which fits the same picture: each stress removes slack from a different side, and their effects add up. The table follows Yuce and co-authors' comparison; in every row the stress reaches the whole chip.

| Technique | Stress | Cycles | Intensity |
|---|---|---|---|
| Overclocking | faster clock | all | frequency |
| Clock glitch | short cycle | chosen | width |
| Underfeeding | low supply | all | voltage |
| Voltage glitch | dip | chosen | depth, width |
| Overheating | heat | all | temperature |

All five leave the package closed and the chip undamaged, which puts them in the **non-invasive** class of Skorobogatov's classification of physical attacks: semi-invasive attacks open the package but do not touch the die, and invasive attacks probe or modify it. Yuce and co-authors rate the equipment cost of all five as low. Their limitation is spatial precision: the stress reaches the whole chip, so the attacker aims with timing alone. Electromagnetic pulses and lasers act locally and can force individual bits to 0 or 1, the subject of [the next chapter](/em-laser-and-other-injection-techniques). The 2012 survey by Barenghi, Breveglieri, Koren and Naccache (Proceedings of the IEEE) covers all these techniques together with the attacks on ciphers they enable and the countermeasures.

## Fault vocabulary {#vocabulary}

Papers use the words of fault injection loosely, and interviews ask for them precisely. The dependability taxonomy of Avizienis, Laprie, Randell and Landwehr (IEEE Transactions on Dependable and Secure Computing, 2004) separates three things: a **fault** is the cause of an error, an **error** is the part of the system state that is wrong, and a **failure** is an event in which the delivered service deviates from the correct service. Fault-attack papers add the physical stress in front, and this chapter uses the words as Figure 5 shows them:

- A **perturbation** is the physical stress: the glitch, the dip, the heat or the pulse.
- A **fault** is a flip-flop or memory cell that captures something other than what correct timing would give it, usually a wrong bit, such as bits 6 and 7 of R in the glitched addition 0x7F + 0x01 above.
- An **error** is a fault that reaches state the program uses: if a later instruction reads R, its wrong bits become an error; if R is overwritten first, they never do.
- A **failure** is wrong output or wrong behaviour seen from outside, such as a wrong ciphertext or a skipped check.

![A chain of four boxes, perturbation, fault, error and failure, with side exits for no fault, an ineffective fault and a detected fault. Below, three durations: transient, semi-permanent and permanent.](figures/fault-vocabulary.svg)

*Figure 5. From perturbation to failure, with the ways the chain can stop, and how long a wrong value lasts.*

Not every perturbation gets to the end of the chain. A fault is **effective** when it changes the result the attacker observes, and **ineffective** (or masked) when it does not: the wrong bit is overwritten before it is used, sits in a bit nobody reads, or the cell already held the value the fault would force, as with the late bit of 0x3F + 0x01, which kept an old value equal to the correct one. An ineffective fault still carries information, because whether it was ineffective depends on the data. Clavier (CHES 2007) and later Dobraunig and co-authors, with statistical ineffective fault attacks (TCHES 2018), built attacks on that observation alone. A fault is **detected** when a countermeasure notices it, for example a duplicated computation that disagrees or a sensor that fires.

Faults also differ in how long they last. A **transient** fault lasts until the affected cell is written again. A glitch is over within a cycle or a few, but its effect can last much longer: a wrong value in a configuration register loaded once at boot stays wrong until the next boot. A **semi-permanent** fault survives rewriting; Boulifa and co-authors describe work in which focused X-rays changed a memory transistor until the circuit was heated. A **permanent** fault, such as a bit stuck at 0 or 1 because a laser damaged the cell, never goes away.

Four more terms describe the attacker's control. A technique is **global** when the stress reaches the whole chip and **local** when it reaches a small area. **Temporal precision** is the ability to choose the moment, and **spatial precision** the ability to choose the bits. **Intensity** is how strong the stress is, set by the glitch width, the voltage or the pulse energy. Saß and co-authors also distinguish a **cooperative** setup, in which the attacker can reprogram the device and make it raise a trigger signal when the targeted code starts, from a **non-cooperative** one, in which the attacker must find the moment from outside. Research characterisations are usually cooperative, so their success rates describe an attacker who knows exactly when to strike. A complete description of a fault for analysis, by its location, timing, multiplicity and effect, is the subject of [the fault models chapter](/fault-models#parameters).

<Quiz id="q6" />

## What stops timing faults, and what it costs {#defences}

**Margin.** The adder's 1.0 ns of slack absorbs a delay factor of up to $10/9.0 = 1.111$, which the model reaches at 0.905 V. More slack makes faults harder, but each nanosecond of margin is clock speed given up, and no margin stops a glitch that can be made arbitrarily short or deep.

**Removing the handle.** A clock generated on the chip by an oscillator or a phase-locked loop removes the clock pin as a way in, and a clock monitor can flag periods that are too short. An on-chip voltage regulator and decoupling capacitors smooth the supply the logic sees, so a dip on the pin arrives weakened.

**Detecting the stress.** Voltage monitors and brown-out detectors reset the chip when the supply drops; the window grid showed why a continuous monitor is stronger than a sampling one. A **timing sensor** watches the effect itself: a replica of the critical path, made slightly slower on purpose, runs every cycle, and if the replica misses the clock edge the chip raises an alarm before the real path fails. In the undervolting program the replica takes 9.4 ns at 1.0 V. It alarms below 0.942 V, while the real path fails only below 0.905 V, so the sensor warns over a band of 0.037 V before any fault. Its trip point lies below the operating range, which starts at 0.95 V, so it never raises a false alarm inside the specification. The hard part is that the replica must track the real paths across manufacturing variation and temperature, and a sensor in one corner does not see a local disturbance elsewhere. Complete designs are in [hardware countermeasures](/fault-countermeasures-in-hardware#sensors).

**Tolerating faults.** Breier and Hou list three groups of countermeasures: redundancy (compute twice or three times, in time or in space, and compare, or protect data with error-detecting codes), sensors, and cipher designs with built-in fault detection. Each costs power, time or area. [Repeating a check later](/fault-countermeasures-in-hardware#temporal) assumes the fault is transient, so it fails against a stuck-at fault, where the second check reads the same wrong value. Duplication assumes [a single fault per run](/fault-models#multiplicity), and Saß and co-authors defeated duplicated checks with coordinated multiple glitches; [faults against secure boot](/faults-against-secure-boot) returns to that.

A defence is evaluated by the same sweeps an attacker runs. The evaluator scans the glitch parameters (offset, width and depth, or the length of the shortened cycle) over the whole space, as the window grid did, and reports the outcome rates with [confidence intervals](/fault-campaign-statistics). A sensor is judged by the share of faults it misses and the false alarms it raises inside the operating range.

> [!DEEPER] Going deeper
>
> **Double sampling.** Ernst and co-authors' Razor design (MICRO 2003) gives each flip-flop on a critical path a shadow latch clocked slightly later than the main flip-flop. If the two disagree, the main flip-flop sampled before its input settled, and the pipeline recovers by replaying the operation. Razor was built to save energy by running close to the edge of timing, but the same idea detects a glitch-induced setup violation at the register where it happens, which a single replica path cannot do. Its cost is area for the shadow latches and a hold constraint that becomes harder to meet, because the shadow latch keeps sampling after the main edge.

<Quiz id="q7" />

## Where the timing model stops {#model-limits}

Real chips depart from this simple model in ways an evaluator has to keep in mind. Real paths branch and reconverge, so a late bit can be captured as a hazard value that is neither old nor new, and metastable flip-flops resolve unpredictably. Each manufactured chip has its own delays, so two chips of the same type fail at slightly different glitch settings. A supply dip also slows the clock tree, which moves the capture edge along with the data and can either hide or cause a violation. Finally, some perturbations do not act through timing at all. A strong electromagnetic pulse or a laser spot injects current into a few transistors and can flip a stored bit directly, with every path meeting its deadline. Those local techniques are the subject of [the next chapter](/em-laser-and-other-injection-techniques).
