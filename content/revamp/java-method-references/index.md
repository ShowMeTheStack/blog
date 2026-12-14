---
title: "Method References: Four Kinds, Receivers and Pitfalls"
slug: "java-method-references"
date: "2026-12-14"
updated: "2026-12-14"
description: "A method reference names an existing method where a lambda would only call it. This chapter covers the four kinds and array constructors, bound and unbound receivers, the receiver that is evaluated once, ambiguous references, and when a lambda reads better."
tags: [java, method-references, lambda-expressions, functional-interfaces, constructor-references, functional-programming]
series: "Java"
series_order: 22
teaches: [four-kinds-of-method-references, bound-vs-unbound-receivers, eager-receiver-evaluation, array-constructor-references, method-reference-ambiguity, method-reference-or-lambda, method-references, constructor-references]
mentions: [lambda-expressions, target-typing, functional-interface, effectively-final-capture, dynamic-method-dispatch, default-method-resolution-rules, varargs-methods, records, predicate-algebra, comparator-key-extractors, optional-stream, streams-preview, lambda-overload-resolution, generic-methods, type-erasure, invokedynamic-and-bootstrap-methods]
prerequisites: [lambda-expressions, target-typing, functional-interface]
merged_from: []
---

Many lambdas do nothing except call one method that already exists: `s -> s.length()`, `x -> System.out.println(x)`, `() -> new ArrayList<>()`. A **method reference** names that method directly, with a double colon: `String::length`, `System.out::println`, `ArrayList::new`. The compiler turns it into the same kind of object the lambda would produce, an instance of the target functional interface, and it follows the same [target-typing rules](/introduction-to-functional-programming-in-java#target-typing). What it adds is brevity and a name: `Integer::parseInt` says what the function does, while the reader of `s -> Integer.parseInt(s)` has to read the body to find out. Method references arrived together with lambdas in Java 8.

This chapter closes the block of lambda chapters. It shows the four kinds of method reference and the lambda each one stands for, then two places where a reference and "its" lambda behave differently: the receiver that is evaluated only once, and overloaded methods that make a reference ambiguous. The last sections are about style: when a lambda reads better, and how to turn a pipeline of inline lambdas into a list of named operations.

**Prerequisites:** [lambda expressions and target typing](/introduction-to-functional-programming-in-java), the [functional interfaces](/java-functional-interfaces#four-families) `Function`, `BiFunction`, `Supplier`, `Consumer` and `Predicate`, and [lambdas in depth](/lambda-expressions-in-depth).

## The four kinds {#four-kinds}

What stands to the left of the `::` decides how the function's arguments reach the method. There are four kinds of method reference, and the constructor kind has a variant for arrays. In the listing, the comment under each line gives the lambda that the reference replaces.

```java id="four-kinds"
        Function<String, Integer> parse = Integer::parseInt;
        //                    same as s -> Integer.parseInt(s)

        String prefix = "vf-";
        Function<String, String> tag = prefix::concat;
        //                    same as s -> prefix.concat(s)
        Consumer<Object> print = System.out::println;
        //                    same as x -> System.out.println(x)

        Function<String, String> upper = String::toUpperCase;
        //                    same as s -> s.toUpperCase()
        BiFunction<String, String, Boolean> starts = String::startsWith;
        //                    same as (s, p) -> s.startsWith(p)

        Supplier<List<String>> newList = ArrayList::new;
        //                    same as () -> new ArrayList<>()
        Function<String, StringBuilder> builder = StringBuilder::new;
        //                    same as s -> new StringBuilder(s)
        IntFunction<String[]> newArray = String[]::new;
        //                    same as n -> new String[n]
```

**Static methods, `Class::staticMethod`.** The function's arguments become the method's arguments. `parse.apply("42")` calls `Integer.parseInt("42")` and returns 42, so the program's first output line, which adds 1 to that result, is 43.

**Bound instance methods, `object::method`.** The expression on the left is evaluated when the reference is created, and the method is always called on that object. `tag.apply("gatherers")` calls `prefix.concat("gatherers")` and returns `vf-gatherers`. `System.out::println` is the most common method reference in Java: `System.out` is evaluated once, to a `PrintStream` object, and `println` is called on that stream each time.

**Unbound instance methods, `Class::instanceMethod`.** With a class name on the left of an instance method, there is no receiver yet. The function's first argument becomes the receiver, and the remaining arguments are passed to the method. That is why `String::toUpperCase`, a method with no parameters, fits `Function<String, String>`, a function with one parameter: that parameter is the string to convert. `starts.apply("lambda", "lam")` calls `"lambda".startsWith("lam")` and returns `true`. The long official name of this kind, a reference to an instance method of an arbitrary object of a particular type, says the same thing: any string can be the receiver, and it is supplied with each call.

**Constructors, `Class::new`.** A constructor reference creates an object, and which constructor it calls depends on the target type. `StringBuilder::new` as a `Supplier<StringBuilder>` would call the no-argument constructor; as a `Function<String, StringBuilder>` it calls the constructor that takes a string, so `builder.apply("ab").reverse()` is `ba`. Every call creates a new object, exactly as the lambda would. A generic class may be named with type arguments, as in `ArrayList<String>::new`, though the target type usually supplies them.

**Array constructors, `Type[]::new`.** Array types have constructor references too, and they take the length: `newArray.apply(3)` returns a new array of 3 strings. They exist mainly for library methods that must create an array of the right element type, which generic code cannot do on its own because of [type erasure](/generics-in-java#reifiable). The stream method `toArray` is the usual example, shown in the details below.

![Five cards, one per kind. Static: the call parse.apply("42") runs Integer.parseInt("42"). Bound: tag.apply("gatherers") runs prefix.concat("gatherers"), where prefix was evaluated at creation. Unbound: starts.apply("lambda", "lam") runs "lambda".startsWith("lam"), so the first argument is the receiver. Constructor: builder.apply("ab") runs new StringBuilder("ab"), and the target type picks which constructor. Array constructor: newArray.apply(3) runs new String[3], so the argument is the length.](figures/four-kinds.svg)

*Figure 1. Where the function's arguments go in each kind of method reference. Where a call has a receiver, it is highlighted.*

| Kind | Example | Equivalent lambda |
|:--|:--|:--|
| static | `Integer::parseInt` | `s -> Integer.parseInt(s)` |
| bound | `System.out::println` | `x -> System.out.println(x)` |
| unbound | `String::isBlank` | `s -> s.isBlank()` |
| unbound | `String::startsWith` | `(s, p) -> s.startsWith(p)` |
| constructor | `ArrayList::new` | `() -> new ArrayList<>()` |
| constructor | `StringBuilder::new` | `s -> new StringBuilder(s)` |
| array constructor | `String[]::new` | `n -> new String[n]` |

<details><summary>The output, the toArray call and a jshell session</summary>

The rest of the program calls each function once and prints the results:

```text id="four-kinds-out" output-of="four-kinds"
43
vf-gatherers LOUD true
[Ada] ba 3
X,Y,Z
```

The last line comes from a stream pipeline that upper-cases three strings and collects them into a `String[]`. The stream cannot know the element type of the array to create, so it asks for an array constructor:

```java id="to-array"
        String[] array = List.of("x", "y", "z").stream()
                .map(String::toUpperCase)
                .toArray(String[]::new);
```

The same references at the jshell prompt. `String::charAt` is unbound with two parameters, so `charAt.apply("lambda", 3)` is `"lambda".charAt(3)`. The last line shows that `ArrayList::new` creates a new list on every call:

```text id="refs-jsh" output-of="refs-jshell"
jshell> Function<String, Integer> parse = Integer::parseInt
parse ==> $Lambda/0x...@...

jshell> parse.apply("123") + 1
$1 ==> 124

jshell> BiFunction<String, Integer, Character> charAt = String::charAt
charAt ==> $Lambda/0x...@...

jshell> charAt.apply("lambda", 3)
$2 ==> 'b'

jshell> Supplier<List<String>> fresh = ArrayList::new
fresh ==> $Lambda/0x...@...

jshell> fresh.get() == fresh.get()
$3 ==> false
```

</details>

<Quiz id="q1" />

## Bound or unbound: reading the left side {#bound-unbound}

A classic interview question asks for the difference between `String::length` and `title::length`, where `title` is a `String` variable. Both name the same method, and the left side decides everything else.

- `String::length` is unbound. The string arrives with each call, so the reference fits a function that takes a string, such as `Function<String, Integer>` or `ToIntFunction<String>`.
- `title::length` is bound. The string was fixed when the reference was created, so the reference fits a function that takes nothing, such as `Supplier<Integer>` or `IntSupplier`.

The compiler decides by looking at the left side. A type name in front of an instance method gives an unbound reference, and any expression (a variable, a field, a method call, `this`) gives a bound one. A static method can only be named through its type.

```java title="ManyShapes.java"
import java.util.function.Consumer;
import java.util.function.Function;
import java.util.function.IntSupplier;
import java.util.function.Supplier;
import java.util.function.ToIntFunction;

public class ManyShapes {
    public static void main(String[] args) {
        String title = "Dune";

        // unbound: the string arrives with each call
        Function<String, Integer> boxed = String::length;
        ToIntFunction<String> plain = String::length;
        Consumer<String> discard = String::length;   // the int is dropped

        // bound: the string was fixed when the reference was created
        Supplier<Integer> fixed = title::length;
        IntSupplier fixedInt = title::length;

        // unbound on a supertype: Integer's own toString runs
        Function<Integer, String> text = Object::toString;

        discard.accept("Emma");
        System.out.println(boxed.apply("Emma") + " "
                + plain.applyAsInt("Middlemarch"));
        System.out.println(fixed.get() + " " + fixedInt.getAsInt());
        System.out.println(text.apply(101));
    }
}
```

The unbound references measure whatever string they are given, 4 for "Emma" and 11 for "Middlemarch". The bound references take no argument and return 4, the length of "Dune", on every call. The listing shows three more facts.

- **One method fits many interfaces.** `String::length` matches every functional interface whose method takes one `String` and can accept an `int` result: an `Integer` after boxing, a plain `int` (a [primitive specialization](/java-functional-interfaces#primitive-specializations)), or no result at all, since a `Consumer` discards it.
- **Dispatch still happens.** An unbound reference may name the method on a supertype. `Object::toString` used as a `Function<Integer, String>` takes an `Integer` as its receiver, and the call is an ordinary virtual call, so `Integer`'s own `toString` runs and the result is 101. [Dynamic dispatch](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#dispatch) works for method references as it does for calls.
- **A reference has no type of its own.** Like a lambda, a method reference needs a target type. `var f = String::length;` does not compile, and neither does `String::length.andThen(...)`, because there is no object yet to call `andThen` on. Assign the reference to a typed variable first, or pass it to a method that expects a functional interface.

<details><summary>Output</summary>

```text id="shapes-out" output-of="ManyShapes"
4 11
4 4
101
```

</details>

<Quiz id="q2" />

## this:: and super:: {#this-super}

Inside an instance method, `this::method` is a bound reference to the current object. `super::method` is also bound to the current object, but it calls the superclass's implementation, even when the current class overrides it.

```java id="this-super"
    static class Fancy extends Base {
        @Override
        String describe(String s) {
            return "fancy(" + s + ")";
        }

        List<String> both(List<String> items) {
            return items.stream()
                    .map(this::describe)        // this class's version
                    .map(super::describe)       // the superclass's
                    .toList();
        }
    }
```

`Base.describe(s)` returns `"base(" + s + ")"`. The pipeline `items.stream().map(f).toList()` applies `f` to every element and collects the results in a new list; [the stream chapters](/do-you-know-java-streams#anatomy) explain how. Each item goes first through `this::describe`, which is `Fancy`'s version, and then through `super::describe`, which is `Base`'s version. So `"a"` becomes `fancy(a)` and then `base(fancy(a))`, and `new Fancy().both(List.of("a", "b"))` returns `[base(fancy(a)), base(fancy(b))]`.

Among references to instance methods, `super::describe` and its qualified form `TypeName.super::` (below) are the ones that skip dynamic dispatch: `super::describe` always runs `Base`'s version. It is one of the few ways to pass an overridden superclass method around as a value, and the lambda `s -> super.describe(s)` does the same. Neither form can appear in a static method, which has no current object.

<details><summary>Output</summary>

```text id="this-super-out" output-of="this-super"
[base(fancy(a)), base(fancy(b))]
```

</details>

> [!DEEPER] Going deeper: qualified this and super
>
> Two qualified forms exist. Inside an inner class, `Outer.this::method` is bound to the enclosing instance instead of the inner object. `TypeName.super::method` mirrors the call `TypeName.super.method()`: when `TypeName` is a direct superinterface, it names that interface's default method, which is how a class that [inherits two conflicting defaults](/java-interfaces-and-abstract-classes#resolution) can pass one of them as a value; when `TypeName` is an enclosing class, it names that class's superclass version.

## The receiver is evaluated once {#eager-receiver}

A method reference and the lambda written next to it in the table are not always equivalent. For a bound reference, the expression to the left of `::` is evaluated once, when the reference is created. A lambda evaluates its whole body each time it is called. Two consequences follow, and both surprise people in interviews.

The first concerns `null`. If the receiver is `null`, creating the method reference throws a `NullPointerException` at once, even if the reference is never called. The lambda fails only when it is called. The second concerns side effects. In the second half of the listing, `nextName()` increments a counter `calls` and returns `"name-" + calls`.

```java id="eager"
        String missing = null;
        Supplier<Integer> lazy = () -> missing.length();   // fine
        try {
            Supplier<Integer> eager = missing::length;     // NPE here
            System.out.println("not reached " + eager);
        } catch (NullPointerException e) {
            System.out.println("method reference: NPE at creation");
        }
        try {
            lazy.get();
        } catch (NullPointerException e) {
            System.out.println("lambda: NPE only when called");
        }
        Supplier<String> viaLambda = () -> nextName().toUpperCase();
        Supplier<String> viaReference = nextName()::toUpperCase;
        System.out.println(viaLambda.get() + " " + viaLambda.get());
        System.out.println(viaReference.get() + " "
                + viaReference.get());
```

The lambda calls `nextName()` on every `get()`. The method reference calls it once, at the moment it is created, and then calls `toUpperCase` on that same string every time. Figure 2 follows the calls in order: creating `viaReference` uses up `name-1`, the lambda's two calls produce `NAME-2` and `NAME-3`, and the reference returns `NAME-1` twice.

![Six rows in time order, orange for the lambda and blue for the method reference, with a running count of nextName() calls. Create viaLambda: nothing runs yet, count 0. Create viaReference: nextName() runs now and returns name-1, count 1. viaLambda.get(): nextName() runs and the result is NAME-2, count 2. viaLambda.get() again: NAME-3, count 3. viaReference.get(): it reuses name-1 and returns NAME-1, count stays 3. viaReference.get() again: it reuses name-1 and returns NAME-1, count 3.](figures/eager-timeline.svg)

*Figure 2. The lambda evaluates `nextName()` on every call; the method reference evaluated it once, when it was created.*

<details><summary>Output</summary>

```text id="eager-out" output-of="eager"
method reference: NPE at creation
lambda: NPE only when called
NAME-2 NAME-3
NAME-1 NAME-1
```

</details>

Neither behaviour is wrong; they mean different things. When the receiver is a local variable or a field that is set once, the difference rarely matters. When it is a method call, or anything that can be `null`, decide which meaning you want. Code that creates callbacks early and uses them much later can otherwise fail far from where you expect.

"Evaluated once" fixes the receiver object, while the state of that object can still change. The next program shows this, and a second trap with `System.out`.

```java title="EagerTraps.java"
import java.io.ByteArrayOutputStream;
import java.io.PrintStream;
import java.util.function.Consumer;
import java.util.function.Supplier;

public class EagerTraps {
    public static void main(String[] args) {
        StringBuilder log = new StringBuilder("first");
        Supplier<String> snapshot = log::toString;  // bound to this builder
        log.append("+more");                // the same object changes
        log = new StringBuilder("second");  // the variable changes
        System.out.println(snapshot.get());

        PrintStream console = System.out;
        Consumer<String> viaReference = System.out::println;
        Consumer<String> viaLambda = line -> System.out.println(line);
        ByteArrayOutputStream buffer = new ByteArrayOutputStream();
        System.setOut(new PrintStream(buffer, true));
        viaReference.accept("reference: still the console");
        viaLambda.accept("lambda: into the buffer");
        System.setOut(console);
        System.out.println("buffer holds: " + buffer.toString().strip());
    }
}
```

The reference `snapshot` holds the builder that `log` referred to when the reference was created. Appending changes that object, so the change shows up; assigning a new builder changes only the variable, so `snapshot.get()` returns `first+more`. The lambda `() -> log.toString()` could not even be written here. The variable `log` is assigned after its initialization, so it is not [effectively final](/introduction-to-functional-programming-in-java#capture), and the compiler rejects a lambda that uses it. A bound receiver has no such rule, because its value is read once and the variable is never consulted again.

The second half replaces `System.out` with a stream that writes into a buffer. `viaReference` was bound to the console stream when it was created, so it still prints to the console. The lambda reads `System.out` on every call, so its line goes into the buffer, which the program prints after restoring the console. A test that redirects `System.out` to capture output therefore misses everything printed through a `System.out::println` created before the redirect.

<details><summary>Output</summary>

```text id="traps-out" output-of="EagerTraps"
first+more
reference: still the console
buffer holds: lambda: into the buffer
```

</details>

<Quiz id="q3" />

<Quiz id="q4" />

## Ambiguous references {#ambiguous}

A method reference names a method but not an overload. The compiler picks the overload that fits the target type, and for a reference of the form `Type::name` it runs two searches (Figure 3):

1. for a static method that takes all of the function's arguments, and
2. for an instance method that is called on the first argument and takes the remaining ones.

If both searches find a method, the compiler refuses to choose. `Integer` has a static `toString(int)` and an instance `toString()`. Assigning `Integer::toString` to a `Function<Integer, String>` matches both: the first search finds `Integer.toString(i)` and the second finds `i.toString()`. The compiler reports that the `reference to toString is ambiguous`; the full message is in the details below. `Long::toString` and `Double::toString` fail in the same way, for the same reason.

![A target type Function of Integer to String leads to two searches for Integer::toString. Search 1 looks for a static method that takes all the arguments and finds toString(int), which means Integer.toString(i). Search 2 looks for an instance method called on the first argument and finds toString(), which means i.toString(). Both searches succeed, so the compiler reports that the reference to toString is ambiguous. A note at the bottom: for Object::toString only search 2 succeeds, so it compiles.](figures/resolution.svg)

*Figure 3. How the compiler resolves `Type::name`. A reference compiles only when exactly one search succeeds.*

The cure is to be explicit. A lambda says exactly which method it means, and naming the method on a class where the name is not ambiguous works too:

```java id="fixes"
        Function<Integer, String> a = i -> Integer.toString(i);
        Function<Integer, String> b = Object::toString;
        Function<Integer, String> c = String::valueOf;
```

`b` names `toString` on `Object`, which has only the instance method, so the reference is unbound, and dynamic dispatch still runs `Integer`'s override. `c` names `String.valueOf`, which is overloaded but only with static methods, so only the first search can succeed; it picks `valueOf(Object)`, which calls `toString` on its argument. Applied to 1, 2 and 3, the three functions give the strings `1`, `2` and `3`, and the program prints them side by side as 123.

<details><summary>The rejected line, the compiler's message and the output of the fixes</summary>

```java id="ambiguous"
    Function<Integer, String> text = Integer::toString;
```

```text id="ambiguous-err" output-of="ambiguous"
AmbiguousReference.java:9: error: incompatible types: invalid method reference
    Function<Integer, String> text = Integer::toString;
                                     ^
    reference to toString is ambiguous
      both method toString(int) in Integer and method toString() in Integer match
```

```text id="fixes-out" output-of="fixes"
123
```

</details>

> [!DEEPER] Going deeper: exact and inexact references
>
> The compiler's rule is a little finer than "both searches succeed". If the first search's best match is static and the second search finds no applicable instance method, the static method is chosen; if the second search's best match is an instance method and the first finds no applicable static method, the instance method is chosen; anything else is an error. So a reference also fails when its only match cannot be called in the form the search assumed: an instance method found by the first search while the second finds nothing, or a static method found by the second.
>
> Overloading causes a second, quieter problem. A reference is called **exact** when the name it uses belongs to exactly one method, which is not variable-arity, and which, if generic, gets its type arguments written out. `String::length` is exact; `Integer::toString`, `Math::max` and `String::valueOf` are inexact. When an inexact reference is passed to an overloaded method, the compiler cannot use it to choose among the overloads, just as with an implicitly typed lambda ([lambdas and overloads](/lambda-expressions-in-depth#overloads)). A lambda with explicit parameter types, or a cast to the functional interface, settles the choice.

<Quiz id="q5" />

## Method reference or lambda? {#ref-or-lambda}

Method references are not automatically better. They are better when they do nothing but name an operation, and lambdas are better when the call does anything besides passing the arguments on in order:

| Situation | Clearer form | Example |
|:--|:--|:--|
| the step only names a method | reference | `String::isBlank`, `String::strip` |
| the arguments are reordered | lambda | `(a, b) -> b.compareTo(a)` |
| an extra argument is supplied | lambda | `s -> s.split(",")` |
| the call sits inside an expression | lambda | `s -> s.length() < 4` |

None of the three lambda rows has a direct reference to an existing `String` method. The unbound form always makes the first argument the receiver, so it cannot swap `a` and `b` (for that case the library's ready-made answer is `Comparator.reverseOrder()`), and a reference has no place for the extra `","` or the comparison `< 4`. Each could become a reference only through a helper method that exists just to be referenced.

Two guidelines cover most cases. Prefer a method reference when one exists and its name is clear. Prefer a lambda when the reference would need a helper method that exists only to be referenced, unless that helper has a good name and could be tested on its own; then the helper plus a reference to it is the best choice of all.

A predicate written as a reference also cannot be negated with `!`, which applies to a `boolean` and not to a function. The next program removes numbers from a list with `removeIf`, which deletes every element its predicate accepts:

```java title="KeepPositives.java"
import java.util.ArrayList;
import java.util.List;
import java.util.function.Predicate;

public class KeepPositives {
    static boolean isPositive(int number) {
        return number > 0;
    }

    public static void main(String[] args) {
        List<Integer> readings = new ArrayList<>(List.of(4, -2, 0, 7, -5));
        List<Integer> others = new ArrayList<>(readings);

        // removeIf deletes every element the predicate accepts
        readings.removeIf(KeepPositives::isPositive);
        System.out.println("without positives: " + readings);

        others.removeIf(Predicate.not(KeepPositives::isPositive));
        System.out.println("only positives:    " + others);
    }
}
```

The first call removes the positive readings and leaves `[-2, 0, -5]`. To remove the others instead, the predicate must be negated. `Predicate.not`, added in Java 11, takes a predicate and returns its negation, so the second call leaves `[4, 7]`; zero goes too, because it is not positive. Neither `!KeepPositives::isPositive` nor `KeepPositives::isPositive.negate()` compiles. A cast to `Predicate<Integer>` followed by `.negate()` works but reads badly, and when no named method exists, the lambda `n -> n <= 0` is the clearest of all. [Composing functions](/composing-functions#predicates) builds predicates out of smaller ones.

The same slip is easy in a pipeline: `filter(String::isEmpty)` keeps the empty strings, because `filter` keeps what its predicate accepts. A pipeline meant to drop them needs `filter(Predicate.not(String::isEmpty))`.

Checked exceptions follow the same rule as in a lambda body ([pitfalls](/lambda-expressions-in-depth#pitfalls)). `Files::readString` declares `IOException`, and the method of `Function` declares no checked exception, so the reference does not compile as a `Function<Path, String>`. [Checked exceptions and lambdas](/checked-exceptions-and-lambdas) shows the ways around this.

<details><summary>Output, and the program behind the table</summary>

```text id="positives-out" output-of="KeepPositives"
without positives: [-2, 0, -5]
only positives:    [4, 7]
```

```java id="clarity"
        // method references read better when they only name the method
        words.stream().filter(String::isBlank).count();
        words.stream().map(String::strip).toList();
        // lambdas read better when arguments are reordered or added
        Comparator<String> backwards = (a, b) -> b.compareTo(a);
        List<String[]> parts = words.stream()
                .map(s -> s.split(","))              // extra argument
                .toList();
        List<Boolean> shortOnes = words.stream()
                .map(s -> s.length() < 4)            // an expression
                .toList();
```

With `words` set to `" map "`, `""`, `"  "`, `"fold"` and `"Filter"`, the program prints the words sorted backwards, the number of arrays in `parts` and the list `shortOnes`:

```text id="clarity-out" output-of="clarity"
[fold, Filter,  map ,   , ] 5 [false, true, true, false, false]
```

</details>

<Quiz id="q6" />

## Refactoring lambdas into named methods {#refactoring}

Lambda-heavy code often grows one inline lambda at a time, until every step of a pipeline holds a small program. The method `before` reads lines of the form "name, city, score", keeps the well-formed lines of students who passed, and lists them from the best score down. The method `after` does the same with one method reference per step.

```java id="refactor"
    static List<String> before(List<String> lines) {
        return lines.stream()
                .filter(l -> l.split(",").length == 3)
                .map(l -> {
                    String[] f = l.split(",");
                    return new Row(f[0].strip(), f[1].strip(),
                                   Integer.parseInt(f[2].strip()));
                })
                .filter(r -> r.score() >= 50)
                .sorted((a, b) -> Integer.compare(b.score(), a.score()))
                .map(r -> r.name() + " (" + r.city() + ")")
                .toList();
    }
    static List<String> after(List<String> lines) {
        return lines.stream()
                .filter(Row::isWellFormed)
                .map(Row::parse)
                .filter(Row::passed)
                .sorted(Comparator.comparingInt(Row::score).reversed())
                .map(Row::label)
                .toList();
    }
```

Each step of the stream applies its function to every element that reaches it: `filter` keeps the elements its predicate accepts, `map` replaces each element by the function's result, and `sorted` orders the elements with a comparator. The refactoring takes three small steps.

1. **Give the data a home.** The rows become a record `Row`. A record, final since Java 16 and taught in [Records](/java-records#anatomy), is a compact class for fixed data. Its header lists the components, here `String name`, `String city` and `int score`, and the record gets a constructor and the accessor methods `name()`, `city()` and `score()` without further code. The knowledge about rows moves into it: the static methods `parse` and `isWellFormed`, and the instance methods `passed` and `label`. The pass mark, a bare 50 inside a lambda before, becomes the constant `PASS_MARK`.
2. **Replace each lambda with a reference to the new method.** `Row::isWellFormed` and `Row::parse` are static references. `Row::passed` and `Row::label` are unbound, since each is called on the row that flows through the step.
3. **Build the comparator from a key.** `Comparator.comparingInt(Row::score)` compares rows by score, and `reversed()` puts the highest first. [Comparators the functional way](/comparators-the-functional-way#keys) explains both.

The sample input has five lines: Ada with 91, Alan with 47, a malformed line, Grace with 88 and Edsger with 50. Both versions return the same three names: Ada first, then Grace, then Edsger, who passes because the test is `score >= PASS_MARK`. Alan fails, and the malformed line, which has 1 field instead of 3, is dropped before parsing.

The payoff goes beyond brevity. Every extracted method has a name that documents it, can be tested on its own and can be reused: the next report that needs rows calls `Row::parse` instead of copying the lambda. Not every lambda should be extracted, though. A one-off expression such as `s -> s.length() < 4` is clearer inline. Extract when the logic has a meaning in the domain, like "passed", or when it appears more than once.

> [!WARNING] References can hide cost
> `Row::isWellFormed` and `Row::parse` both split the line, so the refactored pipeline splits each well-formed line twice, as the original did. The shorter pipeline does the same work as the long one. If the duplication matters, parse each line once into an `Optional` and drop the failures, as [Optional done right](/optional-done-right) shows.

<details><summary>The Row record and the output</summary>

```java id="row"
    record Row(String name, String city, int score) {

        static final int PASS_MARK = 50;

        /** Parses "name, city, score". */
        static Row parse(String line) {
            String[] f = line.split(",");
            return new Row(f[0].strip(), f[1].strip(),
                           Integer.parseInt(f[2].strip()));
        }

        static boolean isWellFormed(String line) {
            return line.split(",").length == 3;
        }

        boolean passed() {
            return score >= PASS_MARK;
        }

        String label() {
            return name + " (" + city + ")";
        }
    }
```

The program prints the result of `before`, the result of `after`, and whether the two lists are equal:

```text id="refactor-out" output-of="refactoring"
[Ada (London), Grace (New York), Edsger (Austin)]
[Ada (London), Grace (New York), Edsger (Austin)]
true
```

</details>

<Quiz id="q7" />

## Varargs and generic methods {#varargs-generic}

A reference to a [variable-arity method](/java-control-flow-and-methods#varargs) matches a functional interface whenever the method could be called with that interface's parameters. `String.format(String, Object...)` can be called with a format string alone, with one argument or with two, so `String::format` fits `Function<String, String>`, `BiFunction<String, Object, String>` and a three-parameter interface of your own. When the interface supplies an array where the method expects varargs, the array is passed as the varargs array itself, as in an ordinary call: `String::join` used as a `BiFunction<String, String[], String>` joins the array's elements.

A reference to a generic method may give explicit type arguments after the `::`, as in `List::<String>of`, just as a call gives them before the method name, as in `List.<String>of()`. In an assignment they are redundant, because the target type fixes them. They help where the reference is an argument to an overloaded generic method and inference would otherwise settle on `Object`, a situation that [Generics in depth](/generics-in-depth#witnesses) treats. `List::of` is also a reminder that the functional interface chooses among overloads: as a `Supplier` it means `of()`, and as a `Function` it means `of(E)`.

<details><summary>Full program</summary>

```java id="varargs"
package vf.ch05;

import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.function.BiFunction;
import java.util.function.Function;
import java.util.function.Supplier;

public class VarargsRefs {

    @FunctionalInterface
    interface Format2 {
        String apply(String pattern, Object first, Object second);
    }

    public static void main(String[] args) {
        // String.format(String, Object...) adapts to several shapes
        Function<String, String> plain = String::format;
        BiFunction<String, Object, String> one = String::format;
        Format2 two = String::format;

        // an array argument is passed as the varargs array itself
        BiFunction<String, String[], String> join = String::join;

        System.out.println(plain.apply("100%% done"));
        System.out.println(one.apply("[%5s]", "ab"));
        System.out.println(two.apply("%s=%d", "answer", 42));
        System.out.println(join.apply("-", new String[] {"a", "b"}));

        Supplier<List<String>> none = List::<String>of;
        Function<String, List<String>> single = List::<String>of;
        Supplier<List<Integer>> empty = Collections::<Integer>emptyList;
        Function<Integer[], List<Integer>> view =
                Arrays::<Integer>asList;

        var numbers = view.apply(new Integer[] {3, 1, 2});
        System.out.println(none.get() + " " + single.apply("x") + " "
                + empty.get() + " " + numbers);
    }
}
```

```text id="varargs-out" output-of="varargs"
100% done
[   ab]
answer=42
a-b
[] [x] [] [3, 1, 2]
```

</details>

## Everyday method references {#catalog}

A small set of references appears in functional Java code again and again. Many of them are static helpers that the JDK added so that they could be referenced. Most of them are used in stream pipelines, which [the stream chapters](/do-you-know-java-streams) teach: `filter` keeps the elements a predicate accepts, `map` converts each element, `reduce` combines all the elements into one value, and `flatMap` replaces each element by zero or more elements. An `Optional`, the subject of [Optional done right](/optional-done-right), is a container that holds one value or none.

| Reference | Typical use |
|:--|:--|
| `Objects::nonNull` | drop `null` elements in a filter |
| `String.class::isInstance` | keep the elements of one type |
| `String.class::cast` | give those elements that type |
| `Integer::sum`, `Math::max` | combine two numbers in a reduction |
| `Map.Entry::getKey` | take a map entry apart |
| `Optional::stream` | drop empty optionals in a flatMap |
| `List::stream` | flatten a list of lists |
| `Path::of`, `String::valueOf` | convert each element |

`String.class::isInstance` and `String.class::cast` are bound references on a `Class` object. Used together, they filter elements down to one type and give the result that type, which a lambda testing `instanceof` in a filter would not do. `Optional::stream`, added in Java 9, turns each optional into a stream of zero or one elements, so a `flatMap` over it drops the empty ones. In the listing below, the stock map holds 5 of ink and 12 pens, so the sum of the values is 17 and the largest is 12.

<details><summary>Full program</summary>

```java id="catalog"
package vf.ch05;

import java.nio.file.Path;
import java.util.List;
import java.util.Map;
import java.util.Objects;
import java.util.Optional;
import java.util.TreeMap;

public class Catalog {

    public static void main(String[] args) {
        List<Object> mixed = java.util.Arrays.asList(
                "b", 3, null, "a", 1.5, null, 2);
        Map<String, Integer> stock = new TreeMap<>(
                Map.of("ink", 5, "pens", 12));

        // dropping nulls
        List<Object> present = mixed.stream()
                .filter(Objects::nonNull).toList();
        // keeping one type, typed
        List<String> strings = present.stream()
                .filter(String.class::isInstance)
                .map(String.class::cast).toList();
        // summing and comparing with the wrapper classes' helpers
        int total = stock.values().stream().reduce(0, Integer::sum);
        int most = stock.values().stream().reduce(0, Math::max);
        // taking maps apart
        List<String> keys = stock.entrySet().stream()
                .map(Map.Entry::getKey).toList();
        // flattening optionals and collections
        List<String> found = List.of(Optional.of("x"),
                                     Optional.<String>empty())
                .stream().flatMap(Optional::stream).toList();
        List<Integer> flat = List.of(List.of(1, 2), List.of(3))
                .stream().flatMap(List::stream).toList();
        // converting
        List<Path> paths = strings.stream().map(Path::of).toList();
        List<String> texts =
                flat.stream().map(String::valueOf).toList();

        System.out.println(present + " " + strings + " " + total + " "
                + most + " " + keys);
        System.out.println(found + " " + flat + " " + paths + " "
                + texts);
    }
}
```

```text id="catalog-out" output-of="catalog"
[b, 3, a, 1.5, 2] [b, a] 17 12 [ink, pens]
[x] [1, 2, 3] [b, a] [1, 2, 3]
```

</details>

## How method references are compiled {#compiled}

A method reference compiles to the same `invokedynamic` instruction as a lambda, and at run time the functional-interface object is created in the same way. The difference is that the compiler moves a lambda's body into a private synthetic method, while a method reference can usually point the runtime straight at the method it names. The compiler still writes a small synthetic method when there is nothing to point at or the call needs adapting: for `super::` references, for array constructors such as `String[]::new`, and for references that must pack arguments into a varargs array. [Lambdas under the hood](/lambdas-under-the-hood#invokedynamic) follows both through the bytecode.

The next chapter, [Generics](/generics-in-java), explains the type parameters that this chapter has read only at the usage level, such as the `T` and `R` of `Function<T, R>`, and why a stream needs `String[]::new` to build an array at all.
