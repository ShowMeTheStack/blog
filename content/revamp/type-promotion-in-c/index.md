---
title: "Conversions: Two's Complement, Integer Promotion, Usual Arithmetic Conversions, and Casts"
slug: "type-promotion-in-c"
date: "2023-12-15T03:50:53.223Z"
updated: "2026-12-13"
description: "C converts values between types all the time, usually without a visible cast. This chapter shows how integers are stored, how small types are promoted, how mixed operands meet in a common type, and where a conversion loses information or becomes undefined."
tags: [c-programming, twos-complement, integer-promotion, usual-arithmetic-conversions, casts, signed-unsigned, integer-overflow, undefined-behaviour]
series: "c-programming"
series_order: 8
teaches: [truncation, integer-promotion, usual-arithmetic-conversions, integer-conversion-rank, signed-unsigned-comparison-pitfall, implicit-conversion, explicit-cast, float-to-int-conversion, signed-overflow-ub, unsigned-wraparound]
mentions: [twos-complement, sign-extension, zero-extension, implementation-defined-behaviour, undefined-behaviour, default-argument-promotions, conditional-operator, bitwise-not, size-t, char-signedness, undefined-behaviour-sanitizer, wsign-compare, wconversion, checked-arithmetic, ieee754-layout]
prerequisites: [types-in-c, basic-inputoutput-channels, compile-time-versus-run-time]
merged_from: [type-promotion-in-c, type-casting, assigning-unsigned-to-signed-types-and-vice-versa]
---

In C, the expression `-1 < 0u` is false, and adding two `unsigned char` values of 200 and 100 gives 300 even though an `unsigned char` cannot hold 300. Neither result is a compiler bug. Both follow from rules that convert values from one type to another, usually without any visible sign in the source code.

This chapter starts with how integers are stored as bits, because every conversion rule is easier to predict once you can see them, and ends with casts, which make a conversion explicit.

