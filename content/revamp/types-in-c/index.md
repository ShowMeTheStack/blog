---
title: "Data Types: Integers, Characters, Floating Types, sizeof, and Literals"
slug: "types-in-c"
date: "2023-12-15T03:55:17.577Z"
updated: "2026-12-13"
description: "Every value in C has a type that fixes its size, its range and what its bits mean. This chapter covers the integer, character, Boolean and floating types, the headers that describe them, the sizeof operator, and the type of every kind of literal."
tags: [c-programming, data-types, integers, char, bool, floating-point, sizeof, size-t, stdint, literals]
series: "c-programming"
series_order: 6
teaches: [integer-types, char-signedness, floating-types, limits-h, float-h, stdint-fixed-width, size-t, sizeof-operator, integer-literals-suffixes, octal-hex-binary-literals, char-literals-escapes, string-literals-readonly, bool-type]
mentions: [data-models, unsigned-wraparound, signed-overflow-ub, integer-promotion, twos-complement, ieee754-layout, subnormal-numbers, machine-epsilon, struct-padding-alignment, array-decay, variable-length-arrays, generic-selection, printf-format-specifiers, ctype-functions, int-for-eof, utf-8, void-type]
prerequisites: [a-very-gentle-introduction-to-c, structure-of-a-c-program, compile-time-versus-run-time]
merged_from: [types-in-c, size-matters, literally]
---

Bits in memory carry no meaning of their own. The byte 01000001 could be the number 65, the letter `A`, or one quarter of a larger number; the type of the object that holds it decides which. A type fixes how many bytes an object occupies, which values it holds, how its bits are read, and which operations the compiler generates for it.

This chapter covers the integer, character, Boolean and floating types, the headers that describe their limits, the `sizeof` operator, and the type of every literal. It builds on the [gentle tour](/a-very-gentle-introduction-to-c) and on [Compile Time vs Run Time](/compile-time-versus-run-time), which introduced warnings and undefined behaviour.

## What a type tells the compiler {#what-a-type-says}

For `int n = 65;` followed by `n + 1`, the compiler must know that `n` occupies four bytes on a typical machine, holds a signed whole number, and needs the processor's integer addition. If `n` were a `double`, the same `+` would become a floating-point addition on eight bytes. C checks types at compile time; at run time the bits carry no type information.

C sorts its types into a few families:

- The **integer types**: the character types `char`, `signed char` and `unsigned char`, the signed integers `short`, `int`, `long` and `long long` with an unsigned partner for each, and `bool`.
- The **floating types**: `float`, `double` and `long double`.
- The type **`void`**, which has no values. A function declared `void f(void)` returns nothing.
- The **derived types** built from these: arrays, pointers, structures, unions and functions.

