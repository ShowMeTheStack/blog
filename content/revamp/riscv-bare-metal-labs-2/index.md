---
title: "Bare-Metal Labs II: a Timer Driver, PMP and a Page-Table Builder"
slug: "riscv-bare-metal-labs-2"
date: "2026-12-22"
updated: "2026-12-22"
description: "Four bare-metal RISC-V labs on QEMU: a periodic timer in supervisor mode (with Sstc and with the CLINT relay), a PMP setup that denies a page and then allows it, an Sv39 page-table builder that takes a page fault on purpose, and two user-mode tasks switched by the timer."
tags: [risc-v, bare-metal, timer-interrupts, sstc, clint, pmp, page-tables, sv39, context-switch, labs]
series: "RISC-V"
series_order: 30
teaches: [lab-timer-driver, lab-pmp-config, lab-page-table-builder, lab-two-task-switch]
mentions: [clint-mtime-mtimecmp, sstc-stimecmp, tor-na4-napot, sv39-walk, tlb-and-sfence-vma, menvcfg-stce, mcounteren, pmp-lock-bit, pmp-check-order, superpages, pte-a-d-bits, satp-format, page-fault-causes, trap-handler-context-save, medeleg-mideleg, mret-sret]
prerequisites: [riscv-bare-metal-labs-1]
merged_from: []
---

This chapter continues [Bare-Metal Labs I](/riscv-bare-metal-labs-1) with three more programs that run with nothing underneath them: a timer driver (Lab 5), a Physical Memory Protection setup (Lab 6) and an Sv39 page-table builder (Lab 7). A closing exercise then joins the timer to a trap handler that saves every register, so that two user-mode tasks take turns on one hart.

All the programs share one shape. On QEMU's virt machine, started with `-bios none`, the hart runs a few instructions of the boot ROM at 0x1000 and jumps to 0x80000000 in machine mode (M-mode). The program configures what it needs from M-mode, drops to supervisor mode (S-mode) with `mret`, and does the lab's real work there, where an operating system kernel would run. The output shown under each program is what it printed on QEMU.

