---
title: "Instruction Sets and Machine Code"
slug: "instruction-sets-and-machine-code"
date: "2026-12-24"
updated: "2026-12-24"
description: "The fixed list of instructions a processor understands, the exact 16-bit layout of every SimplePC instruction, its thirteen instructions with the compare flags and conditional jumps, and how to turn an instruction into the bits stored in memory and back."
tags: [how-computers-work, instruction-set-architecture, machine-code, opcode, simplepc, flags, conditional-jump, encoding]
series: "how-computers-work"
series_order: 16
teaches: [hcw-instruction-set-architecture, hcw-isa-hardware-software-boundary, hcw-instruction-format, hcw-opcode-and-register-fields, hcw-immediate-and-address-operands, hcw-simplepc-instruction-set, hcw-mnemonic, hcw-cmp-and-flags, hcw-conditional-jumps, hcw-machine-code-encoding]
mentions: [turing-completeness, arm, x86, register-indirect-addressing, hexadecimal, fixed-width-instructions]
prerequisites: [the-cpu-at-work-and-speed-tricks, inside-the-cpu-simplepc, bytes-hex-text-and-images, logic-gates-and-boolean-logic]
merged_from: []
---

The chip inside a phone can run a photo editor, a map and a chess game, yet it knows how to do only a short, fixed list of things: copy a number, add two numbers, compare two numbers, continue at another place in the program, and a few more. Everything an app does is built from steps on that list. This chapter is about the list itself. It explains what an instruction set is, gives SimplePC's complete set of thirteen instructions in their exact written form, and then turns instructions into the 16 bits that really sit in memory, so that you can write a SimplePC instruction as a number by hand and read one back.

## What an instruction set architecture is {#isa}

However clever a program is, it reaches the processor as a long sequence of very small steps, and each step must be one that the chip's designers built in. A step that is missing from the list cannot be done directly. It has to be put together from steps that are on the list.

Ordering in a small café works the same way. The menu shows what the kitchen can make, and if pancakes are not on the menu, asking for them politely does not help. The café also has an order slip with printed boxes: one for the dish, one for the size, one for the table number. Because every slip has its boxes in the same places, the cook can read any slip at a glance. A processor needs both things, a menu of operations and a fixed way of writing each order down.

> [!DEFINITION] Instruction set architecture (ISA)
> The complete description of the instructions a processor can carry out: what each instruction does, what data it works on, and the exact pattern of bits that stands for it in memory. The ISA is the agreement between the hardware and the software: the chip promises to obey every instruction on the list, and programs promise to use only those.

So an ISA is more than a list of operation names. It also fixes the details of the order slip:

- how many bits one instruction takes up;
- which group of bits means what, for example which bits name the operation and which name a register;
- how the registers are numbered;
- how a constant or a memory address is packed into the instruction.

Because all of this is fixed, any two processors built for the same ISA give the same results for the same program. One might be a small, slow chip and the other a large, fast one with cleverer circuits inside. A program cannot tell them apart, except by how long it takes.

Different families of processors have different ISAs. Most phones use processors of the **ARM** family, and most laptops and desktop computers use the **x86** family made by Intel and AMD. Their instruction lists differ, and so do the bit patterns that stand for each instruction. This is why an app built for an iPhone cannot simply be copied to a Windows laptop and started. The two operating systems are different, which is the reason most people think of first, but the problem goes deeper. The app is, at bottom, a long sequence of ARM instructions. An x86 processor reads those same bits by x86 rules, where they mean something else entirely or nothing at all. To run on the other machine, the program has to be translated into the other ISA, either by building it again from the text the programmers wrote or by a translator program. Later chapters in this series show how that translation works.

The ISA is also where hardware ends and software begins. Everything above it is software: apps, the operating system, the programs that translate code. Everything below it is hardware: the transistors, logic gates, adders, registers and control unit of the earlier chapters. A programmer can write for an ISA without knowing anything about the circuits underneath, and a chip designer can build circuits that obey the ISA without knowing which programs will run on them.

SimplePC's ISA has only 13 instructions. That sounds too few to do anything serious, but it is enough. In 1936 the mathematician Alan Turing described a very simple imaginary machine and argued that it could carry out any calculation that can be done by following exact rules.

