---
title: "Inside the CPU: Meet SimplePC"
slug: "inside-the-cpu-simplepc"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a CPU is made of, why programs live in memory next to their data, and the fetch-decode-execute loop that every processor repeats, traced by hand on SimplePC, a tiny computer small enough to follow step by step."
tags: [how-computers-work, cpu, control-unit, bus, stored-program, simplepc, fetch-decode-execute, program-counter]
series: "how-computers-work"
series_order: 14
teaches: [hcw-cpu-components, hcw-control-unit, hcw-address-and-data-bus, hcw-stored-program-concept, hcw-simplepc-machine, hcw-program-counter-and-instruction-register, hcw-fetch-decode-execute, hcw-program-trace]
mentions: [stored-program-concept, fetch-execute-cycle, von-neumann-bottleneck]
prerequisites: [the-clock-and-the-alu, registers-addresses-and-ram, ssds-file-systems-and-the-data-journey]
merged_from: []
---

Over the last thirteen chapters we have built up a box of parts: switches that turn on and off, numbers written in bits, logic gates that make decisions, circuits that add, and memory that keeps values. A box of parts still does nothing on its own. This chapter adds the part that makes them work together, the central processing unit, and then watches it run a real program on a toy computer small enough to follow with a pencil.

## The parts we have, and the one that is missing {#parts}

The earlier chapters gave us these pieces, from the smallest to the largest.

- **Transistors**, tiny switches that electricity can turn on and off ([the transistor](/electricity-and-the-transistor)).
- **Binary**, a way to write any number, letter or colour as a row of 0s and 1s ([counting in binary](/counting-in-binary)).
- **Logic gates**, which combine bits to make simple decisions ([logic gates](/logic-gates-and-boolean-logic)).
- **Adders and the ALU**, circuits that do arithmetic and comparisons on whole numbers ([the ALU](/the-clock-and-the-alu)).
- **Memory**: a few fast registers, and a large RAM where every byte has its own address ([registers and RAM](/registers-addresses-and-ram)).

Picture a well-stocked kitchen. The transistors are like the atoms everything is made of. Logic gates are the knives and spoons, simple tools that each do one small job. The ALU is the stove, where ingredients actually change. Registers are the small bit of counter space right in front of you, where you keep the few things you are working with this minute. RAM is the pantry: much bigger, a few steps away, with every shelf labelled.

A kitchen full of equipment still makes no dinner. Somebody has to read the recipe, decide what comes next, fetch the right ingredients from the pantry, and turn on the right burner at the right moment. Our circuits have the same gap. The ALU can add, but nothing yet tells it *when* to add, or which two numbers to add, or where to put the answer. That missing piece, the one that reads instructions and drives every other part in the right order, is the **CPU**. In the kitchen picture it is the cook.

## What a CPU is {#cpu}

An **instruction** is one small, exact step that a computer can carry out, such as "add these two numbers" or "copy this value somewhere else". A **program** is a list of instructions, the way a recipe is a list of steps.

> [!DEFINITION] CPU (central processing unit)
> The part of a computer that carries out instructions. It takes an instruction, figures out what that instruction asks for, carries it out, and then goes on to the following instruction, again and again.

A modern CPU is a single chip of silicon, usually smaller than a postage stamp, that holds billions of transistors and carries out billions of instructions every second. Under all that size, its plan is short. A CPU has three main parts inside it and one connection to the outside.

**Registers.** These are the small, very fast storage spaces you met in the registers chapter: each one is a group of flip-flops holding one number. The CPU keeps the values it is working on right now in its registers.

**The ALU.** The arithmetic logic unit receives two numbers plus a control signal and hands back one answer. The control signal chooses the operation: add, subtract, a bitwise AND, and so on. Its inputs come from registers, and its result goes back into a register.

**The control unit.** This is the part that finally answers the question from the kitchen: who decides what happens when?

> [!DEFINITION] Control unit
> The part of the CPU that reads each instruction, works out what it asks for, and sends signals to the ALU, the registers and the memory telling each of them what to do and when.

