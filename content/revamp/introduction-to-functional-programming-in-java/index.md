---
title: "Why Java Turned Functional: Lambda Expressions"
slug: "introduction-to-functional-programming-in-java"
date: "2024-11-19T11:10:40.616Z"
updated: "2026-12-14"
description: "Java began as a purely object-oriented language and learned to treat behavior as a value. This chapter follows one small program through twenty years of Java, explains how new Java releases come about, and teaches lambda expressions: their syntax, target typing and capture."
tags: [java, functional-programming, lambda-expressions, closures, target-typing, java-releases, streams]
series: "Java"
series_order: 19
teaches: [lambda-expressions, streams-preview, functions-as-values, how-java-evolves, lambda-syntax, target-typing, closures, imperative-vs-declarative]
mentions: [anonymous-classes, anonymous-class-vs-lambda, functional-interface, effectively-final-capture, method-references, records, callbacks, comparable-and-comparator, compact-source-files-jdk25, wrapper-classes-and-autoboxing, why-immutability]
prerequisites: [anonymous-classes, effectively-final-capture, wrapper-classes-and-autoboxing]
merged_from: [introduction-to-functional-programming-in-java]
---

For most of its life Java was an object-oriented language and nothing else. Functions were not values: a method belonged to a class, and the only way to hand a piece of behavior to another method was to wrap it in an object. Data lived inside objects with private fields and getters, and the normal way to process a collection was a loop that updated variables.

Modern Java passes behavior around as easily as numbers, describes data with one-line records and processes collections as pipelines of small steps. These tools were added beside objects; they did not replace them. This chapter shows how and why that happened, explains how a new Java release comes about, and then teaches the feature that started the change: the lambda expression.

