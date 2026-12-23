---
title: "IOPMP: A Protection Table for Bus Initiators"
slug: "iopmp-protection-for-bus-initiators"
date: "2026-12-23"
updated: "2026-12-23"
description: "PMP checks only what the hart itself issues. The RISC-V IOPMP is the same kind of rule table placed on the bus, where DMA engines and accelerators cannot avoid it. This chapter teaches its three tables, the check of one transaction step by step, the error record, the locks, the table formats and implementation models, and what a real implementation costs in cycles."
tags: [hardware-security, iopmp, risc-v, dma, memory-isolation, pmp, bus, memory-domain]
series: "Hardware Security"
series_order: 41
teaches: [hws-iopmp-sid-md-entry, hws-iopmp-check-procedure, hws-iopmp-error-reporting, hws-iopmp-config-protection, hws-iopmp-models]
mentions: [hws-world-id-tagging, tor-na4-napot]
prerequisites: [worldguard-and-world-ids]
merged_from: []
---

A hart's PMP table decides what the hart may touch. A DMA engine, a display controller or an accelerator issues its own reads and writes on the interconnect, and none of them passes through any hart's PMP. The [previous chapter](/worldguard-and-world-ids#tag-and-checker) showed one answer: tag every transaction with a World ID and check it at the target. The IOPMP is RISC-V's specification for that target-side table: a PMP for everything on the bus, with the additions a shared table needs, a way to say which initiator each rule applies to, a record of what went wrong, and locks against the software that programs it.

This chapter follows the RISC-V IOPMP Architecture Specification at release v0.9, published in December 2026 as a pre-release whose text is declared frozen pending a ratification vote; a later release may still change details.

**Prerequisites:** [PMP](/riscv-pmp#modes) for the TOR, NA4 and NAPOT encodings, which the IOPMP reuses unchanged, [DMA attacks and IOMMUs](/dma-attacks-and-iommus#core-side) for why a device's accesses need their own check, and [WorldGuard](/worldguard-and-world-ids#tag-and-checker) for tags that travel with a transaction.

## Why a second PMP {#why}

PMP and its [Smepmp extension](/smepmp-machine-mode-lockdown#mseccfg) give a hart a standard way to restrict its own accesses at the physical address layer. The IOPMP specification asks for the same function at system level: a unit that applies access control to every transaction passing through it, whether a hart or a device issued it.

The specification's analogy is that the IOMMU is to the MMU what the IOPMP is to PMP. PMP and the IOPMP keep fixed-size rule tables in registers, so a check takes a bounded number of steps and suits real-time systems; the MMU and IOMMU walk page tables in memory and translate addresses, which buys flexibility at a cost in latency and complexity. The two are complementary: if PMP confines an operating system, that system could still use a device to escape unless an IOPMP checks the device too, and if applications hand buffer descriptors straight to a device, only an IOMMU keeps the device inside the application's address space.

An IOPMP has receiver ports where transactions arrive, requester ports where passing transactions leave, and one control port for programming. It can be a discrete block on the interconnect, a sub-block inside a device, or one small instance in front of each target. It scales up to 65,535 rules in one instance, hence the two-level lookup described next.

## Three tables: RRIDs, memory domains and entries {#tables}

A PMP entry needs no owner, because one hart reads the table. A shared table must say which rules apply to which initiator, and the IOPMP does this with three tables.

**The RRID.** Every transaction reaching a receiver port carries a Request Role ID. Inside the IOPMP it is only an index into the first table; how RRIDs are produced is left open. A receiver port may stamp one fixed RRID on everything it receives, a DMA engine may carry a programmable RRID, integration logic may hardwire one onto a third-party core, or the RRID may be set equal to a hart's World ID from the [previous chapter](/worldguard-and-world-ids#hart-wids). An RRID therefore names a hardware initiator or a group that shares permissions; two channels of one device that need different permissions must carry different RRIDs. An instance supports up to 65,535 RRIDs; the implemented count is `HWCFG1.rrid_num`.

**Entries.** An entry is one rule: a region and its permissions. Entry $i$ has `ENTRY_ADDR(i)`, holding bits 33:2 of the encoded address (an optional `ENTRY_ADDRH(i)` carries bits 65:34), and `ENTRY_CFG(i)` with the bits `r`, `w`, `x` and a two-bit mode `a`: 0 is OFF, 1 is TOR, 2 is NA4 and 3 is NAPOT. The encodings are [PMP's](/riscv-pmp#modes): NA4 holds the address shifted right by two; NAPOT holds the shifted address with its low bits set, and $k$ trailing ones select $2^{k+3}$ bytes; a TOR entry $i$ runs from the address of entry $i-1$ to its own, and entry 0 in TOR mode starts at zero. The permission bits are WARL, so some may be hardwired. Entries are indexed from 0 to `entry_num - 1`; an index beyond the array selects no entry and behaves like OFF.

**Memory domains.** A memory domain, MD for short, groups entries with a shared purpose, for instance one network controller's buffers and registers. In the baseline format an MD is a contiguous sub-array of the entry array. An instance has at most 63 MDs, indexed from 0, and the count is `HWCFG0.md_num`.

**The SRCMD table** maps RRIDs to MDs. For each RRID $s$ the register `SRCMD_EN(s)` holds a lock bit `l` at bit 0 and a bitmap `md` in bits 31:1, so MD $m$ sits at bit $m+1$. `SRCMD_ENH(s)` extends the bitmap to MDs 31 to 62.

**The MDCFG table** maps MDs to entries. Register `MDCFG(m)` holds one number, `t`, the exclusive upper bound of MD $m$'s index range; the lower bound is the `t` of MD $m-1$, and MD 0 starts at 0. The ranges are meant to be non-decreasing, but the specification defines the other case too: an entry belongs to the lowest-indexed MD whose range contains it. With `t` values 30, 10, 40 for MDs 0, 1 and 2, MD 0 owns entries 0 to 29, MD 1 is empty, and MD 2 contributes only entries 30 to 39. The same association is written without overlap as 30, 30, 40. A bound may exceed `entry_num`; indices past the array contribute no rule.

So an RRID reaches MDs through SRCMD (many-to-many) and an MD reaches entries through MDCFG (one-to-many, every entry in at most one MD). Association grants nothing by itself; the permissions live in the entries.

![Three tables drawn left to right. The SRCMD table has two rows: RRID 0 with memory domains 0 and 1 ticked, RRID 1 with memory domains 1 and 2 ticked. The MDCFG table has three rows with upper bounds 2, 4 and 6, so memory domain 0 owns entries 0 and 1, domain 1 owns entries 2 and 3, and domain 2 owns entries 4 and 5. The entry array lists six entries with their regions and permissions. Arrows join each RRID to its domains and each domain to its entries.](figures/three-tables.svg)

*Figure 1. The three tables of the toy configuration used throughout this chapter. An RRID selects memory domains, each memory domain selects a run of entries, and the entries hold the regions and permissions.*

<Quiz id="q1" />

## A toy configuration: two DMA engines, three domains {#config}

A network DMA engine carries RRID 0 and a display DMA engine carries RRID 1. The memory map has a 4 KiB receive buffer at 0x4000, a 4-byte doorbell register at 0x9000, a 256-byte mailbox at 0x5000 and a 64 KiB frame buffer at 0x20000.

- MD 0 is the network engine's private domain: entry 0 is the receive buffer, read and write; entry 1 is the doorbell, write only.
- MD 1 is a shared view: entry 2 is the receive buffer again, read only; entry 3 is the mailbox, read and write.
- MD 2 is the display engine's domain: entry 4 is the frame buffer, read and write; entry 5 is OFF, a spare.

The MDCFG bounds are 2, 4, 6. RRID 0 has MDs 0 and 1, RRID 1 has MDs 1 and 2. The register values follow from the encodings.

- NAPOT addresses. Shifting the buffer address 0x4000 right by two gives 0x1000; a 4 KiB region is $2^{12} = 2^{k+3}$ bytes, so $k = 9$ trailing ones, 0x1FF, and `ENTRY_ADDR` is 0x11FF for the buffer. The mailbox: 0x5000 shifted is 0x1400, 256 bytes give $k = 5$, so 0x141F for the mailbox. The frame buffer: 0x20000 shifted is 0x8000, 64 KiB gives $k = 13$, so 0x9FFF for the frame buffer.
- NA4. The doorbell address 0x9000 shifted right by two is 0x2400 with no size bits.
- `ENTRY_CFG`. The mode sits at bits 4:3, so NAPOT contributes 0x18 and NA4 0x10; `r` is bit 0 and `w` is bit 1. Read-write NAPOT is 0x1B, read-only NAPOT 0x19, write-only NA4 0x12 for the doorbell.
- `SRCMD_EN`. MD $m$ is bit $m+1$. MDs 0 and 1 give bits 1 and 2, the value 0x6; MDs 1 and 2 give bits 2 and 3, the value 0xC for RRID 1.
- `HWCFG1` holds `entry_num` in its upper half and `rrid_num` in its lower half, so 6 entries and 2 RRIDs read as 0x00060002 in all.

```python id="config"
MDCFG = [2, 4, 6]                        # MDCFG(m).t: upper bound, exclusive
SRCMD_EN = {0: 0x6, 1: 0xC}              # bit 0 is the lock, MD m is bit m+1
ENTRY = {                                # i: (ENTRY_ADDR, ENTRY_CFG)
    0: (0x11FF, 0x1B),                   # NAPOT 4 KiB at 0x4000, rw  (RX buffer)
    1: (0x2400, 0x12),                   # NA4 at 0x9000, w only      (doorbell)
    2: (0x11FF, 0x19),                   # NAPOT 4 KiB at 0x4000, r   (RX, read view)
    3: (0x141F, 0x1B),                   # NAPOT 256 B at 0x5000, rw  (mailbox)
    4: (0x9FFF, 0x1B),                   # NAPOT 64 KiB at 0x20000, rw (frame buffer)
    5: (0x0000, 0x00)}                   # OFF
```

![A memory map drawn as a vertical address line with four regions: the receive buffer at 0x4000 to 0x4FFF, the mailbox at 0x5000 to 0x50FF, the doorbell at 0x9000 and the frame buffer at 0x20000 to 0x2FFFF at the top. Beside each region, labels say which entries cover it and what each RRID may do: RRID 0 reads and writes the buffer and writes the doorbell, both RRIDs read and write the mailbox, RRID 1 reads the buffer and reads and writes the frame buffer.](figures/memory-map.svg)

*Figure 2. The toy memory map and what each RRID may do in each region, as the three tables encode it.*

<Quiz id="q2" />

## Checking one transaction {#check}

A transaction arrives with an RRID, a type (read, write or instruction fetch), an address and a length. The IOPMP first asks whether the RRID is legal; which RRIDs are legal is implementation-defined, even below `rrid_num`, and an illegal one fails at once with error type 0x06, unknown RRID. For a legal RRID there are three steps: the SRCMD table gives the MDs of this RRID, the MDCFG table gives their entries, and the entries are compared against the transaction in priority order.

Priority is by entry index, and lower index means higher priority. The matching entry is the one that covers any byte of the transaction, is associated with the RRID, and has the lowest index among those that satisfy both. It then decides alone:

1. If it does not cover all bytes, the type is 0x04, a partial hit on a priority rule, whatever its permission bits say.
2. If it covers all bytes and its bit for the access type is set, the transaction is legal. An atomic memory operation (AMO) needs both `r` and `w`.
3. If it covers all bytes and the bit is clear, the type is 0x01 for a read, 0x02 for a write or AMO, 0x03 for a fetch.

If no entry covers any byte, the type is 0x05 (not hit any rule).

In the toy configuration, RRID 0 writes 4 bytes at 0x4010, inside the buffer. Its MDs are 0 and 1, so entries 0 to 3 apply; entries 0 and 2 both cover the buffer, entry 0 has the lower index and has `w`, so the write is legal. RRID 1 writes the same 4 bytes: its entries are 2 to 5, entry 2 covers all four bytes but lacks `w`, so the result is 0x02 on entry 2, and entry 0 is invisible to this RRID. RRID 1 reads the doorbell at 0x9000: entry 1 is in MD 0, which RRID 1 lacks, and nothing else covers 0x9000, so 0x05 results. RRID 0 reads 8 bytes at 0x9000: entry 1 covers the first four bytes only, so 0x04 on entry 1, and its missing `r` bit was never consulted.

`check` below implements this procedure and returns the error type and the deciding entry's index; `region(i)`, `owner(i)` and `TTYPE` (the byte range of entry $i$, its MD, and the error type per access type) are in the full program.

```python id="check"
def check(rrid, ttype, addr, length):
    """Return (etype, entry index) for one transaction."""
    if rrid not in SRCMD_EN:             # step 0: is the RRID known?
        return 6, None
    mds = SRCMD_EN[rrid] >> 1            # step 1: SRCMD table gives the MDs
    entries = [i for i in sorted(ENTRY)  # step 2: MDCFG table gives the entries
               if owner(i) is not None and (mds >> owner(i)) & 1]
    last = addr + length - 1
    for i in entries:                    # step 3: lowest index wins
        r = region(i)
        if r is None or r[1] < addr or r[0] > last:
            continue                     # OFF, or covers no byte
        if r[0] > addr or r[1] < last:
            return 4, i                  # covers some bytes only
        bit = {"r": 0, "w": 1, "x": 2}[ttype]
        if (ENTRY[i][1] >> bit) & 1:
            return 0, i                  # permitted
        return TTYPE[ttype], i           # matched, permission missing
    return 5, None                       # no entry covers the transaction
```

Eight transactions exercise every baseline error type. The indented record lines belong to the next section.

```text id="model-out"
T1 RRID 0 w 4 B @0x4010 -> etype 0x00 legal (entry 0)
T2 RRID 1 w 4 B @0x4010 -> etype 0x02 illegal write/AMO (entry 2)
   captured: ERR_INFO=0x25 ERR_REQID=0x20001 ERR_REQADDR=0x1004
T3 RRID 1 r 4 B @0x9000 -> etype 0x05 not hit any rule (no entry)
   record held, not captured
T4 RRID 0 r 8 B @0x9000 -> etype 0x04 partial hit (entry 1)
   record held, not captured
T5 RRID 5 r 4 B @0x4010 -> etype 0x06 unknown RRID (no entry)
   record held, not captured
   software acknowledges the record: ERR_INFO.v = 0
T6 RRID 1 w 4 B @0x20100 -> etype 0x00 legal (entry 4)
T7 RRID 0 x 4 B @0x4000 -> etype 0x03 illegal fetch (entry 0)
   captured: ERR_INFO=0x37 ERR_REQID=0x0 ERR_REQADDR=0x1000
T8 RRID 0 r 4 B @0x9000 -> etype 0x01 illegal read (entry 1)
   record held, not captured
owner of each entry: [0, 0, 1, 1, 2, 2]
HWCFG1 = 0x00060002 (entry_num=6, rrid_num=2)
```

T6 is a legal write by the display engine into its frame buffer through entry 4, found in the second of RRID 1's two MDs. T7 is a fetch from the receive buffer, denied because entry 0 has no `x`. T8 is a 4-byte read of the write-only doorbell: this time entry 1 covers every byte, so the permission is consulted and the type is 0x01 instead.

<details><summary>Full program</summary>

```python title="iopmp_model.py"
# iopmp_model.py: a software model of the baseline IOPMP check. It mirrors
# the lookup order of the specification (SRCMD table, then MDCFG table, then
# the entry array in priority order) and the first-violation error record.
# Deterministic: no randomness, no clocks. Addresses are a toy memory map.

MDCFG = [2, 4, 6]                        # MDCFG(m).t: upper bound, exclusive
SRCMD_EN = {0: 0x6, 1: 0xC}              # bit 0 is the lock, MD m is bit m+1
ENTRY = {                                # i: (ENTRY_ADDR, ENTRY_CFG)
    0: (0x11FF, 0x1B),                   # NAPOT 4 KiB at 0x4000, rw  (RX buffer)
    1: (0x2400, 0x12),                   # NA4 at 0x9000, w only      (doorbell)
    2: (0x11FF, 0x19),                   # NAPOT 4 KiB at 0x4000, r   (RX, read view)
    3: (0x141F, 0x1B),                   # NAPOT 256 B at 0x5000, rw  (mailbox)
    4: (0x9FFF, 0x1B),                   # NAPOT 64 KiB at 0x20000, rw (frame buffer)
    5: (0x0000, 0x00)}                   # OFF
ETYPE = {0: "legal", 1: "illegal read", 2: "illegal write/AMO",
         3: "illegal fetch", 4: "partial hit", 5: "not hit any rule",
         6: "unknown RRID"}
TTYPE = {"r": 1, "w": 2, "x": 3}
record = {"v": 0}                        # the error capture record


def region(i):
    """(first byte, last byte) of entry i, or None when it is OFF."""
    addr, cfg = ENTRY[i]
    a = (cfg >> 3) & 3
    if a == 0:
        return None
    if a == 2:                           # NA4
        return addr << 2, (addr << 2) + 3
    k = 0                                # NAPOT: k trailing ones give 2^(k+3) bytes
    while (addr >> k) & 1:
        k += 1
    base = (addr >> k) << (k + 2)
    return base, base + (1 << (k + 3)) - 1


def owner(i):
    """The MD that entry i belongs to: the lowest m whose range holds i."""
    for m in range(len(MDCFG)):
        lo = MDCFG[m - 1] if m else 0
        if lo <= i < MDCFG[m]:
            return m
    return None


def check(rrid, ttype, addr, length):
    """Return (etype, entry index) for one transaction."""
    if rrid not in SRCMD_EN:             # step 0: is the RRID known?
        return 6, None
    mds = SRCMD_EN[rrid] >> 1            # step 1: SRCMD table gives the MDs
    entries = [i for i in sorted(ENTRY)  # step 2: MDCFG table gives the entries
               if owner(i) is not None and (mds >> owner(i)) & 1]
    last = addr + length - 1
    for i in entries:                    # step 3: lowest index wins
        r = region(i)
        if r is None or r[1] < addr or r[0] > last:
            continue                     # OFF, or covers no byte
        if r[0] > addr or r[1] < last:
            return 4, i                  # covers some bytes only
        bit = {"r": 0, "w": 1, "x": 2}[ttype]
        if (ENTRY[i][1] >> bit) & 1:
            return 0, i                  # permitted
        return TTYPE[ttype], i           # matched, permission missing
    return 5, None                       # no entry covers the transaction


def capture(etype, ttype, addr, rrid, eid):
    """The first violation is captured; later ones wait for an acknowledge."""
    if record["v"]:
        return "record held, not captured"
    record.update(v=1, info=1 | (TTYPE[ttype] << 1) | (etype << 4),
                  reqid=((eid if eid is not None else 0xFFFF) << 16) | rrid,
                  reqaddr=addr >> 2)
    return "captured: ERR_INFO=%#x ERR_REQID=%#x ERR_REQADDR=%#x" % (
        record["info"], record["reqid"], record["reqaddr"])


TRANSACTIONS = [(0, "w", 0x4010, 4), (1, "w", 0x4010, 4), (1, "r", 0x9000, 4),
                (0, "r", 0x9000, 8), (5, "r", 0x4010, 4), (1, "w", 0x20100, 4),
                (0, "x", 0x4000, 4), (0, "r", 0x9000, 4)]

for n, (rrid, ttype, addr, length) in enumerate(TRANSACTIONS, 1):
    etype, eid = check(rrid, ttype, addr, length)
    where = "entry %d" % eid if eid is not None else "no entry"
    print("T%d RRID %d %s %d B @%#x -> etype %#04x %s (%s)" % (
        n, rrid, ttype, length, addr, etype, ETYPE[etype], where))
    if etype:
        print("   " + capture(etype, ttype, addr, rrid, eid))
    if n == 5:
        record["v"] = 0                  # software writes 1 to ERR_INFO.v
        print("   software acknowledges the record: ERR_INFO.v = 0")

print("owner of each entry:", [owner(i) for i in sorted(ENTRY)])
print("HWCFG1 = %#010x (entry_num=%d, rrid_num=%d)" % (
    (len(ENTRY) << 16) | len(SRCMD_EN), len(ENTRY), len(SRCMD_EN)))
```

</details>

![A flow chart. Input: RRID, type, address and length. First box: is the RRID legal? No leads to error type 0x06 on the right. Then: SRCMD table gives the memory domains. Then: MDCFG table gives the entries. Then: lowest-indexed entry covering any byte. No such entry leads to 0x05 on the right. Then: covers all bytes? No leads to 0x04 on the right. Then: permission bit set? Yes leads to legal, no leads to 0x01, 0x02 or 0x03 by type.](figures/check-flow.svg)

*Figure 3. The check of one transaction. Every illegal outcome carries an error type that the record in the next section stores.*

<Quiz id="q3" />

## Reporting a violation {#errors}

An illegal transaction produces up to three reactions, configured through `ERR_CFG`. The response to the initiator is by default an implementation-defined error such as a bus error; if the optional bit `rs` is set, the IOPMP instead answers with success and an implementation-defined value, for instance zeros for a read. An interrupt is raised if `ie` is set. And the details go into the error record, if the instance has one (`HWCFG0.no_err_rec` is 1 when it does not).

The record describes the first captured violation and nothing after it until software acknowledges. `ERR_INFO` holds the valid bit `v` at bit 0, the transaction type `ttype` in bits 2:1 (1 read, 2 write or AMO, 3 fetch) and the error type `etype` in bits 7:4. `ERR_REQADDR` holds bits 33:2 of the offending address, `ERR_REQADDRH` bits 65:34. `ERR_REQID` holds the RRID in bits 15:0 and the index of the entry that caught the violation, `eid`, in bits 31:16; `eid` is meaningless for types 0x05 and 0x06, and an implementation that omits it hardwires 0xffff there. The interrupt pending indication is the same bit `v`.

A violation is captured only if the IOPMP raised an interrupt or returned a bus error for it, and only if `v` is 0. While `v` is 1 nothing is updated. The output above shows this: T2 is captured, T3, T4 and T5 are held off, and only after software acknowledges does T7 land in the record. Acknowledging means writing 1 to `v`, a read-write-one-to-clear bit; that clears `v`, re-arms the recorder and drops the interrupt. The captured fields are read-only, so software cannot forge a fault.

For T2 the values follow from the layout. `v` = 1 at bit 0, `ttype` = 2 at bit 1 and `etype` = 2 at bit 4 give

$$
\begin{aligned}
1 + (2 \ll 1) + (2 \ll 4) &= 1 + 4 + 32\\
&= 37 = \text{0x25}.
\end{aligned}
$$

`ERR_REQID` puts entry 2 in the upper half and RRID 1 in the lower half, $(2 \ll 16) + 1 = \text{0x20001}$, and `ERR_REQADDR` is the address shifted right by two, $\text{0x4010} \gg 2 = \text{0x1004}$. For T7, a fetch with `ttype` 3 and `etype` 3, $1 + 6 + 48 = 55 = \text{0x37}$.

Three extensions refine the reporting. Per-entry suppression adds six bits to `ENTRY_CFG` (`sire`, `siwe`, `sixe` for the interrupt, `sere`, `sewe`, `sexe` for the bus error), so a region probed on purpose does not flood the software that handles the interrupt. The multi-faults record adds `ERR_MFR`, a bitmap of RRIDs that faulted while the record was full. The MSI extension delivers the interrupt as a message write.

The registers used so far sit at fixed offsets from the instance's base.

| Offset | Register and fields |
|---|---|
| 0x0008 | `HWCFG0`: `enable` (bit 0), `no_err_rec` (23), `md_num` (29:24), `addrh_en` (30), `tor_en` (31) |
| 0x000C | `HWCFG1`: `rrid_num` (15:0), `entry_num` (31:16) |
| 0x0040 to 0x004C | `MDLCK`, `MDLCKH`, `MDCFGLCK`, `ENTRYLCK`, the locks |
| 0x0060 | `ERR_CFG`: `l` (0), `ie` (1), `rs` (2) |
| 0x0064 to 0x0070 | `ERR_INFO`, `ERR_REQADDR`, `ERR_REQADDRH`, `ERR_REQID`, the error record |
| 0x0800 + 4m | `MDCFG(m)`: `t` (15:0) |
| 0x1000 + 32s | `SRCMD_EN(s)`: `l` (0), `md` (31:1) |
| base + 16i | `ENTRY_ADDR(i)`, `ENTRY_ADDRH(i)`, `ENTRY_CFG(i)` at +0, +4, +8; the base is read from `ENTRYOFFSET` |

`HWCFG0.enable` is write-one-set and sticky: once set, only a reset clears it.

![Bit layouts of four registers, bit 31 on the left. ENTRY_CFG: reserved bits 31:5, a in bits 4:3, x in bit 2, w in bit 1, r in bit 0. ERR_INFO: reserved 31:8, etype in 7:4, reserved bit 3, ttype in 2:1, v in bit 0. ERR_REQID: eid in 31:16, rrid in 15:0. HWCFG1: entry_num in 31:16, rrid_num in 15:0. Below, the T2 values are filled in: ERR_INFO 0x25 and ERR_REQID 0x20001 in hexadecimal.](figures/registers.svg)

*Figure 4. Baseline layouts of the four registers the worked example reads and writes, with the T2 record filled in.*

<Quiz id="q4" />

## Protecting the configuration {#locks}

The IOPMP is programmed through its control port by the secure monitor, the software the specification trusts to manage security. Any unauthorised change to the tables, even partial, is a critical threat: one changed SRCMD bit gives a device a whole domain, and one changed MDCFG bound moves entries between domains. Two things keep the tables honest: the control port must be reachable only by the monitor, and locks make selected parts of the configuration non-programmable until reset, so that even a monitor compromised later cannot undo them. A programmable lock bit resets to 0 and is write-one-set and sticky.

1. **SRCMD table.** `SRCMD_EN(s).l` locks the row of RRID $s$, including `SRCMD_ENH(s)`. `MDLCK.md[m]` locks the association bit of MD $m$ in every row at once (`MDLCKH` for MDs 31 to 62), and `MDLCK.l` locks `MDLCK` itself.
2. **MDCFG table.** `MDCFGLCK.f` is a count: `MDCFG(m)` is locked for every $m < f$. The field accepts only values larger than its current one, so the locked prefix grows and never shrinks, and `MDCFGLCK.l` freezes it. The prefix shape is deliberate: MD $m$'s lower bound is `MDCFG(m-1).t`, so locking `MDCFG(m)` alone would still let an attacker move entries into or out of MD $m$ through the bound below it. Every lower MD must therefore be locked too.
3. **Entry array.** `ENTRYLCK.f` is likewise a count: entries with index $i < f$ are non-programmable, the field only grows, and `ENTRYLCK.l` freezes it.

The entry lock interacts with priority. Within an MD the locked entries should carry the highest priorities, because a programmable entry with a lower index overrides a locked one for every byte they share. In the toy configuration, locking entry 2 (the read-only view of the receive buffer) protects nothing for RRID 0, whose entry 0 covers the same bytes with write permission and is consulted first. Setting `ENTRYLCK.f` to 3 locks entries 0 to 2 and closes that route.

Any lock may be prelocked, in force right after reset, by hardwiring or read-only memory; a non-zero reset value of `MDCFGLCK.f` or `ENTRYLCK.f` reports the prelocked prefix. The specification's recipe for protecting a component's own control registers from the monitor: put them in an MD associated with the RRIDs that may program the component, add a higher-priority MD covering the same registers with no permission, associate it with every other RRID, and lock both associations with `MDLCK`.

A TOR entry at the start of an MD takes its lower bound from the last entry of the previous MD, which another domain owns, so reprogramming that entry silently moves the region; the specification advises against TOR there. And the error record has no lock, by design, since software clears it at run time.

**Problem.** The monitor wants to freeze the bounds of MD 2 in the toy configuration while keeping MD 1 adjustable. Which value of `MDCFGLCK.f` does it need, and what does that value freeze?

> [!SOLUTION] Show solution
>
> 1. `MDCFG(m)` is locked for every $m < f$. Freezing `MDCFG(2)` needs $2 < f$, so $f \ge 3$.
> 2. With $f = 3$ the registers `MDCFG(0)`, `MDCFG(1)` and `MDCFG(2)` are all locked, so MD 1 is frozen as well. The requirement cannot be met: a locked MD needs every lower MD locked, because MD 2's lower bound is `MDCFG(1).t`.
> 3. If MD 1 must stay adjustable, the monitor should give the fixed domain the lowest index when it plans the layout, so that the locked prefix covers it and nothing else.

<Quiz id="q5" />

## Changing the tables while traffic flows {#stall}

Most updates need several register writes, and a transaction checked between two of them sees a table nobody intended. The specification's atomicity requirement says that during an update every transaction must be checked either before any change or after all of them. The cheapest way to meet it needs no extension: the monitor prepares a fresh MD with its entries while no RRID is associated with it, then switches an RRID over by writing its `SRCMD_EN` row once. This breaks with more than 31 MDs and a 32-bit control port, because the row then takes two writes.

The safe-runtime-configuration extension (`HWCFG2.stall_en`) handles the general case in three steps: stall the transactions the update may affect, update, resume. The stalling decision cannot consult the tables being edited, so it is made from the RRID alone through an abstract per-RRID bit `rrid_stall`. Writing `MDSTALL` sets these bits from a snapshot of the SRCMD table taken at that moment: with `exempt` written as 0, every RRID associated with a selected MD is stalled; with `exempt` written as 1, every RRID associated with no selected MD is stalled. In the toy configuration, selecting MD 1 with `exempt` 0 stalls both engines, since both have MD 1; selecting MD 2 stalls only RRID 1; selecting MD 2 with `exempt` 1 stalls only RRID 0. Later edits to the SRCMD table change nothing about who is stalled, because the snapshot was taken first.

`RRIDSCP` adjusts the set one RRID at a time (`op` 1 sets a bit, 2 clears it, 0 queries it), and `MDSTALL.is_busy` tells software when the stall has taken effect. Resuming is a write of 0 to `MDSTALLH` and then to `MDSTALL`. An implementation with no room to hold stalled transactions may fault them instead, with error type 0x07, if `ERR_CFG.stall_violation_en` was set beforehand; this also avoids a deadlock in which the monitor's own register writes queue behind stalled traffic. The specification's example of selectivity is a display controller that must keep fetching its frame buffer: `exempt` is written as 1 with only the frame buffer's MD selected.

## Extensions that change the check {#extensions}

**Secondary permission setting (SPS).** In the baseline, two RRIDs that need different rights to the same region need two entries, as entries 0 and 2 show. With SPS (`HWCFG2.sps_en`), each SRCMD row gains `SRCMD_R(s)`, `SRCMD_W(s)` and `SRCMD_X(s)`, one bit per MD, and a transaction is legal only if both the matching entry and the RRID's SPS bits for that MD permit it. SPS can only take rights away, so several RRIDs can share one read-write entry with different effective rights.

**Non-priority entries.** A large array of priority entries is expensive: the logic that finds the lowest covering index deepens with every entry, and a cached hit is worthless because a higher-priority entry may override it. With `HWCFG2.non_prio_en` set, entries with index at or above `HWCFG2.prio_entry` are non-priority: they share the lowest priority, so their matching can be parallel and cached. A non-priority entry matches only if it covers all bytes, so there is no partial-hit error; if any matching non-priority entry permits the access the transaction is legal; otherwise the type is 0x01, 0x02 or 0x03, and `eid` may name any matching entry. The specification recommends a mix: a few locked priority entries for the regions that must survive a compromise, non-priority entries for the bulk.

Three bits in `HWCFG3` simplify instances in front of particular targets: `xinr` treats fetches as reads, `no_x` denies every fetch and `no_w` denies every write, both reported as 0x05, so the corresponding permission bits need not exist. `HWCFG3.rrid_transl` supports cascading: an IOPMP at a subsystem boundary re-tags the transactions it passes with one subsystem-level RRID, so an outer IOPMP holds rules per subsystem instead of per device.

<Quiz id="q6" />

## Table formats and implementation models {#models}

The baseline tables are the most flexible and the most expensive. The specification's application note defines reduced formats for each table, read from `HWCFG3`, and names the five combinations.

The SRCMD table has three formats. Format 0 is the baseline bitmap per RRID. Format 1, the exclusive format, has no table: RRID $i$ is associated with MD $i$ and nothing else, for up to 63 RRIDs, so a shared region needs a duplicate entry in every domain that uses it, and SPS is unavailable. Format 2, the MD-indexed format, flips the table: `SRCMD_PERM(m)` holds two bits per RRID for MD $m$, read at bit $2s$ and write at bit $2s+1$ for RRIDs 0 to 15, and `SRCMD_PERMH(m)` does the same for RRIDs 16 to 31, with fetch treated as read. It eases porting of software that thinks in resources rather than requesters, and it combines with the entry differently from SPS: a transaction is legal if either the `SRCMD_PERM` bits or the entry permit it.

The MDCFG table also has three formats. Format 0 is the table. Formats 1 and 2 remove it: every MD has exactly $k$ entry indices, $k = \text{md\_entry\_num} + 1$, and MD $m$ owns indices $mk$ to $mk + k - 1$ by arithmetic alone. In format 1, $k$ is hardwired; in format 2 it is programmable until `HWCFG0.enable` is set. Removing the table removes a dependent lookup from the check; $k \cdot \text{md\_num}$ may exceed `entry_num`, the surplus indices matching nothing. With $k = 1$ every MD is one entry and software can ignore domains.

The two numbers after each name are the SRCMD and MDCFG formats.

- Full (SRCMD format 0, MDCFG format 0): both tables; every extension.
- Rapid-k (0, 1): full sharing; a fixed $k$ entries per MD; predictable latency.
- Dynamic-k (0, 2): as Rapid-k with $k$ chosen at boot.
- Isolation (1, 0): no SRCMD table; RRID $i$ is MD $i$; no SPS.
- Compact-k (1, 1): neither table; entry index is RRID $\times k$ plus offset; smallest area.

Beyond 63 MDs the application note suggests several instances in parallel, routed by address or by RRID. The program below prints the index arithmetic of the reduced models and the overlap rule of the full table.

```python title="kmodel.py"
# kmodel.py: where an entry index lives under each table format.
# Full model: the MDCFG table decides, lowest-indexed MD wins an overlap.
# Rapid-k and Compact-k: no table, MD m owns entries m*k .. m*k+k-1.

def owners(mdcfg):
    top = max(mdcfg)
    table = {}
    for i in range(top):
        for m, t in enumerate(mdcfg):
            lo = mdcfg[m - 1] if m else 0
            if lo <= i < t:
                table[i] = m
                break
    return table

for mdcfg in ([30, 10, 40], [30, 30, 40]):
    own = owners(mdcfg)
    for m in range(len(mdcfg)):
        mine = [i for i in own if own[i] == m]
        span = "%d..%d" % (min(mine), max(mine)) if mine else "none"
        print("MDCFG %s: MD %d owns entries %s" % (mdcfg, m, span))

k = 4                                    # Rapid-4: md_entry_num = 3
for m in range(3):
    print("Rapid-%d: MD %d has entries %d..%d" % (k, m, m * k, m * k + k - 1))
print("Compact-%d: RRID 2 is MD 2, entry index for offset 2 is %d" % (k, 2 * k + 2))
```

```text id="kmodel-out"
MDCFG [30, 10, 40]: MD 0 owns entries 0..29
MDCFG [30, 10, 40]: MD 1 owns entries none
MDCFG [30, 10, 40]: MD 2 owns entries 30..39
MDCFG [30, 30, 40]: MD 0 owns entries 0..29
MDCFG [30, 30, 40]: MD 1 owns entries none
MDCFG [30, 30, 40]: MD 2 owns entries 30..39
Rapid-4: MD 0 has entries 0..3
Rapid-4: MD 1 has entries 4..7
Rapid-4: MD 2 has entries 8..11
Compact-4: RRID 2 is MD 2, entry index for offset 2 is 10
```

![A two-by-two grid. Columns are the MDCFG format: table, or fixed k per domain. Rows are the SRCMD format: bitmap per RRID, or RRID i equals domain i. Cells: Full model at bitmap and table; Rapid-k at bitmap and fixed k, with Dynamic-k noted as the programmable variant; Isolation at exclusive and table; Compact-k at exclusive and fixed k. Each cell lists what the model keeps and what it drops.](figures/models.svg)

*Figure 5. The five implementation models as combinations of the SRCMD and MDCFG table formats.*

<Quiz id="q7" />

## What an implementation costs {#cost}

In 2026 Cunha, Martins, Rodríguez, Gomes, Pinto and colleagues from Infineon published a comparison of target-side protection units for mixed-criticality RISC-V systems in IEEE Transactions on Computers. They built an IOPMP and two variants of the Worlds rule unit (the [generic guard](/worldguard-and-world-ids#slots) of the previous chapter) into a SoC around the CVA6 core with a DMA engine, validated them in Verilator simulation and on a Genesys 2 FPGA board, and measured latency and area. Their IOPMP is the Rapid-k model, SRCMD format 0 with MDCFG format 1: the tables are treated as static at run time, formats 1 and 2 check identically, and SRCMD format 1 was rejected because it cannot share domains.

The design is a two-stage pipeline. The first stage selects the entry indices of one MD of the transaction's RRID; the second compares the transaction against those entries in parallel, one comparator per entry. If nothing in that MD covers the address and the RRID has further MDs, the second stage runs again for the next MD, one MD per cycle, until a match is found or the MDs run out. The comparators therefore number the entries of one MD rather than of the whole array, at the price of a latency that depends on where the match is.

The measurements used single-beat, word-sized DMA transactions, counting cycles from request to data. The Worlds units [added a fixed 2 cycles](/worldguard-and-world-ids#costs). The IOPMP added 3 cycles in the best case, a match in the RRID's first MD, and one more for each further MD searched: a match in the $n$-th MD costs

$$
L(n) = 3 + (n - 1) = n + 2 \text{ cycles},
$$

so a match in the eighth MD costs 10 cycles, the worst case the paper reports. In the toy configuration, T6 matched in the second of RRID 1's MDs and would cost 4 cycles, T1 would cost 3. The authors advise placing the most used rules in the lowest-indexed MDs; their broader point is that a configuration-dependent latency widens the worst-case execution time that real-time analysis must bound, which the Worlds units avoid with a flat rule structure.

Area scaled roughly linearly with the number of rules for all three units, slightly more than linearly for the IOPMP. With the rules fixed and the number of initiator identities growing, the IOPMP scaled worst in look-up tables and flip-flops: the specification requires at least one extra 8-byte register per RRID, the SRCMD row. With two rules, [the Worlds units needed about half the resources of a comparable IOPMP](/worldguard-and-world-ids#costs), and they kept a clear area advantage up to about eight rules.

Regions are decoded into start and end form at configuration time, so there is a window in which the programmed and the active rules differ; the stall extension exists for this, and the paper's IP does not implement it. The paper also stresses what the specification says: how RRIDs are produced and propagated is outside it, so an IOPMP alone is the target-side half of isolation; the [previous chapter](/worldguard-and-world-ids#hart-wids) is the other half.

![A bar chart of added latency in cycles against the position n of the matching memory domain, from 1 to 8. The bars rise from 3 at n equal to 1 to 10 at n equal to 8, one cycle per step. A horizontal reference line at 2 cycles marks the Worlds unit's fixed cost.](figures/latency.svg)

*Figure 6. Added latency of the IOPMP implementation of Cunha et al. as a function of where the match is found, from their reported best case and per-domain cost; the flat line is the Worlds unit they compare against.*

<Quiz id="q8" />

## Exercise: a third engine {#exercise}

A cryptographic accelerator joins the toy system with RRID 2. It must read the mailbox and read and write the frame buffer, and nothing else. Change as little as possible, state the new `SRCMD_EN(2)`, say what `HWCFG1` must at least report, and decide what happens when the accelerator writes 4 bytes to the mailbox at 0x5000, its first word. Does the display engine's view of the mailbox change?

> [!SOLUTION] Show solution
>
> 1. MD 1 would give the accelerator the mailbox with read and write through entry 3, which is too much, so it needs an entry of its own. MD 2 has the spare entry 5. Program it as the mailbox, read only: `ENTRY_ADDR(5)` = 0x141F and `ENTRY_CFG(5)` = 0x19, read only.
> 2. Associate RRID 2 with MD 2 only. MD 2 is bit 3, so `SRCMD_EN(2)` = 0x8 for the new row.
> 3. `HWCFG1` is read-only hardware configuration, so software cannot change it: the instance must have been built with at least 3 RRIDs and 6 entries, and an instance with exactly those counts reads 0x00060003 in that register.
> 4. The accelerator's write to 0x5000: its only MD is MD 2, entries 4 and 5; entry 5 covers all 4 bytes and lacks `w`, so the result is type 0x02 with `eid` 5.
> 5. The display engine has MDs 1 and 2. For its mailbox accesses entries 3 and 5 both cover the bytes, and entry 3 has the lower index, so it keeps read and write. Entry 5 changes nothing for RRID 1.

The [next chapter](/memory-isolation-interview-questions#bus) collects Part V into interview questions; the three tables, the partial-hit rule, the lock prefix and the latency formula appear in several of them.

## Sources {#sources}

- RISC-V IOPMP Task Group, RISC-V IOPMP Architecture Specification, version v0.9, RISC-V International, December 2026 (pre-release).
- L. Cunha, J. Martins, M. Rodríguez, T. Gomes, S. Pinto, U. Moslehner, K. Dieffenbach, G. Farrall, K. Nuernberger and T. Roecker, "System-Level Isolation for Mixed-Criticality RISC-V SoCs: A 'World' Reality Check", IEEE Transactions on Computers, 2026.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, for the PMP address-matching modes.
