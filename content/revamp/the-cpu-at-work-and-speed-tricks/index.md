---
title: "The CPU at Work: Program Counter, Clock, Pipelining and Prediction"
slug: "the-cpu-at-work-and-speed-tricks"
date: "2026-12-24"
updated: "2026-12-24"
description: "How the program counter lets a program skip, repeat and decide, what the wires and the clock do inside one cycle, and the three tricks that make real processors fast: pipelining, branch prediction and superscalar execution."
tags: [how-computers-work, cpu, simplepc, program-counter, jumps, flags, loops, clock, pipelining, branch-prediction, superscalar]
series: "how-computers-work"
series_order: 15
teaches: [hcw-register-overwrite, hcw-jump-instruction, hcw-zero-flag-and-conditional-jump, hcw-loop-on-simplepc, hcw-cycle-hardware, hcw-clock-speed, hcw-pipelining, hcw-branch-prediction, hcw-superscalar, hcw-real-cpus-vs-simplepc]
mentions: [pipeline-flush, spectre, instruction-scheduler, latency-and-throughput, arm, x86]
prerequisites: [inside-the-cpu-simplepc, the-clock-and-the-alu, multiplexers-decoders-and-latches]
merged_from: []
---

The [previous chapter](/inside-the-cpu-simplepc) ran SimplePC programs that went straight down memory, one address after another, until they reached HALT. Useful programs repeat steps and make choices, and they run on processors that finish billions of instructions every second. This chapter first gives SimplePC programs that overwrite a register, skip an instruction and go round a loop. It then opens up one cycle to see the wires and the clock at work, and ends with the tricks that real processors use to go faster.

## Subtracting twice: a register that overwrites itself {#longer}

SimplePC's ALU can subtract as well as add. SUB R0, R0, R1 has the same shape as ADD: the last two registers are the sources and the first is the destination, so it means "R0 becomes R0 minus R1". The new thing is that R0 appears twice. It is read as a source and then written as the destination.

This program uses that instruction twice. Before it starts, every register, the PC and address 50 hold 0.

| Address | Instruction |
|---|---|
| 0 | LOAD R0, 20 |
| 1 | LOAD R1, 6 |
| 2 | SUB R0, R0, R1 |
| 3 | SUB R0, R0, R1 |
| 4 | STORE R0, 50 |
| 5 | HALT |

The first two instructions put 20 into R0 and 6 into R1. At address 2 the ALU reads the values R0 and R1 hold at that moment, 20 and 6, works out $20 - 6 = 14$, and writes 14 back into R0. The 20 is gone for good. At address 3 the very same instruction runs again, but now R0 holds 14, so the ALU works out $14 - 6 = 8$. The STORE copies the 8 out to address 50.

| Cycle | IR | PC | R0 | R1 | Mem[50] |
|---|---|---|---|---|---|
| start | (empty) | 0 | 0 | 0 | 0 |
| 1 | LOAD R0, 20 | 1 | 20 | 0 | 0 |
| 2 | LOAD R1, 6 | 2 | 20 | 6 | 0 |
| 3 | SUB R0, R0, R1 | 3 | 14 | 6 | 0 |
| 4 | SUB R0, R0, R1 | 4 | 8 | 6 | 0 |
| 5 | STORE R0, 50 | 5 | 8 | 6 | 8 |
| 6 | HALT | 6 | 8 | 6 | 8 |

Cycles 3 and 4 carry out the same instruction and get different answers. An instruction names registers, and the ALU works on whatever those registers hold when the instruction runs. The usual slip when tracing this program by hand is to subtract from 20 both times, forgetting that the first SUB has already changed R0. R1 is only read, so it keeps its 6 to the end.

Updating a register from its own old value is one of the most common things a program does. It is how a counter goes down, how a running total grows and how a score changes during a game. You may wonder how the ALU can read R0 and write R0 in the same instruction without mixing the old and new values. The answer is a matter of timing, and the section on the clock below gives it.

<Quiz id="q1" />

## The program counter decides what runs next {#pc}

All the instructions of a program sit in memory at once. Which of them runs, and in which order, is decided by a single register, the program counter. Every fetch reads the instruction at the address in the PC and then adds 1 to it, so on its own the PC walks down memory one address at a time. Without the PC the CPU would have no way of knowing where its next instruction is.

