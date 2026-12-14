---
title: "C Practice Workbook: Output Puzzles, Viva Questions, and Graded Problems"
slug: "c-practice-workbook"
date: "2026-12-13"
updated: "2026-12-13"
description: "A mixed practice set for the whole C series: output puzzles that test types, operators and memory layout, a drill in spotting undefined behaviour, corrected viva answers, and graded problems ending in a small library system."
tags: [c-programming, practice, interview-questions, output-prediction, undefined-behaviour, viva, problem-solving]
series: "c-programming"
series_order: 38
teaches: [output-prediction, undefined-behaviour-spotting, cumulative-review, viva-preparation, problem-decomposition]
mentions: [integer-promotion, usual-arithmetic-conversions, sizeof-operator, comma-operator, short-circuit-evaluation, struct-padding-alignment, unions, bit-fields, function-like-macros, unsequenced-modification-ub, signed-overflow-ub, shift-ub-rules, volatile-semantics, sanitizers, snprintf, fast-exponentiation]
prerequisites: [type-promotion-in-c, who-wins, you-need-structures, the-c-preprocessor, secure-coding-in-c]
merged_from: [viva-voce-questions-for-c-programming, c-programming-graded-examples, c-rapidfire-1, c-rapidfire-2, c-rapidfire-3]
---

Interviewers and examiners test C in three ways. They show a short program and ask what it prints, they ask quick spoken questions that check whether you know the precise rule, and they hand you a small problem to solve at the keyboard. This chapter gives you practice in all three, drawing on the whole series, and it closes with a problem that combines structures, arrays, pointers and strings.

Each puzzle program prints labelled lines. Write your prediction for every line before reading the answers, which link back to the chapter that teaches each rule.

**Prerequisites:** the whole series, in particular [Conversions](/type-promotion-in-c), [Who Wins?](/who-wins), [Structures, typedef, and Unions](/you-need-structures) and [Defensive C](/secure-coding-in-c).

## How to read an output puzzle {#method}

Most output puzzles hide one trap. Four questions, asked in order, find it.

1. **What are the types?** Promotion, conversions and literal types decide what is computed: `'A'` is an `int`, `0.7` is a `double`.
2. **How does it parse?** Precedence, associativity and macro expansion decide which operator gets which operand.
3. **What is evaluated, and in what order?** `sizeof` does not evaluate its operand, `&&` and `||` stop early, and the arguments of one function call are not evaluated in any fixed order.
4. **Is the behaviour defined at all?** If it is not, there is no "correct output" to predict, and the right answer is to say so.

> [!DEFINITION] Four kinds of behaviour
> - **Defined:** the C standard fixes the result. `-7 / 2` is -3 on every implementation.
> - **Implementation-defined:** each implementation picks one result and documents it. Converting 32768 to a 16-bit `short` gives -32768 with gcc and clang.
> - **Unspecified:** the standard allows several results and the implementation need not say which one it picks, or pick the same one every time. In `f() + g()`, either call may run first.
> - **Undefined:** the standard places no requirements at all. The program may print anything, crash, or appear to work until the optimiser changes. Signed overflow, such as `INT_MAX + 1`, is the classic example.

![Four stacked boxes labelled defined, implementation-defined, unspecified and undefined, each with a short example](figures/behaviour-classes.svg)

*Figure 1. The four kinds of behaviour, from fully predictable to no requirements at all.*

