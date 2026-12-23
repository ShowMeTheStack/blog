---
title: "Confidential VMs I: AMD SEV, SEV-ES and SEV-SNP (the Reverse Map Table)"
slug: "confidential-vms-amd-sev"
date: "2026-12-23"
updated: "2026-12-23"
description: "How AMD's Secure Encrypted Virtualization protects a whole virtual machine from the hypervisor that runs it: one AES key per VM in the memory controller, encrypted register state on every exit, and the Reverse Map Table that gives SEV-SNP memory integrity. The attacks that shaped each step, SEVered, CipherLeaks, CacheWarp and BadRAM, are worked through with the defence that answered each."
tags: [hardware-security, confidential-computing, amd-sev, sev-snp, memory-encryption, reverse-map-table, attestation, virtualization]
series: "hardware-security"
series_order: 50
teaches: [hws-sev-memory-encryption, hws-sev-es-register-protection, hws-sev-snp-rmp, hws-pvalidate, hws-sev-attack-history]
mentions: [hws-xts-mode, nested-paging, vmm-hypervisor]
prerequisites: [riscv-enclaves-keystone-and-penglai, two-stage-translation]
merged_from: []
---

An enclave protects a few megabytes of one process. A confidential virtual machine protects the whole guest, kernel, drivers, applications and memory, and treats the hypervisor that schedules it, owns its nested page tables and handles its devices as an attacker. AMD's Secure Encrypted Virtualization (SEV) was the first commercial design of this kind and grew in three steps, each answering a published attack. SEV (2016) encrypts the guest's memory with a key the hypervisor never sees. SEV-ES (2017) encrypts the guest's registers whenever the hypervisor takes control. SEV-SNP (2020) adds the Reverse Map Table, which gives every physical page one owner and one place, so that the hypervisor can no longer remap, replay or overwrite guest memory.

**Prerequisites:** [RISC-V enclaves](/riscv-enclaves-keystone-and-penglai) for the security-monitor model of a TEE, and [two-stage translation](/two-stage-translation) for how a guest physical address becomes a system physical address through a second set of page tables, which x86 calls nested page tables.

## What a malicious hypervisor can do {#threat-model}

A hypervisor owns three things a guest depends on: the **nested page tables**, so it decides which system physical page backs each guest physical address and can change that at any time; the exit path, so every interrupt, intercepted instruction and page fault hands it the guest's complete register state; and the **devices**, so every byte the guest sends to the network or disk passes through hypervisor code. Confidential computing keeps the hypervisor's job, scheduling and resource management, but removes its ability to read or silently alter what the guest computes. SEV's documents treat physical attackers on the memory bus as secondary; BadRAM, below, shows where that line was drawn.

Three properties organise the chapter: **confidentiality** (the hypervisor cannot read guest memory or registers in plaintext), **integrity** (it cannot change guest memory, replay an old version of it, or make two guest addresses secretly share one page without the guest noticing) and **attestation** (a remote party can check what was loaded into the guest, and on what hardware, before handing it a secret).

## SEV: one AES key per virtual machine {#sev-encryption}

The base is **Secure Memory Encryption (SME)**, described by Kaplan, Powell and Woller in AMD's 2016 white paper. Each memory controller contains an AES engine that encrypts data on its way to DRAM and decrypts it on the way back, so the processor and its caches work on plaintext while DRAM holds only ciphertext. SME uses a single key for the whole machine, generated at boot by the AMD Secure Processor, a small core on the die that manages keys for the system, and held in the memory controller where no software can read it.

A page is encrypted when its page table entry has the **C-bit** set. The C-bit is one high bit of the physical address field; its position is reported by CPUID, and it is bit 47 on the first three EPYC generations, including the first SNP-capable one, and bit 51 from the fourth generation on. QEMU's examples use 47 and 51 respectively. With the bit set the page is encrypted; with it clear it is stored in plaintext (Figure 1).

