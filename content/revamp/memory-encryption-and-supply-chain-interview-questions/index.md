---
title: "Memory Encryption, Supply Chain, PUFs and TRNGs in Interview Questions"
slug: "memory-encryption-and-supply-chain-interview-questions"
date: "2026-12-24"
updated: "2026-12-24"
description: "Twenty-seven interview questions on cold boot and bus probing, XTS and counter-mode engines, MACs, replay and counter trees, small-SoC budgets, hardware Trojans, counterfeits, logic locking, PUFs and TRNG health tests, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, memory-encryption, merkle-tree, hardware-trojans, counterfeits, logic-locking, puf, trng]
series: "hardware-security"
series_order: 149
teaches: [hws-question-bank-memory-encryption-and-supply-chain]
mentions: [hws-dram-remanence, hws-mee-placement, hws-memory-mac-per-line, hws-sgx-mee-counter-tree, hws-flash-encryption, hws-lab-mee-designs]
prerequisites: [true-random-number-generators]
merged_from: []
---

Parts XIV and XV of this course moved the attacker outside the processor. In Part XIV the attacker holds the memory: they cool a module and read it elsewhere, clip a probe onto the bus, or rewrite DRAM between two reads, and the answer is an engine at the edge of the chip that encrypts, authenticates and keeps memory fresh. In Part XV the attacker sits in the supply chain that builds the chip, or wants to clone it, and the answers are Trojan detection, provenance, logic locking, and two small circuits that every secure chip needs: a physically unclonable function for its keys and a true random number generator for its nonces.

This chapter collects twenty-seven interview questions on that material. Each question comes first and its full answer sits in a box underneath, so you can work on paper before you compare. Every answer links to the chapter that teaches the idea. Four short Python programs work out the numbers that take more than a line of arithmetic; their PUFs and noise sources are simulated, and the simulations are seeded so that every run prints the same values. The questions grow harder within each group, and the last one is a whiteboard design.

**Prerequisites:** Parts XIV and XV of this series, from [physical attacks on memory](/physical-attacks-on-memory) to [true random number generators](/true-random-number-generators).

## Physical attacks on memory {#physical}

The first four questions test the threat model that every memory-encryption engine answers: how long DRAM keeps its data without power, why the scrambler in a memory controller is no defence, what each cold-boot defence costs, and what a probe on the bus still sees.

### Question 1. How long does DRAM remember? {#remanence}

