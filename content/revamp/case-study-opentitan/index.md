---
title: "Case Study: OpenTitan, an Open Silicon Root of Trust from Boot ROM to Alerts"
slug: "case-study-opentitan"
date: "2026-12-23"
updated: "2026-12-23"
description: "OpenTitan is an open-source silicon root of trust built around a hardened Ibex core. This chapter follows the Earl Grey chip from the life-cycle fuses and the boot ROM through the key manager to the alert handler, and reads the countermeasure names that label every defence in its RTL."
tags: [hardware-security, opentitan, root-of-trust, ibex, secure-boot, key-manager, alert-handler, life-cycle, otp, risc-v, countermeasures]
series: "Hardware Security"
series_order: 56
teaches: [hws-opentitan-architecture, hws-alert-handler-and-escalation, hws-countermeasure-naming-in-rtl]
mentions: [hws-key-ladder, hws-device-life-cycle-states, hws-ibex-security-features, hws-verified-boot]
prerequisites: [debug-ports-as-attack-surface]
merged_from: []
---

This part took a root of trust apart one mechanism at a time: a chain of signature checks, a key ladder that grows with each boot stage, a life cycle that closes the debug port, a TEE that keeps secrets from the operating system. OpenTitan puts all of them on one small chip and publishes the design, verification suite and firmware, so a reader can study it down to the last flip-flop. Google described its Titan chip in 2017 as a microcontroller between a server's boot flash and its main processor that holds the machine in reset until it has verified every byte of firmware. In November 2019 Google, lowRISC, ETH Zurich, G+D Mobile Security, Nuvoton and Western Digital announced OpenTitan as an open design of the same kind, managed by lowRISC; the first chip, Earl Grey, has since been manufactured.

This chapter asks how the blocks share the work, what happens from reset to the first owner instruction, how the chip reacts when something goes wrong, and how its designers labelled every defence so that each could be checked, with numbers and names from the documentation and RTL of the first Earl Grey production release.