For implementation-defined output, give the answer and name the platform: "on a typical machine with a 32-bit `int`". For undefined behaviour, name the broken rule. [Compile Time vs Run Time](/compile-time-versus-run-time#undefined-behaviour) introduced undefined behaviour.

## Puzzles on operators and expressions {#operator-puzzles}

These puzzles test the operator chapters: [arithmetic](/what-handles-operations-in-c), [logic and bits](/are-you-logical) and [precedence](/who-wins). Predict all eight lines before reading on.

```c title="ops.c"
#include <stdio.h>

int main(void) {
    int a = 5, b = 3, c = 2;
    int x = 1, y = 2;
    int n = 10;
    size_t s = sizeof(n++);

    printf("A %d\n", a | 2);
    printf("B %d %d\n", a + b * c, a / b * c);
    printf("C %d %d\n", x & y, x && y);
    printf("D %d %d\n", -7 / 2, -7 % 2);
    printf("E %d\n", ~5);
    printf("F %zu %d\n", s, n);
    printf("G %d\n", x > y ? x : y);

    int k = (a++, a * 2);
    printf("H %d %d\n", a, k);
    return 0;
}
```

On a machine with a 4-byte `int` the program prints:

| Line | Output | Rule |
|---|---|---|
| A | `7` | $101_2 \mid 010_2 = 111_2$ |
| B | `11 2` | `*` binds tighter than `+`; `/` and `*` group left to right, and $5/3$ truncates to 1 |
| C | `0 1` | $01_2 \mathbin{\&} 10_2 = 0$, while both 1 and 2 are true |
| D | `-3 -1` | division truncates toward zero; the remainder has the sign of the dividend |
| E | `-6` | in two's complement, $\sim x = -x - 1$ |
| F | `4 10` | `sizeof` does not evaluate `n++` |
| G | `2` | the conditional operator picks the larger value |
| H | `6 12` | the comma operator evaluates `a++` first, then yields `a * 2` |

Line C is the logical-versus-bitwise trap: the bits of 1 and 2 do not overlap, so `x & y` is 0 although both operands are true, and `if (x & y)` written for `if (x && y)` fails silently.

Line D follows from the identity that C guarantees for every nonzero divisor $b$ (with the quotient representable):

$$
a = (a / b) \cdot b + a \,\%\, b
$$

With $a = -7$ and $b = 2$, the quotient truncates to -3, so the remainder must be $-7 - 2 \cdot (-3) = -1$. The same rule gives `7 % -3` equal to 1 and `-7 % 3` equal to -1.

In line H the comma is an operator: its left operand, side effects included, is evaluated before its right operand, so `a * 2` sees the incremented `a`. The commas between function arguments are separators and give no such ordering, which matters in the [undefined behaviour section](#spot-ub).

**Question.** In line F, `sizeof(n++)` leaves `n` at 10. Why, and is there any case where the operand of `sizeof` is evaluated?

> [!SOLUTION] Show solution
> 1. `sizeof` needs only the type of its operand. The type of `n++` is `int`, so the compiler replaces the whole expression with the constant 4 and generates no code for `n++`.
> 2. The one exception is a variable length array. For `int vla[m];`, the size depends on `m` at run time, so `sizeof vla` is computed when the program runs:
>
>    $$
>    \texttt{sizeof vla} = m \times 4
>    $$
>
> 3. For any other operand the side effects do not happen, and clang warns that the expression "has no effect".

> [!DEEPER] Going deeper: why ~5 is -6
> For any $n$-bit two's complement value, flipping every bit gives the value $-x - 1$, because $x + {\sim}x$ has all bits set, and the all-ones pattern means -1. So ${\sim}5 = -6$ and ${\sim}0 = -1$. Since C23 the standard requires two's complement; earlier standards also allowed ones' complement, where `~5` is -5. Bitwise operators apply after integer promotion, so `~` on an `unsigned char` produces an `int`, as the next section shows.

<Quiz id="q1" />

## Puzzles on types and conversions {#type-puzzles}

These puzzles test [data types](/types-in-c), [conversions](/type-promotion-in-c) and [floating point](/know-your-floats-better). The trap is invisible in the source text, which makes them interview favourites.

```c title="types.c"
#include <stdio.h>
#include <limits.h>

int main(void) {
    float f = 0.7;
    double d = 0.7;
    printf("A %s\n", f < 0.7 ? "less" : "not less");
    printf("B %s\n", d < 0.7 ? "less" : "not less");
    printf("C %zu %zu\n", sizeof('A'), sizeof(char));

    unsigned int u = UINT_MAX;
    u += 1;
    printf("D %u\n", u);

    short sh = SHRT_MAX;
    sh += 1;
    printf("E %d\n", sh);

    printf("F %d %d\n", -1 < 1u, -1L < 1u);

    unsigned char uc = 255;
    printf("G %d %d\n", uc + 1, ~uc);
    return 0;
}
```

On a typical 64-bit Linux machine (32-bit `int`, 64-bit `long`) the output is:

| Line | Output | Rule |
|---|---|---|
| A | `less` | `f` holds the float nearest 0.7, which is below the double 0.7 |
| B | `not less` | `d` and the literal are the same double |
| C | `4 1` | a character constant has type `int`; `sizeof(char)` is 1 by definition |
| D | `0` | unsigned arithmetic wraps modulo $2^{32}$ |
| E | `-32768` | 32768 does not fit in `short`; the conversion is implementation-defined |
| F | `0 1` | `-1` becomes `UINT_MAX` in the first comparison, and stays -1 in the second |
| G | `256 -256` | `uc` is promoted to `int` before `+` and before `~` |

![A number line near 0.7 with float 0.7 at 0.699999988 and double 0.7 almost exactly at 0.7](figures/float-point-seven.svg)

*Figure 2. The float nearest to 0.7 lies about 1.2 × 10⁻⁸ below it, far further than the double nearest to 0.7.*

In line A the literal `0.7` is a `double`, and storing it in `f` rounds it to the nearest `float`, 0.699999988, because [0.7 has no exact binary form](/know-your-floats-better#decimal-to-binary). In `f < 0.7` that value is converted back to `double` exactly and compared with 0.69999999999999996, so the result is true. Line B compares two identical doubles.

Line E involves no overflow. `sh += 1` computes 32768 in `int`, where it fits, and converts it back to `short`. That conversion is implementation-defined, and gcc and clang document that they wrap modulo $2^{16}$. In `INT_MAX + 1` the arithmetic itself overflows, which is undefined.

In line G, `uc` is promoted to an `int` holding 255, so `~uc` flips 32 bits and gives $-255 - 1 = -256$, where an 8-bit flip would suggest 0.

**Question.** Explain line F. Why is `-1 < 1u` false while `-1L < 1u` is true, and would the second answer change on 64-bit Windows, where `long` has 32 bits?

> [!SOLUTION] Show solution
> 1. In `-1 < 1u` both operands have the same rank (`int` and `unsigned int`). When the unsigned operand's rank is at least the signed operand's rank, the signed operand is converted to the unsigned type, whatever its value, by the [usual arithmetic conversions](/type-promotion-in-c#usual-arithmetic-conversions). So -1 becomes
>
>    $$
>    2^{32} - 1 = 4294967295
>    $$
>
>    and $4294967295 < 1$ is false. gcc's `-Wextra` warns about this comparison.
> 2. In `-1L < 1u` the signed operand is a `long`, which has higher rank. On 64-bit Linux, `long` can represent every `unsigned int` value, so the `unsigned int` is converted to `long`, and $-1 < 1$ is true.
> 3. On 64-bit Windows `long` has 32 bits and cannot represent `UINT_MAX`, so both operands are converted to `unsigned long`, -1 becomes $2^{32} - 1$ again, and the comparison is false. Mixed signed and unsigned comparisons therefore deserve an explicit cast.

<Quiz id="q2" />

<Quiz id="q3" />

## Puzzles on arrays, strings and structures {#memory-puzzles}

These puzzles test the chapters on [arrays](/introduction-to-arrays), [pointer arithmetic](/pointer-arithmetic-and-arrays), [strings](/strings-in-c-are-special), [structures and unions](/you-need-structures) and [static variables](/you-cannot-get-it-everywhere-scopes).

```c title="memory.c"
#include <stdio.h>

struct pair { char a; int b; };
enum color { RED, GREEN, BLUE };

int counter(void) { static int count = 0; return ++count; }

int main(void) {
    int arr[5] = {1, 2, 3};
    int *p = arr;
    char str[] = "Hello";
    struct point { int x, y; } pt = { .y = 20, .x = 10 };
    union { int i; unsigned char c; } u = { .i = 1 };

    printf("A %d %d %d\n", *(p + 2), p[3], arr[4]);
    printf("B %zu %zu %zu\n", sizeof str, sizeof(str + 0),
           sizeof(struct pair));
    printf("C %d %d %d\n", pt.x, pt.y, BLUE);
    printf("D %d\n", u.c);
    int first = counter();
    int second = counter();
    printf("E %d %d\n", first, second);
    printf("F %s %c\n", str + 1, *str + 1);
    return 0;
}
```

<SeeLink src="verify/see/memory.c" label="Step through this in See" />

In See, a 32-bit machine, line B prints `6 4 8`, because a pointer is 4 bytes there. Stepping shows `arr` filled with its initialisers and zeros, and `p` pointing at the first element.

On x86-64 or 64-bit ARM Linux the program prints:

| Line | Output | Rule |
|---|---|---|
| A | `3 0 0` | elements without an initialiser are set to zero |
| B | `6 8 8` | the array holds 5 letters and `'\0'`; `str + 0` is a `char *`; the structure is padded |
| C | `10 20 2` | designators may come in any order; enumerators count from 0 |
| D | `1` | on a little-endian machine the low byte of the `int` comes first |
| E | `1 2` | a `static` local keeps its value between calls |
| F | `ello I` | `str + 1` points at `'e'`; `*str + 1` is `'H' + 1` |

![struct pair at address 1000 with a at 1000, padding at 1001 to 1003 and b at 1004 to 1007, and a union holding bytes 01 00 00 00](figures/struct-union-layout.svg)

*Figure 3. Padding puts b at a multiple of 4, and the union's first byte is the low byte of i on a little-endian machine.*

In line B, `sizeof str` measures the array, 6 bytes, while in `str + 0` the array has decayed to a pointer, so `sizeof` measures a `char *`; clang warns about this mistake. The third number comes from Figure 3 and the [padding rules](/you-need-structures#padding-alignment): an `int` must start at a multiple of 4, so three padding bytes follow `a` and the structure takes 8 bytes for 5 bytes of members.

Line D reads the [union](/you-need-structures#unions) through a member other than the one last written. C allows this, and the bytes are reinterpreted. Byte order is implementation-defined: little-endian machines such as x86-64 store the low byte first, giving 1, and a big-endian machine prints 0.

Line E avoids a trap on purpose. `printf("%d %d", counter(), counter())` calls the function in an unspecified order, so `1 2` and `2 1` would both be correct outputs. Two separate statements fix the order.

In line F, unary `*` binds tighter than `+`, so `*str + 1` is `'H' + 1`, which is `'I'`, while `*(str + 1)` would be `'e'`.

> [!SEE] Practice in See
> - [sizeof on an array parameter](see:example/bugs/sizeof-pointer-param) is the trap of line B inside a function, where `sizeof` reports a pointer.
> - [Five letters in five boxes](see:example/bugs/char-array-no-room) shows what happens to a string that has no room for its `'\0'`.

<Quiz id="q4" />

## Spotting undefined behaviour {#spot-ub}

For `printf("%d %d", i, i++)` the expected answer is the broken rule, since no output is correct. This program has one defined line, one implementation-defined line and three undefined ones. Classify each before reading on.

```c title="ub.c"
#include <stdio.h>
#include <limits.h>

#define SQUARE(x) x * x

int main(void) {
    int y = 5;
    printf("A %d %d\n", SQUARE(y + 1), 6 / SQUARE(2));

    int i = 1;
    printf("B %d %d\n", i, i++);

    int shift = 32;
    printf("C %d\n", 1 << shift);

    int big = INT_MAX;
    printf("D %d\n", big + 1);

    struct { signed int x : 3; } bf;
    bf.x = 7;
    printf("E %d\n", bf.x);
    return 0;
}
```

<SeeLink src="verify/see/ub.c" label="Step through this in See" />

The See version leaves out line B, which is unsequenced, and prints the other four lines. At line D, See prints a run-time warning that the signed overflow is undefined, while the value wraps around.

**Line A is defined.** A [function-like macro](/the-c-preprocessor#function-like-macros) substitutes text, so `SQUARE(y + 1)` becomes `y + 1 * y + 1`, which is $5 + 5 + 1 = 11$, and `6 / SQUARE(2)` becomes `6 / 2 * 2`, which groups left to right as $(6 / 2) \cdot 2 = 6$. Wrapping the expression in parentheses, `(x * x)`, fixes the second case only, since `6 / (2 * 2)` gives 1, while `SQUARE(y + 1)` still expands to `(y + 1 * y + 1)`, which is 11. Parenthesising every parameter as well, `((x) * (x))`, gives 36 and 1.

**Line B is undefined.** The read of `i` for the second argument and the increment in the third are [unsequenced](/who-wins#unsequenced-ub): neither is required to happen first. The C standard says that when a side effect on an object is unsequenced relative to another access to the same object, the behaviour is undefined.

**Line C is undefined.** A [shift count](/are-you-logical#shift-ub) must be smaller than the width of the promoted left operand. For a 32-bit `int`, shifting by 32 or more, or by a negative count, is undefined. Left-shifting a negative value, or shifting a 1 into or past the sign bit of a signed type, is also undefined.

**Line D is undefined.** `big + 1` overflows `int`. Unsigned arithmetic wraps by definition (line D of `types.c`), but signed arithmetic does not, and optimising compilers rely on that: they may simplify `x + 1 > x` to true.

**Line E is implementation-defined.** A 3-bit signed bit-field holds -4 to 3. Storing 7 converts an out-of-range value to a signed type, the same rule as `short` in `types.c`, and gcc and clang keep the low 3 bits, $111_2$, which in two's complement is -1.

> [!REALRUN] On a real machine
> `ub.c` built with gcc and with clang on x86-64 Linux, with `-Wall -Wextra`, and once more with gcc's undefined-behaviour sanitizer (`-fsanitize=undefined`). For the sanitizer build only its two messages are shown; the five output lines that follow them match the gcc run.
>
> ```text
> $ ./ub
> A 11 6
> B 2 1
> C 1
> D -2147483648
> E -1
> $ ./ub_clang
> A 11 6
> B 1 1
> C 1
> D -2147483648
> E -1
> $ ./ub_ubsan
> ub.c:14:24: runtime error: shift exponent 32 is too large for 32-bit type 'int'
> ub.c:17:5: runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'
> ```
>
> The two compilers print different results for line B, and they warn about it in different words. Only clang warned about the bit-field:
>
> ```text
> gcc:   ub.c:11:29: warning: operation on ‘i’ may be undefined [-Wsequence-point]
> clang: ub.c:11:29: warning: unsequenced modification and access to 'i' [-Wunsequenced]
> clang: ub.c:20:10: warning: implicit truncation from 'int' to bit-field changes value from 7 to -1 [-Wbitfield-constant-conversion]
> ```
>
> Line C printed 1 because the x86 shift instruction uses only the low 5 bits of the count, so a shift by 32 acts as a shift by 0. Neither compiler warned about lines C and D, because the values are known only after the variables are read; the sanitizer caught both at run time. [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) introduced the sanitizers.

Some expressions only look undefined. In `i = i + 1` the read is sequenced before the store. `i++ && i++` is defined, because `&&` has a sequence point after its left operand. A `volatile` puzzle stores 10, 20 and 30 in turn into a `volatile int` named `x` and then prints `x`:

<details><summary>Full program</summary>

```c title="volatile.c"
#include <stdio.h>

int main(void) {
    volatile int x = 10;
    x = 20;
    x = 30;
    printf("%d\n", x);
    return 0;
}
```

</details>

It prints 30 with or without `volatile`. What `volatile` changes is that the compiler must perform all three stores and the final load, because each access to a volatile object counts as an observable side effect, as [Measuring and Tuning Performance](/profiling-for-performance-tuning-in-c#volatile) explains.

> [!DEEPER] Going deeper: modifying a string literal
> `char *s = "Hello"; s[0] = 'J';` compiles without a warning, because in C a string literal has type `char[6]`, without `const`. Modifying it is undefined; on Linux literals sit in read-only memory and the program gets a segmentation fault. `char s[] = "Hello";` instead creates a modifiable array holding a copy, so `s[0] = 'J'` is fine. Declaring the pointer `const char *` turns the mistake into a compile-time error, as [Strings](/strings-in-c-are-special#modifying-literals) explains.

> [!SEE] Practice in See
> - [Signed integer overflow](see:lesson/signed-overflow) shows the largest `int` and the step that goes past it, next to unsigned wrap-around.
> - [A square macro without parentheses](see:example/bugs/macro-precedence) is the expansion of line A, with the missing brackets for you to find.
> - [Reading a variable before setting it](see:lesson/uninitialised) shows a local starting with whatever was in its memory.
> - [Capitalising a string literal](see:example/bugs/string-literal-write) writes to the literal that the box above warns about.

<Quiz id="q5" />

## Viva questions {#viva}

A viva tests whether you can state a rule precisely and quickly. Each answer below is short enough to say aloud.

### Types and sizes {#viva-types}

**Question.** What sizes does the C standard guarantee for `char`, `short`, `int`, `long` and `long long`, and what are they on a typical 64-bit Linux machine?

> [!SOLUTION] Show solution
> 1. `sizeof(char)` is 1 by definition, and a `char` has `CHAR_BIT` bits, at least 8.
> 2. The standard gives minimum widths in bits: `short` and `int` at least 16, `long` at least 32, `long long` at least 64. The ranges are also nested, so each type can hold every value of the types before it.
> 3. On 64-bit Linux the sizes are 2, 4, 8 and 8 bytes. On 64-bit Windows `long` is 4 bytes. A 64-bit `int` is rare; almost every current system uses 32 bits.
> 4. With `CHAR_BIT` equal to 8, a `signed char` holds -128 to 127. Since C23, two's complement is required, so this range is exact; earlier standards guaranteed only -127 to 127.

**Question.** How many decimal digits of precision do `float`, `double` and `long double` give?

> [!SOLUTION] Show solution
> 1. Precision counts significant digits, wherever the decimal point is. An IEEE 754 `float` has a 24-bit significand. `FLT_DIG`, the number of decimal digits that always survive a trip into `float` and back, is
>
>    $$
>    \lfloor 23 \log_{10} 2 \rfloor = \lfloor 6.92 \rfloor = 6
>    $$
>
> 2. A `double` has a 53-bit significand, so `DBL_DIG` is $\lfloor 52 \log_{10} 2 \rfloor = 15$, and 17 significant digits are needed to print any `double` so that it reads back exactly.
> 3. `long double` is only guaranteed to be at least as precise as `double`. It is 80-bit extended precision on x86-64 Linux, the same as `double` with Microsoft's compiler, and 128-bit quadruple precision on 64-bit ARM Linux.

**Question.** Is `bool` a keyword in C?

> [!SOLUTION] Show solution
> 1. Since C23, `bool`, `true` and `false` are keywords, and no header is needed.
> 2. From C99 to C17 the built-in type was spelled `_Bool`, and `<stdbool.h>` defined the macros `bool`, `true` (1) and `false` (0).
> 3. In every version, a condition treats 0 as false and any nonzero value as true, and the relational and logical operators produce an `int` 0 or 1.

### Conversions, operators and loops {#viva-operators}

**Question.** How does C pass a `float` argument to `printf`, and to a function declared `void g(float);`?

> [!SOLUTION] Show solution
> 1. When a prototype is visible, each argument is converted, as if by assignment, to the declared parameter type. `g(1)` passes the `float` 1.0f.
> 2. Arguments matching the `...` of a variadic function such as `printf` receive the default argument promotions instead: `float` becomes `double`, and `char` and `short` become `int`.
> 3. That is why `%f` prints both `float` and `double`. `scanf` receives pointers, which are not promoted, so it needs `%f` for a `float *` and `%lf` for a `double *`.

**Question.** How do you get the remainder of $-7.5$ divided by 2?

> [!SOLUTION] Show solution
> 1. `%` accepts only integer operands, so `7.5 % 2` does not compile.
> 2. The `<math.h>` function `fmod` computes the floating-point remainder, which has the sign of the dividend, as `%` does: `fmod(-7.5, 2)` is -1.5. On Linux, link with `-lm`, as [Arithmetic and Assignment](/what-handles-operations-in-c) explains.

**Question.** Which loop statements may leave out their condition, and what happens then?

> [!SOLUTION] Show solution
> 1. Only `for` may. In `for (;;)` a missing condition is treated as a nonzero constant, so the loop runs until a `break`, `return` or `goto` leaves it.
> 2. `while ()` and `do { } while ();` are syntax errors, because both require an expression. The usual infinite `while` loop is `while (1)`.
> 3. A `do`-`while` loop tests its condition after the body, so its body runs at least once.

### Functions, arrays and strings {#viva-memory}

**Question.** When you pass an array to a function, what does the function receive, can it find the length, and can an array ever change size?

> [!SOLUTION] Show solution
> 1. The array argument decays to a pointer to its first element, and that pointer is passed by value. A parameter written `int a[]` or `int a[10]` is adjusted to `int *a`.
> 2. The pointer carries no length, so `sizeof a` inside the function gives the size of a pointer, 8 bytes on a 64-bit machine. Pass the length as a separate parameter.
> 3. Writing through the pointer changes the caller's elements.
> 4. An array's size is fixed for its lifetime. A [variable length array](/introduction-to-arrays#vla) such as `int a[n];` gets its size at run time but keeps it. C has no growable array type; a growable sequence is [heap memory](/dynamic-memory-in-c) enlarged with `realloc`.

**Question.** `char s[10] = "abc";` What are `sizeof s` and `strlen(s)`? Is `char t[5] = "hello";` legal? And can two structures be compared with `==`?

> [!SOLUTION] Show solution
> 1. `sizeof s` is 10, the size of the array, fixed at compile time. `strlen(s)` is 3, the number of characters before the first `'\0'`, counted at run time.
> 2. `char t[5] = "hello";` is legal C: when the array has room for the characters but not the terminator, the terminator is dropped. `t` is then a character array that is not a string, and passing it to `printf("%s")` or `strlen` reads past its end. gcc and clang warn about it with `-Wextra`. `char t[6]` or `char t[]` keeps the terminator.
> 3. `==` does not compile with structure operands. Compare the members one by one.
> 4. `memcmp` over the whole structure is unreliable, because padding bytes (Figure 3) can hold different values in two structures whose members are equal.

**Question.** `void greet(void);` Are `void (*fp)(void) = greet;` and `= &greet;` different? And `fp()` versus `(*fp)()`?

> [!SOLUTION] Show solution
> 1. A function name used in an expression converts to a pointer to the function, so `greet` and `&greet` give the same pointer.
> 2. A call needs a pointer to a function, so `fp()` calls through the pointer directly, and in `(*fp)()` the expression `*fp` designates the function, which converts straight back to a pointer for the call. Both call `greet`. [Function Pointers and Callbacks](/function-pointers-are-easy#function-addresses) explains why even `(**fp)()` works.

**Question.** Does C share storage between identical string literals?

> [!SOLUTION] Show solution
> 1. The C standard allows identical string literals to share storage and does not require it, so whether `"abc" == "abc"` is true is unspecified.
> 2. gcc and clang normally store identical literals once, a simple form of string interning. Compare contents with `strcmp`.

<Quiz id="q6" />

## Graded problems: decompose before you code {#graded}

Most marks lost on exam problems come from cases the solution did not consider. Before writing code, answer four questions:

1. What are the inputs, including their full range? An `int` can be negative, zero or `INT_MIN`.
2. What is the output, and how does the function report that no output exists?
3. Which inputs break the obvious formula: zero, negative values, overflow, empty strings?
4. What stays true on every pass of the loop? This loop invariant is what you check when the loop misbehaves.

Both [functions](/how-do-functions-work-in-c) below follow the `divmod` pattern from the [pointers chapter](/an-introduction-to-pointers#out-parameters): the result goes through an out-parameter, and the return value reports success or failure.

### Power with an integer exponent {#power}

Write `power(base, exp, &result)` for a `double` base and an `int` exponent. It must handle negative exponents, report the case that has no value, and must not change `base` as seen by the caller.

> [!SOLUTION] Show solution
> 1. Edge cases first. For a negative exponent, $b^{-e} = 1 / b^{e}$, which needs $b \neq 0$, so 0 raised to a negative power has no value and the function returns -1. $0^0$ is conventionally 1.
> 2. Negating `exp` fails for `INT_MIN`, whose negation does not fit in `int`. Computing the magnitude in `unsigned int`, as `0u - (unsigned int)exp`, is always defined.
> 3. Instead of multiplying $e$ times, use [fast exponentiation](/recursion-in-c#fast-power): square the base and use the binary digits of $e$. For $e = 10 = 1010_2$:
>
>    $$
>    2^{10} = 2^{8} \cdot 2^{2} = 1024
>    $$
>
>    With $b$ the base and $E$ the original magnitude, every pass keeps the invariant
>
>    $$
>    \text{result} \cdot \text{sq}^{\,e} = b^{E}
>    $$
>
>    and halves $e$, so the loop runs about $\log_2 E$ times and ends with $e = 0$ and the answer in `result`.
> 4. The function receives copies of its arguments, so changing `sq` inside it cannot affect the caller's variables. Printing the caller's `bases[i]` therefore shows the original base.
>
> ```c title="power.c"
> #include <stdio.h>
>
> int power(double base, int exp, double *out) {
>     if (base == 0.0 && exp < 0) return -1;
>     unsigned int e = exp < 0 ? 0u - (unsigned int)exp : (unsigned int)exp;
>     double result = 1.0, sq = base;
>     while (e > 0) {
>         if (e & 1u) result *= sq;
>         sq *= sq;
>         e >>= 1;
>     }
>     *out = exp < 0 ? 1.0 / result : result;
>     return 0;
> }
>
> int main(void) {
>     double bases[] = {2, 2, -3, 0, 0};
>     int exps[] = {10, -3, 3, 0, -1};
>     for (int i = 0; i < 5; i++) {
>         double r;
>         if (power(bases[i], exps[i], &r) == 0)
>             printf("%g ^ %d = %g\n", bases[i], exps[i], r);
>         else
>             printf("%g ^ %d is undefined\n", bases[i], exps[i]);
>     }
>     return 0;
> }
> ```
>
> The program prints `2 ^ 10 = 1024`, `2 ^ -3 = 0.125`, `-3 ^ 3 = -27`, `0 ^ 0 = 1` and `0 ^ -1 is undefined`.

### Reversing digits without overflow {#reverse-digits}

Write `reverse_digits(n, &r)` that reverses the decimal digits of any `int`, so 1234 gives 4321 and -560 gives -65, and reports failure when the reversed number does not fit in an `int`.

> [!SOLUTION] Show solution
> 1. The loop takes the last digit with `n % 10` and appends it with `r = r * 10 + d`. In C the remainder has the sign of `n`, so negative inputs work without special handling: the digits of -560 are 0, -6, -5.
> 2. The reversal of 1000000003 is 3000000001, which exceeds `INT_MAX`, 2147483647. Computing it would be signed overflow, which is undefined, so the check must come before the multiplication.
> 3. `r * 10 + d` fits exactly when
>
>    $$
>    r < \tfrac{\texttt{INT\_MAX}}{10}
>    $$
>
>    or when $r$ equals `INT_MAX / 10` (214748364) and $d \le 7$, the last digit of `INT_MAX`. The negative side uses `INT_MIN / 10` and `INT_MIN % 10`, which is -8.
>
> ```c title="reverse.c"
> #include <stdio.h>
> #include <limits.h>
>
> int reverse_digits(int n, int *out) {
>     int r = 0;
>     while (n != 0) {
>         int d = n % 10;               /* has the sign of n */
>         if (r > INT_MAX / 10 || (r == INT_MAX / 10 && d > INT_MAX % 10) ||
>             r < INT_MIN / 10 || (r == INT_MIN / 10 && d < INT_MIN % 10))
>             return -1;
>         r = r * 10 + d;
>         n /= 10;
>     }
>     *out = r;
>     return 0;
> }
>
> int main(void) {
>     int tests[] = {1234, -560, 1463847412, 1000000003, INT_MIN};
>     for (int i = 0, r; i < 5; i++) {
>         if (reverse_digits(tests[i], &r) == 0)
>             printf("%d -> %d\n", tests[i], r);
>         else
>             printf("%d -> does not fit\n", tests[i]);
>     }
>     return 0;
> }
> ```
>
> <SeeLink src="verify/see/reverse.c" label="Step through this in See" />
>
> The program prints `1234 -> 4321`, `-560 -> -65` and `1463847412 -> 2147483641`, which only just fits, and reports `does not fit` for 1000000003 and for `INT_MIN`.

The same questions expose other classic exercises. An Armstrong number with $k$ digits equals the sum of the $k$-th powers of its digits, so a program that always cubes accepts 153 but rejects 1634. A factorial in `unsigned long long` is exact up to $20!$ and wraps silently from $21!$ on. The Euclidean GCD returns -2 for -4 and -6 unless it uses absolute values. And storing binary digits in an `int` (1023 becomes 1111111111) is the subject of the next quiz question.

> [!SEE] Practice in See
> - [Factorials that wrap around](see:example/bugs/factorial-overflow) computes the factorials in an `int`, which overflows at $13!$. That is signed overflow, undefined behaviour, not the defined wrap-around of `unsigned long long`; find where it happens.
> - [Average of no numbers](see:example/bugs/divide-by-zero) is the empty-input case, where the divisor is zero.
> - [Stepping back from a crash](see:lesson/step-back-after-crash) shows how to walk from the failing line back to the line that made the bad value.

<Quiz id="q7" />

## Capstone: a small library system {#capstone}

The last problem combines structures, arrays, pointers, strings and enums. A library stores books, each with a title, an author, an ISBN and an availability flag. The program must add books, check a book out, return it, update its details and list the inventory.

Decompose before coding. The array of `struct book` and the count of used slots belong together in one `struct library`, so every function takes one pointer. Every operation can fail (library full, unknown ISBN, wrong state), so each returns an `enum status` and only `main` prints. Strings go into fixed-size fields through `snprintf`, which truncates instead of overflowing, as [Defensive C](/secure-coding-in-c#safe-strings) recommends. The availability flag makes each book a small [state machine](/function-pointers-are-easy#state-machine), shown in Figure 4.

![Two states, available and checked out, with check_out and give_back moving between them and BAD_STATE loops on each state](figures/book-states.svg)

*Figure 4. Each book is either available or checked out; an operation in the wrong state returns BAD_STATE and changes nothing.*

The key part of the program is the lookup and one state transition:

```c title="library.c (key part)"
struct book *find_book(struct library *lib, const char *isbn) {
    for (int i = 0; i < lib->count; i++)
        if (strcmp(lib->books[i].isbn, isbn) == 0)
            return &lib->books[i];
    return NULL;
}

enum status check_out(struct library *lib, const char *isbn) {
    struct book *b = find_book(lib, isbn);
    if (b == NULL) return NOT_FOUND;
    if (!b->available) return BAD_STATE;
    b->available = 0;
    return OK;
}
```

`find_book` returns a pointer into the array, so `check_out` changes the stored book itself, and a failed lookup returns `NULL`. The loop stops at `lib->count`, so it reads only slots that hold a book.

<details><summary>Full program</summary>

```c title="library.c"
#include <stdio.h>
#include <string.h>

#define MAX_BOOKS 2
#define FIELD_LEN 32

enum status { OK, FULL, NOT_FOUND, BAD_STATE };

struct book {
    char title[FIELD_LEN];
    char author[FIELD_LEN];
    char isbn[16];
    int available;
};

struct library {
    struct book books[MAX_BOOKS];
    int count;
};

static const char *message(enum status s) {
    static const char *const text[] = {
        "ok", "library full", "no such ISBN", "wrong state"
    };
    return text[s];
}

enum status add_book(struct library *lib, const char *title,
                     const char *author, const char *isbn) {
    if (lib->count == MAX_BOOKS) return FULL;
    struct book *b = &lib->books[lib->count];
    snprintf(b->title, sizeof b->title, "%s", title);
    snprintf(b->author, sizeof b->author, "%s", author);
    snprintf(b->isbn, sizeof b->isbn, "%s", isbn);
    b->available = 1;
    lib->count++;
    return OK;
}

struct book *find_book(struct library *lib, const char *isbn) {
    for (int i = 0; i < lib->count; i++)
        if (strcmp(lib->books[i].isbn, isbn) == 0)
            return &lib->books[i];
    return NULL;
}

enum status check_out(struct library *lib, const char *isbn) {
    struct book *b = find_book(lib, isbn);
    if (b == NULL) return NOT_FOUND;
    if (!b->available) return BAD_STATE;
    b->available = 0;
    return OK;
}

enum status give_back(struct library *lib, const char *isbn) {
    struct book *b = find_book(lib, isbn);
    if (b == NULL) return NOT_FOUND;
    if (b->available) return BAD_STATE;
    b->available = 1;
    return OK;
}

enum status update_book(struct library *lib, const char *isbn,
                        const char *title, const char *author) {
    struct book *b = find_book(lib, isbn);
    if (b == NULL) return NOT_FOUND;
    snprintf(b->title, sizeof b->title, "%s", title);
    snprintf(b->author, sizeof b->author, "%s", author);
    return OK;
}

void show(const struct library *lib) {
    for (int i = 0; i < lib->count; i++) {
        const struct book *b = &lib->books[i];
        printf("  %-10s %-24s %-12s %s\n", b->isbn, b->title, b->author,
               b->available ? "available" : "checked out");
    }
}

int main(void) {
    struct library lib = {0};
    printf("add K&R:       %s\n", message(add_book(&lib,
           "The C Programming Language", "Kernighan", "0131103628")));
    printf("add Expert C:  %s\n", message(add_book(&lib,
           "Expert C Programming", "van der Linden", "0131774298")));
    printf("add third:     %s\n", message(add_book(&lib,
           "C Traps and Pitfalls", "Koenig", "0201179288")));
    printf("check out K&R: %s\n", message(check_out(&lib, "0131103628")));
    printf("again:         %s\n", message(check_out(&lib, "0131103628")));
    printf("return 999:    %s\n", message(give_back(&lib, "999")));
    printf("update:        %s\n", message(update_book(&lib, "0131774298",
           "Expert C Programming: Deep C Secrets and More", "van der Linden")));
    show(&lib);
    return 0;
}
```

</details>

`MAX_BOOKS` is 2 so that the test reaches the "full" case with three books. The program prints:

```text output-of="library.c"
add K&R:       ok
add Expert C:  ok
add third:     library full
check out K&R: ok
again:         wrong state
return 999:    no such ISBN
update:        ok
  0131103628 The C Programming Language Kernighan    checked out
  0131774298 Expert C Programming: Deep C Se van der Linden available
```

Every error path runs once, and the 45-character new title is cut to the 31 characters that fit in `title[32]` with its terminator. Copying it with `strcpy` would write 14 bytes past the field, into `author`. That is undefined behaviour the compiler is not required to diagnose. With gcc at `-O0` nothing reports it, and the end of the title turns up as the author, `rets and More`. An optimised gcc build with `_FORTIFY_SOURCE` warns when compiling and stops the program at run time with `buffer overflow detected`. AddressSanitizer does not catch it: the 14 bytes stay inside the same `struct book`, and it only watches the edges of whole objects. Initialising `lib` with `{0}` sets `count` to 0 and every string to empty.

<Quiz id="q8" />

## A last exercise {#last-exercise}

Add a function `remove_book` to the capstone. It takes the same two parameters as `check_out` and returns an `enum status`. It must refuse to remove a book that is checked out, and it must keep the used slots contiguous so that every loop over `0` to `count - 1` still sees only real books. Test it on the first book, the last book and an unknown ISBN.

> [!SOLUTION] Show solution
> 1. Find the book with `find_book`. Return `NOT_FOUND` for `NULL` and `BAD_STATE` if `b->available` is 0.
> 2. Compute its index by pointer subtraction, `i = b - lib->books`, which is valid because both pointers point into the same array.
> 3. Keep the slots contiguous by moving the last book into the hole and shrinking the count:
>
>    $$
>    \begin{aligned}
>    b_i &\leftarrow b_{n-1}\\
>    n &\leftarrow n - 1
>    \end{aligned}
>    $$
>
>    where $b$ is `lib->books` and $n$ is `lib->count`. Structure assignment copies all members, including the arrays inside. When the removed book is the last one, $i = n - 1$ and the book is copied onto itself, which is harmless.
> 4. This changes the order of the books. If the inventory must stay in insertion order, shift every later book down by one with a loop or `memmove` instead, which costs time proportional to the number of books after $i$.

To keep the inventory between runs, write the used part of `books` to a file of fixed-size records and read it back at start-up, as [Binary records with fread and fwrite](/files-as-databases-writing-and-reading-files#fread-fwrite) shows; removing a book from that file then needs the [temporary file and rename](/files-as-databases-writing-and-reading-files#temp-and-rename) pattern.
