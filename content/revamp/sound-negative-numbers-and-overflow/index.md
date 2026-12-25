---
title: "Sound, Negative Numbers and Overflow"
slug: "sound-negative-numbers-and-overflow"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a computer turns sound into a list of numbers, how it stores numbers below zero with two's complement, what happens when a result is too big for its bits, and why the same bits can mean many different things."
tags: [how-computers-work, sound, sampling, twos-complement, overflow, beginners]
series: "how-computers-work"
series_order: 5
teaches: [hcw-sound-sampling, hcw-sample-rate, hcw-bits-per-sample, hcw-sign-and-magnitude, hcw-twos-complement, hcw-signed-range, hcw-overflow, hcw-interpretation-of-bits]
mentions: [ones-complement, floating-point, y2k-problem, year-2038-problem, file-extensions, audio-compression]
prerequisites: [bytes-hex-text-and-images]
merged_from: []
---

A phone does three everyday things that this chapter explains. It plays a song, it shows a temperature of −5 degrees on a winter morning, and once in a while a game on it shows a score that has suddenly turned negative. The [previous chapter](/bytes-hex-text-and-images) showed how letters and pictures become numbers stored in bytes. Sound needs one more idea. Numbers below zero need another, because a wire either carries a voltage or does not, and there is no way to write a minus sign on it. The broken score comes from a third idea: every number inside a computer has a fixed number of bits, and some results do not fit.

The chapter ends with the point that ties this part of the series together. Inside the machine there are only patterns of 0s and 1s, and the same pattern can be a number, a letter, a colour or a piece of sound, depending on the program that reads it.

## Sound as a list of numbers {#sound}

When someone speaks or a guitar string vibrates, the air nearby is squeezed together and pulled apart many times each second. These small changes in air pressure travel outward as a wave, and when they reach your ear you hear sound. A microphone copies what your eardrum does. A thin sheet inside it moves with the pressure, and the microphone turns that movement into an electrical voltage that rises and falls in the same pattern. Drawn on paper, with time running from left to right and the voltage going up and down, the pattern is a smooth, wavy curve.

A smooth curve is awkward for a computer. Between any two moments, however close together, there is another moment with its own height on the curve, so the curve has infinitely many points, and no memory can hold infinitely many numbers. The computer therefore keeps only some of the points. At regular moments it measures how high the curve is and stores that height as a number. Whatever the curve does between two measurements is lost.

Cinema uses the same trick for movement. A film camera does not record motion continuously. It takes 24 still photographs every second, and when the photographs are shown one after another at that speed, your eyes blend them into smooth motion. A sound recording is a long list of such snapshots of the wave's height.

> [!DEFINITION] Sampling and sample rate
> **Sampling** means measuring the height of a wave (its **amplitude**) at evenly spaced moments and storing each measurement as a number, called a **sample**. The **sample rate** counts how many samples are taken in each second. It is measured in **hertz** (Hz): 1 Hz means once per second.

Figure 1 shows one full swing of a wave, up and back down, sampled at eight evenly spaced moments. The heights are measured on a scale from −7 to +7 around the resting level, which is the level of silence. The samples are 0, 5, 7, 5, 0, −5, −7 and −5, and then the next swing starts again at 0. The samples below the resting level are negative numbers, so a sound file has to be able to store them. The second half of this chapter shows how a computer stores them.

![A smooth wave making one full swing above and below a dashed resting line. Nine evenly spaced vertical bars run from the resting line to the curve, labelled 0, 5, 7, 5, 0, -5, -7, -5 and 0. The gap between two neighbouring bars is marked as the sampling interval.](figures/sound-samples.svg)
*Figure 1. Sampling a wave. At each tick the height is measured and kept as a number; only the numbers are stored.*

More samples per second follow the curve more closely. When the samples are too far apart, the curve can rise and fall between two of them without leaving any trace, and those quick wiggles are lost. Quick wiggles are what make high notes and the crisp edges of sounds such as "s" and "t", so a recording made at too low a sample rate sounds muffled or distorted. Even at a good rate the stored list is an approximation of the wave, and the player rebuilds a smooth curve from it when it plays the sound back.

