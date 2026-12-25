---
title: "Analog, Digital and the Power of Switches"
slug: "analog-digital-and-switches"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why computers read every signal as one of two values even though the world is smooth, how a row of on-off switches comes to stand for an idea, and why each extra switch doubles what a row can say."
tags: [how-computers-work, analog, digital, noise, bits, bytes, beginners]
series: "how-computers-work"
series_order: 2
teaches: [hcw-analog-signals, hcw-digital-signals, hcw-noise-and-thresholds, hcw-bit, hcw-bit-conventions, hcw-combinations-of-bits, hcw-byte]
mentions: [transistor, noise-margin, error-correcting-code, megabyte, binary-counting]
prerequisites: [electricity-and-the-transistor]
merged_from: []
---

A transistor, as the [previous chapter](/electricity-and-the-transistor) showed, is a switch that electricity can flip. It lets current through or it blocks it, and a modern phone holds billions of them. That leaves two puzzles. The world outside the phone is full of things that change smoothly: the warmth of the air, the brightness of the sky, the rise and fall of a voice. Why would a machine that deals with all of that be built from parts that know only two states? And how can on and off stand for a photo, a word or a song?

This chapter answers both questions. The first half explains the difference between analog and digital signals, and why two states turn out to be a strength. The second half shows how a row of switches carries meaning, and how fast the number of things a row can say grows as switches are added.

## The smooth world: analog {#analog}

Think about the temperature in a room on a spring morning. At seven o'clock it might be 18 degrees, and by noon 24 degrees. On the way from one to the other it passed through every temperature in between: 18.5 degrees, 21.37 degrees and every value you could name with as many decimal places as you like. At no moment did it jump from one value to another without passing through the values in between.

Most of what we sense works the same way. The loudness of a sound is a pressure in the air that rises and falls smoothly. The brightness of sunlight climbs through the morning and fades through the evening without steps. A car's speed goes from 0 to 50 kilometres an hour by passing through every speed on the way.

> [!DEFINITION] Analog
> A quantity is analog when it can vary continuously, taking any value within its range. Between any two values it can take, there are always more values in between.

The word comes from "analogous". An old mercury thermometer is an analog device: the height of the silver column is analogous to the temperature, rising and falling smoothly with it. A dimmer knob on a lamp is analog too. Turn it a little and the lamp gets a little brighter, by as small an amount as your fingers can manage.

Electrical signals can be analog. A microphone turns the pressure of your voice into a voltage on a wire that rises and falls in the same shape as the sound. The voltage itself carries the information: a louder sound gives a higher voltage. If the microphone puts out 3.72 volts at some moment, the exact value 3.72 is the message, and 3.71 would be a slightly different message.

## Separate steps: digital {#digital}

A computer works differently. Inside it, a signal is allowed to mean only one of a few separate values, and in almost every computer there are exactly two. A wire is either "high", meaning its voltage is near the top of its range, or "low", meaning its voltage is near zero. Nothing in between counts as a value of its own.

> [!DEFINITION] Digital
> A quantity is digital when it takes only distinct, separate values with nothing allowed in between. In computers there are usually two values, written 0 and 1.

Each such 0-or-1 value is called a bit, short for binary digit; the second half of the chapter looks at bits in detail.

The wall switch from the previous chapter is the everyday digital device. It is up or down, and the light is on or off. A dimmer is a ramp and a wall switch is a staircase with only two steps: you can stand on the bottom step or on the top step, and there is nothing in between to stand on.

It may seem strange to throw away all the in-between values. The real world is analog, and a digital system can only approximate it, by measuring a smooth quantity often and recording each measurement as a number. A later chapter shows how a song is captured that way. The reason computers accept this approximation has to do with something every real wire suffers from: noise.

<Quiz id="q1" />

## Noise, and why computers choose digital {#noise}

No wire carries a signal perfectly. Nearby wires induce small stray voltages, heat makes the electrons in a conductor jiggle at random, and a long cable slowly weakens whatever passes through it. Engineers have one word for all of these disturbances.

