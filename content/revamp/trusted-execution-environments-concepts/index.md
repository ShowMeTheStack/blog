---
title: "Trusted Execution Environments: What a TEE Must Provide and Five Ways to Build One"
slug: "trusted-execution-environments-concepts"
date: "2026-12-23"
updated: "2026-12-23"
description: "A trusted execution environment lets code keep a secret on a machine whose operating system, hypervisor or owner is not trusted. This chapter states the six requirements a TEE answers, places the five families of designs (worlds, enclaves, a monitor with PMP, confidential VMs, a separate core) in one picture, compares their trusted computing bases, switch costs and threat models with sourced numbers, and maps out how each is attacked."
tags: [hardware-security, tee, trusted-execution-environment, enclave, trustzone, sgx, keystone, confidential-computing, sev-snp, tdx, secure-element, attestation, tcb]
series: "Hardware Security"
series_order: 43
teaches: [hws-tee-requirements, hws-tee-design-space, hws-enclave-vs-world-vs-vm, hws-tee-tcb-comparison, hws-tee-as-target]
mentions: [hws-trusted-computing-base, hws-trustzone-m-states, vm-isolation]
prerequisites: [iopmp-protection-for-bus-initiators, protection-virtual-everything]
merged_from: []
---

A phone checks a fingerprint, a cloud tenant runs payroll on a server it has never seen, and a smart meter signs its readings. Each holds a secret on a machine whose operating system, hypervisor or owner cannot be fully trusted. A trusted execution environment (TEE) is the arrangement of hardware and firmware that lets this code run anyway: an isolated place to execute, a way to prove to someone else what is running there, and a way to keep secrets across a reboot.

The memory-isolation chapters supplied the bricks: [PMP](/pmp-as-a-security-boundary), the MMU, [IOPMP](/iopmp-protection-for-bus-initiators) and [WorldGuard](/worldguard-and-world-ids). This chapter is about the building: what a TEE has to provide, where designers have drawn the line, what each design trusts, what a crossing costs, which attackers each leaves out, and how TEEs are attacked.