> [!DEFINITION] Turing complete
> A machine is Turing complete if, given enough memory and time, it can compute anything that any other computer can compute. A tiny Turing-complete machine and a supercomputer differ in speed and in how much memory they have; the set of problems they can solve in principle is the same.

SimplePC has the ingredients that make a machine Turing complete: it can do arithmetic, read and write memory, and choose what to do next according to a comparison. If its memory were unlimited, it could in principle work out anything your laptop can, only far more slowly.

<Quiz id="q1" />

## SimplePC's instruction format {#format}

Before the CPU can obey an instruction it has to fetch it from memory, and before it can be stored in memory, an instruction has to be written as bits. The instruction format says how.

> [!DEFINITION] Instruction format
> The meaning given to each bit position of an instruction: which bits hold the operation, which hold register numbers, and which hold a number.

SimplePC's RAM has 256 bytes, at addresses 0 to 255, as in [the chapter that introduced SimplePC](/inside-the-cpu-simplepc). Every SimplePC instruction is **16 bits long**, which is two bytes, and those two bytes sit at two neighbouring addresses. The first instruction of a program fills addresses 0 and 1, the second fills addresses 2 and 3, the third fills 4 and 5, and so on. A fetch reads both bytes, and the PC moves forward by 2:

$$\text{PC} \leftarrow \text{PC} + 2.$$

### The exact notation from here on {#notation}

The two previous chapters wrote SimplePC instructions in a relaxed shorthand and gave each instruction a single address. The machine is the same; from this chapter on, instructions are written in their exact form.

| Shorthand used so far | Exact form | Meaning |
|---|---|---|
| LOAD R0, 15 | LOAD R0, #15 | put the constant 15 into R0 |
| (a load from memory, in words) | LOAD R0, [45] | copy the byte at address 45 into R0 |
| STORE R0, 45 | STORE R0, [45] | copy R0 into memory at address 45 |
| JUMP 3 | JMP 6 | continue with the instruction that starts at address 6 |

The mark # means "this is a constant", and square brackets mean "this is a memory address". The shorthand LOAD R0, 15 always meant the constant form, LOAD R0, #15. The jump changes its number because addresses now count bytes: the instruction that was fourth in the program (shorthand address 3) now starts at byte 6. The instruction's name JUMP also becomes the shorter JMP. One more change, about which instructions set the flags, comes with the CMP instruction below.

### Four fields in 16 bits {#fields}

Why 16 bits? With 8 bits per instruction there would be no room. Four bits to choose the operation and three to name one register already make 7, leaving a single bit, too little even for a second register. With 32 bits there would be room for everything and plenty to spare, but every instruction would use 4 of the machine's 256 bytes, so programs would fill memory twice as fast, and the spare bits would still be fetched every time. Sixteen bits are enough for an operation and three registers, or an operation, a register and a small number, and a 256-byte memory can hold up to 128 such instructions. Real processors use longer instructions, typically 32 bits on the ARM processors in phones, because they have many more operations and registers to name. The principle is the same.

The 16 bits are split into four fields. As in [counting in binary](/counting-in-binary), bit positions are numbered from the right: bit 0 is the 1s place and bit 15 is the leftmost bit.

| Bits | Width | Field | Holds |
|---|---|---|---|
| 15 to 12 | 4 | Opcode | the operation |
| 11 to 9 | 3 | Rd | the destination register |
| 8 to 6 | 3 | Rs1 | the first source register |
| 5 to 0 | 6 | Rs2/Imm | a second register, or a number |

The widths add up to the whole instruction: $4 + 3 + 3 + 6 = 16$.

![A wide bar divided into four coloured fields, with bit numbers above each boundary: Opcode in bits 15 to 12, 4 bits wide; Rd in bits 11 to 9, 3 bits; Rs1 in bits 8 to 6, 3 bits; and Rs2 or Imm in bits 5 to 0, 6 bits. Under the bar, two strips show the two ways the last field is used: either Rs2 in bits 5 to 3 followed by three unused bits, or a single 6-bit number from 0 to 63.](figures/format.svg)

*Figure 1. The SimplePC instruction format. The last field is used in one of two ways.*

> [!DEFINITION] Opcode
> Short for operation code: the number, in the first field of an instruction, that says which operation the instruction asks for.

**Opcode.** Four bits can form $2^4 = 16$ different patterns, so SimplePC has room for at most 16 different opcodes.