> [!DEFINITION] Noise
> Noise is any unwanted change added to a signal on its way from sender to receiver: interference from other circuits, random effects of heat, and the gradual weakening of a signal along a wire.

Noise is usually small, but it never goes away. The question is what it does to the message, and the answer is very different for analog and digital signals.

Send the analog value 3.72 volts down a wire. Noise nudges it a little, so it might arrive as 3.68 volts, or on another day as 3.81 volts. The receiver has no way to know that anything went wrong. It was told to expect a voltage, and 3.68 is a perfectly good voltage. The wrong value is accepted as the message.

Now send a digital value. Suppose, as a small example system, that a 1 is sent as 3 volts and a 0 as 0 volts, and the receiver follows two rules:

- a voltage of 2 volts or more is read as 1;
- a voltage of 1 volt or less is read as 0.

The band between 1 and 2 volts is a gap that no correct signal should ever fall into. If noise pushes a 1 down to 2.96 volts, or up to 3.05 volts, the receiver still reads a clean 1. A "sort of high" voltage is still high, and a "sort of low" one is still low. The message only goes wrong when noise is so large that a high voltage falls all the way into the low band, or a low one rises into the high band. In this system a 1 can lose up to 1 volt and a 0 can gain up to 1 volt before anything is misread. Figure 1 shows both kinds of signal before and after the same noise.

![Two panels, one above the other. The top panel, labelled analog, shows a smooth dashed wave that was sent and a wobbly solid line that was received; the two lines differ everywhere. The bottom panel, labelled digital, shows a dashed square wave that switches between 0 volts and 3 volts, with a wobbly received version that stays close to each level. The left edge marks 0, 1, 2 and 3 volts. Dashed lines at 2 volts and 1 volt divide the range into a band labelled "read as 1", a shaded band labelled "not allowed" and a band labelled "read as 0". Under the bottom panel, the bits sent and the bits read are both 1, 0, 1, 1, 0.](figures/analog-vs-digital.svg)

*Figure 1. The same kind of noise on two kinds of signal. The analog receiver keeps every wobble; the digital receiver only asks which band the voltage is in, and reads back exactly the bits that were sent.*

> [!DEEPER] Going deeper
> Real chips state their thresholds in a published interface standard so that parts from different makers can talk to each other. For one common family of logic that runs on 3.3 volts, the standard requires a sender to put out at least 2.4 volts for a high and at most 0.4 volts for a low, and it requires a receiver to read anything at or above 2.0 volts as high and anything at or below 0.8 volts as low. The difference between what a sender guarantees and what a receiver needs, 0.4 volts at each end, is called the **noise margin**: it is the amount of noise the link can absorb without a single error. The processors in phones and laptops run their insides at much lower voltages than this, so their margins are smaller still, which is one reason chip designers care so much about noise.

### Copying a signal five times {#copying}

The difference grows when a signal is copied. Every time a recording is copied, sent onward or stored and read back, it passes through another noisy step. Imagine a chain of five copying machines, each passing its signal to the next, and each adding a small error of a few hundredths of a volt. The table follows one analog value, which starts at 3.72 volts, and one digital 1, which starts as 3.00 volts, through the same five errors. All values in it are in volts. The analog copier passes on whatever voltage it received. The digital copier reads its input as 0 or 1 and then sends a fresh, exact 3 volts or 0 volts, so every digital copy starts again from 3.00 volts.

| Copy | Error | Analog | Digital |
|---|---|---|---|
| 1 | −0.04 | 3.68 | 2.96 |
| 2 | +0.05 | 3.73 | 3.05 |
| 3 | +0.07 | 3.80 | 3.07 |
| 4 | −0.02 | 3.78 | 2.98 |
| 5 | +0.06 | 3.84 | 3.06 |

After five copies the analog value has drifted from 3.72 to 3.84 volts, an error of 0.12 volts, and every later copy will start from that wrong value and add its own error on top. Nothing in the chain can repair the drift, because no copier knows what the original was. Every value in the digital column is above 2 volts, so each copier read a 1, and the digital signal is exactly where it started. Each copier threw the small error away when it decided "this is a 1" and sent a perfect 3 volts onward.