A good way to think of the control unit is as the conductor of an orchestra. A conductor plays no instrument and makes no sound. Every musician still watches the conductor to know when to come in. In the same way, the control unit does no arithmetic of its own. When an instruction says "add", the control unit sets the ALU's control signal to "add", tells two registers to put their values on the ALU's inputs, and tells a third register to save the result. The adding itself happens in the ALU.

**The bus.** A CPU has to talk to RAM, which sits outside the chip. It does so over a bus.

> [!DEFINITION] Bus
> A bundle of wires shared by several parts of the computer to carry bits from one part to another. The **address bus** runs from the CPU out to RAM and says which byte the CPU wants. The **data bus** moves that byte itself, into the CPU or out of it.

Why does one bus go one way and the other both ways? Think about what each carries. Only the CPU ever chooses an address ("I want the byte at address 40"), so addresses flow out of the CPU and into RAM, and never back. Data, on the other hand, moves both ways: when the CPU reads, a value travels from RAM into the CPU, and when it writes, a value travels from the CPU into RAM.

![A block diagram. On the left a large box labelled CPU contains a control unit at the top, and below it an ALU and a column of registers R0, R1, R2 and R3. Dashed arrows run from the control unit down to the ALU and to the registers. On the right a tall box labelled RAM lists addresses 0, 1, 2 and 3, a gap, and address 255. Between the two boxes, an arrow labelled address bus points only from the CPU to RAM, and a double-headed arrow labelled data bus points both ways.](figures/cpu-and-ram.svg)

*Figure 1. The CPU and RAM. The control unit's signals (dashed) tell the ALU and the registers what to do; the address bus runs one way and the data bus both ways.*

This layout, a processor with registers, an ALU and a control unit, joined by buses to a separate memory, is the same in nearly every computer built since the 1940s, from room-sized early machines to the phone in your pocket. The parts became smaller and faster by enormous factors; the plan stayed.

<Quiz id="q1" />

## Programs stored in memory {#stored-program}

A CPU follows instructions. Where do those instructions come from, and where does it keep them?

The earliest electronic computers of the 1940s had no good answer. To give a machine a new job, its operators changed its wiring: they unplugged cables, plugged them into different sockets and reset rows of switches. Setting up a new problem could take days of work before the machine computed anything.

In 1945, the mathematician John von Neumann wrote a report on the design of a new machine that described a better way, building on discussions with J. Presper Eckert, John Mauchly and the rest of the team that built the ENIAC computer. Instead of being set by wires, the instructions would be written into the computer's memory, in the same memory that held the numbers being worked on.

> [!DEFINITION] Stored-program concept
> Instructions and data are kept together in one memory, and the CPU fetches the instructions from that memory and carries them out one at a time. Machines built this way are often called von Neumann machines.

This one idea changes what "a new job" means. To change what the computer does, you no longer touch the hardware at all; you put different bits into memory. The same chip runs your web browser, then a calculator, then a music player, then a game, and the only thing that changes between them is what sits in memory.

There is a surprising consequence hiding here. Memory has no way to tell an instruction from a number. Every byte is just eight bits. The byte at some address might be part of an instruction, the brightness of a pixel, or a letter of a message, and the memory treats all three the same. The bits become an instruction only because the CPU fetches them and decides to read them as one. Programs, in other words, are a kind of data.

You do this every time you install an app. While the app downloads, its program arrives over the network as plain data, the same kind of bits as a photo. It is written to storage as a file, as [the storage chapter](/ssds-file-systems-and-the-data-journey) described. When you open it, the file is copied into RAM, and only then does the CPU start fetching those bytes and treating them as instructions.

> [!DEEPER] Going deeper
> Because instructions and data share one memory and one path to the CPU, a stored-program machine often waits for memory: every instruction and every piece of data has to travel over the same bus. Computer architects call this the von Neumann bottleneck, and much of the cleverness in real processors, such as the [caches](/the-memory-hierarchy-and-caches) of an earlier chapter, exists to hide it. Some machines keep instructions and data in separate memories with separate buses, a design called the Harvard architecture; small microcontrollers often work this way.

