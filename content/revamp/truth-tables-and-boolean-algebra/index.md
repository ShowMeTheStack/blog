---
title: "Truth Tables, Boolean Algebra and Combining Gates"
slug: "truth-tables-and-boolean-algebra"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to work out exactly what any combination of logic gates does, how a few rules and De Morgan's laws make a circuit smaller before it is built, and how small circuits that recognise a number, compare two bits and test two numbers for equality are designed and checked."
tags: [how-computers-work, truth-tables, boolean-algebra, de-morgan, logic-circuits, propagation-delay, abstraction, beginners]
series: "how-computers-work"
series_order: 7
teaches: [hcw-truth-table-method, hcw-boolean-algebra-rules, hcw-de-morgan-laws, hcw-bubble-pushing, hcw-detector-circuits, hcw-comparator-circuits, hcw-equality-circuit, hcw-propagation-delay, hcw-abstraction]
mentions: [logic-gates, nand-gate, xnor-gate, zero-flag, clock-signal, adder, transistor]
prerequisites: [logic-gates-and-boolean-logic]
merged_from: []
---

The [previous chapter](/logic-gates-and-boolean-logic) met the logic gates one at a time: AND, OR and NOT, and the gates built from them, NAND, NOR, XOR and XNOR. A single gate answers a very small question about one or two bits. The processor in a phone answers bigger questions all the time, such as whether two numbers are equal or whether a result came out as zero. It does so by wiring gates together, so that the output of one gate becomes an input of the next.

This chapter is about such combinations. It shows how to find out exactly what a combination of logic gates does, how to rewrite a combination into a smaller one that behaves the same, and how to go the other way, from a plain question to a circuit that answers it. The last sections explain why a long chain of gates is slow, and how engineers manage designs with billions of gates.

## The logic gates at a glance {#gates}

Every table in this chapter is built from the rules of the logic gates, so they are collected here for reference. A and B are the two inputs; 0 stands for false (off) and 1 for true (on). The first column shows both inputs together, A first, so 01 means that A is 0 and B is 1.

| A B | AND | OR | NAND | NOR | XOR | XNOR |
|---|---|---|---|---|---|---|
| 00 | 0 | 0 | 1 | 1 | 0 | 1 |
| 01 | 0 | 1 | 1 | 0 | 1 | 0 |
| 10 | 0 | 1 | 1 | 0 | 1 | 0 |
| 11 | 1 | 1 | 0 | 0 | 0 | 1 |

A NOT gate has a single input and flips it: NOT 0 is 1 and NOT 1 is 0. Three short readings cover most of the table. AND gives 1 only when both inputs are 1. OR gives 1 if either input is 1, or both are. XOR gives 1 when the two inputs differ. NAND, NOR and XNOR are AND, OR and XOR followed by a NOT, so each of their columns is the opposite of its partner's. In drawings that extra NOT is a small circle on the gate's output, called a **bubble**.

> [!DEEPER] Going deeper
> Engineers usually write these expressions in a shorter notation borrowed from school algebra. A AND B is written $A \cdot B$ or just $AB$, A OR B is written $A + B$, and NOT A is written $\overline{A}$, with a bar over the letter. In that notation the circuit of the next section is $AB + \overline{C}$. This chapter spells the words out, because "+" in this notation does not mean addition: $1 + 1$ here is 1, since 1 OR 1 is 1.

## Truth tables as a tool {#truth-tables}

A drawing of logic gates shows how the wires connect, but it does not say what the circuit does. To know that, you need the output for every possible input. A truth table records exactly that.

> [!DEFINITION] Truth table
> A truth table has one row for each way of setting a circuit's inputs, covering all of them, and shows beside each row the output the circuit produces.

Building one takes three steps.

1. **List every input combination.** A circuit with $n$ inputs has $2^n$ combinations, because each extra input doubles the count, as the chapter on [switches](/analog-digital-and-switches) showed. Write them in binary counting order, from all 0s to all 1s, so that none is missed and none appears twice.
2. **Work through the circuit gate by gate.** Start at the inputs and move toward the output. Give every wire between two logic gates its own column and fill it in, row by row, using the gate rules.
3. **Read the last column.** It is the circuit's answer for each row.

So 3 inputs give 8 rows, 4 inputs give 16 rows and 5 inputs give 32 rows.

### A worked circuit with three inputs {#worked-table}

