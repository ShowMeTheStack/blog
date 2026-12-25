---
title: "Logic Gates: AND, OR, NOT, NAND, NOR and XOR"
slug: "logic-gates-and-boolean-logic"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a few switches make a decision: the AND, OR and NOT gates, the truth tables that describe them, how each is wired from switches, and the NAND, NOR, XOR and XNOR gates built on top of them."
tags: [how-computers-work, logic-gates, boolean-logic, truth-tables, nand, xor, beginners]
series: "how-computers-work"
series_order: 6
teaches: [hcw-logic-gate, hcw-boolean-logic, hcw-truth-table, hcw-and-gate, hcw-or-gate, hcw-not-gate, hcw-nand-and-nor, hcw-xor-and-xnor, hcw-universal-gate]
mentions: [george-boole, claude-shannon, cmos, de-morgans-laws, binary-addition, series-and-parallel-circuits]
prerequisites: [electricity-and-the-transistor, analog-digital-and-switches, sound-negative-numbers-and-overflow]
merged_from: []
---

A microwave oven makes a small decision every time someone uses it. It starts heating only when two things are both true: the door is shut, and someone has pressed start. Pressing start with the door open does nothing. Shutting the door and walking away without pressing anything does nothing either. Nobody sits inside the oven checking the door. A few switches, wired in the right pattern, make the decision by themselves.

