---
title: "The Road Ahead: Valhalla, Amber, Babylon and Following Java"
slug: "java-road-ahead"
date: "2026-12-14"
updated: "2026-12-14"
description: "What Projects Valhalla, Amber and Babylon are building, what of it Java 25 already has, why string templates were withdrawn after two previews, and how to read and follow the status of a Java feature yourself."
tags: [java, java-25, valhalla, amber, babylon, jep, preview-features, string-templates]
series: "Java"
series_order: 83
teaches: [project-valhalla, project-amber, string-templates-withdrawn, project-babylon, following-java-evolution]
mentions: [how-java-evolves, wrapper-classes-and-autoboxing, records, primitive-type-patterns, derived-record-creation, withers, data-oriented-programming, structuredtaskscope, stable-values, virtual-threads, sql-injection, statement-vs-preparedstatement, text-blocks, hidden-classes, sealed-ast, primitive-streams, optional, jep-version-matrix]
prerequisites: [how-java-evolves, records, primitive-type-patterns]
merged_from: []
---

Every chapter of this series targets Java 25, the long-term-support release of September 2025. This last chapter is about what Java 25 does not have yet: features that exist only as previews, as proposals, or as code in a project's own repository. For each of them it says where the feature stands, shows with the compiler what Java 25 accepts and what it refuses, and explains how to check a status yourself. That last skill matters most, because statuses change every six months.

The statuses below are those of Java 25. Dated notes add what Java 26 and 27 changed and what the OpenJDK JEP index listed for Java 28 in December 2026.