Figure 1 shows a circuit with three inputs, A, B and C. An AND gate combines A and B; call its output wire P. A NOT gate flips C; call its output wire Q. An OR gate combines P and Q into the final output. As one expression, Output = (A AND B) OR (NOT C). The brackets say which gates work first, as brackets do in ordinary arithmetic.

![A circuit diagram. Inputs A and B go into an AND gate whose output wire is labelled P. Input C goes into a NOT gate whose output wire is labelled Q. P and Q go into an OR gate that gives the output. Red numbers mark the row where A, B and C are all 1: P is 1, Q is 0 and the output is 1.](figures/three-input-circuit.svg)

*Figure 1. The circuit (A AND B) OR (NOT C), with the values of its last row in red.*

Three inputs need 8 rows. The table gives P and Q their own columns before the output column.

| Row | A | B | C | P = A AND B | Q = NOT C | Output = P OR Q |
|---|---|---|---|---|---|---|
| 1 | 0 | 0 | 0 | 0 | 1 | 1 |
| 2 | 0 | 0 | 1 | 0 | 0 | 0 |
| 3 | 0 | 1 | 0 | 0 | 1 | 1 |
| 4 | 0 | 1 | 1 | 0 | 0 | 0 |
| 5 | 1 | 0 | 0 | 0 | 1 | 1 |
| 6 | 1 | 0 | 1 | 0 | 0 | 0 |
| 7 | 1 | 1 | 0 | 1 | 1 | 1 |
| 8 | 1 | 1 | 1 | 1 | 0 | 1 |

Take the second row, where A = 0, B = 0 and C = 1. The AND gate sees 0 and 0, so P = 0. The NOT gate sees 1, so Q = 0. The OR gate then sees 0 and 0, and the output is 0.

Now take the last row, where all three inputs are 1. P = 1, because both inputs of the AND gate are 1. Q = 0, because the NOT gate flips the 1. The OR gate sees 1 and 0, so the output is 1, as the red numbers in Figure 1 show.

Once the table is finished, look at the output column as a whole. It holds 1 in five of the eight rows. Four of those are the rows where C = 0: there Q is 1, and an OR gate with one input at 1 gives 1 whatever its other input is. The fifth is the last row, where C is 1 but A and B are both 1, so P supplies the 1 instead. In words, the circuit says yes when C is off, or when A and B are both on. A finished table often reveals a short description like this one that the drawing hides.

The intermediate columns may look like extra work. They protect against the most common mistake with truth tables, which is to look at a row and guess the final output in one jump. A circuit of ten logic gates is too much to hold in your head at once. Any circuit, however large, can be worked out one gate at a time and one row at a time, and each of those small steps is easy to get right and easy to check.

The method has one cost: the table doubles with every input. Ten inputs need 1,024 rows and twenty need more than a million. People draw truth tables for small circuits and small pieces of big ones; for large circuits, engineers let computer programs do the same row-by-row work. The rules in the next section offer a shortcut that avoids building a table at all.

<Quiz id="q1" />

<Quiz id="q2" />

## Boolean algebra: rules for simplifying {#boolean-algebra}

Two circuits can do exactly the same job with different numbers of logic gates. Every gate takes up space on the chip. Every time a gate's output switches between 0 and 1 it uses a little electrical energy, which in a phone comes from the battery (the [chapter on electricity](/electricity-and-the-transistor) explains why current costs energy), and that energy ends up as heat. Signals also need time to pass through each gate, as a [later section](#delay) explains. A circuit with fewer gates is therefore smaller, cooler and easier on the battery, and it is usually faster.

> [!DEFINITION] Boolean algebra
> Boolean algebra is a set of rules for rewriting expressions built from AND, OR and NOT into other expressions that give the same output for every input. It is named after the English mathematician George Boole.

The simplest rules involve one input A and a fixed value, or A and its own opposite.

| Rule | Expression | Plain reading |
|---|---|---|
| Identity for AND | A AND 1 = A | ANDing with 1 changes nothing |
| Identity for OR | A OR 0 = A | ORing with 0 changes nothing |
| Null for AND | A AND 0 = 0 | a single 0 forces an AND to give 0 |
| Null for OR | A OR 1 = 1 | a single 1 forces an OR to give 1 |
| Complement for AND | A AND (NOT A) = 0 | a signal and its opposite are never both 1 |
| Complement for OR | A OR (NOT A) = 1 | one of a signal and its opposite is always 1 |
| Double NOT | NOT (NOT A) = A | flipping twice gives back the start |

