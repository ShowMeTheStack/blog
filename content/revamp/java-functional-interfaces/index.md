---
title: "Functional Interfaces: The Complete Map of java.util.function"
slug: "java-functional-interfaces"
date: "2026-12-14"
updated: "2026-12-14"
description: "Every lambda in Java becomes an object of a functional interface. This chapter explains exactly what makes an interface functional, decodes the 43 interfaces of java.util.function from four basic shapes, and shows when to use the primitive versions, when to write your own interface and how to adapt one interface to another."
tags: [java, functional-interfaces, java-util-function, lambdas, primitive-specializations, boxing, runnable, callable]
series: "Java"
series_order: 21
teaches: [functional-interface, functional-interface-annotation, java-util-function, four-functional-families, bi-and-operator-variants, primitive-functional-specializations, boxing-cost-of-generic-functions, functional-interfaces-outside-java-util-function, designing-custom-functional-interfaces, adapting-between-functional-interfaces]
mentions: [lambda-expressions, target-typing, wrapper-classes-and-autoboxing, method-references, comparable-and-comparator, callable-and-future, checked-exceptions-in-lambdas, combinator-default-methods, currying-and-partial-application, boxing-tax, functional-interface-reference, project-valhalla, lambda-cost-and-escape-analysis, generic-classes]
prerequisites: [lambda-expressions, target-typing, interfaces-default-static-private-methods, wrapper-classes-and-autoboxing]
merged_from: []
---

