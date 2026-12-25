---
title: "Circuits That Add: Half, Full and Ripple-Carry Adders"
slug: "adders-circuits-that-add"
date: "2026-12-24"
updated: "2026-12-24"
description: "How two logic gates add a pair of bits, how a full adder adds three, and how a chain of full adders adds whole binary numbers, with the final carry warning you when the answer does not fit."
tags: [how-computers-work, adders, half-adder, full-adder, ripple-carry-adder, overflow, beginners]
series: "how-computers-work"
series_order: 8
teaches: [hcw-binary-addition-as-logic, hcw-half-adder, hcw-full-adder, hcw-ripple-carry-adder, hcw-carry-out-overflow, hcw-ripple-carry-delay]
mentions: [xor-gate, and-gate, or-gate, propagation-delay, carry-lookahead-adder, twos-complement, ariane-5]
prerequisites: [truth-tables-and-boolean-algebra]
merged_from: []
---

Type 6 + 7 into the calculator on a phone and 13 appears before your finger has left the glass. The previous chapters built logic gates, which answer yes-or-no questions about bits, and showed in [Truth Tables, Boolean Algebra and Combining Gates](/truth-tables-and-boolean-algebra) how to wire them together into larger circuits. Adding numbers sounds like a different kind of task. This chapter shows that it is the same kind of task, and builds, one step at a time, a circuit made of nothing but logic gates that adds binary numbers.

The plan has three stages. First comes a circuit that adds two single bits. Then comes a circuit that adds three bits, which is what each column of a longer sum needs. Finally, copies of that circuit are chained side by side so that the whole row adds two binary numbers of any length.

## From logic to arithmetic {#logic-to-arithmetic}

A logic gate takes one or two bits in and gives one bit out, always by the same fixed rule. An AND gate gives 1 only when both of its inputs are 1, an OR gate gives 1 if either input or both of them are 1, and an XOR gate gives 1 when its two inputs are different. [Logic Gates](/logic-gates-and-boolean-logic) introduced all of them, and a truth table, which lists the output for every possible combination of inputs, describes each one completely.