<Quiz id="q2" />

## Meet SimplePC {#simplepc}

A real processor is far too big to follow by hand. For this chapter and the next few, we use a toy computer called **SimplePC**. It is tiny, but it is a stored-program machine with every part a real CPU has, so whatever we learn on it carries over.

**Eight registers.** SimplePC gives its programs eight registers for everyday use, called R0 through R7. Each one holds 8 bits, so it can hold any whole number from 0 to $2^8 - 1 = 255$. Registers are the fastest storage in the machine, and they are where the action happens: the ALU takes its two inputs from registers and puts its result into a register. You can think of them as the CPU's hands.

**256 bytes of RAM.** SimplePC's memory has 256 addresses, numbered 0 to 255, and each address holds one byte. A real computer has billions of bytes, but the idea is identical. Following the stored-program concept, this one memory holds both the program and its data.

**An ALU with five operations.** SimplePC's ALU can ADD, SUB (subtract), AND, OR and NOT. The last three work bit by bit, exactly like the gates in [the logic gates chapter](/logic-gates-and-boolean-logic): AND and OR combine two numbers one bit position at a time, and NOT flips every bit of a single number.

**Two special registers.** Besides R0 to R7, SimplePC has two registers that the CPU uses to keep its place.

> [!DEFINITION] Program counter (PC)
> A register that holds the **address** of the next instruction to fetch. In SimplePC it starts at 0, and each time an instruction is fetched, it moves forward by the size of one instruction.

> [!DEFINITION] Instruction register (IR)
> A register that holds the instruction the CPU is carrying out right now, copied in from memory.

To keep the first traces simple, this chapter writes each instruction as if it took up exactly one address, so moving the PC forward means adding 1. A later chapter in this series gives SimplePC's instructions their exact binary form, where each one takes two bytes; the ideas here do not change.

Back in the kitchen, the PC is your finger resting on the recipe, marking the step you will do next. The IR is the step you are reading aloud right now. Notice the difference between the two. The PC holds an *address*, a position in the recipe, while the IR holds the *instruction itself*, the words of the step. Mixing them up is the most common slip when people first trace a program.

![A diagram of SimplePC. On the left, the CPU box has the PC and IR side by side at the top, a band labelled control unit below them, then two columns of registers, R0 to R3 and R4 to R7, and at the bottom a trapezoid-shaped ALU with two inputs from the registers and a result output. On the right, RAM is drawn as a column of cells: addresses 0 to 4 hold instructions, address 40 holds data, and address 255 is the last cell. An address arrow runs from the CPU to RAM and a data arrow runs both ways.](figures/simplepc.svg)

*Figure 2. SimplePC: eight 8-bit registers, the PC and IR, the control unit, a five-operation ALU and 256 bytes of RAM that hold both program and data.*

The control unit sits between the PC and IR above and the registers and ALU below. It reads the IR and sends its signals down to the rest of the machine.

<Quiz id="q3" />

## The fetch-decode-execute cycle {#cycle}

Now the most important idea in this chapter, and arguably in the whole series. Everything a computer does, from showing a photo to running a game, comes from the CPU repeating one simple loop of three steps.

> [!DEFINITION] Fetch-decode-execute cycle
> The loop a CPU repeats for every instruction: **fetch** an instruction out of memory, **decode** it to learn what it wants, and **execute** it, then go round again. It is also called the instruction cycle.

**Fetch.** The CPU sends the address in the PC out on the address bus. RAM replies with the instruction stored there, which travels back on the data bus and is copied into the IR. Then the PC moves forward to the next instruction. In our one-address-per-instruction shorthand, this is the rule

$$\text{IR} \leftarrow \text{Mem}[\text{PC}], \qquad \text{PC} \leftarrow \text{PC} + 1.$$

