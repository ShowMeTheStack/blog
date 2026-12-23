---
title: "Tagging Every Transaction: RISC-V Worlds, WorldGuard and Bounded Delegation"
slug: "worldguard-and-world-ids"
date: "2026-12-23"
updated: "2026-12-23"
description: "A hart's PMP cannot see what a DMA engine does. RISC-V Worlds attach a World ID to every bus transaction and check it in a rule table in front of the target. This chapter teaches who assigns the ID, how the generic guard's slots encode permissions, what happens on a refusal, how a delegated world may change rules within bounds, and what the hardware costs."
tags: [hardware-security, risc-v, worldguard, world-id, memory-isolation, dma, bus, bounded-delegation]
series: "Hardware Security"
series_order: 40
teaches: [hws-world-id-tagging, hws-worldguard-checker, hws-bounded-delegation]
mentions: [hws-initiator-and-target, hws-dma-attack]
prerequisites: [dma-attacks-and-iommus]
merged_from: []
---

[The previous chapter](/dma-attacks-and-iommus#core-side) ended with a problem that the units inside a core cannot solve: a DMA engine issues its own accesses, and an IOMMU answers with page tables, table walks and invalidation windows. RISC-V Worlds take a different route. Every initiator stamps each transaction with a small number, the World ID, and a rule table in front of each target decides whether that world may read or write that address. There is no translation, the decision takes a fixed number of cycles, and one kind of table protects memory and peripherals from harts and devices alike.

WorldGuard began as a SiFive specification, was donated to RISC-V International in 2023, and in December 2026 is still a proposal under the name RISC-V Worlds, with no ratified text. This chapter teaches the public draft, then two 2026 papers that built it, measured it and extended it.

**Prerequisites:** [DMA attacks and IOMMUs](/dma-attacks-and-iommus#core-side) for why a device's accesses need their own check, [PMP](/riscv-pmp#modes) for the TOR, NA4 and NAPOT encodings, and [initiators and targets](/soc-anatomy-for-security#who-checks) for the vocabulary of a bus.

## Two halves: a tag and a guard {#tag-and-checker}

Protection in front of a target has two parts: initiator identification, something that says trustworthily who sent a read or write, and the access check, a table that says what that sender may do at that address. In 2026 Cunha, Martins, Rodríguez, Gomes, Pinto and colleagues from Infineon (IEEE Transactions on Computers) observed that the second part is the easy one and the first has been left to each vendor. Arm's TrustZone [carries one bit, NS](/trustzone-for-application-processors#bus), so the bus knows two states; the Arm SMMU reads a stream ID from each transaction to pick a translation context; vendors add their own identifiers and filters, from 2 domains on a small microcontroller to 80 on a large automotive device, each incompatible with the next.

RISC-V Worlds standardise the first half and give a reference design for the second. A **world** is an execution context that contains agents, the harts and devices that start transactions, and resources, the memories and peripherals that answer them. Each world has a **World ID** (WID), a small integer, and a platform supports at most $N_{\text{Worlds}}$ of them; the draft expects 2 to 8 worlds, so 1 to 3 bits, to cover many systems. Trusted software sets worlds up at boot; changing them while the system runs is explicitly not a goal of the draft.

The mechanism has three steps, drawn in Figure 1.

1. A **marker** at the agent attaches the WID of the issuing context to every transaction, including instruction fetches and page-table walks; a fetch counts as a read.
2. The bus fabric carries the WID with the address and data, however that bus encodes side-band signals.
3. A **guard** on the path to the resource, usually right in front of it, compares the WID and address against its rules and passes or stops the transaction.

![Left to right: a hart with CSRs mlwid and slwid and a DMA engine with a programmed WID register each feed a marker that stamps a WID on the transaction. The tagged transaction crosses the interconnect to a guard in front of memory and a peripheral. The guard holds a rule table and has two outputs: pass, into the target, and deny, which returns zero data or an error response and raises an interrupt.](figures/wid-flow.svg)

*Figure 1. A World ID travels with the transaction from the initiator's marker to the guard in front of the target.*

Checking at the source would mean copying the whole permission map into every agent, so each guard knows only the rules for the addresses behind it. When a check fails, a write is dropped and a read returns data unrelated to the protected location, typically zero; the failure is reported as the platform chooses, by an error response, an interrupt, or a record in the guard.

The [DMA attack](/dma-attacks-and-iommus#core-side) of the previous chapter is a transaction without a trustworthy sender. With worlds, the engine's transactions carry the WID of whoever programmed it, so a device cannot launder an access its owner could not make.

<Quiz id="q1" />

## Who assigns a World ID {#hart-wids}

A tag is only as good as the hardware that writes it, so the draft says precisely who may set a hart's WID, and the rule is the same at every level: each mode's WID is chosen by the next more privileged mode. There are three levels of support.

- **One world per hart.** No ISA change. The hart resets into one world, and every transaction it issues, in any privilege mode, carries that WID.
- **Smwg.** M-mode gains the CSR `mlwid`, whose low bits hold the WID that all lower modes use. M-mode's own WID is set by the external environment, does not change between resets, and need not be one that `mlwid` can name, so firmware can live in a world that nothing else on the hart can enter.
- **Smwgd and Sswg.** M-mode gains `mwiddeleg`, a bit vector in which bit $i$ set delegates WID $i$ to S-mode (HS-mode with the hypervisor extension). When `mwiddeleg` is non-zero, S-mode gains the CSR `slwid`, which sets the WID of U-mode, and of VS and VU modes under a hypervisor, and `mlwid` then names S-mode's own WID. When `mwiddeleg` is zero, touching `slwid` raises an illegal-instruction exception.

The proposed CSR numbers are 0x390, 0x748 and 0x190; all three are WARL (write any value, read a legal one): an illegal WID written to `mlwid` or `slwid` reads back as the lowest legal WID, and `slwid` is initialised to the lowest WID in `mwiddeleg` when delegation is switched on. Because `mwiddeleg` has one bit per world, the ISA half of the proposal supports $N_{\text{Worlds}} \le \text{XLEN}$, 32 worlds on a 32-bit hart and 64 on a 64-bit one.

A small system makes this concrete. Take $N_{\text{Worlds}} = 8$, so a WID has 3 bits. Firmware runs in M-mode with WID 0, fixed by the platform. It writes `mlwid` to 1, so the operating system in S-mode is in world 1. It wants the OS to place user tasks in worlds 2 and 3 only, so it writes `mwiddeleg` to 0xC, bits 2 and 3; that write enables `slwid` and initialises it to 2. If the OS later writes 5 into `slwid`, the register reads back 2. Nothing the OS does puts a user task into world 0, and nothing a user task does changes these registers.

**Devices.** A device has no privilege modes, so its WID comes from a marker on its port: fixed in hardware, set by a register only trusted software can reach, or copied from the context that programmed the device. The bounded-delegation prototype later in this chapter does the last: its DMA engine records the WID of the world that configured it and attaches it to every transfer, so a transfer the OS set up is checked as the OS.

**How many worlds.** The permission field of the draft's generic guard holds 32 worlds. In 2024 Pinto, Martins, Rodríguez, Cunha and colleagues from Infineon (arXiv preprint) argued that this is too few for an automotive microcontroller: counting one WID per DMA channel and per hart and privilege level, they estimated 16, 43 and 82 WIDs for a small, a medium and a large configuration, and proposed delegation registers for up to 128 worlds. Every extra world costs two permission bits in every rule of every guard.

> [!DEEPER] Going deeper
>
> Two consequences of tagging every access. A translation cache must keep entries apart per WID, since the same virtual address can be legal in one world and not in another; the simple implementation flushes the TLB on every write to `mlwid` or `slwid`, one reason the draft expects WIDs to change rarely. And when a hart's own access fails a guard, the hart may take a load, store or instruction access fault, but the draft does not require it: if the fault cannot be raised, the instruction retires, the write is dropped, and the read returns data that reveals nothing. Some trusted agent is still expected to learn of the failure, through the guard's interrupt or its record.
>
> The 2024 proposal adds CSRs in two groups. For the hypervisor extension, `hslwid` and `hwiddeleg` let HS-mode set the WID of VS-mode and delegate WIDs to it, and `slwid` becomes `vslwid` so that VU-mode can be told apart from VS-mode, which the draft's single `slwid` cannot do. For more worlds, `mwiddelegh`, `mwiddelegh2` and `mwiddelegh3` (and `hwiddelegh` counterparts) extend the delegation bit vector to WIDs 32 to 63, 64 to 95 and 96 to 127 on a 32-bit hart. In the 82-world configuration the highest WID, 81, is bit $81 - 64 = 17$ of `mwiddelegh2`. The scheme adds up to 8 CSRs, and the authors note that how they are laid out affects the latency of a world switch, which on a real-time core matters as much as address space. Cunha and colleagues report that the proposal has since moved towards 128 worlds.

<Quiz id="q2" />

## The generic guard: a table of slots {#slots}

Guards may be custom for each resource, but the draft gives one generic design: a guard that watches a fixed, naturally aligned power-of-two address range and holds a table of **slots**, each one rule, a contiguous sub-range plus read and write permission for every world. Its registers are memory-mapped, reachable only by trusted software, and work with 32-bit accesses: a vendor ID at offset 0x00, an implementation revision at 0x04, `nslots` at 0x08 (the number of writable rule slots), `errcause` at 0x10 and `erraddr` at 0x18 (the error record of the next section), and from 0x20 the slot array, $\text{nslots} + 1$ slots of 32 bytes each. Inside a slot (Figure 2):

- `addr` at offset 0x00 holds physical address bits 33:2, and a second word at 0x04 holds bits 65:34 on a 64-bit system. The shift by 2 lets one 32-bit word hold the 34-bit physical address space of an Sv32 system.
- `perm` at 0x08 is 8 bytes with two bits per world: bit $2i$ is the read permission and bit $2i+1$ the write permission of WID $i$, so the field holds up to 32 worlds.
- `cfg` at 0x10 holds the address mode A in bits 1:0, four response bits ER (bit 8), EW (bit 9), IR (bit 10), IW (bit 11), and the lock bit L at bit 31.

![A 32-byte slot drawn as a row of fields: addr low at offset 0x00, addr high at 0x04, perm at 0x08 to 0x0F, cfg at 0x10, reserved to 0x1F; below, the perm field expanded for the mailbox rule 0x7: bits 7 to 0 labelled W3 R3 W2 R2 W1 R1 W0 R0 holding 0 0 0 0 0 1 1 1. Below that, the cfg field with A in bits 1:0, ER at 8, EW at 9, IR at 10, IW at 11, L at 31.](figures/slot-format.svg)

*Figure 2. One slot of the generic guard, the permission bits of the mailbox rule and the configuration register.*

The address mode is the PMP encoding with one change. A is 0 for OFF, a disabled rule that grants nothing; 1 for TOR, where the rule runs from the previous slot's address up to this slot's; 2 for NA4, one four-byte word; and 3 for NAPOT, a naturally aligned power-of-two region of at least 8 bytes whose size is set by a run of ones in the low bits of `addr`. The change concerns TOR after a NAPOT slot: the lower bound is then the first byte past the NAPOT region, which saves a slot when a variable-sized region follows an aligned one.

Two slots are special. Slot 0 holds the first address of the guarded range; its A field is hard-wired OFF and its permissions are all zero, but its ER, EW, IR and IW bits decide how the guard answers a transaction that matches no rule at all. The last slot, slot `nslots`, holds the first address past the end of the range and can only be OFF or TOR. The smallest guard has `nslots` equal to 1, and slot 1 set to TOR then covers the whole range with one set of permissions.

**A toy system.** The rest of the chapter uses one guard in front of a 128 KiB range, 0x0 to 0x1FFFF, with `nslots` equal to 5. Firmware is world 0 and the operating system world 1; the OS also programs a DMA engine, whose transfers carry WID 1. Three regions matter: a 4 KiB key store at 0x8000 for firmware only, a 256-byte mailbox at 0x9000 that firmware reads and writes and the OS only reads, and 64 KiB of OS RAM at 0x10000 that both worlds read and write (Figure 3).

- Key store, slot 1. Shifting 0x8000 right by two gives 0x2000; 4 KiB is $2^{12}$ bytes, and a NAPOT region of $2^{k+3}$ bytes has $k$ trailing ones, so $k = 9$ and the low bits are 0x1FF, and `addr` is 0x21FF; only WID 0 reads and writes, so `perm` is 0x3; the rule reports violations as bus errors, A is 3, ER is 0x100 and EW is 0x200, so `cfg` is 0x303 in all.
- Mailbox, slot 2. 0x9000 shifted is 0x2400; 256 bytes give $k = 5$ and 0x1F, so `addr` is 0x241F; WID 0 has bits 0 and 1, WID 1 only bit 2, so `perm` is 0x7; violations raise an interrupt instead, IR at 0x400 and IW at 0x800, so `cfg` is 0xC03 here.
- OS RAM, slot 3. 0x10000 shifted is 0x4000; 64 KiB gives $k = 13$ and 0x1FFF, so `addr` is 0x5FFF; both worlds have both bits, so `perm` is 0xF; `cfg` is 0x3, a silent refusal.
- Slot 0 has `addr` 0 and `cfg` 0x300, so an access that hits no rule gets a bus error. Slot 4 is a spare. Slot 5 holds 0x20000 shifted right, 0x8000, and is OFF.

```python id="slots-config"
SLOTS = {                               # slot: [addr register, perm, cfg]
    0: [0x0000 >> 2, 0, ER | EW],       # start of the guarded range, A hard-wired OFF
    1: [napot(0x8000, 4096), perm(w0="rw"), NAPOT | ER | EW],           # key store
    2: [napot(0x9000, 256), perm(w0="rw", w1="r"), NAPOT | IR | IW],    # mailbox
    3: [napot(0x10000, 65536), perm(w0="rw", w1="rw"), NAPOT],          # OS RAM
    4: [0, 0, OFF],                     # spare
    5: [0x20000 >> 2, 0, OFF],          # end of the guarded range (nslots = 5)
}
```

![A vertical address line from 0x0 at the bottom to 0x1FFFF at the top. Three shaded regions: the key store at 0x8000 to 0x8FFF labelled slot 1, WID 0 read and write; the mailbox at 0x9000 to 0x90FF labelled slot 2, WID 0 read and write, WID 1 read; OS RAM at 0x10000 to 0x1FFFF labelled slot 3, WID 0 and WID 1 read and write. The unshaded space between is labelled no rule, slot 0 answers. Slot 0 and slot 5 mark the ends of the range.](figures/memory-map.svg)

*Figure 3. The toy map: three rules inside a guarded range of 128 KiB. White space matches no rule.*

<Quiz id="q3" />

## What the guard does with a transaction {#check}

When a transaction arrives, every rule is evaluated at the same time: does its range contain the access, and if so, does its `perm` field grant this WID the read or write bit? If any rule grants the access, the transaction proceeds. Rules may overlap, and their permissions only add up; an implementation can OR the permissions of all matching rules. This is the opposite of [PMP, where the lowest-numbered matching entry decides alone](/pmp-as-a-security-boundary#part-two): a PMP table describes one hart's view and is swapped between contexts at run time, while a guard is set up once at boot for several worlds across all cores, so it can afford parallel comparators and needs no priority.

Accretive permissions have a consequence that catches people out: a rule cannot take anything away. If a region already grants WID 1 read and write, a smaller rule inside it with no bits for WID 1 changes nothing. Carving a hole out of a region means splitting the surrounding rule into pieces that leave the hole uncovered.

If no rule grants the access, the guard denies it, and the `cfg` bits of the rules whose ranges touch the access decide the response in two independent dimensions (Figure 4). If any touched rule has ER set for a read, or EW for a write, the bus transaction returns an error, the read returns zero data, and the write is ignored; if none does, the read still returns zero and the write is still dropped, but the response reports success. If any touched rule has IR set for a read, or IW for a write, the guard raises an interrupt. If no rule touches the access, slot 0's bits decide both questions.

![A flow chart. A transaction enters a row of rule comparators evaluated in parallel; their grant outputs feed an OR. If the OR is true, the transaction passes to the target. If false, the cfg bits of the touched rules, or of slot 0 when none is touched, are examined twice: ER or EW set gives a bus error response with zero data or a dropped write, otherwise a silent zero or dropped write; IR or IW set raises an interrupt. Either report writes errcause and erraddr if the record is free; otherwise the record is held.](figures/check-flow.svg)

*Figure 4. Parallel evaluation, then two independent response decisions; the record is written only while free.*

**The error record.** Whenever a denial produces an error response or an interrupt, the guard tries to record it. `errcause` holds the WID in bits 7:0, a bit r at 8 and a bit w at 9 saying which kind of access failed, `be` at bit 62 saying a bus error was returned and `ip` at bit 63 saying an interrupt was raised; `erraddr` holds the failing address shifted right by 2. The record is written only if `be` and `ip` are both clear, so it always describes the first violation since software last cleared it. While either bit is set, later violations still get their bus-error responses, but no new interrupt is raised and nothing is overwritten. A handler reads both registers, then clears `be` and `ip`. A denial that neither reports an error nor raises an interrupt leaves the record alone.

> [!DEEPER] Going deeper
>
> Why two kinds of report? Consider a speculating core that issues a load down a wrong path into a region its world may not read. An error response lets the core fault the access only if the load tries to commit; an interrupt would alarm trusted software about an access that software never meant to make, and if that access also took the error record, it could hide a real violation behind it. That is why a silent denial records nothing. Conversely, some agents and bus protocols fail outright when they receive an error response, and for them the platform clears ER and EW and keeps IR and IW. Returning zero has a useful side effect: zero is an illegal RISC-V instruction, so a refused instruction fetch traps as soon as it is executed. The draft also notes that it cannot promise a specific value to a hart, because some cache-coherence protocols allow a cached copy to be modified even when the memory behind it is protected. One more silent case: writing an address outside the guarded range into a slot updates only the writable bits and reports nothing, so careful firmware reads each register back after programming it.

## Six transactions through the guard {#six-transactions}

The model below runs the toy system. `check` is the parallel evaluation: it returns which slots touch the access and which grant it; a slot grants only if it covers every byte of the access and has the right bit for this WID. `respond`, in the full program, forms the answer and keeps the error record.

```python id="check"
def check(wid, op, addr, n):
    """Which rules touch an n-byte op ('r' or 'w') by World wid at addr, and which grant it."""
    last, hits, granted = addr + n - 1, [], []
    for s, (a, p, cfg) in SLOTS.items():
        if cfg & 3 != NAPOT:            # the model uses NAPOT rules only
            continue
        lo, hi = region(a)
        if hi < addr or lo > last:
            continue                    # the rule does not touch the access
        hits.append(s)                  # every rule is evaluated; permissions only add
        if lo <= addr and last <= hi and (p >> (2 * wid + (op == "w"))) & 1:
            granted.append(s)
    return hits, granted
```

<details><summary>Full program</summary>

```python title="wg_model.py"
# A model of the WorldGuard generic guard: slots with a NAPOT region, two
# permission bits per World ID, parallel evaluation, the response bits and
# the first-violation record. Addresses are toy addresses; no randomness.
OFF, TOR, NA4, NAPOT = 0, 1, 2, 3
ER, EW, IR, IW = 1 << 8, 1 << 9, 1 << 10, 1 << 11


def perm(**worlds):                     # perm(w0="rw", w1="r"): bit 2i read, 2i+1 write
    v = 0
    for name, rights in worlds.items():
        i = int(name[1:])
        v |= ("r" in rights) << (2 * i) | ("w" in rights) << (2 * i + 1)
    return v


def napot(base, size):                  # addr register = address >> 2, low bits all ones
    assert size >= 8 and size & (size - 1) == 0 and base % size == 0
    return (base >> 2) | ((size >> 3) - 1)


SLOTS = {                               # slot: [addr register, perm, cfg]
    0: [0x0000 >> 2, 0, ER | EW],       # start of the guarded range, A hard-wired OFF
    1: [napot(0x8000, 4096), perm(w0="rw"), NAPOT | ER | EW],           # key store
    2: [napot(0x9000, 256), perm(w0="rw", w1="r"), NAPOT | IR | IW],    # mailbox
    3: [napot(0x10000, 65536), perm(w0="rw", w1="rw"), NAPOT],          # OS RAM
    4: [0, 0, OFF],                     # spare
    5: [0x20000 >> 2, 0, OFF],          # end of the guarded range (nslots = 5)
}
REC = {"free": True}                    # errcause and erraddr, held until software clears be and ip


def region(a):                          # decode a NAPOT addr register into (first, last) byte
    t = 0
    while (a >> t) & 1:
        t += 1
    first = ((a >> (t + 1)) << (t + 1)) << 2
    return first, first + (1 << (t + 3)) - 1


def check(wid, op, addr, n):
    """Which rules touch an n-byte op ('r' or 'w') by World wid at addr, and which grant it."""
    last, hits, granted = addr + n - 1, [], []
    for s, (a, p, cfg) in SLOTS.items():
        if cfg & 3 != NAPOT:            # the model uses NAPOT rules only
            continue
        lo, hi = region(a)
        if hi < addr or lo > last:
            continue                    # the rule does not touch the access
        hits.append(s)                  # every rule is evaluated; permissions only add
        if lo <= addr and last <= hi and (p >> (2 * wid + (op == "w"))) & 1:
            granted.append(s)
    return hits, granted


def respond(wid, op, addr, hits, granted):
    """The guard's answer: pass it through, or deny it as the cfg bits of the touched rules say."""
    if granted:
        return "allowed by slot " + ",".join(map(str, granted))
    flags = 0
    for s in hits or [0]:               # no rule at all: slot 0 decides the response
        flags |= SLOTS[s][2]
    bus_error = bool(flags & (ER if op == "r" else EW))
    interrupt = bool(flags & (IR if op == "r" else IW)) and REC["free"]
    text = "denied" + ("" if hits else " (no rule)")
    text += ", bus error" if bus_error else ", no error response"
    text += ", zero data" if op == "r" else ", write ignored"
    text += ", interrupt" if interrupt else ""
    if (bus_error or interrupt) and REC["free"]:
        REC.update(free=False, wid=wid, op=op, erraddr=addr >> 2, be=bus_error, ip=interrupt)
        text += "; recorded errcause wid=%d %s %s erraddr=%#x" % (
            wid, op, "be" if bus_error else "ip", addr >> 2)
    elif bus_error or interrupt:
        text += "; record held"
    else:
        text += "; nothing recorded"
    return text


def verdict(wid, op, addr, n=4):
    return respond(wid, op, addr, *check(wid, op, addr, n))


if __name__ == "__main__":
    for s in (1, 2, 3):
        lo, hi = region(SLOTS[s][0])
        print("slot %d addr=%#06x perm=%#x cfg=%#05x covers %#07x-%#07x" % (
            s, SLOTS[s][0], SLOTS[s][1], SLOTS[s][2], lo, hi))
    T = [(0, "r", 0x8010), (1, "r", 0x8010), (1, "w", 0x8100), (1, "w", 0x10400), (1, "w", 0x9000), (1, "r", 0xC000)]
    for i, (wid, op, addr) in enumerate(T, 1):
        if i == 4:
            REC.clear(); REC["free"] = True
            print("   firmware reads errcause and erraddr, then clears be and ip")
        print("T%d WID %d %s 4 B @%#x: %s" % (i, wid, op, addr, verdict(wid, op, addr)))
    SLOTS[4] = [napot(0x1F000, 4096), perm(w0="rw"), NAPOT]
    print("carve-out test: slot 4 = 4 KiB at 0x1f000 for WID 0 only, inside OS RAM")
    print("   WID 1 w 4 B @0x1f000: " + verdict(1, "w", 0x1F000))
```

</details>

Six word-sized transactions and one experiment:

```text id="model-out"
slot 1 addr=0x21ff perm=0x3 cfg=0x303 covers 0x08000-0x08fff
slot 2 addr=0x241f perm=0x7 cfg=0xc03 covers 0x09000-0x090ff
slot 3 addr=0x5fff perm=0xf cfg=0x003 covers 0x10000-0x1ffff
T1 WID 0 r 4 B @0x8010: allowed by slot 1
T2 WID 1 r 4 B @0x8010: denied, bus error, zero data; recorded errcause wid=1 r be erraddr=0x2004
T3 WID 1 w 4 B @0x8100: denied, bus error, write ignored; record held
   firmware reads errcause and erraddr, then clears be and ip
T4 WID 1 w 4 B @0x10400: allowed by slot 3
T5 WID 1 w 4 B @0x9000: denied, no error response, write ignored, interrupt; recorded errcause wid=1 w ip erraddr=0x2400
T6 WID 1 r 4 B @0xc000: denied (no rule), bus error, zero data; record held
carve-out test: slot 4 = 4 KiB at 0x1f000 for WID 0 only, inside OS RAM
   WID 1 w 4 B @0x1f000: allowed by slot 3
```


1. Firmware reads a key. Slot 1 covers 0x8010 and has bit 0 for WID 0, so the read passes.
2. The OS reads the same word. Slot 1 touches the access but `perm` 0x3 has no bit 2, and no other rule covers the key store, so the read is denied. ER is set, so the OS gets a bus error and zero data; the record is free, so `errcause` captures WID 1, a read and `be`, and `erraddr` holds 0x2004, the address 0x8010 shifted right by 2.
3. The DMA engine the OS programmed writes into the key store. It carries WID 1, so the verdict is the OS's: denied with a bus error. The record is still held from T2, so nothing is overwritten.
4. Firmware has read the record and cleared `be` and `ip`. The engine writes OS RAM; slot 3 grants WID 1 both bits, so the transfer proceeds.
5. The OS writes the mailbox. Slot 2 gives WID 1 read only, so the write is denied. EW is clear, so the write is dropped and the response reports success; IW is set and the record is free, so an interrupt is raised, `erraddr` holds 0x2400, and `errcause` captures WID 1, a write and `ip`.
6. The OS reads 0xC000, where there is no rule. Slot 0 has ER set, so the response is a bus error with zero data. The record is held from T5, so this violation leaves no trace.

The last line is the carve-out experiment. Slot 4 is programmed as a 4 KiB region at 0x1F000, inside OS RAM, with permissions for WID 0 only. The OS still writes there, because slot 3 grants it and permissions only add: the answer is the OR of every matching rule.

Compare T2 with T3, and T4 with T5: a hart and a DMA engine in the same world get the same verdict, because the guard sees only the WID, the address and the kind of access.

<Quiz id="q4" />

<Quiz id="q5" />

## Changing a rule safely {#reconfiguration}

Guards are meant to be programmed at boot and then frozen. The lock bit L in `cfg` freezes a slot until the guard is reset; when two slots describe one TOR range, both must be locked, or the other one moves the boundary. At reset a guard either loads a platform-specific configuration or clears every `cfg` to OFF with L clear, and `be` and `ip` start clear.

When a rule must change at run time, a transaction may arrive between two register writes and see a half-written rule, say the new address with the old permissions. The draft prescribes a three-step update: one 32-bit write that sets A to OFF, then any writes to `addr` and `perm`, then one write of the final `cfg`. A slot that is OFF grants nothing and, because permissions are accretive, cannot break any other rule; the cost is that whatever the slot protected is unreachable for the duration.

This settles consistency but not authority. A memory-mapped guard is reprogrammed by whoever can write its registers, and the draft's only tool for limiting that is to lock everything at boot, which some systems cannot afford.

<Quiz id="q6" />

## Bounded delegation: who may change the rules, and how far {#delegation}

Consider an over-the-air software update on a microcontroller, the case study of Cunha, Martins, Rodríguez, Gomes, Pinto and colleagues from Infineon in a 2026 preprint. A communication domain receives the update image into a buffer; before the image is installed, the buffer and a hashing accelerator should be handed to an isolated validation domain, hashed there, and handed back. Copying costs memory traffic and permanent sharing gives up exclusivity, so the clean answer is to change the guard's rules in place, twice. If only firmware may write the guard, every handover is a trap into firmware, which the paper measured at 16304 cycles against 876 for the domain doing it directly.

Letting the validation domain write the slots that concern it creates the problem the paper names: existing mechanisms decide who may write protection state but not what policy the writer may create. A domain that may reprogram its own slot can widen the range into a neighbour's memory, or add an overlapping rule that, because permissions are accretive, grants itself a region another domain protects, and in both cases it writes only registers it was allowed to write.

The paper's model, **bounded configuration authority**, adds three ideas to a rule-based guard.

1. **Explicit ownership.** Every rule has an owner, a WID, and a flag saying whether the owner is defined. Only the owner may modify or transfer the rule; ownership survives disabling; an ownerless rule may be prepared by anyone but cannot be enabled until someone claims it. Owning a rule says nothing about accessing the region it protects, and the reverse.
2. **Bounds derived from the rules themselves.** A domain that owns an enclosing enabled rule delegates by creating a contained rule and transferring its ownership. The enclosing rule stays as the boundary; the receiver may refine or further delegate inside it. No separate tree of delegations is stored.
3. **Validate before commit.** Any change to an enabled range, including enabling a rule, is checked against the committed rules before it takes effect. A candidate that overlaps another owner's enabled rule is accepted only if an enabled rule owned by the requester contains the whole candidate. Permission and ownership changes, and changes to a disabled rule, move no active boundary and need no validation; shrinking an enabled rule within its committed range is accepted without a scan.

The implementation, an ownership-bounded World guard on a CVA6 core, puts all of this on the configuration path: an update controller in front of the slot registers authenticates the writer by the WID on the configuration write, stages the candidate, scans the enabled slots one per cycle, and commits or rejects, while the committed rules keep checking traffic. A rejected write leaves no indication; software reads the register back.

![An address line from 0x4000 to 0xCFFF; the widest bar, firmware's rule 0x4000 to 0x7FFF, encloses DV's rule 0x4000 to 0x5FFF, which encloses DC's rule 0x4800 to 0x4FFF; a dashed extension of DV's rule to 0x6FFF is marked rejected: it overlaps firmware's rule and no DV rule contains it. A dashed extension of DC's rule down to 0x4000 is marked rejected. A separate bar at 0xC000 to 0xCFFF, DV's, is marked accepted: no other rule there.](figures/delegation.svg)

*Figure 5. Nested ownership: a rule may be refined or sub-delegated inside its enclosing rule, and may grow only into space no one holds.*

**The toy update.** Firmware (WID 0) owns the 16 KiB update buffer 0x4000 to 0x7FFF and delegates its lower half, 0x4000 to 0x5FFF, to the validation domain DV (WID 2); DV sub-delegates 2 KiB, 0x4800 to 0x4FFF, to the communication task DC (WID 3). The model's `validate` applies the rules above and counts the enabled rules it scanned.

```python id="validate"
def validate(wid, slot, cand):
    """Accept or reject a candidate range for `slot` requested by World `wid`."""
    old = RULES.get(slot)
    if old and old["owner"] != wid:
        return False, "rejected: WID %d is not the owner (WID %d)" % (wid, old["owner"])
    if old and old["enabled"] and contains(old, cand):
        return True, "accepted without a scan: inside the committed range"
    foreign, contained, ne = False, False, 0
    for s, r in RULES.items():          # one enabled rule per cycle
        if s == slot or not r["enabled"]:
            continue
        ne += 1
        if r["owner"] != wid and overlaps(r, cand):
            foreign = True              # keep scanning: a containing rule may follow
        if r["owner"] == wid and contains(r, cand):
            contained = True
            break                       # containment settles it
    ok = contained or not foreign
    why = "contained in an own rule" if contained else (
        "overlaps another owner's rule" if foreign else "no foreign overlap")
    return ok, "%s: %s (scanned %d, %d cycles)" % (
        "accepted" if ok else "rejected", why, ne, BASE + SCAN * ne)
```

```text id="deleg-out"
WID 0 slot 1 0x04000-0x07fff -> accepted: no foreign overlap (scanned 0, 9 cycles)
WID 0 slot 2 0x04000-0x05fff (owner -> WID 2) -> accepted: contained in an own rule (scanned 1, 10 cycles)
WID 2 slot 3 0x04800-0x04fff (owner -> WID 3) -> accepted: contained in an own rule (scanned 2, 11 cycles)
WID 2 slot 2 0x04000-0x06fff -> rejected: overlaps another owner's rule (scanned 2, 11 cycles)
WID 3 slot 3 0x04000-0x04fff -> rejected: overlaps another owner's rule (scanned 2, 11 cycles)
WID 2 slot 2 0x04000-0x047ff -> accepted without a scan: inside the committed range
WID 2 slot 4 0x0c000-0x0cfff -> accepted: no foreign overlap (scanned 3, 12 cycles)
WID 3 slot 2 0x04000-0x047ff -> rejected: WID 3 is not the owner (WID 2)
committed: {1: '0x4000-0x7fff owner 0', 2: '0x4000-0x47ff owner 2', 3: '0x4800-0x4fff owner 3', 4: '0xc000-0xcfff owner 2'}
```

<details><summary>Full program</summary>

```python title="delegation.py"
# A model of ownership-bounded reconfiguration (the OB-WC of Cunha et al.,
# 2026): every rule has an owner, and a change to an enabled range is
# validated against the committed rules before it is committed.
RULES = {}                              # slot: dict(lo, hi, owner, enabled, perm)
BASE, SCAN = 9, 1                       # cycles: fixed cost, plus one per enabled rule scanned


def overlaps(a, b):
    return a["lo"] <= b["hi"] and b["lo"] <= a["hi"]


def contains(outer, inner):
    return outer["lo"] <= inner["lo"] and inner["hi"] <= outer["hi"]


def validate(wid, slot, cand):
    """Accept or reject a candidate range for `slot` requested by World `wid`."""
    old = RULES.get(slot)
    if old and old["owner"] != wid:
        return False, "rejected: WID %d is not the owner (WID %d)" % (wid, old["owner"])
    if old and old["enabled"] and contains(old, cand):
        return True, "accepted without a scan: inside the committed range"
    foreign, contained, ne = False, False, 0
    for s, r in RULES.items():          # one enabled rule per cycle
        if s == slot or not r["enabled"]:
            continue
        ne += 1
        if r["owner"] != wid and overlaps(r, cand):
            foreign = True              # keep scanning: a containing rule may follow
        if r["owner"] == wid and contains(r, cand):
            contained = True
            break                       # containment settles it
    ok = contained or not foreign
    why = "contained in an own rule" if contained else (
        "overlaps another owner's rule" if foreign else "no foreign overlap")
    return ok, "%s: %s (scanned %d, %d cycles)" % (
        "accepted" if ok else "rejected", why, ne, BASE + SCAN * ne)


def request(wid, slot, lo, hi, give_to=None):
    cand = {"lo": lo, "hi": hi}
    ok, text = validate(wid, slot, cand)
    if ok:
        owner = give_to if give_to is not None else RULES.get(slot, {"owner": wid})["owner"]
        RULES[slot] = dict(lo=lo, hi=hi, owner=owner, enabled=True)
    print("WID %d slot %d %#07x-%#07x%s -> %s" % (
        wid, slot, lo, hi, "" if give_to is None else " (owner -> WID %d)" % give_to, text))


if __name__ == "__main__":
    request(0, 1, 0x4000, 0x7FFF)                 # firmware claims the update buffer
    request(0, 2, 0x4000, 0x5FFF, give_to=2)      # ... and delegates half of it to DV
    request(2, 3, 0x4800, 0x4FFF, give_to=3)      # DV sub-delegates 2 KiB to DC
    request(2, 2, 0x4000, 0x6FFF)                 # DV tries to grow its rule
    request(3, 3, 0x4000, 0x4FFF)                 # DC tries to grow its rule
    request(2, 2, 0x4000, 0x47FF)                 # DV shrinks its rule
    request(2, 4, 0xC000, 0xCFFF)                 # DV claims free space
    request(3, 2, 0x4000, 0x47FF)                 # DC touches DV's rule
    print("committed:", {s: "%#x-%#x owner %d" % (r["lo"], r["hi"], r["owner"]) for s, r in sorted(RULES.items())})
```

</details>

Firmware's first rule meets no other and is accepted at once. Its second request creates slot 2 inside slot 1 and hands it to DV; the validation runs with firmware's authority, finds the candidate inside firmware's own slot 1, and accepts. DV does the same one level down for DC. DV's attempt to grow to 0x6FFF stays inside firmware's buffer, yet it is rejected: the candidate overlaps a rule owned by someone else, and no rule DV owns contains the larger range. The same happens to DC. Shrinking is accepted without a scan, a claim on empty space at 0xC000 is accepted after scanning the three enabled rules, and DC's write to DV's slot fails the ownership test before any range is examined. A receiver can only narrow what it holds.

The cycle counts follow the paper's measured formula: a permission or ownership change commits in 9 cycles, one more than the unprotected guard's 8, and a range change costs $9 + N_e$ cycles for $N_e$ enabled rules scanned, at most 17 in their 8-slot prototype. Validation does not remove the race the three-step update also leaves to software: a transfer may still be in flight under the old rules, so software stops the initiators concerned before a handover.

**What it cost.** On the FPGA prototype with 8 rules, the plain guard used 6157 look-up tables and 6537 flip-flops, the ownership-bounded one 6595 and 6617, an increase of 7.1% and 1.2%; at 64 rules the increase was 10.9% and 3.0%. Both complete an access in 2 cycles and run at about 151 and 153 MHz, since the added logic is off the access path. The handover took 876 cycles when DV reconfigured the rules itself, 8381 through the hypervisor and 16304 through the hypervisor and firmware, reductions of 89.5% and 94.6%. These are FPGA figures on one core, useful as ratios rather than absolute sizes.

<Quiz id="q7" />

## What the hardware costs {#costs}

The Transactions on Computers paper built three target-side units into the same SoC around a CVA6 core with a DMA engine, validated them in simulation and on a Genesys 2 FPGA board, and measured latency and area: the draft's generic guard, a modified guard and an [IOPMP](/iopmp-protection-for-bus-initiators#cost).

**Latency.** The measurement used single-beat, word-sized transactions from the DMA engine, counting cycles from the request to the data. Both guard variants added 2 cycles to every transaction in every configuration, because all rules are compared at once and there is no priority to resolve. The IOPMP added 3 cycles when the match was in the requester's first memory domain and one more for each further domain searched, 10 cycles for a match in the eighth. The difference is between a constant and a bound that grows with the configuration (Figure 6).

![A bar chart of added latency in cycles for four columns: the standard guard at 2, the modified guard at 2, the IOPMP best case at 3, and the IOPMP with the match in the eighth memory domain at 10. A dotted line at 2 cycles runs across the chart.](figures/latency.svg)

*Figure 6. Added access latency reported by Cunha et al.; the guard's cost does not depend on the configuration.*

**Area.** With 2 slots the guard used about half the resources of a comparable IOPMP and kept a clear advantage up to about 8 rules; beyond that, area grew roughly linearly with the rule count for all three units. The guard's weak point is the other axis: its permission field is a bitmap, two bits per world in every slot, so with the rules fixed and the number of worlds growing towards 128, its area grows with the world count whether or not a slot is shared. The modified guard replaces the bitmap with up to 8 explicit pairs of WID and permission per slot and becomes cheaper beyond about 46 worlds. On a minimal single-hart SoC a 16-rule guard was about 15% of the area, and the permission redesign saved up to about 5% of the SoC at large rule and world counts. The price is shareability: a slot with explicit pairs serves at most as many worlds as it has pairs; a bitmap slot serves any number.

> [!DEEPER] Going deeper
>
> The modified guard changes four things. An explicit start-and-end address mode, with a second 64-bit register for the end, so that a sparse region needs one slot rather than two TOR slots or wasted NAPOT alignment. A general-read bit at bit 24 of the configuration register for regions every world may read, which recovers some of the lost sharing. The explicit WID-and-permission pairs, up to 8 per slot, in place of the 64-bit bitmap. And a 64-byte slot to hold them. A variant that changes only the permission encoding keeps the standard guard's small baseline and moves the crossover with the standard design from about 46 worlds to about 24; the start-and-end registers are what make the full modification more expensive at small world counts. The authors judge the reduced sharing acceptable for the static, hub-and-spoke layouts of automotive controllers, where most regions belong to one or two worlds.

<Quiz id="q8" />

## A checklist for reading these papers {#checklist}

Six questions decide whether a system-level isolation paper's results carry over to a system of your own.

1. **Who is the initiator, and who says so?** A hart WID set by a more privileged mode, a device identifier wired at integration time, an Arm stream ID, a [supervisor domain identifier](/confidential-vms-tdx-cca-cove#cove) held in an M-mode register, or an IOPMP [request role ID (RRID)](/iopmp-protection-for-bus-initiators#tables) whose origin the specification leaves open. Which software can reassign it?
2. **Where does the check sit?** Target-side units need fewer rules each; initiator-side filtering catches bad traffic early but suits only static systems.
3. **How many identifiers and rules?** Compare with the draft's 32 worlds, the 64 of a 64-bit `mwiddeleg`, and the automotive estimates of 16, 43 and 82.
4. **Is the latency bounded?** Parallel rules give a constant; a search through domains or a table walk gives a bound that depends on the configuration.
5. **Who may reconfigure, and within what bounds?** Lock bits stop change; ownership and containment bound it.
6. **Is an update atomic?** OFF-modify-enable and validate-before-commit both make a single rule change atomic; neither makes a multi-rule transition atomic, and both leave in-flight transactions to software.

## Exercise: a second key store {#exercise}

A second cryptographic engine's 8 KiB key store sits at 0x2000, inside the toy guard's range. A new world, WID 2, may read and write it; firmware (WID 0) may read it; nobody else may touch it, and violations should raise an interrupt but return no bus error. Give `addr`, `perm` and `cfg` for the spare slot 4, and say what a read at 0x2100 by the OS (WID 1) returns.

> [!SOLUTION] Show solution
>
> 1. The address register holds the base shifted right by two with the size encoded in trailing ones. 8 KiB is $2^{13}$ bytes, so $k = 10$ trailing ones, 0x3FF:
>
>    $$
>    \begin{aligned}
>    \texttt{addr} &= (\texttt{0x2000} \gg 2) \mid \texttt{0x3FF}\\
>    &= \texttt{0x800} \mid \texttt{0x3FF} = \texttt{0xBFF}.
>    \end{aligned}
>    $$
>
> 2. The permission bits: WID 2 read and write are bits 4 and 5, WID 0 read is bit 0:
>
>    $$
>    \begin{aligned}
>    \texttt{perm} &= 2^4 + 2^5 + 2^0\\
>    &= 16 + 32 + 1 = 49 = \texttt{0x31}.
>    \end{aligned}
>    $$
>
> 3. NAPOT is A = 3; interrupts on both kinds of violation are IR and IW, bits 10 and 11, and ER and EW stay clear:
>
>    $$
>    \begin{aligned}
>    \texttt{cfg} &= 3 + \texttt{0x400} + \texttt{0x800}\\
>    &= \texttt{0xC03}.
>    \end{aligned}
>    $$
>
> 4. The OS read at 0x2100: slot 4 covers it but `perm` 0x31 has no bit 2, and no other rule covers 0x2000 to 0x3FFF, so the read is denied. ER is clear, so the OS receives zero data with a response that reports success; IR is set, so an interrupt is raised and, if the record is free, `errcause` captures WID 1, a read and `ip`, and `erraddr` holds 0x840, the address shifted right by 2.

The [next chapter](/iopmp-protection-for-bus-initiators#tables) takes the other RISC-V answer apart, the IOPMP, whose RRIDs may be a hart's WID or something the integrator wires in, and whose three tables trade the guard's fixed latency for far more identifiers.

## Sources {#sources}

- WorldGuard Specification, version 0.4, 27 April 2023, a SiFive proposal donated to RISC-V International; developed since as RISC-V Worlds, unratified in December 2026.
- L. Cunha, J. Martins, M. Rodríguez, T. Gomes, S. Pinto et al., "System-Level Isolation for Mixed-Criticality RISC-V SoCs: A 'World' Reality Check", IEEE Transactions on Computers, 2026.
- L. Cunha, J. Martins, M. Rodríguez, T. Gomes et al., "Reconfiguring System-Level Protection Through Bounded Delegation in RISC-V MCUs", arXiv preprint, November 2026.
- S. Pinto, J. Martins, M. Rodríguez, L. Cunha et al., "RISC-V Needs Secure 'Wheels': the MCU Initiator-Side Perspective", arXiv preprint, October 2024.
