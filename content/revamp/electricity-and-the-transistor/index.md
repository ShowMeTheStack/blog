---
title: "Electricity, Circuits and the Transistor"
slug: "electricity-and-the-transistor"
date: "2026-12-24"
updated: "2026-12-24"
description: "What electricity is, how a simple loop of wire lights a bulb, and how the transistor, a switch flipped by electricity instead of a finger, became the part every computer is built from."
tags: [how-computers-work, electricity, circuits, transistor, history-of-computing, beginners]
series: "how-computers-work"
series_order: 1
teaches: [hcw-switch, hcw-voltage-and-current, hcw-conductors-and-insulators, hcw-circuit, hcw-transistor, hcw-vacuum-tubes-and-integrated-circuits, hcw-moores-law, hcw-chip-manufacturing]
mentions: [eniac, semiconductor, silicon, photolithography, short-circuit, clean-room, mosfet]
prerequisites: []
merged_from: []
---

Press the button on the side of a phone and the screen lights up with a photo. Under the glass, billions of tiny switches have just changed state. Each of them is either on or off, and the pattern they form together becomes the picture you see. This chapter starts from a switch you have used all your life, explains what the electricity it controls actually is, and ends with the transistor: the very small switch that computers are made of, and the story of how it shrank until it became smaller than a virus.

## The light switch on your wall {#light-switch}

You already know the central idea of this chapter. When you press the switch by the door, the ceiling light comes on. Press it again and the light goes out. The switch has one job, which is to decide whether electricity can reach the bulb.

> [!DEFINITION] Switch
> A switch is a part that either lets electricity through or stops it. It has exactly two states, called on and off.

That idea carries more weight than it seems to. Every computer and phone, and every app, video and message on them, rests on parts with two states, on and off, and on huge numbers of those parts changing state very quickly. You do not need any training in engineering to follow this series. If you can picture a light switch, you already have the idea that everything else is built on. The next question is what exactly the switch is controlling.

## What electricity is {#electricity}

Electricity is invisible, so the easiest way to think about it is through something you can see. Water in a pipe behaves in a very similar way, and the comparison carries you a long way.

### Push, flow and a tap {#water-analogy}

Picture a water tank standing on a high shelf. A pipe runs down from the tank, and partway along the pipe there is a tap. Three different things are going on. The water in the tank presses on the water in the pipe, and it presses harder when the tank stands higher or holds more water. When the tap is open, water moves along the pipe, and you could measure how much passes each second in litres per second. The tap decides whether any water moves at all. A wider pipe lets more water through for the same pressure and a narrow one lets less through.

An electric circuit has the same three roles, and each has a name of its own.

> [!DEFINITION] Voltage
> Voltage measures how hard electricity is being pushed along a wire. It plays the part of the water pressure in the tank. It is measured in volts, written V.

> [!DEFINITION] Current
> Current is the flow itself: electrons, tiny particles that are part of every atom, moving along a wire. It is measured in amperes, or amps for short, written A.

The tap corresponds to a switch, which either allows the flow or stops it. Figure 1 places the two pictures one above the other.

![Two panels. The top panel shows a water tank on a shelf with an arrow pressing down inside it, labelled pressure; a pipe leads down and across to a tap, and an arrow beside the pipe after the tap is labelled flow. The bottom panel shows a battery labelled voltage, a wire running to a switch labelled switch and on to a lit bulb, and an arrow along the wire labelled current. The labels pressure and voltage share one colour, flow and current another, and tap and switch a third.](figures/water-and-wire.svg)

*Figure 1. Water in a pipe and electricity in a wire. Pressure pushes the water as voltage pushes the electrons, the flow of water matches the current, and the tap does the job of the switch.*

| In the water picture | In a circuit | Its role |
|---|---|---|
| Pressure from the tank | Voltage | the push |
| Water moving along the pipe | Current | the flow |
| The tap | The switch | allows or stops the flow |

Some everyday voltages give a feel for the sizes involved. A phone battery pushes with about 3.7 volts. A wall socket gives about 120 volts in North America and about 230 volts in most other parts of the world, including Europe and India. That much larger push is why mains electricity can give a dangerous shock while a phone battery cannot.

You do not need to memorise any of these units. The picture is what matters. Voltage is the push, and the electrons are what actually move; a wire carries a current of electrons because a voltage pushes them along it.

<Quiz id="q1" />

### Conductors and insulators {#conductors}

Electricity moves easily through some materials and hardly at all through others. The difference comes down to how firmly each material holds on to its electrons.