A jump changes that walk.

> [!DEFINITION] Jump
> An instruction that writes a new address into the PC. SimplePC's JUMP 3 means "take the next instruction from address 3". A jump does no arithmetic and changes no other register and no memory: setting the PC is its whole job.

The fetch has already moved the PC on by the time the jump executes, so the jump overwrites that value, and its effect shows up at the next fetch. This program has a jump at address 1.

| Address | Instruction |
|---|---|
| 0 | LOAD R0, 15 |
| 1 | JUMP 3 |
| 2 | LOAD R0, 99 |
| 3 | STORE R0, 45 |
| 4 | HALT |

| Cycle | Fetched from | IR | PC | R0 | Mem[45] |
|---|---|---|---|---|---|
| start | | (empty) | 0 | 0 | 0 |
| 1 | 0 | LOAD R0, 15 | 1 | 15 | 0 |
| 2 | 1 | JUMP 3 | 3 | 15 | 0 |
| 3 | 3 | STORE R0, 45 | 4 | 15 | 15 |
| 4 | 4 | HALT | 5 | 15 | 15 |

In cycle 2 the fetch moves the PC from 1 to 2, and then the jump replaces the 2 with a 3. That is why the PC column shows 3 after cycle 2, and why cycle 3 fetches from address 3. The instruction at address 2 is never fetched, so it never runs, and R0 still holds 15 when the STORE copies it to address 45. The number 99 sits in memory for the whole run without ever reaching a register. An instruction affects the machine only if the PC reaches it.

Jumps give programs three new abilities.

- **Skipping.** A jump to a later address passes over the instructions in between, as in this program.
- **Repeating.** A jump back to an earlier address makes the CPU run the same instructions again. That is a loop.
- **Deciding.** A jump that happens only when some condition holds lets a program take one of two paths.

The first two need nothing more than JUMP. Deciding needs a way for the program to ask a question, which is the subject of the next section.

<Quiz id="q2" />

## Decisions and loops: the zero flag {#loops}

To decide, the CPU has to remember something about the calculation it has just done. SimplePC keeps one bit for this.

> [!DEFINITION] Flag
> A one-bit register that the ALU sets as a side effect of each calculation. SimplePC's zero flag, written Z, becomes 1 when the result of the most recent ALU operation is 0, and 0 when the result is anything else. Loads, stores and jumps leave it as it was.

> [!DEFINITION] Conditional jump
> A jump that happens only when a condition holds. JZ 7, read "jump if zero", writes 7 into the PC if the zero flag is 1. If the flag is 0 it does nothing, the PC keeps the value the fetch gave it, and the next instruction in memory runs.

The [next chapter](/instruction-sets-and-machine-code) adds a second flag, for negative results, and a compare instruction, CMP, which sets both flags from two registers; there only CMP sets them. In this chapter every ALU operation sets Z, which is enough for a loop.

SimplePC's ALU cannot multiply, but it can add the same number again and again. This program works out 3 × 4 by adding 4 three times. R0 counts how many additions are still to do, R1 holds the 1 that is taken off the count each time, R2 holds the 4, and R3 keeps the running total.

| Address | Instruction | Its job |
|---|---|---|
| 0 | LOAD R0, 3 | additions still to do |
| 1 | LOAD R1, 1 | the amount to take off the count |
| 2 | LOAD R2, 4 | the number to add |
| 3 | ADD R3, R3, R2 | add 4 to the total |
| 4 | SUB R0, R0, R1 | one fewer addition to do; sets Z |
| 5 | JZ 7 | count reached 0: leave the loop |
| 6 | JUMP 3 | otherwise go round again |
| 7 | STORE R3, 50 | keep the answer at address 50 |
| 8 | HALT | stop |

![The multiplication program drawn as a column of nine memory cells, addresses 0 to 8. Cells 3 to 6 are shaded as the loop. An arrow on the left runs from cell 6 back up to cell 3, labelled JUMP 3, go round again. An arrow on the right runs from cell 5 down to cell 7, labelled JZ 7, taken when the count is 0.](figures/loop.svg)

*Figure 1. The loop. The backward jump at address 6 repeats addresses 3 to 6; the conditional jump at address 5 is the only way out.*

Registers R1 and R2 are set in cycles 2 and 3 and never change after that, so the trace leaves them out.

