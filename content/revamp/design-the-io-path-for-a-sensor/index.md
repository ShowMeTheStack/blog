---
title: "Design Study: The I/O Path for a Sensor"
slug: "design-the-io-path-for-a-sensor"
date: "2026-12-13"
updated: "2026-12-13"
description: "A vibration sensor delivers 100000 samples per second, and the processor may spend only 1% of its time on them. This chapter shows why polling and one interrupt per sample fail, then designs the path from sensor to memory one decision at a time: a FIFO, DMA, the link, the interrupt priority and the block size, each checked by simulation."
tags: ["computer-architecture", "input-output", "dma", "interrupts", "polling", "latency-budget", "design-study"]
series: "coa"
series_order: 46
teaches: ["polling-vs-interrupt-vs-dma-choice", "interface-design", "latency-budget"]
mentions: ["polling", "interrupts", "interrupt-latency", "dma-cycle-stealing-burst", "device-interface-registers", "serial-interface-double-buffering", "asynchronous-start-stop-format", "receiver-sampling-16x", "synchronous-transmission", "isochronous-traffic", "pcie-lanes-and-bandwidth", "priority-levels-in-ps", "nested-interrupts-and-stack", "interrupt-enable-levels", "daisy-chain", "centralized-vs-distributed-arbitration", "polling-vs-vectored-identification", "vectored-interrupts", "stale-data-and-dma"]
prerequisites: ["memory-and-io-around-the-processor", "arbitration-and-interrupts", "interface-circuits-and-exceptions", "serial-interfaces-and-usb", "interconnection-standards"]
merged_from: []
---

The chapters of this block taught the parts of input and output one at a time: polling, interrupts and DMA, priorities, serial links and PCI Express. A designer meets them all at once. A sensor produces data at a fixed rate, the data must reach memory in time, and the processor has other work to do.

This chapter designs that path for one sensor. It first shows with numbers why the two obvious designs fail, then makes five decisions in order and checks each one with a simulation of the whole path.

**Prerequisites:** [Memory and I/O around the processor](/memory-and-io-around-the-processor), [bus arbitration and interrupts](/arbitration-and-interrupts), [I/O interface circuits](/interface-circuits-and-exceptions), [serial interfaces and USB](/serial-interfaces-and-usb) and [interconnection standards](/interconnection-standards).

## The brief: a sensor, a budget and a deadline {#brief}

A vibration sensor is mounted on a motor. It is an analog-to-digital converter (ADC) with 2 channels of 16 bits each, so one sample is $B = 4$ bytes. It delivers $N = 100000$ samples per second on a steady clock.

- **Latency limit.** Every sample must reach the filtering program in memory within $L = 1$ ms of being produced, and no sample may be lost.
- **Processor.** The processor runs at 200 MHz, so one cycle is 5 ns. It runs the filtering program and an operating system (OS).
- **I/O budget.** The path from the sensor to memory may use at most 1% of the processor. The rest belongs to the filtering program.

Every design below is simulated on the same arrival of samples, so the designs can be compared directly.

### The machine's costs {#costs}

