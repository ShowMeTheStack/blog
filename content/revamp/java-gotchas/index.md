---
title: "Java Gotchas I: Puzzlers on Expressions, Types, Strings and Boxing (Practice)"
slug: "java-gotchas"
date: "2025-01-31T05:56:46.955Z"
updated: "2026-12-14"
description: "A predict-the-output checkpoint on integer arithmetic, shifts, casts, floating point and BigDecimal, strings, boxing and references. Every puzzle is a short program with its rule explained and a link to the chapter that teaches it."
tags: [java, puzzles, gotchas, interview-preparation, practice, autoboxing, string-pool, casting]
series: "Java"
series_order: 17
teaches: [predict-the-output-practice, integer-division-and-precedence, shift-semantics-and-masking, casting-and-precision, equality-identity-interning, autoboxing-pitfalls]
mentions: [java-operator-precedence, java-integer-division-and-remainder, java-left-to-right-evaluation, overflow-detection-math-exact, compound-assignment-implicit-cast, java-bitwise-and-shift-operators, unsigned-right-shift, widening-and-narrowing-conversions, binary-numeric-promotion, floating-point-money-bug, bigdecimal-scale-and-rounding, string-pool-intern, string-immutability, matches-replaceall-split, stringbuilder, wrapper-classes-and-autoboxing, java-ternary-operator, references-not-pointers, pass-by-value-semantics, java-arrays, var-local-inference]
prerequisites: [java-operators-and-expressions, basics-of-java-for-c-programmers, arrays-strings-and-stringbuilder-in-java, dates-money-and-big-numbers, var-type-inference]
merged_from: [java-gotchas]
---

This chapter is a checkpoint. The chapters so far taught operators, primitive types and conversions, strings, money and `var`, and each of them already showed its traps. Here the traps come back without the surrounding explanation, in short programs whose output you predict before you look. Interviewers like these questions because a wrong answer shows exactly which rule is missing.

Each section holds one program with lettered output lines. Write down what each line prints, open the output to check, and then read the solution, which gives the rule and links to the section that teaches it. The puzzles on classes, initialization order, inheritance and exceptions are in [the second set of gotchas](/java-gotchas-objects-and-exceptions).

## How to read a Java output puzzle {#method}

A puzzle line usually hides one trap. Asking the same five questions in order finds it.

1. **What are the types?** The literal `7` is an `int`, `2.0` is a `double` and `'A'` is a `char`. Every operator promotes its operands on its own, so a `double` further to the right does not rescue an `int` division that already happened.
2. **How does it group?** Precedence and associativity decide which operator gets which operand. `*` binds tighter than `+`, `+` binds tighter than `<<`, and `==` binds looser than `+`.
3. **In what order does it run?** Java evaluates operands from left to right, side effects included. A compound assignment saves the value of its left side before it evaluates the right side.
4. **Value or reference?** On primitives `==` compares values; on objects it asks whether two references lead to the same object. Strings, wrapper objects and arrays are all objects.
5. **Does it compile, and can it throw?** C leaves many of these cases undefined. Java gives each one a defined result, a compile error or an exception, so every puzzle here has one correct answer on a standard JVM.

## Arithmetic, precedence and evaluation order {#arithmetic-puzzles}

The first set tests [operators and expressions](/java-operators-and-expressions). Predict all seven lines.

```java title="Arithmetic.java"
public class Arithmetic {
    public static void main(String[] args) {
        int x = 5, y = 10, z = 15;
        System.out.println("A " + (x + y * z / x - y));
        System.out.println("B " + (7 / 2 * 2.0) + " " + (7 / 2.0 * 2));
        System.out.println("C " + (-23 / 4) + " " + (-23 % 4) + " " + (23 % -4));
        int i = 3;
        i = i++ + ++i;
        System.out.println("D " + i);
        long micros = 24 * 60 * 60 * 1000 * 1000;
        System.out.println("E " + micros);
        byte copies = 10;
        copies += 300;
        char grade = 'A';
        grade += 2;
        System.out.println("F " + copies + " " + grade);
        var total = 0;
        total += 0.5;
        total += 0.5;
        System.out.println("G " + total);
    }
}
```

<details><summary>Output</summary>

```text output-of="Arithmetic"
A 25
B 6.0 7.0
C -5 -3 3
D 8
E 500654080
F 54 C
G 0
```

</details>