> [!DEFINITION] Conductor
> A conductor is a material that lets electricity flow through it easily.

> [!DEFINITION] Insulator
> An insulator holds on to its electrons so firmly that almost no current can pass through it.

Metals are the best conductors, in particular copper, aluminium, gold and silver. In a metal, some of the electrons are only loosely attached to their atoms. When a voltage pushes, these electrons drift from one atom to the next along the wire, like marbles rolling down a smooth ramp. Rubber, plastic, glass, wood and ceramic are insulators. Their electrons are held tightly in place, like marbles stuck in thick mud, and a push barely moves them. If you prefer a river to a pipe, a conductor is an open channel and an insulator is a dam across it.

Copper is the usual metal for the wiring in a house because it conducts well and is fairly cheap. Silver conducts even better, but it costs far too much to run through every wall.

A phone charging cable shows both kinds of material working together. On the outside is a flexible plastic jacket; inside it are thin metal wires. (There is no need to cut one open to check, and you should not.) The metal carries the current, and the plastic keeps the current where it belongs. That covering protects the hand holding the cable from a shock, and it stops the wires inside from touching each other.

> [!DEFINITION] Short circuit
> A short circuit is an accidental shortcut: a path, often two bare wires touching, along which current rushes without passing through the device it was meant to power. Because almost nothing holds it back, the current can become large enough to heat the wires dangerously.

A wall plug works the same way. Its prongs are metal, so that current can pass from the socket into the plug, and its body is plastic, so that you can hold it safely while you push it in. The inside of a phone follows the same plan on a far smaller scale: its chips contain tiny copper paths separated from each other by thin insulating layers. Every circuit needs both kinds of material, one to carry the current and one to keep it in its place.

<Quiz id="q2" />

## A simple circuit {#circuit}

Four parts are enough to light a bulb: a battery, some wire, a switch and the bulb itself. Connect them in a loop, from one end of the battery through the switch and the bulb and back to the other end of the battery. In circuit drawings a battery appears as two parallel lines, a long one for its positive end, marked +, and a short one for its negative end, marked −.

> [!DEFINITION] Circuit
> A circuit is a complete loop that electricity can flow around.

Figure 2 shows the same loop twice. In the top drawing the switch is open, which leaves a gap in the loop. The battery still pushes, but the current has no complete path to follow, so none flows and the bulb stays dark. In the bottom drawing the switch is closed and the loop is complete. Current leaves the battery, passes through the switch and the bulb, and returns to the battery, and the bulb lights up. By an old convention, circuit drawings point the arrow away from the + end of the battery. The electrons themselves drift the other way, round the same loop, and this makes no difference to anything in this series.

![Two circuit drawings, one above the other. Each is a rectangular loop of wire with a battery on the bottom side, a switch on the top side and a bulb on the right side. In the top drawing the switch lever is raised, leaving a gap, the bulb is grey and the label reads switch open, no current, bulb off. In the bottom drawing the switch lever lies flat across the gap, the bulb is yellow with short rays, arrows run around the loop from the battery through the switch and the bulb and back, and the label reads switch closed, current flows, bulb on.](figures/circuit-open-closed.svg)

*Figure 2. One loop, two states of the switch. An open switch breaks the loop and nothing flows; a closed switch completes it and the bulb lights.*

The words can be confusing at first because they run the opposite way to a tap. An open tap lets water through, but an open switch stops the current. In a circuit, closed means connected, so a closed switch is on and an open switch is off.

The switch is not the only thing that can break the loop. The table shows the same loop with one part at a time going wrong.

| State of the loop | Current | Bulb |
|---|---|---|
| switch closed, every part working | yes | on |
| switch open | no | off |
| switch closed, wire cut | no | off |
| switch closed, battery dead | no | off |

A cut wire leaves a gap exactly as an open switch does, and a dead battery leaves a complete loop with nothing to push the electrons round it. Any one of these faults stops the current everywhere in the loop, because current only flows around an unbroken path. A bulb whose thin inner wire has burnt through is one more break of the same kind.

The circuit is the simplest case of a pattern that returns throughout this series. A switch decides whether something happens. It has two states, and each state leads to one outcome: with the switch open nothing happens, and with it closed the bulb lights.

<Quiz id="q3" />

## The transistor: a switch without fingers {#transistor}

A wall switch needs a person to press it. A computer needs millions of switches changing state millions of times every second, and no person could keep up with that. What it needs is a switch that electricity itself can flip.