Read the arrow as "becomes". Mem[PC] means the byte in memory at the address held in the PC; in the tables later in the chapter, Mem[40] means the byte at address 40. Notice that the PC moves forward *during the fetch*, before the instruction has been carried out. From that moment the PC already points at the following instruction.

**Decode.** An instruction is a pattern of bits, and those bits are divided into fields. One field says which operation to do (add, store, jump and so on). The other fields say what to do it to: which registers, which number, or which memory address. During decode, the control unit reads those fields and gets ready. It chooses the ALU operation, picks which registers to read and write, and decides whether memory will be read, written or left alone. Decode does no work on the data. It only works out what the work will be.

**Execute.** Now the work happens. What that means depends on the instruction:

- for an instruction that adds R0 and R1, the two values flow into the ALU and the sum is written into a register;
- for an instruction that copies the byte at some memory address into R3, the CPU reads that address and the byte lands in R3;
- for an instruction that says "jump to address 10", the CPU simply writes 10 into the PC.

That last case deserves a second look. A jump does nothing visible at the moment it executes; it just changes the PC. The effect shows up on the *next* fetch, which reads from address 10 instead of the following address. This is how a program can skip ahead, go back and repeat a step, or choose between two paths, and the next few chapters use it constantly.

**Repeat, until HALT.** After execute, the CPU goes straight back to fetch. The loop has no natural end. The only way a SimplePC program stops is a special HALT instruction; without one, the CPU keeps fetching and executing until the power goes off.

![A flowchart drawn as a loop. A rounded box at the top reads Start, PC = 0. An arrow leads down to three boxes in a column: Fetch, with the note IR gets Mem[PC], PC gets PC + 1; Decode, with the note read the fields, set up the signals; and Execute, with the note do the work. Below Execute a diamond asks: was it HALT? A No arrow runs up the left side back to Fetch. A Yes arrow leads right to a rounded box that reads Stop.](figures/cycle.svg)

*Figure 3. The fetch-decode-execute cycle. The loop runs until an instruction tells it to stop.*

The same loop happens when you follow a recipe for a cup of tea, written as six numbered steps on a card:

1. Fill the kettle.
2. Switch it on and wait for it to boil.
3. Put a tea bag in a mug.
4. Pour the hot water into the mug.
5. Wait 3 minutes.
6. Take out the tea bag. Done.

Your finger rests on a step (that is the PC). You read the step (fetch) and move your finger down to the next one. You work out what it wants, perhaps "pour" and "the mug" (decode). You do it (execute). Then you look back at the card. "Done" plays the part of HALT. The only real difference is speed: you take a minute or two per step, and a CPU does billions of steps in a second.

> [!IMPORTANT]
> There is no further hidden mechanism behind a running program. A computer that seems to be doing many things at once is still this loop, repeated very fast, over instructions that someone arranged in memory.

<Quiz id="q4" />

## Four instructions to start with {#instructions}

SimplePC understands a small set of instructions. To trace our first program we need only four of them. This chapter writes them in a relaxed shorthand; a later chapter gives the exact notation and the bits behind each one.

| Instruction | What it does, in plain words |
|---|---|
| LOAD R0, 12 | Put the number 12 into register R0. |
| ADD R2, R0, R1 | Add the values in R0 and R1 and put the sum in R2. |
| STORE R2, 40 | Copy the value in R2 into memory at address 40. |
| HALT | Stop the machine. |

Each one has a clear job.

- **LOAD** is how values get into the CPU. The value can be a number written right in the instruction, as here, or it can be read from a memory address. Either way, it ends up in a register where the ALU can reach it.
- **ADD** names three registers. The last two are the sources, the values to add, and the first is the destination, where the sum goes. The sources are only read, so they keep their values.
- **STORE** goes the other way: it sends a result from a register out to RAM, where it stays after the program is over.
- **HALT** ends the loop.

Notice how the two halves of the CPU's job meet here. LOAD and STORE move data between RAM and the registers over the bus. ADD works only on registers, through the ALU. SimplePC also has instructions to subtract, to jump and to compare values, and the next chapters bring them in as programs need them.

