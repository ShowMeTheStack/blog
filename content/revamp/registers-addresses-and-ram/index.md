---
title: "Registers, Addresses and RAM"
slug: "registers-addresses-and-ram"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a computer keeps bits for later: the flip-flop as a one-bit memory, registers that hold whole numbers beside the ALU, addresses that give every byte a number, and the two kinds of RAM, SRAM and DRAM."
tags: [how-computers-work, memory, flip-flop, registers, memory-address, ram, sram, dram, beginners]
series: "how-computers-work"
series_order: 11
teaches: [hcw-memory, hcw-flip-flop-as-memory-cell, hcw-register, hcw-register-width, hcw-memory-address, hcw-address-bus, hcw-ram, hcw-random-access, hcw-sram-and-dram, hcw-dram-refresh, hcw-volatile-memory]
mentions: [ascii, utf-8, emoji, data-bus, sense-amplifier, cpu-cache, flash-storage, x86-64, arm]
prerequisites: [the-clock-and-the-alu, multiplexers-decoders-and-latches, bytes-hex-text-and-images]
merged_from: []
---

When a phone's battery runs flat, the photos on it survive, and they are all still there once it has been charged and switched on again. A message you had typed but not yet sent does not survive: after the restart the text box is empty. Both the photo and the message were stored as bits, so the difference must lie in where the phone kept them. This chapter follows memory from a single bit up to the billions of bytes of RAM in a phone, and at the end it explains why the unsent message was lost.

## An ALU with nowhere to put its answer {#need-to-remember}

The [previous chapter](/the-clock-and-the-alu) built the ALU, the circuit that adds, subtracts and compares. It takes two numbers on its input wires and produces a result on its output wires. As soon as the inputs change, the old result is gone, because nothing inside the ALU keeps it.

Try multiplying 47 by 36 in your head. Most people split the problem in two: $47 \times 30 = 1{,}410$ and $47 \times 6 = 282$, and then $1{,}410 + 282 = 1{,}692$. The last addition is easy, but only if you still remember 1,410 while you work out 282. If every partial answer vanished the moment you found it, you could get each step right and still never reach the end. An ALU on its own is in exactly that position.

> [!DEFINITION] Memory
> Memory is any part of a computer that stores bits so that they can be used later.

A computer has to remember four kinds of things:

1. the numbers waiting to go into the ALU;
2. the results that come out of it;
3. the program's instructions, the list of steps that says what the ALU should do next;
4. your own data, such as photos, messages, apps and music.

These needs pull in opposite directions. The ALU wants its inputs in a tiny fraction of a second, while your photo library must hold thousands of pictures and keep them with the power off. No single kind of memory is good at both jobs, so every computer contains several kinds that work together. This chapter builds the fast kinds from circuits you already know: first one bit, then a register that holds a whole number, then a large memory in which every byte has a numbered place.

<Quiz id="q1" />

## One bit: the D flip-flop {#flip-flop}

The smallest possible memory holds one bit. You have already met the circuit for it: the D flip-flop from the chapter on [circuits that remember](/multiplexers-decoders-and-latches), built from AND, OR and NOT gates. It is worth a second look with memory in mind.

A D flip-flop has two inputs and one output. The input D (for data) carries the bit to be stored. The other input is the clock, the steady on-off signal that sets the pace of the whole machine. The output Q shows the bit the flip-flop is holding.

At the instant the clock changes from 0 to 1, the rising edge or tick, the flip-flop copies the value on D into Q. At every other moment Q keeps the value it already has, whatever D is doing.

A scoreboard at a football match behaves in a similar way. During play the crowd shouts all sorts of guesses about the score, but the number on the board changes only when the referee blows the whistle, and then the operator puts up the score of that moment. Until the next whistle the board stays as it is. The whistle plays the part of the clock, the shouting is D and the board is Q.

> [!DEFINITION] D flip-flop
> A D flip-flop stores one bit. At each rising edge of the clock it copies its input D to its output Q, and it holds that value until the next rising edge.