**Prerequisites:** [How Java evolves](/introduction-to-functional-programming-in-java#how-java-evolves) for releases, LTS, JEPs and preview features, [records](/java-records), and [primitive types in patterns](/record-and-unnamed-patterns#primitive).

## Reading a feature's status {#status}

When an article, a talk or a colleague says "Java has value classes now", the useful question is in which form. A new feature reaches you in one of four forms, and this series has labelled them throughout.

- **Final.** The feature is part of the Java SE platform and carries the usual compatibility promise. Records (Java 16), sealed classes (Java 17), virtual threads (Java 21), stream gatherers (Java 24) and scoped values (Java 25) are final.
- **Preview.** The feature is complete and specified but not permanent. It is switched off unless you pass `--enable-preview` to both `javac` and `java`, a class file compiled with it runs only on the same release, and the next release may change it or remove it. Primitive types in patterns, structured concurrency and stable values are previews in Java 25.
- **Incubator.** The feature is an API in a module whose name begins with `jdk.incubator`, still open to redesign, and a program must add the module explicitly with `--add-modules`. The Vector API has been incubating since Java 16.
- **Not in the JDK.** The feature exists as a JEP that is a draft or a candidate, as a design note on a mailing list, or as code in a project's own repository.

A JEP (JDK Enhancement Proposal) also carries a state of its own, and the state tells you how close the feature is to a release. A JEP starts as a *Draft*. Its owner moves it to *Submitted* when it is ready to be evaluated, and the OpenJDK Lead makes it a *Candidate*, which puts it on the roadmap and gives it a number but promises no release. When an engineering plan exists, the owner marks it *Proposed to Target* for one release, and the project lead makes it *Targeted*. It becomes *Integrated* when its code and tests are in the main code base, *Completed* when only bug fixes are expected, and *Closed/Delivered* when the release ships. At any point before that it can instead become *Closed/Withdrawn*.

![A vertical flow of eight JEP states. Draft leads to Submitted, then Candidate, then Proposed to Target, Targeted, Integrated, Completed and finally Closed/Delivered. A side branch leads from the column to Closed/Withdrawn. Labels beside the boxes give examples: null-restricted types beside Draft, Code Reflection beside Submitted, derived record creation beside Candidate, value objects for Java 28 beside Integrated, lazy constants for Java 28 beside Completed, scoped values in Java 25 beside Closed/Delivered, and string templates beside Closed/Withdrawn.](figures/jep-states.svg)

*Figure 1. The states a feature JEP passes through, with features that stood in several of them in December 2026.*

Two of these states are easy to misread. A Candidate is only an idea worth considering: JEP 468, derived record creation, has been a Candidate since 2024 and no release targets it. An Integrated JEP is already in the source code of the next release, but that release has not shipped: JEP 401, value objects, is Integrated for Java 28, which is due in March 2027.

A program can ask the running JDK part of this question for itself. The probe below looks up classes and a module by name and reads the deprecation annotation of a constructor:

```java id="horizon-main"
        System.out.println("Java " + Runtime.version().feature());
        for (String name : List.of(
                "java.lang.ScopedValue",
                "java.util.concurrent.StructuredTaskScope",
                "java.lang.StableValue",
                "java.lang.StringTemplate")) {
            System.out.printf("%-42s %s%n", name, hasClass(name));
        }
        System.out.printf("%-42s %s%n", "module jdk.incubator.vector",
                hasModule("jdk.incubator.vector"));
        System.out.println("new Integer(int): "
                + deprecation(Integer.class, int.class));
```

```text id="horizon-out" output-of="horizon"
Java 25
java.lang.ScopedValue                      present
java.util.concurrent.StructuredTaskScope   present
java.lang.StableValue                      present
java.lang.StringTemplate                   absent
module jdk.incubator.vector                present
new Integer(int): @java.lang.Deprecated(forRemoval=false, since="9")
```

<details><summary>Full program</summary>

```java id="horizon-full"
package vf.ch48;

import java.lang.module.ModuleFinder;
import java.util.List;

/** Asks the running JDK which pieces of the road ahead it has. */
public final class Horizon {

    private Horizon() { }

    static String hasClass(String name) {
        try {
            Class.forName(name);
            return "present";
        } catch (ClassNotFoundException e) {
            return "absent";
        }
    }

    static String hasModule(String name) {
        return ModuleFinder.ofSystem().find(name).isPresent()
                ? "present" : "absent";
    }

    static Deprecated deprecation(Class<?> type, Class<?> arg)
            throws NoSuchMethodException {
        return type.getConstructor(arg)
                .getAnnotation(Deprecated.class);
    }

    public static void main(String[] args) throws Exception {
        System.out.println("Java " + Runtime.version().feature());
        for (String name : List.of(
                "java.lang.ScopedValue",
                "java.util.concurrent.StructuredTaskScope",
                "java.lang.StableValue",
                "java.lang.StringTemplate")) {
            System.out.printf("%-42s %s%n", name, hasClass(name));
        }
        System.out.printf("%-42s %s%n", "module jdk.incubator.vector",
                hasModule("jdk.incubator.vector"));
        System.out.println("new Integer(int): "
                + deprecation(Integer.class, int.class));
    }
}
```

</details>

Each line teaches something. `ScopedValue` is final, so finding it is no surprise. `Class.forName` also finds the preview classes `StructuredTaskScope` and `StableValue`, because they ship in `java.base` like any other class; what needs `--enable-preview` is compiling and running code that uses them. `StringTemplate` is absent because the feature was removed, as the [string-templates story](#templates) explains. The incubator module is present on disk even though no program can read it until it is added with `--add-modules`.

The last line is the most instructive. JEP 390 (Java 16) deprecated the constructors of the wrapper classes, such as `new Integer(int)`, *for removal*, to prepare them for Project Valhalla. The Javadoc of Java 17 and Java 21 shows the constructor with `forRemoval=true`. Java 25 reports `forRemoval=false`: the constructor is still deprecated, and you should still call `Integer.valueOf`, but it is no longer scheduled to disappear. Plans change, even plans that have already shipped as deprecations, so the only status you can rely on is the one you check against the JDK you run.

> [!DEEPER] Going deeper
> How does a JVM know that a class file uses preview features? JEP 12, which defines the preview process, marks such a class file through its version number. A [class file](/java-8-to-25-migration#build-first) for Java SE $N$ has major version $44 + N$, and a class file that depends on the preview features of that release sets every one of the 16 bits of its minor version. For Java 25 that gives version $69.65535$, since $44 + 25 = 69$ and $2^{16} - 1 = 65535$. A Java 26 JVM, whose own major version is $70$, refuses to load it even with `--enable-preview`, because it has no way to know whether the preview it would be running is the one the class was compiled against. This is why `javac` accepts `--enable-preview` only together with `--release` (or `-source`) naming its own version, and why preview experiments must be recompiled after every upgrade.

<Quiz id="q1" />

## Project Valhalla: value classes and null-restricted types {#valhalla}

Every Java object has **identity**, the property that [separates `==` from `equals`](/java-object-methods#identity). It has a header, it has an address that `==` compares, it has a lock that `synchronized` can take, and it has an identity hash code. A `Point` record with two `int` fields uses none of this, yet pays for all of it.

Take the cost in memory first. On a 64-bit HotSpot JVM in Java 25, with default settings and a heap under 32 GB, an object header takes 12 bytes, references are compressed to 4 bytes, and objects are padded to a multiple of 8 bytes. A `Point` object therefore takes $12 + 4 + 4 = 20$ bytes, padded to 24, and the array that holds it adds a 4-byte reference: 28 bytes of memory to store 8 bytes of data. An array of a million points occupies about 28 MB, scattered over the heap, while a million pairs of `int`s in one flat block would take 8 MB and could be read in order.

![Two memory layouts of three points. The upper one, labelled Point[] today, shows an array of three 4-byte references, each with an arrow to a separate 24-byte object elsewhere on the heap; each object has a 12-byte header, the fields x and y, and 4 bytes of padding. The total reads 28 bytes per point. The lower one, labelled a flat array of values, shows one contiguous block x y x y x y with 8 bytes per point.](figures/identity-layout.svg)

*Figure 2. Three points stored as identity objects and as flat values. The objects are reached through references and carry headers; the flat layout holds only the fields.*

That gap between objects and primitives is behind much of the fine print in this series: [boxing in streams](/primitive-streams#boxing), the primitive specializations of the functional interfaces, and the three [primitive streams](/primitive-streams). Identity also leaks into behaviour. Two equal records are still two objects, and the wrapper classes cache small values, so `==` on boxed numbers depends on their size:

```java id="identity"
        var p = new Point(1, 2);
        var q = new Point(1, 2);
        System.out.println("p.equals(q): " + p.equals(q));
        System.out.println("p == q:      " + (p == q));

        Integer small1 = 127, small2 = 127;
        Integer big1 = 128, big2 = 128;
        System.out.println("127 == 127:  " + (small1 == small2));
        System.out.println("128 == 128:  " + (big1 == big2));
```

```text id="identity-out" output-of="identitytoday"
p.equals(q): true
p == q:      false
127 == 127:  true
128 == 128:  false
```

Neither result is a bug. Autoboxing calls `Integer.valueOf`, which returns cached objects for values from −128 to 127 and new objects above that, as the [Integer cache](/basics-of-java-for-c-programmers#integer-cache) section explains, and two `new Point(1, 2)` expressions create two objects. Both results are what identity means, and neither is what a reader of `p == q` expects when `p` and `q` are simply the point $(1, 2)$.

**The proposal.** A **value class** gives up identity. Its fields are implicitly `final`, the class itself is implicitly `final` unless it is declared `abstract` (an abstract value class can be extended), its instances cannot be locked, and `==` compares two instances by their field values. Because no program can tell two equal instances apart, the JVM is free to store them flat inside arrays and other objects, or to keep their fields in registers, the way it treats `int`s. JEP 401, *Value Objects*, specifies them. They are not part of Java 25, not even as a preview:

```java id="valuepoint"
value class ValuePoint {          // JEP 401: not in JDK 25
    private final int x;
    private final int y;

    ValuePoint(int x, int y) {
        this.x = x;
        this.y = y;
    }
}
```

Compiled with Java 25's `javac`, with or without `--enable-preview`, the first line fails with "class, interface, enum, or record expected": `value` is not a modifier in Java 25, so the compiler cannot tell what the line declares. A second strand of the project, **null-restricted types**, would let a type state that it never holds `null`, written `String!` in the current drafts. It exists as draft JEPs without numbers, and Java 25 reads the `!` as a syntax error.

<details><summary>What javac 25 says about both declarations</summary>

```text id="valuepoint-err" output-of="valuepoint"
ValuePoint.java:5: error: class, interface, enum, or record expected
value class ValuePoint {          // JEP 401: not in JDK 25
^
```

```java id="bang"
    static int length(String! s) {  // a null-restricted String
        return s.length();
    }
```

```text id="bang-err" output-of="nullrestricted"
NullRestricted.java:7: error: <identifier> expected
    static int length(String! s) {  // a null-restricted String
                            ^
```

</details>

> [!NOTE]
> **Since Java 25 (as of December 2026).** JEP 401 is now titled *Value Objects (Preview)* and is Integrated for Java 28, so the Java 28 early-access builds contain it; Java 26 and 27 do not. In the JEP's preview, 30 classes of the platform become value classes, among them `Integer`, `Optional` and `LocalDate` (`String` is not one of them), and `==` on two value objects compares their fields. Null-restricted types are still draft JEPs without numbers.

**What it would mean for this series.** [`Optional`](/optional-done-right) is a **value-based class**: its documentation already promises that it does not rely on identity, precisely so that it can become a value class. A value `Optional` could cost no allocation at all, which would remove the main performance argument against returning one. Boxed `Integer`s in a `Stream<Integer>` would become cheaper for the same reason. A `List<Integer>` would still not be an `int[]`, though: making generic code work directly over flat values is a longer-term aim of the project: its JEP 218, *Generics over Primitive Types*, has been a candidate since 2014 and was last updated in 2017, so the primitive streams remain necessary. The Vector API also stays in incubation until the parts of Valhalla that it needs are available.

**What you can do today.** Write code that would be correct for value classes. Do not use `==`, `synchronized` or `System.identityHashCode` on value-based classes such as `Optional`, `LocalDate` or `Integer`. Since JEP 390, `javac` warns when code synchronizes on one of them; in Java 25 the warning belongs to the lint category `identity` (the older name `synchronization` still works as a deprecated alias), is on by default, and reads "attempt to synchronize on an instance of a value-based class". Model data with records whose meaning is their contents, because those are exactly the classes that value classes are designed for.

<Quiz id="q2" />

<Quiz id="q3" />

## Project Amber: the language pipeline {#amber}

Project Amber delivers smaller language features aimed at everyday productivity, and it produced most of the modern Java in this series. Its direction since records has been called **data-oriented programming**: model data as immutable values in closed hierarchies, and take it apart with patterns, as the chapter on [algebraic data types](/algebraic-data-types) does.

![A vertical timeline of Amber features by release. Java 10: local variable type inference with var. Java 14: switch expressions. Java 15: text blocks. Java 16: records and pattern matching for instanceof. Java 17: sealed classes. Java 21: record patterns and pattern matching for switch. Java 22: unnamed variables and patterns. Java 25: flexible constructor bodies, module import declarations, compact source files. Below the last release, a dashed box labelled in flight lists primitive types in patterns (preview), derived record creation (candidate) and deconstruction patterns for classes (no JEP).](figures/amber-timeline.svg)

*Figure 3. Amber's final features by the release that made them final, and the features still in flight after Java 25.*

Three Amber features were in flight when Java 25 shipped.

- **Primitive types in patterns.** Patterns such as `d instanceof int i`, and `switch` over `long`, `double` and `boolean`, are in their third preview in Java 25 as JEP 507, after JEP 455 in Java 23 and JEP 488 in Java 24. The [patterns chapter](/record-and-unnamed-patterns#primitive) shows them, compiled with `--enable-preview`, and this chapter tries one [below](#trying-preview).
- **Derived record creation.** The `with` expression of JEP 468, as in `home with { city = "Lyon"; }`, creates a changed copy of a record. JEP 468 is a candidate that no release targets, and Java 25 rejects the syntax with or without preview, as the chapter on [immutable updates](/immutable-updates#derived) shows.
- **Deconstruction patterns for classes.** These would let any class, and not only a record, declare how it is taken apart, so that it could appear in a record-style pattern. They have been discussed in design notes but have no JEP.

> [!NOTE]
> **Since Java 25 (as of December 2026).** Primitive types in patterns had a fourth preview in Java 26 (JEP 530), which made the exactness rules more precise and the dominance checks in `switch` stricter, so that a few previously legal switches are now rejected. A fifth preview in Java 27 (JEP 532) changed nothing. JEP 468 is still a candidate, and deconstruction patterns for classes still have no JEP.

Use the final features fully today, because they are the foundation the others build on. Where a `with` expression would help, write [withers or lenses](/immutable-updates#withers); they will only become shorter if the feature arrives.

<Quiz id="q4" />

## The string-templates story {#templates}

String templates are the clearest recent example of the preview process doing its job. A template combined literal text with embedded expressions, such as `STR."Hello, \{name}!"`, and handed both to a **template processor**. The processor `STR` produced a `String`, but a processor could also produce something else entirely, such as a safely escaped SQL statement or a JSON value.

The feature was a preview in Java 21 (JEP 430) and again in Java 22 (JEP 459). A third preview, JEP 465, was proposed for Java 23, and then the feature was withdrawn and removed from Java 23 instead of being shipped. The Amber team said in public, on its mailing list, that the design should be reconsidered, and preview status exists precisely so that such a decision is possible.

The Java 21 syntax does not survive in Java 25, even with `--enable-preview`. Inside an ordinary string literal, `\{` is no longer anything but an illegal escape sequence:

```text id="templates-err" output-of="templates"
Templates.java:8: error: illegal escape character
        return STR."Hello, \{name}!";    // JDK 21-22 preview syntax
                            ^
```

Two lessons follow. For the platform, a feature that has been a preview for two releases is still not a promise, and Java prefers shipping nothing to shipping a design it can no longer change. For you, preview features are for learning and for giving feedback, and they belong in code that you can rewrite quickly. For formatting today, `String.formatted`, text blocks and `java.text.MessageFormat` remain the tools, and for SQL, the parameters of a [prepared statement](/introduction-to-jdbc) were always the safe way to embed values.

> [!DEEPER] Going deeper
> Why was the design reconsidered? In March 2024 Brian Goetz explained on the amber-spec-experts list that template processors had taken a role far larger than the value they added. Java already has a well-established way to abstract behaviour, the method, so the team now believed the goals could be met without processors. In the reworked idea a template such as `"Hello \{name}"` is simply the literal form of a `StringTemplate` value, which is unrelated to `String`; a library that wants safe SQL offers a method that accepts a `StringTemplate`, and `String.format` could gain an overload that reads format specifiers inside a template. No JEP for the new design has been filed. JEP 465 now carries the title *String Templates (Preview Removed)* and the state Closed/Withdrawn, and reading JEPs 430, 459 and 465 in order shows how a design is argued, tried and set aside.

<Quiz id="q5" />

## Project Babylon: code as a value {#babylon}

A lambda is a value you can call, pass, store and compose, and that is all you can do with it. The chapter on [lambdas under the hood](/lambdas-under-the-hood#hidden) showed that at run time a lambda is an object of a hidden class, and nothing in the platform lets a library look at *what the lambda does*. Some libraries need exactly that. A query builder would like to turn `p -> p.age() > 30` into the SQL condition `age > 30`, and a numeric library would like to run a lambda on a graphics processor (GPU). Today they analyse bytecode or make the user build an expression tree by hand.

Babylon's answer is **code reflection**. The compiler keeps a symbolic model of selected methods and lambdas, called a **code model**, which a program can obtain at run time, analyse and transform: into SQL, into GPU code, or into the derivative of a numeric function for machine learning. In the current draft, a method or lambda opts in with the annotation `@Reflect`, and the API lives in an incubator module named `jdk.incubator.code`. A lambda would then be a value in both senses: a function you can call, and a data structure you can inspect.

![Two panels for the lambda p -> p.age() > 30. The left panel, labelled today, shows the lambda as a closed box with one operation, test(p), returning true or false. The right panel, labelled with code reflection, shows the same lambda as a tree: a greater-than node whose left child is a call of age on the parameter p and whose right child is the constant 30. An arrow from the root of the tree leads to the SQL text WHERE age > 30.](figures/code-model.svg)

*Figure 4. A lambda as an opaque function and as a code model that a library can read and translate.*

**Status as of Java 25.** Babylon is developed in its own OpenJDK repository, nothing of it is in Java 25, and no JEP targets a release. In December 2026 the JEP index lists a draft, *Code Reflection (Incubator)*, in the Submitted state. The ideas behind it are the ones this series has used throughout: treat code as data, keep data immutable and transform it with functions, as the [interpreter over a sealed syntax tree](/interpreter-over-a-sealed-ast) did with its own small language.

<Quiz id="q6" />

## The other projects {#other-projects}

Valhalla, Amber and Babylon are three of several OpenJDK projects that feed the JDK. The table lists the ones this series has touched and what of each Java 25 contains.

| Project | Problem | In Java 25 |
|---|---|---|
| Loom | cheap blocking concurrency | [virtual threads](/java-virtual-threads) (final in 21), [scoped values](/scoped-values) (final in 25), [structured concurrency](/structured-concurrency) (preview, JEP 505) |
| Panama | native code and memory; SIMD | the foreign function and memory API (final in 22, JEP 454); the Vector API (incubator) |
| Leyden | startup and warm-up time | an ahead-of-time cache, the `-XX:AOTCache` option (JEP 483 in 24, JEPs 514 and 515 in 25) |
| Valhalla | objects without identity | value-based classes and the `identity` lint warning |
| Amber | language productivity | most of the language features of this series |
| Babylon | code reflection | nothing yet |

## The series' features by status {#by-status}

Most of this series teaches final features, and the few that are not final were labelled where they appeared. The table collects them. The Java 25 column is what this series was checked against. The other two columns come from the OpenJDK JEP index as of December 2026: Java 26 and 27 have shipped, Java 28 has not, and its column lists JEPs already integrated or completed for it.

| Feature | Java 25 | Java 26, 27 | Java 28 |
|---|---|---|---|
| [Structured concurrency](/structured-concurrency) | preview, JEP 505 | previews, JEPs 525 and 533 | final, JEP 543 |
| [Primitive types in patterns](/record-and-unnamed-patterns#primitive) | preview, JEP 507 | previews, JEPs 530 and 532 | no JEP yet |
| [Stable values](/laziness-and-memoization#stable-values) | preview, JEP 502 | previews as lazy constants, JEPs 526 and 531 | preview, JEP 547 |
| Vector API | incubator, JEP 508 | incubator, JEPs 529 and 537 | incubator, JEP 548 |
| [Derived record creation](/immutable-updates#derived) | candidate, JEP 468 | candidate | candidate |
| [Value classes](#valhalla) | not in the JDK | not in the JDK | preview, JEP 401 |
| [Null-restricted types](#valhalla) | drafts | drafts | drafts |
| [Class deconstruction patterns](#amber) | design notes | no JEP | no JEP |
| [String templates](#templates) | withdrawn | withdrawn | withdrawn |
| [Code reflection](#babylon) | project repository | submitted draft | submitted draft |

Everything else the series uses, from lambdas in Java 8 to scoped values, flexible constructor bodies, module imports and compact source files in Java 25, is final. Stable values continue under a new name: Java 26 renamed the API to lazy constants. The [migration chapter](/java-8-to-25-migration#matrix) lists those final features release by release. The Java 26 and 27 columns come from the JEP index and not from a compiler: the code of this series was compiled with Java 25 only.

One delivered JEP touches the [immutability](/immutability-in-java) chapters. JEP 500, *Prepare to Make Final Mean Final*, makes Java 26 warn when deep reflection changes a `final` field, to prepare for a later release that denies such changes by default, as Java already does for the fields of records. The `final` fields of your classes are becoming as trustworthy as they look.

<Quiz id="q7" />

## How to follow Java's evolution {#following}

Java is developed in the open, and every stage of a feature is visible to anyone who knows where to look.

- **JEPs.** The index at [openjdk.org/jeps/0](https://openjdk.org/jeps/0) lists every JEP with its state and release. A JEP describes a feature, its motivation and the alternatives its authors rejected. Read the sections called Alternatives and Risks: they explain why the feature looks the way it does.
- **Mailing lists.** Each project has development lists at [mail.openjdk.org](https://mail.openjdk.org), such as amber-dev, valhalla-dev and babylon-dev, and the design of language features is discussed in the open on the projects' spec-experts lists. The archives are public and searchable.
- **Early-access builds.** [jdk.java.net](https://jdk.java.net) publishes builds of the next JDK regularly, and at times builds of a project's own branch. They let you try an Integrated JEP before its release ships.
- **Release cadence.** A new JDK arrives every six months, in March and September, and every second September release is an LTS release. A preview in one release may change in the next, so recompile your experiments when you upgrade.

### Trying a preview {#trying-preview}

Trying a preview needs only the flag, at compile time and at run time. This small method uses a primitive type pattern: `d instanceof int i` asks whether the `double` value `d` can be converted to `int` without losing information, and binds the converted value to `i` if it can.

```java id="whole"
    static String describe(double d) {
        return d instanceof int i
                ? d + " is the int " + i
                : d + " is not an int";
    }
```

```text id="whole-out" output-of="whole"
3.0 is the int 3
3.5 is not an int
-0.0 is not an int
1.0E10 is not an int
```

<details><summary>Full program</summary>

```java id="whole-full"
package vf.ch48p;

import java.util.List;

/** A preview feature to try: primitive patterns (JEP 507). */
public final class Whole {

    private Whole() { }

    static String describe(double d) {
        return d instanceof int i
                ? d + " is the int " + i
                : d + " is not an int";
    }

    public static void main(String[] args) {
        for (double d : List.of(3.0, 3.5, -0.0, 1e10)) {
            System.out.println(describe(d));
        }
    }
}
```

From the directory that contains `vf/`, compile and run it with the flag, or run the source file directly:

```console
$ javac --release 25 --enable-preview -d out vf/ch48p/Whole.java
$ java --enable-preview -cp out vf.ch48p.Whole
$ java --enable-preview vf/ch48p/Whole.java
```

</details>

Called from `main` on four values, it shows the rule. `3.0` converts exactly. `3.5` would lose its fraction. `-0.0` would become the `int` 0, and converting 0 back gives `0.0`, which has lost the sign, so the conversion is not exact. `1.0E10` is larger than the largest `int`, 2,147,483,647.

The file declares the package `vf.ch48p`, so save it as `vf/ch48p/Whole.java`. From the directory that contains `vf/`, compile it with `javac --release 25 --enable-preview` and `-d out`, then run `vf.ch48p.Whole` with `java --enable-preview -cp out`. You can also run the source file directly with `java --enable-preview` followed by its path; the commands under the full program give all three commands in full. Without the flag, `javac` stops with "primitive patterns are a preview feature and are disabled by default" and suggests `--enable-preview`.

Feedback on previews is wanted, and it helps most when it comes from real code: what you tried, what was awkward and what you expected instead, sent to the project's development list.

<Quiz id="q8" />

## The functional Java mindset {#mindset}

This series began with a question: why did Java, an object-oriented language, turn functional? More than eighty chapters later the answer is that it never stopped being object-oriented. It gained a second set of tools, and the craft lies in knowing which one to reach for.

- **Behaviour as values.** A [lambda](/introduction-to-functional-programming-in-java) is a value you can pass, return, store and compose. A strategy is a function, a callback is a function, and a [comparator](/comparators-the-functional-way) is a function built from functions.
- **Streams.** A [stream pipeline](/do-you-know-java-streams) says *what* to compute and lets the library decide *how*: lazily, fused into one pass, and in parallel when that pays. Collectors and gatherers extend the vocabulary without another hand-written loop.
- **Data as values.** [Records](/java-records), [sealed types](/sealed-types) and [patterns](/switch-and-pattern-matching) make data transparent, immutable and closed, so the compiler can check that every case is handled.
- **Functional design.** Absence, failure and effects are values too: [`Optional`](/optional-done-right), [`Result` and `Validation`](/errors-as-values), and a [pure core behind a thin shell](/functional-architecture) of effects.
- **Functional concurrency.** Values do not race. [Futures compose](/completablefuture-async-pipelines), and virtual threads, structured scopes and scoped values make concurrent code read like the sequential code it stands for.
- **Craft.** Laws become [tests](/testing-functional-java), claims about speed become [measurements](/performance-of-modern-java), and legacy code becomes modern code one tested step at a time, as in the [refactoring katas](/refactoring-katas).

The projects in this chapter point the same way. Valhalla lets the JVM, and not only the language, treat data as values. Amber keeps making data easier to declare and to take apart. Babylon would let code itself be data. None of this requires waiting, because the mindset works in the Java you already have: prefer values to mutation, make illegal states unrepresentable, keep effects at the edges, compose small functions, and check every claim, including the ones in this series, against the JDK in front of you.

## A last exercise: the probe on a newer JDK {#exercise}

Suppose you run the probe from the first section on Java 27. Using only the status table of this chapter and the notes in it, predict each of its seven lines, and say which line you cannot predict from the JEP index at all.

> [!SOLUTION] Show solution
> 1. The first line prints the feature release, `Java 27`.
> 2. `ScopedValue` is final since Java 25, so it is `present`.
> 3. `StructuredTaskScope` is in its seventh preview in Java 27 (JEP 533). A preview class is still a class in `java.base`, so `forName` finds it: `present`.
> 4. `StableValue` is `absent`: Java 26 renamed the API to lazy constants (JEP 526), whose interface is `java.lang.LazyConstant`. A preview API can be renamed from one release to the next without a deprecation period, which is the point of the preview stage.
> 5. `StringTemplate` stays `absent`: the feature is still withdrawn.
> 6. The module `jdk.incubator.vector` is `present`, because the Vector API is in its twelfth incubator round in Java 27 (JEP 537).
> 7. The deprecation of `new Integer(int)` cannot be read from the JEP index: Java 25 changed `forRemoval` without a JEP of its own. Run the probe and look. That is the habit this chapter recommends for every status.
