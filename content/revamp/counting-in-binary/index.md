---
title: "Counting in Binary"
slug: "counting-in-binary"
date: "2026-12-24"
updated: "2026-12-24"
description: "How the place value you already use in everyday numbers works, how the same idea with only the symbols 0 and 1 gives binary, and how to convert, add and subtract binary numbers with pencil and paper."
tags: [how-computers-work, binary, place-value, number-systems, beginners]
series: "how-computers-work"
series_order: 3
teaches: [hcw-place-value, hcw-binary-numbers, hcw-counting-in-binary, hcw-binary-to-decimal, hcw-decimal-to-binary, hcw-binary-addition, hcw-binary-subtraction]
mentions: [bit, twos-complement, adder-circuit, odometer]
prerequisites: [analog-digital-and-switches]
merged_from: []
---

Open the calculator on a phone, type 25 + 19, and the answer 44 appears at once. Inside the phone there is nothing shaped like a digit or a plus sign. The [previous chapter](/analog-digital-and-switches) showed what is there instead: an enormous number of tiny switches, each of which is either on or off. That raises an obvious question. How can a machine whose parts know only "on" and "off" hold a number like 44, and how can it add two such numbers?

The answer starts with something you learned as a small child and have probably not thought about since: the way we write numbers with digits. Once that idea is clear, binary, the number system that computers use, turns out to be the same idea with fewer symbols. This chapter shows you how to read a binary number, how to write any whole number in binary, and how to add and subtract binary numbers on paper.

## How you already count {#place-value}

Look at the digit 4 in the numbers 4, 40 and 400. It is the same mark each time, yet it stands for four, then forty, then four hundred. What changes is where the 4 sits. In 40 there is one digit to its right, and in 400 there are two. The position of a digit decides how much that digit is worth.

> [!DEFINITION] Place value
> In a written number, every position (or place) has a worth. A digit means "this many of my position's worth". The rightmost place is worth one, and each place further to the left is worth more.

Take the number 352. The 2 sits in the ones place, the 5 in the tens place and the 3 in the hundreds place. Reading the number means adding up what each digit is worth:

$$352 = 3 \times 100 + 5 \times 10 + 2 \times 1 = 300 + 50 + 2.$$

Every step to the left multiplies a place's worth by ten. The ones place is worth 1, the tens place 10, the hundreds place 100, the thousands place 1,000, and so on. Mathematicians write these worths as powers of ten. The expression $10^3$ is short for $10 \times 10 \times 10$, three tens multiplied together, which is 1,000. The small raised number is called the exponent, and it counts how many tens are multiplied. By agreement $10^0 = 1$: when no tens at all are multiplied, you are left with 1, the number every multiplication starts from. The same agreement holds for 2 and for every other base you will meet.

| Place from the right | Power of ten | Worth |
|---|---|---|
| 1st (ones) | $10^0$ | 1 |
| 2nd (tens) | $10^1$ | 10 |
| 3rd (hundreds) | $10^2$ | 100 |
| 4th (thousands) | $10^3$ | 1,000 |
| 5th (ten thousands) | $10^4$ | 10,000 |

Notice that the exponent is always one less than the place's number in the left column. People who work with binary avoid that off-by-one by numbering the positions themselves from 0 at the right, so that position $k$ has worth $10^k$. This chapter does the same from now on.

Our everyday system has two features that make it work:

- it uses ten symbols, the digits 0 to 9;
- each place is worth ten times the place to its right.

A system with these two features is called **base 10**, or **decimal**, from the Latin word *decem*, ten. The two features fit together. When you count up and pass 9, there is no symbol left for ten, so you write 0 in the ones place and start a new place on the left with a 1. That is why ten is written 10, which means one ten and no ones.

The digit 0 matters a great deal. In 7,049,

$$7{,}049 = 7 \times 1{,}000 + 0 \times 100 + 4 \times 10 + 9 \times 1.$$

The 0 says there are no hundreds, and by sitting in the hundreds place it keeps the 7 in the thousands place. If you drop it, you get 749, a much smaller number, because the 7 slides into the hundreds place. A zero is a placeholder: it carries no amount itself, but it keeps every other digit in its right position.

