---
title: "Multiplexers, Decoders and Circuits That Remember"
slug: "multiplexers-decoders-and-latches"
date: "2026-12-24"
updated: "2026-12-24"
description: "How logic gates choose one signal out of several, turn a binary number into a single active wire, and finally hold on to a bit after its inputs are gone, from the multiplexer and the decoder to the SR latch, the D flip-flop and the register."
tags: [how-computers-work, multiplexer, decoder, sr-latch, d-flip-flop, register, beginners]
series: "how-computers-work"
series_order: 9
teaches: [hcw-multiplexer, hcw-decoder, hcw-combinational-vs-sequential, hcw-feedback-memory, hcw-sr-latch, hcw-d-flip-flop, hcw-edge-vs-level-triggered, hcw-register-from-flip-flops]
mentions: [nor-gate, and-gate, or-gate, not-gate, clock-signal, master-slave-flip-flop, metastability, alu, memory-addressing]
prerequisites: [adders-circuits-that-add]
merged_from: []
---

On a phone calculator, type 6, press the plus key, then type 7. While your finger is typing the 7, the 6 has to wait somewhere, and when you press the equals key the phone must pick the adder's result out of everything its circuits are producing at that moment and send it to the screen. The adders of [the previous chapter](/adders-circuits-that-add) compute, but on their own they cannot do either of these things. A computer also needs circuits that choose one signal out of several, circuits that pick out one place among many, and circuits that keep a bit after its inputs have gone away.

This chapter builds all three from the same logic gates as before. The multiplexer chooses, the decoder picks one wire out of many, and the latch and the flip-flop remember.

## Choosing one signal: the multiplexer {#multiplexer}

Suppose a processor has an adding circuit and a subtracting circuit side by side. Both receive the same two numbers, both work all the time, and both produce an answer. Only one of the two answers is wanted at any moment, and the processor needs a circuit that passes that one along and ignores the other.

> [!DEFINITION] Multiplexer
> A **multiplexer**, or **MUX** for short, is a circuit with several data inputs, one output and one or more **select** inputs. The select inputs decide which data input is copied to the output. The other data inputs have no effect on the output.

A car stereo with a source button works the same way. The radio, the phone and the USB stick can all be sending music into the stereo at once, and the button decides which of them reaches the speakers. Pressing it changes nothing about the other sources; they are simply not listened to.

The smallest multiplexer is the **2-to-1 multiplexer**. Two data wires, $D_0$ and $D_1$, come into it, along with a select wire $S$, and a single wire $Y$ comes out. Its rule fits in one line: when $S = 0$ the output copies $D_0$, and when $S = 1$ the output copies $D_1$. The full truth table has three inputs, so it has $2^3 = 8$ rows.

| $S$ | $D_0$ | $D_1$ | $Y$ |
|---|---|---|---|
| $0$ | $0$ | $0$ | $0$ |
| $0$ | $0$ | $1$ | $0$ |
| $0$ | $1$ | $0$ | $1$ |
| $0$ | $1$ | $1$ | $1$ |
| $1$ | $0$ | $0$ | $0$ |
| $1$ | $0$ | $1$ | $1$ |
| $1$ | $1$ | $0$ | $0$ |
| $1$ | $1$ | $1$ | $1$ |

In the top four rows $S$ is 0, and the $Y$ column is an exact copy of the $D_0$ column. In the bottom four rows $S$ is 1, and $Y$ copies $D_1$ instead. Within each half, the column of the input that is not selected changes freely while $Y$ follows the other one.

### Inside a 2-to-1 multiplexer {#mux-gates}

The rule "if $S$ is 0 pass $D_0$, otherwise pass $D_1$" can be written as a Boolean formula, using the notation of the chapter on [truth tables and Boolean algebra](/truth-tables-and-boolean-algebra): a bar over a letter means NOT, a dot means AND and a plus sign means OR.

$$Y = (\overline{S} \cdot D_0) + (S \cdot D_1)$$

