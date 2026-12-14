---
title: "Arithmetic and Assignment: Division, Remainder, Increment, and math.h"
slug: "what-handles-operations-in-c"
date: "2023-12-24T21:52:37.734Z"
updated: "2026-12-13"
description: "How C's arithmetic operators decide the type of a result, why integer division truncates toward zero and what that means for the sign of %, how compound assignment and ++ produce their values, and how to use and link the math library."
tags: [c-programming, arithmetic-operators, integer-division, remainder, compound-assignment, increment, math-h, libm]
series: "c-programming"
series_order: 10
teaches: [arithmetic-operators, integer-division-truncation, remainder-sign-rule, division-identity, int-min-overflow, fmod, compound-assignment, pre-post-increment, math-h-functions, linking-libm, m-pi-portability]
mentions: [usual-arithmetic-conversions, integer-promotion, signed-overflow-ub, unsigned-wraparound, nan-infinity, negative-zero, shift-operators, bitwise-and-or-xor-not, relational-operators, logical-and-or-not, conditional-operator, comma-operator, sizeof-operator, unsequenced-modification-ub, sanitizers, library-link-flags, sigfpe]
prerequisites: [types-in-c, basic-inputoutput-channels, type-promotion-in-c, know-your-floats-better]
merged_from: [what-handles-operations-in-c, know-your-operator-more, know-your-from-close-quarters, advanced-maths-functions]
---

Most of C's arithmetic behaves the way you learned it at school. The places where it does not are where programs go wrong: an integer quotient that quietly drops its fraction, a remainder that comes out negative, an increment whose value is one less than you expected, and a call to `sqrt` that compiles but refuses to link. This chapter covers the arithmetic operators, assignment, increment and decrement, and the functions of `<math.h>`.

**Prerequisites:** [Data Types](/types-in-c) for `int`, `double` and the limits in `<limits.h>`; [Talking to the Terminal](/basic-inputoutput-channels) for `printf` and `scanf`; [Conversions](/type-promotion-in-c) for the usual arithmetic conversions and signed overflow; [Floating-Point Numbers](/know-your-floats-better) for infinity and NaN.

## The arithmetic operators and their operand types {#arithmetic-operators}

The type of an arithmetic result is decided by its operands alone, and misjudging it turns an average of 3.5 into 3.

