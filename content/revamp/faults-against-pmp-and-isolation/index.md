---
title: "Faults Against Isolation: Corrupting PMP Configuration and Capabilities"
slug: "faults-against-pmp-and-isolation"
date: "2026-12-24"
updated: "2026-12-24"
description: "Isolation hardware enforces whatever configuration software wrote. This chapter shows how a skipped or corrupted write to the RISC-V PMP registers, or one flipped bit in a CHERI capability, removes a protection, works out what every single-bit flip of a NAPOT entry does, and weighs the defences: read-back checks, redundant storage and locking."
tags: [hardware-security, fault-injection, pmp, risc-v, cheri, isolation, countermeasures]
series: "hardware-security"
series_order: 130
teaches: [hws-pmp-config-fault-targets, hws-skip-vs-corrupt-write, hws-cheri-under-faults]
mentions: [hws-pmp-switch-cost, hws-fault-model-parameters, hws-tag-bit-integrity]
prerequisites: [undervolting-and-dvfs-fault-attacks, pmp-in-practice-reconfiguration-and-limits]
merged_from: []
---

A PMP check runs on every load, store and instruction fetch that it governs, in hardware, and no bug in user or supervisor software can switch it off. The configuration it enforces, however, is written by a handful of machine-mode instructions, and the check trusts those values completely. A fault that hits one of these writes, or the register that holds the result, changes every check that follows. The same is true of the bounds and the tag that a CHERI processor checks on every pointer use. This chapter follows faults into the configuration and the metadata, using the published experiments on RISC-V cores and CHERI emulators, and asks which defences catch which faults.