| Cycle | IR | PC | R0 | R3 | Z | Mem[50] |
|---|---|---|---|---|---|---|
| start | (empty) | 0 | 0 | 0 | 0 | 0 |
| 1 | LOAD R0, 3 | 1 | 3 | 0 | 0 | 0 |
| 2 | LOAD R1, 1 | 2 | 3 | 0 | 0 | 0 |
| 3 | LOAD R2, 4 | 3 | 3 | 0 | 0 | 0 |
| 4 | ADD R3, R3, R2 | 4 | 3 | 4 | 0 | 0 |
| 5 | SUB R0, R0, R1 | 5 | 2 | 4 | 0 | 0 |
| 6 | JZ 7 | 6 | 2 | 4 | 0 | 0 |
| 7 | JUMP 3 | 3 | 2 | 4 | 0 | 0 |
| 8 | ADD R3, R3, R2 | 4 | 2 | 8 | 0 | 0 |
| 9 | SUB R0, R0, R1 | 5 | 1 | 8 | 0 | 0 |
| 10 | JZ 7 | 6 | 1 | 8 | 0 | 0 |
| 11 | JUMP 3 | 3 | 1 | 8 | 0 | 0 |
| 12 | ADD R3, R3, R2 | 4 | 1 | 12 | 0 | 0 |
| 13 | SUB R0, R0, R1 | 5 | 0 | 12 | 1 | 0 |
| 14 | JZ 7 | 7 | 0 | 12 | 1 | 0 |
| 15 | STORE R3, 50 | 8 | 0 | 12 | 1 | 12 |
| 16 | HALT | 9 | 0 | 12 | 1 | 12 |

Each pass round the loop runs the four instructions at addresses 3 to 6. On the first two passes the SUB leaves a count of 2 and then 1, so the zero flag stays 0, the JZ does nothing, and the JUMP sends the PC back to 3. On the third pass the SUB brings the count to 0 and the flag becomes 1. In cycle 14 the JZ finds the flag set and writes 7 into the PC, which skips the JUMP at address 6. The STORE then saves 12.

The program is nine instructions long but runs for 16 cycles, because the PC visits addresses 3, 4 and 5 three times each and address 6 twice. Change the 3 at address 0 to 10, and the same nine instructions work out 10 × 4 = 40 in 44 cycles. How long a program is in memory and how many cycles it runs are two different things.

> [!DEEPER] Going deeper
> What if the count starts at 0? The loop adds 4 first and only then subtracts, so the SUB works out $0 - 1$. In 8 bits that wraps round to 255, as in [overflow](/sound-negative-numbers-and-overflow), and the flag stays 0. The count then has to fall all the way from 255 to 0, so the loop runs 256 times and the program takes 1028 cycles. The total wraps round too: $256 \times 4 = 1024$, and 1024 is a whole number of times 256, so the 8-bit total ends at 0. A real program guards against this case with a test before the loop starts.

<Quiz id="q3" />

## What the hardware does in one cycle {#hardware}

So far the traces have recorded what changes in each cycle. Underneath, every change is done by circuits from earlier chapters. Take cycle 3 of the subtraction program, where SUB R0, R0, R1 sits at address 2, R0 holds 20 and R1 holds 6.

**Fetch.** The PC's value, 2, goes out on the address bus to RAM. RAM answers on the data bus with the bits of SUB R0, R0, R1, and those bits are copied into the IR. At the same time a small adder, the same kind of circuit as in [adders](/adders-circuits-that-add), adds 1 to the PC, which becomes 3.

**Decode.** The bits in the IR are split into fields.

> [!DEFINITION] Opcode
> The field of an instruction's bits that names the operation, such as add, subtract, load or jump. The other fields name registers, addresses or numbers.

A decoder in the control unit, the circuit from [decoders](/multiplexers-decoders-and-latches) that turns a binary number into one active output wire, turns the opcode into the control signals for this one instruction: tell the ALU to subtract, select R0 and R1 as its inputs, and get R0 ready to receive the result.

> [!DEFINITION] Control signals
> Wires from the control unit that set up the other parts of the CPU for the current instruction: which operation the ALU does, which registers are read and written, and whether memory is read or written.

**Execute.** The registers do not each have their own wire to the ALU. They sit together in a register file.

