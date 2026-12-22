---
title: "From QEMU to a Real Board: Porting xv6 to RISC-V Hardware"
slug: "xv6-on-real-hardware"
date: "2026-12-22"
updated: "2026-12-22"
description: "What changes when xv6 leaves QEMU for a RISC-V board such as the VisionFive 2: the memory map, the disk, the UART, the PLIC's context numbers, the timer without Sstc, the start under OpenSBI, page-table A and D bits without Svadu, reading the device tree, and debugging over a serial line and JTAG."
tags: [xv6, risc-v, porting, device-tree, uart, plic, opensbi, u-boot, jtag, openocd]
series: "xv6"
series_order: 38
teaches: [xv6-port-platform-differences, xv6-port-boards, xv6-port-uart-variants, xv6-port-boot-under-opensbi, xv6-port-timer-and-ad-bits, xv6-port-device-tree, xv6-port-jtag-debugging]
mentions: [bios-none-vs-opensbi, riscv-boot-chain, sbi-calling-convention, sbi-extensions, device-tree-basics, sstc-stimecmp, pte-a-d-bits]
prerequisites: [xv6-labs-virtual-memory, riscv-boot-sbi-and-device-trees, xv6-boot-entry-and-start]
merged_from: []
---

Every chapter so far ran xv6 on QEMU's `virt` machine, a RISC-V computer that exists only in software and was built to be easy to program: RAM at 0x80000000, a 16550 serial port, a virtio disk, a timer that supervisor mode programs directly, and no firmware unless you ask for one. A board you can hold implements the same instruction set and the same privileged architecture, but much of what surrounds the processor is different. This chapter takes those differences in the order a port meets them, with the StarFive VisionFive 2 as the running example, and says for each what xv6 must change.

The board facts come from each board's published device tree, its firmware documentation and its manuals, listed under [Sources](#sources). The board commands are shown as their documentation gives them; they were not run on a board for this chapter. The two kernel experiments run on QEMU.

