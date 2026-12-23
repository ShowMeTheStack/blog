---
title: "Memory Encryption Engines II: Integrity, Replay and Merkle Trees"
slug: "memory-integrity-and-replay-protection"
date: "2026-12-23"
updated: "2026-12-23"
description: "How a memory engine notices that DRAM was changed, moved or rolled back: a MAC on every line that binds address, version and ciphertext, why replay needs trusted versions, hash trees that protect them from a small on-chip root, Bonsai Merkle trees over the versions only, and caching tree nodes on chip."
tags: [hardware-security, memory-encryption, integrity, replay, merkle-tree, bonsai-merkle-tree, mac]
series: "hardware-security"
series_order: 140
teaches: [hws-memory-mac-per-line, hws-replay-attack-on-memory, hws-merkle-tree-memory, hws-bonsai-merkle-tree, hws-tree-caching]
mentions: [hws-hmac-construction, hws-tag-truncation]
prerequisites: [memory-encryption-engines-confidentiality]
merged_from: []
---

The previous chapter placed an encryption engine between the last-level cache and the memory controller, so that the DRAM chips and the bus to them only ever carry ciphertext. That stops an attacker with a bus probe or a frozen memory module from reading secrets. It does nothing against an attacker who writes to DRAM. Counter mode is malleable: flipping one ciphertext bit flips the same plaintext bit after decryption. XTS turns any change into a random-looking 16-byte block, which the processor accepts all the same. An attacker who cannot read the data can still change it, move it, or put back an old copy.

This chapter adds integrity to the engine in three steps: a tag on every line, a version that makes the tag fresh, and a hash tree that protects the versions when there are too many of them to keep on chip. Two papers shaped these designs and are told in full here: the hash trees with caching of Gassend, Suh, Clarke, van Dijk and Devadas (HPCA 2003), and the Bonsai Merkle trees of Rogers, Chhabra, Prvulovic and Solihin (MICRO 2007).