> [!SOLUTION] Show solution
> 1. **A prints `25`.** `*` and `/` bind tighter than `+` and `-`, and operators of one level group from left to right ([precedence](/java-operators-and-expressions#precedence)):
>
>    $$
>    \begin{aligned}
>    &5 + 10 \cdot 15 / 5 - 10\\
>    &= 5 + 150 / 5 - 10\\
>    &= 5 + 30 - 10 = 25.
>    \end{aligned}
>    $$
>
> 2. **B prints `6.0 7.0`.** In the first expression `7 / 2` is an `int` division that gives 3, and only then does `3 * 2.0` become a `double`. In the second, `7 / 2.0` is already 3.5, and doubling it gives 7.0. Promotion happens operator by operator ([arithmetic](/java-operators-and-expressions#arithmetic)).
> 3. **C prints `-5 -3 3`.** Integer division truncates toward zero, so $-23 / 4 = -5.75$ becomes $-5$. The remainder is whatever makes $(a / b) \cdot b + a \,\%\, b = a$ hold, so it takes the sign of the dividend ([the remainder](/java-operators-and-expressions#remainder)):
>
>    $$
>    \begin{aligned}
>    -5 \cdot 4 + (-3) &= -23,\\
>    -5 \cdot (-4) + 3 &= 23.
>    \end{aligned}
>    $$
>
> 4. **D prints `8`.** The operands of `+` run from left to right. `i++` produces the old value 3 and sets `i` to 4; `++i` then sets `i` to 5 and produces 5. The sum 8 is assigned last, so it overwrites both increments ([evaluation order](/java-operators-and-expressions#evaluation-order)).
> 5. **E prints `500654080`.** All five factors are `int`, so the product is computed in 32 bits and wraps before the assignment widens it to `long`. The true product is 86,400,000,000, and the kept low 32 bits are
>
>    $$
>    \begin{aligned}
>    &86{,}400{,}000{,}000 - 20 \cdot 2^{32}\\
>    &= 500{,}654{,}080.
>    \end{aligned}
>    $$
>
>    Writing the first factor as `24L` makes every multiplication a `long` one ([overflow](/java-operators-and-expressions#overflow)).
> 6. **F prints `54 C`.** A compound assignment contains a hidden cast back to the type of the variable. `copies += 300` computes the `int` 310 and keeps its low 8 bits, $310 - 256 = 54$. `grade += 2` turns the code of `'A'` into the code of `'C'` and stays a `char` ([compound assignment](/java-operators-and-expressions#compound-assignment)).
> 7. **G prints `0`.** `var total = 0` gives `total` the type `int`, because the type comes from the initializer. Each `total += 0.5` computes the `double` 0.5 and casts it back to `int`, which truncates it to 0. The line combines [var](/var-type-inference#literals) with the hidden cast of line F.

> [!DEEPER] Going deeper
> Lines E, F and G compile without a word from javac by default. Since Java 20, `javac -Xlint:lossy-conversions` warns about compound assignments such as `copies += 300` that may lose information, and `Math.multiplyExact` turns the silent wrap of line E into an `ArithmeticException`. A useful habit for line E is to look at the type of the first operand of a long product: Java multiplies from left to right, so `24L * 60 * 60 * 1000 * 1000` is a `long` product from its first step, while `24 * 60 * 60 * 1000 * 1000L` happens to be right only because the `int` partial product 86,400,000 still fits. `60 * 60 * 1000 * 1000 * 24L` wraps at its third multiplication, because 3,600,000,000 is too big for an `int`, and prints -16679215104.

<Quiz id="q1" />

## Shifts and bit patterns {#shift-puzzles}

The second set tests [the shift operators](/java-operators-and-expressions#shifts). Remember that `-16` in 32-bit two's complement is 28 ones followed by `0000`.

```java title="Shifts.java"
public class Shifts {
    public static void main(String[] args) {
        System.out.println("A " + (-16 >> 2) + " " + (-16 >>> 28));
        System.out.println("B " + Integer.toBinaryString(-16 >>> 2).length());
        System.out.println("C " + (1 << 35) + " " + (1L << 35) + " " + (1 << 32));
        System.out.println("D " + (1 << -1) + " " + (64 >> -31));
        System.out.println("E " + (2 + 3 << 1 + 1));
        byte flags = -16;
        flags >>>= 2;
        System.out.println("F " + flags);
    }
}
```

<details><summary>Output</summary>

```text output-of="Shifts"
A -4 15
B 30
C 8 34359738368 1
D -2147483648 32
E 20
F -4
```

</details>

> [!SOLUTION] Show solution
> 1. **A prints `-4 15`.** `>>` copies the sign bit into the vacated places, so a negative number stays negative and `-16 >> 2` is $-16 / 4 = -4$. `>>>` fills with zeros. Shifting right by 28 moves the four leading ones of `-16` to the bottom and leaves 1111, which is 15.
> 2. **B prints `30`.** `-16 >>> 2` is $2^{30} - 4 = 1073741820$: two zeros, 28 ones and two zeros. `Integer.toBinaryString` leaves out leading zeros, so 30 digits remain.
> 3. **C prints `8 34359738368 1`.** For an `int`, only the low five bits of the count are used (Figure 1). $35 \mathbin{\&} 31 = 3$, so `1 << 35` is 8, and $32 \mathbin{\&} 31 = 0$, so `1 << 32` leaves 1 unchanged. A `long` uses the low six bits, so `1L << 35` really shifts by 35 and gives $2^{35} = 34359738368$.
> 4. **D prints `-2147483648 32`.** The mask also applies to negative counts. The low five bits of $-1$ are 11111, which is 31, so `1 << -1` is `1 << 31`, the value `Integer.MIN_VALUE`. The low five bits of $-31$ are 00001, so `64 >> -31` is `64 >> 1`, which is 32. Thinking of the rule as `n % 32` gives the wrong answer here, because `-1 % 32` is $-1$ while `-1 & 31` is 31.
> 5. **E prints `20`.** `+` binds tighter than `<<`, so the line means `(2 + 3) << (1 + 1)`, which is $5 \cdot 2^2 = 20$ ([precedence](/java-operators-and-expressions#precedence)).
> 6. **F prints `-4`.** A `byte` is promoted to `int` before the shift. `-16 >>> 2` gives 1073741820 as in line B, and the hidden cast of `>>>=` keeps the low 8 bits, 11111100, which is $-4$. On a `byte` the unsigned shift seems to act like `>>`. To treat the byte as unsigned, mask it first: `(flags & 0xFF) >>> 2`.

![Two rows. The shift count 35 is written as 001 followed by the highlighted bits 00011, and the arrow says shift 3. The count −1 is written as 111 followed by the highlighted bits 11111, and the arrow says shift 31. A note says a long shift uses the low six bits.](figures/shift-mask.svg)

*Figure 1. Java keeps only the low five bits of an `int` shift count, so 35 acts as 3 and −1 acts as 31.*

<Quiz id="q2" />

## Casts and conversions {#cast-puzzles}

The third set tests [widening and narrowing](/basics-of-java-for-c-programmers#conversions). Before you predict, sort each conversion: a widening one happens on its own and may still round, and a narrowing one needs a cast and follows exact rules.

```java title="Casts.java"
public class Casts {
    public static void main(String[] args) {
        System.out.println("A " + (int) 9.99 + " " + (int) -9.99);
        System.out.println("B " + (int) Long.MAX_VALUE + " " + (int) 3_000_000_000L);
        System.out.println("C " + (float) 12345.6789);
        int members = 123_456_789;
        float approx = members;
        System.out.println("D " + (members == approx) + " " + (int) approx);
        System.out.println("E " + (byte) 130 + " " + (char) ('A' + 2) + " " + ('A' + 2));
        System.out.println("F " + (long) 1e19 + " " + (int) Float.NaN);
    }
}
```

<details><summary>Output</summary>

```text output-of="Casts"
A 9 -9
B -1 -1294967296
C 12345.679
D true 123456792
E -126 C 67
F 9223372036854775807 0
```

</details>

> [!SOLUTION] Show solution
> 1. **A prints `9 -9`.** Converting a `double` to an `int` is a narrowing conversion, which is why it needs the cast. It cuts off the fraction toward zero, so neither value is rounded to the nearest integer ([narrowing](/basics-of-java-for-c-programmers#narrowing)).
> 2. **B prints `-1 -1294967296`.** A `long` cast to `int` keeps the low 32 bits. `Long.MAX_VALUE` ends in 32 ones, which read as $-1$. For three billion the kept bits read as a negative number:
>
>    $$
>    \begin{aligned}
>    &3{,}000{,}000{,}000 - 2^{32}\\
>    &= -1{,}294{,}967{,}296.
>    \end{aligned}
>    $$
>
> 3. **C prints `12345.679`.** A `float` has a 24-bit significand, about seven significant decimal digits. The cast rounds to the nearest `float`, and printing shows the shortest decimal that identifies that `float`, which is 12345.679.
> 4. **D prints `true 123456792`.** Assigning an `int` to a `float` is widening, so no cast is needed, but it rounds. Between $2^{26}$ and $2^{27}$ neighbouring floats are 8 apart, and the nearest one to 123,456,789 is 123,456,792. The comparison then promotes `members` to `float` as well, so both sides are the same rounded value and `==` reports true, although the two variables do not hold the same number ([widening](/basics-of-java-for-c-programmers#widening)).
> 5. **E prints `-126 C 67`.** A `byte` keeps the low 8 bits, and 130 is above 127, so it reads as $130 - 256 = -126$. `'A' + 2` is the `int` 67, since `char` operands are promoted to `int`; the cast turns 67 back into the character `C` ([promotion](/basics-of-java-for-c-programmers#promotion)).
> 6. **F prints `9223372036854775807 0`.** A floating-point value beyond the range of the target stops at the nearest limit, so $10^{19}$ becomes `Long.MAX_VALUE`, and NaN becomes 0. C calls both conversions undefined behaviour; Java defines them.

Casts on references follow a different rule, which the [boxing puzzles](#boxing-puzzles) test: a reference cast checks the class of the object and never converts a value.

<Quiz id="q3" />

## Floating point and BigDecimal {#money-puzzles}

The fourth set tests [dates, money and big numbers](/dates-money-and-big-numbers): why `double` is the wrong type for rupees and paise, and the corners of `BigDecimal` that catch people who switch to it.

```java title="Money.java"
import java.math.BigDecimal;
import java.math.RoundingMode;

public class Money {
    public static void main(String[] args) {
        System.out.println("A " + (0.1 + 0.2) + " " + (1.10 - 1.00));
        BigDecimal two = new BigDecimal("2.0");
        BigDecimal twoAgain = new BigDecimal("2.00");
        System.out.println("B " + two.equals(twoAgain) + " " + two.compareTo(twoAgain));
        System.out.println("C " + new BigDecimal(0.1));
        System.out.println("D " + BigDecimal.valueOf(0.1));
        BigDecimal fine = new BigDecimal("2.5");
        System.out.println("E " + fine.setScale(0, RoundingMode.HALF_UP)
                + " " + fine.setScale(0, RoundingMode.HALF_EVEN));
        System.out.println("F " + 1.0 / 0 + " " + (0.0 / 0 == 0.0 / 0));
        try {
            System.out.println(BigDecimal.ONE.divide(new BigDecimal(3)));
        } catch (ArithmeticException e) {
            System.out.println("G " + e.getMessage());
        }
    }
}
```

<details><summary>Output</summary>

```text output-of="Money"
A 0.30000000000000004 0.10000000000000009
B false 0
C 0.1000000000000000055511151231257827021181583404541015625
D 0.1
E 3 2
F Infinity false
G Non-terminating decimal expansion; no exact representable decimal result.
```

</details>

> [!SOLUTION] Show solution
> 1. **A shows the binary rounding of decimals.** The literals 0.1, 0.2 and 1.10 have no exact binary form, so each `double` holds the nearest binary fraction (1.00 is exact). Their sum and difference land slightly away from the doubles nearest to 0.3 and 0.1, and printing shows the shortest decimal that identifies the result, which exposes the error ([know your floats](/know-your-floats-better), [why double cannot hold money](/dates-money-and-big-numbers#double-money)).
> 2. **B prints `false 0`.** `BigDecimal.equals` compares the value and the scale: 2.0 has scale 1 and 2.00 has scale 2, so they are unequal. `compareTo` compares only the numeric value and returns 0. A `HashSet` uses `equals` and would keep both numbers, which surprises code that treats amounts as keys ([equals versus compareTo](/dates-money-and-big-numbers#bigdecimal)).
> 3. **C prints the exact value of the `double` 0.1.** `new BigDecimal(double)` takes the binary value it is given and converts it exactly, all 55 decimal places of it. The conversion itself is exact, and its digits show the error that was already in the `double`.
> 4. **D prints `0.1`.** `BigDecimal.valueOf(double)` goes through the shortest decimal string of the `double`, which is `"0.1"`. For money, `new BigDecimal("0.1")` from a string says what is meant ([constructing from a string or from a double](/dates-money-and-big-numbers#bigdecimal)).
> 5. **E prints `3 2`.** Both modes turn 2.5 into a whole number and differ only on a tie. `HALF_UP` sends a tie away from zero, to 3. `HALF_EVEN`, the banker's rounding, sends a tie to the even neighbour, which is 2; over many amounts its ties go up and down equally often ([rounding modes](/dates-money-and-big-numbers#rounding)).
> 6. **F prints `Infinity false`.** Floating-point division by zero follows IEEE 754: $1.0 / 0$ is `Infinity`, and $0.0 / 0$ is NaN, which is unequal to everything, itself included. The same division on two `int` values throws an `ArithmeticException`.
> 7. **G prints the message of an `ArithmeticException`.** `divide` without a scale must return the exact quotient, and $1/3$ has no finite decimal expansion. Give it a scale and a rounding mode, as in `divide(three, 4, RoundingMode.HALF_EVEN)`, which returns 0.3333 ([division needs a rule](/dates-money-and-big-numbers#rounding)).

<Quiz id="q4" />

## Strings: identity, the pool and immutability {#string-puzzles}

The fifth set tests [arrays, strings and StringBuilder](/arrays-strings-and-stringbuilder-in-java). Most lines turn on one question: is the result an object that already exists in the string pool, or a new object made at run time?

```java title="Strings.java"
public class Strings {
    public static void main(String[] args) {
        String hello = "Hello";
        String part = "Hel";
        final String fixed = "Hel";
        System.out.println("A " + (hello == "Hel" + "lo") + " " + (hello == part + "lo"));
        System.out.println("B " + (hello == fixed + "lo") + " " + (hello == (part + "lo").intern()));
        String copy = new String("Hello");
        System.out.println("C " + (hello == copy) + " " + hello.equals(copy));
        String lang = "java";
        lang.toUpperCase();
        System.out.println("D " + lang);
        System.out.println("E " + "a,b,,c,,".split(",").length + " " + "a.b.c".split(".").length);
        StringBuilder left = new StringBuilder("ab");
        StringBuilder right = new StringBuilder("ab");
        System.out.println("F " + left.equals(right) + " " + left.toString().equals(right.toString()));
        System.out.println("G " + 1 + 2 + " " + (1 + 2 + 'a' + "b"));
    }
}
```

<details><summary>Output</summary>

```text output-of="Strings"
A true false
B true true
C false true
D java
E 4 0
F false true
G 12 100b
```

</details>

> [!SOLUTION] Show solution
> 1. **A prints `true false`.** `"Hel" + "lo"` is a constant expression. The compiler joins it, and every string constant is placed in the pool, so it is the same object as the literal in `hello`. `part + "lo"` involves an ordinary variable, so it is computed at run time and produces a new object (Figure 2, [the string pool](/arrays-strings-and-stringbuilder-in-java#pool)).
> 2. **B prints `true true`.** `fixed` is a `final` variable initialized with a constant, which makes it a constant variable, so `fixed + "lo"` is again a constant expression and is joined by the compiler. `intern()` returns the pooled string with the same contents, which is the object `hello` refers to.
> 3. **C prints `false true`.** `new String(...)` always creates a new object, so `==` is false while `equals` compares the characters.
> 4. **D prints `java`.** Strings are immutable. `toUpperCase` returns a new string, and the line throws it away; `lang = lang.toUpperCase();` keeps it ([immutability](/arrays-strings-and-stringbuilder-in-java#immutability)).
> 5. **E prints `4 0`.** `split` drops trailing empty strings, so `"a,b,,c,,"` gives `a`, `b`, an empty string and `c`. The argument of `split` is a regular expression, and `.` matches any character: every character of `"a.b.c"` is a separator, all pieces are empty, all of them are trailing, and none remain. `split("\\.")` gives the three letters ([split and its edge cases](/arrays-strings-and-stringbuilder-in-java#split)).
> 6. **F prints `false true`.** `StringBuilder` does not override `equals`, so it inherits the identity test of `Object`. Compare the contents, for example with `toString().equals(...)` ([StringBuilder](/arrays-strings-and-stringbuilder-in-java#stringbuilder)).
> 7. **G prints `12 100b`.** String `+` groups from left to right. `"G " + 1` is already a string, so the 2 is appended as text. Inside the parentheses the first two operands are numbers: $1 + 2 = 3$, then $3 + 97 = 100$ because the `char` `'a'` is promoted to its code, and only then does `"b"` turn the sum into text ([string concatenation](/java-operators-and-expressions#string-concat)).

![Six expressions on the left. hello, "Hel" + "lo", fixed + "lo" and (part+"lo").intern() all point to one "Hello" object in the string pool. part + "lo" points to a separate "Hello" object on the heap, and copy points to a third.](figures/string-pool.svg)

*Figure 2. The four expressions on top reach the single pooled "Hello"; the last two make new objects.*

`String` is also a `final` class, which is one reason its immutability can be trusted: no subclass can add a method that changes the characters. The [compile puzzles](#compile-puzzles) include an attempt to extend it.

> [!DEEPER] Going deeper
> Only compile-time constants are joined by javac and pooled. Since Java 9, a run-time concatenation such as `part + "lo"` compiles to an `invokedynamic` call that the JVM links to a concatenation strategy on first use (JEP 280), and the result is always a fresh object. The pool itself lives on the heap and is garbage-collected like other objects. Calling `intern()` on every string to make `==` work is a known anti-pattern: it costs a hash-table lookup per call and still breaks the moment one string skips the call.

<Quiz id="q5" />

## Boxing and unboxing {#boxing-puzzles}

The sixth set tests [wrapper classes and autoboxing](/basics-of-java-for-c-programmers#boxing) and [the Integer cache](/basics-of-java-for-c-programmers#integer-cache). For each line, decide where the compiler inserts `Integer.valueOf` or `intValue`.

```java title="Boxing.java"
public class Boxing {
    static Integer bonus;                    // a field, so it starts as null

    public static void main(String[] args) {
        Integer a = 100, b = 100, c = 1000, d = 1000;
        System.out.println("A " + (a == b) + " " + (c == d) + " " + (c == 1000));
        Long total = 0L;
        System.out.println("B " + total.equals(0) + " " + total.equals(0L));
        Object picked = true ? Integer.valueOf(1) : Double.valueOf(2.0);
        System.out.println("C " + picked);
        Number amount = 10.0;
        try {
            Integer whole = (Integer) amount;
            System.out.println("D " + whole);
        } catch (ClassCastException e) {
            System.out.println("D ClassCastException: amount is a " + amount.getClass().getSimpleName());
        }
        try {
            int pay = 500 + bonus;
            System.out.println("E " + pay);
        } catch (NullPointerException e) {
            System.out.println("E " + e.getMessage());
        }
    }
}
```

<details><summary>Output</summary>

```text output-of="Boxing"
A true false true
B false true
C 1.0
D ClassCastException: amount is a Double
E Cannot invoke "java.lang.Integer.intValue()" because "Boxing.bonus" is null
```

</details>

> [!SOLUTION] Show solution
> 1. **A prints `true false true`.** Autoboxing calls `Integer.valueOf`, which returns cached objects for −128 to 127. Both 100s are the same cached object; each 1000 is a new object in a default JVM, so `==` compares two different references. The language guarantees the cache only for −128 to 127, and HotSpot's upper bound can be raised with `-XX:AutoBoxCacheMax`, so `==` on boxed values outside that range is unspecified and code must use `equals`. In `c == 1000` one operand is a primitive, so `c` is unboxed and the numbers are compared.
> 2. **B prints `false true`.** `total.equals(0)` boxes the `int` 0 to an `Integer`, and `Long.equals` returns true only for another `Long`. `equals(0L)` boxes a `Long` and succeeds.
> 3. **C prints `1.0`.** The condition picks the `Integer`, yet the result is a `Double`. When both branches of `?:` are numeric but have different types, boxed or not, the whole expression gets one numeric type by binary numeric promotion. Both branches are unboxed, `int` and `double` promote to `double`, the chosen 1 becomes 1.0, and that value is boxed again for the `Object` variable (Figure 3, [the conditional operator](/java-operators-and-expressions#ternary)).
> 4. **D prints the `ClassCastException` branch.** `Number amount = 10.0` boxes a `Double`. A cast on a reference only checks the class of the object, and a `Double` is not an `Integer`, so the cast fails at run time. `amount.intValue()` would convert the value.
> 5. **E prints the helpful `NullPointerException` message.** A static field of type `Integer` starts as `null`, and `500 + bonus` unboxes it by calling `bonus.intValue()`. Since Java 14 the JVM can describe what was null, and since Java 15 it does so by default, naming the field `Boxing.bonus`. The usual real-world source is a map lookup that finds no entry.

![Four boxes in a column joined by arrows: operands Integer 1 and Double 2.0; both unboxed to int 1 and double 2.0; promoted to one type, double 1.0; boxed for the Object, Double 1.0.](figures/ternary-boxing.svg)

*Figure 3. How line C turns the chosen `Integer` 1 into a `Double` 1.0.*

> [!DEEPER] Going deeper
> The rule behind line C is the classification of conditional expressions. If both branches are of numeric type (primitive or boxed), it is a numeric conditional and follows binary numeric promotion. The one exception is two branches of the same type: `flag ? owedA : owedB` with two `Integer` branches has type `Integer`, nothing is unboxed, and a null branch passes through without an exception. If one branch is a boxed type and the other a primitive of the same kind, the result is the primitive, which is why `Integer due = flag ? owed : 0;` throws when `owed` is null even though the target is an `Integer`. Only when neither rule applies, for example `Integer` against `String`, is it a reference conditional, and then nothing is unboxed. Casting the first branch to `Object` turns line C into a reference conditional, and it then prints 1.

<Quiz id="q6" />

## References, arrays and final {#reference-puzzles}

The seventh set tests [references](/basics-of-java-for-c-programmers#references), [passing arguments by value](/java-control-flow-and-methods#pass-by-value) and the meaning of [`final` on a field](/introduction-to-classes-objects-in-java#final). A small `Shelf` class keeps the number of copies of three books, numbers 101, 102 and 103, in a private array.

```java title="References.java"
import java.util.Arrays;

class Shelf {
    private final int[] copies = {3, 1, 4};      // copies of books 101, 102 and 103

    int[] getCopies() { return copies; }

    int[] getCopiesSafely() { return Arrays.copyOf(copies, copies.length); }
}

public class References {
    static void reset(int[] counts) {
        counts[0] = 0;
        counts = new int[] {9, 9};
    }

    public static void main(String[] args) {
        Shelf shelf = new Shelf();
        shelf.getCopiesSafely()[1] = 7;
        System.out.println("A " + Arrays.toString(shelf.getCopies()));
        shelf.getCopies()[1] = 7;
        System.out.println("B " + Arrays.toString(shelf.getCopies()));
        int[] counts = {5, 6};
        reset(counts);
        System.out.println("C " + Arrays.toString(counts));
        int[] first = {1, 2}, second = {1, 2};
        System.out.println("D " + (first == second) + " " + first.equals(second)
                + " " + Arrays.equals(first, second));
    }
}
```

<details><summary>Output</summary>

```text output-of="References"
A [3, 1, 4]
B [3, 7, 4]
C [0, 6]
D false false true
```

</details>

> [!SOLUTION] Show solution
> 1. **A prints `[3, 1, 4]`.** `getCopiesSafely` returns a new array with the same numbers, and the assignment changes only that copy (Figure 4, top).
> 2. **B prints `[3, 7, 4]`.** `getCopies` returns the reference stored in the private field, so the caller changes the shelf's own array. `private` hides the name of the field, and `final` stops the field from being pointed at another array; neither protects the elements. Return a copy, as `getCopiesSafely` does, or an unmodifiable view once you meet [collections](/collections-in-java).
> 3. **C prints `[0, 6]`.** Java passes every argument by value, and the value of an array variable is a reference. `counts[0] = 0` follows the copied reference to the caller's array and changes it. `counts = new int[] {9, 9}` changes only the parameter, a local variable of `reset`, and the caller never sees the new array.
> 4. **D prints `false false true`.** `first` and `second` are two array objects, so `==` is false. Arrays do not override `equals`, so `first.equals(second)` is the same identity test. `Arrays.equals` compares the elements one by one ([the Arrays class](/arrays-strings-and-stringbuilder-in-java#arrays-class)).

![Top panel, line A: the field copies points to the array 3, 1, 4, and a separate safe copy holds 3, 7, 4. Bottom panel, line B: the field copies and the result of getCopies() point to one array that now holds 3, 7, 4.](figures/array-aliasing.svg)

*Figure 4. A defensive copy protects the shelf; a returned reference shares its array.*

<Quiz id="q7" />

## Does it compile? {#compile-puzzles}

The last set mixes conversions, `final` and `var`. Each item below is the body of `main` in a class of its own (the `String` item is a whole file). Decide whether it compiles, and for the ones that do not, say why.

1. `byte b = 10; b = b * 2;`
2. `byte b = 10; b *= 2;`
3. `final int ten = 10; byte b = ten;`
4. `long big = 3_000_000_000;`
5. `var count = 10; count = 2.5;`
6. `var nothing = null;`
7. `class Title extends String { }`
8. `char grade = 'A' + 1;`
9. `char grade = 'A'; char next = grade + 1;`

<details><summary>javac's verdicts</summary>

```text output-of="compile_puzzles"
Puzzle1.java:4: error: incompatible types: possible lossy conversion from int to byte
Puzzle2.java compiles
Puzzle3.java compiles
Puzzle4.java:3: error: integer number too large
Puzzle5.java:4: error: incompatible types: possible lossy conversion from double to int
Puzzle6.java:3: error: cannot infer type for local variable nothing
Puzzle7.java:1: error: cannot inherit from final String
Puzzle8.java compiles
Puzzle9.java:4: error: incompatible types: possible lossy conversion from int to char
```

</details>

> [!SOLUTION] Show solution
> 1. **Fails.** `b * 2` is an `int`, and assigning an `int` variable expression to a `byte` is narrowing, which needs a cast ([promotion](/basics-of-java-for-c-programmers#promotion)).
> 2. **Compiles.** The compound assignment carries its own cast back to `byte`.
> 3. **Compiles.** `ten` is a constant variable, and a constant `int` expression whose value fits may be assigned to a `byte` without a cast. Remove `final` and the line fails like the first item.
> 4. **Fails.** An integer literal without a suffix is an `int`, and three billion does not fit in one. The error comes from the literal itself, before any conversion; `3_000_000_000L` compiles.
> 5. **Fails.** `var` fixed the type of `count` as `int` from its initializer. The variable is still statically typed, so a `double` cannot be assigned to it ([var declares a static type](/var-type-inference#static-type)).
> 6. **Fails.** `null` has no type that `var` could give the variable, so javac adds "variable initializer is 'null'" to its message ([where var is rejected](/var-type-inference#rejected)).
> 7. **Fails.** `String` is declared `final`, so no class may extend it. A `final` method likewise cannot be overridden ([final fields, methods and classes](/introduction-to-classes-objects-in-java#final)); the second set of gotchas tests what `final` on a field does and does not prevent.
> 8. **Compiles.** `'A' + 1` is a constant expression with the value 66, which fits in a `char`.
> 9. **Fails.** `grade + 1` contains a variable, so it is an ordinary `int` expression, and narrowing it to `char` needs a cast, as in the first item.

<Quiz id="q8" />

## A last puzzle {#last-puzzle}

**Problem.** Predict what these three lines print together, using only rules from this chapter:

```java title="LastPuzzle.java"
public class LastPuzzle {
    public static void main(String[] args) {
        char code = (char) -1;
        Integer boxed = (int) code;
        System.out.println(boxed + " " + (boxed == 65535) + " " + (boxed == Integer.valueOf(65535)));
    }
}
```

> [!SOLUTION] Show solution
> 1. A cast to `char` keeps the low 16 bits and reads them as unsigned, because `char` is Java's only unsigned type. All 16 bits of $-1$ are ones, so `code` holds
>
>    $$
>    2^{16} - 1 = 65535.
>    $$
>
> 2. `(int) code` widens that to the `int` 65535, and the assignment boxes it with `Integer.valueOf`. The value is far outside the cache, so `boxed` refers to a new object.
> 3. In `boxed == 65535` one operand is a primitive, so `boxed` is unboxed and the numbers are equal: true.
> 4. In `boxed == Integer.valueOf(65535)` both operands are references, and the second call creates another object, as a default JVM does outside the guaranteed cache, so `==` is false. The line prints `65535 true false`.

<details><summary>Output</summary>

```text output-of="LastPuzzle"
65535 true false
```

</details>

The [second set of gotchas](/java-gotchas-objects-and-exceptions) moves from expressions to objects: initialization order, overloading against overriding, hiding, `equals` and `hashCode`, and the ways `finally` can change what a method returns.