You have probably seen the analog version of this with paper. Photocopy a page, then photocopy the copy, then copy that copy. Each generation is a little greyer and blurrier than the one before, because every copy reproduces the smudges of the last one and adds its own. Old cassette tapes that were copied from copies had the same problem: each generation gained a little more hiss.

A digital file behaves differently. Copying it means reading each 0 and 1 and writing the same 0 or 1 again, so a song copied a trillion times, from phone to laptop to cloud and back, is still identical, bit for bit, to the first copy. That is why a photo you send today can be forwarded around the world for years and still look exactly the same.

<Quiz id="q2" />

### Scratches on discs {#discs}

A vinyl record and a DVD show the difference in your hands. A record stores sound as a wavy groove: the shape of the groove is the shape of the sound wave, which makes it an analog recording. A scratch across the groove changes that shape, and the needle faithfully plays the changed shape as part of the music. You hear a click or a crackle every time the needle reaches the scratch.

A DVD stores tiny pits and flat areas that the player reads as 0s and 1s. A light scratch blurs the reflection a little, but as long as the player can still tell a pit from a flat area, it reads the same bits and the film plays perfectly. The scratch does not become part of the picture, because the player only ever asks a yes-or-no question about each spot.

> [!WARNING]
> Digital does not mean indestructible. A deep scratch on a DVD can make the player misread bits, and then the picture freezes or breaks into blocks. The advantage of digital is that small damage often causes no harm at all, while on an analog recording every bit of damage shows.

> [!DEEPER] Going deeper
> DVDs survive scratches even better than the two-band idea alone would explain, because they also store extra check information computed from the data. When a few bits are misread, the player can use the check information to work out what they must have been and repair them. Such schemes are called **error-correcting codes**, and they are used almost everywhere data is stored or sent: in phone networks, in Wi-Fi, in memory chips and in the QR codes on posters.

<Quiz id="q3" />

### What digital gives up {#trade-off}

Choosing digital is a trade. A digital signal gives up the smooth, unlimited detail of an analog one: a single wire holding a single 0 or 1 can say very little compared with a voltage that can take any value. In return it gains reliability. A digital value can be copied, stored and sent through noisy wires without slowly decaying.

The lost detail can be won back by using many digital values together, as the rest of this chapter shows. An analog system has no comparable way to win back reliability, because the error that every wire and every copy adds looks just like part of the message. That is why, inside a computer, every piece of information is held as 0s and 1s.

## From switches to ideas {#meaning}

A switch has two states and nothing more. On its own, it has no opinion about what those states mean. People can read them in many ways, and each row of the table is a common pair of readings.

| Switch on | Switch off |
|---|---|
| on | off |
| yes | no |
| true | false |
| **1** | **0** |

The last row is the one computing uses. By long-standing agreement, a switch that is on (letting current through) is written 1, and a switch that is off is written 0. A single switch read this way has a name.

### One switch, one bit {#bit}

> [!DEFINITION] Bit
> A bit, short for binary digit, is the smallest unit of information: a single value that is either 0 or 1. One switch, one transistor or one high-or-low wire holds one bit.

A bit can answer exactly one yes-or-no question. Is the light on? Is the door locked? Did the payment go through? That is useful, but one bit can only tell two things apart. To say more, a computer puts several bits side by side and reads them together, the same way a word is made of several letters. Every number, letter and dot of colour in a computer is stored as a group of bits.

### Three switches on a board {#board}

Picture a small board by the front door of a shared house where three friends live: Asha, Ben and Chen. Each has a switch with a small lamp over it. The friends agree on a rule: when you are at home, your switch is up; when you go out, you push it down. Up lets current reach the lamp, so the lamp shows who is in.

One evening the switches stand up, down, up. The electricity does exactly what the previous chapter described: current flows through Asha's switch, is blocked at Ben's and flows through Chen's. Read with the computing convention, that is the pattern 101. Read with the house rule, it says that Asha and Chen are home and Ben is out.

Notice that there are several layers in this story, as Figure 2 shows, reading from the top row down. At the top are the physical switch positions. Below them is the electrical fact of current flowing or blocked. Below that is the digital reading, 1 or 0. Only in the last row does the pattern become an idea about people.