- **Interrupt entry and exit.** Accepting an interrupt takes 110 cycles: the current instruction finishes, PC, PS and the registers are saved, and the ISR's address is read from the vector. Leaving takes 50 cycles to restore and execute Return-from-interrupt. Together they cost $E = 160$ cycles. The 110 cycles of entry are this machine's [interrupt latency](/memory-and-io-around-the-processor#vectored), and neither part can be interrupted.
- **Device access.** Reading one interface register, such as DATAIN, over the I/O bus takes 25 cycles. This model assumes the status flag is read over a faster path, so one poll (load the status, AND it with a mask, branch; in RISC-V `lw`, `andi`, `beqz`) takes only 12 cycles.
- **The OS timer.** Every 1 ms the timer requests an interrupt at priority level 2. Its routine runs for 50 µs, which is 10000 cycles, plus $E$.
- **Another program.** A program on the machine sometimes clears IE for 15 µs, about once every 503 µs.
- **The interface.** The sensor's interface uses the [double buffering](/serial-interfaces-and-usb#double-buffering) of a serial interface: a shift register assembles the next sample while DATAIN holds the last one. A sample that finds DATAIN still full is lost. This is called an **overrun**.

### What the numbers mean {#what-numbers-mean}

Three quantities follow at once. Rates here are in powers of 10.

$$
\begin{aligned}
\text{period} &= \tfrac{1}{100000}\ \text{s} = 10\ \mu\text{s}\\
&= 2000\ \text{cycles},\\
\text{data rate} &= 100000 \times 4\\
&= 400000\ \text{bytes/s} = 3.2\ \text{Mb/s}.
\end{aligned}
$$

The budget is 1% of $200 \times 10^6$ cycles, that is $2 \times 10^6$ cycles per second, and per sample

$$
\frac{2 \times 10^6}{100000} = 20\ \text{cycles}.
$$

Twenty cycles is less than one read of an interface register, which takes 25. So whatever the design, the processor cannot touch every sample itself.

Two other numbers matter. The timer routine with its entry and exit takes $10000 + 160 = 10160$ cycles, which is 50.8 µs, and the stretch with IE = 0 lasts 15 µs. Both are longer than one sample period, and samples keep arriving meanwhile.

<Quiz id="q1" />

## Two naive designs {#naive}

**Design A** is a polling loop like the one in [the polling section](/memory-and-io-around-the-processor#polling): the processor tests the status flag, reads DATAIN when a sample is there, stores it, and loops. Nothing runs on the processor besides the loop and the timer.

**Design B** takes one interrupt per sample at level 1. The processor accepts only requests above its [current level](/arbitration-and-interrupts#priority-levels), and the timer is at level 2. The ISR reads DATAIN and stores the word, which costs $160 + 25 + 15 = 200$ cycles. Here the filtering program runs, including the stretches with IE = 0.

The question for both: what share of the processor does the I/O take, and are samples lost?

### Design A: polling {#polling-design}

While the loop runs, a poll happens every 12 cycles, so each sample is read within $12 + 25 = 37$ cycles of its arrival. The top half of Figure 1 follows one timer tick. The timer requests an interrupt at 501.5 µs, and its routine runs until 552.3 µs, 50.8 µs in all, while the loop is stopped.

The sample that arrives at 510 µs waits in DATAIN. The samples at 520, 530, 540 and 550 µs find DATAIN full, so all four are lost. DATAIN holds a single sample, so every tick loses 4 samples, and with 1000 ticks per second that is 4000 samples per second. Where exactly the tick falls between two samples decides whether 4 or 5 are lost; simulating 20 positions across one sample period gives both.

![Two timelines. Top, polling around a timer tick, from 500 to 560 microseconds: samples arrive every 10 microseconds; the polling loop runs until 501.5, the timer routine runs from 501.5 to 552.3, and the loop resumes; the sample of 510 waits in DATAIN until the loop reads it, and the samples of 520, 530, 540 and 550 are lost. Bottom, one interrupt per sample at level 3, from 1250 to 1280 microseconds: the program keeps IE at 0 from 1257.3 to 1272.3; the sample of 1260 waits in DATAIN, the sample of 1270 is lost, and the ISR runs at 1272.3 and reads the sample of 1260.](figures/naive-losses.svg)

*Figure 1. Where the naive designs lose samples. DATAIN holds one sample, so any delay longer than a sample period loses data.*

The share is just as bad. The loop takes every cycle the timer leaves. The timer takes 10160 cycles every 1 ms, that is $1.016 \times 10^7$ cycles per second, or 5.08% of $2 \times 10^8$. The loop therefore takes $100 - 5.08 = 94.92\%$, against a budget of 1%.

> [!REALRUN] On a real machine
>
> A polling loop on a general-purpose OS is interrupted as well. This loop runs for 1 s on one core of an Intel Core i9-13900K, reads the clock on every pass, and measures the gaps in which it did not run. A sensor with a 10 µs period and a one-sample DATAIN would lose a sample whenever a gap covers two arrivals:
>
> ```c id="gaps-loop"
>     for (;;) {
>         long long t = now_ns(), gap = t - last;
>         if (t - start >= 1000000000LL)
>             break;
>         polls++;
>         if (gap > 1000) over1++;
>         if (gap > 10000) over10++;
>         if (gap > longest) longest = gap;
>         long long arrived = (t - start) / period;
>         if (arrived - seen > 1)              /* one-word DATAIN */
>             lost += arrived - seen - 1;
>         seen = arrived;
>         last = t;
>     }
> ```
>
> ```text output-of="gaps"
> 92993631 polls in 1 s
> gaps over 1 us: 263, over 10 us: 7
> longest gap: 76.5 us
> samples lost: 8 of 99999
> ```
>
> The loop passed about 93 million times, and a few hundred times something else ran, most likely the kernel's timer interrupt and other housekeeping. Seven of those gaps were longer than a sample period, the longest 76.5 µs, and 8 samples would have been lost. Two more runs lost 9 and 17. A machine that is nearly idle still takes the processor away from a polling loop for longer than this sensor can wait.

<details><summary>Full program</summary>

```c title="gaps.c"
/* gaps.c: a polling loop on a real machine, timed against a 10 us sensor */
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <time.h>

static long long now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

int main(void)
{
    const long long period = 10000;          /* a sample every 10 us */
    long long start = now_ns(), last = start, polls = 0;
    long long over1 = 0, over10 = 0, longest = 0, lost = 0;
    long long seen = 0;                      /* samples arrived so far */
    for (;;) {
        long long t = now_ns(), gap = t - last;
        if (t - start >= 1000000000LL)
            break;
        polls++;
        if (gap > 1000) over1++;
        if (gap > 10000) over10++;
        if (gap > longest) longest = gap;
        long long arrived = (t - start) / period;
        if (arrived - seen > 1)              /* one-word DATAIN */
            lost += arrived - seen - 1;
        seen = arrived;
        last = t;
    }
    printf("%lld polls in 1 s\n", polls);
    printf("gaps over 1 us: %lld, over 10 us: %lld\n", over1, over10);
    printf("longest gap: %.1f us\n", longest / 1000.0);
    printf("samples lost: %lld of %lld\n", lost, seen);
    return 0;
}
```

</details>

### Design B: one interrupt per sample {#per-sample}

At 200 cycles per sample, the ISRs take

$$
\begin{aligned}
200 \times 100000 &= 2 \times 10^7\ \text{cycles/s},\\
\frac{2 \times 10^7}{2 \times 10^8} &= 10\%,
\end{aligned}
$$

ten times the budget, before a single sample has been filtered.

Losses remain too. At level 1 the sensor's request waits through the whole timer routine, and DATAIN holds one sample, so every tick loses 4 samples, as in design A. The stretches with IE = 0 lose more. One simulated second gives a share of 9.50% and 4993 samples lost.

What if the sensor goes above the timer, at level 3? The share becomes 9.91%, and still 943 samples per second are lost. The bottom half of Figure 1 shows why. At 1257.3 µs the program clears IE and keeps it at 0 until 1272.3 µs. The sample of 1260 µs enters DATAIN, but its request is not accepted while IE is 0. The sample of 1270 µs finds DATAIN full and is lost. At 1272.3 µs IE returns to 1 and the ISR reads the sample of 1260; the one of 1270 cannot be recovered. A 15 µs stretch can span two arrivals, and DATAIN holds one. Simulated without the stretches, this design loses nothing.

The shares are a little under 10% because a lost sample never gets an ISR. One interrupt per sample fails twice: its cost is far over the budget, and it loses samples.

| Design | Share of processor | Lost per second |
|:--|--:|--:|
| A: polling | 94.92% | 4000 |
| B: per sample, level 1 | 9.50% | 4993 |
| B: per sample, level 3 | 9.91% | 943 |

> [!ARKITEK] Practice in Arkitek
> - [Interrupts between instructions](arkitek:lesson/bus11-interrupt) follows a simple one-bus machine as it takes a console's request, saves its state and jumps to the handler; the same console is then run with interrupts on a real program.
> - [When a request is taken](arkitek:exercise/bus11-x-int-when) asks at which point of an instruction a pending request is accepted, which is the rule behind the stretches with IE = 0.
> - [Coming back](arkitek:exercise/bus11-x-rfi) asks what Return-from-interrupt restores, the work of the 50 cycles of exit.

<Quiz id="q2" />

## The plan: five decisions {#plan}

The design is built from five decisions, taken in this order:

1. An interrupt per block of samples, with a **FIFO** in the interface.
2. **DMA** (direct memory access), with one completion interrupt per block.
3. The **link** to the sensor: a UART, an SPI-style link, USB or PCI Express.
4. The sensor's **priority** relative to the timer, and with it the depth of the FIFO.
5. The **block size** and the number of **buffers**, against the 1 ms limit.

Each decision is judged by four measures: processor cycles per second, samples lost in the simulation, the largest **occupancy** (the number of words waiting at one time) and the worst latency.

## Decision 1: a FIFO in the interface {#fifo}

A FIFO (first in, first out) is a queue with $D$ slots. Words enter at the tail and leave at the head, so the oldest word leaves first. DATAIN with double buffering is a FIFO with $D = 1$: when its one slot is full, the next word has nowhere to go and is lost. A larger FIFO keeps words while the processor is busy elsewhere.

With a FIFO the interface can request an interrupt only when $T$ words have collected. The ISR reads words until the FIFO is empty, then returns. Now the 160 cycles of $E$ are paid once for $T$ samples. One interrupt costs $E + 15 + 25T$ cycles for $T$ samples, so one sample costs

$$
\frac{160 + 15 + 25T}{T} = 25 + \frac{175}{T}\ \text{cycles}.
$$

For $T = 16$ this is $25 + 10.94 = 35.94$ cycles per sample, 1.80% of the processor.

| $T$ | Cycles per interrupt | Cycles per sample | Share |
|--:|--:|--:|--:|
| 1 | 200 | 200 | 10.00% |
| 4 | 275 | 68.75 | 3.44% |
| 16 | 575 | 35.94 | 1.80% |
| 64 | 1775 | 27.73 | 1.39% |
| very large | | 25 | 1.25% |

$T = 1$ is design B again. The term $175/T$ shrinks as $T$ grows, but every word still costs a 25-cycle read, and 25 is more than the 20 cycles the budget allows. So no value of $T$ meets the budget.

The simulation adds one more fact. With $T = 16$ at level 1, up to 21 words collect in the simulated second: 16, plus 5 that arrive during the timer routine. In the worst case a stretch with IE = 0 just before the tick adds one more, $16 + 6 = 22$. A FIFO of $D = 32$ words covers both. The design then loses nothing, but it takes 1.77% of the processor. That is slightly below the formula's 1.80%, because the interrupt after a timer routine reads more than 16 words at once.

<Quiz id="q3" />

## Decision 2: DMA with one interrupt per block {#dma}

The reads must leave the processor. A [DMA controller](/memory-and-io-around-the-processor#dma) moves each word from the interface to memory by itself, and the processor pays only once per block. The controller has three registers: the starting address, the word count, and a status and control register. Four bits of the last one matter here (Figure 2).

- **Bit 0, R/W**, is set by the program. 1 means read from memory, so data goes to the device; 0 means write into memory, so data comes from the device. The sensor uses 0.
- **Bit 1, Done**, is set by the controller when the whole block has moved.
- **Bit 30, IE**, is the controller's own interrupt enable, like KIE of the [keyboard interface](/interface-circuits-and-exceptions#kin-and-kie). It is separate from the IE bit in the processor's PS. When it is 1, the controller requests an interrupt together with Done.
- **Bit 31, IRQ**, is set by the controller when it makes that request. Done = 1 and IRQ = 1 together mean that the block is complete and an ISR is needed.

![Top: the path from the SPI-style link through the shift register and a 4-word receive FIFO to the DMA controller, which writes to memory over the bus and raises a completion request to the processor. Middle: the DMA controller's three registers. The starting address holds 0x2000 at the start and 0x2100 after 64 words; the word count goes from 64 to 0; the status and control register shows bit 31 IRQ, bit 30 IE, bit 1 Done and bit 0 R/W, with IE = 1 and R/W = 0 at the start and Done = 1, IRQ = 1 at the end. Bottom: buffer A at 0x2000 and buffer B at 0x2400 in memory, 256 bytes each.](figures/dma-controller.svg)

*Figure 2. The interface and its DMA controller, before and after one block of 64 words.*

**One block.** The ISR writes the address of buffer A, 0x2000, into the address register and 64 into the count, then writes the control register with R/W = 0 and IE = 1. For every word, the controller writes it to memory, adds 4 to the address and subtracts 1 from the count; no processor instruction runs. When the count reaches 0, after 64 words, the address register holds 0x2100, and the controller sets Done and IRQ. That is the completion request.

The ISR then points the controller at buffer B at 0x2400, sets the count to 64 again, and hands buffer A to the filtering program. In this interface, writing the control register to start the next block clears Done and IRQ. The ISR's body takes 90 cycles, so one block costs $E + 90 = 250$ cycles whatever its size $K$, and the processor reads no sample itself. In RISC-V:

```asm title="dma_isr.s"
dma_isr:                        # entered with mstatus.MIE = 0
        addi  sp, sp, -12
        sw    t0, 0(sp)
        sw    t1, 4(sp)
        sw    t2, 8(sp)
        li    t0, 0x4020        # the DMA controller's registers
        li    t1, 0x3000        # cur at 0x3000, ready at 0x3004
        lw    t2, 0(t1)         # t2 = the buffer just filled
        sw    t2, 4(t1)         # ready = t2: the program may filter it
        xori  t2, t2, 0x400     # the other buffer: 0x2000 <-> 0x2400
        sw    t2, 0(t1)         # cur = the other buffer
        sw    t2, 0(t0)         # starting address
        li    t2, 64
        sw    t2, 4(t0)         # word count
        li    t2, 0x40000000    # IE = 1 (bit 30), R/W = 0
        sw    t2, 8(t0)         # go; clears Done and IRQ
        lw    t2, 8(sp)
        lw    t1, 4(sp)
        lw    t0, 0(sp)
        addi  sp, sp, 12
        mret
```

The controller's registers sit at 0x4020, 0x4024 and 0x4028, reached as offsets from `t0`. The two buffers differ only in bit 10, so an exclusive OR with 0x400 switches between them. The constant 0x40000000 has only bit 30 set. A MIPS version is the same apart from register names, with `eret` in place of `mret`.

**The cost of a block of $K$ words.** There are $N/K$ blocks per second, each costing 250 cycles, out of $2 \times 10^8$:

| $K$ | Blocks per second | Cycles per second | Share | Within 1%? |
|--:|--:|--:|--:|:--|
| 8 | 12500 | 3125000 | 1.56% | no |
| 16 | 6250 | 1562500 | 0.78% | yes |
| 32 | 3125 | 781250 | 0.39% | yes |
| 64 | 1562.5 | 390625 | 0.20% | yes |
| 128 | 781.25 | 195312.5 | 0.10% | yes |

The budget holds when $250/K \le 20$, that is $K \ge 12.5$, so a block needs at least 13 words. With DMA the cost is per block, so larger blocks keep lowering it, and the 25 cycles per word of Decision 1 are gone.

The controller does use the memory bus once per word, by [cycle stealing](/memory-and-io-around-the-processor#dma). That is 100000 bus cycles per second, 0.1% of a bus that runs at 100 MHz.

<Quiz id="q4" />

## Decision 3: the link to the sensor {#link}

The link must carry 3.2 Mb/s, one sample every 10 µs, and must not use up the 1 ms limit on its own. Four candidates:

| Link | Capacity | Load from the sensor | Verdict |
|:--|:--|:--|:--|
| UART at 115200 baud | 115200 baud | needs 4000000 baud | far too slow |
| SPI-style, 8 MHz clock | 8 Mb/s | 40% busy | fits |
| USB full speed | 12 Mb/s, 1 ms frames | 26.7% busy | frame delay |
| PCIe x1 | 200 MB/s each way | 0.2% | far too big |

**UART.** The [start-stop format](/serial-interfaces-and-usb#start-stop) sends 10 bits per byte, so a 4-byte sample needs 40 bits, and $100000 \times 40 = 4 \times 10^6$ baud. That is about 35 times 115200. A receiver that [samples at 16 times the baud rate](/serial-interfaces-and-usb#sampling) would need a 64 MHz clock. At 115200 baud only $115200 / 40 = 2880$ samples per second get through.

**SPI-style.** SPI, the serial peripheral interface, is a synchronous serial link with its own clock wire, the [synchronous transmission](/serial-interfaces-and-usb#synchronous) of the serial chapter. The name and its usual rates come from industry practice rather than from the textbook. The 32 bits of a sample are clocked in without start or stop bits, so at 8 MHz a sample takes $32 / (8 \times 10^6)$ s = 4 µs of every 10 µs. These 4 µs count toward the latency, which starts when the ADC produces a sample.

**USB full speed.** In a 1 ms frame of 12000 bits, the sensor needs $100 \times 32 = 3200$ bits. Bandwidth is no problem. But [isochronous](/serial-interfaces-and-usb#isochronous) data, the fixed-rate kind, moves once per frame. A sample can wait up to 1 ms before it even starts across the link, and that alone uses the whole latency limit.

**PCIe x1.** The textbook gives [one lane](/interconnection-standards#pcie-bandwidth) 200 MB/s in each direction, and $400000 / (200 \times 10^6)$ is 0.2% of that. It would work, but a PCIe endpoint on a small sensor board is far more than the job needs.

The choice is an **SPI-style link at 8 MHz**, inside an on-chip interface that has a 4-word receive FIFO and a DMA request line.

> [!DEEPER] Going deeper: faster links
>
> Many sources quote 250 MB/s for a first-generation PCIe lane, counting only the 8b/10b code rather than the textbook's 200 MB/s; the conclusion is the same.
>
> USB 2.0 high speed (480 Mb/s) divides each 1 ms frame into 8 microframes of 125 µs, and an isochronous endpoint can be served in every microframe. The framing delay then drops to at most 125 µs, which would fit the limit. The cost is a USB device controller on the sensor board and a host controller and driver on the processor side, all to carry 3.2 Mb/s. A link is therefore judged by how often it may move data as well as by its megabits per second.

<Quiz id="q5" />

## Decision 4: priority and FIFO depth {#priority}

After the 64th word the controller stops until the ISR points it at buffer B. New words wait in the 4-word FIFO meanwhile. The question is how long they can wait.

**Level 1, below the timer.** In the top half of Figure 3, the 64th word goes at time 0 and Done is set. The timer routine started just before, at −0.5 µs, and runs for 50.8 µs; the level-1 request waits until it ends. Words enter the FIFO at 10, 20, 30 and 40 µs, and the FIFO is full. The word of 50 µs is lost. When the timer is done, the sensor's ISR runs and restarts the controller at 51.3 µs.

The worst wait is $50.8 + 1 = 51.8$ µs, in which 5 words arrive; the 1 µs is the ISR's entry (0.55 µs) and body (0.45 µs). If a stretch with IE = 0 comes just before the timer, the wait becomes $15 + 50.8 + 1 = 66.8$ µs, and 6 words arrive. In both cases a 4-word FIFO overflows.

**Level 3, above the timer.** Now the completion request can [interrupt the timer routine](/arbitration-and-interrupts#nesting-stack), but not the pieces that are never interruptible: a stretch with IE = 0 and the entry and exit of any routine. These pieces add up. Suppose Done is set just as the timer routine starts its 50-cycle exit, and the program clears IE with its first instruction after the return. The request waits for the exit, the stretch, and its own ISR's entry and body:

$$
0.25 + 15 + 0.55 + 0.45 = 16.25\ \mu\text{s}.
$$

A lower-priority routine's exit can thus run straight into a stretch. Done is set when a word arrives, and the next words come 10 and 20 µs later, so at most 1 word arrives during the wait.

![Two timelines starting when Done is set at time 0. Top, sensor at level 1: the timer routine runs from minus 0.5 to 50.3 microseconds, the sensor's ISR runs from 50.3 to 51.3; words arrive at 10, 20, 30 and 40 and fill the 4-word FIFO, whose occupancy is shown as 1, 2, 3, 4; the word at 50 is lost. Bottom, sensor at level 3, worst case: Done is set as the timer routine starts its exit, which ends at 0.25; the program then keeps IE at 0 from 0.25 to 15.25, and the ISR runs from 15.25 to 16.25 and restarts the controller; the word of 10 waits in the FIFO, occupancy 1, and nothing is lost.](figures/priority.svg)

*Figure 3. The wait between Done and the restart of the controller, with the sensor below and above the timer.*

The simulation tries 50 timer phases, 20 µs apart, against 46 stretch phases, 11 µs apart: 2300 runs of 16 ms each, the time after which the 640 µs blocks and the 1 ms ticks line up again. The worst waits in the table come from the arguments above; the runs check the occupancy and the losses.

| Sensor level | Worst wait | Most words waiting | With a 4-word FIFO |
|:--|--:|--:|:--|
| 1 (below the timer) | 66.8 µs | 6 | 54 lost in 42 runs |
| 3 (above the timer) | 16.25 µs | 1 | none lost |

**What it costs the timer.** One sensor ISR takes 250 cycles, 1.25 µs, at most once per 640 µs, so a timer routine ends at most 1.25 µs later. The longest in the simulation took 52.05 µs, and no tick was lost.

The choice is **level 3, above the timer**. The 4-word FIFO then has 3 words to spare.

<Quiz id="q6" />

## Decision 5: block size and buffers {#block-size}

Large blocks save cycles but delay data. The sample that waits longest is the first word of a block. It spends 4 µs crossing the link, waits for the $K - 1$ words after it, then for the ISR, which at level 3 takes at most 16.25 µs. So the worst latency is

$$
4 + (K - 1) \times 10 + 16.25\ \mu\text{s}.
$$

| $K$ | Worst latency | Share | Within 1 ms? |
|--:|--:|--:|:--|
| 16 | 170.25 µs | 0.781% | yes |
| 32 | 330.25 µs | 0.391% | yes |
| 64 | 650.25 µs | 0.195% | yes |
| 98 | 990.25 µs | 0.128% | yes, 9.75 µs to spare |
| 99 | 1000.25 µs | 0.126% | no |
| 128 | 1290.25 µs | 0.098% | no |

The budget requires $K \ge 13$ and the limit $K \le 98$. The choice is $K = 64$, which leaves a margin of $1000 - 650.25 = 349.75$ µs. A short program checks both limits for a few block sizes, together with the FIFO costs of Decision 1:

```c title="iopath.c"
#include <stdio.h>

#define F 200e6   /* processor clock, Hz */
#define N 1e5     /* samples per second */
#define E 160.0   /* interrupt entry + exit */

int main(void)
{
    printf("budget %.0f cycles/sample\n", 0.01 * F / N);
    int T[] = {1, 4, 16, 64};
    for (int i = 0; i < 4; i++) {
        double c = (E + 15 + 25.0 * T[i]) / T[i];
        printf("FIFO T=%-3d %6.2f cyc %5.2f%%\n",
               T[i], c, 100 * c * N / F);
    }
    int K[] = {8, 12, 13, 16, 64, 98, 99};
    for (int i = 0; i < 7; i++) {
        double c = (E + 90) / K[i];
        double lat = 4 + (K[i] - 1) * 10 + 16.25;  /* us */
        printf("DMA K=%-3d %6.2f cyc %5.3f%% %7.2f us %s\n",
               K[i], c, 100 * c * N / F, lat,
               c <= 20 && lat <= 1000 ? "ok" : "no");
    }
    return 0;
}
```

```text output-of="iopath"
budget 20 cycles/sample
FIFO T=1   200.00 cyc 10.00%
FIFO T=4    68.75 cyc  3.44%
FIFO T=16   35.94 cyc  1.80%
FIFO T=64   27.73 cyc  1.39%
DMA K=8    31.25 cyc 1.562%   90.25 us no
DMA K=12   20.83 cyc 1.042%  130.25 us no
DMA K=13   19.23 cyc 0.962%  140.25 us ok
DMA K=16   15.62 cyc 0.781%  170.25 us ok
DMA K=64    3.91 cyc 0.195%  650.25 us ok
DMA K=98    2.55 cyc 0.128%  990.25 us ok
DMA K=99    2.53 cyc 0.126% 1000.25 us no
```

Twelve words fail the budget by a fraction of a cycle, 13 pass, and 99 miss the limit by 0.25 µs. Leaving out the link, or the timer's exit, would have wrongly admitted $K = 99$.

### Two buffers {#buffers}

The filtering program needs 300 µs per block, and while it works on a block, that block must not be overwritten. Figure 4 shows the two cases.

With **one buffer**, the ISR can restart the controller only when the program has finished, 300 µs later. In that time 30 words arrive, the FIFO keeps 4, and 26 words are lost per block. The simulation loses 28893 samples per second.

With **two buffers**, the ISR points the controller at B at once. The DMA fills A from 0 to 640 µs and B from 640 to 1280 µs, and the program filters A while B fills. It has 640 µs for the 300 µs of work, and even if a timer routine and the next completion ISR interrupt it, it finishes within $300 + 50.8 + 1.25 = 352.05$ µs. If filtering took longer than 640 µs, two buffers would not be enough. The cost is $2 \times 64 \times 4 = 512$ bytes of memory.

![Two timelines. Top, two buffers: the DMA row fills A from 0 to 640 microseconds, B from 640 to 1280, and A again from 1280; the program row filters A from 640 to 940 and B from 1280 to 1580, so the program always has 640 microseconds for 300 of work. Bottom, one buffer: the DMA fills A from 0 to 640, then stops while the program filters A from 641 to 941; 30 words arrive in that time, the FIFO keeps 4 and 26 are lost; the controller restarts at 941.](figures/buffers.svg)

*Figure 4. Two buffers let the controller restart at once. With one buffer it waits for the program, and words are lost.*

<Quiz id="q7" />

## Every design on the same samples {#compare}

All the numbers above come from one event simulator. It models the arrivals, the FIFO, the DMA controller and a processor with a stack of routines, in clock cycles. The heart of it is the rule that decides whether a request is accepted:

```python id="sim-accept"
    def accept(self, t):
        while True:
            top = self.stack[-1] if self.stack else None
            if top and top["i"] in (0, len(top["steps"]) - 1):
                return                 # inside entry or exit
            if not top and self.ie_off(t):
                return                 # the program has IE = 0
            running = top["level"] if top else 0
            asks = []
            if self.tick_pending:
                asks.append((2, "timer"))
            if self.sensor_asks():
                asks.append((self.level, "sensor"))
            asks = [a for a in asks if a[0] > running]
            if not asks:
                return
            level, owner = max(asks)
            if owner == "timer":
                self.tick_pending = False
                self.timer_runs.append([t, None])
            self.stack.append(self.routine(owner))
```

A request is accepted only if its level is above the level of the running routine (0 for the program), never during an entry or an exit, and never while the program has IE = 0. If both the timer and the sensor ask, the higher level goes first. Each run covers one second, 100000 samples, with the timer and the stretches:

```text output-of="sim"
A polling              94.920%   4000 lost  most waiting   1  worst latency -
B per sample, level 1   9.501%   4993 lost  most waiting   1  worst latency -
B per sample, level 3   9.906%    943 lost  most waiting   1  worst latency -
FIFO T=16, level 1      1.775%      0 lost  most waiting  21  worst latency -
DMA K=64, level 3       0.195%      0 lost  most waiting   1  worst latency 645.3 us
DMA, one buffer         0.139%  28893 lost  most waiting   4  worst latency 903.3 us
```

<details><summary>Full program</summary>

```python title="sim.py"
"""An event simulator of the sensor's I/O path, in processor clock cycles (200 MHz)."""
US = 200                       # cycles per microsecond
PERIOD = 10 * US               # one sample every 10 us
ENTRY, EXIT = 110, 50          # interrupt entry and exit, not interruptible
READ, POLL = 25, 12            # one interface read; status load, And, Branch
TICK, TIMER_BODY = 1000 * US, 10000      # the OS timer, level 2
CS_LEN, CS_EVERY = 15 * US, 503 * US     # the program keeps IE = 0
FILTER = 300 * US              # the program's work on one block


class Path:
    def __init__(self, design, level=1, depth=1, T=16, K=64,
                 buffers=2, tick_at=100300, cs_at=50260,
                 cs=True, dur=200_000_000):
        self.design, self.level, self.depth = design, level, depth
        self.T, self.K, self.buffers = T, K, buffers
        self.tick_at, self.cs_at, self.cs, self.dur = tick_at, cs_at, cs, dur
        self.fifo, self.lost, self.lost_at, self.most = [], 0, [], 0
        self.busy = {"sensor": 0, "timer": 0}
        self.stack, self.tick_pending, self.ticks_lost = [], False, 0
        self.timer_runs, self.latency = [], []
        self.armed, self.count, self.block = True, K, []
        self.full, self.done, self.arm_at, self.poll_done = [], False, None, None

    # ---- the interface and the DMA controller
    def arrive(self, t):
        if len(self.fifo) < self.depth:
            self.fifo.append(t)
        else:                          # overrun: the word is lost
            self.lost += 1
            self.lost_at.append(t)
        self.dma_move()
        self.most = max(self.most, len(self.fifo))

    def dma_move(self):
        while self.design == "dma" and self.armed and self.fifo:
            self.block.append(self.fifo.pop(0))
            self.count -= 1
            if self.count == 0:        # Done = 1, IRQ = 1
                self.armed, self.done = False, True
                self.full.append(self.block)
                self.block = []

    def sensor_asks(self):
        if self.design == "sample":
            return len(self.fifo) >= 1
        if self.design == "fifo":
            return len(self.fifo) >= self.T
        return self.design == "dma" and self.done

    # ---- the processor
    def ie_off(self, t):               # inside a stretch with IE = 0
        return self.cs and t >= self.cs_at and \
            (t - self.cs_at) % CS_EVERY < CS_LEN

    def routine(self, owner):
        if owner == "timer":
            body = [(TIMER_BODY, None)]
        elif self.design == "sample":
            body = [(READ, "pop"), (15, None)]
        elif self.design == "fifo":
            body = [(0, "drain")]
        else:
            body = [(90, "rearm")]
        level = 2 if owner == "timer" else self.level
        steps = [(ENTRY, None)] + body + [(EXIT, None)]
        return {"owner": owner, "level": level, "steps": steps,
                "i": 0, "left": ENTRY}

    def accept(self, t):
        while True:
            top = self.stack[-1] if self.stack else None
            if top and top["i"] in (0, len(top["steps"]) - 1):
                return                 # inside entry or exit
            if not top and self.ie_off(t):
                return                 # the program has IE = 0
            running = top["level"] if top else 0
            asks = []
            if self.tick_pending:
                asks.append((2, "timer"))
            if self.sensor_asks():
                asks.append((self.level, "sensor"))
            asks = [a for a in asks if a[0] > running]
            if not asks:
                return
            level, owner = max(asks)
            if owner == "timer":
                self.tick_pending = False
                self.timer_runs.append([t, None])
            self.stack.append(self.routine(owner))

    def step_done(self, t):
        top = self.stack[-1]
        cycles, action = top["steps"][top["i"]]
        if action == "pop" and self.fifo:
            self.fifo.pop(0)
        elif action == "drain":        # FIFO: read until empty
            if top.get("reading"):
                self.fifo.pop(0)
            if self.fifo:
                top["reading"], top["left"] = True, READ
                return
            if not top.get("bookkeeping"):
                top["reading"], top["bookkeeping"] = False, True
                top["left"] = 15
                return
        elif action == "rearm":        # hand the block over, restart
            self.done = False
            for blk in self.full:
                self.latency += [t - a for a in blk]
            self.full = []
            if self.buffers == 2:
                self.armed, self.count = True, self.K
                self.dma_move()
            else:                      # wait until the program is done
                self.arm_at = t + FILTER
        top["i"] += 1
        if top["i"] == len(top["steps"]):
            if top["owner"] == "timer":
                self.timer_runs[-1][1] = t
            self.stack.pop()
        else:
            top["left"] = top["steps"][top["i"]][0]

    def run(self):
        t, arrival, tick = 0, 0, self.tick_at
        while t < self.dur:
            top = self.stack[-1] if self.stack else None
            nxt = [arrival, tick]
            if top:
                nxt.append(t + top["left"])
            if self.cs:
                k = max(0, (t - self.cs_at) // CS_EVERY)
                s = self.cs_at + k * CS_EVERY
                nxt += [b for b in (s, s + CS_LEN, s + CS_EVERY) if b > t]
            if self.design == "poll" and not top and self.fifo:
                if self.poll_done is None:
                    self.poll_done = t + POLL + READ
                nxt.append(self.poll_done)
            if self.arm_at is not None:
                nxt.append(self.arm_at)
            t_next = min(nxt)
            if top:
                top["left"] -= t_next - t
                self.busy[top["owner"]] += t_next - t
            t = t_next
            while self.stack and self.stack[-1]["left"] == 0:
                self.step_done(t)
            if self.design == "poll":
                if self.stack:         # the loop is not running
                    self.poll_done = None
                elif self.poll_done == t:
                    self.fifo.pop(0)
                    self.poll_done = None
            if self.arm_at == t:
                self.arm_at = None
                self.armed, self.count = True, self.K
                self.dma_move()
            if t == arrival:
                self.arrive(t)
                arrival += PERIOD
            if t == tick:
                if self.tick_pending:
                    self.ticks_lost += 1
                self.tick_pending = True
                tick += TICK
            self.accept(t)
        if self.design == "poll":      # the loop takes every free cycle
            self.busy["sensor"] = self.dur - self.busy["timer"]
        return self

    def share(self):
        return 100 * self.busy["sensor"] / self.dur


def report(name, p):
    worst = f"{max(p.latency) / US:.1f} us" if p.latency else "-"
    print(f"{name:22} {p.share():6.3f}% {p.lost:6} lost"
          f"  most waiting {p.most:3}  worst latency {worst}")


if __name__ == "__main__":
    report("A polling", Path("poll", cs=False).run())
    report("B per sample, level 1", Path("sample", level=1).run())
    report("B per sample, level 3", Path("sample", level=3).run())
    report("FIFO T=16, level 1", Path("fifo", depth=200).run())
    report("DMA K=64, level 3", Path("dma", level=3, depth=4).run())
    report("DMA, one buffer", Path("dma", level=3, depth=4,
                                   buffers=1).run())
```

</details>

In the simulation the timer first ticks at 501.5 µs and the stretches start at 251.3 µs. The FIFO design is run with a deep FIFO, to see how many words collect. The chosen design, DMA with $K = 64$ at level 3, takes 0.195% of the processor, loses nothing and never has more than 1 word waiting. The simulator measures latency from the interface, so its 645.3 µs becomes 649.3 µs with the link. The 2300 runs of Decision 4 confirm no losses, at most 1 word waiting and no lost tick, but their highest latency, 645.1 µs, stays below the bound because no phase of the grid sets Done exactly as the timer's exit begins. A run with that phase chosen by hand reaches 646.25 µs, 650.25 µs with the link, exactly the bound of Decision 5.

## The final design {#final-design}

Figure 5 puts the decisions together.

- **Link:** SPI-style serial at 8 MHz, 32 bits per sample, 40% busy.
- **Interface:** a shift register, a 4-word receive FIFO and a DMA request line.
- **Transfer:** DMA in blocks of 64 words, with one completion interrupt of 250 cycles per block.
- **Priority:** the sensor at level 3, above the timer at level 2.
- **Memory:** two buffers of 256 bytes, A and B, filled in turn.

![A vertical stack. The vibration sensor, an ADC with 2 channels of 16 bits, 100000 samples per second; an SPI-style link at 8 MHz, 40% busy; the interface with a shift register, a 4-word receive FIFO and a DMA controller with blocks of 64 words; memory with buffer A at 0x2000 and buffer B at 0x2400, 256 bytes each; and the processor at 200 MHz, where the completion interrupt at level 3 costs 250 cycles per block. The bottom line reads: 0.20% of the processor against a budget of 1%, no samples lost, worst latency 650.25 microseconds against a limit of 1000.](figures/final-design.svg)

*Figure 5. The chosen I/O path and its budgets.*

This design takes 0.20% of the processor against a budget of 1%, loses no samples, and delivers every sample within 650.25 µs against a limit of 1000. Polling took 94.92% and lost 4000 samples per second.

## Nine traps in I/O design questions {#traps}

1. Polling takes the whole processor and still loses samples whenever an ISR runs.
2. One interrupt per sample pays the 160 cycles of $E$ 100000 times a second.
3. A FIFO divides $E$ by $T$, but every word still costs a 25-cycle read.
4. Megabits per second are not enough. USB frames add up to 1 ms of delay.
5. If the sensor sits below a long routine, its completion request waits, and the FIFO must cover the wait.
6. Pieces that cannot be interrupted add up: an exit followed by a stretch with IE = 0 delays even the highest level.
7. Large blocks save cycles but add $K - 1$ sample periods of latency, and the link's time counts as well.
8. With one buffer, DMA must wait for the program, and samples are lost.
9. Buffers need slack for the timer's time as well as for the program's work.

## Practice problems {#practice}

Practice on the mechanisms behind Decision 4 is in [bus arbitration and interrupts](/arbitration-and-interrupts#daisy-chain): the daisy chain, [distributed arbitration](/arbitration-and-interrupts#distributed), [enabling](/arbitration-and-interrupts#enable-levels), [software priority](/arbitration-and-interrupts#software-priority) and [identifying the device](/arbitration-and-interrupts#identification). The problems below practise this chapter's decisions. Unless a problem says otherwise, the machine, its costs and the limits are those of the brief.

**Problem 1 (a slow sensor).** A strain gauge delivers 1000 samples per second of 4 bytes each. (a) What share of the processor does one interrupt per sample take, at 200 cycles each? (b) The interface has only DATAIN, and the sensor sits at level 1. Can a sample be lost? (c) Would DMA with one interrupt per block do better? (d) Up to what sample rate does one interrupt per sample fit the budget?

> [!SOLUTION] Show solution
>
> 1. (a) The budget per sample is now $2 \times 10^6 / 1000 = 2000$ cycles. The ISRs take
>
>    $$
>    200 \times 1000 = 2 \times 10^5\ \text{cycles/s},
>    $$
>
>    which is 0.1% of the processor, a tenth of the budget.
> 2. (b) A sample now arrives every 1000 µs. At level 1 the longest delay before the ISR has read DATAIN is a stretch with IE = 0, then the timer routine, then the ISR itself: $15 + 50.8 + 1 = 66.8$ µs. DATAIN has long been read when the next sample arrives, so nothing is lost, no FIFO is needed, and every sample reaches memory within 66.8 µs of entering DATAIN.
> 3. (c) The first word of a block of $K$ words waits $(K - 1) \times 1000$ µs for the words after it. Together with any wait for the ISR, that breaks the 1 ms limit for every $K \ge 2$, so only $K = 1$ is possible. A block of one word costs $E + 90 = 250$ cycles, more than the 200 of the one-word ISR, so DMA gains nothing.
> 4. (d) One interrupt per sample fits while $200 \times N \le 2 \times 10^6$, that is up to $N = 10000$ samples per second. At that rate a sample period is 100 µs, still longer than the 66.8 µs wait, so DATAIN alone still loses nothing.
>
> The sample rate therefore decides the method. This machine can afford an interrupt per sample up to 10000 samples per second; at the 100000 of the brief it cannot, and DMA becomes necessary.

**Problem 2 (USB high speed).** The sensor is connected by USB 2.0 high speed instead, and its data crosses the link once per 125 µs microframe, at a fixed point in each one. The host's USB controller writes the data into memory by DMA and raises an interrupt at level 3 after every $m$ microframes. As in the final design, this ISR costs 250 cycles and waits at most 16.25 µs. (a) How many words must the sensor's FIFO hold? (b) Which values of $m$ meet the budget and the latency limit? (c) Choose $m$.

> [!SOLUTION] Show solution
>
> 1. (a) Between two transfers 125 µs pass, and a sample arrives every 10 µs, so 12 or 13 samples collect. The FIFO needs 13 words, 52 bytes, which cross the 480 Mb/s link in under 1 µs.
> 2. (b) There are 8000 microframes per second, so $8000/m$ interrupts:
>
>    $$
>    \tfrac{8000}{m} \times 250 = \tfrac{2 \times 10^6}{m}\ \text{cycles/s},
>    $$
>
>    which is $1/m$ percent of the processor. $m = 1$ uses exactly the 1% budget and leaves no margin; every larger $m$ fits.
> 3. The sample that waits longest arrives just after a transfer. It crosses in the next microframe, and its block is complete $m$ microframes after the transfer it missed. With under 1 µs on the wire and the ISR's wait, the limit gives
>
>    $$
>    125m + 1 + 16.25 \le 1000,
>    $$
>
>    so $m \le 7$: $m = 7$ gives at most 892.25 µs, and $m = 8$ up to 1017.25 µs.
> 4. (c) $m = 4$ takes 2000 interrupts per second, 0.25% of the processor, with a worst latency of at most 517.25 µs. Each block holds 50 samples, 200 bytes, and both margins are wide, as with $K = 64$ in the final design.
>
> The microframe now plays the part of the sample period. The FIFO must cover one microframe, and the block comes in whole microframes.

**Problem 3 (a longer timer routine).** The OS timer routine grows to 200 µs, and everything else stays as in the final design. Can the sensor stay at level 1, below the timer? Find the smallest FIFO that loses no sample at level 1, check the latency, and compare with level 3.

> [!SOLUTION] Show solution
>
> 1. The routine now takes $40000 + 160 = 40160$ cycles with its entry and exit, which is 200.8 µs.
> 2. At level 1 the worst wait between Done and the restart of the controller is a stretch with IE = 0, then the whole timer routine, then the sensor's ISR:
>
>    $$
>    15 + 200.8 + 1 = 216.8\ \mu\text{s}.
>    $$
>
> 3. Words arrive at 10, 20, and so on up to 210 µs, 21 of them, so the FIFO needs 21 words. The simulation over the 2300 phases of Decision 4 agrees: at most 21 words wait, a 20-word FIFO loses samples, and a 21-word FIFO loses none.
> 4. Latency: with the 4 µs of the link, the first word of a block waits $4 + 63 \times 10 + 216.8 = 850.8$ µs, inside the limit with 149.2 µs to spare. The simulation's worst case, measured from the interface, is 845.9 µs, 849.9 µs with the link.
> 5. At level 3 the timer routine cannot delay the sensor beyond its 0.25 µs exit, the wait stays at 16.25 µs, and the 4-word FIFO still has 3 words to spare.
>
> Level 1 works, but it needs a FIFO of 21 words instead of 4 and uses most of the latency margin. Level 3 costs the timer at most 1.25 µs per tick.

**Problem 4 (burst or cycle stealing).** The memory bus runs at 100 MHz. Each time the DMA controller is granted the bus, arbitration costs 2 bus cycles, and each word then takes 1 bus cycle. (a) What share of the bus does the sensor take with cycle stealing, one word per grant? (b) What share does it take with bursts of 16 words, where the interface collects 16 words before it asks for the bus? (c) What do bursts cost elsewhere: how long is the processor kept off the bus at a time, how deep must the FIFO be, and does the latency change?

> [!SOLUTION] Show solution
>
> 1. (a) Each word costs $2 + 1 = 3$ bus cycles, so the sensor takes
>
>    $$
>    3 \times 100000 = 300000\ \text{cycles/s},
>    $$
>
>    which is 0.3% of the $10^8$ cycles of the bus.
> 2. (b) A burst costs $2 + 16 = 18$ cycles for 16 words, and there are $100000 / 16 = 6250$ bursts per second:
>
>    $$
>    6250 \times 18 = 112500\ \text{cycles/s},
>    $$
>
>    which is 0.1125% of the bus.
> 3. (c) A burst holds the bus for 18 cycles, 180 ns; a stolen cycle holds it for 3 cycles, 30 ns.
> 4. The FIFO must hold the 16 words of a burst. Four bursts make a block of 64, so the FIFO is empty when Done is set, and the one word that arrives during the 16.25 µs wait fits. A 16-word FIFO is enough.
> 5. The 64th word of a block completes a burst and reaches memory 180 ns later, so the worst latency grows by less than 1 µs. Earlier words of a burst reach memory up to 150 µs later than with cycle stealing, but the program sees only whole blocks.
>
> At this rate both shares are tiny, and cycle stealing with a 4-word FIFO is the simpler interface. Bursts pay off on a busy bus, where arbitration for every word would cost real time.

**Problem 5 (twice the rate).** The sensor is replaced by one that delivers 200000 samples per second, with everything else as in the brief. The filtering program still needs 300 µs per block of 64 samples. Does the final design still work? Check the budget, the latency, the FIFO, the link and the buffers.

> [!SOLUTION] Show solution
>
> 1. The period is now 5 µs, and the budget per sample halves: $2 \times 10^6 / 200000 = 10$ cycles. A block must satisfy $250/K \le 10$, so $K \ge 25$, and $K = 64$ costs
>
>    $$
>    \tfrac{200000}{64} \times 250 = 781250\ \text{cycles/s},
>    $$
>
>    which is 0.39% of the processor.
> 2. Latency: a sample still takes 4 µs on the link, so $4 + (K - 1) \times 5 + 16.25 \le 1000$ gives $K \le 196$. For $K = 64$ the worst latency is $4 + 63 \times 5 + 16.25 = 335.25$ µs.
> 3. FIFO: in the worst wait of 16.25 µs, at most 3 words arrive, and the FIFO holds 4. It still fits, with 1 word to spare.
> 4. Link: 6.4 Mb/s on an 8 Mb/s link is 80% busy. It works, with little room left.
> 5. Buffers: a block now fills in $64 \times 5 = 320$ µs, and the program needs 300 µs per block. That leaves 20 µs, but the program does not have the processor to itself. A timer routine and the next block's completion ISR can both interrupt the filter, so in the worst case the program finishes a block
>
>    $$
>    300 + 50.8 + 1.25 = 352.05\ \mu\text{s}
>    $$
>
>    after it starts on it. The next block completes about 320 µs after that start, and the program filters 93.75% of the time (step 7), so almost every timer tick falls inside a filtering window. The ISR would then point the controller back at the buffer still being filtered, and a block in use would be overwritten. Two buffers fail, and a third is needed: $3 \times 64 \times 4 = 768$ bytes.
> 6. The third buffer is enough. Without a tick, the program finishes each block $320 - 300 - 1.25 = 18.75$ µs early, so the backlog of about 32 µs that a tick leaves clears within two blocks, long before the next tick 1000 µs later. A larger $K$ does not help if the program's time grows in proportion to the block.
> 7. The processor is now busy $300/320 = 93.75\%$ of the time filtering, 5.08% with the timer and 0.39% with the I/O path, 99.22% in all. The average is below 100%, which is why the backlog clears, but no block has slack for a tick.
>
> The design survives with a third buffer, but every margin shrinks. The program's speed, together with the time the timer takes from it, sets the number of buffers.

<Quiz id="q8" />

## Where the model breaks {#limits}

- **Fixed costs.** Entry, exit and register reads are fixed numbers here. On a real processor they vary with caches, the pipeline and the bus, and a design needs margin for the worst case.
- **An ideal bus.** The DMA writes reach memory at once. A busy bus delays them and makes the FIFO matter again.
- **Caches and DMA.** Unless the system keeps DMA coherent in hardware (desktop and server x86 do), the controller writes memory behind the caches' backs, so software must invalidate the buffer before reading it, or the buffer must be uncacheable, as [the section on stale data](/replacement-and-write-policies#stale-data) explains.
- **The stretch model.** The other program clears IE at fixed times and only when it is running. A real program does so whenever its code reaches that point.
- **Real controllers.** Modern DMA engines read lists of buffer descriptors from memory, so one setup covers many blocks, and interrupt controllers add their own levels and delays.

The next block turns from one processor's I/O to processors that do many things at once, starting with [data-level parallelism](/data-level-parallelism). As a last exercise, find the largest block that still meets the 1 ms limit with the sensor at level 1 and the 200 µs timer routine of Problem 3.

## Sources {#sources}

- The textbook conventions (interrupt latency, priority levels in PS, the keyboard and display interfaces with KIE, DIE, IENABLE and IPENDING, double buffering in a serial interface, USB frames and isochronous traffic, PCI Express lanes, and the DMA controller's registers with bits R/W, Done, IE and IRQ) follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th ed., McGraw-Hill, 2012, chapters 3, 7 and 8.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, for `mstatus`, `mret` and machine-mode interrupts.
- USB 2.0 high-speed microframes: Universal Serial Bus Specification, Revision 2.0, USB Implementers Forum, 2000.
