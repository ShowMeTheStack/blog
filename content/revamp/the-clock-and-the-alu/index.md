---
title: "The Clock and the ALU"
slug: "the-clock-and-the-alu"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a steady beat called the clock tells every memory circuit in a computer when to take in new values, and how adders, logic gates and a multiplexer combine into the ALU, the part of a processor that calculates."
tags: [how-computers-work, clock, clock-cycle, hertz, alu, status-flags, subtraction, beginners]
series: "how-computers-work"
series_order: 10
teaches: [hcw-clock-signal, hcw-clock-cycle-and-frequency, hcw-store-compute-store, hcw-clock-speed-limit, hcw-alu, hcw-operation-select, hcw-alu-bit-slice, hcw-status-flags, hcw-subtraction-with-adder, hcw-xor-controlled-inverter]
mentions: [d-flip-flop, register, multiplexer, propagation-delay, twos-complement, conditional-jump, speed-of-light, setup-time, control-unit]
prerequisites: [multiplexers-decoders-and-latches]
merged_from: []
---

The processor in a phone contains billions of transistors, wired into the logic gates, adders, multiplexers and flip-flops of the last few chapters. Each of those parts does one small job and needs its own small amount of time to do it. If every part simply ran at its own pace, the answers of quick parts would arrive while slower parts were still half finished, and no one could say which value on a wire was the real one. Something has to tell all the parts when a value counts. That something is the clock, the first subject of this chapter.

The second subject is the **ALU**, a single circuit that can add, subtract and combine bits in several ways, chosen by a code. It is built entirely from parts you already know: the adders of [Circuits That Add](/adders-circuits-that-add), the logic gates of [Logic Gates](/logic-gates-and-boolean-logic) and the multiplexer of [Multiplexers, Decoders and Circuits That Remember](/multiplexers-decoders-and-latches).

## The clock {#clock}

Picture a rowing boat with eight rowers. If each rower pulled whenever they felt ready, the oars would clash and the boat would zigzag. So one person, the cox, calls a steady rhythm, and every rower pulls at the same moment on each call. Between calls the rowers swing their oars forward and get ready for the next pull. A computer has a part that plays the cox.

> [!DEFINITION] Clock signal
> A **clock signal** is a wire whose value switches between 0 and 1 at a steady rate, over and over, for as long as the computer is on. Drawn against time it looks like a row of square teeth, so it is called a **square wave**. The circuit that produces it is called the **clock**.

The clock does no arithmetic and stores nothing. It only keeps time. Its wire runs to every flip-flop in the processor, and the flip-flops take their cue from it.

The [previous chapter](/multiplexers-decoders-and-latches) built the D flip-flop, a circuit that stores one bit. Its inputs are a data wire $D$ and a clock wire, and its output is called $Q$. At the instant its clock input changes from 0 to 1, a moment called a **rising edge**, the flip-flop copies $D$ into $Q$. At every other moment $Q$ keeps its value, whatever $D$ does. The clock signal supplies the rising edges, one at the start of each tooth of the square wave.

> [!DEFINITION] Clock cycle, period and frequency
> A **clock cycle** is one complete tooth of the wave: a stretch at 1 followed by a stretch at 0, from one rising edge to the next. The time one cycle takes is the **clock period**. The **clock frequency** is the number of cycles in one second, measured in **hertz** (Hz). One hertz means one cycle per second.

![A square wave drawn against time. The wire is low, jumps up to high, stays there, drops to low, and repeats four times. Each jump from low to high has an upward arrow labelled rising edge. One cycle, from one rising edge to the next, is marked with a bracket.](figures/square-wave.svg)
*Figure 1. A clock signal. Each rising edge, where the wire jumps from 0 to 1, is the moment the flip-flops act. One cycle runs from one rising edge to the next.*

The period and the frequency describe the same thing from two sides. A clock that ticks 4 times every second has a period of a quarter of a second, and a clock whose period is half a second ticks twice every second. With $f$ for the frequency and $T$ for the period, the rule is

$$T = \frac{1}{f}.$$

<Quiz id="q1" />

### Store, compute, store {#store-compute-store}

