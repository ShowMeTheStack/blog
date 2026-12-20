---
title: "External Interrupts: the PLIC (and Where AIA Goes Next)"
slug: "riscv-plic"
date: "2026-12-22"
updated: "2026-12-22"
description: "How a RISC-V platform turns many device interrupt lines into one external-interrupt bit per hart and mode: the PLIC's sources, contexts, priorities, thresholds and claim/complete protocol, driven on QEMU from M-mode and S-mode, and a first look at the Advanced Interrupt Architecture that replaces it."
tags: [risc-v, plic, interrupts, external-interrupts, claim-complete, aia, imsic, aplic, privileged-architecture]
series: "RISC-V"
series_order: 26
teaches: [plic-sources-contexts, plic-priority-threshold, claim-complete, plic-per-hart-context-map, aia-aplic-imsic-overview]
mentions: [interrupts, polling-vs-vectored-identification, interrupt-enable-pending, device-interface-registers]
prerequisites: [riscv-satp-tlb-and-page-faults]
merged_from: []
---

A RISC-V hart has one bit that says "a device wants attention" for each privilege mode that can take interrupts: MEIP in `mip` for machine mode and SEIP for supervisor mode. QEMU's `virt` board has a UART, a real-time clock and eight virtio device slots, and a real board has dozens of devices. Something outside the hart has to collect all of their interrupt lines, decide which one matters most, and tell the right hart in the right mode. On most RISC-V platforms built so far, that component is the **Platform-Level Interrupt Controller**, the PLIC.

This chapter takes the PLIC apart: its sources and contexts, the priority, enable and threshold registers that decide what a hart sees, and the claim/complete protocol every handler follows. Two bare-metal programs then drive QEMU's PLIC, first by polling its registers from M-mode and then by taking real interrupts in S-mode. The last section looks at the Advanced Interrupt Architecture (AIA), which newer RISC-V systems use in its place.

