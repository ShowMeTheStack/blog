---
title: "Truth, Logic, and Bits: Relational, Logical, and Bitwise Operators"
slug: "are-you-logical"
date: "2023-12-24T21:58:32.021Z"
updated: "2026-12-13"
description: "How C represents truth with integers, how the comparison and logical operators produce 0 or 1 and when && and || skip their right operand, and how the bitwise operators, shifts and masks work on the individual bits of an integer."
tags: [c-programming, relational-operators, logical-operators, short-circuit, de-morgan, bitwise-operators, shifts, bit-masks]
series: "c-programming"
series_order: 11
teaches: [truth-values-in-c, relational-operators, logical-and-or-not, short-circuit-evaluation, de-morgan-laws, bitwise-and-or-xor-not, shift-operators, bit-masks-set-clear-toggle-test, shift-ub-rules, logical-vs-bitwise-confusion]
mentions: [bool-type, integer-promotion, usual-arithmetic-conversions, signed-unsigned-comparison-pitfall, twos-complement, nan-infinity, float-comparison-absolute-relative, integer-division-truncation, compound-assignment, octal-hex-binary-literals, operator-precedence, precedence-vs-evaluation-order, sequence-points-sequenced-before, assignment-in-condition-bug, sanitizers, bit-fields, xor-swap, null-pointer, out-of-bounds-ub]
prerequisites: [types-in-c, type-promotion-in-c, what-handles-operations-in-c]
merged_from: [are-you-logical, what-is-true-and-what-is-false, lets-take-it-bitwise]
---

Every `if` and every loop in C asks a yes-or-no question, and C answers it with an ordinary integer. This chapter covers the operators that produce those answers: the relational and equality operators, which compare two values, and the logical operators `&&`, `||` and `!`, which combine answers. It then turns to the bitwise operators and shifts, which treat an integer as a row of bits, and to masks. Since the two families look alike (`&`/`&&`, `|`/`||`, `~`/`!`), the chapter ends by comparing them.

**Prerequisites:** [Data Types](/types-in-c) for `bool` and the integer types; [Conversions](/type-promotion-in-c) for integer promotion, the usual arithmetic conversions and two's complement; [Arithmetic and Assignment](/what-handles-operations-in-c) for integer division and compound assignment.

## What C treats as true {#truth-values}

A condition in C can be any scalar value: an integer, a floating value or a pointer. It is false if the value compares equal to zero, and true otherwise. So `if (7)`, `if (-1)` and `if (0.5)` all take the true branch, while `if (0)` and `if (0.0)` take the false branch. A pointer is true unless it is a null pointer. The same test is applied by the conditions of `while`, `do`-`while` and `for`, and to the operands of `!`, `&&` and `||`.

> [!DEFINITION] Truth values
> A scalar value used as a condition is false if it compares equal to 0 and true otherwise. The operators `<`, `>`, `<=`, `>=`, `==`, `!=`, `!`, `&&` and `||` yield a result of type `int` whose value is 1 (true) or 0 (false).

