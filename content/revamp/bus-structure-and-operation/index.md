---
title: "Bus Structure and Operation: Synchronous and Asynchronous Transfers"
slug: "bus-structure-and-operation"
date: "2026-12-13"
updated: "2026-12-13"
description: "A bus is a shared set of wires with rules for using them. This chapter follows one transfer over the address, data and control lines, derives the timing limits of synchronous buses with and without a Slave-ready signal, times the full handshake of an asynchronous bus, and shows how tri-state drivers share a line."
tags: ["computer-architecture", "bus", "io", "synchronous-bus", "asynchronous-bus", "handshake", "timing", "risc-v"]
series: "coa"
series_order: 41
teaches: ["single-bus-system", "bus-master-slave", "synchronous-bus-timing", "propagation-setup-hold", "multi-cycle-transfers", "asynchronous-handshake", "electrical-considerations"]
mentions: ["device-interface-registers", "memory-mapped-vs-port-mapped-io", "dma-cycle-stealing-burst", "clocking-and-flipflops", "tri-state-bus-driving", "centralized-vs-distributed-arbitration", "metastability", "pci-bus-transactions", "sdram-burst"]
prerequisites: ["memory-and-io-around-the-processor", "instruction-execution-and-the-datapath"]
merged_from: []
---

[Memory and I/O around the processor](/memory-and-io-around-the-processor) described input and output from the programmer's side: a device shows a few registers at fixed addresses, and a program reads and writes them with ordinary loads and stores. This chapter looks underneath. When the processor loads a byte from a device register, the address and the data travel over shared wires, and the two ends must agree on when a value on a wire is ready to be used. Those rules decide how fast the bus can run and how well it copes with slow or distant devices.