<Quiz id="q5" />

## Tracing a program cycle by cycle {#trace}

The next listing is a complete SimplePC program. It adds 12 and 9 and keeps the total in memory at address 40.

| Address | Instruction |
|---|---|
| 0 | LOAD R0, 12 |
| 1 | LOAD R1, 9 |
| 2 | ADD R2, R0, R1 |
| 3 | STORE R2, 40 |
| 4 | HALT |

The five instructions sit at addresses 0 to 4, one per address, and address 40 is a data byte that the program will fill in. Before we start, every register holds 0, the PC holds 0 so the first fetch reads address 0, the IR is empty, and address 40 holds 0.

> [!DEFINITION] Trace
> A record of the machine's state, here the PC, the IR, the registers and the memory cells that matter, written down after each cycle. Tracing by hand is how you check that a program does what you think it does.

We now play the part of the CPU and run the loop five times.

**Cycle 1.** *Fetch*: the PC holds 0, so the CPU reads address 0 and copies LOAD R0, 12 into the IR. The PC becomes 1. *Decode*: the control unit sees a LOAD, with destination R0 and the number 12. *Execute*: R0 becomes 12.

**Cycle 2.** *Fetch*: from address 1, LOAD R1, 9 goes into the IR, and the PC becomes 2. *Decode*: a LOAD into R1 of the number 9. *Execute*: R1 becomes 9.

**Cycle 3.** *Fetch*: from address 2, ADD R2, R0, R1 goes into the IR, and the PC becomes 3. *Decode*: the control unit sets the ALU to add, chooses R0 and R1 as inputs and R2 as the destination. *Execute*: the ALU computes $12 + 9 = 21$ and R2 becomes 21. R0 and R1 were only read, so they still hold 12 and 9.

![Cycle 3 of the trace, drawn as three stacked bands. The Fetch band shows PC 2 sending address 2 to RAM, the instruction ADD R2, R0, R1 arriving in the IR, and the PC changing from 2 to 3. The Decode band shows the control unit setting the ALU to ADD, with R0 and R1 as inputs and R2 as the destination. The Execute band shows R0 holding 12 and R1 holding 9 flowing into the ALU, and the result 21 flowing into R2.](figures/cycle3.svg)

*Figure 4. Cycle 3 up close: the fetch moves the PC from 2 to 3, decode sets up the ALU, and execute writes 21 into R2.*

**Cycle 4.** *Fetch*: from address 3, STORE R2, 40 goes into the IR, and the PC becomes 4. *Decode*: a store, from R2, to address 40. *Execute*: the CPU puts address 40 on the address bus and the value 21 on the data bus, and address 40 changes from 0 to 21.

**Cycle 5.** *Fetch*: from address 4, HALT goes into the IR, and the PC becomes 5. *Decode*: HALT. *Execute*: the machine stops.

The whole run fits in one table. Each row shows the state at the end of that cycle.

| Cycle | Fetched from | IR | PC | R0 | R1 | R2 | Mem[40] |
|---|---|---|---|---|---|---|---|
| start | | (empty) | 0 | 0 | 0 | 0 | 0 |
| 1 | 0 | LOAD R0, 12 | 1 | 12 | 0 | 0 | 0 |
| 2 | 1 | LOAD R1, 9 | 2 | 12 | 9 | 0 | 0 |
| 3 | 2 | ADD R2, R0, R1 | 3 | 12 | 9 | 21 | 0 |
| 4 | 3 | STORE R2, 40 | 4 | 12 | 9 | 21 | 21 |
| 5 | 4 | HALT | 5 | 12 | 9 | 21 | 21 |

Three things in this table catch almost everyone the first time.

**The PC is always one ahead.** In the row for cycle 3, the IR holds the instruction from address 2, but the PC already says 3. That is because the PC moved during the fetch, before execute. Even after HALT, the PC reads 5, the address after the last instruction.

