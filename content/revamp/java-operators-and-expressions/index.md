---
title: "Operators and Expressions: Arithmetic, Logic, Bits, Precedence and Evaluation Order"
slug: "java-operators-and-expressions"
date: "2026-12-14"
updated: "2026-12-14"
description: "How Java computes the value of an expression: arithmetic and promotion, integer division and the remainder, overflow, increments, compound assignment, comparisons, logical and bitwise operators, shifts, precedence, left-to-right evaluation, the conditional operator and string concatenation."
tags: [java, operators, expressions, integer-division, overflow, bitwise, shifts, precedence, evaluation-order]
series: "Java"
series_order: 3
teaches: [java-arithmetic-operators, java-integer-division-and-remainder, java-increment-decrement, compound-assignment-implicit-cast, java-relational-and-equality-operators, java-logical-operators-short-circuit, java-bitwise-and-shift-operators, unsigned-right-shift, java-ternary-operator, java-operator-precedence, string-concatenation-operator, java-left-to-right-evaluation, overflow-detection-math-exact]
mentions: [binary-numeric-promotion, twos-complement, integer-division-truncation, remainder-sign-rule, signed-overflow-ub, short-circuit-evaluation, bitwise-and-or-xor-not, operator-precedence, unsequenced-modification-ub, string-equality, equals-hashcode-contract, wrapper-classes-and-autoboxing, comparator-subtraction-overflow]
prerequisites: [basics-of-java-for-c-programmers]
merged_from: []
---

An expression is a piece of code that produces a value: `price * 2`, `count > 0`, `"Book " + id`. Java took most of its operators from C, so a C programmer can read almost any Java expression at sight. The differences lie in what the language promises. An `int` has 32 bits on every machine, integer overflow wraps around in a defined way, a shift by too many places has a defined result, and the operands of an expression are always evaluated from left to right. C leaves several of these choices to the compiler or calls them undefined behaviour. Java fixes them, so a question of the form "what does this line print?" always has exactly one answer in Java.

This chapter goes through the operators group by group, from arithmetic to shifts, and then covers precedence, evaluation order and the two operators that surprise people most, the conditional operator and string `+`. It assumes the primitive types and conversions of [Java for C programmers](/basics-of-java-for-c-programmers).

## Arithmetic operators and numeric promotion {#arithmetic}