Each rule has only one input, so a truth table of just two rows proves it. Take the null rule for AND. When A = 0 the left side is 0 AND 0, which is 0. When A = 1 it is 1 AND 0, which is also 0. Both rows give 0, so A AND 0 = 0 holds for every input. An everyday picture helps too: a door that needs two keys at once stays shut if one of the keys is lost, whatever you do with the other.

In a circuit, every one of these rules removes gates. An AND gate whose second input is permanently wired to 1 passes A through unchanged, so it can be replaced by a plain wire. An AND gate that receives a signal and that same signal's opposite always gives 0, so both it and the NOT gate in front of it can be removed and the output wire connected straight to 0.

You do not need to memorise the table. Each rule follows from the rules of the logic gates at the start of the chapter, and after a little practice they read as common sense.

<Quiz id="q3" />

## De Morgan's laws {#de-morgan}

The rules above deal with a single logic gate. De Morgan's laws, named after the mathematician Augustus De Morgan, say what happens when a NOT is applied to a whole AND or a whole OR.

> [!THEOREM] De Morgan's laws
> 1. NOT (A AND B) = (NOT A) OR (NOT B)
> 2. NOT (A OR B) = (NOT A) AND (NOT B)
>
> In words: the opposite of an AND is an OR of opposites, and the opposite of an OR is an AND of opposites.

Everyday language follows the same laws. A sign at a swimming pool says that you may dive only if a lifeguard is present and the water is deep. When is diving forbidden? Whenever it is false that both conditions hold, which means the lifeguard is absent or the water is shallow (or both). The "and" turned into an "or" as soon as the "not" moved inside. The second law works the same way. "I want neither tea nor coffee" means "not (tea or coffee)", and that is the same as "no tea and no coffee".

Each side of a law has only two inputs, so a four-row truth table checks the first law completely.

| A B | A AND B | NOT (A AND B) | NOT A | NOT B | (NOT A) OR (NOT B) |
|---|---|---|---|---|---|
| 00 | 0 | 1 | 1 | 1 | 1 |
| 01 | 0 | 1 | 1 | 0 | 1 |
| 10 | 0 | 1 | 0 | 1 | 1 |
| 11 | 1 | 0 | 0 | 0 | 0 |

The NOT (A AND B) column and the last column agree on every row, so the two expressions behave identically for every possible input. A table of the same shape for the second law gives the column 1, 0, 0, 0 on both sides.

The common mistake is to move the NOT inside and leave the AND alone, writing NOT (A AND B) as (NOT A) AND (NOT B). The table shows why that fails. When A = 0 and B = 1, NOT (A AND B) is 1, but (NOT A) AND (NOT B) is 1 AND 0, which is 0. The two expressions also disagree when A = 1 and B = 0. Whenever a NOT moves across an AND or an OR, the AND and the OR must swap.

### Bubble pushing {#bubble-pushing}

Engineers apply De Morgan's laws directly on circuit drawings, with a trick called bubble pushing. A NAND gate is an AND shape with a bubble on its output, and it computes NOT (A AND B). The first law says that an OR shape with a bubble on each input, which computes (NOT A) OR (NOT B), behaves exactly the same. So a bubble may slide from a gate's output back to its inputs, provided the gate's shape changes from AND to OR at the same time. The same trick turns a NOR gate into an AND shape with bubbles on both inputs, which is the second law.

> [!DEFINITION] Bubble pushing
> Bubble pushing moves the inversion bubbles from one side of a logic gate to the other. De Morgan's laws allow the move as long as the gate's shape swaps between AND and OR.

![Two rows of drawings. Top row: an AND shape with a bubble on its output, labelled NOT (A AND B), an equals sign, and an OR shape with bubbles on both inputs, labelled (NOT A) OR (NOT B). Bottom row: an OR shape with a bubble on its output, labelled NOT (A OR B), an equals sign, and an AND shape with bubbles on both inputs, labelled (NOT A) AND (NOT B).](figures/bubble-pushing.svg)

*Figure 2. Bubble pushing. Each row shows one circuit behaviour drawn in two ways.*

The laws also give a choice of parts. Suppose a design needs NOT (A AND B). Built literally, it is an AND gate with a NOT gate on its output, 2 gates. De Morgan's first law offers (NOT A) OR (NOT B) instead, which takes two NOT gates and an OR gate, 3 gates; but if NOT A and NOT B already exist on wires for some other part of the circuit, only the OR gate is new. And since NOT (A AND B) is exactly what a NAND gate computes, the whole thing can be a single NAND. All three versions have the same truth table, and the algebra proves it before any of them is built. Choosing the cheapest correct version on paper, before anything is made in silicon, is a large part of what chip designers do.