Why ten symbols? Almost certainly because people first counted on their ten fingers. Nothing in the method itself needs ten. The same two features work with any number of symbols, and the next section uses the smallest useful number: two.

> [!DEFINITION] Base
> The base of a number system is the number of symbols it uses. In base $b$, position $k$, counting from 0 at the right, is worth $b^k$: the places are worth $1, b, b \times b, \dots$ from right to left.

<Quiz id="q1" />

## Binary: the same idea with two symbols {#binary}

A transistor used as a switch, as in [the transistor chapter](/electricity-and-the-transistor), has two states: on, when current flows through it, and off, when it does not. Call on 1 and call off 0, and you have a number system with exactly two symbols. It is called **binary**, or **base 2**, and every digital computer uses it inside.

> [!DEFINITION] Binary and bit
> Binary (base 2) writes numbers with the two symbols 0 and 1. Position $k$, counting from 0 at the right, is worth $2^k$. One binary digit is called a **bit**, short for "binary digit".

> [!NOTE]
> The word "bit" first appeared in print in Claude Shannon's 1948 paper *A Mathematical Theory of Communication*, the paper that founded information theory. Shannon credited the word to his colleague John Tukey.

The rules of place value stay exactly the same. The only change is the multiplier: each place is worth **two** times the place to its right instead of ten times. Here are the first eight binary places.

| Position | Power of two | Worth |
|---|---|---|
| 7 | $2^7$ | 128 |
| 6 | $2^6$ | 64 |
| 5 | $2^5$ | 32 |
| 4 | $2^4$ | 16 |
| 3 | $2^3$ | 8 |
| 2 | $2^2$ | 4 |
| 1 | $2^1$ | 2 |
| 0 | $2^0$ | 1 |

You never need to look this row up. Start with 1 at the right and double as you move left: 1, 2, 4, 8, 16, 32, 64, 128. It is worth learning by heart, because every conversion in this chapter uses it. Figure 1 sets the decimal and binary places side by side.

![Two rows of boxes. The top row is labelled decimal and holds the place worths 10000, 1000, 100, 10 and 1 from left to right, with an arrow marked times 10 between each pair of neighbours. The bottom row is labelled binary and holds the worths 128, 64, 32, 16, 8, 4, 2 and 1, with an arrow marked times 2 between each pair of neighbours. Both rows end at 1 on the right.](figures/place-rulers.svg)

*Figure 1. Decimal and binary places. Both start at 1 on the right; decimal multiplies by ten for each step left and binary by two.*

To read a binary number, treat it as a list of yes-or-no answers, one for each place. A 1 means "include this place's worth" and a 0 means "skip it". Take the binary number 101. Its places are worth 4, 2 and 1, so

$$1 \times 4 + 0 \times 2 + 1 \times 1 = 5.$$

The 0 in the middle does the same job as the 0 in 7,049. It says there is no two, and it holds the left-hand 1 in the fours place. Now a longer one, binary 1101. Its places are worth 8, 4, 2 and 1:

$$1 \times 8 + 1 \times 4 + 0 \times 2 + 1 \times 1 = 8 + 4 + 1 = 13.$$

Figure 2 shows the same number as a row of four switches driving four lamps. The lamps that are lit tell you which worths to add.

![Four lamps in a row above four boxes. From left to right the lamps are lit, lit, dark and lit, and the boxes under them read 1, 1, 0 and 1. Under each box is its place worth: 8, 4, 2 and 1. A line at the bottom adds the worths of the lit lamps: 8 plus 4 plus 1 equals 13.](figures/lamps-1101.svg)

*Figure 2. Binary 1101 as four switches. Each lit lamp contributes its place's worth, and the total is 13.*

### Counting from 0 to 16 {#counting}

Counting in binary follows the rule you already use in decimal: when a place runs out of symbols, write 0 there and add one to the place on its left. In decimal that happens after 9. In binary it happens after 1, which means it happens very often.