C has no string type: a string is an array of `char` ending in a zero byte, as the section on [string literals](#string-literals) shows.

All sizes in C are counted in bytes, and a byte has `CHAR_BIT` bits, a constant from `<limits.h>`. The C standard requires at least 8, and every mainstream machine today uses exactly 8. A `char` is one byte by definition, so `sizeof(char)` is 1 on every implementation.

## The integer types {#integer-types}

Most numbers in a program are whole numbers: counts, indexes, sizes, character codes. C offers five sizes of signed integer: `signed char`, `short`, `int`, `long` and `long long`. Each has an unsigned partner with the same size that holds only values from zero upward, such as `unsigned int`.

The C standard does not fix the sizes. It gives each type a minimum width and requires each type in that list to hold every value of the one before it. `<limits.h>` reports what your implementation chose, with `INT_MIN`, `INT_MAX`, `UINT_MAX` and matching names for the other types, and the program below prints them.

```c title="limits.c"
#include <limits.h>
#include <stdio.h>

int main(void) {
    printf("CHAR_BIT = %d\n", CHAR_BIT);
    printf("char      %zu %d %d\n", sizeof(char),
           CHAR_MIN, CHAR_MAX);
    printf("sch/uch   %zu %d %d %d\n", sizeof(signed char),
           SCHAR_MIN, SCHAR_MAX, UCHAR_MAX);
    printf("short     %zu %d %d %d\n", sizeof(short),
           SHRT_MIN, SHRT_MAX, USHRT_MAX);
    printf("int       %zu %d %d %u\n", sizeof(int),
           INT_MIN, INT_MAX, UINT_MAX);
    printf("long      %zu %ld %ld %lu\n", sizeof(long),
           LONG_MIN, LONG_MAX, ULONG_MAX);
    printf("long long %zu %lld %lld %llu\n",
           sizeof(long long), LLONG_MIN, LLONG_MAX, ULLONG_MAX);
    return 0;
}
```

Each specifier matches its argument: `%ld` for `long`, `%llu` for `unsigned long long`, and `%zu` for the result of `sizeof` (see [size_t](#size-t)); [the next chapter](/basic-inputoutput-channels#length-modifiers) covers them all. On 64-bit Linux the program reports the following, shown next to the guaranteed minimum widths.

| Type | Guaranteed width | 64-bit Linux | Largest value there |
|---|---|---|---|
| `signed char` | 8 bits | 1 byte | 127 |
| `short` | 16 bits | 2 bytes | 32767 |
| `int` | 16 bits | 4 bytes | 2147483647 |
| `long` | 32 bits | 8 bytes | 9223372036854775807 |
| `long long` | 64 bits | 8 bytes | 9223372036854775807 |

Each signed type with $N$ bits holds $-2^{N-1}$ to $2^{N-1}-1$ on these machines, so `int` runs from -2147483648 to 2147483647, and the unsigned partner holds 0 to $2^N - 1$: `UINT_MAX` is 4294967295 and `ULONG_MAX` is 18446744073709551615. The standard promises only -32767 to 32767 for `int`, enough for the 16-bit `int` of early PCs and some microcontrollers; current desktops, servers and phones use 32 bits. C23 requires two's complement and lowers the minimum to -32768. [The conversions chapter](/type-promotion-in-c#twos-complement) explains why the negative side has one extra value.

The two families behave differently at their limits. Unsigned arithmetic wraps around: `UINT_MAX + 1u` is 0. Signed overflow, such as `INT_MAX + 1`, is undefined behaviour that a correct program must avoid, as [Compile Time vs Run Time](/compile-time-versus-run-time#signed-overflow) showed. [The conversions chapter](/type-promotion-in-c#overflow) covers both.

> [!DEEPER] Going deeper: many spellings, one type
> `short`, `short int`, `signed short` and `signed short int` are all one type; `unsigned` on its own means `unsigned int`; `signed` on its own means `int`. The order of the words is free, so `int long unsigned` is a legal, if unkind, way to write `unsigned long`.

### Data models: why long has no fixed size {#data-models}

Compilers for a given platform agree on a convention for the sizes of `int`, `long` and pointers, called a data model. [Seeing C Run](/see-the-c-workbench#ilp32-vs-lp64) compared the three in common use: ILP32 in See, LP64 on 64-bit Linux and macOS, where `long` and pointers are 64 bits, and LLP64 on 64-bit Windows, where only `long long` and pointers are. Code that keeps a pointer or a file size in a `long` works on 64-bit Linux and loses its upper half on 64-bit Windows. A program that needs a definite width should use the types from [`<stdint.h>`](#stdint).

**Question.** A 16-bit `unsigned short` and a 16-bit `short` hold which ranges? Write the largest value of each as a power of two.

> [!SOLUTION] Show solution
> 1. An unsigned type with 16 bits uses all bits for magnitude, so it holds every value from 0 to the largest 16-bit pattern:
>
>    $$
>    2^{16} - 1 = 65535
>    $$
>
> 2. A signed type with 16 bits spends one bit's worth of range on the sign. On a two's complement machine, which every current machine is, it holds
>
>    $$
>    \begin{aligned}
>    \text{min} &= -2^{15} = -32768\\
>    \text{max} &= 2^{15} - 1 = 32767
>    \end{aligned}
>    $$
>
> 3. Both types have $2^{16} = 65536$ values; the signed type moves half of them below zero. `USHRT_MAX`, `SHRT_MIN` and `SHRT_MAX` in `<limits.h>` give exactly these numbers on 64-bit Linux.

> [!SEE] Practice in See
> - [Types and their sizes](see:lesson/types-sizes) shows each variable's box widen with its size, and the Bytes panel shows the four bytes of an `int`.
> - [The smallest and largest values](see:example/basics/limits-of-types) prints the ranges from `<limits.h>` and works the `int` range out from its size.

<Quiz id="q1" />

## Characters and the three char types {#char-signedness}

A `char` holds a character code, which is a small integer. In ASCII, which all common character sets follow for the first 128 codes, `'A'` is 65, `'a'` is 97 and the digit `'0'` is 48. So you can compute with characters: `'A' + 1` is 66, the code of `'B'`, and for a digit character `c`, `c - '0'` is its numeric value.

C has three distinct character types, `char`, `signed char` and `unsigned char`, although plain `char` must have the same range and representation as one of the other two. Which one is implementation-defined: each compiler and platform must choose and document it. Plain `char` is signed on x86, x86-64 and Apple's ARM processors, and unsigned on ARM and PowerPC Linux. `CHAR_MIN` and `CHAR_MAX` reveal the choice: 0 and 255 for an unsigned `char`, -128 and 127 for a signed one.

The difference appears once a byte has its top bit set, which never happens in ASCII text. In UTF-8, the encoding of Linux and the web, "café" stores `é` as the two bytes 0xC3 and 0xA9. The program below prints each byte as a number.

```c title="charsign.c"
#include <limits.h>
#include <stdio.h>

int main(void) {
    char word[] = "caf\xc3\xa9";   /* "café" in UTF-8 */

    printf("CHAR_MIN = %d, CHAR_MAX = %d\n", CHAR_MIN, CHAR_MAX);
    for (int i = 0; word[i] != '\0'; i++)
        printf("%d ", word[i]);
    printf("\n");
    return 0;
}
```

<SeeLink src="verify/see/charsign.c" label="Step through this in See" />

Compiled with gcc or clang on x86-64 Linux, it prints `CHAR_MIN = -128, CHAR_MAX = 127` and then `99 97 102 -61 -87`. With the gcc option `-funsigned-char`, which makes plain `char` unsigned as on ARM Linux, the same bytes print as `CHAR_MIN = 0, CHAR_MAX = 255` and `99 97 102 195 169`. In See, where plain `char` is signed, you can watch the bytes of `word` in memory next to the negative numbers the loop prints.

![The byte 0xC3 read as unsigned char gives 195 and read as signed char gives -61](figures/char-byte.svg)

*Figure 1. The same eight bits mean 195 as an unsigned char and -61 as a signed char, because the top bit weighs -128 instead of 128.*

These rules settle when to use each type:

- Use `char` for text. String functions and string literals use it.
- Use `unsigned char` for raw bytes, such as file contents, network data or the bytes of an object. Code that tests `c >= 0x80` or uses a byte as an array index breaks on x86 if `c` is a plain `char`, because the byte 0xC3 reads as -61 there.
- Use `signed char` only for small signed numbers.

Two library rules follow. The `<ctype.h>` tests such as `isalpha` need an `unsigned char` value or `EOF`, so convert a plain `char` first ([string library chapter](/string-functions-and-text-processing#unsigned-char)). `getchar` returns an `int` to keep the bytes 0 to 255 distinct from `EOF`, so do not store it in a `char` ([file chapter](/files-as-databases-writing-and-reading-files#int-for-eof)).

> [!DEEPER] Going deeper: char arithmetic happens in int
> In an expression, a character or `short` value is first converted to `int`, the integer promotion of [the conversions chapter](/type-promotion-in-c#integer-promotion). So for a `char c`, `sizeof c` is 1 while `sizeof(c + 1)` is 4 on 64-bit Linux. The three char types stay distinct even where `char` is signed: `_Generic`, shown with [integer literals](#integer-literals), picks three different branches for them.

> [!SEE] Practice in See
> - [A char is a small number](see:lesson/char-ascii) follows `'A' + 1` and `c - '0'` in the Bytes panel.
> - [Conversions between number types](see:example/basics/implicit-conversions) shows a `char` becoming an `int` inside an expression.

<Quiz id="q2" />

## The bool type {#bool-type}

C99 added a type for truth values, `_Bool`, and the header `<stdbool.h>` defines the friendlier names `bool`, `true` (1) and `false` (0). In C23 all three are [keywords](/structure-of-a-c-program#keywords); the series includes `<stdbool.h>` so that programs also build as C17.

`bool` is an unsigned integer type with one rule that sets it apart: converting any scalar value to `bool` gives 0 if the value compares equal to zero and 1 otherwise. Any other unsigned type keeps the low bits of an integer, and any other integer type drops the fraction of a floating value, so the results differ:

| Assignment | Result |
|---|---|
| `bool b = 0.5;` | `b` is 1, because 0.5 is not zero |
| `int i = 0.5;` | `i` is 0, because the fraction is dropped |
| `bool c = 256;` | `c` is 1 |
| `unsigned char u = 256;` | `u` is 0, because only the low 8 bits remain |

On common platforms `sizeof(bool)` is 1. In C17 `true` is a macro for the `int` constant 1, so `sizeof true` is 4, while in C23 `true` has type `bool` and `sizeof true` is 1. [The logic chapter](/are-you-logical#truth-values) uses `bool` for the results of comparisons and logical operators.

<Quiz id="q3" />

## The floating types {#floating-types}

Measurements and averages need fractions and a wide range of magnitudes. C provides three floating types, `float`, `double` and `long double`, each storing a sign, a binary fraction called the significand, and an exponent. On all current hardware `float` and `double` follow the IEEE 754 standard, with 4 and 8 bytes; [the floating-point chapter](/know-your-floats-better#layout) takes the format apart.

The header `<float.h>` describes each type with names prefixed `FLT_`, `DBL_` or `LDBL_`. The most useful are these:

- `FLT_DIG`: the number of significant decimal digits that survive a round trip through the type. It is 6 for `float` and 15 for `double`, counting significant digits wherever the decimal point falls.
- `FLT_MIN`: the smallest positive *normal* value, about $1.18 \times 10^{-38}$ for `float`. Smaller [subnormal](/know-your-floats-better#subnormal) values exist, down to `FLT_TRUE_MIN` (C11), about $1.4 \times 10^{-45}$.
- `FLT_MAX`: the largest finite value, about $3.4 \times 10^{38}$.
- `FLT_EPSILON`: the [gap between 1 and the next representable value](/know-your-floats-better#rounding), $2^{-23}$ for `float` and $2^{-52}$ for `double`.

```c title="floats.c"
#include <float.h>
#include <stdio.h>

int main(void) {
    printf("sizes:  %zu %zu %zu\n", sizeof(float),
           sizeof(double), sizeof(long double));
    printf("digits: %d %d %d\n", FLT_DIG, DBL_DIG, LDBL_DIG);
    printf("FLT_MIN      = %g\n", FLT_MIN);
    printf("FLT_TRUE_MIN = %g\n", FLT_TRUE_MIN);
    printf("FLT_MAX      = %g\n", FLT_MAX);
    printf("FLT_EPSILON  = %g\n", FLT_EPSILON);
    printf("DBL_MIN      = %g\n", DBL_MIN);
    printf("DBL_MAX      = %g\n", DBL_MAX);
    printf("DBL_EPSILON  = %g\n", DBL_EPSILON);

    float big = 123456789.0f;
    float f = 3.14;
    printf("big = %.1f\n", big);
    printf("f == 3.14 is %d, f == 3.14f is %d\n",
           f == 3.14, f == 3.14f);
    return 0;
}
```

The `%g` conversion prints six significant digits and switches to exponent form for very large or small values. On x86-64 Linux the program reports:

| | `float` | `double` | `long double` |
|---|---|---|---|
| Size in bytes | 4 | 8 | 16 |
| Significant digits (`_DIG`) | 6 | 15 | 18 |
| Smallest normal (`_MIN`) | 1.17549e-38 | 2.22507e-308 | |
| Largest (`_MAX`) | 3.40282e+38 | 1.79769e+308 | |
| `_EPSILON` | 1.19209e-07 | 2.22045e-16 | |

`FLT_TRUE_MIN` prints as 1.4013e-45. The line `big = 123456792.0` shows the digit limit: 123456789 has nine significant digits, too many for a `float`, and the nearest `float` is 123456792. The last line, `f == 3.14 is 0, f == 3.14f is 1`, is explained under [floating literals](#floating-literals).

Use `double` as the default for fractional values; choose `float` when memory or bandwidth matters more than precision, as in large arrays or graphics. `long double` is the least portable type: the 80-bit x87 format padded to 16 bytes, with 18 significant digits, on x86-64 Linux; a 128-bit format with about 33 digits on 64-bit ARM Linux; plain `double` with Microsoft's compiler and on Apple's ARM processors.

**Question.** A classmate says that `float` stores numbers "to 6 decimal places" and that 1.2e-38 is the smallest positive `float`. Correct both statements.

> [!SOLUTION] Show solution
> 1. `FLT_DIG` is 6, which counts significant digits: 0.000001234567 and 123456.7 fit equally well, while 123456789.0, with nine digits, comes back as 123456792.
> 2. The precision follows from the 24-bit significand. One step in the last bit, relative to the value, is about
>
>    $$
>    2^{-23} \approx 1.19 \times 10^{-7}
>    $$
>
>    which allows 6 to 7 reliable decimal digits.
> 3. `FLT_MIN`, about $1.18 \times 10^{-38}$, is the smallest positive *normal* `float`. Below it the format has subnormal numbers with fewer significant bits, down to `FLT_TRUE_MIN`:
>
>    $$
>    2^{-149} \approx 1.4 \times 10^{-45}
>    $$

<Quiz id="q4" />

## Fixed-width integers and size_t {#stdint}

File formats, network protocols and hardware registers need exact widths, which `long` cannot promise. C99 added `<stdint.h>` to name them:

| Type | Meaning |
|---|---|
| `int8_t`, `int16_t`, `int32_t`, `int64_t` | exactly 8, 16, 32 or 64 bits, two's complement, no padding |
| `uint8_t` to `uint64_t` | the unsigned versions |
| `int_least16_t` | the smallest type with at least 16 bits |
| `int_fast16_t` | the type with at least 16 bits that is fastest to use |
| `intmax_t`, `uintmax_t` | the widest integer types |
| `intptr_t`, `uintptr_t` | integers wide enough to hold a pointer value |

The exact-width types are optional, since a machine without 8-bit bytes cannot provide `int8_t`, but every mainstream platform has them, with limits such as `INT32_MAX`.

Printing these types needs care: `int64_t` is `long` on 64-bit Linux and `long long` on 64-bit Windows, so no single `%` specifier is correct for both. `<inttypes.h>` defines macros such as `PRId64`, for a signed 64-bit value, that expand to the right specifier as a string; placed between two string pieces, the macro joins them into one format, as adjacent [string literals](#string-literals) are concatenated.

```c title="fixed.c"
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

int main(void) {
    int8_t small = -100;
    uint16_t port = 8080;
    int64_t big = INT64_MAX;
    size_t n = sizeof big;

    printf("small = %" PRId8 "\n", small);
    printf("port  = %" PRIu16 "\n", port);
    printf("big   = %" PRId64 "\n", big);
    printf("n = %zu, SIZE_MAX = %zu\n", n, SIZE_MAX);
    printf("least16 %zu, fast16 %zu, intmax %zu\n",
           sizeof(int_least16_t), sizeof(int_fast16_t),
           sizeof(intmax_t));
    return 0;
}
```

The program prints the three values, then `n = 8, SIZE_MAX = 18446744073709551615`, and finally `least16 2, fast16 8, intmax 8`: "fast" is the library's choice, and on x86-64 Linux `int_fast16_t` is a full 8-byte `long`.

### size_t, the type of sizes {#size-t}

`size_t`, defined in `<stddef.h>`, `<stdio.h>` and other headers, is the unsigned type that `sizeof` yields and the library uses for sizes and counts: `strlen` returns one, and `malloc` takes one. It can hold the size of any object, up to `SIZE_MAX`; its signed companion `ptrdiff_t` holds the difference of two pointers.

Print a `size_t` with `%zu`. `%lu` happens to work on 64-bit Linux, where `size_t` is `unsigned long`, but on 64-bit Windows `size_t` is `unsigned long long` while `unsigned long` is 4 bytes, and a mismatched specifier is undefined behaviour.

Because `size_t` is unsigned, it can never be negative, and that breaks a natural countdown loop. With `int a[3] = {10, 20, 30};` and `n` holding the count 3, the loop `for (size_t i = n - 1; i >= 0; i--)` should print `a` backwards, but its condition `i >= 0` is always true. After `i` reaches 0, `i--` wraps it around to `SIZE_MAX`, and `a[i]` reads far outside the array, which is undefined behaviour. One correct form tests before decrementing: `for (size_t i = n; i-- > 0; )` visits 2, 1, 0 and stops, printing 30, 20 and 10.

> [!REALRUN] On a real machine
> gcc 15 on x86-64 Linux, compiling `countdown.c` with `-Wall -Wextra`, reports the bug in the loop on line 6:
>
> ```text
> countdown.c: In function ‘main’:
> countdown.c:6:30: warning: comparison of unsigned expression in ‘>= 0’ is always true [-Wtype-limits]
>     6 |     for (size_t i = n - 1; i >= 0; i--)
>       |                              ^~
> ```
>
> The warning comes from `-Wtype-limits`, which `-Wextra` enables. clang 21 with the same options compiles the loop silently.

<Quiz id="q5" />

## The sizeof operator {#sizeof}

The unary operator `sizeof` gives the size in bytes of a type or an expression, as a `size_t`. A type needs parentheses, as in `sizeof(int)`; for an expression they are optional, as in `sizeof x`.

The compiler computes `sizeof` from the type alone, at compile time, and does not evaluate its operand. The program below shows the behaviours interviewers ask about.

```c title="sizeof_demo.c"
#include <stdio.h>

void show(int a[5]) {
    printf("in show: sizeof a = %zu\n", sizeof a);
}

int main(void) {
    int a[5] = {1, 2, 3, 4, 5};
    int i = 1;
    size_t s = sizeof i++;

    printf("sizeof a = %zu, count = %zu\n",
           sizeof a, sizeof a / sizeof a[0]);
    show(a);
    printf("s = %zu, i = %d\n", s, i);
    printf("sizeof(5 + 3) = %zu, sizeof 2.0 * 3 = %zu\n",
           sizeof(5 + 3), sizeof 2.0 * 3);
    printf("sizeof(char) = %zu, sizeof(int *) = %zu\n",
           sizeof(char), sizeof(int *));
    return 0;
}
```

<SeeLink src="verify/see/sizeof_demo.c" label="Step through this in See" />

On 64-bit Linux the program prints:

| Output line | Why |
|---|---|
| `sizeof a = 20, count = 5` | five 4-byte elements; 20 / 4 elements |
| `in show: sizeof a = 8` | the parameter is a pointer |
| `s = 4, i = 1` | `i++` was never evaluated |
| `sizeof(5 + 3) = 4, sizeof 2.0 * 3 = 24` | `5 + 3` is an `int`; `(sizeof 2.0) * 3` is 8 × 3 |
| `sizeof(char) = 1, sizeof(int *) = 8` | a char is one byte; pointers are 8 bytes |

`sizeof a / sizeof a[0]`, total size divided by element size, is the standard idiom for an [array's element count](/introduction-to-arrays#sizeof-count). In See, a 32-bit machine, pointers are 4 bytes, so the second and fifth lines print 4 where the table shows 8; stepping into `show` displays its parameter `a` as a pointer to the array in `main`.

The idiom fails inside `show`. The compiler adjusts a parameter declared as an array, `int a[5]`, to a pointer, `int *a`, and the call passes the address of the first element. So `sizeof a` there is the size of that pointer, 8, whatever the length of the caller's array. gcc and clang both warn about `sizeof` on an array parameter; the usual cure is to pass the length as a second parameter, as [the arrays chapter](/introduction-to-arrays#passing) does.

![main's array a occupies addresses 1000 to 1019, 20 bytes; show's parameter a stored at 2000 holds 1000 and has size 8](figures/sizeof-array-param.svg)

*Figure 2. sizeof measures the array in main and only the pointer in show.*

In `sizeof 2.0 * 3`, `sizeof` binds tighter than multiplication, so it applies to `2.0` alone, a `double` of 8 bytes, and the product is 24. Writing `sizeof(2.0 * 3)` would give 8.

**Question.** In `void f(int a[10])`, on 64-bit Linux, what is `sizeof a / sizeof a[0]`, and why?

> [!SOLUTION] Show solution
> 1. The parameter declaration `int a[10]` is adjusted to `int *a`; the 10 is ignored. So `sizeof a` is the size of a pointer, 8 bytes on 64-bit Linux.
> 2. `a[0]` is still an `int`, so `sizeof a[0]` is 4.
> 3. The expression divides the two:
>
>    $$
>    8 \div 4 = 2
>    $$
>
>    The result, 2, has nothing to do with the 10 elements. gcc and clang both warn about this use of `sizeof`.

> [!DEEPER] Going deeper: the corners of sizeof
> - The operand is evaluated in exactly one case: a variable length array, whose size is known only at run time. After `int n = 3;`, the expression `sizeof(int[n++])` is 12 and does increment `n` to 4. [The arrays chapter](/introduction-to-arrays#vla) introduces variable length arrays.
> - `sizeof int` without parentheses does not compile, because the parentheses are part of the syntax for a type name.
> - Applying `sizeof` to a function or to `void` is a constraint violation. gcc accepts both as an extension and gives 1; it warns about them with `-Wpedantic`.
> - `sizeof(char)` is 1 even on a machine with 16-bit bytes, because `sizeof` counts bytes and a byte is defined as the size of a `char`.
> - clang warns that `sizeof i++` has a side effect in an unevaluated context; gcc compiles it silently.
> - For a structure, `sizeof` includes the padding inserted to align members: a structure of an `int`, a `char` and a `double` has 13 bytes of members and size 16 on x86-64, because the `double` must start at a multiple of 8 ([structures chapter](/you-need-structures#padding-alignment)).

<Quiz id="q6" />

## Integer literals {#integer-literals}

A literal, which the C standard calls a constant, writes a value directly in the source. Each has a type that decides how arithmetic on it behaves and which `printf` specifier matches it.

An integer literal can be written in four bases:

| Form | Example | Value |
|---|---|---|
| Decimal | `26` | 26 |
| Octal, with a leading `0` | `032` | 26 |
| Hexadecimal, with `0x` or `0X` | `0x1A` | 26 |
| Binary, with `0b` or `0B` (C23) | `0b11010` | 26 |

The octal zero is a classic trap: `int zip = 01234;` stores 668, and `09` does not compile. Binary literals are standard only from C23, but gcc and clang have long accepted them as an extension, warning under `-Wpedantic`. C23 also allows a single quote as a digit separator, so `1'000'000` is one million.

A suffix requests a type: `u` or `U` for unsigned, `l` or `L` for `long`, `ll` or `LL` for `long long`, combined in any order as in `100UL` or `5uLL`. Use the capital `L`, because a lowercase `l` looks like the digit 1.

Without a suffix, a literal takes the first type in a list that can represent its value. For a decimal literal the list is `int`, `long`, `long long`. For an octal, hexadecimal or binary literal, unsigned types are tried as well, because these forms often write bit patterns.

![Two ladders: decimal tries int, long, long long; octal, hex and binary try int, unsigned int, long, unsigned long, long long, unsigned long long](figures/literal-type-ladder.svg)

*Figure 3. An integer literal without a suffix takes the first type that can hold its value. The examples are for 64-bit Linux.*

The program below prints each literal as written next to its type, chosen by `_Generic`, a C11 generic selection that picks an expression by the type of its operand; [the preprocessor chapter](/the-c-preprocessor#stringize-paste) explains the macros.

```c title="literal_types.c"
#include <stdio.h>

#define TYPE(x) _Generic((x), int: "int",           \
    unsigned: "unsigned int", long: "long",          \
    unsigned long: "unsigned long",                  \
    long long: "long long", default: "other")
#define SHOW(x) printf("%-12s %s\n", #x, TYPE(x))

int main(void) {
    SHOW(100);
    SHOW(100u);
    SHOW(100L);
    SHOW(2147483647);
    SHOW(2147483648);
    SHOW(0x7FFFFFFF);
    SHOW(0xFFFFFFFF);
    SHOW(-2147483648);
    SHOW('A');
    printf("012 = %d, 0x1F = %d\n", 012, 0x1F);
    return 0;
}
```

On 64-bit Linux, gcc and clang agree:

| Literal | Type | Reason |
|---|---|---|
| `100`, `100u`, `100L` | `int`, `unsigned int`, `long` | small value; suffix decides |
| `2147483647` | `int` | equals `INT_MAX` |
| `2147483648` | `long` | too big for `int` |
| `0x7FFFFFFF` | `int` | fits in `int` |
| `0xFFFFFFFF` | `unsigned int` | too big for `int`, fits `unsigned int` |
| `-2147483648` | `long` | minus applied to a `long` |
| `'A'` | `int` | see [character constants](#char-constants) |

The last line prints `012 = 10, 0x1F = 31`.

The row for `-2147483648` surprises most people, because that value is exactly `INT_MIN`. C has no negative literals: this is unary minus applied to `2147483648`, which is already a `long`, so the result is a `long`. That is why `<limits.h>` on Linux defines `INT_MIN` as `(-INT_MAX - 1)`, which has type `int`. Under the LLP64 and ILP32 models, where `long` has 32 bits, `2147483648` skips to `long long` instead.

> [!DEEPER] Going deeper: -2147483648 in C90
> C90 had no `long long` and put `unsigned long` in the decimal list, so on a 32-bit machine `-2147483648` was the unsigned value 2147483648, a positive number.

**Question.** What are the value and type of `010 + 0x10 + 0b10`, and what is the type of `0x80000000` on 64-bit Linux?

> [!SOLUTION] Show solution
> 1. Convert each literal to decimal. `010` is octal, `0x10` is hexadecimal and `0b10` is binary:
>
>    $$
>    \begin{aligned}
>    010 &= 1 \cdot 8 = 8\\
>    \texttt{0x10} &= 1 \cdot 16 = 16\\
>    \texttt{0b10} &= 1 \cdot 2 = 2
>    \end{aligned}
>    $$
>
> 2. All three are small enough for `int`, so the sum has type `int` and value $8 + 16 + 2 = 26$.
> 3. `0x80000000` is $2^{31} = 2147483648$, one more than `INT_MAX`. It is hexadecimal, so the next type tried is `unsigned int`, whose maximum is $2^{32} - 1$, and the value fits. Its type is `unsigned int`, while the decimal `2147483648` is a `long`.

<Quiz id="q7" />

### Floating literals {#floating-literals}

A floating literal has a decimal point, an exponent or both: `3.14`, `.5`, `5.`, `1.5e2` (which is 150) and `2e-3` (0.002). Without a suffix its type is `double`. The suffix `f` or `F` makes it a `float` and `l` or `L` a `long double`, so `sizeof 3.14` is 8, `sizeof 3.14f` is 4 and `sizeof 3.14L` is 16 on x86-64 Linux. C99 added hexadecimal floating literals, which give the exact binary value: `0x1.8p1` means $1.5 \times 2^1 = 3$.

That explains the last line of `floats.c`. In `float f = 3.14;`, the literal is a `double`, and the initialisation rounds it to the nearest `float`. Neither type can store 3.14 exactly, and the two roundings land on different values:

$$
\begin{aligned}
\text{float: } & 3.1400001049\ldots\\
\text{double: } & 3.1400000000000001\ldots
\end{aligned}
$$

In `f == 3.14`, `f` is converted to `double` and the values differ, so the result is 0. In `f == 3.14f` both sides are the same `float`, and the result is 1. clang warns that the first comparison is always false. Write `3.14f` when you mean a `float`.

## Character constants and escape sequences {#char-constants}

A character constant such as `'A'` has type `int` in C, with the character's code as its value: `'A'` is 65 and `sizeof 'A'` is 4 on 64-bit Linux. In C++ it has type `char` and size 1, a classic difference between the languages.

Characters that cannot appear directly between the quotes are written with an escape sequence starting with a backslash:

| Escape | Meaning | Escape | Meaning |
|---|---|---|---|
| `\n` | newline (10) | `\\` | backslash |
| `\t` | horizontal tab (9) | `\'` | single quote |
| `\r` | carriage return (13) | `\"` | double quote |
| `\0` | null character (0) | `\a` | alert (bell) |
| `\b` | backspace | `\f`, `\v` | form feed, vertical tab |

Two numeric forms write any code. An octal escape is a backslash followed by one to three octal digits, so `'\101'` is 65, the code of `'A'`, and `'\0'` is the octal escape for zero. A hexadecimal escape is `\x` followed by hexadecimal digits, so `'\x41'` is also 65.

An octal escape ends after three digits, while a hexadecimal escape consumes every hexadecimal digit that follows. The string `"\x41BC"` is therefore not "ABC": it contains the single escape `\x41BC`, whose value is too large for a `char`; gcc warns that it is out of range, and clang rejects it. To end a hexadecimal escape early, split the string, as in `"\x41" "BC"`, or use octal, `"\101BC"`; both give "ABC".

Do not confuse the null character `'\0'`, value 0, with the digit `'0'`, value 48.

> [!DEEPER] Going deeper: wider characters and multi-character constants
> A constant with more than one character, such as `'AB'`, is allowed but its value is implementation-defined. gcc warns with `-Wmultichar` and gives 16706, which is $\texttt{0x4142}$, the two codes side by side. Prefixes select wider character types: `L'x'` has type `wchar_t`, `u'x'` has `char16_t` and `U'x'` has `char32_t`; a universal character name such as `\u00E9` names a character by its Unicode code point, here `é`. The same prefixes apply to string literals, and `u8"..."` marks a UTF-8 string. [The strings chapter](/strings-in-c-are-special) has the details.

## String literals {#string-literals}

A string literal such as `"Hi"` denotes an array of `char` holding the characters followed by a null character. `"Hi"` is the three bytes `'H'`, `'i'` and `'\0'`, so `sizeof "Hi"` is 3, while `strlen("Hi")`, which counts characters up to the null, is 2. Even the empty string `""` occupies one byte.

Adjacent string literals are joined at compile time, in one of the [translation phases](/compile-time-versus-run-time#translation-phases), so `"Hello, " "world"` is the literal `"Hello, world"`; the `PRId64` macros of [`<inttypes.h>`](#stdint) rely on this.

```c title="strlit.c"
#include <stdio.h>
#include <string.h>

int main(void) {
    const char *msg = "Hello, " "world";
    char copy[] = "Hi";

    copy[0] = 'h';
    printf("%s | %s\n", msg, copy);
    printf("sizeof \"Hi\" = %zu, strlen = %zu\n",
           sizeof "Hi", strlen("Hi"));
    printf("sizeof copy = %zu, sizeof msg = %zu\n",
           sizeof copy, sizeof msg);
    printf("sizeof 'A' = %zu, 'A' = %d, '\\101' = %d\n",
           sizeof 'A', 'A', '\101');
    printf("tab[\t] quote[\"] backslash[\\]\n");
    return 0;
}
```

<SeeLink src="verify/see/strlit.c" label="Step through this in See" />

The program prints `Hello, world | hi`, `sizeof "Hi" = 3, strlen = 2`, `sizeof copy = 3, sizeof msg = 8` and `sizeof 'A' = 4, 'A' = 65, '\101' = 65`, then a line with a real tab, a double quote and a backslash between brackets.

The two declarations differ: `copy` is a new 3-byte array initialised from the literal, so the program may change `copy[0]`, while `msg` holds the address of the literal, and `sizeof msg` is the size of that pointer. In See, a 32-bit machine, `sizeof msg` prints 4, and the memory view shows `copy` as its own three bytes on the stack.

A string literal must not be modified. For historical reasons its type in C is `char[N]`, without `const`, so `char *s = "Hello";` compiles without a diagnostic. Yet the C standard makes [changing a literal](/strings-in-c-are-special#modifying-literals) undefined behaviour, and on Linux literals live in read-only memory. Declare pointers to literals as `const char *`, so that the compiler rejects a write through them. For the plain `char *` form, the gcc option `-Wwrite-strings` gives string literals the type `const char[N]`, so gcc then warns at the declaration `char *s = "Hello";` itself.

> [!REALRUN] On a real machine
> A small program assigns `"Hello"` to a plain `char *s` and then executes `s[0] = 'J';`. Built with gcc on x86-64 Linux as `strlit_write.gcc`, it compiles cleanly with `-Wall -Wextra` and is killed when it runs:
>
> ```text
> $ ./strlit_write.gcc; echo "exit status $?"
> /usr/bin/bash: line 1:     3 Segmentation fault         (core dumped) ./strlit_write.gcc
> exit status 139
> ```
>
> The shell reports exit status 139, which is $128 + 11$: the program was stopped by signal 11, `SIGSEGV`, a segmentation fault, because the store hit the read-only page that holds the literal. Rebuilt with `-Wwrite-strings`, gcc reports the declaration:
>
> ```text
> warning: initialization discards ‘const’ qualifier from pointer target type
> ```

Two identical literals may or may not share storage, so `"Hi" == "Hi"` may be true or false. [The strings chapter](/strings-in-c-are-special#where-strings-live) covers where literals live and how character arrays and `char` pointers differ.

> [!SEE] Practice in See
> - [Escape sequences in strings](see:example/basics/escape-sequences) shows that each escape takes a single byte, and that `%s` stops at an embedded `\0`.
> - [Writing numbers in decimal, hex and octal](see:example/basics/number-literals) writes one value three ways and compares their sizes.

<Quiz id="q8" />

## Exercise: predict the sizes {#exercise-sizes}

Predict the twelve numbers this program prints on 64-bit Linux, then check the solution.

```c title="exercise.c"
#include <stdio.h>

int main(void) {
    char c = 'x';
    short s = 7;
    long n = 5;
    double d = 2.5;
    int a[10];

    printf("%zu %zu %zu\n", sizeof c, sizeof 'x', sizeof(c + 1));
    printf("%zu %zu %zu\n", sizeof s, sizeof(s + s), sizeof(n + 1));
    printf("%zu %zu %zu\n", sizeof 1.0f, sizeof(d * 2), sizeof "abc");
    printf("%zu %zu %zu\n", sizeof a, sizeof a[0], sizeof 0x80000000);
    return 0;
}
```

> [!SOLUTION] Show solution
> 1. `sizeof c` is 1. The character constant `'x'` has type `int`, so `sizeof 'x'` is 4, and `c + 1` is computed in `int` after promotion, so it is also 4. The first line is `1 4 4`.
> 2. `sizeof s` is 2. Both operands of `s + s` are promoted to `int`, so the sum is an `int` of 4 bytes. `n + 1` adds an `int` to a `long`, and the result is a `long` of 8 bytes. The second line is `2 4 8`.
> 3. `1.0f` is a `float`, 4 bytes; `d * 2` is a `double`, 8 bytes; `"abc"` is an array of four `char` including the null character, 4 bytes. The third line is `4 8 4`.
> 4. The array has ten 4-byte elements:
>
>    $$
>    10 \times 4 = 40
>    $$
>
>    `a[0]` is an `int` of 4 bytes, and `0x80000000` is an `unsigned int`, as the [literal rules](#integer-literals) showed, also 4 bytes. The last line is `40 4 4`.
> 5. None of the operands is evaluated, so the uninitialised array `a` is never read.

Every program in this chapter matched a `printf` specifier to a type. [The next chapter](/basic-inputoutput-channels) turns to `printf` and `scanf` themselves: all the conversion specifiers, field widths and precision, and what happens when a specifier and its argument disagree.
