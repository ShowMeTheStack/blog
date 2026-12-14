---
title: "Reference: Functional Interfaces at a Glance"
slug: "java-reference-functional-interfaces"
date: "2026-12-14"
updated: "2026-12-14"
description: "All 43 interfaces of java.util.function on one page, family by family, with the abstract method of each and the default and static methods it adds, followed by the other functional interfaces of the JDK and a few well-known interfaces that are not functional."
tags: [java, functional-interfaces, java-util-function, lambdas, reference, primitive-specializations]
series: "Java"
series_order: 84
teaches: [functional-interface-reference]
mentions: [functional-interface, functional-interface-annotation, java-util-function, four-functional-families, bi-and-operator-variants, primitive-functional-specializations, combinator-default-methods, functional-interfaces-outside-java-util-function, designing-custom-functional-interfaces, checked-exceptions-in-lambdas, stream-gatherers, reflection]
prerequisites: [functional-interface, java-util-function]
merged_from: []
---

Java 8 added the package `java.util.function`, and most functional APIs of the JDK are written in terms of its interfaces. This page lists all of them, family by family, with the single abstract method of each and the default and static methods it declares. After the package come the functional interfaces of other packages that the series uses, and a few well-known interfaces that are not functional. The chapter [Functional interfaces](/java-functional-interfaces) explains the ideas behind the tables: what makes an interface functional, how the names are built, and when the primitive forms are worth using. This page is the place to look things up.

![Five rows, one per family, each with its basic method and one square per interface. Function, method R apply(T): 17 interfaces, 2 of them generic. Operator, method T apply(T): 8 interfaces, 2 generic. Predicate, method boolean test(T): 5 interfaces, 2 generic. Consumer, method void accept(T): 8 interfaces, 2 generic. Supplier, method T get(): 5 interfaces, 1 generic. Dark squares are generic interfaces that use only object types, 9 in all; light squares are interfaces with a primitive argument or result, 34 in all.](figures/families.svg)

*Figure 1. The 43 interfaces of java.util.function by family. Most of them exist to avoid boxing.*

