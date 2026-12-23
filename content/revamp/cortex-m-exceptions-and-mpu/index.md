---
title: "Arm Cortex-M for Comparison I: Exceptions, the NVIC and the MPU"
slug: "cortex-m-exceptions-and-mpu"
date: "2026-12-23"
updated: "2026-12-23"
description: "Most microcontroller security papers study Arm Cortex-M chips. This chapter teaches their exception model, the hardware stack frame, the NVIC with preemption and tail-chaining, and both generations of the MPU, and it sets the MPU beside RISC-V PMP on the same policy."
tags: [hardware-security, arm, cortex-m, exceptions, nvic, interrupts, mpu, pmp, memory-protection]
series: "Hardware Security"
series_order: 7
teaches: [hws-cortex-m-exception-model, hws-nvic, hws-armv8m-mpu, hws-mpu-vs-pmp, hws-cortex-m-stacking]
mentions: [vectored-interrupts, nested-interrupts-and-stack, pmp-check-order]
prerequisites: [soc-anatomy-for-security, riscv-trap-entry-and-return]
merged_from: []
---

Most security papers about microcontrollers study an Arm Cortex-M chip. In their 2024 survey of Cortex-M security (USENIX WOOT), Tan and colleagues note that Cortex-M processors are the most widely used 32-bit microcontrollers in embedded and Internet-of-Things devices, so papers on interrupt attacks or region-based defences speak Cortex-M: Handler mode, the NVIC, MemManage, PSP. This chapter and [the next one](/trustzone-m), on TrustZone-M, the security extension of Armv8-M, give that vocabulary and set each mechanism beside its RISC-V counterpart.

This one covers the exception model, the NVIC interrupt controller and both generations of the memory protection unit (MPU), and ends with the MPU and RISC-V PMP enforcing the same policy.

**Prerequisites:** [Inside a system-on-chip](/soc-anatomy-for-security) for memory maps and who checks an access, and [trap entry and return on RISC-V](/riscv-trap-entry-and-return) for the RISC-V side of each comparison. The last sections use [PMP](/riscv-pmp).

## Modes, privilege and two stack pointers {#modes}

Three generations of the architecture are in use. Armv6-M (Cortex-M0 and M0+) is the smallest. Armv7-M (Cortex-M3, M4 and M7) added configurable fault exceptions and priority grouping. Armv8-M comes as a Baseline profile (Cortex-M23) and a Mainline profile (Cortex-M33), and its revision Armv8.1-M covers the Cortex-M55 and M85. A rule stated for Armv8-M below holds for both profiles unless the text says otherwise.

A Cortex-M core is always in one of two **modes**. **Thread mode** runs ordinary code: `main`, an RTOS task, a bare-metal loop. **Handler mode** runs exception handlers, and the core enters it only by taking an exception. Separately from the mode, code runs **privileged** or **unprivileged**. Handler mode is always privileged. In Thread mode, bit 0 of the CONTROL register, nPRIV, decides: 0 means privileged and 1 unprivileged. The core ignores writes to CONTROL from unprivileged code, so a task that has dropped its privilege can get it back only by taking an exception, usually the supervisor call `SVC`, whose handler decides what to allow.

The core has two stack pointers. The **main stack pointer** (MSP) is used after reset and always in Handler mode. The **process stack pointer** (PSP) is used in Thread mode when bit 1 of CONTROL, SPSEL, is 1. An RTOS runs the kernel and every handler on the main stack and gives each task its own process stack, switched by writing PSP, so a task that overflows its stack cannot take the handlers' stack with it. Armv8-M adds two limit registers, MSPLIM and PSPLIM (on Baseline cores only in the Secure state): an instruction that would move a stack pointer below its limit raises a UsageFault (a HardFault on Baseline) instead of writing past the stack.

![Three boxes. Thread mode, privileged: CONTROL.nPRIV = 0, stack MSP or PSP. Handler mode, always privileged: runs handlers, stack MSP only. Thread mode, unprivileged: CONTROL.nPRIV = 1, stack MSP or PSP. Arrows: privileged Thread to Handler on an exception and back on return; privileged Thread to unprivileged Thread by writing nPRIV = 1; unprivileged Thread to Handler only through an exception, for example SVC. There is no unprivileged Handler mode.](figures/modes.svg)

*Figure 1. The two modes and two privilege levels of a Cortex-M core, with the stack pointer each may use.*

