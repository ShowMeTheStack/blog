---
title: "EM Pulses, Lasers, X-rays and Body Biasing: Comparing Fault Injection Techniques"
slug: "em-laser-and-other-injection-techniques"
date: "2026-12-24"
updated: "2026-12-24"
description: "Electromagnetic pulses, light, X-rays and substrate pulses disturb a small region of a chip instead of the whole of it. This chapter explains how each technique creates a fault, what the published characterisations observed, how the techniques compare in precision, cost and permanence, and what defends against them."
tags: [hardware-security, fault-injection, emfi, laser-fault-injection, x-ray, body-biasing]
series: "hardware-security"
series_order: 122
teaches: [hws-emfi, hws-laser-fault-injection, hws-fi-technique-comparison]
mentions: [hws-setup-time-violation]
prerequisites: [why-faults-happen-timing-violations]
merged_from: []
---

Clock glitches and voltage glitches reach the whole chip at once. Every register on the die feels the same stress, so the attacker can aim at one instruction only by striking in the cycle in which it runs. The techniques in this chapter act on a small region instead. A coil above the package, a focused light spot, an X-ray beam or a needle on the back of the die disturbs the transistors near it and leaves the rest alone, and some of these techniques can force a chosen bit to 0 or to 1.

Local techniques cost more and need more preparation, so an evaluator has to know what each can do before deciding which attackers a product must resist. The chapter explains each technique's physics, folds in two early papers that characterised electromagnetic and optical faults in detail, and ends with a comparison and the defences.

**Prerequisites:** [why faults happen](/why-faults-happen-timing-violations), for the setup-time violation, the clock and voltage glitch, and the words transient, permanent, global and local.

## Global and local injection {#global-local}

