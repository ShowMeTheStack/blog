---
title: "Embedded Systems and a Simple Microcontroller"
slug: "embedded-systems-and-microcontrollers"
date: "2026-12-13"
updated: "2026-12-13"
description: "What makes a computer embedded, seen through a microwave oven, a digital camera and home telemetry, and what a microcontroller puts on one chip. Then a simple microcontroller in detail: its parallel ports, serial interface, counter/timer and interrupt control, register by register."
tags: [computer-architecture, embedded-systems, microcontroller, parallel-port, uart, counter-timer, a-d-conversion, interrupts, memory-mapped-io]
series: "Computer Organization and Architecture"
series_order: 51
teaches: [embedded-vs-general-purpose, example-systems-oven-camera-telemetry, microcontroller-block-diagram, parallel-ports, serial-interface-registers, counter-timer, a-d-and-d-a, interrupt-control]
mentions: [functional-units, polling, interrupts, vectored-interrupts, memory-mapped-vs-port-mapped-io, device-interface-registers, status-flag-circuit, input-interface-circuit, handshake-state-machine, address-decoding, serial-interface-double-buffering, asynchronous-start-stop-format, receiver-sampling-16x, usb-tree-and-addressing, flash-memory, rom-prom-eprom-eeprom, risc-vs-cisc, cisc-pipelines-micro-ops, interrupt-enable-levels, nested-interrupts-and-stack, polling-vs-vectored-identification, processor-control-registers, sign-and-zero-extension, tri-state-bus-driving, clocking-and-flipflops, bcd-and-7-segment, timer-programming, sensors-and-actuators, memory-mapped-port-programming-in-c, polling-vs-interrupt-programs, 8051-freescale-arm-thumb, embedded-design-tradeoffs]
prerequisites: [memory-and-io-around-the-processor, interface-circuits-and-exceptions, serial-interfaces-and-usb, arbitration-and-interrupts]
merged_from: []
---

Most processors are not in anything we would call a computer. They run washing machines, cameras, cars and toys, each doing one job for its whole life. This chapter looks at three such systems to see what they ask of the hardware, then takes apart a simple microcontroller down to the bits of its registers.

**Prerequisites:** [memory and I/O around the processor](/memory-and-io-around-the-processor) (interface registers, polling, interrupts, memory-mapped I/O), [I/O interface circuits](/interface-circuits-and-exceptions), [serial interfaces](/serial-interfaces-and-usb) and [interrupts in depth](/arbitration-and-interrupts). Card sizes use powers of 10, as card makers do: 1 MB is $10^6$ bytes and 1 GB is $10^9$ bytes.

## What an embedded system is {#embedded-systems}

An **embedded system** is a physical system that uses a computer to control one specific function. The user thinks of the product (an oven, a camera) rather than the computer inside it.

