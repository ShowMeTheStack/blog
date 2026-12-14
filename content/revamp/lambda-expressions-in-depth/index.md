---
title: "Lambda Expressions in Depth: Scope, Overloads, Recursion and Deferred Execution"
slug: "lambda-expressions-in-depth"
date: "2026-12-14"
updated: "2026-12-14"
description: "The rules that decide what a lambda means inside real code: var and unnamed parameters, this and scope, void compatibility, overloaded methods, recursion and the cases that still need an anonymous class. Then how to use lambdas well, from deferred execution and API design to stack traces and a command interpreter built from a map of lambdas."
tags: [java, lambda-expressions, overload-resolution, anonymous-classes, deferred-execution, api-design, functional-programming]
series: "Java"
series_order: 20
teaches: [lambda-this-and-scope, void-and-value-compatibility, lambda-overload-resolution, recursive-lambdas, deferred-execution, var-and-unnamed-lambda-parameters, debugging-lambdas, lambda-api-design]
mentions: [lambda-expressions, target-typing, closures, anonymous-classes, anonymous-class-vs-lambda, effectively-final-capture, functional-interface, method-references, checked-exceptions-in-lambdas, lambdas-in-stack-traces, default-methods]
prerequisites: [lambda-expressions, lambda-syntax, target-typing, closures, anonymous-classes]
merged_from: []
---

[Why Java turned functional](/introduction-to-functional-programming-in-java) introduced lambda expressions: their syntax, target typing, and the capture of effectively final variables. This chapter looks at the rules that decide what a lambda means once it sits inside real code. It covers the two newer forms of lambda parameters, what `this` and names mean inside a lambda body, when a body may return a value, how the compiler chooses between overloaded methods that take lambdas, recursion, and the cases where an anonymous class is still the right tool.

The second half is about using lambdas well: deferred execution, the places where the JDK accepts lambdas, designing your own methods that take them, reading stack traces, the common idioms, and a small command interpreter built from a map of lambdas.