> [!DEFINITION] Register file
> The bank of registers together with the selection circuits, multiplexers, that choose which register's value goes to each ALU input and which register stores a result.

The register file's multiplexers put R0's value, 20, on the ALU's first input and R1's value, 6, on its second. The ALU computes 14, and at the end of the cycle 14 is written into R0. Since 14 is not 0, the zero flag is set to 0.

![A diagram of one cycle of SUB R0, R0, R1. On the left, the PC holds 2 and sends address 2 along the address bus to a RAM box on the right; the instruction SUB R0, R0, R1 comes back along the data bus into the IR, and a plus-one adder turns the PC's 2 into 3. In the middle, a decoder in the control unit reads the opcode from the IR and sends dashed control lines down to the register file and the ALU, with the label subtract. At the bottom, the register file sends R0 holding 20 and R1 holding 6 into the ALU, and the ALU's result, 14, goes back into R0.](figures/hardware.svg)

*Figure 2. One cycle in hardware: the buses fetch the instruction, the decoder sets the control signals, and the register file and ALU turn 20 and 6 into 14.*

Every part in Figure 2 appeared in an earlier chapter: an adder, a decoder, multiplexers, registers built from flip-flops, the ALU and the buses. A CPU is those parts wired together, with the control unit setting their switches afresh for every instruction. Each cycle of each program has the same rhythm of fetch, decode and execute, and only the instruction and its data differ. A LOAD of a number skips the ALU, a STORE uses the buses again to write, and a JUMP sends its address into the PC instead of into a general register. SimplePC finishes this whole cycle in one clock tick. On modern processors a tick lasts a fraction of a nanosecond (ns), one billionth of a second.

## The clock keeps every part in step {#clock}

A cycle uses many circuits, and they have to take turns. If R0 were rewritten while the ALU was still reading it, the subtraction would mix old bits with new ones. The [clock](/the-clock-and-the-alu) prevents this.

> [!DEFINITION] Clock signal
> A wire whose value flips steadily between 0 and 1, like a metronome. Each rise from 0 to 1 is called a tick, or clock edge. Between ticks the logic gates and the ALU work out new values; at the tick, every register in the CPU stores its new value at the same moment.

All of SimplePC's registers, the PC, the IR, R0 to R7 and the zero flag, are built from flip-flops that listen to the same clock. That answers the question about SUB R0, R0, R1. Throughout the cycle R0 still holds 20, so the ALU sees a steady 20 and a steady 6 and settles on 14. Only at the next tick does R0 take the 14, and by then the old value is no longer needed. A clock is what makes "read and write the same register" safe.

![A square wave drawn over a time axis, switching between a low level marked 0 and a high level marked 1. Four rising edges are marked with upward arrows labelled tick, and a note under the wave says every register updates at a tick. A bracket between two neighbouring rising edges is labelled one tick, 0.5 ns at 2 GHz.](figures/clock.svg)

*Figure 3. A clock signal. Every register updates at a rising edge; at 2 GHz the edges are half a nanosecond apart.*

Clock speed counts ticks per second, measured in hertz: 1 hertz is one tick each second. A megahertz (MHz) is a million ticks per second and a gigahertz (GHz) a billion. The time for one tick is 1 divided by the clock speed.

| Clock speed | Ticks per second | Time per tick |
|---|---|---|
| 1 MHz | 1,000,000 | 1 microsecond (a millionth of a second) |
| 1 GHz | 1,000,000,000 | 1 ns |
| 2 GHz | 2,000,000,000 | 0.5 ns |
| 4 GHz | 4,000,000,000 | 0.25 ns |

The processors in phones and laptops today run at roughly 2 to 5 GHz. Suppose SimplePC ran at 2 GHz and finished one instruction per tick. The multiplication program's 16 cycles would then take $16 \times 0.5 = 8$ ns. A blink of an eye lasts about a third of a second, long enough to run the whole program more than 40 million times.

There is a physical limit behind these speeds. In one nanosecond light travels about 30 cm. In one tick of a 3 GHz clock it travels only about 10 cm, and the electrical signals in a chip, which also have to pass through logic gates on the way, cover much less. In a large chip a signal may not get from one side to the other within a single tick. This is one reason designers cannot simply keep raising the clock speed.