![Four rows stacked top to bottom, each with three columns labelled Asha, Ben and Chen. The first row shows three switch levers: up, down, up. The second row shows a wire with current flowing, blocked and flowing. The third row shows the bits 1, 0, 1. The fourth row reads home, out, home. Labels between the rows name the steps: "electricity", "convention: on is 1" and "house rule: 1 is home".](figures/switch-to-meaning.svg)

*Figure 2. From switches to an idea. The top three rows are physics and the computing convention; only the house rule in the last step turns 101 into "Asha and Chen are home".*

<Quiz id="q4" />

### Meaning comes from an agreement {#convention}

The switches on the board do not know anything about Asha, Ben or Chen. If the friends hung the same board in the kitchen and agreed that "up" meant "I have done my chores this week", the very same pattern 101 would mean that Asha and Chen have done their chores and Ben has not. Nothing about the switches changed. Only the agreement did.

> [!DEFINITION] Convention
> A convention is an agreement, shared by whoever writes and whoever reads, about what each pattern of bits means and what each position in the pattern stands for.

The pattern 101 can stand for a group of people at home, a list of finished chores, a letter of the alphabet, or a number. In the [next chapter](/counting-in-binary) you will see that, under the convention for writing numbers in binary, 101 means five. A computer is full of conventions like these, one for numbers, one for letters, one for colours and many more, and much of learning how computers work is learning which convention is being used where.

> [!TIP]
> When you meet a pattern of bits and wonder what it means, ask "under which convention?". The same bits can mean different things, so the answer depends on the agreement that the writer and the reader share.

<Quiz id="q5" />

## More switches, more possibilities {#combinations}

The house board had three switches and could describe who was home among three people. How many different situations can a row of switches describe in total? The answer grows surprisingly fast.

### Two and three switches {#two-and-three}

Start with two switches, a left one and a right one. Each can be 0 or 1, and every choice for the left switch can be paired with either choice for the right. That gives four patterns:

- 00: both switches off;
- 01: only the right switch on;
- 10: only the left switch on;
- 11: both switches on.

With three switches there are eight patterns. Listing them in a fixed order makes it easy to check that none is missing or repeated. Number them from #0, as programmers do.

| Number | Pattern |
|---|---|
| #0 | 000 (all off) |
| #1 | 001 |
| #2 | 010 |
| #3 | 011 |
| #4 | 100 |
| #5 | 101 |
| #6 | 110 |
| #7 | 111 (all on) |

Read the list from #0 to #7 and watch each column. In the rightmost column the bit flips on every row: 0, 1, 0, 1. In the middle column it stays the same for 2 rows before it flips: 0, 0, 1, 1. In the leftmost column it holds for 4 rows: four 0s, then four 1s. It works like the distance counter in a car, where the right-hand wheel turns fastest and each wheel to the left turns more slowly. This order is exactly how counting works in binary, which the next chapter builds on.

### The doubling rule {#doubling}

There is a simple reason the counts go 2, 4, 8. Suppose you already have every pattern for some number of switches, and you add one more switch at the right-hand end of the row. Each old pattern can now appear twice: once with the new switch at 0 and once with it at 1. Nothing else is new. So adding one switch doubles the number of patterns. Figure 3 draws this as a tree that splits in two at every switch.

![A tree that grows from left to right. A single starting point splits into two branches labelled 0 and 1 for the first switch. Each of those splits into two for the second switch, giving 00, 01, 10 and 11. Each of those splits again for the third switch, giving the eight patterns 000 through 111 at the right edge. Under the three columns, the totals read 2 patterns, 4 patterns and 8 patterns.](figures/doubling-tree.svg)

*Figure 3. Each new switch splits every existing pattern in two. One switch gives 2 patterns, two give 4 and three give 8.*

Doubling for every switch means multiplying 2 by itself once per switch. Three switches give $2 \times 2 \times 2 = 8$ patterns, and mathematicians write that product as $2^3$, read "two to the power three". The small raised number counts how many 2s are multiplied.

