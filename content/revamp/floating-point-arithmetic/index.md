---
title: "Floating-Point Numbers and Operations: IEEE 754 in Hardware"
slug: "floating-point-arithmetic"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a processor adds, subtracts, multiplies and divides IEEE 754 numbers: aligning and normalizing, the guard, round and sticky bits, round to nearest even and the other rounding modes, and the five exception flags, with RISC-V and MIPS as the machines."
tags: [computer-architecture, computer-arithmetic, floating-point, ieee-754, rounding, risc-v]
series: "coa"
series_order: 39
teaches: [fp-add-align-normalize, fp-multiply-divide, guard-round-sticky, round-to-nearest-even, rounding-modes, von-neumann-rounding, exception-flags]
mentions: [ieee754-layout, biased-exponent, normalized-vs-subnormal, nan-infinity, gradual-underflow, leading-zeros-detector, fp-non-associativity, catastrophic-cancellation, fused-multiply-add, risc-v-f-extension, fcsr, canonical-nan, mips-coprocessor-1, branch-delay-slot]
prerequisites: [signed-number-arithmetic, know-your-floats-better, computer-arithmetic-from-fast-adders-to-floating-point, multiplication-and-booth, integer-division]
merged_from: []
---

An integer adder adds two bit patterns and is finished. A floating-point adder has more to do. It must first line the two numbers up, then add them, then shift the result back into the standard shape, and finally round it to the number of bits the format can hold. On top of that it must report when the answer was inexact, too large, too small or meaningless. This chapter builds those steps for all four operations on IEEE 754 numbers, works out how few extra bits the hardware needs to round correctly, and looks at how RISC-V and MIPS expose rounding modes and exception flags to programs.

