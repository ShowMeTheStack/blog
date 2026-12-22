---
title: "Interrupts in xv6: devintr, the Timer Path and Traps Taken in the Kernel"
slug: "xv6-device-interrupts-and-kerneltrap"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 handles device and timer interrupts and every trap taken while the kernel itself runs: devintr() and the PLIC, clockintr() and the tick counter, kernelvec's register frame, kerneltrap(), and the traps that land on the scheduler's stack."
tags: [xv6, risc-v, interrupts, plic, timer, kerneltrap, kernelvec, trap-handling]
series: "xv6"
series_order: 12
teaches: [xv6-devintr, xv6-plic-in-xv6, xv6-clockintr-ticks, xv6-kernelvec, xv6-kerneltrap, xv6-trap-in-scheduler-window, xv6-timer-path-end-to-end]
mentions: [claim-complete, plic-per-hart-context-map, sstc-stimecmp, interrupt-enable-pending, time-slicing-intuition, interrupts, vectored-interrupts]
prerequisites: [xv6-system-calls, riscv-plic, riscv-timers-clint-and-sstc, io-hardware-interrupts-and-dma]
merged_from: []
---

A disk that has finished a request and a clock that wants the CPU back both reach the kernel as interrupts. The chapter on [usertrap()](/xv6-usertrap-and-return#dispatch) followed a trap from a user program and left one call unexplained, `devintr()`, and [the system-call chapter](/xv6-system-calls#dispatch) followed the branch for `ecall`. This chapter opens `devintr()` and then follows the second way into the kernel: a trap that arrives while the hart is already running kernel code. Four pieces of code do the work. `devintr()` finds out what interrupted, `clockintr()` keeps time, `kernelvec` saves registers on whatever stack is in use, and `kerneltrap()` handles the trap and returns to the interrupted code.

The ideas underneath belong to the OS series: what an [interrupt](/io-hardware-interrupts-and-dma#interrupts) is, and why a [timer interrupt](/why-os#timer-interrupt) lets the kernel take the CPU back from a program that never gives it up. The hardware has its own chapters in the RISC-V course. Here we read what xv6 does with it.

**Prerequisites:** [system calls end to end](/xv6-system-calls) and [usertrap()](/xv6-usertrap-and-return); [the PLIC](/riscv-plic) for priorities, enable bits and [claim and complete](/riscv-plic#claim-complete); [timers with Sstc](/riscv-timers-clint-and-sstc#sstc) for the `time` counter and `stimecmp`.

## Two interrupts reach supervisor mode {#two-sources}

RISC-V defines three interrupts for supervisor mode: software, timer and external. Machine mode decides during boot which of them supervisor mode will see. xv6's `start()` delegates every interrupt and exception to supervisor mode and then enables two of the three in `sie`, as [the boot chapter](/xv6-boot-entry-and-start#delegation) shows line by line.

`SIE_SEIE` is bit 9 of `sie` and enables external interrupts, which the PLIC raises for the UART and the virtio disk. `SIE_STIE` is bit 5 and enables timer interrupts, which the Sstc extension raises once the `time` counter reaches `stimecmp`. The software-interrupt enable, bit 1, stays clear, so xv6 never takes a supervisor software interrupt.

An interrupt is pending when its bit in `sip` is set, and it is taken only if its bit in `sie` is set too. While the hart runs in user mode, such an interrupt is taken at once. In supervisor mode it is taken only while `sstatus.SIE` is 1, so the kernel controls when it may be interrupted with `intr_on()` and `intr_off()`, which set and clear that one bit; [the RISC-V course](/riscv-supervisor-mode#sie-sip) has the details. Taking the interrupt is the same hardware step as for any trap ([what the hardware does](/xv6-trampoline-and-uservec#hardware)): `sepc` receives the address of the interrupted instruction, `scause` the reason, `SPP` the previous mode and `SPIE` the old `SIE`; then `SIE` is cleared and the pc jumps to `stvec`. For an interrupt, bit 63 of `scause` is 1 and the low bits hold the [code](/riscv-trap-causes#cause-codes):

| Interrupt | Code | `scause` |
|---|---|---|
| supervisor software | 1 | $2^{63} + 1$ (never enabled by xv6) |
| supervisor timer | 5 | $2^{63} + 5$ |
| supervisor external | 9 | $2^{63} + 9$ |

Where the trap enters depends on `stvec`, and xv6 points it at one of [two places](/xv6-trampoline-and-uservec#three-kinds). While a user program runs, `stvec` holds `uservec` in the trampoline, which leads to `usertrap()`. As soon as it has checked that the trap came from user mode, `usertrap()` writes `kernelvec` into `stvec`, and `trapinithart()` did the same on every hart during boot, so a trap taken while a hart runs kernel code enters `kernelvec`, which calls `kerneltrap()`. [`prepare_return()`](/xv6-usertrap-and-return#prepare-return) turns interrupts off before it switches `stvec` back to `uservec`. Both handlers ask the same function whether the trap was a device interrupt.

## devintr() decodes scause {#devintr}

[`devintr()`](xv6:kernel/trap.c#devintr) reads `scause` and compares it with the two values that xv6 has enabled. The first half handles external interrupts:

```c id="devintr-a-up"
int
devintr()
{
  uint64 scause = r_scause();

  if (scause == 0x8000000000000009L) {
    // ...
    int irq = plic_claim();

    if (irq == UART0_IRQ) {
      uartintr();
    } else if (irq == VIRTIO0_IRQ) {
      virtio_disk_intr();
    } else if (irq) {
      printk("unexpected interrupt irq=%d\n", irq);
    }

    // the PLIC allows each device to raise at most one
    // interrupt at a time; tell the PLIC the device is
    // now allowed to interrupt again.
    if (irq)
      plic_complete(irq);

    return 1;
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L187-L212).

For an external interrupt it asks the PLIC which device interrupted, calls that device's handler and then tells the PLIC that the interrupt has been served. `uartintr()` moves received characters to the console and wakes a writer waiting for the transmitter; `virtio_disk_intr()` marks finished disk requests and wakes the processes waiting for them. Both are short and neither sleeps, because an interrupt handler runs on top of whatever code was interrupted, possibly the scheduler with no process at all. Their details are in the chapters on [the console](/xv6-console-and-uart#uartintr) and [the disk](/xv6-disk-request-end-to-end#intr). The second half handles the timer:

```c id="devintr-b-up"
  } else if (scause == 0x8000000000000005L) {
    // timer interrupt.
    clockintr();
    return 2;
  } else {
    return 0;
  }
}
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L213-L220).

The return value tells the caller what happened, as Figure 1 shows:

- **2** means a timer interrupt, already counted by `clockintr()`. The caller gives up the CPU with `yield()`.
- **1** means another device interrupt, already handled. The caller returns to the interrupted code.
- **0** means `devintr()` does not recognise the trap. In `usertrap()` it may still be a page fault that [`vmfault()`](/xv6-user-address-space#vmfault) can repair, or else an exception that kills the process. In `kerneltrap()` it means the kernel itself has faulted, and xv6 panics.

![At the top, scause read by devintr, with three outcomes below it. The value 2^63 + 9, a supervisor external interrupt, leads to plic_claim; irq 10 leads to uartintr, irq 1 to virtio_disk_intr, irq 0 to nothing; then plic_complete if irq is not 0, and devintr returns 1. The value 2^63 + 5, a supervisor timer interrupt, leads to clockintr, and devintr returns 2. Any other value returns 0. At the bottom, what the callers do with the result: usertrap yields on 2 and on 0 tries vmfault for page faults 13 and 15, else kills the process; kerneltrap yields on 2 when myproc() is not 0 and panics on 0.](figures/dispatch.svg)

*Figure 1. devintr() turns scause into a call to one handler and a small return code, and its two callers act on the code.*

The comparisons use the whole 64-bit value, interrupt bit included, and that bit matters. Exception code 5 is a load access fault and exception code 9 is an environment call from supervisor mode. An `scause` of 5 or 9 has bit 63 clear, matches neither branch and returns 0. The comment above `devintr()` still says "external interrupt or software interrupt". It dates from a design in which machine mode caught every timer interrupt and passed it on as a software interrupt. In the current code the timer interrupts supervisor mode directly, and a software interrupt, if one were enabled, would fall into the last branch and return 0.

<Quiz id="q1" />

## The PLIC in xv6 {#plic}

The PLIC collects the interrupt lines of the devices and presents them to the harts. QEMU's virt machine connects the UART to PLIC source 10 and the virtio disk to source 1, which `memlayout.h` names `UART0_IRQ` and `VIRTIO0_IRQ`. xv6 reaches the PLIC's registers through a few macros:

```c id="memlayout-plic-up"
// qemu puts platform-level interrupt controller (PLIC) here.
#define PLIC                 0x0c000000L
#define PLIC_PRIORITY        (PLIC + 0x0)
#define PLIC_PENDING         (PLIC + 0x1000)
#define PLIC_SENABLE(hart)   (PLIC + 0x2080 + (hart) * 0x100)
#define PLIC_SPRIORITY(hart) (PLIC + 0x201000 + (hart) * 0x2000)
#define PLIC_SCLAIM(hart)    (PLIC + 0x201004 + (hart) * 0x2000)
```

Source: [`kernel/memlayout.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/memlayout.h#L32-L38).

Two functions set the PLIC up:

```c id="plic-init-up"
void
plicinit(void)
{
  // set desired IRQ priorities non-zero (otherwise disabled).
  *(uint32 *)(PLIC + UART0_IRQ * 4) = 1;
  *(uint32 *)(PLIC + VIRTIO0_IRQ * 4) = 1;
}

void
plicinithart(void)
{
  int hart = cpuid();

  // set enable bits for this hart's S-mode
  // for the uart and virtio disk.
  *(uint32 *)PLIC_SENABLE(hart) = (1 << UART0_IRQ) | (1 << VIRTIO0_IRQ);

  // set this hart's S-mode priority threshold to 0.
  *(uint32 *)PLIC_SPRIORITY(hart) = 0;
}
```

Source: [`kernel/plic.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/plic.c#L11-L30).

`plicinit()` runs once, on hart 0, and gives both sources priority 1. A source with priority 0 can never interrupt. The priority of source $n$ is a 32-bit register at offset $4n$, so the UART's sits at offset $4 \cdot 10 = 40$ from the PLIC base and the disk's at offset 4.

`plicinithart()` runs on every hart, as [the boot chapter](/xv6-main-and-the-other-harts#started) showed. It writes this hart's supervisor enable word with bit 10 for the UART and bit 1 for the disk, the value $2^{10} + 2^{1} = 1026$. Then it sets the hart's supervisor threshold to 0, so every enabled source with a priority above 0 gets through.

The macros compute each hart's registers from the hart number. On QEMU's virt machine, hart $h$ owns [two PLIC contexts](/riscv-plic#harts), $2h$ for machine mode and $2h + 1$ for supervisor mode. The enable words of context $c$ start at offset `0x2000` plus `0x80` per context, and its threshold sits at offset `0x200000` plus `0x1000` per context, with the claim register 4 bytes after it. For hart 1, whose supervisor context is 3, the offsets from the PLIC base are

$$
\begin{aligned}
\text{enable} &= \texttt{0x2000} + 3 \cdot \texttt{0x80}\\
&= \texttt{0x2180},\\
\text{threshold} &= \texttt{0x200000} + 3 \cdot \texttt{0x1000}\\
&= \texttt{0x203000},\\
\text{claim} &= \text{threshold} + 4 = \texttt{0x203004}.
\end{aligned}
$$

The macros give the same numbers: `0x2080 + 1 * 0x100` and `0x201004 + 1 * 0x2000`.

The other two functions are the claim and complete steps:

```c id="plic-claim-up"
// ask the PLIC what interrupt we should serve.
int
plic_claim(void)
{
  int hart = cpuid();
  int irq = *(uint32 *)PLIC_SCLAIM(hart);
  return irq;
}

// tell the PLIC we've served this IRQ.
void
plic_complete(int irq)
{
  int hart = cpuid();
  *(uint32 *)PLIC_SCLAIM(hart) = irq;
}
```

Source: [`kernel/plic.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/plic.c#L32-L47).

A read of the claim register returns the number of the highest-priority pending source that is enabled for this context, and clears its pending bit. From then on the source is in service: its device may keep its line raised, but the PLIC does not present the source again until a hart writes the same number back to the claim register. If the UART and the disk are both pending, both with priority 1, the tie goes to the lower source number, so the first claim returns 1 and the next one returns 10.

A claim can also return 0. Every hart has both sources enabled, so when the disk raises its line, the PLIC signals every hart. The first hart to read its claim register gets 1, and a second hart interrupted by the same event finds nothing left and reads 0. That is why `devintr()` tests `irq` before calling a handler and before `plic_complete()`. It still returns 1, because the hart was interrupted by a device and there is nothing more to do. Figure 2 follows one disk interrupt on two harts.

![Eight steps down the page. The disk finishes a request and raises source 1. The PLIC sees source 1 pending with priority 1 above threshold 0 and signals hart 0 and hart 1. Hart 0 in devintr reads its claim register and gets 1. The PLIC marks source 1 in service and stops presenting it. Hart 1 in devintr reads its claim register and gets 0, calls nothing and returns 1. Hart 0 runs virtio_disk_intr, which marks the request done and wakes the waiting process. Hart 0 calls plic_complete(1), writing 1 to its claim register. The PLIC lets source 1 interrupt again.](figures/plic-claim.svg)

*Figure 2. One disk interrupt on two harts: one claim gets the source, the other gets 0, and the completion lets the source interrupt again.*

**Problem.** Suppose the call `plic_complete(irq)` is deleted from `devintr()`. Describe what happens when xv6 boots.

> [!SOLUTION] Show solution
>
> 1. Nothing changes until the first external interrupt. The boot messages are printed by polling the UART, which needs no interrupts.
> 2. The first process reads the file system's superblock in `fsinit()`. The disk finishes and raises source 1. `devintr()` claims it, `virtio_disk_intr()` wakes the process, and the source stays in service, because it is never completed.
> 3. The next disk read, which `fsinit()` issues to look at the log, completes in the device too, but the PLIC never presents source 1 again. The process sleeps forever waiting for its buffer.
> 4. The boot stops before `init: starting sh` appears. Every device behaves the same way: its first interrupt is handled and none after it. A device that works exactly once is the classic sign of a missing completion.

> [!DEEPER] Going deeper
> **The PLIC is a platform device.** The RISC-V instruction set defines only the external-interrupt pending bits and the trap they cause. The PLIC is one way to drive those bits, and a board can use another controller. Newer RISC-V systems use the Advanced Interrupt Architecture, in which an APLIC takes the wired device lines and an IMSIC per hart receives interrupts as memory writes, so claiming an interrupt becomes a CSR access instead of a PLIC register read. [The PLIC chapter](/riscv-plic#aia) compares the two; xv6 knows only the PLIC.
>
> **Reading the code online.** The site's tour of [device interrupts and the PLIC](https://xv6.jyotiprakash.org/tours/09-device-interrupts-and-the-plic.html) follows a UART interrupt from the wire to `uartintr()`.

<Quiz id="q2" />

## clockintr() and the tick counter {#clockintr}

Every hart programs its own timer during boot, in machine mode, in the [`timerinit()`](/xv6-boot-entry-and-start#timerinit) part of `start()`, which the boot chapter reads line by line. Setting `MENVCFG_STCE` turns on the Sstc extension, which gives supervisor mode its own compare register, `stimecmp`. Bit 1 of `mcounteren`, the value 2, lets supervisor mode read `time` and use `stimecmp`. A last write to `stimecmp` asks for the first interrupt 1000000 units of `time` from now. From then on machine mode plays no part: whenever `time` is at least `stimecmp`, the hart's supervisor timer interrupt is pending, and with `SIE_STIE` set by `start()` it is taken as soon as interrupts are on. [The timer chapter](/riscv-timers-clint-and-sstc#enable-bits) lists every enable bit on this path.

`devintr()` sends each timer interrupt to [`clockintr()`](xv6:kernel/trap.c#clockintr):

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

The last line does two jobs. It asks for the next interrupt 1000000 units after the current time, and because the new `stimecmp` lies in the future, it makes the pending bit go away. Nothing else clears it. A handler that forgot this write would return with the timer still pending, and the hart would take the same interrupt again the moment interrupts came back on, forever.

QEMU's virt machine counts `time` at 10 MHz, so 1000000 units are

$$
\frac{1\,000\,000}{10\,000\,000\ \text{Hz}} = 0.1\ \text{s},
$$

and the counter `ticks` grows by about 10 per second. It grows a little more slowly than that, because each new deadline is computed from the moment the handler runs, which is slightly after the previous deadline.

Only hart 0 increments `ticks`. Every hart takes its own timer interrupts, 10 per second each, because each hart needs them to preempt the process it runs. If every hart counted, the default machine with 3 harts would see `ticks` grow by 30 per second, and `pause(10)` would last a third of a second. Counting on one hart keeps one tick equal to one interval of time, whatever the number of harts. The [lab](#lab) counts the interrupts of each hart and shows this.

The increment happens under `tickslock`, because `sys_uptime()` and `sys_pause()` read the counter under the same lock on any hart, and `wakeup(&ticks)` wakes every process sleeping in `pause()`, as the chapter on [sleep and wakeup](/xv6-sleep-and-wakeup#pause) shows. The lock is set up by `trapinit()`, which [`main()` calls](/xv6-main-and-the-other-harts#hart0) once on hart 0 and which does nothing else. The other harts skip the counter but still rewrite their own `stimecmp`, and `devintr()` returns 2 on every hart, so a timer interrupt on any hart ends the time slice of the process running there.

<Quiz id="q3" />

## kernelvec saves registers on the current stack {#kernelvec}

When a trap arrives in supervisor mode, the hart already uses the kernel page table and a valid kernel stack. [`kernelvec`](xv6:kernel/kernelvec.S#kernelvec) therefore has a much easier job than `uservec`: no page-table switch, no `sscratch` and no trapframe. It makes room on the current stack and stores registers there:

```asm id="kernelvec-a-up"
kernelvec:
        # make room to save registers.
        addi sp, sp, -256

        # save caller-saved registers.
        sd ra, 0(sp)
        # sd sp, 8(sp)
        sd gp, 16(sp)
        # sd tp, 24(sp)
        sd t0, 32(sp)
        sd t1, 40(sp)
        sd t2, 48(sp)
        sd a0, 72(sp)
        # ...
        sd a7, 128(sp)
        sd t3, 216(sp)
        sd t4, 224(sp)
        sd t5, 232(sp)
        sd t6, 240(sp)

        # call the C trap handler in trap.c
        call kerneltrap
```

Source: [`kernel/kernelvec.S`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kernelvec.S#L12-L38); the elided lines store `a1` to `a6` at offsets 80 to 120.

The frame is 256 bytes, 32 slots of 8 bytes, and each register has the slot of its number: register `x`$n$ goes at offset $8(n - 1)$. So `ra`, which is `x1`, sits at offset 0, `a0` (`x10`) at 72 and `t6` (`x31`) at 240. The 31 slots end at offset 248, and the frame is rounded up to 256 so that `sp` stays a multiple of 16, as the RISC-V calling convention requires. Figure 3 draws the frame.

Only 17 of the 31 slots are written: `ra`, `gp`, `t0` to `t2`, `a0` to `a7` and `t3` to `t6`. The `s` registers are left out on purpose. `kernelvec` calls `kerneltrap()` as an ordinary C function, and the [calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention) obliges every C function to return with `s0` to `s11` and `sp` as it found them. The interrupted code, on the other hand, was stopped between two arbitrary instructions and may have live values in any `t` or `a` register, which C code may overwrite, so those must be saved. The `s` registers survive even when `kerneltrap()` yields, because [`swtch()`](/xv6-scheduler-and-swtch#callee-saved) saves `s0` to `s11` in the process's context and restores them when the process runs again.

![A column of 32 slots, 8 bytes each, from offset 0 at the new sp up to offset 248, under the frames of the interrupted code on the same kernel stack. Saved by kernelvec: ra at 0, gp at 16, t0 to t2 at 32 to 48, a0 to a7 at 72 to 128, t3 to t6 at 216 to 240. Not saved: sp at 8, tp at 24, s0 at 56, s1 at 64, s2 to s11 at 136 to 208, and the unused slot at 248. The frame runs from the new sp up to the old sp, which is the new sp plus 256.](figures/kernelvec-frame.svg)

*Figure 3. kernelvec's frame. Slots are indexed by register number; only the caller-saved registers and gp are stored, and the s registers are left to the calling convention.*

Two more registers are left out, each for its own reason:

- **`sp`** is the pointer that addresses the frame itself. The `addi` at the end undoes the `addi` at the start, so it comes back exactly.
- **`tp`** holds the hart number, which [`cpuid()` reads](/xv6-multicore#tp). While `kerneltrap()` is inside `yield()`, the process may stop on one hart and resume on another. When it resumes, `tp` must name the hart it now runs on, and it does: [`start()` sets `tp`](/xv6-boot-entry-and-start#tp) once at boot, after that only the trampoline writes it ([`uservec` loads](/xv6-trampoline-and-uservec#kernel-values) this hart's own number on a trap from user mode, `userret` puts back the user's value on the way out), and `swtch()` does not switch it. Restoring a saved copy would bring back the old hart's number.

The second half is the mirror image:

```asm id="kernelvec-b-up"
        # restore registers.
        ld ra, 0(sp)
        # ld sp, 8(sp)
        ld gp, 16(sp)
        # not tp (contains hartid), in case we moved CPUs
        ld t0, 32(sp)
        # ...
        ld t6, 240(sp)

        addi sp, sp, 256

        # return to whatever we were doing in the kernel.
        sret
```

Source: [`kernel/kernelvec.S`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kernelvec.S#L40-L64).

[`sret`](/riscv-trap-entry-and-return#xret) sets the pc to `sepc`, the mode to `SPP` and `SIE` to `SPIE`. So when `kerneltrap()` returns, those two CSRs must describe this trap, which is the subject of the next section.

> [!DEEPER] Going deeper
> **Why `.align 4`.** `stvec` holds the handler's address with its low two bits used as a mode field, so the address must be a multiple of 4. In the GNU assembler for RISC-V, `.align 4` means a power of two, $2^4 = 16$ bytes, which more than satisfies that.
>
> **`gp`.** xv6 never sets `gp` in the kernel, so saving and restoring it protects nothing in practice. It is neither caller-saved nor callee-saved, and a kernel that used it would want it preserved.
>
> **The `tp` store.** The xv6 of the RISC-V book still stores `tp` at offset 24, while already skipping the reload for the reason above. A stored value that is never loaded protects nothing, which is why the current file has the store commented out as well.

<Quiz id="q4" />

## kerneltrap() {#kerneltrap}

An interrupt reaches [`kerneltrap()`](xv6:kernel/trap.c#kerneltrap) only from kernel code that had interrupts enabled; an exception, such as a page fault, can arrive from any kernel code. The common case is a process inside a system call. Say a process called `read()` on a file, and `sys_read()` is [copying the data out](/xv6-copyin-and-copyout#copyout) to the user buffer, with interrupts on, when the UART or the timer interrupts. The trap lands in that process's own kernel code, on its kernel stack. A process that is asleep in a system call is not running, so no interrupt can land in its code; a trap always interrupts the code that the hart is executing at that moment.

`kerneltrap()` starts by copying three CSRs into local variables and checking two facts:

```c id="kerneltrap-a-up"
void
kerneltrap()
{
  int which_dev = 0;
  uint64 sepc = r_sepc();
  uint64 sstatus = r_sstatus();
  uint64 scause = r_scause();

  if ((sstatus & SSTATUS_SPP) == 0)
    panic("kerneltrap: not from supervisor mode");
  if (intr_get() != 0)
    panic("kerneltrap: interrupts enabled");

  if ((which_dev = devintr()) == 0) {
    // interrupt or trap from an unknown source
    printk("scause=0x%lx sepc=0x%lx stval=0x%lx\n", scause, r_sepc(),
           r_stval());
    panic("kerneltrap");
  }
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L136-L154).

- `SPP` must be 1. A trap from user mode should have gone through `uservec`. If one arrives here, `stvec` pointed at `kernelvec` while user code ran, and that is a kernel bug.
- `SIE` must be 0. The hardware cleared it on the way in, and nothing has turned it back on.

If `devintr()` returns 0, the trap was an exception in kernel code: an illegal instruction, a misaligned access or a page fault. In `usertrap()` a page fault can be a lazily allocated page, but the kernel maps all of its own memory at boot and never faults on purpose, so xv6 prints `scause`, `sepc` and `stval` and stops with `panic("kerneltrap")`. For a page fault or a misaligned access, the printed `stval` is the faulting address, and `sepc` together with the kernel's disassembly in `kernel/kernel.asm` names the faulting instruction. [A later section](#scheduler-window) causes such a panic on purpose.

The rest of the function handles the timer and puts the trap registers back:

```c id="kerneltrap-b-up"
  // give up the CPU if this is a timer interrupt.
  if (which_dev == 2 && myproc() != 0)
    yield();

  // the yield() may have caused some traps to occur,
  // so restore trap registers for use by kernelvec.S's sepc instruction.
  w_sepc(sepc);
  w_sstatus(sstatus);
}
```

Source: [`kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L156-L164).

On a timer interrupt with a current process, the process gives up the CPU even though it is in the middle of kernel code. xv6's kernel code can be preempted wherever interrupts are on. While a spinlock is held they are off, so a process is never preempted while it holds one; [the spinlock chapter](/xv6-spinlocks#why-interrupts-off) shows how `acquire()` turns them off.

The last two lines are the reason for the local variables. `sepc` and `sstatus` belong to the hart, and `yield()` can let many other traps use them before this function continues. Figure 4 follows one case with friendly addresses:

1. Process A is in `copyout()` at kernel address 5000 when a timer interrupt arrives. The hardware sets `sepc` to 5000 and `SPP` to 1, and `kerneltrap()` calls `yield()`.
2. The scheduler runs process B, which returns to user mode and runs at user address 1200. Its own timer interrupt sets `sepc` to 1200 and `SPP` to 0, and B yields too.
3. The scheduler picks A again, and A's `yield()` returns into `kerneltrap()`. The hart's `sepc` still says 1200 and its `SPP` says user mode.

Without the two writes, `kernelvec`'s `sret` would jump to address 1200 in user mode while the kernel page table is installed. That fetch faults at once, the fault enters `kernelvec` from user mode, and `kerneltrap()`'s first check panics. With the writes, `sepc` is 5000 again, `SPP` is 1 and `SPIE` is what it was, so `sret` resumes A in `copyout()` with interrupts enabled as before. If A resumes on a different hart, the need is plainer still: that hart's `sepc` and `sstatus` have nothing to do with A's trap.

![Time runs down the page; columns give the code running, the value in sepc and the value of SPP. Process A runs copyout at 5000; a timer interrupt sets sepc to 5000 and SPP to 1, and kerneltrap keeps both in locals before calling yield. Process B returns to user mode and runs at 1200; its timer interrupt sets sepc to 1200 and SPP to 0. A resumes in kerneltrap after yield, and the CSRs still hold 1200 and 0. The writes w_sepc and w_sstatus bring back 5000 and 1, and sret returns to copyout at 5000 in supervisor mode. Without them, sret would jump to 1200 in user mode on the kernel page table and fault.](figures/sepc-timeline.svg)

*Figure 4. Why kerneltrap() keeps its own copies of sepc and sstatus: another process's traps overwrite the hart's CSRs while A is switched out.*

<Quiz id="q5" />

## Traps that land on the scheduler stack {#scheduler-window}

A kernel trap pushes its frame onto whatever stack `sp` points to. Usually that is a process's kernel stack, one page per process. There is one more place where kernel code runs with interrupts on: the scheduler loop, which runs on the hart's own scheduler stack, the hart's 4096-byte slice of [`stack0`](/xv6-boot-entry-and-start#entry).

```c id="scheduler-up"
  for (;;) {
    // The most recent process to run may have had interrupts
    // turned off; enable them to avoid a deadlock if all
    // processes are waiting. Then turn them back off
    // to avoid a possible race between an interrupt
    // and wfi.
    intr_on();
    intr_off();

    int found = 0;
    // ...
    if (found == 0) {
      // nothing to run; stop running on this core until an interrupt.
      asm volatile("wfi");
    }
  }
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L435-L469), part of [`scheduler()`](xv6:kernel/proc.c#scheduler).

The scheduler turns interrupts on and immediately off again at the top of every round. The window lies between two adjacent instructions, which is enough for a pending interrupt to be taken. The loop needs it because a hart that never enabled interrupts while every process sleeps would never take the disk or UART interrupt that could wake one of them. It closes the window before scanning, because an interrupt during the scan could make a process runnable after the scan has passed its slot, and the hart would then execute `wfi` with work available. `wfi` itself runs with interrupts off. It still returns when an interrupt enabled in `sie` becomes pending, [whatever `SIE` says](/riscv-privilege-levels#wfi), and the next round's `intr_on()` takes that interrupt. On an idle hart, almost every interrupt is taken at that one instruction. [The scheduler chapter](/xv6-scheduler-and-swtch#interrupt-window) comes back to this window when it reads the whole loop.

In that window the hart runs no process, so `myproc()` returns 0. `kernelvec` pushes its 256-byte frame onto the scheduler stack and `kerneltrap()` runs there, as Figure 5 shows. A device interrupt is handled as usual, and a timer interrupt is counted by `clockintr()` as usual. Yielding is impossible, because there is no process to yield, and that is what the test `myproc() != 0` prevents. `yield()` starts by locking the current process:

```c id="yield-up"
void
yield(void)
{
  struct proc *p = myproc();
  acquire(&p->lock);
  p->state = RUNNABLE;
  sched();
  release(&p->lock);
}
```

Full function: [`yield()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L500-L508).

With `p` equal to 0, `&p->lock` is address 0, because `lock` is the first field of `struct proc`, and `acquire()` reads the lock's fields there. This patch deletes the test:

```diff id="nocheck-diff"
--- a/kernel/trap.c
+++ b/kernel/trap.c
@@ -154,7 +154,7 @@
   }
 
   // give up the CPU if this is a timer interrupt.
-  if (which_dev == 2 && myproc() != 0)
+  if (which_dev == 2)
     yield();
 
   // the yield() may have caused some traps to occur,
```

Booted on one hart, the patched kernel panics at the first timer tick that finds the hart idle; in this run that happened before the shell started:

```text id="nocheck-out"
xv6 kernel is booting

scause=0xd sepc=<address> stval=0x0
panic: kerneltrap
```

Here `<address>` stands for the address of the faulting instruction, which depends on the compiler.

The first timer interrupt that found the hart idle in the scheduler window called `yield()`, which read address 0. That is a load page fault, `scause` 13, printed as `0xd`, with `stval` 0, the faulting address. The fault happened inside `kerneltrap()`, with interrupts still off, so it entered `kernelvec` a second time on the same scheduler stack. The second `kerneltrap()` found an exception that `devintr()` does not recognise, printed the three registers and panicked. The printed `sepc` lies in `holding()`, the function that `acquire()` calls to look at the lock's `locked` field.

The scheduler stack is one of [three stacks](/xv6-stacks-page-tables-and-transitions#three-stacks) a hart can be using, and a trap taken while the hart runs kernel code is the transition that [one time slice](/xv6-one-time-slice#t7) calls T7.

![Two kernel stacks side by side, high addresses at the top. Left, a process's kernel stack, one page: the frames of usertrap, syscall, sys_read and copyout, then kernelvec's 256-byte frame, then kerneltrap; myproc() is the process, and a timer tick may yield. Right, the hart's scheduler stack, 4096 bytes of stack0: main's frame, scheduler's frame stopped at intr_on, then kernelvec's 256-byte frame, then kerneltrap; myproc() is 0, so kerneltrap must not yield.](figures/landing-sites.svg)

*Figure 5. The two places a kernel trap can land. On the scheduler stack there is no current process, which is why kerneltrap() checks myproc() before yielding.*

<Quiz id="q6" />

## The timer path end to end {#timer-path}

The pieces now fit into one path, drawn in Figure 6. Machine mode set up the timer once in `timerinit()`. Each time `time` passes `stimecmp`, the hart traps into supervisor mode with `scause` $2^{63} + 5$, through one of three doors:

- **From user mode**, through `uservec` and `usertrap()`. `devintr()` calls `clockintr()` and returns 2, and `usertrap()` [calls `yield()`](/xv6-usertrap-and-return#yield) before it prepares the return to user mode.
- **From a process's kernel code**, through `kernelvec` and `kerneltrap()`, which also yields, and later restores `sepc` and `sstatus` and returns with `sret` to the interrupted kernel instruction.
- **From the scheduler window**, through `kernelvec` and `kerneltrap()`, which counts the tick, skips `yield()` and returns to the scheduler loop, which goes on to look for a runnable process.

In the first two cases `yield()` marks the process `RUNNABLE` and calls `sched()`, which switches to this hart's scheduler; the [scheduler chapter](/xv6-scheduler-and-swtch#yield) reads that switch. When the scheduler later picks the process again, `yield()` returns into the trap handler that called it, and the trap finishes as if nothing had happened in between.

![A vertical path. At the top, the hardware: time reaches stimecmp, the supervisor timer interrupt becomes pending, and the hart traps with scause 2^63 + 5. The path splits into three columns: from user mode through uservec and usertrap; from kernel code through kernelvec and kerneltrap; from the scheduler window through kernelvec and kerneltrap. All three call devintr, which calls clockintr: on hart 0 only ticks++ and wakeup(&ticks); on every hart stimecmp = time + 1000000, which also clears the pending bit; devintr returns 2. The first two columns then call yield, sched and swtch, the scheduler runs another process, and when the process is picked again yield returns and the trap returns to user mode or to the interrupted kernel code. The third column skips yield because myproc() is 0, restores sepc and sstatus and returns with sret into the scheduler loop.](figures/timer-path.svg)

*Figure 6. One timer interrupt from the compare register to the context switch, for each of the three places the hart can be.*

Other traps use the same two entries, as [the system-call chapter](/xv6-system-calls#write-chain) noted. Every trap from user mode goes through `uservec` and `usertrap()`, every trap from kernel code through `kernelvec` and `kerneltrap()`, and what happens next depends on the kind of trap:

| Trap | From user mode | From kernel code |
|---|---|---|
| `ecall` | `syscall()` | does not occur |
| device interrupt | driver, then return | driver, then `sret` |
| timer interrupt | `clockintr()`, `yield()` | `clockintr()`, and `yield()` if there is a process |
| page fault | `vmfault()`, or kill | panic |
| other exception | kill the process | panic |

The test program for this path pauses for 10 ticks between two readings of the tick counter:

```c title="tick10.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int t0 = uptime();
  pause(10);
  int t1 = uptime();
  printf("pause(10) took %d ticks\n", t1 - t0);
  exit(0);
}
```

It usually prints 10. A tick can fall between the first `uptime()` and the moment `sys_pause()` reads the counter, and then it prints 11.

> [!REALRUN] On a real machine
> QEMU's `-d int` option logs one line for every trap it delivers. Booted on one hart with that log on and `tick10` added to the file system, the kernel printed
>
> ```text id="tick10-out"
> $ tick10
> pause(10) took 10 ticks
> ```
>
> and this is the part of the log between the `ecall` of `pause` and the `ecall` of the second `uptime()`:
>
> ```text id="trace-out"
> riscv_cpu_do_interrupt: hart:0, async:0, cause:0000000000000008, epc:0x000000000000038a, tval:0x0000000000000000, desc=user_ecall
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:0, cause:0000000000000008, epc:0x0000000000000392, tval:0x0000000000000000, desc=user_ecall
> ```
>
> The first line is the `ecall` of `pause` from user mode, code 8 with `async:0`, an exception. Then come ten timer interrupts, code 5 with `async:1`, and nothing else, because every process was asleep: `tick10` in `pause`, and the shell and `init` in `wait`. All ten have the same `epc`, a kernel address, because the hart took every one of them at the same instruction. With every process asleep, the hart was in the scheduler's idle loop, which allows interrupts only in its `intr_on(); intr_off();` window, so that instruction is the one right after `intr_on()`. The hart sat in `wfi`, woke when the timer became pending, and took the interrupt in the window of the next round.

> [!DEEPER] Going deeper
> **The older timer.** Before Sstc, supervisor mode had no compare register of its own. Machine mode took every timer interrupt in a handler called `timervec`, set the next deadline in the CLINT's `mtimecmp` (with `mscratch` pointing at a small save area) and raised a supervisor software interrupt, which `devintr()` recognised as the tick. The comment about software interrupts dates from then, and [the timer chapter](/riscv-timers-clint-and-sstc#relay) describes that relay. The xv6 of the RISC-V book already uses Sstc, but its `timerinit()` also sets `MIE_STIE` in `mie`; the current code relies on the `sie` write in `start()`, which sets the same bit, because `sie` is the supervisor view of `mie` for delegated interrupts.
>
> **Tours of the same path.** The site's tours [traps inside the kernel](https://xv6.jyotiprakash.org/tours/08-traps-inside-the-kernel.html) and [from a timer tick to a context switch](https://xv6.jyotiprakash.org/tours/11-timer-tick-to-context-switch.html) walk through this chapter's code line by line, and its concept pages explain [interrupts](xv6:concept/interrupts), [the timer interrupt](xv6:concept/timer-interrupt) and [trap handling](xv6:concept/trap-handling).

<Quiz id="q7" />

## Lab: counting where the ticks land {#lab}

The lab runs on your own checkout of xv6. It counts the timer interrupts that each hart takes, and for every timer interrupt that enters `kerneltrap()` it records whether it landed on a process's kernel stack or on the scheduler stack.

**Read.** `kerneltrap()`'s timer test, the scheduler window above, and the timer branch at [line 85 of `usertrap()`](xv6:kernel/trap.c#L85), which yields without any test, because a trap from user mode always has a process.

**Change.** In `kernel/trap.c`, declare a counter per hart and a two-element counter for kernel timer traps:

```diff id="lab-diff-decl"
--- a/kernel/trap.c
+++ b/kernel/trap.c
@@ -8,6 +8,8 @@
 
 struct spinlock tickslock;
 uint ticks;
+uint hartticks[NCPU]; // timer interrupts taken by each hart
+uint kticks[2];       // timer traps in kerneltrap: [0] process, [1] scheduler
 
 extern char trampoline[], uservec[];
 
```

Then count in `kerneltrap()` and in `clockintr()`. The comparison `myproc() == 0` is 1 exactly when the trap landed on the scheduler stack, so it can serve as the index:

```diff id="lab-diff-trap"
@@ -153,6 +155,9 @@
     panic("kerneltrap");
   }
 
+  if (which_dev == 2)
+    __atomic_fetch_add(&kticks[myproc() == 0], 1, __ATOMIC_RELAXED);
+
   // give up the CPU if this is a timer interrupt.
   if (which_dev == 2 && myproc() != 0)
     yield();
@@ -166,6 +171,8 @@
 void
 clockintr()
 {
+  hartticks[cpuid()]++;
+
   if (cpuid() == 0) {
     acquire(&tickslock);
     ticks++;
```

Each hart writes only its own element of `hartticks`, with interrupts off, so a plain increment is safe there. All harts share `kticks`, so it is incremented atomically. Print the counters at the top of `procdump()` in `kernel/proc.c`, which the console calls when you press Ctrl-P:

```diff id="lab-diff-proc"
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -688,8 +688,12 @@
   };
   struct proc *p;
   char *state;
+  extern uint hartticks[NCPU], kticks[2];
 
-  printk("\n");
+  printk("\nticks %d: kernel %d, scheduler %d\n", ticks, kticks[0], kticks[1]);
+  for (int i = 0; i < NCPU; i++)
+    if (hartticks[i])
+      printk("hart %d: %d timer interrupts\n", i, hartticks[i]);
   for (p = proc; p < &proc[NPROC]; p++) {
     if (p->state == UNUSED)
       continue;
```

**Run.** Add `tick10.c` from the [timer path](#timer-path) and `spin.c` to `user/` and to `UPROGS` in the `Makefile`. `spin` keeps the CPU busy for a number of ticks by calling `uptime()` in a loop:

```c title="spin.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  int n = argc > 1 ? atoi(argv[1]) : 20;
  int t0 = uptime();
  while (uptime() - t0 < n)
    ;
  printf("spun for %d ticks\n", n);
  exit(0);
}
```

Boot with `make qemu CPUS=1`, run `spin 20` and then `tick10`, and press Ctrl-P. Then quit QEMU, boot with the default three harts, run `tick10` and press Ctrl-P again.

**Observe.** With one hart, `ticks` counts every timer interrupt since boot, so the interrupts that landed in user mode are `ticks` minus the two counters. With three harts, the per-hart lines show each hart taking about as many timer interrupts as `ticks` counts.

> [!REALRUN] On a real machine
> One run on one hart:
>
> ```text id="lab-out"
> $ spin 20
> spun for 20 ticks
> $ tick10
> pause(10) took 10 ticks
> $
> ticks 31: kernel 12, scheduler 11
> hart 0: 31 timer interrupts
> 1 sleep  init
> 2 run    sh
> ```
>
> `spin` spends much of its time inside the `uptime()` system call, where `usertrap()` has turned interrupts on, so many of its ticks interrupted kernel code on its own kernel stack instead of user code. The ten ticks of `pause(10)` found nothing to run and landed on the scheduler stack. The shell shows as running because the Ctrl-P interrupt arrived while it was on the CPU. And one run on three harts:
>
> ```text id="lab3-out"
> $ tick10
> pause(10) took 10 ticks
> $
> ticks 11: kernel 0, scheduler 33
> hart 0: 11 timer interrupts
> hart 1: 11 timer interrupts
> hart 2: 11 timer interrupts
> 1 sleep  init
> 2 run    sh
> ```
>
> Every hart took as many timer interrupts as `ticks` counts, and in this run every one of them landed on a scheduler stack, because each hart was idle whenever its timer fired. The numbers change from run to run.

**Check.** Predict what changes in each case, then try it.

1. `spin.c` calls `uptime()` only once every million loop iterations.
2. You run `tick10` twice in a row on one hart.
3. `clockintr()` increments `ticks` on every hart, and you run `tick10` on three harts.

> [!SOLUTION] Show solution
>
> 1. `spin` now spends almost all of its time in user mode, so its ticks enter through `usertrap()`. `ticks` minus the two kernel counters grows by about 20, and the kernel count hardly moves.
> 2. Each run sleeps for 10 ticks with nothing else to run, so the scheduler count rises by about 10 per run.
> 3. `ticks` grows three times as fast, so `pause(10)` lasts about a third of a second, and `tick10` still prints about 10, because it measures in the same inflated ticks.

<Quiz id="q8" />

The next chapter, [struct proc and the process table](/xv6-struct-proc), looks at the process that `myproc()` returns: its fields, its six states and how `allocproc()` prepares a new one. The switch that `yield()` starts is read in [the scheduler chapter](/xv6-scheduler-and-swtch).
