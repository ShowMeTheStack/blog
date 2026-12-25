---
title: "Assembly Language: Your First SimplePC Programs"
slug: "assembly-language-first-programs"
date: "2026-12-24"
updated: "2026-12-24"
description: "How assembly language lets people write machine instructions as readable lines, what an assembler does with them, and three complete SimplePC programs traced cycle by cycle: an addition, a loop and a choice between two numbers."
tags: [how-computers-work, simplepc, assembly-language, assembler, machine-code, loops, flags, conditional-jump, tracing]
series: "how-computers-work"
series_order: 17
teaches: [hcw-assembly-language, hcw-assembler, hcw-load-compute-store-halt, hcw-program-trace, hcw-loop-as-backward-jump, hcw-if-then-else-with-flags]
mentions: [punched-cards, edsac, compiler, infinite-loop, labels]
prerequisites: [instruction-sets-and-machine-code, the-cpu-at-work-and-speed-tricks, inside-the-cpu-simplepc]
merged_from: []
---

The [previous chapter](/instruction-sets-and-machine-code) turned SimplePC instructions into bits by hand: look up the opcode, write each register number in three bits, write the constant or address in six, and join the pieces into one 16-bit word. Doing that once is a good exercise. Doing it for every line of a program is slow, and a single wrong bit gives a different instruction. This chapter introduces the readable notation that programmers use instead, the small program that converts it into machine code, and then three complete SimplePC programs. You will trace each of them by hand, one cycle at a time, and see that a loop and a decision are made from the same few instructions as a simple addition.

## Assembly language: instructions you can read {#assembly}

The first electronic computers were programmed in binary. People wrote each instruction as a pattern of 0s and 1s and punched it as holes into cards or paper tape, which the machine read in. A program of a few hundred instructions meant thousands of digits copied by hand, and a hole in the wrong place changed an instruction into a different one without any warning. Finding that mistake meant reading the digits again, one by one.

By the early 1950s programmers had found a better way. They wrote each instruction as a short code made of letters and decimal numbers, and let the computer itself translate those codes into binary as it read them. The team that built the EDSAC computer at Cambridge described this method in 1951, in one of the first books about programming. The notation became known as assembly language.

> [!DEFINITION] Assembly language
> Assembly language is a way of writing machine instructions as text. Each line names one instruction with a short word, its mnemonic, followed by its registers, constants and addresses in ordinary notation. One line of assembly stands for exactly one machine instruction.

The four-line SimplePC program below is written in assembly. It subtracts 4 from 9.

| Address | Assembly | What it does |
|---|---|---|
| 0 | LOAD R0, #9 | put the constant 9 into register R0 |
| 2 | LOAD R1, #4 | put the constant 4 into register R1 |
| 4 | SUB R2, R0, R1 | R2 becomes R0 minus R1, which is 5 |
| 6 | HALT | stop |

Each line is one instruction, and the addresses go up by 2 because every SimplePC instruction is 16 bits, two bytes of memory. The first instruction fills addresses 0 and 1, the second fills 2 and 3, and so on. The same notation from the previous chapter applies: `#9` is the constant 9 stored inside the instruction, and `[40]` would mean "memory address 40". The CPU chapters wrote LOAD R0, 5 as a shorthand; that shorthand meant the constant form, LOAD R0, #5.

Assembly language is a more comfortable way to write the same instructions, and it adds no new powers. Every line still matches one instruction from SimplePC's list of thirteen, and a program in assembly can do only what the machine's instructions can do. Languages such as Python or C, which later chapters describe, are different: one line of them can turn into many machine instructions.

## What the assembler does {#assembler}

The CPU cannot read the letters "SUB". It can only fetch 16-bit patterns from memory and decode them. Something has to turn the text into bits before the program runs.

> [!DEFINITION] Assembler
> An assembler is the translator between the two forms: a program whose input is assembly text and whose output is machine code. It reads one line at a time, looks up the parts in fixed tables, writes the bits of each field and stores the two bytes of the finished instruction.