| Decimal | Binary | Decimal | Binary |
|---|---|---|---|
| 0 | 0 | 9 | 1001 |
| 1 | 1 | 10 | 1010 |
| 2 | 10 | 11 | 1011 |
| 3 | 11 | 12 | 1100 |
| 4 | 100 | 13 | 1101 |
| 5 | 101 | 14 | 1110 |
| 6 | 110 | 15 | 1111 |
| 7 | 111 | 16 | 10000 |
| 8 | 1000 | | |

Say binary numbers digit by digit. Binary 10 is "one-zero", and it means two, because it is one two and no ones. Reading it as "ten" is the most common beginner's slip, and it leads to nonsense such as thinking that binary 10000 is ten thousand. It is sixteen.

Look at the rows where the binary number gets one digit longer: 1 becomes 10, 11 becomes 100, 111 becomes 1000, and 1111 becomes 10000. Each time, every place already holds a 1, the largest symbol. Adding one more turns all of them back to 0 and creates a new place on the left holding a 1. Decimal does the same when 99 becomes 100 or 999 becomes 1000.

An odometer, the distance counter in a car, makes this concrete. Each wheel shows the digits 0 to 9. When a wheel moves past 9 it returns to 0 and nudges the wheel on its left forward by one. A binary odometer would have wheels with only two positions, 0 and 1, so every wheel returns to 0 after a single step and passes a nudge to its neighbour. Figure 3 shows both odometers at the moment every wheel rolls over.

![Two odometers. The decimal odometer shows the wheels 0 9 9 9 above the reading after one more unit, 1 0 0 0, with curved arrows showing each of the three right-hand wheels passing a nudge to its left neighbour. The binary odometer shows 0 1 1 1 above 1 0 0 0, with the same three nudges.](figures/odometers.svg)

*Figure 3. Rolling over. In both odometers, one more unit turns every full wheel back to 0 and moves the next wheel forward. Decimal 999 becomes 1000; binary 111 (seven) becomes 1000 (eight).*

Binary numbers look long, and the length can fool you. Decimal 255 needs 3 digits, while the same number in binary is 11111111, which needs 8. Each binary digit chooses between only 2 options, where a decimal digit chooses among 10, so binary needs more digits to say the same thing. When you compare a binary number with a decimal one, work out its value first.

<Quiz id="q2" />

## Converting binary to decimal {#to-decimal}

You have already done this for 101 and 1101. Written out as a recipe, it has four steps.

1. Write down the binary number.
2. Under each digit write its place worth: 1 under the rightmost digit, and double for each digit to the left.
3. Add up the worths that sit under a 1, and skip the ones under a 0.
4. The total is the number in decimal.

The table works through binary 10110 that way, one row per digit from left to right.

| Binary digit | Place worth | Contributes |
|---|---|---|
| 1 | 16 | 16 |
| 0 | 8 | 0 |
| 1 | 4 | 4 |
| 1 | 2 | 2 |
| 0 | 1 | 0 |

The total is $16 + 4 + 2 = 22$, so binary 10110 is decimal 22.

Eight 1s in a row give the largest number that eight bits can hold:

$$11111111 = 128 + 64 + 32 + 16 + 8 + 4 + 2 + 1 = 255.$$

At the other extreme, a 1 followed only by zeros has a single worth to add, so it is always a power of two. Binary 1000 is $2^3 = 8$, binary 100000 is $2^5 = 32$, binary 1000000 is $2^6 = 64$ and binary 10000000 is $2^7 = 128$. The shortcut is to count the zeros after the 1: that count is the exponent.

Computers often store numbers in fixed groups of eight bits, so you will see binary numbers padded with zeros on the left, such as 01001010. Those leading zeros change nothing, in the same way that writing 042 on a form still means 42. To convert 01001010, number the positions from 0 at the right. The 1s sit at positions 6, 3 and 1, worth $2^6$, $2^3$ and $2^1$, so the value is $64 + 8 + 2 = 74$.

The habit of numbering from 0 at the right is the one to keep. If you number from 1 instead, every worth you write comes out twice as large as it should.