A lambda expression has no type of its own. As the chapter on [target typing](/introduction-to-functional-programming-in-java#target-typing) showed, it becomes an object of whatever interface the surrounding code expects, and that interface must be a functional interface. This chapter is about those interfaces. Java 8 added 43 of them in the package `java.util.function`, and together with a handful of older interfaces such as `Runnable` and `Comparator` they are the vocabulary in which every functional API of the JDK is written. Once you know them, a parameter of type `Predicate` or `Consumer` tells you at a glance what a method will do with the lambda you pass, and the methods you write yourself fit the rest of the platform.

**Prerequisites:** [lambda expressions and target typing](/introduction-to-functional-programming-in-java), [default and static interface methods](/java-interfaces-and-abstract-classes#static-private) and [boxing](/basics-of-java-for-c-programmers#boxing). Generic types appear here only as you use them: read `Function<String, Integer>` as "a function that takes a `String` and returns an `Integer`". How generics work, including the wildcards such as `? super T` that appear in JDK signatures, is the subject of [Generics](/generics-in-java#pecs).

## What makes an interface functional {#functional-interface}

A **functional interface** is an interface with exactly one abstract method, often called its **single abstract method** or SAM. That method is the one a lambda implements. The rule counts only abstract methods, so a functional interface may also have any number of default and static methods, and it may redeclare public methods of `Object` such as `equals`, which every class implements anyway.

```java id="validator"
    @FunctionalInterface
    interface Validator<T> {

        boolean isValid(T value);        // the single abstract method

        default Validator<T> and(Validator<T> other) {  // defaults: ok
            return v -> isValid(v) && other.isValid(v);
        }

        static <T> Validator<T> not(Validator<T> v) {   // statics: ok
            return x -> !v.isValid(x);
        }

        @Override
        boolean equals(Object o);               // Object methods: fine
    }
```

`Validator` is functional because `isValid` is its only abstract method. The default method `and` builds a new validator out of two existing ones, a pattern that [Default methods that build new objects](/java-interfaces-and-abstract-classes#combinators) introduced. The program below makes two validators from lambdas, a not-blank check and a length limit of 8, and combines them with `and`. The name `"ada"` passes both checks, a blank string fails the first, and `"grace-hopper"`, with 12 characters, fails the second, so the program prints `true false false`.

<details><summary>Using the validator</summary>

```java id="validator-use"
        Validator<String> notBlank = s -> !s.isBlank();
        Validator<String> shortEnough = s -> s.length() <= 8;
        Validator<String> username = notBlank.and(shortEnough);

        System.out.println(username.isValid("ada") + " "
                + username.isValid("   ") + " "
                + username.isValid("grace-hopper"));
```

```text id="validator-out" output-of="samrules"
true false false
```

</details>

**What counts as abstract.** Three details decide the borderline cases, and all three are popular interview questions.

- Abstract methods inherited from a superinterface count. An interface `Task` that extends `Runnable` and declares `void cancel()` has two abstract methods, `run` and `cancel`, so it is not functional. Redeclaring an inherited method with the same signature adds nothing: an interface that extends `Runnable` and declares `void run()` again still has one.
- Only the public methods of `Object` are exempt: `equals`, `hashCode` and `toString`. The method `clone` is protected in `Object`, so an interface that declares `Object clone()` has gained a real abstract method, which every implementing class would have to provide as a public method.
- `Comparator` declares both `compare` and `equals(Object)` as abstract and is still functional, because `equals` is a public method of `Object`.

The annotation `@FunctionalInterface` is optional: any interface with a single abstract method is functional, annotated or not. What the annotation adds is a compile-time check. If someone later adds a second abstract method, the interface stops being a lambda target, and without the annotation the error appears at every lambda that implemented it, possibly in code you have never seen. With the annotation, the interface itself fails to compile, where the mistake was made. Annotate every interface that you intend to be implemented with lambdas.

<details><summary>An annotated interface with two abstract methods, and the compiler's message</summary>

```java id="two-abstract"
    @FunctionalInterface
    interface Codec {
        String encode(String text);
        String decode(String text);          // a second abstract one
    }
```

```text id="two-abstract-err" output-of="twoabstract"
TwoAbstract.java:7: error: Unexpected @FunctionalInterface annotation
    @FunctionalInterface
    ^
  Codec is not a functional interface
    multiple non-overriding abstract methods found in interface Codec
```

</details>

The program below tests the three borderline rules with the annotation. `Copier` and `Task` are rejected for the reasons above, and `Job`, which repeats `run`, is accepted.

<details><summary>Three borderline interfaces and the compiler's verdict</summary>

```java title="CloneCounts.java"
@FunctionalInterface
interface Copier {
    Object copy();
    Object clone();          // protected in Object, so this one counts
}

@FunctionalInterface
interface Task extends Runnable {
    void cancel();           // run() is inherited: two abstract methods
}

@FunctionalInterface
interface Job extends Runnable {
    void run();              // the same method again: still one
}

public class CloneCounts {
    public static void main(String[] args) {
        Job job = () -> System.out.println("job");
        job.run();
    }
}
```

```console id="clone-errors" output-of="clone_errors"
CloneCounts.java:1: error: Unexpected @FunctionalInterface annotation
@FunctionalInterface
^
  Copier is not a functional interface
    multiple non-overriding abstract methods found in interface Copier
CloneCounts.java:7: error: Unexpected @FunctionalInterface annotation
@FunctionalInterface
^
  Task is not a functional interface
    multiple non-overriding abstract methods found in interface Task
2 errors
```

</details>

> [!DEEPER] Going deeper
> A lambda cannot declare type parameters of its own. An interface whose single abstract method is generic, such as `interface Id { <T> T id(T x); }`, is technically functional, but no lambda can implement it; only a method reference or a class can. This is why the functional interfaces of the JDK put their type parameters on the interface, as in `Function<T, R>`, and never on the method.

<Quiz id="q1" />

## The four families {#four-families}

Most of `java.util.function` is variations on four basic shapes. They differ in whether the function takes an input and whether it returns a result.

![Four rows, one per family. Function of T and R has the method R apply(T t) and maps T to R, to transform a value. Predicate of T has boolean test(T t) and maps T to boolean, to decide or filter. Supplier of T has T get() and maps nothing to T, to produce or defer a value. Consumer of T has void accept(T t) and maps T to nothing, to act through a side effect.](figures/four-families.svg)

*Figure 1. The four families: what goes in, what comes out, and the name of the method you call.*

Here is one of each, created from lambdas and then called:

```java id="families"
        Function<String, Integer> length = s -> s.length(); // T -> R
        Predicate<String> empty = s -> s.isEmpty();     // T -> boolean
        Supplier<LocalDate> epoch = () -> LocalDate.EPOCH;  // () -> T
        Consumer<String> shout =                            // T -> ()
                s -> System.out.println(s.toUpperCase() + "!");

        System.out.println(length.apply("gatherer"));
        System.out.println(empty.test(""));
        System.out.println(epoch.get());
        shout.accept("side effects live here");
```

```text id="families-out" output-of="fourfamilies"
8
true
1970-01-01
SIDE EFFECTS LIVE HERE!
```

The word `"gatherer"` has 8 letters, the empty string is empty, `LocalDate.EPOCH` is the first day of 1970, and the consumer prints its argument in capitals. Each family's method name is worth memorizing, because you call it explicitly whenever you use a function value: `apply` for functions, `test` for predicates, `get` for suppliers and `accept` for consumers. Writing `length(...)` does not work; a function value is an object, and you call its method.

The families also hint at where a program's side effects are. A `Function` or a `Predicate` can be, and usually should be, a [pure function](/introduction-to-functional-programming-in-java#what-functional) whose result depends only on its argument. A `Consumer` returns nothing, so the only reason to call one is its side effect. A `Supplier` takes nothing, so unless it returns a constant it must either read some state, such as the clock, a random source or a field, or create a new object on each call, as `ArrayList::new` does.

You have already passed these interfaces to library methods. A list's `forEach` takes a `Consumer`, its `removeIf` takes a `Predicate`, and a stream's `map` takes a `Function` ([streams](/do-you-know-java-streams) come later; read `map` as "apply this to every element"). The program in the box uses a function, a consumer and a predicate with those methods, plus a `BinaryOperator`, the two-argument operator of the next section. Note that `removeIf` needs a list that allows removal, so the numbers are copied into an `ArrayList` first.

<details><summary>Functions, consumers and predicates at work in the list methods</summary>

```java title="EverydayUses.java"
import java.util.ArrayList;
import java.util.List;
import java.util.function.BinaryOperator;
import java.util.function.Consumer;
import java.util.function.Function;
import java.util.function.Predicate;

public class EverydayUses {
    public static void main(String[] args) {
        Function<String, Integer> stringLength = str -> str.length();
        Consumer<String> printUpperCase = str -> System.out.println(str.toUpperCase());
        Predicate<Integer> isEven = num -> num % 2 == 0;
        BinaryOperator<Integer> add = (a, b) -> a + b;

        System.out.println(stringLength.apply("Functional Interface"));
        printUpperCase.accept("hello functional interfaces!");
        System.out.println(isEven.test(4) + " " + isEven.test(5) + " " + add.apply(12, 30));

        List<String> names = List.of("Alice", "Bob", "Charlie");
        names.forEach(name -> System.out.println("Hello, " + name + "!"));   // a Consumer
        List<Integer> numbers = new ArrayList<>(List.of(1, 2, 3, 4, 5, 6));
        numbers.removeIf(isEven);                                           // a Predicate
        System.out.println(numbers);
        System.out.println(names.stream().map(stringLength).toList());     // a Function
    }
}
```

```text output-of="EverydayUses.java"
20
HELLO FUNCTIONAL INTERFACES!
true false 42
Hello, Alice!
Hello, Bob!
Hello, Charlie!
[1, 3, 5]
[5, 3, 7]
```

</details>

The string `"Functional Interface"` has 20 characters, counting the space. The same `isEven` predicate that answers `true` for 4 removes the even numbers from the list, and the same `stringLength` function that measured one string maps the three names to their lengths.

<Quiz id="q2" />

## Two arguments, and operators {#bi-and-operators}

Three of the families come in a two-argument version, with the prefix `Bi`: `BiFunction<T, U, R>`, `BiPredicate<T, U>` and `BiConsumer<T, U>`. There is no `BiSupplier`, because a supplier has no inputs to double.

When the input and output types are the same, the JDK offers **operators**. `UnaryOperator<T>` is a `Function<T, T>`, and `BinaryOperator<T>` is a `BiFunction<T, T, T>`. They are declared as subinterfaces, so an operator can be used wherever the corresponding function is expected. `BinaryOperator` also has two static factories, `minBy` and `maxBy`, which turn a `Comparator` into an operator that returns the smaller or the larger of its two arguments.

```java id="arity"
        BiFunction<String, Integer, String> repeat =
                (s, n) -> s.repeat(n);
        BiPredicate<String, Integer> longer = (s, n) -> s.length() > n;
        BiConsumer<String, Integer> show =
                (s, n) -> System.out.println(s + "=" + n);
        UnaryOperator<String> trim = s -> s.strip();      // T -> T
        BinaryOperator<Integer> max = (a, b) -> a >= b ? a : b;
        BinaryOperator<String> shorter = BinaryOperator.minBy(
                Comparator.comparingInt(String::length));

        // every UnaryOperator is also a Function
        Function<String, String> sameAsTrim = trim;
```

The program then calls `repeat` with `"ab"` and 3, `longer` with `"abc"` and 2, `show` with `"answer"` and 42, `sameAsTrim` on a string padded with spaces, `max` on 3 and 7, and `shorter` on `"map"` and `"fold"`:

```text id="arity-out" output-of="arity"
ababab true
answer=42
[x] 7 map
```

`String::length` in the call of `minBy` is a method reference, a short way to write the lambda `s -> s.length()`; [Method references](/java-method-references) is the next chapter. With it, `shorter` compares by length, and `"map"`, with 3 letters, is shorter than `"fold"`, with 4.

The subtyping works in one direction only. An operator is a function, but a function is not an operator, even when its type arguments match. A variable declared as `Function<String, String>` cannot be assigned to a `UnaryOperator<String>` variable, although the lambda that created it would have been a perfectly good operator. The declared type of the variable is what counts.

<details><summary>A function assigned to an operator, and the compiler's message</summary>

```java title="OneWay.java"
import java.util.function.Function;
import java.util.function.UnaryOperator;

public class OneWay {
    public static void main(String[] args) {
        UnaryOperator<String> upper = s -> s.toUpperCase();
        Function<String, String> f = upper;        // fine: an operator is a function
        Function<String, String> g = s -> s.strip();
        UnaryOperator<String> h = g;               // error: a function is not an operator
        System.out.println(f.apply("a") + h.apply(" b "));
    }
}
```

```console id="oneway-errors" output-of="oneway_errors"
OneWay.java:9: error: incompatible types: Function<String,String> cannot be converted to UnaryOperator<String>
        UnaryOperator<String> h = g;               // error: a function is not an operator
                                  ^
1 error
```

</details>

<Quiz id="q3" />

## Primitive specializations {#primitive-specializations}

Generics in Java work only with reference types, so a `Function<Integer, Integer>` must box every `int` into an `Integer` on the way in and unbox it on the way out. To avoid that cost where it matters, `java.util.function` provides versions of the families for the three most important primitive types, `int`, `long` and `double`, plus a `BooleanSupplier`:

```java id="primitives"
        IntPredicate even = n -> n % 2 == 0;          // int -> boolean
        IntUnaryOperator square = n -> n * n;         // int -> int
        IntBinaryOperator gcd = Primitives::gcd;      // int, int -> int
        IntFunction<String> stars = n -> "*".repeat(n);   // int -> R
        ToIntFunction<String> len = s -> s.length();  // T -> int
        DoubleToIntFunction round = d -> (int) Math.round(d);
        ObjIntConsumer<String> times =                // T, int -> ()
                (s, n) -> System.out.println(s.repeat(n));
        BooleanSupplier coinIsFair = () -> true;      // () -> boolean
```

The program tests whether 10 is even, squares 9, takes the greatest common divisor of 12 and 18 (with a `gcd` method of the same class), draws 3 stars, measures `"four"`, rounds 2.5 and asks the coin, and finally prints `"ab"` 3 times:

```text id="primitives-out" output-of="primitives"
true 81 6 *** 4 3 true
ababab
```

`Math.round` rounds halves up, so 2.5 becomes 3. Look at the method names in the calls: a function or supplier with a primitive result has a method named after that result, `applyAsInt` or `getAsBoolean`, while `stars`, whose result is a `String`, keeps `apply`. Predicates keep `test` and consumers keep `accept`, whatever their argument types.

There are 43 interfaces in total, which sounds like a lot to learn. It is not, because their names follow a strict scheme:

| Name part | Meaning | Example |
|---|---|---|
| `Bi...` | two arguments | `BiPredicate<T, U>` |
| `Int...`, `Long...`, `Double...` | the argument is that primitive (in `IntSupplier` and the other suppliers, the result) | `IntPredicate` |
| `ToInt...`, `ToLong...`, `ToDouble...` | the result is that primitive | `ToIntFunction<T>` |
| `IntToLong...` and similar | one primitive in, another out | `IntToDoubleFunction` |
| `Obj...Consumer` | an object and a primitive | `ObjIntConsumer<T>` |
| `...UnaryOperator`, `...BinaryOperator` | arguments of the result's type | `IntBinaryOperator` |
| `getAs...`, `applyAs...` | the method of a function or supplier with a primitive result | `applyAsInt` |

![Three interface names cut into their parts. ToDoubleBiFunction of T and U: ToDouble means the result is a double, Bi means two inputs T and U, Function means it takes input and returns a result, so the method is double applyAsDouble(T t, U u). LongToIntFunction: Long means the input is a long, ToInt means the result is an int, so the method is int applyAsInt(long value). ObjIntConsumer of T: Obj and Int mean an object T and an int come in, Consumer means nothing comes out, so the method is void accept(T t, int value).](figures/decode-names.svg)

*Figure 2. Decoding a name: each part answers one question about the inputs or the result.*

With the scheme you can decode any name. `ToDoubleBiFunction<T, U>` takes two objects and returns a `double`; `LongToIntFunction` takes a `long` and returns an `int`. Two pairs are easy to mix up. `IntFunction<R>` takes an `int` and returns an object, while `ToIntFunction<T>` takes an object and returns an `int`. And a function from a primitive to the same primitive is called an operator, `IntUnaryOperator`, because there is no `IntToIntFunction`. Some cells of the map are empty on purpose; there is, for example, no `ObjIntFunction`, and when you need one you define it yourself. [Functional interfaces at a glance](/java-reference-functional-interfaces) lists all 43 with their methods.

**Why is there no `CharPredicate` or `FloatFunction`?** Every additional primitive type would multiply the number of interfaces, and the JDK designers drew the line at the three types that matter most for performance. A `char`, `short` or `byte` [widens](/basics-of-java-for-c-programmers#widening) to `int` automatically, so `IntPredicate` serves for characters (`String.chars()` returns the characters of a string as `int` values, as [primitive streams](/primitive-streams#text) show), and a `float` widens to `double`. Project Valhalla aims to make the question disappear by allowing generics over primitive types ([the road ahead](/java-road-ahead#valhalla)).

<Quiz id="q4" />

## The cost of boxing {#boxing-cost}

The primitive specializations exist for speed, so it is fair to ask what boxing costs. Take a fold, a loop that combines the elements of an `int` array into one accumulated value. With an `IntBinaryOperator`, each step passes two `int` values and gets an `int` back. With a `BinaryOperator<Integer>`, each step boxes the array element with `Integer.valueOf` to pass it in, unboxes both arguments inside the lambda, computes, and boxes the result again. That method is guaranteed to return a shared object for values from −128 to 127 (the [Integer cache](/basics-of-java-for-c-programmers#integer-cache)); outside that range a standard JVM, with default settings, allocates a new `Integer`. Folding an array of 1000 random numbers therefore creates close to 2000 short-lived objects, one for each element and one for each result, and the primitive version creates none.

The just-in-time compiler can sometimes remove boxing with **escape analysis**, when it sees that an `Integer` never leaves the loop, but this depends on inlining and cannot be relied on ([Performance of modern Java](/performance-of-modern-java#escape) measures when it works). The practical rule follows: in hot numeric code, prefer the primitive interfaces; elsewhere, choose whichever reads better.

> [!REALRUN] On a real machine
> A JMH benchmark folded an array of random `int` values with the same lambda, once typed as a boxed operator and once as a primitive one:
>
> ```java id="boxing-functions"
>     final BinaryOperator<Integer> boxed = (a, b) -> a ^ (b * 31);
>     final IntBinaryOperator primitive = (a, b) -> a ^ (b * 31);
> ```
>
> ```java id="boxing-loops"
>     @Benchmark
>     public Integer boxedFold() {
>         Integer acc = 0;
>         for (int v : data) {
>             acc = boxed.apply(acc, v);          // boxes on every call
>         }
>         return acc;
>     }
>
>     @Benchmark
>     public int primitiveFold() {
>         int acc = 0;
>         for (int v : data) {
>             acc = primitive.applyAsInt(acc, v);
>         }
>         return acc;
>     }
> ```
>
> On an Apple M3 Pro with JDK 25.0.4 (JMH 1.37, 3 forks of 5 one-second measurements), the average time per fold was:
>
> | Array size | Boxed (µs) | Primitive (µs) |
> |---|---|---|
> | 1000 | 1.24906 | 0.0522162 |
> | 100000 | 121.868 | 6.71271 |
>
> The boxed fold was about 24 times slower for the small array and about 18 times slower for the large one.

<Quiz id="q5" />

## Functional interfaces elsewhere in the JDK {#elsewhere}

The package `java.util.function` arrived with Java 8, but the idea is older. Any interface with a single abstract method is functional, and the JDK had many of them long before lambdas: `Runnable` (Java 1.0), `Comparator` and `java.io.FileFilter` (Java 1.2), `Callable` and `Thread.UncaughtExceptionHandler` (Java 5), and `java.nio.file.PathMatcher` (Java 7). All of them accept lambdas today.

<details><summary>Older interfaces implemented with lambdas</summary>

```java id="older"
        Runnable task = () -> System.out.println("Runnable (Java 1.0)");
        Callable<Integer> job = () -> 42;                 // Java 5
        Comparator<String> byLength =                     // Java 1.2
                (a, b) -> Integer.compare(a.length(), b.length());
        FileFilter hidden = f -> f.getName().startsWith(".");
        PathMatcher javaFiles =                           // Java 7
                p -> p.toString().endsWith(".java");
        Thread.UncaughtExceptionHandler report =
                (thread, e) -> System.err.println(e.getMessage());
```

```text id="older-out" output-of="othersams"
Runnable (Java 1.0)
42 -1 true true true
true
```

The second line comes from calling each object once: the job returns 42, `"map"` is shorter than `"flatMap"`, `.gitignore` counts as hidden, `Main.java` matches, and the handler exists. The last line uses a `PathMatcher` that the file system builds from the glob pattern `*.java`.

</details>

Three of the older interfaces deserve a closer look.

- `Runnable` is the "no input, no output" shape that `java.util.function` lacks. It describes a task and nothing more: `run()` may be called on the current thread, handed to a `Thread`, or submitted to an executor. Use it for tasks and callbacks that return nothing.
- `Callable<V>` is a `Supplier` whose method `call()` may throw a checked `Exception`. An `ExecutorService` accepts both through `submit` (the [overloads section](/lambda-expressions-in-depth#overloads) of the previous chapter shows how a lambda picks one); a `Callable` lets the task return a value and throw a checked exception, which the caller receives, wrapped in an `ExecutionException`, from its `Future` ([java.util.concurrent](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#futures)).
- `Comparator<T>` compares two values and returns a negative number, zero or a positive number. Write it with `Integer.compare` as above; subtracting two numbers can overflow, as the [comparator trap](/introduction-to-functional-programming-in-java#anonymous-to-lambda) showed. [Comparators, the functional way](/comparators-the-functional-way) builds them from key extractors.

<Quiz id="q6" />

## Designing your own functional interfaces {#custom}

The standard interfaces should be your first choice: every Java developer knows them, and they work with the rest of the JDK. Define your own when one of three reasons applies.

**A shape the JDK does not have.** There are no three-argument interfaces, so a function of three values needs a `TriFunction<A, B, C, R>` with the method `R apply(A a, B b, C c)`.

**Checked exceptions.** No interface in `java.util.function` declares a checked exception, so a lambda that reads a file cannot be a `Function` (the [pitfalls](/lambda-expressions-in-depth#pitfalls) of the previous chapter show the compiler's message). An interface of your own can declare the exception, and a default method can adapt it to the standard `Function` when needed:

```java id="throwing"
    @FunctionalInterface
    interface IOFunction<T, R> {

        R apply(T t) throws IOException;

        /** Adapts this function to a Function, wrapping IOException. */
        default Function<T, R> unchecked() {
            return t -> {
                try {
                    return apply(t);
                } catch (IOException e) {
                    throw new UncheckedIOException(e);
                }
            };
        }
    }
```

`Files::readString`, a method that throws `IOException`, fits `IOFunction<Path, String>`. If `read` is that function, `read.unchecked()` turns it into a `Function` that a library method can call, with the exception wrapped in an unchecked one. [Checked exceptions and lambdas](/checked-exceptions-and-lambdas) compares this with the other ways to handle checked exceptions in functional code.

**A domain meaning.** A `LongUnaryOperator` and a `PriceRule` can have the same shape, but only the second tells a reader what it is for, and only the second can grow domain-specific default methods later.

<details><summary>The three custom interfaces and a program that uses them</summary>

```java id="tri"
    @FunctionalInterface
    interface TriFunction<A, B, C, R> {
        R apply(A a, B b, C c);
    }
```

```java id="price-rule"
    /** A pricing rule: a function with a name that means something. */
    @FunctionalInterface
    interface PriceRule {
        long apply(long cents);
    }

    static final PriceRule TEN_PERCENT_OFF = cents -> cents * 90 / 100;
    static final PriceRule ROUND_DOWN = cents -> cents / 100 * 100;
```

```java id="io-use"
        IOFunction<Path, String> read = Files::readString;
        List<Integer> sizes = List.of(file).stream()
                .map(read.unchecked())
                .map(String::length)
                .toList();
```

```text id="custom-out" output-of="custominterfaces"
100
[16]
4400
```

The program clamps 150 into the range from 0 to 100 with a `TriFunction`, reads a temporary file holding `"three words here"` (16 characters) through `read.unchecked()`, and applies both price rules to 4999 cents.

</details>

The program in the box defines two price rules, `TEN_PERCENT_OFF` and `ROUND_DOWN`, and applies them one after the other to 4999 cents. Ten percent off 4999 cents is $4999 \times 90 / 100 = 4499$ cents in integer arithmetic, and rounding down to whole hundreds gives 4400, the last line the program prints.

When you do define an interface, follow the JDK's conventions. Annotate it with `@FunctionalInterface`, put the type parameters on the interface, name the method after what it does (`apply`, `test`, or a domain verb such as `isValid`), and add default methods for composition when they make sense.

## Adapting between interfaces {#adapting}

Functional interfaces are **nominal**: two interfaces with the same shape are still different types, and Java never converts one into the other automatically. A `Function<String, Boolean>` is not a `Predicate<String>`, although both take a string and answer yes or no. Assigning one to the other is a compile-time error, and the same holds between `IntUnaryOperator` and `Function<Integer, Integer>`.

<details><summary>Same shape, different types: the compiler's message</summary>

```java id="no-conversion"
    Function<String, Boolean> isLong = s -> s.length() > 4;
    Predicate<String> predicate = isLong;     // same shape, other type
```

```text id="no-conversion-err" output-of="noconversion"
NoConversion.java:11: error: incompatible types: Function<String,Boolean> cannot be converted to Predicate<String>
    Predicate<String> predicate = isLong;     // same shape, other type
                                  ^
```

</details>

The adapter is always the same one-liner: a method reference to the existing object's method, which the compiler then types against the new interface. To turn the function `isLong` into a predicate, write `isLong::apply` where the `Predicate` is expected; if that predicate is called `asPredicate`, `asPredicate::test` turns it back into a function. The same trick converts between boxed and primitive versions, because the reference boxes or unboxes as needed: `square::applyAsInt` makes a `Function<Integer, Integer>` out of an `IntUnaryOperator`. It also turns a `Function<String, String>` into a `UnaryOperator<String>`, which is the repair for the error in the previous section.

For tasks, a `Supplier<String>` becomes a `Callable<String>` the same way. In the other direction, from a `Runnable` to a `Callable`, a method reference cannot help, because `run` returns nothing and `call` must return something. The JDK provides `Executors.callable(task)` for that case; the `Callable` it returns runs the task and returns `null`.

<details><summary>The adapters in one program</summary>

```java id="adapters"
        Function<String, Boolean> isLong = s -> s.length() > 4;
        Predicate<String> asPredicate = isLong::apply;
        Function<String, Boolean> backAgain = asPredicate::test;
        IntUnaryOperator square = x -> x * x;
        Function<Integer, Integer> boxed = square::applyAsInt;
        IntUnaryOperator unboxed = boxed::apply;
        Function<String, String> trim = String::strip;
        UnaryOperator<String> trimOp = trim::apply;
        Supplier<String> supplier = () -> "ready";
        Callable<String> callable = supplier::get;
        Runnable task = () -> System.out.println("ran");
        Callable<Object> taskAsCallable = Executors.callable(task);
```

```text id="adapters-out" output-of="adapters"
[gather] false
49 64 [x] ready
ran
null
```

The first line keeps the words longer than 4 letters from `"map"` and `"gather"` and tests `"fold"`; the second squares 7 through the boxed function and 8 through the unboxed one. The last two lines come from calling `taskAsCallable`: the task prints `ran`, and the call returns `null`.

</details>

Adapting from `Callable` to `Supplier` needs more than a reference, because `call` may throw a checked exception that `get` may not. The `unchecked()` adapter of `IOFunction` in the [previous section](#custom) shows the pattern: catch the exception inside a lambda and wrap it in an unchecked one.

> [!DEEPER] Going deeper
> `isLong::apply` is a [bound method reference](/java-method-references#bound-unbound): it creates a new object that holds `isLong` and forwards `test` to its `apply`. Adapting back and forth therefore stacks wrappers, each one call deep. That costs almost nothing once the JIT has inlined the calls, but the adapted object is never `==` to the original, and a `Function` adapted to a `Predicate` and back is a third object. Adapt once, at the boundary between two APIs, rather than repeatedly inside a loop. One more trap: if the adapted `Function<String, Boolean>` returns `null`, the predicate made by `isLong::apply` throws a `NullPointerException`, because the reference must unbox the result to a `boolean`. The last exercise of this chapter handles that case.

<Quiz id="q7" />

## Choosing the right interface {#choosing}

With 43 interfaces in `java.util.function` and a few more elsewhere, the choice for a given parameter or field can feel arbitrary. Three questions settle most cases: does the function take input, does it return a result, and is that result a `boolean` or of the input's own type?

![A decision tree. The first question is: takes input? If no, ask whether it returns a result: no gives Runnable, yes gives Supplier of R. If yes, ask whether it returns a result: no gives Consumer of T; yes leads to the question: a boolean? Yes gives Predicate of T. No leads to the question: same type as input? No gives Function of T and R, yes gives UnaryOperator of T.](figures/choosing.svg)

*Figure 3. Choosing an interface for one input. Two inputs lead to the Bi versions; primitives lead to the specializations.*

Then refine the answer. With two inputs, use the `Bi` version, and `BinaryOperator` when all three types agree. With a primitive input or result in performance-sensitive code, use the matching specialization. If the function must throw a checked exception, or the shape does not exist, define your own interface. Here are some worked choices, as they might appear in an order-processing system. `Order` and `Customer` are small data classes with the accessor methods `total()`, `member()` and `id()`.

<details><summary>Eight worked choices</summary>

```java id="choices"
    // "Does this order need approval?"            -> Predicate
    Predicate<Order> needsApproval = o -> o.total() > 1_000;

    // "The discount rate for a customer"          -> ToDoubleFunction
    ToDoubleFunction<Customer> discountRate =
            c -> c.member() ? 0.05 : 0.0;

    // "Normalize a customer name"                 -> UnaryOperator
    UnaryOperator<String> normalize = String::strip;

    // "Merge two partial totals"                  -> BinaryOperator
    BinaryOperator<Double> merge = Double::sum;

    // "Price an order at a date"                  -> BiFunction
    BiFunction<Order, LocalDate, Double> priceAt =
            (o, date) -> o.total();

    // "Notify someone that an order shipped"      -> Consumer
    Consumer<Order> notifyShipped =
            o -> System.out.println("shipped " + o.id());

    // "Record a status change: id and new status" -> BiConsumer
    BiConsumer<String, String> recordStatus =
            (id, status) -> System.out.println(id + " -> " + status);

    // "Fresh, empty working list for each import" -> Supplier
    Supplier<List<Order>> freshBatch = java.util.ArrayList::new;
```

</details>

Two of the choices are worth a second look. The discount rate is a `ToDoubleFunction` rather than a `Function<Customer, Double>`, because rates are numbers that will be multiplied immediately, and there is no reason to box them. The fresh batch is a `Supplier` even though it looks like a constant: each call must produce a new list, which is exactly what distinguishes a supplier from a value. A field holding one list would hand the same list to every import.

> [!DEEPER] Going deeper
> In mathematics a function is described by its domain, the set of inputs, and its codomain, the set of outputs: $f : A \to B$. `Function<A, B>` is exactly that type written in Java. The other families are special cases: a `Predicate<A>` is a function from $A$ to the booleans, a `Supplier<B>` is a function from nothing to $B$, and a `Consumer<A>` is a function from $A$ to nothing. A two-argument function $A \times B \to C$ can always be rewritten as a function that takes the first argument and returns another function waiting for the second, $A \to (B \to C)$; in Java, a `BiFunction<A, B, C>` becomes a `Function<A, Function<B, C>>`. This rewriting is called **currying**, after the logician Haskell Curry, and [Composing functions](/composing-functions) uses it. It is also why functional languages need nothing but one-argument functions, and why Java's 43 interfaces are a concession to performance and familiarity rather than a necessity.

## Default and static methods {#defaults-statics}

The single abstract method tells you how to implement an interface; its default and static methods tell you what you can do with an implementation. A small program that inspects the running JDK lists them for every interface in `java.util.function`, and only 17 of the 43 have any.

<details><summary>The default and static methods of java.util.function</summary>

```text id="defaults-out" output-of="defaultsmap"
BiConsumer
  default: andThen
BiFunction
  default: andThen
BiPredicate
  default: and, negate, or
BinaryOperator
  static:  maxBy, minBy
Consumer
  default: andThen
DoubleConsumer
  default: andThen
DoublePredicate
  default: and, negate, or
DoubleUnaryOperator
  default: andThen, compose
  static:  identity
Function
  default: andThen, compose
  static:  identity
IntConsumer
  default: andThen
IntPredicate
  default: and, negate, or
IntUnaryOperator
  default: andThen, compose
  static:  identity
LongConsumer
  default: andThen
LongPredicate
  default: and, negate, or
LongUnaryOperator
  default: andThen, compose
  static:  identity
Predicate
  default: and, negate, or
  static:  isEqual, not
UnaryOperator
  static:  identity
17 of 43 interfaces have default or static methods
```

</details>

Functions, unary operators, predicates and consumers carry **combinators**, default methods that build a new function out of existing ones: `andThen` and `compose` on functions, `and`, `or` and `negate` on predicates, and `andThen` on consumers. The static methods are factories: `identity`, `Predicate.not` (added in Java 11), `isEqual`, `minBy` and `maxBy`. Suppliers, the `To...` functions and the conversions between primitive types have none. There is nothing to feed a supplier's result into without another function, and composing a function with a primitive result would need a primitive-accepting function that the JDK leaves you to choose. `BiFunction` has `andThen` but no `compose`, because a function placed in front of it would have to produce two values. [Composing functions](/composing-functions) is about using these methods well.

## A validator designed from scratch {#validator-case-study}

Here is a functional interface designed from scratch in the style of the JDK's own. A small ledger program imports text files in which each line records a date, an account and an amount, such as `2026-01-05 Expenses:Food 124.50`, and every line must be checked before it is parsed. A useful validator reports every problem with a line at once instead of stopping at the first, so its single abstract method returns a list of messages, empty when the line is valid: `List<String> validate(String[] fields)`.

Static factories supply the building blocks, and each one returns a lambda. `ok()` accepts every line, `fieldCount(n)` checks the number of fields, and the general `field(index, name, test, problem)` takes a `Predicate<String>` for the actual check; `date` and `amount` are built from it. Two default methods combine validators. `and` runs both validators and collects all their messages. `then` runs the second validator only when the first found nothing, which matters when a later check makes no sense after an earlier failure: there is no point checking the third field of a line that has only two.

<details><summary>The interface, its factories and its combinators</summary>

```java id="line-validator"
/** Checks one ledger line; an empty list means the line is valid. */
@FunctionalInterface
public interface LineValidator {

    List<String> validate(String[] fields);

    static LineValidator ok() {
        return fields -> List.of();
    }

    static LineValidator fieldCount(int expected) {
        return fields -> fields.length == expected
                ? List.of()
                : List.of("expected " + expected + " fields, found "
                          + fields.length);
    }

    static LineValidator field(int index, String name,
                               Predicate<String> test,
                               String problem) {
        return fields -> index < fields.length
                && !test.test(fields[index])
                ? List.of(name + " " + problem + ": " + fields[index])
                : List.of();
    }

    static LineValidator date(int index) {
        return field(index, "date", LineValidator::isDate,
                     "is not an ISO date");
    }

    static LineValidator amount(int index) {
        return field(index, "amount",
                     s -> s.matches("-?\\d+(\\.\\d{1,2})?"),
                     "is not an amount");
    }

    default LineValidator and(LineValidator other) {
        return fields -> {
            List<String> errors = new ArrayList<>(validate(fields));
            errors.addAll(other.validate(fields));
            return List.copyOf(errors);
        };
    }

    /** Runs the next validator only if this one found no errors. */
    default LineValidator then(LineValidator next) {
        return fields -> {
            List<String> errors = validate(fields);
            return errors.isEmpty() ? next.validate(fields) : errors;
        };
    }
```

</details>

The rules for a ledger line then read like a specification: first exactly three fields, then a date, an account name that starts with a capital letter, and an amount with at most two decimals. The program checks five lines, two of them good and three with mistakes.

<details><summary>The rules, the check and its output</summary>

```java id="ledger-rules"
    static final LineValidator LEDGER_LINE = fieldCount(3).then(
            date(0)
                    .and(field(1, "account",
                               s -> s.matches("[A-Z]\\w*(:[A-Z]\\w*)*"),
                               "is not an account name"))
                    .and(amount(2)));
```

```java id="ledger-check"
        for (int i = 0; i < lines.size(); i++) {
            String[] fields = lines.get(i).strip().split("\\s+");
            List<String> errors = LEDGER_LINE.validate(fields);
            System.out.println("line " + (i + 1) + ": "
                    + (errors.isEmpty() ? "ok" : "rejected"));
            errors.forEach(e -> System.out.println("    " + e));
        }
```

```text id="ledger-out" output-of="importcheck"
line 1: ok
line 2: rejected
    date is not an ISO date: 2026-13-05
line 3: rejected
    account is not an account name: expenses:food
    amount is not an amount: 1,50
line 4: rejected
    expected 3 fields, found 2
line 5: ok
```

</details>

The third line of input shows why collecting messages matters: its account and its amount are both wrong, and the user learns about both at once. The fourth line shows `then` at work. Its field count is wrong, so the field checks are skipped and a single message is reported. The design also obeys a small law: `ok()` is a neutral element for `and`, so `v.and(ok())` reports exactly what `v` reports, just as `Function.identity()` changes nothing when it is chained with `andThen`. Laws like this are what [property-based tests](/testing-functional-java#jqwik) check, and [Errors as values](/errors-as-values#validation) returns to the problem with a `Validation` type that collects errors for any computation.

## Exercises {#exercises}

**Problem 1.** Write a functional interface `Calculator` with the method `int calculate(int a, int b)`, and implement it with lambdas for addition, subtraction and multiplication. Which standard interface has the same shape, and how do you turn an object of that interface into a `Calculator`?

> [!SOLUTION] Show solution
>
> 1. The interface has one abstract method, so it is functional; annotate it with `@FunctionalInterface`.
> 2. The three lambdas are `(a, b) -> a + b`, `(a, b) -> a - b` and `(a, b) -> a * b`. With 12 and 4 they give 16, 8 and 48.
> 3. Two `int` arguments and an `int` result is the shape of `IntBinaryOperator`, whose method is `applyAsInt`. Because interfaces are nominal, an `IntBinaryOperator` named `times` is adapted with the method reference `times::applyAsInt`.
>
> <details><summary>Full program</summary>
>
> ```java title="CalculatorDemo.java"
> import java.util.function.IntBinaryOperator;
>
> public class CalculatorDemo {
>     @FunctionalInterface
>     interface Calculator {
>         int calculate(int a, int b);
>     }
>
>     public static void main(String[] args) {
>         Calculator add = (a, b) -> a + b;
>         Calculator subtract = (a, b) -> a - b;
>         Calculator multiply = (a, b) -> a * b;
>         System.out.println(add.calculate(12, 4) + " " + subtract.calculate(12, 4)
>                 + " " + multiply.calculate(12, 4));
>
>         IntBinaryOperator times = (a, b) -> a * b;   // the JDK's interface for this shape
>         Calculator adapted = times::applyAsInt;      // adapting takes one method reference
>         System.out.println(times.applyAsInt(12, 4) + " " + adapted.calculate(12, 4));
>     }
> }
> ```
>
> ```text output-of="CalculatorDemo.java"
> 16 8 48
> 48 48
> ```
>
> </details>

**Problem 2.** Choose an interface, and write the lambda, for each of these: reverse a string; test whether an `int` is prime; print a list of integers.

> [!SOLUTION] Show solution
>
> 1. Reversing takes a `String` and returns a `String`, so the best fit is `UnaryOperator<String>`. A `Function<String, String>` also works, but the operator says that the type does not change.
> 2. A test on an `int` is an `IntPredicate`. `Predicate<Integer>` would box every number. The test rejects numbers below 2 and tries divisors $d$ while $d \times d \le n$: 13 has no divisor up to 3, while 15 is divisible by 3.
> 3. Printing returns nothing, so the list printer is a `Consumer<List<Integer>>`.
>
> <details><summary>Full program</summary>
>
> ```java title="PickInterfaces.java"
> import java.util.List;
> import java.util.function.Consumer;
> import java.util.function.IntPredicate;
> import java.util.function.UnaryOperator;
>
> public class PickInterfaces {
>     public static void main(String[] args) {
>         UnaryOperator<String> reverse = s -> new StringBuilder(s).reverse().toString();
>         IntPredicate isPrime = n -> {
>             if (n < 2) {
>                 return false;
>             }
>             for (int d = 2; d * d <= n; d++) {
>                 if (n % d == 0) {
>                     return false;
>                 }
>             }
>             return true;
>         };
>         Consumer<List<Integer>> printAll = list -> System.out.println("numbers: " + list);
>
>         System.out.println(reverse.apply("hello"));
>         System.out.println(isPrime.test(1) + " " + isPrime.test(13) + " " + isPrime.test(15));
>         printAll.accept(List.of(2, 3, 5, 7));
>     }
> }
> ```
>
> ```text output-of="PickInterfaces.java"
> olleh
> false true false
> numbers: [2, 3, 5, 7]
> ```
>
> </details>

**Problem 3.** Define an interface `IntTriPredicate` for a test on three `int` values, and use it to express "these three lengths form a triangle". Try the sides 3, 4, 5, then 1, 2, 3, then 2, 2, 3.

> [!SOLUTION] Show solution
>
> 1. The JDK has no three-argument interface, so this is the first reason for a custom one. Its method is `boolean test(int a, int b, int c)`, with primitive parameters to avoid boxing.
> 2. Three positive lengths form a triangle when each one is shorter than the sum of the other two.
> 3. For 3, 4, 5 every check holds. For 1, 2, 3 the sum $1 + 2 = 3$ is not greater than 3, so the three sides lie on a line and the answer is `false`. For 2, 2, 3 the sum $2 + 2 = 4$ is greater than 3, and the other checks hold too.
>
> <details><summary>Full program</summary>
>
> ```java title="Triangle.java"
> public class Triangle {
>     @FunctionalInterface
>     interface IntTriPredicate {
>         boolean test(int a, int b, int c);
>     }
>
>     public static void main(String[] args) {
>         IntTriPredicate isTriangle = (a, b, c) ->
>                 a > 0 && b > 0 && c > 0 && a + b > c && a + c > b && b + c > a;
>         System.out.println(isTriangle.test(3, 4, 5) + " " + isTriangle.test(1, 2, 3)
>                 + " " + isTriangle.test(2, 2, 3));
>     }
> }
> ```
>
> ```text output-of="Triangle.java"
> true false true
> ```
>
> </details>

**Problem 4.** A `Function<String, Boolean>` answers `TRUE` for `"yes"`, `FALSE` for `"no"` and `null` for anything else. Write a method `asPredicate` that adapts it to a `Predicate<String>` and treats `null` as `false`. What happens if you adapt it with a plain method reference instead and test `"maybe"`?

> [!SOLUTION] Show solution
>
> 1. The method returns the lambda `s -> Boolean.TRUE.equals(f.apply(s))`. `Boolean.TRUE.equals(x)` is `true` only when `x` is `TRUE`, so `FALSE` and `null` both give `false`, and nothing is unboxed.
> 2. The plain adapter `answer::apply` must unbox the `Boolean` it gets to the `boolean` that `test` returns. For `"maybe"` the result is `null`, and unboxing `null` throws a `NullPointerException`.
>
> <details><summary>Full program</summary>
>
> ```java title="AsPredicate.java"
> import java.util.function.Function;
> import java.util.function.Predicate;
>
> public class AsPredicate {
>     static Predicate<String> asPredicate(Function<String, Boolean> f) {
>         return s -> Boolean.TRUE.equals(f.apply(s));   // null counts as false
>     }
>
>     public static void main(String[] args) {
>         Function<String, Boolean> answer = s -> s.equals("yes") ? Boolean.TRUE
>                 : s.equals("no") ? Boolean.FALSE : null;   // null: no answer
>         Predicate<String> safe = asPredicate(answer);
>         Predicate<String> direct = answer::apply;
>         System.out.println(safe.test("yes") + " " + safe.test("no") + " " + safe.test("maybe"));
>         try {
>             direct.test("maybe");
>         } catch (NullPointerException e) {
>             System.out.println("direct adapter: NullPointerException");
>         }
>     }
> }
> ```
>
> ```text output-of="AsPredicate.java"
> true false false
> direct adapter: NullPointerException
> ```
>
> </details>

Many of the adapters in this chapter were method references such as `isLong::apply` and `Files::readString`. [Method references](/java-method-references) sorts them into their four kinds and shows when the object before the `::` is evaluated, which is the next detail that trips people up.
