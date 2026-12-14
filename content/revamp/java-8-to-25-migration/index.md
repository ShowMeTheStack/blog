---
title: "Migrating from Java 8 to 25: A Version-by-Version Cheatsheet"
slug: "java-8-to-25-migration"
date: "2026-12-14"
updated: "2026-12-14"
description: "Most teams move between long-term-support releases. This chapter takes the four steps from Java 8 to Java 25 one at a time: the idioms worth adopting at each step, the changes that break existing programs, the removals to check before an upgrade, and a feature matrix that links every feature to the chapter that teaches it."
tags: [java, migration, upgrade, lts, deprecation, removal, jep, javac-release, modules, strong-encapsulation]
series: "Java"
series_order: 82
teaches: [migration-8-to-11, migration-11-to-17, migration-17-to-21, migration-21-to-25, removals-and-deprecations, jep-version-matrix]
mentions: [how-java-evolves, bytecode-and-class-files, collection-factories, stream-tolist-vs-collectors-tolist, records, sealed-classes, pattern-matching-switch, record-patterns, sequenced-collections, virtual-threads, builtin-gatherers, scopedvalue-binding, flexible-constructor-bodies, unnamed-variables-and-patterns, compact-source-files-jdk25, jpms-modules-overview, default-charset-utf8-jep400, cleaner-vs-finalize, helpful-null-pointer-messages, string-templates-withdrawn, stable-values, structuredtaskscope, primitive-type-patterns]
prerequisites: [how-java-evolves, bytecode-and-class-files]
merged_from: []
---

Most Java teams do not upgrade one release at a time. They move from one long-term-support (LTS) release to the next: 8 to 11, 11 to 17, 17 to 21 and 21 to 25. This chapter follows the same four steps. Each step has a table of old idioms next to their replacements, with the release that introduced the replacement and the chapter of this series that teaches it, followed by a before-and-after listing and a list of the changes that break existing programs. A section on removals and a feature matrix close the chapter, so it also serves as a reference page.

Two rules make an upgrade uneventful. First, change the build before the code: compile and test the unchanged program on the new JDK, and adopt new idioms only after the tests pass, one module at a time. Second, read the removals before the upgrade rather than after the first failure in production.

