---
title: "Floating-Point Numbers: IEEE 754 from the Inside"
slug: "know-your-floats-better"
date: "2023-12-31T00:58:54.961Z"
updated: "2026-12-13"
description: "How float and double store a number as sign, exponent and fraction bits, why 0.1 cannot be stored exactly, and how to print, compare and choose floating-point values in C."
tags: [c-programming, floating-point, ieee-754, float, double, rounding, nan, machine-epsilon]
series: "c-programming"
series_order: 9
teaches: [ieee754-layout, biased-exponent, normalized-vs-subnormal, decimal-to-binary-fraction, rounding-error, machine-epsilon, float-comparison-absolute-relative, nan-infinity, printf-hex-float-and-17g, type-punning-union-memcpy, float-vs-double-choice]
mentions: [float-h, hidden-bit, ulp, round-to-nearest-even, gradual-underflow, signed-zero, non-associativity, flt-eval-method, default-argument-promotions, hex-float-literals, strict-aliasing, unions, bitwise-shift-and-mask, nextafter, linking-libm, fast-math, long-double-x87, integer-cents]
prerequisites: [types-in-c, basic-inputoutput-channels, type-promotion-in-c]
merged_from: [know-your-floats-better, be-careful-with-floats]
---

Add 0.1 to a `double` ten times and compare the total with 1.0, and the comparison says they differ. The hardware is working correctly. The variable never held one tenth in the first place, because a `double` stores a binary fraction with 53 significant bits and one tenth has no finite binary expansion. The program starts from the nearest value it can store, and every addition rounds again.

This chapter opens up the IEEE 754 format that `float` and `double` use on practically every current machine: what each bit means, how a decimal number is encoded and rounded, how far apart neighbouring values are, and what infinity and NaN are. The practical rules follow from that picture: how to print a value so that you see what is really stored, how to compare two values, and when to choose `float` over `double`.

