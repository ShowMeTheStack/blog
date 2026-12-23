---
title: "TLBs, Page-Walk Caches, Prefetchers and DRAM Row Buffers as Shared State"
slug: "tlbs-prefetchers-and-dram-as-shared-state"
date: "2026-12-23"
updated: "2026-12-23"
description: "The cache is not the only part of a processor that remembers recent addresses. This chapter shows how TLBs, page-walk caches, hardware prefetchers and DRAM row buffers keep such state, who shares it, and how the AnC and DRAMA papers measured it, with small models of each."
tags: [hardware-security, tlb, page-walk, prefetching, dram, row-buffer, side-channels, aslr]
series: "hardware-security"
series_order: 14
teaches: [hws-tlb-hierarchy-and-sharing, hws-page-walk-caches, hws-hardware-prefetcher-types, hws-dram-organisation-for-attacks, hws-row-buffer-hit-conflict, hws-dram-address-mapping-functions]
mentions: [tlb, tlb-and-sfence-vma, sv39-walk, hardware-prefetching, ras-cas, low-high-order-interleaving]
prerequisites: [caches-for-attackers, riscv-satp-tlb-and-page-faults]
merged_from: []
---

A cache attack works because the cache remembers which addresses were used recently and answers those faster. Other parts of the memory system do the same. A load's virtual address is first translated through the TLB, and a TLB miss sends a page-table walker out to read memory. Prefetchers guess which lines a program will want next and fetch them early. Behind the last-level cache, every DRAM bank keeps one row open, and an access to that row is faster than one to any other row of the bank. All of these hold state that depends on recent addresses, are shared by programs that do not trust one another, and have been attacked in published work.

For each structure this chapter asks how it is organised, who shares it, what an observer can measure, and which published results used it. Two papers are folded in completely: AnC, which reads address-randomisation bits from the cache lines a page walk touches, and DRAMA, which recovers the undocumented functions that map physical addresses to DRAM banks. The programs are small Python models; numbers measured on real machines are the papers' own.

