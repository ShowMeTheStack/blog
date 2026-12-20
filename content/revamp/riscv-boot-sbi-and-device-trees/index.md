---
title: "Booting a RISC-V Machine: Boot ROM, Firmware, SBI and Device Trees"
slug: "riscv-boot-sbi-and-device-trees"
date: "2026-12-22"
updated: "2026-12-22"
description: "What a RISC-V machine runs between reset and the kernel's first instruction: QEMU's boot ROM word by word, starting with no firmware against starting under OpenSBI, the loaders of a real board, the Supervisor Binary Interface with its extensions, and the device tree that describes the hardware."
tags: [risc-v, boot, firmware, opensbi, sbi, device-tree, qemu, privileged-architecture]
series: "RISC-V"
series_order: 28
teaches: [qemu-virt-boot-rom, bios-none-vs-opensbi, riscv-boot-chain, sbi-calling-convention, sbi-extensions, device-tree-basics]
mentions: [boot-process, enter-s-from-m, ecall-ladder, pmp-default-for-s-and-u, qemu-virt-memory-map, sstc-stimecmp, tlb-and-sfence-vma]
prerequisites: [riscv-pmp]
merged_from: []
---

A RISC-V kernel's first instruction is not the machine's first instruction. Before it, a few instructions of boot ROM run, and on most systems a firmware that then stays in machine mode for as long as the machine is on. This chapter follows QEMU's `virt` machine from reset to the kernel: the boot ROM word by word, starting with no firmware against starting under OpenSBI, and the loaders of a real board. Then it explains the two things a kernel receives from its firmware: the Supervisor Binary Interface, through which it asks for services that need machine mode, and the device tree, which tells it what hardware exists.