Figure 1 follows one flip-flop through six ticks. Q starts at 0. Along the way D changes 15 times, and some of those changes last only a moment, but the flip-flop only looks at D at the ticks.

![Three wave lines over time, labelled CLK, D and Q. The clock line steps up and down regularly and has six rising edges, numbered 1 to 6, each marked by a dashed vertical line through all three waves. The D line jumps up and down at irregular moments, often between the dashed lines. The Q line changes only where a dashed line crosses it, to the level the D line has at that point. Under the Q line its value after each tick is written: 1, 0, 1, 1, 0, 1.](figures/flipflop-timing.svg)

*Figure 1. A D flip-flop over six clock ticks. Q changes only at a rising edge of the clock, and then it takes the value D has at that instant.*

| Tick | D at the tick | Q after the tick |
|---|---|---|
| 1 | 1 | 1 |
| 2 | 0 | 0 |
| 3 | 1 | 1 |
| 4 | 1 | 1 |
| 5 | 0 | 0 |
| 6 | 1 | 1 |

Q changes 5 times in all, against the 15 changes of D. At tick 4 nothing visible happens, because D is 1 and Q already holds 1. Just after tick 2, D rises, falls and rises again, yet Q stays at 0 the whole time until tick 3 makes it 1.

A common mistake is to picture Q following D the way a lamp follows its switch. The flip-flop looks at D only at the tick, and that is exactly what makes it useful as memory. Other circuits can change D in the middle of their work, while half-finished values are still settling on the wire, and the stored bit stays put until the clock signals that the new value is ready.

> [!DEFINITION] Memory cell
> A memory cell is a circuit that stores one bit. A single D flip-flop is a one-bit memory cell.

One bit is enough to remember a yes or a no, such as whether a setting is switched on. To remember a number, a letter or a colour, a computer needs many flip-flops working together.

<Quiz id="q2" />

## Registers: a row of flip-flops {#registers}

The previous chapter's running-total machine already used a small register of four flip-flops. Line up eight flip-flops and connect all their clock inputs to the same wire, and on every tick the eight copy their D inputs at the same instant, so the row takes in a whole byte at once.

> [!DEFINITION] Register
> A register is a row of flip-flops that holds a single value of fixed size, such as 8, 32 or 64 bits. One clock signal and one load signal drive all of its flip-flops, so they take in a new value together.

The inputs of an 8-bit register are named D7 down to D0 and its outputs Q7 down to Q0, matching the place values from [counting in binary](/counting-in-binary): D7 carries the leftmost bit, the one worth 128, and D0 the rightmost bit, worth 1.

The load signal, sometimes called enable, is the second wire that all the flip-flops share. Most of the time a register should keep its value rather than take in whatever happens to be on its inputs, so the load signal decides whether a tick counts. When load is 1, the next tick stores the inputs. When load is 0, the tick passes and every flip-flop keeps its bit. Inside, each flip-flop's D input comes from a small multiplexer that chooses between the new bit and the flip-flop's own output, and the load signal drives the multiplexer's select line.

Figure 2 shows a load. The register starts out holding 00000000. The inputs D7 to D0 carry 01001011 and the load signal is 1. At the tick all eight flip-flops copy their inputs, and the register holds 01001011. In decimal that is $64 + 8 + 2 + 1 = 75$, and in [ASCII](/bytes-hex-text-and-images) the code 75 is the capital letter K. On the next tick the inputs change to 11111111, but load is now 0, so the register still holds 01001011.

![Two rows of eight boxes, one box per flip-flop. Above the top row, the inputs D7 to D0 carry the bits 01001011. The top row, labelled before, holds eight zeros; under it run a shared clock wire and a shared load wire with a short branch to every box. An arrow labelled tick with load 1 leads down to the second row, labelled after, which holds 01001011. Under it the outputs Q7 to Q0 are named, and the value is read as 75, the letter K.](figures/register-load.svg)

*Figure 2. Loading a byte into an 8-bit register. All eight flip-flops act on the same tick.*

