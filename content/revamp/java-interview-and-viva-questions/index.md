---
title: "Java Interview and Viva Questions: Core Java Review (Practice)"
slug: "java-interview-and-viva-questions"
date: "2026-12-14"
updated: "2026-12-14"
description: "A review of the core Java course in question form: the JVM and toolchain, types, OOP and the Object class, interfaces, exceptions, strings and money, generics, collections and HashMap, I/O, threads and the memory model, and JVM memory and garbage collection, each answered the way an interviewer expects."
tags: [java, interview, viva, core-java, practice, hashmap, concurrency, jvm]
series: "Java"
series_order: 31
teaches: [java-viva-preparation, java-interview-question-bank]
mentions: [jdk-jre-jvm, bytecode-and-class-files, jit-compilation-tiers, main-method-signature, compact-source-files-jdk25, primitive-types-fixed-sizes, wrapper-classes-and-autoboxing, pass-by-value-semantics, identity-vs-equality, string-equality, java-logical-operators-short-circuit, overflow-detection-math-exact, overload-resolution-vs-dispatch, method-overriding-rules, static-method-hiding, field-hiding, equals-hashcode-contract, object-initialization-order, class-initialization-timing, shallow-vs-deep-copy, clone-and-cloneable, access-modifier-matrix, interface-vs-abstract-class-choice, default-method-resolution-rules, enum-types, enum-singleton, checked-vs-unchecked, final-variables-methods-classes, try-catch-finally, cleaner-vs-finalize, throw-and-throws, exception-chaining-cause, try-with-resources, suppressed-exceptions, string-immutability, string-pool-intern, stringbuilder, stringbuffer, floating-point-money-bug, bigdecimal-for-money, bigdecimal-scale-and-rounding, legacy-date-calendar-problems, java-time-local-types, type-erasure, invariance, array-covariance-arraystoreexception, pecs, arraylist-vs-linkedlist, big-o-of-collection-operations, hashmap-internals-and-treeification, iterators-and-fail-fast, comparable-and-comparator, synchronized-vs-concurrent-collections, byte-vs-character-streams, default-charset-utf8-jep400, buffering, decorator-pattern, transient-fields, serialversionuid, deserialization-security, runnable-vs-thread, reentrantlock, intrinsic-locks, volatile-in-java, java-memory-model-happens-before, atomic-variables-and-cas, wait-notify, thread-interruption, thread-pool-sizing, jvm-runtime-data-areas, thread-stacks-and-frames, gc-roots-and-reachability, outofmemoryerror-kinds, metaspace]
prerequisites: [inside-the-jvm-memory-class-loading-and-gc, multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism, collections-in-java, traditional-java-io]
merged_from: []
---

This chapter closes the core Java course with a review in question form. The questions are the ones that come up in university viva examinations and in the first technical round of a Java interview, grouped by topic in the order the course taught them. Each answer is folded under its question. Say your own answer aloud first, then open the model answer and compare.

A good spoken answer starts with a one-sentence definition, gives the reason the rule exists, and ends with one concrete example or trap. The model answers follow that shape and are deliberately short, three to six sentences. Each ends with a link to the chapter that teaches the topic in full, so a weak answer tells you exactly what to reread.

The questions here ask you to explain ideas. Questions that show a program and ask what it prints are collected in [Java Gotchas I](/java-gotchas) and [Java Gotchas II](/java-gotchas-objects-and-exceptions); work through those as well before an interview.

**Prerequisites:** the core course, from [Your First Java Program](/a-beginners-journey-into-java-writing-your-first-real-world-program) to [Inside the JVM](/inside-the-jvm-memory-class-loading-and-gc).

## The JDK, the JVM and running a program {#toolchain}

These questions check that you can describe what happens between typing `javac` and seeing output.

**Question 1.** What are the JDK, the JRE and the JVM, and how are they related?

> [!SOLUTION] Show solution
>
> The JVM (Java Virtual Machine) loads class files, verifies their bytecode and executes it, first by interpreting it and then by compiling frequently run code to machine code. The JRE (Java Runtime Environment) is a JVM together with the standard class libraries, which is everything needed to run a program. The JDK (Java Development Kit) is a JRE plus the development tools: `javac`, `jar`, `javadoc`, `jshell`, `jdb`, `jlink` and others. Since Java 11 Oracle no longer offers a separate JRE, although some other vendors still package one; to deploy a small runtime, you build one with `jlink`, which arrived in Java 9. Figure 1 shows the nesting.
>
> Home chapter: [Your First Java Program](/a-beginners-journey-into-java-writing-your-first-real-world-program).

![Top: three nested boxes. The outer box is the JDK, which adds the tools javac, jar, javadoc, jshell, jdb and jlink. Inside it is the JRE, the runtime, which holds the java launcher and the class libraries. Inside that is the JVM, which holds the class loader and bytecode verifier, the interpreter and JIT compiler, and the garbage collector. Bottom: Hello.java is compiled by javac into Hello.class, which holds bytecode. Arrows lead from the one class file to three JVMs, one each for Linux, macOS and Windows.](figures/jdk-jre-jvm.svg)

*Figure 1. The JDK contains a runtime, and the runtime contains the JVM. One class file runs on every platform that has a JVM.*

**Question 2.** Why is Java called platform independent, and what does the JIT compiler do?

> [!SOLUTION] Show solution
>
> `javac` translates source code into bytecode, the instruction set of the JVM, and stores it in class files that are identical on every operating system and processor. Each platform has its own JVM, so one class file runs wherever a JVM exists: the program is portable, while the JVM itself is written for each platform. The JVM starts by interpreting bytecode, counts how often each method and loop runs, and compiles the hot ones to native code with its just-in-time (JIT) compiler. HotSpot, the usual JVM, compiles first quickly with its C1 compiler and later with heavy optimisation by C2. That is why a Java program often gets faster during its first seconds. Native methods called through JNI are the exception to portability, since they are compiled for one platform.
>
> Home chapters: [Your First Java Program](/a-beginners-journey-into-java-writing-your-first-real-world-program) for bytecode and [Inside the JVM](/inside-the-jvm-memory-class-loading-and-gc) for the JIT tiers.

**Question 3.** Why is the classic entry point written `public static void main(String[] args)`, and what did Java 25 change?

> [!SOLUTION] Show solution
>
> The launcher calls `main` from outside the class before any object exists. So the method is `public` so that the launcher may call it, `static` so that no instance is needed, and `void` because a program reports its exit status through `System.exit`; its parameter receives the command-line arguments. A class with a misspelled `main` compiles without complaint and fails only at launch, when the launcher reports that it found no main method. Java 25 made compact source files and instance main methods final (JEP 512): a `main` may now omit the `String[]` parameter, need not be `public` (any non-private access works) and may be an instance method, in which case the launcher creates the object with its no-argument constructor; a compact source file may even declare methods and fields with no enclosing class. When a class declares both forms, the launcher picks the one with the `String[]` parameter.
>
> Home chapter: [Your First Java Program](/a-beginners-journey-into-java-writing-your-first-real-world-program).