![A 64-bit page table entry drawn as a row of fields. Bits 0 to 11 hold the usual flags: present, writable, user, accessed, dirty. Bits 12 to 46 hold the physical frame number, with the example frame 42. Bit 47 is marked C and shaded. Bits 48 to 51 are the unused top of the address field on a 48-bit machine, bits 52 to 62 are available to software, and bit 63 is the no-execute bit. Below, two arrows leave the C field: with C = 1 the page is private and goes through the AES engine with this VM's key, so DRAM holds ciphertext; with C = 0 it is shared, unencrypted, and the hypervisor can read it.](figures/c-bit-pte.svg)

*Figure 1. The C-bit in a page table entry. A clear bit makes a shared page that the hypervisor can read.*

SEV turns this into one key per virtual machine. Every guest has an **address space identifier (ASID)** in its control block, and every memory transaction it issues carries that ASID to the memory controller, which keeps a key slot per ASID. The Secure Processor generates a fresh key at guest launch, loads it into the slot for that ASID, and never exposes it to the hypervisor, whose own memory uses the SME key or no encryption at all (Figure 2).

![Two virtual machines and a hypervisor at the top, each with its ASID: VM A has ASID 1, VM B has ASID 2, the hypervisor has ASID 0. Arrows carry memory requests tagged with the ASID down through the caches to a memory controller box. Inside the memory controller: a key table with three slots, ASID 1 to key KA, ASID 2 to key KB, ASID 0 to the host key, and an AES engine fed by the selected key and the physical address as a tweak. Below the controller, DRAM holds ciphertext blocks labelled with the key that produced them. A note says the AMD Secure Processor writes the key slots and nothing else can read them.](figures/sev-keys.svg)

*Figure 2. SEV's key selection: the ASID on a request picks the key, and the address joins in as a tweak.*

**The cipher.** The engine encrypts 16-byte blocks with AES-128 on the first three EPYC generations, and the block's physical address enters as a tweak so that the same plaintext at two addresses gives two ciphertexts. This is the tweakable-cipher idea from the [cipher modes chapter](/cipher-modes-for-memory-and-storage#tweakable), in the XEX family that includes XTS: with $T$ the tweak derived from the physical address $a$ and $K$ the VM's key,

$$
c = E_K(m \oplus T(a)) \oplus T(a).
$$

Wilke, Wichelmann, Morbitzer and Eisenbarth (IEEE S&P 2020, "SEVurity") showed that the first EPYC generation used the simpler XE form without the outer XOR, with fixed tweak vectors of only 32 bits of entropy, so an attacker who could read ciphertext could recover the vectors and move encrypted blocks between addresses with predictable effect on the plaintext. From the second generation AMD used 128-bit tweak vectors chosen at boot, and later parts offer AES-256 in XTS mode, which a guest can demand in its launch policy. Whatever the tweak, the cipher is deterministic: the same value written twice to the same address gives the same ciphertext, which the ciphertext side channel below exploits.

**Shared pages.** The hypervisor emulates the guest's devices, so it must read some guest memory. The guest keeps those pages, device buffers and the communication block of the next section, with the C-bit clear; it decides which pages are shared, because the C-bit lives in its own encrypted page tables. DMA from real devices also lands in shared pages, so a SEV guest copies device data through bounce buffers.

## What the first SEV left open {#limits-of-sev}

Encryption only answers whether the hypervisor can read guest memory as plaintext. Hetzelt and Buhren (VEE 2017) listed what stayed in the hypervisor's hands.

- **Registers were visible.** On every exit the processor saved the guest's registers in the control block, in plaintext, so the hypervisor could read a key as it passed through a register, or change a return value to redirect control.
- **No integrity.** Ciphertext in DRAM can be overwritten with other ciphertext. The hypervisor cannot choose the resulting plaintext, but with the first generation's weak tweak it could move blocks between addresses, and in any generation it could copy an old ciphertext back over a new one, a replay.
- **The nested page tables were trusted.** Nothing bound a guest physical address to the system page that held it, so the hypervisor could point two guest addresses at one page, swap the pages behind two addresses, or redirect a guest address at a page that belonged somewhere else. SEVered, below, carries this out in full.
- **The launch measurement was weak.** When a SEV guest starts, the Secure Processor encrypts the initial image page by page and reports a measurement to the guest owner. Wilke, Wichelmann, Sieck and Eisenbarth (IEEE SPW 2021, "undeSErVed trust") showed that this measurement covered the pages' contents but not the guest addresses they were loaded at, so the hypervisor could place the encrypted pages at permuted guest addresses and still pass, and permuted code is different code.

<Quiz id="q1" />

## SEV-ES: encrypting the register file on every exit {#sev-es}

SEV-ES (Encrypted State) answers the first point. When an SEV-ES guest exits, the processor saves its registers into a separate 4 KiB page, the **VM Save Area (VMSA)**, encrypted with the guest's key, with an integrity check so that a modified VMSA is refused at the next entry. The hypervisor still gets control and learns the reason for the exit, but the registers are ciphertext to it.

Many exits exist so the hypervisor can emulate something, which needs register values, so SEV-ES splits exits into two kinds. **Automatic exits**, such as an external interrupt or a nested page fault, need no register content and no guest cooperation. **Non-automatic exits**, such as `CPUID`, port I/O and MSR accesses, no longer reach the hypervisor directly: the processor raises a new exception inside the guest, **#VC** (VMM Communication), and the guest's own handler decides what to disclose.

The channel is the **Guest-Hypervisor Communication Block (GHCB)**, one shared page with the C-bit clear and a published layout. For `CPUID` the #VC handler copies RAX, RCX and the exit code into the GHCB, marks exactly those fields valid in a bitmap, and executes `VMGEXIT`, the one exit that may carry data. The hypervisor writes the four result registers into the block and resumes the guest; the handler checks that exactly the expected fields came back, copies them into the real registers and returns.

A #VC handler that trusts whatever the hypervisor returns is an attack surface, which the [next chapter's interrupt-injection attacks](/confidential-vms-tdx-cca-cove#interrupt-injection) target. The hypervisor still sees the VMSA page as ciphertext, treated as harmless until CipherLeaks, below.

<Quiz id="q7" />

## SEVered: remapping pages to read them in plaintext {#severed}

Morbitzer, Huber, Horsch and Wessel (EuroSec 2018) published SEVered, which extracts a SEV guest's whole memory as plaintext without any cryptanalysis, by making the guest do the decryption. A guest that runs a network service has code that reads a page of its own memory and sends it out; if the hypervisor can make that code read a different page than the guest thinks, the guest decrypts it with its own key and hands the plaintext to the attacker.

**Identification** finds the system page that holds the resource the service serves, such as a small file. The hypervisor watches which guest pages are touched by [marking nested page table entries not present and observing the faults](/attacks-on-enclaves-controlled-channels#controlled-channel), requests the file repeatedly and intersects the pages touched until few candidates remain. Against Apache, nginx and OpenSSH on an EPYC 7251, even with heavy artificial noise the candidate set for the web servers shrank to fewer than 5 pages in under 23 seconds.

**Extraction** uses the remapping. Suppose the resource lives at guest page 5, mapped to system page 105, and the attacker wants system page 200. The hypervisor points guest page 5 at system page 200 in the nested page table, flushes the translation caches and requests the file again. The guest reads "page 5", the hardware fetches system page 200 and decrypts it with the guest's key, because the access carries the guest's ASID and C-bit, and the server sends page 200's plaintext as the file. Repeat for every page. The paper reports 79.4 KB per second through Apache or nginx and 41.6 KB per second through OpenSSH, and the extraction of a complete 2 GB guest while it kept running.

No cryptographic weakness is involved: the nested page table is the hypervisor's to change, and nothing in SEV ties a guest physical address to a system page. The authors judged software countermeasures insufficient and called for binding each page to its guest address with freshness, which is what SEV-SNP did two years later.

## SEV-SNP and the Reverse Map Table {#snp-rmp}

SEV-SNP (Secure Nested Paging) is AMD's 2020 redesign. Its new structure is the **Reverse Map Table (RMP)**, one table for the whole system with one 16-byte entry per 4 KiB page of physical memory, indexed by the system physical address. Where a nested page table maps forward, from guest address to system page, the RMP maps backward: for each system page it records who owns it and which guest address it may appear at. The hypervisor changes entries only through the constrained instruction `RMPUPDATE`; firmware changes the rest. An entry holds:

- **Assigned**: whether the page belongs to a guest or to firmware (0 means the hypervisor owns it);
- **ASID**: which guest owns it;
- **gPA**: the guest physical address the page must be mapped at;
- **Validated**: whether the guest has accepted the page, set by the guest's `PVALIDATE`, or by the firmware for the pages it loads at launch, and cleared by every `RMPUPDATE`;
- **Page size**: 4 KiB or 2 MiB;
- **Immutable** and **VMSA** flags, for firmware-locked pages and register save areas;
- **permissions for each of the four VMPLs**, the privilege levels inside a guest introduced below.

The table costs 16 bytes for every 4096, so $16 / 4096 = 1/256$ of the installed memory, about 0.39%. A server with 64 GiB of DRAM has $2^{36} / 2^{12} = 2^{24}$ pages and an RMP of $2^{24} \times 16 = 2^{28}$ bytes, 256 MiB, plus a 16 KiB bookkeeping header. Firmware reserves the region at boot; no software maps it writable.

**The check.** After every nested page walk, the hardware looks the resulting system physical address up in the RMP before completing the access. For a guest access to a private page, the entry must be assigned to the accessing guest's ASID, its recorded gPA must equal the guest address being translated, and Validated must be set. For a hypervisor write, the entry must be unassigned: a hypervisor may read guest ciphertext, but a write to a page a guest owns is refused with a page fault (Figure 3).

![Left: guest 7 accesses guest physical page 1. The nested page table, drawn as a box owned by the hypervisor, maps page 1 to system page 11. An arrow continues to the RMP, drawn as a table indexed by system page: entry 11 reads assigned 1, ASID 7, gPA 1, validated 1. Three checks pass: ASID matches, gPA matches, validated. The access completes. Right: the SEVered move. The hypervisor has changed the nested page table so page 1 maps to system page 12. The RMP entry for 12 reads assigned 1, ASID 7, gPA 2, validated 1. The ASID check passes, the gPA check fails, and the access faults with an RMP violation.](figures/rmp-check.svg)

*Figure 3. The RMP check after the nested walk: the left access passes all three tests; on the right the gPA test fails.*

The attacker of the SEVered move redirects guest page 1 at system page 12, which the RMP records as guest 7's page at gPA 2. The ASID matches, but the recorded gPA is 2 and the access says 1, so the hardware faults instead of decrypting the page. Aliasing fails for the same reason: two guest addresses cannot both match the single gPA stored for one system page. Replay fails because the hypervisor cannot write guest-owned pages at all, and reassigning a page to regain write access clears Validated, which the guest notices, as the next section shows.

The RMP also gives SNP its **page states**: *Hypervisor* when unassigned, *Guest-Invalid* once `RMPUPDATE` has assigned the page to a guest, *Guest-Valid* once it is validated, and *Firmware*, *Metadata*, *Context* or *Pre-Guest* when the Secure Processor holds it, for instance the encrypted context page holding a guest's key and measurement (Figure 4). Inside a guest, the entry's permission bits are indexed by **VM Privilege Level (VMPL)**, four levels numbered 0 to 3 with 0 the most privileged. A trusted module at VMPL 0, such as AMD's Secure VM Service Module, can hold pages that the guest kernel at a lower level cannot read.

![A state diagram with four boxes in a column. Hypervisor, at the top, has an arrow labelled RMPUPDATE down to Guest-Invalid, which has an arrow labelled PVALIDATE (guest) down to Guest-Valid. From Guest-Valid an arrow labelled RMPUPDATE clears Validated returns to Guest-Invalid, and another labelled RMPUPDATE reclaims returns to Hypervisor. A fourth box at the bottom, Firmware states (Pre-Guest, Firmware, Metadata, Context), is reached from Hypervisor by Secure Processor commands and marked immutable: no CPU software writes them.](figures/pvalidate-states.svg)

*Figure 4. RMP page states. After launch only the guest's PVALIDATE sets Validated, and every RMPUPDATE clears it.*

<Quiz id="q2" />

<Quiz id="q4" />

## PVALIDATE: the guest accepts each page once {#pvalidate}

The gPA field stops the hypervisor from showing a guest the wrong page, but not from giving it a fresh page, assigned correctly at the same gPA, that holds old or attacker-chosen ciphertext. The Validated bit closes this gap by requiring the guest's consent for every page.

`PVALIDATE` is a guest instruction, allowed at VMPL 0 only. It takes a guest virtual address, a page size and a set-or-clear flag; the hardware translates the address through the guest's page tables and then the nested page tables to the system page, checks that the RMP entry is assigned to this guest at that guest physical address with that page size, and sets (or, when the guest gives a page back to share it, clears) Validated. If the entry was already validated, the instruction succeeds but reports it in a flag, so a guest that keeps its own record of validated pages can detect a second validation of the same address. `RMPUPDATE` always clears Validated, so no reassignment can keep the guest's acceptance. The guest's rule: treat the launch image as validated by the firmware, validate every other page exactly once, and treat any later validation fault on a validated address as an attack.

The model below plays the sequence on 32 system pages. The hypervisor gives guest 7 four pages, the guest validates them, and the hypervisor then tries the SEVered remap, a direct write, and a page swap.

```python id="rmp-core"
def rmpupdate(spa, asid, gpa):    # hypervisor: assign a page; Validated is always cleared
    rmp[spa] = dict(assigned=True, asid=asid, gpa=gpa, validated=False)


def pvalidate(spa, gpa):          # guest: accept the page the hypervisor assigned
    e = rmp[spa]
    if not e["assigned"] or e["asid"] != ASID or e["gpa"] != gpa:
        return "FAIL: not this guest's page at this gPA"
    if e["validated"]:
        return "already validated (hardware reports it)"
    e["validated"] = True
    return "ok"


def rmp_check(gpa, spa):          # what hardware does after the nested walk
    e = rmp[spa]
    if not e["assigned"] or e["asid"] != ASID:
        return "RMP violation: page not owned by this guest"
    if e["gpa"] != gpa:
        return f"RMP violation: entry says gPA {e['gpa']}, access used gPA {gpa}"
    if not e["validated"]:
        return "#VC: page not validated"
    return "ok"
```

```text id="rmp-out"
guest: PVALIDATE gPA 0: ok
guest: PVALIDATE gPA 1: ok
guest: PVALIDATE gPA 2: ok
guest: PVALIDATE gPA 3: ok
guest reads gPA  1 -> sPA 11: ok
hypervisor remaps gPA 1 -> sPA 12
guest reads gPA  1 -> sPA 12: RMP violation: entry says gPA 2, access used gPA 1
hypervisor writes sPA 12: blocked, page assigned to ASID 7
hypervisor writes sPA 20: ok
hypervisor assigns sPA 20 as gPA 1 and remaps
guest reads gPA  1 -> sPA 20: #VC: page not validated
guest: gPA 1 was validated before; refusing PVALIDATE, stop
```

<details><summary>Full program</summary>

```python id="rmp-full"
"""A toy Reverse Map Table (RMP) with one entry per system-physical page.

System physical pages are numbered 0-31 (4 KiB each). The hypervisor owns the
nested page table (gPA -> sPA) and may rewrite it at will; the RMP is checked
by hardware after every nested walk, and only RMPUPDATE (hypervisor) and
PVALIDATE (guest) change it. Guest 7 is the confidential VM.
"""
PAGES = 32
ASID = 7

rmp = [dict(assigned=False, asid=0, gpa=None, validated=False) for _ in range(PAGES)]
npt = {}                          # the hypervisor's nested page table for guest 7
guest_validated = set()           # the guest's own record of the gPAs it validated


def rmpupdate(spa, asid, gpa):    # hypervisor: assign a page; Validated is always cleared
    rmp[spa] = dict(assigned=True, asid=asid, gpa=gpa, validated=False)


def pvalidate(spa, gpa):          # guest: accept the page the hypervisor assigned
    e = rmp[spa]
    if not e["assigned"] or e["asid"] != ASID or e["gpa"] != gpa:
        return "FAIL: not this guest's page at this gPA"
    if e["validated"]:
        return "already validated (hardware reports it)"
    e["validated"] = True
    return "ok"


def rmp_check(gpa, spa):          # what hardware does after the nested walk
    e = rmp[spa]
    if not e["assigned"] or e["asid"] != ASID:
        return "RMP violation: page not owned by this guest"
    if e["gpa"] != gpa:
        return f"RMP violation: entry says gPA {e['gpa']}, access used gPA {gpa}"
    if not e["validated"]:
        return "#VC: page not validated"
    return "ok"


def guest_access(gpa):
    spa = npt[gpa]
    return f"guest reads gPA {gpa:>2} -> sPA {spa:>2}: {rmp_check(gpa, spa)}"


def hypervisor_write(spa):
    e = rmp[spa]
    if e["assigned"]:
        return f"hypervisor writes sPA {spa}: blocked, page assigned to ASID {e['asid']}"
    return f"hypervisor writes sPA {spa}: ok"


def guest_vc_handler(gpa):        # the guest's #VC handler for a validation fault
    if gpa in guest_validated:
        return f"guest: gPA {gpa} was validated before; refusing PVALIDATE, stop"
    r = pvalidate(npt[gpa], gpa)
    if r == "ok":
        guest_validated.add(gpa)
    return f"guest: PVALIDATE gPA {gpa}: {r}"


# 1. launch: the hypervisor gives guest 7 four pages, the guest validates them
for gpa, spa in zip(range(4), range(10, 14)):
    npt[gpa] = spa
    rmpupdate(spa, ASID, gpa)
    print(guest_vc_handler(gpa))
print(guest_access(1))

# 2. the SEVered move: point gPA 1 at the page that holds gPA 2's secret
npt[1] = 12
print("hypervisor remaps gPA 1 -> sPA 12")
print(guest_access(1))

# 3. the hypervisor cannot write guest pages either
print(hypervisor_write(12))
print(hypervisor_write(20))

# 4. a fresh page swapped in for gPA 1: the guest sees it was validated already
npt[1] = 20
rmpupdate(20, ASID, 1)
print("hypervisor assigns sPA 20 as gPA 1 and remaps")
print(guest_access(1))
print(guest_vc_handler(1))
```

</details>

The last two lines matter most. The swapped-in page passes the ASID and gPA tests, because the hypervisor assigned it honestly, but Validated is clear, so the guest takes a validation fault. A naive guest would validate the page and continue on attacker-chosen contents; a correct guest finds gPA 1 in its record and stops, as a real guest kernel does.

Two more instructions complete the set. `PSMASH` lets the hypervisor split a 2 MiB RMP entry into 512 entries of 4 KiB while preserving Validated. `RMPADJUST` lets a guest lower the VMPL permissions of its own pages for less privileged levels. The cost is one extra lookup per translation, cached with it, and the one-time validation of every page.

<Quiz id="q5" />

## Attestation: the launch digest, the VCEK and the report {#snp-attestation}

During an SNP launch the hypervisor passes the initial image to the firmware page by page, and the firmware [extends](/intel-sgx-enclaves-and-measurement#measurement) a running **launch digest**: for each page it hashes the current digest together with a SHA-384 of the page's contents, the page's guest physical address, its type and its VMPL permissions. Because the gPA enters the hash, the page-placement weakness of the original measurement is gone, and because the firmware places each page in the RMP, already validated, as it measures it, what was measured is what the guest will see.

At run time the guest asks the firmware for an **attestation report** over an encrypted channel that the hypervisor only forwards. The request carries 64 bytes of [guest-chosen data](/sgx-attestation-and-sealing#local), typically the hash of a public key the guest just generated. The report contains the launch digest, the guest policy (whether debugging is allowed, which features are required), the 64 bytes the guest supplied, the version of every component in the platform's trusted computing base, and a signature by the **Versioned Chip Endorsement Key (VCEK)**, an ECDSA P-384 key derived inside the chip from a chip-unique secret and the current firmware and microcode versions. AMD signs each chip's VCEK with its SEV signing key, which the AMD root key signs in turn. A [verifier](/measured-boot-and-remote-attestation#rats) checks the three-level chain, compares digest and policy with what it expects, checks that the component versions are recent enough, and only then releases a secret to the guest, encrypted to the key whose hash was in the report. Because the VCEK changes with the firmware version, [a report made under old firmware is distinguishable from one made after an update](/sgx-attestation-and-sealing#tcb), which makes the fixes later in this chapter visible to a verifier. A provider-loaded key, the VLEK, can take the VCEK's place.

## The ciphertext side channel {#cipherleaks}

Every SEV generation lets the hypervisor read guest ciphertext, long considered harmless. Li, Zhang, Wang, Li and Cheng (USENIX Security 2021, "CipherLeaks") showed that it leaks, through the determinism noted earlier: the same 16-byte value at the same physical address always encrypts to the same ciphertext for the life of the guest. Watch a location over time and you learn when its value changes or repeats; one known plaintext there labels every later moment it holds that value.

The location they watched was the VMSA. Each saved register has a fixed offset in it, RAX at 0x1F8, RCX at 0x308 and RSP at 0x1D8 for instance. After every exit the hypervisor records the ciphertext of a register's 16-byte block, and by marking guest pages not present in the nested page table it forces exits at chosen points in the guest's code. A **dictionary** maps ciphertexts to known plaintexts, collected at moments when the hypervisor knows a register's value, for instance the port number during an emulated I/O instruction that the #VC handler has to disclose. A **collision** test asks whether a register's ciphertext at two moments is equal, which tells whether the values were equal without knowing either.

The program below plays this on a toy VMSA with the pure-Python AES from the [AES chapter](/aes-inside-out). The victim processes a 16-bit secret exponent bit by bit and keeps the current bit in RAX while it works, as a constant-time exponentiation might keep a swap flag. The hypervisor forces one exit per iteration and records the RAX slot.

```python id="cipher-core"
def tweak(addr):
    return encrypt(addr.to_bytes(16, "big"), K2)


def enc_block(addr, value):       # value is an 8-byte register plus 8 reserved bytes
    t = tweak(addr)
    m = value.to_bytes(8, "little") + bytes(8)
    x = bytes(a ^ b for a, b in zip(m, t))                    # m xor T(a)
    return bytes(a ^ b for a, b in zip(encrypt(x, K), t))     # E_K(x) xor T(a)


def leak(addr, value):
    return enc_block(addr, value).hex()[:8]


# the victim loop keeps the current exponent bit in RAX while it works
observed = []
for i in range(15, -1, -1):
    bit = (SECRET >> i) & 1
    observed.append(leak(VMSA_BASE + RAX_OFFSET, bit))    # VMEXIT: hypervisor reads VMSA
```

```text id="cipher-out"
ciphertext of the RAX slot at each VMEXIT (two rows of 8):
32ffd485 869dae0c 32ffd485 32ffd485 869dae0c 869dae0c 32ffd485 32ffd485
32ffd485 32ffd485 869dae0c 32ffd485 869dae0c 32ffd485 869dae0c 32ffd485
distinct ciphertexts seen: 2
recovered exponent: 0xB3D5  (secret was 0xB3D5)
RAX=1 in the VMSA slot : 32ffd485
RAX=1 one block later  : 004bd27b
RAX=1 in the slot again: 32ffd485
```

<details><summary>Full program</summary>

```python id="cipher-full"
"""The ciphertext side channel on a toy VM Save Area (VMSA).

Memory is encrypted block by block with a tweak taken from the address:
    c = E_K(m xor T(a)) xor T(a),   T(a) = E_K2(a)
The same value at the same address always gives the same ciphertext. The
hypervisor cannot read a register, but it can read the register's ciphertext
in the saved VMSA after every exit and notice when it changes or repeats.
"""
from aes_ref import encrypt

K = bytes(range(16))              # the VM encryption key (unknown to the hypervisor)
K2 = bytes(range(16, 32))         # the tweak key
RAX_OFFSET = 0x1F8                # offset of RAX inside the VMSA page
VMSA_BASE = 0x7000                # system physical address of the VMSA page
SECRET = 0xB3D5                   # a 16-bit secret exponent, processed bit by bit


def tweak(addr):
    return encrypt(addr.to_bytes(16, "big"), K2)


def enc_block(addr, value):       # value is an 8-byte register plus 8 reserved bytes
    t = tweak(addr)
    m = value.to_bytes(8, "little") + bytes(8)
    x = bytes(a ^ b for a, b in zip(m, t))                    # m xor T(a)
    return bytes(a ^ b for a, b in zip(encrypt(x, K), t))     # E_K(x) xor T(a)


def leak(addr, value):
    return enc_block(addr, value).hex()[:8]


# the victim loop keeps the current exponent bit in RAX while it works
observed = []
for i in range(15, -1, -1):
    bit = (SECRET >> i) & 1
    observed.append(leak(VMSA_BASE + RAX_OFFSET, bit))    # VMEXIT: hypervisor reads VMSA

print("ciphertext of the RAX slot at each VMEXIT (two rows of 8):")
print(" ".join(observed[:8]))
print(" ".join(observed[8:]))
distinct = sorted(set(observed))
print(f"distinct ciphertexts seen: {len(distinct)}")

# a dictionary entry: the hypervisor earlier saw RAX = 0 at this slot (a known
# return value), so it knows which ciphertext means 0
known_zero = leak(VMSA_BASE + RAX_OFFSET, 0)
recovered = int("".join("0" if c == known_zero else "1" for c in observed), 2)
print(f"recovered exponent: 0x{recovered:04X}  (secret was 0x{SECRET:04X})")

# the tweak alone does not help: a different address changes the ciphertext,
# but the same address with the same value never does
print(f"RAX=1 in the VMSA slot : {leak(VMSA_BASE + RAX_OFFSET, 1)}")
print(f"RAX=1 one block later  : {leak(VMSA_BASE + RAX_OFFSET + 16, 1)}")
print(f"RAX=1 in the slot again: {leak(VMSA_BASE + RAX_OFFSET, 1)}")
```

</details>

Sixteen exits produce only 2 distinct ciphertexts, one per bit value, and a single dictionary entry for RAX = 0 turns the sequence into the 16-bit exponent. The last three lines show that the tweak separates addresses only; the attacker watches one address. The real attack recovered the private keys of OpenSSL's constant-time RSA and ECDSA code on an 8-core EPYC 7251, because constant-time code removes timing differences but leaves values, visible through their ciphertexts (Figure 5).

![A horizontal strip of 16 cells, one per VMEXIT, numbered 1 to 16. Each cell shows the ciphertext of the RAX slot as a coloured block: dark blocks where the bit is 1 and light blocks where the bit is 0, following the pattern 1011 0011 1101 0101. Below the strip the recovered bits are written under each cell and grouped as the hex digits B, 3, D, 5. A side note says: one dictionary entry, RAX = 0 maps to the light ciphertext, labels every cell.](figures/ciphertext-pattern.svg)

*Figure 5. The RAX slot's ciphertext after each forced exit: equal ciphertexts mean equal values, and one known pair labels them all.*

AMD acknowledged the channel for SEV, SEV-ES and SEV-SNP, tracked as CVE-2020-12966. Three kinds of defence exist. For the VMSA itself, SEV-SNP hardware can mask the saved registers with a fresh random value on every exit (VMSA register protection), so the same register value no longer gives the same ciphertext, which is why the follow-up by Li, Wilke, Wichelmann, Eisenbarth, Teodorescu and Zhang (IEEE S&P 2022) turned to ordinary guest memory, where a repeated value written to a fixed address is still visible. In software, cryptographic code is compiled so that secrets never sit in memory as repeated plain values at fixed addresses, at a cost in performance and rewritten libraries. In hardware, newer EPYC parts offer **ciphertext hiding**: when the platform is initialised with it, reads of a guest's private pages by anyone other than the owner return a fixed value instead of the ciphertext; a guest's launch policy can demand the feature, so the launch fails without it, and the attestation report shows whether the platform enabled it. Hiding is the strongest answer: it removes the observation itself.

<Quiz id="q3" />

## CacheWarp: dropping writes with INVD {#cachewarp}

The RMP stops the hypervisor from writing guest memory. Zhang, Gerlach, Weber, Hetterich, Lü, Kogler and Schwarz (USENIX Security 2024, "CacheWarp") changed guest memory without writing it, by making the processor forget a write the guest had already made. The instruction is `INVD`, which invalidates every cache line in the processor without writing dirty lines back to DRAM; its sibling `WBINVD` writes back first. `INVD` exists for early firmware and has no legitimate use once an operating system runs; on AMD it normally executes as `WBINVD`, unless a bit in a hardware configuration register is cleared, which a hypervisor can do.

The attack interrupts the guest at two chosen points. At the first it writes all caches back, so that everything the guest has done so far is in DRAM. The guest then writes some variable, say the flag recording a successful password check or the return address pushed by a call, and the write sits dirty in the cache. At the second interrupt the hypervisor executes `INVD`: the dirty line is discarded, DRAM still holds the old value, and the guest continues with its past. The two resulting primitives are *Dropforge*, which drops a chosen store so that a variable reverts to its earlier value, and *Timewarp*, which drops the push of a return address so that a function returns to where an earlier call returned, carrying the current function's return value.

The RMP does not object: no write to a guest page happened; the guest's own write was never completed. With Timewarp the authors logged into an OpenSSH server in a guest without a password, with Dropforge they escalated to root through `sudo`, and with a dropped write inside an RSA-CRT computation they mounted a Bellcore fault attack that recovered the full private key from the Intel IPP library within 6 seconds, at a 90% success rate even without single-stepping the guest. This is fault injection by software; the [fault attacks on RSA](/fault-attacks-on-rsa-and-ecc) chapter derives the Bellcore attack.

AMD assigned CVE-2023-20592 and in November 2023 released a microcode update for the third EPYC generation that removes `INVD`'s ability to discard dirty lines while SNP guests are active. The first two generations received no fix, because they never claimed memory integrity, and the fourth generation was not affected.

## BadRAM: an alias the RMP cannot see {#badram}

The RMP is indexed by system physical address and assumes that each such address names one set of DRAM cells. De Meulemeester, Wilke, Oswald, Eisenbarth, Verbauwhede and Van Bulck (IEEE S&P 2025, "BadRAM") broke that assumption from outside the processor. Every memory module carries a serial presence detect (SPD) chip that tells the firmware at boot its size and organisation. The authors rewrote that chip, with a Raspberry Pi Pico and a memory socket, about $10 in total, to report twice the module's real size. The memory controller then believes in an address bit the DRAM does not have, so two system physical addresses that differ only in that "ghost" bit select the same cells. This worked on DDR4 and DDR5, and some modules ship with a writable SPD, which may allow the rewrite from software.

An alias defeats the RMP without touching it. The guest's page lives at system address $X$ and the RMP entry for $X$ says guest 7, validated. The alias $X'$ has its own RMP entry, which says hypervisor, unassigned. The hypervisor reads and writes $X'$ freely, every check passes, and the DRAM cells are the guest's. This gives the three capabilities SNP was built to deny: reading ciphertext even where ciphertext hiding applies, writing it, and replaying old ciphertext to the same address, where the deterministic tweak makes it decrypt to the old plaintext. The authors also wrote the RMP itself through an alias, and in their end-to-end attack replayed an earlier launch digest so that a modified guest produced a valid attestation report for the original image. Intel's Scalable SGX and TDX were not affected, because their firmware already scanned for aliases at boot; [classic SGX's authenticated encryption](/intel-sgx-enclaves-and-measurement#mee) detected the modifications but leaked write patterns.

AMD assigned CVE-2024-21944 and shipped a firmware update, published with the paper in December 2024, that probes DRAM for aliases during boot before SNP is enabled. Like any boot-time check, it misses a module reconfigured after boot or an interposer on the memory bus, which need further countermeasures, and the authors note that AMD's documents place physical attackers on the DRAM path largely out of scope. A relying party learns that these fixes are active from the alias check and ciphertext hiding flags in the attestation report's platform information.

## Attacks and the answers to them {#history}

Figure 6 collects the chapter's attacks and the defence that answered each. The newest is RMPocalypse: Schlüter and Shinde (ACM CCS 2025) found that the RMP is initialised in a window where it cannot yet protect itself, and corrupted it there; AMD has issued firmware mitigations. Its lesson is the one CacheWarp and BadRAM teach: the RMP is sound for the threat it models, a hypervisor that reaches memory only through the processor's address checks, and each later attack bypassed the index, through the caches, through the DRAM wiring, or before the index existed.

![A vertical time line from 2016 at the top to 2025 at the bottom, with the year in a left column. Defences sit in green boxes in the middle column: SEV in 2016, SEV-ES in 2017, 128-bit boot-time tweak vectors in 2019, SEV-SNP with the RMP in 2020, the INVD microcode fix in 2023 and the boot-time alias check in 2024. Attacks sit in red boxes in the right column: Hetzelt and Buhren 2017, SEVered 2018, SEVurity 2020, undeSErVed trust and CipherLeaks in 2021, CacheWarp in 2023, BadRAM in 2024 and RMPocalypse in 2025.](figures/attack-timeline.svg)

*Figure 6. Nine years of SEV: defences in the middle column, the attacks that drove them on the right, placed at the year of disclosure.*

<Quiz id="q6" />

<Quiz id="q8" />

## A last exercise and the next chapter {#next}

The hypervisor in the RMP model lost all three of its moves. Add a fourth: let it map two guest addresses, gPA 1 and gPA 3, at the same system page 11, and have the guest read both. Predict which read fails and with which message, then explain why the single gPA field stops every aliasing of private pages and says nothing about two guest addresses that share a shared page.

Intel's TDX and Arm's CCA give the same three properties with different machinery: a trusted module in a new processor mode instead of a separate security processor, and, in Arm's case, a table that checks every physical access against a world rather than an owner; RISC-V's CoVE is the open counterpart. The [next chapter](/confidential-vms-tdx-cca-cove) [compares the three with SEV-SNP](/confidential-vms-tdx-cca-cove#comparison) and returns to the #VC path when it covers interrupt-injection attacks on confidential VMs.
