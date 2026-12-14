---
title: "Numbers in a Computer: Binary, Hex and Signed Representations"
slug: "numbers-in-a-computer"
date: "2026-12-13"
updated: "2026-12-13"
description: "A computer stores every number as a fixed-width string of bits. This chapter covers unsigned binary, hexadecimal, conversions for whole numbers and fractions, the three classic ways to write negative numbers, the range of each, and why the same bits can be widened by sign or zero extension."
tags: ["computer-architecture", "binary", "hexadecimal", "twos-complement", "ones-complement", "sign-magnitude", "sign-extension"]
series: "coa"
series_order: 4
teaches: ["binary-and-hex", "decimal-to-binary-conversion", "binary-fractions", "sign-and-magnitude", "ones-complement", "twos-complement", "ranges-for-n-bits", "sign-and-zero-extension", "mod-2n-circle"]
mentions: ["octal", "end-around-carry", "truncation", "overflow-rule", "floating-point", "biased-representation", "load-store", "risc-v-as-teaching-isa", "integer-promotion", "internet-checksum"]
prerequisites: ["introduction-to-computer-organization-and-architecture"]
merged_from: []
---

A register, a memory word and a field inside an instruction all hold the same thing: a fixed number of bits. Everything a program computes with, from a loop counter to a negative temperature to a memory address, must be written as such a string. This chapter shows how that is done for whole numbers and fractions, how negative numbers get a sign, and why every modern processor settled on one scheme for signed integers, two's complement. At the end a short C program prints the bits so you can check each claim on a real machine.

**Prerequisites:** [What a computer is](/introduction-to-computer-organization-and-architecture) for registers and memory words. The C programs use only `printf`, loops and the shift and AND operators described in [Truth, logic and bits](/are-you-logical).

## Bits and their weights {#unsigned-binary}

A number in a computer is a string of $n$ bits, written

$$
B = b_{n-1}\,b_{n-2} \cdots b_1\,b_0 ,
$$

where each $b_i$ is 0 or 1. The leftmost bit, $b_{n-1}$, is the **most significant bit** (MSB), and the rightmost bit, $b_0$, is the **least significant bit** (LSB). Read as an **unsigned** number, the string has the value

$$
V(B) = \sum_{i=0}^{n-1} b_i \cdot 2^i ,
$$

so position $i$ has weight $2^i$, just as position $i$ of a decimal number has weight $10^i$. The 4-bit string 1101, for example, is $8 + 4 + 0 + 1 = 13$.

With $n$ bits there are $2^n$ different strings, and the unsigned reading assigns them the values 0 to $2^n - 1$. Eight bits cover 0 to 255, and 32 bits cover 0 to 4294967295. Every unsigned value is zero or positive.

**Example.** The 8-bit pattern 10110110 has weights 128, 64, 32, 16, 8, 4, 2 and 1 from left to right. Wherever the bit is 1 the full weight counts, and wherever it is 0 nothing counts, so

$$
\begin{aligned}
V &= 128 + 32 + 16 + 4 + 2\\
  &= 182 .
\end{aligned}
$$