The binary arithmetic operators are `+`, `-`, `*`, `/` and `%`, and the unary ones are `+` and `-`. Before an arithmetic operator does its work, Java converts both operands to a common type by **binary numeric promotion**, which [the previous chapter](/basics-of-java-for-c-programmers#promotion) introduced: if either operand is a `double`, a `float` or a `long`, checked in that order, the other is converted to that type, and otherwise both become `int`.

The last rule means that `byte`, `short` and `char` values never take part in arithmetic as themselves. Adding two `byte` values gives an `int`, and `'a' + 1` is the `int` 98. The type of the result is the promoted type, so dividing one `int` by another gives an `int`.

That is the source of the most common arithmetic bug in Java. A library has 7 books for 2 shelves, and `books / shelves` is 3, because the division happens in `int` and the fraction is dropped. To get 3.5, at least one operand must be floating point before the division happens. A cast binds more tightly than `/`, so `(double) books / shelves` converts `books` first and then divides in `double`. In `(double) (books / shelves)` the division comes first and the cast turns the finished 3 into 3.0, which is too late.

Division by zero depends on the type. Integer division by zero throws an `ArithmeticException` with the message "/ by zero", and so does `%` with a zero divisor. Floating-point division never throws. Following the IEEE 754 standard, `1.0 / 0` is `Infinity` and `0.0 / 0` is `NaN` (not a number).

```java title="Division.java"
public class Division {
    public static void main(String[] args) {
        int books = 7;
        int shelves = 2;
        System.out.println(books / shelves);
        System.out.println((double) books / shelves);
        System.out.println((double) (books / shelves));
        int[][] pairs = {{7, 2}, {-7, 2}, {7, -2}, {-7, -2}};
        for (int[] pair : pairs) {
            int a = pair[0];
            int b = pair[1];
            System.out.println(a + " / " + b + " = " + a / b + "   "
                    + a + " % " + b + " = " + a % b);
        }
        System.out.println(Math.floorDiv(-7, 2) + " " + Math.floorMod(-7, 2));
        System.out.println(5.5 % 2);
        System.out.println(1.0 / 0 + " " + 0.0 / 0);
        try {
            System.out.println(books / 0);
        } catch (ArithmeticException e) {
            System.out.println(e);
        }
    }
}
```

```text output-of="Division"
3
3.5
3.0
7 / 2 = 3   7 % 2 = 1
-7 / 2 = -3   -7 % 2 = -1
7 / -2 = -3   7 % -2 = 1
-7 / -2 = 3   -7 % -2 = -1
-4 1
1.5
Infinity NaN
java.lang.ArithmeticException: / by zero
```

The program uses two statements that later chapters teach: the enhanced `for` loop, which visits each element of an array in turn ([four loops](/java-control-flow-and-methods#loops)), and `try` with `catch`, which catches the exception so that the program can print it and go on ([exceptions](/java-exception-handling#try-catch-finally)). The four lines in the middle of the output, and the line after them, are the subject of the next section.

## Integer division and the remainder {#remainder}

Integer division in Java **truncates toward zero**: the exact quotient is computed and its fractional part is thrown away. For $7 / 2 = 3.5$ that gives 3, and for $-7 / 2 = -3.5$ it gives $-3$, moving up toward zero. Rounding down would give $-4$, which is a different operation.

The remainder operator `%` is defined so that division and remainder always fit together. For any `int` values `a` and `b` with `b` different from zero,

$$
(a / b) \cdot b + a \,\%\, b = a.
$$

Since the quotient truncates toward zero, the remainder takes the **sign of the dividend** `a`, and the sign of `b` makes no difference to it. The four sign combinations from the program show the pattern:

| a | b | a / b | a % b |
|---|---|---|---|
| 7 | 2 | 3 | 1 |
| −7 | 2 | −3 | −1 |
| 7 | −2 | −3 | 1 |
| −7 | −2 | 3 | −1 |

Every row satisfies the identity. For the second row, $-3 \cdot 2 + (-1) = -7$, and for the third, $-3 \cdot (-2) + 1 = 7$.

C has truncated the same way since C99 ([integer division in C](/what-handles-operations-in-c#integer-division)), so the table holds in both languages. Python differs: there `-7 // 2` is $-4$ and `-7 % 2` is 1.

![A number line from −5 to 1. The exact quotient of −7 divided by 2, −3.5, is marked between −4 and −3. An arrow above the line moves it right to −3, labelled "/ truncates toward zero". An arrow below the line moves it left to −4, labelled "floorDiv rounds down". Two lines underneath give the remainders: −7 % 2 = −1 because −3 · 2 − 1 = −7, and floorMod(−7, 2) = 1 because −4 · 2 + 1 = −7.](figures/division-number-line.svg)

*Figure 1. Truncation and floor division of −7 by 2. Each quotient has the remainder that makes the identity hold.*

Two consequences matter in practice. The usual odd-number test `n % 2 == 1` is false for every negative odd number, since `-7 % 2` is $-1$; the test `n % 2 != 0` works for every sign. When a remainder must lie between 0 and $b - 1$, as for a position in a circular buffer or a day of the week, use `Math.floorMod(a, b)`, which goes with a quotient rounded down. `Math.floorMod(-7, 2)` is 1 and `Math.floorDiv(-7, 2)` is $-4$, and $-4 \cdot 2 + 1 = -7$ satisfies the same identity. Both methods arrived in Java 8.

The `%` operator also works on `float` and `double`, with the same sign rule. In the program, `5.5 % 2` is 1.5, since $5.5 = 2 \cdot 2 + 1.5$.

<Quiz id="q1" />

## Overflow: integers wrap around {#overflow}

An `int` holds the values from $-2^{31} = -2147483648$ to $2^{31} - 1 = 2147483647$ in two's complement. When the true result of `+`, `-` or `*` does not fit, Java keeps the low 32 bits of the true result and carries on without any error. `Integer.MAX_VALUE + 1` is therefore $-2147483648$, and `Integer.MIN_VALUE - 1` is 2147483647. A `long` behaves the same way with 64 bits.

Products overflow sooner than people expect. `1_000_000 * 1_000_000` should be $10^{12}$, which needs 40 bits. The `int` product is $-727379968$, the low 32 bits of the true product read as a signed number. Writing one operand as the `long` literal `1_000_000L` promotes the multiplication to `long` and gives 1000000000000. Declaring the result `long` instead does not help: in `long total = 1_000_000 * 1_000_000;` the multiplication is done in `int`, and the assignment widens a result that is already wrong, the per-operator [promotion](/basics-of-java-for-c-programmers#promotion) trap of the previous chapter.

Two edge cases come from the asymmetry of two's complement, which has one more negative value than positive ones. The negation of `Integer.MIN_VALUE` does not fit in an `int`, so `-Integer.MIN_VALUE`, `Math.abs(Integer.MIN_VALUE)` and `Integer.MIN_VALUE / -1` all give `Integer.MIN_VALUE` back, a negative "absolute value". In C, signed overflow is undefined behaviour ([overflow in C](/type-promotion-in-c#overflow)) and `INT_MIN / -1` can crash the program. In Java each of these expressions has one defined result.

When a wrong answer is worse than a failure, as with money, sizes and counts, use the exact methods that Java 8 added to `Math`: `addExact`, `subtractExact`, `multiplyExact`, `incrementExact`, `decrementExact`, `negateExact`, and `toIntExact`, which narrows a `long` to an `int`. Each returns the same result as the plain operator when the result fits and throws an `ArithmeticException` when it does not, with the message "integer overflow" for the `int` versions and "long overflow" for the `long` ones.

<details><summary>Full program</summary>

```java title="Overflow.java"
public class Overflow {
    public static void main(String[] args) {
        int max = Integer.MAX_VALUE;
        System.out.println(max + 1);
        System.out.println(Integer.MIN_VALUE - 1);
        System.out.println(1_000_000 * 1_000_000);
        System.out.println(1_000_000L * 1_000_000);
        System.out.println(Math.abs(Integer.MIN_VALUE));
        System.out.println(Integer.MIN_VALUE / -1);
        try {
            System.out.println(Math.addExact(max, 1));
        } catch (ArithmeticException e) {
            System.out.println("addExact: " + e.getMessage());
        }
        try {
            System.out.println(Math.multiplyExact(1_000_000, 1_000_000));
        } catch (ArithmeticException e) {
            System.out.println("multiplyExact: " + e.getMessage());
        }
        long total = 3_000_000_000L;
        try {
            System.out.println(Math.toIntExact(total));
        } catch (ArithmeticException e) {
            System.out.println("toIntExact: " + e.getMessage());
        }
    }
}
```

```text output-of="Overflow"
-2147483648
2147483647
-727379968
1000000000000
-2147483648
-2147483648
addExact: integer overflow
multiplyExact: integer overflow
toIntExact: integer overflow
```

</details>

> [!DEEPER] Going deeper
> Overflow of an addition is easy to detect after the fact. For `r = a + b`, overflow happened exactly when `a` and `b` have the same sign and `r` has the other sign, which the expression `((a ^ r) & (b ^ r)) < 0` tests in one step; the JDK's `Math.addExact` is written that way. Floating-point arithmetic never wraps: a `double` that grows too large becomes `Infinity`.
>
> A comparison written as `return a - b;` is a classic overflow bug. For $a = 2000000000$ and $b = -2000000000$ the true difference $4000000000$ does not fit, the `int` result wraps to $-294967296$, and the comparison claims that $a$ is the smaller value. [Comparators, the functional way](/comparators-the-functional-way#subtraction) uses `Integer.compare(a, b)`, which cannot overflow.

<Quiz id="q2" />

## Increment and decrement {#increment}

`++` adds 1 to a variable and `--` subtracts 1. Each has two forms that change the variable in the same way and differ only in the value the expression produces:

- the prefix form `++i` increments first and produces the new value;
- the postfix form `i++` produces the old value and increments afterwards.

With `i` at 5, `int a = i++;` sets `a` to 5 and leaves `i` at 6, and then `int b = ++i;` makes `i` 7 and sets `b` to 7. As a statement on its own line, `i++;` does the same as `++i;`, and the choice is a matter of style. Both operators work on every numeric type, `char` and `double` included, and they contain the same hidden cast as compound assignment (next section), so after `byte b = 127; b++;` the variable holds $-128$.

The classic interview puzzle is `i = i++;`. Java evaluates the right side of an assignment completely before it stores anything. The right side `i++` saves the old value of `i`, increments `i`, and produces the saved value; then the assignment stores that old value back into `i`. The increment is overwritten and `i` ends unchanged, as Figure 2 shows for `i` at 7.

![Three rows, each with a description on the left and the variable i on the right. Before: int i is 7, and the box for i holds 7. Step 1: i++ saves the old value 7, then increments, and the box holds 8 with "saved 7" next to it. Step 2: the assignment stores the saved 7, and the box holds 7 again.](figures/i-equals-i-plus-plus.svg)

*Figure 2. The steps of `i = i++` with `i` at 7. The increment happens and is then overwritten.*

In C the same line modifies `i` twice without sequencing, which is undefined behaviour ([unsequenced side effects](/who-wins#unsequenced-ub)), and a C compiler may produce 7, 8 or anything else. Java defines the order, so the answer is always the old value. The rule behind it returns in the section on [evaluation order](#evaluation-order).

## Assignment and compound assignment {#compound-assignment}

Assignment is an operator, and `x = 5` is an expression whose value is the value assigned. It groups from right to left, so `a = b = 0` means `a = (b = 0)` and sets both variables to 0. The left side must be a variable, an array element or a field.

The compound operators `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` and `>>>=` combine an operator with assignment. The Java Language Specification defines `E1 op= E2` as

$$
E_1 = (T)\,\big((E_1)\ \text{op}\ (E_2)\big),
$$

where $T$ is the type of $E_1$, and $E_1$ is evaluated only once. Two consequences follow, and both are favourite interview questions.

The first is the hidden cast to $T$. With `byte count = 10;` the statement `count = count + 1;` does not compile, because `count + 1` is an `int` by binary numeric promotion and Java does not narrow an `int` to a `byte` without an explicit cast. javac reports "incompatible types: possible lossy conversion from int to byte". The statement `count += 1;` compiles and does the same addition, because the compound form contains the cast. That cast is a real narrowing conversion, and it can lose information without a word:

- `byte big = 120; big += 10;` leaves $-126$ in `big`, since 130 does not fit in a byte and wraps to $130 - 256$;
- `int fine = 5; fine *= 2.5;` computes 12.5 in `double` and stores 12, dropping the fraction;
- `char grade = 'A'; grade += 2;` stores `'C'`.

The second is single evaluation. In `counts[k++] += 10` the index expression runs once, so one element grows by 10 and `k` grows by 1. The long form `counts[k++] = counts[k++] + 10` would run `k++` twice and write the sum into a different element from the one it read.

```java title="Steps.java"
public class Steps {
    public static void main(String[] args) {
        int i = 5;
        int a = i++;
        int b = ++i;
        System.out.println(a + " " + b + " " + i);
        i = i++;
        System.out.println(i);
        byte small = 10;
        small += 1;
        byte big = 120;
        big += 10;
        int fine = 5;
        fine *= 2.5;
        char grade = 'A';
        grade += 2;
        System.out.println(small + " " + big + " " + fine + " " + grade);
        int[] counts = {0, 0, 0};
        int k = 0;
        counts[k++] += 10;
        System.out.println(counts[0] + " " + counts[1] + " " + k);
    }
}
```

```text output-of="Steps"
5 7 7
7
11 -126 12 C
10 0 1
```

<details><summary>Full program</summary>

```java title="CompoundError.java"
public class CompoundError {
    public static void main(String[] args) {
        byte count = 10;
        count += 1;
        count = count + 1;
        System.out.println(count);
    }
}
```

```console id="compound-error-msg"
$ javac CompoundError.java
CompoundError.java:5: error: incompatible types: possible lossy conversion from int to byte
        count = count + 1;
                      ^
1 error
```

</details>

<Quiz id="q3" />

## Relational and equality operators {#equality}

The relational operators `<`, `<=`, `>` and `>=` compare numbers, `char` values included, after binary numeric promotion, and produce a `boolean`. Java does not treat numbers as truth values, so a comparison cannot be chained as in mathematics. `1 < copies < 5` would compare the `boolean` result of `1 < copies` with 5, and javac rejects it with "bad operand types for binary operator '<'". The range test is written `1 < copies && copies < 5`.

The equality operators `==` and `!=` mean two different things depending on the operands.

- On primitives, `==` compares values after promotion. `'A' == 65` is true, since the character `'A'` has code 65, and `1 == 1.0` is true, since 1 is promoted to 1.0. Floating-point values bring their usual surprises: `0.1 + 0.2 == 0.3` is false because each literal is rounded to the nearest double and the sum of the rounded 0.1 and 0.2 rounds to the double just above the one nearest 0.3 ([know your floats](/know-your-floats-better)), and `NaN` is unequal to everything, itself included, so `x == x` is false when `x` is NaN. The test for it is `Double.isNaN(x)`.
- On references, `==` asks whether both sides refer to the same object. Two strings made with `new String("Dune")` hold the same characters, yet `==` reports false because they are two objects, while `first.equals(second)` compares the contents and reports true. Comparing objects by content is the subject of [the Object class chapter](/java-object-methods#identity). Boxed `Integer` values compared with `==`, which seem to work for small numbers and fail for larger ones, are explained with [the Integer cache](/basics-of-java-for-c-programmers#integer-cache) in Java for C programmers.

<details><summary>Full program</summary>

```java title="Compare.java"
public class Compare {
    public static void main(String[] args) {
        System.out.println('A' == 65);
        System.out.println(1 == 1.0);
        System.out.println(0.1 + 0.2 == 0.3);
        double nothing = 0.0 / 0;
        System.out.println(nothing == nothing);
        System.out.println(Double.isNaN(nothing));
        String first = new String("Dune");
        String second = new String("Dune");
        System.out.println(first == second);
        System.out.println(first.equals(second));
    }
}
```

```text output-of="Compare"
true
true
false
false
true
false
true
```

</details>

## Logical operators and short-circuit evaluation {#logical}

The logical operators work on `boolean` operands: `!` (not), `&&` (and) and `||` (or). `&&` and `||` are **short-circuit** operators. They evaluate the left operand first and evaluate the right operand only when it can still change the result. If the left side of `&&` is false, the whole expression is false and the right side is skipped; if the left side of `||` is true, the right side is skipped.

Short-circuiting makes guard conditions safe. In `title != null && title.length() > 0`, a null `title` makes the left side false, `title.length()` is never called, and no `NullPointerException` occurs. The same idea protects a division in `count != 0 && total / count > 10`.

Java also accepts `&`, `|` and `^` with `boolean` operands. `&` and `|` compute the same truth values as `&&` and `||` but always evaluate both sides, and `^` is exclusive or, true when exactly one side is true. Evaluating both sides matters only when the right side has a side effect, such as a method call that prints, counts or throws. With `&` in place of `&&`, the guard above throws a `NullPointerException` for a null title, because `title.length()` runs anyway. Everyday code uses `&&` and `||`, and `&` or `|` on booleans only where both sides must run. The program in the section on [evaluation order](#evaluation-order) prints which operands each form evaluates. De Morgan's laws hold as in logic: `!(a && b)` equals `!a || !b`, and `!(a || b)` equals `!a && !b`.

The interview question "what is the difference between `&` and `&&`?" has a two-part answer. On `boolean` operands, `&` evaluates both sides and `&&` may skip the right one. On integer operands, `&` is the bitwise AND of the next section, and `&&` does not compile. The same operators in C are compared in [Are you logical?](/are-you-logical#short-circuit)

<Quiz id="q4" />

## Bitwise operators and masks {#bitwise}

On integer operands, `&`, `|`, `^` and `~` work on each bit separately: AND, OR, exclusive OR, and NOT, which inverts every bit. The operands are promoted first, so these operators compute in `int` or `long`. With 4-bit patterns, `12 & 10` is 8 (1100 and 1010 give 1000), `12 | 10` is 14 (1110) and `12 ^ 10` is 6 (0110). Because of two's complement, `~x` equals $-x - 1$, so `~0` is $-1$ and `~5` is $-6$.

The main use is a set of on and off flags packed into one `int`, one bit per flag. A library might store a member's permissions with `READ = 1` (binary 001), `WRITE = 2` (010) and `RENEW = 4` (100). Starting from `perms = READ | WRITE`, which is 3:

- `perms | RENEW` sets a flag and gives 7;
- `perms & ~WRITE` clears a flag and gives 1;
- `perms ^ READ` toggles a flag and gives 2;
- `(perms & WRITE) != 0` tests a flag and is true.

The parentheses in the test are required. `==` and `!=` bind more tightly than `&`, so `perms & WRITE != 0` would mean `perms & (WRITE != 0)`, an `int` combined with a `boolean`. In C that compiles and quietly computes something else; in Java it is a compile error, as the section on [precedence](#precedence) shows. [Are you logical?](/are-you-logical#bit-masks) has more mask recipes in C, and they carry over to Java unchanged.

## Shift operators {#shifts}

`a << n` moves the bits of `a` left by `n` places and fills with zeros on the right. Each place multiplies by 2 while the result fits, so `3 << 4` is $3 \cdot 2^4 = 48$. For right shifts Java has two operators, because it has no unsigned integer types:

- `>>` is the **arithmetic** (signed) right shift. It fills the vacated left bits with copies of the sign bit, so a negative number stays negative: `-8 >> 2` is $-2$.
- `>>>` is the **logical** (unsigned) right shift. It fills with zeros, so the result is never negative, unless the shift distance works out to 0 under the masking rule below: `-8 >>> 2` is 1073741822.

Figure 3 shows the 32 bits. In two's complement, $-8$ is 29 ones followed by 000. Shifting right by 2 drops the last two zeros. `>>` copies the sign bit into the two vacated places and gives $-2$; `>>>` puts zeros there and gives $2^{30} - 2 = 1073741822$.

![Four rows of 32 bits, written in groups of four. Row −8: twenty-nine ones followed by three zeros. Row −8 >> 2 = −2: thirty-one ones followed by one zero, with the two leftmost bits highlighted as copies of the sign bit. Row −8 >>> 2 = 1073741822: two zeros, twenty-nine ones and one zero, with the two leftmost bits highlighted as zeros shifted in. Row −8 << 2 = −32: twenty-seven ones followed by five zeros, with the two rightmost bits highlighted as zeros shifted in.](figures/shift-bits.svg)

*Figure 3. The three shifts of −8 by two places. Highlighted bits are the ones the shift filled in.*

A right shift with `>>` by $n$ places divides by $2^n$ and rounds down, toward negative infinity, while `/` truncates toward zero. So `-7 >> 1` is $-4$ and `-7 / 2` is $-3$.

**Shift counts are masked.** For an `int`, Java uses only the low five bits of the shift count, as if it computed `n & 31`; for a `long`, it uses the low six bits, `n & 63`. Hence `1 << 33` is 2, because $33 \mathbin{\&} 31 = 1$, `1 << 32` is 1 (the shift does nothing), and `1L << 65` is 2. The type of a shift is the promoted type of its left operand; the right operand is promoted separately and never widens the result. So `long mask = 1 << 40;` stores 256, since $40 \mathbin{\&} 31 = 8$, and a 64-bit mask needs `1L << 40`. The mask also applies to negative counts. The low five bits of $-1$ are 11111, so `1 << -1` is `1 << 31`, which is `Integer.MIN_VALUE`. Thinking of the rule as `n % 32` gives the wrong answer for negative counts, since `-1 % 32` is $-1$ while `-1 & 31` is 31. In C, a negative shift count or one at least as large as the width of the type is undefined behaviour ([when a shift is undefined](/are-you-logical#shift-ub)).

One more trap combines shifts with promotion: `byte` and `short` operands are promoted to `int` before a shift. With `byte b = -8;` the statement `b >>>= 2;` first widens $-8$ to the 32-bit pattern of Figure 3, shifts in two zeros to get 1073741822, and then the hidden cast of the compound assignment keeps only the low 8 bits, 11111110, which is $-2$. The unsigned shift seems to have no effect on a `byte`. To treat a byte as unsigned, mask it first: `(b & 0xFF) >>> 2` is $248 / 4 = 62$.

```java title="Shifts.java"
public class Shifts {
    static void show(String label, int value) {
        String bits = String.format("%32s", Integer.toBinaryString(value)).replace(' ', '0');
        System.out.println(label + " " + bits + " " + value);
    }

    public static void main(String[] args) {
        show("-8      ", -8);
        show("-8 >> 2 ", -8 >> 2);
        show("-8 >>> 2", -8 >>> 2);
        show("-8 << 2 ", -8 << 2);
        System.out.println(Integer.toBinaryString(-8 >>> 2).length());
        System.out.println((1 << 33) + " " + (1 << 32) + " " + (1L << 65));
        System.out.println((1 << -1) + " " + (-1 % 32) + " " + (-1 & 31));
        System.out.println((-7 >> 1) + " " + (-7 / 2));
        byte b = -8;
        System.out.println((b & 0xFF) >>> 2);
        b >>>= 2;
        System.out.println(b);
    }
}
```

```text output-of="Shifts"
-8       11111111111111111111111111111000 -8
-8 >> 2  11111111111111111111111111111110 -2
-8 >>> 2 00111111111111111111111111111110 1073741822
-8 << 2  11111111111111111111111111100000 -32
30
2 1 2
-2147483648 -1 31
-4 -3
62
-2
```

`show` is a small static method that `main` calls once per value; [methods](/java-control-flow-and-methods#methods) and [`String.format`](/java-control-flow-and-methods#printf) belong to the next chapter. The 30 on the fifth line is the length of `Integer.toBinaryString(-8 >>> 2)`. That method leaves out leading zeros, so the two zeros that `>>>` shifted in do not appear and 30 digits remain; the `show` method pads with zeros to all 32.

<Quiz id="q5" />

## Precedence and associativity {#precedence}

Precedence decides how an expression without parentheses is grouped: `a + b * c` means `a + (b * c)` because `*` binds more tightly than `+`. Associativity settles ties between operators of the same level. Most binary operators group from left to right, so `10 - 4 - 3` is `(10 - 4) - 3`, which is 3. Assignment and the conditional operator group from right to left. The table lists Java's operators from the tightest binding to the loosest.

| Level | Operators | Grouping |
|---|---|---|
| postfix | `x++` `x--` | none |
| unary | `++x` `--x` `+x` `-x` `~` `!` cast | right to left |
| multiplicative | `*` `/` `%` | left to right |
| additive | `+` `-` | left to right |
| shift | `<<` `>>` `>>>` | left to right |
| relational | `<` `>` `<=` `>=` `instanceof` | left to right |
| equality | `==` `!=` | left to right |
| bitwise AND | `&` | left to right |
| bitwise XOR | `^` | left to right |
| bitwise OR | `\|` | left to right |
| logical AND | `&&` | left to right |
| logical OR | `\|\|` | left to right |
| conditional | `? :` | right to left |
| assignment | `=` `+=` `-=` and the other compound forms | right to left |

Three rules of thumb cover most code: arithmetic binds more tightly than comparison, comparison more tightly than `&&` and `||`, and assignment binds loosest of all. The traps lie where intuition and the table disagree.

- With `x = 5`, `y = 10` and `z = 15`, the expression `x + y * z / x - y` is 25. `*` and `/` share a level and group from left to right, so `y * z` is 150 and `150 / x` is 30; then `5 + 30` is 35 and `35 - 10` is 25. Figure 4 draws the tree. With parentheses, `((x + y) * z) / (x - y)` is $15 \cdot 15 / (-5) = -45$.
- Shifts bind more loosely than `+` and `-`. With `a = 2`, `b = 3` and `c = 4`, `a + b << c` is `(a + b) << c`, that is $5 \cdot 2^4 = 80$, while `a + (b << c)` is $2 + 48 = 50$. A shift used as a fast multiplication needs parentheses.
- `&`, `^` and `|` bind more loosely than `==` and `!=`. This is the C mistake that Java turns into compile errors: `flags & WRITE != 0` and the chained comparison of the [equality section](#equality) are both rejected by javac.

![An expression tree for x + y * z / x - y with x = 5, y = 10 and z = 15. The root is the minus operator with value 25. Its left child is the plus operator with value 35, and its right child is the leaf y = 10. The plus has the leaf x = 5 on the left and the division operator with value 30 on the right. The division has the multiplication operator with value 150 on the left and the leaf x = 5 on the right. The multiplication has the leaves y = 10 and z = 15.](figures/precedence-tree.svg)

*Figure 4. How precedence and left-to-right grouping shape `x + y * z / x - y`. Each operator node shows its value.*

<details><summary>Full program</summary>

```java title="Precedence.java"
public class Precedence {
    public static void main(String[] args) {
        int x = 5, y = 10, z = 15;
        System.out.println(x + y * z / x - y);
        System.out.println(((x + y) * z) / (x - y));
        int a = 2, b = 3, c = 4;
        System.out.println(a + b << c);
        System.out.println(a + (b << c));
        System.out.println(a + b << c > 50);
        int flags = 3;
        final int WRITE = 2;
        System.out.println((flags & WRITE) != 0);
        System.out.println(10 - 4 - 3);
    }
}
```

```text output-of="Precedence"
25
-45
80
50
true
true
3
```

```java title="PrecedenceErrors.java"
public class PrecedenceErrors {
    static final int WRITE = 2;

    public static void main(String[] args) {
        int copies = 3;
        int flags = 3;
        boolean inRange = 1 < copies < 5;
        if (flags & WRITE != 0) {
            System.out.println("writable");
        }
    }
}
```

```console id="precedence-errors-msg"
$ javac PrecedenceErrors.java
PrecedenceErrors.java:7: error: bad operand types for binary operator '<'
        boolean inRange = 1 < copies < 5;
                                     ^
  first type:  boolean
  second type: int
PrecedenceErrors.java:8: error: bad operand types for binary operator '&'
        if (flags & WRITE != 0) {
                  ^
  first type:  int
  second type: boolean
2 errors
```

</details>

Precedence and associativity decide only the shape of the tree. They say nothing about which operand is computed first, and that is the subject of the next section.

## Evaluation order: left to right {#evaluation-order}

In C, the order in which the operands of `+` or the arguments of a function call are evaluated is unspecified, and modifying a variable twice without sequencing is undefined behaviour ([precedence does not fix the order of evaluation](/who-wins#evaluation-order)). Java fixes the order, and the Java Language Specification guarantees four rules:

- the left operand of a binary operator is fully evaluated before any part of the right operand;
- both operands are evaluated before the operation itself, except for `&&`, `||` and `?:`, which skip operands as described in their sections;
- the arguments of a method call are evaluated from left to right;
- in an assignment the left side is evaluated first (for an array element, the array and the index), then the right side, and then the value is stored; a compound assignment saves the value of its left side before it evaluates the right side.

The program below makes evaluation visible. The method `trace` prints its label and returns its value, so the order of the labels on each output line is the order in which Java evaluated the operands.

```java title="Order.java"
public class Order {
    static int trace(String label, int value) {
        System.out.print(label + " ");
        return value;
    }

    public static void main(String[] args) {
        int sum = trace("a", 1) + trace("b", 2) * trace("c", 3);
        System.out.println("-> " + sum);
        boolean lazy = trace("d", 0) > 0 && trace("e", 1) > 0;
        System.out.println("-> " + lazy);
        boolean eager = trace("f", 0) > 0 & trace("g", 1) > 0;
        System.out.println("-> " + eager);
        int i = 2;
        i += i++ + ++i;
        System.out.println("i = " + i);
        int[] slots = {0, 0, 0};
        int k = 0;
        slots[k] = k = 2;
        System.out.println(java.util.Arrays.toString(slots) + " k = " + k);
    }
}
```

```text output-of="Order"
a b c -> 7
d -> false
f g -> false
i = 8
[2, 0, 0] k = 2
```

Line by line:

- The first line prints `a b c`. The multiplication is performed first, as precedence requires, yet the operands are evaluated from left to right. The result is $1 + 2 \cdot 3 = 7$.
- With `&&`, the left side `0 > 0` is false, so the call labelled `e` never runs. With `&`, both calls run.
- In `i += i++ + ++i` with `i` at 2, the value 2 of the left side is saved first. Then `i++` gives 2 and makes `i` 3, and `++i` makes `i` 4 and gives 4. The right side is $2 + 4 = 6$, and the store writes $2 + 6 = 8$.
- In `slots[k] = k = 2`, the index on the left is evaluated first, while `k` is still 0. Then `k = 2` runs, and its value 2 is stored in element 0.

None of these lines belongs in real code, because a reader should not need the rules to understand a line. For an interview, the point is that every one of them has a single defined result in Java, while the C versions are undefined or unspecified.

<Quiz id="q6" />

## The conditional operator {#ternary}

`condition ? a : b` evaluates the condition and then exactly one of `a` and `b`, and its value is the value of the branch it chose. It is Java's only operator with three operands, which is why it is often called the ternary operator. With `int daysLate` holding the days a book is overdue, `daysLate > 0 ? daysLate * 2 : 0` is a fine of 2 rupees a day for a late book and 0 otherwise. The branch that is not chosen never runs, so `count == 0 ? 0 : total / count` cannot divide by zero. The operator groups from right to left: `a ? b : c ? d : e` means `a ? b : (c ? d : e)`, which reads like an if/else-if chain.

The surprise is the type of the result. The whole expression has one type, fixed at compile time, whichever branch runs. When both branches are numeric, binary numeric promotion picks it:

- `true ? 1 : 2.0` has type `double`, so it prints 1.0 although the `int` branch was chosen;
- with `char letter = 'a'` and `int zero = 0`, `true ? letter : zero` has type `int` and prints 97;
- `true ? letter : 0` prints `a`, because when one branch is a `char` and the other is an `int` constant that fits in a `char`, the type is `char`.

A boxed branch adds one more trap. In `Integer fine = late ? owed : 0;` with `Integer owed = null`, the variable could hold null, yet the expression has type `int` because the other branch is a primitive `int`. Java unboxes `owed` to get an `int`, and unboxing null throws a `NullPointerException`, the [boxing trap](/basics-of-java-for-c-programmers#boxing) of the previous chapter. The program at the end of the next section shows all four cases.

<Quiz id="q7" />

## String concatenation {#string-concat}

When at least one operand of `+` is a `String`, `+` joins strings. The other operand is converted to text (a number in decimal, a `char` as its character, `null` as the word `null`, any other object by its [`toString`](/introduction-to-classes-objects-in-java#object-methods) method) and the two pieces are joined. String `+` has the same precedence as numeric `+` and also groups from left to right, and that decides what each `+` sees:

- `1 + 2 + "x"` is `(1 + 2) + "x"`. The first `+` adds two `int` values to get 3, and the second joins, giving `"3x"`.
- `"x" + 1 + 2` is `("x" + 1) + 2`. The first `+` already has a string operand, so both numbers are joined as text, giving `"x12"`. Parentheses bring the addition back: `"x" + (1 + 2)` is `"x3"`.
- `'a' + 'b' + "c"` is `"195c"`. The two `char` values are numbers, $97 + 98 = 195$, until a string appears. `"" + 'a' + 'b'` is `"ab"`.

The everyday form of this trap is a print statement. `println("total: " + price + tax)` prints the two numbers next to each other; adding them needs parentheses, `"total: " + (price + tax)`. Building a long string with `+=` in a loop copies the string on every pass, and [StringBuilder](/arrays-strings-and-stringbuilder-in-java#stringbuilder) is the tool for that job.

<details><summary>Full program</summary>

```java title="Mixed.java"
public class Mixed {
    public static void main(String[] args) {
        char letter = 'a';
        int zero = 0;
        System.out.println(true ? 1 : 2.0);
        System.out.println(true ? letter : 0);
        System.out.println(true ? letter : zero);
        System.out.println(1 + 2 + "x");
        System.out.println("x" + 1 + 2);
        System.out.println("x" + (1 + 2));
        System.out.println('a' + 'b' + "c");
        System.out.println("" + 'a' + 'b');
        String title = null;
        System.out.println("title: " + title);
        Integer owed = null;
        try {
            Integer fine = args.length == 0 ? owed : 0;
            System.out.println(fine);
        } catch (NullPointerException e) {
            System.out.println("NullPointerException");
        }
    }
}
```

```text output-of="Mixed"
1.0
a
97
3x
x12
x3
195c
ab
title: null
NullPointerException
```

</details>

<Quiz id="q8" />

## Exercise: predict six values {#exercise}

**Problem.** With `int n = -9;`, predict the value of each expression: `n / 4`, `n % 4`, `n >> 2`, `n >>> 28`, `Math.floorMod(n, 4)` and `"n" + n / 2 + 1`.

> [!SOLUTION] Show solution
>
> 1. The exact quotient is $-9 / 4 = -2.25$, and `/` truncates toward zero, so `n / 4` is $-2$.
> 2. The remainder makes the identity hold and takes the sign of $-9$:
>
>    $$
>    -2 \cdot 4 + (-1) = -9,
>    $$
>
>    so `n % 4` is $-1$.
> 3. `>>` rounds down instead, so `n >> 2` is $\lfloor -2.25 \rfloor = -3$.
> 4. $-9$ is 28 ones followed by 0111. Shifting right by 28 places with zero fill leaves only the top four ones, so `n >>> 28` is $2^4 - 1 = 15$.
> 5. `Math.floorMod` goes with the quotient rounded down, $-3$:
>
>    $$
>    -3 \cdot 4 + 3 = -9,
>    $$
>
>    so `Math.floorMod(n, 4)` is 3.
> 6. `/` binds more tightly than `+`, so `n / 2` is computed first and gives $-4$. Then the `+` operators group from left to right: `"n" + (-4)` is `"n-4"`, and `"n-4" + 1` is `"n-41"`.

The next chapter, [control flow and methods](/java-control-flow-and-methods), puts these expressions to work in `if`, `switch` and loops, and shows that passing a value to a method copies it, just as assignment does.