**Prerequisites:** [secure boot](/secure-boot-and-chains-of-trust) for chains of trust and anti-rollback, [keys in hardware](/keys-in-hardware) for OTP and key ladders, and [debug ports](/debug-ports-as-attack-surface#life-cycle) for life-cycle states.

## Earl Grey at a glance {#earl-grey}

Earl Grey runs its core and bus from a 100 MHz main clock and its peripherals from a 96 MHz I/O clock and its divided copies (48 and 24 MHz), with a 48 MHz USB clock and a 200 kHz always-on clock for the power, reset and timer blocks; one bus connects about thirty blocks. Four groups matter for security.

- **The core.** One Ibex, the lowRISC RV32IMCB core, in its hardened configuration (next section), with a scrambled, ECC-protected 4 KiB two-way instruction cache and 16 PMP regions with the Smepmp extension.
- **Memories.** 32 KiB of mask ROM, 128 KiB of main SRAM, two banks of 512 KiB embedded flash, and 2 KiB of one-time programmable (OTP) memory. Every memory sits behind a controller that scrambles its contents and checks integrity bits; the ROM controller also hashes the ROM at reset.
- **Cryptography.** AES (128, 192 and 256-bit keys), HMAC/SHA-256, KMAC/SHA-3, OTBN (a coprocessor for RSA and elliptic curves with a 256-bit data path and 32 wide registers), and an entropy chain of an analog noise source, a NIST-style deterministic generator (CSRNG) and distribution networks (EDN) that feed random bits to every block that needs them.
- **Security management.** The OTP controller, the life cycle controller, the key manager, the alert handler, the sensor control block that forwards analog sensor alarms, and the power, reset and clock managers.

![Block diagram of Earl Grey. In the centre the TL-UL bus. Above it the Ibex core with lockstep shadow, instruction cache and ePMP. Left: ROM, SRAM, flash and OTP, each with a controller. Right: AES, HMAC, KMAC, OTBN and the entropy chain. Below: life cycle controller, key manager, alert handler, sensor control and the power, reset and clock managers. Dashed outlines mark the blocks the Silicon Creator provisions: ROM, OTP and the key manager; flash, which the Silicon Owner writes, has a solid outline.](figures/earl-grey-blocks.svg)

*Figure 1. Earl Grey's blocks grouped by role. Dashed outlines mark what the Silicon Creator provisions; the owner's code lives in flash.*

The bus is TileLink Uncached Lightweight (TL-UL), the simplest [TileLink](/soc-anatomy-for-security#tilelink) level. Every transaction carries integrity bits computed at the initiator and checked at the target, so a fault or probe that flips a bit on the way raises an alert instead of silently changing a store.

Two parties appear in every document. The **Silicon Creator** manufactures the chip, writes the ROM, programs the creator partitions of OTP and holds the keys that sign the first flash stage. The **Silicon Owner** buys the chip, holds the keys that sign its own firmware, and may be replaced through an ownership transfer. The hardware enforces the split: creator secrets are readable only by hardware, and every owner key depends on creator inputs as well as owner ones.

## The hardened Ibex {#ibex}

Earl Grey instantiates Ibex with its security switch on and most options set: three pipeline stages (the writeback stage is enabled), a separate branch-target adder, a single-cycle multiplier, the full bit-manipulation set, 16 PMP regions at 4-byte granularity, an instruction cache with ECC and scrambling, debug triggers, and `SecureIbex` set.

The [open cores chapter](/open-riscv-cores-for-security-research#ibex-security) describes these features; here is their role in the chip.

- **Dual-core lockstep.** A second copy of the core runs a few cycles behind on delayed inputs and compares outputs; a mismatch raises the core's major internal alert.
- **Register file and bus integrity.** The register file carries check bits held in the shadow core; incoming bus words carry integrity bits. Both detect every fault of up to three flipped bits.
- **Hardened program counter.** The fetch stage checks that each PC equals the previous one plus its increment, except after branches.
- **Dummy instructions and data-independent timing.** Software sets bits of the `cpuctrl` register to insert instructions that do nothing at random intervals, and to make branches, multiplies and divides take the same time whatever the operands.

Ibex has three alert outputs: major internal, major bus and minor. In Earl Grey all three go to the alert handler, where software decides what each class of event deserves.

The PMP is the enhanced form, ePMP, with the `mseccfg` register, which lets machine mode lock itself out of regions and forbid execution from anything not explicitly listed. [Smepmp](/smepmp-machine-mode-lockdown#mseccfg) explains the rules; the secure-boot section shows how the ROM uses them.

## Life cycle, OTP and the first check at reset {#life-cycle-otp-rom}

Three blocks decide what the chip may do before any instruction runs.

**The life cycle controller** reads the chip's state from OTP and broadcasts enable signals: `lc_cpu_en` (may the core fetch at all), `lc_hw_debug_en` (is the debug module live), `lc_dft_en` (are test structures reachable), `lc_keymgr_en` (may the key manager leave its reset state), `lc_escalate_en` (has the chip been told to destroy its secrets). The [debug chapter](/debug-ports-as-attack-surface#life-cycle) teaches the 21 states from `RAW` to `SCRAP`, their monotonic encoding in 20 OTP halfwords, the 128-bit tokens compared after a cSHAKE hash, and the 24-halfword counter that is written before each transition attempt, so the chip allows 24 attempts in its life, successful or not; its Table 1 gives the enables of every state. The core is held off in `RAW`, the locked test states, `SCRAP` and any invalid encoding; the key manager is enabled only in `DEV`, `PROD`, `PROD_END` and `RMA`.

**The OTP controller** owns the 2 KiB of fuses as 1024 halfwords, divided into partitions. The creator and owner software-configuration partitions hold calibration data and ROM behaviour switches. Two hardware-configuration partitions hold the device identifier and feature switches. Three secret partitions are scrambled with PRESENT under a key baked into the netlist: `SECRET0` holds the test tokens, `SECRET1` the SRAM and flash scrambling seeds, and `SECRET2` the RMA token and the two shares of the creator root key. A partition ends with a 64-bit digest; once that is written the hardware refuses further writes to the partition. Only the life cycle controller writes the life cycle partition; software cannot touch it. Background timers re-read partitions at pseudo-random intervals and compare them with the buffered copies, so a fuse that drifts or a glitch on the read path shows up as a fatal alert long after boot. [Keys in hardware](/keys-in-hardware#otp) covers partition reads and buffering.

**The ROM controller** does the first measurement. Straight out of reset it streams the whole ROM except its top eight words through KMAC, compares the resulting cSHAKE256 digest with the expected value stored in those eight words, and reports to the power manager. In `DEV`, `PROD` and `PROD_END` the power manager releases the core only when the digest matched; in the test states and `RMA`, where debug and test structures are open anyway, a failed check is recorded but the core still starts, so the ROM can be tested before its digest is final. The digest also goes to the key manager as an input of the first key, so a chip with a modified ROM computes different keys and cannot impersonate a good one even where it is allowed to run. ROM contents are stored scrambled in address and data, so a physical read of the array yields neither the code nor its layout.

Only then does Ibex fetch its first instruction, from ROM, with the PMP set by hardware so that only ROM executes.

<Quiz id="q1" />

## Secure boot: ROM, ROM_EXT and the owner's stages {#secure-boot}

Earl Grey boots in stages, each verifying the next, as the [secure-boot chapter](/secure-boot-and-chains-of-trust#opentitan) describes.

![Boot and key flow. Left column, top to bottom: reset, where the ROM controller hashes the ROM; ROM, with the ePMP allowing only ROM to execute; ROM_EXT in flash, creator-signed, with the ROM_EXT region made executable; BL0 in flash, owner-signed, with creator regions made read-only; the owner firmware. Right column, the key manager states in order: Reset, Initialized (root key from OTP), CreatorRootKey (ROM digest, life cycle state, device id, binding), OwnerIntermediateKey (creator seed, ROM_EXT measurement as binding), OwnerRootKey (owner seed, BL0 measurement as binding), Disabled. Dashed arrows run from the reset box to CreatorRootKey carrying the ROM digest, and from ROM_EXT to CreatorRootKey, OwnerIntermediateKey and OwnerRootKey for its three advances, the last carrying the BL0 measurement it verified. A side note at OwnerRootKey lists the sideload targets AES, KMAC and OTBN.](figures/boot-key-flow.svg)

*Figure 2. Each boot stage verifies the next and widens the executable region once; ROM_EXT then advances the key manager state by state, binding each key to the measurement of the stage verified before it.*

**ROM.** The mask ROM is written by the Silicon Creator and can never change. It reads the boot policy, picks the newer of two `ROM_EXT` slots in flash by security version, then by version number, and verifies the slot's manifest. The manifest names the code range, the entry point, the signature and hash schemes, a key derivation constant, a header version and a rollback generation marker. The signature covers a SHA-256 digest of the image plus selected usage constraints (device identifier, life cycle state, manufacturing state), so an image can be bound to one chip or one state. The signing key is chosen from an OTP partition holding four ECDSA P-256 keys and four SPHINCS+ keys (ML-DSA in the current documentation); a companion partition records each slot as blank, provisioned or revoked, and ROM accepts only provisioned keys. Each key has a role. A prod key verifies in every state; a dev key verifies in `DEV` and in the test states and `RMA`; a test key verifies only in the test states and `RMA`. In `PROD` and `PROD_END` only prod keys are accepted, so a key whose role does not fit the chip's state fails the boot even if the signature is valid, which stops a test or development image from running on a production part. If the first slot fails, ROM tries the other; if both fail, the chip shuts down. Before jumping, ROM makes the `ROM_EXT` region executable through the ePMP and nothing else.

**ROM_EXT.** This stage belongs to the Silicon Creator too, but it lives in flash and can be updated under a creator signature. It carries the boot services that ROM is too small for: ownership transfer, the minimum security version for the owner stage, and the credentials used for attestation. It verifies the owner's first stage, BL0, against the owner's code-signing keys, makes the creator's regions non-writable and BL0's region executable, and jumps.

**BL0 and the kernel.** From here the Silicon Owner is in charge; the hardware still refuses to run anything outside the regions the earlier stages opened, and the key manager has already moved past the states that hold creator secrets.

The [ePMP](/smepmp-machine-mode-lockdown#opentitan) ties the stages together: flash and peripheral registers start readable and writable but never executable, and each stage opens exactly the next region before jumping, so a fault that skips a signature check still lands in a region the PMP will not execute. [Faults against secure boot](/faults-against-secure-boot) looks at such skips and the hardening of the ROM code against them.

## The key manager walks in step with the boot {#key-manager}

The [key ladder](/keys-in-hardware#key-ladder) idea, a chain of derivations where each stage mixes in a measurement of the next, is a hardware block here. The key manager is a small [state machine](/keys-in-hardware#key-manager) wrapped around KMAC: every operation is one KMAC call with the current internal key as the KMAC key and the stage inputs as the message, producing 256 bits (384 for OTBN). Keys are held and passed as two shares, so a single probe or power trace sees a random-looking half.

The states run forward only: `Reset`, `Initialized`, `CreatorRootKey`, `OwnerIntermediateKey`, `OwnerRootKey`, `Disabled`. Leaving `Reset` needs `lc_keymgr_en` from the life cycle controller and fresh entropy; the internal key is first seeded with random bits, then loaded with the root key from OTP's `SECRET2`. The advance to `CreatorRootKey` mixes in a hardware revision secret, the ROM digest from the ROM controller, the life cycle state as a health measurement, the device identifier and a software binding value that the ROM writes from the `ROM_EXT` manifest it has just verified, before handing over; `ROM_EXT` then performs the advances out of `Reset` and into `CreatorRootKey`. The advance to `OwnerIntermediateKey` mixes in the creator seed from flash and a new binding; the advance to `OwnerRootKey` mixes in the owner seed and a binding. An advance from `OwnerRootKey` leads to `Disabled`, where the internal key is overwritten with random values. A separate `Invalid` state is entered when the life cycle controller revokes `lc_keymgr_en`, when escalation arrives or when the block detects a fault in itself; it wipes the internal key, the sideload slots and the software-visible key, and it is the only terminal state.

Three kinds of output exist at each state. An identity output is always visible to software and becomes the stage's attestation key material, as the [measured-boot chapter](/measured-boot-and-remote-attestation#dice) uses it. A software output is a key the stage may read. A hardware output is [sideloaded](/keys-in-hardware#sideload): written straight into a key slot of AES, KMAC or OTBN, never visible on the bus. Every output derivation takes a key version, and the hardware refuses a version larger than the maximum that software locked earlier, so revoked key versions cannot be re-derived by a later stage.

The binding values tie each key to the code that was verified before it. Each stage writes it into the binding registers and locks them before the next advance: the ROM binds the `ROM_EXT` manifest, `ROM_EXT` binds the `ROM_EXT` measurement for `OwnerIntermediateKey` and the BL0 measurement for `OwnerRootKey`. The owner's key therefore depends on the owner's code; a different BL0 gets a different `OwnerRootKey` and cannot decrypt what the real one sealed.

<Quiz id="q2" />

## The alert handler: from a fault to a wiped chip {#alert-handler}

Every hardened block so far ends with "raises an alert". The alert handler is where those alerts go and where the chip answers an attack in progress.

**Alert channels.** Earl Grey wires 65 alerts into the handler. Each is a differential pair, `alert_p` and `alert_n`, with an acknowledge pair back and a ping pair, so a stuck-at fault, a cut wire or a glitch that makes both wires equal is detected as a signal-integrity failure. A sender repeats the alert while its condition persists. The handler also has seven local alerts about itself: a missing ping response on an alert or escalation channel, an integrity failure on either channel, a bus integrity failure, and update or storage errors of its shadowed registers.

**Pings.** A 32-bit Galois LFSR, reseeded from the entropy network about every 500000 cycles, picks an alert line and a wait count; the wait count is ORed with 4, so pings are at least 4 cycles apart. The chosen sender must answer within `PING_TIMEOUT_CYC` cycles or a ping-fail alert is raised. A sender that was never pinged but answers anyway raises the same alert. Escalation receivers are pinged as well, one after every alert ping and in fixed order, so each of the four escalation wires is exercised about every 260000 cycles, 11 ms at the handler's 24 MHz clock, even when nothing is wrong. The wait count has 16 bits, so one ping operation waits up to 65535 cycles, about 32768 on average, and an alert line chosen at random among 65 is pinged roughly every 4.3 million cycles, some 180 ms; an attacker who cuts a sensor's alert line has on average that long before the handler notices, and the delay is random, so it has no fixed bound.

**Classes.** Software assigns every alert to one of four classes, A to D, or disables it. A class has an interrupt and an accumulation counter, 16 bits wide and saturating. The counter counts cycles in which at least one alert of the class fired, and escalation starts on the occurrence after the threshold, so a threshold of 0 escalates on the first alert and a threshold of 15 on the sixteenth. A second trigger is the interrupt timeout: once the class interrupt is raised, software must clear it within `TIMEOUT_CYC` cycles or escalation starts anyway, which covers an attack that has already stopped the interrupt handler.

**Escalation.** Each class has four phases, each with its own length in cycles, and the handler has four escalation severity outputs. By default severity $k$ is asserted during phase $k$; entering phase 0 takes one cycle and every phase lasts at least one cycle even if its count is zero. Earl Grey wires them as follows.

| Severity | Wired to | Effect |
|---|---|---|
| 0 | Ibex | a non-maskable interrupt, so software can log and react |
| 1 | life cycle controller | `lc_escalate_en` to every block: the key manager goes `Invalid`, OTBN and the crypto blocks wipe their keys, memories drop their scrambling keys |
| 2 | life cycle controller | the same mechanism on a second receiver; the controller enters a virtual `SCRAP` state until the next power cycle |
| 3 | power manager | a reset request |

After phase 3 the class state machine sits in `Terminal`. Software may stop an escalation by clearing the class's escalation counter unless it has locked the class; a locked class cannot be reconfigured until reset. A crash dump of every alert cause, local alert cause, accumulator and escalation state goes to the retention registers, so firmware after the reset can learn what happened.

![Escalation timeline for one class. A horizontal cycle axis. Three alert marks at cycles 50, 120 and 300; the accumulator reads 1, 2, 3 under them. At cycle 300 escalation starts. Four phase bars follow: phase 0 from 301 lasting 1000 cycles, severity 0 NMI; phase 1 from 1301 lasting 10000 cycles, severity 1 escalate; phase 2 from 11301 lasting 100000 cycles, severity 2 virtual scrap; phase 3 from 111301 lasting 1000000 cycles, severity 3 reset request; Terminal at 1111301, about 46 ms at the handler's 24 MHz clock. The axis is compressed between phases.](figures/escalation-timeline.svg)

*Figure 3. One class with threshold 2 and phase lengths of 1000, 10000, 100000 and 1000000 cycles. The third alert triggers escalation; each phase asserts the next severity.*

A small model makes the timing concrete: one class, its two trigger paths and four phases, in cycles of the handler's 24 MHz clock.

```python id="esc-class"
    def alert(self, t):
        """One alert of this class arrives in cycle t."""
        if not self.intr:
            self.intr, self.intr_since = True, t
        if self.state != "Idle":
            return
        if self.accum < 0xFFFF:                      # a 16-bit saturating counter
            self.accum += 1
        print(f"cycle {t:>7}: alert, accumulator = {self.accum}, interrupt raised")
        if self.accum > self.thresh:                 # escalate on the occurrence after the threshold
            self.escalate(t, "accumulation")

    def tick(self, t):
        """The interrupt timeout: escalate if software has not cleared the interrupt in time."""
        if (self.state == "Idle" and self.intr and self.timeout_cyc
                and t - self.intr_since >= self.timeout_cyc):
            self.escalate(t, "interrupt timeout")
```

<details><summary>Full program</summary>

```python title="escalate.py"
"""A model of one alert-handler class: accumulation, the interrupt timeout and the four escalation phases.

The numbers are the ones a chapter example chooses (threshold 2, phase lengths 1000, 10000, 100000 and 1000000
cycles, a 24 MHz clock); the severity-to-action table is Earl Grey's wiring. Handshake delays of the differential
escalation channel are not modelled; entering phase 0 takes one cycle, as the documentation says.
"""
CLOCK_HZ = 24_000_000
PHASE_CYC = [1000, 10_000, 100_000, 1_000_000]      # CLASSA_PHASE0_CYC .. CLASSA_PHASE3_CYC
ACTION = ["NMI to Ibex", "life cycle: escalate (wipe secrets)",
          "life cycle: virtual scrap", "reset request to pwrmgr"]


class AlertClass:
    def __init__(self, thresh, timeout_cyc=0):
        self.thresh, self.timeout_cyc = thresh, timeout_cyc
        self.accum, self.state, self.esc_start = 0, "Idle", None
        self.intr, self.intr_since = False, None

    def alert(self, t):
        """One alert of this class arrives in cycle t."""
        if not self.intr:
            self.intr, self.intr_since = True, t
        if self.state != "Idle":
            return
        if self.accum < 0xFFFF:                      # a 16-bit saturating counter
            self.accum += 1
        print(f"cycle {t:>7}: alert, accumulator = {self.accum}, interrupt raised")
        if self.accum > self.thresh:                 # escalate on the occurrence after the threshold
            self.escalate(t, "accumulation")

    def tick(self, t):
        """The interrupt timeout: escalate if software has not cleared the interrupt in time."""
        if (self.state == "Idle" and self.intr and self.timeout_cyc
                and t - self.intr_since >= self.timeout_cyc):
            self.escalate(t, "interrupt timeout")

    def escalate(self, t, why):
        self.state, self.esc_start = "Phase0", t
        print(f"cycle {t:>7}: escalation starts ({why})")
        start = t + 1                                # entering phase 0 takes one cycle
        for k, cyc in enumerate(PHASE_CYC):
            print(f"cycle {start:>7}: phase {k}, severity {k} asserted: {ACTION[k]}")
            start += cyc
        self.state = "Terminal"
        print(f"cycle {start:>7}: terminal state, {(start - t) / CLOCK_HZ * 1e3:.3f} ms after the trigger")


print("class A, threshold 2, no interrupt timeout")
a = AlertClass(thresh=2)
for t in (50, 120, 300):
    a.alert(t)
print("class B, threshold 100, interrupt timeout 500 cycles, software never clears the interrupt")
b = AlertClass(thresh=100, timeout_cyc=500)
b.alert(40)
for t in range(41, 2000):
    b.tick(t)
```

</details>

```text id="escalate-out"
class A, threshold 2, no interrupt timeout
cycle      50: alert, accumulator = 1, interrupt raised
cycle     120: alert, accumulator = 2, interrupt raised
cycle     300: alert, accumulator = 3, interrupt raised
cycle     300: escalation starts (accumulation)
cycle     301: phase 0, severity 0 asserted: NMI to Ibex
cycle    1301: phase 1, severity 1 asserted: life cycle: escalate (wipe secrets)
cycle   11301: phase 2, severity 2 asserted: life cycle: virtual scrap
cycle  111301: phase 3, severity 3 asserted: reset request to pwrmgr
cycle 1111301: terminal state, 46.292 ms after the trigger
class B, threshold 100, interrupt timeout 500 cycles, software never clears the interrupt
cycle      40: alert, accumulator = 1, interrupt raised
cycle     540: escalation starts (interrupt timeout)
cycle     541: phase 0, severity 0 asserted: NMI to Ibex
cycle    1541: phase 1, severity 1 asserted: life cycle: escalate (wipe secrets)
cycle   11541: phase 2, severity 2 asserted: life cycle: virtual scrap
cycle  111541: phase 3, severity 3 asserted: reset request to pwrmgr
cycle 1111541: terminal state, 46.292 ms after the trigger
```

Class A escalates on its third alert, because the threshold of 2 is exceeded on the occurrence after it. Class B has a threshold it never reaches, but its single alert raises the interrupt, and 500 cycles later, with the interrupt still pending, the timeout path escalates. In both cases the secrets are gone by cycle 1301 or 1541, about 1000 cycles or 42 microseconds after the trigger, long before any software reaction, and the reset request goes out at the start of phase 3, about 4.6 ms after the trigger; the million-cycle phase 3 only sets when the state machine reaches `Terminal`. The phase lengths are a policy choice: a class for recoverable events might run phase 0 for milliseconds to give software time to act, while a class for fatal integrity errors might skip straight to phase 1.

The handler protects itself with the same tools. Its timers and accumulators are duplicated, its state machines are sparsely encoded, and a glitch into an invalid state triggers every escalation output at once and parks the state machine in an `FsmError` state that only a reset leaves.

<Quiz id="q3" />

<Quiz id="q4" />

## Countermeasure names in the RTL {#countermeasure-names}

The previous sections said "sparsely encoded", "duplicated counter" and "shadowed register" repeatedly. OpenTitan makes such phrases a controlled vocabulary. Every block's description file lists its countermeasures by name, every name has the shape `ASSET.CM_TYPE` or `INSTANCE.ASSET.CM_TYPE`, and the RTL carries a comment `// SEC_CM: NAME` where the countermeasure is implemented. A tool refuses a description whose asset or type is not in the fixed list, and the verification plan must show a test for each name. A block's countermeasure table is therefore the fastest way to learn its defences.

The assets are what an attacker might target: `KEY`, `ADDR`, `DATA_REG`, `CTRL_FLOW`, `CTRL`, `CONFIG`, `LFSR`, `RNG`, `CTR` (a counter), `FSM`, `MEM`, `CLK`, `RST`, `BUS`, `INTERSIG` (a wire between blocks that is not a bus), `MUX`, `CONSTANTS`, `STATE`, `TOKEN` and `LOGIC`. The types say how the asset is defended; each line below gives a type, its meaning and an Earl Grey example.

- `SPARSE`, the signal uses a sparse encoding with a minimum Hamming distance: `ESC_TIMER.FSM.SPARSE` in the alert handler.
- `REDUN`, redundant copies are kept and compared: `CTRL.CTR.REDUN`, the key manager's duplicated counter.
- `MUBI`, a boolean is a multi-bit code: `LC_CTRL.INTERSIG.MUBI`, the key-manager enable from the life cycle controller.
- `SHADOW`, a register has a complemented copy and must be written twice: `CONFIG.SHADOW` on the key manager's configuration.
- `REGWEN`, a write-enable register locks the asset: `MAX_KEY_VER.CONFIG.REGWEN`.
- `INTEGRITY`, check bits protect the asset: `BUS.INTEGRITY` on every block, `CTRL.KEY.INTEGRITY` on the internal key.
- `SCRAMBLE`, the asset is stored scrambled: `MEM.SCRAMBLE` in the ROM, SRAM and flash controllers.
- `DIGEST`, a hash protects the asset: `MEM.DIGEST` in the ROM controller.
- `SIDELOAD` and `SW_NOACCESS`, a key is delivered without software seeing it: `HW.KEY.SW_NOACCESS` in the key manager.
- `LOCAL_ESC` and `GLOBAL_ESC`, a detected fault moves the block to a safe state, or the chip escalates: `CTRL.FSM.LOCAL_ESC`, `CTRL.FSM.GLOBAL_ESC`.
- `SEC_WIPE`, state is overwritten with random bits: the key manager's keys on `Disabled` and `Invalid`.
- `BKGN_CHK` and `CONSISTENCY`, periodic or cross checks of stored values: the OTP controller's background checks.
- `LC_GATED`, `TERMINAL` and `UNPREDICTABLE`, life-cycle qualification, a stuck final state and randomised timing: `lc_keymgr_en`, the alert handler's `FsmError`, Ibex's dummy instructions.

Three types recur in almost every block.

**Sparse state machines.** A binary-encoded state machine with eight states uses three bits, and any single flipped bit lands in another valid state. OpenTitan assigns each state a code from a wider word so that codes are far apart in Hamming distance, and treats every other code as an error. The designers' script asks for a minimum distance of 3 and recommends 4 or 5 for security-critical machines; the state register is a primitive that synthesis tools are told to leave alone, since an optimiser would re-encode the states. The escalation timer of the alert handler uses ten bits for its eight states.

**Redundant counters.** The counter primitive keeps a primary counter and a secondary one that counts down from $2^W - 1$, so their sum must stay at $2^W - 1$. Any fault that changes one copy breaks the sum and raises an error. The cost is one extra register and an adder per counter.

**Multi-bit booleans.** A one-bit enable is one glitch away from its opposite. OpenTitan's four-bit boolean uses `0x6` for true and `0x9` for false, bitwise complements at Hamming distance 4; any single or double flip gives a code that is neither, which the receiver treats as an error, and the "strict" test functions accept only the exact true code. The life cycle controller's enables and the request lines to the power manager are all of this kind.

A short program checks these properties against the escalation timer's real encodings:

```python title="hardening.py"
"""Three OpenTitan hardening primitives, checked in Python: the sparse encoding of the alert handler's escalation
timer FSM (the eight 10-bit codes from the Earl Grey 1.0.0 RTL), a cross counter like prim_count, and the
four-bit multi-bit boolean."""
from itertools import combinations

STATES = {"Idle": 0b1011011010, "Timeout": 0b0000100110, "Phase0": 0b1110000101, "Phase1": 0b0101010100,
          "Phase2": 0b0000011001, "Phase3": 0b1001100001, "Terminal": 0b1101111111, "FsmError": 0b0111101000}
WIDTH = 10


def hamming(a, b):
    return bin(a ^ b).count("1")


dists = [hamming(x, y) for x, y in combinations(STATES.values(), 2)]
print(f"escalation timer FSM: {len(STATES)} states in {WIDTH} bits, {2**WIDTH - len(STATES)} codes are invalid")
print(f"pairwise Hamming distances: min {min(dists)}, max {max(dists)}, over {len(dists)} pairs")
flips = {s: sum(1 for t in STATES.values() if hamming(STATES[s] ^ (1 << i), t) == 0)
         for s in STATES for i in range(WIDTH)}
print(f"single-bit flips of a valid code that land on another valid code: {sum(flips.values())}")

W = 4                                   # a prim_count cross counter: up + down == 2**W - 1
up, down = 5, (2**W - 1) - 5
print(f"cross counter: up {up}, down {down}, sum {up + down} == {2**W - 1}: {up + down == 2**W - 1}")
up ^= 0b0100                            # a fault flips bit 2 of the primary counter
print(f"after one flip:  up {up}, down {down}, sum {up + down}, error = {up + down != 2**W - 1}")

TRUE, FALSE = 0x6, 0x9                  # prim_mubi_pkg: MuBi4True, MuBi4False
print(f"mubi4: True {TRUE:#x}, False {FALSE:#x}, distance {hamming(TRUE, FALSE)}, "
      f"flips of True that read as False: {sum(1 for i in range(4) if TRUE ^ (1 << i) == FALSE)}")
```

```text id="hardening-out"
escalation timer FSM: 8 states in 10 bits, 1016 codes are invalid
pairwise Hamming distances: min 5, max 7, over 28 pairs
single-bit flips of a valid code that land on another valid code: 0
cross counter: up 5, down 10, sum 15 == 15: True
after one flip:  up 1, down 10, sum 11, error = True
mubi4: True 0x6, False 0x9, distance 4, flips of True that read as False: 0
```

Of the 1024 ten-bit codes, 8 are states and 1016 are errors; the closest pair of states differ in 5 bits, so a fault must flip at least 5 chosen bits in one register to move the machine silently. A fault that flips fewer lands in an error code, which the handler answers with `FsmError` and every escalation output.

The naming scheme pays off in verification. Because each countermeasure is a known primitive with an error output, the test framework forces a fault into every instance of a counter or sparse state register and checks that an alert follows within a few cycles; an assertion fires if any instance was never exercised. [Reading RTL for security](/reading-rtl-for-security) shows how such primitives look in SystemVerilog.

<Quiz id="q5" />

## How an attacker would approach it {#attack-map}

The attack classes of this series, each with the Earl Grey countermeasure that meets it and the chapter that teaches both sides:

![Countermeasure map. Left column, attacks: open debug port, glitch the signature check, glitch the pipeline, probe or fault the bus, read a memory array, power analysis on AES, hijack control flow by fault, replace the ROM. Right column, defences: life cycle tokens and lc_hw_debug_en; ePMP steps and hardened boot code with alert escalation; dual-core lockstep and sparse FSMs; TL-UL integrity bits; memory scrambling and OTP digests; masked AES and sideloaded keys; SCRAMBLE-CFI (research); ROM digest at reset into the key manager. Arrows pair each attack with its defence.](figures/countermeasure-map.svg)

*Figure 4. Each attack class meets a named countermeasure, and most meet two: one that stops the attack and one that reports the attempt to the alert handler.*

| Attack | What meets it in Earl Grey | Where it is taught |
|---|---|---|
| Open the debug port in the field | `lc_hw_debug_en` is off in `PROD`; leaving test states needs hashed tokens and burns a transition | [life-cycle states](/debug-ports-as-attack-surface#life-cycle), [debug authentication](/debug-ports-as-attack-surface#debug-auth) |
| Skip the signature check with a glitch | hardened ROM code, ePMP opened one region at a time, shadowed and sparse state in the controllers, escalation on any detected fault | [faults against secure boot](/faults-against-secure-boot) |
| Fault the core into leaking or skipping | dual-core lockstep, register-file integrity, hardened PC, dummy instructions | [fault countermeasures in hardware](/fault-countermeasures-in-hardware) |
| Probe or fault the bus | TL-UL integrity bits at every target, bus-integrity alerts | this chapter |
| Read a memory or OTP array | PRESENT scrambling, digests on locked partitions, background consistency checks | [keys in hardware](/keys-in-hardware#otp) |
| Power or EM analysis of AES or OTBN | masked implementations, sideloaded keys that never cross the bus, data-independent timing in the core | [masking in hardware](/masking-in-hardware) |
| Hijack control flow by fault | the shadow stack and trap-after-jump of the toolchain; SCRAMBLE-CFI as a research extension | [hardware CFI monitors](/hardware-cfi-monitors) |
| Replace or patch the ROM | the ROM digest computed at reset becomes a key input, so the chip's keys change | this chapter |

**SCRAMBLE-CFI**, by Nasahl and Mangard at GLSVLSI 2023, is a research add-on that shows how OpenTitan's existing blocks can be bent to a new purpose. The threat is a fault that redirects control flow across function boundaries, by corrupting a return address or skipping a call. OpenTitan already stores flash contents encrypted under a reduced-round PRINCE cipher, though the released software had left this disabled. The authors encrypt each function under a different tweak, a 5 or 20-bit value mixed into the decryption, and add a register that holds the active tweak; the compiler writes the callee's tweak before each call and restores the caller's after. Execution that lands in a function with a different tweak decrypts to garbage, almost always an illegal instruction, and the trap follows. The tweak register is built from shadow registers so that it resists the same faults. Reported cost: the core grows from 26.48 to 27.53 kGE, a 3.97 percent increase, and the runtime overhead has a geometric mean of 7.02 percent over the Embench-IoT programs, largest where programs make many small calls. It stops jumps outside the call graph; it does not catch an inverted branch inside a function or a jump between basic blocks of the same function, and the paper reports no fault-injection campaign, only the cost. The [CFI monitors chapter](/hardware-cfi-monitors) sets it beside the other encrypted-code schemes.

<Quiz id="q6" />

<Quiz id="q7" />

## Exercise: a policy for two classes {#exercise}

A product team configures Earl Grey's alert handler so that fatal integrity alerts (class A) wipe secrets within 20 microseconds of the first alert and reset the chip within 2 ms, while recoverable alerts (class B) give firmware 1 ms to clear the interrupt before any escalation and then follow the same timeline as class A. Use the alert handler's 24 MHz clock. Give the threshold, timeout and phase lengths of both classes.

> [!SOLUTION] Show solution
>
> 1. At 24 MHz one microsecond is 24 cycles, so 20 microseconds is 480 cycles, 1 ms is 24000 cycles and 2 ms is 48000 cycles.
>
> 2. Class A must escalate on its first alert, so its threshold is 0 and its interrupt timeout is 0 (disabled). Secrets are wiped when severity 1 asserts, at the start of phase 1, one cycle plus the phase-0 length after the trigger. Phase 0 may last at most
>
>    $$
>    480 - 1 = 479 \text{ cycles,}
>    $$
>
>    and any shorter value works; 240 cycles leaves 10 microseconds for the NMI handler to write a log entry.
>
> 3. The reset request is severity 3, asserted at the start of phase 3. With phase 0 at 240 cycles, phases 1 and 2 together may use at most
>
>    $$
>    48000 - 1 - 240 = 47759
>    $$
>
>    cycles, for example 9000 and 38759. Phase 3's own length only decides when the state machine reaches `Terminal`; the reset has already been requested.
>
> 4. Class B keeps a threshold too high to reach for recoverable alerts, say 1000, and an interrupt timeout of 24000 cycles. If firmware clears the interrupt in time nothing happens; if not, escalation starts 1 ms after the alert and the phase lengths of class A apply, so the secrets are wiped 240 + 1 cycles later and the reset request follows within 2 ms of the escalation start.

The next chapter turns this part into [interview questions](/tees-boot-and-attestation-interview-questions); its [last question](/tees-boot-and-attestation-interview-questions#rot-design) asks for this walk from the reset vector to the first owner instruction.

## Sources {#sources}

- OpenTitan documentation, Earl Grey top-level specification, alert handler, life cycle controller, OTP controller, ROM controller, key manager and OTBN technical specifications, and the comportability specification's countermeasure section (opentitan.org, read December 2026).
- lowRISC and contributors, OpenTitan repository, the Earl Grey production branch: top-level configuration, alert handler, OTP and key manager RTL, and the ROM and ROM_EXT source (github.com/lowRISC/opentitan).
- lowRISC, Ibex Reference Guide, Security Features.
- U. Savagaonkar and N. Porter, "Titan in depth: Security in plaintext", Google Cloud blog, 25 August 2017.
- R. Hansen and D. Rizzo, "OpenTitan: Open sourcing transparent, trustworthy, and secure silicon", Google Open Source blog, 5 November 2019.
- P. Nasahl and S. Mangard, "SCRAMBLE-CFI: Mitigating Fault-Induced Control-Flow Attacks on OpenTitan", Proceedings of the Great Lakes Symposium on VLSI 2023 (GLSVLSI '23), pp. 45-50.