**Prerequisites:** [IOPMP](/iopmp-protection-for-bus-initiators) and the chapters before it for PMP and bus-level checking; [virtual machines](/protection-virtual-everything) for what a hypervisor does to a guest; [threat models and the TCB](/threat-models-and-the-tcb#tcb) for the trusted computing base.

## Vocabulary: TEE, REE, enclave and TCB {#vocabulary}

GlobalPlatform, the industry body that standardises TEE interfaces on phones, defines the TEE against the **rich execution environment** (REE). The REE is the ordinary operating system with its applications and its full attack surface. The TEE is a second execution environment on the same device that runs only code whose integrity and authenticity have been checked, is isolated from the REE by hardware, and offers the REE a narrow set of services. In GlobalPlatform's model the code inside is a **trusted application** (TA), hosted by a trusted OS, and the REE reaches it through a client library.

This series adopts the research literature's vocabulary, which fits all five designs below. Schneider, Masti, Shinde, Capkun and Perez, in their 2022 systematisation of hardware-supported TEEs, call one protected instance an **enclave**, whatever the vendor calls it (SGX says enclave, AMD says encrypted VM, Intel TDX says trust domain, TrustZone says trusted application), call everything the enclave's security depends on the **trusted computing base** (TCB), and call the architecture that creates enclaves the TEE. The [TCB chapter](/threat-models-and-the-tcb#tcb) defined the TCB in general: everything a security property rests on, so a bug inside it can break the property and a bug outside it cannot. For a TEE the TCB always contains the processor and whatever firmware or monitor creates the isolation. What else it contains is the first thing to ask about any TEE.

A **measurement** is a hash over an enclave's initial code, data and configuration, taken by trusted hardware or firmware when the enclave is created. An **attestation** is a signed statement, made with a key that only the TCB holds, that an enclave with a given measurement is running on genuine hardware in a known configuration. Attestation is local when the verifier is another enclave on the same chip, checked with a MAC under a key the TCB shares, and remote when the verifier is elsewhere and needs a signature it can trace to the manufacturer. The [secure boot](/secure-boot-and-chains-of-trust) and [attestation](/measured-boot-and-remote-attestation) chapters teach both in full.

## Six requirements and the threat behind each {#requirements}

Schneider and co-authors group what TEEs aim for into four protections: verifiable launch, run-time isolation, trusted I/O and secure storage, and note that most designs provide only a subset. This chapter splits run-time isolation in two, because isolation from software and protection against someone holding the memory chips come from different hardware and different designs, and adds trusted time, which the GlobalPlatform API exposes and several designs omit. That gives six requirements; Figure 1 pairs each with the threat it answers.

![Six pairs of boxes. Each green box names a requirement: isolated execution, memory confidentiality and integrity, verifiable launch, sealed storage, trusted I/O and trusted time. The pink box under each names the threat it answers: a compromised OS reading the enclave's memory; bus probing, cold boot or malicious DMA; a modified enclave or monitor, or a fake TEE; saved secrets read by another enclave or chip; a malicious driver or peripheral in the path; an OS that pauses the enclave or resets its time. A footer notes that rows one and three are in every design, row two in server TEEs, and rows five and six are the ones most often left out.](figures/requirements-map.svg)

*Figure 1. Six requirements and the threat each answers. The first and third appear in every design; the second separates server TEEs from most mobile and embedded ones; the last two are where the word "TEE" hides the most.*

1. **Isolated execution.** The processor refuses every access to the enclave's registers and memory from code outside it, whatever privilege that code has. The threat is a compromised OS or hypervisor that reads enclave memory or inspects its registers at an interrupt. The mechanism is one of the Part V bricks: PMP entries, page-table ownership tracked by hardware, address attribution on the bus, or a separate core.

2. **Memory confidentiality and integrity against the platform.** On a server the attacker may own the machine. It can probe the memory bus, pull a module and read it cold, or point a DMA engine at the enclave. Memory encryption keeps plaintext inside the SoC; a MAC or an integrity tree detects modified ciphertext, and replay protection detects old ciphertext played back. Only some designs provide this; on most phones and microcontrollers the TEE's memory sits in DRAM in the clear.

3. **Verifiable launch: secure boot, measurement and attestation.** Isolation protects whatever is inside; it does not tell anyone that the right thing is inside. Secure boot checks that the firmware creating the isolation is the signed one; measurement records what the enclave started as; attestation signs that record for a remote verifier. The threat is a modified enclave binary, a modified monitor, or a software imitation of a TEE with no hardware behind it.

4. **Sealed storage.** Secrets must survive a reboot. The TEE derives a storage key from a secret unique to the chip and from the enclave's identity (its measurement, or the signer of its code), so only the same enclave on the same chip can decrypt what it saved. The threat is stolen storage, an attacker's own enclave on the same chip, or the same enclave moved to a different chip.

5. **Trusted I/O.** A PIN typed on a touchscreen passes through a touch controller, a display controller and their drivers. If the REE's drivers see the digits, isolating the enclave achieves nothing. Trusted I/O gives the enclave a path to a peripheral that the REE can neither read nor spoof: a peripheral attributed to the secure world, a DMA channel the enclave owns, or an authenticated encrypted link to the device.

6. **Trusted time.** Rate limits, expiry and anti-rollback need a clock that the REE cannot turn back. The threat is an OS that pauses the enclave between PIN attempts, or feeds it an old time so that an expired licence looks valid.

<Quiz id="q1" />

## Five ways to draw the boundary {#five-ways}

Every TEE draws a line between trusted and untrusted and puts hardware behind it; where the line sits gives the five families in Figure 2. For each, ask what the hardware checks, how control crosses the line, and who ends up trusted.

![Five panels side by side, each a small software stack with a thick boundary line. Panel 1, worlds: the whole machine split vertically into a Normal world with its OS and apps and a Secure world with its trusted applications; a monitor at EL3 sits below both. Panel 2, enclaves in a process: a normal stack with an OS and processes; inside one process a shaded enclave region; the boundary is drawn around that region and the OS is outside it; the processor and encrypted memory are shaded trusted. Panel 3, monitor plus PMP: a RISC-V stack with the OS in supervisor mode, enclaves beside the OS, and a security monitor in machine mode that owns the PMP; the boundary surrounds the monitor and each enclave. Panel 4, confidential VMs: a hypervisor below several guests; one guest is shaded as a protected VM including its OS; a trusted firmware layer sits between hypervisor and guest; the boundary encloses the guest and that firmware, and the hypervisor is outside. Panel 5, separate core: the main CPU with its OS and apps on the left and a small coprocessor with its own OS on the right, joined by a short link; the boundary is the whole coprocessor, on the same SoC or a second chip.](figures/five-ways.svg)

*Figure 2. Five places to draw the boundary. Green parts are trusted. From left to right: worlds (TrustZone), enclaves inside a process (SGX), a machine-mode monitor with PMP (Keystone), confidential virtual machines (SEV-SNP, TDX, CCA, CoVE), and a separate core or chip (secure elements, Apple's Secure Enclave).*

### Worlds: TrustZone {#worlds}

Arm TrustZone splits the whole machine into a Secure world and a Normal world. Every bus transaction carries a security bit, every memory range and peripheral is attributed to one world, and the processor tracks which world it is executing in. On application processors a world switch is the `SMC` instruction, which traps to a [Secure Monitor](/trustzone-for-application-processors#monitor) at exception level EL3; the monitor saves one world's registers and restores the other's. The Secure world runs a whole software stack, a trusted OS such as [OP-TEE](/trustzone-for-application-processors#optee) with its trusted applications; the Secure Monitor and the boot chain below it are trusted too. On microcontrollers, [TrustZone-M](/trustzone-m) keeps the [two security states](/trustzone-m#states) but drops the monitor: a crossing is a function call through a [Secure gateway](/trustzone-m#sg) that the hardware checks as it happens. The Normal world, including its OS, is untrusted. Physical attacks are outside the model: on most SoCs the Secure world's DRAM is in the clear.

### Enclaves inside a process: Intel SGX {#enclaves}

Intel SGX puts the boundary inside a user process. An enclave is a range of the process's virtual address space whose pages live in the Enclave Page Cache (EPC), a region of DRAM that the processor encrypts and whose ownership it records page by page in a table called the [EPCM](/intel-sgx-enclaves-and-measurement#epc-epcm). The OS keeps scheduling, paging and the page tables; the processor refuses every access to an EPC page from outside its enclave, including from ring 0 and the hypervisor, and on every enclave access it checks that the page table maps the page the EPCM says it should. Entry is the `EENTER` instruction to a fixed entry point; exit is `EEXIT`, or an [asynchronous exit](/intel-sgx-enclaves-and-measurement#entry-exit-aex) on an interrupt, in which the processor saves the registers inside the enclave and hands the OS scrubbed ones. The TCB is the processor with its microcode, the enclave's own code and the runtime it links, and, for attestation, Intel's own signed enclaves that turn a local report into a remote quote; the OS, hypervisor, firmware, other processes and the DRAM chips are all untrusted. Intel's 12th generation Core datasheet lists SGX as deprecated and no longer supported on those client parts; SGX continues on Xeon Scalable processors, where the 3rd generation supports up to 512 GB of EPC per socket and 1 TB on a two-socket system. On processors before Ice Lake, the client parts and the small-EPC Xeon E line, a Memory Encryption Engine gave the EPC encryption, integrity and replay protection by a [counter tree](/counter-trees-and-sgx-mee). From Ice Lake on, the Xeon Scalable parts encrypt it with the memory controller's AES-XTS engine and have no integrity tree: against an attacker on the memory bus they keep confidentiality only ([later generations](/intel-sgx-enclaves-and-measurement#mee) differ); the EPCM still stops software from aliasing or remapping enclave pages.

### A monitor and PMP: Keystone {#monitor-pmp}

RISC-V has no enclave instructions. Instead the most privileged level, machine mode, runs a small **security monitor** (SM) that owns the [PMP](/pmp-as-a-security-boundary#monitor). Keystone, by Lee, Kohlbrenner, Shinde, Asanović and Song (EuroSys 2020), gives each enclave a contiguous physical region guarded by one PMP entry and the OS another entry over the rest of memory. While the OS runs, the enclave's entry grants no access; when the SM switches to the enclave it withdraws the OS's entry, grants the enclave's, flushes the TLB and swaps the registers. The SM protects its own memory with the highest-priority entry. A small runtime inside the enclave manages its page tables, so the OS cannot play [page-table tricks](/attacks-on-enclaves-controlled-channels#os-powers) on it; the OS still schedules the enclave and allocates its memory without being able to read it. The TCB is the SM, the boot code that measured it, and the enclave's runtime and application. The OS, host applications and other enclaves are untrusted; physical attacks and cache side channels are handled by optional plugins. The [Keystone chapter](/riscv-enclaves-keystone-and-penglai#lifecycle) follows an enclave from creation to destruction.

### Confidential virtual machines: SEV-SNP, TDX, CCA and CoVE {#confidential-vms}

Cloud customers want to protect a whole guest without rewriting applications. AMD SEV-SNP, Intel TDX, Arm CCA and RISC-V CoVE move the boundary to the [virtual machine](/protection-virtual-everything): the protected unit is a guest with its own OS. The hypervisor still allocates memory, schedules virtual CPUs and provides devices, but it cannot read or modify the guest's memory and cannot remap a guest page without the guest noticing. Between hypervisor and guest sits a trusted firmware layer, different in each design. In SEV-SNP it is the AMD Secure Processor's firmware together with the [Reverse Map Table](/confidential-vms-amd-sev#snp-rmp), which records which guest owns each physical page. In TDX it is the TDX module, which runs in its own processor mode, [SEAM](/confidential-vms-tdx-cca-cove#tdx-seam). In CCA it is the RMM, Arm's monitor for protected VMs, which runs in a third world beside the Secure and Normal worlds. In CoVE it is the [TEE Security Manager](/confidential-vms-tdx-cca-cove#cove). In SEV-SNP and TDX the guest's memory is encrypted with a key the hypervisor never sees; CCA keeps the other worlds out with a [granule protection table](/confidential-vms-tdx-cca-cove#cca-worlds) and leaves the encryption engine to the implementation. The TCB is the processor, that firmware layer and the whole guest including its OS; the hypervisor, host OS, other guests and the DRAM chips are untrusted. Attestation covers the firmware and the guest's initial image. The two [confidential-VM chapters](/confidential-vms-amd-sev) take these apart.

### A separate core or chip: secure elements and the Secure Enclave {#separate-core}

The oldest answer is a different processor for the trusted code: a smart-card chip (a secure element) on its own die, a TPM, or a coprocessor inside the SoC such as Apple's Secure Enclave. Apple's platform security documentation describes the Secure Enclave as a dedicated subsystem with its own processor and boot ROM, a memory protection engine that encrypts its share of DRAM with AES and authenticates it with a CMAC tag, with replay protection from the A11 onwards, and its own operating system, sepOS. Several layers of protection isolate the Secure Enclave's memory from the application processor, which reaches it only by sending requests and cannot address that memory. The TCB is the coprocessor and its firmware; the application processor, kernel included, is untrusted. Secure elements are built and independently evaluated to resist physical attacks, which no other family here claims. The cost is a fixed set of services reached by message passing, with no shared memory and no general computation for the application's own code. The [keys-in-hardware chapter](/keys-in-hardware#secure-element) covers secure elements and TPMs.

> [!DEEPER] Going deeper
>
> The five families sort designs by where the boundary sits. Boubakri and Zouari's 2025 survey of RISC-V enclaves and TEEs sorts them by what does the separating instead. **Hardware-centric** designs add or modify hardware for isolation, such as a changed page-table walker or a dedicated security coprocessor; the survey places Sanctum, CURE and HECTOR-V here. **Software-centric** designs enforce isolation in a software layer over hardware the core already has, such as standard PMP; Keystone, Elasticlave and DORAMI are the survey's examples. **Hybrid** designs combine small, targeted hardware changes with a managing software layer. The two axes are independent. Keystone and Sanctum both build enclaves under a machine-mode monitor, but Sanctum gives each enclave its own page tables and needs a modified page-table walker to keep them inside the enclave's memory, while Keystone's PMP regions need no new hardware. A claim of "no hardware changes" speaks to this axis only; it says nothing about where the boundary sits or what the TCB contains.

<Quiz id="q2" />

## Enclave, world or virtual machine: what the unit of protection changes {#enclave-vs-world-vs-vm}

Interviewers ask: "SGX, TrustZone and SEV all isolate code. What is actually different?" The answer is the unit of protection; the table lists what follows.

| | World (TrustZone) | Enclave (SGX, Keystone) | Confidential VM (SEV-SNP, TDX, CCA) |
|---|---|---|---|
| Protected unit | a second software stack | part of one process | a whole guest with its OS |
| Who writes the code inside | the device vendor; TAs signed by it | any application developer | the tenant, with an unmodified OS |
| The untrusted side still controls | CPU time, Normal-world memory | scheduling, paging, every system call | scheduling, memory allocation, devices |
| Interface across the line | `SMC`, shared buffers, a client API | enclave calls out and back through a shim | hypercalls, virtual devices, shared pages |
| Instances isolated by hardware | one Secure world | many enclaves | many guests |
| An OS inside the TCB | the trusted OS | none | the guest OS |
| DRAM protection | in the clear on most SoCs | encrypted; replay protection only before Ice Lake | encrypted; integrity differs by design |

The enclave model has the smallest TCB and the hardest programming model. An enclave has no OS inside, so every file, socket and clock call leaves the enclave, the source of the next section's switch cost and of the [controlled-channel attacks](/attacks-on-enclaves-controlled-channels#controlled-channel). Because the OS answers those calls, the enclave must treat every return value as hostile; an OS that lies in a system-call result is mounting an Iago attack, and defending against it is the enclave runtime's job.

The confidential-VM model has the largest TCB and the easiest migration: an unmodified guest OS and its applications run as before. The guest OS is trusted, so a kernel bug inside the guest remains the tenant's problem. The hypervisor is untrusted but still controls the guest's virtual devices and interrupts, which is why [interrupt injection](/confidential-vms-tdx-cca-cove#interrupt-injection) and device-side channels are the attacks specific to this family.

The world model sits between. A single Secure world hosts trusted applications from several vendors, so the trusted OS must isolate TAs from one another in software, and a bug in one TA endangers the trusted OS, which on TrustZone has unrestricted access to Normal-world memory as well. Cerdeira, Santos, Fonseca and Pinto's 2020 study of TrustZone TEE systems found that a large share of the reported vulnerabilities were implementation bugs in trusted OSs and TAs, such as missing checks on pointers and lengths passed in from the Normal world. The [TrustZone-A chapter](/trustzone-for-application-processors#interface) works one such bug through.

![Three columns of software stacks, each with a green region marking the trusted computing base. Left, world: the Secure world column (trusted OS and trusted applications), the EL3 monitor and the processor are green; the Normal world OS and apps are not. Middle, enclave: only a small enclave region inside one process and the processor at the bottom are green; the OS, hypervisor and the rest of the process are not. Right, confidential VM: the whole guest including its OS and a thin firmware layer below it are green; the hypervisor and the other guests are not. A legend says green with a thick border means trusted.](figures/enclave-world-vm.svg)

*Figure 3. The same three stacks with the trusted computing base in green. The enclave trusts the least software; the confidential VM trusts a whole operating system; the world trusts a whole second stack.*

<Quiz id="q3" />

## Counting the trusted computing base {#tcb}

The [TCB size argument](/threat-models-and-the-tcb#tcb-size) says fewer lines in the TCB means fewer places for a fatal bug. The hardware is always inside, so TCB counts compare the software part. Two published counts, from the authors who measured them, show the spread.

The Keystone paper reports that the whole machine-mode component is 10.7 KLoC (thousand lines of code): a cryptographic library of 4 KLoC, pre-existing boot, trap handling and utilities of 4.7 KLoC, the security monitor itself at 1.6 KLoC, and 400 lines of plugins. The minimal enclave runtime is 1.8 KLoC and the largest configuration 3.6 KLoC, so an enclave application's total TCB on Keystone is between 12 and 15 KLoC. For TrustZone, Cerdeira, Martins, Santos and Pinto (USENIX Security 2022) counted 24,607 source lines for the EL3 firmware [TF-A](/trustzone-for-application-processors#monitor) and 230,094 for the [OP-TEE](/trustzone-for-application-processors#optee) trusted OS, both with the same counting tool.

A TrustZone trusted application therefore depends on 254,701 lines of EL3 and trusted-OS code, 159 times the Keystone monitor and 17 times the whole TCB of a Keystone enclave. The monitor is 15% of Keystone's machine-mode code; the rest is a cryptographic library and boot code that a measured boot has to trust as well.

![Three stacks of labelled boxes. Keystone: the security monitor at 1.6 KLoC, the rest of machine mode (crypto library, boot, traps) at 9.1 KLoC, the enclave runtime at 1.8 to 3.6 KLoC, giving at most 15 KLoC. TrustZone: TF-A at 24,607 lines and OP-TEE OS at 230,094 lines, giving 254,701. SGX: the processor and microcode, the enclave's own code and its runtime library, marked as the developer's choice with no fixed size. A footer says the hardware is inside every TCB and is not counted.](figures/tcb-comparison.svg)

*Figure 4. Software in the trusted computing base of three designs, from the authors' own counts; the SGX column has no fixed size.*

Three cautions go with the picture. Counting tools differ, so numbers from different papers agree only to the first digit. Lines of code measure exposure to bugs, not the probability of exploitation: a 1.6 KLoC monitor that rewrites PMP entries at every switch is also a compact [fault-injection target](/faults-against-pmp-and-isolation). And the count leaves out the processor, whose bugs the next parts are about.

For an SGX enclave the count is the enclave's own code plus its runtime library; Intel's SDK and the library-OS projects that port whole applications into enclaves pull much of an operating system back in, which is why the Keystone authors argue against a fixed design and for a configurable TCB. For a confidential VM the count includes the firmware layer and the guest kernel, which for a general-purpose OS runs to tens of millions of lines: the design accepts a large TCB in return for compatibility.

**Problem.** A team moves a trusted application from OP-TEE to a Keystone enclave with the minimal runtime. By how much does the software TCB shrink, counting TF-A and OP-TEE for the first and the whole machine-mode component plus the minimal runtime for the second?

> [!SOLUTION] Show solution
>
> 1. The TrustZone side is the EL3 firmware plus the trusted OS:
>
>    $$
>    24\,607 + 230\,094 = 254\,701 \text{ lines}.
>    $$
>
> 2. The Keystone side is the machine-mode component plus the minimal runtime:
>
>    $$
>    10\,700 + 1\,800 = 12\,500 \text{ lines}.
>    $$
>
> 3. The ratio is
>
>    $$
>    \frac{254\,701}{12\,500} \approx 20.4,
>    $$
>
>    so the software TCB shrinks by a factor of about 20. The application's own code is the same on both sides and is left out.

<Quiz id="q4" />

## What a crossing costs {#switch-cost}

Every design makes the untrusted side call the trusted side and back. The cost of one crossing decides how finely an application can be split.

On SGX, Weisse, Bertacco and Austin measured in "Regaining Lost Cycles with HotCalls" (ISCA 2017) that a call into an enclave through Intel's SDK takes at least 8,600 cycles with warm caches and 12,500 to 17,000 cycles with cold caches, and a call out of the enclave at least 8,200 cycles, against about 150 cycles for an ordinary system call on the same Skylake machine. That is 57 times a system call, or 2.15 microseconds at 4 GHz. `EENTER` and `EEXIT` are full secure context switches: the processor checks the entry point and switches the stack and registers, and the SDK saves and restores state and copies arguments in and out of enclave memory.

On Keystone the equivalent crossing is a trap into the monitor, a PMP rewrite, a TLB flush and a register switch, reported at 1.8 to 2.6 thousand cycles depending on the platform. A microcontroller TEE with a monitor in the privileged mode makes the same kind of crossing, a trap and a rewrite of a few PMP entries or [SAU regions](/trustzone-m#attribution), and the [MCU TEE chapter](/microcontroller-tees#pmp-monitor) measures one in hundreds of cycles. On [TrustZone-M](/trustzone-m#sg) itself a crossing is a function call that the hardware checks in flight, with no monitor in the path, and costs less still. For a secure element the crossing is a message on a serial bus, measured in microseconds to milliseconds, so designers push whole operations across rather than function calls.

**A worked example.** The HotCalls paper ran a web server inside an enclave and counted 199,500 crossings per second to and from the OS. Taking half as calls in at 8,600 cycles and half as calls out at 8,200 cycles,

$$
99\,750 \times (8\,600 + 8\,200) \approx 1.68 \times 10^{9}
$$

cycles per second go to crossings alone, which is 42% of a 4 GHz core. The authors' remedy, HotCalls, replaces each crossing with a request written to shared memory and polled by a thread on the other side, at about 620 cycles per call; the same rate then costs 0.12 billion cycles per second, 3.1% of the core. The lesson generalises: a crossing that costs thousands of cycles forces a coarse split into few, large requests, and every design that moves the boundary (worlds, enclaves, VMs) pays this cost on a different kind of call.

The program below checks every ratio in this section and the TCB section.

```python title="tee_numbers.py"
# Keystone lines: SM, M-mode, enclave TCB
SM, MMODE, TCB = 1_600, 10_700, 15_000
# TF-A, OP-TEE OS lines (Cerdeira 2022)
TFA, OPTEE = 24_607, 230_094
# HotCalls: cycles, GHz clock, crossings/s
ECALL, OCALL, SYSCALL = 8_600, 8_200, 150
HOTCALL, GHZ, CALLS = 620, 4, 199_500

tz = TFA + OPTEE
print(f"TrustZone TCB: {tz:,} lines")
print(f"  {tz / SM:.0f}x Keystone's SM, "
    f"{tz / TCB:.0f}x a Keystone enclave")
print(f"SM / M-mode: {SM / MMODE:.0%}")
ratio = ECALL / SYSCALL
print(f"ecall / syscall: {ratio:.0f}x")
us = ECALL / GHZ / 1000
print(f"ecall: {us:.2f} us at {GHZ} GHz")
# G cycles/s, half in and half out
g = (CALLS // 2) * (ECALL + OCALL) / 1e9
print(f"{CALLS:,} edge calls/s: "
    f"{g:.2f} G cycles/s")
print(f"  = {g / GHZ:.0%} of a core")
hot = CALLS * HOTCALL / 1e9
print(f"HotCalls: {hot:.2f} G cycles/s")
print(f"  = {hot / GHZ:.1%} of a core")
```

```text output-of="tee_numbers"
TrustZone TCB: 254,701 lines
  159x Keystone's SM, 17x a Keystone enclave
SM / M-mode: 15%
ecall / syscall: 57x
ecall: 2.15 us at 4 GHz
199,500 edge calls/s: 1.68 G cycles/s
  = 42% of a core
HotCalls: 0.12 G cycles/s
  = 3.1% of a core
```

**Problem.** An enclave service receives 50,000 requests per second on a 3 GHz core, each needing one call in at 8,600 cycles and nothing else across the boundary. What share of the core goes to entering the enclave?

> [!SOLUTION] Show solution
>
> 1. Cycles spent per second on entries:
>
>    $$
>    50\,000 \times 8\,600 = 4.3 \times 10^{8}.
>    $$
>
> 2. The core supplies $3 \times 10^{9}$ cycles per second, so the share is
>
>    $$
>    \frac{4.3 \times 10^{8}}{3 \times 10^{9}} \approx 0.143,
>    $$
>
>    about 14%. Each request's own work comes on top.

<Quiz id="q5" />

## Threat models: who is in scope {#threat-models}

The same word "TEE" hides different attackers. Schneider and co-authors classify the attackers a TEE may consider by what they control: other unprivileged software on the platform; the system software, meaning the OS and the hypervisor; the startup firmware that configures the platform; peripherals, which issue their own bus transactions; and an attacker with physical access to the board. Side channels and denial of service cut across these classes and are usually stated separately. Figure 5 marks, for each family, which attackers the published design puts in scope.

![A grid with five rows for the design families (worlds, SGX enclaves, Keystone, confidential VMs, separate core) and eight columns lettered A to H for attackers, named in a legend: other apps, the OS, the hypervisor, boot firmware, DMA devices, physical memory, side channels, denial of service. Filled cells mean the attacker is in scope. Worlds: applications and OS filled; hypervisor filled; boot firmware empty; peripherals half; physical empty; side channels empty. SGX: applications, OS, hypervisor and boot firmware filled; peripherals filled; physical half: confidentiality on all parts, replay protection only on the parts before Ice Lake; side channels empty. Keystone: applications and OS filled; hypervisor not applicable; boot firmware empty (the boot ROM is trusted); peripherals empty; physical half (optional plugin); side channels half (optional plugin). Confidential VMs: applications, OS of other guests, hypervisor and boot firmware filled; peripherals filled; physical filled; side channels empty. Separate core: everything on the application processor filled; peripherals filled; physical filled for a secure element and half for an on-die coprocessor; side channels empty. The denial-of-service column is empty in every row.](figures/threat-matrix.svg)

*Figure 5. Attackers in scope for each family, as the designs themselves state them. A half cell means optional or implementation-dependent. No TEE promises availability.*

- **Worlds.** TrustZone protects the Secure world from all Normal-world software, including the OS and a hypervisor at EL2. The Secure Monitor and the boot firmware are trusted, DRAM is in the clear on most SoCs, and side channels through shared caches and buses are out of scope.
- **SGX.** Intel excludes everything but the processor: the OS, hypervisor, firmware, other processes, peripherals and the DRAM chips are all attackers, with an access check that rejects DMA to the EPC against peripherals and memory encryption against the DRAM chips, the latter with replay protection only on the parts before Ice Lake. Side channels are explicitly outside the model, which is why so many of the attack chapters ahead feature SGX.
- **Keystone.** The paper's attacker runs host applications, the OS and other enclaves and controls the network; denial of service is allowed; a physical attacker and cache-timing attackers are optional classes, each handled by a plugin the platform may enable.
- **Confidential VMs.** The hypervisor, the host OS and other guests are untrusted and DRAM is encrypted; the vendor's firmware layer and the guest's own OS are trusted. Side channels are not covered, and the hypervisor's remaining control over interrupts and devices is the family's own attack surface.
- **A separate core.** Everything on the application processor is an attacker. An evaluated secure element also claims resistance to physical probing and fault injection; an on-die coprocessor such as the Secure Enclave protects its memory cryptographically but shares the package.

Two patterns hold in every row. No design claims availability: a malicious OS can always refuse to schedule an enclave. And side channels are inside the model only where a design adds explicit countermeasures, so an attestation report never vouches for the absence of a timing leak.

<Quiz id="q6" />

## The TEE itself as a target {#tee-as-target}

Concentrating secrets in one place makes it the most valuable target on the chip. The attacks on TEEs fall into classes that match the requirements above; each has a chapter.

- **Bugs in the trusted code.** The interface the untrusted side calls is attacker-controlled input to the TCB. Unchecked pointers passed from the Normal world let a trusted application write into Secure memory on its caller's behalf, the pattern the [TrustZone-A chapter](/trustzone-for-application-processors#interface) works through; the TrustZone-M chapter showed [the same bug](/trustzone-m#pin) on a microcontroller.
- **The OS as an adversary.** An enclave's OS controls its page tables and interrupts. Page faults and [access bits](/attacks-on-enclaves-controlled-channels#ad-bits) reveal which pages the enclave touches, the [controlled-channel attacks](/attacks-on-enclaves-controlled-channels#controlled-channel); an interrupt after every instruction gives [single-stepping](/single-stepping-enclaves-and-mcus), and the [latency of each interrupt](/interrupt-latency-side-channels) reveals the instruction being executed.
- **Shared microarchitecture.** Enclaves share caches, predictors and buffers with their attackers. [Cache attacks](/cache-attack-classes) cross the boundary unchanged, and transient-execution attacks read enclave memory directly: [Foreshadow](/meltdown-and-fault-based-transients) and [microarchitectural data sampling](/microarchitectural-data-sampling) both broke SGX's confidentiality and forced microcode updates and new attestation versions.
- **Faults.** Software-controlled undervolting corrupts computations inside an enclave, as [Plundervolt and its relatives](/undervolting-and-dvfs-fault-attacks) showed; a glitch that skips a monitor's PMP write [reopens protected memory](/faults-against-pmp-and-isolation); glitches on the boot code [defeat the launch](/faults-against-secure-boot) that attestation relies on.
- **The memory and the board.** Where DRAM is in the clear, [cold boot and bus probing](/physical-attacks-on-memory) read it; where it is encrypted, the [encryption engine's](/memory-encryption-engines-confidentiality) choices decide whether ciphertext can be moved or replayed.
- **Debug and life cycle.** A debug port that still answers in production reads any memory the core can, so [debug authentication](/debug-ports-as-attack-surface) is part of every TEE's TCB.

Each attack on the list bypasses the requirement rather than breaking it: isolation holds, and the secret leaves through timing, a fault, a bus or a bug in the trusted code. The chapters that follow take the designs one at a time, with their attacks and defences.

<Quiz id="q7" />

## Exercise: place a design in the space {#exercise}

A vendor describes its product: the processor's firmware, running at the highest privilege level, creates protected regions for individual applications using a protection table it owns, measures each region at creation and signs the measurement with a device key; the untrusted OS schedules the applications and allocates their memory; memory is not encrypted; a cache-partitioning option exists. Which family is this, what is in the TCB, what does a crossing cost in kind, and which attackers are out of scope?

> [!SOLUTION] Show solution
>
> 1. **Family.** A monitor at the highest privilege level, a protection table it owns and a protected unit smaller than a process place it with Keystone: a monitor plus PMP, or an equivalent table.
> 2. **TCB.** The processor, the monitor and its boot chain (which measured the monitor), the device key's storage, and each application's own code with whatever runtime it uses. The OS is outside; the cache-partitioning code is inside when enabled.
> 3. **Crossing.** A trap into the monitor, a rewrite of the protection table, a TLB flush and a register switch, in the low thousands of cycles on Keystone's platforms.
> 4. **Out of scope.** Physical attacks, because memory is in the clear; side channels unless the partitioning option is on; denial of service, because the OS schedules.

The [next chapter](/microcontroller-tees) applies the same questions to six TEEs built for microcontrollers, where there is no MMU and sometimes no second privilege level.

## Sources {#sources}

- M. Schneider, R. J. Masti, S. Shinde, S. Capkun and R. Perez, "SoK: Hardware-supported Trusted Execution Environments", arXiv, 2022.
- GlobalPlatform, *TEE System Architecture*, version 1.3, 2022.
- D. Lee, D. Kohlbrenner, S. Shinde, K. Asanović and D. Song, "Keystone: An Open Framework for Architecting Trusted Execution Environments", EuroSys, 2020.
- M. Boubakri and B. Zouari, "A Survey of RISC-V Secure Enclaves and Trusted Execution Environments", Electronics, 2025.
- O. Weisse, V. Bertacco and T. Austin, "Regaining Lost Cycles with HotCalls: A Fast Interface for SGX Secure Enclaves", ISCA, 2017.
- D. Cerdeira, J. Martins, N. Santos and S. Pinto, "ReZone: Disarming TrustZone with TEE Privilege Reduction", USENIX Security Symposium, 2022.
- D. Cerdeira, N. Santos, P. Fonseca and S. Pinto, "SoK: Understanding the Prevailing Security Vulnerabilities in TrustZone-assisted TEE Systems", IEEE Symposium on Security and Privacy, 2020.
- V. Costan and S. Devadas, "Intel SGX Explained", IACR Cryptology ePrint Archive, 2016.
- Intel, *12th Generation Intel Core Processors Datasheet, Volume 1*, section on deprecated technologies; Intel, "How Intel Xeon Processors Enable Up to 1 TB Enclave Page Cache".
- AMD, *SEV-SNP: Strengthening VM Isolation with Integrity Protection and More*, 2020; Intel, *Trust Domain Extensions* whitepaper; Arm, *Confidential Compute Architecture* introduction; RISC-V, *CoVE* specification.
- Apple, *Apple Platform Security*, "Secure Enclave".