A small machine shows the clock at work. It keeps a running total, like the counter a ticket inspector clicks, except that it adds 3 on every tick. It has two parts from earlier chapters: a 4-bit **register**, which is four D flip-flops that share one clock wire, and a 4-bit adder. The register's outputs feed one input of the adder. The adder's other input is fixed at 0011, which is 3. The adder's four sum bits run back to the register's $D$ inputs, as in Figure 2.

![A loop of two boxes. A box labelled register holds 6; an arrow carries its value to the right into a box labelled adder, which also receives the fixed number 3. The adder's output, 9, runs back along the bottom into the register's D input. The clock wire enters the register from the left.](figures/total-loop.svg)
*Figure 2. The running-total machine in the middle of a cycle. The register holds 6, and the adder has worked out 6 + 3 = 9, which waits at the register's input until the next rising edge.*

Every clock cycle of this machine goes through the same three phases.

1. **Capture.** At the rising edge, every flip-flop copies its $D$ input at the same instant. The register now holds a new total.
2. **Compute.** For the rest of the cycle the register's outputs stay fixed. The adder works on them, its carries ripple through, and its sum bits settle on the next total. The register ignores its $D$ inputs while they change.
3. **Capture again.** The next rising edge copies the settled sum into the register, and the machine is back at phase 1.

Store, compute, store: that rhythm is how every part of a processor that remembers anything moves forward. The table follows the machine from a register that starts at 0.

| Cycle | Register holds | Adder settles on |
|---|---|---|
| 1 | 0000 (0) | 0011 (3) |
| 2 | 0011 (3) | 0110 (6) |
| 3 | 0110 (6) | 1001 (9) |
| 4 | 1001 (9) | 1100 (12) |
| 5 | 1100 (12) | 1111 (15) |
| 6 | 1111 (15) | 0010 (2) |

Each value in the right-hand column becomes the register's value in the next row, because the rising edge that ends one cycle captures it. The last row is the overflow you met in [Circuits That Add](/adders-circuits-that-add#overflow): $15 + 3 = 18$ does not fit in four bits, the adder's final carry out is 1, and the register keeps only the lowest four bits, 0010.

![A timing diagram with three rows sharing one time axis. The top row is the clock, a square wave with three rising edges marked 1, 2 and 3. The middle row is the register's output: 0011 until edge 1, 0110 until edge 2, 1001 until edge 3. The bottom row is the adder's output: 0110 before edge 1; just after each edge it is shaded as settling, and then it shows the next total, 1001, 1100 and 1111.](figures/store-compute-store.svg)
*Figure 3. Three cycles of the running total. The register changes only at rising edges. After each edge the adder needs a little time to settle (shaded), and its settled sum is ready before the next edge arrives.*

The register is what makes the loop work. Suppose it were removed and the adder's sum wired straight back to its own input. The new sum would change the input, the changed input would change the sum again, and the total would race upward as fast as the logic gates could switch, with half-finished values mixed in. The register breaks the loop: exactly one new total passes through it on each rising edge, and between edges the adder works on a value that holds still.

### Why everything waits for the edge {#waiting-for-the-edge}