**Prerequisites:** [Bare-Metal Labs I](/riscv-bare-metal-labs-1) for [the startup code, the UART](/riscv-bare-metal-labs-1#lab2) and [a first trap handler](/riscv-bare-metal-labs-1#lab4). The mechanisms come from the chapters on [timer interrupts](/riscv-timers-clint-and-sstc), [Physical Memory Protection](/riscv-pmp), [Sv39 page tables](/riscv-sv39-page-tables), [satp and page faults](/riscv-satp-tlb-and-page-faults) and [trap entry and return](/riscv-trap-entry-and-return); each lab recalls only the facts it needs.

## The code every lab starts from {#harness}

Each lab is one C file, compiled with the bare-metal cross compiler and linked with a script that puts the section `.text.init` first, at 0x80000000, and defines a symbol `_stack_top` above the program's data. Every file begins with the same lines.

<details><summary>The shared start code</summary>

```c id="harness"
#define UART 0x10000000UL
#define csrr(r) ({ unsigned long v; asm volatile("csrr %0, " #r : "=r"(v)); v; })
#define csrw(r, v) asm volatile("csrw " #r ", %0" : : "r"((unsigned long)(v)))
#define csrs(r, v) asm volatile("csrs " #r ", %0" : : "r"((unsigned long)(v)))
#define csrc(r, v) asm volatile("csrc " #r ", %0" : : "r"((unsigned long)(v)))

asm(".pushsection .text.init, \"ax\"\n"
    ".globl _start\n"
    "_start: la sp, _stack_top\n"
    "        call main\n"
    "        j pass\n"
    ".include \"exit.S\"\n"
    ".popsection\n");
void pass(void) __attribute__((noreturn));  /* exit.S: power off */

static void put(const char *s)
{
  volatile unsigned char *u = (unsigned char *)UART;
  for (; *s; s++) {
    while ((u[5] & 0x20) == 0)          /* wait until THR is empty */
      ;
    u[0] = *s;
  }
}

static void putnum(unsigned long n, unsigned long base)
{
  char buf[24];
  int i = 23;
  buf[i] = 0;
  do {
    buf[--i] = "0123456789abcdef"[n % base];
    n /= base;
  } while (n);
  if (base == 16) {
    buf[--i] = 'x';
    buf[--i] = '0';
  }
  put(&buf[i]);
}
```

</details>

The four macros read, write, set and clear a control and status register (CSR) by name. `csrs` and `csrc` change only the given bits, so a lab can change one field without disturbing the others. `_start` gives the program a stack and calls `main`. When `main` returns, `_start` jumps to `pass`, a short assembly routine in `exit.S` that stores the value 0x5555 to QEMU's test device at 0x100000, which powers the machine off. `put` writes characters to the 16550 UART at 0x10000000: it waits until bit 5 of the line status register (offset 5) says the transmit holding register is empty, then stores the character at offset 0. `putnum` prints a number in decimal or hexadecimal.

Three conventions recur in every lab.

- **Dropping to S-mode.** `mret` jumps to the address in `mepc` and switches to the privilege mode stored in the MPP field of `mstatus` (bits 12:11, where 01 means S). Every `main` therefore clears MPP, sets it to 01, writes the S-mode entry point into `mepc` and executes `mret`.
- **Trap handlers in C.** GCC's `interrupt("machine")` and `interrupt("supervisor")` attributes turn a C function into a trap handler that saves every register it uses and returns with `mret` or `sret`. The attribute `aligned(4)` is needed because the two low bits of `mtvec` and `stvec` select the vectoring mode, so a handler's address must have them clear.
- **A PMP entry for S-mode.** QEMU implements PMP, and on a hart with at least one PMP entry an S-mode or U-mode access that matches no entry fails, even while every entry is off. That includes S-mode's very first instruction fetch. The timer, page-table and task programs therefore open all of memory to S-mode and U-mode with two CSR writes, followed by `sfence.vma`, which the privileged specification asks for after every change to the PMP settings on a hart with virtual memory. [Lab 6](#lab-pmp) explains the encoding.

> [!DEEPER] Going deeper
> A trap handler that calls another function has to assume that the callee may change any caller-saved register, so GCC saves all of them in the handler's prologue, the floating-point temporaries and `fcsr` included. On QEMU's virt machine [`mstatus.FS`](/riscv-floating-point-f-and-d#fs) starts at Off, and while FS is Off every floating-point instruction, those saves included, raises an illegal-instruction exception. A handler that called `put` would therefore trap on its own first lines. The `interrupt` handlers in this chapter call nothing and only record values in global variables; the printing happens in ordinary code. A handler that must print can run once M-mode has set FS to Initial, or it can be written in assembly.
>
> [From assembly to executable](/riscv-assembly-to-executable#linker-script) has a linker script of this kind; Lab 2's `hello.ld` spells the symbol `__stack_top`. Unlike Lab 2's `start.S`, this `_start` leaves `.bss` uncleared and relies on QEMU's zeroed RAM, as [Lab 2](/riscv-bare-metal-labs-1#lab2) noted; on a real board, add the clearing loop.
>
> The programs name `menvcfg` and `stimecmp` directly, which needs an assembler that knows these CSRs. With an older assembler, write the CSR numbers 0x30A (`menvcfg`) and 0x14D (`stimecmp`) instead.

## Lab 5: a periodic timer {#lab-timer}

**Objective.** Take a timer interrupt in S-mode every 100 ms, count the ticks, print each one and stop after three.

The privileged specification leaves the rate of the `time` counter to the platform. QEMU's virt machine advances it at 10 MHz and says so in [its device tree](/riscv-boot-sbi-and-device-trees#device-tree), so 100 ms is $0.1 \times 10^{7} = 10^{6}$ ticks of the counter, the `INTERVAL` of 1000000 in the programs. There are two ways to deliver the interrupts to S-mode. With the Sstc extension, S-mode programs its own deadline. Without Sstc, only M-mode owns a timer comparator, and M-mode has to pass each tick down to S-mode. The lab builds both, and Figure 1 compares them.

![Two columns of boxes. Left, the path with Sstc: time reaches stimecmp, STIP becomes 1 and the hart traps to S-mode with code 5; s_trap writes a new stimecmp, STIP drops to 0, sret. Right, the CLINT relay: mtime reaches mtimecmp, MTIP becomes 1 and the hart traps to M-mode with code 7; m_timer moves mtimecmp forward, sets SSIP and executes mret; the hart traps to S-mode with code 1; s_trap clears SSIP and executes sret.](figures/timer-paths.svg)
*Figure 1. One timer tick on each path. With Sstc the tick is a single trap into S-mode. With the relay it is two traps, first into M-mode and then into S-mode.*

### The Sstc way {#timer-sstc}

[Sstc](/riscv-timers-clint-and-sstc#sstc) adds a CSR called `stimecmp`. The hart compares it with `time`, and while `time` is greater than or equal to `stimecmp` (as unsigned numbers) STIP, the supervisor timer interrupt pending bit, is 1. Three settings made in M-mode let S-mode use it.

- [`menvcfg.STCE`](/riscv-timers-clint-and-sstc#enable-bits) (bit 63) switches `stimecmp` on. While STCE is 0, an S-mode access to `stimecmp` is an illegal instruction.
- `mcounteren.TM` (bit 1) lets S-mode read `time` and access `stimecmp`. While TM is 0, those accesses from S-mode are illegal instructions as well.
- Bit 5 of `mideleg` delegates the supervisor timer interrupt to S-mode, so the trap goes through `stvec` and fills the S-mode CSRs.

S-mode then enables the interrupt for itself: bit 5 of `sie` (STIE) enables this one interrupt, and bit 1 of `sstatus` (SIE) is S-mode's global enable.

```c id="sstc-key"
#define INTERVAL 1000000UL              /* 100 ms at 10 MHz */
volatile unsigned long ticks, cause;
void s_main(void);

__attribute__((interrupt("supervisor"), aligned(4)))
void s_trap(void)
{
  cause = csrr(scause);
  csrw(stimecmp, csrr(time) + INTERVAL);  /* next deadline; STIP drops */
  ticks++;
}

int main(void)                          /* M-mode, called by _start */
{
  csrw(pmpaddr0, 0x3fffffffffffffUL);   /* TOR up to the top of memory */
  csrw(pmpcfg0, 0xf);                   /* R, W, X for S and U */
  asm volatile("sfence.vma zero, zero");  /* PMP changed */
  csrs(menvcfg, 1UL << 63);             /* STCE: turn stimecmp on */
  csrs(mcounteren, 1UL << 1);           /* TM: S may read time */
  csrs(mideleg, 1UL << 5);              /* STI is taken in S */
  csrc(mstatus, 3UL << 11);
  csrs(mstatus, 1UL << 11);             /* MPP = S */
  csrw(mepc, s_main);
  asm volatile("mret");
  return 0;
}
```

The handler records `scause` and writes a deadline one interval past the current time. That write is also the acknowledgement: STIP follows the comparison, so once `stimecmp` lies in the future STIP is 0 again, and `sret` returns to the interrupted code without trapping straight back. `s_main`, in the full program, sets `stvec`, writes the first deadline, sets STIE and SIE, and waits in a loop of `wfi` (wait for interrupt) instructions, printing whenever the tick count has changed. It prints three lines, `S: tick 1` to `S: tick 3`, each reporting 1 for the interrupt bit of `scause` (bit 63) and 5 for the code, the supervisor timer interrupt. Printing in `s_main` keeps the handler free of function calls, for the reason given in the box above.

<details><summary>Full program and output</summary>

```c id="sstc-full"
/* Lab 5, Sstc path: S-mode gets a timer interrupt every 100 ms. */
#define UART 0x10000000UL
#define csrr(r) ({ unsigned long v; asm volatile("csrr %0, " #r : "=r"(v)); v; })
#define csrw(r, v) asm volatile("csrw " #r ", %0" : : "r"((unsigned long)(v)))
#define csrs(r, v) asm volatile("csrs " #r ", %0" : : "r"((unsigned long)(v)))
#define csrc(r, v) asm volatile("csrc " #r ", %0" : : "r"((unsigned long)(v)))

asm(".pushsection .text.init, \"ax\"\n"
    ".globl _start\n"
    "_start: la sp, _stack_top\n"
    "        call main\n"
    "        j pass\n"
    ".include \"exit.S\"\n"
    ".popsection\n");
void pass(void) __attribute__((noreturn));  /* exit.S: power off */

static void put(const char *s)
{
  volatile unsigned char *u = (unsigned char *)UART;
  for (; *s; s++) {
    while ((u[5] & 0x20) == 0)          /* wait until THR is empty */
      ;
    u[0] = *s;
  }
}

static void putnum(unsigned long n, unsigned long base)
{
  char buf[24];
  int i = 23;
  buf[i] = 0;
  do {
    buf[--i] = "0123456789abcdef"[n % base];
    n /= base;
  } while (n);
  if (base == 16) {
    buf[--i] = 'x';
    buf[--i] = '0';
  }
  put(&buf[i]);
}

#define INTERVAL 1000000UL              /* 100 ms at 10 MHz */
volatile unsigned long ticks, cause;
void s_main(void);

__attribute__((interrupt("supervisor"), aligned(4)))
void s_trap(void)
{
  cause = csrr(scause);
  csrw(stimecmp, csrr(time) + INTERVAL);  /* next deadline; STIP drops */
  ticks++;
}

int main(void)                          /* M-mode, called by _start */
{
  csrw(pmpaddr0, 0x3fffffffffffffUL);   /* TOR up to the top of memory */
  csrw(pmpcfg0, 0xf);                   /* R, W, X for S and U */
  asm volatile("sfence.vma zero, zero");  /* PMP changed */
  csrs(menvcfg, 1UL << 63);             /* STCE: turn stimecmp on */
  csrs(mcounteren, 1UL << 1);           /* TM: S may read time */
  csrs(mideleg, 1UL << 5);              /* STI is taken in S */
  csrc(mstatus, 3UL << 11);
  csrs(mstatus, 1UL << 11);             /* MPP = S */
  csrw(mepc, s_main);
  asm volatile("mret");
  return 0;
}

#define NTICKS 3

void s_main(void)
{
  csrw(stvec, s_trap);
  csrw(stimecmp, csrr(time) + INTERVAL);  /* first deadline */
  csrs(sie, 1UL << 5);                  /* STIE */
  csrs(sstatus, 1UL << 1);              /* SIE */
  for (unsigned long seen = 0; seen < NTICKS;) {
    asm volatile("wfi");
    if (ticks != seen) {
      seen = ticks;
      put("S: tick ");
      putnum(seen, 10);
      put(", scause interrupt bit ");
      putnum(cause >> 63, 10);
      put(", code ");
      putnum(cause & 0xff, 10);
      put("\n");
    }
  }
  pass();
}
```

```text id="sstc-out"
S: tick 1, scause interrupt bit 1, code 5
S: tick 2, scause interrupt bit 1, code 5
S: tick 3, scause interrupt bit 1, code 5
```

</details>

> [!DEEPER] Going deeper
> The specification guarantees that a change in the comparison reaches STIP eventually, but not necessarily at once. A handler that writes `stimecmp` and returns immediately may therefore, on some hardware, take one spurious timer interrupt, and the specification asks all software to tolerate that. In this program a spurious interrupt would count an extra tick. A kernel that must not miscount compares `time` with the deadline it set before it treats an interrupt as a tick.

**Problem 1.** In the Sstc program, delete the line of `s_trap` that writes `stimecmp`. What does the program print?

> [!SOLUTION] Show solution
> 1. After the first deadline passes, `time` stays greater than `stimecmp`, because nothing moves `stimecmp` forward again.
> 2. STIP therefore stays at 1. When `s_trap` returns, `sret` sets SIE back to 1, and the interrupt is still pending and enabled, so the hart traps again before it executes another instruction of `s_main`.
> 3. The handler runs back to back and `ticks` keeps growing, but `s_main` never reaches its `put` call. The program prints nothing and never powers off.

<Quiz id="q1" />

### The CLINT relay {#timer-relay}

Without Sstc the only timer comparator belongs to M-mode. QEMU's virt machine has a CLINT (core-local interruptor) whose `mtime` register is at 0x200bff8 and whose comparator for hart $h$ is at $\texttt{0x2004000} + 8h$, one 8-byte `mtimecmp` per hart. While `mtime` is greater than or equal to `mtimecmp`, MTIP, the machine timer interrupt pending bit (bit 7 of `mip`), is 1. S-mode cannot clear MTIP: the bit is read-only in `mip` and drops only when `mtimecmp` is rewritten. QEMU does not let M-mode delegate this interrupt at all (bit 7 of `mideleg` stays 0 whatever is written to it), so the trap always goes to M-mode.

The relay therefore needs two handlers. The M-mode handler moves `mtimecmp` forward, which clears MTIP, and then raises a supervisor software interrupt by setting SSIP (bit 1 of `mip`). The supervisor software interrupt can be delegated, with bit 1 of `mideleg`. As soon as the M-mode handler returns with `mret`, the hart takes a second trap, this time into S-mode, where the S-mode handler clears SSIP through `sip` and counts the tick.

```c id="clint-key"
#define MTIME ((volatile unsigned long *)0x200bff8UL)
#define MTIMECMP ((volatile unsigned long *)0x2004000UL)  /* hart 0 */
volatile unsigned long ticks, cause;
void s_main(void);

__attribute__((interrupt("machine"), aligned(4)))
void m_timer(void)
{
  *MTIMECMP += INTERVAL;                /* next deadline; MTIP drops */
  csrs(mip, 1UL << 1);                  /* raise SSIP for S-mode */
}

__attribute__((interrupt("supervisor"), aligned(4)))
void s_trap(void)
{
  cause = csrr(scause);
  csrc(sip, 1UL << 1);                  /* acknowledge: clear SSIP */
  ticks++;
}
```

`main` writes the first deadline into `mtimecmp`, points `mtvec` at `m_timer`, sets MTIE (bit 7 of `mie`) and delegates the supervisor software interrupt. `s_main` sets SSIE (bit 1 of `sie`) and SIE. The program prints the same three lines as the Sstc version, with code 1, the supervisor software interrupt, in place of code 5.

The program never sets `mstatus.MIE`, and `m_timer` runs anyway. A mode's [global enable bit](/riscv-trap-causes#pending-and-enabled) only matters while the hart runs in that mode. While the hart runs in S-mode, a pending machine-level interrupt that is enabled in `mie` is always taken, whatever `mstatus.MIE` says, because M-mode outranks the running code. In the other direction, an interrupt delegated to S-mode is never taken while the hart runs in M-mode. That is why the SSIP set inside `m_timer` waits until `mret` has returned to S-mode.

<details><summary>Full program and output</summary>

```c id="clint-full"
/* Lab 5, CLINT relay: M-mode passes each tick to S as an SSI. */
#define UART 0x10000000UL
#define csrr(r) ({ unsigned long v; asm volatile("csrr %0, " #r : "=r"(v)); v; })
#define csrw(r, v) asm volatile("csrw " #r ", %0" : : "r"((unsigned long)(v)))
#define csrs(r, v) asm volatile("csrs " #r ", %0" : : "r"((unsigned long)(v)))
#define csrc(r, v) asm volatile("csrc " #r ", %0" : : "r"((unsigned long)(v)))

asm(".pushsection .text.init, \"ax\"\n"
    ".globl _start\n"
    "_start: la sp, _stack_top\n"
    "        call main\n"
    "        j pass\n"
    ".include \"exit.S\"\n"
    ".popsection\n");
void pass(void) __attribute__((noreturn));  /* exit.S: power off */

static void put(const char *s)
{
  volatile unsigned char *u = (unsigned char *)UART;
  for (; *s; s++) {
    while ((u[5] & 0x20) == 0)          /* wait until THR is empty */
      ;
    u[0] = *s;
  }
}

static void putnum(unsigned long n, unsigned long base)
{
  char buf[24];
  int i = 23;
  buf[i] = 0;
  do {
    buf[--i] = "0123456789abcdef"[n % base];
    n /= base;
  } while (n);
  if (base == 16) {
    buf[--i] = 'x';
    buf[--i] = '0';
  }
  put(&buf[i]);
}

#define INTERVAL 1000000UL              /* 100 ms at 10 MHz */
#define MTIME ((volatile unsigned long *)0x200bff8UL)
#define MTIMECMP ((volatile unsigned long *)0x2004000UL)  /* hart 0 */
volatile unsigned long ticks, cause;
void s_main(void);

__attribute__((interrupt("machine"), aligned(4)))
void m_timer(void)
{
  *MTIMECMP += INTERVAL;                /* next deadline; MTIP drops */
  csrs(mip, 1UL << 1);                  /* raise SSIP for S-mode */
}

__attribute__((interrupt("supervisor"), aligned(4)))
void s_trap(void)
{
  cause = csrr(scause);
  csrc(sip, 1UL << 1);                  /* acknowledge: clear SSIP */
  ticks++;
}

int main(void)                          /* M-mode, called by _start */
{
  csrw(pmpaddr0, 0x3fffffffffffffUL);   /* TOR up to the top of memory */
  csrw(pmpcfg0, 0xf);                   /* R, W, X for S and U */
  asm volatile("sfence.vma zero, zero");  /* PMP changed */
  *MTIMECMP = *MTIME + INTERVAL;        /* first deadline */
  csrw(mtvec, m_timer);
  csrs(mie, 1UL << 7);                  /* MTIE */
  csrs(mideleg, 1UL << 1);              /* SSI is taken in S */
  csrc(mstatus, 3UL << 11);
  csrs(mstatus, 1UL << 11);             /* MPP = S */
  csrw(mepc, s_main);
  asm volatile("mret");
  return 0;
}

#define NTICKS 3

void s_main(void)
{
  csrw(stvec, s_trap);
  csrs(sie, 1UL << 1);                  /* SSIE */
  csrs(sstatus, 1UL << 1);              /* SIE */
  for (unsigned long seen = 0; seen < NTICKS;) {
    asm volatile("wfi");
    if (ticks != seen) {
      seen = ticks;
      put("S: tick ");
      putnum(seen, 10);
      put(", scause interrupt bit ");
      putnum(cause >> 63, 10);
      put(", code ");
      putnum(cause & 0xff, 10);
      put("\n");
    }
  }
  pass();
}
```

```text id="clint-out"
S: tick 1, scause interrupt bit 1, code 1
S: tick 2, scause interrupt bit 1, code 1
S: tick 3, scause interrupt bit 1, code 1
```

</details>

The relay costs two traps per tick and an M-mode handler that the kernel can neither see nor change, which is why Sstc was added to the architecture.

> [!DEEPER] Going deeper
> - `m_timer` adds the interval to the old deadline, while the Sstc handler adds it to the current time. The relay's ticks therefore stay exactly one interval apart however late the handler runs, and the Sstc version drifts by the handler's latency on every tick. Adding to the old deadline has its own catch: a handler delayed by more than one interval leaves the new deadline in the past and is interrupted again at once, until it has caught up.
> - A kernel on the relay cannot tell a timer tick from a genuine supervisor software interrupt, since both arrive as code 1; it needs a flag that M-mode sets. [The timer chapter's relay](/riscv-timers-clint-and-sstc#relay) avoids that by passing the tick down as STIP and taking each new deadline from S-mode through an `ecall`; this variant keeps the deadline in M-mode. The xv6 teaching kernel used exactly this relay until 2024, when it moved to Sstc.

**Problem 2.** A program on a four-hart machine runs the relay on hart 3. At which address is that hart's `mtimecmp`?

> [!SOLUTION] Show solution
> 1. Each hart has one 8-byte comparator, hart $h$ at $\texttt{0x2004000} + 8h$.
> 2. For hart 3 the offset is $8 \times 3 = 24 = \texttt{0x18}$, so the address is $\texttt{0x2004000} + \texttt{0x18} = \texttt{0x2004018}$.
> 3. A real program reads its hart number from `mhartid` and computes this address at run time.

<Quiz id="q2" />

## Lab 6: PMP, deny and then allow {#lab-pmp}

**Objective.** Keep one 4 KiB page away from S-mode, show the load access fault S-mode gets when it touches the page, let M-mode open the page on request, and find out what [the lock bit](/riscv-pmp#lock) does.

### Three PMP entries {#pmp-entries}

Each PMP entry has an address register `pmpaddrN` and an 8-bit configuration field. On RV64 the CSR `pmpcfg0` holds the configuration fields of entries 0 to 7, one byte each, with entry 0 in the low byte. In each byte, bits 0, 1 and 2 are the permissions R, W and X, bits 4:3 are the matching mode A (0 OFF, 1 TOR, 2 NA4, 3 NAPOT), and bit 7 is the lock bit L.

On every access the hardware looks for the lowest-numbered entry whose region contains the address, and [that entry alone decides](/riscv-pmp#check). For S-mode and U-mode its R, W and X bits give the answer. M-mode ignores the entry unless L is set. If no entry matches, M-mode is allowed and S-mode and U-mode are denied.

The lab uses three entries, all in [NAPOT mode](/riscv-pmp#napot) (naturally aligned power of two):

| Entry | Region | cfg byte | Effect |
|---|---|---|---|
| 0 | the secret page, 4 KiB at 0x80400000 | 0x18, later 0x19 | S-mode denied; later S-mode may read |
| 1 | the locked page, 4 KiB at 0x80600000 | 0x98 | locked: denied to every mode |
| 2 | all of memory | 0x1f | read, write and execute for S-mode |

NAPOT is 3 in bits 4:3, which is $3 \times 2^{3} = 24 = \texttt{0x18}$. Adding R (bit 0) gives 0x19, adding R, W and X gives 0x1f, and adding L (bit 7, 0x80) to 0x18 gives 0x98; with entry 0 in the low byte, the three bytes together make 0x1f9818, the value the program writes to `pmpcfg0`.

A NAPOT entry packs the base and the size into one register. `pmpaddr` holds bits 55:2 of a physical address, so the base is shifted right by 2, and the size is written as a run of ones at the bottom: $k$ trailing ones describe a region of $2^{k+3}$ bytes. For 4096 bytes, $k = 12 - 3 = 9$, which is the value 0x1ff, so

$$
\begin{aligned}
\text{pmpaddr0} &= (\texttt{0x80400000} \gg 2)\\
&\qquad \mid (4096/8 - 1)\\
&= \texttt{0x20100000} \mid \texttt{0x1ff}.
\end{aligned}
$$

The program's macro `NAPOT(base, size)` computes this. It is correct only when the base is a multiple of the size, because the shifted base must have zeros where the ones go. Entry 2 holds 0x3fffffffffffff, all 54 bits set, the largest NAPOT region, which covers every physical address.

![A vertical strip of physical memory whose heights are not to scale. From the top: more RAM under entry 2, cfg 0x1f; the locked page at 0x80600000, 4 KiB, entry 1, cfg 0x98, denied to M-mode and S-mode; more RAM under entry 2; the secret page at 0x80400000, 4 KiB, entry 0, cfg 0x18 and after the ecall 0x19, open to M-mode and denied to S-mode until the ecall grants R; the program's code, data and stack at 0x80000000 under entry 2; and the devices below RAM under entry 2.](figures/pmp-map.svg)
*Figure 2. The PMP regions of Lab 6. The lowest-numbered matching entry decides, so the two pages are carved out of entry 2's catch-all region.*

![The NAPOT encoding of a 4 KiB region at 0x80400000: the base shifted right by 2 is 0x20100000, whose low 9 bits are zero. ORing in 0x1ff sets those 9 bits to one and gives pmpaddr0. The low 12 bits of pmpaddr0 are drawn as cells: three zeros, then nine ones. 9 trailing ones describe 2 to the power 12, 4096 bytes.](figures/napot.svg)
*Figure 3. A NAPOT `pmpaddr` value: the shifted base, then $k$ ones that give the size $2^{k+3}$.*

`main` stores a value in the secret page, writes the three entries and `mtvec`, runs the lock experiment described [below](#pmp-lock), delegates load access faults and drops to S-mode:

```c id="pmp-main"
int main(void)                          /* M-mode, called by _start */
{
  *(volatile unsigned long *)SECRET = 42;
  csrw(pmpaddr0, NAPOT(SECRET, 4096));
  csrw(pmpaddr1, NAPOT(LOCKED, 4096));
  csrw(pmpaddr2, 0x3fffffffffffffUL);   /* NAPOT: everything */
  csrw(pmpcfg0, 0x1f9818);              /* cfg2 0x1f, cfg1 0x98, cfg0 0x18 */
  asm volatile("sfence.vma zero, zero");  /* PMP changed */
  csrw(mtvec, m_trap);
  *(volatile unsigned long *)LOCKED = 1;  /* faults, even in M-mode */
  report("M: store to the locked page", mcause_seen, mtval_seen);
  csrc(pmpcfg0, 0xffUL << 8);           /* try to clear entry 1 */
  put("M: pmpcfg0 after clearing entry 1 = ");
  putnum(csrr(pmpcfg0), 16);
  put("\n");
  csrs(medeleg, 1UL << 5);              /* load access faults go to S */
  csrc(mstatus, 3UL << 11);
  csrs(mstatus, 1UL << 11);             /* MPP = S */
  csrw(mepc, s_main);
  asm volatile("mret");
  return 0;
}
```

Storing 42 into the secret page works whether it happens before or after the entries are written, because entry 0 has L clear and M-mode ignores it.

**Problem 3.** Give `pmpaddr0` and the configuration byte for an entry over the 64 KiB region starting at 0x80400000 that lets S-mode read and write but not execute.

> [!SOLUTION] Show solution
> 1. The base must be a multiple of the size: $\texttt{0x80400000} = 2^{31} + 2^{22}$, and both terms are multiples of $2^{16} = 65536$, so NAPOT can describe the region.
> 2. The number of trailing ones is $k = \log_2 65536 - 3 = 16 - 3 = 13$, which is $2^{13} - 1 = \texttt{0x1fff}$:
>
>    $$\text{pmpaddr0} = \texttt{0x20100000} \mid \texttt{0x1fff}.$$
>
> 3. The configuration byte is NAPOT plus R and W: $\texttt{0x18} + 1 + 2 = \texttt{0x1b}$.

<Quiz id="q3" />

### Deny, then allow {#pmp-deny-allow}

`s_main` loads from the secret page. Entry 0 matches first and gives S-mode nothing, so the load raises a load access fault, exception code 5, with the faulting address in `stval`. Because `main` set bit 5 of `medeleg`, the fault goes to the S-mode handler rather than to M-mode. The handler records `scause` and `stval` and moves `sepc` past the load, so that `s_main` continues after it.

Moving `sepc` past an instruction requires its length. With the compressed extension a load may be a 2-byte instruction, so the program's macro `INSN_LEN` reads the instruction's two low bits: 11 means a 4-byte instruction, and anything else a 2-byte one. A handler that always added 4 would land in the middle of the next instruction after a compressed load.

Next, S-mode asks for access with `ecall`. An environment call from S-mode is exception 9, which `main` did not delegate, so it traps to `m_trap` in M-mode. The handler sets the R bit of entry 0 with `csrs(pmpcfg0, 1)`, executes `sfence.vma`, and returns past the `ecall`. The second load then succeeds. The whole output of the program:

```text id="pmp-out"
M: store to the locked page: cause 7, tval 0x80600000
M: pmpcfg0 after clearing entry 1 = 0x1f9818
S: load from the secret page: cause 5, tval 0x80400000
S: after the ecall the same load reads 42
```

The first two lines come from the lock experiment in the next section. The last two are the deny and the allow: code 5 with the secret page's address as the trap value, and then the 42 that `main` stored. QEMU writes the faulting address into `mtval` and `stval`; the specification also allows an implementation that writes zero there instead, so portable code does not rely on it.

<details><summary>Full program</summary>

```c id="pmp-full"
/* Lab 6: PMP denies a page to S, then allows it; a lock binds M. */
#define UART 0x10000000UL
#define csrr(r) ({ unsigned long v; asm volatile("csrr %0, " #r : "=r"(v)); v; })
#define csrw(r, v) asm volatile("csrw " #r ", %0" : : "r"((unsigned long)(v)))
#define csrs(r, v) asm volatile("csrs " #r ", %0" : : "r"((unsigned long)(v)))
#define csrc(r, v) asm volatile("csrc " #r ", %0" : : "r"((unsigned long)(v)))

asm(".pushsection .text.init, \"ax\"\n"
    ".globl _start\n"
    "_start: la sp, _stack_top\n"
    "        call main\n"
    "        j pass\n"
    ".include \"exit.S\"\n"
    ".popsection\n");
void pass(void) __attribute__((noreturn));  /* exit.S: power off */

static void put(const char *s)
{
  volatile unsigned char *u = (unsigned char *)UART;
  for (; *s; s++) {
    while ((u[5] & 0x20) == 0)          /* wait until THR is empty */
      ;
    u[0] = *s;
  }
}

static void putnum(unsigned long n, unsigned long base)
{
  char buf[24];
  int i = 23;
  buf[i] = 0;
  do {
    buf[--i] = "0123456789abcdef"[n % base];
    n /= base;
  } while (n);
  if (base == 16) {
    buf[--i] = 'x';
    buf[--i] = '0';
  }
  put(&buf[i]);
}

#define SECRET 0x80400000UL             /* entry 0: M only at first */
#define LOCKED 0x80600000UL             /* entry 1: locked, no access */
#define NAPOT(base, size) (((base) >> 2) | (((size) >> 3) - 1))
#define INSN_LEN(pc) ((*(volatile unsigned short *)(pc) & 3) == 3 ? 4 : 2)

volatile unsigned long mcause_seen, mtval_seen, scause_seen, stval_seen;

static void report(const char *what, unsigned long cause, unsigned long tval)
{
  put(what);
  put(": cause ");
  putnum(cause, 10);
  put(", tval ");
  putnum(tval, 16);
  put("\n");
}

__attribute__((interrupt("machine"), aligned(4)))
void m_trap(void)
{
  unsigned long cause = csrr(mcause), pc = csrr(mepc);
  if (cause == 9) {                     /* ecall from S: allow reads */
    csrs(pmpcfg0, 1UL << 0);            /* entry 0 gets R */
    asm volatile("sfence.vma zero, zero");
  } else {
    mcause_seen = cause;
    mtval_seen = csrr(mtval);
  }
  csrw(mepc, pc + INSN_LEN(pc));
}

__attribute__((interrupt("supervisor"), aligned(4)))
void s_trap(void)
{
  unsigned long pc = csrr(sepc);
  scause_seen = csrr(scause);
  stval_seen = csrr(stval);
  csrw(sepc, pc + INSN_LEN(pc));        /* skip the faulting load */
}

void s_main(void)
{
  volatile unsigned long *secret = (unsigned long *)SECRET;
  unsigned long v;
  csrw(stvec, s_trap);
  v = *secret;                          /* denied */
  report("S: load from the secret page", scause_seen, stval_seen);
  asm volatile("ecall");                /* ask M for read access */
  v = *secret;                          /* allowed now */
  put("S: after the ecall the same load reads ");
  putnum(v, 10);
  put("\n");
  pass();
}

int main(void)                          /* M-mode, called by _start */
{
  *(volatile unsigned long *)SECRET = 42;
  csrw(pmpaddr0, NAPOT(SECRET, 4096));
  csrw(pmpaddr1, NAPOT(LOCKED, 4096));
  csrw(pmpaddr2, 0x3fffffffffffffUL);   /* NAPOT: everything */
  csrw(pmpcfg0, 0x1f9818);              /* cfg2 0x1f, cfg1 0x98, cfg0 0x18 */
  asm volatile("sfence.vma zero, zero");  /* PMP changed */
  csrw(mtvec, m_trap);
  *(volatile unsigned long *)LOCKED = 1;  /* faults, even in M-mode */
  report("M: store to the locked page", mcause_seen, mtval_seen);
  csrc(pmpcfg0, 0xffUL << 8);           /* try to clear entry 1 */
  put("M: pmpcfg0 after clearing entry 1 = ");
  putnum(csrr(pmpcfg0), 16);
  put("\n");
  csrs(medeleg, 1UL << 5);              /* load access faults go to S */
  csrc(mstatus, 3UL << 11);
  csrs(mstatus, 1UL << 11);             /* MPP = S */
  csrw(mepc, s_main);
  asm volatile("mret");
  return 0;
}
```

</details>

### The lock bit {#pmp-lock}

Before it drops to S-mode, `main` stores to the locked page. Entry 1 has L set, so its permissions bind M-mode too, and with R, W and X all 0 the store raises a store access fault, code 7, in M-mode. That is the first line of the output: `m_trap` records it and returns past the store. `main` then tries to clear entry 1 by clearing byte 1 of `pmpcfg0`. A locked entry ignores writes to its configuration byte and to its `pmpaddr` until the hart is reset, so the second line shows that `pmpcfg0` still holds 0x1f9818 after the attempt.

Locking makes a protection permanent. Early boot code uses it to bind M-mode itself, for example to keep a boot ROM from being written or a region from being executed, and to make sure no later code can undo the setting. Firmware does not need it to protect itself from the kernel: the kernel runs in S-mode and cannot write the PMP registers at all. Once firmware has locked an entry, no later code can change that entry, the firmware's own M-mode code included. It also means that a locked entry cannot make a page "M-mode only". A locked entry with no permissions denies the firmware as well, as the first output line shows. An M-mode-only region is an entry with L, R, W and X all clear, like entry 0 at the start of the lab: S-mode and U-mode are denied, and M-mode ignores the entry.

<Quiz id="q4" />

### Why the catch-all entry is NAPOT {#pmp-catch-all}

A [TOR](/riscv-pmp#tor) (top of range) entry covers the addresses from the previous entry's `pmpaddr` up to its own: entry $i$ matches the addresses $a$ with $\text{pmpaddr}_{i-1} \times 4 \le a < \text{pmpaddr}_{i} \times 4$, and entry 0 uses 0 as its lower bound. The timer, page-table and task programs use a single TOR entry 0 with `pmpaddr0` = 0x3fffffffffffff and `pmpcfg0` = 0xf; the value 0xf is TOR (1 in bits 4:3, which is 8) plus R, W and X (7), so entry 0 covers $0 \le a < \texttt{0x3fffffffffffff} \times 4$, every address except the top 4 bytes of the 56-bit physical address space.

In this lab the catch-all is entry 2. As a TOR entry its lower bound would be `pmpaddr1` times 4, and `pmpaddr1` holds the NAPOT word of the locked page, $(\texttt{0x80600000} \gg 2) \mid \texttt{0x1ff}$. Four times that is $\texttt{0x80600000} + \texttt{0x7fc}$, so every address below it, including the program's code at 0x80000000, would match no entry. A variant of the program with cfg 0x0f for entry 2 shows the result: S-mode's very first instruction fetch after `mret` raises an instruction access fault, and M-mode reports mcause 1 at the first instruction of `s_main`. A NAPOT catch-all has no lower bound to inherit, so it can sit at any index.

<details><summary>Full program of the TOR variant and its output</summary>

```c id="tor-full"
/* Lab 6 variant: the catch-all as a TOR entry at index 2. */
#define UART 0x10000000UL
#define csrr(r) ({ unsigned long v; asm volatile("csrr %0, " #r : "=r"(v)); v; })
#define csrw(r, v) asm volatile("csrw " #r ", %0" : : "r"((unsigned long)(v)))
#define csrs(r, v) asm volatile("csrs " #r ", %0" : : "r"((unsigned long)(v)))
#define csrc(r, v) asm volatile("csrc " #r ", %0" : : "r"((unsigned long)(v)))

asm(".pushsection .text.init, \"ax\"\n"
    ".globl _start\n"
    "_start: la sp, _stack_top\n"
    "        call main\n"
    "        j pass\n"
    ".include \"exit.S\"\n"
    ".popsection\n");
void pass(void) __attribute__((noreturn));  /* exit.S: power off */

static void put(const char *s)
{
  volatile unsigned char *u = (unsigned char *)UART;
  for (; *s; s++) {
    while ((u[5] & 0x20) == 0)          /* wait until THR is empty */
      ;
    u[0] = *s;
  }
}

static void putnum(unsigned long n, unsigned long base)
{
  char buf[24];
  int i = 23;
  buf[i] = 0;
  do {
    buf[--i] = "0123456789abcdef"[n % base];
    n /= base;
  } while (n);
  if (base == 16) {
    buf[--i] = 'x';
    buf[--i] = '0';
  }
  put(&buf[i]);
}

#define SECRET 0x80400000UL
#define LOCKED 0x80600000UL
#define NAPOT(base, size) (((base) >> 2) | (((size) >> 3) - 1))

void s_main(void)
{
  put("S: not reached\n");
  pass();
}

__attribute__((aligned(4), noreturn))
void m_trap(void)                       /* never returns: report and stop */
{
  put("M: trap from S, mcause ");
  putnum(csrr(mcause), 10);
  put(csrr(mepc) == (unsigned long)s_main ? ", at s_main's first instruction\n"
                                           : ", elsewhere\n");
  pass();
}

int main(void)                          /* M-mode, called by _start */
{
  csrw(pmpaddr0, NAPOT(SECRET, 4096));
  csrw(pmpaddr1, NAPOT(LOCKED, 4096));
  csrw(pmpaddr2, 0x3fffffffffffffUL);   /* TOR: from pmpaddr1 * 4 up */
  csrw(pmpcfg0, 0x0f9818);              /* cfg2 0x0f is TOR with R, W, X */
  asm volatile("sfence.vma zero, zero");  /* PMP changed */
  csrw(mtvec, m_trap);
  csrc(mstatus, 3UL << 11);
  csrs(mstatus, 1UL << 11);             /* MPP = S */
  csrw(mepc, s_main);
  asm volatile("mret");
  return 0;
}
```

```text id="tor-out"
M: trap from S, mcause 1, at s_main's first instruction
```

</details>

> [!DEEPER] Going deeper
> - Locking a TOR entry also locks the `pmpaddr` of the entry below it, because that register is the TOR entry's lower bound.
> - PMP applies to the hardware's own accesses too, such as the page-table walks of [Lab 7](#lab-pagetable), which are checked as S-mode accesses. A walk that touches memory S-mode may not access raises an access fault of the original access type (instruction, load or store).
> - On RV64 only the even-numbered `pmpcfg` registers exist: `pmpcfg0` holds entries 0 to 7 and `pmpcfg2` entries 8 to 15. An implementation has 0, 16 or 64 PMP entries, and the lowest-numbered entries are the ones implemented first.
> - The Smepmp extension adds `mseccfg`. With its MML bit set, an entry with L set applies to M-mode only and an entry with L clear to S-mode and U-mode only, so a locked M-mode-only region becomes possible. This lab uses the base rules.

<Quiz id="q5" />

## Lab 7: a page-table builder {#lab-pagetable}

**Objective.** Build Sv39 page tables in M-mode, switch an S-mode program onto them, read and write memory through a mapping at a high virtual address, and take a page fault on purpose.

### The three mappings {#pt-plan}

The program creates three mappings:

1. **All of RAM, identity mapped.** Virtual 0x80000000 to physical 0x80000000, as one 1 GiB leaf at level 2 (a gigapage), readable, writable and executable. The code, the stack and the page tables keep their addresses when translation starts, so the instruction after `mret` is found where it was.
2. **The UART, identity mapped.** One 4 KiB page at 0x10000000, readable and writable, so that S-mode can keep printing.
3. **A high page.** Virtual 0xffffffff80000000 to the physical page at 0x80200000, readable and writable. That physical page then has two virtual addresses: this one, and 0x80200000 through the gigapage.

[Sv39](/riscv-sv39-page-tables#va-split) translates 39-bit virtual addresses. Bits 63:39 must all equal bit 38, and an address that breaks this rule raises a page fault. Below them come three 9-bit indices, VPN[2] (bits 38:30), VPN[1] (bits 29:21) and VPN[0] (bits 20:12), and a 12-bit page offset.

- For the high address, bit 38 and bits 63:39 are all 1, so the address is valid. Bits 38:30 are 1 1111 1110, so VPN[2] = 510, and VPN[1] and VPN[0] are 0.
- For the UART, $\texttt{0x10000000} = 2^{28}$, so VPN[2] = 0, VPN[1] = $2^{28} / 2^{21} = 128$ and VPN[0] = 0.
- For RAM, $\texttt{0x80000000} = 2^{31}$, so VPN[2] = $2^{31} / 2^{30} = 2$.

A 4 KiB mapping needs a level-1 table and a level-0 table below the root, unless an earlier mapping has already created them. The UART and the high page share no tables, since they use root entries 0 and 510, so the program needs $1 + 2 + 2 = 5$ table pages. A bump allocator hands them out one after another from 0x80100000: the root first, then the UART's two tables, then the high page's two. The gigapage needs no table of its own, because its leaf sits in the root.

![The five page-table pages and what they map. The root at PPN 0x80100 has three valid entries. Entry 0 points to a level-1 table at PPN 0x80101, whose entry 128 points to a level-0 table at PPN 0x80102, whose entry 0 maps the UART page at 0x10000000 to itself. Entry 2 is a gigapage leaf for RAM at 0x80000000, with R, W, X, A, D and V. Entry 510 points to a level-1 table at PPN 0x80103, whose entry 0 points to a level-0 table at PPN 0x80104, whose entry 0 maps the data page at 0x80200000, readable and writable.](figures/pt-tree.svg)
*Figure 4. The tables Lab 7 builds. Pointer entries carry only V; leaves carry R, W, X, A, D and V as needed.*

### Building the tables {#pt-build}

```c id="pt-map"
#define PX(level, va) (((va) >> (12 + 9 * (level))) & 0x1ff)
#define PA2PTE(pa) (((unsigned long)(pa) >> 12) << 10)
#define PTE2PA(pte) (((pte) >> 10) << 12)

void map4k(unsigned long *root, unsigned long va, unsigned long pa, int perm)
{
  unsigned long *t = root;
  for (int level = 2; level > 0; level--) {
    unsigned long *pte = &t[PX(level, va)];
    if ((*pte & PTE_V) == 0)
      *pte = PA2PTE(alloc_page()) | PTE_V;  /* pointer: V only, no R/W/X */
    t = (unsigned long *)PTE2PA(*pte);
  }
  t[PX(0, va)] = PA2PTE(pa) | perm | PTE_A | PTE_D | PTE_V;
}

unsigned long *build(void)
{
  unsigned long *root = alloc_page();
  root[PX(2, RAM)] = PA2PTE(RAM) | PTE_R | PTE_W | PTE_X
                     | PTE_A | PTE_D | PTE_V;  /* leaf at level 2 */
  map4k(root, UART, UART, PTE_R | PTE_W);
  map4k(root, HIGH, DATA, PTE_R | PTE_W);
  return root;
}
```

`PX(level, va)` extracts VPN[level]: it shifts the address right by $12 + 9 \times \text{level}$ bits and keeps 9 bits. A PTE stores the physical page number (PPN) from bit 10 upward and the flags in its low bits: V in bit 0, R 1, W 2, X 3, U 4, G 5, A 6 and D 7. `PA2PTE` therefore shifts a physical address right by 12 and then left by 10, and `PTE2PA` undoes that. `alloc_page`, in the full program, returns the next 4 KiB page of the pool, filled with zeros, so every entry of a fresh table starts invalid.

`map4k` walks levels 2 and 1. Whenever the entry for the next level is invalid, it takes a fresh page and stores a pointer PTE with only V set. R, W and X must all be 0 in a pointer, because an entry with any of them set is a leaf. A pointer with R set would turn the whole 1 GiB or 2 MiB range below it into one large page, mapped to the address of a page-table page and almost always misaligned, which raises a page fault. At level 0 it writes the leaf.

`build` writes the gigapage straight into the root. A [leaf](/riscv-sv39-page-tables#superpages) at level 2 maps 1 GiB, and its physical address must be 1 GiB aligned; 0x80000000 is 2 GiB, so it is.

All leaves get A and D set. When a leaf's A bit is 0 on an access, or its D bit is 0 on a store, the specification allows two behaviours. Under [Svade](/riscv-sv39-page-tables#a-d-bits) the hart raises a page fault and leaves the update to software. Under Svadu, switched on by `menvcfg.ADUE` (bit 61), the hart sets the bit itself. Setting both bits in advance makes the tables work either way.

### Turning translation on {#pt-satp}

The [`satp` register](/riscv-satp-tlb-and-page-faults#satp) selects the translation scheme and the root table. MODE is in bits 63:60 and is 8 for Sv39, the ASID in bits 59:44 is 0 here, and the PPN of the root sits in bits 43:0: $\texttt{0x80100000} \gg 12 = \texttt{0x80100}$. The program's `main` writes `(8UL << 60) | (root >> 12)`, with `root` cast to an integer.

M-mode writes `satp`, and nothing changes for M-mode. Address translation applies only to S-mode and U-mode (and to M-mode loads and stores when the MPRV bit of `mstatus` asks for it), so M-mode keeps using physical addresses. `main` then executes `sfence.vma zero, zero`, which orders the stores that built the tables before every later page-table walk and discards any cached translations; [writing `satp` alone does neither](/riscv-satp-tlb-and-page-faults#tlb). Finally `mret` drops to S-mode, and the first instruction fetch of `s_main` goes through the gigapage.

A kernel that turns paging on from S-mode, where translation applies at once, executes `sfence.vma` on both sides of the `satp` write. The fence before makes the stores that built the table visible to the page-table walker before `satp` points at it; the fence after discards translations cached under the previous `satp` value.

<Quiz id="q6" />

### Reading through the mapping and faulting on purpose {#pt-run}

The program's output:

```text id="pt-out"
M: 5 page-table pages; HIGH uses root[510], then [0], then [0]
M: satp MODE 8, PPN 0x80100
S: paging is on; this line went through the UART page
S: read 1234 through 0xffffffff80000000
S: wrote 5678 there; physical 0x80200000 now holds 5678
S: loading from 0x40000000
M: page fault, mcause 13, mtval 0x40000000
```

The first line confirms the plan: 5 table pages, and the high address uses root entry 510 and then entry 0 at each lower level. The second line reads `satp` back. The third line could only reach the UART through the 4 KiB UART page, so translation works. The fourth line reads, through the high address, the 1234 that `main` stored at physical 0x80200000 before paging was on. The fifth line writes 5678 through the high address and reads it back through the identity mapping: both virtual addresses lead to the same physical page.

The last load is from 0x40000000, whose VPN[2] is 1. Root entry 1 is invalid, so the walk stops at the root and the load raises a load page fault, exception code 13, with the virtual address in the trap value register. `medeleg` is 0 in this program, so the fault goes to M-mode. Because M-mode does not translate, `m_trap` can still print through the UART at its physical address and power the machine off. With bit 13 of `medeleg` set, the same fault would go to an S-mode handler, with the address in `stval`.

<details><summary>Full program</summary>

```c id="pt-full"
/* Lab 7: Sv39 tables built in M-mode, used by S-mode. */
#define UART 0x10000000UL
#define csrr(r) ({ unsigned long v; asm volatile("csrr %0, " #r : "=r"(v)); v; })
#define csrw(r, v) asm volatile("csrw " #r ", %0" : : "r"((unsigned long)(v)))
#define csrs(r, v) asm volatile("csrs " #r ", %0" : : "r"((unsigned long)(v)))
#define csrc(r, v) asm volatile("csrc " #r ", %0" : : "r"((unsigned long)(v)))

asm(".pushsection .text.init, \"ax\"\n"
    ".globl _start\n"
    "_start: la sp, _stack_top\n"
    "        call main\n"
    "        j pass\n"
    ".include \"exit.S\"\n"
    ".popsection\n");
void pass(void) __attribute__((noreturn));  /* exit.S: power off */

static void put(const char *s)
{
  volatile unsigned char *u = (unsigned char *)UART;
  for (; *s; s++) {
    while ((u[5] & 0x20) == 0)          /* wait until THR is empty */
      ;
    u[0] = *s;
  }
}

static void putnum(unsigned long n, unsigned long base)
{
  char buf[24];
  int i = 23;
  buf[i] = 0;
  do {
    buf[--i] = "0123456789abcdef"[n % base];
    n /= base;
  } while (n);
  if (base == 16) {
    buf[--i] = 'x';
    buf[--i] = '0';
  }
  put(&buf[i]);
}

#define RAM 0x80000000UL                /* 1 GiB identity gigapage */
#define POOL 0x80100000UL               /* page-table pages come from here */
#define DATA 0x80200000UL               /* the page HIGH maps to */
#define HIGH 0xffffffff80000000UL
#define HOLE 0x40000000UL               /* nothing maps this */
#define PTE_V 0x01
#define PTE_R 0x02
#define PTE_W 0x04
#define PTE_X 0x08
#define PTE_A 0x40
#define PTE_D 0x80

unsigned long next_page = POOL, pages_used;

unsigned long *alloc_page(void)         /* bump allocator, zeroed pages */
{
  unsigned long *p = (unsigned long *)next_page;
  next_page += 4096;
  pages_used++;
  for (int i = 0; i < 512; i++)
    p[i] = 0;
  return p;
}

#define PX(level, va) (((va) >> (12 + 9 * (level))) & 0x1ff)
#define PA2PTE(pa) (((unsigned long)(pa) >> 12) << 10)
#define PTE2PA(pte) (((pte) >> 10) << 12)

void map4k(unsigned long *root, unsigned long va, unsigned long pa, int perm)
{
  unsigned long *t = root;
  for (int level = 2; level > 0; level--) {
    unsigned long *pte = &t[PX(level, va)];
    if ((*pte & PTE_V) == 0)
      *pte = PA2PTE(alloc_page()) | PTE_V;  /* pointer: V only, no R/W/X */
    t = (unsigned long *)PTE2PA(*pte);
  }
  t[PX(0, va)] = PA2PTE(pa) | perm | PTE_A | PTE_D | PTE_V;
}

unsigned long *build(void)
{
  unsigned long *root = alloc_page();
  root[PX(2, RAM)] = PA2PTE(RAM) | PTE_R | PTE_W | PTE_X
                     | PTE_A | PTE_D | PTE_V;  /* leaf at level 2 */
  map4k(root, UART, UART, PTE_R | PTE_W);
  map4k(root, HIGH, DATA, PTE_R | PTE_W);
  return root;
}

__attribute__((aligned(4), noreturn))
void m_trap(void)                       /* M-mode: no translation here */
{
  put("M: page fault, mcause ");
  putnum(csrr(mcause), 10);
  put(", mtval ");
  putnum(csrr(mtval), 16);
  put("\n");
  pass();
}

void s_main(void)
{
  volatile unsigned long *high = (unsigned long *)HIGH;
  put("S: paging is on; this line went through the UART page\n");
  put("S: read ");
  putnum(*high, 10);
  put(" through ");
  putnum(HIGH, 16);
  put("\n");
  *high = 5678;
  put("S: wrote 5678 there; physical ");
  putnum(DATA, 16);
  put(" now holds ");
  putnum(*(volatile unsigned long *)DATA, 10);
  put("\n");
  put("S: loading from ");
  putnum(HOLE, 16);
  put("\n");
  (void)*(volatile unsigned long *)HOLE;  /* load page fault */
  put("S: not reached\n");
}

int main(void)                          /* M-mode, called by _start */
{
  unsigned long *root;
  csrw(pmpaddr0, 0x3fffffffffffffUL);   /* TOR up to the top of memory */
  csrw(pmpcfg0, 0xf);                   /* R, W, X for S and U */
  asm volatile("sfence.vma zero, zero");  /* PMP changed */
  *(volatile unsigned long *)DATA = 1234;
  root = build();
  put("M: ");
  putnum(pages_used, 10);
  put(" page-table pages; HIGH uses root[");
  putnum(PX(2, HIGH), 10);
  put("], then [");
  putnum(PX(1, HIGH), 10);
  put("], then [");
  putnum(PX(0, HIGH), 10);
  put("]\n");
  csrw(satp, (8UL << 60) | ((unsigned long)root >> 12));
  asm volatile("sfence.vma zero, zero");
  put("M: satp MODE ");
  putnum(csrr(satp) >> 60, 10);
  put(", PPN ");
  putnum(csrr(satp) & ((1UL << 44) - 1), 16);
  put("\n");
  csrw(mtvec, m_trap);
  csrc(mstatus, 3UL << 11);
  csrs(mstatus, 1UL << 11);             /* MPP = S */
  csrw(mepc, s_main);
  asm volatile("mret");
  return 0;
}
```

</details>

Most bugs in a first page-table builder are one of these:

- A pointer PTE without V. The walk stops there and every address in that range page-faults.
- A pointer PTE with R, W or X set. The hardware treats it as a leaf.
- A PPN in the wrong place. The PPN starts at bit 10 of a PTE and at bit 0 of `satp`, so a physical address is shifted differently for each.
- A misaligned superpage. A leaf at level 1 or 2 whose PPN has nonzero low bits raises a page fault.
- A virtual address whose bits 63:39 do not copy bit 38. It raises a page fault even when the low 39 bits are mapped.
- A and D left clear on a hart that does not update them in hardware.
- No `sfence.vma` after building or changing the tables.

**Problem 4.** Extend the program to also map virtual 0xffffffff80001000 and virtual 0xffffffffc0000000, each to a 4 KiB physical page. How many page-table pages does it use then?

> [!SOLUTION] Show solution
> 1. For 0xffffffff80001000, bits 38:30 are the same as for 0xffffffff80000000, so VPN[2] = 510 and VPN[1] = 0; only VPN[0] changes, to 1. The existing level-1 and level-0 tables of the high page serve it, so it needs no new page.
> 2. For 0xffffffffc0000000, bits 38:30 are all ones, so VPN[2] = 511. Root entry 511 is invalid, so `map4k` allocates a new level-1 table and a new level-0 table.
> 3. The total is $5 + 0 + 2 = 7$ table pages.

<Quiz id="q7" />

## Closing exercise: two tasks and a timer {#two-tasks}

**Objective.** Run two U-mode tasks on one hart. Each task counts in a loop and never gives up the processor; the Sstc timer of Lab 5 interrupts it every 100 ms, and an S-mode trap handler saves the running task's registers and resumes the other task. Stop after six slices and check that each task kept its own count.

### The plan {#tasks-plan}

Each task owns [a frame](/riscv-bare-metal-labs-1#lab4-timer), a C structure `struct frame` with an array `x` that holds register x*i* in `x[i]` and one more slot, `sepc`, for the address where the task resumes. The task itself is two instructions in U-mode, `addi s1, s1, 2` and a jump back. Its count lives only in register `s1`, never in memory, so it survives a switch only if the trap handler saves and restores `s1` correctly. Task 0 starts with `s1` = 0 and task 1 with `s1` = 1, so task 0 counts through the even numbers and task 1 through the odd ones. If the two tasks' registers were ever mixed up, the parity would show it.

The trap handler must solve one problem before it can save anything: on entry, every register still holds a value of the interrupted task, so it has no free register to hold the frame's address. The answer, as in [saving the interrupted registers](/riscv-trap-entry-and-return#context-save), is `sscratch`. While a task runs, `sscratch` holds the address of that task's frame, and the handler's first instruction swaps it with `sp`. Figure 5 shows the resulting rhythm.

![Time runs downwards. The left column is U-mode, the right column S-mode. Task 0 runs for one 100 ms slice, counting 0, 2, 4 and so on in s1. A timer interrupt, scause code 5, takes the hart to S-mode, where s_vec saves x1 to x31 and sepc into task[0], schedule() picks task 1 and sets the next deadline, and s_resume loads task[1] and executes sret. Task 1 runs its slice, counting 1, 3, 5 and so on. The next interrupt saves task 1 into task[1] and loads task[0], and task 0 continues from the s1 it had. sscratch always holds the address of the running task's frame.](figures/tasks.svg)
*Figure 5. Two tasks sharing one hart. Each timer interrupt saves the running task into its frame and loads the other.*

Hints for writing it yourself:

- Use the M-mode setup of the Sstc program unchanged. The PMP entry already grants U-mode the same access as S-mode.
- Write the trap entry in assembly; a C handler cannot control which registers are live when it starts.
- Start the first task by jumping into the second half of the handler, the part that loads a frame and executes `sret`, with `sstatus.SPP` = 0 so that `sret` enters U-mode.
- Write the next deadline into `stimecmp` as the last step before returning, after any printing, so that the next task gets a full slice.

### The switch {#tasks-switch}

Here is a solution. The trap entry `s_vec` and its second half `s_resume` are assembly; `all sd` and `all ld` are a two-line macro, in the full program, that store or load every register except `sp` at offset 8 times its number.

```asm id="tasks-switch"
        .text
        .globl s_vec, s_resume, task_loop
        .balign 4
s_vec:  csrrw sp, sscratch, sp          # sp = frame, sscratch = task's sp
        all  sd                         # save the task's registers
        csrr t0, sscratch
        sd   t0, 2*8(sp)                # and its sp
        csrr t0, sepc
        sd   t0, 32*8(sp)               # and where it stopped
        mv   a0, sp
        la   sp, _stack_top             # S-mode's own stack
        call schedule                   # returns the next task's frame
s_resume:                               # a0 = the frame to run
        csrw sscratch, a0               # for the next trap
        ld   t0, 32*8(a0)
        csrw sepc, t0
        mv   sp, a0
        all  ld                         # load the task's registers
        ld   sp, 2*8(sp)                # sp last: it was the base
        sret                            # SPP = 0: back to U-mode

task_loop:                              # U-mode; the count lives in s1
        addi s1, s1, 2
        j    task_loop
```

After the swap, `sp` points at the frame and `sscratch` holds the task's own stack pointer, which is saved from there. Register `sp` is restored last because every other load uses it as the base. `schedule`, a C function, receives the frame just saved. It checks that the task's `s1` has the task's parity and has grown since the task's previous slice, prints which task ran, picks the other task, writes the next deadline and returns the other task's frame in `a0`. The S-mode code keeps nothing on its stack between traps, so every trap can start again at `_stack_top`.

The first task never took a trap, yet it starts through `s_resume`. `s_main` fills both frames (`sepc` = `task_loop`, `sp` = the task's own small stack, `s1` = the task's number), sets `stvec`, STIE and the first deadline, clears `sstatus.SPP` and calls `s_resume` with task 0's frame. To the hardware, entering a task for the first time looks the same as returning to it.

<details><summary>Full program</summary>

```c id="tasks-c"
/* Closing exercise: two U-mode tasks take turns on the Sstc timer. */
#define UART 0x10000000UL
#define csrr(r) ({ unsigned long v; asm volatile("csrr %0, " #r : "=r"(v)); v; })
#define csrw(r, v) asm volatile("csrw " #r ", %0" : : "r"((unsigned long)(v)))
#define csrs(r, v) asm volatile("csrs " #r ", %0" : : "r"((unsigned long)(v)))
#define csrc(r, v) asm volatile("csrc " #r ", %0" : : "r"((unsigned long)(v)))

asm(".pushsection .text.init, \"ax\"\n"
    ".globl _start\n"
    "_start: la sp, _stack_top\n"
    "        call main\n"
    "        j pass\n"
    ".include \"exit.S\"\n"
    ".popsection\n");
void pass(void) __attribute__((noreturn));  /* exit.S: power off */

static void put(const char *s)
{
  volatile unsigned char *u = (unsigned char *)UART;
  for (; *s; s++) {
    while ((u[5] & 0x20) == 0)          /* wait until THR is empty */
      ;
    u[0] = *s;
  }
}

static void putnum(unsigned long n, unsigned long base)
{
  char buf[24];
  int i = 23;
  buf[i] = 0;
  do {
    buf[--i] = "0123456789abcdef"[n % base];
    n /= base;
  } while (n);
  if (base == 16) {
    buf[--i] = 'x';
    buf[--i] = '0';
  }
  put(&buf[i]);
}

#define INTERVAL 1000000UL              /* 100 ms at 10 MHz */
#define NSLICES 6

struct frame {                          /* one task's saved registers */
  unsigned long x[32];                  /* x[i] holds register xi */
  unsigned long sepc;                   /* where the task resumes */
};

struct frame task[2];
unsigned long ustack[2][64];
unsigned long last[2];
int cur, slices, ran[2], ok[2] = {1, 1};
void s_vec(void), s_resume(struct frame *f), task_loop(void);

struct frame *schedule(struct frame *f) /* S-mode, called by s_vec */
{
  unsigned long s1 = f->x[9];           /* the task's counter */
  if ((s1 & 1) != (unsigned long)cur || s1 <= last[cur])
    ok[cur] = 0;
  last[cur] = s1;
  ran[cur]++;
  slices++;
  put("S: slice ");
  putnum(slices, 10);
  put(" ran task ");
  putnum(cur, 10);
  put("\n");
  if (slices == NSLICES) {
    for (int i = 0; i < 2; i++) {
      put("S: task ");
      putnum(i, 10);
      put(" ran ");
      putnum(ran[i], 10);
      put(i ? " slices; its s1 stayed odd and grew: "
            : " slices; its s1 stayed even and grew: ");
      put(ok[i] ? "yes\n" : "no\n");
    }
    pass();
  }
  cur = 1 - cur;                        /* round robin */
  csrw(stimecmp, csrr(time) + INTERVAL);  /* the next slice starts now */
  return &task[cur];
}

void s_main(void)
{
  for (int i = 0; i < 2; i++) {
    task[i].sepc = (unsigned long)task_loop;
    task[i].x[2] = (unsigned long)&ustack[i][64];  /* sp */
    task[i].x[9] = i;                   /* s1: task 0 even, task 1 odd */
  }
  csrw(stvec, s_vec);
  csrs(sie, 1UL << 5);                  /* STIE */
  csrc(sstatus, 1UL << 8);              /* SPP = U: sret enters U-mode */
  csrw(stimecmp, csrr(time) + INTERVAL);
  s_resume(&task[0]);                   /* never returns */
}

int main(void)                          /* M-mode, called by _start */
{
  csrw(pmpaddr0, 0x3fffffffffffffUL);   /* TOR up to the top of memory */
  csrw(pmpcfg0, 0xf);                   /* R, W, X for S and U */
  asm volatile("sfence.vma zero, zero");  /* PMP changed */
  csrs(menvcfg, 1UL << 63);             /* STCE: turn stimecmp on */
  csrs(mcounteren, 1UL << 1);           /* TM: S may read time */
  csrs(mideleg, 1UL << 5);              /* STI is taken in S */
  csrc(mstatus, 3UL << 11);
  csrs(mstatus, 1UL << 11);             /* MPP = S */
  csrw(mepc, s_main);
  asm volatile("mret");
  return 0;
}
```

```asm id="tasks-S"
# Closing exercise: S-mode trap entry and exit for two U-mode tasks.
# A frame holds x1..x31 at 8*i (x0 is not stored) and sepc at 256.
        .macro all op                   # sd or ld every register but sp
        .irp r, 1,3,4,5,6,7,8,9,10,11,12,13,14,15,16
        \op  x\r, \r*8(sp)
        .endr
        .irp r, 17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        \op  x\r, \r*8(sp)
        .endr
        .endm

        .text
        .globl s_vec, s_resume, task_loop
        .balign 4
s_vec:  csrrw sp, sscratch, sp          # sp = frame, sscratch = task's sp
        all  sd                         # save the task's registers
        csrr t0, sscratch
        sd   t0, 2*8(sp)                # and its sp
        csrr t0, sepc
        sd   t0, 32*8(sp)               # and where it stopped
        mv   a0, sp
        la   sp, _stack_top             # S-mode's own stack
        call schedule                   # returns the next task's frame
s_resume:                               # a0 = the frame to run
        csrw sscratch, a0               # for the next trap
        ld   t0, 32*8(a0)
        csrw sepc, t0
        mv   sp, a0
        all  ld                         # load the task's registers
        ld   sp, 2*8(sp)                # sp last: it was the base
        sret                            # SPP = 0: back to U-mode

task_loop:                              # U-mode; the count lives in s1
        addi s1, s1, 2
        j    task_loop
```

</details>

### What it prints {#tasks-run}

```text id="tasks-out"
S: slice 1 ran task 0
S: slice 2 ran task 1
S: slice 3 ran task 0
S: slice 4 ran task 1
S: slice 5 ran task 0
S: slice 6 ran task 1
S: task 0 ran 3 slices; its s1 stayed even and grew: yes
S: task 1 ran 3 slices; its s1 stayed odd and grew: yes
```

The tasks alternate, each runs three of the six slices, and each resumes with its own count. The counts themselves are not printed, because how far a task counts in 100 ms depends on how fast the host runs QEMU. The order of the slices and the two checks do not depend on timing.

The tasks never call the kernel and never yield; the timer takes the processor from them. That is preemption, built from four pieces of this chapter: a timer that S-mode controls, a PMP entry that lets U-mode run at all, a trap entry that saves every register, and `sret` with SPP = 0 to drop back to U-mode.

**Problem 5.** A colleague shortens `all` so that it skips `s0` to `s11`, reasoning that `schedule` is a C function and the calling convention makes it preserve those registers anyway. What do the two summary lines print, and why?

> [!SOLUTION] Show solution
> 1. The calling convention does make `schedule` return with the `s` registers it was called with, so after the call `s1` still holds the count of the task that was interrupted.
> 2. `s_resume` then loads every other register from the *other* task's frame and executes `sret`. The other task resumes with the interrupted task's `s1`: task 1 continues counting from wherever task 0 stopped, and the two counts are no longer separate.
> 3. The frames never receive `s1` either. `schedule` reads `f->x[9]` and sees the starting values 0 and 1 at every switch, which never grow.
> 4. Both summary lines therefore end in `no`, and a run of the shortened handler prints exactly that. A function call preserves callee-saved registers for its caller; a context switch returns to a different caller, so it must save and restore all of them.

<Quiz id="q8" />

As a last exercise, give each task its own Sv39 page table, with the U bit set on its pages, and have `schedule` switch `satp` along with the frame. Work out which `sfence.vma` the switch then needs, and how an ASID in `satp` can avoid flushing everything on every switch. The questions in [RISC-V in interview questions](/riscv-interview-questions) come back to these mechanisms one at a time.