**Prerequisites:** [Memory encryption engines I](/memory-encryption-engines-confidentiality) for [where the engine sits](/memory-encryption-engines-confidentiality#placement) and [how counter mode uses a per-line version](/memory-encryption-engines-confidentiality#ctr-line), [HMAC](/hashes-macs-and-lightweight-aead#hmac) and [how short a tag can be](/hashes-macs-and-lightweight-aead#tag-truncation), and [why encryption needs a tag](/crypto-essentials-for-hardware-security#integrity).

## Three ways to tamper with a line {#attacks}

The [memory-encryption threat model](/physical-attacks-on-memory#threat-model) puts the trust boundary at the edge of the processor package. The caches, the registers and the engine's key are inside and trusted. The DRAM chips, the memory bus and any device that can reach memory by DMA are outside, and between any two accesses of the processor the attacker may read or rewrite any of them. The attacker cannot look inside the chip and does not know the key.

Elbaz, Champagne, Gebotys, Lee, Potlapally and Torres, in their 2009 survey of memory-authentication hardware, name three active attacks such an attacker can mount on encrypted memory, the ones [the threat-model chapter](/physical-attacks-on-memory#active-attacks) introduced. Take a line at address 4096 that holds an account balance of 100, and a line at address 8192 that holds 999.

1. **Spoofing.** The attacker replaces the ciphertext of the line with a value of their choosing. Without a check, the engine decrypts whatever it finds and hands the result to the core. Under counter mode the attacker can even flip chosen plaintext bits without knowing the key.
2. **Splicing**, also called relocation. The attacker copies the valid ciphertext of one line to another address, here from 8192 to 4096. If the engine mixes the address into the keystream or the tweak, the copy decrypts to garbage at the new address, which the core still accepts. If it does not, the core reads 999 where 100 should be.
3. **Replay.** The attacker records the ciphertext at 4096 while it holds 100, waits until the program has spent 60 and written 40, and puts the old ciphertext back. The restored line was produced by the engine itself for this very address, so it decrypts correctly to the old balance of 100.

![Below a box for the processor chip, which holds the key, the caches and the engine, a dashed line marks the boundary to DRAM, where the attacker reads and writes. Three rows follow. Spoofing: the line at address 4096 is overwritten with forged bytes, next to the untouched line 8192 holding 999. Splicing: an arrow copies line 8192 into 4096. Replay: an arrow puts a saved copy of line 4096, taken when it held 100, back over the current value 40.](figures/attacks.svg)

*Figure 1. Spoofing changes a line, splicing moves a line, and replay restores an older copy of the same line.*

Encryption alone detects none of these. To stop all three, the engine must recognise on every read that the line is exactly the one it last wrote to that address. That sentence has three parts, the content, the address and the word "last", and each attack breaks one of them.

## A tag on every line {#line-mac}

The standard answer is a message authentication code over each line. When the engine writes a line back to DRAM, it computes a tag

$$
T = \mathrm{MAC}_K(A \,\|\, v \,\|\, C)
$$

over the line's physical address $A$ (written $a$ in the previous chapter; here $a$ is kept for the arity of a tree), its version $v$ and its ciphertext $C$, with a key $K$ that never leaves the chip, and it stores $T$ in DRAM with the line. On a read it fetches $C$ and $T$, recomputes the MAC and compares. A mismatch means the line was tampered with: the engine discards the data and raises a fault, so the core never consumes it.

![Three input boxes, address A, version v and ciphertext C, have arrows into a box labelled MAC with key K, and an arrow leads from it to the tag T. A note below says that C stops spoofing, A stops splicing, and v stops replay only if it is trusted.](figures/mac-binding.svg)

*Figure 2. What the per-line tag binds, and which attack each input answers.*

Each input closes one gap.

- **The ciphertext** stops spoofing. Any change to $C$ changes the MAC input, and without $K$ the attacker can only guess the new tag, with a chance of $2^{-t}$ per attempt for a $t$-bit tag.
- **The address** stops splicing. The line copied from 8192 carries a tag computed with $A = 8192$, while the engine recomputes the MAC with $A = 4096$.
- **The version** is meant to stop replay. It is the same per-line counter that counter mode already needs for its keystream, and the next section shows that it works only when the attacker cannot rewrite it.

The tag covers the ciphertext rather than the plaintext for two reasons. The check can start the moment the line arrives, in parallel with the XOR that decrypts it. And encrypt-then-MAC is the composition that is secure for any secure cipher and any secure MAC, as Bellare and Namprempre showed in 2000. If the engine runs several protection domains with [different keys](/memory-encryption-engines-confidentiality#multi-key), the domain's key identifier is bound into the tag in the same way.

**Where the tags go.** A 64-bit tag on a 64-byte line costs 12.5% more memory. An engine can keep the tags in a separate region, where one 64-byte block holds the tags of 8 neighbouring lines and is cached like any metadata, or in the spare bits of ECC memory, which arrive with the data at no extra access. Tags of 56 or 64 bits are enough because forging is an online attack: the attacker cannot test a guess without sending it through the engine, and an engine that [locks up after a failure](/hashes-macs-and-lightweight-aead#tag-truncation) allows only one guess per reboot.

The toy engine below keeps the ciphertext, tag and version of each line in a dictionary that plays the role of DRAM. To keep the programs to the standard library, a keyed SHA-256 stands in for AES in the keystream, the tag is HMAC-SHA-256 truncated to 64 bits, and the lines are 16 bytes long. A switch decides whether the engine takes the version from DRAM or from its own on-chip table.

```python id="engine-core"
class Engine:
    def __init__(self, trusted_versions):
        self.dram = {}                       # addr -> (ciphertext, tag, version)
        self.ver = {}                        # addr -> version, kept on chip
        self.trusted = trusted_versions

    def write(self, addr, text):
        v = self.ver.get(addr, 0) + 1        # a new version for every write
        self.ver[addr] = v
        c = xor(text.ljust(16).encode(), pad(addr, v))
        self.dram[addr] = (c, tag(addr, v, c), v)

    def read(self, addr):
        c, t, v_dram = self.dram[addr]
        v = self.ver[addr] if self.trusted else v_dram
        if not hmac.compare_digest(t, tag(addr, v, c)):
            return "FAULT (tag mismatch)"
        return xor(c, pad(addr, v)).decode().rstrip()
```

<details><summary>Full program: the toy engine</summary>

```python title="toymem.py"
# A toy memory engine. DRAM is a dict the attacker may edit; the key and,
# when trusted_versions is True, the version of every line stay on chip.
import hashlib
import hmac

KEY = bytes(range(16))                       # the engine's secret key (toy)


def pad(addr, ver):                          # counter-mode keystream for a line
    seed = KEY + addr.to_bytes(8, "little") + ver.to_bytes(8, "little")
    return hashlib.sha256(seed).digest()[:16]


def tag(addr, ver, c):                       # 64-bit MAC over address, version, ciphertext
    msg = addr.to_bytes(8, "little") + ver.to_bytes(8, "little") + c
    return hmac.new(KEY, msg, hashlib.sha256).digest()[:8]


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


class Engine:
    def __init__(self, trusted_versions):
        self.dram = {}                       # addr -> (ciphertext, tag, version)
        self.ver = {}                        # addr -> version, kept on chip
        self.trusted = trusted_versions

    def write(self, addr, text):
        v = self.ver.get(addr, 0) + 1        # a new version for every write
        self.ver[addr] = v
        c = xor(text.ljust(16).encode(), pad(addr, v))
        self.dram[addr] = (c, tag(addr, v, c), v)

    def read(self, addr):
        c, t, v_dram = self.dram[addr]
        v = self.ver[addr] if self.trusted else v_dram
        if not hmac.compare_digest(t, tag(addr, v, c)):
            return "FAULT (tag mismatch)"
        return xor(c, pad(addr, v)).decode().rstrip()
```

</details>

The attacker then plays the three attacks of Figure 1 against line 4096, once with the versions in DRAM and once with the versions on chip.

```python title="attacks.py"
# Spoofing, splicing and replay against the toy engine, with the versions
# first in DRAM (where the attacker can rewrite them) and then on chip.
from toymem import Engine

for trusted in (False, True):
    e = Engine(trusted)
    e.write(4096, "balance=100")
    e.write(8192, "balance=999")
    old = e.dram[4096]                       # the attacker records line 4096
    e.write(4096, "balance=40")
    print("versions on chip:" if trusted else "versions in DRAM:")
    print("  normal read:", e.read(4096))
    c, t, v = e.dram[4096]
    e.dram[4096] = (bytes([c[0] ^ 1]) + c[1:], t, v)
    print("  spoofed:    ", e.read(4096))    # one ciphertext bit flipped
    e.dram[4096] = e.dram[8192]
    print("  spliced:    ", e.read(4096))    # line 8192 copied to 4096
    e.dram[4096] = old
    print("  replayed:   ", e.read(4096))    # the old triple restored
```

```text id="attacks-out"
versions in DRAM:
  normal read: balance=40
  spoofed:     FAULT (tag mismatch)
  spliced:     FAULT (tag mismatch)
  replayed:    balance=100
versions on chip:
  normal read: balance=40
  spoofed:     FAULT (tag mismatch)
  spliced:     FAULT (tag mismatch)
  replayed:    FAULT (tag mismatch)
```

The tag catches the flipped bit and the moved line in both configurations. The replay succeeds when the versions sit in DRAM, and the program reads the old balance of 100.

<Quiz id="q1" />

## Replay: a valid line from the past {#replay}

Follow the replay step by step with the toy engine's numbers.

1. The program writes 100 to line 4096. The engine uses version 1, computes the ciphertext $C_1$ and the tag $T_1 = \mathrm{MAC}_K(4096 \,\|\, 1 \,\|\, C_1)$, and stores $(C_1, T_1, 1)$ in DRAM.
2. The attacker copies the triple $(C_1, T_1, 1)$.
3. The program writes 40. The engine uses version 2 and stores $(C_2, T_2, 2)$.
4. The attacker writes $(C_1, T_1, 1)$ back.
5. On the next read the engine takes the version from DRAM, finds 1, recomputes $\mathrm{MAC}_K(4096 \,\|\, 1 \,\|\, C_1)$, gets $T_1$ and accepts the line.

The tag proves that the engine once produced this triple for this address. It cannot say when. A MAC authenticates content and context, and freshness is a property of time, which the MAC never sees unless one of its inputs changes with every write and comes from somewhere the attacker cannot reach.

![A timeline of line 4096 with three points: write 100 with version 1, where the attacker records the line; write 40 with version 2; and the attacker putting back the version-1 copy. Two arrows lead from the last point to two outcome boxes. In the red box the version comes from DRAM: the engine reads version 1, the MAC over 4096, 1 and C1 equals T1, and the stale 100 is accepted. In the green box the version is on chip: the engine uses version 2, the MAC over 4096, 2 and C1 differs from T1, and the read faults.](figures/replay.svg)

*Figure 3. The same replay against two engines. Only a version the attacker cannot roll back makes the stale tag fail.*

With the version on chip, step 5 changes: the engine uses its own value 2, computes $\mathrm{MAC}_K(4096 \,\|\, 2 \,\|\, C_1)$, which differs from $T_1$, and faults. The program's second run shows exactly that.

**What the version must satisfy.** For each address and key, the version must never take the same value twice. If it did, a triple recorded at the earlier use of that value would carry a valid tag for the later one. A 64-bit version that is never reset is safe in practice: even incremented once every nanosecond, it would take about 585 years to wrap, as [the previous chapter](/memory-encryption-engines-confidentiality#ctr-line) worked out. Counter mode needs the same uniqueness for its keystream, so one counter per line serves both purposes.

**What on-chip versions cost.** One gibibyte of memory has $2^{30} / 64 = 2^{24}$ lines. At 8 bytes per version that is 128 MiB, far more than any on-chip memory, the figure [the previous chapter](/memory-encryption-engines-confidentiality#ctr-line) found for counter mode. A small protected region is a different matter: 256 KiB holds 4096 lines, whose versions fit in 32 KiB of SRAM, and engines for [microcontrollers and small SoCs](/memory-encryption-for-small-cores#budget) do keep them on chip.

For main memory the versions must live in DRAM, and something must stop the attacker from rolling them back. A MAC over the versions does not help, because it can be replayed together with them. What does not recurse is a value kept on chip. A single hash of all 128 MiB of versions, held in an on-chip register, would detect any rollback, but every read would have to rehash all of it. The hash tree is the compromise between these two extremes.

<Quiz id="q2" />

<Quiz id="q7" />

## Hash trees {#merkle}

Ralph Merkle invented hash trees in 1979, to let one public key sign many messages; his CRYPTO 1987 paper is the usual citation. Blum and colleagues proposed using them to check an untrusted memory in 1991, and Gassend and colleagues turned that into the hardware design that later engines refined. The protected memory is cut into chunks of one cache line. The hash of each chunk is stored as an entry in a parent node, nodes are grouped into 64-byte blocks, the hash of each block is stored in its own parent, and so on, until a single block remains at the top. The hash of that top block is the **root**, and it is the only value kept on chip.

Figure 4 shows eight lines, A to H, under a tree of arity 2, where each node holds two entries. To read line F, the engine:

1. hashes F and compares the result with F's entry in its parent node, which holds the hashes of E and F;
2. hashes that parent and compares it with the matching entry one level up;
3. hashes that node and compares it with the entry in the top node;
4. hashes the top node and compares it with the root register.

That is 3 node fetches and 4 hash computations for one read. A write to F changes F's entry, which changes the hash of its node, and so on up the path: the engine rewrites one entry per level and loads the new top hash into the root register.

![A binary hash tree. At the bottom, eight data lines labelled A to H. Above them four nodes, each holding two hashes. Above those two nodes, then one top node, and above the dashed chip boundary a root register. The path from line F up to the root is drawn in orange: F, the node holding the hashes of E and F, the node above it, the top node and the root. The node above the E-F node is shaded green and marked cached, showing where a read would stop if that node were already on chip.](figures/merkle-walk.svg)

*Figure 4. Verifying line F walks one node per level up to the root register. A node already cached on chip ends the walk early (the section on caching).*

**Why replay fails.** To roll back F, the attacker must also roll back its entry in the parent, since that entry is the hash of the old F. Then the parent's own hash changes, and so on to the top. At the root the attacker meets a value they cannot write. Every rollback is caught, unless the attacker finds a different node content with the same hash at some level, which for a good hash is a collision search.

> [!DEFINITION] Hash tree for memory
> A tree of arity $a$ over $N$ protected lines, with one 64-byte block per node and entries of $64/a$ bytes, has
> $$
> h = \lceil \log_a N \rceil
> $$
> levels of nodes above the data. An uncached read fetches $h$ nodes and computes $h + 1$ hashes; a write updates one entry per level. The nodes take about $N/(a-1)$ blocks, which is $1/(a-1)$ of the protected data.

The storage follows from a geometric series. The bottom level has $N/a$ blocks, the next $N/a^2$, and

$$
\frac{N}{a} + \frac{N}{a^2} + \cdots \approx \frac{N}{a-1}.
$$

**One gibibyte with arity 8.** With $N = 2^{24}$ lines and $a = 8$, the tree has $\lceil 24/3 \rceil = 8$ levels and about $2^{24}/7$ blocks, which is 146.3 MiB or 14.29% of the data. A program computes the same quantities for four arities.

```text id="tree-size-out"
lines: 16777216 = 2^24
Merkle tree over the data
arity  entry  levels  tree MiB  of data  fetches  hashes
    2   32 B      24    1024.0  100.00%       24      25
    4   16 B      12     341.3   33.33%       12      13
    8    8 B       8     146.3   14.29%        8       9
   16    4 B       6      68.3    6.67%        6       7
Bonsai tree over the counters (arity 8)
counters/block  leaf blocks  covers  levels  tree MiB  counters MiB
             8      2097152   512 B       7     18.29           128
            64       262144  4096 B       6      2.29            16
per-line MACs, 8 B each: 128 MiB
```

<details><summary>Full program: tree sizes for 1 GiB</summary>

```python title="tree_size.py"
# Size and depth of integrity trees over 1 GiB of memory with 64-byte lines.
# Every tree node is one 64-byte block holding `arity` child entries.
MEM, LINE, NODE = 2**30, 64, 64
MIB = 2**20
N = MEM // LINE                              # data lines to protect


def tree(leaves, arity):                     # (levels, node blocks) above the leaves
    levels, blocks, n = 0, 0, leaves
    while n > 1:
        n = -(-n // arity)                   # ceiling division
        levels, blocks = levels + 1, blocks + n
    return levels, blocks


print(f"lines: {N} = 2^{N.bit_length() - 1}")
print("Merkle tree over the data")
print("arity  entry  levels  tree MiB  of data  fetches  hashes")
for a in (2, 4, 8, 16):
    h, b = tree(N, a)
    print(f"{a:5d}  {NODE // a:3d} B  {h:6d}  {b * NODE / MIB:8.1f}"
          f"  {100 * b * NODE / MEM:6.2f}%  {h:7d}  {h + 1:6d}")

print("Bonsai tree over the counters (arity 8)")
print("counters/block  leaf blocks  covers  levels  tree MiB  counters MiB")
for per in (8, 64):
    leaves = N // per
    h, b = tree(leaves, 8)
    print(f"{per:14d}  {leaves:11d}  {per * LINE:4d} B  {h:6d}"
          f"  {b * NODE / MIB:8.2f}  {leaves * NODE / MIB:12.0f}")
print(f"per-line MACs, 8 B each: {N * 8 / MIB:.0f} MiB")
```

</details>

The first table shows the trade. A binary tree with 32-byte entries doubles the memory and needs 24 extra fetches per read. Arity 8 costs 14.29% of the memory and turns one 64-byte read into 9 DRAM accesses: the line and 8 nodes. That order-of-magnitude growth in traffic is the cost Gassend and colleagues set out to remove. The second table belongs to the next section.

**Hashes or MACs in the nodes.** Arity is not a free choice, because the entry size sets the security. If the entries are plain hashes, anyone can compute them, so they must be collision resistant: an attacker who can choose some of the data written to memory, through a network packet for example, could otherwise search offline for two contents with the same entry, get one written and later swap in the other. Collisions of an $s$-bit hash appear after about $2^{s/2}$ trials, so 64-bit entries would fall to about $2^{32}$ hash computations. Trees of plain hashes therefore need a hash that is really collision resistant, with entries of at least 128 bits, which caps the arity at 4 with 64-byte nodes. Gassend and colleagues used the 128-bit MD5 with 64-byte blocks, a 4-ary tree, in 2003. Practical MD5 collisions were found in 2004, so a plain-hash tree today would use SHA-256 or SHA-3 and give up arity for longer entries. If the entries are keyed MACs, the attacker cannot compute them offline, every guess must pass through the engine, and 56 to 64 bits are enough. That is why arity-8 trees with 8-byte entries use a key.

> [!DEEPER] Going deeper: counting overhead, and the walk in parallel
>
> Overheads are quoted two ways. The tree adds $1/(a-1)$ of the protected data, which is $1/a$ of all memory once the tree is counted in: Gassend and colleagues' 4-ary tree uses "one quarter of memory" for hashes, which is a third of the data. Interview questions often turn on which base is meant.
>
> The walk is not as sequential as the steps suggest. The address of every node on the path follows from the line's address, so the engine can issue all the node fetches at once and hash each node as it arrives. Gassend and colleagues go further and hand the line to the core before the check finishes, raising an exception if a comparison later fails. A design that uses data speculatively must make sure that nothing derived from an unverified line, such as an address sent to memory or a value written out, leaves the chip before the check passes. Otherwise a tampered line could leak secrets through the very bus the attacker watches.

<Quiz id="q3" />

<Quiz id="q4" />

## Bonsai Merkle trees {#bonsai}

Rogers, Chhabra, Prvulovic and Solihin (MICRO 2007) noticed that once every line carries a MAC over its address, version and ciphertext, the data no longer needs to be in the tree. Only the versions do. Their **Bonsai Merkle tree** is a small tree grown over the version counters alone, with each data line protected by its flat per-line MAC.

The argument has three steps.

1. The tree guarantees that the version the engine reads for address $A$ is the current one, $v$.
2. A line and tag $(C', T')$ that pass the check satisfy $T' = \mathrm{MAC}_K(A \,\|\, v \,\|\, C')$. Without the key, the attacker can produce such a pair only by guessing, with a chance of $2^{-t}$, so with overwhelming probability the engine computed $T'$ itself.
3. The engine computes a tag for address $A$ and version $v$ only when it writes $A$ with version $v$, and it uses each version once. So $(C', T')$ is the latest write to $A$.

Two conditions carry the argument. The per-line MAC must be keyed, because tags sit in DRAM outside the tree. And a version must never repeat, which is why [counter overflow](/counter-trees-and-sgx-mee#overflow) needs care in the next chapter.

![Two structures side by side, each with a root above a dashed chip boundary. On the left, a large triangle labelled tree over all data sits on a box of data lines. On the right, a small triangle labelled tree sits on a box of counter blocks, and a dashed arrow labelled version runs from the counter blocks down to a box of data lines with their MACs, which are outside the tree. A note says that MACs are checked against a verified counter.](figures/bonsai.svg)

*Figure 5. A full tree covers every data line. A Bonsai tree covers only the counter blocks; data lines are checked by their MACs against a verified counter.*

**How much smaller.** The second table in the program output gives the numbers for 1 GiB and arity 8. With 64-bit counters, 8 to a block, there are $2^{21}$ counter blocks, each covering 512 bytes of data, and the tree above them has 7 levels and 18.29 MiB. That is the same shape as the full tree above its bottom level ($146.3 - 128 = 18.3$ MiB), because the $2^{21}$ counter blocks sit exactly where the full tree's $2^{21}$ bottom-level nodes sat, and the per-line MACs take the 128 MiB that level of hashes used.

The saving comes from the counters. A counter-mode engine stores 128 MiB of them in DRAM in either design, and a conventional tree cannot leave them out: an attacker who rolls one back makes the engine decrypt with the wrong keystream and, on the next write, reuse an old one. So the conventional tree covers the data and the counters, $2^{24} + 2^{21}$ leaves, which gives 9 levels and 164.6 MiB. Added up, the conventional design keeps $128 + 164.6 = 292.6$ MiB of counters and tree beside 1 GiB of data, and the Bonsai design keeps $128 + 128 + 18.29 = 274.3$ MiB of counters, MACs and tree.

A larger gain appears when the counters are compact. If one 64-byte counter block holds the versions of a whole 4 KiB page, 64 lines, there are only $2^{18}$ counter blocks, which take 16 MiB, and the tree above them has 6 levels and 2.29 MiB. Rogers and colleagues used such a counter block per page; how a version fits in a few bits per line is the topic of [the next chapter](/counter-trees-and-sgx-mee#split-counters).

**Why it is faster.** On a data miss the engine needs the line's MAC and its counter. With one counter block per page, the counter is usually already in the engine's counter cache, and the tree is walked only when the counter block itself misses. Even then the walk climbs a tree of 2.29 MiB instead of 146.3 MiB, about 64 times smaller, so its top levels stay cached. In a full tree the walk starts at a bottom-level node that covers only 512 bytes of data and is much less likely to be cached. Rogers and colleagues paired the tree with a counter-mode seed built from a page identifier instead of the address, so that pages can be swapped and moved without re-encryption, and reported that the two together cut the average performance overhead of encryption plus integrity verification from 12% for earlier schemes to 2%.

The toy program below grows a Bonsai tree over a memory of 64 lines, with 4 versions per counter block and 4 entries per node. That gives 16 counter blocks, two levels of nodes in DRAM, and an 8-byte root on chip. Everything else, including the lines, the tags, the versions and every tree node, sits in a dictionary the attacker may rewrite. The walk that checks a version is the heart of it.

```python id="bonsai-walk"
    def check_version(self, i):              # walk from the counter block to the root
        j = i // PER
        for level, entries in enumerate(self.dram["node"]):
            self.hashes += 1
            if h(self.block(level, j)) != entries[j]:
                raise ValueError(f"FAULT at tree level {level + 1}")
            j //= ARITY
        self.hashes += 1
        if h(self.block(len(self.dram["node"]), 0)) != self.root:
            raise ValueError("FAULT at the on-chip root")
        return self.dram["ctr"][i]
```

<details><summary>Full program: a Bonsai tree over a toy memory</summary>

```python title="bonsai.py"
# A Bonsai Merkle tree over the versions of a toy memory: 64 lines, a counter
# block holds 4 versions, every tree node holds 4 entries. All of `dram` is
# attacker-writable; only the key and the 8-byte root stay on chip.
import copy
import hashlib
import hmac

from toymem import KEY, pad, tag, xor

LINES, PER, ARITY = 64, 4, 4


def h(block):                                # 8-byte keyed hash of a block
    return hmac.new(KEY, b"node" + block, hashlib.sha256).digest()[:8]


class BonsaiEngine:
    def __init__(self):
        ctr = [0] * LINES
        self.dram = {"line": {}, "ctr": ctr, "node": []}
        self.hashes = 0                      # tree hashes computed (a counter)
        entries = [h(self.block(0, j)) for j in range(LINES // PER)]
        while len(entries) > 1:              # build the levels bottom-up
            self.dram["node"].append(entries)
            entries = [h(self.block(len(self.dram["node"]), j))
                       for j in range(len(entries) // ARITY)]
        self.root = entries[0]               # on chip

    def block(self, level, j):               # bytes of block j at a level
        if level == 0:
            vs = self.dram["ctr"][PER * j:PER * (j + 1)]
            return b"".join(v.to_bytes(8, "little") for v in vs)
        return b"".join(self.dram["node"][level - 1][ARITY * j:ARITY * (j + 1)])

    def check_version(self, i):              # walk from the counter block to the root
        j = i // PER
        for level, entries in enumerate(self.dram["node"]):
            self.hashes += 1
            if h(self.block(level, j)) != entries[j]:
                raise ValueError(f"FAULT at tree level {level + 1}")
            j //= ARITY
        self.hashes += 1
        if h(self.block(len(self.dram["node"]), 0)) != self.root:
            raise ValueError("FAULT at the on-chip root")
        return self.dram["ctr"][i]

    def update_path(self, i):                # recompute the hashes above line i
        j = i // PER
        for level, entries in enumerate(self.dram["node"]):
            entries[j] = h(self.block(level, j))
            j //= ARITY
        self.root = h(self.block(len(self.dram["node"]), 0))

    def write(self, i, text):
        v = self.check_version(i) + 1
        self.dram["ctr"][i] = v
        self.update_path(i)
        c = xor(text.ljust(16).encode(), pad(64 * i, v))
        self.dram["line"][i] = (c, tag(64 * i, v, c))

    def read(self, i):
        try:
            v = self.check_version(i)
        except ValueError as fault:
            return str(fault)
        c, t = self.dram["line"][i]
        if not hmac.compare_digest(t, tag(64 * i, v, c)):
            return "FAULT (line tag)"
        return xor(c, pad(64 * i, v)).decode().rstrip()


e = BonsaiEngine()
print("tree levels in DRAM:", len(e.dram["node"]))
e.write(5, "balance=100")
snapshot = copy.deepcopy(e.dram)             # the attacker copies all of DRAM
e.write(5, "balance=40")
e.hashes = 0
print("normal read:", e.read(5), "| tree hashes:", e.hashes)
e.dram["line"][5] = snapshot["line"][5]      # old line and tag ...
e.dram["ctr"][5] = snapshot["ctr"][5]        # ... and old version
print("line, tag and version rolled back:", e.read(5))
e.dram = copy.deepcopy(snapshot)             # every DRAM byte rolled back
print("all of DRAM rolled back:", e.read(5))
```

</details>

```text id="bonsai-out"
tree levels in DRAM: 2
normal read: balance=40 | tree hashes: 3
line, tag and version rolled back: FAULT at tree level 1
all of DRAM rolled back: FAULT at the on-chip root
```

A normal read hashes the counter block, the level-1 node and the top node, 3 hashes in all, before the line's own tag is checked. Rolling back the line, its tag and its version, the attack that defeated the engine with versions in DRAM, is caught at the first level, because the old counter block no longer matches its entry. An attacker who rolls back every byte of DRAM at once makes the whole tree consistent again, but the tree is now the old tree, and its top hash differs from the root on chip.

<Quiz id="q5" />

## Caching the tree {#tree-caching}

Nine DRAM accesses per read would make integrity verification unaffordable, and Gassend and colleagues' main contribution was to show how the on-chip cache removes most of them. The idea fits in one sentence: a tree node that sits in the on-chip cache was verified when it arrived and cannot be touched by the attacker while it is there, so it is as trustworthy as the root, and it can serve as the root of its own subtree.

Their scheme, called chash, keeps tree nodes in the L2 cache next to data and works as follows.

1. **Read miss.** Fetch the line and hash it. Look up its parent node: if the parent is in the cache, compare against it and stop. If not, fetch the parent and check it the same way against its own parent. The walk ends at the first cached ancestor, or at the root register.
2. **Write.** Modify the line in the cache. Nothing in the tree changes yet.
3. **Eviction of a dirty block**, data or tree node. Compute its hash and write the block to memory and the new hash into its parent at the same time. The parent is updated as an ordinary write to a cached block, which may itself fetch and verify the parent first.

The invariant that keeps this correct is that every node in memory holds the hashes of its children as they are in memory. Cached copies may be newer, and their hashes are pushed up only when they are written back.

In Figure 4, if the node two levels above F is cached, a read of F fetches only its parent node and stops. The program below measures the effect on a memory of $2^{15}$ lines (2 MiB) under an arity-8 tree of 5 levels. Every read in the trace is assumed to miss in the data cache, and tree nodes live in a separate least-recently-used cache whose size is varied. A walk stops at the first cached node. Three traces are used: a sequential scan, a trace where 90% of reads go to a hot tenth of memory, and uniform random reads, all from a seeded generator.

<details><summary>Full program: tree-node caching</summary>

```python title="tree_cache.py"
# Metadata fetches per data-cache miss in a Merkle tree over 2 MiB of memory
# (2^15 lines of 64 bytes, arity 8), with an LRU cache of verified tree nodes.
# Seeded, so every run prints the same numbers.
import random
from collections import OrderedDict

LINES, ARITY, LEVELS = 2**15, 8, 5           # 8^5 = 2^15


def fetches_per_miss(trace, cache_blocks):
    cache, fetched = OrderedDict(), 0
    for line in trace:
        node = line
        for level in range(1, LEVELS + 1):   # walk up from the line
            node //= ARITY
            key = (level, node)
            if key in cache:                 # a cached node is trusted: stop
                cache.move_to_end(key)
                break
            fetched += 1                     # fetch the node from DRAM
            if cache_blocks:
                cache[key] = True
                if len(cache) > cache_blocks:
                    cache.popitem(last=False)
    return fetched / len(trace)


rng = random.Random(2026)
traces = {
    "sequential": list(range(LINES)),
    "hot 10%": [rng.randrange(LINES // 10) if rng.random() < 0.9
                else rng.randrange(LINES) for _ in range(LINES)],
    "uniform": [rng.randrange(LINES) for _ in range(LINES)],
}
print("node cache (blocks):", "  ".join(f"{c:>5}" for c in (0, 8, 64, 512)))
for name, trace in traces.items():
    row = [fetches_per_miss(trace, c) for c in (0, 8, 64, 512)]
    print(f"{name:>19}:", "  ".join(f"{x:5.2f}" for x in row))
```

</details>

```text id="cache-out"
node cache (blocks):     0      8     64    512
         sequential:  5.00   0.19   0.15   0.14
            hot 10%:  5.00   3.03   1.80   0.45
            uniform:  5.00   3.95   2.82   1.62
```

Without a node cache every miss costs all 5 node fetches. A sequential scan needs a new bottom-level node only every 8 lines, a new node one level up every 64 lines, and so on, which gives about $1/8 + 1/64 + \cdots \approx 0.14$ fetches per miss once the cache holds the upper levels. The hot-set trace drops to 0.45 with 512 cached nodes, which is 32 KiB. Uniform random reads have no locality for the cache to use, and even then the top levels stay cached and the walk shortens to 1.62 fetches.

**The published results.** Gassend and colleagues simulated a 1 GHz superscalar core with a 1 MB L2 cache of 64-byte lines and a 128-bit hash. Without caching, every L2 miss caused thirteen extra memory reads, and some benchmarks ran up to ten times slower. With chash the extra reads per miss fell below one for every benchmark. The slowdown stayed under 50% even in the worst case they report, a 256 KB cache, and every benchmark lost less than 20% with a 4 MB cache. Their abstract sums up the best of their schemes as an overhead below 25%, against ten times for the naive placement.

**What caching costs.** Tree nodes and data compete for the same cache. In Gassend and colleagues' runs that contention was the main source of slowdown for several benchmarks with the smaller caches, and it faded as the cache grew. Later engines therefore give counters and tree nodes a small dedicated cache next to the engine. Its size can be chosen from the tree: the top 4 levels of the arity-8 tree over 1 GiB hold $1 + 8 + 64 + 512 = 585$ blocks, about 36.6 KiB, and once they are cached no read walks more than 4 nodes. A larger node or chunk has the same effect from the other direction, since each extra factor of $a$ in the chunk size removes a level.

> [!DEEPER] Going deeper: updating a node without reading all of it
>
> In chash, writing back one dirty child means rehashing its whole parent block, so the engine must hold every sibling too. Gassend and colleagues' ihash variant replaces the node hash by an incremental MAC, $M = E_{k'}\big(h_k(1, m_1) \oplus \cdots \oplus h_k(n, m_n)\big)$, which can be updated when one $m_i$ changes: decrypt $M$, XOR out the old $h_k(i, m_i)$, XOR in the new one, and encrypt again. The engine still needs the old value of $m_i$, and it reads it from memory without checking it. The paper shows the trap in this: if the attacker can predict the new value, they can leave the old one in memory and the terms cancel so that the check passes. The fix is a one-bit timestamp per child, stored with the MAC and flipped at every write-back, which keeps the old and new terms from ever being equal. Another variant, mhash, lets one chunk span several cache blocks, which shortens the tree at the cost of reading the rest of the chunk on a miss.

<Quiz id="q6" />

## A last exercise: sizing a Bonsai tree {#last-exercise}

An engine protects 16 GiB of memory with 64-byte lines. Each line has an 8-byte MAC, one 64-byte counter block holds the versions of a 4 KiB page, and the tree over the counter blocks has arity 8 with 8-byte keyed entries. How many tree levels are there, and how large are the tree, the counters and the MACs? If the top three levels of the tree are kept in an on-chip cache, how many tree nodes does a read fetch in the worst case?

> [!SOLUTION] Show solution
>
> 1. There are $16\text{ GiB} / 4\text{ KiB} = 2^{22}$ counter blocks, the leaves of the tree.
> 2. The number of levels is $\lceil \log_8 2^{22} \rceil = \lceil 22/3 \rceil = 8$. The level sizes are $2^{19}, 2^{16}, 2^{13}, 2^{10}, 2^{7}, 2^{4}$, then 2 and 1 blocks, since $2^4 / 8 = 2$.
> 3. The tree has 599187 blocks of 64 bytes, about 36.57 MiB.
> 4. The counters take $2^{22} \times 64$ bytes $= 256$ MiB, and the MACs take $2^{28} \times 8$ bytes $= 2$ GiB, one eighth of the data.
> 5. The top three levels hold $1 + 2 + 16 = 19$ blocks, 1216 bytes. A read that misses everywhere fetches the counter block and then the nodes of the bottom 5 levels, so the walk reads at most 5 tree nodes.

The engine in this exercise still stores 64 bytes of counters for every 4 KiB page. [The next chapter](/counter-trees-and-sgx-mee) shows how split counters make that possible, what happens when a small per-line counter overflows, and how [Intel's SGX engine](/counter-trees-and-sgx-mee#sgx-mee) combined counters and tags into a single counter tree.

## Sources {#sources}

- Elbaz, Champagne, Gebotys, Lee, Potlapally and Torres, "Hardware Mechanisms for Memory Authentication: A Survey of Existing Techniques and Engines", *Transactions on Computational Science IV*, LNCS 5430, 2009.
- Merkle, "A Digital Signature Based on a Conventional Encryption Function", CRYPTO 1987.
- Blum, Evans, Gemmell, Kannan and Naor, "Checking the Correctness of Memories", FOCS 1991; journal version in *Algorithmica* 12, 1994.
- Wang and Yu, "How to Break MD5 and Other Hash Functions", EUROCRYPT 2005.
- Gassend, Suh, Clarke, van Dijk and Devadas, "Caches and Hash Trees for Efficient Memory Integrity Verification", HPCA 2003.
- Rogers, Chhabra, Prvulovic and Solihin, "Using Address Independent Seed Encryption and Bonsai Merkle Trees to Make Secure Processors OS- and Performance-Friendly", MICRO 2007.
- Bellare and Namprempre, "Authenticated Encryption: Relations among Notions and Analysis of the Generic Composition Paradigm", ASIACRYPT 2000.
