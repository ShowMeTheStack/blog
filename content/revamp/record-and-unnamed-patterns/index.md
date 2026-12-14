---
title: "Record Patterns, Unnamed Patterns and Primitive Patterns"
slug: "record-and-unnamed-patterns"
date: "2026-12-14"
updated: "2026-12-14"
description: "Record patterns take a record apart where its type is tested, the underscore marks the parts you do not need, and primitive patterns, a preview in Java 25, ask whether a value fits a type exactly. The chapter also shows how a pattern switch compiles and how patterns drive structural recursion over a sealed type."
tags: [java, pattern-matching, record-patterns, unnamed-variables, primitive-patterns, switch, invokedynamic, sealed-types]
series: "Java"
series_order: 52
teaches: [record-patterns, unnamed-variables-and-patterns, primitive-type-patterns, typeswitch-bootstrap, pattern-contexts]
mentions: [pattern-matching-switch, instanceof-pattern-matching, guarded-patterns, case-null, pattern-dominance, matchexception, exhaustiveness-checking, sealed-interfaces-with-records, record-components-and-accessors, var-local-inference, invokedynamic-and-bootstrap-methods, javap-disassembly, hidden-classes, structural-recursion, sum-types, product-and-sum-types, visitor-vs-pattern-switch, folds, records-and-pattern-switch-performance, how-java-evolves]
prerequisites: [pattern-matching-switch, records, sealed-classes, instanceof-pattern-matching]
merged_from: []
---

[The previous chapter](/switch-and-pattern-matching) taught type patterns. `o instanceof String s` and `case Card c ->` test the type of a value and bind it to a new variable, which answers the question "what is it?". When the value is a [record](/java-records), the next question is usually "what is inside?", and with type patterns alone the answer is a series of accessor calls written out by hand.

This chapter adds the patterns that answer the second question. Record patterns take a record apart into its components in the same place where its type is tested. The unnamed pattern `_` marks the components you do not need. Primitive patterns, a preview feature in Java 25, extend the same kind of test to `int`, `long`, `double` and the other primitive types. After these, the chapter looks at the bytecode of a pattern switch, collects in one table where each kind of pattern may appear, and ends with the use that makes patterns worth learning: recursive functions over a [sealed](/sealed-types) hierarchy of records.

**Prerequisites:** [Switch expressions and type patterns](/switch-and-pattern-matching) for guards, `case null`, dominance and exhaustiveness, [records](/java-records) for components and accessors, and [sealed types](/sealed-types) for closed hierarchies.

## Record patterns {#record-patterns}

Record patterns became a standard feature in Java 21 (JEP 440), after previews in Java 19 and 20. A record pattern names a record type and then lists one nested pattern for each component, in the order of the record header. The listing declares two records and uses record patterns twice: after `instanceof` in `manhattan`, and nested inside a switch in `shape`.

```java id="record-src"
    record Point(int x, int y) {}
    record Line(Point from, Point to) {}

    static int manhattan(Object o) {
        if (o instanceof Point(int x, int y)) {
            return Math.abs(x) + Math.abs(y);
        }
        return -1;
    }

    static String shape(Line line) {
        return switch (line) {
            case Line(Point(var x1, var y1), Point(var x2, var y2))
                    when x1 == x2 && y1 == y2 -> "a dot";
            case Line(Point(var x1, var y1), Point(var x2, var y2))
                    when x1 == x2 -> "vertical";
            case Line(Point(var x1, var y1), Point(var x2, var y2))
                    when y1 == y2 -> "horizontal";
            case Line l -> "slanted";
        };
    }
```

Take `manhattan` first. The pattern `Point(int x, int y)` matches if `o` is a `Point`. It then calls the accessors `x()` and `y()` and matches their results against the nested patterns `int x` and `int y`, which bind two new variables. For `new Point(3, -4)` the method returns $|3| + |-4| = 7$, and for anything that is not a `Point` it returns $-1$.

This is **deconstruction**, the inverse of construction. `new Point(3, -4)` puts two values together into one object, and `Point(int x, int y)` takes them apart again. Only records support it. For a record the language knows that the components are the whole state and that the canonical constructor and the accessors undo each other, so a pattern can be derived from the header. An ordinary class makes no such promise: its getters might compute something, and the compiler has no list of components to match against.

![Top: the expression new Line(new Point(0, 0), new Point(0, 5)) builds an object tree, a Line whose from component is a Point with x 0 and y 0 and whose to component is a Point with x 0 and y 5. Bottom: the pattern Line(Point(var x1, var y1), Point(var x2, var y2)) walks the same tree through the accessors from(), to(), x() and y(), and binds x1 = 0, y1 = 0, x2 = 0 and y2 = 5.](figures/deconstruction.svg)

*Figure 1. Construction builds the tree from the outside in; a record pattern takes it apart along the same edges by calling the accessors.*

The compiler checks a record pattern as strictly as a constructor call. The number of nested patterns must equal the number of components, and each nested pattern must fit the type of its component, so `o instanceof Point(int x)` does not compile.

<details><summary>The rejected pattern and the compiler's message</summary>

```java id="arity-src"
    static int x(Object o) {
        return o instanceof Point(int x) ? x : 0;
    }
```

