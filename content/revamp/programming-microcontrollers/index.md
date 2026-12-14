---
title: "Programming Microcontrollers: The Reaction Timer, Interrupts, Sensors and Families"
slug: "programming-microcontrollers"
date: "2026-12-13"
updated: "2026-12-13"
description: "Small programs that drive a microcontroller's ports, serial interface and counter/timer, first in RISC-V assembly and then in C, grow into a complete reaction timer in a polling and an interrupt version. The chapter then turns to sensors, actuators, simple control and the main microcontroller families."
tags: ["computer-architecture", "embedded-systems", "microcontrollers", "memory-mapped-io", "interrupts", "timers", "sensors", "risc-v"]
series: "coa"
series_order: 52
teaches: ["memory-mapped-port-programming-in-c", "polling-vs-interrupt-programs", "bcd-and-7-segment", "timer-programming", "sensors-and-actuators", "stepper-motors", "8051-freescale-arm-thumb"]
mentions: ["volatile", "interrupt-service-routine", "csr-instructions", "mstatus-mie-mepc-mret", "active-low-inputs", "pull-up-resistor", "voltage-divider", "a-d-and-d-a", "gray-code", "hysteresis", "key-bounce", "thumb-2", "risc-v-compressed", "mips16e", "reactive-system"]
prerequisites: ["embedded-systems-and-microcontrollers", "arbitration-and-interrupts", "memory-and-io-around-the-processor"]
merged_from: []
---

The [previous chapter](/embedded-systems-and-microcontrollers) took a simple microcontroller apart: two parallel ports, a serial interface, a 32-bit counter/timer and one interrupt line. This chapter programs it with three short programs and a reaction timer in a polling and an interrupt version, then turns to sensors, actuators and microcontroller families.

**Prerequisites:** [Embedded systems and a simple microcontroller](/embedded-systems-and-microcontrollers) for the registers, and [Bus arbitration and interrupts](/arbitration-and-interrupts) for the enable bits and the RISC-V interrupt registers `mstatus`, `mie`, `mepc` and `mtvec`.

## The registers the programs use {#register-map}

