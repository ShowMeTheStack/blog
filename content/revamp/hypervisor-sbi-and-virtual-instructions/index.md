---
title: "The Hypervisor Extension V: SBI for Guests and Virtual-Instruction Traps"
slug: "hypervisor-sbi-and-virtual-instructions"
date: "2026-12-22"
updated: "2026-12-22"
description: "A guest kernel calls its firmware with ecall and runs privileged instructions as if it owned the machine. This chapter shows how a RISC-V hypervisor answers the guest's SBI calls, which guest instructions raise the virtual-instruction exception (hstatus.VTW, VTSR, VTVM and hcounteren), and how the hypervisor emulates or reflects them."
tags: [risc-v, hypervisor, h-extension, sbi, virtualization, virtual-instruction, hcounteren, csr, traps]
series: "riscv"
series_order: 36
teaches: [vs-ecall-to-hs, hypervisor-as-sbi, virtual-instruction-trap, vtw-vtsr-vtvm, hcounteren-and-guest-counters, csr-emulation-for-guests]
mentions: [sbi-calling-convention, sbi-extensions, mcause-scause-codes, h-trap-routing, scounteren]
prerequisites: [trap-and-emulate-mmio]
merged_from: []
---

A guest kernel is written for a real machine. It expects firmware underneath that answers its SBI calls, and it executes privileged instructions such as `wfi`, `sret` and reads of the cycle counter without asking anyone. Under the H extension the hypervisor plays both parts. It is the firmware the guest calls, and it decides which of the guest's privileged instructions run directly and which stop so that it can step in.

The first half of this chapter follows a guest's `ecall` into the hypervisor and looks at what each standard SBI extension means when the caller is a virtual machine. The second half covers the virtual-instruction exception, the `hstatus` bits and the counter-enable register that raise it, and how a hypervisor emulates the trapped instruction or hands the guest the exception real hardware would have raised. Two bare-metal programs on QEMU show both halves running.