## Types, values and operators {#types}

These questions are about what a variable holds and how Java computes with it. They come up early in almost every interview, because the answers to later questions depend on them.

**Question 4.** What is the difference between a primitive type and a reference type, and what is autoboxing?

> [!SOLUTION] Show solution
>
> Java has eight primitive types, `byte`, `short`, `int`, `long`, `float`, `double`, `char` and `boolean`, with the same sizes on every platform, and a variable of a primitive type holds the value itself. Every other type is a reference type: the variable holds a reference to an object on the heap, or `null`. Each primitive has a wrapper class, such as `Integer` and `Double`, so that values can be stored in collections and used as type arguments. Since Java 5 the compiler converts between the two automatically: boxing calls `Integer.valueOf` and unboxing calls `intValue()`. Unboxing a `null` throws a `NullPointerException`, and boxing inside a hot loop creates a new object for most values, so the two are not free to mix.
>
> Home chapter: [Java for C Programmers](/basics-of-java-for-c-programmers).

**Question 5.** Is Java pass-by-value or pass-by-reference?

> [!SOLUTION] Show solution
>
> Java is always pass-by-value: a method receives a copy of each argument. For a primitive the copy is the value, and for an object the copy is the reference, so the method and its caller then refer to the same object. The method can change that object through its copy of the reference, but it cannot make the caller's variable refer to a different object. The program below shows the three cases.
>
> ```java title="PassByValue.java"
> public class PassByValue {
>     static void addFine(int fine) {
>         fine = fine + 50;  // changes only the copy
>     }
>
>     static void reassign(StringBuilder title) {
>         title = new StringBuilder("Dune");  // the copy points elsewhere
>     }
>
>     static void append(StringBuilder title) {
>         title.append(" (2nd ed.)");  // changes the shared object
>     }
>
>     public static void main(String[] args) {
>         int fine = 20;
>         StringBuilder title = new StringBuilder("Emma");
>         addFine(fine);
>         reassign(title);
>         System.out.println(title + ", fine " + fine);
>         append(title);
>         System.out.println(title);
>     }
> }
> ```
>
> ```text output-of="PassByValue.java"
> Emma, fine 20
> Emma (2nd ed.)
> ```
>
> `addFine` adds 50 to its own copy of 20, and `reassign` points its own copy at a new builder, so `main` sees neither change. Only `append`, which calls a method on the shared object, has a visible effect.
>
> Home chapter: [Control Flow, Methods and Console I/O](/java-control-flow-and-methods).

**Question 6.** What is the difference between `==` and `equals`?

> [!SOLUTION] Show solution
>
> On references, `==` compares identity: it is true only when both sides refer to the same object. `equals` compares whatever the class defines as equal. `Object.equals` is identity too, but `String`, the wrappers, `BigDecimal`, records and the collections override it to compare contents. Two traps make `==` look correct in small tests: string literals with the same text share one pooled object, and `Integer.valueOf` returns cached objects for the values from -128 to 127.
>
> ```java title="Equality.java"
> public class Equality {
>     public static void main(String[] args) {
>         String a = "java";
>         String b = "java";
>         String c = new String("java");
>         System.out.println(a == b);
>         System.out.println(a == c);
>         System.out.println(a.equals(c));
>         System.out.println(a == c.intern());
>
>         Integer small1 = 127, small2 = 127;
>         Integer big1 = 128, big2 = 128;
>         System.out.println(small1 == small2);
>         System.out.println(big1 == big2);
>         System.out.println(big1.equals(big2));
>     }
> }
> ```
>
> ```text output-of="Equality.java"
> true
> false
> true
> true
> true
> false
> true
> ```
>
> Compare objects with `equals`, or with `Objects.equals` when either side may be `null`, and keep `==` for primitives, enum constants and deliberate identity checks.
>
> Home chapters: [Java for C Programmers](/basics-of-java-for-c-programmers) for the cache and [Arrays, Strings and StringBuilder](/arrays-strings-and-stringbuilder-in-java) for the pool.

**Question 7.** What happens when an `int` calculation overflows?

> [!SOLUTION] Show solution
>
> Integer arithmetic wraps around silently in two's complement: `Integer.MAX_VALUE + 1` equals `Integer.MIN_VALUE`, which is -2147483648, and no exception is thrown. The result is defined by the language and is the same on every platform, whereas signed overflow in C is undefined behaviour. To detect overflow, use `Math.addExact`, `Math.multiplyExact` and the related methods, which throw `ArithmeticException`, or compute in `long`. The classic victim is a binary search that computes the middle index as `(low + high) / 2`, which overflows for large indices; `low + (high - low) / 2` does not. Integer division by zero throws `ArithmeticException`, while floating-point division by zero gives an infinity or NaN.
>
> Home chapter: [Operators and Expressions](/java-operators-and-expressions).

**Question 8.** What is the difference between `&&` and `&` on two `boolean` operands?

> [!SOLUTION] Show solution
>
> Both compute logical AND, but `&&` short-circuits: when the left operand is false, the right operand is not evaluated at all. `&` on booleans always evaluates both sides. The difference matters when the right side depends on the left, as in `book != null && book.isAvailable()`, which is safe, while the same test with `&` throws a `NullPointerException` when `book` is `null`. On integers, `&` is the bitwise AND, which has no short-circuit form. The same holds for `||` and `|`.
>
> Home chapter: [Operators and Expressions](/java-operators-and-expressions).

<Quiz id="q1" />

## Classes, inheritance and the Object class {#oop}

Object-oriented questions test whether you know which decisions the compiler makes and which the JVM makes at run time. Most traps in this section come from mixing the two.

**Question 9.** What is the difference between overloading and overriding?

> [!SOLUTION] Show solution
>
> Overloading means that several methods in one class share a name but differ in their parameter lists; the compiler picks one at compile time from the declared types of the arguments. Overriding means that a subclass supplies its own body for an inherited instance method with the same signature; the JVM picks the body at run time from the class of the object, which is called dynamic dispatch. A return type alone cannot distinguish two overloads, and an override may not reduce visibility or declare broader checked exceptions, although it may return a subtype (a covariant return).
>
> ```java title="Dispatch.java"
> public class Dispatch {
>     static class Item {
>         String describe() { return "an item"; }
>     }
>
>     static class Book extends Item {
>         @Override
>         String describe() { return "a book"; }
>     }
>
>     static String label(Item item) { return "label(Item)"; }
>
>     static String label(Book book) { return "label(Book)"; }
>
>     public static void main(String[] args) {
>         Item item = new Book();
>         System.out.println(item.describe());  // the object's class decides
>         System.out.println(label(item));      // the declared type decides
>     }
> }
> ```
>
> ```text output-of="Dispatch.java"
> a book
> label(Item)
> ```
>
> The variable `item` is declared as `Item` but refers to a `Book`, so the `Book` version of `describe` runs, while the compiler chooses `label(Item)` because it sees only the declared type.
>
> Home chapters: [Classes and Objects](/introduction-to-classes-objects-in-java) for overloading and [Inheritance and Polymorphism](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes) for overriding.