### How wide a register is {#register-widths}

Registers come in a few standard widths: 8, 16, 32 and 64 bits, which are 1, 2, 4 and 8 bytes. A register of $n$ bits holds a number from 0 up to $2^n - 1$, the number with every bit set to 1.

| Width | Largest value |
|---|---|
| 8 bits | 255 |
| 16 bits | 65,535 |
| 32 bits | 4,294,967,295 |
| 64 bits | 18,446,744,073,709,551,615 |

The last two are about 4.3 billion and about 18.4 quintillion.

Doubling the width does far more than double the range. An 8-bit register has 256 different patterns; a 16-bit register has $256 \times 256 = 65{,}536$, the square of that.

Register widths have grown over the decades. The chips in the first home computers had 8-bit registers, later designs moved to 16 and then 32 bits, and almost every laptop and phone processor sold today has 64-bit registers. When a phone is advertised as having a "64-bit processor", one of the main things that means is that its registers are 64 bits wide, so it can work on a number that size in a single step.

<Quiz id="q3" />

### Where registers live, and how many there are {#register-file}

Registers sit inside the processor chip, a few millimetres or less from the ALU, wired straight to its inputs and outputs. They are the fastest memory in the computer. The ALU takes its two inputs from registers and its result goes back into a register, all within one clock cycle.

That speed comes at the price of size. A processor has only a few dozen registers for ordinary data, called general-purpose registers. The x86-64 chips in most laptops and desktops have 16 of them, each 64 bits wide, and the 64-bit Arm chips in phones have 31.

For a round example, take a processor with 32 registers of 64 bits each. Together they hold $32 \times 64 = 2{,}048$ bits, which is $2{,}048 \div 8 = 256$ bytes. An emoji takes up to 4 bytes in UTF-8, so all the registers together could hold at most $256 \div 4 = 64$ emoji. A page of plain text, say 40 lines of 50 characters, is $40 \times 50 = 2{,}000$ characters, one byte each, and the registers would hold only about an eighth of it.

Registers also keep their bits only while the power is on. A flip-flop remembers because its logic gates keep feeding their outputs back to one another in a loop. When the electricity stops, the loop stops and the bit is gone.

> [!DEFINITION] Volatile memory
> Memory is volatile when it loses everything it stores once its power is switched off.

The register is a good place to look back down the series. A register is built from flip-flops, a flip-flop from logic gates, a logic gate from transistors, and a transistor is a switch worked by electricity. Each level is made of nothing but the level below it.

<Quiz id="q4" />

## Addresses: a number for every place {#addresses}

With only 16 registers, each can be named by a number: R0, R1 and so on up to R15. Inside the processor those names are binary numbers, and 4 bits are enough for them, because 4 bits give $2^4 = 16$ different patterns, from 0000 for R0 to 1111 for R15.

The registers cannot hold even one page of text, so a computer needs a far larger memory with billions of storage places, and a way of saying which place it wants. The answer is the same idea as the register names, on a much bigger scale: every place gets a number.

> [!DEFINITION] Memory address
> A memory address is a number that identifies one location in memory. In the memories in this chapter each location holds one byte, so every byte has an address of its own.

Left-luggage lockers at a railway station work this way. Every locker has a number painted on its door, and to collect your bag you need only that number. You do not need to know what is in the other lockers or who rented them, and you do not need to know what is in yours before you open it. Memory is a very long row of such lockers, each holding one byte, numbered from 0.

The table shows eight locations, at addresses 0 to 7. The first five hold the ASCII codes of the word "hello" and the last three hold 00000000.

| Address | In binary | Contents | Letter |
|---|---|---|---|
| 0 | 000 | 01101000 | h |
| 1 | 001 | 01100101 | e |
| 2 | 010 | 01101100 | l |
| 3 | 011 | 01101100 | l |
| 4 | 100 | 01101111 | o |
| 5 | 101 | 00000000 | none |
| 6 | 110 | 00000000 | none |
| 7 | 111 | 00000000 | none |

