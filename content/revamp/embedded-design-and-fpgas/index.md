---
title: "Embedded Design Issues and FPGA-Based Systems"
slug: "embedded-design-and-fpgas"
date: "2026-12-13"
updated: "2026-12-13"
description: "The questions a designer of an embedded product weighs, from I/O lines and battery life to code size and reliability, and what to do when no single microcontroller fits: an FPGA with a processor core, built from library modules into a working alarm clock."
tags: [computer-architecture, embedded-systems, fpga, lookup-table, soft-processor, nios-ii, design-tradeoffs, interval-timer, alarm-clock]
series: "Computer Organization and Architecture"
series_order: 53
teaches: [embedded-design-tradeoffs, fpga-devices, soft-vs-hard-processor-cores, cad-flow-to-fpga, nios-ii-alarm-clock, microcontroller-vs-fpga]
mentions: [microcontroller-block-diagram, parallel-ports, counter-timer, polling-vs-interrupt-programs, bcd-and-7-segment, memory-mapped-port-programming-in-c, rom-prom-eprom-eeprom, flash-memory, risc-vs-cisc, thumb, risc-v-compressed-instructions, jtag-boundary-scan, asic, ip-cores, lookup-table, sram-configuration, hardware-description-language, pio-module, edge-capture, interval-timer, seven-segment-display, interrupt-service-routine, mstatus-mie-mepc-mret, pcie-lanes-and-bandwidth, verilog]
prerequisites: [embedded-systems-and-microcontrollers, programming-microcontrollers]
merged_from: []
---

The two previous chapters built a [simple microcontroller](/embedded-systems-and-microcontrollers) and [programmed it](/programming-microcontrollers): parallel ports, a counter/timer, the reaction timer and its interrupt version, sensors, actuators and the main families of chips. This chapter asks the questions a designer faces before any of that code is written. Which chip, given the I/O lines, memory, power and software the product needs? And what if no single microcontroller has all the functions? The usual answer to the second question is a field-programmable gate array (FPGA) with a processor core inside it, and the chapter ends with a complete alarm clock built that way.

