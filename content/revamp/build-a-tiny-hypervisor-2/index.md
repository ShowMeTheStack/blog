---
title: "Lab: Build a Tiny Hypervisor II: MMIO Emulation, Timer Injection and Lazy Guest Memory"
slug: "build-a-tiny-hypervisor-2"
date: "2026-12-22"
updated: "2026-12-22"
description: "The second half of the hypervisor lab: emulate a UART the guest cannot reach, give the guest a timer through hvip, back its RAM one page at a time on first touch, and let it turn on its own page table while the hypervisor counts every exit."
tags: [risc-v, hypervisor, h-extension, virtualization, bare-metal, qemu, mmio, timer, lab]
series: "riscv"
series_order: 39
teaches: [lab-hyp-mmio-uart, lab-hyp-timer-injection, lab-hyp-lazy-memory, lab-hyp-guest-paging, lab-hyp-exit-statistics]
mentions: [htinst-transformed-instructions, mmio-decode, hvip-injection, vstimecmp-htimedelta, lazy-guest-memory, vcpu-world-switch]
prerequisites: [build-a-tiny-hypervisor-1]
merged_from: []
---

[The first part of the lab](/build-a-tiny-hypervisor-1) ended with a hypervisor that runs one guest in VS-mode, answers two SBI calls and stops the guest on anything else. A real guest kernel needs more: a device it can program, a clock that interrupts it, and memory that costs the host nothing until it is used. This part adds those to the same program in four steps:

1. The guest prints through a UART that the G stage leaves unmapped, and the hypervisor emulates the device.
2. The guest asks for timer interrupts through SBI, and the hypervisor injects them with `hvip`.
3. Guest RAM starts empty, and the hypervisor backs each 4 KiB page the first time the guest touches it.
4. The guest turns on its own Sv39 page table, so both stages of translation are active, and the hypervisor prints a histogram of every exit.

**Prerequisites:** the first part of the lab, and the ideas behind each step: [trap-and-emulate MMIO](/trap-and-emulate-mmio), [virtual interrupts and guest timers](/virtual-interrupts-and-guest-timers) and [guest-page faults](/guest-page-faults-and-hlv).

## The machine, second version {#machine}

The world switch and the run loop stay as they were. What changes is where guest memory comes from. In the first part the G stage mapped 2 MiB of guest RAM onto the guest image in one megapage before the guest started. Now the guest is told it has 4 MiB at GPA 0x80000000, and none of it is mapped when it starts. The image linked at HPA 0x80200000 becomes a file the hypervisor reads from: when the guest first touches a page, the hypervisor takes a free host page from a pool at HPA 0x80800000, copies the matching 4 KiB of the image into it, or zeros if the page lies past the image, and maps it. Figure 1 shows both views.