Read aloud, it says: $Y$ is 1 when $S$ is 0 and $D_0$ is 1, or when $S$ is 1 and $D_1$ is 1. Each part of the formula is one logic gate, so the circuit needs one NOT gate, two AND gates and one OR gate, which makes 4 logic gates in all.

![A 2-to-1 multiplexer. The select input S splits at a dot: one copy goes straight into the lower AND gate, the other passes through a NOT gate into the upper AND gate. D0 enters the upper AND gate and D1 the lower one. Both AND outputs go into an OR gate, whose output is Y.](figures/mux-2to1.svg)
*Figure 1. A 2-to-1 multiplexer built from logic gates. The NOT gate makes sure that exactly one of the two AND gates can let its data input through.*

Think of each AND gate in Figure 1 as a door. The upper AND gate receives NOT $S$ and $D_0$, so it can pass $D_0$ along only when $S$ is 0. The lower AND gate receives $S$ itself and $D_1$, so it can pass $D_1$ only when $S$ is 1. Because $S$ and NOT $S$ are always opposite, one door is open and the other is shut at every moment. A shut door outputs 0 whatever its data input is, and an OR gate with one input fixed at 0 simply repeats its other input. So the OR gate's output is the data input behind the open door.

Two traces make this concrete. In both, $D_0 = 1$ and $D_1 = 0$.

With $S = 0$:

1. The NOT gate turns $S = 0$ into 1.
2. The upper AND gate sees 1 and $D_0 = 1$, so it outputs 1.
3. The lower AND gate sees $S = 0$ and $D_1 = 0$, so it outputs 0.
4. The OR gate sees 1 and 0 and outputs 1. So $Y = 1$, which is the value of $D_0$.

With $S = 1$:

1. The NOT gate turns $S = 1$ into 0.
2. The upper AND gate sees 0 and $D_0 = 1$, so it outputs 0.
3. The lower AND gate sees $S = 1$ and $D_1 = 0$, so it outputs 0.
4. The OR gate sees 0 and 0 and outputs 0. So $Y = 0$, which is the value of $D_1$.

> [!WARNING]
> A data input that is not selected is not switched off. In the second trace $D_0$ still carries a 1 the whole time, yet the output is 0. The multiplexer ignores the unselected input; it does not change it, and that input is still there for any other circuit wired to it.

<Quiz id="q1" />

### Bigger multiplexers {#bigger-mux}

A **4-to-1 multiplexer** chooses among four data inputs, $D_0$ to $D_3$. One select wire can only say "this one or that one", so it needs two select wires, $S_1$ and $S_0$. Read together as a 2-bit binary number, they name the input to copy:

| $S_1 S_0$ | Select value | Output $Y$ copies |
|---|---|---|
| 00 | 0 | $D_0$ |
| 01 | 1 | $D_1$ |
| 10 | 2 | $D_2$ |
| 11 | 3 | $D_3$ |

Take $D_0 = 1$, $D_1 = 1$, $D_2 = 0$ and $D_3 = 1$. With $S_1 S_0 = 10$, which is two in binary, the output copies $D_2$, so $Y = 0$. Three of the four data inputs carry a 1 and the output is still 0, because the input that was asked for carries a 0. Change the select to 11, which is three, and the output becomes $D_3 = 1$.

![A 4-to-1 multiplexer drawn as a box that narrows towards its output. Inputs D0 = 1, D1 = 1, D2 = 0 and D3 = 1 enter on the left; select lines S1 = 1 and S0 = 0 enter from below; the path from D2 to the output Y is highlighted and Y is 0.](figures/mux-4to1.svg)
*Figure 2. A 4-to-1 multiplexer with the select set to 10, which is two. Only the highlighted path from $D_2$ reaches the output.*

Inside, a 4-to-1 multiplexer works like the 2-to-1 one with more doors. There is one AND gate per data input. Each AND gate also receives the two select wires, each one either straight or through a NOT gate, arranged so that the gate opens only for the select value that names its input. A final OR gate collects the four AND outputs. For any select value, exactly one door is open.

