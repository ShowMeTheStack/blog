---
title: "Memory Encryption Engines III: Counter Trees, Split Counters and the SGX Memory Encryption Engine"
slug: "counter-trees-and-sgx-mee"
date: "2026-12-23"
updated: "2026-12-23"
description: "How the SGX memory encryption engine protects DRAM with a tree of counters and embedded MACs, what its tree costs in space and memory traffic, and how split, variable-arity and morphable counters shrink the tree while keeping counter overflows rare."
tags: [hardware-security, memory-encryption, integrity-tree, counter-tree, sgx, split-counters, vault, morphable-counters]
series: "hardware-security"
series_order: 141
teaches: [hws-sgx-mee-counter-tree, hws-split-counters, hws-counter-overflow-handling, hws-variable-arity-trees]
mentions: [hws-merkle-tree-memory, hws-epc-and-epcm]
prerequisites: [memory-integrity-and-replay-protection]
merged_from: []
---

An engine that encrypts memory in counter mode needs a fresh counter for every write of every line, and a MAC that binds the line to its address and counter. The previous chapter showed that the counters themselves must be protected, because an attacker who rolls back a line together with its counter and its MAC presents a state that was once valid. A tree over the counters, with its root on the chip, stops that replay. This chapter is about how real engines build that tree and how much it costs.

The first part follows the engine that Intel built into its first SGX processors, which Shay Gueron described in 2016. Its tree stores counters instead of hashes, and each node carries a MAC computed under a counter held by its parent. The second part asks how to make such a tree smaller and shallower. Split counters, VAULT and morphable counters pack more and smaller counters into each 64-byte line, and each design has to say what happens when a small counter runs out.