The earlier chapters of this part supply the tools. A fault is described by its location, timing, multiplicity and effect, as in [fault models](/fault-models#parameters), and the [previous chapter](/undervolting-and-dvfs-fault-attacks) showed that software alone can sometimes produce one. The PMP side builds on [how a switch rewrites the PMP registers](/pmp-in-practice-reconfiguration-and-limits#csr-writes) and the capability side on [the tag bit](/cheri-capabilities#tag). Every experiment in the chapter is a model: two small Python programs and a bare-metal RISC-V program under QEMU, with the faults simulated.

**Prerequisites:** [PMP entries and NAPOT encoding](/riscv-pmp#modes), [what the lock bit freezes](/pmp-as-a-security-boundary#lock), [the inconsistent window during a rewrite](/pmp-in-practice-reconfiguration-and-limits#window) and [capability fields](/cheri-capabilities#fields).

## Where a fault meets the protection chain {#targets}

Isolation on a RISC-V microcontroller or a TEE is a chain of steps. Machine-mode code computes the register values, executes a few CSR instructions (`csrw`, or `csrs` and `csrc`, which set and clear bits), the values sit in the `pmpcfg` and `pmpaddr` registers, and the hardware compares every access with them. A fault can strike each link. None of the published PMP attacks breaks the comparison logic itself; they change its inputs.

![Blue boxes on the left form the protection chain from top to bottom: machine-mode code computes the values; csrw, csrs and csrc write the CSRs; pmpcfg and pmpaddr hold the values; the check runs on every access. A fifth blue box, the capability tag, bounds and address (CHERI only), feeds the check from below. A red box beside each blue box names the fault that strikes there: a flip in the pipeline corrupts a value (Quénéhervé, 2024); skip the write (Nashimoto); flip, set or reset stored bits (Quénéhervé); skip the check but keep the store (Schreyer); flip a tag, bounds or address bit, or skip a bounds-setting instruction (Schreyer, Thoma). A note says the registers are written once per boot in a static monitor and at every switch in TEEs, zone kernels and real-time kernels.](figures/chain.svg)

*Figure 1. The protection chain and where the faults of this chapter land.*

**Why the configuration is a single point of failure.** The check is repeated billions of times, but each repetition reads the same few registers. A transient glitch on the check affects one access. A wrong value in a register affects every access until the register is written again, and for a locked entry that means until the next reset. In the tuple of [fault models](/fault-models#parameters), a fault on the configuration has a short timing (one write) and a very long effect.

**How often the window opens.** Quénéhervé, Tanguy, Dafali and Lapôtre sorted PMP-based software into four classes in a 2026 conference paper, and the classes differ in how often they write the configuration.

- **C1, dynamic TEEs** such as [Keystone and Penglai](/riscv-enclaves-keystone-and-penglai#pmp-wall) rewrite entries on every enclave entry and exit.
- **C2, zone kernels** such as MultiZone reload the whole table at each zone switch.
- **C3, static firmware monitors** such as OpenSBI write their entries once at boot and keep them; the paper's model of this class also locks them.
- **C4, real-time kernels** such as Tock and Zephyr rewrite entries on every context switch.

Every write is a fault window. C3 offers one window per boot, and a fault there persists for the whole uptime. C1, C2 and C4 offer one window per switch, as many as the attacker can trigger, each a [few dozen instructions](/pmp-in-practice-reconfiguration-and-limits#cycles) long.

<Quiz id="q1" />

## Skipped writes and corrupted writes {#skip-vs-corrupt}

Two fault models dominate the published work, and they behave differently. A **skipped write** is an instruction skip on the CSR instruction: the register keeps the value it had before, which is the no-update effect of [fault models](/fault-models#bit-effects). A **corrupted write** stores a wrong value: one or more flipped bits, all zeros, all ones, or the right pattern shifted.

The difference matters for the attacker. The result of a skip is fully predictable, because it is the previous configuration, and in a task switch that is the configuration of the task that ran before. The attacker who runs the next task therefore inherits the previous task's rights, and knows in advance exactly which. A corrupted value depends on which bits the fault hits, so the attacker gets a distribution of outcomes and keeps the useful ones.

A switch written with `csrc` and `csrs` shows how much the instruction sequence matters. To move RAM rights from task A to task B, the code clears the bytes of the changing entries and then sets the new bytes. Skipping the clear leaves the bitwise OR of the old and new bytes, so A's rights survive. The model below runs that four-instruction sequence and skips each instruction in turn; the bytes are NAPOT configurations, with 0x18 meaning no rights and 0x1B meaning read and write.

```python title="switch_skip.py"
# A task switch from A to B in the switching method: one csrc/csrs pair on
# pmpcfg0 moves the RAM rights. Entry 2 covers A's RAM, entry 3 covers B's.
NONE, RW = 0x18, 0x1B                    # NAPOT with no rights / with R and W
RUN_A = NONE << 24 | RW << 16            # entry 3 closed, entry 2 open
RUN_B = RW << 24 | NONE << 16            # entry 3 open, entry 2 closed
CLEAR = 0xFF << 24 | 0xFF << 16          # the two bytes being changed
PROG = [("lw", CLEAR), ("csrc", None), ("lw", RUN_B), ("csrs", None)]

def switch(skip):
    cfg, a5 = RUN_A, 0                   # a5 holds 0 before the sequence
    for i, (op, value) in enumerate(PROG):
        if i == skip:
            continue
        if op == "lw":
            a5 = value
        elif op == "csrc":
            cfg &= ~a5
        else:
            cfg |= a5 & 0x9F9F9F9F       # bits 6 and 5 of each byte read 0
    return cfg >> 16 & 0xFF, cfg >> 24 & 0xFF

for skip in [None, 0, 1, 2, 3]:
    a, b = switch(skip)                  # bit 0 of a byte is R
    result = ("B can read A's RAM" if a & 1 else
              "isolation holds" if b & 1 else "B cannot use its RAM")
    name = "nothing" if skip is None else f"{skip + 1}: {PROG[skip][0]}"
    print(f"skipped {name:<8} entry 2 = 0x{a:02x}, entry 3 = 0x{b:02x}: {result}")
```

```text id="switch-out"
skipped nothing  entry 2 = 0x18, entry 3 = 0x1b: isolation holds
skipped 1: lw    entry 2 = 0x1b, entry 3 = 0x1b: B can read A's RAM
skipped 2: csrc  entry 2 = 0x1b, entry 3 = 0x1b: B can read A's RAM
skipped 3: lw    entry 2 = 0x9f, entry 3 = 0x9f: B can read A's RAM
skipped 4: csrs  entry 2 = 0x00, entry 3 = 0x00: B cannot use its RAM
```

Three of the four single skips break isolation. Skipping the first load leaves `a5` at 0, so the clear clears nothing, which has the same effect as skipping the clear. Skipping the second load leaves the clear mask in `a5`, so the set turns on every bit of both bytes: the entries become locked read-write-execute regions. Only skipping the set fails safe, because B then has no rights at all and faults on its first stack access. The same switch written as a load and one `csrw` of the whole register has two skips to fear: skipping the `csrw` leaves the old value, and skipping the load writes whatever `a5` held. Figure 2 sets the two fault models side by side.

![Before the write, a PMP register holds task A's rights, and the switch writes task B's value. Correct write: the register holds B's rights. Skipped write: it still holds A's rights, so B inherits exactly what A had. Corrupted write: it holds B's value with a flipped bit, so the region shrinks, moves or widens, or the rights change. A last box shows the csrc and csrs pair with csrc skipped: csrs ORs the new byte into the old one, 0x1B OR 0x18 = 0x1B, and A's read and write rights survive.](figures/skip-corrupt.svg)

*Figure 2. A skipped write reproduces the previous configuration; a corrupted write produces a new one.*

<Quiz id="q2" />

## Skipping the write on a real TEE {#nashimoto}

In 2022, Nashimoto, Suzuki, Ueno and Homma showed that skipping one PMP write is enough to read another application's memory on RISC-V (IACR Transactions on Cryptographic Hardware and Embedded Systems).

**Threat model.** The attacker holds the target device and an identical second device for profiling, can run any user-mode application, and knows the TEE's code and its PMP values. The attacker cannot run code in machine mode and cannot place a trigger inside the monitor of the target.

**The targets.** The authors built a proof-of-concept TEE on a Rocket-based core in an FPGA at 65 MHz, with three applications and two ways of using the PMP. The **rewriting method** rewrites all entries at each switch; skipping the `csrw pmpaddr3` that installs the next application's RAM left the RAM entry pointing at the previous application's RAM. The **switching method** keeps one entry per region and flips their permission bits with `csrc` and `csrs`; skipping the `csrc` left the previous application's RAM readable, as in the model above. In both cases the attacker's application dumped a secret held by the trusted one.

**Finding the moment.** A glitch must land on one privileged instruction that the attacker cannot profile on the target. The authors took the glitch strength from the profiling device, where they could place a trigger, and the timing from electromagnetic templates: averaged traces of the switch with and without the target instruction, matched against a trace of the victim's switch. Around each candidate timing they then tried the 100 offsets within 50 cycles on either side, which came to 2,400 trials for the rewriting method (24 candidates) and 4,500 for the switching method (45 candidates), against roughly 314,600 and 469,950 for a brute-force search over every cycle of the switch (65 MHz times 4.84 ms and 7.23 ms). Both reductions exceed 99%.

**On Keystone.** The authors then attacked [Keystone](/riscv-enclaves-keystone-and-penglai#pmp-wall), an open-source RISC-V TEE, on a HiFive Unleashed board with electromagnetic pulses, using a trigger they added to its security monitor. With 80 ns pulses at 270, 280 and 290 V, they report the expected skip in 33%, 39% and 42% of 100 attempts each.

**Limits.** Success depends on the PMP layout. With TOR entries, a skipped address write can shrink a range as well as widen it, and only widening helps the attacker. Swapping the order of two entries in the rewriting method made the attack swap ROM and RAM rights and fail. Under a round-robin scheduler such as MultiZone's, the attacker can only target the application that ran just before it.

**The countermeasure: jump-address masking.** At build time, each application's entry and return addresses are XORed with a hash of the PMP values the application must run with. At run time, after writing the PMP, the monitor hashes the registers as they actually are and unmasks the address with that hash before jumping. If any write was skipped, the hash differs and the jump lands outside the application, so the attack fails even when several writes are skipped. The authors chose the hash from a universal family so that a wrong mask is very unlikely to land inside the application, and measured its cost on the FPGA: 127.75 µs per switch, which makes switches 1.8 times (rewriting) and 2.2 times (switching) slower, or about 1.3% of a 10 ms application slot. They argued its security but did not test it under fault injection.

> [!DEEPER] Going deeper
> **Why a wrong mask almost never lands inside the application.** The masked address and a corrupted mask behave like random $n$-bit numbers, so the chance that a wrong address falls inside an application of $2^m$ bytes is $2^{m-n}$. A build must avoid this for every pattern of skipped register writes; with $N$ PMP registers there are $c = 2^{N}$ patterns, and a hash choice passes with probability $p = (1 - 2^{m-n})^{c}$. For the FPGA TEE, $n = 32$, $m = 16$ and $N = 10$ registers give $p = 0.984$, and the build simply draws another hash when one fails.
>
> **TrustZone.** The authors argue that the attack carries over to application isolation on Arm, where an MPU or MMU is reconfigured at each switch, but not to the boundary between the secure and non-secure worlds on Armv8-M, because the SAU that draws it is written once at boot. [TrustZone-M](/trustzone-m) treats the SAU.

<Quiz id="q3" />

## Corrupting the written value {#queneherve}

Quénéhervé and colleagues asked the other question: what values does a glitched configuration write produce? In a 2024 paper (Euromicro DSD) they glitched the clock of CVA6, an open-source 64-bit RISC-V core, on an FPGA board, and in the 2026 paper they repeated the campaign on three cores: Ibex, VexRiscv and CVA6.

**The scenario.** Machine-mode firmware writes `pmpcfg0` = 0x99 and `pmpaddr0` = `0x0800_018F`, a locked, read-only NAPOT region of 128 bytes at `0x2000_0600`, and then tries to write into it. A correct run traps. After each glitch the firmware reports both registers over a serial line. In the 2026 study every PMP register first held 0x76, so a register that kept 0x76 shows a no-update and one that reads zero shows a reset.

**The campaigns.** In the 2026 study each glitch is set by a width and an offset within the clock period, each swept from −45% to 45% of the period in steps of 1%, and by its delay in cycles after a trigger, over a 101-cycle window: $91 \times 91 \times 101 = 836\,381$ glitches per core, each lasting one cycle. The 2024 campaign repeated each glitch on 5 consecutive cycles and swept a wider grid, so its counts cannot be compared with the 2026 rows.

| Core (study) | Glitches | Crashes | Corrupted PMP | Share of glitches |
|---|---|---|---|---|
| CVA6 (2024) | 1,970,001 | 50,146 | 5,561 | 0.28% |
| Ibex (2026) | 836,381 | 1,381 | 2,202 | 0.26% |
| VexRiscv (2026) | 836,381 | 48,510 | 43 | 0.0051% |
| CVA6 (2026) | 836,381 | 51,664 | 1,627 | 0.19% |

In the 2024 study, 4,267 of the 5,561 corrupted configurations let the program write into the protected region. The same glitch generator and firmware gave very different results on different cores: Ibex had the most corruptions and the fewest crashes, while on VexRiscv nearly every effective glitch crashed the system.

**What the corruptions were.** The authors sorted corrupted runs into complex effects (random values, several registers, the right value in the wrong register), runs where only one of the two registers changed, and runs where both changed. At the bit level the 2026 paper reports three findings that matter for isolation.

- On CVA6, clearing bit 0 of `pmpaddr0` made up over 69% of the single-bit flips. As the [worked example](#napot-flip) shows, this shrinks the region to 8 bytes.
- On Ibex, single-bit flips of `pmpcfg0` (369 runs) hit X in 74% and A[0] in 22% of the cases.
- Multi-bit flips cleared the lock bit in 89% of 72 runs on CVA6 and 72% of 530 runs on Ibex.

The last finding settles a common misunderstanding. The L bit makes the hardware ignore later software writes. It does nothing against a fault, which can clear L along with everything else, and the 2026 paper maps each effect onto the four classes: for a C3 monitor, a cleared L makes the boot-time lock overwritable.

**Where the faults arise.** To locate the source, the 2024 study added Hamming-code filters, which correct any single-bit flip, to the registers of CVA6's decode stage. Corruptions fell from 5,561 to 1,783, a drop of 68%, for 5.6% more lookup tables and 1.9% more flip-flops. This suggests that most corruptions began as single-bit flips in pipeline registers upstream of the PMP unit, so protecting the PMP registers alone cannot stop a wrong value from being written into them.

> [!DEEPER] Going deeper
> **Crashes rose too.** With the filters, crashes went from 50,146 to 122,047, about 2.4 times as many. The paper does not discuss this, and a reader should keep in mind that some faults may have moved from the corruption class into the crash class rather than disappearing. A countermeasure evaluation needs all outcome classes side by side, a point taken up in [fault campaign statistics](/fault-campaign-statistics#campaign).
>
> **Two slips in the 2026 paper.** Its Figure 1 labels the address as the base shifted right OR 0x3F, which would set six low bits, while the text gives the low bits 01111, an OR with 0xF as in the value `0x0800_018F`, so the label is a typo. Its discussion also calls Keystone a class 3 system and the boot-time monitors class 4; the classes are the ones listed in [the first section](#targets).

## One flipped bit in a NAPOT entry {#napot-flip}

The campaigns report which bits flip; the PMP rules decide what each flip does to the entry of the glitch studies.

**Encoding.** A `pmpaddr` register holds a physical address shifted right by two bits, so the base `0x2000_0600` becomes `0x0800_0180`. A NAPOT region of $2^{y+3}$ bytes is marked by $y$ trailing ones, and $128 = 2^{4+3}$ gives $y = 4$. Setting the four low bits gives `0x0800_018F`, whose low five bits are 01111: four ones and a zero that ends the size field.

**Flipping bit 0.** The value becomes `0x0800_018E`. It has no trailing ones, so $y = 0$ and the region is $2^{0+3} = 8$ bytes. The base is the value with its low bit cleared, shifted back left by two: `0x2000_0638`. Only the 8 bytes from `0x2000_0638` to `0x2000_063F` stay protected, and the other 120 bytes of the original region match no entry. A machine-mode store that matches no entry succeeds, so 120 bytes become writable. In a C1 enclave, the same flip leaves almost all of the enclave's memory outside its boundary.

**Flipping bit 5.** The value becomes `0x0800_01AF`. The size field is unchanged, so the region is still 128 bytes, but the base moves up by $2^{5+2} = 128$ bytes to `0x2000_0680`. The window now protects the next 128 bytes and leaves all of the original ones open. In general, flipping address bit $b \ge 5$ moves the window by $2^{b+2}$ bytes.

**Flipping bit 4.** The value becomes `0x0800_019F`, with five trailing ones: a 256-byte region at the same base. The original 128 bytes stay protected, and the 128 bytes above them become read-only for every mode, which can break whatever lives there.

![An axis of byte offsets from the region's base, from +0 to +256 in steps of 64. The golden region covers offsets 0 to 128: 128 bytes, locked and read-only. Four rows show the region after one flipped bit of pmpaddr0. Bit 0: only the 8 bytes from offset 56 to 64 stay protected, and 120 bytes are exposed. Bit 3: the lower 64 bytes stay protected and the upper 64 are exposed. Bit 4: a 256-byte region, nothing exposed, and the 128 bytes above the original region are newly locked (lighter). Bit 5: the region moves up to offsets 128 to 256, and all 128 original bytes are exposed.](figures/napot-flip.svg)

*Figure 3. Where entry 0 lands after one flipped bit of `pmpaddr0`. Hatched bytes of the original region are exposed to machine-mode stores.*

<Quiz id="q4" />

## Every single-bit flip, classified {#all-flips}

The program below decodes every single-bit flip of the entry with the matching rules of the RISC-V privileged specification and counts, for each, how many of the 128 protected bytes a machine-mode store can then write. It flips each of the 32 bits of `pmpaddr0`, as on RV32 cores such as Ibex, and each of the 8 bits of entry 0's configuration byte. Bits 6 and 5 of a configuration byte are reserved and read as zero, so flips there have no effect.

```python id="pmp-core"
def region(cfg, addr):
    """The bytes [lo, hi) that the entry matches."""
    a = cfg >> 3 & 3
    if a == OFF:
        return 0, 0
    if a == TOR:                         # entry 0: from address 0 up to pmpaddr0
        return 0, addr << 2
    if a == NA4:
        return addr << 2, (addr << 2) + 4
    y = (~addr & (addr + 1)).bit_length() - 1        # number of trailing ones
    lo = (addr >> (y + 1) << (y + 1)) << 2
    return lo, lo + (1 << (y + 3))


def writable(cfg, addr, x):
    """No match: M-mode may write. Match: only if L is clear or W is set."""
    lo, hi = region(cfg, addr)
    return not lo <= x < hi or not cfg & 0x80 or bool(cfg & 2)
```

```text id="flip-out"
golden       NAPOT 0x2000_0600 128 B L=1 XWR=001  exposed   0
addr bit  0  NAPOT 0x2000_0638   8 B L=1 XWR=001  exposed 120
addr bit  1  NAPOT 0x2000_0630  16 B L=1 XWR=001  exposed 112
addr bit  2  NAPOT 0x2000_0620  32 B L=1 XWR=001  exposed  96
addr bit  3  NAPOT 0x2000_0600  64 B L=1 XWR=001  exposed  64
addr bit  4  NAPOT 0x2000_0600 256 B L=1 XWR=001  exposed   0
addr bit  5  NAPOT 0x2000_0680 128 B L=1 XWR=001  exposed 128
addr bit 27  NAPOT 0x0000_0600 128 B L=1 XWR=001  exposed 128
cfg bit  0   NAPOT 0x2000_0600 128 B L=1 XWR=000  exposed   0
cfg bit  1   NAPOT 0x2000_0600 128 B L=1 XWR=011  exposed 128
cfg bit  2   NAPOT 0x2000_0600 128 B L=1 XWR=101  exposed   0
cfg bit  3   NA4   0x2000_063c   4 B L=1 XWR=001  exposed 124
cfg bit  4   TOR   below 0x2000_063c L=1 XWR=001  exposed  68
cfg bit  5   NAPOT 0x2000_0600 128 B L=1 XWR=001  exposed   0
cfg bit  6   NAPOT 0x2000_0600 128 B L=1 XWR=001  exposed   0
cfg bit  7   NAPOT 0x2000_0600 128 B L=0 XWR=001  exposed 128
pmpaddr0: narrower 4, wider 1, moved 27
pmpcfg0: L cleared 1, new mode 2, more rights 2, fewer rights 1, no effect 2
flips that expose bytes: pmpaddr0 31 of 32, pmpcfg0 4 of 8
whole register, bytes exposed: cfg reset 128, cfg set 128, addr reset 128, addr set 0
```

<details><summary>Full program</summary>

```python title="pmp_flip.py"
# Every single-bit flip of one locked, read-only NAPOT entry (the setting of the
# 2026 glitch study: 128 bytes at 0x2000_0600), decoded with the RISC-V PMP rules.
# The question for each flip: which of the 128 protected bytes can an M-mode
# store now write? Only entry 0 is set; no other entry matches these bytes.
CFG, ADDR = 0x99, 0x0800_018F            # L=1, A=NAPOT, R=1, W=0, X=0
BASE, SIZE = ADDR >> 4 << 6, 128         # 0x2000_0600, 2^(4+3) bytes
TARGETS = [BASE, BASE + 0x40, BASE + 0x7C]
OFF, TOR, NA4, NAPOT = range(4)


def region(cfg, addr):
    """The bytes [lo, hi) that the entry matches."""
    a = cfg >> 3 & 3
    if a == OFF:
        return 0, 0
    if a == TOR:                         # entry 0: from address 0 up to pmpaddr0
        return 0, addr << 2
    if a == NA4:
        return addr << 2, (addr << 2) + 4
    y = (~addr & (addr + 1)).bit_length() - 1        # number of trailing ones
    lo = (addr >> (y + 1) << (y + 1)) << 2
    return lo, lo + (1 << (y + 3))


def writable(cfg, addr, x):
    """No match: M-mode may write. Match: only if L is clear or W is set."""
    lo, hi = region(cfg, addr)
    return not lo <= x < hi or not cfg & 0x80 or bool(cfg & 2)


def exposed(cfg, addr):
    return sum(writable(cfg, addr, x) for x in range(BASE, BASE + SIZE))


def classify(cfg, addr):
    if cfg != CFG:
        if (cfg ^ CFG) & 0x80:
            return "L cleared"
        if (cfg ^ CFG) & 0x18:
            return "new mode"
        return "more rights" if cfg & 7 & ~CFG else "fewer rights"
    (lo, hi), (glo, ghi) = region(cfg, addr), region(CFG, ADDR)
    if glo <= lo and hi <= ghi:
        return "narrower"
    return "wider" if lo <= glo and ghi <= hi else "moved"


def h(v):
    return f"0x{v >> 16:04x}_{v & 0xFFFF:04x}"


def show(cfg, addr):
    lo, hi = region(cfg, addr)
    mode = ["OFF", "TOR", "NA4", "NAPOT"][cfg >> 3 & 3]
    where = f"below {h(hi)}" if mode == "TOR" else f"{h(lo)} {hi - lo:3} B"
    return f"{mode:<5} {where:<17} L={cfg >> 7} XWR={cfg & 7:03b}"


ORDER = ["narrower", "wider", "moved", "L cleared", "new mode", "more rights",
         "fewer rights", "no effect"]
print(f"golden       {show(CFG, ADDR)}  exposed {exposed(CFG, ADDR):3}")
cases = [("pmpaddr0", b, CFG, ADDR ^ 1 << b) for b in range(32)]
cases += [("pmpcfg0", b, (CFG ^ 1 << b) & 0x9F, ADDR) for b in range(8)]  # bits 6:5 read 0
counts = {"pmpaddr0": {}, "pmpcfg0": {}}
for reg, b, cfg, addr in cases:
    n = exposed(cfg, addr)
    kind = "no effect" if (cfg, addr) == (CFG, ADDR) else classify(cfg, addr)
    tally = counts[reg]
    tally[kind] = tally.get(kind, 0) + 1
    tally["open"] = tally.get("open", 0) + (n > 0)
    if reg == "pmpcfg0" or b <= 5 or b == 27:
        name = ("addr" if reg == "pmpaddr0" else "cfg") + f" bit {b:2}"
        print(f"{name:<12} {show(cfg, addr)}  exposed {n:3}")
for reg, tally in counts.items():
    print(f"{reg}: " + ", ".join(f"{k} {tally[k]}" for k in ORDER if k in tally))
print(f"flips that expose bytes: pmpaddr0 {counts['pmpaddr0']['open']} of 32, "
      f"pmpcfg0 {counts['pmpcfg0']['open']} of 8")
whole = {"cfg reset": (0, ADDR), "cfg set": (0xFF & 0x9F, ADDR), "addr reset": (CFG, 0),
         "addr set": (CFG, 0xFFFFFFFF)}
print("whole register, bytes exposed:", ", ".join(f"{k} {exposed(*v)}" for k, v in whole.items()))
```

</details>

Of the 32 address flips, 31 expose bytes. Bits 0 to 3 shrink the region within itself, bit 4 is the only flip that keeps all 128 bytes protected, and bits 5 to 31 move the window away, by $2^{b+2}$ bytes for bit $b$. On RV32 an address register holds bits 33 to 2 of a 34-bit physical address, so flips of bits 30 and 31 move the window above 4 GiB.

The configuration byte splits evenly: 4 of its 8 flips expose bytes. Setting W makes the whole region writable. Clearing L leaves the region in place but stops binding machine mode, which also lets software rewrite the entry. The two A bits change the matching mode: NA4 keeps only the 4 bytes at `0x2000_063C`, and TOR turns the entry into a locked read-only range from address 0 up to `0x2000_063C`, which exposes the top 68 bytes and makes everything below read-only for machine mode, so the firmware probably crashes soon after. Setting X grants execution, which does not open the region to stores but is itself a privilege escalation, and clearing R takes a right away.

Whole-register effects are worse. A reset of `pmpcfg0` turns the entry off, and a set writes all ones, which grants every right; both expose all 128 bytes. A reset of `pmpaddr0` moves the region to address 0. A skipped configuration write at boot leaves the reset value, whose A field the specification sets to OFF, so it exposes everything as well. Only setting `pmpaddr0` to all ones keeps the bytes protected, and it does so by making all of memory read-only for machine mode, which stops the system instead.

![Horizontal bars from the run. pmpaddr0, 32 flips: narrower 4, wider 1, moved 27; the narrower and moved flips expose bytes and the wider flip does not, 31 in all. pmpcfg0, 8 flips: L cleared 1, new mode 2, more rights 2, fewer rights 1, no effect 2; the L flip, both new-mode flips and one of the two more-rights flips (W) expose bytes, 4 in all. Dark bars expose protected bytes to machine-mode stores, light bars do not.](figures/flip-counts.svg)

*Figure 4. Single-bit flips of the entry by effect. Dark bars expose protected bytes to machine-mode stores.*

These counts say which outcomes are possible. They say nothing about how likely each one is. The glitch studies found that some bits flip far more often than others, bit 0 of the address on CVA6 above all, and a [fault campaign on a PMP unit in RTL simulation](/lab-fault-campaign-on-the-pmp-checker#exhaustive) measures rates on real logic.

<Quiz id="q5" />

## Capabilities under faults {#cheri}

A [CHERI capability](/cheri-capabilities#fields) carries its bounds and permissions with the pointer, and a hidden tag bit marks it valid. On 64-bit RISC-V a capability is 128 bits plus the tag. The CHERI architecture documents exclude physical attacks from their threat model. Two studies from 2026 asked what one fault does anyway, and both worked in emulators, where the experimenter places every fault at exactly the right bit and moment.

**Schreyer** (a master's thesis at KTH, published on arXiv) added three primitives to a CHERI-enabled QEMU running CheriBSD: a tag flip, a bounds flip in the compressed bounds field, and a check skip, where a capability store executes but its bounds check does not. She reports the following attacks, each against a small vulnerable program of her own.

- **A forged pointer** needs one tag flip, which turns integer data into a valid capability.
- **A buffer overflow** needs one bounds flip that enlarges the buffer's capability.
- **Control-flow hijacking** needs two faults when the overwrite clears the tag of the return capability and a second flip restores it, or one when a capability-aware copy keeps the tag.
- **A use-after-free** needs one flip in the revocation bitmap, the table that marks freed memory, so that the sweep leaves a stale capability valid.

A check skip helps only for one store, so an overflow built from skips needs one skip per store beyond the buffer's end, plus one for the capability store that replaces the return address. With $d$ the distance in bytes from the buffer to the return address, $b$ the buffer size and $g$ the store size, the count is

$$F = \frac{d - b}{g} + 1.$$

With $d = 96$ and $b = 16$, doubleword stores ($g = 8$) need $80/8 + 1 = 11$ faults and byte stores need $80 + 1 = 81$. Only when the return address sits right after the buffer does the count fall to one.

**Thoma, Malenko, Yan and Shaw** (an IACR ePrint report from Codasip) assumed an attacker who flips exactly one bit of a capability, in a register, the pipeline or memory, or skips one instruction, by a glitch, a laser or [Rowhammer](/rowhammer-consequences). They also assumed the tag is not cleared when a fault changes a capability, because the hardware does not notice a change no instruction made. Their analysis explains which address bits matter. As [compressed bounds](/cheri-compressed-bounds#decoding) showed, the bounds are stored relative to the upper bits of the address. A flip in address bits 0 to $e + 12$, where $e$ is the bounds exponent, moves the pointer inside its representable range, so the next check still catches an out-of-bounds use. A flip above bit $e + 13$, and sometimes at it, changes the upper bits from which both bounds are rebuilt, so pointer and bounds move together by $2^{14+i}$ bytes for a flip at bit $14 + i$ when $e = 0$. The window keeps its length, and every check passes on the wrong memory.

**Worked case.** A 32 KiB buffer holds a secret at offset $2^{14} = 16\,384$, and the program derives a 64-byte capability for the buffer's first bytes ($e = 0$). Flipping address bit 14 of that capability moves its window by 16,384 bytes, exactly onto the secret, and the load passes its bounds check. The authors' fuzzer reported 7 successful runs of this program, 6 of them flips of bit 14.

![A 32 KiB buffer drawn as a bar from offset 0 to 32,768. A small 64-byte capability window, drawn larger than to scale, sits at offset 0. A secret sits at offset 16,384. An arrow labelled flip address bit 14 moves the window by 16,384 bytes onto the secret. Notes: pointer and both bounds move together and the length stays 64 bytes, so the bounds check passes; flips in address bits 0 to 12 move only the pointer, inside its representable range, and the next check catches them.](figures/cheri-shift.svg)

*Figure 5. One flipped address bit relocates a CHERI capability with its bounds (exponent 0).*

In a fuzzed overflow program, 65 of 51,128 single-fault runs got past the bounds check. One was a skip of `YBNDSWI ca0, ca0, 8`, the instruction that narrows a stack capability to an 8-byte buffer: because the compiler used the same register as source and destination, the skip left `ca0` with the bounds of the whole stack. The other successes flipped top-bound bits 82 to 86. A natural hardware check, decompressing and recompressing the bounds to see whether they are a valid encoding, caught almost none of the flips, because decoding rebuilds the bounds from the stored bits alone and re-encoding gives the same bits back. It flagged only some faults in the exponent bits, and flips of the bit that selects the exponent format about 20% of the time.

A corrupted capability also needs a program that uses it. A correct program never reaches for the extra memory a widened capability allows, so bounds faults pay off only together with a bug, such as the overflow above, or a loop that runs to the capability's length. A relocation is the exception, because the program's ordinary access then lands on the wrong memory.

Both studies count faults for an ideal attacker, so their counts are lower bounds on the real cost. Neither treats the 32-bit CHERIoT format, and CHERI still raises the bar: every attack needs a precise fault, which a purely remote attacker rarely has.

<Quiz id="q6" />

## Defences and what each one misses {#defences}

No single defence covers every fault, and each has to be judged against four kinds of fault: a skipped write, a value corrupted before it is stored, a stored value flipped later, and a skipped check.

**Read back and compare.** After writing the configuration, the monitor reads the registers back and compares them with a reference held in its own memory, retrying or halting on a mismatch. This catches skipped writes and values corrupted on the way in. The order matters for locked entries: write without L, check, then set L and check again, because once L is set even the monitor cannot repair a wrong entry. The program below models each fault in software on QEMU's RV32 machine, one wrong write per case, and installs one entry per case.

```c id="readback-core"
static int install(int i, uint32_t addr, uint32_t cfg, enum fault f)
{
    int sh = 8 * i, n;
    for (n = 1; n <= 3; n++) {                  /* write without L, check */
        if (!(f == SKIP_ADDR && n == 1))
            write_addr(i, f == FLIP_BIT0 && n == 1 ? addr ^ 1 : addr);
        clear_cfg(0xFFu << sh);
        set_cfg((cfg & 0x7F) << sh);
        if (match("write ", n, i, addr, cfg & 0x7F))
            break;
    }
    if (n > 3)
        return -1;                              /* never lock a wrong entry */
    for (n = 1; n <= 3; n++) {                  /* set L, check again */
        if (!(f == SKIP_LOCK && n == 1))
            set_cfg(0x80u << sh);
        if (match("lock ", n, i, addr, cfg))
            return 0;
    }
    return -1;
}
```

```text id="readback-out"
entry 0, no fault
  write 1: pmpaddr0 0x0800_018f, cfg 0x19: match
  lock 1: pmpaddr0 0x0800_018f, cfg 0x99: match
entry 1, address write skipped
  write 1: pmpaddr1 0x0000_0000, cfg 0x19: mismatch
  write 2: pmpaddr1 0x0800_018f, cfg 0x19: match
  lock 1: pmpaddr1 0x0800_018f, cfg 0x99: match
entry 2, bit 0 of the address flipped
  write 1: pmpaddr2 0x0800_018e, cfg 0x19: mismatch
  write 2: pmpaddr2 0x0800_018f, cfg 0x19: match
  lock 1: pmpaddr2 0x0800_018f, cfg 0x99: match
entry 3, lock write skipped
  write 1: pmpaddr3 0x0800_018f, cfg 0x19: match
  lock 1: pmpaddr3 0x0800_018f, cfg 0x19: mismatch
  lock 2: pmpaddr3 0x0800_018f, cfg 0x99: match
rewrite of locked pmpaddr0 with 0 reads back 0x0800_018f
```

<details><summary>Full program</summary>

```c title="readback.c"
/* Install a locked PMP entry with read-back checks: write the address and the
   configuration without L, read both back and compare with the reference,
   retry on a mismatch, then set L and check again. Each case uses its own
   entry (0 to 3) and models one fault in software: a write that goes wrong
   once, as a glitch on that instruction would make it. RV32, M-mode, QEMU. */
#include <stdint.h>

#define UART ((volatile char *)0x10000000)
enum fault { NONE, SKIP_ADDR, FLIP_BIT0, SKIP_LOCK };

static void put(const char *s) { while (*s) *UART = *s++; }

static void puthex(uint32_t v, int digits)
{
    put("0x");
    for (int i = digits - 1; i >= 0; i--) {
        *UART = "0123456789abcdef"[v >> (4 * i) & 15];
        if (i == 4)
            *UART = '_';
    }
}

#define CSR_ADDR(op, n, v) __asm__ volatile(op " pmpaddr" #n ", %0" : : "r"(v))
static void write_addr(int i, uint32_t v)
{
    switch (i) {
    case 0: CSR_ADDR("csrw", 0, v); break;
    case 1: CSR_ADDR("csrw", 1, v); break;
    case 2: CSR_ADDR("csrw", 2, v); break;
    default: CSR_ADDR("csrw", 3, v); break;
    }
}

static uint32_t read_addr(int i)
{
    uint32_t v;
    switch (i) {
    case 0: __asm__ volatile("csrr %0, pmpaddr0" : "=r"(v)); break;
    case 1: __asm__ volatile("csrr %0, pmpaddr1" : "=r"(v)); break;
    case 2: __asm__ volatile("csrr %0, pmpaddr2" : "=r"(v)); break;
    default: __asm__ volatile("csrr %0, pmpaddr3" : "=r"(v)); break;
    }
    return v;
}

static uint32_t read_cfg(int i)
{
    uint32_t v;
    __asm__ volatile("csrr %0, pmpcfg0" : "=r"(v));
    return v >> (8 * i) & 0xFF;
}

static void set_cfg(uint32_t bits) { __asm__ volatile("csrs pmpcfg0, %0" : : "r"(bits)); }
static void clear_cfg(uint32_t bits) { __asm__ volatile("csrc pmpcfg0, %0" : : "r"(bits)); }

static int match(const char *step, int n, int i, uint32_t a, uint32_t c)
{
    put("  ");
    put(step);
    *UART = (char)('0' + n);
    put(": pmpaddr");
    *UART = (char)('0' + i);
    *UART = ' ';
    puthex(read_addr(i), 8);
    put(", cfg ");
    puthex(read_cfg(i), 2);
    int ok = read_addr(i) == a && read_cfg(i) == c;
    put(ok ? ": match\n" : ": mismatch\n");
    return ok;
}

static int install(int i, uint32_t addr, uint32_t cfg, enum fault f)
{
    int sh = 8 * i, n;
    for (n = 1; n <= 3; n++) {                  /* write without L, check */
        if (!(f == SKIP_ADDR && n == 1))
            write_addr(i, f == FLIP_BIT0 && n == 1 ? addr ^ 1 : addr);
        clear_cfg(0xFFu << sh);
        set_cfg((cfg & 0x7F) << sh);
        if (match("write ", n, i, addr, cfg & 0x7F))
            break;
    }
    if (n > 3)
        return -1;                              /* never lock a wrong entry */
    for (n = 1; n <= 3; n++) {                  /* set L, check again */
        if (!(f == SKIP_LOCK && n == 1))
            set_cfg(0x80u << sh);
        if (match("lock ", n, i, addr, cfg))
            return 0;
    }
    return -1;
}

int main(void)
{
    static const char *name[] = { "no fault", "address write skipped",
                                  "bit 0 of the address flipped", "lock write skipped" };
    const uint32_t addr = 0x800018F, cfg = 0x99;    /* 128 bytes at 0x2000_0600 */
    int bad = 0;
    for (int i = 0; i < 4; i++) {
        put("entry ");
        *UART = (char)('0' + i);
        put(", ");
        put(name[i]);
        put("\n");
        bad |= install(i, addr, cfg, (enum fault)i);
    }
    write_addr(0, 0);                           /* entry 0 is locked now */
    put("rewrite of locked pmpaddr0 with 0 reads back ");
    puthex(read_addr(0), 8);
    put("\n");
    return bad;
}
```

```asm title="start.S"
# Reset: set up a stack, run main(), power QEMU off with main's return value.
        .section .text.init
        .globl _start
_start:
        la   sp, _stack_top
        call main
        beqz a0, pass
        j    fail

        .include "exit.S"
```

</details>

Each fault is caught at the read-back and repaired by the second write, and the final line shows why the check must come before the lock. A read-back check has two weaknesses. It sees only the moment of the check, so a value flipped an hour later passes unnoticed unless the check is repeated, for example before every switch into a protected domain. And the check is itself code: one skipped branch accepts a bad entry, so the comparison needs the [duplication](/fault-countermeasures-in-software#duplication) and [hardened encodings](/fault-countermeasures-in-software#hardened-booleans) of software countermeasures.

**Redundant storage in hardware.** Ibex can keep a complemented shadow copy of its PMP registers, as it can for `mstatus`, `mtvec` and its control register, and raise a major alert when the copies disagree. The CSR primitive does it in a few lines.

```systemverilog id="ibex-shadow"
  if (ShadowCopy) begin : gen_shadow
    logic [Width-1:0] shadow_q;

    always_ff @(posedge clk_i or negedge rst_ni) begin
      if (!rst_ni) begin
        shadow_q <= ~ResetValue;
      end else if (wr_en_i) begin
        shadow_q <= ~wr_data_i;
      end
    end

    assign rd_error_o = rdata_q != ~shadow_q;

  end else begin : gen_no_shadow
    assign rd_error_o = 1'b0;
  end
```

Full module: [`ibex_csr.sv`](https://github.com/lowRISC/ibex/blob/85b41d552f14f17c3ef7e45d49f92fa216289785/rtl/ibex_csr.sv#L38-L53).

Both copies are written from the same `wr_data_i` under the same `wr_en_i`. A flip in either stored copy breaks the relation and raises the alert, so the shadow catches exactly the late flips that a read-back misses. It cannot catch a skipped write, where neither copy changes, or a value corrupted in the decode stage, which arrives as consistent wrong data, the very source the 2024 Hamming filters pointed to. Parity and error-correcting codes on the registers have the same blind spot, and [hardware countermeasures](/fault-countermeasures-in-hardware#shadow) compare their costs. The 2026 PMP study concluded that hardware redundancy and software verification are needed together, and the [snapshot engine](/pmp-in-practice-reconfiguration-and-limits#snapshot-engine) is one design that combines them.

**Lock and check.** The L bit belongs in the defence only together with a check. It stops later software writes, so even machine-mode code that is compromised later cannot reopen the entry, but it resists no fault, and a fault that sets L freezes a wrong configuration until reset.

**Tie the configuration to control flow, and blur the timing.** Jump-address masking catches skipped and corrupted writes because it hashes the registers as they are, at the cost measured above. [Random delays](/faults-against-secure-boot#random-delays) and Ibex's dummy instruction insertion make the target instruction harder to hit, which lowers the success rate of each attempt without making success impossible.

**Protect capability metadata.** Schreyer proposes error-correcting codes on tag memory and the revocation bitmap, an authentication code over the capability fields checked on use, and a separate bounds assertion before sensitive stores, which a single check skip cannot remove together with the store's own check. Thoma and colleagues propose a parity or CRC over the capability with the tag cleared on a mismatch, and compilers that avoid capability instructions overwriting their own source register, keep secrets away from the offsets a relocation reaches, and double-check bounds reductions. None of these has yet been evaluated under fault injection.

![A table with five rows of defences and four columns of faults. Columns: skipped write, value corrupted on the way, stored value flipped later, check code skipped. Read-back check: catches, catches, only if repeated, only if doubled. Shadow copy, parity or ECC: misses, misses, catches, and the last column does not apply. Jump-address masking: catches, catches, only before the hash, fails safe. Random delays: fewer hits on the two kinds of write fault and on the check, and misses a later flip. Lock bit L: misses all four.](figures/defences.svg)

*Figure 6. Which defence catches which fault. Only a combination covers all four columns.*

<Quiz id="q7" />

## The attackers behind the numbers {#assumptions}

The published numbers come from very different attackers, and a comparison has to state them.

| Study | Access and trigger | Faults per run | Reported success |
|---|---|---|---|
| Nashimoto 2022 | target plus profiling twin; timing from EM templates | one skip | 33% to 42% per attempt (Keystone) |
| Quénéhervé 2024, 2026 | clock line; trigger placed before the write | one glitch | 0.005% to 0.28% of a full sweep |
| Schreyer 2026 | exact bit and moment, emulated | one or two, or one per store | lower bounds |
| Thoma 2026 | exact bit and moment, simulated | exactly one | 65 of 51,128 fuzzed runs |

A sweep rate and a tuned attack's rate measure [different things](/fault-campaign-statistics#binomial). The glitch studies tried every point of a parameter grid with an ideal trigger, so their rates describe how much of the grid corrupts the configuration. A tuned attack spends its effort finding one good point and then repeats it. Emulated faults show which bits matter and model a perfectly precise attacker, so their fault counts are lower bounds. The [next chapter](/faults-against-secure-boot) applies the same reading to boot code, where one corrupted length or skipped check decides whether a signed image is enforced.

## Exercise: a TOR pair and a skipped write {#exercise}

A real-time kernel confines each task to its stack with a TOR pair: entry 1 is OFF and only supplies the bottom in `pmpaddr1`, and entry 2 holds the top in `pmpaddr2` and grants R and W. Task A ran with `pmpaddr1` = `0x0800_0300` and `pmpaddr2` = `0x0800_0400`. The switch to task B writes `pmpaddr1` = `0x0800_0200` and then `pmpaddr2` = `0x0800_0300`. Which bytes does entry 2 cover for B, and what happens if the switch skips the first write, or the second?

> [!SOLUTION] Show solution
>
> 1. A TOR entry matches the byte addresses from four times the bottom register up to, but not including, four times the top register. For B, entry 2 covers `0x2000_0800` up to `0x2000_0BFF`: `0x100` words of 4 bytes, 1,024 bytes.
> 2. If the write of `pmpaddr2` is skipped, the top stays at A's value, so entry 2 covers `0x2000_0800` up to `0x2000_0FFF`. B keeps its own 1,024 bytes and gains A's stack above them, a widening.
> 3. If the write of `pmpaddr1` is skipped, the bottom stays at `0x0800_0300`, equal to the new top. A TOR entry whose bottom is not below its top matches nothing, so B has no stack at all and faults on its first access, which fails safe.
> 4. Which skip helps the attacker depends on the order of the writes and the layout of the stacks, as Nashimoto and colleagues observed. A read-back of both address registers after the switch catches either skip.

## Sources {#sources}

- Nashimoto, Suzuki, Ueno and Homma, "Bypassing Isolated Execution on RISC-V using Side-Channel-Assisted Fault-Injection and Its Countermeasure", IACR TCHES 2022.
- Quénéhervé, Pensec, Tanguy, Dafali and Lapôtre, "Exploring Fault Injection Attacks on CVA6 PMP Configuration Flow", Euromicro DSD 2024.
- Quénéhervé, Tanguy, Dafali and Lapôtre, "Investigating Fault-Induced Misconfiguration of RISC-V PMP and Its Consequences for Isolated Software Execution Environments", 2026 conference paper.
- Schreyer, "CHERI under Fault Injection: An Emulation-Based Security Evaluation of Capability Hardware Enhanced RISC Instructions", master's thesis, KTH, 2026.
- Thoma, Malenko, Yan and Shaw, "Rotten CHERIs: A Comprehensive Study of Faults in CHERI RISC-V", IACR ePrint, 2026.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, the section on physical memory protection.
- The Ibex documentation, Security Features page.
