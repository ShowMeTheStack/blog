---
title: "Faults from Software: Undervolting and Frequency Scaling (CLKscrew, Plundervolt, VoltJockey)"
slug: "undervolting-and-dvfs-fault-attacks"
date: "2026-12-24"
updated: "2026-12-24"
description: "Processors let privileged software change their own voltage and clock to save power. This chapter shows how that interface pushes a core out of its safe operating region to fault a trusted execution environment, follows CLKscrew, VoltJockey and Plundervolt, and works through the lockdown that answers them and what it costs."
tags: [hardware-security, fault-injection, dvfs, undervolting, sgx, trustzone, plundervolt, clkscrew]
series: "hardware-security"
series_order: 129
teaches: [hws-software-controlled-dvfs-faults, hws-dvfs-lockdown]
mentions: [hws-setup-time-violation, hws-sgx-enclave-model]
prerequisites: [rowhammer-defences]
merged_from: []
---

The [clock](/why-faults-happen-timing-violations#clock-glitch) and [voltage glitches](/why-faults-happen-timing-violations#voltage-glitch) earlier in this part needed an attacker at the board with a probe or a pulse generator. [Rowhammer](/rowhammer-mechanism) showed that software alone can flip bits, but only in DRAM. This chapter covers a third way in. Every modern processor lets privileged software change its own supply voltage and clock frequency, because that saves a great deal of energy. Software that sets a voltage too low for the clock, or a clock too fast for the voltage, makes the processor compute wrong results. When the code that suffers is inside a trusted execution environment, which is built to resist that same privileged software, those wrong results break the environment's guarantees.

**Prerequisites:** the timing budget of a path and how a lower supply slows logic, from [why faults happen](/why-faults-happen-timing-violations#timing-budget); the enclave threat model from [SGX enclaves](/intel-sgx-enclaves-and-measurement#enclave-model); [Rowhammer III](/rowhammer-defences) for the other software-induced fault and the way its defences evolved.

## Why processors change their own voltage and clock {#dvfs}

A CMOS chip spends most of its active power charging and discharging the capacitance of its wires and transistors. Each switching event costs energy proportional to $CV^2$, and there are $f$ cycles per second, so the dynamic power is

$$
P_{\text{dyn}} \propto C\,V^2 f.
$$

Lowering the clock alone saves power in proportion. Lowering the voltage as well saves far more, because $V$ enters squared. The two cannot be chosen independently. A lower supply makes every logic gate slower, as the [alpha-power law](/why-faults-happen-timing-violations#voltage-delay) describes, so a lower voltage only works with a slower clock. **Dynamic voltage and frequency scaling** (DVFS) moves the chip between pairs of voltage and frequency as the load changes: fast and power-hungry when a user is waiting, slow and frugal when idle.

The vendor fixes the allowed pairs, called **operating performance points**, in a table. Each pair is tested to leave a **guardband**: the voltage is set above the lowest value at which the chip still works, to cover manufacturing variation between chips, temperature, supply noise and the slowing of transistors as the chip ages.

Three layers carry out a change (Figure 1). A **governor** in the operating system watches the load and picks a frequency. A **regulator driver** in the kernel translates the choice into register writes. The hardware then acts: an external **voltage regulator** changes the supply, and a **phase-locked loop** (PLL) multiplies a fixed reference clock by a programmable factor. On the phone that the first attack below used, the PLL multiplied a 19.2 MHz reference, and a factor of 138 gave the top frequency of 2.65 GHz. On Intel processors, privileged software can request a voltage offset through a model-specific register. Every one of these controls is open to privileged software and to nothing below it.

![Three boxes on the left, one above the other, joined by downward arrows: the power governor in the operating system, the regulator driver in the kernel, and the voltage regulator with the clock generator. A dashed red outline groups the governor and the driver as untrusted software. An arrow labelled V, f goes from the regulator into a core box that holds untrusted code and, in green, an enclave or secure world. The same supply and clock reach both.](figures/dvfs-stack.svg)

*Figure 1. Who controls the voltage and clock. The decisions are made by software that a trusted execution environment does not trust, and the result feeds the whole core.*

The chapter's experiments use a toy core. Its longest path is the 8-bit ripple-carry adder from [the timing chapter](/why-faults-happen-timing-violations#timing-budget), with delays in picoseconds: clock-to-Q 30 ps, an XOR 30 ps, the carry logic of one bit 40 ps and setup 30 ps. The critical path is $30 + 30 + 7 \times 40 + 30 + 30 = 400$ ps at 1.0 V, so the core runs at up to $1/(400\text{ ps}) = 2.5$ GHz there. A second path, through instruction decode and the register file, takes 340 ps. If that one fails, the core stops working altogether. Every delay scales with the supply voltage by the same alpha-power factor as before ($V_{th} = 0.35$ V, $\alpha = 1.3$).

<details><summary>Full program</summary>

```python title="core.py" id="core-full"
# A toy core for DVFS experiments: its longest path is an 8-bit ripple-carry adder.
T_CQ, D_XOR, D_CARRY, T_SU = 30, 30, 40, 30   # delays in ps at 1.0 V
CONTROL = 340                     # decode and register-file path, ps at 1.0 V
V_NOM, V_TH, ALPHA = 1.0, 0.35, 1.3


def factor(v):
    """Delay at supply v relative to the delay at 1.0 V (alpha-power law)."""
    d = lambda x: x / (x - V_TH) ** ALPHA
    return d(v) / d(V_NOM)


def settle_times(a, b, n=8):
    """Time after the clock edge (ps at 1.0 V) when each sum bit is final."""
    t_p, t_c, times = T_CQ + D_XOR, 0, []
    for i in range(n):
        times.append(max(t_p, t_c) + D_XOR)
        if (a >> i & 1) != (b >> i & 1):     # propagate: wait for carry in
            t_c = max(t_p, t_c) + D_CARRY
        else:                                # generate or kill: known early
            t_c = T_CQ + D_CARRY
    return times


CRIT = max(settle_times(0xFF, 0x00)) + T_SU    # 400 ps at 1.0 V


def f_max(v, path=CRIT):
    """Highest clock (GHz) at which a path of `path` ps at 1.0 V still fits."""
    return 1000 / (path * factor(v))


def latch(a, b, v, f, old=0):
    """What the result register holds: bits not yet settled keep `old`."""
    period, s = 1000 / f, (a + b) & 0xFF
    late = [i for i, t in enumerate(settle_times(a, b))
            if (t + T_SU) * factor(v) > period]
    for i in late:
        s = (s & ~(1 << i)) | (old & (1 << i))
    return s


def crashed(v, f):
    """The control path misses the clock edge: the core stops working."""
    return CONTROL * factor(v) > 1000 / f
```

</details>

The vendor's table for the toy core gives each frequency the lowest voltage, on a 10 mV grid, at which the critical path still has 10% to spare. The regulator's lowest setting is 0.50 V.

```python title="opp.py" id="opp"
# The vendor's operating-point table for the toy core, with a 10% guardband.
from core import CONTROL, f_max

GUARD = 1.10                       # f_max must exceed f by 10%


def opp_voltage(f):
    """Lowest supply, on a 10 mV grid, that runs f with the guardband."""
    for mv in range(500, 1101, 10):
        if f_max(mv / 1000) >= GUARD * f:
            return mv / 1000


print("f GHz  V      f_max GHz  crash above GHz  power")
p_top = 2.2 * opp_voltage(2.2) ** 2
for f in (0.6, 1.0, 1.4, 1.8, 2.2):
    v = opp_voltage(f)
    print(f"{f:.1f}    {v:.2f}   {f_max(v):.3f}      {f_max(v, CONTROL):.3f}"
          f"            {f * v * v / p_top:.2f}")
```

```text output-of="opp"
f GHz  V      f_max GHz  crash above GHz  power
0.6    0.50   0.743      0.874            0.07
1.0    0.58   1.117      1.314            0.16
1.4    0.69   1.560      1.836            0.32
1.8    0.82   2.000      2.353            0.58
2.2    0.97   2.424      2.851            1.00
```

At 2.2 GHz the table picks 0.97 V, where the critical path would still fit at 2.424 GHz. The last column is the dynamic power relative to the top point: the core at 0.6 GHz uses 7% of the power it uses at 2.2 GHz, although it runs at more than a quarter of the speed. That ratio is why every phone, laptop and server processor does DVFS, and why the interface to it exists.

<Quiz id="q1" />

## The safe region and the fault region {#vf-plane}

For every supply voltage there is a highest clock frequency at which the critical path still meets its deadline. Joining these points gives a rising curve in the plane of voltage and frequency (Figure 2). Below the curve every computation is correct. Just above it, the slowest paths miss the clock edge and some results are wrong, while the core keeps running because its other paths still fit. Higher still, the control path fails too and the core crashes or hangs.

The band between the two curves is what an attacker needs. A crash gives nothing, while a wrong result delivered by a core that keeps running is something fault analysis can use. The operating points sit below the lower curve with their guardband. Software can leave the safe region in two directions from any point: lower the voltage at a fixed clock (**undervolting**) or raise the clock at a fixed voltage (**overclocking**).

![Clock frequency against supply voltage from 0.5 to 1.1 V. Three rising curves: the guardbanded envelope with the five operating points on it, the highest frequency at which every addition is correct, and the frequency above which the core crashes. The band between the upper two curves is shaded. Two arrows from the 2.2 GHz operating point go left and up into the band.](figures/vf-plane.svg)

*Figure 2. The voltage-frequency plane of the toy core. Undervolting and overclocking both leave the safe region from the same operating point.*

The next program undervolts the core at its 2.2 GHz operating point. At each offset it runs all 65,536 additions of two 8-bit numbers, counts the sums the result register latches wrongly (a late bit keeps the register's old value, 0), and checks whether the control path still fits.

```python title="undervolt.py" id="undervolt"
# Undervolt the toy core at its 2.2 GHz operating point (0.97 V).
from core import crashed, latch

F, V_OPP = 2.2, 0.97
PAIRS = [(a, b) for a in range(256) for b in range(256)]
wrong = lambda v, f=F: sum(latch(a, b, v, f) != (a + b) & 0xFF for a, b in PAIRS)


def first(bad, lo=0, hi=-400):     # smallest undervolt (mV) at which bad() holds
    while lo - hi > 1:
        mid = -((-lo - hi) // 2)
        lo, hi = (lo, mid) if bad(V_OPP + mid / 1000) else (mid, hi)
    return hi


print("offset mV  V     wrong sums  per million  core")
for mv in range(0, -201, -20):
    v = V_OPP + mv / 1000
    n, state = wrong(v), "crash" if crashed(v, F) else "runs"
    print(f"{mv:6d}     {v:.2f}  {n:6d}      {n / len(PAIRS) * 1e6:7.0f}      {state}")
print(f"first wrong sum at {first(wrong)} mV, crash at {first(lambda v: crashed(v, F))} mV")
slow = first(lambda v: crashed(v, 0.6), hi=-600)
print(f"a 0.6 GHz core on the same rail crashes at {slow} mV ({V_OPP + slow / 1000:.2f} V)")
```

```text output-of="undervolt"
offset mV  V     wrong sums  per million  core
     0     0.97       0            0      runs
   -20     0.95       0            0      runs
   -40     0.93       0            0      runs
   -60     0.91       0            0      runs
   -80     0.89       0            0      runs
  -100     0.87     256         3906      runs
  -120     0.85     256         3906      runs
  -140     0.83     512         7812      runs
  -160     0.81     768        11719      runs
  -180     0.79     768        11719      runs
  -200     0.77     768        11719      crash
first wrong sum at -83 mV, crash at -191 mV
a 0.6 GHz core on the same rail crashes at -516 mV (0.45 V)
```

The guardband absorbs the first 83 mV. Beyond that the core computes wrong sums, and it keeps running until 191 mV below the operating point, so the attacker's window is 108 mV wide. The first wrong sums are rare: 256 of 65,536 additions, or 3,906 per million, the additions whose carry chain runs through all seven lower bits and ends in a 1 in bit 7. Further down, additions with shorter chains fail as well, so the rate rises in steps (Figure 3). The fault depends on the data: an addition that never exercises a long chain is correct at any voltage inside the window.

![Wrong additions per million against the undervolt below 0.97 V, from 0 to 220 mV. The curve is zero up to 83 mV, then rises in steps to 11,719 per million. A shaded band from 191 mV on marks the crash. The window between 83 and 191 mV is shaded in a lighter colour.](figures/undervolt-sweep.svg)

*Figure 3. Wrong sums against undervolting at 2.2 GHz. The window between the first fault and the crash is where an attack works.*

**Problem.** The toy core is set to 0.80 V while its clock stays at 2.2 GHz. Does every addition still work, and does the core keep running? The delay factor at 0.80 V is 1.290.

> [!SOLUTION] Show solution
>
> 1. The critical path takes $400 \times 1.290 = 516$ ps, so the highest clock at which every addition is correct is
>
>    $$
>    f_{\max} = \frac{1}{516\text{ ps}} \approx 1.94\text{ GHz}.
>    $$
>
> 2. The clock of 2.2 GHz is above that, so some additions latch wrong sums.
>
> 3. The control path takes $340 \times 1.290 = 439$ ps, which allows up to $1/(439\text{ ps}) \approx 2.28$ GHz. That is above 2.2 GHz, so the core keeps running. The point (0.80 V, 2.2 GHz) lies inside the window, as the program's rows at 0.79 V and 0.81 V show.

<Quiz id="q2" />

## Why a trusted execution environment is exposed {#tee-threat}

A trusted execution environment protects code and data from the operating system. SGX enclaves keep their memory encrypted and checked, and the processor refuses every access from outside; [Arm TrustZone](/trustzone-for-application-processors#bus) instead tags every bus access as secure or non-secure and lets memory controllers refuse normal-world accesses to secure memory, without encryption. Both assume an attacker who controls the software outside the protected region, including the operating system kernel.

Power management is the operating system's job, however. The governor, the driver and the regulator interface all belong to the software the TEE distrusts, and the regulator feeds the whole core whatever mode it is in. Tang, Sethumadhavan and Stolfo stated the root cause plainly: the hardware regulators operate across security boundaries with no physical isolation. An enclave cannot measure its own supply voltage, and memory encryption does not help, because the fault happens inside the processor package, in the computation itself.

Shared supplies across cores make the attack practical. Plundervolt's authors found that all physical cores of the Intel processors they tested share one voltage plane, and the phone that CLKscrew used had one regulator for all four cores while each core had its own clock. The attacker's code runs on one core and the victim on another, so the attacker can change the conditions while the victim computes and stay unaffected itself.

The attacker must still hit the right moment. A voltage request takes effect slowly: Plundervolt reported on the order of 500,000 timestamp-counter cycles between the write and the voltage change, and the authors of Minefield, a defence described [below](#lockdown), measured at least 57.8 µs between transitions. Attackers handle this in two ways. Either they keep the supply low for a whole operation and rely on the data-dependent rarity of faults seen in the toy core, or they start the change from another core at a point found by profiling the victim (Figure 4). Compared with a glitch on the board, the timing is coarse. But the attack needs no equipment, can be launched remotely by anyone with kernel privileges, and, once the attacker has found the right offset on the target machine by a short search, it can be repeated on any machine of that type.

![Three lanes against time. The attacker on another core requests a lower voltage and later requests the old voltage back. The victim lane shows an enclave computation with a red mark where a wrong value is latched. The supply lane shows the shared voltage falling some time after the request, dipping below a dashed line where faults start, and rising back after the restore request. Below, a faulty output and a correct output together give the key.](figures/attack-timeline.svg)

*Figure 4. A software fault attack on a shared supply. The dip has to overlap the targeted part of the enclave's computation.*

What the attacker does with a wrong result is the fault analysis of the earlier chapters. A single byte fault before round 8 of AES gives the key by [differential fault analysis](/differential-fault-analysis-on-aes#round-eight), and a single faulty RSA-CRT signature gives a factor of the modulus by [the Bellcore attack](/fault-attacks-on-rsa-and-ecc#bellcore).

<Quiz id="q3" />

## CLKscrew: overclocking a phone's secure world {#clkscrew}

In 2017 Adrian Tang, Simha Sethumadhavan and Salvatore Stolfo published CLKscrew (USENIX Security), the first fault attack carried out entirely through the energy management interface of a commodity device. The attacker has kernel privileges on a Nexus 6 Android phone and targets code in the Arm TrustZone secure world.

They first measured the phone's limits. The vendor's table listed 15 operating points. Holding the clock at 300 MHz, they found that the phone stayed functional for any supply between 0.6 V and 1.17 V. At each voltage, in 5 mV steps, they raised the frequency until the phone became unstable. The maximum stable frequencies formed a rising curve above the vendor's points, the real counterpart of Figure 2, and nothing in the hardware stopped software from setting any pair. Their observation for defenders follows from the curve's shape: limits on voltage and frequency only help if they are enforced together, because pairs that are each legal can be unsafe in combination.

The fault itself is a short frequency pulse. A kernel thread pinned to one core raises the victim core's frequency to a high value, holds it for a chosen number of loop iterations and drops it back, after a delay counted from a point in the victim's execution. Interrupts are disabled on the victim core, so the pulse lands in the victim's code and nowhere else.

**AES key from TrustZone.** The target was AES decryption inside a trustlet. At a base supply of 1.055 V and a pulse frequency of 3.69 GHz, about 1.39 times the top operating point, they observed about 360 faults while characterising the attack. More than 60% of them affected exactly one AES round, and more than half of those changed exactly one byte, the fault model that differential fault analysis wants. On average 20 attempts gave a one-byte fault at the input of round 8. The [single-fault DFA](/differential-fault-analysis-on-aes#round-eight) of Tunstall, Mukhopadhyay and Ali then took about 12 minutes to produce 3650 key hypotheses, one of which was the key.

**Loading a self-signed trustlet.** The secure world authenticates every trustlet with an RSA signature checked against a vendor public key. The attack faults the routine that reverses the byte order of the modulus $N$ for the verification code, so the check runs with a corrupted modulus $N_A$. A random corrupted modulus often has small factors and can be factored, as with the flipped SSH key in [Flip Feng Shui](/rowhammer-consequences#ffs). With the factors the attacker computes a private key for $N_A$ and signs a trustlet of their own, which passes the faulted check. About 20% of attempts (1153 of 6000) corrupted the modulus buffer. They produced 805 different values, of which 38, or 4.72%, could be factored. With one such value chosen, the needed fault came once in 65 attempts on average.

The authors' discussion of defences frames the rest of this chapter. Hard limits in the regulators are complicated by process variation, because safe limits differ between chips of the same design. Separate regulators for the secure world are expensive when both worlds share a core. Redundant execution costs energy, which is the very thing DVFS exists to save.

## VoltJockey: lowering a voltage that several cores share {#voltjockey}

In 2019 Pengfei Qiu, Dongsheng Wang, Yongqiang Lyu and Gang Qu published VoltJockey (ACM CCS). They also attacked TrustZone on a phone with Krait cores, but changed only the voltage. They argued that overclocking is the easier change to detect, and that manipulating the voltage is stealthier and harder to prevent. As the paper's title says, the method relies on cores that share one supply while running at different frequencies. The victim's core runs at a high operating point, and the attacker's core runs slowly. A brief drop of the shared voltage pushes the fast core out of its safe region and leaves the slow core safe. They recovered an AES key from TrustZone by differential fault analysis and showed how to get past the RSA-based authentication of trusted applications. The same group applied the method to SGX in the same year (AsianHOST 2019).

The toy core shows why the slow core survives. In the undervolting program, the core at 2.2 GHz computes wrong sums from 83 mV below 0.97 V and crashes at 191 mV. A core at 0.6 GHz on the same rail crashes only at 516 mV below, at 0.45 V. Throughout the fast core's window the slow core computes correctly, so the attacker's code keeps running while the victim's results go wrong. Every frequency and every voltage in this attack appears in the vendor's table on its own; only the combination on the victim's core is unsafe.

<Quiz id="q4" />

## Plundervolt: undervolting SGX enclaves {#plundervolt}

In 2020 Kit Murdock, David Oswald, Flavio Garcia, Jo Van Bulck, Daniel Gruss and Frank Piessens published Plundervolt (IEEE Symposium on Security and Privacy). V0LTpwn by Kenjar, Frassetto, Gens, Franz and Sadeghi (USENIX Security 2020), published the same year, showed the same kind of faults from software. The adversary is the standard SGX adversary, with full control of the operating system and firmware, and the target is code inside an enclave.

**The interface.** Intel Core processors have an undocumented model-specific register through which privileged software requests a voltage offset for one of several planes, such as the cores, the cache or the graphics unit. The offset is an 11-bit signed number in units of 1/1024 V, about 1 mV, so it reaches about ±1 V. The authors found that undervolting by 100 to 260 mV for short periods sufficed, depending on the processor, its frequency and its temperature.

**What faults first.** A loop of multiplications inside an enclave returned wrong products, usually with flipped high bits, while the rest of the system ran normally. The longer the loop, the smaller the undervolt needed: one billion iterations faulted at −130 mV, one million at −141 mV, and with only 100,000 iterations the processor crashed at −161 mV before any fault appeared. Every iteration multiplied the same two numbers, so the rarity here comes from variation over time, since the data never changed. Near the boundary, noise on the supply and changes in temperature make only an occasional multiplication miss its deadline, and the authors read the table as a fault probability that falls as the undervolt shrinks. Multiplication, with its long carry chains, plays the part of the toy core's adder.

The safe margin also differed between chips. One i3-7100U had a base voltage of 0.78 V at 1 GHz and first faulted at 0.68 V, while two others of the same model ran at about 0.69 V and faulted at 0.6 V. Temperature mattered as well: one processor faulted at about −250 mV at 47 °C but needed −270 mV at 39 °C.

**Breaking cryptography inside the enclave.** For RSA-CRT decryption in Intel's IPP Crypto library, undervolting for the whole operation faulted both half-exponentiations, which is useless. A second thread that restored the voltage after one third of the call left one half correct, and a single faulty output then factored the 2048-bit modulus by [Lenstra's gcd](/fault-attacks-on-rsa-and-ecc#bellcore). For AES-NI, the round instruction faulted at −195 mV on an i7-8650U and −232 mV on an i3-7100U, always as a single flipped bit in the round output. A fault in round 8 came after 5 runs on average, and the same Tunstall DFA recovered the key in a couple of minutes. In their example 595 candidates remained, among them the key. Faults also reached the microcode that derives SGX keys and computes local attestation reports. The faulty keys were mostly the same from run to run, even across reboots.

**Memory-safety bugs in correct code.** A fault need not hit cryptography. Array indexing multiplies an index by the element size. The authors faulted the product $527{,}670 \times 33 = 17{,}413{,}110$ so that it read as about −519 million, an offset that points far outside the enclave. Allocation code that multiplies a count by a size can be faulted the same way into allocating a buffer that is too small.

Intel's response, under CVE-2019-11157, had two parts. A BIOS update disables the voltage interface, and a microcode update makes its state part of SGX attestation. The authors reported that every SGX-capable Core processor from Skylake on was affected.

<Quiz id="q5" />

## Locking down DVFS {#lockdown}

The attacks share one condition: software outside the TEE can move the core out of its safe region while protected code runs. Each defence removes part of that condition, and each costs something.

**Lock the interface.** The most direct fix removes the knob while a TEE is in use. Intel's BIOS setting disables the voltage interface at boot, and once locked, later writes from software have no effect. Its cost is the loss of the legitimate use: users and data centres undervolt processors to save power and heat, and a locked platform cannot.

**Report the lock in attestation.** A lock helps only if the party that relies on the enclave can tell it is set. After Intel's update, an SGX platform derives different sealing and attestation keys depending on whether the interface was disabled at boot, and attestation reports the state. A remote verifier can then refuse platforms where it is enabled. This is [TCB recovery](/sgx-attestation-and-sealing#tcb), the same process used after other SGX attacks. Without the attestation step, a lock set by the owner would be invisible to the remote party, which is exactly the party SGX exists to protect.

**Limit voltage and frequency together.** Where the knob must stay, the regulator itself can refuse unsafe requests. Separate limits on voltage and on frequency do not work, as the next program shows for the request (0.80 V, 2.2 GHz). It also tries a timing sensor and two forms of redundancy against the same request.

```python title="defences.py" id="defences"
# Three defences tried on the toy core at the request (0.80 V, 2.2 GHz).
from core import factor, f_max, latch

V, F, REPLICA = 0.80, 2.2, 420          # replica path: 420 ps at 1.0 V
per_axis = 0.50 <= V <= 1.10 and F <= 2.2
paired = F <= f_max(V) / 1.10           # inside the guardbanded envelope
print(f"per-axis limits allow it: {per_axis}; paired limit allows it: {paired}")
print(f"f_max at {V:.2f} V is {f_max(V):.3f} GHz")

alarm = REPLICA * factor(V) > 1000 / F  # replica misses the clock edge
print(f"replica sensor alarms: {alarm}")
for f, v in ((0.6, 0.50), (2.2, 0.97)):  # lowest and highest operating point
    print(f"  at {f} GHz, {v:.2f} V: alarm {REPLICA * factor(v) > 1000 / f}")

bad = [(a, b) for a in range(256) for b in range(256)
       if latch(a, b, V, F) != (a + b) & 0xFF]
twice = sum(latch(a, b, V, F) != latch(a, b, V, F) for a, b in bad)
undo = sum(latch(latch(a, b, V, F), -b & 0xFF, V, F) != a for a, b in bad)
print(f"wrong sums: {len(bad)}; caught by computing twice: {twice}; "
      f"caught by checking s - b == a: {undo}")
```

```text output-of="defences"
per-axis limits allow it: True; paired limit allows it: False
f_max at 0.80 V is 1.937 GHz
replica sensor alarms: True
  at 0.6 GHz, 0.50 V: alarm False
  at 2.2 GHz, 0.97 V: alarm False
wrong sums: 768; caught by computing twice: 0; caught by checking s - b == a: 765
```

Both 0.80 V and 2.2 GHz are inside their own ranges, so limits per axis accept the request. The paired check compares the frequency with what the voltage supports and refuses it, because 0.80 V supports only 1.937 GHz. Real limits are hard to set, as both research groups pointed out. The safe boundary differs between chips of one model, moves with temperature and drifts as the chip ages, so a vendor must either test each chip or leave a wide margin that gives up some of the power saving.

**Scale back on entry.** Intel's older TXT technology checks the voltage and clock ratio before it launches its [measured environment](/measured-boot-and-remote-attestation#runtime). Plundervolt's authors explain why this does not carry over to SGX: enclaves are entered and left all the time, another core can lower the shared plane after the enclave has started, and a change takes hundreds of thousands of cycles, so resetting the voltage on every entry would be slow.

**Sense the timing.** A fixed voltage monitor cannot tell a legal low voltage from an attack. The toy core legally runs at 0.50 V when clocked at 0.6 GHz, so a monitor must stay quiet down to 0.50 V and therefore misses 0.80 V at 2.2 GHz. A [timing sensor](/fault-countermeasures-in-hardware#sensors) measures the effect instead: a replica of the critical path, made 5% slower, runs every cycle against the real clock. In the program it raises the alarm at (0.80 V, 2.2 GHz) and stays quiet at both the lowest and the highest operating point, because it tracks voltage and frequency together. It costs area and power, and it only covers the paths it imitates.

**Check in software.** Inside the enclave, code can catch faulty results before they leave. RSA-CRT signatures can be [verified with the public key before release](/fault-attacks-on-rsa-and-ecc#verify), which is cheap because the public exponent is small. AES encryption can be followed by a decryption, which doubles its time. Plain [duplication](/fault-countermeasures-in-hardware#temporal) is weak when faults repeat: in the toy core the same operands at the same voltage always fail the same way, so computing twice caught none of the 768 wrong sums. A check of a different form, recomputing $a$ from the sum by subtracting $b$, uses different carry chains and caught 765. Minefield by Kogler, Gruss and Schwarz (USENIX Security 2022) takes a different route. The compiler inserts trap instructions that are more sensitive to undervolting than ordinary code, so a falling voltage trips a trap before it corrupts the real computation. The authors reported that at a density of 0.75, about one trap per one to two instructions, the scheme stopped all known DVFS attacks in 99% of cases, at an overhead of 148.4% on the protected enclave and none on the rest of the system.

![A table of five defences against two attackers, privileged software and an attacker on the regulator bus. Locking the voltage interface and reporting the lock in attestation stop software but not the bus attacker. Refusing unsafe voltage-frequency pairs in the regulator stops software and partly the bus attacker. Timing sensors in the core stop both. Checks in the enclave code partly stop both.](figures/lockdown.svg)

*Figure 5. Which defences stop which attacker. Only defences that watch the computation itself fully cover an attacker who reaches the regulator by hardware.*

<Quiz id="q6" />

<Quiz id="q7" />

## How lockdown is evaluated, and where it stops {#limits}

An interface lock is tested directly. The evaluator writes every voltage plane from every core after the lock is set, confirms that the supply does not move, and confirms that attestation reports the state. Limits and sensors are tested the way CLKscrew's authors explored their phone. They sweep voltage and frequency over a grid, at several temperatures and on several chips, record where faults start and where the device fails, and check that every request the regulator accepts lies in the safe region and that the sensor fires before the first fault. Software checks are tested with fault campaigns on the hardened code, which report how many injected faults escape with their [confidence intervals](/fault-campaign-statistics).

The lock covers only the interface that was found. Plundervolt's authors warned that other power and clock management features might offer the same lever and would need to be disabled in the same way. Rowhammer's software defences showed the same pattern, where [hiding one primitive left another route open](/rowhammer-consequences#defences). The lock also assumes the attacker stays in software. In 2021 Chen, Vasilakis, Murdock, Dean, Oswald and Garcia showed with VoltPillager (USENIX Security) that a small device attached to the unauthenticated serial bus between the processor and its voltage regulator could inject voltage commands directly, and that this worked on fully patched systems. SGX's threat model includes an attacker with physical access, such as a cloud operator, so such an attacker sits outside what the software lock can stop. Locking and attesting the interface do nothing against them. A regulator that refuses unsafe pairs helps only as far as it knows the real clock, which a bus attacker does not report to it. The defences that watch the computation still apply in full (Figure 5).

The toy core is simpler than real hardware in ways that matter for evaluation. It has a handful of distinct path lengths, so its fault rate rises in steps, while a real core has millions of paths and noise, and its faults appear gradually and with some randomness. Its faults are exactly repeatable, while real ones only mostly are. In real systems the regulator's own response time, which the model ignores, decides how precisely an attacker can aim.

**A last exercise.** A designer proposes to protect the toy core with a voltage monitor that resets the chip whenever the supply drops more than 50 mV below the operating-point voltage for the current frequency. Does it stop the undervolting attack at 2.2 GHz, and what does it rely on that a timing sensor does not?

> [!SOLUTION] Show solution
>
> 1. At 2.2 GHz the operating point is 0.97 V and the first wrong sum appears 83 mV below it. A monitor that trips 50 mV below the operating point resets the chip before any fault, so it stops this attack.
>
> 2. To know the threshold, the monitor must know the current frequency and the table, which means it trusts the frequency setting. An attacker who leaves the voltage alone and raises the frequency instead, as CLKscrew did, never trips it. The timing sensor compares a replica path with the real clock, so it responds to either change.
>
> 3. The margin also depends on the chip: Plundervolt found chips of one model whose safe margins differed, so a fixed 50 mV must be checked against the worst chip, at the worst temperature, over the chip's life.

The next chapter turns from how faults are made to what they hit, starting with [the configuration of memory protection](/faults-against-pmp-and-isolation#targets).

<Quiz id="q8" />

## Sources {#sources}

- Tang, Sethumadhavan and Stolfo, "CLKSCREW: Exposing the Perils of Security-Oblivious Energy Management", USENIX Security 2017.
- Qiu, Wang, Lyu and Qu, "VoltJockey: Breaching TrustZone by Software-Controlled Voltage Manipulation over Multi-core Frequencies", ACM CCS 2019.
- Qiu, Wang, Lyu and Qu, "VoltJockey: Breaking SGX by Software-Controlled Voltage-Induced Hardware Faults", AsianHOST 2019.
- Murdock, Oswald, Garcia, Van Bulck, Gruss and Piessens, "Plundervolt: Software-based Fault Injection Attacks against Intel SGX", IEEE S&P 2020.
- Kenjar, Frassetto, Gens, Franz and Sadeghi, "V0LTpwn: Attacking x86 Processor Integrity from Software", USENIX Security 2020.
- Chen, Vasilakis, Murdock, Dean, Oswald and Garcia, "VoltPillager: Hardware-based fault injection attacks against Intel SGX Enclaves using the SVID voltage scaling interface", USENIX Security 2021.
- Kogler, Gruss and Schwarz, "Minefield: A Software-only Protection for SGX Enclaves against DVFS Attacks", USENIX Security 2022.
- Tunstall, Mukhopadhyay and Ali, "Differential Fault Analysis of the Advanced Encryption Standard Using a Single Fault", WISTP 2011.