**Prerequisites:** [Data Types](/types-in-c) for `float`, `double` and `<float.h>`; [Talking to the Terminal](/basic-inputoutput-channels) for `printf` conversions; [Conversions](/type-promotion-in-c#usual-arithmetic-conversions) for the usual arithmetic conversions. The circuits that add and multiply these numbers are covered in [Computer Arithmetic](/computer-arithmetic-from-fast-adders-to-floating-point); this chapter takes the programmer's view.

## Sign, exponent and fraction {#layout}

Scientific notation writes a number as a sign, a few significant digits and a power of ten, as in $-1.3625 \times 10^1$. A floating-point number does the same in base 2. Every nonzero real number can be written as a sign, a number from 1 up to (but excluding) 2, and a power of two:

$$
-13.625 = -1.703125 \times 2^3
$$

IEEE 754 stores these three parts in three bit fields. A `float`, the single-precision format, has 32 bits: 1 sign bit, 8 exponent bits and 23 fraction bits. A `double`, the double-precision format, has 64 bits: 1, 11 and 52.

![The 32 bits of -13.625 split into sign 1, exponent 10000010 and fraction 10110100000000000000000, with a double's 1, 11 and 52 bit fields below](figures/float-layout.svg)

*Figure 1. The float -13.625: sign 1, exponent field 130, fraction .101101, hexadecimal C15A0000.*

> [!DEFINITION] Value of a normal float
> Let $s$ be the sign bit, $e$ the exponent field read as an unsigned number from 1 to 254, and $f$ the 23 fraction bits. The float has the value
>
> $$
> (-1)^s \times 1.f_2 \times 2^{\,e-127}
> $$
>
> where $1.f_2$ is the binary number made of a 1, a binary point and the fraction bits. A `double` works the same way with an 11-bit exponent field (1 to 2046), 52 fraction bits and 1023 in place of 127. The exponent fields made of all zeros and all ones are reserved for the values described in [Normal numbers, subnormal numbers and zero](#subnormal).

In base 2, the first digit of a normalised number is always 1, so the format does not store it. This hidden bit gives a `float` 24 significant bits from 23 stored ones, and a `double` 53 from 52; `<float.h>` names these counts `FLT_MANT_DIG` and `DBL_MANT_DIG`. The stored bits are called the fraction, and the full $1.f$ is the significand. Many books call either of them the mantissa.

### The biased exponent {#biased-exponent}

The exponent of a `float` must cover negative powers, for numbers below 1, and positive ones. IEEE 754 stores it with a bias: the field holds $e = E + 127$, where $E$ is the true exponent. Field values 1 to 254 give normal numbers with $E$ from -126 to 127.

The bias has a useful consequence. For two non-negative floats, the larger number also has the larger bit pattern when the 32 bits are read as an unsigned integer: a larger exponent field wins regardless of the fraction, and with equal exponents the larger fraction wins. Adding 1 to the bit pattern of a positive float gives the next float up. The pattern of 1.0f is `3F800000`, and `3F800001` is the next float, 1.00000011920928955078125.

**Question.** Encode 0.75 as a `float`: give the sign, the exponent field, the fraction bits and the hexadecimal pattern.

> [!SOLUTION] Show solution
> 1. The number is positive, so $s = 0$.
> 2. In binary, $0.75 = \tfrac12 + \tfrac14 = 0.11_2$. Moving the binary point one place right normalises it:
>
>    $$
>    0.11_2 = 1.1_2 \times 2^{-1}
>    $$
>
> 3. The exponent field is
>
>    $$
>    \begin{aligned}
>    e &= -1 + 127 = 126\\
>      &= 01111110_2
>    \end{aligned}
>    $$
>
> 4. The fraction is the part after the point, `1`, followed by 22 zeros.
> 5. The 32 bits are `0 01111110 10000000000000000000000`. Grouped in fours they read `0011 1111 0100 0000 ...`, which is `3F400000`.

## Looking at the bits from C {#type-punning}

To check an encoding, or to debug a numerical problem, you need the bits of a `float` as an integer. A cast does not give them. A conversion such as `(uint32_t)f` converts the value, so 13.625 would become 13, as [the conversions chapter](/type-promotion-in-c#float-int-conversions) explained. What you want instead is the object representation: the same four bytes, read as an integer. The portable way is to copy the bytes with `memcpy` from `<string.h>` into a `uint32_t`, which has the same size.

```c title="bits.c"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

void show(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    unsigned long s = bits >> 31;
    unsigned long e = (bits >> 23) & 0xFF;
    unsigned long frac = bits & 0x7FFFFF;
    printf("%-11.9g %08lX s=%lu e=%3lu f=%06lX\n",
           f, (unsigned long)bits, s, e, frac);
}

int main(void) {
    _Static_assert(sizeof(float) == 4, "size");
    show(-13.625f);
    show(123.456f);
    show(0.1f);
    show(1.0f);
    return 0;
}
```

The three lines that split the fields use two bit operators that [Truth, Logic, and Bits](/are-you-logical#bit-masks) covers in detail. `bits >> 31` shifts the pattern right by 31 places, which leaves only the sign bit. `(bits >> 23) & 0xFF` shifts the exponent field down and keeps its 8 bits, and `bits & 0x7FFFFF` keeps the low 23 bits, the fraction. The `_Static_assert` stops the compilation on a machine where a `float` is not 4 bytes. The program prints:

```text output-of="bits.c"
-13.625     C15A0000 s=1 e=130 f=5A0000
123.456001  42F6E979 s=0 e=133 f=76E979
0.100000001 3DCCCCCD s=0 e=123 f=4CCCCD
1           3F800000 s=0 e=127 f=000000
```

<SeeLink src="verify/see/bits.c" label="Step through this in See" />

The first line matches Figure 1. In the second and third lines, the value printed with 9 significant digits differs from what the source code says: `123.456f` holds 123.456001 and `0.1f` holds 0.100000001. The next section derives both by hand. With optimisation on, gcc turns this `memcpy` into a single register move, so the portable method costs nothing. See, where `unsigned long` has the same four bytes as a `float`, prints the same four lines for its version of the program.

> [!DEEPER] Going deeper: unions and pointer casts
> A union is a type whose members share the same storage ([Structures, typedef, and Unions](/you-need-structures#unions) covers it). Storing into one member and reading another reinterprets the bytes, and C permits this:
>
> <details><summary>Full program</summary>
>
> ```c title="union_pun.c"
> #include <stdio.h>
> #include <stdint.h>
>
> union pun {
>     float f;
>     uint32_t bits;
> };
>
> int main(void) {
>     union pun u;
>     u.f = -13.625f;
>     printf("%08lX\n",
>            (unsigned long)u.bits);
>     return 0;
> }
> ```
>
> </details>
>
> It prints `C15A0000`. The same code in C++ has undefined behaviour, because C++ allows reading only the member most recently stored; C++20 offers `std::bit_cast` for the purpose. The third common idiom, `*(uint32_t *)&f`, has undefined behaviour in both languages: it reads a `float` object through an lvalue of an unrelated type, which breaks the rule that compilers rely on for alias analysis (the strict aliasing rule). gcc at `-O2` with `-Wall` warns that it "will break strict-aliasing rules". `memcpy` is correct in C and C++ alike. All three methods assume that integers and floats use the same byte order, which holds on current desktop and server processors.

> [!SEE] Practice in See
> - [Looking at the bytes of a float with a union](see:example/structs/union-bytes) shows one four-byte box read as a float, as an integer and as single bytes, in little-endian order.
> - [Inside a float with a union](see:example/memory/float-bits) splits the pattern into sign, exponent and fraction and rebuilds the value by hand.

## Encoding a number by hand {#encoding-by-hand}

Interviewers like to ask for the bits of a given float, and working one out by hand is the quickest way to understand where rounding comes from. The recipe has four steps: write the number in binary, normalise it to $1.\ldots \times 2^E$, add the bias, and fit the bits after the point into the fraction field.

### An exact value: -13.625 {#exact-encoding}

1. The number is negative, so $s = 1$.
2. The integer part is $13 = 8 + 4 + 1 = 1101_2$. The fractional part is $0.625 = \tfrac12 + \tfrac18 = 0.101_2$.
3. Together, $13.625 = 1101.101_2$. Moving the point three places left normalises it:

   $$
   1101.101_2 = 1.101101_2 \times 2^3
   $$

4. The exponent field is $3 + 127 = 130 = 10000010_2$.
5. The fraction is `101101`, padded with zeros to 23 bits: `10110100000000000000000`.
6. The 32 bits `1 10000010 10110100000000000000000` grouped in fours read `1100 0001 0101 1010 0000 ...`, which is `C15A0000`, as `bits.c` printed.

Every step was exact, because 13.625 is $109/8$ and its binary expansion ends after three places.

### Decimal fractions in binary {#decimal-to-binary}

A decimal fraction converts to binary by repeated doubling. Multiply the fraction by 2; the integer part of the product, 0 or 1, is the next binary digit, and the fractional part is carried on. For 0.625 the products are 1.25, 0.5 and 1.0, giving the digits 1, 0, 1, and the process stops at zero.

For 0.1 it never stops. The products are 0.2, 0.4, 0.8, 1.6, 1.2, 0.4, and from there 0.4, 0.8, 1.6, 1.2 repeat forever:

$$
0.1 = 0.0\,0011\,0011\,0011\ldots_2
$$

The reason is the same as for $\tfrac13 = 0.333\ldots$ in decimal. A fraction $p/q$ in lowest terms has a finite binary expansion exactly when $q$ is a power of 2. One tenth has $q = 10 = 2 \times 5$, and the factor 5 makes the expansion repeat. So 0.5, 0.25, 0.375 and 0.625 are stored exactly, while 0.1, 0.2 and 0.3 are not.

To store 0.1, normalise it to $1.6 \times 2^{-4}$, so the exponent field is $-4 + 127 = 123$. The significand $1.6 = 1.1001\,1001\,1001\ldots_2$ has room for 23 fraction bits, `10011001100110011001100`, and the bits that do not fit begin `1100...`. They are worth more than half of the last kept place, so the fraction rounds up to `10011001100110011001101`, which is `4CCCCD`. The stored value is slightly above one tenth.

![A number line with the floats 3DCCCCCC and 3DCCCCCD 7.45e-9 apart, and 0.1 lying nearer the right one](figures/point-one-neighbours.svg)

*Figure 2. The exact 0.1 lies between two floats and rounds to the nearer one, 3DCCCCCD.*

### A rounded value: 123.456 {#rounded-encoding}

**Question.** Encode 123.456 as a `float` by hand. Find the stored value and the rounding error.

> [!SOLUTION] Show solution
> 1. The number is positive, so $s = 0$. The integer part is $123 = 64 + 32 + 16 + 8 + 2 + 1 = 1111011_2$.
> 2. Repeated doubling of 0.456 gives 0.912, 1.824, 1.648, 1.296, 0.592, 1.184, 0.368, and so on, so the binary digits begin `0111010...`. The first 24 of them are `011101001011110001101010`.
> 3. Together, $123.456 = 1111011.0111010010\ldots_2$. Moving the point six places left gives $1.1110110111010010\ldots_2 \times 2^6$, so the exponent field is
>
>    $$
>    \begin{aligned}
>    e &= 6 + 127 = 133\\
>      &= 10000101_2
>    \end{aligned}
>    $$
>
> 4. The 23 fraction bits are the 6 bits `111011` from the integer part followed by the first 17 bits of 0.456, `01110100101111000`.
> 5. The next bit of 0.456, the 18th, is 1, and later bits are not all zero, so the discarded part is more than half of the last kept place. The fraction rounds up: its last bits `000` become `001`, and the fraction is `11101101110100101111001`.
> 6. The 32 bits `0 10000101 11101101110100101111001` read `42F6E979` in hexadecimal, as `bits.c` printed.
> 7. The last fraction bit is worth $2^{6-23} = 2^{-17}$. The stored value $v$ is exactly 123.45600128173828125:
>
>    $$
>    \begin{aligned}
>    v &= 16181625 \cdot 2^{-17}\\
>      &= 123.456001281\ldots
>    \end{aligned}
>    $$
>
>    The error $v - 123.456 \approx 1.28 \times 10^{-6}$ is less than half of $2^{-17} \approx 7.63 \times 10^{-6}$, as round-to-nearest guarantees.

<Quiz id="q1" />

## Normal numbers, subnormal numbers and zero {#subnormal}

Two exponent field values are reserved, and they explain what the smallest `float` is and what happens at the ends of the range. The full table for `float`:

| Exponent field | Fraction | Meaning |
|---|---|---|
| 1 to 254 | any | normal: $\pm 1.f_2 \times 2^{e-127}$ |
| 0 | 0 | zero, $+0$ or $-0$ |
| 0 | not 0 | subnormal: $\pm 0.f_2 \times 2^{-126}$ |
| 255 | 0 | $+\infty$ or $-\infty$ |
| 255 | not 0 | NaN, not a number |

The smallest positive normal float has exponent field 1 and fraction 0, which is $2^{-126} \approx 1.18 \times 10^{-38}$. `<float.h>` calls it `FLT_MIN`. If the format stopped there, the next value down would be 0, a gap of $2^{-126}$, while the gap between `FLT_MIN` and the float just above it is only $2^{-149}$. Subnormal numbers fill that hole. With exponent field 0 the hidden bit becomes 0 and the exponent stays at -126, so the subnormals are the multiples of $2^{-149}$ below `FLT_MIN`. The smallest of them, $2^{-149} \approx 1.40 \times 10^{-45}$, is `FLT_TRUE_MIN`.

Figure 3 shows the same structure in a toy format small enough to draw: 3 exponent bits with bias 3 and 2 fraction bits.

![Two number lines listing every value of a toy format: subnormals and normals between 0 and 1 at a larger scale, then normals from 1 to 4 with gaps 1/4 and 1/2](figures/toy-number-line.svg)

*Figure 3. The gap doubles at every power of 2, and the subnormals keep the smallest gap all the way down to 0.*

This gradual underflow has a cost and a benefit. A subnormal has fewer significant bits than a normal number, because its leading bits are zeros, so its relative precision is worse. In exchange, the difference of two different finite floats is never rounded to zero, so `x - y == 0` holds exactly when `x == y`.

Replacing the four calls in `main` of `bits.c` with calls on the limits from `<float.h>` and `<math.h>` shows each row of the table. The program and the eight lines it prints follow:

<details><summary>Full program and output</summary>

```c title="bits2.c"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <float.h>
#include <math.h>

void show(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    unsigned long s = bits >> 31;
    unsigned long e = (bits >> 23) & 0xFF;
    unsigned long frac = bits & 0x7FFFFF;
    printf("%-11.9g %08lX s=%lu e=%3lu f=%06lX\n",
           f, (unsigned long)bits, s, e, frac);
}

int main(void) {
    _Static_assert(sizeof(float) == 4, "size");
    show(FLT_MAX);
    show(FLT_MIN);
    show(FLT_MIN / 2);
    show(FLT_TRUE_MIN);
    show(FLT_TRUE_MIN / 2);
    show(-0.0f);
    show(INFINITY);
    show(NAN);
    return 0;
}
```

```text output-of="bits2.c"
3.40282347e+38 7F7FFFFF s=0 e=254 f=7FFFFF
1.17549435e-38 00800000 s=0 e=  1 f=000000
5.87747175e-39 00400000 s=0 e=  0 f=400000
1.40129846e-45 00000001 s=0 e=  0 f=000001
0           00000000 s=0 e=  0 f=000000
-0          80000000 s=1 e=  0 f=000000
inf         7F800000 s=0 e=255 f=000000
nan         7FC00000 s=0 e=255 f=400000
```

</details>

The lines are `FLT_MAX`, `FLT_MIN`, half of `FLT_MIN` (a subnormal), `FLT_TRUE_MIN`, half of `FLT_TRUE_MIN` (which rounds to 0), negative zero, infinity and NaN. The largest float has exponent field 254 and all fraction bits set, $(2 - 2^{-23}) \times 2^{127} \approx 3.40 \times 10^{38}$. For `double` the corresponding limits are `DBL_MAX` $\approx 1.80 \times 10^{308}$, `DBL_MIN` $\approx 2.23 \times 10^{-308}$ and `DBL_TRUE_MIN` $\approx 4.94 \times 10^{-324}$.

> [!WARNING]
> `FLT_MIN` is the smallest positive normal `float`. Unlike `INT_MIN`, it is not the most negative value of its type; that is `-FLT_MAX`.

> [!DEEPER] Going deeper: subnormals and speed
> On many x86 processors an operation that takes or produces a subnormal is handled by a slow microcode path, so inner loops that drift into the subnormal range can run many times slower. Processors therefore offer flush-to-zero modes that replace subnormals by 0, and gcc's `-ffast-math` turns them on for x86 programs. The price is the guarantee above: in those modes, two different tiny numbers can subtract to 0.

<Quiz id="q2" />

## Rounding, gaps and machine epsilon {#rounding}

Every arithmetic operation on floats can round, so you need to know how large one rounding can be. IEEE 754 requires addition, subtraction, multiplication, division and square root to be correctly rounded: the result is the exact mathematical result rounded to a representable value. The default rule is round to nearest, and when the exact result lies exactly halfway between two floats, the one whose last fraction bit is 0 wins (ties to even).

The distance between a float and the next one up is called an ULP, a unit in the last place. Between $2^E$ and $2^{E+1}$ all floats share the exponent $E$, so the gap there is $2^{E-23}$. Rounding to nearest moves a value by at most half a gap, which bounds the relative error of a single operation:

$$
\begin{aligned}
\text{float: } & 2^{-24} \approx 5.96 \times 10^{-8}\\
\text{double: } & 2^{-53} \approx 1.11 \times 10^{-16}
\end{aligned}
$$

> [!DEFINITION] Machine epsilon
> `FLT_EPSILON` is the gap between 1 and the next larger `float`, $2^{-23} \approx 1.19 \times 10^{-7}$. `DBL_EPSILON` is the same gap for `double`, $2^{-52} \approx 2.22 \times 10^{-16}$. Machine epsilon measures relative precision. The gap near a value $x$ is about $x$ times epsilon, and the smallest positive value is a different quantity altogether.

Large numbers have large gaps. From $2^{24} = 16777216$ up, the gap between floats is 2, so a `float` holds every integer up to $2^{24}$ but not 16777217. A `double` holds every integer up to $2^{53}$.

<details><summary>Full program</summary>

```c title="spacing.c"
#include <stdio.h>
#include <float.h>
#include <math.h>

int main(void) {
    float up = nextafterf(1.0f, 2.0f);
    printf("after 1     : %.9g\n", up);
    printf("gap above 1 : %g\n", up - 1.0f);
    printf("FLT_EPSILON : %g\n", FLT_EPSILON);
    printf("DBL_EPSILON : %g\n", DBL_EPSILON);
    float k = 1000.0f;
    printf("gap at 1000 : %g\n",
           nextafterf(k, 2 * k) - k);

    float big = 16777216.0f;   /* 2^24 */
    printf("2^24 + 1    : %.1f\n", big + 1.0f);
    printf("1 + eps/2 == 1 : %d\n",
           1.0f + FLT_EPSILON / 2 == 1.0f);
    return 0;
}
```

</details>

`nextafterf(x, y)` from `<math.h>` returns the float next to `x` in the direction of `y`; the program above uses it. On Linux, gcc needs the `-lm` option to link the math library, as [Arithmetic and Assignment](/what-handles-operations-in-c#linking-libm) explains. The output:

```text output-of="spacing.c"
after 1     : 1.00000012
gap above 1 : 1.19209e-07
FLT_EPSILON : 1.19209e-07
DBL_EPSILON : 2.22045e-16
gap at 1000 : 6.10352e-05
2^24 + 1    : 16777216.0
1 + eps/2 == 1 : 1
```

The gap above 1000 is $2^{-14}$, since 1000 lies between $2^9$ and $2^{10}$. The sum $2^{24} + 1$ lies halfway between $2^{24}$ and $2^{24} + 2$, and ties to even picks $2^{24}$. The last line is the same tie at 1: $1 + 2^{-24}$ is halfway between 1 and $1 + 2^{-23}$, and rounds to 1.

**Question.** A program stores sensor readings near 1,000,000 in `float` variables. What is the gap between neighbouring floats there, and what does `1000000.03f` hold?

> [!SOLUTION] Show solution
> 1. Find the power of two below the value: $2^{19} = 524288 \le 10^6 < 2^{20} = 1048576$, so $E = 19$.
> 2. The gap is
>
>    $$
>    \begin{aligned}
>    \text{gap} &= 2^{E-23} = 2^{19-23}\\
>      &= 2^{-4} = 0.0625
>    \end{aligned}
>    $$
>
> 3. The floats near the value are 1000000, 1000000.0625, and so on. The literal 1000000.03 is 0.03 above the first and 0.0325 below the second, so it rounds to 1000000. Printed with `%.9g`, `1000000.03f` shows `1000000`. A `float` cannot record a change of a few hundredths at this size.

> [!DEEPER] Going deeper: the order of operations matters
> Because every step rounds, floating-point addition is not associative. With `double`, `(0.1 + 0.2) + 0.3` is 0.60000000000000009 while `0.1 + (0.2 + 0.3)` is 0.59999999999999998. The effect can be extreme: the gap between doubles near $10^{20}$ is 16384, so `(1e20 - 1e20) + 1` is 1 while `1e20 + (-1e20 + 1)` is 0, because $-10^{20} + 1$ rounds back to $-10^{20}$. Compilers therefore keep the order you wrote unless you allow otherwise with `-ffast-math`. The macro `FLT_EVAL_METHOD` in `<float.h>` says whether intermediate results may be kept in a wider type. It is 0 on x86-64, meaning each operation rounds to its own type; old 32-bit x86 code that used the x87 unit kept intermediates in 80 bits, so results could change with optimisation settings.

<Quiz id="q3" />

## Printing floating-point values honestly {#printing}

The default `printf` conversions round heavily, and that can make a correct program look as if it contradicts itself. Here is the opening example with several ways of printing the total:

```c title="sum.c"
#include <stdio.h>

int main(void) {
    double sum = 0.0;
    for (int i = 0; i < 10; i++)
        sum += 0.1;

    if (sum == 1.0)
        printf("sum is exactly 1.0\n");
    else
        printf("sum is not 1.0\n");

    printf("%%f    : %f\n", sum);
    printf("%%.17g : %.17g\n", sum);
    printf("%%a    : %a\n", sum);
    printf("1.0 %%a: %a\n", 1.0);
    printf("0.1 %%a: %a\n", 0.1);
    printf("0.1 %%.20f: %.20f\n", 0.1);
    return 0;
}
```

```text output-of="sum.c"
sum is not 1.0
%f    : 1.000000
%.17g : 0.99999999999999989
%a    : 0x1.fffffffffffffp-1
1.0 %a: 0x1p+0
0.1 %a: 0x1.999999999999ap-4
0.1 %.20f: 0.10000000000000000555
```

<SeeLink src="verify/see/sum.c" label="Step through this in See" />

See has no `%a` conversion, so its version of the program leaves out the three hexadecimal lines and prints the other four.

`%f` prints six digits after the point, so a total that is not 1.0 is printed as `1.000000`. Two other conversions show the stored value.

- `%.17g` prints 17 significant digits. Seventeen digits are always enough to tell any two doubles apart, so reading the text back with `scanf` or `strtod` gives the same `double`. For `float` the number is 9. `<float.h>` names these `DBL_DECIMAL_DIG` and `FLT_DECIMAL_DIG`. The better-known `DBL_DIG`, 15, guarantees the opposite trip: a decimal with 15 significant digits survives conversion to `double` and back to decimal.
- `%a` prints the exact value in hexadecimal: a hex significand and a power of two after `p`. The sum is $\texttt{0x1.fffffffffffff} \times 2^{-1}$, the largest `double` below 1, one gap of $2^{-53}$ short. The pattern in `0x1.999999999999ap-4` is the repeating `1001` of one tenth, with the last hex digit rounded up from 9 to `a`.

C accepts the same notation in source code: the hexadecimal floating constant `0x1.8p1` is $1.5 \times 2 = 3.0$, written without any decimal rounding.

A `float` passed to `printf` becomes a `double` by the [default argument promotions](/type-promotion-in-c#casts), so `%f`, `%g` and `%a` serve both types, while `scanf` still needs [`%lf` for a `double *`](/basic-inputoutput-channels#scanf).

<Quiz id="q4" />

## Infinity, NaN and signed zero {#special-values}

Some operations have no finite answer. IEEE 754 gives them a value instead of stopping the program, and a C program must be ready to meet those values.

- A result too large for the type becomes infinity, so `FLT_MAX * 2.0f` is $+\infty$. Dividing a nonzero number by zero also gives an infinity: `1.0 / 0.0` is $+\infty$ and `-1.0 / 0.0` is $-\infty$.
- An operation with no meaningful result gives NaN, "not a number": `0.0 / 0.0`, $\infty - \infty$, or `sqrt(-1.0)`. NaN propagates: `+`, `-`, `*` and `/` give NaN when an operand is NaN.
- Every ordered comparison with a NaN is false, and so is `==`, even `x == x`. The only comparison that is true is `!=`. That makes `x != x` a test for NaN; `isnan(x)` from `<math.h>` says the same thing more readably, and `isinf` and `isfinite` test for the other cases.
- Zero has two encodings. `-0.0 == 0.0` is true, but the sign survives in some operations: `1.0 / -0.0` is $-\infty$, and `signbit` reports the sign.

<details><summary>Full program</summary>

```c title="special.c"
#include <stdio.h>
#include <float.h>
#include <math.h>

int main(void) {
    double zero = 0.0;
    double inf = 1.0 / zero;
    double nan_v = zero / zero;
    float big = FLT_MAX;

    printf("1/0 = %g, -1/0 = %g\n",
           inf, -1.0 / zero);
    printf("FLT_MAX * 2 = %g\n", big * 2.0f);
    printf("0/0 = %g, inf - inf = %g\n",
           nan_v, inf - inf);
    printf("nan == nan: %d, nan != nan: %d\n",
           nan_v == nan_v, nan_v != nan_v);
    printf("nan < 1: %d, nan >= 1: %d\n",
           nan_v < 1, nan_v >= 1);
    printf("isnan: %d, isinf: %d\n",
           isnan(nan_v) != 0, isinf(inf) != 0);
    printf("-0.0 == 0.0: %d, 1/-0.0 = %g\n",
           -zero == zero, 1.0 / -zero);
    return 0;
}
```

</details>

<SeeLink src="verify/see/special.c" label="Step through this in See" />

See prints a plain `nan` for both NaN results and has no `isnan` or `isinf`, so its version leaves out that line.

The C standard on its own leaves division by zero undefined. An implementation that follows the IEEE 754 rules described in an annex of the standard defines the macro `__STDC_IEC_559__`, and then floating-point division by zero gives the infinities and NaNs above. gcc on x86-64 Linux defines it. Integer division by zero is a different matter: it stays undefined behaviour, as [Arithmetic and Assignment](/what-handles-operations-in-c#int-min-overflow) shows.

> [!REALRUN] On a real machine
> `special.c` built with gcc on x86-64 Linux:
>
> ```text output-of="special.c"
> 1/0 = inf, -1/0 = -inf
> FLT_MAX * 2 = inf
> 0/0 = -nan, inf - inf = -nan
> nan == nan: 0, nan != nan: 1
> nan < 1: 0, nan >= 1: 0
> isnan: 1, isinf: 1
> -0.0 == 0.0: 1, 1/-0.0 = -inf
> ```
>
> The `-nan` is not a mistake. A NaN has a sign bit like any other float. The NaN that x86 processors produce for an invalid operation has it set, and the GNU C library prints the sign. The `NAN` macro gives a NaN with the sign bit clear, which `bits2.c` showed as `7FC00000`.
>
> A small test that computes `x = 0.0 / 0.0` at run time prints `isnan(x): 1, x != x: 1` when built with `-O2`. Built with `-O2 -ffast-math`, it prints `isnan(x): 0, x != x: 0`: that option lets gcc assume that NaN never occurs, so both tests are replaced by 0.

A NaN can quietly break code that looks complete. A function that classifies a number with `if (x < 0) ... else if (x > 0) ... else` puts NaN in the last branch, the one meant for zero. A [sorting comparison](/function-pointers-are-easy#comparator-contract) that uses `<` on data containing NaN no longer describes a consistent order, so the sorted output can be wrong. Check for NaN where values enter the program.

<Quiz id="q5" />

## Comparing floating-point values {#comparing}

After rounding, two computations that should agree mathematically often differ in the last bits, and `==` then reports them as different. The fix is a tolerance, and its form needs some care.

`==` is still the right test in some cases: when both values are exactly representable and every operation on them is exact (`0.5 + 0.25 == 0.75` is true), when checking for a value you stored yourself, such as a 0.0 used as a marker, and when testing for infinity.

An absolute tolerance, `fabs(a - b) < 1e-9`, has a fixed width, while the gaps between doubles grow with the size of the values. From $2^{23} \approx 8.4$ million up, the gap between doubles is larger than $10^{-9}$, so the test is the same as `==`. At the other extreme it is far too loose: it calls $10^{-12}$ and $2 \times 10^{-12}$ equal, though one is twice the other.

A relative tolerance scales the width with the values: `fabs(a - b) <= rel * scale`, where `scale` is the larger of `fabs(a)` and `fabs(b)`. It fails near zero. A result that should be 0 usually comes out as a tiny residue, such as `(0.1 + 0.2) - 0.3`, which is about $5.55 \times 10^{-17}$, and compared with 0 the allowed width becomes rel times that residue, so the test reports a difference.

A robust comparison combines both, with an absolute floor for values near zero and a relative width elsewhere, plus an exact test first so that equal infinities compare equal:

```c title="compare.c (key part)"
bool nearly_equal(double a, double b,
                  double rel, double abs_floor) {
    if (a == b)
        return true;   /* also equal infinities */
    double diff = fabs(a - b);  /* NaN for NaN */
    double scale = fmax(fabs(a), fabs(b));
    return diff <= fmax(abs_floor, rel * scale);
}
```

If either argument is NaN, `diff` is NaN and the final comparison is false, so NaN equals nothing. The full program compares three tests on six pairs: `abs` is the absolute test with $10^{-9}$, `rel` the relative test with $10^{-9}$, and `both` is `nearly_equal` with `rel` $= 10^{-9}$ and `abs_floor` $= 10^{-15}$. The pair `big, 1e5` compares 100000 with the sum of 0.1 one million times.

```text output-of="compare.c"
0.1+0.2, 0.3 abs=1 rel=1 both=1
big, 1e5     abs=0 rel=1 both=1
1e-12, 2e-12 abs=1 rel=0 both=0
residue, 0   abs=1 rel=0 both=1
inf, inf     abs=0 rel=0 both=1
nan, nan     abs=0 rel=0 both=0
big     = 100000.00000133288
residue = 5.55112e-17
```

<details><summary>Full program</summary>

```c title="compare.c"
#include <stdio.h>
#include <stdbool.h>
#include <math.h>

bool abs_eq(double a, double b) {
    return fabs(a - b) < 1e-9;
}

bool rel_eq(double a, double b) {
    double scale = fmax(fabs(a), fabs(b));
    return fabs(a - b) <= 1e-9 * scale;
}

bool nearly_equal(double a, double b,
                  double rel, double abs_floor) {
    if (a == b)
        return true;   /* also equal infinities */
    double diff = fabs(a - b);  /* NaN for NaN */
    double scale = fmax(fabs(a), fabs(b));
    return diff <= fmax(abs_floor, rel * scale);
}

void test(const char *what, double a, double b) {
    printf("%-12s abs=%d rel=%d both=%d\n", what,
           abs_eq(a, b), rel_eq(a, b),
           nearly_equal(a, b, 1e-9, 1e-15));
}

int main(void) {
    double big = 0.0;
    for (int i = 0; i < 1000000; i++)
        big += 0.1;

    test("0.1+0.2, 0.3", 0.1 + 0.2, 0.3);
    test("big, 1e5", big, 1e5);
    test("1e-12, 2e-12", 1e-12, 2e-12);
    test("residue, 0", (0.1 + 0.2) - 0.3, 0.0);
    test("inf, inf", INFINITY, INFINITY);
    test("nan, nan", NAN, NAN);
    printf("big     = %.17g\n", big);
    printf("residue = %g\n", (0.1 + 0.2) - 0.3);
    return 0;
}
```

</details>

Each failure of the simpler tests is one described above. The absolute test rejects `big`, whose error of $1.3 \times 10^{-6}$ is tiny relative to $10^5$, and accepts two values that differ by a factor of 2. The relative test rejects the residue. Both reject equal infinities, because $\infty - \infty$ is NaN.

The tolerances themselves cannot be universal. The relative width should be a modest multiple of `DBL_EPSILON` that grows with the number of operations that produced the values; one million additions of 0.1 accumulated a relative error near $10^{-11}$, far above `DBL_EPSILON`. The absolute floor should reflect the size of the inputs that cancelled: subtracting numbers near 1 leaves residues near $10^{-16}$, while subtracting numbers near $10^6$ leaves residues near $10^{-10}$.

> [!DEEPER] Going deeper: comparing in ULPs
> Because the bit patterns of positive floats are ordered like the values ([The biased exponent](#biased-exponent)), subtracting two patterns as integers counts the floats between them. A test such as "at most 4 ULPs apart" therefore adapts to every magnitude automatically. It needs special handling for values of opposite sign (including $+0$ and $-0$, which are 0 ULPs apart in value but far apart as patterns) and for NaN, and it is as useless as a relative test near zero, where a residue of $10^{-17}$ is more than $4 \times 10^{18}$ ULPs away from 0.

<Quiz id="q6" />

> [!SEE] Practice in See
> - [Walking from one float to the next](see:example/memory/float-neighbours) adds one to the bit pattern to find the next float and shows the gaps growing with the value.
> - [Where floating point goes wrong](see:example/math/float-surprises) has lost additions, a sum that depends on order, and a relative comparison to watch.
> - [Why 0.1 + 0.2 is not 0.3](see:example/basics/float-precision) prints the stored values with many digits and compares them with a tolerance.

## Choosing float, double or long double {#choosing}

The choice of type sets how much precision every later step has to work with.

| | `float` | `double` |
|---|---|---|
| Size | 4 bytes | 8 bytes |
| Significant bits | 24 | 53 |
| Decimal digits (`FLT_DIG`, `DBL_DIG`) | 6 | 15 |
| Machine epsilon | $1.19 \times 10^{-7}$ | $2.22 \times 10^{-16}$ |
| Largest value | $3.40 \times 10^{38}$ | $1.80 \times 10^{308}$ |

Six or seven significant digits sound like plenty until errors accumulate. This program sums 0.1 ten million times in each type:

<details><summary>Full program</summary>

```c title="float_vs_double.c"
#include <stdio.h>

int main(void) {
    float f = 0.0f;
    double d = 0.0;
    for (int i = 0; i < 10000000; i++) {
        f += 0.1f;
        d += 0.1;
    }
    printf("float : %.9g\n", f);
    printf("double: %.17g\n", d);

    float a = 1e8f;
    printf("1e8f + 1 == 1e8f: %d\n",
           a + 1.0f == a);
    return 0;
}
```

</details>

```text output-of="float_vs_double.c"
float : 1087937
double: 999999.99983897537
1e8f + 1 == 1e8f: 1
```

The `float` total is almost 9% too large. Once the running total passes $2^{19} = 524288$, the gap between floats is $2^{-4} = 0.0625$, and the sum after each addition must be a multiple of it. Since 0.1 is nearer to 0.125 than to 0.0625, every addition adds 0.125. The `double` total is off by about $1.6 \times 10^{-4}$. The last line shows the same gap effect directly: near $10^8$ the gap between floats is 8, so adding 1 changes nothing.

These guidelines follow:

- Use `double` by default. Unsuffixed literals such as `0.1` are `double`, the `<math.h>` functions take and return `double`, and on desktop and server processors a scalar `double` operation is about as fast as a `float` one.
- Use `float` when memory or bandwidth dominates: large arrays, graphics, signal processing, machine learning, or GPUs. The same vector register holds twice as many floats. Keep sums and other accumulators in `double` even then.
- Write `float` constants with the `f` suffix. In `f * 0.1`, with `f` a `float`, the usual arithmetic conversions turn `f` into a `double`, so the expression is computed in `double`. And a comparison such as `f == 0.1` is false even right after `f = 0.1f`, because it compares the `float` value of one tenth with the different `double` value.
- Keep money in integers. Count cents (or the smallest unit) in an integer type, because binary floating point cannot store 0.10 exactly and errors in sums of money are not acceptable.

`long double` is the least portable of the three. The C standard requires only that it be at least as precise as `double`.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux uses the 80-bit extended format of the x87 unit for `long double`, stored in 16 bytes for alignment. A four-line program that prints its size, `LDBL_MANT_DIG`, `LDBL_EPSILON` and `0.1L` shows:
>
> ```text output-of="v_ldouble.c"
> sizeof: 16
> LDBL_MANT_DIG: 64
> LDBL_EPSILON: 1.0842e-19
> 0.1L = 0.1000000000000000000013553
> ```
>
> The significand has 64 bits, so `LDBL_EPSILON` is $2^{-63}$, and only 10 of the 16 bytes carry the value. The same source compiled elsewhere can behave differently: with Microsoft's compiler `long double` is the same format as `double`, and on 64-bit ARM Linux it is a 128-bit format computed in software, which is much slower.

<Quiz id="q7" />

## Exercise: a loop that never ends {#exercise-loop}

Let `x` be a `float`. The loop `for (x = 0.0f; x != 1.0f; x += 0.1f)` is meant to visit 0, 0.1, 0.2, and so on up to 0.9, ten values in all. What does it actually do, and how should it be written?

> [!SOLUTION] Show solution
> 1. Each addition rounds. Printing `x` after each step with `%.9g` shows 0.100000001, 0.200000003, 0.300000012, and so on, and after ten additions `x` is 1.00000012, which is `0x1.000002p+0`: one float gap, $2^{-23}$, above 1. The rounding errors did not cancel.
> 2. So `x != 1.0f` is still true and the loop continues past 1.
> 3. The loop never stops on its own. As `x` grows, the gaps grow. At $2^{21} = 2097152$ the gap between floats is 0.25, and 0.1 is less than half of it, so `x + 0.1f` rounds back to `x`:
>
>    $$
>    0.1 < \tfrac{0.25}{2} = 0.125
>    $$
>
>    After about 18 million iterations `x` stops at 2097152 and the loop runs forever.
> 4. Count with an integer `i` from 0 to 9 and compute the float from it as `x = i / 10.0f` inside the loop body. Each `x` is now the result of a single rounding, the loop ends after exactly ten iterations, and errors cannot accumulate. A test such as `x < 0.95f` would also end the loop, but the integer counter states the intended number of iterations directly.

The operators used in this chapter, including the division that produces the infinities above and the `<math.h>` functions such as `fabs` and `nextafter`, are the subject of [Arithmetic and Assignment](/what-handles-operations-in-c).
