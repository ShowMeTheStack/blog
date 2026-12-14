---
title: "Serial Interfaces and USB"
slug: "serial-interfaces-and-usb"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a serial interface turns bytes into a stream of bits and back: shift registers, double buffering, the start-stop format and sampling at 16 times the bit rate. Then synchronous transmission and USB, with its tree of hubs, frames for isochronous streams and packets."
tags: [computer-architecture, input-output, serial-interface, uart, start-stop-format, baud-rate, synchronous-transmission, usb, isochronous, crc, differential-signalling]
series: "coa"
series_order: 44
teaches: [serial-interface-double-buffering, asynchronous-start-stop-format, receiver-sampling-16x, synchronous-transmission, usb-tree-and-addressing, usb-packets, isochronous-traffic]
mentions: [device-interface-registers, status-flag-circuit, address-decoding, polling, interrupts, ascii, shift-registers, uart-transmitter, parity-bit, framing-error, overrun-error, manchester-encoding, clock-recovery, nrzi-and-bit-stuffing, crc, usb-transfer-types, differential-signalling, pcie-lanes-and-bandwidth]
prerequisites: [interface-circuits-and-exceptions, bus-structure-and-operation]
merged_from: []
---

The [previous chapter](/interface-circuits-and-exceptions) built parallel interfaces for a keyboard and a display: a data register, a status register with flags such as KIN and DOUT, and an address decoder, with the processor polling a flag before it reads or writes the data register. Over a long cable or through a small connector, eight parallel data wires and the timing differences between them become expensive, so most devices send one bit at a time over a single line. This chapter builds the serial interface that does this, the format that frames each character and the way the receiver finds the bits, and then turns to USB.

