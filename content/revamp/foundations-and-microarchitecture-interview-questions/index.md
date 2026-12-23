---
title: "Foundations and Microarchitecture for Attackers in Interview Questions"
slug: "foundations-and-microarchitecture-interview-questions"
date: "2026-12-23"
updated: "2026-12-23"
description: "Twenty-nine interview questions on threat models, the trusted computing base, SoC protection units, Cortex-M and TrustZone-M beside RISC-V, timing, out-of-order execution, predictors, the memory pipeline, caches and SMT, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, threat-model, tcb, trustzone-m, pmp, timing-side-channel, out-of-order, branch-prediction, caches, smt]
series: "hardware-security"
series_order: 16
teaches: [hws-question-bank-foundations-and-microarchitecture]
mentions: [hws-hardware-security-scope, hws-hardware-design-flow-stages, hws-riscv-security-extension-list, hws-cortex-m-exception-model, hws-timing-side-channel-root, hws-pht-indexing-and-aliasing]
prerequisites: [smt-and-shared-microarchitectural-state]
merged_from: []
---

Interviews for hardware-security, CPU-verification and secure-firmware roles test two skills. The first is stating a threat precisely: what is protected, from whom, and what has to be trusted. The second is knowing the machine well enough to see where a secret can leak or where a check can be bypassed. This chapter collects twenty-nine questions on the first two parts of the course, from threat models to caches and simultaneous multithreading. Each question comes first and its full answer sits in a box underneath, so you can work it out on paper before you compare. Every answer links to the chapter that teaches the idea in depth. The numbers are derived step by step, and four short Python programs compute the ones that take more than a line of arithmetic. The questions grow harder within each group, and the last one is a whiteboard design question that draws on all of them.

**Prerequisites:** Parts I and II of this series, ending with [SMT and the map of shared state](/smt-and-shared-microarchitectural-state).

## Threat models, the TCB and vulnerability classes {#foundations}

The first five questions come from the opening chapters of Part I. Interviewers use them to find out whether you think like a security engineer before they ask about any particular piece of hardware.

### Question 1. Is a side channel a hardware bug? {#side-channel-bug}

A colleague says that a cache timing leak is a bug in the processor, and that the vendor should fix it like any other erratum. How do you answer? Say which parts of a shipped processor can still be changed in the field, and which cannot.