**Prerequisites:** [xv6's machine-mode start](/xv6-boot-entry-and-start), [the boot chain of a real board](/riscv-boot-sbi-and-device-trees#real-boards) with OpenSBI and U-Boot, [the console driver](/xv6-console-and-uart) and [PLIC contexts](/riscv-plic#sources-contexts).

## What a platform port changes {#platform}

A port of xv6 is a platform port. Traps save the same CSRs on QEMU and on silicon, Sv39 page tables have the same format, and `amoswap`, `ecall`, `sret` and `sfence.vma` do the same things. What changes is what the specifications leave to the platform: where RAM and the devices sit, which UART and interrupt controller are wired in, how fast the `time` counter runs, what runs before the kernel, and which optional extensions the harts implement.

The last item matters more than it looks. The xv6 of this series relies on two extensions that QEMU provides. Sstc lets supervisor mode program its own timer through `stimecmp`, and Svadu makes the hardware set the accessed and dirty bits of page-table entries. None of the boards in the next section has either.

Figure 1 shows where the platform knowledge sits. The process code, the scheduler and `swtch`, the locks, the trap and system-call paths, the file system above the disk driver and every user program are pure software or pure architecture, and they compile and run unchanged. The rest lives in a few places: the addresses in [memlayout.h](xv6:kernel/memlayout.h) and the load address in `kernel.ld`; the machine-mode start in `entry.S` and [`start()`](xv6:kernel/start.c#start); the drivers in `uart.c`, `plic.c` and `virtio_disk.c`; `main()`'s use of hart 0; the timer in [`clockintr()`](xv6:kernel/trap.c#clockintr); `kinit()`, which must leave the device tree and the disk image out of the free list; and `mappages()`, which has to take over the A and D bits.

![Two columns of xv6 source files. The left column, unchanged on a board, lists proc.c, spinlock.c and sleeplock.c, trampoline.S and swtch.S, syscall.c and sysproc.c, bio.c, log.c and fs.c, file.c and sysfile.c, pipe.c and exec.c, and every program in user. The right column, files a port changes, lists memlayout.h and kernel.ld for addresses, entry.S and start.c for the S-mode entry, uart.c for the console UART, plic.c for the context numbers, virtio_disk.c because there is no virtio disk, main.c because there may be no hart 0, clockintr() in trap.c for the interval and the SBI timer, kinit() in kalloc.c, which skips the device tree's and the RAM disk's pages, and mappages() in vm.c for the A and D bits.](figures/porting-map.svg)

*Figure 1. Where xv6's platform knowledge lives. Everything in the left column runs unchanged on a board.*

<Quiz id="q1" />

## Boards to port to {#boards}

The table lists boards a port can target, with the facts that matter for xv6, read from each board's device tree. "Kernel harts" are the hart IDs that have an MMU and supervisor mode, and a UART node's name ends in the address of its registers.

| Board (SoC) | Kernel harts | RAM at | UART node | PLIC at | `time` |
|---|---|---|---|---|---|
| QEMU `virt` | 0 to n−1 | 0x80000000 | `serial@10000000` | 0xc000000 | 10 MHz |
| VisionFive 2 (JH7110) | 1 to 4 | 0x40000000 | `serial@10000000` | 0xc000000 | 4 MHz |
| HiFive Unmatched (FU740) | 1 to 4 | 0x80000000 | `serial@10010000` | 0xc000000 | 1 MHz |
| Lichee RV (Allwinner D1) | 0 | 0x40000000 | `serial@2500000` | 0x10000000 | 24 MHz |
| Milk-V Duo (CV1800B) | 0 | 0x80000000 | `serial@4140000` | 0x70000000 | 25 MHz |

The JH7110 and the FU740 pair four SiFive U74 application cores, hart IDs 1 to 4, with a fifth core, hart 0, a small S7 monitor core that implements RV64IMAC without an MMU or supervisor mode. On these chips there is no hart 0 for xv6. The D1 and the CV1800B give the kernel one T-Head C906 core. The extension lists in the four chips' device trees name neither Sstc nor Svadu for any hart.

The VisionFive 2 is the practical target: four application harts for xv6's multicore code, up to 8 GiB of RAM, and good upstream documentation. The Milk-V Mars, its compute-module sibling the Mars CM, and the Pine64 Star64 use the same SoC, so a port to one runs on the others with that board's device tree. The HiFive Unmatched, from SiFive itself, has the same U74 cores, 16 GiB of RAM and SiFive's own UART. The two C906 boards are inexpensive but leave the multicore code idle. The Duo has 64 MiB of RAM, half of what xv6 assumes, and the D1 puts its PLIC at 0x10000000, where QEMU puts the UART, so a port that kept QEMU's `UART0` would write its first characters into interrupt-controller registers.

## RAM and the load address {#memory-map}

xv6 expects RAM from `KERNBASE` to `PHYSTOP`:

```c id="memlayout-ram-up"
// the kernel expects there to be RAM
// for use by the kernel and user pages
// from physical address 0x80000000 to PHYSTOP.
#define KERNBASE 0x80000000L
#define PHYSTOP  (KERNBASE + 128 * 1024 * 1024)
```

Lines: [`kernel/memlayout.h` lines 40-44](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/memlayout.h#L40-L44). The linker script puts `_entry` at the same address, in [line 10 of kernel.ld](xv6:kernel/kernel.ld#L10).

On the VisionFive 2, RAM starts at 0x40000000, and its bottom already belongs to OpenSBI, which stays resident in machine mode after boot and guards its memory with [PMP](/riscv-pmp#check). OpenSBI's boot banner, shown [below](#boot), puts the firmware at 0x40000000 and the next stage at 0x40200000, 2 MiB higher, and U-Boot's default environment on this board loads kernels at the same address, `kernel_addr_r`. A port links xv6 at 0x40200000 and sets `KERNBASE` to match, because [`kvmmake()`](xv6:kernel/vm.c#kvmmake) maps the kernel text from `KERNBASE` to `etext` as read-and-execute and [`kinit()`](xv6:kernel/kalloc.c#kinit) frees every page from `end` to `PHYSTOP`. With `KERNBASE` = 0x40200000 the unchanged formula gives `PHYSTOP` = 0x48200000, well inside a 4 GiB board, whose RAM ends at 0x140000000 (one past its last byte). On the Milk-V Duo, whose 64 MiB end at 0x84000000, even QEMU's own `PHYSTOP` of 0x88000000 lies past the end of RAM, so `PHYSTOP` must come down to 0x84000000 there.

The pages above the kernel are not all empty when xv6 starts (Figure 2). U-Boot loads the board's device tree at `fdt_addr_r`, 0x46000000 by default on this board, inside the range `kinit()` frees, and [`kfree()`](/xv6-kalloc#kfree) fills every page it frees with junk. A kernel that wants to read the tree must therefore read it before `kinit()` runs, or keep its pages out of the free list. The address that counts is the one U-Boot passes in `a1`, and the tree's header gives its length in `totalsize`. The tree's `/reserved-memory` node lists more ranges to leave alone; OpenSBI adds one for its own memory.

![A schematic vertical strip of physical memory from 0x40000000 to 0x48200000 on a VisionFive 2. At the bottom, the first 384 KiB from 0x40000000 hold OpenSBI, resident in M-mode and guarded by PMP. A gap up to 0x40200000 follows. Then the xv6 kernel image from 0x40200000, KERNBASE, up to end. Above it, the pages kinit() frees, up to PHYSTOP at 0x48200000 (the top of the strip). Inside that range, at 0x46000000, U-Boot's default address for the device tree, which the kernel must read or reserve first. RAM continues to 0x140000000 on a 4 GiB board.](figures/board-ram.svg)

*Figure 2. The bottom of RAM on a VisionFive 2 with xv6 loaded at 0x40200000 (not to scale).*

## The disk {#disk}

xv6's file system reaches its disk through one function, [`virtio_disk_rw()`](xv6:kernel/virtio_disk.c#virtio_disk_rw), and the only device behind it is [QEMU's virtio disk](/xv6-disk-request-end-to-end). No board has one. The VisionFive 2 has two SD/MMC controllers, one for its eMMC and one for the SD card slot, and a driver for either is a project of its own.

The usual first step is a RAM disk. U-Boot loads `fs.img` into RAM at an address the kernel knows, and the port replaces `virtio_disk_rw()` with a function that copies `BSIZE` bytes between the buffer and the image at offset `blockno * BSIZE`, with no descriptors, no interrupt and no sleep. `main()` stops calling `virtio_disk_init()`, and the PLIC code stops enabling the disk's interrupt. The image is `FSSIZE` = 2000 blocks of 1024 bytes, which is 2048000 bytes or 500 pages, and those pages must stay out of the free list like the device tree's. Writes reach only RAM and vanish at power-off, which is acceptable for a first port, and the log, the buffer cache and everything above them see no difference.

<Quiz id="q2" />

## The console UART {#uart}

The console is the first device a port brings up, because until it works the board shows nothing. xv6's driver reaches the 16550's registers through one macro:

```c id="uart-reg-up"
// the UART control registers are memory-mapped
// at address UART0. this macro returns the
// address of one of the registers.
#define Reg(reg) ((volatile unsigned char *)(UART0 + (reg)))

#define ReadReg(reg)     (*(Reg(reg)))
#define WriteReg(reg, v) (*(Reg(reg)) = (v))
```

Lines: [`kernel/uart.c` lines 14-20](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/uart.c#L14-L20).

Register `reg` is the byte at `UART0 + reg`, and each access is one byte wide. Boards use three families of UART (Figure 3).

1. **The 16550**, as QEMU emulates it: one-byte registers at consecutive addresses, with the [line status register](/xv6-console-and-uart#registers) at byte 5.
2. **The Synopsys DesignWare APB UART**, compatible string `snps,dw-apb-uart`, on the JH7110, the D1 and the CV1800B. It has the 16550's registers with the same meanings, each in its own 32-bit word. The device tree says so with two properties: `reg-shift = <2>` puts register `reg` at byte `reg << 2`, and `reg-io-width = <4>` requires 32-bit loads and stores. The line status register moves from byte 5 to byte $5 \times 4 = 20$, which is 0x14 in hex. A port changes `Reg()` to compute `UART0 + ((reg) << 2)` through a `volatile uint32 *` and keeps the rest of the driver.
3. **SiFive's own UART**, `sifive,uart0`, on the FU740, which shares nothing with the 16550. It has a transmit register `txdata` at 0x00, whose bit 31 reads 1 while the transmit FIFO is full, a receive register `rxdata` at 0x04, whose bit 31 reads 1 while nothing has arrived, `txctrl` and `rxctrl` at 0x08 and 0x0c, the interrupt registers `ie` and `ip` at 0x10 and 0x14, and the baud divisor `div` at 0x18, all of them 32-bit registers. A port to the Unmatched rewrites `uartinit()`, `uartwrite()`, `uartputc_sync()`, `uartgetc()` and `uartintr()` around these registers.

![Three register maps side by side, byte offsets growing downwards. The 16550 on QEMU: RHR and THR at 0x00, IER at 0x01, ISR and FCR at 0x02, LCR at 0x03, LSR at 0x05, one byte each. The DesignWare UART on the JH7110 with reg-shift 2: the same registers at 0x00, 0x04, 0x08, 0x0c and 0x14, one 32-bit word each, and, at 0x7c, USR, a status register the 16550 lacks. The SiFive UART on the FU740: txdata at 0x00, rxdata at 0x04, txctrl at 0x08, rxctrl at 0x0c, ie at 0x10, ip at 0x14 and div at 0x18, one 32-bit word each.](figures/uart-maps.svg)

*Figure 3. The console registers of the 16550, the DesignWare UART and the SiFive UART. The DesignWare UART is a 16550 spread out to one register per word.*

The baud rate needs a second look. [`uartinit()`](xv6:kernel/uart.c#uartinit) programs the divisor for a speed its comment calls 38.4K:

```c id="uart-baud-up"
  // special mode to set baud rate.
  WriteReg(LCR, LCR_BAUD_LATCH);

  // LSB for baud rate of 38.4K.
  WriteReg(0, 0x03);

  // MSB for baud rate of 38.4K.
  WriteReg(1, 0x00);
```

Lines: [`kernel/uart.c` lines 54-61](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/uart.c#L54-L61).

A 16550 sends $\text{clock} / (16 \times \text{divisor})$ bits per second. The comment assumes the classic 1.8432 MHz clock of PC serial ports, which gives $1843200 / (16 \times 3) = 38400$. QEMU ignores the divisor, so its value never mattered. The JH7110's UART runs from a 24 MHz clock, so the same divisor sends at $24000000 / (16 \times 3) = 500000$ bits per second, and a terminal set to the board's usual 115200 shows garbage. The divisor for 115200 is $24000000 / (16 \times 115200) \approx 13.02$, rounded to 13, which gives about 115385 bits per second, 0.16% fast and well within what a UART tolerates. The simplest port leaves the divisor alone, because the firmware has already set the line to 115200 bits per second, 8 data bits, no parity and 1 stop bit, the `serial0:115200n8` of the tree's `stdout-path`.

> [!DEEPER] Going deeper
> A DesignWare UART can be configured with a quirk that the 16550 lacks: while it is busy sending or receiving, it ignores writes to the line control register and to the divisor. Linux's driver for it reads a busy bit in an extra UART status register, register 0x1f, which with `reg-shift = <2>` sits at byte 0x7c, and waits before writing. A port that keeps `uartinit()`'s writes to `LCR` should let the transmitter drain first.

<Quiz id="q3" />

## Interrupts and the PLIC's contexts {#plic}

The PLIC's register layout is standard, and the JH7110's sits at 0xc000000 like QEMU's, so `plic.c` needs no new base address on this board. The trouble is in the context numbers that [xv6's PLIC code](/xv6-device-interrupts-and-kerneltrap#plic) uses. It computes the address of hart `hart`'s supervisor context with these macros:

```c id="plic-macros-up"
// qemu puts platform-level interrupt controller (PLIC) here.
#define PLIC                 0x0c000000L
#define PLIC_PRIORITY        (PLIC + 0x0)
#define PLIC_PENDING         (PLIC + 0x1000)
#define PLIC_SENABLE(hart)   (PLIC + 0x2080 + (hart) * 0x100)
#define PLIC_SPRIORITY(hart) (PLIC + 0x201000 + (hart) * 0x2000)
#define PLIC_SCLAIM(hart)    (PLIC + 0x201004 + (hart) * 0x2000)
```

Lines: [`kernel/memlayout.h` lines 32-38](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/memlayout.h#L32-L38).

A [context](/riscv-plic#sources-contexts) is one interrupt input of one hart in one privilege mode. Context $c$ has its enable bits at $\texttt{0x2000} + \texttt{0x80}\,c$ and its threshold register at $\texttt{0x200000} + \texttt{0x1000}\,c$, with the claim register 4 bytes higher. Reading the enable macro backwards,

$$
\begin{aligned}
&\texttt{0x2080} + \texttt{0x100}\,h\\
&\quad = \texttt{0x2000} + \texttt{0x80}\,(2h + 1),
\end{aligned}
$$

so xv6 assumes that hart $h$'s supervisor context is $2h + 1$. On QEMU that holds, because every hart has a machine-mode context followed by a supervisor one.

The device tree gives the real numbering in the PLIC's `interrupts-extended` property: one entry per context, in order, each naming a hart's interrupt controller and the interrupt it raises there, 11 for machine external and 9 for supervisor external. The JH7110's list starts with a single entry for hart 0, which has machine mode only, followed by a pair for each of harts 1 to 4. So the supervisor context of hart $h$ is $2h$, and there are 9 contexts, 0 to 8 (Figure 4). xv6's formula is wrong for every hart. For hart 1 it computes context 3, which is hart 2's machine-mode context, so [`plicinithart()`](xv6:kernel/plic.c#plicinithart) would enable the UART for the wrong hart and mode. For hart 4 it computes context 9, which does not exist. The right registers for hart 1 are the enables at 0x2100 and the claim register at 0x202004 above the PLIC base, and the FU740's manual lists exactly these offsets for its hart 1, whose PLIC is numbered the same way.

![Two rows of PLIC contexts. QEMU virt with four harts: contexts 0 to 7, alternating hart 0 M, hart 0 S, hart 1 M, hart 1 S and so on; xv6's formula 2h plus 1 names the S contexts 1, 3, 5 and 7 correctly. JH7110: context 0 is hart 0 M only, then hart 1 M at 1, hart 1 S at 2, hart 2 M at 3, hart 2 S at 4, up to hart 4 S at 8. For hart 1, xv6's formula gives context 3, hart 2's M-mode context, which is wrong; the correct context is 2h, which is 2.](figures/plic-contexts.svg)

*Figure 4. PLIC context numbers on QEMU and on the JH7110. On the JH7110 hart h's supervisor context is 2h.*

Interrupt numbers change too. The JH7110's UART is source 32, where QEMU's is 10. Each enable word covers 32 sources, so source 32 is bit 0 of the second word, 4 bytes above the context's enable base. `plicinithart()` writes `(1 << UART0_IRQ)` into the first word only, and shifting a 32-bit `int` by 32 is undefined behaviour in C. A port computes the word as `irq / 32` and the bit as `irq % 32`. [`plicinit()`](xv6:kernel/plic.c#plicinit) sets each source's priority at `PLIC + irq * 4`, which works for any source.

The CLINT, the other interrupt device on QEMU's map, belongs to OpenSBI on the board. Its PMP rules give supervisor mode no access to the CLINT's range, as the banner [below](#boot) shows, so the kernel reaches the timer and inter-processor interrupts only through SBI calls. xv6 already leaves the CLINT alone: `memlayout.h` defines `CLINT_BASE`, no code uses it, and xv6 sends [no inter-processor interrupts](/xv6-multicore#ipi).

<Quiz id="q4" />

## The timer without Sstc {#timer}

xv6 asks for each [timer interrupt](/xv6-device-interrupts-and-kerneltrap#clockintr) 1000000 ticks of the `time` counter ahead:

```c id="clockintr-up"
void
clockintr()
{
  if (cpuid() == 0) {
    acquire(&tickslock);
    ticks++;
    wakeup(&ticks);
    release(&tickslock);
  }

  // ask for the next timer interrupt. this also clears
  // the interrupt request. 1000000 is about a tenth
  // of a second.
  w_stimecmp(r_time() + 1000000);
}
```

Full function: [`clockintr()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L166-L180).

The comment's tenth of a second holds only for QEMU's 10 MHz counter. The rate is the `timebase-frequency` property of the tree's `cpus` node, and the same million ticks last $1000000 / 4000000 = 0.25$ s on the JH7110, a whole second at the FU740's 1 MHz, and $1000000 / 25000000 = 0.04$ s at the Duo's 25 MHz. A port sets the interval to a tenth of the timebase, 400000 on the VisionFive 2.

The function has two more problems on the board. First, `ticks` advances only on hart 0, which on the JH7110 never runs the kernel, so `ticks` would stay at 0 and every [`pause`](xv6:kernel/sysproc.c#sys_pause) would sleep forever. A port chooses its timekeeping hart at boot, the boot hart for instance. Second, `stimecmp` belongs to [Sstc](/riscv-timers-clint-and-sstc#sstc), which the U74 lacks, so `csrw stimecmp` is an illegal instruction there.

The replacement is the SBI's TIME extension: an `ecall` with the extension ID in `a7`, a number whose four bytes are the ASCII codes of the letters TIME, function 0 in `a6` and the absolute deadline in `a0`. OpenSBI then programs the CLINT's machine-mode comparator, and the call also clears the pending supervisor timer interrupt, as a write of `stimecmp` does. The port replaces the `stimecmp` write in `clockintr()` with this call, and makes the first request, which [`timerinit()`](xv6:kernel/start.c#timerinit) used to make from machine mode, with the same call in supervisor mode, for instance in `trapinithart()` next to the `sie` write that [moves there](#boot) from `start()`. Reading `time` keeps working under OpenSBI, which lets supervisor mode read the counter and emulates the read where a hart does not implement it.

## Starting under OpenSBI {#boot}

On QEMU with `-bios none` every hart starts in machine mode at 0x80000000, and `start()` sets machine mode up itself. On a board the [chain of loaders](/riscv-boot-sbi-and-device-trees#real-boards) runs first: the mask ROM, U-Boot's SPL, which starts the DRAM, OpenSBI in machine mode, and U-Boot proper in supervisor mode, which loads the kernel. On the VisionFive 2 the firmware stages live in the board's QSPI flash and the kernel can live on the SD card. The kernel starts in supervisor mode, on one hart, with the hart ID in `a0` and the device tree's address in `a1`.

> [!REALRUN] On a real machine
> U-Boot's documentation for JH7110 boards shows the banner OpenSBI prints on a Pine64 Star64, which has the VisionFive 2's SoC. Trimmed to the lines that matter for a port:
>
> ```text id="opensbi-banner"
> Platform HART Count         : 4
> Platform Timer Device       : aclint-mtimer @ 4000000Hz
> Firmware Base               : 0x40000000
> Domain0 Boot HART           : 4
> Domain0 Region01            : 0x0000000002000000-0x000000000200ffff M: (I,R,W) S/U: ()
> Domain0 Next Address        : 0x0000000040200000
> Domain0 Next Mode           : S-mode
> Boot HART Priv Version      : v1.11
> Boot HART ISA Extensions    : zihpm,sdtrig
> Boot HART Debug Triggers    : 8 triggers
> Boot HART MIDELEG           : 0x0000000000000222
> Boot HART MEDELEG           : 0x000000000000b109
> ```
>
> The boot hart is 4, the winner of a race between harts 1 to 4. Region01 is the CLINT, with no permissions for supervisor and user mode. Privileged version 1.11 predates Sstc and Svadu, and the extension line confirms that neither is present.

Figure 5 compares the two starts. Four parts of xv6's own boot break under the chain.

**`_entry` must change and `start()` must go.** The very first CSR access fails:

```asm id="entry-up"
        # sp = stack0 + ((hartid + 1) * 4096)
        la sp, stack0
        li a0, 1024*4
        csrr a1, mhartid
        addi a1, a1, 1
        mul a0, a0, a1
        add sp, sp, a0
        # jump to start() in start.c
        call start
```

Lines: [`kernel/entry.S` lines 11-19](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/entry.S#L11-L19).

Supervisor mode cannot read `mhartid`, so `csrr a1, mhartid` is an illegal instruction. Almost every line of `start()` touches a machine-mode CSR as well:

```c id="start-mmode-up"
  // delegate all interrupts and exceptions to supervisor mode.
  w_medeleg(0xffff);
  w_mideleg(0xffff);
  w_sie(r_sie() | SIE_SEIE | SIE_STIE);

  // configure Physical Memory Protection to give supervisor mode
  // access to all of physical memory.
  w_pmpaddr0(0x3fffffffffffffull);
  w_pmpcfg0(0xf);

  // enable hardware updates of page table A and D bits
  w_menvcfg(r_menvcfg() | MENVCFG_ADUE);
```

Lines: [`kernel/start.c` lines 30-41](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/start.c#L30-L41).

In supervisor mode every one of those writes except `sie` is an illegal instruction. On a version 1.11 hart, `menvcfg` does not exist even in machine mode, because the register arrived in version 1.12. The port's `_entry` computes the stack from `a0`, copies `a0` into [`tp`](/xv6-multicore#tp) for `cpuid()`, saves `a1` for the device-tree code, and calls `main()`, and the `sie` write moves into `trapinithart()`.

Delegation is now OpenSBI's decision, and it is narrower than xv6's 0xffff (every exception and interrupt below 16). The banner's `MEDELEG` of 0xb109 delegates exceptions 0, 3, 8, 12, 13 and 15, among them `ecall` from user mode and the three page faults, and its `MIDELEG` of 0x222 delegates the supervisor software, timer and external interrupts, 1, 5 and 9. Access faults (1, 5, 7), illegal instructions (2) and misaligned loads and stores (4, 6) trap to OpenSBI first, which emulates what it can and passes the rest to the kernel's `stvec`.

**Hart 0 does not boot.** `main()` lets the hart whose ID is 0 initialise the kernel while the others wait for [the `started` flag](/xv6-main-and-the-other-harts#started):

```c id="main-hart0-up"
// start() jumps here in supervisor mode on all CPUs.
void
main()
{
  if (cpuid() == 0) {
  // ...
    __atomic_store_n(&started, 1, __ATOMIC_RELEASE);
  } else {
    while (__atomic_load_n(&started, __ATOMIC_ACQUIRE) == 0)
      ;
```

Lines: [`kernel/main.c` lines 9-36](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/main.c#L9-L36).

On the JH7110 no hart passes the test, and the board hangs without printing a character. The port lets the first hart to arrive do the initialisation, decided by an atomic swap on a flag, and keeps the hardware hart IDs. They [index `stack0` and `cpus[]`](/xv6-multicore#harts), and with `NCPU` = 8 the IDs 1 to 4 fit.

**The other harts must be started.** Only the boot hart arrives. The others wait in OpenSBI until the kernel starts each one with the [HSM extension's](/riscv-boot-sbi-and-device-trees#sbi-extensions) `hart_start` (function 0 of the extension whose ID spells HSM in ASCII), giving an entry address and one argument. A started hart begins in supervisor mode with paging and interrupts off, its ID in `a0` and the argument in `a1`, so the same `_entry` serves it.

**The image.** U-Boot's `bootm` wants a header that says where to load the image and where to enter it. The kernel becomes a flat binary wrapped by U-Boot's `mkimage`. At the U-Boot prompt the image and the board's device tree are loaded from a FAT partition of the SD card, U-Boot's MMC device 1 on this board, and started:

```console
$ riscv64-unknown-elf-objcopy -O binary kernel/kernel kernel.bin
$ mkimage -A riscv -O linux -T kernel -C none \
    -a 0x40200000 -e 0x40200000 -d kernel.bin xv6.img
=> load mmc 1:1 ${kernel_addr_r} xv6.img
=> load mmc 1:1 ${fdt_addr_r} jh7110-starfive-visionfive-2-v1.3b.dtb
=> bootm ${kernel_addr_r} - ${fdt_addr_r}
```

The OS type `linux` selects the RISC-V Linux boot protocol, the hart ID in `a0` and the tree in `a1`, which is all xv6 needs.

![Top: QEMU with -bios none, where every hart starts in M-mode at 0x80000000 in _entry, runs start() and enters main() in S-mode with mret. Bottom: a timeline with five hart lanes of a VisionFive 2. The mask ROM and U-Boot SPL run in M-mode and start DRAM. OpenSBI runs in M-mode on harts 1 to 4, the harts race and hart 4 wins. U-Boot runs in S-mode on hart 4 while harts 1 to 3 wait in OpenSBI. xv6's _entry at 0x40200000 runs in S-mode on hart 4 with a0 equal to 4. xv6 then calls hart_start for harts 1, 2 and 3, which enter _entry in S-mode with their own hart ID in a0. Hart 0, the S7 core, stays unused.](figures/board-boot.svg)

*Figure 5. How the harts reach `main()` on QEMU and on a VisionFive 2. On the board only one hart arrives by itself, in supervisor mode, and the kernel starts the others.*

<Quiz id="q5" />

## Page-table A and D bits {#ad-bits}

The last assumption is invisible in xv6's code, because it is a missing line. Every Sv39 PTE has an accessed bit A (bit 6) and a dirty bit D (bit 7), and the [privileged specification](/riscv-sv39-page-tables#a-d-bits) lets a hart handle them in one of two ways. It can set them itself (Svadu, enabled by `menvcfg.ADUE`), or it can raise a page fault when it uses a PTE whose A bit is 0 or writes through one whose D bit is 0, and leave the update to software. xv6 never sets either bit; its `riscv.h` does not even name them:

```c id="pte-bits-up"
#define PTE_V (1L << 0) // valid
#define PTE_R (1L << 1)
#define PTE_W (1L << 2)
#define PTE_X (1L << 3)
#define PTE_U (1L << 4) // user can access
```

Lines: [`kernel/riscv.h` lines 395-399](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/riscv.h#L395-L399).

The two experiments below first name the bits in `riscv.h`, next to `PTE_U`: `#define PTE_A (1L << 6)` and `#define PTE_D (1L << 7)`.

On QEMU, [`start()` sets ADUE](/xv6-boot-entry-and-start#adue) and the hardware does the bookkeeping. The U74 takes the other path: the FU740 manual states that it never sets A or D and raises a page fault for a read of a page with A = 0 or a write to a page with D = 0. QEMU follows the same rule once ADUE is clear, so the U74's behaviour can be reproduced on the machine you already have:

```diff id="svade-diff"
-  // enable hardware updates of page table A and D bits
-  w_menvcfg(r_menvcfg() | MENVCFG_ADUE);
+  // no hardware updates of A and D bits, like a SiFive U74
+  w_menvcfg(r_menvcfg() & ~MENVCFG_ADUE);
```

With only this change, the kernel's next instruction fetch after `kvminithart()` turns paging on would fault before any trap handler is installed, and the hart would hang without a message, as a U74 would. To see a message instead, the same patch gives A and D to the kernel's own mappings in `kvmmap()` and to the trampoline and trapframe pages, and leaves user pages without them. The kernel then boots, and the first user instruction faults (the line `usertrap()` prints next, with `sepc` and `stval`, is left out):

```text id="svade-out"
xv6 kernel is booting

usertrap(): unexpected scause 0xc pid=1
panic: init exiting
```

Cause 12 (0xc) is an instruction page fault. init's first page is mapped, readable, executable and marked for user mode, but its A bit is 0. [`usertrap()`](xv6:kernel/trap.c#usertrap) hands only load and store page faults (13 and 15) to `vmfault()`, which maps only pages that are missing, so a fault on a mapped page with a clear A bit kills the process whatever its cause. Process 1 is init, and its exit is a kernel panic. The fix belongs in [`mappages()`](xv6:kernel/vm.c#mappages), which builds every leaf PTE in xv6: set both bits on every mapping it makes.

```diff id="adbits-diff"
-    *pte = PA2PTE(pa) | perm | PTE_V;
+    *pte = PA2PTE(pa) | perm | PTE_A | PTE_D | PTE_V;
```

With that line the same hart, which never sets A or D, runs the full regression suite. The transcript below leaves out the line for each test and the expected faults of the tests that probe bad addresses:

```text id="adbits-out"
$ usertests -q
usertests starting
ALL TESTS PASSED
```

Setting D on a read-only page costs nothing, because no write is ever allowed through it. The price of setting both bits up front is information. A kernel that wanted to know which pages were used or written, for page replacement for instance, would set the bits lazily in its fault handler instead.

<Quiz id="q6" />

## Reading the device tree {#fdt}

A port that copies one board's addresses into `memlayout.h` runs on that board. A kernel that reads the device tree at boot can find RAM, the console, the PLIC's contexts, the timebase and the harts' extensions on any board whose firmware passes a tree, which is how one Linux image runs on many boards. The [blob format and a first walk over it](/riscv-boot-sbi-and-device-trees#dtb-format) belong to the RISC-V course. What a port adds is the meaning of a handful of properties.

The program below walks a blob with the same loop and prints those properties. Its most interesting step is the PLIC. Each entry of `interrupts-extended` is a pair of cells, the phandle of a hart's interrupt controller and an interrupt number, so the program records which hart owns each phandle while it walks the `cpus` node, and at the end of the PLIC node turns the list into supervisor contexts:

```c id="fdt-end-node"
static void end_node(int depth)
{
  if (depth == 3 && hart >= 0) {
    if (mmu)
      printf("hart %d: MMU, sstc %s, svadu %s\n", hart,
             sstc ? "yes" : "no", svadu ? "yes" : "no");
    else
      printf("hart %d: no MMU\n", hart);
    hart = -1, mmu = sstc = svadu = 0;
  }
  if (strncmp(node, "serial@", 7) == 0)
    printf("%s: %s, shift %u, io-width %u, irq %u\n",
           node, compat, shift, width, irq);
  if (ndev > 0) {                     // a PLIC: one context per pair of cells
    printf("%s: %u sources, %u contexts\n", node, ndev, extlen / 8);
    for (uint32_t i = 0; i < extlen / 8; i++) {
      uint32_t ph = be32(ext + 8 * i), cause = be32(ext + 8 * i + 4);
      if (cause == 9)                 // 9: supervisor external interrupt
        printf("  context %u: hart %u, S-mode\n", i, ihart[ph % 64]);
    }
  }
}
```

<details><summary>Full program</summary>

```c id="fdt-full"
// fdtinfo.c: print what an xv6 port needs from a device tree blob.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int hart = -1, mmu, sstc, svadu;
static uint32_t ihart[64];          // phandle -> hart, for cpu interrupt controllers
static uint32_t shift, width, irq, ndev, extlen;
static const uint8_t *ext;
static char node[64], compat[64];

// every number in the blob is big-endian
static uint32_t be32(const uint8_t *b)
{
  return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
}

static uint64_t be64(const uint8_t *b)
{
  return (uint64_t)be32(b) << 32 | be32(b + 4);
}

// is word in the list of NUL-terminated strings v[0..len)?
static int has(const uint8_t *v, uint32_t len, const char *word)
{
  for (uint32_t i = 0; i < len; i += strlen((const char *)v + i) + 1)
    if (strcmp((const char *)v + i, word) == 0)
      return 1;
  return 0;
}

static void prop(int depth, const char *name, const uint8_t *v, uint32_t len)
{
  if (strncmp(node, "memory@", 7) == 0 && strcmp(name, "reg") == 0)
    printf("memory: base 0x%llx size 0x%llx\n",
           (unsigned long long)be64(v), (unsigned long long)be64(v + 8));
  else if (strcmp(name, "timebase-frequency") == 0)
    printf("timebase-frequency: %u\n", be32(v));
  else if (strncmp(node, "cpu@", 4) == 0 && strcmp(name, "reg") == 0)
    hart = (int)be32(v);
  else if (depth == 3 && strcmp(name, "mmu-type") == 0)
    mmu = 1;
  else if (depth == 3 && strcmp(name, "riscv,isa-extensions") == 0)
    sstc = has(v, len, "sstc"), svadu = has(v, len, "svadu");
  else if (depth == 4 && hart >= 0 && strcmp(name, "phandle") == 0)
    ihart[be32(v) % 64] = (uint32_t)hart;
  else if (strcmp(name, "compatible") == 0)
    snprintf(compat, sizeof compat, "%s", (const char *)v);
  else if (strcmp(name, "reg-shift") == 0)
    shift = be32(v);
  else if (strcmp(name, "reg-io-width") == 0)
    width = be32(v);
  else if (strcmp(name, "interrupts") == 0)
    irq = be32(v);
  else if (strcmp(name, "riscv,ndev") == 0)
    ndev = be32(v);
  else if (strcmp(name, "interrupts-extended") == 0)
    ext = v, extlen = len;
}

static void end_node(int depth)
{
  if (depth == 3 && hart >= 0) {
    if (mmu)
      printf("hart %d: MMU, sstc %s, svadu %s\n", hart,
             sstc ? "yes" : "no", svadu ? "yes" : "no");
    else
      printf("hart %d: no MMU\n", hart);
    hart = -1, mmu = sstc = svadu = 0;
  }
  if (strncmp(node, "serial@", 7) == 0)
    printf("%s: %s, shift %u, io-width %u, irq %u\n",
           node, compat, shift, width, irq);
  if (ndev > 0) {                     // a PLIC: one context per pair of cells
    printf("%s: %u sources, %u contexts\n", node, ndev, extlen / 8);
    for (uint32_t i = 0; i < extlen / 8; i++) {
      uint32_t ph = be32(ext + 8 * i), cause = be32(ext + 8 * i + 4);
      if (cause == 9)                 // 9: supervisor external interrupt
        printf("  context %u: hart %u, S-mode\n", i, ihart[ph % 64]);
    }
  }
}

int main(int argc, char *argv[])
{
  static uint8_t blob[1 << 20];
  FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
  if (f == NULL)
    return 1;
  size_t n = fread(blob, 1, sizeof blob, f);
  fclose(f);
  if (n < 40 || be32(blob) != 0xd00dfeedu)
    return 2;

  const uint8_t *p = blob + be32(blob + 8);       // off_dt_struct
  const char *strings = (const char *)blob + be32(blob + 12);
  int depth = 0;
  for (;;) {
    uint32_t tok = be32(p);
    p += 4;
    if (tok == 1) {                   // FDT_BEGIN_NODE: name, NUL, padding
      const char *name = (const char *)p;
      snprintf(node, sizeof node, "%s", name);
      compat[0] = 0, shift = 0, width = 1, irq = 0, ndev = 0;
      depth++;
      p += (strlen(name) + 4) & ~3u;
    } else if (tok == 3) {            // FDT_PROP: len, nameoff, value
      uint32_t len = be32(p), nameoff = be32(p + 4);
      prop(depth, strings + nameoff, p + 8, len);
      p += 8 + ((len + 3) & ~3u);
    } else if (tok == 2) {            // FDT_END_NODE
      end_node(depth);
      node[0] = 0, ndev = 0;
      depth--;
    } else if (tok == 9) {            // FDT_END
      break;
    }                                 // 4 = FDT_NOP: nothing to do
  }
  return 0;
}
```

</details>

It ran on two blobs: the tree QEMU builds for `virt` with four harts, and a trimmed copy of the JH7110's published tree compiled with `dtc`. Shortened to the lines that differ, with harts 1 to 3 of the first tree and 2 to 4 of the second left out:

```text id="fdt-out"
== QEMU virt, 4 harts
memory: base 0x80000000 size 0x8000000
timebase-frequency: 10000000
hart 0: MMU, sstc yes, svadu yes
serial@10000000: ns16550a, shift 0, io-width 1, irq 10
plic@c000000: 95 sources, 8 contexts
  context 1: hart 0, S-mode
  context 3: hart 1, S-mode
  context 5: hart 2, S-mode
  context 7: hart 3, S-mode
== JH7110
memory: base 0x40000000 size 0x100000000
timebase-frequency: 4000000
hart 0: no MMU
hart 1: MMU, sstc no, svadu no
interrupt-controller@c000000: 136 sources, 9 contexts
  context 2: hart 1, S-mode
  context 4: hart 2, S-mode
  context 6: hart 3, S-mode
  context 8: hart 4, S-mode
serial@10000000: starfive,jh7110-uart, shift 2, io-width 4, irq 32
```

Every board fact this chapter used for the VisionFive 2 is in the second half: 4 GiB of RAM at 0x40000000, the 4 MHz timebase, hart 0 without an MMU, no Sstc and no Svadu, supervisor contexts $2h$, and the UART's shift of 2, 32-bit width and source 32. A complete parser also reads `#address-cells` and `#size-cells` instead of assuming 2, follows `stdout-path`, which on the board names the alias `serial0` plus the line settings, and checks `compatible` before using a node, because a node called `serial@...` may belong to any of the three UART families.

> [!DEEPER] Going deeper
> - libfdt, the library that comes with `dtc`, is small, freestanding and written to be embedded in boot loaders and kernels. Its `fdt_path_offset()` finds a node by path, `fdt_node_offset_by_compatible()` finds the first node with a given compatible string, `fdt_get_alias()` resolves an alias such as `serial0`, and `fdt_getprop()` returns a property's value and length.
> - The tree's `/reserved-memory` node lists ranges the kernel must not allocate, and OpenSBI adds a child named `mmode_resv` for each region it protects. The header's memory reservation block, at `off_mem_rsvmap`, is an older way to say the same thing, and a careful kernel honours both.

<Quiz id="q7" />

## Debugging on the bench {#debugging}

On QEMU a hang is one [gdb session](/xv6-workbench#gdb) away from a backtrace. On a board the first tool is the serial console: a USB-to-serial adapter on the board's debug UART pins at 115200 bits per second, with the adapter's logic level matching the board's. OpenSBI's banner and U-Boot's prompt prove the wiring. When the kernel prints nothing after `bootm`, the cause usually follows the order of this chapter: a wrong UART address, stride or access width; a load address that differs from the linker script's; a machine-mode CSR access left in `_entry` or `start()`; no hart passing `cpuid() == 0`; or a page fault on a clear A bit right after paging is turned on.

When the console cannot say where the kernel stopped, a hardware debugger can. JTAG (IEEE 1149.1) is a serial interface of four signals, TCK, TMS, TDI and TDO, plus ground, that reaches a test access port (TAP) inside the chip. The RISC-V debug specification builds on it (Figure 6). The TAP acts as a debug transport module with an instruction register at least 5 bits wide: instruction 0x01 selects the chip's ID code, 0x10 the transport's control and status register `dtmcs`, and 0x11 `dmi`, a window onto the debug module. Through the debug module a debugger halts any hart, reads and writes its registers, CSRs and memory, sets hardware triggers, and resumes it. A halted hart is in debug mode, a state outside M, S and U that remembers where the hart stopped.

![A vertical chain of boxes. gdb on the host, with kernel/kernel for symbols. OpenOCD, connected to gdb by a pipe or by TCP port 3333 on the loopback interface. A USB JTAG adapter, connected to OpenOCD over USB. The chip's test access port, reached over the wires TCK, TMS, TDI and TDO, acting as the debug transport module with instruction 0x10 for dtmcs and 0x11 for dmi. The debug module, which halts, reads and writes, and resumes harts 1 to 4.](figures/jtag-chain.svg)

*Figure 6. The debug chain from gdb to a hart.*

OpenOCD sits in the middle. A configuration file describes the adapter and the TAP (`adapter driver`, `transport select jtag`, `jtag newtap` with `-irlen 5`, and `target create` with type `riscv`), and OpenOCD then speaks gdb's remote protocol, as QEMU's stub does. By default it listens on TCP port 3333. Its manual also documents a pipe to gdb, which opens no port and lets gdb start and stop OpenOCD:

```console
$ gdb-multiarch kernel/kernel
(gdb) target extended-remote | openocd -f board.cfg \
      -c "gdb_port pipe; log_output openocd.log"
(gdb) hbreak main
(gdb) continue
```

Here `board.cfg` stands for the board's OpenOCD configuration. Development builds of OpenOCD spell the command `gdb port`. From there the gdb workflow is the one from QEMU, and because xv6 maps the kernel at equal virtual and physical addresses, the symbols in `kernel/kernel` are right before and after paging is on. Single-stepping is slower, because every step is a round trip over the wires, so start with a low adapter clock (OpenOCD's `adapter speed`, in kHz) and raise it once the chain is reliable. Prefer `hbreak`, which uses one of the hart's hardware triggers (the banner reports 8) and writes no `ebreak` into memory. A halted hart whose `pc` lies in the bottom 384 KiB of RAM is inside OpenSBI: a trap went to machine mode, or the kernel has not been entered yet. The board also runs with real timing, so a race that QEMU's steady pace hides can appear on the board and disappear again when you halt a hart to look at it.

<Quiz id="q8" />

## A last exercise: the HiFive Unmatched {#exercise}

A first port follows the order of this chapter: console output from `_entry`, then memory and paging with A and D set, then traps and the timer through the SBI, then the PLIC and console input, then the RAM disk and the shell, then the other harts, and last the device tree. As practice, plan the same port for the HiFive Unmatched. Its tree says: RAM at 0x80000000 with a size of 0x400000000 bytes; `timebase-frequency` 1000000; the UART `serial@10010000`, compatible `sifive,uart0`, interrupt 39; and a PLIC whose `interrupts-extended` lists one entry for hart 0, then a machine and a supervisor entry for each of harts 1 to 4. U-Boot's documentation for the board starts Linux at 0x80200000, above OpenSBI. Which values change for `KERNBASE`, `PHYSTOP`, the timer interval, the UART driver and the PLIC registers of hart 1?

> [!SOLUTION] Show solution
>
> 1. RAM is $\texttt{0x400000000} = 16 \times 2^{30}$ bytes, 16 GiB, from 0x80000000 on. OpenSBI occupies the bottom, so the kernel links at 0x80200000, which becomes `KERNBASE`, and `PHYSTOP` = `KERNBASE` + 128 MiB = 0x88200000, far below the end of RAM.
> 2. The timer interval for a tick of 0.1 s is
>
>    $$
>    1000000 \times 0.1 = 100000
>    $$
>
>    counter ticks; the unchanged 1000000 would tick once a second. The U74 has no Sstc, so each deadline goes through the SBI's TIME extension, and `ticks` must advance on a hart other than 0.
> 3. The UART is SiFive's, so the 16550 driver is rewritten around `txdata` (0x00, full flag in bit 31), `rxdata` (0x04, empty flag in bit 31), the control and interrupt registers, and `div`.
> 4. The PLIC is numbered like the JH7110's: hart $h$'s supervisor context is $2h$. Hart 1 uses context 2, with enables at $\texttt{0x2000} + \texttt{0x80} \times 2 = \texttt{0x2100}$ and the claim register at $\texttt{0x200000} + \texttt{0x1000} \times 2 + 4 = \texttt{0x202004}$. Source 39 is in word $\lfloor 39 / 32 \rfloor = 1$, at bit $39 - 32 = 7$, so the UART's enable bit is bit 7 of the word at 0x2104 (the second enable word of context 2).
> 5. Everything else carries over: A and D in `mappages()`, the supervisor-mode `_entry`, the election of a boot hart, `hart_start` for the others, and the RAM disk.

The [next chapter](/xv6-capstone-projects) collects larger projects on xv6, and a finished port to a board is [one of them](/xv6-capstone-projects#beyond).

## Sources {#sources}

- Board device trees in the Linux kernel, `arch/riscv/boot/dts/`: `starfive/jh7110.dtsi` and `jh7110-common.dtsi`, `sifive/fu740-c000.dtsi` and `hifive-unmatched-a00.dts`, `allwinner/sun20i-d1s.dtsi` and `sunxi-d1s-t113.dtsi`, `sophgo/cv1800b.dtsi`, `cv180x.dtsi` and `cv180x-cpus.dtsi`: <https://github.com/torvalds/linux/tree/master/arch/riscv/boot/dts>.
- U-Boot: `doc/board/starfive/jh7110_common.rst` (boot stages, DRAM map, the OpenSBI banner), `doc/board/sifive/unmatched.rst`, `include/configs/starfive-visionfive2.h` (`kernel_addr_r`, `fdt_addr_r`), `include/configs/sunxi-common.h` (DRAM base), `arch/riscv/lib/bootm.c`: <https://github.com/u-boot/u-boot>.
- SiFive, FU740-C000 Manual v1p6: the U74's handling of A and D, the PLIC memory map, the JTAG interface.
- Linux drivers `drivers/tty/serial/sifive.c` and `drivers/tty/serial/8250/8250_dw.c` with `8250_dwlib.h`.
- RISC-V Supervisor Binary Interface Specification, TIME and HSM extensions: <https://github.com/riscv-non-isa/riscv-sbi-doc>.
- OpenSBI, `lib/sbi/sbi_emulate_csr.c` and `lib/utils/fdt/fdt_fixup.c`: <https://github.com/riscv-software-src/opensbi>.
- RISC-V Debug Specification, the JTAG debug transport module: <https://github.com/riscv/riscv-debug-spec>; the OpenOCD User's Guide, "Server Configuration" and "GDB and OpenOCD": <https://openocd.org/doc/html/index.html>.