Now set the logic gates aside and look at the smallest possible addition: one bit plus one bit. [Counting in Binary](/counting-in-binary#addition) showed how to add binary numbers on paper. For two single bits there are only four cases, and the table gives $A + B$ for each of them.

| $A$ | $B$ | In binary | In decimal |
|---|---|---|---|
| 0 | 0 | 0 | 0 |
| 0 | 1 | 1 | 1 |
| 1 | 0 | 1 | 1 |
| 1 | 1 | 10 | 2 |

Three of the rows give a one-digit answer. The last row is different: one plus one is two, and in binary two is written 10, so the answer needs two digits. Read 10 here as "one zero". In binary it means two, and it has nothing to do with ten.

Decimal does the same thing at a different point. When you add 5 + 5 you get 10: the column cannot hold a digit bigger than 9, so you write 0 and carry 1 into the column on the left. In binary the biggest digit is 1, so the spill-over happens much sooner. Already 1 + 1 is too big for one column, and you write 0 and carry 1 to the left. Of the four cases, only the one where both bits are 1 overflows its column.

Look at the table again as if it were a truth table. Two bits go in, a fixed answer comes out, and the answer never depends on anything except the two input bits. That is exactly the kind of rule that logic gates carry out. So addition can be built from logic gates, and that is how every computer does it. The chip in your phone adds numbers billions of times every second, and it does not look the answer up in a stored table. The additions happen in circuits of transistors, wired as the logic gates in this chapter.

This chapter builds the adding circuits. The [next chapter](/multiplexers-decoders-and-latches) builds circuits that choose between signals, decode numbers and remember bits, and a later one adds the clock that keeps all of these parts in step.

<Quiz id="q1" />

## The half adder {#half-adder}

The first circuit adds two bits, $A$ and $B$. The table above shows that its answer is at most two digits long, so the circuit needs two output wires, one for each digit.

> [!DEFINITION] Sum and carry
> When two bits are added, the **Sum** is the right-hand digit of the answer, the digit that stays in this column. The **Carry** is the left-hand digit, the one that moves into the next column to the left.

Decimal works the same way. In 7 + 5 = 12, you write the 2 in the ones column and carry the 1 into the tens column; the 2 is the sum digit and the 1 is the carry. For bits, the two outputs for each pair of inputs are as follows.

| $A$ | $B$ | Carry | Sum | Value |
|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 |
| 0 | 1 | 0 | 1 | 1 |
| 1 | 0 | 0 | 1 | 1 |
| 1 | 1 | 1 | 0 | 2 |

Read the Carry and Sum columns together, carry first, and each row spells the answer in binary: the last row reads 10, which is two.

Now look at each output column on its own. The Sum column reads 0, 1, 1, 0 from top to bottom. It is 1 exactly when the two inputs are different, which is the rule of the XOR gate. The Carry column reads 0, 0, 0, 1. It is 1 in the last row alone, where $A$ and $B$ are both 1, which is the rule of the AND gate. Each output column is a truth table you have already met, so each output is one logic gate:

$$\text{Sum} = A \oplus B, \qquad \text{Carry} = A \cdot B.$$

The symbol $\oplus$ stands for XOR and the dot stands for AND.

> [!DEFINITION] Half adder
> The half adder takes two inputs, $A$ and $B$, and gives two outputs, Sum and Carry. It consists of one XOR gate, which produces the Sum, and one AND gate, which produces the Carry.

![A half adder. A and B each split at a dot; one copy of each goes into an XOR gate, giving Sum, and the other copy of each goes into an AND gate, giving Carry.](figures/half-adder.svg)
*Figure 1. A half adder. Each dot joins wires, so both logic gates receive the same A and the same B. Where the wire from A hops over the wire from B, the two are not connected.*

In Figure 1, each input wire splits at a dot. A dot means the wires are electrically joined, so the XOR gate and the AND gate see exactly the same two bits at the same moment and work on them side by side.

To check the circuit, feed it all four input pairs and write the outputs as Carry then Sum:

- $A = 0$, $B = 0$: the XOR gives 0 and the AND gives 0. The output is 00, which is zero.
- $A = 0$, $B = 1$: the XOR gives 1 and the AND gives 0. The output is 01, which is one.
- $A = 1$, $B = 0$: again the XOR gives 1 and the AND gives 0, so the output is 01, one.
- $A = 1$, $B = 1$: the XOR gives 0 and the AND gives 1. The output is 10, which is two.

Every row matches the addition table. Two logic gates are all that one-bit addition needs, and the same XOR and AND pair sits inside every full adder in a processor.

<Quiz id="q2" />

### Why it is only half {#why-half}

The half adder handles a single column. Try a sum with two columns, 11 + 01, which is 3 + 1 in decimal, and work it like school addition, starting from the right.

| | Fours | Twos | Ones |
|---|---|---|---|
| Carries | 1 | 1 | |
| First number (3) | | 1 | 1 |
| Second number (1) | | 0 | 1 |
| Answer (4) | 1 | 0 | 0 |

1. **Ones column.** $1 + 1 = 10$: write 0 and carry 1 into the twos column.
2. **Twos column.** This column holds three bits: the 1 of the first number, the 0 of the second, and the carried 1. They add up to two, which is 10 in binary: write 0 and carry 1 again.
3. **Fours column.** Only the carry is left, so write 1.

The answer is 100, which is four. A half adder can do the ones column. It cannot do the twos column, because that column had three bits to add and a half adder has only two inputs. There is nowhere to plug in the carry that arrived from the right. That missing input is why the circuit is called a *half* adder: it does the work of the first column only. Every column after the first may receive a carry from its right-hand neighbour, so every column after the first needs a circuit with three inputs.

<Quiz id="q3" />

## The full adder {#full-adder}

A column in the middle of a sum adds three bits: one bit from each number, and the carry that came in from the right.

> [!DEFINITION] Full adder
> A full adder is a circuit with three inputs, $A$, $B$ and $C_{in}$ (the carry in, from the column to the right), and two outputs, Sum and $C_{out}$ (the carry out, to the column to the left).

Three bits add up to at most three, and three in binary is 11, so two output digits are still enough. Each of the three inputs can be 0 or 1, which gives $2 \times 2 \times 2 = 2^3 = 8$ possible combinations. The truth table therefore has eight rows. The column Total gives the decimal sum of the three inputs, so you can check each row.

| $A$ | $B$ | $C_{in}$ | Total | $C_{out}$ | Sum |
|---|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 | 0 |
| 0 | 0 | 1 | 1 | 0 | 1 |
| 0 | 1 | 0 | 1 | 0 | 1 |
| 0 | 1 | 1 | 2 | 1 | 0 |
| 1 | 0 | 0 | 1 | 0 | 1 |
| 1 | 0 | 1 | 2 | 1 | 0 |
| 1 | 1 | 0 | 2 | 1 | 0 |
| 1 | 1 | 1 | 3 | 1 | 1 |

Read $C_{out}$ and Sum together and you get the total in binary: 00 for zero, 01 for one, 10 for two and 11 for three.

### A full adder from two half adders {#two-half-adders}

There is no need to design a new circuit from scratch. Think about how you add three small numbers in your head: you add the first two, then add the third to that result. A full adder does the same with two half adders.

1. **First half adder.** It adds $A$ and $B$. Its sum output is a *partial sum*, and its carry output is the *first carry*.
2. **Second half adder.** It adds the partial sum and $C_{in}$. Its sum output is the full adder's final Sum, and its carry output is the *second carry*.
3. **The carry out.** $C_{out}$ is the first carry OR the second carry, made by one OR gate.

This chapter writes OR as a word. The usual symbol for OR is a plus sign, which would be confusing in a chapter where the plus sign also means adding.

![A full adder. A and B go into the first half adder; its partial sum and Cin go into the second half adder, whose sum is the final Sum; the two carries go into an OR gate whose output is Cout.](figures/full-adder.svg)
*Figure 2. A full adder made of two half adders and one OR gate. Both carries feed the OR gate.*

In total a full adder contains two half adders and one OR gate: two XOR gates, two AND gates and one OR gate, five logic gates in all.

Why is a plain OR gate enough to combine the two carries? Consider when each half adder can produce a carry. The first one carries only when $A$ and $B$ are both 1, and in that case its partial sum is 0. The second half adder then adds 0 and $C_{in}$, which is at most 1 and cannot produce a carry. So the two carries are never both 1: at most one of the half adders carries at any time, and the OR gate only has to report whether either of them did. In the truth table, $C_{out}$ is 1 in exactly the rows where the total is 2 or 3, and in each of those rows exactly one of the two half adders supplied the carry.

> [!WARNING]
> Both carries must reach the OR gate. A common slip is to keep only the first carry. In the row $A = 0$, $B = 1$, $C_{in} = 1$ the first half adder produces no carry at all, and the carry out comes entirely from the second half adder.

Two traces show the circuit at work. The first adds three 1s; the second adds 0, 1 and 1.

| Step | $A = 1$, $B = 1$, $C_{in} = 1$ | $A = 0$, $B = 1$, $C_{in} = 1$ |
|---|---|---|
| Partial sum, $A \oplus B$ | $1 \oplus 1 = 0$ | $0 \oplus 1 = 1$ |
| First carry, $A \cdot B$ | $1 \cdot 1 = 1$ | $0 \cdot 1 = 0$ |
| Sum, partial sum $\oplus\, C_{in}$ | $0 \oplus 1 = 1$ | $1 \oplus 1 = 0$ |
| Second carry, partial sum $\cdot\, C_{in}$ | $0 \cdot 1 = 0$ | $1 \cdot 1 = 1$ |
| $C_{out}$, first carry OR second carry | 1 OR 0 = 1 | 0 OR 1 = 1 |
| $C_{out}$ and Sum together | 11, which is 3 | 10, which is 2 |

In decimal, $1 + 1 + 1 = 3$ and $0 + 1 + 1 = 2$, so both traces agree with ordinary arithmetic.

The full adder is one column of the addition you learned at school. $C_{in}$ is the small carry digit you write above a column before adding it, and $C_{out}$ is the carry digit you write above the next column to the left.

<Quiz id="q4" />

<Quiz id="q5" />

## The ripple-carry adder {#ripple-carry}

One full adder handles one column. To add two numbers that are four bits long, use four full adders, one per column, and connect the carry out of each to the carry in of the next one on its left. A row of dominoes is a good picture. Each domino can fall only after the one beside it has pushed it over, and in the adder each column can finish only after the carry from the column on its right has arrived.

> [!DEFINITION] Ripple-carry adder
> A ripple-carry adder adds two binary numbers with one full adder per bit. The carry out of each full adder is wired to the carry in of the full adder for the next bit to the left, so carries pass from the rightmost bit towards the leftmost bit.

The bits of a 4-bit number are numbered from the right, starting at 0, as in [Counting in Binary](/counting-in-binary). The first number is $A_3 A_2 A_1 A_0$, the second is $B_3 B_2 B_1 B_0$, and the answer is $S_3 S_2 S_1 S_0$. Bit 0 is the least significant bit, the rightmost one, worth 1; bit 3 is the most significant, worth 8. The full adder for bit 0 has no column to its right, so its carry in is fixed at 0. With a carry in of 0, a full adder gives exactly the outputs of a half adder. The carry out of the bit 3 adder has no column to go to; it leaves the circuit as the adder's final carry out.

The table traces the adder working on 5 + 3, with $A = 0101$ and $B = 0011$. Each row is one full adder, from bit 0 upwards.

| Bit | $A$ | $B$ | $C_{in}$ | Total | Sum | $C_{out}$ |
|---|---|---|---|---|---|---|
| 0 | 1 | 1 | 0 | 2 | 0 | 1 |
| 1 | 0 | 1 | 1 | 2 | 0 | 1 |
| 2 | 1 | 0 | 1 | 2 | 0 | 1 |
| 3 | 0 | 0 | 1 | 1 | 1 | 0 |

Reading the sum bits from bit 3 down to bit 0 gives 1000, which is 8, and $5 + 3 = 8$. The final carry out is 0, so the answer fits in four bits. Notice what the carry did. It was created in bit 0, where both inputs were 1, and then travelled through bits 1 and 2 before it settled in bit 3 as the single 1 of the answer.

![Four full adders in a row adding 0101 and 0011. The carries between them are 1, 1 and 1, the final carry out is 0 and the sum bits read 1000, which is 8.](figures/ripple-5-plus-3.svg)
*Figure 3. A 4-bit ripple-carry adder adding 5 and 3. Above each full adder, the left wire carries the bit of A and the right wire the bit of B; the sum bit comes out below. The carry enters on the right as 0 and moves leftwards.*

### The last carry and overflow {#overflow}

Four bits can hold the numbers 0 to 15. [Sound, Negative Numbers and Overflow](/sound-negative-numbers-and-overflow) described what happens when a result is too big for the space it must fit in, like a car's odometer rolling past its largest reading back to all zeros. That problem is called **overflow**, and in the ripple-carry adder you can see it on a single wire. Add 15 + 1, with $A = 1111$ and $B = 0001$.

| Bit | $A$ | $B$ | $C_{in}$ | Total | Sum | $C_{out}$ |
|---|---|---|---|---|---|---|
| 0 | 1 | 1 | 0 | 2 | 0 | 1 |
| 1 | 1 | 0 | 1 | 2 | 0 | 1 |
| 2 | 1 | 0 | 1 | 2 | 0 | 1 |
| 3 | 1 | 0 | 1 | 2 | 0 | 1 |

The four sum bits are 0000, which is 0, and that is plainly wrong. The final carry out, however, is 1. If you put it in front of the four sum bits as a fifth bit you get 10000, which is 16, the correct answer. The true sum needs five bits and the adder has room for four.

> [!IMPORTANT]
> When the final carry out of an adder is 1, the true sum of two numbers that are never negative does not fit in the adder's bits. The carry-out wire is an overflow detector. Reading only the sum bits of 15 + 1 gives 0, so a computer must check this wire.

A processor notes the value of this wire after every addition, and a later chapter on the part of the processor that does arithmetic shows how it is used.

Overflow is behind some familiar glitches. Suppose a simple game stored its score in four bits. At 15 points, one more point would turn the score into 0, exactly as in the table. Real games use many more bits, but the same thing happens when a score reaches the largest value its bits can hold. A counter that suddenly shows a large negative number is another sign of overflow: the [overflow chapter](/sound-negative-numbers-and-overflow) explained how a pattern whose leftmost bit is 1 can stand for a negative number, and an addition that runs past the largest positive value lands on such a pattern.

Overflow has also had expensive consequences. In 1996 the first flight of the European Space Agency's Ariane 5 rocket ended about 37 seconds after launch. Software in its inertial reference system, the unit that tells the rocket how it is moving, converted a value related to the rocket's sideways speed into a number stored in only 16 bits. The value was larger than 16 bits could hold, the conversion failed and the unit stopped working. The flight computer then received error data in place of real measurements, steered hard in response, and the rocket broke apart. Nothing was wrong with the arithmetic itself. The space set aside for the result was too small for the value it had to hold.

> [!DEEPER] Going deeper
> The carry-out rule is the rule for numbers that are never negative, often called unsigned numbers. For numbers that can be negative, stored in two's complement, the test is different. In four bits, $0111 + 0001$ (seven plus one) gives sum bits $1000$ with a final carry out of 0, yet $1000$ read as a two's-complement number is $-8$, so the signed answer has overflowed. The rule for signed numbers looks at the two leftmost bits: if both inputs have the same leftmost bit and the result's leftmost bit differs from it, the signed sum has overflowed. The adder itself is the same circuit either way; only the way you read its outputs changes.

<Quiz id="q6" />

### Why it is called "ripple" {#ripple-delay}

The logic gates in a circuit do not respond instantly. When an input changes, a transistor needs a tiny amount of time to switch, so the output of a logic gate settles on its new value a moment later.

> [!DEFINITION] Propagation delay
> The propagation delay of a logic gate or circuit is the time between a change at its inputs and the moment its output has settled on the new value. When signals pass through several logic gates one after another, the delays add up.

In a ripple-carry adder, the full adder for bit 1 cannot know its final answer until the carry from bit 0 has settled. Bit 2 waits for bit 1, and bit 3 waits for bit 2. The carry moves along the chain from right to left like a ripple spreading across water, which gives the adder its name. If one full adder takes one "full-adder delay" to settle once its carry in is ready, sum bit 0 is final after one delay, sum bit 1 after two, sum bit 2 after three, and sum bit 3 and the final carry after four. Figure 4 draws this as a timeline.

![A timeline with one bar per output: sum bit 0 is final after 1 full-adder delay, sum bit 1 after 2, sum bit 2 after 3, and sum bit 3 and the carry-out after 4.](figures/ripple-timing.svg)
*Figure 4. When each output of a 4-bit ripple-carry adder is final. Each bar ends one full-adder delay after the bar above it, because each bit waits for the carry from its right.*

For four bits the total wait is four full-adder delays, which is a tiny amount of time. Modern processors, however, add numbers that are 64 bits long. A 64-bit ripple-carry adder would make the last bit wait for 64 full adders in a row, and for a processor that must finish billions of additions every second, that is too slow.

Real processors therefore use faster designs, the best known being the **carry-lookahead adder**. It adds extra logic gates that look at all the input bits at once and work out several carries together, instead of waiting for each carry to arrive from the column on the right. The answers are exactly the same as a ripple-carry adder's; only the waiting is shorter. The idea of one adding circuit per column, with carries passed towards the left, stays the same, and the lookahead logic is a shortcut through the chain.

> [!DEEPER] Going deeper
> Counting single logic gates gives a finer picture. In a full adder made of two half adders, the carry in reaches the carry out through two logic gates, an AND and then the OR. Assume every logic gate takes one gate delay. In bit 0 the carry out is ready after three gate delays (the XOR making the partial sum, the AND and the OR), and each further bit adds two more. A 4-bit ripple-carry adder therefore has its final carry ready after 9 gate delays, and a 64-bit one only after 129.
>
> A carry-lookahead adder looks at each column in a new way. A column *generates* a carry when $A$ and $B$ are both 1, that is when $A \cdot B = 1$, whatever arrives from the right. A column *propagates* a carry when exactly one of $A$ and $B$ is 1, that is when $A \oplus B = 1$: then a carry arriving from the right passes straight through. The carry into a column is 1 when some column to its right generates a carry and every column in between propagates it. That condition can be written for every column directly from the input bits, using a few AND gates and one OR gate, so all the carries settle after a fixed small number of gate delays. The price is more logic gates. The computer organisation series works through this design in detail.

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: the calculator's sum {#exercise}

Return to the calculator from the start of the chapter. Write 6 and 7 as 4-bit binary numbers, trace them through a 4-bit ripple-carry adder one full adder at a time, and check the result. Then say what the adder reports for 9 + 7.

> [!SOLUTION] Show solution
> 1. **The inputs.** Six is $4 + 2$, so $A = 0110$; seven is $4 + 2 + 1$, so $B = 0111$.
> 2. **Bit 0.** $0 + 1$ with carry in 0 makes 1: sum bit 1, carry out 0.
> 3. **Bit 1.** $1 + 1$ with carry in 0 makes 2: sum bit 0, carry out 1.
> 4. **Bit 2.** $1 + 1$ with carry in 1 makes 3: sum bit 1, carry out 1. This is the row of the full adder's truth table where all three inputs are 1.
> 5. **Bit 3.** $0 + 0$ with carry in 1 makes 1: sum bit 1, carry out 0.
> 6. **The result.** The sum bits, read from bit 3 down, are 1101, which is $8 + 4 + 1 = 13$. The final carry out is 0, so 13 fits in four bits and the answer is correct.
> 7. **Nine plus seven.** With $A = 1001$ and $B = 0111$, bit 0 adds $1 + 1$ and produces a carry, and every later column adds a 1 and the arriving carry, which again makes 2. All four sum bits are 0 and the final carry out is 1. The four sum bits read 0, but the carry out shows that the true answer, 10000 or 16, does not fit.

## Going further {#going-further}

The [next chapter](/multiplexers-decoders-and-latches) builds three more circuits from logic gates: a multiplexer that chooses one of several inputs, a decoder that turns a binary number into a single active wire, and the first circuits that can remember a bit. For the same adders at an engineer's depth, with signed overflow, subtraction and carry-lookahead adders worked out gate by gate, see [Computer Arithmetic I: Adders, Subtraction, Overflow and Carry Lookahead](/computer-arithmetic-from-fast-adders-to-floating-point) in the computer organisation series.
