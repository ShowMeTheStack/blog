---
title: "Switch Expressions and Type Patterns"
slug: "switch-and-pattern-matching"
date: "2026-12-14"
updated: "2026-12-14"
description: "How switch became an expression with arrows, yield and exhaustiveness, how type patterns replace the instanceof-and-cast idiom, and the rules for pattern switches: guards, case null, dominance, exhaustiveness and MatchException."
tags: [java, switch, switch-expressions, yield, pattern-matching, instanceof, guards, exhaustiveness, sealed, matchexception]
series: "Java"
series_order: 51
teaches: [switch-expressions-and-yield, pattern-matching-switch, guarded-patterns, case-null, pattern-dominance, matchexception, instanceof-pattern-matching]
mentions: [if-switch-switch-expressions, enum-switch, sealed-classes, sealed-interfaces-with-records, exhaustiveness-checking, records, record-patterns, effectively-final-capture, unnamed-variables-and-patterns, primitive-type-patterns, typeswitch-bootstrap, pattern-contexts]
prerequisites: [if-switch-switch-expressions, records, sealed-classes]
merged_from: []
---

[Records](/java-records) give Java types that say exactly what data they carry, and [sealed types](/sealed-types) give it closed sets of alternatives. A program also has to take such values apart again: find out which alternative it holds and read its parts. For most of Java's history the tools for that were `instanceof`, a cast, and a `switch` statement limited to integers, strings and enums. This chapter covers what replaced them. The replacements arrived in steps: switch expressions in Java 14, pattern matching for `instanceof` in Java 16, and pattern matching for `switch` in Java 21. They share one idea. The compiler checks the case analysis, so it reports a case that can never be chosen and a value that no case handles.

Patterns that take a record apart into its components, the unnamed pattern `_` and patterns over primitive types are the subject of the [next chapter](/record-and-unnamed-patterns). Three examples in this chapter use a record pattern, and each one is explained where it appears.

