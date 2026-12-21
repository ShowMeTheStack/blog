---
title: "The Hypervisor Extension VI: Virtual Interrupts, Guest Timers, wfi and AIA Guest Interrupt Files"
slug: "virtual-interrupts-and-guest-timers"
date: "2026-12-22"
updated: "2026-12-22"
description: "How a RISC-V hypervisor delivers interrupts to a guest: the three VS-level interrupts, injection through hvip, a guest clock offset by htimedelta, guest timers through the SBI or through vstimecmp, wfi exits for idle guests, an emulated interrupt controller, and AIA guest interrupt files that need no hypervisor at all."
tags: [risc-v, hypervisor, h-extension, interrupts, hvip, timers, sstc, wfi, plic, aia, imsic]
series: "riscv"
series_order: 37
teaches: [vs-level-interrupts, hvip-injection, vstimecmp-htimedelta, software-guest-timer, wfi-idle-exit, emulated-interrupt-controller, aia-guest-interrupt-files]
mentions: [interrupt-enable-pending, sstc-stimecmp, plic-sources-contexts, aia-aplic-imsic-overview, hypervisor-as-sbi]
prerequisites: [hypervisor-sbi-and-virtual-instructions]
merged_from: []
---

A kernel learns what is happening around it through interrupts. The timer interrupt drives its scheduler, a device interrupt says that data has arrived, and an interrupt from another hart asks it to look at something. A guest kernel expects all three, delivered through its own `scause`, `sip` and `sie`. It also expects a `time` CSR that counts steadily and a `wfi` instruction that waits until something happens. Inside a virtual machine, the hypervisor has to provide every one of these.

[The previous chapter](/hypervisor-sbi-and-virtual-instructions) showed how a hypervisor answers a guest's SBI calls and handles the instructions a guest may not run. This chapter covers interrupts: how a hypervisor makes an interrupt pending inside a guest, how a guest gets its own clock and timer, what an idle guest's `wfi` does, how a software interrupt controller decides when the guest sees an external interrupt, and how the Advanced Interrupt Architecture lets a device interrupt a guest with no hypervisor code in the path.

