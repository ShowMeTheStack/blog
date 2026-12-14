---
title: "I/O Interface Circuits and Exceptions"
slug: "interface-circuits-and-exceptions"
date: "2026-12-13"
updated: "2026-12-13"
description: "The interrupt mechanism also handles errors, breakpoints and privilege violations. This chapter covers those exceptions and then builds, gate by gate, the circuits that connect a keyboard and a display to the bus: address decoder, status flag and output handshake."
tags: ["computer-architecture", "io", "exceptions", "interface-circuits", "address-decoding", "handshake", "state-machine", "risc-v"]
series: "coa"
series_order: 43
teaches: ["address-decoding", "input-interface-circuit", "status-flag-circuit", "output-interface-circuit", "handshake-state-machine", "exceptions-recovery-debug-privilege"]
mentions: ["exception-classes", "precise-exceptions-in-5-stage", "interrupts", "interrupt-enable-levels", "processor-control-registers", "system-and-user-spaces", "page-table-entry", "memory-mapped-vs-port-mapped-io", "device-interface-registers", "polling", "asynchronous-handshake", "tri-state-bus-driving", "ascii", "key-debouncing", "partial-address-decoding", "msi-x", "system-calls", "breakpoints", "serial-interface-double-buffering"]
prerequisites: ["memory-and-io-around-the-processor", "bus-structure-and-operation", "arbitration-and-interrupts"]
merged_from: []
---

The interrupt mechanism of the [previous chapter](/arbitration-and-interrupts) saves the PC and the processor status, runs a routine and returns. The same mechanism serves events that have nothing to do with I/O devices: an instruction that divides by zero, a debugger that stops a program at a chosen line, and a user program that tries to switch interrupts off. The first half of this chapter covers these exceptions. The second half builds the circuit that sits between the bus and a device, called the I/O interface, for a keyboard and a display, from the address decoder down to the flip-flop that remembers a key press.