The operating-system view of booting is in [building and booting the kernel](/system-calls#boot).

**Prerequisites:** [Privilege levels](/riscv-privilege-levels) for M, S and U mode, [supervisor mode](/riscv-supervisor-mode) for the ecall ladder and for how M-mode enters S-mode with `mret`, and [physical memory protection](/riscv-pmp#open-entry) for why S-mode can touch no memory until M-mode opens a PMP entry for it.

## Where a hart starts {#reset}

At reset there is no stack, no trap handler and no page table, and the hardware guarantees only a little state. The privileged specification fixes this reset state:

- the hart runs in machine mode;
- `mstatus.MIE` is 0, so interrupts are off, and `mstatus.MPRV` is 0, so loads and stores use M-mode's own untranslated view of memory;
- `misa` reports the largest set of extensions the hart supports;
- the A and L fields of every writable PMP entry are 0, so every entry is off and none is locked;
- `mcause` holds a value that says why the hart was reset;
- the `pc` holds the reset vector, an address the implementation chooses.

All other state is unspecified, including `mtvec`, `satp` and the 31 integer registers other than `x0`. An unspecified `satp` does no harm at first, because M-mode does not translate addresses, but code that later enters S-mode must write `satp` itself. The PMP state matters at once: with every entry off, M-mode may access all of memory, and on a hart that implements PMP, [S-mode and U-mode may access none of it](/riscv-pmp#check).

On QEMU's virt machine, as on many chips, all harts leave reset together. With four harts, four program counters start at the reset vector at the same moment, so the first code either picks one hart to do the setup or makes sure every hart can run it without disturbing the others.

QEMU's `virt` machine puts its reset vector at 0x1000, the start of a small read-only memory that QEMU fills in when it creates the machine; the rest of its [memory map](/riscv-assembly-to-executable#virt-map), with RAM from 0x80000000, came with the linker script. A real chip has a mask ROM written at the factory, at an address its vendor chooses.

## QEMU's boot ROM, word by word {#boot-rom}

The boot ROM is short enough to read in full. A bare-metal program started at 0x80000000, the address the ROM jumps to, can save `a0`, `a1` and `a2` before it touches them and then print the ROM as 32-bit words. Decoding the six words with the [instruction formats](/riscv-registers-and-integer-instructions#encoding) gives the whole ROM:

| Address | Word | Instruction | Effect |
|---|---|---|---|
| 0x1000 | `00000297` | `auipc t0, 0` | t0 = 0x1000, the ROM's own address |
| 0x1004 | `02828613` | `addi a2, t0, 40` | a2 = 0x1028 |
| 0x1008 | `f1402573` | `csrr a0, mhartid` | a0 = this hart's id |
| 0x100c | `0202b583` | `ld a1, 32(t0)` | a1 = the data word at 0x1020 |
| 0x1010 | `0182b283` | `ld t0, 24(t0)` | t0 = the data word at 0x1018 |
| 0x1014 | `00028067` | `jr t0` | jump to 0x80000000 |

An `auipc` with a zero immediate tells code where it runs, and every later address is an offset from it. The data that QEMU writes after the code follows from the instruction count. Six 4-byte instructions take 24 bytes, so the first data word sits at offset 24, address 0x1018, and holds 0x80000000, the start address. The second sits at offset 32, address 0x1020, and holds the address of the device tree. At offset 40, address 0x1028, begins a small record called `fw_dynamic_info`, which tells firmware such as OpenSBI where the next stage is and in which mode to start it.

So every hart arrives at 0x80000000 in M-mode with three registers set:

- `a0` holds its own hart id, read from `mhartid`;
- `a1` holds the physical address of the device tree;
- `a2` holds the address of `fw_dynamic_info`.

QEMU builds the device tree for the machine it creates and copies it near the top of RAM, at the highest 2 MiB boundary that leaves room for it below the end of RAM (QEMU also keeps it below 3 GiB). The address therefore moves when `-m` changes, and it may move between QEMU versions, so a program takes it from `a1` and never assumes it.

![Physical memory from low to high addresses. The boot ROM at 0x1000 holds six instructions, auipc, addi, csrr, ld, ld and jr, then two data words: the start address at 0x1018 and the device tree address at 0x1020, and fw_dynamic_info at 0x1028 after them. An arrow leads from the start address to the program image at 0x80000000 and another from the device tree address to the device tree blob, which sits at a 2 MiB boundary just below 0x88000000, the end of 128 MiB of RAM. A panel lists the registers at the jump: a0 is the hart id, a1 the device tree address and a2 is 0x1028, the record.](figures/boot-rom.svg)

*Figure 1. QEMU's boot ROM, the two places its data words point to, and the registers it leaves behind.*

Two details are often described loosely. QEMU copies the kernel into RAM itself, before any hart runs; the ROM loads nothing and only jumps. And every hart runs the same ROM, so all of them arrive at 0x80000000 with the same `a1` and `a2` and with different values in `a0`.

> [!REALRUN] On a real machine
> The bare-metal program (full listing below) under QEMU 10.2, started with `-bios none` and 128 MiB of RAM, prints the three registers, the ROM, its two 64-bit data words and the first fields of the blob that `a1` points to:
>
> ```text id="bootrom-out"
> a0 = 0x0
> a1 = 0x87e00000
> a2 = 0x1028
> 1000: 00000297
> 1004: 02828613
> 1008: f1402573
> 100c: 0202b583
> 1010: 0182b283
> 1014: 00028067
> 1018: 0000000080000000
> 1020: 0000000087e00000
> magic: d00dfeed
> version: 17
> ```
>
> RAM ends at 0x88000000, and the tree, far smaller than 2 MiB, lands at 0x87e00000, the boundary 2 MiB below it. The last two lines confirm that a real device tree sits there: its first four bytes are the magic number d00dfeed in hex, and its version field says 17. [Inside the blob](#dtb-format) explains both.

<details><summary>Full program</summary>

```asm id="bootrom-full"
# bootrom.S: the registers that QEMU's boot ROM hands over, and the ROM itself.
        .section .text.init
        .globl  _start
_start: mv      s0, a0              # left by the boot ROM
        mv      s1, a1
        mv      s2, a2
        la      sp, _stack_top
        la      a0, m_a0
        mv      a1, s0
        call    show
        la      a0, m_a1
        mv      a1, s1
        call    show
        la      a0, m_a2
        mv      a1, s2
        call    show
        li      s3, 0x1000          # the ROM starts here
        li      s4, 0x1018          # and its data words start here
rom:    mv      a0, s3
        li      a1, 4
        call    hexd                # address of the word
        la      a0, m_colon
        call    puts
        lwu     a0, 0(s3)
        li      a1, 8
        call    hexd                # the 32-bit instruction word
        li      a0, 10
        call    putc
        addi    s3, s3, 4
        bltu    s3, s4, rom
        li      s3, 0x1028          # the two 64-bit data words
dword:  mv      a0, s4
        li      a1, 4
        call    hexd
        la      a0, m_colon
        call    puts
        ld      a0, 0(s4)
        li      a1, 16
        call    hexd
        li      a0, 10
        call    putc
        addi    s4, s4, 8
        bltu    s4, s3, dword
        la      a0, m_magic
        call    puts
        mv      a0, s1
        call    be32                # first 4 bytes of the device tree
        li      a1, 8
        call    hexd
        li      a0, 10
        call    putc
        addi    a0, s1, 20
        call    be32                # header field at offset 20: version
        mv      s5, a0
        la      a0, m_version
        call    puts
        mv      a0, s5
        call    dec
        li      a0, 10
        call    putc
        j       pass

# be32: a0 = address; returns the big-endian 32-bit value stored there
be32:   lbu     t0, 0(a0)
        lbu     t1, 1(a0)
        slli    t0, t0, 8
        or      t0, t0, t1
        lbu     t1, 2(a0)
        slli    t0, t0, 8
        or      t0, t0, t1
        lbu     t1, 3(a0)
        slli    t0, t0, 8
        or      a0, t0, t1
        ret

# putc: a0 = character, written to the UART transmit register
putc:   li      t0, 0x10000000
        sb      a0, 0(t0)
        ret

# puts, show, hex, hexd and dec print through putc.
        .section .text
# puts: a0 = address of a NUL-terminated string
puts:   addi    sp, sp, -16
        sd      ra, 8(sp)
        sd      s5, 0(sp)
        mv      s5, a0
1:      lbu     a0, 0(s5)
        beqz    a0, 2f
        call    putc
        addi    s5, s5, 1
        j       1b
2:      ld      ra, 8(sp)
        ld      s5, 0(sp)
        addi    sp, sp, 16
        ret

# show: a0 = label, a1 = value; prints the label, the value in hex and a newline
show:   addi    sp, sp, -16
        sd      ra, 8(sp)
        sd      s5, 0(sp)
        mv      s5, a1
        call    puts
        mv      a0, s5
        li      a1, 1
        call    hex
        li      a0, 10
        call    putc
        ld      ra, 8(sp)
        ld      s5, 0(sp)
        addi    sp, sp, 16
        ret

# hex: a0 = value, a1 = smallest number of digits; prints 0x and the digits
hex:    addi    sp, sp, -32
        sd      ra, 16(sp)
        sd      a0, 8(sp)
        sd      a1, 0(sp)
        la      a0, m_0x
        call    puts
        ld      a0, 8(sp)
        ld      a1, 0(sp)
        call    hexd
        ld      ra, 16(sp)
        addi    sp, sp, 32
        ret

# hexd: a0 = value, a1 = smallest number of digits; prints the digits only
hexd:   addi    sp, sp, -48
        sd      ra, 40(sp)
        sd      s5, 32(sp)
        sd      s6, 24(sp)
        sd      s7, 16(sp)
        sd      s8, 8(sp)
        mv      s5, a0
        mv      s6, a1
        li      s7, 60              # shift of the top nibble
        li      s8, 0               # nothing printed yet
1:      srl     t0, s5, s7
        andi    t0, t0, 15
        srli    t1, s7, 2
        addi    t1, t1, 1           # digits from here to the end
        or      t2, t0, s8
        bnez    t2, 2f
        bgt     t1, s6, 3f          # a leading zero beyond the minimum
2:      li      s8, 1
        la      t2, m_digits
        add     t2, t2, t0
        lbu     a0, 0(t2)
        call    putc
3:      addi    s7, s7, -4
        bgez    s7, 1b
        ld      ra, 40(sp)
        ld      s5, 32(sp)
        ld      s6, 24(sp)
        ld      s7, 16(sp)
        ld      s8, 8(sp)
        addi    sp, sp, 48
        ret

# dec: a0 = signed value; prints it in decimal
dec:    addi    sp, sp, -48
        sd      ra, 40(sp)
        sd      s5, 32(sp)
        mv      s5, a0
        bgez    s5, 1f
        neg     s5, s5
        li      a0, 45              # minus sign
        call    putc
1:      addi    t3, sp, 31
        sb      zero, 0(t3)
2:      li      t0, 10
        remu    t1, s5, t0
        divu    s5, s5, t0
        addi    t1, t1, 48          # digit
        addi    t3, t3, -1
        sb      t1, 0(t3)
        bnez    s5, 2b
        mv      a0, t3
        call    puts
        ld      ra, 40(sp)
        ld      s5, 32(sp)
        addi    sp, sp, 48
        ret

        .section .rodata
m_0x:     .asciz "0x"
m_digits: .ascii "0123456789abcdef"
        .include "exit.S"

        .section .rodata
m_a0:      .asciz "a0 = "
m_a1:      .asciz "a1 = "
m_a2:      .asciz "a2 = "
m_colon:   .asciz ": "
m_magic:   .asciz "magic: "
m_version: .asciz "version: "
```

</details>

<Quiz id="q1" />

## Two ways into the kernel: -bios none and OpenSBI {#bios-none}

With `-bios none`, QEMU loads no firmware. It copies the ELF file named by `-kernel` to the addresses the file asks for, and the boot ROM jumps to 0x80000000 as above. Whatever is linked there runs first, in M-mode, and must do the firmware's work itself before a kernel can run in S-mode: [open a PMP entry](/riscv-pmp#open-entry), [delegate the kernel's traps](/riscv-privilege-levels#delegation), write 0 to `satp`, set `mstatus.MPP` to S, put the kernel's entry point in `mepc` and execute `mret`, as [entering S-mode](/riscv-supervisor-mode#enter-s) showed. Every bare-metal program in this series starts this way.

Without `-bios none`, QEMU uses `-bios default`, its bundled build of OpenSBI. QEMU then loads OpenSBI at 0x80000000 and then the kernel. An ELF kernel goes to the addresses it was linked for. A raw image, such as Linux's Image file, goes to the next 2 MiB boundary after the end of the firmware file, which is 0x80200000 for any OpenSBI build smaller than 2 MiB. Either way, QEMU writes the kernel's start address into `fw_dynamic_info`. The boot ROM still jumps to 0x80000000, where OpenSBI now runs. It reads `fw_dynamic_info` through `a2` to learn the next stage's address, here 0x80200000, and that it runs in S-mode, sets up PMP, delegation and the timer, and ends with an `mret` into the kernel. The kernel's first instruction runs in S-mode with:

- `a0` = the hart id, since S-mode cannot read `mhartid`;
- `a1` = the physical address of the device tree;
- `satp` = 0, so translation is off and the kernel builds its own page tables.

This is the standard RISC-V boot protocol, and Linux expects exactly that state at its entry point.

![Three columns of boxes, each a chain from top to bottom. Left, QEMU with -bios none: boot ROM at 0x1000 and the program's own start-up code at 0x80000000, both in machine mode, then an mret into the kernel in supervisor mode, inside the same image. Middle, QEMU's default: boot ROM at 0x1000 and OpenSBI at 0x80000000 in machine mode, then an mret into the kernel at 0x80200000 in supervisor mode. Right, a real board: mask ROM, SPL and OpenSBI in machine mode, then an mret into U-Boot, which loads the kernel, both in supervisor mode.](figures/boot-chains.svg)

*Figure 2. Three boot chains. Orange stages run in machine mode, blue stages in supervisor mode.*

Under `-bios none`, the image owns M-mode. After its start-up code executes `mret`, M-mode runs again only for an undelegated trap, and a kernel that delegates every trap it can and uses [Sstc](/riscv-timers-clint-and-sstc#sstc) for its timer may never return there. Under OpenSBI, the firmware stays resident in memory that [its PMP entries](/riscv-pmp#lock) hide from S-mode, owns M-mode for the life of the system, handles every trap that reaches M-mode, and offers services through `ecall`. A kernel written for this arrangement executes no M-mode instruction, so the same image runs on any board whose firmware speaks the same interface.

Starting with `-bios none` keeps the whole boot inside one program, which suits teaching kernels and labs. The price is portability: the image runs only where it can start in M-mode at a fixed address, in practice QEMU or a small microcontroller.

<Quiz id="q2" />

## Real boards: a chain of loaders {#real-boards}

On a real board, nothing has copied a kernel into RAM, since the kernel sits on an SD card, in flash or on the network, and the DRAM itself does not work at reset. Its controller must be configured and trained, with the timing calibrated, before the first load from DRAM can succeed. So a real board boots in stages, each small enough to run where the previous one can put it:

1. **Mask ROM**, also called the zeroth-stage boot loader (ZSBL). It is fixed in the chip. It reads boot-mode pins or fuses to choose a source, copies the next stage from SPI flash, an SD card or eMMC into a small on-chip SRAM, and jumps to it.
2. **SPL**, U-Boot's secondary program loader, or a vendor's first-stage boot loader (FSBL). It runs from the SRAM, brings up the DRAM controller, and loads the remaining stages into DRAM.
3. **OpenSBI**, in M-mode. It sets up PMP, delegation and the timer, keeps a slice of memory for itself, and enters the next stage in S-mode with `mret`.
4. **U-Boot proper**, in S-mode. A full boot loader with drivers for storage and network and a command line, it loads the kernel and a device tree and jumps to the kernel with the hart id in `a0` and the tree's address in `a1`.
5. **The kernel**, in S-mode.

The first three stages run in M-mode, and only OpenSBI stays after boot. On many boards SPL loads OpenSBI and U-Boot together as one image and starts OpenSBI, which then starts U-Boot. The device tree travels down the chain: an early stage provides it, OpenSBI edits it (marking its own memory as reserved, for example), and U-Boot passes it on.

Only one hart does the early work. OpenSBI lets the harts race for an atomic flag. The winner, which is not always hart 0, becomes the boot hart and runs the setup, while the others wait in M-mode. The kernel later starts each waiting hart with the HSM extension described [below](#sbi-extensions). A kernel must therefore not assume that it boots on hart 0.

## The Supervisor Binary Interface {#sbi}

A kernel in S-mode sometimes needs something that only M-mode can do. Without the Sstc extension, programming the timer means writing [`mtimecmp` in the CLINT](/riscv-timers-clint-and-sstc#relay), which firmware protects with PMP. Sending an interrupt to another hart means writing its [`msip` register](/riscv-timers-clint-and-sstc#msip), and powering off needs a device that differs from board to board.

The **Supervisor Binary Interface** (SBI) solves this the way system calls solve it for user programs. The firmware in M-mode implements a fixed set of services, and the kernel asks for one with `ecall`. An `ecall` in S-mode raises the exception "environment call from S-mode", cause 9, which firmware leaves undelegated, so it lands in the firmware's M-mode trap handler. This is the top rung of the [ecall ladder](/riscv-supervisor-mode#ecall-ladder). The SBI specification, published by RISC-V International, fixes the registers of every call:

- `a7` holds the **extension ID** (EID), which selects a group of related functions;
- `a6` holds the **function ID** (FID) within that extension;
- `a0` to `a5` hold up to six arguments;
- on return, `a0` holds an error code and `a1` a value;
- the firmware preserves every register other than `a0` and `a1`.

The last rule makes an SBI call cheaper to use than an ordinary function call, after which the caller must assume that every temporary register has changed.

![Three boxes from top to bottom. Top, the S-mode kernel before the call: a7 holds the extension ID, a6 the function ID, a0 to a5 the arguments. An arrow labelled ecall leads down to the M-mode firmware: mcause is 9, environment call from S-mode; it looks up a7, then a6, and does the work; it sets mepc to mepc plus 4 and executes mret. An arrow labelled mret leads to the bottom box, the S-mode kernel after the ecall: a0 holds the error, 0 for success, a1 holds the value, and all other registers are unchanged.](figures/sbi-call.svg)

*Figure 3. One SBI call. The firmware advances `mepc` past the `ecall`, so the kernel continues with the next instruction.*

The error code is 0 for success and negative otherwise. The first nine codes are:

| Code | Name | Meaning |
|---|---|---|
| 0 | `SBI_SUCCESS` | the call worked |
| -1 | `SBI_ERR_FAILED` | it failed for an unspecified reason |
| -2 | `SBI_ERR_NOT_SUPPORTED` | the extension or the function does not exist |
| -3 | `SBI_ERR_INVALID_PARAM` | an argument is invalid |
| -4 | `SBI_ERR_DENIED` | the request is refused |
| -5 | `SBI_ERR_INVALID_ADDRESS` | an address is invalid or not accessible |
| -6 | `SBI_ERR_ALREADY_AVAILABLE` | the resource is already available |
| -7 | `SBI_ERR_ALREADY_STARTED` | the hart is already started |
| -8 | `SBI_ERR_ALREADY_STOPPED` | the hart is already stopped |

The 3.0 specification continues the list down to -14 (`SBI_ERR_TIMEOUT` is -12, for example). A call with an unknown EID or FID must return -2, and after any error the value in `a1` is unspecified unless the function says otherwise. A kernel therefore tests `error < 0` before it looks at the value, and treats codes it does not know as failures.

In C, a kernel wraps the `ecall` in one small function. GCC's local register variables pin each value to the register the SBI expects, and the result comes back as a pair of `long` values, which the RISC-V calling convention returns in `a0` and `a1`:

```c id="sbi-call"
struct sbiret { long error; long value; };

static struct sbiret sbi_call(long eid, long fid, long arg0, long arg1)
{
    register long a0 asm("a0") = arg0;
    register long a1 asm("a1") = arg1;
    register long a6 asm("a6") = fid;
    register long a7 asm("a7") = eid;
    asm volatile("ecall" : "+r"(a0), "+r"(a1) : "r"(a6), "r"(a7) : "memory");
    return (struct sbiret){ a0, a1 };
}
```

The `"+r"` constraints say that `a0` and `a1` are read and then overwritten. No other register is declared as changed, so the compiler may keep live values in `t0` or `a2` across the call, which is safe only because the SBI preserves them. Linux uses the same pattern with all six argument registers.

<Quiz id="q3" />

### A tiny firmware that speaks SBI {#mini-sbi}

An SBI implementation is a trap handler that dispatches on `a7` and `a6`, and the next program is a complete if tiny one. Its M-mode start-up code opens a PMP entry over all of memory, writes 0 to `satp`, sets `MPP` to S and executes `mret` into an S-mode payload. It leaves `a0` and `a1` alone, so the payload receives them as a kernel does from real firmware. Its trap handler implements three extensions: Base, the Debug Console (DBCN) for output, and System Reset (SRST) for powering off. The payload, written in C around the `sbi_call` function above, reaches the machine only through SBI calls.

```asm id="minisbi-trap"
m_trap: csrrw   sp, mscratch, sp    # sp = save area, mscratch = caller's sp
        sd      t0, 0(sp)
        sd      t1, 8(sp)
        csrr    t0, mcause
        li      t1, 9               # environment call from S-mode
        bne     t0, t1, m_bad
        li      t1, SBI_BASE
        beq     a7, t1, base
        li      t1, SBI_DBCN
        beq     a7, t1, dbcn
        li      t1, SBI_SRST
        beq     a7, t1, srst
nosup:  li      a0, -2              # SBI_ERR_NOT_SUPPORTED
        li      a1, 0
m_ret:  csrr    t0, mepc
        addi    t0, t0, 4           # resume after the ecall
        csrw    mepc, t0
        ld      t0, 0(sp)
        ld      t1, 8(sp)
        csrrw   sp, mscratch, sp
        mret
```

The handler needs two scratch registers, which the SBI promises to preserve, so it swaps `sp` with `mscratch` to reach a private save area and stores `t0` and `t1` there. Any trap other than cause 9 ends the program, and an unknown extension falls through to `nosup` and returns -2. `base` answers function 0 with the version 2.0, the oldest version that defines DBCN, encoded as 0x02000000 with the major number in bits 30:24 and the minor number in bits 23:0, and it answers function 3 with 1 or 0 for "this extension exists". `dbcn` writes the byte in `a0` to the UART, and `srst` powers the machine off.

The payload prints the hart id and the first four bytes at the address in `a1`, asks for the specification version, probes seven extensions, sets a timer, calls 0xabcde, an extension that nobody defines, and finally asks SRST to shut the machine down. Booted with `-bios none`, it prints:

```text id="minisbi-out"
hart 0, device tree magic d00dfeed
SBI specification 2.0
probe Base: 1
probe TIME: 0
probe IPI: 0
probe RFENCE: 0
probe HSM: 0
probe SRST: 1
probe DBCN: 1
set_timer: error -2
EID 0xabcde: error -2
shutting down through SRST
```

<details><summary>Full program</summary>

The firmware:

```asm id="minisbi-full"
# minisbi.S: a tiny M-mode firmware that speaks three SBI extensions.
#define EID(a, b, c, d) (((a) << 24) | ((b) << 16) | ((c) << 8) | (d))
#define SBI_BASE 0x10
#define SBI_SRST EID(0x53, 0x52, 0x53, 0x54)     /* S R S T */
#define SBI_DBCN EID(0x44, 0x42, 0x43, 0x4E)     /* D B C N */
        .section .text.init
        .globl  _start
_start: csrr    t0, mhartid
        bnez    t0, park            # only hart 0 boots
        la      t0, m_save
        csrw    mscratch, t0        # a save area for the trap handler
        la      t0, m_trap
        csrw    mtvec, t0
        csrw    medeleg, zero       # every ecall from S-mode comes here
        csrw    mideleg, zero
        li      t0, -1
        srli    t0, t0, 10
        csrw    pmpaddr0, t0        # TOR over all of memory
        li      t0, 0xf
        csrw    pmpcfg0, t0         # R, W, X for S-mode and U-mode
        csrw    satp, zero          # S-mode starts with translation off
        li      t0, 3 << 11
        csrc    mstatus, t0
        li      t0, 1 << 11
        csrs    mstatus, t0         # MPP = S
        la      t0, s_entry
        csrw    mepc, t0            # the payload's entry point
        mret                        # a0 = hart id, a1 = device tree, untouched
park:   wfi
        j       park

# The SBI: a7 = extension, a6 = function; a0 and a1 carry the results.
        .balign 4
m_trap: csrrw   sp, mscratch, sp    # sp = save area, mscratch = caller's sp
        sd      t0, 0(sp)
        sd      t1, 8(sp)
        csrr    t0, mcause
        li      t1, 9               # environment call from S-mode
        bne     t0, t1, m_bad
        li      t1, SBI_BASE
        beq     a7, t1, base
        li      t1, SBI_DBCN
        beq     a7, t1, dbcn
        li      t1, SBI_SRST
        beq     a7, t1, srst
nosup:  li      a0, -2              # SBI_ERR_NOT_SUPPORTED
        li      a1, 0
m_ret:  csrr    t0, mepc
        addi    t0, t0, 4           # resume after the ecall
        csrw    mepc, t0
        ld      t0, 0(sp)
        ld      t1, 8(sp)
        csrrw   sp, mscratch, sp
        mret

base:   bnez    a6, 1f              # FID 0: get_spec_version
        li      a0, 0
        li      a1, 0x02000000      # version 2.0
        j       m_ret
1:      li      t1, 3
        bne     a6, t1, nosup       # FID 3: probe_extension(a0)
        li      t1, SBI_BASE
        beq     a0, t1, yes
        li      t1, SBI_DBCN
        beq     a0, t1, yes
        li      t1, SBI_SRST
        beq     a0, t1, yes
        li      a0, 0
        li      a1, 0               # not implemented here
        j       m_ret
yes:    li      a0, 0
        li      a1, 1
        j       m_ret

dbcn:   li      t1, 2
        bne     a6, t1, nosup       # FID 2: console_write_byte(a0)
        li      t0, 0x10000000
        sb      a0, 0(t0)           # the UART, which S-mode never touches
        li      a0, 0
        li      a1, 0
        j       m_ret

srst:   bnez    a6, nosup           # FID 0: system_reset
        j       pass                # power off through the test device

m_bad:  mv      a0, t0              # any other trap: exit with mcause
        j       fail

# pass: power off through the test device; fail: the same, with an exit code
pass:   li      t0, 0x100000
        li      t1, 0x5555
        sw      t1, 0(t0)
1:      j       1b
fail:   li      t0, 0x100000
        slli    a0, a0, 16
        li      t1, 0x3333
        or      t1, t1, a0
        sw      t1, 0(t0)
2:      j       2b

        .section .bss
        .balign 16
m_save: .space  16
```

The payload, which the next section also starts under OpenSBI:

```c id="payload-full"
/* payload.c: an S-mode program that reaches the machine only through the SBI. */
#define EID(a, b, c, d) ((long)(a) << 24 | (b) << 16 | (c) << 8 | (d))
#define SBI_BASE 0x10
#define SBI_TIME EID('T', 'I', 'M', 'E')
#define SBI_IPI  EID(0, 's', 'P', 'I')
#define SBI_RFNC EID('R', 'F', 'N', 'C')
#define SBI_HSM  EID(0, 'H', 'S', 'M')
#define SBI_SRST EID('S', 'R', 'S', 'T')
#define SBI_DBCN EID('D', 'B', 'C', 'N')

struct sbiret { long error; long value; };

static struct sbiret sbi_call(long eid, long fid, long arg0, long arg1)
{
    register long a0 asm("a0") = arg0;
    register long a1 asm("a1") = arg1;
    register long a6 asm("a6") = fid;
    register long a7 asm("a7") = eid;
    asm volatile("ecall" : "+r"(a0), "+r"(a1) : "r"(a6), "r"(a7) : "memory");
    return (struct sbiret){ a0, a1 };
}

static void putch(char c)
{
    sbi_call(SBI_DBCN, 2, c, 0);            /* console_write_byte */
}

static void put(const char *s)
{
    while (*s)
        putch(*s++);
}

static void putnum(long v, unsigned base)
{
    char d[24];
    int n = 0;
    unsigned long u = v;
    if (base == 10 && v < 0) {
        putch('-');
        u = -(unsigned long)v;
    }
    do
        d[n++] = "0123456789abcdef"[u % base];
    while (u /= base);
    while (n > 0)
        putch(d[--n]);
}

static unsigned be32(const unsigned char *p)
{
    return (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

static const struct { long eid; const char *name; } ext[] = {
    { SBI_BASE, "Base" }, { SBI_TIME, "TIME" }, { SBI_IPI, "IPI" }, { SBI_RFNC, "RFENCE" },
    { SBI_HSM, "HSM" }, { SBI_SRST, "SRST" }, { SBI_DBCN, "DBCN" },
};

void s_main(long hartid, const unsigned char *dtb)
{
    put("hart ");
    putnum(hartid, 10);
    put(", device tree magic ");
    putnum(be32(dtb), 16);
    long v = sbi_call(SBI_BASE, 0, 0, 0).value;         /* get_spec_version */
    put("\nSBI specification ");
    putnum(v >> 24 & 0x7f, 10);
    putch('.');
    putnum(v & 0xffffff, 10);
    for (unsigned i = 0; i < sizeof ext / sizeof ext[0]; i++) {
        put("\nprobe ");
        put(ext[i].name);
        put(": ");
        putnum(sbi_call(SBI_BASE, 3, ext[i].eid, 0).value, 10);   /* probe_extension */
    }
    put("\nset_timer: error ");
    putnum(sbi_call(SBI_TIME, 0, -1, 0).error, 10);
    put("\nEID 0xabcde: error ");
    putnum(sbi_call(0xabcde, 0, 0, 0).error, 10);
    put("\nshutting down through SRST\n");
    sbi_call(SBI_SRST, 0, 0, 0);                        /* type 0 shutdown, reason 0 */
    for (;;)
        ;
}

/* The entry point: a stack, then C. a0 and a1 pass through to s_main. */
char s_stack[4096] __attribute__((aligned(16)));
asm(".pushsection .text.payload, \"ax\"\n"
    ".globl s_entry\n"
    "s_entry: la sp, s_stack + 4096\n"
    "         j  s_main\n"
    ".popsection\n");
```

</details>

The probes report what this firmware implements. The call to the timer extension, which this firmware lacks, returns -2, and so does the call to 0xabcde, the undefined extension. The payload handles both answers and carries on: a kernel can ask before it relies on an extension.

<Quiz id="q4" />

## The standard extensions {#sbi-extensions}

Since version 0.2 of the specification, an EID names a whole extension whose functions are told apart by the FID in `a6`, and the newer EIDs spell the extension's name in ASCII. The timer extension's EID is the four bytes of the letters T, I, M and E, which are `54`, `49`, `4D` and `45` in hex, read as one big-endian number. The payload's `EID` macro builds every ID this way. The extensions a kernel meets first:

| Extension | EID (hex) | Name in ASCII | Main functions (FID) |
|---|---|---|---|
| Base | `10` | | `get_spec_version` (0), `get_impl_id` (1), `get_impl_version` (2), `probe_extension` (3), `get_mvendorid` (4), `get_marchid` (5), `get_mimpid` (6) |
| Timer | `54494D45` | TIME | `set_timer` (0) |
| IPI | `735049` | sPI | `send_ipi` (0) |
| RFENCE | `52464E43` | RFNC | `remote_fence_i` (0), `remote_sfence_vma` (1), `remote_sfence_vma_asid` (2) |
| Hart state management | `48534D` | HSM | `hart_start` (0), `hart_stop` (1), `hart_get_status` (2), `hart_suspend` (3) |
| System reset | `53525354` | SRST | `system_reset` (0) |
| Debug console | `4442434E` | DBCN | `console_write` (0), `console_read` (1), `console_write_byte` (2) |

**Base** is the one extension every SBI implementation must provide, because it is how a kernel discovers the rest, and none of its functions may fail. `probe_extension` returns 0 in `a1` for an absent extension and a nonzero value, normally 1, for a present one. `get_impl_id` names the firmware: 0 is the Berkeley Boot Loader, 1 is OpenSBI, 3 is KVM and 4 is RustSBI.

**TIME** has one function, `set_timer`, whose argument is an absolute value of the `time` counter. The firmware arranges a supervisor timer interrupt at that time and clears any pending one. A kernel that wants no more ticks asks for the largest possible time, all ones, which is what the payload does with -1. On a hart with the [Sstc extension](/riscv-timers-clint-and-sstc#sstc), the kernel writes `stimecmp` directly and skips the call.

**IPI** sends a supervisor software interrupt to a set of harts. The set is a bit mask in `a0` and a base hart number in `a1`: bit $i$ of the mask stands for hart `base` + $i$, and a base of -1 means every hart. **RFENCE** asks other harts to execute `fence.i` or `sfence.vma`, which a hart can only execute for itself. A kernel that changes a page table used on several harts needs it to [flush their TLBs](/riscv-satp-tlb-and-page-faults#sfence-forms).

**HSM** starts and stops harts. `hart_start(hartid, start_addr, opaque)` makes a stopped hart enter S-mode at `start_addr` with `satp` = 0, `sstatus.SIE` = 0, its hart id in `a0` and `opaque` in `a1`. This is how a kernel under OpenSBI brings up every hart except the boot hart. **SRST**'s `system_reset` takes a reset type in `a0` (0 is shutdown, 1 a cold reboot, 2 a warm reboot) and a reason in `a1`, and does not return when it succeeds. **DBCN** is a console for early messages, written before the kernel has a UART driver.

Further extensions cover performance counters (PMU), system suspend (SUSP) and newer services such as supervisor software events. A hypervisor implements the same interface for its guests, as [the hypervisor chapters](/hypervisor-sbi-and-virtual-instructions) show.

The first interface, SBI 0.1, used single extension IDs from 0 to 8, one function each (0 was `set_timer`, 1 `console_putchar`, 8 `shutdown`), took no function ID and returned only `a0`. EIDs 0 to 15 stay reserved for these **legacy extensions**. They are deprecated in favour of TIME, IPI, RFENCE, SRST and DBCN; firmware may still accept them, and new kernels should not use them.

**Problem.** A kernel on four harts wants a software interrupt delivered to harts 1 and 2. Which values go into `a7`, `a6`, `a0` and `a1`?

> [!SOLUTION] Show solution
>
> 1. The IPI extension's EID goes into `a7`: 0x735049, the letters s, P and I.
> 2. `send_ipi` is function 0, so `a6` = 0.
> 3. With base 0 in `a1`, bit $i$ of the mask stands for hart $i$. Harts 1 and 2 are bits 1 and 2:
>
>    $$
>    2^1 + 2^2 = 6 = 110_2 .
>    $$
>
>    So `a0` = 6 and `a1` = 0.
> 4. An equivalent call shifts the window: with base 1 in `a1`, bit 0 stands for hart 1, and the mask becomes $2^0 + 2^1 = 3$.
> 5. After the `ecall`, `a0` = 0 means the interrupts were sent.

The payload from the previous section needs only a different link address to run under real firmware, QEMU's default OpenSBI.

> [!REALRUN] On a real machine
> The same payload, linked at 0x80200000 and started by OpenSBI 1.8 under QEMU 10.2 (lines of OpenSBI's banner selected):
>
> ```sh id="opensbi-cmd"
> qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default -kernel payload.elf \
>     -display none -serial stdio -monitor none -nic none
> ```
>
> ```text id="opensbi-out"
> OpenSBI v1.8
> Firmware Base               : 0x80000000
> Firmware Size               : 321 KB
> Runtime SBI Version         : 3.0
> Standard SBI Extensions     : ipi,pmu,srst,sse,hsm,rfnc,fwft,time,base,legacy,dbcn,dbtr
> Domain0 Region00            : 0x0000000080040000-0x000000008005ffff M: (F,R,W) S/U: ()
> Domain0 Region01            : 0x0000000080000000-0x000000008003ffff M: (F,R,X) S/U: ()
> Domain0 Region07            : 0x0000000000000000-0xffffffffffffffff M: () S/U: (R,W,X)
> Domain0 Next Address        : 0x0000000080200000
> Domain0 Next Arg1           : 0x0000000087e00000
> Domain0 Next Mode           : S-mode
> hart 0, device tree magic d00dfeed
> SBI specification 3.0
> probe Base: 1
> probe TIME: 1
> probe IPI: 1
> probe RFENCE: 1
> probe HSM: 1
> probe SRST: 1
> probe DBCN: 1
> set_timer: error 0
> EID 0xabcde: error -2
> shutting down through SRST
> ```
>
> The payload was linked at 0x80200000, so QEMU loaded it there. That is also where QEMU would put a raw image, at the first 2 MiB boundary after the firmware. OpenSBI reports that it will start the next stage there, in S-mode, with the device tree address as its second argument. It protects its own image, code in Region01 and data in Region00, with PMP regions that give S-mode nothing, and its last region gives S-mode everything else. The payload's answers change where the firmware differs: version 3.0, every probed extension present, and `set_timer` succeeding.

<Quiz id="q5" />

## Device trees {#device-tree}

A kernel needs to know where its RAM is, which devices exist at which addresses, and how their interrupts are wired. A PC learns this from ACPI tables. RISC-V and ARM systems usually describe the machine with a **device tree**: a tree of named nodes, each with properties, that the firmware passes to the kernel in `a1`. The source form (`.dts`) is text, and the compiled form (`.dtb`, a device tree blob) is the binary that sits in memory. The device tree compiler, `dtc`, translates between the two.

QEMU can write out the tree it builds instead of running, and `dtc` decompiles it:

```sh id="dumpdtb-cmd"
qemu-system-riscv64 -machine virt,dumpdtb=virt.dtb -m 128M -smp 1 -bios none -nic none
dtc -I dtb -O dts -o virt.dts virt.dtb
```

The full tree has 31 nodes, one for every device QEMU emulates and a few for the harts. Trimmed to the nodes this chapter needs, its top part reads:

```text id="dt-root"
/ {
	#address-cells = <0x02>;
	#size-cells = <0x02>;
	compatible = "riscv-virtio";
	model = "riscv-virtio,qemu";

	memory@80000000 {
		device_type = "memory";
		reg = <0x00 0x80000000 0x00 0x8000000>;
	};

	cpus {
		#address-cells = <0x01>;
		#size-cells = <0x00>;
		timebase-frequency = <0x989680>;
	};

	chosen {
		stdout-path = "/soc/serial@10000000";
	};
```

Each node has a name, often with a **unit address** after `@` that repeats the first address in its `reg`: `memory@80000000` names the RAM that starts at 0x80000000 in physical memory. The root node `/` sets two properties that its children rely on. `#address-cells` says how many 32-bit cells make up one address in a child's `reg`, and `#size-cells` how many make up one length. Both are 2 here, because RISC-V physical addresses can need more than 32 bits. When the properties are missing, a reader assumes 2 for `#address-cells` and 1 for `#size-cells`.

So the memory node's `reg` holds four cells, read in pairs:

$$
\begin{aligned}
\text{base} &= \texttt{0x00} \cdot 2^{32} + \texttt{0x80000000}\\
&= \texttt{0x80000000},\\
\text{size} &= \texttt{0x00} \cdot 2^{32} + \texttt{0x8000000}\\
&= 134217728 \text{ bytes}.
\end{aligned}
$$

That size is $2^{27}$ bytes, 128 MiB, exactly what `-m 128M` asked for. With `-m 256M` the second size cell would read `0x10000000`.

The `cpus` node carries `timebase-frequency`, the rate of the `time` counter: 0x989680 is 10000000, so the counter ticks at 10 MHz. Its `#address-cells` is 1 and `#size-cells` is 0, because a hart's `reg` is just its hart id. In the full tree each hart has a child node `cpu@0`, `cpu@1` and so on, which names its extensions (`riscv,isa-base` is `"rv64i"`, and `riscv,isa-extensions` lists the rest), its translation mode (`mmu-type`, Sv57 on QEMU) and a child `interrupt-controller` node for the hart's own interrupt inputs. The `chosen` node holds settings: `stdout-path` names the console, and `bootargs`, absent here, would carry a kernel command line.

### Devices, interrupts and phandles {#dt-devices}

The devices live under the `soc` node, the system bus. Its `ranges` property, empty here, says that addresses on this bus are the CPU's physical addresses unchanged. The UART and the PLIC:

```text id="dt-soc"
	soc {
		#address-cells = <0x02>;
		#size-cells = <0x02>;
		compatible = "simple-bus";
		ranges;

		serial@10000000 {
			interrupts = <0x0a>;
			interrupt-parent = <0x03>;
			reg = <0x00 0x10000000 0x00 0x100>;
			compatible = "ns16550a";
		};

		plic@c000000 {
			phandle = <0x03>;
			riscv,ndev = <0x5f>;
			reg = <0x00 0xc000000 0x00 0x600000>;
			interrupts-extended = <0x02 0x0b 0x02 0x09>;
			interrupt-controller;
			compatible = "sifive,plic-1.0.0", "riscv,plic0";
			#address-cells = <0x00>;
			#interrupt-cells = <0x01>;
		};
	};
```

Three properties make a device usable:

- **`reg`** gives the device's registers: the UART's 0x100 bytes start at 0x10000000, and the PLIC's 0x600000 bytes start at 0xc000000 on the same bus.
- **`compatible`** lists, from most to least specific, the programming models the device follows. An operating system keeps a table of the strings its drivers understand and binds the first match. `ns16550a` is the classic PC serial chip that QEMU emulates; the PLIC lists a SiFive-specific name first and the generic `riscv,plic0` second, so a driver that knows only the generic model still finds it.
- **`interrupts`** with **`interrupt-parent`** says where the device's interrupt line goes. The parent is given as a **phandle**, a number that another node declares as its own `phandle` property. The UART's parent is 3, the node whose `phandle` is 3, which is the PLIC, and its line is source 0x0a, which is 10, on that PLIC.

The PLIC in turn says, in `interrupts-extended`, that it drives two interrupt inputs of the hart's own interrupt controller, the node with phandle 2: number 11, the machine external interrupt, and number 9, the supervisor external interrupt. These are hart 0's M-mode and S-mode [PLIC contexts](/riscv-plic#sources-contexts), in that order, and `riscv,ndev` = 0x5f says the PLIC has 95 sources.

![A tree drawn as an indented outline. The root node has #address-cells 2 and #size-cells 2. Its children are memory@80000000, with base 0x80000000 and size 128 MiB; cpus, with timebase-frequency 10 MHz; chosen, with stdout-path naming the serial port; and soc, the devices on the system bus. Under soc are serial@10000000, with interrupts 10 and interrupt-parent 3, and plic@c000000, with phandle 3, an interrupt controller. A dashed arrow from the serial node to the plic node shows the phandle reference.](figures/dt-tree.svg)

*Figure 4. Part of QEMU's device tree. The dashed arrow is the phandle that routes the UART's interrupt to the PLIC.*

<Quiz id="q6" />

### Inside the blob {#dtb-format}

The kernel receives the binary form, a flattened tree that can be walked in place without allocating memory. It has four parts:

1. A **header** of ten 32-bit fields, 40 bytes: the magic number d00dfeed, the total size, the offsets of the other three parts, the format version (17) and the oldest version it is compatible with (16), the boot hart's id, and the sizes of the strings and structure blocks.
2. A **memory reservation block**: pairs of 64-bit address and size naming memory the kernel must not use, ended by a pair of zeros.
3. A **structure block**: a stream of 32-bit tokens. `FDT_BEGIN_NODE` (1) is followed by the node's name, `FDT_PROP` (3) by the value's length, the offset of the property's name in the strings block, and the value itself. `FDT_END_NODE` (2) closes a node, `FDT_NOP` (4) is padding, and `FDT_END` (9) ends the block. Names and values are padded to a multiple of 4 bytes, so every token is aligned.
4. A **strings block** with each property name once, so that a name such as `reg`, used by many nodes, is stored a single time.

Every number in the blob is big-endian, while RISC-V is little-endian. A kernel that read the magic number with one 32-bit load would get `edfe0dd0`, with the bytes reversed, so the programs in this chapter assemble each field byte by byte.

![The parts of a device tree blob from top to bottom. A header of ten big-endian 32-bit fields: magic d00dfeed at offset 0, totalsize at 4, off_dt_struct at 8, off_dt_strings at 12, off_mem_rsvmap at 16, version 17 at 20, last_comp_version 16 at 24, boot_cpuid_phys at 28, size_dt_strings at 32 and size_dt_struct at 36. Then the memory reservation block of address and size pairs, ended by 0 and 0. Then the structure block, a stream of tokens for the memory node: 1 BEGIN_NODE, 3 PROP device_type, 3 PROP reg, 2 END_NODE, and 9 END after the last node. Last, the strings block with the property names; a dashed arrow from a PROP token to it marks the name offset.](figures/dtb-layout.svg)

*Figure 5. A device tree blob, with the tokens of the memory node in the structure block.*

A kernel's first look at the tree fits in one loop. This one starts at the structure block, prints every node name indented by its depth, and decodes every `reg` of four cells as a 64-bit base and size. Here `b` is the blob, `p` an offset into it that starts at the structure block, `strings` the offset of the strings block, and `be32(off)` reads the big-endian 32-bit cell at `off`:

```c id="fdtwalk-core"
    for (unsigned long long tok; (tok = be32(p)) != 9; ) {   /* 9 is FDT_END */
        p += 4;
        if (tok == 1) {                               /* FDT_BEGIN_NODE: the name */
            const char *name = (const char *)b + p;
            printf("%*s%s\n", 2 * depth++, "", *name ? name : "/");
            p += (strlen(name) + 4) & ~3UL;           /* name, NUL, padding */
        } else if (tok == 3) {                        /* FDT_PROP: len, nameoff, value */
            unsigned long len = be32(p);
            if (len == 16 && strcmp((const char *)b + strings + be32(p + 4), "reg") == 0)
                printf("%*sreg: base %#llx, size %#llx\n", 2 * depth, "",
                       be32(p + 8) << 32 | be32(p + 12), be32(p + 16) << 32 | be32(p + 20));
            p += 8 + ((len + 3) & ~3UL);
        } else if (tok == 2) {                        /* FDT_END_NODE */
            depth--;
        }                                             /* 4 is FDT_NOP: skip it */
    }
```

The root's name is empty, so the loop prints `/` for it. A name of $n$ characters plus its terminating NUL is rounded up to a multiple of 4 by `(n + 4) & ~3`, and a value of `len` bytes by `(len + 3) & ~3`. Fed a copy of QEMU's blob on standard input (`./fdtwalk < virt.dtb`), with the other nodes deleted by `fdtput -r`, a tool that comes with `dtc`, it prints:

```text id="fdtwalk-out"
magic d00dfeed, version 17
/
  memory@80000000
    reg: base 0x80000000, size 0x8000000
  cpus
  chosen
  soc
    serial@10000000
      reg: base 0x10000000, size 0x100
    plic@c000000
      reg: base 0xc000000, size 0x600000
```

<details><summary>Full program</summary>

```c id="fdtwalk-full"
/* fdtwalk.c: walk a device tree blob read from stdin; print each node and its reg */
#include <stdio.h>
#include <string.h>

static unsigned char b[1 << 20];

static unsigned long long be32(unsigned long off)    /* a big-endian 32-bit cell */
{
    return (unsigned long long)b[off] << 24 | b[off + 1] << 16 | b[off + 2] << 8 | b[off + 3];
}

int main(void)
{
    if (fread(b, 1, sizeof b, stdin) < 40 || be32(0) != 0xd00dfeedu)
        return 1;
    printf("magic %llx, version %llu\n", be32(0), be32(20));
    unsigned long p = be32(8), strings = be32(12);    /* off_dt_struct, off_dt_strings */
    int depth = 0;
    for (unsigned long long tok; (tok = be32(p)) != 9; ) {   /* 9 is FDT_END */
        p += 4;
        if (tok == 1) {                               /* FDT_BEGIN_NODE: the name */
            const char *name = (const char *)b + p;
            printf("%*s%s\n", 2 * depth++, "", *name ? name : "/");
            p += (strlen(name) + 4) & ~3UL;           /* name, NUL, padding */
        } else if (tok == 3) {                        /* FDT_PROP: len, nameoff, value */
            unsigned long len = be32(p);
            if (len == 16 && strcmp((const char *)b + strings + be32(p + 4), "reg") == 0)
                printf("%*sreg: base %#llx, size %#llx\n", 2 * depth, "",
                       be32(p + 8) << 32 | be32(p + 12), be32(p + 16) << 32 | be32(p + 20));
            p += 8 + ((len + 3) & ~3UL);
        } else if (tok == 2) {                        /* FDT_END_NODE */
            depth--;
        }                                             /* 4 is FDT_NOP: skip it */
    }
    return 0;
}
```

</details>

## Hard-coding versus reading the device tree {#hardcode}

A kernel can copy its machine's values from the tree into its source once, or read the tree at every boot. For QEMU's `virt` machine with 128 MiB, a kernel that hard-codes its machine needs these constants:

| Constant | Value | Where the device tree says it |
|---|---|---|
| UART base | 0x10000000 | `reg` of `serial@10000000` |
| UART interrupt source | 10 | `interrupts` of `serial@10000000` |
| PLIC base | 0xc000000 | `reg` of `plic@c000000` |
| start of RAM | 0x80000000 | first address in `reg` of `memory@80000000` |
| end of RAM | start + 128 MiB | the size in the same `reg` |
| timer ticks per 0.1 s | 1000000 | `timebase-frequency` of `cpus`, 10 MHz |

Hard-coding needs no parser and suits teaching kernels and firmware for one board. The cost shows when the machine changes. Started with `-m 256M`, such a kernel still stops at 128 MiB and leaves half the RAM unused. Started with less than 128 MiB, it hands out pages beyond the end of RAM, and the first access to one of them fails. On another board every constant is wrong.

Reading the tree turns those constants into lookups. Linux finds the memory nodes before it sets up its page allocator, reads `timebase-frequency` for its clock, and matches each device node's `compatible` against its drivers' tables, so the matching driver receives the node's `reg` and `interrupts`. One kernel image then runs on many boards. The costs are a parser (Linux and U-Boot share `libfdt`) and a few early steps that run before the kernel knows where its console is, which is one use of DBCN.

The same reasoning answers a classic interview question: what must change before a kernel written for `-bios none` boots under OpenSBI?

1. **The load address.** OpenSBI occupies the bottom of RAM, so the kernel must be linked at 0x80200000, and any constant that assumes the kernel starts at 0x80000000 must move with it.
2. **No M-mode instructions.** The kernel now starts in S-mode, so its first read of `mhartid` raises an illegal-instruction exception. The hart id must come from `a0`.
3. **No M-mode set-up.** The PMP entry, the delegation, `mepc`, `MPP` and the `mret` are the firmware's job now, so the kernel's entry code jumps straight to its S-mode `main` after setting up a stack.
4. **The timer.** `stimecmp` works only if the firmware enabled Sstc for S-mode. OpenSBI does when the hart has Sstc; on a hart without it, the kernel calls the TIME extension's `set_timer` instead.
5. **The other harts.** Only the boot hart reaches the kernel, and it need not be hart 0. The kernel must accept any boot hart and start the others with `hart_start`.

<Quiz id="q7" />

> [!DEEPER] Going deeper
> - QEMU fills the `fw_dynamic_info` record with a magic value, a version, the next stage's address and mode, and the boot hart. OpenSBI can be built three ways: `fw_dynamic` reads this record (QEMU's default), `fw_jump` jumps to an address fixed when the firmware is built, and `fw_payload` carries the kernel or U-Boot inside the firmware image.
> - OpenSBI's [PMP regions](/riscv-pmp#check) in the run above rely on the rule that the lowest-numbered matching entry decides. Region00 and Region01 cover the firmware's data and code with no permissions for S and U, and Region07 covers everything with R, W and X for S and U, so the firmware's regions win over the catch-all.
> - Server-class RISC-V systems can boot through UEFI firmware and describe their hardware with ACPI tables, as PCs do. The SBI stays underneath in both cases.
> - Linux can print through the SBI before its own UART driver is ready (the `earlycon=sbi` boot option), and it uses DBCN for this when the firmware has it.
> - A real kernel's parser does the same walk as `fdtwalk.c` with more care: it checks `totalsize` and every offset against the blob's bounds, reads `#address-cells` and `#size-cells` from each parent instead of assuming 2, and keeps the reserved ranges out of its free memory.
> - xv6, the MIT teaching kernel, takes the `-bios none` route: its M-mode start-up function does the work of the tiny firmware above, and a header file hard-codes the `virt` addresses from the table.

## A board with RAM at 0x40000000 {#exercise}

Porting a hard-coded kernel to a new board starts with reading the board's device tree. Suppose the root node has `#address-cells = <2>` and `#size-cells = <2>`, and the tree contains:

- `memory@40000000` with `reg = <0x0 0x40000000 0x1 0x0>`;
- `cpus` with `timebase-frequency = <0x3d0900>`.

Where does RAM start and end, and how many timer ticks make one 0.1-second scheduling tick on this board?

> [!SOLUTION] Show solution
>
> 1. With two address cells, the base is the first pair: $\texttt{0x0} \cdot 2^{32} + \texttt{0x40000000} = \texttt{0x40000000}$.
> 2. With two size cells, the size is the second pair:
>
>    $$
>    \begin{aligned}
>    \text{size} &= \texttt{0x1} \cdot 2^{32} + \texttt{0x0}\\
>    &= 2^{32} \text{ bytes} = 4 \text{ GiB}.
>    \end{aligned}
>    $$
>
> 3. RAM therefore ends at $\texttt{0x40000000} + 2^{32} = \texttt{0x140000000}$. The kernel's start of RAM becomes 0x40000000, and so does its link address, or 0x40200000 if OpenSBI runs first and the kernel follows it at the next 2 MiB boundary, as on QEMU. Its end of RAM becomes 0x140000000, one past the last byte.
> 4. The timebase is 0x3d0900 = 4000000, so the counter runs at 4 MHz. One tick of 0.1 s is
>
>    $$
>    4000000 \times 0.1 = 400000
>    $$
>
>    counter units. The interval of 1000000 that suits QEMU would give a tick of $1000000 / 4000000 = 0.25$ s here, two and a half times too long.

The [first bare-metal labs](/riscv-bare-metal-labs-1) put this boot path to work: programs that start at 0x80000000 exactly as the ones here do, print through the UART, and take their first traps.

<Quiz id="q8" />
