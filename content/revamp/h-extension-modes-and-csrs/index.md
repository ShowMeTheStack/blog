---
title: "The Hypervisor Extension I: the V Bit, HS, VS and VU Modes and the H CSRs"
slug: "h-extension-modes-and-csrs"
date: "2026-12-22"
updated: "2026-12-22"
description: "How the RISC-V hypervisor extension runs an unmodified guest kernel: the V bit and the HS, VS and VU modes, the VS CSRs that stand in for the supervisor CSRs, hstatus and the other H CSRs, trap routing through hedeleg and hideleg, and the sret that enters a guest. One bare-metal program visits all five modes."
tags: [risc-v, hypervisor, h-extension, virtualization, privilege-modes, csr, hstatus, hedeleg, traps]
series: "riscv"
series_order: 32
teaches: [h-extension-v-bit, hs-vs-vu-modes, vs-csr-aliasing, hstatus-fields, hedeleg-hideleg, h-trap-routing, h-extension-detection]
mentions: [vmm-hypervisor, hardware-assisted-virtualization, trap-and-emulate, m-s-u-modes, s-csr-mirror, trap-routing, mret-sret]
prerequisites: [riscv-interview-questions, protection-virtual-everything]
merged_from: []
---

A hypervisor wants two things that pull against each other. The guest kernel should run at full speed, executing its own `csrw stvec`, `csrr scause` and `sret` as if it owned the machine, and the hypervisor must still keep control of the hart, the memory and the devices. [Trap-and-emulate](/protection-virtual-everything#trap-and-emulate) gets control by running the guest kernel with less privilege and emulating every sensitive instruction after a trap, which is correct but slow; [hardware assistance](/protection-virtual-everything#hardware-assist) adds a processor mode in which most of those instructions run directly. RISC-V's hardware assistance is the hypervisor extension, the **H extension**, version 1.0, part of the privileged specification.

This chapter covers the part of the H extension that concerns modes, registers and traps: the new virtualization bit, the five modes it creates, the CSRs a guest uses without knowing it, the CSRs the hypervisor uses to control the guest, how a trap finds its handler, and how a hypervisor enters a guest. A short bare-metal program on QEMU then walks through all five modes. Address translation for guests is the subject of [the next chapter](/two-stage-translation).

**Prerequisites:** [privilege levels](/riscv-privilege-levels) for M, S and U mode, `misa` and delegation; [supervisor mode](/riscv-supervisor-mode) for the S CSRs; [Traps I](/riscv-trap-causes) and [Traps II](/riscv-trap-entry-and-return) for cause codes, routing, `sret` and `mret`; and [virtualization](/protection-virtual-everything) for what a hypervisor is.

## The V bit and five modes {#v-bit}

A guest kernel is ordinary supervisor code. If it ran in plain S-mode, its first `csrw stvec` would replace the host's trap vector and its first `csrw satp` would replace the host's page table, and the host would lose the hart. The H extension avoids this by adding one bit of state to the hart, the **virtualization mode V**, next to the privilege level the hart already has. With V = 0 the hart behaves exactly as in earlier chapters. With V = 1 the hart is running a guest, and the supervisor and user levels exist a second time, one floor down:

| Mode | V | Nominal privilege | Who runs there |
|---|---|---|---|
| M | 0 | machine | firmware |
| HS | 0 | supervisor | the host kernel or hypervisor |
| U | 0 | user | the host's processes |
| VS | 1 | supervisor | the guest kernel |
| VU | 1 | user | the guest's processes |

The *nominal* privilege is the privilege level apart from V: U for both U and VU, S for both HS and VS. It is what the hardware writes into `SPP` and `MPP` on a trap, so a field that held 0 or 1 before still holds 0 or 1, and a separate bit records V.

HS stands for hypervisor-extended supervisor mode. It is S-mode with extra powers: the hypervisor CSRs (`hstatus`, `hedeleg`, `hgatp` and the rest) and a few new instructions. Because the hypervisor runs at the supervisor level, no new privilege encoding was needed; the encoding 2, which [the privilege chapter](/riscv-privilege-levels#three-modes) called reserved, stays reserved. This also means an ordinary operating system kernel can become a hypervisor by using the extra CSRs, which is how Linux with KVM works on RISC-V, while a stand-alone hypervisor runs in HS-mode as well. Either way the hypervisor is expected to provide the SBI to its guests, just as firmware provides it to an S-mode kernel.

The modes are ordered: HS is more privileged than VS, and VS more than VU. There is no machine mode with V = 1. A guest never runs machine-mode code on the real hart, so anything the guest believes is its firmware has to be supplied by the hypervisor.

![One wide box at the top: M, machine mode, which exists only with V = 0 and holds the firmware. Below it two columns. Left, headed V = 0: HS, the host kernel or hypervisor, above U, the host's processes. Right, headed V = 1: VS, the guest kernel, above VU, the guest's processes. Arrow a goes from HS to VS: sret in HS with hstatus.SPV = 1. Arrow b goes from VS back to HS: a trap that hedeleg does not delegate. Arrow c goes from VU up to VS: a trap that hedeleg delegates stays at V = 1.](figures/v-ladder.svg)

*Figure 1. The five modes. V picks the column and the nominal privilege picks the row; M exists only with V = 0.*

V is not a field of any CSR that software can read. Like the current privilege level, it is internal state of the hart, and it is recorded only when a trap changes it: a trap into HS-mode saves the old V in `hstatus.SPV`, and a trap into M-mode saves it in `mstatus.MPV`. These two "previous V" bits tell a handler where a trap came from, and they decide where `sret` and `mret` return to. V = 1 also switches on two-stage address translation, which [the next chapter](/two-stage-translation#three-addresses) covers.

<Quiz id="q1" />

## Finding the H extension {#detection}

Before a kernel uses any of this, it must know whether the hart has the extension. The architectural answer is bit 7 of `misa`, the letter H, since [the privilege chapter](/riscv-privilege-levels#identity) numbered the letters from A in bit 0. QEMU's 64-bit CPU with the extension reports a `misa` whose low byte is `0xad`, which is 1010 1101 in binary: bit 7 is set. The specification encourages implementations to make this bit writable, so that machine-mode firmware can switch the extension off, and as with every `misa` bit the register is WARL and may even read as 0.

The extension has requirements of its own. It needs the RV64I or RV32I base with all 32 integer registers (the E bases are excluded), an `mtval` that is not read-only zero, and page-based address translation, at least Sv39 on RV64. A hart with H therefore always has S-mode.

Only M-mode can read `misa`, so an HS-mode kernel learns about H the way it learns about any extension, [from its firmware](/riscv-csrs-fence-i-and-the-extension-landscape#discovery). The device tree describes each hart with an ISA string, for example `rv64imafdch` followed by multi-letter extensions, or with a list of extension names that contains `"h"`. Linux prints the extensions it accepted in the `isa` line of `/proc/cpuinfo`, and KVM refuses to start virtual machines when `h` is missing. In QEMU the extension is a CPU property: `-cpu rv64,h=true` switches it on and `h=false` off.

A guest sees whatever its hypervisor chooses to show. A hypervisor without support for nested virtualization leaves `h` out of the guest's device tree, and if the guest's own boot code tries to read `misa`, the read traps to the hypervisor, which can answer with bit 7 cleared. The program in [the last section](#tour) does exactly that.

<Quiz id="q2" />

## VS CSRs stand in for S CSRs {#vs-csrs}

A guest kernel writes `sstatus`, `stvec`, `sepc` and `satp` constantly, and trapping on each access would make every guest slow. The H extension instead gives the guest its own copies. For each supervisor CSR that a trap writes or that controls the hart right after a trap there is a **VS CSR**: `vsstatus`, `vsie`, `vsip`, `vstvec`, `vsscratch`, `vsepc`, `vscause`, `vstval` and `vsatp`, plus `vstimecmp` when the hart also has Sstc. When V = 1, an instruction that names a supervisor CSR accesses its VS copy instead. The guest's `csrw stvec, a0` writes `vstvec`, and its `csrr a0, scause` reads `vscause`. The guest cannot tell the difference, since its instruction bits are the same ones the host executes.

![A table with three columns: the CSR name in the instruction, the register it reaches when V = 0, and the register it reaches when V = 1. sstatus reaches sstatus or vsstatus; sie and sip reach vsie and vsip; stvec, sscratch, sepc, scause, stval, satp and stimecmp likewise reach their vs twins when V = 1. Below, two more rows. A hypervisor CSR such as hstatus or hgatp, or a vs CSR named directly, is reached from HS but raises a virtual-instruction exception, cause 22, from VS. A machine CSR such as mstatus or misa raises an illegal-instruction exception, cause 2, from both.](figures/csr-alias.svg)

*Figure 2. The same instruction reaches different registers. While V = 1, the guest's `sstatus` is `vsstatus`.*

For example, suppose the hypervisor keeps `0x1111` in its `sscratch`, and the guest kernel has written `0x2222` to what it calls `sscratch`. While the guest runs, both values sit in the hardware at once: `0x1111` in `sscratch` and `0x2222` in `vsscratch`. When a trap takes the hart to HS-mode, the hypervisor reads its own `0x1111` from `sscratch` and can read the guest's value under the name `vsscratch`. Nothing had to be swapped on the way in or out, so a hypervisor's trap entry can use `sscratch` exactly as an ordinary kernel's does. The specification states both directions: while V = 1 the replaced HS-level registers keep their values but, apart from a few documented cases such as the FS field below, do not affect the hart, and while V = 0 the VS CSRs do not affect the hart (except for the special guest-memory instructions of [a later chapter](/guest-page-faults-and-hlv#hlv)).

The CSR numbers show the arrangement. Each VS CSR is its supervisor CSR plus `0x100`: `sstatus` at `0x100` becomes `vsstatus` at `0x200`, and `satp` at `0x180` becomes `vsatp` at `0x280`. As [the chapter on CSRs](/riscv-csrs-fence-i-and-the-extension-landscape#csr-address) explained, bits 9:8 of a CSR number give the lowest privilege allowed to access it. The value 2 in those bits, the encoding that the privilege levels leave unused, marks the hypervisor and VS CSRs: `0x2xx` for the VS CSRs and `0x6xx` for most hypervisor CSRs.

**What the guest cannot reach.** From VS-mode, an access to a hypervisor CSR, or to a VS CSR by its own name, raises a **virtual-instruction exception**, cause 22. The rule behind it: an instruction that would be legal in HS-mode but is refused only because V = 1 raises a virtual-instruction exception. An access to a machine CSR such as `mstatus` or `misa` is illegal in HS-mode too, so from VS-mode it raises an ordinary illegal-instruction exception, cause 2. The separate cause has a practical reason. Machine-mode firmware usually handles some illegal instructions itself (emulating a missing feature, for instance) and passes the rest on, whereas it can delegate every virtual-instruction exception straight to the hypervisor, which then emulates the instruction or reflects an illegal-instruction exception into the guest. The [chapter on virtual-instruction traps](/hypervisor-sbi-and-virtual-instructions#virtual-instruction) lists every case.

**What is not copied.** A few supervisor CSRs have no VS copy, among them `senvcfg` and `scounteren`. They keep working while V = 1, with VS and VU taking the places of HS and U, so a guest that writes `scounteren` changes the real register. The hypervisor saves and restores such registers itself when it switches between guests, and it limits the guest through its own `henvcfg` and `hcounteren`.

The VS CSRs belong to the hart. A hypervisor that runs several virtual CPUs (vCPUs) on one hart saves one virtual CPU's VS CSRs and loads the next one's whenever it switches between them, as [the hypervisor lab](/build-a-tiny-hypervisor-1#world-switch) does.

> [!DEEPER] Going deeper
> Some state is controlled at both levels. With V = 1, a floating-point instruction needs `vsstatus.FS` and the hypervisor's `sstatus.FS` both to be non-zero, and a write to a floating-point register sets both to Dirty; the vector field VS works the same way. If either field is Off the exception is an illegal-instruction exception, never a virtual-instruction exception, an exception to the rule above that the specification keeps for compatibility with early implementations. The [floating-point chapter](/riscv-floating-point-f-and-d#fs) explains how a kernel uses FS to skip saving registers; a hypervisor uses its own `sstatus.FS` the same way for each guest.
>
> The fields TVM and TSR of `mstatus` affect only HS-mode, while TW affects every mode below M. The H extension was also designed so that machine mode can emulate it on a hart without H, by running the hypervisor in S-mode and trapping its accesses to hypervisor CSRs. That is one reason TSR exists in `mstatus` at all.

<Quiz id="q3" />

## hstatus and the other H CSRs {#h-csrs}

`hstatus` is the hypervisor's status register. It does for a VS-mode guest what `mstatus` does for the modes below M: it records where the last trap came from and decides which guest instructions trap.

![The 64-bit hstatus register drawn in three rows, high bits first, with bit numbers above each box. Row one, bits 63 to 32: reserved bits 63 to 50, HUPMM in bits 49 and 48, reserved bits 47 to 34, VSXL in bits 33 and 32. Row two, bits 31 to 12: reserved bits 31 to 23, VTSR in bit 22, VTW in bit 21, VTVM in bit 20, reserved bits 19 and 18, VGEIN in bits 17 to 12. Row three, bits 11 to 0: reserved bits 11 and 10, HU in bit 9, SPVP in bit 8, SPV in bit 7, GVA in bit 6, VSBE in bit 5, reserved bits 4 to 0. The three fields a trap writes, SPVP, SPV and GVA, are shaded gold; reserved fields are drawn dashed.](figures/hstatus.svg)

*Figure 3. hstatus on RV64. Every trap into HS-mode writes the three gold fields.*

- **SPV** (bit 7), supervisor previous virtualization mode: the value of V at the last trap into HS-mode. An `sret` executed in HS-mode takes its new V from SPV.
- **SPVP** (bit 8), supervisor previous virtual privilege: on a trap from V = 1, the guest's nominal privilege (1 for VS, 0 for VU). A trap from V = 0 leaves it unchanged. The [instructions that let a hypervisor read and write guest memory](/guest-page-faults-and-hlv#hlv) check their accesses at this privilege.
- **GVA** (bit 6): 1 when the trap wrote a guest virtual address to `stval`, 0 for any other trap into HS-mode.
- **VTSR**, **VTW** and **VTVM** (bits 22, 21 and 20): the guest's versions of TSR, TW and TVM in `mstatus`. With VTSR = 1 an `sret` in VS-mode traps; with VTW = 1 a `wfi` in VS-mode traps unless it completes quickly; with VTVM = 1 an `sfence.vma` or an access to `satp` in VS-mode traps. All three raise virtual-instruction exceptions, so the hypervisor receives them ([VTW, VTSR and VTVM](/hypervisor-sbi-and-virtual-instructions#vtw-vtsr-vtvm)).
- **VGEIN** (bits 17:12): which guest external interrupt the running guest receives, if the interrupt controller can route device interrupts to guests directly ([AIA guest interrupt files](/virtual-interrupts-and-guest-timers#aia)).
- **HU** (bit 9): lets U-mode code of the hypervisor use the guest-memory instructions too ([SPVP and HU](/guest-page-faults-and-hlv#spvp-hu)).
- **VSXL** (bits 33:32): the guest's register width, encoded like `misa.MXL`, so 2 means 64 bits. On QEMU it reads 2.
- **VSBE** (bit 5) selects big-endian data accesses for VS-mode, and **HUPMM** (bits 49:48) belongs to the pointer-masking extension. Both are 0 here.

A hypervisor's trap handler that reads `hstatus` after a trap from a guest kernel on QEMU therefore finds VSXL = 2, SPVP = 1 and SPV = 1, and every other field 0:

$$
\text{hstatus} = 2 \cdot 2^{32} + 1 \cdot 2^{8} + 1 \cdot 2^{7}.
$$

In hexadecimal, with an underscore between groups of four digits, the three terms are `0x2_0000_0000`, `0x100` and `0x80`, and the sum is `0x2_0000_0180`, the value the program in [the last section](#tour) prints.

The other hypervisor CSRs, with their numbers, each get a full treatment later in this part:

| CSR | Number | What it does |
|---|---|---|
| `hedeleg`, `hideleg` | `0x602`, `0x603` | pass exceptions and interrupts on to VS-mode ([next section](#trap-routing)) |
| `hvip`, `hip`, `hie` | `0x645`, `0x644`, `0x604` | inject, observe and enable VS-level interrupts ([virtual interrupts](/virtual-interrupts-and-guest-timers#hvip)) |
| `hgeip`, `hgeie` | `0xE12`, `0x607` | guest external interrupts delivered by the interrupt controller ([virtual interrupts](/virtual-interrupts-and-guest-timers#aia)) |
| `hcounteren` | `0x606` | which counters the guest may read ([SBI for guests](/hypervisor-sbi-and-virtual-instructions#hcounteren)) |
| `htimedelta` | `0x605` | added to `time` when the guest reads it ([guest timers](/virtual-interrupts-and-guest-timers#htimedelta)) |
| `htval` | `0x643` | the faulting guest physical address, shifted right by 2 ([guest-page faults](/guest-page-faults-and-hlv#trap-values)) |
| `htinst` | `0x64A` | information about the trapping instruction ([trap-and-emulate](/trap-and-emulate-mmio#htinst)) |
| `hgatp` | `0x680` | the root of the guest's second-stage page table ([two-stage translation](/two-stage-translation#hgatp)) |
| `henvcfg` | `0x60A` | what the guest's environment allows, such as its own timer comparator, as `menvcfg` does for S-mode |

`hgeip` sits at `0xE12` because it is read-only: the top two bits of a CSR number are 11 for read-only registers.

<Quiz id="q4" />

## Who takes a trap: hedeleg and hideleg {#trap-routing}

With two kernels on one hart, every trap raises a question an ordinary kernel never faced: should the guest kernel handle it, or the hypervisor? A page fault in a guest process belongs to the guest kernel, which owns that process's page table. An `ecall` from the guest kernel is a call to its firmware, which is the hypervisor. A second pair of delegation registers settles it: **`hedeleg`** for exceptions and **`hideleg`** for interrupts. Their layout is that of `medeleg` and `mideleg`, and they work one level further down. A trap that occurs while V = 1 is routed in up to three steps:

1. If the cause's bit in `medeleg` (or `mideleg`) is 0, the trap goes to M-mode, as always.
2. Otherwise, if the cause's bit in `hedeleg` (or `hideleg`) is 1, the trap goes to **VS-mode**. V stays 1, the hart jumps to `vstvec`, and it writes `vsepc`, `vscause`, `vstval` and the SPP, SPIE and SIE fields of `vsstatus`. The hypervisor never sees the trap.
3. Otherwise it goes to **HS-mode**. V becomes 0, the hart jumps to `stvec`, and `hstatus.SPV` records that the trap came from a guest.

A trap that occurs while V = 0 never goes to VS-mode: it stops at step 1 or goes to HS-mode, so `hedeleg` matters only for traps from a guest. A trap that takes the hart from V = 1 to V = 0 is the RISC-V form of what [the virtualization chapter](/protection-virtual-everything#hardware-assist) called a **VM exit**; this part of the series calls it an **exit** for short.

![A decision diagram. A trap happens. First question: is its bit set in medeleg or mideleg? No: M mode, and mstatus.MPV records the old V. Yes: second question, was V = 1 when it happened? No: HS mode. Yes: third question, is its bit set in hedeleg or hideleg? No: HS mode, where V becomes 0 and hstatus.SPV becomes 1. Yes: VS mode, where V stays 1 and the hart uses vstvec, vsepc, vscause and vsstatus.SPP.](figures/trap-routing.svg)

*Figure 4. Where a trap goes. The guest kernel sees a trap only when both medeleg and hedeleg let it through.*

**Which exceptions can be delegated.** The specification fixes the attribute of most bits of `hedeleg`. Bits 1 to 8 (the access faults, misaligned loads and stores, illegal instruction, breakpoint and the `ecall` from VU), 12, 13 and 15 (the page faults), 18 and 19 (software check and hardware error) must be writable, and bit 0 may be. Bits 9, 10 and 11 (the `ecall` from HS, VS and M), 16 (double trap) and 20 to 23 are read-only zero. Codes 20, 21 and 23 are the **[guest-page faults](/guest-page-faults-and-hlv#which-stage)**, raised when the hypervisor's own second-stage page table does not allow the access, because the address has no valid mapping or the mapping's permissions forbid it, and 22 is the virtual-instruction exception; only the hypervisor can deal with those, so they always reach it. The same holds for the guest kernel's `ecall`, cause 10, which is how a guest calls the SBI. The `ecall` from VU keeps cause 8, the code of the `ecall` from U, so a guest kernel handles its processes' system calls under the code it expects.

The program at the end of the chapter writes all ones to `hedeleg` on QEMU and reads back `0x4_b1ff`: bits 0 to 8, 12, 13, 15 and 18, which is

$$
\begin{aligned}
&511 + 4096 + 8192 + 32768\\
&\quad + 262144 = 307711\\
&\quad = \texttt{0x4b1ff}.
\end{aligned}
$$

Every read-only-zero bit reads 0. The specification lists bit 19, the hardware-error exception, as writable too; QEMU keeps it at 0.

A hypervisor chooses its value by asking, cause by cause, who can handle the trap. One sensible choice delegates what the guest kernel would have handled on real hardware: the misaligned and faulting fetches, loads and stores (0, 1, 4, 5, 6, 7), breakpoints (3), the system calls of guest processes (8) and the guest's own page faults (12, 13, 15). It keeps illegal instructions (2) when it wants to emulate some of them. The value is

$$
\begin{aligned}
&1 + 2 + 8 + 16 + 32 + 64 + 128 + 256\\
&\quad + 4096 + 8192 + 32768 = 45563,
\end{aligned}
$$

which is `0xb1fb`. With it, a page fault in a guest process goes straight to the guest kernel with no exit at all.

**Interrupts.** Among bits 15:0 of `hideleg`, bits 2, 6 and 10 are writable: the virtual supervisor software, timer and external interrupts, the VS-level interrupts a hypervisor raises for its guest. Bits 1, 5, 9 and 12, the supervisor-level interrupts, are read-only zero, because those belong to the host. Bit 13, the counter-overflow interrupt, is writable only on a hart with the Shlcofideleg extension. The program writes `0x1fff` and reads `0x444` back, which is $4 + 64 + 1024 = 1092$. A delegated VS-level interrupt arrives in the guest under the supervisor code one lower: the virtual timer interrupt, code 6, appears in `vscause` as 5, the supervisor timer interrupt, so an unmodified kernel's timer handler works. How a hypervisor raises these interrupts through `hvip` is the subject of [the interrupts chapter](/virtual-interrupts-and-guest-timers#hvip).

**The machine level first.** Step 1 comes before everything, so firmware must pass guest-related traps on to HS-mode. For interrupts the hardware does it: with the H extension, bits 2, 6 and 10 of `mideleg` are read-only one, and so is bit 12 (the supervisor guest external interrupt) when the hart implements guest external interrupts. On QEMU, writing 0 to `mideleg` leaves `0x1444`, which is $4096 + 1024 + 64 + 4 = 5188$. Exceptions need software: firmware must set bits 10, 20, 21, 22 and 23 in `medeleg`, or the guest's SBI calls and the guest-page faults land in M-mode. OpenSBI sets exactly these five when `misa` shows H; a bare-metal program with no firmware, such as the one below, must do it itself.

**When M-mode takes a trap from a guest**, for example a cause that `medeleg` keeps, V becomes 0 and the hardware records the guest's state in M-level fields that the H extension adds. `mstatus.MPV` (bit 39) gets the old V and `MPP` the nominal privilege, so a trap from VS-mode leaves MPV = 1 and MPP = 1. `mstatus.GVA` (bit 38) says whether `mtval` holds a guest virtual address. Two new CSRs mirror `htval` and `htinst`: `mtval2` gets the guest physical address, shifted right by 2, on a guest-page fault (and 0 for other traps), and `mtinst` gets information about the trapping instruction. An `mret` then sets V from MPV, unless MPP is 3, in which case V stays 0, and clears MPV.

<Quiz id="q5" />

<Quiz id="q6" />

## Entering and leaving a guest {#enter-guest}

There is no "enter guest" instruction. The hypervisor uses the `sret` it already has. In HS-mode, `sret` takes the new privilege from `sstatus.SPP`, as always, and the new V from `hstatus.SPV`; it then clears SPV and SPP, copies SPIE into SIE, sets SPIE, and jumps to `sepc`. To start a guest kernel, the hypervisor therefore sets `hstatus.SPV` to 1, `sstatus.SPP` to 1 and `sepc` to the guest's entry point, and executes `sret`:

```asm id="enter-guest"
        li   t0, SPV
        csrs hstatus, t0                # sret will set V = 1
        li   t0, SPP
        csrs sstatus, t0                # ... and privilege S: VS
        la   t0, vs_main
        csrw sepc, t0
        sret
```

The hart lands in VS-mode at `vs_main`. With SPP = 0 the same `sret` would land in VU-mode, which is how a hypervisor resumes a guest that was interrupted inside one of its processes.

A trap from the guest into HS-mode does the reverse. V becomes 0, and the hardware sets SPV and SPP from the mode the trap came from:

| Trap from | SPV | SPP |
|---|---|---|
| U | 0 | 0 |
| HS | 0 | 1 |
| VU | 1 | 0 |
| VS | 1 | 1 |

From a guest it also copies SPP into SPVP and writes GVA, and as for any trap into HS-mode it writes `sepc`, `scause`, `stval`, `htval` and `htinst` and jumps to `stvec`. When the handler is done, the same `sret` goes back into the guest, because SPV is still 1. This also means a hypervisor that switches from a guest to one of its own host processes must clear SPV first, or the `sret` meant for the host process would enter V = 1.

**An sret inside the guest.** When the guest kernel executes `sret` in VS-mode, the instruction is the guest's own return: it reads `vsstatus.SPP` and `vsepc`, goes to VS or VU, and V stays 1. `hstatus.SPV` plays no part, so a guest cannot use `sret` to leave V = 1. A hypervisor that wants to watch these returns sets `hstatus.VTSR`, and each one becomes a virtual-instruction exception. Likewise a trap that `hedeleg` delegates to VS-mode writes only `vsstatus.SPP` (0 from VU, 1 from VS) and leaves `hstatus` and the HS-level `sstatus` untouched.

<Quiz id="q7" />

## All five modes on one hart {#tour}

A bare-metal program puts the rules of this chapter on one screen. It runs on QEMU's virt machine with no firmware, on a CPU with the H extension, and plays every role itself:

1. M-mode prints `misa`, writes 0 to `mideleg` and prints what stays, delegates causes 2, 8, 10 and 22 in `medeleg`, and drops to HS-mode.
2. HS-mode writes all ones to `hedeleg` and `0x1fff` to `hideleg` and prints what stays, then sets `hedeleg` to delegate only cause 8. It executes `ecall`, which `medeleg` sends to M-mode. It puts `0x1111` in `sscratch` and `0x2222` in `vsscratch`, and enters the guest with the `sret` of [the last section](#enter-guest).
3. The guest kernel in VS-mode reads `sscratch`, writes `0x3333` to it, reads `misa`, reads `hstatus`, executes `ebreak`, and drops to VU-mode with its own `sret`.
4. VU executes `ecall`, then VS executes `ecall`, then HS clears SPV and drops to U-mode, which executes `ecall`.

Here is the guest kernel's part. The comments say which register each instruction really reaches:

```asm id="tour-guest"
vs_main:                                # VS-mode: the guest kernel
        csrr s1, sscratch               # really vsscratch
        la   a0, t_vs_ss
        mv   a1, s1
        call putline
        li   t0, 0x3333
        csrw sscratch, t0               # lands in vsscratch
        csrr s1, misa                   # machine CSR: illegal, to HS
        la   a0, t_vs_misa
        mv   a1, s1
        call putline
        csrr s1, hstatus                # hypervisor CSR: virtual instruction
        ebreak                          # cause 3: medeleg keeps it in M
        la   t0, vs_trap
        csrw stvec, t0                  # really vstvec
        li   t0, SPP
        csrc sstatus, t0                # really vsstatus.SPP = 0: VU
        la   t0, vu_main
        csrw sepc, t0                   # really vsepc
        sret                            # V stays 1: to VU
```

The M-mode handler prints `mcause` with MPV and MPP. The HS-mode handler prints `scause`, the whole `hstatus` and `sstatus.SPP` for every trap it receives. For cause 2 it emulates the `misa` read: it puts the value M-mode saved at reset, with bit 7 cleared, into `s1`, the destination register of the trapped instruction, and steps over the instruction. For cause 22 it only steps over it, and both return to the guest with `sret`, since SPV is still 1. The VS-mode handler prints `scause` and `sstatus.SPP`, which are really `vscause` and `vsstatus.SPP`.

<details><summary>Full program</summary>

```asm id="tour-full"
# Five modes on one hart: QEMU's virt machine with -bios none, a CPU with H.
# M plays the firmware and drops to HS. HS plays the hypervisor and starts a
# "guest" in VS with sret; the guest drops to VU. Every trap prints a line
# that says which mode received it.
        .equ UART, 0x10000000
        .equ SPV, 1 << 7                # hstatus.SPV
        .equ SPP, 1 << 8                # sstatus.SPP
        .option norvc                   # 4-byte instructions only
        .section .text.init
        .globl _start
_start:                                 # M-mode, after reset
        li   t0, 0x3fffffffffffff
        csrw pmpaddr0, t0               # PMP entry 0 covers all memory
        li   t0, 0xf
        csrw pmpcfg0, t0                # and lets the lower modes use it
        la   t0, m_trap
        csrw mtvec, t0
        csrr a1, misa
        la   t0, boot_misa
        sd   a1, 0(t0)                  # kept for HS, which cannot read misa
        la   a0, t_misa
        call putline                    # bit 7 is the letter H
        csrw mideleg, zero
        la   a0, t_mideleg
        csrr a1, mideleg
        call putline                    # the bits that stay 1
        li   t0, (1 << 2) | (1 << 8) | (1 << 10) | (1 << 22)
        csrw medeleg, t0                # these four causes go to HS
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S and MPV = 0: HS
        la   t0, hs_main
        csrw mepc, t0
        mret

m_trap:                                 # M-mode, entered from any mode
        csrr s10, mcause
        csrr s11, mstatus
        la   a0, t_m_cause
        mv   a1, s10
        call puthex
        la   a0, t_mpv
        srli a1, s11, 39                # mstatus.MPV
        andi a1, a1, 1
        call puthex
        la   a0, t_mpp
        srli a1, s11, 11                # mstatus.MPP
        andi a1, a1, 3
        call putline
        csrr t0, mepc
        addi t0, t0, 4
        csrw mepc, t0
        mret                            # back to the mode in MPP and MPV

hs_main:                                # HS-mode: the hypervisor
        la   t0, hs_trap
        csrw stvec, t0
        li   t0, -1
        csrw hedeleg, t0
        la   a0, t_hedeleg
        csrr a1, hedeleg
        call putline                    # the causes a guest may handle
        li   t0, 0x1fff
        csrw hideleg, t0                # the standard codes 0 to 12
        la   a0, t_hideleg
        csrr a1, hideleg
        call putline                    # the interrupts a guest may handle
        li   t0, 1 << 8
        csrw hedeleg, t0                # from now on: only ecall from VU
        ecall                           # cause 9: medeleg keeps it in M
        li   t0, 0x1111
        csrw sscratch, t0               # the hypervisor's own sscratch
        li   t0, 0x2222
        csrw vsscratch, t0              # the guest's sscratch
        la   a0, t_hs
        csrr a1, sscratch
        call puthex
        la   a0, t_vs
        csrr a1, vsscratch
        call putline
        li   t0, SPV
        csrs hstatus, t0                # sret will set V = 1
        li   t0, SPP
        csrs sstatus, t0                # ... and privilege S: VS
        la   t0, vs_main
        csrw sepc, t0
        sret

vs_main:                                # VS-mode: the guest kernel
        csrr s1, sscratch               # really vsscratch
        la   a0, t_vs_ss
        mv   a1, s1
        call putline
        li   t0, 0x3333
        csrw sscratch, t0               # lands in vsscratch
        csrr s1, misa                   # machine CSR: illegal, to HS
        la   a0, t_vs_misa
        mv   a1, s1
        call putline
        csrr s1, hstatus                # hypervisor CSR: virtual instruction
        ebreak                          # cause 3: medeleg keeps it in M
        la   t0, vs_trap
        csrw stvec, t0                  # really vstvec
        li   t0, SPP
        csrc sstatus, t0                # really vsstatus.SPP = 0: VU
        la   t0, vu_main
        csrw sepc, t0                   # really vsepc
        sret                            # V stays 1: to VU

vu_main:                                # VU-mode: a guest process
        ecall                           # cause 8, delegated by hedeleg

vs_trap:                                # VS-mode, entered from VU
        csrr s2, scause                 # really vscause
        csrr s3, sstatus                # really vsstatus
        la   a0, t_vs_cause
        mv   a1, s2
        call puthex
        la   a0, t_spp
        srli a1, s3, 8
        andi a1, a1, 1
        call putline
        ecall                           # cause 10: always to HS

hs_trap:                                # HS-mode, entered from VS, VU or U
        csrr s6, scause
        csrr s7, sepc
        csrr s8, hstatus
        csrr s9, sstatus
        la   a0, t_hs_cause
        mv   a1, s6
        call puthex
        la   a0, t_hstatus
        mv   a1, s8
        call puthex
        la   a0, t_spp
        srli a1, s9, 8
        andi a1, a1, 1
        call putline
        li   t0, 2
        beq  s6, t0, emulate            # illegal instruction
        li   t0, 22
        beq  s6, t0, skip               # virtual instruction
        li   t0, 10
        beq  s6, t0, from_guest         # ecall from VS
        j    pass                       # ecall from U: done

emulate:                                # the guest read misa into s1
        la   t0, boot_misa
        ld   s1, 0(t0)
        li   t0, 1 << 7
        not  t0, t0
        and  s1, s1, t0                 # hide H: no guests in guests
skip:   addi s7, s7, 4
        csrw sepc, s7
        sret                            # hstatus.SPV is still 1: back to VS

from_guest:                             # the guest called its "firmware"
        la   a0, t_hs
        csrr a1, sscratch
        call puthex
        la   a0, t_vs
        csrr a1, vsscratch
        call putline
        li   t0, SPV
        csrc hstatus, t0                # V = 0 after the next sret
        li   t0, SPP
        csrc sstatus, t0                # privilege U
        la   t0, u_main
        csrw sepc, t0
        sret

u_main:                                 # U-mode, V = 0: a host process
        ecall                           # cause 8 again, but to HS

putline:                                # puthex, then a newline
        mv   t6, ra
        call puthex
        li   t0, UART
        li   t1, '\n'
        sb   t1, 0(t0)
        mv   ra, t6
        ret

puts:                                   # print the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

puthex:                                 # print the string at a0, then a1 in hex
        mv   t5, ra
        call puts
        li   t0, UART
        li   t1, '0'
        sb   t1, 0(t0)
        li   t1, 'x'
        sb   t1, 0(t0)
        li   t2, 60                     # shift of the current digit
        li   t3, 0                      # 1 once a digit is printed
3:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 4f
        bnez t3, 4f
        bnez t2, 6f                     # a leading zero: skip it
4:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 5f
        addi t1, t1, 'a' - '0' - 10
5:      addi t1, t1, '0'
        sb   t1, 0(t0)
6:      beqz t3, 7f                     # nothing printed yet
        beqz t2, 7f                     # the last digit
        andi t1, t2, 15
        bnez t1, 7f
        li   t1, '_'
        sb   t1, 0(t0)                  # _ between groups of 4 digits
7:      addi t2, t2, -4
        bgez t2, 3b
        mv   ra, t5
        ret

        .include "exit.S"

        .section .data
boot_misa:  .dword 0

        .section .rodata
t_misa:     .asciz "M:  misa "
t_mideleg:  .asciz "M:  mideleg after writing 0: "
t_m_cause:  .asciz "M:  mcause "
t_mpv:      .asciz " MPV "
t_mpp:      .asciz " MPP "
t_hedeleg:  .asciz "HS: hedeleg after writing all ones: "
t_hideleg:  .asciz "HS: hideleg after writing 0x1fff: "
t_hs:       .asciz "HS: sscratch "
t_vs:       .asciz " vsscratch "
t_vs_ss:    .asciz "VS: sscratch "
t_vs_misa:  .asciz "VS: misa "
t_vs_cause: .asciz "VS: scause "
t_hs_cause: .asciz "HS: scause "
t_hstatus:  .asciz " hstatus "
t_spp:      .asciz " SPP "
```

</details>

Like the bare-metal programs of earlier chapters, it powers the machine off by jumping to `pass`, a few lines in the file `exit.S` that [the chapter on assembly to executable](/riscv-assembly-to-executable) shows together with the link script and the build command. Assemble it with `-march=rv64gc_h`, so the assembler accepts the hypervisor CSR names, and run it with the usual `qemu-system-riscv64` and `-machine virt -bios none` plus the option `-cpu rv64,h=true`.

> [!REALRUN] On a real machine
> The program on QEMU's virt machine with the CPU `rv64,h=true`. The program prints hexadecimal values with an underscore between groups of four digits:
>
> ```text id="tour-out"
> M:  misa 0x8000_0000_0014_11ad
> M:  mideleg after writing 0: 0x1444
> HS: hedeleg after writing all ones: 0x4_b1ff
> HS: hideleg after writing 0x1fff: 0x444
> M:  mcause 0x9 MPV 0x0 MPP 0x1
> HS: sscratch 0x1111 vsscratch 0x2222
> VS: sscratch 0x2222
> HS: scause 0x2 hstatus 0x2_0000_0180 SPP 0x1
> VS: misa 0x8000_0000_0014_112d
> HS: scause 0x16 hstatus 0x2_0000_0180 SPP 0x1
> M:  mcause 0x3 MPV 0x1 MPP 0x1
> VS: scause 0x8 SPP 0x0
> HS: scause 0xa hstatus 0x2_0000_0180 SPP 0x1
> HS: sscratch 0x1111 vsscratch 0x3333
> HS: scause 0x8 hstatus 0x2_0000_0100 SPP 0x0
> ```

Read it against the rules:

- The first four lines are the read-only bits of the [trap-routing section](#trap-routing): `mideleg` keeps the four VS-level and guest interrupt bits, `hedeleg` refuses the bits it must refuse, and `hideleg` keeps only the three VS-level interrupts.
- HS-mode's own `ecall` (cause 9) reaches M-mode with MPV = 0 and MPP = 1, a trap from HS. The guest's `ebreak` (cause 3) reaches M-mode with MPV = 1 and MPP = 1, a trap from VS, and the `mret` returns into the guest because MPV was 1.
- The guest's `sscratch` read returns `0x2222`, the value HS put in `vsscratch`. The guest's write of `0x3333` lands in `vsscratch` too, while the hypervisor's `sscratch` keeps `0x1111` throughout.
- `csrr s1, misa` traps with cause 2 and `csrr s1, hstatus` with cause 22 (`0x16`). Both arrive with `hstatus` = `0x2_0000_0180` (SPV = 1, SPVP = 1) and SPP = 1: a guest in VS. After the emulation the guest sees `misa` without bit 7, ending in `0x2d`.
- VU's `ecall` (cause 8) is delegated by `hedeleg`, so the guest's own handler prints it, with SPP = 0 because it came from VU. VS's `ecall` (cause 10, `0xa`) cannot be delegated and reaches HS.
- The last `ecall` has the same cause 8, but it comes from U with V = 0, so `hedeleg` does not apply and HS takes it, with SPV = 0. SPVP is still 1 from the previous trap, because a trap from V = 0 leaves it alone, so `hstatus` reads `0x2_0000_0100`.

![A timeline with five lanes, from top to bottom M, HS, VS, VU and U, and eleven steps from left to right, lettered a to k. a: M drops to HS with mret. b: an ecall in HS goes to M with cause 9 and returns. c: HS enters VS with sret and SPV = 1. d: the misa read in VS traps to HS with cause 2 and returns. e: the hstatus read traps to HS with cause 22 and returns. f: an ebreak in VS goes to M with cause 3, MPV = 1, and returns to VS. g: VS drops to VU with its own sret. h: ecall in VU goes to VS, cause 8. i: ecall in VS goes to HS, cause 10. j: HS clears SPV and drops to U. k: ecall in U goes to HS, cause 8.](figures/tour-timeline.svg)

*Figure 5. The program's path through the five modes, one letter per transition.*

<Quiz id="q8" />

## Exercise: a hypervisor that delegates nothing {#exercise}

Change the HS part so that `hedeleg` becomes 0 instead of `1 << 8` after the readback, and predict the new output before you run it.

> [!SOLUTION] Show solution
>
> 1. Nothing changes up to the `ebreak`: those lines depend on `medeleg`, which still sends causes 2, 10 and 22 to HS-mode and keeps 3 and 9 in M-mode.
> 2. VU's `ecall` has cause 8. Its `medeleg` bit is set, so step 1 of the routing passes it on. Its `hedeleg` bit is now 0, so step 2 does not send it to VS-mode, and step 3 sends it to HS-mode with V = 0. The line `VS: scause 0x8 SPP 0x0` disappears.
> 3. HS-mode prints the trap with SPV = 1 and SPVP = 0 (a guest in VU), which is `hstatus` = `0x2_0000_0080`, and SPP = 0. The run ends with
>
>    ```text id="exercise-out"
>    M:  mcause 0x3 MPV 0x1 MPP 0x1
>    HS: scause 0x8 hstatus 0x2_0000_0080 SPP 0x0
>    ```
>
> 4. The handler treats every cause 8 as "ecall from U: done" and powers the machine off, so the program stops there. A real hypervisor checks SPV first: it is the only thing that tells a guest process's system call from a host process's.

The guest in this program sees the same addresses as the host, because nothing translates them. Giving each guest memory of its own, with a second page table that the guest cannot see, is the subject of [two-stage translation](/two-stage-translation).