How many samples are enough? A young person with healthy ears can hear pitches up to about 20,000 vibrations per second, which is 20,000 Hz. In 1949 the engineer Claude Shannon proved that a wave can be rebuilt exactly from its samples when there are more than two samples for every swing of its fastest part. For sounds up to 20,000 Hz that means more than 40,000 samples per second. The audio CD uses 44,100 samples per second, written 44,100 Hz or 44.1 kHz (a kilohertz is a thousand hertz), which is enough to capture everything a listener can hear, with a little room to spare.

> [!DEFINITION] Bits per sample
> The **bits per sample** is how many bits are used to store each sample. With $b$ bits there are $2^b$ different patterns, so a sample can take one of $2^b$ loudness levels.

The sample rate decides how quickly the wave can change and still be captured. The bits per sample decide how finely each height can be measured. With only 3 bits per sample there would be $2^3 = 8$ levels, and every measured height would have to be rounded to one of those 8 steps, which makes quiet passages sound rough and grainy. CD audio uses 16 bits per sample, which gives $2^{16} = 65{,}536$ levels. The rounding steps are then so small that listeners do not notice them.

Those two choices fix how much storage sound takes. Each 16-bit sample fills 2 bytes. A CD is in stereo, which means it has two **channels**, one for the left speaker and one for the right, each with its own list of samples. One second of CD music therefore takes

$$44{,}100 \times 2 \text{ bytes} \times 2 \text{ channels} = 176{,}400 \text{ bytes},$$

about 176 KB (a kilobyte, KB, here means 1,000 bytes). A three-minute song lasts $3 \times 60 = 180$ seconds, so it takes

$$180 \times 176{,}400 = 31{,}752{,}000 \text{ bytes},$$

about 32 MB (a megabyte, MB, is a million bytes).

The songs stored on a phone are usually much smaller, a few megabytes each. Formats such as MP3 and AAC **compress** the samples: they leave out detail that listeners are unlikely to notice and store the rest in a cleverer way. A compressed file is still a list of numbers, which the phone turns back into samples while the song plays.

<Quiz id="q1" />

<Quiz id="q2" />

## Negative numbers in binary {#negative}

In [Counting in Binary](/counting-in-binary) every number was zero or more. A temperature of −5 degrees, a bank balance below zero and the samples under the resting level in Figure 1 all need a minus sign. On paper the minus sign is one more symbol. Inside a computer there are only bits, each of them on or off, so there is no extra symbol to use. The solution is an agreement, called a **convention**, about which bit patterns stand for negative numbers.

This section uses 4-bit numbers throughout, because then every pattern can be written out. Real computers use 8, 16, 32 or 64 bits, and the rules are exactly the same.

### A sign bit {#sign-bit}

The most obvious convention sets one bit aside to hold the sign.

> [!DEFINITION] Sign bit and sign-and-magnitude
> The **sign bit** is the leftmost bit of a number: 0 means positive and 1 means negative. In **sign-and-magnitude** form, the other bits hold the size of the number (its **magnitude**) in ordinary binary.

In 4 bits, +5 is 0101: a sign bit of 0 followed by 101 for five. Changing only the sign bit gives 1101, which is −5. This is easy to read, and it matches the way people write numbers on paper. It also has two problems that ruled it out for everyday arithmetic in computers.

The first problem is that there are two zeros. The pattern 0000 is +0 and 1000 is −0. They are the same number, so every comparison has to treat the two patterns as equal, and one of the sixteen patterns is wasted.