Recall the two kinds of precision from the [fault vocabulary](/why-faults-happen-timing-violations#vocabulary): **temporal precision** is how exactly the attacker can choose the moment of the fault, and **spatial precision** is how exactly the attacker can choose which transistors are hit. A clock glitch has high temporal precision and no spatial precision of its own, because the shortened cycle reaches every flip-flop.

Spatial precision matters because the bit an attacker wants to change rarely sits alone. A global glitch strong enough to flip a "debug locked" flag may also crash the processor, while a local technique can disturb the flag and leave the rest running. It also changes what a defender can assume: many countermeasures compute a value twice and compare, which works only if one fault cannot reach both copies.

[The previous chapter](/why-faults-happen-timing-violations#common-root) also sorted attacks by how much of the chip the attacker must expose, in the classes Skorobogatov and Anderson used when they named semi-invasive attacks: non-invasive attacks leave the package closed, semi-invasive attacks remove the package but make no electrical contact with the die, and invasive attacks probe or modify the die itself. The glitches of that chapter are non-invasive. Electromagnetic pulses usually are too, while light and body biasing need the package opened, and X-rays pass through it.

## Electromagnetic fault injection {#emfi}

In **electromagnetic fault injection** (EMFI), the attacker places a small coil, called the probe, just above the chip and drives it with a short high-voltage pulse. The current in the coil rises and falls within a few nanoseconds, and the changing magnetic field induces voltages in conducting loops inside the chip. The loops that matter most belong to the power distribution network, the grid of metal lines that brings the supply voltage and ground to every transistor.

![Cross-section of a packaged chip with a small coil a short distance above it. Magnetic field lines leave the coil, pass through the package and enclose a loop formed by a supply line and a ground line in the chip's power grid. The loop is labelled "supply loop". The field lines spread as they go down, and the strongest coupling is directly under the coil. Labels name the three controls: pulse offset from a trigger (when), probe position and size (where), pulse voltage and width (how strong).](figures/emfi-coil.svg)

*Figure 1. An EM probe above the package. The changing field induces a voltage in loops of the chip's power grid, most strongly directly under the coil.*

**Faraday's law.** The voltage induced in a loop is proportional to how fast the magnetic flux through it changes. When the flux comes from the probe's current $I$, the law can be written with a mutual inductance $M$ that describes how strongly the probe and the loop are coupled:

$$
V = M \frac{dI}{dt}.
$$

Take friendly numbers: a coupling of $M = 0.5$ nH and a probe current that rises by 4 A in 2 ns. The rate of change is $4/(2 \times 10^{-9}) = 2 \times 10^{9}$ A/s, so the induced voltage is $0.5 \times 10^{-9} \times 2 \times 10^{9} = 1$ V while the current rises. When the current falls again, the loop sees the same voltage with the opposite sign. Nothing is induced while the current is steady, so the pulse acts on the chip at its two edges. If the same current rose over 10 ns instead, the voltage would drop to 0.2 V. For a logic supply of about 1 V, like the one in [the previous chapter's model](/why-faults-happen-timing-violations#voltage-delay), the faster edge disturbs the supply by roughly its whole value.

**Locality.** The field of a small coil falls off quickly with distance. For a single circular loop of radius $R$ carrying a current $I$, the field on its axis at height $z$ is

$$
B(z) = \frac{\mu_0 I R^2}{2\,(R^2 + z^2)^{3/2}},
$$

so its ratio to the field at the coil is

$$
\frac{B(z)}{B(0)} = \left(1 + \frac{z^2}{R^2}\right)^{-3/2}.
$$

For a coil 1 mm across ($R = 0.5$ mm), the field at a height of 0.5 mm is 0.354 of its value at the coil, at 1 mm it is 0.0894, and at 2 mm it is 0.0143. The field also weakens sideways, away from the axis. The disturbance therefore stays near the probe, and the coil's size and its height above the die set the size of the region hit. Real probes have several turns and often a ferrite core, but the falloff has the same character.

**What the disturbance does.** Dumont, Lisart and Maurine (FDTC 2019) built a model of how the pulse turns into faults. During the pulse the local supply voltage is briefly reversed and then restored, and flip-flops that sample their inputs while the supply is recovering work under degraded conditions and can capture wrong values. A flip-flop that samples during this recovery can store a wrong value even if no logic path in front of it is too slow. That is how this model differs from the setup-time violation of a [voltage glitch](/why-faults-happen-timing-violations#violated-setup), although a pulse can also cause that kind of timing fault on a slow path, as the next section shows. The model also explains two observations. The polarity of the pulse can decide whether bits are forced to 0 or to 1, and the disturbance stays around the probe. Ordas and co-authors (CARDIS 2014) showed that EM pulses produce more than timing faults: they also observed bit-set and bit-reset faults, where a bit ends up 1 or 0 whatever its correct value.

**Controls and access.** Yuce, Schaumont and Witteman (2018) list the attacker's controls: the delay of the pulse after a trigger sets the moment, the position and size of the probe set the place, and the voltage and duration of the pulse set the intensity. Breier and Hou (IEEE Access, 2022) add that a chip in a standard epoxy package need not be opened and that no wires go on its supply. They also mention a rarer form, a continuous sine wave at a chosen frequency, which disturbs analog blocks such as clock generators and random-number generators.

<Quiz id="q1" />

## Moro et al. on a 32-bit microcontroller {#moro}

In 2013, Moro, Dehbaoui, Heydemann, Robisson and Encrenaz published the clearest early characterisation of EMFI on a modern microcontroller, at the FDTC workshop. Their aim was a fault model precise enough to design software defences against.

**Threat model.** The attacker holds the device, can program it and reads its registers through the debug interface, so the experiment knows when the targeted instruction runs. The chip had basic protections against clock and voltage glitches and exceptions that catch illegal behaviour, but no shield against EM injection.

**The bench.** A pulse generator drove a coil of a few turns, 1 mm in diameter, with pulses from −200 V to +200 V and from 10 ns to 200 ns wide, with edges of 2 ns. An XYZ stage moved the coil over the package. The target was a 32-bit Arm Cortex-M3 microcontroller made in a 130 nm process, clocked at 56 MHz, with no cache. Most experiments used 10 ns pulses, shorter than one clock period of $1/(56 \times 10^{6}\ \text{Hz}) = 17.9$ ns.

**Cartography.** To find sensitive spots, the authors repeated a single load instruction, which loads a constant word from Flash memory into a register, while the stage moved the probe over a 3 mm square in steps of 200 µm and the pulse moved through a 20 ns window in steps of 200 ps. Very few positions produced faults. Only the destination register of the load was faulted, apart from a few faults on one other register, and never both together, and every faulty value had more 1 bits than the correct one.

**Raising the voltage.** At one sensitive position, the authors loaded the word `1234 5678` (hexadecimal, in two groups) from Flash and raised the pulse voltage step by step. The table lists, for each voltage, the most frequent faulty value and how often it occurred. The last two columns are computed here: the Hamming weight $\mathrm{HW}$ (the number of 1 bits) and the number of bits that differ from the correct word.

| Pulse | Loaded value | Rate | HW | Changed bits |
|---|---|---|---|---|
| 172 V | `1234 5678` | 100% | 13 | 0 |
| 174 V | `9234 5678` | 73% | 14 | 1 |
| 176 V | `FE34 5678` | 30% | 18 | 5 |
| 178 V | `FFF4 5678` | 53% | 21 | 8 |
| 180 V | `FFFD 5678` | 50% | 23 | 10 |
| 182 V | `FFFF 7F78` | 46% | 27 | 14 |
| 184 V | `FFFF FFFB` | 40% | 31 | 18 |
| 186 V | `FFFF FFFF` | 100% | 32 | 19 |

Take the 178 V row. The correct word has $\mathrm{HW} = 1+1+2+1+2+2+3+1 = 13$, one term per hexadecimal digit. The XOR of the faulty and the correct word is `EDC0 0000`, which has $3 + 3 + 2 = 8$ ones, so 8 bits changed. The AND of the two words gives back the correct word, so every bit that was 1 is still 1: all 8 changes went from 0 to 1, and the weight rose from 13 to $13 + 8 = 21$. The same check on every row shows a climb with no bit ever cleared, until at 186 V all $32 - 13 = 19$ zero bits are set. Moro and co-authors called this a "set at 1" fault model for data loaded from Flash.

![Bar chart of the Hamming weight of the loaded word against the EM pulse voltage. At 172 V the bar is 13, the weight of the correct word, marked by a dashed line. The bars rise to 14 at 174 V, 18 at 176 V, 21 at 178 V, 23 at 180 V, 27 at 182 V, 31 at 184 V and 32 at 186 V, where every bit is 1. A note says that no 1 bit was ever cleared.](figures/moro-hw.svg)

*Figure 2. Hamming weight of the faulty word against pulse voltage, from the table. Stronger pulses set more bits, and none is cleared.*

**Why Flash, and why 1s.** The authors could fault loads from Flash but never managed the same faults on transfers from SRAM. Flash data reaches the bus at the end of the clock cycle that carries it, SRAM data at the start. They concluded that the slow transfer from Flash over the bus is the critical path, and that the pulse causes a timing fault on it. A bus that has not settled shows its **precharge** value, the level the bus lines are driven to before each transfer, so the faulty word moves toward that value. For instruction fetches the same reasoning gave a different direction: a `NOP` (encoding `0xBF00`, weight 7) was replaced by a store instruction with encoding `0x6000` (weight 2), so the instruction bus is not precharged to all ones. The bias belongs to this chip's buses and must be measured for each design.

**Their conclusion.** The pulse acts like a local clock or voltage glitch, and because it is local, the probe position can select the instruction bus or the data bus. Moro and co-authors noted that this lets EMFI get around countermeasures built only against global glitches.

**Several instructions at once.** Later work showed that one pulse can affect more than one instruction. Elmohr, Liao and Gebotys (ISQED 2020) reported that EMFI skipped or corrupted more than one instruction on a RISC-V processor running at 320 MHz, and that both a RISC-V and an Arm Cortex-M0 processor were more susceptible at lower supply voltages and higher clock frequencies. As Boulifa, Di Natale and Maistri (2025) summarise, the number of consecutive skipped instructions grows with the pulse voltage, so duplicating or triplicating each instruction is not a sufficient defence. [Single and multiple faults](/fault-models#multiplicity) treats what this means for fault models.

**Problem.** In the table, the most frequent faulty value at 182 V is `FFFF 7F78`. How many bits changed, and were they all set from 0 to 1?

> [!SOLUTION] Show solution
>
> 1. XOR the faulty word with the correct word `1234 5678`, one hexadecimal digit at a time. The result is `EDCB 2900`.
> 2. Count the ones in each digit of the XOR:
>
>    $$
>    \begin{aligned}
>    &\mathrm{E}{:}\ 3,\ \mathrm{D}{:}\ 3,\ \mathrm{C}{:}\ 2,\\
>    &\mathrm{B}{:}\ 3,\ 2{:}\ 1,\ 9{:}\ 2,\\
>    &0{:}\ 0,\ 0{:}\ 0,\\
>    &3 + 3 + 2 + 3 + 1 + 2 = 14.
>    \end{aligned}
>    $$
>
> 3. AND the two words. The result is `1234 5678`, the correct word again, so no 1 bit was cleared and all 14 changes are sets.
> 4. Check with the weights: $13 + 14 = 27$, the weight in the table.

<Quiz id="q2" />

## Light: lasers and camera flashes {#optical}

Light can change the state of a transistor directly, with no timing violation involved. A photon whose energy exceeds the band gap of silicon, 1.12 eV at room temperature, can free an electron and leave a hole behind. Near a reverse-biased junction, such as the drain of a transistor that is switched off, the electric field sweeps these charges apart, and a short current flows as if the transistor had been switched on. This **photocurrent** produces a voltage pulse. In logic, the pulse can travel to a flip-flop and be captured, which gives a transient fault. In a memory cell, it can flip the stored bit directly.

**An SRAM cell under light.** A six-transistor SRAM cell stores one bit in two cross-coupled inverters, each made of one p-channel and one n-channel transistor, with two more transistors for access. If light makes the off n-channel transistor of one inverter conduct for a moment, it pulls that side low and the cell flips. Shining on the matching transistor of the other inverter pushes the cell the other way. The position of the spot therefore decides whether the bit is set or reset, and a spot on the transistor that is already on changes nothing.

![The storage part of a six-transistor SRAM cell, drawn as two cross-coupled inverters. The left inverter output is node Q, holding 1, and the right inverter output is node Q-bar, holding 0. Light spots cover the n-channel transistor of each inverter, N1 on the left and N2 on the right. The text below says that light on N1, which is off, makes it conduct, pulls Q low and resets the cell to 0, while light on N2, which is on, changes nothing here and would set a cell holding 0 to 1. The two access transistors, which connect the cell to the bit lines, are left out.](figures/sram-light.svg)

*Figure 3. Light on the off n-channel transistor of one inverter makes it conduct and flips the cell. The spot position decides whether the bit is set or reset.*

**Wavelength and the side of the die.** The photon energy is $E = hc/\lambda$, with $hc = 1239.84$ eV·nm:

$$
\begin{aligned}
1064 \text{ nm} &: E = 1.17 \text{ eV},\\
650 \text{ nm} &: E = 1.91 \text{ eV},\\
532 \text{ nm} &: E = 2.33 \text{ eV}.
\end{aligned}
$$

Infrared at 1064 nm is barely above the band gap, so silicon absorbs it weakly. Skorobogatov and Anderson quote a penetration depth of about 700 µm for 1.06 µm light, and the absorption rises steeply toward visible light. This decides from which side the light can come. The front of a die is covered by several layers of metal wiring that block light, so front-side attacks use shorter wavelengths that reach the transistors through the gaps between the wires. Back-side attacks shine infrared through the silicon substrate, where no metal is in the way. Breier and Hou note that the substrate may still have to be thinned, because the absorption depth of silicon depends on the wavelength. In both cases the package has to be removed first, which makes optical injection semi-invasive.

![Cross-section of an opened chip. At the top is the front side, with a stack of metal wiring layers above a thin layer of transistors. Below them is the silicon substrate, drawn thinned. A green beam from above is partly blocked by the metal and reaches the transistors only through gaps. A red infrared beam from below passes through the thinned substrate and is focused onto one transistor. Labels give the photon energies: 532 nm, 2.33 eV, absorbed near the surface; 1064 nm, 1.17 eV, passes through silicon.](figures/laser-backside.svg)

*Figure 4. Front-side light must pass between the metal layers. Infrared from the back side crosses the substrate, which may need thinning, and reaches the transistors without meeting any metal.*

**Spot size.** A lens cannot focus light to a point. The smallest spot it can form has a diameter of about

$$
d \approx \frac{1.22\,\lambda}{\mathrm{NA}},
$$

where $\mathrm{NA}$, the numerical aperture, measures how wide a cone of light the objective collects. With $\lambda = 1.064$ µm and $\mathrm{NA} = 0.5$, $d = 2.6$ µm; with red light at 650 nm and $\mathrm{NA} = 0.8$, $d = 1.0$ µm. A spot that covers one cell in an older process can therefore cover several neighbouring cells in a newer process with smaller cells.

### Skorobogatov and Anderson: a camera flash on SRAM {#flash-sram}

In 2002, Skorobogatov and Anderson showed that light can set or reset individual bits of a microcontroller's memory with very cheap equipment (CHES). They introduced the term semi-invasive for attacks that open the package but leave the die's passivation layer intact.

**Setup and method.** The target was a PIC16F84 microcontroller with 68 bytes of SRAM, opened by a standard depackaging procedure. The light source was a camera flash bought second-hand for 30 dollars, taped to the camera port of a manual probing station set to 1500× magnification. The authors filled the whole memory with a constant value, fired the flash at the die, read the memory back and looked for cells that had changed. An aperture cut from aluminium foil narrowed the light until only one cell changed.

**Results.** They could change any individual bit of the SRAM array. Light on one area of a cell changed it from 1 to 0 and did nothing if it already held 0; light on another area changed it from 0 to 1. By exposing one cell after another, they found that the array is divided into eight blocks, one per bit of the byte, and they mapped each address to its physical position, which tells an attacker where a particular bit lives. The addresses were not in order but fell into three groups.

They repeated the experiment with a red laser pointer bought for 8 dollars and a motorised stage. Its wavelength was about 650 nm, it could be focused to about 1 µm, and they drove it to give up to about 10 mW. The stage scanned the surface automatically, at a rate they estimated could reach 100 flashes per second. The best secure microcontrollers resisted single flashes because their protection state was stored in several bits, but some designs could be made readable by flipping the one flip-flop that latched the read-protection state. They also reproduced on smartcards the fault attack on RSA signatures of Boneh, DeMillo and Lipton, which [fault attacks on public-key cryptography](/fault-attacks-on-rsa-and-ecc#bellcore) explains.

**Their defence.** The authors argued that top-layer metal shields and bus encryption are not enough, because infrared from the back or X-rays get past a shield and registers can be attacked directly. They proposed self-timed **dual-rail logic**, in which each bit travels on two wires: 0 is sent as low-high and 1 as high-low. The combination high-high is an alarm state that spreads through the circuit and locks the device. Because faults tend to produce the forbidden combination, the circuit can be designed so that a single failed transistor raises the alarm instead of leaking a secret.

### Lasers in evaluation labs {#laser-practice}

A camera flash is a **light pulse** with modest control over where it lands, and Yuce and co-authors rate its spatial and temporal precision as medium. A pulsed laser reaches micrometre-level spatial and nanosecond-level temporal precision, enough to target a single transistor, with finely set energy. Breier and Hou describe a standard setup as a laser source, an objective lens, a motorised table and a controller, often with an infrared camera looking through the same lens at the back of the die, and they call laser fault injection the de-facto standard of labs that certify security chips.

Laser shots can also damage a chip. Yuce and co-authors note that a laser pulse can permanently damage a memory or register cell, which shows up as a stuck-at fault, and Skorobogatov and Anderson warned that intense light can trigger latch-up, a short circuit between the supply rails that can destroy a CMOS chip. Yuce and co-authors credit laser and EM pulses, alone among the techniques, with [bit-set, bit-reset and stuck-at faults](/fault-models#bit-effects) in addition to bit flips.

<Quiz id="q3" />

## X-rays and body biasing {#xray-bbi}

**Focused X-rays.** In 2017, Anceau and co-authors used a nanofocused X-ray beam to change the behaviour of single transistors in the memory of a secure circuit (CHES). X-rays pass through the package, so the chip does not have to be opened, and Skorobogatov and Anderson had already pointed out in 2002 that they also pass through top-layer metal. Boulifa and co-authors describe the effect on Flash memory cells and n-channel transistors as **semi-permanent**: it persists after the beam is switched off and disappears only when the circuit is heated. Breier and Hou put the cost of such equipment in the millions of dollars, which keeps the technique out of reach of most attackers. Its importance is the permanence: a fault that stays until the chip is heated defeats any countermeasure that checks the same value twice.

**Body biasing injection.** Every transistor sits in a doped region of silicon, called its body or well, whose voltage shifts the transistor's threshold voltage. In **body biasing injection** (BBI), the attacker presses a conductive needle against the back side of the substrate and applies a short voltage pulse to it. Beringuier-Boher and co-authors studied the technique in practice in 2016, and Chancel, Galliere and Maurine (FDTC 2023) summarise its state. BBI faults are repeatable, and electrical models of the injection have been proposed, but no fault model explaining the origin of the faults had been established when they wrote. They describe improved practices that make BBI more reproducible and a fault attack on a hardware AES coprocessor in a 32-bit microcontroller. BBI needs access to the back side of the die but no optics. On the defender's side, Lacruche and co-authors (DATE 2016) studied forward body biasing as a way to make laser-induced faults less repeatable, which makes an attacker's characterisation harder to reuse.

Two families need only code on the target: misuse of [voltage and frequency scaling](/undervolting-and-dvfs-fault-attacks), which causes glitch-like timing faults, and [Rowhammer](/rowhammer-mechanism#disturbance), which flips DRAM bits by activating neighbouring rows many times.

## Comparing the techniques {#comparison}

The two tables put the published ratings side by side. Temporal precision, spatial precision and cost come from the review by Boulifa, Di Natale and Maistri (2025), except that the glitch rows take their spatial rating from Yuce and co-authors (2018), who also supply the light-pulse row and the intensity controls. The access column follows Breier and Hou, and the permanence column follows Yuce et al. and Boulifa et al.

| Technique | Time | Space | Cost |
|---|---|---|---|
| Clock glitch | high | low | low |
| Voltage glitch | high | low | low |
| Light pulse | medium | medium | low |
| EM pulse | high | medium | medium |
| Laser | very high | high | high |
| X-ray | not rated | very high | very high |

| Technique | Intensity | Access | Lasts |
|---|---|---|---|
| Clock glitch | width | clock pin | transient |
| Voltage glitch | depth, width | supply line | transient |
| Light pulse | energy, width | opened package | transient |
| EM pulse | voltage, width, probe | probe near package | transient (stuck-at also reported) |
| Laser | energy, width, spot | opened package | transient, or stuck-at if the cell is damaged |
| X-ray | not rated | none | semi-permanent, until heated |

The sources do not agree on everything. Boulifa and co-authors leave the spatial precision of glitches unrated, and Yuce and co-authors call it low. Neither review rates body biasing injection, so it has no row. Boulifa and co-authors rate the cost of EM injection as medium, while Yuce and co-authors group it with the laser as high. Such ratings summarise many setups and are best read as an order.

![Chart with cost on the horizontal axis, from low to very high, and spatial precision on the vertical axis, from low to very high. Clock and voltage glitches sit at low cost and low precision. The light pulse sits at low cost and medium precision. The EM pulse sits at medium precision, drawn as a bar from medium to high cost because the two sources disagree. The laser sits at high cost and high precision, and the X-ray beam at very high cost and very high precision. A note reads "more precision costs more".](figures/precision-cost.svg)

*Figure 5. Spatial precision against cost, from the published ratings. The EM bar spans the two sources' cost ratings.*

**Cost in money.** Breier and Hou estimate that a working EMFI setup can be assembled for about 30,000 USD and a laser setup for about 100,000 USD, and they give further price points: a commercial EM pulse injector for about 3,300 USD, more powerful pulse generators for 10,000 to 20,000 USD, a fully assembled laser station normally below 50,000 USD, and a published low-cost laser setup under 500 USD. Seniushin and co-authors (2025) sort evaluation setups into three bands: below about 1,000 USD for open-hardware glitchers and programmable power supplies, 1,000 to 10,000 USD for calibrated EM injection heads, and above 10,000 USD for pulsed lasers and precision stages.

**Cost in time.** Precision also costs search time, because a precise tool must be tried at more positions. Moro and co-authors scanned a 3 mm square in 200 µm steps. Counting both ends, that is $3000/200 + 1 = 16$ positions per side, and their 20 ns window in 200 ps steps gives $20\,000/200 + 1 = 101$ offsets:

$$
16 \times 16 \times 101 = 25\,856 \text{ shots}.
$$

A laser scan of the same square in 5 µm steps needs $3000/5 + 1 = 601$ positions per side:

$$
601 \times 601 \times 101 = 36\,481\,301 \text{ shots}.
$$

At the 100 shots per second that Skorobogatov and Anderson estimated for their motorised stage, the EM scan takes 4.3 minutes and the laser scan 101 hours. Laser campaigns therefore narrow the search first, using the infrared image of the back side to find the block of interest and an oscilloscope to align the shot with the targeted routine, and they repeat each shot to measure a rate instead of a single outcome. [Fault campaign statistics](/fault-campaign-statistics#sample-size) explains how many repetitions a rate needs.

**Choosing a threat model.** A device that an attacker can own, open and study for weeks, such as a payment card, a hardware wallet or a car key, is usually evaluated against lasers, which is why certification labs use them. A device that is hard to obtain or destroyed by opening may only need to resist non-invasive techniques. An evaluation report therefore states which techniques were applied, with which parameters, and whether the setup was [cooperative](/why-faults-happen-timing-violations#vocabulary).

<Quiz id="q4" />

<Quiz id="q5" />

<Quiz id="q6" />

## Defences against local injection and their cost {#defences}

Local techniques defeat several defences that work against global glitches, so the defences below are chosen with the reach of one fault in mind. [Hardware fault countermeasures](/fault-countermeasures-in-hardware) designs them in detail.

**Detect the preparation.** A light sensor inside the package, or a fine wire mesh in the epoxy that stops conducting when cut, detects that the package has been opened. A top-layer metal shield blocks front-side light and probes but, as Skorobogatov and Anderson noted, does nothing against infrared from the back or against X-rays.

**Detect the injection.** Breier and Hou report [glitch detectors](/fault-countermeasures-in-hardware#sensors) that raise an alarm on a sudden change in the electromagnetic field, and low-cost digital sensors that detect laser shots. A sensor protects only the area it can sense, so a small laser spot may land between sensors, and Breier and Hou note that sensors can be overcome by equipment precise enough to work outside their sensing range.

**Tolerate the fault.** [Redundancy](/fault-countermeasures-in-hardware#spatial) computes a result twice or three times and compares. Its weakness is the assumption that one fault cannot hit every copy. Selmke, Heyszl and Sigl (FDTC 2016) broke an AES implementation protected by two copies of the circuit with two laser spots fired at once, one on each copy, and Breier and Hou observe that a triplicated circuit would then need three lasers. EM pulses that skip several consecutive instructions defeat [instruction duplication](/fault-countermeasures-in-software#duplication) in the same way, as the [multiple-fault](/fault-models#multiplicity) discussion shows. Repeating a check later, a form of [temporal redundancy](/fault-countermeasures-in-hardware#temporal), assumes the fault has gone by then, which fails against a laser-induced stuck-at fault or a semi-permanent X-ray fault, so spatial or [information redundancy](/fault-countermeasures-in-hardware#information) such as error-detecting codes is needed there.

**Make one transistor harmless.** Dual-rail logic with an alarm state, as Skorobogatov and Anderson proposed, turns a single forced transistor into a detected error. Its cost is the second wire for every bit and the logic that checks each pair.

**Raise the margin.** Elmohr and co-authors found that processors became less susceptible to EM pulses at higher supply voltages and lower clock frequencies, so running with timing margin helps against EMFI as it does [against glitches](/why-faults-happen-timing-violations#defences), at the price of speed or power.

Each of these defences costs power, time or area, and Breier and Hou conclude that the protection should follow from a risk assessment of assets and threats. A defence is evaluated by the same scans an attacker runs: the evaluator sweeps position, timing and intensity over the whole die and reports the share of faults that the sensors or the redundancy missed, with confidence intervals, together with the sensors' false alarms inside the specified operating range.

<Quiz id="q7" />

<Quiz id="q8" />

## Where the comparison stops {#limits}

The ratings in this chapter describe the stress each technique applies, and they say less about the faults a particular chip will show. Moro and co-authors found a set-at-1 bias that came from one chip's bus precharge, and a chip with a different bus could be biased the other way. Elmohr and co-authors saw the same processors become more or less sensitive as the supply voltage and clock frequency changed. A careful evaluation therefore treats the table as a guide to which techniques to try and then characterises the chip itself, position by position and voltage by voltage, as the published campaigns did.

The next step is to describe the result of all these techniques in one vocabulary. [Fault models](/fault-models) states a fault by its location, timing, multiplicity and effect, and follows a wrong bit into a RISC-V pipeline, where it becomes a skipped or changed instruction.