The package sorts its interfaces into five families by the last word of the name. An operator is a function whose arguments and result have the same type, so two of the families describe one idea; the JDK names them separately, and the tables follow it. Only nine interfaces are fully generic. The other 34 replace an object type by `int`, `long`, `double` or, once, `boolean`, so that a lambda over numbers runs without [boxing](/java-functional-interfaces#boxing-cost).

## Find an interface by its shape {#by-shape}

Usually you know the shape of the lambda you want to pass, what it takes and what it returns, and you need the interface's name. The table lists the common shapes, with the name of the method a caller invokes. `T`, `U` and `R` stand for object types; `void` means the lambda returns nothing.

| Shape | Interface | Method |
|---|---|---|
| `() -> void` | `Runnable` | `run` |
| `() -> T` | `Supplier<T>` | `get` |
| `() -> V` that may throw | `Callable<V>` | `call` |
| `T -> void` | `Consumer<T>` | `accept` |
| `(T, U) -> void` | `BiConsumer<T, U>` | `accept` |
| `T -> boolean` | `Predicate<T>` | `test` |
| `(T, U) -> boolean` | `BiPredicate<T, U>` | `test` |
| `T -> R` | `Function<T, R>` | `apply` |
| `(T, U) -> R` | `BiFunction<T, U, R>` | `apply` |
| `T -> T` | `UnaryOperator<T>` | `apply` |
| `(T, T) -> T` | `BinaryOperator<T>` | `apply` |
| `(T, T) -> int`, an ordering | `Comparator<T>` | `compare` |
| `int -> int` | `IntUnaryOperator` | `applyAsInt` |
| `T -> int` | `ToIntFunction<T>` | `applyAsInt` |
| `int -> R` | `IntFunction<R>` | `apply` |
| `int -> boolean` | `IntPredicate` | `test` |
| `(T, int) -> void` | `ObjIntConsumer<T>` | `accept` |

For a shape that is not in the table, decode the name from its parts. `Bi` means two arguments. A leading `Int`, `Long` or `Double` names the type of the argument, except in a supplier, where it names the result. `To` followed by a type names a primitive result. A function, operator or supplier that returns a primitive calls its method `applyAsInt`, `getAsDouble` and so on; a predicate's method is always `test`. The [naming scheme](/java-functional-interfaces#primitive-specializations) has the full set of rules with examples.

<Quiz id="q1" />

## How the list is made {#census}

The tables on this page agree with a small program that asks the running JDK what the package contains. It reads the names of the class files in the package from the JDK's own module image, through the `jrt:` file system, loads each class, and assigns it a family by the last word of its name. Then it counts:

```java id="census-src"
        List<Class<?>> all = BTable.javaUtilFunction();
        long annotated = all.stream()
                .filter(c -> c.isAnnotationPresent(
                        FunctionalInterface.class))
                .count();
        long single = all.stream()
                .filter(c -> BTable.abstractMethods(c).size() == 1)
                .count();
        Map<String, Long> families = all.stream()
                .collect(Collectors.groupingBy(BTable::family,
                        TreeMap::new, Collectors.counting()));
        System.out.println("interfaces:              " + all.size());
        System.out.println("@FunctionalInterface:    " + annotated);
        System.out.println("one abstract method:     " + single);
        System.out.println("by family:");
        families.forEach((family, n) -> System.out.println(
                "  " + BTable.pad(family, 23) + n));
```

```text id="census-out" output-of="census"
interfaces:              43
@FunctionalInterface:    43
one abstract method:     43
by family:
  Consumer               8
  Function               17
  Operator               8
  Predicate              5
  Supplier               5
```

Every interface in the package carries `@FunctionalInterface`, and every one has exactly one abstract method once the public methods of `Object` are left out, which is the [definition](/java-functional-interfaces#functional-interface) of a functional interface. The helper `abstractMethods` applies that rule through [reflection](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#reflection): it keeps the abstract methods of the interface and drops any whose name and parameter types match a public method of `Object`.

<details><summary>How the program finds the interfaces</summary>

```java id="btable-census"
    /** Every interface of java.util.function, from the jrt image. */
    static List<Class<?>> javaUtilFunction() throws Exception {
        var jrt = FileSystems.getFileSystem(URI.create("jrt:/"));
        var dir = jrt.getPath("/modules/java.base/java/util/function");
        try (Stream<java.nio.file.Path> files = Files.list(dir)) {
            List<Class<?>> all = new ArrayList<>();
            for (String file : files
                    .map(p -> p.getFileName().toString())
                    .filter(f -> f.endsWith(".class"))
                    .sorted().toList()) {
                String name = file.substring(0, file.length() - 6);
                all.add(Class.forName("java.util.function." + name));
            }
            return all;
        }
    }

    /** The family an interface belongs to, by the JDK's naming. */
    static String family(Class<?> c) {
        String n = c.getSimpleName();
        if (n.endsWith("Operator")) return "Operator";
        if (n.endsWith("Predicate")) return "Predicate";
        if (n.endsWith("Consumer")) return "Consumer";
        if (n.endsWith("Supplier")) return "Supplier";
        return "Function";
    }
```

The `jrt:` file system presents the classes of the running JDK as a tree of files, one directory per module and package, so the list is complete by construction. The order of the `if` tests matters: `IntUnaryOperator` ends in `Operator` and is counted as an operator, and only a name that ends in none of the four words falls through to `Function`.

</details>

## Functions {#functions}

A function takes one or two arguments and returns a result. The generic forms come first, then the forms with a primitive result, whose names start with `To`, then the forms with a primitive argument.

| Interface | Abstract method |
|---|---|
| `Function<T, R>` | `R apply(T)` |
| `BiFunction<T, U, R>` | `R apply(T, U)` |
| `ToDoubleBiFunction<T, U>` | `double applyAsDouble(T, U)` |
| `ToDoubleFunction<T>` | `double applyAsDouble(T)` |
| `ToIntBiFunction<T, U>` | `int applyAsInt(T, U)` |
| `ToIntFunction<T>` | `int applyAsInt(T)` |
| `ToLongBiFunction<T, U>` | `long applyAsLong(T, U)` |
| `ToLongFunction<T>` | `long applyAsLong(T)` |
| `IntFunction<R>` | `R apply(int)` |
| `IntToDoubleFunction` | `double applyAsDouble(int)` |
| `IntToLongFunction` | `long applyAsLong(int)` |
| `LongFunction<R>` | `R apply(long)` |
| `LongToDoubleFunction` | `double applyAsDouble(long)` |
| `LongToIntFunction` | `int applyAsInt(long)` |
| `DoubleFunction<R>` | `R apply(double)` |
| `DoubleToIntFunction` | `int applyAsInt(double)` |
| `DoubleToLongFunction` | `long applyAsLong(double)` |

Only `Function` and `BiFunction` declare default methods. `Function` has `andThen` and `compose`, and the static method `identity()`, which returns a function that hands back its argument. `BiFunction` has `andThen` but no `compose`: `compose` runs another function first and passes its result on, and one result cannot fill two parameters. None of the other fifteen has a combinator, because each would need a partner interface for every other primitive type. Compose them with a lambda, or use the primitive operators of the next section, which have `andThen` and `compose`. [Composing functions](/composing-functions#andthen-compose) shows both methods at work. Their real parameter types contain wildcards, such as `? super R`, which [Generics](/generics-in-java#pecs) explains.

![A four by four grid. Rows are the argument type: an object T, int, long or double. Columns are the result type: an object R, int, long or double. Each cell names the interface, split into its parts. Row T: Function of T and R, ToIntFunction of T, ToLongFunction of T, ToDoubleFunction of T. Row int: IntFunction of R, IntUnaryOperator, IntToLongFunction, IntToDoubleFunction. Row long: LongFunction of R, LongToIntFunction, LongUnaryOperator, LongToDoubleFunction. Row double: DoubleFunction of R, DoubleToIntFunction, DoubleToLongFunction, DoubleUnaryOperator. The three cells on the diagonal, where argument and result have the same primitive type, are operators and are shaded.](figures/function-grid.svg)

*Figure 2. Every one-argument function, by argument type (rows) and result type (columns). Each name is split into its parts.*

Figure 2 lays the one-argument forms out as a grid. Where argument and result have the same primitive type, the interface is an operator, which is why there is no `IntToIntFunction`. The two-argument forms cover less ground: an object pair can go to an object (`BiFunction`) or to one of the three primitives (`ToIntBiFunction` and its relatives), and two primitives of one type can go to the same type (`IntBinaryOperator` and its relatives, in the next section). There is no interface for two `int` arguments with a `long` result, or for an object and an `int` with a result; for those you [define your own](/java-functional-interfaces#custom).

<Quiz id="q2" />

## Operators {#operators}

An operator is a function whose arguments and result all have the same type.

| Interface | Abstract method | Also declares |
|---|---|---|
| `UnaryOperator<T>` | `T apply(T)` | extends `Function<T, T>`; static `identity` |
| `BinaryOperator<T>` | `T apply(T, T)` | extends `BiFunction<T, T, T>`; static `maxBy`, `minBy` |
| `IntBinaryOperator` | `int applyAsInt(int, int)` | nothing |
| `IntUnaryOperator` | `int applyAsInt(int)` | default `andThen`, `compose`; static `identity` |
| `LongBinaryOperator` | `long applyAsLong(long, long)` | nothing |
| `LongUnaryOperator` | `long applyAsLong(long)` | default `andThen`, `compose`; static `identity` |
| `DoubleBinaryOperator` | `double applyAsDouble(double, double)` | nothing |
| `DoubleUnaryOperator` | `double applyAsDouble(double)` | default `andThen`, `compose`; static `identity` |

`UnaryOperator` and `BinaryOperator` add no method of their own. They extend `Function` and `BiFunction` and inherit `apply` and the combinators from them, so a `UnaryOperator<String>` can be passed wherever a `Function<String, String>` is expected. Inheritance has a consequence that surprises people: `andThen` is declared in `Function` and returns a `Function`, so joining two unary operators gives a `Function<T, T>`, which cannot be assigned to a `UnaryOperator<T>` variable. The two interfaces exist for readability and for their static factories. `UnaryOperator.identity()` returns a `UnaryOperator<T>`, where `Function.identity()` returns a `Function<T, T>`. `BinaryOperator.minBy` and `maxBy` turn a `Comparator` into a reducer that keeps the smaller or the larger of two values, the form that [reduce](/stream-terminal-operations#reduce) and `Collectors.reducing` expect; [Comparators, the functional way](/comparators-the-functional-way#keys) shows how to build the comparator.

![Left: UnaryOperator of T extends Function of T and R, as a Function of T and T. Right: BinaryOperator of T extends BiFunction of T, U and R, as a BiFunction of T, T and T. Below, a box says that the other 41 interfaces extend nothing, so an IntUnaryOperator is not a Function of Integer and Integer, and an IntPredicate is not a Predicate of Integer.](figures/extends.svg)

*Figure 3. Inheritance inside java.util.function: two interfaces extend another, and the primitive forms stand alone.*

The primitive operators extend nothing, as Figure 3 shows. An `IntUnaryOperator` cannot be passed where a `Function<Integer, Integer>` is expected; an adapter such as `inc::applyAsInt` converts it, and the section on [adapting between interfaces](/java-functional-interfaces#adapting) shows the idea. The three primitive unary operators are the only primitive interfaces with `compose` and `identity`, and they have `andThen` as well. The three binary ones declare nothing beyond their method. They are the natural arguments of `IntStream.reduce` and its `long` and `double` relatives, covered in [Primitive streams](/primitive-streams#terminals).

<Quiz id="q3" />

## Predicates {#predicates}

A predicate tests its arguments and returns a `boolean`.

| Interface | Abstract method |
|---|---|
| `Predicate<T>` | `boolean test(T)` |
| `BiPredicate<T, U>` | `boolean test(T, U)` |
| `IntPredicate` | `boolean test(int)` |
| `LongPredicate` | `boolean test(long)` |
| `DoublePredicate` | `boolean test(double)` |

Every predicate, generic or primitive, has the three default methods `and`, `or` and `negate`. `and` and `or` take a predicate of the same interface, and `negate` takes nothing. They short-circuit like `&&` and `||`: `p.and(q)` calls `q` only when `p` returned `true`. [The algebra of predicates](/composing-functions#predicates) works through them.

Only `Predicate` has static methods. `Predicate.isEqual(target)` returns a test that compares its argument with `target` using `Objects.equals`, so it is safe when either side is `null`. `Predicate.not(p)`, added in Java 11, returns the negation of `p`. It exists for method references, as in `filter(not(String::isBlank))` with a static import. A method reference has no type of its own until it meets a target type, so `String::isBlank.negate()` does not compile, while `not` supplies the target type through its parameter.

<Quiz id="q4" />

## Consumers {#consumers}

A consumer accepts its arguments and returns nothing; it is called for its side effect.

| Interface | Abstract method |
|---|---|
| `Consumer<T>` | `void accept(T)` |
| `BiConsumer<T, U>` | `void accept(T, U)` |
| `ObjDoubleConsumer<T>` | `void accept(T, double)` |
| `ObjIntConsumer<T>` | `void accept(T, int)` |
| `ObjLongConsumer<T>` | `void accept(T, long)` |
| `IntConsumer` | `void accept(int)` |
| `LongConsumer` | `void accept(long)` |
| `DoubleConsumer` | `void accept(double)` |

`Consumer`, `BiConsumer` and the three primitive consumers have one default method, `andThen`, which returns a consumer that runs the first one and then the second with the same arguments. The three `Obj...Consumer` interfaces take an object and a primitive. They have no combinators, and their main use is as the accumulator of the three-argument `collect` of the [primitive streams](/primitive-streams#terminals), which adds an `int`, `long` or `double` to a mutable container. `Map.forEach` takes a `BiConsumer`, one call per key and value.

## Suppliers {#suppliers}

A supplier takes nothing and returns a value. That makes it the standard way to pass a value that should be computed only when it is needed, as `Optional.orElseGet` does and as [Laziness and memoization](/laziness-and-memoization#thunks) develops.

| Interface | Abstract method |
|---|---|
| `Supplier<T>` | `T get()` |
| `BooleanSupplier` | `boolean getAsBoolean()` |
| `IntSupplier` | `int getAsInt()` |
| `LongSupplier` | `long getAsLong()` |
| `DoubleSupplier` | `double getAsDouble()` |

No supplier declares a default or static method. `BooleanSupplier` is the only interface in the package specialized for `boolean`; there is no `BooleanFunction` or `BooleanConsumer`, because a `Predicate` covers most of what they would do. The shape "no input, no output" is not in the package at all. It is `Runnable`, from `java.lang`.

## Default and static methods at a glance {#defaults}

The combinators are spread unevenly over the package. Of the 43 interfaces, 17 declare a default or a static method, and the table lists all of them; the remaining 26 consist of their abstract method alone.

| Interfaces | Default methods | Static methods |
|---|---|---|
| `Function` | `andThen`, `compose` | `identity` |
| `BiFunction` | `andThen` | none |
| `UnaryOperator` | inherited from `Function` | `identity` |
| `BinaryOperator` | inherited from `BiFunction` | `maxBy`, `minBy` |
| the three primitive unary operators (`Int`, `Long`, `Double`) | `andThen`, `compose` | `identity` |
| `Predicate` | `and`, `negate`, `or` | `isEqual`, `not` |
| `BiPredicate` and the three primitive predicates | `and`, `negate`, `or` | none |
| `Consumer`, `BiConsumer` and the three primitive consumers | `andThen` | none |

Every method in the table has been there since Java 8, except `Predicate.not`, which arrived in Java 11. A combinator returns the interface it is declared in, or its supertype for the inherited ones. Its argument, when it has one, has the same interface, so `IntConsumer.andThen` takes an `IntConsumer` and `IntPredicate.and` takes an `IntPredicate`. The exception is `BiFunction.andThen`, which takes a one-argument `Function` to apply to the result, because the step after it receives a single value.

<Quiz id="q5" />

## Functional interfaces elsewhere in the JDK {#elsewhere}

Any interface that is not sealed and has a single abstract method, not counting the public methods of `Object`, is functional, whether it carries the annotation or not. Lambdas and method references work with all of the ones below. If that one method is generic, as in `<T> T pick(T a, T b)`, only a method reference can implement it, because a lambda cannot declare type parameters. The first table lists the ones that appear in this series, grouped by area. A link on the name leads to the chapter that uses it.

| Interface | Abstract method | Annotated |
|---|---|---|
| [`Runnable`](/introduction-to-multithreading-in-java#creating) | `void run()` | yes |
| [`Callable<V>`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#futures) | `V call()` throws `Exception` | yes |
| [`Comparator<T>`](/comparators-the-functional-way) | `int compare(T, T)` | yes |
| [`Comparable<T>`](/collections-in-java#comparing) | `int compareTo(T)` | no |
| [`Iterable<T>`](/collections-in-java#iterators) | `Iterator<T> iterator()` | no |
| [`AutoCloseable`](/java-exception-handling#try-with-resources) | `void close()` throws `Exception` | no |
| [`Executor`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#executors) | `void execute(Runnable)` | no |
| [`ThreadFactory`](/java-virtual-threads#creating) | `Thread newThread(Runnable)` | no |
| [`Thread.UncaughtExceptionHandler`](/java-functional-interfaces#elsewhere) | `void` `uncaughtException(Thread, Throwable)` | yes |
| [`ScopedValue.CallableOp<T, X>`](/scoped-values#binding) | `T call()` throws `X` | yes |
| [`Flow.Publisher<T>`](/reactive-programming-in-java#flow) | `void subscribe(Subscriber<? super T>)` | yes |
| [`Gatherer<T, A, R>`](/stream-gatherers#interface) | `Integrator<A, T, R> integrator()` | no |
| [`Gatherer.Integrator<A, T, R>`](/stream-gatherers#interface) | `boolean` `integrate(A, T, Downstream<? super R>)` | yes |
| [`Gatherer.Integrator.Greedy<A, T, R>`](/stream-gatherers#short-circuit) | `boolean` `integrate(A, T, Downstream<? super R>)` | yes |
| [`Gatherer.Downstream<T>`](/stream-gatherers#interface) | `boolean push(T)` | yes |
| [`RandomGenerator`](/primitive-streams#monte-carlo) | `long nextLong()` | no |
| [`FileFilter`](/java-functional-interfaces#elsewhere) | `boolean accept(File)` | yes |
| `FilenameFilter` | `boolean accept(File, String)` | yes |
| [`PathMatcher`](/java-functional-interfaces#elsewhere) | `boolean matches(Path)` | yes |
| `DirectoryStream.Filter<T>` | `boolean accept(T)` throws `IOException` | yes |
| [`InvocationHandler`](/functional-design-patterns#remaining) | `Object invoke(Object, Method, Object[])` throws `Throwable` | no |
| [`HttpHandler`](/http-client-and-server#contract) | `void handle(HttpExchange)` throws `IOException` | no |

A few remarks on the groups, in table order.

- **The classics.** `Runnable` and `Comparable` are in `java.lang`, `Comparator` in `java.util`, `Callable` in `java.util.concurrent`. `Runnable` is the "no input, no output" shape, and `Callable` is a supplier that may throw a checked exception. `Comparable`, `Iterable` and `AutoCloseable` are functional in form but not in intent: they describe what an object is, so the JDK does not annotate them, although a lambda can still implement them.
- **Concurrency.** `Executor` and `ThreadFactory` take lambdas and method references. `ScopedValue.CallableOp`, final in Java 25, is the throwing supplier that `ScopedValue.where(key, value).call(op)` runs. `Flow.Publisher` is functional, while `Flow.Subscriber`, below, is not.
- **Streams.** A `Gatherer` (final in Java 24) is functional because every method except `integrator()` has a default; the integrator itself and the `Downstream` it pushes to are annotated. `RandomGenerator`, in `java.util.random` since Java 17, needs only `nextLong` and derives every other method from it.
- **Files, reflection and HTTP.** The file filters and `PathMatcher` are older than lambdas but accept them. `InvocationHandler` turns a lambda into a dynamic proxy, and the JDK's HTTP server takes its request handlers as `HttpHandler` lambdas or method references.

The second table lists well-known interfaces that people often expect to be functional. Each has more than one abstract method, so a lambda cannot implement it.

| Interface | Abstract methods |
|---|---|
| `Iterator<E>` | 2 |
| `Stream.Builder<T>` | 2 |
| `Flow.Subscriber<T>` | 4 |
| `Collector<T, A, R>` | 5 |
| `Thread.Builder` | 7 |
| `CompletionStage<T>` | 38 |

`Iterator` needs `hasNext` and `next`; its `remove` and `forEachRemaining` are defaults. A [`Collector`](/custom-collectors#collector-interface) needs its supplier, accumulator, combiner, finisher and characteristics, which is why `Collector.of` exists to build one from lambdas. `Comparator` belongs in the first table even though its source declares a second abstract method, `equals(Object)`: that method is a public method of `Object`, every implementation inherits it, and the rule does not count it.

### Lambdas for interfaces without the annotation {#unannotated}

The annotation makes no difference to the compiler when it checks a lambda. This program implements five of the unannotated interfaces above, each with a lambda or a method reference. It needs Java 24 or later, because it uses a gatherer.

```java id="lambdas-src"
        RandomGenerator dice = () -> 4L;         // chosen by fair roll
        Executor inline = Runnable::run;          // runs on the caller
        Comparable<String> len = s -> s.length(); // compares a length
        Iterable<Integer> once = () -> List.of(1, 2).iterator();
        Gatherer<Integer, Void, Integer> twice =
                () -> (state, x, down) -> down.push(x) && down.push(x);

        inline.execute(() -> System.out.println(
                "dice:   " + dice.nextLong()));
        System.out.println("len:    " + len.compareTo("abc"));
        for (int i : once) System.out.println("once:   " + i);
        System.out.println("twice:  "
                + Stream.of(1, 2).gather(twice).toList());
```

```text id="lambdas-out" output-of="lambdas"
dice:   4
len:    3
once:   1
once:   2
twice:  [1, 1, 2, 2]
```

`inline` runs each task at once on the calling thread, because `Runnable::run` is a method that takes a `Runnable` and returns nothing, exactly the shape of `execute`. The `Comparable` lambda ignores the object it belongs to and returns the length of its argument, so comparing with `"abc"` gives 3; it shows that the shape fits, and it is no model of a sensible ordering. `once` can drive a for-each loop because the loop needs nothing from an `Iterable` except `iterator()`. The gatherer is a lambda that returns another lambda, its integrator, which pushes every element downstream twice.

`@FunctionalInterface` is a promise to the reader and an instruction to the compiler: the compiler rejects a second abstract method in an annotated interface, and readers learn that lambdas are welcome. When you design an interface for lambdas, add it.

<Quiz id="q6" />

## When nothing in the package fits {#missing}

The package stops at two arguments and never throws a checked exception, and those are the two gaps you meet most often.

- **Three or more arguments.** There is no `TriFunction`. Define a functional interface with the method you need, annotate it, and give it a name from your domain rather than a generic one; [Designing your own functional interfaces](/java-functional-interfaces#custom) shows how.
- **A checked exception.** None of the 43 methods declares one, so a lambda that calls `Files.readString` does not fit a `Function`. `Callable` covers the supplier shape; for the others, define a throwing interface or wrap the exception, as [Checked exceptions and lambdas](/checked-exceptions-and-lambdas#throwing-interfaces) compares.
- **Other primitive types.** There is nothing for `char`, `short`, `byte` or `float`. The first three widen to `int` and `float` widens to `double`, so the `Int` and `Double` forms serve them.
- **A primitive with an object result over two arguments**, such as an `int` and a `String` giving a `String`. Define it yourself, or accept boxing and use `BiFunction<Integer, String, String>`.

**A last exercise.** `Map.computeIfAbsent(key, f)` calls `f` with the key when the key is missing and stores the result. `Map.merge(key, value, f)` calls `f` with the old and the new value when the key is present and stores the result. Which interface from this page does each method take, and why might the second one surprise you?

> [!SOLUTION] Show solution
>
> 1. `computeIfAbsent` turns a key into a value, the shape `K -> V`, so it takes a `Function`. Its declared type is `Function<? super K, ? extends V>`.
> 2. `merge` turns two values into one value of the same type, the shape `(V, V) -> V`. That is the shape of `BinaryOperator<V>`, yet the method takes a `BiFunction` whose three type arguments are wildcards over `V`: `? super V` for both parameters and `? extends V` for the result.
> 3. A lambda fits either declaration, because the compiler infers its parameter types from the target. The difference shows with a function object declared elsewhere. A `BiFunction<Object, Object, String>` that joins two values can be passed to `merge` on a `Map<String, String>`; a parameter of type `BinaryOperator<String>` would refuse it, because a `BiFunction` is not a `BinaryOperator` and its type arguments are not exactly `String`.