The first chapters of this series built the parts. A [transistor](/electricity-and-the-transistor#transistor) is a switch that electricity itself can flip, and the output of one transistor can control the next one. A [bit](/analog-digital-and-switches#bit) is a single on-or-off value, and the [previous chapter](/sound-negative-numbers-and-overflow) finished showing that numbers, letters, pictures and sounds are all stored as patterns of bits. This chapter asks what a machine can do with bits once it has them. The answer begins with decisions like the microwave's, made by small circuits called logic gates.

## Decisions in everyday sentences {#everyday-logic}

People state their decisions in sentences built around three small words: *and*, *or* and *not*.

- If the kettle has water in it **and** its switch is pressed down, it boils.
- If a message arrives **or** I press the side button, my phone screen lights up.
- If my phone is **not** connected to Wi-Fi, it shows a warning symbol.

Each sentence takes facts that are either true or false and produces one more fact that is either true or false. The three words follow fixed rules.

- **AND** gives true only when both facts are true. A kettle with water but with its switch up stays cold, and an empty kettle with its switch down should not boil at all.
- **OR** gives true when at least one fact is true. That includes the case where both are true: if a message arrives at the moment I press the button, the screen lights up just the same.
- **NOT** takes a single fact and gives its opposite. "Connected" becomes "not connected".

A machine can follow the same rules once each fact is a bit.

> [!DEFINITION] Logic gate
> A **logic gate** is a tiny circuit, made of a handful of transistors, that reads one or two input bits and produces one output bit according to a fixed rule. Its inputs and its output are wires. A wire at a high voltage stands for 1, which also means true. A wire at zero voltage stands for 0, which means false.

Rules can be chained into longer ones. A garden sprinkler might follow this rule: water the garden if it is morning AND it is NOT raining AND (the soil is dry OR the timer says it is time). Brackets work as they do in arithmetic, so the part inside them is settled first. On a clear morning when the soil is still damp but the timer has come round, the bracket is true because of the timer, and the sprinkler runs. On a rainy morning nothing else matters: "NOT raining" is false, and one false part is enough to make the whole AND false. Four yes-or-no facts can be combined in 16 different ways, as the [doubling rule](/analog-digital-and-switches#doubling) predicts, and only 3 of those combinations turn the sprinkler on.

AND, OR and NOT are enough to describe any decision that depends on yes-or-no facts, however long the rule. Every decision a computer makes is assembled from them. That is why logic gates sit at the boundary between the electricity of the first chapter and the computing of the rest of this series: voltages go in, and a decision comes out. A cluster of logic gates as large as the sprinkler's settles on its answer in a fraction of a nanosecond, which is a billionth of a second.

> [!WARNING] Logic's OR includes "both"
> In everyday speech, "or" often means one or the other but not both. A breakfast menu offering "tea or coffee" expects you to choose one. The OR of logic is true whenever at least one of its facts is true, so it is also true when both are. The choose-one meaning of "or" is a separate operation with its own logic gate, XOR, which appears later in this chapter.

<Quiz id="q1" />

## Boolean logic: an algebra of true and false {#boolean-logic}

The rules for AND, OR and NOT were written down long before anyone built a computer. In the 1840s George Boole, an English mathematician who was largely self-taught, set out to turn reasoning into algebra. School algebra calculates with numbers, using addition and multiplication. Boole's algebra calculates with only two values, true and false, using AND, OR and NOT where school algebra uses addition and multiplication. He published the idea in a short book in 1847, *The Mathematical Analysis of Logic*, and in full in 1854 in *An Investigation of the Laws of Thought*. Readers at the time found the work ingenious but abstract, and few saw any practical use for it.

The practical use arrived 90 years after the first book. In 1937 Claude Shannon, a graduate student at the Massachusetts Institute of Technology (MIT), showed in his master's thesis that Boole's algebra describes circuits of switches exactly, such as the relay switches in telephone exchanges. A switch that is closed behaves like true, an open one like false, two switches one after the other behave like AND, and two side by side behave like OR. An engineer could therefore design a switching circuit by writing a Boolean expression and simplifying it with algebra, instead of by trial and error.

> [!DEFINITION] Boolean logic
> **Boolean logic** is logic with exactly two values, true and false, usually written 1 and 0, combined with operations such as AND, OR and NOT.

The match with transistors is direct. A transistor that conducts current stands for 1, and one that blocks current stands for 0. The algebra Boole wrote with pen and paper describes exactly what a network of transistors does. Every decision a program makes, from checking a password to choosing the next photo in a gallery, is carried out inside the processor as a web of Boolean operations, billions of them every second.

It is easy to assume that this mathematics was invented for computers. It is about a century older than the first electronic computers.

> [!DEEPER] Going deeper
> With 0 and 1 as the only values, AND gives exactly the answers of multiplication: $1 \times 1 = 1$, and anything multiplied by 0 is 0. OR is almost addition: $0 + 0 = 0$ and $0 + 1 = 1$, but 1 OR 1 is 1, while $1 + 1 = 2$, which is not a Boolean value at all. Because of differences like this, Boolean algebra has rules that school algebra lacks. For example, A AND A is simply A, whereas $a \times a$ is usually not $a$. The [next chapter](/truth-tables-and-boolean-algebra) collects these rules and uses them to simplify circuits.

<Quiz id="q2" />

## The AND gate {#and-gate}

The AND gate answers the microwave's question: are both inputs 1?

> [!DEFINITION] AND gate
> An **AND gate** takes two input bits, usually called A and B, and produces 1 only if A and B are both 1. For every other pair of inputs it produces 0.

A rule like this is easiest to read as a table that lists every possible input with the output it produces.

> [!DEFINITION] Truth table
> A **truth table** lists every combination of input values, one combination per row, together with the output for each. A rule with one input has 2 rows, for 0 and 1. Each extra input doubles the number of rows, so a rule with $n$ inputs has $2^n$ rows.

Two inputs therefore give $2^2 = 4$ rows, and three inputs would give $2^3 = 8$. For the microwave, let A stand for "the door is shut" and B for "start has been pressed".

| A (door shut) | B (start) | A AND B | Oven |
|---|---|---|---|
| 0 | 0 | 0 | stays off |
| 0 | 1 | 0 | stays off |
| 1 | 0 | 0 | stays off |
| 1 | 1 | 1 | heats |

The rows are listed in counting order: read as two-digit binary numbers, the inputs go 00, 01, 10 and 11, which are [0, 1, 2 and 3](/counting-in-binary). Reading row by row:

1. Door open, start not pressed: nothing happens.
2. Door open, start pressed: still nothing. This is the safety row, the reason the door is checked at all.
3. Door shut, start not pressed: nothing.
4. Door shut and start pressed: the oven heats.

A short way to remember AND: its output is 1 in just one row, the row where every input is 1. A single 0 on any input forces the output to 0.

Circuit diagrams draw an AND gate as the shape at the top of Figure 1, with a flat back where the inputs enter and a rounded front where the output leaves.

![At the top, the AND gate symbol: a shape with a flat back on the left, where inputs A and B enter, and a rounded front on the right, where the output A AND B leaves. Below, a circuit drawn from top to bottom: power, switch A, switch B, a point labelled output, a lamp, and ground, all on one line.](figures/and-series.svg)

*Figure 1. The AND gate symbol, and an AND gate made from two switches in series. Current reaches the lamp only when both switches are closed.*

The lower half of Figure 1 shows how to build the rule from switches. Two switches are placed **in series**, which means one after the other on a single path from power down to ground. After the second switch comes the output point and then a lamp. Input A controls the first switch and input B the second, and an input of 1 closes its switch. Current can flow from power to ground only if it gets through both switches. When both are closed, the lamp lights and the output point sits at a high voltage, which is 1. If either switch is open, the path is broken, no current flows, and the output point sits at zero voltage, which is 0.

A garden hose with two taps fitted one after the other behaves the same way. Water comes out of the end only if both taps are open. In a real AND gate the two switches are transistors, so this is the transistor chain of the first chapter put to work: by placing transistors one after another, the flow of current depends on several conditions at once.

Real chips build their logic gates in a slightly more refined style called **CMOS**, which uses transistors of two opposite kinds working in pairs so that the output is always held firmly at either a high voltage or zero voltage. The series idea is still inside every CMOS AND gate; the [last section](#universal-nand) looks at it more closely.

<Quiz id="q3" />

## The OR gate {#or-gate}

The OR gate asks a more relaxed question: is at least one input 1?

> [!DEFINITION] OR gate
> An **OR gate** takes two input bits and produces 1 if either of them is 1, or both are. It produces 0 for just one pair of inputs: 0 and 0.

Take the phone screen, with A standing for "a message arrives" and B for "the side button is pressed".

| A (message) | B (button) | A OR B | Screen |
|---|---|---|---|
| 0 | 0 | 0 | dark |
| 0 | 1 | 1 | lit |
| 1 | 0 | 1 | lit |
| 1 | 1 | 1 | lit |

The screen stays dark only in the first row, when nothing happens at all. Put this table beside the AND table and they look like mirror images. The AND output column has three 0s and one 1; the OR output column has three 1s and one 0.

The OR symbol at the top of Figure 2 has a curved back and a pointed front.

![At the top, the OR gate symbol: a shape with a curved back on the left, where inputs A and B enter, and a pointed front on the right, where the output A OR B leaves. Below, a circuit in which the wire from power splits into two side-by-side branches, one through switch A and one through switch B. The branches join again above a point labelled output, followed by a lamp and ground.](figures/or-parallel.svg)

*Figure 2. The OR gate symbol, and an OR gate made from two switches in parallel. Current reaches the lamp when either switch is closed.*

To build OR from switches, the two switches are placed **in parallel**, which means side by side on two separate branches that leave the power wire together and meet again before the output. Current now has two possible routes. If switch A is closed, current flows through the left branch; if switch B is closed, it flows through the right one; if both are closed, it uses both. Only when both switches are open is every route blocked. The water picture is a tank feeding a garden through two separate pipes, each with its own tap: water reaches the garden if either tap is open.

The two circuits use exactly the same parts. Only the wiring differs, and the wiring alone decides whether the parts compute AND or OR. A slogan worth remembering is that **AND is series and OR is parallel**. The pattern appears outside computers too. Older strings of festive lights were wired in series, so a single failed bulb broke the path and the whole string went dark: the string lit only if bulb 1 AND bulb 2 AND every other bulb worked. Strings wired in parallel give each bulb its own branch, so the rest stay lit when one fails.

<Quiz id="q4" />

## The NOT gate {#not-gate}

The third basic logic gate has a single input, and it turns that input into its opposite.

> [!DEFINITION] NOT gate (inverter)
> A **NOT gate**, which engineers usually call an **inverter**, flips a single bit: 0 becomes 1, and 1 becomes 0.

With only one input, its truth table has just 2 rows. For the Wi-Fi warning, the input is "connected" and the output is "show the warning".

| A (connected) | NOT A (show warning) |
|---|---|
| 0 | 1 |
| 1 | 0 |

The symbol at the top of Figure 3 is a triangle pointing towards the output, with a small circle at its tip. That circle, called a **bubble**, means "invert the result". It will appear again on the symbols of other logic gates, always with the same meaning.

![At the top, the NOT gate symbol: a triangle pointing right with a small circle at its tip; input A enters on the left and NOT A leaves on the right. Below, a circuit drawn from top to bottom: power, a resistor, a point labelled output, a box labelled transistor whose control is the input wire, and ground. Two lines underneath read: input 1, transistor on, output 0; and input 0, transistor off, output 1.](figures/not-inverter.svg)

*Figure 3. The NOT gate symbol, and an inverter made from a resistor and one transistor.*

Building NOT needs one new part.

> [!DEFINITION] Resistor
> A **resistor** is a component that lets current through, but only reluctantly. In a logic gate it acts as a gentle pull: it draws the voltage of a wire towards one side when nothing stronger pulls the wire the other way.

In Figure 3 the resistor connects power to the output point, and the transistor connects the output point to ground. The input wire drives the transistor's control.

- **Input 1.** The transistor is on, so it joins the output point firmly to ground. The output drops to zero voltage, which is 0. A little current flows from power through the resistor and the transistor, and the resistor keeps that current small.
- **Input 0.** The transistor is off, so the output point has no path to ground. The resistor pulls it up to the voltage of the power wire, which is 1.

The firm connection through a transistor that is on always wins over the gentle pull of the resistor. That is what makes the output the opposite of the input. Real chips replace the resistor with a second transistor, which pulls the output up firmly and wastes less current; the [last section](#universal-nand) explains how.

AND, OR and NOT are the fundamental three. Every other logic gate, and every computation a computer performs, can be built by connecting them together.

<Quiz id="q5" />

## NAND and NOR {#nand-nor}

Logic gates combine like toy building bricks: the output wire of one can become an input wire of the next. The two most useful combinations put a NOT straight after an AND or an OR.

> [!DEFINITION] NAND and NOR
> A **NAND gate** (short for NOT AND) does the reverse of AND. It gives 0 for the single input pair 1 and 1, and 1 for everything else. A **NOR gate** (NOT OR) does the reverse of OR. It gives 1 for the single input pair 0 and 0, and 0 for everything else.

A car's seat-belt warning light behaves like a NAND gate. Let A stand for "the driver's belt is fastened" and B for "the front passenger's belt is fastened", with someone sitting in both seats. The light stays on unless both belts are fastened, so it goes out in only one row: the row where A and B are both 1.

A NOR gate fits a "quiet" light outside a room where someone is recording a podcast. Let A stand for "the doorbell is ringing" and B for "the phone is ringing". The green light comes on only when neither is ringing. Any activity at all, on either input, switches the output of a NOR gate off, and only complete silence gives 1.

In the table below, the Belt column is the seat-belt light and the Quiet column is the quiet light.

| A | B | NAND | Belt | NOR | Quiet |
|---|---|---|---|---|---|
| 0 | 0 | 1 | on | 1 | on |
| 0 | 1 | 1 | on | 0 | off |
| 1 | 0 | 1 | on | 0 | off |
| 1 | 1 | 0 | off | 0 | off |

The NAND column is the AND column with every bit flipped, and the NOR column is the OR column flipped. The symbols follow the same idea. A NAND is drawn as the AND shape with a bubble at its output, and a NOR as the OR shape with a bubble at its output. The bubble again means "invert the result".

## XOR and XNOR {#xor-xnor}

The choose-one meaning of "or" from the start of the chapter has its own logic gate.

> [!DEFINITION] XOR gate
> An **XOR gate** (exclusive OR) compares two input bits. It produces 1 when they differ and 0 when they match.

The light over a staircase shows XOR at work. There is one switch at the bottom of the stairs and one at the top, and flipping either switch changes the light, whatever the other one is doing. Wired so that the light is on when the two switches point different ways, the light is A XOR B.

| A | B | A XOR B | Light |
|---|---|---|---|
| 0 | 0 | 0 | off |
| 0 | 1 | 1 | on |
| 1 | 0 | 1 | on |
| 1 | 1 | 0 | off |

Compare this with the OR table. The first three rows are identical, and the OR and XOR gates disagree only in the bottom row, the one with 1 on both inputs. OR says 1 there; XOR says 0. The "tea or coffee" on a menu is an XOR, since asking for both breaks the rule.

XOR can be built from the three basic logic gates. In words, XOR means "at least one, but not both". "At least one" is A OR B. "Both" is A AND B, so "not both" is NOT (A AND B). Joining the two parts with AND gives

$$A \text{ XOR } B = (A \text{ OR } B) \text{ AND NOT } (A \text{ AND } B).$$

Figure 4 wires this up from 4 logic gates: an OR and an AND that both receive A and B, a NOT after the AND, and a final AND that combines the OR's output with the NOT's output.

![Input A and input B each feed both an OR gate and an AND gate. The AND gate's output passes through a NOT gate. A final AND gate takes the OR gate's output and the NOT gate's output, and its output is labelled A XOR B.](figures/xor-build.svg)

*Figure 4. XOR built from four basic logic gates: at least one input is 1, and they are not both 1.*

A truth table with a column for each wire checks the circuit.

| Inputs | A OR B | A AND B | NOT (A AND B) | final AND |
|---|---|---|---|---|
| A = 0, B = 0 | 0 | 0 | 1 | 0 |
| A = 0, B = 1 | 1 | 0 | 1 | 1 |
| A = 1, B = 0 | 1 | 0 | 1 | 1 |
| A = 1, B = 1 | 1 | 1 | 0 | 0 |

The last column matches the XOR table row for row. The bottom row shows the "but not both" part doing its job: the OR gate says 1 and the AND gate says 1, the NOT turns that 1 into a 0, and the final AND of 1 and 0 gives 0. The NOT acts as a veto on the one row where OR and XOR disagree.

The XOR symbol is the OR shape with an extra curved line drawn across the inputs, just behind its curved back.

XOR matters far beyond staircases, because the XOR gate is the one that adds. When you add two single bits, the digit you write down is 0 for $0 + 0$, 1 for $0 + 1$ or $1 + 0$, and 0 again for $1 + 1$, which is 10 in binary, with 1 carried to the next column. That written digit is exactly A XOR B, and the carry is A AND B. A later chapter builds a complete adding circuit from this observation.

> [!DEFINITION] XNOR gate
> An **XNOR gate** is XOR reversed. It produces 1 for a matching pair of inputs, both 0 or both 1, and 0 for a mismatched pair. Because it reports whether two bits are equal, it is also called the **equivalence gate**.

A quiz app that lights a green tick when two players gave the same answer to a yes-or-no question is computing XNOR. Its table has 1 in the rows 00 and 11 and 0 in the rows 01 and 10, and its symbol is the XOR symbol with a bubble at the output.

The table below collects all seven logic gates of this chapter, one gate per row, with a column for each of the four input pairs. Each column heading writes the two input bits side by side, A first, so 01 means A = 0 and B = 1. NOT has only one input, so its row shows NOT A.

| Logic gate | 00 | 01 | 10 | 11 |
|---|---|---|---|---|
| AND | 0 | 0 | 0 | 1 |
| OR | 0 | 1 | 1 | 1 |
| NOT A | 1 | 1 | 0 | 0 |
| NAND | 1 | 1 | 1 | 0 |
| NOR | 1 | 0 | 0 | 0 |
| XOR | 0 | 1 | 1 | 0 |
| XNOR | 1 | 0 | 0 | 1 |

<Quiz id="q6" />

## NAND: one logic gate that builds all the others {#universal-nand}

NAND looks like a small variation on AND, yet every other logic gate can be built from NAND gates alone.

> [!DEFINITION] Universal logic gate
> A logic gate is **universal** when every other logic gate can be built from copies of it alone. NAND is universal, and so is NOR.

Three constructions, drawn in Figure 5, show why NAND is universal. Once a single logic gate can make NOT, AND and OR, it can make any circuit that those three can make, and the earlier sections showed that those three can express any decision.

![Three drawings stacked from top to bottom. NOT from 1 NAND: input X goes to both inputs of one NAND gate, whose output is NOT X. AND from 2 NANDs: A and B enter a NAND gate, and its output goes to both inputs of a second NAND gate, whose output is A AND B. OR from 3 NANDs: A goes to both inputs of one NAND gate and B to both inputs of another, and their two outputs enter a third NAND gate, whose output is A OR B.](figures/nand-builds.svg)

*Figure 5. NOT, AND and OR made from NAND gates alone.*

**NOT from 1 NAND.** Connect both inputs of a NAND to the same wire X. The NAND gate then computes NOT (X AND X). Now X AND X is just X, since 1 AND 1 is 1 and 0 AND 0 is 0, so the output is NOT X. A NAND with its inputs tied together is an inverter.

**AND from 2 NANDs.** A NAND gives the opposite of AND. Feeding its output into a second NAND used as an inverter turns it back again, so two NANDs in a row compute A AND B.

**OR from 3 NANDs.** First invert each input with its own NAND-as-inverter, then feed the two results into a third NAND. To see why this is OR, ask when A OR B gives 0. That happens in a single case, with A and B both 0. So "A OR B" means the same as "A and B are not both 0", which is NOT (NOT A AND NOT B), and that is exactly a NAND of NOT A and NOT B. Turning an OR into a NAND of inverted inputs like this is one of De Morgan's laws, which the next chapter treats properly.

Chip makers rely on this. A factory process that repeats one kind of logic gate millions of times is simpler and cheaper to design and check than one that mixes many kinds. NAND has a second advantage: in CMOS, the style real chips use, a NAND gate needs only 4 transistors, while an AND gate needs 6, because a CMOS AND is a NAND followed by a NOT of 2 transistors. In silicon, the NAND gate is the more basic one, and the AND gate is built on top of it.

> [!DEEPER] Going deeper
> CMOS builds every logic gate from two opposite kinds of transistor. An **n-type** transistor is on when its control is 1, like the transistors in this chapter so far. A **p-type** transistor is the reverse: it is on when its control is 0. A CMOS inverter puts a p-type transistor above the output, joining it to power where the resistor used to be, and an n-type below the output, joining it to ground. An input of 0 turns on the p-type, which joins the output firmly to power; an input of 1 turns on the n-type, which joins it firmly to ground. At any moment exactly one of the two transistors is on, so the output is always held firmly and almost no current flows while the input stays still. This is one reason a phone can hold billions of transistors without overheating.
>
> A CMOS NAND gate uses 4 transistors. Two p-type transistors sit side by side, in parallel, between power and the output, so that a 0 on either input connects the output to power. Two n-type transistors sit one after the other, in series, between the output and ground, so that the output reaches ground only when both inputs are 1. The series idea from the AND gate is the lower half of the NAND. Adding the 2-transistor inverter after it makes an AND gate of 6 transistors.

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: a NOR made of NANDs {#exercise}

NOR is universal as well, but suppose a chip offers only NAND gates and a design needs a NOR. Using the constructions of the last section, build a NOR from NAND gates. How many NANDs does it take? Check your circuit against the NOR table, row by row.

> [!SOLUTION] Show solution
> 1. NOR means NOT OR, so the circuit is an OR followed by a NOT.
> 2. An OR made from NANDs takes 3 NAND gates: one inverter for A, one for B, and a NAND that combines them.
> 3. A NOT takes 1 more NAND, with both of its inputs tied to the output of the OR.
> 4. The total is $3 + 1 = 4$ NAND gates.
> 5. The table follows the wires from left to right. The last column matches the NOR table, with its single 1 in the row where A and B are both 0.
>
> | Inputs | NOT A | NOT B | OR | NOR |
> |---|---|---|---|---|
> | A = 0, B = 0 | 1 | 1 | 0 | 1 |
> | A = 0, B = 1 | 1 | 0 | 1 | 0 |
> | A = 1, B = 0 | 0 | 1 | 1 | 0 |
> | A = 1, B = 1 | 0 | 0 | 1 | 0 |

## Going further {#going-further}

Seven logic gates are enough to describe one decision at a time. The [next chapter](/truth-tables-and-boolean-algebra) uses truth tables as a design tool, simplifies circuits with the rules of Boolean algebra, and wires logic gates into circuits that recognise patterns of bits. The same operations appear in program code: the C series covers the logical and bitwise operators that carry out AND, OR, NOT and XOR in [Truth, Logic, and Bits](/are-you-logical), and the data structures series puts XOR to clever use in [Bit Manipulation for Algorithms](/bit-manipulation).