**Question 10.** Can a static method be overridden? Can a private method?

> [!SOLUTION] Show solution
>
> Neither can. A static method in a subclass with the same signature hides the superclass method: the declared type used in the call decides which one runs, the same compile-time choice as for overloading, and putting `@Override` on it is a compile error. A private method is invisible to subclasses, so a subclass method with the same name and parameters is a new, unrelated method. A `final` method cannot be overridden either. Fields are not polymorphic at all: a field with the same name in a subclass hides the inherited one, and the declared type decides which field an expression reads.
>
> Home chapter: [Inheritance and Polymorphism](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes).

**Question 11.** What is the contract between `equals` and `hashCode`, and what goes wrong if a class overrides only `equals`?

> [!SOLUTION] Show solution
>
> `equals` must be reflexive, symmetric, transitive and consistent, and `x.equals(null)` must be false. `hashCode` must return the same value for any two objects that are equal; unequal objects may share a hash code, which is merely a collision. Hash-based collections use the hash code to choose a bucket and call `equals` only on the entries in that bucket, so when equal objects have different hash codes, `HashSet` and `HashMap` look in the wrong bucket.
>
> ```java title="BrokenKey.java"
> import java.util.HashSet;
> import java.util.Set;
>
> public class BrokenKey {
>     static final class Book {
>         private final String isbn;
>
>         Book(String isbn) { this.isbn = isbn; }
>
>         @Override
>         public boolean equals(Object other) {
>             return other instanceof Book book && isbn.equals(book.isbn);
>         }
>         // hashCode is not overridden, so equal books keep identity hash codes
>     }
>
>     public static void main(String[] args) {
>         Set<Book> shelf = new HashSet<>();
>         shelf.add(new Book("978-1"));
>         shelf.add(new Book("978-1"));
>         System.out.println("equal: " + new Book("978-1").equals(new Book("978-1")));
>         System.out.println("size: " + shelf.size());
>         System.out.println("found: " + shelf.contains(new Book("978-1")));
>     }
> }
> ```
>
> ```text output-of="BrokenKey.java"
> equal: true
> size: 2
> found: false
> ```
>
> The two books are equal, yet the set stores both and cannot find a third equal book, because each object kept its own identity hash code. Adding a `hashCode` that returns `isbn.hashCode()` fixes it, and a record generates both methods from its components. Compiling with `javac -Xlint` warns about exactly this mistake.
>
> Home chapter: [The Object Class](/java-object-methods#hashcode-contract).

**Question 12.** In what order does Java initialise a class and then an object of that class?

> [!SOLUTION] Show solution
>
> A class is initialised once, at its first active use, such as creating an instance, calling a static method or reading a static field that is not a compile-time constant. Its superclass is initialised first, and then its static field initialisers and static blocks run in the order they appear in the source. Creating an object first sets every field to its default value (0, `false` or `null`); then the constructor calls `super(...)`, explicitly or implicitly, and when that returns, the instance field initialisers and instance initialiser blocks run in source order, followed by the rest of the constructor body. This order explains a classic trap: a superclass constructor that calls an overridden method sees the subclass's fields while they still hold 0 or `null`. Since Java 25 (flexible constructor bodies, JEP 513), statements may come before the `super(...)` call as long as they do not read the object under construction; they may assign its own fields that have no initializer, which removes the trap above.
>
> Home chapter: [Classes and Objects](/introduction-to-classes-objects-in-java#init-order), with puzzles in [Java Gotchas II](/java-gotchas-objects-and-exceptions).

**Question 13.** What is the difference between a shallow copy and a deep copy, and why is `clone` unpopular?

> [!SOLUTION] Show solution
>
> A shallow copy is a new object whose fields hold the same values as the original's, so its reference fields point at the same objects. A deep copy also copies the objects those fields refer to, as far down as the meaning of the object requires. `Object.clone` makes a shallow copy, works only if the class implements the marker interface `Cloneable` (otherwise it throws `CloneNotSupportedException`), creates the copy without running a constructor, and cannot assign a fresh object to a `final` field. A copy constructor or a static factory such as `Book.copyOf(other)` is clearer and is the usual recommendation. Immutable objects avoid the question, because they can be shared without copying.
>
> Home chapter: [The Object Class](/java-object-methods).

**Question 14.** What does each access level allow?

> [!SOLUTION] Show solution
>
> A `private` member is visible only inside the top-level class that declares it, which includes that class's nested classes. Package-private access, the default when no modifier is written, adds every class in the same package. `protected` adds subclasses in other packages, but code in such a subclass may use the member only through references of its own type or a subtype of it. `public` makes the member visible everywhere its class is visible. A top-level class can only be `public` or package-private.
>
> Home chapter: [Packages, Access Control and Nested Classes](/packages-nested-classes-and-access-control-in-java).

<Quiz id="q2" />

## Interfaces, abstract classes and enums {#interfaces}

Interviewers like these questions because the honest answer changed with Java 8, and many candidates still give the older one.

**Question 15.** When do you choose an abstract class, and when an interface?

> [!SOLUTION] Show solution
>
> An abstract class can have constructors, instance fields that hold state, and members at any access level, but a class can extend only one. An interface has no instance state (its fields are implicitly `public static final` constants), and a class can implement many; since Java 8 an interface can also contain default and static methods, and since Java 9 private ones. Choose an interface for a capability that unrelated classes share, such as `Comparable` or a library's `Lendable`, and an abstract class when closely related classes share state and code, often as a skeleton behind an interface, the way `AbstractList` implements `List`. Default methods let an interface gain methods without breaking existing implementations, which is how Java 8 added `forEach` to `Iterable` and `stream` to `Collection`.
>
> Home chapter: [Abstract Classes and Interfaces](/java-interfaces-and-abstract-classes).

**Question 16.** A class implements two interfaces, and both declare a default method `describe()`. What happens?

> [!SOLUTION] Show solution
>
> The class does not compile until it overrides `describe()` itself, because the compiler will not choose between two equally specific defaults. Inside its override the class can call either version explicitly, as `Lendable.super.describe()` or `Printable.super.describe()`. Two further rules settle the other cases. A method inherited from a class always wins over a default method, and if one interface extends the other, the default of the more specific interface wins. Interfaces carry no instance fields, so this rule about behaviour is all that remains of the diamond problem in Java.
>
> Home chapter: [Abstract Classes and Interfaces](/java-interfaces-and-abstract-classes).

**Question 17.** Why is an enum better than a set of `int` constants?

> [!SOLUTION] Show solution
>
> An enum is a class with a fixed set of instances, created when the class is initialised, so a parameter of type `Genre` accepts only a `Genre` constant or `null`, while an `int` parameter accepts any number. Enum constants can have fields, constructors (always private) and methods, even a different method body per constant, and they work directly in `switch`, `EnumSet` and `EnumMap`. Each constant is a single instance, so comparing with `==` is correct, and the JVM preserves that even through serialization and reflection, which makes a one-element enum the simplest correct singleton. `ordinal()` depends on declaration order, so a stored ordinal breaks when someone reorders the constants; store `name()` instead. Enums arrived in Java 5.
>
> Home chapter: [Enums](/java-enums).

<Quiz id="q3" />

## Exceptions {#exceptions}

Exception questions check the rules the compiler enforces and the few cases where control flow surprises people.

**Question 18.** What is the difference between checked and unchecked exceptions?

> [!SOLUTION] Show solution
>
> Checked exceptions are `Throwable` and all its subclasses except `RuntimeException`, `Error` and their subclasses, which in practice means `Exception` and its subclasses other than `RuntimeException`; the compiler requires a method to catch them or to declare them with `throws`. Unchecked exceptions are `RuntimeException`, `Error` and their subclasses, and they may be thrown anywhere without a declaration. The intent is that checked exceptions report conditions a correct program must expect and can recover from, such as an `IOException` for a missing file, while unchecked ones report programming errors (`NullPointerException`, `IllegalArgumentException`) or failures of the JVM (`OutOfMemoryError`). A `catch (Exception e)` clause does not catch an `Error`, because `Error` and `Exception` are siblings under `Throwable`.
>
> Home chapter: [Exceptions](/java-exception-handling#checked).

**Question 19.** What is the difference between `final`, `finally` and `finalize`?

> [!SOLUTION] Show solution
>
> The three share a spelling and nothing else. `final` is a modifier: a final variable can be assigned only once, a final method cannot be overridden, and a final class cannot be extended. `finally` is the block of a try statement that runs however the statement ends, normally, by `return` or by an exception; it is skipped only when the try block never finishes or the JVM stops, for example through `System.exit` or a crash. `finalize` is a method of `Object` that the garbage collector may call before reclaiming an object whose class overrides it; it runs late or not at all, so it was deprecated in Java 9 and deprecated for removal in Java 18 (it still runs by default; `--finalization=disabled` turns it off). Clean up with try-with-resources, and use `java.lang.ref.Cleaner` only as a safety net.
>
> Home chapters: [Classes and Objects](/introduction-to-classes-objects-in-java) for `final`, [Exceptions](/java-exception-handling#finally-traps) for `finally` and [Inside the JVM](/inside-the-jvm-memory-class-loading-and-gc) for `finalize`.

**Question 20.** What is the difference between `throw` and `throws`?

> [!SOLUTION] Show solution
>
> `throw` is a statement that throws one exception object at that point, for example `throw new IllegalStateException()`. `throws` belongs to a method declaration and lists the checked exceptions the method may let escape, so that its callers know they must handle them. Unchecked exceptions may also be listed in `throws` as documentation, but the compiler enforces only the checked ones. An overriding method may declare fewer or narrower checked exceptions than the method it overrides, and no broader ones. When you translate a low-level exception into one of your own, pass the original as the cause, so that the stack trace keeps both.
>
> Home chapter: [Exceptions](/java-exception-handling#custom).

**Question 21.** What does try-with-resources do, and what is a suppressed exception?

> [!SOLUTION] Show solution
>
> try-with-resources, added in Java 7, declares resources in parentheses after `try`; each must implement `AutoCloseable`, and each is closed automatically when the block ends, in the reverse order of declaration, whether the block completes or throws. If the body throws and `close()` then throws as well, the body's exception propagates and the exception from `close()` is attached to it as a suppressed exception, available through `getSuppressed()`. With a hand-written `finally` block, the exception from `close()` would replace the original one and hide the real cause. Since Java 9 an effectively final variable declared before the statement can be named as a resource.
>
> Home chapter: [Exceptions](/java-exception-handling#try-with-resources).

## Strings, dates and BigDecimal {#strings}

Text and money are where small misunderstandings turn into production bugs, so these questions are popular in interviews for business software.

**Question 22.** Why are strings immutable in Java, and what is the string pool?

> [!SOLUTION] Show solution
>
> A `String` cannot change after it is created; methods such as `toUpperCase` and `concat` return new strings. Immutability makes a string safe to share between threads and between parts of a program, safe as a `HashMap` key because its cached hash code cannot go stale, and safe in security checks on file names and class names, which cannot be altered after the check. Because sharing is safe, the JVM keeps a pool: identical string literals and compile-time constant expressions refer to one pooled object, and `intern()` returns the pooled copy of any string. `new String("lib")` always creates a new object, distinct from the pooled literal. Since Java 7 the pool lives in the ordinary heap, and unused pooled strings can be garbage collected.
>
> Home chapter: [Arrays, Strings and StringBuilder](/arrays-strings-and-stringbuilder-in-java).

**Question 23.** What is the difference between `String`, `StringBuilder` and `StringBuffer`?

> [!SOLUTION] Show solution
>
> `StringBuilder` and `StringBuffer` are mutable sequences of characters with the same methods (`append`, `insert`, `reverse`, `setLength`). Building a long string with one of them takes time proportional to its length, while `s += piece` in a loop copies the whole string on every pass, which makes the loop quadratic. `StringBuffer`, from Java 1.0, synchronises every method; `StringBuilder`, added in Java 5, does not, so it is faster and is the right default, since a builder almost always lives inside one method. Even `StringBuffer` does not make a sequence of appends from two threads come out in a sensible order, so its locking rarely helps. A single expression such as `a + b + c` needs no builder, because the compiler already translates it efficiently, using `invokedynamic` since Java 9.
>
> Home chapter: [Arrays, Strings and StringBuilder](/arrays-strings-and-stringbuilder-in-java).

**Question 24.** Why should money be stored in a `BigDecimal` and not in a `double`?

> [!SOLUTION] Show solution
>
> A `double` holds a binary fraction, so most decimal amounts, such as 0.1, have no exact representation, and sums drift: `0.1 + 0.2` prints 0.30000000000000004. A `BigDecimal` stores an unscaled integer and a decimal scale, so 0.1 is exact, and addition, subtraction and multiplication are exact. Create values from strings, because `new BigDecimal(0.1)` copies the binary error faithfully. A division whose result does not terminate needs a scale and a `RoundingMode`, or it throws `ArithmeticException`. `equals` also compares the scale, so 2.50 and 2.5 are not equal; compare amounts with `compareTo`. Many systems store money as a `long` count of the smallest unit, such as paise or cents, which is exact as well.
>
> <details><summary>Full program</summary>
>
> ```java title="Money.java"
> import java.math.BigDecimal;
> import java.math.RoundingMode;
>
> public class Money {
>     public static void main(String[] args) {
>         System.out.println(0.1 + 0.2);
>         System.out.println(new BigDecimal("0.1").add(new BigDecimal("0.2")));
>         System.out.println(new BigDecimal(0.1));
>
>         BigDecimal fine = new BigDecimal("10.00");
>         System.out.println(fine.divide(new BigDecimal("3"), 2, RoundingMode.HALF_EVEN));
>         try {
>             fine.divide(new BigDecimal("3"));
>         } catch (ArithmeticException e) {
>             System.out.println(e.getMessage());
>         }
>         System.out.println(new BigDecimal("2.50").equals(new BigDecimal("2.5")));
>         System.out.println(new BigDecimal("2.50").compareTo(new BigDecimal("2.5")));
>     }
> }
> ```
>
> ```text output-of="Money.java"
> 0.30000000000000004
> 0.3
> 0.1000000000000000055511151231257827021181583404541015625
> 3.33
> Non-terminating decimal expansion; no exact representable decimal result.
> false
> 0
> ```
>
> </details>
>
> Home chapter: [Dates, Money and Big Numbers](/dates-money-and-big-numbers).

**Question 25.** Why was `java.time` introduced, and what is wrong with `Date` and `Calendar`?

> [!SOLUTION] Show solution
>
> `java.util.Date` and `Calendar` are mutable, so a date handed to another object can be changed behind its back, and they are not thread-safe, and neither is `SimpleDateFormat`. Their API invites mistakes: `Calendar` numbers the months from 0 to 11, and a `Date` is really an instant on the timeline despite its name. `java.time`, added in Java 8 through JSR 310, provides immutable, thread-safe value types, one for each idea: `LocalDate` and `LocalDateTime` without a time zone, `Instant` for a point on the timeline, `ZonedDateTime` with a zone, `Duration` for an amount of time and `Period` for an amount of calendar days, months and years. Its `DateTimeFormatter` is thread-safe too.
>
> Home chapter: [Dates, Money and Big Numbers](/dates-money-and-big-numbers).

<Quiz id="q4" />

## Generics {#generics}

Generics questions almost always lead to erasure, because erasure explains every restriction that surprises people.

**Question 26.** What is type erasure?

> [!SOLUTION] Show solution
>
> The compiler checks generic types and then erases them: in the class file, `List<String>` and `List<Integer>` are both the plain `List`, a type variable becomes its bound (`Object` when it has none), and the compiler inserts casts where values come out. At run time, an `ArrayList<String>` and an `ArrayList<Integer>` therefore have the same class. Erasure is why you cannot write `new T()`, create a `T[]`, test whether an arbitrary object is a `List<String>` (since Java 16 `instanceof List<String>` compiles only when the static type already guarantees the type argument), or overload a method on `List<String>` and `List<Integer>`, and it is one reason a primitive cannot be a type argument. Java chose erasure when generics arrived in Java 5 so that generic code could work with the existing non-generic libraries.
>
> Home chapter: [Generics](/generics-in-java).

**Question 27.** Why is a `List<String>` not a `List<Object>`, when a `String[]` is an `Object[]`?

> [!SOLUTION] Show solution
>
> Generic types are invariant. If `List<String>` were a subtype of `List<Object>`, a method that received it as a `List<Object>` could add an `Integer`, and the caller's list of strings would be corrupted without any error until much later. Arrays are covariant, so assigning a `String[]` to an `Object[]` variable compiles, and storing an `Integer` through that variable then throws `ArrayStoreException` at run time, because every array knows its element type and checks each store. A generic list does not know its element type at run time, because of erasure, so the check has to happen at compile time instead. Wildcards give back flexibility safely: a `List<? extends Object>` parameter accepts a `List<String>` for reading.
>
> Home chapter: [Generics](/generics-in-java).

**Question 28.** What does PECS mean?

> [!SOLUTION] Show solution
>
> PECS stands for "producer extends, consumer super": use `? extends T` for a parameter you only read `T` values from, and `? super T` for one you only write `T` values into. A `List<? extends Number>` accepts a list of `Integer` or of `Double`; you can read `Number` values from it, but you cannot add anything except `null`. A `List<? super Integer>` accepts a list of `Integer`, `Number` or `Object`; you can add `Integer` values, but you can read them back only as `Object`. The JDK's `Collections.copy` declares its destination as `List<? super T>` and its source as `List<? extends T>` for this reason. A parameter that is both read and written takes no wildcard.
>
> Home chapter: [Generics](/generics-in-java).

## Collections and HashMap {#collections}

Collections questions are where interviewers probe deepest, and `HashMap` is the single most asked topic in Java interviews.

**Question 29.** When is `ArrayList` faster than `LinkedList`, and is the reverse ever true?

> [!SOLUTION] Show solution
>
> `ArrayList` keeps its elements in an array: `get(i)` takes constant time, `add` at the end takes amortised constant time (the array grows by half when it is full), and inserting or removing in the middle shifts every later element, which takes time proportional to their number. `LinkedList` is a doubly linked list: `get(i)` walks from the nearer end, while inserting or removing takes constant time only once you are at the position, at either end or through an iterator. In practice `ArrayList` wins nearly every measurement, even with many insertions in the middle, because shifting a contiguous array is fast and cache-friendly, while every linked node is a separate object reached through a pointer. For a queue or a stack use `ArrayDeque`, which leaves `LinkedList` with few good uses.
>
> Home chapter: [The Collections Framework](/collections-in-java), and [linked lists](/introduction-to-linked-lists) in the data structures series.

**Question 30.** How does `HashMap` work internally?

> [!SOLUTION] Show solution
>
> A `HashMap` keeps an array of buckets, called the table, whose length is a power of two: 16 by default, allocated on the first `put`. To place a key it calls `hashCode()`, mixes the high bits into the low ones with `h ^ (h >>> 16)`, and uses the low bits as the bucket index, `(n - 1) & hash` for a table of length n. Keys with the same index share a bucket as a linked list, and a lookup compares the stored hash first and then calls `equals` on each entry there. When the number of entries exceeds the capacity times the load factor of 0.75, which is 12 for the default table, the table doubles and the entries are redistributed. Since Java 8, a bucket that grows past 8 entries becomes a red-black tree if the table has at least 64 buckets (a smaller table resizes instead), which keeps a crowded bucket's cost logarithmic when its keys can be ordered.
>
> Home chapter: [The Collections Framework](/collections-in-java#hashmap-internals), and [hashing](/hashing) in the data structures series.

Figure 2 follows three keys into the default table. The strings "Aa" and "BB" are a famous pair with the same hash code, 2112, so they always share a bucket. For "Emma" the mixing step matters: its hash code ends in the bits that select bucket 12, but after the high bits are mixed in, the key lands in bucket 13.

![Left: three keys and how they are placed. "Aa" has hash code 2112 and index 0. "BB" also has hash code 2112 and index 0, a collision. "Emma" has hash code 2163804, which becomes 2163837 after the high bits are mixed in, and index 13. Right: a table of 16 buckets numbered 0 to 15. Bucket 0 points to a chain of two entries, Aa then BB, and bucket 13 points to one entry, Emma. Notes at the bottom: the table resizes when the size exceeds 16 times 0.75, which is 12, and a bucket with more than 8 entries becomes a tree once the table has at least 64 buckets.](figures/hashmap.svg)

*Figure 2. A default HashMap with three keys. Equal hash codes always collide; different hash codes collide when their low bits match.*

**Question 31.** What does fail-fast mean for an iterator, and what is a fail-safe iterator?

> [!SOLUTION] Show solution
>
> The iterators of `ArrayList`, `HashMap` and the other general-purpose collections remember the collection's modification count when they are created, and `next()` throws `ConcurrentModificationException` if the collection was structurally changed by anything other than the iterator itself. This happens in a single thread too; removing from a list inside a for-each loop is the usual cause. The check is best-effort: removing the second-to-last element ends the loop silently, because `hasNext()` returns false before `next()` gets a chance to check, as the program shows. Remove elements with `Iterator.remove()` or `removeIf`. The concurrent collections do not throw. `ConcurrentHashMap` has weakly consistent iterators, which may or may not reflect changes made after they were created, and `CopyOnWriteArrayList` iterates over a snapshot of the array taken when the iterator was created, so it never sees later changes; both are often called fail-safe.
>
> <details><summary>Full program</summary>
>
> ```java title="FailFast.java"
> import java.util.ArrayList;
> import java.util.ConcurrentModificationException;
> import java.util.List;
>
> public class FailFast {
>     static void removeInLoop(int target) {
>         List<Integer> loans = new ArrayList<>(List.of(101, 102, 103, 104));
>         try {
>             for (Integer id : loans) {
>                 if (id == target) {
>                     loans.remove(id);
>                 }
>             }
>             System.out.println("no exception: " + loans);
>         } catch (ConcurrentModificationException e) {
>             System.out.println("ConcurrentModificationException: " + loans);
>         }
>     }
>
>     public static void main(String[] args) {
>         removeInLoop(101);
>         removeInLoop(103);
>         List<Integer> loans = new ArrayList<>(List.of(101, 102, 103, 104));
>         loans.removeIf(id -> id == 101);
>         System.out.println("removeIf: " + loans);
>     }
> }
> ```
>
> ```text output-of="FailFast.java"
> ConcurrentModificationException: [102, 103, 104]
> no exception: [101, 102, 104]
> removeIf: [102, 103, 104]
> ```
>
> </details>
>
> Home chapter: [The Collections Framework](/collections-in-java#iterators).

**Question 32.** What is the difference between `Comparable` and `Comparator`?

> [!SOLUTION] Show solution
>
> `Comparable<T>` is implemented by the class itself and defines its natural ordering through one method, `compareTo`; `String`, `Integer` and `LocalDate` implement it, and `TreeMap` and `Collections.sort` use it when no comparator is given. A `Comparator<T>` is a separate object with a `compare(a, b)` method, so one class can be sorted in many orders, including classes you cannot change. Since Java 8, comparators are built from key extractors, as in `Comparator.comparing(Book::title)` followed by `thenComparing`. Both return a negative number, zero or a positive number, and writing them as `a - b` can overflow, so use `Integer.compare`. A natural ordering should be consistent with `equals`, because a `TreeSet` treats two elements that compare as 0 as duplicates.
>
> Home chapter: [The Collections Framework](/collections-in-java#comparing), and [Comparators, the Functional Way](/comparators-the-functional-way#keys) for comparator chains.

**Question 33.** How do `HashMap`, `Hashtable` and `ConcurrentHashMap` differ?

> [!SOLUTION] Show solution
>
> `HashMap` is unsynchronised, allows one `null` key and any number of `null` values, and is the default choice for a map used by one thread. `Hashtable` is a legacy class from Java 1.0 that synchronises every method on the whole table and rejects `null` keys and values; it survives for old code. `ConcurrentHashMap` is built for many threads: since Java 8 it fills an empty bucket with a compare-and-swap and otherwise locks only that bucket, reads take no lock, and atomic methods such as `merge`, `compute` and `putIfAbsent` make check-then-act updates safe. It rejects `null`, because when another thread can change the map between two calls, a `get` that returns `null` must mean that the key is absent. `Collections.synchronizedMap` wraps a map behind one lock, much like `Hashtable`.
>
> Home chapter: [The Collections Framework](/collections-in-java).

<Quiz id="q5" />

## I/O and serialization {#io}

The I/O questions test whether you can explain the layering of the `java.io` classes and the risks of built-in serialization.

**Question 34.** What is the difference between byte streams and character streams?

> [!SOLUTION] Show solution
>
> Byte streams, `InputStream` and `OutputStream` and their subclasses, move raw bytes and suit binary data such as images or class files. Character streams, `Reader` and `Writer`, move `char` values and convert to and from bytes with a charset, so they suit text. The bridge classes `InputStreamReader` and `OutputStreamWriter` do the conversion and should be given the charset explicitly; since Java 18 the default charset is UTF-8 on every platform (JEP 400). Reading text through a byte stream and casting each byte to `char` breaks for every character outside ASCII, since UTF-8 encodes those with several bytes.
>
> Home chapter: [Classic Java I/O](/traditional-java-io).

**Question 35.** Why is a `BufferedReader` faster than reading a `FileReader` directly, and which design pattern does it follow?

> [!SOLUTION] Show solution
>
> Each `read()` on a bare `FileInputStream` is a native call into the operating system, and each `read()` on a `FileReader` is a locked call through its charset decoder, so reading one character at a time costs far more than an ordinary method call. A `BufferedReader` fetches a large block, 8192 characters by default, in one call and serves later reads from memory; it also adds `readLine()`. It is a decorator: it has the same type, `Reader`, as the object it wraps and adds behaviour, so decorators stack, as in a `BufferedReader` around an `InputStreamReader` around a `GZIPInputStream` around a `FileInputStream`. Closing the outermost decorator closes the whole chain. On the output side, `flush()` hands a buffer to the operating system, which is not yet the same as writing it to disk.
>
> Home chapter: [Classic Java I/O](/traditional-java-io).

**Question 36.** What do `transient` and `serialVersionUID` do?

> [!SOLUTION] Show solution
>
> Java serialization writes an object's non-static fields, and the objects they refer to, to a byte stream, and the class must implement the marker interface `Serializable`. A `transient` field is skipped, so after deserialization it holds its default value; this suits passwords, caches and anything that can be recomputed. Deserialization does not run the class's constructor or its field initialisers, so even a field declared as `transient int visits = 7` comes back as 0, as the program shows. `serialVersionUID` is the class's version number: the reader compares it with the number in the stream and throws `InvalidClassException` when they differ, and a class that does not declare one gets a number computed from its details, so a harmless edit breaks old data. Deserializing untrusted bytes is a security risk, so prefer JSON or another explicit format, and install an `ObjectInputFilter` when built-in serialization cannot be avoided.
>
> <details><summary>Full program</summary>
>
> ```java title="TransientDemo.java"
> import java.io.ByteArrayInputStream;
> import java.io.ByteArrayOutputStream;
> import java.io.IOException;
> import java.io.ObjectInputStream;
> import java.io.ObjectOutputStream;
> import java.io.Serializable;
>
> public class TransientDemo {
>     static class Member implements Serializable {
>         private static final long serialVersionUID = 1L;
>         private final String name;
>         private transient String password;
>         private transient int visits = 7;
>
>         Member(String name, String password) { this.name = name; this.password = password; }
>
>         @Override
>         public String toString() { return name + ", password=" + password + ", visits=" + visits; }
>     }
>
>     public static void main(String[] args) throws IOException, ClassNotFoundException {
>         Member asha = new Member("asha", "secret");
>         System.out.println("before: " + asha);
>         ByteArrayOutputStream bytes = new ByteArrayOutputStream();
>         try (ObjectOutputStream out = new ObjectOutputStream(bytes)) {
>             out.writeObject(asha);
>         }
>         try (ObjectInputStream in = new ObjectInputStream(new ByteArrayInputStream(bytes.toByteArray()))) {
>             System.out.println("after:  " + in.readObject());
>         }
>     }
> }
> ```
>
> ```text output-of="TransientDemo.java"
> before: asha, password=secret, visits=7
> after:  asha, password=null, visits=0
> ```
>
> </details>
>
> Home chapter: [Classic Java I/O](/traditional-java-io).

## Threads, locks and the memory model {#threads}

Concurrency questions separate candidates quickly, because a vague answer here usually means a program with a race in it.

**Question 37.** What is the difference between calling `start()` and calling `run()` on a thread?

> [!SOLUTION] Show solution
>
> `start()` asks the JVM to create a new thread of execution, which then calls `run()`, and `start()` itself returns at once. Calling `run()` directly is an ordinary method call that executes the body in the current thread, so nothing runs concurrently. A thread can be started only once; a second call to `start()` throws `IllegalThreadStateException`. The usual way to give a thread its work is a `Runnable`, often a lambda, passed to the constructor, which keeps the task separate from the thread that runs it; larger programs submit tasks to an executor instead of creating threads by hand.
>
> Home chapter: [Java Threads](/introduction-to-multithreading-in-java).

**Question 38.** What is the difference between `synchronized` and `ReentrantLock`?

> [!SOLUTION] Show solution
>
> Both provide mutual exclusion with the same memory-visibility guarantees, and both are reentrant: a thread that holds the lock can acquire it again. `synchronized` is part of the language; it locks an object's monitor and releases it automatically when the block or method exits, even through an exception. `ReentrantLock`, added with `java.util.concurrent` in Java 5, is an object whose `lock()` you must pair with an `unlock()` call in a `finally` block, and in exchange it offers `tryLock` with or without a timeout, `lockInterruptibly`, an optional fair ordering, and any number of `Condition` queues per lock. Use `synchronized` by default and a `ReentrantLock` when you need one of those features.
>
> Home chapter: [java.util.concurrent](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#reentrantlock).

**Question 39.** What does `volatile` guarantee, and what does it not guarantee?

> [!SOLUTION] Show solution
>
> A write to a `volatile` field happens-before every later read of that field, so a reader sees the latest value and also everything the writer did before the write; this makes `volatile` correct for a stop flag or for publishing a reference to an immutable object. It also makes reads and writes of `long` and `double` fields atomic. It does not make compound actions atomic: `count++` on a volatile field is still a read, an addition and a write, and two threads can lose updates, so use `AtomicInteger`, `LongAdder` or a lock for counters. Without `volatile` or another happens-before edge, such as a lock, `Thread.start` or `Thread.join`, a thread that loops on a plain `boolean` flag may keep running forever after another thread sets it.
>
> Home chapter: [Java Threads](/introduction-to-multithreading-in-java#volatile).

**Question 40.** What is the difference between `wait()` and `sleep()`?

> [!SOLUTION] Show solution
>
> `Thread.sleep` is a static method that pauses the current thread for a given time and keeps every lock the thread holds. `wait()` is an instance method of `Object` that may be called only while holding that object's monitor, otherwise it throws `IllegalMonitorStateException`. It releases the monitor and suspends the thread until another thread calls `notify()` or `notifyAll()` on the same object, a timeout expires, or a spurious wakeup occurs, and it reacquires the monitor before returning. Because of spurious wakeups, and because another thread may change the state first, `wait()` belongs in a `while` loop that rechecks the condition. Both methods throw `InterruptedException` when the thread is interrupted.
>
> Home chapter: [Java Threads](/introduction-to-multithreading-in-java#wait-notify).

<Quiz id="q6" />

**Question 41.** What is a deadlock, and how do you prevent one?

> [!SOLUTION] Show solution
>
> A deadlock is a set of threads in which each waits for a lock held by another member of the set, so none of them can proceed. With two bank accounts, one thread locks account 1 and waits for account 2 while another thread locks account 2 and waits for account 1. A deadlock needs four conditions at once: mutual exclusion, hold and wait, no preemption and a circular wait. The standard prevention breaks the circular wait by acquiring locks in one global order, for example by account id, as in the program below; the alternatives are `tryLock` with a timeout followed by backing off, or holding only one lock at a time. A thread dump taken with `jstack` reports the Java-level deadlocks it finds.
>
> <details><summary>Full program</summary>
>
> ```java title="Transfer.java"
> public class Transfer {
>     static final class Account {
>         private final int id;
>         private int balance;
>
>         Account(int id, int balance) { this.id = id; this.balance = balance; }
>     }
>
>     static void transfer(Account from, Account to, int amount) {
>         Account first = from.id < to.id ? from : to;  // lower id first
>         Account second = (first == from) ? to : from;
>         synchronized (first) {
>             synchronized (second) {
>                 from.balance -= amount;
>                 to.balance += amount;
>             }
>         }
>     }
>
>     public static void main(String[] args) throws InterruptedException {
>         Account a = new Account(1, 1000);
>         Account b = new Account(2, 1000);
>         Thread clerk1 = new Thread(() -> { for (int i = 0; i < 100_000; i++) transfer(a, b, 1); });
>         Thread clerk2 = new Thread(() -> { for (int i = 0; i < 100_000; i++) transfer(b, a, 1); });
>         clerk1.start();
>         clerk2.start();
>         clerk1.join();
>         clerk2.join();
>         System.out.println("a=" + a.balance + " b=" + b.balance + " total=" + (a.balance + b.balance));
>     }
> }
> ```
>
> ```text output-of="Transfer.java"
> a=1000 b=1000 total=2000
> ```
>
> </details>
>
> Each clerk moves 1 rupee at a time in opposite directions 100,000 times, so both balances return to 1000. With the two `synchronized` blocks written as `from` then `to`, the same program can hang forever.
>
> Home chapters: [java.util.concurrent](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#deadlock), and [deadlock](/deadlock) in the operating systems series.

Figure 3 shows why the order matters. When each clerk locks its source account first, each can end up holding the lock the other needs, and the waits form a cycle. When both lock the lower id first, the second clerk waits before it holds anything, so no cycle can form.

![Top panel, each clerk locks its source account first: clerk1 holds Account 1 and waits for Account 2, while clerk2 holds Account 2 and waits for Account 1; the two waits cross and form a cycle, a deadlock. Bottom panel, both lock the lower id first: clerk1 holds Account 1 and Account 2, and clerk2 waits for Account 1 while holding nothing, so there is no cycle. Solid lines mean holds, dashed lines mean waits for.](figures/deadlock.svg)

*Figure 3. Locking in a fixed global order removes the circular wait.*

**Question 42.** How many threads should a thread pool have?

> [!SOLUTION] Show solution
>
> For tasks that only compute, use about one thread per core, as reported by `availableProcessors()`, perhaps plus one; more threads only add context switches. For tasks that spend time waiting, on disk, network or other services, more threads keep the cores busy, and the estimate from Goetz's Java Concurrency in Practice is
>
> $$
> N_{\text{threads}} = N_{\text{cpu}} \times U \times \left(1 + \frac{W}{C}\right),
> $$
>
> where $U$ is the target CPU utilisation between 0 and 1 and $W/C$ is the ratio of waiting time to computing time. With 8 cores, full utilisation and tasks that wait 90 ms for every 10 ms of computing, the estimate is $8 \times (1 + 9) = 80$ threads. Measure afterwards, bound the task queue so that overload becomes visible, and keep in mind that a cached thread pool creates a new thread whenever all its threads are busy. For tasks that mostly block, the [virtual threads](/java-virtual-threads) of Java 21 remove the sizing question.
>
> Home chapter: [java.util.concurrent](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#sizing).

<Quiz id="q7" />

## JVM memory and garbage collection {#jvm}

The last group asks where things live and when they die. A clear picture of stacks, heap and roots answers most of it.

**Question 43.** What is stored on the stack and what is stored on the heap?

> [!SOLUTION] Show solution
>
> Each thread has its own JVM stack of frames, one frame per active method call, holding that call's parameters, local variables and intermediate values; a local of primitive type holds its value in the frame, and a local of reference type holds only the reference. Every object and every array lives on the heap, which all threads share and the garbage collector manages. Static fields belong to their class (HotSpot keeps them with the class's `Class` object on the heap), and class metadata lives in metaspace. A frame disappears when its method returns, so the stack needs no garbage collection, and runaway recursion fills it and throws `StackOverflowError`. The JIT compiler may avoid a heap allocation for an object that provably never leaves a method (escape analysis), which changes the speed of a program but not its behaviour.
>
> Home chapter: [Inside the JVM](/inside-the-jvm-memory-class-loading-and-gc).

![Left: the stack of the main thread with two frames. The top frame, lend, holds a reference named book that points to Book 101 on the heap. The frame below, main, holds count with the value 3 and a reference named catalog that points to an ArrayList on the heap. Below the stack, a static field named featured points to Book 102. Right: the heap. The ArrayList points to Book 101 and Book 102. Book 103 has no incoming reference and is marked unreachable.](figures/stack-heap.svg)

*Figure 4. Frames and static fields hold references into the shared heap. Book 103 is reachable from no root, so it is garbage.*

**Question 44.** What are GC roots, and how does the garbage collector decide what is garbage?

> [!SOLUTION] Show solution
>
> An object is live if a chain of references leads to it from a GC root, and garbage otherwise. The roots include the local variables and operand values in every frame of every running thread, the static fields of loaded classes, the running threads themselves, references held by native code through JNI, and objects in use as monitors. The collector marks everything reachable from the roots and reclaims the rest, so a group of objects that refer to each other but cannot be reached from a root is collected, which simple reference counting cannot do. `System.gc()` is only a request, and the only promise the language makes is that memory of unreachable objects may be reused. In Figure 4, Book 101 is reachable along two paths, Book 102 is reachable through both the list and the static field, and Book 103 is garbage.
>
> Home chapters: [Inside the JVM](/inside-the-jvm-memory-class-loading-and-gc#roots), building on [Java for C Programmers](/basics-of-java-for-c-programmers).

**Question 45.** Can a Java program have a memory leak?

> [!SOLUTION] Show solution
>
> It can. The collector frees only unreachable objects, so a program leaks when it keeps references to objects it will not use again. Typical causes are a static collection or cache that only grows, listeners and callbacks that are registered and never removed, `ThreadLocal` values left behind on pool threads that live as long as the program, a non-static inner class whose instances keep their outer object alive, and a class loader kept alive by one stray reference, which keeps every class it loaded. The symptom is a heap that is fuller after each full collection until an `OutOfMemoryError` reports "Java heap space"; a heap dump shows which root holds the objects. Bounded caches, removing listeners and calling `ThreadLocal.remove()` prevent the usual cases.
>
> Home chapter: [Inside the JVM](/inside-the-jvm-memory-class-loading-and-gc#leaks).

**Question 46.** What is the difference between `StackOverflowError` and `OutOfMemoryError`, and what replaced the permanent generation?

> [!SOLUTION] Show solution
>
> `StackOverflowError` means that one thread's stack is full, almost always because of unbounded recursion. `OutOfMemoryError` means that the JVM could not allocate memory, and its message names the kind: "Java heap space" (the heap is full of live objects), "Metaspace" (class metadata, often from a class-loader leak), "unable to create native thread" (the operating system refused another thread) or "Direct buffer memory" (off-heap buffers). Both are subclasses of `Error`, which a program should not normally catch. Java 8 replaced the permanent generation, an area of the heap for class metadata with a fixed maximum size, with metaspace in native memory, which grows as needed (JEP 122). That is why the message "PermGen space" no longer appears.
>
> Home chapter: [Inside the JVM](/inside-the-jvm-memory-class-loading-and-gc#errors).

<Quiz id="q8" />

## Tracing two puts into a HashMap {#put-sequence}

Interviewers often finish with an open question that crosses several topics. This one combines hashing, `equals`, the table layout and the resize rule, and Figure 2 helps.

**Question 47.** A new `HashMap<String, Integer>` called `catalog` receives `catalog.put("Aa", 1)` and then `catalog.put("BB", 2)`. Describe, step by step, what each call does.

> [!SOLUTION] Show solution
>
> 1. The first `put` finds no table, so it allocates one with the default 16 buckets and sets the resize threshold to $16 \times 0.75 = 12$.
> 2. It computes `"Aa".hashCode()`, which is 2112, mixes the high bits in (they are all zero here, so the hash stays 2112) and takes $2112 \mathbin{\&} 15 = 0$ as the index. Bucket 0 is empty, so a new entry goes there, and the size becomes 1.
> 3. The second `put` computes `"BB".hashCode()`, which is also 2112, so the index is again 0. The bucket is not empty, so the map compares the stored hash, finds it equal, and calls `"BB".equals("Aa")`, which returns false.
> 4. No entry in the bucket matches, so a new entry is appended to the bucket's list. The size becomes 2, which does not exceed 12, so there is no resize. A `get("BB")` later walks the same path and finds the second entry.
>
> If `"Aa"` had been put again with a new value, step 3 would have found an equal key and replaced its value, leaving the size at 1. This is the behaviour that breaks when `equals` and `hashCode` disagree, as in [Question 11](#oop).

The modern half of the series starts with [Composing Functions](/composing-functions), which builds new functions out of the lambdas and functional interfaces you already know. Interviews for modern Java positions also ask about streams, records, sealed types, pattern matching and virtual threads, and the chapters on [streams](/do-you-know-java-streams), [records](/java-records), [sealed types](/sealed-types), [pattern matching](/switch-and-pattern-matching) and [virtual threads](/java-virtual-threads) cover the questions asked about them.
