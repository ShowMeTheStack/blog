---
title: "Memory Encryption for Microcontrollers and Small SoCs: Budgets, Lightweight Ciphers and External Flash"
slug: "memory-encryption-for-small-cores"
date: "2026-12-23"
updated: "2026-12-23"
description: "How memory encryption shrinks to fit a microcontroller: encrypted execute-in-place flash with XTS or counter mode, the MemEnc engine and its random nonces, the SRAM budget for versions and tags, and how to choose between AES, PRINCE and Ascon by latency and area."
tags: [hardware-security, memory-encryption, flash-encryption, execute-in-place, xts, counter-mode, prince, ascon, microcontrollers, opentitan]
series: "hardware-security"
series_order: 142
teaches: [hws-flash-encryption, hws-metadata-budget-small-soc, hws-lightweight-cipher-choice]
mentions: [hws-ascon-aead, hws-xts-memory-encryption]
prerequisites: [counter-trees-and-sgx-mee]
merged_from: []
---

A server's memory encryption engine protects many gigabytes of DRAM behind a large last-level cache, and it can spend a large piece of silicon on pipelined AES and on caches for its metadata. A microcontroller faces the same physical attacker with far less: a few hundred KiB of SRAM, often no cache in front of external memory, a cipher budget of a few thousand logic gates, and firmware that runs straight out of an external flash chip.

This chapter shrinks the engines of the previous chapters to fit: encrypted execute-in-place flash, the MemEnc engine for external RAM, the metadata budget when SRAM is scarce, and the choice between AES, PRINCE and Ascon.