**Prerequisites:** [lambda syntax, target typing and capture](/introduction-to-functional-programming-in-java), and [anonymous classes](/packages-nested-classes-and-access-control-in-java#local-anonymous). A few listings declare generic methods such as `static <T> T retry(...)`. Read `T` as "any type, chosen by the caller"; [Generics](/generics-in-java#generic-classes) explains the notation properly.

## `var` and unnamed parameters {#var-unnamed}

Since Java 10, `var` declares a local variable whose type the compiler infers ([local type inference with var](/var-type-inference)). The parameters of a lambda such as `(a, b) -> a + b` were inferred from the start, so for them `var` adds no inference at all. It exists for modifiers, above all annotations. An implicitly typed parameter is a bare name, and the grammar gives it no place for an annotation or for `final`. Since Java 11 you may write `var` there, which keeps the type inferred and gives modifiers somewhere to go. With an annotation `@Positive` that may be placed on parameters, a `BinaryOperator<Integer>` can be written with the parameter list `(@Positive var a, @Positive var b)` and the body `a + b`. Applied to 20 and 22, it returns 42.

Use `var` in a lambda only when you need such a modifier; otherwise leave it out. A lambda's parameters come in three forms: all implicit `(a, b)`, all explicit `(Integer a, Integer b)`, or all `var` `(var a, var b)`. The forms cannot be mixed, so `(var a, b) -> a + b` is rejected with "invalid lambda parameter declaration". Two smaller rules follow from the grammar: a `var` parameter needs parentheses even when it is the only one, and it may carry the modifier `final`, as in `(final var a, var b)`.

A functional interface often passes more arguments than a particular lambda needs. `Map.replaceAll` hands its function the key and the value, and you may care only about the value. Since Java 22 an unused parameter can be named `_`, the **unnamed variable**. It states that the value is ignored on purpose, and tools stop warning about an unused name. The same works for an exception parameter and for other variables that must be declared but are never read (local variables, loop and try-with-resources variables, catch parameters and lambda parameters; method parameters and fields cannot be unnamed):

```java id="unnamed"
        stock.replaceAll((_, count) -> count + 10);   // key unused

        BiFunction<String, Integer, String> label =
                (name, _) -> name.toUpperCase();         // value unused

        int parsed;
        try {
            parsed = Integer.parseInt("forty-two");
        } catch (NumberFormatException _) {             // not needed
            parsed = -1;
        }
```

The map `stock` starts as `{ink=0, paper=500, pens=12}`, sorted by key. After `replaceAll` every count has grown by 10, so the program prints `{ink=10, paper=510, pens=22}`, followed by `INK` from the label function and -1 from the failed parse. The underscore declares nothing you can use: `_` cannot be read, and one lambda may use it for several parameters, as in `(_, _) -> 0`. Unnamed patterns, the same idea inside `switch`, are covered in [record and unnamed patterns](/record-and-unnamed-patterns).

<details><summary>The annotation example, the mixed form, and the outputs</summary>

```java id="varparams"
    @Target(ElementType.PARAMETER)
    @interface Positive {}

    static final BinaryOperator<Integer> ADD =
            (@Positive var a, @Positive var b) -> a + b;
```

```text id="varparams-out" output-of="varparams"
42
```

```java id="mixedvar"
    BinaryOperator<Integer> add = (var a, b) -> a + b;   // all or none
```

```text id="mixedvar-err" output-of="mixedvar"
MixedVar.java:9: error: invalid lambda parameter declaration
    BinaryOperator<Integer> add = (var a, b) -> a + b;   // all or none
                                  ^
  (cannot mix 'var' and implicitly-typed parameters)
```

```text id="unnamed-out" output-of="unnamed"
{ink=10, paper=510, pens=22} INK -1
```

</details>

> [!DEEPER] Going deeper
> The underscore has a history. Java 8 accepted `_` as an ordinary identifier with a warning, except as a lambda parameter name, which it already rejected. Java 9 made it a reserved word that could not name anything, and Java 21 brought it back as a preview feature with the new meaning "unnamed". The feature became final in Java 22. Old code that used `_` as a variable name therefore stopped compiling in Java 9, which is why the meaning could be reused safely.

<Quiz id="q1" />

## `this`, scope and shadowing {#this-and-scope}

An anonymous class creates a new object and opens a new scope, so inside its body `this` refers to the anonymous object. A lambda creates neither a new scope nor a `this` of its own. Its body belongs to the scope of the surrounding method, so `this` means exactly what it means on the line before the lambda (Figure 1). The class below overrides `toString` so that the two objects can be told apart:

```java id="this"
    void show() {
        Runnable anonymous = new Runnable() {
            @Override
            public void run() {
                System.out.println("anonymous: " + this);
            }

            @Override
            public String toString() {
                return "the anonymous Runnable";
            }
        };
        Runnable lambda =
                () -> System.out.println("lambda:    " + this);

        anonymous.run();
        lambda.run();
    }
```

The anonymous class prints `the anonymous Runnable`, its own `toString`. The lambda prints `ThisAndScope(outer)`, the `toString` of the enclosing object on which `show` was called. Inside a static method there is no enclosing object, so a lambda that mentions `this` there does not compile, just as `this` would not compile on any other line of that method.

![Two panels, one above the other. Top: the method show() drawn as a box whose this arrow points to the ThisAndScope object. Inside it, the anonymous Runnable is a nested box with a class body of its own, and its separate this arrow points to the anonymous Runnable object. Bottom: the same method box, with the lambda drawn as a dashed region inside it and no scope of its own; its this is the method's this and points to the ThisAndScope object.](figures/scope.svg)

*Figure 1. An anonymous class opens its own scope with its own `this`. A lambda body lives in the scope of the enclosing method and shares its `this`.*

Sharing the scope has a second consequence. A lambda parameter or a local variable inside the body may not reuse the name of a local variable that is already in scope. After `int x = 10;`, the declaration `IntUnaryOperator twice = x -> x * 2` fails with "variable x is already defined in method shadow()". An anonymous class could declare its own `x` and hide the outer one, but a lambda cannot. Fields are different: a lambda parameter may have the same name as a field, exactly as a method parameter may. The restriction helps the reader, because code in which `x` means two things a line apart is hard to follow.

<details><summary>The output, and the shadowing attempt with the compiler's message</summary>

```text id="this-out" output-of="this"
anonymous: the anonymous Runnable
lambda:    ThisAndScope(outer)
```

```java id="shadow"
        int x = 10;
        IntUnaryOperator twice = x -> x * 2;    // x is already in scope
```

```text id="shadow-err" output-of="shadowing"
Shadowing.java:11: error: variable x is already defined in method shadow()
        IntUnaryOperator twice = x -> x * 2;    // x is already in scope
                                 ^
```

</details>

> [!DEEPER] Going deeper
> Name lookup inside an anonymous class has a trap that lambdas avoid. The body of an anonymous class is a class body, so an unqualified name is first looked up among the members of the class itself and the members it inherits. A call to `toString()` inside the anonymous `Runnable` above calls the anonymous object's method, and if the class did not override it, the one inherited from `Object`, never the enclosing object's. To reach the outer object from inside, write `ThisAndScope.this`. In a lambda no such lookup happens, because the body is not a class body.

<Quiz id="q2" />

## Void and value compatibility {#void-compatibility}

The method of a functional interface either returns a value or is `void`. A lambda must fit one of the two, and some lambdas fit both. The rules depend on the kind of body.

An **expression body** fits a method that returns a value when the expression's type is compatible with the return type. It fits a `void` method only if the expression could also stand alone as a statement: a method call, an assignment, an increment or decrement, or a `new` expression. The value, if there is one, is then discarded. So the single lambda `s -> log.add(s)` can be a `Consumer<String>`, whose `accept` returns nothing, and also a `Predicate<String>`, whose `test` returns a `boolean`. `List.add` returns a `boolean`: as a `Consumer` the result is thrown away, and as a `Predicate` it is the answer. In the example program the consumer records `"first"`, the predicate records `"second"` and returns its result, and the program prints `true [first, second]`.

A literal such as `42` or `"x"` is not a statement, so `Runnable r = () -> "x"` does not compile.

A **block body** is void-compatible when no `return` statement in it carries a value. It is value-compatible when it cannot finish by falling off its end and every `return` carries a value. A block that cannot finish normally and contains no `return` at all, such as `{ throw new Exception(); }`, is both, and that fact matters for overloads in the next section.

| Body | Fits a `void` method | Fits a method that returns a value |
|---|---|---|
| `s -> log.add(s)` (a method call) | yes, the result is discarded | yes, if the result type fits |
| `() -> "x"` (not a statement) | no | yes |
| `() -> {}` | yes | no, it returns nothing |
| `() -> { return "x"; }` | no | yes |
| `() -> { throw new Exception(); }` | yes | yes |

<details><summary>The listing and its output</summary>

```java id="void-both"
        Consumer<String> record = s -> log.add(s);   // result discarded
        Predicate<String> fresh = s -> log.add(s);   // result used
```

```text id="void-out" output-of="void-both"
true [first, second]
```

</details>

<Quiz id="q3" />

## Lambdas and overloaded methods {#overloads}

A lambda takes its type from its target, and an overloaded method offers several targets, so the compiler must choose. It considers only the overloads whose functional interface has the right number of parameters and a body of the right kind for its return (this first step looks only at the form of the body, not at types). `ExecutorService.submit`, which hands a task to a pool of threads ([executors](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#executors)), is overloaded for `Runnable`, whose `run` returns nothing, and `Callable`, whose `call` returns a result. The lambda decides which one is called:

```java id="submit"
            Future<?> ran = pool.submit(() -> System.out.println("hi"));
            Future<String> called = pool.submit(() -> "a value");
            Future<Object> failing = pool.submit(() -> {
                throw new Exception("checked exceptions are fine here");
            });
```

The first lambda's body is a method call returning `void`, so it fits only `Runnable`. Strictly, the shape step keeps `Callable` too, because any expression might produce a value. `Callable` drops out only when the body is type-checked, which happens because a lambda with no parameters is explicitly typed. With the `process` overloads below, the implicitly typed `process(s -> System.out.println(s))` is ambiguous for this reason. The second `submit` lambda returns a value and is not a statement, so it fits only `Callable`. The third body only throws, so by the table above it fits both. When both overloads remain, the compiler prefers the one whose method returns a value, here `Callable`. That choice is also the only one that compiles, because `Callable.call` is declared `throws Exception` and `Runnable.run` declares no checked exceptions. The program prints `hi`, then `a value`, then `failed: checked exceptions are fine here`, the message of the exception that `call` threw.

The preference for the value-returning overload has a condition: the lambda must be **explicitly typed**, meaning its parameter types are written out. A lambda with no parameters counts as explicitly typed, which is why the `submit` calls work. With the two overloads below, the explicitly typed call `process((String s) -> s.length())` in `main` chooses the `Function`:

```java id="explicit"
    static void process(Function<String, Integer> f) {
        System.out.println("Function chosen");
    }

    static void process(Consumer<String> c) {
        System.out.println("Consumer chosen");
    }
```

The program prints `Function chosen`. The same call written as `process(s -> s.length())` does not compile: "reference to process is ambiguous". The body `s.length()` is a method call, so it fits both `Function` and `Consumer`, and for an implicitly typed lambda the compiler never applies the preference for a returned value. It cannot check the body before choosing, because the type of `s` would come from the overload it is trying to choose.

When two overloads are equally good, the call is ambiguous even with an explicitly typed lambda. `Supplier<String>` and `Callable<String>` have the same shape, no parameters and a `String` result, so with `run(Supplier<String>)` and `run(Callable<String>)` the call `run(() -> "which one?")` is rejected with "reference to run is ambiguous". The caller can resolve it with a cast, `run((Supplier<String>) () -> "...")`. The better fix is in the API: do not overload a method on functional interfaces of the same shape, and give the methods different names instead.

![A flow of three steps. Step 1, shape: keep only the overloads whose interface has the right number of parameters and a body of the right kind: every expression may return a value, only statement expressions and void-compatible blocks fit void, so a block with no value removes value-returning targets and a non-statement expression removes void targets. Step 2, explicitly typed lambda: check the body against each remaining target's parameter types and drop those it does not fit; implicitly typed lambdas skip this step. Step 3, most specific: for an explicitly typed lambda prefer the target that returns a value over one that returns void; if two remain with the same shape, the call is ambiguous. On the right, the three submit calls are traced: the void call ends at Runnable in step 2, the value call at Callable, the throwing call keeps both and step 3 picks Callable.](figures/overloads.svg)

*Figure 2. How the compiler chooses an overload for a lambda argument, traced for the three `submit` calls.*

<details><summary>The outputs, and the compiler's messages for the two ambiguous calls</summary>

```text id="submit-out" output-of="overloads"
hi
a value
failed: checked exceptions are fine here
```

```text id="explicit-out" output-of="explicit-types"
Function chosen
```

```java id="implicit"
        process(s -> s.length());            // implicitly typed
```

```text id="implicit-err" output-of="implicit-ambiguous"
ImplicitAmbiguous.java:14: error: reference to process is ambiguous
        process(s -> s.length());            // implicitly typed
        ^
  both method process(Function<String,Integer>) in ImplicitAmbiguous and method process(Consumer<String>) in ImplicitAmbiguous match
```

```java id="ambiguous"
    static void run(Supplier<String> s) { }
    static void run(Callable<String> c) { }

    static void caller() {
        run(() -> "which one?");
    }
```

```text id="ambiguous-err" output-of="ambiguous"
Ambiguous.java:14: error: reference to run is ambiguous
        run(() -> "which one?");
        ^
  both method run(Supplier<String>) in Ambiguous and method run(Callable<String>) in Ambiguous match
```

</details>

**Problem.** With the same two `process` overloads, which of these calls compile, and which overload does each choose? First `process(s -> { s.length(); })`, then `process((String s) -> s.isEmpty())`, then `process(String::length)`. The last argument is a method reference, a short way of writing `s -> s.length()` that [method references](/java-method-references#four-kinds) explains.

> [!SOLUTION] Show solution
>
> 1. `s -> { s.length(); }` is a block that returns nothing. It is void-compatible and not value-compatible, so step 1 removes `Function` and only `Consumer` remains. The call compiles and prints `Consumer chosen`.
> 2. `(String s) -> s.isEmpty()` is explicitly typed, so its body is checked against each target. It returns a `boolean`, which does not fit the `Integer` result of `Function`, but a method call fits the `void` method of `Consumer`. The call prints `Consumer chosen`.
> 3. `String::length` names exactly one method, which returns an `int`. A reference like this gets the same treatment as an explicitly typed lambda: both targets fit, and the one that returns a value wins. The call prints `Function chosen`.
> 4. All three calls compile. Compare the third with `process(s -> s.length())`, which does the same work and is ambiguous.
>
> <details><summary>Full program</summary>
>
> ```java title="WhichOverload.java"
> import java.util.function.Consumer;
> import java.util.function.Function;
>
> public class WhichOverload {
>     static void process(Function<String, Integer> f) {
>         System.out.println("Function chosen");
>     }
>
>     static void process(Consumer<String> c) {
>         System.out.println("Consumer chosen");
>     }
>
>     public static void main(String[] args) {
>         process(s -> { s.length(); });       // block without a value
>         process((String s) -> s.isEmpty());  // typed, returns boolean
>         process(String::length);             // method reference
>     }
> }
> ```
>
> ```text id="which-out" output-of="WhichOverload"
> Consumer chosen
> Consumer chosen
> Function chosen
> ```
>
> </details>

> [!DEEPER] Going deeper
> The Java Language Specification describes these steps precisely. First, an overload is *potentially applicable* only if the lambda is *potentially compatible* with its interface: the same number of parameters, and a body of the right kind (a statement expression or void-compatible block for a `void` method, an expression or value-compatible block otherwise). Second, an implicitly typed lambda is *not pertinent to applicability*: the compiler decides which overloads apply without looking at its body, which is why both `process` overloads apply to `s -> s.length()`. Third, among applicable methods the compiler picks the *most specific*. For a functional interface argument, one interface is more specific than another for an explicitly typed lambda (or an exact method reference, one that names a single method) when, among other conditions, the other's method returns `void` or its return type is a supertype. With `Supplier<String>` and `Callable<String>` each is more specific than the other, so neither is strictly more specific and the call is ambiguous.

<Quiz id="q4" />

## Recursive lambdas {#recursion}

A lambda has no name, so it cannot call itself directly. The natural workaround is to store it in a field and call the field from inside the body. Written with the field's plain name, as `FACTORIAL.applyAsInt(n - 1)`, this is rejected. The listing below qualifies the name with the class and compiles:

```java id="recursion"
    static final IntUnaryOperator FACTORIAL =
            n -> n <= 1 ? 1 : n * Recursion.FACTORIAL.applyAsInt(n - 1);
    static int factorial(int n) {
        return n <= 1 ? 1 : n * factorial(n - 1);
    }

    static final IntUnaryOperator FACTORIAL2 = Recursion::factorial;
```

The plain-name version fails with "self-reference in initializer": Java does not allow a field's initializer to read the field by its simple name, because the field is not yet set. The listing qualifies the name with the class, `Recursion.FACTORIAL`, which the rule does not cover. The program is then correct, because the lambda's body does not run during initialization. By the time anyone calls `FACTORIAL`, the field holds the lambda. Applied to the numbers 1 to 6, it gives `[1, 2, 6, 24, 120, 720]`.

It works, but it is a trick. A local variable cannot use it at all: inside a method, a local `factorial` whose lambda calls `factorial.applyAsInt(n - 1)` is rejected with "variable factorial might not have been initialized", and there is no qualified name to fall back on. A recursive function has a natural home, which is a method. The second half of the listing writes `factorial` as an ordinary static method, and the method reference `Recursion::factorial` turns it into an `IntUnaryOperator` value when one is needed. `FACTORIAL2.applyAsInt(10)` prints 3628800.

Recursion in Java is limited by the stack, with or without lambdas. [Recursion, folds and trampolines](/recursion-folds-and-trampolines) shows how to live with that limit.

<details><summary>The compiler's messages, and the output</summary>

```java id="selfref"
    static final IntUnaryOperator FACTORIAL =
            n -> n <= 1 ? 1 : n * FACTORIAL.applyAsInt(n - 1);
```

```text id="selfref-err" output-of="self-reference"
SelfReference.java:10: error: self-reference in initializer
            n -> n <= 1 ? 1 : n * FACTORIAL.applyAsInt(n - 1);
                                  ^
```

```java title="LocalSelf.java"
import java.util.function.IntUnaryOperator;

public class LocalSelf {
    public static void main(String[] args) {
        IntUnaryOperator factorial =
                n -> n <= 1 ? 1 : n * factorial.applyAsInt(n - 1);
        System.out.println(factorial.applyAsInt(5));
    }
}
```

```text id="localself-err" output-of="local_self_errors"
LocalSelf.java:6: error: variable factorial might not have been initialized
                n -> n <= 1 ? 1 : n * factorial.applyAsInt(n - 1);
                                      ^
1 error
```

```text id="recursion-out" output-of="recursion"
[1, 2, 6, 24, 120, 720]
3628800
```

</details>

> [!DEEPER] Going deeper
> Recursion is possible without any name at all. Take an interface `F` whose single method takes an `F` and returns an `F`. The lambda `f -> f` is the identity function, and `f -> f.apply(f)` applies its argument to itself. Self-application of the identity returns the identity. Self-application of self-application calls itself forever, and in Java it ends in a `StackOverflowError`. In the lambda calculus this endless term is called $\Omega$, and the same self-application is the seed of the Y combinator, which builds recursion out of anonymous functions only.
>
> <details><summary>Full program</summary>
>
> ```java title="SelfApply.java"
> public class SelfApply {
>     interface F {
>         F apply(F f);
>     }
>
>     public static void main(String[] args) {
>         F identity = f -> f;
>         F selfApply = f -> f.apply(f);
>         System.out.println(selfApply.apply(identity) == identity);
>         try {
>             selfApply.apply(selfApply);
>         } catch (StackOverflowError e) {
>             System.out.println("StackOverflowError");
>         }
>     }
> }
> ```
>
> ```text id="selfapply-out" output-of="SelfApply"
> true
> StackOverflowError
> ```
>
> </details>

<Quiz id="q5" />

## When you still need an anonymous class {#still-anonymous}

Lambdas replace anonymous classes in most code, but three situations still call for a class.

The first is **more than one method, or state kept between calls**. A lambda implements exactly one abstract method and has no fields of its own. An `Iterator` needs two methods, `hasNext` and `next`, and a position that survives from one call to the next, so the program's `countdown(3)` is an anonymous class with a field `next` that starts at 3 and yields 3, 2 and 1.

The second is **an abstract class as the target**. A lambda's target must be an interface. Some older APIs take abstract classes, such as `java.util.TimerTask`, and `TimerTask task = () -> ...` is rejected with "TimerTask is not a functional interface".

The third is **code that refers to itself**. Inside a lambda, `this` is the enclosing object, so a lambda has no reference to itself. The field trick of [recursive lambdas](#recursion) can supply one, but it is awkward. A listener that removes itself after the first event is cleaner with its own `this`:

```java id="oneshot"
    static final List<Consumer<String>> listeners = new ArrayList<>();

    static void addOneShotListener() {
        listeners.add(new Consumer<>() {
            @Override
            public void accept(String event) {
                System.out.println("once: " + event);
                listeners.remove(this);           // needs its own this
            }
        });
    }
```

With the events `start` and `stop`, the listener prints `once: start`, removes itself, and is not there for `stop`, so 0 listeners are left. Note the diamond in `new Consumer<>()`: since Java 9 the type argument of an anonymous class can be inferred, as it can for ordinary constructors.

The differences between the two tools are a common interview question:

| | Anonymous class | Lambda |
|---|---|---|
| `this` | the anonymous object | the enclosing object |
| Scope | a new scope; may redeclare outer locals | the enclosing scope; may not |
| Target | any interface or non-final class, even abstract | a functional interface only |
| Methods and fields | any number | one method, no fields |
| Compiled to | its own `.class` file | a private method, linked at run time |
| A new object per evaluation | always | not necessarily |

The last two rows are about the implementation, which [Lambdas under the hood](/lambdas-under-the-hood) shows with the bytecode.

<details><summary>The iterator, the rejected TimerTask, and the output</summary>

```java id="countdown"
    static Iterator<Integer> countdown(int from) {
        return new Iterator<>() {            // two methods and state
            private int next = from;

            @Override
            public boolean hasNext() {
                return next > 0;
            }

            @Override
            public Integer next() {
                if (next <= 0) {
                    throw new NoSuchElementException();
                }
                return next--;
            }
        };
    }
```

```java id="abstract"
    TimerTask task = () -> System.out.println("tick"); // a class
```

```text id="abstract-err" output-of="abstract-target"
AbstractTarget.java:9: error: incompatible types: TimerTask is not a functional interface
    TimerTask task = () -> System.out.println("tick"); // a class
                     ^
```

```text id="still-out" output-of="still-anonymous"
3 2 1
once: start
listeners left: 0
```

</details>

## Deferred execution {#deferred}

A lambda is code that has not run yet. That makes it the natural way to say "compute this only if it is needed". Logging is the classic case. A debug message may be expensive to build, and debug logging is usually switched off. Passing a string builds the message every time; passing a `Supplier`, an interface whose `get` method produces a value on demand, builds it only when the logger will use it (Figure 3). The program below counts how often the expensive report is built:

```java id="deferred"
        log.log(Level.DEBUG, "state: " + expensiveReport());  // eager
        log.log(Level.DEBUG, () -> "state: " + expensiveReport());
        Object config = new Object();
        Objects.requireNonNull(config,
                () -> "missing: " + expensiveReport());

        String name = Optional.of("tally")
                .orElseGet(() -> expensiveReport());

        Map<String, Integer> cache = new HashMap<>();
        cache.computeIfAbsent("answer", key -> 6 * 7);
        cache.computeIfAbsent("answer",
                key -> expensiveReport().length());
```

The logger is a `System.Logger` (Java 9), and by default it prints messages from `INFO` up, so both `DEBUG` calls are discarded. The first call still pays: Java evaluates the argument `"state: " + expensiveReport()` before `log` starts. The second passes a lambda, and the logger never calls it. After the two calls the program prints `reports built: 1`.

![Two timelines. Top, eager: the caller builds the report string first, then calls log, which checks the level DEBUG against the threshold INFO and throws the string away; the report was built for nothing. Bottom, deferred: the caller passes a Supplier without running it; log checks the level, finds DEBUG below INFO, and returns without calling get, so the report is never built.](figures/deferred.svg)

*Figure 3. An eager argument is built before the call. A `Supplier` is called only on the path that needs its value.*

The JDK uses the same idea in many places. `Objects.requireNonNull` builds its message only when the check fails; `Optional.orElseGet` computes a default only when the value is missing; `Map.computeIfAbsent` computes a value only when the key is absent. In the listing none of them needs the report. The first `computeIfAbsent` stores 6 × 7 = 42, the second finds the key and never runs its function, and the program prints `reports built: 1, tally, {answer=42}`. The single report is still the one built by the eager log call.

Writing the idiom in your own code takes one line: accept a `Supplier<T>` instead of a `T`, and call `get()` only on the path that needs the value. The method `firstNonNull(value, fallback)` in the details below returns `value` when it is not `null` and only otherwise calls `fallback.get()`. [Laziness and memoization](/laziness-and-memoization) builds on the idea, with values computed at most once and structures computed only as far as they are read.

<details><summary>The output, and firstNonNull</summary>

```text id="deferred-out" output-of="deferred"
reports built: 1
reports built: 1, tally, {answer=42}
```

```java id="first-non-null"
    static <T> T firstNonNull(T value, Supplier<T> fallback) {
        return value != null ? value : fallback.get();
    }
```

</details>

## Lambdas across the JDK {#jdk-tour}

Java 8 did not only add lambdas. It also added methods that accept them all over the platform, using [default methods](/java-interfaces-and-abstract-classes#evolution) to extend interfaces that already existed. These are the ones you will meet first:

- `Collection.removeIf(predicate)` removes the elements the predicate accepts.
- `List.replaceAll(operator)` replaces each element by the function's result.
- `List.sort(comparator)` sorts with a comparator lambda such as `(a, b) -> a.compareTo(b)`.
- `Iterable.forEach(action)` runs an action for each element.
- `Map.merge(key, value, function)` stores the value for a new key and combines old and new values for an existing one.

Each takes a function that describes what to do and performs the iteration itself. In the tour program, `removeIf(w -> w.startsWith("c"))` drops `charlie` from the list `delta`, `alpha`, `charlie`, `bravo`, and after `replaceAll`, `sort` and `forEach` the program prints `ALPHA BRAVO DELTA`. Counting words with `merge(w, 1, (old, one) -> old + one)` over "to be or not to be" gives `be=2 not=1 or=1 to=2`. [The collections framework](/collections-in-java) and [the functional collections API](/functional-collections-api) cover the whole family.

Concurrency APIs take lambdas for the work to run. `new Thread(() -> ...)` passes the thread's body as a `Runnable` ([Java threads](/introduction-to-multithreading-in-java)), and `CompletableFuture` chains lambdas into asynchronous pipelines: starting from `supplyAsync(() -> 6)`, the steps `n -> n * 7` and `n -> "the answer is " + n` produce `the answer is 42` ([CompletableFuture](/completablefuture-async-pipelines)). The Streams API, which starts in [your first streams](/do-you-know-java-streams), is built on lambdas throughout.

<details><summary>The tour as code, and its output</summary>

```java id="tour-collections"
        List<String> words = new ArrayList<>(
                List.of("delta", "alpha", "charlie", "bravo"));
        words.removeIf(w -> w.startsWith("c"));        // Collection
        words.replaceAll(w -> w.toUpperCase());        // List
        words.sort((a, b) -> a.compareTo(b));          // List
        words.forEach(w -> System.out.print(w + " ")); // Iterable
        System.out.println();

        Map<String, Integer> counts = new TreeMap<>();
        for (String w : "to be or not to be".split(" ")) {
            counts.merge(w, 1, (old, one) -> old + one);   // Map
        }
        counts.forEach((w, n) -> System.out.print(w + "=" + n + " "));
        System.out.println();
```

```java id="tour-threads"
        Thread worker =
                new Thread(() -> System.out.println("in a thread"));
        worker.start();
        worker.join();

        String answer = CompletableFuture
                .supplyAsync(() -> 6)
                .thenApply(n -> n * 7)
                .thenApply(n -> "the answer is " + n)
                .get();
        System.out.println(answer);
```

```text id="tour-out" output-of="jdk-tour"
ALPHA BRAVO DELTA
be=2 not=1 or=1 to=2
in a thread
the answer is 42
```

</details>

## Designing methods that accept lambdas {#designing-apis}

Sooner or later you will write methods that take behavior as a parameter. A retry helper is a typical example. The part that varies is the operation to retry, so it becomes a parameter: the generic method `retry(int n, Supplier<T> action)` calls `action.get()` up to `n` times, returns the first result, and rethrows the last exception if every attempt failed. A caller passes the operation as a lambda, `retry(5, () -> flakyService())`. In the example run the service fails twice with a timeout and succeeds on the third call, so the program prints two failure lines and then `OK after 3 calls`.

A few guidelines make such methods pleasant to call.

- **Use the standard functional interfaces** of `java.util.function` ([functional interfaces](/java-functional-interfaces#four-families)) unless a name from your domain adds real meaning. Callers already know `Supplier`, and it works with the rest of the JDK.
- **Accept the most general type.** When `T` is fixed by the surrounding class, a parameter of type `Function<? super T, ? extends R>` also accepts existing function values such as a `Function<Object, String>`, which `Function<T, R>` would reject. [Generics](/generics-in-java#pecs) explains the wildcards.
- **Put the functional parameter last**, so that a lambda of several lines at the call site does not separate the other arguments from the method name.
- **Do not overload on functional interfaces of the same shape** ([overloads](#overloads)). Use different names.
- **Document when and how often the function is called**, and on which thread. Callers need to know whether their lambda may run zero times, many times, or concurrently. The same goes for the other arguments: with `n` equal to 0 the loop in `retry` never runs and `throw last` throws `null`, which Java turns into a `NullPointerException`. A careful version states that `n` must be at least 1 and checks it.

<details><summary>The retry helper, its use, and the output</summary>

```java id="retry-api"
    /** Runs {@code action} until it succeeds, at most n times. */
    static <T> T retry(int n, Supplier<T> action) {
        RuntimeException last = null;
        for (int i = 1; i <= n; i++) {
            try {
                return action.get();
            } catch (RuntimeException e) {
                last = e;
                System.out.println("attempt " + i + " failed: "
                        + e.getMessage());
            }
        }
        throw last;
    }
```

```java id="retry-use"
        String result = retry(5, () -> flakyService());
```

```text id="retry-out" output-of="retry"
attempt 1 failed: timeout
attempt 2 failed: timeout
OK after 3 calls
```

</details>

<Quiz id="q6" />

## Debugging lambdas {#debugging}

javac, the standard compiler, turns a lambda's body into a private method with a generated name, and that name is what appears in a stack trace. Here a stream (a pipeline of steps over the list, taught in [your first streams](/do-you-know-java-streams)) fails to parse one of its elements, and the program prints the frames that belong to its own class. The stream applies `s -> Integer.parseInt(s)` to each string, and the call fails on `"three"`.

The output has two frames. The top one is `lambda$main$0`, in the line of the `map` call: the first lambda in the method `main`. The next is `main` itself, in the line of `toList`, where the stream actually runs. The frames in between belong to the stream machinery and are filtered out here. Once you know javac's naming scheme (it is a compiler convention, not part of the language), `lambda$` followed by the enclosing method and a number, such traces are easy to read. Debuggers let you set breakpoints inside a lambda body just as inside a method.

If a lambda is hard to debug, that is one more reason to move its body into a named method and pass a method reference. The stack trace then shows the method's name. How the generated method is linked to the lambda object at run time is the subject of [Lambdas under the hood](/lambdas-under-the-hood#invokedynamic).

<details><summary>The listing and its output</summary>

```java id="stacktrace"
        try {
            List.of("1", "2", "three").stream()
                .map(s -> Integer.parseInt(s))
                .toList();
        } catch (NumberFormatException e) {
            for (StackTraceElement frame : e.getStackTrace()) {
                if (frame.getClassName().startsWith("vf.")) {
                    System.out.println("at " + frame);
                }
            }
        }
```

```text id="stacktrace-out" output-of="stack-traces"
at vf.ch02.StackTraces.lambda$main$0(StackTraces.java:13)
at vf.ch02.StackTraces.main(StackTraces.java:14)
```

</details>

## Idioms you will meet {#idioms}

Most lambdas in real code play one of a few roles. Recognizing the role tells you what the lambda is for, and often which functional interface fits.

**Callbacks.** A method that does long work accepts a function to call when something happens: progress, completion, an error. The caller decides what reporting means. The method `importLines` calls a `Consumer<String>` after each line, and the caller passes a lambda that prints `"imported " + progress`, which gives `imported 1/3`, `imported 2/3` and `imported 3/3` for three lines.

**Strategies.** A method whose algorithm has one variable step accepts that step as a function, and the variants become values that can be kept in constants, maps or configuration. A checkout takes a `DoubleUnaryOperator` discount: `NONE` is `t -> t`, `MEMBER` is `t -> t * 0.95`, and `COUPON` is `t -> Math.max(0, t - 10)`. For a total of 80 they give 80.0, 76.0 and 70.0.

**Execute around.** A method acquires a resource, hands it to a lambda, and releases it afterwards, whatever the lambda does. The caller cannot forget to close the resource, because it never opens it. `withReader(text, body)` opens a reader inside try-with-resources and returns `body.apply(reader)`. The lambda `reader -> reader.lines().count()` counts 3 lines in `"one\ntwo\nthree"`.

**Deferred defaults.** A fallback is computed only when it is needed, as in [deferred execution](#deferred). `lookup(config, "currency", () -> "USD")` returns `EUR` from the map, and the fallback `"en-US"` is used for the missing key `locale`.

Each of these idioms used to need an interface and a class, and the classic design patterns gave them names: Observer for callbacks, Strategy, and Template Method for execute around. [Functional design patterns](/functional-design-patterns) shows how lambdas reduce each pattern to a function parameter.

<details><summary>The four idioms in code, and the output</summary>

```java id="idioms"
    static void importLines(List<String> lines,
                            Consumer<String> onProgress) {
        for (int i = 0; i < lines.size(); i++) {
            // ... the real work would happen here ...
            onProgress.accept((i + 1) + "/" + lines.size());
        }
    }
    static double checkout(double total, DoubleUnaryOperator discount) {
        return Math.round(discount.applyAsDouble(total) * 100) / 100.0;
    }

    static final DoubleUnaryOperator NONE = t -> t;
    static final DoubleUnaryOperator MEMBER = t -> t * 0.95;
    static final DoubleUnaryOperator COUPON = t -> Math.max(0, t - 10);
    /** Opens a reader, lets the caller use it, always closes it. */
    static <T> T withReader(String text,
                            Function<BufferedReader, T> body) {
        try (BufferedReader reader =
                     new BufferedReader(new StringReader(text))) {
            return body.apply(reader);
        } catch (IOException e) {
            throw new UncheckedIOException(e);
        }
    }
    static <K, V> V lookup(Map<K, V> map, K key, Supplier<V> fallback) {
        V value = map.get(key);
        return value != null ? value : fallback.get();
    }
```

And the calls from `main`:

```java id="idioms-use"
        importLines(List.of("a", "b", "c"),
                progress -> System.out.println("imported " + progress));

        System.out.println(checkout(80, NONE) + " "
                + checkout(80, MEMBER) + " " + checkout(80, COUPON));

        long lines = withReader("one\ntwo\nthree",
                reader -> reader.lines().count());
        System.out.println(lines + " lines");

        Map<String, String> config = Map.of("currency", "EUR");
        System.out.println(lookup(config, "currency", () -> "USD")
                + " " + lookup(config, "locale", () -> "en-US"));
```

```text id="idioms-out" output-of="idioms"
imported 1/3
imported 2/3
imported 3/3
80.0 76.0 70.0
3 lines
EUR en-US
```

</details>

## Case study: a command interpreter {#command-interpreter}

Many programs contain a dispatcher, a piece of code that looks at a name and decides what to do: a command-line shell, a chat bot, a message handler, a menu. The traditional version is a chain of `if` statements or a `switch` with one branch per command, `add`, `upper`, `count`, and a final branch for unknown names. Every new command means editing that method, and the method grows without bound.

With lambdas the commands become data: a map from names to functions. The dispatcher no longer knows any command by name (Figure 4).

```java id="commands"
    private final Map<String, Function<List<String>, String>> commands =
            new TreeMap<>();

    public CommandTable register(
            String name, Function<List<String>, String> action) {
        commands.put(name, action);
        return this;
    }
    static CommandTable standard() {
        CommandTable table = new CommandTable();
        return table
                .register("add", args -> String.valueOf(args.stream()
                        .mapToInt(Integer::parseInt).sum()))
                .register("upper",
                        args -> String.join(" ", args).toUpperCase())
                .register("count", args -> String.valueOf(args.size()))
                .register("help",
                        args -> "commands: " + table.commands.keySet());
    }
```

`register` returns the table itself, so registrations can be chained. Each standard command is one lambda from the list of arguments to the reply. The `add` command sums its arguments with a short stream (`Integer::parseInt` is a method reference for `s -> Integer.parseInt(s)`). The `help` command captures the variable `table` and lists the commands that exist when it runs, including any registered later.

Executing a line splits it into words, takes the first word as the name (with `getFirst`, Java 21) and the rest as arguments, looks up the function, and turns an unknown command or a failing command into a message instead of an exception. A short script of six lines shows the normal cases, a bad argument and an unknown command. `add 2 3 37` replies 42. `add 2 two` replies with the message of the `NumberFormatException`. `delete everything` replies `unknown command: delete (try: help)`, and `help` lists `[add, count, help, upper]`, in the sorted order of the `TreeMap`.

![On the left, input lines such as add 2 3 37 and upper tally is enter a box labelled execute, which splits the line into a name and arguments. An arrow goes from execute to a table with four rows, add, count, help and upper, each pointing to a lambda: add sums the arguments, count returns their number, help lists the keys, upper joins and upper-cases. A fifth row, twice, is drawn dashed as added at run time. The chosen lambda's result returns to the caller as the reply, for example 42.](figures/commands.svg)

*Figure 4. The command table. The dispatcher looks a name up in a map of lambdas; new rows can be added while the program runs.*

Because commands are values, new ones can be added while the program runs, and a command can even be built from the table itself. The program registers `twice`, which runs the rest of its line two times, so `twice upper ok` replies `OK OK`.

The design has qualities that recur throughout functional Java. The dispatcher is small and closed: it never changes when commands are added. The commands are small and independent, and each can be tested alone by calling its function. The set of commands is open: plugins, configuration or other commands can extend it at run time. The cost is that the compiler no longer knows the set of commands, so a misspelled name is found only at run time. [Functional design patterns](/functional-design-patterns) shows the opposite design, a closed set of commands as a sealed type, where the compiler checks that every command is handled.

<details><summary>The legacy dispatcher, execute, the script, and the output</summary>

```java id="legacy"
    static String dispatch(String name, List<String> args) {
        if (name.equals("add")) {
            return String.valueOf(Integer.parseInt(args.get(0))
                    + Integer.parseInt(args.get(1)));
        } else if (name.equals("upper")) {
            return String.join(" ", args).toUpperCase();
        } else if (name.equals("count")) {
            return String.valueOf(args.size());
        } else {
            return "unknown command: " + name;
        }
    }
```

```java id="execute"
    public String execute(String line) {
        List<String> words = Arrays.asList(line.strip().split("\\s+"));
        String name = words.getFirst();
        List<String> args = words.subList(1, words.size());
        Function<List<String>, String> action = commands.get(name);
        if (action == null) {
            return "unknown command: " + name + " (try: help)";
        }
        try {
            return action.apply(args);
        } catch (RuntimeException e) {
            return name + ": " + e.getMessage();
        }
    }
```

```java id="session"
        List<String> script = List.of(
                "add 2 3 37", "upper tally is", "count a b c",
                "add 2 two", "delete everything", "help");
        for (String line : script) {
            System.out.println("> " + line);
            System.out.println(shell.execute(line));
        }
        shell.register("twice",
                a -> shell.execute(String.join(" ", a)) + " "
                        + shell.execute(String.join(" ", a)));
        System.out.println("> twice upper ok");
        System.out.println(shell.execute("twice upper ok"));
```

```text id="commands-out" output-of="command-table"
> add 2 3 37
42
> upper tally is
TALLY IS
> count a b c
3
> add 2 two
add: For input string: "two"
> delete everything
unknown command: delete (try: help)
> help
commands: [add, count, help, upper]
> twice upper ok
OK OK
```

</details>

<Quiz id="q7" />

## Pitfalls {#pitfalls}

Three problems account for most trouble with lambdas in practice.

> [!WARNING] Checked exceptions
> A lambda can throw only the checked exceptions that its target's method declares. `Function.apply` declares none, so a stream step `path -> Files.readString(path)` does not compile: "unreported exception IOException; must be caught or declared to be thrown". `Callable.call` declares `throws Exception`, which is why the throwing `submit` example compiled. The ways out range from wrapping the exception in an `UncheckedIOException` to returning result types; [checked exceptions and lambdas](/checked-exceptions-and-lambdas) compares them.

> [!WARNING] Side effects
> A lambda passed to a library is called when and as often as the library decides: once per element, lazily, perhaps on another thread. A lambda that changes shared state therefore creates ordering and concurrency problems that are hard to see at the call site. Keep lambdas that you pass to streams and similar APIs free of side effects, and let the library produce the result.

> [!WARNING] Long lambdas
> A lambda of twenty lines has the weight of a method without its advantages: it has no name and no documentation comment, and it cannot be tested on its own. When a lambda grows beyond two or three lines, move the body into a private method and pass a method reference.

<details><summary>The checked-exception example and the compiler's message</summary>

```java id="checked"
        return files.stream()
                .map(path -> Files.readString(path))  // IOException!
                .toList();
```

```text id="checked-err" output-of="checked-in-lambda"
CheckedInLambda.java:13: error: unreported exception IOException; must be caught or declared to be thrown
                .map(path -> Files.readString(path))  // IOException!
                                             ^
```

</details>

<Quiz id="q8" />

## First-class functions {#lambda-calculus}

Every lambda in this chapter became an object of a named interface, which is Java's form of first-class functions; [what "functional" means in Java](/introduction-to-functional-programming-in-java#what-functional) traces the idea and the word *closure* back to Church's lambda calculus. The interfaces that give lambdas their types are the subject of the next chapter, [Functional interfaces](/java-functional-interfaces), which maps the whole of `java.util.function`.