**Rd.** Three bits form $2^3 = 8$ patterns, from 000 to 111, exactly one for each of the registers R0 to R7. A register is named by its number in binary, so R5 is written 101 and R2 is written 010.

**Rs1.** The first register that the instruction reads. A source register is only read; its value does not change.

**Rs2/Imm.** The last six bits do one of two jobs. In an instruction that works on three registers, such as ADD, bits 5 to 3 hold the second source register and bits 2 to 0 are unused. In an instruction that needs a number, such as loading a constant or naming a memory address, all six bits hold that number. Six bits hold values from 0 up to $2^6 - 1 = 63$.

> [!DEFINITION] Immediate
> A constant stored inside the instruction itself. The CPU has the value the moment the instruction is fetched, with no extra trip to memory, which is where the name comes from.

The same six bits can therefore mean two different things. Take the pattern 001000. Read as a register field, bits 5 to 3 are 001, so it names R1, and the last three bits are the unused zeros. Read as a number, 001000 is 8. The bits alone do not say which reading is right. The opcode does: the decoder looks at the opcode first, and the opcode tells it how to read the rest.

Not every instruction needs every field. HALT needs only its opcode, so its other 12 bits are all 0. NOT works on a single source, so its Rs2 field is all 0. The unused bits are still there, because every instruction is exactly 16 bits long; they are simply filled with zeros and ignored.

### How decode splits an instruction {#decode-wires}

After a fetch, the instruction register holds all 16 bits. Decoding is then mostly a matter of wiring. Bits 15 to 12 run to the control unit, which works out what this operation needs. Bits 11 to 9 choose which register will receive a result, and bits 8 to 6 choose which register is read first. The low six bits run to two places at once: bits 5 to 3 can choose a second register to read, and all six bits can be passed on as a number. A [multiplexer](/multiplexers-decoders-and-latches), steered by the control unit according to the opcode, picks which of the two the rest of the machine receives.

![The instruction register at the top, showing its four fields. Arrows lead down from each field: the opcode to the control unit, Rd to a box labelled register to write, Rs1 to a box labelled register to read. The last field splits into two arrows, one to a box labelled register, bits 5 to 3, and one to a box labelled number, all 6 bits. Both of those feed a multiplexer whose output goes on to the ALU, and a dashed arrow from the control unit to the multiplexer is labelled the opcode decides.](figures/decode.svg)

*Figure 2. Decoding is wiring: each field goes where it is needed, and the opcode decides how the last field is used.*

Because every instruction has exactly the same length, the CPU always fetches exactly 2 bytes, and the next instruction always begins exactly 2 bytes later. The PC update never changes, and the decoder always finds each field in the same place. If instructions had different lengths, the CPU would have to decode part of each instruction just to learn how many bytes to fetch and where the following instruction starts. ARM processors use fixed-width instructions for the same reason.

> [!DEEPER] Going deeper
> The x86 family took the other path. Its instructions vary in length from 1 to 15 bytes, so common instructions can be short and rare ones can carry many details. The price is a harder fetch and decode: the processor has to examine the first bytes of an instruction before it knows where the next one begins. Modern x86 chips spend a noticeable share of their circuitry just finding instruction boundaries quickly.

<Quiz id="q2" />

<Quiz id="q3" />

## The thirteen SimplePC instructions {#instruction-set}

Every instruction has three names: an opcode number, the bit pattern of that number, and a short word for people to read.

> [!DEFINITION] Mnemonic
> A short, easy-to-remember name for an instruction, such as ADD or JMP. The word comes from the Greek for "aid to memory". Mnemonics exist for people; the CPU only ever sees the bits of the opcode.

| Opcode | Bits | Written form | What it does |
|---|---|---|---|
| 0 | 0000 | LOAD Rd, #imm | Rd gets the constant imm |
| 1 | 0001 | LOAD Rd, [addr] | Rd gets the byte at addr |
| 2 | 0010 | STORE Rs, [addr] | the byte at addr gets Rs |
| 3 | 0011 | ADD Rd, Rs1, Rs2 | Rd gets Rs1 + Rs2 |
| 4 | 0100 | SUB Rd, Rs1, Rs2 | Rd gets Rs1 − Rs2 |
| 5 | 0101 | AND Rd, Rs1, Rs2 | Rd gets Rs1 AND Rs2 |
| 6 | 0110 | OR Rd, Rs1, Rs2 | Rd gets Rs1 OR Rs2 |
| 7 | 0111 | NOT Rd, Rs1 | Rd gets Rs1 with its bits flipped |
| 8 | 1000 | CMP Rs1, Rs2 | set the flags Z and N |
| 9 | 1001 | JMP addr | continue at addr |
| 10 | 1010 | JZ addr | if Z is 1, continue at addr |
| 11 | 1011 | JN addr | if N is 1, continue at addr |
| 12 | 1100 | HALT | stop |