**Prerequisites:** [Embedded systems and a simple microcontroller](/embedded-systems-and-microcontrollers) for ports and timers, and [Programming microcontrollers](/programming-microcontrollers) for memory-mapped I/O in C, BCD and seven-segment displays, and the reaction timer. Saving the return address in an interrupt handler was shown in [Bus arbitration and interrupts](/arbitration-and-interrupts#software-priority). Currents are in milliamperes (mA), battery capacities in milliampere-hours (mAh), and bit 0 is the least significant bit.

## Ten design issues {#design-issues}

Choosing the chip for an embedded product means balancing many requirements. Hamacher and his co-authors list ten issues that a designer should consider:

1. cost,
2. I/O capability,
3. size,
4. power consumption,
5. on-chip memory,
6. performance,
7. software,
8. instruction set,
9. development tools,
10. testability and reliability.

The issues pull against each other; the subsections below take them in order.

### Cost and I/O capability {#cost-and-io}

The cheapest solution is usually the one where a single chip does all the work, because every extra chip adds its own price, board area and assembly cost. One chip is enough only if it has enough I/O lines and enough on-chip memory for the application.

Take the reaction timer from the [previous chapter](/programming-microcontrollers#reaction-timer). It has three seven-segment digits, two keys and one LED, and the chip has two 8-bit ports, so

$$
2 \times 8 = 16 \text{ lines}.
$$

- **With BCD-to-seven-segment decoder chips**, each digit needs 4 lines for its BCD code, and the keys and the LED need 3 more: $3 \times 4 + 3 = 15$ lines. That fits in 16.
- **Without decoders**, each digit needs 7 lines, one per segment: $3 \times 7 + 3 = 24$ lines, more than 16.

So with two ports the design needs decoder chips. A chip with four 8-bit ports could give each display its own port and drive the segments directly, and the decoder chips would disappear. The choice is between a slightly more expensive microcontroller and extra chips on the board.

> [!DEEPER] Going deeper: multiplexing the displays
>
> A third design, common in clocks and meters, connects [the same 7 segment lines](/embedded-systems-and-microcontrollers#oven-io) to all three digits and adds one select line per digit. The program lights one digit at a time, cycling through them faster than the eye can follow. This needs $7 + 3 = 10$ lines for the displays and $10 + 3 = 13$ lines in total, so it fits in two ports without decoders. The cost moves into software: a timer must interrupt often enough to refresh every digit, and each digit is lit only a third of the time, so it looks dimmer unless the current per segment is raised.

### Size and power {#size-and-power}

**Size** here means the word size of the processor. If an 8-bit microcontroller can do the job, a 32-bit one is the wrong choice: it costs more, its package is bigger, and it usually draws more power.

**Power** matters because many products run on batteries. A battery's capacity in mAh is the current it can deliver multiplied by the hours it lasts: a 2000 mAh battery can supply 1 mA for 2000 hours. The battery life is therefore

$$
\text{life (h)} = \frac{\text{capacity (mAh)}}{\text{average current (mA)}}.
$$

Suppose chip A draws 4 mA and chip B draws 25 mA, both from a 2000 mAh battery.

- Chip A: $2000 / 4 = 500$ hours, about 20.8 days.
- Chip B: $2000 / 25 = 80$ hours, about 3.3 days.

Chip A runs the product $500 / 80 = 6.25$ times as long. These are idealized figures: a real battery delivers less of its rated capacity at high currents and low temperatures, and the voltage regulator and the other parts on the board draw current too.

The word that matters in the formula is *average*. Most embedded chips spend most of their time asleep, drawing a tiny current, and wake up only to do some work.

**Problem 1.** Both chips sleep at 0.05 mA between tasks. Chip A is slow, so it is active (at 4 mA) 10% of the time. Chip B is five times faster and finishes the same work while active (at 25 mA) only 2% of the time. Which chip gives the longer battery life on 2000 mAh?

> [!SOLUTION] Show solution
>
> 1. Average each chip's current over time, weighting the active and the sleeping current by their shares:
>
>    $$
>    \begin{aligned}
>    I_A &= 0.10 \times 4 + 0.90 \times 0.05\\
>    &= 0.4 + 0.045 = 0.445 \text{ mA},\\
>    I_B &= 0.02 \times 25 + 0.98 \times 0.05\\
>    &= 0.5 + 0.049 = 0.549 \text{ mA}.
>    \end{aligned}
>    $$
>
> 2. Divide the capacity by each average:
>
>    $$
>    \begin{aligned}
>    2000 / 0.445 &\approx 4494 \text{ h} \approx 187.3 \text{ days},\\
>    2000 / 0.549 &\approx 3643 \text{ h} \approx 151.8 \text{ days}.
>    \end{aligned}
>    $$
>
> 3. Chip A still wins, but both chips now last months instead of days. The quantity to compare is the charge per task, current times active time: $4 \times 0.10 = 0.4$ against $25 \times 0.02 = 0.5$. A faster chip saves energy only if it is faster by more than its current is higher; here B is 5 times faster but draws 6.25 times the current.

<Quiz id="q1" />

### On-chip memory {#on-chip-memory}

Memory on the chip lets a simple application live in a single package. Data needs only a small RAM, but programs need a larger read-only memory, which keeps its contents without power. It can be any of the kinds described with [semiconductor memories](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#rom): ROM, PROM, EPROM, EEPROM or [Flash](/memory-systems-and-cache-basics#flash).

- **ROM** is the cheapest per chip in high volume, but its contents are fixed when the chip is manufactured, so a bug in the program means new chips.
- **EEPROM and Flash** are the most flexible, because they can be erased and programmed many times, including after the product has shipped.

When an application needs more storage than the chip has, external memory chips are added, and some microcontrollers have no on-chip program memory at all and always use external memory.

### Performance, software and the instruction set {#software-and-isa}

**Performance** matters little in a toy and a great deal in a camera or a phone. A faster processor raises both the cost and the power consumption, so the designer buys only as much performance as the product needs.

**Software** is easier to write and maintain in a high-level language such as C, but the compiled code is larger. The book estimates that well-written assembly code is 10 to 20 percent more compact than compiled C. Program size matters because the program must fit in the on-chip program memory, and the data must fit in the on-chip RAM together with its buffers and the stack. A C program should be checked for both.

The **instruction set** affects code size too. CISC instruction sets, with variable-length instructions, usually give more compact code than RISC sets, whose instructions all take 4 bytes ([RISC, CISC and the load-store discipline](/demystifying-instruction-set-architecture#risc-vs-cisc)). ARM's answer was Thumb, a set of 16-bit instructions mentioned with the [microcontroller families](/programming-microcontrollers#families). RISC-V gives the same answer with its C extension: the most common instructions, with small immediates and the eight most-used registers, also have a 2-byte form.

> [!REALRUN] On a real machine
>
> The LLVM assembler, given four RISC-V instructions that add 1 to a word in memory, produces 4-byte encodings for the base set (RV32I) and 2-byte encodings when the C extension is enabled (RV32IC), as its disassembler shows:
>
> ```text
>        0: 00052583     	lw	a1, 0x0(a0)
>        4: 00158593     	addi	a1, a1, 0x1
>        8: 00b52023     	sw	a1, 0x0(a0)
>        c: 00008067     	jalr	zero, 0x0(ra)
>        0: 410c         	c.lw	a1, 0x0(a0)
>        2: 0585         	c.addi	a1, 0x1
>        4: c10c         	c.sw	a1, 0x0(a0)
>        6: 8082         	c.jr	ra
> ```
>
> The same code shrinks from 16 bytes to 8. Real programs shrink less, because not every instruction has a compressed form.

Arkitek assembles the same four words.

<ArkitekReplay input="verify/arkitek/add-one.json" label="Replay this in Arkitek" />

**Problem 2.** A program written in C compiles to 9500 bytes, and the chip has 8192 bytes of program memory. Would rewriting it in assembly make it fit?

> [!SOLUTION] Show solution
>
> 1. If assembly is 10 percent smaller, the program takes
>
>    $$
>    9500 \times 0.9 = 8550 \text{ bytes} > 8192,
>    $$
>
>    which still does not fit.
>
> 2. If assembly is 20 percent smaller, it takes
>
>    $$
>    9500 \times 0.8 = 7600 \text{ bytes} \le 8192,
>    $$
>
>    which fits.
>
> 3. The reduction needed is
>
>    $$
>    1 - \frac{8192}{9500} \approx 0.138 = 13.8\%.
>    $$
>
>    So the answer depends on the programmer: only very good assembly, or a denser instruction set, saves that much. Before rewriting anything, it is worth asking the compiler to optimize for size and checking which library functions the program pulls in, since a single `printf` can take a large part of 8 KB.

![Three bars on a common baseline: the C program at 9500 bytes, assembly 10% smaller at 8550 bytes and assembly 20% smaller at 7600 bytes. A dashed line marks the 8192-byte limit; the first two bars cross it and are labelled too big, the third stays below and is labelled fits.](figures/code-size.svg)

*Figure 1. A 13.8% reduction is needed; 10% is not enough and 20% is.*

<Quiz id="q2" />

### Tools, testability and reliability {#tools-test-reliability}

**Development tools** come with the processor: the compilers, assemblers, simulators and debuggers available for a chip family are part of what the designer buys when choosing it.

**Testability** becomes a problem on dense boards, where test probes cannot reach the pins of the chips. Some chips therefore include the test access port of the IEEE 1149.1 standard, usually called JTAG. Every pin gets a cell in a long shift register (the boundary-scan chain), and four signals, TDI, TDO, TCK and TMS, shift patterns in and results out, so a tester can drive and observe the pins without touching them. The same port is now the usual way to program Flash and to debug the processor.

**Reliability** matters because an embedded product is expected to work for at least five years, often in heat, cold or vibration, while a personal computer is considered old much sooner.

The point that ties the list together: the designer chooses between polling and interrupts, between instruction sets, and between power and performance, and the hardware and the software are chosen together, because a decision on one side changes what the other side has to do.

## Three ways to get the functions {#three-options}

Some applications need functions that no single microcontroller offers, such as a special interface, a fast filter or more timers than any chip has. There are three ways to build such a system.

| Approach | Strengths | Weaknesses |
|:--|:--|:--|
| Microcontroller plus extra chips | cheap parts, fixed and well-tested units | extra chips for missing functions, board area |
| Custom chip (ASIC) | fastest, lowest power, lowest cost per unit in volume | very high one-time cost, months to design and make |
| FPGA | any digital circuit, no fabrication, reprogrammable | slower and more power-hungry than an ASIC |

A custom chip, an application-specific integrated circuit (ASIC), is rarely designed from scratch. It is assembled from **IP modules** (intellectual property): companies sell designs instead of chips, such as processor cores and I/O interfaces, and the chip designer combines them. The FPGA gives most of that freedom without fabrication, which is why it is the subject of the rest of the chapter.

## Inside an FPGA {#fpga-devices}

An FPGA is an array of **logic elements** connected by **programmable wiring**, with I/O blocks at the pins. A logic element can implement any logic function of 4 to 6 variables, and it also contains a flip-flop, so it can store one bit of state.

The function is held in a **lookup table** (LUT), a tiny memory addressed by the inputs. A function of 4 variables has $2^4 = 16$ input combinations, and the LUT stores one output bit for each, so 16 bits describe any such function. Changing those bits changes the function. A multiplexer after the LUT chooses whether the element's output is the LUT value directly or the value stored in the flip-flop on the last clock edge.

The circuit is created by setting the bits of every LUT and every switch in the wiring, a process called **configuring** the FPGA. Besides logic elements, FPGAs contain blocks of memory and hardware multipliers, which are widely used in digital signal processing (DSP).

In most FPGAs the configuration bits are SRAM cells, so the configuration is lost when power is removed. A **configuration device** next to the FPGA, a Flash memory, holds the configuration and loads it into the FPGA at every power-on.

![Top: a configuration device with Flash loads the SRAM bits of the FPGA at every power-on. The FPGA holds a grid of logic elements, a column of RAM blocks and a column of multipliers, joined by programmable wiring. Bottom: one logic element, in which four inputs a to d address a 4-input LUT of 16 SRAM bits whose output goes to a flip-flop and to a multiplexer that selects the direct or the stored value.](figures/fpga-fabric.svg)

*Figure 2. The FPGA fabric and one logic element.*

The program below treats a 16-bit number as a LUT. The inputs form a 4-bit index, and the output is the bit of the mask at that index. Two masks turn the same "hardware" into the two outputs of a full adder: 0x96 is the truth table of $a \oplus b \oplus c_{in}$ and 0xE8 that of the majority function, each repeated because input $d$ is unused.

```c title="lut.c"
#include <stdio.h>

/* A 4-input LUT: 16 configuration bits, one per input combination. */
static int lut4(unsigned mask, int d, int c, int b, int a)
{
    unsigned index = (unsigned)((d << 3) | (c << 2) | (b << 1) | a);
    return (int)((mask >> index) & 1u);
}

int main(void)
{
    unsigned sum = 0x9696, carry = 0xE8E8;  /* input d is not used */
    printf("a b cin | sum cout\n");
    for (int i = 0; i < 8; i++) {
        int a = i & 1, b = (i >> 1) & 1, cin = (i >> 2) & 1;
        printf("%d %d  %d  |  %d    %d\n", a, b, cin,
               lut4(sum, 0, cin, b, a), lut4(carry, 0, cin, b, a));
    }
    printf("functions of 4 inputs: %lu\n", 1UL << 16);
    return 0;
}
```

```text output-of="lut.c"
a b cin | sum cout
0 0  0  |  0    0
1 0  0  |  1    0
0 1  0  |  1    0
1 1  0  |  0    1
0 0  1  |  1    0
1 0  1  |  0    1
0 1  1  |  0    1
1 1  1  |  1    1
functions of 4 inputs: 65536
```

The output is the [full adder](/computer-arithmetic-from-fast-adders-to-floating-point#full-adder) truth table. Since each of the 16 bits can be 0 or 1 independently, a 4-input LUT can hold any of $2^{16} = 65536$ functions; a 6-input LUT stores $2^6 = 64$ bits.

> [!DEEPER] Going deeper: what a LUT costs and where FPGAs differ
>
> - **Wider functions** are split across several logic elements, which adds the delay of the wiring between them. A 32-bit adder built only from LUTs would ripple its carry through general wiring, so FPGAs add a dedicated carry chain between neighbouring elements; this is the [ripple-carry adder](/computer-arithmetic-from-fast-adders-to-floating-point#ripple-carry) in silicon, made fast by short fixed wires.
> - **The switches cost speed.** A signal in an FPGA passes through many programmable switches, each with resistance and capacitance, so the same circuit runs at a lower clock rate and uses more power than in an ASIC.
> - **Not every FPGA uses SRAM.** Flash-based FPGAs keep their configuration without power and need no configuration device, and antifuse FPGAs are programmed once by permanently closing connections. SRAM-based parts dominate because SRAM is built in the same process as the logic.
> - **An interview favourite:** a LUT is a memory used as logic. The same idea runs the other way: any ROM of $2^n$ words is a lookup table for functions of $n$ variables.

<Quiz id="q3" />

## Soft and hard processor cores {#soft-vs-hard}

A system on an FPGA usually needs a processor, and there are two ways to provide one.

A **soft core** is a processor written in a hardware description language (HDL) such as [Verilog](/verilog-fundamentals#two-uses) or VHDL, and it is built from logic elements like every other circuit on the chip. Because it is a design rather than silicon, it has parameters chosen at design time: no caches, an instruction cache only, or both caches; multiply and divide in hardware or in software. Hardware multiply and divide use more logic elements but make those operations far faster than a software routine. A designer can place several soft cores on one chip, or add [custom instructions](/design-a-new-instruction) to one.

A **hard core** is a processor built into the FPGA as fixed hardware when the chip is manufactured. It gives higher performance than a soft core, because it is laid out like an ordinary processor without programmable switches in its paths, but FPGAs that include one cost more. Families that pair FPGA logic with ARM Cortex-A9 hard cores, such as Xilinx Zynq-7000 and Altera Cyclone V SoC, are typical examples.

<Quiz id="q4" />

## From design to configured chip: the CAD flow {#cad-flow}

Nobody configures millions of switches by hand. Computer-aided design (CAD) tools provide a library of parameterized modules, such as processors, memory, parallel I/O and timers, and the flow in Figure 3 turns a choice of modules into a configured chip.

1. The designer specifies a subsystem: a processor and the modules it needs, with their parameters.
2. A CAD tool generates [a module in a hardware description language](/verilog-fundamentals#modules) for that subsystem.
3. The module is placed in the overall design, together with any circuits the designer wrote.
4. Another tool synthesizes the whole design into logic elements and wiring and places and routes it on the chip.
5. The result is a configuration file, which is used to configure the FPGA.

External parts such as switches and displays are wired to particular pins of the FPGA, so the designer must also tell the tools which signal goes to which pin.

![Seven boxes joined by arrows: a library of parameterized modules; the designer specifies the subsystem; the CAD tool generates an HDL module; the designer's own circuits are added; synthesis, placement and routing with pin assignments; a configuration file; the FPGA configured at power-on from the configuration device. A note says the program is compiled separately and loaded into on-chip memory.](figures/cad-flow.svg)

*Figure 3. The CAD flow from library modules to a configured FPGA.*

The book's example uses Altera's tools: the Quartus II software, and inside it SOPC Builder (system on a programmable chip builder), which assembles systems around a processor. The processor is Altera's soft core, the Nios II, which comes in three versions:

| Version | Caches | Pipeline | Prediction |
|:--|:--|:--|:--|
| economy | none | no | none |
| standard | instruction only | yes | static |
| fast | both | yes | dynamic |

The economy version is the slowest and the smallest; the book notes that the processor is small enough for up to ten cores to fit in a small FPGA. Each column of the table is a choice studied earlier in this series: [pipelining](/towards-pipelining), [branch prediction](/branch-prediction) and [caches](/cache-mapping). The tools have since been renamed (Quartus Prime, and Platform Designer for the system builder), and Altera's newer soft processor, Nios V, implements the RISC-V instruction set taught in this series.

## Two library modules: the PIO and the interval timer {#pio-and-timer}

The alarm clock uses two kinds of library module besides the processor and memory. Both are memory-mapped: each has a few registers at consecutive word addresses, and the program reaches them with loads and stores, exactly as with the ports of the [simple microcontroller](/embedded-systems-and-microcontrollers#simple-microcontroller).

### The parallel I/O module {#pio}

The PIO module is a [parallel port](/embedded-systems-and-microcontrollers#parallel-interface) that can be configured as an input, an output or a bidirectional port, between 1 and 32 bits wide. It has four registers, at offsets from its base address that grow by 4, so every register is word aligned:

| Offset | Register | Meaning |
|:--|:--|:--|
| 0 | Data | the input lines, or the value driven on the output lines |
| 4 | Direction | per line, 1 = output and 0 = input (bidirectional ports) |
| 8 | Interrupt mask | per line, 1 = this line may raise an interrupt |
| 12 | Edge capture | per line, set to 1 when an edge arrives |

Whether an input reacts to rising edges, falling edges or both is fixed when the module is configured at design time. The program clears Edge capture by writing to it.

**How Edge capture keeps a short press.** In the alarm clock, the PIO2 module reads two pushbuttons, Minute on bit 0 and Hour on bit 1. The buttons give 0 while pressed, so with no button pressed both lines are 1, the Data register reads 11 in binary, and Edge capture reads 00.

- When Hour is pressed, its line falls from 1 to 0. PIO2 is configured to be sensitive to falling edges, so bit 1 of Edge capture becomes 1.
- When Hour is released, the Data register reads 11 again, but bit 1 of Edge capture stays 1.
- The program, polling now and then, reads Edge capture and finds 10. ANDing with 2 keeps bit 1, the result is not 0, so it adds 60 minutes. It then writes 0 to Edge capture, ready for the next press.

![Two waveforms. The Hour line falls at the press and rises at the release. Edge capture bit 1 rises at the press and stays 1 until the program writes 0 after the second poll. Both polls read the Data bits as 11; only the second poll sees Edge capture 10 and adds 60 minutes.](figures/edge-capture.svg)

*Figure 4. A press that falls between two polls is missed by the Data register and kept by Edge capture.*

A program that polled the Data register would see 11 at both polls and miss the press completely. Edge capture turns a short event into a flag that waits for the program, as the status flags of the [interface circuits](/interface-circuits-and-exceptions) do.

In C, the book declares `pushbuttons` as a pointer to `int` holding the base address 0x5050. Pointer arithmetic counts in elements, so `*(pushbuttons + 3)` is the word 3 ints, or 12 bytes, further on: the Edge capture register at 0x505C.

> [!DEEPER] Going deeper: how a write clears Edge capture
>
> The real PIO core has two ways of clearing, chosen at design time. In one, any write to Edge capture clears every bit, which is how the book's program works when it writes 0. In the other, a write clears only the bits written as 1, so that one handler can acknowledge one line without losing an edge that has just arrived on another. With that option, writing 0 clears nothing and the same press is counted again on every poll. Code that acknowledges an event must match the hardware's clearing rule, and an interview question on "write 1 to clear" registers tests exactly this.

<Quiz id="q5" />

### The interval timer {#interval-timer}

The interval timer contains a 32-bit [counter](/embedded-systems-and-microcontrollers#counter-timer) that decreases by 1 on every clock cycle. Its registers, again 4 bytes apart, are:

- **Status**, offset 0. Bit 1, RUN, is 1 while the counter runs. Bit 0, TO (timeout), becomes 1 when the counter reaches 0 and stays 1 until the program writes 0 to the status register.
- **Control**, offset 4. Bit 3, STOP, stops the counter. Bit 2, START, starts it. Bit 1, CONT, makes the counter reload its initial value and keep running after each timeout. Bit 0, ITO, makes a timeout raise an interrupt.
- **Initial count**, offsets 8 and 12, the low and high 16 bits of the period, loaded in two writes.
- **Snapshot**, offsets 16 and 20, which capture the running count so the program can read it. Both halves come from the same instant, which two separate reads of a running counter could not guarantee.

**Programming the timer at 100 MHz.** To start the timer in continuous mode without interrupts, the program writes STOP = 0, START = 1, CONT = 1 and ITO = 0, which is 0110 in binary from bit 3 to bit 0, or 0x6. To get an interrupt at every timeout as well, ITO = 1 and the value is 0x7.

For a period of 1 ms, the count is

$$
100\,000\,000 \times 0.001 = 100\,000 \text{ cycles},
$$

which is 0x186A0, or 0x0001 86A0 as 32 bits. The low 16 bits, 0x86A0, go to offset 8 and the high 16 bits, 0x0001, to offset 12.

For a period of 60 s the count would be 6,000,000,000 cycles, but the largest 32-bit value is 4,294,967,295. The 60-second period does not fit: the longest period a 32-bit counter gives at 100 MHz is about 42.95 s. A minute timer at this clock rate therefore needs a 64-bit counter, which the timer module offers as a design-time option, or a program that counts shorter timeouts, for example 60 timeouts of 1 s.

```c title="timer.c"
#include <stdio.h>

#define CLOCK_HZ 100000000ULL               /* 100 MHz */
#define START 4u
#define CONT  2u
#define ITO   1u

static void period(const char *name, unsigned long long us)
{
    unsigned long long count = CLOCK_HZ / 1000000 * us;
    printf("%-5s %10llu cycles", name, count);
    if (count > 0xFFFFFFFFULL)
        printf("  does not fit in 32 bits\n");
    else
        printf(" = 0x%llX: high 0x%04llX, low 0x%04llX\n",
               count, count >> 16, count & 0xFFFF);
}

int main(void)
{
    printf("control START+CONT     = 0x%X\n", START | CONT);
    printf("control START+CONT+ITO = 0x%X\n", START | CONT | ITO);
    period("1 ms", 1000);
    period("2 ms", 2000);
    period("60 s", 60000000);
    printf("longest 32-bit period: %.2f s\n", 4294967295.0 / CLOCK_HZ);
    return 0;
}
```

```text output-of="timer.c"
control START+CONT     = 0x6
control START+CONT+ITO = 0x7
1 ms      100000 cycles = 0x186A0: high 0x0001, low 0x86A0
2 ms      200000 cycles = 0x30D40: high 0x0003, low 0x0D40
60 s  6000000000 cycles  does not fit in 32 bits
longest 32-bit period: 42.95 s
```

> [!DEEPER] Going deeper: off by one, and the frequency of a tone
>
> - Many timers count from the loaded value down to 0 inclusive, so the period is the loaded value plus one cycle, and the data sheet says to load $N - 1$ for $N$ cycles. At 100 MHz one cycle is 10 ns, harmless for a clock but not for a baud-rate generator.
> - A program that toggles a speaker line at every timeout of $T$ makes a [square wave](/embedded-systems-and-microcontrollers#counter-timer) whose period is $2T$, because one high and one low half make a cycle. A 1 ms timeout gives 500 Hz, and a 2 ms timeout gives 250 Hz.

<Quiz id="q6" />

## Design study: an alarm clock {#alarm-clock}

The book's example builds an alarm clock from these modules on a single FPGA.

### What the clock does {#alarm-spec}

- Four seven-segment displays show the time from 00:00 to 23:59, with two LEDs between them as the colon.
- Three slider switches select setting the actual time, setting the alarm time, and turning the alarm on or off. At power-on both times are 00:00.
- Two pushbuttons, Hour and Minute, add 1 to the hours or the minutes of the time being set, once per press, while a set switch is on.
- An LED lights while the alarm is on, so the user can see that it is set.
- When the time reaches the alarm time, a speaker buzzes.

### The hardware inside the FPGA {#alarm-hardware}

Figure 5 shows the system, everything in the shaded region being inside the FPGA. The processor is a Nios II, and its on-chip memory is large enough for the whole program. A minute timer signals every minute, and a tone timer sets the pitch of the speaker's square wave. All of them, and five PIO modules, connect through an interconnection network.

![A shaded FPGA region contains a Nios II processor, on-chip memory, a 60 s minute timer and a 1 ms tone timer on the left of an interconnection network, and PIO1 to PIO5 on its right. PIO1, a 3-bit input, reads 3 sliders by level; PIO2, a 2-bit input, reads 2 buttons by falling edge; PIO3, a 32-bit output, drives 4 displays with a byte each; PIO4, a 3-bit output, drives 3 LEDs for the colon and the alarm; PIO5, a 1-bit output, drives the speaker. Memory occupies 0 to 0x3FFF and devices start at 0x5000; the clock is 100 MHz.](figures/alarm-system.svg)

*Figure 5. The alarm clock system on one FPGA.*

- **PIO1** is a 3-bit input reading the slider switches. It is level-sensitive, since a switch holds its position.
- **PIO2** is a 2-bit input reading the pushbuttons. It is sensitive to falling edges, because a press pulls the line to 0.
- **PIO3** is a 32-bit output in which each byte drives one display.
- **PIO4** drives the LEDs, and **PIO5** drives the speaker.

The memory occupies addresses 0 to 0x3FFF, which is 16 KB, and the devices start at 0x5000.

### Implementing it on the chip {#alarm-implementation}

SOPC Builder produces the whole system of Figure 5 as one HDL module. The Quartus II compiler synthesizes it into a circuit and decides where on the FPGA each part goes. Because the slider switches, buttons, displays, LEDs and speaker connect to particular pins, the designer supplies the pin assignments, and the compiler then produces the configuration file used to configure the FPGA.

A board needs a few parts besides the FPGA: a power supply, a 100 MHz clock, the configuration device and resistors for the LEDs and displays. The timers' periods are set as module parameters: 60 s for the minute timer, which needs the 64-bit counter option, and 1 ms for the tone timer. At power-on, the configuration device builds the circuit and also loads the program into the on-chip memory.

### The polling program {#alarm-program}

The program keeps both times in minutes after midnight, from 0 to 1439, which makes adding a minute or an hour a single addition. It starts both timers in continuous mode and then runs a loop that polls everything; the application is not demanding, so polling is enough. The function below is one pass of that loop, condensed from the book's C program and written against the module registers.

```c id="poll-once"
static void poll_once(void)          /* one pass of the endless loop */
{
    if (mtimer[0] & 1) {             /* TO: a minute has passed */
        mtimer[0] = 0;               /* clear TO; RUN is not affected */
        now = ADJUST(now, 1);
    }
    if (*sliders & 1) {              /* alarm switch on */
        *leds = 7;
        if (now == alarm) ringing = 1;
        if (ttimer[0] & 1) {         /* tone timeout */
            ttimer[0] = 0;
            *speaker ^= 1 & ringing;
        }
    } else { *leds = 6; ringing = 0; *speaker = 0; }
    if (*sliders & 4)      { show(now);   buttons(&now); }
    else if (*sliders & 2) { show(alarm); buttons(&alarm); }
    else                     show(now);
}
```

- `mtimer` and `ttimer` point to the two timers, so `mtimer[0]` is a status register. The book's program tests whether the whole register equals 3, that is RUN = 1 and TO = 1; testing the TO bit with `& 1` is the more robust habit, since it ignores the other bits. Writing 0 clears TO, and writing has no effect on RUN.
- `ADJUST(t, x)` is the book's macro: if $t + x$ is 1440 or more, it subtracts 1440, so the time wraps to the next day.
- Bit 0 of the sliders is the alarm on/off switch, bit 1 the set-alarm switch and bit 2 the set-time switch, each tested with AND.
- The LEDs get 7 (binary 111) or 6 (110). Bits 1 and 2 are the colon, which stays lit, and only bit 0, the alarm LED, changes.
- `^` is exclusive OR. XOR with 1 inverts bit 0 of the speaker port at every tone timeout, making the square wave, and ANDing with `ringing` makes it XOR with 0, which changes nothing, while the alarm is not ringing.
- `buttons(&now)` passes the address of `now`, so the same function can change either the actual time or the alarm time.

### Time in minutes and the display word {#alarm-display}

The function `show` (the book's DISP routine) turns a time in minutes into four digits and the digits into segment patterns. For 1314 minutes:

$$
\begin{aligned}
1314 \div 600 &= 2 \text{ remainder } 114,\\
114 \div 60 &= 1,\\
1314 \bmod 60 &= 54,\\
54 \div 10 &= 5,\quad 1314 \bmod 10 = 4.
\end{aligned}
$$

There are 600 minutes in 10 hours, so the first quotient is the tens digit of the hour. The display shows 21:54.

Each digit then indexes the book's table of seven-segment patterns:

| digit | pattern | digit | pattern |
|:--|:--|:--|:--|
| 0 | 40 | 5 | 12 |
| 1 | 79 | 6 | 02 |
| 2 | 24 | 7 | 78 |
| 3 | 30 | 8 | 00 |
| 4 | 19 | 9 | 18 |

The patterns are in hex, with bit 0 driving segment a through bit 6 driving segment g, and a segment lights when its bit is **0**. The table itself shows this: digit 0 has the pattern 0x40, in which only g is 1, and 0 is the one digit with every segment except g lit. For digit 1, $\text{0x79} = 111\,1001$ in binary, so only b and c are 0, the two right-hand segments that form a 1.

Shifting the four patterns left by 24, 16, 8 and 0 bits puts them in bytes 3, 2, 1 and 0, and ORing combines them into one word for PIO3. For 21:54 the bytes are 0x24, 0x79, 0x12 and 0x19. Each byte drives one display, and bit 7 of each byte is unused.

```c id="show-buttons"
static void show(int t)              /* four digits into one word */
{
    int h1 = t / 600, h0 = t % 600 / 60, m1 = t % 60 / 10, m0 = t % 10;
    *display = seg7[h1] << 24 | seg7[h0] << 16 | seg7[m1] << 8 | seg7[m0];
}

static void buttons(int *t)          /* t is &now or &alarm */
{
    int edges = *(pushbuttons + 3);  /* Edge capture, offset 12 */
    if (edges & 1) *t = ADJUST(*t, 1);
    if (edges & 2) *t = ADJUST(*t, 60);
    *(pushbuttons + 3) = 0;          /* clear it for the next press */
}
```

The full program below runs these functions against simulated registers: arrays stand in for the modules, and a few lines play the hardware, setting TO on a timeout and setting an Edge capture bit when a line falls. It sets the time to 21:54 and the alarm to 21:55 with button presses, turns the alarm on, and lets a minute pass.

<details><summary>Full program</summary>

```c title="alarm.c"
#include <stdio.h>

/* The alarm clock's program, run against simulated device registers.
   On the board each pointer holds a fixed address in the device region;
   here each points into an array, and the hw_ functions play the hardware. */
static volatile int pio1[4], pio2[4], pio3[4], pio4[4], pio5[4];
static volatile int mtimer[6], ttimer[6];      /* status at offset 0 */

static volatile int *const sliders = pio1;     /* 3-bit input, level */
static volatile int *const pushbuttons = pio2; /* 2-bit input, falling edge */
static volatile int *const display = pio3;     /* 32-bit output */
static volatile int *const leds = pio4;
static volatile int *const speaker = pio5;

#define ADJUST(t, x) ((t) + (x) >= 1440 ? (t) + (x) - 1440 : (t) + (x))
static int now = 0, alarm = 0, ringing = 0;    /* times in minutes */

static const int seg7[10] = {0x40, 0x79, 0x24, 0x30, 0x19,
                             0x12, 0x02, 0x78, 0x00, 0x18};

static void show(int t)              /* four digits into one word */
{
    int h1 = t / 600, h0 = t % 600 / 60, m1 = t % 60 / 10, m0 = t % 10;
    *display = seg7[h1] << 24 | seg7[h0] << 16 | seg7[m1] << 8 | seg7[m0];
}

static void buttons(int *t)          /* t is &now or &alarm */
{
    int edges = *(pushbuttons + 3);  /* Edge capture, offset 12 */
    if (edges & 1) *t = ADJUST(*t, 1);
    if (edges & 2) *t = ADJUST(*t, 60);
    *(pushbuttons + 3) = 0;          /* clear it for the next press */
}

static void poll_once(void)          /* one pass of the endless loop */
{
    if (mtimer[0] & 1) {             /* TO: a minute has passed */
        mtimer[0] = 0;               /* clear TO; RUN is not affected */
        now = ADJUST(now, 1);
    }
    if (*sliders & 1) {              /* alarm switch on */
        *leds = 7;
        if (now == alarm) ringing = 1;
        if (ttimer[0] & 1) {         /* tone timeout */
            ttimer[0] = 0;
            *speaker ^= 1 & ringing;
        }
    } else { *leds = 6; ringing = 0; *speaker = 0; }
    if (*sliders & 4)      { show(now);   buttons(&now); }
    else if (*sliders & 2) { show(alarm); buttons(&alarm); }
    else                     show(now);
}

/* ---- the hardware side ---- */
static void hw_lines(int v)          /* pushbuttons are 0 while pressed */
{
    pio2[3] |= pio2[0] & ~v;         /* a 1 that becomes 0 is captured */
    pio2[0] = v;
}
static void press(int bit)           /* press and release before a poll */
{
    hw_lines(3 & ~(1 << bit));
    hw_lines(3);
    poll_once();
}
static void print_display(const char *what)
{
    unsigned w = (unsigned)*display;
    printf("%-22s now %4d  alarm %4d  display %02X %02X %02X %02X\n", what,
           now, alarm, w >> 24, (w >> 16) & 0xFF, (w >> 8) & 0xFF, w & 0xFF);
}

int main(void)
{
    pio2[0] = 3;                     /* both lines idle at 1 */
    mtimer[0] = ttimer[0] = 2;       /* RUN = 1, TO = 0 */
    *sliders = 4;                    /* set time: 21 hours, 54 minutes */
    for (int i = 0; i < 21; i++) press(1);
    for (int i = 0; i < 54; i++) press(0);
    poll_once();                     /* show() ran before the last press */
    print_display("set time to 21:54");
    *sliders = 2;                    /* set alarm to 21:55 */
    for (int i = 0; i < 21; i++) press(1);
    for (int i = 0; i < 55; i++) press(0);
    poll_once();
    print_display("set alarm to 21:55");
    *sliders = 1;                    /* alarm on */
    poll_once();
    printf("alarm on: leds %d, ringing %d\n", *leds, ringing);
    mtimer[0] = 3; poll_once();      /* one minute passes */
    printf("minute later: now %d, ringing %d, speaker:", now, ringing);
    for (int i = 0; i < 6; i++) { ttimer[0] = 3; poll_once(); printf(" %d", *speaker); }
    printf("\n");
    *sliders = 0; poll_once();
    printf("alarm off: leds %d, ringing %d, speaker %d\n", *leds, ringing, *speaker);
    now = 1439; mtimer[0] = 3; poll_once();
    print_display("23:59 plus a minute");
    now = 1410; *sliders = 4; press(1); poll_once();
    print_display("23:30 plus Hour");
    show(495);
    print_display("show(495)");
    return 0;
}
```

```text output-of="alarm.c"
set time to 21:54      now 1314  alarm    0  display 24 79 12 19
set alarm to 21:55     now 1314  alarm 1315  display 24 79 12 12
alarm on: leds 7, ringing 0
minute later: now 1315, ringing 1, speaker: 1 0 1 0 1 0
alarm off: leds 6, ringing 0, speaker 0
23:59 plus a minute    now    0  alarm 1315  display 40 40 40 40
23:30 plus Hour        now   30  alarm 1315  display 40 40 30 40
show(495)              now   30  alarm 1315  display 40 00 79 12
```

</details>

In the output, the speaker bit alternates at each tone timeout once the time reaches the alarm, and the display bytes match the hand calculation.

**Problem 3.** (a) At 23:59 the minute timer times out. What does the display show? (b) At 23:30 the user, setting the time, presses Hour. What is the new time, and what would the display show without the check in `ADJUST`?

> [!SOLUTION] Show solution
>
> 1. (a) 23:59 is $23 \times 60 + 59 = 1439$ minutes. Adding 1 gives 1440, which is not below 1440, so `ADJUST` subtracts 1440 and the time becomes 0. The display shows 00:00, all four bytes 0x40.
> 2. (b) 23:30 is $23 \times 60 + 30 = 1410$ minutes. The Hour button adds 60:
>
>    $$
>    \begin{aligned}
>    1410 + 60 &= 1470 \ge 1440,\\
>    1470 - 1440 &= 30.
>    \end{aligned}
>    $$
>
>    The new time is 30 minutes, shown as 00:30, the bytes 0x40, 0x40, 0x30 and 0x40.
>
> 3. Without the check, `show(1470)` computes $1470 \div 600 = 2$ and $1470 \bmod 600 = 270$, $270 \div 60 = 4$, so the display reads 24:30, a time that does not exist.

<Quiz id="q7" />

### The interrupt version {#alarm-interrupts}

The book also gives an assembly-language version that uses an interrupt for the minute timer and still polls the tone timer. The main loop checks the slider switches and calls the display and button subroutines. When a minute has passed, the timer's interrupt runs a handler at address 0x20, the Nios II exception address in this system. The handler saves the register it uses and the return address register `ra`, clears TO, calls UPDATE_TIME to add a minute, and returns with `eret` (exception return) after subtracting 4 from `ea`.

Saving `ra` is essential. The interrupt can arrive while the main loop is inside DISP, whose return address is in `ra`. The handler's own call to UPDATE_TIME overwrites `ra`, so without saving and restoring it, DISP would later return to the handler instead of to the main loop. This is the same rule as for the [link register LR of the simple microcontroller](/embedded-systems-and-microcontrollers#interrupt-control).

The same handler in RISC-V, with `mtvec` pointing to it:

```asm id="minute-isr"
minute_isr:                      # mtvec points here
        addi  sp, sp, -16
        sw    ra, 12(sp)         # the call below overwrites ra
        sw    t0, 8(sp)
        sw    t1, 4(sp)
        sw    t2, 0(sp)
        li    t0, MINUTE_TIMER
        sw    zero, 0(t0)        # status = 0 clears TO
        call  update_time
        lw    t2, 0(sp)
        lw    t1, 4(sp)
        lw    t0, 8(sp)
        lw    ra, 12(sp)
        addi  sp, sp, 16
        mret                     # PC = mepc, MIE = MPIE
```

`MINUTE_TIMER` stands for the timer's base address. The routine `update_time` is written to use only `t0`, `t1` and `t2`, which is why the handler saves exactly those three and `ra`. The interrupted program's PC is kept by the hardware in a separate register, so `ra` is untouched by the interrupt itself:

| | Nios II | RISC-V | MIPS32 |
|:--|:--|:--|:--|
| resume address | `ea` − 4 (r29) | `mepc` | EPC |
| return from interrupt | `eret` | `mret` | `eret` |
| return address of calls | `ra` (r31) | `ra` (x1) | `$ra` ($31) |

<details><summary>Full program</summary>

```asm title="minute_isr.s"
        .equ  MINUTE_TIMER, 0x5000   # base address of the minute timer (example)
        .data
now:    .word 0
        .text
minute_isr:                      # mtvec points here
        addi  sp, sp, -16
        sw    ra, 12(sp)         # the call below overwrites ra
        sw    t0, 8(sp)
        sw    t1, 4(sp)
        sw    t2, 0(sp)
        li    t0, MINUTE_TIMER
        sw    zero, 0(t0)        # status = 0 clears TO
        call  update_time
        lw    t2, 0(sp)
        lw    t1, 4(sp)
        lw    t0, 8(sp)
        lw    ra, 12(sp)
        addi  sp, sp, 16
        mret                     # PC = mepc, MIE = MPIE

update_time:                     # now = ADJUST(now, 1), uses t0 to t2
        la    t0, now
        lw    t1, 0(t0)
        addi  t1, t1, 1
        li    t2, 1440
        blt   t1, t2, 1f
        li    t1, 0
1:      sw    t1, 0(t0)
        ret
```

</details>

> [!DEEPER] Going deeper: a handler that calls C, and the first free register
>
> - If `update_time` were an ordinary C function, the calling convention would let it change every caller-saved register: `ra`, `t0` to `t6` and `a0` to `a7`. The interrupted code expects all of them intact, so a handler that calls C must save all sixteen, while a handler that calls only hand-written routines can save just what they use.
> - Nios II sets `ea` to the instruction after the interrupted one, which has not executed, so a hardware-interrupt handler runs `subi ea, ea, 4` before `eret`; RISC-V `mepc` and MIPS EPC already point at the interrupted instruction.
> - The handler needs a register to compute even its first store address. MIPS reserves `$k0` and `$k1` for exception handlers, so they never hold user values; Nios II reserves `et` (r24); RISC-V provides the `mscratch` register, which a handler can swap with a general register in one instruction.
> - Book details of the Nios II interrupt mechanism are in its Appendix B.

<Quiz id="q8" />

## Microcontroller or FPGA {#mcu-vs-fpga}

The book's concluding advice is that the designer looks for the simplest and cheapest solution that does the job.

- If one microcontroller has every resource the application needs, it is the best choice: it is cheap, it draws little power and its tools are mature.
- If a microcontroller would need extra chips, an FPGA becomes attractive, because any digital circuit can be built in it, and the processor, memory and peripherals can share one chip with the designer's own logic.
- Library modules make FPGA design much easier. Complex interfaces such as [PCI Express](/interconnection-standards#pcie) are available as modules, so the designer configures them instead of designing them.

There is also a difference in kind. A microcontroller runs one instruction after another, so its reaction to an event depends on what the program is doing at that moment. Logic in an FPGA works in parallel: a circuit that watches a line reacts within a clock cycle or two, however busy the processor is. A design that needs exact timing at high rates, such as a motor controller or a video interface, therefore puts that part in logic and leaves the decisions to the processor.

The modules of this chapter, from the PIO to the Nios II itself, are written in a hardware description language. The appendix [Describing hardware in Verilog](/verilog-fundamentals) shows how such modules are written, with [a UART transmitter](/verilog-fundamentals#uart) as its largest example.

A last exercise ties the chapter together. The alarm clock's tone timer could be replaced by a small circuit in the FPGA that toggles the speaker line by itself whenever `ringing` is 1. Which lines of `poll_once` would disappear, which register would the program write instead, and what would the circuit need to count to produce 500 Hz from the 100 MHz clock?

> [!SOLUTION] Show solution
>
> 1. The lines that test `ttimer[0]`, clear it and XOR the speaker disappear, and the tone timer module is no longer needed.
> 2. The program writes `ringing` to a 1-bit output register of the new circuit, for example a PIO output, whenever it changes.
> 3. A 500 Hz square wave has a period of 2 ms, so the line toggles every 1 ms, which is
>
>    $$
>    \frac{100\,000\,000}{2 \times 500} = 100\,000 \text{ cycles}.
>    $$
>
>    The counter needs 17 bits, since $2^{16} = 65536 < 100\,000 \le 2^{17} = 131072$.

## Sources {#sources}

- C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th edition, McGraw-Hill, 2012: Section 10.7 (design issues), Section 10.8 (concluding remarks) and Chapter 11 (system design with FPGAs, the PIO and interval-timer modules, and the alarm clock).
- Altera (now Intel), *Embedded Peripherals IP User Guide*, for the PIO core's edge-capture clearing options and the interval timer core.
- IEEE Std 1149.1, *Standard Test Access Port and Boundary-Scan Architecture*.
- *The RISC-V Instruction Set Manual*, Volume I (the C extension) and Volume II (machine-mode traps, `mepc`, `mtvec`, `mscratch` and `mret`).
