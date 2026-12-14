---
title: "Reference: Reading Guide, Glossary and Further Reading"
slug: "java-series-guide-and-glossary"
date: "2026-12-14"
updated: "2026-12-14"
description: "How the Java series is written and how to move through it: the reading conventions, a map of the parts, routes for different goals, a glossary that links each term to the chapter that teaches it, and further reading."
tags: [java, reference, glossary, reading-guide, bibliography, java-versions, lts]
series: "Java"
series_order: 86
teaches: [series-conventions, java-glossary, java-further-reading]
mentions: [how-java-evolves, jdk-jre-jvm, jep-version-matrix, functional-interface-reference, lambda-expressions, target-typing]
prerequisites: []
merged_from: []
---

This page explains how the Java series is written, what a label such as "Java 21+" promises and how the parts fit together, with routes for different goals. It ends with a glossary that links each term to its chapter, and with the books, specifications and papers the chapters draw on.

## How a chapter is built {#conventions}

Every chapter opens with a short motivation and its prerequisites, and each section moves from why the idea matters, through the idea in plain words, a picture and a small example, to the precise rule. The example comes first because a rule is easier to remember once you have seen it work. A chapter uses only what earlier chapters taught: an earlier idea is recalled with a link, and a later one gets a short preview and a forward link.

### Three ways of looking at an idea {#lenses}

Most ideas are shown through up to three lenses.

- **Using it.** The main text shows a feature as you would use it at work. It is always read and never depends on the boxes below.
- **Looking inside.** How a feature really works: the bytecode the compiler emits, the code inside the JDK, what the virtual machine does, what a measurement shows. These sit in "Going deeper" boxes. A few chapters, such as [Lambdas under the hood](/lambdas-under-the-hood) and [Inside java.util.stream](/stream-internals), work at this level throughout.
- **The idea behind it.** Some code is an instance of a named general concept, such as a fold, a monoid or a sum type. The series names the concept only after you have used it in Java, in a "Going deeper" box or in a chapter such as [the patterns behind the types](/monoids-functors-monads).

On a first reading you can skip every "Going deeper" box without missing anything a later main text needs. Interview candidates should return to them: they answer the usual follow-up questions, such as what the compiler generates or why an operation is safe in parallel.

![A tall diagram of one chapter page, top to bottom: the motivation and prerequisites; the main text, marked "read always"; a complete program followed by its output block; a Going deeper box, marked "skip on a first reading"; a problem with a collapsed Show solution box, marked "try first, then open"; and the quiz at the end. Labels on the right name the lenses: the main text is "using it", and the Going deeper box holds "looking inside" and "the idea behind it".](figures/chapter-anatomy.svg)

*Figure 1. The parts of a chapter page, and which of them can wait for a second reading.*

<Quiz id="q1" />

### Boxes, problems and quizzes {#boxes}

- A **warning** box describes a mistake that compiles, often runs, and fails later, and ends with the fix. Classic interview traps, such as comparing strings with `==`, appear this way.
- A **definition** box states a term or rule precisely when the chapter relies on it.
- A **problem** is followed by a collapsed **Show solution** box with numbered steps. Try the problem first.
- An **On a real machine** box shows timings or benchmark results and names the processor. The main text uses only rounded ratios, because such numbers vary between machines.
- Each chapter ends with a **quiz** that moves from quick checks to interview-level questions and explains every answer.

### Programs and their output {#listings}

A code block that starts with `package`, `import` or a class declaration is a complete file you can compile and run. The block after it holds exactly what the program printed when it was compiled and run with JDK 25:

```java id="greetings" title="Greetings.java"
package vf.ch00;

import java.util.List;
import java.util.function.Function;
import java.util.function.Predicate;

public class Greetings {

    public static void main(String[] args) {
        Function<String, String> trim = String::strip;
        Function<String, String> shout = s -> s.toUpperCase() + "!";
        Function<String, String> greet = trim.andThen(shout);

        Predicate<String> blank = String::isBlank;
        List<String> names = List.of("  ada ", "", " grace", "   ");

        names.stream()
             .filter(Predicate.not(blank))
             .map(greet)
             .forEach(System.out::println);
    }
}
```

```text id="greetings-out" output-of="greetings"
ADA!
GRACE!
```