C99 added the Boolean type `_Bool`, a keyword built into the language. The header `<stdbool.h>` only defines the macros `bool`, `true` (1) and `false` (0), and in C23 all three are keywords. As [Data Types](/types-in-c#bool-type) showed, converting any nonzero scalar to `bool` gives 1, so `bool b = 2;` stores 1. The comparison and logical operators still yield `int`, even in C23, so `sizeof(x > 5)` is 4 where an `int` has 4 bytes.

```c title="truth.c"
#include <stdio.h>
#include <stdbool.h>

int main(void) {
    int x = 10, flags = 2;
    bool b = flags;

    printf("x > 5         : %d\n", x > 5);
    printf("x == 3        : %d\n", x == 3);
    printf("sizeof(x > 5) : %zu\n", sizeof(x > 5));
    printf("flags == true : %d\n", flags == true);
    printf("!!flags       : %d\n", !!flags);
    printf("bool b        : %d\n", b);
    if (flags)
        printf("if (flags) takes the true branch\n");
    return 0;
}
```

It prints 1, 0 and 4, then 0 for `flags == true`, then 1, 1 and the message from the `if`. The fourth line is the surprise: `flags` holds 2, which is true as a condition, but `true` is the number 1, and `2 == 1` is false. Test a value directly with `if (flags)`; comparing with `true` works only for values that are already 0 or 1. Both `!!flags` (the first `!` gives 0 for any nonzero value, the second flips it to 1) and conversion to `bool` turn any value into 0 or 1.

**Question.** With `int x = 10;`, what is the value of `(x > 5) + (x > 0) + (x > 20)`?

> [!SOLUTION] Show solution
> 1. Each comparison is an `int` with value 1 or 0: `x > 5` is 1, `x > 0` is 1 and `x > 20` is 0.
> 2. They can be added like any other `int`:
>
>    $$
>    1 + 1 + 0 = 2
>    $$
>
> 3. So the expression counts how many of the conditions hold, which is portable because the values 1 and 0 are guaranteed.

> [!DEEPER] Going deeper: floating values and pointers as conditions
> "Compares equal to zero" decides the edge cases. Negative zero, `-0.0`, compares equal to 0, so `if (-0.0)` takes the false branch. A NaN compares unequal to everything, zero included, so `if (d)` takes the true branch when `d` is NaN, even though `d == d` is 0 for a NaN. [Infinity, NaN and signed zero](/know-your-floats-better#special-values) explains these values. For a pointer `p`, `if (p)` means exactly `if (p != NULL)`, whatever bits the machine uses for a null pointer, as [Null pointers](/const-void-and-invalid-pointers#null-pointers) explains.

<Quiz id="q1" />

## Comparing values: relational and equality operators {#relational-operators}

Most conditions start with a comparison. C has six comparison operators, four relational and two equality operators:

| Operator | Meaning | Example with `a = 3`, `b = 5` |
|---|---|---|
| `<` | less than | `a < b` is 1 |
| `>` | greater than | `a > b` is 0 |
| `<=` | less than or equal | `a <= 3` is 1 |
| `>=` | greater than or equal | `b >= 6` is 0 |
| `==` | equal | `a == b` is 0 |
| `!=` | not equal | `a != b` is 1 |

All six bind less tightly than arithmetic, so `x + 1 < y * 2` compares a sum with a product. The relational operators bind more tightly than the equality operators, so `a < b == c < d` means `(a < b) == (c < d)`. The complete precedence table is in [Who Wins?](/who-wins#precedence-table).

Before comparing, C converts both operands to a common type with the usual arithmetic conversions. Hence a well-known trap: in `-1 < 0u` the -1 is converted to `unsigned int` and becomes the largest unsigned value, so the comparison gives 0. [The signed and unsigned comparison trap](/type-promotion-in-c#signed-unsigned-comparison) covers it. Comparing floating values with `==` has its own problems, covered in [Comparing floating-point values](/know-your-floats-better#comparing).

### Chained comparisons {#chained-comparisons}

In mathematics $1 < x < 3$ says that $x$ lies between 1 and 3. In C the operators group from left to right, so `1 < x < 3` means `(1 < x) < 3`. The inner comparison gives 0 or 1, and both are less than 3, so the whole expression is 1 for every `x`. With `x = 4` it says that 4 lies between 1 and 3. The correct test joins two comparisons with `&&`, which the next section introduces: `1 < x && x < 3`.

The same thing happens with equality. For `a = b = c = 5`, the expression `a == b == c` is `(5 == 5) == 5`, which is `1 == 5`, so it gives 0 although all three values are equal. Write `a == b && b == c`.

Writing `=` for `==`, as in `if (x = 0)`, assigns instead of comparing; [Making Decisions](/if-you-are-bored-with-if-then-else-just-switch#assignment-in-condition) covers that bug.

<Quiz id="q2" />

## Logical AND, OR and NOT {#logical-operators}

Conditions often come in combinations: a year is a leap year when two facts hold, and an input is rejected when either of two checks fails. `p && q` is true when both operands are true, `p || q` is true when at least one is, and `!p` is true when `p` is false. Each operand is any scalar value, tested against zero exactly as an `if` tests it, and each result is an `int` 1 or 0:

| `p` | `q` | `p && q` | `p \|\| q` | `!p` |
|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 1 |
| 0 | nonzero | 0 | 1 | 1 |
| nonzero | 0 | 0 | 1 | 0 |
| nonzero | nonzero | 1 | 1 | 0 |

So `5 && 10` is 1, `!5` is 0 and `!0` is 1. The operands are not converted to a common type, because each one is only compared with zero, so `0.5 && 2` is 1 as well.

`&&` binds more tightly than `||`, the way multiplication binds more tightly than addition. The expression `5 && 10 || 0` therefore means `(5 && 10) || 0`, which is 1. With warnings enabled, compilers suggest parentheses around the `&&` part when the two are mixed; writing them also helps readers.

### Short-circuit evaluation {#short-circuit}

The logical operators make a promise that the arithmetic operators do not. `&&` and `||` always evaluate their left operand first, and they evaluate the right operand only when the left one has not already decided the result. If the left operand of `&&` is 0, the result is 0 whatever the right operand is, so it is skipped. If the left operand of `||` is nonzero, the result is 1, and again the right operand is skipped.

![Flow diagrams for A && B and A || B, showing when B is skipped](figures/short-circuit.svg)

*Figure 1. && skips B when A is zero; || skips B when A is nonzero.*

The C standard also guarantees that every side effect of the left operand, such as an increment or a call to a function that prints, is complete before the right operand starts. The program below uses `say`, which prints its argument and returns it, so the output shows which operands ran.

```c title="shortcircuit.c"
#include <stdio.h>

int say(int v) {
    printf("  evaluated %d\n", v);
    return v;
}

int main(void) {
    int x = 0, y = 10;

    if (x != 0 && y / x > 1)
        printf("y / x is more than 1\n");
    else
        printf("x is 0, so y / x never ran\n");

    printf("say(0) && say(7):\n");
    printf("  result %d\n", say(0) && say(7));
    printf("say(5) || say(7):\n");
    printf("  result %d\n", say(5) || say(7));
    printf("say(5) && say(7):\n");
    printf("  result %d\n", say(5) && say(7));
    return 0;
}
```

The output is:

```text
x is 0, so y / x never ran
say(0) && say(7):
  evaluated 0
  result 0
say(5) || say(7):
  evaluated 5
  result 1
say(5) && say(7):
  evaluated 5
  evaluated 7
  result 1
```

<SeeLink src="verify/see/shortcircuit.c" label="Step through this in See" />

Because `x` is 0, `x != 0` is false and `y / x` never runs, so the program cannot divide by zero. In the last pair `say(5)` is true, so `&&` still needs its right operand. This guarantee makes guard conditions work, where the left operand checks that the right one is safe:

- `x != 0 && y / x > 1` divides only when the divisor is nonzero.
- `i < n && a[i] != 0` reads `a[i]` only when `i` is a valid index of an [array](/introduction-to-arrays#out-of-bounds) with `n` elements.
- `p != NULL && *p == 'a'` follows the pointer `p` only when it points somewhere.

The order matters: `a[i] != 0 && i < n` checks the index too late.

In `if (n > 0 && count++ < 10)`, `count` grows only when `n > 0`, so keep side effects out of right operands unless that is the intent.

**Question.** Using `say` from the program, what does `say(1) || say(0) && say(1)` print, and what is its value?

> [!SOLUTION] Show solution
> 1. `&&` binds more tightly than `||`, so the expression is grouped as `say(1) || (say(0) && say(1))`.
> 2. Grouping says which operands belong to which operator. It does not make the `&&` run first. The outer operator is `||`, and it evaluates its left operand, `say(1)`, first, which prints `evaluated 1` and gives 1.
> 3. The left operand of `||` is nonzero, and an OR with a true operand is true whatever the other operand is:
>
>    $$
>    1 \lor (\text{anything}) = 1
>    $$
>
>    So the result is 1 and the whole right operand, `say(0) && say(1)`, is skipped.
> 4. The expression prints one line, `evaluated 1`, and has the value 1. The difference between grouping and evaluation order returns in [Who Wins?](/who-wins#evaluation-order).

<Quiz id="q3" />

### De Morgan's laws {#de-morgan}

Conditions often have to be negated: a loop that runs until a condition holds tests its negation. De Morgan's laws say how to push a `!` inside a combined condition. Writing $\land$ for `&&`, $\lor$ for `||` and $\lnot$ for `!`:

$$
\begin{aligned}
\lnot(p \land q) &= \lnot p \lor \lnot q\\
\lnot(p \lor q) &= \lnot p \land \lnot q
\end{aligned}
$$

In words, "not both" means "at least one is not", and "not either" means "neither": negation flips every `&&` to `||` and back, and negates each part. The program below checks both laws for every combination of truth values; 0 and 1 suffice, because these operators treat every nonzero operand alike.

<details><summary>Full program</summary>

```c title="demorgan.c"
#include <stdio.h>

int main(void) {
    printf("p q | !(p&&q) !p||!q | !(p||q) !p&&!q\n");
    for (int p = 0; p <= 1; p++) {
        for (int q = 0; q <= 1; q++) {
            printf("%d %d |    %d       %d   |    %d       %d\n",
                   p, q,
                   !(p && q), !p || !q,
                   !(p || q), !p && !q);
        }
    }
    return 0;
}
```

```text
p q | !(p&&q) !p||!q | !(p||q) !p&&!q
0 0 |    1       1   |    1       1
0 1 |    1       1   |    0       0
1 0 |    1       1   |    0       0
1 1 |    0       0   |    0       0
```

</details>

In each row the two columns of a law agree. Negating a comparison flips it: `!(a < b)` is `a >= b` and `!(a == b)` is `a != b`. Two common uses:

- The range test `lo <= x && x <= hi` has the negation `x < lo || x > hi`, which is how an out-of-range check is usually written.
- A loop that reads characters until a space or a newline has the test `!(c == ' ' || c == '\n')`, which is clearer as `c != ' ' && c != '\n'`.

> [!WARNING]
> Flipping a comparison assumes that one of `a < b` and `a >= b` is always true. That holds for integers. It fails for floating values when either one is NaN, because every ordered comparison with NaN is false, so `!(a < b)` is 1 while `a >= b` is 0.

**Problem.** A year is a leap year if it is divisible by 4, except that a year divisible by 100 is a leap year only if it is also divisible by 400. Write the test as one C expression with `&&` and `||`, then use De Morgan's laws to write the test for "not a leap year" without a leading `!`. Check both on 1900, 2000, 2023 and 2024.

> [!SOLUTION] Show solution
> 1. Name the three facts: $A$ is `y % 4 == 0`, $B$ is `y % 100 == 0` and $C$ is `y % 400 == 0`. The rule says divisible by 4, and then either not divisible by 100 or divisible by 400:
>
>    $$
>    \text{leap} = A \land (\lnot B \lor C)
>    $$
>
>    In C this is the function `is_leap` in the program after step 4.
> 2. Negate with the first law, then with the second:
>
>    $$
>    \begin{aligned}
>    \lnot\,\text{leap} &= \lnot A \lor \lnot(\lnot B \lor C)\\
>    &= \lnot A \lor (B \land \lnot C)
>    \end{aligned}
>    $$
>
>    In C this is the function `not_leap` in the same program.
> 3. Check the years. 1900 is divisible by 4 and by 100 but not by 400, so it is not a leap year. 2000 is divisible by 400, so it is one. 2023 is not divisible by 4, so it is not. 2024 is divisible by 4 and not by 100, so it is. The first expression gives 0, 1, 0, 1 and the second gives 1, 0, 1, 0, which is what the program prints.
> 4. The common form, `is_leap_common` in the program, agrees with both, because every year divisible by 400 is divisible by 4. [Arithmetic and Assignment](/what-handles-operations-in-c#practice) built the same test from `+` and `-`.
>
> ```c title="leap.c"
> #include <stdio.h>
>
> int is_leap(int y) {
>     return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
> }
>
> int not_leap(int y) {
>     return y % 4 != 0 || (y % 100 == 0 && y % 400 != 0);
> }
>
> int is_leap_common(int y) {
>     return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
> }
>
> int main(void) {
>     int years[] = {1900, 2000, 2023, 2024};
>     for (int i = 0; i < 4; i++)
>         printf("%d: %d %d %d\n", years[i], is_leap(years[i]),
>                not_leap(years[i]), is_leap_common(years[i]));
>     return 0;
> }
> ```

<Quiz id="q4" />

> [!SEE] Practice in See
> - [if, else, and conditions are numbers](see:lesson/if-else) steps through a comparison joined with `&&`, whose result is stored in an `int`.
> - [Is it a leap year?](see:example/control/leap-year) runs the leap-year rule on six years and checks the long form against the one-line form.

## Bitwise AND, OR, XOR and NOT {#bitwise-operators}

An `int` is also a row of bits, 32 of them on common machines, and low-level code often uses those bits individually: device registers, options packed into one integer, hash functions. The bitwise operators work on such rows one bit position at a time, combining the two bits found in each position:

| bit of `a` | bit of `b` | `a & b` | `a \| b` | `a ^ b` |
|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 |
| 0 | 1 | 0 | 1 | 1 |
| 1 | 0 | 0 | 1 | 1 |
| 1 | 1 | 1 | 1 | 0 |

`&` (AND) gives 1 where both bits are 1, `|` (OR) where at least one is, and `^` (exclusive OR, XOR) where the two bits differ. The unary `~` (NOT, or complement) flips every bit of its single operand.

![The bits of 14 and 9 and the results of &, | and ^, column by column](figures/bitwise-columns.svg)

*Figure 2. Each result bit depends only on the two bits in the same column.*

With $a = 14$, which is $1110_2$, and $b = 9$, which is $1001_2$, the only column where both have a 1 is bit 3, so `a & b` is $1000_2 = 8$. The program below prints all 32 bits of each result.

```c title="bits.c"
#include <stdio.h>

void show(const char *label, unsigned v) {
    printf("%-6s", label);
    for (int i = 31; i >= 0; i--) {
        putchar('0' + ((v >> i) & 1u));
        if (i % 4 == 0 && i != 0)
            putchar(' ');
    }
    printf("  %u\n", v);
}

int main(void) {
    unsigned a = 14, b = 9;

    show("a", a);
    show("b", b);
    show("a & b", a & b);
    show("a | b", a | b);
    show("a ^ b", a ^ b);
    show("~a", ~a);
    printf("~14 as an int: %d\n", ~14);
    return 0;
}
```

```text
a     0000 0000 0000 0000 0000 0000 0000 1110  14
b     0000 0000 0000 0000 0000 0000 0000 1001  9
a & b 0000 0000 0000 0000 0000 0000 0000 1000  8
a | b 0000 0000 0000 0000 0000 0000 0000 1111  15
a ^ b 0000 0000 0000 0000 0000 0000 0000 0111  7
~a    1111 1111 1111 1111 1111 1111 1111 0001  4294967281
~14 as an int: -15
```

`show` picks out bit `i` with `(v >> i) & 1u`: the [shift](#shift-operators) moves bit `i` to position 0, and `& 1u` clears every other bit. Its parameter is `unsigned` because right-shifting a negative signed value is implementation-defined, while every shift of an `unsigned` value by less than its width is defined. Do bit manipulation on unsigned types.

The last two lines show the same 32 bits read two ways. As an `unsigned`, `~14` is $2^{32} - 1 - 14 = 4294967281$. As an `int` in two's complement, flipping every bit gives $-x - 1$, so `~14` is $-15$. [Why inverting the bits and adding 1 negates](/type-promotion-in-c#negation) derives this identity.

The operands of `&`, `|` and `^` go through the usual arithmetic conversions, and the operand of `~` goes through integer promotion. So with `unsigned char c = 0x0F;`, `~c` flips all 32 bits of the `int` 15 and gives the `int` -16, and `~c == 0xF0` is 0; [Integer promotion](/type-promotion-in-c#integer-promotion) showed this trap and its fix, `(unsigned char)~c`.

XOR has three properties that make it useful. A value XORed with itself is 0, a value XORed with 0 is unchanged, and XORing twice with the same key restores the original:

$$
\begin{aligned}
x \oplus x &= 0\\
x \oplus 0 &= x\\
(x \oplus k) \oplus k &= x
\end{aligned}
$$

The third property is why `^` toggles bits and why the XOR swap in [Pointers in C](/an-introduction-to-pointers#swap) works. Each operator also has a [compound assignment](/what-handles-operations-in-c#compound-assignment) form: `&=`, `|=`, `^=`, `<<=` and `>>=`.

**Interview question.** Compute `12 & 10`, `12 | 10` and `12 ^ 10`, and show that $a + b = (a \oplus b) + 2\,(a \mathbin{\&} b)$ for these values.

> [!SOLUTION] Show solution
> 1. In binary, $12 = 1100_2$ and $10 = 1010_2$. Column by column:
>
>    $$
>    \begin{aligned}
>    12 \mathbin{\&} 10 &= 1000_2 = 8\\
>    12 \mathbin{|} 10 &= 1110_2 = 14\\
>    12 \oplus 10 &= 0110_2 = 6
>    \end{aligned}
>    $$
>
> 2. XOR adds the bits of each column and drops the carry, because $1 + 1$ leaves 0 in the column. AND marks the columns where $1 + 1$ produces a carry, and that carry belongs one column further left, which is worth twice as much:
>
>    $$
>    \begin{aligned}
>    (a \oplus b) + 2\,(a \mathbin{\&} b) &= 6 + 2 \cdot 8\\
>    &= 22 = 12 + 10
>    \end{aligned}
>    $$
>
> 3. Likewise $a \mathbin{|} b = (a \oplus b) + (a \mathbin{\&} b)$, here $6 + 8 = 14$. Hardware adders use this split into a carry-free sum and a row of carries.

<Quiz id="q5" />

## Shift operators {#shift-operators}

Shifts move bits to new positions, which builds masks, extracts packed fields, and multiplies or divides by powers of two. `x << n` moves every bit of `x` left by `n` places. Zeros enter on the right and bits that move past the left end are lost. `x >> n` moves them right, and bits past the right end are lost. For an unsigned value, or a signed value that is not negative, zeros enter on the left. While no 1 bit is lost, the arithmetic meaning is simple:

$$
\begin{aligned}
x \ll n &= x \cdot 2^n\\
x \gg n &= \lfloor x / 2^n \rfloor
\end{aligned}
$$

![Three eight-bit examples: 11 shifted left by 2 is 44, unsigned 240 shifted right by 2 is 60, and -16 shifted right by 2 is -4 with gcc](figures/shifts.svg)

*Figure 3. Left shifts bring in zeros on the right; a right shift of a negative value brings in copies of the sign bit with gcc and clang.*

Shifts follow different conversion rules from the other binary operators. Each operand is promoted on its own, and the result has the type of the promoted left operand. The type of the shift count does not matter, so `1 << 40L` is still an `int` shift, and with a 32-bit `int` it is undefined. To build a 64-bit mask, make the left operand wide enough: `1ull << 40`.

Shifts also bind less tightly than `+` and `-`, so `1 << n - 1` means `1 << (n - 1)`, and `x << 2 + 1` shifts by 3.

```c title="shifts.c"
#include <stdio.h>

int main(void) {
    unsigned u = 200;
    unsigned char c = 0x81;
    int neg = -16;

    printf("3 << 4 = %d\n", 3 << 4);
    printf("200u >> 3 = %u\n", u >> 3);
    printf("1u << 31 = %u\n", 1u << 31);
    printf("1ull << 40 = %llu\n", 1ull << 40);
    printf("c << 1 = %d\n", c << 1);
    printf("(unsigned char)(c << 1) = %d\n", (unsigned char)(c << 1));
    printf("~c = %d\n", ~c);
    printf("-16 >> 2 = %d\n", neg >> 2);
    return 0;
}
```

```text
3 << 4 = 48
200u >> 3 = 25
1u << 31 = 2147483648
1ull << 40 = 1099511627776
c << 1 = 258
(unsigned char)(c << 1) = 2
~c = -130
-16 >> 2 = -4
```

The first two lines are $3 \cdot 2^4 = 48$ and $\lfloor 200 / 8 \rfloor = 25$. `c` holds $1000\,0001_2 = 129$ and is promoted to `int` before the shift, so its top bit does not fall off: `c << 1` is 258, and only converting back to `unsigned char` drops the ninth bit and leaves 2. `~c` is -130 for the same reason.

The last line shifts a negative value, which the C standard makes implementation-defined: each compiler documents its choice. gcc and clang copy the sign bit into the vacated positions (an arithmetic shift), so `-16 >> 2` is -4, as in Figure 3. The result rounds toward negative infinity, while `/` truncates toward zero: `-7 >> 1` is -4 and `-7 / 2` is -3. [Integer division](/what-handles-operations-in-c#integer-division) showed why a shift is not a drop-in replacement for division by 2.

### When a shift is undefined {#shift-ub}

Shifts have more undefined cases than any other operator in this chapter, and they are a favourite subject of interview questions.

> [!IMPORTANT]
> Let $w$ be the width in bits of the promoted left operand (32 for `int` and `unsigned int` on common machines).
> 1. A shift count that is negative, or greater than or equal to $w$, is undefined behaviour, for `<<` and `>>` and for signed and unsigned operands alike.
> 2. Left-shifting a negative value is undefined behaviour.
> 3. Left-shifting a non-negative signed value is undefined behaviour if $x \cdot 2^n$ does not fit in the result type. With a 32-bit `int`, `1 << 31` is undefined, because $2^{31}$ is one more than `INT_MAX`.
> 4. Right-shifting a negative value gives an implementation-defined result.
>
> A left shift of an unsigned value never overflows: bits that move past the top are discarded, so the result is reduced modulo $2^w$.

Large counts are undefined because processors disagree: the x86 shift instruction uses only the low 5 bits of the count for a 32-bit operand, so a shift by 32 becomes a shift by 0, while some other processors, such as 32-bit ARM, produce 0. A common case is the mask of the low $n$ bits, `(1u << n) - 1`, which works for $n$ from 0 to 31 and is undefined for $n = 32$; use `~0u` for the all-ones mask.

> [!REALRUN] On a real machine
> A small program computed `1 << 31`, `1u << 32` and `-1 << 1` from values known only at run time. Built with gcc on x86-64 Linux, with and without `-O2`, it printed:
>
> ```text
> 1 << 31  = -2147483648
> 1u << 32 = 1
> -1 << 1  = -2
> ```
>
> Nothing hints at a problem; the 1 for `1u << 32` is the x86 instruction ignoring all but 5 bits of the count. Rebuilt with `-fsanitize=undefined`, which adds run-time checks for undefined behaviour, the program reported all three shifts (each line also starts with the file name, line and column):
>
> ```text
> runtime error: left shift of 1 by 31 places cannot be represented in type 'int'
> runtime error: shift exponent 32 is too large for 32-bit type 'unsigned int'
> runtime error: left shift of negative value -1
> ```
>
> clang's sanitizer reports the same three lines. [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) returns to sanitizers.

> [!DEEPER] Going deeper: what C23 and C++ changed
> C23 requires two's complement but keeps all four rules, so `1 << 31` and `-1 << 1` are still undefined in C. C++20 defined signed left shifts as wrapping, so the same expression can be defined in C++ and undefined in C.

<Quiz id="q6" />

## Masks: set, clear, toggle and test {#bit-masks}

When several yes-or-no options are packed into one integer, a program must change or inspect one bit without disturbing the others. A mask is a value with 1s exactly in the bits of interest. The mask for bit $n$ is `1u << n`, so bit 3 has the mask $1000_2 = 8$.

The four basic operations each use one operator, chosen by its behaviour against 0 and 1 bits:

| Goal | Expression | Why it works |
|---|---|---|
| set bit $n$ | `x \|= 1u << n` | OR with 1 forces a 1; OR with 0 keeps the bit |
| clear bit $n$ | `x &= ~(1u << n)` | AND with 0 forces a 0; AND with 1 keeps the bit |
| toggle bit $n$ | `x ^= 1u << n` | XOR with 1 flips the bit; XOR with 0 keeps it |
| test bit $n$ | `(x & (1u << n)) != 0` | the AND is nonzero exactly when the bit is 1 |

The test needs care. When bit 3 is set, `x & (1u << 3)` has the value 8. That is fine in an `if`, which only asks for nonzero, but comparing it with 1 or with `true` gives the wrong answer. Write `!= 0`, or `!!(x & mask)` when you need 0 or 1.

A mask can cover several bits at once. The field of $k$ bits starting at bit $s$ is extracted with `(x >> s) & ((1u << k) - 1)`: the shift moves the field down to bit 0, and the mask keeps its $k$ bits. To store a value `v` into that field, clear it and then OR the new bits in, as `x = (x & ~(m << s)) | ((v & m) << s)` with `m` equal to `(1u << k) - 1`.

> [!DEEPER] Going deeper: a mask that is too narrow
> The type of a mask decides how many bits it covers. With `unsigned long long w` all ones, `w &= ~0x4u` is meant to clear bit 2, but `~0x4u` is the 32-bit `unsigned int` `0xFFFFFFFB`. Converting it to 64 bits adds zeros at the top, so the statement also clears the upper 32 bits and leaves `0x00000000fffffffb`. The `int` form `~0x4` is -5, which converts to all ones except bit 2 and happens to work. The reliable form `w &= ~(1ull << 2)` builds the mask in the type of `w`.

### A permissions example {#permissions}

Unix-like systems store the permissions of each file in nine bits: read, write and execute (`r`, `w`, `x`) for the file's owner, for its group and for all other users. Each group of three bits is one octal digit, which is why permissions are written as octal numbers such as `0754` (octal literals start with `0`, as [Integer literals](/types-in-c#integer-literals) explained).

![Nine permission bits of 0754 grouped as owner, group and others, with set, clear, toggle and test operations](figures/perm-bits.svg)

*Figure 4. Mode 0754 is rwxr-xr--; each octal digit describes one group of three bits.*

The program below prints a mode the way the `ls -l` command does and changes it with the four operations.

<details><summary>Full program</summary>

```c title="perms.c"
#include <stdio.h>

void show(unsigned mode) {
    const char letters[] = "rwxrwxrwx";
    for (int i = 0; i < 9; i++) {
        if (mode & (1u << (8 - i)))
            putchar(letters[i]);
        else
            putchar('-');
    }
    printf("  %03o\n", mode);
}

int main(void) {
    unsigned mode = 0754;
    show(mode);
    mode |= 0020;          /* set group write */
    show(mode);
    mode &= ~0004u;        /* clear others read */
    show(mode);
    mode ^= 0100;          /* toggle owner execute */
    show(mode);
    if ((mode & 0200) != 0)
        printf("owner may write\n");
    printf("group bits: %o\n", (mode >> 3) & 07);
    return 0;
}
```

```text
rwxr-xr--  754
rwxrwxr--  774
rwxrwx---  770
rw-rwx---  670
owner may write
group bits: 7
```

<SeeLink src="verify/see/perms.c" label="Step through this in See" />

</details>

Each operation changed one bit, and so one octal digit: 5 to 7, then 4 to 0, then 7 to 6. The last line extracts the group field: the shift moves it to the bottom, and `& 07` keeps three bits. Storing 2 into that field of `0754` with the insertion formula gives `0724`. Real programs use the POSIX names from `<sys/stat.h>`, such as `S_IWGRP` for `0020`. [Bit-fields](/you-need-structures#bit-fields) name such fields directly; their layout is compiler-defined.

<Quiz id="q7" />

### Bit tricks and their preconditions {#bit-tricks}

A few short expressions turn up often in interviews and low-level code. They rest on one observation: subtracting 1 turns the lowest 1 bit of $x$ into 0 and every 0 below it into 1, and leaves the higher bits alone. For $x = 40$:

$$
\begin{aligned}
40 &= 101000_2\\
39 &= 100111_2
\end{aligned}
$$

- `x & (x - 1)` clears the lowest 1 bit, because the two values agree above that bit and differ at and below it. For 40 it gives $100000_2 = 32$.
- `x != 0 && (x & (x - 1)) == 0` tests whether `x` is a power of two. The parentheses around `x & (x - 1)` are required, because `==` binds more tightly than `&`.
- `x & -x` keeps only the lowest 1 bit. For a nonzero 32-bit `unsigned` `x`, `-x` is $2^{32} - x$ (for 0 it is 0), which equals `~x + 1`: every bit above the lowest 1 is flipped, so only that bit survives the AND. For 40 it gives 8.

Each trick has a precondition. Use them on unsigned values, because for a signed `int` `-x` overflows when `x` is `INT_MIN`. The power-of-two test needs its `x != 0` guard, because `0 & (0 - 1)` is 0 and 0 would otherwise pass.

<details><summary>Full program</summary>

```c title="bittricks.c"
#include <stdio.h>
#include <stdbool.h>

bool is_pow2(unsigned x) {
    return x != 0 && (x & (x - 1)) == 0;
}

unsigned lowest_bit(unsigned x) {
    return x & -x;
}

int count_bits(unsigned x) {
    int n = 0;
    for (; x != 0; x &= x - 1)
        n++;
    return n;
}

int main(void) {
    unsigned v[] = {0, 1, 12, 16, 40, 255};
    for (int i = 0; i < 6; i++)
        printf("%3u: pow2 %d, lowest %2u, ones %d\n", v[i],
               is_pow2(v[i]), lowest_bit(v[i]), count_bits(v[i]));
    return 0;
}
```

```text
  0: pow2 0, lowest  0, ones 0
  1: pow2 1, lowest  1, ones 1
 12: pow2 0, lowest  4, ones 2
 16: pow2 1, lowest 16, ones 1
 40: pow2 0, lowest  8, ones 2
255: pow2 0, lowest  1, ones 8
```

<SeeLink src="verify/see/bittricks.c" label="Step through this in See" />

</details>

`count_bits` clears one 1 bit per iteration, so its loop runs once per 1 bit rather than once per position.

**Question.** Explain why `(x & (x - 1)) == 0` holds for $x = 16$ and fails for $x = 40$, and why it identifies powers of two in general.

> [!SOLUTION] Show solution
> 1. A power of two has exactly one 1 bit. For 16, subtracting 1 turns that bit into 0 and every bit below it into 1, so the two values have no 1 bit in common:
>
>    $$
>    \begin{aligned}
>    16 &= 10000_2\\
>    15 &= 01111_2\\
>    16 \mathbin{\&} 15 &= 0
>    \end{aligned}
>    $$
>
> 2. If $x$ has two or more 1 bits, subtracting 1 changes only the lowest 1 bit and the bits below it. The highest 1 bit is untouched, so it appears in both values and survives the AND. For 40 the top bit survives and the result is 32, which is not 0.
> 3. So for $x \neq 0$ the result is 0 exactly when $x$ has a single 1 bit, which means $x$ is a power of two. The value 0 has no 1 bits at all, and the separate guard `x != 0` excludes it.

> [!DEEPER] Going deeper: library versions
> C23 adds the header `<stdbit.h>` with functions such as `stdc_count_ones` and `stdc_has_single_bit` (the power-of-two test), and gcc and clang offer `__builtin_popcount`. When the compiler may use a population-count instruction (for example gcc or clang with `-mpopcnt` or a suitable `-march` on x86-64), each call becomes that one instruction.

> [!SEE] Practice in See
> - [Bits, masks and shifts](see:example/basics/bits-and-masks) sets, clears, flips and tests single bits of a flags word; watch `flags` change on the stack.
> - [Bit tricks on unsigned ints](see:example/math/bit-tricks) counts set bits with `x & (x - 1)` and tests for a power of two.

## Logical or bitwise? {#logical-vs-bitwise}

The logical and bitwise operators differ by one character, and either compiles in a condition, but they answer different questions:

| | Logical `&&` `\|\|` `!` | Bitwise `&` `\|` `^` `~` |
|---|---|---|
| looks at | the whole value, as true or false | each bit position separately |
| result | 0 or 1 | any integer |
| right operand | evaluated only if needed | always evaluated |
| operand types | any scalar | integers only |

The results agree only when every operand is already 0 or 1. Otherwise they can differ completely:

- `2 && 1` is 1, because both values are true, while `2 & 1` is 0, because $10_2$ and $01_2$ have no 1 bit in common. A test like `if (is_ready() & has_data())` fails when the two functions return the true values 2 and 1.
- `!5` is 0, while `~5` is -6.
- `p != NULL & *p == 'a'` evaluates `*p` even when `p` is null, because `&` evaluates both operands; only `&&` provides the guard. The two operands of `&` are evaluated in an unspecified order.

Precedence adds a trap. The bitwise operators `&`, `^` and `|` bind less tightly than `==` and `!=`, a leftover from the earliest versions of C, which had no `&&` and used `&` for both jobs. So `x & 1 == 0` means `x & (1 == 0)`, which is `x & 0`, always 0, so this even-number test never succeeds. The correct form is `(x & 1) == 0`, and [Classic precedence traps](/who-wins#precedence-traps) collects more like it. In the same way, `x & mask != 0` means `x & (mask != 0)`, which is `x & 1`, so it tests bit 0 instead of the bits in the mask.

> [!REALRUN] On a real machine
> A program with `int x = 4;` and the three tests `if (x & 1 == 0)`, `if (1 < x < 3)` and `if ((x & 1) == 0)` was compiled with gcc on x86-64 Linux, with `-Wall` and `-Wextra`. gcc warned about the first two tests and still built the program:
>
> ```text
> warn.c:6:11: warning: suggest parentheses around comparison in operand of ‘&’ [-Wparentheses]
> warn.c:10:15: warning: comparison of constant ‘3’ with boolean expression is always true [-Wbool-compare]
> warn.c:10:11: warning: comparisons like ‘X<=Y<=Z’ do not have their mathematical meaning [-Wparentheses]
> ```
>
> The program printed `4 is odd?`, then `4 is between 1 and 3?`, then `4 is even`: only the parenthesised test gave the right answer. clang 21 warned about the first test and rejected the chained comparison outright:
>
> ```text
> warn.c:6:11: warning: & has lower precedence than ==; == will be evaluated first [-Wparentheses]
> warn.c:10:15: error: chained comparison 'X < Y < Z' does not behave the same as a mathematical expression [-Wparentheses]
> ```

Compile with warnings turned on, and put parentheses around every bitwise operation that appears inside a comparison.

<Quiz id="q8" />

> [!SEE] Practice in See
> - [Which operator goes first?](see:example/basics/operator-precedence) prints `1 || (0 && 0)` against `(1 || 0) && 0` and the even test written with and without parentheses.
> - [Everyone gets the senior discount](see:example/bugs/assign-in-condition) has one operator in a condition that compiles and still gives every customer the same answer.

## Exercise: count the bits that differ {#exercise-hamming}

The Hamming distance between two integers is the number of bit positions in which they differ; it counts how many bits must be flipped to turn one into the other. Write `int hamming(unsigned a, unsigned b)` using only operators from this chapter, and check that `hamming(29, 15)` is 2, `hamming(0, 255)` is 8 and `hamming(7, 7)` is 0.

> [!SOLUTION] Show solution
> 1. XOR gives 1 exactly in the positions where the bits differ, so the distance is the number of 1 bits in `a ^ b`. For 29 and 15:
>
>    $$
>    \begin{aligned}
>    29 &= 11101_2\\
>    15 &= 01111_2\\
>    29 \oplus 15 &= 10010_2 = 18
>    \end{aligned}
>    $$
>
> 2. Count the 1 bits of 18 by clearing the lowest one until nothing is left, as `count_bits` did: $18 \to 16 \to 0$, two steps, so the distance is 2.
> 3. For 0 and 255 every one of the low 8 bits differs, which gives 8, and a value never differs from itself, which gives 0. The program prints `hamming(29, 15) = 2`, `hamming(0, 255) = 8` and `hamming(7, 7)   = 0`.

<details><summary>Full program</summary>

```c title="hamming.c"
#include <stdio.h>

int hamming(unsigned a, unsigned b) {
    int n = 0;
    for (unsigned d = a ^ b; d != 0; d &= d - 1)
        n++;
    return n;
}

int main(void) {
    printf("hamming(29, 15) = %d\n", hamming(29, 15));
    printf("hamming(0, 255) = %d\n", hamming(0, 255));
    printf("hamming(7, 7)   = %d\n", hamming(7, 7));
    return 0;
}
```

</details>

[Who Wins?](/who-wins#precedence-table) collects all of C's operators into one precedence table and separates grouping from evaluation order.