> [!DEEPER] Going deeper
> For a binary number with digits $b_{n-1} \dots b_1 b_0$, each digit 0 or 1, the recipe computes
>
> $$\text{value} = b_{n-1} \times 2^{n-1} + \dots + b_1 \times 2^1 + b_0 \times 2^0.$$
>
> A row of eight 1s is one less than binary 100000000, which is $2^8 = 256$. That is why it equals 255, just as 999 is one less than 1000. In general a row of $n$ ones is worth $2^n - 1$.

<Quiz id="q3" />

## Converting decimal to binary {#to-binary}

Going the other way needs one idea from school division.

> [!DEFINITION] Quotient and remainder
> When you divide a whole number by another and keep only whole numbers, the **quotient** is how many times the divisor fits and the **remainder** is what is left over. Dividing 13 by 2 gives quotient 6 and remainder 1, because $13 = 6 \times 2 + 1$.

The recipe repeats one division:

1. Divide the number by 2. Write down the quotient and the remainder, which is always 0 or 1.
2. Divide that quotient by 2 in the same way.
3. Keep going until the quotient is 0.
4. Read the remainders from the bottom up. That is the number in binary.

Here it is for 13.

| Division | Quotient | Remainder |
|---|---|---|
| 13 ÷ 2 | 6 | 1 |
| 6 ÷ 2 | 3 | 0 |
| 3 ÷ 2 | 1 | 1 |
| 1 ÷ 2 | 0 | 1 |

Reading the remainders from the bottom up gives 1101, the same pattern you decoded as 13 in the previous section.

Why does this work, and why bottom up? When you divide by 2, the remainder is 0 for an even number and 1 for an odd number. In binary every place except the ones place is worth an even amount, so an odd number always ends in 1 and an even number always ends in 0. The first remainder is therefore the rightmost bit. Dividing by 2 then removes that bit and moves every other bit one place to the right, just as dividing 352 by 10 gives 35 with remainder 2 and moves the 3 and the 5 one place right. The next remainder is the next bit from the right, and so on. The remainders come out from right to left, which is why you read them from the bottom up. Figure 4 shows the steps for 42.

![A ladder of six division steps. From the top: 42 divided by 2 is 21 remainder 0; 21 divided by 2 is 10 remainder 1; 10 divided by 2 is 5 remainder 0; 5 divided by 2 is 2 remainder 1; 2 divided by 2 is 1 remainder 0; 1 divided by 2 is 0 remainder 1. The remainders sit in a column on the right, and a long arrow beside them points upward to the result 101010.](figures/divide-42.svg)

*Figure 4. Converting 42 by repeated division. The remainders, read upward, give 101010.*

You can check the answer by converting back: binary 101010 has 1s worth 32, 8 and 2, and $32 + 8 + 2 = 42$.

A larger number takes more steps but nothing new. For 200:

| Division | Quotient | Remainder |
|---|---|---|
| 200 ÷ 2 | 100 | 0 |
| 100 ÷ 2 | 50 | 0 |
| 50 ÷ 2 | 25 | 0 |
| 25 ÷ 2 | 12 | 1 |
| 12 ÷ 2 | 6 | 0 |
| 6 ÷ 2 | 3 | 0 |
| 3 ÷ 2 | 1 | 1 |
| 1 ÷ 2 | 0 | 1 |

From the bottom up the remainders read 11001000, and the check is $128 + 64 + 8 = 200$.

> [!WARNING]
> Two slips are common. Reading the remainders for 13 from the top down gives 1011, which is 11. Stopping as soon as the quotient reaches 1, instead of 0, drops the last remainder: for 13 you would keep only 1, 0, 1 and get binary 101, which is 5. Always finish with a quotient of 0, and always read upward.

### Taking away powers of two {#take-away}

There is a second method that some people find more natural, because it builds the answer from left to right. Write the place worths from the largest one that is not bigger than your number down to 1. Go through them in order. If a worth fits into what is left of your number, write 1 and subtract it; if it does not fit, write 0. The table converts 42 again.