Each extra select wire doubles the number of inputs that can be named. One select wire chooses between 2 inputs, two choose among 4, three among 8 and four among 16. In general, a multiplexer with $n$ select wires can choose among $2^n$ inputs.

> [!DEEPER] Going deeper
> A 4-to-1 multiplexer can also be built from three 2-to-1 multiplexers arranged like a knockout tournament. In the first round, two multiplexers controlled by $S_0$ pick one input from the pair $D_0, D_1$ and one from the pair $D_2, D_3$. In the final, a third multiplexer controlled by $S_1$ picks between the two winners. With $S_1 S_0 = 10$, the first round picks $D_0$ and $D_2$ (because $S_0 = 0$), and the final picks the second of these (because $S_1 = 1$), which is $D_2$, the same answer as before. Larger multiplexers can be built the same way, round after round.

Multiplexers appear all over a processor wherever a choice is made.

- **Choosing a result.** The part of the processor that does arithmetic computes several results at once, such as a sum and a difference, and a multiplexer passes on the one the current instruction asked for. The [next chapter](/the-clock-and-the-alu) builds this part.
- **Routing data.** A storage place may receive a new value from memory or keep a value computed inside the processor. A multiplexer in front of it decides which one arrives.
- **Making decisions in hardware.** "If $S$ then $D_1$, otherwise $D_0$" is a multiplexer, so every if-then-else that a circuit needs can be made from one.

Without multiplexers, a computer could still calculate, but it would have no way to decide which of its calculations to use.

<Quiz id="q2" />

## Naming one wire: the decoder {#decoder}

A computer's memory holds billions of storage cells, each with its own number, called its address. When the processor asks for the cell at a certain address, exactly that one cell must respond, and every other cell must stay quiet. Something has to turn the address, a binary number on a few wires, into a signal on the one wire that leads to the right cell.

> [!DEFINITION] Decoder
> A **decoder** has $n$ input wires that carry a binary number and $2^n$ output wires, numbered from 0. For each input number, the output with that number is 1 and every other output is 0.

An intercom at the door of a block of flats behaves like a decoder. A visitor types a flat number on the keypad, and the bell rings in that one flat and in no other.

The **2-to-4 decoder** has two inputs, $I_1$ and $I_0$, which together form a 2-bit number, and four outputs, $Y_0$ to $Y_3$.

| $I_1 I_0$ | Output that is 1 | $Y_0 Y_1 Y_2 Y_3$ |
|---|---|---|
| 00 | $Y_0$ | $1000$ |
| 01 | $Y_1$ | $0100$ |
| 10 | $Y_2$ | $0010$ |
| 11 | $Y_3$ | $0001$ |

The last column lists all four outputs in order. Each row has a single 1, and it moves one place to the right as the input counts up from 00 to 11.

Each output is one AND gate. Output $Y_2$, for example, must be 1 only when $I_1 = 1$ and $I_0 = 0$, so its AND gate receives $I_1$ and NOT $I_0$:

$$
\begin{aligned}
Y_0 &= \overline{I_1} \cdot \overline{I_0}, & Y_1 &= \overline{I_1} \cdot I_0, \\
Y_2 &= I_1 \cdot \overline{I_0}, & Y_3 &= I_1 \cdot I_0.
\end{aligned}
$$

Two NOT gates provide the opposites of the inputs, and four AND gates make the outputs.

![A 2-to-4 decoder. Inputs I1 and I0 run as vertical wires, each with a NOT gate giving its opposite on a second vertical wire. Four AND gates on the right each take two of these wires and drive the outputs Y0 to Y3, labelled with the input values 00, 01, 10 and 11 that make them 1.](figures/decoder-2to4.svg)
*Figure 3. A 2-to-4 decoder. Each AND gate takes one wire from the $I_1$ pair and one from the $I_0$ pair, and the label beside each output is the one input value that makes it 1.*

With the input 10, the four AND gates of Figure 3 see the following:

- $Y_0$ receives NOT $I_1$, which is 0, so it outputs 0.
- $Y_1$ also receives NOT $I_1 = 0$, so it outputs 0.
- $Y_2$ receives $I_1 = 1$ and NOT $I_0 = 1$, so it outputs 1.
- $Y_3$ receives $I_0 = 0$, so it outputs 0.

Each of the three wrong outputs sees at least one 0, and the right one sees two 1s.

Bigger decoders follow the same plan. A 3-to-8 decoder has $2^3 = 8$ outputs, each an AND gate with three inputs, and a 4-to-16 decoder has 16. With three address wires carrying 101, which is five, output $Y_5$ is 1 and the other seven outputs are 0, so memory cell 5 is chosen and no other. Ten address wires are enough to pick one cell out of 1024. Real memory chips, with far more cells, split the job between several decoders, and a later chapter of this series shows how.

> [!IMPORTANT]
> A decoder never has two outputs at 1 at the same time. If two memory cells were chosen together, both would try to answer at once and their data would collide on the shared wires.

A decoder and a multiplexer are easy to mix up, because both are steered by a binary number. A multiplexer has data inputs and passes one of them through to its single output. A decoder has no data inputs at all; it turns a number into one active wire among many. The two are closely related: the AND gates inside a 4-to-1 multiplexer that check the select value are a 2-to-4 decoder, with one data input added to each gate.

Decoders choose memory cells, choose which storage place inside the processor receives a result, and turn the bits of an instruction into the one control wire that starts the right action.

<Quiz id="q3" />

<Quiz id="q4" />

## Circuits that remember {#remember}

Every circuit so far, the adders, the multiplexer and the decoder, has the same limitation. Its output depends only on the inputs at this moment. Change the inputs, and the old output is gone without a trace. The calculator from the start of the chapter cannot work like that, because the 6 has to stay put while the inputs move on to the 7.

> [!DEFINITION] Combinational and sequential circuits
> In a **combinational** circuit the output depends only on the current inputs. In a **sequential** circuit the output depends on the current inputs and also on what happened earlier, which the circuit keeps as its **state**.

Adders, multiplexers and decoders are combinational. The latches and flip-flops in the rest of this chapter are sequential.

The trick that turns logic gates into memory is **feedback**: a wire that carries a logic gate's output back round to the input side of the circuit. In every circuit up to now, signals flowed in one direction, from the inputs on the left to the outputs on the right. A circuit with feedback has a loop, and the loop can keep a value alive after the input that caused it has gone. No special memory part is needed; two ordinary logic gates wired into a loop are enough.

<Quiz id="q5" />

## The SR latch {#sr-latch}

The simplest memory circuit uses two NOR gates. A NOR gate, from the chapter on [logic gates](/logic-gates-and-boolean-logic), gives the opposite of what an OR gate would give: it outputs 1 only when both of its inputs are 0, and 0 as soon as either input is 1.

> [!DEFINITION] SR latch
> An **SR latch** has two inputs, **S** (set) and **R** (reset), and two outputs, $Q$ and $\overline{Q}$ (said "Q bar"). It is made of two NOR gates. The top NOR gate receives $R$ and the output $\overline{Q}$ and produces $Q$; the bottom NOR gate receives $S$ and the output $Q$ and produces $\overline{Q}$. Each gate's output feeds the other gate's input.

![An SR latch made of two NOR gates. R enters the top NOR gate and S the bottom one. The top gate's output is Q, the bottom gate's output is Q-bar. A wire from Q runs down and back into the bottom gate, and a wire from Q-bar runs up and back into the top gate, the two wires crossing in the middle. Values for the set step are written on the wires: S = 1, R = 0, Q = 1, Q-bar = 0.](figures/sr-latch.svg)
*Figure 4. An SR latch, with the values it settles to while $S = 1$ and $R = 0$. The two crossing feedback wires are what let it remember.*