**Registers keep their values unless an instruction names them as a destination.** R0 is set in cycle 1 and then stays 12 for the rest of the run. The ADD in cycle 3 reads it without changing it. R3 to R7 never appear in the program, so they hold 0 from start to finish.

**Memory changes only when a STORE says so.** The sum 21 exists in R2 from cycle 3 onwards, but address 40 still holds 0 until the STORE in cycle 4 copies it out. If the program had stopped after the ADD, the answer would never have reached memory.

> [!DEEPER] Going deeper
> What would happen without the HALT at address 4? The PC would move on to 5, 6, 7 and so on, and the CPU would fetch whatever bytes happen to be stored there and treat each one as an instruction, because memory cannot say "this byte is not code". Unless one of those bytes happened to stop it, the PC would eventually reach address 40, and the CPU would try to run the number 21 as an instruction. This is what people mean when they say a program "ran off the end", and it is one more side of the stored-program idea: the PC alone decides what counts as an instruction.

<Quiz id="q6" />

## A practice trace {#practice}

Now trace one yourself. This program adds three numbers, 6, 7 and 20, by keeping a running total in R2. It stores the result at address 41. Before it starts, every register, the PC and address 41 all hold 0.

| Address | Instruction |
|---|---|
| 0 | LOAD R0, 6 |
| 1 | LOAD R1, 7 |
| 2 | ADD R2, R0, R1 |
| 3 | LOAD R3, 20 |
| 4 | ADD R2, R2, R3 |
| 5 | STORE R2, 41 |
| 6 | HALT |

Fill in a trace table with the PC after each fetch, R0 to R3, and address 41. Then answer: how many cycles does the program run, what does the PC hold when it stops, and what value ends up at address 41? Look closely at address 4, where R2 is both a source and the destination.

> [!SOLUTION] Show solution
> 1. Each cycle fetches from the address in the PC and then adds 1 to it, so cycle $n$ fetches from address $n - 1$ and leaves the PC at $n$.
> 2. Cycles 1 and 2 load 6 into R0 and 7 into R1. Cycle 3 adds them: $6 + 7 = 13$, so R2 becomes 13.
> 3. Cycle 4 loads 20 into R3. Cycle 5 executes ADD R2, R2, R3. The ALU reads the old R2 and R3 first and writes the sum afterwards, so R2 becomes $13 + 20 = 33$. Using one register as both source and destination is how a running total works.
> 4. Cycle 6 stores 33 at address 41. Cycle 7 fetches HALT and stops.
>
> | Cycle | IR | PC | R0 | R1 | R2 | R3 | Mem[41] |
> |---|---|---|---|---|---|---|---|
> | 1 | LOAD R0, 6 | 1 | 6 | 0 | 0 | 0 | 0 |
> | 2 | LOAD R1, 7 | 2 | 6 | 7 | 0 | 0 | 0 |
> | 3 | ADD R2, R0, R1 | 3 | 6 | 7 | 13 | 0 | 0 |
> | 4 | LOAD R3, 20 | 4 | 6 | 7 | 13 | 20 | 0 |
> | 5 | ADD R2, R2, R3 | 5 | 6 | 7 | 33 | 20 | 0 |
> | 6 | STORE R2, 41 | 6 | 6 | 7 | 33 | 20 | 33 |
> | 7 | HALT | 7 | 6 | 7 | 33 | 20 | 33 |
>
> The program runs for 7 cycles, the PC ends at 7, and address 41 holds 33.

<Quiz id="q7" />

## Going further {#going-further}

We have traced programs that run straight down the page, one address after another. The next chapter, [The CPU at Work](/the-cpu-at-work-and-speed-tricks), runs a longer program, looks closely at what the PC and the clock do inside each cycle, and then shows the tricks that let real processors overlap and even guess at instructions to go faster. If you want the full engineering picture of the fetch and execute steps, with real buses, control signals and register transfers, the computer organization series covers it in [fetch and execution steps](/fetch-and-execution-steps).