**Prerequisites:** [A first look at floating point](/signed-number-arithmetic#floating-point) for the single-precision fields and encoding by hand; [Floating-point numbers: IEEE 754 from the inside](/know-your-floats-better) for the same format seen from C; the chapters on [adders](/computer-arithmetic-from-fast-adders-to-floating-point), [multipliers](/multiplication-and-booth) and [integer division](/integer-division), whose circuits do the mantissa arithmetic here.

**Conventions.** $S$ is the sign bit, $E'$ the stored (biased) exponent, $E = E' - \text{bias}$ the true exponent and $M$ the stored fraction bits. The **mantissa** is $1.M$, the fraction with its leading 1 put back. The **LSB** is the last bit of $M$. A **word** is the whole 32-bit or 64-bit pattern, written as hex digits, for example 419E0000 in hex. For hand calculations the chapter also uses a 12-bit **toy format**: 1 sign bit, a 5-bit exponent in excess-15 and 6 fraction bits, written as `S EEEEE MMMMMM`. Results round to nearest even unless a section says otherwise. The C programs ran on an x86-64 processor; the assembly is RISC-V.

## The format in one page {#format}

IEEE 754 stores a number as [a sign, an exponent and a fraction](/know-your-floats-better#layout). The single-precision word has 32 bits, $S$ (1 bit), $E'$ (8 bits) and $M$ (23 bits). For a normal number the value is

$$
(-1)^S \times 1.M \times 2^{E' - 127}.
$$

Normal numbers use $E' = 1$ to $254$, so the true exponent $E$ runs from $-126$ to $+127$. The leading 1 of the mantissa is never stored, which makes the mantissa 24 bits long. Double precision uses the same plan with wider fields.

| | single | double |
|:--|:-:|:-:|
| exponent $E'$ | 8 bits, excess-127 | 11 bits, excess-1023 |
| fraction $M$ | 23 bits | 52 bits |
| exponent $E$ of normal numbers | $-126$ to $+127$ | $-1022$ to $+1023$ |
| mantissa, decimal digits | 24 bits, about 7 | 53 bits, about 16 |
| range of normal numbers | about $10^{\pm 38}$ | about $10^{\pm 308}$ |

Processors may also carry intermediate results in an **extended** format with more mantissa and exponent bits, so that a long calculation loses less before its final result is stored.

### Normalization {#normalize}

The number $0.0011010 \times 2^{8}$ has no 1 to the left of its binary point, so it is not **[normalized](/signed-number-arithmetic#normalize-and-bias)**, and its stored exponent would be $8 + 127 = 135$. Moving the point 3 places right puts the first 1 in front of the point. The mantissa has moved 3 places left relative to the point, so the exponent must drop by 3:

$$
0.0011010 \times 2^{8} = 1.1010 \times 2^{5} = 52,
$$

with $E' = 132$. Both forms are the value 52, but only the normalized one is stored. The rule to remember: shifting the mantissa left by one place subtracts 1 from the exponent, and shifting it right by one place adds 1. If a normalized result would need $E < -126$ it **underflows**, and if it would need $E > 127$ it **overflows**.

### Why the exponent is biased {#bias}

[Excess-127](/know-your-floats-better#biased-exponent) maps the true exponents onto unsigned 8-bit numbers in order:

| $E$ | $-126$ | $-1$ | $0$ | $+1$ | $+127$ |
|:--|:-:|:-:|:-:|:-:|:-:|
| $E'$ | 1 | 126 | 127 | 128 | 254 |
| bits | 00000001 | 01111110 | 01111111 | 10000000 | 11111110 |

A larger $E$ always gives a larger $E'$. In two's complement, $-1$ would be 11111111, which looks larger than $+1 = 00000001$ to an unsigned comparator. Because the exponent sits in front of the fraction and is biased, two positive floats compare in the same order as their words read as unsigned integers. 19.75 is 419E0000 in hex and 13.25 is 41540000, and the first word is the larger integer, so integer comparison hardware can order positive floats.

**Problem.** Write 19.75 as a single-precision word, then read the word BE400000 (hex) as a single-precision number.

> [!SOLUTION] Show solution
>
> 1. Integer part: $19 = 10011_2$. Fraction by repeated doubling: $0.75 \times 2 = 1.5$ gives bit 1, $0.5 \times 2 = 1.0$ gives bit 1. So $19.75 = 10011.11_2$.
> 2. The number is positive, so $S = 0$.
> 3. Move the point 4 places left: $10011.11 = 1.001111 \times 2^{4}$.
> 4. $E' = 4 + 127 = 131 = 10000011_2$.
> 5. $M$ is the bits after the point, $001111$, followed by 17 zeros. The leading 1 is not stored.
> 6. In groups of four the word is $0100\ 0001\ 1001\ 1110$ followed by 16 zeros, which is 419E0000 in hex.
> 7. For BE400000, write each hex digit as 4 bits: B = 1011, E = 1110, 4 = 0100, then zeros. Split into 1, 8 and 23 bits: $S = 1$, $E' = 01111100_2 = 124$, $M = 1000\ldots0$.
> 8. $E = 124 - 127 = -3$ and the mantissa is $1.1_2$, so the value is
>
>    $$
>    \begin{aligned}
>    -1.1_2 \times 2^{-3} &= -0.0011_2\\
>    &= -\left(\tfrac{1}{8} + \tfrac{1}{16}\right)\\
>    &= -0.1875.
>    \end{aligned}
>    $$

A short C program prints the fields of a few floats. It copies the 4 bytes of each `float` into a 32-bit unsigned integer with `memcpy`, the portable way to look at them. The sum $13.25 + 3.5$ is computed at run time, so the processor's adder produces it.

```c title="fpbits.c"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <float.h>

static void show(const char *name, float f) {
    uint32_t w;
    memcpy(&w, &f, sizeof w);              /* the 32 bits of f */
    printf("%9s = ", name);
    for (int i = 31; i >= 0; i--) {        /* S, E' and M */
        putchar('0' + ((w >> i) & 1));
        if (i == 31 || i == 23) putchar(' ');
    }
    printf(" = %08X hex\n", (unsigned)w);
}

int main(void) {
    volatile float a = 13.25f, b = 3.5f;   /* added at run time */
    show("19.75", 19.75f);
    show("-0.1875", -0.1875f);
    show("13.25", a);
    show("3.5", b);
    show("13.25+3.5", a + b);
    show("FLT_MIN", FLT_MIN);
    show("FLT_MAX", FLT_MAX);
    return 0;
}
```

```text output-of="fpbits.c"
    19.75 = 0 10000011 00111100000000000000000 = 419E0000 hex
  -0.1875 = 1 01111100 10000000000000000000000 = BE400000 hex
    13.25 = 0 10000010 10101000000000000000000 = 41540000 hex
      3.5 = 0 10000000 11000000000000000000000 = 40600000 hex
13.25+3.5 = 0 10000011 00001100000000000000000 = 41860000 hex
  FLT_MIN = 0 00000001 00000000000000000000000 = 00800000 hex
  FLT_MAX = 0 11111110 11111111111111111111111 = 7F7FFFFF hex
```

The first two lines match the hand answers. `FLT_MIN` is the smallest normal number, with $E' = 1$ and $M = 0$, so it is $2^{-126}$. `FLT_MAX` is the largest finite number, with $E' = 254$ and every bit of $M$ set. The sum on the fifth line is worked out by hand in [the section on addition](#add-subtract).

**Problem.** (a) Write $-37.8125$ as a single-precision word and as a double-precision word. (b) Read the single word 42C98000 and the double word C00B000000000000.

> [!SOLUTION] Show solution
>
> 1. $37 = 100101_2$. For 0.8125, doubling gives 1.625, 1.25, 0.5 and 1.0, so the bits are 1, 1, 0, 1 and $37.8125 = 100101.1101_2$.
> 2. Moving the point 5 places left gives $1.001011101 \times 2^{5}$, and $S = 1$.
> 3. Single: $E' = 5 + 127 = 132 = 10000100_2$, and $M = 001011101$ followed by 14 zeros. Grouped in fours the word is C2174000 in hex.
> 4. Double: the sign and the fraction bits are the same, but $E' = 5 + 1023 = 1028 = 10000000100_2$ in 11 bits, and $M$ is followed by 43 zeros. The word is C042E80000000000 in hex.
> 5. A tempting shortcut is to append eight hex zeros to the single word. That fails because the double's exponent field is 3 bits wider and uses a different bias, so the fraction starts 3 bits later. The word C217400000000000 read as a double is about $-2.5 \times 10^{10}$.
> 6. 42C98000: $S = 0$, $E' = 10000101_2 = 133$, so $E = 6$, and $M$ begins $10010011$. The value is $1.10010011_2 \times 2^{6} = 1100100.11_2 = 64 + 32 + 4 + 0.75 = 100.75$.
> 7. C00B000000000000 must be split as 1, 11 and 52 bits. $S = 1$, $E' = 10000000000_2 = 1024$, so $E = 1$, and $M$ begins $1011$. The value is $-1.1011_2 \times 2^{1} = -11.011_2 = -3.375$.
> 8. Splitting the double as if it were a single (1, 8, 23 bits) gives $E' = 128$ and a fraction starting $0001011$, which is $-2.171875$, a wrong answer that looks plausible.

<Quiz id="q1" />

## Zero, infinity, NaN and denormals {#special-values}

The two extreme exponent patterns, all zeros and all ones, are reserved. Together with the fraction they encode [four kinds of special value](/know-your-floats-better#special-values), each with a sign bit:

| $E'$ | $M = 0$ | $M \ne 0$ |
|:--|:--|:--|
| 0 | $\pm 0$ | denormal, $\pm 0.M \times 2^{-126}$ |
| 1 to 254 | normal, $\pm 1.M \times 2^{E'-127}$ | normal |
| 255 | $\pm\infty$ | NaN (not a number) |

Zero needs its own pattern because a normal number always has a hidden leading 1. There are two zeros, 00000000 and 80000000 in hex, which compare equal. Infinity is what a nonzero number divided by zero gives, and NaN is the result of an operation with no sensible answer, such as $0/0$ or $\sqrt{-1}$. Arithmetic on infinity follows the limits, so $\infty + 1 = \infty$ and $1/\infty = 0$, while $\infty - \infty$ is a NaN. NaNs come in two kinds: a **quiet** NaN (first fraction bit 1) passes silently through later operations, and a **signaling** NaN (first fraction bit 0) raises the invalid flag when it is used. The reserved patterns are the reason normal numbers use only $E' = 1$ to $254$. Double precision reserves $E' = 0$ and $E' = 2047$ in the same way, and its denormals are $\pm 0.M \times 2^{-1022}$.

**Denormals** (the standard now calls them [subnormals](/know-your-floats-better#subnormal)) have no hidden 1 and a fixed scale of $2^{-126}$. They exist to fill a hole. The smallest normal number is $2^{-126}$, and just above it neighbouring normal numbers are $2^{-126} \times 2^{-23} = 2^{-149}$ apart. Without denormals the next number below $2^{-126}$ would be 0, a gap $2^{23}$ times wider than the spacing beside it. Denormals fill that gap with the same spacing $2^{-149}$.

![Two number lines near zero. The upper one, with denormals, has evenly spaced ticks from 0 up to 2 to the power minus 126, labelled denormals with E prime 0, continuing with the same spacing up to 2 to the power minus 125, labelled E prime 1, and then with doubled spacing, labelled E prime 2. The smallest denormal, 2 to the minus 149, is 00000001 in hex, the largest, 007FFFFF, sits just below 2 to the minus 126, and 2 to the minus 126 itself is 00800000. The lower number line, without denormals, has only 0 and then a long empty gap up to 2 to the minus 126.](figures/denormals.svg)

*Figure 1. Near zero in single precision. Denormals continue the spacing of the smallest normal numbers down to 0; without them the gap below $2^{-126}$ would be empty.*

The largest denormal is 007FFFFF in hex, just below $2^{-126}$, and the smallest is 00000001, which is $2^{-149} \approx 1.4 \times 10^{-45}$. A result that becomes very small therefore loses precision a bit at a time as it approaches zero, instead of dropping to zero in one jump. This is called **gradual underflow**. A denormal can be told apart from a normal number by $E' = 0$ alone, and its value must be read without a hidden 1.

**Problem.** Classify each word as normal, zero, denormal, infinity or NaN, and give its value where it has one. Single: 80000000, 7FA00000, 00400000, 7F000000. Double: 7FF0000000000000, 0008000000000000.

> [!SOLUTION] Show solution
>
> 1. Look at $E'$ first; it decides whether the word is special.
> 2. 80000000: $S = 1$, $E' = 0$, $M = 0$, so it is $-0$.
> 3. 7FA00000: $E' = 255$ and $M \ne 0$, so it is a NaN.
> 4. 00400000: $E' = 0$ and the first fraction bit is 1, so it is a denormal of value $0.1_2 \times 2^{-126} = 2^{-127}$. Reading it with a hidden 1 as $1.1_2 \times 2^{-127}$ would be 1.5 times too large.
> 5. 7F000000 starts with 7F, but its exponent bits are 11111110, so $E' = 254$ and it is the normal number $2^{127} \approx 1.7 \times 10^{38}$.
> 6. 7FF0000000000000: the 11-bit $E'$ is 2047 and $M = 0$, so it is $+\infty$.
> 7. 0008000000000000: $E' = 0$ and the first fraction bit is 1, so it is a double denormal of value $0.1_2 \times 2^{-1022} = 2^{-1023}$.

<Quiz id="q2" />

## Five exception flags {#flags}

The IEEE standard defines five exceptional conditions. When one occurs, a conforming processor delivers a defined result, usually a special value, and sets a **flag**. A flag is a status bit that the hardware sets to 1 and that stays 1 until the program clears it, so a program can run a whole calculation and test the flags once at the end.

| flag | raised when | default result |
|:--|:--|:--|
| invalid | the operation has no meaningful result: $0/0$, $\sqrt{-1}$, $\infty - \infty$, $0 \times \infty$ | NaN |
| divide by zero | a finite nonzero number is divided by 0 | $\pm\infty$ |
| overflow | the rounded result is too large for the format | $\pm\infty$ when rounding to nearest |
| underflow | the result is tiny (below $2^{-126}$, detected before or after rounding) and also inexact | denormal or 0 |
| inexact | the result had to be rounded | the rounded result |

A processor can also take an interrupt when a flag is raised, if the program has enabled that interrupt; the handler then decides what to do. Without it, the program tests the flags itself. In C, the functions in `<fenv.h>` clear and test them. The program below performs one operation per line and prints the result, its word and the flags that the operation raised.

```c id="fpflags-core"
int main(void) {
    volatile float zero = 0.0f, one = 1.0f, big = FLT_MAX, small = FLT_MIN;
    volatile float y = 0x1.8p-31f, x1 = 0x1p97f, x2 = 0x1p98f;
    volatile float p = 0x1p-75f, q = 0x1.8p-75f, d;

    feclearexcept(FE_ALL_EXCEPT);
    show("+0", zero);
    show("-0", -zero);
    show("1 / 0", one / zero);
    show("-1 / 0", -one / zero);
    show("0 / 0", zero / zero);
    show("sqrt(-1)", sqrtf(-one));
    show("FLT_MAX * 2", big * 2.0f);
    show("FLT_MIN / 4", small / 4.0f);
    d = small / 0x1p23f;                   /* smallest denormal */
    show("FLT_MIN/2^23", d);
    show("that / 2", d / 2.0f);
    show("2^97 / y", x1 / y);              /* y = 1.5 x 2^-31 */
    show("2^98 / y", x2 / y);
    show("2^-75 * q", p * q);              /* q = 1.5 x 2^-75 */
    return 0;
}
```

<details><summary>Full program</summary>

```c title="fpflags.c"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <float.h>
#include <math.h>
#include <fenv.h>

/* print f, its 32 bits and the flags raised since the last call */
static void show(const char *name, float f) {
    int e = fetestexcept(FE_ALL_EXCEPT);
    uint32_t w;
    memcpy(&w, &f, sizeof w);
    printf("%-13s = %-12g %08X ", name, f, (unsigned)w);
    if (!e) printf(" none");
    if (e & FE_INVALID) printf(" invalid");
    if (e & FE_DIVBYZERO) printf(" divbyzero");
    if (e & FE_OVERFLOW) printf(" overflow");
    if (e & FE_UNDERFLOW) printf(" underflow");
    if (e & FE_INEXACT) printf(" inexact");
    putchar('\n');
    feclearexcept(FE_ALL_EXCEPT);
}

int main(void) {
    volatile float zero = 0.0f, one = 1.0f, big = FLT_MAX, small = FLT_MIN;
    volatile float y = 0x1.8p-31f, x1 = 0x1p97f, x2 = 0x1p98f;
    volatile float p = 0x1p-75f, q = 0x1.8p-75f, d;

    feclearexcept(FE_ALL_EXCEPT);
    show("+0", zero);
    show("-0", -zero);
    show("1 / 0", one / zero);
    show("-1 / 0", -one / zero);
    show("0 / 0", zero / zero);
    show("sqrt(-1)", sqrtf(-one));
    show("FLT_MAX * 2", big * 2.0f);
    show("FLT_MIN / 4", small / 4.0f);
    d = small / 0x1p23f;                   /* smallest denormal */
    show("FLT_MIN/2^23", d);
    show("that / 2", d / 2.0f);
    show("2^97 / y", x1 / y);              /* y = 1.5 x 2^-31 */
    show("2^98 / y", x2 / y);
    show("2^-75 * q", p * q);              /* q = 1.5 x 2^-75 */
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> On an Intel Core i9-13900K (x86-64) the program prints:
>
> ```text output-of="fpflags.c"
> +0            = 0            00000000  none
> -0            = -0           80000000  none
> 1 / 0         = inf          7F800000  divbyzero
> -1 / 0        = -inf         FF800000  divbyzero
> 0 / 0         = -nan         FFC00000  invalid
> sqrt(-1)      = -nan         FFC00000  invalid
> FLT_MAX * 2   = inf          7F800000  overflow inexact
> FLT_MIN / 4   = 2.93874e-39  00200000  none
> FLT_MIN/2^23  = 1.4013e-45   00000001  none
> that / 2      = 0            00000000  underflow inexact
> 2^97 / y      = 2.26855e+38  7F2AAAAB  inexact
> 2^98 / y      = inf          7F800000  overflow inexact
> 2^-75 * q     = 1.4013e-45   00000001  underflow inexact
> ```
>
> The two zeros differ only in the sign bit. Infinity is 7F800000: $E' = 255$ and $M = 0$. The NaN from $0/0$ is FFC00000, with $E' = 255$ and $M \ne 0$; x86 builds its default NaN with the sign bit set, which is why it prints as `-nan`, but the sign of a NaN carries no meaning. The same program built for RISC-V prints 7FC00000 and `nan` on those two lines, and every other line is identical.

Two lines deserve a closer look. $2^{-126}/4 = 2^{-128}$ is a denormal (00200000), yet no flag is raised, because the result is exact and the underflow flag requires a tiny result that is also inexact. Halving the smallest denormal gives $2^{-150}$, which lies exactly halfway between 0 and $2^{-149}$. That tie goes to the neighbour with an even last bit, which is 0, so the result is 0 and both underflow and inexact are raised. The last three lines are taken apart in [the section on overflow and underflow](#overflow-underflow).

## Adding and subtracting {#add-subtract}

In decimal scientific notation, $3.5200 \times 10^{1}$ and $6.2100 \times 10^{3}$ cannot be added digit by digit, because their digits have different weights. First the number with the smaller exponent is rewritten with the larger one, $3.5200 \times 10^{1} = 0.0352 \times 10^{3}$, and then the mantissas are added: $6.2100 + 0.0352 = 6.2452$, giving $6.2452 \times 10^{3}$.

Binary floating-point addition and subtraction follow the same plan in four steps.

1. Shift the mantissa of the number with the smaller exponent right by $n = |E'_A - E'_B|$ places.
2. Set the exponent of the result to the larger exponent.
3. Add or subtract the mantissas and determine the sign of the result.
4. Normalize the result if necessary, and round it.

A **leading-zeros detector** handles step 4. It counts the zeros in front of the first 1 of the result, which tells how far to shift left; a carry out of the top tells it to shift right by one place instead.

**Example: $13.25 + 3.5$.** $A = 13.25 = 1.10101 \times 2^{3}$, with $E'_A = 130$, and $B = 3.5 = 1.11 \times 2^{1}$, with $E'_B = 128$.

1. $n = 130 - 128 = 2$, so B's mantissa moves 2 places right: $1.11 \to 0.0111$.
2. The result's exponent is $E' = 130$.
3. Both numbers are positive and the operation is an add, so the mantissas are added and the sign is 0:

$$
\begin{aligned}
&\phantom{+\,}1.10101\\
&+\,0.01110\\
&=10.00011
\end{aligned}
$$

4. The sum has two bits before the point. One right shift gives $1.000011$ and the exponent becomes $E' = 131$.

The result is $1.000011 \times 2^{4} = 16.75$, whose word is 41860000 in hex. That is the word the processor's own adder produced in the fifth line of the program output above.

<ArkitekReplay input="verify/arkitek/add-13-25.json" label="Replay 13.25 + 3.5 in the floating-point lab" />

**Example: $6.5 - 5.75$.** $A = 6.5 = 1.1010 \times 2^{2}$ and $B = 5.75 = 1.0111 \times 2^{2}$, both with $E' = 129$, so $n = 0$ and nothing shifts. Subtracting the mantissas gives

$$
1.1010 - 1.0111 = 0.0011.
$$

The leading-zeros detector finds 3 zeros before the first 1, so the mantissa moves 3 places left and $E'$ drops to $126$. The result is $1.1000 \times 2^{-1} = 0.11_2 = 0.75$, which is correct.

Subtracting two nearly equal numbers cancels their leading bits, an effect called **cancellation**. The left shift that follows pulls new bits in at the right-hand end. Here they were zeros and the answer was exact, but in general the correct bits are the ones that were shifted out during alignment, and [the section on guard bits](#guard-bits) shows how the hardware keeps them.

### The adder unit {#adder-unit}

Figure 2 shows the hardware that performs these steps, following the textbook design, with the values of $13.25 + 3.5$ written in.

![Block diagram of a floating-point add and subtract unit with the values of 13.25 plus 3.5. On the left, an 8-bit subtractor computes n = 130 minus 128 = 2 with sign 0, a multiplexer picks E prime = 130, and a control block takes the signs of A and B, the operation and the sign of n and outputs add with result sign 0. On the right, a swap network sends MA = 1.10101 straight to the mantissa adder and MB = 1.11 to a shifter, which shifts it right 2 places to 0.0111; the mantissa adder outputs 10.00011; a leading-zeros detector outputs X = minus 1, meaning one right shift; a second subtractor computes E prime R = 130 minus minus 1 = 131, and a normalize and round block outputs the mantissa 1.000011. The result is 41860000 in hex, 16.75.](figures/fp-adder.svg)

*Figure 2. A floating-point add and subtract unit computing $13.25 + 3.5$. The exponent path is on the left, the mantissa path on the right.*

An 8-bit subtractor computes $E'_A - E'_B$. The sign of that difference tells the **SWAP** network which mantissa belongs to the number with the smaller exponent; that one goes through the **SHIFTER**, which shifts it right by $n$ places, while the other goes straight to the mantissa adder/subtractor, which is the [add-subtract unit](/computer-arithmetic-from-fast-adders-to-floating-point#add-sub-unit) of the adder chapter made wide enough for the mantissa. A multiplexer picks the larger exponent. A small **control** network looks at the two signs, the operation and the sign of the exponent difference and decides whether the mantissas are added or subtracted, and what the result's sign is. For example, if $A$ is negative, $B$ is positive and the operation is $A - B$, the magnitudes are added and the result is negative. The leading-zeros detector produces the shift count $X$ (negative for a right shift), a second subtractor computes $E'_R = E' - X$, and the normalize-and-round block shifts and rounds the mantissa.

> [!ARKITEK] Practice in Arkitek
> - [Normalising a result](arkitek:topic/fp-normalise) slides a sum's bits right after a carry and left after a cancellation, and shows a leading-zero anticipator predicting the count.
> - [The floating-point adder datapath](arkitek:topic/fp-adder-hw) runs operands through the adder's blocks, with a delay for each block and the clock you get from cutting it into pipeline stages.
> - [A subtraction that cancels](arkitek:exercise/fp10-x-sub-cancel) asks for the result and the flags of 3.25 − 3.125 in half precision.

## Multiplying and dividing {#multiply-divide}

Multiplication and division need no alignment, so they are simpler than addition. For a product, add the exponents and subtract the bias once, multiply the mantissas and normalize. Each stored exponent contains the bias 127, so their sum contains it twice, and one copy must be removed:

$$
E'_R = E'_A + E'_B - 127.
$$

For $7 \times 0.75$, $7 = 1.11 \times 2^{2}$ has $E' = 129$ and $0.75 = 1.1 \times 2^{-1}$ has $E' = 126$. Then $E'_R = 129 + 126 - 127 = 128$ and the mantissa product is $1.11 \times 1.1 = 10.101$. One right shift gives $1.0101$ with $E' = 129$, which is $1.0101_2 \times 2^{2} = 5.25$.

For a quotient the rule is reversed: subtract the exponents and add the bias back, because it cancels in the difference, then divide the mantissas and normalize.

$$
E'_R = E'_A - E'_B + 127.
$$

For $5.25 / 0.75$, $E'_R = 129 - 126 + 127 = 130$ and $1.0101 / 1.1 = 0.111$. One left shift gives $1.11$ with $E' = 129$, which is $7$.

The sign of a product or quotient is $S_A \oplus S_B$. Two mantissas in $[1, 2)$ have a product in $[1, 4)$, so a product needs at most one right shift; their quotient lies between $\tfrac{1}{2}$ and 2, so a quotient needs at most one left shift. The mantissa product of two 24-bit mantissas is formed by an integer [multiplier](/multiplication-and-booth) as a 48-bit product, and the quotient by an integer [divider](/integer-division#non-restoring); in both cases the bits beyond the 23rd fraction bit decide the rounding.

<Quiz id="q3" />

> [!DEEPER] Going deeper: fused multiply-add
>
> Many programs compute $a \times b + c$, for example in dot products and polynomial evaluation. A **fused multiply-add** (FMA) instruction keeps the full 48-bit product, adds $c$ to it and rounds once, where a separate multiply and add round twice. The result is often more accurate, and $a \times b - p$ with $p$ the rounded product gives the exact rounding error of the multiplication, which is the basis of several extended-precision tricks. RISC-V has `fmadd.s`, `fmsub.s`, `fnmadd.s` and `fnmsub.s` (and `.d` forms) with three source registers; MIPS added fused forms such as `maddf.s` in Release 6. Because FMA rounds differently, a compiler may only contract `a * b + c` into an FMA when the language rules allow it, and the same C source can give results that differ in the last bit between builds.

## Guard, round and sticky bits {#guard-bits}

Alignment shifts a mantissa right, and the bits that fall off the end are lost unless the hardware keeps them. The toy example below shows why it must. Take a mantissa with only 4 fraction bits, $A = 8 = 1.0000 \times 2^{3}$ and $B = 1.4375 = 1.0111 \times 2^{0}$. The exact difference is $A - B = 6.5625$.

**Without extra bits.** B is shifted 3 places right, which leaves $0.0010$; the bits $111$ fall off. Then $1.0000 - 0.0010 = 0.1110$, and one left shift gives $1.1100 \times 2^{2} = 7$, an error of $0.4375$.

**With three extra bits.** The adder keeps three more positions to the right of the mantissa, called **G**, **R** and **S** for guard, round and sticky. Now B's bits $111$ survive in them:

$$
\begin{aligned}
&\phantom{-\,}1.0000\ 000\\
&-\,0.0010\ 111\\
&=0.1101\ 001
\end{aligned}
$$

One left shift gives $1.1010$ followed by $01$. The first bit after the LSB is 0, so the result is rounded down to $1.1010 \times 2^{2} = 6.5$, which is the number of this format closest to 6.5625.

Three extra bits are enough for every operation. G and R are simply the first two bits shifted out past the LSB. S is the OR of every bit shifted out after them, so it records whether anything nonzero was lost further right. S starts at 0, and once a 1 passes through it, it stays 1; that is why it is called sticky. Figure 3 follows the three bits while $1.0111$ is shifted right 5 places, one place at a time.

![A table with six rows, start and shifts 1 to 5, showing the mantissa 1.0111 moving right one place per row, with three extra cells G, R and S on the right. Each shift moves the mantissa's last bit into G and G into R, and ORs the old R into S. After shift 3, S becomes 1 and is highlighted, and it stays 1. After shift 5 the mantissa is 0.0000 with G = 1, R = 0 and S = 1; the exact bits after the LSB are 10111, of which G and R are the first two and S is the OR of the last three.](figures/grs-shift.svg)

*Figure 3. Shifting $1.0111$ right 5 places. G and R hold the first two bits shifted out; S keeps the OR of all the rest.*

After five shifts the exact bits beyond the LSB are $10111$. The hardware keeps only $G = 1$, $R = 0$ and $S = 1$, and that is all rounding needs: G = 1 says the lost part is at least half an LSB, and S = 1 says it is more than half.

> [!DEEPER] Going deeper: why three extra bits are enough
>
> Consider an effective subtraction, the hard case. If the exponents differ by 2 or more, the aligned smaller mantissa is below $\tfrac{1}{2}$, so the difference is above $\tfrac{1}{2}$ and needs at most one left shift. That shift moves G into the LSB, and R and S still describe what lies beyond it, which is all that rounding needs. If the exponents differ by 0 or 1, at most one bit leaves the mantissa during alignment and G holds it exactly. Any long left shift after a cancellation then pulls in only that bit and zeros, so the result is exact and nothing needs rounding. An addition needs at most one right shift, and G, R and S follow it as in Figure 3. In every case the rounding step sees the first removed bit and whether anything after it was nonzero. Round to nearest even needs exactly that, and the directed modes need only to know whether anything at all was removed, which is $G \lor R \lor S$.

The program below models this adder for small formats: it aligns with or without the extra bits, adds or subtracts, normalizes and rounds to nearest even. Its lines are the toy example above and the two problems that follow.

<details><summary>Full program: the toy adder</summary>

```c title="toyadd.c"
#include <stdio.h>
#include <math.h>

/* A + B or A - B for positive normal numbers of a toy format with f
   fraction bits; A's exponent ea is at least B's exponent eb. ma and mb
   are the stored fractions M. The adder keeps g extra bits on the right:
   0 (none), 2 (G and R) or 3 (G, R and the sticky bit S). */
static double toy(int f, int ea, unsigned ma, int eb, unsigned mb,
                  int sub, int g) {
    unsigned a = ((1u << f) | ma) << g, b = ((1u << f) | mb) << g;
    for (int i = 0; i < ea - eb; i++) {        /* 1. align B */
        unsigned lost = b & 1;
        b >>= 1;
        if (g == 3) b |= lost;                 /* S keeps any lost 1 */
    }
    int e = ea;                                /* 2. larger exponent */
    unsigned s = sub ? a - b : a + b;          /* 3. add or subtract */
    if (s >> (f + 1 + g)) {                    /* 4. carry out: right 1 */
        unsigned lost = s & 1;
        s >>= 1;
        e++;
        if (g == 3) s |= lost;
    }
    while (s && !(s >> (f + g))) {             /*    leading 0s: left */
        s <<= 1;
        e--;
    }
    unsigned keep = s >> g, rest = s & ((1u << g) - 1);
    unsigned half = (1u << g) >> 1;            /* 5. round to nearest even */
    if (g && (rest > half || (rest == half && (keep & 1))))
        keep++;
    if (keep >> (f + 1)) {                     /*    rounding carried out */
        keep >>= 1;
        e++;
    }
    return ldexp(keep, e - f);
}

int main(void) {
    /* 4 fraction bits: 1.0000 x 2^3 - 1.0111 x 2^0 */
    printf("8 - 1.4375,          none:  %g\n", toy(4, 3, 0x0, 0, 0x7, 1, 0));
    printf("8 - 1.4375,          G R S: %g\n", toy(4, 3, 0x0, 0, 0x7, 1, 3));
    /* 6 fraction bits: 1.111011 x 2^3 + 1.100101 x 2^-1 */
    printf("15.375 + 0.7890625,  G R S: %g\n", toy(6, 3, 0x3B, -1, 0x25, 0, 3));
    printf("15.375 + 0.7890625,  G R:   %g\n", toy(6, 3, 0x3B, -1, 0x25, 0, 2));
    /* 6 fraction bits: 1.000000 x 2^1 - 1.111111 x 2^0 */
    printf("2 - 1.984375,        G R S: %g\n", toy(6, 1, 0x00, 0, 0x3F, 1, 3));
    printf("2 - 1.984375,        none:  %g\n", toy(6, 1, 0x00, 0, 0x3F, 1, 0));
    return 0;
}
```

</details>

```text output-of="toyadd.c"
8 - 1.4375,          none:  7
8 - 1.4375,          G R S: 6.5
15.375 + 0.7890625,  G R S: 16.25
15.375 + 0.7890625,  G R:   16
2 - 1.984375,        G R S: 0.015625
2 - 1.984375,        none:  0.03125
```

**Problem.** In the toy format, $A$ is `0 10010 111011` and $B$ is `0 01110 100101`. Compute $A + B$ rounded to nearest even, (a) with the three bits G, R and S, and (b) with only G and R. Which answer is correct?

> [!SOLUTION] Show solution
>
> 1. $E'_A = 18$, so $A = 1.111011 \times 2^{3} = 15.375$. $E'_B = 14$, so $B = 1.100101 \times 2^{-1} = 0.7890625$.
> 2. $n = 18 - 14 = 4$. B's mantissa moves 4 places right and the bits $0101$ fall out: $G = 0$, $R = 1$, and $S$ is the OR of the last two bits, 1. The aligned B is $0.000110\ 011$.
> 3. Add: $1.111011\ 000 + 0.000110\ 011 = 10.000001\ 011$. A carry has come out of the top.
> 4. Shift right one place and set $E' = 19$. The old LSB (1) moves into G, the old G (0) into R, and S becomes the OR of the old R and S, which is 1. The mantissa is $1.000000$ with $GRS = 101$.
> 5. G = 1 and S = 1, so the lost part is more than half an LSB: round up to $1.000001 \times 2^{4} = 16.25$, the word `0 10011 000001`.
> 6. With only G and R, the aligned B is $0.000110\ 01$, the sum is $10.000001\ 01$, and the right shift pushes the R bit, a 1, off the end because there is no third position. What remains is $G = 1$, $R = 0$: it looks like an exact tie, the LSB is 0, and the result stays at $16.0$.
> 7. The exact sum is $16.1640625$. It is $0.0859375$ from 16.25 and $0.1640625$ from 16, so (a) is correct. The sticky bit remembered that a 1 had been lost, and without it the tie test was fooled.

**Problem.** In the toy format, $A$ is `0 10000 000000` and $B$ is `0 01111 111111`. Compute $A - B$ (a) with guard bits and (b) without any, and (c) give the word of $B - A$.

> [!SOLUTION] Show solution
>
> 1. $A = 1.000000 \times 2^{1} = 2$ and $B = 1.111111 \times 2^{0} = 1.984375$; $n = 1$.
> 2. With guard bits, B shifted one place is $0.111111\ 100$: the bit that fell out is kept in G.
> 3. $1.000000\ 000 - 0.111111\ 100 = 0.000000\ 100$. Every mantissa bit is 0 and only G holds a 1.
> 4. The leading-zeros detector counts 7 zeros, so the result moves 7 places left and $E' = 16 - 7 = 9$. The result is $1.000000 \times 2^{-6} = 0.015625$, which is exact.
> 5. Without guard bits the 1 shifted out of B is lost, and $1.000000 - 0.111111 = 0.000001$. Six left shifts give $E' = 10$ and the result $2^{-5} = 0.03125$, twice the correct answer: a 100 % error.
> 6. B has the smaller exponent, so the hardware still computes A's mantissa minus the shifted B's mantissa and sets the sign to 1. This works because $B - A = -(A - B)$: the magnitude is the same and only the sign changes. The word is `1 01001 000000`.
> 7. The lost bit sat below the LSB, so dropping it looked harmless; cancellation then shifted it back into the result. One guard bit was enough here, and the three bits handle every case.

<Quiz id="q4" />

## Chopping, von Neumann rounding and rounding {#truncation}

After normalization the mantissa has more bits than the format can store, and the extra bits must go. There are three classic ways to remove them. Take 6-bit fractions cut to 3 bits; the bits to remove are the last three.

- **Chopping** drops the extra bits. The error lies between 0 and almost 1 LSB, always in the same direction (toward zero), so chopping is **biased**: on average it makes results too small in magnitude.
- **Von Neumann rounding** drops the extra bits and, if any of them was 1, sets the LSB to 1. The error lies between $-1$ and $+1$ LSB and is symmetric, so the method is unbiased. It needs no addition, only an OR into the last bit.
- **Rounding** adds 1 to the LSB when the first removed bit is 1, so the result is the nearest value and the error is at most half an LSB. When the removed bits are exactly $100$, the value is a **tie**, exactly halfway; the tie is broken toward the neighbour whose LSB is 0 (the **even** one), which keeps the method unbiased.

| 6 bits | chopping | von Neumann | rounding |
|:--|:-:|:-:|:-:|
| 0.011010 | 0.011 | 0.011 | 0.011 |
| 0.010110 | 0.010 | 0.011 | 0.011 |
| 0.101100 | 0.101 | 0.101 | 0.110 (tie, to even) |
| 0.110100 | 0.110 | 0.111 | 0.110 (tie, already even) |
| 0.111000 | 0.111 | 0.111 | 0.111 |

Rounding is the most accurate of the three and the IEEE default, but it costs the most: it needs an addition, and the carry from that addition can run all the way through the mantissa and force one more normalization.

### Round to nearest even with G, R and S {#grs-rule}

The hardware decides with the three extra bits alone.

- If $G = 0$, the removed part is less than half an LSB: drop G, R and S.
- If $G = 1$ and $R$ or $S$ is 1, it is more than half: add 1 to the LSB.
- If $G = 1$ and $R = S = 0$, it is exactly half, a tie: choose the neighbour whose LSB is 0.

![A number line between two neighbouring representable values, the chopped value on the left and the chopped value plus one LSB on the right, with the halfway point marked in the middle. The left half is labelled G = 0, round down; the right half is labelled G = 1 and R or S = 1, round up; the midpoint is labelled G = 1, R = S = 0, a tie that goes to the neighbour with LSB 0. Below, three examples: 1.0110 followed by 100 stays 1.0110 because its LSB is already 0; 1.0111 followed by 100 becomes 1.1000; 1.1111 followed by 110 rounds up to 10.0000 and is renormalized to 1.0000 with the exponent increased by 1.](figures/rne.svg)

*Figure 4. Round to nearest even decided by G, R and S, with three examples in a 4-bit fraction.*

In Figure 4, $1.0110$ followed by $100$ is a tie whose LSB is already 0, so it stays. $1.0111$ followed by $100$ is also a tie, but its LSB is 1, so 1 is added and the result is $1.1000$. $1.1111$ followed by $110$ rounds up, and the carry runs through every bit to give $10.0000$, which must be shifted right once more to $1.0000$ with the exponent increased by 1.

**Problem.** (a) Cut 0.6 to 4 fraction bits by chopping, von Neumann rounding and rounding, and give each error. (b) Cut 0.011100 and 0.010001 to 3 bits by the same three methods. (c) Can the three methods ever give three different results?

> [!SOLUTION] Show solution
>
> 1. Doubling 0.6 gives 1.2, 0.4, 0.8, 1.6 and then 0.6 again, so $0.6 = 0.\overline{1001}_2$ and the bits after the fourth are $1001\ldots$
> 2. Chopping gives $0.1001$. Von Neumann sets the LSB to 1, but it already is 1, so it also gives $0.1001$. Rounding sees a first removed bit of 1 with more 1s after it and gives $0.1010$.
> 3. $0.1001_2 = 0.5625$, an error of $-0.0375$; $0.1010_2 = 0.625$, an error of $+0.025$, the smaller one.
> 4. 0.011100: chopping and von Neumann give $0.011$ (the LSB is already 1). The removed bits $100$ are a tie with an odd LSB, so rounding gives $0.100$.
> 5. 0.010001: chopping gives $0.010$. A removed bit is 1 and the LSB is 0, so von Neumann gives $0.011$. The first removed bit is 0, so rounding gives $0.010$.
> 6. (c) Never. Von Neumann differs from chopping only when the LSB is 0, and then it gives the chopped value plus 1 LSB. Rounding also gives either the chopped value or the chopped value plus 1 LSB. So there are at most two different results.
> 7. Von Neumann rounding sets the LSB; it never adds. On 0.6 it changed nothing, and on the tie $0.011100$ it stayed put while rounding went up.

**Problem.** In the toy format (bias 15), $A$ is `0 10001 101000` and $B$ is `1 01100 011000`. Compute $A \times B$ and $A / B$ rounded to nearest even, and give both words.

> [!SOLUTION] Show solution
>
> 1. $A = 1.101 \times 2^{2} = 6.5$ and $B = -1.011 \times 2^{-3} = -0.171875$.
> 2. Product exponent: $E' = 17 + 12 - 15 = 14$.
> 3. Mantissas: $1.101 \times 1.011 = 10.001111$, that is $1.625 \times 1.375 = 2.234375$.
> 4. Normalize: one right shift gives $1.0001111$ and $E' = 15$. After 6 fraction bits come $G = 1$, $R = 0$, $S = 0$: a tie. The LSB is 1, so round up to $1.001000$.
> 5. The sign is $0 \oplus 1 = 1$. The product is `1 01111 001000`, which is $-1.125$; the exact product is $-1.1171875$.
> 6. Quotient exponent: $E' = 17 - 12 + 15 = 20$.
> 7. Mantissas: $1.101 / 1.011 = 13/11 = 1.0010111010\ldots_2$, already normalized.
> 8. After 6 fraction bits come $G = 1$, $R = 0$ and further 1s, so $S = 1$: round up to $1.001100$.
> 9. The quotient is `1 10100 001100`, which is $-1.1875 \times 2^{5} = -38$; the exact quotient is about $-37.818$.
> 10. Forgetting the bias gives nonsense. $17 + 12 = 29$ counts it twice; after the same normalization $E' = 30$ and the word is `1 11110 001000`, which is $-36864$. $17 - 12 = 5$ loses the bias. Chopping the tie in step 4 would give $-1.109375$.

<Quiz id="q5" />

> [!ARKITEK] Practice in Arkitek
> - [Guard, round and sticky](arkitek:topic/fp-grs) walks all eight G, R, S patterns for an even and an odd last bit and shows what each rounding mode does with them, then a rounding that carries out of the mantissa.
> - [A tie with an odd last bit](arkitek:exercise/fp10-x-grs-rne) asks what round to nearest even does at an exact tie when the last kept mantissa bit is odd.
> - [An addition with sticky bits](arkitek:exercise/fp10-x-add-sticky) asks for the G, R and S bits, the result and the flags of a single-precision sum of a large and a tiny number.

## Rounding makes addition non-associative {#order}

Every floating-point operation rounds its own result, so the order of operations can change the answer. Take $a = 2^{24} = 16777216$. In single precision the mantissa has 24 bits, so at $2^{24}$ the LSB is worth $2^{24-23} = 2$ and only even integers are representable.

- $2^{24} + 1$ lies exactly halfway between $2^{24}$ and $2^{24} + 2$. The tie goes to the even mantissa, $2^{24}$, so the 1 is lost.
- $2^{24} + 3 = 16777219$ lies halfway between 16777218 and 16777220. The mantissa of 16777220 ends in 0, so that is the result.
- $(2^{24} + 1) + 1$ loses each 1 separately and stays at 16777216, while $2^{24} + (1 + 1)$ adds 2 and gives 16777218.

```c title="fporder.c"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <fenv.h>

static void word(const char *name, float f) {
    uint32_t w;
    memcpy(&w, &f, sizeof w);
    printf("%-19s= %.9g = %08X hex\n", name, f, (unsigned)w);
}

int main(void) {
    volatile float a = 0x1p24f, big = 0x1p25f, one = 1.0f, three = 3.0f;
    volatile double B = 0x1p25, C = 3.0;

    printf("2^24 + 1           = %.0f\n", a + one);
    printf("2^24 + 3           = %.0f\n", a + three);
    printf("(2^24 + 1) + 1     = %.0f\n", (a + one) + one);
    printf("2^24 + (1 + 1)     = %.0f\n", a + (one + one));
    printf("(2^25 - 2^25) + 3  = %.0f\n", (big + -big) + three);
    printf("2^25 + (-2^25 + 3) = %.0f\n", big + (-big + three));
    printf("same, in double    = %.0f\n", B + (-B + C));
    word("1/3 to nearest", one / three);
    fesetround(FE_TOWARDZERO);             /* change the rounding mode */
    word("1/3 toward zero", one / three);
    fesetround(FE_TONEAREST);
    return 0;
}
```

```text output-of="fporder.c"
2^24 + 1           = 16777216
2^24 + 3           = 16777220
(2^24 + 1) + 1     = 16777216
2^24 + (1 + 1)     = 16777218
(2^25 - 2^25) + 3  = 3
2^25 + (-2^25 + 3) = 4
same, in double    = 3
1/3 to nearest     = 0.333333343 = 3EAAAAAB hex
1/3 toward zero    = 0.333333313 = 3EAAAAAA hex
```

Floating-point addition is therefore not associative, and a compiler may not reorder a sum of floats unless it is told that exact results do not matter. The fifth and sixth lines show a starker case, worked bit by bit in the next problem. The last two lines belong to [the next section](#rounding-modes).

**Problem.** In single precision let $a = 2^{25}$, $b = -2^{25}$ and $c = 3$. (a) Compute $(a + b) + c$ and $a + (b + c)$. (b) What changes in double precision?

> [!SOLUTION] Show solution
>
> 1. $(a + b) + c$: $a + b$ is exactly 0, and $0 + 3 = 3$.
> 2. $b + c$: $E'_b = 152$ and $E'_c = 128$, so $n = 24$. Shifting $1.1_2$ (which is 3) right 24 places moves its two 1 bits into G and R: the aligned c is $0.000\ldots0$ with $GRS = 110$.
> 3. The signs differ, so the magnitudes are subtracted: $1.000\ldots0\ 000 - 0.000\ldots0\ 110 = 0.111\ldots1\ 010$, with 23 ones after the point.
> 4. One left shift normalizes it. The mantissa now ends in 0 and the extra bits are $100$: a tie with an even LSB, so the mantissa stays.
> 5. So $b + c = -33554428$. The exact $-33554429$ lies halfway between $-33554428$ and $-33554430$, because the spacing near $2^{25}$ is 2, and $33554428$ has the even mantissa.
> 6. Then $a + (b + c) = 33554432 - 33554428 = 4$. The two orders give 3 and 4.
> 7. In double precision the mantissa has 53 bits, $-33554429$ is exactly representable, and both orders give 3. More precision moves the problem to larger numbers; it does not remove it.

<ArkitekReplay input="verify/arkitek/tie-minus-2p25-plus-3.json" label="Replay −2^25 + 3 in the floating-point lab" />

<Quiz id="q6" />

## The IEEE rounding modes {#rounding-modes}

Round to nearest even is the default, but the standard defines other **rounding modes** that a program can select. The **directed** modes always round in one direction, which is what interval arithmetic needs: computing a lower bound rounded down and an upper bound rounded up gives an interval guaranteed to contain the exact answer. The table applies each mode to $\pm 16777217$, which falls halfway between two single-precision numbers.

| mode | rule | $+16777217$ | $-16777217$ |
|:--|:--|:-:|:-:|
| RNE, to nearest, ties to even | nearest; a tie goes to the even LSB | 16777216 | $-16777216$ |
| RTZ, toward zero | chop | 16777216 | $-16777216$ |
| RDN, toward $-\infty$ | round down | 16777216 | $-16777218$ |
| RUP, toward $+\infty$ | round up | 16777218 | $-16777216$ |
| RMM, to nearest, ties away | nearest; a tie goes away from zero | 16777218 | $-16777218$ |

The first four are the modes of the original 1985 standard. The 2008 revision added round to nearest with ties away from zero, which RISC-V offers for binary formats as RMM. Chopping is RTZ, and on a positive number RTZ and RDN agree.

<ArkitekReplay input="verify/arkitek/two24-plus-1.json" label="Replay 2^24 + 1 in all five modes" />

The last two lines of `fporder.c` divide 1 by 3 in two modes. In binary $1/3 = 0.010101\ldots$, and after the 24th mantissa bit the removed part starts with 1 and has more 1s after it. Round to nearest therefore adds 1 to the LSB and gives 3EAAAAAB in hex, while round toward zero chops and gives 3EAAAAAA; the two words differ only in their last bit.

In RISC-V the rounding mode lives in two places. The 3-bit field `frm` of the floating-point control and status register `fcsr` holds the current dynamic mode, and every arithmetic instruction also has its own 3-bit `rm` field. The encodings are 000 RNE, 001 RTZ, 010 RDN, 011 RUP and 100 RMM, and the value 111 in an instruction means use `frm`. A single instruction can therefore round in a fixed mode without touching the global setting. MIPS keeps a 2-bit `RM` field in its control register and offers the four modes of the 1985 standard.

> [!ARKITEK] Practice in Arkitek
> - [The five rounding modes](arkitek:topic/fp-modes) marks each mode's choice between the two neighbours of a value on a number line.
> - [Five ways to round, and the three bits that decide](arkitek:lesson/fp10-modes) compares the modes on the same values and ends with a lab that hunts for ties.
> - [A negative tie in five modes](arkitek:exercise/fp10-x-round-tie) asks for the result of a half-precision tie in all five modes.

## Overflow and underflow after normalizing {#overflow-underflow}

The exponent rules for multiplication and division give a first estimate of the result's exponent, but normalization can still move it by one, and rounding can carry it one place further. Overflow is therefore decided on the normalized, rounded result. For underflow, IEEE 754 lets the hardware detect tininess either before or after rounding (x86 and RISC-V after, Arm before); the choice matters only for a result that rounds up to $2^{-126}$. The last three lines of the flags program show what happens at the edges.

**Problem.** In single precision let $y = 1.5 \times 2^{-31}$. Find the stored exponent before and after normalization, the word and the flags for (a) $2^{97} / y$, (b) $2^{98} / y$ and (c) $p \times q$ with $p = 2^{-75}$ and $q = 1.5 \times 2^{-75}$.

> [!SOLUTION] Show solution
>
> 1. Stored exponents: $2^{97}$ has 224, $2^{98}$ has 225, $y$ has 96, and $p$ and $q$ both have 52.
> 2. (a) $E' = 224 - 96 + 127 = 255$, which is the infinity code, so it looks like an overflow. But the mantissa quotient $1 / 1.1_2 = 0.101010\ldots_2$ is less than 1, so one left shift normalizes it and $E'$ becomes 254, inside the normal range.
> 3. After the 23 fraction bits, $G = 1$, $R = 0$ and $S = 1$, so the result rounds up. The word is 7F2AAAAB in hex, about $2.27 \times 10^{38}$, and only inexact is raised.
> 4. (b) $E' = 225 - 96 + 127 = 256$ before and 255 after normalization. Normal numbers stop at 254, so the result overflows: $+\infty$ (7F800000), with overflow and inexact raised.
> 5. (c) $E' = 52 + 52 - 127 = -23$, far below 1, so the result underflows. The exact product is $1.5 \times 2^{-150} = 0.75 \times 2^{-149}$.
> 6. Denormals are spaced $2^{-149}$ apart, and $0.75$ of a spacing is closer to 1 spacing than to 0. The result is the smallest denormal, 00000001, with underflow and inexact raised. Writing 0 here ignores gradual underflow.

The value delivered on overflow depends on the rounding mode. Rounding to nearest, or rounding toward the overflowing side, gives infinity; rounding toward zero, or away from the overflowing side, gives the largest finite number. For case (b), RTZ and RDN deliver 7F7FFFFF, which is `FLT_MAX`, while RNE, RUP and RMM deliver $+\infty$. Both raise overflow and inexact.

<ArkitekReplay input="verify/arkitek/overflow-2p98.json" label="Replay 2^98 / (1.5 × 2^−31) in all five modes" />

<Quiz id="q7" />

## Floating point in RISC-V and MIPS {#risc-v-mips}

The RISC-V F extension adds 32 floating-point registers, `f0` to `f31`, with instructions such as `flw` and `fsw` (load and store), `fadd.s`, `fsub.s`, `fmul.s`, `fdiv.s` and `fsqrt.s`, comparisons such as `flt.s` that write an integer register, and `fmv.x.w` and `fmv.w.x`, which copy a word between the integer and floating-point registers without converting it. The D extension widens the registers to 64 bits and adds the `.d` forms. The register `fcsr` holds `frm` in bits 7 to 5 and the five flags `fflags` in bits 4 to 0: NV (invalid), DZ (divide by zero), OF, UF and NX (inexact), with NX in bit 0.

Two design choices stand out. First, RISC-V never traps on a floating-point exception; the standard permits that, and software reads `fflags` when it cares. Second, any arithmetic operation that produces a NaN produces the single **canonical NaN**, 7FC00000 in hex, whatever NaNs went in; moves, loads, stores and sign injection pass NaN bits through unchanged. The routine below divides 1 by 3 in the dynamic mode and in RTZ, divides 0 by 0, and stores the three words and the flags.

```asm title="rvdiv.S"
rv_div:                          # a0 points to four words
    li       t0, 0x3F800000      # bits of 1.0
    fmv.w.x  fa0, t0
    li       t0, 0x40400000      # bits of 3.0
    fmv.w.x  fa1, t0
    fsflags  zero                # clear NV DZ OF UF NX
    fdiv.s   ft0, fa0, fa1       # mode from frm: round to nearest even
    fdiv.s   ft1, fa0, fa1, rtz  # this one rounds toward zero
    fmv.w.x  ft2, zero           # +0.0
    fdiv.s   ft3, ft2, ft2       # 0 / 0
    fmv.x.w  t1, ft0
    sw       t1, 0(a0)
    fmv.x.w  t1, ft1
    sw       t1, 4(a0)
    fmv.x.w  t1, ft3
    sw       t1, 8(a0)
    frflags  t1                  # the five flags, NV in bit 4
    sw       t1, 12(a0)
    ret
```

> [!REALRUN] On a real machine
>
> Called from a small C program that prints the four words, built with the RISC-V GNU toolchain and run under the QEMU RISC-V emulator, the routine gives:
>
> ```text
> 1/3 nearest    3EAAAAAB
> 1/3 toward 0   3EAAAAAA
> 0/0            7FC00000
> fflags         11 (NV DZ OF UF NX = 10001)
> ```
>
> The two quotients match the x86 run of `fporder.c` bit for bit, as IEEE 754 requires. The NaN is the canonical 7FC00000, with the sign bit clear, where x86 produced FFC00000. The flags show NV from $0/0$ and NX from the rounded divisions, and the program continued normally after the invalid operation.

MIPS puts floating point in **coprocessor 1**, with registers `$f0` to `$f31` and instructions such as `add.s`, `mul.s` and `div.s` (and `.d`). Its control and status register holds the 2-bit rounding mode, the sticky flags, a set of **enable** bits and the cause of the last exception. Setting an enable bit makes the matching exception trap, the interrupt-style handling described in [the flags section](#flags), so MIPS supports both styles. A compiler for MIPS turns `return a / b;` for floats into `jr $ra` followed by `div.s $f0, $f12, $f14`; the divide sits in the [branch delay slot](/memory-and-branch-delays#delayed-branch) and runs before the return takes effect. A divide takes many cycles in a pipeline, and [exceptions and multicycle operations](/exceptions-and-long-latency-pipelines#out-of-order-completion) explains how the MIPS floating-point pipeline keeps exceptions precise.

<Quiz id="q8" />

The [next chapter](/design-an-alu) designs an integer ALU for a small processor; the floating-point unit of this chapter would sit beside it, built from the same adders, shifters, multipliers and dividers.

## Sources {#sources}

- C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th edition, McGraw-Hill, 2012, section 9.7 and problems 9.21 to 9.23.
- IEEE Standard for Floating-Point Arithmetic, IEEE Std 754-2019 (and the 1985 and 2008 editions).
- The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA, chapters on the F and D extensions.
- MIPS32 Architecture for Programmers, Volume I and Volume II (the floating-point unit and coprocessor 1).
- D. Goldberg, "What Every Computer Scientist Should Know About Floating-Point Arithmetic", ACM Computing Surveys 23(1), 1991.
