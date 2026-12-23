---
title: "Memory Encryption Engines I: Confidentiality with XTS and Counter Mode, Where the Engine Sits and What It Costs"
slug: "memory-encryption-engines-confidentiality"
date: "2026-12-23"
updated: "2026-12-23"
description: "Where a memory encryption engine sits between the caches and DRAM, how it encrypts one cache line with XTS or with counter mode, what each costs in read latency, storage and hardware, and how one engine serves many keys."
tags: [hardware-security, memory-encryption, xts, ctr, tme, sme, mktme, memory-controller, latency]
series: "hardware-security"
series_order: 139
teaches: [hws-mee-placement, hws-xts-memory-encryption, hws-ctr-memory-encryption, hws-mee-latency]
mentions: [hws-xts-mode, hws-ctr-mode, hws-memory-encryption-threat-model]
prerequisites: [physical-attacks-on-memory, cipher-modes-for-memory-and-storage]
merged_from: []
---

A processor that encrypts its main memory must do so on every cache miss and every write-back, at the speed of the memory bus, without any change to the software. The [threat model of memory encryption](/physical-attacks-on-memory#threat-model) names the attacker it must stop: someone who reads a DRAM module after power-off, probes the memory bus, or puts an interposer between the processor and the module. This chapter builds the confidentiality half of the defence. It places the engine on the path from the core to DRAM, applies the two modes that memory engines use, XTS and counter mode, to a single cache line, works out what each costs in read latency, storage and hardware, and shows how one engine serves many keys. Integrity and replay protection follow in the next two chapters.

**Prerequisites:** [Physical attacks on memory](/physical-attacks-on-memory) for the attacker, and [cipher modes for memory and storage](/cipher-modes-for-memory-and-storage) for [counter mode](/cipher-modes-for-memory-and-storage#ctr) and [XTS](/cipher-modes-for-memory-and-storage#xts) themselves.

## Where the engine sits {#placement}

The idea is old. Henson and Taylor's survey of the field (ACM Computing Surveys, 2014) traces it to a patent Best filed for a microprocessor that executes encrypted programs, granted in 1979. Every design since has had to answer the same first question: where, on the path from the core to DRAM, does the cipher go?

Figure 1 shows that path for a load that misses in every cache. The request passes the L1 cache and the last-level cache (LLC), reaches the memory controller, and leaves the chip on the memory bus to the DRAM module, which sends a whole cache line back. Three positions for an engine are worth comparing.

![A horizontal path from left to right: core, L1 cache, last-level cache, memory controller, then the chip edge drawn as a dashed vertical line, then the memory bus and a DRAM module. Above the path, three candidate engine positions are marked: A between the core and the L1 cache, B inside the memory controller just before the chip edge, and C on the DRAM module. Below the path, everything left of the chip edge is labelled plaintext, trusted, and everything right of it ciphertext, reachable by the attacker. Position B is highlighted as the one deployed engines use.](figures/placement.svg)

*Figure 1. Three places for the cipher on the path from the core to DRAM. Deployed engines use position B, at the chip edge.*

**A: between the core and the L1 cache.** The caches would then hold ciphertext, and every load and store, including the L1 hits that make up most accesses, would pass through the cipher. A hit that should take a few cycles would take as long as an AES computation. No deployed design encrypts data at this point.

**B: in the memory controller, below the last-level cache.** The engine sees only two kinds of traffic: line reads after a cache miss and line writes when the cache evicts a dirty line, called a write-back. Everything on the chip, the caches included, holds plaintext, and everything that leaves the chip is ciphertext. This is the arrangement of Intel's Total Memory Encryption (TME), whose specification puts the AES-XTS engine "in the direct data path to external memory buses" and states that data inside the chip, in caches and elsewhere, stays plaintext. AMD's Secure Memory Encryption (SME) does the same with an AES engine in each on-die memory controller.

**C: on the DRAM module.** An engine there would protect a module that is removed and read elsewhere, but the bus between the processor and the module would still carry plaintext, so a probe or an interposer would see everything.

Position B wins for four reasons, each of which shapes the rest of this chapter.

- **The trust boundary is the chip.** The attacker of the threat model can reach the bus and the module but not the inside of the die, so plaintext may live anywhere on the die and ciphertext must be everything outside it.
- **The unit of work is a cache line.** With 64-byte lines, each request is four 16-byte AES blocks. A line at physical address `0x1000` holds the blocks at `0x1000`, `0x1010`, `0x1020` and `0x1030`, and the engine always encrypts or decrypts all four together, so the line is the natural data unit for the cipher.
- **The engine knows the physical address** of every request, and it knows it before the data arrives. Both modes below use that.
- **Software sees nothing.** One engine per memory controller serves every core and every device. AMD's white paper notes that a device's DMA to memory encrypted by SME is supported: to the device, it is an ordinary access with one high address bit set, the C-bit. Intel's multi-key design puts its key identifier into the I/O page tables for the same purpose. Unmodified operating systems and applications run as before.

The placement also fixes what the engine cannot do. Anything that reads memory through the caches, or through a valid page mapping, gets plaintext: a kernel bug that maps another process's page, a hypervisor that maps a guest's page, and every cache side channel work exactly as they would without encryption. The addresses on the memory bus also stay in plaintext, so an observer of the bus still learns which lines are read and written and when ([probing the memory bus](/physical-attacks-on-memory#bus-probing)). A single-key engine at the chip edge therefore answers the physical attacker only. Separating software domains takes the multiple keys of [the multi-key section](#multi-key), access control, or both.

Small microcontrollers often have no cache in front of their external memory. There the engine sits on the on-chip bus in front of an encrypted address window and sees every access, including single-byte writes that force it to read, decrypt, merge and re-encrypt a whole block. Gupta, Jati and Chattopadhyay's MemEnc (IEEE Internet of Things Journal, 2021) is an engine built for such devices: it encrypts on the fly in hardware without operating-system involvement, and they report about 23.2 kGE on a 65 nm ASIC process, a maximum clock of 401 MHz, and 1.9 mW at 250 MHz. [Memory encryption for small cores](/memory-encryption-for-small-cores#memenc) covers those designs.

<Quiz id="q1" />

## XTS on a cache line {#xts-line}

XTS is a tweakable mode: a public tweak, normally the position of the data, changes the encryption of every block without being stored anywhere. For memory, the data unit is the cache line and the tweak is its physical address $a$. With two keys $K_1$ and $K_2$ and the four blocks $P_0$ to $P_3$ of the line,

$$
\begin{aligned}
T_j &= E_{K_2}(a) \cdot \alpha^{j}, \qquad j = 0, 1, 2, 3,\\
C_j &= E_{K_1}(P_j \oplus T_j) \oplus T_j .
\end{aligned}
$$

The product is in $\mathrm{GF}(2^{128})$, and multiplying by $\alpha$ is a shift with a conditional XOR, as in [the cipher modes chapter](/cipher-modes-for-memory-and-storage#xts). The top half of Figure 2 draws the read side of this datapath.

![Two datapaths for one line of four blocks. Top, XTS: the physical address a goes into AES under key K2 to give the tweak T0, which is multiplied by alpha for each further block; each ciphertext block from DRAM is XORed with its tweak, decrypted with AES-inverse under key K1, and XORed with the tweak again to give the plaintext block. Nothing but the keys is stored. Bottom, counter mode: for each block j, a seed made of the address a, the line's version v and the block index j goes into AES under key K to give a pad, and the ciphertext block from DRAM is XORed with the pad to give the plaintext block. The version comes from a version store holding 8 bytes per line.](figures/xts-ctr-line.svg)

*Figure 2. Decrypting one line with XTS (top) and with counter mode (bottom). XTS needs the ciphertext before its cipher can start; counter mode needs only the address and the version.*

The first program is the line engine itself. It reuses the reference AES from [AES inside out](/aes-inside-out#reference) and implements both modes for a line; the counter-mode function is explained in the next section.

```python title="memenc.py"
# A line engine: one 64-byte cache line in XTS or in counter mode.
from aes_ref import encrypt


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def times_alpha(t):                     # the tweak times x in GF(2^128)
    n = int.from_bytes(t, "little") << 1
    if n >> 128:
        n ^= (1 << 128) | 0x87
    return n.to_bytes(16, "little")


def xts_line(k1, k2, addr, line, f=encrypt):    # data unit = line, tweak = address
    t, out = encrypt(addr.to_bytes(16, "little"), k2), b""
    for j in range(0, len(line), 16):
        out += xor(f(xor(line[j:j + 16], t), k1), t)
        t = times_alpha(t)
    return out


def ctr_line(k, addr, version, line):   # seed = address | version | block index
    seeds = (addr.to_bytes(6, "big") + version.to_bytes(8, "big") + j.to_bytes(2, "big")
             for j in range(len(line) // 16))
    return xor(line, b"".join(encrypt(s, k) for s in seeds))   # also decrypts
```

The second program writes one line, a 9-byte record followed by dots, as the engine would store it. It prints the first 4 bytes of each of the four ciphertext blocks, so each output line shows the whole cache line in short form.

```python title="lines.py"
# One 64-byte line written to memory under XTS and under counter mode.
from memenc import ctr_line, xor, xts_line

k1, k2, kc = bytes(range(16)), bytes(range(16, 32)), bytes(range(32, 48))
line = b"PIN=4096;" + b"." * 55            # one cache line: 9 bytes, then dots


def show(c):                               # first 4 bytes of each 16-byte block
    return " ".join(c[j:j + 4].hex() for j in range(0, 64, 16))


print("XTS @1000      ", show(xts_line(k1, k2, 0x1000, line)))
print("XTS @1000 again", show(xts_line(k1, k2, 0x1000, line)))
print("XTS @1040      ", show(xts_line(k1, k2, 0x1040, line)))
print("CTR @1000 v=7  ", show(ctr_line(kc, 0x1000, 7, line)))
print("CTR @1000 v=8  ", show(ctr_line(kc, 0x1000, 8, line)))

new = b"PIN=1234;" + b"." * 55            # rewritten, but the version stays 8
c1, c2 = ctr_line(kc, 0x1000, 8, line), ctr_line(kc, 0x1000, 8, new)
print("C1 xor C2 == P1 xor P2:", xor(c1, c2) == xor(line, new))
print("known P1 gives P2:", xor(xor(c1, c2), line)[:9])
```

```text id="lines-out"
XTS @1000       f7eb8fdb b4a9576a 2c9588a3 ce692846
XTS @1000 again f7eb8fdb b4a9576a 2c9588a3 ce692846
XTS @1040       34ac7468 7e4992b8 dc7cba71 10663bd3
CTR @1000 v=7   ab700843 80fdba49 906b0b52 ed3b6132
CTR @1000 v=8   97f9eada 827c14a9 72fc50df 88fd23f5
C1 xor C2 == P1 xor P2: True
known P1 gives P2: b'PIN=1234;'
```

The first three output lines are the XTS story.

- **Inside a line, equal blocks look different.** The last three blocks of the line are all dots, yet their ciphertexts differ, because each block has its own tweak $T_j$.
- **Across addresses, equal lines look different.** The same line at `0x1040` gives unrelated ciphertext. An attacker who copies the ciphertext of one line to another address gets garbage when it is decrypted there, so a line cannot be moved with a predictable result.
- **At one address, the same line always looks the same.** Writing the line to `0x1000` a second time gives exactly the same ciphertext. XTS is deterministic for a fixed key and address.

**What XTS costs and what it gives.** Nothing is stored besides the keys. The line stays 64 bytes, no table grows with the memory, and the whole of DRAM can be encrypted with no loss of capacity. That is why the first engines for whole-memory encryption chose XTS or a close relative. Intel's TME uses AES-XTS with a 128-bit or 256-bit key that the processor generates at every boot and that software cannot read. AMD's SME used AES with a 128-bit key "in a mode which utilizes an additional physical address-based tweak", with a key generated at every reset by the AMD Secure Processor, and fourth-generation EPYC processors document AES-XTS with 128-bit or 256-bit keys.

The price follows from the same determinism. SP 800-38E, the NIST document that approves XTS, states that it gives confidentiality only. An old ciphertext written back to the same address decrypts correctly, so replay goes unnoticed, and an observer who watches one address sees exactly when its value returns to an earlier one. The [ciphertext side channel](/confidential-vms-amd-sev#cipherleaks) turned that observation into key recovery against encrypted virtual machines. XTS also needs the inverse cipher on the read path, because the block cipher runs on the ciphertext itself.

<Quiz id="q2" />

## Counter mode on a cache line {#ctr-line}

Counter mode turns the block cipher into a pad generator. For block $j$ of the line at address $a$, the engine builds a 16-byte **seed** and encrypts it:

$$
\begin{aligned}
s_j &= a \,\|\, v \,\|\, j,\\
C_j &= P_j \oplus E_K(s_j).
\end{aligned}
$$

In `ctr_line` the seed is the address in 6 bytes, a per-line **version** $v$ in 8 bytes and the block index in 2 bytes, for $6 + 8 + 2 = 16$ bytes. Each field keeps seeds from repeating along one axis. The address separates lines, the index separates the four blocks of a line, and the version separates successive writes of the same line. The engine increments the version on every write-back, so the same plaintext written twice gets two different pads. Decryption computes the same pad and XORs it again.

The last four output lines of the program show both sides of this rule. Versions 7 and 8 of the same line at the same address have unrelated ciphertexts, which XTS cannot achieve. The final two lines show what happens when a line is rewritten without a new version. With friendly numbers for a single byte: if the pad byte is `0x5C` and two writes store `0x41` and then `0x7A`, the ciphertexts are `0x1D` and `0x26`. Their XOR, `0x3B`, equals the XOR of the plaintexts, so the pad has cancelled out. An attacker who knows the first plaintext recovers the pad as `0x1D` XOR `0x41` = `0x5C` and then the second plaintext as `0x26` XOR `0x5C` = `0x7A`. The program does the same for a whole line and recovers the new record, `PIN=1234;`, from the old one.

Yang, Zhang and Gao made this point in 2003 (MICRO), in one of the first designs that moved memory encryption to a pad: a seed built from the address alone repeats the pad on every write to that location, so they attached a sequence number to each line and changed it on every write.

**Where the versions live.** A 64-bit version per 64-byte line costs $8/64 = 12.5\%$ of memory. One gibibyte holds $2^{30}/64 = 2^{24}$ lines, so its versions take $2^{24} \times 8$ bytes $= 128$ MiB, far more than any on-chip SRAM. The versions therefore live in DRAM, and the engine keeps the recently used ones in an on-chip **counter cache**, which Yang and colleagues called a sequence number cache. A version need not be secret, since the pad depends on the key as well, and Henson and Taylor's survey notes that designs may store counters unencrypted in RAM. A version must, however, never move backwards. An attacker who restores an older version in DRAM makes the engine reuse a pad, which is the attack above. Protecting the versions in DRAM takes [a tree whose root stays on chip](/memory-integrity-and-replay-protection#merkle), the subject of [memory integrity and replay protection](/memory-integrity-and-replay-protection).

**Wrap-around.** A version of 64 bits does not wrap in practice. Even at one write-back to the same line every nanosecond, $2^{64}$ writes take about 585 years.

**Tampering.** Counter mode makes chosen changes easy: flipping bit $b$ of a ciphertext block flips bit $b$ of the plaintext, which XTS turns into a random block instead. A counter-mode engine should therefore be paired with a [MAC per line](/memory-integrity-and-replay-protection#line-mac); engines that leave it out, such as some microcontroller engines that decrypt external flash in counter mode, let an attacker [flip chosen bits](/memory-encryption-for-small-cores#flash-modes). Gueron's description of the engine of Intel SGX (IACR ePrint, 2016) is the deployed example: counter-mode encryption, a version and a MAC for every line, and a tree over the versions, described in [counter trees and the SGX memory encryption engine](/counter-trees-and-sgx-mee#sgx-mee).

**Hardware.** Encryption and decryption both run the cipher forwards on the seed, so a counter-mode engine needs no inverse AES datapath, which saves area compared with XTS.

<Quiz id="q3" />

> [!DEEPER] Going deeper
> Yang, Zhang and Gao seeded their pads with the virtual address of the line, which the memory controller does not normally see, so the cache had to keep each line's virtual address for its write-back. Deployed engines use the physical address, which the controller already has, and this has a useful side effect. When the operating system moves a page, by swapping it out and back or by migrating it, it reads the plaintext through the caches and writes it to the new physical page, and the engine re-encrypts it under the new address without any help from software. What fails is any copy made below the engine: DRAM contents moved by the module itself, or a stale ciphertext image restored at another address, decrypt to garbage.

## Read latency: hiding the cipher behind DRAM {#latency}

Every last-level cache miss waits for the engine, so cycles added on the read path slow the program directly. The difference between the two modes lies in when their cipher can start. Figure 3 draws one read miss with the numbers Yang, Zhang and Gao assumed: DRAM returns the line 100 cycles after the request, the cipher takes 50 cycles, and an XOR takes 1 cycle.

![A timeline of one read miss in three rows. Row XTS: the DRAM fetch and, in parallel, the shorter tweak computation; the decryption of the data starts only when the data arrives, and the plaintext is ready at cycle 150. Row CTR with the version on chip: the pad is computed during the DRAM fetch, and one XOR when the data arrives gives the plaintext at cycle 101. Row CTR with a version miss: the data and the version arrive together, the pad starts only then, and the XOR gives the plaintext at cycle 151. An axis below marks cycles 0, 50, 100 and 150.](figures/latency-timeline.svg)

*Figure 3. One read miss under XTS and under counter mode. Counter mode hides the cipher behind the DRAM access only when the version is already on chip.*

- **XTS.** The tweak depends only on the address, so $E_{K_2}(a)$ runs during the DRAM access. The decryption under $K_1$ needs the ciphertext and starts only when it arrives, so the line is ready at $100 + 50 = 150$ cycles.
- **Counter mode, version on chip.** The pad depends only on the address and the version, so it is computed during the DRAM access, and only the XOR remains when the data arrives: $\max(100, 50) + 1 = 101$ cycles. Yang and colleagues reported exactly this saving.
- **Counter mode, version in DRAM.** If the version misses in the counter cache, the engine fetches it together with the data, and the pad can start only when it arrives: $100 + 50 + 1 = 151$ cycles, one cycle worse than XTS.

The program below turns the three rules into functions and tries AES latencies across the range that Henson and Taylor found in the literature, from 11 to 160 cycles for a line, with 80 the most common choice. It assumes a counter cache that hits on 90% of misses.

```python title="latency.py"
# Read latency of one cache miss, in processor cycles, for three engine designs.
MEM, XOR, HIT = 100, 1, 0.9            # DRAM latency, final XOR, counter-cache hit rate


def xts(aes):                          # tweak during the fetch, then decrypt the data
    return max(MEM, aes) + aes


def ctr_hit(aes):                      # version on chip: pad computed during the fetch
    return max(MEM, aes) + XOR


def ctr_miss(aes):                     # version arrives with the data, then the pad
    return MEM + aes + XOR


def ctr_avg(aes):
    return HIT * ctr_hit(aes) + (1 - HIT) * ctr_miss(aes)


print(" AES   XTS  CTR-hit  CTR-miss  CTR-avg")
for aes in (11, 50, 80, 100, 160):
    print(f"{aes:4} {xts(aes):5} {ctr_hit(aes):8} {ctr_miss(aes):9} {ctr_avg(aes):8.1f}")

MPI, AES = 10 / 1000, 50               # misses per instruction, AES latency
cpi = 1 + MPI * MEM                    # one cycle per instruction plus the miss stalls
for name, extra in (("XTS", xts(AES) - MEM), ("CTR", ctr_avg(AES) - MEM)):
    print(f"{name}: {extra:.1f} cycles more per miss, slowdown {100 * MPI * extra / cpi:.1f}%")
```

```text id="latency-out"
 AES   XTS  CTR-hit  CTR-miss  CTR-avg
  11   111      101       112    102.1
  50   150      101       151    106.0
  80   180      101       181    109.0
 100   200      101       201    111.0
 160   320      161       261    171.0
XTS: 50.0 cycles more per miss, slowdown 25.0%
CTR: 6.0 cycles more per miss, slowdown 3.0%
```

Three things stand out in the table.

- **Counter mode hides the cipher completely only while the cipher is no slower than DRAM.** Up to an AES latency of 100 cycles a counter-cache hit costs 101 cycles whatever the cipher. At 160 cycles the pad itself becomes the critical path, and the hit costs 161.
- **XTS always adds the full cipher latency**, and more once the cipher is slower than DRAM, because the tweak is then not ready when the data arrives.
- **The counter cache decides the average.** With 90% hits and a 50-cycle cipher, the average read takes $0.9 \times 101 + 0.1 \times 151 = 106$ cycles, against 150 for XTS. A worse hit rate moves the average towards the XTS figure.

The last two output lines translate this into program speed with a deliberately simple core that stops on every miss. With 10 misses per 1000 instructions and one cycle per instruction otherwise, the base cost is $1 + 0.01 \times 100 = 2$ cycles per instruction. XTS adds $0.01 \times 50 = 0.5$ of them, a 25% slowdown, and counter mode adds $0.01 \times 6 = 0.06$, a 3% slowdown.

A real out-of-order core overlaps several misses and prefetches ahead, so measured costs are smaller, and they vary widely with the workload. Yang and colleagues measured an average slowdown of 16.7% over 11 SPEC2000 programs for decryption in the read path with their 50-cycle cipher. Henson and Taylor's survey quotes an average of 21% for the same kind of direct encryption in another study, and 1.6% for a counter-mode design. The vendors of the XTS engines in servers describe the cost only in words: Intel expects the impact of TME to be "relatively small" and highly dependent on the workload, and AMD calls the extra latency small and the overall effect very small, with no added latency for unencrypted pages. Both statements fit the model: what decides the cost is the ratio of the cipher latency to the whole miss, and fast AES hardware makes that ratio small.

**Writes are cheaper.** A write-back leaves the cache through a write buffer, and nothing waits for it, so encryption on the write path costs bandwidth but no latency. A counter-mode engine can even compute the pad for version $v + 1$ while the dirty line is still in the cache.

**Throughput.** The engine must also keep up with the bus. Take a 64-bit channel at 3200 million transfers per second: it moves $8 \times 3.2 \times 10^{9} = 25.6$ GB/s, or $1.6 \times 10^{9}$ blocks of 16 bytes every second. A round-based AES core computes one round per cycle and needs 10 cycles per AES-128 block ([AES in hardware](/aes-inside-out#hardware)), so at a 1.6 GHz engine clock it delivers $1.6 \times 10^{8}$ blocks per second, a tenth of what is needed. The engine therefore needs 10 such cores per channel, or one core unrolled into 10 pipelined round stages that accepts a new block every cycle. Area is the real cost of a fast engine. Henson and Taylor quote a claim that a 40-cycle latency takes four chained AES units and about 300,000 logic gates, and an estimate of 86,655 logic gates for one AES unit in the AEGIS processor.

<Quiz id="q4" />

<Quiz id="q5" />

## Many keys in one engine {#multi-key}

A single key protects every byte of memory against the physical attacker and against nobody else, since all software reads plaintext through the caches. If instead the engine holds several keys and selects one per access, memory written under one key reads as garbage under another. That gives a cryptographic separation between virtual machines or tenants, on top of the protection against the physical attacker. Each vendor attaches a key selector to every memory request.

**Intel TME-MK.** Intel's multi-key extension carries a **KeyID** in the upper bits of the physical address, starting at the highest address bit the processor implements. The engine holds a key table indexed by the KeyID, and for each entry software chooses, with the `PCONFIG` instruction, one of three behaviours: encrypt with a given key, which the processor generates or software supplies, do not encrypt, or use the TME key. KeyID 0 is always the TME key. The capability register allows up to 15 KeyID bits and up to $2^{15} - 1 = 32767$ keys besides KeyID 0.

Taking KeyID bits from the address costs address space. On a processor with 46 physical address bits and 6 KeyID bits, as in Figure 4, $46 - 6 = 40$ bits remain to address memory, which is $2^{40}$ bytes, 1 TiB, and there are $2^{6} = 64$ KeyIDs.

![A 46-bit physical address drawn as a bar: the top 6 bits are labelled KeyID and the low 40 bits address in memory, 1 TiB. An arrow from the KeyID field goes to a key table inside the memory controller with four example rows: the TME key, the key of one virtual machine, the key of another, and no encryption. The selected key feeds an AES-XTS engine, and a second arrow from the low address bits feeds the same engine as the tweak. A note says the KeyID never leaves the chip and is not part of the tweak.](figures/keyid-address.svg)

*Figure 4. A KeyID in the upper address bits selects a key; the remaining address bits form the XTS tweak.*

The KeyID is part of the physical address everywhere on the chip, but it never appears on the memory bus and is not part of the XTS tweak. The caches and TLBs therefore treat two addresses that differ only in their KeyID as two different lines, although they name the same bytes of DRAM. If a page is mapped under two KeyIDs, the cache can hold two plaintext copies of one line, and whichever is written back last overwrites the other with ciphertext under its own key. Intel's specification asks software to avoid such aliases, and before a page changes KeyID it must flush the page's lines from the caches (`CLFLUSH`, `CLWB` or `WBINVD`), then zero the page through the new KeyID so that no data leaks between domains. AMD states the same rule for SME: the hardware does not keep encrypted and unencrypted copies of a page coherent, and a page must be flushed from the caches before its C-bit changes.

**Who selects the key.** In TME-MK the hypervisor may attach any KeyID to any page, its own or a guest's, so multiple keys separate guests from each other and from the physical attacker but leave all of them open to the hypervisor. The trusted designs move the choice out of the hypervisor's hands.

| Design | Key selector on each access | Who controls the keys or their assignment |
|---|---|---|
| Intel TME | none, one key | the processor, at every boot |
| Intel TME-MK | KeyID in the upper physical address bits | the operating system or hypervisor, with `PCONFIG` |
| Intel TDX | private KeyIDs, usable only by the TDX module | the TDX module |
| AMD SME | C-bit in the page table entry: encrypt or not | the AMD Secure Processor generates the one key |
| AMD SEV | address space identifier (ASID) of the guest | the AMD Secure Processor loads a key per guest |
| Arm CCA with MEC | memory encryption context identifier (MECID) | the Realm Management Monitor assigns MECIDs to Realms |

AMD's SEV gives each virtual machine its own key, selected by the guest's ASID and loaded by the AMD Secure Processor, which the hypervisor cannot read ([SEV](/confidential-vms-amd-sev#sev-encryption)). A SEV guest cannot receive DMA into its encrypted memory, so it passes device data through unencrypted bounce buffers. Intel's TDX reserves a range of KeyIDs that only its TDX module can put into an address and can add a MAC per line ([TDX memory](/confidential-vms-tdx-cca-cove#tdx-memory)). Arm's Confidential Compute Architecture requires the Realm, Secure and Root physical address spaces to be encrypted, and its Memory Encryption Contexts extension tags every access with a MECID. Accesses from the non-secure, secure and root worlds use MECID 0, while the Realm world can give each Realm its own context. A RISC-V system on chip can place an engine at the same point, since nothing in the engine depends on the instruction set; only the key selector has to come from the platform's own isolation mechanism.

<Quiz id="q6" />

<Quiz id="q7" />

## What confidentiality alone leaves open {#limits}

An engine of either kind at the chip edge stops the attacks of the threat model that only read: a [cold-boot image](/physical-attacks-on-memory#cold-boot) of a module, a probe on the data lines of the bus, and a stolen module, including a non-volatile one. It does not stop an attacker who writes, the active attacker of [the threat model](/physical-attacks-on-memory#active-attacks). The table sets out what each mode leaves open and what it costs.

| | XTS | Counter mode |
|---|---|---|
| Extra storage per 64-byte line | none | 8-byte version (12.5%) |
| Read latency added (100-cycle DRAM, 50-cycle AES) | 50 cycles | 1 cycle on a version hit, 51 on a miss |
| Cipher hardware | forward and inverse AES | forward AES only |
| Same data rewritten at one address | same ciphertext | new ciphertext |
| Forged ciphertext (spoofing) | decrypts to a random block, undetected | flips chosen bits, undetected |
| Line moved to another address (splicing) | garbage, undetected | garbage, undetected |
| Old line written back (replay) | accepted | accepted, and a rolled-back version reuses the pad |

Two more leaks remain under both modes. The addresses on the bus are not encrypted, so the access pattern is visible, and software that reaches memory through the caches sees plaintext unless keys or access control stop it. Every row marked "undetected" calls for a [MAC bound to the address and the version](/memory-integrity-and-replay-protection#line-mac), and [the replay row](/memory-integrity-and-replay-protection#replay) calls for versions the attacker cannot roll back. [Memory integrity and replay protection](/memory-integrity-and-replay-protection) adds both, and pays for them with more metadata and more DRAM traffic per read.

## A last exercise: a random nonce per word {#last-exercise}

A design team for a small system on chip proposes to encrypt external memory one 32-bit word at a time. On every write the engine draws a fresh random 32-bit nonce, stores it in DRAM next to the word, and encrypts the word with a pad computed from the key, the word's address and the nonce. Answer four questions. How much DRAM does the scheme use compared with unprotected memory? After how many writes to one address does a repeated nonce at that address become more likely than not? How long is that at one write per microsecond? What would you change?

> [!SOLUTION] Show solution
>
> 1. **Storage.** Each 4-byte word carries a 4-byte nonce, so DRAM use doubles: the overhead is 100%, against 12.5% for a 64-bit version per 64-byte line.
> 2. **When a nonce repeats.** A pad repeats when two writes to the same address draw the same nonce. With $N = 2^{32}$ possible nonces and $n$ writes, the birthday bound gives the probability of at least one repeat as
>
>    $$
>    p \approx 1 - e^{-n^2 / (2N)} .
>    $$
>
>    Setting $p = 0.5$ gives $n \approx \sqrt{2N \ln 2}$, which is about 77163 writes, far fewer than the $2^{32}$ writes it would take to hit one particular nonce value.
> 3. **How long that takes.** At one write per microsecond, 77163 writes take about 0.077 seconds. A busy variable on the stack is rewritten that often in a fraction of a second, so pad reuse is a routine event.
> 4. **What to change.** Replace the random nonce with a per-word or per-line counter that increments on every write, so that no value repeats until the counter wraps. Group words into lines so one counter covers several words and the overhead drops. Keep the counters where the attacker cannot roll them back, or protect them with a tree, and add a MAC, since the scheme as proposed detects no tampering at all.

This is the scheme of MemEnc, which [memory encryption for small cores](/memory-encryption-for-small-cores#nonce-repeat) examines with the paper's own numbers.

<Quiz id="q8" />

The next chapter starts from the counter-mode engine of this one and adds the missing pieces: a MAC per line bound to the address and the version, and a tree that keeps the versions honest.