**Prerequisites:** [I/O interface circuits](/interface-circuits-and-exceptions) for data and status registers, status flags and address decoding, and [bus structure and operation](/bus-structure-and-operation) for synchronous and asynchronous transfers. Shift registers appeared with the [sequential multiplier](/multiplication-and-booth#sequential). Data rates use powers of 10: 1 Mb/s is $10^6$ bits per second. The bits of a byte are numbered b7 (most significant) down to b0.

## The serial interface {#serial-interface}

A serial interface converts between the processor's bytes and a stream of bits on one wire. Towards the processor bus it looks like a parallel interface, with registers selected by an address decoder and a status register to poll.

Figure 1 shows the structure. Incoming bits arrive one at a time on the serial input and enter the **input shift register**. A shift register moves all of its bits one position on each clock, so after eight clocks it holds a whole byte. That byte is then loaded, all eight bits in parallel, into the **DATAIN** register, where the processor can read it. In the other direction the processor writes a byte into **DATAOUT**. The byte is copied into the **output shift register**, which sends it out one bit per clock. A receive clock and a transmit clock drive the two shift registers.

![Block diagram. The processor bus on the left connects to DATAIN, DATAOUT, a status and control block with the flags SIN and SOUT, and an address decoder. On the right, an input shift register driven by a receive clock takes the serial input and passes a whole byte to DATAIN. DATAOUT passes a byte to an output shift register driven by a transmit clock, which drives the serial output.](figures/serial-interface.svg)

*Figure 1. A serial interface. The shift registers face the line, and DATAIN and DATAOUT face the processor.*

The status and control block holds two flags that play the roles of [KIN and DOUT](/interface-circuits-and-exceptions#status-flag).

- **SIN** becomes 1 when a new byte is loaded into DATAIN, and returns to 0 when the processor reads DATAIN.
- **SOUT** becomes 0 when the processor writes DATAOUT, and returns to 1 when the byte moves into the output shift register, so that DATAOUT can take the next byte.

A program waits for SIN = 1 before it reads and for SOUT = 1 before it writes, as with the keyboard and the display. The control part can also enable an interrupt on each flag, as described in [arbitration and interrupts](/arbitration-and-interrupts#enable-levels).

### Double buffering {#double-buffering}

Keeping DATAIN separate from the input shift register is called **double buffering**, and it decides how fast characters can arrive.

Suppose DATAIN were the shift register itself. Once a character had arrived, the next one could not start shifting in until the processor had read the current one, so the sender would have to pause after every character. Take a line that carries 115200 bits per second with 10 bits per character; the [next section](#start-stop) explains why a byte costs 10 bits. One character takes

$$
\frac{10}{115200}\ \text{s} = 86.8\ \mu\text{s}.
$$

If the processor needs 20 µs to notice SIN and read the byte, every character costs $86.8 + 20 = 106.8$ µs, and the line carries only $1/(106.8\ \mu\text{s}) \approx 9363$ characters per second.

With double buffering, characters arrive back to back. As soon as character 1 is complete it moves into DATAIN, and the shift register starts on character 2 at once. The processor now has a whole character time, 86.8 µs, to read DATAIN before character 2 is complete and needs the register. The line keeps its full rate of $115200/10 = 11520$ characters per second. The output side works the same way: because DATAOUT is separate from the output shift register, the processor can write the next byte while the current one is still being shifted out.

Double buffering gives the processor one character time to respond, and no more. If it reads later, the next character overwrites the one waiting in DATAIN. This is an **overrun**, and real interfaces then set an overrun-error flag in the status register.

<Quiz id="q1" />

## The start-stop format {#start-stop}

A receiver that sees only one wire has to find out where each character begins and where each bit lies. The **start-stop format**, also called asynchronous transmission, solves this with a fixed frame around every character (Figure 2).

- While nothing is being sent, the line is **idle** at 1.
- A character begins with a **start bit**, which is 0. The change from 1 to 0 tells the receiver that a character has started.
- Eight data bits follow, **least significant bit first**: b0, then b1, up to b7.
- One or two **stop bits**, which are 1, end the character. Because the line is 1 at the end of every character, the start bit of the next one always produces a visible falling edge, even when characters follow each other without a gap.

Every bit lasts one **bit time**. The **baud rate** is the number of signal elements per second on the line. A line with two voltage levels carries one bit per element, so for such a line the baud rate equals the bit rate, and this chapter uses the two terms interchangeably. At 9600 baud a bit lasts

$$
\frac{1}{9600}\ \text{s} = 104.17\ \mu\text{s},
$$

and a 10-bit character takes 1.042 ms. Sender and receiver must agree on the rate and the format in advance, since nothing in the frame announces them. The usual shorthand names data bits, parity and stop bits: **8N1** means 8 data bits, no parity bit and 1 stop bit, so 10 bits on the line per character.

The chip that does this framing in hardware, with the shift registers, double buffers and flags of Figure 1, is called a **UART** (universal asynchronous receiver-transmitter). A hardware description of its transmitter appears in [Verilog fundamentals](/verilog-fundamentals#uart).

![A line waveform over twelve bit slots: idle at 1, the start bit at 0, the data bits b0 to b7 of K, which are 1, 1, 0, 1, 0, 0, 1, 0 with the least significant bit first, the stop bit at 1, and idle at 1 again. A bracket marks the eight data bits and an arrow marks one bit time, equal to one over the baud rate.](figures/start-stop-frame.svg)

*Figure 2. The character K in the start-stop format with one stop bit.*

> [!DEEPER] Going deeper: parity, line errors and RS-232 levels
>
> A format may add a **parity bit** after the data bits. With even parity it makes the number of 1s among the data and parity bits even, so the receiver detects any single flipped bit; it cannot correct it, and two flips cancel. 7E1, with seven data bits, even parity and one stop bit, also takes 10 bits per character and was common on ASCII terminals. A receiver reports three kinds of line error: a **parity error** when the count of 1s is wrong, a **framing error** when the stop bit reads 0, and an **overrun error** when a character arrives before the previous one was read.
>
> On a classic RS-232 cable the logic levels become voltages of the opposite sign: a 1 (*mark*) is sent as a negative voltage between 3 and 15 V, and a 0 (*space*) as a positive one. The UART works with ordinary logic levels, and a separate driver chip converts them. A **break** holds the line at 0 for longer than a whole frame, and the receiver sees it as a framing error with all-zero data.

### Sending K bit by bit {#sending-k}

The character K has the ASCII code 0x4B, which is 0100 1011 in binary. The transmitter's output shift register shifts to the right, so b0 leaves first, and the data bits appear on the line in the order 1 1 0 1 0 0 1 0. With the start and stop bits the line carries 0 1101 0010 1, ten bits in all.

The receiver's input shift register also shifts to the right, and each new bit enters at the left end. After the first data bit it holds 1000 0000, after the second 1100 0000, and after the eighth 0100 1011, which is K again. The bit that entered first has travelled all the way to the right end, where b0 belongs. The receiver then checks that the stop bit is 1, loads the byte into DATAIN and sets SIN. Eight data bits have cost ten bit times.

The program below plays both ends. It builds the frame and shifts it into a receiver register one bit at a time.

```c title="frame.c"
#include <stdio.h>

/* One character in the start-stop format: start, b0..b7, stop. */
static void send(unsigned char c, int line[10])
{
    line[0] = 0;                            /* start bit */
    for (int i = 0; i < 8; i++)
        line[1 + i] = (c >> i) & 1;         /* LSB first */
    line[9] = 1;                            /* stop bit */
}

int main(void)
{
    int line[10];
    send('K', line);
    printf("line: ");
    for (int i = 0; i < 10; i++) printf("%d", line[i]);
    unsigned rx = 0;                        /* receiver's shift register */
    for (int i = 1; i <= 8; i++) {
        rx = (rx >> 1) | ((unsigned)line[i] << 7);  /* enters at the left */
        printf("\nafter b%d: ", i - 1);
        for (int k = 7; k >= 0; k--) printf("%u", (rx >> k) & 1);
    }
    printf("\nDATAIN = 0x%02X '%c', stop bit %s\n", rx, (int)rx,
           line[9] ? "ok" : "framing error");
    return 0;
}
```

```text output-of="frame.c"
line: 0110100101
after b0: 10000000
after b1: 11000000
after b2: 01100000
after b3: 10110000
after b4: 01011000
after b5: 00101100
after b6: 10010110
after b7: 01001011
DATAIN = 0x4B 'K', stop bit ok
```

### Characters per second {#rates}

Each character costs its start and stop bits as well as its data, so the number of characters per second is the baud rate divided by the bits per frame.

**Problem.** A terminal sends 4800 characters at 19200 baud with 1 start bit, 8 data bits and 1 stop bit. (a) How long does this take? (b) How long does it take with 2 stop bits? (c) With 2 stop bits, which of the standard rates 9600 and 19200 baud carries 1000 characters per second? (d) What share of the line carries data in each format?

> [!SOLUTION] Show solution
>
> 1. A character is $1 + 8 + 1 = 10$ bits, so the line carries $19200/10 = 1920$ characters per second, and the text takes
>
>    $$
>    \frac{4800}{1920} = 2.5\ \text{s}.
>    $$
>
> 2. With 2 stop bits a character is 11 bits. The rate drops to $19200/11 = 1745.45$ characters per second, and the text takes
>
>    $$
>    \frac{4800 \times 11}{19200} = 2.75\ \text{s}.
>    $$
>
> 3. 1000 characters of 11 bits need $1000 \times 11 = 11000$ bits per second. At 9600 baud the line carries only $9600/11 = 872.7$ characters per second, so 19200 baud is needed.
>
> 4. With 1 stop bit, 8 of 10 bits carry data, which is 80%. With 2 stop bits it is 8 of 11, or 72.7%.

**Problem.** A terminal sends R, code 0x52, with 1 start bit, 8 data bits and 2 stop bits at 38400 baud. (a) Write the bits on the line. (b) Find the bit time, the character time and the number of characters per second. (c) How long does a log of 2000 characters take, and how long with 1 stop bit? (d) A sensor must send 5000 characters per second with 1 stop bit. Which is the smallest of the standard rates 9600, 19200, 38400, 57600 and 115200 baud that is fast enough?

> [!SOLUTION] Show solution
>
> 1. 0x52 is 0101 0010. Sent LSB first, b0 to b7 are 0 1 0 0 1 0 1 0. The line carries the start bit 0, then 0100 1010, then the stop bits 1 1, which is 11 bits, and then returns to idle.
>
> 2. The bit time and the character time are
>
>    $$
>    \begin{aligned}
>    \frac{1}{38400}\ \text{s} &= 26.04\ \mu\text{s},\\
>    11 \times 26.04\ \mu\text{s} &= 286.46\ \mu\text{s},
>    \end{aligned}
>    $$
>
>    and the line carries $38400/11 = 3490.9$ characters per second.
>
> 3. The log takes $2000 \times 11/38400 = 0.573$ s. With 1 stop bit a character is 10 bits, and it takes $2000 \times 10/38400 = 0.521$ s.
>
> 4. The sensor needs $5000 \times 10 = 50000$ bits per second. 38400 baud gives only 3840 characters per second, and 57600 baud gives 5760, so 57600 is the smallest rate that works.
>
> Two mistakes are common here. Dividing 38400 by 8 gives 4800 characters per second and forgets that the start and stop bits take line time too. Sending b7 first makes the receiver, which assembles b0 first, read 0100 1010 = 0x4A, the letter J, and nothing in the frame reveals the error.

**Problem.** A serial input runs at 57600 baud with 10 bits per character. After a character is complete, the processor needs 60 µs to read it. (a) Without double buffering the sender must wait until each character has been read. How many characters per second arrive? (b) How many arrive with double buffering? (c) Sometimes the read takes 250 µs. What happens with double buffering? (d) With reads of up to 250 µs, what is the highest of the standard rates above that loses nothing?

> [!SOLUTION] Show solution
>
> 1. A character takes $10/57600$ s $= 173.6$ µs. Without double buffering each character costs $173.6 + 60 = 233.6$ µs, so
>
>    $$
>    \frac{1}{233.6\ \mu\text{s}} = 4280.6
>    $$
>
>    characters arrive per second, only 74.3% of the full rate of 5760.
>
> 2. With double buffering the processor has one character time, 173.6 µs, to read DATAIN. 60 µs fits in it, so characters arrive back to back at the full 5760 per second.
>
> 3. Character 1 is complete at 173.6 µs and would be read at $173.6 + 250 = 423.6$ µs. Character 2 is complete at 347.2 µs and is loaded into DATAIN before that, so character 1 is overwritten: an overrun.
>
> 4. The character time must be at least 250 µs, so the rate can be at most $10/(250\ \mu\text{s}) = 40000$ bits per second. The highest standard rate below that is 38400 baud, with a character time of 260.4 µs.
>
> The read time must be compared with the character time. Comparing it with the bit time, or assuming that double buffering makes the processor's speed irrelevant, gives the wrong answer.

<Quiz id="q2" />

<Quiz id="q3" />

## Sampling at 16 times the bit rate {#sampling}

The receiver knows the nominal bit time but receives no clock from the sender. It must find the middle of each bit on its own, and it uses a clock faster than the bit rate to do so. Commonly the receive clock $f_R$ runs at 16 times the transmit bit rate $f_T$. At 9600 baud that is $f_R = 16 \times 9600 = 153600$ Hz, so every bit time contains 16 ticks.

The receiver samples the idle line on every tick. On the tick that first sees the falling edge of a start bit, it clears a counter that counts modulo 16: it goes up by 1 on every tick and wraps from 15 back to 0.

- At count 8 the receiver is in the middle of the start bit. It checks that the line is still 0, which rejects a short noise spike that only looked like an edge, and clears the counter again.
- Each time the counter wraps to 0, that is every 16 ticks, the receiver is in the middle of the next bit and takes its value.

Counted from the edge, b0 is sampled at tick $8 + 16 = 24$, b1 at tick 40, and b7 at tick $8 + 8 \times 16 = 136$. The stop bit is sampled at tick $8 + 9 \times 16 = 152$, which is $152/16 = 9.5$ bit times after the edge, in the middle of the stop bit (Figure 3, top).

![Top: the line goes from idle to the start bit and then to b0, b1 and b2 of K. Below it, 16 clock ticks per bit begin at the falling edge, and arrows mark the samples at ticks 8, 24, 40 and 56, in the middle of the start bit, b0, b1 and b2. Bottom: an axis from 8 to 11 bit times with b7 equal to 0 from 8 to 9, the stop bit equal to 1 from 9 to 10, and the next start bit equal to 0 from 10 to 11. The ideal stop sample is at 9.5. A 4% fast clock samples at 9.135, still in the stop bit. A 6% fast clock samples at 8.962, in b7. An 8 times receiver that is 4% slow and sees the edge late samples at 10.026, in the next start bit.](figures/sampling-16x.svg)

*Figure 3. Top: 16 ticks per bit and a sample in the middle of each bit. Bottom: where the stop-bit sample lands when the receiver's clock is off.*

Each character restarts the count at its own start edge, so the receiver's clock has to stay accurate for one frame only. Small differences between the two clocks do not accumulate from one character to the next, and the line may stay idle for any length of time between characters. This is the sense in which the format is asynchronous: the two ends share no clock and resynchronize on every start bit.

### How much clock error a receiver tolerates {#clock-tolerance}

The sender's and the receiver's clocks come from different oscillators and never agree exactly. A small error moves each sample a little further from the middle of its bit, and the shift is largest for the stop bit, the last sample of the frame.

Suppose the receiver's clock is fast by a fraction $e$, so that $f_R/16 = (1+e)\,f_T$. Its 152 ticks then take less real time, and the stop sample lands at

$$
t_{\text{stop}} = \frac{9.5}{1+e}\ \text{bit times}.
$$

- With $e = 0.04$, a clock 4% fast, the sample lands at $9.5/1.04 = 9.135$, inside the stop bit, which lasts from 9 to 10. The character arrives correctly.
- With $e = 0.06$, the sample lands at $9.5/1.06 = 8.962$, inside b7. For K, b7 is 0, so the receiver reads a stop bit of 0 and reports a **framing error**.

The exact condition for a fast clock is $9.5/(1+e) \ge 9$, which gives $e \le 1/18 \approx 5.56\%$. A slow clock, with $f_R/16 = (1-e)\,f_T$, moves the sample later, to $9.5/(1-e)$, and must keep it before 10 bit times, where the next start bit may already begin. That gives $e < 5\%$. The two limits differ because dividing by $1+e$ and by $1-e$ are not mirror images. A common rule of thumb treats the drift as $9.5e$ and asks it to stay below half a bit, which gives $e < 0.5/9.5 = 5.26\%$, between the two exact limits.

So start-stop transmission works when the two clocks agree to within a few percent. Real designs keep well inside that, because the edge may be seen up to one tick late and because $e$ is the error between the two ends, so both oscillators share the budget.

The program below simulates the receiver. The line carries K followed at once by R, and the receiver samples it at the ticks of a clock that is off by $e$, with the edge seen `late` ticks after it happens.

```c id="sample-core"
/* n ticks per bit, clock error e (+ fast, - slow), edge seen `late` ticks late */
static void receive(int n, double e, int late)
{
    double tick = 1.0 / (n * (1.0 + e));    /* one receiver tick, in bit times */
    unsigned c = 0;
    int stop = 0;
    double t = 0;
    for (int k = 1; k <= 9; k++) {          /* b0..b7, then the stop bit */
        t = (late + n / 2 + k * n) * tick;
        int b = line[(int)t];
        if (k <= 8)
            c |= (unsigned)b << (k - 1);
        else
            stop = b;
    }
    printf("%2dx %+5.1f%% late %d: stop sampled at %.3f, got 0x%02X, %s\n",
           n, 100 * e, late, t, c, stop ? "ok" : "framing error");
}
```

<details><summary>Full program</summary>

```c title="sample.c"
#include <stdio.h>

static int line[20];                        /* two characters, back to back */

static void put(int at, unsigned char c)
{
    line[at] = 0;
    for (int i = 0; i < 8; i++)
        line[at + 1 + i] = (c >> i) & 1;
    line[at + 9] = 1;
}

/* n ticks per bit, clock error e (+ fast, - slow), edge seen `late` ticks late */
static void receive(int n, double e, int late)
{
    double tick = 1.0 / (n * (1.0 + e));    /* one receiver tick, in bit times */
    unsigned c = 0;
    int stop = 0;
    double t = 0;
    for (int k = 1; k <= 9; k++) {          /* b0..b7, then the stop bit */
        t = (late + n / 2 + k * n) * tick;
        int b = line[(int)t];
        if (k <= 8)
            c |= (unsigned)b << (k - 1);
        else
            stop = b;
    }
    printf("%2dx %+5.1f%% late %d: stop sampled at %.3f, got 0x%02X, %s\n",
           n, 100 * e, late, t, c, stop ? "ok" : "framing error");
}

int main(void)
{
    put(0, 'K');
    put(10, 'R');
    receive(16, +0.04, 0);
    receive(16, +0.06, 0);
    receive(16, -0.04, 1);
    receive(8, -0.04, 1);
    return 0;
}
```

</details>

```text output-of="sample.c"
16x  +4.0% late 0: stop sampled at 9.135, got 0x4B, ok
16x  +6.0% late 0: stop sampled at 8.962, got 0x4B, framing error
16x  -4.0% late 1: stop sampled at 9.961, got 0x4B, ok
 8x  -4.0% late 1: stop sampled at 10.026, got 0x4B, framing error
```

The first two lines are the worked example, the last two the next problem. The data bits still arrive correctly at 6% fast, because their samples have drifted less; only the stop bit exposes the error.

**Problem.** The frame is 8N1, and characters may follow each other without a gap. A receiver runs at 16 times the bit rate, counts 8 ticks after the start edge and then samples every 16 ticks. Its clock is slow by a fraction $e$. (a) If the edge is seen exactly, how large may $e$ be? (b) How large if the edge may be seen up to one tick late? (c) A cheaper receiver runs at 8 times the bit rate, counts 4 ticks and then samples every 8, and may also see the edge one tick late. What is its limit? (d) With a clock 4% slow, which of the two receivers works?

> [!SOLUTION] Show solution
>
> 1. The stop sample comes 152 ticks after the edge, 9.5 bit times. A slow clock stretches every tick by $1/(1-e)$, and the sample must come before the next start bit at 10:
>
>    $$
>    \frac{9.5}{1-e} < 10 \iff e < 5\%.
>    $$
>
> 2. One tick late, the sample comes after 153 ticks, $153/16 = 9.5625$ bit times, and $9.5625/(1-e) < 10$ gives $e < 4.375\%$.
>
> 3. The cheaper receiver samples the stop bit after $4 + 9 \times 8 + 1 = 77$ ticks of $1/8$ bit, which is $77/8 = 9.625$ bit times, so $e < 3.75\%$. One late tick costs it twice as much, because each tick is twice as large a part of a bit.
>
> 4. With $e = 0.04$ the 16 times receiver samples at $9.5625/0.96 = 9.961$, inside the stop bit. The 8 times receiver samples at $9.625/0.96 = 10.026$, inside the next start bit, which is 0, so it reports a framing error. Only the 16 times receiver works, as the last two lines of the simulation show.
>
> Using the fast-clock limit for a slow clock, or forgetting the late tick, both give a limit that is too generous.

<Quiz id="q4" />

## Synchronous transmission {#synchronous}

Start-stop timing rests on one edge per character. This works well at low speeds over a good line, but at high rates the bit time shrinks and the tolerances with it, and the start and stop bits still cost 20% of the line.

**Synchronous transmission** drops the framing around each character. The receiver builds its own clock from the transitions of the data signal: whenever the line changes, it adjusts the phase of its sampling clock so that the sampling edge stays in the middle of the bit. This is called **clock recovery**, and the circuit is usually built around a phase-locked loop. For it to work, the line must change often enough even during a long run of equal bits, so the data is encoded to guarantee transitions. [Phase encoding](/protection-and-secondary-storage#recording), which puts a transition in the middle of every bit, is one such code. Once the receiver is synchronized, bits flow without gaps.

Data travels in large blocks. Special bit patterns mark the beginning of a block, where they also give the receiver's clock something to lock onto, and its end. If a block carries 1000 data bytes and the codes add 8 bytes, the share of the line that carries data is

$$
\frac{1000}{1008} = 99.2\%,
$$

against 80% for 8N1 start-stop. High data rates are therefore reached with synchronous transmission, and every fast serial link in the rest of this chapter and the [next](/interconnection-standards) works this way.

<Quiz id="q5" />

## Interconnection standards {#standards}

A **standard** fixes the connector, the signals and the rules of transfer, so that a device's interface no longer depends on any particular processor: a USB memory key works in every computer with a USB port. Standards are usually developed jointly by many companies and published by a body such as the IEEE (Institute of Electrical and Electronics Engineers) or by an industry group such as the USB Implementers Forum.

Hamacher's survey of the field covers seven standards: USB (Universal Serial Bus), FireWire, PCI (Peripheral Component Interconnect), SCSI, SATA, SAS and PCI Express. This chapter treats USB, and the [next chapter](/interconnection-standards) the others. One trend runs through all of them: parallel buses are giving way to [serial point-to-point links](/interconnection-standards#pcie), which cost less, with fewer wires, smaller connectors and no timing differences between parallel wires to control, and still reach very high speeds.

## USB: goals and speeds {#usb}

USB is the most widely used interconnection standard, and its success comes from simplicity and low cost. It was designed with three goals:

- a simple and inexpensive way to connect devices;
- support for a wide range of devices and data rates, from keyboards to disks;
- **plug and play**: a newly connected device is detected and configured automatically.

The speeds have grown with each version, and every version keeps the older speeds, so a USB 3 port still talks to a 1.5 Mb/s mouse.

| Version | Name | Rate |
|:--|:--|:--|
| USB 1.x | Low speed | 1.5 Mb/s |
| USB 1.x | Full speed | 12 Mb/s |
| USB 2.0 | High speed | 480 Mb/s |
| USB 3.0 | SuperSpeed | 5 Gb/s |
| USB 3.1 | SuperSpeedPlus | 10 Gb/s |
| USB 3.2 | SuperSpeedPlus, two lanes of 10 Gb/s | 20 Gb/s |
| USB4 | | 40 Gb/s, and 80 Gb/s in version 2.0 |

### Three kinds of traffic {#traffic}

To serve keyboards, microphones and disks over the same cable, a standard has to handle three kinds of traffic.

**Asynchronous traffic.** A keyboard produces one byte per key press at unpredictable times, about 10 bytes per second at most. The rate is tiny; what matters is that a key press is noticed soon. Here "asynchronous" describes the irregular timing of the data and has nothing to do with the start-stop format.

**Isochronous traffic.** A microphone or a camera samples a signal at regular intervals, and the samples must be delivered at the same regular intervals. Such a stream is called **isochronous**, from the Greek for "equal time". A signal sampled $s$ times per second can be reproduced at frequencies below $s/2$, so telephone sampling at 8 kHz covers voices up to 4 kHz. The time between samples must not vary: the stream must have low **jitter**. On the other hand an occasional lost sample causes only a brief click. CD-quality music takes 44100 samples per second of 4 bytes each, two channels of 16 bits, which is

$$
44100 \times 4 \times 8 = 1\,411\,200\ \text{bits/s},
$$

about 1.4 Mb/s.

**Large blocks of data.** A disk needs a high rate, at least 40 to 50 Mb/s in Hamacher's figures and far more for a modern drive. Its mechanical delays are already measured in milliseconds, so jitter does not matter, but every byte must arrive correctly.

A good standard must handle all three at once.

> [!DEEPER] Going deeper: USB's four transfer types
>
> The USB specification names four transfer types, and they map onto these categories. **Interrupt** transfers serve keyboards and mice: small packets polled at a regular interval, which bounds the delay; despite the name, the host polls these devices like everything else. **Isochronous** transfers carry streams, with a reserved share of every frame and no retransmission. **Bulk** transfers carry disk and printer data; they are checked and retried until correct and use whatever bandwidth is left. **Control** transfers configure devices, for example during the enumeration described below. The host may reserve at most 90% of a full-speed frame, and 80% of a high-speed microframe, for the periodic types, interrupt and isochronous, so that control traffic always gets through.

## The USB tree {#usb-tree}

Figure 4 shows how USB connects devices. The host computer contains the **root hub**. Hubs form the inner nodes of a tree, and a hub can connect further hubs as well as devices. The I/O devices, such as a keyboard, a camera, a printer, a speaker, a mouse and a memory key, are the leaves. Every link joins exactly two nodes, so each link is a point-to-point serial connection, and a hub is the transfer point between its upstream link and its downstream links.

![The host computer contains the root hub. The root hub connects to a hub with address 1, a memory key with address 4 and a hub with address 5. Hub 1 connects a keyboard with address 2 and a mouse with address 3. Hub 5 connects a camera with address 6 and another hub with address 7, which connects a speaker with address 8 and a printer with address 9.](figures/usb-tree.svg)

*Figure 4. A USB tree. Hubs are the inner nodes, devices are the leaves, and every hub and device has its own address.*

**Strict polling.** USB is a polled system: a device sends a message only when the host asks it to, and the host addresses one device at a time. Two messages from different devices therefore never reach a hub at the same moment, so a hub needs no arbitration and no logic for collisions, and it stays simple and cheap. A key press waits until the host next polls the keyboard, and the host polls such devices every few milliseconds, which is too short for a person to notice.

**Addresses.** Every hub and every device has a 7-bit USB address, which is meaningful only within its tree. It is unrelated to the memory addresses that the processor uses to reach the host controller's registers. A 7-bit field has $2^7 = 128$ values, and address 0 is reserved for a device that has just been connected, so one tree holds at most 127 hubs and devices together.

**Hot plugging and enumeration.** USB is **hot-pluggable**: devices can be connected and removed while the power is on. When a device is plugged in, the host sets it up in four steps.

1. The device starts with address 0.
2. The hub reports the new device when the host next polls it, and the host resets that port, which makes the device answer at address 0.
3. At address 0 the host reads the start of the device's descriptor, a small record kept in its interface, and writes a free address, say 9, into a register of the device; from then on the device answers only to 9.
4. At address 9 the host reads the rest: what kind of device it is, how much power it needs and which endpoints it has, and it selects a configuration.

Because the host resets one new port at a time, only one device ever answers at address 0. Finally the host loads a driver that matches the device's type, which is the "play" in plug and play.

> [!REALRUN] On a real machine
>
> On a Linux PC, `lsusb -t` prints the USB trees as the host controller sees them:
>
> ```text
> /:  Bus 001.Port 001: Dev 001, Class=root_hub, Driver=xhci_hcd/16p, 480M
>     |__ Port 004: Dev 002, If 0, Class=Human Interface Device, Driver=usbhid, 1.5M
>     |__ Port 004: Dev 002, If 1, Class=Human Interface Device, Driver=usbhid, 1.5M
>     |__ Port 008: Dev 003, If 0, Class=Hub, Driver=hub/4p, 480M
>     |__ Port 009: Dev 004, If 0, Class=Vendor Specific Class, Driver=ftdi_sio, 480M
>     |__ Port 012: Dev 005, If 0, Class=Hub, Driver=hub/4p, 480M
>         |__ Port 003: Dev 010, If 0, Class=Communications, Driver=cdc_acm, 12M
>         |__ Port 003: Dev 010, If 1, Class=CDC Data, Driver=cdc_acm, 12M
>         |__ Port 004: Dev 009, If 0, Class=Human Interface Device, Driver=usbhid, 12M
>         |__ Port 004: Dev 009, If 1, Class=Human Interface Device, Driver=usbhid, 12M
>         |__ Port 004: Dev 009, If 2, Class=Human Interface Device, Driver=usbhid, 12M
>         |__ Port 004: Dev 009, If 3, Class=Human Interface Device, Driver=usbhid, 12M
>     |__ Port 013: Dev 006, If 0, Class=Human Interface Device, Driver=usbhid, 12M
>     |__ Port 014: Dev 008, If 0, Class=Wireless, Driver=btusb, 12M
>     |__ Port 014: Dev 008, If 1, Class=Wireless, Driver=btusb, 12M
> /:  Bus 002.Port 001: Dev 001, Class=root_hub, Driver=xhci_hcd/8p, 20000M/x2
>     |__ Port 006: Dev 002, If 0, Class=Hub, Driver=hub/4p, 5000M
> ```
>
> Each `Dev` number is the number Linux gives a device on its bus, its counterpart of the USB address, and hubs get one like any device. (With this kind of controller the address used on the wire is chosen by the controller hardware and need not match.) Four speeds from the table appear: a 1.5M low-speed input device, 12M full-speed devices, 480M high-speed hubs and a 5000M SuperSpeed hub. The controller keeps a separate tree, with its own numbers, for USB 3 traffic, and its root hub reports 20000M on two lanes. Linux numbers each root hub 1, although the root hub sits inside the controller and never appears on a cable. Numbers 9 and 10 are in use while 7 is not, because Linux hands out numbers in rotation, so a device that is unplugged and plugged in again gets a new one. A line per interface (`If`) shows that one device can offer several functions, each with its own endpoints.

> [!DEEPER] Going deeper: tiers and the limits of polling
>
> A USB 2.0 tree may be at most seven tiers deep, counting the root hub as the first, and only devices may sit in the seventh, so at most five external hubs lie on any path. In USB 2.0 a hub repeats every packet from the host to all its active downstream ports, and the address in the packet decides which device answers. SuperSpeed USB 3 changes both habits: the host routes each packet to one device, and a device that answered "not ready" may later announce on its own that it is ready, so the strict polling of USB 2.0 is relaxed. A suspended device can also signal a remote wake-up to the host.

<Quiz id="q6" />

## Frames and isochronous traffic {#isochronous}

Polling alone does not keep isochronous samples evenly spaced, so USB adds a time base. Every 1 ms the root hub sends a unique bit pattern, the **Start of Frame** (SOF), through the whole tree, and the time from one SOF to the next is a **frame**. Each isochronous stream is guaranteed its share of every frame, usually sent soon after the SOF, so its data arrives once per millisecond and buffers at the two ends smooth out the rest. The remaining time in each frame carries the other traffic.

The music stream makes this concrete. In 1 ms it produces on average $44100/1000 = 44.1$ samples, but a frame carries only whole samples. So most frames carry 44 samples, which is 176 bytes, and some carry 45, which is 180 bytes. Over 10 frames, $9 \times 44 + 45 = 441$ samples are sent, exactly 10 ms of music. The program below decides for each frame how many samples are due.

```c title="frames.c"
#include <stdio.h>

int main(void)
{
    const long rate = 44100;                /* samples per second */
    long sent = 0;                          /* samples sent so far */
    for (int f = 1; f <= 10; f++) {         /* one frame per millisecond */
        long due = rate * f / 1000;         /* samples made by the end of frame f */
        long n = due - sent;
        sent = due;
        printf("frame %2d: %ld samples, %ld bytes\n", f, n, 4 * n);
    }
    printf("10 frames: %ld samples\n", sent);
    return 0;
}
```

```text output-of="frames.c"
frame  1: 44 samples, 176 bytes
frame  2: 44 samples, 176 bytes
frame  3: 44 samples, 176 bytes
frame  4: 44 samples, 176 bytes
frame  5: 44 samples, 176 bytes
frame  6: 44 samples, 176 bytes
frame  7: 44 samples, 176 bytes
frame  8: 44 samples, 176 bytes
frame  9: 44 samples, 176 bytes
frame 10: 45 samples, 180 bytes
10 frames: 441 samples
```

At full speed a frame holds $12 \times 10^6 \times 10^{-3} = 12000$ bit times. The music needs $1411200/1000 = 1411.2$ bits per frame, about 11.8% of the frame before packet overheads. If a packet of samples arrives damaged, the host does not ask for it again: a second copy would arrive too late to be useful, and a lost sample costs only a click.

High-speed USB divides each 1 ms frame into eight **microframes** of 125 µs, each with its own SOF, which gives isochronous streams finer slots. Low-speed devices receive a short keep-alive signal in place of the SOF.

<Quiz id="q7" />

## USB packets {#usb-packets}

The packet formats below follow the USB 2.0 specification. A **packet** is a group of bits sent on the line as one unit. Every packet begins with an 8-bit **packet identifier** (PID), which gives its type. The 4 type bits are followed by the same 4 bits complemented, so the receiver can check them and discard a packet whose PID halves disagree. Figure 5 shows the formats.

- **Token packets** start a transaction. After the PID come the 7-bit device address (ADDR), a 4-bit **endpoint** number (ENDP) and a 5-bit CRC, 24 bits in all. An endpoint is a buffer inside a device that is the source or destination of a transfer; a device may have several, for example endpoint 0 for control and endpoint 1 for its data. The **CRC** (cyclic redundancy check) is an error-detecting code: the sender computes it from the packet's bits, and the receiver computes it again and compares.
- **Data packets** carry a PID, the data, from 0 to 1024 bytes depending on speed and transfer type, and a 16-bit CRC.
- **Handshake packets** consist of the PID alone. **ACK** means that the data arrived correctly, **NAK** that the device is not ready, and **STALL** that an error occurred and the endpoint has stopped.

![Four packet formats drawn as rows of fields. Token: an 8-bit PID, a 7-bit address, a 4-bit endpoint and a 5-bit CRC, 24 bits in all. Start of Frame: an 8-bit PID, an 11-bit frame number and a 5-bit CRC, also 24 bits. Data: an 8-bit PID, 0 to 1024 bytes of data and a 16-bit CRC. Handshake: only an 8-bit PID, which is ACK, NAK or STALL. Below, an IN transaction from endpoint 1 of device 9: an IN token from host to device, a DATA packet from device to host and an ACK from host to device.](figures/usb-packets.svg)

*Figure 5. USB packet formats with field widths in bits, and the three packets of an IN transaction.*

An IN transaction from device 9 takes three packets; a transfer of the kinds above is made of one or more such transactions. The host sends an IN token addressed to device 9 and one of its endpoints, the device answers with a data packet, and the host replies with ACK. If the data arrives damaged, the host sends no ACK, and the transaction is repeated later. If the device has nothing to send yet, it answers the token with NAK, and the host polls it again later. An OUT transaction is an OUT token followed by data from the host and a handshake from the device.

> [!DEEPER] Going deeper: a lost ACK and the data toggle
>
> If the data arrives intact but the ACK is lost, the device cannot tell this from damaged data and sends the data again. Data packets therefore alternate between the PIDs DATA0 and DATA1. If an ACK is lost, the device resends with the same PID, and the host recognises the duplicate, acknowledges it and drops it. Only after an ACK does the device switch to the other PID for its next packet.

The SOF is a packet too: an 8-bit PID, an 11-bit frame number and a 5-bit CRC, again 24 bits. The frame number counts frames modulo $2^{11} = 2048$, so it wraps every 2.048 s. Isochronous transfers have no handshake packet at all, and a damaged isochronous packet is not resent.

The program below builds the three bytes of two token packets. It computes the 5-bit CRC as the specification defines it: the generator polynomial is $x^5 + x^2 + 1$, the register starts at all 1s, the bits enter in the order they are sent, and the result is complemented.

```c id="token-core"
/* USB CRC5 over n bits sent LSB first: x^5 + x^2 + 1, start 11111, invert at the end */
static unsigned crc5(unsigned bits, int n)
{
    unsigned crc = 0x1F;
    for (int i = 0; i < n; i++) {
        unsigned top = (crc >> 4) & 1;
        crc = (crc << 1) & 0x1F;
        if (((bits >> i) & 1) ^ top)
            crc ^= 0x05;
    }
    return ~crc & 0x1F;
}
```

<details><summary>Full program</summary>

```c title="token.c"
#include <stdio.h>

/* USB CRC5 over n bits sent LSB first: x^5 + x^2 + 1, start 11111, invert at the end */
static unsigned crc5(unsigned bits, int n)
{
    unsigned crc = 0x1F;
    for (int i = 0; i < n; i++) {
        unsigned top = (crc >> 4) & 1;
        crc = (crc << 1) & 0x1F;
        if (((bits >> i) & 1) ^ top)
            crc ^= 0x05;
    }
    return ~crc & 0x1F;
}

static void token(const char *name, unsigned pid, unsigned addr, unsigned endp)
{
    unsigned field = addr | (endp << 7);            /* 11 bits: ADDR, then ENDP */
    unsigned c = crc5(field, 11), rev = 0;
    for (int i = 0; i < 5; i++)                     /* CRC goes out high bit first */
        rev |= ((c >> i) & 1) << (4 - i);
    field |= rev << 11;
    unsigned pidbyte = pid | ((~pid & 0xF) << 4);   /* type, then its complement */
    printf("%-5s addr %u endp %u: CRC5 %u%u%u%u%u, bytes %02X %02X %02X\n",
           name, addr, endp, (c >> 4) & 1, (c >> 3) & 1, (c >> 2) & 1,
           (c >> 1) & 1, c & 1, pidbyte, field & 0xFF, field >> 8);
}

int main(void)
{
    token("SETUP", 0xD, 0, 0);
    token("IN", 0x9, 9, 1);
    return 0;
}
```

</details>

```text output-of="token.c"
SETUP addr 0 endp 0: CRC5 01000, bytes 2D 00 10
IN    addr 9 endp 1: CRC5 10100, bytes 69 89 28
```

The first line is a SETUP token to address 0, endpoint 0, the first packet addressed to a new device during enumeration; its bytes 2D 00 10 are what a USB protocol analyser shows for that packet, which confirms the CRC. The second line is the IN token for endpoint 1 of device 9. Its PID byte 0x69 holds the IN type 1001 in the low half, which is sent first, and its complement 0110 in the high half.

> [!DEEPER] Going deeper: USB on the wire is synchronous transmission
>
> Low-, full- and high-speed USB use the synchronous transmission described earlier. Each packet begins with a SYNC pattern of 8 bits (32 at high speed) on which the receiver locks its clock, and ends with an end-of-packet signal; the 24 bits of a token packet are counted without them. Bits are sent in **NRZI** code, in which a 0 changes the line level and a 1 leaves it unchanged. A long run of 1s would then leave the line constant, so after six 1s in a row the transmitter inserts a 0 (**bit stuffing**), which the receiver removes. The line therefore changes at least once every seven bit times, and clock recovery never loses its lock. SuperSpeed links use block codes instead: at 5 Gb/s every 8 data bits are sent as 10 line bits, so at most 4 Gb/s carries data.

<Quiz id="q8" />

## The cable and differential signalling {#differential}

The original USB cable has four wires. Two carry power, +5 V and ground, so that small devices need no power supply of their own. The other two, called D+ and D−, carry the data.

In **single-ended** signalling, each wire is read against ground. Ground is shared by all the devices and their power supplies, so noise picked up along the cable, or a difference between the grounds at the two ends, adds directly to the signal and looks like data. In **differential** signalling, the two wires always carry opposite levels, and the receiver reads only their difference, A − B. Noise induced on the cable is nearly the same on both wires of a twisted pair, so it cancels in the subtraction. Because the receiver needs only a small difference, the voltage swing can be small, and a small swing can switch fast.

USB carries data differentially at every speed. At low and full speed the drivers swing about 3.3 V. At high speed the swing is only 400 mV, on a shielded twisted pair terminated at both ends, which is what makes 480 Mb/s possible. Single-ended states, with both wires low, serve only as special signals such as the end of a packet and a reset. USB 3 adds two more differential pairs, one for each direction, so that SuperSpeed data flows both ways at once while the original pair keeps serving USB 2 devices.

The same ideas, serial point-to-point links, differential pairs, and synchronous transmission with clock recovery, return in [SATA](/interconnection-standards#sata-sas) and [PCI Express](/interconnection-standards#pcie-bandwidth) in the next chapter, and microcontrollers carry the serial interface of Figure 1 on chip, as the chapter on [embedded systems](/embedded-systems-and-microcontrollers#serial-interface) shows.

## Sources {#sources}

- The serial interface, the start-stop format, sampling, synchronous transmission and the USB tree, traffic and frames follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, chapter 7.
- Packets, the CRC5, NRZI, microframes, bandwidth and tier limits and signal levels are from the Universal Serial Bus Specification, Revision 2.0, USB Implementers Forum; later rates are from the USB 3.2 and USB4 specifications.
