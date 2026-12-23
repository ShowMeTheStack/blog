---
title: "Confidential VMs II: Intel TDX, Arm CCA and RISC-V CoVE"
slug: "confidential-vms-tdx-cca-cove"
date: "2026-12-23"
updated: "2026-12-23"
description: "Three confidential-VM designs that put a small trusted module between the hypervisor and the guest: Intel TDX with the TDX module in SEAM mode and a TD-owner bit on every cache line, Arm CCA with four worlds and a Granule Protection Table, and RISC-V CoVE with a TEE Security Manager in its own supervisor domain. The chapter ends with the interrupt-injection attacks that broke the guest side of these systems in 2024."
tags: [hardware-security, confidential-computing, tdx, arm-cca, rme, cove, trusted-execution, memory-integrity, attestation]
series: "hardware-security"
series_order: 51
teaches: [hws-tdx-seam-and-tdx-module, hws-tdx-memory-integrity, hws-arm-rme-gpt, hws-realm-management-monitor, hws-riscv-cove, hws-interrupt-injection-attacks-cvm]
mentions: [hws-sev-snp-rmp, g-stage-translation, hws-tee-design-space]
prerequisites: [confidential-vms-amd-sev]
merged_from: []
---

[AMD SEV-SNP](/confidential-vms-amd-sev) protects a virtual machine with hardware and firmware: a [key per VM in the memory controller](/confidential-vms-amd-sev#sev-encryption) and a [Reverse Map Table](/confidential-vms-amd-sev#snp-rmp) that the processor consults after every nested page walk. The three designs here solve the same problem with a different split of the work. Each keeps the hypervisor as the owner of memory and CPU time, and each inserts a small trusted software layer between the hypervisor and the guest: Intel's TDX module, Arm's Realm Management Monitor and RISC-V's TEE Security Manager. The hardware's part shrinks to one question on every memory access: does the software that issued this access own the physical memory it reached?

**Prerequisites:** [Confidential VMs I](/confidential-vms-amd-sev#threat-model) for the threat model of a malicious hypervisor and for the [Reverse Map Table](/confidential-vms-amd-sev#snp-rmp), [two-stage translation](/two-stage-translation) for guest-physical to host-physical mappings, and [the TEE design space](/trusted-execution-environments-concepts#confidential-vms) for where confidential VMs sit among enclaves and worlds.

## One problem, three trusted intermediaries {#pattern}

A confidential VM must run under a hypervisor that allocates its memory, schedules its virtual CPUs and emulates its devices, while treating that hypervisor as an attacker. Every design in this chapter answers with the same four parts.

- **An ownership tag on physical memory**, checked by hardware on every access: a TD-owner bit per cache line in TDX, a Granule Protection Table entry per granule in CCA, a Memory Protection Table entry per page in CoVE.
- **A trusted module that owns the guest's second-stage page tables.** The hypervisor proposes which host page backs which guest page; the module checks the proposal and writes the table. In TDX this is the Secure EPT, in CCA the Realm Translation Tables, in CoVE the G-stage tables kept by the TEE Security Manager.
- **A conversion protocol.** Memory starts as ordinary hypervisor memory, is converted to confidential memory through the module, and must be accepted by the guest before the guest uses it, so that a hypervisor cannot slip a page under a running guest.
- **Attestation** that measures the module and the guest's initial contents and signs the result with a key the platform vendor vouches for.

The designs differ in where the module runs. TDX adds a processor mode for it. CCA adds two worlds and runs it at EL2 inside one of them. CoVE runs it at the same privilege level as the hypervisor and separates the two with a hardware tag called a supervisor domain.

## Intel TDX: SEAM mode and the TDX module {#tdx-seam}

Intel Trust Domain Extensions (TDX) ships on Xeon Scalable processors and calls a protected VM a **trust domain** (TD). This section follows the survey "Intel TDX Demystified" by Cheng and colleagues at IBM Research (ACM Computing Surveys, 2024).

The new piece of hardware is **Secure Arbitration Mode** (SEAM), an extension of the VMX virtualization modes. Ordinary VMX has a root mode for the hypervisor and a non-root mode for guests. SEAM adds a second pair: SEAM VMX root mode, where the TDX module runs, and SEAM VMX non-root mode, where TDs run. The hypervisor stays in ordinary VMX root mode and reaches the module with a new instruction, `SEAMCALL`; the module returns with `SEAMRET`. A TD reaches the module with `TDCALL` or by a TD exit, the SEAM counterpart of a VM exit, and the module resumes it with the usual VM-entry path.

![Four stacked layers. At the top, two trust domains run in SEAM VMX non-root mode, each with a Secure EPT and a shared EPT. Below them the TDX module runs in SEAM VMX root mode inside the SEAM range, next to the persistent SEAM loader; the trust domains talk to it with TDCALL and TD exit. Below the SEAM range, the hypervisor runs in ordinary VMX root mode and talks to the module with SEAMCALL and SEAMRET. At the bottom, the memory controller holds the MKTME engine with one key per host key identifier and a TD-owner bit per cache line.](figures/tdx-components.svg)

*Figure 1. The parts of TDX. The TDX module sits between the hypervisor and the trust domains, and only SEAM-mode software can touch the private key identifiers.*

The **TDX module** lives in a range of memory reserved by the firmware, the SEAM range, that nothing outside SEAM mode can read or write. It is loaded by a chain rooted in the processor: an Intel authenticated code module, the non-persistent SEAM loader, runs from processor-internal memory, verifies and installs the persistent SEAM loader, which in turn verifies the TDX module's signature and installs it. The module, both loaders and the signatures are Intel's; the signature carries a security version number so that an old module can be refused.

The **trusted computing base** of a TD is therefore the processor with its built-in technologies (VT, MKTME, SGX), the Intel-signed TDX module and SEAM loaders, the SGX architectural enclaves that produce attestation quotes, and the software the tenant puts inside the TD. The hypervisor, the host operating system, the BIOS and every device are outside it.

### Secure EPT, shared EPT and page acceptance {#tdx-sept}

A legacy VM has one extended page table (EPT), written by the hypervisor. A TD has two. The **Secure EPT** translates the TD's private memory; the TDX module writes it, its pages are encrypted with the TD's own key, and its root is recorded in the TD's control structure, so the hypervisor can neither read nor change it. The **shared EPT** translates memory the TD has chosen to share for I/O and stays under hypervisor control. The guest selects between them with one bit of the guest-physical address, the shared bit: addresses with the bit clear are private and go through the Secure EPT, addresses with it set are shared.

The hypervisor still chooses which host page backs which guest page. It asks the module to add the page; the module checks in its **Physical Address Metadata Table** (PAMT) that the host page is free, assigns it to the TD and writes the Secure EPT entry. The PAMT is TDX's counterpart of the [Reverse Map Table](/confidential-vms-amd-sev#snp-rmp): one entry per physical page naming its owner and state. Pages added during the build are measured; pages added later arrive without content, and the guest must **accept** each one with a `TDCALL` before it can use it, which closes the [replacement attack](/confidential-vms-amd-sev#pvalidate) in which a hypervisor swaps a fresh page under a running guest.

TD exits that the hypervisor must emulate, such as port I/O, `CPUID` or `HLT`, do not expose the guest's registers. The exit first lands in the module, which saves and clears the CPU state and injects a virtualization exception (`#VE`) into the TD. The guest kernel's `#VE` handler prepares only the arguments the request needs and makes a `TDCALL`, and the module forwards that reduced request to the hypervisor. The same shape appears in SEV-SNP as [the `#VC` exception and its communication block](/confidential-vms-amd-sev#sev-es), and it returns as an attack surface in the [last section](#interrupt-injection).

<Quiz id="q1" />

## TDX memory: keys, the TD-owner bit and the MAC {#tdx-memory}

TDX encrypts memory with **Multi-Key Total Memory Encryption** (MKTME) in the memory controller. A **host key identifier** (HKID) rides in the upper bits of every physical address and selects a key in the engine's key table; the keys are generated inside the engine with the `PCONFIG` instruction and never leave it. At boot the HKID space is split into shared identifiers, which the hypervisor may use, and private identifiers, which only the TDX module may attach to addresses. Cheng and colleagues give an example: with 6 HKID bits and the upper 4 reserved for private use, there are $2^6 = 64$ identifiers; a shared identifier has all four reserved bits zero, so only the $2^2 = 4$ identifiers 0 to 3 are shared and the remaining 60 are private. Each TD gets a fresh random key under its own private HKID.

Encryption works on a 64-byte cache line with AES-128 in [XTS mode](/cipher-modes-for-memory-and-storage#xts), the address serving as the tweak. On its own that gives confidentiality against a cold-boot or bus-probing attacker and nothing against a hypervisor that writes to the TD's memory through a shared mapping. Integrity comes from metadata that the controller stores in the ECC bits of each line, in one of two modes.

![A 64-byte cache line drawn with its ECC side-band. The side-band holds a TD-owner bit and, in cryptographic integrity mode, a 28-bit MAC. Three write rows: a write by the TD through its private HKID sets the owner bit to 1 and stores a fresh MAC; a write by the hypervisor or a device with a shared HKID clears the bit; a direct physical write to the DRAM leaves the bit as it was but no longer matches the MAC. Two read rows: a read by the TD with the owner bit cleared or the MAC mismatched is marked poisoned and causes a TD exit; a read by software outside SEAM mode returns zeros.](figures/tdx-memory-line.svg)

*Figure 2. What the memory controller keeps beside a TD's cache line, and which writes it catches.*

**Logical integrity** uses only a **TD-owner bit** per line. A write through a private HKID sets the bit to 1; any write through a shared HKID clears it to 0. When a TD later reads a line whose bit is clear, the controller marks the line poisoned and the TD takes an exit, which the module turns into a fatal state for that TD. A read of an owned line by software outside SEAM mode returns zeros rather than ciphertext, which also removes the deterministic-ciphertext channel that [CipherLeaks](/confidential-vms-amd-sev#cipherleaks) used against SEV. Logical integrity therefore stops every software write from the host side. It does nothing against an attacker with physical access to the DRAM bus, who can rewrite a line together with its owner bit, and nothing against a bit flip from Rowhammer.

**Cryptographic integrity** adds a **28-bit MAC** per cache line, computed with a 128-bit key the processor generates at boot over the ciphertext, the XTS tweak and the owner bit, and stored next to the owner bit. Every read recomputes it; a mismatch poisons the line. A physical write that does not know the key now succeeds with probability $2^{-28}$, about one in 268 million. The MAC binds a line to its address through the tweak, so a line cannot be moved to another address; it does not bind the line to time, so an attacker who captures a line and its MAC can replay them at the same address later. Replay protection needs a counter tree such as the one [SGX's memory encryption engine](/counter-trees-and-sgx-mee) builds, and TDX chose to do without it in exchange for terabytes of protectable memory.

<Quiz id="q2" />

<Quiz id="q3" />

## TDX attestation {#tdx-attestation}

A TD carries five measurement registers of SHA-384 digests. **MRTD** records the build. While the hypervisor adds the initial pages, each addition extends MRTD with the page's guest-physical address, and each explicit measurement request extends it with the content of 256-byte chunks; a final call freezes it. Four **runtime measurement registers**, RTMR0 to RTMR3, start at zero and are extended by the guest itself with the rule $\text{RTMR} \leftarrow \text{SHA-384}(\text{RTMR} \,\|\, \text{value})$. The virtual firmware and the boot loader use them like [TPM platform configuration registers](/measured-boot-and-remote-attestation#pcr-extend): firmware configuration into RTMR0, kernel, initial RAM disk and boot parameters into RTMR1, applications into RTMR2.

To prove itself, the guest asks the module for a **TD report** and supplies 64 bytes of report data, usually a [nonce](/measured-boot-and-remote-attestation#freshness). The module invokes a SEAM-only instruction that lets the processor add the TCB version of the module, bundle the measurements and protect the whole report with an HMAC under a key only the processor holds. For a remote verifier the report is converted into a **quote** by a TD quoting enclave, an SGX enclave that checks the HMAC and signs the report with an attestation key that Intel's provisioning service vouches for. This is why SGX stays in the TDX TCB: the signing of quotes still runs in an enclave. The chapter on [SGX attestation](/sgx-attestation-and-sealing#dcap) explains the key hierarchy behind the quote.

## Arm CCA: four worlds and the Granule Protection Table {#cca-worlds}

The Arm Confidential Compute Architecture (CCA) builds on the **Realm Management Extension** (RME) of Armv9-A. [TrustZone](/trustzone-for-application-processors#worlds) gave Arm two worlds, Normal and Secure, each with its own view of physical memory. [RME adds two more](/trustzone-for-application-processors#rme). The **Realm world** hosts confidential VMs, called realms, with the usual EL0, EL1 and EL2 inside it. The **Root world** holds the EL3 monitor, the firmware that switches between the other three worlds and is trusted by all of them.

Every 4 KiB of physical memory is a **granule**, and every granule belongs at any moment to exactly one **physical address space** (PAS): Non-secure, Secure, Realm or Root. The rule for who may touch what is a four-by-four table.

| Accessing state | Non-secure PAS | Secure PAS | Realm PAS | Root PAS |
|:--|:--|:--|:--|:--|
| Non-secure | allow | fault | fault | fault |
| Secure | allow | allow | fault | fault |
| Realm | allow | fault | allow | fault |
| Root | allow | allow | allow | allow |

Normal-world software, including the hypervisor at EL2, sees only Non-secure memory. A Realm sees Realm memory and Non-secure memory, so it can read a shared buffer the hypervisor filled. Secure and Realm worlds cannot see each other, which is the point of adding a world rather than reusing TrustZone. Root sees everything.

![Four bands labelled Non-secure, Secure, Realm and Root. The Non-secure band holds applications, the host OS and the hypervisor at EL2; the Secure band holds trusted applications, a trusted OS and a partition manager; the Realm band holds Realm VMs and the Realm Management Monitor at EL2; the Root band holds the EL3 monitor, which switches worlds and writes the GPT. Below the bands sits the granule protection check, which receives the accessing state and looks up the granule's PAS in the Granule Protection Table in Root memory; its output is either allow or granule protection fault. A DMA access through the SMMU also passes through the check, and allowed accesses reach a bar of physical memory divided into granules coloured by physical address space.](figures/cca-four-worlds.svg)

*Figure 3. The four worlds of RME. Every access from a CPU or a device passes the granule protection check against the GPT before it reaches memory.*

The table is enforced by the **granule protection check** (GPC) that the memory management unit performs on every access after translation, and that the system MMU performs for every device access, so DMA cannot bypass it. The check looks up the physical address in the **Granule Protection Table** (GPT), a two-level table in Root memory that only EL3 can write. A top-level entry covers a large region, 1 GiB in the usual configuration, either as a **block** that assigns the whole region to one PAS or as a pointer to a second-level table. A second-level table holds one 4-bit **granule protection information** (GPI) field per granule; sixteen fields fill a 64-bit word. The encodings used by the Arm Trusted Firmware are 0x8 for Secure, 0x9 for Non-secure, 0xA for Root, 0xB for Realm, 0xF for a granule any state may access and 0x0 for no access at all. A failed check raises a **granule protection fault**, reported as a data or instruction abort.

### A granule protection lookup, step by step {#gpt-lookup}

Take the physical address 0x4123000 in a system whose top-level entries cover 1 GiB. The address lies below 1 GiB, so it selects top-level entry 0, which points to a second-level table. Its granule number inside that region is 0x4123, or 16675; dividing by sixteen gives word 1042 of the table and nibble 3 of that word. The program below models the table, the policy and the delegation flow of the next section.

```python id="gpt-core"
def indices(pa):
    i0 = pa // L0SZ
    g = (pa % L0SZ) // GRANULE       # granule number inside the 1 GiB region
    return i0, g // 16, g % 16       # level-1 word, nibble in the word

def lookup(pa):
    i0, w, n = indices(pa)
    kind, val = l0[i0]
    if kind == "block":
        return val
    return (l1[val][w] >> (4 * n)) & 0xF

def access(state, pa):
    pas = GPI[lookup(pa)]
    if pas == "any" or pas in ALLOW[state]:
        return "allowed"
    return "granule protection fault"

def el3_set_pas(pa, gpi):            # only the EL3 monitor writes the GPT
    i0, w, n = indices(pa)
    kind, val = l0[i0]
    assert kind == "table", "a block region cannot change granule by granule"
    l1[val][w] = (l1[val][w] & ~(0xF << (4 * n))) | (gpi << (4 * n))
```

<details><summary>Full program</summary>

```python id="gpt-full"
"""A model of Arm RME granule protection.

The model has a two-level Granule Protection Table (GPT) in the shape of the
real one (level-0 entries cover 1 GiB each, level-1 words hold sixteen 4-bit
GPIs, one per 4 KiB granule), the access policy of the four security states,
and the delegate and undelegate flow between the hypervisor, the RMM and the
EL3 monitor. It is deterministic and uses only the standard library.
"""

GRANULE = 4096              # one granule is 4 KiB
L0SZ = 1 << 30              # each level-0 entry covers 1 GiB
GPI = {0x0: "none", 0x8: "Secure", 0x9: "Non-secure",
       0xA: "Root", 0xB: "Realm", 0xF: "any"}
ALLOW = {"Non-secure": {"Non-secure"},
         "Secure": {"Non-secure", "Secure"},
         "Realm": {"Non-secure", "Realm"},
         "Root": {"Non-secure", "Secure", "Realm", "Root"}}

l0 = {0: ("table", 0), 1: ("block", 0x9)}        # two level-0 entries
l1 = {0: [0x9999999999999999] * (L0SZ // GRANULE // 16)}  # all Non-secure

def indices(pa):
    i0 = pa // L0SZ
    g = (pa % L0SZ) // GRANULE       # granule number inside the 1 GiB region
    return i0, g // 16, g % 16       # level-1 word, nibble in the word

def lookup(pa):
    i0, w, n = indices(pa)
    kind, val = l0[i0]
    if kind == "block":
        return val
    return (l1[val][w] >> (4 * n)) & 0xF

def access(state, pa):
    pas = GPI[lookup(pa)]
    if pas == "any" or pas in ALLOW[state]:
        return "allowed"
    return "granule protection fault"

def el3_set_pas(pa, gpi):            # only the EL3 monitor writes the GPT
    i0, w, n = indices(pa)
    kind, val = l0[i0]
    assert kind == "table", "a block region cannot change granule by granule"
    l1[val][w] = (l1[val][w] & ~(0xF << (4 * n))) | (gpi << (4 * n))

# ---- the RMM's view: a granule state table (software) above the GPT (hardware)
gst = {}                             # physical address -> state, default "NS"
memory = {}                          # physical address -> content

def rmi_delegate(pa):
    if gst.get(pa, "NS") != "NS":
        return "error: granule is not Non-secure"
    el3_set_pas(pa, 0xB)             # SMC to EL3: Non-secure -> Realm
    gst[pa] = "Delegated"
    return "ok"

def rmi_data_create(pa, content):
    if gst.get(pa) != "Delegated":
        return "error: granule is not Delegated"
    memory[pa] = content
    gst[pa] = "Data"
    return "ok"

def rmi_data_destroy(pa):
    if gst.get(pa) != "Data":
        return "error: granule holds no Data"
    memory[pa] = 0                   # zeroed before it can leave the Realm
    gst[pa] = "Delegated"
    return "ok"

def rmi_undelegate(pa):
    if gst.get(pa) != "Delegated":
        return "error: granule is in use"
    el3_set_pas(pa, 0x9)             # SMC to EL3: Realm -> Non-secure
    gst[pa] = "NS"
    return "ok"

PA = 0x4123000
i0, w, n = indices(PA)
print(f"PA {PA:#x}: level-0 entry {i0}, level-1 word {w}, nibble {n}")
print("GPI before delegate:", GPI[lookup(PA)])
print("delegate:", rmi_delegate(PA), "-> GPI", GPI[lookup(PA)])
print("data create:", rmi_data_create(PA, 0x2a))
for state in ("Non-secure", "Realm", "Root"):
    print(f"{state:>10} access:", access(state, PA))
print("undelegate while Data:", rmi_undelegate(PA))
print("data destroy:", rmi_data_destroy(PA), "content now", memory[PA])
print("undelegate:", rmi_undelegate(PA), "-> GPI", GPI[lookup(PA)])
print("Non-secure access:", access("Non-secure", PA))
print("block region 1 GiB..2 GiB:", GPI[lookup(L0SZ + 0x5000)])
```

</details>

```text output-of="gpt_check"
PA 0x4123000: level-0 entry 0, level-1 word 1042, nibble 3
GPI before delegate: Non-secure
delegate: ok -> GPI Realm
data create: ok
Non-secure access: granule protection fault
     Realm access: allowed
      Root access: allowed
undelegate while Data: error: granule is in use
data destroy: ok content now 0
undelegate: ok -> GPI Non-secure
Non-secure access: allowed
block region 1 GiB..2 GiB: Non-secure
```

![The worked lookup. The address 0x4123000 is split into a top-level index of 0, a granule number of 16675 and a page offset. The top-level table has entry 0 pointing to a second-level table and entry 1 as a block marked Non-secure. In the second-level table, word 1042 is drawn as sixteen nibbles; nibble 3 is highlighted and reads 0xB, Realm. Below it, two outcomes: an access from the Non-secure state ends in a granule protection fault, an access from the Realm state is allowed.](figures/gpt-lookup.svg)

*Figure 4. The two-level lookup for the worked address after the granule has been delegated to the Realm PAS.*

The model also shows the two refusals that matter: the RMM refuses to undelegate a granule that still holds Realm data, and a granule returns to the Non-secure PAS only after it has been zeroed.

**Problem.** A platform configures top-level entries of 16 GiB with 4 KiB granules. How large is one second-level table?

> [!SOLUTION] Show solution
>
> 1. Count the granules in one top-level region:
>
>    $$
>    \frac{16\ \text{GiB}}{4\ \text{KiB}} = \frac{2^{34}}{2^{12}} = 2^{22}
>    $$
>
>    granules, that is 4194304 of them.
>
> 2. Each granule takes one 4-bit field, so two granules fit in a byte:
>
>    $$
>    \frac{2^{22}}{2} = 2^{21}\ \text{bytes} = 2\ \text{MiB}.
>    $$
>
> 3. With the 1 GiB regions of the worked example the same arithmetic gives $2^{18}/2 = 2^{17}$ bytes, or 128 KiB per table. The Arm Trusted Firmware documentation states both sizes.

<Quiz id="q4" />

<Quiz id="q5" />

## The Realm Management Monitor, RMI and RSI {#rmm}

The GPT decides who may touch a granule; it does not decide which Realm a granule belongs to. That is the job of the **Realm Management Monitor** (RMM), firmware that runs at EL2 in the Realm world and plays the part the TDX module plays in TDX. Li and colleagues from Columbia University and Arm described and formally verified a prototype in 2022 (OSDI), and this account draws on it.

The Normal-world hypervisor manages realms through the **Realm Management Interface** (RMI), a set of secure monitor calls that trap to EL3, which switches the processor into the Realm world and hands the request to the RMM. The commands follow the ownership story of Figure 4.

- `Granule.Delegate` moves a Non-secure granule into the Realm PAS. The RMM checks its own **granule state table** that the granule is in state NS, asks EL3 to change the GPT entry, and records the new state, Delegated. Only EL3 writes the GPT; the RMM's table is a software record that hardware never consults.
- `Realm.Create`, `REC.Create` and `RTT.Create` turn Delegated granules into the Realm descriptor, a **Realm execution context** (one per virtual CPU) and the **Realm translation tables**, the Realm's second-stage tables. They have the same four-level format as ordinary second-stage tables, and the hypervisor never maps them.
- `Data.Create` copies the hypervisor's content into a Delegated granule, maps it in the RTT and extends the Realm's initial measurement; `Data.CreateUnknown` maps an unmeasured zero page for memory added later.
- `Data.Destroy` and `Granule.Undelegate` reverse the path. A granule is zeroed before it leaves the Realm PAS, and an undelegate of a granule still in use is refused.

The guest talks to the RMM through the **Realm Services Interface** (RSI). The guest's physical address space is split in half by its top bit: the lower half is protected and backed only by Realm granules, the upper half is shared with the host, so a guest driver that needs a bounce buffer marks a protected range as empty through RSI and uses the same address with the top bit set.

The guest also fetches its **attestation token** through RSI. The token has two parts. The **platform token** is signed by the CCA platform root of trust and measures the firmware, including the RMM. The **Realm token** is signed by a Realm attestation key that the RMM holds and carries the Realm's **initial measurement** (RIM), four **extensible measurements** (REM) that the guest may extend during its life, a 64-byte challenge from the verifier, and the hash algorithm; the two tokens are bound by placing a hash of the Realm's public key in the platform token's nonce.

> [!DEEPER] Going deeper: what was verified, and what it cost
>
> Li and colleagues verified an early prototype of the RMM together with the EL3 monitor. The RMM in their prototype had about 3.2 thousand lines of C and 0.3 thousand of Arm assembly; the proof refined the implementation to a specification through 43 abstraction layers and then showed the specification equivalent to an idealised machine in which Realm memory is simply inaccessible to the host, so that confidentiality and integrity follow by construction. The trusted part of the result is about 200 lines of Coq that state what the idealised machine may do. The hardest pieces were the hand-over-hand locking on the concurrently updated Realm translation tables and the relaxed memory model of the hardware.
>
> On a development board without RME hardware, KVM with the CCA software stack showed under 8 percent overhead on most application benchmarks and 18 percent on an I/O-heavy MongoDB run, the cost of the extra exits that now pass through EL3 and the RMM. The paper is the first machine-checked security proof for a commercial confidential-VM architecture's firmware; the GPT hardware itself is assumed correct.

## RISC-V CoVE: a TSM in its own supervisor domain {#cove}

RISC-V's answer is the **Confidential VM Extension** (CoVE), a non-ISA specification of the AP-TEE task group. It is a draft: the task group states that the specification is not ratified and may change, and its repository was last updated on 14 December 2026. The memory isolation it leans on was a separate draft called Smmtt, for memory tracking tables; that work has become the **Supervisor Domains Access Protection** specification with its **Memory Protection Table** extension Smmpt, which reached the frozen state in version 0.9 on the same day. Older material still uses the names Smmtt and MTT.

CoVE calls a protected guest a **TEE virtual machine** (TVM) and introduces three pieces of software.

- The **TSM-driver**, also called the root domain security manager, runs in M-mode and is in the TCB of everything. It creates **supervisor domains**, isolates their memory with the MPT, and switches the hart between domains on `TEECALL`, `TEERET` and interrupts.
- The **TEE Security Manager** (TSM) runs in HS-mode inside a confidential supervisor domain. It keeps the G-stage page tables of every TVM, saves and restores virtual-hart state, measures TVMs and answers attestation requests. TVMs run in VS-mode and VU-mode under it, as guests do under the [hypervisor extension](/h-extension-modes-and-csrs#v-bit).
- The **host OS/VMM** runs in HS-mode in the hosting supervisor domain. It still allocates memory and schedules TVMs, through the **COVH** host interface, a set of SBI calls that the TSM-driver forwards to the TSM. The guest's own calls form **COVG**, and interrupt handling **COVI**.

![Two columns under an M-mode bar. The M-mode bar holds the TSM-driver and one Memory Protection Table per supervisor domain, switched with the SDID on TEECALL and TEERET. The left column, the hosting domain, holds the host OS and VMM in HS-mode with ordinary VMs below in VS-mode. The right column, the confidential domain, holds the TEE Security Manager in HS-mode with TVMs below in VS-mode. Arrows: COVH calls from the host go up through the TSM-driver and across to the TSM; COVG calls from a TVM go to the TSM; a double arrow between the columns marks the switch of the hart between the domains. A memory bar at the bottom shows non-confidential pages that both tables allow and confidential pages that only the confidential domain's table allows.](figures/cove-architecture.svg)

*Figure 5. CoVE in its main deployment model. The hypervisor and the TSM run at the same privilege level in different supervisor domains; M-mode firmware and the MPT keep them apart.*

The novelty is that the TSM and the hypervisor share a privilege level. What separates them is the **supervisor domain identifier** (SDID), a hardware tag of up to 6 bits in an M-mode register, and the MPT that the TSM-driver installs for the active domain. The specification describes three deployment models: the one above with Smmpt; one in which the TSM is the only HS-mode software and the hypervisor is pushed down into VS-mode, so that ordinary G-stage tables separate it from the TVMs at the price of nested virtualization; and one in which TSM and TSM-driver merge into M-mode and PMP does the separating, for small systems without Smmpt. [Keystone](/riscv-enclaves-keystone-and-penglai#stack) is in effect the third model applied to enclaves.

### The memory protection table {#mpt}

The MPT is a radix tree indexed by physical address and consulted for every access by software below M-mode, the same role the GPT plays in CCA, with permissions instead of a world label. In the Smmpt43 mode for 43-bit physical addresses it has three levels; each table holds 512 entries of 8 bytes, so a table is exactly one 4 KiB page. A leaf entry does not describe one page: it carries sixteen 3-bit **XWR** fields, one for each 4 KiB page of a 16-page range. The codes are those of a page-table entry: 000 for no access, 001 read-only, 011 read-write, 100 execute-only, 101 read-execute and 111 all three, with 010 and 110 reserved. Larger leaves cover 2 MiB and 1 GiB ranges with one permission. A denied access raises an **access fault** of the original access type rather than a page fault, because the MPT sits beside translation rather than inside it. The processor may cache MPT entries, and after a change software must execute the new `MFENCE.PA` instruction to flush them.

```python id="mpt-core"
def split(pa):                       # 43-bit address: 27 index bits, 4, 12
    i2, i1, i0 = (pa >> 34) & 0x1FF, (pa >> 25) & 0x1FF, (pa >> 16) & 0x1FF
    return i2, i1, i0, (pa >> 12) & 0xF

def lookup(root, pa):
    i2, i1, i0, page = split(pa)
    table = root
    for idx in (i2, i1, i0):
        entry = table[idx]
        if not entry & V:
            return None              # invalid entry: access fault
        if entry & L:
            return (entry >> (3 * page)) & 0b111
        table = tables[entry & ~(V | L)]   # the PPN of the next table
    return None

def check(root, pa, want):           # want: "r", "w" or "x"
    code = lookup(root, pa)
    if code is None:
        return "access fault (no entry)"
    bit = {"r": 0b001, "w": 0b010, "x": 0b100}[want]
    return XWR[code] if code & bit else f"access fault ({want} on {XWR[code]})"
```

<details><summary>Full program</summary>

```python id="mpt-full"
"""A model of a RISC-V memory protection table (MPT) in the shape of Smmpt43.

Three levels of 512 eight-byte entries, a leaf entry carrying sixteen 3-bit
XWR permission fields (one per 4 KiB page), one table per supervisor domain,
and the CoVE conversion of a page from the hosting domain to the confidential
domain. The field positions inside an entry are the model's own choice; the
lookup, the permission codes and the fault are the specification's.
"""

PAGE = 4096
XWR = {0b000: "no access", 0b001: "read-only", 0b011: "read-write",
       0b100: "execute-only", 0b101: "read-execute", 0b111: "read-write-execute"}
V, L = 1 << 63, 1 << 62              # valid and leaf flags (model layout)

def leaf(perms):                     # perms: 16 XWR codes, page 0 first
    word = V | L
    for i, p in enumerate(perms):
        word |= p << (3 * i)
    return word

def new_table():
    return [0] * 512                 # 512 entries of 8 bytes: one 4 KiB page

def split(pa):                       # 43-bit address: 27 index bits, 4, 12
    i2, i1, i0 = (pa >> 34) & 0x1FF, (pa >> 25) & 0x1FF, (pa >> 16) & 0x1FF
    return i2, i1, i0, (pa >> 12) & 0xF

def lookup(root, pa):
    i2, i1, i0, page = split(pa)
    table = root
    for idx in (i2, i1, i0):
        entry = table[idx]
        if not entry & V:
            return None              # invalid entry: access fault
        if entry & L:
            return (entry >> (3 * page)) & 0b111
        table = tables[entry & ~(V | L)]   # the PPN of the next table
    return None

def check(root, pa, want):           # want: "r", "w" or "x"
    code = lookup(root, pa)
    if code is None:
        return "access fault (no entry)"
    bit = {"r": 0b001, "w": 0b010, "x": 0b100}[want]
    return XWR[code] if code & bit else f"access fault ({want} on {XWR[code]})"

def set_leaf(root, pa, perms):
    i2, i1, i0, _ = split(pa)
    table = root
    for idx in (i2, i1):
        if not table[idx] & V:
            table[idx] = V | id_of(new_table())
        table = tables[table[idx] & ~(V | L)]
    table[i0] = leaf(perms)

tables = {}
def id_of(t):
    tables[len(tables) + 1] = t
    return len(tables)

hosting = new_table()                # the MPT of the hosting supervisor domain
confidential = new_table()           # the MPT of the confidential domain

PA = 0x8000_5000                     # page 5 of a 16-page range
ALL_RW = [0b011] * 16
set_leaf(hosting, PA, ALL_RW)
set_leaf(confidential, PA, [0b000] * 16)
print("indices:", split(PA))
print("host read before conversion:", check(hosting, PA, "r"))

# sbi_covh_convert_pages: the TSM-driver flips both tables for that one page
host_perms, conf_perms = ALL_RW[:], [0b000] * 16
host_perms[5], conf_perms[5] = 0b000, 0b011
set_leaf(hosting, PA, host_perms)
set_leaf(confidential, PA, conf_perms)
print("after global and local fence:")
print("  host read:", check(hosting, PA, "r"))
print("  host read of the neighbour page:", check(hosting, PA + PAGE, "r"))
print("  TSM read:", check(confidential, PA, "r"))
print("  TSM execute:", check(confidential, PA, "x"))
```

</details>

```text output-of="mpt_lookup"
indices: (0, 64, 0, 5)
host read before conversion: read-write
after global and local fence:
  host read: access fault (r on no access)
  host read of the neighbour page: read-write
  TSM read: read-write
  TSM execute: access fault (x on read-write)
```

The run follows one page through CoVE's **memory conversion**. The host converts a page with three COVH calls in order: a conversion request, a global fence that starts the invalidation of stale translations, and a local fence that each hart runs for itself; the page counts as confidential only when the local fence has completed on every hart. The TSM-driver clears the page's field in the hosting domain's table and sets it in the confidential domain's table; the neighbouring page in the same 16-page range is untouched. From then on the host's access faults, the TSM may read and write, and an execute attempt faults because the field says read-write. The TSM later copies the TVM's payload into converted pages with a measured-pages call, extending the TVM's measurement, and maps demand-zero pages for memory the TVM touches later. Before a page goes back to the host, the TSM scrubs it.

CoVE's attestation is layered: the platform TCB (hardware root of trust and all M-mode firmware including the TSM-driver), the TSM, and the TVM each have their own measurements, and the evidence a TVM presents covers all three.

<Quiz id="q6" />

## The three designs side by side {#comparison}

| | SEV-SNP | TDX | CCA | CoVE |
|:--|:--|:--|:--|:--|
| Trusted software module | PSP firmware (separate processor) | TDX module in SEAM mode | RMM at Realm EL2 plus EL3 monitor | TSM in HS-mode plus TSM-driver in M-mode |
| Hardware ownership tag | RMP entry per page | TD-owner bit per cache line (hardware); PAMT per page (module software) | GPT entry (PAS) per granule | MPT entry (XWR) per page, per supervisor domain |
| Second-stage tables | hypervisor writes, RMP validates | TDX module writes the Secure EPT | RMM writes the RTTs | TSM writes the G-stage tables |
| Guest acceptance | [PVALIDATE](/confidential-vms-amd-sev#pvalidate) | TDCALL accept | RSI changes the page state | measured and demand-zero pages via the TSM |
| Integrity against host software | yes (RMP) | yes (owner bit) | yes (GPT) | yes (MPT) |
| Integrity against a physical writer | no | optional 28-bit MAC | no (encryption optional, separate extension) | platform-specific |
| Attestation signer | [PSP (VCEK)](/confidential-vms-amd-sev#snp-attestation) | SGX quoting enclave | RMM (Realm key) over a platform token | TSM and platform, layered |
| Status | shipping | shipping | Armv9-A, early hardware | draft (not ratified) |

Two patterns stand out. SEV-SNP is the only design whose per-page ownership record, the RMP, is read by the processor during the nested walk. TDX keeps its per-page record, the PAMT, in software inside the module and lets the memory controller check the TD-owner bit on every line, while CCA and CoVE place the check beside translation in a structure written only by the most privileged firmware. And only TDX's cryptographic-integrity mode detects a write on the DRAM bus, while none of the four detects replay of a whole line; the chapter on [counter trees](/counter-trees-and-sgx-mee) covers what replay protection costs and why these systems left it out.

<Quiz id="q7" />

## Attacking the interface: malicious interrupts {#interrupt-injection}

All four designs leave one thing with the hypervisor: it decides when the guest receives an interrupt and with which vector. In 2024, Schlüter, Sridhara, Kuhne, Bertschi and Shinde from ETH Zurich showed in two papers that this is enough to break into a confidential VM whose memory is perfectly protected.

**Heckler** (USENIX Security 2024) targets guest kernels on both SEV-SNP and TDX. The hypervisor injects an interrupt that it is allowed to inject, at a vector whose handler has a global side effect. Vector 128, the legacy `int 0x80` system-call entry, runs the guest kernel's 32-bit system-call handler, which returns its result in `rax`. If the injection lands while a user process is between a function call and the test of its return value, the process reads the handler's result instead of its own. The authors timed the injection on [page faults, which the hypervisor sees](/attacks-on-enclaves-controlled-channels#controlled-channel), and turned a failed password check in OpenSSH into a success, then escalated a shell to root through `sudo` the same way. On SEV-SNP the hypervisor can also inject the vectors of hardware exceptions, so the guest kernel delivers signals to user processes whose handlers then run at attacker-chosen moments; the authors used this to bias statistical computations. TDX is closed to that second form, because the hardware blocks external injection of vectors 0 to 30.

![Three bands. In the hypervisor band, the hypervisor sees a page fault and injects an interrupt with vector 128 just after the guest process has called its password-check function. In the guest kernel band, the legacy system-call handler runs, writes its result into rax and returns. In the user process band, the code after the call tests rax, finds the value the handler left and takes the branch for a successful login. A boxed list of defences below: filter the injectable vectors in hardware, make the kernel refuse an externally injected int 0x80, remove the 32-bit system-call path from confidential guests, and validate the input of the VC and VE handlers.](figures/interrupt-injection.svg)

*Figure 6. Heckler's `int 0x80` injection. The guest's memory is untouched; a register changes under a running process.*

**WeSee** (IEEE S&P 2024) targets the SEV-SNP guest's [`#VC` handler](/confidential-vms-amd-sev#sev-es), vector 29. That handler exists so that the guest can ask the hypervisor to emulate an instruction: it copies the registers the emulation needs into the shared communication block, exits, and copies results back. The hypervisor can inject vector 29 itself, and it also controls the exit-reason field the handler reads. Of the sixteen exit reasons the authors needed three, for `vmmcall` and for MMIO reads and writes, to make the handler skip instructions, read and write `rax`, and finally read and write arbitrary kernel memory, from which they leaked TLS session keys from a web server and injected code into the kernel.

The defences sit on both sides of the interface. SEV-SNP already offered **restricted injection** and **alternate injection**, modes in which the hypervisor can raise only one fixed vector and a trusted layer inside the guest decides what to deliver; cloud providers that used these modes were unaffected, but mainline Linux did not support them at disclosure. The guest-side fixes shipped as Linux patches: the TDX guest checks whether an `int 0x80` was externally injected and ignores it, SEV-SNP guests are advised to disable 32-bit emulation altogether, and the `#VC` handler validates what the hypervisor hands it.

These attacks leave the rest of the threat model untouched. A hypervisor still sees page faults, cache state and instruction timing, which is how Heckler knew when to inject, and no interrupt filter changes that; the series returns to those channels in the chapters on [controlled channels](/attacks-on-enclaves-controlled-channels#controlled-channel) and [single stepping](/single-stepping-enclaves-and-mcus).

<Quiz id="q8" />

## What an interviewer asks next {#next}

Two questions follow from this chapter. If a processor offered only PMP and no supervisor domains, which of CoVE's deployment models fits, and what does it give up? And why did TDX keep SGX in its TCB for attestation when it dropped SGX's counter tree for memory? The next chapter moves one layer down, to the [secure boot chain](/secure-boot-and-chains-of-trust#root-and-chain) that loads every module this chapter trusted: the TDX module, the EL3 monitor and the RMM, and the TSM-driver.

## Sources {#sources}

- P.-C. Cheng, W. Ozga, E. Valdez, S. Ahmed, Z. Gu, H. Jamjoom, H. Franke and J. Bottomley, "Intel TDX Demystified: A Top-Down Approach", ACM Computing Surveys 56(9), 2024.
- X. Li, X. Li, C. Dall, R. Gu, J. Nieh, Y. Sait and G. Stockwell, "Design and Verification of the Arm Confidential Compute Architecture", OSDI 2022, pages 465-484.
- Trusted Firmware-A documentation, "Realm Management Extension (RME)", and the RME header of the Arm Trusted Firmware source for the GPT descriptor and GPI encodings.
- S. Frost, T. Fossati, Y. Deshpande and G. Mandyam, "Arm's Confidential Compute Architecture Reference Attestation Token", IETF Internet-Draft, revision 05, November 2026.
- Linux kernel documentation, "Arm Confidential Compute Architecture", for the Realm IPA split and RIPAS states.
- RISC-V AP-TEE task group, "Confidential VM Extension (CoVE)" specification sources, and the RISC-V "Supervisor Domains Access Protection" specification, version 0.9 (frozen), December 2026.
- B. Schlüter, S. Sridhara, M. Kuhne, A. Bertschi and S. Shinde, "Heckler: Breaking Confidential VMs with Malicious Interrupts", USENIX Security 2024, pages 3459-3476.
- B. Schlüter, S. Sridhara, A. Bertschi and S. Shinde, "WeSee: Using Malicious #VC Interrupts to Break AMD SEV-SNP", IEEE Symposium on Security and Privacy 2024, pages 4220-4238.