| Worth | Before | Fits? | Bit | After |
|---|---|---|---|---|
| 32 | 42 | yes | 1 | 10 |
| 16 | 10 | no | 0 | 10 |
| 8 | 10 | yes | 1 | 2 |
| 4 | 2 | no | 0 | 2 |
| 2 | 2 | yes | 1 | 0 |
| 1 | 0 | no | 0 | 0 |

The bits read 101010, the same answer as before. Both methods rest on the same fact: every whole number from 1 upward is a sum of different powers of two, and there is only one such sum for each number.

Neither recipe is what a computer does when you type a number. Inside the machine numbers are stored in binary from the start, and circuits built from transistors produce results directly. The pencil methods are for you, so that you can see what the machine holds. And it holds a great deal this way: a score in a game, the brightness of one dot on the screen and the loudness of a sound at one instant are all stored as binary numbers.

<Quiz id="q4" />

<Quiz id="q5" />

## Adding in binary {#addition}

You add binary numbers with the column method from school. Line the numbers up on the right, add one column at a time starting from the right, and carry into the next column whenever a column's total does not fit in one digit. Only the addition facts change, and binary has just five of them.

| Column | Total | Write | Carry |
|---|---|---|---|
| 0 + 0 | 0 | 0 | 0 |
| 0 + 1 | 1 | 1 | 0 |
| 1 + 0 | 1 | 1 | 0 |
| 1 + 1 | 10 | 0 | 1 |
| 1 + 1 + 1 | 11 | 1 | 1 |

The fact $1 + 1 = 10$ surprises people at first. Binary has no symbol for two, just as decimal has no single symbol for ten. So two is written 10, one two and no ones, and adding 1 and 1 behaves like adding 5 and 5 in decimal: write 0 and carry 1. The last row happens when a column holds two 1s and also receives a carry from the column on its right. Three is written 11, so you write 1 and carry 1.

> [!DEFINITION] Carry
> A carry is the extra digit that a column's total produces when it does not fit in one digit. It is passed to the next column on the left and added in there.

Now add binary 1011 (which is 11) and binary 0110 (which is 6), column by column.

| Column | Adds | Total | Write | Carry |
|---|---|---|---|---|
| ones (1) | 1 + 0 | 1 | 1 | 0 |
| twos (2) | 1 + 1 | 10 | 0 | 1 |
| fours (4) | 0 + 1 + carry 1 | 10 | 0 | 1 |
| eights (8) | 1 + 0 + carry 1 | 10 | 0 | 1 |
| sixteens (16) | carry 1 | 1 | 1 | none |

Reading the "Write" column from the bottom up gives 10001. Its 1s are worth 16 and 1, and $16 + 1 = 17$, which is indeed $11 + 6$.

A carry can travel a long way. Add binary 1111 (15) and 0001 (1). In the ones column $1 + 1 = 10$: write 0, carry 1. In the twos column the carry meets a 1, so again the total is 10: write 0, carry 1. The fours and eights columns go the same way, and the final carry starts a new column. The answer is 10000, which is 16. The carry ripples through every column, exactly as in the decimal sum $9{,}999 + 1 = 10{,}000$.

This column step, two digits and a carry in, one digit and a carry out, is small enough to build from a handful of switches. A later chapter of this series does exactly that and chains copies of the circuit together so that carries can ripple from one to the next.

<Quiz id="q6" />

### Subtracting in binary {#subtraction}

Subtraction also works column by column from the right. When the top digit in a column is smaller than the bottom one, you borrow from the column on the left.

> [!DEFINITION] Borrow
> To borrow is to take one unit from the next column on the left. That unit is worth one base in the column that receives it: ten in decimal, and two (written 10) in binary.

Two tiny examples show the idea. Binary $10 - 1 = 1$, which is $2 - 1 = 1$: the ones column borrows the twos column's 1, holds 10 and gives $10 - 1 = 1$. Binary $100 - 1 = 11$, which is $4 - 1 = 3$. Here the ones column cannot borrow from the twos column, because that column holds 0. The twos column first borrows from the fours column, becoming 10, then lends one of its two to the ones column and keeps 1. A borrow that has to pass through zeros like this is the binary version of the decimal sum $1{,}000 - 1 = 999$.