**Prerequisites:** [Memory integrity and replay protection](/memory-integrity-and-replay-protection) for per-line MACs, replay and the Merkle tree over versions, and [cipher modes for memory](/cipher-modes-for-memory-and-storage#ctr) for counter mode.

## From a hash tree to a counter tree {#counter-tree}

In a [Merkle tree over versions](/memory-integrity-and-replay-protection#merkle), each node holds the hashes of its children. A 64-byte line holds eight 64-bit hashes, so the tree has arity 8, and checking a node means hashing it and comparing the result with the slot in its parent. The root hash stays on the chip.

A **counter tree** keeps the same shape but stores different things. Each node holds the counters of its children, and each node also carries its own MAC, computed with the on-chip key over the node's counters and one counter in the parent. That parent counter plays the role of a nonce: it changes every time the node is rewritten. To check a node, the engine recomputes its MAC from the node and the parent's counter and compares it with the MAC stored inside the node. The MAC is *embedded* in the node it protects, so the tree needs no separate line for hashes.

Why bother? A hash in a tree must be long, since an attacker who finds two node contents with the same hash can swap one for the other. A counter only has to be different from its earlier values, so it can be short as long as the engine handles the moment it runs out. Short counters mean more children per line and a shallower tree. Everything in the second half of this chapter builds on that fact.

### A toy tree with four lines {#toy-tree}

Gueron explains the engine with a two-level tree of arity 4, drawn in Figure 1. Four data lines $D_0, \dots, D_3$ each carry a tag $\mathrm{Tag}_i = \mathrm{MAC}(D_i, n_{0i})$. One node, $L_{00}$, holds the four counters $n_{00}, \dots, n_{03}$ and its own tag $\mathrm{Tag}_{00} = \mathrm{MAC}(n_{00}, \dots, n_{03}, n_{10})$. The root counter $n_{10}$ lives on the chip.

![A two-level counter tree. At the top, the root counter n10 sits in a box labelled on chip. Below it, the node L00 in DRAM holds four counters n00 to n03 and a tag, Tag00, computed over the four counters and n10. At the bottom, four data lines D0 to D3 in DRAM each carry a tag computed over the line and its counter. Arrows go from each counter to the line it protects.](figures/toy-counter-tree.svg)

*Figure 1. Gueron's toy counter tree. Only the root counter is trusted; every other value lives in DRAM, where an attacker can read and rewrite it.*

**Reading $D_0$** fetches $D_0$, $L_{00}$ and the root counter. The engine checks $\mathrm{Tag}_{00}$ against the four counters and $n_{10}$, which proves that $n_{00}$ is current, and then checks $\mathrm{Tag}_0$ against $D_0$ and $n_{00}$. Data reaches the cache only after both checks pass.

**Writing $D_2$** first runs the same check on the path ($D_2$, $L_{00}$). Then it increments $n_{02}$ and $n_{10}$, encrypts the new line, and recomputes $\mathrm{Tag}_2$ and $\mathrm{Tag}_{00}$ with the new counters.

The check before the write is easy to drop by mistake. Without it, an attacker can put an old $D_3$, its old tag and the old $n_{03}$ into DRAM and wait. When the processor next writes $D_2$, the engine computes a fresh $\mathrm{Tag}_{00}$ over all four counters, including the old $n_{03}$, and the replay becomes valid. The program below models the tree with HMAC-SHA256 cut to 56 bits as the MAC and tries four replays of $D_3$.

```python id="toy-core"
class ToyTree:
    def __init__(self):
        self.root = 0                          # on chip: the attacker cannot touch it
        self.n = [0, 0, 0, 0]                  # in DRAM: node L00
        self.data = ["empty"] * 4              # in DRAM
        self.tag = [mac("D", i, "empty", 0) for i in range(4)]
        self.tag00 = mac("L00", self.n, self.root)

    def read(self, i):
        if mac("L00", self.n, self.root) != self.tag00:
            raise Tamper("node L00 fails its tag")
        if mac("D", i, self.data[i], self.n[i]) != self.tag[i]:
            raise Tamper(f"line D{i} fails its tag")
        return self.data[i]

    def write(self, i, value, check_first=True):
        if check_first:
            self.read(i)                       # verify the path before changing it
        self.n[i] += 1
        self.root += 1
        self.data[i] = value
        self.tag[i] = mac("D", i, value, self.n[i])
        self.tag00 = mac("L00", self.n, self.root)
```

<details><summary>Full program</summary>

```python title="toy_tree.py"
# A two-level, 4-ary counter tree in the style of the SGX memory encryption engine.
# Data lines D0..D3 carry tags; the node L00 holds their counters n0..n3 and a tag over
# them and the root counter, which stays on chip. HMAC-SHA256 cut to 56 bits stands in
# for the engine's MAC.
import hashlib
import hmac

KEY = b"toy tree key"


def mac(*fields):
    msg = repr(fields).encode()
    return hmac.new(KEY, msg, hashlib.sha256).digest()[:7]


class Tamper(Exception):
    pass


class ToyTree:
    def __init__(self):
        self.root = 0                          # on chip: the attacker cannot touch it
        self.n = [0, 0, 0, 0]                  # in DRAM: node L00
        self.data = ["empty"] * 4              # in DRAM
        self.tag = [mac("D", i, "empty", 0) for i in range(4)]
        self.tag00 = mac("L00", self.n, self.root)

    def read(self, i):
        if mac("L00", self.n, self.root) != self.tag00:
            raise Tamper("node L00 fails its tag")
        if mac("D", i, self.data[i], self.n[i]) != self.tag[i]:
            raise Tamper(f"line D{i} fails its tag")
        return self.data[i]

    def write(self, i, value, check_first=True):
        if check_first:
            self.read(i)                       # verify the path before changing it
        self.n[i] += 1
        self.root += 1
        self.data[i] = value
        self.tag[i] = mac("D", i, value, self.n[i])
        self.tag00 = mac("L00", self.n, self.root)


def attack(name, replay, check_first=True):
    t = ToyTree()
    t.write(3, "balance=100")
    old = (t.data[3], t.tag[3], t.n[3], list(t.n), t.tag00)   # attacker's snapshot
    t.write(3, "balance=0")
    try:
        replay(t, old)
        t.write(2, "log entry", check_first)                 # the victim keeps working
        print(f"{name}: read D3 -> {t.read(3)}")
    except Tamper as e:
        print(f"{name}: detected, {e}")


def old_line(t, old):
    t.data[3], t.tag[3] = old[0], old[1]


def old_line_and_counter(t, old):
    old_line(t, old)
    t.n[3] = old[2]


def old_line_and_node(t, old):
    old_line(t, old)
    t.n, t.tag00 = list(old[3]), old[4]


attack("replay D3 and its tag", old_line)
attack("replay D3, tag and n3", old_line_and_counter)
attack("replay D3, tag and all of L00", old_line_and_node)
attack("replay D3, tag and n3, no check before the write", old_line_and_counter, False)
```

</details>

```text id="toy-out"
replay D3 and its tag: detected, line D3 fails its tag
replay D3, tag and n3: detected, node L00 fails its tag
replay D3, tag and all of L00: detected, node L00 fails its tag
replay D3, tag and n3, no check before the write: read D3 -> balance=100
```

Each successful defence fails at the lowest level the attacker did not roll back. Replaying the line alone fails at $\mathrm{Tag}_3$, because $n_{03}$ has moved on. Replaying the counter too fails at $\mathrm{Tag}_{00}$. Replaying the whole node also fails at $\mathrm{Tag}_{00}$, because the root counter on the chip has moved on, and no attacker can roll that back. The last line shows the engine without the check before the write, which accepts the old balance.

<Quiz id="q1" />

## The SGX memory encryption engine {#sgx-mee}

Intel's Software Guard Extensions keep enclave pages in a reserved part of DRAM, the [enclave page cache](/intel-sgx-enclaves-and-measurement#epc-epcm). Access checks in the processor keep software out of those pages, but they do nothing against an attacker who reads the DRAM chips or rewrites them through the memory bus. In 2016 Gueron described the hardware that closes this gap on the Skylake processors, the **memory encryption engine** (MEE) (IACR ePrint 2016/204).

**Threat model.** The adversary controls all software at every privilege level and can read, modify and replay any DRAM contents, including the engine's own metadata. Only the inside of the processor package is trusted. The engine sits beside the memory controller and handles every transfer into the protected range, at the granularity of 64-byte cache lines. If any check fails, it drops the transfer, so unverified data never reaches the cache, and locks the memory controller, which hangs the system until a reboot. At every boot the engine draws fresh random keys.

**Encryption.** Each line is encrypted with AES-128 in counter mode. A line is four 16-byte blocks, and block $j$ gets the counter block

$$
\mathrm{CTR}_j = 0^{36} \,\|\, x \,\|\, j \,\|\, y ,
$$

where $x$ is the line's address shifted right by 6 (a 34-bit value in a 40-bit physical address space), $j$ is a 2-bit block index and $y$ is the line's 56-bit **version**. So $36 + 34 + 2 + 56 = 128$ bits fill the AES input block, and a line costs four AES operations. The address makes equal data at different addresses look different, and the version makes equal data written twice at one address look different.

**MAC.** Every data line has a 56-bit tag, which Gueron calls a PD tag, over its ciphertext, address and version. The MAC is a Carter-Wegman MAC: a keyed multilinear hash of the eight 64-bit words of the line, XORed with AES of the address and version under a second key and cut to 56 bits. The [Carter-Wegman construction](/hashes-macs-and-lightweight-aead#carter-wegman) explains why this is secure when the nonce never repeats.

**The tree.** The versions are the leaves of a counter tree with arity 8. One 64-byte line holds eight 56-bit counters and a 56-bit MAC. Since $8 \times 56 + 56 = 504$, the MAC fits with 8 bits to spare: it is cut into eight 7-bit pieces, each stored next to a counter, as Figure 3 shows. The levels are:

- a **version line** holds the versions of 8 data lines (512 bytes of data) and a MAC over those versions and one counter in L0;
- an **L0 line** holds 8 counters, one per version line, and a MAC that uses a counter in L1 as its nonce; it covers 4 KiB of data;
- **L1** and **L2** repeat the pattern, covering 32 KiB and 256 KiB per line;
- **L3**, the top level, holds one counter per L2 line and sits in SRAM on the die. Nobody outside can touch it, so it needs no MAC.

The PD tags are stored eight to a line beside the versions, outside the tree. The tree protects the versions, and a version protects its tag, so the tags need no tree of their own. Figure 2 shows the chain for one data line.

![The chain of dependencies in the SGX engine for one data line. A 64-byte data line and its PD tag line sit at the bottom. Above the data line, a version line holds eight versions and a tag. Above it, L0, L1 and L2 lines in DRAM each hold eight counters and an embedded tag, and the L3 counters sit in on-die SRAM at the top. Labels give the data each line covers: 512 bytes for a version line, 4 KiB for L0, 32 KiB for L1 and 256 KiB for L2, and the size of each level for 96 MiB of data.](figures/sgx-mee-tree.svg)

*Figure 2. The SGX counter tree. Each arrow points from a counter to the line whose MAC uses it as the nonce; the walk for one read fetches one line per level.*

![Bit layouts of a 512-bit counter line in five designs. SGX: eight 56-bit counters, each followed by a 7-bit piece of the MAC and one unused bit. Split counters: a 64-bit major counter and sixty-four 7-bit minor counters. VAULT leaf before encryption: a 64-bit global counter and sixty-four 7-bit local counters. VAULT parent: a 64-bit hash, a 64-bit global counter and thirty-two 12-bit counters. MorphCtr: a 57-bit major counter, a 7-bit format field, 384 bits of minor counters and a 64-bit MAC.](figures/line-formats.svg)

*Figure 3. Five ways to fill a 512-bit counter line, drawn to scale. The more counters a line holds, the higher the arity of the tree.*

> [!DEEPER] Going deeper
>
> **Counters that count in a field.** The MEE does not add 1 to a counter. It treats a 56-bit counter as an element of the field $\mathbb{F}_{2^{56}}$ defined by $x^{56} + x^{55} + x^{35} + x^{34} + 1$, starts from the field's unit element and multiplies by $x$ at every increment. Because $x$ generates the field's multiplicative group, the value cycles through all $2^{56} - 1$ nonzero elements, so a counter can be incremented $2^{56} - 2$ times before it returns to its start. In hardware this is a 56-bit linear feedback shift register, which is cheaper than a 56-bit adder.
>
> **Keys and the MAC.** Each boot draws 768 random bits: a 128-bit encryption key, a 128-bit MAC key, and a 512-bit hash key made of eight 64-bit words $K_0, \dots, K_7$. The hash of a line is $\sum_j X_j \otimes K_j$ in $\mathbb{F}_{2^{64}}$, where $X_j$ are the eight 64-bit words of the line; for a counter line the bits that hold the embedded MAC are masked to zero first. One 64-bit polynomial multiplier does the eight products and the reduction. Gueron considered a 64-bit tag, which also fits beside eight 56-bit counters, and chose 56 bits so that counters, versions and tags share one 56-bit data path.

<Quiz id="q2" />

## Laying out the 128 MiB region {#mee-layout}

The engine reserves one contiguous range, 128 MiB by default, and splits it between data and metadata. The program below computes how many lines each level needs for 96 MiB of protected data, using the arity-8 rule of the tree.

```python id="sizes-layout"
# Sizes of counter trees. levels() divides a number of lines by each level's arity
# (the last arity repeats) until one node is left.
KIB, MIB, GIB, LINE = 2**10, 2**20, 2**30, 64


def levels(lines, arities):
    sizes, k = [], 0
    while not sizes or sizes[-1] > 1:
        a = arities[min(k, len(arities) - 1)]
        sizes.append(-(-(sizes[-1] if sizes else lines) // a))
        k += 1
    return sizes


# The SGX engine: 96 MiB of data, a 56-bit tag and a version per data line,
# then 8-ary levels L0, L1, L2, with L3 on chip.
data = 96 * MIB // LINE
tags = versions = data // 8
l0, l1, l2, l3 = levels(versions, [8])[:4]
for name, n in [("PD tags", tags), ("versions", versions), ("L0", l0), ("L1", l1),
                ("L2", l2), ("L3 (on chip)", l3)]:
    print(f"{name:13s}{n:8d} lines {n * LINE / KIB:8.0f} KiB")
```

```text id="layout-out"
PD tags        196608 lines    12288 KiB
versions       196608 lines    12288 KiB
L0              24576 lines     1536 KiB
L1               3072 lines      192 KiB
L2                384 lines       24 KiB
L3 (on chip)       48 lines        3 KiB
```

The figures match the layout Gueron publishes for a 128 MiB region. The tags and versions take 12 MiB each, L0 takes 1.5 MiB, L1 192 KiB and L2 24 KiB, and the 384 counters of L3 fill 3 KiB of a 4 KiB SRAM array. The hardware aligns each part to a power of two, so that the address of the version, tag or counter for any data line is a few address bits with ones in front. Each part therefore starts at the beginning of a power-of-two slot at the top of the region:

| Part | Size | Slot | Starts at offset |
|---|---|---|---|
| Protected data | 96 MiB | 128 MiB | 0x0000000 |
| Versions and PD tags | 24 MiB | 32 MiB | 0x6000000 |
| L0 | 1.5 MiB | 2 MiB | 0x7E00000 |
| L1 | 192 KiB | 256 KiB | 0x7FC0000 |
| L2 | 24 KiB | 32 KiB | 0x7FF8000 |
| L3 (on die) | 3 KiB | 4 KiB | 0x7FFF000 |

Each part uses three quarters of its slot and the gaps are left unused. In total the user sees 96 MiB of the 128 MiB, three quarters of the region, and the root needs only 4 KiB of SRAM. The protected data is $2^{15}$ times the size of the 3 KiB of root counters. SGX builds its enclave page cache inside that 96 MiB, and since the processor keeps its own structures such as the [page map](/intel-sgx-enclaves-and-measurement#epc-epcm) in the same reserved memory, applications get about 93 MB.

<Quiz id="q3" />

## What a read and a write cost {#walk-cost}

A read that misses the last-level cache and finds nothing in the engine fetches six lines from DRAM, and each of them adds to the [read latency](/memory-encryption-engines-confidentiality#latency) of the miss: the data line, its PD tag line, its version line, and one line each from L0, L1 and L2, plus one access to the SRAM for L3. That is five extra DRAM reads for every data read.

The engine therefore keeps a small **MEE cache** of versions and counters (not data and not PD tags). A value in that cache was verified when it was loaded and cannot be modified from outside, so it is as good as a root, and the walk stops at the first level it hits, as in [caching the tree](/memory-integrity-and-replay-protection#tree-caching):

| Walk stops at | Lines fetched from DRAM |
|---|---|
| version (cached) | 2: data and PD tag |
| L0 | 3 |
| L1 | 4 |
| L2 | 5 |
| nothing cached | 6 |

A write is dearer, since the engine must first verify the path (the check before the write) and then update a counter at every level up to the first cached one, recomputing each MAC on the way. Counting each write as a fresh encryption and tag, Gueron gives 5 AES operations (4 for the line and 1 for the MAC pad) and 10 field multiplications (8 for the hash and 2 for the reduction).

**Measured cost.** Gueron reports a preliminary experiment on an engineering sample: the 445.gobmk benchmark of SPEC CPU2006 ran inside an enclave with 10 inputs, chosen so that the enclave did almost nothing else costly, such as paging or leaving the enclave. With the engine active, the slowdown ranged from 2.2% to 14% and averaged 5.5%, growing with the number of cache misses.

**Are 56 bits enough?** The worst case for the engine is an attacker who drives writes as fast as the hardware allows. Gueron's limits are 1 AES block per cycle, 1 multiplication per cycle, a memory controller that moves 32 GiB per second, and a clock of 3.2 GHz. Each write costs 5 AES operations, 10 multiplications and two 64-byte lines of traffic, so the three limits allow

$$
\begin{aligned}
&\tfrac{3.2 \times 10^{9}}{5} = 640 \text{ million},\\
&\tfrac{3.2 \times 10^{9}}{10} = 320 \text{ million},\\
&\tfrac{32 \cdot 2^{30}}{128} = 2^{28} \approx 268 \text{ million}
\end{aligned}
$$

writes per second, and the memory controller is the bottleneck. Rolling one 56-bit counter over takes $2^{56}$ writes, which is $2^{56} / 2^{28} = 2^{28}$ seconds, about 8.5 years of nothing but writes to one line. A forgery is a blind guess of a 56-bit tag, and each wrong guess locks the machine, so each attempt costs a reboot. With an optimistic 1 ms per reboot, the expected $2^{56}$ attempts take about 2.3 million years.

> [!DEEPER] Going deeper
>
> **The confidentiality bound.** Gueron proves that an attacker who sees $q$ encrypted lines distinguishes them from random with advantage at most $\varepsilon_{\mathrm{AES}}(q) + q^2 / 2^{125}$; the exponent is 125 because each line uses four AES blocks, so $q$ lines give $4q$ blocks and $(4q)^2 / 2^{129} = q^2 / 2^{125}$. Even at $q = 2^{56}$ lines, which take about 8.5 years to collect at the $2^{28}$ writes per second computed above (keys are fresh at every boot), the second term is $2^{-13}$. The forgery bound shows that collecting tags first barely helps: with the longest possible trace the success probability stays near $2^{-56}$, so blind guessing is the attacker's best plan, and that is the plan the arithmetic above prices.
>
> **Why every part of the address is a bit field.** With natural alignment, the version of the data line at address $A$ sits in the version line whose index is $A[26{:}9]$, in field $A[8{:}6]$ of that line; its L0 counter is in line $A[26{:}12]$, field $A[11{:}9]$; L1 in line $A[26{:}15]$, field $A[14{:}12]$; and so on. Every pointer is a slice of the address with constant ones in front, so the engine needs no adder to find its metadata.

**Why the tree did not grow.** The tree's depth grows with the logarithm of the protected size, and every level adds a line to an uncached walk and a counter update to a write. With arity 8 throughout, protecting 64 GiB would take a tree 10 levels deep. Intel's later server processors took a different route. The Linux kernel's SGX documentation states that from Ice Lake on, SGX uses [Total Memory Encryption](/memory-encryption-engines-confidentiality#placement) instead of the MEE, and that these implementations have no integrity tree, "which means integrity and replay-attacks are not mitigated". The encryption there is [AES-XTS](/cipher-modes-for-memory-and-storage#xts), with no counters at all, and it allows an enclave page cache of up to 512 GB per socket. Sapphire Rapids added a per-line MAC back, which detects a modified line but still not a replayed one. The rest of this chapter follows the research designs that try to keep replay protection at that scale.

<Quiz id="q4" />

## Split counters {#split-counters}

Look again at what a counter costs. The [Bonsai tree](/memory-integrity-and-replay-protection#bonsai) of the previous chapter assumed one 64-byte counter block per 4 KiB page; this section shows how the counters fit. A 64-bit counter for every 64-byte line is 12.5% of memory, and in a cache of counters each 64-byte line covers only 8 data lines. Small counters would be cheaper but would run out. Some engines before 2006 handled a counter overflow by changing the key, which meant re-encrypting all of memory. Yan, Rogers, Englender, Solihin and Prvulovic noted in 2006 (ISCA) that re-encrypting 4 GB at 6.4 GB per second stalls the machine for 0.625 seconds, and proposed **split counters**.

A split counter has two parts. A large **major** counter is shared by all the lines of a page, and each line has its own small **minor** counter. The counter that goes into the counter block is the pair (major, minor). In Yan et al.'s layout one 64-byte line holds the counters of a 4 KiB page: one 64-bit major and 64 seven-bit minors, since $64 + 64 \times 7 = 512$ bits. That is 8 bits of counter per 64-byte line, or 1.5625% of memory, eight times less than 64-bit counters, and one cached counter line now covers 64 data lines.

**Problem.** A page's counter line holds major 41 and the minor of line 9 is 126. Line 9 is written twice. What counter pairs encrypt the two writes, and what else must the engine do?

> [!SOLUTION] Show solution
>
> 1. The first write increments the minor to 127, the largest 7-bit value, and the line is encrypted under the pair (41, 127).
> 2. The second write would need minor 128, which does not fit in 7 bits. The minor overflows.
> 3. The engine increments the major to 42 and resets all 64 minors to 0. Line 9 is encrypted under (42, 0).
> 4. Every other line of the page was encrypted under major 41 and its old minor, but the counter line now stores only the major 42 and minors of 0. Their stored counters no longer describe them, so each one must be read, decrypted with its old pair and written back under (42, 0). That is 64 lines re-encrypted for one overflow.
> 5. No pair repeats: all pairs with major 42 are new, because the major only grows.

The major counter is large enough never to run out. Even if one page overflowed after every 128 writes and took a billion writes per second, its 64-bit major would last about 75,000 years.

<Quiz id="q5" />

## When a minor counter overflows {#overflow}

The price of a split counter is the re-encryption on overflow: with 64 minors per line, one overflow costs 64 line reads and 64 line writes. Yan et al. made that price small in three ways. Re-encryption covers one page, a few thousand cycles of work instead of a stall of all memory. Lines of the page already in the processor's caches need no read, because their plaintext is on chip; in their simulations 48% of a page's lines were on chip when it overflowed. And a small set of registers tracks which lines of a page are already done, so normal work continues during the re-encryption. They also observed that a page is re-encrypted only as often as its *busiest* line overflows, while a global counter would force re-encryption at the rate of the busiest line anywhere. With 7-bit minors, their scheme needed 0.3% of the re-encryption work of 8-bit counters per line, the average page re-encryption took 5717 cycles, and the combination of split counters with GCM tags slowed SPEC CPU2000 by 5% on average, against 8% for the same tags with 64-bit counters and 20% for the earlier scheme they compared against.

How often a block overflows depends on how writes fall across its lines. The simulation below runs three write traces over 512 lines (32 KiB) of memory: *stream* writes every line in turn, as a copy loop does; *sparse* sends every write to 8 hot lines, two per 128-line group; *mixed* sends half of the writes to the hot lines and half to random lines, from a generator seeded with 2026. It compares split counters with 64 and 128 lines per block (SC-64 and SC-128 in the table), and a simplified model of the morphable counters described below. A block counts one overflow each time it must restart its counters, and that costs as many re-encrypted lines as the block covers.

```python title="overflow_sim.py"
# Overflows of four counter organisations on three write traces over 512 lines (32 KiB).
import random
from counters import Morph, Split

LINES, WRITES = 512, 204_800
HOT = [g * 128 + off for g in range(4) for off in (5, 70)]      # 8 hot lines
rng = random.Random(2026)
traces = {
    "stream": [w % LINES for w in range(WRITES)],
    "sparse": [HOT[w % len(HOT)] for w in range(WRITES)],
    "mixed": [rng.choice(HOT) if rng.random() < 0.5 else rng.randrange(LINES)
              for _ in range(WRITES)],
}
designs = {"SC-64, 7-bit": lambda: Split(64, 7), "SC-64, 6-bit": lambda: Split(64, 6),
           "SC-128, 3-bit": lambda: Split(128, 3), "MorphCtr-128": lambda: Morph(128)}
print(f"{WRITES} writes per trace: overflows / lines re-encrypted per 1000 writes")
print(" " * 14 + "".join(f"{t:>17s}" for t in traces))
for name, make in designs.items():
    n, row = make().n, []
    for trace in traces.values():
        blocks = [make() for _ in range(LINES // n)]
        costs = [blocks[a // n].write(a % n) for a in trace]
        over = sum(1 for c in costs if c)
        row.append(f"{over:7d} /{1000 * sum(costs) / WRITES:7.1f}")
    print(f"{name:14s}" + "".join(row))
```

<details><summary>Full program</summary>

```python title="counters.py"
# Counter blocks for the overflow simulation. A block holds the counters of n data lines;
# write(i) advances the counter of line i and returns how many lines must be re-encrypted
# (0 when nothing overflows, n when the whole block restarts under a new base).


class Split:
    """Split counters (Yan et al. 2006): one major counter per block, n minors of `bits` bits.
    A line's counter is the pair (major, minor)."""

    def __init__(self, n, bits):
        self.n, self.top = n, (1 << bits) - 1
        self.major, self.minor = 0, [0] * n

    def write(self, i):
        if self.minor[i] < self.top:
            self.minor[i] += 1
            return 0
        self.major += 1                  # overflow: a major never used before,
        self.minor = [0] * self.n        # so every line of the block is re-encrypted
        return self.n


class Morph:
    """A simplified MorphCtr-128 (Saileshwar et al. 2018). A line's counter is base + minor.
    While at most 64 minors are non-zero they share 256 bits (zero counter compression):
    each gets the paper's size for k (16 bits up to 16, then 8, 7, 6, 5, 4 bits up to 64).
    Otherwise every minor has 3 bits, and a minor that would overflow first tries rebasing:
    the base moves up by the smallest minor and every minor moves down by it, which changes
    no line's counter. The base has 7 bits, as in the paper. This model keeps one base for
    the whole block (the paper's 4 KiB-page design keeps one per 64 minors)."""

    def __init__(self, n=128):
        self.n, self.base, self.minor = n, 0, [0] * n
        self.nonzero, self.big = 0, 0    # count of non-zero minors, largest minor

    def top(self):
        k = self.nonzero
        sizes = [(16, 16), (32, 8), (36, 7), (42, 6), (51, 5), (64, 4)]
        return (1 << next(b for m, b in sizes if k <= m)) - 1 if 0 < k <= 64 else 7

    def write(self, i):
        self.nonzero += self.minor[i] == 0
        self.minor[i] += 1
        self.big = max(self.big, self.minor[i])
        if self.big <= self.top():
            return 0
        low = min(self.minor)
        if 0 < low and self.base + low <= 127:   # rebasing within the 7-bit base
            self.base += low
            self.minor = [m - low for m in self.minor]
            self.nonzero = sum(1 for m in self.minor if m)
            self.big -= low
            if self.big <= self.top():
                return 0
        self.base += self.big            # overflow: past every value used so far
        if self.base > 127:              # a base past 7 bits restarts at 0
            self.base = 0                # under a new major
        self.minor = [0] * self.n
        self.nonzero, self.big = 0, 0
        return self.n
```

</details>

```text id="sim-out"
204800 writes per trace: overflows / lines re-encrypted per 1000 writes
                         stream           sparse            mixed
SC-64, 7-bit       24 /    7.5   1600 /  500.0    814 /  254.4
SC-64, 6-bit       48 /   15.0   3200 / 1000.0   1631 /  509.7
SC-128, 3-bit     228 /  142.5  13652 / 8532.5   8115 / 5071.9
MorphCtr-128       12 /    7.5      0 /    0.0   1806 / 1128.8
```

The simulated numbers follow the bit counts. On the stream, every line of a block is written equally often, so a 7-bit block restarts about once per 128 passes, and the 512 lines see 400 passes. Each bit removed from the minors doubles the overflows. The sparse trace is the hard case for split counters: one hot line overflows its block every 128 writes and drags 63 cold lines into the re-encryption, so 7-bit SC-64 re-encrypts 500 lines per 1000 writes. With 3-bit minors and 128 lines per block the cost becomes 8532.5 lines per 1000 writes, which no engine could afford. That is the obstacle to packing more counters into a line, and the next two designs attack it from two sides.

<Quiz id="q6" />

## VAULT: a different arity at each level {#vault}

Taassori, Shafiee and Balasubramonian proposed VAULT in 2018 (ASPLOS) to let SGX protect all of memory instead of a small reserved region. Their starting point is that SGX's tree, with arity 8 throughout, is 10 levels deep for 64 GiB, and that a tree of split counters can be much flatter. But in a counter tree, the counters in the upper levels count writes to whole subtrees, so they advance far faster than the leaves. Small counters in the upper levels would overflow constantly, and an overflow in an interior node forces the engine to recompute the MACs of all its children.

VAULT therefore gives each level its own split. Every node is a 64-byte line with a 64-bit hash, computed as in SGX over the node and a counter in its parent, a 64-bit global counter shared by the node's children, and local counters that fill the remaining 384 bits:

| Level | Local counters | Arity | Counters per node |
|---|---|---|---|
| leaf (counters of data lines) | 6-bit | 64 | $64 \times 6 = 384$ bits |
| parent of a leaf | 12-bit | 32 | $32 \times 12 = 384$ bits |
| all higher levels | 24-bit | 16 | $16 \times 24 = 384$ bits |

For 64 GiB this tree is 7 levels deep, against 9 for a tree of split counters with arity-8 hashes above them and 10 for SGX's tree. The leaf level, which is the largest, takes 1.6% of memory instead of 12.5%.

The leaf is the weak spot, since a 6-bit minor overflows after 64 writes and costs 64 reads and 64 writes to fix. VAULT removes the hash from the leaf and instead uses the 76-bit counter in its parent (64-bit global plus 12-bit local) as the key that encrypts the leaf line. A forged or replayed leaf then decrypts to random counters, which make the data line's own MAC fail. The 64 freed bits give each leaf counter 7 bits, which halves the overflows, at a price of 40 to 80 cycles to decrypt the leaf before the data's MAC can be checked.

**The MACs.** With a flatter tree, the per-line data MACs become the largest metadata: a 64-bit MAC per 64-byte line is 12.5% of memory. VAULT shares one MAC among a group of 4 or 8 lines, which cuts that to 3.1% or 1.6%, and compresses each line before encryption: if the 512-bit line compresses to 448 bits or fewer, its own 64-bit MAC travels inside the line and the shared MAC is not needed for it. The authors call this SMC (shared MAC with compression). One bit per line must record whether it was stored compressed, and VAULT takes it from the leaf counter, which goes back to 6 bits.

In their simulations, extending SGX's tree to cover all of memory made programs 1.71 times slower than an unprotected machine and cost 25% of capacity. VAULT with SMC protected all of memory with a slowdown of 1.5 times and a capacity overhead of less than 4.7%, and against the SGX baseline that had to page enclave memory in and out of its small region, they report a 3.7 times speedup.

<Quiz id="q7" />

## Morphable counters {#morphable}

Saileshwar, Nair, Ramrakhyani, Elsasser, Joao and Qureshi asked in 2018 (MICRO) why every counter in a line gets the same number of bits. When they looked at which counter lines overflowed with SC-64, most were in one of two states: only a few counters in the line were in use, or all of them were in use and advanced together, as in a streaming loop. **Morphable counters** (MorphCtr) pack 128 counters into one 64-byte line and choose a format to suit each case. A line holds a 57-bit major counter, a 7-bit format field, 384 bits of minor counters and a 64-bit MAC, and a counter's value is major plus minor.

**Zero counter compression (ZCC)** handles sparse use. A 128-bit bit vector marks which minors are nonzero, and the remaining 256 bits are shared among only those. The counter size depends on how many are nonzero: up to 16 nonzero counters get 16 bits each, up to 32 get 8 bits, up to 36 get 7, up to 42 get 6, up to 51 get 5 and up to 64 get 4. Above 64 nonzero counters, the line switches to a uniform format of 128 three-bit minors.

**Rebasing** handles uniform use. When a minor at its maximum must grow and every minor in the group is nonzero, the engine adds the smallest minor to the base and subtracts it from every minor. Figure 4 shows the paper's example: base 100 and minors 5, 6, 7 and 7 give counters 105, 106, 107 and 107. The third line is written and needs 108, which a 3-bit minor cannot hold. A reset would move every line to 108 and re-encrypt all of them. Rebasing moves the base to 105 and the minors to 0, 1, 3 and 2, so the counters are 105, 106, 108 and 107, and only the written line changed. When some minor is still zero, rebasing is impossible and the line resets the usual way, with the major advanced by the largest minor plus one so that no value repeats. For 4 KiB pages the paper keeps two 7-bit bases, one per 64 minors, which the shorter 49-bit major makes room for. When a base itself would pass 7 bits, both bases and all minors reset and the major advances by two, with 128 re-encryptions.

![Two ways to handle a counter that runs out, on a block with major counter 100 and four 3-bit minor counters 5, 6, 7 and 7, whose effective values are 105, 106, 107 and 107. The third line is written and needs the value 108. Top: the classic split-counter overflow sets the major to 108 and every minor to 0, so all four effective values become 108 and all four lines must be re-encrypted. Bottom: rebasing moves the base up by the smallest minor, 5, to 105 and subtracts 5 from every minor, giving 0, 1, 3 and 2, so the effective values are 105, 106, 108 and 107 and only the written line changed.](figures/overflow-rebasing.svg)

*Figure 4. Overflow handling on a block with 3-bit minor counters. A reset changes the counter of every line in the block; rebasing changes only the line that was written.*

With 128 counters per line at every level, the tree for 16 GiB shrinks from 4 MB and 4 levels with SC-64 to 1 MB and 3 levels, against 8.5 MB and 6 levels for VAULT. On 28 memory-intensive workloads from SPEC CPU2006 and the GAP graph suite, the authors report that MorphCtr-128 ran 6.3% faster on average than SC-64 (up to 28.3%) and 13.5% faster than VAULT. SC-128 with plain 3-bit minors suffered 7.4 times as many overflows as SC-64, while MorphCtr-128 with both formats had 1.6 times fewer.

The simulation in the [previous section](#overflow) shows both effects and the limit. On the stream, rebasing absorbs every minor overflow until the 7-bit base itself runs out, about once per 128 passes, so MorphCtr-128 restarts 12 times: 7.5 re-encrypted lines per 1000 writes, the same as SC-64 with 7-bit minors and half of SC-64 with 6-bit minors. On the sparse trace each hot line holds a 16-bit counter and nothing overflows. On the mixed trace, where cold lines are scattered and hot lines are busy, the line is neither sparse nor uniform: it uses 3-bit counters with some minors still at zero, and the simplified MorphCtr-128 overflows 1806 times, more than SC-64 with 6-bit minors. The paper reports the same weakness for a few workloads, such as GemsFDTD, whose counters are neither sparse nor uniform. Its model also keeps two bases where ours keeps one.

![Two panels comparing five integrity-tree designs. Top: depth of the tree for 64 GiB of memory, from 10 levels for SGX's 8-ary tree, 9 for split counters under an 8-ary hash tree and 7 for VAULT, down to 5 for SC-64 and MorphCtr-128. Bottom, on a logarithmic scale: size of the tree above the leaf counters for 16 GiB, from 292.57 MiB for the SGX tree down to 1.01 MiB for MorphCtr-128.](figures/tree-depth.svg)

*Figure 5. Depth and size of five trees. Higher arity at the bottom of the tree shrinks every level above it.*

The end of the sizing program from the [layout section](#mee-layout) computes these numbers with the same `levels` function.

```python id="sizes-compare"
# Tree depth for 64 GiB and tree size above the leaf counters for 16 GiB.
for name, ar in [("SGX, 8-ary", [8]), ("split + hash tree", [64, 8]),
                 ("VAULT 64/32/16", [64, 32, 16]), ("SC-64", [64]),
                 ("MorphCtr-128", [128])]:
    deep = len(levels(64 * GIB // LINE, ar))
    above = levels(16 * GIB // LINE, ar)[1:]
    print(f"{name:18s} depth {deep:2d}   above leaves: {len(above)} levels,"
          f" {sum(above) * LINE / MIB:.2f} MiB")
```

```text id="compare-out"
SGX, 8-ary         depth 10   above leaves: 9 levels, 292.57 MiB
split + hash tree  depth  9   above leaves: 8 levels, 36.57 MiB
VAULT 64/32/16     depth  7   above leaves: 6 levels, 8.53 MiB
SC-64              depth  5   above leaves: 4 levels, 4.06 MiB
MorphCtr-128       depth  5   above leaves: 3 levels, 1.01 MiB
```

The computed depths agree with the 10, 9 and 7 levels of the VAULT paper, and the sizes with the 4 MB, 1 MB and 8.5 MB of the MorphCtr paper.

<Quiz id="q8" />

## A last exercise: size a tree for 1 GiB {#last-exercise}

An engine must protect 1 GiB in 64-byte lines with a 4 KiB SRAM for the top of its tree. Compare an SGX-style tree (one 56-bit version per data line in a 64-bit slot, arity 8 above) with a tree of 64-ary split counters at every level. For each, find the size of the leaf counters, the number of tree levels left in DRAM, and the DRAM lines a read fetches when nothing is cached, counting the data line and one line of tags.

> [!SOLUTION] Show solution
>
> 1. 1 GiB holds $2^{30} / 2^{6} = 2^{24}$ data lines. The SRAM holds $4096 / 64 = 64$ lines, so a level of 64 lines or fewer can live on the chip.
> 2. **SGX style.** Versions: $2^{24} / 8 = 2^{21}$ lines, which is 128 MiB, 12.5% of the data. The levels above have $2^{18}$, $2^{15}$, $2^{12}$, $2^{9}$ and $2^{6} = 64$ lines. The last fits in SRAM, so 5 levels stay in DRAM (versions and four counter levels).
> 3. An uncached read fetches the data line, its tag line and one line from each of the 5 DRAM levels: $2 + 5 = 7$ lines.
> 4. **64-ary split counters.** Leaves: $2^{24} / 64 = 2^{18}$ lines, which is 16 MiB, 1.5625% of the data. Above them come $2^{12}$ lines and then $2^{6} = 64$ lines, which fit in SRAM, so 2 levels stay in DRAM.
> 5. An uncached read fetches $2 + 2 = 4$ lines, and the leaf counters take eight times less space. The price is the overflow handling of the earlier sections: 6- or 7-bit minors at the leaves, and wider counters, as in VAULT, in the upper levels that count many more writes.

The next chapter moves from servers to small chips, where the question is how much of this metadata a microcontroller with a few hundred kilobytes of SRAM can afford: [memory encryption for small cores](/memory-encryption-for-small-cores).

## Sources {#sources}

- Gueron, "A Memory Encryption Engine Suitable for General Purpose Processors", IACR Cryptology ePrint Archive, report 2016/204, 2016.
- Yan, Rogers, Englender, Solihin and Prvulovic, "Improving Cost, Performance, and Security of Memory Encryption and Authentication", ISCA 2006.
- Taassori, Shafiee and Balasubramonian, "VAULT: Reducing Paging Overheads in SGX with Efficient Integrity Verification Structures", ASPLOS 2018.
- Saileshwar, Nair, Ramrakhyani, Elsasser, Joao and Qureshi, "Morphable Counters: Enabling Compact Integrity Trees for Low-Overhead Secure Memories", MICRO 2018.
- The Linux kernel documentation, "Software Guard eXtensions (SGX)", section on encryption engines.