**Prerequisites:** [anonymous classes](/packages-nested-classes-and-access-control-in-java#local-anonymous) and [interfaces](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes). If you know C, a lambda plays the role of a [function pointer passed as a callback](/function-pointers-are-easy#callbacks), with the difference that a lambda can carry data with it.

## Twenty years of Java in one program {#twenty-years}

The quickest way to see the change is to write one small program in several eras of the language. The task: given a list of people, print the names of the adults in upper case, sorted and separated by commas. The people are Grace (85), Ada (36), Linus (12) and Alan (41), so the program should print `ADA, ALAN, GRACE`.

Java 5, released in 2004, added generics and the for-each loop. Here is the task in that style. `PersonBean` is a small class with a constructor and the getters `getName` and `getAge`:

```java id="evo-java5"
    // Java 5 (2004): generics, the for-each loop, StringBuilder
    static String java5(List<PersonBean> people) {
        List<String> names = new ArrayList<String>();
        for (PersonBean p : people) {
            if (p.getAge() >= 18) {
                names.add(p.getName().toUpperCase());
            }
        }
        Collections.sort(names, new Comparator<String>() {
            public int compare(String a, String b) {
                return a.compareTo(b);
            }
        });
        StringBuilder out = new StringBuilder();
        for (String name : names) {
            if (out.length() > 0) {
                out.append(", ");
            }
            out.append(name);
        }
        return out.toString();
    }
```

> [!NOTE] Reading type arguments
> The angle brackets hold **type arguments**. `List<PersonBean>` is a list whose elements are `PersonBean` objects, `List<String>` holds strings, and `Comparator<String>` compares two strings. Later in this chapter you will meet `Function<String, Integer>`, a function that takes a `String` and returns an `Integer`: the input types come first and the result type comes last. Type arguments must be reference types, which is why you see `Integer` where you might expect `int` (see [wrapper classes](/basics-of-java-for-c-programmers#boxing)). That is enough to read every listing here. Writing generic classes and methods of your own is the subject of [Generics](/generics-in-java).

Every step of the Java 5 version is spelled out. It creates an empty list, adds the adults' names one by one, sorts the list in place with an anonymous `Comparator` (the closest thing the language had to a function), and builds the result in a `StringBuilder` while checking whether a comma is needed. The Java 1.4 version from 2002 was the same with a cast on every element, because collections held plain `Object` references.

Java 8 (2014) changed the shape of the code. Instead of saying how to loop, the program describes a pipeline of steps, each a small function:

```java id="evo-java8"
    // Java 8 (2014): lambdas, method references, streams
    static String java8(List<PersonBean> people) {
        return people.stream()
                .filter(p -> p.getAge() >= 18)
                .map(p -> p.getName().toUpperCase())
                .sorted()
                .collect(Collectors.joining(", "));
    }
```

`people.stream()` turns the list into a **stream**, a sequence of elements that flows through the steps. `filter` keeps the elements for which `p -> p.getAge() >= 18` is true, `map` replaces each element by the result of `p -> p.getName().toUpperCase()`, `sorted` puts the names in order, and `collect(Collectors.joining(", "))` glues them into one string. The expressions with arrows are lambda expressions, the subject of the second half of this chapter. Figure 1 follows the four people through the pipeline. Streams have their own part of this series, starting with [Your first streams](/do-you-know-java-streams); here they show where lambdas lead.

![Four rows of boxes connected by downward arrows. The top row holds Grace 85, Ada 36, Linus 12 and Alan 41. The arrow labelled filter, age at least 18, leads to Grace, Ada and Alan. The arrow labelled map, name in upper case, leads to GRACE, ADA and ALAN. The arrow labelled sorted leads to ADA, ALAN and GRACE. The arrow labelled collect with joining leads to one box holding the string "ADA, ALAN, GRACE".](figures/pipeline.svg)

*Figure 1. The Java 8 pipeline applied to the four people. Each step receives what the step above it produced; the filter drops Linus.*

Java 16 (2021) did the same for the data: the `PersonBean` class with its constructor and getters becomes a one-line [record](/java-records). Java 25 (2025) lets the whole program fit in a [compact source file](/a-beginners-journey-into-java-writing-your-first-real-world-program#compact-source) with no class declaration at all. Every version prints the same line. The later versions are shorter, but the more important difference is that they say *what* they compute and leave *how* to the library.

<details><summary>The Java 1.4 and Java 16 versions, and the output of all four</summary>

```java id="evo-java14"
    // Java 1.4 (2002): raw collections, casts, explicit iterators
    @SuppressWarnings({"rawtypes", "unchecked"})
    static String java14(List people) {
        List names = new ArrayList();
        for (Iterator it = people.iterator(); it.hasNext();) {
            PersonBean p = (PersonBean) it.next();
            if (p.getAge() >= 18) {
                names.add(p.getName().toUpperCase());
            }
        }
        Collections.sort(names);
        StringBuffer out = new StringBuffer();
        for (int i = 0; i < names.size(); i++) {
            if (i > 0) {
                out.append(", ");
            }
            out.append((String) names.get(i));
        }
        return out.toString();
    }
```

```java id="evo-java16"
    // Java 16 (2021): records make the data a value, too
    record Person(String name, int age) {
        boolean isAdult() {
            return age >= 18;
        }
    }

    static String java16(List<Person> people) {
        return people.stream()
                .filter(Person::isAdult)
                .map(p -> p.name().toUpperCase())
                .sorted()
                .collect(Collectors.joining(", "));
    }
```

```text id="evo-out" output-of="evolution"
Java 1.4: ADA, ALAN, GRACE
Java 5:   ADA, ALAN, GRACE
Java 8:   ADA, ALAN, GRACE
Java 16:  ADA, ALAN, GRACE
```

</details>

<details><summary>The Java 25 version, a compact source file</summary>

```java id="adults"
record Person(String name, int age) {}

void main() {
    var people = List.of(new Person("Grace", 85),
                         new Person("Linus", 12),
                         new Person("Ada", 36),
                         new Person("Alan", 41));
    IO.println(people.stream()
            .filter(p -> p.age() >= 18)
            .map(p -> p.name().toUpperCase())
            .sorted()
            .collect(Collectors.joining(", ")));
}
```

```text id="adults-out" output-of="adults"
ADA, ALAN, GRACE
```

</details>

## Imperative and declarative code {#imperative-declarative}

The Java 5 version is **imperative**: a sequence of commands that change state. To know what it produces, you simulate it in your head, keeping track of the list, the builder and the comma check.

The Java 8 version is **declarative**: it describes the result. Read it aloud and you hear the specification: the people, keeping the adults, mapped to upper-case names, sorted, joined with commas. Each step is a separate operation with one job, and no step changes anything that another step can see. To know what it produces, you read it.

Declarative code is not automatically better. Some loops are clearer than the equivalent stream, and [Stream anti-patterns](/stream-anti-patterns) collects those cases. But declarative code has three properties that matter as programs grow:

- **Less state.** There is no variable whose value you must follow through the program, so bugs caused by state that changes in an unexpected order cannot occur.
- **Composition.** The steps are independent. You can add, remove or reorder a step, or move one into a method, without touching the others.
- **Freedom for the library.** Because the code does not say how to iterate, the library may choose how. It can process elements lazily, one at a time ([laziness](/do-you-know-java-streams#laziness)), split the work across processor cores ([parallel streams](/parallel-streams)), or fuse several steps into a single pass ([stream internals](/stream-internals)).

The last property is often summarized as "functional code is easy to parallelize". It is more accurate to say that declarative code leaves room for parallelism. Whether a parallel stream actually runs faster depends on the amount of data and the work done per element, which the [parallel-streams chapter](/parallel-streams#nq-model) measures.

<Quiz id="q1" />

## What "functional" means in Java {#what-functional}

Functional programming has a long academic history and a vocabulary to match. You need neither to write good functional Java. In this series, "functional" means four practical principles.

**Functions are values.** A piece of behavior can be stored in a variable, put in a collection, passed to a method and returned from one, like any other value. Here a calculator's operations are entries in a map from an operator symbol to a function:

```java id="glimpse-values"
    static final Map<String, IntBinaryOperator> OPERATIONS = Map.of(
            "+", (a, b) -> a + b,
            "-", (a, b) -> a - b,
            "*", (a, b) -> a * b,
            "max", Math::max);

    static int apply(String op, int a, int b) {
        return OPERATIONS.get(op).applyAsInt(a, b);
    }
```

`IntBinaryOperator` is the type of functions that take two `int` values and return an `int`; its one method is `applyAsInt`. `Math::max` is a [method reference](/java-method-references#four-kinds), a short way to use an existing method as a function. `apply("*", 6, 7)` looks up the multiplication and returns 42, and `apply("max", 6, 7)` returns 7. A new operator is one more entry in the map, with no new branch in an `if` chain.

**Data is immutable.** Values do not change after they are created. Instead of modifying an object, you create a new one with the changes. Immutable data can be shared between methods and between threads without defensive copies or locks. Records and [immutable collections](/immutability-in-java) make this the easy path in modern Java.

**Expressions over statements.** An expression produces a value; a statement performs an action. Code built from expressions leaves fewer places for mistakes, because every branch must produce a value and the compiler checks that it does. The [switch expression](/switch-and-pattern-matching#switch-expressions) is the standard example. The program below uses one to describe the numbers −3, 0 and 42 as `negative zero large`.

**Side effects at the edges.** A **pure** function computes its result from its arguments and does nothing else: no printing, no writing to fields, no reading the clock. Pure functions are easy to test and to reason about. A real program must still read input and write output, but it can keep these **side effects** in a thin outer layer around a pure core. In the program below, `total` is pure and only `main` prints. The total of 12, 30 and −5 is 37.

<details><summary>The rest of the program, and its output</summary>

```java id="glimpse-rest"
    static String sizeOf(int n) {
        return switch (Integer.signum(n)) {
            case -1 -> "negative";
            case 0 -> "zero";
            default -> n < 10 ? "small" : "large";
        };
    }
    // pure: the result depends only on the arguments
    static int total(List<Integer> amounts) {
        return amounts.stream().mapToInt(Integer::intValue).sum();
    }

    // the edge: input and output happen here, and only here
    public static void main(String[] args) {
        System.out.println(total(List.of(12, 30, -5)));
        System.out.println(apply("*", 6, 7) + " " + apply("max", 6, 7));
        System.out.println(sizeOf(-3) + " " + sizeOf(0) + " "
                + sizeOf(42));
    }
```

```text id="glimpse-out" output-of="glimpse"
37
42 7
negative zero large
```

</details>

Java does not enforce any of these principles. Languages such as Haskell require purity and immutability everywhere, while Java is a multi-paradigm language that offers functional tools next to objects and mutable state. The aim is to use each tool where it fits: the functional style for transforming data and modeling domains, objects and mutation where they are clearer or faster. Where functional Java meets real limits, such as checked exceptions, missing tail calls and the cost of boxing, the chapters of this series say so.

> [!DEEPER] Going deeper
> A language has **first-class functions** when functions are values like any other: they can be stored in variables, passed as arguments, returned as results and built while the program runs. With lambdas Java has them, with one twist. A Java function value is always an object that implements a named interface, so its type says what the function is *for* (`Comparator`, `Predicate`) as well as what it computes.
>
> The name *lambda* comes from Alonzo Church's lambda calculus of the 1930s, a model of computation built from nothing but anonymous functions and their application. In it, the function that adds $n$ to its argument is written $\lambda x.\, x + n$, which is close to Java's `x -> x + n`. Because $n$ comes from outside the function, the function together with the value of $n$ is a **closure**, a term that returns in the [section on capture](#capture).

## The two revolutions {#two-revolutions}

Looking back from Java 25, the language went through two functional changes a few years apart, drawn in Figure 2.

**Behavior as values, Java 8.** Lambda expressions, method references and functional interfaces made it possible to pass code as easily as a number. On top of them, the Streams API brought declarative collection processing, and `Optional` and `CompletableFuture` brought composable ways to handle a value that may be missing and a result that arrives later.

The timing had a practical reason. Processors had stopped getting much faster per core and were gaining more cores instead, and a collections library can spread work over several cores only if the caller hands it the work for one element as a small piece of code. Anonymous classes were too heavy for that. Project Lambda (JSR 335) therefore delivered three things together: lambda expressions, [default methods](/java-interfaces-and-abstract-classes#evolution), which let existing interfaces such as `Collection` gain new methods like `stream` and `forEach` without breaking every class that implements them, and the Streams API built on both. Other languages, on the JVM and elsewhere, such as Scala and C#, already had lambdas, and Java developers had been asking for them for years.

**Data as values, Java 14 to 21.** Switch expressions (Java 14), records (Java 16), sealed types (Java 17) and pattern matching for `switch` (Java 21) made it possible to describe data exactly. A record says "this is an x and a y". A sealed interface says "this is a circle, a square or a rectangle, and nothing else". A pattern-matching `switch` takes such data apart, and the compiler checks that no case is forgotten.

Either change alone gives only half of the functional style. Lambdas without good data types leave you passing getters around, and records without lambdas leave you with clean data and imperative loops. Releases since Java 21 have built on both, with unnamed variables (Java 22), stream gatherers (Java 24) and scoped values (Java 25). This series follows the same path: lambdas and functional interfaces come first, then streams, then records, sealed types and patterns, and finally functional design and concurrency, which use both.

![A horizontal timeline from 2014 to 2025. A blue bar above Java 8 is labelled behavior as values: lambdas, streams. An orange bar from Java 14 to Java 21 is labelled data as values: switch, records, sealed types, patterns. Small ticks every six months start at Java 10. Large dots mark the LTS releases Java 8 (2014), Java 11 (2018), Java 17 (2021), Java 21 (2023) and Java 25 (2025).](figures/timeline.svg)

*Figure 2. The two revolutions on the release timeline. The LTS releases are the ones most projects run.*

## How Java evolves {#how-java-evolves}

Since Java 10 in March 2018, a new feature release has shipped every six months, in March and September. Some releases are designated **long-term support** (LTS) releases: vendors provide security and bug-fix updates for them for years, while an ordinary release is updated only until the next one appears. Java 11 and 17 were LTS releases three years apart, and since Java 17 an LTS release has come every two years. Java 8, from before the six-month cadence, also receives long-term support; it came four and a half years before Java 11. Most companies run an LTS release, which is why this series names the release that introduced each feature. It tells you whether the feature exists on the JDK your project uses.

| LTS release | Released | Functional highlights since the previous LTS |
|---|---|---|
| Java 8 | March 2014 | lambdas, streams, `Optional` |
| Java 11 | September 2018 | `var` in lambda parameters, `Predicate.not`, HTTP client |
| Java 17 | September 2021 | records, sealed types, `instanceof` patterns |
| Java 21 | September 2023 | pattern matching for `switch`, virtual threads |
| Java 25 | September 2025 | gatherers, scoped values, compact source files |

Every significant change goes through a **JDK Enhancement Proposal** (JEP), a public document that states the problem, the design, the alternatives that were considered and the reasons for the choices made. Lambda expressions were JEP 126, and compact source files are JEP 512. When you want to know why a feature looks the way it does, its JEP is the best source; the index of all of them is at [openjdk.org/jeps](https://openjdk.org/jeps/0).

New language features rarely arrive in final form. Most first go through one or more rounds as a **preview feature**: fully specified and implemented, but not yet permanent, so that developers can try the feature and its designers can still change it. A preview feature is disabled unless you opt in with the flag `--enable-preview`, given to `javac` (together with `--release` and the exact version) and to `java`. A preview can change between rounds or be dropped entirely: string templates were previewed in Java 21 and 22 and then removed in Java 23. New APIs may instead appear as **incubator modules**, whose names begin with `jdk.incubator` and which a program must add explicitly. Because a class compiled with preview features runs only on that exact release, this series labels such features "Preview in Java 25" and treats them as subject to change.

<Quiz id="q2" />

## From anonymous classes to lambdas {#anonymous-to-lambda}

Before Java 8, the only way to pass behavior to a method was to pass an object whose method contained it. Sorting a list of words by length meant writing an [anonymous class](/packages-nested-classes-and-access-control-in-java#local-anonymous) that implements `Comparator<String>`. In this program the list holds `lambda`, `map`, `closure` and `fold`:

```java id="anon-lambda"
        words.sort(new Comparator<String>() {
            @Override
            public int compare(String a, String b) {
                return Integer.compare(a.length(), b.length());
            }
        });
        words.sort((a, b) -> Integer.compare(b.length(), a.length()));
        Runnable hello = () -> System.out.println("hello, lambda");
        hello.run();
```

The first call passes an anonymous class: five lines of ceremony around one line of intent. The second call passes a lambda expression, which keeps only the intent: given `a` and `b`, compare their lengths. It swaps `a` and `b` so that the second sort runs from longest to shortest and the two results can be told apart. The program prints `[map, fold, lambda, closure]` after the first sort and `[closure, lambda, fold, map]` after the second. A `Runnable`, a task with no inputs and no result, shrinks the same way, and `hello.run()` prints `hello, lambda`.

<details><summary>Output</summary>

```text id="anon-out" output-of="anonymous-to-lambda"
[map, fold, lambda, closure]
[closure, lambda, fold, map]
hello, lambda
```

</details>

A lambda looks like a shorthand for an anonymous class, and both produce an object that implements an interface, but they are different things. An anonymous class is a class, with its own `.class` file, its own scope and its own `this`. A lambda is a function: inside it, names and `this` mean what they mean in the surrounding code (see [`this`, scope and shadowing](/lambda-expressions-in-depth#this-and-scope)), and the JVM decides while the program runs how to represent it ([Lambdas under the hood](/lambdas-under-the-hood)). You still need an anonymous class when the type is an abstract class or an interface with more than one abstract method, or when the object needs fields of its own ([when you still need an anonymous class](/lambda-expressions-in-depth#still-anonymous)).

> [!DEEPER] Going deeper
> Two traps hide in the classic comparator examples. The first is subtraction. `(x, y) -> x - y` looks like a correct `Comparator<Integer>`, because the difference is negative, zero or positive in the right cases, until the subtraction overflows. With $x = -2{,}000{,}000{,}000$ and $y = 1{,}000{,}000{,}000$ the true difference, $-3{,}000{,}000{,}000$, is below the smallest `int`, $-2^{31} = -2{,}147{,}483{,}648$. The result wraps around to a large positive number, so the comparator claims that $x$ is the larger value, and a sort that uses it puts the list in the wrong order without any error.
>
> <details><summary>Full program</summary>
>
> ```java title="ComparatorTrap.java"
> import java.util.ArrayList;
> import java.util.Comparator;
> import java.util.List;
>
> public class ComparatorTrap {
>     public static void main(String[] args) {
>         Comparator<Integer> bySubtraction = (x, y) -> x - y;
>         Comparator<Integer> byCompare = (x, y) -> Integer.compare(x, y);
>
>         System.out.println(bySubtraction.compare(-2_000_000_000, 1_000_000_000));
>         System.out.println(byCompare.compare(-2_000_000_000, 1_000_000_000));
>
>         List<Integer> numbers = new ArrayList<>(
>                 List.of(1_000_000_000, -2_000_000_000, 5, -3));
>         numbers.sort(bySubtraction);
>         System.out.println(numbers);
>         numbers.sort(byCompare);
>         System.out.println(numbers);
>     }
> }
> ```
>
> ```text id="trap-out" output-of="ComparatorTrap"
> 1294967296
> -1
> [1000000000, -2000000000, -3, 5]
> [-2000000000, -3, 5, 1000000000]
> ```
>
> </details>
>
> Write `Integer.compare(x, y)` instead, which never overflows. C programmers meet the same bug in [qsort comparators](/function-pointers-are-easy#safe-comparator).
>
> The second trap is the diamond. An anonymous class written with an empty `<>`, as in `new Comparator<>() { ... }`, compiles only since Java 9. In Java 8 the type argument had to be written out, as in the listing above.

<Quiz id="q3" />

## Lambda syntax {#lambda-syntax}

A lambda expression has three parts: a parameter list, an arrow `->` and a body. Every form in this listing is legal:

```java id="forms"
        // no parameters
        Supplier<String> greeting = () -> "hello";

        // one parameter: parentheses optional
        Function<String, Integer> length = s -> s.length();
        Function<String, Integer> same = (s) -> s.length();

        // explicit parameter types
        BiFunction<Integer, Integer, Integer> add =
                (Integer a, Integer b) -> a + b;

        // inferred parameter types
        BiFunction<Integer, Integer, Integer> times = (a, b) -> a * b;

        // a block body needs braces and return
        Function<Integer, String> describe = n -> {
            String sign = n < 0 ? "negative" : "non-negative";
            return n + " is " + sign;
        };
```

`Supplier<String>` takes nothing and supplies a string, and `BiFunction<Integer, Integer, Integer>` takes two integers and returns one. Calling the first five lambdas with the arguments `"four"`, `"five!"`, 2 and 3, and 6 and 7 prints `hello 4 5 5 42`, and `describe` applied to −5 prints `-5 is negative`. The rules are few:

- **Parameters.** A list in parentheses, which may be empty. With exactly one parameter whose type is inferred, the parentheses may be dropped: `s -> s.length()`.
- **Parameter types** may be written out or left to the compiler, but not mixed: either all parameters have explicit types or none do. `(Integer a, b) -> a + b` does not compile.
- **An expression body** is a single expression. Its value is the lambda's result, and there is no `return` keyword.
- **A block body** is a block in braces, like a method body. If the lambda produces a value, every path through the block must end in `return`.

Prefer expression bodies. A lambda that needs a block with several statements usually deserves a name: move the code into a method and refer to it with a [method reference](/java-method-references).

<details><summary>Output</summary>

```text id="forms-out" output-of="lambda-forms"
hello 4 5 5 42
-5 is negative
```

</details>

<Quiz id="q4" />

## Target typing {#target-typing}

What is the type of `s -> s.length()`? It has none. A lambda expression has no type of its own. It takes the type that the surrounding code expects, its **target type**, and that type must be a **functional interface**: an interface with exactly one abstract method, such as `Comparator` with `compare` or `Runnable` with `run`. What exactly counts as a functional interface, and which ones the JDK provides in `java.util.function`, is the subject of [Functional interfaces](/java-functional-interfaces#functional-interface). Because of target typing, the same lambda text can become objects of different types:

```java id="targets"
    static IntUnaryOperator adder(int n) {
        return x -> x + n;                  // return context
    }
    static int applyTwice(IntUnaryOperator f, int x) {
        return f.applyAsInt(f.applyAsInt(x));
    }
    public static void main(String[] args) throws Exception {
        Function<String, Integer> boxed = s -> s.length();
        ToIntFunction<String> primitive = s -> s.length();

        Supplier<String> supplier = () -> "done";
        Callable<String> callable = () -> "done";
        IntUnaryOperator inc = x -> x + 1;              // assignment
        int four = applyTwice(x -> x * 2, 1);           // argument
        IntUnaryOperator add3 = adder(3);               // return
        Object runnable = (Runnable) () -> {};          // cast
        boolean up = four > 2;
        IntUnaryOperator step = up ? x -> x + 1         // conditional
                                   : x -> x - 1;
```

The compiler checks the lambda against the target's single method. The number of parameters must match, the parameter types are taken from the method, and the body's result must be compatible with the method's return type. So `s -> s.length()` becomes a `Function<String, Integer>`, whose `apply` returns a boxed `Integer`, and also a `ToIntFunction<String>`, whose `applyAsInt` returns a primitive `int` (Figure 3). In the same way `() -> "done"` fits both `Supplier<String>` and `Callable<String>`.

![At the top, the lambda s -> s.length() split into its parameter s, the arrow and the body s.length(). A connector leads to two boxes. The first box shows Function of String and Integer, with the method Integer apply(String s), which returns a boxed Integer. The second box shows ToIntFunction of String, with the method int applyAsInt(String s), which returns a primitive int.](figures/target.svg)

*Figure 3. One lambda text, two target types. The target type decides which method the lambda implements and what it returns.*

The listing shows five places that supply a target type: an assignment (`inc`), a method argument (the call of `applyTwice`), a `return` statement (in `adder`), a cast (`(Runnable)`) and the two branches of a conditional expression (`step`). The arms of a switch expression and the elements of an array initializer work the same way. The program applies `boxed` and `primitive` to the string `"abc"` and calls `supplier` and `callable`, which prints `3 3 done done`. It then prints `inc` applied to 1, `four`, `add3` applied to 4, whether `runnable` is a `Runnable`, and `step` applied to 10, which gives `2 4 7 true 11`. For example, `applyTwice(x -> x * 2, 1)` doubles 1 twice to give 4, and `add3` applied to 4 gives 7.

The method argument is the context you will use most, because many library methods take a functional interface as a parameter. On a list, `forEach` takes a `Consumer`, which receives each element and returns nothing, and `removeIf` takes a `Predicate`, which returns `true` for the elements to remove. So `numbers.removeIf(n -> n % 2 == 0)` removes the even numbers, and the compiler knows from the parameter of `removeIf` that `n` is an `Integer` and that the body must produce a `boolean`.

> [!WARNING] removeIf on a fixed-size list
> `Arrays.asList(1, 2, 3, 4, 5, 6)` returns a list of fixed size backed by an array. It allows `set` but no removal, so `removeIf` with the same lambda throws `UnsupportedOperationException` as soon as it finds the first even number, and the list stays unchanged. `List.of(...)` is stricter still and refuses every change. Copy the elements into an `ArrayList` first when you need to remove some, as the program below does. The list types themselves are the subject of [The collections framework](/collections-in-java#unmodifiable).
>
> <details><summary>Full program</summary>
>
> ```java title="ListLambdas.java"
> import java.util.ArrayList;
> import java.util.Arrays;
> import java.util.List;
>
> public class ListLambdas {
>     public static void main(String[] args) {
>         List<Integer> numbers = new ArrayList<>(List.of(1, 2, 3, 4, 5, 6));
>         numbers.removeIf(n -> n % 2 == 0);
>         numbers.forEach(n -> System.out.println("kept " + n));
>
>         List<Integer> fixed = Arrays.asList(1, 2, 3, 4, 5, 6);
>         try {
>             fixed.removeIf(n -> n % 2 == 0);
>         } catch (UnsupportedOperationException e) {
>             System.out.println("removeIf failed: " + e.getClass().getSimpleName());
>         }
>         System.out.println(fixed);
>     }
> }
> ```
>
> ```text id="list-out" output-of="ListLambdas"
> kept 1
> kept 3
> kept 5
> removeIf failed: UnsupportedOperationException
> [1, 2, 3, 4, 5, 6]
> ```
>
> </details>

Where nothing supplies a functional interface, a lambda does not compile. Assigning a lambda to a variable of type `Object` is rejected with "Object is not a functional interface". For the same reason `var f = x -> x + 1;` fails: `var` asks the compiler to take the variable's type from the right-hand side, and the lambda needs its type from the left. The body must also fit the method. `Runnable r = () -> 42;` fails because `run` returns nothing and `42` on its own is not a statement.

<details><summary>The full output, and the compiler's and jshell's messages</summary>

```text id="targets-out" output-of="target-typing"
3 3 done done
2 4 7 true 11
```

```java id="notarget"
    Object task = () -> System.out.println("to what type?");
```

```text id="notarget-err" output-of="no-target"
NoTarget.java:7: error: incompatible types: Object is not a functional interface
    Object task = () -> System.out.println("to what type?");
                  ^
```

```text id="targets-jsh" output-of="targets-jshell"
jshell> Function<Integer, Integer> twice = x -> x * 2
twice ==> $Lambda/0x...@...

jshell> twice.apply(21)
$1 ==> 42

jshell> var f = x -> x + 1;
|  Error:
|  cannot infer type for local variable f
|    (lambda expression needs an explicit target-type)
|  var f = x -> x + 1;
|  ^-----------------^

jshell> Runnable r = () -> 42;
|  Error:
|  incompatible types: lambda body is not compatible with a void functional interface
|      (consider using a block lambda body, or use a statement expression instead)
|  Runnable r = () -> 42;
|                     ^^

jshell> Supplier<Integer> s = () -> 42
s ==> $Lambda/0x...@...
```

</details>

<Quiz id="q5" />

<Quiz id="q6" />

## Capturing variables {#capture}

A lambda may use variables from the code around it: parameters, local variables and fields. A lambda that does so **captures** them, and a function together with the variables it captured is called a **closure**. Capture lets a method build a function specialized for its arguments and return it:

```java id="capture"
    static Predicate<String> longerThan(int limit) {
        return s -> s.length() > limit;     // captures limit
    }
    public static void main(String[] args) {
        List<String> words =
                List.of("fold", "closure", "map", "lambda");
        System.out.println(words.stream()
                .filter(longerThan(4)).toList());
        AtomicInteger calls = new AtomicInteger();   // a mutable box
        Predicate<String> counted = s -> {
            calls.incrementAndGet();             // mutate, not assign
            return s.startsWith("l");
        };
        words.stream().filter(counted).forEach(w -> {});
        System.out.println("tested " + calls.get() + " words");
```

Each call to `longerThan` returns a new predicate that remembers its own `limit`. `longerThan(4)` accepts the words with more than 4 letters, so the program first prints `[closure, lambda]`. (`filter` is the stream step from the first section; `toList`, added in Java 16, collects the surviving elements into an unmodifiable list.)

There is one restriction, which you met with [anonymous classes](/packages-nested-classes-and-access-control-in-java#capture). A captured local variable or parameter must be **effectively final**: it is never assigned after its initialization, neither inside the lambda nor outside it. The compiler rejects a lambda that adds to a local variable:

```java id="capture-error"
        int total = 0;
        words.forEach(w -> total += w.length());  // assigns total
        return total;
```

The message is "local variables referenced from a lambda expression must be final or effectively final".

The reason is that a lambda captures a variable's *value*, copied into the lambda object when that object is created (Figure 4). If the variable could change afterwards, the copy and the original would disagree, and code that read one of them would see stale data. The lambda may also run long after the method that declared the variable has returned and its stack frame is gone, possibly on another thread. Forbidding assignment makes the copy indistinguishable from the original, so the question of which one the lambda sees never arises.

![Three stacked boxes. The top box, drawn dashed, is the frame of the call longerThan(4) holding limit = 4, gone after the call returns. An arrow labelled the lambda copies the value leads to the middle box, the Predicate object on the heap, which holds captured: limit = 4 and the code s -> s.length() > limit. An arrow labelled later, test runs the code leads to two results: test("closure") computes 7 > 4, true; test("fold") computes 4 > 4, false.](figures/capture.svg)

*Figure 4. Capture copies the value of `limit` into the lambda object, which outlives the call that created it.*

Fields behave differently. A lambda that uses an instance field captures `this`, which can never be reassigned, and reads the field through it; a static field is reached through its class and needs no capture at all. Either way the field may change freely. That freedom brings back all the usual problems of shared mutable state.

When a lambda seems to need to update something, the usual answer is to let the library compute the result instead: a sum, a count or a collection ([terminal operations](/stream-terminal-operations#reduce)). When a mutable cell really is needed, for example to count calls for diagnostics, use an object designed for it, such as the `AtomicInteger` in the listing. The variable `calls` is effectively final, and the object it refers to changes. The predicate runs once for each of the 4 words, so the program prints `tested 4 words`.

> [!WARNING] The one-element array trick
> You will see code that captures `int[] total = {0}` and updates `total[0]` inside a lambda. It compiles for the same reason the `AtomicInteger` version does, but it hides mutable state where nobody expects it, and it is not thread-safe: in a parallel stream, updates are lost. Treat it as a sign that the code wants a reduction instead.

<details><summary>The output, and the compiler's message in full</summary>

```text id="capture-out" output-of="capture"
[closure, lambda]
tested 4 words
```

```text id="capture-err-msg" output-of="capture-error"
CaptureError.java:11: error: local variables referenced from a lambda expression must be final or effectively final
        words.forEach(w -> total += w.length());  // assigns total
                           ^
```

</details>

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: a counter for a repeated action {#exercise}

Write a method `repeat(int times, Runnable action)` that runs `action` the given number of times. Call it with a lambda that prints a counter, `call 1`, `call 2` and `call 3`, and print the total at the end. Where can the counter live, given that the lambda may not assign a captured local variable?

> [!SOLUTION] Show solution
>
> 1. The counter cannot be a local `int`, because `counter++` inside the lambda assigns a captured local variable and does not compile.
> 2. It can be a field (a static one here, since `main` is static), or an object that the lambda changes without assigning the variable, such as an `AtomicInteger`. The program below uses an `AtomicInteger`.
> 3. `incrementAndGet` adds one and returns the new value. The lambda runs 3 times and prints 1, 2 and 3, and the total is 3.
>
> <details><summary>Full program</summary>
>
> ```java title="Repeat.java"
> import java.util.concurrent.atomic.AtomicInteger;
>
> public class Repeat {
>     static void repeat(int times, Runnable action) {
>         for (int i = 0; i < times; i++) {
>             action.run();
>         }
>     }
>
>     public static void main(String[] args) {
>         AtomicInteger counter = new AtomicInteger();
>         repeat(3, () -> System.out.println("call " + counter.incrementAndGet()));
>         System.out.println("total " + counter.get());
>     }
> }
> ```
>
> ```text id="repeat-out" output-of="Repeat"
> call 1
> call 2
> call 3
> total 3
> ```
>
> </details>

The next chapter, [Lambda expressions in depth](/lambda-expressions-in-depth), continues with what happens inside a lambda: `this` and scope, `var` and unnamed parameters, overloaded methods that take lambdas, recursive lambdas and deferred execution.