Code from the later parts always has a `package` line, which matters when you run it yourself. In an ordinary folder, `javac Greetings.java` and then `java Greetings` stops with "Could not find or load main class Greetings", because the class is `vf.ch00.Greetings`, and `java Greetings.java` rejects a file whose folder does not match its package. Compile with `javac -d out Greetings.java`, which writes `out/vf/ch00/Greetings.class`, then run `java -cp out vf.ch00.Greetings`, as [packages and folders](/a-beginners-journey-into-java-writing-your-first-real-world-program#packages-on-disk) explains.

When only a few lines matter, a block starts mid-method. A change from older to newer Java appears as a before and an after, each labelled with the release it needs. Both fragments below keep the six-letter words of a list, convert them to upper case and sort them in reverse order. The list is `stream`, `lambda`, `record`, `yield` and `sealed`, so `yield`, with five letters, is dropped. The first is Java 7 code, with a loop, a mutable list and an anonymous `Comparator`:

```java id="legacy"
        List<String> result = new ArrayList<String>();
        for (String w : words) {
            if (w.length() == 6) {
                result.add(w.toUpperCase());
            }
        }
        Collections.sort(result, new Comparator<String>() {
            @Override
            public int compare(String a, String b) {
                return b.compareTo(a);
            }
        });
```

The second needs Java 16, the release that added `Stream.toList()`:

```java id="modern"
        List<String> result = words.stream()
                .filter(w -> w.length() == 6)
                .map(String::toUpperCase)
                .sorted(Comparator.reverseOrder())
                .toList();
```

Both programs print the same list:

```text id="modern-out" output-of="modernfilter"
[STREAM, SEALED, RECORD, LAMBDA]
```

A program over about 25 lines shows its key part, with the whole file under a "Full program" fold. Code that must not compile is followed by the error exactly as `javac` reported it. Output that changes between runs, such as hash codes, thread names or timings, is not presented as fixed. The early chapters write `public static void main(String[] args)` and spell out types, and `var` appears only after [its chapter](/var-type-inference). Many programs in the first eight parts borrow names from a small library-lending domain, with books, members, loans and catalog numbers such as 101 and 102, but every program stands alone.

### Version labels {#versions}

A new Java release ships every six months, in March and September. Since Java 17, every fourth release, one every two years, is a long-term support (LTS) release that vendors keep patching for years. Because your project may not run the newest release, the series says which release introduced each feature.

- "Java 16+" or "since Java 16" means the feature, class or method became a permanent part of Java SE in release 16. Code that uses it runs on 16 and every later release, and does not compile with `--release 15`.
- "Final in Java 21" marks a feature that was previewed before it became permanent. Pattern matching for `switch`, for example, was a preview in Java 17 to 20.
- "Preview in Java 25" marks a feature that is complete but not yet permanent, so it may still change or be withdrawn. Its code must be compiled for exactly that release, and both `javac` and `java` need `--enable-preview`. The series uses three Java 25 previews: structured concurrency (JEP 505), stable values (JEP 502) and primitive types in patterns (JEP 507).
- An incubator module holds an API still being designed, in a module named `jdk.incubator.*` that you add with `--add-modules`. The Vector API, the example, appears only in [the road ahead](/java-road-ahead).

Most code bases move between LTS releases:

| Release | Released | Headline features |
|---|---|---|
| Java 8 | March 2014 | lambdas, streams, default methods, java.time |
| Java 11 | September 2018 | `var` in lambda parameters, single-file launch, `HttpClient` |
| Java 17 | September 2021 | sealed classes; the first LTS with records, text blocks and switch expressions |
| Java 21 | September 2023 | virtual threads, pattern matching for `switch`, record patterns, sequenced collections |
| Java 25 | September 2025 | compact source files, scoped values, flexible constructor bodies, module imports |

The release-by-release list is in [migrating from Java 8 to 25](/java-8-to-25-migration).

<Quiz id="q2" />

<Quiz id="q3" />

<Quiz id="q4" />

## The series at a glance {#map}

The first eight parts form a complete undergraduate course, from the first program to threads and the inside of the JVM. The lambda chapters of Part 5 come early so that generics, collections, I/O and threads can use lambdas. The later parts cover modern Java in depth.

| Part | What you gain |
|---|---|
| Part 1: Getting started | JDK tools, types, conversions, references, garbage collection. Start with [your first program](/a-beginners-journey-into-java-writing-your-first-real-world-program). |
| Part 2: Language basics | operators, control flow, methods, console I/O. Start with [operators](/java-operators-and-expressions). |
| Part 3: Classes and objects | inheritance, the Object class, interfaces, enums, packages. Start with [thinking in objects](/introduction-to-object-oriented-programming-using-java). |
| Part 4: Exceptions, builds and text | exceptions, builds, arrays, strings, dates, money, `var`, two puzzle sets. Start with [exceptions](/java-exception-handling). |
| Part 5: The functional turn | lambdas, functional interfaces, method references. Start with [lambdas](/introduction-to-functional-programming-in-java). |
| Part 6: Generics and collections | type parameters, wildcards, the collections framework. Start with [generics](/generics-in-java). |
| Part 7: Input and output | byte and character streams, serialization, NIO.2. Start with [classic I/O](/traditional-java-io). |
| Part 8: Concurrency and the JVM | threads, the memory model, java.util.concurrent, JVM memory, an interview review. Start with [threads](/introduction-to-multithreading-in-java). |
| Part 9: Functions in depth | composition, comparators, bytecode. Start with [composing functions](/composing-functions). |
| Part 10: Streams in depth | pipelines, collectors, gatherers, internals, parallel streams. Start with [first streams](/do-you-know-java-streams). |
| Part 11: Data as values | immutability, records, sealed types, pattern matching. Start with [immutability](/immutability-in-java). |
| Part 12: Functional design | Optional, Result, laziness, patterns, case studies, architecture. Start with [Optional](/optional-done-right). |
| Part 13: Modern concurrency | CompletableFuture, virtual threads, structured concurrency, scoped values. Start with [CompletableFuture](/completablefuture-async-pipelines). |
| Part 14: Reactive streams | the Flow API, backpressure, operators. Start with [reactive programming](/reactive-programming-in-java). |
| Part 15: Platform topics | reflection, JDBC, Swing, sockets, selectors, HTTP. Start with [reflection](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection). |
| Part 16: Testing and performance | JUnit, property-based tests, JMH, profiling. Start with [testing](/testing-functional-java). |
| Parts 17 and 18: Practice and outlook | puzzles, refactoring katas, migration, future Java. Start with [modern gotchas](/modern-java-gotchas). |
| Reference pages | functional interfaces, the JDK toolbox, this guide. Start with [functional interfaces](/java-reference-functional-interfaces). |

![A map in three bands. The top band is the course, read in order: Parts 1 and 2 basics, Parts 3 and 4 objects, exceptions and text, Part 5 lambdas, and Parts 6 to 8 generics, collections, I/O and threads, joined by downward arrows. An arrow leads to the middle band, modern Java in depth, which you can start at any box: Parts 9 and 10 functions and streams, Parts 11 and 12 data as values and design, Parts 13 and 14 concurrency and reactive streams, and Parts 15 and 16 platform, testing and performance. An arrow leads to the bottom band: Parts 17 and 18 practice and outlook, and the reference pages, which you can open at any time.](figures/series-map.svg)

*Figure 2. How the parts group: the course runs in order, and the middle band can be entered at any box once the course is done.*

<Quiz id="q5" />

## Routes through the series {#routes}

The series reads best in order, but these routes follow the real dependencies between chapters.

| Goal | Route |
|---|---|
| A first course | Parts 1 to 8 in order, the "Going deeper" boxes on a second pass. |
| Interviews | The quizzes and "Going deeper" boxes of Parts 1 to 8, [Gotchas I](/java-gotchas), [Gotchas II](/java-gotchas-objects-and-exceptions), [the interview review](/java-interview-and-viva-questions) and [modern gotchas](/modern-java-gotchas); for senior roles also [collections](/collections-in-java), [java.util.concurrent](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism) and [the JVM](/inside-the-jvm-memory-class-loading-and-gc). |
| Modern Java at work | Skim Part 5, then Parts 9 to 16 in order. |
| Streams first | Skim [functional interfaces](/java-functional-interfaces), [composition](/composing-functions) and [comparators](/comparators-the-functional-way); then Part 10 and [performance](/performance-of-modern-java). |
| What is new since Java 21 | [Compact source files](/a-beginners-journey-into-java-writing-your-first-real-world-program), [gatherers](/stream-gatherers), [sequenced collections](/functional-collections-api), [flexible constructors](/java-records), [patterns](/switch-and-pattern-matching), [record patterns](/record-and-unnamed-patterns), [virtual threads](/java-virtual-threads), [structured concurrency](/structured-concurrency), [scoped values](/scoped-values). |
| Concurrency first | [Threads](/introduction-to-multithreading-in-java), [java.util.concurrent](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism), then Part 13; some examples use the `Result` of [errors as values](/errors-as-values). |
| Modelling data | Part 11, [Optional](/optional-done-right), [errors as values](/errors-as-values), [the interpreter](/interpreter-over-a-sealed-ast). |
| Migrating code | [Stream anti-patterns](/stream-anti-patterns), [design patterns](/functional-design-patterns), [katas](/refactoring-katas), [the cheatsheet](/java-8-to-25-migration). |

## Glossary {#glossary}

Each term links to the chapter that explains it.

### A and B {#gloss-ab}

- **[Abstract class](/java-interfaces-and-abstract-classes)**: a class that cannot be instantiated; it may hold state, constructors and partial implementations for subclasses.
- **[Access modifier](/packages-nested-classes-and-access-control-in-java)**: `private`, package-private (no keyword), `protected` or `public`, which limit who may use a member.
- **[Accumulator](/custom-collectors)**: the function a collector or fold uses to add one element to a partial result.
- **[Algebraic data type](/algebraic-data-types)**: a type built from product types ("this and that") and sum types ("this or that"); in Java, records and sealed interfaces.
- **[Annotation](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection)**: metadata such as `@Override` on a declaration; with runtime retention, reflection can read it.
- **[Applicative](/monoids-functors-monads)**: a context that combines independent computations, such as a validation collecting every error; it sits between a functor and a monad.
- **[Associativity](/stream-terminal-operations)**: the law $(a \oplus b) \oplus c = a \oplus (b \oplus c)$, which lets a parallel stream split a reduction without changing the answer.
- **[Atomic variable](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism)**: an object such as `AtomicInteger` whose updates use compare-and-set, so they are atomic without a lock.
- **[Autoboxing](/basics-of-java-for-c-programmers)**: automatic conversion between a primitive such as `int` and its wrapper `Integer`; unboxing `null` throws `NullPointerException`.
- **[Backpressure](/reactive-programming-in-java)**: a slow consumer telling a fast producer how much it can take, with `request(n)` in the Flow API.
- **[BigDecimal](/dates-money-and-big-numbers)**: an arbitrary-precision decimal, used for money because a `double` cannot hold 0.1 exactly.
- **[Bootstrap method](/lambdas-under-the-hood)**: the method an `invokedynamic` instruction calls once to link itself; for lambdas, `LambdaMetafactory.metafactory`.
- **[Boxing cost](/primitive-streams)**: an allocation and an indirection per boxed value, the reason `IntStream` and the other primitive specializations exist.
- **[Build tool](/java-build-tools-maven-gradle)**: Maven or Gradle, which compile, test and package a project and fetch its dependencies.
- **[Bytecode](/a-beginners-journey-into-java-writing-your-first-real-world-program)**: the JVM's instruction set, which `javac` writes into class files.

<Quiz id="q6" />

### C {#gloss-c}

- **[Canonical constructor](/java-records)**: the record constructor whose parameters are exactly its components.
- **[Capture](/introduction-to-functional-programming-in-java)**: a lambda's use of a local variable from the enclosing scope. Java copies the value, so the variable must be effectively final. A function with its captured variables is a **closure**.
- **[Carrier thread](/java-virtual-threads)**: the platform thread a virtual thread runs on while it is not blocked.
- **[Catamorphism](/recursion-folds-and-trampolines)**: the general fold, replacing each constructor of a recursive type with a function. Its dual, building a structure from a seed, is an **anamorphism**.
- **[Characteristics](/stream-internals)**: flags that a spliterator declares (such as `ORDERED` or `SIZED`) or a collector declares (`CONCURRENT`, `UNORDERED`, `IDENTITY_FINISH`) so the library can optimize.
- **[Checked exception](/java-exception-handling)**: an `Exception` that is not a `RuntimeException`, which you must catch or declare with `throws`.
- **[Class loader](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection)**: the object that finds a class's bytes and defines the class, asking its parent loader first.
- **[Class loading](/inside-the-jvm-memory-class-loading-and-gc)**: before first use a class is loaded, linked (verified, prepared and, possibly lazily, resolved) and initialized, which runs its static initializers.
- **[Classpath](/a-beginners-journey-into-java-writing-your-first-real-world-program)**: the directories and jar files where `javac` and `java` look for classes, set with `-cp`.
- **[Collector](/collectors-in-depth)**: a recipe for a mutable reduction: supplier, accumulator, combiner and finisher.
- **[Combinator](/composing-functions)**: a function that builds functions, parsers or comparators from others, such as `andThen` or `thenComparing`.
- **[Compact constructor](/java-records)**: a record constructor without a parameter list, which validates or normalizes components before they are assigned.
- **[Compact source file](/a-beginners-journey-into-java-writing-your-first-real-world-program)**: a Java 25 source file without a class declaration, whose `main` need not be `static` or `public`.
- **[CompletableFuture](/completablefuture-async-pipelines)**: a future you can complete later and chain with `thenApply`, `thenCompose` and `thenCombine`.
- **[Composition](/composing-functions)**: feeding one function's output to another; `f.andThen(g)` runs `f` first, `f.compose(g)` runs `g` first.
- **[Currying](/composing-functions)**: turning a two-argument function into a one-argument function that returns a function. Fixing some arguments is **partial application**.

### D and E {#gloss-de}

- **[Data race](/introduction-to-multithreading-in-java)**: two threads access a variable with no happens-before order between them, and at least one writes.
- **[Data-oriented programming](/algebraic-data-types)**: modelling a domain as records and sealed types and writing behaviour as functions over them.
- **[Deadlock](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism)**: threads waiting forever for each other's locks, as when two transfers lock two accounts in opposite orders; one global lock order prevents it.
- **[Decorator](/traditional-java-io)**: an object that wraps another of the same type to add behaviour, as `BufferedReader` wraps a `Reader`.
- **[Default method](/java-interfaces-and-abstract-classes)**: an interface method with a body (Java 8), so interfaces can grow without breaking implementations.
- **[Deferred execution](/lambda-expressions-in-depth)**: passing code as a value so it runs later or not at all, as in `orElseGet`.
- **[Dominance](/switch-and-pattern-matching)**: the rule that a `case` label must not be made unreachable by an earlier, more general one.
- **[Dynamic dispatch](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes)**: choosing a method body at run time from the object's actual class.
- **[Effectively final](/introduction-to-functional-programming-in-java)**: a local variable never reassigned after initialization; only such variables can be captured.
- **[Encounter order](/do-you-know-java-streams)**: the order in which a stream's source presents elements, which `findFirst` and `forEachOrdered` respect.
- **[Enum](/java-enums)**: a class with a fixed set of named instances, which may have fields and methods.
- **[equals and hashCode](/java-object-methods)**: `equals` must be reflexive, symmetric, transitive and consistent, and equal objects need equal hash codes, so override both or neither.
- **[Erasure](/generics-in-java)**: the compiler's removal of type arguments after checking them; `List<String>` is a plain `List` at run time.
- **[Event dispatch thread](/introduction-to-swing)**: the one thread on which Swing builds components and runs listeners.
- **[Executor](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism)**: an object that runs submitted tasks, usually on a thread pool. Its subinterface `ExecutorService` adds `submit`, which returns a `Future` for each task, and `shutdown`.
- **[Exhaustiveness](/sealed-types)**: the compiler's check that a `switch` covers every value, which sealed types allow without a `default`.
- **[Expression problem](/algebraic-data-types)**: subclasses make new data variants easy to add, functions over sealed types make new operations easy, and supporting both at once is hard.

### F and G {#gloss-fg}

- **[Fail-fast iterator](/collections-in-java)**: an iterator that throws `ConcurrentModificationException` when its collection changes structurally behind its back.
- **[First-class function](/composing-functions)**: a function stored, passed and returned like any value. One that takes or returns a function is **higher-order**.
- **[Fold](/recursion-folds-and-trampolines)**: reducing a structure to one value with a function and a starting value; `reduce` and collectors are folds.
- **[Functional core, imperative shell](/functional-architecture)**: pure functions make every decision, and a thin outer layer performs the effects.
- **[Functional interface](/java-functional-interfaces)**: an interface with exactly one abstract method, implementable by a lambda; public `Object` methods do not count.
- **[Functor](/monoids-functors-monads)**: a context with a `map` that obeys the identity and composition laws, such as `Optional` or `Stream`.
- **[Garbage collection](/inside-the-jvm-memory-class-loading-and-gc)**: reclaiming objects no longer reachable from a root, such as a live thread's local variable or a static field.
- **[Gatherer](/stream-gatherers)**: a user-defined intermediate stream operation (Java 24) with state, able to emit any number of elements and stop early.
- **[Guard](/switch-and-pattern-matching)**: a `when` condition attached to a `case` pattern.

### H and I {#gloss-hi}

- **[Happens-before](/introduction-to-multithreading-in-java)**: the memory model's ordering between actions: if a write happens before a read of the same variable, the read sees that write or a later one; without such an edge it may see a stale value. Monitor release, `volatile` writes, `start` and `join` create such edges.
- **[HashMap internals](/collections-in-java)**: an array of buckets indexed by hash, doubled when the size passes capacity times the load factor (0.75 by default); since Java 8 a crowded bucket in a table of at least 64 buckets becomes a tree.
- **[Heap](/inside-the-jvm-memory-class-loading-and-gc)**: the shared area for all objects and arrays; each thread's locals live in frames on its own stack.
- **[Hidden class](/lambdas-under-the-hood)**: a class created at run time that no other class can name (Java 15), used for lambdas.
- **[Identity element](/stream-terminal-operations)**: a value that changes nothing when combined, such as 0 for addition.
- **[Immutability](/immutability-in-java)**: observable state that cannot change after construction. An unmodifiable view only blocks changes made through it.
- **[Initialization order](/introduction-to-classes-objects-in-java)**: static initializers once per class; then per object any statements before `super(...)` (Java 25), the superclass constructor, field initializers and instance blocks in source order, and the rest of the constructor.
- **[Inner class](/packages-nested-classes-and-access-control-in-java)**: a non-static nested class, which keeps a hidden reference to its enclosing instance; a static nested class has none.
- **[Integer cache](/basics-of-java-for-c-programmers)**: autoboxing reuses `Integer` objects from −128 to 127, so `==` on two boxed values is guaranteed true for 100, and with default settings false for 1000 (the upper bound can be raised).
- **[Interface](/java-interfaces-and-abstract-classes)**: a type that declares a contract; a class may implement many.
- **[Intermediate operation](/stream-intermediate-operations)**: a lazy stream operation such as `map` that returns a stream. A **stateful** one, such as `sorted`, remembers elements.
- **[Internal iteration](/do-you-know-java-streams)**: the library drives the loop and you supply the per-element behaviour.
- **[invokedynamic](/lambdas-under-the-hood)**: the bytecode instruction linked at run time by a bootstrap method, used for lambdas, string concatenation and pattern `switch`.

<Quiz id="q7" />

### J to L {#gloss-jl}

- **[java.time](/dates-money-and-big-numbers)**: the immutable date and time API of Java 8, with `Instant`, `LocalDate` and friends.
- **[JDK, JRE and JVM](/a-beginners-journey-into-java-writing-your-first-real-world-program)**: the developer kit, the runtime (class library plus JVM), and the virtual machine that executes bytecode.
- **[JEP](/introduction-to-functional-programming-in-java)**: a numbered JDK Enhancement Proposal describing one change, such as JEP 395 for records.
- **[JIT compiler](/performance-of-modern-java)**: compiles hot bytecode to machine code while the program runs, inlining small methods. A call site with too many receiver classes to inline is **megamorphic**.
- **[JMH](/performance-of-modern-java)**: the Java Microbenchmark Harness, which adds warm-up, forks and statistics so the JIT does not distort results.
- **[Joiner](/structured-concurrency)**: the policy of a `StructuredTaskScope` that decides when it is done and what `join` returns.
- **[Lambda expression](/introduction-to-functional-programming-in-java)**: an anonymous function such as `s -> s.length()`, typed by the functional interface its context expects (**target typing**).
- **[Law](/monoids-functors-monads)**: an equation an abstraction must satisfy, such as associativity; laws can be tested as properties.
- **[Laziness](/laziness-and-memoization)**: delaying a computation until it is needed. Java evaluates arguments before a call, which is **strict evaluation**.
- **[Lens](/immutable-updates)**: a composable getter and setter for one part of an immutable structure.
- **[LTS release](/introduction-to-functional-programming-in-java)**: a long-term support release; Java 8, 11 and 17 were LTS, and since 17 one comes every two years.

### M to O {#gloss-mo}

- **[Memoization](/laziness-and-memoization)**: caching results by argument so each is computed at most once.
- **[Method reference](/java-method-references)**: a compact lambda such as `String::length`, in four kinds: static, bound, unbound and constructor.
- **[Monad](/monoids-functors-monads)**: a context with a `flatMap` that chains dependent steps and obeys three laws; `Optional` and `Stream` come close.
- **[Monitor](/introduction-to-multithreading-in-java)**: the lock in every object, taken by `synchronized` and used by `wait` and `notify`.
- **[Monoid](/monoids-functors-monads)**: a type with an associative combining operation and an identity element.
- **[Mutable reduction](/stream-terminal-operations)**: accumulating into a container such as a list instead of making a new value per step, as `collect` does.
- **[NIO buffer](/java-nio-building-scalable-and-high-performance-applications)**: a fixed block of memory with a position and a limit, which channels read into and write from.
- **[Optional](/optional-done-right)**: a container for one value or none, meant as a return type.
- **[Overloading and overriding](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes)**: overloads differ in parameters and are chosen at compile time; an override has the same signature and is chosen at run time.

### P {#gloss-p}

- **[Pass-by-value](/java-control-flow-and-methods)**: every argument is copied. A copied reference lets a method change the object but not the caller's variable.
- **[Pattern matching](/switch-and-pattern-matching)**: testing a value's shape and extracting parts in one step, with `instanceof` (Java 16) or `switch` (Java 21). A **record pattern** such as `Point(var x, var y)` binds components.
- **[PECS](/generics-in-java)**: "producer `extends`, consumer `super`", the rule for choosing wildcards.
- **[Persistent data structure](/immutability-in-java)**: an immutable structure whose updates return new versions sharing most parts with the old.
- **[Pinning](/java-virtual-threads)**: a blocked virtual thread that cannot leave its carrier, as in native code; since Java 24 `synchronized` no longer pins.
- **[Point-free style](/composing-functions)**: defining functions by composition without naming arguments.
- **[PreparedStatement](/introduction-to-jdbc)**: SQL with `?` placeholders; binding values instead of pasting them into the text prevents SQL injection.
- **[Preview feature](/introduction-to-functional-programming-in-java)**: a complete but not yet permanent feature, enabled with `--enable-preview`.
- **[Primitive type](/basics-of-java-for-c-programmers)**: one of eight built-in value types such as `int` and `double`. Widening is automatic, although `int` or `long` to `float` and `long` to `double` can lose precision; narrowing needs a cast and can lose information.
- **[Product type](/algebraic-data-types)**: a type holding one value of each component type, such as a record.
- **[Property-based testing](/testing-functional-java)**: checking a property on many generated inputs and shrinking failures to a minimal example.
- **[Pure function](/functional-architecture)**: a function whose result depends only on its arguments, with no side effects.

<Quiz id="q8" />

### R {#gloss-r}

- **[Railway-oriented programming](/errors-as-values)**: failing steps pictured as two tracks, success and failure, with `flatMap` as the switch.
- **[Reactive Streams](/reactive-programming-in-java)**: the `Publisher`, `Subscriber`, `Subscription` and `Processor` protocol, in the JDK as `Flow` since Java 9.
- **[Record](/java-records)**: a shallowly immutable carrier for fixed values, with generated accessors, `equals`, `hashCode` and `toString` (Java 16).
- **[Reference](/basics-of-java-for-c-programmers)**: a value that locates an object; `==` on references asks whether they point to the same object.
- **[Reflection](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection)**: inspecting and using classes, methods and fields at run time.
- **[Result](/errors-as-values)**: a success or an error, which puts failure in a method's type. **Validation** collects every error instead of stopping at the first.

### S {#gloss-s}

- **[Scoped value](/scoped-values)**: an immutable value bound for one call and visible to all it runs, including subtasks; final in Java 25.
- **[Sealed type](/sealed-types)**: a class or interface that lists its permitted subtypes (Java 17).
- **[Selector](/java-nio-selectors)**: watches many non-blocking channels and reports which are ready, so one thread serves many connections.
- **[Sequenced collection](/collections-in-java)**: a collection with a defined order and first and last elements (Java 21).
- **[Serialization](/traditional-java-io)**: turning objects into bytes and back; deserializing untrusted bytes is a security risk.
- **[Short-circuiting](/java-operators-and-expressions)**: finishing early. `&&` and `||` skip the right operand when the left decides, and `findFirst` or `limit` can stop a stream early.
- **[Side effect](/introduction-to-functional-programming-in-java)**: anything a function does besides returning a value, such as changing state, I/O or throwing.
- **[Sink](/stream-internals)**: the object a stream stage uses to push elements to the next stage.
- **[Socket](/socket-programming-in-java-understanding-tcp-communication)**: a connection endpoint. TCP carries a reliable byte stream; UDP sends datagrams that may be lost or reordered.
- **[Spliterator](/stream-internals)**: the iterator behind every stream, which can also split its source for parallel work.
- **[Stable value](/laziness-and-memoization)**: a Java 25 preview API for a value computed at most once, which the JVM may treat as a constant.
- **[Static member](/introduction-to-classes-objects-in-java)**: a field or method of the class itself, shared by all instances.
- **[Stream](/do-you-know-java-streams)**: a source, lazy intermediate operations and one terminal operation, traversable only once.
- **[String pool](/arrays-strings-and-stringbuilder-in-java)**: the JVM's table of shared strings; equal literals are the same object, while strings built at run time usually are not.
- **[StringBuilder](/arrays-strings-and-stringbuilder-in-java)**: a mutable character sequence; `String` is immutable, so `+=` in a loop copies the text each time.
- **[Structural recursion](/recursion-folds-and-trampolines)**: recursion that follows a recursive type's shape, one case per variant.
- **[Structured concurrency](/structured-concurrency)**: concurrent subtasks treated as one unit of work inside one block; a preview in Java 25.
- **[Sum type](/algebraic-data-types)**: a type whose values are exactly one of several variants, such as a sealed interface of records.
- **[Suppressed exception](/java-exception-handling)**: an exception thrown while closing a resource after the body threw, attached to the first and read with `getSuppressed()`.

### T and U {#gloss-tu}

- **[Tail call](/recursion-folds-and-trampolines)**: a call that is a method's last action. Java does not eliminate them, so deep recursion can overflow the stack; a **trampoline** loop turns it into iteration.
- **[Terminal operation](/stream-terminal-operations)**: the stream operation, such as `collect`, that starts evaluation and produces a result.
- **[Text block](/arrays-strings-and-stringbuilder-in-java)**: a multi-line string literal between triple quotes (Java 15).
- **[Thunk](/laziness-and-memoization)**: a computation wrapped to run later; in Java, a `Supplier`.
- **[try-with-resources](/java-exception-handling)**: a `try` that closes its `AutoCloseable` resources in reverse order however the block ends.
- **[Unfold](/recursion-folds-and-trampolines)**: building a sequence from a seed and a step function, as `Stream.iterate` does.
- **[Unnamed variable](/record-and-unnamed-patterns)**: the `_` for a variable or pattern component you do not use (Java 22).
- **[Upcast and downcast](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes)**: assigning to a supertype is always allowed; a downcast is checked at run time and can throw `ClassCastException`.

### V and W {#gloss-vw}

- **[Value-based class](/optional-done-right)**: a class such as `Optional` whose instances should be compared with `equals` and not used with `==` or as locks.
- **[var](/var-type-inference)**: a local variable whose static type is inferred from its initializer (Java 10).
- **[Variance](/generics-in-java)**: how subtyping of type arguments carries over to generic types. Arrays are covariant, generics invariant, and wildcards state what a method needs.
- **[Virtual thread](/java-virtual-threads)**: a lightweight thread scheduled by the JDK, cheap enough for one per task (Java 21).
- **[Void compatibility](/lambda-expressions-in-depth)**: a lambda whose body is a statement expression, such as a method call, may implement a `void` method even though the expression has a value.
- **[volatile](/introduction-to-multithreading-in-java)**: makes each write visible to later reads in other threads and prevents reordering around it, but does not make `count++` atomic.
- **[Wildcard capture](/generics-in-depth)**: the compiler's name for the type behind a `?`, used through a generic helper method.
- **[Wither](/immutable-updates)**: a method returning a copy of an immutable object with one component changed.

## Further reading {#reading}

### The specifications {#specs}

- *The Java Language Specification* and *The Java Virtual Machine Specification*, Java SE 25 editions, at docs.oracle.com/javase/specs: the final word on what a program means and on class files and bytecode.
- The JEP index at openjdk.org/jeps/0, with the proposal behind every feature the series names.
- The JDK Javadoc, above all the package documentation of `java.util.function`, `java.util.stream` and `java.util.concurrent`.

### Books {#books}

- Joshua Bloch, *Effective Java*, third edition (Addison-Wesley, 2018): the standard advice on classes, generics, lambdas, streams and concurrency.
- Brian Goetz and others, *Java Concurrency in Practice* (Addison-Wesley, 2006): the memory model, safe publication and java.util.concurrent.
- Raoul-Gabriel Urma, Mario Fusco and Alan Mycroft, *Modern Java in Action* (Manning, 2018): lambdas, streams, `CompletableFuture` and reactive programming.
- Joshua Bloch and Neal Gafter, *Java Puzzlers* (Addison-Wesley, 2005), in the spirit of the gotcha chapters.
- Maurice Naftalin and Philip Wadler, *Java Generics and Collections* (O'Reilly).
- Chris Okasaki, *Purely Functional Data Structures* (1998), and Paul Chiusano and Rúnar Bjarnason, *Functional Programming in Scala* (2014).
- Robert Nystrom, *Crafting Interpreters* (2021); Michael Feathers, *Working Effectively with Legacy Code* (2004); Martin Fowler, *Refactoring*, second edition (2018).

### Articles and papers {#papers}

- Brian Goetz, *State of the Lambda* and *Translation of Lambda Expressions* (OpenJDK project documents), and *Data-Oriented Programming in Java* (InfoQ, 2022).
- Stuart Marks, *Local Variable Type Inference: Style Guidelines*; Doug Lea, *A Java Fork/Join Framework*.
- John Hughes, *Why Functional Programming Matters* (1989); Graham Hutton, *A Tutorial on the Universality and Expressiveness of Fold* (1999).
- Philip Wadler, *The Expression Problem* (1998); Scott Wlaschin, *Railway Oriented Programming* (2014); Alexis King, *Parse, Don't Validate* (2019).
- Ron Pressler's *State of Loom* articles; Nathaniel J. Smith, *Notes on Structured Concurrency* (2018).
- Koen Claessen and John Hughes, *QuickCheck* (2000), the origin of property-based testing; Aleksey Shipilëv, *JVM Anatomy Quarks*.

To follow Java after this series, watch the JEPs targeted to each release, and read [the road ahead](/java-road-ahead) for Valhalla, Amber, Babylon and the other projects shaping the next releases.