**Prerequisites:** [the SBI](/riscv-boot-sbi-and-device-trees#sbi) and [its standard extensions](/riscv-boot-sbi-and-device-trees#sbi-extensions); the [modes, CSRs and trap routing of the H extension](/h-extension-modes-and-csrs); [the six CSR instructions](/riscv-csrs-fence-i-and-the-extension-landscape#csr-instructions); and [trap-and-emulate for devices](/trap-and-emulate-mmio), whose way of handling an exit this chapter reuses.

## A guest's ecall goes to the hypervisor {#vs-ecall}

On a machine without the H extension, a kernel calls its firmware with the [SBI calling convention](/riscv-boot-sbi-and-device-trees#sbi): the extension ID (EID) in `a7`, the function ID (FID) in `a6`, up to six arguments in `a0` to `a5`, and an `ecall`. The firmware answers with an error code in `a0` and a value in `a1` and leaves every other register as it was. The `ecall` in S-mode raises the exception "environment call from S-mode", cause 9, which the firmware keeps for itself.

A guest kernel is an unmodified kernel, so it makes the same call with the same instructions. It runs in VS-mode, however, and there the `ecall` raises a different exception, **environment call from VS-mode, cause 10**. The privileged specification gives the two calls separate codes so that they can be delegated separately. The firmware sets bit 10 of `medeleg`, which passes cause 10 to HS-mode (OpenSBI does this on every hart with the H extension), and it leaves bit 9 clear, so the hypervisor's own SBI calls still reach the firmware. Bit 10 of [`hedeleg`](/h-extension-modes-and-csrs#trap-routing) is read-only zero, so the guest kernel's call can never be delegated to the guest itself. Every SBI call of a guest therefore ends in HS-mode, and whatever SBI the guest believes it has is whatever the hypervisor implements.

With the H extension the [ecall ladder](/riscv-supervisor-mode#ecall-ladder) has five rungs:

| `ecall` in | Cause | Usually handled in |
|---|---|---|
| VU-mode | 8 | VS-mode, the guest kernel, when `hedeleg` bit 8 is set |
| VS-mode | 10 | HS-mode, the hypervisor |
| U-mode | 8 | HS-mode, the host kernel |
| HS-mode | 9 | M-mode, the firmware |
| M-mode | 11 | M-mode |

A guest process shares cause 8 with a host process, so a guest kernel sees its system calls under the code it expects. A trap taken while V = 0 never goes to VS-mode, so `hedeleg` bit 8 affects the guest's system calls alone and never a host process's.

![Three boxes from top to bottom. Top, the guest kernel in VS-mode before the call: a7 holds the extension ID, a6 the function ID, a0 to a5 the arguments, and it executes ecall. An arrow labelled cause 10, V becomes 0, leads down to the hypervisor in HS-mode: it saves the guest's registers, reads a7, a6 and a0 to a5 from the saved copy, does the work for this virtual machine, writes the error to the saved a0 and the value to the saved a1, adds 4 to sepc and executes sret. An arrow labelled sret, SPV is 1, leads to the bottom box, the guest kernel after the ecall: a0 holds the error, a1 the value, every other register is unchanged, and execution continues at the next instruction. A note at the bottom says that the firmware in M-mode never sees the call, because medeleg bit 10 is set and hedeleg bit 10 is read-only zero.](figures/sbi-call.svg)

*Figure 1. One SBI call from a guest. The hypervisor plays the firmware's part, and the firmware below it is not involved.*

The exit arrives at the hypervisor's `stvec` with V = 0, `hstatus.SPV` = 1 and `sstatus.SPP` = 1, the marks of a trap from VS-mode. The handler saves the guest's registers, because it needs some of them for its own work, and reads the call from the saved copy. When the work is done it writes the error and the value into the saved `a0` and `a1`, adds 4 to `sepc` and executes `sret`. SPV is still 1, so the `sret` returns to VS-mode, and the guest continues after its `ecall` with only `a0` and `a1` changed, exactly as it would on real firmware.

Two details are easy to get wrong. The first is the 4. A trap leaves `sepc` at the instruction that trapped, so a handler that forgot to advance it would send the guest into the same call forever. An `ecall` is always 4 bytes long, since the compressed extension has no compressed `ecall`: a guest whose `ecall` sits at guest address 1000 finds 1000 in its saved `sepc` and resumes at 1004. [The previous chapter](/trap-and-emulate-mmio#dispatch) had to step by 2 over a compressed load or store; here that case cannot arise.

The second detail is the promise about registers. The handler must restore every guest register it used except `a0` and `a1`, because guest kernels rely on it: the C wrapper from [the SBI chapter](/riscv-boot-sbi-and-device-trees#sbi) tells the compiler that only `a0` and `a1` change. A hypervisor that saves the whole register file on every exit, as the program below does, keeps the promise automatically.

<Quiz id="q1" />

## The hypervisor is the guest's SBI implementation {#hypervisor-as-sbi}

The SBI specification expects this arrangement. It calls whatever provides the SBI the supervisor execution environment, which can be firmware in M-mode or a hypervisor in HS-mode; in the second case the harts the caller sees are virtual harts, the VS-mode contexts of the guest. A hypervisor therefore implements the SBI for each virtual machine, on top of the virtual CPUs (vCPUs) and memory it manages for it. It also calls the real firmware's SBI itself, with cause 9, so a machine running guests has two SBI layers.

The functions keep their numbers and arguments, but three things change their meaning when the caller is a guest.

- **Addresses.** Every physical address that a guest passes is a guest physical address. The hypervisor translates it through its [G stage](/two-stage-translation) and checks that it lies inside the guest's memory before it touches anything.
- **Hart IDs.** A hart ID names a vCPU of this virtual machine. The vCPU may be running on any physical hart at the moment, or on none.
- **The system.** "The system" is the virtual machine. A shutdown stops this machine's vCPUs and leaves the host and its other guests running.

![A column of seven boxes, one per SBI extension, each with what the hypervisor does when the guest calls it. Base: report the SBI version, the hypervisor's own implementation ID, and probe answers for the extensions it exposes. DBCN, debug console: check that the guest physical buffer lies in guest RAM, translate it and copy the bytes to the virtual machine's console. SRST, system reset: stop or restart this virtual machine only. TIME: convert the deadline from guest time, arm a host timer, and inject the virtual timer interrupt through hvip when it expires. IPI: mark a virtual software interrupt pending for each named vCPU and interrupt the physical hart running it. HSM, hart state management: start a stopped vCPU at a guest physical address with a0 equal to its hart ID and a1 equal to opaque. RFENCE: execute hfence.vvma for this machine's VMID, or fence.i, on every physical hart that may hold the named vCPUs' state.](figures/sbi-extensions.svg)

*Figure 2. The standard extensions as a hypervisor implements them. The guest sees the same interface as on a real board.*

**Base** works as on firmware. `get_spec_version` reports the SBI version the hypervisor implements: for version 3.0 the major number 3 goes in bits 30:24 and the minor number 0 in bits 23:0, so the value is $3 \cdot 2^{24}$, which is `0x300_0000`. `get_impl_id` returns the hypervisor's own registered ID (KVM is 3, Xen 7 and bhyve 11), so a guest can recognise its hypervisor. `probe_extension` answers 1 for each extension the hypervisor exposes and 0 for the rest. A hypervisor may hide an extension it implements, for example so that the virtual machine can later move to a host that lacks it; to the guest, a hidden extension looks like one the firmware never had, and every call returns `SBI_ERR_NOT_SUPPORTED`, which is -2.

**DBCN**, the debug console, is where guest physical addresses first matter. Its `console_write` takes the number of bytes in `a0` and the buffer's address in two registers, `a1` for the low 64 bits and `a2` for the high bits. The hypervisor checks that all `num_bytes` bytes lie in guest RAM, translates the address, copies the bytes to the virtual machine's console (a terminal, a log file or a socket on the host) and returns the number of bytes written in `a1`. A buffer outside guest RAM gets `SBI_ERR_INVALID_PARAM`, which is -3. The call is also cheap in exits: a 14-character message costs one exit, while printing it through the emulated UART of [the previous chapter](/trap-and-emulate-mmio#two-exits), with one exit for polling the line status and one for the character, costs $14 \times 2 = 28$.

**SRST**, system reset, takes a reset type in `a0` (0 for shutdown, 1 for a cold reboot, 2 for a warm reboot) and a reason in `a1`. The hypervisor stops or restarts this virtual machine. A reserved reset type gets -3, and a reboot that the hypervisor does not offer gets -2.

**TIME** has one function, `set_timer`, whose argument is an absolute value of the guest's `time`, which differs from the host's by the offset in `htimedelta`. The hypervisor converts the deadline to host time, arms a timer of its own, clears the guest's pending timer interrupt if the new deadline lies in the future and, when the deadline passes, injects a virtual timer interrupt. A guest whose hart has Sstc programs `vstimecmp` itself and needs no call. The details of both paths belong to [the next chapter](/virtual-interrupts-and-guest-timers#software-timer).

**IPI** sends a software interrupt to the harts named by a hart mask in `a0` and a base hart ID in `a1`, as on hardware. Here each named hart is a vCPU. The hypervisor [marks a virtual supervisor software interrupt pending](/virtual-interrupts-and-guest-timers#hvip) for each one, and if a target vCPU is running on another physical hart, it interrupts that hart so the vCPU exits and receives the interrupt before it runs guest code again. A hart ID that names no vCPU makes the call fail with -3.

**HSM**, hart state management, is how a guest kernel with several vCPUs brings up the secondary ones. `hart_start(hartid, start_addr, opaque)` names a stopped vCPU. The hypervisor sets up that vCPU so that it starts in VS-mode at `start_addr` with `a0` holding its hart ID, `a1` holding `opaque`, `vsatp` = 0 and `vsstatus.SIE` = 0, the register state the SBI specification prescribes, and then makes it runnable. `start_addr` is a guest physical address, and one outside guest memory gets `SBI_ERR_INVALID_ADDRESS`, -5. A hart ID that names no vCPU gets -3, and a vCPU that is already running gets `SBI_ERR_ALREADY_AVAILABLE`, -6. `hart_get_status` reports the vCPU's state as the hypervisor keeps it.

**RFENCE** asks other harts to flush. A guest that changes a page table shared by its vCPUs calls `remote_sfence_vma` with a hart mask and an address range. A hart can only fence itself, so the hypervisor has each physical hart that may hold the named vCPUs' translations execute [`hfence.vvma`](/two-stage-translation#hfence), which flushes VS-stage translations of the virtual machine whose VMID is in `hgatp` (guest virtual address in `rs1`, guest ASID in `rs2`). A vCPU that is not running can be marked instead, so that whichever hart runs it next flushes first. `remote_fence_i` becomes `fence.i` in the same way. Functions 3 to 6 serve a guest that is itself a hypervisor; a hypervisor that does not offer the H extension to its guests answers -2.

**Problem.** A guest has 4 vCPUs, which it knows as harts 0 to 3. It calls `send_ipi` with `a0` = 6 and `a1` = 1. Which vCPUs receive a software interrupt? What does the call return when the guest has only 3 vCPUs?

> [!SOLUTION] Show solution
>
> 1. With base 1 in `a1`, bit $i$ of the mask in `a0` names hart $1 + i$.
> 2. The mask is $6 = 110_2$, so bits 1 and 2 are set:
>
>    $$
>    \begin{aligned}
>    \text{bit } 1 &\rightarrow \text{hart } 1 + 1 = 2,\\
>    \text{bit } 2 &\rightarrow \text{hart } 1 + 2 = 3.
>    \end{aligned}
>    $$
>
> 3. With 4 vCPUs, vCPUs 2 and 3 get a virtual supervisor software interrupt, and the call returns 0, `SBI_SUCCESS`.
> 4. With 3 vCPUs the guest's harts are 0, 1 and 2, so hart 3 names no vCPU. The SBI specification makes the whole call fail with `SBI_ERR_INVALID_PARAM`, which is -3, when any hart named in the mask is not valid.

<Quiz id="q2" />

## A hypervisor that answers its guest's calls {#sbi-program}

A bare-metal program on QEMU's virt machine, started without firmware, plays all three parts in one image.

1. M-mode stands in for the firmware. It sets bits 2, 10 and 22 of `medeleg` (illegal instruction, `ecall` from VS-mode and virtual instruction, the last for the second program), allows the counters below M-mode in `mcounteren`, and drops to HS-mode.
2. HS-mode is the hypervisor. Its trap vector saves all the guest's registers into an array, calls a C function `hs_handle()` with a pointer to the array, loads the registers back and executes `sret`. The G stage is Bare, so guest physical addresses equal host addresses, and the hypervisor treats the machine's 128 MiB of RAM at 0x80000000 as guest RAM. It enters the guest with `hstatus.SPV` = 1 and `sstatus.SPP` = 1.
3. The guest is a small kernel in C. It asks for the SBI version, probes for DBCN and HSM, writes a 14-byte message through DBCN, tries a second write from guest address 0x1000, which is outside its RAM, and shuts down with SRST. To keep the program short, the guest prints each answer by writing to the UART itself, which it can reach because the Bare G stage leaves the whole machine visible.

The heart of the hypervisor is the dispatch on `a7` and `a6`. `x` points at the saved registers, so `x[17]` is the guest's `a7` and `x[10]` its `a0`:

```c id="sbi-handle"
void hs_handle(unsigned long *x)        /* x: the guest's saved registers */
{
    unsigned long eid = x[A7], fid = x[A6], value = 0;
    long error = SBI_SUCCESS;

    if (eid == SBI_BASE && fid == 0)
        value = 3UL << 24;              /* get_spec_version: 3.0 */
    else if (eid == SBI_BASE && fid == 3)
        value = x[A0] == SBI_BASE || x[A0] == SBI_DBCN || x[A0] == SBI_SRST;
    else if (eid == SBI_DBCN && fid == 0) {
        error = dbcn_write(x[A0], x[A1], x[A2]);
        value = error == SBI_SUCCESS ? x[A0] : 0;
    } else if (eid == SBI_SRST && fid == 0 && x[A0] == 0) {
        print("HS: the guest shut down, reason ");
        printdec(x[A1]);
        print("\n");
        pass();                         /* a real hypervisor stops only this VM */
    } else
        error = SBI_ERR_NOT_SUPPORTED;  /* reboots in this toy, and the rest */
    x[A0] = error;                      /* the guest sees a0 and a1 change */
    x[A1] = value;                      /* and nothing else */
    csr_write(sepc, csr_read(sepc) + 4);   /* past the ecall */
}
```

The full handler also answers the other Base functions, returns -3 for a reserved reset type, and prints one line for every exit. `dbcn_write()` refuses a buffer unless `base_addr_hi` is 0 and every byte from `base_addr_lo` to `base_addr_lo + num_bytes - 1` lies in guest RAM. It writes the test as `lo - start > size - n` after checking `n <= size`, so that a huge byte count cannot wrap around and slip past it. QEMU prints:

```text id="sbi-out"
HS: scause 10 eid 0x10 fid 0
VS: spec version error 0 value 0x300_0000
HS: scause 10 eid 0x10 fid 3
VS: probe DBCN error 0 value 0x1
HS: scause 10 eid 0x10 fid 3
VS: probe HSM error 0 value 0x0
HS: scause 10 eid 0x4442_434e fid 0
hello from VS
VS: console_write error 0 value 0xe
HS: scause 10 eid 0x4442_434e fid 0
VS: console_write error -3 value 0x0
HS: scause 10 eid 0x5352_5354 fid 0
HS: the guest shut down, reason 0
```

Each `HS:` line is an exit and each `VS:` line is the guest reporting the answer (the program puts an underscore between groups of four hexadecimal digits). Every call arrives with `scause` 10. The version is 3.0. The probe answers 1 for DBCN and 0 for HSM, which this hypervisor does not implement. The EID `0x4442_434e` spells DBCN in ASCII, and the first write returns `0xe`, the 14 bytes that HS-mode copied to the console as `hello from VS`. The second write is refused with -3, and SRST ends the run without returning to the guest.

<details><summary>Full program</summary>

The M-mode start, the entry into the guest and the exit vector, shared with the second program:

```asm id="boot-full"
# boot.S: the part both hypervisors share. M-mode plays the firmware and
# drops to HS; HS enters the guest; hs_vector saves the guest's registers
# on every exit, calls the hypervisor's C handler and enters the guest again.
        .equ SPV, 1 << 7                # hstatus.SPV
        .equ SPP, 1 << 8                # sstatus.SPP
        .section .text.init
        .globl _start
_start:                                 # M-mode, after reset
        li   t0, 0x3fffffffffffff
        csrw pmpaddr0, t0               # PMP entry 0 covers all memory
        li   t0, 0xf
        csrw pmpcfg0, t0                # and lets HS, VS and VU use it
        li   t0, (1 << 2) | (1 << 10) | (1 << 22)
        csrw medeleg, t0                # illegal instruction, ecall from VS,
                                        # virtual instruction: all to HS
        li   t0, 7
        csrw mcounteren, t0             # cycle, time, instret: allowed below M
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S, MPV = 0: mret enters HS
        la   t0, hs_start
        csrw mepc, t0
        mret

hs_start:                               # HS-mode: the hypervisor
        la   sp, _stack_top
        la   t0, hs_vector
        csrw stvec, t0
        la   t0, guest_regs
        csrw sscratch, t0               # where an exit saves the guest
        call hs_init                    # this hypervisor's own settings
        li   t0, SPV
        csrs hstatus, t0                # sret will set V = 1
        li   t0, SPP
        csrs sstatus, t0                # ... and privilege S: VS
        la   t0, guest_entry
        csrw sepc, t0
        sret

        .balign 4
hs_vector:                              # HS-mode: every exit lands here
        csrrw sp, sscratch, sp          # sp = guest_regs, sscratch = guest sp
        .irp n, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16
        sd   x\n, \n*8(sp)
        .endr
        .irp n, 17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        sd   x\n, \n*8(sp)
        .endr
        csrr t0, sscratch
        sd   t0, 2*8(sp)                # the guest's sp
        mv   a0, sp                     # hs_handle(x): x[10] is the guest's a0
        la   sp, _stack_top
        call hs_handle
        la   sp, guest_regs
        ld   t0, 2*8(sp)
        csrw sscratch, t0
        .irp n, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16
        ld   x\n, \n*8(sp)
        .endr
        .irp n, 17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ld   x\n, \n*8(sp)
        .endr
        csrrw sp, sscratch, sp          # sp = guest sp, sscratch = guest_regs
        sret                            # SPV is still 1: back into the guest

        .include "exit.S"

        .bss
        .balign 8
        .globl guest_regs
guest_regs: .zero 32 * 8                # x0..x31 of the guest
```

The hypervisor's SBI:

```c id="sbi-full"
/* sbi.c: a hypervisor that is its guest's SBI implementation. Every ecall
 * of the guest kernel is an exit with scause 10; hs_handle() answers it. */
#define csr_read(c) ({ unsigned long v_; asm volatile("csrr %0, " #c : "=r"(v_)); v_; })
#define csr_write(c, v) asm volatile("csrw " #c ", %0" : : "r"(v))
#define EID(a, b, c, d) ((unsigned long)(a) << 24 | (b) << 16 | (c) << 8 | (d))

enum { A0 = 10, A1 = 11, A2 = 12, A6 = 16, A7 = 17 };   /* x10 is a0 */
#define SBI_BASE 0x10UL
#define SBI_DBCN EID('D', 'B', 'C', 'N')
#define SBI_SRST EID('S', 'R', 'S', 'T')
#define SBI_SUCCESS            0
#define SBI_ERR_NOT_SUPPORTED (-2)
#define SBI_ERR_INVALID_PARAM (-3)
#define GUEST_RAM      0x80000000UL     /* the guest's RAM, as guest physical */
#define GUEST_RAM_SIZE 0x8000000UL      /* addresses: 128 MiB from 0x80000000 */
#define UART ((volatile unsigned char *)0x10000000UL)

void print(const char *s);
void printhex(unsigned long v);
void printdec(long v);
void pass(void) __attribute__((noreturn));

void hs_init(void)
{
    csr_write(hcounteren, 7);           /* the guest may read all three counters */
}

static long dbcn_write(unsigned long n, unsigned long lo, unsigned long hi)
{
    /* lo and hi form a guest physical address. With a Bare G stage it is
     * also the host address; a real hypervisor translates it first. */
    if (hi != 0 || lo < GUEST_RAM || n > GUEST_RAM_SIZE ||
        lo - GUEST_RAM > GUEST_RAM_SIZE - n)
        return SBI_ERR_INVALID_PARAM;   /* not all inside the guest's RAM */
    for (unsigned long i = 0; i < n; i++)
        *UART = ((const char *)lo)[i];
    return SBI_SUCCESS;
}

void hs_handle(unsigned long *x)        /* x: the guest's saved registers */
{
    unsigned long eid = x[A7], fid = x[A6], value = 0;
    long error = SBI_SUCCESS;

    print("HS: scause ");
    printdec(csr_read(scause));
    print(" eid ");
    printhex(eid);
    print(" fid ");
    printdec(fid);
    print("\n");
    if (eid == SBI_BASE && fid == 0)
        value = 3UL << 24;              /* get_spec_version: 3.0 */
    else if (eid == SBI_BASE && fid == 1)
        value = 0x7f;                   /* get_impl_id: not a registered ID */
    else if (eid == SBI_BASE && fid == 2)
        value = 1;                      /* get_impl_version */
    else if (eid == SBI_BASE && fid >= 4 && fid <= 6)
        value = 0;                      /* mvendorid, marchid, mimpid */
    else if (eid == SBI_BASE && fid == 3)
        value = x[A0] == SBI_BASE || x[A0] == SBI_DBCN || x[A0] == SBI_SRST;
    else if (eid == SBI_DBCN && fid == 0) {
        error = dbcn_write(x[A0], x[A1], x[A2]);
        value = error == SBI_SUCCESS ? x[A0] : 0;
    } else if (eid == SBI_SRST && fid == 0 && x[A0] > 2) {
        error = SBI_ERR_INVALID_PARAM;  /* a reserved reset type */
    } else if (eid == SBI_SRST && fid == 0 && x[A0] == 0) {
        print("HS: the guest shut down, reason ");
        printdec(x[A1]);
        print("\n");
        pass();                         /* a real hypervisor stops only this VM */
    } else
        error = SBI_ERR_NOT_SUPPORTED;  /* reboots in this toy, and the rest */
    x[A0] = error;                      /* the guest sees a0 and a1 change */
    x[A1] = value;                      /* and nothing else */
    csr_write(sepc, csr_read(sepc) + 4);   /* past the ecall */
}
```

The guest kernel:

```c id="guest-full"
/* guest.c: the guest kernel of the SBI program, in VS-mode. It calls its
 * firmware, which is really the hypervisor, and prints each answer. To keep
 * the toy short it prints straight to the UART: with a Bare G stage the
 * whole machine is visible to the guest. */
#define EID(a, b, c, d) ((long)(a) << 24 | (b) << 16 | (c) << 8 | (d))
#define SBI_BASE 0x10L
#define SBI_HSM  EID(0, 'H', 'S', 'M')
#define SBI_DBCN EID('D', 'B', 'C', 'N')
#define SBI_SRST EID('S', 'R', 'S', 'T')

void print(const char *s);
void printhex(unsigned long v);
void printdec(long v);

struct sbiret { long error; long value; };

static struct sbiret sbi_call(long eid, long fid, long arg0, long arg1, long arg2)
{
    register long a0 asm("a0") = arg0;
    register long a1 asm("a1") = arg1;
    register long a2 asm("a2") = arg2;
    register long a6 asm("a6") = fid;
    register long a7 asm("a7") = eid;
    asm volatile("ecall" : "+r"(a0), "+r"(a1) : "r"(a2), "r"(a6), "r"(a7) : "memory");
    return (struct sbiret){ a0, a1 };
}

static void show(const char *what, struct sbiret r)
{
    print("VS: ");
    print(what);
    print(" error ");
    printdec(r.error);
    print(" value ");
    printhex(r.value);
    print("\n");
}

static const char msg[] = "hello from VS\n";
char guest_stack[4096] __attribute__((aligned(16)));

void guest_main(void)
{
    show("spec version", sbi_call(SBI_BASE, 0, 0, 0, 0));
    show("probe DBCN", sbi_call(SBI_BASE, 3, SBI_DBCN, 0, 0));
    show("probe HSM", sbi_call(SBI_BASE, 3, SBI_HSM, 0, 0));
    show("console_write", sbi_call(SBI_DBCN, 0, sizeof msg - 1, (long)msg, 0));
    show("console_write", sbi_call(SBI_DBCN, 0, 4, 0x1000, 0));
    sbi_call(SBI_SRST, 0, 0, 0, 0);     /* shutdown: does not return */
}

asm(".section .text\n"
    ".globl guest_entry\n"
    "guest_entry:\n"                    /* VS-mode starts here, V = 1 */
    "    la   sp, guest_stack + 4096\n"
    "    call guest_main\n"
    "1:  j    1b\n");
```

The printing routines, used by both sides:

```c id="print-full"
/* print.c: output through the UART of QEMU's virt machine, used by the
 * hypervisor and, in these toys, by the guest as well. Hexadecimal numbers
 * get an underscore between groups of four digits. */
#define UART ((volatile unsigned char *)0x10000000UL)

void print(const char *s)
{
    while (*s)
        *UART = *s++;
}

void printhex(unsigned long v)
{
    char buf[24];
    int n = 0, digits = 0;

    do {
        if (digits > 0 && digits % 4 == 0)
            buf[n++] = '_';
        buf[n++] = "0123456789abcdef"[v & 15];
        v >>= 4;
        digits++;
    } while (v != 0);
    print("0x");
    while (n > 0)
        *UART = buf[--n];
}

void printdec(long v)
{
    char buf[24];
    int n = 0;
    unsigned long u = v < 0 ? -(unsigned long)v : (unsigned long)v;

    do {
        buf[n++] = '0' + u % 10;
        u /= 10;
    } while (u != 0);
    if (v < 0)
        *UART = '-';
    while (n > 0)
        *UART = buf[--n];
}
```

</details>

<Quiz id="q3" />

## Instructions a guest may not run {#virtual-instruction}

The guest kernel runs most supervisor instructions at full speed: its CSR accesses reach [the VS copies](/h-extension-modes-and-csrs#vs-csrs) of the supervisor registers, and its `sret` returns within the guest. Some instructions must still stop, for two different reasons. A few are forbidden to every supervisor, such as an access to `mstatus` or an `mret`. Others would be legal for a supervisor, but the hypervisor wants to see them: a `wfi` that would hold a physical hart idle, or a read of a counter whose value the hypervisor controls. The H extension gives the second kind its own exception, the **virtual-instruction exception**, cause 22.

The rule rests on one term. An instruction is **HS-qualified** if it would be valid in HS-mode, for some values of its register operands, assuming that the `mstatus` fields TSR and TVM are both 0. When V = 1, an HS-qualified instruction that is prevented from executing raises a virtual-instruction exception, whether because of the lower privilege of VS or VU or because a CSR such as `hcounteren` disables it. An instruction that is not HS-qualified raises an illegal-instruction exception, cause 2, exactly as it would in HS-mode. The specification lists the cases:

- in VS-mode or VU-mode, the hypervisor instructions (HLV, HLVX, HSV and the HFENCE instructions), and any access to a hypervisor CSR or a VS CSR that HS-mode could make;
- in VS-mode, `wfi` when `hstatus.VTW` = 1, `sret` when `hstatus.VTSR` = 1, and `sfence.vma`, `sinval.vma` or an access to `satp` when `hstatus.VTVM` = 1;
- in VS-mode or VU-mode, a read of a counter that `mcounteren` allows but `hcounteren` (or, in VU-mode, the guest's `scounteren`) does not;
- in VU-mode, `wfi` (when `mstatus.TW` = 0), `sret`, `sfence.vma`, and any access to a supervisor CSR that HS-mode could make.

An access to a machine CSR, an `mret`, or an unknown opcode is not HS-qualified, and raises cause 2 from VS-mode as from anywhere else. So does a counter read that `mcounteren` forbids, since HS-mode could not read that counter either.

![A decision chart. Start: an instruction cannot execute while V = 1. First question: would it be valid in HS-mode, taking mstatus.TSR and TVM as 0? No: illegal instruction, cause 2, routed by medeleg and hedeleg like any illegal instruction. Yes: second question, is it stopped because FS or VS is 0 in sstatus or vsstatus? Yes: illegal instruction, cause 2. No: virtual instruction, cause 22. Below that box: hedeleg bit 22 is read-only zero, so it never reaches VS-mode; with medeleg bit 22 set it goes to HS-mode, where the hypervisor emulates the instruction or reflects an illegal-instruction exception into the guest. At the bottom, examples. Cause 2: csrr of mstatus, mret, and a counter that mcounteren disables. Cause 22: wfi with VTW = 1, sret with VTSR = 1, csrr of hstatus, and a counter that hcounteren disables.](figures/vi-decision.svg)

*Figure 3. Virtual instruction or illegal instruction. Cause 22 means that HS-mode could have executed the instruction.*

The separate cause makes the routing simple. Machine-mode firmware usually examines illegal-instruction exceptions first, because it emulates some instructions itself, and passes the others on. Virtual-instruction exceptions are the hypervisor's business alone, so the firmware sets bit 22 of `medeleg` (OpenSBI does) and they go straight to HS-mode. The specification expects exactly this, and notes that virtual-instruction traps are therefore handled faster than illegal-instruction traps. Bit 22 of `hedeleg` is read-only zero, so no hypervisor can pass them to the guest by mistake.

On a virtual-instruction trap, `stval` is written as for an illegal-instruction trap. An implementation may put the bits of the trapping instruction there, right-justified with the unused upper bits cleared, or it may write 0. QEMU writes the instruction, as the second program in this chapter shows. `htinst`, which helped with [emulated loads and stores](/trap-and-emulate-mmio#htinst), holds either 0 or a custom value here, never a transformed standard instruction.

> [!DEEPER] Going deeper
> Three refinements complete the rule. First, when an instruction is stopped because the FS or VS field is 0 in either `sstatus` or `vsstatus`, the exception is always an illegal-instruction exception, never a virtual-instruction exception. The specification keeps this exception to the rule because early implementations behaved that way. Second, TSR and TVM in `mstatus` affect only HS-mode, which is why the definition of HS-qualified assumes them to be 0: firmware that traps the hypervisor's own `sret` does not thereby change what the guest's `sret` raises. Third, on RV32 the high halves of 64-bit CSRs, such as `cycleh` and `htimedeltah`, follow their low halves: a refused access to the high half raises a virtual-instruction exception exactly when the same access to the low half would have been HS-qualified. On RV64 those registers do not exist, and an access to one is always an illegal instruction.

<Quiz id="q4" />

## VTW, VTSR and VTVM {#vtw-vtsr-vtvm}

Three bits of `hstatus` decide which supervisor instructions of the guest kernel stop. They mirror three bits of `mstatus` that M-mode uses on an ordinary supervisor, and they sit at the same positions: **VTW** is bit 21 like TW, **VTSR** bit 22 like TSR and **VTVM** bit 20 like TVM. They differ from their models in two ways: they affect only VS-mode, and the exception they cause is the virtual-instruction exception.

**VTW** (timeout wait) is the most useful of the three. A guest kernel with nothing to do executes `wfi` in its idle loop. On real hardware that saves power; on a shared machine it would hold a physical hart that another vCPU could use. With VTW = 1, a `wfi` in VS-mode raises a virtual-instruction exception unless it completes within an implementation-specific bounded time, and an implementation may also make it trap every time, even when an interrupt is already pending but globally disabled. QEMU traps every time. The hypervisor then treats the vCPU as idle and runs something else until the guest has an interrupt to take, which [the next chapter](/virtual-interrupts-and-guest-timers#wfi) builds. The rule assumes `mstatus.TW` = 0. With TW = 1, a `wfi` below M-mode that does not complete quickly raises an illegal-instruction exception instead, which goes to the firmware first, so firmware on a machine that runs guests leaves TW at 0.

**VTSR** (trap `sret`) makes every `sret` the guest kernel executes trap. A hypervisor needs this when the effect of the guest's `sret` is not what the hardware would do on its own, chiefly when the guest is itself a hypervisor: the outer hypervisor then emulates the H extension for it, and the inner hypervisor's `sret` must consult an emulated `hstatus.SPV` that the hardware knows nothing about. TSR in `mstatus` exists for the same purpose one level up, so that machine mode can emulate the H extension on a hart without it.

**VTVM** (trap virtual memory) makes the guest's accesses to `satp` and its `sfence.vma` and `sinval.vma` trap. These are the hooks a hypervisor needs if it builds translations for the guest itself, in shadow page tables that combine the guest's mappings with its own, instead of relying on the two-stage hardware walk. With a G stage a hypervisor normally has no use for VTSR or VTVM, so the usual choice is VTW = 1 and the other two 0.

Emulating `wfi` means adding 4 to `sepc` and running other work until the vCPU has an interrupt pending. Emulating `sret` means doing to the guest's registers what its `sret` would have done: SIE takes SPIE, SPIE becomes 1 and SPP 0 in `vsstatus`, and the guest continues at `vsepc` in VS-mode or VU-mode according to the old SPP. `sepc` is not advanced, since an `sret` is a jump.

<Quiz id="q5" />

## Counters a guest may read: hcounteren {#hcounteren}

The counters `cycle`, `time` and `instret` (CSRs `0xC00`, `0xC01` and `0xC02`) and the performance counters `hpmcounter3` to `hpmcounter31` can be read by any mode that is allowed to. [The CSR chapter](/riscv-csrs-fence-i-and-the-extension-landscape#counters) introduced them, M-mode's [`mcounteren`](/riscv-timers-clint-and-sstc#enable-bits) decides which of them the modes below M may read, and [S-mode's `scounteren`](/riscv-supervisor-mode#scounteren) decides which of those U-mode may read. The H extension adds a third register of the same layout, **`hcounteren`**, through which the hypervisor decides what its guest may read. In all three registers bit 0 (CY) stands for `cycle`, bit 1 (TM) for `time`, bit 2 (IR) for `instret`, and bit $n$ (HPM$n$) for `hpmcounter`$n$, for $n$ from 3 to 31.

A read with V = 1 passes up to three switches in turn:

1. If the counter's bit in `mcounteren` is 0, the read raises an illegal-instruction exception. HS-mode could not read the counter either, so the read is not HS-qualified.
2. Otherwise, if its bit in `hcounteren` is 0, the read raises a virtual-instruction exception.
3. Otherwise, in VU-mode only, if its bit in the guest's `scounteren` is 0, the read also raises a virtual-instruction exception.

Only a read that passes every switch returns the counter. For `time` the value it returns in VS-mode or VU-mode is the real `time` plus `htimedelta`, the guest's clock offset.

![A decision chart for a read of cycle, time, instret or an hpmcounter while V = 1. First switch: is the counter's bit 0 in mcounteren? Yes: illegal instruction, cause 2. No: second switch, is its bit 0 in hcounteren? Yes: virtual instruction, cause 22. No: third switch, only in VU-mode, is its bit 0 in the guest's scounteren? Yes: virtual instruction, cause 22. No: the read returns the counter, and time returns time plus htimedelta. A note says that scounteren has no VS copy, so the hypervisor saves and restores it for each guest.](figures/counter-gates.svg)

*Figure 4. The switches a counter read passes with V = 1. The first refusal decides the exception.*

The third step looks surprising. The guest kernel cleared the bit to refuse the counter to its own process, yet the trap goes to the hypervisor as a virtual-instruction exception, because HS-mode could read the counter and the read is therefore HS-qualified. The hypervisor sees that the guest's `scounteren` refused the read and reflects an illegal-instruction exception into the guest kernel, as the guest kernel expects. `scounteren` has no VS copy, so the hypervisor saves and restores it with the rest of the vCPU.

A hypervisor clears a bit when it wants to give the guest a value of its own. Cycles and retired instructions include work done for other vCPUs and for the hypervisor, and a system that records a guest's run and replays it later must give the guest the same counter values both times. `time` normally stays readable, since kernels read it constantly and `htimedelta` already shifts it.

Take friendly values. M-mode allows all three counters, `mcounteren` = 7. The hypervisor allows `time` and `instret` but not `cycle`, so `hcounteren` = 2 + 4 = 6. The guest kernel lets its processes read only `time`, so `scounteren` = 2. The guest kernel reads `time` and `instret` directly, while its read of `cycle` exits with cause 22. A guest process reads `time` directly, while both `cycle` (refused by `hcounteren`) and `instret` (refused by `scounteren`) raise cause 22 and reach the hypervisor.

<Quiz id="q6" />

## Emulating the trapped instruction {#csr-emulation}

When a virtual-instruction exception reaches it, the hypervisor works in three steps.

1. **Fetch.** If `stval` is not 0, it holds the instruction. Otherwise the hypervisor reads the instruction from guest memory at `sepc`, a guest virtual address, with HLVX as in [the chapter on guest-page faults](/guest-page-faults-and-hlv#hlv).
2. **Decide.** It decodes the instruction and either emulates it or reflects an illegal-instruction exception into the guest.
3. **Return.** After emulating an instruction other than `sret`, it adds the instruction's length to `sepc`: 4 when the low two bits of the instruction are 11, otherwise 2. Every instruction this chapter's hypervisor emulates (the CSR instructions, `wfi` and the fences) is 4 bytes long, because the C extension has no compressed forms of them, so the programs simply add 4. A 2-byte instruction can still raise the exception: the Zcmt table jumps `cm.jt` and `cm.jalt` do when `hstateen0` disables them.

A CSR instruction is easy to decode. Its opcode is SYSTEM, 1110011 in bits 6:0 (`0x73`). The CSR number is in bits 31:20, the destination register in bits 11:7, the source register or a 5-bit immediate in bits 19:15, and the operation in `funct3`, bits 14:12: 1, 2 and 3 for CSRRW, CSRRS and CSRRC, and 5, 6 and 7 for their immediate forms. The other SYSTEM instructions, among them `ecall`, `wfi` and `sret`, have `funct3` = 0, and the hypervisor loads and stores have 4.

Take the guest's `csrr a0, cycle`, which the assembler writes as `csrrs a0, cycle, zero`. The CSR number `0xc00`, which is 3072, goes in bits 31:20, `rs1` is 0, `funct3` is 2, `rd` is register 10 (`a0`), and the opcode is `0x73`:

$$
\begin{aligned}
3072 \cdot 2^{20} &= 3221225472\\
2 \cdot 2^{12} &= 8192\\
10 \cdot 2^{7} &= 1280\\
\text{opcode} &= 115
\end{aligned}
$$

The sum is 3221235059, which is `0xc000_2573`, the value QEMU leaves in `stval` for this read.

The emulation must respect [the rules about reads and writes](/riscv-csrs-fence-i-and-the-extension-landscape#read-write-rules): CSRRW with `rd` = 0 does not read the CSR, and CSRRS or CSRRC with `rs1` = 0 (or an immediate of 0) does not write it. A `csrr` of `cycle` is therefore a pure read and may be emulated, while any form that would write `cycle` is refused. The second program's emulation keeps a cycle count of its own for the guest and handles `satp`, which VTVM makes trap, by reading and writing `vsatp`:

```c id="emulate-csr"
static int emulate_csr(unsigned long *x, unsigned long insn)
{
    unsigned long funct3 = insn >> 12 & 7, rd = insn >> 7 & 31;
    unsigned long rs1 = insn >> 15 & 31, csr = insn >> 20;
    unsigned long src = funct3 & 4 ? rs1 : x[rs1];  /* uimm or register */
    int writes = (funct3 & 3) == 1 || rs1 != 0;     /* csrrw(i), or nonzero */
    unsigned long old, new;

    if ((insn & 0x7f) != 0x73 || (funct3 & 3) == 0)
        return 0;                       /* not a CSR instruction */
    if (csr == CSR_CYCLE && !writes)
        old = guest_cycle += 1000;      /* this toy's own count */
    else if (csr == CSR_SATP)
        old = csr_read(vsatp);          /* the guest's satp is vsatp */
    else
        return 0;                       /* nothing to emulate */
    new = (funct3 & 3) == 1 ? src : (funct3 & 3) == 2 ? old | src : old & ~src;
    if (csr == CSR_SATP && writes)
        csr_write(vsatp, new);
    if (rd != 0)
        x[rd] = old;
    return 1;
}
```

The value reaches the guest through the saved registers, which the exit vector loads on the way back. A real hypervisor would derive the guest's cycle count from the host's, for example by subtracting the cycles the vCPU spent descheduled; this toy adds 1000 at each read so that its output never changes.

**Reflecting.** An instruction the hypervisor does not emulate, such as the guest reading `hstatus`, should fail inside the guest the way it would on a machine without the H extension, so the hypervisor converts the trap into an illegal-instruction exception for the guest. It does in software what the hardware does for [a trap that `hedeleg` delegates](/h-extension-modes-and-csrs#trap-routing): it writes `vsepc`, `vscause` = 2 and `vstval`, updates `vsstatus` (SPP records whether the guest was in VS-mode or VU-mode, SPIE takes the old SIE, SIE becomes 0), and sends the guest to its handler at `vstvec` in VS-mode:

```c id="reflect"
static void reflect(unsigned long cause, unsigned long tval)
{
    unsigned long s = csr_read(vsstatus);
    unsigned long from_vs = csr_read(sstatus) & SPP, sie = s >> 1 & 1;

    s &= ~(SIE | SPIE | SPP);
    s |= sie << 5 | from_vs;            /* SPIE = SIE, SIE = 0, SPP = mode */
    csr_write(vsstatus, s);
    csr_write(vsepc, csr_read(sepc));
    csr_write(vscause, cause);
    csr_write(vstval, tval);
    csr_write(sepc, csr_read(vstvec) & ~3UL);   /* the guest's handler */
    csr_set(sstatus, SPP);              /* which runs in VS */
}
```

The guest's handler cannot tell this exception from one the hardware delivered. Masking the low two bits of `vstvec` is correct in both of its modes, because exceptions always go to the base address.

The second program puts the pieces together, with the same M-mode start and exit vector. Its hypervisor sets `hcounteren` to 6, hiding `cycle`, and sets VTW, VTSR and VTVM. Its guest, in assembly so that the instruction words are fixed, reads `time`, `cycle` and `satp`, executes `wfi`, reads `hstatus` and `mstatus`, and shuts down. Each `HS:` line shows `scause`, `stval` and the hypervisor's action:

```text id="virt-out"
VS: read time, no exit
HS: 22 0xc000_2573 csr 0xc00 rd 10
VS: cycle 1000
HS: 22 0x1800_2573 csr 0x180 rd 10
VS: satp 0x0
HS: 22 0x1050_0073 wfi
HS: 22 0x6000_2573 reflect
VS: trap, scause 2 stval 0x6000_2573
HS: 22 0x1020_0073 sret
HS: 2 0x3000_2573 reflect
VS: trap, scause 2 stval 0x3000_2573
HS: 22 0x1020_0073 sret
HS: 10 ecall: shut down
```

Read it against the rules:

- `time` is allowed by `hcounteren`, so the guest reads it with no exit at all.
- The `cycle` read exits with cause 22, `stval` = `0xc000_2573`, the word derived above. The hypervisor decodes CSR `0xc00` and `rd` = 10, writes 1000 into the guest's saved `a0`, and the guest prints it.
- The `satp` read exits because of VTVM and returns the guest's `vsatp`, 0. The `wfi` exits because of VTW.
- The `hstatus` read is HS-qualified, so it raises cause 22; the hypervisor reflects it, and the guest's own handler reports cause 2 with the same instruction word.
- The handler returns with `sret`, which VTSR makes exit, and the hypervisor performs the return for it.
- The `mstatus` read is not HS-qualified, so it raises cause 2 directly. It reaches HS-mode because M-mode delegated cause 2 and `hedeleg` keeps it, and it is reflected the same way.

<details><summary>Full program</summary>

The hypervisor (the M-mode start, the exit vector and the printing routines are those of the first program):

```c id="virt-full"
/* virt.c: a hypervisor that watches some of its guest's instructions. It
 * hides cycle from the guest (hcounteren), sets VTW, VTSR and VTVM, and
 * handles each virtual-instruction exit: emulate it, or give the guest the
 * illegal-instruction exception it would get on a machine without H. */
#define csr_read(c) ({ unsigned long v_; asm volatile("csrr %0, " #c : "=r"(v_)); v_; })
#define csr_write(c, v) asm volatile("csrw " #c ", %0" : : "r"(v))
#define csr_set(c, v) asm volatile("csrs " #c ", %0" : : "r"(v))
#define csr_clear(c, v) asm volatile("csrc " #c ", %0" : : "r"(v))

#define VTVM (1UL << 20)                /* hstatus */
#define VTW  (1UL << 21)
#define VTSR (1UL << 22)
#define SIE  (1UL << 1)                 /* sstatus and vsstatus */
#define SPIE (1UL << 5)
#define SPP  (1UL << 8)
#define CY 1UL                          /* hcounteren bits */
#define TM 2UL
#define IR 4UL
#define WFI  (0x105UL << 20 | 0x73)    /* instruction words */
#define SRET (0x102UL << 20 | 0x73)
#define CSR_SATP  0x180
#define CSR_CYCLE 0xc00
#define ILLEGAL_INSTRUCTION 2
#define VIRTUAL_INSTRUCTION 22

void print(const char *s);
void printhex(unsigned long v);
void printdec(long v);
void pass(void) __attribute__((noreturn));

static unsigned long guest_cycle;       /* the cycle count this guest sees */

void hs_init(void)
{
    csr_write(hcounteren, TM | IR);     /* cycle is hidden from the guest */
    csr_set(hstatus, VTW | VTSR | VTVM);
}

static int emulate_csr(unsigned long *x, unsigned long insn)
{
    unsigned long funct3 = insn >> 12 & 7, rd = insn >> 7 & 31;
    unsigned long rs1 = insn >> 15 & 31, csr = insn >> 20;
    unsigned long src = funct3 & 4 ? rs1 : x[rs1];  /* uimm or register */
    int writes = (funct3 & 3) == 1 || rs1 != 0;     /* csrrw(i), or nonzero */
    unsigned long old, new;

    if ((insn & 0x7f) != 0x73 || (funct3 & 3) == 0)
        return 0;                       /* not a CSR instruction */
    if (csr == CSR_CYCLE && !writes)
        old = guest_cycle += 1000;      /* this toy's own count */
    else if (csr == CSR_SATP)
        old = csr_read(vsatp);          /* the guest's satp is vsatp */
    else
        return 0;                       /* nothing to emulate */
    new = (funct3 & 3) == 1 ? src : (funct3 & 3) == 2 ? old | src : old & ~src;
    if (csr == CSR_SATP && writes)
        csr_write(vsatp, new);
    if (rd != 0)
        x[rd] = old;
    print(" csr ");
    printhex(csr);
    print(" rd ");
    printdec(rd);
    return 1;
}

static void emulate_sret(void)          /* what the guest's sret would do */
{
    unsigned long s = csr_read(vsstatus);
    unsigned long spp = s & SPP, spie = s >> 5 & 1;

    s &= ~(SIE | SPP);
    s |= spie << 1 | SPIE;              /* SIE = SPIE, SPIE = 1, SPP = 0 */
    csr_write(vsstatus, s);
    csr_write(sepc, csr_read(vsepc));   /* continue where the guest returns */
    if (spp)
        csr_set(sstatus, SPP);          /* to VS */
    else
        csr_clear(sstatus, SPP);        /* to VU */
}

static void reflect(unsigned long cause, unsigned long tval)
{
    unsigned long s = csr_read(vsstatus);
    unsigned long from_vs = csr_read(sstatus) & SPP, sie = s >> 1 & 1;

    s &= ~(SIE | SPIE | SPP);
    s |= sie << 5 | from_vs;            /* SPIE = SIE, SIE = 0, SPP = mode */
    csr_write(vsstatus, s);
    csr_write(vsepc, csr_read(sepc));
    csr_write(vscause, cause);
    csr_write(vstval, tval);
    csr_write(sepc, csr_read(vstvec) & ~3UL);   /* the guest's handler */
    csr_set(sstatus, SPP);              /* which runs in VS */
}

void hs_handle(unsigned long *x)        /* x: the guest's saved registers */
{
    unsigned long cause = csr_read(scause), insn = csr_read(stval);

    print("HS: ");
    printdec(cause);
    if (cause == 10) {                  /* the guest's SBI call: SRST */
        print(" ecall: shut down\n");
        pass();
    }
    print(" ");
    printhex(insn);
    if (cause == VIRTUAL_INSTRUCTION && insn == WFI) {
        print(" wfi\n");                /* the guest is idle: run another */
        csr_write(sepc, csr_read(sepc) + 4);
    } else if (cause == VIRTUAL_INSTRUCTION && insn == SRET) {
        print(" sret\n");
        emulate_sret();
    } else if (cause == VIRTUAL_INSTRUCTION && emulate_csr(x, insn)) {
        print("\n");
        csr_write(sepc, csr_read(sepc) + 4);
    } else {
        print(" reflect\n");
        reflect(ILLEGAL_INSTRUCTION, insn);
    }
}
```

The guest kernel:

```asm id="virt-guest-full"
# virt-guest.S: the guest kernel of the second program, in VS-mode. Each
# step runs one instruction that the hypervisor may stop, then prints.
#define EID(a, b, c, d) (((a) << 24) | ((b) << 16) | ((c) << 8) | (d))
        .section .text
        .globl guest_entry
guest_entry:                            # VS-mode, V = 1
        la   sp, guest_stack + 4096
        la   t0, vs_trap
        csrw stvec, t0                  # really vstvec
        csrr s1, time                   # hcounteren.TM = 1: no exit
        la   a0, t_time
        call print
        csrr a0, cycle                  # hcounteren.CY = 0: an exit
        mv   s1, a0
        la   a0, t_cycle
        call print
        mv   a0, s1
        call printdec
        la   a0, t_nl
        call print
        csrr a0, satp                   # hstatus.VTVM = 1: an exit
        mv   s1, a0
        la   a0, t_satp
        call print
        mv   a0, s1
        call printhex
        la   a0, t_nl
        call print
        wfi                             # hstatus.VTW = 1: an exit
        csrr a0, hstatus                # a hypervisor CSR: an exit
        csrr a0, mstatus                # a machine CSR: an exit
        li   a7, EID('S', 'R', 'S', 'T')
        li   a6, 0
        li   a0, 0                      # system_reset(shutdown, no reason)
        li   a1, 0
        ecall

        .balign 4
vs_trap:                                # VS-mode: the guest's trap handler
        la   a0, t_trap
        call print
        csrr a0, scause                 # really vscause
        call printdec
        la   a0, t_stval
        call print
        csrr a0, stval                  # really vstval
        call printhex
        la   a0, t_nl
        call print
        csrr t0, sepc                   # really vsepc
        addi t0, t0, 4                  # skip the instruction
        csrw sepc, t0
        sret                            # hstatus.VTSR = 1: an exit

        .section .rodata
t_time:  .asciz "VS: read time, no exit\n"
t_cycle: .asciz "VS: cycle "
t_satp:  .asciz "VS: satp "
t_trap:  .asciz "VS: trap, scause "
t_stval: .asciz " stval "
t_nl:    .asciz "\n"

        .bss
        .balign 16
guest_stack: .zero 4096
```

</details>

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: a guest process in VU-mode {#exercise}

Keep the second program's settings: `mcounteren` = 7, `hcounteren` = 6, VTW, VTSR and VTVM set, `medeleg` delegating causes 2, 10 and 22, and `hedeleg` = 0. Suppose the guest kernel sets its `scounteren` to 2 and runs a process in VU-mode. For each instruction of the process, give the cause it raises (or say that it runs) and what the hypervisor should do: `rdtime`, `rdinstret`, `rdcycle`, `wfi`, `sret`, `csrr` of `sstatus`, and `csrr` of `mstatus`.

> [!SOLUTION] Show solution
>
> 1. `rdtime`: TM is 1 in all three registers, so the read runs, with no exit and no trap.
> 2. `rdinstret`: IR is 1 in `mcounteren` and `hcounteren` but 0 in the guest's `scounteren`. HS-mode could read `instret`, so the read raises cause 22. The guest kernel refused it, so the hypervisor reflects an illegal-instruction exception, cause 2, into the guest kernel.
> 3. `rdcycle`: CY is 0 in `hcounteren`, so cause 22. The hypervisor may emulate it, but only after checking the guest's `scounteren`, whose CY bit is 0; it reflects cause 2, as for `instret`.
> 4. `wfi`: in VU-mode with `mstatus.TW` = 0 it raises cause 22, whatever VTW says. On real hardware a `wfi` in U-mode raises an illegal-instruction exception when S-mode exists (unless it completes at once), so the hypervisor reflects cause 2.
> 5. `sret` and the `csrr` of `sstatus`: a supervisor instruction and a supervisor CSR, both legal in HS-mode, so each raises cause 22 from VU-mode. The hypervisor reflects cause 2 for each.
> 6. `csrr` of `mstatus`: not HS-qualified, so it raises cause 2 directly. `hedeleg` bit 2 is 0, so it goes to HS-mode, and the hypervisor reflects it.
> 7. Every refusal except the last arrives as a virtual-instruction exception, which no hypervisor can delegate. For the last, setting bit 2 of `hedeleg` would send illegal instructions from the guest straight to the guest kernel and save one exit each.

The guest in this chapter never takes an interrupt: its timer requests and software interrupts were described but not delivered. [The next chapter](/virtual-interrupts-and-guest-timers) shows how a hypervisor raises interrupts inside a guest through `hvip`, gives each guest a clock of its own, and puts a vCPU to sleep when its `wfi` exits.