Every device register has an address near the top of the 32-bit address space, so programs use ordinary loads and stores on devices. This is memory-mapped I/O, described in [Memory and I/O around the processor](/memory-and-io-around-the-processor#mmio-vs-pmio).

| Registers | Addresses (hex) | Purpose |
|:--|:--|:--|
| PAIN, PAOUT, PADIR | FFFFFFF0 to F2 | port A: input, output, direction |
| PBIN, PBOUT, PBDIR | FFFFFFF3 to F5 | port B: the same three |
| PSTAT, PCONT | FFFFFFF6, F7 | parallel status and control |
| RBUF, TBUF, SSTAT, SCONT | FFFFFFE0 to E3 | serial: receive and transmit buffers, status, control |
| CNTM, COUNT | FFFFFFD0, D4 | counter/timer: start value, present count (32 bits) |
| CTCON, CTSTAT | FFFFFFD8, D9 | counter/timer: control, status |

A 1 in bit $i$ of a [direction register](/embedded-systems-and-microcontrollers#parallel-interface) makes pin $i$ an output. In [SSTAT](/embedded-systems-and-microcontrollers#serial-interface), bit 0 is "receive buffer full", bit 1 is "transmit buffer empty", bit 2 reports an overrun error, and bit 4 is the receiver's interrupt flag; bit 4 of SCONT enables that interrupt. All three interfaces share one interrupt line, IRQ.

The assembly programs are written in RV32I. Register `s0` holds the base address FFFFFFF0, and each register is reached as an offset from it: PBIN is `3(s0)` and SSTAT, at FFFFFFE2, is `-14(s0)`. In RV32, `li s0, 0xFFFFFFF0` is the single instruction `addi s0, zero, -16`, because the 12-bit immediate −16 [sign-extends](/embedded-systems-and-microcontrollers#simple-microcontroller) to FFFFFFF0.

## Reading a level sensor through a port {#level-bar}

A tank has a level sensor that reports a level from 0 to 7 on pins PB2 to PB0. Seven LEDs (light-emitting diodes) on PA6 to PA0 show it as a bar: at level $k$, the $k$ lowest LEDs light. A table BAR, at address 2000 hex, holds the eight patterns; entry $k$ has its $k$ low bits set, so entry 5 is 0001 1111, which is 1F.

```asm title="level.s"
        .equ  PAOUT, 1           # offsets from 0xFFFFFFF0
        .equ  PADIR, 2
        .equ  PBIN,  3
        .equ  PBDIR, 5
        .equ  PCONT, 7
        li    s0, 0xFFFFFFF0     # s0 = base of the port registers
        sb    zero, PBDIR(s0)    # port B: every pin an input
        sb    zero, PCONT(s0)    # read pins directly, no interrupts
        li    t0, 0xFF
        sb    t0, PADIR(s0)      # port A: every pin an output
        la    s1, BAR            # s1 = address of the table
LOOP:   lbu   t1, PBIN(s0)       # read the 8 pins of port B
        andi  t1, t1, 7          # keep PB2-PB0: the level k
        add   t2, s1, t1         # address of entry k
        lbu   t3, 0(t2)          # the pattern with k ones
        sb    t3, PAOUT(s0)      # light k LEDs
        j     LOOP
        .data
BAR:    .byte 0x00, 0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F
```

The setup writes 0 into PBDIR, making port B an input, and 0 into PCONT, so the pins are read directly and the port raises no interrupts. Writing FF into PADIR makes port A an output.

![Eight boxes show port B's pins 1 1 0 0 1 1 0 1; PB7 to PB3 are not connected and PB2 to PB0 come from the level sensor. AND with 0000 0111 leaves 101, level 5, so the program reads entry 5 at 2000 + 5 = 2005. The table holds 00, 01, 03, 07, 0F, 1F, 3F, 7F at 2000 to 2007; entry 5, 1F, is highlighted. PAOUT becomes 1F, and of the LEDs PA6 to PA0 the five LEDs PA4 to PA0 light.](figures/level-bar.svg)

*Figure 1. One pass of the loop with the pins at 1100 1101: the mask leaves level 5, and entry 5 of BAR lights five LEDs.*

**A trace.** Pins PB7 to PB3 are not connected, so they can read anything. Suppose the pins read 1100 1101.

| Step | Register | Value |
|:--|:--|:--|
| `lbu t1, PBIN(s0)` | t1 | CD |
| `andi t1, t1, 7` | t1 | 5 (101) |
| `add t2, s1, t1` | t2 | 2005 |
| `lbu t3, 0(t2)` | t3 | 1F |
| `sb t3, PAOUT(s0)` | PAOUT | 1F: PA4 to PA0 light |

On the next pass the pins read 0100 0010, which is 42. The mask leaves 2, `t2` is 2002, the entry is 03, and two LEDs light.

Replayed with ordinary memory in place of the ports, the same steps leave the LED pattern 1F, which is 31, in `a0`.

<ArkitekReplay input="verify/arkitek/level-bar.json" label="Replay the level bar in Arkitek" />

Without the mask, `t1` would keep CD, which is 205, and the load would read address 20CD, far outside the 8-byte table. Bits that no wire drives must be cleared before a value is used.

<Quiz id="q1" />

## Serial input by polling {#serial-polling}

The second program serves a device that sends bytes over the serial line. Each byte is shown on the LEDs of port A and echoed back to the device.

```asm title="echo.s"
        .equ  RBUF,  -16         # 0xFFFFFFE0 is base - 16
        .equ  TBUF,  -15
        .equ  SSTAT, -14
        .equ  PAOUT, 1
        .equ  PADIR, 2
        li    s0, 0xFFFFFFF0
        li    t0, 0xFF
        sb    t0, PADIR(s0)      # port A: outputs
RWAIT:  lbu   t1, SSTAT(s0)      # serial status
        andi  t1, t1, 1          # bit 0: a byte has arrived
        beqz  t1, RWAIT          # not yet: test again
        lbu   t2, RBUF(s0)       # take it; this clears bit 0
        sb    t2, PAOUT(s0)      # show it on the LEDs
TWAIT:  lbu   t1, SSTAT(s0)
        andi  t1, t1, 2          # bit 1: transmit buffer empty
        beqz  t1, TWAIT          # still full: test again
        sb    t2, TBUF(s0)       # echo the byte to the device
        j     RWAIT
```

At RWAIT the program reads SSTAT and keeps bit 0 with an AND; while that bit is 0, no byte has arrived and the loop repeats. Reading RBUF delivers the byte and clears bit 0. At TWAIT the program waits until bit 1 says the transmit buffer is empty, then writes the byte into TBUF.

**A trace.** At first SSTAT is 02: the transmit buffer is empty and nothing has arrived, so the AND gives 0 and the loop continues. The byte 5A arrives and SSTAT becomes 03, so the AND gives 1 and the loop ends. Reading RBUF puts 5A into `t2` and returns SSTAT to 02. PAOUT receives 5A, which is 0101 1010, so four LEDs light. At TWAIT the AND with 2 gives 2, which is not 0, so there is no wait. Writing TBUF clears bit 1 until the byte moves into the shift register.

The receiver is double-buffered. While the program is busy elsewhere, one byte can wait in RBUF while the next one is shifted in. If the next byte completes before RBUF is read, it overwrites the waiting byte, which is lost, and the interface sets bit 2 of SSTAT to report the overrun.

## Serial input by interrupt {#serial-interrupt}

The third program takes the same input by interrupt, so the main program never tests SSTAT. The [previous chapter](/embedded-systems-and-microcontrollers#interrupt-control) described the textbook's model: the IRQ vector is at location 20 hex, bit 6 of the processor status register PSR enables IRQ, and on acceptance the processor saves the PC in IRA and the PSR in IPSR, clears PSR6 and jumps; `ReturnI` undoes this. RISC-V machine mode has the same parts under other names, as the [arbitration and interrupts chapter](/arbitration-and-interrupts#enable-levels) showed. On this chip the IRQ line is wired to the machine external interrupt, bit 11 of `mie` and `mip`.

| Textbook model | RISC-V machine mode |
|:--|:--|
| vector at location 20 | `mtvec` holds the routine's address |
| IRQ enable, PSR6 | MIE, bit 3 of `mstatus`, and MEIE, bit 11 of `mie` |
| IRA, IPSR | `mepc`, and MPIE in `mstatus` |
| `MoveControl` | `csrw`, `csrs`, `csrsi` |
| `ReturnI` | `mret` |

```asm title="rxirq.s"
        li    s0, 0xFFFFFFF0     # s0 = port base, never changed
        li    t0, 0xFF
        sb    t0, PADIR(s0)      # port A: outputs
        la    t0, RXISR
        csrw  mtvec, t0          # the vector: where IRQ goes
        li    t0, 0x10
        sb    t0, SCONT(s0)      # SCONT4 = 1: receiver may interrupt
        li    t0, 0x800
        csrs  mie, t0            # MEIE = 1: accept the IRQ line
        csrsi mstatus, 8         # MIE = 1: interrupts on
MAIN:   addi  s1, s1, 1          # the program's own work,
        j     MAIN               # with no test of SSTAT
RXISR:  addi  sp, sp, -8         # save the registers it uses
        sw    t1, 4(sp)
        sw    t2, 0(sp)
        lbu   t1, SSTAT(s0)      # IRQ is shared: the receiver?
        andi  t1, t1, 0x10       # bit 4: receiver interrupt
        beqz  t1, DONE
        lbu   t2, RBUF(s0)       # read: clears the request
        sb    t2, PAOUT(s0)      # show the byte
DONE:   lw    t2, 0(sp)
        lw    t1, 4(sp)
        addi  sp, sp, 8
        mret                     # PC = mepc, MIE = MPIE
```

The setup stores RXISR's address in `mtvec`, writes 10 hex into SCONT (offset −13) so that SCONT4 lets the receiver interrupt, and then enables the line and the processor. The routine saves the two registers it uses, because the interrupted code must find every register as it left it. Since IRQ is shared, it first checks SSTAT bit 4 to confirm that the receiver asked; the full routine goes on to test PSTAT and CTSTAT for the other two interfaces. Reading RBUF clears the request.

**A trace.** RXISR is at 2400 hex, interrupts are enabled, and the main loop is executing its instruction at 1040 when the byte C3 arrives. SSTAT becomes 13: receiver interrupt, transmit empty and receive full.

| Moment | Textbook model | RISC-V |
|:--|:--|:--|
| before | PC 1044, PSR 40 | PC 1044, MIE 1 |
| accepted | IRA 1044, IPSR 40, PSR 00, PC 2400 | `mepc` 1044, MPIE 1, MIE 0, PC 2400 |
| in the routine | C3 to PAOUT, SSTAT 02 | the same |
| after the return | PC 1044, PSR 40 | PC 1044, MIE 1 |

The interrupt is accepted when the instruction at 1040 completes, so the saved address is 1044. Clearing the enable on entry keeps the same request from interrupting the routine at once. The main program continues at 1044 without ever having tested a flag.

> [!DEEPER] Going deeper: registers that change when you read them
>
> Reading RBUF clears SSTAT bit 0 and the interrupt request. Such read side effects are common in device registers, and they explain a classic debugging surprise: a debugger window that displays RBUF performs the read itself, so the byte, and the request, vanish before the program sees them. The same property is why a polling loop must read the status register, and never the data register, to find out whether data is waiting.

<Quiz id="q2" />

> [!ARKITEK] Practice in Arkitek
> - [Interrupts between instructions](arkitek:lesson/bus11-interrupt) follows a textbook-style processor through the save, the jump to the handler and the return.
> - [Coming back](arkitek:exercise/bus11-x-rfi) asks what the return from an interrupt restores.

## The reaction timer and its display {#reaction-timer}

A reaction timer measures how quickly a person responds to a light. The hardware has two keys, Go and Stop, one LED and a three-digit display.

- Pressing Go sets the display to 000 and turns the LED off.
- After a delay of 3 seconds, the LED turns on and timing starts.
- Pressing Stop ends the timing, turns the LED off and shows the elapsed time in hundredths of a second. With three digits, the time must be under 10 seconds.

The device is a **reactive system**: what the program does next is decided by outside events, the key presses.

**Seven segments and BCD.** Each digit of the display has [seven bars, called segments a to g](/embedded-systems-and-microcontrollers#oven-io), and a segment lights when its line is 1, so one digit needs seven lines. In **BCD** (binary-coded decimal), each decimal digit is written in its own 4 bits: 4 is 0100, and the codes 1010 to 1111 are unused. A BCD-to-7-segment decoder is a small circuit that turns a 4-bit code into the seven segment lines; for 0100 it sets b, c, f and g, and the digit shows 4. With a decoder on each digit, the program sends only 4 bits per digit.

![Three seven-segment digits labelled seconds, tenths and hundredths show 1.46. Each is driven by a decoder over 7 lines, and each decoder takes 4 lines from a port: PA7-PA4 for seconds, PA3-PA0 for tenths, PB7-PB4 for hundredths. The microcontroller chip, with a 100 MHz clock, holds port A (PADIR = FF), port B (PBDIR = F4, with the LED on PB2, Go on PB1 and Stop on PB0), the processor core, memory and counter/timer. Below, the Go key: a resistor from VDD to PB1 and a key from PB1 to ground. The LED: a resistor from VDD, the LED, then PB2.](figures/reaction-hardware.svg)

*Figure 2. The reaction timer. Everything except the keys, the LED and the display is inside the microcontroller.*

**Why decoders.** Driving three digits directly takes $3 \times 7 = 21$ lines, but the two ports have only 16 pins. With decoders, $3 \times 4 = 12$ lines suffice, and port B keeps four pins for the LED and the keys. The seconds digit comes from the high half of port A, tenths from its low half, and hundredths from the high half of port B.

**Active-low keys and LED.** The Go key on PB1 has a resistor from the pin to the supply voltage VDD. With the key up, the switch is open and the resistor pulls the pin to VDD, so PB1 reads 1. A pressed key connects the pin directly to ground, so PB1 reads 0. A signal that means "yes" when it is 0 is called **active low**. Stop, on PB0, is wired the same way. The LED runs from VDD through a resistor to PB2: with PB2 = 1 both ends sit at VDD and no current flows, and with PB2 = 0 current flows into the pin and the LED lights.

**Port settings.** PADIR gets FF, since all of port A drives the display. PBDIR gets F4, which is 1111 0100: PB7 to PB4 and PB2 are outputs, and PB1 and PB0 read the keys; PB3 is unused and left as an input; a real design would drive it or give it a pull-up so that it does not float. Writing 4 into PBOUT shows hundredths 0 with PB2 = 1, so the LED is off; writing 0 turns it on.

<Quiz id="q3" />

## Timing with the counter/timer {#timer-arithmetic}

The program measures time with the [counter/timer](/embedded-systems-and-microcontrollers#counter-timer). CNTM holds the starting value, and COUNT holds the present count. Starting the counter copies CNTM into COUNT, and every time COUNT reaches 0 it is reloaded from CNTM. The control register CTCON has four bits that matter here.

- **Bit 7, mode.** With 0 the counter counts pulses on its Counter_in pin; with 1, timer mode, it counts the system clock.
- **Bit 6, interrupt enable.** With 1 the counter raises IRQ when COUNT reaches 0.
- **Bit 0, start.** Writing 1 starts counting; the circuit clears the bit itself.
- **Bit 1, stop.** Writing 1 stops counting.

The counter sets bit 0 of CTSTAT when COUNT reaches 0. The textbook does not say how that bit is cleared; this chapter assumes that reading CTSTAT clears it. The control word 81 hex, 1000 0001, selects timer mode and starts the counter with its interrupt off. The word 02 sets only the stop bit.

The clock runs at 100 MHz, so one period is 10 ns and in timer mode COUNT drops by 1 every 10 ns.

$$
\begin{aligned}
3\ \text{s} &= \frac{3}{10^{-8}} = 300\,000\,000 \text{ clocks}\\
&= \text{11E1A300 hex}.
\end{aligned}
$$

For the delay, the program loads 300 000 000 into CNTM and waits for CTSTAT bit 0. For the timing, it starts COUNT at FFFFFFFF, the largest 32-bit value. When Stop is pressed, $\text{FFFFFFFF} - \text{COUNT}$ is the number of clocks that have passed. One hundredth of a second, 10 ms, is $10^6$ clocks, so dividing the elapsed count by one million gives the time in hundredths. The counter cannot wrap during a test: $2^{32} \times 10$ ns is about 42.9 s, far beyond the 9.99 s the display can show.

> [!NOTE]
> The textbook's listing of this program writes 1 into the control register, which leaves bit 7 at 0 and selects counter mode, where the counter counts pulses on its Counter_in pin. Counting the 100 MHz clock needs timer mode, so the program here writes 81 hex. The same listing names the register both CTCON and CTCONT; both mean the register at FFFFFFD8.

## The polling program in C {#polling-program}

The program is written in C, with each register reached through a pointer to a fixed address. The program defines PBIN as `(volatile unsigned char *) 0xFFFFFFF3`, so PBIN is a pointer to one byte at FFFFFFF3, and COUNT is a pointer to a 4-byte `unsigned int`. Assigning through the pointer, as in `*PBOUT = 0x4`, is a store to that address, and reading `*PBIN` is a load. The qualifier `volatile` says that the value can change without the program writing it, for instance when a key is pressed, so the compiler must perform every read and write exactly as written, in order. The chapter on [performance tuning](/profiling-for-performance-tuning-in-c#volatile) shows what an optimizer does to a loop without it.

The heart of the program is the loop below; the full program adds the register definitions and the port setup.

```c id="reaction-loop"
    while (1) {
        while ((*PBIN & 0x2) != 0) { }      /* wait for Go */
        *PAOUT = 0x0;                       /* display 000 */
        *PBOUT = 0x4;                       /* LED off */
        *CNTM = 300000000;                  /* 3 s at 100 MHz */
        *CTCON = 0x81;                      /* timer mode, start */
        while ((*CTSTAT & 0x1) == 0) { }    /* wait for 0 */
        *PBOUT = 0x0;                       /* LED on */
        *CNTM = 0xFFFFFFFF;
        *CTCON = 0x81;                      /* start timing */
        while ((*PBIN & 0x1) != 0) { }      /* wait for Stop */
        *CTCON = 0x02;                      /* stop the counter */
        *PBOUT = 0x4;                       /* LED off */
        counter_value = *COUNT;
        total_count = 0xFFFFFFFF - counter_value;
        actual_time = total_count / 1000000;    /* hundredths */
        seconds = actual_time / 100;
        tenths = (actual_time - seconds * 100) / 10;
        hundredths = actual_time - (seconds * 100 + tenths * 10);
        *PAOUT = (seconds << 4) | tenths;
        *PBOUT = (hundredths << 4) | 0x4;
    }
```

A `while` whose body is empty, `{ }`, repeats its test for as long as the test is true; this is a **polling loop**. In the first one, with Go up, PB1 = 1 and the pins read xxxx xx1x, where x marks a bit whose value does not matter. Since 2 has only bit 1 set, the AND clears every other bit and leaves 0000 0010, which is not 0, so the loop continues. Pressing Go makes PB1 = 0, the AND gives 0, and the program moves on. The loop on PB0 waits for Stop in the same way, with the mask 1.

<details><summary>Full program</summary>

```c title="reaction_poll.c"
#define PAOUT  (volatile unsigned char *) 0xFFFFFFF1
#define PADIR  (volatile unsigned char *) 0xFFFFFFF2
#define PBIN   (volatile unsigned char *) 0xFFFFFFF3
#define PBOUT  (volatile unsigned char *) 0xFFFFFFF4
#define PBDIR  (volatile unsigned char *) 0xFFFFFFF5
#define CNTM   (volatile unsigned int *) 0xFFFFFFD0
#define COUNT  (volatile unsigned int *) 0xFFFFFFD4
#define CTCON  (volatile unsigned char *) 0xFFFFFFD8
#define CTSTAT (volatile unsigned char *) 0xFFFFFFD9

int main(void)
{
    unsigned int counter_value, total_count;
    unsigned int actual_time, seconds, tenths, hundredths;

    *PADIR = 0xFF;                  /* port A: all outputs */
    *PBDIR = 0xF4;                  /* PB7-PB4, PB2 out; PB1, PB0 in */
    *PAOUT = 0x0;                   /* display 000 */
    *PBOUT = 0x4;                   /* LED off */
    while (1) {
        while ((*PBIN & 0x2) != 0) { }      /* wait for Go */
        *PAOUT = 0x0;                       /* display 000 */
        *PBOUT = 0x4;                       /* LED off */
        *CNTM = 300000000;                  /* 3 s at 100 MHz */
        *CTCON = 0x81;                      /* timer mode, start */
        while ((*CTSTAT & 0x1) == 0) { }    /* wait for 0 */
        *PBOUT = 0x0;                       /* LED on */
        *CNTM = 0xFFFFFFFF;
        *CTCON = 0x81;                      /* start timing */
        while ((*PBIN & 0x1) != 0) { }      /* wait for Stop */
        *CTCON = 0x02;                      /* stop the counter */
        *PBOUT = 0x4;                       /* LED off */
        counter_value = *COUNT;
        total_count = 0xFFFFFFFF - counter_value;
        actual_time = total_count / 1000000;    /* hundredths */
        seconds = actual_time / 100;
        tenths = (actual_time - seconds * 100) / 10;
        hundredths = actual_time - (seconds * 100 + tenths * 10);
        *PAOUT = (seconds << 4) | tenths;
        *PBOUT = (hundredths << 4) | 0x4;
    }
}
```

</details>

The program was also run on an ordinary computer, with a small model of the ports and the timer standing in for the hardware; the model presses Go, lets the delay end, and presses Stop 1.4628 s after the LED comes on. It prints what the registers hold at each stage:

```text output-of="reaction_poll"
PADIR FF  PBDIR F4  PAOUT 00  PBOUT 04
Go:   CNTM = 300000000, CTCON = 81
LED:  on, COUNT starts at FFFFFFFF
Stop: 146280000 clocks later, COUNT = F747F1BF
PAOUT 14  PBOUT 64  display 1.46  LED off
```

![A time axis from 0 to about 4.6 s with markers at Go (0 s), LED on (3 s) and Stop (4.4628 s). The LED is off until 3 s, on until 4.4628 s, then off. COUNT, not to scale, falls from 300 000 000 at Go to 0 at 3 s, is reloaded to FFFFFFFF and falls slowly to F747F1BF at Stop. The reaction time is 1.4628 s, 146 280 000 clocks.](figures/reaction-timeline.svg)

*Figure 3. One test. COUNT falls by 100 million per second during the delay, then starts again from FFFFFFFF when the LED comes on.*

## From a count to three digits {#count-to-digits}

**Packing two digits into a byte.** PAOUT shows seconds in its high 4 bits and tenths in its low 4 bits. With seconds 1 (0000 0001), shifting left by 4 moves the 1 into the high half: 0001 0000. With tenths 4 (0000 0100), a bitwise OR sets each result bit that is 1 in either input; the two digits occupy separate halves, so the OR simply places them side by side and gives 0001 0100, which is 14 hex. For PBOUT, hundredths 6 is shifted and ORed with 4, giving 64 hex: PB2 stays 1, so the LED stays off, and the 0 written to the input pins PB1 and PB0 changes nothing.

**The trace of Figure 3.** At Stop the program reads COUNT = F747F1BF.

$$
\begin{aligned}
\text{total} &= \text{FFFFFFFF} - \text{F747F1BF}\\
&= 146\,280\,000,\\
\text{actual} &= \lfloor 146\,280\,000 / 10^6 \rfloor = 146,\\
\text{seconds} &= \lfloor 146/100 \rfloor = 1,\\
\text{tenths} &= \lfloor (146-100)/10 \rfloor = 4,\\
\text{hundredths} &= 146 - 140 = 6.
\end{aligned}
$$

PAOUT receives 14 hex and PBOUT 64 hex, and after the decoders the display shows 1.46, as the run above printed.

**Problem.** The program reads COUNT = FE93298F. How long did the person take, what goes into PAOUT and PBOUT, and what does the display show?

> [!SOLUTION] Show solution
>
> 1. The elapsed count is
>
>    $$
>    \begin{aligned}
>    &\text{FFFFFFFF} - \text{FE93298F}\\
>    &\quad = \text{016CD670 hex} = 23\,910\,000.
>    \end{aligned}
>    $$
>
> 2. At 10 ns per clock, the reaction took $23\,910\,000 \times 10\ \text{ns} = 0.2391$ s.
> 3. Integer division by one million gives 23 hundredths, so the digits are 0, 2 and 3.
> 4. PAOUT receives $(0 \ll 4) \mid 2$ = 02 hex, and PBOUT receives $(3 \ll 4) \mid 4$ = 34 hex.
> 5. The display shows 0.23. The usual mistake is 0.24: integer division discards the .91 instead of rounding, so the display never shows more than the true time.

<Quiz id="q4" />

## The interrupt version {#interrupt-version}

The polling program keeps the processor busy waiting for Go, for CTSTAT and for Stop. For a device with one job that is acceptable, but the timer can also count for the program. If CNTM is 1 000 000, COUNT reaches 0 every $10^6 \times 10\ \text{ns} = 10$ ms and is reloaded, so with its interrupt enabled the timer interrupts 100 times a second. A short routine adds 1 to a variable `ticks` at each interrupt; once the LED is on, `ticks` counts hundredths directly and no division is needed. This variant is not in the textbook; it uses the same counter bits and the interrupt mechanism of the previous sections.

Four C features are new. `ticks` is `volatile` because the routine changes it behind the main program's back; otherwise the compiler may keep it in a register, and the main loop would never see it change. The `interrupt` attribute makes GCC save every register `tick` uses and end it with `mret`. C cannot name `mtvec` and the status registers, which are not in the address space, so inline assembly (`__asm__`) inserts the CSR instructions. Last, `aligned(4)` is needed because the low two bits of `mtvec` select the vector mode.

```c id="tick-key"
volatile unsigned int ticks;            /* changed by tick() */

void __attribute__((interrupt("machine"), aligned(4))) tick(void)
{
    if (*CTSTAT & 0x1)                  /* shared IRQ: the timer? */
        ticks = ticks + 1;              /* the read cleared bit 0 */
}

    __asm__ volatile ("csrw mtvec, %0" : : "r" (tick));
    __asm__ volatile ("csrs mie, %0" : : "r" (0x800));
    __asm__ volatile ("csrsi mstatus, 8");
    while (1) {
        while ((*PBIN & 0x2) != 0) { }      /* wait for Go */
        *CNTM = 1000000;                    /* a tick every 10 ms */
        *CTCON = 0xC1;                      /* timer, interrupt, start */
        ticks = 0;
        while (ticks < 300) { }             /* 3 s */
        *PBOUT = 0x0;                       /* LED on */
        *CTCON = 0xC1;                      /* restart the 10 ms period */
        ticks = 0;
        while ((*PBIN & 0x1) != 0) { }      /* wait for Stop */
        *CTCON = 0x02;
        *PBOUT = 0x4;
        actual_time = ticks;                /* hundredths, no division */
```

The three `__asm__` lines sit in `main` before the loop. CTCON receives C1 hex, 1100 0001: timer mode, interrupt enable and start. Three seconds are 300 ticks, and the delay loop only reads the variable that the interrupts advance. When the LED comes on, the program restarts the timer before it clears `ticks`. In the other order, a tick that arrived between the two statements would be counted in the reaction time; restarting first makes the next tick a full 10 ms away. The routine checks CTSTAT bit 0, because IRQ is shared with the ports and the serial interface.

<details><summary>Full program</summary>

```c title="reaction_irq.c"
#define PAOUT  (volatile unsigned char *) 0xFFFFFFF1
#define PADIR  (volatile unsigned char *) 0xFFFFFFF2
#define PBIN   (volatile unsigned char *) 0xFFFFFFF3
#define PBOUT  (volatile unsigned char *) 0xFFFFFFF4
#define PBDIR  (volatile unsigned char *) 0xFFFFFFF5
#define CNTM   (volatile unsigned int *) 0xFFFFFFD0
#define CTCON  (volatile unsigned char *) 0xFFFFFFD8
#define CTSTAT (volatile unsigned char *) 0xFFFFFFD9

volatile unsigned int ticks;            /* changed by tick() */

void __attribute__((interrupt("machine"), aligned(4))) tick(void)
{
    if (*CTSTAT & 0x1)                  /* shared IRQ: the timer? */
        ticks = ticks + 1;              /* the read cleared bit 0 */
}

int main(void)
{
    unsigned int actual_time, seconds, tenths, hundredths;

    *PADIR = 0xFF;
    *PBDIR = 0xF4;
    *PAOUT = 0x0;
    *PBOUT = 0x4;
    __asm__ volatile ("csrw mtvec, %0" : : "r" (tick));
    __asm__ volatile ("csrs mie, %0" : : "r" (0x800));
    __asm__ volatile ("csrsi mstatus, 8");
    while (1) {
        while ((*PBIN & 0x2) != 0) { }      /* wait for Go */
        *PAOUT = 0x0;
        *PBOUT = 0x4;
        *CNTM = 1000000;                    /* a tick every 10 ms */
        *CTCON = 0xC1;                      /* timer, interrupt, start */
        ticks = 0;
        while (ticks < 300) { }             /* 3 s */
        *PBOUT = 0x0;                       /* LED on */
        *CTCON = 0xC1;                      /* restart the 10 ms period */
        ticks = 0;
        while ((*PBIN & 0x1) != 0) { }      /* wait for Stop */
        *CTCON = 0x02;
        *PBOUT = 0x4;
        actual_time = ticks;                /* hundredths, no division */
        seconds = actual_time / 100;
        tenths = (actual_time - seconds * 100) / 10;
        hundredths = actual_time - (seconds * 100 + tenths * 10);
        *PAOUT = (seconds << 4) | tenths;
        *PBOUT = (hundredths << 4) | 0x4;
    }
}
```

Run on the same model of the hardware, with the model raising IRQ at each 10 ms period, it prints:

```text output-of="reaction_irq"
Go:   CNTM = 1000000, CTCON = C1
Delay: 300 interrupts of 10 ms
LED:  on, CTCON = C1, ticks = 0
Stop: 146280000 clocks after LED on, 146 interrupts, ticks = 146
PAOUT 14  PBOUT 64  display 1.46  LED off
```

</details>

**A tick, traced in the textbook model.** The main program is polling Stop at the instruction at 1068 hex, PSR is 40, `ticks` is 146, and `tick` is at 3000. COUNT reaches 0 and sets CTSTAT bit 0. The timer's interrupt enable and PSR6 are both 1, so IRQ is accepted when the instruction finishes: IRA receives 106C, IPSR 40, PSR becomes 0 and PC 3000. The routine makes `ticks` 147, and `ReturnI` restores PC 106C and PSR 40; the main program never notices.

> [!REALRUN] On a real machine
>
> GCC 15 for RV32IMAC compiles `tick` (with `-O2`) to:
>
> ```asm
> tick:
>     addi   sp,sp,-16
>     sw     a4,12(sp)
>     sw     a5,8(sp)
>     lbu    a5,-39(zero)
>     andi   a5,a5,1
>     beq    a5,zero,.L1
>     lui    a4,%hi(ticks)
>     lw     a5,%lo(ticks)(a4)
>     addi   a5,a5,1
>     sw     a5,%lo(ticks)(a4)
> .L1:
>     lw     a4,12(sp)
>     lw     a5,8(sp)
>     addi   sp,sp,16
>     mret
> ```
>
> The routine saves only the two registers it uses, a4 and a5; an ordinary function would save neither, because they are caller-saved temporaries. It reserves 16 bytes for 8 bytes of saves to keep `sp` 16-byte aligned, and it ends with `mret`. The load `lbu a5,-39(zero)` reaches CTSTAT with no base register at all, since −39 sign-extends to FFFFFFD9.

**Problem.** Suppose acceptance, `tick` and `mret` together take 60 clock cycles per interrupt. What fraction of the processor's time goes to the interrupts, and what does the display show for a reaction of 1.4628 s?

> [!SOLUTION] Show solution
>
> 1. One interrupt every 10 ms is 100 interrupts per second.
> 2. They cost $100 \times 60 = 6000$ cycles out of 100 000 000 each second:
>
>    $$
>    \frac{6000}{10^8} = 0.006\,\%.
>    $$
>
> 3. In 1.4628 s, 146 whole ticks occur, so the display shows 1.46, the same as the polling version.
> 4. The two versions measure with different steps, 10 ns for polling and 10 ms for ticks, but both truncate to hundredths, so the display agrees.

> [!DEEPER] Going deeper: what volatile does not do
>
> `volatile` forces each access to happen, but it does not make an update indivisible. Here the main program only reads `ticks` or overwrites it with a single `sw`, and only the routine does a read-modify-write, and a 32-bit RISC-V core reads it with one `lw`, so the main program always sees a whole value. On an 8-bit microcontroller a 32-bit counter is read one byte at a time, and a tick between two byte reads can produce a value that never existed: reading the low byte first, a count that passes from 255 to 256 between the reads is seen as 511. The fix is to disable the interrupt around the read, or to read the value twice until two reads agree. A statement such as `ticks++` in the main program would be a lost-update race for the same reason. On processors with caches and reordering buffers, device registers also need memory attributes or fences, a subject for [coherence and consistency](/a-primer-on-cache-coherence-protocols).

<Quiz id="q5" />

## Sensors {#sensors}

Sensors and actuators, together called **transducers**, connect the mechanical world to a digital computer. Sensors report the state of the controlled system to the computer; actuators take its commands and move something. A car's cruise control, which holds the speed near a set value on hills, needs a speed sensor and a throttle actuator.

**Position by a potentiometer.** A robot arm's position is fixed by the angles of its shoulder, elbow and wrist, and an angle can be measured with a potentiometer: a resistor with a slider that turns with the shaft. The two parts on either side of the slider, $R_1$ and $R_2$, form a voltage divider. The same current $V_\text{in}/(R_1+R_2)$ flows through both, so

$$
V_\text{out} = \frac{R_2\, V_\text{in}}{R_1 + R_2}.
$$

An A/D (analog-to-digital) converter, [inside the chip of the previous chapter](/embedded-systems-and-microcontrollers#on-chip), turns this voltage into a number. With $V_\text{in} = 5$ V, a 10 kΩ potentiometer and $R_2 = 3$ kΩ, $V_\text{out} = 3 \times 5 / 10 = 1.5$ V. An 8-bit converter with a 5 V full scale has 256 codes, one per 19.5 mV, and $1.5/5 \times 256 = 76.8$; the converter drops the fraction and reads 76.

**Position by a coded disc.** Some sensors deliver a digital value directly. A disc on the shaft carries concentric rings with transparent and opaque sectors, and each ring has an LED on one side and a photodetector on the other, which reads 1 when light passes. Two rings give the codes 00, 01, 10 and 11, four positions of 90°. If the shaft is between 90° and 180°, the inner ring is opaque there and the outer one transparent, so the code is 01. With 8 rings the disc has 256 positions of about 1.4° each, and no A/D converter is needed.

![Top: a potentiometer drawn as R1 = 7 kilohm above R2 = 3 kilohm between Vin = 5 V and ground; the slider gives Vout = 3 × 5 / (7 + 3) = 1.5 V, which an 8-bit A/D converter with 5 V full scale reads as 76. Bottom: a disc with an inner and an outer ring in quarters. Dark sectors are opaque and read 0, clear ones read 1, and the inner ring gives the high bit, so the quarters read 00, 01, 10, 11 counterclockwise from 0 degrees. Detectors at 135 degrees read 01. Two rings give 4 positions of 90 degrees; 8 rings give 256 positions of about 1.4 degrees.](figures/sensors.svg)

*Figure 4. Two position sensors. The divider needs an A/D converter; the coded disc gives the bits directly.*

> [!DEEPER] Going deeper: why real coded discs use Gray code
>
> Between 90° and 180° the binary disc reads 01, and between 180° and 270° it reads 10, so both bits change at the boundary. Two detectors never switch at exactly the same angle, and near 180° the disc can briefly read 00 or 11, positions far away. Real encoders therefore use a **Gray code**, in which neighbouring positions differ in one bit: 00, 01, 11, 10. Near a boundary the reading is then one of the two neighbouring positions, and software converts Gray to binary with a few XORs.

**Temperature and pressure.** A conductor's resistance changes with temperature, strongly in some materials; making $R_2$ of the divider from such a material turns $V_\text{out}$ into a temperature reading. Other sensors use a capacitor whose dielectric, the insulator between its plates, changes with temperature, or ceramic materials. Pressure is measured with a **strain gauge**, a resistor on a flexible film whose resistance changes when the film stretches. In a tire sensor the gauge sits on a diaphragm, a thin flexible sheet closing a small cylinder; the pressure stretches it, and a divider-like circuit measures the change.

**Speed.** A tachometer is a small generator on the shaft whose voltage is proportional to the speed. A toothed disc instead gives one pulse per tooth, and the computer either counts pulses in a fixed time, with the counter in counter mode, or measures the time between pulses, in timer mode.

**Problem.** A disc with 60 teeth is read twice. First, the counter counts 1500 pulses in 0.5 s. Later, the timer counts 25 000 clocks of 10 ns between two pulses. What is the speed in revolutions per minute (rpm) each time?

> [!SOLUTION] Show solution
>
> 1. Counting: $1500 / 0.5 = 3000$ pulses per second, and $3000/60 = 50$ revolutions per second, which is 3000 rpm.
> 2. Timing: $25\,000 \times 10\ \text{ns} = 0.25$ ms per tooth, so one revolution takes $60 \times 0.25 = 15$ ms.
> 3. $1 / 15\ \text{ms} \approx 66.7$ revolutions per second, which is exactly 4000 rpm.
> 4. Each method is off by up to one unit of what it counts: one pulse in 1500 (0.067 %) when counting, one clock in 25 000 (0.004 %) when timing. Timing between pulses is the more precise method at low speeds, where few pulses fall in the window; counting wins at high speeds, where the gap between pulses holds few clocks.

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [Decimal digits and Gray code](arkitek:lesson/num5-bcdgray) covers BCD and a Gray code, where neighbouring values differ in one bit.
> - [Back from Gray code](arkitek:exercise/num5-x-ungray) asks which position a Gray-coded sensor reading means.

## Actuators: solenoids and stepper motors {#actuators}

An actuator moves a mechanical part on command. A **solenoid** is a coil wound on a cylinder with an iron armature inside, held half-way in by a spring. Current in the coil makes a magnetic field that pulls the armature in; when the current stops, the spring pushes it back. The movement can open a water valve or close the switch of a motor.

A motor paired with a sensor runs until the computer, checking the sensor repeatedly, sees the desired position; an autofocus camera stops its lens motor at the sharpest focus. A **stepper motor** turns by a fixed small angle for each pulse it receives, so it reaches a precise position without a sensor, which suits a robot arm.

The pulses can come from the counter/timer. In timer mode the Timer_out pin flips every time COUNT reaches 0. Counting from the reload value $N$ down to 0 takes $N$ clocks, so the pin is high for $N$ clocks and low for $N$ clocks, a [square wave](/embedded-systems-and-microcontrollers#counter-timer) of period $2NT$, and each period gives the motor one pulse.

**Problem.** A stepper motor turns 1.8° per step. A joint must turn by 54°, with pulses at 100 per second from Timer_out. How many pulses are needed, how long does the move take, and what goes into CNTM?

> [!SOLUTION] Show solution
>
> 1. Pulses: $54 / 1.8 = 30$.
> 2. Time: 30 pulses at 100 per second take 0.3 s.
> 3. The period is 10 ms, and $2 \times \text{CNTM} \times 10\ \text{ns} = 10$ ms, so
>
>    $$
>    \text{CNTM} = \frac{10\ \text{ms}}{2 \times 10\ \text{ns}} = 500\,000.
>    $$
>
> 4. The trap is 1 000 000: the factor 2 is there because one period of a square wave has two halves.

## On-off control and the thermostat band {#thermostat}

A home heating system is the first control example. The thermostat contains a temperature sensor, an on-off circuit for the furnace, a timer, and keys and a display for the settings. The sensor's voltage goes to the chip's A/D converter, and the furnace switch is a solenoid.

The user sets a desired temperature $T$, and the room may drift by $\Delta T$ above or below it. The program samples the sensor: below $T - \Delta T$ it switches the furnace on, above $T + \Delta T$ it switches it off, and inside the band it changes nothing. Without the band, the furnace would switch on and off at every small fluctuation around $T$. This deliberate gap between the on and off thresholds is called **hysteresis**.

```c title="thermostat.c"
#include <stdio.h>

int main(void)
{
    double T = 21.0, dT = 1.0;              /* set point, half band */
    double x[] = {21.4, 20.3, 19.8, 20.6, 21.7, 22.2};
    int on = 0;                             /* furnace starts off */

    for (int i = 0; i < 6; i++) {
        if (x[i] < T - dT)
            on = 1;                         /* too cold: on */
        else if (x[i] > T + dT)
            on = 0;                         /* too warm: off */
        /* inside the band: keep the old state */
        printf("%.1f  furnace %s\n", x[i], on ? "on" : "off");
    }
    return 0;
}
```

With $T = 21$ and $\Delta T = 1$, the furnace switches on below 20 and off above 22, and it starts off:

```text output-of="thermostat"
21.4  furnace off
20.3  furnace off
19.8  furnace on
20.6  furnace on
21.7  furnace on
22.2  furnace off
```

The readings 20.3 and 20.6 both lie inside the band, yet the furnace is off at the first and on at the second. Inside the band the decision depends on the previous state, which is why the program keeps `on` from one sample to the next.

![Six temperature samples, 21.4, 20.3, 19.8, 20.6, 21.7 and 22.2, over a shaded band from 20 to 22 with a dashed line at 21. Below, the furnace state for each: off, off, on, on, on, off.](figures/thermostat.svg)

*Figure 5. On-off control with a band. The furnace changes state only when a sample leaves the band.*

**Cruise control** is the second example. It needs a speed sensor, a throttle actuator that increases or decreases the fuel going into the engine, and the driver's pushbuttons. The throttle position varies continuously, so on-off control does not fit. The computer measures the speed and computes the error, set speed minus measured speed, and adjusts the throttle a little according to the error to keep it near 0. With a set speed of 80, measured 77 gives +3 and the throttle opens slightly; 83 gives −3 and it closes. Designing such control algorithms is the subject of control theory.

<Quiz id="q7" />

## Microcontroller families {#families}

Microcontrollers are usually grouped by the width of the data their processor core handles at once, its registers and ALU; some also have an external data bus narrower than the core.

- **4-bit** chips are the simplest and cheapest.
- **8-bit** chips, such as the Intel 8051 and the Freescale 68HC11, are cheap and adequate for most applications.
- Some chips are **32-bit inside with a 16-bit data bus**, such as Freescale's 68K and ColdFire families.
- The most powerful are fully **32-bit**, such as the chips built around ARM cores.

A microwave oven's light work suits a simple 8-bit chip; a digital camera needs a powerful 32-bit one.

**Intel 8051.** Introduced around 1980, the 8051 is an 8-bit machine with its own instruction set, the successor of Intel's 8048. The chip holds 4 KB of ROM for the program, only 128 bytes of RAM for data, four 8-bit ports, a [UART](/embedded-systems-and-microcontrollers#serial-interface) (universal asynchronous receiver-transmitter, a serial interface) and two 16-bit timers. The 8751 is the same chip with EPROM in place of ROM, so it can be reprogrammed. The 8052 has 8 KB of ROM, 256 bytes of RAM and a third timer, and the 8752 is its EPROM version. Other companies make chips fully compatible with the 8051.

**Freescale.** Motorola was a major microprocessor maker in the 1980s; its semiconductor business became Freescale, now part of NXP. The 68HC11 is an 8-bit chip that runs an extended version of the 6800 processor's instruction set and has five ports, two serial interfaces and timers. The 68K family has a 32-bit 68000 core, but its external data bus is only 16 bits wide, which saves pins. ColdFire keeps a simplified version of the 68000 instruction set in a pipelined design, and is faster. At the top sits PowerPC, Freescale's high-end 32-bit RISC architecture.

**Problem.** A 68K-style chip reads 1000 words of 32 bits from external memory over its 16-bit data bus. How many bus transfers does it make?

> [!SOLUTION] Show solution
>
> 1. Each 32-bit word arrives in two 16-bit halves, one bus transfer each.
> 2. Transfers: $1000 \times 32 / 16 = 2000$.
> 3. A 32-bit bus would need only 1000 transfers. The 16-bit bus saves 16 pins and their wiring at the cost of twice the transfers.

**ARM and Thumb.** ARM, designed as the core of a system on a chip, gives computing power at low cost and low power. Every basic ARM instruction is 32 bits long. The **Thumb** instructions are 16 bits long; they form a subset of the ARM instructions and reach fewer registers. The program sits in memory as Thumb instructions, and each one passes through a Thumb decompressor that expands it into the equivalent 32-bit ARM instruction for the ARM core to execute. The gain is that the program needs much less memory.

**Problem.** A program has 1200 ARM instructions, and the chip has 4096 bytes of program memory. For this program, Thumb code is 30 percent smaller. Does each version fit?

> [!SOLUTION] Show solution
>
> 1. ARM: $1200 \times 4 = 4800$ bytes, more than 4096, so it does not fit.
> 2. Thumb is not $1200 \times 2 = 2400$ bytes: the smaller instruction set and register set make some jobs take several Thumb instructions.
> 3. With the 30 percent saving, $4800 \times 0.7 = 3360$ bytes, which is 1680 Thumb instructions, and 3360 is less than 4096, so it fits.
> 4. Note that $1680 / 1200 = 1.4$: the code is smaller, but the program has 40 percent more instructions.

> [!DEEPER] Going deeper: compressed instructions elsewhere, and when Thumb is faster
>
> The same trade appears in other instruction sets. MIPS added MIPS16e, a 16-bit encoding of common instructions. RISC-V's C extension defines 16-bit forms of frequent instructions that expand to ordinary 32-bit ones, and it mixes them freely with 32-bit instructions with no mode switch; nine of the fourteen instructions of the compiled `tick` above are such 16-bit forms. Later ARM cores adopted Thumb-2, which mixes 16- and 32-bit instructions in the same way, and the Cortex-M microcontroller cores execute only Thumb-2. Thumb can also be faster: on a chip with 16-bit program memory, each ARM instruction needs two fetches, so fetching the 1200 ARM instructions once takes 2400 fetches against 1680 for the Thumb version.

<Quiz id="q8" />

## A last exercise: catching a cheater {#cheater}

The polling program reads Stop only after the LED comes on. A player who holds Stop down before the light appears gets an impossible time of 0.00. Change the program so that it notices this and shows a fault instead.

> [!SOLUTION] Show solution
>
> 1. During the 3 s delay, poll both CTSTAT bit 0 and PB0. Replace the wait on CTSTAT by a loop that exits when either the count reaches 0 or `(*PBIN & 0x1) == 0`.
> 2. If PB0 is 0 when the loop ends, Stop was pressed early: stop the counter, leave the LED off, and write a code the decoders cannot show as a digit, for example 1111 in every digit, which a typical decoder displays as blank.
> 3. Key bounce, a few milliseconds of on-off chatter when a key closes, does not disturb these loops, which act on the first 0 they see. It matters for keys that raise interrupts, as the [chapter on interface circuits](/interface-circuits-and-exceptions#keyboard) explains.
> 4. A determined player can still anticipate the light, since the delay is always 3 s. A random delay, taken from a free-running count when Go is pressed, removes that rhythm.

The next chapter, [Embedded design issues and FPGA-based systems](/embedded-design-and-fpgas#design-issues), looks at the trade-offs in designing such a device and at building one on a programmable chip.

## Sources {#sources}

- The register model of the simple microcontroller, the three small programs, the reaction timer and its polling program, the sensors, actuators, control examples and microcontroller families follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th ed., McGraw-Hill, 2012, Chapter 10.
- RISC-V machine-mode interrupts follow *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, and the `interrupt` attribute follows the GCC manual, "RISC-V Function Attributes".