SimplePC treats each instruction as one cycle that takes one tick. Many early processors needed several ticks for each instruction, often at least one each for fetch, decode and execute. Modern processors start a new instruction every tick, sometimes several, even though each instruction still needs many ticks to get from fetch to its final result. A clock tick and an instruction are therefore different things, and the clock speed alone does not tell you how fast a processor is. The rest of this chapter shows how one processor can have many instructions in progress at once.

<Quiz id="q4" />

## Pipelining: overlapping instructions {#pipelining}

Look at Figure 2 again with a stopwatch in mind. During the fetch, the ALU waits. During the execute, the PC adder and the instruction-fetching buses wait. At any moment most of the machine is idle.

A laundry shows the fix. Suppose each load of washing needs 30 minutes in the washer, 30 in the dryer and 30 minutes of folding, and there are four loads. Done one load at a time, each load takes 90 minutes, the second load starts at minute 90, the third at minute 180 and the fourth at minute 270, and the last one is folded at minute 360, six hours after the start.

Nothing forces the washer to sit empty while load 1 is in the dryer. Put load 2 in the washer as soon as load 1 comes out:

| Minutes | Washer | Dryer | Folding |
|---|---|---|---|
| 0 to 30 | load 1 | | |
| 30 to 60 | load 2 | load 1 | |
| 60 to 90 | load 3 | load 2 | load 1 |
| 90 to 120 | load 4 | load 3 | load 2 |
| 120 to 150 | | load 4 | load 3 |
| 150 to 180 | | | load 4 |

From minute 60 to minute 120 all three jobs go on at once, and the last load is folded at minute 180, half the time. Each load still spends 90 minutes going from dirty to folded. What changed is how many loads are finished each hour.

> [!DEFINITION] Pipelining
> Splitting the work of each instruction into stages and overlapping the stages of different instructions. While the oldest instruction executes, the CPU decodes its successor and fetches a third.

For SimplePC, the three stages are fetch, decode and execute, and each takes one tick. At tick 3 the CPU fetches instruction 3, decodes instruction 2 and executes instruction 1, just as the washer, dryer and folding table each held a different load.

![Two timing charts for three instructions, with ticks 1 to 9 across the top. The upper chart, one at a time, shows instruction 1 in fetch, decode and execute during ticks 1 to 3, instruction 2 during ticks 4 to 6 and instruction 3 during ticks 7 to 9. The lower chart, pipelined, shows each instruction starting one tick after the one before: instruction 1 in ticks 1 to 3, instruction 2 in ticks 2 to 4 and instruction 3 in ticks 3 to 5. A box around tick 3 marks the moment when all three stages are busy. The upper chart ends at tick 9 and the lower one at tick 5.](figures/pipeline.svg)

*Figure 4. Three instructions without and with a pipeline: 9 ticks become 5, and at tick 3 every stage is busy.*

With $k$ stages, the first instruction comes out after $k$ ticks and then one more comes out every tick, so $n$ instructions take $k + n - 1$ ticks. For 100 instructions in SimplePC's three stages that is 102 ticks instead of 300.

> [!DEFINITION] Latency and throughput
> Latency is the time one instruction takes from fetch to finish, 3 ticks here. Throughput is how many instructions finish per tick, 1 once the pipeline is full. Pipelining raises throughput and leaves latency as it was.

The overlap works only if the next instruction is known and ready to go. Two things get in the way. A jump changes the PC, but by the time it executes, the pipeline has already fetched the instructions that follow it in memory. And an instruction may need a result that the instruction just ahead of it has not produced yet. Real processors deal with both, and the first one leads to the next trick. Factory assembly lines rest on the same idea: no single car is built any faster, but a finished car rolls off the line far more often.

<Quiz id="q5" />

## Branch prediction: guessing the next address {#prediction}

> [!DEFINITION] Branch
> Any instruction that can change the PC, such as JUMP or JZ. A branch is taken when it changes the PC and not taken when the program carries on to the next address.

In the multiplication loop, JZ 7 sits at address 5, right behind the SUB that sets the zero flag. In a pipeline, by the time JZ is being decoded, the fetch stage must already pick the next address: 6 if the jump is not taken, 7 if it is. That depends on the flag, which the SUB is producing in the execute stage at that very moment, and the JZ itself only settles the question when it reaches execute. Waiting for the answer would leave the fetch stage idle at every branch.