The assembler follows exactly the recipe you used by hand in the previous chapter. For the line SUB R2, R0, R1 it does this:

1. Read the mnemonic, SUB, and look it up in the opcode table. SUB is opcode 4, which is 0100 in four bits.
2. Read the first register, R2. Drop the letter R, read the digit 2 and write it in three bits: 010. This is the destination field Rd.
3. Read the second register, R0, and write 000 for the field Rs1.
4. Read the third register, R1. It goes in the top three of the last six bits as 001, and the three bits below it are unused, so the last field is 001000.
5. Join the fields in order to get 0100 010 000 001000, which is 0100010000001000, or 0x4408 in hexadecimal. Store the first eight bits, 01000100 (the high byte), at the lower address and the last eight bits, 00001000 (the low byte), at the next address, and move on to the next line.

Every step is mechanical. The assembler looks up each part and copies the bits. It has no idea what the program is for and does not rearrange anything to make it faster. The opcode table it uses is part of SimplePC's instruction set; these are the entries this chapter needs.

| Instruction | What it does | Opcode | Opcode bits |
|---|---|---|---|
| LOAD Rd, #imm | put a constant (0 to 63) into Rd | 0 | 0000 |
| LOAD Rd, [addr] | copy the byte at a memory address into Rd | 1 | 0001 |
| STORE Rs, [addr] | copy register Rs into a memory address | 2 | 0010 |
| ADD Rd, Rs1, Rs2 | Rd becomes Rs1 plus Rs2 | 3 | 0011 |
| SUB Rd, Rs1, Rs2 | Rd becomes Rs1 minus Rs2 | 4 | 0100 |
| CMP Rs1, Rs2 | compare and set the flags Z and N | 8 | 1000 |
| JMP addr | jump to addr | 9 | 1001 |
| JZ addr | jump to addr if Z is 1 | 10 | 1010 |
| JN addr | jump to addr if N is 1 | 11 | 1011 |
| HALT | stop | 12 | 1100 |

![Three boxes stacked from top to bottom and joined by downward arrows. The top box holds the four lines of the subtraction program in assembly, each with its address. The middle box is the assembler, with the three steps it repeats. The bottom box holds the four 16-bit machine words, each split into its fields, beside the same addresses.](figures/assembler.svg)

*Figure 1. The assembler turns each line of text into one 16-bit machine word, in the same order and at the same addresses.*

Today hardly anyone writes whole programs in assembly. People write in languages such as Python or C, and a compiler translates that code down into assembly, which an assembler then turns into machine code. Reading assembly is still worth learning, because it shows what the processor is really asked to do, step by step.

<Quiz id="q1" />

<Quiz id="q2" />

## Our first program: adding two numbers {#first-program}

The first complete program adds 12 and 7 and leaves the answer in memory at address 40, where another program, or a person checking the memory, can find it. Registers sit inside the CPU and are overwritten all the time, so a result that matters is stored in memory before the program ends.

| Address | Assembly | Meaning |
|---|---|---|
| 0 | LOAD R1, #12 | put 12 into R1 |
| 2 | LOAD R2, #7 | put 7 into R2 |
| 4 | ADD R3, R1, R2 | R3 becomes R1 plus R2 |
| 6 | STORE R3, [40] | copy R3 into memory address 40 |
| 8 | HALT | stop |

The program has four parts. It loads the numbers it needs into registers, computes with them, stores the result in memory and halts. Almost every program you will meet follows that pattern of load, compute, store and halt, however long it is. Arithmetic in SimplePC happens only between registers, so the numbers must be in registers before ADD can use them, and the answer must be copied out to memory afterwards.

The final HALT matters as well. Without it the CPU would go on fetching from address 10, 12 and beyond, decoding whatever bytes happen to be there as if they were instructions.

### The machine code in memory {#first-bytes}

The assembler turns the five lines into five 16-bit words. Each row of this table splits a word into the fields the decoder reads.