**Prerequisites:** [How Java evolves](/introduction-to-functional-programming-in-java#how-java-evolves) for releases, JEPs and preview features, and [your first Java program](/a-beginners-journey-into-java-writing-your-first-real-world-program#jdk-jvm) for what `javac` writes into a class file. Each feature here appears only as far as a migration needs it, with a link to the chapter that teaches it.

## Four steps between five LTS releases {#lts-steps}

Since Java 10 in March 2018, a new feature release has appeared every six months, in March and September. Most releases receive updates only until the next one ships. A few are long-term-support releases, for which vendors such as Oracle, Red Hat, Amazon and Eclipse Adoptium publish security and bug fixes for years. LTS is a promise made by vendors, and the OpenJDK code of an LTS release is built like any other. Java 8 appeared in March 2014, Java 11 in September 2018 and Java 17 in September 2021. Since then every fourth release has been an LTS, one every two years: Java 21 in September 2023 and Java 25 in September 2025.

![A vertical timeline with five LTS releases: Java 8 in 2014, Java 11 in 2018, Java 17 in 2021, Java 21 in 2023 and Java 25 in 2025, with a note that releases come every six months from Java 10 in 2018. Between each pair of releases a box names the step. From 8 to 11: collection factories, var and the HTTP client arrive, and the Java EE modules are removed. From 11 to 17: records, sealed types and text blocks arrive, and JDK internals are strongly encapsulated. From 17 to 21: pattern matching for switch, virtual threads and sequenced collections arrive, and UTF-8 becomes the default charset. From 21 to 25: gatherers, scoped values and compact source files arrive, and the Security Manager is disabled.](figures/release-train.svg)

*Figure 1. The four LTS-to-LTS steps, each with the features most teams adopt and the change most likely to break a build.*

A feature reaches its final form in stages ([how Java evolves](/introduction-to-functional-programming-in-java#how-java-evolves)). A JEP (JDK Enhancement Proposal) describes it, and many language features first ship as a **preview**, which must be switched on with `--enable-preview` when compiling and running and may still change or disappear. [String templates](/java-road-ahead#templates), for example, were previews in Java 21 and 22 and were dropped in Java 23. Only final features belong in production code, and this chapter labels every preview as one.

<Quiz id="q1" />

## Build first, then code {#build-first}

An upgrade that changes the JDK and rewrites code at the same time mixes two kinds of failure, and when a test fails nobody knows which change caused it. The safe order has three stages. First, build and test the unchanged code with the new JDK while still targeting the old release. Second, fix what breaks: removed modules, internal APIs and JVM flags, all covered below. Third, raise the target release and adopt the new idioms gradually.

The target release is recorded in every class file as its [major version](/a-beginners-journey-into-java-writing-your-first-real-world-program#jdk-jvm), which is the feature release plus 44: 52 for Java 8, 55 for Java 11, 61 for Java 17, 65 for Java 21 and 69 for Java 25. A JVM runs class files of its own version and all older ones, and it rejects a newer class file with `UnsupportedClassVersionError`.

Targeting an old release from a new JDK needs the right flag. `javac --release N` (Java 9, JEP 247) compiles the language of release N and checks every library call against the public API of release N, which the JDK ships as a table of signatures for each supported release. The older pair `-source 8 -target 8` sets only the language level and the class-file version, while method calls still resolve against the newer JDK's own library. The terminal session below uses JDK 25 tools on a file that calls `String.isBlank()`, a method added in Java 11. The second compile turns off the warnings about obsolete options, as the first one suggests.

```console id="release-session"
$ cat Trim.java
public class Trim {
    public static void main(String[] args) {
        System.out.println("   ".isBlank());
    }
}
$ javac -source 8 -target 8 Trim.java
warning: [options] bootstrap class path is not set in conjunction with -source 8
  not setting the bootstrap class path may lead to class files that cannot run on JDK 8
    --release 8 is recommended instead of -source 8 -target 8 because it sets the bootstrap class path automatically
warning: [options] source value 8 is obsolete and will be removed in a future release
warning: [options] target value 8 is obsolete and will be removed in a future release
warning: [options] To suppress warnings about obsolete options, use -Xlint:-options.
4 warnings
$ javap -v Trim.class | grep major
  major version: 52
$ java Trim
true
$ javac --release 8 -Xlint:-options Trim.java
Trim.java:3: error: cannot find symbol
        System.out.println("   ".isBlank());
                                ^
  symbol:   method isBlank()
  location: class String
1 error
```

The first compile succeeds and writes a Java 8 class file, but `javac` warns that the result may not run on Java 8. The class runs on Java 25 and prints `true`. On a Java 8 JVM the same file would load and then fail at the first call with `NoSuchMethodError`, because Java 8's `String` has no `isBlank`. With `--release 8` the mistake becomes a compile error. Build tools pass the same flag: Maven through the `maven.compiler.release` property and Gradle through `options.release`. Two JDK tools help before an upgrade: `jdeps --jdk-internals` lists the classes that use JDK internals, and `jdeprscan --release N` lists the deprecated APIs that a JAR uses. The [JDK toolbox](/java-toolbox#javac) collects the other `javac` options worth knowing.

![Two paths from the same source file through JDK 25's javac. Left, -source 8 -target 8: the compiler checks the Java 8 language but resolves String.isBlank against JDK 25's own library, so it writes a class file with major version 52 that calls a method missing from Java 8; it runs on Java 25 and throws NoSuchMethodError on Java 8. Right, --release 8: the compiler checks calls against the recorded Java 8 API, finds no isBlank, and stops with a compile error.](figures/release-flag.svg)

*Figure 2. What `-source 8 -target 8` and `--release 8` check when a newer JDK compiles for Java 8.*

> [!DEEPER] Going deeper
> A library that must run on Java 8 and still use newer APIs where they exist can ship a **multi-release JAR** (Java 9, JEP 238). Its manifest has the attribute `Multi-Release: true`, and classes under `META-INF/versions/11/` replace their counterparts in the root of the JAR when the JVM is Java 11 or newer. Older JVMs ignore the versioned folders. Each version of a class is compiled with its own `--release`, so the build, rather than the reader of the code, guarantees that the Java 8 classes call only Java 8 APIs.

<Quiz id="q2" />

<Quiz id="q3" />

## From 8 to 11 {#step-8-11}

In library terms Java 9 to 11 is the largest step: collection factories, a dozen new `Optional` and `Stream` methods, and the string methods everyone used to write by hand. It is also the step that removed the Java EE modules, which is why many 8-to-11 migrations stall on build files rather than on code.

| Instead of | Write (release) | Chapter |
|---|---|---|
| `unmodifiableList(asList(a, b))` | `List.of(a, b)`, `Set.of`, `Map.of` (Java 9) | [Immutability](/immutability-in-java) |
| `unmodifiableList(new ArrayList<>(xs))` | `List.copyOf(xs)`, `Map.copyOf` (Java 10) | [Immutability](/immutability-in-java) |
| `collect(toList())`, then wrap it | `collect(toUnmodifiableList())` (Java 10) | [Collectors](/collectors-in-depth) |
| `isPresent()` followed by `get()` | `ifPresentOrElse(f, g)` (Java 9) | [Optional](/optional-done-right) |
| `o.isPresent() ? o : other()` | `o.or(() -> other())` (Java 9) | [Optional](/optional-done-right) |
| `filter(Optional::isPresent)`, `map(get)` | `flatMap(Optional::stream)` (Java 9) | [Optional](/optional-done-right) |
| `o.get()` | `o.orElseThrow()` (Java 10) | [Optional](/optional-done-right) |
| `!o.isPresent()` | `o.isEmpty()` (Java 11) | [Optional](/optional-done-right) |
| `iterate(seed, f).limit(n)`, guessing n | `iterate(seed, hasNext, next)` (Java 9) | [Streams everywhere](/streams-everywhere) |
| a loop that stops at the first misfit | `takeWhile`, `dropWhile` (Java 9) | [Intermediate operations](/stream-intermediate-operations) |
| `filter` before `groupingBy`, losing groups | `Collectors.filtering`, `flatMapping` (Java 9) | [Collectors](/collectors-in-depth) |
| helper code repeated in default methods | `private` interface methods (Java 9) | [Interfaces](/java-interfaces-and-abstract-classes) |
| `future.get(5, SECONDS)` | `orTimeout`, `completeOnTimeout` (Java 9) | [CompletableFuture](/completablefuture-async-pipelines) |
| `Map<String, List<Order>> m = ...` | `var m = ...` (Java 10) | [var](/var-type-inference) |
| `(@Nonnull String s) -> ...` | `(@Nonnull var s) -> ...` (Java 11) | [Lambdas in depth](/lambda-expressions-in-depth) |
| `s -> !p.test(s)` | `Predicate.not(p)` (Java 11) | [Composing functions](/composing-functions) |
| `s.trim().isEmpty()`, `split("\\R")` | `isBlank()`, `strip()`, `lines()` (Java 11) | [Streams everywhere](/streams-everywhere) |
| `new String(readAllBytes(p), UTF_8)` | `Files.readString(p)` (Java 11) | [NIO](/java-nio-building-scalable-and-high-performance-applications) |
| `HttpURLConnection` | `HttpClient` (Java 11) | [HTTP](/http-client-and-server) |
| `javac Hello.java`, then `java Hello` | `java Hello.java` (Java 11) | [First program](/a-beginners-journey-into-java-writing-your-first-real-world-program) |
| a throwaway class to try one call | `jshell` (Java 9) | [First program](/a-beginners-journey-into-java-writing-your-first-real-world-program) |

The factories are the change most codebases make first. They are stricter than the code they replace. They reject `null` elements, every mutator throws `UnsupportedOperationException` (including `set`, which `Arrays.asList` allows), and `List.copyOf` takes a copy where `Collections.unmodifiableList` only wraps the original. The protection is shallow: a mutable element, such as a `StringBuilder` inside a `List.of` list, can still be changed. Here is the Java 8 code:

```java id="factories-before"
        List<String> days = Collections
            .unmodifiableList(Arrays.asList(
                "Mon", "Tue", "Wed"));
        Map<String, Integer> m =
            new HashMap<>();
        m.put("one", 1);
        m.put("two", 2);
        m = Collections.unmodifiableMap(m);
        List<String> copy =
            Collections.unmodifiableList(
                new ArrayList<>(source));
```

and the same three collections with the Java 9 and 10 factories:

```java id="factories-after"
        List<String> days =
            List.of("Mon", "Tue", "Wed");
        Map<String, Integer> m =
            Map.of("one", 1, "two", 2);
        List<String> copy =
            List.copyOf(source);
```

The program around these lines checks that both versions hold equal collections, and then tries a `null` element in each style.

<details><summary>What the program prints</summary>

```text id="factories-out" output-of="factories"
same contents: true
Arrays.asList(null): [a, null]
List.of(null): NullPointerException
```

</details>

`Arrays.asList` accepts the `null`, and `List.of` throws `NullPointerException` at once. A `Map.of` with a repeated key throws `IllegalArgumentException`, and even `contains(null)` on a `List.of` list throws, a difference that tests written for `ArrayList` rarely expect. The [immutability chapter](/immutability-in-java) explains why the factories are designed this way. The `Optional` methods of Java 9 to 11 remove almost every `isPresent` and `get` pair, and the string methods of Java 11 shorten most text clean-up:

<details><summary>Optional, Java 8 and Java 11</summary>

```java id="optional-before"
        Optional<String> hit = find("ada");
        if (hit.isPresent()) {
            out.println(hit.get());
        } else {
            out.println("none");
        }
        Optional<String> any = cache("ada");
        if (!any.isPresent()) {
            any = find("ada");
        }
        List<String> found = keys.stream()
            .map(k -> find(k))
            .filter(Optional::isPresent)
            .map(Optional::get)
            .collect(Collectors.toList());
```

```java id="optional-after"
        find("ada").ifPresentOrElse(
            out::println,
            () -> out.println("none"));
        Optional<String> any = cache("ada")
            .or(() -> find("ada"));
        List<String> found = keys.stream()
            .map(k -> find(k))
            .flatMap(Optional::stream)
            .collect(Collectors.toList());
```

```text id="optional-out" output-of="optional"
ADA
[ADA, ALAN]
ADA
[ADA, ALAN]
orElseThrow(): No value present
```

</details>

<details><summary>Strings and streams, Java 8 and Java 11</summary>

```java id="strings-before"
        List<String> words =
            Arrays.stream(TEXT.split("\\R"))
                .map(String::trim)
                .filter(s -> !s.isEmpty())
                .collect(Collectors.toList());
```

```java id="strings-after"
        List<String> words = TEXT.lines()
            .map(String::strip)
            .filter(Predicate.not(
                String::isBlank))
            .collect(Collectors.toList());
```

```java id="strings-iterate"
        List<Integer> powers = Stream
            .iterate(1, n -> n < 100, n -> n * 2)   // Java 9
            .collect(Collectors.toUnmodifiableList()); // Java 10
        List<Integer> small = powers.stream()
            .takeWhile(n -> n < 10)                  // Java 9
            .collect(Collectors.toList());
```

```text id="strings-out" output-of="strings"
[alpha, beta, gamma] [alpha, beta, gamma]
[1, 2, 4, 8, 16, 32, 64] [1, 2, 4, 8]
------------
```

</details>

**What breaks from 8 to 11.** Most failures at this step come from the platform itself rather than from the language.

- **The Java EE and CORBA modules are gone** (JEP 320, Java 11, after being deprecated for removal in Java 9). JAXB, JAX-WS, the activation framework, the `javax.annotation` common annotations, CORBA and JTA no longer ship with the JDK, and code that uses them fails with `NoClassDefFoundError` until the build adds them as ordinary dependencies. Since Jakarta EE 9 those libraries use `jakarta.*` package names, so the dependency must match the package names that the code and its frameworks import.
- **The module system** (Java 9, JEP 261) leaves class-path code in the unnamed module, where it keeps working. Reflection into JDK internals still worked in Java 9 to 15 but printed an "illegal reflective access" warning, the first sign of the encapsulation that Java 16 and 17 enforce.
- **`rt.jar` and `tools.jar` no longer exist** (Java 9, JEP 220). The JDK's classes live in a runtime image, so tools that opened `rt.jar` to read classes need newer versions.
- **The version string changed** (Java 9, JEP 223). `java.version` was `1.8.0_202` in Java 8 and now begins with the feature release, such as `11` or `25`, which breaks code that parsed the old form. `Runtime.version().feature()` (Java 10) returns the feature release as a number.
- **The application class loader is no longer a `URLClassLoader`.** Code that cast it to add JARs at run time throws `ClassCastException`; such code should create its own `URLClassLoader` instead.
- **JVM flags changed.** G1 became the default collector in Java 9 (JEP 248), and GC logging moved to unified logging with `-Xlog:gc*` (JEP 271). A startup script that still passes `-XX:+PrintGCDateStamps` stops the JVM with "Unrecognized VM option".
- **JavaFX, Java Web Start and the browser plugin** are not part of Oracle's JDK 11 and later. JavaFX continues as the separate OpenJFX project.

<Quiz id="q4" />

## From 11 to 17 {#step-11-17}

The step to 17 changes how Java programs model data. Switch expressions, text blocks, records, pattern matching for `instanceof` and sealed types are all final by Java 17.

| Instead of | Write (release) | Chapter |
|---|---|---|
| a `switch` statement that assigns, with `break` | a `switch` expression with `case A, B ->` (Java 14) | [Pattern matching](/switch-and-pattern-matching) |
| `"line\n" + "line\n"` | a text block, `"""` (Java 15) | [Strings](/arrays-strings-and-stringbuilder-in-java) |
| a final class with accessors, `equals`, `hashCode` | a `record` with a compact constructor (Java 16) | [Records](/java-records) |
| `if (o instanceof T) { T t = (T) o; }` | `if (o instanceof T t)` (Java 16) | [Pattern matching](/switch-and-pattern-matching) |
| `collect(Collectors.toList())` | `toList()`, unmodifiable (Java 16) | [Terminal operations](/stream-terminal-operations#tolist) |
| `flatMap` to a tiny stream per element | `mapMulti` (Java 16) | [Intermediate operations](/stream-intermediate-operations) |
| two passes, or a custom collector, for two results | `Collectors.teeing` (Java 12) | [Collectors](/collectors-in-depth) |
| an `exceptionally` that starts new async work | `exceptionallyCompose` (Java 12) | [CompletableFuture](/completablefuture-async-pipelines) |
| an abstract class with a visitor, or an enum of kinds | a `sealed` interface of records (Java 17) | [Sealed types](/sealed-types) |
| `new Random()` passed around | `RandomGenerator` (Java 17) | [Primitive streams](/primitive-streams) |

A record replaces a hand-written data class, and its compact constructor keeps the validation. A switch expression replaces the statement form, which needed a `break` after every case and a variable assigned in each branch.

<details><summary>Data class and record, switch statement and switch expression</summary>

```java id="record-before"
    static final class Money {
        private final long cents;
        private final String currency;
        Money(long cents, String currency) {
            this.cents = cents;
            this.currency =
                Objects.requireNonNull(currency);
        }
        long cents() { return cents; }
        String currency() { return currency; }
        // equals, hashCode, toString:
        // another thirty lines
    }
```

```java id="record-after"
    record Amount(long cents, String currency) {
        Amount {
            Objects.requireNonNull(currency);
        }
    }
```

```java id="switch-before"
        int n;
        switch (day) {
            case MONDAY:
            case FRIDAY:
            case SUNDAY:
                n = 6;
                break;
            case TUESDAY:
                n = 7;
                break;
            default:
                n = day.name().length();
        }
```

```java id="switch-after"
        int n = switch (day) {
            case MONDAY, FRIDAY, SUNDAY
                -> 6;
            case TUESDAY -> 7;
            default -> {
                String s = day.name();
                yield s.length();
            }
        };
```

```java id="text-before"
        String old = "{\n"
            + "  \"name\": \"Ada\",\n"
            + "  \"born\": 1815\n"
            + "}\n";
```

```java id="text-after"
        String json = """
            {
              "name": "Ada",
              "born": 1815
            }
            """;
```

```text id="switch-out" output-of="switches"
switches agree: true
text blocks agree: true
```

</details>

One row of the table is a trap. `Stream.toList()` looks like a shorter `collect(Collectors.toList())`, but the two results behave differently:

```java id="tolist"
        List<String> old = shapes.stream()
            .map(Object::toString)
            .collect(Collectors.toList());  // mutable in practice
        List<String> now = shapes.stream()
            .map(Object::toString)
            .toList();                      // Java 16, unmodifiable
```

`Collectors.toList()` makes no promise about the list it returns, but in every JDK so far it has been an `ArrayList`, and a lot of code adds to it. `toList()` returns an unmodifiable list, so such code compiles and then throws `UnsupportedOperationException` at run time. Find the callers that modify the list before you switch; [the terminal operations chapter](/stream-terminal-operations#tolist) compares the two in full. The program below checks this and the collection claims of the previous section.

<details><summary>A program that tests the collection traps</summary>

```java id="traps" title="CollectionTraps.java"
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Map;
import java.util.stream.Collectors;
import java.util.stream.Stream;

public class CollectionTraps {
    public static void main(String[] args) {
        List<String> source = new ArrayList<>(List.of("a", "b"));
        List<String> view = Collections.unmodifiableList(source);
        List<String> copy = List.copyOf(source);
        source.add("c");
        System.out.println("view " + view + ", copy " + copy);
        try {
            List.of("a", "b").contains(null);
        } catch (NullPointerException e) {
            System.out.println("List.of(...).contains(null): NullPointerException");
        }
        try {
            Map.of("k", 1, "k", 2);
        } catch (IllegalArgumentException e) {
            System.out.println("Map.of with a duplicate key: IllegalArgumentException");
        }
        List<String> old = Stream.of("x", "y").collect(Collectors.toList());
        old.add("z");
        System.out.println("Collectors.toList(): " + old.getClass().getSimpleName() + " " + old);
        List<String> now = Stream.of("x", "y").toList();
        try {
            now.add("z");
        } catch (UnsupportedOperationException e) {
            System.out.println("Stream.toList().add: UnsupportedOperationException");
        }
        System.out.println("toList() keeps null: " + Stream.of("x", null).toList());
    }
}
```

```text id="traps-out" output-of="traps"
view [a, b, c], copy [a, b]
List.of(...).contains(null): NullPointerException
Map.of with a duplicate key: IllegalArgumentException
Collectors.toList(): ArrayList [x, y, z]
Stream.toList().add: UnsupportedOperationException
toList() keeps null: [x, null]
```

</details>

**What breaks from 11 to 17.**

- **JDK internals are strongly encapsulated.** Java 16 denied illegal reflective access by default (JEP 396), and Java 17 removed the option that allowed it (JEP 403). A call such as `setAccessible(true)` on a private field of `String` now throws `InaccessibleObjectException`, as the removals program [below](#removals) shows. Old versions of mocking, bytecode and serialization libraries are the usual victims, so upgrade libraries first. An `--add-opens` option on the command line, which opens one package such as `java.base/java.lang` to class-path code, is a stopgap. `sun.misc.Unsafe` remains accessible because it lives in the separate `jdk.unsupported` module.
- **Nashorn is gone.** The JavaScript engine was deprecated in Java 11 (JEP 335) and removed in Java 15 (JEP 372), so `getEngineByName("nashorn")` returns `null`. The standalone OpenJDK Nashorn library or GraalJS replace it.
- **The CMS collector is gone** (JEP 363, Java 14). On Java 17 a script that still passes `-XX:+UseConcMarkSweepGC` stops the JVM with "Unrecognized VM option", so it must choose G1, the default, or another collector.
- **The Security Manager and the Applet API are deprecated for removal** in Java 17 (JEPs 411 and 398). Nothing fails yet, but compilers and the JVM start to warn.
- **Helpful NullPointerException messages** (JEP 358, Java 14, on by default from Java 15) name the variable or call that was `null`. Programs behave the same, but a test that expected `getMessage()` to return `null` now fails.

<Quiz id="q5" />

## From 17 to 21 {#step-17-21}

Java 21 completes pattern matching and adds virtual threads. The records and sealed types adopted in the previous step pay off here: a pattern `switch` over a sealed hierarchy needs no `default`, and the compiler checks that every case is handled.

| Instead of | Write (release) | Chapter |
|---|---|---|
| an `if` and `instanceof` ladder | a pattern `switch`, exhaustive over a sealed type (Java 21) | [Pattern matching](/switch-and-pattern-matching) |
| a type test followed by accessor calls | a record pattern, `case Point(var x, var y)` (Java 21) | [Record patterns](/record-and-unnamed-patterns) |
| `if (o == null)` before a `switch` | `case null ->` (Java 21) | [Pattern matching](/switch-and-pattern-matching) |
| `list.get(list.size() - 1)`, a reversed copy | `getLast()`, a `reversed()` view (Java 21) | [Collections API](/functional-collections-api) |
| iterating a `LinkedHashMap` for its first entry | `firstEntry()`, `pollLastEntry()` (Java 21) | [Collections API](/functional-collections-api) |
| a `try`/`finally` that shuts a pool down | `ExecutorService` in try-with-resources (Java 19) | [java.util.concurrent](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism) |
| a large fixed pool for blocking I/O, or callbacks | `newVirtualThreadPerTaskExecutor()` (Java 21) | [Virtual threads](/java-virtual-threads) |
| a pool size used as a concurrency limit | a `Semaphore` around the scarce resource, since virtual threads are not pooled (Java 5) | [Virtual threads](/java-virtual-threads) |

The pattern switch is the change with the largest payoff. Here is an area computation as an `instanceof` ladder with casts, the form Java 8 code uses, which compiles only with a final `throw` that the type system cannot prove unreachable:

```java id="pswitch-before"
        if (s instanceof Circle) {
            Circle c = (Circle) s;
            return Math.PI * c.r() * c.r();
        } else if (s instanceof Rect) {
            Rect r = (Rect) s;
            return r.w() * r.h();
        }
        throw new IllegalStateException();
```

With record patterns and a sealed `Shape` that permits only `Circle` and `Rect`, the Java 21 version has no casts and no `default`:

```java id="pswitch-after"
        return switch (s) {
            case Circle(double r)
                -> Math.PI * r * r;
            case Rect(double w, double h)
                -> w * h;
        };  // no default: sealed
```

Both print 3.14 for a circle of radius 1 and 6.00 for a 2 by 3 rectangle. If someone later adds a third shape to the `permits` list, the switch stops compiling until it handles the new case, while the ladder would compile and throw at run time. The [instanceof-ladder kata](/refactoring-katas#ladder) makes the same change in small tested steps.

<details><summary>Sequenced collections and virtual threads, before and after</summary>

```java id="seq-before"
        String first = list.get(0);
        String last = list.get(list.size() - 1);
```

```java id="seq-after"
        String head = list.getFirst();
        String tail = list.getLast();
        List<String> backwards = list.reversed();
```

```text id="pswitch-out" output-of="pswitch"
3.14 3.14
6.00 6.00
ac
ac [c, b, a]
y=2
```

```java id="vt-before"
        ExecutorService pool =
            Executors.newFixedThreadPool(8);
        try {
            List<Future<String>> fs =
                new ArrayList<>();
            for (int i = 0; i < 3; i++) {
                int id = i;
                fs.add(pool.submit(
                    () -> fetch(id)));
            }
            return join(fs);
        } finally {
            pool.shutdown();
        }
```

```java id="vt-after"
        try (var exec = Executors
                .newVirtualThreadPerTaskExecutor()) {
            List<Future<String>> fs =
                new ArrayList<>();
            for (int i = 0; i < 3; i++) {
                int id = i;
                fs.add(exec.submit(
                    () -> fetch(id)));
            }
            return join(fs);
        }
```

```text id="vt-out" output-of="vthreads"
[page-0, page-1, page-2]
[page-0, page-1, page-2]
```

</details>

**What breaks from 17 to 21.**

- **UTF-8 is the default charset** (JEP 400, Java 18). `FileReader`, `FileWriter`, `InputStreamReader` and other APIs that take no charset used to follow the operating system, which on Windows was often a legacy code page such as windows-1252. They now use UTF-8 everywhere, so a file written in the old code page reads differently. The fix is to name the charset in the code; `-Dfile.encoding=COMPAT` restores the old behaviour while the code is fixed.
- **The Security Manager is off by default.** From Java 18, `System.setSecurityManager` throws `UnsupportedOperationException` unless the JVM is started with `-Djava.security.manager=allow`.
- **Finalization is deprecated for removal** (JEP 421, Java 18). A class that frees resources in `finalize()` should implement `AutoCloseable` or use [`java.lang.ref.Cleaner`](/inside-the-jvm-memory-class-loading-and-gc#cleaner); running the tests with `--finalization=disabled` shows whether anything still depends on it.
- **More deprecations.** `Thread.getId()` and the `Locale` constructors were deprecated in Java 19 and the `URL` constructors in Java 20. Their replacements are `threadId()`, `Locale.of` and `URI.create(s).toURL()`. From Java 20, `Thread.stop()` throws `UnsupportedOperationException`.
- **Agents loaded into a running JVM** print a warning from Java 21 (JEP 451), and `-XX:+EnableDynamicAgentLoading` silences it. Profilers and mocking tools that attach this way are affected.
- **Sequenced collections add methods** such as `getFirst()`, `addFirst()` and `reversed()` to `List`, `LinkedHashSet`, `LinkedHashMap` and other collection types (JEP 431); `Deque` already had most of them and gains `reversed()`. A class of your own that already declares one of these names with a different return type no longer compiles.

<Quiz id="q6" />

## From 21 to 25 {#step-21-25}

The step to 25 is smaller and more varied: the unnamed variable, gatherers, scoped values, flexible constructor bodies and a much lighter entry point for small programs.

| Instead of | Write (release) | Chapter |
|---|---|---|
| a parameter or pattern named `ignored` | `_` (Java 22) | [Record patterns](/record-and-unnamed-patterns) |
| `javac` over several files, then `java` | `java Main.java`, which compiles the rest (Java 22) | [First program](/a-beginners-journey-into-java-writing-your-first-real-world-program) |
| hand-written loops for windows and batches | `gather(Gatherers.windowFixed(n))` (Java 24) | [Gatherers](/stream-gatherers) |
| a parallel stream for blocking calls | `Gatherers.mapConcurrent(n, f)` (Java 24) | [Gatherers](/stream-gatherers) |
| `ReentrantLock` only to avoid pinning | `synchronized`, which no longer pins (Java 24) | [Virtual threads](/java-virtual-threads) |
| a `ThreadLocal` set and removed around a call | `ScopedValue.where(K, v).run(...)` (Java 25) | [Scoped values](/scoped-values) |
| a static helper called inside `super(...)` | statements before `super(...)` (Java 25) | [Records](/java-records) |
| `public static void main(String[] args)` | `void main()` and `IO.println` (Java 25) | [First program](/a-beginners-journey-into-java-writing-your-first-real-world-program) |
| a screenful of imports in a script | `import module java.base;` (Java 25) | [First program](/a-beginners-journey-into-java-writing-your-first-real-world-program) |

A gatherer is a custom intermediate stream operation, and Java 24 ships several. Batching a list into groups of three used to take a loop with a buffer and a final flush for the last, shorter batch. With a built-in gatherer it is one stream:

```java id="gather-after"
        List<List<Integer>> out = xs.stream()
            .gather(
                Gatherers.windowFixed(3))
            .toList();
```

For the seven numbers 1 to 7 both versions produce `[[1, 2, 3], [4, 5, 6], [7]]`, the last batch holding the one leftover element. A sliding window is less forgiving: the [window kata](/refactoring-katas#windows) shows how `windowSliding` differs from the loop it replaces on short input.

<details><summary>The batching loop, scoped values, flexible constructor bodies, the unnamed variable and compact source files</summary>

```java id="gather-before"
        List<List<Integer>> out =
            new ArrayList<>();
        List<Integer> cur =
            new ArrayList<>();
        for (Integer x : xs) {
            cur.add(x);
            if (cur.size() == 3) {
                out.add(List.copyOf(cur));
                cur.clear();
            }
        }
        if (!cur.isEmpty()) {
            out.add(List.copyOf(cur));
        }
```

```text id="gather-out" output-of="gatherers"
[[1, 2, 3], [4, 5, 6], [7]]
[[1, 2, 3], [4, 5, 6], [7]]
```

```java id="scoped-before"
        USER_TL.set("ada");
        try {
            System.out.println(greetTl());
        } finally {
            USER_TL.remove();
        }
```

```java id="scoped-after"
        ScopedValue.where(USER, "ada")
            .run(() -> System.out.println(
                greet()));
```

```text id="scoped-out" output-of="scoped"
hello ada
hello ada
bound afterwards: false
```

```java id="flex-before"
    static class Old extends Account {
        Old(String id) {
            super(check(id));
        }
        private static String check(
                String id) {
            if (id.isBlank()) {
                throw new IllegalArgumentException(
                    "blank id");
            }
            return id;
        }
    }
```

```java id="flex-after"
    static class New extends Account {
        New(String id) {
            if (id.isBlank()) {
                throw new IllegalArgumentException(
                    "blank id");
            }
            super(id);
        }
    }
```

```text id="flex-out" output-of="flexible"
a-1 a-1
rejected: blank id
```

```java id="unnamed-before"
        Map<String, Long> counts1 = words.stream()
            .collect(Collectors.toMap(
                w -> w, ignored -> 1L, Long::sum));
```

```java id="unnamed-after"
        Map<String, Long> counts2 = words.stream()
            .collect(Collectors.toMap(
                w -> w, _ -> 1L, Long::sum));
```

```java id="unnamed-pattern"
        if (o instanceof Point(int x, _)) {
            System.out.println("x = " + x);
        }
```

```java id="classic-main"
import java.util.Arrays;
import java.util.List;

public class DClassicMain {
    public static void main(
            String[] args) {
        List<String> langs =
            Arrays.asList("Java", "ML");
        System.out.println(
            String.join(" & ", langs));
    }
}
```

```java id="compact-main"
void main() {
    var langs = List.of("Java", "ML");
    IO.println(String.join(" & ",
                           langs));
}
```

```text id="compact-out" output-of="compact"
Java & ML
```

</details>

Three features of Java 25 that this series covers are still [previews](/java-road-ahead#by-status) and do not belong in production code: structured concurrency (JEP 505), stable values (JEP 502) and primitive types in patterns (JEP 507). Code that uses them compiles only with `--enable-preview` and runs only on the exact release it was compiled for.

**What breaks from 21 to 25.**

- **The Security Manager is permanently disabled** (JEP 486, Java 24). `System.setSecurityManager` always throws, and starting the JVM with `-Djava.security.manager` stops it with an error. Isolation must now come from processes, containers or the operating system.
- **Annotation processors are no longer found automatically.** From Java 23, `javac` runs annotation processors only when the build names them (with `-processor`, `--processor-path` or `-proc:full`), so a build that relied on finding Lombok or MapStruct on the class path stops generating code. Maven's `annotationProcessorPaths` and Gradle's `annotationProcessor` configuration name them explicitly.
- **`sun.misc.Unsafe` memory access is on its way out.** Its memory-access methods were deprecated for removal in Java 23 (JEP 471), and from Java 24 the first call prints a warning (JEP 498). Upgrade the libraries that print it; their replacements are `VarHandle` and the foreign memory API.
- **Native code warns.** From Java 24, loading native libraries through JNI prints a warning unless the application is started with `--enable-native-access` (JEP 472).
- **Preview code must be rewritten.** [String templates](/java-road-ahead#templates), previewed in Java 21 and 22, were dropped in Java 23, so code written against them no longer compiles, which is the risk that every preview feature carries.
- **One workaround can go.** Since Java 24, a virtual thread that blocks inside `synchronized` no longer pins its carrier thread (JEP 491), so locks that were rewritten as `ReentrantLock` only for that reason can return to `synchronized`.

<Quiz id="q7" />

## Removals and deprecations that bite {#removals}

A team can adopt new idioms whenever it likes, but it must deal with removals before the upgrade, because they break builds and running programs. Since Java 9, the `@Deprecated` annotation has two elements (JEP 277): `since`, the release that deprecated the API, and `forRemoval`, which warns that a later release will delete it. A short program asks the running JDK about each API in the table that follows. It looks each one up by reflection, so that it compiles without warnings, and reports "gone" when the class or method no longer exists. Its last three lines try a forbidden action and print the exception it causes. On JDK 25 it prints:

```text id="removals-out" output-of="removals"
Java 25
javax.xml.bind (JAXB)      gone
org.omg.CORBA              gone
java.lang.SecurityManager  deprecated 17, for removal
Object.finalize()          deprecated 9, for removal
Runtime.runFinalization()  deprecated 18, for removal
new Integer(int)           deprecated 9
Thread.stop()              deprecated 1.2, for removal
Thread.suspend()           gone
Thread.getId()             deprecated 19
new URL(String)            deprecated 20
new Locale(String)         deprecated 19
Class.newInstance()        deprecated 9
java.applet.Applet         deprecated 9, for removal
Unsafe.allocateMemory      deprecated 23, for removal
Nashorn engine: null
default charset: UTF-8
setSecurityManager: UnsupportedOperationException
Thread.stop: UnsupportedOperationException
String.value: InaccessibleObjectException
```

The output holds a few surprises. `Thread.stop()` still exists, deprecated since Java 1.2, but calling it throws. `new Integer(int)` is deprecated without being marked for removal, although Java 16 had marked it so (JEP 390). The applet classes are still present, marked for removal, although no browser has run an applet for years. And the Security Manager class is still there while installing one is impossible.

<details><summary>The probe at the heart of the program</summary>

```java id="removals-probe"
    static void status(String what, Lookup lookup) {
        String verdict;
        try {
            Deprecated d =
                lookup.find().getAnnotation(Deprecated.class);
            verdict = d == null ? "present"
                    : "deprecated " + d.since()
                      + (d.forRemoval() ? ", for removal" : "");
        } catch (ReflectiveOperationException e) {
            verdict = "gone";
        }
        System.out.printf("%-26s %s%n", what, verdict);
    }
```

</details>

| API | Status on JDK 25, and what to do |
|---|---|
| JAXB, JAX-WS, `javax.annotation`, CORBA, JTA | Removed in Java 11 (JEP 320). Add the Jakarta EE artifacts as ordinary dependencies. |
| Nashorn JavaScript engine | Removed in Java 15 (JEP 372). Use standalone Nashorn or GraalJS. |
| `setAccessible` into JDK internals | Strongly encapsulated in Java 17 (JEP 403). Use supported APIs, or `--add-opens` as a stopgap. |
| The Security Manager | Deprecated for removal in Java 17 (JEP 411), permanently disabled in Java 24 (JEP 486). |
| `finalize`, `runFinalization` | Deprecated for removal in Java 18 (JEP 421). Use try-with-resources or `Cleaner`. |
| `new Integer(42)`, `new Boolean(true)` | Deprecated since Java 9. Use `valueOf` or autoboxing. |
| `Thread.stop`, `suspend`, `resume` | `stop` throws `UnsupportedOperationException`, `suspend` and `resume` are gone. Cancel by interruption. |
| `Thread.getId()`, `new Locale("fr")`, `new URL(s)` | Deprecated in Java 19, 19 and 20. Use `threadId()`, `Locale.of("fr")` and `URI.create(s).toURL()`. |
| `Class.newInstance()` | Deprecated in Java 9. Use `getDeclaredConstructor().newInstance()`. |
| `sun.misc.Unsafe` memory access | Deprecated for removal in Java 23 (JEP 471). Use `VarHandle` and the foreign memory API. |
| The Applet API | Deprecated for removal in Java 17 (JEP 398), removed in Java 26 (JEP 504). Nothing can run applets. |
| The platform default charset | UTF-8 everywhere since Java 18 (JEP 400). Name the charset when reading legacy files. |
| `_` as an identifier | A compile error since Java 9. Since Java 22 it means "unnamed". |

Most removals follow the same path. An API is first deprecated, then deprecated for removal, sometimes degraded so that it throws or does nothing, and finally deleted. The time between the stages varies from two releases to decades, so the `forRemoval` flag is the signal to act on.

![A table of six APIs against four stages: deprecated, deprecated for removal, degraded or disabled, and removed. Java EE and CORBA modules: for removal in 9, removed in 11. Nashorn: for removal in 11, removed in 15. Applet API: deprecated in 9, for removal in 17, removed in 26. Security Manager: for removal in 17, disabled in 24, class still present. finalize(): deprecated in 9, for removal in 18, still working. Thread.stop(): deprecated in 1.2, for removal in 18, throws from 20.](figures/removal-path.svg)

*Figure 3. The stages from deprecation to removal for six APIs, with the release of each stage.*

<Quiz id="q8" />

## Feature, JEP and release matrix {#matrix}

The table lists the features this series teaches in the order Java introduced them, with the JEP that delivered each one where there is one. Rows marked "none" are library additions made without a JEP. The release is the one in which the feature became final, except for the three previews, and each row links the chapter that teaches it.

| Java | Feature | JEP |
|---|---|---|
| 8 | [Lambda expressions](/introduction-to-functional-programming-in-java) | 126 |
| 8 | [Method references](/java-method-references) | 126 |
| 8 | [Default and static interface methods](/java-interfaces-and-abstract-classes) | 126 |
| 8 | [Streams API](/do-you-know-java-streams) | 107 |
| 8 | [Functional `Collection` and `Map` methods](/functional-collections-api) | none |
| 8 | [`java.time`](/dates-money-and-big-numbers) | 150 |
| 8 | [`Optional`](/optional-done-right) | none |
| 8 | [`CompletableFuture`](/completablefuture-async-pipelines) | 155 |
| 9 | [JShell](/a-beginners-journey-into-java-writing-your-first-real-world-program#jshell) | 222 |
| 9 | [Private interface methods](/java-interfaces-and-abstract-classes) | 213 |
| 9 | [`Stream.ofNullable`](/do-you-know-java-streams) | none |
| 9 | [`takeWhile` and `dropWhile`](/stream-intermediate-operations) | none |
| 9 | [`Collectors.filtering` and `flatMapping`](/collectors-in-depth) | none |
| 9 | [Three-argument `Stream.iterate`](/streams-everywhere) | none |
| 9 | [Process API (`ProcessHandle`)](/streams-everywhere) | 102 |
| 9 | [Collection factory methods](/immutability-in-java#factories) | 269 |
| 9 | [`Optional.or`, `stream`, `ifPresentOrElse`](/optional-done-right) | none |
| 9 | [`CompletableFuture` timeouts and delays](/completablefuture-async-pipelines) | 266 |
| 9 | [Reactive Streams (`Flow`)](/reactive-programming-in-java) | 266 |
| 10 | [Local-variable type inference (`var`)](/var-type-inference) | 286 |
| 10 | [`toUnmodifiable` collectors](/collectors-in-depth) | none |
| 10 | [`List.copyOf`, `Set.copyOf`, `Map.copyOf`](/immutability-in-java#copyof) | none |
| 10 | [`Optional.orElseThrow()`](/optional-done-right) | none |
| 11 | [Launching single-file programs](/a-beginners-journey-into-java-writing-your-first-real-world-program#javac-and-java) | 330 |
| 11 | [`var` in lambda parameters](/lambda-expressions-in-depth#var-unnamed) | 323 |
| 11 | [`Predicate.not`](/composing-functions) | none |
| 11 | [`String` `lines`, `strip`, `isBlank`](/streams-everywhere) | none |
| 11 | [HTTP client (`java.net.http`)](/http-client-and-server) | 321 |
| 11 | [`Optional.isEmpty`](/optional-done-right) | none |
| 11 | [Flight Recorder in OpenJDK](/performance-of-modern-java#jfr) | 328 |
| 11 | [Nest-based access control](/lambdas-under-the-hood) | 181 |
| 12 | [`Collectors.teeing`](/collectors-in-depth) | none |
| 12 | [`exceptionallyCompose`](/completablefuture-async-pipelines) | none |
| 14 | [Switch expressions](/switch-and-pattern-matching#switch-expressions) | 361 |
| 14 | [Helpful `NullPointerException` messages](/java-exception-handling) | 358 |
| 15 | [Hidden classes](/lambdas-under-the-hood#hidden) | 371 |
| 15 | [Text blocks](/arrays-strings-and-stringbuilder-in-java) | 378 |
| 16 | [Records](/java-records) | 395 |
| 16 | [Pattern matching for `instanceof`](/switch-and-pattern-matching#instanceof) | 394 |
| 16 | [`Stream.mapMulti`](/stream-intermediate-operations) | none |
| 16 | [`Stream.toList`](/stream-terminal-operations#tolist) | none |
| 17 | [Sealed classes](/sealed-types#syntax) | 409 |
| 17 | [`RandomGenerator` and its factory](/primitive-streams) | 356 |
| 18 | [UTF-8 as the default charset](/traditional-java-io) | 400 |
| 18 | [Simple web server (`jwebserver`)](/http-client-and-server) | 408 |
| 19 | [`ExecutorService` is `AutoCloseable`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#shutdown) | none |
| 21 | [Virtual threads](/java-virtual-threads) | 444 |
| 21 | [Pattern matching for `switch`](/switch-and-pattern-matching#pattern-switch) | 441 |
| 21 | [Record patterns](/record-and-unnamed-patterns#record-patterns) | 440 |
| 21 | [Sequenced collections](/functional-collections-api#sequenced) | 431 |
| 22 | [Unnamed variables and patterns](/record-and-unnamed-patterns#unnamed) | 456 |
| 22 | [Launching multi-file programs](/a-beginners-journey-into-java-writing-your-first-real-world-program#multi-file-launch) | 458 |
| 24 | [Stream gatherers](/stream-gatherers) | 485 |
| 24 | [Virtual threads synchronize without pinning](/java-virtual-threads#pinning) | 491 |
| 25 | [Compact source files, instance `main`](/a-beginners-journey-into-java-writing-your-first-real-world-program#compact-source) | 512 |
| 25 | [Module import declarations](/a-beginners-journey-into-java-writing-your-first-real-world-program) | 511 |
| 25 | [Flexible constructor bodies](/java-records#flexible) | 513 |
| 25 | [Scoped values](/scoped-values) | 506 |
| 25 | [Primitive types in patterns](/record-and-unnamed-patterns#primitive) (preview) | 507 |
| 25 | [Stable values](/laziness-and-memoization#stable-values) (preview) | 502 |
| 25 | [Structured concurrency](/structured-concurrency) (preview) | 505 |

## A migration plan to try {#exercise}

**Problem.** A service runs on Java 8. It reads its XML configuration with JAXB, starts with the flags `-XX:+UseConcMarkSweepGC` and `-XX:+PrintGCDateStamps`, reads CSV files with `new FileReader(file)` on Windows servers where another tool writes them in windows-1252, mocks classes in its tests with a library version that uses reflection into `java.lang`, and installs a Security Manager to restrict plugins. The team wants to reach Java 25. For each of the five habits, at which step does it break, and what is the fix?

> [!SOLUTION] Show solution
>
> 1. **JAXB** breaks at the step from 8 to 11, because Java 11 removed the Java EE modules (JEP 320). Add JAXB as a dependency, choosing the `jakarta.xml.bind` artifact if the code is moved to `jakarta.*` names, or the last `javax` release otherwise.
> 2. **The JVM flags** break at different steps. `-XX:+PrintGCDateStamps` is unrecognized from Java 9, so the JVM refuses to start after the step from 8 to 11; replace GC logging with `-Xlog:gc*`. `-XX:+UseConcMarkSweepGC` still starts Java 11 with a deprecation warning, but CMS was removed in Java 14 (JEP 363) and Java 17 stops with "Unrecognized VM option", so it breaks at the step from 11 to 17; drop the flag and use G1, the default.
> 3. **The mocking library** fails at the step from 11 to 17, when Java 16 and 17 close illegal reflective access (JEPs 396 and 403). Upgrade the library first, and use `--add-opens` only as a temporary bridge.
> 4. **`new FileReader(file)`** changes meaning at the step from 17 to 21, when UTF-8 becomes the default (JEP 400, Java 18). Accented characters in the windows-1252 files come out garbled. Pass the charset as a second argument, `Charset.forName("windows-1252")`, to the `FileReader` constructor that accepts one, available since Java 11.
> 5. **The Security Manager** fails in two stages. From Java 18 installing one needs `-Djava.security.manager=allow`, and from Java 24 (JEP 486) it is impossible. Before the last step, move the plugins into a separate process or container with its own operating-system permissions.
>
> The plan follows the order of the steps: fix items 1 and 2 while still compiling with `--release 8`, upgrade the test library before the move to 17, fix the charset before 21, and redesign plugin isolation before 25.

The next chapter, [the road ahead](/java-road-ahead), looks past Java 25 at the projects that will shape the next steps, from value classes to the preview features named above.