Asking the memory for address 2 gives back 01101100, the letter l, and asking for address 0 gives back 01101000, the h. The address is not stored with the data. Locations 2 and 3 hold exactly the same byte, and only their addresses tell them apart.

<Quiz id="q5" />

### How the memory finds one location {#decoder}

The memory turns an address into one chosen location with a decoder, the circuit from the chapter on [decoders and latches](/multiplexers-decoders-and-latches). A decoder with 3 input wires has 8 output lines, one for each pattern of 3 bits. For any input, exactly one output line is 1 and the other seven are 0. Each output line is wired to one memory location and switches that location on.

Feed in the address 010, which is 2. Output line 2 becomes 1, and lines 0, 1, 3, 4, 5, 6 and 7 stay at 0, so location 2, and no other, is connected to the rest of the computer. Each output line is an AND gate that looks at the three address bits, some of them through NOT gates. Calling the three address bits A2, A1 and A0 from left to right, line 2 is 1 exactly when A2 is 0, A1 is 1 and A0 is 0.

![A decoder box on the left with three input wires, labelled A2 = 0, A1 = 1 and A0 = 0. Eight output lines, numbered 0 to 7, leave its right side and run to eight memory boxes stacked one above the other. Line 2 is drawn thick and orange and carries a 1, and the box it reaches, holding 01101100, the letter l, is highlighted. The other lines carry 0. The boxes hold the codes for h, e, l, l and o, then three bytes of zeros.](figures/decoder-hello.svg)

*Figure 3. The address 010 goes into a 3-bit decoder, and only output line 2 turns on, selecting the location that holds the letter l.*

### How far n address bits reach {#address-bits}

Every extra address bit doubles the number of different addresses, so $n$ bits give $2^n$ addresses.

| Bits | Locations | Roughly |
|---|---|---|
| 3 | 8 | the example |
| 10 | 1,024 | 1 KiB |
| 20 | 1,048,576 | 1 MiB |
| 32 | 4,294,967,296 | 4 GiB |

With 64 bits the count reaches 18,446,744,073,709,551,616, about 18.4 quintillion.

The units are the binary ones from the [chapter on bytes](/bytes-hex-text-and-images): a kibibyte (KiB) is 1,024 bytes, a mebibyte (MiB) 1,048,576 bytes and a gibibyte (GiB) 1,073,741,824 bytes. Memory chips come in powers of two because addresses are binary numbers.

The address travels from the processor to the memory on a set of wires, one wire per bit.

> [!DEFINITION] Address bus
> The address bus consists of the wires, one per address bit, on which the processor sends an address to the memory. A bus of $n$ wires can name $2^n$ locations.

The width of the address bus is a hard limit on how much memory a processor can use. For many years ordinary computers used 32-bit addresses, which can name 4,294,967,296 bytes, 4 GiB. Once computers began to ship with that much memory, the limit started to hurt, because a program could not name any byte beyond the last of those addresses. Processors with 64-bit addresses arrived in ordinary PCs in 2003 and spread through the mid-2000s, and they removed the limit for any amount of memory anyone can buy.

Addresses are binary for the same reason everything else in the machine is. A transistor has two states, so a wire is either at 0 or at 1, and a 32-bit address is simply 32 wires, each one on or off. A decimal address would need wires that could hold ten clearly different levels, and the chapter on [analog and digital](/analog-digital-and-switches) explained why computers avoid wires like that.

> [!DEEPER] Going deeper
> Real 64-bit processors do not use all 64 bits of an address yet. The x86-64 chips in laptops use 48-bit addresses in their usual mode, which still reach $2^{48}$ bytes, 256 TiB, far more memory than any computer has. Newer chips can switch to 57-bit addresses for very large servers. The address a program uses is also translated before it reaches the memory chips, a mechanism called virtual memory that belongs to the operating-system part of the story.

<Quiz id="q6" />

## RAM: memory you can reach anywhere {#ram}

Put enough addressed locations together, add a decoder, a set of data wires and a wire that says whether to read or write, and you have RAM.