Instead of waiting, processors guess.

> [!DEFINITION] Branch prediction
> Guessing, when a branch is fetched, whether it will be taken and where it goes, and fetching from the guessed address straight away. The work done on the guess is called speculative.

> [!DEFINITION] Pipeline flush
> Throwing away the instructions fetched after a wrong guess and starting again from the correct address.

Picture a café you visit every morning. When the barista sees you join the queue, they start your usual coffee. If you order the usual, it is ready sooner. If you ask for something else, the barista pours the first cup away and starts again, and you have lost a little time. You still get the drink you ordered. A wrong branch guess is the same: the speculative instructions are discarded before they change any register or memory, so the program's results stay correct, and only time is lost.

The simplest guess is "not taken": always fetch the next address, which is what a plain pipeline does anyway. For many branches that is a fine guess, but loops defeat it. In most real programs a loop ends with a conditional jump back to its start. A loop that runs 100 times reaches that jump 100 times, takes it 99 times and falls through once, so "not taken" is wrong 99 times out of 100.

Real predictors remember what each branch did before. Even the plain rule "guess whatever this branch did last time" gets that loop wrong only twice, on the first pass and the last, and right 98 times out of 100. Real predictors keep longer histories and spot patterns in them. As early as 1991, a two-level history predictor described by Tse-Yu Yeh and Yale Patt guessed about 97 out of every 100 branches correctly on standard test programs, and today's predictors do better.

Guessing pays only when the guesses are usually right. The cost of a branch, on average, is

$$\text{ticks lost per branch} = \text{fraction of wrong guesses} \times \text{ticks lost per flush}$$

Suppose a wrong guess costs 10 ticks; a deeper pipeline has more wrong-path instructions to throw away, so its flushes cost more. A predictor that is right 98 times out of 100 loses $0.02 \times 10 = 0.2$ ticks per branch. A predictor that is right only half the time, no better than a coin, loses $0.5 \times 10 = 5$ ticks per branch.

Guessing also has a hidden cost. In 2018 researchers disclosed Spectre, a family of attacks in which a program deliberately trains the predictor to guess wrong. During the speculative work the processor briefly reads data the program is not allowed to see. The results are thrown away, but the work leaves traces in the [cache](/the-memory-hierarchy-and-caches) that a careful attacker can measure. A trick added for speed had opened a security hole, and processor designers and programmers are still dealing with the consequences.

Now try the multiplication loop in a pipeline. Use SimplePC's three stages, and say that a jump is settled when it executes: if it is taken, the two instructions fetched behind it came from the wrong addresses and are thrown away, and fetching restarts at the target on the next tick. The execute stage reads the registers, uses the ALU and writes the result in the same tick, so no instruction waits for a result. How many ticks does the run take when the fetch stage always guesses "not taken", and how many with a predictor that is never wrong?

> [!SOLUTION] Show solution
> 1. The trace shows that the program runs 16 instructions. With no jumps at all, a three-stage pipeline would finish them in $3 + 16 - 1 = 18$ ticks.
> 2. Guessing "not taken" is wrong exactly when a jump is taken. The JUMP 3 is taken twice (cycles 7 and 11) and the JZ 7 once (cycle 14), so there are 3 taken jumps.
> 3. Each taken jump throws away the 2 instructions fetched behind it, a loss of 2 ticks. The run takes $18 + 3 \times 2 = 24$ ticks.
> 4. A predictor that is never wrong fetches the right instruction every tick, so nothing is thrown away and the run takes 18 ticks.
>
> Both runs store 12 at address 50, the same as the trace: the wrong guesses cost time and change no result. Without any pipeline, at 3 ticks per instruction, the run would take 48 ticks.

<Quiz id="q6" />

<Quiz id="q7" />

## Superscalar execution: several instructions per tick {#superscalar}

A good desktop processor of 2005 ran at about 3 GHz, and so does a good phone processor today, yet the phone gets far more done in each second. Clock speeds have grown little since then. The work done in each tick has grown a great deal.

> [!DEFINITION] Superscalar
> A processor with more than one execution unit, such as two ALUs, that can finish more than one instruction in the same tick when those instructions do not depend on each other.

Pipelining overlaps different stages of different instructions. A superscalar processor runs several instructions in the same stage at the same time, and real processors do both. Think of a kitchen with two cooks and two stoves: two dishes can cook at once, unless one dish needs the sauce that is still cooking in the other pan.

