---
title: "The RISC-V Security Landscape: Extensions, Profiles and What Each Protects"
slug: "riscv-security-extensions-map"
date: "2026-12-23"
updated: "2026-12-23"
description: "A map of every security-relevant RISC-V extension: what it protects, which privilege level configures it and whether it is ratified. The chapter teaches the Zkt timing promise and pointer masking in full, probes the extensions on QEMU and ends with a checklist for reading any claim about an extension."
tags: [hardware-security, risc-v, isa-extensions, ratification, smepmp, zicfilp, zicfiss, zkt, pointer-masking, iopmp]
series: "Hardware Security"
series_order: 5
teaches: [hws-riscv-security-extension-list, hws-ratification-status-for-security, hws-zkt-data-independent-timing, hws-pointer-masking, hws-security-extension-checklist]
mentions: [isa-naming-convention, riscv-profiles, smepmp-note, extension-discovery]
prerequisites: [soc-anatomy-for-security, riscv-csrs-fence-i-and-the-extension-landscape]
merged_from: []
---

A paper states that its design "uses ePMP and IOPMP to isolate an enclave from DMA". Before you can judge the claim, you need to know what each name protects, which privilege level configures it, whether its specification is ratified or still a draft, and whether any processor, emulator or compiler implements it. On RISC-V these questions come up more often than on x86 or Arm, because the instruction set is a small base plus optional extensions, and security features arrive one extension at a time, each at its own stage in the standards process.

This chapter is the map that the rest of the series uses. It explains how an extension becomes a standard, groups every security-relevant extension by the protection goal it serves, and teaches the two that have no later chapter of their own: the Zkt promise of data-independent timing and pointer masking. It then shows where their switches live, probes them on QEMU, decodes an ISA string and ends with a checklist for judging any claim about an extension.