**Prerequisites:** [pending and enable bits](/riscv-trap-causes#pending-and-enabled); [Sstc and `stimecmp`](/riscv-timers-clint-and-sstc#sstc) and [its enable bits](/riscv-timers-clint-and-sstc#enable-bits); [the PLIC's claim and complete](/riscv-plic#claim-complete); [the H CSRs](/h-extension-modes-and-csrs#h-csrs) and [trap routing with `hideleg`](/h-extension-modes-and-csrs#trap-routing); [SBI calls and virtual-instruction traps](/hypervisor-sbi-and-virtual-instructions).

## Three interrupts for a guest {#vs-level}

A guest kernel's trap handler looks for the supervisor interrupt codes it knows: 1 for a software interrupt, 5 for the timer and 9 for an external interrupt. The hypervisor runs in HS-mode, which has its own interrupts with exactly those codes. The two sets must not be confused, because the host's timer has to keep working while a guest runs.

The H extension therefore adds three interrupts that exist only for guests:

- the **virtual supervisor software interrupt**, VSSI, code 2;
- the **virtual supervisor timer interrupt**, VSTI, code 6;
- the **virtual supervisor external interrupt**, VSEI, code 10.

Each has a pending bit at its code's position in the hypervisor CSR `hip` and an enable bit in `hie`. These two registers supplement HS-mode's `sip` and `sie`. A fourth new interrupt, the supervisor guest external interrupt (SGEI, code 12), belongs to the hypervisor itself and appears in [the section on AIA](#aia).

**Delegation.** These interrupts always reach HS-mode first. With the H extension, bits 2, 6 and 10 of `mideleg` are read-only one, so M-mode cannot keep them. HS-mode then passes them on with `hideleg`: when bit 6 of `hideleg` is set, a VSTI goes to VS-mode, and the hart translates it on the way. The guest records it in `vscause` as a supervisor timer interrupt, code 5, and sees it at bit 5 of its `sip` and `sie`. A VSSI likewise arrives as code 1 and a VSEI as code 9. An unmodified kernel therefore handles all three with the code it would run on a real machine. A hypervisor that delegates all three writes $4 + 64 + 1024 = 1092$, or 0x444, to `hideleg`. Among the low 16 bits of `hideleg`, bits 2, 6 and 10 are writable and bits 1, 5, 9 and 12 are read-only zero, so the host's own supervisor interrupts and SGEI can never be handed to a guest.

![Four rows. Left, the bit the hypervisor sees in hip and hvip; right, what the guest sees in its sip and scause once hideleg delegates the interrupt. VSSIP, bit 2, becomes SSIP, bit 1, code 1; hip.VSSIP is the same bit as hvip.VSSIP and the guest may clear it. VSTIP, bit 6, becomes STIP, bit 5, code 5; hip.VSTIP is hvip.VSTIP OR the Sstc comparator. VSEIP, bit 10, becomes SEIP, bit 9, code 9; hip.VSEIP is hvip.VSEIP OR the hgeip bit that hstatus.VGEIN selects. SGEIP, bit 12, cannot be delegated and stays in HS-mode.](figures/vs-bits.svg)

*Figure 1. The VS-level bits in `hip` and `hvip`, and the supervisor bits the guest sees after delegation.*

**One bit, two names.** While a guest runs, its `sip` and `sie` are [`vsip` and `vsie`](/h-extension-modes-and-csrs#vs-csrs), and their bits are not separate storage. With `hideleg` bit 6 set, `vsip.STIP` is `hip.VSTIP` and `vsie.STIE` is `hie.VSTIE`, seen from inside the guest, and the same holds for the other two pairs. With a `hideleg` bit clear, the matching `vsip` and `vsie` bits read as zero, and the interrupt traps to the hypervisor if `hie` enables it.

**When the guest takes it.** A delegated interrupt traps into the guest when its bit is set in both `vsip` and `vsie` and the guest's interrupts are on. In VS-mode that means `vsstatus.SIE` = 1; in VU-mode they are always on, as interrupts for a more privileged mode always are. The same rule protects the host. Interrupts for HS-mode are always enabled while a guest runs, whatever `sstatus.SIE` holds, so the host's timer can always take the hart back from a guest. When several are pending, HS-mode takes them in the order SEI, SSI, STI, SGEI, VSEI, VSSI, VSTI, and a guest takes its three in the supervisor order external, software, timer.

<Quiz id="q1" />

> [!DEEPER] Going deeper
>
> - With the AIA's CSRs, a hypervisor can do more than raise the three standard bits. `hvien` and `hvip` bits 13 to 63 inject further interrupt numbers, `hviprio1` and `hviprio2` set the priorities the guest sees, and `hvictl` can present one chosen interrupt to the guest's `vstopi`. A guest that reads `stopi` instead of decoding `scause` needs these to see an emulated priority order.
> - The Shlcofideleg extension makes `hideleg` bit 13 writable, so a guest can receive counter-overflow interrupts from its own performance counters.

## Raising a guest interrupt with hvip {#hvip}

A device model in the hypervisor has no wire into the hart. It needs a register that software can write to make a VS-level interrupt pending, as if hardware had raised it. That register is **`hvip`**, the hypervisor virtual-interrupt-pending register. The H extension makes three of its bits writable: VSSIP (bit 2), VSTIP (bit 6) and VSEIP (bit 10). Setting one asserts the interrupt, clearing it deasserts it, and the other bits read as zero.

`hip` is what the hart acts on, and each of its VS bits combines `hvip` with whatever hardware adds:

- `hip.VSSIP` is the same bit as `hvip.VSSIP`, writable through either name. A guest that clears SSIP in its `sip` to acknowledge an IPI clears `hvip.VSSIP`.
- `hip.VSTIP` is read-only. It is the OR of `hvip.VSTIP` and a hardware timer signal, which with Sstc is the guest's own comparator ([below](#vstimecmp)).
- `hip.VSEIP` is read-only. It is the OR of `hvip.VSEIP`, the guest interrupt file that `hstatus.VGEIN` selects ([AIA](#aia)), and any other platform signal aimed at VS-level.

Since `vsip.STIP` and `vsip.SEIP` are aliases of read-only bits, a guest cannot dismiss its timer or external interrupt by writing `sip`. It does what it would do on a real machine: it sets a new deadline, or it claims the interrupt at its interrupt controller and services the device. Each of those actions reaches the hypervisor as an SBI call or an MMIO exit, and the hypervisor lowers the `hvip` bit there.

**Levels.** A device's interrupt line is a level: it stays high while the device needs service. A hypervisor uses `hvip` the same way. It keeps VSEIP set for as long as the virtual device's line is high and clears it when the line drops. If the guest has `vsstatus.SIE` = 0, or has not yet enabled the interrupt in `sie`, the bit waits in `hip` and the guest takes the interrupt the moment it turns interrupts on. A bit set for one event and cleared before the guest looked would be lost.

**Computing `hvip` on entry.** `hvip` belongs to the physical hart, so a hypervisor that runs several vCPUs on one hart keeps the requests in each vCPU's state and writes `hvip` just before it enters the guest. A common design recomputes it from scratch at every entry: VSSIP if an IPI for this vCPU is outstanding, VSTIP if its software timer has expired, VSEIP if its interrupt controller model has a source to deliver. On the way out, the hypervisor reads `hvip.VSSIP` back, because the guest may have cleared it.

This leaves one gap. A request for a vCPU that is already running on another hart waits until that vCPU next exits. The hypervisor closes the gap by **kicking** the vCPU: it sends an IPI to the other hart. The IPI is an HS-level software interrupt, which `hideleg` does not delegate, so it forces an exit there, and the next entry carries the new bit.

**Exceptions take software.** `hvip` has bits for interrupts only. To give a guest a synchronous exception, for example an illegal-instruction exception for an instruction the hypervisor will not emulate, the hypervisor performs the [trap entry](/riscv-trap-entry-and-return#entry-stack) itself. It copies `vsstatus.SIE` into SPIE and clears SIE, records the guest's previous privilege in SPP, writes `vsepc`, `vscause` and `vstval`, and sets `sepc` to the base address in `vstvec`. It also sets `sstatus.SPP` to 1 (with `hstatus.SPV` still 1), so that the `sret` enters VS-mode even when the guest was running in VU-mode. The next `sret` lands in the guest's trap handler as if the hardware had sent it there.

<Quiz id="q2" />

## The guest's clock: htimedelta {#htimedelta}

A guest reads the time with `csrr a0, time`, exactly as a native kernel does. The H extension lets the hypervisor shift that clock with **`htimedelta`**, a 64-bit HS CSR. A read of `time` in VS-mode or VU-mode returns the real `time` plus `htimedelta`. The hardware ignores overflow in the sum, so the guest's time is

$$
\begin{aligned}
\text{guest time} &= (\texttt{time} + \texttt{htimedelta})\\
&\quad \bmod 2^{64}.
\end{aligned}
$$

The guest's clock runs at the same rate as the host's and only its starting point moves. Because the sum wraps, a large value represents a negative offset: `htimedelta` = $2^{64} - 1000$ makes the guest's clock run 1000 ticks behind the host's.

For example, with `htimedelta` = 1000 and the host's `time` at 5000, the guest reads 6000. A deadline the guest computes as 6500 in its own time is reached when the host's `time` is $6500 - 1000 = 5500$.

The read works only when the guest may read `time` at all. `mcounteren.TM` (bit 1) must be set, or the read is an illegal instruction. `hcounteren.TM` (bit 1) must be set too, as in [the previous chapter's counter switches](/hypervisor-sbi-and-virtual-instructions#hcounteren); when it is clear and `mcounteren.TM` is set, the read raises a virtual-instruction exception, which lets the hypervisor emulate a clock of its own choosing.

**Why an offset.** A guest needs a clock that never jumps backwards. A virtual machine that is saved and resumed later, or moved to another host whose counter has a different value, would otherwise see its time jump. The hypervisor chooses `htimedelta` so that the guest's clock continues from where it stopped:

$$
\texttt{htimedelta}_{\text{new}} = T_{\text{guest at save}} - \texttt{time}_{\text{now}}.
$$

**Problem.** A virtual machine was saved when the host's `time` read 5,000,000 and its `htimedelta` was 0. It is resumed on a host whose `time` reads 2,000,000. What `htimedelta` does the hypervisor set, and what does the guest read right after the resume? What changes if the new host's `time` reads 9,000,000 instead?

> [!SOLUTION] Show solution
>
> 1. At the save, the guest's time was $5{,}000{,}000 + 0 = 5{,}000{,}000$.
> 2. On the first host,
>
>    $$
>    \begin{aligned}
>    \texttt{htimedelta} &= 5{,}000{,}000\\
>    &\quad - 2{,}000{,}000\\
>    &= 3{,}000{,}000.
>    \end{aligned}
>    $$
>
> 3. The guest then reads $2{,}000{,}000 + 3{,}000{,}000 = 5{,}000{,}000$, the time at which it stopped, and its clock runs on from there.
> 4. On a host whose `time` reads 9,000,000, the difference is $5{,}000{,}000 - 9{,}000{,}000 = -4{,}000{,}000$. In 64-bit arithmetic the register holds $2^{64} - 4{,}000{,}000$, and the sum $9{,}000{,}000 + 2^{64} - 4{,}000{,}000$ wraps to 5,000,000 again.

The guest's clock now runs behind the wall clock by the time it spent saved. A guest that needs the real date corrects it as a native kernel would after a long suspend, for example from a network time service.

<Quiz id="q3" />

## A guest timer kept in software {#software-timer}

Without Sstc, or when the hypervisor leaves Sstc switched off for a guest, the guest cannot arm a timer itself. It asks its firmware with the SBI call `sbi_set_timer(stime_value)`, function 0 of the TIME extension, as a kernel on a machine without Sstc would. The `ecall` from VS-mode traps to HS-mode with cause 10, and the hypervisor plays the firmware's part, as [the previous chapter](/hypervisor-sbi-and-virtual-instructions#hypervisor-as-sbi) set out for every SBI extension. It handles the call in four steps:

1. **Record the deadline.** `a0` holds an absolute time on the guest's clock. The hypervisor stores it in the vCPU.
2. **Lower the old interrupt.** The SBI specification requires `set_timer` to clear a pending timer interrupt when the new deadline is in the future, and this is how a guest acknowledges its tick. The hypervisor therefore clears `hvip.VSTIP`. A deadline of all ones means that no interrupt is wanted. A deadline already in the past sets `hvip.VSTIP` at once.
3. **Arm a host timer.** The hypervisor converts the deadline to host time, $\text{deadline} - \texttt{htimedelta}$, and programs its own timer: its `stimecmp` if the host has Sstc, or an SBI call to its own firmware. A hart has one such timer, so the hypervisor programs it for the earliest of its own next tick and the deadlines of every vCPU on that hart.
4. **Return.** It sets `a0` = 0 (success), adds 4 to `sepc` and returns to the guest with `sret`.

When the host timer fires while the guest is running, the HS-level timer interrupt forces an exit. The hypervisor finds the guest's deadline passed, sets `hvip.VSTIP` and enters the guest again, which takes interrupt 5 at once. The guest's handler then calls `set_timer` for its next tick, which is another exit and lowers VSTIP. Each tick therefore costs two exits while the guest is running (Figure 2, bottom).

With the numbers of [the clock example](#htimedelta), `htimedelta` = 1000: at host time 5000 the guest reads 6000 and calls `set_timer(6500)`. The hypervisor arms its own timer for 5500. When the host's `time` reaches 5500, the guest exits, the hypervisor raises VSTIP, and the guest's handler runs with its clock at 6500.

A guest may also write `stimecmp` directly while the hypervisor keeps Sstc off for it. That write raises a virtual-instruction exception, and the hypervisor can decode the `csrw` and treat the value exactly like a `set_timer` argument, as described for [CSR emulation](/hypervisor-sbi-and-virtual-instructions#csr-emulation).

> [!DEEPER] Going deeper
>
> - Old guests use the legacy SBI timer call, extension 0, which takes the same absolute deadline in `a0` but returns only `a0`. A hypervisor that supports old guests handles it in the same code.
> - A guest with many timers of its own, one per process sleeping or per network retransmission, still asks for one deadline at a time: the earliest. The hypervisor multiplexes one deadline per vCPU, as firmware multiplexes one per hart.

## vstimecmp: a timer the guest arms itself {#vstimecmp}

The Sstc extension, described for HS-mode in [the timer chapter](/riscv-timers-clint-and-sstc#sstc), also gives every guest a comparator. It adds the VS CSR **`vstimecmp`** (CSR number 0x24D), 64 bits wide. While a guest runs with Sstc on, its accesses to `stimecmp` reach `vstimecmp`, so a kernel written for Sstc arms its timer with one `csrw` and no exit.

The comparison uses the guest's clock. The comparator's signal is 1 whenever $(\texttt{time} + \texttt{htimedelta}) \bmod 2^{64} \ge \texttt{vstimecmp}$, comparing unsigned values, and it stays 1 until `vstimecmp` is written with a later deadline. `hip.VSTIP` is the OR of this signal and `hvip.VSTIP`. Clearing `hvip.VSTIP` therefore cannot dismiss a timer interrupt that the comparator raised; only a new `vstimecmp` can.

For example, with `htimedelta` = 1000 and `vstimecmp` = 6500, at host time 5499 the guest's clock reads 6499 and the signal is 0. At host time 5500 the guest's clock reaches 6500 and VSTIP becomes 1. The guest's handler writes 7500, and VSTIP falls.

The enable bits decide who owns the guest's timer:

- **`menvcfg.STCE` = 0** (bit 63 of the machine CSR). Sstc is off below M-mode. An access to `stimecmp` or `vstimecmp` from HS-mode or VS-mode is an illegal instruction, `henvcfg.STCE` reads as zero, and `hip.VSTIP` is plain `hvip.VSTIP`.
- **`menvcfg.STCE` = 1 and `henvcfg.STCE` = 0** (bit 63 of the hypervisor's `henvcfg`). The hypervisor keeps the guest's timer in software. A guest access to `stimecmp` raises a virtual-instruction exception, and `hip.VSTIP` is again plain `hvip.VSTIP`.
- **Both set.** The guest owns `vstimecmp`, as long as the counter bits allow it: with `mcounteren.TM` = 0 the access is an illegal instruction, and with `mcounteren.TM` = 1 but `hcounteren.TM` = 0 it raises a virtual-instruction exception.

![Two panels of steps, each marked exit or no exit. Top, with Sstc and henvcfg.STCE = 1: the guest writes stimecmp, which is vstimecmp; the comparator sets hip.VSTIP; the guest traps with scause interrupt 5; its handler writes the next deadline. No step exits, so a tick costs 0 exits. Bottom, without Sstc: the guest calls sbi_set_timer, an exit; the hypervisor arms its own timer for the deadline minus htimedelta; the host timer fires while the guest runs, an exit; the hypervisor sets hvip.VSTIP and enters the guest again; the guest traps with scause interrupt 5; its handler's next set_timer call is the first step of the next tick. A tick costs 2 exits while the guest runs.](figures/timer.svg)

*Figure 2. One guest timer tick. With Sstc the hardware does everything; without it the hypervisor is involved twice per tick.*

**`vstimecmp` belongs to the vCPU.** The register belongs to the physical hart, so a hypervisor that runs several vCPUs on a hart saves `vstimecmp` on every exit and loads it, with `htimedelta`, on every entry. It also writes the register before it first turns on STCE for a guest. The specification gives `vstimecmp` no reset value, and QEMU starts it at 0, a deadline that has already passed, so a guest that enabled its timer interrupt before arming the timer would take one at once. A vCPU that is not running has its `vstimecmp` in memory, where no comparator watches it. The hypervisor must then arm its own timer for $\texttt{vstimecmp} - \texttt{htimedelta}$ in host time, which is exactly the situation of an idle guest.

The SBI timer call keeps working on a machine with Sstc. A hypervisor can implement it by writing the guest's `vstimecmp`, so older guests keep their SBI calls while newer ones use the comparator directly.

<Quiz id="q4" />

## wfi: an idle guest gives its hart back {#wfi}

A kernel with nothing to run executes `wfi` in its idle loop. On a real machine the hart then stalls until an interrupt that is enabled in the mode's `ie` register becomes pending, whatever the global enable bit says, and continues at the next instruction. The specification also lets `wfi` return early for any reason, so treating it as a no-op is a legal implementation.

In a guest, a stalled hart is a physical hart that no other vCPU and no host process can use. The host's timer would bring it back, because HS-level interrupts stay enabled while a guest runs, but until then the hart does nothing.

**`hstatus.VTW`** (bit 21), timeout wait for virtual machines, gives the hart back. [The previous chapter](/hypervisor-sbi-and-virtual-instructions#vtw-vtsr-vtvm) introduced it with VTSR and VTVM; here is what it does to `wfi`. With VTW = 1 and `mstatus.TW` = 0, a `wfi` in VS-mode that does not complete within an implementation-specific bounded time raises a virtual-instruction exception, cause 22. `stval` is written as for an illegal instruction, so it holds either the instruction's bits or 0. An implementation may trap at once, and QEMU does, with the bits in `stval`. If `mstatus.TW` = 1, M-mode's own rule comes first, and the `wfi` raises an illegal-instruction exception instead.

The hypervisor treats the exit as "this vCPU is idle":

1. It adds 4 to `sepc`, so the guest resumes after its `wfi`.
2. If the vCPU already has a pending interrupt that it has enabled in `vsie`, it returns at once, and the interrupt traps into the guest as soon as it runs. The bits to test include the ones the hypervisor would set in `hvip` at the next entry. The guest's `vsstatus.SIE` does not matter, just as the global enable does not matter to a real `wfi`.
3. Otherwise it deschedules the vCPU. It arms a host timer for the vCPU's deadline in host time, either $\texttt{vstimecmp} - \texttt{htimedelta}$ or the software deadline from `set_timer`, and runs something else on the hart.
4. It wakes the vCPU when that timer fires, when a device model raises a line for it, when another vCPU sends it an IPI, or when a message arrives for its interrupt file. The next entry carries the new `hvip`.

A hypervisor could also return at once from every `wfi` exit, which is legal because `wfi` may return early, and let the guest spin in its idle loop. The guest would still be correct, but it would burn the hart and pay one exit per pass of the loop.

<Quiz id="q5" />

> [!DEEPER] Going deeper
>
> - In VU-mode, `wfi` with `mstatus.TW` = 0 always raises a virtual-instruction exception. U-mode may not execute `wfi` on a hart with S-mode, and the H extension reports the same rule for VU-mode as a virtual-instruction exception so that the hypervisor can hand it to the guest kernel as the illegal instruction the guest expects.
> - A hypervisor that does not emulate an instruction behind a virtual-instruction exception should give the guest an illegal-instruction exception instead, by the software trap entry of [the hvip section](#hvip).

## Three guest interrupts on bare metal {#run}

The program in this section runs a hypervisor in HS-mode and a guest in VS-mode on QEMU's virt machine with the H extension and Sstc. The guest receives a software interrupt that the hypervisor raises through `hvip` after an SBI IPI call. It then arms a timer through `vstimecmp`, and the same timer again through `set_timer`, which the hypervisor keeps in software. Between the timers it executes `wfi`, which exits. The hypervisor's setup before it enters the guest uses every register of this chapter:

```asm id="virq-setup"
hs_main:                                # HS-mode: the hypervisor
        la   t0, hs_trap
        csrw stvec, t0
        li   t0, VSSIP | VSTIP | VSEIP
        csrw HIDELEG, t0                # the three VS interrupts go to the guest
        li   t0, 2
        csrw HCOUNTEREN, t0             # the guest may read time
        li   t0, 1
        slli t0, t0, 63
        csrw HENVCFG, t0                # STCE: the guest's stimecmp is vstimecmp
        li   t0, DELTA
        csrw HTIMEDELTA, t0             # the guest's clock runs 100 s ahead
        li   t0, -1
        csrw VSTIMECMP, t0              # no guest deadline yet
        la   a0, m_hstime
        csrr a1, time
        call secs
        li   t0, (1 << 7) | (1 << 21)
        csrs HSTATUS, t0                # SPV = 1, VTW = 1: wfi in VS traps
        li   t0, 1 << 8
        csrs sstatus, t0                # SPP = 1: sret enters VS
        la   t0, guest
        csrw sepc, t0
        sret
```

On a `wfi` exit the hypervisor waits until the guest has a timer interrupt from either source. `hip.VSTIP` covers the comparator. The software deadline, all ones when there is none, is compared with the guest's clock, and the hypervisor raises `hvip.VSTIP` when it passes:

```asm id="virq-idle"
        la   t2, deadline
1:      csrr t0, HIP                    # idle until the guest has an interrupt
        andi t0, t0, VSTIP
        bnez t0, 2f
        ld   t1, 0(t2)
        addi t0, t1, 1
        beqz t0, 1b                     # no software deadline
        csrr t0, time
        csrr t3, HTIMEDELTA
        add  t0, t0, t3                 # the guest's time now
        bltu t0, t1, 1b
        li   t0, VSTIP
        csrs HVIP, t0                   # the software deadline passed
```

A real hypervisor would run another vCPU instead of looping here; the test that decides when to enter the guest again is the same.

<details><summary>Full program</summary>

```asm id="virq-full"
# Interrupts for a guest on QEMU's virt machine: a software interrupt
# raised through hvip, a timer through vstimecmp, the same timer kept in
# software, a clock offset by htimedelta, and a wfi that exits.
# M-mode drops to HS-mode; HS runs a guest in VS-mode with hstatus.VTW set.
        .equ UART,       0x10000000
        .equ HSTATUS,    0x600
        .equ HIDELEG,    0x603
        .equ HTIMEDELTA, 0x605
        .equ HCOUNTEREN, 0x606
        .equ HENVCFG,    0x60a
        .equ HIP,        0x644
        .equ HVIP,       0x645
        .equ MENVCFG,    0x30a
        .equ STIMECMP,   0x14d
        .equ VSTIMECMP,  0x24d
        .equ VSSIP,      1 << 2
        .equ VSTIP,      1 << 6
        .equ VSEIP,      1 << 10
        .equ HZ,         10000000       # the virt machine's time runs at 10 MHz
        .equ DELTA,      1000000000     # htimedelta: 100 s ahead
        .equ EID_TIME,   ('T' << 24) | ('I' << 16) | ('M' << 8) | 'E'
        .equ WFI,        (0x105 << 20) | 0x73   # funct12 0x105, opcode SYSTEM
        .equ EID_IPI,    0x735049

        .option norvc                   # 4-byte instructions: stvec stays aligned
        .section .text.init
        .globl _start
_start:                                 # M-mode
        li   t0, -1
        csrw pmpaddr0, t0               # S and U may reach all memory
        li   t0, 0x1f
        csrw pmpcfg0, t0
        li   t0, (1 << 10) | (1 << 22)
        csrw medeleg, t0                # VS ecall, virtual instruction: to HS
        li   t0, 2
        csrw mcounteren, t0             # TM: lower modes may read time
        li   t0, 1
        slli t0, t0, 63
        csrs MENVCFG, t0                # STCE: Sstc on for HS
        la   a0, m_vst0
        call puts
        csrr a1, VSTIMECMP              # never written yet
        call dec
        call nl
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S and MPV = 0: mret enters HS
        la   t0, hs_main
        csrw mepc, t0
        mret

hs_main:                                # HS-mode: the hypervisor
        la   t0, hs_trap
        csrw stvec, t0
        li   t0, VSSIP | VSTIP | VSEIP
        csrw HIDELEG, t0                # the three VS interrupts go to the guest
        li   t0, 2
        csrw HCOUNTEREN, t0             # the guest may read time
        li   t0, 1
        slli t0, t0, 63
        csrw HENVCFG, t0                # STCE: the guest's stimecmp is vstimecmp
        li   t0, DELTA
        csrw HTIMEDELTA, t0             # the guest's clock runs 100 s ahead
        li   t0, -1
        csrw VSTIMECMP, t0              # no guest deadline yet
        la   a0, m_hstime
        csrr a1, time
        call secs
        li   t0, (1 << 7) | (1 << 21)
        csrs HSTATUS, t0                # SPV = 1, VTW = 1: wfi in VS traps
        li   t0, 1 << 8
        csrs sstatus, t0                # SPP = 1: sret enters VS
        la   t0, guest
        csrw sepc, t0
        sret

guest:                                  # VS-mode: the guest kernel
        li   s1, 0                      # 0 until the guest uses the SBI timer
        la   t0, vs_trap
        csrw stvec, t0                  # vstvec
        li   t0, (1 << 1) | (1 << 5)
        csrw sie, t0                    # vsie: SSIE and STIE
        csrsi sstatus, 2                # vsstatus.SIE
        la   a0, m_vstime
        csrr a1, time                   # host time + htimedelta
        call secs
        li   a7, EID_IPI                # 1. send_ipi(mask 1, base 0): to itself
        li   a6, 0
        li   a0, 1
        li   a1, 0
        ecall
        csrr t0, time                   # 2. the timer in hardware (Sstc)
        li   t1, HZ / 100
        add  t0, t0, t1
        csrw STIMECMP, t0               # vstimecmp, 10 ms ahead: no exit
        wfi                             # nothing to do: an exit
        li   s1, 1                      # 3. the timer through the SBI
        csrr a0, time
        li   t1, HZ / 100
        add  a0, a0, t1
        li   a7, EID_TIME               # set_timer(now + 10 ms): an exit
        li   a6, 0
        ecall
        wfi
        li   a7, ('S' << 24) | ('R' << 16) | ('S' << 8) | 'T'
        li   a6, 0
        ecall

vs_trap:                                # VS-mode: the guest's own trap handler
        csrr s2, scause                 # vscause
        slli s3, s2, 1
        srli s3, s3, 1                  # the code without the interrupt bit
        la   a0, m_vsint
        call puts
        mv   a1, s3
        call dec
        li   t0, 1
        bne  s3, t0, 1f
        la   a0, m_ssip                 # software interrupt
        call puts
        call nl
        csrci sip, 2                    # clear SSIP, which is hvip.VSSIP
        sret
1:      bnez s1, 2f
        la   a0, m_stcmp                # timer, Sstc
        call puts
        call nl
        li   t0, -1
        csrw STIMECMP, t0               # a deadline that never comes
        sret
2:      la   a0, m_settm                # timer, through the SBI
        call puts
        call nl
        li   a0, -1
        li   a7, EID_TIME
        li   a6, 0
        ecall                           # set_timer(forever)
        sret

hs_trap:                                # HS-mode: an exit
        mv   t5, a7                     # the guest keeps nothing in t5, t6
        mv   t6, a0
        csrr s4, scause
        li   t0, 22
        beq  s4, t0, virt_inst
        li   t0, EID_IPI                # cause 10: an SBI call
        beq  t5, t0, ipi
        li   t0, EID_TIME
        beq  t5, t0, set_timer
        la   a0, m_reset                # system_reset
        call puts
        call nl
        j    pass
ipi:    li   t0, VSSIP
        csrs HVIP, t0                   # raise the guest's software interrupt
        la   a0, m_ipi
        call puts
        call nl
        j    back
set_timer:
        la   t0, deadline
        sd   t6, 0(t0)                  # kept in software, in guest time
        li   t0, VSTIP
        csrc HVIP, t0                   # an old timer interrupt is answered
        la   a0, m_kept
        addi t6, t6, 1
        bnez t6, 1f
        la   a0, m_cleared
1:      call puts
        call nl
        j    back
virt_inst:                              # the guest's wfi
        la   a0, m_wfi
        call puts
        mv   a1, s4
        call dec
        la   a0, m_iswfi
        csrr t0, stval                  # the instruction's bits
        li   t1, WFI
        beq  t0, t1, 5f
        la   a0, m_notwfi
5:      call puts
        la   a0, m_hvip
        call puts
        csrr a1, HVIP
        andi a1, a1, VSSIP | VSTIP | VSEIP
        call hex
        call nl
        la   t2, deadline
1:      csrr t0, HIP                    # idle until the guest has an interrupt
        andi t0, t0, VSTIP
        bnez t0, 2f
        ld   t1, 0(t2)
        addi t0, t1, 1
        beqz t0, 1b                     # no software deadline
        csrr t0, time
        csrr t3, HTIMEDELTA
        add  t0, t0, t3                 # the guest's time now
        bltu t0, t1, 1b
        li   t0, VSTIP
        csrs HVIP, t0                   # the software deadline passed
        la   a0, m_soft
        call puts
        call nl
        j    back
2:      la   a0, m_hard                 # the comparator raised it
        call puts
        csrr a1, HIP
        srli a1, a1, 6
        andi a1, a1, 1
        call dec
        la   a0, m_hvip6
        call puts
        csrr a1, HVIP
        srli a1, a1, 6
        andi a1, a1, 1
        call dec
        call nl
back:   csrr t0, sepc
        addi t0, t0, 4                  # past the ecall or the wfi
        csrw sepc, t0
        sret

secs:                                   # the string at a0, then a1 / HZ, " s"
        mv   s6, ra
        call puts
        li   t0, HZ
        divu a1, a1, t0
        call dec
        la   a0, m_s
        call puts
        call nl
        mv   ra, s6
        ret

puts:                                   # the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

hex:                                    # a1 in hex, no leading zeros
        li   t0, UART
        li   t1, '0'
        sb   t1, 0(t0)
        li   t1, 'x'
        sb   t1, 0(t0)
        li   t2, 60                     # shift of the current digit
        li   t3, 0                      # 1 once a digit is printed
1:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 2f
        bnez t3, 2f
        bnez t2, 4f                     # a leading zero: skip it
2:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 3f
        addi t1, t1, 'a' - '0' - 10
3:      addi t1, t1, '0'
        sb   t1, 0(t0)
4:      addi t2, t2, -4
        bgez t2, 1b
        ret

dec:                                    # a1 as a signed decimal
        li   t0, UART
        bgez a1, 1f
        li   t1, '-'
        sb   t1, 0(t0)
        neg  a1, a1
1:      la   t2, digits_end
        li   t3, 10
2:      remu t1, a1, t3
        addi t1, t1, '0'
        addi t2, t2, -1
        sb   t1, 0(t2)
        divu a1, a1, t3
        bnez a1, 2b
3:      lbu  t1, 0(t2)
        beqz t1, 4f
        sb   t1, 0(t0)
        addi t2, t2, 1
        j    3b
4:      ret

nl:     li   t0, UART
        li   t1, '\n'
        sb   t1, 0(t0)
        ret

        .include "exit.S"

        .section .rodata
m_vst0:    .asciz "m   vstimecmp before any write: "
m_hstime:  .asciz "hs  time "
m_vstime:  .asciz "vs  time "
m_s:       .asciz " s"
m_ipi:     .asciz "hs  send_ipi: hvip.VSSIP = 1"
m_vsint:   .asciz "vs  interrupt "
m_ssip:    .asciz ", clears sip.SSIP"
m_stcmp:   .asciz ", sets stimecmp to -1"
m_settm:   .asciz ", calls set_timer(-1)"
m_wfi:     .asciz "hs  wfi: scause "
m_iswfi:   .asciz ", stval holds wfi"
m_notwfi:  .asciz ", stval holds something else"
m_hvip:    .asciz ", hvip VS bits "
m_hard:    .asciz "hs  vstimecmp passed: hip.VSTIP = "
m_hvip6:   .asciz ", hvip.VSTIP = "
m_soft:    .asciz "hs  deadline passed: hvip.VSTIP = 1"
m_kept:    .asciz "hs  set_timer: deadline kept in software"
m_cleared: .asciz "hs  set_timer(-1): hvip.VSTIP = 0"
m_reset:   .asciz "hs  system_reset"

        .data
        .balign 8
deadline:  .dword -1                    # the software deadline, guest time
digits:    .zero 24
digits_end:
        .zero 8
```

</details>

It prints:

```text id="virq-out"
m   vstimecmp before any write: 0
hs  time 0 s
vs  time 100 s
hs  send_ipi: hvip.VSSIP = 1
vs  interrupt 1, clears sip.SSIP
hs  wfi: scause 22, stval holds wfi, hvip VS bits 0x0
hs  vstimecmp passed: hip.VSTIP = 1, hvip.VSTIP = 0
vs  interrupt 5, sets stimecmp to -1
hs  set_timer: deadline kept in software
hs  wfi: scause 22, stval holds wfi, hvip VS bits 0x0
hs  deadline passed: hvip.VSTIP = 1
vs  interrupt 5, calls set_timer(-1)
hs  set_timer(-1): hvip.VSTIP = 0
hs  system_reset
```

M-mode reads `vstimecmp` as 0 before anyone has written it. The hypervisor's clock reads 0 seconds and the guest's 100: `htimedelta` is $10^9$ ticks, which is 100 seconds at the virt machine's 10 MHz. The IPI sets `hvip.VSSIP`, and the guest takes interrupt 1 the moment `sret` returns it to VS-mode. Its `csrci sip, 2` clears `hvip.VSSIP`, which is why the next line shows no VS bits in `hvip`.

The guest's `wfi` exits with cause 22, and `stval` holds the instruction. With Sstc, the hypervisor only waits: the comparator sets `hip.VSTIP` while `hvip.VSTIP` stays 0, and the guest takes interrupt 5. Through the SBI the guest receives the same interrupt 5, but an `ecall` armed it, the hypervisor raised `hvip.VSTIP` itself, and the guest's `set_timer(-1)` lowered it again.

## An emulated interrupt controller {#emulated-plic}

A guest kernel finds its external interrupts through an interrupt controller at a physical address, usually a [PLIC](/riscv-plic). The hypervisor [leaves the controller's pages out of the G stage](/trap-and-emulate-mmio#unmapped), so every guest access to them is a guest-page fault that the hypervisor [decodes and emulates](/trap-and-emulate-mmio#decode). Behind those accesses sits a model of the controller, and its one output for each guest hart is the decision whether to set `hvip.VSEIP`.

The model keeps, for every source, a priority and three bits: `level`, the current state of the device model's line; `pending`, a request waiting to be claimed; and `inservice`, claimed and not yet completed. For each guest context it keeps an enable bit per source and a [threshold](/riscv-plic#priority-threshold). The rules are those of the PLIC, applied to levels:

- **A line goes high.** The source becomes pending unless it is in service.
- **Claim**, a guest load from the context's claim/complete register. The model picks the pending, enabled source with the highest priority above the threshold, the lowest number on a tie, clears its pending bit, marks it in service and returns its number. It returns 0 if there is none.
- **Complete**, a guest store of the number to the same register. The source leaves service, and if its line is still high, it becomes pending again.
- **VSEIP** is 1 exactly when a claim would return a source.

```c id="vplic-core"
static int vseip(void) { return best() != 0; }  /* goes into hvip */

static void set_level(int i, int high)
{
    uint32_t b = 1u << i;
    if (high) {
        level |= b;
        if (!(inservice & b))
            pending |= b;
    } else {
        level &= ~b;
        pending &= ~b;              /* a dropped line withdraws it */
    }
}

static void complete(int i)         /* a guest store: an exit */
{
    uint32_t b = 1u << i;
    inservice &= ~b;
    if (level & b)
        pending |= b;               /* still high: ask again */
}
```

The program models the virtual UART on source 10 with priority 1. Two bytes arrive and the guest reads one per interrupt. Then one byte arrives, the guest raises the threshold for a moment, and finally it reads the byte by polling before it claims anything.

<details><summary>Full program</summary>

```c id="vplic-full"
#include <stdio.h>
#include <stdint.h>

/* A level-triggered PLIC model for one guest context, kept the way a
   hypervisor keeps it: a level, a pending bit and an in-service bit per
   source, plus priorities, enables and a threshold. VSEIP is derived. */
static uint32_t level, pending, inservice, enable;
static unsigned prio[32], threshold;
static int waiting;                 /* bytes the virtual UART holds */

static int best(void)               /* what a claim would return */
{
    int id = 0;
    for (int i = 1; i < 32; i++)
        if ((pending & enable & (1u << i)) && prio[i] > threshold &&
            (id == 0 || prio[i] > prio[id]))
            id = i;
    return id;
}

static int vseip(void) { return best() != 0; }  /* goes into hvip */

static void set_level(int i, int high)
{
    uint32_t b = 1u << i;
    if (high) {
        level |= b;
        if (!(inservice & b))
            pending |= b;
    } else {
        level &= ~b;
        pending &= ~b;              /* a dropped line withdraws it */
    }
}

static int claim(void)              /* a guest load: an exit */
{
    int i = best();
    if (i) {
        pending &= ~(1u << i);
        inservice |= 1u << i;
    }
    return i;
}

static void complete(int i)         /* a guest store: an exit */
{
    uint32_t b = 1u << i;
    inservice &= ~b;
    if (level & b)
        pending |= b;               /* still high: ask again */
}

static void show(const char *what)
{
    printf("%-15s level %u pending %u in-service %u VSEIP %d\n", what,
           (unsigned)(level >> 10) & 1, (unsigned)(pending >> 10) & 1,
           (unsigned)(inservice >> 10) & 1, vseip());
}

static void arrive(int n) { waiting += n; set_level(10, waiting > 0); }
static void read1(void)   { waiting--;    set_level(10, waiting > 0); }

static int claim_show(void)
{
    char s[24];
    int i = claim();
    snprintf(s, sizeof s, "claim -> %d", i);
    show(s);
    return i;
}

static void complete_show(int i)
{
    char s[24];
    complete(i);
    snprintf(s, sizeof s, "complete %d", i);
    show(s);
}

int main(void)
{
    prio[10] = 1;                   /* the UART is source 10 */
    enable = 1u << 10;
    arrive(2);       show("2 bytes arrive");
    int id = claim_show();
    read1();         show("read a byte");
    complete_show(id);
    id = claim_show();
    read1();         show("read a byte");
    complete_show(id);
    arrive(1);       show("1 byte arrives");
    threshold = 1;   show("threshold 1");
    threshold = 0;   show("threshold 0");
    read1();         show("polled it");
    claim_show();
    return 0;
}
```

</details>

```text id="vplic-out"
2 bytes arrive  level 1 pending 1 in-service 0 VSEIP 1
claim -> 10     level 1 pending 0 in-service 1 VSEIP 0
read a byte     level 1 pending 0 in-service 1 VSEIP 0
complete 10     level 1 pending 1 in-service 0 VSEIP 1
claim -> 10     level 1 pending 0 in-service 1 VSEIP 0
read a byte     level 0 pending 0 in-service 1 VSEIP 0
complete 10     level 0 pending 0 in-service 0 VSEIP 0
1 byte arrives  level 1 pending 1 in-service 0 VSEIP 1
threshold 1     level 1 pending 1 in-service 0 VSEIP 0
threshold 0     level 1 pending 1 in-service 0 VSEIP 1
polled it       level 0 pending 0 in-service 0 VSEIP 0
claim -> 0      level 0 pending 0 in-service 0 VSEIP 0
```

![A grid with one row per step and four columns, level, pending, in service and VSEIP; a filled cell means 1. Two bytes arrive: level, pending and VSEIP. Claim returns 10: level and in service. The guest reads one byte: the line stays high. Complete 10: in service clears and, because the line is still high, pending and VSEIP are set again. The second claim returns 10. Reading the second byte drops the level. Complete 10 leaves everything clear. One byte arrives: level, pending and VSEIP. Threshold 1 hides the source, whose priority is 1, so VSEIP is 0 while level and pending stay 1. Threshold 0 shows it again. The guest polls the byte before claiming: level and pending clear, so the last claim returns 0.](figures/vplic-steps.svg)

*Figure 3. Source 10 through two interrupts, a raised threshold and a withdrawn request. A filled cell is 1.*

The fourth row is where levels pay off. The guest has read one byte of two and completes, and because the line is still high, the source is pending again and VSEIP returns: the second byte gets its own interrupt. Nothing can be lost between the moment the handler looked at the device and the moment it completed. The threshold rows show that VSEIP follows the context's view and not the raw pending bit. In the last rows the guest polled the byte first, the line dropped, and the model withdrew the request, so the claim returns 0. A real PLIC gateway cannot take back a request it has forwarded, so on a real PLIC that claim would return 10 with nothing left to do. The model borrows one rule from the APLIC's level-sensitive sources: a pending request is withdrawn when the line drops. It keeps the PLIC's claim and in-service state otherwise (in the APLIC's direct mode the pending bit is a plain copy of the line, and a claim does not clear it). A guest driver copes with either answer.

Keeping levels has a second benefit. The whole state follows from the device models' lines, so the controller can be rebuilt from scratch, for example after a virtual machine moves to another host: create an empty model and replay every line that is high.

The cost is exits. Every claim and every complete is an access to an unmapped page, so each external interrupt costs the guest at least two exits at the controller, in addition to its accesses to the device itself.

<Quiz id="q6" />

## AIA guest interrupt files {#aia}

The [Advanced Interrupt Architecture](/riscv-plic#aia) replaces wires with messages. A device signals an interrupt by storing an identity number into a page that belongs to an **interrupt file** in a hart's IMSIC. The file keeps a pending bit and an enable bit for each identity, and the hart claims the best pending identity with one CSR access to `stopei`. Each hart's IMSIC has a file for M-mode and one for S-mode.

With the H extension, an IMSIC may also have **guest interrupt files**, one for each virtual hart that can receive interrupts directly on that physical hart. Their number is GEILEN, which may be anything from 0 to 63 on RV64. Each guest file behaves exactly like a supervisor-level file.

**`hstatus.VGEIN`** (bits 17:12) names the guest file that belongs to the vCPU now running on this hart. While the guest runs, its `siselect`, `sireg` and `stopei` reach that file directly, with no exit, and the file's pending interrupt appears in bit VGEIN of `hgeip`, one of the three inputs of `hip.VSEIP`. A device whose messages are aimed at that file, through an IOMMU that translates the guest's addresses, interrupts the guest and is claimed by it with no hypervisor code in the path at all.

With **VGEIN = 0**, no guest file is selected. A guest access to `stopei`, or to the file's registers through `sireg`, then raises a virtual-instruction exception. The hypervisor emulates the file in memory and raises the guest's external interrupt through `hvip.VSEIP`, as for the PLIC model. This is also the fallback when a hart has more vCPUs than guest files.

**`hgeip` and `hgeie`** have one bit per guest file. `hgeip` shows which files have an interrupt that is pending and enabled, and `hgeie` chooses which of those raise the hypervisor's own interrupt, SGEI, code 12: `hip.SGEIP` is 1 exactly when `hgeip` AND `hgeie` is nonzero. This serves a vCPU that is not running but still owns a file on this hart. A message for it raises SGEI in HS-mode, and the hypervisor schedules the vCPU. `hgeie` does not affect the VSEIP that VGEIN selects, and `hideleg` bit 12 is read-only zero, so SGEI always stays with the hypervisor.

![Three panels, each a row of three boxes. Emulated PLIC: a device model raises line 10, the PLIC model sets hvip.VSEIP, the guest traps with scause 9; claim and complete are MMIO accesses that cost 2 exits. IMSIC file in software, with VGEIN = 0: a device model makes an identity pending in a file kept in memory, the hypervisor sets hvip.VSEIP, the guest traps with scause 9; each stopei or sireg access is an exit. IMSIC guest file in hardware, with VGEIN = g: an MSI store writes the identity into guest file g, bit g of hgeip sets hip.VSEIP, the guest traps with scause 9 and claims through stopei with no exit; while the vCPU is not running, bit g of hgeie raises SGEI, code 12, in HS-mode.](figures/controllers.svg)

*Figure 4. One guest external interrupt under three controllers. Only a guest file in hardware lets the guest take and claim it without an exit.*

Guest files have limits. There are at most GEILEN of them per hart, and each is tied to its physical hart. A vCPU that moves to another hart must move its file's state: disable delivery at the old file, point the device's messages at a file on the new hart, copy the pending and enable bits across, and enable delivery there. The AIA has no hardware help for a guest's APLIC, so a guest that expects one gets an emulated APLIC, like the PLIC model above.

<Quiz id="q7" />

> [!DEEPER] Going deeper
>
> - The AIA specification recommends an order for moving a vCPU's guest file: save `eidelivery` and `eithreshold` and set `eidelivery` to 0 at the old file; clear the new file's pending bits; retarget IOMMUs and APLICs; dump the old file's `eip` and `eie` arrays; OR the pending bits into the new file and load its enables; restore `eithreshold` and `eidelivery`. Resuming the vCPU before the last step could let it see one device's interrupts out of order.
> - A hypervisor can inject an emulated interrupt into a guest that owns a hardware file by setting a pending bit in that file through `vsiselect` and `vsireg`, so all of that guest's external interrupts arrive through the one file it sees.

## Exercise: counting timer exits {#exercise}

A guest kernel ticks at 100 Hz. In one second it is busy for 60 ticks and idle in `wfi` for the other 40. The hypervisor sets VTW = 1, the hart traps every `wfi` at once, and an idle vCPU is descheduled until its deadline. How many exits do the timer and the idle loop cause in that second without Sstc, and how many with Sstc?

> [!SOLUTION] Show solution
>
> 1. **Busy tick without Sstc.** The host timer fires while the guest runs, which is one exit. The hypervisor sets `hvip.VSTIP` and enters the guest, whose handler calls `set_timer` for the next tick, a second exit. That is 2 exits per tick.
> 2. **Idle tick without Sstc.** The vCPU is descheduled when the host timer fires, so no exit is needed to get it out. The hypervisor enters it with `hvip.VSTIP` set, the handler calls `set_timer` (one exit), and the idle loop executes `wfi` again (a second exit). That is also 2 exits per tick.
> 3. Without Sstc the second costs
>
>    $$
>    60 \times 2 + 40 \times 2 = 200 \text{ exits}.
>    $$
>
> 4. **With Sstc.** A busy tick costs nothing: the comparator raises VSTIP and the handler writes `vstimecmp`. An idle tick costs only the `wfi` exit, since the hypervisor's own timer brings the vCPU back and the comparator does the rest. So
>
>    $$
>    60 \times 0 + 40 \times 1 = 40 \text{ exits},
>    $$
>
>    one fifth as many.

<Quiz id="q8" />

The two lab chapters, [Build a tiny hypervisor I](/build-a-tiny-hypervisor-1) and [II](/build-a-tiny-hypervisor-2), turn these pieces into a working hypervisor, ending with [a guest that counts timer ticks](/build-a-tiny-hypervisor-2#timer) injected through `hvip`.