**Prerequisites:** [caches for attackers](/caches-for-attackers) for [sets](/caches-for-attackers#geometry), [eviction sets](/caches-for-attackers#congruent) and [inclusive caches](/caches-for-attackers#inclusion); [satp, the TLB and page faults](/riscv-satp-tlb-and-page-faults) for ASIDs and `sfence.vma`; the [Sv39 page-table walk](/riscv-sv39-page-tables#walk).

## The TLB hierarchy and who shares it {#tlb}

Every load, store and instruction fetch needs its page translated, and a page-table walk costs several memory reads, so cores keep recent translations in a [translation look-aside buffer](/paging-and-the-tlb#tlb). Like data caches, TLBs come in two levels: small first-level TLBs, one for instruction fetches (the iTLB) and one for data (the dTLB), and a larger second-level TLB that serves both, which Intel calls the STLB.

A TLB is organised like a set-associative cache. Its tag is the virtual page number (VPN), and some bits of the VPN choose the set. In their TLBleed paper (USENIX Security 2018), Gras, Razavi, Bos and Giuffrida measured the TLBs of seven Intel generations by filling sets with pages until misses appeared. For the Skylake core they report:

| TLB | sets × ways | entries | set index | miss costs | shared by SMT threads |
|---|---|---|---|---|---|
| L1 dTLB | 16 × 4 | 64 | VPN mod 16 | 9 cycles | yes |
| L1 iTLB | 8 × 8 | 64 | VPN mod 8 | | no, split |
| L2 STLB | 128 × 12 | 1536 | XOR-7 hash | 212 cycles | yes |

In the "miss costs" column, TLBleed measured on this Skylake machine a penalty of about 9 cycles for a load that misses the L1 dTLB but hits the STLB, and about 212 cycles for one that misses the STLB as well; for Sandy Bridge to Haswell the same table gives only 16 to 18 cycles for an STLB miss. The cost of a walk depends mostly on where its page-table entries are found, as the next section explains. With 4 KiB pages, the dTLB covers $64 \times 4 = 256$ KiB of memory and the STLB $1536 \times 4 = 6144$ KiB, which is 6 MiB. A program whose working set is spread over more pages than that misses in the TLB however well its data fits in the caches.

**Linear and hashed set indexing.** In the L1 dTLB the set is the VPN modulo 16, so page 5 and page 21 share set 5, as do all pages a multiple of 16 apart. The STLB uses a hash that TLBleed calls XOR-7. Write the VPN as $v$; the set is

$$
s = (v \bmod 128) \oplus \left(\lfloor v/128 \rfloor \bmod 128\right).
$$

Each of the 7 set bits is the XOR of VPN bit $i$ with VPN bit $i+7$, that is, virtual-address bit $12+i$ with bit $19+i$. Page 5 lands in set 5. Page 133 is $128 + 5$, so it lands in set $5 \oplus 1 = 4$, although plain modulo indexing would put it with page 5. Page 132 is $128 + 4$ and lands in set $4 \oplus 1 = 5$, together with page 5. An attacker who wants a group of pages that all fall into one STLB set, an eviction set as for caches, must know this hash. TLBleed recovered it the way [cache slice hashes](/caches-for-attackers#slices) were recovered: collect groups of pages that evict one another, then search for the XOR of address bits that is constant within every group.

![One SMT core: two threads above an L1 iTLB split in halves, then the shared L1 dTLB (64 entries), L2 STLB (1536 entries) and page-walk caches, then the page walker, whose PTE reads land in the data caches L1d, L2 and LLC.](figures/tlb-sharing.svg)

*Figure 1. Translation structures of one Skylake-like core. Only the iTLB is split between the two SMT threads.*

**Sharing between SMT threads.** TLBleed had one thread access the pages of one TLB set while its [sibling](/smt-and-shared-microarchitectural-state#smt-recap) accessed another, and counted TLB misses for every pair of sets. Misses rose only when both threads used the same set in the L1 dTLB and in the STLB, so both are shared; the L1 iTLB showed no interference, which matches Intel's statement that its entries are statically divided between the two threads.

**Sharing over time: ASIDs and PCIDs.** Threads that take turns on one core can share TLB state too. Without tags, an operating system must flush the TLB on every switch of address space. With tags, each entry carries an address-space identifier, so a process's translations survive while another process runs, as the [RISC-V ASID section](/riscv-satp-tlb-and-page-faults#asid) explains. RISC-V allows ASIDs of up to 16 bits with Sv39, which is 65,536 address spaces; x86 has a 12-bit PCID, 4,096 address spaces. Mappings marked global match every address space. For security this cuts both ways: tags save the refill after every switch, but they leave the victim's entries, and the gaps it made in the attacker's entries, for the attacker to find when it runs next.

**What the TLB leaks, and what stops it.** TLB state has page granularity, 4 KiB, coarser than the 64-byte lines of a cache attack, but cache defences leave it alone: Intel's Cache Allocation Technology partitions last-level cache ways and has no counterpart for TLBs. TLBleed timed a victim's TLB activity from a sibling hyperthread and, with a machine-learning classifier over the timing, recovered a 256-bit EdDSA key from a single capture in 17 seconds of computation with a 98% success rate, even under cache isolation, and reconstructed 92% of RSA keys from an implementation hardened against Flush+Reload. The authors name the simplest defence: keep distrusting threads off the two hyperthreads of one core, by [disabling SMT or by scheduling each core for one security domain at a time](/smt-and-shared-microarchitectural-state#isolation), at the cost of the throughput SMT was built for. Hardware could also partition TLB ways as it partitions cache ways. TLBleed's attack is taught in [timing channels beyond the cache](/beyond-the-cache-core-timing-channels).

> [!DEEPER] Going deeper
>
> In the STLB the top bit of the set index is also XORed with the number of the hardware thread, so page 5 of thread 1 goes to set $5 \oplus 64 = 69$, the set that page 69 of thread 0 uses. The two threads' copies of one page sit 64 sets apart, yet they still compete for the same 128 sets. TLBleed found a similar hash, XOR-8, in the 256-set STLB of a Broadwell server core, and plain modulo indexing in every other TLB it measured.

<Quiz id="q1" />

## Page-walk caches, and page tables in the data cache {#walk-caches}

A TLB miss starts a page walk. With [Sv39](/riscv-sv39-page-tables#walk) the walker reads one 8-byte page-table entry (PTE) at each of three levels; x86-64 with 4-level paging reads four, one per level, which the AnC paper calls PTL4 down to PTL1. Neighbouring pages share their upper-level entries: on x86-64 every page in the same 2 MiB region uses the same PTL4, PTL3 and PTL2 entries and differs only at PTL1. Cores therefore cache upper-level entries in **page-walk caches**, which Intel's manual calls paging-structure caches. A walk that finds its PTL2 entry there needs a single memory read instead of four.

The RISC-V specification calls the TLB and these caches together "address-translation caches" and lets them hold non-leaf entries as well as leaves. That is why `sfence.vma` with an address operand covers only leaf entries, and why a change to a non-leaf PTE needs a fence with `rs1 = x0`, as the [fence forms section](/riscv-satp-tlb-and-page-faults#sfence-forms) shows.

The AnC authors describe Intel's walker as reading PTEs on the same path as the core's loads, so after a walk the lines holding the PTEs it used sit in the L1 data cache, and in an inclusive last-level cache as well. Two facts follow, and both matter for attacks.

- The cost of a TLB miss depends on where the PTEs are: a walk whose lines are all cached is cheap, and one that goes to DRAM costs hundreds of cycles.
- The cache lines a walk touches depend on the virtual address being translated. An attacker who can tell which lines a walk loaded learns something about that address.

An attacker who controls the operating system needs no timing: Xu, Cui and Peinado showed in 2015 (IEEE Symposium on Security and Privacy) that an OS can clear the present bits of a program's pages and read the sequence of page faults, as the chapter on [controlled channels](/attacks-on-enclaves-controlled-channels) explains. An unprivileged attacker has only timing.

<Quiz id="q2" />

## AnC: reading address bits from the walk's footprint {#anc}

In 2017 Gras, Razavi, Bosman, Bos and Giuffrida showed that the cache lines of a page walk give away the virtual address being translated ("ASLR on the Line: Practical Cache Attacks on the MMU", NDSS 2017). They called the attack AnC, for ASLR ⊕ Cache.

**Threat model.** The attacker runs JavaScript in a web browser. It wants the virtual addresses of objects in the browser's own heap and JIT-compiled code, which address space layout randomisation (ASLR) hides, because those addresses are what a memory-corruption exploit needs. It has no special instructions, no `clflush`, and only the browser's coarse timer; it can allocate memory, read it and time those reads.

**The index arithmetic.** On x86-64 a virtual address has 48 bits: a 12-bit page offset and four 9-bit indices, one per level. Each page table is one 4 KiB page of $4096 / 8 = 512$ entries of 8 bytes, and a 64-byte cache line holds 8 entries. An index $i$ therefore selects

$$
\text{line } \lfloor i/8 \rfloor \text{ (of 64)}, \qquad \text{slot } i \bmod 8 .
$$

The line number is bits 6 to 11 of the PTE's physical address. Those are page-offset bits, so they are the same whatever physical page the operating system chose for the table. If the attacker can tell which line offset a walk touched at each level, it learns the top 6 bits of each 9-bit index. The program below does this arithmetic for the example address in the AnC paper, `0x644B_321F_4000`.

```python title="walk_index.py"
# walk_index.py: which page-table entries, and which 64-byte lines, a 4-level walk reads.
# x86-64 4-level paging: 9 index bits per level above the 12-bit page offset, 8-byte entries.
VA = 0x644B_321F_4000         # the example address of Gras et al. (AnC, NDSS 2017)

def walk(va):
    rows = []
    for level in (4, 3, 2, 1):
        index = (va >> (12 + 9 * (level - 1))) & 511
        rows.append((level, index, index * 8, index >> 3, index & 7))
    return rows

print("level  index  byte offset  line  slot")
for level, index, off, line, slot in walk(VA):
    print(f"PTL{level}   {index:5}  {off:11}  {line:4}  {slot:4}")

# sliding: touch the pages 1..8 pages above VA and watch the PTL1 line
base = walk(VA)[3][3]
for k in range(1, 9):
    line = walk(VA + k * 4096)[3][3]
    if line != base:
        print(f"PTL1 line moves from {base} to {line} at +{k} pages, "
              f"so the slot is 8 - {k} = {8 - k}")
        break
```

```text output-of="walk_index"
level  index  byte offset  line  slot
PTL4     200         1600    25     0
PTL3     300         2400    37     4
PTL2     400         3200    50     0
PTL1     500         4000    62     4
PTL1 line moves from 62 to 63 at +4 pages, so the slot is 8 - 4 = 4
```

The four indices are 200, 300, 400 and 500, and the walk reads lines 25, 37, 50 and 62 of the four table pages. Six bits per level make 24 bits. The slot, the low 3 bits of each index, is invisible, because all 8 entries of a line arrive together.

**Sliding.** AnC recovers the slots by moving the address. Accessing the page 4 KiB above the target makes the walk use the next PTL1 entry, 8 KiB above the one after, and the PTL1 line changes only when the entry crosses into the next line. Here the PTL1 index is 500, slot 4, and entries 501, 502 and 503 are in the same line, so the line first moves at the fourth page up, to line 63, and $8 - 4 = 4$ is the slot. The same trick at 2 MiB steps reveals the PTL2 slot, and so on up the levels. Sliding also tells the levels apart, since only one of the four lines moves at each step size.

![The indices 200, 300, 400 and 500 of a 48-bit address, each split into a line and a slot. Line 62 of the PTL1 page holds entries 496 to 503 with 500 marked; four pages higher the walk reads entry 504 in line 63.](figures/anc-walk.svg)

*Figure 2. Each 9-bit index splits into a line (6 bits) and a slot (3 bits). Sliding finds the slot.*

**Seeing the lines.** The attacker cannot flush, so it uses Evict+Time. Because the line number is a page offset, it knows part of the cache set index of every candidate line. For each of the 64 line offsets it evicts that offset's lines from the last-level cache with an eviction set, pushes the target's translation out of the TLB and page-walk caches by touching many other pages, then times an access to the target. The access is slow when an evicted line was one the walk needed.

**Results.** The authors broke heap and JIT-code ASLR in Chrome and Firefox on Linux, which randomise 28 bits, in 150 seconds. The 28 bits are the three lower indices, 27 bits, plus one bit of the PTL4 index. They also ran a native version on 11 CPU models from Intel, ARM and AMD, including ARM and AMD parts with exclusive last-level caches, and found none on which it failed.

**Defences and their cost.** The paper weighs four answers. Performance counters can detect the eviction pattern, with false positives and false negatives. Partitioning the last-level cache by page colour isolates the browser, at the price of a more complex frame allocator and lost performance. Coarser timers make the attack harder, but [a fine clock can be rebuilt](/timing-as-a-signal-and-cycle-counters#coarse-timers) from other sources. Caching PTEs in a separate cache, away from data, removes the signal, at a hardware cost the authors judge too high. They conclude that ASLR cannot be relied on against code that can time its own memory accesses. The page-walk channel in general is taught in [timing channels beyond the cache](/beyond-the-cache-core-timing-channels).

<Quiz id="q3" />

## Hardware prefetchers {#prefetchers}

[Hardware prefetching](/advanced-cache-optimizations#hardware-prefetching) brings lines into the cache before the program asks for them. For an attacker, a prefetch creates cache state the program never requested, which a cache attack cannot tell from a used line. Intel's optimisation manual describes four data prefetchers on its cores since Sandy Bridge.

- The **DCU prefetcher**, also called the next-line or streaming prefetcher, notices an ascending access to recently loaded data and fetches the next line into the L1 data cache.
- The **IP-based stride prefetcher** tracks individual load instructions by their address. When one load shows a regular stride, it prefetches the next address along it, forward or backward, for strides of up to 2 KiB.
- The **spatial prefetcher** completes every line fetched into L2 with the other line of its 128-byte aligned pair.
- The **streamer** watches the requests from L1 for ascending or descending runs of addresses and fetches ahead of them, up to 20 lines ahead of the load.

All four stay inside the 4 KiB page of the access that triggered them, because they work on physical addresses and the next virtual page may be anywhere in physical memory. Ivy Bridge added a fifth, the next-page prefetcher: sequential accesses approaching a page boundary, upwards or downwards, trigger it, so a scan that reaches the end of a page can pull in lines of the next.

![Four rows of cache lines with a 4 KiB page boundary after the eighth: next-line fetches line 3 after line 2, the pair prefetcher fetches line 4 after line 5, the stride prefetcher fetches line 6 after lines 0, 2 and 4, and the streamer fetches lines 4 to 7; nothing past the boundary is fetched.](figures/prefetchers.svg)

*Figure 3. Four prefetchers and the page boundary that stops them.*

**False positives in a probe array.** A Flush+Reload receiver, as in [Spectre](/spectre-bounds-check-bypass#receiver), keeps a probe array of slots, lets the victim touch one slot, then reloads every slot and times it: the fast slot is the secret. If reloading slot $k$ makes a prefetcher fetch slot $k+1$, slot $k+1$ also reloads fast. The model below has two of the four prefetchers, the adjacent-line pair and an IP-based stride prefetcher that acts once it has seen the same stride twice. The victim touches slot 5 of a 16-slot array, and the receiver reloads every slot.

```python id="probe-core"
class Core:
    def __init__(self):
        self.cached = set()            # line numbers held in the cache
        self.table = {}                # load instruction -> (last address, stride, confirmed)

    def load(self, ip, addr):
        line = addr // LINE
        hit = line in self.cached
        self.cached.add(line)
        if not hit:                    # adjacent-line prefetcher: fetch the other half of the pair
            self.cached.add(line ^ 1)
        last, stride, ok = self.table.get(ip, (None, 0, False))
        if last is not None:
            ok, stride = (addr - last == stride), addr - last
        self.table[ip] = (addr, stride, ok)
        nxt = addr + stride
        if ok and 0 < abs(stride) <= MAX_STRIDE and nxt // PAGE == addr // PAGE:
            self.cached.add(nxt // LINE)   # stride prefetcher: the next address along the stride
        return hit
```

<details><summary>Full program</summary>

```python id="probe-full"
# probe.py: a reload scan over a 16-slot probe array, with two hardware prefetchers modelled.
# A toy model of no real core: an adjacent-line prefetcher (128-byte pairs) and an IP-based
# stride prefetcher that confirms a stride seen twice, handles strides up to 2048 bytes and
# never crosses a 4 KiB page. A slot "reloads fast" if its line is cached before the reload.
LINE, PAGE, MAX_STRIDE = 64, 4096, 2048
SLOTS, SECRET = 16, 5


class Core:
    def __init__(self):
        self.cached = set()            # line numbers held in the cache
        self.table = {}                # load instruction -> (last address, stride, confirmed)

    def load(self, ip, addr):
        line = addr // LINE
        hit = line in self.cached
        self.cached.add(line)
        if not hit:                    # adjacent-line prefetcher: fetch the other half of the pair
            self.cached.add(line ^ 1)
        last, stride, ok = self.table.get(ip, (None, 0, False))
        if last is not None:
            ok, stride = (addr - last == stride), addr - last
        self.table[ip] = (addr, stride, ok)
        nxt = addr + stride
        if ok and 0 < abs(stride) <= MAX_STRIDE and nxt // PAGE == addr // PAGE:
            self.cached.add(nxt // LINE)   # stride prefetcher: the next address along the stride
        return hit


def fast_slots(stride, order):
    core = Core()
    core.load("victim", SECRET * stride)            # the victim touches one slot
    return sorted(s for s in order if core.load("probe", s * stride))


in_order = list(range(SLOTS))
permuted = [(7 * i + 3) % SLOTS for i in range(SLOTS)]
print("permuted order:", *permuted)
print("stride  order     slots that reload fast (secret = 5)")
for stride in (64, 512, 4096):
    for name, order in (("in order", in_order), ("permuted", permuted)):
        print(f"{stride:6}  {name:8}  {' '.join(map(str, fast_slots(stride, order)))}")
```

</details>

```text output-of="probe"
permuted order: 3 10 1 8 15 6 13 4 11 2 9 0 7 14 5 12
stride  order     slots that reload fast (secret = 5)
    64  in order  1 3 4 5 6 7 8 9 10 11 12 13 14 15
    64  permuted  0 2 4 5 7 9 11 12 14
   512  in order  3 4 5 6 7 9 10 11 12 13 14 15
   512  permuted  5
  4096  in order  5
  4096  permuted  5
```

With a 64-byte stride every slot shares a 128-byte pair with a neighbour, so the pair prefetcher alone makes 9 slots look hot even in the mixed order, and in address order the stride prefetcher adds most of the rest. With a 512-byte stride in address order, the stride prefetcher confirms the stride after slots 0, 1 and 2 and fetches each next slot ahead of the reload; slot 8 stays cold because it starts a new page. In the permuted order, which visits slot $(7i + 3) \bmod 16$ at step $i$, consecutive reloads jump by 7 or −9 slots, which at 512 bytes a slot is more than the 2 KiB stride the prefetcher follows, so only slot 5 is hot. A 4 KiB stride puts every slot in its own page, where none of the model's prefetchers can reach the next slot.

Published receivers follow these rules: slots at least 128 bytes apart, often a page apart, visited in a mixed order. The Spectre paper's demonstration code reads its 256 slots in the order $(167 i + 13) \bmod 256$ to prevent stride prediction. A defensive leakage test that reloads a table in address order can likewise report a leak that is only the prefetcher.

**Prefetchers and defence.** Prefetcher noise makes attacks harder but is no defence, since the rules above remove it. Intel cores let system software switch each prefetcher off through model-specific registers, which gives cleaner measurements at a cost in streaming performance. A newer class, the data-memory-dependent prefetchers, reads the contents of memory and fetches whatever looks like a pointer, so its state depends on data values; the chapter on [GoFetch and data-dependent prefetchers](/data-dependent-prefetchers-and-value-prediction) treats it.

<Quiz id="q4" />

## DRAM organisation {#dram}

Every cache miss ends in DRAM, which every core shares and, on a multi-socket server, every processor. The [memory hierarchy chapter](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#ras-cas) introduces its organisation from the chip's side; here it is from the attacker's.

- A **channel** is an independent bus between the memory controller and the modules; channels work in parallel.
- A **DIMM** is a memory module on a channel. It has one or two **ranks**, often the chips on its front and back.
- A rank is a set of chips that answer together. With 8-bit-wide chips, 8 of them fill the 64-bit bus.
- Each chip has **banks**, typically 8 in DDR3 and 16 in DDR4, where they are grouped into 4 **bank groups** of 4.
- A bank is an array of **rows** and **columns**, with a **row buffer** below it.

Micron's 4 Gb DDR4 chip in its 8-bit-wide form has 16 banks of 32,768 rows by 1,024 columns of 8 bits, so a row is 1 KiB, and $16 \times 32768 \times 1024 \times 8 = 2^{32}$ bits, the chip's 4 Gb. A rank of 8 such chips reads the same row in all of them at once, so one rank row is 8 KiB, the typical row size DRAMA gives.

![Memory controller, two channels, a DIMM with two ranks, eight 8-bit chips per rank, 16 banks in 4 groups per chip, and one bank of 32,768 rows by 1,024 columns above its row buffer.](figures/dram-hierarchy.svg)

*Figure 4. From the memory controller down to one row.*

The memory controller turns each physical address into these coordinates. DRAMA describes the basic scheme it found on every PC it studied: the lowest 3 bits pick a byte within the 8-byte bus word and are not sent on the bus, the next bits pick the column, with one bit among them choosing the channel on dual-channel machines (bit 6 on Sandy Bridge, an XOR of seven bits starting at bit 7 on Ivy Bridge and Haswell), the bits above those pick the bank, rank and DIMM, and the remaining high bits give the row. The controller is set up at boot from what the modules report, so a module that misreports its size lets two physical addresses reach the same cell, the subject of [memory aliasing attacks on PMP](/memory-aliasing-attacks-on-pmp).

Nothing in this hierarchy belongs to a process. The operating system hands out physical pages without regard to banks, so the pages of two programs, or two virtual machines, are spread over the same banks.

## The row buffer: hit, empty and conflict {#row-buffer}

A DRAM bank cannot read a cell directly. It first **activates** a row, copying the whole row into its row buffer, and then reads **columns** from the buffer. Before a different row can be activated, the open one must be written back and the bank **precharged**. Three cases follow.

- **Row hit**: the wanted row is open, so only the column read is needed, which takes $t_{CL}$.
- **Empty bank**: no row is open, so the bank activates ($t_{RCD}$) and then reads.
- **Row conflict**: another row is open, so the bank precharges ($t_{RP}$), activates and reads.

Most controllers leave a row open after an access, betting that the next access goes to the same row. DRAMA describes the row buffer as a direct-mapped cache with one 8 KiB line per bank.

The chapter's model uses friendly timings: 60 ns for the rest of the path and 15 ns for each of $t_{CL}$, $t_{RCD}$ and $t_{RP}$, so a hit takes 75 ns, an empty bank 90 ns and a conflict 105 ns. Real parts are close: Micron's DDR4-2400 grade with 16-16-16 timings has $t_{CL} = t_{RCD} = t_{RP} = 13.32$ ns, so a conflict costs $2 \times 13.32 = 26.64$ ns, about 27 ns, more than a hit inside the chip. The gap a program sees depends on the controller and on what else is in flight. On the Ivy Bridge machine DRAMA tested, uncached row hits began at about 180 cycles and row conflicts only at about 228, so an access between 180 and 216 cycles is surely a row hit; above that the two overlap, and attacks compare averages over many accesses.

![Three bars on a time axis: after 60 ns of path, a row hit adds CL and ends at 75 ns, an empty bank adds RCD and CL and ends at 90 ns, and a row conflict adds RP, RCD and CL and ends at 105 ns.](figures/row-buffer.svg)

*Figure 5. The three cases in the chapter's DRAM model.*

The model below maps an address to its rank, bank, row and column with a mapping that the next section explains, keeps one open row per bank, and returns the latency of each access. It assumes every access reaches DRAM, as it does when the attacker flushes or evicts the line first.

```python title="rowbuf.py"
# rowbuf.py: three access sequences through the row-buffer model in dram_model.py
from dram_model import Dram, locate

A, B, C = 0x00000, 0x22000, 0x02000
SEQUENCES = {"A, A+64, A": [A, A + 64, A],
             "A, B, A, B": [A, B, A, B],
             "A, C, A, C": [A, C, A, C]}

for name, seq in SEQUENCES.items():
    dram = Dram()
    print(name)
    for a in seq:
        rank, bank, row, col = locate(a)
        kind, ns = dram.access(a)
        print(f"  {a:#07x}  rank {rank} bank {bank} row {row} col {col:4}  {kind:8} {ns} ns")
```

<details><summary>Full program</summary>

```python id="dram-model"
# dram_model.py: a DRAM address mapping and an open-page row-buffer model.
# The mapping is the one Pessl et al. (DRAMA, USENIX Security 2016) report for a Sandy Bridge
# machine with one channel and one dual-rank DDR3 DIMM: bits 0-2 pick the byte in an 8-byte
# word, bits 3-12 the column, BA0 = a13 ^ a17, BA1 = a14 ^ a18, BA2 = a15 ^ a19, rank = a16,
# and bits 17 and up the row. The timings are friendly teaching values, not a real part's.
T_PATH, T_CL, T_RCD, T_RP = 60, 15, 15, 15     # ns: fixed path, column read, activate, precharge


def bit(a, i):
    return (a >> i) & 1


def locate(a):
    """physical address -> (rank, bank, row, column)"""
    bank = (bit(a, 13) ^ bit(a, 17)) | (bit(a, 14) ^ bit(a, 18)) << 1 | (bit(a, 15) ^ bit(a, 19)) << 2
    return bit(a, 16), bank, a >> 17, (a >> 3) & 1023


class Dram:
    def __init__(self):
        self.open = {}                     # (rank, bank) -> row held in that bank's row buffer

    def access(self, a):
        rank, bank, row, _ = locate(a)
        held = self.open.get((rank, bank))
        self.open[(rank, bank)] = row      # open-page policy: the row stays open afterwards
        if held == row:
            return "hit", T_PATH + T_CL
        if held is None:
            return "empty", T_PATH + T_RCD + T_CL
        return "conflict", T_PATH + T_RP + T_RCD + T_CL
```

</details>

```text output-of="rowbuf"
A, A+64, A
  0x00000  rank 0 bank 0 row 0 col    0  empty    90 ns
  0x00040  rank 0 bank 0 row 0 col    8  hit      75 ns
  0x00000  rank 0 bank 0 row 0 col    0  hit      75 ns
A, B, A, B
  0x00000  rank 0 bank 0 row 0 col    0  empty    90 ns
  0x22000  rank 0 bank 0 row 1 col    0  conflict 105 ns
  0x00000  rank 0 bank 0 row 0 col    0  conflict 105 ns
  0x22000  rank 0 bank 0 row 1 col    0  conflict 105 ns
A, C, A, C
  0x00000  rank 0 bank 0 row 0 col    0  empty    90 ns
  0x02000  rank 0 bank 1 row 0 col    0  empty    90 ns
  0x00000  rank 0 bank 0 row 0 col    0  hit      75 ns
  0x02000  rank 0 bank 1 row 0 col    0  hit      75 ns
```

A and A + 64 lie in the same row, so later accesses hit. A and B share a bank but not a row, so every access after the first conflicts. A and C are in different banks with their own open rows, so after the first two accesses both hit.

**Why this is shared state.** An attacker that keeps a row open in some bank and times its own accesses sees a conflict whenever someone else has opened another row of that bank since. The row buffer sits in the memory chips, so this works across cores and sockets, with no shared memory at all. The channel built on it is taught in [channels beyond the core](/system-level-timing-channels). Every row conflict is also a row activation, and activating one row many times in a short period disturbs the cells of the rows next to it, an effect Kim and colleagues reported in 2014 (ISCA) and now called Rowhammer; the [Rowhammer chapter](/rowhammer-mechanism) explains the physics. Either way, the attacker needs to know which addresses share a bank.

<Quiz id="q5" />

## Address-mapping functions and how DRAMA recovered them {#mapping}

If the bank were just a few address bits, a program striding through memory by the bank size would hit one bank in row after row and conflict every time. Controllers therefore XOR row bits into the bank bits, so consecutive rows land in different banks. AMD documents its functions; Intel does not.

For a Sandy Bridge machine with one channel and one dual-rank DDR3 DIMM, DRAMA reports this mapping, writing $a_n$ for bit $n$ of the physical address:

$$
\begin{aligned}
\mathrm{BA}_0 &= a_{13} \oplus a_{17},\\
\mathrm{BA}_1 &= a_{14} \oplus a_{18},\\
\mathrm{BA}_2 &= a_{15} \oplus a_{19},\\
\text{rank} &= a_{16}.
\end{aligned}
$$

Bits 3 to 12 pick the column, so a row is $2^{13}$ bytes, 8 KiB, and bits 17 and up give the row. Take the three addresses of the program above. A is 0, so everything is 0: rank 0, bank 0, row 0. B is `0x22000`, which has $a_{13} = 1$ and $a_{17} = 1$, so $\mathrm{BA}_0 = 1 \oplus 1 = 0$: still bank 0, but row 1. C is `0x02000`, with $a_{13} = 1$ alone, so $\mathrm{BA}_0 = 1$: bank 1, row 0. Reading bits 13 to 15 as the bank number would put B in bank 1 and predict no conflict between A and B, which the model contradicts.

![Bits a19 to a13 of 0x22000 feed three XOR gates: BA0 = a13 XOR a17 = 0 and BA1, BA2 and the rank are 0, so the address is in bank 0, row 1; 0x02000 lands in bank 1.](figures/xor-bank.svg)

*Figure 6. The bank function applied to one address.*

With $B$ bank-selecting bits in all (channel, rank and bank bits together), two random addresses share a bank with probability $2^{-B}$. For this machine $B = 4$, which is 1 in 16; for the dual-channel DDR4 Skylake configuration in DRAMA, $B = 6$, only 1 in 64.

**DRAMA.** In 2016 Pessl, Gruss, Maurice, Schwarz and Mangard recovered these functions on Intel desktops and servers and on ARM phones ("DRAMA: Exploiting DRAM Addressing for Cross-CPU Attacks", USENIX Security 2016). Their attacker is an unprivileged process, possibly in a virtual machine, that shares no memory with its victim and may run on another socket; to build channels through the row buffer it must find its own addresses that share a bank with the victim's data. Besides probing the bank-address pins of a DIMM slot with an oscilloscope, they gave a pure software method in two phases.

1. **Timing.** Pick a pool of random addresses in a large buffer. Access two of them alternately, many times, flushing them from the cache each time, and take the mean latency. Pairs in the same bank and different rows are clearly slower. Group the addresses into sets that conflict with each other: each set is one bank.
2. **Solving.** Assume the functions are XORs of address bits. With 2 MiB pages the attacker knows physical bits 0 to 20 of its addresses, and with 1 GiB pages bits 0 to 30. Try every XOR of $n$ bits, for $n = 1, 2, \ldots$; keep a function if it is constant within each set but not across all sets, and drop functions that are XORs of ones already kept.

The program below runs both phases against the model's mapping, with Gaussian timing noise added to every access.

```python id="drama-core"
# phase 1: group addresses that conflict with a reference address (same bank, other row)
sets, left, timed = [], list(pool), 0
while left:
    ref = left.pop(0)
    timed += len(left)
    same = [x for x in left if pair_time(ref, x) > THRESHOLD]
    left = [x for x in left if x not in same]
    sets.append([ref] + same)
big = [s for s in sets if len(s) >= 4]


# phase 2: XOR functions of bits 6-20 that are constant inside every set but not across sets
def parity(a, mask):
    return bin(a & mask).count("1") & 1


found = []
for n in (1, 2, 3):
    for bits in combinations(range(6, 21), n):
        mask = sum(1 << b for b in bits)
        inside = all(len({parity(a, mask) for a in s}) == 1 for s in big)
        if inside and len({parity(s[0], mask) for s in big}) == 2:
            found.append(mask)
```

<details><summary>Full program</summary>

```python id="drama-full"
# drama_re.py: the DRAMA reverse-engineering method run against the model in dram_model.py.
# The attacker knows bits 0-20 of each address (one 2 MiB page) and can only time accesses.
import random
from itertools import combinations
from dram_model import Dram, locate

SEED, POOL, ROUNDS, NOISE, THRESHOLD = 2026, 256, 20, 10.0, 90.0
rng = random.Random(SEED)
BASE = 0x7A00000                                  # where the 2 MiB page sits; the attacker does not know it
pool = [BASE + off for off in rng.sample(range(0, 1 << 21, 64), POOL)]


def pair_time(a, b):
    """mean latency of ROUNDS alternating accesses to a and b, with Gaussian timing noise"""
    dram, total = Dram(), 0.0
    for _ in range(ROUNDS):
        for x in (a, b):
            total += dram.access(x)[1] + rng.gauss(0, NOISE)
    return total / (2 * ROUNDS)


# phase 1: group addresses that conflict with a reference address (same bank, other row)
sets, left, timed = [], list(pool), 0
while left:
    ref = left.pop(0)
    timed += len(left)
    same = [x for x in left if pair_time(ref, x) > THRESHOLD]
    left = [x for x in left if x not in same]
    sets.append([ref] + same)
big = [s for s in sets if len(s) >= 4]


# phase 2: XOR functions of bits 6-20 that are constant inside every set but not across sets
def parity(a, mask):
    return bin(a & mask).count("1") & 1


found = []
for n in (1, 2, 3):
    for bits in combinations(range(6, 21), n):
        mask = sum(1 << b for b in bits)
        inside = all(len({parity(a, mask) for a in s}) == 1 for s in big)
        if inside and len({parity(s[0], mask) for s in big}) == 2:
            found.append(mask)


def span(basis):
    out = {0}
    for m in basis:
        out |= {x ^ m for x in out}
    return out


basis = []
for m in found:                                   # fewest bits first; drop linear combinations
    if m not in span(basis):
        basis.append(m)

name = lambda m: " ^ ".join(f"a{b}" for b in range(21) if m >> b & 1)
print(f"seed {SEED}: {POOL} addresses in one 2 MiB page, {ROUNDS} alternations per pair, noise sd {NOISE:.0f} ns")
print(f"pairs timed: {timed}")
print(f"same-bank sets with at least 4 addresses: {len(big)}, sizes {sorted(map(len, big), reverse=True)}")
print(f"functions constant on every set: {len(found)}")
print("independent functions:")
for m in basis:
    print("  " + name(m))
right = all(len({locate(a)[:2] for a in s}) == 1 for s in big)
print(f"every set lies in one (rank, bank) of the model: {right}")
```

</details>

```text output-of="drama"
seed 2026: 256 addresses in one 2 MiB page, 20 alternations per pair, noise sd 10 ns
pairs timed: 2216
same-bank sets with at least 4 addresses: 16, sizes [26, 23, 19, 19, 19, 16, 16, 16, 15, 15, 14, 13, 10, 9, 8, 5]
functions constant on every set: 7
independent functions:
  a16
  a13 ^ a17
  a14 ^ a18
  a15 ^ a19
every set lies in one (rank, bank) of the model: True
```

The 256 addresses fall into 16 sets, one per rank and bank. Seven functions are constant on every set: the four of the mapping and three more, $a_{16}$ XORed with each pair, which are combinations of the four and are dropped. What remains is the mapping itself. The method cannot tell a bank bit from a rank bit, which, as DRAMA notes, no attack needs.

**Results.** With the functions known, DRAMA built a covert channel through the row buffer that reached a capacity of 2.1 Mbit/s between processes (a raw rate of 2.4 Mbit/s with 1.8% bit errors), and 596 kbit/s with 0.4% errors between two virtual machines on different sockets of a server. As a side channel, it detected each keystroke typed into Firefox's address bar from row hits on addresses that share a row with the browser's data. The functions also made Rowhammer practical on DDR4: a widely used hammering program that guesses row positions found no bit flips in 4 days on their Skylake machine, while hammering with the correct functions flipped bits within minutes, and on another DDR4 module the first flip came after 16 seconds and then about one every 12 seconds.

**Defences and their cost.** Forbidding `clflush` to user programs leaves eviction as a slower substitute, which may break the covert channel but not the reverse engineering or the side channel. Restricting the cycle counter fails because other timers exist, and constant-time DRAM would cost far too much performance. A multi-socket server can give each virtual machine one processor and only that processor's memory, giving up the benefits of sharing. Rowhammer defences have [a chapter of their own](/rowhammer-defences).

<Quiz id="q6" />

<Quiz id="q7" />

## A last exercise: who can see what {#last-exercise}

A victim runs on core 0 of a two-socket server. Three attackers share no memory with it: one runs on the other hardware thread of core 0, one on core 1 of the same socket, one on a core of the other socket. Using this chapter, decide which attackers can observe each of the following: the victim's entries in the L1 dTLB and STLB; the PTE lines its walks bring into the L1 data cache and the last-level cache; the lines the L1 prefetchers fetch for it; and its activity in the DRAM row buffers.

> [!SOLUTION] Show solution
>
> 1. **Sibling hardware thread.** It shares the core, so it shares the L1 dTLB and STLB, the L1 data cache with the PTE lines and the L1 prefetchers' lines, the socket's last-level cache and DRAM. It sees everything on the list.
> 2. **Another core, same socket.** TLBs, L1 caches and L1 prefetchers are private to core 0, so it sees none of them. It shares the last-level cache, so it can watch PTE lines there, as AnC does, and it shares DRAM, so it can watch the row buffers.
> 3. **Another socket.** It shares no cache with the victim, only the DRAM. Of the list, it sees only the row buffers, the setting DRAMA was built for.

The [next chapter](/smt-and-shared-microarchitectural-state) turns this exercise into a full table of shared state, adding execution ports and predictors, and records for each structure whether a context switch or a change of privilege clears it.

## Sources {#sources}

- Gras, Razavi, Bos and Giuffrida, "Translation Leak-aside Buffer", USENIX Security 2018 (TLBleed).
- Gras, Razavi, Bosman, Bos and Giuffrida, "ASLR on the Line: Practical Cache Attacks on the MMU", NDSS 2017 (AnC).
- Pessl, Gruss, Maurice, Schwarz and Mangard, "DRAMA: Exploiting DRAM Addressing for Cross-CPU Attacks", USENIX Security 2016.
- Xu, Cui and Peinado, "Controlled-Channel Attacks", IEEE S&P 2015; Kim et al., "Flipping Bits in Memory Without Accessing Them", ISCA 2014; Kocher et al., "Spectre Attacks", IEEE S&P 2019.
- Intel's optimization reference manual and software developer's manual; Micron's 4 Gb DDR4 data sheet; the RISC-V privileged specification.