> [!DEFINITION] Combinations of bits
> A row of $n$ bits can hold $2^n$ different patterns: $2 \times 2 \times \dots \times 2$, with one 2 for each bit.

Doubling looks gentle for the first few steps, which give 2, 4, 8 and 16 patterns, and then becomes enormous. The table lists the counts for some sizes that matter in computers.

| Bits | Patterns |
|---|---|
| 8 | 256 |
| 10 | 1,024 |
| 16 | 65,536 |
| 20 | 1,048,576 (over a million) |
| 30 | 1,073,741,824 (over a billion) |
| 32 | 4,294,967,296 (about 4.3 billion) |
| 64 | 18,446,744,073,709,551,616 |

Ten bits already give just over a thousand patterns, twenty give over a million and thirty give over a billion: every 10 extra bits multiply the count by about a thousand. A row of 64 switches has about 18.4 quintillion patterns, an 18 followed by eighteen more digits, far more than the number of grains of sand on a beach.

A common slip is to think that one more switch adds one more pattern. It adds as many patterns as there already were. Going from 8 switches to 9 takes the count from 256 to 512, which is 256 new patterns at once, and going from 9 to 10 adds 512.

<Quiz id="q6" />

<Quiz id="q7" />

### Bytes {#bytes}

Computers rarely handle bits one at a time. They move and store them in groups, and the most common group has a name.

> [!DEFINITION] Byte
> A byte is 8 bits handled together as one unit. Because $2^8 = 256$, one byte can hold 256 different patterns.

Eight bits turn out to be a convenient size. A byte has room for any one character of English text (a capital or small letter, a digit or a punctuation mark), or for a small whole number from 0 to 255, or for the brightness of one colour in one dot of a picture. Later chapters show each of these conventions in detail.

Sizes of files and memories are counted in bytes, with the familiar prefixes: kilo for a thousand, mega for a million, giga for a billion. A photo of 5 megabytes therefore holds about 5 million bytes. Each byte is 8 bits, so the photo is about $5{,}000{,}000 \times 8 = 40{,}000{,}000$ bits, or 40 million switches' worth of information.

> [!DEEPER] Going deeper
> Because memory chips come in powers of two, some programs count a megabyte as $2^{20} = 1{,}048{,}576$ bytes instead of a million. To avoid the confusion, the international standard for units gives the power-of-two sizes their own names: a **mebibyte** (MiB) is exactly $2^{20}$ bytes, while a megabyte (MB) is exactly a million. The two differ by about 5 percent, which is why a new memory card often shows slightly less space than the box promised.

<Quiz id="q8" />

## Exercise: switches for a vending machine {#exercise}

A vending machine has 20 slots of snacks. Inside, the machine chooses a slot by setting a row of switches, and every slot needs its own pattern. What is the smallest number of switches that gives every slot a different pattern, and how many patterns are left over? If the owner later replaces it with a machine of 40 slots, how many switches does that one need?

> [!SOLUTION] Show solution
> 1. **Try 4 switches.** Four switches give $2^4 = 16$ patterns. That is fewer than 20, so at least four slots would have no pattern of their own.
> 2. **Try 5 switches.** Five switches give $2^5 = 32$ patterns, which is at least 20. So 5 switches is the smallest number that works.
> 3. **Count the spares.** $32 - 20 = 12$ patterns are left unused. That is normal: the count of patterns always comes in powers of two, so it rarely matches the count of things exactly.
> 4. **The bigger machine.** Five switches give only 32 patterns, too few for 40 slots. Six switches give $2^6 = 64$, which is enough, so the 40-slot machine needs 6 switches and has $64 - 40 = 24$ spare patterns. Doubling the number of slots needed just one more switch.

## Going further {#going-further}

The [next chapter, Counting in Binary](/counting-in-binary), takes the three-switch list from this chapter and turns it into a full number system, so that you can read any row of bits as a number and do arithmetic with it on paper. For a deeper treatment of where a bit lives physically and who decides what it means, written for readers who want the mathematics as well, see [Information Is Physical](/information-is-physical) in the quantum computing series.
