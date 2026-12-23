---
title: "The Hardware Supply Chain: Counterfeits, Overproduction, Split Manufacturing and Provenance"
slug: "supply-chain-counterfeits-and-split-manufacturing"
date: "2026-12-24"
updated: "2026-12-24"
description: "How chips are recycled, relabelled, overproduced and cloned on their way from the design house to a circuit board, how test laboratories and on-chip aging sensors catch them, how split manufacturing hides a design from its own foundry, and how chip IDs and package marks trace a part back to its maker."
tags: [hardware-security, supply-chain, counterfeit-ics, overproduction, ip-piracy, hardware-metering, split-manufacturing, provenance]
series: "hardware-security"
series_order: 145
teaches: [hws-counterfeit-types, hws-overproduction-and-ip-piracy, hws-split-manufacturing, hws-provenance-and-traceability]
mentions: [hws-trojan-taxonomy]
prerequisites: [hardware-trojans]
merged_from: []
---

A chip on a circuit board has usually passed through many companies in several countries before it got there. The company that designed it rarely manufactures it: a foundry makes the wafers, another company packages and tests the dies, and distributors and brokers move the parts to the board maker, sometimes years later and through several resellers. Each of those parties holds either the design or the physical parts, and each handoff is a chance to copy, substitute or alter something.

The [previous chapter](/hardware-trojans) dealt with malicious logic added to a design. This chapter covers the other dangers in the chain: counterfeit parts and how they are detected, overproduction and piracy by the foundry, split manufacturing, and the identities that let a buyer trace a part back to its maker.

