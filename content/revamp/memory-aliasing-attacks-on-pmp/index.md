---
title: "Memory Aliasing Attacks on PMP: When Two Physical Addresses Reach the Same Cell"
slug: "memory-aliasing-attacks-on-pmp"
date: "2026-12-23"
updated: "2026-12-23"
description: "PMP protects a range of physical addresses, but which memory cells those addresses reach is decided by the memory controller, not by the hart. This chapter explains aliasing with a toy memory controller, folds in the published attack that broke Keystone enclaves and attestation on a RISC-V workstation board, and prices each defence."
tags: [hardware-security, risc-v, pmp, memory-aliasing, dram, isolation, firmware]
series: "Hardware Security"
series_order: 34
teaches: [hws-memory-aliasing, hws-unchecked-address-bits, hws-aliasing-attack-steps, hws-aliasing-defences]
mentions: [hws-dram-address-mapping-functions, hws-pmp-partial-match-rule]
prerequisites: [lab-pmp-checker-in-systemverilog, tlbs-prefetchers-and-dram-as-shared-state]
merged_from: []
---

Physical memory protection is a decision about a number: the hart compares the physical address of each access against a small table of regions and grants or denies it ([priority and partial matches](/pmp-as-a-security-boundary#rules), and the unit this series built in [the SystemVerilog lab](/lab-pmp-checker-in-systemverilog#what-it-decides)). The decision is only as good as that number's honesty. What the address reaches is decided further down, by the memory controller, and if the controller folds two different addresses onto the same DRAM cells, one of the two lands outside every region that protects the other. In 2026 Louka, De Meulemeester, Keuchel, Verbauwhede and Van Bulck showed that this is not a toy concern: they published "Physical Memory Please: Practical Memory-Aliasing Attacks on RISC-V PMP" at the Microarchitecture Security Conference, demonstrating that a memory module that misreports its size defeats PMP isolation, leaks Keystone enclaves, and extracts the key that signs attestation reports.

This chapter builds the attack from the address bits upward, runs it step by step on a toy memory controller, folds in the published results with their numbers, and then prices each defence. The [previous chapter](/tlbs-prefetchers-and-dram-as-shared-state#dram) laid out the DRAM internals and [how address mapping functions work](/tlbs-prefetchers-and-dram-as-shared-state#mapping); [the Smepmp chapter](/smepmp-machine-mode-lockdown) already warned in passing that a second address for the same bytes needs its own rule.

## From physical address to DRAM cell {#phys-to-cell}

Between the hart and the memory chips sits the memory controller. It turns each physical address into the coordinates the DRAM understands, the channel, rank, bank, row and column of [the DRAM organisation chapter](/tlbs-prefetchers-and-dram-as-shared-state#dram). A controller uses exactly the address bits its mapping function names, and two things can make it use them wrongly. First, a board whose DRAM is smaller than its address space simply has nothing for some high bits to select, and a controller that does not check them drops them. Second, many controllers fold bits together with XOR, so that a bit meant for one coordinate also steers another; the chips then never see that bit alone.

Take a friendly system: a 32-bit physical address space, which can name $2^{32}$ bytes (4 GiB), and 1 GiB of actual DRAM, which needs only the low 30 address bits. A controller that drops bits 31 and 30 maps every cell to $2^{2} = 4$ addresses, one for each combination of the two ignored bits. Flipping either ignored bit, or both, leaves the cell the same; the four addresses are *aliases* of each other. A second variant folds bit 30 into bit 12 of the row address instead of dropping it plainly, which is what the XOR folding in real desktop controllers does: the chip sees the XOR of the two bits, so an address, and the address reached by flipping bits 30 and 12 together, hit the same cell, while flipping either bit alone does not.

Folding exists for a performance reason. A controller that mapped high address bits straight onto the chip's bank and row lines would pile sequential accesses into the same bank too often, so real controllers XOR bits to spread rows across banks and channels. The effect on a protection unit is the same as dropping the bits: addresses that differ only across a folded set reach one cell. On the model of this chapter the base address 0x20000000 and the address built by flipping its bits 30 and 12 together decode to the same word, while flipping either bit alone decodes somewhere else, and the discovery program later in this chapter measures exactly that.

Which bits a real controller uses is settled at boot from what the memory modules report. A pluggable DDR module carries a small EEPROM, the Serial Presence Detect chip, that stores the module's size, and the firmware programs the controller from it. De Meulemeester, Wilke, Oswald, Eisenbarth, Verbauwhede and Van Bulck introduced BadRAM at the IEEE Symposium on Security and Privacy in 2025, which edits that size field: a module that reports twice its real capacity makes the controller drive an address line that no chip listens to, and the extra half of the address space folds back onto the real cells. Every address then has a ghost twin that differs in exactly the ignored line.

![Two strips of the same 32-bit address, bit 31 down to bit 0. The top strip is labelled what PMP compares: every bit participates in the region comparison. The bottom strip is labelled what the toy controller decodes: bits 31 and 30 are crossed out and shaded, bits 29 down to 0 reach the DRAM, and a note says the folded variant XORs bit 30 into bit 12 before the chips see it. Four addresses under the strips, 0x10000000, 0x50000000, 0x90000000 and 0xd0000000, all point at the same cell because they differ only in the dropped bits 31 and 30.](figures/bits.svg)

*Figure 1. The check and the decode see different addresses. PMP compares all 32 bits; the controller keeps 30 of them, so four addresses reach one cell.*

<Quiz id="q1" />

## Why PMP does not see it {#why-pmp-blind}

The RISC-V privileged specification defines PMP over *physical addresses*. On every access whose effective privilege is S or U, the hart checks the physical address it computed against the entries, and the lowest entry that touches any byte decides ([the full rules](/pmp-as-a-security-boundary#rules)). Nothing in that check asks what the address means downstream. The unit from [the lab chapter](/lab-pmp-checker-in-systemverilog#what-it-decides) is faithful to this: it compares the address as issued against region intervals and emits allow or deny, and no amount of testing that logic changes the fact that the address may not name the cell it seems to.

The platform's table is what turns this into a hole. Firmware nearly always installs two kinds of entry: entries that deny access to M-mode-owned memory, and a final catch-all that grants the operating system everything else, which is the entire DRAM range as the controller was told to believe in it. On the toy of this chapter the firmware region occupies 1 MiB starting at 0x10000000 and the catch-all covers the whole 4 GiB space. An S-mode store to the firmware region itself matches the protecting entry and is denied. A store to the alias, which differs only in dropped bits 31 and 30, sits outside that entry's range, matches the catch-all inside its range, and is allowed; the bytes the store changes are the same DRAM cells. The alias *is* in the granted range, so the no-match rule, under which S and U mode fail when no entry matches, never fires. Keeping the catch-all narrow, to the memory that really exists, restores the rule's protection, and the asymmetry of that rule is worth pausing on: an S-mode or U-mode access that matches no entry fails only while there is at least one entry and none matches, so a platform whose table never grants the ghost range stops the attack with no extra hardware, because every alias address then falls under deny-by-default. The published board's catch-all granted everything the module claimed to be, ghost range included, which is exactly the generous table the attack relies on. An M-mode access that matches no entry succeeds, which is why the ghost region also exposes the machine-mode firmware once the operating system knows the mask.

The physical memory attributes, or PMAs, are the second address-based check the specification runs in parallel with PMP. The platform's PMA map records, for every region of the physical space, what kind of memory lives there, and a range with no memory behind it is simply not accessible; an access to it traps. The specification's vocabulary has a slot for this: such a range is an I/O region that permits nothing, and a precisely trapped PMA violation surfaces as an access fault on every access, beside the PMP decision. A truthful PMA map closes the aliasing hole without any PMP entry, because the alias addresses lie in a range the map marks as having no memory. The catch is written into the word truthful: both the PMP table and the PMA map are configured from the same platform description, and on boards with pluggable modules that description arrives in the SPD, the very chip the attack edits.

![Left: a physical address space drawn as a column from 0xffffffff at the top down to 0x00000000 at the bottom. A 1 MiB region starting at 0x10000000 near the bottom is shaded and labelled entry 0: 1 MiB; the rest of the column is labelled the catch-all entry, R W X for S and U mode. The word cell 0x10000000 on the right holds the value 0xcaf3, and after the store it holds 0xbeef; an arrow from the top of the column, labelled store 0xbeef via 0xd0000000, allowed by entry 1, points at the same cell; an arrow from the protected region is labelled direct store, denied by entry 0. A caption notes that 0xd0000000 matches the catch-all while the protecting entry covers only the region at 0x10000000, and nothing else.](figures/alias-pair.svg)

*Figure 2. One protected word, two addresses. The store through the alias is checked against the catch-all and allowed, and the protected word changes.*

The famous hardening reflexes do not help, which is why the attack is a distinct bug class. Locking the protecting entry, for example, freezes its configuration and binds M-mode to its bits, but says nothing about a different address that reaches the same cells, and the store above went through the catch-all anyway. Locking every entry changes nothing for the same reason.

<Quiz id="q2" />

## The published work: Physical Memory Please {#published}

Louka, De Meulemeester, Keuchel, Verbauwhede and Van Bulck brought the BadRAM primitive to RISC-V and evaluated it against PMP-based isolation on real hardware. Their target was the Milk-V Pioneer, a workstation board built around Sophon's SG2042, a server-class chip with 64 out-of-order C920 cores at 2 GHz and support for up to 128 GB of DDR4. They fitted it with a single 32 GB DDR4 module and rewrote the module's SPD so that it reported 64 GB, which took effect after a reboot. The board's PMP implements 8 entries with a 2048-byte grain.

The threat model matches the TEE setting. Every part of the software stack outside the enclave, up to and including the Linux kernel in S-mode, is untrusted; all M-mode code is trusted. The attacker needs one of three ways into the memory topology: an SPD that software can rewrite, influence over the firmware that programs the controller at boot, or one-time physical access. On the Pioneer the bus to the SPD is exposed to software and nothing write-protects it, so a kernel-level attacker performs the entire attack from software.

The firmware the attack reached is the standard RISC-V stack. The board's zero-stage boot loader starts the machine; OpenSBI runs in M-mode as the system firmware and keeps S-mode out of its own memory with PMP entries; and Keystone's security monitor, which the authors built into a fork of that OpenSBI, protects itself and each enclave the same way. The primitive is symmetric: the ghost range accepts stores as well as loads, so the untrusted kernel can overwrite enclave memory, and it can also read machine-mode firmware, because an alias of a protected M-mode region is covered by no protecting entry at all.

The attacker first learns which address bits the controller ignores, because the alias mask is platform-specific and undocumented. The authors ported BadRAM's discovery method: write marker values through one address and read candidate addresses until a marker shows up somewhere it should not. On the Pioneer this located the alias mask 0x800000000, the most significant physical address bit, $2^{35}$ bytes, exactly the 32 GiB the module really holds. The result matches earlier reverse engineering of the SG2042 that found a plain one-to-one mapping rather than the XOR functions of desktop platforms, which the attack happens to simplify.

The evaluation ran Keystone, the RISC-V enclave framework whose M-mode security monitor isolates each enclave behind its own PMP entry ([recap](/pmp-as-a-security-boundary#monitor)), and the authors ported it to the Pioneer, adding secure boot and attestation, because the framework did not run on that board before. Their port keeps the framework's entry economy: one entry for the monitor's own memory, one per active enclave, and a final catch-all for the untrusted operating system. With the alias mask known, leaking an enclave is arithmetic: the aliased base address is the enclave's base XOR the mask, and that range, which maps onto the enclave's own cells, is covered by no protecting entry. The untrusted kernel reads and writes enclave memory through it; because Keystone does not encrypt memory, the leak is plaintext. The direct addresses remain denied by PMP.

The end-to-end demonstration went further up the TEE stack, into remote attestation. A Keystone attestation report carries the enclave's measurement, the verifier's nonce, and a signature made with the security monitor's private key, alongside the monitor's public credentials. The authors scanned DRAM page by page through the alias primitive, searching for the page holding the monitor's credentials, and the private key lies 64 bytes before the public key in that page. With the key, the untrusted host forges reports for enclaves of its choosing, and the verifier accepts them. One scan is a one-time cost, and the key then answers every future report.

The paper's defence is a pair of boot-time routines that check the memory topology before anything trusts it. The linear one writes an address-derived marker into the first 8 bytes of every 4 KiB page and reads the whole space back, detecting any page overwritten through an alias; it needs no knowledge of the mapping and costs $O(d \cdot N)$ for $d$ modules of size $N$. The optimized one writes a single marker at a base address and re-reads it with one address bit flipped at a time, for the bits above the 64-byte line, which is enough because BadRAM aliases differ only in unused address lines; it costs $O(d \log N)$ and assumes the mapping is that simple. The authors measured both in the board's zero-stage boot loader, in cycles, and the next section puts numbers and prices on them.

<Quiz id="q3" />

## A worked example on a toy system {#toy}

The rest of the chapter runs on a small Python model of an imaginary SoC, in the style of the [Spectre chapter](/spectre-bounds-check-bypass#simulated). Its assumptions in one sentence: a hart that issues 32-bit physical addresses, 1 GiB of DRAM kept as 4-byte words, a controller that either drops address bits 31 and 30 or drops bit 31 and folds bit 30 into bit 12, and a two-entry PMP table (the protected region, then the catch-all). The attack program configures the table, stores a protected word, and tries the direct address and its alias:

```python title="attack.py"
from alias_model import *

# the table the platform's firmware installs: the protected region, then the catch-all
entries = [
    (FIRMWARE, FW_SIZE, P_DENY, False, 'firmware'),   # nothing for S/U
    (0, SPACE, P_ALL, False, 'catch-all'),            # the whole space for the OS
]
mem = Mem()
ALIAS = FIRMWARE ^ ((1 << 30) | (1 << 31))       # differs in both dropped bits, same cells

def acc(mode, op, addr, show_value=False, do=None):
    ok, name, note = pmp(entries, addr, 4, op, mode)
    if ok and do is not None:
        mem.store(addr, do)
    bits = ' -> 0x%x' % mem.load(addr) if show_value else ''
    print('%s %s at 0x%08x: %s, %s%s' % (mode, op, addr, name, note, bits))

print('firmware entry: NAPOT 0x%08x (S/U: nothing, M: passes)' % FIRMWARE)
print('catch-all entry: NAPOT over the whole space (S/U: R W X)')
mem.store(FIRMWARE, WORD)
acc('M', 'r', FIRMWARE, True)                    # the protected word, read by firmware
acc('S', 'w', FIRMWARE)                          # the direct address: PMP refuses
acc('S', 'w', ALIAS, do=EVIL)                    # the alias: no protecting region matches
acc('M', 'r', FIRMWARE, True)                    # the protected word has changed
print('cell of 0x%08x: 0x%08x' % (FIRMWARE, mem.index(FIRMWARE) << 2))
print('cell of 0x%08x: 0x%08x' % (ALIAS, mem.index(ALIAS) << 2))
```

```text output-of="attack"
firmware entry: NAPOT 0x10000000 (S/U: nothing, M: passes)
catch-all entry: NAPOT over the whole space (S/U: R W X)
M r at 0x10000000: firmware, M-mode passes (L = 0) -> 0xcaf3
S w at 0x10000000: firmware, denied
S w at 0xd0000000: catch-all, allowed
M r at 0x10000000: firmware, M-mode passes (L = 0) -> 0xbeef
cell of 0x10000000: 0x10000000
cell of 0xd0000000: 0x10000000
```

Read the middle lines as the three steps of the attack. The firmware word holds 0xcaf3, and the direct store is denied by the protecting entry. The alias store at 0xd0000000, which differs from 0x10000000 in dropped bits 31 and 30, matches only the catch-all and is allowed, so the store executes. The next read of the protected address returns 0xbeef: the PMP decision was correct on every line, and the protected word changed anyway. The last two lines show why: both addresses decode to cell 0x10000000, the two dropped bits gone. The full model, with the decode, the check and the discovery tools, is about 100 lines.

<details><summary>Full model</summary>

```python id="alias-model"
"""A toy SoC memory system for the aliasing chapter. It is a simulation and models no real processor.

The hart issues 32-bit physical addresses, and the board holds 1 GiB of DRAM. The toy memory
controller decodes each address to the 4-byte word it reaches. In the linear variant it drops
address bits 31 and 30, so four addresses reach every word. In the fold variant it drops bit 31
and XOR-folds bit 30 into address bit 12 of the chip-side index, the way some real controllers
scramble row or bank bits. A small PMP checker decides loads and stores against a list of
regions: the firmware region (no permissions for S or U mode, M mode passes while unlocked) and
a catch-all entry that grants the whole space to S and U mode, which is the part of the table
the attack walks through.
"""

ADDR_BITS = 32
SPACE = 1 << ADDR_BITS              # 4 GiB of physical address space
RAM_WORDS = 1 << 28                 # 1 GiB of DRAM, kept as 4-byte words
FIRMWARE = 0x10000000               # base of the protected 1 MiB firmware region
FW_SIZE = 1 << 20                   # 1 MiB
WORD = 0xCAF3                       # the protected word's starting value
EVIL = 0xBEEF                       # the value the attacker stores
FOLD_BIT = 12                       # the fold variant XORs address bit 30 into this low bit
MARK = 0x10101010                   # the 4-byte probe marker, written twice for an 8-byte region
PAGE = 4096                         # the marker scan works page by page
PROBE_BASE = 0x20000000             # the bit-probe starting address
P_DENY = {'r': False, 'w': False, 'x': False}
P_ALL = {'r': True, 'w': True, 'x': True}


class Mem:
    """1 GiB of DRAM as 4-byte words, plus the chip-view decode of the toy controller."""

    def __init__(self, fold=False):
        self.cells = {}              # word index -> value; absent words read as 0
        self.fold = fold

    def index(self, addr):
        """The word a byte address reaches. Bits 31:30 are dropped; in the fold variant
        address bit 30 is XORed into address bit 12 first, so the chip never sees it alone."""
        a = addr & (RAM_WORDS * 4 - 1)
        if self.fold:
            a ^= ((addr >> 30) & 1) << FOLD_BIT
        return a >> 2

    def load(self, addr):
        return self.cells.get(self.index(addr), 0)

    def store(self, addr, value):
        self.cells[self.index(addr)] = value


def napot(base, size):
    """The NAPOT encoding of (base, size): the address shifted right by two with the
    size's trailing-ones pattern in the low bits."""
    return (base >> 2) | ((size >> 2) - 1)


def probe(mem, base, bits):
    """Write the marker at base and read it back at base with the given bits flipped."""
    mem.store(base, MARK)
    mem.store(base + 4, MARK)
    other = base
    for i in bits:
        other ^= 1 << i
    return mem.load(other) == MARK and mem.load(other + 4) == MARK


def bit_probe(fold):
    """Single-bit probes for the ignored lines, then pair probes for folded pairs."""
    mem = Mem(fold)
    singles = [i for i in range(6, ADDR_BITS) if probe(mem, PROBE_BASE, [i])]
    pairs = [(i, j) for i in range(6, ADDR_BITS) for j in range(i + 1, ADDR_BITS)
             if probe(mem, PROBE_BASE, [i, j])]
    return mem, singles, pairs


def scan(fold):
    """The write-scan: give every page its own two-word marker, then read them all back.
    A page whose marker was replaced was overwritten through an alias, and the value that
    replaced it names the page that wrote it, which gives the alias bits."""
    mem = Mem(fold)
    for page in range(0, SPACE, PAGE):
        mem.store(page, page & 0xFFFF)
        mem.store(page + 4, page >> 16)
    bad, diffs = 0, set()
    for page in range(0, SPACE, PAGE):
        writer = (mem.load(page + 4) << 16) | mem.load(page)
        if writer != page:
            bad += 1
            bits = tuple(b for b in range(ADDR_BITS) if (writer ^ page) >> b & 1)
            diffs.add(bits)
    keep = sorted(m for m in diffs if all(m == o or not set(m) >= set(o) for o in diffs))
    return mem, bad, keep


def pmp(entries, addr, size, op, mode):
    """The check rules of the previous chapters, in miniature. The lowest-numbered region
    that covers every byte of the access decides. A matching entry with L clear lets M-mode
    pass; S and U mode need the permission bit; an access that matches no region is denied
    for S and U because at least one region exists."""
    for i, (base, nsize, perm, locked, name) in enumerate(entries):
        if base <= addr and addr + size <= base + nsize:
            if mode == 'M' and not locked:
                return True, name, 'M-mode passes (L = 0)'
            return perm[op], name, 'allowed' if perm[op] else 'denied'
    return False, None, 'no region matches'
```

</details>

How does the attacker, who sees only a strange memory system, learn which bits to flip? The discovery program runs both published methods against the model only. The bit-probe writes a marker at a base address and re-reads it with candidate bits flipped, first one bit at a time, then in pairs; the marker scan gives every page of the space its own marker, reads the space back, and reports which alias bits it can infer from the overwritten markers.

```python title="discover.py"
from alias_model import *

mem, singles, pairs = bit_probe(False)
mask = sum(1 << i for i in singles)
print('linear variant: single-bit probes find bits %s' % ' '.join(map(str, singles)))
print('   ignored mask: 0x%08x' % mask)
mem, singles, pairs = bit_probe(True)
print('fold variant:   single-bit probes found %s' % ('bits ' + ' '.join(map(str, singles))
                                                       if singles else 'nothing'))
print('   pair probes:  %s' % '; '.join('%d+%d' % p for p in sorted(pairs)))
for fold in (False, True):
    mem, bad, keep = scan(fold)
    names = '; '.join('+'.join(map(str, m)) for m in keep)
    print('marker scan, %s variant: %d pages, %d markers overwritten, alias bits: %s'
          % ('linear' if not fold else 'fold', SPACE // PAGE, bad, names))
```

```text output-of="discover"
linear variant: single-bit probes find bits 30 31
   ignored mask: 0xc0000000
fold variant:   single-bit probes found bits 31
   pair probes:  12+30
marker scan, linear variant: 1048576 pages, 786432 markers overwritten, alias bits: 30; 31
marker scan, fold variant: 1048576 pages, 786432 markers overwritten, alias bits: 12+30; 31
```

The linear variant is found in one probe per bit: the marker re-appears when bit 30 or bit 31 is flipped, giving the mask 0xc0000000, exactly the two ignored bits. The fold variant is the honest case: flipping either bit alone shows nothing, so the single-bit probe reports only bit 31, the plainly dropped one, and misses the fold entirely. Probing pairs of bits closes the gap, and the pair need not be guessed: over the 26 candidate bits above the line there are 325 pairs, and the one that re-shows the marker is exactly bits 12 and 30, which the arithmetic predicts, because the chips see bit 12 XOR bit 30, so only an address that changes both keeps that index bit fixed. This is the practical meaning of the published optimization's assumption: it is fast, and it needs the mapping to be the simple linear kind, which the SG2042 happens to have. The marker scan needs no such knowledge: it marks all 1,048,576 pages (4 GiB at 4096 bytes), finds that 786432 of them, three quarters, were overwritten through aliases while the remaining 262144 kept their markers, and reads the offending bits out of the overwriting values, in both variants.

![A vertical flow of four numbered stages on the toy system. Stage 1, configure: the PMP table with entry 0 over the 1 MiB region at 0x10000000 granting S and U nothing, and entry 1 as the catch-all with R, W and X. Stage 2, compute: alias equals 0x10000000 XOR bits 31 and 30, giving 0xd0000000, which entry 0 does not cover. Stage 3, store: S-mode store of 0xbeef at 0xd0000000, which entry 1 allows. Stage 4, verify: M-mode read at 0x10000000 returns 0xbeef, the word changed while every PMP decision was correct.](figures/toy-steps.svg)

*Figure 3. The four steps the attack program runs: configure, compute the alias, store through it, and read the changed word.*

<Quiz id="q4" />

<Quiz id="q5" />

## Defences and their cost {#defences}

The first defence a PMP user reaches for is more entries: grant the operating system everything, but deny every alias image of each protected region. On the linear toy that means one denying entry for each of the four images, and the catch-all stays last:

```python title="defend.py"
from alias_model import *

images = sorted(FIRMWARE ^ m for m in (0, 1 << 30, 1 << 31, (1 << 30) | (1 << 31)))
entries = [(base, FW_SIZE, P_DENY, False, 'image') for base in images]
entries.append((0, SPACE, P_ALL, False, 'catch-all'))
mem = Mem()

def acc(mode, op, addr, show_value=False):
    ok, name, note = pmp(entries, addr, 4, op, mode)
    bits = ' -> 0x%x' % mem.load(addr) if show_value else ''
    print('%s %s at 0x%08x: %s, %s%s' % (mode, op, addr, name, note, bits))

print('the table denies every alias image of the region, and the catch-all stays last')
mem.store(FIRMWARE, WORD)                       # firmware writing still works (L = 0)
for alias in (images[0], images[2], images[3]):  # the attacker tries each alias image
    acc('S', 'w', alias)
acc('M', 'r', FIRMWARE, True)                   # the protected word is unchanged
print('cost: %d entries where 1 sufficed before (two dropped bits give %d images)' % (len(images), len(images)))
print('fold variant: two of the four images are shifted by %d bytes, so a whole-region' % PAGE)
print('NAPOT entry cannot cover them; fixing the decode is the platform job')
```

```text output-of="defend"
the table denies every alias image of the region, and the catch-all stays last
S w at 0x10000000: image, denied
S w at 0x90000000: image, denied
S w at 0xd0000000: image, denied
M r at 0x10000000: image, M-mode passes (L = 0) -> 0xcaf3
cost: 4 entries where 1 sufficed before (two dropped bits give 4 images)
fold variant: two of the four images are shifted by 4096 bytes, so a whole-region
NAPOT entry cannot cover them; fixing the decode is the platform job
```

The images of the region, 0x10000000 itself along with 0x90000000 and 0xd0000000, all deny the store, and the protected word keeps 0xcaf3, unchanged by the denied stores. The price is the entry budget: $k$ ignored bits give $2^{k}$ images, so each protected region costs $2^{k}$ entries instead of 1. Here $k = 2$ turns 1 entry into 4. On the published board the alias is a single ghost bit, so the price there is a doubling of every enclave's and the monitor's entries, and [entries are scarce](/pmp-in-practice-reconfiguration-and-limits#entry-budget): the SG2042 implements 8. A table on that board needs 1 entry for the catch-all and 2 for the monitor's own region, which leaves 5, enough for two enclaves at 2 entries each with one spare. And the last output line exposes the deeper limit: with XOR folding, two images are shifted by 4096 bytes, not aligned to the region size, so a naturally aligned power-of-two entry cannot cover them at all. Entry-based defence assumes the firmware already knows the true decode.

That is the pattern each defence shares: what the defence costs in exchange for not trusting the topology. Four cases, in order of increasing machinery.

- **A truthful PMA map** marks every range with no real memory behind it as inaccessible, so an access to any alias traps before and independently of the PMP decision. Cost: one platform-level map and no PMP entries, but the map must come from a description of the memory that the attack cannot have edited, and on SPD-driven boards that is exactly what needs to be fixed first. The specification's way to describe such a range is an I/O region that permits nothing, and the trap is an ordinary access fault that no PMP entry can override.
- **A check at the controller or bus** refuses addresses whose unused bits are set, or anything a truthful decode would not produce. Cost: one comparator that rides on the address path the controller already owns. What it misses: the comparator sits inside, or beside, the very component the attack has confused, and on the folded variant the aliasing addresses are ordinary ones that the fold itself constructs, so the check must re-derive the decode from independent knowledge to see them.
- **The paper's boot-time checks** run before anything trusts the controller and need no prior knowledge of the mapping in their linear form. The linear scan writes and re-reads every 4 KiB page; on the paper's single 32 GB module that is 8,388,608 pages and measured 1,500,525,276 cycles, 0.750262638 seconds at the board's 2 GHz clock. The optimized bit probe reads one candidate per address bit instead of every page; the same board measures 11,051 cycles, 0.000005525 seconds, about 135,780 times cheaper. The vendor's untouched boot stage measures 39,762,132,701 cycles, 19.881066351 seconds, and the optimized check adds $2.8 \times 10^{-7}$ of that stage, the fraction the paper reports as under 0.0001% of the boot loader's time. On detection the loader can abort the boot or continue with secure boot switched off, which leaves attestation failing from then on; either way no enclave starts under a falsified map. The cost is boot time, and a check that runs only once per boot.
- **Documenting the memory map** costs nothing at runtime and lets integrators and reviewers check the decode by reading it, but documentation enforces nothing, and the paper's board came with exactly the opposite: the SG2042's proprietary controller, whose mapping had to be reverse engineered in earlier research. The documentation is also what makes the fast probe usable, since that probe presumes the linear decode it is checking.

![Four horizontal layers, top to bottom. The hart, holding the PMP table, with a note that denying entries cost 2^k per region and catch folded shifts. The PMA map, recorded with the platform, marking ghost ranges inaccessible at no entry cost. The memory controller, where a comparator can refuse addresses with unused bits set. The boot firmware, running the marker scan or bit probe once per boot before anything trusts memory. Each layer's note says what it misses: entries miss unknown folds, the PMA map must come from trustworthy topology, the controller check cannot see a fold it built, the boot check runs only at boot.](figures/defences.svg)

*Figure 4. Where each defence sits, what it covers, and what it misses.*

![Two panels. Left: three horizontal bars on a labelled log-style axis of cycles at boot, the linear scan at 1500525276 cycles, the optimized probe at 11051 cycles, and the vendor boot stage at 39762132701 cycles. Right: a small bar chart of PMP entries needed per protected region against the number of ignored alias bits, rising 1, 2, 4 and 8 entries for 0, 1, 2 and 3 bits, with the published board marked: 1 ignored bit means 2 entries per region.](figures/costs.svg)

*Figure 5. The price of the published checks in cycles, and the price of entry-based defence in PMP entries.*

Boot-time checks inherit the limits of their moment. They run once, before the system trusts its memory, so an alias switched on later, by a device spliced between the controller and the module, passes by them; and a platform that configures its DRAM from fixed firmware values instead of an SPD chip has removed the edit route but kept the same assumption about whomever writes the values.

<Quiz id="q6" />

## What the defences leave open {#limits}

The chapter's thread has been one assumption: the topology the platform trusts is true. The alias attacks break it where it is wrong, and each defence re-establishes it somewhere more trustworthy, an independently verified map, a hardware refusal inside the decode, a boot-time measurement of the memory itself. One asymmetry of price closes the thread: every one of those defences re-establishes trust in an address map, which is cheap and static or boot-time, while trust in the bytes behind the map costs silicon, in the form of encryption engines and integrity trees, and that is why the two prices appear in different places in every confidential-computing design. The published paper draws the same boundary when it names strong memory encryption with integrity as the answer for attackers who can touch the bus at any time, and on-chip scratchpad memory, which never reaches DRAM at all, as the isolation that aliasing cannot reach ([the TEE chapters](/riscv-enclaves-keystone-and-penglai) take these up). The [next chapter](/cheri-capabilities) changes the thing the check compares: where PMP trusts an address, a capability carries its own bounds and a tag that data writes cannot forge.

> [!DEEPER] Going deeper
> BatteringRAM, follow-up work by De Meulemeester and colleagues at IEEE Symposium on Security and Privacy 2026, defeats boot-time alias detection with an interposer that stays inert during boot and switches aliasing on at run time. WireTap and TEE.fail use similar bus interposition on newer platforms. Defences that live in the memory controller, such as integrity-protected memory encryption, are aimed at exactly this stronger attacker; the cost is the area, latency and key management of encrypting and authenticating every line that leaves the chip.

**A last exercise.** An interviewer hands you the four candidate SPD checks from the defences, and one is the trap. Which of these would *not* have stopped the published attack, and why would the other three?

1. Refuse to boot unless the module's SPD size field matches the size provisioned for that slot at the factory.
2. Refuse to boot unless every reported 4 KiB page passes a write-and-read-back marker scan.
3. Refuse to boot unless the read-back probe finds no alias for any single flipped address bit above the 64-byte line.
4. Refuse to boot unless the SPD size field is a power of two.

> [!SOLUTION] Show solution
>
> 1. The real defence. The 32 GiB module reports 64 GiB, and the provisioning record knows the truth. A mismatch aborts the boot.
> 2. Also stops the attack, at the cost of scanning every page: the aliased pages fail their read-back.
> 3. Also stops it on the published board, whose mapping is linear. The probe reads the ghost region and finds the marker, so boot aborts. It is the one that can miss a folded mapping, but the question asks which check fails on the published attack, and this one succeeds there.
> 4. **The trap.** Both 32 GiB and 64 GiB are powers of two, so the check passes and boot proceeds with the alias intact. Filters on suspicious-looking metadata miss the attack that changes a value into another perfectly ordinary one.

<Quiz id="q7" />

## Sources {#sources}

- Louka, De Meulemeester, Keuchel, Verbauwhede and Van Bulck, "Physical Memory Please: Practical Memory-Aliasing Attacks on RISC-V PMP", Proceedings of the Microarchitecture Security Conference (uASC), published online February 2026.
- De Meulemeester, Wilke, Oswald, Eisenbarth, Verbauwhede and Van Bulck, "BadRAM: Practical Memory Aliasing Attacks on Trusted Execution Environments", IEEE Symposium on Security and Privacy, 2025.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, version 20250508: the physical memory protection sections and Physical Memory Attributes.
- Pessl, Gruss, Maurice, Schwarz and Mangard, "DRAMA: Exploiting DRAM Addressing for Cross-CPU Attacks", USENIX Security Symposium, 2016.
- Lee, Kohlbrenner, Shinde, Asanović and Song, "Keystone: An Open Framework for Architecting Trusted Execution Environments", EuroSys, 2020.