C has five binary arithmetic operators: `+`, `-`, `*`, `/` and `%`. It also has unary `-`, which negates its operand, and unary `+`, which only applies the integer promotions. Before a binary operator computes anything, its two operands are brought to a common type by the usual arithmetic conversions from [the conversions chapter](/type-promotion-in-c#usual-arithmetic-conversions), and the result has that common type:

- Two `int` operands give an `int` result.
- An `int` and a `double` give a `double`: the `int` is always converted to `double` first.
- A `char` or a `short` is promoted to `int` before any arithmetic. A character constant such as `'a'` already has type `int` in C, so `'a' + 1` is the `int` 98 on an ASCII machine.

In `double avg = sum / n;` with two `int` operands, the division is an integer division, and only its result is converted to `double` for the assignment.

```c title="ops.c"
#include <stdio.h>

int main(void) {
    int sum = 7, n = 2;
    double avg1 = sum / n;
    double avg2 = (double)sum / n;
    double avg3 = (double)(sum / n);

    printf("sum / n         = %d\n", sum / n);
    printf("sum / 2.0       = %g\n", sum / 2.0);
    printf("avg1            = %g\n", avg1);
    printf("avg2            = %g\n", avg2);
    printf("avg3            = %g\n", avg3);
    printf("-sum / n        = %d\n", -sum / n);
    printf("'a' + 1         = %d\n", 'a' + 1);
    return 0;
}
```

```text output-of="ops.c"
sum / n         = 3
sum / 2.0       = 3.5
avg1            = 3
avg2            = 3.5
avg3            = 3
-sum / n        = -3
'a' + 1         = 98
```

As with `(double)a / b` in [Floating and integer conversions](/type-promotion-in-c#float-int-conversions), the cast in `avg2` converts `sum` alone and the division keeps the fraction, while `avg3` casts the quotient, already the integer 3, so the cast can only turn 3 into 3.0.

The operators `+`, `-` and `*` on `int` values can produce a result that does not fit. For signed types this is undefined behaviour, and for unsigned types the result wraps around modulo $2^N$, where $N$ is the width of the type; [the conversions chapter](/type-promotion-in-c#overflow) shows both.

> [!DEEPER] Going deeper: an unsigned operand changes the division
> If one operand is `unsigned int` and the other is `int`, the usual arithmetic conversions turn the `int` into `unsigned int`. With `int a = -7;` and `unsigned int two = 2;`, the expression `a / two` prints 2147483644 with a 32-bit `int`. The value -7 becomes $2^{32} - 7$, and the division is done on that:
>
> $$
> \begin{aligned}
> 2^{32} - 7 &= 4294967289\\
> 4294967289 / 2 &= 2147483644
> \end{aligned}
> $$
>
> The same conversion happens with a literal such as `2u`, or with a `sizeof` result, which is an unsigned `size_t`. An expression like `total / sizeof x` with a negative `total` gives a huge number for the same reason.

<Quiz id="q1" />

## Integer division truncates toward zero {#integer-division}

Splitting items into groups, converting seconds to minutes and finding an average all use integer division. For positive operands the rule is obvious; for negative ones, languages disagree.

When both operands are integers, `/` computes the exact quotient and discards its fractional part. For 7 and 2 the exact quotient is 3.5, and C gives 3. For -7 and 2 the exact quotient is -3.5, and C gives -3: the fraction is cut off, which moves the result toward zero whatever its sign.

![A number line from -4 to 4 with -3.5 and 3.5 marked; C moves both toward zero, floor moves -3.5 down to -4](figures/truncation.svg)

*Figure 1. C truncates the exact quotient toward zero; rounding down (floor) differs only for negative quotients.*

> [!DEFINITION] Integer division
> If `a` and `b` have integer type and `b` is not zero, `a / b` is the algebraic quotient with any fractional part discarded. This is called truncation toward zero. It has been guaranteed since C99; in the older C89 standard the direction for negative operands was left to the implementation.

Other languages differ. In Python, `-7 // 2` is -4, because `//` rounds down (floor); Java and C# truncate as C does. Python code that divides negative numbers changes its results when ported to C.

Shifting right by one bit is often described as dividing by 2. That is true only for non-negative values. With gcc, `-7 / 2` is -3 while `-7 >> 1` is -4. Right-shifting a negative value is implementation-defined; gcc and clang shift in copies of the sign bit, which rounds down. A compiler dividing a signed `int` by 2 therefore adds a correction before shifting. Shifts belong to [the next chapter](/are-you-logical#shift-ub).

Integer division by zero is undefined behaviour. When the divisor is the constant 0, gcc warns with `division by zero [-Wdiv-by-zero]` and still produces a program; on x86-64 that program is killed when it reaches the division. Floating-point division by zero is different: under IEEE 754, which gcc and clang follow on common hardware, `1.0 / 0.0` is positive infinity and `-1.0 / 0.0` is negative infinity (`inf` and `-inf` with `%g`). [The floating-point chapter](/know-your-floats-better#special-values) covers infinity and NaN.

### Rounding up and rounding to the nearest integer {#rounding-division}

Truncation is often not the rounding you need. A program that shows 23 items, 5 per page, needs 5 pages, and $23 / 5$ truncates to 4. For non-negative `a` and positive `b`, two integer-only formulas give the other roundings:

$$
\begin{aligned}
\lceil a / b \rceil &= (a + b - 1) / b\\
\operatorname{nearest}(a / b) &= (a + b / 2) / b
\end{aligned}
$$

**Question.** Use the formulas to compute the number of pages for 23 items at 5 per page, and the nearest whole number of pages. Then check the first formula on 20 items.

> [!SOLUTION] Show solution
> 1. Rounding up adds $b - 1 = 4$ before dividing, which pushes any non-zero remainder over the next multiple of 5:
>
>    $$
>    \begin{aligned}
>    (23 + 5 - 1) / 5 &= 27 / 5\\
>    &= 5
>    \end{aligned}
>    $$
>
> 2. Rounding to the nearest adds half the divisor, $5 / 2 = 2$ in integer division. The exact quotient is 4.6, so the nearest integer is 5:
>
>    $$
>    (23 + 2) / 5 = 25 / 5 = 5
>    $$
>
> 3. For 20 items the exact quotient is 4, and adding 4 must not push it to 5:
>
>    $$
>    (20 + 4) / 5 = 24 / 5 = 4
>    $$
>
> 4. Both formulas assume non-negative operands, and `a + b - 1` can overflow when `a` is close to `INT_MAX`. A safe variant is `a / b + (a % b != 0)`, which uses the remainder operator from the next section.

<Quiz id="q2" />

> [!SEE] Practice in See
> - [Integer division and the remainder](see:example/basics/integer-division) prints the truncated quotients and their remainders side by side.
> - [Fahrenheit to Celsius gives zero](see:example/bugs/integer-division) hides an integer division in `5 / 9`; find which line throws the fraction away.

## The remainder operator and the division identity {#remainder}

Extracting digits, testing for even numbers and wrapping an index around a circular buffer all use `%`. Its result for negative operands follows from one rule, so no table needs memorising.

`a % b` is what is left of `a` after taking away the whole multiples of `b` that the quotient `a / b` counts. The C standard defines it through an identity that ties it to `/`.

> [!THEOREM] The division identity
> If `a` and `b` have integer type and the quotient `a / b` is representable, then
>
> $$
> (a / b) \cdot b + a \,\%\, b = a
> $$

Because `/` truncates toward zero, the identity fixes the remainder completely. Writing $q$ for `a / b`:

$$
\begin{aligned}
q &= \operatorname{trunc}(a / b)\\
r &= a - b \cdot q
\end{aligned}
$$

Two consequences follow. The remainder is either 0 or has the sign of the dividend `a`, and its magnitude is less than that of `b`. The sign of the divisor `b` has no effect on the sign of the remainder. The program below prints both for every combination of signs and checks the identity.

```c title="divmod.c"
#include <stdio.h>

void show(int a, int b) {
    int q = a / b;
    int r = a % b;
    printf("%3d %3d | %3d %3d | %d\n",
           a, b, q, r, q * b + r == a);
}

int main(void) {
    printf("  a   b |   q   r | q*b+r == a\n");
    show(7, 3);
    show(-7, 3);
    show(7, -3);
    show(-7, -3);
    show(-6, 3);
    show(2, 5);
    return 0;
}
```

```text output-of="divmod.c"
  a   b |   q   r | q*b+r == a
  7   3 |   2   1 | 1
 -7   3 |  -2  -1 | 1
  7  -3 |  -2   1 | 1
 -7  -3 |   2  -1 | 1
 -6   3 |  -2   0 | 1
  2   5 |   0   2 | 1
```

<SeeLink src="verify/see/divmod.c" label="Step through this in See" />

The comparison `q * b + r == a` produces 1 when it holds, and the last column shows 1 in every row. For -7 and 3, the quotient -2.33 truncates to -2, and the remainder is whatever completes the identity:

$$
\begin{aligned}
r &= -7 - 3 \cdot (-2)\\
&= -7 + 6 = -1
\end{aligned}
$$

![A number line from -10 to 0 with multiples of 3 marked; C takes -6 and a remainder of -1, floor takes -9 and a remainder of 2](figures/remainder-line.svg)

*Figure 2. C picks the multiple of 3 on the zero side of -7; a floor-based modulo picks the one below it.*

The operator is often called "modulus", but the C standard calls it the remainder operator, and the difference shows here. The mathematical modulus of -7 by 3 is 2, the distance up from the multiple below, and Python's `-7 % 3` gives 2 because Python floors its quotient. C's result agrees with the mathematical modulus only when both operands are non-negative.

Both operands of `%` must have integer type. The compiler must diagnose `10.5 % 3.0`, and gcc rejects it with the error `invalid operands to binary %`. For floating values the library provides [fmod](#fmod). As with `/`, a zero right operand makes `a % 0` undefined behaviour.

<Quiz id="q3" />

### The odd-number bug {#odd-test}

The test `n % 2 == 1` looks like a test for odd numbers, and it works for every non-negative `n`. For `n = -3` the remainder has the sign of the dividend, so `n % 2` is -1, and the test reports that -3 is not odd. Comparing with zero avoids the problem, because a remainder of 0 has no sign:

- `n % 2 == 0` is true exactly for even `n`, negative or not.
- `n % 2 != 0` is true exactly for odd `n`.

The bitwise test `(n & 1) != 0` also detects odd numbers, since every C implementation in use stores negative integers in two's complement (which C23 requires), and its lowest bit is 1 for every odd value. For -3, `n % 2` is -1 while `n & 1` is 1; both are non-zero, so the tests agree. Write the form that states your intent; an optimising compiler can generate the same instructions from either. [The next chapter](/are-you-logical#bitwise-operators) covers `&`.

<Quiz id="q4" />

### A remainder that is never negative {#true-modulo}

A dial with positions 0 to 9 sits at position 2 and is turned back 5 steps. The new position is $2 - 5 = -3$ reduced into the range 0 to 9, which should be 7. In C, `-3 % 10` is -3, so the direct expression gives a position that does not exist.

For a positive `m`, the expression `((n % m) + m) % m` lies between 0 and `m - 1`:

$$
\begin{aligned}
-3 \,\%\, 10 &= -3\\
-3 + 10 &= 7\\
7 \,\%\, 10 &= 7
\end{aligned}
$$

The first `%` brings `n` into the range $-(m-1)$ to $m - 1$, adding `m` moves that into 1 to $2m - 1$, and the second `%` brings it back into 0 to $m - 1$. The outer `%` matters for non-negative `n`: for `n = 4`, the sum is 14, and the result must be 4.

The middle sum, at most $2m - 1$, must fit in an `int`, so this form is safe only while `m <= INT_MAX / 2 + 1`. With `m = INT_MAX` and `n = 1`, the sum is signed overflow. The idiom interviewers usually expect cannot overflow: `int r = n % m; if (r < 0) r += m;`. A negative `r` is at least $-(m-1)$, so `r + m` lies between 1 and $m - 1$.

> [!SEE] Practice in See
> - [Division, remainder and double](see:lesson/division) steps through `/` and `%` and then brings in `double` to keep the fraction.
> - [Quotient and remainder together with div and ldiv](see:example/stdlib/div-and-ldiv) splits seconds into days and minutes and divides negative numbers.
> - [Clock arithmetic with %](see:example/basics/clock-arithmetic) wraps minutes past midnight with the remainder operator.

## INT_MIN / -1 and division by zero {#int-min-overflow}

There are exactly two ways for an integer division in C to fail, and an interviewer who asks "what can go wrong with `a / b`?" expects both: a zero divisor and a quotient that does not fit.

With a 32-bit `int`, the range runs from `INT_MIN`, which is -2147483648, to `INT_MAX`, which is 2147483647. The range is asymmetric, so negating the most negative value has no result:

$$
\begin{aligned}
\text{INT\_MIN} / (-1) &= 2147483648\\
&= \text{INT\_MAX} + 1
\end{aligned}
$$

That quotient is not representable, so `INT_MIN / -1` is signed overflow and its behaviour is undefined. The remainder `INT_MIN % -1` has the mathematical answer 0, yet since C11 the C standard says explicitly that when `a / b` is not representable, the behaviour of both `a / b` and `a % b` is undefined. The reason lies in the hardware: x86-64, for example, computes the quotient and the remainder with one instruction, and that instruction faults when the quotient overflows, even if the program only wanted the remainder.

A division whose operands come from input should therefore check both conditions first. In the function below, `&&` means "and": the test holds only when both comparisons do. [The next chapter](/are-you-logical#logical-operators) covers it fully.

```c title="divide.c"
#include <limits.h>
#include <stdio.h>

int can_divide(int a, int b) {
    if (b == 0)
        return 0;
    if (a == INT_MIN && b == -1)
        return 0;
    return 1;
}

int main(void) {
    int a, b;
    if (scanf("%d %d", &a, &b) != 2)
        return 1;
    if (can_divide(a, b))
        printf("%d / %d = %d, remainder %d\n",
               a, b, a / b, a % b);
    else
        printf("%d / %d cannot be computed\n", a, b);
    return 0;
}
```

Given the inputs `7 2`, `-7 2`, `17 -5`, `1 0` and `-2147483648 -1`, one per run, the program prints:

```text output-of="divide-runs"
7 / 2 = 3, remainder 1
-7 / 2 = -3, remainder -1
17 / -5 = -3, remainder 2
1 / 0 cannot be computed
-2147483648 / -1 cannot be computed
```

For 17 and -5 the quotient is negative and the remainder takes the sign of 17.

> [!REALRUN] On a real machine
> A version of the program without `can_divide`, which reads `a` and `b` and prints `a / b`, was built with gcc on x86-64 Linux. Given `7 2` it printed `3`. Given `1 0`, and again given `-2147483648 -1`, it printed nothing: the shell reported `Floating point exception (core dumped)` and an exit status of 136. The `-2147483648 -1` case failed the same way when built with `-O2`, and with `%` in place of `/`. Rebuilt with `-fsanitize=undefined`, the program names the problem before it stops (each line also starts with the file name, line and column):
>
> ```text
> runtime error: division of -2147483648 by -1 cannot be represented in type 'int'
> runtime error: division by zero
> ```
>
> The exit status 136 is 128 plus 8, the number of the signal `SIGFPE`. Its name says "floating point" for historical reasons; Linux uses it for integer divide faults too.

> [!DEEPER] Going deeper: the other faces of INT_MIN
> The same missing value 2147483648 makes `-INT_MIN`, `INT_MIN * -1` and `abs(INT_MIN)` undefined as well, since each would have to produce `INT_MAX + 1`. A function that computes an absolute value, negates a number or prints an `int` by working on its magnitude must treat `INT_MIN` as a special case, or work in a wider type such as `long long`. Negation and multiplication do not fault on x86-64 the way division does, so these mistakes typically produce a wrong value without stopping the program, which is harder to notice than a crash.

<Quiz id="q5" />

## Assignment and compound assignment {#compound-assignment}

In C an assignment is an expression with a value, and that fact explains both a useful idiom and a famous bug. The compound forms such as `+=` add a conversion step that is easy to overlook.

The left operand of `=` must be a modifiable lvalue, an expression that designates an object the program may change, such as a variable. `x = 7` is valid, and `7 = x` does not compile. The value of an assignment expression is the value stored, after conversion to the left operand's type. Assignment [groups from right to left](/who-wins#assignment-associativity), so `a = b = 4` means `a = (b = 4)`: the inner assignment stores 4 in `b`, and its value 4 is then stored in `a`. The same property lets `if (x = 0)` compile when `if (x == 0)` was meant, a bug covered in [the decisions chapter](/if-you-are-bored-with-if-then-else-just-switch#assignment-in-condition).

Each binary arithmetic operator has a compound form: `+=`, `-=`, `*=`, `/=` and `%=`. The bitwise operators have them too (`&=`, `|=`, `^=`, `<<=`, `>>=`), and [the next chapter](/are-you-logical#bit-masks) uses them. A compound assignment `E1 op= E2` behaves like `E1 = E1 op (E2)`, with two details that matter:

1. The right operand is computed as a whole first, as if it were in parentheses. So `x *= 2 + 3` multiplies by 5.
2. The left operand is evaluated only once. This matters when the left operand has a side effect, such as an index expression that increments a counter.

The arithmetic follows the usual arithmetic conversions of `E1 op (E2)`, and the result is then converted back to the type of `E1`, exactly as a plain assignment would convert it.

<details><summary>Full program</summary>

```c title="compound.c"
#include <stdio.h>

int main(void) {
    int x = 7;
    x *= 2 + 3;            /* x = x * (2 + 3)       */
    printf("x = %d\n", x);

    int i = 7;
    i *= 1.5;              /* 10.5 computed, 10 stored */
    printf("i = %d\n", i);

    unsigned char u = 250;
    u += 10;               /* 260 does not fit: 4    */
    printf("u = %d\n", u);

    int a, b;
    a = b = 4;             /* b = 4, then a = 4     */
    int c = (a = 9) + 1;   /* the value of a = 9 is 9 */
    printf("a = %d, b = %d, c = %d\n", a, b, c);
    return 0;
}
```

```text output-of="compound.c"
x = 35
i = 10
u = 4
a = 9, b = 4, c = 10
```

<SeeLink src="verify/see/compound.c" label="Step through this in See" />

</details>

In `i *= 1.5`, the multiplication happens in `double` because 1.5 is a `double`, so it produces 10.5, and storing that into the `int` truncates it to 10. In `u += 10`, `u` is promoted to `int` and the sum is 260; converting 260 to `unsigned char`, which holds 0 to 255, keeps the value modulo 256, which is 4. Neither line contains a cast, and both lose information.

<Quiz id="q6" />

## Increment and decrement {#increment}

Loops count with `++`, and the difference between `x++` and `++x` is one of the first things interviewers check. Both forms change the variable in the same way; they differ in the value the expression produces.

`++x` adds 1 to `x` and produces the new value. `x++` adds 1 to `x` and produces the old value. The decrement forms `--x` and `x--` work the same way with subtraction. Starting from `x = 5`, the statement `y = x++;` leaves `x` at 6 and `y` at 5, while `y = ++x;` leaves both at 6.

![Two panels starting from x equal to 5: y = x++ gives y 5, y = ++x gives y 6, and x ends at 6 in both](figures/increment.svg)

*Figure 3. Prefix and postfix forms have the same side effect and different values.*

<details><summary>Full program</summary>

```c title="incdec.c"
#include <stdio.h>

int main(void) {
    int x = 5;
    int y = x++;
    printf("y = x++   : x = %d, y = %d\n", x, y);

    x = 5;
    y = ++x;
    printf("y = ++x   : x = %d, y = %d\n", x, y);

    x = 5;
    y = x-- * 2;
    printf("y = x-- * 2: x = %d, y = %d\n", x, y);

    x = 5;
    y = --x * 2;
    printf("y = --x * 2: x = %d, y = %d\n", x, y);

    double d = 1.5;
    d++;
    printf("d = %g\n", d);
    return 0;
}
```

```text output-of="incdec.c"
y = x++   : x = 6, y = 5
y = ++x   : x = 6, y = 6
y = x-- * 2: x = 4, y = 10
y = --x * 2: x = 4, y = 8
d = 2.5
```

<SeeLink src="verify/see/incdec.c" label="Step through this in See" />

</details>

In `x-- * 2` the multiplication uses the old value 5, giving 10, and in `--x * 2` it uses the new value 4, giving 8. The last line shows that `++` is not limited to integers: it adds 1 to a `double` as well.

> [!DEFINITION] Increment and decrement
> The operand of `++` or `--` must be a modifiable lvalue of integer, floating or pointer type. `++x` is equivalent to `x += 1`. The value of `x++` is the value of `x` before the increment, and updating the stored value is a side effect of evaluating the expression.

Because the operand must be an lvalue, `(x + 1)++` does not compile: `x + 1` is a computed value with nowhere to store the result. The same rule rejects `++(++x)` in C, since the result of `++x` is a value with no object behind it; gcc reports `lvalue required as increment operand` for both. On a pointer, `++` moves to the next element, as [the pointer arithmetic chapter](/pointer-arithmetic-and-arrays#increment-forms) explains.

> [!DEEPER] Going deeper: ++(++x) in C++
> C++ makes prefix `++` return an lvalue, so `++(++x)` is valid there, which surprises people who move between the two languages.

As a statement on its own, `i++;` and `++i;` do the same thing. The belief that `++i` is faster comes from C++, where postfix `++` on an iterator object may copy it; a C integer has no such copy.

The increment can overflow like any other arithmetic. `x++` when `x` is `INT_MAX` is undefined behaviour, while an `unsigned int` at its maximum wraps around to 0.

> [!WARNING]
> Modifying a variable twice in one expression, or modifying it and reading it separately in the same expression, without anything that orders the two, is undefined behaviour. `i = i++ + 1;`, `y = x++ * ++x;` and `printf("%d %d", i, i++);` are all examples. gcc's `-Wall` warns about the first (`-Wsequence-point`). The rules that decide when two operations are ordered are covered in [Who Wins?](/who-wins#unsequenced-ub); until then, use an incremented variable only once per expression.

<Quiz id="q7" />

> [!SEE] Practice in See
> - [++, -- and compound assignment](see:example/basics/increment-operators) shows `i++` and `++i` side by side and each shorthand operator in turn.
> - [Unsigned numbers wrap around](see:example/basics/unsigned-wraparound) shows the wraparound of `u += 10` again, for `unsigned int`, and why `0 - 1` is huge.

## The math library {#math-h}

Square roots, powers, logarithms, trigonometry and rounding are not operators in C but library functions declared in `<math.h>`. Each takes and returns `double`; the same function with an `f` suffix works on `float` (`sqrtf`), and one with an `l` suffix works on `long double` (`sqrtl`). Angles are in radians.

| Function | Computes | Example result |
|---|---|---|
| `sqrt(x)`, `cbrt(x)` | square root, cube root | `cbrt(-8.0)` is -2 |
| `pow(x, y)` | $x^y$ | `pow(2.0, 10.0)` is 1024 |
| `exp(x)`, `log(x)` | $e^x$ and the natural logarithm | `log(0.0)` is $-\infty$ |
| `log10(x)`, `log2(x)` | logarithms to base 10 and 2 | |
| `sin`, `cos`, `tan` | trigonometric functions of an angle in radians | |
| `atan2(y, x)` | the angle of the point $(x, y)$, in $[-\pi, \pi]$ | |
| `hypot(x, y)` | $\sqrt{x^2 + y^2}$, without overflow in between | `hypot(3.0, 4.0)` is 5 |
| `fabs(x)` | absolute value of a `double` | |
| `floor`, `ceil`, `trunc`, `round` | rounding to an integer value | see [below](#rounding-functions) |
| `fmod(x, y)`, `remainder(x, y)` | floating-point remainders | see [below](#fmod) |

```c title="mathfun.c"
#include <math.h>
#include <stdio.h>

int main(void) {
    const double pi = 3.14159265358979323846;
    double deg = 30.0;
    double rad = deg * pi / 180.0;

    printf("sqrt(2)           = %.6f\n", sqrt(2.0));
    printf("pow(2, 10)        = %g\n", pow(2.0, 10.0));
    printf("pow(-8, 1.0/3)    = %g\n", pow(-8.0, 1.0 / 3));
    printf("cbrt(-8)          = %g\n", cbrt(-8.0));
    printf("sin(30 deg)       = %.6f\n", sin(rad));
    printf("tan(90 deg)       = %g\n", tan(3 * rad));
    printf("fmod(5.5, 2)      = %g\n", fmod(5.5, 2.0));
    printf("fmod(-5.5, 2)     = %g\n", fmod(-5.5, 2.0));
    printf("remainder(5.5, 2) = %g\n", remainder(5.5, 2.0));
    printf("hypot(3, 4)       = %g\n", hypot(3.0, 4.0));
    return 0;
}
```

```text output-of="mathfun.c"
sqrt(2)           = 1.414214
pow(2, 10)        = 1024
pow(-8, 1.0/3)    = -nan
cbrt(-8)          = -2
sin(30 deg)       = 0.500000
tan(90 deg)       = 1.63312e+16
fmod(5.5, 2)      = 1.5
fmod(-5.5, 2)     = -1.5
remainder(5.5, 2) = -0.5
hypot(3, 4)       = 5
```

`pow(-8.0, 1.0 / 3)` is NaN: a negative base with an exponent that is not an integer is a domain error for `pow`, and `1.0 / 3` is a `double` close to one third, which is not an integer. `cbrt` is the function for cube roots of negative numbers. And `tan` of 90 degrees is a large finite number instead of infinity, because $\pi / 2$ has no exact `double` representation; the argument is slightly off, and the tangent near $\pi/2$ is very steep.

`pow` returns a `double` even for integer arguments. The program above printed 1024 for `pow(2.0, 10.0)`, but the C standard sets no accuracy requirement for the math functions, so code that needs an exact integer power, such as $10^9$ as an `int`, should multiply integers.

The integer absolute value is a different function. `abs` (with `labs` and `llabs`) is declared in `<stdlib.h>` and takes an `int`. Passing it a `double` converts the argument to `int` first: `abs(-7.5)` is 7, while `fabs(-7.5)` is 7.5. With `-Wall -Wextra`, gcc warns about this mistake (`-Wabsolute-value`).

### Rounding functions and negative numbers {#rounding-functions}

For a positive `x`, `trunc` agrees with `floor`; for a negative `x`, it agrees with `ceil`, and that difference is where mistakes happen. Each function returns an integer value as a `double`:

- `floor(x)` rounds down, toward $-\infty$.
- `ceil(x)` rounds up, toward $+\infty$.
- `trunc(x)` rounds toward zero, which is what a cast to `int` does.
- `round(x)` rounds to the nearest integer, and moves a halfway case away from zero.

![A number line from -3 to 3; from -2.5 floor and round go to -3, ceil and trunc to -2; from 2.5 ceil and round go to 3, floor and trunc to 2](figures/rounding.svg)

*Figure 4. floor, ceil, trunc and round applied to -2.5 and 2.5.*

| `x` | `floor` | `ceil` | `trunc` | `round` | `rint` |
|---|---|---|---|---|---|
| 2.5 | 2 | 3 | 2 | 3 | 2 |
| -2.5 | -3 | -2 | -2 | -3 | -2 |

The common mistake is to write `(int)x` when the floor is wanted. For positive `x` they agree, but `(int)-2.7` is -2, while `floor(-2.7)` is -3. `rint` (and `nearbyint`) round in the current rounding mode, which by default sends a halfway case to the even neighbour, so 2.5 and -2.5 both go to the even integer next to them. When the result is needed as an integer, `lround(x)` rounds like `round` and returns a `long`: `lround(-2.5)` is -3.

<Quiz id="q8" />

### Floating-point remainders: fmod and remainder {#fmod}

Since `%` refuses floating operands, `<math.h>` supplies two remainder functions. `fmod(x, y)` follows the same rule as `%`: it uses the quotient truncated toward zero, so its result has the sign of `x`. `remainder(x, y)` uses the quotient rounded to the nearest integer (ties to even), so its result can be negative even when both arguments are positive. For $x = 5.5$ and $y = 2$, the exact quotient is 2.75:

$$
\begin{aligned}
\texttt{fmod}: n &= 2\\
r &= 5.5 - 2 \cdot 2 = 1.5\\
\texttt{remainder}: n &= 3\\
r &= 5.5 - 3 \cdot 2 = -0.5
\end{aligned}
$$

A typical use of `fmod` is reducing an angle in degrees to one turn: `fmod(deg, 360.0)` lies strictly between -360 and 360, and adding 360 to a negative result gives the range 0 to 360, the same repair as for integers [above](#true-modulo).

> [!DEEPER] Going deeper: domain, pole and range errors
> `sqrt(-1.0)` and `fmod(1.0, 0.0)` are domain errors and return NaN, which the GNU C library prints as `-nan` (the sign of a NaN carries no meaning). `log(0.0)` is a pole error and returns $-\infty$, and `exp(1000.0)` is a range error that returns $+\infty$. An implementation may also report these through `errno` (`EDOM`, `ERANGE`) or floating-point exception flags, as the macro `math_errhandling` states. Testing the result with `isnan` and `isinf`, or the argument before the call, works everywhere.

### M_PI is not standard C {#m-pi}

Many examples convert degrees to radians with `M_PI`, a constant from POSIX, the Unix standard, which the C standard does not define. The GNU C library declares it in its default mode, but under a strict `-std=c17` the same program fails with the error `‘M_PI’ undeclared`. Microsoft's compiler defines `M_PI` only when `_USE_MATH_DEFINES` is defined before including `<math.h>`. The portable choice is to define the constant yourself, as the program above does with a `const double` named `pi`, or to compute it as `acos(-1.0)`. Both give the `double` closest to $\pi$ (3.1415926535897931 with `%.17g`) and compare equal.

## Linking the math library {#linking-libm}

With gcc on Linux, a program that uses `<math.h>` can compile cleanly and then fail at the last step. The header only declares the functions. Their code lives in a separate library file, `libm`, which the linker searches only when asked, and the option that asks is `-lm`.

<details><summary>Full program</summary>

```c title="nolm.c"
#include <math.h>
#include <stdio.h>

int main(void) {
    double x;
    if (scanf("%lf", &x) != 1)
        return 1;
    printf("sqrt(%g) = %g\n", x, sqrt(x));
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, without `-lm`:
>
> ```text
> $ gcc -std=c17 -Wall -Wextra nolm.c -o nolm
> /usr/bin/x86_64-linux-gnu-ld.bfd: /tmp/ccXhWqFj.o: in function `main':
> nolm.c:(.text+0x4c): undefined reference to `sqrt'
> collect2: error: ld returned 1 exit status
> ```
>
> The compiler itself reported nothing: the declaration in `<math.h>` was enough to compile the call. The error comes from the linker (`ld`), which found no definition of `sqrt`. Built again with `-lm` at the end of the command, the program read 2 and printed `sqrt(2) = 1.41421`.

The fix is `gcc nolm.c -o nolm -lm`, with `-lm` after the source and object files; the linker processes its inputs from left to right, and [Libraries and Linking](/what-is-the-c-library#link-order) explains why the order matters. On macOS the math functions are part of the system C library, so `-lm` is accepted there and not needed.

> [!DEEPER] Going deeper: why some programs link without -lm
> A program whose only math call is `sqrt(25.0)` links without `-lm`. gcc knows what `sqrt` computes, evaluates the call with a constant argument at compile time, and leaves no call for the linker to resolve. With `-fno-builtin`, which turns this knowledge off, the same program fails with ``undefined reference to `sqrt'``. Whether a program links without `-lm` therefore depends on its arguments and on compiler options, so always add `-lm` when you use `<math.h>`.

## Where the other operators are covered {#other-operators}

The other operators each have a chapter of their own:

| Operators | Purpose | Chapter |
|---|---|---|
| `==` `!=` `<` `>` `<=` `>=` | comparisons, giving 1 or 0 | [Truth, Logic, and Bits](/are-you-logical#relational-operators) |
| `&&` `\|\|` `!` | logical operators with short-circuit evaluation | [Truth, Logic, and Bits](/are-you-logical#logical-operators) |
| `&` `\|` `^` `~` `<<` `>>` | bitwise operators and shifts | [Truth, Logic, and Bits](/are-you-logical#bitwise-operators) |
| `?:` and the comma operator | conditional value, sequencing two expressions | [Who Wins?](/who-wins#conditional-operator) |
| `sizeof` | size of a type or object, as a `size_t` printed with `%zu` | [Data Types](/types-in-c#sizeof) |

[Who Wins?](/who-wins#precedence-table) also has the full precedence table.

## Practice problems {#practice}

**Problem 1. Digits.** Write a function that prints the sum of the decimal digits of an `int` and the number with its digits reversed, using only `%`, `/` and a loop. What does it print for 4720 and for -472?

> [!SOLUTION] Show solution
> 1. `n % 10` is the last digit and `n / 10` removes it. Repeat until `n` is 0, adding each digit to `sum` and appending it to `rev` with `rev = rev * 10 + d`.
> 2. For 4720 the digits come out as 0, 2, 7, 4. The sum is 13, and the reversed number is built as
>
>    $$
>    0 \to 2 \to 27 \to 274
>    $$
>
>    The trailing zero becomes a leading zero, which disappears, so the result is 274.
> 3. For -472, every remainder has the sign of the dividend, so the digits come out as -2, -7, -4. The sum is -13 and the reversed number is -274. Whether -13 is the answer you want depends on the problem; taking the absolute value first changes it to 13, with the `INT_MIN` caveat from [the overflow section](#int-min-overflow).
> 4. Reversing a large number can overflow: the reverse of 1999999999 does not fit in a 32-bit `int`. A robust version for non-negative `n` checks `rev > (INT_MAX - d) / 10` before the update.
>
> <details><summary>Full program</summary>
>
> ```c title="digits.c"
> #include <stdio.h>
>
> void digits(int n) {
>     int sum = 0, rev = 0, start = n;
>     while (n != 0) {
>         int d = n % 10;
>         sum += d;
>         rev = rev * 10 + d;
>         n /= 10;
>     }
>     printf("%d: digit sum %d, reversed %d\n",
>            start, sum, rev);
> }
>
> int main(void) {
>     digits(4720);
>     digits(-472);
>     return 0;
> }
> ```
>
> </details>
>
> The program prints `4720: digit sum 13, reversed 274` and `-472: digit sum -13, reversed -274`.

**Problem 2. Leap years with arithmetic only.** A year is a leap year if it is divisible by 4, except years divisible by 100, which are leap years only if they are also divisible by 400. A comparison such as `y % 4 == 0` has the value 1 when it holds and 0 otherwise. Combine three such comparisons with `+` and `-` into one expression that is 1 for leap years and 0 otherwise, and check it on 1900, 2000, 2023 and 2024.

> [!SOLUTION] Show solution
> 1. Write $d_4$, $d_{100}$ and $d_{400}$ for the three divisibility tests, each 0 or 1. A year divisible by 400 is also divisible by 100 and 4, and a year divisible by 100 is also divisible by 4, so only four combinations occur.
> 2. The expression $d_4 - d_{100} + d_{400}$ gives the right answer for each:
>
>    $$
>    \begin{aligned}
>    2024: 1 - 0 + 0 &= 1\\
>    2023: 0 - 0 + 0 &= 0\\
>    1900: 1 - 1 + 0 &= 0\\
>    2000: 1 - 1 + 1 &= 1
>    \end{aligned}
>    $$
>
> 3. In C the three tests are `y % 4 == 0`, `y % 100 == 0` and `y % 400 == 0`, combined with the same `+` and `-`. A function returning the combined value gives 0, 1, 0 and 1 for 1900, 2000, 2023 and 2024. [The next chapter](/are-you-logical#de-morgan) writes the same rule with `&&` and `||`, which reads more naturally.

**Problem 3. Rounding negative values.** Predict `floor`, `ceil`, `trunc` and `round` for -2.7, 3.5 and -0.4.

> [!SOLUTION] Show solution
> 1. For -2.7: down is -3, up is -2, toward zero is -2, and the nearest integer is -3.
> 2. For 3.5: down is 3, up is 4, toward zero is 3, and `round` moves the halfway case away from zero to 4. `rint` also gives 4 here, because 4 is the even neighbour.
> 3. For -0.4: `floor` gives -1. The other three give zero, and they give it with the sign of the argument, a negative zero, which `printf("%.1f")` prints as `-0.0`:
>
>    $$
>    \operatorname{ceil}(-0.4) = -0.0
>    $$
>
>    Negative zero compares equal to zero, so `ceil(-0.4) == 0.0` is true.
>
>    | `x` | `floor` | `ceil` | `trunc` | `round` |
>    |---|---|---|---|---|
>    | -2.7 | -3 | -2 | -2 | -3 |
>    | 3.5 | 3 | 4 | 3 | 4 |
>    | -0.4 | -1 | -0.0 | -0.0 | -0.0 |

The operators in this chapter compute numbers. [Truth, Logic, and Bits](/are-you-logical) turns to the operators that compute truth values and work on individual bits, including the `&&` used in `can_divide` and the shifts that only look like division.