![A row of eight bit cells holding 1 0 1 1 0 1 1 0 with bit numbers 7 to 0 and weights 128 to 1 above them. Below, the unsigned contributions 128, 0, 32, 16, 0, 4, 2, 0 add up to 182. In the bottom row, read as two's complement, bit 7 contributes minus 128 and the others are unchanged, giving minus 74.](figures/bit-weights.svg)

*Figure 1. The same eight bits read as an unsigned number and as a two's complement number. Only the weight of bit 7 differs.*

Keep this pattern in mind. It will come back twice, once as the answer to a negative number and once as the output of a C program, and the bottom row of Figure 1 is explained in the section on [reading a signed pattern](#reading-signed).

## Hexadecimal: four bits per digit {#hex}

Long strings of bits are hard to read and easy to copy wrongly, so people write them in **hexadecimal** (base 16). Hex has sixteen digits, 0 to 9 followed by A to F for the values 10 to 15. Since $16 = 2^4$, one hex digit stands for exactly four bits, and converting between binary and hex needs no arithmetic at all:

- Split the bits into groups of four, **starting from the right**.
- If the leftmost group is short, pad it with zeros on the left.
- Replace each group by its hex digit.

The pattern 10110110 splits into 1011 and 0110, which are B and 6, so it is written 0xB6. The 16-bit pattern 0010 1111 1010 0001 becomes 0x2FA1. In C, as in most languages and assemblers, the prefix `0x` marks a hex number.

The direction matters when the length is not a multiple of four. The six bits 110101 group from the right as 11 and 0101; padding the first group gives 0011, so the value is 0x35, which is 53. Grouping from the left would give 1101 and 01, read as D and 1, and 0xD1 is 209, a different number.

![Top: the bits 0010, 1111, 1010 and 0001 in four boxes with the hex digits 2, F, A and 1 below them, giving 0x2FA1. Bottom left: 110101 grouped from the right and padded to 0011 0101, giving 0x35, which is 53. Bottom right: the same bits grouped from the left as 1101 and 01, giving 0xD1, which is 209.](figures/hex-grouping.svg)

*Figure 2. Grouping bits into hex digits. Groups are formed from the right, and only the leftmost group is padded.*

A hex number is also an ordinary positional number with weights $16^i$, which is the quickest way to get its decimal value:

$$
\begin{aligned}
\text{0x2FA1} &= 2 \cdot 4096 + 15 \cdot 256\\
&\quad + 10 \cdot 16 + 1\\
&= 12193 .
\end{aligned}
$$

A 32-bit value is only eight hex digits, which is why memory addresses, register dumps and instruction encodings are written in hex. **Octal** (base 8) works the same way with groups of three bits; it survives mainly in Unix file permissions, where 755 is the bit pattern 111 101 101.

<Quiz id="q1" />

## Decimal to binary by repeated division {#decimal-to-binary}

Going from decimal to binary takes arithmetic. For a whole number the standard method is to divide by 2 again and again and write down each remainder. To convert 202:

| Division | Quotient | Remainder |
|:--|--:|:--|
| 202 ÷ 2 | 101 | 0 = $b_0$ |
| 101 ÷ 2 | 50 | 1 = $b_1$ |
| 50 ÷ 2 | 25 | 0 = $b_2$ |
| 25 ÷ 2 | 12 | 1 = $b_3$ |
| 12 ÷ 2 | 6 | 0 = $b_4$ |
| 6 ÷ 2 | 3 | 0 = $b_5$ |
| 3 ÷ 2 | 1 | 1 = $b_6$ |
| 1 ÷ 2 | 0 | 1 = $b_7$ |

The process stops when the quotient reaches 0. The first remainder is the LSB, so the result is read from the bottom up: 202 is 11001010, or 0xCA. As a check, $128 + 64 + 8 + 2 = 202$.

**Why it works.** Write $202 = 2 \cdot 101 + 0$. Every bit except $b_0$ has an even weight, so the remainder after dividing by 2 is exactly $b_0$. The quotient 101 holds the remaining bits, each moved one place to the right, so dividing it by 2 gives $b_1$ as the next remainder, and so on.

For small numbers there is a second method that many people find faster: subtract the largest power of two that fits, write a 1 in that position, and repeat with what is left. For 202 this takes 128, then 64, then 8, then 2, which gives the same four 1 bits.

## Fractions in binary {#binary-fractions}

The weights continue to the right of the binary point. Each weight is half the one to its left, so the first four places after the point have weights $\tfrac12, \tfrac14, \tfrac18$ and $\tfrac1{16}$. The pattern 0.1011 therefore has the value

$$
\begin{aligned}
\tfrac12 + \tfrac18 + \tfrac1{16} &= 0.5 + 0.125 + 0.0625\\
&= 0.6875 .
\end{aligned}
$$

Multiplying a binary number by 2 doubles every weight, which moves every bit one place to the left. Doubling 0.1011 gives 1.011, which is 1.375: the first bit after the point has crossed into the ones place. This gives the conversion method for fractions.

**Repeated doubling.** Multiply the fraction by 2. The digit to the left of the point is the next bit. Keep only the part after the point and repeat until the fraction becomes 0.

| Step | Fraction × 2 | Bit |
|:--|:--|:--|
| 1 | 0.6875 × 2 = 1.375 | 1 |
| 2 | 0.375 × 2 = 0.75 | 0 |
| 3 | 0.75 × 2 = 1.5 | 1 |
| 4 | 0.5 × 2 = 1.0 | 1 |

Reading the bits from the top down, 0.6875 is exactly 0.1011. The bits come out in the opposite order to the division method, because each doubling pulls out the bit nearest the point first.

Now convert 0.1. Doubling gives 0.2, 0.4 and 0.8, so the first three bits are 0. Then $0.8 \times 2 = 1.6$ gives a 1, and $0.6 \times 2 = 1.2$ gives another 1. The fraction left is 0.2, which already appeared at the first step, so from here the same steps repeat for ever:

$$
0.1 = 0.0\,0011\,0011\,0011\ldots_2
$$

A whole number always converts exactly, but a fraction may not. A fraction ends in binary exactly when, in lowest terms, its denominator is a power of 2. The fraction $0.6875 = 11/16$ ends; $0.1 = 1/10$ has the factor 5 in its denominator and does not.

<ArkitekReplay input="verify/arkitek/fraction-0-1.json" label="Replay the conversion of 0.1 in Arkitek" />

The program below runs the doubling method. It keeps the fraction exactly as an integer numerator over a denominator, so no floating-point rounding can creep in. Doubling the numerator doubles the fraction, `num / den` is the whole part (0 or 1), and `num % den` is the part after the point.

```c title="frac.c"
#include <stdio.h>

/* num/den, less than 1, in binary */
static void frac_bits(unsigned num,
                      unsigned den)
{
    printf("%u/%u = 0.", num, den);
    for (int i = 0; i < 20 && num; i++) {
        num *= 2;
        putchar('0' + num / den);
        num %= den;
    }
    puts(num ? "..." : "");
}

int main(void)
{
    frac_bits(11, 16);   /* 0.6875 */
    frac_bits(3, 8);     /* 0.375  */
    frac_bits(1, 10);    /* 0.1    */
    frac_bits(1, 5);     /* 0.2    */
    return 0;
}
```

```text output-of="frac.c"
11/16 = 0.1011
3/8 = 0.011
1/10 = 0.00011001100110011001...
1/5 = 0.00110011001100110011...
```

The program stops after 20 bits and prints `...` when the fraction has not reached 0. Any fixed number of bits must cut 0.1 off somewhere, so a computer can only store a nearby value. That is the root of the well-known surprise that `0.1 + 0.2 == 0.3` is false for C doubles, which [Know your floats better](/know-your-floats-better) explains and [Floating-point arithmetic](/floating-point-arithmetic#grs-rule) takes into hardware, rounding included.

**Problem.** Write 12.375 in binary and in hexadecimal.

> [!SOLUTION] Show solution
>
> 1. Convert the whole part by division or by powers of two: $12 = 8 + 4$, so 12 is 1100.
>
> 2. Convert the fraction by doubling:
>
>    $$
>    \begin{aligned}
>    0.375 \times 2 &= 0.75 &&\to 0\\
>    0.75 \times 2 &= 1.5 &&\to 1\\
>    0.5 \times 2 &= 1.0 &&\to 1
>    \end{aligned}
>    $$
>
>    so 0.375 is 0.011.
>
> 3. Join the parts: 12.375 is 1100.011 in binary.
>
> 4. For hex, group by four outward from the point, padding on the outside: 1100 . 0110, which is 0xC.6. As a check, $12 + 6/16 = 12.375$.

> [!ARKITEK] Practice in Arkitek
> - [Positional notation](arkitek:topic/num-positional) evaluates a digit string in any base, weight by weight.
> - [Binary, octal and hexadecimal by grouping](arkitek:topic/num-regroup) regroups bits, including a binary point.
> - [Fractions: why 0.1 never ends in binary](arkitek:topic/num-frac) runs repeated doubling on fractions you choose.
> - [A repeating binary fraction](arkitek:exercise/num5-x-frac-06) asks for the repeating block and checks it.

<Quiz id="q2" />

## Three ways to write a negative number {#signed-representations}

Unsigned numbers cannot be negative, yet programs need $-6$ as often as $6$. All three classic schemes keep the positive numbers as they are and use the leftmost bit as a sign: 0 for a positive number and 1 for a negative one. They differ in what the remaining bits mean. The examples use 4 bits, where $+6$ is 0110.

### Sign and magnitude {#sign-magnitude}

The most natural idea is to set the sign bit and leave the other bits as the **magnitude**, the value without its sign. Then $-6$ is 1110: sign 1, magnitude 110, which is 6.

This scheme has two patterns for zero: 0000 is $+0$ and 1000 is $-0$, so one of the 16 patterns is wasted. It is also awkward for hardware. An **adder** is the circuit that adds two bit patterns, and to add $+6$ and $-2$ in sign and magnitude it would have to compare the magnitudes, subtract the smaller from the larger and choose the sign of the result, which is how people do it on paper.

### Ones' complement {#ones-complement}

In ones' complement, $-x$ is formed by flipping every bit of $x$: each 0 becomes 1 and each 1 becomes 0. Flipping 0110 gives 1001, so $-6$ is 1001.

Flipping all $n$ bits is the same as subtracting from the all-ones pattern, $2^n - 1$:

$$
\begin{aligned}
1111 - 0110 &= 1001\\
15 - 6 &= 9 .
\end{aligned}
$$

Flipping 1001 again gives back 0110, so the same operation negates in both directions. Zero still has two patterns, though: 0000 is $+0$, and its complement 1111 is $-0$.

### Adding 1 in binary {#adding-one}

The third scheme needs one addition, so here is how adding 1 works. In each column, $0 + 1 = 1$, and $1 + 1 = 2$, which is 10 in binary: the column gets 0 and a **carry** of 1 moves into the next column.

- $1001 + 1$: in bit 0, $1 + 1$ gives 0 and a carry. In bit 1, $0 + 1 = 1$ with no further carry. Bits 2 and 3 are copied, so the result is 1010.
- $1111 + 1$: every column produces a carry, which runs through all four bits, and the result is the 5-bit pattern 10000.

A 4-bit register has room for only four bits, so the fifth bit, the **carry out**, is dropped and 0000 remains. Binary addition in general is the subject of [the next chapter](/signed-number-arithmetic#binary-addition).

### Two's complement {#twos-complement}

In **two's complement**, $-x$ is stored as $2^n - x$. With 4 bits, $2^4 = 16$, and $16 - 6 = 10$, which is 1010. So $-6$ is 1010.

By hand it is easier to flip the bits and then add 1, because $2^n - x = (2^n - 1 - x) + 1$. In words, the two's complement is the ones' complement plus 1:

$$
\begin{aligned}
0110 &\xrightarrow{\text{flip}} 1001\\
&\xrightarrow{+1} 1010 .
\end{aligned}
$$

It works in both directions: flipping 1010 gives 0101, and adding 1 gives 0110, which is $+6$ again.

Zero now has only one pattern. Flipping 0000 gives 1111, adding 1 gives 10000, and the carry out is dropped, leaving 0000. The pattern that the other schemes spend on $-0$ (1000 in sign and magnitude, 1111 in ones' complement) is no longer needed. Every negative pattern stands for one less than in ones' complement, so 1000 stands for $-8$. The 4-bit range is therefore $-8$ to $+7$.

> [!TIP]
> A faster way to negate by hand: copy the bits from the right up to and including the first 1, then flip every bit to its left. For 0110 the copied part is 10 and the flipped part is 10, giving 1010. This is the flip-and-add-1 rule with the carry already worked out.

### The 4-bit patterns in each scheme {#four-bit-table}

The patterns 0000 to 0111 mean 0 to $+7$ in all three schemes. The table lists the other eight patterns, those with the sign bit set, in sign and magnitude (SM), ones' complement and two's complement.

| Bits | SM | Ones' | Two's |
|:--|--:|--:|--:|
| 1000 | −0 | −7 | −8 |
| 1001 | −1 | −6 | −7 |
| 1010 | −2 | −5 | −6 |
| 1011 | −3 | −4 | −5 |
| 1100 | −4 | −3 | −4 |
| 1101 | −5 | −2 | −3 |
| 1110 | −6 | −1 | −2 |
| 1111 | −7 | −0 | −1 |

In sign and magnitude the negative values run from $-0$ at 1000 down to $-7$ at 1111; in ones' complement they run the other way, from $-7$ at 1000 up to $-0$ at 1111. Two's complement is the ones' complement column shifted down by one, so its 1000 reaches $-8$ and its 1111 is $-1$. Only two's complement gives all 16 patterns different values.

<Quiz id="q3" />

## Two's complement with 8 bits {#eight-bit-twos}

**Example.** Write $-74$ as an 8-bit two's complement number, in binary and in hex.

1. Write $+74$ in all 8 bits: $74 = 64 + 8 + 2$, which is 01001010.
2. Flip every bit: 10110101.
3. Add 1. The last bit is 1, so the carry moves one place left: 10110110.
4. In hex, 1011 is B and 0110 is 6, so $-74$ is 0xB6.

As a check, $2^8 - 74 = 256 - 74 = 182$, and 182 is the pattern 10110110 from Figure 1.

> [!WARNING] Write all n bits before you flip
> A common mistake is to write 74 in the 7 bits it needs, 1001010, and flip those. That gives 0110101, plus 1 gives 0110110, and padding to 8 bits leaves the sign bit 0, so the result reads as $+54$. The leading zeros of a positive number are part of the pattern, and flipping them is what produces the 1s of the sign.

**Problem.** Write $-20$ in 8-bit ones' complement and in 8-bit two's complement. Give both in binary and in hex.

> [!SOLUTION] Show solution
>
> 1. $+20 = 16 + 4$, which in 8 bits is 00010100.
>
> 2. Flip every bit for ones' complement: 11101011, which is 0xEB.
>
> 3. Add 1 for two's complement: 11101100, which is 0xEC.
>
> 4. Check the two's complement result with $2^8 - 20$:
>
>    $$
>    \begin{aligned}
>    256 - 20 &= 236\\
>    &= 128 + 64 + 32 + 8 + 4 ,
>    \end{aligned}
>    $$
>
>    which is 11101100.

### Reading a signed pattern {#reading-signed}

The reverse question is what value a pattern such as 10110110 has as a two's complement number. The rule is short: in two's complement the MSB has weight $-2^{n-1}$, and every other bit keeps its usual weight. For 8 bits the MSB weight is $-128$, as in the bottom row of Figure 1:

$$
\begin{aligned}
V &= -128 + 32 + 16 + 4 + 2\\
  &= -74 .
\end{aligned}
$$

That matches the conversion above. The negative weight comes straight from the definition. The value $-74$ was stored as the unsigned number $256 - 74 = 182$, so a pattern with its MSB set means its unsigned value minus $2^n$. Read as unsigned, the MSB contributes $+128$, and subtracting 256 turns that into $128 - 256 = -128$. In general, for an $n$-bit pattern,

$$
\begin{aligned}
V(B) = &-b_{n-1}\, 2^{n-1}\\
&+ \sum_{i=0}^{n-2} b_i\, 2^i .
\end{aligned}
$$

The bits themselves do not say whether they mean 182 or $-74$. The same byte is $-54$ in sign and magnitude and $-73$ in ones' complement. A register holds only the pattern; the instruction that uses it decides how to read it, for example an unsigned or a signed comparison. The same holds in C, where the declared type of a variable decides.

<ArkitekReplay input="verify/arkitek/byte-b6-five-ways.json" label="Read 10110110 every way in Arkitek" />

**Problem.** What are the unsigned and the two's complement values of the 8-bit pattern 0x9C?

> [!SOLUTION] Show solution
>
> 1. Expand the hex digits: 9 is 1001 and C is 1100, so the pattern is 10011100.
>
> 2. Unsigned: $128 + 16 + 8 + 4 = 156$.
>
> 3. The MSB is 1, so the two's complement value is the unsigned value minus $2^8$:
>
>    $$
>    156 - 256 = -100 .
>    $$
>
> 4. Check with the negative MSB weight: $-128 + 16 + 8 + 4 = -100$.

> [!DEEPER] Going deeper: why flipping and adding 1 negates
>
> Adding a pattern $x$ to its flipped pattern $\bar{x}$ produces no carries and gives all ones, which is $2^n - 1$. So $\bar{x} = 2^n - 1 - x$, and
>
> $$
> \begin{aligned}
> \bar{x} + 1 &= 2^n - x\\
> &\equiv -x \pmod{2^n} .
> \end{aligned}
> $$
>
> Two identities follow that interviewers like to ask about. In C on any two's complement machine, `-x == ~x + 1` and `~x == -x - 1` for every `int` except `INT_MIN`, whose negation overflows. For example, flipping 74 gives 10110101, which reads as $-75$. The first identity is also how hardware subtracts: $a - b$ is computed as $a + \bar{b} + 1$, using the adder's carry-in for the $+1$, as [Computer arithmetic I](/computer-arithmetic-from-fast-adders-to-floating-point#add-sub-unit) shows.

## Ranges for n bits {#ranges}

Each scheme gives $n$ bits a different range:

| Scheme | Range with $n$ bits |
|:--|:--|
| Unsigned | $0$ to $2^n - 1$ |
| Sign and magnitude | $-(2^{n-1} - 1)$ to $2^{n-1} - 1$ |
| Ones' complement | $-(2^{n-1} - 1)$ to $2^{n-1} - 1$ |
| Two's complement | $-2^{n-1}$ to $2^{n-1} - 1$ |

For common widths $n$, the table gives the largest unsigned value and the two's complement limits; sign and magnitude and ones' complement reach the two's complement range without its most negative value.

| $n$ | Unsigned | Min | Max |
|--:|--:|--:|--:|
| 4 | 15 | −8 | 7 |
| 8 | 255 | −128 | 127 |
| 16 | 65535 | −32768 | 32767 |

With 32 bits, unsigned values reach 4294967295, about 4.29 billion, and two's complement covers −2147483648 to 2147483647, about $\pm 2.1$ billion.

The two's complement range is not symmetric: it has one more negative value than positive. With 8 bits, $-128$ exists but $+128$ does not. Negating $-128$ shows what happens. Flipping 10000000 gives 01111111, and adding 1 gives 10000000 again, so the negation of $-128$ is $-128$. The true answer, $+128$, does not fit in 8 bits; this is an **overflow**, which [the next chapter](/signed-number-arithmetic#overflow) treats in general.

> [!DEEPER] Going deeper: the most negative number in C and Java
>
> The asymmetry turns into real bugs.
>
> - In C, `-INT_MIN` and `abs(INT_MIN)` overflow `int`, and signed overflow is undefined behaviour, so the compiler may assume it never happens. In Java, where overflow wraps, `Math.abs(Integer.MIN_VALUE)` returns a negative number.
> - The header `<limits.h>` usually defines `INT_MIN` as `(-INT_MAX - 1)`. The literal `-2147483648` is the unary minus applied to `2147483648`, and that constant does not fit in a 32-bit `int`, so it gets a wider type.
> - The same edge case is why some code rejects $-2^{31}$ before negating, and why an absolute-value function that returns `int` cannot be correct for every input.

<Quiz id="q4" />

## The mod 2ⁿ wheel {#mod-circle}

Why do computers use two's complement? The answer is easiest to see when the $2^n$ patterns are arranged on a circle, as in Figure 3. Outside the circle the sixteen 4-bit patterns go round in counting order. One step clockwise adds 1, and after 1111 comes 0000 again, because the carry out of $1111 + 1$ is dropped. Inside the circle each pattern is read as two's complement: 0 to $+7$ down the right side and $-8$ to $-1$ up the left side.

![A circle with the sixteen 4-bit patterns outside it in clockwise order, 0000 at the top, and their two's complement values inside it. A green arrow starts at 0101 (plus 5) and runs 14 steps clockwise, the unsigned value of 1110, ending at 0011 (plus 3). A blue tick at the top marks the wrap from 1111 to 0000, and a red tick at the bottom marks the seam between 0111 (plus 7) and 1000 (minus 8).](figures/mod16-wheel.svg)

*Figure 3. The 4-bit patterns on a mod 16 wheel. Adding is walking clockwise, and the dropped carry is the wrap from 1111 to 0000. The green arrow's 14 steps end where 2 steps back would, so this sum does not overflow.*

Now add $+5$ and $-2$. Start at 0101. The pattern of $-2$ is 1110, which as an unsigned number is 14, so walk 14 steps clockwise. The walk passes 1111, wraps to 0000 and stops at 0011, which is $+3$, the correct answer.

In numbers, the adder computed $5 + 14 = 19$ and kept 4 bits. Keeping 4 bits is the same as taking the remainder after dividing by 16, written $19 \bmod 16 = 3$. Walking 14 steps forward on a circle of 16 lands on the same spot as walking 2 steps back, and that is why adding the pattern of $-2$ subtracts 2.

**The precise statement.** The $n$-bit two's complement pattern of $x$ is the unsigned number $x \bmod 2^n$. An $n$-bit adder computes $(a + b) \bmod 2^n$, and since

$$
\begin{aligned}
&\bigl((x \bmod 2^n) + (y \bmod 2^n)\bigr) \bmod 2^n\\
&\quad= (x + y) \bmod 2^n ,
\end{aligned}
$$

the sum pattern is always the pattern of $x + y$. When $x + y$ lies inside the range, that pattern reads back as the true sum. The same adder therefore serves unsigned and signed numbers without knowing which it is adding. To add $y$, walk $y$ steps clockwise if $y$ is positive, or $|y|$ steps anticlockwise if $y$ is negative. The result overflows exactly when that walk crosses the **seam** between 0111 and 1000 in Figure 3, which is the overflow of the [next chapter](/signed-number-arithmetic#overflow). The green arrow's 14 clockwise steps are the same move as 2 steps back, which never reach the seam.

### One adder for all three schemes? {#comparing-adders}

Put $+5$ and $-2$ through the same plain 4-bit adder in each scheme. The program below plays the adder: it adds two patterns, keeps four sum bits and reports the carry out.

```c title="add4.c"
#include <stdio.h>

static void bits4(unsigned x)
{
    for (int i = 3; i >= 0; i--)
        putchar('0' + ((x >> i) & 1));
}

static void add4(unsigned a, unsigned b)
{
    unsigned s = a + b;
    bits4(a); printf(" + "); bits4(b);
    printf(" = carry %u, sum ", s >> 4);
    bits4(s & 0xF);
    putchar('\n');
}

int main(void)
{
    add4(0x5, 0xA);  /* sign-magnitude */
    add4(0x5, 0xD);  /* ones' compl.   */
    add4(0x2, 0x1);  /* end-around     */
    add4(0x5, 0xE);  /* two's compl.   */
    return 0;
}
```

```text output-of="add4.c"
0101 + 1010 = carry 0, sum 1111
0101 + 1101 = carry 1, sum 0010
0010 + 0001 = carry 0, sum 0011
0101 + 1110 = carry 1, sum 0011
```

- **Sign and magnitude.** $-2$ is 1010, and the sum 1111 reads as $-7$. The plain adder is wrong; this scheme needs the separate compare-and-subtract circuit described earlier.
- **Ones' complement.** $-2$ is 1101. The adder gives a carry and 0010, which is $+2$, also wrong. The fix is an **end-around carry**: add the carry out back in at the right, $0010 + 1 = 0011$, which is $+3$. That works, but it costs a second pass through the adder.
- **Two's complement.** $-2$ is 1110. The adder gives a carry and 0011; dropping the carry leaves $+3$, correct the first time.

Two's complement has a single zero, uses the same adder for unsigned and signed numbers, and needs no correction step. That is why every processor in current use stores signed integers in two's complement. The 2023 revision of the C standard finally requires it as well.

> [!DEEPER] Going deeper: where the other schemes survive
>
> - **Sign and magnitude** is how floating-point numbers store their sign: an IEEE 754 float has a sign bit and a separate magnitude, so it has both $+0.0$ and $-0.0$. See [Know your floats better](/know-your-floats-better).
> - **Ones' complement arithmetic** is used by the Internet checksum of IPv4, TCP and UDP, a 16-bit ones' complement sum with end-around carry. One reason is that the end-around carry makes the sum independent of byte order.
> - A fifth scheme, **biased** or excess-$K$, stores $x$ as $x + K$. With $K = 127$ the byte 10110110 means $182 - 127 = 55$. Float exponents use it, so that comparing exponents is an unsigned comparison.

<Quiz id="q5" />

> [!ARKITEK] Practice in Arkitek
> - [One wheel, five representations](arkitek:topic/num-wheel) draws this wheel for each scheme and any width.
> - [Negating in two's complement](arkitek:topic/num-twos) walks through flip-and-add-1 for any value and width.
> - [−5 in four bits](arkitek:exercise/num5-x-repr-minus5) asks for $-5$ in each scheme.
> - [One byte, four readings](arkitek:exercise/num5-x-repr-f6) reads a single byte in four ways.

## Sign extension and zero extension {#extension}

A value often has to move into a wider container, for example a byte loaded into a 32-bit register or a 12-bit constant from an instruction added to a 32-bit register. The value must stay the same.

For two's complement the rule is **sign extension**: copy the sign bit into every new bit on the left.

- $+5$ is 0101 in 4 bits. Its sign bit is 0, so in 8 bits it is 00000101.
- $-3$ is 1101 in 4 bits. Its sign bit is 1, so four 1s are added: 11111101.

As a check, $-128 + 64 + 32 + 16 + 8 + 4 + 1 = -3$, so the value is unchanged. Padding with zeros instead gives 00001101, which is 13: the sign has been lost.

![Three rows. Plus 5, 0101, becomes 00000101 with the four new bits copying the sign bit 0, and equals plus 5. Minus 3, 1101, becomes 11111101 with the four new bits copying the sign bit 1, and equals minus 3. Minus 3 padded with zeros becomes 00001101, which equals 13, marked wrong.](figures/sign-extension.svg)

*Figure 4. Sign extension copies the sign bit into the new positions. Padding a negative number with zeros changes its value.*

**Why it works.** On the mod 16 wheel, $-1$, $-2$ and $-3$ are 1111, 1110 and 1101. On the mod 256 wheel they are 11111111, 11111110 and 11111101: the same patterns with 1s in front. With the negative MSB weight it takes one line. Extending a negative $n$-bit number by one bit puts a new 1 of weight $-2^n$ on the left, and the old MSB changes its weight from $-2^{n-1}$ to $+2^{n-1}$. Together they contribute

$$
-2^n + 2^{n-1} = -2^{n-1} ,
$$

exactly what the old MSB contributed before. Repeating the step extends to any width.

An unsigned number is widened with **zero extension**, zeros on the left. The unsigned 1101, which is 13, becomes 00001101, still 13. The same four bits therefore widen in two different ways, and again the hardware needs to be told which reading is meant.

The reverse operation, **truncation**, keeps only the low bits. It keeps the value whenever the value fits in the narrower width, which for two's complement means that every dropped bit equals the new sign bit. The 16-bit pattern 0xFF9C truncated to 8 bits is 0x9C, still $-100$; the number 300, which is 0x012C, truncated to 8 bits becomes 0x2C, which is 44.

**Example.** Sign-extend the 8-bit pattern 0x9C to 16 bits. Its MSB is 1, so eight 1s go on the left, giving 0xFF9C, which is still $-100$. Zero-extending it instead gives 0x009C, which is 156.

<ArkitekReplay input="verify/arkitek/extend-9c.json" label="Extend 0x9C to 16 bits in Arkitek" />

> [!DEEPER] Going deeper: extension in RISC-V and MIPS
>
> Instruction sets build both kinds of extension into their loads. In RISC-V, `lb` loads a byte and sign-extends it, and `lbu` loads it and zero-extends it; `lh`/`lhu` do the same for 16-bit halfwords, and on 64-bit RISC-V `lw`/`lwu` for words. The program below loads the byte 0x80 both ways and prints the two registers.
>
> ```asm title="lb-lbu.s"
>         .data
> b:      .byte 0x80
>         .text
> main:   la    t0, b
>         lb    a0, 0(t0)   # sign-extends
>         li    a7, 1       # print a0
>         ecall
>         li    a0, 32
>         li    a7, 11      # print a space
>         ecall
>         lbu   a0, 0(t0)   # zero-extends
>         li    a7, 1       # print a0
>         ecall
>         li    a0, 0
>         ret
> ```
>
> It prints `-128 128`. On a 32-bit machine `lb` leaves 0xFFFFFF80 in the register.
>
> Constants inside instructions are extended too. Every RISC-V immediate is sign-extended, including those of `andi`, `ori` and `xori`, so a 12-bit immediate covers $-2048$ to $2047$. MIPS, the other instruction set this series compares against, has 16-bit immediates and is less uniform: `addi` and `slti` sign-extend theirs, while `andi`, `ori` and `xori` zero-extend. x86 has separate `movsx` and `movzx` instructions. The chapters on [the instruction set architecture](/demystifying-instruction-set-architecture#load-store) and [instruction encoding](/mips-instruction-set-architecture#constants) use these rules.

<ArkitekReplay input="verify/arkitek/lb-lbu.json" label="Run the two RISC-V loads in Arkitek" />

<Quiz id="q6" />

<Quiz id="q7" />

> [!ARKITEK] Practice in Arkitek
> - [Sign and zero extension, and RISC-V's W instructions](arkitek:topic/num-extend) extends a byte, a halfword and a word.
> - [Making numbers wider](arkitek:lesson/num5-extend) is a short lesson on both kinds of extension.

## Checking the bits in C {#bits-in-c}

Everything so far can be checked on a real machine. The program below stores six 8-bit signed values in `signed char` variables and prints the bits of each one.

```c title="nrpatterns.c"
#include <stdio.h>

static void bits8(unsigned b, char *s)
{
    for (int i = 7; i >= 0; i--)
        *s++ = ((b >> i) & 1) ? '1' : '0';
    *s = '\0';
}

int main(void)
{
    signed char v[] = {6, -6, -74,
                       -1, 127, -128};
    char s[9];

    puts("signed  bits      hex"
         "  as unsigned");
    for (int i = 0; i < 6; i++) {
        unsigned char u = v[i];
        bits8(u, s);
        printf("%6d  %s  %02x   %3u\n",
               v[i], s, u, u);
    }
    return 0;
}
```

Assigning the value to an `unsigned char` does not change the bits. The C standard defines conversion to an unsigned type as reduction modulo $2^n$, which on a two's complement machine leaves the pattern as it is; only the way C reads it changes. The function `bits8` takes one bit at a time. Suppose `b` holds the pattern of $-74$, 10110110 (182 as an unsigned number).

- For `i = 7`, `b >> 7` moves every bit 7 places right, so bit 7 lands in bit 0 and zeros fill in from the left: 00000001. The mask `& 1` clears every bit except bit 0, the result is 1, and the first character is `'1'`.
- For `i = 6`, `b >> 6` gives 00000010. Its bit 0 is 0, so the next character is `'0'`.
- The loop runs down to `i = 0`, where no shift happens and bit 0 itself is tested. After eight rounds the string is 10110110.

`bits8` works on an unsigned value on purpose. Right-shifting a negative signed value is implementation-defined in C, so an unsigned operand keeps the code fully defined and portable. This loop would print the same bits either way: most compilers copy the sign bit in from the left (an arithmetic shift), but the copies fill only the top bits, and `& 1` looks at bit 0 alone. The copies matter when the shifted value is used without the mask, or in a loop that shifts the value itself, such as `while (x) { ...; x >>= 1; }`, which never ends for a negative `x` because the sign bit keeps being copied in. Shifts and masks are covered in [Truth, logic and bits](/are-you-logical).

```text output-of="nrpatterns.c"
signed  bits      hex  as unsigned
     6  00000110  06     6
    -6  11111010  fa   250
   -74  10110110  b6   182
    -1  11111111  ff   255
   127  01111111  7f   127
  -128  10000000  80   128
```

Every line matches the hand calculations. $-6$ is 11111010, 0xFA, which read as unsigned is $250 = 256 - 6$. $-74$ is 0xB6, unsigned 182. $-1$ is all ones, $-128$ is a 1 followed by seven 0s, and $+127$ is a 0 followed by seven 1s. The machine stores `signed char` in two's complement.

C also performs sign and zero extension on its own. When a `signed char` is assigned to an `int`, the compiler emits a sign-extending load or move; for an `unsigned char` it zero-extends.

> [!REALRUN] On a real machine
> Compiled with gcc on an x86-64 Linux machine, where `int` is 32 bits:
>
> ```c title="nrsignext.c"
> #include <stdio.h>
> #include <limits.h>
>
> int main(void)
> {
>     signed char s = -3;   /* 11111101 */
>     unsigned char u = 0xfd; /* same */
>     int a = s;            /* sign-extend */
>     int b = u;            /* zero-extend */
>
>     printf("8 bits: s = %d, u = %u\n",
>            s, u);
>     printf("a = s: %4d  bits %08x\n",
>            a, (unsigned)a);
>     printf("b = u: %4d  bits %08x\n",
>            b, (unsigned)b);
>     printf("int: %d to %d\n",
>            INT_MIN, INT_MAX);
>     printf("unsigned int: 0 to %u\n",
>            UINT_MAX);
>     return 0;
> }
> ```
>
> ```text output-of="nrsignext.c"
> 8 bits: s = -3, u = 253
> a = s:   -3  bits fffffffd
> b = u:  253  bits 000000fd
> int: -2147483648 to 2147483647
> unsigned int: 0 to 4294967295
> ```
>
> The same 8 bits, 0xFD, become 0xFFFFFFFD (still $-3$) when they come from the signed variable and 0x000000FD (253) when they come from the unsigned one. The last two lines are the 32-bit ranges from the section on ranges.

> [!DEEPER] Going deeper: conversions that surprise people in C
>
> - `signed char c = -1; unsigned int x = c;` sets `x` to 4294967295 on a machine with 32-bit `int`. Conversion to an unsigned type adds or subtracts $2^{32}$ until the value fits, and for a negative byte the result has the same bits as its sign extension.
> - Converting an out-of-range value to a signed type, such as `(signed char)200`, is implementation-defined. Even with two's complement required, the C standard leaves this conversion to the implementation; gcc and clang wrap modulo $2^n$, giving $-56$.
> - In `-1 < 0u` the `-1` is converted to `unsigned int`, so the comparison is false. The rules for mixed signed and unsigned operands are in [Conversions](/type-promotion-in-c), and the sizes of C's integer types in [Types in C](/types-in-c).

<Quiz id="q8" />

**A last exercise.** Without a calculator, find the 16-bit two's complement pattern of $-1000$ in hex, then sign-extend it to 32 bits.

> [!SOLUTION] Show solution
>
> 1. Write $+1000$ in hex. $1000 = 3 \cdot 256 + 232$ and $232 = 14 \cdot 16 + 8$, so $1000$ is 0x03E8, or 0000 0011 1110 1000.
>
> 2. Flip every bit: 1111 1100 0001 0111, which is 0xFC17.
>
> 3. Add 1: 0xFC18. As a check, $2^{16} - 1000 = 64536$, and
>
>    $$
>    \begin{aligned}
>    \text{0xFC18} &= 15 \cdot 4096 + 12 \cdot 256\\
>    &\quad + 1 \cdot 16 + 8\\
>    &= 64536 .
>    \end{aligned}
>    $$
>
> 4. The MSB is 1, so sign extension to 32 bits adds sixteen 1s, four F digits: 0xFFFFFC18.

The next chapter, [Arithmetic on signed numbers](/signed-number-arithmetic), adds and subtracts these patterns, shows when the result crosses the seam of the wheel and how hardware detects it, and then turns to characters and a first look at numbers with a fractional part.

## Sources {#sources}

- C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th edition, McGraw-Hill, 2012: Section 1.4 for the three signed representations, the 4-bit table (Figure 1.3) and the mod 16 wheel (Figure 1.5), and Section 9.8 for decimal-to-binary conversion.
- A. Waterman and K. Asanović (editors), *The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA*, RISC-V International, for `lb`, `lbu` and the sign extension of immediates.
- R. Braden, D. Borman and C. Partridge, "Computing the Internet Checksum", RFC 1071, 1988, for the ones' complement checksum.