| Address | Assembly | Opcode | Rd | Rs1 | Last 6 bits | Hex |
|---|---|---|---|---|---|---|
| 0 | LOAD R1, #12 | 0000 | 001 | 000 | 001100 | 0x020C |
| 2 | LOAD R2, #7 | 0000 | 010 | 000 | 000111 | 0x0407 |
| 4 | ADD R3, R1, R2 | 0011 | 011 | 001 | 010000 | 0x3650 |
| 6 | STORE R3, [40] | 0010 | 011 | 000 | 101000 | 0x2628 |
| 8 | HALT | 1100 | 000 | 000 | 000000 | 0xC000 |

Three details deserve a second look. In the two LOAD rows the last six bits hold the constant itself: 12 is 001100 and 7 is 000111. In the STORE row the register in the Rd position, R3, is the source of the copy, and the opcode tells the CPU to read it that way. HALT uses only its opcode, and its other twelve bits are zeros.

In memory each word becomes two bytes: the left eight bits, called the high byte, go at the lower address and the right eight bits, the low byte, go at the next address. Figure 2 shows the ten bytes that hold the program.

![A column of ten memory cells with addresses 0 to 9 on the left and eight binary digits in each cell. Brackets on the right group the cells in pairs, and each pair is labelled with the instruction it holds, from LOAD R1, #12 at addresses 0 and 1 down to HALT at addresses 8 and 9.](figures/memory.svg)

*Figure 2. The first program as it sits in memory. Every instruction takes two cells, high byte first.*

Nothing in those ten bytes says "this is an addition program". Address 1 holds 00001100, which is the number 12, and address 5 holds 01010000, which is the number 80. A byte is treated as an instruction only because the program counter points at it.

### Tracing the run {#first-trace}

> [!DEFINITION] Trace
> A trace is a table that follows a program one instruction at a time. Each row shows which address the CPU fetched from, which instruction it found there, and the registers and memory cells that matter after that instruction has run.

Before the program starts, the PC and every register hold 0, and so does address 40. In each cycle the CPU fetches the two bytes at the PC, adds 2 to the PC, decodes the fields and carries out the instruction. The PC column shows the address fetched in that cycle.

| Cycle | PC | Instruction | R1 | R2 | R3 | Mem[40] |
|---|---|---|---|---|---|---|
| start | 0 | (none yet) | 0 | 0 | 0 | 0 |
| 1 | 0 | LOAD R1, #12 | 12 | 0 | 0 | 0 |
| 2 | 2 | LOAD R2, #7 | 12 | 7 | 0 | 0 |
| 3 | 4 | ADD R3, R1, R2 | 12 | 7 | 19 | 0 |
| 4 | 6 | STORE R3, [40] | 12 | 7 | 19 | 19 |
| 5 | 8 | HALT | 12 | 7 | 19 | 19 |

In cycle 3 the ALU adds the 12 in R1 and the 7 in R2, and the 19 goes into R3. Cycle 4 is the only one that writes to memory: STORE copies R3 into address 40. The program finishes after five cycles with 19 at address 40.

At no point did the CPU know that it was adding two numbers for someone. It fetched patterns, split them into fields and switched on the parts of the CPU that those fields selected. The meaning of the program lives in the way the programmer arranged the instructions.

<Quiz id="q3" />

<Quiz id="q4" />

## Counting in twos: a loop {#loop}

The first program ran each instruction once, from top to bottom. Most useful work repeats something: add up every price on a receipt, check every letter of a word, redraw the screen many times a second. Writing the same instruction again for every repetition would make programs enormous. A loop runs the same instructions again instead.

SimplePC has no loop instruction. A loop is built from instructions you already know: a jump back to an earlier address sends the CPU through the same instructions again, and a compare followed by a conditional jump decides when to stop.

> [!DEFINITION] Loop
> A loop is a group of instructions that runs repeatedly because a jump at its end sends the program counter back to its start. It ends when a conditional jump sends the program counter past the loop instead.

The program in this section counts in twos, 0, 2, 4, 6, the way you might count pairs of shoes, and stores the final count at address 44. It needs three registers:

- R1 holds the count. It starts at 0.
- R2 holds the step, 2, which is added to the count on every pass.
- R3 holds the target, 6, where counting stops.

| Address | Assembly | Meaning |
|---|---|---|
| 0 | LOAD R1, #0 | count starts at 0 |
| 2 | LOAD R2, #2 | the step is 2 |
| 4 | LOAD R3, #6 | the target is 6 |
| 6 | CMP R1, R3 | compare the count with the target |
| 8 | JZ 14 | if they are equal, leave the loop |
| 10 | ADD R1, R1, R2 | add the step to the count |
| 12 | JMP 6 | go back to the compare |
| 14 | STORE R1, [44] | store the final count at address 44 |
| 16 | HALT | stop |

The loop is the four instructions at addresses 6 to 12. JMP 6 at the bottom jumps backward, so the CPU returns to the compare. JZ 14 near the top jumps forward, past the loop, once the count equals the target. The test comes before the addition, so the loop checks whether it is finished before it does any more work.

![A column of nine instruction boxes at addresses 0 to 16. The four boxes from address 6 to address 12 are shaded as the loop. An arrow on the left runs from JMP 6 at address 12 back up to CMP at address 6 and is labelled loop back. An arrow on the right runs from JZ 14 at address 8 down past the loop to STORE at address 14 and is labelled leave when Z is 1.](figures/loop.svg)

*Figure 3. The counting program in memory. The backward jump makes the loop and the forward jump ends it.*

### Tracing the loop {#loop-trace}

Recall from the previous chapter that CMP R1, R3 changes no register. It sets two one-bit flags: Z becomes 1 when R1 equals R3 and 0 otherwise, and N becomes 1 when R1 is less than R3 and 0 otherwise. Only CMP changes the flags; every other instruction leaves them as they were. Both flags start at 0. The last column shows the address the PC holds after the instruction, which is where the next fetch comes from.

| Cycle | PC | Instruction | R1 | Z | N | Next PC |
|---|---|---|---|---|---|---|
| 1 | 0 | LOAD R1, #0 | 0 | 0 | 0 | 2 |
| 2 | 2 | LOAD R2, #2 | 0 | 0 | 0 | 4 |
| 3 | 4 | LOAD R3, #6 | 0 | 0 | 0 | 6 |
| 4 | 6 | CMP R1, R3 | 0 | 0 | 1 | 8 |
| 5 | 8 | JZ 14 | 0 | 0 | 1 | 10 |
| 6 | 10 | ADD R1, R1, R2 | 2 | 0 | 1 | 12 |
| 7 | 12 | JMP 6 | 2 | 0 | 1 | 6 |
| 8 | 6 | CMP R1, R3 | 2 | 0 | 1 | 8 |
| 9 | 8 | JZ 14 | 2 | 0 | 1 | 10 |
| 10 | 10 | ADD R1, R1, R2 | 4 | 0 | 1 | 12 |
| 11 | 12 | JMP 6 | 4 | 0 | 1 | 6 |
| 12 | 6 | CMP R1, R3 | 4 | 0 | 1 | 8 |
| 13 | 8 | JZ 14 | 4 | 0 | 1 | 10 |
| 14 | 10 | ADD R1, R1, R2 | 6 | 0 | 1 | 12 |
| 15 | 12 | JMP 6 | 6 | 0 | 1 | 6 |
| 16 | 6 | CMP R1, R3 | 6 | 1 | 0 | 8 |
| 17 | 8 | JZ 14 | 6 | 1 | 0 | 14 |
| 18 | 14 | STORE R1, [44] | 6 | 1 | 0 | 16 |
| 19 | 16 | HALT | 6 | 1 | 0 | stops |

The PC column tells the story. It climbs 6, 8, 10, 12 and then drops back to 6, three times over. On each of those passes the count is still below the target, so the compare leaves Z at 0 and N at 1, and JZ 14 does not jump. In cycle 16 the count has reached 6, the compare finds two equal values and sets Z to 1 and N to 0, and in cycle 17 JZ 14 sends the PC forward to the STORE. Address 44 ends up holding 6.

The program is nine instructions long, but the CPU carried out 19 instructions. They add up like this:

$$3 + 3 \times 4 + 2 + 2 = 19.$$

There are 3 setup loads, then 3 passes through the four-instruction loop, then the final compare and jump that leave it, and finally STORE and HALT. Each extra pass costs four more instructions of running time and adds nothing to the length of the program. With a target of 60 the same nine instructions would run 30 passes and 127 instructions in total. SimplePC can hold constants only up to 63, but a real processor with wider registers and constants runs a loop with a billion passes from a program no longer than this one.

The CPU itself has no idea that it is in a loop. It fetches from wherever the PC points, and a jump is nothing more than an instruction that writes a new address into the PC. Every loop in every program, however it is written, comes down to this: a compare, a conditional jump that leaves, and a jump back.

> [!DEEPER] Going deeper
> Counting addresses by hand gets error-prone as programs grow. Insert one instruction near the top of the counting program and every address below it moves down by 2, so JZ 14 and JMP 6 would both point at the wrong instructions. Real assemblers let you write a name, called a label, on a line, such as "top:" before the CMP, and then write JMP top. The assembler works out the address of each label and fills in the numbers itself.

<Quiz id="q5" />

### A loop that never stops {#endless}

The exit test in the counting program asks one question: is the count exactly equal to the target? Suppose the target were 7 instead of 6, with the step still 2. The count goes 0, 2, 4, 6, 8 and never lands on 7, so Z never becomes 1 and JZ never leaves the loop. When the count passes 254, the next addition does not fit in eight bits and the count wraps round to 0, as you saw in the chapter on [overflow](/sound-negative-numbers-and-overflow). It then climbs through the same even numbers again. The CPU keeps going round the loop until someone switches it off, and the STORE and HALT are never reached.

> [!WARNING]
> A loop that ends only when two values become equal must be able to reach that value exactly. A safer test asks whether the count is still below the target, which in SimplePC is the N flag after CMP. Real programs that freeze often have this bug: a loop whose exit condition is never met.

<Quiz id="q6" />

## Choosing the larger of two numbers {#max}

The last program makes a decision. Two numbers, A and B, are already in memory: A at address 30 and B at address 31. The program must store the larger of them at address 32. A game deciding whether a new score beats the high score has the same task.

The plan has five steps:

1. Load A into R0 and B into R1.
2. Compare R0 with R1.
3. If A is less than B, jump to the code that stores B.
4. Otherwise store A, and jump past the code that stores B.
5. Halt.

| Address | Assembly | Meaning |
|---|---|---|
| 0 | LOAD R0, [30] | copy A from address 30 into R0 |
| 2 | LOAD R1, [31] | copy B from address 31 into R1 |
| 4 | CMP R0, R1 | compare A with B |
| 6 | JN 12 | if A is less than B, jump to 12 |
| 8 | STORE R0, [32] | store A as the answer |
| 10 | JMP 14 | skip the store of B |
| 12 | STORE R1, [32] | store B as the answer |
| 14 | HALT | stop |

These loads use the memory form, with square brackets: LOAD R0, [30] copies whatever byte sits at address 30, while LOAD R0, #30 would put the number 30 itself into R0. The program works for any two numbers placed at addresses 30 and 31.

![A flowchart. A box at the top loads A into R0 and B into R1. An arrow leads to a diamond that asks whether R0 is less than R1, using CMP and then JN. The arrow marked no goes left to a box that stores R0 at address 32. The arrow marked yes goes right to a box that stores R1 at address 32. Both boxes lead down to a final HALT box.](figures/max.svg)

*Figure 4. The decision in the maximum program. Exactly one of the two stores runs.*

With A = 9 and B = 4 the trace is:

| Cycle | PC | Instruction | R0 | R1 | Z | N | Mem[32] |
|---|---|---|---|---|---|---|---|
| 1 | 0 | LOAD R0, [30] | 9 | 0 | 0 | 0 | 0 |
| 2 | 2 | LOAD R1, [31] | 9 | 4 | 0 | 0 | 0 |
| 3 | 4 | CMP R0, R1 | 9 | 4 | 0 | 0 | 0 |
| 4 | 6 | JN 12 | 9 | 4 | 0 | 0 | 0 |
| 5 | 8 | STORE R0, [32] | 9 | 4 | 0 | 0 | 9 |
| 6 | 10 | JMP 14 | 9 | 4 | 0 | 0 | 9 |
| 7 | 14 | HALT | 9 | 4 | 0 | 0 | 9 |

9 is not less than 4, so the compare leaves N at 0 and JN 12 does not jump. The CPU stores A, and then JMP 14 carries it over the instruction at address 12, which never runs. The answer, 9, is at address 32 after seven cycles.

With A = 5 and B = 11 the other path runs. The compare finds 5 less than 11 and sets N to 1, JN 12 jumps straight to address 12 in cycle 4, the CPU stores 11 in cycle 5 and halts in cycle 6. This time the instructions at addresses 8 and 10 are the ones skipped.

Two details are easy to get wrong. The first is the JMP at address 10. Without it, after storing A the CPU would carry on to the next instruction, the store of B, and replace the right answer with the wrong one: with A = 9 and B = 4, address 32 would end up holding 4. The second is the case of equal numbers. With A = B = 6 the compare sets Z to 1 and N to 0, JN does not jump, and the program stores A. That is correct, since either number is the larger.

> [!DEFINITION] If-then-else
> An if-then-else is a choice between two paths through a program. In assembly it is a compare followed by a conditional jump: one path is the instructions straight after the jump, and the other is the instructions at the jump's target. An unconditional jump at the end of the first path skips over the second.

When you write "if the score is higher than the high score" in a language such as Python, the compiler turns it into exactly this kind of compare and conditional jump. A thermostat that switches the heating on when the room is colder than 18 degrees makes the same kind of choice, and so does a phone deciding whether to show a low-battery warning.

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: the smaller of two numbers {#exercise}

Change the maximum program so that it stores the smaller of the two numbers at address 32 instead. Keep A at address 30 and B at address 31, and use the same eight addresses.

> [!SOLUTION] Show solution
> 1. The compare and the jump can stay as they are: after CMP R0, R1, the N flag is 1 exactly when A is less than B.
> 2. When A is less than B, A is the smaller number, so the instruction at the jump target, address 12, must store R0: STORE R0, [32].
> 3. When A is not less than B, B is the smaller one (or the two are equal), so the instruction at address 8 must store R1: STORE R1, [32].
> 4. Everything else stays: the two loads at 0 and 2, CMP R0, R1 at 4, JN 12 at 6, JMP 14 at 10 and HALT at 14.
>
> Swapping the two STORE instructions is the whole change. With A = 9 and B = 4 the program now stores 4, with A = 5 and B = 11 it stores 5, and with A = B = 6 it stores 6.

## Going further {#going-further}

The programs in this chapter could not do two things: call a piece of code from several places and come back, or show a result anywhere except in memory. The next chapter, [RISC and CISC, Stacks, Function Calls and Talking to Devices](/risc-cisc-stacks-and-io), adds both and compares SimplePC's design with the processors in phones and laptops. For assembly on a real processor, the RISC-V series starts with [registers and integer instructions](/riscv-registers-and-integer-instructions) and builds loops and decisions from [branches and jumps](/riscv-branches-jumps-and-calling-convention), and the computer organization series covers the [instruction set architecture](/demystifying-instruction-set-architecture) at an engineer's depth.