The second problem is that the ordinary binary adder from [Counting in Binary](/counting-in-binary#addition) gives wrong answers. Adding +5 and −5 should give zero. The adder works column by column and produces 0101 + 1101 = 10010. A 4-bit number has room for only four bits, so the fifth bit on the left is dropped and the result is 0010, which reads as +2. A computer using sign-and-magnitude needs extra circuits that compare the signs and sizes and then decide whether to add or to subtract.

> [!DEFINITION] One's complement
> In **one's complement**, a negative number is made by flipping every bit of the positive one: each 0 becomes 1 and each 1 becomes 0. So +5 is 0101 and −5 is 1010.

Some early computers used one's complement. It still has two zeros, 0000 and 1111, and its additions sometimes need an extra correction step at the end. A small change to the flipping rule removes both problems.

### Two's complement {#twos-complement}

Picture an old car whose distance counter, the **odometer**, has four wheels of digits and shows 0005. Suppose you could add 9997 to it. The wheels would roll past 9999, through 0000, and stop at 0002, because $5 + 9997 = 10{,}002$ and the counter has no fifth wheel for the leading 1. Adding 9997 has had the same effect as subtracting 3. On a four-wheel counter, 9997 behaves exactly like −3, because $9997 + 3 = 10{,}000$, which the counter shows as 0000.

Binary numbers in a computer behave the same way. A 4-bit number is a counter with four binary wheels, and a carry into a fifth place is simply dropped. So the pattern that should stand for −1 is the one that gives 0000 when 1 is added to it. That pattern is 1111, because $1111 + 0001 = 10000$ and dropping the fifth bit leaves 0000. In the same way, the pattern for −5 should be the one that gives 0000 when 0101 is added to it. This convention is called two's complement, and a three-step recipe finds the pattern for any negative number.

> [!DEFINITION] Two's complement
> **Two's complement** makes the negative of a number in three steps: write the positive number in binary using all the bits, flip every bit, then add 1. The leftmost bit still works as a sign bit: it is 1 for every negative number and 0 for zero and every positive number.

For −5 in 4 bits the steps are:

1. Write +5 in 4 bits: 0101.
2. Flip every bit: 1010.
3. Add 1: $1010 + 0001 = 1011$.

So −5 is 1011 (Figure 2). It passes the odometer test: $0101 + 1011 = 10000$, and dropping the fifth bit leaves 0000. The ordinary adder turns +5 plus −5 into zero, with no extra circuits at all.

![Three boxes stacked from top to bottom. The top box holds 0101 and is labelled plus 5. An arrow marked flip every bit leads to the middle box, 1010. An arrow marked add 1 leads to the bottom box, 1011, labelled minus 5.](figures/twos-steps.svg)
*Figure 2. Making −5 in 4-bit two's complement: write +5, flip every bit, then add 1.*

The recipe works for a simple reason. Flipping every bit of a 4-bit number gives what is left over when the number is taken away from 1111, which is 15: flipping 0101 (five) gives 1010 (ten), and $5 + 10 = 15$. Adding 1 then gives sixteen minus the number, and $16 - 5 = 11$, which is 1011 in binary. A 4-bit counter cannot hold 16 (binary 10000), so adding "sixteen minus five" has the same effect as subtracting five, just as adding $10{,}000 - 3 = 9997$ subtracted 3 on the odometer.

The recipe also runs backwards. Applied to 1011 it gives back +5: flipping gives 0100 and adding 1 gives 0101. So to find out which negative number a pattern starting with 1 stands for, apply the recipe to it and put a minus sign in front of the answer.

Two's complement has been the standard for a long time. IBM's System/360 computers, announced in 1964, stored whole numbers in two's complement, and virtually every computer designed since then does the same, including the processor in your phone.

<Quiz id="q3" />

### Adding with negative numbers {#adding-signed}

With two's complement a computer does not need a separate subtracting circuit. To work out $3 - 5$, it adds 3 and −5. In 4 bits that is $0011 + 1011$, done column by column from the right exactly as in [Counting in Binary](/counting-in-binary#addition). Each row adds the two bits of one column and the carry coming into it, and writes the total in binary. The right-hand digit of the total is written under the column, and the left-hand digit, if there is one, is carried to the next column on the left.

| Column | Sum | Write | Carry |
|---|---|---|---|
| ones | 1 + 1 + 0 = 10 | 0 | 1 |
| twos | 1 + 1 + 1 = 11 | 1 | 1 |
| fours | 0 + 0 + 1 = 1 | 1 | 0 |
| eights | 0 + 1 + 0 = 1 | 1 | 0 |

Reading the Write column from the bottom up gives 1110. Its leftmost bit is 1, so it is a negative number. Running the recipe backwards finds which one: flipping gives 0001, adding 1 gives 0010, which is 2. So 1110 is −2, and indeed $3 - 5 = -2$.

The adder had no idea that 1011 meant −5. It added bits in columns, the same way it adds any two numbers. That is the main reason two's complement won: a single adding circuit handles positive and negative numbers alike, and subtracting a number is done by adding its negative.

### One pattern, two readings {#two-readings}

What number is 1011? Read as ordinary binary, its 1s are worth 8, 2 and 1, so it is 11. Read as 4-bit two's complement, it is −5. Both answers are correct. The bits carry no label that says which reading to use, and the hardware does not keep one. The program that uses the bits decides.

> [!DEFINITION] Unsigned and signed
> A bit pattern read as ordinary binary, where every value is zero or more, is **unsigned**. The same pattern read in two's complement, where the leftmost bit marks negative numbers, is **signed**.

The table lists all sixteen 4-bit patterns with both readings.

| Pattern | Unsigned | Signed |
|---|---|---|
| 0000 | 0 | 0 |
| 0001 | 1 | 1 |
| 0010 | 2 | 2 |
| 0011 | 3 | 3 |
| 0100 | 4 | 4 |
| 0101 | 5 | 5 |
| 0110 | 6 | 6 |
| 0111 | 7 | 7 |
| 1000 | 8 | −8 |
| 1001 | 9 | −7 |
| 1010 | 10 | −6 |
| 1011 | 11 | −5 |
| 1100 | 12 | −4 |
| 1101 | 13 | −3 |
| 1110 | 14 | −2 |
| 1111 | 15 | −1 |

For the eight patterns that start with 0, both readings agree. For the eight that start with 1, the signed reading is the unsigned reading minus 16: 1011 is 11 unsigned, and $11 - 16 = -5$. That gives a quick way to read a negative pattern without running the recipe.

<Quiz id="q4" />

### The number circle and the range {#range}

The sixteen patterns are easiest to picture on a circle, like the numbers on a clock (Figure 3). Adding 1 always moves one step clockwise. Starting at 0000 at the top, the right half of the circle climbs through 0001, 0010 and so on up to 0111, which is +7. One more step clockwise reaches 1000, which is −8, and the left half then climbs through −7, −6 and so on up to 1111, which is −1. One last step brings the counter back round to 0000.

![A circle with sixteen positions like a clock face. 0000, meaning 0, is at the top. Going clockwise down the right side the positions are 0001 to 0111, meaning 1 to 7. At the bottom 0111 is followed by 1000, meaning -8, and the left side climbs through 1001 to 1111, meaning -7 to -1, back to 0000. An arrow shows that adding 1 moves one step clockwise. The step from 0111 to 1000 is marked as the place where signed numbers wrap, and the step from 1111 to 0000 as the place where unsigned numbers wrap.](figures/number-circle.svg)
*Figure 3. The sixteen 4-bit patterns as a circle. Adding 1 moves one step clockwise; the bottom of the circle is where signed numbers jump from +7 to −8.*

The circle shows the **range** of 4-bit two's complement: every whole number from −8 to +7, sixteen values in all. The range is lopsided, with one more negative number than positive ones. Half of the sixteen patterns start with 0, which makes eight, and one of those eight is zero, so only seven are left for the positive numbers. All eight patterns that start with 1 are negative, from −8 to −1. So −8 has a pattern and +8 does not.

The same reasoning works for any number of bits. Half of the patterns are negative, and the non-negative half includes zero.

| Bits | Patterns | Unsigned | Signed |
|---|---|---|---|
| 4 | 16 | 0 to 15 | −8 to +7 |
| 8 | 256 | 0 to 255 | −128 to +127 |
| 16 | 65,536 | 0 to 65,535 | −32,768 to +32,767 |

The 16-bit row is the one a CD uses: its samples are signed 16-bit numbers, so a height on the wave runs from −32,768 to +32,767 with 0 as silence. With 32 bits there are 4,294,967,296 patterns. Unsigned numbers then run from 0 to 4,294,967,295, and signed numbers from −2,147,483,648 to +2,147,483,647, roughly −2.1 billion to +2.1 billion, which is why many programs store everyday whole numbers in 32 bits.

> [!DEEPER] Going deeper
> Try the recipe on −8 in 4 bits. Flipping 1000 gives 0111, and adding 1 gives 1000 again, so −8 is its own negative. That is the lopsided range at work: the correct answer, +8, has no pattern. The same happens to −128 in 8 bits and to −2,147,483,648 in 32 bits. A program that makes a number positive by negating it, for instance to find a distance, gets a negative answer for the most negative number. Interviewers like to ask about this case.

<Quiz id="q5" />

## Overflow: when numbers do not fit {#overflow}

Every number inside a computer lives in a fixed number of bits. With 4 bits, unsigned numbers run from 0 to 15 and signed numbers from −8 to +7. Arithmetic, though, does not care about those limits. Adding two numbers that each fit can give a result that does not.

> [!DEFINITION] Overflow
> **Overflow** happens when the true result of a calculation lies outside the range its bits can hold. The hardware keeps the lowest bits that fit and drops the rest, so the stored result is wrong, and the wrong value looks just like a correct one.

The car odometer shows the idea. A counter with six wheels that reads 999,999 km rolls over to 000,000 km after one more kilometre. The counter has run out of wheels, so it shows the lowest number again.

### Unsigned overflow {#unsigned-overflow}

In 4 unsigned bits the largest number is 15, which is 1111. Adding 1 gives $1111 + 0001 = 10000$, a 5-bit answer. The fifth bit has nowhere to go and is dropped, so the stored result is 0000, which is 0. On the circle of Figure 3 this is the step from 1111 back to 0000 at the top.

### Signed overflow {#signed-overflow}

Signed overflow is harder to spot because the sign changes. Take $5 + 4$, whose true answer is 9. In 4-bit two's complement the largest number is +7, so 9 does not fit. The adder works as usual:

| Column | Sum | Write | Carry |
|---|---|---|---|
| ones | 1 + 0 + 0 = 1 | 1 | 0 |
| twos | 0 + 0 + 0 = 0 | 0 | 0 |
| fours | 1 + 1 + 0 = 10 | 0 | 1 |
| eights | 0 + 0 + 1 = 1 | 1 | 0 |

The result is 1001. Its leftmost bit is 1, so as a signed number it is negative: it is −7 (check: $9 - 16 = -7$). The carry out of the fours column has landed in the sign bit. Two positive numbers have added up to a negative one.

Two negative numbers can likewise add up to a positive one. For $-6 + (-4)$, whose true answer is −10, the adder computes $1010 + 1100 = 10110$. Dropping the fifth bit leaves 0110, which is +6. The true answer is below −8, so it does not fit.

There is a simple rule for spotting signed overflow. It can only happen when both numbers have the same sign, and it always shows up as a result with the opposite sign. Adding a positive number to a negative one never overflows, because the result lies between the two numbers.

The same bits can overflow in one reading and not in the other. $0101 + 0100 = 1001$ is $5 + 4 = 9$ as unsigned numbers, which is correct, but as signed numbers the result is −7, the overflow shown above. $1111 + 0001 = 0000$ is $-1 + 1 = 0$ as signed numbers, which is correct, but as unsigned numbers it is $15 + 1$ wrapping to 0, an overflow. The adding circuit just adds bits. The processor records whether each kind of overflow happened, and it is up to the program, or the programmer who wrote it, to check the one that matters. Many programs never check.

<Quiz id="q6" />

### The year 2000 problem {#y2k}

Overflow is not limited to binary. For decades, when computer memory was expensive, many programs stored a year as its last two decimal digits: 85 meant 1985. Two digits can only hold 00 to 99, so the year after 99 is stored as 00, and those programs read 00 as 1900. A bank program working out the age of someone born in 1985 would compute $00 - 85 = -85$ years in the year 2000.

This was the **year 2000 problem**, also called Y2K. Governments and companies spent billions of dollars checking and repairing their programs before 1 January 2000, and most systems crossed into the new year without trouble because of that work. The lesson reaches well beyond dates: whenever a value is stored in a fixed number of digits or bits, ask what happens when it outgrows that space.

> [!DEEPER] Going deeper
> A similar date problem is still ahead. Many computer systems count time as the number of seconds since 1 January 1970, stored in a signed 32-bit number. The largest such number, 2,147,483,647, is reached at 03:14:07 on 19 January 2038 (world standard time). One second later the count wraps to −2,147,483,648, which such a system reads as a moment on 13 December 1901. Most modern systems have moved to 64-bit counts, whose range lasts for billions of years.

<Quiz id="q7" />

### Numbers with a fractional part {#fractions}

So far every number has been a whole number. For values such as 3.75, computers use **floating point**, which is scientific notation in binary. You may have seen scientific notation write 6,500,000 as $6.5 \times 10^6$: some digits (6.5) and a note of where the decimal point goes (six places to the right). A floating-point number likewise uses some of its bits for the digits and the rest for the position of the binary point.

Some simple decimal fractions have no exact binary form, just as $1/3$ has no exact decimal form and goes on as 0.333... forever. The number 0.1 is one of them. In binary it is 0.000110011001100... with the block 0011 repeating forever, so the computer stores the nearest value its bits allow. Adding the stored versions of 0.1 and 0.2 in the most common floating-point format gives 0.30000000000000004, very close to 0.3 but not exactly equal to it. This series stays with whole numbers from here on.

## Everything is bits {#everything-is-bits}

The last few chapters have turned many kinds of information into numbers, and every number into bits:

- **numbers** are written with place value in base 2;
- **text** is a list of character codes, one number per letter, as in [the previous chapter](/bytes-hex-text-and-images);
- **images** are grids of pixels, each pixel three numbers for its red, green and blue brightness;
- **sound** is a list of samples of the wave's height.

The same goes for everything else on a phone. A **video** is a stream of images, usually 24, 30 or 60 of them per second, together with a sound track. A **document** is text plus numbers for its formatting, such as font sizes, colours and positions, plus any images it contains. An **app** is a long list of steps for the processor to carry out, called instructions, and every one of them is written as a bit pattern.

So a single byte can mean many different things. Figure 4 takes the byte 01000001. As an unsigned number it is $64 + 1 = 65$. As a character code it is the capital letter A. In an image it could be the red brightness of a pixel, 65 on the scale from 0 to 255. In a sound file it could be one sample, and in an app it could be part of an instruction. The bits are the same in every case.

![The byte 01000001 in a box on the left, with five arrows leading to five boxes on the right: the number 65, the letter A, a red level of 65, a sound sample of 65 and part of an instruction.](figures/byte-readings.svg)
*Figure 4. One byte, five readings. The bits stay the same; the software that reads them chooses the meaning.*

> [!DEFINITION] Interpretation
> **Interpretation** is the choice of what a bit pattern means. Software makes that choice from the context, such as the kind of file it has opened or the kind of value a program expects in that place. The bits themselves carry no label.

The byte 11111011 shows interpretation at work with numbers. Read as unsigned, it is $128 + 64 + 32 + 16 + 8 + 2 + 1 = 251$. Read as a signed byte, its leftmost bit is 1, so it is negative. Flipping every bit gives 00000100, adding 1 gives 00000101, which is 5, so the signed reading is −5. The shortcut from the 4-bit table works here too, with 256 in place of 16: $251 - 256 = -5$. The byte 01000001 starts with 0, so it means 65 in both readings.

File names use the same idea. The ending of a file name, called its **extension**, such as .txt, .jpg, .mp3 or .pdf, tells the phone or computer which kind of program should read the bytes and how. If you rename a photo from holiday.jpg to holiday.txt and open it in a text editor, you see a screen of strange symbols, because the editor reads the photo's bytes as character codes. Nothing in the file has changed. Renaming it back to holiday.jpg makes it a photo again, because the extension is a hint to software about how to read the bytes and the bytes stay as they were.

<Quiz id="q8" />

## Exercise: a score that turns negative {#exercise}

A game stores each player's score in one byte, read as a signed number. A player has 120 points and earns 10 more. What score does the game show, and why?

> [!SOLUTION] Show solution
> 1. **Write both numbers as bytes.** $120 = 64 + 32 + 16 + 8$, which is 01111000. $10 = 8 + 2$, which is 00001010.
> 2. **Add them column by column.** $01111000 + 00001010 = 10000010$. No carry leaves the eighth column, so nothing is dropped.
> 3. **Read the result as signed.** The leftmost bit is 1, so the game sees a negative number. Flipping gives 01111101, and adding 1 gives 01111110, which is $64 + 32 + 16 + 8 + 4 + 2 = 126$. The game shows −126.
> 4. **Explain it.** The true score, 130, is larger than +127, the biggest signed byte, so the addition overflowed: two positive numbers gave a negative one. Read as unsigned, 10000010 is $128 + 2 = 130$, which is correct, and that gives the same answer as the shortcut: $130 - 256 = -126$. A 16-bit score, which goes up to +32,767, would have held it.

## Going further {#going-further}

The next chapter, [Logic Gates](/logic-gates-and-boolean-logic), starts building the circuits that do this arithmetic, beginning with simple switches that decide yes or no. For the same ideas at a programmer's depth, the computer organisation series covers two's complement, overflow detection in the processor and longer numbers in [Signed Number Arithmetic](/signed-number-arithmetic), and the C series explains floating point and its rounding in [Know Your Floats Better](/know-your-floats-better).
