---
title: "The RISC-V Hypervisor Extension in Interview Questions"
slug: "hypervisor-interview-questions"
date: "2026-12-22"
updated: "2026-12-22"
description: "Eighteen interview questions on the RISC-V hypervisor extension, from why it exists to the design of a minimal hypervisor, each with a worked answer. A small bare-metal hypervisor on QEMU confirms the answers that a machine can show."
tags: [risc-v, hypervisor, h-extension, virtualization, interview-questions, two-stage-translation, guest-page-faults, interrupts, practice]
series: "riscv"
series_order: 40
teaches: [hypervisor-question-bank]
mentions: [trap-and-emulate, nested-paging, hardware-assisted-virtualization, two-dimensional-walk-cost, htinst-transformed-instructions, hvip-injection, vtw-vtsr-vtvm, hlv-hlvx-hsv]
prerequisites: [build-a-tiny-hypervisor-2]
merged_from: []
---

Interviews for hypervisor, firmware and kernel roles on RISC-V come back to a small set of questions. Why does the hypervisor extension exist at all, which mode takes a given trap, what does a TLB miss cost under two stages of translation, and how does a hypervisor emulate a device it never maps? This chapter collects eighteen of them, ordered roughly as Part V of this series teaches the material. Each question is stated in a few lines, and a full answer sits in a box underneath, so you can work out your own answer first and then compare.

A good answer names the mechanism, says what it costs, and says what would go wrong without it. Several questions ask for a number. Their inputs are round numbers chosen to keep the arithmetic easy, and each question says which of them are assumptions. One section runs a small bare-metal hypervisor on QEMU that reports every exit of its guest, which confirms the answers a machine can show.