**Prerequisites:** [Traps I](/riscv-trap-causes) for interrupt cause codes, the pending and enable bits in `mip` and `mie`, and delegation with `mideleg`; [Traps II](/riscv-trap-entry-and-return) for `stvec` and `sret`; [Supervisor mode](/riscv-supervisor-mode) for `sie` and `sstatus`. What an interrupt is and why devices use them is in [the processor's memory and I/O](/memory-and-io-around-the-processor#interrupts), and device registers reached by loads and stores are in [the same chapter](/memory-and-io-around-the-processor#device-registers).

## One pending bit, many devices {#problem}

When SEIP is set, the hart knows that some device needs service, but the bit cannot say which one. A UART, a disk and a network card all feed the same bit. Three questions follow, and the hart cannot answer any of them on its own.

- **Which device?** The handler needs a number that names the source.
- **Which first?** If the disk and the UART interrupt together, one must be served first, and the kernel should be able to silence one device without turning off every external interrupt.
- **Which hart?** On a multicore machine a keyboard interrupt could go to hart 0 or hart 1, and the kernel may want to choose.

Older buses answered these questions with daisy chains, polling and interrupt vectors, as described in [arbitration and interrupts](/arbitration-and-interrupts#identification). The RISC-V privileged specification leaves the answer to the platform. It defines only [the pending bits MEIP and SEIP, the enable bits MEIE and SEIE](/riscv-trap-causes#pending-and-enabled), and the traps they cause: interrupt code 11 for a machine external interrupt and 9 for a supervisor external interrupt, which are also the bit numbers in `mip` and `mie`. The PLIC is a separate memory-mapped device with its own specification, the RISC-V Platform-Level Interrupt Controller Specification. QEMU's `virt` machine has one at physical address 0xc000000 in its memory map.

## Sources, gateways and contexts {#sources-contexts}

The PLIC connects two kinds of endpoints. On one side are **interrupt sources**, the devices' interrupt lines, numbered from 1 up to at most 1023. Number 0 is reserved and means "no interrupt". The board decides which device gets which number. On QEMU's `virt` machine the virtio devices are sources 1 to 8, the UART is source 10 and the real-time clock (RTC) is source 11.

On the other side are **interrupt targets**. A target is normally a **hart context**: one privilege mode on one hart. A hart that can take external interrupts in M-mode and in S-mode is two contexts, because MEIP and SEIP are separate inputs to the hart. The specification allows up to 15872 contexts. QEMU's `virt` machine gives each hart an M-mode context and an S-mode context, numbered in that order:

$$
\begin{aligned}
\text{M-mode context of hart } h &= 2h,\\
\text{S-mode context of hart } h &= 2h + 1.
\end{aligned}
$$

So hart 0 has contexts 0 and 1, hart 1 has contexts 2 and 3, and hart 2 has contexts 4 and 5. This numbering is a property of the board and appears nowhere in the PLIC specification, which leaves the mapping of contexts to harts and modes to each vendor. Portable software reads it from the [device tree](/riscv-boot-sbi-and-device-trees#dt-devices), where the PLIC's `interrupts-extended` property lists one entry per context in order, each naming a hart and the interrupt code that context drives (11 for M-mode, 9 for S-mode). On a board whose hart 0 has no S-mode, hart 0 has one context only and every later number shifts down by one; under KVM, QEMU gives each hart only its S-mode context.

Between each source and the PLIC core sits a **gateway**. A device signals in one of two ways. A level-triggered line stays high as long as the device needs service, and an edge-triggered line pulses once per event. The gateway turns either kind of signal into one **interrupt request**, which sets the source's **pending bit** in the core, and then forwards nothing more from that source until software reports that the handler has finished. At most one request per source is pending at any time.

![The PLIC between devices and harts. At the top, three devices: the virtio disk on source 1, the UART on source 10 and the RTC on source 11. Each line enters a gateway, and the gateways feed the PLIC core, which holds one pending bit and one priority per source, and per context an enable bit for each source, a threshold and a claim/complete register. Below the core, four contexts: context 0 is hart 0 in M-mode and drives hart 0's MEIP, context 1 is hart 0 in S-mode and drives its SEIP, contexts 2 and 3 do the same for hart 1.](figures/plic-overview.svg)

*Figure 1. Sources enter through gateways; the core decides, for each context separately, whether to raise that context's external-interrupt bit.*

For each context the core computes one bit, the context's **external interrupt pending** (EIP) bit, and that bit is what the hart receives. For an M-mode context it appears as MEIP in `mip`, for an S-mode context as SEIP. From there on, the hart treats it like any other pending bit: whether a trap happens depends on the enable bits and on delegation, as in [Traps I](/riscv-trap-causes#pending-and-enabled).

<Quiz id="q1" />

## Priority, enable and threshold {#priority-threshold}

Three kinds of register decide what each context sees.

- **Priority**, one per source. A small unsigned number: 0 means "never interrupt", 1 is the lowest active priority, and the highest is chosen by the platform. QEMU's PLIC has 3 priority bits, so priorities run from 0 to 7.
- **Enable**, one bit per source per context. A source whose enable bit is clear in a context never reaches that context, whatever its priority. This is how a kernel routes a device to some harts and not to others.
- **Threshold**, one per context. The context ignores every source whose priority is less than or equal to its threshold. A threshold of 0 lets every source with a non-zero priority through, and on QEMU a threshold of 7 masks everything.

A context's EIP bit is 1 exactly when at least one source is pending, enabled in that context, and has a priority strictly greater than the context's threshold. When several such sources exist, the one with the highest priority is the one a handler receives first. Ties between equal priorities go to the lower source number.

![A selection worked step by step for one context with threshold 2. Four sources are pending: source 1 with priority 3, source 5 with priority 7, source 10 with priority 3 and source 11 with priority 2. Source 5 is not enabled in this context and drops out. Source 11 has priority 2, which is not above the threshold, and drops out. Sources 1 and 10 remain, both with priority 3, so the tie goes to the lower number, and source 1 is the one delivered.](figures/plic-select.svg)

*Figure 2. Four pending sources and one context with threshold 2: enable, threshold, priority and source number decide in turn.*

In Figure 2, source 5 has the highest priority of all but cannot reach this context. Source 11 is enabled, but its priority of 2 does not exceed the threshold of 2, so it is masked. Sources 1 and 10 tie at priority 3, and source 1 wins because its number is lower. The masked and disabled sources stay pending: another context with other settings may still take them, and this context will see them if its settings change.

**Problem.** Sources 1, 5 and 10 are pending and enabled in one context, with priorities 3, 7 and 3, and the context's threshold is 2. In what order does the context receive them if each is handled and finished before the next is taken? What changes if the threshold is 3?

> [!SOLUTION] Show solution
>
> 1. All three priorities exceed the threshold, since $3 > 2$ and $7 > 2$, so all three can reach the context.
> 2. Source 5 has the highest priority, 7, so it comes first.
> 3. Sources 1 and 10 tie at priority 3. The tie goes to the lower number, so source 1 comes second and source 10 third. The order is 5, 1, 10.
> 4. With a threshold of 3, only source 5 is delivered, because a priority must be strictly greater than the threshold and $3 > 3$ is false. Sources 1 and 10 stay pending until the threshold drops or another context takes them.

<Quiz id="q2" />

## The register map {#register-map}

All of the PLIC's state is reached with ordinary 32-bit loads and stores (`lw` and `sw`) at fixed offsets from its base address. The specification fixes the offsets, so the same formulas work on QEMU and on any board that follows it; only the base address changes.

| Offset | Registers | Layout |
|---|---|---|
| 0x0 | priorities | one word per source $s$, at $4s$ |
| 0x1000 | pending bits | bit $s \bmod 32$ of word $\lfloor s/32 \rfloor$ |
| 0x2000 | enable bits | 0x80 bytes per context $c$, packed like the pending bits |
| 0x200000 | threshold | at the start of a 0x1000-byte page per context $c$ |
| 0x200004 | claim/complete | at offset 4 in the same page |

Each context's enable area is 0x80 bytes, which is 1024 bits, one for each possible source number. Each context also has a whole 4 KiB page for its threshold and claim/complete registers. Because each context's registers sit in their own page, page tables or PMP can let one hart or mode reach its context's threshold and claim/complete registers and keep it out of the others. The page of context $c$ starts at $\text{0x200000} + c \times \text{0x1000}$. Source 0 does not exist, so its priority word is reserved and bit 0 of the first pending and enable words is always 0.

![The PLIC's address space from the base. Priorities from offset 0x0, one word per source; pending bits from 0x1000; enable bits from 0x2000, 0x80 bytes per context; from 0x200000, one 0x1000-byte page per context, ending at 0x4000000 from the base. A zoom on the first four context pages shows context 0 (hart 0, M) at 0x200000, context 1 (hart 0, S) at 0x201000, context 2 (hart 1, M) at 0x202000 and context 3 (hart 1, S) at 0x203000, each with the threshold at offset 0 and the claim/complete register at offset 4. A box at the bottom gives the absolute addresses of context 1 on QEMU: enable word 0xc002080, threshold 0xc201000 and claim/complete 0xc201004 for that context.](figures/plic-map.svg)

*Figure 3. The PLIC register map, the first four context pages on QEMU's `virt` machine, and the absolute addresses of context 1 (hart 0, S-mode).*

The bare-metal programs later in this chapter write these formulas as C macros, so that every register is one expression:

```c id="plic-macros"
#define PLIC          0x0c000000UL
#define PRIORITY(s)   (PLIC + 4 * (s))
#define PENDING       (PLIC + 0x1000)
#define ENABLE(c)     (PLIC + 0x2000 + 0x80 * (c))
#define THRESHOLD(c)  (PLIC + 0x200000 + 0x1000 * (c))
#define CLAIM(c)      (PLIC + 0x200004 + 0x1000 * (c))
```

`ENABLE(c)` is the first enable word of context `c`, which covers sources 0 to 31; source $s$ is in word $\lfloor s/32 \rfloor$, at 4 bytes per word. The last context the specification allows is number 15871, so the context pages end at $\text{0x200000} + 15872 \times \text{0x1000} = \text{0x4000000}$, and the whole PLIC fits in a 64 MiB window. QEMU's `virt` machine reserves a smaller window, sized for the most harts it can have.

**Problem.** Find the absolute address of the claim/complete register of hart 1's S-mode context on QEMU, and the address and bit of source 10's enable bit in that context.

> [!SOLUTION] Show solution
>
> 1. Hart 1's S-mode context is $c = 2 \cdot 1 + 1 = 3$.
> 2. Its claim/complete register is at
>
>    $$
>    \begin{aligned}
>    &\text{0xc000000} + \text{0x200004}\\
>    &\quad + 3 \times \text{0x1000} = \text{0xc203004}.
>    \end{aligned}
>    $$
>
> 3. Source 10 lies in enable word $\lfloor 10/32 \rfloor = 0$, the context's first:
>
>    $$
>    \begin{aligned}
>    &\text{0xc000000} + \text{0x2000}\\
>    &\quad + 3 \times \text{0x80} = \text{0xc002180}.
>    \end{aligned}
>    $$
>
> 4. Within that word it is bit $10 \bmod 32 = 10$, the value $2^{10} = \text{0x400}$.

<Quiz id="q3" />

## Claim and complete {#claim-complete}

The register at offset 4 of each context's page has two meanings, one for a read and one for a write. Together they form the protocol every PLIC handler follows.

1. **Claim.** The handler reads its context's claim/complete register. In one indivisible step the PLIC finds the highest-priority pending source enabled in this context, clears that source's pending bit, and returns its number. If nothing is pending for the context, the read returns 0. From now until the complete, the source is **in service**: its gateway forwards no new request from it.
2. **Handle.** The handler calls the driver for that source number. The driver talks to the device itself, for example by reading the received byte from the UART, and this makes the device lower its interrupt line.
3. **Complete.** The handler writes the same source number back to the same register. The PLIC passes this on to the source's gateway, which may now forward the next request from that device.

Why is the claim a read? A read returns a value and changes state in a single bus transaction. If two harts take the same interrupt at the same moment, their two reads reach the PLIC one after the other. The first gets the source number and clears the pending bit, and the second gets 0, or another source if one is pending for its context. A protocol of "read the pending bits, then write to clear one" would need two transactions, and both harts could read the same bit before either cleared it. The specification calls the claim register non-idempotent for this reason: every read may consume an interrupt, so it must never be read speculatively or by accident. In C, every access goes through a `volatile` pointer, because a compiler may merge two plain reads of the same address into one.

The specification adds three rules that matter in practice. A claim is legal at any time, even when the context's EIP bit is 0, and it is not affected by the threshold: it returns the highest-priority pending source enabled in the context, whatever the threshold. The PLIC does not check that a complete names the source this context last claimed. And a complete that names a source not currently enabled in the context is silently ignored. A handler that received 0 has nothing to complete and skips the write.

![Two sources and one context, step by step, from the first program in the next section. First the UART, priority 1, and the RTC, priority 2, both raise their lines: pending bits 10 and 11 are set and MEIP is 1. A claim returns 11, the higher priority; its pending bit clears and 11 is in service, while 10 is still pending and MEIP stays 1. A second claim returns 10; nothing is pending and MEIP drops to 0. A third claim returns 0. The handler quiets both devices and completes 11 and 10; nothing is in service any more.](figures/claim-timeline.svg)

*Figure 4. Claims return sources in priority order and clear their pending bits; completes end the in-service state.*

<Quiz id="q4" />

## Watching the PLIC from M-mode {#experiment}

The protocol is easier to believe after watching it. The first program runs on QEMU's `virt` machine with no operating system, in M-mode on hart 0, so it uses context 0. It never takes a trap, because it never sets `mstatus.MIE`, which is clear after reset. It makes devices interrupt and reads the PLIC's registers and the hart's MEIP bit to see what would have happened. It needs two devices that it can make interrupt on demand, without any input from the outside. The UART raises its line when its "transmit register empty" interrupt is enabled, because its transmit register is empty at once. QEMU's RTC raises its line when an alarm is set for a time that has already passed, and time 0 always has. Each device also has a register that lowers the line again.

The program records what it sees in memory and prints the record at the end, with both devices quiet, so that its own printing cannot disturb the measurement. The first part of `main()` sets up the PLIC and runs the case of Figure 4:

```c id="plicdemo-main"
int main(void)
{
    R(PRIORITY(UART_IRQ)) = 1;
    R(PRIORITY(RTC_IRQ)) = 2;
    R(ENABLE(CTX)) = (1u << UART_IRQ) | (1u << RTC_IRQ);
    R(THRESHOLD(CTX)) = 0;

    say("-- two sources, priorities 1 and 2\n");
    uart_raise();
    rtc_raise();
    show_state("both raised");
    show_claim();
    show_claim();
    show_claim();
    uart_ack();
    rtc_ack();
    complete(RTC_IRQ);
    complete(UART_IRQ);
    show_state("both completed");
```

`R(a)` is a 32-bit `volatile` access to address `a`. `show_claim` performs one claim and records the result with the pending word and the hart's MEIP bit, and `show_state` records the pending word and MEIP without claiming. The rest of `main()` runs four more cases in the same way.

<details><summary>Full program</summary>

```c title="plicdemo.c"
// plicdemo.c: drive QEMU's PLIC from M-mode on hart 0 (context 0) with two devices,
// the UART (source 10) and the RTC (source 11). Results are logged, then printed with
// every device interrupt off, so the printing cannot disturb what was measured.
#include <stdint.h>

#define PLIC          0x0c000000UL
#define PRIORITY(s)   (PLIC + 4 * (s))
#define PENDING       (PLIC + 0x1000)
#define ENABLE(c)     (PLIC + 0x2000 + 0x80 * (c))
#define THRESHOLD(c)  (PLIC + 0x200000 + 0x1000 * (c))
#define CLAIM(c)      (PLIC + 0x200004 + 0x1000 * (c))
#define CTX           0                 /* hart 0, M-mode */
#define UART          0x10000000UL
#define RTC           0x101000UL
#define UART_IRQ      10
#define RTC_IRQ       11
#define R(a)          (*(volatile uint32_t *)(a))
#define B(a)          (*(volatile uint8_t *)(a))

__asm__(".section .text.init\n.globl _start\n_start:\n"
        "  la sp, _stack_top\n  call main\n1: j 1b\n");

static char logbuf[2048];
static int len;

static void say(const char *s) { while (*s) logbuf[len++] = *s++; }

static void num(uint32_t v, int base)
{
    char d[12];
    int n = 0;
    if (base == 16) say("0x");
    do { d[n++] = "0123456789abcdef"[v % base]; v /= base; } while (v);
    while (n) logbuf[len++] = d[--n];
}

static uint32_t meip(void)
{
    uint64_t x;
    __asm__ volatile("csrr %0, mip" : "=r"(x));
    return (x >> 11) & 1;
}

static void uart_raise(void) { B(UART + 1) = 0x02; }  /* IER: interrupt when THR empty */
static void uart_ack(void)   { B(UART + 1) = 0x00; }
static void rtc_raise(void)                           /* an alarm at time 0 fires now */
{
    R(RTC + 0x10) = 1;                                /* IRQ_ENABLED */
    R(RTC + 0x0c) = 0;                                /* ALARM_HIGH */
    R(RTC + 0x08) = 0;                                /* ALARM_LOW: arms the alarm */
}
static void rtc_ack(void)    { R(RTC + 0x1c) = 1; }  /* CLEAR_INTERRUPT */

static uint32_t claim(void)  { return R(CLAIM(CTX)); }
static void complete(uint32_t irq) { R(CLAIM(CTX)) = irq; }

static void show_claim(void)
{
    say("claim -> "); num(claim(), 10);
    say(", pending "); num(R(PENDING), 16);
    say(", MEIP "); num(meip(), 10); say("\n");
}

static void show_state(const char *what)
{
    say(what); say(": pending "); num(R(PENDING), 16);
    say(", MEIP "); num(meip(), 10); say("\n");
}

int main(void)
{
    R(PRIORITY(UART_IRQ)) = 1;
    R(PRIORITY(RTC_IRQ)) = 2;
    R(ENABLE(CTX)) = (1u << UART_IRQ) | (1u << RTC_IRQ);
    R(THRESHOLD(CTX)) = 0;

    say("-- two sources, priorities 1 and 2\n");
    uart_raise();
    rtc_raise();
    show_state("both raised");
    show_claim();
    show_claim();
    show_claim();
    uart_ack();
    rtc_ack();
    complete(RTC_IRQ);
    complete(UART_IRQ);
    show_state("both completed");

    say("-- a handler that forgets to complete\n");
    rtc_raise();
    say("claim -> "); num(claim(), 10); say("\n");
    rtc_ack();
    rtc_raise();
    show_state("second alarm");
    show_claim();
    complete(RTC_IRQ);
    show_state("after complete");
    show_claim();
    rtc_ack();
    complete(RTC_IRQ);

    say("-- threshold\n");
    rtc_raise();
    R(THRESHOLD(CTX)) = 2;
    show_state("threshold 2");
    show_claim();
    R(THRESHOLD(CTX)) = 1;
    show_state("threshold 1");
    show_claim();
    rtc_ack();
    complete(RTC_IRQ);
    R(THRESHOLD(CTX)) = 0;

    say("-- equal priorities\n");
    R(PRIORITY(UART_IRQ)) = 2;
    uart_raise();
    rtc_raise();
    show_claim();
    show_claim();
    uart_ack();
    rtc_ack();
    complete(UART_IRQ);
    complete(RTC_IRQ);

    say("-- priority 0\n");
    R(PRIORITY(RTC_IRQ)) = 0;
    rtc_raise();
    show_state("alarm at priority 0");
    show_claim();

    for (int i = 0; i < len; i++) {                   /* print with every interrupt off */
        while ((B(UART + 5) & 0x20) == 0)             /* LSR: wait until THR is empty */
            ;
        B(UART) = logbuf[i];
    }
    R(0x100000) = 0x5555;                             /* power off (sifive_test) */
    for (;;)
        ;
}
```

</details>

The program prints:

```text id="plicdemo-out"
-- two sources, priorities 1 and 2
both raised: pending 0xc00, MEIP 1
claim -> 11, pending 0x400, MEIP 1
claim -> 10, pending 0x0, MEIP 0
claim -> 0, pending 0x0, MEIP 0
both completed: pending 0x0, MEIP 0
-- a handler that forgets to complete
claim -> 11
second alarm: pending 0x800, MEIP 0
claim -> 0, pending 0x800, MEIP 0
after complete: pending 0x800, MEIP 1
claim -> 11, pending 0x0, MEIP 0
-- threshold
threshold 2: pending 0x800, MEIP 0
claim -> 0, pending 0x800, MEIP 0
threshold 1: pending 0x800, MEIP 1
claim -> 11, pending 0x0, MEIP 0
-- equal priorities
claim -> 10, pending 0x800, MEIP 1
claim -> 11, pending 0x0, MEIP 0
-- priority 0
alarm at priority 0: pending 0x800, MEIP 0
claim -> 0, pending 0x800, MEIP 0
```

**Two sources.** The pending word 0xc00 has bits 10 and 11 set, the UART and the RTC. The first claim returns 11, the RTC, because its priority 2 beats the UART's 1. The word drops to 0x400, and MEIP stays 1 because the UART is still pending. The second claim returns 10, the word becomes 0, and MEIP falls. The third claim finds nothing and returns 0, although both sources are still in service. This is the sequence drawn in Figure 4.

**A forgotten complete.** The program claims an RTC interrupt, quiets the RTC, and makes it fire a second time without completing the first. MEIP stays 0 and a claim returns 0: the second alarm cannot get through while source 11 is in service. Only after the complete does MEIP rise, and the next claim returns 11. A handler that never completes a source therefore never hears from that device again. On QEMU the second request already shows in the pending word, at 0x800, while the source is in service. A PLIC built exactly as the specification describes would hold that request in the gateway until the complete instead. In both cases nothing reaches the hart before the complete.

**Threshold.** With the RTC pending at priority 2 and the threshold at 2, MEIP is 0, because 2 is not greater than 2. Lowering the threshold to 1 raises MEIP at once, with no new event from the device. The claim at threshold 2 returned 0, although the specification says a claim ignores the threshold; QEMU's model differs here, and the box below explains how.

**Equal priorities.** With both sources at priority 2, the UART (10) is claimed before the RTC (11), as the tie rule says.

**Priority 0.** An RTC alarm at priority 0 sets its pending bit, but it never raises MEIP and is never claimed. Setting a source's priority to 0 switches it off at the PLIC for every context.

> [!DEEPER] Going deeper
> **Does the threshold affect a claim?** In the threshold case above, the claim at threshold 2 returned 0 although the RTC was pending and enabled. The specification says a claim is not affected by the threshold and returns the highest-priority pending source enabled in the context. QEMU's model starts its search at the threshold instead, so a masked source cannot be claimed there. The specification even suggests polling by setting the threshold to the maximum and claiming periodically; on QEMU such a loop finds nothing. Portable handlers depend on neither behaviour: they claim after an interrupt, and they check for 0.
>
> **Pending bits that only rise.** In QEMU's model a device lowering its line does not clear the pending bit; only a claim does. That matches the specification, which says a gateway cannot take back a request once the core has it. A handler may therefore claim a source whose device no longer needs service, and the driver must cope with finding nothing to do.
>
> **SEIP has a software half.** M-mode can write `mip.SEIP` itself. The S-mode external interrupt is pending when either that software bit or the PLIC's signal is 1, which lets firmware or a hypervisor inject an external interrupt into S-mode without any device.

<Quiz id="q5" />

## Taking the interrupt in S-mode {#s-mode-handler}

An operating system does not poll the PLIC; it lets the interrupt trap. For a device interrupt to reach supervisor code, every link of a chain must be in place, and the second program sets each one up:

1. The source has a non-zero priority, it is enabled in the hart's S-mode context (context 1 for hart 0), and the context's threshold is below the source's priority.
2. M-mode [delegates](/riscv-privilege-levels#delegation) supervisor external interrupts by setting bit 9 of `mideleg`. M-mode also opens memory to S-mode with one PMP entry, which [the next chapter](/riscv-pmp#open-entry) explains, and drops to S-mode with `mret`.
3. S-mode sets [`sie.SEIE`](/riscv-supervisor-mode#sie-sip) (bit 9) and points `stvec` at its handler.
4. `sstatus.SIE` is 1, or the hart is running in U-mode.

When the PLIC raises SEIP, the hart traps to S-mode with `scause` showing an interrupt (the top bit, bit 63) with code 9. The handler then claims, handles and completes. Since several sources may be pending at once, it claims again after each complete, and returns with `sret` only when a claim returns 0. The specification suggests this: after one claim, the EIP bit may still be 1 because of another source, and serving it now saves a second trap.

```c id="plicirq-handler"
__attribute__((interrupt("supervisor"), aligned(4)))
static void s_trap(void)
{
    uint64_t cause;
    uint32_t irq;

    __asm__ volatile("csrr %0, scause" : "=r"(cause));
    say("trap: interrupt "); num(cause >> 63);
    say(", code "); num(cause & 0xff); say("\n");
    while ((irq = R(CLAIM(CTX))) != 0) {          /* claim */
        say("  claim "); num(irq);
        if (irq == UART_IRQ)                      /* handle: quiet the device */
            uart_quiet();
        else if (irq == RTC_IRQ)
            rtc_quiet();
        R(CLAIM(CTX)) = irq;                      /* complete */
        say(", complete "); num(irq); say("\n");
    }
    say("  claim 0, sret\n");
    traps++;
}
```

The `interrupt("supervisor")` attribute asks GCC to save every register the function uses, including those its calls may change, and to end the function with `sret` instead of `ret`; [Traps II](/riscv-trap-entry-and-return#context-save) builds the same save area by hand. `aligned(4)` keeps the address valid for `stvec`. With `CTX` set to 1, the program sets priority 1 for the UART and 2 for the RTC, makes the UART interrupt and sets `sstatus.SIE`. After the handler returns it clears SIE, makes both devices interrupt, and sets SIE again.

<details><summary>Full program</summary>

```c title="plicirq.c"
// plicirq.c: real external interrupts in S-mode on hart 0, through PLIC context 1.
// M-mode opens memory to S-mode, delegates supervisor external interrupts and drops to
// S-mode. S-mode sets up the PLIC, enables SEIE and SIE, and makes the UART and the RTC
// interrupt; its handler claims, quiets the device, completes, and claims again until 0.
#include <stdint.h>

#define PLIC          0x0c000000UL
#define PRIORITY(s)   (PLIC + 4 * (s))
#define ENABLE(c)     (PLIC + 0x2000 + 0x80 * (c))
#define THRESHOLD(c)  (PLIC + 0x200000 + 0x1000 * (c))
#define CLAIM(c)      (PLIC + 0x200004 + 0x1000 * (c))
#define CTX           1                 /* hart 0, S-mode */
#define UART          0x10000000UL
#define RTC           0x101000UL
#define UART_IRQ      10
#define RTC_IRQ       11
#define R(a)          (*(volatile uint32_t *)(a))
#define B(a)          (*(volatile uint8_t *)(a))
#define CSRW(c, v)    __asm__ volatile("csrw " #c ", %0" : : "r"(v))
#define CSRS(c, v)    __asm__ volatile("csrs " #c ", %0" : : "r"(v))
#define CSRC(c, v)    __asm__ volatile("csrc " #c ", %0" : : "r"(v))
#define SEIE          (1UL << 9)        /* sie: supervisor external interrupt enable */
#define SIE           (1UL << 1)        /* sstatus: S-mode interrupt enable */

__asm__(".section .text.init\n.globl _start\n_start:\n"
        "  la sp, _stack_top\n  call mstart\n1: j 1b\n");

static char logbuf[1024];
static int len;
static volatile int traps;

static void say(const char *s) { while (*s) logbuf[len++] = *s++; }

static void num(uint64_t v)
{
    char d[24];
    int n = 0;
    do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) logbuf[len++] = d[--n];
}

static void uart_raise(void) { B(UART + 1) = 0x02; }  /* IER: interrupt when THR empty */
static void uart_quiet(void) { B(UART + 1) = 0x00; }
static void rtc_raise(void)                           /* an alarm at time 0 fires now */
{
    R(RTC + 0x10) = 1;
    R(RTC + 0x0c) = 0;
    R(RTC + 0x08) = 0;
}
static void rtc_quiet(void)  { R(RTC + 0x1c) = 1; }

__attribute__((interrupt("supervisor"), aligned(4)))
static void s_trap(void)
{
    uint64_t cause;
    uint32_t irq;

    __asm__ volatile("csrr %0, scause" : "=r"(cause));
    say("trap: interrupt "); num(cause >> 63);
    say(", code "); num(cause & 0xff); say("\n");
    while ((irq = R(CLAIM(CTX))) != 0) {          /* claim */
        say("  claim "); num(irq);
        if (irq == UART_IRQ)                      /* handle: quiet the device */
            uart_quiet();
        else if (irq == RTC_IRQ)
            rtc_quiet();
        R(CLAIM(CTX)) = irq;                      /* complete */
        say(", complete "); num(irq); say("\n");
    }
    say("  claim 0, sret\n");
    traps++;
}

static void s_main(void)
{
    CSRW(stvec, (uint64_t)s_trap);
    R(PRIORITY(UART_IRQ)) = 1;
    R(PRIORITY(RTC_IRQ)) = 2;
    R(ENABLE(CTX)) = (1u << UART_IRQ) | (1u << RTC_IRQ);
    R(THRESHOLD(CTX)) = 0;
    CSRS(sie, SEIE);

    say("-- the UART alone\n");
    uart_raise();
    CSRS(sstatus, SIE);                           /* the trap is taken here */
    while (traps < 1)
        ;
    CSRC(sstatus, SIE);

    say("-- the UART and the RTC together\n");
    uart_raise();
    rtc_raise();
    CSRS(sstatus, SIE);
    while (traps < 2)
        ;
    CSRC(sstatus, SIE);

    for (int i = 0; i < len; i++) {               /* print with every interrupt off */
        while ((B(UART + 5) & 0x20) == 0)
            ;
        B(UART) = logbuf[i];
    }
    R(0x100000) = 0x5555;                         /* power off (sifive_test) */
    for (;;)
        ;
}

void mstart(void);
void mstart(void)
{
    CSRW(pmpaddr0, -1UL);                         /* PMP: S-mode may reach all memory */
    CSRW(pmpcfg0, 0x1fUL);
    CSRW(mideleg, SEIE);                          /* supervisor external interrupts to S */
    CSRS(mstatus, 1UL << 13);                     /* FS = Initial: the handler may save FP registers */
    CSRC(mstatus, 3UL << 11);
    CSRS(mstatus, 1UL << 11);                     /* MPP = S */
    CSRW(mepc, (uint64_t)s_main);
    __asm__ volatile("mret");
}
```

</details>

The program prints:

```text id="plicirq-out"
-- the UART alone
trap: interrupt 1, code 9
  claim 10, complete 10
  claim 0, sret
-- the UART and the RTC together
trap: interrupt 1, code 9
  claim 11, complete 11
  claim 10, complete 10
  claim 0, sret
```

The first trap shows the whole chain: interrupt bit 1, code 9, a supervisor external interrupt, and a claim of 10 from context 1. In the second case both devices were pending when SIE was set, so the hart took one trap, and the loop served the RTC first, because of its higher priority, then the UART, then found nothing. Each device is quieted before its complete, which is the order the next section argues for.

## Forgotten completes and interrupt storms {#mistakes}

Each step of the protocol has its own way to go wrong.

**Forgetting the complete.** The source stays in service forever. Its gateway never forwards another request to the PLIC core, so the device goes silent for every context on every hart, as the first program showed. In a kernel, this freezes the console after its first UART interrupt, or the disk after its first disk interrupt. Nothing crashes, which makes the bug hard to find.

**Forgetting the device.** If the handler completes the source but the driver never makes the device lower its line, a level-triggered gateway sees the line still high and forwards a new request at once. The hart takes the interrupt again, the handler claims, does nothing useful, completes, and the cycle repeats. This is an **interrupt storm**: the hart spends all its time in the handler and the rest of the system starves. The order is therefore claim, then handle the device so that it lowers its line, then complete. A handler that completes before handling does no permanent harm, but on a level-triggered source it gets one extra interrupt for an event that is already being served.

**Treating 0 as a source.** A claim can return 0 even right after an external-interrupt trap. Another hart may have claimed the source first, or an earlier claim in the same handler may have taken it. The handler must check for 0, skip the driver and skip the complete.

**Disabling a source while it is in service.** A complete that names a source not enabled in the context is ignored. If a driver clears a source's enable bit between the claim and the complete, the complete is lost and the source stays in service even after the enable bit is set again. Software that changes enable bits completes any claimed source first.

When a driver storms and cannot be fixed at once, the PLIC offers three ways to silence the source. Clearing its enable bit in one context affects only that context. Setting its priority to 0 silences it for every context. Raising a context's threshold silences every source at or below the new level for that context, so it reaches further than the one device.

<Quiz id="q6" />

## Interrupts on several harts {#harts}

The PLIC sends an interrupt to every context that has the source enabled and a low enough threshold. If the UART is enabled in the S-mode contexts of three harts, one received byte raises SEIP on all three. Each hart that has interrupts enabled takes the trap and claims. One claim returns 10 and clears the pending bit; the others return 0, and on those harts the handler returns without doing anything. The specification calls this multicasting: the fastest hart serves the interrupt, at the cost of wasted traps on the others. A kernel that wants one hart to serve a device enables the source in that hart's context only, and it can move the device to another hart later by changing two enable bits.

Each hart needs its own setup. A kernel that boots hart $h$ in S-mode enables its devices in context $2h + 1$ on QEMU, sets that context's threshold, and sets `sie.SEIE` on hart $h$; the priorities are shared by all contexts and are set once. A handler always claims from its own hart's context, so it needs to know [which hart it runs on](/riscv-boot-sbi-and-device-trees#bios-none).

> [!DEEPER] Going deeper
> **Nested interrupts.** The PLIC treats every context on its own and has no idea of one interrupt preempting the handler of another. A kernel that wants a high-priority device to interrupt the handler of a low-priority one does it in software: after the claim it saves `sepc`, `scause` and `sstatus` (a nested trap overwrites them), saves the context's threshold and raises it to the claimed source's priority, and sets `sstatus.SIE` again. When the device has been handled it clears `sstatus.SIE`, restores the threshold, completes the source, and restores `sepc` and `sstatus` before `sret`. Only sources with a higher priority than the one in service can then interrupt the handler.
>
> **Polling instead of trapping.** A claim is always legal, so a hart can clear `sie.SEIE` and claim in a loop. The specification describes this as the simple way to poll, and it works on QEMU as long as the threshold stays below the sources' priorities.

<Quiz id="q7" />

## Where AIA goes next {#aia}

The PLIC has three costs that grow with the size of the machine. Every claim and complete is a load or store that travels to a device on the bus. Multicasting makes several harts trap for one interrupt. And a hypervisor cannot hand a guest a slice of the PLIC: a context drives the physical hart's MEIP or SEIP, not the guest's, and the enables and priorities live in pages shared by all contexts, so each guest's accesses to its virtual PLIC must trap and be emulated in software. PCI Express devices, in addition, signal interrupts as **message-signalled interrupts** (MSIs), which are memory writes, and the PLIC has no direct way to receive them. The RISC-V Advanced Interrupt Architecture (AIA) addresses these limits with two new components.

The **IMSIC** (incoming MSI controller) sits next to each hart. It holds one **interrupt file** for each privilege level that can take external interrupts, normally one for M-mode and one for S-mode, and each file occupies its own 4 KiB page of physical addresses. A device signals an interrupt by writing a number, the interrupt identity, to a register at the start of that page; the write sets that identity's pending bit in the file. A file supports between 63 and 2047 identities, and lower identity numbers have higher priority. The hart reads and claims the best pending identity through a CSR, `mtopei` or `stopei`: a single `csrrw` that writes the register returns the identity in bits 26:16 (and the same number as its priority in bits 10:0) and clears its pending bit; a plain read only looks. A claim is then a CSR access inside the hart, with no bus round trip and no complete step, because there is no gateway waiting to be told.

The **APLIC** (advanced PLIC) takes over the wired interrupts that remain. It can deliver them directly to harts, much as a PLIC does, or, in a system with IMSICs, turn each wired interrupt into an MSI write aimed at a chosen hart's interrupt file. It is not backward compatible with the PLIC, and the AIA specification says a system without MSIs may still use the older PLIC.

![Two delivery paths side by side. Left, the PLIC: wired devices feed the PLIC, which drives MEIP and SEIP wires into each hart, and the handler claims and completes with loads and stores to the PLIC. Right, the AIA: a PCI Express device writes an MSI directly to an IMSIC, and wired devices feed an APLIC, which turns each interrupt into an MSI write. Each hart's IMSIC holds an M-mode file, an S-mode file and guest files for virtual harts; the handler claims with one CSR instruction on stopei.](figures/aia-paths.svg)

*Figure 5. With a PLIC, the interrupt travels to the hart as a wire and the handler talks to the PLIC over the bus. With the AIA, the interrupt travels as a memory write into the hart's own interrupt file.*

The design pays off most for virtualization. On a hart that implements the hypervisor extension, the IMSIC may have extra **guest interrupt files**, one per virtual hart that can receive interrupts directly, up to 63 on RV64. A hypervisor points a device's MSIs (through an IOMMU) at the guest file of the physical hart where the virtual hart runs, and the field `hstatus.VGEIN` selects which guest file acts as the guest's own S-mode file. The guest then claims its interrupts with the same `csrrw` on `stopei` that it would use on real hardware, and the hypervisor is not involved in each interrupt. [Virtual interrupts and guest timers](/virtual-interrupts-and-guest-timers#aia) builds on this. On QEMU, `-machine virt,aia=aplic-imsic` replaces the PLIC with an APLIC and IMSICs, and [a device tree](/riscv-boot-sbi-and-device-trees#device-tree) tells software which one it has.

<Quiz id="q8" />

## Exercise: the same driver in M-mode {#exercise}

Change the second program so that hart 0 takes interrupts in M-mode instead of S-mode, through context 0. Which lines must change? Work it out first, then check against the list below.

> [!SOLUTION] Show solution
>
> 1. `CTX` becomes 0, the M-mode context of hart 0, so every PLIC macro now points into context 0's enable words and page.
> 2. Delegation goes away: `mideleg` keeps bit 9 clear, and there is no `mret` to S-mode. The setup runs in M-mode.
> 3. The enables move to the machine level: `mie.MEIE` (bit 11) instead of `sie.SEIE`, and `mstatus.MIE` instead of `sstatus.SIE`.
> 4. The handler is installed in `mtvec`, reads `mcause`, and is declared `interrupt("machine")` so that it ends with `mret`. It sees interrupt code 11, a machine external interrupt.
> 5. The claim loop, the device handling and the completes stay exactly as they are. The PLIC protocol is the same in every context; only the context number and the hart's CSRs differ.