**Prerequisites:** [Data Types](/types-in-c) for the integer types, `<limits.h>` and `size_t`; [Talking to the Terminal](/basic-inputoutput-channels#printf) for `printf` conversions such as `%u`, `%x` and `%zu`; [Compile Time vs Run Time](/compile-time-versus-run-time) for undefined behaviour and compiler warnings.

## Two's complement in one page {#twos-complement}

An integer type that is $N$ bits wide has $2^N$ bit patterns. An unsigned type reads a pattern as an ordinary binary number: bit $i$ is worth $2^i$, so an 8-bit `unsigned char` covers 0 to 255. A signed type on every current machine uses two's complement. The top bit is worth $-2^{N-1}$ instead of $+2^{N-1}$, and every other bit keeps its usual weight. C23 requires two's complement; earlier standards also allowed ones' complement and sign-and-magnitude, which no mainstream compiler uses.

![The bits 1111 1010 read as unsigned give 250 and read as two's complement give -6](figures/bit-weights.svg)

*Figure 1. The same eight bits are 250 as an unsigned char and -6 as a signed char.*

The two readings differ only in the weight of the top bit $b_{N-1}$, which changes from $+2^{N-1}$ to $-2^{N-1}$, a difference of $2^N$. Writing $U$ for the unsigned reading and $S$ for the signed one:

$$
\begin{aligned}
U &= \textstyle\sum_{i=0}^{N-1} b_i\, 2^i\\
S &= U - b_{N-1}\, 2^N
\end{aligned}
$$

A pattern whose top bit is 0 means the same number in both readings. A pattern whose top bit is 1 means $2^N$ less in the signed reading, so for 8 bits the pattern `0xFA` is $250 - 256 = -6$.

![Eight 3-bit patterns on a circle with unsigned values 0 to 7 outside and signed values -4 to 3 inside](figures/three-bit-circle.svg)

*Figure 2. With three bits, adding 1 moves one step clockwise, and each reading jumps at one point of the circle.*

With three bits the unsigned values run from 0 to 7 and the signed values from -4 to 3. In general the ranges are

$$
\begin{aligned}
\text{unsigned:}&\quad 0 \ldots 2^N - 1\\
\text{signed:}&\quad -2^{N-1} \ldots 2^{N-1} - 1
\end{aligned}
$$

The signed range is lopsided: zero takes one of the patterns whose top bit is 0, which leaves one more negative value than positive ones. With a 32-bit `int`, `INT_MIN` is -2147483648 and `INT_MAX` is 2147483647. The two places where the readings jump are where unsigned wraparound and signed overflow happen, as the section on [overflow](#overflow) shows.

### Why inverting the bits and adding 1 negates {#negation}

Write $\sim x$ for $x$ with every bit inverted; C spells this operator `~`, and [Truth, Logic, and Bits](/are-you-logical#bitwise-operators) covers it with the other bitwise operators. In each position exactly one of $x$ and $\sim x$ has a 1, so as unsigned numbers they add up to the all-ones pattern:

$$
\begin{aligned}
x + {\sim}x &= 2^N - 1\\
{\sim}x + 1 &= 2^N - x
\end{aligned}
$$

Here $x$ is read as an unsigned number. For a positive $x$, the pattern of $2^N - x$ has its top bit set, and by the relation between $U$ and $S$ its signed reading is $2^N - x - 2^N = -x$. The same steps turn a negative value back into its positive counterpart, whenever that counterpart is in range. The same adder therefore serves signed and unsigned numbers, and a processor computes $a - b$ as $a + {\sim}b + 1$. [Computer Arithmetic](/computer-arithmetic-from-fast-adders-to-floating-point) shows the hardware side.

The exception is the most negative value. For 8 bits, inverting `1000 0000` (-128) gives `0111 1111`, and adding 1 gives `1000 0000` again, because +128 does not exist. In C, `-x` with `x` equal to `INT_MIN` is signed overflow, which is undefined behaviour, and so is `abs(INT_MIN)`; [Arithmetic and Assignment](/what-handles-operations-in-c#int-min-overflow) shows the same value breaking a division.

**Question.** Encode -6 as an 8-bit two's complement pattern and check the result with Figure 1.

> [!SOLUTION] Show solution
> 1. Start from +6, which is `0000 0110`.
> 2. Invert every bit to get `1111 1001`, then add 1 to get `1111 1010`, which is `0xFA`.
> 3. Check with the relation between the readings. The unsigned reading of `0xFA` is 250 and the top bit is 1, so
>
>    $$
>    S = 250 - 256 = -6
>    $$

> [!DEEPER] Going deeper: why INT_MIN is not written -2147483648
> C has no negative integer literals. The text `-2147483648` is the unary minus operator applied to the literal `2147483648`, and that literal does not fit in a 32-bit `int`, so it gets the next type that can hold it, which is `long` on 64-bit Linux. The expression therefore has type `long`, and `sizeof(-2147483648)` is 8 there. That is why `<limits.h>` implementations write `INT_MIN` as `(-INT_MAX - 1)`, an expression of type `int`.

<Quiz id="q1" />

## Converting one integer type to another {#integer-conversions}

A conversion happens whenever a value is stored in a variable of another type, passed to a parameter of another type, or combined with an operand of another type. For integer targets, the C standard reduces every case to three rules.

> [!DEFINITION] Converting a value to an integer type
> When an integer value is converted to an integer type other than `bool`:
> 1. If the value can be represented in the new type, it is unchanged.
> 2. Otherwise, if the new type is unsigned and $N$ bits wide, the value is reduced modulo $2^N$: $2^N$ is added or subtracted until the result is in range.
> 3. Otherwise the new type is signed and the value does not fit. The result is implementation-defined, or an implementation-defined signal is raised.
>
> Conversion to `bool` is separate: zero becomes 0 and every other value becomes 1.

Rule 2 makes unsigned targets completely predictable. `unsigned int u = -1;` stores $-1 + 2^{32} = 4294967295$ with every conforming compiler. Rule 3 is the one interviewers ask about. `int s = 4294967290u;` has no portable answer. GCC documents that it reduces modulo $2^N$ here as well, Clang does the same, and both give -6, but the C standard leaves the choice to the implementation, and C23 keeps that rule even though it requires two's complement.

On a two's complement machine, with the modulo choice that GCC and Clang make, the rules become three operations on bits, drawn in Figure 3.

- **Sign extension.** Widening a signed value copies its sign bit into every new high bit. The value is unchanged.
- **Zero extension.** Widening an unsigned value fills the new high bits with zeros. The value is unchanged.
- **Truncation.** Narrowing keeps the low bits and drops the rest. For an unsigned target this is exactly reduction modulo $2^N$.

![Sign extension of -6, zero extension of 250, and truncation of 300 to 8 bits](figures/extend-truncate.svg)

*Figure 3. Widening adds high bits according to the source type; narrowing drops high bits.*

The source type decides between sign and zero extension, even when the target is unsigned. A `signed char` holding -6 converted to `unsigned int` is sign-extended to `0xFFFFFFFA`, which is $-6 + 2^{32} = 4294967290$, exactly what rule 2 demands. The program below performs each conversion from the figure with real C types.

```c title="conversions.c"
#include <stdio.h>

int main(void) {
    signed char sc = -6;        /* bits 1111 1010 */
    unsigned char uc = 250;     /* the same eight bits */
    int from_sc = sc;           /* sign extension */
    int from_uc = uc;           /* zero extension */
    int big = 300;              /* 0x12C needs nine bits */
    unsigned char low = big;    /* keeps the low eight bits */
    unsigned int wrapped = sc;  /* -6 + 2^32 */
    unsigned int u = 4294967290u;
    int back = u;               /* implementation-defined */

    printf("from_sc = %d, bits 0x%08x\n", from_sc, (unsigned)from_sc);
    printf("from_uc = %d, bits 0x%08x\n", from_uc, (unsigned)from_uc);
    printf("low     = %d, bits 0x%02x\n", low, low);
    printf("wrapped = %u\n", wrapped);
    printf("back    = %d\n", back);
    return 0;
}
```

<SeeLink src="verify/see/conversions.c" label="Step through this in See" />

It prints these five lines:

| Line | Output | Rule |
|---|---|---|
| 1 | `from_sc = -6, bits 0xfffffffa` | 1, sign extension |
| 2 | `from_uc = 250, bits 0x000000fa` | 1, zero extension |
| 3 | `low     = 44, bits 0x2c` | 2, truncation |
| 4 | `wrapped = 4294967290` | 2 |
| 5 | `back    = -6` | 3 |

The first four lines are guaranteed by the C standard. The last one is the choice GCC and Clang make under rule 3.

The `(unsigned)` casts matter: `%x` expects an `unsigned int`, and the C standard accepts an `int` in its place only when the value is non-negative. `low` reaches `printf` as an `int` holding 44, as the next section explains, so it needs no cast. `%x` prints no leading zeros unless a width such as `%08x` asks for them.

> [!DEEPER] Going deeper: implementation-defined and undefined
> Implementation-defined behaviour must be chosen and documented by each compiler. GCC's manual states that a value converted to a signed type that cannot hold it is reduced modulo $2^N$, with no signal. A program built only with GCC may rely on that choice. Undefined behaviour, which appears later in this chapter, places no requirement on the compiler at all, so no program may rely on what it happens to do.

<Quiz id="q2" />

## Integer promotion {#integer-promotion}

C defines no arithmetic on types narrower than `int`. Before an operator works on a `char` or a `short`, the operand is converted to `int`, which the C standard describes as the natural integer size for the architecture. That size is a convention of the platform: `int` is 32 bits on all current desktop and server systems, even where registers hold 64 bits. As a result, intermediate results of small types do not wrap at 8 or 16 bits.

> [!DEFINITION] The integer promotions
> An operand whose type has a rank below `int`, which means `bool`, the `char` types and the `short` types, is converted to `int` if `int` can represent every value of its type, and to `unsigned int` otherwise. Operands of other types are left alone.

With an 8-bit `char`, a 16-bit `short` and a 32-bit `int`, every value of every small type fits in `int`, so they all promote to `int`. Promotion to `unsigned int` happens only where `short` and `int` have the same width, as on some 16-bit microcontrollers, where `unsigned short` promotes to `unsigned int`.

Promotion is applied to the operand of unary `+`, `-` and `~`, to each operand of the shift operators `<<` and `>>`, to the value tested by a `switch`, to arguments in the `...` part of a call to a function such as `printf`, and to both operands of the binary arithmetic and bitwise operators as the first step of the [usual arithmetic conversions](#usual-arithmetic-conversions).

```c title="promote.c"
#include <stdio.h>

int main(void) {
    unsigned char a = 200, b = 100;
    unsigned char sum8 = a + b;   /* int 300, stored as 44 */
    short s1 = 2000, s2 = 3000;
    char c = 'A';

    printf("a + b = %d\n", a + b);
    printf("sum8  = %d\n", sum8);
    printf("sizeof a = %zu, sizeof(a + b) = %zu\n",
           sizeof a, sizeof(a + b));
    printf("sizeof c = %zu, sizeof(+c) = %zu\n",
           sizeof c, sizeof(+c));
    printf("c + 1 = %d\n", c + 1);
    printf("s1 * s2 = %d\n", s1 * s2);
    return 0;
}
```

<SeeLink src="verify/see/promote.c" label="Step through this in See" />

The program prints 300 for `a + b`, 44 for `sum8`, the sizes 1 and 4 on each `sizeof` line, 66 for `c + 1` and 6000000 for `s1 * s2`.

Both operands of `a + b` become `int`, where 300 fits. Storing the sum into `sum8` converts it to an unsigned type, so rule 2 reduces it to $300 - 256 = 44$. `sizeof` reports the type of an expression without evaluating it: `a` is one byte, while `a + b` and even `+c` are four-byte `int` values. The product `s1 * s2`, far beyond a 16-bit `short`, is correct because it was computed in `int`.

Promotion also explains a classic trap with bytes. If `mask` is an `unsigned char` holding `0x0F`, then `~mask` inverts all 32 bits of the promoted `int` value `0x0000000F`, giving `0xFFFFFFF0`, which is -16. The comparison `~mask == 0xF0` is therefore false, and GCC with `-Wextra` warns about it. Converting back first, as in `(unsigned char)~mask == 0xF0`, gives true.

> [!DEEPER] Going deeper: unsigned operands that overflow
> Promotion can turn unsigned operands into signed ones. With `unsigned short a = 65535, b = 65535;`, both operands of `a * b` become `int`, and the product 4294836225 exceeds `INT_MAX`. That is signed overflow, which is undefined behaviour, even though no signed variable appears in the source; the undefined behaviour sanitizer described in the [overflow](#overflow) section reports it. Writing `(unsigned)a * b` makes the multiplication unsigned and well defined. A related trap is storing the result of `getchar()` in a `char`, which [Working with Files](/files-as-databases-writing-and-reading-files#int-for-eof) explains.

<Quiz id="q3" />

## Rank and the usual arithmetic conversions {#usual-arithmetic-conversions}

Most binary operators need both operands to have the same type. When the types differ, C chooses a common type with the usual arithmetic conversions, and both the operation and its result use that type.

The choice depends on the integer conversion rank of each type. From lowest to highest, the ranks are `bool`, the `char` types, `short`, `int`, `long` and `long long`, and each unsigned type has the same rank as its signed partner. Rank follows this list even when two types have the same size: on 64-bit Linux `long` and `long long` are both 64 bits wide, and `long long` still has the higher rank.

![Flowchart of the usual arithmetic conversions](figures/usual-conversions.svg)

*Figure 4. The usual arithmetic conversions, read from top to bottom.*

> [!DEFINITION] The usual arithmetic conversions
> 1. If either operand is `long double`, the other is converted to `long double`; otherwise, if either is `double`, the other becomes `double`; otherwise, if either is `float`, the other becomes `float`.
> 2. Otherwise both operands are promoted. If they now have the same type, that is the common type.
> 3. If both are signed or both are unsigned, the operand of lower rank is converted to the type of the other.
> 4. If the unsigned operand's rank is greater than or equal to the signed operand's rank, the signed operand is converted to the unsigned type.
> 5. If the signed operand's type can represent every value of the unsigned operand's type, the unsigned operand is converted to the signed type.
> 6. Otherwise both are converted to the unsigned type that corresponds to the signed operand's type.

Steps 5 and 6 depend on the sizes of the types, so the same expression can have different types on different platforms. The table compares 64-bit Linux, where `long` is 64 bits, with 64-bit Windows, where `long` is 32 bits. The Windows column follows from the same steps with a 32-bit `long`.

| Operands | 64-bit Linux | 64-bit Windows |
|---|---|---|
| `int`, `unsigned int` | `unsigned int` (step 4) | `unsigned int` (step 4) |
| `long`, `unsigned int` | `long` (step 5) | `unsigned long` (step 6) |
| `long long`, `unsigned long` | `unsigned long long` (step 6) | `long long` (step 5) |
| `long long`, `unsigned int` | `long long` (step 5) | `long long` (step 5) |
| `unsigned char`, `unsigned char` | `int` (step 2) | `int` (step 2) |
| `long long`, `float` | `float` (step 1) | `float` (step 1) |

The last row is correct as written. Any integer type meets any floating type in the floating type, even though a `float` holds only about seven significant digits and a `long long` can need nineteen.

The usual arithmetic conversions apply to `*`, `/`, `%`, `+`, `-`, the six comparisons, the bitwise `&`, `^` and `|`, compound assignments such as `+=`, and the second and third operands of the conditional operator `?:`, which [Who Wins?](/who-wins#conditional-operator) covers. So `c ? -1 : 0u` has type `unsigned int`, and its value is 4294967295 when `c` is true. The shifts `<<` and `>>` are different: each operand is promoted on its own, and the result has the type of the promoted left operand. `&&` and `||` only compare each operand with zero.

**Interview question.** Is `-1L < 1u` true on 64-bit Linux? On 64-bit Windows?

> [!SOLUTION] Show solution
> 1. The operands are a `long` and an `unsigned int`. They differ in signedness, and `long` has the higher rank, so step 4 does not apply.
> 2. On 64-bit Linux, `long` has 64 bits and holds every `unsigned int` value, so step 5 converts `1u` to `long`, and $-1 < 1$ is true. The expression gives 1.
> 3. On 64-bit Windows, `long` has 32 bits and cannot hold 4294967295, so step 6 converts both operands to `unsigned long`. The -1 becomes
>
>    $$
>    -1 + 2^{32} = 4294967295
>    $$
>
>    and $4294967295 < 1$ is false, so the expression gives 0.

<Quiz id="q4" />

## The signed and unsigned comparison trap {#signed-unsigned-comparison}

By step 4, a negative `int` compared with an `unsigned int` first becomes a huge unsigned number. This is one of the most common conversion bugs in real programs, because sizes and lengths of type `size_t` are unsigned while many loop counters are signed.

```c title="compare.c"
#include <stdio.h>

int main(void) {
    int neg = -1;
    unsigned int zero = 0;
    long lneg = -1;
    unsigned char one = 1;
    size_t n = 0;

    printf("neg < zero        : %d\n", neg < zero);
    printf("neg < (int)zero   : %d\n", neg < (int)zero);
    printf("lneg < zero       : %d\n", lneg < zero);
    printf("neg < one         : %d\n", neg < one);
    printf("neg < sizeof(int) : %d\n", neg < sizeof(int));
    printf("n - 1             : %zu\n", n - 1);
    return 0;
}
```

On 64-bit Linux the program prints 0, 1, 1, 1 and 0 for the five comparisons and 18446744073709551615 on the last line. Each value follows from Figure 4.

- `neg < zero` is 0: -1 converts to `unsigned int`, which gives 4294967295, and that is not less than 0.
- `neg < (int)zero` is 1, because it compares two `int` values.
- `lneg < zero` is 1, because `long` holds every `unsigned int` value here (step 5). On 64-bit Windows it would be 0.
- `neg < one` is 1, because an `unsigned char` promotes to `int`, so no unsigned type remains.
- `neg < sizeof(int)` is 0: `sizeof` yields a `size_t`, a 64-bit unsigned type here, so -1 becomes $2^{64} - 1$.
- `n - 1` with a `size_t` of 0 wraps to $2^{64} - 1 = 18446744073709551615$.

Compilers can catch the first and fifth comparisons.

> [!REALRUN] On a real machine
> GCC on x86-64 Linux, compiling `compare.c` with `-Wall -Wextra`, reports both mixed comparisons through `-Wsign-compare`, which `-Wextra` enables for C:
>
> ```text
> compare.c:10:44: warning: comparison of integer expressions of different signedness: ‘int’ and ‘unsigned int’ [-Wsign-compare]
> compare.c:14:44: warning: comparison of integer expressions of different signedness: ‘int’ and ‘long unsigned int’ [-Wsign-compare]
> ```
>
> Clang gives the same two warnings in its own words ("comparison of integers of different signs"). Neither compiler warns about `lneg < zero` or `neg < one`, because there the conversions keep every value.

The same conversion breaks loops. `for (unsigned i = n - 1; i >= 0; i--)` never ends, because `i >= 0` is always true for an unsigned `i` and decrementing 0 gives 4294967295; GCC's `-Wextra` reports the always-true comparison. A correct countdown tests before it decrements: `for (unsigned int i = n; i-- > 0; )`. Likewise `i < len - 1` with a `size_t` `len` of 0 compares against $2^{64} - 1$ and runs off the end of an empty string.

To avoid these bugs, keep sizes and indexes in one signedness, usually `size_t`; when a signed value must meet an unsigned one, test the sign first, as in `neg < 0 || (unsigned)neg < zero`; and compile with `-Wall -Wextra`.

> [!SEE] Practice in See
> - [Unsigned numbers wrap around](see:example/basics/unsigned-wraparound) shows `0 - 1` becoming a huge number and the signed-with-unsigned comparison trap.
> - [Conversions between number types](see:example/basics/implicit-conversions) mixes `int`, `char` and `double` in one expression and stores a `double` in an `int`.

<Quiz id="q5" />

## Floating and integer conversions {#float-int-conversions}

A floating value converted to an integer type loses its fractional part: the value is truncated toward zero, so 9.99 becomes 9 and -9.99 becomes -9. If the truncated value does not fit in the target type, the behaviour is undefined. This holds for unsigned targets too, so `(unsigned)-1.0` is undefined, unlike `(unsigned)-1`, which is 4294967295. On x86-64 an out-of-range conversion to `int` usually produces `INT_MIN`, -2147483648, for both large positive and large negative inputs, but a program must not rely on that.

An integer converted to a floating type is exact if the floating type can represent it. Otherwise the result is one of the two nearest representable values, in practice the nearest one. A `float` has a 24-bit significand, so it represents every integer up to $2^{24} = 16777216$, but $2^{24} + 1$ falls between two `float` values. A `double`, with a 53-bit significand, holds every 32-bit `int` exactly. [Floating-Point Numbers](/know-your-floats-better#rounding) explains the significand and why the gaps grow with the size of the number.

Inside expressions, step 1 of the usual arithmetic conversions decides whether a division is done in integers or in floating point, and the position of a cast matters.

```c title="floatint.c"
#include <stdio.h>

int main(void) {
    double d = 9.99, neg = -9.99;
    int a = 7, b = 2;
    int big = 16777217;           /* 2^24 + 1 */
    float f = big;                /* rounds */
    double exact = big;           /* exact */

    printf("(int)d = %d, (int)neg = %d\n", (int)d, (int)neg);
    printf("a / b           = %d\n", a / b);
    printf("(double)a / b   = %.1f\n", (double)a / b);
    printf("(double)(a / b) = %.1f\n", (double)(a / b));
    printf("a / 2.0         = %.1f\n", a / 2.0);
    printf("f = %.1f, exact = %.1f\n", f, exact);
    return 0;
}
```

The program prints 9 and -9 for the two truncations, then 3, 3.5, 3.0 and 3.5 for the four divisions, and finally `f = 16777216.0, exact = 16777217.0`.

In `(double)a / b` the cast applies to `a` alone, and step 1 then converts `b` to `double`, so the division is done in floating point. In `(double)(a / b)` the integer division has already produced 3 before the cast, so converting gives 3.0. The literal `2.0` is a `double`, so `a / 2.0` is a floating division without any cast. The last line shows a `float` rounding $2^{24} + 1$ down to $2^{24}$ while a `double` keeps it.

Truncation also means that `(int)(x + 0.5)` rounds positive numbers correctly but not negative ones: for $x = -2.7$ it gives $\operatorname{trunc}(-2.2) = -2$ instead of -3. The `lround` function from `<math.h>`, covered in [Arithmetic and Assignment](/what-handles-operations-in-c#rounding-functions), rounds both correctly.

<Quiz id="q6" />

## Overflow: unsigned wraparound and signed undefined behaviour {#overflow}

Figure 2 showed where each reading of the bits jumps. C treats the two jumps very differently.

Unsigned arithmetic cannot overflow in C: every result is reduced modulo $2^N$, the same rule that governs conversion to an unsigned type. `UINT_MAX + 1` is 0 and `0u - 1` is `UINT_MAX`, on every conforming compiler. Hash functions, checksums and ring-buffer indexes rely on this.

Signed arithmetic whose result does not fit in the type is undefined behaviour. The compiler may assume that a signed operation never overflows, and optimisers depend on that assumption: they may simplify `x + 1 > x` to 1 and treat a signed loop counter as one that never wraps.

```c title="overflow.c"
#include <limits.h>
#include <stdio.h>

int add_one(int x) { return x + 1; }
int plus_one_is_bigger(int x) { return x + 1 > x; }

int main(void) {
    unsigned int u = UINT_MAX, zero = 0;
    short s = SHRT_MAX;

    printf("UINT_MAX + 1 = %u\n", u + 1);
    printf("zero - 1     = %u\n", zero - 1);
    s += 1;   /* 32768 computed in int, then converted to short */
    printf("s            = %d\n", s);
    printf("add_one(INT_MAX)            = %d\n", add_one(INT_MAX));
    printf("plus_one_is_bigger(INT_MAX) = %d\n",
           plus_one_is_bigger(INT_MAX));
    return 0;
}
```

The first two lines print 0 and 4294967295, as unsigned arithmetic requires. The third line involves no overflow at all: `s += 1` computes $32767 + 1 = 32768$ in `int`, where it fits, and then converts 32768 to `short`. That conversion falls under rule 3, so it is implementation-defined, and GCC and Clang give -32768. The last two calls overflow, and what they print depends on the compiler.

<SeeLink src="verify/see/overflow.c" label="Step through this in See" />

In See the last line prints 0, and the run reports each signed overflow as it happens.

> [!REALRUN] On a real machine
> GCC on x86-64 Linux, built with `-fsanitize=undefined`, which adds run-time checks for many kinds of undefined behaviour:
>
> ```text
> overflow.c:4:31: runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'
> UINT_MAX + 1 = 0
> zero - 1     = 4294967295
> s            = -32768
> add_one(INT_MAX)            = -2147483648
> plus_one_is_bigger(INT_MAX) = 1
> ```
>
> The program claims that `INT_MAX + 1` is negative and also greater than `INT_MAX`. GCC replaced `x + 1 > x` with 1 even without optimisation, so the sanitizer found no addition to check there; Clang without optimisation performs that addition, reports it as well, and prints 0 on the last line. Without the sanitizer neither compiler says anything, and the sanitizer stays silent about `s += 1`, which is not undefined. Clang's `-fsanitize=undefined` also checks floating-to-integer conversions. Converting a `double` holding 1e10 to `int` produced the report below, and the converted value was -2147483648, the same value that GCC builds without any check printed.
>
> ```text
> runtime error: 1e+10 is outside the range of representable values of type 'int'
> ```

The table separates the cases that are easy to confuse.

| Situation | Behaviour |
|---|---|
| Unsigned arithmetic result out of range | defined: reduced modulo $2^N$ |
| Integer converted to an unsigned type | defined: reduced modulo $2^N$ |
| Integer converted to a signed type that cannot hold it | implementation-defined |
| Signed arithmetic result out of range | undefined |
| Floating value converted to an integer type that cannot hold it | undefined |

Since a signed overflow cannot be detected after it happens, test before the operation. For $b > 0$,

$$
\begin{aligned}
&a + b > \text{INT\_MAX}\\
\iff\; &a > \text{INT\_MAX} - b
\end{aligned}
$$

and the right-hand side cannot overflow, so `if (b > 0 && a > INT_MAX - b)` catches every overflowing addition with a positive `b`; a similar test with `INT_MIN` covers negative `b`. C23 adds `ckd_add`, `ckd_sub` and `ckd_mul` in `<stdckdint.h>`, which compute the result and report whether it fitted, and GCC and Clang have offered the same check as `__builtin_add_overflow` for years. [Defensive C](/secure-coding-in-c#integer-overflow) shows how integer overflow turns into security bugs.

> [!DEEPER] Going deeper: -fwrapv and the cost of undefined overflow
> GCC and Clang accept the option `-fwrapv`, which defines signed overflow as wrapping modulo $2^N$. With it, `plus_one_is_bigger(INT_MAX)` must return 0, and the optimiser may no longer assume that `i + 1 > i`. Compilers use that assumption to keep a 32-bit `int` loop counter in a 64-bit register and to compute in advance how many times a loop runs, so the option can make some loops slower. The sanitizer, which [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) presents alongside the debugger, finds the places where a program relies on overflow that C leaves undefined.

> [!SEE] Practice in See
> - [Signed integer overflow](see:lesson/signed-overflow) steps past the largest `int`; watch the signed value go wrong while the unsigned one wraps by rule.
> - [Factorials that wrap around](see:example/bugs/factorial-overflow) is a "find the bug" program: find the row where the table stops being right.

<Quiz id="q7" />

## Casts and the conversions you do not see {#casts}

A cast, written `(type) expression`, converts the value of the expression to the named type. It performs exactly the conversion that an assignment to a variable of that type would perform; it only makes the conversion explicit. A cast is a unary operator, so it binds more tightly than `*`, `/`, `+` and `-`, which is why `(double)a / b` converts only `a`. The result is a value: `(int)d` leaves `d` unchanged, and `(int)d = 5;` does not compile.

Besides the operators covered above, C converts values implicitly in four places.

- **Assignment and initialisation.** The right-hand side is converted to the type of the left-hand side. Narrowing needs no cast: `unsigned char low = big;` compiles silently with `-Wall -Wextra`. GCC's `-Wconversion` warns that it may change the value, and a cast silences that warning.
- **Arguments to a parameter with a declared type.** The argument is converted as if by assignment to the parameter's type. Passing a `char` to an `int` parameter is this ordinary conversion. [Functions and the Call Stack](/how-do-functions-work-in-c) covers declarations and parameters.
- **Return statements.** The returned value is converted as if by assignment to the function's return type.
- **Arguments in the `...` part of a call.** A function such as `printf` declares no type for these, so the default argument promotions apply: the integer promotions, plus `float` to `double`. That is why `%f` prints both `float` and `double` and `%c` takes an `int`, while `scanf`, which receives pointers, needs `%lf` for a `double *`, as [Talking to the Terminal](/basic-inputoutput-channels#scanf) showed.

```c title="casts.c"
#include <stdio.h>

void show(int v) {
    printf("show got %d\n", v);
}

int main(void) {
    unsigned int a = 100000;
    unsigned long long late = a * a;                     /* 32-bit product */
    unsigned long long early = (unsigned long long)a * a; /* 64-bit product */
    signed char sc = -1;
    float f = 1.5f;

    printf("late  = %llu\n", late);
    printf("early = %llu\n", early);
    show(3.99);            /* converted as if by assignment */
    show('Z');
    printf("%f %c\n", f, 'Z');   /* float -> double, char constant is int */
    printf("%x %x\n", (unsigned)sc, (unsigned char)sc);
    return 0;
}
```

The program prints `late  = 1410065408`, `early = 10000000000`, `show got 3`, `show got 90`, `1.500000 Z` and `ffffffff ff`, one per line.

The first two lines show the most common reason to write a cast. In `late`, the product `a * a` is computed in `unsigned int`, where $10^{10}$ is reduced modulo $2^{32}$:

$$
\begin{aligned}
10^{10} &= 2 \cdot 2^{32} + 1410065408
\end{aligned}
$$

The conversion to `unsigned long long` happens only after the product is computed, too late to help. Casting one operand first makes the usual arithmetic conversions carry out the whole multiplication in 64 bits. With `int` operands, the late version would be signed overflow, so the same mistake becomes undefined behaviour.

`show(3.99)` converts 3.99 to `int` as if by assignment, which truncates it to 3; GCC accepts it silently with `-Wall -Wextra` and warns with `-Wconversion`, while Clang warns about the literal by default. `show('Z')` passes 90 directly, because a character constant such as `'Z'` already has type `int` in C. The `printf` call promotes `f` to `double` and passes `'Z'` as an `int`. The last line prints `sc` two ways: `(unsigned)sc` sign-extends -1 to 32 one-bits, while `(unsigned char)sc` gives 255, which reaches `printf` as the `int` 255.

Casts are useful for forcing floating division, widening an operand before a multiplication, matching a `printf` conversion such as `%x` or `%p`, passing a `char` to the `<ctype.h>` functions as `unsigned char` (see [The String and Character Libraries](/string-functions-and-text-processing#unsigned-char)), and documenting an intended narrowing. A cast also stops the compiler from checking that conversion, so a cast added only to silence a warning can hide the bug the warning was about. Casts between pointer types follow other rules, covered in [const, void and invalid pointers](/const-void-and-invalid-pointers).

<Quiz id="q8" />

## Exercise: predict every line {#exercise}

Predict the six lines that this program prints on x86-64 Linux with GCC, where plain `char` is signed. GCC warns about line 15; decide why before reading the solution.

```c title="exercise.c"
#include <stdio.h>

int main(void) {
    unsigned char uc = 255;
    char c = uc;
    unsigned int u = 10;
    int i = -20;
    short s = -1;
    unsigned short us = 65535;

    printf("1: %d\n", c == uc);
    printf("2: %d\n", u + i > 5);
    printf("3: %u\n", u + i);
    printf("4: %d\n", s == us);
    printf("5: %d\n", -1 == 4294967295u);
    printf("6: %zu\n", sizeof(uc + uc));
    return 0;
}
```

> [!SOLUTION] Show solution
> 1. `char c = uc;` converts 255 to a signed 8-bit type that cannot hold it (rule 3), and GCC keeps the bits, so `c` is -1. In `c == uc` both operands promote to `int`, so the comparison is between -1 and 255, which differ. Line 1 prints `1: 0`. Where plain `char` is unsigned, as on ARM Linux, `c` is 255 and the line prints `1: 1`.
> 2. In `u + i`, step 4 converts -20 to `unsigned int`, and the sum is reduced modulo $2^{32}$:
>
>    $$
>    \begin{aligned}
>    u + i &= 10 + (2^{32} - 20)\\
>    &= 4294967286
>    \end{aligned}
>    $$
>
>    That is greater than 5, so line 2 prints `2: 1` and line 3 prints `3: 4294967286`.
> 3. In `s == us` both operands promote to `int` before any comparison, so the comparison is between -1 and 65535, which differ. Line 4 prints `4: 0`.
> 4. In `-1 == 4294967295u` the operands are an `int` and an `unsigned int`, so step 4 converts -1 to 4294967295, and the comparison is true. Line 5 prints `5: 1`. This is the comparison GCC warns about with `-Wsign-compare`.
> 5. `uc + uc` has type `int`, so line 6 prints `6: 4`.
>
> Lines 4 and 5 compare the same bit patterns, all ones against all ones in the low 16 or 32 bits, and give opposite answers. The short types promote to `int` before the comparison, so the -1 keeps its value; the `int` meets an `unsigned int` of equal rank, so the -1 becomes 4294967295.

This chapter treated `float` and `double` as black boxes with a fixed number of significand bits. [Floating-Point Numbers: IEEE 754 from the Inside](/know-your-floats-better) opens them up.