Use the decay model of [DRAM remanence](/physical-attacks-on-memory#decay-model): half of the cells hold their charged value and can decay, a charged cell keeps its value for a random time with median $M$, the decayed fraction after $t$ seconds is $D(t) = t^4/(t^4 + M^4)$, and $M$ is 10 s at 30 °C and doubles for every 10 °C of cooling. (a) What fraction of bits is wrong after the power has been off for 15 s at 20 °C? (b) After 60 s at −30 °C? (c) How long can a module at −30 °C stay unpowered before 1% of its bits are wrong? (d) Why can the error rate never exceed one half?

> [!SOLUTION] Show solution
>
> 1. The bit error rate is half the decayed fraction, $E(t) = \tfrac{1}{2} D(t)$, because only the half of the cells that hold their charged value can become wrong ([the model](/physical-attacks-on-memory#decay-model)). This also answers (d): once every charged cell has decayed, the memory reads as its ground-state pattern, which agrees with a random image in half of the bits.
> 2. At 20 °C the median is $M = 10 \times 2^{(30-20)/10} = 20$ s. With $t = 15$ s, $(t/M)^4 = 0.75^4 = 0.3164$, so $D = 0.3164/1.3164 = 0.2404$ and $E = 12.02\%$.
> 3. At −30 °C the median is $M = 10 \times 2^{6} = 640$ s. With $t = 60$ s, $(60/640)^4 = 7.72 \times 10^{-5}$, so $E = 0.0039\%$: almost the whole image survives a full minute.
> 4. For (c), solve $E = 0.01$: $D = 0.02$, so $(t/M)^4 = 0.02/0.98$ and $t = 640 \times (0.0204)^{1/4} \approx 242$ s.
> 5. The model is simulated, and an interviewer will ask whether real memory behaves like this. Halderman and colleagues measured that with modules cooled to about −50 °C, an attacker who cut the power for 60 seconds still read 99.9% of the bits correctly on every module they tested ([cold boot](/physical-attacks-on-memory#remanence)). The shape matches: the decay curve is S-shaped, and cooling stretches it along the time axis.

### Question 2. The memory looks random, so it is safe {#scrambling}

A colleague images a DDR3 module after a cold boot, finds that it looks like random noise, and concludes that the scrambler in the memory controller protects the keys. The scrambler XORs every 64-byte block with a stream from a linear-feedback shift register seeded at power-up. What is wrong with the conclusion?

> [!SOLUTION] Show solution
>
> 1. A scrambler exists to spread the switching activity on the bus, so it needs to look random to the electrical signals and nothing more. It is an unkeyed, linear XOR with a stream that repeats over short distances ([scrambling is not encryption](/physical-attacks-on-memory#scrambling)).
> 2. Memory is full of known plaintext, above all zero pages. A zero byte at offset 5 of a block is stored as the stream byte at offset 5, say 0xA7, so every zero page writes a copy of the stream into the image.
> 3. If the stream repeats every 64 bytes, one recovered 64-byte block of stream descrambles the whole image: XOR it into every block. Bauer, Gruhn and Freiling found exactly this on Intel's DDR3 scramblers, where the difference between the streams of two boots repeated every 64 bytes, and they descrambled whole images with 64 bytes of known plaintext per memory channel.
> 4. The remedy is a keyed cipher whose pad depends on the address (and, for freshness, on a version), so that two blocks of zeros encrypt to unrelated ciphertexts. The cost is an AES engine in the controller instead of an LFSR, which is the subject of the next group.

### Question 3. Three cold-boot defences and their price {#cold-boot-defences}

Name three defences against cold-boot attacks on a laptop, and for each one say what it costs and which variant of the attack it fails to stop.

> [!SOLUTION] Show solution
>
> 1. **Overwrite memory at boot.** The Trusted Computing Group's reset-attack mitigation lets the OS set a flag while secrets are in memory; firmware that finds the flag set at the next boot overwrites memory before it loads anything. Cost: boot time. Gap: the attacker who moves the cooled module to their own machine never runs this firmware ([defences](/physical-attacks-on-memory#cold-boot-defences)).
> 2. **Keep the key out of DRAM.** TRESOR keeps the disk-encryption key in the x86 debug registers and computes round keys on the fly with the AES instructions, so the key never sits in RAM. Cost: some disk throughput and the debug registers. Gap: only that one key is protected; every other secret in RAM, including the plaintext of open files, is still exposed.
> 3. **Encrypt all of memory with a key that dies at reset.** AMD's Secure Memory Encryption and Intel's Total Memory Encryption put an AES engine in the memory controller, with a key generated by hardware at each reset and invisible to software. A module moved to another machine holds ciphertext under a key that no longer exists. Cost: an AES engine per memory controller and a few cycles on every miss (Question 7). Gap: an attacker who keeps the machine running, with an interposer on the bus, can still replay and observe, which needs the integrity of the third group.
> 4. Soldered memory and ECC memory that firmware must initialise at boot raise the effort as well, but neither changes what the bits mean.

### Question 4. What a probe still sees {#bus-probe}

A server has a memory-encryption engine at the chip edge. An attacker attaches an interposer to one DIMM and records every command on the DDR bus. List what the attacker can still learn or do, and the threat model a complete engine must answer.

> [!SOLUTION] Show solution
>
> 1. **Which accesses happen.** Lee and colleagues' Membuster interposer showed that only last-level cache misses appear on the bus, but every one of them appears with its command, bank, row and column ([bus probing](/physical-attacks-on-memory#bus-probing)). Encryption hides the data and leaves the address in the clear, so the access pattern of a secret-dependent table lookup leaks, as Gao and colleagues pointed out for the address bus in 2006.
> 2. **Timing and frequency** of the misses, which reveal phases of a program.
> 3. **Active attacks.** With an interposer that can drive the bus, the attacker can write arbitrary ciphertext (spoofing), copy a valid line to another address (splicing), or put back an older copy of a line (replay).
> 4. The threat model therefore has three requirements: confidentiality against reading, integrity against spoofing and splicing, and freshness against replay ([the threat model](/physical-attacks-on-memory#threat-model)). Access-pattern leakage is usually declared out of scope; hiding it needs oblivious RAM, which costs a large factor in bandwidth.

![A chip on the left, inside a dashed trusted boundary, holds the cores, the caches and the memory engine. A memory bus leads to a DIMM on the right that holds ciphertext, and an attacker probe sits on the bus. Below, a table pairs each attacker action with its answer: read with encryption, spoof with a MAC over the ciphertext, splice with a MAC over the address, and replay with a trusted version kept under a tree. A last line says that addresses and timing on the bus stay visible.](figures/threat.svg)

*Figure 1. The memory-encryption threat model. Each attacker action on the bus is answered by one input to the engine; addresses and timing remain visible.*

<Quiz id="q1" />

## Confidentiality engines {#engines}

The next three questions are about the engine that encrypts: where it sits, how the two modes differ in what they reveal, and what each mode costs on the critical path of a read.

### Question 5. Why the memory controller, and what more keys buy {#placement}

Explain why deployed engines encrypt in the memory controller rather than between the core and the L1 cache, and what a multi-key engine such as Intel's TME-MK adds. Does a multi-key engine protect a virtual machine from a malicious hypervisor?

> [!SOLUTION] Show solution
>
> 1. At the memory controller the engine sees only last-level cache misses and dirty write-backs, one 64-byte line at a time, and it knows the physical address before the data arrives. Caches hold plaintext, so the hits that make up most accesses pay nothing ([placement](/memory-encryption-engines-confidentiality#placement)).
> 2. The trust boundary is the chip. Everything inside the package is plaintext and trusted; everything on the bus and in the module is ciphertext. An engine between the core and the L1 cache would add the cipher to every hit for no extra protection against the physical attacker.
> 3. A single key answers the physical attacker only. Anything that reads memory through a valid mapping gets plaintext. TME-MK carries a key identifier in the upper bits of the physical address, so each domain's pages can use their own key ([many keys](/memory-encryption-engines-confidentiality#multi-key)).
> 4. The key identifier comes from the page tables, and the hypervisor writes them. A hypervisor can therefore map a guest's page with the guest's key identifier and read plaintext, so multi-key encryption by itself does not protect a VM from its hypervisor. Confidential-VM designs add access control that the hypervisor cannot change: the reverse-map table of [AMD SEV-SNP](/confidential-vms-amd-sev) and the TDX module's ownership checks.

### Question 6. Freshness and a reused pad {#xts-ctr}

True or false: XTS mode gives memory freshness, because the tweak changes with the address. Then show, with one byte, why counter mode needs a version that changes on every write. Use a pad byte of 0x3C, an old plaintext of 0x52 and a new plaintext of 0x4B written with the same pad.

> [!SOLUTION] Show solution
>
> 1. False. The XTS tweak depends on the address alone, so the same plaintext written twice to the same address gives the same ciphertext. An observer learns when a line returns to an earlier value, and nothing in XTS detects a replayed line ([XTS on a cache line](/memory-encryption-engines-confidentiality#xts-line)).
> 2. Counter mode builds its pad from the address and a per-line version. If the version does not change, two writes reuse one pad: $c_1 = 0x52 \oplus 0x3C = 0x6E$ and $c_2 = 0x4B \oplus 0x3C = 0x77$.
> 3. The attacker sees both ciphertexts and computes $c_1 \oplus c_2 = 0x19$, which equals $p_1 \oplus p_2 = 0x52 \oplus 0x4B = 0x19$: the pad has cancelled.
> 4. If the attacker knows the old plaintext, the pad follows as $c_1 \oplus p_1 = 0x3C$, and the new plaintext as $c_2 \oplus 0x3C = 0x4B$ ([pad reuse](/cipher-modes-for-memory-and-storage#ctr-reuse)).
> 5. A version that grows on every write-back makes each pad unique. The version must also never move backwards, which is why it needs the integrity tree of Question 9.

### Question 7. Which mode is faster on a miss? {#latency}

DRAM returns a line 120 cycles after the request, the final XOR takes 1 cycle, and the counter cache that holds versions hits on 90% of misses. Compare the read latency of XTS and of counter mode for an AES latency of 40 cycles and of 80 cycles. Above which counter-cache hit rate does counter mode win, for any AES latency?

The program below turns the rules of [read latency](/memory-encryption-engines-confidentiality#latency) into functions. Its output also holds the lines for Questions 1, 6, 9, 10, 11 and 12.

```python id="mem-core"
def latency(mem, aes, hit, xor=1):
    """Cycles until plaintext for one read miss: XTS, CTR with the version on chip, CTR with a version miss."""
    xts = max(mem, aes) + aes
    ctr_hit = max(mem, aes) + xor
    ctr_miss = mem + aes + xor
    return xts, ctr_hit, ctr_miss, hit * ctr_hit + (1 - hit) * ctr_miss


def tree(leaves, arity):
    """Levels and node blocks of a tree of 64-byte nodes above `leaves` blocks."""
    levels, blocks, n = 0, 0, leaves
    while n > 1:
        n = -(-n // arity)
        levels, blocks = levels + 1, blocks + n
    return levels, blocks
```

<details><summary>Full program</summary>

```python id="mem-full"
"""Memory-encryption questions worked by code: DRAM remanence in the decay model, a reused counter-mode pad,
read latency of XTS and counter mode, tree sizes for 4 GiB, an SGX-style walk with a metadata cache, split-counter
overflows and the metadata budget of a small SoC. Every input is a premise of a question; nothing is random."""
import math

KIB, MIB, GIB, LINE = 2**10, 2**20, 2**30, 64


def error_rate(t, temp_c, m30=10.0, k=4, step=10.0):
    """Decay model: half the cells can flip; median retention m30 s at 30 C, doubling per `step` C of cooling."""
    m = m30 * 2 ** ((30 - temp_c) / step)
    return 0.5 * t**k / (t**k + m**k), m


def time_to_error(e, temp_c, m30=10.0, k=4, step=10.0):
    m = m30 * 2 ** ((30 - temp_c) / step)
    d = 2 * e
    return m * (d / (1 - d)) ** (1 / k)


def latency(mem, aes, hit, xor=1):
    """Cycles until plaintext for one read miss: XTS, CTR with the version on chip, CTR with a version miss."""
    xts = max(mem, aes) + aes
    ctr_hit = max(mem, aes) + xor
    ctr_miss = mem + aes + xor
    return xts, ctr_hit, ctr_miss, hit * ctr_hit + (1 - hit) * ctr_miss


def tree(leaves, arity):
    """Levels and node blocks of a tree of 64-byte nodes above `leaves` blocks."""
    levels, blocks, n = 0, 0, leaves
    while n > 1:
        n = -(-n // arity)
        levels, blocks = levels + 1, blocks + n
    return levels, blocks


def walk_lines(stop_mix):
    """Expected DRAM lines per read when the walk stops at each level with the given probabilities."""
    lines = {'version': 2, 'L0': 3, 'L1': 4, 'L2': 5, 'none': 6}
    return sum(p * lines[k] for k, p in stop_mix.items())


def split_overflows(writes, minor_bits=7, group=64):
    """Writes to one line from minor 0: overflows and lines re-encrypted (the whole group each time)."""
    over = writes // 2**minor_bits
    return over, over * group


def budget(protect, line, ver_bits, tag_bits, group=64, major=64, minor=7):
    lines = protect // line
    a = lines * (ver_bits + tag_bits) // 8
    b = lines * ver_bits // 8
    c = lines // group * (major + group * minor) // 8
    return lines, a, b, c, lines * tag_bits // 8


MIX = {'version': 0.60, 'L0': 0.20, 'L1': 0.10, 'L2': 0.05, 'none': 0.05}

if __name__ == '__main__':
    for t, temp in ((15, 20), (60, -30)):
        e, m = error_rate(t, temp)
        print(f'Q1 {t:3d} s at {temp:4d} C: median {m:5.0f} s, error rate {100 * e:.4f}%')
    print(f'Q1 1% errors at -30 C after {time_to_error(0.01, -30):.0f} s')
    pad, p1, p2 = 0x3C, 0x52, 0x4B
    c1, c2 = p1 ^ pad, p2 ^ pad
    print(f'Q6 c1={c1:#04x} c2={c2:#04x} c1^c2={c1 ^ c2:#04x} p1^p2={p1 ^ p2:#04x} pad={c1 ^ p1:#04x}')
    for aes in (40, 80):
        x, h, m, avg = latency(120, aes, 0.9)
        print(f'Q7 AES {aes}: XTS {x}, CTR hit {h}, CTR miss {m}, CTR at 90% hits {avg:.0f}; '
              f'break-even hit rate {100 / aes:.2f}%')
    n = 4 * GIB // LINE
    h, b = tree(n, 8)
    print(f'Q9 4 GiB: 2^{n.bit_length() - 1} lines, full tree {h} levels, {b * LINE / MIB:.1f} MiB')
    print(f'Q9 versions 8 B/line: {n * 8 // MIB} MiB; MACs 8 B/line: {n * 8 // MIB} MiB')
    hb, bb = tree(n // 64, 8)
    print(f'Q9 Bonsai over {n // 64} split-counter blocks ({n // 64 * LINE // MIB} MiB): '
          f'{hb} levels, {bb * LINE / MIB:.2f} MiB; top 4 cached -> {hb - 4} node fetches')
    print(f'Q10 expected DRAM lines per read {walk_lines(MIX):.2f}, extra {walk_lines(MIX) - 1:.2f}')
    over, lines = split_overflows(1000)
    print(f'Q11 1000 writes: {over} overflows, {lines} lines re-encrypted, {2 * lines * LINE // KIB} KiB moved')
    print(f'Q11 16 GiB counters: split {16 * GIB // LINE // MIB} MiB, 64-bit {16 * GIB // LINE * 8 // MIB} MiB')
    ln, a, bv, c, tags = budget(512 * KIB, 64, 32, 64)
    print(f'Q12 {ln} lines: A {a // KIB} KiB, B {bv // KIB} KiB (+{tags // KIB} KiB tags off chip), '
          f'C {c // KIB} KiB')
```

</details>

```text id="mem-out" output-of="mem_q"
Q1  15 s at   20 C: median    20 s, error rate 12.0178%
Q1  60 s at  -30 C: median   640 s, error rate 0.0039%
Q1 1% errors at -30 C after 242 s
Q6 c1=0x6e c2=0x77 c1^c2=0x19 p1^p2=0x19 pad=0x3c
Q7 AES 40: XTS 160, CTR hit 121, CTR miss 161, CTR at 90% hits 125; break-even hit rate 2.50%
Q7 AES 80: XTS 200, CTR hit 121, CTR miss 201, CTR at 90% hits 129; break-even hit rate 1.25%
Q9 4 GiB: 2^26 lines, full tree 9 levels, 585.1 MiB
Q9 versions 8 B/line: 512 MiB; MACs 8 B/line: 512 MiB
Q9 Bonsai over 1048576 split-counter blocks (64 MiB): 7 levels, 9.14 MiB; top 4 cached -> 3 node fetches
Q10 expected DRAM lines per read 2.75, extra 1.75
Q11 1000 writes: 7 overflows, 448 lines re-encrypted, 56 KiB moved
Q11 16 GiB counters: split 256 MiB, 64-bit 2048 MiB
Q12 8192 lines: A 96 KiB, B 32 KiB (+64 KiB tags off chip), C 8 KiB
```

> [!SOLUTION] Show solution
>
> 1. **XTS.** The tweak depends only on the address, so it is computed during the DRAM access, but the decryption needs the ciphertext and starts only when the line arrives: $\max(120, 40) + 40 = 160$ cycles, and 200 cycles for an 80-cycle AES.
> 2. **Counter mode, version on chip.** The pad depends only on the address and the version, so the whole AES runs during the DRAM access and one XOR remains: $\max(120, 40) + 1 = 121$ cycles, the same for both AES latencies.
> 3. **Counter mode, version miss.** The version arrives with the data, so the pad starts late: $120 + 40 + 1 = 161$ cycles, one worse than XTS, and 201 for the slow AES.
> 4. With 90% hits the average is $0.9 \times 121 + 0.1 \times 161 = 125$ cycles against 160 for XTS, and 129 against 200 for the slow AES ([read latency](/memory-encryption-engines-confidentiality#latency)).
> 5. In general, with DRAM latency $m \ge a$, counter mode costs $m + 1 + (1 - h)\,a$ and XTS $m + a$. Counter mode wins when $(1 - h)\,a < a - 1$, that is when $h > 1/a$: above 2.50% for a 40-cycle AES and 1.25% for an 80-cycle one. Counter mode is faster on almost any workload, and its real price is the version storage and the tree it needs, which XTS avoids.

![Three timelines on an axis from 0 to 160 cycles. XTS: the DRAM access from 0 to 120 with the tweak computed underneath from 0 to 40, then the AES decryption from 120 to 160. Counter mode with a counter-cache hit: the DRAM access from 0 to 120 with the pad computed underneath from 0 to 40, then one XOR, plaintext at 121. Counter mode with a counter-cache miss: the DRAM access from 0 to 120, then the pad from 120 to 160 and one XOR, plaintext at 161.](figures/latency.svg)

*Figure 2. One read miss with a 120-cycle DRAM and a 40-cycle AES. Counter mode hides the cipher only when the version is already on chip.*

<Quiz id="q2" />

## Integrity, replay and counter trees {#integrity}

Encryption alone stops reading. The next four questions add the tag that stops modification, the tree that stops replay, and the counter organisations that make the tree affordable.

### Question 8. What must the tag cover? {#mac-binding}

An engine stores a 64-bit tag with every line. Which inputs must the tag bind, which attack does each input stop, and why is it computed over the ciphertext rather than the plaintext? Why are 56 or 64 bits enough here when hash trees of plain hashes use 128?

> [!SOLUTION] Show solution
>
> 1. The tag is $T = \mathrm{MAC}_K(A \,\|\, v \,\|\, C)$ over the physical address $A$, the version $v$ and the ciphertext $C$, with a key that never leaves the chip ([a tag on every line](/memory-integrity-and-replay-protection#line-mac)).
> 2. The ciphertext stops spoofing: any change to $C$ changes the MAC input. The address stops splicing: a line copied from another address carries a tag for that address. The version is meant to stop replay, and it does so only if the engine gets the expected version from somewhere the attacker cannot write (Question 9).
> 3. Over the ciphertext, the check can run in parallel with the decryption, and encrypt-then-MAC is the composition Bellare and Namprempre proved secure for any secure cipher and MAC.
> 4. A keyed tag cannot be computed offline, so each forgery attempt must pass through the engine with a success chance of $2^{-t}$, and an engine that locks up on a failed check allows one guess per reboot. A plain hash can be attacked offline by a collision search in about $2^{s/2}$ work, so 64-bit hash entries would fall to about $2^{32}$ trials ([tag truncation](/hashes-macs-and-lightweight-aead#tag-truncation)).

### Question 9. Size the tree for 4 GiB {#tree-size}

A tag alone does not stop replay when the version is stored in DRAM next to it. Explain why, then size the protection for 4 GiB of memory with 64-byte lines and 64-byte tree nodes of arity 8: (a) the versions if kept with 8 bytes per line; (b) a Merkle tree over all the data; (c) a Bonsai tree over split-counter blocks, one per 4 KiB page. How many tree nodes does a read fetch if the top four levels of the Bonsai tree are cached?

> [!SOLUTION] Show solution
>
> 1. An attacker who copied a line's ciphertext, tag and version and writes all three back later presents a triple that the engine itself once produced: the MAC over address, old version and old ciphertext is valid. The tag says the triple is authentic, and it cannot say that it is current ([replay](/memory-integrity-and-replay-protection#replay)).
> 2. The fix is a version the attacker cannot roll back. 4 GiB holds $2^{32}/64 = 2^{26}$ lines; at 8 bytes per version that is 512 MiB, far too much for the chip, so the versions live in DRAM under a tree whose root stays on chip.
> 3. A Merkle tree of arity 8 over all $2^{26}$ lines has $\lceil 26/3 \rceil = 9$ levels and about $2^{26}/7$ nodes, which is 585.1 MiB, or $1/7 = 14.29\%$ of the data. An uncached read fetches 9 nodes and computes 10 hashes ([hash trees](/memory-integrity-and-replay-protection#merkle)).
> 4. A Bonsai tree covers only the counters and leaves each line to its MAC ([Bonsai Merkle trees](/memory-integrity-and-replay-protection#bonsai)). With one split-counter block per 4 KiB page there are $2^{32}/2^{12} = 2^{20}$ blocks, 64 MiB of counters, and the tree above them has $\lceil 20/3 \rceil = 7$ levels and 9.14 MiB. The per-line MACs add 512 MiB, the price that buys the small tree.
> 5. With the top four levels cached, a walk ends at the first cached node, so a read fetches at most $7 - 4 = 3$ tree nodes, plus its counter block and its tag ([caching the tree](/memory-integrity-and-replay-protection#tree-caching)).

### Question 10. A read through the SGX engine {#sgx-walk}

In the SGX memory encryption engine that Gueron described, a read that finds nothing cached fetches six lines from DRAM: the data, its tag line, its version line and one line each from levels L0, L1 and L2; the root level L3 is on the die. The engine keeps a cache of versions and counters. Suppose a workload's walks stop at the version level 60% of the time, at L0 20%, at L1 10%, at L2 5%, and find nothing cached 5% of the time. How many DRAM lines does an average read fetch? What does the engine do when a check fails, and why does that make a 56-bit tag sufficient?

> [!SOLUTION] Show solution
>
> 1. A cached version or counter was verified when it was loaded and cannot be modified from outside, so the walk stops at the first cached level. The lines fetched are 2 (data and tag) when the version is cached, 3 when the walk stops at L0, 4 at L1, 5 at L2 and 6 with nothing cached ([what a read costs](/counter-trees-and-sgx-mee#walk-cost)).
> 2. The average is $0.6 \times 2 + 0.2 \times 3 + 0.1 \times 4 + 0.05 \times 5 + 0.05 \times 6 = 2.75$ lines, which is 1.75 extra DRAM reads per data read. Without the cache it would be 5 extra.
> 3. On a failed check the engine drops the transfer, so no unverified data reaches the cache, and locks the memory controller until reset ([the SGX engine](/counter-trees-and-sgx-mee#sgx-mee)).
> 4. Every forgery attempt therefore costs a reboot, and a blind guess of a 56-bit tag succeeds with probability $2^{-56}$. Even at one reboot per millisecond the expected number of attempts takes millions of years.
> 5. The cost of that structure is space: in Gueron's default 128 MiB region only 96 MiB holds data, and the rest is versions, tags and tree levels ([the layout](/counter-trees-and-sgx-mee#mee-layout)).

### Question 11. Split counters and their overflow {#split-counters}

A split-counter line holds one 64-bit major counter and 64 seven-bit minor counters for the 64 lines of a 4 KiB page. (a) How much counter storage does 16 GiB need with split counters and with 64-bit counters per line? (b) A loop writes one line of a page 1000 times, starting from minor 0. How many overflows happen, how many lines are re-encrypted, and how many bytes cross the bus for the re-encryption? (c) Name one later design that reduces the overflow cost.

> [!SOLUTION] Show solution
>
> 1. The line holds $64 + 64 \times 7 = 512$ bits, so each data line costs 1 byte of counter. 16 GiB has $2^{34}/64 = 2^{28}$ lines, so split counters take 256 MiB and 64-bit counters 2048 MiB, eight times more ([split counters](/counter-trees-and-sgx-mee#split-counters)).
> 2. A 7-bit minor counts 0 to 127, so every 128th write to the line overflows. 1000 writes give $\lfloor 1000/128 \rfloor = 7$ overflows.
> 3. Each overflow increments the major and resets all 64 minors, so all 64 lines of the page are read, decrypted under their old counters and written back under the new ones: $7 \times 64 = 448$ lines. Each costs a 64-byte read and a 64-byte write, $448 \times 128$ bytes, which is 56 KiB ([overflow](/counter-trees-and-sgx-mee#overflow)).
> 4. No counter value repeats: every pair with the new major is unused, and the 64-bit major never wraps in practice.
> 5. Morphable counters (Saileshwar and colleagues, 2018) change the format of a counter line with its use, and they rebase on overflow: when every minor is nonzero, the smallest minor is moved into the major, which frees room without re-encrypting anything. VAULT (Taassori and colleagues, 2018) varies the arity per level instead ([VAULT](/counter-trees-and-sgx-mee#vault), [morphable counters](/counter-trees-and-sgx-mee#morphable)).

![A 512-bit counter line drawn as a bar. The first 64 bits hold the major counter, shaded orange; the remaining 448 bits hold 64 minor counters of 7 bits each, drawn as narrow cells, the first labelled m0 and the last m63. Arrows lead from the line down to a row of 64 data lines, line 0 to line 63, which make up one 4 KiB page. A note says that the counter of line i is the pair of the major and minor i.](figures/split-counter.svg)

*Figure 3. A split-counter line covers a 4 KiB page: one 64-bit major and 64 seven-bit minors fill exactly 512 bits.*

<Quiz id="q3" />

## Small SoCs and the four lab designs {#small-socs}

The last group on Part XIV moves to microcontrollers, where on-chip SRAM is both the safe place for metadata and the memory the application needs.

### Question 12. Budget for external RAM, and why flash is different {#budget}

A microcontroller with 128 KiB of SRAM must protect 512 KiB of external PSRAM in 64-byte lines with 32-bit versions and 64-bit tags. How much SRAM does each design take: (A) versions and tags on chip, (B) versions on chip and tags in PSRAM, (C) split counters on chip with 64 lines per group? Then explain why an engine for execute-in-place flash usually keeps no per-line versions at all.

> [!SOLUTION] Show solution
>
> 1. 512 KiB holds $2^{19}/64 = 8192$ lines ([the metadata budget](/memory-encryption-for-small-cores#budget)).
> 2. Design A needs $4 + 8 = 12$ bytes per line on chip, 96 KiB, three quarters of the SRAM.
> 3. Design B keeps only the versions on chip, 32 KiB, and puts 64 KiB of tags in the PSRAM, which costs one extra read per line read.
> 4. Design C groups 64 lines under one 64-byte counter block, 1 byte per line, so 128 blocks take 8 KiB. The price is a re-encryption of a 4 KiB group whenever a minor overflows (Question 11).
> 5. Flash is written rarely and as a whole image. A version per region or per image, changed with every update and protected by an anti-rollback counter in fuses, keeps counter-mode pads unique; ST's OTFDEC, for example, takes a region firmware version in its counter block. XTS keeps no state at all, which is why many flash engines, such as the XTS-AES-128 flash encryption of Espressif's ESP32-C3, use it ([CTR or XTS for flash](/memory-encryption-for-small-cores#flash-modes)). Neither mode authenticates, so a signed image checked at boot is still needed.

### Question 13. AES, PRINCE or Ascon? {#cipher-choice}

You must choose the cipher for two engines on the same small SoC: one in front of external QSPI flash that needs tens of cycles per access, and one in front of on-chip SRAM that answers in one cycle. Which cipher do you pick for each, and what does each choice cost?

> [!SOLUTION] Show solution
>
> 1. **Behind slow flash**, a counter-mode pad is computed while the flash is still answering, so a round-based cipher hides completely. Round-based AES-128 is small, about 17.2 kGE in MemEnc's 65 nm implementation, standardised and well studied. Ascon-AEAD128, round-based in about 7 kGE, gives the tag from the same permutation, at the price of latency for the tag ([choosing the cipher](/memory-encryption-for-small-cores#cipher-choice)).
> 2. **In front of one-cycle SRAM**, any cipher that takes more than a cycle multiplies the latency of every load. Only an unrolled low-latency cipher fits. In the PRINCE paper's own comparison under one 45 nm library and timing constraint, unrolled PRINCE took 8,260 GE and unrolled AES-128 took 135,051 GE, about 16 times more.
> 3. PRINCE's costs are a 64-bit block, a security claim that excludes related-key attacks, and, in reduced-round variants such as OpenTitan's SRAM scrambling, a claim that is weaker still. For on-chip SRAM, whose threat is a probe or a cold read of the die, that trade is usually accepted.
> 4. Both engines also need side-channel protection, because an unmasked cipher that encrypts every access under one key hands a power analyst millions of traces. Masking multiplies the area, and the figures above are for unmasked cores.

### Question 14. The attack matrix of the four designs {#attack-matrix}

The lab of Part XIV built four engines: counter mode only (`ctr`); counter mode with a tag, both version and tag in DRAM (`mac_dram`); versions and tags on chip (`mac_chip`); and versions and tags in DRAM under a Merkle tree whose root is on chip (`tree`). For spoofing, splicing and replay, which designs detect the attack and which accept it?

> [!SOLUTION] Show solution
>
> 1. `ctr` detects nothing. A flipped ciphertext bit flips the same plaintext bit, random bytes decrypt to random bytes, and a spliced or replayed line decrypts as if it belonged there ([the attack matrix](/lab-authenticated-memory-encryption#attack-matrix)).
> 2. `mac_dram` detects spoofing (the tag covers the ciphertext) and splicing (the tag covers the address) and accepts replay, because the attacker rolls back version and tag together.
> 3. `mac_chip` detects all three: the expected version and tag are on chip, out of the attacker's reach.
> 4. `tree` detects all three as well: the tag catches spoofing, and the tree catches splicing and replay, because a rolled-back version no longer hashes up to the root.
>
> | Attack | `ctr` | `mac_dram` | `mac_chip` | `tree` |
> |---|---|---|---|---|
> | spoof | accepted | detected | detected | detected |
> | splice | accepted | detected | detected | detected |
> | replay | accepted | accepted | detected | detected |
>
> 5. The cost runs the other way. `mac_chip` needs on-chip storage proportional to memory, which only a small region affords; `tree` needs only a root on chip but pays extra DRAM reads and hashes on every access, which a node cache recovers ([what each design costs](/lab-authenticated-memory-encryption#cost)).

<Quiz id="q4" />

## Hardware Trojans and the supply chain {#trojans}

Part XV begins with an attacker who modifies the design or the chip before it reaches you, or who sells you a chip that is not what it claims to be.

### Question 15. Classify this Trojan {#taxonomy}

A third-party UART core contains extra logic: when the received byte stream contains a particular 4-byte sequence, a flip-flop that holds the processor's privilege bit is set. Classify the Trojan by insertion phase, trigger, payload and location, and name the classification scheme you used.

> [!SOLUTION] Show solution
>
> 1. Tehranipoor and Koushanfar's survey (2010) classifies Trojans by physical characteristics, activation (trigger) and action (payload) ([Trojan taxonomy](/hardware-trojans#taxonomy)). Insertion phase is often added as a fourth axis: specification, design, fabrication, testing or assembly.
> 2. Insertion phase: design, through a third-party IP core.
> 3. Trigger: internal and digital, conditioned on a rare sequence of input values. Because the sequence spans four bytes, it is a sequential trigger: a small state machine advances on each matching byte.
> 4. Payload: privilege escalation by changing functionality, which is an integrity payload rather than a leak or a denial of service.
> 5. Location: the trigger sits in the peripheral, while the payload reaches into the processor core. That cross-module wire is itself a clue for review: a UART has no reason to drive the privilege state.

### Question 16. Why random testing misses it {#rare-trigger}

A Trojan fires when a 32-bit internal bus equals one particular value. (a) What is the probability that one billion uniformly random test vectors never trigger it? (b) How many vectors give a 50% chance of triggering it, and how long is that at $10^8$ vectors per second? (c) Repeat (b) for a 64-bit trigger.

The program below computes these numbers and runs the attack of Question 20 on two toy locked circuits.

```python id="lock-core"
def dip_attack(circuit, correct):
    keys, oracle, rounds = set(range(2**N_KEY)), (lambda x: circuit(x, correct)), []
    while True:
        dip = next((x for x in range(2**N_IN) if len({circuit(x, k) for k in keys}) > 1), None)
        if dip is None:
            return rounds, sorted(keys)
        bad = {k for k in keys if circuit(dip, k) != oracle(dip)}
        keys -= bad
        rounds.append((dip, len(bad), len(keys)))


def corruption(circuit, correct):
    """Average share of inputs on which a key outside the correct class gives a wrong output."""
    good = [circuit(x, correct) for x in range(2**N_IN)]
    wrong = [k for k in range(2**N_KEY) if any(circuit(x, k) != good[x] for x in range(2**N_IN))]
    errs = [sum(circuit(x, k) != good[x] for x in range(2**N_IN)) / 2**N_IN for k in wrong]
    return sum(errs) / len(errs), len(wrong)


def tests_for(prob_hit, p_detect):
    return math.log1p(-p_detect) / math.log1p(-prob_hit)
```

<details><summary>Full program</summary>

```python id="lock-full"
"""Trojan and logic-locking questions worked by code: how often random tests hit a rare comparator trigger, and
the oracle-guided attack on two toy locked circuits (XOR/XNOR key gates and a point-function lock), done by
enumeration because the circuits have only 4 inputs and 4 key bits. The DIP rule (the smallest input on which the
surviving keys disagree) stands in for the SAT solver; any DIP rule gives the same final key class."""
import math

N_IN, N_KEY = 4, 4


def bits(v, n):
    return [(v >> i) & 1 for i in range(n)]


def xor_locked(x, k):
    """y0 = (a AND b) XOR (c OR d), y1 = (a AND b) OR d, with key gates on a, on a AND b, on c OR d and on y1."""
    a, b, c, d = bits(x, 4)
    k0, k1, k2, k3 = bits(k, 4)
    n1 = 1 - (((a ^ k0) & b) ^ k1)            # XOR on a, XNOR after the AND
    n2 = (c | d) ^ k2                          # XOR after the OR
    return ((n1 ^ n2), 1 - ((n1 | d) ^ k3))    # XNOR on y1


XOR_KEY = 0b1010                               # k0 = 0, k1 = 1, k2 = 0, k3 = 1 restore the original


def point_locked(x, k, secret=0b0110):
    """y = a AND b AND c, flipped when the input equals the key, unless the key is the secret one."""
    a, b, c, _ = bits(x, 4)
    return (a & b & c) ^ int(x == k and k != secret)


def dip_attack(circuit, correct):
    keys, oracle, rounds = set(range(2**N_KEY)), (lambda x: circuit(x, correct)), []
    while True:
        dip = next((x for x in range(2**N_IN) if len({circuit(x, k) for k in keys}) > 1), None)
        if dip is None:
            return rounds, sorted(keys)
        bad = {k for k in keys if circuit(dip, k) != oracle(dip)}
        keys -= bad
        rounds.append((dip, len(bad), len(keys)))


def corruption(circuit, correct):
    """Average share of inputs on which a key outside the correct class gives a wrong output."""
    good = [circuit(x, correct) for x in range(2**N_IN)]
    wrong = [k for k in range(2**N_KEY) if any(circuit(x, k) != good[x] for x in range(2**N_IN))]
    errs = [sum(circuit(x, k) != good[x] for x in range(2**N_IN)) / 2**N_IN for k in wrong]
    return sum(errs) / len(errs), len(wrong)


def tests_for(prob_hit, p_detect):
    return math.log1p(-p_detect) / math.log1p(-prob_hit)


def show(v):                                   # a b c d (or k0 k1 k2 k3), first bit first
    return ''.join(map(str, bits(v, 4)))


if __name__ == '__main__':
    p = 2.0**-32
    print(f'Q16 32-bit trigger, 1e9 random vectors: miss probability {math.exp(1e9 * math.log1p(-p)):.3f}')
    n32, n64 = tests_for(2.0**-32, 0.5), tests_for(2.0**-64, 0.5)
    print(f'Q16 50% detection: 32-bit {n32:.3e} vectors ({n32 / 1e8:.1f} s at 1e8/s), '
          f'64-bit {n64:.3e} vectors ({n64 / 1e8 / 86400 / 365.25:.0f} years)')
    for name, circ, key in (('xor', xor_locked, XOR_KEY), ('point', point_locked, 0b0110)):
        rounds, left = dip_attack(circ, key)
        print(f'Q20 {name}: ' + ', '.join(f'DIP {show(x)} removes {r}' for x, r, n in rounds[:3])
              + (', ...' if len(rounds) > 3 else ''))
        cor, nwrong = corruption(circ, key)
        print(f'Q20 {name}: {len(rounds)} DIPs, surviving keys {[show(k) for k in left]}, '
              f'a wrong key corrupts {100 * cor:.2f}% of inputs')
```

</details>

```text id="lock-out" output-of="lock_q"
Q16 32-bit trigger, 1e9 random vectors: miss probability 0.792
Q16 50% detection: 32-bit 2.977e+09 vectors (29.8 s at 1e8/s), 64-bit 1.279e+19 vectors (4052 years)
Q20 xor: DIP 0000 removes 12, DIP 0100 removes 2, DIP 0001 removes 1
Q20 xor: 3 DIPs, surviving keys ['0101'], a wrong key corrupts 80.00% of inputs
Q20 point: DIP 0000 removes 1, DIP 1000 removes 1, DIP 0100 removes 1, ...
Q20 point: 15 DIPs, surviving keys ['0110'], a wrong key corrupts 6.25% of inputs
```

> [!SOLUTION] Show solution
>
> 1. Each random vector hits the trigger with probability $p = 2^{-32}$, so $N$ vectors all miss with probability $(1 - p)^N \approx e^{-Np}$. For $N = 10^9$, $Np = 0.233$ and the miss probability is 0.792: four times in five, a billion tests never see the Trojan ([rare triggers](/hardware-trojans#rare-triggers)).
> 2. A 50% chance needs $N = \ln 2 / p \approx 2.977 \times 10^9$ vectors, 29.8 s at $10^8$ vectors per second. A 32-bit comparator on a bus that the tester can drive directly is therefore within reach of brute force.
> 3. A 64-bit trigger needs $\ln 2 \times 2^{64} \approx 1.279 \times 10^{19}$ vectors, about 4052 years at the same rate. Real Trojans go further: the trigger sits on internal state that the tester cannot set directly, or needs a sequence of events, as in Question 15.
> 4. The lesson for detection: random functional testing finds only Trojans with likely triggers. Detection must use the structure of the design, which is the next question.

### Question 17. Detecting a Trojan, and the one that evades {#detection}

Name three families of Trojan detection, say what each costs and what it assumes, and explain why the A2 Trojan of Yang and colleagues (IEEE S&P 2016) defeats the side-channel family.

> [!SOLUTION] Show solution
>
> 1. **Logic testing aimed at rare nodes.** Find nets that rarely switch or rarely take one value under random simulation, and generate tests that activate them many times. Cost: test generation and time on the tester. Assumes the trigger is built from rare digital conditions ([detection methods](/hardware-trojans#post-silicon)).
> 2. **Side-channel fingerprinting.** Agrawal and colleagues (IEEE S&P 2007) measured power traces of chips under test and compared them with a fingerprint from golden chips, using a principal-component analysis to separate the Trojan's contribution from process variation. Cost: the golden chips, which must be verified by destructive reverse engineering of a sample, and measurement time. Assumes the Trojan adds enough current or delay to stand out from variation.
> 3. **Runtime monitors and formal checks.** Assertions or [monitors](/hardware-trojans#runtime-and-design) on security-relevant state (for example, the privilege bit may change only through a trap or a return from trap), checked formally at design time or by hardware at run time. Cost: area for monitors and engineering effort for properties. Assumes the property is stated and the monitor itself is trusted.
> 4. **Why A2 evades fingerprinting.** [A2](/hardware-trojans#a2) is inserted by the fab into empty space in the finished layout and adds as little as one logic gate. Its trigger is analog: a capacitor that siphons charge from a nearby wire each time the wire toggles, and that leaks the charge away when the toggling stops. Only a long burst of toggling at a high rate charges it fully, and then it forces a victim flip-flop, in their chip the privilege bit of an OR1200 processor. The extra current of one logic gate disappears inside process variation, and the trigger is never met by normal tests. The defences that remain are the third family (a monitor on the privilege bit) and split manufacturing or trusted fabs (Question 19).

![A tree with the root Hardware Trojan and four branches: insertion phase (specification, design, fabrication, test, assembly), trigger (always on, combinational, sequential, analog), payload (change function, leak information, deny service) and location (core, memory, I/O, power and clock). Below the tree, three detection families with what each one needs: logic testing needs rare-node targets, side-channel fingerprinting needs golden chips, runtime monitors need stated properties.](figures/trojan-tree.svg)

*Figure 4. A Trojan is classified along four axes, and each detection family relies on a different assumption about it.*

### Question 18. Recycled, remarked or cloned? {#counterfeits}

A distributor sells you microcontrollers whose packages carry a newer date code and a higher temperature grade than the die markings under the lid, and whose parametric tests show slower ring oscillators than new parts. Which counterfeit types are these, what other types are there, and how is each detected?

> [!SOLUTION] Show solution
>
> 1. Guin and colleagues' taxonomy (Proceedings of the IEEE, 2014) lists recycled, remarked, overproduced, out-of-specification or defective, cloned, forged-documentation and tampered parts ([counterfeit types](/supply-chain-counterfeits-and-split-manufacturing#counterfeit-types)).
> 2. A package marking that disagrees with the die is **remarked**: a part relabelled to look newer or of a higher grade.
> 3. Slow ring oscillators point to **recycled** parts: chips pulled from used boards, whose transistors have aged. Aging (bias temperature instability and hot-carrier injection) raises threshold voltages and slows logic gates, and an on-chip [aging sensor](/supply-chain-counterfeits-and-split-manufacturing#aging-sensor) that compares a stressed oscillator with a reference one that is gated off during use measures it directly.
> 4. **Overproduced** parts are made by the foundry beyond the order and sold outside the designer's channel; they are physically genuine, so only [provenance](/supply-chain-counterfeits-and-split-manufacturing#provenance) (registered chip IDs) or [logic locking](/logic-locking-and-the-sat-attack#foundry) controls them. **Cloned** parts are copies of the design, made after reverse engineering or IP theft. **Defective** parts are rejects that should have been destroyed, caught by full parametric testing.
> 5. Physical inspection (X-ray, decapsulation, marking tests) catches remarking cheaply; electrical tests and aging sensors catch recycled parts; registration of each die's electronic ID at test time catches overproduction and clones in the field.

### Question 19. What split manufacturing hides {#split-manufacturing}

Explain split manufacturing and what it protects against. What does it cost, and what complements it in the field?

> [!SOLUTION] Show solution
>
> 1. An untrusted advanced foundry fabricates the transistors and the lower metal layers (front end of line), and a trusted foundry adds the upper metal layers (back end of line). The untrusted foundry sees the logic gates and local wiring but not all the connections between them ([split manufacturing](/supply-chain-counterfeits-and-split-manufacturing#split-manufacturing)).
> 2. It protects against reverse engineering and overproduction by the untrusted foundry, which cannot build a working chip, and against a targeted Trojan, which needs to know where a particular signal is. Imeson and colleagues (USENIX Security 2013) studied the 3D-IC variant, where the hidden wires run in a separate tier, and measured how many logic gates remain ambiguous to the foundry.
> 3. Its costs are a second, trusted foundry, wafer transport between them, larger designs because the hidden wires must be lifted, and slower timing. The protection is also statistical: placement leaves hints, since connected logic gates tend to sit close together, and [attacks that follow those hints](/supply-chain-counterfeits-and-split-manufacturing#proximity-attack) recover many missing connections.
> 4. In the field, [provenance](/supply-chain-counterfeits-and-split-manufacturing#provenance) complements it: each die gets an electronic chip ID, or a PUF-derived identity (Question 22), recorded at test, so the designer can check that a chip came from an authorised run.

<Quiz id="q5" />

## Logic locking and the SAT attack {#locking}

The next two questions turn to protecting the design itself from the foundry, and to the attack that broke the first locking schemes.

### Question 20. Three DIPs and the key is gone {#sat-attack}

A toy circuit has four inputs $a, b, c, d$ and two outputs, $y_0 = (a \wedge b) \oplus (c \vee d)$ and $y_1 = (a \wedge b) \vee d$. EPIC-style locking inserts four key-controlled logic gates: an XOR on $a$, an XNOR after the AND, an XOR after the OR, and an XNOR on $y_1$. The attacker has the locked netlist and a working chip as an oracle. Run the oracle-guided attack: how many distinguishing input patterns (DIPs) does it need, how many keys does each one remove, and what do wrong keys do to the outputs?

> [!SOLUTION] Show solution
>
> 1. Roy, Koushanfar and Markov's EPIC (DATE 2008) inserts XOR and XNOR gates whose second input is a key bit; with the correct key each gate is a buffer and the circuit is the original ([logic locking](/logic-locking-and-the-sat-attack#key-gates)). Here the correct key is $k_0 k_1 k_2 k_3 = 0101$.
> 2. Subramanyan, Ray and Malik's [attack](/logic-locking-and-the-sat-attack#sat-attack) (HOST 2015) repeatedly asks a SAT solver for an input on which two keys that agree with every observation so far give different outputs. That input is a DIP. The attacker queries the oracle on it and discards every key that disagrees.
> 3. The program enumerates the same loop over all 16 keys. The first DIP, $abcd = 0000$, removes 12 keys at once; the second, 0100, removes 2; the third, 0001, removes the last wrong key. After 3 DIPs no input distinguishes the surviving keys, and the only survivor is 0101. The count depends on which DIP the solver returns. The rule used here, the smallest input on which the surviving keys disagree, takes 3, while a solver that returned 0101 second would remove the last 3 wrong keys at once and finish in 2. Every order ends with the same key.
> 4. A wrong key corrupts on average 80.00% of the 16 input patterns. That high corruptibility was EPIC's goal, and it is exactly what makes the SAT attack fast: every DIP disagrees with many wrong keys.

![A step chart with DIPs used on the horizontal axis from 0 to 15 and keys left on the vertical axis from 0 to 16. The orange line for the XOR-locked circuit falls from 16 keys to 4, then 2, then 1 after three DIPs. The blue line for the point-function lock falls by one key per DIP, from 16 down to 1 after fifteen DIPs.](figures/dip.svg)

*Figure 5. Keys remaining after each DIP. Locking with XOR gates falls in three steps; a point-function lock gives up one key per DIP.*

### Question 21. Point functions, SFLL and camouflaging {#sat-resilient}

The second toy lock in the program flips the output $a \wedge b \wedge c$ when the 4-bit input equals the 4-bit key, unless the key is the secret one. How many DIPs does the attack need now, and what is the trade-off? How does SFLL improve on it, and how does camouflaging differ from locking?

> [!SOLUTION] Show solution
>
> 1. On any input $x$, only the wrong key equal to $x$ gives a wrong output. Each DIP therefore removes exactly one key, and the attack needs $2^4 - 1 = 15$ DIPs; for a 64-bit key it would need about $2^{64}$ ([SAT-resilient locking](/logic-locking-and-the-sat-attack#point-functions)).
> 2. The trade-off is corruptibility: a wrong key corrupts only one input pattern in 16, 6.25%, against 80.00% for the XOR lock. With a 64-bit key, a wrong key is wrong on one input in $2^{64}$, so an approximate attack that ignores the point function gets an almost perfect chip.
> 3. Yasin and colleagues' [stripped-functionality logic locking](/logic-locking-and-the-sat-attack#sfll) (CCS 2017) modifies the original circuit itself so that it is wrong on a protected set of inputs, and adds a restore unit that corrects those inputs only with the right key. Removing the restore unit leaves a broken circuit, which defeats removal attacks on point-function locks, and the size of the protected set (inputs within a Hamming distance $h$ of the key in SFLL-HD) tunes the balance between SAT resilience and corruptibility.
> 4. [Camouflaging](/logic-locking-and-the-sat-attack#camouflaging) hides the function of some cells from a reverse engineer who images the layout: cells that look identical may be NAND, NOR or XOR. Rajendran and colleagues (CCS 2013) showed that badly chosen camouflaged logic gates can be resolved with test patterns on a working chip. It protects against an attacker after fabrication, while locking protects against the foundry, which sees every layer.

<Quiz id="q6" />

## Physically unclonable functions {#pufs}

The PUF questions use a simulated 64-stage arbiter PUF: each chip draws its stage delays from a normal distribution, a response is the sign of the summed delay difference, and every evaluation adds Gaussian noise. The numbers are simulated.

### Question 22. Uniqueness and reliability {#puf-metrics}

Define uniformity, uniqueness and reliability for a PUF and give their ideal values. Then read them off the simulation for 8 chips and 2000 challenges, for a plain arbiter PUF and a 4-XOR arbiter PUF. Which PUF is strong and which is weak among arbiter, ring-oscillator and SRAM PUFs?

```python id="puf-core"
def features(ch):
    """Parity features of the additive delay model: phi_i = prod_{j >= i} (1 - 2 c_j), plus a constant 1."""
    s = 1 - 2 * ch
    phi = np.cumprod(s[:, ::-1], axis=1)[:, ::-1]
    return np.hstack([phi, np.ones((len(ch), 1))])


def respond(w, phi, rng=None):
    """One evaluation: the sign of the delay difference, with Gaussian noise when a generator is given."""
    delta = phi @ w
    if rng is not None:
        delta = delta + rng.normal(0, NOISE, delta.shape)
    return (delta > 0).astype(int)


def xor_respond(ws, phi, rng=None):
    return np.bitwise_xor.reduce([respond(w, phi, rng) for w in ws])
```

<details><summary>Full program</summary>

```python id="puf-full"
"""PUF questions on a simulated arbiter PUF (additive delay model, numbers simulated, seed 2026): uniformity,
uniqueness and reliability, the same for a 4-XOR PUF, the failure rate of a repetition-code fuzzy extractor, and a
logistic-regression modelling attack against the plain arbiter PUF and the 4-XOR PUF."""
import math
import numpy as np

STAGES, CHIPS, NOISE, SEED = 64, 8, 0.5, 2026


def features(ch):
    """Parity features of the additive delay model: phi_i = prod_{j >= i} (1 - 2 c_j), plus a constant 1."""
    s = 1 - 2 * ch
    phi = np.cumprod(s[:, ::-1], axis=1)[:, ::-1]
    return np.hstack([phi, np.ones((len(ch), 1))])


def respond(w, phi, rng=None):
    """One evaluation: the sign of the delay difference, with Gaussian noise when a generator is given."""
    delta = phi @ w
    if rng is not None:
        delta = delta + rng.normal(0, NOISE, delta.shape)
    return (delta > 0).astype(int)


def xor_respond(ws, phi, rng=None):
    return np.bitwise_xor.reduce([respond(w, phi, rng) for w in ws])


def train_lr(x, y, steps=25, lam=1e-3):
    """Logistic regression by Newton's method with a small ridge term."""
    w, t = np.zeros(x.shape[1]), 2 * y - 1
    for _ in range(steps):
        p = 1 / (1 + np.exp(-t * (x @ w)))
        grad = -(x.T @ (t * (1 - p))) / len(y) + lam * w
        hess = (x.T * (p * (1 - p))) @ x / len(y) + lam * np.eye(x.shape[1])
        w -= np.linalg.solve(hess, grad)
    return w


def rep_fail(p, n, key_bits=128):
    """Bit and key failure of a code-offset extractor with an n-bit repetition code at bit error rate p."""
    bit = sum(math.comb(n, i) * p**i * (1 - p) ** (n - i) for i in range(n // 2 + 1, n + 1))
    return bit, 1 - (1 - bit) ** key_bits


def metrics(resp_fn, chips, phi, rng, reps=10):
    ref = [resp_fn(c, phi) for c in chips]
    uni = np.mean([r.mean() for r in ref])
    inter = np.mean([np.mean(ref[i] != ref[j]) for i in range(len(ref)) for j in range(i + 1, len(ref))])
    intra = np.mean([np.mean(resp_fn(c, phi, rng) != r) for c, r in zip(chips, ref) for _ in range(reps)])
    return uni, inter, intra


def run():
    rng = np.random.default_rng(SEED)
    chips = [rng.normal(0, 1, STAGES + 1) for _ in range(CHIPS)]
    xors = [[rng.normal(0, 1, STAGES + 1) for _ in range(4)] for _ in range(CHIPS)]
    phi = features(rng.integers(0, 2, (2000, STAGES)))
    out = {'arb': metrics(respond, chips, phi, rng), 'xor4': metrics(xor_respond, xors, phi, rng)}
    test = features(rng.integers(0, 2, (10000, STAGES)))
    for name, fn, target in (('arb', respond, chips[0]), ('xor4', xor_respond, xors[0])):
        for n in (100, 1000, 10000):
            x = features(rng.integers(0, 2, (n, STAGES)))
            w = train_lr(x, fn(target, x, rng))
            out[(name, n)] = np.mean(respond(w, test) == fn(target, test, rng))
    return out


if __name__ == '__main__':
    out = run()
    for name in ('arb', 'xor4'):
        u, e, a = out[name]
        print(f'Q22 {name:4}: uniformity {100 * u:.1f}%, inter-HD {100 * e:.1f}%, intra-HD {100 * a:.2f}%')
    for n in (5, 7, 9):
        bit, key = rep_fail(0.05, n)
        print(f'Q23 p=0.05 n={n}: bit failure {bit:.3e}, 128-bit key failure {100 * key:.2f}%, '
              f'{128 * n} response bits')
    for name in ('arb', 'xor4'):
        print(f'Q24 {name:4}: ' + ', '.join(f'{n} CRPs {100 * out[(name, n)]:.1f}%' for n in (100, 1000, 10000)))
```

</details>

```text id="puf-out" output-of="puf_q"
Q22 arb : uniformity 49.1%, inter-HD 48.9%, intra-HD 1.88%
Q22 xor4: uniformity 50.6%, inter-HD 50.1%, intra-HD 7.58%
Q23 p=0.05 n=5: bit failure 1.158e-03, 128-bit key failure 13.78%, 640 response bits
Q23 p=0.05 n=7: bit failure 1.936e-04, 128-bit key failure 2.45%, 896 response bits
Q23 p=0.05 n=9: bit failure 3.322e-05, 128-bit key failure 0.42%, 1152 response bits
Q24 arb : 100 CRPs 80.3%, 1000 CRPs 95.8%, 10000 CRPs 97.9%
Q24 xor4: 100 CRPs 49.5%, 1000 CRPs 49.3%, 10000 CRPs 49.4%
```

> [!SOLUTION] Show solution
>
> 1. **Uniformity** is the share of ones in one chip's responses; ideal 50%. **Uniqueness** is the average Hamming distance between the responses of two different chips to the same challenges, the inter-chip distance; ideal 50%, so that chips look independent. **Reliability** is measured by the intra-chip distance between repeated evaluations of the same chip; ideal 0% ([PUF metrics](/physically-unclonable-functions#metrics)).
> 2. The simulated arbiter PUF gives uniformity 49.1%, inter-chip distance 48.9% and intra-chip distance 1.88%. The 4-XOR PUF gives 50.6% and 50.1%, slightly closer to ideal, but its intra-chip distance is 7.58%, about four times worse: a response flips whenever any of the four arbiters flips, $1 - (1 - 0.0188)^4 \approx 7.3\%$.
> 3. A **strong** PUF has a challenge space too large to read out, as the arbiter PUF with $2^{64}$ challenges does, and can authenticate with fresh challenge-response pairs. A **weak** PUF has few challenges and serves as a key store: the SRAM PUF, which reads the power-up values of SRAM cells, and the ring-oscillator PUF of Suh and Devadas (DAC 2007), which compares the frequencies of oscillator pairs. Gassend and colleagues introduced delay-based silicon PUFs in 2002 (CCS) ([strong and weak PUFs](/physically-unclonable-functions#strong-weak)).

### Question 23. A key from a noisy PUF {#fuzzy-extractor}

A weak PUF has a bit error rate of 5% between enrolment and later readings. Explain the code-offset fuzzy extractor with a repetition code on one bit, then find the probability that a 128-bit key fails to reconstruct with repetition codes of length 5, 7 and 9, and how many response bits each needs. What does the helper data reveal?

> [!SOLUTION] Show solution
>
> 1. Dodis, Reyzin and Smith's code-offset construction (EUROCRYPT 2004): at enrolment, pick a secret bit $s$, encode it, and store the helper $w = r \oplus C(s)$ in public memory. With $s = 1$, $C(s) = 11111$ and the response $r = 10110$, the helper is $w = 01001$ ([fuzzy extractors](/physically-unclonable-functions#fuzzy); that chapter writes the reading as $w$ and the helper as $h$).
> 2. Later the PUF answers $r' = 10100$, one bit different. The device computes $r' \oplus w = 11101$, which is $C(s)$ with one error, and the majority vote returns 1. The key is a hash of the recovered secret bits.
> 3. A bit decodes wrongly when more than half of its $n$ copies flip. With $p = 0.05$ the bit failure is $1.158 \times 10^{-3}$ for $n = 5$, so a 128-bit key fails with probability $1 - (1 - 1.158 \times 10^{-3})^{128} = 13.78\%$. With $n = 7$ it is 2.45%, with $n = 9$ 0.42%; the response bits needed are 640, 896 and 1152.
> 4. The helper data reveals the response up to the codeword: $w$ tells the attacker which bits of $r$ are equal, so each block of $n$ response bits keeps at most 1 bit of secret. That is why the key needs $128 \times n$ bits of a [full-entropy response](/physically-unclonable-functions#bias), and why real designs use stronger codes (BCH or Reed-Muller, often concatenated with a short repetition code) to reach failure rates near $10^{-6}$ with fewer bits.

![Enrolment: the PUF response r, 10110, and the codeword of the secret bit 1, 11111, enter an XOR whose output, the helper w, 01001, is stored in public memory. Reconstruction: a later noisy response, 10100, with one flipped bit, enters an XOR with the helper from public memory; the result, 11101, goes to a majority decoder that outputs the secret bit 1, which a hash turns into the key.](figures/fuzzy.svg)

*Figure 6. The code-offset fuzzy extractor on one secret bit with a repetition code of length 5.*

### Question 24. Learning an arbiter PUF {#modelling}

An attacker collects challenge-response pairs (CRPs) from a 64-stage arbiter PUF and trains logistic regression on the parity features of the challenges. Read the simulated prediction accuracy for 100, 1000 and 10000 CRPs. Why does the attack work, why does the same model fail on a 4-XOR PUF, and what is the price of the XOR defence?

The training function is `train_lr` in the program of Question 22.

> [!SOLUTION] Show solution
>
> 1. In the [additive delay model](/physically-unclonable-functions#delay-model) the delay difference is a weighted sum of 65 parity features of the challenge, and the response is its sign. The PUF is a linear classifier in those features, which is exactly what logistic regression learns ([modelling attacks](/physically-unclonable-functions#modelling)).
> 2. On the simulated PUF the model predicts 80.3% of fresh responses after 100 CRPs, 95.8% after 1000 and 97.9% after 10000. The last value is close to the ceiling set by the PUF's own noise: the chip itself disagrees with its reference in 1.88% of evaluations, and the test compares against one noisy evaluation.
> 3. Rührmair and colleagues (CCS 2010) showed the same on their models of arbiter PUFs with logistic regression and evolution strategies, and extended the attack to XOR and feed-forward variants with more CRPs and time.
> 4. A [4-XOR PUF](/physically-unclonable-functions#xor) is the parity of four linear classifiers, which no single linear function in the parity features fits, so the same model stays at chance: 49.5%, 49.3% and 49.4%. An attacker needs a model with the product structure, many more CRPs and more computation.
> 5. The price is reliability, 7.58% intra-chip distance against 1.88% in Question 22, which means more error correction, and every added XOR stage makes it worse. Protocols that never reveal raw CRPs, or that use the PUF only as a key store behind a fuzzy extractor, remove the attacker's training data instead.

<Quiz id="q7" />

## True random number generators {#trngs}

The last two questions are about the source of every key and nonce the earlier chapters assumed: the entropy source and the health tests that watch it.

### Question 25. Health-test cutoffs and three sources {#health-tests}

(a) A binary noise source outputs 1 with probability 0.75. What are its min-entropy and its Shannon entropy per bit, and which one does NIST SP 800-90B use? (b) For an assessed min-entropy of $H = 0.5$ bits per sample and a false-positive probability $\alpha = 2^{-20}$, compute the repetition count test (RCT) cutoff and the adaptive proportion test (APT) cutoff for a window of 1024. (c) Which test fires first on a source stuck at 1, and on a source that drifts to $p(1) = 0.8$?

```python id="trng-core"
def rct_cutoff(h):
    return 1 + math.ceil(ALPHA_LOG2 / h)


def apt_cutoff(h, w=1024):
    """1 + CRITBINOM(W, 2^-H, 1 - alpha): the smallest k with P(X <= k) >= 1 - alpha, plus one."""
    p, target, cdf = 2.0**-h, 1 - 2.0**-ALPHA_LOG2, 0.0
    for k in range(w + 1):
        cdf += math.comb(w, k) * p**k * (1 - p) ** (w - k)
        if cdf >= target:
            return 1 + k
```

<details><summary>Full program</summary>

```python id="trng-full"
"""TRNG questions worked by code: min-entropy and Shannon entropy of a biased bit, the SP 800-90B repetition count
and adaptive proportion cutoffs (checked against the standard's own table), and both tests run on three simulated
binary sources (healthy, biased, stuck), seed 2026. The numbers of the sources are simulated."""
import math
import random

ALPHA_LOG2 = 20                                   # false-positive probability 2^-20


def h_min(p1):
    return 0.0 - math.log2(max(p1, 1 - p1))


def h_shannon(p1):
    return -sum(p * math.log2(p) for p in (p1, 1 - p1) if p > 0)


def rct_cutoff(h):
    return 1 + math.ceil(ALPHA_LOG2 / h)


def apt_cutoff(h, w=1024):
    """1 + CRITBINOM(W, 2^-H, 1 - alpha): the smallest k with P(X <= k) >= 1 - alpha, plus one."""
    p, target, cdf = 2.0**-h, 1 - 2.0**-ALPHA_LOG2, 0.0
    for k in range(w + 1):
        cdf += math.comb(w, k) * p**k * (1 - p) ** (w - k)
        if cdf >= target:
            return 1 + k


def first_alarm(bits, rct_c, apt_c, w=1024):
    """Index of the first sample at which each test signals a failure (None if it never does)."""
    rct = apt = None
    run, prev = 0, None
    for i, b in enumerate(bits):
        run = run + 1 if b == prev else 1
        prev = b
        if rct is None and run >= rct_c:
            rct = i + 1
        if apt is None and i % w == 0 and sum(1 for x in bits[i:i + w] if x == b) >= apt_c:
            apt = i + [j for j, x in enumerate(bits[i:i + w]) if x == b][apt_c - 1] + 1
    return rct, apt


def source(p1, n, rng):
    return [int(rng.random() < p1) for _ in range(n)]


if __name__ == '__main__':
    print(f'Q25 p(1)=0.75: min-entropy {h_min(0.75):.3f}, Shannon {h_shannon(0.75):.3f} bits per bit')
    print('Q25 table check, APT cutoffs for H = 0.2, 0.4, 0.6, 0.8, 1:',
          [apt_cutoff(h) for h in (0.2, 0.4, 0.6, 0.8, 1.0)])
    rc, ac = rct_cutoff(0.5), apt_cutoff(0.5)
    print(f'Q25 H=0.5: RCT cutoff {rc}, APT cutoff {ac} of 1024')
    rng = random.Random(2026)
    for name, p1 in (('healthy p=0.60', 0.60), ('biased  p=0.80', 0.80), ('stuck   p=1.00', 1.0)):
        r, a = first_alarm(source(p1, 1 << 16, rng), rc, ac)
        print(f'Q25 {name} (H_min {h_min(p1):.3f}): RCT alarm at {r}, APT alarm at {a}')
    print(f'Q26 ES16 words per 256-bit block {256 // 16}, min-entropy needed {128 + 64} bits, '
          f'rate {(128 + 64) / 256}; words for a 256-bit seed {2 * 256 // 16}')
```

</details>

```text id="trng-out" output-of="trng_q"
Q25 p(1)=0.75: min-entropy 0.415, Shannon 0.811 bits per bit
Q25 table check, APT cutoffs for H = 0.2, 0.4, 0.6, 0.8, 1: [941, 840, 748, 664, 589]
Q25 H=0.5: RCT cutoff 41, APT cutoff 793 of 1024
Q25 healthy p=0.60 (H_min 0.737): RCT alarm at None, APT alarm at None
Q25 biased  p=0.80 (H_min 0.322): RCT alarm at 43546, APT alarm at 1004
Q25 stuck   p=1.00 (H_min 0.000): RCT alarm at 41, APT alarm at 793
Q26 ES16 words per 256-bit block 16, min-entropy needed 192 bits, rate 0.75; words for a 256-bit seed 32
```

> [!SOLUTION] Show solution
>
> 1. Min-entropy is $-\log_2 \max_i p_i = -\log_2 0.75 = 0.415$ bits per bit; Shannon entropy is $-\sum p_i \log_2 p_i = 0.811$. SP 800-90B uses min-entropy, because an attacker guesses the most likely value first, and the worst case is what a key must survive ([min-entropy](/true-random-number-generators#min-entropy)).
> 2. The [RCT](/true-random-number-generators#health-tests) signals a failure when one value repeats $C$ times in a row, with $C = 1 + \lceil -\log_2 \alpha / H \rceil = 1 + \lceil 20/0.5 \rceil = 41$.
> 3. The APT takes a sample and counts how often that value appears in a window of 1024 samples (binary sources; 512 otherwise). Its cutoff is one more than the smallest $k$ with $P(X \le k) \ge 1 - \alpha$ for $X$ binomial with $W = 1024$ and $p = 2^{-H}$. For $H = 0.5$, $p = 0.707$ and the cutoff is 793. The same function reproduces the standard's own table: 941, 840, 748, 664 and 589 for $H$ = 0.2, 0.4, 0.6, 0.8 and 1.
> 4. On the simulated sources: a healthy source with $p(1) = 0.6$ raises no alarm in 65,536 samples. A stuck source fails the RCT at sample 41 and the APT at sample 793. A source drifting to $p(1) = 0.8$, whose min-entropy of 0.322 is below the assessed 0.5, is caught by the APT at sample 1004, while the RCT, built for total failures, waits until sample 43546.
> 5. Both tests run continuously and cost only a counter and a comparator each; the price is the rate of false alarms, $\alpha$ per test, which the standard recommends keeping between $2^{-40}$ and $2^{-20}$.

### Question 26. From noise to a seed, and the seed CSR {#seed-csr}

A RISC-V core implements Zkr. Describe the path from the noise source to a DRBG seed, how many `seed` reads a 256-bit seed needs, and what software must do in each of the four states of the `seed` CSR. Why does a frequency-injection attack on a ring-oscillator source matter for this design?

> [!SOLUTION] Show solution
>
> 1. The path is a physical noise source (for example the jitter of free-running ring oscillators sampled by a clock), health tests on the raw samples, a conditioner (a vetted function such as a hash) that compresses the raw bits into nearly full-entropy output, and a deterministic random bit generator from SP 800-90A (Hash, HMAC or CTR DRBG) that the conditioned output seeds ([conditioning](/true-random-number-generators#conditioning) and [DRBGs](/true-random-number-generators#drbg)).
> 2. Zkr's [`seed` CSR](/true-random-number-generators#seed-csr), at address 0x015, returns 16 bits of entropy per successful read. Its specification requires every 256-bit sequence of 16 such words to carry at least 192 bits of min-entropy, a rate of 0.75, so that hashing 256 raw bits yields 128 bits of full entropy (SP 800-90C asks for $s + 64$ bits of input entropy for $s$ full-entropy bits). A 256-bit seed therefore needs two such blocks, 32 successful reads.
> 3. Software reads with `csrrw rd, seed, x0`; a read without a write is illegal, and every read wipes the value so that it is never returned twice. Bits 31:30 hold the state: **ES16** (10) means bits 15:0 hold fresh entropy; **WAIT** (01) means no entropy yet, so poll again; **BIST** (00) means a self-test is running, or, if seen after another state, a non-fatal alarm to log; **DEAD** (11) is an unrecoverable failure, and security software should stop and lock down. By default only M-mode may read `seed`; `mseccfg.SSEED` and `mseccfg.USEED` grant access to S-mode and U-mode.
> 4. Markettos and Moore (CHES 2009) [injected a signal](/true-random-number-generators#frequency-injection) onto the power supply of ring-oscillator TRNGs and showed that the oscillators lock to it, so their jitter, and the entropy, largely disappears while the output can still look balanced. A locked source can still pass the RCT and the APT: its output is periodic but balanced, with no long runs and about half ones, and those two tests look only for runs and bias. That is why SP 800-90B lets the designer add tests derived from the source's model, for example counting ring periods between samples to check that the jitter is as large as the model predicts, and why the specification wants the health alarms and the DEAD state to be visible to software.

![Four boxes for the states of the seed CSR. BIST with code 00, entered at reset, runs a self-test and moves to WAIT, code 01, when the test passes. WAIT moves to ES16, code 10, when 16 bits of entropy are ready, and a read moves ES16 back to WAIT. Red arrows lead from BIST, WAIT and ES16 to DEAD, code 11, on a fatal failure. A dashed red arrow from WAIT back to BIST marks a non-fatal alarm, latched until software reads it.](figures/seed-states.svg)

*Figure 7. The four states of the seed CSR and what moves between them.*

<Quiz id="q8" />

## A whiteboard question {#whiteboard}

### Question 27. Secure memory and keys for an IoT SoC {#soc-design}

Design the protection for an IoT SoC with one RISC-V core, 256 KiB of on-chip SRAM, 4 MiB of external QSPI flash that executes in place, and 512 KiB of external PSRAM. The device must keep a per-device key without fuses for keys, generate nonces, and be safe to manufacture at an untrusted foundry. State what protects what, and the costs you would put on a slide.

> [!SOLUTION] Show solution
>
> 1. **Device key.** An SRAM PUF read at boot, with a fuzzy extractor whose helper data sits in flash; from Question 23, a repetition code of length 9 at 5% error needs 1152 response bits and still fails 0.42% of the time, so a production design uses a stronger code. The key never leaves the chip and the PUF is not readable from outside, which removes the modelling attack of Question 24.
> 2. **Randomness.** A ring-oscillator entropy source with RCT and APT running continuously (cutoffs 41 and 793 for an assessed 0.5 bits per sample), a jitter test derived from the source's model to catch a locked ring, a regulated supply against injection, a hash conditioner and a DRBG; boot code polls the `seed` CSR for 32 ES16 words and treats DEAD as fatal (Questions 25 and 26).
> 3. **Flash.** XTS-AES-128 with a key derived from the PUF key, or counter mode with a version per image tied to a fuse counter, plus a signed image verified at boot, because neither mode authenticates (Question 12).
> 4. **PSRAM.** Counter mode with 64-bit tags in PSRAM and split counters on chip: from Question 12, 8 KiB of SRAM covers 512 KiB, and the tags take 64 KiB of PSRAM. On a failed tag the engine resets the device. The cipher is round-based AES or Ascon behind the slow bus (Question 13).
> 5. **Supply chain.** Logic locking with a SAT-resilient scheme on the memory-encryption engine and other valuable IP. The PUF, its fuzzy extractor and the boot ROM are left out of the locking, since they must work before the key is loaded: the trusted test site writes the activation key into flash encrypted under the PUF-derived key, and the boot ROM decrypts it in software into the key register, so no fuse holds a key. Die IDs are registered at test against overproduction, and a monitor on the privilege bit guards against Trojans that the test set cannot reach (Questions 17 and 21).
> 6. **The slide.** 8 KiB SRAM and 64 KiB PSRAM of metadata, one extra PSRAM read per access, an AES core of about 17 kGE, a PUF and TRNG of a few thousand logic gates, and a fuzzy extractor whose failure rate must be stated against the expected number of boots. What the design does not stop: access-pattern leakage on the PSRAM bus, power analysis of the engine without masking, and a fab that inserts an analog Trojan the monitor does not watch.

## What comes next {#next}

Each part of this course ended with a mechanism and a way to attack it. Part XVI turns to how such claims are checked before silicon exists. [Verifying hardware security](/hardware-security-verification) opens it with assertions that state properties like the privilege-bit monitor of Question 17, formal tools that prove them, and fuzzers that search for the rare inputs that random testing in Question 16 could not reach.

## Sources {#sources}

- Halderman et al., "Lest We Remember: Cold Boot Attacks on Encryption Keys", USENIX Security 2008.
- Bauer, Gruhn and Freiling, "Lest We Forget: Cold-Boot Attacks on Scrambled DDR3 Memory", DFRWS EU 2016.
- Lee et al., "An Off-Chip Attack on Hardware Enclaves via the Memory Bus" (Membuster), USENIX Security 2020.
- Gueron, "A Memory Encryption Engine Suitable for General Purpose Processors", IACR ePrint 2016/204.
- Yan et al., "Improving Cost, Performance, and Security of Memory Encryption and Authentication", ISCA 2006.
- Rogers et al., "Using Address Independent Seed Encryption and Bonsai Merkle Trees", MICRO 2007.
- Borghoff et al., "PRINCE: A Low-Latency Block Cipher for Pervasive Computing Applications", ASIACRYPT 2012.
- Tehranipoor and Koushanfar, "A Survey of Hardware Trojan Taxonomy and Detection", IEEE Design & Test of Computers 2010.
- Agrawal et al., "Trojan Detection using IC Fingerprinting", IEEE S&P 2007.
- Yang et al., "A2: Analog Malicious Hardware", IEEE S&P 2016.
- Guin et al., "Counterfeit Integrated Circuits: A Rising Threat in the Global Semiconductor Supply Chain", Proceedings of the IEEE 2014.
- Imeson et al., "Securing Computer Hardware Using 3D Integrated Circuit (IC) Technology and Split Manufacturing for Obfuscation", USENIX Security 2013.
- Roy, Koushanfar and Markov, "EPIC: Ending Piracy of Integrated Circuits", DATE 2008.
- Subramanyan, Ray and Malik, "Evaluating the Security of Logic Encryption Algorithms", HOST 2015.
- Yasin et al., "Provably-Secure Logic Locking: From Theory To Practice", CCS 2017.
- Rajendran et al., "Security Analysis of Integrated Circuit Camouflaging", CCS 2013.
- Dodis, Reyzin and Smith, "Fuzzy Extractors: How to Generate Strong Keys from Biometrics and Other Noisy Data", EUROCRYPT 2004.
- Rührmair et al., "Modeling Attacks on Physical Unclonable Functions", CCS 2010.
- NIST SP 800-90B, "Recommendation for the Entropy Sources Used for Random Bit Generation", 2018.
- The RISC-V Instruction Set Manual, Volume I, scalar cryptography and entropy source (Zkr).
- Markettos and Moore, "The Frequency Injection Attack on Ring-Oscillator-Based True Random Number Generators", CHES 2009.