**Prerequisites:** [the switch statement and arrow labels](/java-control-flow-and-methods#switch), [records](/java-records) and [sealed types](/sealed-types).

## Switch expressions {#switch-expressions}

The classic `switch` statement has two flaws, both inherited from C. Control falls through from one case into the next unless a `break` stops it, and the statement produces no value, so every branch has to assign a variable declared before the switch. The method in the box below shows both. Code 2 should give "medium", but its branch has no `break`, so control runs on into case 3 and the method returns "large". The compiler accepts this silently; it warns only when the option `-Xlint:fallthrough` is given.

<details><summary>The classic statement with a missing break</summary>

```java id="fallthrough"
    static String sizeOf(int code) {
        String size;
        switch (code) {
            case 1:
                size = "small";
                break;
            case 2:
                size = "medium";          // no break: falls through
            case 3:
                size = "large";
                break;
            default:
                size = "unknown";
        }
        return size;
    }
```

Calling it for the codes 1 to 4 prints:

```text id="fallthrough-out" output-of="fallthrough"
1 -> small
2 -> large
3 -> large
4 -> unknown
```

</details>

Java 14 made **switch expressions** a standard feature (JEP 361), after previews in Java 12 and 13, and [control flow](/java-control-flow-and-methods#switch-expressions) introduced them for simple values. Here is the same method in the new form, followed by a method that gives several constants one result:

```java id="switch-arrow"
    static Size sizeOf(int code) {
        return switch (code) {
            case 1 -> Size.SMALL;
            case 2 -> Size.MEDIUM;
            case 3 -> Size.LARGE;
            default -> throw new IllegalArgumentException("" + code);
        };
    }

    static int daysIn(Month month, boolean leapYear) {
        return switch (month) {
            case FEBRUARY -> leapYear ? 29 : 28;
            case APRIL, JUNE, SEPTEMBER, NOVEMBER -> 30;
            default -> 31;
        };
    }
```

Three things changed. First, the `switch` is an expression: it has a value, and `sizeOf` returns that value directly. Second, each case is a **switch rule**, written `case ... ->`, and a rule never falls through; exactly one right-hand side runs. Third, the right-hand side is an expression, a block or a `throw` statement. The `default` rule above throws, which lets the method reject a bad code without inventing a dummy value of type `Size`.

A rule can list several constants separated by commas, as `daysIn` does for the four months with 30 days. This replaces the stacked `case` labels that were the one legitimate use of fall-through. The call `daysIn(Month.FEBRUARY, true)` gives 29, and `daysIn(Month.JUNE, false)` gives 30.

## Exhaustive switch expressions {#exhaustive}

A switch expression must produce a value for every possible input, so the compiler requires its cases to be **exhaustive**. For an `int` or a `String` selector that means a `default` rule. For an enum it is enough to list every constant, and then it is better to write no `default` at all. The `price` method below handles `SMALL`, `MEDIUM` and `LARGE` and has no `default`. If it is written without the `MEDIUM` case, or if someone later adds a constant to `Size`, javac stops with "the switch expression does not cover all possible input values".

<details><summary>The exhaustive enum switch, and the error for a missing constant</summary>

```java id="exhaustive"
    static String price(Size size) {          // no default needed
        return switch (size) {
            case SMALL -> "2.50";
            case MEDIUM -> "3.20";
            case LARGE -> "3.90";
        };
    }
```

```java id="enum-missing"
    static String price(Size size) {
        return switch (size) {
            case SMALL -> "2.50";
            case LARGE -> "3.90";
        };
    }
```

```text id="enum-missing-err" output-of="enumnotexhaustive"
EnumNotExhaustive.java:10: error: the switch expression does not cover all possible input values
        return switch (size) {
               ^
```

</details>

With a `default` the incomplete version would have compiled, and the new constant would have received whatever the `default` returns, which is rarely the right price. Leaving the `default` out hands the question "did I handle every case?" to the compiler. That idea, the compiler checking a case analysis, is the one [sealed types](/sealed-types#exhaustive) rely on, and it runs through the rest of the chapter. [The last section](#match-exception) shows what happens when the enum changes after the switch was compiled.

## Blocks and yield {#yield}

When a case needs more than one expression, its right-hand side is a block, and the block hands its value to the switch with `yield`:

```java id="yield"
    static int level(String text) {
        return switch (text.strip().toLowerCase()) {
            case "low", "l" -> 1;
            case "high", "h" -> 3;
            default -> {
                int n = Integer.parseInt(text.strip());
                if (n < 1 || n > 3) {
                    throw new IllegalArgumentException("level " + n);
                }
                yield n;
            }
        };
    }
```

`level` accepts a word or a digit. The selector `text.strip().toLowerCase()` is computed once, so `level(" High")` matches `"high"` and gives 3. Any other text reaches the `default` block, which parses it, rejects numbers outside the range 1 to 3 and yields the number, so `level("2")` gives 2.

`yield` is to a switch expression what `return` is to a method, and the compiler checks that every path through the block either yields a value or throws. A block that only prints a message is rejected with "switch rule completes without providing a value". A `return` inside a switch expression is an error as well ("attempt to return out of a switch expression"). The expression must complete with a value, and leaving the whole method from the middle of an expression would skip that. For the same reason `break` and `continue` cannot jump from inside a switch expression to an enclosing loop.

<details><summary>A block without yield, and the compiler's message</summary>

```java id="missing-yield"
    static int level(String text) {
        return switch (text) {
            case "low" -> 1;
            case "high" -> 3;
            default -> {
                System.out.println("unknown level " + text);
            }
        };
    }
```

```text id="missing-yield-err" output-of="missingyield"
MissingYield.java:13: error: switch rule completes without providing a value
            }
            ^
  (switch rules in switch expressions must either provide a value or throw)
```

</details>

> [!DEEPER] Going deeper
> `yield` is a contextual keyword. It has its special meaning only as a statement inside a switch expression, so older code with a variable named `yield` still compiles. An unqualified call to a method named `yield` does not, because `yield(x);` now reads as a yield statement. Inside a subclass of `Thread`, a bare `yield()` must therefore be written `Thread.yield()`.

## The colon form and arrow statements {#colon-form}

The old colon form still exists, and it may be used in a switch expression too, as the `kind` method in the box below does. Fall-through then works as it always did, and each group ends with `yield` where a statement would have `break`. Two restrictions apply to every switch. One switch cannot mix the two forms ("different case kinds used in the switch"), and a constant may appear in only one label ("duplicate case label"). New code rarely has a reason to use colons.

Arrows also work in switch statements, and they bring the same guarantee there: no fall-through. A statement over an enum, a string or an integer still need not be exhaustive. The `restock` method handles two of the three sizes, and its empty `default` could be left out without an error.

<details><summary>A colon-form switch expression, an arrow statement, and the program's output</summary>

```java id="colon"
    static String kind(char c) {
        return switch (c) {
            case 'a', 'e', 'i', 'o', 'u':
                yield "vowel";
            case ' ':
                yield "space";
            default:
                boolean letter = Character.isLetter(c);
                yield letter ? "consonant" : "other";
        };
    }

    static void restock(Size size) {
        switch (size) {
            case SMALL -> System.out.println("order 10 small");
            case LARGE -> {
                System.out.println("order 5 large");
                System.out.println("  and check the freezer");
            }
            default -> { }         // a statement need not be exhaustive
        }
    }
```

The program's `main` calls the methods of this section and the two before it:

```text id="switch-out" output-of="switchexpressions"
MEDIUM 3.90
29 30
3 2
vowel consonant other
order 5 large
  and check the freezer
java.lang.IllegalArgumentException: 9
```

</details>

The arrow statement is the right replacement for almost every classic switch statement in older code. The switch expression replaces the habit of declaring a variable and assigning it in every branch.

<Quiz id="q1" />

## Pattern matching for instanceof {#instanceof}

The second weakness of classic type tests is the cast that always follows them. A Java 8 method that weighs an object tests `o instanceof String`, then declares `String s = (String) o`, and only then uses `s`. The type is written twice, and nothing stops the cast from naming a different type than the test. Since Java 16 the test and the cast are one step:

```java id="weight-pattern"
    static int weight(Object o) {
        if (o instanceof String s) {
            return s.length();
        }
        if (o instanceof Collection<?> c) {
            return c.size();
        }
        return 1;
    }
```

`String s` after `instanceof` is a **type pattern**. A pattern does two things at once. It tests the value (is it a `String`?), and if the test succeeds it binds the value, already converted to the tested type, to a new **binding variable**, here `s`. If the test fails, nothing is bound. That was the whole change in Java 16 (JEP 394, after previews in Java 14 and 15), and it removes the cast from nearly every `equals` method.

<details><summary>The same method before Java 16</summary>

```java id="weight-cast"
    static int weight(Object o) {
        if (o instanceof String) {
            String s = (String) o;
            return s.length();
        }
        if (o instanceof Collection) {
            Collection<?> c = (Collection<?>) o;
            return c.size();
        }
        return 1;
    }
```

</details>

## Flow scoping {#flow-scoping}

An ordinary local variable is in scope from its declaration to the end of its block. A binding variable is in scope wherever the compiler can prove that the pattern matched, a rule called **flow scoping**. It makes binding variables available in the places where they read naturally:

```java id="flow"
    static boolean isWord(Object o) {
        return o instanceof String s
                && !s.isEmpty()
                && s.chars().allMatch(Character::isLetter);
    }

    static int port(Object o) {
        if (!(o instanceof String s)) {
            throw new IllegalArgumentException("not text: " + o);
        }
        return Integer.parseInt(s.strip());    // s is in scope here
    }
```

In `isWord`, the right operand of `&&` is evaluated only when the left one is true, so `s` is in scope there. In `port`, the reasoning runs the other way. The body of the `if` throws, so the statement after it can only be reached when the negated test was false, which means the pattern matched. The variable `s` is therefore in scope after the `if`. This guard-clause shape is common: reject what the method cannot handle, then work with the typed value for the rest of the method.

![Three panels of code. Top: return o instanceof String s, then on the next line && !s.isEmpty(); the second line is shaded green because s is in scope on the right of &&. Middle: if (!(o instanceof String s)) { throw ...; } followed by return Integer.parseInt(s.strip()); the last line is shaded green because s is in scope after an if whose body throws. Bottom: if (o instanceof String s || o instanceof StringBuilder) { return s.length(); }; the return line is shaded red because s is not in scope in the body.](figures/flow-scoping.svg)

*Figure 1. Flow scoping: a binding variable exists exactly where the compiler can prove that its pattern matched.*

Where the compiler cannot prove a match, the variable is not in scope. When the condition joins `o instanceof String s` with `||` to `o instanceof StringBuilder`, the body may run because the right operand was true, and then nothing was bound, so `s.length()` in the body fails with "cannot find symbol". The box below also shows an `equals` method that is a single expression, `o instanceof Celsius other` followed by `&&` and a comparison of the degrees, and a loop that walks a chain of exception causes for as long as each cause is an `Exception`.

<details><summary>equals with a pattern, a loop condition with a pattern, and the || error</summary>

```java id="flow-more"
    static final class Celsius {
        private final double degrees;

        Celsius(double degrees) {
            this.degrees = degrees;
        }

        @Override
        public boolean equals(Object o) {
            return o instanceof Celsius other
                    && Double.compare(degrees, other.degrees) == 0;
        }

        @Override
        public int hashCode() {
            return Double.hashCode(degrees);
        }
    }

    static int depth(Throwable t) {           // nested exceptions
        int depth = 0;
        while (t.getCause() instanceof Exception cause) {
            t = cause;
            depth++;
        }
        return depth;
    }
```

The program's `main` checks `isWord("ledger")`, `isWord("x1")` and `isWord(42)`, parses `" 8080 "`, compares two equal temperatures and measures the depth of an exception wrapped twice:

```text id="flow-out" output-of="flowscoping"
true false false
8080
true
2
```

```java id="or-scope"
    static int length(Object o) {
        if (o instanceof String s || o instanceof StringBuilder) {
            return s.length();           // s may not be bound here
        }
        return 0;
    }
```

```text id="or-scope-err" output-of="orscope"
OrScope.java:9: error: cannot find symbol
            return s.length();           // s may not be bound here
                   ^
  symbol:   variable s
  location: class OrScope
```

</details>

<Quiz id="q2" />

## Rules for type patterns {#pattern-rules}

A few more rules complete the picture, and interviewers like to ask about them.

- **Binding variables are ordinary local variables.** They are not implicitly `final`, so the method may reassign them, although it rarely should. Writing the pattern as `final String s` makes the compiler refuse a reassignment.
- **A pattern must be able to succeed.** Testing a value against a type it can never have is a compile-time error. For an `Integer n`, the test `n instanceof String s` is rejected as "incompatible types", because no object is both.
- **Type arguments cannot be tested at run time.** Generic type arguments are erased, so for an `Object o` the test `o instanceof List<String> names` fails to compile with "Object cannot be safely cast to List&lt;String&gt;". The wildcard form `List<?> names` is fine. So is `List<String> names` when the static type is already a `Collection<String>`, because then only the `List` part needs a check at run time, and the type argument follows from the static type.
- **`instanceof` is false for `null`.** A pattern never binds `null`, so a binding variable is never null at the moment it is bound.

<details><summary>The erasure error</summary>

```java id="unchecked"
    static int count(Object o) {
        if (o instanceof List<String> names) {
            return names.size();
        }
        return 0;
    }
```

```text id="unchecked-err" output-of="uncheckedpattern"
UncheckedPattern.java:10: error: Object cannot be safely cast to List<String>
        if (o instanceof List<String> names) {
            ^
```

</details>

A pattern also changes what a wrong guess looks like. A cast `(Integer) amount` on a `Number` that holds a `Double` compiles, and it throws `ClassCastException` at run time. The pattern `amount instanceof Integer whole` compiles too, but it evaluates to `false` and binds nothing. With a separate test and cast the two can name different types; with a pattern there is only one type to name.

> [!DEEPER] Going deeper
> Until Java 21, a pattern that could not fail, such as `s instanceof String t` for a `String s`, was an error, because the test is pointless. Java 21 allows such **unconditional** patterns, mainly for record patterns, where a nested pattern that always matches is useful. Even an unconditional pattern does not match `null`: `instanceof` returns `false` for `null` in every case, and the program in the [section on null](#case-null) prints `false` for `null instanceof String`.

<Quiz id="q3" />

## Pattern matching for switch {#pattern-switch}

Java 21 brought patterns into `switch` (JEP 441), after 4 previews from Java 17 to Java 20. The selector may now have any reference type, and case labels may be patterns. The second method below uses the payment model of Figure 2, a sealed interface with four records. It differs from the model in [sealed types](/sealed-types#records): `Card`, `Transfer` and `Cash` carry their amounts in cents, and a fourth kind, `Voucher`, holds only a code.

```java id="pattern-switch"
    static String describe(Object o) {
        return switch (o) {
            case Integer i -> "an int, " + i;
            case String s -> "a string of length " + s.length();
            case int[] a -> "an int[] of length " + a.length;
            case List<?> list -> "a list of " + list.size();
            default -> "something else: " + o;
        };
    }

    static long cents(Payment payment) {
        return switch (payment) {
            case Card c -> c.cents();
            case Transfer t -> t.cents();
            case Cash c -> c.cents();
            case Voucher v -> 0;
        };
    }
```

Read `describe` as a chain of `instanceof` tests that the compiler writes for you. The cases are tried from top to bottom, and the first one whose pattern matches is chosen. Each binding variable is in scope only in its own case. Array types such as `int[] a` and wildcard types such as `List<?> list` work as they do with `instanceof`. The `default` is needed because `Object` has infinitely many subtypes, and no list of patterns could cover them all. For the argument `42` the method returns `"an int, 42"`. For `2.5`, a `Double`, no pattern matches and the `default` rule answers.

![At the top, a box labelled sealed interface Payment. A line runs down from it with branches to four record boxes: Card(holder, last4, cents), Transfer(iban, cents), Cash(cents) and Voucher(code). Beside each record is what cents returns for the sample payment of that kind: 1250, 9900, 320 and 0. A rule below the column sums them to 11470 cents. A note says that the four cases cover Payment, so the switch needs no default.](figures/payment-switch.svg)

*Figure 2. The sealed Payment model. One case per permitted record covers the interface, so the switch in cents has no default.*

The `default` disappears when the selector's type is sealed. The records are nested in `Payment`, so the compiler [infers the `permits` clause](/sealed-types#inferred), and `cents` has one case per record and no `default`. If someone adds a fifth kind of payment, every such switch in the program stops compiling until it handles the new kind. That is the payoff of sealing a hierarchy, and the chapter on [algebraic data types](/algebraic-data-types) builds on it.

<details><summary>The payment model</summary>

```java id="payment"
/** How a customer paid. Amounts are in cents. */
public sealed interface Payment {

    record Card(String holder, String last4, long cents)
            implements Payment {}

    record Transfer(String iban, long cents) implements Payment {}

    record Cash(long cents) implements Payment {}

    record Voucher(String code) implements Payment {}
}
```

</details>

### Pattern switch statements {#pattern-statements}

Patterns work in switch statements too, with one new rule: a switch statement that uses patterns or `case null` must be exhaustive, just like a switch expression. The old rule, that a statement may silently skip unmatched values, applies only to switches that look exactly like those written before Java 21. A statement over `Object` with cases for `String` and `Integer` and no `default` is rejected with "the switch statement does not cover all possible input values". The stricter rule is a compromise for compatibility. Making every switch statement exhaustive would have broken a great deal of existing code, while making the new kind exhaustive from the start costs nothing and is almost always what the programmer meant.

The `audit` method below is such a statement over `Payment`. Its `Cash` case does nothing, but it has to be there. The program runs `cents` and `audit` over four payments, a card of 1250 cents, a transfer of 9900, cash of 320 and a voucher, and adds up 11470 cents.

<details><summary>A pattern switch statement and the program's output</summary>

```java id="audit"
    static void audit(Payment payment, List<String> log) {
        switch (payment) {
            case Card c -> log.add("card ending " + c.last4());
            case Transfer t -> log.add("transfer from " + t.iban());
            case Cash c -> { }
            case Voucher v -> log.add("voucher " + v.code());
        }
    }
```

```text id="pattern-switch-out" output-of="patternswitch"
an int, 42
a string of length 6
an int[] of length 3
a list of 2
something else: 2.5
11470 cents
card ending 4242
transfer from DE89370400440532013000
voucher SPRING26
```

</details>

### Enum constants as case labels {#enum-labels}

A sealed interface may be implemented by an enum as well as by records. A switch over such an interface can mix patterns with **qualified enum constants**, another Java 21 addition. In the box below, `Tile` permits the enum `Terrain` and the record `Building`. The cases `Terrain.GRASS, Terrain.SAND`, then `Terrain.WATER`, then `Building b` cover the interface: the three constants cover the enum, and the type pattern covers the record. The qualified names are required here because the selector's type is `Tile`; an unqualified `GRASS` is allowed only when the selector's type is the enum itself.

<details><summary>Tiles: an enum and a record under one sealed interface</summary>

```java id="tiles"
    sealed interface Tile permits Terrain, Building {}

    enum Terrain implements Tile { GRASS, SAND, WATER }

    record Building(String name, int floors) implements Tile {}

    static boolean walkable(Tile tile) {
        return switch (tile) {
            case Terrain.GRASS, Terrain.SAND -> true;
            case Terrain.WATER -> false;
            case Building b -> b.floors() == 1;
        };
    }
```

```text id="tiles-out" output-of="enumlabels"
GRASS walkable: true
WATER walkable: false
Building[name=barn, floors=1] walkable: true
Building[name=mill, floors=3] walkable: false
```

</details>

## Guards {#guards}

A type pattern asks one question: which type? Often the answer depends on the value as well. A **guard**, written with the contextual keyword `when`, adds a boolean condition to a pattern label. The case matches only if the pattern matches and the guard, evaluated with the binding variables in scope, is true:

```java id="risk"
    static String risk(Payment payment) {
        return switch (payment) {
            case Card c when c.cents() > 100_000 -> "review: large";
            case Transfer t when !t.iban().startsWith("DE")
                    -> "review: foreign transfer";
            case Cash c when c.cents() >= 1_000_000 -> "report: cash";
            case Card c -> "ok";
            case Transfer t -> "ok";
            case Cash c -> "ok";
            case Voucher v -> "ok";
        };
    }
```

A card payment of 250000 cents is above the limit of 100000 in the first guard, so it is sent for review. A transfer from an account whose IBAN starts with "FR" meets the second guard. A transfer from a German account fails its guard and falls to the unguarded `Transfer t`, so it is "ok", and so is cash of 2000 cents, far below the reporting limit of 1000000.

A guarded case does not count towards exhaustiveness, because the compiler does not reason about arbitrary boolean expressions. Every type therefore still needs an unguarded case, and that case must come after the guarded ones for the same type, as the [section on dominance](#dominance) explains. Even two guards that plainly cover every value are not enough. With `case Card c when c.cents() > 100_000` and `case Card c when c.cents() <= 100_000`, javac reports that the switch expression does not cover all possible input values. Writing the second case without its guard is shorter, and it makes the coverage visible to readers as well.

<details><summary>Two guards that cover every card, and the error</summary>

```java id="guarded"
    static String risk(Payment payment) {
        return switch (payment) {
            case Card c when c.cents() > 100_000 -> "review";
            case Card c when c.cents() <= 100_000 -> "ok";
            case Transfer t -> "ok";
            case Cash c -> "ok";
            case Voucher v -> "ok";
        };
    }
```

```text id="guarded-err" output-of="guardednotexhaustive"
GuardedNotExhaustive.java:13: error: the switch expression does not cover all possible input values
        return switch (payment) {
               ^
```

</details>

### When guards run {#guard-order}

Guards run lazily and in order. A guard is evaluated only if its pattern has matched, and as soon as one case matches, no later pattern or guard is looked at. The program in the box traces each guard by printing its name before returning the guard's value. For "ledger", both string guards run and fail, the `Integer` guard is skipped because its pattern does not match, and the unguarded `String` case wins. For the number 7, the string guards never run. Guards should still be free of side effects; the trace is there only to make the order visible.

<details><summary>Tracing the guards</summary>

```java id="guard-order"
    static boolean check(String name, boolean result) {
        System.out.print(" [" + name + "]");
        return result;
    }

    static String size(Object o) {
        return switch (o) {
            case String s when check("empty", s.isEmpty()) -> "empty";
            case String s when check("short", s.length() < 4)
                    -> "short";
            case Integer i when check("small", i < 10) -> "small";
            case String s -> "long";
            default -> "other";
        };
    }
```

The program first prints `risk` for four payments, then traces `size`:

```text id="guards-out" output-of="guards"
review: large
review: foreign transfer
ok
ok
"" [empty] -> empty
abc [empty] [short] -> short
ledger [empty] [short] -> long
7 [small] -> small
```

</details>

### Rules for guards {#guard-rules}

- **Only pattern labels can have guards.** `case 1 when strict` is rejected with "guards are only allowed for case with a pattern". A constant with a condition is really a type pattern with a guard that compares the value with the constant.
- **A guard that is always false is an error**, because its case could never match. The message is "this case label has a guard that is a constant expression with value 'false'", and it also appears for a `static final boolean` flag set to `false`, since such a flag is a constant expression too.
- **Local variables used in a guard must be final or effectively final**, as with a lambda ([effectively final capture](/packages-nested-classes-and-access-control-in-java#capture)). A method that reassigns its parameter `limit` and then tests `s.length() > limit` in a guard does not compile: "local variables referenced from a guard must be final or effectively final". A guard may not assign to a binding variable either.

<details><summary>The three rejected guards</summary>

```java id="guard-constant"
    static String level(Integer n, boolean strict) {
        return switch (n) {
            case 1 when strict -> "low";
            default -> "other";
        };
    }
```

```text id="guard-constant-err" output-of="guardonconstant"
GuardOnConstant.java:9: error: guards are only allowed for case with a pattern
            case 1 when strict -> "low";
                   ^
```

```java id="guard-false"
package vf.ch27;

public class FalseGuard {

    static final boolean AUDIT = false;

    static String kind(Object o) {
        return switch (o) {
            case String s when AUDIT -> "audited text";
            default -> "other";
        };
    }
}
```

```text id="guard-false-err" output-of="falseguard"
FalseGuard.java:11: error: this case label has a guard that is a constant expression with value 'false'
            case String s when AUDIT -> "audited text";
                               ^
```

```java id="guard-capture"
    static String size(Object o, int limit) {
        limit = Math.max(limit, 1);
        return switch (o) {
            case String s when s.length() > limit -> "long";
            default -> "short";
        };
    }
```

```text id="guard-capture-err" output-of="guardcapture"
GuardCapture.java:10: error: local variables referenced from a guard must be final or effectively final
            case String s when s.length() > limit -> "long";
                                            ^
```

</details>

<Quiz id="q4" />

## null and switch {#case-null}

A classic `switch` throws `NullPointerException` when the selector is `null`, and so does a pattern switch, even one with a `default`. This surprises many programmers, so it is worth seeing:

```java id="null-switch"
    static String plain(Object o) {
        return switch (o) {
            case String s -> "text";
            default -> "other";           // does NOT match null
        };
    }

    static String withNull(Object o) {
        return switch (o) {
            case null -> "nothing";
            case String s -> "text";
            default -> "other";
        };
    }

    static String nullOrDefault(Object o) {
        return switch (o) {
            case String s -> "text";
            case null, default -> "not text";
        };
    }
```

`plain` throws for `null`, because its `default` does not match `null`. A method that wants to handle `null` says so with `case null`, which can stand alone, as in `withNull`, or share a label with the default as `case null, default`, as in `nullOrDefault`. The program also has `legacy`, a string switch written the old way with colons and a `default`, and it passes `null` to all four methods:

| Method | Result for `null` |
|---|---|
| `plain` | `NullPointerException` |
| `withNull` | `"nothing"` |
| `nullOrDefault` | `"not text"` |
| `legacy` | `NullPointerException` with a helpful message |

<details><summary>The legacy switch, a nested pattern, and the full output</summary>

```java id="null-more"
    static int legacy(String code) {
        switch (code) {                   // an old-style switch
            case "a": return 1;
            default: return 0;
        }
    }

    record Box(Object content) {}

    static String unbox(Box box) {
        return switch (box) {
            case Box(String s) -> "text " + s;
            case Box(Object o) -> "any " + o;    // matches Box(null)
        };
    }
```

```text id="null-out" output-of="nullhandling"
plain: NullPointerException
withNull: nothing
nullOrDefault: not text
legacy: NullPointerException
  Cannot invoke "String.hashCode()" because "<local1>" is null
text abc; any null
false
```

</details>

Either way the lesson is the same: `default` never matches `null`, and only `case null` does. This design keeps old code working, since a switch that threw on `null` still throws, while letting new code decide. It has a consequence that is easy to miss. Adding `case null` to an old-style statement turns it into a new-style one, which must then be exhaustive. A statement over the enum `Size` with only `case null` and `case SMALL` compiles without the `case null` and fails with it: "the switch statement does not cover all possible input values".

Two more rules. `null` can share a label with `default` but not with a pattern: `case null, String s` is an "invalid case label combination", because `s` would be bound to `null`. And a `case null` counts neither towards exhaustiveness nor against it. It only takes `null` out of the values that throw.

<details><summary>case null makes a statement exhaustive, and null with a pattern</summary>

```java id="null-exhaustive"
    static void restock(Size size) {
        switch (size) {
            case null -> System.out.println("no size");
            case SMALL -> System.out.println("order 10 small");
        }
    }
```

```text id="null-exhaustive-err" output-of="nullmakesexhaustive"
NullMakesExhaustive.java:10: error: the switch statement does not cover all possible input values
        switch (size) {
        ^
```

```java id="null-pattern"
    static String kind(Object o) {
        return switch (o) {
            case null, String s -> "text or nothing";
            default -> "other";
        };
    }
```

```text id="null-pattern-err" output-of="nullwithpattern"
NullWithPattern.java:9: error: invalid case label combination
            case null, String s -> "text or nothing";
                       ^
```

</details>

> [!DEEPER] Going deeper
> The two exceptions differ. The pattern switch throws a `NullPointerException` without a message, because javac compiles it to code that starts with `Objects.requireNonNull` on the selector. The old string switch fails when it calls `hashCode()` on the selector, and the [helpful message](/java-exception-handling#stack-traces) that the JVM has printed by default since Java 15 names `<local1>`, a temporary variable that javac introduced to hold the selector. The [next chapter](/record-and-unnamed-patterns#compiled) shows the bytecode of a pattern switch.

### Nested patterns and null {#nested-null}

Inside a record pattern, `null` behaves differently. A record pattern such as `Box(String s)` matches a `Box` and at the same time tests its component against the nested pattern `String s`; [the next chapter](/record-and-unnamed-patterns#record-patterns) covers record patterns in full. A nested type pattern that covers the whole declared type of the component matches a `null` component, and a narrower one does not. For `record Box(Object content)`, the case `Box(String s)` does not match `new Box(null)`, because a `null` is not known to be a `String`. The case `Box(Object o)` does match, so the program prints `any null`. Without this rule no record pattern could match a `null` component at all. A narrower nested pattern still lets `null` through unmatched: the switch in the [exhaustiveness section](#exhaustiveness) is accepted as exhaustive, yet a `Toss` whose first coin is `null` matches none of its cases.

<Quiz id="q5" />

## Dominance and order {#dominance}

Because cases are tried from top to bottom, a case can be unreachable when every value it matches has already been taken by an earlier case. The earlier case then **dominates** the later one, and the compiler rejects the switch. With `case CharSequence cs` followed by `case String s` in a switch over `Object`, javac reports "this case label is dominated by a preceding case label" at the `String` case. Every `String` is a `CharSequence`, so the second case could never be chosen. The rule is an error rather than a warning because an unreachable case is almost always a bug: the programmer meant the specific case to win and put it in the wrong place. The fix is to order the cases from the most specific to the most general.

The precise rules are few:

- **An unguarded pattern dominates** every later pattern that it covers, guarded or not: `Integer i` dominates `Integer i when i < 0`.
- **A guarded pattern dominates nothing**, not even the same pattern with the same guard, since the compiler does not compare guards. A guard that is the constant `true` counts as no guard.
- **A pattern dominates a constant label** whose constant it would match: `Integer i` before `case 1` is an error.
- **`default` must come last** in a switch with patterns. For compatibility, a switch without patterns may still have its `default` before constant labels.
- **A `default` and an unconditional pattern cannot appear together.** With a `CharSequence` selector, `case CharSequence other` matches every value, so javac reports "switch has both an unconditional pattern and a default label".

<details><summary>Four rejected orders and their messages</summary>

```java id="dominated"
    static String kind(Object o) {
        return switch (o) {
            case CharSequence cs -> "some characters";
            case String s -> "a string";          // unreachable
            default -> "other";
        };
    }
```

```text id="dominated-err" output-of="dominated"
Dominated.java:10: error: this case label is dominated by a preceding case label
            case String s -> "a string";          // unreachable
                 ^
```

```java id="dominated-guard"
    static String sign(Object o) {
        return switch (o) {
            case Integer i -> "a number";
            case Integer i when i < 0 -> "negative";
            default -> "other";
        };
    }
```

```text id="dominated-guard-err" output-of="dominatedguard"
DominatedGuard.java:10: error: this case label is dominated by a preceding case label
            case Integer i when i < 0 -> "negative";
                 ^
```

```java id="default-first"
    static String kind(Object o) {
        return switch (o) {
            default -> "other";
            case String s -> "a string";
        };
    }
```

```text id="default-first-err" output-of="defaultfirst"
DefaultFirst.java:10: error: this case label is dominated by a preceding case label
            case String s -> "a string";
                 ^
```

```java id="unconditional-default"
    static String kind(CharSequence cs) {
        return switch (cs) {
            case String s -> "a string";
            case CharSequence other -> "other characters";
            default -> "unreachable";
        };
    }
```

```text id="unconditional-default-err" output-of="unconditionalanddefault"
UnconditionalAndDefault.java:11: error: switch has both an unconditional pattern and a default label
            default -> "unreachable";
            ^
```

</details>

A legal order follows from these rules: constants first, then guarded patterns, then unguarded patterns from the most specific to the most general, then `default`. A guarded pattern may sit in front of constants of its type, because it does not dominate them:

```java id="ordering"
    static String classify(Integer n) {
        return switch (n) {
            case 0 -> "zero";                    // constants first
            case Integer i when i < 0 -> "negative";   // guarded
            case 1, 2, 3 -> "small";      // not dominated by the guard
            case Integer i -> "large";           // unguarded last
        };
    }
```

Figure 3 follows four inputs through `classify`. Zero matches the first case at once. For -5 the constant fails, the pattern `Integer i` matches and its guard is true. For 2 the pattern matches but the guard is false, so the search goes on, and the constant label `case 1, 2, 3` matches. For 42 every earlier case fails and the unguarded pattern takes the value.

![A grid with the four cases of classify as columns, numbered 1 to 4 and listed above the grid: case 0, case Integer i when i < 0, case 1, 2, 3, and case Integer i. The rows are the inputs 0, -5, 2 and 42. Row 0: case 1 matches, the rest are not tried; result zero. Row -5: case 1 no, case 2 matches; result negative. Row 2: case 1 no, case 2 guard false, case 3 matches; result small. Row 42: no, guard false, no, then case 4 matches; result large. Grey cells mark cases that are never tried.](figures/case-order.svg)

*Figure 3. The cases of classify are tried from top to bottom, and the first match wins. A false guard sends the search on to the next case.*

<details><summary>The output, and a default before a constant</summary>

```java id="default-early"
    static String legacyOrder(int code) {
        return switch (code) {
            default -> "other";      // allowed before constants only
            case 1 -> "one";
        };
    }
```

The program prints `classify` for the four inputs, then `legacyOrder(1)` and `legacyOrder(7)`:

```text id="ordering-out" output-of="ordering"
zero negative small large one other
```

</details>

The `legacyOrder` method in the box puts `default` before `case 1`. It compiles, but only for backward compatibility, and new code should not be written that way.

<Quiz id="q6" />

## Exhaustiveness {#exhaustiveness}

A switch expression, and a switch statement that uses patterns, must be exhaustive. The [sealed types chapter](/sealed-types#exhaustive) introduced the idea; here are the rules that javac applies. A set of cases is exhaustive for a selector type `T` if it contains a `default`, or an unconditional pattern for `T`, or if it covers `T`, where

- an unguarded type pattern for `U` covers every subtype of `U`;
- a set of cases covers an enum if it names every constant;
- a set of cases covers a sealed type if it covers every permitted direct subtype, applying the same rule again further down the hierarchy;
- a set of record patterns covers a record if, component by component, the nested patterns together cover the component's type.

The last rule makes nested patterns precise. A `Toss` record holds two coins, and `Coin` is a sealed interface with the two records `Heads` and `Tails`. The switch in the box has three cases. `Toss(Heads h, Coin c)` covers every toss that starts with heads, whatever the second coin is, and `Toss(Tails t, Heads h)` together with `Toss(Tails t, Tails u)` covers the tosses that start with tails. Remove the third case and javac reports that the switch does not cover all possible input values, although it cannot say which toss is missing.

The analysis also uses generic type arguments. A sealed interface `Key<T>` with `NameKey implements Key<String>` and `AgeKey implements Key<Integer>` lets the compiler rule alternatives out. A switch over a `Key<Integer>` needs only `case AgeKey a`, and adding `case NameKey n` would be an error, since a `NameKey` can never be a `Key<Integer>`.

<details><summary>Two coins, typed keys, and the missing toss</summary>

```java id="toss"
    sealed interface Coin permits Heads, Tails {}
    record Heads() implements Coin {}
    record Tails() implements Coin {}
    record Toss(Coin first, Coin second) {}

    static String call(Toss toss) {
        return switch (toss) {
            case Toss(Heads h, Coin c) -> "heads first";
            case Toss(Tails t, Heads h) -> "tails, then heads";
            case Toss(Tails t, Tails u) -> "two tails";
        };
    }

    sealed interface Key<T> permits NameKey, AgeKey {}
    static final class NameKey implements Key<String> {}
    static final class AgeKey implements Key<Integer> {}

    static int maximum(Key<Integer> key) {
        return switch (key) {             // NameKey is impossible here
            case AgeKey a -> 150;
        };
    }
```

```text id="toss-out" output-of="exhaustiveness"
tails, then heads
150
```

```java id="toss-missing"
    static String call(Toss toss) {
        return switch (toss) {
            case Toss(Heads h, Coin c) -> "heads first";
            case Toss(Tails t, Heads h) -> "tails, then heads";
        };
    }
```

```text id="toss-missing-err" output-of="nestednotexhaustive"
NestedNotExhaustive.java:13: error: the switch expression does not cover all possible input values
        return switch (toss) {
               ^
```

</details>

> [!WARNING]
> The warning from [sealed types](/sealed-types#exhaustive) applies to every rule above: a `default` makes a switch over a sealed type exhaustive by definition, so a new permitted subtype goes to the `default` without a compile error. Leave the `default` out and let the compiler find every place that needs a decision.

## MatchException: when the proof fails at run time {#match-exception}

An exhaustive switch is a proof about the types the compiler saw. Java compiles classes separately, though, so a type can change after the switch was compiled: someone adds an enum constant or a permitted subtype and recompiles only that type. The switch then meets a value that none of its cases matches. The program in the box builds exactly this situation with the compiler API. It compiles a switch against a two-constant enum, recompiles only the enum with a third constant, and calls the old switch with the new value. It runs the experiment twice, with the switch compiled once for Java 17 and once for Java 21, and then repeats it with a sealed interface that gains a third record. Figure 4 shows the steps.

![Three boxes from top to bottom. Step 1, compile both: enum Size { SMALL, LARGE } and Price.of with case SMALL and case LARGE; javac adds a hidden default that throws. Step 2, recompile only Size: enum Size { SMALL, LARGE, HUGE }; Price.class stays as it was. Step 3, run Price.of(HUGE): no case matches and the hidden default throws, IncompatibleClassChangeError when Price was compiled for Java 17 and MatchException when it was compiled for Java 21.](figures/separate-compilation.svg)

*Figure 4. A switch compiled against an older version of a type meets a value it has never seen, and its hidden default throws.*

<details><summary>The sources the experiment compiles, and its output</summary>

```java id="sep-sources"
    static final String SIZE_V1 = "public enum Size { SMALL, LARGE }";
    static final String SIZE_V2 =
            "public enum Size { SMALL, LARGE, HUGE }";
    static final String PRICE = """
            public class Price {
                public static String of(Size size) {
                    return switch (size) {
                        case SMALL -> "2.50";
                        case LARGE -> "3.90";
                    };
                }
            }""";
    static final String PAY_V1 = "public sealed interface Pay"
            + " permits Card, Cash {}";
    static final String PAY_V2 = "public sealed interface Pay"
            + " permits Card, Cash, Crypto {}";
    static final String FEE = """
            public class Fee {
                public static String of(Pay pay) {
                    return switch (pay) {
                        case Card c -> "1%";
                        case Cash c -> "none";
                    };
                }
            }""";
```

```java id="sep-experiment"
    static String enumGrows(String release) throws Exception {
        Path dir = Files.createTempDirectory("sep");
        compile(dir, release, Map.of("Size", SIZE_V1, "Price", PRICE));
        compile(dir, "25", Map.of("Size", SIZE_V2));    // Size only
        return call(dir, "Price", "Size", "HUGE");
    }

    static String sealedGrows() throws Exception {
        Path dir = Files.createTempDirectory("sep");
        compile(dir, "21", Map.of("Pay", PAY_V1, "Fee", FEE,
                "Card", "public record Card() implements Pay {}",
                "Cash", "public record Cash() implements Pay {}"));
        compile(dir, "25", Map.of("Pay", PAY_V2,         // Pay and
                "Crypto", "public record Crypto() implements Pay {}"));
        return call(dir, "Fee", "Pay", "Crypto");
    }
```

```text id="sep-out" output-of="separatecompilation"
enum, switch compiled for 17: java.lang.IncompatibleClassChangeError
enum, switch compiled for 21: java.lang.MatchException
sealed, switch compiled for 21: java.lang.MatchException
```

</details>

The compiler protects an exhaustive switch without a `default` by generating a hidden `default` that throws. A switch compiled for Java 21 or later throws `MatchException`. One compiled for an earlier release throws `IncompatibleClassChangeError`, which enum switch expressions used before `MatchException` existed. The release the class file was compiled for decides, and the JVM that runs it does not matter: all three experiments ran on the same Java 25 runtime. Either way the program fails at the switch instead of carrying on with a value that no case was written for. A classic switch statement over the enum has no hidden default, so for the new constant it simply runs none of its cases.

`MatchException` is thrown in two more situations. The first is the `null` component from the [section on nested patterns](#nested-null): the `call` method of the coin example accepts `new Toss(new Heads(), null)`, because `Coin c` covers the component's whole type, but it throws `MatchException` for `new Toss(null, new Heads())`, since neither `Heads h` nor `Tails t` matches `null`. The second is an accessor that throws. A record pattern reads the components by calling the record's accessor methods, and an accessor is ordinary code that can throw. If it does, the switch wraps the exception in a `MatchException`. In the box below, `Reading` overrides `value()` to throw for a sensor that is offline. Matching `Reading(var sensor, var value)` against such a reading throws `MatchException` with the `IllegalStateException` as its cause. Records with the generated accessors never do this, which is one more reason for the advice from the [records chapter](/java-records#compact): keep accessors trivial and validate in the constructor.

<details><summary>An accessor that throws during a match</summary>

```java id="match-failures"
    record Reading(String sensor, double value) {
        @Override
        public double value() {                 // a lazy validation
            if (Double.isNaN(value)) {
                throw new IllegalStateException(sensor + " is offline");
            }
            return value;
        }
    }

    static String show(Object o) {
        return switch (o) {
            case Reading(var sensor, var value) -> sensor + "=" + value;
            default -> "?";
        };
    }
```

```text id="match-failures-out" output-of="matchfailures"
t1=21.5
java.lang.MatchException
  cause: java.lang.IllegalStateException: t2 is offline
```

</details>

<Quiz id="q7" />

## A last exercise: ordering cases {#order-exercise}

A method `label(Object o)` needs these five cases, given here in a scrambled order: `default`, `case CharSequence cs`, `case Integer i`, `case String s when s.isEmpty()` and `case String s`. Put them in an order that compiles, and say which case may move freely.

> [!SOLUTION] Show solution
> 1. The switch has patterns, so `default` must be the last case.
> 2. The unguarded `case String s` dominates `case String s when s.isEmpty()`, so the guarded case must come before it.
> 3. `case CharSequence cs` dominates both `String` cases, because every `String` is a `CharSequence`, so it must come after them.
> 4. `Integer` is a final class that does not implement `CharSequence`, so `case Integer i` neither dominates nor is dominated by the other patterns. It may sit anywhere before `default`.
> 5. One legal order is therefore: the guarded `String` case, `case String s`, `case CharSequence cs`, `case Integer i`, `default`. The switch is exhaustive because of the `default`.

The patterns in this chapter test a type and bind the whole value. The [next chapter](/record-and-unnamed-patterns) lets a pattern take a record apart into its components, nest such patterns inside each other, and drop the parts it does not need with `_`.