> [!DEFINITION] Transistor
> A transistor is a very small switch that electricity flips. It has three connections, called terminals. A voltage on one terminal, the control, decides whether current can pass between the other two, which this series calls in and out.

Figure 3 draws a transistor as a box with its three terminals. When the control is on, meaning that a voltage is applied to it, current flows from in to out, just as it flows through a closed wall switch. When the control is off, the path between in and out is blocked. The control plays the part of your finger, and in and out are the two ends of the path being switched.

![Two drawings. At the top, a box labelled transistor has a terminal on top labelled control, a terminal on the left labelled in and a terminal on the right labelled out, with an arrow from in to out. Below it, a row of three transistor boxes labelled first, second and third. A wire runs from the out terminal of the first box up to the control terminal of the second, and another from the out terminal of the second to the control of the third.](figures/transistor-chain.svg)

*Figure 3. A transistor and a chain of three. The control decides whether current passes from in to out, and the out of one transistor can drive the control of the next.*

Set side by side, a wall switch and a transistor do the same job in very different ways.

| | Wall switch | Transistor |
|---|---|---|
| Flipped by | a finger | a voltage on the control |
| Changes of state per second | about 1 | billions |
| Size | a few centimetres | smaller than a virus |

The most important difference does not appear in the table. The output of one transistor can serve as the control of another. Current leaving the first transistor can switch on the second, which can switch on a third, and so on down the chain in Figure 3. Networks of transistors connected like this run by themselves, with no person anywhere in the loop, and they change state billions of times per second. A computer is built from such networks. It contains nothing more mysterious than a very large number of switches, most of them controlled by other switches.

The same picture explains why heavy use drains a phone's battery faster. Each time a transistor changes state it uses a tiny amount of energy. A game or a video call keeps far more transistors switching than a phone lying idle on a table, and all those tiny amounts add up.

<Quiz id="q4" />

## A short history of the switch {#history}

An ordinary phone calculates far faster than the room-sized machines built at the end of the Second World War. The idea behind both is the same, a switch that electricity can flip. What changed over the decades was the switch itself.

### Vacuum tubes and ENIAC {#vacuum-tubes}

The first switch that electricity could flip was the vacuum tube, which arrived in 1906.

> [!DEFINITION] Vacuum tube
> A vacuum tube is a glass bulb that has been emptied of air and sealed. Inside it, a small voltage on one terminal controls a current that flows across the empty space between two others.

Tubes worked, but they were big, hot, fragile and hungry for power, rather like old-fashioned light bulbs. The first real electronic computers were built from them all the same. The best known is ENIAC, which engineers at the University of Pennsylvania finished in 1945. It used about 18,000 tubes and filled a room about 50 feet by 30 feet, which is about 15 m by 9 m. It weighed about 30 tons (about 27 metric tonnes), and it drew 150 kilowatts of power, as much as 1,500 old-style light bulbs of 100 watts each. In return it could carry out about 5,000 additions per second.

Keeping ENIAC running took constant work. Several tubes failed every day, and technicians had to find the dead one among thousands, much as you might search a string of holiday lights for the one bulb that has gone out. Tubes have not vanished completely: many guitar amplifiers still use them, because musicians like the warm-sounding distortion that tubes give when they are driven hard.

### The transistor and the chip {#transistor-and-chip}

In 1947 John Bardeen and Walter Brattain, working in a group led by William Shockley at Bell Labs in the United States, built the first transistor. Like a tube, it let a small voltage switch a current, but it was smaller, ran cooler, failed far less often and used much less power. The first one was about the size of a pencil eraser. The three shared the Nobel Prize in Physics for the work in 1956.

At first every transistor was a separate part, connected to its neighbours by wires soldered by hand. The next step was to make many transistors, and the wires between them, together in one piece of material. Jack Kilby of Texas Instruments built the first such integrated circuit in 1958. A year later, in 1959, Robert Noyce of Fairchild Semiconductor independently made a practical version in silicon, which is the form chips still take.

> [!DEFINITION] Integrated circuit (chip)
> An integrated circuit, or chip, is a single small piece of semiconductor (a material such as silicon, described below) in which many transistors and the wires connecting them are made together.