> [!DEFINITION] RAM
> RAM (random access memory) is the computer's main working memory. Any address can be read or written at any time, and every address takes the same time to reach.

### What random access means {#random-access}

"Random" here means "in any order you like". The opposite is sequential access, where you have to go through the data in order. An old audio cassette is sequential: to hear the last song you have to wind the tape past every song before it, so a song near the end takes much longer to reach than the first one.

A TV with a remote control works the other way. You type a channel number and the TV jumps straight to it, and channel 70 takes no longer to reach than channel 7. RAM is like the TV. The processor puts an address on the address bus, the decoder picks out that location, and the time it takes is the same for address 0 as for the very last address.

### Inside a small RAM {#ram-grid}

Figure 4 shows a tiny RAM with 8 addresses of 8 bits each, $8 \times 8 = 64$ bits or 8 bytes. It has eight rows of eight one-bit cells, one row per address. A 3-bit decoder takes the address from the address bus and turns on one row. The bits travel on a second set of wires.

> [!DEFINITION] Data bus
> The data bus is the set of wires that carries the data itself between the processor and the memory. An 8-wire data bus carries one byte at a time.

A third, single wire called Read/Write tells the memory which way the bits should flow.

![A grid of eight rows and eight columns of small cells holding bits. Rows 0 to 4 hold the codes of h, e, l, l and o and rows 5 to 7 hold zeros. On the left, three address-bus wires carrying 0, 1 and 1 enter a decoder, whose eight outputs run to the eight rows; row 3 is highlighted in orange. A Read/Write line set to read runs along the top of the grid. Eight data-bus wires leave the bottom of the grid and carry the highlighted row's bits, 01101100.](figures/ram-grid.svg)

*Figure 4. Reading address 011 from an 8-byte RAM. The decoder selects row 3 and its eight bits flow out on the data bus.*

Reading takes three steps.

1. The processor puts the address 011, which is 3, on the address bus and sets the Read/Write wire to read.
2. The decoder turns on the select line of row 3 and no other.
3. The eight cells of row 3 connect to the data bus, and their bits, 01101100, travel to the processor. That is the second l of "hello".

Writing uses the same wires with the data flowing the other way.

1. The processor places the address 101, which is 5, on the address bus and the byte 00100001 on the data bus, and switches the Read/Write wire to write. The byte 00100001 is 33, the ASCII code for an exclamation mark.
2. The decoder turns on the select line of row 5.
3. At the tick, the eight cells of row 5 take in the bits from the data bus. Every other row keeps what it had, because its select line is off.

The memory now spells "hello!", and a read of address 101 gives back 00100001.

Real RAM is the same idea on an enormous scale. A phone sold with "8 GB" of RAM has 8 GiB, because memory chips come in powers of two, so it holds $8 \times 2^{30} = 8{,}589{,}934{,}592$ bytes, about 8.6 billion locations, each with its own address. A chip that size is not built as one column of billions of rows, which would need a gigantic decoder. Its cells sit in a grid of rows and columns: one decoder picks a row, a second picks a position along the row, and tiny amplifiers sense the very weak signal that each cell gives out. Real memory also moves several neighbouring bytes at a time, for speed, while every byte still has its own address.

<Quiz id="q7" />

### Two ways to store a bit: SRAM and DRAM {#sram-dram}

So far every bit in RAM has been a flip-flop. Real memory chips store their bits in one of two ways, and the difference decides how fast, how large and how expensive the memory is.

> [!DEFINITION] SRAM
> In static RAM (SRAM), every bit is held by a small loop of about six transistors that keeps itself at 0 or 1, the same idea as a flip-flop. SRAM is fast, and its bits last for as long as the power stays on.

> [!DEFINITION] DRAM
> In dynamic RAM (DRAM), a bit is an amount of electric charge in a tiny capacitor, a part that holds charge the way a cup holds water: charged means 1 and empty means 0. One transistor acts as the door to the capacitor. The charge slowly leaks away, so the bits must be refreshed again and again.

A DRAM cell has only two parts, one transistor and one capacitor, against the six transistors of an SRAM cell. In practice a DRAM chip packs roughly six times as many bits into the same area of silicon, which makes each bit much cheaper.

![On the left, an SRAM cell drawn as six small transistor boxes joined in a loop, labelled 6 transistors per bit. On the right, a DRAM cell drawn as one transistor box connected to a capacitor, two short parallel plates, labelled 1 transistor and 1 capacitor per bit. Below, two equal squares of silicon: the left square holds one SRAM bit, the right square holds six DRAM bits.](figures/sram-dram.svg)

*Figure 5. An SRAM bit and a DRAM bit. A DRAM bit needs far fewer parts, so about six of them fit where one SRAM bit goes.*

The price of that density is the leak. The charge on a DRAM capacitor drains away within a fraction of a second, so a circuit called the memory controller keeps reading each row and writing the same bits back, which tops up every charged capacitor. In the DDR4 memory standard used by many laptops, every row must be refreshed at least once every 64 milliseconds, which is $1{,}000 \div 64 = 15.625$ times a second, about 16. The controller spreads the work over 8,192 refresh commands in each 64-millisecond window, one command every $64{,}000 \div 8{,}192 = 7.8125$ microseconds, which comes to 128,000 refresh commands every second.

| | SRAM | DRAM |
|---|---|---|
| One bit is | a loop of about six transistors | one transistor and one capacitor |
| Speed | faster | slower |
| Bits in the same area | fewer | about six times as many |
| Needs refreshing | no | yes, every row many times a second |
| Used for | the processor's small fast cache memory | main memory |

Both kinds are "RAM" in the sense of random access, and both are made with transistors. The difference lies in what one bit is made of. That difference explains why a phone has only a few megabytes of SRAM, used as the processor's cache, beside several gigabytes of DRAM. A cache is a small, fast memory that keeps copies of recently used data close to the processor; the next chapter explains how it works. The size of an SRAM cell makes large amounts impractical on the chip, so the small fast memory sits next to the ALU and the large cheap memory sits a little further away. When a shop or an advert talks about a phone's or a laptop's RAM, it almost always means DRAM.

### Why the unsent message disappeared {#volatile}

SRAM and DRAM are both volatile. The message you were typing was held in the phone's DRAM. When the battery died, the refreshing stopped, the charges leaked out of the capacitors, and the message went with them. An unsaved document is lost in a power cut for the same reason. Your photos were safe because the phone had saved them to a different kind of memory, flash storage, which keeps its bits with no power at all; later chapters in this series take it apart.

<Quiz id="q8" />

## A memory to design {#exercise}

A tiny memory has 6 address wires and an 8-wire data bus. How many locations does it have, and how many bytes does it hold? Which decoder output line turns on for the address 101101?

> [!SOLUTION] Show solution
> 1. **Count the addresses.** Each address wire doubles the count, so 6 wires give $2^6 = 64$ different addresses.
> 2. **Count the bytes.** The data bus has 8 wires, so each location holds one byte, and the memory holds 64 bytes.
> 3. **Read the address.** The bits 101101 have place values 32, 16, 8, 4, 2 and 1, so the address is $32 + 8 + 4 + 1 = 45$.
> 4. **Find the line.** The decoder turns on output line 45, one of its 64 lines, and every other line stays at 0.

## Going further {#going-further}

The [next chapter](/the-memory-hierarchy-and-caches) asks how a computer combines its registers, the small fast SRAM cache, the large DRAM and its permanent storage so that it feels as fast as the first and as big as the last. For the same ground at an engineer's depth, the computer organisation series covers [SRAM cells, DRAM chips and synchronous DRAM](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory), the RISC-V series shows a real set of 32 registers of 64 bits in [RV64I: Registers, Instruction Formats and Integer Arithmetic](/riscv-registers-and-integer-instructions), and [An Introduction to Pointers](/an-introduction-to-pointers) in the C series shows a program handling memory addresses as ordinary numbers.