> [!SOLUTION] Show solution
>
> 1. A bug is a difference between what a design does and what its specification says. An instruction-set specification fixes the result of every instruction and says nothing about how long it takes, what it leaves in the cache or how much current it draws. A cache that makes the second access to a line faster than the first does exactly what it was designed to do. A side channel therefore exists in a correct implementation of a correct specification ([what hardware security is](/what-is-hardware-security#why-different)).
> 2. Closing a side channel means adding a requirement that the specification did not have, for example "this code takes the same time for every key", and then building something that meets it: constant-time software, a partitioned cache, a flush when the processor switches between security domains. Each option costs performance, area or energy, so vendors treat side channels as design trade-offs and publish guidance for software instead of errata.
> 3. A vendor can still change three layers after shipping. Microcode, on processors that have it, can change what an instruction does or add a control; x86 vendors added the indirect-branch barrier IBPB this way and made the old `VERW` instruction also clear internal buffers. Firmware and boot configuration can be replaced if the boot chain accepts the new image. Compilers and kernels can work around a flaw by inserting fences or clearing state.
> 4. Nothing reaches the logic and wires of the datapath, the physics of the transistors, the code in mask ROM or fuses that are already blown. A flaw there is handled by switching the feature off, by a costly workaround or by a new chip. GhostWrite on T-Head's C910 is the example to quote: an architectural bug, in which some vector stores wrote physical memory directly, whose only field mitigation was to disable the vector extension.
> 5. The short form for the interview: a leak is a bug only when a requirement says it must not happen, and for a side channel, writing that requirement down is the first step of the fix.

### Question 2. Classify five attacks {#classify}

For each attack, name its class in the course's taxonomy, say whether it needs physical access (and if so, whether it is non-invasive, semi-invasive or invasive), and name the security property it breaks.

- (a) An unprivileged process flushes a line of a shared cryptographic library and times how long it takes to reload, while a process on another core signs messages.
- (b) The operating system programs a DMA engine to copy an enclave's memory.
- (c) A probe beside the closed package records the supply current during AES.
- (d) A laser pulse on the opened die flips the register that holds the result of a PIN comparison.
- (e) A user program reads two DRAM rows over and over until a bit flips in a page-table entry.

> [!SOLUTION] Show solution
>
> 1. (a) is a microarchitectural side channel, Flush+Reload. It runs as ordinary software, needs no physical access, and breaks the confidentiality of the signing key.
> 2. (b) is a logical weakness of the isolation design: protection that checks only the core forgot a second initiator on the bus. No physical access is needed. It breaks confidentiality, and integrity too if the DMA engine may also write.
> 3. (c) is a physical side channel, power analysis. It needs physical access and is non-invasive, because the package stays closed and the chip is unharmed. It breaks confidentiality.
> 4. (d) is fault injection. Opening the package without touching the circuit makes it semi-invasive. It breaks the integrity of the computation: the device decides that a wrong PIN is right.
> 5. (e) is Rowhammer, fault injection from software. It needs no physical access although its effect is physical, so it falls outside Skorobogatov's three classes. It breaks the integrity of memory, and through the page table, isolation itself.
>
> The taxonomy is in [the first chapter](/what-is-hardware-security#taxonomy), and the three physical classes with their cost bands are in [its section on invasiveness](/what-is-hardware-security#invasive).

### Question 3. What is your threat model? {#threat-model}

You are designing a USB hardware wallet that signs cryptocurrency transactions with a key stored inside it. The interviewer asks the question every security review starts with: what is your threat model? Give all six parts, and name two attacks you would put out of scope, with your reason.

> [!SOLUTION] Show solution
>
> 1. **Assets.** The signing key, the PIN, the firmware, and the decision to sign, which must match the transaction the user sees on the device's screen.
> 2. **Adversary goals.** Extract the key (confidentiality), get a transaction signed that the user did not approve (integrity and authenticity), or make the wallet unusable (availability, which matters less here because the key can be restored from a backup).
> 3. **Capabilities.** Malware on the host computer can send any USB message and read every reply. A thief can hold the device for an hour or more with a power probe, an EM probe and a glitcher on the supply and clock pins, and can try the debug port. A supply-chain attacker can swap the device before it reaches the user.
> 4. **Trust assumptions.** The chip and its boot ROM work as specified, the vendor's firmware-signing key is safe, and the display shows what the firmware draws.
> 5. **Security property.** No transaction is signed unless the user confirms it on the device's own screen and buttons; the key cannot be recovered from fewer than a stated number of power traces, or by any fault in the evaluated set of glitches.
> 6. **Out of scope.** Invasive attacks with a focused ion beam and microprobes, because they cost far more than most wallets hold (say so, and revisit for high-value custody). A malicious foundry, because the vendor accepts its supply chain and instead lets users check that a device is genuine through attestation.
>
> When you read a paper instead of writing a design, add the evidence and the headline claim, and check that the claim stays inside the six parts. The template is in [the threat-model chapter](/threat-models-and-the-tcb#parts), and the ladder of capabilities used in step 3 is in [its next section](/threat-models-and-the-tcb#ladder).

### Question 4. What is in the TCB, and why keep it small? {#tcb}

For the policy "the enclave's secret stays hidden from all other software", list what is inside the trusted computing base of an Intel SGX enclave and what is outside. Then make the size argument with numbers: assume, as an illustration, one security-relevant bug per 1,000 lines and independent bugs, and compare a 4,000-line security monitor with a 1,500-line one. What does the argument leave out?

> [!SOLUTION] Show solution
>
> 1. **Inside:** the CPU package (cores, caches and the memory encryption engine), its microcode, the few Intel-signed architectural enclaves for launch and attestation, and the enclave's own code. **Outside:** the operating system, the hypervisor, the BIOS, DRAM and the memory bus. The TCB is everything whose failure breaks the policy, including hardware and microcode, which is why Plundervolt mattered: the enclave had silently trusted that the CPU computes correctly at every voltage the OS can choose ([the TCB section](/threat-models-and-the-tcb#tcb)).
> 2. With $L$ lines the expected number of bugs is $\lambda = L/1000$, and with a Poisson count the chance of none is $e^{-\lambda}$:
>
>    $$
>    \begin{aligned}
>    L = 4000:&\quad e^{-4} \approx 0.018,\\
>    L = 1500:&\quad e^{-1.5} \approx 0.22.
>    \end{aligned}
>    $$
>
>    The smaller monitor is about 12 times more likely to be free of such bugs, and expected bugs grow only linearly while the chance of none falls exponentially.
> 3. The argument leaves out three things ([why a small TCB is better](/threat-models-and-the-tcb#tcb-size)). Size is only a proxy: a narrow interface and little shared state matter as much as the line count. Shrinking the TCB moves work to untrusted code, which can then lie, as in Iago attacks, where a malicious kernel returns crafted system-call results. And the hardware is part of the TCB, with millions of logic cells of microarchitecture that the line count never sees.

<Quiz id="q1" />

### Question 5. Where does a security bug enter the design flow? {#design-flow}

A designer duplicated a security comparator in the RTL so that a single fault could not skip it. Simulation shows both copies working, yet fault tests on the finished chips show that one fault is enough. Where did the protection go? Then name a security bug that can enter at the specification, the RTL, fabrication, and test and provisioning, and say what fixing each costs after the chip ships.

> [!SOLUTION] Show solution
>
> 1. Synthesis removed it. The two copies compute the same function, so the optimiser merged them into one, and the netlist has a single comparator although the RTL has two. This is CWE-1461, a mismatch between simulation and synthesis. The fix is to mark the copies so the tools keep them and to check the netlist, for example by fault simulation of the synthesised netlist.
> 2. **Specification:** a rule left unstated, such as whether a lock survives a low-power state, so one team restores the lock on wake-up and another forgets it.
> 3. **RTL:** a locked register that can still be written through an alias address, a control the lock does not cover (CWE-1233).
> 4. **Fabrication:** a hardware Trojan added by an untrusted foundry, which the design team's RTL never contained.
> 5. **Test and provisioning:** a JTAG port or scan chain left open in shipped parts (CWE-1191).
> 6. Before tape-out each of these is an RTL or document edit. After shipping, the choices shrink to a new silicon revision, a workaround in microcode, firmware or software, or switching the feature off; an open debug port can sometimes be closed by blowing a life-cycle fuse in the field, if the design provides one. [The design-flow section](/hardware-vulnerability-classes-and-cwe#design-flow) gives one example per stage.

## SoC protection units and the RISC-V landscape {#soc}

The next four questions move from the attacker to the chip: which hardware sees a request, which bits travel with it, and which extension or core feature answers which threat.

### Question 6. Who checks a DMA read? {#who-checks}

A RISC-V microcontroller keeps an AES key in SRAM, and PMP stops U-mode code from reading it. The U-mode application may, however, program the DMA engine. Show how the key leaks, then place three units that could stop the leak and say what each one needs and costs.

> [!SOLUTION] Show solution
>
> 1. The DMA engine is a second initiator. Its reads travel from the engine through the interconnect to the SRAM and never pass through the core, so the core's PMP, which sees only the core's own fetches, loads and stores, never sees them. The application programs a transfer with the key as the source and its own buffer as the destination, then reads the buffer ([DMA as a second initiator](/soc-anatomy-for-security#dma)).
> 2. **At the initiator:** an IOPMP between the DMA engine and the interconnect checks each request against rules selected by the requester's ID. It needs no identifier on the bus, but every initiator needs its own unit, and an initiator without one bypasses the policy.
> 3. **In the address path of the device:** on application processors, an IOMMU translates the device's addresses through page tables the kernel sets up per device, so the engine can reach only pages mapped for it.
> 4. **At the target:** a firewall in front of the SRAM checks every initiator at once. It needs an identifier attached by hardware that software cannot forge, such as a world ID or the non-secure bit of the bus protection signals.
> 5. A fourth answer uses no new hardware: let only M-mode code program the DMA engine, and have it validate the addresses. Every transfer then costs a trap.
> 6. Whichever unit you choose, its configuration registers are themselves bus targets, so they must accept writes only from a trusted initiator and be lockable. Otherwise the DMA engine reprograms the firewall first ([who checks what](/soc-anatomy-for-security#who-checks)).

![A small SoC drawn as blocks. On the left, two initiators: the core, with PMP inside it, and the DMA engine, with an IOPMP beside it. In the middle, the interconnect. On the right, two targets: the SRAM holding the key, with a firewall in front of it, and a UART. A solid arrow from the core passes through its PMP into the interconnect. A dashed red arrow from the DMA engine goes into the interconnect without passing the PMP and reaches the SRAM, labelled "DMA read of the key". The three places a check can sit are labelled: in the core, at the initiator, at the target.](figures/who-checks.svg)

*Figure 1. PMP sits inside the core and never sees the DMA engine's read. An IOPMP at the initiator or a firewall at the target does.*

<Quiz id="q2" />

### Question 7. Decode an AXI protection value {#axprot}

AXI carries three protection bits with every read (`ARPROT`) and write (`AWPROT`). What does each bit mean? Secure-world privileged code fetches an instruction: what value from 0 to 7 does `ARPROT` carry? A TrustZone address-space controller guards a secure region of DRAM: which requests does it refuse?

> [!SOLUTION] Show solution
>
> 1. Bit 0 is 1 for a privileged access, bit 1 is 1 for a non-secure access, and bit 2 is 1 for an instruction fetch ([the AMBA section](/soc-anatomy-for-security#amba)).
> 2. A secure, privileged instruction fetch sets bit 0 and bit 2 and clears bit 1:
>
>    $$
>    1 \cdot 2^0 + 0 \cdot 2^1 + 1 \cdot 2^2 = 5 .
>    $$
>
> 3. The controller refuses any request with bit 1 set that touches the secure region. A normal-world kernel reading data sends 0b011, which is 3, and is refused. The core sets bit 1 from the world it is running in, so normal-world software cannot clear it.
> 4. The trap in this question is the polarity of bit 1, where 1 means non-secure. A second trap waits on AHB, whose `HPROT` bit 0 is 0 for an opcode fetch and 1 for data, the opposite sense of AXI's bit 2, so a bridge between the two buses must invert it.

<Quiz id="q3" />

### Question 8. Which RISC-V extension answers which threat? {#extensions}

Match each threat with the RISC-V extension that addresses it, and say what that extension does not cover: (a) a stack overflow overwrites a return address; (b) a corrupted function pointer jumps into the middle of a function; (c) M-mode firmware is tricked into executing code from U-mode memory; (d) a cipher's multiply takes longer for some key values; (e) firmware needs fresh entropy to seed its random number generator; (f) a DMA engine reads enclave memory.

> [!SOLUTION] Show solution
>
> 1. (a) **Zicfiss**, shadow stacks: a return is checked against a copy of the return address on a protected stack. It protects backward edges only.
> 2. (b) **Zicfilp**, landing pads: an indirect jump or call must land on an `lpad` instruction, optionally with a matching label. It is coarse: any landing pad with the right label is an allowed target.
> 3. (c) **Smepmp**: with the MML bit set, M-mode can no longer execute regions that belong to U-mode. It does nothing until M-mode sets MML or MMWP.
> 4. (d) **Zkt**: a core that claims it guarantees data-independent latency for the listed instructions, which include `mul`. Loads, stores, branches and division are excluded, and caches, speculation and power are outside its scope ([the Zkt promise](/riscv-security-extensions-map#zkt)).
> 5. (e) **Zkr**: the `seed` CSR delivers raw entropy for a deterministic generator; M-mode decides through `mseccfg` whether S-mode and U-mode may read it.
> 6. (f) **IOPMP**, whose specification is still a pre-release, or an IOMMU on an application processor. RISC-V Worlds, which grew out of SiFive's WorldGuard proposal, tags every transaction with a world ID instead.
> 7. One warning applies to all six: an ISA string such as `rv64gc_zicfiss_zkt_smepmp` says what a core implements, and nothing about what software has enabled ([reading an ISA string](/riscv-security-extensions-map#isa-string)).

### Question 9. Which open core for which experiment? {#cores}

You must pick an open RISC-V core for three experiments: (a) a laser fault-injection campaign on a design that should resist it, (b) a study of loads on a mispredicted path, and (c) a lab that accounts for every cycle of interrupt latency. Which core suits each, and why? For (a), what does Ibex's register-file ECC detect, and how likely is a large random fault to slip through?

> [!SOLUTION] Show solution
>
> 1. (a) **Ibex** built with `SecureIbex`. Dual-core lockstep, register-file ECC, a hardened program counter, bus integrity bits and dummy instruction insertion all detect or disturb faults, and the core raises an alert for the system to act on. Only the data-independent timing option targets timing, and none of the features stops power analysis ([what each Ibex feature defends](/open-riscv-cores-for-security-research#ibex-security)).
> 2. The ECC stores 7 check bits with every 32-bit register, a 39-bit word. Any fault that changes up to 3 bits is detected. A larger fault that scrambles the check bits at random goes unnoticed only if all of them happen to come out right:
>
>    $$
>    2^{-7} = \frac{1}{128} \approx 0.78\% .
>    $$
>
> 3. (b) **BOOM**. It executes out of order through a reorder buffer, so many wrong-path instructions, including loads that fill the cache, run before a mispredicted branch resolves. Rocket and CVA6 are in-order and leave far smaller windows ([BOOM and XiangShan](/open-riscv-cores-for-security-research#boom-xiangshan)).
> 4. (c) **PicoRV32**. It executes one instruction at a time with no cache and no predictor, so each instruction's cycle count is set by the state machine: by its type, by whether a branch is taken, and, for shifts without the optional barrel shifter, by the shift amount. Every cycle of latency therefore has a cause you can name ([PicoRV32](/open-riscv-cores-for-security-research#picorv32)).

## Cortex-M and TrustZone-M beside RISC-V {#arm}

Microcontroller security papers use Arm Cortex-M as their reference point, so interviewers expect you to translate between it and RISC-V in both directions.

### Question 10. Port a PMP policy to an MPU {#mpu-pmp}

A task in U-mode may read and write 32 KiB of SRAM at `0x2000_0000`, except a 4 KiB kernel window at `0x2000_4000` that it must not touch. The kernel runs in M-mode. Write the PMP entries, including the `pmpaddr` value of the window as a NAPOT entry. Then express the same policy on an Armv7-M MPU and on an Armv8-M MPU.

> [!SOLUTION] Show solution
>
> 1. On PMP the lowest-numbered matching entry decides. Entry 0 is the window with no permissions, and entry 1 is the SRAM with R and W. With the order reversed, the SRAM entry would match first and grant the window.
> 2. A NAPOT entry of size $s$ at base $b$ stores $(b + s/2 - 1) \gg 2$. For the window:
>
>    $$
>    \begin{aligned}
>    b + s/2 - 1 &= \texttt{0x2000\_47FF},\\
>    \texttt{pmpaddr0} &= \texttt{0x0800\_11FF}.
>    \end{aligned}
>    $$
>
>    The low bits `0x1FF` are nine ones, and a NAPOT entry with $k$ trailing ones covers $2^{k+3}$ bytes, so the size is $2^{12} = 4096$ bytes. The SRAM entry is `0x0800_0FFF`, twelve ones, $2^{15}$ bytes.
> 3. Entries with the L bit clear do not apply to M-mode, so the kernel passes both. Setting L would bind the kernel too.
> 4. **Armv7-M**, where the highest-numbered region wins: region 1 is the SRAM with full access, and region 2 is the window with privileged-only access. The window needs the higher number, the opposite order from PMP.
> 5. **Armv8-M**, where an address in two enabled regions faults: region 1 covers `0x2000_0000` to `0x2000_3FFF` (16 KiB) and region 2 covers `0x2000_5000` to `0x2000_7FFF` (12 KiB). The window is in no region, so privileged code reaches it through the background map when PRIVDEFENA = 1, and unprivileged code faults ([MPU and PMP side by side](/cortex-m-exceptions-and-mpu#mpu-vs-pmp)).

![Three columns show the same 32 KiB of SRAM with a 4 KiB kernel window in the middle. PMP: entry 0 over the window with no rights, entry 1 over all the SRAM with read and write; the lowest number wins. Armv7-M MPU: region 1 over all the SRAM with full access, region 2 over the window, privileged only; the highest number wins. Armv8-M MPU: region 1 below the window and region 2 above it, the window uncovered and reached by privileged code through the background map; overlap is a fault.](figures/mpu-pmp.svg)

*Figure 2. One policy on three protection units. Only the overlap rule differs, and it decides the layout.*

<Quiz id="q4" />

### Question 11. How many cycles does tail-chaining save? {#tail-chain}

On a Cortex-M4 with zero-wait-state memory, five interrupts of the same priority become pending at once while Thread code runs. How many cycles of entry and exit overhead does the core spend with tail-chaining, and how many would it spend without? What does the hardware push on entry, and how does a RISC-V core differ?

> [!SOLUTION] Show solution
>
> 1. Arm gives the Cortex-M4 costs as at most 12 cycles to enter a handler, 10 cycles to return, and 6 cycles to tail-chain from one handler to the next ([the worked timeline](/cortex-m-exceptions-and-mpu#timeline)).
> 2. With tail-chaining the core stacks once, chains four times and unstacks once:
>
>    $$
>    12 + 4 \times 6 + 10 = 46 \text{ cycles}.
>    $$
>
>    Without it, each interrupt pays a full entry and return:
>
>    $$
>    5 \times (12 + 10) = 110 \text{ cycles},
>    $$
>
>    so tail-chaining saves 64 cycles.
> 3. On entry the core pushes 8 words, 32 bytes: R0 to R3, R12, LR, the return address and xPSR, plus floating-point registers if a floating-point context is active. It then loads LR with an EXC_RETURN value that says how to return ([hardware stacking](/cortex-m-exceptions-and-mpu#stacking)).
> 4. A RISC-V trap saves almost nothing in hardware: it records `mepc`, `mcause` and `mtval`, updates the interrupt-enable stack in `mstatus`, and jumps to `mtvec`. The handler's own code saves registers, so the entry cost depends on the software.
> 5. For security, the stacked frame lands in the interrupted code's memory. When a Non-secure interrupt preempts Secure code under TrustZone-M, the core also stacks the remaining registers and clears them, so the Non-secure handler cannot read Secure values ([banked registers and exceptions](/trustzone-m#banked)).

<Quiz id="q5" />

### Question 12. How does Non-secure code get into Secure code? {#sg}

On an Armv8-M core with TrustZone-M, Non-secure code branches to an address that the SAU marks NSC and the IDAU marks Secure. What attribute does the address get, and what happens? What must hold for a call into Secure code to succeed, and how does the Secure function return?

> [!SOLUTION] Show solution
>
> 1. The more secure answer wins, in the order S, NSC, NS, so the address is Secure. A Non-secure branch to Secure memory raises a SecureFault with the INVEP flag set ([attribution](/trustzone-m#attribution)).
> 2. A call succeeds only when the target is NSC and the instruction there is SG. SG switches the core to the Secure state and clears bit 0 of LR. The toolchain places one veneer per entry function, SG followed by a branch to the body, in NSC memory, which holds nothing else. An SG bit pattern that appears by accident in ordinary Secure code therefore never becomes an entry point ([SG and veneers](/trustzone-m#sg)).
> 3. The function returns with `BXNS LR`. Because SG cleared bit 0 of LR, the branch switches back to the Non-secure state. Before it, the compiler-generated epilogue clears every register that might hold a Secure value ([what is cleared](/trustzone-m#clearing)).
> 4. In the other direction, Secure code calls Non-secure code with `BLXNS`. The hardware pushes the real return address on the Secure stack and gives the callee the special value FNC_RETURN in LR, so Non-secure code never sees a Secure address.

### Question 13. A confused deputy: the defence and its cost {#confused-deputy}

A Secure service `pin_tries(int *out)` writes the number of remaining PIN attempts through a pointer supplied by its Non-secure caller. Non-secure code passes the address of the stored PIN, and the stored PIN changes. Why does the hardware allow the write? How do you fix it, and what does the fix cost?

> [!SOLUTION] Show solution
>
> 1. The write is executed by Secure code, so it is a Secure access to Secure memory, and the hardware allows it. The hardware checks who performs an access, and it cannot know that Secure code acts on behalf of a Non-secure caller. This is the confused-deputy pattern ([the PIN service](/trustzone-m#pin)).
> 2. Check the pointer before using it. The CMSE library call `cmse_check_address_range(p, size, flags)`, given `CMSE_NONSECURE` and the read-write flag, returns `p` only if every byte from `p` to `p + size - 1` is Non-secure and writable by the Non-secure caller, and NULL otherwise. It is built on the TT instructions, which ask the SAU, IDAU and MPU what they would decide.
> 3. Copy inputs into Secure memory once, check the copy and use only the copy. Non-secure memory can change while the Secure function runs, through a Non-secure interrupt or a DMA transfer, so a value checked in place can be swapped before its second read.
> 4. The cost is a few instructions per pointer and a copy per input, plus the discipline of doing it in every entry function. Trusted Firmware-M concentrates these checks in one layer for that reason.

### Question 14. TrustZone-M against a PMP-based TEE {#tzm-vs-pmp}

Compare TrustZone-M with a RISC-V microcontroller TEE built from PMP and a machine-mode security monitor. Cover how the protected world is entered, what is in each TCB, and which attacks neither design stops.

> [!SOLUTION] Show solution
>
> 1. **Entry.** TrustZone-M enters the Secure world by a function call that the hardware checks at an SG instruction, costing a few cycles. The PMP design enters through `ecall` into the M-mode monitor, which saves state and rewrites PMP entries before it runs the enclave, costing a trap and a context switch.
> 2. **State.** TrustZone-M has two security states beside two privilege levels, with banked stack pointers, MPU, SysTick and vector table. The PMP design has one M-mode monitor that reconfigures shared PMP entries, and needs locked entries or Smepmp to constrain M-mode itself.
> 3. **TCB.** For TrustZone-M: the Secure firmware, often Trusted Firmware-M, and the SAU, IDAU and core. For the PMP design: the monitor, the PMP hardware and the core.
> 4. **Neither stops** timing, cache and power side channels, fault injection, or DMA, unless the bus filters each request by its security attribute (on Arm, memory and peripheral protection controllers that read the non-secure bit; on RISC-V, an IOPMP or world IDs). [What TrustZone-M does not protect](/trustzone-m#limits) lists the gaps.

## Timing as a signal {#timing}

Every side channel in later parts starts with a clock, so interviewers ask how a secret moves time, who may read the clock, and how noisy measurements become decisions.

### Question 15. Breaking a tag check with a stopwatch {#early-exit}

A device checks a 16-byte message authentication tag with a loop that compares byte by byte and returns at the first mismatch. An attacker can submit forged tags and time the answers. How many guesses does the attack need in the worst case, and how does that compare with guessing the whole tag? How do you fix the comparison, and what does the fix cost?

> [!SOLUTION] Show solution
>
> 1. The loop runs longer for each leading byte that matches, so the time reveals how many bytes are right. The attacker fixes the bytes found so far and tries all 256 values of the next one; the value that makes the answer slower is correct ([the early-exit PIN check](/timing-as-a-signal-and-cycle-counters#pin)).
> 2. In the worst case that is $16 \times 256 = 4096$ guesses, each repeated enough times to beat the noise. Guessing the whole tag takes up to $2^{128} \approx 3.4 \times 10^{38}$ guesses.
> 3. The fix compares every byte, accumulates the differences with `diff |= a[i] ^ b[i]` and tests `diff == 0` once at the end, so neither a branch nor the loop length depends on the tag. Check the compiled code, because an optimiser may reintroduce an early exit, and rely on the core's promise (such as Zkt) that `xor` and `or` take fixed time.
> 4. The fix always does 16 iterations, the worst case of the old loop, which is negligible next to computing the tag.

### Question 16. Taking the clock away: the defence and its cost {#clocks}

An operating system wants to stop user programs from timing a 20 ns difference. What can it switch off on RISC-V, on x86 and on Arm? How does an attacker rebuild a fine clock without a counter, and what does each defence cost honest programs?

> [!SOLUTION] Show solution
>
> 1. **RISC-V.** `mcounteren` lets M-mode withhold counters from S-mode and U-mode, and `scounteren` lets S-mode withhold them from U-mode; bit 0 (CY) covers `cycle`, bit 1 (TM) `time` and bit 2 (IR) `instret`. With CY clear, `rdcycle` in U-mode raises an illegal-instruction exception. Linux leaves only `time` readable by default ([who may read the counters](/timing-as-a-signal-and-cycle-counters#reading-time)).
> 2. **x86.** Setting CR4.TSD restricts `rdtsc` to ring 0. On processors with an invariant TSC the counter ticks at a constant reference rate, so it measures time rather than core cycles, and it needs `lfence` around it to order it with the measured code.
> 3. **Arm.** The kernel controls EL0 access to the virtual counter `CNTVCT_EL0` through `CNTKCTL_EL1`, and to the PMU cycle counter through `PMUSERENR_EL0`.
> 4. **Rebuilding a clock.** Repetition amplifies the difference: against a 5 µs tick, repeating the operation $5\ \text{µs} / 20\ \text{ns} = 250$ times makes the difference one full tick. Clock-edge interpolation counts loop iterations up to the next tick, and a counting thread that increments a shared variable needs no timer at all, which is why browsers disabled shared memory in 2018 and restored it only for isolated pages ([coarse timers](/timing-as-a-signal-and-cycle-counters#coarse-timers)).
> 5. **Cost.** Profilers, benchmarks and runtime compilers lose cheap precise time and must ask the kernel's performance interface, paying a system call per reading. The defence raises the attacker's cost and removes nothing, so it complements code whose timing does not depend on secrets.

### Question 17. One measurement or ten? {#threshold}

A secret-dependent operation takes 200 cycles on its fast path and 230 on its slow path, each with Gaussian noise of standard deviation 20 cycles. With one measurement and a threshold halfway between, what fraction of measurements is misread? How many measurements must be averaged per decision to bring the error to 1% or below? Why do real attacks often prefer the median?

> [!SOLUTION] Show solution
>
> 1. The threshold is $(200 + 230)/2 = 215$. A fast run is misread when its noise exceeds $15$ cycles, which is $15/20 = 0.75$ standard deviations, so the error is $Q(0.75) \approx 22.7\%$, where $Q$ is the upper tail of the standard normal distribution. By symmetry, slow runs are misread equally often ([noise and a threshold](/timing-as-a-signal-and-cycle-counters#noise)).
> 2. The mean of $n$ runs has standard deviation $20/\sqrt{n}$, so the error becomes $Q(0.75\sqrt{n})$. It is at most 1% when $0.75\sqrt{n} \ge 2.326$, that is when $n \ge 9.62$, so 10 runs are needed.
> 3. The program evaluates the formula and checks it with a simulation (fixed seed):
>
>    ```python id="threshold-core"
>    # Two latency classes with Gaussian noise: fast 200 cycles, slow 230, sd 20 (seed 2026).
>    # One decision averages n runs and calls the result slow above the midpoint 215.
>    import math
>    import numpy as np
>
>    FAST, SLOW, SD, TRIALS = 200, 230, 20, 100_000
>    THR = (FAST + SLOW) / 2
>    rng = np.random.default_rng(2026)
>
>
>    def q(z):                                   # upper tail of the standard normal
>        return 0.5 * math.erfc(z / math.sqrt(2))
>
>
>    print(f"threshold {THR:.0f} cycles")
>    for n in (1, 4, 9, 10, 16):
>        sd_mean = SD / math.sqrt(n)             # averaging n runs shrinks the noise
>        err = q((THR - FAST) / sd_mean)         # equal for both classes by symmetry
>        fast = rng.normal(FAST, SD, (TRIALS, n)).mean(axis=1)
>        sim = np.mean(fast > THR)
>        print(f"n = {n:2d}: error {100 * err:5.2f}%, simulated {100 * sim:5.2f}%")
>    n = 1
>    while q((THR - FAST) / (SD / math.sqrt(n))) > 0.01:
>        n += 1
>    print(f"fewest runs for an error of at most 1%: {n}")
>    ```
>
>    ```text id="threshold-out"
>    threshold 215 cycles
>    n =  1: error 22.66%, simulated 22.59%
>    n =  4: error  6.68%, simulated  6.65%
>    n =  9: error  1.22%, simulated  1.25%
>    n = 10: error  0.89%, simulated  0.90%
>    n = 16: error  0.13%, simulated  0.13%
>    fewest runs for an error of at most 1%: 10
>    ```
>
> 4. Real noise is not purely Gaussian: an interrupt now and then adds thousands of cycles to one run. A single such outlier drags the mean of ten runs across the threshold, while the median of ten ignores it. With purely Gaussian noise the mean is clearly the better estimator: the median needs roughly one and a half times as many runs for the same error. The median is the choice when outliers, not Gaussian noise, dominate.

## Out-of-order execution and branch predictors {#ooo}

The middle of Part II looks at an out-of-order core the way an attacker does: what runs that should not have, what it leaves behind, and which shared tables decide what runs.

### Question 18. What does a squash undo? {#squash}

Define architectural and microarchitectural state, and sort these into the two: registers, memory contents, cache contents, TLB entries, branch-predictor counters, store-buffer entries, line fill buffers. A mispredicted branch is followed by a load from an address that depends on a secret. After the squash, what has been restored and what remains?

> [!SOLUTION] Show solution
>
> 1. Architectural state is what the instruction set defines and a program can read directly: registers (including the program counter and CSRs) and memory contents. Microarchitectural state is everything that implements it: caches, TLBs, predictor tables, the store buffer, fill buffers, the reorder buffer and the physical register file ([two kinds of state](/out-of-order-execution-for-attackers#state)).
> 2. After the misprediction, younger instructions execute transiently. They receive physical registers, compute results and send loads to memory; the secret-dependent load fills a cache line and may fill a TLB entry.
> 3. When the branch resolves, the core discards every ROB entry younger than the branch, restores the register alias table from its checkpoint and returns the physical registers to the free list. Squashed stores are dropped from the store buffer before they reach the cache. Architectural state is now what it would have been had the wrong path never run.
> 4. What remains is the microarchitectural residue: the filled cache line, the TLB entry, predictor and prefetcher updates and fill-buffer contents. Each one is a place where a later measurement can read the secret, which is how every transient-execution attack in Part X ends ([what a squash restores and what it leaves](/out-of-order-execution-for-attackers#squash)).

![Top: a timeline. A branch is issued and predicted, transient instructions execute while its condition is pending, the branch resolves, and the squash follows. Below the timeline, two columns. Restored by the squash: register alias table, free list of physical registers, reorder-buffer entries, architectural registers, squashed store-buffer entries. Left behind: cache lines filled by transient loads, TLB entries, predictor and prefetcher updates, fill-buffer contents.](figures/squash.svg)

*Figure 3. A squash restores the architectural view and leaves the microarchitectural residue.*

### Question 19. How long is the transient window? {#window}

A core has a 224-entry reorder buffer, the size Intel gives for Skylake, and renames at most 4 instructions per cycle. The two oldest instructions in the ROB are a load that misses every cache and returns after 300 cycles and, right behind it, a conditional branch whose condition needs the loaded value. At most how many younger instructions can enter the window before the branch resolves? What if the condition hits in the L1 cache after 5 cycles? Why does a Spectre attacker flush the variable that holds the bound?

> [!SOLUTION] Show solution
>
> 1. Younger instructions are limited by the ROB entries left after the load and the branch, and by how many the front end can deliver before resolution:
>
>    $$
>    N \le \min(R - 2,\ w \cdot T).
>    $$
>
> 2. With $R = 224$, $w = 4$ and $T = 300$: $w \cdot T = 1200$, far more than the $222$ free entries, so the ROB fills and $N \le 222$. On Golden Cove, whose ROB Intel gives as 512 entries, the same miss allows up to 510.
> 3. With an L1 hit after 5 cycles, $w \cdot T = 4 \times 5 = 20$, so at most 20 instructions enter the window. Front-end and execution latencies make the real number smaller still.
> 4. A bounds-check bypass needs two dependent loads to execute in the window: one reads the secret, and the next uses it to index a probe array. Flushing the bound turns a 20-instruction window into a ROB-sized one. The load buffer, the store buffer, the reservation stations and the physical registers can each fill before the ROB does, so the bound is an upper limit ([how long the transient window lasts](/out-of-order-execution-for-attackers#window)).

<Quiz id="q6" />

### Question 20. Why can a faulting load leak? {#faulting-load}

A user program loads from a kernel address. The load faults, yet on some processors the Meltdown attack read kernel data exactly this way. Where in the pipeline is the fault taken, and what can happen before it? Why did the attack work on some processors and not others, and how is it fixed?

> [!SOLUTION] Show solution
>
> 1. Out-of-order cores take exceptions at retirement, so that they stay precise ([faults are taken at retirement](/out-of-order-execution-for-attackers#faults)). The ROB marks the faulting load, and the exception is raised only when that load reaches the head; then everything younger is squashed.
> 2. Between execution and retirement, some implementations let the load deliver its data to dependent instructions although the permission check has failed. Those instructions execute transiently and can encode the value in the cache, as in Question 18.
> 3. The architecture requires only the fault. Whether data reaches dependents before it is an implementation choice, and most AMD and Arm cores block it for user loads from kernel addresses, which is why the attack worked on some processors only.
> 4. Software fixed it by removing kernel mappings from the page tables user code runs with, at the cost of a page-table switch on every system call and interrupt (address-space identifiers avoid most of the TLB flushes). Later cores block the data in hardware and return nothing usable. [Meltdown and its relatives](/meltdown-and-fault-based-transients) covers the attack in full.

### Question 21. A predictor collision across processes {#gshare}

A gshare predictor has 1024 two-bit counters, indexed by `(PC >> 2) ^ history`, where the history holds the outcomes of the last 10 branches. A victim branch at `0x1238` runs with history `0b1011001110`. An attacker's branch at `0x5A34` runs in another process on the same core. Which counter does the victim use, and which history must the attacker build to share it? A BTB with 512 sets indexes with PC bits 2 to 10 and keeps an 8-bit partial tag from bits 11 to 18; do the branches at `0x401A3C` and `0x481A3C` collide?

> [!SOLUTION] Show solution
>
> 1. The index keeps the low 10 bits of `PC >> 2` and XORs them with the history. The attacker needs the history that turns its own PC bits into the victim's index, which is the victim's index XOR the attacker's PC bits:
>
>    ```python id="gshare-core"
>    # gshare: 1024 two-bit counters indexed by (PC >> 2) XOR the last 10 outcomes.
>    # BTB: 512 sets indexed by PC bits 2-10, with an 8-bit partial tag (bits 11-18).
>    PHT_BITS, BTB_SETS, TAG_BITS = 10, 512, 8
>    MASK = (1 << PHT_BITS) - 1
>
>
>    def gshare(pc, hist):
>        return ((pc >> 2) ^ hist) & MASK
>
>
>    def btb(pc):
>        return (pc >> 2) % BTB_SETS, (pc >> 11) & ((1 << TAG_BITS) - 1)
>
>
>    VICTIM_PC, VICTIM_HIST = 0x1238, 0b1011001110
>    SPY_PC = 0x5A34
>    target = gshare(VICTIM_PC, VICTIM_HIST)
>    spy_hist = target ^ ((SPY_PC >> 2) & MASK)      # the history that lands on the same counter
>    print(f"victim: PC bits {(VICTIM_PC >> 2) & MASK}, history {VICTIM_HIST}, index {target}")
>    print(f"spy:    PC bits {(SPY_PC >> 2) & MASK}, history {spy_hist} = {spy_hist:010b}, "
>          f"index {gshare(SPY_PC, spy_hist)}")
>    for name, pc in (("victim", 0x401A3C), ("spy", 0x481A3C)):
>        s, t = btb(pc)
>        print(f"BTB {name:6s} {pc:#x}: set {s}, tag {t}")
>    ```
>
>    ```text id="gshare-out"
>    victim: PC bits 142, history 718, index 576
>    spy:    PC bits 653, history 205 = 0011001101, index 576
>    BTB victim 0x401a3c: set 143, tag 3
>    BTB spy    0x481a3c: set 143, tag 3
>    ```
>
> 2. The victim uses counter $142 \oplus 718 = 576$. If the attacker runs branches that leave the history `0011001101` (205) and then executes its own branch, it updates and reads counter 576 too. It can train the counter towards taken, or read its state to learn the victim's direction, the idea behind BranchScope ([global history and gshare](/branch-predictors-for-attackers#gshare)).
> 3. The two BTB addresses differ only in bit 19, which is neither an index bit nor a tag bit, so both map to set 143 with tag 3. The attacker's entry supplies the predicted target when the victim's branch is fetched. This is the aliasing that Spectre v2 uses to inject a target, and that Jump over ASLR used to learn address bits. Full tags or tags that include the security domain remove it, at the cost of more bits per entry ([the BTB: index bits, partial tags and aliasing](/branch-predictors-for-attackers#btb)).

![On the left, the victim's PC bits, 142, and its history, 718, enter an XOR that gives index 576. On the right, the attacker's PC bits, 653, and its chosen history, 205, enter a second XOR that also gives 576. Both arrows point to the same two-bit counter in a pattern history table of 1024 entries drawn as a column.](figures/gshare.svg)

*Figure 4. Two branches in different processes reach one gshare counter because the attacker controls its own history.*

### Question 22. Flushing predictors: the defence and its cost {#ibpb}

To stop one process from steering another's predictions, an operating system can flush or isolate predictor state. Explain what IBPB, STIBP, enhanced IBRS and refilling the return stack buffer each stop, and why flushing the branch predictors on every context switch costs performance.

> [!SOLUTION] Show solution
>
> 1. **IBPB**, the indirect branch prediction barrier, guarantees that indirect branches after it are not predicted from targets learnt before it. Issued when the OS switches between processes that do not trust each other, it stops attacks across time on one hardware thread.
> 2. **STIBP**, single-thread indirect branch predictors, stops the sibling SMT thread from steering indirect predictions.
> 3. **IBRS** and its always-on form, **enhanced IBRS**, stop code in a less privileged mode from steering predictions in a more privileged mode, such as user code steering the kernel.
> 4. **Refilling the RSB** with harmless entries on a context switch or VM exit means that later returns do not consume entries the previous process left. Without it, an underflowing return stack on some Intel cores falls back to the BTB, which the attacker may have trained.
> 5. **The cost.** Predictor state is learnt, and a flush throws the learning away. After it, branches mispredict until the tables are retrained, and every misprediction refills the pipeline; the barrier instruction itself is also slow. Context switches are frequent, so systems issue IBPB selectively, for example only when switching to a process that asked for protection. Hardware that tags entries with a domain identifier avoids the flush altogether ([who shares which predictor](/branch-predictors-for-attackers#sharing), [the return stack buffer](/branch-predictors-for-attackers#rsb); [Spectre v2](/spectre-branch-target-injection-and-bhi) uses these controls).

## The memory pipeline, caches and shared state {#memory}

The last group covers the structures between the core and DRAM, ending with the map of what SMT siblings share and a design question.

### Question 23. Store buffer, aliasing and fill buffers {#store-buffer}

A store to address `0x1040` is still in the store buffer when a younger load reads `0x2040`. Does the load receive the stored value, and why might it still be delayed? Next, a load executes before an older store whose address is not yet known: what does the core do, and what happens if its guess is wrong? Finally, what lives in a line fill buffer, and why did that matter for MDS?

> [!SOLUTION] Show solution
>
> 1. Architectural forwarding needs the full addresses to match and the store to cover the load's bytes. The addresses differ, so the load reads `0x2040` from the cache.
> 2. Some cores compare only the low 12 bits at first. Here the difference is `0x1000`, which is 4096, and both addresses end in `0x040`, so the load is held back by a false dependence until the full comparison clears it. This 4K aliasing is visible in timing, and the Fallout attack showed that a partial match can also forward store data transiently ([partial address checks](/memory-pipeline-for-attackers#aliasing)).
> 3. With an unknown store address, a memory-dependence predictor guesses whether the load depends on the store, and usually lets it run early. When the store's address resolves and matches, the core detects a memory-ordering violation, squashes the load and everything younger, and re-executes them. In between, the load has used the old value, which is the window of speculative store bypass, Spectre v4 ([memory disambiguation](/memory-pipeline-for-attackers#disambiguation)).
> 4. Line fill buffers hold cache lines in flight between the L1 and the L2: misses, and some stores and evictions. An entry can still hold data from an earlier access, possibly by the sibling thread. The MDS attacks (RIDL, ZombieLoad) made faulting or assisted loads pick up such stale data transiently, and the fix was microcode that makes `VERW` clear these buffers, executed on every return to user mode at a cost on each switch ([miss handling and fill buffers](/memory-pipeline-for-attackers#fill-buffers); [MDS](/microarchitectural-data-sampling)).

<Quiz id="q7" />

### Question 24. Splitting an address, and what the attacker knows {#cache-split}

An L1 data cache has 32 KiB, 8 ways and 64-byte lines; one LLC slice has 2 MiB and 16 ways with the same line size. Split the physical address `0x1A2C4` for both. Why can the L1 be indexed with the virtual address without aliasing? Which LLC index bits does an unprivileged attacker with 4 KiB pages not know, and how many lines fill one LLC set?

> [!SOLUTION] Show solution
>
> 1. The number of sets is size divided by ways times line size:
>
>    $$
>    \begin{aligned}
>    \text{L1:}&\quad \frac{32768}{8 \times 64} = 64,\\
>    \text{LLC slice:}&\quad \frac{2097152}{16 \times 64} = 2048.
>    \end{aligned}
>    $$
>
>    With 64-byte lines the offset is bits 0 to 5. The L1 index is the next 6 bits, 6 to 11, and the LLC index the next 11 bits, 6 to 16.
> 2. By hand: $\texttt{0x1A2C4} \gg 6 = \texttt{0x68B} = 1675$. The offset is the low six bits, $\texttt{0x1A2C4} \mathbin{\&} 63 = 4$. The L1 set is $1675 \bmod 64 = 11$ and the L1 tag is $\texttt{0x1A2C4} \gg 12 = 26$. The LLC set is $1675 \bmod 2048 = 1675$ and the LLC tag is $\texttt{0x1A2C4} \gg 17 = 0$. The program checks the same split:
>
>    ```python id="split-core"
>    # Address splits for an L1 (32 KiB, 8 ways, 64-byte lines) and one LLC slice (2 MiB, 16 ways).
>    def split(addr, size, ways, line=64):
>        sets = size // (ways * line)
>        ob, ib = line.bit_length() - 1, sets.bit_length() - 1
>        return sets, addr & (line - 1), (addr >> ob) & (sets - 1), addr >> (ob + ib), ob + ib - 1
>
>
>    for name, size, ways in (("L1", 32 * 1024, 8), ("LLC slice", 2 * 1024 * 1024, 16)):
>        sets, off, idx, tag, top = split(0x1A2C4, size, ways)
>        print(f"{name}: {sets} sets, index bits 6-{top}; 0x1A2C4 -> offset {off}, set {idx}, tag {tag}")
>    ```
>
>    ```text id="split-out"
>    L1: 64 sets, index bits 6-11; 0x1A2C4 -> offset 4, set 11, tag 26
>    LLC slice: 2048 sets, index bits 6-16; 0x1A2C4 -> offset 4, set 1675, tag 0
>    ```
>
> 3. The L1's index and offset together are bits 0 to 11, exactly the offset within a 4 KiB page, which is the same in the virtual and the physical address. The cache can therefore start its lookup with the virtual address while the TLB translates, and two virtual names of one physical line always land in the same set. The condition is that size divided by ways is at most the page size: $32768/8 = 4096$. A 64 KiB, 8-way L1 would need bit 12, which translation can change ([which index bits an attacker knows](/caches-for-attackers#page-offset)).
> 4. The LLC set, 1675, is $26 \times 64 + 11$: bits 12 to 16 contribute 26 and bits 6 to 11 contribute the same 11 as the L1 set. An attacker with 4 KiB pages knows bits 6 to 11 and not bits 12 to 16, so each of its lines can be in any of $2^5 = 32$ sets of a slice, and the slice itself comes from a hash of higher bits. With 2 MiB pages it knows bits 0 to 20 and hence the set within the slice.
> 5. Filling one set takes as many congruent lines as it has ways, 16 here, all in the same slice and set ([sets, ways and the address split](/caches-for-attackers#geometry), [congruent addresses](/caches-for-attackers#congruent); the basic split is in [cache mapping](/cache-mapping)).

![Two horizontal bars split into fields, with bit numbers above. The L1 bar: tag from bit 12 up, index bits 6 to 11, offset bits 0 to 5. The LLC slice bar: tag from bit 17 up, index bits 6 to 16, offset bits 0 to 5. A bracket under both bars marks bits 0 to 11 as the page offset that the attacker knows from a 4 KiB page; in the LLC bar, bits 12 to 16 of the index lie outside it and are shaded as unknown.](figures/address-split.svg)

*Figure 5. The L1 index fits inside the page offset; the LLC index does not, so an attacker knows only part of it.*

### Question 25. Which line does tree-PLRU evict? {#plru}

A 4-way set starts empty and sees the accesses A, B, C, D, D, A, E, where E is a new line. Empty ways fill lowest first. Which line does true LRU evict for E, and which does tree-PLRU evict? Why does the difference matter to an attacker who builds eviction sets?

> [!SOLUTION] Show solution
>
> 1. **True LRU** evicts the line used longest ago. The last uses are B (second access), C (third), D (fifth) and A (sixth), so E evicts B.
> 2. **Tree-PLRU** keeps three bits for four ways: $b_0$ chooses a half, $b_1$ a way in the left half and $b_2$ a way in the right half, each pointing at the next victim. An access to a way sets every bit on its path to point away from it. A bit value of 0 points left, to the lower-numbered side, and 1 points right. A, B, C and D fill ways 0 to 3: B leaves $b_1 = 0$, and D leaves $b_0 = 0$ and $b_2 = 0$, so after D all three bits are 0. The hit on D leaves them so, and the hit on A (way 0) sets $b_0 = 1$ and $b_1 = 1$. For E, $b_0 = 1$ chooses the right half and $b_2 = 0$ chooses way 2, so E evicts C.
> 3. The key part is the tree-PLRU function below; the full program after this answer adds true LRU (`lru()`) and runs both:
>
>    ```python id="plru-core"
>    def plru(seq, w=4):
>        ways, b, out = [None] * w, [0, 0, 0], []        # b0 picks a half, b1 and b2 a way in it
>        for x in seq:
>            if x in ways:
>                v = ways.index(x)
>            elif None in ways:
>                v = ways.index(None)                    # empty ways fill first, lowest number first
>            else:
>                v = (0 if b[1] == 0 else 1) if b[0] == 0 else (2 if b[2] == 0 else 3)
>                out.append(ways[v])
>            ways[v] = x
>            b[0] = 1 if v < 2 else 0                    # point every bit on the path away from v
>            b[1 if v < 2 else 2] = 1 if v % 2 == 0 else 0
>        return out
>
>
>    SEQ = "ABCDDAE"
>    print(f"{' '.join(SEQ)}: true LRU evicts {lru(SEQ)[0]}, tree-PLRU evicts {plru(SEQ)[0]}")
>    ```
>
>    ```text id="plru-out"
>    A B C D D A E: true LRU evicts B, tree-PLRU evicts C
>    ```
>
> 4. Tree-PLRU only approximates recency, so the access order decides which line leaves. An attacker who primes a set and assumes true LRU may fail to evict the victim's line, or evict its own line instead. Eviction sets are therefore tested against the real policy, often with repeated or reordered accesses, and modern LLCs with adaptive policies need more of them ([replacement policies](/caches-for-attackers#replacement); [eviction sets](/eviction-sets-and-llc-attacks)).

<details><summary>Full program</summary>

```python id="plru-full"
# One 4-way set under true LRU and under tree-PLRU, for the access sequence A B C D D A E.
def lru(seq, w=4):
    s, out = [], []
    for x in seq:
        if x in s:
            s.remove(x)
        elif len(s) == w:
            out.append(s.pop(0))                    # least recently used is at the front
        s.append(x)
    return out


def plru(seq, w=4):
    ways, b, out = [None] * w, [0, 0, 0], []        # b0 picks a half, b1 and b2 a way in it
    for x in seq:
        if x in ways:
            v = ways.index(x)
        elif None in ways:
            v = ways.index(None)                    # empty ways fill first, lowest number first
        else:
            v = (0 if b[1] == 0 else 1) if b[0] == 0 else (2 if b[2] == 0 else 3)
            out.append(ways[v])
        ways[v] = x
        b[0] = 1 if v < 2 else 0                    # point every bit on the path away from v
        b[1 if v < 2 else 2] = 1 if v % 2 == 0 else 0
    return out


SEQ = "ABCDDAE"
print(f"{' '.join(SEQ)}: true LRU evicts {lru(SEQ)[0]}, tree-PLRU evicts {plru(SEQ)[0]}")
```

</details>

### Question 26. Why do cross-core attacks want an inclusive LLC? {#inclusive}

Flush+Reload and Prime+Probe across cores both work through the last-level cache. Why does an inclusive LLC help the attacker, and what changes when the LLC is non-inclusive? What does Flush+Reload need that Prime+Probe does not? On RISC-V, which instruction flushes a line, and who decides whether user code may use it?

> [!SOLUTION] Show solution
>
> 1. In an inclusive hierarchy every line in a core's private caches is also in the LLC. Evicting it from the LLC back-invalidates the private copies, so an attacker on another core can remove a line from the victim's L1 by filling the LLC set, and a flush removes it from every level.
> 2. In a non-inclusive LLC, as in Intel's server parts since Skylake-SP, an LLC eviction leaves private copies alone. Attacks then target the directory that tracks the private caches, which is inclusive of them, as Yan and colleagues showed in 2019.
> 3. Flush+Reload needs memory shared with the victim, such as library pages or deduplicated pages, and a way to flush a line. Prime+Probe needs only addresses congruent with the victim's line, so it works without shared memory.
> 4. On RISC-V, Zicbom provides `cbo.flush`, `cbo.clean` and `cbo.inval`. M-mode enables them for lower modes through the CBCFE and CBIE fields of `menvcfg`, and S-mode does the same for U-mode in `senvcfg`; on x86, `clflush` is available to user code ([inclusive last-level caches](/caches-for-attackers#inclusion), [flush instructions](/caches-for-attackers#flush); [coherence](/a-primer-on-cache-coherence-protocols)).

### Question 27. TLBs, prefetchers and DRAM banks {#dram}

Three short ones. (a) True or false: page-table entries can sit in the L1 data cache. (b) Why do cache attacks visit the lines of a probe array in a shuffled order? (c) A toy DRAM mapping takes the bank bits as $b_0 = a_{13} \oplus a_{16}$, $b_1 = a_{14} \oplus a_{17}$, $b_2 = a_{15} \oplus a_{18}$ and the row from bit 16 upwards. Which bank and row do `0x5A000` and `0x12000` map to, and what does alternating between them do to the row buffer?

> [!SOLUTION] Show solution
>
> 1. (a) True. The page-table walker reads entries through the data caches, and page-walk caches hold upper levels. The AnC attack used this to see which cache lines a walk touched and so recovered address bits hidden by ASLR ([page-walk caches](/tlbs-prefetchers-and-dram-as-shared-state#walk-caches), [AnC](/tlbs-prefetchers-and-dram-as-shared-state#anc)).
> 2. (b) Hardware prefetchers detect next-line and strided patterns and fetch lines the program has not touched yet. Visiting the probe lines in order would make lines look cached because the prefetcher brought them in. A shuffled order, with lines on different pages, gives the prefetcher no pattern ([hardware prefetchers](/tlbs-prefetchers-and-dram-as-shared-state#prefetchers)).
> 3. (c) `0x5A000` has bits 18, 16, 15 and 13 set: $b_0 = 1 \oplus 1 = 0$, $b_1 = 0 \oplus 0 = 0$, $b_2 = 1 \oplus 1 = 0$, so bank 0, and the row is `0x5A000 >> 16`, row 5. `0x12000` has bits 16 and 13 set: again every bank bit is 0, so bank 0, row 1.
> 4. Same bank, different rows: every access closes the open row and opens the other, a row-buffer conflict each time, slower than a hit to the open row. That timing difference lets an attacker recover the mapping functions (DRAMA), and the same alternating pattern is what Rowhammer hammers ([the row buffer](/tlbs-prefetchers-and-dram-as-shared-state#row-buffer), [address-mapping functions](/tlbs-prefetchers-and-dram-as-shared-state#mapping)).

### Question 28. What does SMT share, and what does isolation cost? {#smt}

Two threads run on the sibling hardware threads of one SMT core. Which structures are replicated, which are partitioned and which are competitively shared? A cloud provider must keep tenants apart. Compare disabling SMT, core scheduling and flushing state on every switch, with their costs.

> [!SOLUTION] Show solution
>
> 1. **Replicated** per thread: the architectural registers, the program counter and the register alias table, and on some cores the return stack buffer. **Partitioned**, split between the threads (statically on many Intel cores): the reorder buffer and the load and store buffers. **Competitively shared**: the L1 caches, the L2, the TLBs, the branch predictors, the execution ports and units, and the fill buffers ([replicated, partitioned and shared](/smt-and-shared-microarchitectural-state#three-kinds)).
> 2. Each shared structure is a channel between siblings: port contention (PortSmash), L1 Prime+Probe, TLB contention (TLBleed) and fill-buffer sampling (MDS); [the map of shared state](/smt-and-shared-microarchitectural-state#map) lists each row.
> 3. **Disabling SMT** removes every sibling channel at once. It costs the throughput SMT added, which depends on the workload, and halves the hardware threads a provider can sell.
> 4. **Core scheduling** lets siblings run only tasks of the same trust group, such as two vCPUs of one VM, and idles a sibling otherwise. It keeps most of the throughput but costs idle slots and scheduler complexity.
> 5. **Flushing** (the L1 data cache on VM entry, `VERW` for buffers, IBPB) covers sharing over time on one thread. It does nothing against a sibling running at the same moment, so it complements the other two ([isolation options and their cost](/smt-and-shared-microarchitectural-state#isolation)).

![An SMT core drawn as one box with two hardware threads, T0 and T1, at the top. Replicated structures, drawn twice, one per thread: architectural registers and program counter, register alias table. Partitioned structures, drawn as one box split down the middle: reorder buffer, load buffer, store buffer. Competitively shared structures, drawn once across the core: L1 instruction and data caches, TLBs, branch predictors, execution ports, fill buffers, L2 cache.](figures/smt-sharing.svg)

*Figure 6. What two SMT siblings own, split and fight over. LB and SB are the load and store buffers.*

<Quiz id="q8" />

### Question 29. Whiteboard: two tenants on one core {#whiteboard}

A final design question. Two mutually distrusting tenants share an SMT-capable RISC-V application core, its LLC and its DRAM, under a trusted hypervisor. Tenant A runs AES with a lookup-table implementation. Starting from the threat model, list the paths through which tenant B could learn A's key, and give for each the cheapest defence and its cost.

> [!SOLUTION] Show solution
>
> 1. **Threat model.** The asset is A's AES key. The attacker is unprivileged code in another VM on the same machine; it can run code, time it and share every microarchitectural structure. The hypervisor and hardware are trusted. The property is that B cannot recover the key from timing; physical attacks are out of scope.
> 2. **Table lookups through the caches.** Key-dependent addresses leave footprints in the L1 (sibling thread) and the LLC (any core). The cheapest defence removes the cause: AES with the scalar cryptography instructions of Zkn, which a Zkt core runs in data-independent time, or a bitsliced constant-time implementation. The instructions are usually faster than tables, and bitslicing costs some speed ([the Zkt promise](/riscv-security-extensions-map#zkt)).
> 3. **SMT siblings.** Ports, the L1 and the TLBs carry information while both run. Core scheduling keeps B off A's sibling at the cost of idle slots; disabling SMT costs more throughput.
> 4. **Predictors and transient execution.** B can train predictors to make A's code run gadgets transiently. Flush or partition predictors on VM switches and use speculation barriers in A's sensitive code; both cost performance on every switch.
> 5. **DRAM.** Row-buffer conflicts reveal coarse access patterns, and Rowhammer threatens integrity. Constant-time AES leaves no key-dependent DRAM pattern; integrity needs memory with ECC and refresh-based defences.
> 6. **Clock access.** Withholding `cycle` from guests raises B's cost and does not remove any channel, as Question 16 showed.
> 7. Rank the answers: constant-time code removes the key from every timing channel at once and is the first defence; isolation (core scheduling, flushing) then covers what code cannot, such as transient execution. Interviewers then ask how you would test the result, which leads to leakage tests in [testing for timing leaks](/testing-for-timing-leaks-welch-and-dudect).

## From here to cryptography in hardware {#next}

These twenty-nine questions cover the attacker's view of a system and of a core. Part III turns to what the attacker is usually after, keys and the cryptographic computations that use them, beginning with [cryptography essentials for hardware security](/crypto-essentials-for-hardware-security): what a key's security strength means, why nonces must not repeat, and where in a key's life hardware has to help.