<Quiz id="q4" />

## Worked example: detecting the number 2 {#detect-two}

The sections so far started from a circuit and asked what it does. Designing goes the other way: it starts from what the circuit should do.

Call the high bit of a 2-bit number A1 and its low bit A0. Together they spell 00, 01, 10 or 11, which are the numbers 0 to 3 in [binary](/counting-in-binary). The task is to design a circuit whose output is 1 when the input is the number 2, and 0 for every other input.

**Step 1: the truth table.** Write the four inputs in counting order and mark the output the task asks for.

| A1 A0 | Number | Output |
|---|---|---|
| 00 | 0 | 0 |
| 01 | 1 | 0 |
| 10 | 2 | 1 |
| 11 | 3 | 0 |

**Step 2: the expression.** The output must be 1 exactly when A1 is 1 and A0 is 0. Saying "A0 is 0" is the same as saying "NOT A0 is 1", so the condition is that A1 and NOT A0 are both 1. That is an AND: Output = A1 AND (NOT A0).

**Step 3: the circuit.** The expression needs one NOT gate and one AND gate, wired as in Figure 3.

![A circuit diagram. The high bit A1 goes straight into an AND gate. The low bit A0 goes through a NOT gate, and the wire coming out, labelled NOT A0, is the AND gate's second input. The AND gate gives the output. Red numbers show the input 10: A1 is 1 and A0 is 0, so the wire NOT A0 carries 1 and the output is 1.](figures/detect-two.svg)

*Figure 3. A detector for the number 2, shown with the input 10.*

**Step 4: check every row.** Work the circuit through all four inputs, exactly as in a truth table.

| A1 A0 | NOT A0 | A1 AND (NOT A0) |
|---|---|---|
| 00 | 1 | 0 |
| 01 | 0 | 0 |
| 10 | 1 | 1 |
| 11 | 0 | 0 |

The last column matches the output the task asked for in every row. Checking every row matters, because the circuit must stay silent for 0, 1 and 3 just as reliably as it fires for 2. A faulty design that fired for both 2 and 3 would pass a test that only tried the input 2.

The same four steps (table, expression, circuit, check) design a detector for any number. To detect 5 on three bits A2, A1 and A0, the table has 8 rows, and exactly one of them, 101, should give 1. Reading that row off gives Output = A2 AND (NOT A1) AND A0. Each bit that should be 1 goes into the AND directly, and each bit that should be 0 goes in through a NOT. An AND gate with three inputs gives 1 only when all three inputs are 1, so only the input 101 makes it fire.

<Quiz id="q5" />

## Combining logic gates into circuits {#combining}

The detector already did what every processor does on an enormous scale: it fed the output of one logic gate into the input of another. A processor is billions of gates connected in this way, and its designers follow a method like the one the detector used.

1. State the question as a yes-or-no question about bits.
2. Write the truth table.
3. Look at the output column for a pattern that matches a logic gate you know.
4. Wire the logic gates, and check every row.

Three small circuits that every processor contains show the method at work.

### Is the number zero? {#zero}

The question is whether a 2-bit number, with bits A and B, is zero. The table has one 1, in the first row.

| A B | Number | Is it zero? |
|---|---|---|
| 00 | 0 | 1 |
| 01 | 1 | 0 |
| 10 | 2 | 0 |
| 11 | 3 | 0 |

The output column reads 1, 0, 0, 0, which is exactly the NOR column in the [table of gates](#gates). So the whole circuit is a single NOR gate with A and B as its inputs. Real processors contain bigger zero detectors of the same kind. They check every bit of a result at once, and their output tells the processor whether a calculation came out as zero.

### Is A greater than B? {#greater}

The question is whether the single bit A is greater than the single bit B. The table again has only one 1.

| A B | Is A greater than B? |
|---|---|
| 00 | 0 |
| 01 | 0 |
| 10 | 1 |
| 11 | 0 |

The 1 sits in the row where A is 1 and B is 0, the same kind of row the detector of 2 picked out. The same reasoning gives A AND (NOT B): a NOT gate and an AND gate, 2 gates in all, wired like Figure 3 with new labels. For A = 1 and B = 0, the NOT gate turns B into 1, and the AND gate sees 1 and 1, so it gives 1. For A = 1 and B = 1, the NOT gate gives 0, so the AND gate sees 1 and 0 and gives 0, which is right because the two bits are equal.

Real numbers have more bits. An 8-bit number runs from 0 to 255, and two of them are compared the way you compare two prices with the same number of digits: start with the leftmost pair, and the first pair that differs decides. Comparing 10110010 with 10101111 (178 and 175), the first three pairs of bits match and the fourth pair is 1 against 0, so the first number is greater, whatever the remaining bits say. A circuit does this with the single-bit pieces from this chapter: an A AND (NOT B) for each pair to spot "greater here", and further logic gates that let a pair's answer count only while every pair to its left has matched.

### Are two numbers equal? {#equality}

Two single bits are equal when both are 0 or both are 1. The table's output column reads 1, 0, 0, 1, which is the XNOR column of the table of gates, so one XNOR gate compares two bits. For this reason XNOR is often called the equality gate.

Two 2-bit numbers, A1 A0 and B1 B0, are equal when their high bits agree and their low bits also agree. One XNOR gate compares A1 with B1, a second compares A0 with B0, and an AND gate combines the two answers:

Equal = (A1 XNOR B1) AND (A0 XNOR B0)

That is 3 logic gates, drawn in Figure 4.

![A circuit diagram. The high bits A1 and B1 enter one XNOR gate, and the low bits A0 and B0 enter a second XNOR gate. Both XNOR outputs enter an AND gate whose output is labelled Equal. Red numbers show 10 against 11: the high bits are 1 and 1, so the top XNOR gives 1; the low bits are 0 and 1, so the bottom XNOR gives 0; the AND gives 0.](figures/two-bit-equality.svg)

*Figure 4. An equality test for two 2-bit numbers, shown comparing 10 with 11.*

Two traces show it working. Compare 10 with 11, which are 2 and 3. The high bits are 1 and 1, so the top XNOR gives 1. The low bits are 0 and 1, so the bottom XNOR gives 0. The AND gate sees 1 and 0 and gives 0: the numbers are not equal. Now compare 11 with 11. Both XNOR gates give 1, the AND gives 1, and the numbers are equal.

The AND gate is what makes the test strict. Two numbers are equal only if every pair of bits matches, so a single pair that differs must pull the answer to 0, and an AND gives 0 as soon as any of its inputs is 0. The design grows in an orderly way. Two 8-bit numbers need 8 XNOR gates, one for each pair of bits, and then AND gates to combine the 8 answers; with ordinary two-input AND gates that takes 7 of them, 15 gates in all.

<Quiz id="q6" />

## Propagation delay {#delay}

Logic gates are fast, but they are not instant. When an input changes, the transistors inside the gate need a moment to switch before the output shows the new answer.

> [!DEFINITION] Propagation delay
> The propagation delay of a logic gate is the time from a change at its inputs to the moment its output has settled on the correct new value. For a gate on a modern chip it is a small fraction of a nanosecond (a nanosecond is a billionth of a second).

When gates are wired in a chain, each one has to wait for the one before it, so the delays add up. A signal that passes through ten gates in a row arrives after about ten gate delays. Gates that sit side by side, on the other hand, work at the same time. So the speed of a circuit is set by its longest path from an input to the output, counted in gates. The total number of gates does not set it.

Figure 5 shows the difference. Four yes-or-no results, W, X, Y and Z, must be combined with AND gates, for example the four XNOR answers of a 4-bit equality test. In the chain at the top, each AND waits for the one before it, so the longest path passes through 3 gates. In the tree at the bottom, two ANDs work side by side and a third combines their answers, so the longest path passes through only 2 gates. Both use 3 gates.

![Two drawings. Top: four inputs W, X, Y and Z combined by three AND gates in a chain, marked delay 1, delay 2 and delay 3, so the longest path passes through 3 gates. Bottom: the same four inputs combined by two AND gates side by side, both marked delay 1, whose outputs meet in a third AND gate marked delay 2, so the longest path passes through 2 gates.](figures/chain-and-tree.svg)

*Figure 5. The same three AND gates arranged as a chain and as a tree. The tree gives its answer sooner.*

The gap grows with size. In the 8-bit equality test, the 8 XNOR gates work side by side and take one gate delay together. If the 7 AND gates then form a chain, the longest path is 8 gate delays. Arranged as a tree, with 4 ANDs, then 2, then 1, the same 7 AND gates give a longest path of 4 gate delays. The gate count is 15 either way, and the tree answers in half the time.

Delay explains why two circuits that compute the same answer can run at different speeds, which the next chapter shows with two kinds of adder. It is also one reason processors have a clock, a steady beat that gives every signal time to settle before its result is used.

<Quiz id="q7" />

## Abstraction: how designers handle billions of logic gates {#abstraction}

Apple's M1 chip, released in 2020, contains about 16 billion transistors. Nobody could design that by drawing every logic gate on one enormous sheet. Engineers manage with abstraction.

> [!DEFINITION] Abstraction
> Abstraction means hiding the inner workings of something and working only with a short account of what it does.

Driving a car is a familiar example. A driver presses the accelerator and the car speeds up. The driver does not think about the fuel injectors or the timing of the sparks in the engine, because the simple description, "press harder to go faster", is all that driving needs.

A logic gate is an abstraction of the same kind. Its symbol hides the transistors inside, and someone who uses a gate needs only its truth table. The equality circuit in this chapter already used two levels of abstraction. Its XNOR gates were treated as boxes that answer "are these two bits the same?", with no thought for how each XNOR is built from transistors. And the finished circuit can itself become a single box labelled "equal?" inside a bigger design.

Computers are built as a ladder of such layers:

1. **Transistors**, the switches that electricity turns on and off.
2. **Logic gates**, small groups of transistors that follow a truth table.
3. **Circuits**, groups of logic gates such as detectors, comparators and adders.
4. Above those, larger blocks built from circuits, which the coming chapters climb toward.

Each layer trusts the one below it to do what its description promises, so a designer working on one layer can ignore the details of every layer beneath it. Chips such as the M1 are designed in exactly this way, with each team working on one layer of the design. The same idea appears again and again in this series, all the way up to the apps on a phone.

<Quiz id="q8" />

## From decisions to calculations {#decisions}

Every circuit in this chapter answers a yes-or-no question: is the number 2, is it zero, is A greater than B, are two numbers equal. As the previous chapter showed, NAND gates alone can build every other gate, and so can NOR gates, so these parts are enough for any decision of this kind. A processor must also calculate. It has to produce new numbers, such as the sum of two numbers, and a single yes or no carries too little information for that. The next chapter shows that adding binary numbers is a job for truth tables too, and builds an adder out of the gates of this chapter.

## Exercise: a majority vote {#exercise}

Three judges, A, B and C, each press a button: 1 for yes and 0 for no. Design a circuit whose output is 1 when at least two of the three judges press yes. Use the four-step method, check every row, and count the gates if each AND and OR gate has two inputs.

> [!SOLUTION] Show solution
> 1. **The question.** Are at least two of the bits A, B and C equal to 1?
> 2. **The truth table.** Three inputs give 8 rows. The output is 1 in the rows 011, 101, 110 and 111, and 0 in the other four.
> 3. **The pattern.** Every row that gives 1 contains a pair of judges who both said yes: A and B, or A and C, or B and C. Each pair is an AND, and "any of the pairs" is an OR: Output = (A AND B) OR (A AND C) OR (B AND C).
> 4. **The gates and the check.** Three AND gates make the pairs. Two-input OR gates combine three answers in two steps, so two OR gates are needed, and the circuit has 5 gates in all. The table below checks every row.
>
> | Row | A | B | C | A AND B | A AND C | B AND C | Output |
> |---|---|---|---|---|---|---|---|
> | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
> | 2 | 0 | 0 | 1 | 0 | 0 | 0 | 0 |
> | 3 | 0 | 1 | 0 | 0 | 0 | 0 | 0 |
> | 4 | 0 | 1 | 1 | 0 | 0 | 1 | 1 |
> | 5 | 1 | 0 | 0 | 0 | 0 | 0 | 0 |
> | 6 | 1 | 0 | 1 | 0 | 1 | 0 | 1 |
> | 7 | 1 | 1 | 0 | 1 | 0 | 0 | 1 |
> | 8 | 1 | 1 | 1 | 1 | 1 | 1 | 1 |
>
> The output column matches the question in every row. Keep this truth table in mind: the next chapter meets it again, as the rule that decides when adding three bits produces a carry.

## Going further {#going-further}

The [next chapter, Circuits That Add](/adders-circuits-that-add), turns truth tables into arithmetic and builds adders from the logic gates of this chapter. De Morgan's laws reappear in programming, where conditions in code are combined with AND, OR and NOT; the C programming series covers them in [Truth, Logic, and Bits](/are-you-logical#logical-operators). For adders and the delays along their carry paths at an engineer's depth, see [Computer Arithmetic I](/computer-arithmetic-from-fast-adders-to-floating-point) in the computer organisation series.