[Circuits That Add](/adders-circuits-that-add#ripple-delay) showed that logic gates are not instant. Every logic gate has a **propagation delay**, and in a 4-bit ripple-carry adder the last sum bit is final only after the carry has passed through all four full adders. While the carries travel, the adder's outputs show in-between patterns that are neither the old total nor the new one.

The clock decides which value counts. A value on a wire becomes official only when a rising edge copies it into a flip-flop. Between edges a wire may flicker through any number of in-between values, and no flip-flop records them. The design then has one rule to keep: every value that a flip-flop will capture must have settled before the next rising edge arrives.

That rule makes the circuit reliable. A slow logic gate or a long wire cannot cause a wrong result, provided its signal settles in time, because nothing reads the signal early. The same rule also sets the fastest clock a circuit can use. Suppose the slowest chain of logic gates in the running-total machine needs 2 nanoseconds to settle, where a nanosecond is a billionth of a second. A shorter period would capture the sum before its carries had finished, so the period must be at least 2 nanoseconds. By the rule $T = 1/f$, the frequency can then be at most 1 divided by 2 billionths of a second, which is 500 million cycles per second. Engineers add a small safety margin on top, so they would pick a clock a little slower than that.

> [!DEEPER] Going deeper
> A real flip-flop asks for a little more than "settled before the edge". Its input must stay steady for a short time before the edge, called the **setup time**, and for a short time after it, called the **hold time**. The clock period must cover the slowest path's delay plus the setup time. If a clock edge comes too early, the flip-flop may capture a wrong bit, or even hang for a moment between 0 and 1 before falling to one side. Chip makers work out the slowest paths of each design and choose a clock frequency with a margin, which is why a processor can misbehave when it is pushed faster than its rated speed. The hardware security chapter [Why Faults Happen](/why-faults-happen-timing-violations) shows how deliberately breaking this rule makes chips compute wrong answers.

<Quiz id="q2" />

### From hertz to gigahertz {#frequency}

Real clocks tick far faster than 4 times a second, so their frequencies are written with prefixes. Kilo means a thousand, mega means a million and giga means a billion. The periods use the matching small units: a millisecond is a thousandth of a second, a microsecond a millionth and a nanosecond a billionth.

| Frequency | Cycles per second | Period |
|---|---|---|
| 1 Hz | 1 | 1 second |
| 1 kHz (kilohertz) | 1,000 | 1 millisecond |
| 1 MHz (megahertz) | 1,000,000 | 1 microsecond |
| 1 GHz (gigahertz) | 1,000,000,000 | 1 nanosecond |
| 3.2 GHz | 3,200,000,000 | about 0.31 nanoseconds |

The bottom row is a typical laptop processor. Its period is $1/3.2$ of a nanosecond, which is 0.3125 nanoseconds, about a third of a billionth of a second. Light, the fastest thing there is, travels 299,792,458 metres every second. In one cycle of a 3.2 GHz clock it covers only about 9.4 centimetres, less than the length of a pencil. Electrical signals in a chip's wires are slower than light, so in one tick a signal gets even less far. This is one reason chips are small and their parts packed close together.

The same arithmetic reads a spec sheet. A laptop listed with a 2.8 GHz processor has a clock that ticks 2.8 billion times every second, so each cycle lasts about 0.36 nanoseconds. On every one of those ticks, all the flip-flops in the processor capture their new values together.

> [!WARNING]
> A higher clock frequency usually means more work each second, but the link is looser than spec sheets suggest. Two processors can do different amounts of work in one cycle: one may finish an addition in a single tick while another takes several, and either may sit idle for many ticks while it waits for data from memory. Comparing clock frequencies is only fair between processors of the same design. A later chapter of this series looks at what else decides a processor's speed.

<Quiz id="q3" />

## The ALU {#alu}

Adding is only one of the jobs a processor does with numbers. Programs also subtract, compare two numbers and combine bits with AND, OR and XOR, for example to test single bits of a number. A processor could keep a separate circuit for each job, each with its own wires in and out. Instead it puts them all in one unit with one pair of inputs and one output.

> [!DEFINITION] ALU
> An **arithmetic logic unit**, or **ALU**, is a circuit with two number inputs, $A$ and $B$, and one number output, the result. It can perform any one of several operations on $A$ and $B$, such as adding them or combining them bit by bit with AND, OR or XOR. A separate input called the **operation select**, also known as the function code, says which operation to perform.

$A$, $B$ and the result all have the same width. In most modern processors that is 64 bits; the examples in this chapter use 4 bits, which are enough to show every idea. The ALU is the part of a processor that actually calculates, which is why it is sometimes described as the brain inside the processor's brain.

### Compute everything, then choose {#compute-then-choose}

The surprising thing about an ALU is that it carries out every operation it knows at once, every time. The bits of $A$ and $B$ go at the same moment to an adder, to a row of AND gates, to a row of OR gates and to a row of XOR gates. Each produces its own result. A multiplexer, which [the previous chapter](/multiplexers-decoders-and-latches) built to choose one of several inputs, sits at the end. The operation select drives the multiplexer's select wires, and exactly one of the four results passes through to the output. The other three are thrown away.

![Inside a 4-operation ALU. Inputs A and B, each a bundle of 4 wires, come down from the top and each branch to four boxes side by side: adder, AND, OR and XOR. The four outputs go down into a wide multiplexer. A 2-bit operation select enters the multiplexer from the left. The result leaves the bottom, and a flags output leaves on the right.](figures/alu-inside.svg)
*Figure 4. Inside the ALU. All four operations work on A and B at the same time; the operation select tells the multiplexer which of the four results becomes the output.*

With four operations, two select bits are enough, because two bits have four patterns. One possible assignment is ADD for 00, AND for 01, OR for 10 and XOR for 11. The table shows what each code produces when $A = 0110$ (6) and $B = 0011$ (3). The logic operations work column by column: in the AND result each bit is 1 where both inputs have a 1 in that column, in the OR result where at least one has, and in the XOR result where exactly one has.

| Select | Operation | Result | Decimal |
|---|---|---|---|
| 00 | ADD | 1001 | 9 |
| 01 | AND | 0010 | 2 |
| 10 | OR | 0111 | 7 |
| 11 | XOR | 0101 | 5 |

All four rows of the table are computed on every cycle. Changing the select code only changes which row reaches the output.

A television works in a similar way. Every channel arrives at the aerial at the same time, all the time. Pressing a number on the remote does not make a channel start broadcasting; it only picks which of the arriving pictures appears on the screen.

Computing results that will be thrown away sounds wasteful, and it does cost energy: the unused circuits switch just as busily as the chosen one. The reason is speed. The other way would be to read the select code first and then start the one operation it names, and then the work could not begin until the decision had been made. With everything computed side by side, the answer is ready as soon as the slowest of the four circuits has settled and the multiplexer has passed it on. Logic gates are tiny and cheap, so a processor spends a few extra logic gates to save time on every cycle.

<Quiz id="q4" />

### One slice per bit {#bit-slice}

Look at a single column of the ALU, say bit 2. The AND, OR and XOR results for bit 2 need only bit 2 of $A$ and bit 2 of $B$. The adder's bit 2 needs those two bits and the carry from bit 1. So one column of the ALU, called a **bit slice**, contains one full adder, one AND gate, one OR gate, one XOR gate and a small multiplexer that picks one of their four outputs.

A 4-bit ALU is four slices side by side. The carry out of each slice's full adder is wired to the carry in of the slice on its left, exactly as in the ripple-carry adder. The two operation-select wires run to every slice, so all the columns perform the same operation together. A 64-bit ALU is 64 such slices in a row. Once one slice has been designed, the rest are copies.

### Flags: short facts about the result {#flags}

An ALU reports more than its result. It also sets a few single-bit outputs that describe the result, so that the rest of the processor can react to it without inspecting all the bits again.

> [!DEFINITION] Status flags
> **Status flags** are single bits that the ALU sets after each operation. The four common ones are:
> - **Zero** (Z): 1 when every bit of the result is 0.
> - **Carry** (C): 1 when the adder's final carry out is 1, so the true result of an unsigned addition did not fit.
> - **Negative** (N): a copy of the result's leftmost bit, which is 1 when the result, read as a two's-complement number, is negative.
> - **Overflow** (V): 1 when a signed result did not fit, which happens when both numbers added have the same leftmost bit and the result's leftmost bit is different.

The table shows four additions in the 4-bit ALU and the flags each one sets.

| Addition | Result | Z | C | N | V |
|---|---|---|---|---|---|
| 0101 + 0010 | 0111 | 0 | 0 | 0 | 0 |
| 0110 + 0011 | 1001 | 0 | 0 | 1 | 1 |
| 1111 + 0001 | 0000 | 1 | 1 | 0 | 0 |
| 1100 + 1100 | 1000 | 0 | 1 | 1 | 0 |

The first row is $5 + 2 = 7$, which fits whichever way it is read, so every flag is 0. The second row is the ALU example above. As unsigned numbers it is $6 + 3 = 9$, which fits in four bits, so Carry is 0. As signed numbers the largest 4-bit value is 7, so 9 cannot fit, and the result 1001 reads as −7. Two positive numbers have produced a negative-looking result, and the Overflow flag says so. The third row is $15 + 1$ from [Circuits That Add](/adders-circuits-that-add#overflow): the result is all zeros, so Zero is 1, and the carry out shows that the unsigned answer, 16, did not fit. Read as signed numbers, the same bits say $-1 + 1 = 0$, which is correct, so Overflow is 0. The last row is $12 + 12 = 24$ as unsigned numbers, too big for four bits, so Carry is 1. As signed numbers it is $-4 + (-4) = -8$, which fits, so Overflow is 0 and Negative is 1.

The ALU has no idea whether a program means its bits as signed or unsigned numbers, a point made in [Sound, Negative Numbers and Overflow](/sound-negative-numbers-and-overflow#signed-overflow). So it reports both kinds of overflow at once, and the program checks the flag that fits its own reading.

Flags are how a program makes decisions. A game that must react when the number of lives left reaches zero can ask the ALU to work on that number and then look at the Zero flag. Instructions that jump to a different part of a program depending on a flag, called **conditional jumps**, appear when this series reaches the processor's instructions.

<Quiz id="q5" />

## Subtracting with the adder {#subtraction}

The ALU can subtract without any subtracting circuit. [Sound, Negative Numbers and Overflow](/sound-negative-numbers-and-overflow#twos-complement) showed how two's complement writes a negative number: take the positive pattern, flip every bit, then add 1. Subtracting $B$ is the same as adding $-B$, so

$$A - B = A + (\text{NOT } B) + 1.$$

Flipping the bits of $B$ takes one NOT gate per bit. The "+ 1" costs nothing extra at all. The adder's bit 0 has a carry input, which ordinary addition holds at 0, and setting it to 1 adds exactly 1 to the sum. So the adder already in the ALU subtracts, given inverted $B$ bits and a carry in of 1.

Take $7 - 3$ in four bits.

1. Write the numbers: $A = 0111$ and $B = 0011$.
2. Flip every bit of $B$: NOT $B = 1100$.
3. Set the carry in of bit 0 to 1.
4. Add, column by column, as the table shows. As in [Circuits That Add](/adders-circuits-that-add#full-adder), $C_{in}$ is the carry into a column and $C_{out}$ the carry out of it.

| Bit | $A$ | NOT $B$ | $C_{in}$ | Total | Sum | $C_{out}$ |
|---|---|---|---|---|---|---|
| 0 | 1 | 0 | 1 | 2 | 0 | 1 |
| 1 | 1 | 0 | 1 | 2 | 0 | 1 |
| 2 | 1 | 1 | 1 | 3 | 1 | 1 |
| 3 | 0 | 1 | 1 | 2 | 0 | 1 |

The sum bits, read from bit 3 down to bit 0, are 0100, which is 4, and $7 - 3 = 4$. The final carry out is 1. With it in front, the full answer is the 5-bit pattern 10100, and the ALU keeps only the lowest four bits, just as the odometer of [Sound, Negative Numbers and Overflow](/sound-negative-numbers-and-overflow#twos-complement) drops its leading digit.

> [!WARNING]
> Both steps are needed. Flipping the bits of $B$ without the carry in of 1 adds $-B - 1$, so the answer comes out one too small. For $7 - 3$ the adder would compute $0111 + 1100 = 10011$, keep 0011, and report 3.

### XOR as a switch for inverting {#xor-inverter}

The ALU has to add on some cycles and subtract on others with the same adder, so the NOT gates on $B$ must be switchable. One control wire called SUB decides: 0 means add and 1 means subtract. Each bit of $B$ passes through an XOR gate whose other input is SUB, in place of a NOT gate.

| Bit of $B$ | SUB | To the adder |
|---|---|---|
| 0 | 0 | 0 |
| 1 | 0 | 1 |
| 0 | 1 | 1 |
| 1 | 1 | 0 |

When SUB is 0, XOR passes each bit through unchanged. When SUB is 1, XOR flips each bit, which is exactly what a NOT gate would do. The same SUB wire is also connected to the adder's carry in. With SUB at 0 the adder receives $B$ and a carry in of 0 and computes $A + B$. With SUB at 1 it receives NOT $B$ and a carry in of 1 and computes $A - B$. One wire switches the whole circuit between adding and subtracting.

![An adder-subtractor. Four bits of B come down from the top, each into its own XOR gate. A wire labelled SUB enters at the top right, runs left above the gates and branches into the second input of every XOR gate; it also runs down the right side to the carry-in of a 4-bit adder below. The XOR outputs and the four bits of A enter the adder, which outputs A plus B when SUB is 0 and A minus B when SUB is 1.](figures/add-sub.svg)
*Figure 5. One adder that also subtracts. The SUB wire feeds every XOR gate on the B side and the adder's carry in, so SUB = 0 gives A + B and SUB = 1 gives A − B.*

Subtraction also lets the ALU compare. To ask whether two numbers are equal, a processor subtracts one from the other and looks at the Zero flag: $6 - 6$ gives 0000, so Zero is 1, while $6 - 5$ gives 0001 and Zero is 0. The result itself can be thrown away; the flag holds the answer.

> [!DEEPER] Going deeper
> After a subtraction, the Carry flag tells whether $A$ was at least as large as $B$, both read as unsigned numbers. For $7 - 3$ the carry out was 1, and 7 is at least 3. For $5 - 6$ (the exercise below) the carry out is 0, because the subtraction had to "borrow" from beyond the top bit. Processors differ in how they record this: some keep the carry exactly as the adder produced it, as described here, and others store its opposite and call it a borrow flag. The ALU's adder works the same way in both; only the stored bit differs. The Overflow rule still applies to the two numbers the adder actually receives, $A$ and the inverted $B$.

<Quiz id="q6" />

<Quiz id="q7" />

## What we have built so far {#built-so-far}

This series started with a switch on a wall. Every circuit since then has been made from the circuits before it, and no new kind of part has been added since the transistor.

1. [Transistors](/electricity-and-the-transistor) are switches turned on and off by electricity instead of fingers.
2. [Logic gates](/logic-gates-and-boolean-logic), such as the AND, OR, NOT and XOR gates, are each built from a few transistors.
3. [Combinations of logic gates](/truth-tables-and-boolean-algebra), described by truth tables, compute any fixed rule from bits in to bits out.
4. [Adders](/adders-circuits-that-add) are such combinations that add binary numbers.
5. [Multiplexers and decoders](/multiplexers-decoders-and-latches) choose between signals and pick out single wires.
6. Latches and flip-flops, from the same chapter, remember bits, and a row of flip-flops is a register.
7. The clock tells every flip-flop when to take in a new value.
8. The ALU puts an adder, rows of logic gates and a multiplexer together into one unit that calculates.

The ALU is nothing but logic gates arranged with care, and every one of those logic gates is a handful of transistors. The power of a computer comes from composition: small, simple parts combined into larger ones, again and again.

What this collection still lacks is room for many numbers and a way to choose, cycle after cycle, which numbers go into the ALU and which operation it performs. A register holds one number. A program needs thousands or millions of them, each with a way to find it again.

## Exercise: five minus six {#exercise}

Use the 4-bit ALU to compute $5 - 6$. Give the four bits that reach the adder from the $B$ side, the carry in, the 4-bit result and the four flags. Then read the result as a signed number and check it.

> [!SOLUTION] Show solution
> 1. **The inputs.** $A = 0101$ and $B = 0110$. Subtraction sets SUB to 1.
> 2. **The B side.** Every XOR gate flips its bit, so the adder receives 1001, and the carry in is 1.
> 3. **Bit 0.** $1 + 1$ with carry in 1 makes 3: sum bit 1, carry out 1.
> 4. **Bit 1.** $0 + 0$ with carry in 1 makes 1: sum bit 1, carry out 0.
> 5. **Bit 2.** $1 + 0$ with carry in 0 makes 1: sum bit 1, carry out 0.
> 6. **Bit 3.** $0 + 1$ with carry in 0 makes 1: sum bit 1, carry out 0.
> 7. **The result.** The sum bits are 1111. Its leftmost bit is 1, so as a signed number it is negative. Flipping gives 0000 and adding 1 gives 0001, so 1111 is −1, and indeed $5 - 6 = -1$.
> 8. **The flags.** Zero is 0, because the result has 1s in it. Carry is 0, the final carry out, which shows that 5 is smaller than 6. Negative is 1, a copy of the leftmost bit. Overflow is 0: the adder's two inputs, 0101 and 1001, have different leftmost bits, so a signed overflow is impossible.

## Going further {#going-further}

The [next chapter](/registers-addresses-and-ram) gives the processor room for many numbers: registers in more detail, addresses and the memory called RAM. For an ALU designed at an engineer's depth, with a faster adder, the flags, a shifter and a multiplier designed under time and size budgets, see [Design Study: An ALU for a Small Processor](/design-an-alu) in the computer organisation series, and for how clock frequency combines with the work done per cycle, see [The CPU Performance Equation](/the-cpu-performance-equation).