**Prerequisites:** the general theory of [virtualization](/protection-virtual-everything), and the chapters of Part V from [the H extension's modes and CSRs](/h-extension-modes-and-csrs) to [Build a tiny hypervisor II](/build-a-tiny-hypervisor-2). Everything is RV64 with the H extension.

## Why the H extension exists {#why-h}

The first two questions are about the design as a whole. Interviewers use them to find out whether a candidate knows what problem the extension solves, before asking about any register.

### Question 1. Why add H when the base ISA can already trap a guest kernel? {#trap-or-assist}

The base privileged architecture can be virtualized without the H extension. A guest kernel run in U-mode traps on every privileged instruction, and the `mstatus` bits TVM, TW and TSR let M-mode trap an S-mode kernel's `satp` accesses, `sfence.vma`, `wfi` and `sret`. Describe the two ways a hypervisor could use these, and explain what the H extension adds.

Then put a number on the first way. Assume a guest process makes 50,000 system calls per second, that each system call costs 8 traps to the hypervisor (the `ecall`, 6 supervisor CSR instructions on the guest kernel's entry and return path, and the final `sret`), and that one trap costs 2 µs. What fraction of one hart do the traps take, and what is the highest system-call rate the hart could sustain? How many exits does the same workload cause when the guest kernel runs in VS-mode?

> [!SOLUTION] Show solution
>
> 1. **Classic trap-and-emulate.** The hypervisor runs in S-mode and the guest kernel in U-mode. RISC-V satisfies the condition of [Popek and Goldberg](/protection-virtual-everything#popek-goldberg): every instruction that reads or changes privileged state is itself privileged, so in U-mode it raises an illegal-instruction exception. The guest kernel's accesses to `sstatus`, `sepc`, `stvec`, `satp` and the rest, its `sret` and its `sfence.vma` all trap, and the hypervisor performs each one on a copy of the register that it keeps for the guest. A guest process also runs in U-mode, so its `ecall` traps to the hypervisor first, which must reflect it into the guest kernel by writing the guest's copies of `sepc` and `scause` and jumping to the guest's `stvec`.
> 2. The cost of that, with the assumed numbers:
>
>    $$
>    \begin{aligned}
>    50{,}000 \times 8 &= 400{,}000 \text{ traps/s},\\
>    400{,}000 \times 2\ \mu\text{s} &= 0.8 \text{ s per second}.
>    \end{aligned}
>    $$
>
>    The traps take 80% of the hart before the guest kernel has done any real work. One system call costs $8 \times 2\ \mu\text{s} = 16\ \mu\text{s}$ in traps, so even a guest that did nothing else could make at most $1\text{ s} / 16\ \mu\text{s} = 62{,}500$ system calls per second.
> 3. **A hypervisor in M-mode.** The privileged specification describes TVM as a way to run a guest kernel in real S-mode instead of U-mode. The hypervisor sits in M-mode, the guest kernel's CSR accesses no longer trap, and only the operations that touch translation (`satp`, `sfence.vma`) trap, which gives the hypervisor the hooks it needs to keep shadow page tables. TW traps `wfi`, and TSR traps `sret`, which matters mainly for M-mode code that emulates the H extension itself. This way is cheaper, but it leaves three problems. Memory still needs [shadow page tables](#shadow-or-nested), with a trap on every write to a guest page table. The hypervisor runs in M-mode, which has no address translation of its own and is meant for firmware. And there is only one set of S-mode registers on the hart, so a host operating system and a guest kernel cannot both use S-mode; a type-2 design, such as Linux hosting guests, does not fit.
> 4. **What H adds.** HS-mode is S-mode with extra CSRs and instructions, so a host kernel or a hypervisor runs there with its own `satp`, `stvec` and the rest. A guest kernel runs in VS-mode, where its accesses to the supervisor CSRs reach a second set of registers, the VS CSRs, so they do not trap. The G stage translates guest physical addresses in hardware and replaces the shadow tables. `hedeleg` and `hideleg` send a guest's own exceptions and interrupts straight to the guest kernel. The privileged specification states the aim in one sentence: the extension improves virtualization performance by reducing the frequency of traps.
> 5. For the workload above, the count in VS-mode is 0 exits. The `ecall` from VU-mode is delegated to the guest kernel, the CSR instructions reach the VS CSRs, and `sret` returns within the guest. The hot paths of a kernel stop costing exits, and that is the main reason hardware assistance replaced trap-and-emulate.

### Question 2. Where does the host kernel run? {#host-kernel}

On Arm, the hypervisor level EL2 first had its own, smaller set of system registers, so a host kernel such as Linux could not simply run there; Arm later added the Virtualization Host Extensions (VHE) so that it can. Why did RISC-V never need such an extension? Where does KVM run on RISC-V, and is a Linux host with KVM a type-1 or a type-2 hypervisor?

> [!SOLUTION] Show solution
>
> 1. On RISC-V the hypervisor level is S-mode itself. HS-mode acts the same as S-mode, with additional CSRs and instructions, and the privileged specification says that an ordinary S-mode operating system runs unmodified in HS-mode. Linux therefore boots in HS-mode with its usual `satp`, `stvec` and `sstatus`, and KVM is part of that kernel. When KVM runs a guest, it writes the guest's state into the VS CSRs (`vsstatus`, `vsatp`, ...), sets `hgatp`, and enters VS-mode with `sret`.
> 2. Before VHE, the Arm host kernel ran at EL1 next to its guests' kernels, and KVM needed a small piece of code at EL2 to switch between them, so every exit crossed between EL2 and EL1 one more time. VHE lets the host kernel run at EL2 and redirects its accesses to EL1 system registers to the matching EL2 registers. RISC-V has had that arrangement from the start: the host kernel and the hypervisor share HS-mode, and the guest's supervisor state is a separate copy that the hypervisor reaches by name.
> 3. The privileged specification says the extension supports both type-1 and type-2 hypervisors. A type-1 hypervisor runs directly on the hardware, and a type-2 hypervisor runs on a host operating system. KVM is part of a kernel that runs on the hardware in HS-mode, which is why it is often called type 1, and that kernel is a complete operating system, which is why it is often called type 2. The label settles little.
> 4. Where each exit is handled matters more. KVM handles some exits in the kernel, such as SBI calls and timer programming, and returns others to a user-space program such as QEMU, which emulates most devices; each of those costs a second round trip through the kernel. That choice changes the cost of every emulated device access ([I/O and the cost of an exit](/protection-virtual-everything#io-virtualization)).

<Quiz id="q1" />

## Modes, CSRs and trap routing {#modes}

Figure 1 summarises the machine these questions assume: five modes on one hart, two stages of translation when V=1, and three places a guest's trap can go. The background is in [VS CSRs](/h-extension-modes-and-csrs#vs-csrs) and [trap routing with `hedeleg` and `hideleg`](/h-extension-modes-and-csrs#trap-routing).

![Left, a privilege ladder with M-mode on top; below it, with V=0, HS-mode and U-mode; below them, with V=1, VS-mode and VU-mode. Arrows show where a trap from VS-mode or VU-mode goes: to M-mode unless medeleg or mideleg delegates it, then to HS-mode unless hedeleg or hideleg delegates it, then to VS-mode. Right, two translation paths: with V=0, a virtual address goes through satp to a physical address; with V=1, a guest virtual address goes through vsatp (the VS stage) to a guest physical address, and through hgatp (the G stage) to a host physical address.](figures/modes-and-stages.svg)

*Figure 1. The five modes, where a guest's trap goes, and the two stages of translation.*

### Question 3. What does the V bit change? {#v-bit}

A hart that implements the H extension has a virtualization mode V next to its privilege level. List what changes when the hart goes from HS-mode (V=0) to VS-mode (V=1), and what stays the same.

> [!SOLUTION] Show solution
>
> 1. With V=0 the hart is in M-mode, HS-mode or U-mode; with V=1 it is in VS-mode or VU-mode, so there are five modes in all ([the V bit and five modes](/h-extension-modes-and-csrs#v-bit)). VS-mode has the nominal privilege of S, and VU-mode that of U, and both are less privileged than HS-mode.
> 2. **CSR names.** With V=1, an instruction that names a supervisor CSR (`sstatus`, `sie`, `stvec`, `sscratch`, `sepc`, `scause`, `stval`, `sip`, `satp`) reaches the matching VS CSR instead (`vsstatus`, ..., `vsatp`). The HS-level registers keep their values and do not affect the guest.
> 3. **Translation.** With V=1 every guest access passes through two stages: the VS stage rooted in `vsatp`, which the guest controls, and the G stage rooted in `hgatp`, which the hypervisor controls.
> 4. **Traps.** A trap taken with V=1 goes to M-mode, HS-mode or VS-mode according to `medeleg`/`mideleg` and then `hedeleg`/`hideleg`. Instructions that HS-mode could execute but the guest may not raise a virtual-instruction exception, cause 22, instead of an illegal-instruction exception, cause 2. Three new interrupts (VS software, timer and external, 2, 6 and 10) exist for the guest.
> 5. **Time.** Reading `time` with V=1 returns `time + htimedelta`.
> 6. **What stays the same.** The instruction set, the 32 integer registers, the encodings and the page-table formats are unchanged. The U bit in the guest's own page tables still separates its kernel from its processes, because VS and VU differ in the same way as S and U. A guest kernel written for S-mode runs in VS-mode without modification.

### Question 4. Which CSR does each access reach? {#csr-aliasing}

A guest kernel in VS-mode executes each of the instructions below. Say what each one does: which register it reaches, or which exception it raises and who takes it. M-mode has delegated causes 2 and 22 to HS-mode in `medeleg`, and the hypervisor has delegated no exceptions in `hedeleg` that these instructions could raise.

- (a) `csrw stvec, t0`
- (b) `csrw sscratch, t0`
- (c) `csrr t0, hstatus`
- (d) `csrr t0, mstatus`
- (e) `csrr t0, vsstatus`

Then, in HS-mode after the guest exits, what do `csrr t0, sepc` and `csrr t0, vsepc` return?

> [!SOLUTION] Show solution
>
> 1. (a) and (b) reach `vstvec` and `vsscratch`. Nothing traps, and the hypervisor never learns of them. This is what lets an unmodified guest kernel install its trap vector and its scratch pointer as it would on real hardware.
> 2. (c) raises a virtual-instruction exception, cause 22. HS-mode could read `hstatus`, so the instruction is valid at the hypervisor level and is refused only because V=1, which is exactly the case the virtual-instruction exception exists for. The trap goes to HS-mode, since `hedeleg` bit 22 is read-only zero.
> 3. (d) raises an illegal-instruction exception, cause 2. `mstatus` is a machine-level CSR, which HS-mode could not read either, so the instruction is illegal at every level below M. It goes to HS-mode here because `hedeleg` bit 2 is clear; a hypervisor that set that bit would let the guest kernel handle its own illegal instructions.
> 4. (e) raises a virtual-instruction exception, cause 22, too. While V=1 the guest reaches its VS CSRs only through the supervisor names, and naming a VS CSR directly is an access to a hypervisor-level register.
> 5. In HS-mode, `sepc` holds the guest pc of the instruction that caused the exit, written by the trap into HS-mode. `vsepc` holds whatever the guest last wrote there or the pc of the last trap the guest took itself; the trap into HS-mode leaves it alone. A hypervisor that runs several vCPUs saves and reloads all the VS CSRs on each switch, because the hart has only one copy.
> 6. The probe on QEMU in [a later section](#probe) runs (a) to (d) and shows the causes.

### Question 5. Who takes each trap? {#delegation}

M-mode has delegated to HS-mode the exceptions 2, 3, 8, 10, 12, 13, 15 and 20 to 23. The VS-level interrupts are always delegated past M-mode, because their bits in `mideleg` are read-only one. M-mode has also delegated the supervisor interrupts 1, 5 and 9 in `mideleg`. The hypervisor sets bits 3, 8, 12, 13 and 15 of `hedeleg` and bits 2, 6 and 10 of `hideleg`. What value does it write to `hedeleg`? Then say which mode takes each event, and with which cause.

- (a) A guest process makes a system call.
- (b) The guest kernel calls the SBI.
- (c) A guest process loads from an address its own page table does not map.
- (d) A guest process loads from a guest physical page that the G stage does not map.
- (e) The guest kernel executes an illegal instruction.
- (f) The guest kernel executes `ebreak`.
- (g) The hypervisor asserts a VS-level timer interrupt while the guest runs with interrupts enabled.
- (h) The host's own S-level timer interrupt arrives while the guest runs.

> [!SOLUTION] Show solution
>
> 1. The value is the sum of the chosen bits:
>
>    $$
>    \begin{aligned}
>    &2^{3} + 2^{8} + 2^{12} + 2^{13} + 2^{15}\\
>    &\quad= 45{,}320 = \texttt{0xb108}.
>    \end{aligned}
>    $$
>
> 2. The answers, with the rule behind each:
>
> | Event | Cause | Taken by | Why |
> |---|---|---|---|
> | (a) system call | 8 | VS | delegated in `hedeleg` |
> | (b) SBI call | 10 | HS | `hedeleg` bit 10 is read-only zero |
> | (c) unmapped GVA | 13 | VS | an ordinary page fault, delegated |
> | (d) unmapped GPA | 21 | HS | guest-page faults never go to VS |
> | (e) illegal instruction | 2 | HS | bit 2 of `hedeleg` is clear |
> | (f) `ebreak` | 3 | VS | delegated |
> | (g) VS timer | 6, seen as 5 | VS | delegated in `hideleg` |
> | (h) host timer | 5 | HS | not delegated, always enabled |
>
> 3. Three rows deserve a second look. In (g) the guest sees an ordinary supervisor timer interrupt: a delegated VS-level interrupt is translated, so `vscause` reads 5 instead of 6, and an unmodified kernel handles it. In (h) the guest's `vsstatus.SIE` does not matter. Interrupts for a mode more privileged than the current one are always globally enabled, so the host's tick takes the hart back from the guest at once. In (e) the hypervisor may emulate the instruction or inject an illegal-instruction exception into the guest by writing the guest's `vsepc`, `vscause` and `vstval` and resuming it at `vstvec`.
> 4. Delegation is a chain. If M-mode had not delegated cause 21 in `medeleg`, the load guest-page fault in (d) would go to M-mode, with `mstatus.MPV` = 1, the guest physical address in `mtval2` and the instruction information in `mtinst`. A hypervisor in HS-mode cannot fix that with `hedeleg`; it needs firmware that delegates the guest causes to it.
> 5. The probe in [a later section](#probe) delegates only breakpoints in `hedeleg`; its guest handles its own `ebreak` without an exit, and the other events exit with the causes in this table.

<Quiz id="q2" />

## Memory: two stages, VMIDs and fences {#memory}

Memory questions in interviews usually start with shadow paging, move on to the cost of a TLB miss under two stages, and end with what has to be flushed and when. The background is in [Two-stage translation](/two-stage-translation), with [its fences](/two-stage-translation#hfence) and [VMIDs](/two-stage-translation#hgatp), and [Guest page faults and HLV](/guest-page-faults-and-hlv).

### Question 6. Shadow paging or nested paging? {#shadow-or-nested}

Explain how a hypervisor would translate a guest's memory with shadow page tables if the G stage did not exist. What must it intercept, and why must it write-protect the guest's page-table pages? Then compare the costs. Assume a guest with Sv39 takes 1,000,000 TLB misses and writes its page tables 20,000 times per second, that one read of a page-table entry costs 10 ns, and that one trap costs 2 µs. Compare shadow paging with [nested paging](/two-stage-translation#walk-cost) (Sv39 over Sv39x4), first with 4 KiB G-stage leaves and then with 2 MiB G-stage leaves. At what write rate do shadow paging and nested paging with 4 KiB leaves cost the same?

> [!SOLUTION] Show solution
>
> 1. The MMU walks one table. The hypervisor therefore builds, for each guest address space, a **shadow table** that maps guest virtual addresses straight to host physical ones. It reads the guest's entry for an address, translates the guest physical address with its own map, and writes the combined entry into the shadow. The shadow's root, never the guest's, goes into the real `satp`.
> 2. It must intercept three things. A write to `satp` means the guest switched address spaces, so the shadow for the new one must be installed. An `sfence.vma` is the guest saying that it changed a mapping. Both trap, either because the guest kernel runs in U-mode or because M-mode set TVM. The third, a plain store into a page-table page, does not trap by itself, because it is an ordinary store. The hypervisor maps every page that holds a guest page table read-only in the shadow, so that each such store faults and the hypervisor can update the shadow entry. Without that, the guest could unmap a page it gave away and keep using it through a stale shadow entry. The hypervisor must also copy the accessed and dirty bits from the shadow entries back into the guest's, because the guest's kernel relies on them.
> 3. The costs. A shadow table is an ordinary Sv39 table, so a miss reads 3 entries, and every page-table write traps:
>
>    $$
>    \begin{aligned}
>    10^{6} \times 3 \times 10\ \text{ns} &= 30\ \text{ms},\\
>    20{,}000 \times 2\ \mu\text{s} &= 40\ \text{ms}.
>    \end{aligned}
>    $$
>
>    That is 70 ms per second, 7% of the hart.
> 4. Nested paging costs nothing for the writes. With 4 KiB leaves a miss reads up to 15 entries ([Question 7](#walk-cost)), $10^{6} \times 15 \times 10$ ns = 150 ms per second, 15%. With 2 MiB leaves it reads 11, so 110 ms, 11%. For this workload shadow paging is cheaper.
> 5. Nested paging spends $(15 - 3) \times 10 = 120$ ns more per miss, 120 ms per second here, and shadow paging spends 2 µs per write, so the two break even at
>
>    $$\frac{120\ \text{ms}}{2\ \mu\text{s}} = 60{,}000\ \text{writes/s}.$$
>
> 6. A workload that creates processes often writes far more entries than that, since every `fork()` copies a page table. Real processors also cache entries of both walks, which cuts the miss cost of nested paging well below the worst case counted here. That is why nested paging won, and why the H extension has a G stage instead of more traps.

### Question 7. How many reads does a TLB miss cost? {#walk-cost}

A guest uses Sv39 and the G stage uses Sv39x4. On a TLB miss with nothing cached, how many page-table entries does the hardware read to translate one guest virtual address? Give the general formula, then the counts for Sv48 over Sv48x4, for Sv39 over Sv39x4 with 2 MiB and with 1 GiB G-stage leaves, and for a guest 2 MiB page over 2 MiB G-stage leaves.

> [!SOLUTION] Show solution
>
> 1. The guest's walk has $n$ levels, and each of its table pointers is a guest physical address. Before the hardware can read a guest page-table entry, it must translate that entry's address through the G stage, which takes $m$ reads, and then read the entry itself. The final guest physical address, of the data, needs one more G-stage walk:
>
>    $$n(m + 1) + m = (n + 1)(m + 1) - 1.$$
>
> 2. Sv39 over Sv39x4 has $n = m = 3$, so $4 \times 4 - 1 = 15$ reads. Sv48 over Sv48x4 has $n = m = 4$, so $5 \times 5 - 1 = 24$ reads. A native Sv39 walk reads 3.
> 3. A 2 MiB G-stage leaf ends each G-stage walk one level early, so $m = 2$ and $4 \times 3 - 1 = 11$ reads. A 1 GiB leaf gives $m = 1$ and $4 \times 2 - 1 = 7$ reads.
> 4. If the guest also maps the data with a 2 MiB page, its walk has $n = 2$ levels, and over 2 MiB G-stage leaves the count is $3 \times 3 - 1 = 8$.
> 5. Large G-stage pages help twice. They shorten every G-stage walk, and they let a TLB entry cover more memory, because a cached translation from a guest virtual address to a host physical address can only cover a range that is contiguous in both stages, so the smaller of the two page sizes decides. A hypervisor that backs guest RAM with 2 MiB host chunks and maps them with 2 MiB leaves gets both.

### Question 8. What are the VMID and the ASID for? {#vmid}

The TLB caches translations from guest virtual to host physical addresses. Which identifier tells two guest processes apart, and which tells two virtual machines apart? What goes wrong if two virtual machines share a VMID? How many VMIDs can `hgatp` hold at most, and what does a hypervisor do when it runs more virtual machines than that, or when the hart implements no VMID bits at all?

> [!SOLUTION] Show solution
>
> 1. The ASID in `vsatp` is chosen by the guest kernel and separates the guest's processes. The VMID in `hgatp` is chosen by the hypervisor and separates virtual machines. The privileged specification describes the effective tag of a guest translation as the combination of the two.
> 2. Guests choose their ASIDs independently, so two guests may both run a process with ASID 1. If they also shared a VMID, a translation that guest A's process left in the TLB could match a lookup by guest B's process, and B would read or write A's host memory. The hypervisor would have to flush on every switch between the two, which costs the time the tag was meant to save.
> 3. The VMID field is bits 57:44 of `hgatp`, and the specification allows at most 14 VMID bits for Sv39x4, Sv48x4 and Sv57x4, so at most $2^{14} = 16{,}384$ VMIDs. The number actually implemented, VMIDLEN, may be anything from 0 up; software finds it by writing ones to the field and reading `hgatp` back.
> 4. With more virtual machines than VMIDs, the hypervisor recycles them as kernels recycle ASIDs: before giving a VMID to a new virtual machine, it executes `hfence.gvma` with `rs2` = that VMID and, with that VMID in `hgatp`, `hfence.vvma` with `x0`, `x0`, because `hfence.gvma` need not flush cached VS-stage translations. Then nothing the old owner cached can match. With VMIDLEN 0 every virtual machine has the same tag, and the hypervisor must flush both the G-stage translations (`hfence.gvma`) and the guest's VS-stage translations (`hfence.vvma`) on every switch between virtual machines.
> 5. The world switch has one more trap of its own. `vsatp` and `hgatp` cannot be changed together atomically, and a speculating hart could otherwise cache the old guest's VS-stage translations under the new guest's VMID. The specification therefore recommends writing zero to `vsatp`, then switching `hgatp`, and only then writing the new `vsatp`.

### Question 9. Which fence? {#fences}

For each situation, say which fence the hypervisor or the guest must execute, with which operands, or say that none is needed from the hypervisor.

- (a) The hypervisor removes the G-stage mapping of the guest page at guest physical address 0x80400000 from the virtual machine with VMID 5.
- (b) The guest kernel changes one of its own page-table entries and executes `sfence.vma`.
- (c) The guest kernel asks the SBI to flush a guest virtual address on its other vCPUs.
- (d) The hypervisor gives VMID 5 to a new virtual machine after the old one has exited.
- (e) The hypervisor changes `hgatp.MODE` for a VMID.

> [!SOLUTION] Show solution
>
> 1. (a) `hfence.gvma` with the guest physical address shifted right by 2 bits in `rs1` and the VMID in `rs2`:
>
>    $$\texttt{0x80400000} \gg 2 = \texttt{0x20100000}.$$
>
>    The shift is the same as for `htval` and for addresses in page-table entries, and it lets a 32-bit register hold a 34-bit guest physical address on RV32. Many processors cache combined translations from guest virtual to host physical addresses, which are not tagged by guest physical address, and simply flush every entry of that VMID.
> 2. (b) Nothing is needed from the hypervisor. In VS-mode `sfence.vma` works on the guest's VS-stage translations for the current VMID, without an exit, unless the hypervisor set `hstatus.VTVM` to trap it.
> 3. (c) The guest's SBI call is an exit, cause 10. For each target vCPU, the hypervisor runs `hfence.vvma` with that guest virtual address on the hart where the vCPU runs, with that virtual machine's VMID in `hgatp`, since `hfence.vvma` applies to the VMID currently in `hgatp`. A vCPU that is not running at the time can be flushed before it next runs.
> 4. (d) `hfence.gvma` with `rs1` = `x0` and `rs2` = 5, then, with VMID 5 in `hgatp` and `vsatp` zero, `hfence.vvma` with `x0`, `x0`: the first removes the old owner's G-stage and combined translations, and the second removes its VS-stage translations, which `hfence.gvma` is not required to flush.
> 5. (e) `hfence.gvma` with `rs1` = `x0` (and `rs2` either `x0` or the VMID). The specification requires it even when the old or the new mode is Bare.
> 6. Both hypervisor fences raise a virtual-instruction exception if a guest executes them, so a guest cannot flush another guest's translations.

### Question 10. A guest-page fault, step by step {#guest-fault}

A hypervisor [backs guest RAM lazily](/guest-page-faults-and-hlv#first-touch): it maps a guest physical page only when the guest first touches it. The guest kernel executes `sd a0, 8(a2)` with 0x5000 in `a2`. The guest's own page table maps the guest virtual page 0x5000 to the guest physical page 0x9000 (friendly addresses), and the G stage has no entry for that page yet. Which exception occurs, what do `stval`, `htval` and `hstatus.GVA` hold, and how does the hypervisor recover the guest physical address? List the steps of the handler. How does the answer change if the guest's page-table page itself, at guest physical address 0xa000, is the page that is not backed yet?

> [!SOLUTION] Show solution
>
> 1. The store's VS-stage translation succeeds and gives the guest physical address 0x9008, but its G-stage translation fails, so the hart raises a store/AMO guest-page fault, cause 23, which always goes to HS-mode (or M-mode). The registers:
>
>    $$
>    \begin{aligned}
>    \texttt{stval} &= \texttt{0x5008},\\
>    \texttt{htval} &= \texttt{0x9008} \gg 2 = \texttt{0x2402}.
>    \end{aligned}
>    $$
>
>    `hstatus.GVA` is 1, because `stval` holds a guest virtual address.
> 2. `htval` drops the two low bits of the address. For an ordinary guest-page fault they are the same as the two low bits of `stval`, since translation never changes the offset within a page:
>
>    $$
>    \begin{aligned}
>    &(\texttt{0x2402} \ll 2) \mathbin{|} (\texttt{0x5008} \mathbin{\&} 3)\\
>    &\quad= \texttt{0x9008}.
>    \end{aligned}
>    $$
>
>    A lazy-memory handler needs only the page, 0x9000, so the low bits rarely matter; a device emulator needs the exact address. `htval` may also be 0, which means the hardware gave no address, and then the hypervisor must walk the guest's page table itself with `stval`.
> 3. The handler checks that 0x9000 lies inside the guest's RAM, takes a free host page and zeroes it, writes a G-stage leaf with V, R, W, X, U, A and D set (G-stage leaves need U = 1, because every G-stage access is checked as a U-mode access), and executes `hfence.gvma` for that address and VMID. It then resumes the guest without changing `sepc`, so the `sd` runs again and succeeds.
> 4. If the guest's page-table page is the one that is missing, the fault happens during the VS-stage walk, before the store's own address is known. It is still reported as a store guest-page fault, cause 23, because faults are reported for the original access type. `stval` still holds 0x5008, but `htval` now holds the address of the page-table entry that could not be read, shifted right by 2, and its two low bits are zero. `htinst` holds a special pseudoinstruction, 0x3000 for a 64-bit read done for VS-stage translation (or 0x3020 for a write that updates A or D bits). The handler backs page 0xa000 the same way and resumes; the store then faults a second time if page 0x9000 is still missing.

<Quiz id="q3" />

<Quiz id="q4" />

## Emulating devices {#devices}

A hypervisor leaves device pages out of the G stage, so every guest access to a device register is a guest-page fault that the hypervisor must emulate. These questions are about doing that correctly and about doing it less often. The mechanism is taught in [Trap-and-emulate MMIO](/trap-and-emulate-mmio), and [its exit count](/trap-and-emulate-mmio#two-exits) is the starting point for Question 12.

### Question 11. htinst or HLVX? {#htinst}

On a guest-page fault caused by a load or a store, the hypervisor must know the access width, whether a load sign-extends, which register is read or written, and how long the instruction is. Where can it get that information? The guest executes `lbu a0, 5(a1)`, encoded as 0x0055c503, against the emulated UART. What does `htinst` hold if the hart writes [the transformed instruction](/trap-and-emulate-mmio#htinst)? What does it hold for `c.lw a0, 4(a1)`? When `htinst` is zero, why does the hypervisor [read the instruction with `hlvx.hu`](/trap-and-emulate-mmio#fetch) instead of `hlv.hu` or an ordinary load?

> [!SOLUTION] Show solution
>
> 1. The hart may write `htinst` with a **transformed instruction**: for a load, the same opcode, `funct3` and `rd` as the trapping instruction, with the immediate set to zero and the `rs1` field replaced by an address offset, which is nonzero only for a misaligned access. For a store, `rs2`, `funct3` and the opcode are kept. Figure 2 shows the fields for the `lbu`.
>
> ![Two rows of 32-bit instruction fields. Top, the trapping instruction lbu a0, 5(a1), 0x0055c503: immediate 5 in bits 31:20, rs1 = 11 in bits 19:15, funct3 = 4 in bits 14:12, rd = 10 in bits 11:7, opcode 0000011 in bits 6:0. Bottom, the transformed instruction in htinst, 0x00004503: the immediate is zero, rs1 is replaced by the address offset 0, and funct3, rd and the opcode are kept. Bits 1:0 of the opcode are 11, which marks a 32-bit original.](figures/htinst-fields.svg)
>
> *Figure 2. The trapping instruction and its transformation in htinst.*
>
> 2. Clearing the immediate and `rs1` leaves 0x4503: `funct3` 4 is LBU, so the load is one byte, zero-extended, and `rd` 10 is `a0`. Bits 1:0 are 11, so the original was a 4-byte instruction and the hypervisor advances `sepc` by 4.
> 3. For a compressed instruction the hart expands it, transforms the 32-bit equivalent, and replaces bit 1 with 0. `c.lw a0, 4(a1)` expands to `lw a0, 4(a1)`, which transforms to 0x2503, and clearing bit 1 gives 0x2501, whose bits 1:0 = 01 tell the hypervisor to advance `sepc` by 2.
> 4. The address does not have to be decoded at all: `stval` and `htval` already hold it. The specification allows a transformation instead of a copy so that the hardware needs to keep less of the instruction, while still giving the handler everything it needs to emulate the access.
> 5. `htinst` may always be zero, so a hypervisor must also be able to fetch the instruction itself. `sepc` holds a guest virtual address, and only the two-stage walk knows where it lives in host memory. `hlvx.hu` performs that walk in hardware with the guest's permissions (`hstatus.SPVP` picks VS or VU), reading 2 bytes at `sepc` and 2 more if the first halfword ends in binary 11. It differs from `hlv.hu` in one point: it requires *execute* permission instead of read permission, so it can read guest code from pages that the guest mapped execute-only. An ordinary load in HS-mode would use the host's own translation, which knows nothing of the guest's addresses.
> 6. Two cautions belong in a complete answer. Software must check that a nonzero `htinst` really is a transformed standard instruction, including bits 63:32 being zero, and treat anything else as zero. And an `hlvx` can itself fault, for example when another vCPU of the same guest has just unmapped the page; the fault comes to HS-mode as an ordinary load fault, and the hypervisor should then retry or give the guest a fault of its own.

### Question 12. What does an exit cost, and how do you avoid one? {#exit-cost}

A guest prints a character on an emulated 16550 UART with the usual loop: read the line status register (LSR) until the transmitter is empty, then write the character to the transmit register (THR). The device model always reports the transmitter as empty. How many exits does one character cost? A guest's boot prints 3000 characters; how many exits is that, and how long do they take at an assumed 2 µs per exit? How many exits would a paravirtual console need if it took one exit per 60-character line? Where does the time of one exit go, and why does a hypervisor designer count exits rather than make the handler faster?

> [!SOLUTION] Show solution
>
> 1. The load from LSR is a load guest-page fault, cause 21; the model answers "transmitter empty" and the loop ends after one read. The store to THR is a store guest-page fault, cause 23. One character costs 2 exits. A model that reported the transmitter as busy would add one exit for every extra pass of the loop.
> 2. The boot output costs
>
>    $$
>    \begin{aligned}
>    3000 \times 2 &= 6000\ \text{exits},\\
>    6000 \times 2\ \mu\text{s} &= 12\ \text{ms}.
>    \end{aligned}
>    $$
>
> 3. With one exit per line, $3000 / 60 = 50$ exits, 120 times fewer. A paravirtual device (a virtio console, or the SBI debug console, whose write call takes a whole buffer) is designed around this: the guest fills a buffer in its own memory and then makes one call or writes one notify register. The device's completion interrupts cost exits too, but also once per batch.
> 4. The time of one exit goes to the trap from VS-mode into HS-mode and the `sret` back, two changes of privilege that a pipelined core typically handles by discarding the instructions in flight; to saving and restoring the guest's general registers and the VS CSRs; to reading `scause`, `stval`, `htval` and `htinst` and decoding; to the device model itself; and to the cache and TLB footprint of the hypervisor, which competes with the guest's.
> 5. Most of that is fixed cost. A faster handler saves a small part of each exit, while an exit that never happens saves all of it. Hardware assistance (Question 1), the G stage (Question 6), paravirtual devices, Sstc timers (Question 15) and interrupt files that a guest reads directly (Question 13) all remove exits.

## A hypervisor that reports its exits {#probe}

Several answers above can be checked on QEMU. The program below is a bare-metal hypervisor in the style of [Build a tiny hypervisor I](/build-a-tiny-hypervisor-1#world-switch): M-mode delegates the guest causes to HS-mode, HS-mode maps 2 MiB of guest RAM at guest physical address 0x80000000 and leaves the UART's page at 0x10000000 out of the G stage, and the guest runs in VS-mode. The hypervisor sets only bit 3 of `hedeleg`, so breakpoints go to the guest, and sets `hstatus.VTW`. The guest does one thing of each kind:

```asm id="probe-guest"
guest_image:
        lla  t0, vs_trap
        csrw stvec, t0           # reaches vstvec: no exit
        li   t0, 0x5a
        csrw sscratch, t0        # reaches vsscratch: no exit
        ebreak                   # cause 3, delegated: the guest's handler
        csrr t0, hstatus         # exit: virtual instruction (22)
        csrr t0, mstatus         # exit: illegal instruction (2)
        wfi                      # exit with VTW = 1: virtual instruction
        li   a1, 0x10000000      # the UART's page: not in the G stage
        lbu  a0, 5(a1)           # exit: load guest-page fault (21)
        li   a2, 'A'
        sb   a2, 0(a1)           # exit: store guest-page fault (23)
        .option rvc
        c.lw a0, 4(a1)           # the same fault from a 2-byte load
        .option norvc
        li   a7, SRST
        li   a6, 0
        li   a0, 0               # SBI system reset: shut down
        ecall                    # exit: ecall from VS-mode (10)
```

The guest's own trap handler, `vs_trap`, steps `sepc` past the `ebreak` and counts the trap in `s1`; the guest file is listed in full at the end of this section.

For each guest-page fault, the hypervisor rebuilds the guest physical address from `htval` and `stval`, takes the instruction length from `htinst` (or reads the instruction with `hlvx.hu` when `htinst` is zero), and finds the register from the transformed instruction:

```c id="probe-exit"
static int mmio(struct vcpu *v, uint64_t cause)
{
    uint64_t stval = csr_read(stval), htval = csr_read(htval);
    uint64_t tinst = csr_read(htinst), gva = (csr_read(hstatus) & HSTATUS_GVA) != 0;
    uint64_t gpa = htval << 2 | (stval & 3);    /* bits 1:0 come from stval */
    int len = (tinst & 3) == 3 ? 4 : 2;         /* transformed: 11 or 01 */
    if (tinst == 0)
        fetch(csr_read(sepc), &len);            /* no help: read it with HLVX */
    print("  stval %x, htval %x, GVA %d\n", stval, htval, gva);
    print("  GPA %x, htinst %x, %d-byte ", gpa, tinst, (uint64_t)len);
    if (cause == 21) {                          /* load: write rd */
        uint64_t rd = (tinst >> 7) & 31;
        v->gpr[rd] = gpa == GPA_UART + 5 ? 0x60 : 0; /* LSR: THR empty */
        print("load into x%d\n", rd);
    } else {                                    /* store: read rs2 */
        uint64_t rs2 = (tinst >> 20) & 31;
        print("store of x%d = %x\n", rs2, v->gpr[rs2]);
    }
    return len;
}
```

For the other exits, the hypervisor prints `stval`, reads the instruction with `hlvx.hu`, and skips it. The load from LSR returns 0x60, the value of a 16550 whose transmitter is empty.

> [!REALRUN] On a real machine
>
> On QEMU's virt machine (`-cpu rv64,h=true`), the hypervisor prints:
>
> ```text id="probe-out"
> HS: hedeleg 0x8, hstatus.VTW 1
> exit 1: cause 22 at guest +0x18
>   stval 0x600022f3, HLVX reads 0x600022f3
> exit 2: cause 2 at guest +0x1c
>   stval 0x300022f3, HLVX reads 0x300022f3
> exit 3: cause 22 at guest +0x20
>   stval 0x10500073, HLVX reads 0x10500073
> exit 4: cause 21 at guest +0x28
>   stval 0x10000005, htval 0x4000001, GVA 1
>   GPA 0x10000005, htinst 0x4503, 4-byte load into x10
> exit 5: cause 23 at guest +0x30
>   stval 0x10000000, htval 0x4000000, GVA 1
>   GPA 0x10000000, htinst 0xc00023, 4-byte store of x12 = 0x41
> exit 6: cause 21 at guest +0x34
>   stval 0x10000004, htval 0x4000001, GVA 1
>   GPA 0x10000004, htinst 0x2501, 2-byte load into x10
> exit 7: cause 10 at guest +0x46
>   SBI system reset from the guest
> HS: vsscratch 0x5a, guest breakpoints 1, exits 7
> ```
>
> The two CSR writes and the `ebreak` cost no exit, and the guest's own handler counted the breakpoint. Reading `hstatus` and executing `wfi` are virtual-instruction exceptions, and reading `mstatus` is an illegal instruction, as Question 4 and Question 16 predict. QEMU writes the instruction bits into `stval` for both; the specification allows that or zero. For the guest-page faults it writes the transformed instructions of Question 11, and `htval` shifted left by 2, with the low bits from `stval`, gives back each guest physical address. With the guest's `vsatp` set to Bare, its virtual and physical addresses are equal, so `stval` and the rebuilt address agree.

<details><summary>Full program</summary>

```c id="probe-full"
/* probe.c: a hypervisor that reports every exit of its guest (HS-mode) */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#define csr_read(c) ({ uint64_t v_; asm volatile("csrr %0, " #c : "=r"(v_)); v_; })
#define csr_write(c, x) asm volatile("csrw " #c ", %0" : : "r"((uint64_t)(x)))

#define UART ((volatile uint8_t *)0x10000000)   /* 16550: THR at 0, LSR at 5 */
#define POWER ((volatile uint32_t *)0x100000)   /* sifive_test device */
#define GUEST_GPA 0x80000000UL                  /* guest RAM, as the guest sees it */
#define GPA_UART 0x10000000UL                   /* the guest's UART: not in the G stage */
#define PTE_V 1
#define PTE_R 2
#define PTE_W 4
#define PTE_X 8
#define PTE_U 16
#define PTE_A 64
#define PTE_D 128
#define HSTATUS_GVA (1UL << 6)
#define HSTATUS_SPV (1UL << 7)
#define HSTATUS_VTW (1UL << 21)
#define SSTATUS_SPP (1UL << 8)
#define SBI_EXT_SRST ('S' << 24 | 'R' << 16 | 'S' << 8 | 'T')

extern char guest_image[];                      /* probe-guest.S, linked at 0x80200000 */

/* ---------------------------------------------------------------- printing */
static void uart_putc(char c)
{
    while (!(UART[5] & 0x20))                   /* LSR.THRE: room for a byte */
        ;
    UART[0] = c;
}

static void print(const char *fmt, ...)         /* %d decimal, %x hex, %s string */
{
    va_list ap;
    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            uart_putc(*fmt);
            continue;
        }
        char f = *++fmt, buf[24];
        if (f == 's') {
            for (const char *s = va_arg(ap, const char *); *s; s++)
                uart_putc(*s);
            continue;
        }
        uint64_t x = va_arg(ap, uint64_t), base = f == 'x' ? 16 : 10;
        int n = 0;
        do {
            buf[n++] = "0123456789abcdef"[x % base];
            x /= base;
        } while (x);
        if (base == 16) {
            uart_putc('0');
            uart_putc('x');
        }
        while (n)
            uart_putc(buf[--n]);
    }
    va_end(ap);
}

static void power_off(uint32_t code)            /* 0: pass, else QEMU exits with code */
{
    *POWER = code ? (code << 16) | 0x3333 : 0x5555;
    for (;;)
        ;
}

void m_panic(void)
{
    print("M:  unexpected trap, mcause %d, mepc %x\n", csr_read(mcause), csr_read(mepc));
    power_off(1);
}

/* ---------------------------------------------------------------- the G stage: RAM only */
static uint64_t groot[2048] __attribute__((section(".gstage"), aligned(16384)));
static uint64_t gl1[512] __attribute__((section(".gstage"), aligned(4096)));

static void gstage_init(void)                   /* GPA 0x80000000 -> HPA 0x80200000, 2 MiB */
{
    uint64_t hpa = (uint64_t)guest_image;
    groot[(GUEST_GPA >> 30) & 2047] = ((uint64_t)gl1 >> 12) << 10 | PTE_V;
    gl1[(GUEST_GPA >> 21) & 511] = (hpa >> 12) << 10 | PTE_V | PTE_R | PTE_W | PTE_X
                                   | PTE_U | PTE_A | PTE_D;
    csr_write(hgatp, 8UL << 60 | 1UL << 44 | (uint64_t)groot >> 12);
    asm volatile("hfence.gvma zero, zero" ::: "memory");
}

/* ---------------------------------------------------------------- the vCPU */
struct vcpu {
    uint64_t gpr[32];       /* offset 0: guest x0..x31, xn at 8n */
    uint64_t host[32];      /* offset 256: host xn at 256 + 8n */
};
_Static_assert(offsetof(struct vcpu, host) == 256, "probe-entry.S expects host[] at 256");

void vcpu_run(struct vcpu *v);                  /* probe-entry.S */

static struct vcpu vcpu0;

static uint64_t hlvx_hu(uint64_t gva)           /* read guest code through both stages */
{
    uint64_t x;
    asm volatile("hlvx.hu %0, (%1)" : "=r"(x) : "r"(gva));
    return x;
}

/* ---------------------------------------------------------------- exits */
static uint64_t fetch(uint64_t pc, int *len)    /* the instruction at the guest's pc */
{
    uint64_t lo = hlvx_hu(pc);
    *len = (lo & 3) == 3 ? 4 : 2;
    return *len == 4 ? lo | hlvx_hu(pc + 2) << 16 : lo;
}

static int mmio(struct vcpu *v, uint64_t cause)
{
    uint64_t stval = csr_read(stval), htval = csr_read(htval);
    uint64_t tinst = csr_read(htinst), gva = (csr_read(hstatus) & HSTATUS_GVA) != 0;
    uint64_t gpa = htval << 2 | (stval & 3);    /* bits 1:0 come from stval */
    int len = (tinst & 3) == 3 ? 4 : 2;         /* transformed: 11 or 01 */
    if (tinst == 0)
        fetch(csr_read(sepc), &len);            /* no help: read it with HLVX */
    print("  stval %x, htval %x, GVA %d\n", stval, htval, gva);
    print("  GPA %x, htinst %x, %d-byte ", gpa, tinst, (uint64_t)len);
    if (cause == 21) {                          /* load: write rd */
        uint64_t rd = (tinst >> 7) & 31;
        v->gpr[rd] = gpa == GPA_UART + 5 ? 0x60 : 0; /* LSR: THR empty */
        print("load into x%d\n", rd);
    } else {                                    /* store: read rs2 */
        uint64_t rs2 = (tinst >> 20) & 31;
        print("store of x%d = %x\n", rs2, v->gpr[rs2]);
    }
    return len;
}

static int handle_exit(struct vcpu *v, int n)   /* 0: resume the guest, 1: stop it */
{
    uint64_t cause = csr_read(scause), pc = csr_read(sepc);
    int len;
    print("exit %d: cause %d at guest +%x\n", (uint64_t)n, cause, pc - GUEST_GPA);
    if (cause == 2 || cause == 22) {            /* emulate nothing: skip it */
        uint64_t insn = fetch(pc, &len);
        print("  stval %x, HLVX reads %x\n", csr_read(stval), insn);
    } else if (cause == 21 || cause == 23) {
        len = mmio(v, cause);
    } else if (cause == 10 && v->gpr[17] == SBI_EXT_SRST) {
        print("  SBI system reset from the guest\n");
        return 1;
    } else {
        print("  not handled\n");
        return 1;
    }
    csr_write(sepc, pc + len);                  /* resume after the instruction */
    return 0;
}

/* ---------------------------------------------------------------- HS-mode main */
void hs_main(void)
{
    struct vcpu *v = &vcpu0;
    int n = 0;
    csr_write(satp, 0);
    csr_write(hedeleg, 1UL << 3);               /* breakpoints go to the guest */
    csr_write(hideleg, 0);
    gstage_init();
    csr_write(hstatus, HSTATUS_SPV | HSTATUS_VTW);
    csr_write(sstatus, csr_read(sstatus) | SSTATUS_SPP);
    csr_write(sepc, GUEST_GPA);
    print("HS: hedeleg %x, hstatus.VTW 1\n", csr_read(hedeleg));
    do
        vcpu_run(v);                            /* returns at the next exit */
    while (handle_exit(v, ++n) == 0);
    print("HS: vsscratch %x, guest breakpoints %d, exits %d\n",
          csr_read(vsscratch), v->gpr[9], (uint64_t)n);
    power_off(0);
}
```

The M-mode start, the world switch and the guest's trap handler, with the link script of the tiny hypervisor lab (G-stage tables at 0x80100000, the guest at 0x80200000):

```asm id="probe-entry-full"
# probe-entry.S: M-mode start and the world switch of the probe hypervisor.
        .equ DELEG, (1 << 2) | (1 << 3) | (1 << 8) | (1 << 10) | (0xf << 20)

        .section .text.init
        .globl _start
_start:                                  # M-mode, pc = 0x80000000
        la   sp, stack_top
        la   t0, m_trap
        csrw mtvec, t0                   # a trap nobody delegated: report it
        li   t0, -1
        csrw pmpaddr0, t0                # PMP entry 0 covers all of memory
        li   t0, 0x1f
        csrw pmpcfg0, t0                 # NAPOT, R W X: HS and VS may use it
        li   t0, DELEG
        csrw medeleg, t0                 # these exceptions go to HS-mode
        li   t0, (3 << 11) | (1 << 21) | (1 << 39)
        csrc mstatus, t0                 # MPP = 0, TW = 0, MPV = 0
        li   t0, 1 << 11
        csrs mstatus, t0                 # MPP = 1: supervisor
        la   t0, hs_main
        csrw mepc, t0
        mret                             # V = 0, privilege S: HS-mode

        .balign 4
m_trap:                                  # M-mode: something was not delegated
        la   sp, stack_top
        call m_panic

        .text
        .globl vcpu_run
# void vcpu_run(struct vcpu *v): run the guest until it traps
vcpu_run:
        .irp n, 1,2,3,4,8,9,18,19,20,21,22,23,24,25,26,27
        sd   x\n, 256+\n*8(a0)           # host ra, sp, gp, tp, s0-s11
        .endr
        csrw sscratch, a0                # the exit path finds the vCPU here
        la   t0, guest_exit
        csrw stvec, t0
        .irp n, 1,2,3,4,5,6,7,8,9,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ld   x\n, \n*8(a0)               # the guest's registers, all but a0
        .endr
        ld   a0, 10*8(a0)                # the guest's a0 goes last
        sret                             # SPV = 1 and SPP = 1: VS-mode

        .balign 4
guest_exit:                              # HS-mode, V = 0, after a guest trap
        csrrw a0, sscratch, a0           # a0 = the vCPU, sscratch = guest a0
        .irp n, 1,2,3,4,5,6,7,8,9,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        sd   x\n, \n*8(a0)
        .endr
        csrr t0, sscratch
        sd   t0, 10*8(a0)                # the guest's a0
        .irp n, 1,2,3,4,8,9,18,19,20,21,22,23,24,25,26,27
        ld   x\n, 256+\n*8(a0)           # the host's registers come back
        .endr
        ret                              # as if vcpu_run returned
```

The guest, with its trap handler:

```asm id="probe-guest-full"
# probe-guest.S: a VS-mode guest that triggers one event of each kind.
        .equ SRST, ('S' << 24) | ('R' << 16) | ('S' << 8) | 'T'
        .section .guest, "awx"
        .option push
        .option norvc                    # 4-byte instructions unless marked
        .globl guest_image
guest_image:
        lla  t0, vs_trap
        csrw stvec, t0           # reaches vstvec: no exit
        li   t0, 0x5a
        csrw sscratch, t0        # reaches vsscratch: no exit
        ebreak                   # cause 3, delegated: the guest's handler
        csrr t0, hstatus         # exit: virtual instruction (22)
        csrr t0, mstatus         # exit: illegal instruction (2)
        wfi                      # exit with VTW = 1: virtual instruction
        li   a1, 0x10000000      # the UART's page: not in the G stage
        lbu  a0, 5(a1)           # exit: load guest-page fault (21)
        li   a2, 'A'
        sb   a2, 0(a1)           # exit: store guest-page fault (23)
        .option rvc
        c.lw a0, 4(a1)           # the same fault from a 2-byte load
        .option norvc
        li   a7, SRST
        li   a6, 0
        li   a0, 0               # SBI system reset: shut down
        ecall                    # exit: ecall from VS-mode (10)
1:      j    1b

        .balign 4
vs_trap:                         # VS-mode trap handler of the guest
        csrr t0, sepc            # reads vsepc
        addi t0, t0, 4
        csrw sepc, t0            # skip the ebreak
        addi s1, s1, 1           # count the traps the guest took itself
        sret                     # VS-mode sret: back into the guest
        .option pop
```

</details>

<Quiz id="q5" />

## Interrupts and timers {#interrupts}

A hypervisor delivers interrupts to a guest that it does not let touch the real interrupt controller or the real timer. The mechanisms are taught in [Virtual interrupts and guest timers](/virtual-interrupts-and-guest-timers); these questions ask how they compare.

### Question 13. hvip or an interrupt file? {#injection}

A virtual disk finishes a request, and the guest must get an external interrupt. Explain how a hypervisor delivers it with [`hvip`](/virtual-interrupts-and-guest-timers#hvip) and [an emulated PLIC](/virtual-interrupts-and-guest-timers#emulated-plic), and count the exits the guest's handler then causes. Then explain how an AIA interrupt controller with [guest interrupt files](/virtual-interrupts-and-guest-timers#aia) (an IMSIC) can deliver an interrupt from a passed-through device with no exit, what `hstatus.VGEIN`, `hgeip` and `hgeie` are for, and what limits the number of virtual harts that can receive interrupts this way.

> [!SOLUTION] Show solution
>
> 1. **With `hvip`.** The hypervisor's model of a PLIC records source 1 as pending. If the source is enabled for the guest's context and its priority is above the threshold, the model's output is high, and the hypervisor sets `hvip.VSEIP`. With `hideleg` bit 10 set, the guest takes a supervisor external interrupt, cause 9, at its `stvec`. Its handler reads the PLIC's claim register, an exit, and later writes the complete register, another exit, so each interrupt costs at least 2 exits besides the work of the device model. If the vCPU was running on another hart, the hypervisor must also send that hart an inter-processor interrupt to make it notice the new `hvip` bit.
> 2. `hvip.VSEIP` must follow the model's output as a level. When the claim leaves nothing pending, the hypervisor clears it; otherwise the guest would take the interrupt again and find nothing to claim.
> 3. **With an interrupt file.** An IMSIC has a machine-level file, a supervisor-level file and a number of guest interrupt files. A device behind an IOMMU signals an interrupt by writing a message to the guest's file, and the guest claims and completes it through CSRs of its own interrupt file, so neither step is an exit.
> 4. `hstatus.VGEIN` selects which guest interrupt file of this hart drives the VS-level external interrupt of the vCPU running here; `hip.VSEIP` is the OR of `hvip.VSEIP` and that file's bit in `hgeip`. The other files' bits in `hgeip` show interrupts for vCPUs that are not running. `hgeie` picks which of them raise a supervisor guest external interrupt, cause 12, in HS-mode, so the hypervisor can wake and schedule the vCPU that has work.
> 5. The number of guest files per hart is GEILEN, which is at most 63 on RV64. It limits only the vCPUs per physical hart that can receive interrupts directly; a hypervisor can still emulate an interrupt controller for any number of vCPUs, at the cost of the exits in step 1.

### Question 14. Why are device models level-triggered? {#levels}

A **level-triggered** interrupt line means "I need service" for as long as the device holds it high. An **edge-triggered** line reports a change once, at the moment it happens. A [PLIC](/riscv-plic) treats its sources as levels, and good device models in a hypervisor do the same, as [the emulated controller](/virtual-interrupts-and-guest-timers#emulated-plic) does. When a hypervisor restores a guest from a snapshot, or moves it to another host, it rebuilds the guest's emulated interrupt controller. The program below models that. Two devices, a disk on line 1 and a UART on line 10, raise their lines into the old controller. A new controller is then built, either empty, as an edge-triggered design would leave it, or with every held line asserted again. Predict the output, and explain what happens next in the edge-triggered case. What must the hypervisor do about an interrupt that the guest has claimed and not yet completed?

```c title="levels.c"
#include <stdio.h>

static unsigned held;                  // lines the devices hold high

static void raise_line(unsigned *pending, int irq) {
  held |= 1u << irq;
  *pending |= 1u << irq;               // the controller notes the interrupt
}

static void swap(const char *kind, int level) {
  unsigned old = 0, fresh = 0;         // pending bits of the two controllers
  held = 0;
  raise_line(&old, 1);                 // the disk's line
  raise_line(&old, 10);                // the UART's line
  if (level)
    fresh = held;                      // re-assert every line still held
  printf("%-5s old 0x%03x, held 0x%03x, new 0x%03x\n", kind, old, held, fresh);
}

int main(void) {
  swap("edge", 0);
  swap("level", 1);
  return 0;
}
```

> [!SOLUTION] Show solution
>
> 1. Lines 1 and 10 give the bit mask $2^{1} + 2^{10} = 2 + 1024 = 1026$, which is 0x402:
>
> ```text id="levels-out"
> edge  old 0x402, held 0x402, new 0x000
> level old 0x402, held 0x402, new 0x402
> ```
>
> 2. In the edge case both edges went into the old controller, which no longer exists. The devices still hold their lines high, because nobody has serviced them, so they produce no new edge. The guest is never interrupted for the disk, the request it sleeps on never completes, and the disk waits for an acknowledgement that never comes. Typed characters pile up in the UART in the same way.
> 3. In the level case the new controller starts with both sources pending, the guest takes them as soon as it enables them, and its handlers service the devices, which drop their lines. A level can be read again from the devices at any time, while an edge that has gone is gone for good. Figure 3 shows both cases.
>
> ![Two columns that start from the same state: the disk's line 1 and the UART's line 10 are high, and the old controller holds both as pending, the mask 0x402; then the controller is rebuilt. Left, edge-triggered: the new controller starts with nothing pending, the lines stay high so no new edge arrives, and both interrupts are lost. Right, level-triggered: the held lines are asserted again, the new controller has 0x402 pending, the guest takes both interrupts, and the devices drop their lines.](figures/level-swap.svg)
>
> *Figure 3. Rebuilding an interrupt controller with two lines held.*
>
> 4. Levels do not capture a claim in progress. If the guest has claimed an interrupt and not completed it, its handler will later write a complete that the new controller must accept. The hypervisor either saves the claimed source with the controller's state, or waits until no interrupt is in service before it takes the snapshot; handlers are short, so the wait is bounded.
> 5. The same property makes level-triggered models robust against a buggy guest. If a handler completes the UART interrupt without reading the received byte, the line is still high, so the model makes the source pending again at once, as a real PLIC would ([forgotten completes and interrupt storms](/riscv-plic#mistakes)). The guest sees a storm of interrupts, which shows the bug, and no data is lost.

### Question 15. Guest timers, Sstc and htimedelta {#timers}

A guest kernel uses a 1000 Hz tick. Count the exits per second for its timer when the guest sets each deadline [through the SBI](/virtual-interrupts-and-guest-timers#software-timer), and when it writes `stimecmp` directly [with the Sstc extension](/virtual-interrupts-and-guest-timers#vstimecmp). Assume the host has Sstc in both cases. Then answer a question on moving a guest, [the guest-clock problem](/virtual-interrupts-and-guest-timers#htimedelta) in interview form. On the old host the guest's `htimedelta` is 0 and `time` reads 5,000,000 when the guest is paused. On the new host `time` reads 2,000,000 when the guest resumes. What `htimedelta` keeps the guest's clock continuous? What if the new host's `time` reads 9,000,000 instead?

> [!SOLUTION] Show solution
>
> 1. **Through the SBI.** Each tick the guest makes an SBI `set_timer` call, an `ecall` from VS-mode, cause 10, which is one exit. A hypervisor on a host with Sstc can write the deadline into the guest's `vstimecmp`, and the hart then raises the VS-level timer interrupt with no further exit: 1000 exits per second. A hypervisor that keeps the deadline in its own software timer instead programs its `stimecmp`, takes the host timer interrupt when it fires (a second exit if the guest is running), and injects the interrupt by setting `hvip.VSTIP`, which it clears at the guest's next `set_timer` call: 2000 exits per second. At an assumed 2 µs per exit, that is 2 ms or 4 ms per second.
> 2. **With Sstc.** The hypervisor sets `henvcfg.STCE` (and M-mode sets `menvcfg.STCE`), so the guest's `csrw stimecmp` reaches `vstimecmp` with no exit. The hart raises the VS-level timer interrupt itself whenever `time + htimedelta` is at least `vstimecmp`, and `hideleg` delegates it to the guest. While the vCPU runs, its timer costs 0 exits per second.
> 3. **Moving the guest.** The guest reads `time + htimedelta`. It read 5,000,000 when it was paused, and should read the same when it resumes:
>
>    $$
>    \begin{aligned}
>    &\text{htimedelta}\\
>    &\quad= 5{,}000{,}000 - 2{,}000{,}000\\
>    &\quad= 3{,}000{,}000.
>    \end{aligned}
>    $$
>
> 4. If the new host's counter is ahead, the difference is negative: $5{,}000{,}000 - 9{,}000{,}000 = -4{,}000{,}000$. The register holds it as $2^{64} - 4{,}000{,}000$, and because the sum ignores overflow, the guest still reads 5,000,000. The guest's `vstimecmp` stays meaningful too, since the hart compares it with the same sum.
> 5. Two design choices remain. A continuous clock hides the pause from the guest, which keeps its timers sensible but leaves its wall clock behind; a hypervisor that adds the length of the pause to `htimedelta` keeps the wall clock right, and the guest sees a jump. And `htimedelta` shifts the counter but cannot change its rate, so both hosts must have the same timer frequency.

### Question 16. Why must a guest's wfi exit? {#wfi}

An idle guest kernel executes `wfi` in its idle loop. Why does a hypervisor set `hstatus.VTW` so that [this `wfi` exits](/virtual-interrupts-and-guest-timers#wfi)? What exception does it raise, and what if M-mode has also set `mstatus.TW`? Why is a `wfi` exit slower than an SBI call that does nothing? What are [`hstatus.VTSR` and `hstatus.VTVM`](/hypervisor-sbi-and-virtual-instructions#vtw-vtsr-vtvm) for?

> [!SOLUTION] Show solution
>
> 1. Without VTW, a guest's `wfi` would stall the physical hart inside the guest until some interrupt arrived. The host could run nothing else on that hart until its next timer tick took the hart back.
> 2. With `hstatus.VTW` = 1 and `mstatus.TW` = 0, a `wfi` in VS-mode that does not complete within an implementation-specific bounded time raises a virtual-instruction exception, cause 22, which goes to HS-mode. An implementation may raise it at once, and QEMU does: the probe's `wfi` exits immediately. If M-mode has set `mstatus.TW`, that bit wins, since it applies to every mode below M: the `wfi` raises an illegal-instruction exception, cause 2, which goes to M-mode unless `medeleg` delegates it.
> 3. On the exit, the hypervisor puts the vCPU to sleep until the guest has something to take: a pending virtual interrupt, or a time past its `vstimecmp`. The hart runs other work meanwhile, other vCPUs included.
> 4. An SBI call that does nothing is one round trip. A `wfi` exit adds a sleep, a wakeup from a device model or a host timer, and a pass through the host's scheduler before the vCPU runs again. Its cost is mostly waiting, which is its purpose. Some hypervisors poll for a short while before sleeping, to save the wakeup when an interrupt is about to arrive.
> 5. VTSR and VTVM mirror `mstatus.TSR` and `TVM` for VS-mode. With VTSR = 1, the guest's `sret` raises a virtual-instruction exception; a hypervisor that emulates the H extension for a nested hypervisor needs this, because such an `sret` may be meant to enter a nested guest ([Question 17](#nested)). With VTVM = 1, the guest's `satp` accesses and `sfence.vma` raise one; a hypervisor that keeps its own shadow of the guest's VS stage needs this.

<Quiz id="q6" />

<Quiz id="q7" />

## Beyond one level {#beyond}

The last two questions are open. Each needs an answer of a few minutes, and an interviewer will interrupt with follow-up questions.

### Question 17. Nested virtualization in one answer {#nested}

A guest wants to run its own hypervisor, KVM inside a virtual machine. The H extension has no nested mode of its own. Explain how the host hypervisor (L0) runs the guest hypervisor (L1), which in turn runs a guest (L2).

> [!SOLUTION] Show solution
>
> 1. L1 runs in VS-mode and believes it is in HS-mode. L0 advertises the H extension to it in the guest's device tree and keeps a virtual copy of every H CSR for it: `hstatus`, `hedeleg`, `hgatp`, the VS CSRs of L2 and the rest. Each of L1's accesses to these CSRs, and each of its `hfence` and `hlv` instructions, raises a virtual-instruction exception, cause 22, and L0 emulates it on the copies.
> 2. When L1 executes `sret` with its virtual `hstatus.SPV` = 1, it means to enter L2. L0 sets `hstatus.VTSR` while L1 runs, so this `sret` traps too. L0 then loads L2's state into the real VS CSRs and runs L2 in VS-mode itself.
> 3. Memory needs two translations combined. L2's guest physical addresses go through L1's G-stage tables to L1's guest physical addresses, and those go through L0's own G stage to host physical addresses. The hardware has one G stage, so L0 builds a shadow G-stage table from L2 guest physical to host physical addresses, by walking L1's tables, and keeps it in step by trapping L1's `hfence.gvma` and write-protecting L1's G-stage tables. This is shadow paging again, one level down; L2's own VS stage stays in hardware.
> 4. Every exit of L2 comes to L0 first. L0 decides whether it is L1's business, for example a guest-page fault in L1's address space or an SBI call. If it is, L0 emulates a trap into L1's virtual HS-mode by writing L1's virtual `hstatus`, `htval`, `htinst`, `sepc` and `scause` and resuming L1 at its trap vector. One L2 exit that L1 handles therefore costs several real exits, which is why nested virtualization works but is slow without further hardware help.

### Question 18. Design a minimal hypervisor {#design}

Design the smallest useful hypervisor for one RISC-V guest running an unmodified kernel. Say what runs in each mode, what the hypervisor must set up before the first entry, what a vCPU holds, which exits it must handle, and what you would measure first.

> [!SOLUTION] Show solution
>
> 1. **Boot.** Firmware in M-mode opens PMP for HS-mode, delegates to HS-mode the guest causes (8, 10, 12, 13, 15, 20 to 23, plus 2 and 3) in `medeleg` (the VS interrupts are always delegated), sets `menvcfg.STCE` if the hart has Sstc, and enters HS-mode with `mret`. On a machine with an SBI firmware such as OpenSBI most of this already exists: OpenSBI delegates these causes except illegal instructions, cause 2, which it handles in M-mode and forwards to HS-mode when it cannot emulate them.
> 2. **Memory.** HS-mode allocates the guest's RAM, maps it at the guest physical address the kernel expects (0x80000000 on a virt-like machine) with Sv39x4, preferably with 2 MiB leaves, sets `hgatp` with a VMID and executes `hfence.gvma`. Device pages stay unmapped.
> 3. **Delegation and controls.** `hedeleg` sends the guest's own exceptions (8, 12, 13, 15, and 3 for debuggers) to the guest; `hideleg` sends the three VS interrupts; `hstatus.VTW` = 1; `henvcfg.STCE` = 1 for direct guest timers; `hcounteren` lets the guest read `time`.
> 4. **The vCPU.** 31 general registers, `sepc` and the SPP and SPV bits, the VS CSRs, `hstatus`, `hvip` and the timer state, plus the hypervisor's own registers for the switch. `sscratch` points at the vCPU while the guest runs, so the trap vector can save the guest's registers without losing one.
> 5. **The run loop.** Load the VS CSRs and `hstatus`, set `sstatus.SPP` = 1, `hstatus.SPV` = 1 and `sepc`, and `sret`. On an exit, save the guest's registers and dispatch on `scause`: 10 for SBI calls (base, console, timer, system reset, then hart management and remote fences), 20, 21 and 23 for device emulation or lazy memory, 22 for `wfi` and CSR emulation, 2 to inject into the guest, and the host's own interrupts. Then go round again.
> 6. **Devices.** A UART and a PLIC model through MMIO first, because every kernel has drivers for them; then a paravirtual console and disk to cut exits ([Question 12](#exit-cost)).
> 7. **Measure.** Count exits by cause before optimising anything. The counts show at once whether the console, the timer or memory dominates, and every later change should make one of those counts smaller. [Build a tiny hypervisor I](/build-a-tiny-hypervisor-1) and [II](/build-a-tiny-hypervisor-2) build this design step by step.

<Quiz id="q8" />

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, version 20250508: the chapter on the hypervisor extension, version 1.0, and the Sstc and Svvptc chapters.
- *The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture*, version 20250508, for instruction encodings.
- *RISC-V Advanced Interrupt Architecture*, for interrupt files.
- *RISC-V Supervisor Binary Interface Specification*, version 3.0.