In normal use, $Q$ and $\overline{Q}$ are opposites, and $Q$ is the bit the latch stores. A latch with $Q = 1$ is said to be set, and one with $Q = 0$ is reset.

### Set, hold and reset {#set-hold-reset}

The best way to see the latch remember is to follow it through three steps. It starts reset, with $Q = 0$ and $\overline{Q} = 1$.

**Set.** Make $S = 1$, keeping $R = 0$.

1. The bottom NOR gate has $S = 1$ on one input, so it outputs 0 whatever its other input is. Now $\overline{Q} = 0$.
2. The top NOR gate now sees $R = 0$ and $\overline{Q} = 0$. Both of its inputs are 0, so it outputs 1. Now $Q = 1$.
3. The new $Q = 1$ travels back to the bottom NOR gate. That NOR gate now has two reasons to output 0, so $\overline{Q}$ stays 0 and the circuit is settled. These are the values in Figure 4.

**Hold.** Now return $S$ to 0, so both inputs are 0.

1. The bottom NOR gate sees $S = 0$ and $Q = 1$. One input is still 1, so it keeps outputting 0.
2. The top NOR gate sees $R = 0$ and $\overline{Q} = 0$, so it keeps outputting 1.

Nothing changes. The input that set the latch has gone, and $Q$ is still 1. Each NOR gate's output is what keeps the other NOR gate in place, like two playing cards leaning against each other, each held up by the other.

**Reset.** Make $R = 1$, keeping $S = 0$.

1. The top NOR gate has $R = 1$, so it outputs 0. Now $Q = 0$.
2. The bottom NOR gate sees $S = 0$ and $Q = 0$, so it outputs 1. Now $\overline{Q} = 1$.
3. $\overline{Q} = 1$ travels back to the top NOR gate and keeps $Q$ at 0, even after $R$ returns to 0.

When both inputs are 0 again, the latch holds $Q = 0$ in the same way as it held 1. All four input combinations fit in one table:

| $S$ | $R$ | $Q$ after | Action |
|---|---|---|---|
| 0 | 0 | kept | hold |
| 1 | 0 | 1 | set |
| 0 | 1 | 0 | reset |
| 1 | 1 | avoid | forbidden |

The latch reacts at whatever moment an input becomes 1, and keeps reacting for as long as that input stays at 1. While $S$ is 1, $Q$ is held at 1, and the instant $R$ becomes 1, $Q$ drops to 0. A circuit that responds whenever an input sits at a level like this is called **level-triggered**.

<Quiz id="q6" />

### The forbidden input {#forbidden}

The last row of the table needs a closer look. With $S = 1$ and $R = 1$, each NOR gate has a 1 on one input, so both output 0. Now $Q = 0$ and $\overline{Q} = 0$, and the rule that the two outputs are opposites is broken. The latch is storing nothing sensible.

The real trouble comes when both inputs drop back to 0 at the same moment. Each NOR gate then sees two 0s and starts to output 1. If the two gates were perfectly equal, both outputs would become 1, each gate would then see a 1 and fall back to 0, and the pair would flip together for as long as you watched. Real gates are never perfectly equal. Whichever gate reacts a little faster wins: if the top gate wins, the latch ends with $Q = 1$, and if the bottom gate wins, it ends with $Q = 0$. Nobody can tell in advance which will happen, so designs make sure that $S$ and $R$ are never 1 together.

> [!DEEPER] Going deeper
> A real latch released from $S = R = 1$ can also hover for a short while at a voltage that is neither a clean 0 nor a clean 1 before it falls to one side. Engineers call this **metastability**. The same thing can happen to any storage circuit whose input changes at the very instant it stores, and the time it lasts cannot be bounded in advance. Circuits that take signals from the outside world, such as a key press, pass them through extra storage stages to give any metastability time to die out.

The latch is the first circuit in this series whose output loops back to its inputs, and this feedback is what allows it to store a bit. The fast memory inside a processor, from its registers to its caches, stores bits with some form of feedback.

<Quiz id="q7" />

## The D flip-flop {#d-flip-flop}

