---
title: "Keys in Hardware: OTP Fuses, Key Ladders, Key Managers, Secure Elements and TPMs"
slug: "keys-in-hardware"
date: "2026-12-23"
updated: "2026-12-23"
description: "Where a device keeps the secret that everything else depends on: fuse memory and its read path, key ladders that derive every working key one-way from a root, key managers that advance through a one-way state machine, sideloading into crypto engines, secure elements and TPMs with their certification levels, and why erasing a memory is not the same as zeroising it."
tags: [hardware-security, keys, otp, efuse, key-derivation, key-manager, sideloading, secure-element, tpm, zeroisation, data-remanence]
series: "hardware-security"
series_order: 54
teaches: [hws-otp-and-efuses, hws-key-ladder, hws-key-sideloading, hws-secure-element, hws-key-zeroisation-and-remanence]
mentions: [hws-dice-cdi, hws-root-of-trust]
prerequisites: [measured-boot-and-remote-attestation]
merged_from: []
---

Every mechanism of the previous two chapters ends in a key: [verified boot](/secure-boot-and-chains-of-trust#one-stage) checks a signature against a public key that must be the right one, [attestation](/measured-boot-and-remote-attestation#quote) signs with a private key that must belong to this device alone, and storage encryption needs a key that survives a power cycle and is lost to whoever steals the chip. This chapter is about that key: where it is stored, how one root becomes the many keys firmware needs, how a key is used without software ever seeing it, what a secure element or a TPM adds, and how a key is destroyed when the device is tampered with.

A device key has to satisfy four demands at once: survive power loss, stay secret from software including compromised firmware, stay secret from a later boot stage even when an earlier stage was allowed to use it, and resist an attacker with the chip in hand, within the product's budget.

**Prerequisites:** [Secure boot and chains of trust](/secure-boot-and-chains-of-trust#root-and-chain) for the root of trust and the stage model, [Measured boot and remote attestation](/measured-boot-and-remote-attestation#dice) for DICE, and [Hashes, MACs and lightweight AEAD](/hashes-macs-and-lightweight-aead#hmac) for HMAC, this chapter's pseudorandom function.

## One-time programmable memory: fuses and antifuses {#otp}

The root secret of a chip is written once, during manufacturing or provisioning, and must never change. One-time programmable (OTP) memory is built for that. Two technologies dominate. An **eFuse** is a short link of silicided polysilicon or metal; a programming pulse drives enough current through it for electromigration to thin the link and raise its resistance by orders of magnitude, and a sense amplifier later compares the link with a reference to read a 0 or a 1 (Robson and colleagues at IBM described it at the Custom Integrated Circuits Conference in 2007). An **antifuse** works the other way: a high programming voltage breaks down a thin oxide layer, so an open circuit becomes a conducting one. Both are irreversible and need no battery.

![A 4 by 4 grid of fuse cells, some with broken links, receives a program pulse from the top. Reading goes right through sense amplifiers, an ECC decoder and a bank of shadow registers filled once at boot. From the registers a private path leads to the key manager and a second path leads to the software bus through a lock that closes once the partition digest is written.](figures/fuse-array.svg)

*Figure 1. A fuse array and its read path. The key manager reads the secret words over a private path; software reaches the array only through a lock.*

**The read path decides the security.** A fuse array is a memory, so the question is who can read it. A well-designed OTP controller splits the array into partitions, reads each once after reset into **shadow registers**, and serves every later read from them. Partitions that hold secrets are **buffered** in this way, and once locked they are not readable by software at all: a key partition's only consumer is then the key manager, over a dedicated wire. The lock is a **digest** that the controller keeps for each partition. While the digest is zero the partition can still be written, and read back so that provisioning firmware can verify what it wrote; once the digest has been written, the hardware refuses every further write, and for a secret partition every software read as well. The digest itself stays readable, so firmware can check that provisioning finished. [OpenTitan's OTP controller](/case-study-opentitan#life-cycle-otp-rom) follows this plan: its native word is 16 bits, its array has 1024 of them, its secret partitions are stored scrambled under a global netlist key with the block cipher PRESENT in its 128-bit-key, 31-round configuration, and they can only be written in 64-bit chunks. One partition cannot be locked by design: the life-cycle partition, which must still advance when a device is returned for analysis and which only the [life-cycle controller](/debug-ports-as-attack-surface#life-cycle) may touch.

**Error correction on fuses.** A fuse that was not blown hard enough can read back as unprogrammed, and a marginal link can drift over years, so fuse words carry error-correcting codes. The classic choice is SECDED, single error correction and double error detection, which costs $r + 1$ check bits for $n$ data bits, where $r$ is the smallest integer with $2^r \ge n + r + 1$: $r$ Hamming check bits that locate a single error and one overall parity bit that tells one error from two. For 16 data bits that is 6 check bits, and the program below protects such a word, flips one fuse and corrects it, then flips a second and reports an uncorrectable word. OpenTitan's buffered partitions protect each 64-bit block with 8 check bits in the same way, so a 256-bit key occupies 4 blocks of 72 bits.

```python title="secded.py"
# SECDED on fuse words: 16 data bits, 5 Hamming check bits and one overall parity bit make a 22-bit codeword.
CHECK = [1, 2, 4, 8, 16]                            # 1-based positions of the Hamming check bits

def encode(data16):
    word, i = {}, 0
    for pos in range(1, 22):                        # data bits fill the positions that are not powers of two
        if pos not in CHECK:
            word[pos], i = (data16 >> i) & 1, i + 1
    for p in CHECK:                                 # check bit p covers every position whose index has bit p set
        word[p] = sum(word[q] for q in word if q != p and q & p) & 1
    word[22] = sum(word.values()) & 1               # overall parity over the 21 bits
    return word

def decode(word):
    syndrome = sum(p for p in CHECK if sum(word[q] for q in word if q != 22 and q & p) & 1)
    overall = sum(word.values()) & 1
    if syndrome == 0 and overall == 0:
        return "clean"
    if overall == 1:                                # odd parity: one flipped bit, and the syndrome is its position
        return f"corrected bit {syndrome}" if syndrome else "corrected the parity bit"
    return "double error detected, uncorrectable"   # even parity but a non-zero syndrome: two flips

w = encode(0xBEEF)
print("codeword bits:", len(w), "| data 0xBEEF ->", decode(w))
w[7] ^= 1;  print("one fuse flipped  ->", decode(w))
w[13] ^= 1; print("two fuses flipped ->", decode(w))
```

```text id="secded-out"
codeword bits: 22 | data 0xBEEF -> clean
one fuse flipped  -> corrected bit 7
two fuses flipped -> double error detected, uncorrectable
```

Check bit $p$ covers every position whose binary index contains $p$, so when position 7 flips, the checks at 1, 2 and 4 fail and their sum names the culprit. The overall parity bit, odd for one flip and even for two, lets the decoder refuse a silently wrong key.

**What an attacker with a microscope can do.** OTP is physically readable: once the chip is delayered, a blown eFuse link looks different from an intact one under a scanning electron microscope, so production designs store a key as something other than bare fuse bits. Scrambling with a netlist constant, as above, turns the fuse pattern into a ciphertext whose key is spread through the logic of the whole chip; storing the key as two shares combined only inside the key manager denies the attacker a direct image of the value; antifuses help because an oxide breakdown spot is harder to image than a migrated link. A well-funded laboratory can still succeed; these measures raise its cost from a microscope session to a research project.

<Quiz id="q1" />

<Quiz id="q2" />

## Key ladders: deriving every key from one root {#key-ladder}

Firmware needs many keys: one to encrypt the file system, one to sign attestation reports, one per application, and new ones whenever the owner changes. Fuses cannot hold them all, and if one key served every purpose, a single leak would expose everything. The solution is a **key ladder**: a single root in the fuses, and every other key derived from it through a one-way function, so that the root never leaves the hardware and no derived key tells anything about its parent or its siblings.

The one-way function is a **key derivation function** (KDF). NIST's recommendation on derivation from pseudorandom functions, revised in 2022 and updated in 2024, defines the standard one. In **counter mode**, with a PRF such as HMAC-SHA256 that produces $h = 256$ bits per call, a derived key of $L$ bits is

$$
\begin{aligned}
n &= \lceil L / h \rceil,\\
K(i) &= \mathrm{PRF}(K_{\mathrm{in}},\ X_i),\\
X_i &= [i]_2 \,\|\, \text{Label} \,\|\, \text{0x00}\\
&\quad \,\|\, \text{Context} \,\|\, [L]_2,\\
K_{\mathrm{out}} &= \text{leftmost } L \text{ bits of}\\
&\quad K(1) \,\|\, \dots \,\|\, K(n).
\end{aligned}
$$

The counter $[i]_2$ is written with $r$ bits, $1 \le r \le 32$, and the number of blocks may not exceed $2^r - 1$, so that no two calls see the same input. The **Label** says what the key is for ("storage", "attest"), the **Context** binds it to data such as a firmware digest or a device identifier, and the zero byte separates the two so that shifting bytes between them cannot produce the same input. The length $[L]_2$ is part of the input too, which is why asking for 512 bits does not simply return the 256-bit key followed by more bytes.

Three properties follow from HMAC being a good PRF. Different labels or contexts give independent keys. A derived key gives no way back to its parent short of an exhaustive search for an HMAC key, out of reach at 256 bits. And the same inputs always give the same key, so no key needs storing: each is recomputed at every boot from the root and the measurements of the firmware allowed to use it.

![A vertical chain: the root key in the fuses enters a KDF box with the label creator and the ROM digest, which outputs the creator key; the creator key enters a KDF with the label owner and the firmware digest, which outputs the owner key; the owner key feeds two KDFs with the labels storage and attest. A crossed-out upward arrow says that no step can be run backwards.](figures/key-ladder.svg)

*Figure 2. A three-level key ladder. Each step binds the next key to a measurement of the firmware stage that will use it.*

The program builds the ladder of Figure 2 with a stand-in root, the 32 bytes 0x00 to 0x1F; a real root is a random value that no one outside the fuse array ever sees.

```python title="kdf.py"
# A key ladder with the counter-mode KDF of NIST SP 800-108:
# K(i) = HMAC(K_in, [i] || Label || 0x00 || Context || [L]).
import hashlib, hmac
def kdf(key, label, context, L=256):
    n = -(-L // 256)                               # n = ceil(L / h) calls; HMAC-SHA256 gives h = 256 bits per call
    out = b""
    for i in range(1, n + 1):
        data = i.to_bytes(4, "big") + label + b"\x00" + context + L.to_bytes(4, "big")
        out += hmac.new(key, data, hashlib.sha256).digest()
    return out[:L // 8]

root = bytes(range(32))                            # the fuse root key, 32 bytes (a stand-in for a real secret)
rom_digest = hashlib.sha256(b"ROM_EXT image v1").digest()
owner_digest = hashlib.sha256(b"owner firmware v7").digest()
creator = kdf(root, b"creator", rom_digest)        # bound to the measured first-stage firmware
owner = kdf(creator, b"owner", owner_digest)       # bound to the owner's firmware
storage = kdf(owner, b"storage", b"")              # per-purpose keys from the owner key
attest = kdf(owner, b"attest", b"")
for name, k in [("root", root), ("creator", creator), ("owner", owner),
                ("storage", storage), ("attest", attest)]:
    print(f"{name:8s} {k[:8].hex()}...")
creator2 = kdf(root, b"creator", hashlib.sha256(b"ROM_EXT image v2").digest())
owner2 = kdf(creator2, b"owner", owner_digest)
print("owner key from a different ROM_EXT:", owner2[:8].hex(), "...")
print("same label with L = 512:", kdf(owner, b"storage", b"", 512)[:8].hex() + "... (L is part of the input)")
```

```text id="kdf-out"
root     0001020304050607...
creator  97f9e6a2140b7de7...
owner    371fb44881e7cfe1...
storage  de07fb69fe09a163...
attest   28f1ebd031f9c366...
owner key from a different ROM_EXT: cd5ca33423a4b043 ...
same label with L = 512: 7a1e7abf6c704257... (L is part of the input)
```

The sixth line is the point of binding keys to measurements. When the first-stage firmware changes, the creator key changes, and with it every key below it, so a firmware image that was never meant to run cannot decrypt what the intended image stored. This is the DICE derivation of the [attestation chapter](/measured-boot-and-remote-attestation#dice), where the identity secret is the KDF of the unique device secret and the digest of the next layer, applied here to every key the device will ever use.

**Problem.** A device needs a 1024-bit key from the ladder, and its KDF uses HMAC-SHA256 with an 8-bit counter. How many HMAC calls does the derivation make, and what is the longest key that this counter width allows?

> [!SOLUTION] Show solution
>
> 1. One HMAC-SHA256 call yields $h = 256$ bits, so the number of calls is
>
>    $$
>    n = \lceil 1024 / 256 \rceil = 4 .
>    $$
>
> 2. An $r = 8$ bit counter allows at most $2^8 - 1 = 255$ blocks, so the longest key is
>
>    $$
>    255 \times 256 = 65280 \text{ bits},
>    $$
>
>    which is 8160 bytes. A 1024-bit key is far inside the limit; a KDF that produced keystream for bulk encryption would need a wider counter.

<Quiz id="q3" />

<Quiz id="q4" />

## Key managers: a one-way state machine {#key-manager}

The **key manager** is the hardware block that holds the current rung of the ladder in a register that software cannot read, performs the derivation steps, and refuses every operation that would expose a key or recover an earlier one. Its central idea is a **one-way state machine**: the manager loads the root from the fuses and then advances through a fixed sequence of states, replacing its internal key at each advance with the KDF of the old key and the measurement of the firmware stage about to run. Once the boot ROM has advanced the manager past the creator state, the creator key is gone from the chip until the next reset, and the owner's firmware, however badly compromised, cannot ask for it.

![Six states in a row: Reset, Init, CreatorRootKey, OwnerIntermediateKey, OwnerKey and Disabled, joined by forward arrows labelled advance. A dashed arrow leads to a box named Invalid, reached on a fault or life-cycle change. A red crossed-out arrow from OwnerKey back to CreatorRootKey is labelled refused.](figures/keymgr-states.svg)

*Figure 3. The key manager's states. Each advance mixes a measurement into the key; the only exits from the chain are Disabled and Invalid.*

Figure 3 follows the documentation of [OpenTitan's key manager](/case-study-opentitan#key-manager), the clearest public example. The working state runs Reset, Init, CreatorRootKey, OwnerIntermediateKey, OwnerKey (the documentation writes Initialized and OwnerRootKey) and Disabled, with Invalid as a terminal state entered on a fault or a life-cycle change. The derivation function is KMAC, the Keccak-based MAC, with a 256-bit output, and the internal key is kept as two shares of 256 bits each so that no single register holds it. The advance into CreatorRootKey keys KMAC with the OTP root and mixes in a hardware revision secret, a Keccak-based digest of the boot ROM (cSHAKE256, computed by the ROM controller), the life-cycle state, the device identifier and a software binding value that the ROM sets to describe the next stage; the later advances add a creator seed and an owner seed from flash and the binding values for the owner's code. Every transition is irreversible for the rest of the power cycle. The Disabled state replaces the internal key with random values, so that a later request produces noise rather than a key.

Each key-bearing state offers two kinds of output. A **versioned key** is a KDF of the state key, a label chosen by software and a version number; the request is refused unless the version is at most the maximum version that the boot stage programmed earlier, which lets firmware retire old keys while a downgraded firmware whose maximum is too low cannot derive the new ones. An **identity** output is a seed for an asymmetric key pair, which is how the [DICE keys of the previous chapter](/measured-boot-and-remote-attestation#dice) come to exist. The output can go to software or be sideloaded, as the next section covers. The program below models the same machine with HMAC in place of KMAC; the class is shown and the full run follows.

```python id="keymgr-core"
class KeyManager:
    def __init__(self, root_key, max_version):
        self.state, self.key, self.max_version = 0, root_key, max_version

    def advance(self, measurement):                 # mixes the next stage's measurement into the key
        if STATES[self.state] == "Disabled":
            return "refused: Disabled is terminal"
        self.state += 1
        if STATES[self.state] == "Init":            # Reset -> Init only loads the root key from the fuses
            return "-> Init  root key loaded"
        self.key = kdf(self.key, STATES[self.state].encode(), measurement)
        return f"-> {STATES[self.state]}  key {self.key[:4].hex()}..."

    def generate(self, label, version):             # a versioned output key; the state key never leaves
        if version > self.max_version:
            return f"refused: version {version} > max {self.max_version}"
        if STATES[self.state] not in ("CreatorRootKey", "OwnerIntermediateKey", "OwnerKey"):
            return f"refused: no output in state {STATES[self.state]}"
        return f"{label.decode()} v{version}: {kdf(self.key, label, version.to_bytes(4, 'big'))[:4].hex()}..."

    def goto(self, name):                           # what an attacker would like: re-enter an earlier state
        return "refused: no backward transition exists"
```

```text id="keymgr-out"
-> Init  root key loaded
-> CreatorRootKey  key b3716948...
storage v2: 16ec04a6...
refused: version 7 > max 3
-> OwnerIntermediateKey  key 0b3b3bfd...
storage v2: 2205da9d...
refused: no backward transition exists
-> OwnerKey  key 43047410...
-> Disabled  key 63eed142...
refused: no output in state Disabled
refused: Disabled is terminal
```

<details><summary>Full program</summary>

```python title="keymgr.py"
# A key-manager state machine: one-way advances, versioned outputs, no way back to an earlier state.
import hashlib, hmac

def kdf(key, label, context):                       # the ladder step: HMAC-SHA256, counter mode, one block
    data = (1).to_bytes(4, "big") + label + b"\x00" + context + (256).to_bytes(4, "big")
    return hmac.new(key, data, hashlib.sha256).digest()

STATES = ["Reset", "Init", "CreatorRootKey", "OwnerIntermediateKey", "OwnerKey", "Disabled"]

class KeyManager:
    def __init__(self, root_key, max_version):
        self.state, self.key, self.max_version = 0, root_key, max_version

    def advance(self, measurement):                 # mixes the next stage's measurement into the key
        if STATES[self.state] == "Disabled":
            return "refused: Disabled is terminal"
        self.state += 1
        if STATES[self.state] == "Init":            # Reset -> Init only loads the root key from the fuses
            return "-> Init  root key loaded"
        self.key = kdf(self.key, STATES[self.state].encode(), measurement)
        return f"-> {STATES[self.state]}  key {self.key[:4].hex()}..."

    def generate(self, label, version):             # a versioned output key; the state key never leaves
        if version > self.max_version:
            return f"refused: version {version} > max {self.max_version}"
        if STATES[self.state] not in ("CreatorRootKey", "OwnerIntermediateKey", "OwnerKey"):
            return f"refused: no output in state {STATES[self.state]}"
        return f"{label.decode()} v{version}: {kdf(self.key, label, version.to_bytes(4, 'big'))[:4].hex()}..."

    def goto(self, name):                           # what an attacker would like: re-enter an earlier state
        return "refused: no backward transition exists"

km = KeyManager(bytes(range(32)), max_version=3)
print(km.advance(b""))                              # Reset -> Init: load the root key
print(km.advance(hashlib.sha256(b"ROM_EXT image v1").digest()))
print(km.generate(b"storage", 2))
print(km.generate(b"storage", 7))
print(km.advance(hashlib.sha256(b"owner firmware v7").digest()))
print(km.generate(b"storage", 2))                   # same label and version, a different state: a different key
print(km.goto("CreatorRootKey"))
print(km.advance(hashlib.sha256(b"owner kernel").digest()))
print(km.advance(b""))                              # OwnerKey -> Disabled
print(km.generate(b"storage", 2))
print(km.advance(b""))
```

</details>

The third and sixth lines of the output show the same request, label storage at version 2, answered with different keys in different states: the owner's firmware gets a storage key of its own, unrelated to anything the creator stage derived. The refusals are the other half of the design: a version above the maximum, an output request in Disabled, and any attempt to go back are rejected by the hardware, so a firmware bug cannot talk the manager into revealing an earlier stage's key.

> [!DEEPER] Going deeper: what a key manager does not protect
>
> The manager protects keys from software. It does not protect them from everything. The state key sits in flip-flops, so power analysis of the KMAC operation or a fault injected during an advance can target it like any other register, and the chapters on [power analysis](/correlation-power-analysis) and fault injection describe what that costs the attacker. The measurements it mixes in are only as good as the code that supplies them: a boot ROM that measures the wrong bytes, or a software binding register that a later stage can still write, lets a modified image derive the keys of the original. And the maximum-version register is itself a secret-free value that the attacker will try to glitch, which is why production designs store such registers redundantly and compare the copies on every use.

## Sideloading keys into crypto engines {#sideload}

A derived key still has to be used, and when firmware copies it into an [AES engine's key register](/crypto-instructions-and-accelerators#accelerators) through memory-mapped writes, the key passes through CPU registers and probably RAM, where a compromised task, a debugger or a DMA engine can read it. **Sideloading** removes that step. The key manager writes the key over a private hardware path straight into the engine's key register, and the engine exposes one control bit, use the sideloaded key. Firmware chooses which key to derive, feeds plaintext in and takes ciphertext out, and never holds the key.

![Three boxes. The CPU on the left talks to the AES engine on the right over the register bus, which reaches only the engine's control and data registers. The key manager at the bottom left sends the key over a private wire straight into the engine's key register. A red cross marks the missing path from the CPU to the key register.](figures/sideload.svg)

*Figure 4. Sideloading. The key reaches the AES engine over a wire that has no address on the bus; software selects it with one bit.*

In OpenTitan the hardware-output variant of the versioned-key operation loads the key into sideload registers of the AES, KMAC and OTBN engines without storing it in any software-visible register; the software-output variant returns the shares to firmware, and identity outputs are always visible because software and the big-number engine compute the asymmetric key pair from the seed. A sideloaded key stays in the engine until software asks the key manager to clear it, so firmware can encrypt a whole file system under a key it has never seen.

Sideloading stops a precise set of attacks. A memory-disclosure bug in firmware, a rogue DMA transfer, or a debugger halted on the CPU cannot read a key that was never in a CPU-addressable place. What remains is the engine itself: a key register is a target for power analysis during the first AES round and for a fault that skips a round, and those attacks work however the key arrived. Nor does sideloading stop firmware from using the key for the wrong purpose, since the engine encrypts whatever plaintext it is given; purpose is bound by the label and version in the derivation.

<Quiz id="q5" />

## Secure elements, smart cards and TPMs {#secure-element}

So far the key manager and the engines sat inside the application processor; the alternative is a separate chip built for the purpose. GlobalPlatform, the industry body that standardises these chips, defines a **secure element** as a tamper-resistant platform, typically a single-chip secure microcontroller, capable of securely hosting applications and their confidential and cryptographic data in accordance with the rules set by trusted authorities. They come as smart cards, SIMs, embedded chips next to the application processor, smart microSD cards, and increasingly as blocks inside a larger chip.

![A chip outline with a hatched border for the active shield. Inside are blocks for a CPU, a ROM, encrypted non-volatile memory, RAM, a crypto block for AES, RSA and ECC, a true random number generator, and a row of sensors for voltage, clock, temperature and light. One narrow interface leaves the chip at the bottom.](figures/secure-element.svg)

*Figure 5. Inside a secure element. The whole chip is the trust boundary, and it is built to notice when someone tries to cross it.*

**What is inside.** A secure element is a small computer: a CPU, a ROM holding the operating system, non-volatile memory for keys and applications, RAM, hardware for AES, RSA and elliptic curves, and a true random number generator. What makes it a secure element is everything around those blocks. The memories are encrypted and scrambled so that a probe on a bus or a cell sees ciphertext. Sensors watch the supply voltage, the clock, the temperature and the light on the die, and treat a sudden change in any of them as an attack. An **active shield**, a mesh of wires in the top metal layer that the chip drives and checks continuously, breaks when the attacker mills through it. The only interface is one narrow port, a contact pad or an SPI or I2C link, that carries commands rather than raw memory accesses. The CPU is slow and the memory small by design: the smaller the chip, the less there is to protect and to evaluate.

**A TPM is a secure element with a fixed job.** A Trusted Platform Module is a secure element, or an equivalent firmware implementation, running the Trusted Computing Group's command set, which became an international standard in 2015. Its state is organised around **primary seeds**: large random values generated inside the TPM from which every key is derived. The endorsement primary seed produces the [endorsement keys](/measured-boot-and-remote-attestation#quote) that identify this TPM, each vouched for by a manufacturer-signed statement; the platform primary seed produces the hierarchy that platform firmware uses; the storage primary seed produces the owner's storage hierarchy and is replaced when the device changes owner, which invalidates every key under it. A primary key is the KDF of a seed and a template, so it never needs to be stored: the same template regenerates the same key. Keys below a primary key are kept outside the TPM, encrypted and integrity-protected under their parent, so a chip with a few kilobytes of non-volatile memory can serve an unlimited number of keys; it is a key ladder in a different vocabulary. The specification requires a primary seed to hold at least twice the bits of the strongest algorithm's security strength, so a TPM whose strongest algorithm is RSA-2048, at 112 bits of strength, needs a seed of at least 224 bits. TPMs ship as discrete chips evaluated for tamper resistance, as integrated blocks inside a larger chip without it, and as firmware in the processor's trusted execution environment, which relies on that environment rather than on any physical defence.

**Evaluation: what the levels mean.** Two schemes dominate. The Common Criteria evaluate a product against a security target and award one of seven **evaluation assurance levels**: EAL1, functionally tested; EAL2, structurally tested; EAL3, methodically tested and checked; EAL4, methodically designed, tested and reviewed; EAL5, semi-formally designed and tested; EAL6, semi-formally verified design and tested; and EAL7, formally verified design and tested. The level says how much evidence the developer supplied and how deeply the evaluator looked; the component that matters most for hardware is the vulnerability analysis, AVA_VAN, which runs from level 1 at EAL1 to level 5 at EAL6 and EAL7, where the assumed attacker is a well-funded laboratory. A plus sign marks an **augmented** level, an EAL with a higher component substituted in, and secure-element chips are typically evaluated at EAL5 augmented with AVA_VAN.5, so that the assumed attack potential is high even where the development evidence belongs to a lower level, or at EAL6, which already includes it.

FIPS 140-3 validates a cryptographic module rather than a product. It was approved on March 22, 2019, took effect on September 22, 2019, and superseded FIPS 140-2; it adopts ISO/IEC 19790:2012 and tests against ISO/IEC 24759:2017. The validation programme stopped accepting FIPS 140-2 submissions in 2022 and moved the remaining FIPS 140-2 validations to its historical list in September 2026. The standard defines four security levels across eleven requirement areas. Level 1 requires production-grade components and an approved algorithm. Level 2 adds tamper evidence, such as seals that show the module has been opened, and role-based authentication. Level 3 adds tamper detection and response: opening a cover or door must zeroise the unprotected secrets, authentication becomes identity-based, and the module must protect or test against environmental excursions. Level 4 requires a tamper detection envelope around the module and environmental failure protection. Discrete TPMs are usually validated at overall Level 2 with the physical-security area at Level 3, secure elements at overall Level 3 with physical security at Level 4, both relying on Common Criteria for hardware assurance; hardware security modules reach Level 3 and, rarely, Level 4; a firmware TPM is a software module in a protected environment.

> [!DEEPER] Going deeper: an evaluation is a statement about a configuration
>
> An evaluation result applies to the exact hardware, firmware version and configuration that was evaluated, under the threat model written in the security target. A chip evaluated at EAL6 with AVA_VAN.5 as a smart-card controller was tested against physical and side-channel attacks on that controller; an application loaded on top of it has its own evaluation or none. The same holds for FIPS 140-3: a Level 3 module can be used insecurely by the system around it, and a change to the firmware moves the product off its validation until it is re-evaluated. When an interviewer asks what such a result proves, the answer is: that evaluators with a stated budget failed to break a stated configuration against stated attacks.

<Quiz id="q6" />

## Zeroisation and remanence {#zeroisation}

The last demand is that a key can be destroyed. A tamper-responding module must **zeroise** its secrets when its sensors fire, a device returned for repair must leave no key behind, and a key manager must be able to clear a sideloaded key. Zeroisation sounds like writing zeros; the difficulty is that memories remember: a cleared cell's physical state depends on what it held before, an effect called **data remanence** that each memory technology has in its own form.

**SRAM.** A key held in static RAM disappears when the power is removed, which is why tamper-responding modules keep their keys in battery-backed SRAM and cut the power on a tamper event. But it disappears slowly: the cell holds its state while its stored charge stays above a threshold, and the leakage that drains it slows as the chip cools. In 2002 Skorobogatov measured this on eight SRAM chips. At 24 °C with the supply pin shorted to ground, the retention times ranged from 12 ms to 3519 ms, and with the pin floating from 37 ms to 13100 ms, so shorting the supply on tamper clears the memory several times faster than disconnecting it. The temperature at which 80% of the data survived for one minute varied from about -50 °C to room temperature between chips, which overturned the then-common rule that a memory freezes below -20 °C. His report also quantifies why partial retention is dangerous: an attacker who recovers 115 of a 128-bit key's bits searches

$$
\binom{128}{13} \approx 2.1 \times 10^{17} \approx 2^{58}
$$

candidates, a search his report prices at about six hours for 10,000 computers each testing a billion keys per second; with 103 bits known the search grows to about $2^{88}$ and becomes hopeless even with a hundred times that capability. A memory therefore has to lose a fifth or more of its cells before a key in it is safe, a time the module designer must measure on the actual chips, cold.

**Flash and EEPROM.** Non-volatile memories store a bit as charge on an insulated floating electrode, and the charge shifts the threshold voltage of the cell transistor; reading compares that threshold with a reference. Erasing drains the charge, and firmware treats an erased page as gone. In 2005, at the CHES workshop, Skorobogatov showed that an erased cell still carries a trace of what it held. A cell that was programmed and then erased keeps a slightly higher threshold than a cell that was never programmed, because trapped charge and incomplete tunnelling leave a residue that depends on the cell's history. A normal read, whose reference sits well above every erased threshold, returns all ones; a read whose reference has been lowered into the gap between the two populations returns the old data. He obtained such reads on the PIC16F84A with a brief power glitch during a read, combined with an erase stopped precisely before tunnelling began, and by pointing a laser at the column selector and the input of the sense amplifier of the opened package, comparing each cell with itself after one more erase. The virgin-cell effect faded after about ten program-and-erase cycles, but in the flash of one microcontroller the residue was still measurable after one hundred erase cycles.

The paper's timings show why the order of an erase matters. On this microcontroller one chip-erase command clears both the program memory and the security fuse that protects it against read-out: the memory began to erase 65 µs after the command and was clear by 75 µs, while the fuse needed at least 125 µs. An attacker who cuts the erase short at about 150 µs therefore finds the fuse cleared and the read protection gone, and the data, although it reads as erased, was still recovered by the laser method; the standard erase cycle lasts 10 ms. One finding points at the fix: when every cell was programmed before the erase, programmed and never-programmed cells could no longer be told apart.

The program below is a toy model with numbers chosen for clarity rather than measured on any device. Sixty-four cells hold a random secret; after an erase, cells that held a 1 have a threshold 0.06 V above the others, with 0.012 V of noise on every cell.

```python id="remanence-core"
# A toy model of flash data remanence: threshold voltages after erase keep a trace of the old data. Simulated.
import random
rng = random.Random(2026)                           # fixed seed: the same cells every run
N, V_ERASED, RESIDUAL, SIGMA, V_REF = 64, 0.40, 0.06, 0.012, 0.60

def erase(bits, programmed_before):                 # each cell's threshold after erase, in volts
    return [V_ERASED + (RESIDUAL if p else 0.0) + rng.gauss(0, SIGMA) for p in programmed_before]

def read(vth, v_ref):                               # a cell reads 1 (erased) when its threshold is below the reference
    return [1 if v < v_ref else 0 for v in vth]

secret = [rng.randrange(2) for _ in range(N)]       # the stored secret: 1 = programmed (charged) cell
vth = erase(secret, secret)
normal = read(vth, V_REF)
print("normal read after erase: all ones?", all(normal))
shifted = read(vth, V_ERASED + RESIDUAL / 2)        # the attacker lowers the reference to the middle of the gap
recovered = sum(a != b for a, b in zip(shifted, secret))   # a residual cell now reads 0 where a 1 was programmed
print(f"shifted-reference read: {recovered}/{N} secret bits recovered")
vth2 = erase(secret, [1] * N)                       # program every cell first, then erase
zeros = N - sum(read(vth2, V_ERASED + RESIDUAL / 2))
print(f"program-all-then-erase: shifted read gives {zeros}/{N} zeros, nothing to compare")
```

```text id="remanence-out"
normal read after erase: all ones? True
shifted-reference read: 63/64 secret bits recovered
program-all-then-erase: shifted read gives 64/64 zeros, nothing to compare
```

<details><summary>Full program, including the drawing of Figure 6</summary>

```python title="remanence.py"
# A toy model of flash data remanence: threshold voltages after erase keep a trace of the old data. Simulated.
import random
rng = random.Random(2026)                           # fixed seed: the same cells every run
N, V_ERASED, RESIDUAL, SIGMA, V_REF = 64, 0.40, 0.06, 0.012, 0.60

def erase(bits, programmed_before):                 # each cell's threshold after erase, in volts
    return [V_ERASED + (RESIDUAL if p else 0.0) + rng.gauss(0, SIGMA) for p in programmed_before]

def read(vth, v_ref):                               # a cell reads 1 (erased) when its threshold is below the reference
    return [1 if v < v_ref else 0 for v in vth]

secret = [rng.randrange(2) for _ in range(N)]       # the stored secret: 1 = programmed (charged) cell
vth = erase(secret, secret)
normal = read(vth, V_REF)
print("normal read after erase: all ones?", all(normal))
shifted = read(vth, V_ERASED + RESIDUAL / 2)        # the attacker lowers the reference to the middle of the gap
recovered = sum(a != b for a, b in zip(shifted, secret))   # a residual cell now reads 0 where a 1 was programmed
print(f"shifted-reference read: {recovered}/{N} secret bits recovered")
vth2 = erase(secret, [1] * N)                       # program every cell first, then erase
zeros = N - sum(read(vth2, V_ERASED + RESIDUAL / 2))
print(f"program-all-then-erase: shifted read gives {zeros}/{N} zeros, nothing to compare")

def svg(vth, secret):                               # a strip chart: one dot per cell, coloured by the old data
    X0, X1, Y0, Y1 = 70, 500, 40, 230
    lo, hi = 0.30, 0.56
    def x(v): return X0 + (v - lo) / (hi - lo) * (X1 - X0)
    out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 520 330" '
           'font-family="Helvetica, Arial, sans-serif" font-size="16">',
           '<title>Simulated threshold voltages of 64 erased flash cells</title>',
           '<desc>Each dot is one cell after erase, placed by its threshold voltage. Cells that held a 1 sit about '
           '0.06 V higher than cells that held a 0. The normal read reference at 0.60 V lies to the right of every dot, '
           'so a normal read returns all ones; a shifted reference at 0.43 V falls in the gap between the two groups '
           'and separates them.</desc>',
           '<rect x="0" y="0" width="520" height="330" fill="#ffffff"/>',
           f'<line x1="{X0}" y1="{Y1}" x2="{X1}" y2="{Y1}" stroke="#333333" stroke-width="1.5"/>']
    for v in (0.30, 0.35, 0.40, 0.45, 0.50, 0.55):
        out.append(f'<line x1="{x(v):.1f}" y1="{Y1}" x2="{x(v):.1f}" y2="{Y1 + 6}" stroke="#333333"/>')
        out.append(f'<text x="{x(v):.1f}" y="{Y1 + 26}" text-anchor="middle" fill="#333333">{v:.2f}</text>')
    out.append(f'<text x="{(X0 + X1) / 2}" y="{Y1 + 52}" text-anchor="middle" fill="#333333">'
               'threshold voltage after erase (V)</text>')
    for v in (V_ERASED + RESIDUAL / 2, 0.555):          # the shifted reference and the edge of the axis
        out.append(f'<line x1="{x(v):.1f}" y1="{Y0}" x2="{x(v):.1f}" y2="{Y1}" stroke="#b03a2e" '
                   'stroke-width="2" stroke-dasharray="6 4"/>')
    out.append(f'<text x="{x(V_ERASED + RESIDUAL / 2) - 8:.1f}" y="{Y0 - 14}" text-anchor="end" fill="#b03a2e">'
               'reference 0.43 V</text>')
    out.append(f'<text x="{x(0.555):.1f}" y="{Y0 - 14}" text-anchor="end" fill="#b03a2e">'
               'normal reference, off scale</text>')
    for i, (v, b) in enumerate(zip(vth, secret)):
        cy = 70 + (i % 16) * 9
        out.append(f'<circle cx="{x(v):.1f}" cy="{cy}" r="4" fill="{"#2a6fb0" if b else "#6a9a3a"}"/>')
    out.append(f'<circle cx="{X0 + 10}" cy="{Y1 + 76}" r="4" fill="#6a9a3a"/>'
               f'<text x="{X0 + 22}" y="{Y1 + 81}" fill="#333333">held a 0</text>')
    out.append(f'<circle cx="{X0 + 140}" cy="{Y1 + 76}" r="4" fill="#2a6fb0"/>'
               f'<text x="{X0 + 152}" y="{Y1 + 81}" fill="#333333">held a 1 (residual charge)</text>')
    out.append('</svg>')
    return "\n".join(out) + "\n"

with open("vth.svg", "w") as f:                     # the picture of the two threshold populations
    f.write(svg(vth, secret))
```

</details>

![Sixty-four dots on a voltage axis from 0.30 to 0.55 V, one per erased cell. Green dots for cells that held a 0 cluster around 0.40 V and blue dots for cells that held a 1 cluster around 0.46 V. A dashed red line at 0.43 V separates the two clusters; a second dashed line at the right edge marks the normal read reference, which lies beyond every dot.](figures/vth.svg)

*Figure 6. The simulated thresholds of the 64 cells after erase. A normal read puts its reference beyond every dot; the shifted reference falls between the clusters.*

In this simulation the shifted read recovers 63 of 64 bits; the one miss is a cell whose noise carried it across the gap. The last line shows the remedy: when every cell is programmed before the erase, every cell carries the residue, and the shifted read's 64 zeros say nothing about the secret. Skorobogatov's recommendations follow from this: cycle fresh cells 10 to 100 times with random data before they hold a secret; overwrite a secret with a programmed pattern before erasing it; remember that wear-levelling layers and file systems leave old copies in blocks that the erase never reaches; and encrypt what is stored, so that remanence leaks ciphertext. The limits matter too: a shifted-reference read needs physical access, dense processes with several metal layers made the laser method much harder on the second chip he studied, and some microcontrollers regulate the memory supply internally so that the voltage trick fails. Remanence matters for a stolen device facing a determined adversary, the threat model of a key store.

**DRAM** must be refreshed every few tens of milliseconds because its cells leak, but without refresh the charge survives for seconds at room temperature, and that is the trouble: cooled, the chips keep their contents for minutes with the power off, long enough to move the modules to another machine and read the keys. That cold-boot attack, published by Halderman and colleagues in 2008, is treated in the chapter on [physical attacks on memory](/physical-attacks-on-memory); the lesson here is that a key in DRAM is zeroised only by overwriting it while the power is still on.

![A tamper event box fed by sensors for voltage, temperature, the shield mesh and light. Below it four steps: cut power to the key SRAM and short it, clear every key register in the crypto engines, overwrite secrets in flash and only then erase, and write a zeroised flag into the fuses and verify. Side notes say that cold SRAM decays slowly and that an erase alone leaves residual charge in flash.](figures/zeroisation.svg)

*Figure 7. A zeroisation flow that respects each memory's remanence. The order matters: the SRAM key goes first because it is the live one.*

Figure 7 gathers the rules into a flow. On a tamper event the module first kills the live key: it cuts the power to the key SRAM and shorts the supply to ground. It then clears every key register in the crypto engines, where a sideloaded key lives. Secrets in flash are overwritten with a programmed pattern and only then erased. Finally a flag in the fuses records that the device has been zeroised, so that a later boot refuses to load keys, and the firmware verifies each step. ISO/IEC 19790, and so FIPS 140-3, require the zeroisation of unprotected secrets at every level; the higher levels add the sensors and the envelope that trigger it.

<Quiz id="q7" />

<Quiz id="q8" />

## A last question from the interview room {#interview}

An interviewer describes a product: a sensor node on a one-dollar microcontroller, with a few hundred kilobytes of flash, no key manager, no fuses beyond a factory serial number, and no budget for a secure element. Each node must authenticate to a server with a per-device key. Where do you store the key, and what do you tell the product manager?

> [!SOLUTION] Show solution
>
> 1. State what the hardware offers and does not. There is no OTP root and no key manager, so a key ladder in the strict sense is impossible; the only non-volatile store is the flash, and the microcontroller's debug port is the first thing an attacker will try. The defences available are the flash read-out protection, disabling or locking the debug port, and the firmware's own discipline.
>
> 2. Put the long-term secret in flash under read-out protection, in a page that firmware never reads except at boot, and use it only as a root: derive the working keys from it with a KDF at every boot, keep them only in RAM, and overwrite the RAM copies when they are no longer needed. The flash copy should be written once, into cells that were cycled with random data first, so that the virgin-cell signature of the remanence section is gone.
>
> 3. Make the server side limit the damage. A per-device key that is only an authentication secret, derived by the server from a master key and the serial number, can be revoked device by device, so extracting one node's key yields one node. A key shared by the whole fleet would turn one extracted node into every node.
>
> 4. Tell the product manager the truth about the threat model. Read-out protection on commodity microcontrollers has been bypassed by voltage glitching and by debug-protocol bugs, as the chapter on [debug ports](/debug-ports-as-attack-surface#debug-attacks) describes, so a determined attacker with one node in hand should be assumed to get its key; the design must make that key worthless beyond that node. If the product later needs a key that must not leak even from a stolen node, the answer is a part with fuses and a key manager, or a secure element, and the cost of that part is the price of the requirement.

The debug port appears in that answer for a reason: it is the one interface on every chip designed to read memory and registers, and the next chapter, on [debug ports as an attack surface](/debug-ports-as-attack-surface#life-cycle), is about keeping it away from these keys.

## Sources {#sources}

- OpenTitan project, Key Manager and OTP Controller documentation, theory of operation.
- NIST SP 800-108 Rev. 1, Recommendation for Key Derivation Using Pseudorandom Functions, 2022, updated 2024.
- Robson et al., Electrically Programmable Fuse (eFUSE), IEEE CICC 2007.
- Skorobogatov, Data Remanence in Flash Memory Devices, CHES 2005; Low Temperature Data Remanence in Static RAM, Cambridge technical report, 2002.
- Gutmann, Data Remanence in Semiconductor Devices, USENIX Security 2001.
- Halderman et al., Lest We Remember: Cold-Boot Attacks on Encryption Keys, USENIX Security 2008.
- GlobalPlatform, Introduction to Secure Elements, 2018.
- Trusted Computing Group, TPM 2.0 Library Specification, Part 1: Architecture, 2019; Arthur, Challener and Goldman, A Practical Guide to TPM 2.0, Apress, 2015.
- Common Criteria, Part 5: Pre-defined packages of security requirements, CC:2022.
- NIST FIPS 140-3, Security Requirements for Cryptographic Modules, 2019; ISO/IEC 19790:2012.
- Anderson, Security Engineering, 3rd edition, 2020, Chapter 18, Tamper Resistance.