**Prerequisites:** [Counter trees and the SGX memory encryption engine](/counter-trees-and-sgx-mee) for versions, [split counters](/counter-trees-and-sgx-mee#split-counters) and trees; [cipher modes for memory and storage](/cipher-modes-for-memory-and-storage) for counter mode and XTS; and [Ascon](/hashes-macs-and-lightweight-aead#ascon) for the lightweight authenticated cipher.

## What a small SoC must protect {#threat}

The trust boundary of a microcontroller is its package, as in the [memory-encryption threat model](/physical-attacks-on-memory#threat-model). Inside sit the core, the on-chip SRAM, often an embedded flash or a boot ROM, and one-time-programmable fuses that can hold keys. Outside, on many designs, sits a serial NOR flash chip that holds the firmware, connected over a quad or octal SPI bus. Embedded flash is expensive on small process nodes, so a chip with large firmware often has none. Some designs also add external pseudo-static RAM (PSRAM) or SDRAM for data.

An attacker who holds the board can do four things to that external memory:

- **Read the flash chip.** A clip or a desoldered chip and a cheap programmer dump the whole firmware, together with any keys or calibration secrets stored in it.
- **Probe the bus.** A quad SPI bus has a clock, a chip select and four data lines running at tens of MHz, which a logic analyser can record far more easily than a DDR bus.
- **Write the flash.** The attacker can patch code, restore an older image with a known bug, or fit a chip with chosen contents.
- **Interpose.** A device between the SoC and the chip can answer each read with different data.

On-chip SRAM is much harder to reach: the attacker must open the package and probe or image the die. The three goals of the threat model apply to the external memory: confidentiality against the dump and the probe, integrity against patching, and freshness against rollback.

![A microcontroller package drawn as a large box with a dashed trust boundary. Inside: the core with a small cache, the on-chip SRAM, a boot ROM, OTP fuses holding the key, and an encryption engine between the cache and the external-memory controller. Outside, on the board: a quad-SPI flash chip holding the firmware and a PSRAM chip holding data, each joined to the controller by a bus. Four attacker labels point at the outside parts: dump the flash chip, probe the SPI bus, rewrite or roll back the image, and an interposer that answers reads with different data.](figures/soc-boundary.svg)

*Figure 1. The trust boundary of a small SoC is the package. The external flash and RAM, and the buses to them, are in the attacker's hands.*

Encryption on its own answers only the first goal. Integrity of the firmware at boot is the job of [secure boot](/secure-boot-and-chains-of-trust#one-stage): the boot ROM checks a signature over the image before running it. Execute-in-place, described next, weakens that check. The core reads the flash again on every cache miss, long after the signature was verified, so an interposer that serves the genuine image during the check and modified lines later is never caught by the boot-time signature. This is a time-of-check to time-of-use gap. Closing it takes either a check on every line at run time or copying the code into internal SRAM and verifying it there before it runs.

<Quiz id="q1" />

## Execute in place from encrypted flash {#xip}

With **execute in place** (XIP), the flash controller maps the external chip into the address space, and the core fetches instructions and constants directly from it through a small cache. A cache miss becomes one read command on the SPI bus for a whole line. **On-the-fly decryption** puts a cipher engine between the cache and the flash controller: the line leaves the chip as ciphertext, crosses the bus as ciphertext, and leaves the engine as plaintext, with no software involved. Writes are rare. The firmware is encrypted once, by the vendor's tool or by the bootloader during an update, so the engine on the read path only ever decrypts.

![A row of blocks from left to right: the core, its instruction cache, the decryption engine, the quad-SPI controller, the package edge, and the flash chip. A miss request carries the line address from the cache through the engine to the flash. The line comes back as ciphertext over the four data lines and is XORed with a pad in the engine. Above the engine, a small box computes the pad from the line address, a version register and the key while the flash is still sending.](figures/xip-path.svg)

*Figure 2. The read path of encrypted execute-in-place flash. In counter mode the engine computes the pad from the address while the line is still on the bus.*

**What the engine costs.** The engine's cost is the number of cycles it adds after the last byte of the line has arrived. Take friendly numbers for a quad SPI read of a 32-byte line, with the flash and the engine on the same clock. The command, the address and the dummy cycles take 20 cycles. Then four data lines deliver one byte every 2 cycles, so the 32 bytes take 64 cycles and the line is complete after $20 + 64 = 84$ cycles. The first 16-byte block has arrived after $20 + 32 = 52$ cycles. Assume a round-based AES-128 engine that computes one round per cycle, so one 16-byte block takes 10 cycles.

- **Counter mode.** The pad for block $j$ is $E_K(\text{address} \,\|\, \text{version} \,\|\, j)$. Every input is known when the request starts, so both pads are ready after 20 cycles, long before the data. When a block arrives, one XOR finishes it, and the line is ready after 84 cycles, as without encryption.
- **XTS.** The tweak depends only on the address and is ready early, but each block must pass through AES after its ciphertext arrives. The first block finishes at $52 + 10 = 62$ and the second at $84 + 10 = 94$, so XTS adds one AES latency, 10 cycles, to every line.

The program below models these two engines and two more that later sections use: Ascon, and a single 32-bit read from one-cycle on-chip SRAM.

```python title="latency.py"
# When is the plaintext ready? Cycles after a request, for a 32-byte flash line and a 1-cycle SRAM word.
HEAD, PER_BYTE, BLK = 20, 2, 16                  # quad-SPI: command+address+dummy, then 2 cycles per byte
AES, PRINCE, INIT, MID, FINAL = 10, 1, 12, 8, 12 # cycles: AES-128 round-based, PRINCE unrolled, Ascon rounds
arrive = [HEAD + PER_BYTE * BLK * (j + 1) for j in range(2)]   # when each 16-byte block has arrived


def ctr(pad_cycles):                             # pads depend only on address and version
    pads = [pad_cycles * (j + 1) for j in range(2)]
    return max(max(a, p) for a, p in zip(arrive, pads))


def xts():                                       # each block needs AES after its ciphertext arrives
    done = AES                                   # tweak E_K2(address) computed while waiting
    for a in arrive:
        done = max(a, done) + AES
    return done


ascon = max(arrive[0], INIT) + MID               # keystream for block 1 needs ciphertext block 0
ascon_tag = max(arrive[1] + PER_BYTE * BLK, max(arrive[1], ascon) + MID + FINAL)
print(f"flash line, no cipher {arrive[1]}, AES-CTR {ctr(AES)}, AES-XTS {xts()}")
print(f"flash line, Ascon-AEAD128: plaintext {max(arrive[1], ascon)}, tag checked {ascon_tag}")
print(f"SRAM word, no cipher 1, PRINCE-CTR {max(1, PRINCE)}, AES-CTR {max(1, AES)}, Ascon {max(1, INIT)}")
```

```text id="latency-out"
flash line, no cipher 84, AES-CTR 84, AES-XTS 94
flash line, Ascon-AEAD128: plaintext 84, tag checked 116
SRAM word, no cipher 1, PRINCE-CTR 1, AES-CTR 10, Ascon 12
```

On slow external flash, counter mode hides a slow, small cipher completely, and XTS costs about $10/84 \approx 12$ percent more time per line. The precomputation needs one condition: the version must be known when the request starts. For flash, the version is one register per region, so it is. For RAM with a version per line stored outside the chip, the engine must first read the version and only then start the pad, and [the hiding is lost](/memory-encryption-engines-confidentiality#latency). That is one reason the [metadata budget](#budget) tries to keep versions on chip.

![A timeline from 0 to 120 cycles. Top row, the flash bus: command, address and dummy cycles from 0 to 20, data block 0 from 20 to 52, data block 1 from 52 to 84, and for Ascon a 16-byte tag from 84 to 116. Counter-mode row: two AES pads from 0 to 10 and 10 to 20; the line is ready at 84. XTS row: the tweak from 0 to 10, AES on block 0 from 52 to 62 and on block 1 from 84 to 94; the line is ready at 94. Ascon row: initialisation from 0 to 12, 8 rounds from 52 to 60, 8 rounds from 84 to 92, finalisation from 92 to 104; the plaintext is ready at 84 and the tag is checked at 116. A dashed line marks cycle 84.](figures/line-timeline.svg)

*Figure 3. One 32-byte line from quad-SPI flash under three engines. Counter mode finishes with the data; XTS adds one AES latency; an authenticated read waits for its tag.*

## CTR or XTS for flash {#flash-modes}

Latency favours counter mode. Two other properties of flash favour XTS.

**Counter state across updates.** Counter mode needs a counter block that never repeats under one key. Flash content changes rarely and as a whole image, so a version per line is unnecessary, and deployed counter-mode engines keep one version per region and change it, or the key, with every new image. If an update forgets, the old and new images are encrypted with the same pads, and the XOR of the two ciphertexts is the XOR of the two images, which [gives away](/cipher-modes-for-memory-and-storage#ctr-reuse) the new image to anyone who has the old one. XTS keeps no such state. Equal content at the same address encrypts to equal ciphertext under XTS, which reveals only which lines did not change.

**Precise edits to code.** Neither mode authenticates, so an attacker can write ciphertext into the flash. In counter mode, flipping a ciphertext bit flips the same plaintext bit, which is a precise edit. RISC-V makes the danger concrete: the branch instructions `beq` and `bne` differ only in bit 12, the lowest bit of the funct3 field (000 for `beq`, 001 for `bne`). The program, which uses the reference AES from [AES inside out](/aes-inside-out#reference), encrypts a 32-byte line of code holding `beq a0, a1, +8` as word 2, flips bit 12 of that word in the ciphertext, and decrypts under each mode.

```python title="xip_flash.py"
# One ciphertext bit flipped in a 32-byte line of encrypted code, under AES-CTR and AES-XTS.
from aes_ref import decrypt, encrypt
K1, K2, ADDR = bytes(range(16)), bytes(range(16, 32)), 0x1000   # demo keys, line address
CODE = bytes.fromhex("1305000093050000" "6304b50013051000" "6780000013052000" "6780000000000000")
def xor(a, b): return bytes(x ^ y for x, y in zip(a, b))

def ctr(line, ver=1):                             # counter block = address | version | block
    pads = [encrypt(((ADDR << 32 | ver) << 8 | j).to_bytes(16, "big"), K1) for j in (0, 1)]
    return xor(line, b"".join(pads))

def xts(line, f=encrypt):                         # one data unit per line, tweak from address
    t, out = encrypt(ADDR.to_bytes(16, "little"), K2), b""
    for j in (0, 16):
        out += xor(f(xor(line[j:j + 16], t), K1), t)
        n = int.from_bytes(t, "little") << 1        # tweak times alpha in GF(2^128)
        t = (n ^ (0x87 if n >> 128 else 0)).to_bytes(17, "little")[:16]
    return out

def show(name, line):                             # decode word 2 of the line
    w = int.from_bytes(line[8:12], "little")
    op = {0: "beq", 1: "bne"}.get(w >> 12 & 7, "?") if w & 0x7F == 0x63 else "not a branch"
    print(f"{name:5} word 2 = {w:08x} ({op}), bytes changed: {sum(a != b for a, b in zip(line, CODE))}")

flip = lambda c: c[:9] + bytes([c[9] ^ 0x10]) + c[10:]          # attacker flips bit 12 of word 2
show("plain", CODE); show("CTR", ctr(flip(ctr(CODE)))); show("XTS", xts(flip(xts(CODE)), decrypt))
```

```text id="xip-out"
plain word 2 = 00b50463 (beq), bytes changed: 0
CTR   word 2 = 00b51463 (bne), bytes changed: 1
XTS   word 2 = 5fd75878 (not a branch), bytes changed: 16
```

Under counter mode the branch now jumps when the registers differ, and nothing else in the line changed. A check such as "skip the signature failure path if the values are equal" becomes its opposite with one bit. Under XTS the flipped bit passes through AES, and all 16 bytes of the block, four instructions, decrypt to unpredictable values, so the most likely result is an illegal-instruction trap. XTS still does not give integrity. The attacker can scramble a chosen block, restore an older ciphertext of the same block, and try again after every reset, as [what XTS leaves open](/cipher-modes-for-memory-and-storage#xts-limits) explains. What it removes is the precise, chosen edit, and with it the cheapest attack on encrypted code.

<Quiz id="q2" />

## Flash encryption in shipping microcontrollers {#deployed}

**Espressif ESP32.** The original ESP32 encrypts flash with AES-256 and derives a separate key for every 32-byte block by XORing bits of the block's flash offset into the main key. Both 16-byte AES blocks inside a 32-byte block use the same derived key, so this is ECB within the block. Espressif's documentation states the consequence: when two adjacent 16-byte blocks hold identical content, such as erased areas or padding, they encrypt to a matching pair, which lets an observer compare devices at a high level, for example to spot identical firmware.

**Espressif ESP32-C3.** It uses XTS-AES-128 with a 256-bit key, the pair of 128-bit keys XTS needs, stored in an eFuse block that software cannot read. Everything the core reads through the MMU's flash cache is decrypted transparently, and encrypted writes must be at least 16 bytes and 16-byte aligned. The documentation notes that flash encryption alone may not stop an attacker from modifying the firmware and recommends combining it with secure boot, and it advises against sharing one flash key between devices.

**STMicroelectronics OTFDEC.** The on-the-fly decryption engine of STM32 microcontrollers such as the H7B and H73 series decrypts read traffic to memory-mapped Octo-SPI flash with AES-128 in counter mode. Its counter block packs a 64-bit nonce, a 16-bit region firmware version, a 2-bit region number and the address of the 16-byte block. One engine has four regions, each with its own key. The version field is the update rule turned into hardware: a new image gets a new version, so its pads never repeat those of the old image, as long as the vendor's tooling increments it. On parts with TrustZone, only secure software can reach the keys.

**NXP.** The i.MX RT1010 crossover processor's flash interface includes an on-the-fly AES decryption block (OTFAD) that decrypts quad-SPI flash with AES-128 in counter mode.

| Engine | Cipher and mode | Per-image state | Run-time integrity |
|---|---|---|---|
| ESP32 | AES-256, key tweaked per 32-byte block, ECB inside it | none | none; secure boot at boot |
| ESP32-C3 | XTS-AES-128 (256-bit key pair) | none | none; secure boot at boot |
| STM32 OTFDEC | AES-128 CTR | 64-bit nonce, 16-bit version per region | none |
| NXP i.MX RT1010 OTFAD | AES-128 CTR | key and counter per region | none |

None of the four authenticates a line when it is fetched, so all of them depend on secure boot for integrity and inherit the time-of-check gap from the first section. A product that faces interposers has to execute its sensitive code from internal SRAM after checking it, or add per-line tags, whose cost the [metadata budget](#budget) computes.

<Quiz id="q3" />

## Encrypting external RAM: MemEnc {#memenc}

Flash is read-mostly, so its counters are cheap. RAM is written constantly, and that changes the design. In 2021, Gupta, Jati and Chattopadhyay described MemEnc, a lightweight engine that encrypts external DRAM transparently for Internet-of-Things devices (IEEE Internet of Things Journal).

**Threat model.** The attacker reads DRAM through bus snooping, probing or cold-boot attacks, and MemEnc aims at confidentiality of everything that goes off chip. Software isolation is left to Arm TrustZone, whose access control also covers the engine itself. The paper does not try to detect modified or replayed data.

**Platform.** MemEnc runs on a Xilinx Zynq, an Arm Cortex-A9 with programmable logic beside it. The engine sits in the logic as a bus peripheral: its slave port receives the processor's accesses to an "encrypted window" in the address map, and its master port forwards them to DRAM. The system is neither RISC-V nor a microcontroller, but every design choice aims at a small device.

**Mechanism.** For every 32-bit word written, the engine draws a fresh random 32-bit nonce, encrypts the DRAM address together with the nonce under AES-128, keeps 4 of the 16 output bytes as the pad, XORs the pad into the data, and stores the ciphertext and the nonce side by side. A read fetches both, recomputes the pad and XORs again. Using only 4 bytes wastes 12 bytes of every AES output, but it means a small write never touches a neighbouring 16-byte block. A 2-byte write at address 15 would otherwise straddle two AES blocks and force the engine to read, decrypt, merge and re-encrypt 32 bytes. A write of 8 or 16 bits still reads and decrypts its 32-bit word, because the whole word is re-encrypted under a new nonce.

![Two layouts. Top, the main design: the DRAM address and a random 32-bit nonce go into AES-128 under key K; 4 of the 16 output bytes form a pad, which is XORed with the 32-bit data word; DRAM stores the 4-byte ciphertext C and the 4-byte nonce N, so each word takes twice its size. Bottom, the variant: a random 64-bit nonce, and the 8 bytes XORed with the pad are the data word followed by the S-box applied to each data byte; DRAM stores 8 bytes of ciphertext and the 8-byte nonce, four times the data.](figures/memenc-layout.svg)

*Figure 4. MemEnc's two layouts. Every word carries its nonce in DRAM, so the memory doubles, or quadruples in the variant.*

The variant in the lower half of Figure 4 uses a 64-bit nonce and also stores $S[\text{data}]$, the AES S-box applied to each data byte, so that a fault attacker must flip matching bits in two places. The paper presents this as a design intent; it reports no fault experiment.

**Reported cost.** On the FPGA, MemEnc runs at 175 MHz and needs 1648 LUTs and 885 registers, of which one AES-128 instance takes 1282 LUTs. As an ASIC in 65 nm it reaches 401 MHz, takes 23.2 kGE (thousand gate equivalents, the area of that many two-input NAND gates), of which AES takes 17.2 kGE, and draws about 1.9 mW at 250 MHz. One AES instance serves both reads and writes, since the two never overlap. The measured bandwidth was 10.9 MB/s for reads and 10.5 MB/s for writes, limited by the processor's programmed I/O path to the logic, which the authors put below 25 MB/s even without encryption. A program that computes digits of pi ran 14.3 times slower with only its heap encrypted and 311.6 times slower with all of its memory encrypted. Those slowdowns describe that bus path and an uncached engine, and cannot be compared with engines that sit behind a cache.

**Limits.** MemEnc gives confidentiality only. Since each nonce sits in DRAM beside its data, an attacker can copy an old (ciphertext, nonce) pair back over a newer one, and the engine decrypts it without complaint. The paper argues that random nonces and the use of only a few output bytes make differential power analysis impractical, but it reports no power measurements. Its random nonces also repeat far sooner than the paper estimates, as the next section shows.

<Quiz id="q4" />

## Random nonces and the birthday bound {#nonce-repeat}

The pad depends on the address and the nonce, so a repeat matters only at one address. MemEnc's paper argues that an attacker must write the same location $2^{32}$ times before a (key, nonce) pair repeats: $2^{32}$ writes of 4 bytes are $2^{34}$ bytes, 16 GiB, which at 10 MiB/s take 1638 seconds, about 27 minutes, matching the paper's "about half an hour".

That count is the number of possible nonces. Random nonces collide much sooner, by the birthday effect ([an earlier exercise](/memory-encryption-engines-confidentiality#last-exercise) estimated this). After $n$ writes to one address with independent random nonces from $N = 2^{32}$ values, the probability $P_n$ that some nonce has repeated is

$$
\begin{aligned}
P_n &= 1 - \prod_{i=0}^{n-1}\left(1 - \frac{i}{N}\right)\\
&\approx 1 - e^{-n(n-1)/(2N)} ,
\end{aligned}
$$

which reaches one half near $n \approx \sqrt{2 \ln 2 \cdot N}$. The program computes the exact product and checks it with a seeded simulation.

```python title="nonce_repeat.py"
# Fresh random 32-bit nonces for every write to one address: when does a nonce repeat?
import math
import random

N = 2**32                                      # possible nonce values
RATE = 10 * 2**20 / 4                          # 4-byte writes per second at 10 MiB/s


def p_repeat(n):                               # exact P(some repeat among n nonces)
    return 1 - math.exp(sum(math.log1p(-i / N) for i in range(n)))


n50 = math.floor(math.sqrt(2 * N * math.log(2)))
while p_repeat(n50) < 0.5:                     # smallest n with P >= 0.5
    n50 += 1
rng, runs, total = random.Random(2026), 400, 0
for _ in range(runs):                          # simulate: draw until a value repeats
    seen = set()
    while (x := rng.getrandbits(32)) not in seen:
        seen.add(x)
    total += len(seen) + 1
print(f"P(repeat) after 2^16 writes: {p_repeat(2**16):.3f}")
print(f"writes for a 50% chance of a repeat: {n50}")
print(f"they take {n50 / RATE * 1000:.0f} ms; 2^32 writes take {N / RATE:.0f} s")
print(f"mean writes to the first repeat, {runs} runs, seed 2026: {total / runs:.0f}")
```

```text id="nonce-out"
P(repeat) after 2^16 writes: 0.393
writes for a 50% chance of a repeat: 77164
they take 29 ms; 2^32 writes take 1638 s
mean writes to the first repeat, 400 runs, seed 2026: 80119
```

A loop that keeps writing one variable has an even chance of reusing a pad after 77,164 writes, which take 29 ms at the paper's rate. Half an hour is the time to use up all $2^{32}$ values, which a random choice never waits for. The simulated mean of 80,119 writes agrees with the theoretical expectation $\sqrt{\pi N / 2} \approx 82{,}137$ within the spread of 400 runs. The attacker does not have to guess when it happens, because the nonces are stored in the clear next to the data: two equal nonces at one address announce two words encrypted with the same pad, and their ciphertexts XOR to the XOR of the two plaintext words.

The 64-bit variant has the same problem at a larger scale. Its even chance of a repeat comes after about $\sqrt{2 \ln 2 \cdot 2^{64}} \approx 5.06 \times 10^9$ writes to one address, which at the same rate take about 32 minutes, while the paper quotes $2.23 \times 10^5$ years, the time for $2^{64}$ writes. The fix is the one the larger engines use: a per-word or per-line **counter** instead of a random nonce. A 32-bit counter never repeats until it wraps after $2^{32}$ writes, and the engine can re-key before that. A counter in DRAM still allows replay, which brings back the question of where versions live.

<Quiz id="q5" />

## The metadata budget {#budget}

Integrity and freshness need state for every line: a **version** that keeps pads unique and detects replay, and a **tag** that detects modification. On a server, versions live in DRAM under a [counter tree](/counter-trees-and-sgx-mee#counter-tree) and a metadata cache hides most of the walks. On a microcontroller, the on-chip SRAM is both the place where versions are safe and the memory the application needs, so every byte of metadata is a byte the firmware loses. The budget arithmetic is simple, where the state per line is what must stay on chip:

$$
\begin{aligned}
\text{lines} &= \frac{\text{protected bytes}}{\text{line bytes}},\\
\text{SRAM bytes} &= \text{lines} \times \text{state per line}.
\end{aligned}
$$

**Worked example.** A microcontroller with 256 KiB of SRAM must protect 1 MiB of external PSRAM in 32-byte lines, with 32-bit versions and 64-bit tags. The PSRAM holds $2^{20} / 32 = 32{,}768$ lines. Four designs:

- **A. Versions and tags on chip.** Each line needs $4 + 8 = 12$ bytes on chip, so the metadata takes 384 KiB, more than the whole SRAM.
- **B. Versions on chip, tags in PSRAM.** The versions take 128 KiB, half of the SRAM, and the tags take 256 KiB of PSRAM, a quarter of its capacity. Every line read also reads its tag.
- **C. Split counters on chip, tags in PSRAM.** As in [split counters](/counter-trees-and-sgx-mee#split-counters), a group of 64 lines shares a 64-bit major counter, and each line keeps a 7-bit minor counter: $64 + 64 \times 7 = 512$ bits, one 64-byte counter block per group, 1 byte per line. The SRAM cost falls to 32 KiB. A minor counter [overflows](/counter-trees-and-sgx-mee#overflow) after 128 writes to its line, and the engine must then increment the major counter and re-encrypt the group's 2 KiB.
- **D. A counter tree with only the root on chip.** The 512 counter blocks live in PSRAM under a tree of 64-byte nodes with 8 children each. The tree has nodes at two levels below the root, and the root node, 64 bytes, stays on chip. Without a node cache, every line read fetches its tag, its counter block and one node at each of the two levels: 4 extra reads.

```python title="budget.py"
# Metadata budget for protecting external RAM on a small SoC: on-chip SRAM, external bytes, extra reads.
KiB, PROT, LINE, SRAM = 1024, 1024 * 1024, 32, 32 * 1024   # protect 1 MiB in 32-byte lines
VER, TAG, MAJ, MIN, GROUP, ARITY, NODE = 32, 64, 64, 7, 64, 8, 64   # bits; lines per group; node bytes
lines = PROT // LINE
blocks = lines // GROUP                          # one counter block per group of lines
cblock = (MAJ + GROUP * MIN) // 8                # bytes in a counter block
nodes, n = [], blocks
while n > ARITY:                                 # tree nodes above the counter blocks, 8 children each
    n = -(-n // ARITY)
    nodes.append(n)
tags = lines * TAG // 8
designs = [                                      # name, on-chip bytes, external bytes, extra reads per line read
    ("A versions+tags on chip", lines * (VER + TAG) // 8, 0, 0),
    ("B versions on chip", lines * VER // 8, tags, 1),
    ("C split counters on chip", blocks * cblock, tags, 1),
    ("D counter tree, root on chip", NODE, tags + blocks * cblock + sum(nodes) * NODE, 2 + len(nodes))]
print(f"{lines} lines, {blocks} counter blocks of {cblock} B, tree nodes per level: {nodes}, root on chip")
for name, on, ext, reads in designs:
    print(f"{name:29}SRAM {on / KiB:6.2f} KiB  external {ext / KiB:5.1f} KiB  extra reads {reads}"
          f"  32 KiB SRAM covers {SRAM / on * PROT / KiB if on > NODE else float('inf'):6.1f} KiB")
```

```text id="budget-out"
32768 lines, 512 counter blocks of 64 B, tree nodes per level: [64, 8], root on chip
A versions+tags on chip      SRAM 384.00 KiB  external   0.0 KiB  extra reads 0  32 KiB SRAM covers   85.3 KiB
B versions on chip           SRAM 128.00 KiB  external 256.0 KiB  extra reads 1  32 KiB SRAM covers  256.0 KiB
C split counters on chip     SRAM  32.00 KiB  external 256.0 KiB  extra reads 1  32 KiB SRAM covers 1024.0 KiB
D counter tree, root on chip SRAM   0.06 KiB  external 292.5 KiB  extra reads 4  32 KiB SRAM covers    inf KiB
```

![Four horizontal bars on a common scale of KiB of on-chip SRAM needed to protect 1 MiB of external RAM in 32-byte lines. A, versions and tags on chip: 384 KiB, running past a dashed line at 256 KiB marking the whole SRAM of the example microcontroller. B, versions on chip: 128 KiB. C, split counters on chip: 32 KiB. D, counter tree with the root on chip: a sliver of 64 bytes. Under each label, the extra external reads per line read: 0, 1, 1 and 4.](figures/budget.svg)

*Figure 5. On-chip SRAM needed to protect 1 MiB of external RAM. Each step down the list trades SRAM for external reads.*

The last column reads the budget the other way round: 32 KiB of SRAM protects about 85 KiB with design A, 256 KiB with design B and 1 MiB with design C. Beyond that only a tree scales, and on a core without a cache its 4 extra reads per access cost more than the cipher.

Three knobs move the numbers.

- **Line size.** Doubling the line to 64 bytes halves the number of lines and so halves every metadata figure, but each miss then fetches 64 bytes, and a small write must read, decrypt and re-encrypt a larger line.
- **Tag length.** A 32-bit tag halves the tag storage to 128 KiB. NIST's Ascon standard allows truncated tags down to 32 bits, and below 64 bits only after a careful risk analysis, with the number of tolerated decryption failures under one key limited to one. A memory engine that resets the chip on the first failed check meets that limit naturally ([tag truncation](/hashes-macs-and-lightweight-aead#tag-truncation) explains the forgery odds).
- **What needs freshness.** Data that is only read after boot, such as lookup tables or code, needs no per-line version; one version per image, protected by an [anti-rollback counter](/secure-boot-and-chains-of-trust#anti-rollback) in fuses, suffices. Per-line tags for execute-in-place code cost 8 bytes per 32-byte line, 25 percent more flash, stored with the image and no on-chip state at all.

The same arithmetic explains why application processors can afford trees: their metadata caches are small next to the gigabytes they protect, and a cache in front of the engine removes most of the extra reads, as the [SGX engine](/counter-trees-and-sgx-mee#walk-cost) shows.

<Quiz id="q6" />

## Choosing the cipher: AES, PRINCE or Ascon {#cipher-choice}

The cipher is chosen by its latency relative to the memory, its area, its security claim, and whether it should also produce the tag. Three candidates cover the useful range.

**AES-128** has a 16-byte block and 10 rounds. A round-based core finishes a block in about 10 cycles and is small: in MemEnc, one AES-128 instance took 17.2 kGE in 65 nm. Making AES finish within one cycle means unrolling all ten rounds into one combinational circuit, which is very large.

**PRINCE**, by Borghoff and 12 co-authors at ASIACRYPT 2012, was designed for exactly that case: encryption within one clock cycle at low area. It has a 64-bit block and a 128-bit key, split into a 64-bit whitening key and a 64-bit key for a 12-round core. Its rounds mirror each other around a middle layer, so decryption is encryption with the two whitening keys swapped and the core key XORed with a fixed constant $\alpha$, and one circuit does both. In the paper's own synthesis comparison (45 nm library, same timing constraint), the unrolled PRINCE took 8,260 GE and the unrolled AES-128 took 135,051 GE, about 16 times more. The designers claim that an attacker with $2^n$ known plaintext-ciphertext pairs needs about $2^{127-n}$ operations, and make no claim against related-key attacks. A 64-bit block is small for bulk data, but in counter mode its counter block of 64 bits easily holds a word address and a version for a small memory.

**Ascon-AEAD128**, the NIST lightweight standard, keeps a 320-bit state and applies a 12-round permutation at the start, an 8-round permutation after every full 128-bit data block and a 12-round permutation at the end that produces the 128-bit tag. Groß, Wenger, Dobraunig and Ehrenhöfer reported a round-based Ascon of only 7 kGE (DSD 2015). Its advantage for memory is that one permutation gives both the encryption and the tag. Its cost is latency: a fresh nonce for every line means 12 rounds before the first keystream byte, the second block's keystream depends on the first ciphertext block, and the tag needs 8 + 12 more rounds after the last block. The latency program's flash rows show that this hides behind slow flash for the plaintext, which is ready at 84 cycles, while the checked line waits until 116 cycles, mostly for the tag to arrive.

![Bar chart of chip area in GE, the gate count normalised to a two-input NAND gate, for fully unrolled one-cycle implementations, all synthesised with the same 45 nm library and the same timing constraint: PRINCE 8,260 GE, PRESENT-80 63,942 GE, LED-128 109,811 GE, AES-128 135,051 GE. The PRINCE bar is a small fraction of the AES bar.](figures/cipher-compare.svg)

*Figure 6. Area of unrolled one-cycle ciphers under one library and one timing constraint, as reported in the PRINCE paper.*

| Cipher | Block | Rounds | Reported area | Plaintext ready after a 1-cycle SRAM read | Tag |
|---|---|---|---|---|---|
| AES-128, round-based | 128 bits | 10 | 17.2 kGE (65 nm, MemEnc) | 10 cycles | no |
| AES-128, unrolled | 128 bits | 10 | 135,051 GE (45 nm) | 1 cycle at a low clock | no |
| PRINCE, unrolled | 64 bits | 12 | 8,260 GE (45 nm) | 1 cycle | no |
| Ascon-AEAD128, round-based | 128-bit rate | 12 + 8 per block + 12 | 7 kGE | 12 cycles | yes |

Areas come from different papers, libraries and constraints, so only the two 45 nm rows compare directly. The rule that follows depends on the memory more than on the cipher. Behind slow external flash or PSRAM, any counter-mode cipher hides, so choose by area, standardisation and whether you want the tag from the same block: round-based AES or Ascon. In front of on-chip SRAM that answers in one cycle, only an unrolled low-latency cipher avoids multiplying every load's latency, and that is where PRINCE is used.

Side channels set the last constraint. An unmasked engine that encrypts every memory access under one key gives a power analyst millions of traces, and [masking](/masking-in-hardware) multiplies the area. Groß and co-authors showed that Ascon is easy to protect with threshold implementations, and the [accelerator chapter](/crypto-instructions-and-accelerators#accelerators) shows what masking costs an AES engine in cycles. Application-class processors make the other choice: they afford pipelined AES-XTS in the [memory controller](/memory-encryption-engines-confidentiality#placement), with no metadata at all.

<Quiz id="q7" />

## Scrambling on-chip SRAM {#scrambling}

OpenTitan, the open-source silicon root of trust built around the Ibex RISC-V core, shows a PRINCE engine in front of on-chip SRAM. Its SRAM controller encrypts every word with a reduced-round PRINCE in counter mode. The 64-bit counter block is a nonce joined to the word address, and the 64-bit keystream is cut to the width of the stored word. A second, PRESENT-like substitution-permutation network scrambles the address itself, so the physical row that holds a word is not the one its logical address suggests. The [OpenTitan case study](/case-study-opentitan) places the controller in the chip.

The documentation is explicit that reduced-round PRINCE is not secure and serves as scrambling only: it makes the contents of the array unintelligible to someone who images or probes it, and after software requests a new key and nonce, all old contents become garbage, which doubles as a cheap wipe. Three details show how the ideas of this chapter appear in a real design.

- **Single-cycle timing.** PRINCE has a register halfway through, so the keystream appears in the second cycle of a request, which lines up with the SRAM's one-cycle read latency. Reads cost nothing extra, as the latency model's SRAM row predicts for an unrolled cipher.
- **Integrity bits change the write path.** Each 32-bit word is stored with 7 integrity bits from the chip's end-to-end bus integrity scheme, and the scrambler processes all 39 bits together. A write of one byte must therefore read the word, merge the byte, recompute the integrity bits and write it back, so sub-word writes have a third of the throughput of full-word writes.
- **Zero initialisation would leak the keystream.** In counter mode, a word of zeros encrypts to the keystream itself, $0 \oplus \text{pad} = \text{pad}$. The controller therefore initialises memory from an LFSR with pseudorandom data, and the documentation warns that a memory initialised to zero must not hold confidential data and needs a scrambling key of its own.

<Quiz id="q8" />

## A last exercise: a sensor node {#last-exercise}

A RISC-V microcontroller has 128 KiB of SRAM. Its firmware, 2 MiB, runs in place from external quad-SPI flash, and it keeps sensor logs and session keys in 512 KiB of external PSRAM. The requirements are: the firmware must stay confidential, any change or rollback of PSRAM contents must be detected, and the protection may use at most 16 KiB of SRAM. Choose modes and a metadata layout, and compute the costs.

> [!SOLUTION] Show solution
>
> 1. **Flash.** Use XTS with a device-unique key in fuses, so that a ciphertext bit flip cannot make a precise change to code, and no per-update state can be forgotten. Add secure boot. If interposers are in scope, either copy the security-critical code into SRAM and verify it before running it, or add 8-byte tags per 32-byte line, which cost
>
>    $$
>    \frac{2\ \text{MiB}}{32} \times 8 = 512\ \text{KiB}
>    $$
>
>    of extra flash and no SRAM.
> 2. **PSRAM lines.** In 32-byte lines the PSRAM holds $512\ \text{KiB} / 32 = 16{,}384$ lines.
> 3. **Versions.** 32-bit versions on chip would take $16{,}384 \times 4$ bytes $= 64$ KiB, four times the budget. Split counters with a 64-bit major counter and 7-bit minors per group of 64 lines take 1 byte per line, $16$ KiB, exactly the budget. The versions are on chip, so pads can be computed as soon as a request starts, and replay is detected.
> 4. **Tags.** 64-bit tags in PSRAM take $16{,}384 \times 8$ bytes $= 128$ KiB, a quarter of the PSRAM, and one extra read per line.
> 5. **Cipher.** Both memories are slow, so a round-based cipher hides behind the bus. Ascon-AEAD128 with the nonce made from the line address and its version gives encryption and tag from one 7 kGE block; the check waits for the tag. Round-based AES-128 in counter mode plus a separate MAC also works, at more area.
> 6. **Overflow.** A minor counter overflows after 128 writes to one line; the engine then re-encrypts that group's 2 KiB. A log buffer that rewrites one line constantly will trigger this often, so place hot variables in internal SRAM.

The [lab](/lab-authenticated-memory-encryption) that follows builds these designs on a simulated memory and attacks each of them with spoofed, spliced and replayed lines.

## Sources {#sources}

- N. Gupta, A. Jati and A. Chattopadhyay, "MemEnc: A Lightweight, Low-Power, and Transparent Memory Encryption Engine for IoT", IEEE Internet of Things Journal 8(9), 2021.
- J. Borghoff et al., "PRINCE: A Low-Latency Block Cipher for Pervasive Computing Applications", ASIACRYPT 2012.
- H. Groß, E. Wenger, C. Dobraunig and C. Ehrenhöfer, "Suit up! Made-to-Measure Hardware Implementations of Ascon", Euromicro DSD 2015.
- NIST SP 800-232, "Ascon-Based Lightweight Cryptography Standards for Constrained Devices", 2025; NIST SP 800-38E (XTS-AES); FIPS 197 (AES).
- Espressif, ESP-IDF Programming Guide, "Flash Encryption" (ESP32 and ESP32-C3 editions).
- STMicroelectronics, application note AN5281, "How to use OTFDEC to encrypt/decrypt in trusted environment"; NXP, i.MX RT1010 data sheet.
- lowRISC, OpenTitan documentation: SRAM controller, SRAM scrambling primitive and PRINCE primitive.