On RISC-V the privilege is the mode itself (M, S or U), there is a single stack pointer register, and a trap handler finds its own stack through a scratch CSR, as [saving the interrupted registers](/riscv-trap-entry-and-return#context-save) shows. On Cortex-M, dropping to unprivileged Thread mode is a one-bit write, the cheapest isolation step there is. Even so, Tan and colleagues found that only 10 of the 1,797 firmware images they analysed ran any code unprivileged, a result [the last section](#papers) returns to.

<Quiz id="q1" />

## Exception numbers and the vector table {#vector-table}

Every exception has a number, and the number selects its handler. Numbers 1 to 15 are the processor's own exceptions, and device interrupts follow from 16 on: external interrupt $n$ is exception $16 + n$. The CMSIS headers, Arm's standard C interface for Cortex-M, number interrupts by **IRQn**, which is the exception number minus 16, so the processor's exceptions have negative IRQn values (SysTick is exception 15 and IRQn $-1$). The processor exceptions of an Armv8-M Mainline core are:

| Number | Exception | Priority | Raised by |
|---|---|---|---|
| 1 | Reset | −4 | power-on or reset |
| 2 | NMI | −2 | the non-maskable interrupt input |
| 3 | HardFault | −1 | a fault no other handler may take |
| 4 | MemManage | configurable | an MPU violation |
| 5 | BusFault | configurable | an error response from the bus |
| 6 | UsageFault | configurable | an undefined instruction, a stack-limit violation |
| 7 | SecureFault | configurable | a [TrustZone-M violation](/trustzone-m#states) |
| 11 | SVCall | configurable | the `SVC` instruction |
| 12 | DebugMonitor | configurable | debug events |
| 14 | PendSV | configurable | software, for context switches |
| 15 | SysTick | configurable | the core's periodic timer |

Reset, NMI and HardFault have fixed negative priorities, so they are more urgent than anything software can configure. The four configurable faults exist only on Mainline cores, and SecureFault only with TrustZone. A Baseline core such as the Cortex-M23 reports every fault as HardFault, and on Mainline a configurable fault that is disabled, or that arises while code of equal or higher priority runs, escalates to HardFault.

The **vector table** is an array of 32-bit words. Word 0 holds the initial value of MSP, which the core loads at reset, and word $k$ holds the address of the handler for exception $k$, at byte offset $4k$. Reset is at offset 4, SysTick at $4 \times 15 = 60$ (0x3C), and external interrupt 5, which is exception 21, at $4 \times 21 = 84$ (0x54). Bit 0 of every handler address must be 1. It marks the Thumb instruction set, the only one Cortex-M runs, and a vector with bit 0 clear faults on the handler's first instruction. The register **VTOR** holds the table's base address, so software can copy the table to RAM and point VTOR at the copy.

Whoever can write the table, or VTOR, chooses the code that runs privileged on the next interrupt. VTOR lies in the system control space, which only privileged code may write, but a table copied to RAM is ordinary memory that the MPU must protect. The MPU never checks the vector fetch itself (vectors are always read through the default memory map), so the protection has to sit on the writes that change the table.

RISC-V has a single trap vector, the base address in [`mtvec`](/riscv-trap-entry-and-return#xtvec). In direct mode every trap enters at the base. In vectored mode, interrupts enter at the base plus four times the cause number, and each slot holds an instruction, usually a jump, where a Cortex-M slot holds an address. The general idea of [vectored interrupts](/memory-and-io-around-the-processor#vectored) is the same on both. The [Ibex core](/open-riscv-cores-for-security-research#ibex), for example, runs interrupts in vectored mode and adds 15 fast local interrupt lines.

<Quiz id="q2" />

## Hardware stacking and EXC_RETURN {#stacking}

On RISC-V, a trap handler's first instructions save the registers it will use. On Cortex-M the hardware saves a fixed set before the handler's first instruction, and this is what lets an interrupt handler be an ordinary C function with no assembly wrapper.

On exception entry the core pushes eight words onto the stack the interrupted code was using, MSP or PSP: R0, R1, R2, R3, R12, LR, the return address and xPSR (the program status). These are the registers that Arm's procedure call standard lets a called function destroy. R4 to R11 are callee-saved, so a C handler saves them itself if it uses them, like any other function. The stack grows downwards, and the frame must start on an 8-byte boundary. If SP is only 4-byte aligned, the core first moves it down by 4 bytes and records that in the stacked xPSR, so the return can undo it.

After stacking, the core switches to Handler mode on MSP, loads PC from the vector table and writes a special value, **EXC_RETURN**, into LR. The handler returns with an ordinary `BX LR`. The core recognises the value, because its top byte is 0xFF and no code can run from those addresses, and unstacks the frame. Three bits of EXC_RETURN tell it how. Bit 2 names the stack to restore from (1 for PSP), bit 3 the mode to return to (1 for Thread) and bit 4 the frame type (1 for the basic eight-word frame, 0 for a frame with floating-point registers). On Armv7-M that gives six values: 0xFFFFFFF1, 0xFFFFFFF9 and 0xFFFFFFFD for the basic frame, and 0xFFFFFFE1, 0xFFFFFFE9 and 0xFFFFFFED with floating-point registers.

If the interrupted code was using the FPU (CONTROL bit 2, FPCA, is 1), the frame grows by 18 words: S0 to S15, FPSCR and one reserved word, for 26 words or 104 bytes in all. Writing them takes time, so **lazy stacking** (enabled by default through FPCCR.LSPEN) reserves the space but writes the registers only if the handler itself executes a floating-point instruction. On a Cortex-M4, entry with an active FP context and lazy stacking turned off takes 29 cycles instead of 12.

The program computes where the frame goes for three stack pointers and decodes four EXC_RETURN values.

```python title="frame.py"
# Exception entry on a Cortex-M core: where the hardware puts the stack frame,
# and what the EXC_RETURN value in LR says about the way back.
BASIC = ["R0", "R1", "R2", "R3", "R12", "LR", "ReturnAddress", "xPSR"]
FP_WORDS = 18                       # S0-S15, FPSCR and one reserved word


def push_frame(sp, fp_active=False):
    pad = sp % 8                    # 4 if SP is not on an 8-byte boundary
    words = len(BASIC) + (FP_WORDS if fp_active else 0)
    return sp - pad - 4 * words, pad, 4 * words


def exc_return(lr):
    frame = "basic frame" if lr & 0x10 else "frame with FP"
    mode = "Thread" if lr & 0x08 else "Handler"
    stack = "PSP" if lr & 0x04 else "MSP"
    return f"{frame}, return to {mode} mode on {stack}"


for sp, fp in ((0x2000_1000, False), (0x2000_0FFC, False), (0x2000_1000, True)):
    new, pad, size = push_frame(sp, fp)
    print(f"SP {sp:#_x}: pad {pad}, {size} bytes, new SP {new:#_x}")
new = push_frame(0x2000_1000)[0]
print(f"  R0 at {new:#_x}, xPSR at {new + 4 * BASIC.index('xPSR'):#_x}")
for lr in (0xFFFF_FFF1, 0xFFFF_FFF9, 0xFFFF_FFFD, 0xFFFF_FFED):
    print(f"EXC_RETURN {lr:#x}: {exc_return(lr)}")
```

```text id="out-frame"
SP 0x2000_1000: pad 0, 32 bytes, new SP 0x2000_0fe0
SP 0x2000_0ffc: pad 4, 32 bytes, new SP 0x2000_0fd8
SP 0x2000_1000: pad 0, 104 bytes, new SP 0x2000_0f98
  R0 at 0x2000_0fe0, xPSR at 0x2000_0ffc
EXC_RETURN 0xfffffff1: basic frame, return to Handler mode on MSP
EXC_RETURN 0xfffffff9: basic frame, return to Thread mode on MSP
EXC_RETURN 0xfffffffd: basic frame, return to Thread mode on PSP
EXC_RETURN 0xffffffed: frame with FP, return to Thread mode on PSP
```

With PSP at 0x2000_1000 the frame takes the 32 bytes below it, R0 at the lowest address and xPSR at the highest (Figure 2). With SP at 0x2000_0FFC the core first pads by 4 bytes. A handler that interrupted Thread code running on PSP finds 0xFFFFFFFD in LR.

![A stack drawn as a column of 32-bit slots, addresses decreasing downwards. Above 0x2000_1000 lies the task's earlier data, and 0x2000_1000 is the PSP before the exception. Below it the eight stacked words, from the top: xPSR at 0x2000_0FFC, return address at 0x2000_0FF8, LR at 0x2000_0FF4, R12 at 0x2000_0FF0, R3, R2, R1, and R0 at 0x2000_0FE0, where the new PSP points. A bracket marks the 32-byte basic frame. A note at the side says that with an active FP context 18 more words (S0 to S15, FPSCR and a reserved word) sit above R0 to xPSR, giving 104 bytes.](figures/frame.svg)

*Figure 2. The basic stack frame pushed on exception entry when PSP is 0x2000_1000.*

The frame lives in memory that the interrupted code can write. RTOS kernels rely on this: the context switch, usually in the PendSV handler, saves R4 to R11 beside the hardware frame, swaps PSP to another task's stack and returns with 0xFFFFFFFD, so the hardware unstacks the other task. The same property is a risk: code that can write a frame and cause an exception return chooses where execution resumes and in which state. With TrustZone-M the frame gains up to 10 more words of integer state and 16 more of FP state, for 52 words at most, and forged frames across the security boundary are a known attack; [the next chapter](/trustzone-m#banked) covers both.

<Quiz id="q3" />

## The NVIC: priorities and preemption {#nvic}

The **nested vectored interrupt controller** (NVIC) is part of the core. Its registers are memory-mapped in the system control space, which starts at 0xE000_E000, and the NVIC block starts at 0xE000_E100. For each interrupt it keeps an enable bit (set through ISER, cleared through ICER), a pending bit (ISPR and ICPR), an active bit (IABR) and an 8-bit priority (IPR). The architecture allows up to 496 external interrupts; a Cortex-M4 implements between 1 and 240, chosen by the chip designer.

A lower priority number means a more urgent exception. The priority field is 8 bits wide, but a core implements only its top bits: a Cortex-M4 has between 3 and 8, and the unimplemented low bits read as zero. With 3 bits the legal values are 0x00, 0x20 and so on up to 0xE0, eight levels. CMSIS's `NVIC_SetPriority` takes the short value and shifts it left into place.

The field AIRCR.PRIGROUP, bits 10 to 8 of the application interrupt and reset control register, splits the priority into two parts. With PRIGROUP $= g$, bits 7 down to $g + 1$ are the **group priority** and bits $g$ down to 0 the **subpriority**. Only the group priority decides preemption. The subpriority orders pending interrupts of equal group priority, and if both parts are equal the lower exception number goes first.

A pending exception **preempts** the running code when its group priority is numerically lower than the current execution priority: the priority of the active handler, 256 in Thread mode with no handler active, possibly lowered further by a mask register. PRIMASK set to 1 blocks every exception with configurable priority. BASEPRI set to a nonzero value blocks every exception whose priority number is equal to it or higher. FAULTMASK raises the execution priority to −1, the level of HardFault, so only NMI and reset can still preempt. Nesting works as in [any nested interrupt system](/arbitration-and-interrupts#why-nesting): the preempted handler stays active and continues when the more urgent one returns.

**Problem.** A core implements 5 priority bits and uses PRIGROUP $= 5$. An interrupt should have group priority 1 and subpriority 6. Which byte does its priority register hold, and does it preempt a handler that runs with group priority 0 and subpriority 7?

> [!SOLUTION] Show solution
>
> 1. PRIGROUP $= 5$ makes bits 7 and 6 the group priority and bits 5 to 0 the subpriority. The core implements bits 7 to 3, so the group priority has 2 implemented bits and the subpriority 3.
> 2. In the 5 implemented bits, the group priority sits above the 3 subpriority bits:
>
>    $$
>    (1 \ll 3) \mid 6 = 8 + 6 = 14.
>    $$
>
> 3. The 5 bits occupy the top of the byte, so the value is shifted left by $8 - 5 = 3$:
>
>    $$
>    14 \ll 3 = 112 = \texttt{0x70}.
>    $$
>
> 4. The running handler has group priority 0 and subpriority 7, the byte $(0 \ll 3 \mid 7) \ll 3 = 56 = \texttt{0x38}$. Its group priority 0 is more urgent than 1, so the new interrupt does not preempt it, although 0x70 has the smaller subpriority. It waits until the handler returns.

<Quiz id="q4" />

## Tail-chaining and a worked timeline {#timeline}

Stacking and unstacking cost cycles, and interrupts often come in bursts. Cortex-M cores avoid work they can prove unnecessary in three situations.

- **Tail-chaining.** When a handler returns while another exception is pending that may run in the context being returned to, the core skips the unstacking and the stacking. The frame already on the stack is the one the next handler needs, so the core only fetches the next vector.
- **Late arrival.** When a more urgent interrupt arrives while the core is still stacking for a less urgent one, the core uses the stacking in progress for the more urgent interrupt and fetches its vector instead. The less urgent one stays pending and runs later, usually by tail-chaining.
- **Pop preemption.** When an interrupt arrives during unstacking, the core may abandon the unstacking and enter the new handler.

Arm's technical reference manual for the Cortex-M4 gives the costs with zero-wait-state memory: at most 12 cycles from an interrupt to the first instruction of its handler, 10 cycles for a return, and 6 cycles for a tail-chain. The Cortex-M0 takes 16 cycles to enter a handler and the M0+ 15.

**Worked timeline.** Thread code runs on a Cortex-M4 when three interrupts arrive: A (priority 2, 40 cycles of handler work) at cycle 0, B (priority 1, more urgent, 20 cycles) at cycle 20, and C (priority 2, 15 cycles) at cycle 70. The model steps cycle by cycle with the three costs above and leaves out late arrival and pop preemption, which this example never triggers. Its key part is what happens when a handler finishes.

```python id="timeline-key"
ENTRY, RETURN, TAIL = 12, 10, 6
IRQS = {"A": (0, 2, 40), "B": (20, 1, 20), "C": (70, 2, 15)}  # arrival, priority, work

        if active and active[-1][1] == 0:              # the handler returns
            done = active.pop()[0]
            u = most_urgent(pending)
            if tail_chaining and u and IRQS[u][1] < level(active):
                pending.remove(u)
                busy, nxt = TAIL, u
                log.append((t, f"{done} done, tail-chain to {u}"))
            else:
                busy = RETURN
                log.append((t, f"{done} done, unstacking"))
```

<details><summary>Full program</summary>

```python title="nvic_timeline.py"
# A cycle-by-cycle model of the NVIC on a Cortex-M4 with zero-wait-state memory.
# Entry (stacking) takes 12 cycles, a return (unstacking) 10, and a tail-chain 6.
# Lower priority numbers are more urgent; Thread mode runs at priority 256.
# The model leaves out late arrival and pop preemption: no interrupt in the
# example arrives while the core is stacking or unstacking.
ENTRY, RETURN, TAIL = 12, 10, 6
IRQS = {"A": (0, 2, 40), "B": (20, 1, 20), "C": (70, 2, 15)}  # arrival, priority, work


def level(active):
    return IRQS[active[-1][0]][1] if active else 256


def most_urgent(pending):
    return min(pending, key=lambda n: IRQS[n][1], default=None)


def simulate(tail_chaining=True):
    pending, active, log = [], [], []      # active: stack of [name, cycles left]
    t, busy, nxt, seen = 0, 0, None, set()  # busy: cycles in a transition
    while True:
        new = [n for n, (a, _, _) in IRQS.items() if a <= t and n not in seen]
        pending, seen = pending + new, seen | set(new)
        if busy:                           # one cycle of stacking or unstacking
            busy, t = busy - 1, t + 1
            if busy == 0 and nxt:
                active.append([nxt, IRQS[nxt][2]])
                log.append((t, f"{nxt} handler starts"))
                nxt = None
            elif busy == 0:
                log.append((t, f"{active[-1][0] if active else 'Thread'} resumes"))
                if not active and len(seen) == len(IRQS) and not pending:
                    return log
            continue
        u = most_urgent(pending)
        if u and IRQS[u][1] < level(active):          # preemption
            pending.remove(u)
            busy, nxt = ENTRY, u
            log.append((t, f"{u} preempts, stacking"))
            continue
        if active:                                     # one cycle of handler work
            active[-1][1] -= 1
        t += 1
        if active and active[-1][1] == 0:              # the handler returns
            done = active.pop()[0]
            u = most_urgent(pending)
            if tail_chaining and u and IRQS[u][1] < level(active):
                pending.remove(u)
                busy, nxt = TAIL, u
                log.append((t, f"{done} done, tail-chain to {u}"))
            else:
                busy = RETURN
                log.append((t, f"{done} done, unstacking"))


for mode in (True, False):
    print("with tail-chaining:" if mode else "without tail-chaining:")
    for t, what in simulate(mode):
        print(f"  {t:4d}  {what}")
```

</details>

```text id="out-timeline"
with tail-chaining:
     0  A preempts, stacking
    12  A handler starts
    20  B preempts, stacking
    32  B handler starts
    52  B done, unstacking
    62  A resumes
    94  A done, tail-chain to C
   100  C handler starts
   115  C done, unstacking
   125  Thread resumes
without tail-chaining:
     0  A preempts, stacking
    12  A handler starts
    20  B preempts, stacking
    32  B handler starts
    52  B done, unstacking
    62  A resumes
    94  A done, unstacking
   104  Thread resumes
   104  C preempts, stacking
   116  C handler starts
   131  C done, unstacking
   141  Thread resumes
```

A runs for 8 cycles before B arrives. B preempts because 1 is less than 2, so the core pushes a second frame, this time onto MSP. When B returns, A resumes at cycle 62 and still needs 32 cycles. C arrives at cycle 70 but has the same group priority as A, so it waits. When A finishes at cycle 94, C may run in the Thread context A is returning to, so the core tail-chains: C starts at cycle 100. Without tail-chaining, the core would unstack to Thread mode (10 cycles) and stack again at once (12 cycles), and C would start at cycle 116. Tail-chaining saves $10 + 12 - 6 = 16$ cycles per back-to-back pair.

![Two timelines over cycles 0 to 140, each with lanes A, B and C. Grey bars are stacking, unstacking or tail-chaining; coloured bars are handler work; triangles mark arrivals at cycles 0, 20 and 70. With tail-chaining: A stacks from 0 to 12 and runs to 20; B stacks from 20 to 32, runs to 52 and unstacks to 62; A runs from 62 to 94; a tail-chain from 94 to 100; C runs to 115 and unstacks to 125. Without tail-chaining: the same until 94, then A unstacks to 104, C stacks to 116, runs to 131 and unstacks to 141.](figures/nvic-timeline.svg)

*Figure 3. The three interrupts of the worked timeline on a Cortex-M4, with and without tail-chaining.*

The delay between an interrupt and its handler also depends on what the core was doing. A Cortex-M4 abandons a divide when an interrupt arrives and restarts it afterwards, and multi-register loads and stores can be interrupted part-way. An attacker who times interrupts therefore learns which kind of instruction a victim was executing, the basis of [interrupt-latency side channels](/interrupt-latency-side-channels) and of [single-stepping attacks on microcontrollers](/single-stepping-enclaves-and-mcus).

The standard RISC-V trap does much less in hardware. The hart copies MIE into MPIE, turning interrupts off, saves no registers and enters `mtvec`. Nesting happens only if the handler saves state and turns interrupts back on, and Ibex, for example, nests only in software. The hardware entry is quicker, and the handler pays for it in instructions.

<Quiz id="q5" />

## The Armv8-M MPU {#mpu}

A Cortex-M core has no MMU and no virtual memory: every piece of software shares one 4 GiB physical address space. Apart from the [security attribution of TrustZone-M](/trustzone-m#attribution) (next chapter), the **MPU** is the only check the core makes on each access by address. It is optional; current cores implement up to 16 regions, typically between 0 and 8 per security state (with TrustZone, each state has its own MPU).

On Armv8-M (the protected memory system architecture version 8, PMSAv8) a region is a base and a limit with **32-byte granularity**. Software writes the region number to RNR and then the region's two registers (Figure 4):

- **RBAR** holds the base in bits 31 to 5 (the low 5 bits are taken as 0), the shareability SH in bits 4 and 3, the access permissions AP in bits 2 and 1, and XN (execute never) in bit 0.
- **RLAR** holds the limit in bits 31 to 5 (the low 5 bits are taken as ones, so the limit is the region's last byte), an index AttrIndx in bits 3 to 1 that selects memory attributes such as cacheability from the MAIR registers, and the region enable EN in bit 0. Armv8.1-M adds PXN, privileged execute never, in bit 4.

The two AP bits encode four permissions: 00 read/write for privileged code only, 01 read/write for all, 10 read-only for privileged code only, and 11 read-only for all. Execution is allowed where reading is allowed and XN is 0. MPU_CTRL turns the unit on with ENABLE (bit 0) and holds two more controls: HFNMIENA (bit 1) keeps the MPU active in the HardFault and NMI handlers, and PRIVDEFENA (bit 2) gives privileged code a **background region**.

![Two 32-bit registers drawn as bit fields. RBAR: BASE in bits 31 to 5, SH in bits 4 to 3, AP in bits 2 to 1, XN in bit 0. RLAR: LIMIT in bits 31 to 5, PXN in bit 4 (Armv8.1-M only), AttrIndx in bits 3 to 1, EN in bit 0. Under each register is the worked example: RBAR = 0x2000_0003 (base 0x2000_0000, SH 0, AP 01, XN 1) and RLAR = 0x2000_7FE1 (limit 0x2000_7FE0, AttrIndx 0, EN 1), covering 0x2000_0000 to 0x2000_7FFF.](figures/mpu-regs.svg)

*Figure 4. The Armv8-M region registers, filled in for 32 KiB of SRAM at 0x2000_0000.*

For each load, store or fetch the MPU decides in this order:

1. Accesses to the private peripheral bus, the range 0xE000_0000 to 0xE00F_FFFF that holds the NVIC, the MPU and the other system registers, and vector fetches use the default memory map. The MPU is not consulted for them.
2. If the MPU is disabled, or the core runs the HardFault or NMI handler with HFNMIENA = 0, the default memory map applies.
3. Otherwise the address must fall in **exactly one** enabled region, and that region's AP and XN decide. An address in two enabled regions raises a MemManage fault.
4. An address in no region faults, unless the access is privileged and PRIVDEFENA = 1, in which case the default memory map applies.

A violation raises MemManage on a Mainline core, with the cause recorded in MMFSR and, for data accesses, the address in MMFAR. A Baseline core raises HardFault.

The program encodes 32 KiB of SRAM at 0x2000_0000, read/write for all and never executable, for both MPU generations, and a 20 KiB region for the next section.

```python title="mpu_encode.py"
# MPU regions for SRAM at 0x2000_0000, read/write for all code and never
# executable, encoded for the Armv8-M MPU and for the Armv7-M MPU.
BASE = 0x2000_0000


def v8_region(base, size, ro, np, xn, attr=0):
    ap = (ro << 1) | np                      # AP[2:1] from the RO and NP flags
    rbar = (base & ~0x1F) | (ap << 1) | xn   # SH = 0 in bits 4:3
    rlar = ((base + size - 1) & ~0x1F) | (attr << 1) | 1
    return rbar, rlar


def v7_region(base, size, ap, xn, srd=0):
    assert size & (size - 1) == 0 and base % size == 0   # power of two, aligned
    size_field = size.bit_length() - 2       # size = 2 ** (SIZE + 1)
    rasr = (xn << 28) | (ap << 24) | (srd << 8) | (size_field << 1) | 1
    return rasr, size_field


rbar, rlar = v8_region(BASE, 32 * 1024, ro=0, np=1, xn=1)
print(f"32 KiB, Armv8-M: RBAR {rbar:#_x}, RLAR {rlar:#_x}")
print(f"  last byte {rlar | 0x1F:#_x}, {(rlar | 0x1F) - BASE + 1} bytes")
rasr, size_field = v7_region(BASE, 32 * 1024, ap=3, xn=1)
print(f"32 KiB, Armv7-M: RASR {rasr:#_x}, SIZE {size_field}")
print(f"20 KiB, Armv8-M: RLAR {v8_region(BASE, 20 * 1024, 0, 1, 1)[1]:#_x}")
srd = 0b1110_0000                            # turn off subregions 5, 6 and 7
print(f"20 KiB, Armv7-M: RASR {v7_region(BASE, 32 * 1024, 3, 1, srd)[0]:#_x}")
```

```text id="out-encode"
32 KiB, Armv8-M: RBAR 0x2000_0003, RLAR 0x2000_7fe1
  last byte 0x2000_7fff, 32768 bytes
32 KiB, Armv7-M: RASR 0x1300_001d, SIZE 14
20 KiB, Armv8-M: RLAR 0x2000_4fe1
20 KiB, Armv7-M: RASR 0x1300_e01d
```

On Armv8-M the 32 KiB region is the base with AP = 01 and XN = 1, 0x2000_0003, and a limit of 0x2000_7FE0 with EN set, 0x2000_7FE1. The hardware reads the limit as 0x2000_7FFF, so the region holds 32,768 bytes. For 20 KiB only the limit changes.

Privileged code programs the MPU, and the architecture has no lock bit. Unless the chip drives the lock inputs of Arm's Armv8-M cores (LOCKSMPU, LOCKNSMPU), which make the region registers ignore writes until reset, any bug that runs privileged can rewrite or disable it. RISC-V PMP differs here, as [the side-by-side section](#mpu-vs-pmp) shows.

## The Armv7-M MPU and its subregions {#pmsav7}

Cortex-M3, M4 and M7 cores use the older PMSAv7, and much published code targets it. A Cortex-M4 MPU has 8 regions. Each region is a base and a SIZE field in RASR, the region attribute and size register, and covers $2^{\mathrm{SIZE}+1}$ bytes, from 32 bytes to 4 GiB. The size must be a power of two and the base must be a multiple of the size. RASR holds XN in bit 28, a 3-bit AP field in bits 26 to 24 (with encodings from no access through full access to read-only for all), eight subregion-disable bits SRD in bits 15 to 8, SIZE in bits 5 to 1 and the enable bit in bit 0.

Regions may overlap, and where they do **the highest-numbered region wins**. A region of 256 bytes or more is split into eight equal **subregions**, and each SRD bit turns one off. An address in a disabled subregion is treated as outside the region, so it falls through to a lower-numbered region or to the background. The 32 KiB region above needs SIZE = 14, because $2^{14+1} = 32768$, and its RASR is 0x1300_001D. A 20 KiB region cannot be a single power-of-two region. The usual answer is a 32 KiB region with its top three 4 KiB subregions disabled (SRD = 0xE0), which is the last line of the output.

PMSAv7 code does not carry over to an Armv8-M MPU unchanged, because RASR does not exist there. The more serious difference is overlap. A PMSAv7 layout that relies on a small high-numbered region overriding a large one becomes, copied unchanged to Armv8-M, two regions covering the same bytes, and every access to those bytes faults. PMSAv8 also has no "read/write for privileged code, read-only for unprivileged code" encoding, which PMSAv7 has.

> [!DEEPER] Going deeper
> - **Same name, different value.** CMSIS's `ARM_MPU_AP_RO` is 6, a complete AP value, in the Armv7-M header, and 1, a flag that sets the read-only bit, in the Armv8-M header. Code that compiles against both headers can therefore set the wrong permission without any warning.
> - **Subregions and overlap together.** PMSAv7 layouts often combine the two: a high-numbered region with some subregions disabled lets a lower-numbered region show through in those subregions, which saves a region. Neither trick exists in PMSAv8, where every byte belongs to at most one region.

<Quiz id="q6" />

## MPU and PMP side by side {#mpu-vs-pmp}

RISC-V's [physical memory protection](/riscv-pmp) does the same job as the MPU with different rules, as the table shows.

| | Armv8-M MPU | Armv7-M MPU | RISC-V PMP |
|---|---|---|---|
| Programmed through | memory-mapped registers, privileged code | memory-mapped registers, privileged code | CSRs, M-mode only |
| Region shape | base and limit, 32-byte grain | power of two, aligned to its size | TOR, NA4 or NAPOT, 4-byte grain ([coarser on some harts](/open-riscv-cores-for-security-research#rocket-cva6)) |
| Number | up to 16 per security state | 8 on a Cortex-M4 | 0, 16 or 64 entries |
| Overlap | an address in two regions faults | the highest-numbered region wins | the lowest-numbered entry wins |
| No match | faults, unless privileged and PRIVDEFENA = 1 | the same | M-mode passes; S and U fault |
| Most privileged code | checked wherever a region matches | the same | checked only by entries with L = 1 |
| Locking | no lock bit; optional lock inputs that the chip wires up | none | L locks the entry until reset |

Two rows matter most for security. The MPU restricts privileged code wherever a region matches, but unless the chip locks it, privileged code can reprogram it, so it protects privileged code only from its own mistakes. PMP ignores M-mode unless an entry is locked, and a locked entry binds M-mode and stays fixed until reset. The rule [PMP uses to pick an entry](/riscv-pmp#check), the lowest-numbered match, is the opposite of PMSAv7's highest-numbered match, and PMSAv8 has no priority at all.

**The same policy on three units.** A small device has 256 KiB of flash at address 0, 32 KiB of SRAM at 0x2000_0000 and kernel data from 0x2000_8000. A task, running unprivileged on Arm or in U-mode on RISC-V, may read and execute flash, may read and write SRAM, and must not execute SRAM. Inside its SRAM, the 4 KiB at 0x2000_4000 belong to the kernel. The kernel, privileged on Arm or in M-mode on RISC-V, may access everything it needs.

- **PMP**, lowest number first: entry 0 is a 4 KiB NAPOT entry at 0x2000_4000 with no permissions, entry 1 is the 32 KiB of SRAM with R and W, and entry 2 is the flash with R and X. Kernel data needs no entry, since U-mode accesses that match nothing fault and M-mode accesses pass.
- **Armv7-M MPU**, highest number wins: region 0 is the flash, read-only and executable, region 1 the SRAM with full access and XN, and region 2 the kernel window with privileged-only access. The window must have the higher number, the opposite order from PMP.
- **Armv8-M MPU**, no overlap allowed: region 0 is the flash, region 1 the 16 KiB of SRAM below the window, region 2 the 12 KiB above it. The window and the kernel data are left out, so only privileged code reaches them, through the background region.

The program checks eight accesses against all three, and against the Armv7-M layout copied unchanged onto an Armv8-M MPU. Its key part is the three decision rules.

```python id="mpu-pmp-key"
def pmp(addr, kind, priv):
    for base, size, rights in PMP:               # the lowest-numbered match decides
        if base <= addr < base + size:
            return priv or kind in rights        # M-mode passes entries with L = 0
    return priv                                  # no match: only M-mode passes


def mpu_v7(addr, kind, priv, regions=V7):
    hits = [r for r in regions if r[0] <= addr < r[0] + r[1]]
    if not hits:
        return priv                              # background region
    return kind in hits[-1][2 if priv else 3]    # the highest-numbered match decides


def mpu_v8(addr, kind, priv, regions=V8):
    hits = [r for r in regions if r[0] <= addr < r[0] + r[1]]
    if len(hits) != 1:
        return priv and not hits                 # two matches fault; none: background
    return kind in hits[0][2 if priv else 3]
```

<details><summary>Full program</summary>

```python title="mpu_pmp.py"
# One policy on three protection units: RISC-V PMP, the Armv7-M MPU and the
# Armv8-M MPU. The task runs in U-mode (RISC-V) or unprivileged Thread mode
# (Arm); the kernel runs in M-mode or privileged. Both MPUs have PRIVDEFENA = 1.
KIB = 1024
# PMP entries in priority order: base, size, rights for U-mode (all with L = 0).
PMP = [(0x2000_4000, 4 * KIB, ""),               # 0: kernel window inside SRAM
       (0x2000_0000, 32 * KIB, "rw"),            # 1: task SRAM
       (0x0000_0000, 256 * KIB, "rx")]           # 2: flash
# MPU regions: base, size, rights when privileged, rights when unprivileged.
V7 = [(0x0000_0000, 256 * KIB, "rx", "rx"),      # 0: flash, read-only, XN = 0
      (0x2000_0000, 32 * KIB, "rw", "rw"),       # 1: SRAM, full access, XN = 1
      (0x2000_4000, 4 * KIB, "rw", "")]          # 2: kernel window, privileged only
V8 = [(0x0000_0000, 256 * KIB, "rx", "rx"),      # 0: flash
      (0x2000_0000, 16 * KIB, "rw", "rw"),       # 1: SRAM below the window
      (0x2000_5000, 12 * KIB, "rw", "rw")]       # 2: SRAM above the window


def pmp(addr, kind, priv):
    for base, size, rights in PMP:               # the lowest-numbered match decides
        if base <= addr < base + size:
            return priv or kind in rights        # M-mode passes entries with L = 0
    return priv                                  # no match: only M-mode passes


def mpu_v7(addr, kind, priv, regions=V7):
    hits = [r for r in regions if r[0] <= addr < r[0] + r[1]]
    if not hits:
        return priv                              # background region
    return kind in hits[-1][2 if priv else 3]    # the highest-numbered match decides


def mpu_v8(addr, kind, priv, regions=V8):
    hits = [r for r in regions if r[0] <= addr < r[0] + r[1]]
    if len(hits) != 1:
        return priv and not hits                 # two matches fault; none: background
    return kind in hits[0][2 if priv else 3]


ACCESSES = [("task", "r", 0x2000_1000), ("task", "w", 0x2000_4100),
            ("kernel", "w", 0x2000_4100), ("task", "x", 0x2000_1000),
            ("task", "x", 0x0000_0400), ("kernel", "w", 0x0000_0400),
            ("task", "r", 0x2000_8000), ("kernel", "r", 0x2000_8000)]
NAMES = {"r": "read", "w": "write", "x": "fetch"}


def napot(base, size):                           # pmpaddr for a NAPOT entry
    return (base >> 2) | (size // 8 - 1)


def rbar_rlar(base, size, ro, xn):               # Armv8-M, NP = 1, SH = 0, attr 0
    return base | (((ro << 1) | 1) << 1) | xn, (base + size - 1) & ~0x1F | 1


if __name__ == "__main__":
    print("who    kind  address     PMP   v7    v8    v7 layout on v8")
    for who, kind, addr in ACCESSES:
        priv = who == "kernel"
        res = [pmp(addr, kind, priv), mpu_v7(addr, kind, priv),
               mpu_v8(addr, kind, priv), mpu_v8(addr, kind, priv, V7)]
        cells = " ".join(f"{'ok' if r else 'fault':5}" for r in res)
        print(f"{who:6} {NAMES[kind]:5} {addr:#011_x} {cells}".rstrip())
    for i, (base, size, rights) in enumerate(PMP):
        cfg = (3 << 3) | sum(b for c, b in (("r", 1), ("w", 2), ("x", 4)) if c in rights)
        print(f"pmp{i}: pmpaddr {napot(base, size):#_x}, cfg {cfg:#04x}")
    for i, (base, size, _, unpriv) in enumerate(V8):
        rbar, rlar = rbar_rlar(base, size, ro="w" not in unpriv, xn="x" not in unpriv)
        print(f"region {i}: RBAR {rbar:#_x}, RLAR {rlar:#_x}")
```

</details>

```text id="out-mpu-pmp"
who    kind  address     PMP   v7    v8    v7 layout on v8
task   read  0x2000_1000 ok    ok    ok    ok
task   write 0x2000_4100 fault fault fault fault
kernel write 0x2000_4100 ok    ok    ok    fault
task   fetch 0x2000_1000 fault fault fault fault
task   fetch 0x0000_0400 ok    ok    ok    ok
kernel write 0x0000_0400 ok    fault fault fault
task   read  0x2000_8000 fault fault fault fault
kernel read  0x2000_8000 ok    ok    ok    ok
pmp0: pmpaddr 0x800_11ff, cfg 0x18
pmp1: pmpaddr 0x800_0fff, cfg 0x1b
pmp2: pmpaddr 0x7fff, cfg 0x1d
region 0: RBAR 0x6, RLAR 0x3_ffe1
region 1: RBAR 0x2000_0003, RLAR 0x2000_3fe1
region 2: RBAR 0x2000_5003, RLAR 0x2000_7fe1
```

![Three address maps side by side over the same range, flash from 0 to 0x0003_FFFF at the bottom and SRAM from 0x2000_0000 to 0x2000_7FFF above it, with the kernel window at 0x2000_4000 to 0x2000_4FFF. PMP: entry 2 covers the flash, entry 1 covers all 32 KiB of SRAM, entry 0 sits on top of the window and wins because its number is lowest. Armv7-M MPU: region 0 the flash, region 1 all of SRAM, region 2 on top of the window, winning because its number is highest. Armv8-M MPU: region 0 the flash, region 1 the SRAM below the window, region 2 the SRAM above it, and the window left as a hole reached only through the background region.](figures/mpu-vs-pmp.svg)

*Figure 5. The same policy as three PMP entries, three Armv7-M regions and three Armv8-M regions.*

Six of the eight accesses get the same answer everywhere. The kernel's write to its window shows the porting trap: on PMSAv8 the copied layout puts that address in two regions, and the kernel's own write faults. The kernel's write to flash shows the privilege difference: both MPUs refuse it because the flash region is read-only for all code, while PMP lets M-mode through an entry without L. To give RISC-V the same protection, entry 2 needs L = 1, after which M-mode can no longer change it until reset. The last lines are the register values for the PMP entries ([NAPOT encoding](/riscv-pmp#napot)) and the Armv8-M regions.

<Quiz id="q7" />

## What Cortex-M papers rely on {#papers}

Tan and colleagues' survey combines a list of the hardware's limits with an analysis of 1,797 real firmware images. Its adversary attacks over a network, over nearby wireless, or locally through peripherals, debug ports, side channels and fault injection, to steal secrets, tamper with data or gain code execution and privilege. Three of its hardware limitations come straight from this chapter.

- **No memory virtualization.** Without an MMU all software shares one physical address space of 4 GiB, which also leaves address-space layout randomization little entropy.
- **No IOMMU.** Nothing stops a DMA-capable peripheral from reading or writing any address, apart from vendor controllers on some recent devices ([DMA attacks](/dma-attacks-and-iommus) has the details).
- **Few MPU regions, 32-byte multiples.** Region checks are too coarse to give many components their own fine-grained domains.

The firmware analysis shows how little of this hardware is used. Only 24 of the 1,797 images use an MPU at all, 5 of them the Arm MPU and 19 a simpler vendor unit; in the other 1,773, code, SRAM and RAM are executable and any code can read and write any memory. Only 10 images run any code unprivileged, while 1,466 (81.58%) run everything privileged and use `SVC` merely as a library call. 1,663 images (92.54%) use only the main stack, and none uses the Armv8-M stack-limit registers. The authors recommend that developers build on project templates or an RTOS that use the privilege levels the hardware already has.

The defences the survey collects build on these mechanisms: privilege separation keeps only a small part of the firmware privileged, and compartmentalisation gives each component its own MPU regions, which [the isolation-primitives chapter](/isolation-primitives-mpu-pmp-mmu) studies. Two attacks show what address checks miss. A shared bus leaks timing through arbitration, which no MPU or PMP rule changes ([bus contention channels](/bus-contention-and-dma-timing-channels)), and the boot code that programs the MPU or the [security attribution unit](/trustzone-m#attribution) is itself a target for [fault injection](/faults-against-secure-boot).

Almost all of this carries over to RISC-V microcontrollers. PMP also has few regions, and RISC-V parts also lack an IOMMU unless they add an [IOPMP](/iopmp-protection-for-bus-initiators). The interrupt entry path again leaks timing. Two RISC-V features go further than the Arm architecture: the PMP lock bit, defined per entry in the instruction set itself where Arm cores offer only optional lock inputs for the whole MPU, and [Smepmp](/smepmp-machine-mode-lockdown), whose locked rules also confine machine mode.

## Exercise: a stack guard on three units {#exercise}

The task's stack occupies 0x2000_1000 to 0x2000_1FFF inside the task SRAM of the policy above and grows downwards. Add a 32-byte guard at its bottom, 0x2000_1000 to 0x2000_101F, that the task cannot read or write, so that an overflow faults instead of corrupting the data below. How many PMP entries, Armv7-M regions and Armv8-M regions does the policy use afterwards, and which Armv8-M register gives a guard without using a region at all?

> [!SOLUTION] Show solution
>
> 1. **PMP.** Add a 32-byte NAPOT entry with no permissions ahead of the SRAM entry, so that its number is lower. Its address register holds the base shifted right by 2 with the two low bits set, the NAPOT code for 32 bytes: 0x0800_0403. The policy now uses 4 entries.
> 2. **Armv7-M MPU.** A 32-byte region is legal (SIZE = 4, since $2^{4+1} = 32$), and the base is a multiple of 32. Give it privileged-only access and a number higher than the SRAM region, for example region 3. The policy uses 4 regions.
> 3. **Armv8-M MPU.** The guard may not overlap region 1, so region 1 is split into 0x2000_0000 to 0x2000_0FFF and 0x2000_1020 to 0x2000_3FFF, and the guard becomes a hole that only privileged code reaches through the background region. The policy uses 4 regions: the flash, the two pieces below the window and the piece above it.
> 4. **Without a region.** On an Armv8-M Mainline core, setting PSPLIM to 0x2000_1000 makes any instruction that would move PSP below that address raise a UsageFault. The limit checks only stack-pointer moves; a stray pointer write below the stack still needs the MPU.

## Sources {#sources}

- Xi Tan, Zheyuan Ma, Sandro Pinto, Le Guan, Ning Zhang, Jun Xu, Zhiqiang Lin, Hongxin Hu and Ziming Zhao, "SoK: Where's the 'up'?! A Comprehensive (bottom-up) Study on the Security of Arm Cortex-M Systems", USENIX WOOT Conference on Offensive Technologies, 2024.
- Arm, *Armv8-M Architecture Reference Manual*.
- Arm, *Armv8-M Memory Model and Memory Protection User Guide*.
- Arm, *Cortex-M4 Processor Technical Reference Manual* and *Cortex-M4 Devices Generic User Guide*.
- Arm, CMSIS-Core (Cortex-M) documentation and headers.
- Joseph Yiu, *The Definitive Guide to Arm Cortex-M23 and Cortex-M33 Processors*, Newnes, 2021.
- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, and the Ibex reference guide.