**Prerequisites:** [Hardware Trojans](/hardware-trojans) for the trigger-and-payload model of a malicious change, and [where bugs enter the design flow](/hardware-vulnerability-classes-and-cwe#design-flow) for the stages from RTL to a packaged chip.

## Who handles a chip before you do {#supply-chain}

Most chip companies today are fabless: they design chips and buy manufacturing from a foundry, because few companies can afford a leading-edge fabrication plant. The company whose name is printed on the part is the original component manufacturer (OCM). Figure 1 follows a part from its design to the scrap yard.

![Stages from top to bottom: design house and IP vendors, foundry, assembly and test, then an authorized distributor and an independent broker side by side, the system integrator, and end of life with e-waste recycling. Arrows show parts moving down the chain, and a dashed arrow from end of life back to the broker is labelled used parts return. Red text beside each stage names its threats: IP piracy and Trojans at design; overproduction, Trojans and leaked layouts at the foundry; rejects resold and overproduction at assembly and test; recycled, remarked and forged papers at the broker; chips harvested at end of life.](figures/supply-chain.svg)

*Figure 1. The hardware supply chain and the threats that enter at each stage. Green boxes are the design house and the parties it contracts with; the grey broker and recycler are outside its view.*

- **Design.** The design house writes RTL, licenses third-party IP blocks such as processor cores, and turns the design into a layout file (GDSII).
- **Fabrication.** The foundry makes masks from the complete layout, processes wafers and runs the first test of each die, wafer sort.
- **Assembly and test.** An outsourced assembly and test company packages the good dies, tests them again and marks each package with the part number, date code and lot.
- **Distribution.** Parts reach board makers through the OCM's authorized distributors, or through independent distributors and brokers who buy and resell stock on the open market.
- **Use and end of life.** A system integrator solders the parts onto boards that run in the field for years. At end of life the boards become electronic waste, much of it shipped abroad for recycling.

The independent market exists for a good reason: aircraft and industrial controllers stay in service for decades and need parts long after the OCM has stopped making them, and brokers are often the only source of such obsolete parts. That market is also where most counterfeits enter.

The threats fall into two groups. Attacks on the design, such as a Trojan, copied IP or a cloned layout, need someone who held the design files or the silicon. Attacks on the parts, such as a used chip sold as new or a relabelled cheap part, need no access to the design at all. The [previous chapter](/hardware-trojans#taxonomy) sorted Trojans by insertion phase, trigger and payload; in counterfeit terms a part carrying a Trojan is a tampered part.

## Seven kinds of counterfeit {#counterfeit-types}

The word counterfeit covers more than a fake. Guin, Huang, DiMase, Carulli, Tehranipoor and Makris (Proceedings of the IEEE, 2014) call a component counterfeit if it is an unauthorized copy, does not meet the OCM's design or performance standards, was not made by the OCM or was made by an unauthorized contractor, is a used, defective or out-of-specification part sold as new or working, or carries false markings or documentation. From that definition they sort counterfeits into seven types (Figure 2).

![A tree with the root counterfeit parts and two groups. Under the OCM's own silicon: recycled (used, sold as new), remarked (forged markings), overproduced (made beyond the contract) and out-of-specification or defective (failed or untested). Under copied, misdocumented or altered: cloned (copied design), forged documentation (false paperwork) and tampered (altered to do harm).](figures/counterfeit-taxonomy.svg)

*Figure 2. The seven types of counterfeit integrated circuit in the taxonomy of Guin et al.*

1. **Recycled.** A used part taken off a scrapped board and sold as new. The boards are heated until the parts drop off, the leads are straightened or the solder balls replaced, and the package is sanded and repainted (blacktopped) before it is marked again. A recycled part works at first, but it has used part of its life, and the removal may have damaged it.
2. **Remarked.** A part with forged markings. The usual aim is to sell a cheap grade as an expensive one: a commercial temperature grade marked as industrial or military grade, or a slow speed grade marked as a fast one. Most recycled parts are also remarked, to give them a plausible new date code.
3. **Overproduced.** Dies made from the OCM's masks beyond the contract, by a foundry, assembly or test site, and sold outside it. The OCM never tested or counted them.
4. **Out-of-specification or defective.** Parts that failed the OCM's tests, or were never fully tested, sold as good, often from scrap that should have been destroyed.
5. **Cloned.** A copy of the design made without the owner's permission, by reverse engineering a chip layer by layer or by using stolen design files.
6. **Forged documentation.** A part whose paperwork, such as its declaration of conformance or its revision history, is false.
7. **Tampered.** A part changed to do harm: a Trojan in the die, a modified package or altered firmware.

The first two dominate: Guin et al. report that recycled and remarked parts together account for more than 80% of reported counterfeit incidents. The scale became public in May 2012, when the US Senate Armed Services Committee published its inquiry into counterfeit parts in the defense supply chain. It found about 1,800 cases of suspect counterfeit electronic parts in 2009 and 2010, involving more than one million individual parts, some of them in military aircraft. In the more than 100 cases it traced back through the supply chain, more than 70 percent of the suspect parts came from China. The inquiry led to section 818 of the National Defense Authorization Act for fiscal year 2012, which made defense contractors responsible for detecting and avoiding counterfeit parts and for the cost of replacing them.

Each type needs a different defence. A recycled part is caught by evidence of use and a remarked part by a reworked surface or a test at the grade it claims, while an overproduced part is physically genuine, so only controls at the factory can stop it.

<Quiz id="q1" />

## Detecting counterfeits after the fact {#detection}

When parts arrive from a source the buyer does not fully trust, a test laboratory authenticates a sample of each lot. Its methods fall into physical inspections and electrical tests.

Physical inspection starts outside the package and works inward.

- **Visual inspection** under a microscope looks for sanding marks, wrong fonts, a date code that does not fit the lot and re-tinned leads.
- **A solvent test** wipes the package with acetone; blacktopping paint comes off, the OCM's laser marking does not.
- **X-ray imaging** shows the die and bond wires without opening the package, for comparison with a known-good part.
- **Scanning acoustic microscopy** finds cracks and delamination, typical damage from heating a part off a board.
- **Material analysis** with X-ray fluorescence checks the lead finish, for example tin-lead solder on a part that should be lead-free.
- **Decapsulation** removes the package with acid so that a microscope can read the die markings.

Electrical tests check behaviour. Parametric tests measure leakage currents and delays over temperature, and a curve tracer compares each pin's current-voltage curve with a known-good part. Functional tests run the part at the grade it claims: a part remarked from commercial to military grade often fails at the cold end of the military range. Burn-in stresses parts to expose weak ones, and structural tests use the internal [scan chains](/debug-ports-as-attack-surface#ship).

Guin et al. list the limits. Many physical tests destroy the part, so only a sample is tested, and a mixed lot can pass. Some tests take hours per part; they cite more than eight hours for an electron microscope analysis. Scan access is usually disabled by fuses in shipped parts, and an obsolete part may have no test program at all. Results depend on the operator: the same part has been judged counterfeit by one laboratory and authentic by another. And the variation between genuine chips is large enough to hide the small shift that use causes.

Statistics can recover that shift. Two aging mechanisms slow a chip down as it is used. Negative bias temperature instability (NBTI) raises the threshold voltage of PMOS transistors while they are switched on, and hot carrier injection (HCI) damages the transistors' insulating oxide as they switch. Huang, Carulli and Makris (DFT 2012) trained a one-class classifier on production test data of new chips only, 49 parametric measurements on 313 microprocessors, and it told new chips from the same chips after accelerated aging in burn-in with 100% accuracy. Zhang, Xiao and Tehranipoor (DFT 2012) used path delays instead: in their simulation of a 45 nm design under NBTI and HCI, a critical path slowed by about 10% after one year of use and about 17% after four years, so most of the aging happens early. Both methods need a population of known-new chips for comparison, which a buyer of an obsolete part usually lacks.

## An on-chip odometer: the ring-oscillator aging sensor {#aging-sensor}

A designer who expects recycling can give the chip its own evidence of use. Zhang, Tuzzio and Tehranipoor (DAC 2012) and Zhang and Tehranipoor (IEEE TVLSI 2014) proposed sensors for Combating Die and IC Recycling (CDIR). The simplest is two identical ring oscillators side by side (Figure 3). The stressed oscillator runs whenever the chip is powered, so it ages. The reference oscillator sits behind a power switch that closes only during a measurement, so it hardly ages. A test reads both frequencies, and if the stressed one is noticeably slower, the chip has been used.

![Two ring oscillators drawn as loops of inverters, one above the other on the same die. The upper, stressed oscillator is connected to the supply whenever the chip is on. The lower, reference oscillator sits behind a power switch that closes only during a test. Both feed a counter and a comparator, which reports the difference in frequency through the test port. A note says that both share the die's process variation and only the stressed one ages.](figures/ro-sensor.svg)

*Figure 3. A ring-oscillator recycling sensor. Comparing the two oscillators cancels the variation they share; only use separates them.*

The pair is needed because of [process variation](/hardware-trojans#post-silicon). Genuine chips differ in speed by several percent, so one oscillator's frequency, compared with a datasheet value, says little about use. Two oscillators a few micrometres apart share almost all of that variation, so their ratio cancels it and leaves only a small local mismatch.

The program below puts numbers on that argument. It is a simulation with stated assumptions: die-to-die variation of frequency with a standard deviation of 5%, a mismatch of 0.5% between the two oscillators, and a stressed oscillator that slows down as a power law of usage time $t$ in years, $d(t) = a\,t^{n}$, fitted through the two published points above. The point at one year gives $a = 0.10$, and the ratio of the two points gives

$$
n = \frac{\ln(0.17/0.10)}{\ln 4} \approx 0.383 .
$$

Each test flags a chip at three standard deviations of its own noise: one oscillator more than 15% below the nominal frequency, or a stressed oscillator more than 1.5% slower than its reference.

```python title="aging.py"
# Simulated recycled-chip sensor: a reference ring oscillator that is power-gated (it does not age)
# beside a stressed one that runs whenever the chip is on. Seeded, so every run prints the same.
import math, random

N, SIG_DIE, SIG_PAIR = 10000, 0.05, 0.005       # chips per row; die-to-die and pair-mismatch spread
N_EXP = math.log(0.17 / 0.10) / math.log(4)     # power law through 10 % at 1 year and 17 % at 4 years

def slowdown(days):                             # fractional slowdown of the stressed oscillator
    return 0.10 * (days / 365) ** N_EXP

rng = random.Random(2026)
print(f"exponent n = {N_EXP:.3f}, seed 2026, {N} chips per row")
print("usage     slowdown  one-RO test  RO-pair test")
for label, days in [("new", 0), ("1 day", 1), ("1 week", 7), ("1 month", 30), ("1 year", 365)]:
    one = pair = 0
    for _ in range(N):
        die = rng.gauss(0, SIG_DIE)             # shared by both oscillators on this die
        mismatch = rng.gauss(0, SIG_PAIR)       # local difference between the two
        f_ref = 1 + die
        f_str = (1 + die) * (1 + mismatch) * (1 - slowdown(days))
        one += f_str < 1 - 3 * SIG_DIE          # one oscillator against the datasheet value
        pair += 1 - f_str / f_ref > 3 * SIG_PAIR  # stressed against reference on the same die
    print(f"{label:8}  {slowdown(days):8.2%}  {one / N:11.2%}  {pair / N:12.2%}")
```

```text id="aging-out"
exponent n = 0.383, seed 2026, 10000 chips per row
usage     slowdown  one-RO test  RO-pair test
new          0.00%        0.12%         0.10%
1 day        1.05%        0.36%        17.93%
1 week       2.20%        0.46%        92.12%
1 month      3.84%        1.00%       100.00%
1 year      10.00%       13.36%       100.00%
```

Both tests flag about 0.1% of new chips, the false-alarm rate of a three-sigma threshold. The pair test catches 17.93% of chips used for a single day, 92.12% after a week and all of them after a month. The one-oscillator test catches only 13.36% even after a year, because a 10% slowdown is smaller than the spread between genuine chips. The power law helps the defender: with $n$ below one, the model's stressed oscillator loses its first percent of speed in its first day of use, and a recycler cannot fully undo it, because NBTI recovers only partly once the stress stops and HCI damage is permanent.

Two further CDIR designs replace the oscillators with a counter of clock cycles, or of toggles of rarely switching signals, whose count is stored in [one-time-programmable memory](/keys-in-hardware#otp) that the recycler cannot erase. They take more area than the oscillator pair, but their reading does not depend on the process, the package or the temperature.

All CDIR sensors share one limit: they protect only new designs that include them, while most counterfeits are recycled legacy parts made before such sensors existed. A sensor also shows only that a chip has been used. It says nothing about a clone, and a cloner who copies the design copies the sensor with it.

<Quiz id="q2" />

<Quiz id="q3" />

## Overproduction and IP piracy {#overproduction}

A foundry holds the complete layout and the masks. Extra wafers cost it little, and the dies they give are genuine in every physical respect. Overproduction is hard to see because the design house learns how many good dies there are from the foundry's own test results.

A design house orders 1000 wafers with room for 400 dies each. The foundry's real yield is 90%, but it reports 80% and ships that many good dies. How many good dies can the foundry keep, and why does the design house not notice?

> [!SOLUTION] Show solution
>
> 1. Good dies made: $1000 \times 400 \times 0.90 = 360000$.
> 2. Good dies reported and shipped: $1000 \times 400 \times 0.80 = 320000$.
> 3. Dies kept: $360000 - 320000 = 40000$, which is 10% of all dies on the wafers.
> 4. The design house sees yield only through the foundry's wafer-sort data, and 80% is a believable yield for a new design. Only a count the foundry cannot falsify, from the design house's own test or from keys it controls, exposes the gap.

Designs are also copied outright. A licensee can reuse a third-party IP core beyond its licence, an insider can leak a layout file, and a competitor can clone a chip by [removing one layer at a time and imaging each](/hardware-trojans#post-silicon), work that Torrance and James (CHES 2009) describe commercial laboratories doing routinely. This is IP piracy, and overproduction is its manufacturing form.

The defences give the design house control after fabrication.

- **Passive metering** gives each chip an identity, a serial number or a fingerprint from process variation, that the design house registers (Koushanfar, Qu and Potkonjak, Information Hiding 2001). A chip that appears with an unknown or duplicated identity reveals overproduction or cloning, but only after it has been sold.
- **Active metering** locks every chip at power-up. Alkabani and Koushanfar (USENIX Security 2007) added states to a design's finite-state machine, so that each chip starts in a locked state chosen by its own unique identity. Only the design house, which knows the added states, can compute the input sequence that brings that chip to the working reset state, so an overproduced chip stays useless.
- **Secure split test** (Contreras, Rahman and Tehranipoor, DFT 2013) puts the design house back into manufacturing test. Each die holds a random number in one-time-programmable memory, and its scan chains and logic pass through [XOR gates that lock them](/logic-locking-and-the-sat-attack#key-gates). The foundry sends each die's random number to the design house and receives a test key for that die; the test key secretly inverts some scan outputs, so the foundry can run the tests but only the design house, which knows the inversions, can tell whether a die passed. After packaging the exchange repeats, and the design house sends a final functional key only for dies it judged good. Overproduced dies never get a key and rejects stay locked.
- **Watermarking** hides the owner's signature in the design, for example as extra timing constraints. It does not stop copying, but it proves authorship later, if the chance that the mark appears by accident is negligible.

Passive metering has the weakness of the problem above: a foundry can pretend that its yield is low and register fewer chips than it made. Active metering and secure split test close that gap by giving the pass or fail decision to the design house. [Logic locking](/logic-locking-and-the-sat-attack#key-gates) and [camouflaging](/logic-locking-and-the-sat-attack#camouflaging), which hide a design's function from the foundry and from reverse engineers, are the subject of the [next chapter](/logic-locking-and-the-sat-attack).

<Quiz id="q4" />

## Split manufacturing {#split-manufacturing}

Only a few foundries can make chips at the most advanced nodes, while a government or company that needs trusted chips can usually trust only a foundry several generations behind. Split manufacturing combines the two. The idea comes from a patent by Jarvis and McIntyre, and the US research agency IARPA funded its development in its Trusted Integrated Chips program.

A chip's layers are asymmetric (Figure 4). In split-manufacturing papers the front end of line (FEOL) means the transistors and the lowest metal layers, whose fine wires only an advanced foundry can print (process engineers count every metal layer as back end). The back end of line (BEOL) is the upper metal layers, whose wider wires are far easier to make. In split manufacturing the untrusted advanced foundry makes the FEOL wafer, the trusted foundry adds the BEOL on top, and the trusted side tests the joined chips.

![A cross-section of a chip. At the bottom, transistors in the silicon; above them three lower metal layers of thin wires; above those two upper metal layers of wide wires, joined to the layers below by vias. A dashed red line marks the split between lower and upper metal, with small circles where vias cross it, the dangling pins that the untrusted foundry sees. Labels on the right: BEOL, the upper metal layers, made by the trusted foundry; FEOL, the transistors and lower metal, made by the untrusted advanced foundry.](figures/split-layers.svg)

*Figure 4. Split manufacturing. The untrusted foundry builds everything below the split; the connections above it are added by a trusted foundry.*

The untrusted foundry sees every transistor and logic cell and the short wires in the lower layers, but its layout has dangling pins where a wire goes up. Without those connections it lacks the netlist, so it can neither reproduce the design nor easily find the spot for a [targeted Trojan](/hardware-trojans#triggers-payloads). How much it cannot know depends on what the visible part gives away, and two papers measured that in different ways.

<Quiz id="q5" />

### The proximity attack {#proximity-attack}

Rajendran, Sinanoglu and Karri (DATE 2013) studied a split in which the wires inside each block of the design stay in the FEOL and the wires between blocks and to the I/O ports go into the BEOL. Their attacker in the FEOL foundry reconnects the dangling pins using hints that the design tools leave behind:

- an output pin of a block connects to an input pin of another block or to an output port, and input and output pins look different in the layout;
- a net enters a block through a single input pin, because placement tools push fan-out into the block it feeds;
- a connection that would close a combinational loop is almost certainly wrong;
- and, above all, floorplanning and placement tools put pins that will be connected close together, to keep wires short and fast.

So the attacker connects each output pin to the nearest remaining candidate. In Figure 5, block A has dangling output pins p, q and r at heights 5, 3 and 1, and block B has input pins x, y and z at the same heights, 2 units further right. The real connections are p to x, q to y and r to z. Each output pin's nearest input pin is directly across, 2 units away, while the diagonal candidates are $\sqrt{2^2 + 2^2} \approx 2.83$ units away or more, so the attack gets all three right.

![Two panels. In each, block A on the left has output pins p, q and r on its right edge at heights 5, 3 and 1, and block B on the right has input pins x, y and z at the same heights two units away. Left panel, before the defence: the attacker's nearest-pin guesses p to x, q to y and r to z are drawn in green, all correct. Right panel, after the designer swaps the positions of q and r: the attacker's guesses p to x, r to y and q to z are drawn, the first in green and the other two in red, while dashed grey lines show the real, longer connections q to y and r to z.](figures/proximity.svg)

*Figure 5. The proximity attack on three dangling pins, before and after the designer swaps two pins.*

On ISCAS-85 benchmark circuits the attack made 96% of the missing connections correctly on average, and the reconstructed circuits' outputs differed from the originals in about 10% of bits, under 6% for most circuits.

The authors' defence swaps pins so that a wrong pin is the nearest, at the price of longer BEOL wires. In the right half of Figure 5, q and r trade places, the attacker joins q to z and r to y, and gets one connection of three right. The authors chose the pins to swap with fault-analysis techniques from testing, so that each wrong connection corrupts as many outputs as possible. With swapping the attack still made 87% of the connections correctly, yet the reconstructed outputs differed from the originals in 42% of bits on average, close to the ideal of 50%, at which the attacker's circuit says nothing about the real outputs. On one circuit, 85% correct connections already gave 50% wrong output bits, so the fraction of correct connections is a poor security metric. Later work improved both sides, with placement that considers security on one side and attacks using network flows and machine learning on the other; every such defence costs wire length, and with it delay and power.

<Quiz id="q6" />

### Lifting wires into a trusted tier: k-security {#k-security}

Imeson, Emtenan, Garg and Tripunitara (USENIX Security 2013) asked a sharper question with a stronger attacker. Their chip is built in 2.5D: an untrusted bottom tier with all the logic cells and some wires, and a trusted top tier, an interposer, that holds only metal wires and joins the bottom tier at bond points. The designer chooses which wires to lift into the top tier. The attacker at the bottom tier's foundry also has the complete original netlist, from an accomplice in the design team, and wants to insert a targeted Trojan: to find, say, the cell that holds a processor's privilege bit.

The attacker sees the bottom tier as a graph of cells, with their types, and the wires that were not lifted, and must match it to the netlist. A matching is a one-to-one map from bottom-tier cells to design cells that keeps cell types and maps every visible wire onto a real wire of the design. A design cell $u$ is **$k$-secure** if some matchings send at least $k$ different bottom-tier cells to $u$, so the attacker cannot tell which of $k$ cells is the target, and the circuit is $k$-secure if every cell is. Imeson et al. proved that deciding $k$-security is NP-complete, and chose wires to lift greedily with a [SAT solver](/logic-locking-and-the-sat-attack#sat-attack) checking each choice.

With no wire lifted, most cells are 1-secure, because their connections identify them. With every wire lifted the attacker sees only cell types, so the circuit's $k$ is the number of cells of its rarest type, and a design built from few cell types has more room to hide.

Figure 6 shows a full adder made of nine NAND gates, numbered as in the program, so the bound is 9. The program tries every set of lifted wires, smallest first, and reports the fewest that reach each $k$. Its core lists, for every design cell, the bottom-tier cells that some matching sends to it.

![A netlist of nine NAND gates drawn as numbered circles. Cell 1 takes inputs A and B and feeds cells 2, 3 and 9; cells 2 and 3 feed cell 4, which computes A xor B; cell 4 feeds cells 5 and 6; cell 5, which also takes the carry input, feeds cells 6, 7 and 9; cells 6 and 7 feed cell 8, the sum; cell 9 is the carry out. Four wires, 1 to 9, 4 to 5, 4 to 6 and 6 to 8, are drawn dashed and marked lifted. What remains splits into a diamond of cells 1 to 4 and a piece made of cells 5 to 9.](figures/nand-adder.svg)

*Figure 6. A full adder of nine NAND gates. Lifting the four dashed wires makes every cell 2-secure.*

```python id="ksec-core"
def suspects(visible):
    """For each gate u of the design, the bottom-tier gates that could be u under some mapping."""
    sus, real = {u: set() for u in GATES}, set(WIRES)
    last = {v: [(a, b) for a, b in visible if max(a, b) == v] for v in GATES}
    def extend(phi, free):                      # phi maps bottom-tier gates 1, 2, ... to design gates
        v = len(phi) + 1
        if v > 9:
            for b, u in phi.items():
                sus[u].add(b)
            return
        for u in sorted(free):
            phi[v] = u                          # every visible wire must be a real wire of the design
            if all((phi[a], phi[b]) in real for a, b in last[v]):
                extend(phi, free - {u})
            del phi[v]
    extend({}, set(GATES))
    return sus
```

<details><summary>Full program</summary>

```python title="ksec.py"
# k-security (Imeson et al. 2013) of a full adder built from nine NAND gates. Every gate has the
# same type, so the attacker tells gates apart only by the gate-to-gate wires left in the bottom tier.
from itertools import combinations

WIRES = [(1, 2), (1, 3), (1, 9), (2, 4), (3, 4), (4, 5), (4, 6), (5, 6), (5, 7), (5, 9), (6, 8), (7, 8)]
GATES = range(1, 10)

def suspects(visible):
    """For each gate u of the design, the bottom-tier gates that could be u under some mapping."""
    sus, real = {u: set() for u in GATES}, set(WIRES)
    last = {v: [(a, b) for a, b in visible if max(a, b) == v] for v in GATES}
    def extend(phi, free):                      # phi maps bottom-tier gates 1, 2, ... to design gates
        v = len(phi) + 1
        if v > 9:
            for b, u in phi.items():
                sus[u].add(b)
            return
        for u in sorted(free):
            phi[v] = u                          # every visible wire must be a real wire of the design
            if all((phi[a], phi[b]) in real for a, b in last[v]):
                extend(phi, free - {u})
            del phi[v]
    extend({}, set(GATES))
    return sus

def k_of(lifted):                               # k is the smallest suspect set over all gates
    return min(len(s) for s in suspects([w for w in WIRES if w not in lifted]).values())

print("k  fewest wires lifted  one such set")
found = set()
for r in range(len(WIRES) + 1):                 # every subset, smallest first: the exact optimum
    for lifted in combinations(WIRES, r):
        k = k_of(set(lifted))
        if k not in found:
            found.add(k)
            print(f"{k}  {r:19}  {' '.join(f'{a}-{b}' for a, b in lifted) or '(none)'}")
```

</details>

```text id="ksec-out"
k  fewest wires lifted  one such set
1                    0  (none)
2                    4  1-9 4-5 4-6 6-8
3                    6  1-2 1-3 2-4 4-5 4-6 5-9
4                    7  1-2 1-3 1-9 2-4 4-5 4-6 5-6
5                    8  1-2 1-3 1-9 2-4 3-4 4-5 4-6 5-6
6                    9  1-2 1-3 1-9 2-4 3-4 4-5 4-6 5-6 5-7
7                   10  1-2 1-3 1-9 2-4 3-4 4-5 4-6 5-6 5-7 5-9
8                   11  1-2 1-3 1-9 2-4 3-4 4-5 4-6 5-6 5-7 5-9 6-8
9                   12  1-2 1-3 1-9 2-4 3-4 4-5 4-6 5-6 5-7 5-9 6-8 7-8
```

With nothing lifted the adder is 1-secure; only cells 2 and 3, which the netlist treats symmetrically, can be confused with each other. Lifting the four wires 1-9, 4-5, 4-6 and 6-8 makes every cell 2-secure: the bottom tier then holds a diamond of four cells and a piece of five, and each fits two places in the design, because cells 5 to 8 form a second diamond and cell 5 drives three cells, as cell 1 does. Beyond $k = 3$ each extra unit of security costs one more lifted wire, and 9-security needs all 12.

On the c432 benchmark, about 200 cells and 303 wires built from inverters, NAND and NOR gates, Imeson et al. found that at least 145 of the 303 wires had to be lifted before the circuit was more than 1-secure. An 8-secure version, with about 66% of the wires lifted, cost 1.6 times the power, 1.8 times the delay and about 3 times the area of the original, because lifted wires are long and bond points take space. On a DES circuit of about 35,000 cells they reached 64-security; lifting only the 13% of wires between rounds already gave 16-security, because the rounds are identical circuits. Their target, an output bit of round 14 that a fault attack wants forced to zero, became 256-secure: an attacker must now attach a Trojan to all 256 candidates, which turns a Trojan of 3 logic gates into one of 1280.

Split manufacturing has further costs: the trusted foundry must align its layers to a wafer from a different process, both foundries must agree on design rules at the split, and chips can be tested only after the halves are joined. Its protection also ends with fabrication, since a counterfeiter who buys one finished chip can reverse engineer the complete design.

<Quiz id="q7" />

## Provenance and traceability {#provenance}

Provenance is the record of where a part came from and who has held it since; traceability is the ability to follow that record.

**Electronic chip IDs.** Many chips burn a unique identifier, an electronic chip ID (ECID), into fuses at wafer test. Vendors commonly fill it with the wafer lot, the wafer number and the die's position on the wafer, and the boundary-scan standard IEEE 1149.1-2013 added an optional ECIDCODE instruction for reading it through the [JTAG port](/debug-ports-as-attack-surface#jtag). The OCM can check a suspect part's ID against its records: an ID never shipped, an ID seen twice, or a lot the records place in a different product reveals a counterfeit. An ECID is only a readable number, though, and a cloner can program the same value into a copy, so it gives traceability without proving that the chip is genuine.

**Unclonable identities.** Authentication needs something the chip can show and nobody can copy. A physically unclonable function (PUF) derives a response from manufacturing variation in the chip's own circuits. The OCM records challenge-response pairs at test, and later asks the chip for a response it has never used before; a clone, made on different silicon, answers differently. [Physically unclonable functions](/physically-unclonable-functions#concept) covers how PUFs are built and why their responses are noisy. A key in fuses used in a challenge-response protocol does the same job, for as long as the key stays secret.

**Package IDs.** Active and obsolete parts cannot gain new circuits, so marks go on the package instead. In DNA marking, a synthetic DNA sequence is mixed into an ink and applied to the package; a quick check looks for the ink's fluorescence, and a laboratory test compares the sequence with a database. Guin et al. note that the US Department of Defense mandated DNA marks on some components, and also that the quick check can be imitated and the laboratory test is slow and costly. Nanorod marks, patterns of rods that come out different every time they are grown, work the same way. DARPA's SHIELD program, announced in 2014, went further: a dielet of 100 by 100 micrometres, with an encryption engine and tamper sensors, inserted into a host chip's package without any electrical connection to it, read over a short-range radio by a probe that checks it against a server, at a target cost below one cent.

**Procedures.** Much of the defence is policy. SAE International's standards AS5553 (for organisations that build systems), AS6081 (independent distributors), AS6496 (authorized distributors) and AS6171 (test methods) start from one rule: buy from the OCM or its authorized distributors, who can document an unbroken chain from the factory, and test anything from another source. Paperwork from an unknown broker proves nothing, which is why forged documentation is a counterfeit type of its own.

The table follows Guin et al.'s comparison of the defences by the counterfeit types they address.

| Defence | Applies to | Counterfeit types addressed |
|---|---|---|
| Aging sensors (CDIR) | new designs | recycled, remarked |
| Secure split test | new designs | overproduced, out-of-specification, cloned |
| Metering, PUF identities | new designs | overproduced, cloned |
| Split manufacturing | new designs | overproduced, cloned |
| Camouflaging, watermarking | new designs | cloned |
| Package IDs (DNA, nanorods) | any part, including obsolete ones | recycled, remarked |

Only package marks and procurement rules reach parts that already exist, and no row covers tampered parts, which are the subject of [Trojan detection](/hardware-trojans#pre-silicon).

<Quiz id="q8" />

## A last exercise: one incident, four questions {#exercise}

A maintenance depot replaces a failed flight-control board. The processor on the new board was bought from a broker, because the OCM discontinued it 8 years ago, and it fails a functional test at −40 °C although its marking says it is rated down to −55 °C. X-ray images show the same die and bond wires as a known-good part. What kind of counterfeit is it most likely to be, what would you test next, which of the chapter's defences could have prevented it, and which could not?

> [!SOLUTION] Show solution
>
> 1. **Classify.** The die matches the genuine part, so it is not a clone. A part that fails inside its marked temperature range is typically a lower-grade die remarked as a military grade. A part from a broker 8 years after production ended may well be recycled too. Remarked, and possibly recycled, is the working hypothesis.
> 2. **Test next.** Inspect the surface under a microscope and with a solvent for blacktopping; look at the leads or solder balls for signs of earlier soldering; check for delamination from heating with acoustic microscopy; decapsulate one part of the lot to confirm the die's maker and revision (the grade is set by screening, not by the die, so only a temperature test reveals it). Then test a larger sample over the full temperature range.
> 3. **What could have prevented it.** Buying enough parts from an authorized source before production ended, a package mark checked against the OCM's database, which works even for old parts, and a procurement process that sends every broker purchase to testing before the parts are stocked.
> 4. **What could not.** An aging sensor, secure split test, metering or split manufacturing would have to be part of the chip's design, which predates them, and most of them address other types. On-chip defences protect the next generation of parts; for parts already in circulation, inspection, testing and procurement rules are what remains.

The next chapter, on [logic locking and the SAT attack](/logic-locking-and-the-sat-attack), returns to the untrusted foundry and asks whether a design can be made useless to anyone without a secret key.