Now a full example: binary 1010 (10) minus binary 0111 (7). The top number has 1s in the eights and twos columns.

1. **Ones column**: $0 - 1$ cannot be done. The twos column holds 1, so borrow it. The twos column becomes 0 and the ones column holds 10. Then $10 - 1 = 1$.
2. **Twos column**: now $0 - 1$, which cannot be done. The fours column holds 0, so it borrows from the eights column first: the eights column becomes 0 and the fours column holds 10. The fours column lends one to the twos column and keeps 1, and the twos column holds 10. Then $10 - 1 = 1$.
3. **Fours column**: $1 - 1 = 0$.
4. **Eights column**: $0 - 0 = 0$.

Reading from the eights column to the ones column, the answer is 0011, which is $2 + 1 = 3$, and indeed $10 - 7 = 3$.

<Quiz id="q7" />

### Multiplying, dividing and how machines subtract {#other-operations}

Borrowing is how people subtract on paper. Computers usually avoid it. They write the number being taken away in a special form called two's complement, which a later chapter of this series explains, and then a subtraction becomes an addition, so the same adding circuit does both jobs.

Multiplication can be built from repeated addition. The product $3 \times 5$ is $5 + 5 + 5$, and in binary that is $101 + 101 + 101 = 1111$, which is 15. Division can be built from repeated subtraction. To work out $15 \div 5$, take 5 away from 15 again and again until nothing is left; you can do it 3 times, so the answer is 3. Real processors use quicker methods than these, but all of them rest on binary addition. Everything a computer calculates comes down to the column step of the previous section, repeated very fast.

> [!DEEPER] Going deeper
> Multiplying by 2 in binary moves every digit one place to the left and puts a 0 on the right, just as multiplying by 10 does in decimal: binary 101 (5) times 2 is 1010 (10). Dividing by 2 moves every digit one place right, which is what the repeated-division recipe relies on. Because each digit of a binary multiplier is 0 or 1, long multiplication in binary needs no times table at all: for each 1 in the multiplier you add a shifted copy of the other number, and for each 0 you add nothing. Processors use this shift-and-add idea, together with tricks that do many of the additions at once.

<Quiz id="q8" />

## Exercise: the calculator's sum in binary {#exercise}

Return to the calculator from the start of the chapter. Convert 25 and 19 to binary, add the two binary numbers, and convert the result back to decimal to check that it is 44.

> [!SOLUTION] Show solution
> 1. **25 to binary.** Repeated division gives $25 \div 2 = 12$ remainder 1, $12 \div 2 = 6$ remainder 0, $6 \div 2 = 3$ remainder 0, $3 \div 2 = 1$ remainder 1 and $1 \div 2 = 0$ remainder 1. Read upward, 25 is 11001. Check: $16 + 8 + 1 = 25$.
> 2. **19 to binary.** $19 \div 2 = 9$ remainder 1, $9 \div 2 = 4$ remainder 1, $4 \div 2 = 2$ remainder 0, $2 \div 2 = 1$ remainder 0 and $1 \div 2 = 0$ remainder 1. Read upward, 19 is 10011. Check: $16 + 2 + 1 = 19$.
> 3. **Add 11001 and 10011.** Ones: $1 + 1 = 10$, write 0, carry 1. Twos: $0 + 1$ plus the carry is 10, write 0, carry 1. Fours: $0 + 0$ plus the carry is 1, write 1, no carry. Eights: $1 + 0 = 1$, write 1. Sixteens: $1 + 1 = 10$, write 0, carry 1. The last carry starts a thirty-twos column. The sum is 101100.
> 4. **Back to decimal.** The 1s in 101100 are worth 32, 8 and 4, and $32 + 8 + 4 = 44$, which matches the calculator.

## Going further {#going-further}

The next chapter, [Bytes, Hexadecimal, Text and Images as Numbers](/bytes-hex-text-and-images), groups bits into bytes, introduces a shorter way to write long binary numbers, and shows how letters and pictures become numbers too. If you later want the same material at a programmer's depth, with fractions in binary and the representations of negative numbers, the computer organisation series covers it in [Numbers in a Computer](/numbers-in-a-computer).