**Prerequisites:** [the device registers and polling](/memory-and-io-around-the-processor#device-registers) (KBD_DATA, KBD_STATUS and the KIN and DOUT flags), [the asynchronous bus](/bus-structure-and-operation#async) with its Master-ready and Slave-ready handshake and tri-state drivers, and [interrupts](/arbitration-and-interrupts) with the IE bit, the PS register and KIE. Assembly is RISC-V, with MIPS and x86 compared where they differ.

## Exceptions: one mechanism, many causes {#exceptions}

An **exception** is any event that makes the processor suspend the running program, save the PC and the status register, and run a routine for that event. An I/O interrupt is one kind of exception, so everything the processor does for an interrupt also happens for the others. This is the textbook's terminology. As [the pipeline chapter](/exceptions-and-long-latency-pipelines#exception-classes) explained, RISC-V uses three words: an **interrupt** is an asynchronous event from outside the instruction stream, an **exception** is caused by the instruction being executed, and a **trap** is the transfer of control that both cause. The chapter follows the RISC-V words when it talks about RISC-V.

**Recovery from errors.** Many memories store a few extra bits with each word, an error-checking code, from which the hardware can tell that a word has been corrupted. The common code corrects any single wrong bit and detects any two. When the hardware finds a word it cannot correct, it raises an exception. The processor can detect errors too: an **illegal opcode**, a bit pattern that is no instruction, or, on many processors, a division by zero.

The important difference from an I/O interrupt lies in timing. An I/O request arrives while instruction $i$ is running, the processor lets $i$ finish, and it saves the address of $i + 1$. An error belongs to instruction $i$ itself, which usually cannot finish, so exception processing starts at once. The routine then either recovers, for example by fixing the cause and running $i$ again, or reports the error to the user and ends the program.

RISC-V makes this concrete with two registers that the trap fills in. **sepc** (in supervisor mode; **mepc** in machine mode) receives the address of the instruction that caused the exception, so the handler can either run it again or skip it by adding its length (4, or 2 for a compressed instruction). For an interrupt it receives the address of the next instruction that has not run. **scause** receives a number for the cause: 2 for an illegal instruction, 3 for a breakpoint, 8 for an environment call from user mode, and 13 for a load page fault. [Exceptions in the pipeline](/exceptions-and-long-latency-pipelines#five-stage-precise) shows how a pipelined processor keeps exceptions precise, so that sepc marks a clean boundary.

**Division by zero depends on the instruction set.** On x86, an integer division by zero raises a divide-error exception. On RISC-V it does not: `div` returns $-1$ (all bits set) and `rem` returns the dividend, and a program that cares must test the divisor first. MIPS does not trap either, leaves the result unpredictable, and its compilers usually add a conditional trap instruction after each division. Floating-point division by zero on RISC-V sets a flag and returns infinity.

```asm
main:   li      a0, -17
        li      t0, 0
        div     a4, a0, t0      # a4 = -1, no trap
        rem     a5, a0, t0      # a5 = -17, no trap
        ebreak                  # stop for the debugger
```

Under a RISC-V Linux emulator, the same division ends the program normally with $-1$ as its result, while `ebreak` ends it with a breakpoint signal.

<ArkitekReplay input="verify/arkitek/div-by-zero.json" label="Run this division by zero in Arkitek" />

**Faults and traps on x86.** The program below makes an x86 processor raise four exceptions in a user program. Linux turns each into a signal, and the handler counts how often it arrives. After a division by zero the saved PC points at the dividing instruction, so returning from the handler runs it again and it faults again; the handler gives up on the third delivery. After `int3`, the x86 breakpoint instruction, the saved PC points after it, so returning simply continues.

```c id="traps-core"
static void handler(int sig)
{
    last = sig;
    count++;
    if (sig != SIGTRAP && count == 3)   /* a fault: give up */
        siglongjmp(out, 1);
}   /* returning re-runs a fault, but resumes after a trap */

static void divide(void)     { zero = 7 / zero; }       /* idiv by 0 */
static void overflow(void)   { big = big / minus1; }    /* INT_MIN / -1 */
static void privileged(void) { __asm__ volatile("cli"); }  /* IF = 0 */
static void breakpoint(void) { __asm__ volatile("int3"); }
```

<details><summary>Full program</summary>

```c title="traps.c"
#define _POSIX_C_SOURCE 200809L
#include <limits.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

static sigjmp_buf out;
static volatile sig_atomic_t count, last;
static volatile int zero = 0, minus1 = -1, big = INT_MIN;

static void handler(int sig)
{
    last = sig;
    count++;
    if (sig != SIGTRAP && count == 3)   /* a fault: give up */
        siglongjmp(out, 1);
}   /* returning re-runs a fault, but resumes after a trap */

static void divide(void)     { zero = 7 / zero; }       /* idiv by 0 */
static void overflow(void)   { big = big / minus1; }    /* INT_MIN / -1 */
static void privileged(void) { __asm__ volatile("cli"); }  /* IF = 0 */
static void breakpoint(void) { __asm__ volatile("int3"); }

static void run(const char *what, void (*f)(void))
{
    count = 0;
    last = 0;
    if (sigsetjmp(out, 1) == 0)
        f();
    printf("%-13s %-25s delivered %d time(s)\n",
           what, strsignal(last), (int)count);
}

int main(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGTRAP, &sa, NULL);
    run("7 / 0", divide);
    run("INT_MIN / -1", overflow);
    run("cli", privileged);
    run("int3", breakpoint);
    return 0;
}
```

</details>

On an x86-64 Linux machine it prints:

```text output-of="traps"
7 / 0         Floating point exception  delivered 3 time(s)
INT_MIN / -1  Floating point exception  delivered 3 time(s)
cli           Segmentation fault        delivered 3 time(s)
int3          Trace/breakpoint trap     delivered 1 time(s)
```

Both divisions are undefined behaviour in C; they appear here only to make the hardware act. `INT_MIN / -1` overflows, because $+2^{31}$ does not fit in 32 bits, and x86 reports it with the same divide-error exception as a zero divisor. The `cli` line belongs to the [privilege section](#privilege).

> [!DEEPER] Going deeper: faults, traps and aborts
>
> Intel's manuals sort exceptions by what the saved PC means. A **fault** saves the address of the faulting instruction, so the handler can fix the cause and restart it; page faults, divide errors and protection faults are faults. A **trap** saves the address of the next instruction, so the trapping instruction counts as done; `int3` and the single-step trap are traps. An **abort**, such as a machine check for an uncorrectable memory error, may leave no reliable PC at all, and the usual response is to end the program or halt. RISC-V has no such classes: sepc always holds the address of the instruction that trapped, and the handler adds the instruction's length when it wants to skip it: 4 after `ecall`, which has no compressed form.
>
> On RISC-V, `INT_MIN / -1` is defined: the quotient is INT_MIN and the remainder 0, again without a trap.

<Quiz id="q1" />

## Exceptions for debugging: trace mode and breakpoints {#debugging}

Debuggers rely on exceptions. In **trace mode** the processor raises an exception after every instruction. The routine, which is part of the debugger, lets the user inspect registers and memory, and its return runs the next instruction of the program. Trace mode is switched off while the routine itself runs, just as IE is cleared while an interrupt is served; otherwise the routine would trace itself. On x86 this is the TF bit of the flags register.

A **breakpoint** stops the program only at a chosen instruction, so the program runs at full speed in between. Suppose the user sets a breakpoint at instruction $i$ at address 0x1C40, followed by $i + 1$ at 0x1C44. Figure 1 shows the three steps.

1. The debugger saves $i$ and writes a trap instruction in its place: `ebreak` on RISC-V, `int3` on x86, `break` on MIPS. The program runs, and when it reaches 0x1C40 the trap hands control to the debugger.
2. To resume, the debugger puts $i$ back at 0x1C40, saves $i + 1$, and writes a temporary trap at 0x1C44. It returns to 0x1C40, $i$ runs, and the trap at 0x1C44 hands control back at once.
3. The debugger puts $i + 1$ back at 0x1C44, writes the trap at 0x1C40 again so the breakpoint stays set for the next time, and lets the program continue.

![Three stacked panels. Panel 1, set the breakpoint and run: 0x1C40 holds ebreak, 0x1C44 holds i+1, the debugger has saved i, and the program traps at 0x1C40. Panel 2, resume: 0x1C40 holds i again, 0x1C44 holds ebreak, the debugger has saved i+1; i runs, then the trap at 0x1C44 fires. Panel 3, re-arm and continue: 0x1C40 holds ebreak again and 0x1C44 holds i+1, so the breakpoint is set for the next time.](figures/breakpoint.svg)

*Figure 1. Setting, resuming from and re-arming a breakpoint at 0x1C40. The cell with the trap instruction is outlined in red.*

**Problem.** The instruction at the breakpoint, 0x1C40, is `beq a0, a1, L` with L at 0x1C80. Where must the debugger put temporary traps in step 2, and why does 0x1C44 alone not work?

> [!SOLUTION] Show solution
>
> 1. After a conditional branch, the next instruction is either the one that follows it or the branch target, and the debugger cannot know in advance which:
>
>    $$
>    \begin{aligned}
>    \text{not taken: } & \text{0x1C40} + 4 = \text{0x1C44},\\
>    \text{taken: } & \text{L} = \text{0x1C80}.
>    \end{aligned}
>    $$
>
> 2. With a trap only at 0x1C44, a taken branch jumps to 0x1C80 and the program runs on with the breakpoint at 0x1C40 never re-armed.
> 3. So the debugger puts temporary traps at both 0x1C44 and 0x1C80, and removes both when one of them fires. Jumps through a register need the register's value to find the target.

This is how GDB single-steps on RISC-V Linux, where the hardware offers user programs no trace mode: it decodes the instruction and plants temporary breakpoints at every possible successor.

> [!REALRUN] On a real machine
>
> A small C program prints the first byte of the code of its function `target` and then calls it. Run alone, it prints `0xf3`, the first byte of the `endbr64` instruction that Ubuntu's gcc places at the start of each function (it enables `-fcf-protection` by default). Under GDB on an x86-64 machine, with a breakpoint at the first instruction of `target`:
>
> ```text
> $ gdb -q -batch -ex 'break *target' -ex run -ex 'x/1xb $pc' -ex continue ./bp
> Breakpoint 1 at 0x1189
> [Thread debugging using libthread_db enabled]
> Using host libthread_db library "/usr/lib/x86_64-linux-gnu/libthread_db.so.1".
>
> Breakpoint 1, 0xADDR in target ()
> 0xADDR <target>:	0xf3
> first byte of target: 0xcc
> target runs
> [Inferior 1 (process 12) exited normally]
> ```
>
> The program itself read `0xcc`, the one-byte `int3`, because GDB had written it over the instruction. GDB's own memory display hides the patch and shows the saved `0xf3`. The program's two lines come out after GDB's, at exit, because its output went to a pipe and was buffered.

> [!DEEPER] Going deeper: trap instructions of different sizes, and hardware breakpoints
>
> The trap instruction must fit in the space of the instruction it replaces. On x86, where instructions are 1 to 15 bytes long, `int3` is a single byte, 0xCC, so it fits over any instruction. RISC-V `ebreak` is 4 bytes, 0x00100073, the same size as every base instruction; with the compressed extension a 2-byte `c.ebreak` covers the 2-byte instructions. `ecall` is 0x00000073; the two encodings differ only in bit 20.
>
> Code in ROM or flash cannot be patched. For it, processors provide breakpoint registers that compare the PC with a stored address: x86 has four debug address registers, and RISC-V defines an optional trigger module. They also serve as watchpoints that fire on a data address.

<Quiz id="q2" />

## Privileged instructions and the privilege exception {#privilege}

The operating system runs in **supervisor mode** and user programs in **user mode**, as [memory protection](/protection-and-secondary-storage#privileged) introduced. Some instructions are **privileged** and may run only in supervisor mode. Writing the page table base register is one, because a program that could change it could map any memory. Writing [PS or IENABLE](/arbitration-and-interrupts#control-registers) must be privileged too; otherwise a user program could clear IE and stop every device from being served.

Suppose a user program runs the textbook's `MoveControl PS, R2`. The processor does not execute it. It raises a **privilege exception**, and the operating system usually ends the program. The RISC-V version is a write to a supervisor control and status register (CSR), such as `csrw sstatus, t0`, which would clear the interrupt-enable bit along with the rest of sstatus. RISC-V has no separate cause for this: a CSR access without enough privilege is reported as an illegal instruction, cause 2, and Linux sends the program SIGILL. Under the emulator, a user program that runs this instruction ends with that signal. RISC-V names the registers of the textbook as follows: the page table base register is **satp**, the IE bit of PS is the SIE bit of **sstatus**, and IENABLE is **sie**. On MIPS, `mtc0` in user mode raises a coprocessor-unusable exception. On x86, `cli`, which clears the interrupt flag, raises a general-protection exception, which is the `Segmentation fault` line of the program in the [first section](#exceptions).

The correct way for a user program to obtain an operating-system service is a **software interrupt instruction**: `ecall` on RISC-V (cause 8 from user mode), `syscall` on MIPS and x86-64. It enters the kernel through the same trap mechanism, but at an entry point the kernel chose, so the program gains no privilege it can misuse. A RISC-V program that puts 93, the number of the exit call, in a7 and 42 in a0 and runs `ecall` ends with exit status 42.

> [!ARKITEK] Practice in Arkitek
> - [Precise exceptions](arkitek:lesson/haz14-except) follows a load with a misaligned address through the pipeline until sepc and scause are written and the PC jumps to the handler.
> - [RISC-V's divides and their special cases](arkitek:topic/div-riscv) steps through the eight divide and remainder instructions on a divisor of zero, one at a time.
> - [What sepc holds](arkitek:exercise/haz14-x-sepc) asks which address the handler finds in sepc after a misaligned load.

<Quiz id="q3" />

## Interrupts on a real machine {#real-interrupts}

Linux keeps a count of every interrupt source on every CPU, and these counts show the ideas of the last two chapters on current hardware.

> [!REALRUN] On a real machine
>
> On a desktop with an Intel Core i9-13900K (32 logical CPUs), selected lines of the kernel's interrupt table, keeping the counts for CPU0 and CPU1:
>
> ```text
> $ grep -E 'nvme0q1[34]$|queue_[12]$|NMI|LOC|MCE' /proc/interrupts
>  178:      209790           0 PCI-MSIX-0000:02:00.0 13-edge nvme0q13
>  179:           0       37127 PCI-MSIX-0000:02:00.0 14-edge nvme0q14
>  208:        6401           0 PCI-MSIX-0000:00:14.3 1-edge iwlwifi:queue_1
>  209:           0       28150 PCI-MSIX-0000:00:14.3 2-edge iwlwifi:queue_2
>  NMI:         326          47 Non-maskable interrupts
>  LOC:    48043598     1345728 Local timer interrupts
>  MCE:           0           0 Machine check exceptions
> ```
>
> The columns are the interrupt number, the counts on CPU0 and CPU1, the controller and the source. PCI-MSIX means that the device signals an interrupt by [writing a short message](/interconnection-standards#pcie) to a special address over the bus, instead of using a request line. Lines 178 and 179 are two queues of the NVMe solid-state disk, each with its own number and routine, and each served by a different CPU; lines 208 and 209 are two queues of the Wi-Fi card. LOC is the per-CPU timer, which plays the role of the textbook's real-time clock and had interrupted CPU0 about 48 million times. NMI counts non-maskable interrupts, which IE cannot disable. MCE counts machine-check exceptions, the hardware-error exceptions of the first section, and is 0.

## What an I/O interface does {#interface-jobs}

The rest of the chapter builds the **I/O interface**, the circuit between the bus and a device. One side connects to the bus, with its address, data and control lines. The other side, called a **port**, connects to the device. A **parallel port** moves several bits at once, such as the 8 data lines of a keyboard. A **serial port** moves one bit at a time over a single line, and the interface converts between the parallel bus and the serial line. The processor talks to both kinds in the same way, by polling or with [interrupts](/arbitration-and-interrupts).

An interface does six jobs:

1. It holds data briefly in a **data register**, because the bus and the device work at different speeds.
2. It provides a **status register** with flags such as KIN and DOUT, which the processor reads.
3. It provides a **control register** with enable bits such as KIE, which the processor writes.
4. It performs **address decoding**: it recognises when the processor addresses one of its registers.
5. It generates the **timing signals** of the bus handshake, such as Slave-ready.
6. It performs **format conversion**, for example from parallel to serial.

This chapter builds parallel interfaces; the [serial interface](/serial-interfaces-and-usb#serial-interface) is the subject of the next chapter.

The registers are those of [the earlier chapter](/memory-and-io-around-the-processor#device-registers): KBD_DATA at 0x4000 and KBD_STATUS at 0x4004, with KIN as bit 1, which becomes 1 when a new character arrives; DISP_DATA at 0x4010 and DISP_STATUS at 0x4014, with DOUT as bit 2, which is 1 when the display can accept a character. Each status register is 4 bytes after its data register. The circuits here are used with polling, so they have no control registers. The processor is assumed to have 32-bit addresses and memory-mapped I/O, and the bus is [asynchronous](/bus-structure-and-operation#async).

## The keyboard and key bounce {#keyboard}

A keyboard is a set of switches that are normally open. When a key is pressed, an **encoder** produces the ASCII code of its character on 8 data lines; for M that is 0x4D, binary 0100 1101. It also raises a signal called **Valid** from 0 to 1. The interface loads the code into KBD_DATA, and KIN becomes 1. When the processor reads KBD_DATA, KIN returns to 0.

**Key bounce.** The metal contacts of a key bounce for 1 to 2 ms before they settle, opening and closing several times. A polling loop whose pass takes 50 ns checks the status

$$
\frac{1.5\ \text{ms}}{50\ \text{ns}} = 30\,000
$$

times during 1.5 ms of bouncing, so one press could be read as several. The cure is either a **debouncing circuit** that ignores changes for a few milliseconds, or software that, after it sees KIN = 1, waits that long before it reads the data.

## Address decoding {#address-decoding}

The interface must answer only when the processor addresses one of its registers. Write the two keyboard addresses in binary (low 16 bits; the high 16 are 0):

| Address | Bits A15 to A0 | Bits that are 1 |
|:--|:--|:--|
| 0x4000 | 0100 0000 0000 0000 | A14 |
| 0x4004 | 0100 0000 0000 0100 | A14 and A2 |

The two addresses differ only in A2. So the decoder looks at A31 to A3 as one number, which is the address with its low three bits removed, that is, the address divided by 8:

$$
\frac{\text{0x4000}}{8} = \text{0x800}.
$$

The decoder compares these 29 bits with 0x800 and raises **My-address** when they match. **A2** then selects the register: 0 for KBD_DATA and 1 for KBD_STATUS. **A1 and A0** are not used, because all accesses are assumed to be to whole, aligned words.

**Problem.** The keyboard interface is at 0x4000 and the display interface at 0x4010, each decoded this way. Which register answers a read of 0x4014, of 0x4008 and of 0x4006?

> [!SOLUTION] Show solution
>
> 1. **0x4014.** Its low bits are 100, so A31 to A3 give 0x802, the display's number, and A2 = 1 selects DISP_STATUS.
> 2. **0x4008.** A31 to A3 give 0x801. No interface has that number, so nobody answers. In the register layout with control registers, KBD_CONT would be here, but these circuits do not have it.
> 3. **0x4006.** A31 to A3 give 0x800, and A2 = 1, so KBD_STATUS answers. The decoder never looks at A1.
> 4. Because A2, A1 and A0 take $2 \times 4 = 8$ values, the keyboard answers the 8 byte addresses 0x4000 to 0x4007.

**Partial decoding.** A cheaper decoder might compare only A15 to A3 and ignore A31 to A16. Then those 16 bits can take any value, and each register appears at $2^{16} = 65\,536$ word-aligned addresses. Such copies, called **aliases**, cost nothing as long as no other device is placed on one of them.

**Problem.** A computer with a 16-bit address bus (A15 to A0) makes only aligned 4-byte accesses, so A1 and A0 are always 0. An interface has its data register at 0x3A40 and its status register at 0x3A44, so A2 selects the register. To save logic, its decoder ignores A12 and A9 as well as A2, A1 and A0, and compares the other address bits. (a) At which addresses does the status register answer? (b) Can a timer interface be placed at 0x2840? At 0x2848? (c) How many byte addresses select this interface, and how many would with full decoding of A15 to A3?

> [!SOLUTION] Show solution
>
> 1. Write 0x3A44 in binary and mark the bits the decoder ignores:
>
>    | Bits | A15–A12 | A11–A8 | A7–A4 | A3–A0 |
>    |:--|:-:|:-:|:-:|:-:|
>    | 0x3A44 | 0011 | 1010 | 0100 | 0100 |
>    | ignored | A12 | A9 | none | A2, A1, A0 |
>
> 2. **(a)** A12 and A9 can each be 0 or 1, which gives 4 combinations, and A2 = 1 picks the status register. So it answers at 0x3A44, 0x3844, 0x2A44 and 0x2844. The data register likewise appears at 0x3A40, 0x3840, 0x2A40 and 0x2840.
> 3. **(b)** 0x2840 differs from 0x3A40 only in A12 and A9, which are not compared, so it is a copy of the data register. A timer placed there would answer the same reads, and both interfaces would drive the data lines at once. 0x2848 has A3 = 1, a compared bit that is 0 in 0x3A40, so it is free and the timer can go there.
> 4. **(c)** The free bits are A12, A9, A2, A1 and A0, so
>
>    $$
>    2^5 = 32
>    $$
>
>    byte addresses select the interface. With full decoding only A2, A1 and A0 are free, which gives $2^3 = 8$.
>
> The common mistake is to count one extra copy per ignored line. With $n$ ignored lines there are $2^n$ copies.

<Quiz id="q4" />

<Quiz id="q5" />

## The input interface circuit {#input-circuit}

Figure 2 shows the keyboard interface. The address decoder produces My-address from A31 to A3. An AND gate combines it with Master-ready and R/W, where R/W = 1 means a read:

$$
\begin{aligned}
\text{Enable} &= \text{Master-ready} \cdot \text{R/W}\\
&\quad \cdot \text{My-address}.
\end{aligned}
$$

Enable does three things. It turns on the **[tri-state drivers](/datapath-and-control#buses)** that connect the interface to the data lines; while Enable is 0 they disconnect the interface, so it never disturbs transfers between other units. It is also sent back as **Slave-ready**, telling the processor that the data lines are valid. And a second AND gate combines it with the inverse of A2 to produce **Read-data**, which is 1 exactly when the processor reads KBD_DATA. Read-data goes to the status flag circuit and clears KIN.

A **multiplexer** sits in front of the drivers. It passes one of its inputs to its output, chosen by its select input, which is A2: KBD_DATA when A2 is 0 and KBD_STATUS when A2 is 1. Of the status bits only bit 1, KIN, is wired; the others read as 0.

![The keyboard interface. On the left the bus lines A31–A3, R/W, Master-ready, Slave-ready, A2 and D7–D0. The address decoder turns A31–A3 into My-address. An AND gate of My-address, R/W and Master-ready gives Enable, which drives Slave-ready, enables the tri-state driver on D7–D0, and feeds a second AND gate together with the inverse of A2; that AND gate gives Read-data, which goes to the status flag circuit. A multiplexer selected by A2 passes KBD_STATUS on input 1 or KBD_DATA on input 0 to the driver. At the bottom the keyboard encoder sends the ASCII code to KBD_DATA and Valid to the status flag circuit, which produces KIN for KBD_STATUS.](figures/input-interface.svg)

*Figure 2. The keyboard input interface. Enable is the AND of My-address, R/W and Master-ready.*

**A walk through key M.** Before any key is pressed, the program polls 0x4004. A2 is 1, Enable becomes 1, the multiplexer selects the status, and the data lines carry 0000 0000. The key M is pressed while no read is in progress: the drivers are off, and Valid makes KIN 1. The next poll of 0x4004 returns 0000 0010. The status ANDed with 2 is no longer 0, so the program reads 0x4000: A2 is 0, the multiplexer selects the data, and the lines carry 0100 1101, which is 0x4D, M. The same read makes Read-data 1, which clears KIN, so the next poll returns 0 again.

The C model below follows the circuit signal by signal: the decoder, Enable, the multiplexer and Read-data.

```c id="iface-core"
static unsigned char kbd_data;     /* KBD_DATA, loaded by the encoder */
static int kin;                    /* the status flag, bit 1 of KBD_STATUS */

static int my_address(unsigned a)  /* the decoder compares A31..A3 */
{
    return (a >> 3) == (0x4000u >> 3);
}

/* One bus read. Returns Slave-ready; *lines gets D7..D0 if driven. */
static int bus_read(unsigned a, int master_ready, int rw,
                    unsigned char *lines)
{
    int enable = master_ready && rw && my_address(a);
    int a2 = (a >> 2) & 1;
    if (!enable)
        return 0;                  /* drivers off, no Slave-ready */
    *lines = a2 ? (unsigned char)(kin << 1) : kbd_data;  /* the mux */
    if (!a2)
        kin = 0;                   /* Read-data clears KIN */
    return 1;                      /* Slave-ready = Enable */
}

static void key(char c)            /* Valid rises while no read runs */
{
    kbd_data = (unsigned char)c;
    kin = 1;
}
```

<details><summary>Full program</summary>

```c title="iface.c"
#include <stdio.h>

static unsigned char kbd_data;     /* KBD_DATA, loaded by the encoder */
static int kin;                    /* the status flag, bit 1 of KBD_STATUS */

static int my_address(unsigned a)  /* the decoder compares A31..A3 */
{
    return (a >> 3) == (0x4000u >> 3);
}

/* One bus read. Returns Slave-ready; *lines gets D7..D0 if driven. */
static int bus_read(unsigned a, int master_ready, int rw,
                    unsigned char *lines)
{
    int enable = master_ready && rw && my_address(a);
    int a2 = (a >> 2) & 1;
    if (!enable)
        return 0;                  /* drivers off, no Slave-ready */
    *lines = a2 ? (unsigned char)(kin << 1) : kbd_data;  /* the mux */
    if (!a2)
        kin = 0;                   /* Read-data clears KIN */
    return 1;                      /* Slave-ready = Enable */
}

static void key(char c)            /* Valid rises while no read runs */
{
    kbd_data = (unsigned char)c;
    kin = 1;
}

static const char *who(unsigned a) /* both decoders of the example */
{
    if (a >> 3 == 0x4000u >> 3) return a >> 2 & 1 ? "KBD_STATUS" : "KBD_DATA";
    if (a >> 3 == 0x4010u >> 3) return a >> 2 & 1 ? "DISP_STATUS" : "DISP_DATA";
    return "nobody";
}

static void bits(unsigned char v)
{
    for (int i = 7; i >= 0; i--)
        printf("%d%s", v >> i & 1, i == 4 ? " " : "");
}

static void read_and_show(unsigned a)
{
    unsigned char lines = 0;
    int sr = bus_read(a, 1, 1, &lines);
    printf("read  0x%04X  Slave-ready %d  lines ", a, sr);
    bits(lines);
    printf("  KIN %d\n", kin);
}

int main(void)
{
    unsigned addrs[] = {0x4000, 0x4004, 0x4006, 0x4005, 0x4008, 0x4014};
    for (int i = 0; i < 6; i++)
        printf("0x%04X  A31..A3 = 0x%03X  A2 = %u  %s\n", addrs[i],
               addrs[i] >> 3, addrs[i] >> 2 & 1, who(addrs[i]));
    read_and_show(0x4004);
    key('M');
    printf("key M pressed                                 KIN %d\n", kin);
    read_and_show(0x4004);
    read_and_show(0x4000);
    read_and_show(0x4004);
    unsigned char lines = 0;
    printf("write 0x4000  Slave-ready %d\n", bus_read(0x4000, 1, 0, &lines));
    return 0;
}
```

</details>

The full program first decodes the addresses of the worked problem and then replays the walk through key M:

```text output-of="iface"
0x4000  A31..A3 = 0x800  A2 = 0  KBD_DATA
0x4004  A31..A3 = 0x800  A2 = 1  KBD_STATUS
0x4006  A31..A3 = 0x800  A2 = 1  KBD_STATUS
0x4005  A31..A3 = 0x800  A2 = 1  KBD_STATUS
0x4008  A31..A3 = 0x801  A2 = 0  nobody
0x4014  A31..A3 = 0x802  A2 = 1  DISP_STATUS
read  0x4004  Slave-ready 1  lines 0000 0000  KIN 0
key M pressed                                 KIN 1
read  0x4004  Slave-ready 1  lines 0000 0010  KIN 1
read  0x4000  Slave-ready 1  lines 0100 1101  KIN 0
read  0x4004  Slave-ready 1  lines 0000 0000  KIN 0
write 0x4000  Slave-ready 0
```

The last line shows a write to the keyboard: R/W is 0, so Enable stays 0 and no Slave-ready comes back. On an asynchronous bus the processor would wait for it, and a real bus ends such a transfer with a timeout, which the processor reports as a bus-error exception.

<Quiz id="q6" />

## The status flag circuit {#status-flag}

KIN must remember a key press until the processor reads the data, and it must not change while the processor is reading the status. Figure 3 shows the circuit that achieves both.

- A **flip-flop** stores one bit, and on the rising edge of its clock its output Q takes the value of its input D. Here D is always 1 and the clock is Valid, so Q becomes 1 the moment Valid goes from 0 to 1.
- Two NOR gates, each feeding one input of the other, form a **NOR latch**, which holds one bit like the latches of [semiconductor memory](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#sram). A 1 on the input of the lower NOR gate sets it, and KIN becomes 1. A 1 on the input of the upper NOR gate, which is Read-data, resets it, and KIN becomes 0. With both inputs 0 it keeps its value.
- Between Q and the latch sits an AND gate whose other input is the inverse of Master-ready. Q can therefore set KIN only while Master-ready is 0, when no bus transfer is in progress, so KIN never changes during a read.
- Read-data resets the latch and also clears the flip-flop, so a read of KBD_DATA clears both.

![The status flag circuit. A flip-flop with D tied to 1 is clocked by Valid; its output Q goes to an AND gate whose other input is the inverse of Master-ready. The AND output drives the lower of two cross-coupled NOR gates. Read-data drives the upper NOR gate and the CLR input of the flip-flop. The upper NOR gate's output is KIN.](figures/flag-circuit.svg)

*Figure 3. The status flag circuit: a flip-flop catches the edge of Valid, and a NOR latch holds KIN.*

Figure 4 follows the circuit through three bus reads. The processor starts a status read at time 1, and Master-ready rises. Valid rises at time 2, in the middle of that read: Q becomes 1 at once, but the AND gate holds the latch input at 0, so KIN stays 0 and the read returns KIN = 0. When Master-ready falls at time 4, KIN becomes 1. The next status read, from 6 to 7, returns KIN = 1. The program then reads KBD_DATA from 9 to 10; Read-data becomes 1 at 9 and clears Q and KIN.

![Timing over time units 0 to 12. Master-ready is high from 1 to 4 for a status read, from 6 to 7 for a second status read, and from 9 to 10 for a data read. Valid rises at 2 and falls at 7.5. Q rises at 2. KIN rises only at 4, when Master-ready falls, and falls at 9. Read-data is high from 9 to 10. Dashed lines mark t = 2, 4 and 9.](figures/flag-timing.svg)

*Figure 4. Valid arrives during a status read, and KIN waits for the read to end.*

> [!DEEPER] Going deeper: why an edge and why the AND gate
>
> The flip-flop reacts to the rising edge of Valid and ignores its level. A key held down keeps Valid at 1, and after the read clears Q nothing sets it again until the next press, so one press gives one character. If Valid fed the latch directly, a held key would set KIN again as soon as the read ended.
>
> The AND gate has a second benefit. Read-data can be 1 only during a read, when Master-ready is 1, and then the AND output is 0. So the latch never sees set and reset at the same time, the one input combination for which a NOR latch has no defined next state.

<Quiz id="q7" />

### KIN meets interrupts {#kin-and-kie}

With interrupts, the keyboard of the [previous chapter](/arbitration-and-interrupts) also has KBD_CONT at 0x4008, whose bit 1 is KIE, and it requests an interrupt while KIE AND KIN is 1, the [KIRQ bit](/arbitration-and-interrupts#enable-levels) of that chapter. The processor accepts a request only while IE in PS is 1, and acceptance clears IE.

**Problem.** Initially KIE = 0, KIN = 0 and IE = 1. These events happen in order: (1) key p is pressed; (2) the program writes 2 to KBD_CONT; (3) the request is accepted; (4) the routine reads KBD_STATUS; (5) the routine reads KBD_DATA and stores the character; (6) key q is pressed; (7) key r is pressed before the routine returns; (8) Return-from-interrupt; (9) the request is accepted again and the routine reads KBD_DATA. Give KIN, KIE, the request and IE after each event. Which characters reach memory?

> [!SOLUTION] Show solution
>
> 1. Track the four bits and the data register; the request is KIE AND KIN.
>
>    | Event | KIN | KIE | Request | IE | KBD_DATA |
>    |:--|:-:|:-:|:-:|:-:|:-:|
>    | 1 key p | 1 | 0 | 0 | 1 | p |
>    | 2 write 2 to KBD_CONT | 1 | 1 | 1 | 1 | p |
>    | 3 accepted | 1 | 1 | 1 | 0 | p |
>    | 4 read KBD_STATUS | 1 | 1 | 1 | 0 | p |
>    | 5 read KBD_DATA | 0 | 1 | 0 | 0 | p |
>    | 6 key q | 1 | 1 | 1 | 0 | q |
>    | 7 key r | 1 | 1 | 1 | 0 | r |
>    | 8 return | 1 | 1 | 1 | 1 | r |
>    | 9 accepted, read | 0 | 1 | 0 | 0 | r |
>
> 2. At event 2 the request appears at once, because KIN was already 1: KIE enables requests for a character that is already waiting.
> 3. Reading the status at event 4 does not clear KIN; only reading the data does.
> 4. At event 6 the request is active but waits, because IE is 0 inside the routine. At event 7 the new code overwrites q in the single data register.
> 5. Memory receives p and r, and q is lost. The interface keeps one character, and the request bit remembers only that one is waiting, so it does not count characters.

## The display output interface {#output-interface}

The display interface has DISP_DATA and DISP_STATUS on the bus side. Toward the display it has the 8 data lines and two handshake signals, **Ready** from the display and **New-data** to it, which work like Master-ready and Slave-ready on the bus. One character goes through five steps:

1. The display is ready, asserts Ready, and DOUT becomes 1.
2. The program, polling, sees DOUT = 1 and writes the character into DISP_DATA.
3. That write clears DOUT and sets New-data to 1.
4. The display drops Ready, takes the character and shows it.
5. When it can take the next character, it asserts Ready again, and the cycle repeats.

The circuit has the same address decoder as the keyboard, and two AND gates decode the two operations:

$$
\begin{aligned}
\text{Write-data} &= \text{Master-ready} \cdot \text{My-address}\\
&\quad \cdot \overline{\text{R/W}} \cdot \overline{\text{A2}},\\
\text{Read-status} &= \text{Master-ready} \cdot \text{My-address}\\
&\quad \cdot \text{R/W} \cdot \text{A2}.
\end{aligned}
$$

Write-data loads the byte from the data lines into DISP_DATA, which drives the display's data lines. Read-status turns on a single tri-state driver that puts DOUT on data line D2; the other status bits are not driven. Slave-ready is the OR of the two, so the interface responds to both operations. The value of DOUT and New-data comes from a small **handshake control** circuit whose inputs are Write-data and Ready.

### A state machine for the handshake {#handshake-fsm}

The handshake control is a **state machine**: a circuit that is always in one of a few states and moves to the next state according to its inputs. Its outputs depend only on the state. Figure 5 shows the three states, with New-data and DOUT in each:

- **A**, idle: New-data 0, DOUT 1. On Write-data = 1 with Ready = 1 it goes to B; otherwise it stays.
- **B**, character offered: New-data 1, DOUT 0. When Ready falls to 0 it goes to C, whatever Write-data is.
- **C**, display busy: New-data 0, DOUT 0. When Ready returns to 1 and Write-data is 0 it goes to A.

![Three states as circles. A: New-data 0, DOUT 1. B: New-data 1, DOUT 0. C: New-data 0, DOUT 0. An arrow labelled 11 goes from A to B, x0 from B to C, and 01 from C to A. A loops to itself on any other input, B on x1, C on any other input. The legend says the arrow label is Write-data then Ready, and x is either 0 or 1.](figures/output-fsm.svg)

*Figure 5. The handshake control of the display interface. Arrow labels give Write-data, then Ready.*

The program below runs the machine on six steps of inputs.

```c title="handshake.c"
#include <stdio.h>

enum state { A, B, C };
static const char name[] = "ABC";
static const int new_data[] = {0, 1, 0}, dout[] = {1, 0, 0};

static enum state next(enum state s, int wd, int ready)
{
    switch (s) {
    case A:  return wd && ready ? B : A;   /* a write starts a transfer */
    case B:  return ready ? B : C;         /* the display took the data */
    default: return !wd && ready ? A : C;  /* write over, display ready */
    }
}

int main(void)
{
    int wd[] = {0, 1, 1, 0, 0, 0}, ready[] = {1, 1, 1, 0, 0, 1};
    enum state s = A;
    for (int i = 0; i < 6; i++) {
        s = next(s, wd[i], ready[i]);
        printf("step %d  Write-data %d  Ready %d  -> %c  New-data %d  DOUT %d\n",
               i + 1, wd[i], ready[i], name[s], new_data[s], dout[s]);
    }
    return 0;
}
```

```text output-of="handshake.c"
step 1  Write-data 0  Ready 1  -> A  New-data 0  DOUT 1
step 2  Write-data 1  Ready 1  -> B  New-data 1  DOUT 0
step 3  Write-data 1  Ready 1  -> B  New-data 1  DOUT 0
step 4  Write-data 0  Ready 0  -> C  New-data 0  DOUT 0
step 5  Write-data 0  Ready 0  -> C  New-data 0  DOUT 0
step 6  Write-data 0  Ready 1  -> A  New-data 0  DOUT 1
```

In step 1 nothing happens. The write in step 2 moves the machine to B, where New-data is 1 and DOUT 0. In step 3 the write is still on the bus and Ready has not yet fallen, so the machine stays in B. In step 4 Ready falls, meaning the display has seen the data, and the machine moves to C. It stays there in step 5, and in step 6 Ready returns with no write in progress, so the machine returns to A and DOUT is 1 again.

The condition Write-data = 0 on the arrow from C to A matters when a write lasts longer than the display. Without it, a single long write would take the machine from C back to A and then at once to B again, sending the same character twice.

<Quiz id="q8" />

## From parallel to serial {#to-serial}

The interfaces here move a byte at a time over 8 wires, so they never need the sixth job of an interface. A device at some distance is usually connected by a single wire, and its interface must then turn each byte into a timed sequence of bits and back, which is the sixth job, format conversion. [Serial interfaces and USB](/serial-interfaces-and-usb) builds that interface, with its [start and stop bits](/serial-interfaces-and-usb#start-stop) and a receiver that [samples each bit in its middle](/serial-interfaces-and-usb#sampling). [The I/O path for a sensor](/design-the-io-path-for-a-sensor#final-design) then combines decoding, flags, interrupts and DMA in one design.

## Sources {#sources}

- The keyboard and display interfaces, their register addresses, the status flag circuit, the output handshake and its state machine, and the treatment of exceptions for recovery, debugging and privilege follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, 2012, the section on exceptions in chapter 3 and section 7.4.
- RISC-V cause numbers, sepc, sstatus, sie and satp follow The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, and the division rules follow Volume I, the M extension.
- The x86 classes of faults, traps and aborts follow the Intel 64 and IA-32 Architectures Software Developer's Manual, Volume 3, chapter on interrupt and exception handling.
