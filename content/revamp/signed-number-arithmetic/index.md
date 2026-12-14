---
title: "Arithmetic on Signed Numbers, Characters and a First Look at Floats"
slug: "signed-number-arithmetic"
date: "2026-12-13"
updated: "2026-12-13"
description: "How one binary adder adds and subtracts two's complement numbers, how to tell when a result has overflowed, and how the same bits also hold fixed-point fractions, floating-point numbers and text in ASCII and UTF-8."
tags: [computer-architecture, twos-complement, overflow, fixed-point, floating-point, ascii, unicode, utf-8]
series: "coa"
series_order: 5
teaches: [twos-complement-add-subtract, overflow-rule, overflow-in-subtraction, ascii, unicode-utf8, fixed-point-limits]
mentions: [unsigned-overflow, carry-out, ones-complement-end-around-carry, overflow-from-carries, condition-flags, signed-overflow-in-c, mips-add-vs-addu, risc-v-overflow-check, q-format, saturating-arithmetic, scientific-notation, ieee754-layout, biased-exponent, normalized-significand, hidden-bit, bcd, code-point, utf8-continuation-bytes, overlong-encoding, utf16-surrogates]
prerequisites: [numbers-in-a-computer]
merged_from: []
---

The [previous chapter](/numbers-in-a-computer) showed how a row of bits can stand for an unsigned number, a sign-and-magnitude number, a ones' complement number or a two's complement number. This chapter asks what the hardware does with those patterns. One adder circuit turns out to add and subtract two's complement numbers with no special cases, and a short test on the sign bits tells when its answer is wrong because the true result does not fit. The same bits can also be read as fractions, as floating-point numbers and as characters of text, and the second half of the chapter shows how.

**Prerequisites:** [Numbers in a computer](/numbers-in-a-computer) for binary and hex, the two's complement representation, the range of $n$ bits and the mod-$2^n$ circle.

## Adding bits column by column {#binary-addition}

Binary addition works like decimal addition on paper, with a smaller table. In one column, $1 + 1 = 2$, which is $10$ in binary, so the column's sum bit is 0 and a carry of 1 goes to the next column. A column can receive a carry from its right neighbour, so it adds three bits, and the largest column total is $1 + 1 + 1 = 3 = 11_2$: sum bit 1, carry 1.

Here are $1011_2 = 11$ and $0110_2 = 6$ added as 4-bit unsigned numbers, right to left. The carry out of each column becomes the carry into the next.

$$
\begin{array}{r|cccc}
\text{bit} & 3 & 2 & 1 & 0\\ \hline
\text{carry in} & 1 & 1 & 0 & 0\\
x & 1 & 0 & 1 & 1\\
y & 0 & 1 & 1 & 0\\ \hline
\text{sum} & 0 & 0 & 0 & 1\\
\text{carry out} & 1 & 1 & 1 & 0
\end{array}
$$

The true sum is $11 + 6 = 17$, which needs 5 bits. The 4-bit result keeps only $0001$, which is 1, and the fifth bit leaves as the **carry out** of bit 3. For unsigned numbers this carry out is exactly the overflow signal: it is 1 when the true sum exceeds 15 and 0 otherwise.

## Two's complement addition {#twos-complement-addition}

Two's complement is the representation every current processor uses for signed integers, and the reason is that its addition needs no special cases.