**Prerequisites:** [Memory and I/O around the processor](/memory-and-io-around-the-processor) for device registers, memory-mapped I/O and DMA, and [Instruction execution and the datapath](/instruction-execution-and-the-datapath#clocking) for registers built from edge-triggered flip-flops. Times are in nanoseconds (ns), and a clock period of 25 ns is a frequency of $1/(25\text{ ns}) = 40$ MHz. The signal names follow Hamacher's textbook, which this series uses for its hardware chapters.

## One bus for the processor, memory and devices {#single-bus}

The simplest way to connect the units of a computer is a **single bus**. The processor, the memory and every I/O device attach to the same set of wires, called **lines**, which fall into three groups:

- the **address lines** carry the address of a memory location or a device register;
- the **data lines** carry the value being transferred, in either direction;
- the **control lines** carry the command (read or write), the size of the transfer, and the timing signals that say when the address and the data are valid.

Only one pair of units can use the bus at a time: one unit places values on the lines and one other unit takes them. While the processor reads a word from memory, a DMA controller that wants to write to memory has to wait for the bus. A single bus is cheap and easy to extend, and it becomes the bottleneck when many units want to transfer at once, so real systems split traffic over several buses and point-to-point links ([interconnection standards](/interconnection-standards#real-tree)).

### The device side of the bus {#device-side}

Each device attaches through an **interface circuit** with three parts, drawn in Figure 1 for the keyboard and the display of [Memory and I/O around the processor](/memory-and-io-around-the-processor#device-registers).

- An **address decoder** compares the address lines with the addresses of the interface's own registers.
- The **data, status and control registers** hold the values the processor reads and writes: KBD_DATA at 0x4000 for the keyboard and DISP_DATA at 0x4010 for the display.
- The **control circuits** watch the command and timing lines and carry out the transfer when the decoder reports a match.

![The processor and the memory sit above a bus of three groups of lines: address lines, data lines and control lines. Below the bus, the keyboard interface and the display interface each contain an address decoder, control circuits and registers (KBD_DATA at 0x4000, DISP_DATA at 0x4010, each with status and control registers), and each sits above its device. For a read at address 0x4000 the keyboard's decoder answers yes and the display's answers no.](figures/single-bus.svg)

*Figure 1. A single bus with two device interfaces. Every decoder sees every address, and only the one that matches takes part.*

Follow the RISC-V load `lbu a1, 0(s0)` with s0 holding 0x4000.

1. The processor places 0x4000 on the address lines, and a Read command for one byte on the control lines.
2. Every address decoder on the bus compares 0x4000 with its own addresses. The keyboard's decoder matches; the display's does not, and neither does the memory's, because the address lies in the range reserved for devices.
3. The keyboard interface places the contents of KBD_DATA on the data lines, and the processor loads the byte into a1.

The store `sb a1, 16(s0)` works the same way with address 0x4010 and a Write command. This time the display's decoder matches, and its interface copies the byte from the data lines into DISP_DATA. Because device registers and memory share one address space, the processor issues the same Read and Write commands for both, and the decoders do the routing. That is [memory-mapped I/O](/memory-and-io-around-the-processor#mmio-vs-pmio) seen from the hardware side.

## Masters, slaves and the bus protocol {#master-slave}

The rules for using the bus are its **bus protocol**. They say when a device may place information on the bus, when it may load the data on the bus into one of its registers, and in what order these steps happen. The protocol is carried out through the control lines.

- **The read/write line $R/\overline{W}$.** A value of 1 means Read and 0 means Write. The bar over W says that the Write meaning is active when the line is low.
- **The size lines** say whether the transfer is a byte, a halfword or a word, matching the RISC-V loads `lb`, `lh` and `lw`. The data lines are as wide as the largest transfer, and a byte uses only some of them.
- **The timing lines** say when the address and the data are valid, as the rest of this chapter describes.

In every transfer one device is the **master**. The master starts the transfer by issuing a Read or a Write command. Usually the processor is the master, but a DMA controller becomes the master while it moves a block between a device and memory. The device that the master addresses is the **slave**. In a read the data flow from the slave to the master, and in a write from the master to the slave. When two units want to become master at the same moment, an arbiter decides, as [bus arbitration and interrupts](/arbitration-and-interrupts#bus-masters) explains.

There are two ways to coordinate the timing. On a **synchronous** bus all devices take their timing from a common clock line. On an **asynchronous** bus there is no clock, and the master and the slave exchange a pair of signals, called a handshake, to say when each step is done.

<Quiz id="q1" />

## Timing on a synchronous bus {#sync-bus}

On a synchronous bus every device takes its timing from a control line called the **bus clock**. The clock is high for a while and then low, and one high phase plus one low phase make a **clock cycle**. The first half of the cycle, the high phase, is often called the **clock pulse**. In the diagrams below the rising edge that starts a cycle is $t_0$, the falling edge is $t_1$ and the next rising edge is $t_2$.

Timing diagrams draw a group of lines, such as the address lines, as two parallel lines, one high and one low. Some lines of the group are 1 and some are 0, depending on the address, and a crossing of the two lines marks the moment the pattern changes. A line drawn halfway between high and low means that the signals are changing or not driven, and every device must ignore them there.

### Propagation delay, setup time and hold time {#prop-setup-hold}

Three physical times decide how fast any bus can run.

- **Propagation delay.** A change of a signal at the sender appears at the receiver a little later, because the signal needs time to travel along the wire and to charge the devices attached to it. The longest such delay between any two devices on the bus is the **maximum propagation delay**.
- **Setup time.** A register at the receiver loads its input at a clock edge. The input must be stable for a minimum time before the edge, called the setup time.
- **Hold time.** The input must also stay stable for a minimum time after the edge, called the hold time.

Suppose a register has a setup time of 0.5 ns, its clock edge comes at 25 ns, and the data reach it at 24.6 ns. The data are stable for only 0.4 ns before the edge, so the setup time is violated and the register may load a wrong value. A change of the data within the hold time after the edge does the same damage. Every timing rule in this chapter keeps data out of this window around the edge.

### A read in one clock cycle {#one-cycle-read}

The simplest synchronous protocol finishes a transfer in one clock cycle, as in part (a) of Figure 2.

1. At $t_0$ the master places the slave's address on the address lines and a Read command on the control lines.
2. The slave decodes the address, and at $t_1$ it places the requested data on the data lines.
3. At $t_2$ the master loads the data into one of its registers.

Two timing rules follow. The interval $t_1 - t_0$ must be longer than the maximum propagation delay plus the time the slave needs to decode the address, so that the address has reached every device and the right one has recognised it. The interval $t_2 - t_1$ must be longer than the maximum propagation delay plus the setup time of the master's register, so that the data arrive and settle before the master loads them.

A write uses the same cycle. The master places the data on the data lines together with the address at $t_0$, and at $t_2$ the slave loads the data into its register.

### What each end actually sees {#two-views}

Part (a) of Figure 2 is idealised: every signal changes exactly at a clock edge and is seen everywhere at once. Part (b) draws each signal as the master sees it and as the slave sees it. The clock edges are assumed to reach all devices at the same time.

![Panel a: the bus clock rises at t0, falls at t1 and rises again at t2. The address and Read command are valid from t0, the data from t1, and the master loads the data at t2. Panel b shows the same read with delays: the address reaches the bus at tAM, a little after t0, and the slave at tAS. The slave puts the data out at t1; they are on the bus at tDS and reach the master at tDM. The interval from tDM to t2 is marked setup, and a short interval after t2 is marked hold.](figures/sync-timing.svg)

*Figure 2. A one-cycle read. (a) The idealised view. (b) The same read as each end sees it, with the setup and hold window at the master.*

- The master places the address at $t_0$, but its output circuit, the **bus driver**, needs some time, so the address appears on the bus at $t_{AM}$.
- The address travels along the bus and reaches the slave at $t_{AS}$. The slave then decodes it.
- At $t_1$ the slave sends the data. They appear on the bus at $t_{DS}$ after the slave's own driver delay.
- The data travel back and reach the master at $t_{DM}$.
- The master loads at $t_2$, so $t_2 - t_{DM}$ must be at least the setup time. The data must stay valid for the hold time after $t_2$.

The high phase must therefore cover the master's driver delay, the propagation delay and the decoding, and the low phase must cover the slave's time to place the data, the propagation delay and the setup time.

<Quiz id="q2" />

### Worked example: the fastest clock {#fastest-clock}

A synchronous bus uses this one-cycle protocol. The master needs 1 ns to place the address on the bus, the maximum propagation delay is 6 ns, a slave needs 3 ns to decode an address and at most 6 ns to place its data on the bus, and the setup time is 0.5 ns. The clock has a 50% duty cycle, so both phases are equally long. What is the highest clock frequency?

Each phase has its own job, so each gets its own budget:

$$
\begin{aligned}
\text{high phase} &\ge 1 + 6 + 3 = 10 \text{ ns},\\
\text{low phase} &\ge 6 + 6 + 0.5 = 12.5 \text{ ns}.
\end{aligned}
$$

With a 50% duty cycle both phases must be as long as the longer need, 12.5 ns. The period is $2 \times 12.5 = 25$ ns, and the highest frequency is $1/(25\text{ ns}) = 40$ MHz.

A common mistake is to add the two needs, $10 + 12.5 = 22.5$ ns, and answer 44.4 MHz. That clock has phases of 11.25 ns each, and the data phase, which needs 12.5 ns, does not fit.

**Problem.** A synchronous bus uses the same protocol. The master needs 2 ns to place the address, the maximum propagation delay is 5 ns, slaves decode in 4 ns and place their data in at most 3.5 ns, and the setup time is 0.5 ns. (a) What is the highest clock frequency with a 50% duty cycle? (b) What if the designer may choose the lengths of the high and low phases freely? (c) The bus is shortened and the clock returns to a 50% duty cycle. What is the largest propagation delay that still allows 50 MHz?

> [!SOLUTION] Show solution
>
> 1. Phase needs:
>
>    $$
>    \begin{aligned}
>    \text{high} &\ge 2 + 5 + 4 = 11 \text{ ns},\\
>    \text{low} &\ge 3.5 + 5 + 0.5 = 9 \text{ ns}.
>    \end{aligned}
>    $$
>
> 2. (a) Equal phases must both be 11 ns, so the period is 22 ns and the frequency is $1000/22 = 45.45$ MHz.
> 3. (b) With free phases, high 11 ns and low 9 ns give a 20 ns period, 50 MHz. The 2 ns that the low phase wasted in (a) are recovered.
> 4. (c) At 50 MHz the period is 20 ns, so each phase is 10 ns. The propagation delay $p$ appears in both phases, and each phase must fit on its own:
>
>    $$
>    \begin{aligned}
>    2 + p + 4 \le 10 &\;\Rightarrow\; p \le 4,\\
>    3.5 + p + 0.5 \le 10 &\;\Rightarrow\; p \le 6.
>    \end{aligned}
>    $$
>
>    The tighter condition decides: $p \le 4$ ns. The high phase is the limit on this bus because its 4 ns decoding is slow.
> 5. Two traps. In (a), adding $11 + 9 = 20$ ns and answering 50 MHz gives a high phase of 10 ns, but the address needs 11. In (c), putting both phases into one sum over 20 ns gives $p = 5$, and then the high phase needs $2 + 5 + 4 = 11$ ns, more than its 10.

<Quiz id="q3" />

## Transfers that take several clock cycles {#multi-cycle}

The one-cycle protocol is simple, and it has two limitations.

- **Everyone runs at the speed of the slowest device.** The clock period must cover the longest delays on the bus and the slowest interface, because the master loads at $t_2$ whatever the slave is. A fast register and a slow memory get the same cycle.
- **The master cannot tell whether the slave answered.** At $t_2$ it assumes that valid data are on the bus and loads whatever is there. A faulty or missing device goes undetected.

Most synchronous buses therefore add a control line on which the slave answers. Hamacher calls it **Slave-ready**. The slave asserts it, that is, sets it to its active value 1, when its data are on the bus, and a transfer may then last several clock cycles, with a number of cycles that differs from device to device. A read proceeds as follows.

1. **Cycle 1.** The master sends the address and the Read command, and the slaves decode the address.
2. **Cycle 2.** At the rising edge that starts this cycle, the addressed slave begins to fetch the data. Fetching takes time, so it does not answer at once.
3. **Cycle 3.** The data are ready. The slave places them on the data lines and asserts Slave-ready at the same time.
4. The master, which has been checking Slave-ready at every clock edge, loads the data at the end of cycle 3. At that moment the slave removes the data and Slave-ready.
5. **Cycle 4.** The master may begin a new transfer.

If Slave-ready never comes, the master waits a fixed maximum number of cycles and then aborts the operation and reports an error. That detects the missing device the one-cycle bus could not see.

### Worked example: a fast and a slow device {#slave-ready-example}

A bus of this kind has a 10 ns clock, a driver delay of 1 ns, a maximum propagation delay of 5 ns, a decoding time of 3 ns and a setup time of 1 ns. The rules are fixed as follows: the address must reach every slave and be decoded within cycle 1; the slave starts its access at the rising edge that begins cycle 2 and sends its data and Slave-ready as soon as the data are ready; the master loads at the first clock edge that comes at least one setup time after the data reach it. Device F needs 4 ns to fetch its data, and device S needs 25 ns. How many cycles does each read take?

Cycle 1 needs $1 + 5 + 3 = 9$ ns, which fits in 10 ns.

For device F the access starts at 10 ns and the data are ready at 14. After the driver and the wire, 6 ns more, they reach the master at 20, and with the setup time the master needs an edge at 21 or later. The edge at 20 is too early, so the master loads at 30, at the end of cycle 3: **3 cycles**.

For device S the data are ready at $10 + 25 = 35$, reach the master at 41, and need an edge at 42 or later. The edge at 40 is too early, so the master loads at 50: **5 cycles**.

This model is simplified. In hardware the slave launches its data and Slave-ready from a bus-clock edge, so the change never reaches the master inside its setup and hold window. With that rule F and S still take 3 and 5 cycles.

![A clock with rising edges at 0, 10, 20, 30, 40 and 50 ns marks five cycles. Row F: the address is sent and decoded from 0 to 9, the slave's access runs from 10 to 14, driver and wire take 14 to 20, setup 20 to 21, then the master waits for the edge at 30, where it loads. Row S: address and decode 0 to 9, access 10 to 35, driver and wire 35 to 41, setup 41 to 42, then a wait and the load at the edge at 50.](figures/slave-ready.svg)

*Figure 3. Two reads on the same 10 ns bus. Device F takes 3 cycles and device S takes 5.*

In general, with clock period $T$, access time $a$, driver delay $d$, propagation delay $p$ and setup time $s$, the master loads at the end of cycle $k$, where

$$
k = \max\left(2,\ \left\lceil \frac{T + a + d + p + s}{T} \right\rceil\right).
$$

For F the fraction is $21/10$, so $k = 3$, and for S it is $42/10$, so $k = 5$. The bus and the clock are the same for both devices, but F finishes in 30 ns and S in 50 ns: Slave-ready lets each device work at its own speed. The program below follows the same rules.

```c title="slaveready.c"
#include <stdio.h>

/* A read on a synchronous bus with Slave-ready; times in ns.
   The slave starts at the edge T that begins cycle 2, and the
   master loads at the first edge a setup time after the data. */
static void bus_read(const char *name, int T, int drv, int prop,
                     int acc, int setup)
{
    int ready = T + acc;              /* data and Slave-ready out */
    int arrive = ready + drv + prop;  /* data reach the master */
    int edge = 2 * T;
    while (edge < arrive + setup)
        edge += T;
    printf("%-9s ready %2d, at master %2d, needs %2d, loads at %d:"
           " %d cycles\n", name, ready, arrive, arrive + setup,
           edge, edge / T);
}

int main(void)
{
    bus_read("F, 4 ns", 10, 1, 5, 4, 1);
    bus_read("S, 25 ns", 10, 1, 5, 25, 1);
    return 0;
}
```

```text output-of="slaveready.c"
F, 4 ns   ready 14, at master 20, needs 21, loads at 30: 3 cycles
S, 25 ns  ready 35, at master 41, needs 42, loads at 50: 5 cycles
```

**Problem.** A bus like the one in the worked example has a driver delay of 2 ns, a propagation delay of 3 ns to the nearest slave and 7 ns to the farthest, a decoding time of 3.5 ns and a setup time of 1.5 ns. Slaves need between 0 and 30 ns to fetch their data. (a) What is the highest clock frequency? (b) How many cycles does a read take from the near slave with a 0 ns fetch, and from the far slave with a 30 ns fetch? (c) The same devices sit on a one-cycle bus with a 50% duty cycle and no Slave-ready. How long does every transfer take?

> [!SOLUTION] Show solution
>
> 1. (a) Cycle 1 must carry the address to the farthest slave and decode it: $2 + 7 + 3.5 = 12.5$ ns. That is the period, so the frequency is $1000/12.5 = 80$ MHz. The near slave decodes by $2 + 3 + 3.5 = 8.5$ ns, well inside cycle 1.
> 2. (b) Near slave: its fetch takes 0 ns, so its data go out at 12.5 ns and reach the master at $12.5 + 2 + 3 = 17.5$. With the setup time it needs an edge at 19 or later, and the next edge is at 25: **2 cycles**.
> 3. Far slave: data ready at $12.5 + 30 = 42.5$, at the master at $42.5 + 2 + 7 = 51.5$, so an edge at 53 or later is needed. The edge at 50 is too early, and the master loads at 62.5: **5 cycles**.
> 4. (c) Without Slave-ready, the high phase still needs $2 + 7 + 3.5 = 12.5$ ns, but the low phase must bring back the slowest slave's data:
>
>    $$
>    30 + 2 + 7 + 1.5 = 40.5 \text{ ns}.
>    $$
>
>    With equal phases the period is $2 \times 40.5 = 81$ ns, and every transfer takes 81 ns, including the near slave's, which needed only 25 ns with Slave-ready.
> 5. Two traps: choosing the clock to suit the slowest device (with Slave-ready the period only has to carry cycle 1), and loading the far slave's data at the edge at 50, which comes before the data have arrived and settled.

<Quiz id="q4" />

## The asynchronous bus and the full handshake {#async}

An asynchronous bus has no clock. Two control lines replace it: the master drives **Master-ready** and the slave drives **Slave-ready**. After the master's first step, each side changes its line only in response to a change of the other's, and this exchange is called a **handshake**. An input transfer goes as follows.

1. At $t_0$ the master places the address and the command on the bus, and all devices begin to decode the address.
2. At $t_1$ the master sets Master-ready to 1 to say that the address and the command are ready. The wait $t_1 - t_0$ allows for bus skew, explained below, and for the decoding.
3. At $t_2$ the selected slave, having decoded the address and seen Master-ready, places its data on the data lines and sets Slave-ready to 1. The interval $t_2 - t_1$ depends on how far away the slave is and on the delays of its circuits.
4. At $t_3$ Slave-ready reaches the master. The master waits for the bus skew and its setup time, loads the data, and sets Master-ready back to 0.
5. At $t_4$ the master removes the address and the command. The gap before $t_4$ again allows for skew.
6. At $t_5$ the slave sees Master-ready fall, and it removes its data and sets Slave-ready to 0.

The interval from $t_0$ to $t_5$ is one **bus cycle**. The master may start the next transfer when it sees Slave-ready fall.

### Bus skew {#skew}

**Skew** is the difference in arrival time of two signals that leave the same source at the same moment. Different lines of a bus can have slightly different propagation speeds, so their signals arrive at slightly different times.

Suppose the master made the mistake of changing the address lines A1 and A0 and raising Master-ready all at the same instant. At the slave, A0 and Master-ready arrive early and A1 arrives late. For a short window the slave sees Master-ready equal to 1 while A1 still holds its old value, and it may decode the wrong address. The master therefore waits longer than the maximum skew between placing the address and raising Master-ready. For the same reason, the address may not change at $t_4$ while any device can still see Master-ready equal to 1, which is why the master removes it one skew after dropping Master-ready. On a synchronous bus the skew is simply part of the maximum propagation delay.

### An output transfer {#async-output}

A write follows the same pattern, with the data coming from the master.

1. At $t_0$ the master places the output data on the data lines together with the address and the command.
2. At $t_1$ it sets Master-ready to 1.
3. At $t_2$ the slave loads the data from the data lines into its register and sets Slave-ready to 1.
4. The rest of the cycle is the same as for input: Master-ready falls, the master removes the address, the command and the data, and then Slave-ready falls.

Every change of one handshake signal answers a change of the other, so the two are **fully interlocked**, and the scheme is called a **full handshake**. A slow or distant slave simply takes longer.

### Worked example: timing one handshake {#handshake-example}

An asynchronous bus has a driver delay of 1 ns, a propagation delay of 5 ns to this slave, a maximum skew of 1 ns, a decoding time of 3 ns, a 4 ns access time in the slave and a setup time of 1 ns. The rules are fixed as follows: $t_1 - t_0$ is the skew plus the decoding time; every change of a signal takes one **end-to-end delay**, the driver delay plus the propagation delay, to reach the other side; after $t_3$ the master waits for the skew plus its setup time before dropping Master-ready; and the next transfer may start when the fall of Slave-ready reaches the master. How long does one transfer take, and what happens if the slave is twice as far away?

One end-to-end delay is $1 + 5 = 6$ ns. Starting at $t_0 = 0$:

1. $t_1 = 1 + 3 = 4$: Master-ready rises.
2. Master-ready reaches the slave at $4 + 6 = 10$, and after the 4 ns access, $t_2 = 14$: data out, Slave-ready rises.
3. Slave-ready reaches the master at $t_3 = 14 + 6 = 20$.
4. The master waits $1 + 1 = 2$ ns, loads at 22 and drops Master-ready. It removes the address one skew later, at $t_4 = 23$.
5. The fall of Master-ready reaches the slave at $t_5 = 22 + 6 = 28$, and the slave removes its data and Slave-ready.
6. The fall of Slave-ready reaches the master at $28 + 6 = 34$, and the next transfer may start.

![Five rows against time in ns. The address and command are valid from 0 to 23. Master-ready at the master is high from 4 to 22, and at the slave from 10 to 28. Slave-ready and the data, at the slave, are on from 14 to 28. Slave-ready at the master is high from 20 to 34. Arrows show each change causing the next. Event times: t0 0, t1 4, t2 14, t3 20, t4 23, t5 28, end 34.](figures/handshake.svg)

*Figure 4. One full-handshake input transfer. Each blue arrow is a change on one side causing a change on the other.*

One transfer takes 34 ns, and 24 ns of it are the four end-to-end delays, two round trips between master and slave. In general,

$$
\begin{aligned}
T ={}& (\text{skew} + \text{decode})\\
&+ 4\,(\text{driver} + \text{prop})\\
&+ \text{access}\\
&+ (\text{skew} + \text{setup}).
\end{aligned}
$$

If the slave is twice as far away, the propagation delay becomes 10 ns and each end-to-end delay 11 ns. All four grow by 5 ns, so the transfer takes $34 + 4 \times 5 = 54$ ns. For comparison, the similar device F took 30 ns on the synchronous bus of the previous section. The program below computes the event times for both distances.

```c title="handshake.c"
#include <stdio.h>

/* One full-handshake input transfer, times in ns from t0 = 0. */
static void transfer(double drv, double prop, double skew,
                     double dec, double acc, double setup)
{
    double e2e = drv + prop;          /* one change, end to end */
    double t1 = skew + dec;           /* Master-ready rises */
    double t2 = t1 + e2e + acc;       /* data out, Slave-ready rises */
    double t3 = t2 + e2e;             /* Slave-ready at the master */
    double drop = t3 + skew + setup;  /* load, Master-ready falls */
    double t4 = drop + skew;          /* address removed */
    double t5 = drop + e2e;           /* slave sees the fall */
    double end = t5 + e2e;            /* master sees Slave-ready fall */
    printf("t1 %g  t2 %g  t3 %g  drop %g  t4 %g  t5 %g  end %g\n",
           t1, t2, t3, drop, t4, t5, end);
}

int main(void)
{
    transfer(1, 5, 1, 3, 4, 1);       /* the worked example */
    transfer(1, 10, 1, 3, 4, 1);      /* the slave twice as far */
    return 0;
}
```

```text output-of="handshake.c"
t1 4  t2 14  t3 20  drop 22  t4 23  t5 28  end 34
t1 4  t2 19  t3 30  drop 32  t4 33  t5 43  end 54
```

Nothing waits for $t_4$: the slave reacts to the fall of Master-ready, so the gap before $t_4$ is not on the path to the end of the transfer.

**Problem.** The devices of the previous problem (driver 2 ns, propagation 3 to 7 ns, decoding 3.5 ns, fetch 0 to 30 ns, setup 1.5 ns) sit on an asynchronous bus with a maximum skew of 1.5 ns and the rules above. (a) What are the shortest and the longest transfer times? (b) For each slave, which bus is faster, this one or the synchronous bus with Slave-ready?

> [!SOLUTION] Show solution
>
> 1. Both slaves start the same way: $t_1 = 1.5 + 3.5 = 5$ ns, and the master's final wait is $1.5 + 1.5 = 3$ ns.
> 2. Near slave (propagation 3, fetch 0): an end-to-end delay is $2 + 3 = 5$. Master-ready reaches it at 10, and $t_2 = 10$ because the fetch takes no time. Then $t_3 = 15$, Master-ready falls at 18, the slave sees the fall at 23, and the master sees Slave-ready fall at **28 ns**.
> 3. Far slave (propagation 7, fetch 30): an end-to-end delay is 9, and
>
>    $$
>    \begin{aligned}
>    T &= 5 + 9 + 30 + 9\\
>    &\quad + 3 + 9 + 9 = 74 \text{ ns}.
>    \end{aligned}
>    $$
>
> 4. (b) On the synchronous bus the near slave took 25 ns and the far slave 62.5 ns. The synchronous bus is faster for both.
> 5. The trap is to count only two end-to-end delays, one for Master-ready going out and one for Slave-ready coming back, which gives 18 and 56 ns and makes the handshake look faster. Master-ready must also fall and Slave-ready must answer, so a full handshake costs two round trips.

**Problem.** On an asynchronous bus with the same rules, the driver delay is 1 ns, decoding takes 2.5 ns, the setup time is 0.5 ns, the maximum skew is 2 ns and the slave needs 6 ns to fetch its data. A logic analyser, an instrument that records bus signals against time, measures one input transfer at 41 ns. (a) What is the propagation delay to this slave, and what are the times $t_1$ to $t_5$? (b) A longer cable raises the maximum skew to 3 ns, with everything else unchanged. How long is a transfer now?

> [!SOLUTION] Show solution
>
> 1. (a) Work backwards from the formula. The parts that do not depend on the distance add up to
>
>    $$
>    2 + 2.5 + 6 + 2 + 0.5 = 13 \text{ ns},
>    $$
>
>    so the four end-to-end delays take $41 - 13 = 28$ ns, 7 ns each. An end-to-end delay is the driver delay plus the propagation delay, so $7 = 1 + p$ and $p = 6$ ns.
> 2. Timeline: $t_1 = 2 + 2.5 = 4.5$. Master-ready reaches the slave at 11.5, and after the 6 ns fetch $t_2 = 17.5$. Then $t_3 = 24.5$. The master waits $2 + 0.5 = 2.5$ ns, drops Master-ready at 27 and removes the address one skew later, $t_4 = 29$. The slave sees the fall at $t_5 = 34$, and the master sees Slave-ready fall at 41, which matches the measurement.
> 3. (b) The skew appears twice on the path to the end: in $t_1 - t_0$, which becomes 5.5 ns, and in the wait after $t_3$, which becomes 3.5 ns. The transfer takes $41 + 2 = 43$ ns. $t_4$ moves to 32, but no event waits for it.
> 4. The trap is to add the extra skew three times and answer 44 ns. The gap before $t_4$ is not on the path, because the slave reacts to the fall of Master-ready and not to the removal of the address.

<Quiz id="q5" />

## Choosing between synchronous and asynchronous buses {#choosing}

The choice turns on four things: interface simplicity, tolerance of different device delays, transfer time, and detection of a missing device.

The asynchronous bus needs no clock whose edges reach every device at the same moment. That simplifies the timing design, and each device's delays adjust the transfer automatically: a distant or slow slave stretches the handshake, and a near, fast one shortens it. A missing slave never raises Slave-ready, so a timeout detects it.

Its weakness is speed. Every transfer needs two full round trips between master and slave, four end-to-end delays, because each signal change must be seen by the other side before the next one starts. In the worked example those delays were 24 of the 34 ns. On a synchronous bus with Slave-ready the clock period only has to cover the address's trip and decoding in cycle 1; fast devices finish in two cycles, and a slow device simply takes extra cycles. For that reason most high-speed buses today are synchronous. The PCI bus, for example, is clocked, and so is the channel between a processor and its DDR memory chips (see [interconnection standards](/interconnection-standards#pci-bus) and [semiconductor RAM](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#sdram)). Earlier designs such as the Motorola 68000's external bus and the VMEbus used asynchronous handshakes.

> [!DEEPER] Going deeper: metastability, where the two worlds meet
>
> A signal that is not synchronised to a clock, such as a handshake line or a key press, can change at any moment, so sooner or later it changes inside the setup and hold window of the register that samples it. The register's flip-flop may then enter a **metastable** state, with an output between 0 and 1 that takes an unpredictable, usually very short, time to settle. Logic that reads the output before it settles may see 0 in one place and 1 in another.
>
> The standard remedy is a **synchroniser**: the asynchronous signal passes through two flip-flops in series on the receiving clock. The first may go metastable, but it has a whole clock cycle to settle before the second samples it, and the probability that it is still undecided then is extremely small. The price is one or two cycles of extra delay. A synchronous bus avoids the problem when the slave drives Slave-ready from a flip-flop on the bus clock and the bus timing guarantees that the change arrives outside the master's setup and hold window. An interview question that comes up often is why a single flip-flop is not enough: its output may still be metastable when the logic reads it, and the second flip-flop gives it a full clock cycle to settle.

<Quiz id="q6" />

## Electrical considerations: sharing a line {#electrical}

Many devices are wired to each data line, and each can drive it through its **bus driver**, the circuit that places the device's value on the line. At any moment exactly one device may drive a given line, and all other drivers must be switched off.

The switch is a **tri-state driver**, also called a tri-state buffer. Besides its data input it has an **enable** input. When the enable is 1, it drives its input, 0 or 1, onto the line. When the enable is 0, its output goes into the **high-impedance** state, written Z, and behaves as if disconnected. The three output states 0, 1 and Z give the name. The same drivers connect registers to a processor's internal buses, as [the single-bus datapath](/datapath-and-control#buses) shows.

![Two panels with the same three tri-state drivers A, B and C feeding one bus line, with inputs 1, 1 and 0. In panel a only A's enable is 1, so A drives its 1 onto the line, B and C are in the high-impedance state Z, and the line is 1. In panel b only C's enable is 1, so the line is 0; B's input is 1, but its enable is 0, so it has no effect.](figures/tristate.svg)

*Figure 5. One bus line and three tri-state drivers. Only the enabled driver decides the value on the line.*

In Figure 5 the inputs of A, B and C are 1, 1 and 0. In panel (a) only A is enabled, so the line carries A's 1 while B and C are in the high-impedance state. In panel (b) only C is enabled, so the line carries 0. B's input is 1 throughout, but with its enable at 0 it has no effect.

Two other cases matter. If no driver is enabled, the line floats at an undefined level, which is why timing diagrams draw such lines halfway between high and low; buses often add weak pull-up resistors so that an undriven line settles at a known value. If two drivers are enabled and their inputs differ, one pulls the line up while the other pulls it down. This is **bus contention**: the voltage ends up in between, a large current flows through both drivers, and repeated contention can damage them. The protocol and the arbiter exist to prevent it, and a handover between two drivers usually leaves a short gap so that one has switched off before the other switches on. The program below models one line, with Z for an undriven line and X for contention.

```c title="tristate.c"
#include <stdio.h>

/* The value on one bus line driven by n tri-state drivers:
   '0' or '1', 'Z' if none is enabled, 'X' if two disagree. */
static char line(int n, const int en[], const int in[])
{
    char v = 'Z';
    for (int i = 0; i < n; i++) {
        if (!en[i])
            continue;                 /* high impedance */
        char d = in[i] ? '1' : '0';
        if (v != 'Z' && v != d)
            return 'X';               /* contention */
        v = d;
    }
    return v;
}

int main(void)
{
    const int in[3] = {1, 1, 0};      /* inputs of A, B and C */
    const int en[4][3] = {{1, 0, 0}, {0, 0, 1}, {0, 0, 0}, {1, 0, 1}};
    const char *who[4] = {"A", "C", "none", "A and C"};
    for (int k = 0; k < 4; k++)
        printf("enabled %-8s line %c\n", who[k], line(3, en[k], in));
    return 0;
}
```

```text output-of="tristate.c"
enabled A        line 1
enabled C        line 0
enabled none     line Z
enabled A and C  line X
```

Enabling A and B together would give a clean 1 in this model, since their inputs agree, and the design would still be wrong: the moment their inputs differ, the line is in contention. Some control lines, such as interrupt requests, are meant to be asserted by several devices at once. They use open-drain drivers, which can only pull a line low, so the drivers cannot fight, and the line counts as asserted when any one of them pulls it low; [bus arbitration and interrupts](/arbitration-and-interrupts#distributed) uses them.

<Quiz id="q7" />

## Who gets to be master {#next}

Every transfer in this chapter had a single master. A processor and a DMA controller may both want the bus in the same cycle. Deciding which one gets it, with a central arbiter or a distributed scheme, and with fixed priorities or a rotating order, is the subject of [bus arbitration and interrupts](/arbitration-and-interrupts), which also extends interrupts to priority levels and nesting.

## Sources {#sources}

- The bus structure, the protocols of the timing figures, the rules for the one-cycle and multi-cycle synchronous buses, the full handshake and the electrical considerations follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, 2012, sections 7.1 and 7.2. The worked examples and problems use this series' own numbers in the style of the book's Example 7.1.
- Metastability and two-flip-flop synchronisers are treated in any digital design text, for example W. J. Dally and R. C. Harting, Digital Design: A Systems Approach, Cambridge University Press, 2012.