Take four instructions, with 6 in R1 and 3 in R2:

| Order | Instruction | Result | Needs |
|---|---|---|---|
| 1 | ADD R3, R1, R2 | R3 = 9 | nothing new |
| 2 | SUB R4, R3, R1 | R4 = 3 | R3 from instruction 1 |
| 3 | ADD R5, R1, R1 | R5 = 12 | nothing new |
| 4 | SUB R6, R5, R2 | R6 = 9 | R5 from instruction 3 |

With a single ALU they take 4 ticks, one each. With two ALUs, instruction 2 cannot run beside instruction 1, because R3 is not ready yet. Instruction 3 needs nothing from either of them, so it can. In tick 1 the processor runs instructions 1 and 3 together, and in tick 2 it runs 2 and 4, whose inputs are now ready. Four instructions finish in 2 ticks, twice the speed of one lane.

![A grid with two rows, lane 1 and lane 2, and two columns, tick 1 and tick 2. Tick 1 holds ADD R3, R1, R2 in lane 1 and ADD R5, R1, R1 in lane 2. Tick 2 holds SUB R4, R3, R1 in lane 1 and SUB R6, R5, R2 in lane 2. One arrow labelled R3 runs from the first ADD to the first SUB, and another labelled R5 runs from the second ADD to the second SUB.](figures/superscalar.svg)

*Figure 5. Two lanes, two ticks, four instructions. Each SUB waits one tick for the result of the ADD it depends on.*

> [!DEFINITION] Instruction scheduler
> Hardware that looks ahead in the program, checks which waiting instructions already have their inputs, and sends them to free execution units, even out of program order. The processor still makes the results come out as if the instructions had run one by one, in order.

Extra lanes help only when there are independent instructions to fill them. If each instruction needs the result of the one before it, a chain, the second ALU has nothing to do: four chained instructions take 4 ticks on one lane or on two. Adding execution units therefore does not always make a program faster. A modern phone core has many execution units of different kinds, some for whole-number arithmetic, some for numbers with fractions and some for memory access, and at its best it finishes several instructions in one tick.

<Quiz id="q8" />

## How real processors compare with SimplePC {#real}

SimplePC is a working computer that is small enough to trace by pencil. Real processors are built on the same plan and are much bigger. Two families cover most of the devices around you.

> [!DEFINITION] ARM and x86
> ARM is the family of processor designs used in nearly every phone. x86 is the family made by Intel and AMD and used in most laptops and desktop computers.

| | SimplePC | A phone processor (ARM) | A laptop processor (x86) |
|---|---|---|---|
| General-purpose registers | 8, of 8 bits | 31, of 64 bits | 16, of 64 bits |
| Memory | 256 bytes | for example 8 GB | for example 16 GB |
| ALU operations | 5 | dozens, including multiply and divide | dozens, including multiply and divide |
| Instructions in the set | about a dozen | hundreds | hundreds |
| Pipeline stages | 3, in this chapter's model | often 10 to 20 | often 10 to 20 |
| Instructions finished per tick | 1 | several at best | several at best |

Pipelines of real processors vary in length from design to design: the Pentium 4 of 2000 had 20 stages. On top of SimplePC's plan, real processors add deeper pipelines, several execution units, caches and branch predictors, more registers and many more instructions. Underneath sits the same machine that computers have had since the 1940s. A program counter picks the next instruction, the control unit fetches, decodes and executes it, registers hold the values the ALU works on, and a bus connects the processor to memory. SimplePC is a smaller copy of that design, and the loop you traced on it by hand is the loop the processor in your pocket repeats billions of times a second.

## Going further {#going-further}

The traces in this chapter wrote instructions in a relaxed shorthand. The next chapter, [Instruction Sets and Machine Code](/instruction-sets-and-machine-code), gives SimplePC's full instruction set, the exact form of each instruction, and the bits that the decoder actually reads. For the engineering version of this chapter's speed tricks, the computer organization series covers [pipelining](/towards-pipelining) with real stage timings, [branch prediction](/branch-prediction) with the counters and tables real predictors use, and [superscalar execution](/superscalar-operation); the hardware security series takes Spectre apart in [Spectre v1](/spectre-bounds-check-bypass).