**On the circle.** Figure 1 is the mod-16 circle from [the previous chapter](/numbers-in-a-computer#mod-circle). The 16 patterns of 4 bits sit around the outside, and their two's complement values, from $-8$ to $+7$, are written inside. Adding a pattern whose unsigned value is $b$ means walking $b$ steps clockwise. After $1111$ comes $0000$ again.

To add $+5$ and $-2$, start at $0101$. The pattern of $-2$ is $1110$, which is 14 as an unsigned number, so walk 14 steps clockwise. The walk ends at $0011$, which is $+3$, the correct answer. On the way it passed from $1111$ to $0000$; that step is the carry out, and the result simply ignores it.

![A circle with the sixteen 4-bit patterns around the outside, 0000 at the top and increasing clockwise, and their two's complement values inside, 0 to +7 down the right side and −8 to −1 up the left. A blue arc starts at 0101 (+5) and runs 14 steps clockwise to 0011 (+3). An orange dashed line between 1111 and 0000 is labelled as the unsigned wrap, where the carry out happens. A red dashed line between 0111 and 1000 is labelled as signed overflow.](figures/mod16-circle.svg)

*Figure 1. Adding 1110 means 14 steps clockwise. Crossing the orange seam produces a carry out; crossing the red seam means the signed result has overflowed.*

**In bits.** The same sum done column by column:

$$
\begin{aligned}
&\phantom{+}\ 0101 \quad (+5)\\
&+\ 1110 \quad (-2)\\
&= 1\,0011
\end{aligned}
$$

The carries into bits 1, 2 and 3 are 0, 0 and 1, and the carry out of bit 3 is 1. Dropping it leaves $0011 = +3$. A second example, $(-2) + (-5)$, gives $1110 + 1011 = 1\,1001$; dropping the carry leaves $1001 = -7$, again correct.

> [!DEFINITION] The add rule
>
> To add two $n$-bit two's complement numbers, add their patterns as unsigned numbers and ignore the carry out of the sign bit. The $n$-bit result is correct whenever the true sum lies in the range of $n$ bits:
>
> $$
> -2^{n-1} \le x + y \le 2^{n-1} - 1 .
> $$

**Why it works.** The previous chapter stored a negative $x$ as the unsigned pattern $2^n + x$, so every pattern equals its value modulo $2^n$. An $n$-bit adder that drops the carry out computes the unsigned sum modulo $2^n$, so its result is congruent to $x + y$ modulo $2^n$. Each residue appears exactly once in the range $-2^{n-1}$ to $2^{n-1} - 1$, so when $x + y$ lies in that range, the result is $x + y$. The circuit never looks at signs at all, which is why the same adder serves signed and unsigned numbers.

<Quiz id="q1" />

## Subtraction with the same adder {#subtraction}

Subtraction reuses the adder. To compute $X - Y$, form the two's complement of $Y$ (invert every bit and add 1) and add it to $X$ with the add rule.

**Example 1: $(+3) - (+7)$.** Inverting $0111$ gives $1000$, and adding 1 gives $1001$, which is $-7$. Then $0011 + 1001 = 1100$, which is $-4$, and indeed $3 - 7 = -4$.

**Example 2: $(-2) - (-7)$.** Inverting $1001$ gives $0110$, and adding 1 gives $0111 = +7$. Then $1110 + 0111 = 1\,0101$; dropping the carry leaves $0101 = +5$, and $-2 - (-7) = 5$.

The hardware saves one more step. The "+1" of the two's complement does not need its own adder: the adder has a carry input into bit 0, and setting it to 1 adds the 1 at no cost. So subtraction is

$$
X - Y = X + \overline{Y} + 1,
$$

where $\overline{Y}$ is $Y$ with every bit inverted, as Figure 2 shows. This works because $Y + \overline{Y}$ is all ones, which is $2^n - 1$, so $\overline{Y} + 1 = 2^n - Y$, the pattern of $-Y$.

![X = 0011 (+3) enters a 4-bit adder directly. Y = 0111 (+7) first passes through a box that inverts every bit, so 1000 enters the adder's other input. A red arrow sets the adder's carry in c0 to 1. The adder's output is S = 1100 = −4, and its carry out of 0 is dropped.](figures/subtract-on-adder.svg)

*Figure 2. Subtraction on an adder: invert Y and set the carry in to 1. Here 3 − 7 gives 1100, which is −4.*

A processor therefore needs no separate subtractor, only a row of inverters that can be switched on, and one control bit that both switches them on and sets the carry in. The circuit, with one XOR gate per bit as the switchable inverter, is built in [Computer arithmetic: adders and subtraction](/computer-arithmetic-from-fast-adders-to-floating-point#add-sub-unit).

<Quiz id="q2" />

## Why the other representations lost {#other-representations}

The previous chapter added $+5$ and $-2$ on one plain adder in each of its three signed representations ([one adder for all three schemes](/numbers-in-a-computer#comparing-adders)), and only two's complement got the right answer on the first pass. **Sign and magnitude** must compare the magnitudes, subtract the smaller from the larger and attach the sign of the larger, which needs a comparator and a subtractor in addition to the adder. **Ones' complement** needs an **end-around carry**, the carry out of the sign bit added back into bit 0: a second addition, or extra carry logic, on every sum that produces a carry out. Both have two zeros, $0000$ and $1000$ in sign and magnitude and $0000$ and $1111$ in ones' complement, which every equality test must treat as equal.

**Two's complement** needs one plain addition, discards the carry and has a single zero. The textbook by Hamacher and his co-authors gives exactly this as the reason modern computers use it.

## Overflow in addition {#overflow}

Four bits hold the values $-8$ to $+7$. When the true result of an operation lies outside the range of the format, the stored result is wrong, and this is called **arithmetic overflow**.

Two examples show that the carry out cannot detect it.

- $(+5) + (+4)$: $0101 + 0100 = 0\,1001$. The result $1001$ is $-7$: two positive numbers gave a negative answer. The true sum is 9, larger than $+7$. The carry out is 0.
- $(-5) + (-7)$: $1011 + 1001 = 1\,0100$. The result $0100$ is $+4$. The true sum is $-12$, smaller than $-8$. The carry out is 1.

One overflow has carry out 0 and the other has carry out 1, while the correct sum $(+5) + (-2)$ above also had carry out 1. For signed numbers, the carry out says nothing about overflow. On the circle of Figure 1, a signed overflow is a walk across the red seam between $0111$ and $1000$, where the values jump from $+7$ to $-8$; the carry is the orange seam, which is a different place.

> [!THEOREM] Overflow rule for addition
>
> Adding two $n$-bit two's complement numbers overflows exactly when both operands have the same sign and the sum has the other sign.

The four sums so far, checked against the rule ($c_4$ is the carry out of bit 3 and $c_3$ the carry into it):

$$
\begin{array}{lccc}
\text{sum} & \text{result} & c_4\,c_3 & V\\ \hline
(+5)+(+4) & 1001 = -7 & 0\,1 & 1\\
(-5)+(-7) & 0100 = +4 & 1\,0 & 1\\
(+5)+(-2) & 0011 = +3 & 1\,1 & 0\\
(-2)+(-5) & 1001 = -7 & 1\,1 & 0
\end{array}
$$

**Operands of different signs never overflow.** If $x \ge 0$ and $y < 0$, then $y \le x + y < x$: the sum lies between the two operands, and both are in range, so the sum is too.

**The hardware form of the test.** The last column of the table shows a second test: overflow happens exactly when the carry into the sign bit differs from the carry out of it,

$$
V = c_n \oplus c_{n-1} .
$$

This needs one XOR gate and no look at the operands' signs, which is how ALUs compute their overflow flag. The box below proves that the two tests agree.

> [!DEEPER] Going deeper: why the carry test equals the sign rule
>
> Write $x_{n-1}$ and $y_{n-1}$ for the operands' sign bits and $c = c_{n-1}$ for the carry into the sign column. The sign column computes the sum bit $s_{n-1} = x_{n-1} \oplus y_{n-1} \oplus c$ and the carry out $c_n$, which is 1 when at least two of its three inputs are 1.
>
> 1. Both operands non-negative ($0, 0$): then $s_{n-1} = c$ and $c_n = 0$. The sum is wrongly negative exactly when $c = 1$, that is, when $c_n \ne c$.
> 2. Both negative ($1, 1$): then $s_{n-1} = c$ and $c_n = 1$. The sum is wrongly non-negative exactly when $c = 0$, again when $c_n \ne c$.
> 3. Different signs ($0, 1$ or $1, 0$): then $s_{n-1} = \overline{c}$ and $c_n = c$, so $c_n \oplus c = 0$, and no overflow is possible.
>
> **Flags.** Processors with condition flags record four bits after an addition: C (the carry out, which is unsigned overflow), V (the signed overflow $c_n \oplus c_{n-1}$), N (the sign bit of the result) and Z (all result bits zero). The adder does not know whether the program meant signed or unsigned numbers, so it sets both C and V, and the program's next instruction tests the one it needs. In 8 bits, $-1 + 1$ is $11111111 + 00000001 = 1\,00000000$, which sets C = 1, V = 0 and Z = 1: an unsigned overflow and a correct signed answer.
>
> After a subtraction, C differs between architectures. ARM, and the Arkitek workbench, set C to the adder's carry out, so C = 1 means "no borrow". x86 sets its carry flag to the borrow, which is the inverted carry out. A question that asks what C is after $3 - 8$ needs to say which convention it means.
>
> The carry rule gets its full treatment, together with the circuit that computes it, in [Computer arithmetic: adders, subtraction and overflow](/computer-arithmetic-from-fast-adders-to-floating-point#overflow).

<Quiz id="q3" />

## Overflow in subtraction {#overflow-in-subtraction}

For $X - Y$, the rule changes, because $Y$ enters negated.

> [!THEOREM] Overflow rule for subtraction
>
> $X - Y$ overflows exactly when $X$ and $Y$ have different signs and the result's sign differs from the sign of $X$.

The reasoning is the add rule applied to $X + (-Y)$: if $X$ and $Y$ have different signs, then $X$ and $-Y$ have the same sign, and an overflow shows as a result whose sign differs from theirs.

**Example: $(-7) - (+2)$.** The two's complement of $0010$ is $1110$, and $1001 + 1110 = 1\,0111$. The result $0111$ is $+7$, but the true answer is $-9$. $X$ is negative, $Y$ is positive and the result is positive, so the rule reports overflow.

**A trap: $(+3) - (-8)$.** Inverting $1000$ gives $0111$, and adding 1 gives $1000$ again: in 4 bits, the two's complement of $-8$ is $-8$ itself, because $+8$ does not fit. The adder computes

$$
0011 + 1000 = 1011 = -5,
$$

while the true answer is $+11$. A designer who first forms the complement and then applies the *add* rule to $0011 + 1000$ sees operands of different signs and concludes that there is no overflow. The subtract rule looks at $Y$'s own sign: $X$ is positive, $Y$ is negative and the result is negative, so it correctly reports overflow.

The carry test also gets it right, provided it is applied to the inputs the adder really receives, $X$, $\overline{Y}$ and a carry in of 1. For $0011 + 0111 + 1$ the carries are 1 into bits 1, 2 and 3, and 0 out of bit 3, so $c_3 = 1$, $c_4 = 0$ and $V = 1$. Applied to $0011 + 1000$ with carry in 0, it would give $c_3 = c_4 = 0$ and miss the overflow. Checking every pair of 4-bit values shows that the add-rule shortcut fails only when $Y$ is the most negative value, but then it fails for all 16 values of $X$.

<ArkitekReplay input="verify/arkitek/sub-trap.json" label="Replay 3 − (−8) on the adder in Arkitek" />

The program below repeats these cases in 8 bits, where the range is $-128$ to $+127$. For each case it prints the operation, the 8-bit result read as a signed value and the overflow bit $V$, and on the next line the patterns the adder adds. It keeps only the low 8 bits of each sum, as an 8-bit adder does, and it works on `unsigned` values throughout, because signed overflow in C is undefined behaviour (the box after the output explains).

The overflow bit uses a compact form of the two rules that is worth knowing for interviews. In `a ^ s`, bit 7 is 1 when the sum's sign differs from the sign of $a$, and in `~(a ^ b)`, bit 7 is 1 when $a$ and $b$ have the same sign, so bit 7 of `~(a ^ b) & (a ^ s)` is the add rule. For subtraction, `(a ^ ys) & (a ^ s)` uses the sign of $Y$ itself, as the subtract rule requires. The expression `(int)s - 256 * (s > 127)` reads the kept pattern as a signed value.

```c title="add8.c"
#include <stdio.h>

static void bits(unsigned v, char *end) {
    for (int i = 7; i >= 0; i--)
        putchar('0' + ((v >> i) & 1u));
    fputs(end, stdout);
}

static void show(int x, int y, int sub) {
    unsigned a = x & 255u, ys = y & 255u;
    unsigned b = sub ? -ys & 255u : ys;
    unsigned s = (a + b) & 255u;
    unsigned v = sub ? (a ^ ys) & (a ^ s)
                     : ~(a ^ b) & (a ^ s);
    int k = (int)s - 256 * (s > 127);
    printf("%d %c %d -> %d, V=%u\n  ",
           x, sub ? '-' : '+', y, k,
           (v >> 7) & 1u);
    bits(a, " + "); bits(b, " = ");
    bits(s, "\n");
}

int main(void) {
    show(100, 50, 0); show(-100, -50, 0);
    show(100, -50, 0); show(20, 70, 1);
    show(0, -128, 1);
    return 0;
}
```

```text output-of="add8.c"
100 + 50 -> -106, V=1
  01100100 + 00110010 = 10010110
-100 + -50 -> 106, V=1
  10011100 + 11001110 = 01101010
100 + -50 -> 50, V=0
  01100100 + 11001110 = 00110010
20 - 70 -> -50, V=0
  00010100 + 10111010 = 11001110
0 - -128 -> -128, V=1
  00000000 + 10000000 = 10000000
```

The first case overflows upward: $100 + 50 = 150$ exceeds 127, and the kept pattern means $150 - 256 = -106$. The second overflows downward and gives $+106$. The third has a carry out, since $01100100 + 11001110$ exceeds 255 as unsigned numbers, but the signs differ, so $V = 0$ and 50 is right. The fourth, $20 - 70 = -50$, is correct. The last case is the 8-bit version of the trap: the two's complement of $10000000$ is $10000000$, the true answer $+128$ does not fit, and the subtract rule reports it.

**Problem.** In 8-bit two's complement, compute $11110000 - 00010001$. Give the result bits, its value and whether it overflowed.

> [!SOLUTION] Show solution
>
> 1. Read the operands: $11110000 = -16$ and $00010001 = +17$.
> 2. Form the two's complement of the subtrahend: inverting $00010001$ gives $11101110$, and adding 1 gives $11101111$.
> 3. Add:
>
>    $$
>    \begin{aligned}
>    &\phantom{+}\ 11110000\\
>    &+\ 11101111\\
>    &= 1\,11011111
>    \end{aligned}
>    $$
>
> 4. Drop the carry out. The result $11011111$ is $-33$.
> 5. Check with the subtract rule: $X$ is negative and $Y$ is positive, so overflow is possible, but the result is negative like $X$, so there is none. Indeed $-16 - 17 = -33$, which lies in $-128$ to $127$.

> [!DEEPER] Going deeper: overflow in C and in instruction sets
>
> **C.** Unsigned arithmetic in C is defined to wrap modulo $2^n$, exactly like the adder. Signed overflow is undefined behaviour: the C standard places no requirement on what happens, and optimizing compilers assume it never occurs. A loop test such as `x + 1 > x` may be compiled to "always true". To detect overflow without causing it, either test before adding (for $y > 0$, overflow happens exactly when $x > \text{INT\_MAX} - y$), or use the GCC and Clang built-in `__builtin_add_overflow`, which the newest C standard adopts as `ckd_add` in `<stdckdint.h>`. GCC's `-fwrapv` option makes signed overflow wrap instead.
>
> **The most negative value.** As the trap showed, $-(-2^{n-1})$ is $-2^{n-1}$ again. In C, negating `INT_MIN` (which is $-2147483648$ for a 32-bit `int`), `abs(INT_MIN)` and `INT_MIN / -1` are all undefined; on x86 the division raises a divide error, which normally ends the program, while RISC-V's divide instruction returns $-2^{31}$ and sets no flag. [Integer division](/integer-division#division-instructions) returns to this case.
>
> **MIPS, RISC-V and the rest.** MIPS has two kinds of add. `add`, `addi` and `sub` raise an exception on signed overflow; `addu`, `addiu` and `subu` never do. The "u" stands for "unsigned", but the name is misleading: the only difference is that these forms never trap, and `addiu` still sign-extends its immediate. C compilers emit the "u" forms. RISC-V, the instruction set this series uses (its instructions are taught from [the instruction set architecture chapter](/demystifying-instruction-set-architecture#first-program) on), has no trapping add and no flags at all. Its specification gives a three-instruction check instead: after `add t0, a0, a1`, the sum overflowed exactly when "$a_1$ is negative" differs from "$t_0 < a_0$".
>
> ```asm
>     add  t0, a0, a1   # may wrap
>     slti t1, a1, 0    # a1 < 0 ?
>     slt  t2, t0, a0   # sum < a0 ?
>     bne  t1, t2, overflow
> ```
>
> Adding a negative $a_1$ must make the sum smaller than $a_0$, and adding a non-negative one must not, so a disagreement means the sum wrapped. x86 and ARM keep flags and test V with a conditional branch.

> [!ARKITEK] Practice in Arkitek
> - [Carry, overflow, negative, zero](arkitek:topic/add-flags) computes all four flags for operands you choose.
> - [Flags of −128 − 1](arkitek:exercise/add6-x-flags-min-1) asks for C, V, N and Z of the classic downward overflow.
> - [A subtraction and its flags](arkitek:exercise/add6-x-sub-flags) checks your flags for a subtraction.
> - [Flags in RISC-V, with ordinary instructions](arkitek:lesson/add6-riscv) builds the overflow test above step by step.

<Quiz id="q4" />

## Fixed point and its limits {#fixed-point}

Everything so far placed the binary point at the right end of the word, after bit $b_0$. Numbers with the point in a fixed place are called **fixed-point** numbers, and integers are the simplest case.

**A 32-bit integer.** With the point after $b_0$, the range is

$$
-2^{31} \le x \le 2^{31} - 1,
$$

and since $2^{31} = 2147483648$, that is about $\pm 2.1 \times 10^9$, in steps of 1.

**A 32-bit fraction.** The same 32 bits can be read with the point just after the sign bit. The other 31 bits then have weights $2^{-1}, 2^{-2}, \dots, 2^{-31}$, and the range is

$$
-1 \le x \le 1 - 2^{-31}.
$$

The smallest non-zero magnitude is $2^{-31} \approx 4.66 \times 10^{-10}$.

**Q formats.** Both readings are cases of one rule: a signed **Q$m$.$n$** number has $m$ integer bits, counting the sign bit, and $n$ fraction bits, and its value is the $(m+n)$-bit two's complement integer divided by $2^n$. The 32-bit integer is Q32.0 and the fraction is Q1.31. Some vendors, TI among them, do not count the sign bit, so the same 32-bit fraction is also written Q0.31 or just Q31; check which convention a document uses. A small format shows the trade-off clearly. Q1.7 uses 8 bits, covers $-1$ to $1 - 2^{-7} = 0.9921875$, and its step, the **resolution**, is $2^{-7} = 0.0078125$. To store 0.3, multiply by $2^7$ to get 38.4 and round to 38, which is $00100110 = \text{0x26}$; the stored value is $38/128 = 0.296875$, an error of $-0.003125$.

<ArkitekReplay input="verify/arkitek/q17.json" label="Replay 0.3 in Q1.7 in Arkitek" />

Fixed-point numbers need no new hardware. Two Q$m$.$n$ numbers are added and subtracted by the integer adder, with the same overflow rules. Multiplying two of them gives $2n$ fraction bits, so the product is shifted right by $n$ to return to Q$m$.$n$; [multiplication](/multiplication-and-booth#signed) covers the multiplier. Signal-processing chips often **saturate** instead of wrapping: a result that overflows is replaced by the largest or smallest value of the format, which distorts audio far less than a jump from $+1$ to $-1$.

The weakness of fixed point is that one format serves one scale. Q32.0 counts to two billion in steps of 1 and cannot hold 0.001. Q1.31 resolves $4.66 \times 10^{-10}$ but cannot hold 2. A program that stores the mass of an electron and the distance to a star in the same format needs the point to move.

<Quiz id="q5" />

## A first look at floating point {#floating-point}

Scientific notation solves the scale problem in decimal. The speed of light is $2.9979 \times 10^{8}$ metres per second and the charge of an electron is $-1.6022 \times 10^{-19}$ coulombs. Each has 5 significant digits, and the exponent says where the decimal point belongs. A binary **floating-point** number does the same with three parts: a sign, some significant bits, and a signed exponent of the scale factor. The base, 2, is fixed by the format, so it is not stored.

### The IEEE single-precision format {#ieee-single}

The IEEE 754 standard, from the Institute of Electrical and Electronics Engineers, defines the formats that practically every processor uses. Its **single-precision** format has 32 bits in three fields:

- **S**, 1 bit: the sign, 0 for positive and 1 for negative.
- **E′**, 8 bits: the exponent, stored with a bias, as explained below.
- **M**, 23 bits: the fraction, often called the mantissa.

For normal numbers, the value is

$$
(-1)^S \times 1.M \times 2^{E' - 127}.
$$

The significand $1.M$ has a leading 1 that is not stored, so 23 stored bits give 24 significant bits, about 7 decimal digits, since $24 \log_{10} 2 \approx 7.22$. The range of normal numbers runs from about $1.2 \times 10^{-38}$ to $3.4 \times 10^{38}$.

**Double precision** has 64 bits: 1 sign bit, 11 exponent bits with a bias of 1023, and 52 fraction bits, so 53 significant bits or about 16 decimal digits. On practically every C implementation these are `float` and `double`; the C standard requires the IEEE formats only of implementations that define `__STDC_IEC_559__`.

### Normalizing and biasing {#normalize-and-bias}

Two ideas make the format work: a normalized significand and a biased exponent.

**Normalization.** The number 6.5 is $110.1_2$, which can be written $110.1 \times 2^0$. A number is **normalized** when the binary point sits just after the first 1. Moving the point one place left halves the significand, so the exponent rises by 1 to keep the value: $11.01 \times 2^1$. One more place gives $1.101 \times 2^2$, which is normalized. Every normalized non-zero number starts with "1.", so IEEE does not store that bit, called the **hidden bit**: for 6.5, M is $101$ followed by 20 zeros. A small number moves the point the other way, and the exponent falls: $0.0101_2 = 1.01 \times 2^{-2} = 0.3125$.

**The biased exponent.** The exponent $E$ can be negative, but the field has no sign bit. IEEE stores $E' = E + 127$ instead, called **excess-127**:

$$
\begin{array}{c|cccc}
E & -126 & -2 & 2 & 127\\ \hline
E' & 1 & 125 & 129 & 254
\end{array}
$$

Normal numbers use $E' = 1$ to $254$, so $E$ runs from $-126$ to $+127$. The patterns $E' = 0$ and $E' = 255$ are reserved for zero, the tiny subnormal numbers, infinity and NaN, which [Floating-point numbers: IEEE 754 from the inside](/know-your-floats-better#subnormal) covers. Every $E'$ is an ordinary unsigned 8-bit number, and a larger $E'$ always means a larger exponent, so integer hardware can compare exponents directly. Together with the order of the fields, sign first and exponent before fraction, this means that two positive floats compare in the same order as their 32-bit patterns read as unsigned integers; for two negative floats the order is reversed.

### Encoding −10.375 by hand {#encode-example}

**Problem.** Write $-10.375$ in IEEE single precision as 8 hex digits.

> [!SOLUTION] Show solution
>
> 1. Convert the integer part: $10 = 1010_2$.
> 2. Convert the fraction by repeated doubling. $0.375 \times 2 = 0.75$, bit 0; $0.75 \times 2 = 1.5$, bit 1; $0.5 \times 2 = 1.0$, bit 1, and nothing remains. So $0.375 = 0.011_2$ and
>
>    $$
>    10.375 = 1010.011_2 .
>    $$
>
> 3. The number is negative, so $S = 1$.
> 4. Normalize by moving the point 3 places left:
>
>    $$
>    1010.011 = 1.010011 \times 2^{3}.
>    $$
>
> 5. Bias the exponent: $E' = 3 + 127 = 130 = 10000010_2$.
> 6. M holds the bits after the point, $010011$, followed by 17 zeros to fill 23 bits. The leading 1 is not stored.
> 7. Write the 32 bits in groups of four and read each group as a hex digit:
>
>    $$
>    \begin{aligned}
>    &1100\ 0001\ 0010\ 0110\\
>    &0000\ 0000\ 0000\ 0000
>    \end{aligned}
>    $$
>
>    which is C1260000 in hex.

![Three boxes show the fields of −10.375: S = 1 in a one-bit box, E′ = 10000010 in an eight-bit box with the note 130 − 127 = 3, and M = 01001100000000000000000 in a 23-bit box with the note 1.M = 1.010011. Below, the same 32 bits are split into eight groups of four, 1100 0001 0010 0110 0000 0000 0000 0000, each above its hex digit C, 1, 2, 6, 0, 0, 0, 0. The bottom line reads: value −1.010011 × 2³ = −1010.011 = −10.375.](figures/float-fields.svg)

*Figure 3. The three fields of −10.375 and the hex digits they make. The sign bit and the first three exponent bits form the leading C.*

<ArkitekReplay input="verify/arkitek/float-neg10.json" label="Replay −10.375 in the floating-point lab" />

A short C program can print the bits of a `float`. It copies the 4 bytes of the `float` into a 32-bit unsigned integer with `memcpy`, which is the portable way to look at them, prints the three fields, and prints the whole word in hex on the next line.

```c title="flt.c"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

static void field(uint32_t v, int n) {
    putchar(' ');      /* low n bits */
    while (n-- > 0)
        putchar('0' + ((v >> n) & 1u));
}

static void show(const char *s, float f) {
    uint32_t w;
    memcpy(&w, &f, sizeof w);
    printf("%-8s", s);
    field(w >> 31, 1); field(w >> 23, 8);
    field(w, 23);
    printf("\n  %08X hex\n", (unsigned)w);
}

int main(void) {
    show("-10.375f", -10.375f);
    show("0.1f", 0.1f);
    double s = 0.1 + 0.2;
    printf("0.1 + 0.2 = %.17g\n", s);
    printf("0.1 + 0.2 == 0.3 ? %s\n",
           s == 0.3 ? "yes" : "no");
    return 0;
}
```

```text output-of="flt.c"
-10.375f 1 10000010 01001100000000000000000
  C1260000 hex
0.1f     0 01111011 10011001100110011001101
  3DCCCCCD hex
0.1 + 0.2 = 0.30000000000000004
0.1 + 0.2 == 0.3 ? no
```

The first two lines match the hand encoding bit for bit.

### Why 0.1 + 0.2 is not 0.3 {#point-one}

The next two lines are 0.1. In binary, 0.1 is $0.000110011001100\ldots_2$, with the block $0011$ repeating forever, just as $1/3 = 0.333\ldots$ never ends in decimal. Normalized, it is $1.1001100\ldots \times 2^{-4}$, so $E' = -4 + 127 = 123 = 01111011_2$. The 23 bits of M hold the repeating $1001$ pattern, and the last bit is [rounded up](/floating-point-arithmetic#grs-rule), which is why M ends in $\ldots1101$ and the word is 3DCCCCCD in hex. The stored value is very close to 0.1, but it is a different number.

The same happens in double precision with more bits. The stored 0.1 and 0.2 are each slightly off, their sum is rounded once more, and the result is 0.30000000000000004, while the stored 0.3 is a different double. The program's last line shows that `==` therefore reports them unequal. Floating-point results should be compared with a tolerance suited to the problem; [comparing floating-point values](/know-your-floats-better#comparing) explains how to choose one, and [Floating-point arithmetic](/floating-point-arithmetic) shows how the hardware adds, multiplies and rounds.

> [!ARKITEK] Practice in Arkitek
> - [Sign, exponent, fraction, and the formats](arkitek:lesson/fp10-fields) takes the three fields apart for single, double and smaller formats.
> - [Encode −6.75 as a single](arkitek:exercise/fp10-x-encode-675) asks for the 32 bits of a value like the one above and checks your answer.
> - [Encode 0.15625 as a single](arkitek:exercise/fp10-x-encode-015625) practises a negative exponent.

<Quiz id="q6" />

## Characters in ASCII {#ascii}

Text is stored as numbers too, one number per character. **ASCII**, the American Standard Code for Information Interchange, is a 7-bit code with 128 characters. Each character is normally stored in a byte whose top bit is 0.

Figure 4 lays the printable characters out in a grid. The column gives bits 6, 5 and 4 of the code and the row gives bits 3 to 0, so the capital A, in column 100 and row 0001, is $100\,0001_2 = \text{0x41}$. Columns 000 and 001, codes 0x00 to 0x1F, hold control codes that do not print, such as tab (0x09), newline (0x0A) and carriage return (0x0D); the last code, 0x7F, is the control code DEL.

![A grid of the printable ASCII characters with six columns labelled 010 to 111 for bits 6 to 4 and sixteen rows labelled 0000 to 1111 for bits 3 to 0. Column 010 starts with SP (space) and holds punctuation; column 011 holds the digits 0 to 9, highlighted, then : ; < = > ?; columns 100 and 101 hold @ and the capital letters A to Z and [ \ ] ^ _; columns 110 and 111 hold ` and the small letters a to z, then { | } ~ and DEL. The cells for A (column 100, row 0001) and a (column 110, row 0001) are highlighted.](figures/ascii-table.svg)

*Figure 4. The printable ASCII characters. A and a sit in the same row, two columns apart.*

The layout was designed so that common operations are cheap.

- **Digits.** The digits run from 0x30 to 0x39, and the low 4 bits of each are the digit's value in **BCD** (binary-coded decimal, where each decimal digit is written in 4 bits): the character 4 is 0x34, and its low bits $0100$ are 4. Subtracting the code of the character 0, which is 0x30, turns a digit character into its value.
- **Letters.** A to Z and a to z each come in ascending order, so comparing codes sorts words of one case alphabetically. All capitals come before all small letters, so a plain code comparison sorts "Zebra" before "apple".
- **Case.** The small a is 0x61, and $\text{0x61} - \text{0x41} = 32 = 2^5$. A is $100\,0001$ and a is $110\,0001$: only bit 5 differs. Adding 32 or setting bit 5 turns a capital letter into a small one, and XOR with 0x20 flips the case. These tricks are valid only for letters: XOR with 0x20 turns the digit 1 (0x31) into the character 0x11, a control code.

The program below prints the codes of the four characters of the string "Go 4", including the space, and tries the digit and case operations.

```c title="chr.c"
#include <stdio.h>
#include <string.h>

int main(void) {
    const char *s = "Go 4";
    for (const char *p = s; *p; p++)
        printf("'%c' = %3d = 0x%02X\n",
               *p, *p, (unsigned)*p);
    printf("'4' - '0' = %d\n", '4' - '0');
    printf("'G' + 32 = '%c'\n", 'G' + 32);
    printf("'a' ^ 32 = '%c'\n", 'a' ^ 32);

    const char *u = "अ";  /* U+0905 */
    printf("%zu bytes:", strlen(u));
    for (const char *p = u; *p; p++)
        printf(" %02X", *p & 0xFFu);
    printf("\n");
    return 0;
}
```

```text output-of="chr.c"
'G' =  71 = 0x47
'o' = 111 = 0x6F
' ' =  32 = 0x20
'4' =  52 = 0x34
'4' - '0' = 4
'G' + 32 = 'g'
'a' ^ 32 = 'A'
3 bytes: E0 A4 85
```

G is 0x47, in column 100 and row 0111 of Figure 4. The space is a character like any other, with code 0x20. XOR with 32, which is 0x20, turned a into A. The last line prints the length and the bytes of the string "अ", the single character U+0905 from outside ASCII, which the next section explains.

<Quiz id="q7" />

## Unicode and UTF-8 {#utf8}

ASCII's 128 codes cover English. **Unicode** gives a number, called a **code point**, to every character of every script, written as U+ followed by at least four hex digits. U+0041 is A, with the same number as in ASCII, and U+0905 is अ, the Devanagari letter A. Code points run from U+0000 to U+10FFFF, so the largest needs 21 bits.

A code point still has to be stored as bytes, and **UTF-8** (Unicode Transformation Format, 8-bit) is the encoding used for nearly all text files and web pages. It uses 1 to 4 bytes per code point:

| Code points | Bits | Bytes |
|:--|:-:|:--|
| U+0000 to U+007F | 7 | `0xxxxxxx` |
| U+0080 to U+07FF | 11 | `110xxxxx 10xxxxxx` |
| U+0800 to U+FFFF | 16 | `1110xxxx` then 2 × `10xxxxxx` |
| U+10000 to U+10FFFF | 21 | `11110xxx` then 3 × `10xxxxxx` |

The **lead byte** says how many bytes follow: its number of leading 1 bits is the length, and a lead byte starting with 0 is a one-byte character. Every following byte is a **continuation byte** of the form `10xxxxxx` and carries 6 bits. The code point's bits fill the `x` positions from left to right.

**Encoding U+0905.** In 16 bits, 0x0905 is $0000\,1001\,0000\,0101$. Its highest 1 is bit 11, so it needs 12 bits: too many for the 11 of the two-byte form, so it takes three bytes. The 16 bits split into groups of 4, 6 and 6: $0000$, $100100$ and $000101$. The lead byte is $1110\,0000 = \text{E0}$, and the continuation bytes are $10\,100100 = \text{A4}$ and $10\,000101 = \text{85}$. This is what the C compiler stored for the string in the last program.

![The code point U+0905 written as 16 bits, 0000 1001 0000 0101, regrouped below as 0000 in blue, 100100 in green and 000101 in orange. Arrows lead each group into a byte box: 1110 then 0000 gives E0, the lead byte; 10 then 100100 gives A4; 10 then 000101 gives 85, both continuation bytes. The marker bits 1110 and 10 are grey. The bottom line reads: bytes in memory E0 A4 85.](figures/utf8-u0905.svg)

*Figure 5. U+0905 in UTF-8. The grey marker bits give the form, and the coloured payload bits are the code point.*

<ArkitekReplay input="verify/arkitek/utf8-go4.json" label="Replay the UTF-8 bytes of Go 4 and अ in Arkitek" />

The design has properties that interviewers like to ask about.

- **ASCII compatibility.** An ASCII file is already valid UTF-8, one byte per character, and every byte of a multi-byte character has its top bit set. A search for an ASCII byte such as `/` or the terminating zero byte can therefore never match the middle of another character.
- **Self-synchronization.** A program that starts reading in the middle of a text can skip continuation bytes until it reaches a lead byte, and then it is in step again.
- **Length in bytes.** `strlen` counts bytes. The string "अ" has `strlen` 3 although it is one character.
- **Shortest form only.** A was 0x41, but the two-byte pattern $11000001\ 10000001$ (C1 81) would also carry its 7 bits. Such **overlong** forms are invalid, and decoders must reject them, because accepting them once let attackers hide characters such as `/` from security filters.

The function below encodes any code point outside the surrogate range U+D800 to U+DFFF (a full encoder rejects those). It fills the continuation bytes from the right, 6 bits at a time, and puts the remaining high bits into the lead byte.

<details><summary>Full program</summary>

```c title="utf8.c"
#include <stdio.h>

/* UTF-8 bytes of cp; returns the count */
static int utf8(unsigned long cp,
                unsigned char out[4]) {
    static const unsigned char lead[] =
        {0, 0, 0xC0, 0xE0, 0xF0};
    if (cp < 0x80) {
        out[0] = (unsigned char)cp;
        return 1;
    }
    int n = cp < 0x800 ? 2
          : cp < 0x10000 ? 3 : 4;
    for (int i = n - 1; i > 0; i--) {
        out[i] = 0x80 | (cp & 0x3F);
        cp >>= 6;
    }
    out[0] = lead[n] | cp; /* the rest */
    return n;
}

int main(void) {
    unsigned long cp[] = {0x41, 0xF1,
        0x905, 0x20AC, 0x1F600};
    for (int k = 0; k < 5; k++) {
        unsigned char b[4];
        int n = utf8(cp[k], b);
        printf("U+%04lX:", cp[k]);
        for (int j = 0; j < n; j++)
            printf(" %02X", b[j]);
        printf("\n");
    }
    return 0;
}
```

```text output-of="utf8.c"
U+0041: 41
U+00F1: C3 B1
U+0905: E0 A4 85
U+20AC: E2 82 AC
U+1F600: F0 9F 98 80
```

</details>

**Problem.** Encode the euro sign, U+20AC, in UTF-8.

> [!SOLUTION] Show solution
>
> 1. Write the code point in 16 bits: $\text{0x20AC} = 0010\,0000\,1010\,1100$.
> 2. Its highest 1 is bit 13, so it needs 14 bits. That is more than 11 and at most 16, so it takes the three-byte form.
> 3. Split the 16 bits into 4, 6 and 6: $0010$, $000010$ and $101100$.
> 4. Add the markers: $1110\,0010 = \text{E2}$, $10\,000010 = \text{82}$ and $10\,101100 = \text{AC}$.
> 5. The euro sign is the three bytes E2 82 AC.

> [!DEEPER] Going deeper: UTF-16 and string lengths
>
> Java, JavaScript and Windows store strings in **UTF-16**, which uses one 16-bit unit for code points up to U+FFFF and a pair of units, a **surrogate pair**, for the rest. The code points U+D800 to U+DFFF are reserved for these pairs and are never characters, which is also why UTF-8 must not encode them. A character beyond U+FFFF, such as the emoji U+1F600, has length 2 in JavaScript and Java, 4 bytes in UTF-8 and one code point. "How long is this string?" therefore has three different answers, and a correct program says which one it means.

> [!ARKITEK] Practice in Arkitek
> - [Characters are numbers](arkitek:lesson/num5-chars) covers ASCII codes, case and digits.
> - [Characters, strings and UTF-8](arkitek:topic/isa-strings) shows any text as code points and bytes.
> - [The euro sign in UTF-8](arkitek:exercise/isa3-x-utf8-euro) checks the encoding you just worked out.

<Quiz id="q8" />

## One word, three readings {#one-word}

**Problem.** The 32 bits $0100\,0001\,0010\,0000\,0000\,0000\,0000\,0000$, written 41200000 in hex, have no meaning of their own. Read them three ways: as a 32-bit two's complement integer, as an IEEE single-precision number, and as four ASCII bytes in the order written.

> [!SOLUTION] Show solution
>
> 1. **Integer.** The sign bit is 0, so the value is the unsigned value: $\text{0x41} \times 2^{24} + \text{0x20} \times 2^{16} = 1090519040 + 2097152 = 1092616192$.
> 2. **Float.** $S = 0$. The next 8 bits are $10000010$, so $E' = 130$ and $E = 3$. M is $0100\ldots0$, so the significand is $1.01_2$ and the value is $1.01_2 \times 2^3 = 1010_2 = 10$.
> 3. **Characters.** The bytes are 0x41, 0x20, 0x00 and 0x00: the letter A, a space, and two zero bytes, which C reads as the end of the string, so the text is "A ".

Which byte of such a word lies at the lowest memory address depends on the processor's byte order, one of the things an instruction set has to specify. [The instruction set architecture](/demystifying-instruction-set-architecture#endianness) takes that up next, together with the instructions that move these words between memory and registers.

## Sources {#sources}

- The add and subtract rules, the overflow rules, the comparison of the three signed representations, the fixed-point ranges, the IEEE format and the ASCII table follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, McGraw-Hill, sections 1.4, 1.5 and 9.7.
- The overflow check without flags is the one recommended in *The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA*, in the section on integer computational instructions.
- UTF-8 is defined in *The Unicode Standard*, chapter 3, and in F. Yergeau, RFC 3629, "UTF-8, a transformation format of ISO 10646" (2003).
- IEEE Standard for Floating-Point Arithmetic, IEEE 754.