The SR latch remembers, but it has two drawbacks. It needs two inputs and has a combination that must never be used. And it responds at any moment, whenever an input changes. In a large circuit that is a problem: the [ripple-carry adder](/adders-circuits-that-add#ripple-delay) takes a little while for its carries to settle, and a storage circuit that grabbed the sum too early would store a half-finished answer. A computer needs storage that takes in a new value only at a moment it chooses.

That moment comes from the **clock**, a signal that switches from 0 to 1 and back again at a steady pace, millions or billions of times a second. The [next chapter](/the-clock-and-the-alu) is about the clock itself. For now, one moment in each clock cycle matters.

> [!DEFINITION] Rising edge
> A **rising edge** of a signal is the instant at which it changes from 0 to 1. A circuit that acts only at that instant is **edge-triggered**, in contrast with a level-triggered circuit, which responds for as long as its input sits at a level.

> [!DEFINITION] D flip-flop
> A **D flip-flop** has one data input $D$, a clock input and the outputs $Q$ and $\overline{Q}$. Whenever the clock rises from 0 to 1, $Q$ copies the value on $D$ at that instant. In between, $Q$ stays as it is, whatever $D$ does.

A camera gives a good picture of this. The scene in front of it may change all the time, but the photo shows only what was there at the instant of the click. Changes before the click and after it never reach the photo. The D flip-flop takes one such snapshot of $D$ at every rising edge and shows it on $Q$ until the next one.

Inside, the D flip-flop is built from latches. The single input $D$ drives both latch inputs: when $D = 1$ the latch receives $S = 1$ and $R = 0$, which sets it, and when $D = 0$ it receives $S = 0$ and $R = 1$, which resets it. A NOT gate makes $R$ the opposite of $S$, so the forbidden combination can never occur. Extra gates let these signals through only at the clock edge.

> [!DEEPER] Going deeper
> One common design is the **master-slave** flip-flop, which uses two latches in a row. Each is a gated latch: its $S$ and $R$ come from AND gates that pass $D$ and NOT $D$ only while an enable input is 1. The first latch, the master, is enabled while the clock is 0, so it follows $D$. The second, the slave, is enabled while the clock is 1, and copies the master. At the rising edge the master stops listening and the slave starts copying, so the slave's output, which is $Q$, takes the value $D$ had at the edge. While the clock is 1, $D$ can change all it likes, because the master is no longer listening. While the clock is 0, the master follows $D$, but the slave holds still. A single gated latch on its own, enabled while the clock is 1, is the level-triggered circuit drawn dashed in Figure 5.

### Following the clock edge by edge {#timing}

A **timing diagram** draws signals as lines that are high for 1 and low for 0, with time running from left to right. Figure 5 shows a clock with four rising edges, a data signal $D$, and the output $Q$ of a D flip-flop that starts at 0.

![A timing diagram with four rows: CLK, D, Q of a D flip-flop and Q of a level-triggered latch. The clock has four rising edges, numbered 1 to 4, marked by vertical dotted lines. D rises soon after edge 1, dips briefly to 0 soon after edge 3, and falls shortly before edge 4. The flip-flop's Q rises at edge 2 and falls at edge 4. The latch's Q rises soon after edge 1, copies the dip, and falls at edge 4.](figures/timing.svg)
*Figure 5. A D flip-flop changes only at rising edges. The dashed bottom row is a level-triggered latch, which follows $D$ whenever the clock is 1.*

Edge by edge, the flip-flop does the following.

| Edge | $D$ at the edge | $Q$ after the edge |
|---|---|---|
| 1 | 0 | 0 |
| 2 | 1 | 1 |
| 3 | 1 | 1 |
| 4 | 0 | 0 |

At edge 1, $D$ is 0, so $Q$ stays 0. Soon afterwards $D$ rises to 1, and $Q$ ignores it, because no edge is happening. At edge 2, $D$ is 1, so $Q$ becomes 1. Just after edge 3, $D$ dips to 0 for a moment and comes back; the dip falls between two edges, so $Q$ never sees it. Shortly before edge 4, $D$ falls to 0, and at edge 4 the flip-flop samples that 0 and $Q$ falls.

The dashed row behaves differently. The level-triggered latch copies $D$ whenever the clock is 1, so it rises soon after edge 1, a whole half-cycle before the flip-flop, and it copies the brief dip after edge 3. Any circuit reading that latch would see both changes as they happen. The flip-flop's output follows $D$ only at the clock edges, a tidied version of $D$ that runs one step behind it. That delay is one reason for the name: the D is read as "data" or as "delay".

This gives a designer two things the SR latch could not. Every flip-flop in the machine changes at the same instants, the clock edges, so timing is under control. And between edges each flip-flop's output stands still, so the circuits that read it have the whole cycle to compute their results from steady inputs.

<Quiz id="q8" />

### Eight flip-flops make a register {#register}

One flip-flop stores one bit. Place eight of them side by side, connect all their clock inputs to the same clock wire, and give each its own data wire, and the row stores eight bits, a byte. At each rising edge, all eight take in their data bits at the same instant.

> [!DEFINITION] Register
> A **register** consists of several flip-flops on one shared clock, which together hold a value of a fixed size, such as 8 bits.

To store the 13 that the calculator's adder produced, the eight data wires carry 00001101, one binary digit each, and at the next rising edge all eight flip-flops take in their bit. Because they all change at the same edge, nothing that reads the register ever sees a mixture of old and new bits.

Registers are the fastest storage in a processor, and a processor has only a few dozen of them. A real processor design, for example the open RISC-V design, has 32 registers for general use, each 32 or 64 bits wide depending on the version. D flip-flops are also the building blocks of counters and of the memories that work in step with the clock. A later chapter of this series organises registers and memory into the machine's working storage.

## Exercise: a bit that loads only when told {#exercise}

A register usually should not take in new data at every clock edge; it should keep its value until the processor tells it to load. A multiplexer in front of a D flip-flop does this. The multiplexer's select input is a wire called LOAD, its input $D_0$ is the flip-flop's own output $Q$, its input $D_1$ is a new data wire called DATA, and its output feeds the flip-flop's $D$.

The flip-flop starts with $Q = 0$. At the four rising edges, the inputs are:

| Edge | LOAD | DATA |
|---|---|---|
| 1 | 0 | 1 |
| 2 | 1 | 1 |
| 3 | 0 | 0 |
| 4 | 1 | 0 |

Find $Q$ after each edge, and say in one sentence what the circuit does when LOAD is 0.

> [!SOLUTION] Show solution
> 1. **Edge 1.** LOAD is 0, so the multiplexer passes $D_0$, which is $Q = 0$. The flip-flop stores 0 and $Q$ stays 0, even though DATA is 1.
> 2. **Edge 2.** LOAD is 1, so the multiplexer passes DATA, which is 1. The flip-flop stores it, and $Q$ becomes 1.
> 3. **Edge 3.** LOAD is 0, so the multiplexer passes $Q = 1$ back to $D$. $Q$ stays 1, and the 0 on DATA is ignored.
> 4. **Edge 4.** LOAD is 1, so the multiplexer passes DATA, which is 0, and $Q$ becomes 0.
> 5. **What LOAD = 0 does.** The flip-flop's output is fed back to its own input, so at every edge it stores the value it already has: the bit is kept until LOAD becomes 1.
>
> Eight of these, sharing one LOAD wire and one clock, make an 8-bit register that loads a byte only when told to, which is how the registers of a real processor are wired.

## Going further {#going-further}

The [next chapter](/the-clock-and-the-alu) looks at the clock that drives every flip-flop, and combines adders and multiplexers into the ALU, the part of the processor that calculates. To see multiplexers, decoders and registers at work inside a real processor design, read [Instruction Execution and the Five-Stage Datapath](/instruction-execution-and-the-datapath) in the computer organisation series.