The thirteen instructions use opcodes 0 to 12. Of the 16 possible opcodes, three (13, 14 and 15) are unused, which leaves room to add instructions in a later version of the machine. LOAD appears twice: it is really two instructions with two opcodes, and the mark # or the brackets in the written form tell you which one is meant.

![Three stacked boxes, each instruction shown with its opcode. Data movement, 3 instructions: 0 LOAD Rd, #imm, 1 LOAD Rd, [addr] and 2 STORE Rs, [addr]. Arithmetic and logic, 6 instructions: 3 ADD, 4 SUB, 5 AND, 6 OR, 7 NOT and 8 CMP. Control flow, 4 instructions: 9 JMP, 10 JZ, 11 JN and 12 HALT.](figures/categories.svg)

*Figure 3. SimplePC's thirteen instructions in three groups.*

### Moving data: LOAD and STORE {#data-movement}

The ALU only ever works on registers. Values come into the registers from memory with LOAD and go back out with STORE, and these are the only instructions that move data between memory and the registers. LOAD R1, [50] copies the byte at address 50 into R1; STORE R1, [50] copies R1 back to address 50. LOAD R1, #50, with the # mark, has nothing to do with memory at all: it puts the number 50 itself into R1.

There is a blind spot. An address is carried in the 6-bit field, and no LOAD or STORE can name an address above 63. Of the 256 bytes of RAM, only the 64 addresses from 0 to 63 can be reached for data. The other 192 addresses, from 64 to 255, which is three quarters of the memory, can never be read or written by a SimplePC program. (They can still hold instructions, because the PC can point anywhere, as the jumps below show.)

> [!DEFINITION] Register-indirect addressing
> A way of naming a memory address by keeping it in a register: the instruction says "use the address stored in R3" instead of carrying the address in its own bits. Because a register can hold a larger number than a 6-bit field, it can reach the whole memory.

Real ISAs remove the blind spot with register-indirect addressing. SimplePC leaves it out to stay small and easy to trace.

### Arithmetic and logic {#alu-instructions}

ADD, SUB, AND, OR and NOT take their inputs from registers and put their result in a register. None of them can reach into memory. To add a number stored at address 50 to R0, a program needs two instructions: LOAD R1, [50] brings the number into a register, and ADD R0, R0, R1 does the sum. This is a deliberate choice. If each instruction does one small job, and only LOAD and STORE touch memory, the hardware stays simple and every instruction can run quickly.

AND and OR use the gates of [the logic gates chapter](/logic-gates-and-boolean-logic) on each pair of bits, one position at a time. Suppose R0 holds 11001010 and R1 holds 10101111.

| | Bits | Decimal |
|---|---|---|
| R0 | 11001010 | 202 |
| R1 | 10101111 | 175 |
| AND R2, R0, R1 gives R2 | 10001010 | 138 |
| OR R3, R0, R1 gives R3 | 11101111 | 239 |

AND puts a 1 only in the positions where both R0 and R1 have a 1, and OR puts a 1 wherever at least one of them does. NOT needs only one input: NOT R4, R0 flips every bit of R0 and gives 00110101, which is 53. Its Rs2 field is not used and holds zeros.

### Comparing: CMP and the flags {#cmp}

> [!DEFINITION] Flags
> One-bit registers that record the result of the most recent comparison. SimplePC has two. The **zero flag Z** is 1 when the two compared values are equal and 0 otherwise. The **negative flag N** is 1 when the first value is smaller than the second and 0 otherwise.

CMP Rs1, Rs2 compares two registers and sets both flags. It writes no general register: Rs1 and Rs2 keep their values, and the only change is in Z and N. Three comparisons show every case.

| R0 | R1 | Meaning | Z | N |
|---|---|---|---|---|
| 7 | 12 | first smaller | 0 | 1 |
| 9 | 9 | equal | 1 | 0 |
| 12 | 7 | first larger | 0 | 0 |

The name "negative" comes from how the comparison is done. The CPU works out Rs1 − Rs2 without keeping the answer, and if that answer would be below zero, the first value must have been smaller. For 7 and 12 the difference would be −5, so N becomes 1. SimplePC's registers only hold the whole numbers 0 to 255, so N has nothing to do with negative numbers stored in registers. It records one fact: the first value was smaller. When the two values are equal, the difference is exactly zero, so Z is 1 and N is 0.

The flags keep their values until the next CMP. In SimplePC's exact instruction set, only CMP changes the flags; ADD, SUB, loads, stores and jumps leave them as they were. The previous chapter's simpler model let SUB set the zero flag as a side effect. In the exact set, a program that wants to test whether a count has reached 0 keeps 0 in a register and compares the count with it.

### Jumping: JMP, JZ and JN {#jumps}

Without jumps, the CPU runs down memory in a straight line, one instruction after another, and carries on into whatever bytes come after the program. Jumps change where the next instruction comes from.

- **JMP addr** always writes addr into the PC.
- **JZ addr**, read "jump if zero", writes addr into the PC if Z is 1. If Z is 0 it does nothing, and the next instruction in memory runs.
- **JN addr**, read "jump if negative", does the same with N.

> [!DEFINITION] Conditional jump
> A jump that changes the PC only when a condition holds. In SimplePC the condition is a flag, so a conditional jump acts on the result of the most recent CMP.

CMP and the conditional jumps work as a team: CMP asks the question and records the answer in the flags, and JZ or JN reads the answer and acts on it. A JZ with no CMP before it reads whatever an earlier comparison left behind, or the flags' starting zeros, so its decision says nothing about the values the program cares about.

A phone that warns you when its battery runs low makes this kind of decision. Suppose R0 holds the battery level, 15 per cent, and R1 holds the warning level, 20. Two instructions at addresses 4 and 6 decide:

| Address | Instruction | Effect |
|---|---|---|
| 4 | CMP R0, R1 | 15 < 20, so N = 1 and Z = 0 |
| 6 | JN 30 | N = 1, so the PC becomes 30 |

At address 30 the program would show the warning. With a level of 60 instead, the comparison gives N = 0, the JN does nothing, and the CPU carries on at address 8. The same two instructions make the decision whatever the level is; only the flags change.

### Stopping: HALT {#halt}

HALT stops the fetch-decode-execute cycle, and nothing more is fetched until the machine is reset. Every program should end with a HALT. Without one, the CPU would fetch the bytes that follow the last instruction, which might be data or leftover bit patterns, and carry them out as instructions.

<Quiz id="q4" />

<Quiz id="q5" />

## Machine code: instructions as bits {#machine-code}

> [!DEFINITION] Machine code
> Instructions written as the bit patterns the CPU reads from memory, often shown in hexadecimal to keep them short.

The CPU never sees the word ADD or the letters R2. It sees 16 bits. Turning an instruction into those bits always follows the same recipe.

1. Look up the opcode and write it in 4 bits.
2. Write each register number in 3 bits.
3. Write the constant or address in 6 bits (12 bits for a jump, as explained below).
4. Place the fields side by side in the order of the format, and fill every unused field with zeros.
5. For a shorter form, split the 16 bits into four groups of four and write each group as one [hexadecimal](/bytes-hex-text-and-images) digit.

### Encoding ADD R2, R0, R1 {#encode-add}

| Field | Holds | Bits |
|---|---|---|
| Opcode | ADD, opcode 3 | 0011 |
| Rd | R2 | 010 |
| Rs1 | R0 | 000 |
| Rs2 | R1 | 001 |
| unused | nothing | 000 |

Put side by side, the fields give 0011010000001000. As two bytes this is 00110100 followed by 00001000. In groups of four, 0011 0100 0000 1000 are the hex digits 3, 4, 0 and 8, so the instruction is 0x3408 in hex. The first byte, 0x34, is stored at the lower of the instruction's two addresses. The easiest mistake here is to stop after Rs2 and forget the three unused zeros at the end; without them the pattern is only 13 bits long and every field would slide out of place.

![Sixteen bit cells in a row holding 0011010000001000, with bit numbers 15 and 0 at the ends. Brackets under groups of cells label them: Opcode ADD under the first four, Rd R2 under the next three, Rs1 R0 under the next three, Rs2 R1 under the next three and unused under the last three. Below, the same bits are grouped in fours as 0011, 0100, 0000 and 1000, with the hex digits 3, 4, 0 and 8 under them, and the result 0x3408 at the bottom.](figures/encode-add.svg)

*Figure 4. ADD R2, R0, R1 becomes 0x3408 in hex.*

### Four more encodings {#encode-more}

**LOAD R5, #42.** The opcode is 0, which is 0000. Rd is R5, which is 101. LOAD does not use Rs1, so that field is 000. The constant 42 is $32 + 8 + 2$, which in 6 bits is 101010. The instruction is 0000101000101010, or 0x0A2A in hex.

**JZ 10.** A jump names no registers, so the three fields after the opcode are merged into one 12-bit address in bits 11 to 0. Twelve bits can count up to 4095, far more than the 256 addresses of the machine, so a jump can reach any instruction in memory. The opcode is 10, which is 1010, and 10 written in 12 bits is 000000001010. The instruction is 1010000000001010, or 0xA00A in hex. The common mistake is to squeeze a jump address into 6 bits, as if it were a LOAD.

**STORE R3, [48].** STORE writes its source register in the Rd position, even though STORE reads that register instead of writing it. The opcode 2 tells the CPU to read the register named there. So the fields are 0010 for the opcode, 011 for R3, 000 for the unused Rs1, and 110000 for the address 48, which is $32 + 16$. The instruction is 0010011000110000, or 0x2630 in hex.

**CMP R0, R2.** CMP has no destination, so Rd is 000. Rs1 is R0, which is 000, and Rs2 is R2, which is 010 in bits 5 to 3, followed by the three unused zeros. The instruction is 1000000000010000, or 0x8010 in hex.

| Instruction | Machine code | Hex |
|---|---|---|
| ADD R2, R0, R1 | 0011 0100 0000 1000 | 0x3408 |
| LOAD R5, #42 | 0000 1010 0010 1010 | 0x0A2A |
| JZ 10 | 1010 0000 0000 1010 | 0xA00A |
| STORE R3, [48] | 0010 0110 0011 0000 | 0x2630 |
| CMP R0, R2 | 1000 0000 0001 0000 | 0x8010 |

### Reading machine code back {#decode}

Decoding runs the recipe backwards: split off the opcode, look it up, and let the opcode say how to read the other twelve bits. Try it on the two bytes 0x4C and 0x88, stored one after the other.

> [!SOLUTION] Show solution
> 1. Write each hex digit as four bits: 0x4C88 is 0100 1100 1000 1000.
> 2. The first four bits, 0100, are opcode 4, which is SUB. SUB works on three registers, so the rest is read as Rd, Rs1, Rs2 and three unused bits.
> 3. Regroup the remaining twelve bits as 110 010 001 000.
> 4. Rd is 110, which is R6. Rs1 is 010, which is R2. Rs2 is 001, which is R1. The last three bits are the unused zeros.
> 5. The instruction is SUB R6, R2, R1: R6 becomes R2 − R1.

### Programs are numbers {#numbers}

A program in memory is a row of bytes and nothing more. The two bytes 0x34 and 0x08 are the instruction ADD R2, R0, R1 when the CPU fetches them. The same two bytes could just as well be the single number 13320, or the two separate numbers 52 and 8, or part of a photo. Nothing in the bits says which. The CPU treats them as an instruction only because the PC points at them.

The meaning comes from people. The designers of the ISA decided that 0011 in the first four bits means ADD, and a programmer decided to put that instruction at that address. The hardware follows its rules mechanically: fetch the two bytes the PC points to, split them into fields, do what the opcode says.

<Quiz id="q6" />

<Quiz id="q7" />

## Going further {#going-further}

Encoding instructions by hand is slow, and a single wrong bit changes the meaning of an instruction without any warning. The next chapter, [Assembly Language: Your First SimplePC Programs](/assembly-language-first-programs), lets a program do the encoding, and uses the thirteen instructions to write and trace complete programs, including a loop and a choice between two paths. The computer organization series covers the same ideas for real processors: [the instruction set architecture](/demystifying-instruction-set-architecture) of a real machine, the [instruction formats of MIPS](/mips-instruction-set-architecture) with their fields and encodings, and a [design study of a 16-bit instruction set](/design-a-16-bit-instruction-set) that works out how to share 16 bits among many more instructions.