![Two columns of memory with addresses growing upwards. Host physical memory: the hypervisor at 0x80000000, the G-stage tables at 0x80100000, the guest image from 0x80200000 (code at 0x80200000, data at 0x80300000, the guest's page table at 0x80400000), and the pool of free pages from 0x80800000; the real UART at 0x10000000 below them. Guest physical memory: 4 MiB of RAM from GPA 0x80000000 with code at 0x80000000, data at 0x80100000, the page table at 0x80200000 and the tick counter at 0x80300000, each backed by a pool page on first touch; the UART at GPA 0x10000000 is never mapped, so every access to it is emulated.](figures/memory-map.svg)

*Figure 1. Host and guest memory in the second part. Guest pages come from the pool, filled from the image or with zeros, only when touched.*

The guest image keeps the rule of the first part: it names memory only with `lla`, so its code runs at GPA 0x80000000 although it is linked 2 MiB higher. Its sections sit at the same distances in the link as in guest memory: code, then data 1 MiB higher, then the guest's own page table at GPA 0x80200000, and a tick counter at GPA 0x80300000 that lies outside the image and starts as zeros.

M-mode needs three more settings before it drops to HS-mode, all for the timer of Step 2. `mideleg` bit 5 sends the supervisor timer interrupt to HS-mode. `mcounteren.TM`, bit 1, lets the lower modes read the `time` CSR. `menvcfg.STCE`, bit 63, turns on [the Sstc comparators](/riscv-timers-clint-and-sstc#sstc) `stimecmp` and `vstimecmp`. The start code reads `mideleg` back and prints 0x1464 for it. Bit 5 is the one it wrote, worth 0x20, and the other four bits, 2, 6, 10 and 12, worth 0x4 + 0x40 + 0x400 + 0x1000 = 0x1444, read as ones without being written. With the H extension, bits 2, 6 and 10, the three VS-level interrupts, are read-only ones, because they always pass from M-mode to HS-mode. Bit 12, the supervisor guest external interrupt, is fixed at one in the same way when the hart has guest external interrupts, and QEMU's hart reports it.

The program is the same four kinds of file as before: `hyp2-entry.S`, `hyp2.c`, `guest2.S` and the link script `hyp2.ld`. Build and run the finished lab with:

```sh id="build"
riscv64-unknown-elf-gcc -march=rv64gc_h -mabi=lp64d -mcmodel=medany \
    -nostdlib -ffreestanding -T hyp2.ld \
    -o hyp2.elf hyp2-entry.S hyp2.c guest2.S
qemu-system-riscv64 -machine virt -cpu rv64,h=true,sstc=true -bios none -m 128M \
    -nographic -nic none -kernel hyp2.elf
```

`sstc=true` names the Sstc extension, which QEMU already enables by default, so that the command states everything the lab relies on. As before, `-nic none` leaves the machine without a network card, and Ctrl-A then X stops QEMU if a mistake leaves it running.

<details><summary>Full program: hyp2.ld</summary>

```ld id="linker"
/* hyp2.ld: where the second lab's pieces live in host physical memory */
OUTPUT_ARCH("riscv")
ENTRY(_start)
SECTIONS
{
  . = 0x80000000;                          /* the reset ROM jumps here, M-mode */
  .text : { *(.text.init) *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) *(.srodata .srodata.*) }
  .data : { *(.data .data.*) *(.sdata .sdata.*) }
  .bss : { *(.bss .bss.*) *(.sbss .sbss.*) *(COMMON) }
  . = ALIGN(16) + 0x4000;
  stack_top = .;                           /* 16 KiB of stack for M-mode and HS-mode */
  . = 0x80100000;
  .gstage : { *(.gstage) }                 /* G-stage tables: root, level 1, two level 0 */
  . = 0x80200000;
  .guest : { *(.guest) }                   /* the guest image: code, GPA 0x80000000 */
  . = 0x80300000;
  .guest.data : { *(.guest.data) }         /* its data, GPA 0x80100000 */
  . = 0x80400000;
  .guest.pt : { *(.guest.pt) }             /* its page table, GPA 0x80200000 */
  guest_image_end = .;
  . = 0x80500000;
  .guest.bss (NOLOAD) : { *(.guest.bss) }  /* GPA 0x80300000, not in the image */
  . = 0x80800000;
  pool = .;                                /* host pages handed out on first touch */
}
```

</details>

When all four steps are done, the run prints:

```text id="hyp2-out" output-of="hyp2"
M:  medeleg 0xf0b504, mideleg 0x1464, mret to HS-mode
HS: running, hstatus 0x200000000
HS: G stage for 4 MiB at GPA 0x80000000, no page backed yet
HS: entering the guest at GPA 0x80000000
HS: page 1 backs GPA 0x80000000 (cause 20, htinst 0x0)
HS: page 2 backs GPA 0x80100000 (cause 21, htinst 0x4283)
HS: UART access at GVA 0x10000000 + 5, GPA 0x10000000 + 5: htinst 0x4303, fetched 0x54c303
guest: hello through the UART
HS: page 3 backs GPA 0x80300000 (cause 23, htinst 0x3023)
guest: tick 1
guest: tick 2
guest: tick 3
HS: guest vsatp mode 8, root at GPA 0x80200000
HS: page 4 backs GPA 0x80200000 (cause 20, htinst 0x3000)
HS: UART access at GVA 0x50000000 + 5, GPA 0x10000000 + 5: htinst 0x4303, fetched 0x54c303
guest: paging on
HS: SRST type 0, reason 0: guest stopped
HS: 190 exits: cause 10: 5, cause 20: 2, cause 21: 90, cause 23: 90, interrupt 5: 3
HS: 178 UART accesses, 4 pages backed (16 KiB of 4 MiB)
```

Every line that starts with `guest:` reached the screen through the emulated UART, one exit per register access. The `HS:` lines come from the hypervisor, and each step below explains the ones it adds.

To build the lab a step at a time, start from the files of the first part and add each step's pieces. Until Step 3 replaces it, keep an eager G stage: two megapage leaves in the level-1 table that map GPA 0x80000000 and 0x80200000 to HPA 0x80200000 and 0x80400000, so all 4 MiB of guest RAM sit directly on the image. The page lines are then missing from the output, and once Step 4 adds the histogram it counts four exits fewer: 186 in all, none of cause 20, 89 each of causes 21 and 23, and no pages backed.

<details><summary>Full program: hyp2-entry.S</summary>

```asm id="entry-full"
# hyp2-entry.S: the M-mode start and the world switch of the second lab.
        .equ DELEG, (1 << 2) | (1 << 8) | (1 << 10) | (1 << 12) | (1 << 13) | (1 << 15) | (0xf << 20)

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
        li   t0, 1 << 5
        csrw mideleg, t0                 # new: the supervisor timer goes to HS-mode
        li   t0, 1 << 1
        csrw mcounteren, t0              # new: TM, lower modes may read time
        li   t0, 1
        slli t0, t0, 63
        csrs menvcfg, t0                 # new: STCE, the Sstc comparators are on
        csrr a0, medeleg
        csrr a1, mideleg
        call m_report                    # print the bits that stuck
        li   t0, (3 << 11) | (1 << 39)
        csrc mstatus, t0                 # MPP = 0 and MPV = 0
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

</details>

## One exit handler for four kinds of exit {#dispatch}

The first part's `handle_exit` knew one useful exit, the SBI call. This one routes four kinds, and the routing is the skeleton the steps fill in:

```c id="dispatch"
static int handle_exit(struct vcpu *v)          /* 0: resume the guest, 1: stop it */
{
    uint64_t cause = csr_read(scause), t = csr_read(htinst);
    if (cause == IRQ_S_TIMER) {                 /* step 2: the guest's deadline */
        v->irqs[5]++;
        csr_write(stimecmp, -1);                /* the host comparator: off */
        csr_set(hvip, HIP_VSTIP);               /* the guest: a timer interrupt */
        return 0;
    }
    if (cause < 24)
        v->exits[cause]++;
    if (cause == 10)                            /* ecall from VS-mode: SBI */
        return sbi_call(v);
    if (cause == 20 || cause == 21 || cause == 23) {    /* guest-page faults */
        int pseudo = t != 0 && (t & 3) == 0;    /* a read of the guest's page table */
        uint64_t gpa = csr_read(htval) << 2 | (pseudo ? 0 : csr_read(stval) & 3);
        if (gpa - GUEST_GPA < GUEST_SIZE)       /* step 3: RAM, first touch */
            return back_page(v, cause, gpa, t);
        if (gpa - UART_GPA < UART_SIZE && cause != 20 && uart_access(v, cause, gpa, t) == 0)
            return 0;                           /* step 1: the UART */
    }
    print("HS: exit cause %d at pc %x, stval %x, htval %x: guest stopped\n",
          cause, v->sepc, csr_read(stval), csr_read(htval));
    return 1;
}
```

Every guest-page fault, cause 20, 21 or 23, starts the same way: [find the guest physical address that failed](/guest-page-faults-and-hlv#trap-values). `htval` holds it shifted right by 2, so the handler shifts it back and takes the two low bits from the guest virtual address in `stval`, which has the same page offset. The one exception is a fault during the guest's own page-table walk, where the low bits are zeros; Step 4 meets that case. The GPA then decides what the fault means. Inside the guest's 4 MiB of RAM it is a page nobody has backed yet. In the UART's 256 bytes it is a device access to emulate. Anything else stops the guest, as in the first part.

The counters it updates are new fields at the end of `struct vcpu`: `irqs[]` for interrupts by code, and `pages` and `mmio` for the work of Step 3 and Step 1. Fields added after the saved registers leave every offset the world switch uses unchanged, so the world switch in `hyp2-entry.S` is the first part's, unchanged. The test `gpa - GUEST_GPA < GUEST_SIZE` is one unsigned comparison for a range: a GPA below GUEST_GPA wraps around to a huge number and fails it. The timer interrupt comes first because its `scause` has bit 63 set, so it would never match an exception code.

## Step 1: a UART the guest cannot reach {#mmio-uart}

**Objective:** the guest prints through a 16550 UART at GPA 0x10000000, the address where QEMU's virt machine has its real one, and the hypervisor emulates every access.

The hypervisor keeps the real UART for itself, so the guest must never touch it directly. The G stage therefore maps nothing at GPA 0x10000000, which turns every load or store the guest makes there into a guest-page fault; HS-mode then does in software what the device would have done. This is [trap-and-emulate](/trap-and-emulate-mmio#unmapped) in its plainest form.

The guest's output routine is the one a kernel uses for a polled 16550: read the line status register (LSR, offset 5) until bit 5, THRE, says the transmit register has room, then store the byte in the transmit holding register (THR, offset 0).

```asm id="putc"
        .macro putc r                    # send the byte in \r: two exits
9:      lbu  t1, 5(s1)                   # LSR, the line status: room to send?
        andi t1, t1, 0x20
        beqz t1, 9b
        sb   \r, 0(s1)                   # THR: send the byte
        .endm

puts:                                    # print the string at a0
        lbu  t0, 0(a0)
        beqz t0, 1f
        putc t0
        addi a0, a0, 1
        j    puts
1:      ret
```

The emulated LSR always reports room, so the loop polls once per byte, and each character costs exactly two exits: the `lbu` from LSR and the `sb` to THR, [as the MMIO chapter counted](/trap-and-emulate-mmio#two-exits).

To emulate an access, the hypervisor needs three facts the fault does not give directly: whether it was a load or a store, how wide it was, and which register it used. Those are in the instruction, and the H extension offers it in [`htinst`](/trap-and-emulate-mmio#htinst). On a guest-page fault from an ordinary load or store, the hart may write a transformed copy of the instruction there. Opcode, `funct3`, `rd` (for a load) and `rs2` (for a store) are kept; the `rs1` field is replaced by an address offset, which is nonzero only for a misaligned access; and the immediate is zeroed. The address is not needed, because `htval` already gave it. Bits 1:0 tell the original length: 11 for a 32-bit instruction and 01 for a compressed one. The privileged specification also allows `htinst` to be zero on any trap except a fault of the guest's own page-table walk that reports its GPA in `htval` (Step 4), so a hypervisor must be able to read the instruction itself. It does that [with `hlvx.hu`](/trap-and-emulate-mmio#fetch), which loads a halfword through both stages of translation with the guest's permissions, needing execute permission instead of read.

```c id="uart"
static int uart_access(struct vcpu *v, uint64_t cause, uint64_t gpa, uint64_t t)
{
    uint64_t insn = t | 2, len = t & 2 ? 4 : 2; /* bits 1:0 = 01: it was compressed */
    if (!(t & 1) || (t >> 32) != 0) {           /* no transformed instruction: */
        insn = fetch(v->sepc);                  /* read it from guest memory */
        len = 4;
        if ((insn & 3) != 3)
            return 1;                           /* compressed: not handled here */
    }
    uint64_t op = insn & 0x7f, f3 = (insn >> 12) & 7, off = gpa - UART_GPA;
    if (f3 != 0 && f3 != 4)
        return 1;                               /* the 16550's registers are bytes */
    if (op == 0x03 && cause == 21) {            /* lb or lbu: rd gets the register */
        uint64_t x = uart_read(off), rd = (insn >> 7) & 31;
        if (rd != 0)
            v->gpr[rd] = f3 == 0 ? (uint64_t)(int64_t)(int8_t)x : x;
    } else if (op == 0x23 && cause == 23)       /* sb: rs2 holds the byte */
        uart_write(off, v->gpr[(insn >> 20) & 31]);
    else
        return 1;
    trace(v, gpa, t);
    v->mmio++;
    v->sepc += len;                             /* past the emulated instruction */
    return 0;
}
```

The function starts by trusting `htinst`. A compressed original arrives with bit 1 cleared, so setting it gives the 32-bit form to decode, and `len` remembers that `sepc` must advance by 2. The value is used only if bit 0 is set and bits 63:32 are zero, which is what the specification asks software to verify before it trusts a transformed instruction; any other value is treated as zero. The fallback `fetch` reads two halfwords with `hlvx.hu`; this lab does not expand compressed instructions, so it stops the guest on one, while a full hypervisor would expand it as the transformation rules do.

The device model is small. The 16550's registers are 8 bits wide, so the model accepts only `lb`, `lbu` and `sb` and stops the guest on any wider access, a rule every emulator has to choose. A read of LSR returns 0x60, THRE and TEMT together, and every other register reads 0. A write to THR goes out through the hypervisor's own `uart_putc`, and other writes are dropped. A load writes the guest's `rd` in the saved registers, which the world switch loads on the way back, unless `rd` is `x0`. Last, `sepc` moves past the instruction, as for an `ecall`: the access has been done, and running it again would repeat it.

**Check.** The first UART exit prints one trace line, `htinst 0x4303, fetched 0x54c303`. The fetched word is `lbu t1, 5(s1)`: immediate 5 in bits 31:20, `rs1` = 9 (`s1`) in bits 19:15, `funct3` = 4 (LBU), `rd` = 6 (`t1`) and opcode 0x03 (LOAD). QEMU's `htinst` is the same word with the immediate and `rs1` zeroed, so both paths decode to the same load. The greeting then appears, 30 characters for 60 exits.

![A timeline in two lanes, VS-mode on the right and HS-mode on the left. 1: the guest executes sb t0, 0(s1) with s1 = 0x10000000; 2: the G stage has no entry for GPA 0x10000000, a store guest-page fault, cause 23. 3: HS-mode reads htval and shifts it left by 2 to get GPA 0x10000000, offset 0, which is THR. 4: htinst holds the store with rs1 and the immediate zeroed, so rs2 = 5 names t0. 5: the model writes the byte from the saved t0 to the real UART. 6: sepc + 4 and sret back to the guest, which continues after the store.](figures/uart-path.svg)

*Figure 2. One guest store to the emulated THR, from the fault to the device model and back.*

Try it: the same greeting through SBI DBCN, [the console call of the first part](/build-a-tiny-hypervisor-1#exit-dispatch), would cost how many exits? What does that say about emulated devices?

> [!SOLUTION] Show solution
>
> 1. A DBCN write passes the whole buffer in one `ecall`, so the 30 characters cost 1 exit instead of 60.
> 2. An emulated device costs exits in proportion to how often the guest touches its registers, which for a polled UART is twice per character. A paravirtual interface, where the guest knows it runs under a hypervisor and hands over a whole buffer (SBI DBCN, or a virtio queue), costs a few exits per request however long it is.
> 3. The emulated UART still matters: an unmodified kernel's early console driver finds a 16550 at that address and works without knowing about the hypervisor.

<Quiz id="q1" />

<Quiz id="q2" />

## Step 2: a timer for the guest {#timer}

**Objective:** the guest asks for a timer interrupt every 10 ms through SBI `set_timer`, the hypervisor delivers each one by setting `hvip.VSTIP`, and the guest counts three ticks in its own trap handler.

A guest kernel needs a clock that interrupts it, but the hart has one supervisor timer comparator, `stimecmp`, and the hypervisor owns it. The plan of [the guest-timer chapter](/virtual-interrupts-and-guest-timers#software-timer) is to multiplex it: the guest says when it wants its next interrupt, the hypervisor sets its own comparator for that moment, and when it fires the hypervisor raises a virtual timer interrupt for the guest.

`hs_main` prepares five things before the first entry:

- `sie.STIE` = 1. HS-mode keeps `sstatus.SIE` = 0, but an interrupt for HS-mode is always taken while V = 1, because VS-mode is less privileged, so the host's timer interrupt arrives as an exit whenever the guest runs.
- `hideleg` bit 6 = 1. A VS-level timer interrupt then goes to the guest's own handler, and the hart translates its code 6 into 5, the supervisor timer interrupt the guest expects.
- `hcounteren.TM` = 1, so the guest may read `time` without an exit.
- `henvcfg.STCE` = 1, which lets the guest use its own comparator [`vstimecmp`](/virtual-interrupts-and-guest-timers#vstimecmp) (the variant at the end of this step does), and all ones in both `stimecmp` and `vstimecmp`, so that neither fires before anyone asks; the specification leaves their reset values open.
- `htimedelta` = 0. In VS-mode, `time` reads as the real time plus [`htimedelta`](/virtual-interrupts-and-guest-timers#htimedelta).

The guest's request is the SBI TIME extension, whose extension ID is the four letters TIME read as one number, function 0, `set_timer(stime_value)`, with an absolute deadline in the guest's time. `sbi_call` answers it in three lines: clear `hvip.VSTIP`, because the SBI specification says the call also clears a pending timer interrupt; write `stimecmp` with the deadline minus `htimedelta`, which converts guest time to host time; and return success. A deadline of all ones is how a guest asks for no interrupt at all.

When the host comparator fires, the timer branch at the top of `handle_exit` runs. It writes all ones to `stimecmp` first. With Sstc, the supervisor timer interrupt stays pending as long as `time` is at least `stimecmp`, so without that write the hart would exit again the moment it re-entered the guest. Then it [sets `hvip.VSTIP`](/virtual-interrupts-and-guest-timers#hvip). On the `sret`, the guest has a pending, enabled VS-level timer interrupt and takes it at once, into its own `stvec`, which in VS-mode is `vstvec`, with `scause` = interrupt 5.

![A timeline of one tick with privilege levels against time. The guest in VS-mode calls set_timer with a deadline: an ecall exit to HS-mode, which clears hvip.VSTIP, writes stimecmp = deadline minus htimedelta and returns. The guest waits in wfi. When time reaches stimecmp, a supervisor timer interrupt, code 5, exits to HS-mode, which writes stimecmp = all ones and sets hvip.VSTIP, then executes sret. The guest immediately takes a VS-level timer interrupt, seen as scause interrupt 5, in its handler on_trap, which counts the tick and calls set_timer again: the next ecall exit. Two exits per tick.](figures/timer-path.svg)

*Figure 3. One guest tick under the SBI timer: two exits, one for the request and one for the deadline.*

The guest's handler counts the tick, prints it and asks for the next one, or for none after the third:

```asm id="on-trap"
        .balign 4
on_trap:                                 # the guest's timer interrupt
        ld   t0, 0(s2)
        addi t0, t0, 1
        sd   t0, 0(s2)                   # one more tick
        lla  a0, tick
        call puts                        # "guest: tick "
        ld   t0, 0(s2)
        addi t0, t0, '0'
        putc t0                          # the tick's digit
        li   t0, 10
        putc t0                          # and a newline
        li   a0, -1                      # after three ticks: no deadline
        ld   t0, 0(s2)
        li   t1, 3
        bgeu t0, t1, 1f
        call next_tick                   # otherwise the next one
        sret
1:      call set_timer
        sret
```

`next_tick` reads `time`, adds 100000, which is 10 ms of the virt machine's 10 MHz clock, and falls into `set_timer`, which loads `a7` and `a6` and executes `ecall`. The handler saves no registers. The guest enables interrupts only around its waiting loop (`wfi`, then load the count, then compare with 3), which keeps its state in `s2` to `s4`, so the handler may use the `t` and `a` registers and `ra` freely. A kernel would save everything; this guest gets by with an agreement.

The `wfi` runs inside the guest. With `hstatus.VTW` = 0 the hypervisor lets it stall the hart until an interrupt is pending, and the host timer then wakes the hart and causes the exit. With VTW = 1 it would [trap instead](/virtual-interrupts-and-guest-timers#wfi) once it had waited longer than an implementation-defined limit, and a hypervisor with other work would run another vCPU in the meantime.

**Check.** Three tick lines appear. In the histogram, cause 10 counts 5 SBI calls: the first `set_timer`, one in each of the three handlers (two deadlines and the final all-ones), and the shutdown. Interrupt 5 counts 3 host timer exits. The tick numbers depend only on the guest's code, so the output is the same on every run, however fast the host is.

Try it: change `set_timer` in the guest to the single instruction `csrw stimecmp, a0`. In VS-mode that writes `vstimecmp`. Predict the histogram.

> [!SOLUTION] Show solution
>
> 1. With `henvcfg.STCE` = 1 and both TM bits set, the guest may write `vstimecmp`, and `hip.VSTIP` becomes the OR of `hvip.VSTIP` and the comparison of `time + htimedelta` with `vstimecmp`. The hardware raises the guest's timer interrupt itself.
> 2. No `set_timer` call exits any more, so cause 10 drops from 5 to 1, the shutdown. The host comparator is never armed, so interrupt 5 drops from 3 to 0.
> 3. The total drops by 7, from 190 to 183. Each tick costs no exit at all; only printing it does.
> 4. A middle way keeps the SBI interface for old guests: `sbi_call` writes the deadline to `vstimecmp` instead of `stimecmp`, which costs one exit per tick and no host interrupt.

> [!REALRUN] On a real machine
>
> Under QEMU, the guest assembled with that one-instruction `set_timer` ends its run with:
>
> ```text id="sstc-out"
> HS: SRST type 0, reason 0: guest stopped
> HS: 183 exits: cause 10: 1, cause 20: 2, cause 21: 90, cause 23: 90, interrupt 5: 0
> HS: 178 UART accesses, 4 pages backed (16 KiB of 4 MiB)
> ```

<Quiz id="q3" />

<Quiz id="q4" />

## Step 3: guest RAM on first touch {#lazy-memory}

**Objective:** start the guest with no RAM mapped, and back each 4 KiB page from the pool when the guest first touches it.

A host that runs many guests cannot afford to give each one all the memory it was promised before it boots; most guests never touch most of their RAM. The G stage makes [demand allocation](/guest-page-faults-and-hlv#first-touch) easy, because every access to a missing page is a guest-page fault that goes to HS-mode, which `hedeleg` can never hand to the guest.

`gstage_init` now builds only the pointers: root entry 2 points to the level-1 table, and its entries 0 and 1 point to two empty level-0 tables, one for each 2 MiB of the guest's RAM. No leaf exists, so the guest's very first instruction fetch faults.

```c id="back-page"
static int back_page(struct vcpu *v, uint64_t cause, uint64_t gpa, uint64_t htinst)
{
    uint64_t off = (gpa & ~0xfffUL) - GUEST_GPA;
    uint64_t image = guest_image_end - guest_image;
    uint8_t *hpa = pool + 4096 * v->pages++;    /* the next free host page */
    for (uint64_t i = 0; i < 4096; i++)         /* the image's bytes, or zeros */
        hpa[i] = off + i < image ? guest_image[off + i] : 0;
    gl0[off >> 21][(off >> 12) & 511] = ((uint64_t)hpa >> 12) << 10 | PTE_V | PTE_R
                                        | PTE_W | PTE_X | PTE_U | PTE_A | PTE_D;
    asm volatile("hfence.gvma %0, %1" : : "r"(gpa >> 2), "r"(VMID) : "memory");
    print("HS: page %d backs GPA %x (cause %d, htinst %x)\n", v->pages,
          GUEST_GPA + off, cause, htinst);
    return 0;                                   /* sepc unchanged: the access runs again */
}
```

The page's offset in guest RAM picks everything: which level-0 table (bits 21 and up), which entry (bits 20:12), and which bytes of the image to copy. Pool pages are handed out in order, so page $n$ sits at HPA $\text{0x80800000} + 4096(n-1)$. The leaf has the same flags as the first part's megapage, U included, because [every G-stage access counts as a U-mode access](/two-stage-translation#g-stage-ptes).

The fence is the targeted form: `rs1` holds the GPA shifted right by 2, like `htval`, and `rs2` the VMID. The privileged specification allows a hart to cache an invalid entry, so without the fence the retried access could fault again. It also allows software to fence lazily after making an invalid entry valid, and to fence only when the same fault returns; fencing at once is simpler.

The handler returns without touching `sepc`. After an `ecall` the hypervisor adds 4, because the call has been answered. After a page fault the access has not happened at all, so the guest must run the same instruction again, and this time the walk finds the leaf.

**Check.** Before the greeting, two page lines appear. Page 1 backs GPA 0x80000000 on cause 20, an instruction guest-page fault on the guest's first fetch; `htinst` is 0, as the specification requires for a fault that prevented fetching the instruction. Page 2 backs the data page at GPA 0x80100000 on cause 21, the first `lbu t0, 0(a0)` of `puts`, and `htinst` 0x4283 is that load transformed: `funct3` = 4, `rd` = 5 (`t0`), opcode 0x03 (LOAD). Page 3 is the tick counter at GPA 0x80300000, outside the image, so the pool page is filled with zeros. It is backed on cause 23 by the guest's `sd zero, 0(s2)`, whose transformation 0x3023 keeps bits 1:0 = 11, so it is a real store with `rs2` = `x0` and differs from the pseudoinstruction 0x3020 of Step 4 in those two bits. At the end, 4 pages, 16 KiB of the 4 MiB, have cost the host any memory.

Try it: the guest instead clears its whole 4 MiB with `sd` instructions at start-up. How many page exits does that cost, and how much G-stage table memory is in use afterwards?

> [!SOLUTION] Show solution
>
> 1. 4 MiB is $4 \times 2^{20} / 4096 = 1024$ pages, so 1024 page exits in all: the first fetch already backed the code page (cause 20), and each of the other 1023 pages costs one store guest-page fault (cause 23); the other 511 stores in each page find its leaf.
> 2. The tables do not grow, because this lab allocated them up front: the 16 KiB root, the 4 KiB level-1 table and two 4 KiB level-0 tables, 28 KiB in all.
> 3. Lazy backing then saves no memory, and the guest pays 1024 exits during boot. This is why hypervisors let guests report pages they do not need (ballooning) and why a guest that zeroes its RAM eagerly is expensive to start.

<Quiz id="q5" />

<Quiz id="q6" />

## Step 4: both stages at once {#guest-paging}

**Objective:** the guest turns on its own Sv39 page table; the hypervisor must then handle faults that come from the guest's page-table walk, and decode device accesses whose guest virtual and guest physical addresses differ. At the end it prints an exit histogram.

The guest's page table is static data in its image, at GPA 0x80200000 in its RAM. It uses two 1 GiB [gigapages](/riscv-sv39-page-tables#superpages): entry 2 maps GVA 0x80000000 to the same GPA, so the guest's code keeps running at the same addresses, and entry 1 maps GVA 0x40000000 to GPA 0. The second puts the device region one gigabyte higher, so the UART at GPA 0x10000000 now appears at GVA 0x50000000 for the guest.

```asm id="paging"
        lla  t0, guest_pt                # step 4: the guest's own Sv39 table
        srli t0, t0, 12
        li   t1, 8 << 60
        or   t0, t0, t1
        csrw satp, t0                    # vsatp: MODE 8 (Sv39), root PPN
        sfence.vma
        li   s1, UART_VA                 # the UART, at its new GVA
        lla  a0, paged
        call puts

guest_pt:                                # the guest's Sv39 root, GPA 0x80200000
        .dword 0                         # GVA 0 to 1 GiB: nothing
        .dword (0x00000000 >> 12 << 10) | 0xc7   # GVA 0x40000000: GPA 0, D A W R V
        .dword (0x80000000 >> 12 << 10) | 0xcf   # GVA 0x80000000: same GPA, D A X W R V
        .fill 509, 8, 0
```

In VS-mode the `csrw satp` reaches `vsatp`, and with `hstatus.VTVM` = 0 neither it nor the `sfence.vma` causes an exit. The hypervisor learns about the change at the next exit, when `vcpu_save` reads `vsatp` back and the run loop prints mode 8 and the root at GPA 0x80200000 as the new values.

That next exit comes at once. To fetch the next instruction after the `csrw satp`, the hart must now walk the guest's table, and the walk reads the root entry at a GPA. The VS-stage walk's own reads are [implicit accesses](/two-stage-translation#g-stage-ptes), and they go through the G stage like any other guest access. The root's page has never been touched, so the read is a guest-page fault. The specification requires such a fault to be reported for the original access type, the access that needed the walk; here that is a fetch, so cause 20. `stval` holds the [GVA being fetched](/guest-page-faults-and-hlv#trap-values), `htval` holds the GPA of the page-table entry shifted right by 2, and `htinst` holds the pseudoinstruction 0x3000, which the specification defines as "64-bit read for VS-stage address translation". A hardware update of A or D bits in the guest's table would give 0x3020, a write; these PTEs have A and D set already. The low two bits of the GPA are zeros for such a fault, which is why `handle_exit` ignores the low bits of `stval` when `htinst` holds a pseudoinstruction.

For a hypervisor that backs memory lazily, the response is the same as for any first touch: back the page, return, and let the walk run again. That is page 4 in the output. Emulating the access would be wrong here: no load or store of the guest is waiting for data, and the walk only needs the page to exist.

The UART access after paging shows the two address spaces apart. The trace prints GVA 0x50000000 + 5 from `stval` and GPA 0x10000000 + 5 from `htval`. A hypervisor that used `stval` here would compare a guest virtual address with its device map and miss the UART. The fetched word is still 0x54c303, because `hlvx.hu` translates `sepc` through the guest's new table and then the G stage, exactly as the guest's fetch did.

![A bar chart of the 190 exits by cause. Cause 21, load guest-page fault: 90, of which 89 are UART LSR reads and 1 backs a page. Cause 23, store guest-page fault: 90, of which 89 are UART THR writes and 1 backs a page. Cause 10, ecall from VS-mode: 5 SBI calls. Interrupt 5, host timer: 3. Cause 20, instruction guest-page fault: 2, both backing pages. In all, 178 exits emulate the UART, 4 back pages and 8 serve the timer and SBI.](figures/exit-histogram.svg)

*Figure 4. Where the guest's 190 exits went. The UART alone causes 178 of them.*

**Check.** The last lines of the output are the histogram. The guest printed 89 characters, 30 in the greeting, 14 in each tick line and 17 after paging, so the UART took $2 \times 89 = 178$ exits. Four exits backed pages, two of them fetches and one each a load and a store. Five SBI calls and three timer interrupts make the rest: $178 + 4 + 5 + 3 = 190$. None of these counts depends on how fast the host runs, because each comes from the guest's code: one exit per UART access, one per page, one per SBI call and one per deadline. The run prints the same histogram every time.

Counts like these are where the tuning of a hypervisor starts. Here 94% of all exits emulate one simple device, and each one costs a round trip through the world switch of well over a hundred instructions, as [the first part counted](/build-a-tiny-hypervisor-1#switch). The fixes are the ones this lab touched on: paravirtual devices that move whole buffers per exit, hardware comparators such as `vstimecmp` that remove the timer's exits, and large G-stage pages that make page faults rare.

> [!DEEPER] Going deeper
>
> This hypervisor relies on two things the specification leaves open. `htval` may be written with zero instead of the GPA on a guest-page fault; a hypervisor for such a hart must walk the guest's VS-stage page table itself, starting from the root in `vsatp` and reading each entry at its guest physical address through its own G-stage tables (as `gstage_walk` does, or with `hlv.d` while `vsatp` is temporarily Bare), to recover the GPA from the GVA in `stval`. And a fault during `hlvx.hu` itself, for example on a guest page that was swapped out, is an ordinary trap into HS-mode with `hstatus.GVA` set. Here `stvec` still points at `guest_exit` while the C code runs, so such a fault would be mistaken for a guest exit; production hypervisors restore their own `stvec` after every exit for this reason. Large guests also change the economics of Step 3: backing with 2 MiB G-stage megapages costs one fault per 2 MiB, and splitting a megapage into 512 small pages becomes necessary when the host wants part of it back.

<details><summary>Full program: guest2.S</summary>

```asm id="guest-full"
# guest2.S: the guest of the second lab, for VS-mode. It names memory only
# with lla (pc-relative), so it runs at GPA 0x80000000 wherever it is linked.
        .equ SRST, ('S' << 24) | ('R' << 16) | ('S' << 8) | 'T'
        .equ TIME, ('T' << 24) | ('I' << 16) | ('M' << 8) | 'E'
        .equ PERIOD, 100000              # 10 ms of the 10 MHz time
        .equ UART, 0x10000000            # the UART's GPA
        .equ UART_VA, 0x50000000         # its GVA once paging is on

        .macro putc r                    # send the byte in \r: two exits
9:      lbu  t1, 5(s1)                   # LSR, the line status: room to send?
        andi t1, t1, 0x20
        beqz t1, 9b
        sb   \r, 0(s1)                   # THR: send the byte
        .endm

        .section .guest, "awx"
        .globl guest_image
guest_image:                             # the guest's first instruction
        li   s1, UART                    # s1: where the UART is
        lla  a0, hello
        call puts                        # step 1: emulated MMIO
        lla  t0, on_trap
        csrw stvec, t0                   # vstvec: the guest's trap handler
        lla  s2, ticks
        sd   zero, 0(s2)                 # step 3: first touch of an empty page
        call next_tick                   # step 2: the first deadline
        li   t0, 1 << 5
        csrw sie, t0                     # STIE: timer interrupts enabled
        csrsi sstatus, 2                 # SIE: on_trap may now run at any time
1:      wfi                              # wait for an interrupt
        ld   s3, 0(s2)
        li   s4, 3
        bltu s3, s4, 1b                  # until three ticks have passed
        csrci sstatus, 2                 # SIE off again
        lla  t0, guest_pt                # step 4: the guest's own Sv39 table
        srli t0, t0, 12
        li   t1, 8 << 60
        or   t0, t0, t1
        csrw satp, t0                    # vsatp: MODE 8 (Sv39), root PPN
        sfence.vma
        li   s1, UART_VA                 # the UART, at its new GVA
        lla  a0, paged
        call puts
        li   a7, SRST                    # SBI system reset: shutdown
        li   a6, 0
        li   a0, 0
        li   a1, 0
        ecall
2:      j    2b

puts:                                    # print the string at a0
        lbu  t0, 0(a0)
        beqz t0, 1f
        putc t0
        addi a0, a0, 1
        j    puts
1:      ret

next_tick:                               # a deadline PERIOD from now
        rdtime a0
        li   t0, PERIOD
        add  a0, a0, t0
set_timer:                               # a timer interrupt at time a0
#ifdef GUEST_SSTC
        csrw stimecmp, a0                # Sstc: this is vstimecmp, no exit
#else
        li   a7, TIME                    # SBI TIME, function 0: set_timer
        li   a6, 0
        ecall                            # an exit to the hypervisor
#endif
        ret

        .balign 4
on_trap:                                 # the guest's timer interrupt
        ld   t0, 0(s2)
        addi t0, t0, 1
        sd   t0, 0(s2)                   # one more tick
        lla  a0, tick
        call puts                        # "guest: tick "
        ld   t0, 0(s2)
        addi t0, t0, '0'
        putc t0                          # the tick's digit
        li   t0, 10
        putc t0                          # and a newline
        li   a0, -1                      # after three ticks: no deadline
        ld   t0, 0(s2)
        li   t1, 3
        bgeu t0, t1, 1f
        call next_tick                   # otherwise the next one
        sret
1:      call set_timer
        sret

        .section .guest.data, "aw"
hello:  .asciz "guest: hello through the UART\n"
tick:   .asciz "guest: tick "
paged:  .asciz "guest: paging on\n"

        .section .guest.pt, "aw"
        .balign 4096
guest_pt:                                # the guest's Sv39 root, GPA 0x80200000
        .dword 0                         # GVA 0 to 1 GiB: nothing
        .dword (0x00000000 >> 12 << 10) | 0xc7   # GVA 0x40000000: GPA 0, D A W R V
        .dword (0x80000000 >> 12 << 10) | 0xcf   # GVA 0x80000000: same GPA, D A X W R V
        .fill 509, 8, 0

        .section .guest.bss, "aw", @nobits
        .balign 8
ticks:  .zero 8                          # GPA 0x80300000, outside the image
```

</details>

<details><summary>Full program: hyp2.c</summary>

```c id="hyp2-full"
/* hyp2.c: the tiny hypervisor, second part: an emulated UART, a guest timer,
   guest RAM backed on first touch and a guest with its own page table (HS-mode) */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#define csr_read(c) ({ uint64_t v_; asm volatile("csrr %0, " #c : "=r"(v_)); v_; })
#define csr_write(c, x) asm volatile("csrw " #c ", %0" : : "r"((uint64_t)(x)))
#define csr_set(c, x) asm volatile("csrs " #c ", %0" : : "r"((uint64_t)(x)))
#define csr_clear(c, x) asm volatile("csrc " #c ", %0" : : "r"((uint64_t)(x)))

#define UART ((volatile uint8_t *)0x10000000)   /* the real 16550: THR at 0, LSR at 5 */
#define POWER ((volatile uint32_t *)0x100000)   /* sifive_test device */
#define GUEST_GPA 0x80000000UL                  /* guest RAM, as the guest sees it */
#define GUEST_SIZE 0x400000UL                   /* 4 MiB, backed page by page */
#define UART_GPA 0x10000000UL                   /* the guest's UART: never mapped */
#define UART_SIZE 0x100UL
#define VMID 1UL
#define PTE_V 1
#define PTE_R 2
#define PTE_W 4
#define PTE_X 8
#define PTE_U 16
#define PTE_A 64
#define PTE_D 128
#define HSTATUS_SPV (1UL << 7)
#define SSTATUS_SPP (1UL << 8)
#define SIE_STIE (1UL << 5)                     /* the host's own timer */
#define HIP_VSTIP (1UL << 6)                    /* the guest's timer, in hvip and hideleg */
#define IRQ_S_TIMER ((1UL << 63) | 5)           /* scause of a supervisor timer interrupt */
#define SBI_EXT_TIME ('T' << 24 | 'I' << 16 | 'M' << 8 | 'E')
#define SBI_EXT_DBCN ('D' << 24 | 'B' << 16 | 'C' << 8 | 'N')
#define SBI_EXT_SRST ('S' << 24 | 'R' << 16 | 'S' << 8 | 'T')
#define SBI_SUCCESS 0
#define SBI_ERR_NOT_SUPPORTED (-2)
#define SBI_ERR_INVALID_PARAM (-3)

extern char guest_image[], guest_image_end[];   /* guest2.S, linked at 0x80200000 */
extern uint8_t pool[];                          /* hyp2.ld: free host pages */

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

/* ---------------------------------------------------------------- M-mode helpers */
void m_report(uint64_t medeleg, uint64_t mideleg)
{
    print("M:  medeleg %x, mideleg %x, mret to HS-mode\n", medeleg, mideleg);
}

void m_panic(void)
{
    print("M:  unexpected trap, mcause %d, mepc %x\n", csr_read(mcause), csr_read(mepc));
    power_off(1);
}

/* ---------------------------------------------------------------- the vCPU */
struct vcpu {
    uint64_t gpr[32];       /* offset 0: guest x0..x31, xn at 8n */
    uint64_t host[32];      /* offset 256: host xn at 256 + 8n */
    uint64_t sepc;          /* the guest's pc while it is not running */
    uint64_t spp;           /* 1: the guest was in VS-mode, 0: in VU-mode */
    uint64_t hstatus;       /* SPV and the hypervisor's controls for it */
    uint64_t vsstatus, vsie, vstvec, vsscratch, vsepc, vscause, vstval, vsatp;
    uint64_t exits[24];     /* exceptions counted by scause */
    uint64_t irqs[16];      /* interrupts counted by code */
    uint64_t pages, mmio;   /* pages backed, UART accesses emulated */
    int traced[2];          /* first UART access shown: without, with a page table */
};
_Static_assert(offsetof(struct vcpu, host) == 256, "hyp2-entry.S expects host[] at 256");

void vcpu_run(struct vcpu *v);                  /* hyp2-entry.S */

static struct vcpu vcpu0 = { .sepc = GUEST_GPA, .spp = 1 };

static void vcpu_load(struct vcpu *v)           /* before entry: the guest's CSRs */
{
    csr_write(vsstatus, v->vsstatus);
    csr_write(vsie, v->vsie);
    csr_write(vstvec, v->vstvec);
    csr_write(vsscratch, v->vsscratch);
    csr_write(vsepc, v->vsepc);
    csr_write(vscause, v->vscause);
    csr_write(vstval, v->vstval);
    csr_write(vsatp, v->vsatp);
    csr_write(hstatus, v->hstatus | HSTATUS_SPV);
    uint64_t s = csr_read(sstatus) & ~SSTATUS_SPP;
    csr_write(sstatus, s | (v->spp ? SSTATUS_SPP : 0));
    csr_write(sepc, v->sepc);
}

static void vcpu_save(struct vcpu *v)           /* after an exit: read them back */
{
    v->sepc = csr_read(sepc);
    v->spp = (csr_read(sstatus) & SSTATUS_SPP) != 0;
    v->hstatus = csr_read(hstatus);
    v->vsstatus = csr_read(vsstatus);
    v->vsie = csr_read(vsie);
    v->vstvec = csr_read(vstvec);
    v->vsscratch = csr_read(vsscratch);
    v->vsepc = csr_read(vsepc);
    v->vscause = csr_read(vscause);
    v->vstval = csr_read(vstval);
    v->vsatp = csr_read(vsatp);
}

/* ---------------------------------------------------------------- the G stage */
static uint64_t groot[2048] __attribute__((section(".gstage"), aligned(16384)));
static uint64_t gl1[512] __attribute__((section(".gstage"), aligned(4096)));
static uint64_t gl0[2][512] __attribute__((section(".gstage"), aligned(4096)));

static uint64_t gstage_walk(uint64_t gpa)       /* GPA -> HPA in software; 0: not mapped */
{
    uint64_t *table = groot;
    if (gpa >> 41)
        return 0;                               /* Sv39x4: a GPA has 41 bits */
    for (int level = 2; level >= 0; level--) {
        uint64_t shift = 12 + 9 * level;
        uint64_t pte = table[(gpa >> shift) & (level == 2 ? 2047 : 511)];
        if (!(pte & PTE_V))
            return 0;
        uint64_t pa = (pte >> 10) << 12;
        if (pte & (PTE_R | PTE_X))              /* a leaf */
            return pa | (gpa & ((1UL << shift) - 1));
        table = (uint64_t *)pa;
    }
    return 0;
}

static void gstage_init(void)                   /* the tables, but no leaves yet */
{
    groot[(GUEST_GPA >> 30) & 2047] = ((uint64_t)gl1 >> 12) << 10 | PTE_V;
    for (uint64_t i = 0; i < GUEST_SIZE >> 21; i++)
        gl1[((GUEST_GPA >> 21) & 511) + i] = ((uint64_t)gl0[i] >> 12) << 10 | PTE_V;
    csr_write(hgatp, 8UL << 60 | VMID << 44 | (uint64_t)groot >> 12);
    asm volatile("hfence.gvma zero, zero" ::: "memory");
    print("HS: G stage for %d MiB at GPA %x, no page backed yet\n", GUEST_SIZE >> 20, GUEST_GPA);
}

/* ---------------------------------------------------------------- step 3: RAM on first touch */
static int back_page(struct vcpu *v, uint64_t cause, uint64_t gpa, uint64_t htinst)
{
    uint64_t off = (gpa & ~0xfffUL) - GUEST_GPA;
    uint64_t image = guest_image_end - guest_image;
    uint8_t *hpa = pool + 4096 * v->pages++;    /* the next free host page */
    for (uint64_t i = 0; i < 4096; i++)         /* the image's bytes, or zeros */
        hpa[i] = off + i < image ? guest_image[off + i] : 0;
    gl0[off >> 21][(off >> 12) & 511] = ((uint64_t)hpa >> 12) << 10 | PTE_V | PTE_R
                                        | PTE_W | PTE_X | PTE_U | PTE_A | PTE_D;
    asm volatile("hfence.gvma %0, %1" : : "r"(gpa >> 2), "r"(VMID) : "memory");
    print("HS: page %d backs GPA %x (cause %d, htinst %x)\n", v->pages,
          GUEST_GPA + off, cause, htinst);
    return 0;                                   /* sepc unchanged: the access runs again */
}

/* ---------------------------------------------------------------- step 1: an emulated 16550 */
static uint64_t hlvx_hu(uint64_t gva)           /* a halfword of guest code, both stages */
{
    uint64_t x;
    asm volatile("hlvx.hu %0, (%1)" : "=r"(x) : "r"(gva) : "memory");
    return x;
}

static uint64_t fetch(uint64_t gva)             /* the guest's instruction at gva */
{
    uint64_t lo = hlvx_hu(gva);
    return (lo & 3) != 3 ? lo : lo | hlvx_hu(gva + 2) << 16;
}

static uint8_t uart_read(uint64_t off)          /* LSR: THRE and TEMT, always ready */
{
    return off == 5 ? 0x60 : 0;
}

static void uart_write(uint64_t off, uint8_t b) /* THR: out through the real UART */
{
    if (off == 0)
        uart_putc(b);
}

static void trace(struct vcpu *v, uint64_t gpa, uint64_t t)
{
    uint64_t gva = csr_read(stval), paged = gva != gpa;
    if (v->traced[paged]++)
        return;                                 /* only the first of each kind */
    print("HS: UART access at GVA %x + %d, GPA %x + %d: htinst %x, fetched %x\n",
          gva & ~0xffUL, gva & 0xff, UART_GPA, gpa - UART_GPA, t, fetch(v->sepc));
}

static int uart_access(struct vcpu *v, uint64_t cause, uint64_t gpa, uint64_t t)
{
    uint64_t insn = t | 2, len = t & 2 ? 4 : 2; /* bits 1:0 = 01: it was compressed */
    if (!(t & 1) || (t >> 32) != 0) {           /* no transformed instruction: */
        insn = fetch(v->sepc);                  /* read it from guest memory */
        len = 4;
        if ((insn & 3) != 3)
            return 1;                           /* compressed: not handled here */
    }
    uint64_t op = insn & 0x7f, f3 = (insn >> 12) & 7, off = gpa - UART_GPA;
    if (f3 != 0 && f3 != 4)
        return 1;                               /* the 16550's registers are bytes */
    if (op == 0x03 && cause == 21) {            /* lb or lbu: rd gets the register */
        uint64_t x = uart_read(off), rd = (insn >> 7) & 31;
        if (rd != 0)
            v->gpr[rd] = f3 == 0 ? (uint64_t)(int64_t)(int8_t)x : x;
    } else if (op == 0x23 && cause == 23)       /* sb: rs2 holds the byte */
        uart_write(off, v->gpr[(insn >> 20) & 31]);
    else
        return 1;
    trace(v, gpa, t);
    v->mmio++;
    v->sepc += len;                             /* past the emulated instruction */
    return 0;
}

/* ---------------------------------------------------------------- SBI calls */
static int64_t dbcn_write(uint64_t n, uint64_t gpa, uint64_t hi, uint64_t *written)
{
    for (uint64_t i = 0; i < n; i++)            /* check the whole buffer first */
        if (hi != 0 || gpa + i < gpa || gstage_walk(gpa + i) == 0)
            return SBI_ERR_INVALID_PARAM;
    for (uint64_t i = 0; i < n; i++)
        uart_putc(*(volatile char *)gstage_walk(gpa + i));
    *written = n;
    return SBI_SUCCESS;
}

static int sbi_call(struct vcpu *v)             /* 0: resume the guest, 1: stop it */
{
    uint64_t eid = v->gpr[17], fid = v->gpr[16], *a = &v->gpr[10];   /* a7, a6, a0 */
    if (eid == SBI_EXT_SRST && fid == 0) {      /* system reset: any type stops it */
        print("HS: SRST type %d, reason %d: guest stopped\n", a[0], a[1]);
        return 1;
    }
    if (eid == SBI_EXT_TIME && fid == 0) {      /* set_timer(a0), a0 in guest time */
        csr_clear(hvip, HIP_VSTIP);             /* it also clears a pending tick */
        csr_write(stimecmp, a[0] - csr_read(htimedelta));   /* host time */
        a[0] = SBI_SUCCESS;
    } else if (eid == SBI_EXT_DBCN && fid == 0) /* console write; a1 = bytes written */
        a[0] = dbcn_write(a[0], a[1], a[2], &a[1]);
    else
        a[0] = SBI_ERR_NOT_SUPPORTED;
    v->sepc += 4;                               /* resume after the ecall */
    return 0;
}

/* ---------------------------------------------------------------- exits */
static int handle_exit(struct vcpu *v)          /* 0: resume the guest, 1: stop it */
{
    uint64_t cause = csr_read(scause), t = csr_read(htinst);
    if (cause == IRQ_S_TIMER) {                 /* step 2: the guest's deadline */
        v->irqs[5]++;
        csr_write(stimecmp, -1);                /* the host comparator: off */
        csr_set(hvip, HIP_VSTIP);               /* the guest: a timer interrupt */
        return 0;
    }
    if (cause < 24)
        v->exits[cause]++;
    if (cause == 10)                            /* ecall from VS-mode: SBI */
        return sbi_call(v);
    if (cause == 20 || cause == 21 || cause == 23) {    /* guest-page faults */
        int pseudo = t != 0 && (t & 3) == 0;    /* a read of the guest's page table */
        uint64_t gpa = csr_read(htval) << 2 | (pseudo ? 0 : csr_read(stval) & 3);
        if (gpa - GUEST_GPA < GUEST_SIZE)       /* step 3: RAM, first touch */
            return back_page(v, cause, gpa, t);
        if (gpa - UART_GPA < UART_SIZE && cause != 20 && uart_access(v, cause, gpa, t) == 0)
            return 0;                           /* step 1: the UART */
    }
    print("HS: exit cause %d at pc %x, stval %x, htval %x: guest stopped\n",
          cause, v->sepc, csr_read(stval), csr_read(htval));
    return 1;
}

static void report_exits(struct vcpu *v)        /* step 4: the exit histogram */
{
    uint64_t total = v->irqs[5];
    for (int c = 0; c < 24; c++)
        total += v->exits[c];
    print("HS: %d exits:", total);
    for (int c = 0; c < 24; c++)
        if (v->exits[c])
            print(" cause %d: %d,", (uint64_t)c, v->exits[c]);
    print(" interrupt 5: %d\n", v->irqs[5]);
    print("HS: %d UART accesses, %d pages backed (%d KiB of %d MiB)\n", v->mmio,
          v->pages, v->pages * 4, GUEST_SIZE >> 20);
}

/* ---------------------------------------------------------------- HS-mode main */
void hs_main(void)
{
    struct vcpu *v = &vcpu0;
    print("HS: running, hstatus %x\n", v->hstatus = csr_read(hstatus));
    csr_write(satp, 0);                         /* HS-mode itself: no translation */
    csr_write(hedeleg, 0);                      /* every guest exception is an exit */
    csr_write(hideleg, HIP_VSTIP);              /* the guest takes its own timer */
    csr_write(hvip, 0);
    csr_write(hcounteren, 2);                   /* TM: the guest may read time */
    csr_write(henvcfg, 1UL << 63);              /* STCE: the guest may use vstimecmp */
    csr_write(vstimecmp, -1);                   /* ... which starts with no deadline */
    csr_write(htimedelta, 0);                   /* guest time = host time */
    csr_write(stimecmp, -1);                    /* the host comparator: off */
    csr_write(sie, SIE_STIE);                   /* taken while the guest runs */
    gstage_init();
    print("HS: entering the guest at GPA %x\n", v->sepc);
    uint64_t vsatp = 0;
    do {
        vcpu_load(v);
        vcpu_run(v);                            /* returns at the next exit */
        vcpu_save(v);
        if (v->vsatp != vsatp) {                /* step 4: the guest's page table */
            vsatp = v->vsatp;
            print("HS: guest vsatp mode %d, root at GPA %x\n", vsatp >> 60,
                  (vsatp & ((1UL << 44) - 1)) << 12);
        }
    } while (handle_exit(v) == 0);
    report_exits(v);
    power_off(0);
}
```

</details>

<Quiz id="q7" />

<Quiz id="q8" />

## Two exercises to extend the lab {#exercises}

The hypervisor now runs a guest that prints, keeps time and pages its memory, with every exit accounted for. Two extensions take it most of the way to a real design.

**Two vCPUs on two harts.** Start QEMU with `-smp 2`, give each hart its own `struct vcpu` and its own HS stack, and run the same guest code on both. Which state must stay per vCPU, and which is shared?

> [!SOLUTION] Show solution
>
> 1. Per vCPU: the saved registers, `sepc`, the VS CSRs, `hvip` (and so each vCPU's timer), and the host's `stimecmp`, which is a per-hart CSR. Each hart's `sscratch` points at its own vCPU.
> 2. Shared: the G stage, because both vCPUs belong to one guest and see one guest physical memory, and with it the pool. `back_page` must then take a lock, or two harts that fault on the same page at once would back it twice.
> 3. Under the lock, `back_page` first checks whether the leaf is already present. If the other hart backed the page first, this hart only executes `hfence.gvma`, because it may have cached the entry while it was invalid, and returns without taking a second pool page.
> 4. The guest's second hart starts through the SBI HSM extension, `hart_start`, which the hypervisor implements by setting that vCPU's `sepc` to `start_addr`, `a0` to its hart ID and `a1` to `opaque`, with `vsatp` = 0 and `vsstatus.SIE` = 0, and letting its hart enter.

**A virtio-style console.** Replace the UART with a shared ring: the guest writes characters into a buffer in its own RAM, then stores one index to a "doorbell" register at an unmapped GPA. How many exits does the greeting cost now?

> [!SOLUTION] Show solution
>
> 1. The doorbell store is the only access to an unmapped page: one exit per batch of characters, so 1 exit for the 30-character greeting instead of 60.
> 2. On the exit, the hypervisor reads the ring through the G stage (with `gstage_walk`, or with `hlv` instructions if the guest gives virtual addresses), prints the new characters and records how far it has read.
> 3. This is the shape of virtio: rings in guest memory, a notification per batch, and an interrupt back to the guest (here `hvip.VSEIP`) when the device has finished.

[The interview chapter](/hypervisor-interview-questions) collects the questions this lab answers in code: [what an exit costs](/hypervisor-interview-questions#exit-cost), [why `htinst` may be zero](/hypervisor-interview-questions#htinst), [how a guest timer can avoid exits](/hypervisor-interview-questions#timers), and [how a hypervisor backs memory it promised but never gave](/hypervisor-interview-questions#guest-fault).