Its software works closely with the hardware. It is a **reactive system**: which routine runs, and when, is decided by events outside the processor, such as a switch closing or new data arriving at an input port. The processor learns about those events in the two ways we already know, by [polling](/memory-and-io-around-the-processor#polling) a status flag or by taking an [interrupt](/memory-and-io-around-the-processor#interrupts).

Such systems must be cheap and reliable, and often small and frugal with power. All four goals are served by putting the processor, a little memory, the I/O interfaces and timer circuits on a single chip. That chip is a **microcontroller**.

Inside, an embedded computer has the same [functional units](/introduction-to-computer-organization-and-architecture#functional-units) as any other: processor, memory, input and output. What changes is the job and the constraints.

| | General-purpose computer | Embedded system |
|---|---|---|
| Programs | many, chosen by the user | one fixed task |
| Where the software lives | disk or SSD | ROM or Flash on the chip |
| I/O devices | keyboard, screen, network | switches, motors, sensors |
| Main demand | speed | cost, reliability, size, power |

Three textbook examples make these differences concrete: a microwave oven, a digital camera and home telemetry.

## A microwave oven {#microwave-oven}

A microwave oven heats food with microwaves from a **magnetron** power unit. A conventional magnetron runs only at full power, so a lower power level is obtained by switching it on and off for controlled intervals. The share of each period during which it is on is its **duty cycle**, and the average power is the full power times the duty cycle. Choosing the power level and the total time gives the cooking options:

- The user sets a power level and a cooking time.
- The user sets a sequence of cooking steps.
- Automatic cooking: the user gives the type of food (meat, vegetables, popcorn) and its weight, and the controller works out power and time.
- Automatic defrosting: the user gives only the weight.

**Problem.** A magnetron delivers 1000 W when on. The controller repeats an on/off period of 20 s, and the user chooses 60% power for 5 minutes. How long is the magnetron on and off in each period, what average power does the food receive, and how long is the magnetron on in total?

> [!SOLUTION] Show solution
>
> 1. The on time is 60% of the period, and the rest of the period is off time:
>
>    $$
>    \begin{aligned}
>    t_\text{on} &= 0.6 \times 20 = 12\ \text{s},\\
>    t_\text{off} &= 20 - 12 = 8\ \text{s}.
>    \end{aligned}
>    $$
>
> 2. The average power is the full power times the duty cycle:
>
>    $$
>    \bar P = 1000 \times \frac{12}{20} = 600\ \text{W}.
>    $$
>
> 3. Five minutes are 300 s, which is $300 / 20 = 15$ periods, so the magnetron is on for $15 \times 12 = 180$ s in total.
>
> 4. At 30% the same period would give 6 s on, 14 s off and 300 W on average. The microcontroller produces this switching signal itself. Inverter ovens instead vary the magnetron's power continuously.

A display shows the time of day, counts down the remaining cooking time and shows messages. A beep sounds when cooking ends. There is an exhaust fan and a light, and a **door interlock** turns the magnetron off the moment the door opens.

For input there is a keypad with the digits 0 to 9 and eight function keys: Reset, Start, Stop, Power Level, Auto Defrost, Auto Cooking, Clock Set and Fan Control. For output there is a liquid-crystal display whose digits are each made of seven bars called **segments**, and a speaker. One microcontroller can run all of it (Figure 1).

![A processor, a ROM labelled program and tables, and a RAM labelled clock and settings sit on an interconnection network together with an input interface and an output interface. The keypad of 18 keys and the door switch feed the input interface. The output interface drives the magnetron, the fan, the light, the speaker and a 4-digit display.](figures/oven.svg)

*Figure 1. A microcontroller for a microwave oven.*

The processor is simple. The small program lives in nonvolatile ROM so that it survives power cuts, and a small RAM holds computed values and the user's data. What never changes and must survive a power cut goes in ROM; what changes while the oven runs goes in RAM:

| Item | Changes while the oven runs? | Kept in |
|---|---|---|
| The program | no | ROM |
| Time-of-day clock | every second | RAM |
| Power level and time typed by the user | at each use | RAM |
| Remaining cooking time | every second | RAM |
| Power and time for each food and weight (auto cooking) | no | ROM, as a fixed table |

The last row is one reasonable design; a formula would also do.

<Quiz id="q1" />

## Parallel ports and the oven's I/O lines {#oven-io}

The oven's microcontroller needs plenty of I/O, and **parallel ports** provide it. As in the [input interface](/interface-circuits-and-exceptions#input-circuit), a port is an 8-bit register with an address whose bits are wired to pins of the chip, so one read or write handles eight lines.

Take an input port with key $i$ wired to bit $i$. If key 3 is pressed, its pin is at 1, a read of the port returns 0000 1000, and the program knows that key 3 is down.

For output, consider one digit of the display. Its seven segments are named a to g, and a segment lights when its line is at 1. Figure 2 wires segments a to g to bits 6 to 0 of an output port. Writing 0011 0011 lights b, c, f and g, which shows the digit 4. One digit needs seven lines, so four digits need 28.

![Left, a digit made of seven bars: a at the top, b upper right, c lower right, d at the bottom, e lower left, f upper left and g in the middle; b, c, f and g are lit. Right, the output port: bit 7 is unused, bits 6 to 0 drive segments a to g, and the values 0 0 1 1 0 0 1 1 make 0x33, which shows the digit 4.](figures/seven-segment.svg)

*Figure 2. A seven-segment digit on an output port. The byte 0x33 shows a 4.*

A **serial port** sends the same eight bits one after another on a single line. It needs fewer pins but is slower, which suits a link or USB; keys and lamps go on parallel ports.

**Problem.** Wire the oven in the simplest way, with one line per key and one line per display segment, for a display of 4 digits. How many input and output lines are needed, and how many 8-bit ports?

> [!SOLUTION] Show solution
>
> 1. Inputs: 10 digit keys and 8 function keys make 18 keys, and the door switch adds one line:
>
>    $$
>    10 + 8 + 1 = 19 \text{ input lines.}
>    $$
>
> 2. Outputs: the magnetron, fan, light and speaker take one line each, and the display takes $4 \times 7 = 28$:
>
>    $$
>    4 + 28 = 32 \text{ output lines.}
>    $$
>
> 3. Ports have 8 bits. $19 / 8 \approx 2.4$, so the inputs need 3 ports with 5 bits unused; the outputs need exactly $32/8 = 4$ ports.
>
> 4. In total 7 ports and 51 lines, for a program that is very simple. This is why the oven's microcontroller is judged first by its I/O.

> [!DEEPER] Going deeper: fewer lines by scanning
> Real products rarely spend one pin per key or per segment. Keys are wired as a **matrix**: 18 keys fit a grid of 3 rows and 6 columns, so 9 lines suffice, and the program drives one row at a time and reads which column answers. A multi-digit display is **multiplexed**: the 7 segment lines are shared by all digits, and 4 more lines select which digit is lit, switching digits faster than the eye can follow. The oven then needs $9 + 1 + 4 + 11 = 25$ lines (keys, door, four on/off outputs, display), which fit in 4 ports. The price is software that scans continuously, which is exactly the kind of periodic job a timer interrupt drives. Encoding digits for the display and scanning are programming tasks for the [next chapter](/programming-microcontrollers#reaction-timer).

<Quiz id="q2" />

## A digital camera {#digital-camera}

A digital camera is a far more sophisticated embedded system. Light passes through the lens onto an array of **optical sensors**, A/D (analog-to-digital) conversion turns their outputs into numbers, and a processor and system controller work on the data. User switches give commands; the controller drives a focusing motor and the flash. Images go to image storage, an LCD screen shows them, and a computer interface sends them to a PC.

Each sensor converts light into electrical charge: the brighter the light, the more charge. Early cameras used **charge-coupled devices (CCD)**, which later improved greatly; newer sensors use CMOS (complementary metal-oxide-semiconductor) technology. Each element yields the charge of one **pixel**, one point of the picture, and the pixel count sets the picture's quality. A/D circuits turn the analog charge into bits for the colour and intensity of each pixel, and from then on the image is ordinary data.

The processor converts the raw data into standard formats: **TIFF** (Tagged Image File Format) is uncompressed and **JPEG** (Joint Photographic Experts Group) is compressed. Images are kept in a large store, usually a [Flash](/memory-systems-and-cache-basics#flash) card; the LCD lets the user decide whether to keep one, and a standard interface, usually [USB](/serial-interfaces-and-usb#usb), carries them to a computer or printer.

Processing every pixel needs a far more powerful processor than the oven's, yet on battery power; typically the processor draws less than the display and the flash.

**Problem.** A sensor has $4000 \times 3000$ pixels with 3 bytes per pixel, and the card holds 32 GB. Ignoring file headers, how many uncompressed TIFF images fit? How many JPEG images at 10:1 compression? How many JPEG images if the camera is set to $3000 \times 2000$ pixels?

> [!SOLUTION] Show solution
>
> 1. Pixels per image and bytes per TIFF image:
>
>    $$
>    \begin{aligned}
>    4000 \times 3000 &= 12 \times 10^6 \text{ pixels},\\
>    12 \times 10^6 \times 3 &= 36 \text{ MB}.
>    \end{aligned}
>    $$
>
> 2. The card holds 32 000 MB, and $32\,000 / 36 \approx 888.9$. Half an image cannot be stored, so 888 TIFF images fit.
>
> 3. At 10:1 a JPEG image is 3.6 MB, and $\lfloor 32\,000 / 3.6 \rfloor = 8888$ images fit.
>
> 4. At $3000 \times 2000$ pixels the JPEG image is $3000 \times 2000 \times 3 / 10 = 1.8$ MB, and 17 777 images fit.
>
> 5. The number of images depends on the size of the store, the pixels per image and the compression, exactly the three knobs used here.

**Problem.** Compare the work of the camera and the oven. Suppose the camera performs 100 operations per pixel on 12-million-pixel images and takes 3 images per second, while the oven needs about 10 000 operations per second. (These are round numbers chosen for the comparison.)

> [!SOLUTION] Show solution
>
> 1. One image needs $12 \times 10^6 \times 100 = 1200 \times 10^6$ operations.
>
> 2. Three images per second need $3600 \times 10^6$ operations per second.
>
> 3. The ratio to the oven is
>
>    $$
>    \frac{3600 \times 10^6}{10\,000} = 360\,000.
>    $$
>
> 4. A simple processor with a small ROM and RAM suits the oven. The camera needs a powerful processor that also saves battery.

<Quiz id="q3" />

## Home telemetry {#telemetry}

Washers, dryers, dishwashers, cooking ranges, furnaces and air conditioners contain microcontrollers, and a display telephone contains an embedded processor that can give remote access to them. By calling home, the owner can talk to the security system, set the furnace or air conditioner, or set the start time, cooking time and temperature for food already in the oven. Utility meters can be read remotely. All this needs only a link, wired or wireless, from each device's microcontroller to the telephone's microprocessor. Observing and controlling equipment by signals from a remote place is called **telemetry**.

One exchange step by step: food is in the oven, and at noon the owner asks from the office for cooking to start at 6 pm, for 40 minutes, at 180 °C.

1. The call reaches the telephone at home, and its microprocessor reads the request.
2. It sends the three values (6 pm, 40 minutes, 180 °C) over the link to the oven.
3. The oven's microcontroller stores them in its RAM and keeps watching its clock.
4. It sends a reply back, so the owner gets a confirmation. At 6 pm the oven starts by itself.

Side by side, the three examples ask for [very different things](/embedded-design-and-fpgas#design-issues):

| | Oven | Camera | Telemetry device |
|---|---|---|---|
| Processing | simple | heavy signal processing | simple |
| Memory | small ROM and RAM | large image store | small ROM and RAM |
| Key I/O | many parallel lines | A/D, USB, motor control | a link to the telephone |
| Power | mains | battery | either |

A microcontroller family must be versatile enough to serve all of them.

## What a microcontroller chip contains {#on-chip}

A typical microcontroller has a processor core at its centre and, on the same chip, internal memory, parallel I/O ports wired to pins, serial I/O ports, a counter/timer, and A/D and D/A conversion circuits. External memory can be added when the application needs it. One chip is a complete computer control system.

**The processor core** is often a basic version of a commercial microprocessor. A popular architecture is the sensible choice: computer-aided design (CAD) tools exist for it, good examples of its use are available, and much experience with it exists, so new products are designed faster. A new core would first need its own tools and experience.

**Memory.** The chip carries enough memory for small applications; larger ones add external memory. RAM holds data that changes during computation, and read-only memory holds the software, since there is usually no disk. To be cost-effective in low-volume applications this ROM must be **field programmable**, and the popular choices are EEPROM and [Flash](/memory-systems-and-cache-basics#flash). An EEPROM (electrically erasable PROM, from the [ROM family](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#rom)) can be erased and rewritten inside the circuit. A maker of a few hundred ovens can write the program into the chip, and change it later, without ordering a custom chip.

**I/O ports.** Several parallel and serial ports make standard connections easy.

**The counter/timer.** Many applications must produce control signals at programmable intervals, like the oven's 12 s on and 8 s off. A timer is a circuit that counts clock pulses, so a count of $n$ pulses of a clock with period $T$ measures a time $nT$. Because it counts pulses, the same circuit can also count events: pulses from a moving mechanical arm or from a rotating shaft.

**Problem.** A timer counts a 1 MHz clock. How many pulses make 12 s, and how many bits must the counter have? Separately, a shaft gives 4 pulses per revolution and the counter sees 120 pulses in one second. How fast does the shaft turn?

> [!SOLUTION] Show solution
>
> 1. 12 s at $10^6$ pulses per second is $12 \times 10^6$ pulses.
>
> 2. An $n$-bit counter holds at most $2^n - 1$, since 0 is also one of its values. For 16 bits that is 65 535, far too small. For 23 bits it is 8 388 607, still too small, and for 24 bits it is 16 777 215, which is enough. The counter needs at least 24 bits.
>
> 3. The shaft turns $120 / 4 = 30$ times per second, which is $30 \times 60 = 1800$ revolutions per minute.

**A/D and D/A conversion.** A temperature sensor produces a voltage, an **A/D converter** turns it into bits, the processor decides, and a **D/A converter** turns a number back into a voltage that might set a fan's speed. On-chip converters save separate converter chips. The camera's A/D block does the same job much faster.

An $n$-bit converter distinguishes $2^n$ levels: 256 for 8 bits and 1024 for 10 bits. With a reference voltage $V_\text{ref}$ covering the input range, one step is

$$
\Delta = \frac{V_\text{ref}}{2^n}.
$$

A 10-bit converter with a 3.3 V reference has steps of 3.22 mV. An input of 0.25 V gives the code $\lfloor 0.25 / \Delta \rfloor = 77$ if the converter truncates, and 77 steps stand for 248.1 mV, so the conversion loses up to one step. In the other direction, an 8-bit D/A converter with a 5 V reference turns the code 128 into 2.5 V. Sensors and actuators themselves are the subject of the [next chapter](/programming-microcontrollers#sensors).

**Families.** Among the classic [microcontroller families](/programming-microcontrollers#families), Freescale's 68HC11 and its 68K and ColdFire families have CISC-style cores, and so do Intel's 8051 and MCS-96. ARM microcontrollers have a RISC-style core. (The [RISC and CISC](/demystifying-instruction-set-architecture#risc-vs-cisc) distinction, and how a CISC core such as ColdFire is [pipelined](/superscalar-operation#cisc), were covered earlier.) For understanding embedded systems, the kind of core matters less than how the whole system is built.

One reading of the three examples in terms of these blocks:

| Block | Oven | Camera | Furnace on a telephone link |
|---|---|---|---|
| Internal memory | yes | yes | yes |
| External memory | no | image store | no |
| Parallel ports | keys, outputs | switches, flash | burner on/off |
| Serial port | no | USB | the link |
| Counter/timer | on/off periods | yes | yes |
| A/D, D/A | no | A/D for the sensor | A/D for temperature, D/A for fan speed |

<Quiz id="q4" />

## A simple microcontroller {#simple-microcontroller}

The textbook builds a deliberately simple microcontroller to show how these blocks look to a program (Figure 3). A processor core and internal memory sit on a processor bus, which also leaves the chip on pins for external memory. A parallel interface offers two 8-bit ports, A and B. A serial interface has one receive line and one transmit line. A 32-bit counter/timer can raise interrupts, count external pulses and generate a **square wave**, a signal that is repeatedly 1 for some time and then 0 for the same time.

![A processor core with interrupt inputs IRQ and XRQ and an internal memory sit on a processor bus that also leaves the chip on pins for external memory. Three interfaces hang off the bus: the parallel interface with ports A and B at 0xFFFFFFF0 to F7 and pins PA7 to PA0, CAIN, CAOUT, PB7 to PB0, CBIN and CBOUT; the serial interface at 0xFFFFFFE0 to E7 with Receive data and Transmit data pins; and the counter/timer at 0xFFFFFFD0 to D9 with Counter_in and Timer_out pins.](figures/microcontroller.svg)

*Figure 3. The simple microcontroller and the addresses of its interface registers.*

All the interface registers sit at the very top of the 32-bit address space, so this is [memory-mapped I/O](/memory-and-io-around-the-processor#mmio-vs-pmio): the program reads and writes them with ordinary Load and Store instructions. On a 32-bit RISC-V core this placement has a pleasant side effect. A load or store adds a [sign-extended](/numbers-in-a-computer) 12-bit offset to a base register, and register x0 is always 0, so a negative offset reaches the top 2 KB of the address space in one instruction with no base register to set up:

```asm title="mmio.s"
    li   t0, 0x0F
    sb   t0, -14(zero)    # PADIR at 0xFFFFFFF2: PA3..PA0 become outputs
    lbu  t1, -16(zero)    # t1 = PAIN, the byte at 0xFFFFFFF0
    andi t1, t1, 0xF0     # keep the input pins PA7..PA4
```

The offset $-16$ sits in the 12-bit field as 0xFF0 and is sign-extended to 0xFFFFFFF0, and adding it to 0 gives that address modulo $2^{32}$. Zero extension would give 0x00000FF0 instead.

<ArkitekReplay input="verify/arkitek/offset-extend.json" label="Replay the sign extension in Arkitek" />

A C program reaches the same registers through `volatile` pointers, so that the compiler keeps every access; writing such programs is the topic of the [next chapter](/programming-microcontrollers#polling-program).

Why make every pin flexible? In the oven of Figure 1, the door sensor and each key give one input bit. The magnetron, fan and light each need one on/off line, the speaker one line carrying a square wave at the tone's frequency, and only the display needs several bits in parallel. To keep outside circuitry to a minimum, each pin must be usable as an input or as an output.

> [!ARKITEK] Practice in Arkitek
> - [Making numbers wider](arkitek:lesson/num5-extend) widens a negative byte both ways and shows how `lb` and `lbu` choose.
> - [lb against lbu](arkitek:exercise/num5-x-ext-9c) asks what each kind of byte load leaves in a register.

## The parallel interface {#parallel-interface}

Figure 4 shows the circuit behind one pin, $\text{PA}_i$, of port A; $\text{D}_i$ is the matching data line of the processor bus. A flip-flop stores one bit. A **tri-state buffer** acts as a switch: when enabled it passes its input on, and when disabled it is cut off from the line.

![The data line Di of the bus is on the left and the pin PAi on the right. The direction flip-flop is loaded from Di by Write_DIR and enables the output buffer: 1 makes the pin an output, 0 an input. The output data flip-flop is loaded from Di by Write_Port and drives the pin through that buffer. A second buffer, enabled by Read_Port, copies the pin back onto Di.](figures/port-pin.svg)

*Figure 4. One pin of port A with its data direction flip-flop.*

- The **data direction flip-flop** is loaded from $\text{D}_i$ by Write_DIR, a pulse produced when the processor writes the register PADIR.
- The **output data flip-flop** is loaded by Write_Port when the processor writes PAOUT. Its output goes to the pin through a buffer that the direction flip-flop turns on or off.
- The read buffer puts the pin's value on $\text{D}_i$ when Read_Port is asserted, that is, when the processor reads PAIN.

With 0 in the direction flip-flop the output buffer is off and the pin is an input driven by the device. With 1 the pin is an output carrying the value last written into the output flip-flop, and since PAIN reads the pin itself, reading an output pin returns the level the chip drives. Inputs are read straight from the pin; the interface can instead latch them in a register, as in the [keyboard interface](/interface-circuits-and-exceptions#input-circuit), and a control bit chooses.

The whole parallel interface has eight registers at consecutive byte addresses:

| Address | Register | Purpose |
|---|---|---|
| 0xFFFFFFF0 | PAIN | port A input |
| 0xFFFFFFF1 | PAOUT | port A output |
| 0xFFFFFFF2 | PADIR | port A direction |
| 0xFFFFFFF3 | PBIN | port B input |
| 0xFFFFFFF4 | PBOUT | port B output |
| 0xFFFFFFF5 | PBDIR | port B direction |
| 0xFFFFFFF6 | PSTAT | status |
| 0xFFFFFFF7 | PCONT | control |

A direction register holds one bit per pin, 0 for input and 1 for output. Writing 0x0F (0000 1111) into PADIR makes PA3 to PA0 outputs and PA7 to PA4 inputs. The program below models the port: each pin follows PAOUT where the direction bit is 1 and the device where it is 0.

```c title="pin.c"
#include <stdio.h>

/* Port A of the simple microcontroller, modelled one bit per pin.
   A 1 in PADIR makes a pin an output driven by PAOUT; a 0 leaves
   the pin to the device outside. Reading PAIN reads the pins. */
static unsigned char pins(unsigned char dir, unsigned char out,
                          unsigned char device)
{
    return (unsigned char)((out & dir) | (device & ~dir));
}

int main(void)
{
    unsigned char padir = 0x0F;   /* PA3..PA0 out, PA7..PA4 in */
    unsigned char paout = 0x05;   /* program writes 0000 0101  */
    unsigned char dev = 0xA0;     /* device drives PA7 and PA5 */
    unsigned char pain = pins(padir, paout, dev);

    printf("PADIR = 0x%02X, PAOUT = 0x%02X, PAIN = 0x%02X\n",
           padir, paout, pain);
    for (int i = 7; i >= 0; i--)
        printf("PA%d %s %d\n", i,
               ((padir >> i) & 1) ? "out" : "in ", (pain >> i) & 1);
    return 0;
}
```

```text output-of="pin.c"
PADIR = 0x0F, PAOUT = 0x05, PAIN = 0xA5
PA7 in  1
PA6 in  0
PA5 in  1
PA4 in  0
PA3 out 0
PA2 out 1
PA1 out 0
PA0 out 1
```

The upper half of PAIN comes from the device and the lower half echoes the chip's own outputs.

**Status and control.** PSTAT and PCONT carry the handshake flags and their interrupt enables:

| Bit | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
|---|---|---|---|---|---|---|---|---|
| PSTAT | IBOUT | IBIN | IAOUT | IAIN | PBSOUT | PBSIN | PASOUT | PASIN |
| PCONT | ENBOUT | ENBIN | ENAOUT | ENAIN | | | PBREG | PAREG |

PASIN becomes 1 when new data arrives at port A and is cleared when the processor reads PAIN, like [KIN](/memory-and-io-around-the-processor#device-registers). PASOUT is 1 when the device has taken the data in PAOUT and is cleared when the processor writes PAOUT. PBSIN and PBSOUT do the same for port B. Clearing a flag as a side effect of a read is convenient but also a trap: anything else that reads PAIN, such as a debugger displaying registers, consumes the event.

The upper four bits of PSTAT are interrupt flags. Each is set only when its enable bit in PCONT is 1 and its event occurs:

$$
\text{IAIN} = \text{ENAIN} \cdot \text{PASIN}.
$$

The whole interface has only one interrupt-request line, so an interrupt-service routine reads PSTAT to find out which flag is 1. Finally PAREG and PBREG choose how inputs are read: with 1 the input is held in a register, with 0 it is read straight from the pins as in Figure 4.

**Handshaking on CAIN and CAOUT.** Port A's control lines CAIN and CAOUT let the interface and the device signal each other while the processor only watches flags.

- Input: the device places data on the pins and pulses CAIN for one clock. The interface sets PASIN. When the processor reads PAIN, PASIN is cleared and a pulse on CAOUT asks the device for the next item.
- Output: the processor writes PAOUT, which clears PASOUT, and a pulse on CAOUT tells the device that new data is there. The device takes the data and pulses CAIN, which sets PASOUT again.

This works only when all eight pins point the same way. With mixed directions the pins are read and written directly, as the oven reads its door bit.

<Quiz id="q5" />

## The serial interface {#serial-interface}

The serial interface is a **UART** (universal asynchronous receiver-transmitter) using the [start-stop format](/serial-interfaces-and-usb#start-stop). Incoming bits enter a receive shift register, which moves all its bits one place per clock, so after eight clocks a character is inside and is copied to a receive buffer. The transmit side has a buffer and a shift register too. This is **double buffering**: while one character waits in the buffer, the next is already arriving.

Suppose 0x41 has just been copied to the receive buffer, so the rx full flag is 1, and 0x42 starts arriving. The processor has a whole character time to read 0x41. If it does not, 0x42 overwrites it when it completes; that is an **overrun**, and the interface sets its error flag. The program below plays four characters through the receiver while the program misses one read.

```c title="overrun.c"
#include <stdio.h>

/* Receive side of the double-buffered serial interface. At the end of
   each character time the shift register hands a character to RBUF.
   If rx full is still 1 then, the old character is lost (error = 1).
   read[t] says whether the program reads RBUF before the next one. */
int main(void)
{
    const unsigned char line[] = {0x41, 0x42, 0x43, 0x44};
    const int read[] = {1, 0, 1, 1};
    unsigned char rbuf = 0;
    int rxfull = 0, error = 0;

    for (int t = 0; t < 4; t++) {
        if (rxfull)
            error = 1;               /* RBUF overwritten unread */
        rbuf = line[t];
        rxfull = 1;
        printf("end of char %d: RBUF=0x%02X error=%d", t + 1, rbuf, error);
        if (read[t]) {
            printf("  program reads 0x%02X", rbuf);
            rxfull = 0;              /* reading RBUF clears rx full */
        }
        printf("\n");
    }
    return 0;
}
```

```text output-of="overrun.c"
end of char 1: RBUF=0x41 error=0  program reads 0x41
end of char 2: RBUF=0x42 error=0
end of char 3: RBUF=0x43 error=1  program reads 0x43
end of char 4: RBUF=0x44 error=1  program reads 0x44
```

The character 0x42 is lost, and the error flag records that something was lost without saying what.

The serial interface has these registers:

| Address | Register | Contents |
|---|---|---|
| 0xFFFFFFE0 | RBUF | receive buffer, 8 bits |
| 0xFFFFFFE1 | TBUF | transmit buffer, 8 bits |
| 0xFFFFFFE2 | SSTAT | status |
| 0xFFFFFFE3 | SCONT | control |
| 0xFFFFFFE4 | DIV | clock divisor, 32 bits |

In SSTAT, bit 0 is **rx full** (RBUF holds valid data; reading RBUF clears it), bit 1 is **tx empty** (TBUF may be loaded) and bit 2 is **error**, set for example by an overrun. The first two do the jobs of KIN and DOUT. Bits 4, 5 and 6 are interrupt flags: bit 4 becomes 1 when the receive buffer is full and the receiver interrupt is enabled, bit 5 does the same for an empty transmit buffer and bit 6 for an error. In SCONT, bits 6 to 4 enable those three interrupts, and bit 0 selects the transmit clock: 0 for the system clock itself, 1 for a slower clock from a clock divider. The divider is a counter that loads the 32-bit value in DIV, counts down on the system clock and reloads at 0, so

$$
f_\text{transmit} = \frac{f_\text{system}}{\text{DIV}}.
$$

**Problem.** The system clock is 40 MHz and the line must run at 9600 bit/s, with one bit per tick of the transmit clock. What goes into DIV, and what rate results? A character has 1 start bit, 8 data bits and 1 stop bit. How long does a character take, and what share of the processor does a 300-cycle routine per character use?

> [!SOLUTION] Show solution
>
> 1. The ideal divisor is $40\,000\,000 / 9600 = 4166.67$, but DIV holds a whole number, so it gets 4167.
>
> 2. The actual rate is
>
>    $$
>    \frac{40\,000\,000}{4167} = 9599.23 \text{ bit/s},
>    $$
>
>    only 0.008% slow.
>
> 3. A character is 10 bits, so it takes
>
>    $$
>    \frac{10}{9600} = 1.0417 \text{ ms},
>    $$
>
>    which is 41 667 cycles at 40 MHz.
>
> 4. A 300-cycle routine per character uses $300 / 41\,667 = 0.72\%$ of the processor.
>
> 5. A polling loop would spend all 41 667 cycles testing SSTAT bit 0. Driven by the rx-full interrupt, the processor is free more than 99% of the time.

> [!DEEPER] Going deeper: a 16 times sampling clock
> The problem assumes one transmit-clock tick per bit. A receiver that finds the middle of each bit by [sampling at 16 times the bit rate](/serial-interfaces-and-usb#sampling) needs a clock 16 times faster, so the divisor becomes $40\,000\,000 / (16 \times 9600) = 260.42$, rounded to 260. That gives $40\,000\,000 / (16 \times 260) = 9615.38$ bit/s, 0.16% fast. The rounding error grows as the divisor shrinks, which is why microcontroller manuals tabulate the achievable error for each standard rate, and why some designers choose a crystal such as 18.432 MHz whose frequency divides evenly into the standard rates. The start-stop format tolerates a few percent of mismatch, because the receiver resynchronizes on every start bit and must only stay within half a bit over one 10-bit character.

<Quiz id="q6" />

## The counter/timer {#counter-timer}

The counter/timer is a 32-bit down counter with four registers:

| Address | Register | Contents |
|---|---|---|
| 0xFFFFFFD0 | CNTM | initial value, 32 bits, copied into the counter |
| 0xFFFFFFD4 | COUNT | present contents of the counter, readable |
| 0xFFFFFFD8 | CTCON | control |
| 0xFFFFFFD9 | CTSTAT | status |

In CTCON, bit 7 selects the mode (0 for counter, 1 for timer) and bit 6 enables an interrupt when the count reaches 0. Bit 0 is **start**, which begins counting and clears itself, and bit 1 is **stop**. In CTSTAT, bit 0 becomes 1 when the counter reaches 0.

**Counter mode** (CTCON bit 7 = 0). The program writes the initial count into CNTM and sets start. Each pulse on the Counter_in pin lowers the count by 1. When it reaches 0, CTSTAT bit 0 is set, an interrupt is requested if enabled, and the counter is reloaded from CNTM to count again. This is how the shaft pulses of the earlier problem would be counted.

**Timer mode** (CTCON bit 7 = 1). The counter counts the system clock instead. Each time it reaches 0 it reloads CNTM at once and inverts the Timer_out pin. The same event can raise a [periodic interrupt](/programming-microcontrollers#interrupt-version), and the pin carries a square wave.

```c title="timer.c"
#include <stdio.h>

/* Timer mode of the 32-bit down counter: each clock lowers the count
   by 1; when it reaches 0 it reloads CNTM and Timer_out flips. */
int main(void)
{
    const unsigned cntm = 3;
    unsigned count = cntm;
    int out = 0;

    printf("clock count out\n");
    printf("%5d %5u %3d\n", 0, count, out);
    for (int clk = 1; clk <= 12; clk++) {
        count--;
        if (count == 0) {
            count = cntm;
            out = !out;
        }
        printf("%5d %5u %3d\n", clk, count, out);
    }
    return 0;
}
```

With CNTM = 3 the count starts at 3 and is 2 after clock 1 and 1 after clock 2. At clock 3 it reaches 0 and 3 is reloaded at once, and the same happens at clocks 6, 9 and 12. Figure 5 draws the program's output.

<details><summary>Output of timer.c</summary>

```text output-of="timer.c"
clock count out
    0     3   0
    1     2   0
    2     1   0
    3     3   1
    4     2   1
    5     1   1
    6     3   0
    7     2   0
    8     1   0
    9     3   1
   10     2   1
   11     1   1
   12     3   0
```

</details>

![Clocks 0 to 12 across the top. The count goes 3, 2, 1 and, on reaching 0 at clocks 3, 6, 9 and 12, is reloaded to 3 at once. Timer_out starts at 0 and flips at each of those clocks, so it is high from clock 3 to 6 and from 9 to 12. One half of the square wave lasts N = 3 clocks and a full period 2N = 6 clocks.](figures/timer-wave.svg)

*Figure 5. Timer mode with CNTM = 3: the output flips every 3 clocks.*

With $N$ in CNTM, the output flips every $N$ clocks, so the wave is high for $N$ clocks and low for $N$, and with clock period $T$ its period is

$$
T_\text{wave} = 2NT.
$$

Interrupts, in contrast, come once per reload, every $NT$ seconds.

**Problem.** The system clock is 40 MHz. (a) What CNTM gives a 2 kHz tone on Timer_out for the speaker? (b) What CNTM gives an interrupt every 1 ms? (c) What is the longest possible interval between timer interrupts?

> [!SOLUTION] Show solution
>
> 1. The clock period is $T = 1 / (40 \times 10^6) = 25$ ns.
>
> 2. (a) A 2 kHz tone has a period of 500 µs, so
>
>    $$
>    \begin{aligned}
>    500\ \mu\text{s} &= 2 \times N \times 25\ \text{ns},\\
>    N &= 10\,000.
>    \end{aligned}
>    $$
>
> 3. (b) An interrupt comes every $N$ clocks, so $N = 1\ \text{ms} / 25\ \text{ns} = 40\,000$. The common mistake is 20 000: the factor 2 belongs only to the square wave, whose period has two halves.
>
> 4. (c) The largest value of CNTM is $2^{32} - 1 = 4\,294\,967\,295$, and
>
>    $$
>    (2^{32} - 1) \times 25\ \text{ns} \approx 107.37\ \text{s}.
>    $$
>
>    The longest square-wave period is twice that, about 214.75 s.

<Quiz id="q7" />

## Interrupt control {#interrupt-control}

The processor has two interrupt inputs: **IRQ** (interrupt request) for the on-chip interfaces and **XRQ** (external request) for outside devices. The processor status register PSR, which plays the role of the PS register of the [earlier chapters](/arbitration-and-interrupts#control-registers), has one enable bit for each: PSR bit 6 enables IRQ and PSR bit 7 enables XRQ. XRQ has the higher priority.

The scheme is [vectored](/memory-and-io-around-the-processor#vectored). Location 0x20 holds the address of the IRQ routine and location 0x24 the address of the XRQ routine. But the three on-chip interfaces share the single IRQ line, so the IRQ routine must find the source by polling: it reads PSTAT, SSTAT and CTSTAT. There is a subtlety in the third. PSTAT and SSTAT have interrupt flags that already include their enable bits, but CTSTAT bit 0 is set whenever the count reaches 0, so the routine must also check CTCON bit 6 to know whether the timer is the one asking. The program below shows the logic.

```c title="irq.c"
#include <stdio.h>

/* All three on-chip interfaces share the IRQ input. The routine reads
   each status register to find out which of them are asking. */
int main(void)
{
    unsigned pstat = 0x15;    /* PASIN, PBSIN and IAIN are 1        */
    unsigned sstat = 0x03;    /* rx full, tx empty, no interrupt bit */
    unsigned ctstat = 0x01;   /* the count reached 0                 */
    unsigned ctcon = 0xC0;    /* timer mode, interrupt enabled       */
    const char *pname[] = {"IAIN", "IAOUT", "IBIN", "IBOUT"};
    const char *sname[] = {"rx int", "tx int", "err int"};
    int timer = (ctstat & 0x01u) && (ctcon & 0x40u);

    for (int b = 4; b <= 7; b++)
        if (pstat & (1u << b)) printf("parallel: %s\n", pname[b - 4]);
    for (int b = 4; b <= 6; b++)
        if (sstat & (1u << b)) printf("serial: %s\n", sname[b - 4]);
    if (timer)
        printf("counter/timer: zero\n");
    printf("IRQ line = %d\n",
           (pstat & 0xF0u) || (sstat & 0x70u) || timer);
    return 0;
}
```

```text output-of="irq.c"
parallel: IAIN
counter/timer: zero
IRQ line = 1
```

PBSIN is 1, but port B's input interrupt is not enabled, so IBIN stays 0 and port B does not ask. The serial interface has a full receive buffer, but its interrupts are disabled. Two sources are asking at once, and the routine decides in which order to serve them.

**Registers for calls and interrupts.** Besides PC and PSR the processor has three special registers: LR (link register), IRA (interrupt return address) and IPSR (interrupt PSR).

- A **Call** instruction saves the updated PC in LR, and **ReturnS** copies LR back into PC.
- When an interrupt is accepted, the updated PC goes into IRA and PSR into IPSR. The enable bit of that interrupt level is then cleared in PSR, and the address found at the vector location is loaded into PC.
- **ReturnI** copies IRA back into PC and IPSR back into PSR.

There is only one IRA and one IPSR. Accepting IRQ clears only PSR bit 6, so XRQ can still interrupt an IRQ routine. If the routine wants to allow [nested interrupts](/arbitration-and-interrupts#nesting-stack), it must save both on the stack before it enables interrupts again; otherwise a second interrupt overwrites them and the return path of the first is lost. Likewise, if the routine calls a subroutine, it must first save LR: the interrupted main program may itself have been inside a subroutine, and its return address in LR would be destroyed by the Call.

> [!DEEPER] Going deeper: the same registers in RISC-V, MIPS and ARM
> The book's three registers have direct counterparts. In RISC-V, `jal` writes the return address into `ra` (x1), which is LR, and `ret` is `jalr x0, 0(ra)`, which is ReturnS. On a machine-mode trap the hardware writes the return point into `mepc` (IRA), copies the interrupt enable `mstatus.MIE` into `mstatus.MPIE` and clears `MIE` (the IPSR save and the enable clearing), and jumps through `mtvec`, which in vectored mode sends interrupt number $k$ to the base plus $4k$. `mret` restores both, like ReturnI. There is one `mepc` and one `MPIE` bit, so a RISC-V handler that wants nesting saves `mepc` and `mstatus` on the stack before setting `MIE` again, exactly as above. MIPS has the same shape with `$ra`, the EPC register, the Status register and `eret`. ARM Cortex-M microcontrollers take the other route: on exception entry the hardware itself pushes R0 to R3, R12, LR, the return address and the status register onto the stack, and an interrupt controller with priorities lets a more urgent interrupt preempt a running handler without any software saving.

**Problem.** The timer interrupt routine of the simple microcontroller calls a subroutine that updates the display, and it should let XRQ interrupt it while it runs. In what order must it save registers and change enables, and what does it restore before ReturnI?

> [!SOLUTION] Show solution
>
> 1. On entry the hardware has already put the return address in IRA and the old PSR in IPSR, and cleared PSR bit 6. PSR bit 7 is as it was, so XRQ is enabled if the main program had it enabled.
>
> 2. Because XRQ is still enabled, the routine pushes IRA and IPSR onto the stack before anything else. An XRQ accepted before these pushes finish would still overwrite them, so on this hardware the window can only be made short. RISC-V closes it by clearing MIE, its only machine-level enable, on entry; the routine then saves IRA and IPSR (mepc and mstatus) and only afterwards sets the enable it wants to admit. Cortex-M avoids the window differently, by stacking the return state in hardware.
>
> 3. Before the Call it pushes LR, since the Call overwrites LR and the main program may need it.
>
> 4. After the subroutine returns, it pops LR. To restore IRA and IPSR safely it first clears PSR bit 7, so that no XRQ can overwrite them again, and then pops them.
>
> 5. ReturnI then restores PC from IRA and PSR from IPSR, which also restores the enable bits of the main program.

> [!ARKITEK] Practice in Arkitek
> - [Interrupts between instructions](arkitek:lesson/bus11-interrupt) steps through an interrupt-driven console; its IPC and IPS registers play the roles of IRA and IPSR.
> - [The interrupt sequence](arkitek:exercise/bus11-x-int-seq) asks you to write the steps that save PC and status, clear the enable bit and enter the handler.

<Quiz id="q8" />

The [next chapter](/programming-microcontrollers) programs this microcontroller: polling and interrupt-driven versions of the same task in C and assembly, [timer programming](/programming-microcontrollers#timer-arithmetic), [BCD digits on the seven-segment display](/programming-microcontrollers#reaction-timer), and a complete reaction timer.

## Sources {#sources}

- The three examples, the contents of a microcontroller chip and the simple microcontroller with its parallel, serial, counter/timer and interrupt registers follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, McGraw-Hill, 2012, sections 10.1 to 10.3. The worked numbers are our own.
- RISC-V `mepc`, `mstatus`, `mtvec` and `mret` follow The RISC-V Instruction Set Manual, Volume II: Privileged Architecture; the Cortex-M exception entry follows the ARMv7-M Architecture Reference Manual.