**Prerequisites:** [the SoC chapter](/soc-anatomy-for-security) for initiators, targets and who checks an access, and [the extension landscape chapter](/riscv-csrs-fence-i-and-the-extension-landscape) for [ISA strings](/riscv-csrs-fence-i-and-the-extension-landscape#isa-strings), [profiles](/riscv-csrs-fence-i-and-the-extension-landscape#profiles) and [run-time discovery](/riscv-csrs-fence-i-and-the-extension-landscape#discovery).

## From proposal to ratified standard {#stages}

A security argument is only as stable as the specification it rests on. A defence evaluated against a draft can stop working when the draft changes, and a feature that is still a proposal may never reach real hardware.

RISC-V International writes each specification in a task group and moves it through named phases. In Development anything may change. In Stabilization changes become incremental. In Freeze changes are highly unlikely and need a high threshold. Ratification-Ready means the review is finished and the document waits for approval, which the Technical Steering Committee gives before the Board of Directors confirms it. Older documents call the same ladder Draft, Stable, Frozen and Ratified. Only the last step forbids change: a ratified extension is never revised, and a later fix becomes a new extension with a new name.

Two consequences matter for security work.

- **A frozen specification is still a draft.** Supervisor Domains reached Freeze as version 0.9 in November 2026; a critical issue can still change it before ratification. IOPMP, which protects memory from devices that initiate their own bus transactions, is one step earlier: version 0.9 appeared on 8 December 2026 as a pre-release that is not frozen until a vote completes. A result built on either is a result about that version.
- **A ratified name fixes the behaviour.** Smepmp 1.0 means the same table of rules in every paper. Earlier papers call the extension ePMP and may describe a draft whose details differ, so their tables need checking against the ratified one.

Security work in the standards body is coordinated by the Security Horizontal Committee. During 2025 it took in the control-flow integrity group and the work on microarchitectural side channels, and its task groups include speculation barriers and memory tagging, neither of which had produced a ratified extension by December 2026.

Ratified extensions reach software through the two ISA manuals, which list each module with its version, and through profiles, which bundle extensions into targets that a whole class of processors must meet. RVA22U64 made Zkt mandatory. RVA23U64 adds Zvkt and Supm (pointer masking for user code) and lists Zicfilp and Zicfiss as options. RVA23S64 adds Ssnpm and the hypervisor extension H. Profiles describe user and supervisor mode only, so machine-level extensions such as Smepmp and system-level ones such as IOPMP never appear in them; a platform specification or the vendor's documentation must say whether a chip has them.

![A timeline from 2021 to 2026 with the ratification dates of the security-relevant extensions. November 2021: Smepmp, scalar cryptography (Zkn, Zks, Zkr, Zkt), the hypervisor extension H, Smstateen and Sstc. September 2023: vector cryptography (Zvk) with Zvkt. March 2024: Zimop and Zcmop. June 2024: Zicfilp and Zicfiss. October 2024: pointer masking and the RVA23 profiles. August 2026: Sspmp. A separate box lists the work that was not ratified in December 2026: IOPMP (pre-release 0.9), RISC-V Worlds, Supervisor Domains, CoVE and CoVE-IO, CHERI and memory tagging; CHERIoT 1.0 is a released specification outside RISC-V International.](figures/timeline.svg)

*Figure 1. Ratification dates of the security-relevant extensions, and the work still in progress in December 2026.*

<Quiz id="q1" />

## The map by protection goal {#map}

Figure 2 sorts the extensions by what they protect. Isolation extensions decide who may touch which memory. Control-flow extensions decide where a jump or a return may go. Memory-safety extensions make room for, or enforce, metadata on pointers. Cryptographic extensions make secret-dependent work fast and give it a timing contract. Confidential-computing specifications combine isolation and attestation so that a virtual machine can run without trusting the hypervisor.

![Five groups of extensions, each a box. Isolation: PMP, Smepmp, Sspmp, H, Smstateen, IOPMP, RISC-V Worlds. Control flow: Zicfilp, Zicfiss, with Zimop as the encoding they rely on. Memory safety: pointer masking (Ssnpm, Smnpm, Smmpm, Supm), CHERI, CHERIoT, memory tagging. Cryptography: Zkn, Zks, Zkr, Zkt, Zvk, Zvkt. Confidential computing: Supervisor Domains and CoVE. Each name is marked ratified, not ratified, or specified outside RISC-V International.](figures/ext-map.svg)

*Figure 2. The security-relevant extensions grouped by protection goal. Filled marks are ratified.*

The table adds the privilege level that configures each extension and its state in December 2026, and links each name to the chapter that teaches it.

| Extension | Protects | Configured in | State |
|---|---|---|---|
| [PMP](/pmp-as-a-security-boundary) | physical memory, per hart | M | ratified (Machine ISA) |
| [Smepmp](/smepmp-machine-mode-lockdown) | S/U memory from M-mode | M | ratified Nov 2021 |
| [Sspmp](/isolation-primitives-mpu-pmp-mmu) | memory, PMP-style, under an S-mode kernel | S | ratified Aug 2026 |
| [H](/two-stage-translation) | guest physical memory | HS (M enables) | ratified Nov 2021 |
| Smstateen | extension state between contexts | M, HS | ratified Nov 2021 |
| [IOPMP](/iopmp-protection-for-bus-initiators) | memory from DMA and other initiators | system | pre-release 0.9 |
| [Worlds](/worldguard-and-world-ids) | memory and devices, per world | M | in development (Dec 2026) |
| Supervisor Domains | memory per supervisor domain | M | frozen v0.9 (Nov 2026) |
| [Zicfilp](/riscv-zicfilp-landing-pads) | indirect jumps and calls | M, S | ratified Jun 2024 |
| [Zicfiss](/riscv-zicfiss-shadow-stacks) | returns | M, S | ratified Jun 2024 |
| [Pointer masking](#pointer-masking) | room for pointer tags | M, S | ratified Oct 2024 |
| [CHERI](/cheri-capabilities) | pointers as bounded capabilities | all | stable (Dec 2026) |
| [CHERIoT](/cheriot-for-microcontrollers) | capabilities on microcontrollers | all | outside RISC-V International |
| [Zkn, Zks](/crypto-instructions-and-accelerators) | AES, SHA-2, SM4, SM3 | user code | ratified Nov 2021 |
| [Zkr](/true-random-number-generators) | entropy source | M grants | ratified Nov 2021 |
| [Zkt](#zkt) | timing of listed instructions | a promise | ratified Nov 2021 |
| Zvk | vector AES, SHA-2, GHASH, SM4, SM3 | user code | ratified Sep 2023 |
| [CoVE](/confidential-vms-tdx-cca-cove) | confidential virtual machines | firmware | in development (Dec 2026) |

A 2026 review by Wang and co-authors of runtime security on RISC-V IoT devices (Computers & Security) sorts attacks that exploit program bugs into four kinds and pairs each with a defence strategy. Placing the standard extensions in that taxonomy, with side channels added as a fifth row, shows where the standard has gaps.

| Attack | Defence strategy | Standard RISC-V mechanism |
|---|---|---|
| code corruption | code integrity | PMP or page permissions that never allow write and execute together; Smepmp for M-mode |
| control-flow hijack | control-flow integrity | Zicfilp, Zicfiss |
| data-oriented attack | data-flow integrity | none ratified; CHERI, and tag checks built on pointer masking |
| information leak | confidentiality | PMP, Sspmp, IOPMP, Worlds, Supervisor Domains, CoVE |
| side channel | masking, randomisation, detection | Zkt and Zvkt, Zkr for masks; no ratified speculation barrier |

Code integrity, control-flow integrity and isolation have ratified extensions. Data-flow integrity and side channels rely on drafts or on designs outside the standard, which later parts of this series treat as research.

## Isolation: who may touch which memory {#isolation}

Isolation extensions differ in two ways: which privilege level writes the rules, and where the check happens. Some checks run inside the hart on every load, store and fetch; others run on the bus, outside any hart (Figure 3).

**PMP** is part of the ratified machine-level architecture. A hart implements 0, 16 or 64 PMP entries, but any entry may be hardwired to zero, so a core can offer fewer usable entries (8 is common). Each entry is a physical region with read, write and execute rights that M-mode sets, and the hart checks S-mode and U-mode accesses against them, as [the PMP chapter](/riscv-pmp) shows. Plain PMP cannot restrict M-mode without locking an entry for every mode, a limit [the note on Smepmp](/riscv-pmp#lock) describes.

**Smepmp** removes that limit. It adds the `mseccfg` register with three bits: MML (machine-mode lockdown) gives the L bit a new meaning so that M-mode loses access to S/U regions, MMWP turns PMP into an allow list for M-mode, and RLB lets boot code edit locked entries. It was ratified in November 2021, and early papers call it ePMP.

**Sspmp** gives an S-mode kernel its own PMP-style table, so that an operating system without page tables can isolate its U-mode tasks while M-mode's PMP still constrains the kernel. It was ratified in August 2026.

**The hypervisor extension H** adds a second stage of address translation, so a hypervisor controls which physical memory a guest's "physical" addresses reach ([two-stage translation](/two-stage-translation)). **Smstateen** lets M-mode and a hypervisor deny lower modes access to extension state that they do not save and restore on a context switch; its stated purpose is to close covert channels through such state between threads or guests.

Three mechanisms work outside the hart, at system level.

- **IOPMP** checks every bus transaction from initiators such as DMA engines, [which PMP never sees](/soc-anatomy-for-security#dma). Each transaction carries a requester ID, a table maps the ID to memory domains, and each domain owns a range of entries checked in priority order.
- **RISC-V Worlds** grew out of SiFive's WorldGuard proposal. Every initiator tags its transactions with a world ID; on a hart, M-mode sets the ID through CSRs such as `mwid` and `mlwid`, and targets accept or refuse a transaction by its world ID.
- **Supervisor Domains** (the extensions Smsd and Smmpt, earlier drafted as Smmtt) let an M-mode root security manager assign physical pages to supervisor domains through memory protection tables (MPT), so that one operating system or hypervisor cannot read another domain's memory. CoVE builds on them.

![The privilege levels of a hart as stacked rows, U, S, HS and M, with the system bus below. U-mode uses landing pads, shadow-stack instructions, cryptographic instructions and the seed CSR when allowed. S-mode configures senvcfg (landing pads, shadow stacks and pointer masking for U-mode), page tables with shadow-stack pages, and Sspmp. HS-mode configures henvcfg and the second translation stage. M-mode configures mseccfg (Smepmp, Zkr access, M-mode landing pads, M-mode pointer masking), menvcfg, PMP, the world-ID CSRs and the supervisor-domain tables. On the bus: the IOPMP between DMA initiators and the interconnect, and world-ID filtering at the targets.](figures/placement.svg)

*Figure 3. Where each mechanism is configured, and where the check happens.*

## Control flow: landing pads and shadow stacks {#cfi}

Code-reuse attacks build a malicious computation out of instructions that are already in the program. Return-oriented programming (ROP) overwrites saved return addresses so that each return lands on a short gadget; jump- and call-oriented programming do the same through indirect jumps and calls. [The code-reuse chapter](/code-reuse-attacks-and-their-defences) tells the history. RISC-V has no call or return opcode, so the CFI extensions read the registers: a return is a `jalr` with `rd = x0` and `rs1` a link register (`x1` or `x5`), and an indirect jump or call is a `jalr` through any other register.

**Zicfilp** protects forward edges. The compiler places an `lpad` instruction at every valid target of an indirect jump or call. After an indirect `jalr` whose source register is not `x1`, `x5` or `x7` (`x1` and `x5` mark returns, which Zicfiss guards, and `x7` marks a software-guarded jump, such as a bounds-checked jump table, whose target the compiler has already checked), the hart sets its expected-landing-pad state, and the next instruction must be a 4-byte-aligned `lpad`. Anything else raises a software-check exception, cause 18, with code 2 ("landing pad fault") in the trap value register. An `lpad` may carry a 20-bit label that must match bits 31:12 of `x7`, so call sites can be restricted to functions of the right type. The instruction is encoded as `auipc x0, label`, a hint that older cores execute as a no-op, so one binary runs everywhere. It is enabled per mode by `mseccfg.MLPE`, `menvcfg.LPE` and `senvcfg.LPE`.

**Zicfiss** protects backward edges. A function pushes its return address on a shadow stack with `sspush x1` and, before returning, `sspopchk x1` compares the copy with `x1`; a mismatch raises the same software-check exception with code 3. The shadow-stack pointer is the CSR `ssp`, number `0x011`. Shadow-stack pages use the page-table encoding R = 0, W = 1, X = 0, which was reserved before, and ordinary stores to them fault, so a buffer overflow cannot rewrite the copies. `sspush`, `sspopchk` and `ssrdp` reuse encodings of Zimop, whose 32 `mop.r.n` and 8 `mop.rr.n` instructions write zero to `rd` on a core that gives them no other meaning; `ssamoswap` has no such fallback. Zicfiss needs S-mode, cannot be enabled in M-mode, and is switched on by `menvcfg.SSE` and `senvcfg.SSE`. An extension for M-mode and M/U-only cores (Smcfiss) was still in development in December 2026.

A ROP chain that ends each gadget with a return is stopped by Zicfiss, because the first corrupted return address differs from its shadow copy. Zicfilp stops jumps through corrupted function pointers into the middle of functions, but a function pointer overwritten with the address of another valid landing pad, with a matching label, still passes.

<Quiz id="q2" />

## Pointer masking {#pointer-masking}

Memory-safety tools such as HWASan store a small tag in the unused upper bits of each pointer and compare it with a tag kept for the memory it points to. On a 64-bit machine with Sv39 or Sv48 paging, those upper bits must normally be a copy of the highest address bit, so without hardware help every load and store needs an extra instruction to strip the tag. Pointer masking, ratified in October 2024, makes the hardware ignore the tag.

When pointer masking is on for a privilege mode, the hart ignores the upper PMLEN bits of the effective address of every explicit load, store and atomic operation. The standard defines PMLEN = 7 and PMLEN = 16 on RV64 (the address then keeps 57 or 48 bits) and nothing on RV32. A 2-bit WARL field PMM selects the setting: 0 is off, 1 is reserved, 2 is PMLEN = 7 and 3 is PMLEN = 16. Each extension adds one such field for one privilege mode.

- **Smmpm** adds `mseccfg.PMM`, for M-mode itself.
- **Smnpm** adds `menvcfg.PMM`, for the next lower mode (S-mode, or U-mode on a core without S-mode).
- **Ssnpm** adds `senvcfg.PMM`, for U-mode, and `henvcfg.PMM` for guests under H.
- **Supm** and **Sspm** only say that the execution environment offers pointer masking to user or supervisor code; profiles use these names.

"Ignore" has two forms. For a virtual address the hardware replaces the top PMLEN bits with copies of bit 63 − PMLEN, so the result is a valid sign-extended address. For a physical address, in M-mode or with translation off, it replaces them with zeros. The program applies both forms with PMLEN = 7 to a pointer carrying the tag 0x2A in bits 63 to 57, and to the example pointer from the specification.

```python title="pmask.py"
# Pointer masking on RV64: the "ignore" step that turns a tagged pointer
# into the address a load or store really uses.
def ignore(addr, pmlen, virtual):
    keep = 64 - pmlen                             # address bits that stay
    low = addr & ((1 << keep) - 1)                # drop the top PMLEN bits
    if virtual and (low >> (keep - 1)) & 1:       # virtual: copy bit 63 - PMLEN
        low |= ((1 << pmlen) - 1) << keep         #   into the top bits
    return low                                    # physical: top bits are 0

tagged = (0x2A << 57) | 0x8000_1000               # tag 0x2A in bits 63..57
for addr in (tagged, 0xABFF_FFFF_1234_5678):
    print(f"pointer  {addr:#021_x}")
    print(f"virtual  {ignore(addr, 7, True):#021_x}")
    print(f"physical {ignore(addr, 7, False):#021_x}")
```

```text id="pmask-out"
pointer  0x5400_0000_8000_1000
virtual  0x0000_0000_8000_1000
physical 0x0000_0000_8000_1000
pointer  0xabff_ffff_1234_5678
virtual  0xffff_ffff_1234_5678
physical 0x01ff_ffff_1234_5678
```

The tag 0x2A shifted left by 57 places becomes 0x54 in the top byte. Bit 56 of the first pointer is 0, so both forms give the untagged address. Bit 56 of the second pointer is 1, so the virtual form fills the top seven bits with ones while the physical form fills them with zeros.

Pointer masking applies only to explicit data accesses by the hart. Instruction fetches, page-table walks and accesses by devices and the IOMMU use addresses unchanged, and writing a tagged address into a CSR does not strip the tag, so a driver must untag an address before handing it to a DMA engine. Pointer masking performs no checks of its own. It is the enabler: a software tool such as HWASan or a future hardware tag-checking extension, which the memory-tagging task group is writing, does the checking. It also creates aliases, since with PMLEN = 7 there are 2^7 = 128 pointer values for each address, so code that compares pointers for equality or checks whether an address is a user address must look at the masked value.

<Quiz id="q3" />

## Cryptography, entropy and the Zkt promise {#crypto}

The scalar cryptography extensions, ratified in November 2021, put block-cipher and hash steps into single instructions. Zkn is the NIST suite: Zkne and Zknd for AES encryption and decryption, Zknh for SHA-2, and the bit-manipulation helpers Zbkb, Zbkc (carry-less multiply) and Zbkx (crossbar permutation). Zks is the Chinese ShangMi suite: Zksed for SM4 and Zksh for SM3, with the same helpers. Zk is shorthand for Zkn, Zkr and Zkt together. The vector cryptography extensions (Zvk), ratified in September 2023, do the same on vector registers: Zvkned for AES, Zvknha and Zvknhb for SHA-2, Zvkg for the GHASH step of GCM, Zvksed and Zvksh for SM4 and SM3, and Zvkt for their timing. [The crypto-instructions chapter](/crypto-instructions-and-accelerators) teaches the instructions themselves.

**Zkr** defines the `seed` CSR, number `0x015`, a raw entropy source meant to seed a deterministic random bit generator. Bits 31:30 hold the state OPST: 0 for BIST (a self-test is running), 1 for WAIT, 2 for ES16 (bits 15:0 hold 16 fresh bits) and 3 for DEAD (the source has failed). A read has a side effect, since it wipes the bits it returns so that no two reads see the same entropy; it must therefore use `csrrw`, and the read-only forms of the CSR instructions raise an illegal-instruction exception. Only M-mode may read `seed` until it sets `mseccfg.USEED` or `mseccfg.SSEED` for U-mode or S-mode. [The TRNG chapter](/true-random-number-generators) covers health tests and conditioning.

### The Zkt promise {#zkt}

Constant-time cryptographic code avoids branches and memory addresses that depend on secrets, but it still assumes that an `add` or a `mul` takes the same time whatever the operand values are. Zkt turns that assumption into a promise. An implementation that claims Zkt guarantees that the latency of each listed instruction does not depend on the data in its source registers.

The list covers:

- the base integer arithmetic, logic, shift and set-less-than instructions, `lui` and `auipc`, and their RV64 word forms;
- `mul`, `mulh`, `mulhsu`, `mulhu` and `mulw`;
- the compressed forms of these instructions;
- every scalar cryptography instruction;
- the bit-manipulation subset used by cryptography: rotations, `andn`, `orn`, `xnor`, `pack` and `packh` (and `packw`), `brev8`, `rev8`, `zip` and `unzip`, carry-less multiplies and the crossbar permutations.

Loads, stores and conditional branches are excluded, because their timing depends on an address or a condition, and so are division and remainder, floating point, the CSR and `fence.i` instructions, and the hint forms of the listed instructions. Zkt adds no instruction and no CSR. A core may implement only some listed instructions; each one it does implement must have data-independent latency. Software cannot probe the promise; it learns it from the ISA string, the device tree or a profile, and RVA22U64 made it mandatory for application processors.

The specification also states what Zkt does not cover. Leakage through caches, through speculative execution and through power or electromagnetic emanation is out of its scope, and a core with value prediction or other data-dependent optimisations needs more than Zkt. A Zkt core therefore makes the instruction-level timing of a carefully written cipher predictable, and nothing more. [Constant-time programming](/constant-time-programming) builds on it.

**Problem.** A Zkt core runs four fragments in which `t1` holds a secret key byte. Which ones does Zkt promise to run in data-independent time?

1. `xor t2, t1, t3` followed by `and t2, t2, t4`
2. `add t5, a0, t1` followed by `lbu t2, 0(t5)`, a table lookup indexed by the key
3. `divu t2, t3, t1`
4. `mul t2, t1, t1`

> [!SOLUTION] Show solution
>
> 1. `xor` and `and` are base logic instructions on the Zkt list: covered.
> 2. The `add` is covered, but the load is excluded. Its address depends on the secret, so which cache line it touches leaks the key; this is the leak of the AES T-table attacks.
> 3. Division is excluded. Many dividers stop early for small quotients, so the latency can reveal `t1`.
> 4. `mul` is on the list: covered.
>
> Fragments 1 and 4 are covered. Fragment 2 is the classic cache leak, and fragment 3 is a timing leak in the instruction itself.

<Quiz id="q4" />

## Confidential computing and capabilities {#cove-cheri}

**CoVE** (Confidential VM Extension) is a non-ISA specification of the AP-TEE task group. It defines the interface between a hypervisor, the confidential guests (TEE virtual machines) and a TEE security manager that runs in its own supervisor domain, so that the hypervisor can schedule a guest without reading its memory, and a remote party can check the guest's measurements. It relies on Supervisor Domains for isolation and on the IOMMU work for devices (CoVE-IO). The 2025 annual report of RISC-V International said both had completed internal reviews and were moving towards freeze; neither was ratified in December 2026. Research systems such as Keystone get enclaves today from plain PMP and an M-mode monitor, as [the RISC-V enclaves chapter](/riscv-enclaves-keystone-and-penglai) shows.

**CHERI** replaces pointers with capabilities: an address together with bounds, permissions and a validity tag that the hardware keeps outside normal memory, so a program cannot forge a pointer or move one outside its object. The RISC-V CHERI task group specifies it as new bases, RV32Y and RV64Y, with a hybrid extension Zyhybrid for running unchanged code; in December 2026 the specification was in the Stable stage, short of ratification. **CHERIoT** is a separate CHERI specification for small embedded cores, released as version 1.0 in 2025 by the CHERIoT project outside RISC-V International's process. It is implemented, for example in CHERIoT-Ibex, a derivative of [the Ibex core](/open-riscv-cores-for-security-research#ibex), but it is not a RISC-V standard extension. These are the most complete memory-safety designs on RISC-V and get [two](/cheri-capabilities) [chapters](/cheriot-for-microcontrollers) of their own.

## Extensions that help an attacker {#attacker-side}

Some ordinary extensions matter to security because an attacker can use them. The counters `cycle` and `time` (Zicntr) and the hardware performance counters (Zihpm) are the clocks of every timing attack; `mcounteren` and `scounteren` decide whether lower modes may read them, as [the timing chapter](/timing-as-a-signal-and-cycle-counters#reading-time) explains. Zicbom's `cbo.flush` [evicts a cache line from user code](/caches-for-attackers#flush), the role `clflush` plays in Flush+Reload on x86; the CBCFE bits of `menvcfg` and `senvcfg` decide whether lower modes may execute it. Sstc gives S-mode its own timer-compare register, so an operating system can cheaply deliver a timer interrupt after very few instructions, which is how a malicious OS single-steps a protected program in [controlled-channel attacks](/attacks-on-enclaves-controlled-channels). A security review therefore lists these switches next to the protective ones.

## The switches: mseccfg, menvcfg and senvcfg {#switches}

Most of these extensions are switched on through three registers (Figure 4). `mseccfg` (machine security configuration, CSR number `0x747`) collects the machine-level security switches of four extensions. `menvcfg` and `senvcfg` (environment configuration) hold enables that M-mode sets for the next lower mode and S-mode sets for U-mode.

![Three 64-bit registers drawn as rows of fields. mseccfg: MML bit 0, MMWP bit 1 and RLB bit 2 from Smepmp; USEED bit 8 and SSEED bit 9 from Zkr; MLPE bit 10 from Zicfilp; PMM bits 33 and 32 from Smmpm. menvcfg: LPE bit 2 from Zicfilp, SSE bit 3 from Zicfiss, PMM bits 33 and 32 from Smnpm. senvcfg: LPE bit 2, SSE bit 3 and PMM bits 33 and 32 from Ssnpm. Unlabelled bits are reserved or belong to other extensions.](figures/switches.svg)

*Figure 4. The security fields of mseccfg, menvcfg and senvcfg, and the extension that owns each.*

**Problem.** After boot, firmware leaves `mseccfg` = `0x2_0000_0503`. Which fields are set, and what do they say about the extensions this hart has and how they are configured?

> [!SOLUTION] Show solution
>
> 1. The low 32 bits are 0x503, in binary `101 0000 0011`: bits 0, 1, 8 and 10 are 1, and bits 2 and 9 are 0.
> 2. The high part 0x2 is bit 33, so PMM (bits 33:32) is 2.
> 3. MML = 1 and MMWP = 1: Smepmp lockdown is on, and M-mode accesses that match no PMP entry are denied. RLB = 0, so locked entries can no longer be edited.
> 4. USEED = 1 and SSEED = 0: U-mode code may read the `seed` CSR, S-mode may not.
> 5. MLPE = 1: landing pads are enforced in M-mode as well.
> 6. PMM = 2: M-mode ignores the top 7 bits of its data addresses.
>
> The value shows that the hart has Smepmp, Zkr, Zicfilp and Smmpm, since each field reads back as 1 only when its extension exists.

The last step of that solution is also a way to discover extensions. Most of these fields are WARL: a hart without the extension keeps them at 0. `mseccfg` itself is optional: a hart without any of the four extensions may omit it, and then, as on QEMU, reading it raises an illegal-instruction exception; a hart that keeps it simply reads 0 in every field. The program below, running in M-mode on QEMU, sets each field, reads it back and clears it again. Its trap handler records an exception and skips the instruction.

```asm id="probe-core"
        .macro probe csr, mask, label   # set, read back, clear
        li   s11, 0                     # the trap handler sets s11
        li   t0, \mask
        li   t1, 0
        csrs \csr, t0
        csrr t1, \csr
        csrc \csr, t0
        and  t1, t1, t0
        la   a0, \label
        call verdict
        .endm
        probe MSECCFG, 1 << 2, l_rlb    # Smepmp: RLB
        probe MSECCFG, 1 << 8, l_useed  # Zkr: USEED
        probe MSECCFG, 1 << 10, l_mlpe  # Zicfilp: MLPE
        probe MENVCFG, 1 << 2, l_lpe    # Zicfilp: LPE for S mode
        probe MENVCFG, 1 << 3, l_sse    # Zicfiss: SSE for S mode
        probe MSECCFG, 2 << 32, l_mpmm  # Smmpm: PMM = 2 (PMLEN 7)
        probe MENVCFG, 2 << 32, l_npmm  # Smnpm
        probe SENVCFG, 2 << 32, l_spmm  # Ssnpm
        call seed                       # Zkr: the seed CSR itself
```

With the extensions switched on by name (QEMU's `-cpu rv64,smepmp=true,zkr=true,...`) every field sticks, and `seed` reports ES16:

```text id="probe-sec-out"
misa letters:          ACDFHIMSU
Smepmp  mseccfg.RLB    sticks
Zkr     mseccfg.USEED  sticks
Zicfilp mseccfg.MLPE   sticks
Zicfilp menvcfg.LPE    sticks
Zicfiss menvcfg.SSE    sticks
Smmpm   mseccfg.PMM    sticks
Smnpm   menvcfg.PMM    sticks
Ssnpm   senvcfg.PMM    sticks
Zkr     seed OPST      ES16
```

On QEMU's generic `rv64` CPU the same binary prints:

```text id="probe-rv64-out"
misa letters:          ACDFHIMSU
Smepmp  mseccfg.RLB    traps
Zkr     mseccfg.USEED  traps
Zicfilp mseccfg.MLPE   traps
Zicfilp menvcfg.LPE    reads 0
Zicfiss menvcfg.SSE    reads 0
Smmpm   mseccfg.PMM    traps
Smnpm   menvcfg.PMM    reads 0
Ssnpm   senvcfg.PMM    reads 0
Zkr     seed OPST      traps
```

The two answers differ in kind. `mseccfg` and `seed` do not exist on the generic CPU, so the accesses trap. `menvcfg` and `senvcfg` belong to the privileged architecture itself and exist on any hart with S-mode, so the fields read back 0. `misa` is the same in both runs, because it has a bit only for single-letter extensions. Zkt has no line, since it adds no state to probe; QEMU accepts `zkt=true`, but an emulator's timing says nothing about a chip's.

The probe avoids MML and MMWP, which are sticky: once set, they stay set until reset, and MML would at once stop M-mode from running code that no locked entry covers. RLB is safe here only because no PMP entry is locked yet. Firmware therefore learns about Smepmp from the platform description, and the specification expects the boot ROM to set MML or MMWP early.

<details><summary>Full program</summary>

```asm title="probe.S"
# Ask a QEMU hart, in M mode, which security extensions it implements.
# Each probe sets one CSR field, reads the CSR back and clears the field
# again. A field that keeps its value is implemented ("sticks"), a field
# that reads back 0 is not ("reads 0"), and a CSR that does not exist
# raises an illegal-instruction exception ("traps").
        .equ UART, 0x10000000
        .equ MISA, 0x301
        .equ MENVCFG, 0x30a
        .equ SENVCFG, 0x10a
        .equ MSECCFG, 0x747
        .equ SEED, 0x015

        .macro probe csr, mask, label   # set, read back, clear
        li   s11, 0                     # the trap handler sets s11
        li   t0, \mask
        li   t1, 0
        csrs \csr, t0
        csrr t1, \csr
        csrc \csr, t0
        and  t1, t1, t0
        la   a0, \label
        call verdict
        .endm

        .option norvc
        .section .text.init
        .globl _start
_start:
        la   t0, trap
        csrw mtvec, t0
        call letters                    # misa as letters
        probe MSECCFG, 1 << 2, l_rlb    # Smepmp: RLB
        probe MSECCFG, 1 << 8, l_useed  # Zkr: USEED
        probe MSECCFG, 1 << 10, l_mlpe  # Zicfilp: MLPE
        probe MENVCFG, 1 << 2, l_lpe    # Zicfilp: LPE for S mode
        probe MENVCFG, 1 << 3, l_sse    # Zicfiss: SSE for S mode
        probe MSECCFG, 2 << 32, l_mpmm  # Smmpm: PMM = 2 (PMLEN 7)
        probe MENVCFG, 2 << 32, l_npmm  # Smnpm
        probe SENVCFG, 2 << 32, l_spmm  # Ssnpm
        call seed                       # Zkr: the seed CSR itself
        j    pass

verdict:                                # a0 = label, t0 = mask, t1 = value read
        mv   s10, ra
        call puts
        la   a0, r_trap
        bnez s11, 1f
        la   a0, r_zero
        bne  t1, t0, 1f
        la   a0, r_stick
1:      call puts
        mv   ra, s10
        ret

seed:                                   # csrrw is the only legal way to read seed
        mv   s10, ra
        li   s11, 0
        li   t1, 0
        csrrw t1, SEED, zero
        la   a0, l_seed
        call puts
        la   a0, r_trap
        bnez s11, 1f
        srli t1, t1, 30                 # OPST, bits 31:30
        andi t1, t1, 3
        la   a0, opst
        slli t1, t1, 3                  # 8 bytes per name
        add  a0, a0, t1
1:      call puts
        mv   ra, s10
        ret

letters:                                # print "misa: " and one letter per set bit
        mv   s10, ra
        la   a0, l_misa
        call puts
        csrr s0, MISA
        li   s1, 0
        li   t2, UART
2:      srl  t0, s0, s1
        andi t0, t0, 1
        beqz t0, 3f
        addi t1, s1, 'A'
        sb   t1, 0(t2)
3:      addi s1, s1, 1
        li   t0, 26
        blt  s1, t0, 2b
        li   t1, '\n'
        sb   t1, 0(t2)
        mv   ra, s10
        ret

puts:                                   # print the string at a0
        li   t2, UART
1:      lbu  t3, 0(a0)
        beqz t3, 2f
        sb   t3, 0(t2)
        addi a0, a0, 1
        j    1b
2:      ret

        .balign 4
trap:   li   s11, 1                     # note the trap, skip the instruction
        csrr t3, mepc
        addi t3, t3, 4
        csrw mepc, t3
        mret

        .include "exit.S"

        .section .rodata
l_misa:  .asciz "misa letters:          "
l_rlb:   .asciz "Smepmp  mseccfg.RLB    "
l_useed: .asciz "Zkr     mseccfg.USEED  "
l_mlpe:  .asciz "Zicfilp mseccfg.MLPE   "
l_lpe:   .asciz "Zicfilp menvcfg.LPE    "
l_sse:   .asciz "Zicfiss menvcfg.SSE    "
l_mpmm:  .asciz "Smmpm   mseccfg.PMM    "
l_npmm:  .asciz "Smnpm   menvcfg.PMM    "
l_spmm:  .asciz "Ssnpm   senvcfg.PMM    "
l_seed:  .asciz "Zkr     seed OPST      "
r_stick: .asciz "sticks\n"
r_zero:  .asciz "reads 0\n"
r_trap:  .asciz "traps\n"
        .balign 8
opst:    .asciz "BIST\n\0\0"
         .asciz "WAIT\n\0\0"
         .asciz "ES16\n\0\0"
         .asciz "DEAD\n\0\0"
```

The program runs on QEMU's `virt` machine without firmware; `exit.S` powers the machine off through QEMU's test device.

</details>

<Quiz id="q5" />

## Reading an ISA string with security extensions {#isa-string}

Papers and data sheets describe what a core implements by its ISA string. [The extension landscape chapter](/riscv-csrs-fence-i-and-the-extension-landscape#isa-strings) gives the naming rules; Figure 5 applies them to `rv64gc_zicfilp_zicfiss_zkt_smepmp`.

![The string rv64gc_zicfilp_zicfiss_zkt_smepmp split into parts. rv64: 64-bit base. g: I, M, A, F, D with Zicsr and Zifencei. c: compressed instructions. zicfilp and zicfiss: Z extensions of category I, in alphabetical order. zkt: a Z extension of category K, which comes after I. smepmp: a machine-level extension, which comes after all Z extensions. Below, the extensions the string implies: Zicfiss brings Zimop and needs Zicsr; Zcmop would add the compressed shadow-stack instructions but is not implied.](figures/isa-string.svg)

*Figure 5. Decoding an ISA string with security extensions.*

1. `rv64` is the 64-bit base, `g` stands for I, M, A, F and D with Zicsr and Zifencei, and `c` adds compressed instructions.
2. The Z extensions follow, ordered first by the category letter after the Z, in the order I, M, A, F, D, Q, L, C, B, K, J, T, P, V, H, and then alphabetically. `zicfilp` and `zicfiss` belong to I and sort as "l" before "s"; `zkt` belongs to K and comes after them.
3. Supervisor-level (`ss`, `sv`) and machine-level (`sm`) extensions come after all Z extensions, so `smepmp` is last.
4. The string implies more than it names. Zicfiss depends on Zimop, which a toolchain adds; the compressed forms `c.sspush` and `c.sspopchk` need Zcmop, which this string does not name.
5. The string promises nothing about what is enabled. Landing pads and shadow stacks stay off until software sets LPE and SSE, and Smepmp does nothing until M-mode sets MML or MMWP.

> [!REALRUN] On a real machine
> GCC 15, the Linux cross compiler, accepts all four strings below and prints the extensions it derives from each, beyond those that `rv64gc` already implies:
>
> ```text id="gcc-out"
> gcc 15
> -march=rv64gc_zkt
>   adds: zkt
> -march=rv64gc_zkn_zkr
>   adds: zbkb zbkc zbkx zkn zknd zkne zknh zkr
> -march=rv64gc_smepmp
>   adds: smepmp
> -march=rv64gc_zicfilp_zicfiss_zkt_smepmp
>   adds: zicfilp zicfiss zimop zkt smepmp
> ```
>
> Zkn expands to its six parts and Zicfiss brings Zimop. Older compilers refuse `zicfilp` and `zicfiss` with an error, which is one more reason to state the toolchain in an experiment.

## Checking a claim about an extension {#checklist}

Work through these questions, in order, for every extension that a paper, a datasheet or a design review relies on.

1. **Which document and which version?** A release of the manual (such as 20250508) and the version of a module (Smepmp 1.0) are different numbers. Names such as ePMP, sPMP or WorldGuard point to drafts or vendor proposals that preceded the standard name.
2. **Which stage, on which date?** Check the ratified-extensions list. Frozen, pre-release and "under review" are not ratified, and results built on them bind to that version.
3. **Which privilege modes?** Zicfiss cannot be enabled in M-mode, the Smepmp rules differ for M-mode and S/U-mode, and pointer masking is configured separately for each mode.
4. **Implemented where?** A claim may rest on silicon, on an open core, on QEMU (a `-cpu` property) or on a compiler (`-march`). WARL fields may be hardwired: Smepmp allows RLB to be fixed at 0, and a hart may support only some PMLEN values.
5. **Standard or custom?** A name that starts with X, or an instruction in the custom encoding space, belongs to its vendor or author and carries no standard guarantee.
6. **What does it leave uncovered?** Zkt says nothing about caches or power, pointer masking checks nothing, and PMP does not see DMA.

**Problem.** Apply the checklist to the opening claim: "we use ePMP and IOPMP to isolate an enclave from DMA".

> [!SOLUTION] Show solution
>
> 1. ePMP is the early name of Smepmp. Ask which draft the authors implemented; if it was not Smepmp 1.0, compare their rule table with the ratified one.
> 2. Smepmp was ratified in November 2021. IOPMP was a pre-release (version 0.9, December 2026), so the DMA result holds for that version only.
> 3. Smepmp is configured by M-mode software, the enclave monitor. IOPMP is configured at system level, by firmware that must itself be trusted and must lock the configuration before any untrusted initiator runs.
> 4. Ask on which SoC or core the authors measured. QEMU implements Smepmp as a CPU property; an IOPMP needs a device model in the platform.
> 5. Both names are standard work of RISC-V International, so neither is custom, but only one is ratified.
> 6. Neither mechanism stops cache side channels between the enclave and other software, or physical attacks on the memory bus; the claim covers DMA reads and writes only.

<Quiz id="q6" />

## The same ideas on x86 and Arm {#x86-arm}

Most RISC-V security extensions have counterparts that arrived earlier on x86 or Arm, and interviewers often ask for the pairing.

| RISC-V | x86 | Arm |
|---|---|---|
| Smepmp | SMEP, SMAP | PXN, PAN |
| Zicfilp | CET indirect branch tracking | BTI |
| Zicfiss | CET shadow stack | Guarded Control Stack; PAC protects return addresses differently |
| pointer masking | Intel LAM, AMD UAI | Top Byte Ignore |
| Zkt, Zvkt | DOIT | DIT |
| Zkr `seed` | `rdseed` | RNDRRS |
| Worlds | none | [TrustZone's secure and non-secure states](/trustzone-m#states) |
| Supervisor Domains, CoVE | TDX, SEV-SNP | CCA with RME |
| IOPMP | IOMMU-based DMA protection | TrustZone address-space controllers, SMMU |
| CHERI | none | Morello prototype |

The pairs differ in detail. Top Byte Ignore, for example, always ignores exactly the top 8 bits, while RISC-V lets each mode choose between 7 and 16 and defines what happens to the masked bits.

## Exercise: the switches an enclave monitor sets {#exercise}

An M-mode security monitor on an RV64 system-on-chip runs one enclave in U-mode next to an untrusted Linux kernel in S-mode. The chip has Smepmp, Zicfilp, Zicfiss, Zkr and an IOPMP in front of its DMA engine. List what the monitor must configure so that the kernel and the DMA engine cannot read the enclave's memory, the monitor cannot be tricked into running enclave-supplied code, and the enclave can read fresh entropy.

> [!SOLUTION] Show solution
>
> 1. **PMP entries**: PMP cannot tell S-mode from U-mode, so the monitor rewrites the entries on each switch. While the enclave runs, an S/U entry covers its pages; while Linux runs, no entry covers them, and every S-mode or U-mode access to them fails.
> 2. **Smepmp**: set MML so that M-mode cannot execute from enclave or kernel memory, and MMWP so that M-mode accesses outside its own entries are denied; clear RLB once the locked entries are written.
> 3. **IOPMP**: give the DMA engine's requester ID no entry that covers enclave memory, and lock that configuration before Linux starts, since PMP does not check DMA.
> 4. **Zkr**: set `mseccfg.USEED` while the enclave runs if it reads `seed` directly, and clear it before returning to Linux if the kernel's users should not share the source.
> 5. **CFI**: the enclave runs in U-mode, so its landing pads and shadow stack follow `senvcfg.LPE` and `senvcfg.SSE`, and the shadow stack also needs `menvcfg.SSE`. The monitor sets them on every switch into the enclave and restores the kernel's values on the way out, and the enclave's code must have been compiled with `lpad`, `sspush` and `sspopchk`. Shadow stacks also need paging: with `satp.MODE` = Bare every shadow-stack instruction below M-mode raises a store/AMO access fault, so the enclave must run under page tables that the monitor (not Linux) builds, with its shadow stack mapped as shadow-stack pages (R = 0, W = 1, X = 0), and the monitor switches `satp` on entry and exit.
>
> Zkt and pointer masking need no switch for confidentiality, and none of these settings stops cache side channels between the enclave and Linux, which Part IX of this series treats.

<Quiz id="q7" />

[The next chapter](/open-riscv-cores-for-security-research) turns from the specification to the open cores, such as Ibex, CVA6 and BOOM, on which researchers test these extensions.

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture*, release 20250508: the naming chapter, the control-flow integrity chapter (Zicfilp, Zicfiss), Zimop, and the scalar and vector cryptography chapters (Zkn, Zks, Zkr, Zkt, Zvk).
- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, release 20250508: PMP, `mseccfg`, `menvcfg` and `senvcfg`, Smepmp, Smstateen, the pointer-masking extensions and the privileged part of control-flow integrity.
- RISC-V International, "Ratified Extensions" list and "RISC-V Specs Under Development" pages, read in December 2026.
- RISC-V International, *RVA23 Profiles*, and *RISC-V Annual Report 2025* (January 2026).
- RISC-V IOPMP Architecture Specification, release 0.9 (pre-release), December 2026; RISC-V Worlds, Supervisor Domain Access Protection, CoVE (AP-TEE) and CHERI specification repositories of RISC-V International.
- W. Wang, W. Wang, J. Liu, L. Li, B. Li, Z. Liu and X. Wang, "Attacks, defenses and perspectives for the runtime security of RISC-V IoT devices: A review", *Computers & Security*, 2026.