Every processor (the chip that carries out a computer's instructions) and every memory chip (a chip that holds data) in use today is an integrated circuit, and the word chip in this series always means one. The table lists the main steps.

| Year | Milestone | Switches |
|---|---|---|
| 1906 | the vacuum tube | one per tube |
| 1945 | ENIAC | about 18,000 tubes |
| 1947 | the first transistor, as big as a pencil eraser | one transistor |
| 1958 | the first integrated circuit (Kilby) | a few parts on one piece |
| 1959 | the practical silicon chip (Noyce) | a few parts on one piece |
| 1971 | the Intel 4004, a whole processor on one chip | 2,300 transistors |
| 2024 | the chip inside a phone | about 16 billion transistors |

A phone chip therefore holds about twice as many transistors as there are people on Earth, who number about 8 billion. Each one of them still does exactly what the 1947 transistor did: it is either on or off.

<Quiz id="q5" />

### Moore's law {#moores-law}

In 1965 Gordon Moore, who later co-founded Intel, noticed that the number of transistors that could be placed on one chip had been doubling every year. In 1975 he revised his estimate to a doubling about every two years. That pattern held for more than fifty years and became known as Moore's law.

> [!DEFINITION] Moore's law
> Moore's law is the observation that chips double their transistor count roughly every two years.

Despite its name, Moore's law is not a law of nature in the way gravity is. It describes what engineers and factories managed to achieve, year after year, and nothing in physics guarantees that it will continue.

Doubling grows surprisingly fast. Start from the 2,300 transistors of the Intel 4004. One doubling gives 4,600, a second gives 9,200, and a third gives 18,400, already more than ENIAC had tubes. To see how many doublings separate the 4004 from a phone chip, divide:

$$\frac{16{,}000{,}000{,}000}{2{,}300} \approx 7{,}000{,}000.$$

Doubling 23 times multiplies by $2^{23} = 8{,}388{,}608$, about 8 million, so the jump from 1971 to 2024 is about 23 doublings. Those 23 doublings took 53 years, one every $53 \div 23 \approx 2.3$ years, which is close to the two years of Moore's revised estimate.

<Quiz id="q6" />

### How small is a transistor? {#how-small}

Transistors are measured in nanometres. A nanometre is one billionth of a metre:

$$1 \text{ nm} = \frac{1}{1{,}000{,}000{,}000} \text{ m}.$$

A human hair is about 70,000 nanometres wide, a red blood cell about 7,000, and a virus about 100. Chip makers name their newest manufacturing processes with labels such as "3 nanometre". That label names a generation of factory technology rather than a measurement. The smallest real parts of today's transistors are a few tens of nanometres across. If the label were a true width, a hair would be more than 20,000 transistors wide. Taking 40 nanometres as a round figure for the real parts, a hair is still $70{,}000 \div 40 = 1{,}750$ transistors wide. Figure 4 compares the sizes.

![Four horizontal bars, longest at the top: human hair, about 70,000 nm; red blood cell, about 7,000 nm; virus, about 100 nm; smallest transistor parts, about 40 nm. A note under the bars says that the scale is squeezed, so that each equal step to the right is ten times larger.](figures/size-ladder.svg)

*Figure 4. From a hair to a transistor. The bars use a squeezed scale in which each equal step is ten times larger; drawn to true scale, the transistor bar would be far too short to see.*

Numbers this small are hard to imagine, so enlarge everything. Suppose a 40-nanometre transistor part were blown up to the size of an ant, about 2 millimetres long. That is a magnification of 50,000 times. At the same magnification a human hair would be 3.5 metres wide, wider than most rooms, and a chip the size of a fingernail, about 1 centimetre across, would stretch 500 metres, half a kilometre.

<Quiz id="q7" />

### Silicon and the switch inside {#silicon}

Most chips are made of silicon, an element that is very common in ordinary sand, where it is joined with oxygen as silicon dioxide. Silicon is a semiconductor.

> [!DEFINITION] Semiconductor
> A semiconductor can either conduct electricity or act as an insulator, depending on the conditions it is in, and those conditions can be controlled.

That in-between behaviour is what makes a transistor work. Between its in and out terminals lies a thin strip of semiconductor called the channel. With no voltage on the control, the channel behaves like an insulator, and the transistor is off. Put a small voltage on the control, and the electric field it creates, an invisible push that reaches through a thin layer of insulation, pulls electric charge into the channel. The channel now conducts, and the transistor is on. Nothing moves except electrons, so a transistor has no moving parts to wear out, and it can change state billions of times per second.

> [!DEFINITION] Electric field
> An electric field is the push that a voltage exerts on charged particles around it, even across a gap or through an insulator, without touching them.

> [!DEEPER] Going deeper
> The kind of transistor in almost every chip today is called a MOSFET, short for metal-oxide-semiconductor field-effect transistor. The name lists its layers: a conducting control terminal, a very thin film of insulating silicon dioxide under it, and the semiconductor channel beneath. Because the control is insulated from the channel, almost no current flows into it, so one transistor's output can drive the controls of several others. Chips pair two kinds of MOSFET, one that turns on when its control voltage is high and one that turns on when it is low, so that in either steady state one of each pair is off and almost no current flows. That pairing, called CMOS, is why a chip spends most of its energy at the moments its transistors switch.

<Quiz id="q8" />

### Printing chips with light {#making-chips}

Billions of transistors cannot be built one at a time. They are printed, all at once, on slices of silicon. The silicon starts as sand. It is purified, melted and grown into a large single crystal, which is then sliced very thin.

> [!DEFINITION] Wafer
> A wafer is a thin, mirror-flat disc of very pure crystalline silicon. Thousands of chips are made on one wafer at the same time.

> [!DEFINITION] Photolithography
> Photolithography, which means printing with light, is the method that draws a chip's patterns: ultraviolet light shines through a patterned mask onto a light-sensitive coating on the wafer.

The process is a little like spray-painting through stencils, one stencil after another, with ultraviolet light in place of paint. Figure 5 shows the steps for one layer.

![Three panels, one above the other. In the first, arrows of ultraviolet light come down onto a dark mask with three openings; below the openings the light reaches a thin coating on top of a grey wafer, and the coating is lighter in those three spots. In the second, the coating has been washed away in the three spots and shallow trenches have been cut into the wafer there. In the third, several coloured layers lie stacked on the wafer, each with its own pattern, and thin metal lines run across the top.](figures/lithography.svg)

*Figure 5. Printing one layer with light. The mask lets ultraviolet light reach only some spots of the coating, those spots are washed away and the wafer beneath is etched, and the whole cycle repeats for each new layer.*

1. **Coat and expose.** The wafer is covered with a light-sensitive coating, and ultraviolet light shines through a mask. Where the light falls, the coating changes.
2. **Wash and etch.** The changed coating is washed away, which uncovers the wafer in exactly the pattern of the mask. Material is then cut away (etched) or added in those uncovered places, and the rest of the coating is removed.
3. **Repeat.** A new coating goes on and the next mask is used, lined up with the earlier layers to within a few nanometres. A chip needs dozens of these cycles, and every cycle works on billions of transistors at the same moment.

The last layers are tiny metal wires that connect the transistors to each other. All of this happens in clean rooms, where the air is filtered so heavily that it is thousands of times cleaner than the air in a hospital operating theatre. A single speck of dust is far larger than a transistor and can ruin a chip, so the people who work there wear full-body suits that cover everything except their eyes. The result, a chip the size of a fingernail holding billions of transistors joined by metal wires, is among the most complex objects people manufacture.

## Exercise: doubling from the first processor chip {#exercise}

The Intel 4004 of 1971 had 2,300 transistors. Suppose the count on the best chips had doubled exactly every two years from then on. How many transistors would a chip of 1991 have had, and in which year would the count first have passed one million?

> [!SOLUTION] Show solution
> 1. **Count the doublings.** From 1971 to 1991 is 20 years. At one doubling every two years, that is $20 \div 2 = 10$ doublings.
> 2. **Multiply.** Ten doublings multiply by $2^{10} = 1{,}024$, so the chip would have $2{,}300 \times 1{,}024 = 2{,}355{,}200$ transistors, about 2.4 million.
> 3. **Find the million.** After 8 doublings the count is $2{,}300 \times 256 = 588{,}800$, still short of a million. After 9 doublings it is $2{,}300 \times 512 = 1{,}177{,}600$, which passes it.
> 4. **Turn doublings into a year.** Nine doublings take $9 \times 2 = 18$ years, so the count would first pass one million in $1971 + 18 = 1989$.

## Going further {#going-further}

The next chapter, [Analog, Digital and the Power of Switches](/analog-digital-and-switches), asks why computers use switches with only two states when the world around them changes smoothly, and how a row of switches can stand for a number or an order at a pizzeria. For the same ground at greater depth, the quantum computing series begins with [Information Is Physical](/information-is-physical), which follows bits from switches to logic gates and circuits, and the hardware security series explains in [Why Power Consumption Reveals Data](/why-power-leaks) how the energy used by switching transistors can be measured from outside a chip.