```text id="arity-err" output-of="arity"
WrongArity.java:10: error: incorrect number of nested patterns
        return o instanceof Point(int x) ? x : 0;
                            ^
  required: int,int
  found: int
```

</details>

**Record patterns and `null`.** A record pattern never matches `null`, at the top level or nested, because it has to call accessors and `null` has none. A nested *type* pattern is different. If it covers the whole declared type of its component, it is unconditional and also matches a `null` component. For `record Box(Object content)`, the pattern `Box(Object o)` matches `new Box(null)` and binds `o` to `null`, while `Box(String s)` does not match it, because a `null` is not known to be a `String`. Without this rule a record with a `null` component could never be matched completely, and no switch over such records could be exhaustive. [The previous chapter](/switch-and-pattern-matching#nested-null) met this rule with the same `Box`. At the top level its [rules for `null`](/switch-and-pattern-matching#case-null) still apply: a switch without `case null` throws `NullPointerException` before any case is tried.

Because a record pattern calls the accessors, an accessor that throws makes the match fail with a `MatchException` that wraps the exception, as [the previous chapter](/switch-and-pattern-matching#match-exception) showed with a sensor reading. Records with generated accessors never do this, which is one more reason to keep accessors trivial and validate in the constructor.

<Quiz id="q1" />

### Nested patterns {#nested}

A nested pattern may itself be a record pattern, so one case can reach several levels into a structure. `shape` classifies a `Line` by looking at both coordinates of both end points. The pattern in the first three cases matches every line and binds four integers, and the guards decide which case applies. Cases are tried from top to bottom, so a line whose two ends coincide is reported as a dot before the vertical test can claim it. The last case, `case Line l`, is needed because guarded cases never count towards exhaustiveness.

For the four lines from (0, 0) to (0, 0), (0, 5), (5, 0) and (1, 2), `shape` returns "a dot", "vertical", "horizontal" and "slanted". Without record patterns the same method needs a type test, two accessor calls for the end points and four more for the coordinates before the first comparison can start.

Over a sealed interface of records, one switch both chooses the alternative and names its parts. A payment can be a card payment, a bank transfer, cash or a voucher, and a receipt names the parts of each:

<details><summary>A sealed payment model and a receipt</summary>

```java id="payment-model"
/** How a customer paid. Amounts are in cents. */
public sealed interface Payment {

    record Card(String holder, String last4, long cents)
            implements Payment {}

    record Transfer(String iban, long cents) implements Payment {}

    record Cash(long cents) implements Payment {}

    record Voucher(String code) implements Payment {}
}
```

```java id="receipt-src"
    static String receipt(Payment payment) {
        return switch (payment) {
            case Card(var holder, var last4, var cents) ->
                    "%s paid %d by card *%s".formatted(
                            holder, cents, last4);
            case Transfer(var iban, var cents) ->
                    "%d from %s".formatted(cents, iban.substring(0, 4));
            case Cash(var cents) -> cents + " in cash";
            case Voucher(var code) -> "voucher " + code;
        };
    }
```

The program prints `manhattan(new Point(3, -4))`, the four shapes, and the receipts of a card payment and a transfer:

```text id="record-out" output-of="recordpatterns"
7
a dot, vertical, horizontal, slanted
Ada paid 1250 by card *4242
9900 from DE89
```

</details>

**Exhaustiveness, component by component.** A set of record patterns covers a record type when, for each component in turn, the nested patterns together cover the component's type. [The previous chapter](/switch-and-pattern-matching#exhaustiveness) worked through this rule with a sealed interface `Coin` that permits the records `Heads` and `Tails`, and `record Toss(Coin first, Coin second)`: the three cases `Toss(Heads h, Coin c)`, `Toss(Tails t, Heads h)` and `Toss(Tails t, Tails u)` are exhaustive, and without the third javac reports "the switch expression does not cover all possible input values". It cannot tell you which toss is missing, so it pays to write nested cases in a regular order. Exhaustive does not mean that every value matches: `Heads h` and `Tails t` are narrower than `Coin` and so do not match a `null` component, so `new Toss(null, new Heads())` matches no case. javac still accepts the switch, and at run time its hidden default throws [`MatchException`](/switch-and-pattern-matching#match-exception).

Two features you might expect are missing. There are no constant patterns, so `Point(0, var y)` does not compile; bind the component and test it in a guard, as `shape` does. And a record pattern cannot appear in the header of an enhanced `for` loop. That form was part of the Java 20 preview and was removed before the feature became final.

<Quiz id="q2" />

## `var` and generic inference {#inference}

Writing out the type of every component quickly becomes noisy, which is why `shape` used `var`. Inside a record pattern, `var x1` is a type pattern whose type is inferred from the component, here `int`. Such a pattern always matches, including a `null` component, by the rule for unconditional nested patterns. The trade-off is the one [local variable type inference](/var-type-inference#style) has everywhere: use `var` when the record makes the type obvious, and spell the type out when it helps the reader.

`var` is allowed only in nested positions. `o instanceof var x` and `case var x ->` are compile-time errors, because a top-level `var` pattern would test nothing.

For generic records the compiler infers the type arguments of a record pattern from the selector, in the same way that it infers the type arguments of a [generic method call](/generics-in-java#inference). You write `Box(var s)`, and because the selector is a `Box<String>`, the compiler reads it as `Box<String>(var s)` and `s` is a `String`:

```java id="box-src"
    record Box<T>(T content) {}
    record Pair<A, B>(A first, B second) {}

    static String shout(Box<String> box) {
        return switch (box) {
            case Box(var s) -> s.toUpperCase();     // s is a String
        };
    }

    static int sum(Pair<Integer, List<Integer>> p) {
        if (p instanceof Pair(var head, var tail)) {
            return head + tail.stream().mapToInt(i -> i).sum();
        }
        return 0;
    }
```

In `sum` the selector is a `Pair<Integer, List<Integer>>`, so `head` is an `Integer` and `tail` is a `List<Integer>`, and for a pair of 1 and the list of 2 and 3 the method returns $1 + 2 + 3 = 6$. The same inference works through a sealed generic interface. With `Ok<T>` and `Err<T>` both implementing `Result<T>`, a small version of the type that [errors as values](/errors-as-values#result-type) builds in full, a switch over a `Result<Integer>` infers `Ok<Integer>` for the pattern `Ok(var v)`, so `v` is an `Integer`.

<details><summary>Inference through a sealed generic interface, and explicit wildcards</summary>

```java id="result-src"
    sealed interface Result<T> permits Ok, Err {}
    record Ok<T>(T value) implements Result<T> {}
    record Err<T>(String message) implements Result<T> {}

    static int orZero(Result<Integer> result) {
        return switch (result) {
            case Ok(var v) -> v;                // v is an Integer
            case Err(var message) -> 0;
        };
    }
```

```java id="explicit-src"
    static String first(Object o) {
        return switch (o) {
            case Pair<?, ?>(String s, var rest) -> "text " + s;
            case Pair<?, ?>(var any, var rest) -> "something " + any;
            default -> "no pair";
        };
    }
```

The program prints `shout` of a box holding "ledger", the sum above, `orZero` of an `Ok` and an `Err`, and `first` of two pairs:

```text id="generic-out" output-of="genericpatterns"
LEDGER
6
42 0
text a; something 1
```

</details>

Inference can use only what the selector's static type says. From an `Object`, all it can infer is `Box<?>`, so the component is an `Object` and calling `toUpperCase()` on it does not compile. The compiler's message names the type it inferred for `s`.

<details><summary>Inference from Object, and the compiler's message</summary>

```java id="object-src"
    static String shout(Object o) {
        return switch (o) {
            case Box(var s) -> s.toUpperCase();     // Box<?>
            default -> "";
        };
    }
```

```text id="object-err" output-of="inferencefromobject"
InferenceFromObject.java:11: error: cannot find symbol
            case Box(var s) -> s.toUpperCase();     // Box<?>
                                ^
  symbol:   method toUpperCase()
  location: variable s of type Object
```

</details>

When the selector is that general, test the component with a nested type pattern, which is checked at run time, as in `case Pair<?, ?>(String s, var rest)`. The explicit wildcards are allowed but add nothing. What a pattern cannot do is test a type argument that erasure has removed. As [the previous chapter](/switch-and-pattern-matching#pattern-rules) showed, `o instanceof List<String> names` on an `Object` is rejected because "Object cannot be safely cast to List&lt;String&gt;": at run time the list carries no record of its element type.

<Quiz id="q3" />

## Unnamed variables and patterns {#unnamed}

Deconstruction often binds more than a method needs. Java 22 (JEP 456, previewed in Java 21) lets you say that you do not need a value by writing an underscore, in two forms:

- the **unnamed pattern** `_` matches any component and binds nothing, as in `Point(var x, _)`;
- an **unnamed pattern variable**, such as `Card _`, tests the type and binds nothing.

```java id="unnamed-src"
    static String channel(Payment payment) {
        return switch (payment) {
            case Card _, Transfer _ -> "electronic";
            case Cash _ -> "cash";
            case Voucher _ -> "voucher";
        };
    }

    static boolean vertical(Line line) {
        return line instanceof Line(Point(var x1, _), Point(var x2, _))
                && x1 == x2;
    }
```

`vertical` reads the two x coordinates and ignores both y coordinates, so for a line from (2, 0) to (2, 9) it returns true.

`channel` shows the most useful consequence. A case label may list several patterns, as in `case Card _, Transfer _`, provided that none of them binds a variable. If they did, the body could not know which variables exist: after `case Card c, Transfer t` it would have either `c` or `t`, and never both. javac reports the attempt in the language of the old switch statement, as an illegal fall-through from a pattern.

<details><summary>Two named patterns in one label, and the compiler's message</summary>

```java id="named-src"
    static long electronic(Payment payment) {
        return switch (payment) {
            case Card c, Transfer t -> 1;
            default -> 0;
        };
    }
```

```text id="named-err" output-of="namedalternatives"
NamedAlternatives.java:12: error: illegal fall-through from a pattern
            case Card c, Transfer t -> 1;
                         ^
  (the current case label is missing a break)
```

</details>

The unnamed pattern may appear only nested inside a record pattern. `case _ ->` is rejected, and `default` already says the same thing.

An unnamed variable differs from a named variable that happens to be unused in three ways. It cannot be read, so the compiler enforces what a name such as `ignored` only promises. Several of them may be declared in the same scope, as in the lambda `(_, _) -> 0`, where named parameters would need two different names. And in a case label, only unnamed variables make several patterns in one label legal.

### Unnamed variables outside patterns {#unnamed-variables}

Unnamed variables also work outside patterns, wherever the language makes you declare a variable that you never use: the parameter of a `catch` clause, lambda parameters, the variable of an enhanced `for` loop, a local variable whose initializer runs only for its effect, and a resource in [try-with-resources](/java-exception-handling#try-with-resources). The program below counts the strings that parse as integers, so for the strings "1", "x" and "42" it returns 2, and it resets every value of a map with a lambda that ignores both of its parameters.

<details><summary>Unnamed variables in a catch clause and a lambda</summary>

```java id="variables-src"
    static int validCount(List<String> inputs) {
        int valid = 0;
        for (String input : inputs) {
            try {
                Integer.parseInt(input);
                valid++;
            } catch (NumberFormatException _) {
                // ignored: we are only counting
            }
        }
        return valid;
    }

    static void reset(Map<String, Integer> counters) {
        counters.replaceAll((_, _) -> 0);    // two unnamed parameters
    }
```

The output shows `channel` of a voucher and a transfer, `vertical` of the line above, the count, and the reset map:

```text id="unnamed-out" output-of="unnamed"
voucher electronic
true
2
{a=0, b=0}
```

</details>

The underscore was free for this because Java 9 had already made `_` illegal as an identifier, and Java 8 warned about it. The change in Java 22 therefore broke no code that still compiled.

<Quiz id="q4" />

## Primitive types in patterns {#primitive}

Every pattern so far has tested a reference type, and `switch` on primitive values stopped at `int` and its smaller relatives `byte`, `short` and `char`. There was no `switch` on a `long`, a `double` or a `boolean`, and no pattern to ask whether a `double` holds a whole number. JEP 507 fills these gaps.

> [!WARNING]
> Primitive types in patterns, `instanceof` and `switch` are a **preview feature in Java 25**, in their third round of preview (JEP 455 in Java 23, JEP 488 in Java 24, JEP 507 in Java 25). Without the flag `--enable-preview`, javac rejects every example in this section. The code here is compiled with `javac --release 25 --enable-preview` and run with `java --enable-preview`, and the details may still change before the feature becomes final.

Any primitive type can now be the selector of a switch, with constant labels, type patterns and guards. A primitive type pattern such as `byte b` asks whether the value can be converted to `byte` **exactly**, without losing information:

```java id="primitive-src"
    static String size(long bytes) {
        return switch (bytes) {
            case 0L -> "empty";
            case long n when n < 1024 -> n + " B";
            case long n when n < 1024 * 1024 -> n / 1024 + " KiB";
            case long n -> n / (1024 * 1024) + " MiB";
        };
    }

    static String answer(boolean yes) {
        return switch (yes) {
            case true -> "confirmed";
            case false -> "declined";
        };
    }

    static String fit(int value) {
        return switch (value) {
            case byte b -> "fits in a byte: " + b;
            case short s -> "fits in a short: " + s;
            case int i -> "needs an int: " + i;
        };
    }

    static String whole(double d) {
        return d instanceof int i ? "the int " + i : "not an int";
    }
```

`size` switches on a `long` and `answer` on a `boolean`. Both are exhaustive without a `default`: `size` because the unguarded `case long n` matches every `long`, and `answer` because it names both values. In `fit`, `case byte b` matches an `int` between $-128$ and $127$, `case short s` one between $-32{,}768$ and $32{,}767$, and `case int i` every value that remains. `whole` puts a primitive pattern after `instanceof`: `d instanceof int i` is true when the `double` holds a value that an `int` stores exactly.

The same test works on record components. For the record `Reading(String sensor, double value)`, the case `Reading(var s, int i)` placed before `Reading(var s, double d)` picks out the readings that are whole numbers.

<details><summary>The record and the calls that produce the output</summary>

```java id="primitive-record"
    record Reading(String sensor, double value) {}

    static String show(Reading r) {
        return switch (r) {
            case Reading(var s, int i) -> s + ": " + i + " (whole)";
            case Reading(var s, double d) -> s + ": " + d;
        };
    }
```

```java id="primitive-run"
        System.out.println(size(0) + ", " + size(512) + ", "
                + size(5_000_000));
        System.out.println(answer(true));
        System.out.println(fit(100) + "; " + fit(1000) + "; "
                + fit(100_000));
        System.out.println(whole(3.0) + "; " + whole(3.5) + "; "
                + whole(-0.0) + "; " + whole(1e10));
        System.out.println(show(new Reading("t1", 21.0)) + "; "
                + show(new Reading("t2", 21.5)));
        int big = 16_777_217;
        System.out.println((big instanceof float) + " "
                + ((big - 1) instanceof float));
        Object boxed = 42;
        System.out.println((boxed instanceof int) + " "
                + (boxed instanceof long));
```

</details>

<Quiz id="q5" />

### Exactness {#exactness}

Run with the calls in the box above, the program prints the lines below. The last two lines test 16,777,217 and 16,777,216 against `float`, and a boxed `Integer` 42 against `int` and `long`:

```text id="primitive-out" output-of="primitivepatterns"
empty, 512 B, 4 MiB
confirmed
fits in a byte: 100; fits in a short: 1000; needs an int: 100000
the int 3; not an int; not an int; not an int
t1: 21 (whole); t2: 21.5
false true
true false
```

The first three lines are what the code promises. Five million bytes is $\lfloor 5000000 / 1048576 \rfloor = 4$ MiB, because `n / (1024 * 1024)` is integer division, and 100, 1000 and 100,000 land in the byte, short and int cases. The other lines show how strict exactness is:

- `3.0` is the int 3, while `3.5` has a fraction and is not an int.
- `-0.0` is not an int. Converting it gives `0`, which loses the sign, and an exact conversion may lose nothing.
- `1e10` is a whole number, but it is larger than the largest `int`, 2,147,483,647.
- 16,777,217 is not a `float`, while 16,777,216 is. A `float` has 24 significant bits, so the integers it stores exactly stop being contiguous after $2^{24} = 16{,}777{,}216$, and 16,777,217 would be rounded to a neighbour.
- A boxed `Integer` held in an `Object` matches `int`, by unboxing, but does not match `long`. From a reference type, a primitive pattern first checks the wrapper class, and an `Integer` is not a `Long`.

![Top panel: three nested boxes for the ranges of int, short and byte. The byte box holds the value 100, the short box but not the byte box holds 1000, and only the int box holds 100000, so fit(100) takes case byte, fit(1000) takes case short and fit(100000) takes case int. Bottom panel: the test d instanceof int for four doubles. 3.0 matches and binds 3; 3.5 fails because of its fraction; -0.0 fails because the sign would be lost; 1e10 fails because it is larger than 2147483647.](figures/exactness.svg)

*Figure 2. A primitive pattern asks whether the value survives the conversion unchanged. Top: the first range that holds the value wins. Bottom: four doubles tested against int.*

These tests replace hand-written range checks, such as comparing a value with `Byte.MIN_VALUE` and `Byte.MAX_VALUE` before a cast, with one question: can this value be represented in that type? Dominance and exhaustiveness extend in the expected way. `int i` dominates `byte b`, so a `case byte b` after `case int i` is unreachable and rejected, and a switch over an `int` with only `byte` and `short` cases is not exhaustive.

> [!DEEPER] Going deeper
> JDK 26 continued the feature as a fourth preview (JEP 530). It made the definition of unconditional exactness stricter and tightened the dominance checks in `switch`, so a few switches that compile with Java 25's preview are rejected there. Code that uses a preview feature is tied to one release: a class file compiled with `--enable-preview` runs only on a JVM of the same release, for example any JDK 25 update but not JDK 26, and only when that JVM is also started with `--enable-preview`. How preview features fit into Java's release model is described in [the introduction to functional programming](/introduction-to-functional-programming-in-java#how-java-evolves).

<Quiz id="q6" />

## How a pattern switch compiles {#compiled}

The JVM's switch instructions, `tableswitch` and `lookupswitch`, jump on an `int`. A string switch has always compiled to a switch on `hashCode()` followed by `equals` calls, and an enum switch to a switch on a number derived from the constant's ordinal. A pattern switch needs something more general: the number of the first case whose pattern matches this object. The disassembler `javap` shows how javac gets that number. Reading `javap` output is taught in [lambdas under the hood](/lambdas-under-the-hood#javap); here only the lines that matter are explained.

> [!REALRUN] On a real machine
> A small pattern switch, and the bytecode that javac from JDK 25 generates for it, with the constant-pool comments shortened and cases 1 to 3 elided:
>
> ```java id="compiled-src"
>     static String describe(Object o) {
>         return switch (o) {
>             case String s when s.isEmpty() -> "empty";
>             case String s -> "text";
>             case Integer i -> "number";
>             default -> "other";
>         };
>     }
> ```
>
> ```text id="javap-out" output-of="javap"
>    0: aload_0
>    1: dup
>    2: invokestatic              // Objects.requireNonNull()
>    5: pop
>    6: astore_1
>    7: iconst_0
>    8: istore_2
>    9: aload_1
>   10: iload_2
>   11: invokedynamic             // typeSwitch(Object, int)
>   16: tableswitch   {
>                  0: 44
>                  1: 66
>                  2: 77
>            default: 88
>       }
>   44: aload_1
>   45: checkcast                 // String
>   48: astore_3
>   49: aload_3
>   50: invokevirtual             // String.isEmpty()
>   53: ifne          61
>   56: iconst_1
>   57: istore_2
>   58: goto          9
>   61: ldc                       // "empty"
>   63: goto          93
>       ...     // cases 1 to 3
>   93: areturn
> BootstrapMethods:
>   0: SwitchBootstraps.typeSwitch
>     Method arguments:
>       String
>       String
>       Integer
> ```

The compiled method works in four steps.

1. It calls `Objects.requireNonNull` on the selector. That call is the source of the `NullPointerException` thrown by a switch without `case null`.
2. It stores 0 in a local variable, the **restart index**, and executes an `invokedynamic` instruction with two arguments, the selector and the restart index. The call returns the number of the first case label, counting from the restart index, whose *type* matches.
3. An ordinary `tableswitch` jumps on that number: label 0 to offset 44, label 1 to 66, label 2 to 77, and anything else to the `default` code at 88.
4. Guards are ordinary bytecode in the case body. The guard of case 0, `s.isEmpty()`, runs at offset 50. If it is false, offsets 56 and 57 store 1 in the restart index, and offset 58 jumps back to offset 9, which calls `typeSwitch` again, now searching from label 1.

That loop is how a failed guard passes control to the next matching case without testing the earlier labels again.

![A flow chart of the compiled describe method. requireNonNull(o) leads to restart = 0, then to label = typeSwitch(o, restart), then to a tableswitch on label. Label 0 leads to the guard s.isEmpty(): if true the result is "empty"; if false, restart = 1 and an arrow loops back to the typeSwitch call. Label 1 gives "text", label 2 gives "number", and label 3, the number of labels, goes to default and gives "other".](figures/typeswitch-loop.svg)

*Figure 3. The restart loop. A failed guard calls the bootstrap again with a higher restart index, so the search continues below the case that failed.*

The bootstrap method is `SwitchBootstraps.typeSwitch` in the package `java.lang.runtime`. It receives the case labels as static arguments, here `String`, `String` and `Integer`, and links the call site the first time it runs, just as [the call site of a lambda](/lambdas-under-the-hood#invokedynamic) is linked. Calling the bootstrap by hand completes the protocol. `null` gives $-1$, and a value that matches no label gives the number of labels, here 3, which the compiled code sends to `default`, or, in an exhaustive switch without one, to a `MatchException`.

<details><summary>Calling typeSwitch by hand</summary>

```java id="byhand-src"
        MethodType type = MethodType.methodType(
                int.class, Object.class, int.class);
        CallSite site = SwitchBootstraps.typeSwitch(
                MethodHandles.lookup(), "typeSwitch", type,
                String.class, String.class, Integer.class);
        MethodHandle labelOf = site.dynamicInvoker();

        Object[] inputs = {"", "ledger", 42, 2.5, null};
        for (Object o : inputs) {
            int label = (int) labelOf.invokeExact(o, 0);
            String shown = o instanceof String s ? '"' + s + '"'
                                                 : String.valueOf(o);
            System.out.println(shown + " -> " + label);
        }
        int next = (int) labelOf.invokeExact((Object) "", 1);
        System.out.println("\"\" restarted at 1 -> " + next);
```

```text id="byhand-out" output-of="typeswitchbyhand"
"" -> 0
"ledger" -> 0
42 -> 2
2.5 -> 3
null -> -1
"" restarted at 1 -> 1
```

</details>

Record patterns need no bootstrap of their own. They compile to type tests and accessor calls in plain bytecode, wrapped in an exception handler that turns an exception from an accessor into a `MatchException`. A switch whose selector is an enum type and which uses patterns goes through a sibling bootstrap, `SwitchBootstraps.enumSwitch`.

The extra call has a measurable cost. Over an array of 10,000 shapes of four record types in random order, a pattern switch took about twice as long as the equivalent chain of `instanceof` tests, and when every shape had the same type the two cost the same. [Performance of modern Java](/performance-of-modern-java#dispatch) explains how such measurements are made and when the difference matters.

> [!REALRUN] On a real machine
> A JMH benchmark on an Apple M3 Pro with JDK 25 summed the areas of 10,000 shapes (circles, squares, rectangles and triangles). Average time for the whole array, in microseconds:
>
> | Shapes | `instanceof` chain | Pattern switch |
> |---|---|---|
> | four types, random order | 12.42 | 24.87 |
> | triangles only | 7.21 | 7.14 |

> [!DEEPER] Going deeper
> How the bootstrap finds the label is the JDK's business, and the class file does not fix it. In JDK 25, `typeSwitch` uses the class-file API to generate a small hidden class for each call site. Its one method jumps on the restart index into a chain of `instanceof` tests, one per label, specialized for exactly the labels of that switch, and the JIT compiler can inline it. Because the strategy lives in the bootstrap, a later JDK can replace it, and code compiled today gets the improvement without being recompiled. Qualified enum constants in a switch over a sealed interface are passed to `typeSwitch` as further labels.

<Quiz id="q7" />

## Where each pattern may appear {#contexts}

The rules of the previous sections fit in one table. The `instanceof` and `case` columns mean directly after that keyword, at the top level; "nested" means as a component of a record pattern. The last column gives the release in which the form became final. After `instanceof`, a condition that would be a guard is written with `&&`.

| Form | `instanceof` | `case` | Nested | Java |
|---|---|---|---|---|
| Type pattern `String s` | yes | yes | yes | 16 and 21 |
| Record pattern `Point(int x, int y)` | yes | yes | yes | 21 |
| `var x` | no | no | yes | 21 |
| Unnamed pattern `_` | no | no | yes | 22 |
| Unnamed variable `String _` | yes | yes | yes | 22 |
| Several patterns in one label | no | if none binds | no | 22 |
| Guard `when ...` | no | after a pattern | no | 21 |
| Constant label `case 1`, `case "a"` | no | yes | no | always; strings 7 |
| Qualified enum constant `Color.RED` | no | yes | no | 21 |
| `case null`, `case null, default` | no | yes | no | 21 |
| Primitive pattern (other than a nested one of the component's exact type) | preview | preview | preview | preview in 25 |

Type patterns after `instanceof` date from Java 16 (JEP 394) and after `case` from Java 21 (JEP 441), which also brought guards, `case null` and qualified enum constants. Nested type patterns of primitive type already work in Java 21 when the component has exactly that type, as in `Point(int x, int y)`. Every other primitive pattern needs the preview in Java 25: any primitive pattern directly after `instanceof` or `case`, even `case int i` on an `int` selector; a nested primitive pattern whose type differs from the component's, including `int i` for an `Integer` component; and every switch on a `long`, `float`, `double` or `boolean`.

## Structural recursion over a sum type {#recursion}

Pattern matching is at its best when the data is recursive. An arithmetic expression is a number, a variable, or an operation on smaller expressions, which in Java is a sealed interface with five records. Every operation on expressions then has the same shape: one case per record, and a recursive call for every component that is itself an `Expr`. Evaluation is the simplest example:

```java id="expr-src"
    sealed interface Expr permits Num, Var, Add, Mul, Neg {}
    record Num(int value) implements Expr {}
    record Var(String name) implements Expr {}
    record Add(Expr left, Expr right) implements Expr {}
    record Mul(Expr left, Expr right) implements Expr {}
    record Neg(Expr operand) implements Expr {}

    static int eval(Expr e, Map<String, Integer> env) {
        return switch (e) {
            case Num(var n) -> n;
            case Var(var name) -> env.get(name);
            case Add(var l, var r) -> eval(l, env) + eval(r, env);
            case Mul(var l, var r) -> eval(l, env) * eval(r, env);
            case Neg(var x) -> -eval(x, env);
        };
    }
```

`eval` is a **structural recursion**. It follows the structure of the type, with one case per alternative and one recursive call per component of the same type. It terminates on every finite expression for the same reason that an induction proof works, since every recursive call is made on a strictly smaller part. The printer `show`, in the full program below, has exactly the same shape.

This is the general way to consume data. A type comes with **introduction forms**, which build values, such as `new Add(l, r)`, and **elimination forms**, which use them. For a record, a product type, the elimination form is projection: the accessors, or all of them at once in a record pattern. For a sealed interface, a sum type, it is case analysis: to use a value you must say what to do in every case. An exhaustive switch is exactly that, and the exhaustiveness check guarantees that the case analysis is complete. Abstracting the shape of structural recursion once and for all gives a fold, the subject of [recursion, folds and trampolines](/recursion-folds-and-trampolines#folds). The object-oriented encoding of the same idea is the Visitor pattern, which [algebraic data types](/algebraic-data-types) compares with the switch.

### Simplifying with nested patterns {#simplify}

Simplification shows what nested patterns add. `simplify` walks the tree bottom-up, which is one more structural recursion, and hands every rebuilt node to `rewrite`. `rewrite` applies one algebraic identity to a node whose children are already simplified. Each identity is one case, and the pattern is the left-hand side of the rule: constant folding for two numbers, $0 + x = x$, $0 \times x = 0$, $1 \times x = x$ and $-(-x) = x$.

```java id="simplify-src"
    static Expr simplify(Expr e) {
        return switch (e) {
            case Add(var l, var r) -> rewrite(
                    new Add(simplify(l), simplify(r)));
            case Mul(var l, var r) -> rewrite(
                    new Mul(simplify(l), simplify(r)));
            case Neg(var x) -> rewrite(new Neg(simplify(x)));
            case Num n -> n;
            case Var v -> v;
        };
    }

    static Expr rewrite(Expr e) {                   // one step, local
        return switch (e) {
            case Add(Num(var a), Num(var b)) -> new Num(a + b);
            case Add(Num(var z), var x) when z == 0 -> x;
            case Add(var x, Num(var z)) when z == 0 -> x;
            case Mul(Num(var a), Num(var b)) -> new Num(a * b);
            case Mul(Num(var z), var x) when z == 0 -> new Num(0);
            case Mul(Num(var one), var x) when one == 1 -> x;
            case Mul(var x, Num(var one)) when one == 1 -> x;
            case Neg(Num(var n)) -> new Num(-n);
            case Neg(Neg(var x)) -> x;
            default -> e;
        };
    }
```

`rewrite` needs its `default`, because guarded cases do not count towards exhaustiveness and most nodes match no rule. The program builds the expression $1 \times x + {-}{-}(2 + 0)$, prints it, prints its simplification, and evaluates the original for $x = 40$:

```text id="expr-out" output-of="expressions"
(1 * x + --(2 + 0))
(x + 2)
42
```

Follow the bottom-up order to see which rules fire. Java evaluates the arguments of `new Add(...)` from left to right, so the left subtree comes first: `Mul(Num(1), Var("x"))` matches the rule for multiplying by 1 and becomes `Var("x")`. On the right, `Add(Num(2), Num(0))` meets the first case of `rewrite`, constant folding, and becomes `Num(2)` before the rule for adding zero is tried. The inner negation then folds to `Num(-2)` and the outer one back to `Num(2)`. The rule $-(-x) = x$ does not fire here, because by the time the outer `Neg` is rewritten its operand is already a number. The root `Add(Var("x"), Num(2))` matches no rule and is kept, so the result prints as `(x + 2)`. Evaluating the original for $x = 40$ gives $1 \times 40 + 2 = 42$, and the simplified tree gives the same value.

![Top: the expression tree of 1 * x + --(2 + 0). The root Add has a left child Mul with children Num 1 and Var x, and a right child Neg whose child is another Neg whose child is Add with children Num 2 and Num 0. Middle: the rewrites in the order they happen: Mul(1, x) becomes x, Add(2, 0) becomes 2, the inner Neg(2) becomes -2, the outer Neg(-2) becomes 2, and the root Add(x, 2) matches no rule. Bottom: the simplified tree, an Add with children Var x and Num 2.](figures/simplify-tree.svg)

*Figure 4. Simplification works from the leaves up. Each node is rewritten once, after its children.*

The property that matters most is that `simplify` never changes the value: for any expression and any value of `x`, the simplified tree evaluates to the same number as the original. [Testing modern Java](/testing-functional-java#generators) shows how to check such a property on thousands of random expressions, and [the interpreter chapter](/interpreter-over-a-sealed-ast) builds a complete interpreter on this foundation.

<details><summary>Full program</summary>

```java id="expressions-full"
package vf.ch27;

import java.util.Map;

public class Expressions {

    sealed interface Expr permits Num, Var, Add, Mul, Neg {}
    record Num(int value) implements Expr {}
    record Var(String name) implements Expr {}
    record Add(Expr left, Expr right) implements Expr {}
    record Mul(Expr left, Expr right) implements Expr {}
    record Neg(Expr operand) implements Expr {}

    static int eval(Expr e, Map<String, Integer> env) {
        return switch (e) {
            case Num(var n) -> n;
            case Var(var name) -> env.get(name);
            case Add(var l, var r) -> eval(l, env) + eval(r, env);
            case Mul(var l, var r) -> eval(l, env) * eval(r, env);
            case Neg(var x) -> -eval(x, env);
        };
    }

    static String show(Expr e) {
        return switch (e) {
            case Num(var n) -> Integer.toString(n);
            case Var(var name) -> name;
            case Add(var l, var r) ->
                    "(" + show(l) + " + " + show(r) + ")";
            case Mul(var l, var r) -> show(l) + " * " + show(r);
            case Neg(var x) -> "-" + show(x);
        };
    }

    static Expr simplify(Expr e) {
        return switch (e) {
            case Add(var l, var r) -> rewrite(
                    new Add(simplify(l), simplify(r)));
            case Mul(var l, var r) -> rewrite(
                    new Mul(simplify(l), simplify(r)));
            case Neg(var x) -> rewrite(new Neg(simplify(x)));
            case Num n -> n;
            case Var v -> v;
        };
    }

    static Expr rewrite(Expr e) {                   // one step, local
        return switch (e) {
            case Add(Num(var a), Num(var b)) -> new Num(a + b);
            case Add(Num(var z), var x) when z == 0 -> x;
            case Add(var x, Num(var z)) when z == 0 -> x;
            case Mul(Num(var a), Num(var b)) -> new Num(a * b);
            case Mul(Num(var z), var x) when z == 0 -> new Num(0);
            case Mul(Num(var one), var x) when one == 1 -> x;
            case Mul(var x, Num(var one)) when one == 1 -> x;
            case Neg(Num(var n)) -> new Num(-n);
            case Neg(Neg(var x)) -> x;
            default -> e;
        };
    }

    public static void main(String[] args) {
        Expr e = new Add(new Mul(new Num(1), new Var("x")),
                         new Neg(new Neg(new Add(new Num(2),
                                                 new Num(0)))));
        System.out.println(show(e));
        System.out.println(show(simplify(e)));
        System.out.println(eval(e, Map.of("x", 40)));
    }
}
```

</details>

<Quiz id="q8" />

## Exercise: a sixth kind of expression {#pow}

**Problem.** Add `record Pow(Expr base, int exponent)` to the sealed interface `Expr`, with `Pow` in its `permits` clause. Which of the four methods `eval`, `show`, `simplify` and `rewrite` stop compiling, and why? Then extend them, and add the rewrite rules $x^0 = 1$ and $x^1 = x$.

> [!SOLUTION] Show solution
>
> 1. `eval`, `show` and `simplify` stop compiling. Each is a switch expression without a `default` that was exhaustive because it named all five permitted records. With a sixth permitted record the cases no longer cover `Expr`, and javac reports for each of them that the switch expression does not cover all possible input values.
> 2. `rewrite` still compiles. Its `default -> e` covers `Pow` as it covers every other node without a rule, so it silently returns `Pow` nodes unchanged. This is the danger of a `default` in a switch over a sealed type: the compiler can no longer point at the switch that needs a decision.
> 3. Each new case starts with the pattern `Pow(var b, var k)`, which binds the base and the exponent. The new case of `eval` computes the base once and multiplies it by itself `exponent` times, starting from 1. The new case of `show` returns `show(b) + "^" + k`, and the new case of `simplify` is `rewrite(new Pow(simplify(b), k))`, which keeps the bottom-up order.
> 4. The two rules go into `rewrite` before its `default`. `case Pow(_, var k) when k == 0` returns `new Num(1)`, with the unnamed pattern because the base is not needed. `case Pow(var x, var k) when k == 1` returns `x`.
> 5. Check the result on $x^1 + y^0$ for any values of $x$ and $y$. `simplify` turns the two powers into `x` and `Num(1)`, and the root becomes `Add(Var("x"), Num(1))`, which prints as `(x + 1)`.

The [next chapter](/algebraic-data-types) treats records and sealed interfaces as an algebra of types, and asks when a new kind of data, such as `Pow`, should be added as a record and when a new operation should be added as a method.
