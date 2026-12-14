---
title: "Composing Functions: Combinators, Higher-Order Functions and Currying"
slug: "composing-functions"
date: "2026-12-14"
updated: "2026-12-14"
description: "Small functions combine into larger ones through andThen, compose and the predicate operators, and methods that take or return functions build pipelines, decorators and whole libraries. This chapter covers the JDK's combinators, higher-order functions, factories, currying, memoization and its computeIfAbsent trap, and how to design an interface that composes."
tags: [java, functional-programming, composition, higher-order-functions, currying, decorators, memoization, predicates]
series: "Java"
series_order: 32
teaches: [function-andthen-compose-identity, predicate-algebra, higher-order-functions, function-factories, currying-and-partial-application, function-pipelines, decorators-as-functions, computeifabsent-memoization, point-free-style, combinator-default-methods]
mentions: [lambda-expressions, functional-interface, method-references, effectively-final-capture, java-logical-operators-short-circuit, reduce, memoization, decorator-pattern, monoids, property-based-testing, validation-accumulating-errors, interfaces-default-static-private-methods]
prerequisites: [lambda-expressions, functional-interface, method-references, effectively-final-capture, generic-methods, wildcards-extends-super]
merged_from: []
---

Once functions are values, the most useful thing to do with them is to combine them. Small functions that each do one job can be chained into a pipeline, joined into a compound condition, or wrapped with extra behaviour, and the result is again a function that can be combined further. This is **function composition**. Large behaviour is built from small pieces that are easy to understand and test one at a time, and the glue between them is written once, inside a library method, instead of again at every place it is needed.

The interfaces of `java.util.function`, which arrived in Java 8, come with default methods for the most common combinations. This chapter starts with those and then writes its own combinators: methods that take and return functions, function factories, curried functions, decorators, and a small validation library whose rules are built entirely by composition.

**Prerequisites:** [lambda expressions](/introduction-to-functional-programming-in-java), the interfaces of [java.util.function](/java-functional-interfaces), [method references](/java-method-references), and the [generic methods and wildcards](/generics-in-java) that appear in every combinator's signature.

## Chaining functions with andThen and compose {#andthen-compose}

Data usually goes through several steps: clean it, measure it, convert it. Each step can be written as a small function, and what the program needs is the function that performs all of them in order. `f.andThen(g)` returns a function that applies `f` and then applies `g` to the result. `g.compose(f)` returns the same function described from the other end: `g`, applied after `f`. The two methods differ only in the order in which the pieces are written.

The program below builds one three-step function in both ways. It strips the spaces from a string, takes the length, and doubles it.

```java id="andthen"
        Function<String, String> trim = String::strip;
        Function<String, Integer> length = String::length;
        Function<Integer, Integer> doubled = n -> n * 2;

        // andThen: this first, then the argument
        Function<String, Integer> a = trim.andThen(length)
                                          .andThen(doubled);
        // compose: the argument first, then this
        Function<String, Integer> b = doubled.compose(length)
                                             .compose(trim);

        Function<String, String> same = Function.identity();
        Function<String, Integer> c = same.andThen(length);
```

Both `a` and `b` turn `"  hello "` into 10. Stripping leaves `"hello"`, its length is 5, and doubling gives 10. The function `c` starts from `Function.identity()`, which returns its argument unchanged, so `c.apply("hello")` is just the length, 5. The program prints the three results on one line as `10 10 5`.

![A vertical pipeline: "  hello " flows into trim and comes out as "hello", into length and comes out as 5, into doubled and comes out as 10. On the right, the andThen panel lists trim, .andThen(length), .andThen(doubled) with an arrow pointing down (written in the order they run); the compose panel lists doubled, .compose(length), .compose(trim) with an arrow pointing up (written in reverse, as in g(f(x))).](figures/compose-order.svg)

*Figure 1. One pipeline, two spellings. andThen lists the steps in the order they run; compose lists them in the order of mathematical notation.*

`andThen` reads in the order in which the data flows, left to right, which is why most Java code uses it. `compose` reads like mathematical notation, where $(g \circ f)(x)$ means $g(f(x))$ and the function written last runs first. Either is fine, but a chain that mixes the two is hard to follow, so choose one per chain.

For a `Function<T, R>` named `f`, the precise rules are these:

- `f.andThen(g)` behaves as `x -> g.apply(f.apply(x))`, so `g` must accept what `f` returns.
- `f.compose(h)` behaves as `x -> f.apply(h.apply(x))`, so `h` must return what `f` accepts.
- An exception thrown by either function reaches the caller of the combined function. If the first function throws, the second one does not run.

`Function.identity()` is the neutral element of composition: composing any function with it, on either side, gives a function that behaves exactly like the original. It is the natural starting point for a chain whose length is not known in advance, as the [pipelines](#pipelines) section shows, and a sensible default wherever an API asks for a function but no transformation is wanted.

> [!DEEPER] Going deeper
> The signatures explain why chains type-check so easily. `andThen` takes a `Function<? super R, ? extends V>`: the next function may accept any supertype of what this one returns and may produce any subtype of the new result type. `compose` is the mirror image. Both check their argument for `null` at once, so `f.andThen(null)` throws a `NullPointerException` when the chain is built, before anything is applied.
>
> `Function.identity()` returns a `Function<T, T>`. Although `UnaryOperator<T>` extends `Function<T, T>`, a `Function` is not necessarily a `UnaryOperator`, so assigning `Function.identity()` to a `UnaryOperator<String>` variable does not compile. Use `UnaryOperator.identity()` there, as the next sections do. The current JDK happens to hand out one shared object for `identity()`, but the specification does not promise it, and functions should never be compared with `==`.

<Quiz id="q1" />

## The algebra of predicates {#predicates}

Conditions in an `if` statement combine with `&&`, `||` and `!`. Predicates, the functions from a value to a `boolean`, combine in the same way through methods. `and` and `or` join two predicates and `negate` inverts one. Two static methods complete the set. `Predicate.not` (Java 11) negates a predicate that is passed as an argument, usually a method reference, and `Predicate.isEqual` tests equality with a fixed value, `null` included.

In the next example a word is interesting when it is not blank and is either long or capitalised:

```java id="algebra"
        List<String> words = List.of(
                "", "map", "Filter", "  ", "reduce", "gather", "fold");
        Predicate<String> blank = String::isBlank;
        Predicate<String> capital =
                s -> !s.isEmpty() && Character.isUpperCase(s.charAt(0));
        Predicate<String> longWord = s -> s.length() > 4;

        Predicate<String> interesting = Predicate.not(blank)
                .and(longWord.or(capital));
        Predicate<String> boring = interesting.negate();
        Predicate<String> isFold = Predicate.isEqual("fold");

        Predicate<String> expensive = s -> {
            System.out.println("  expensive check of '" + s + "'");
            return s.contains("e");
        };
        Predicate<String> cheapFirst = longWord.and(expensive);
        System.out.println(cheapFirst.test("map"));     // no call
        System.out.println(cheapFirst.test("reduce"));  // one call
```

The program filters `words` with a stream, as in `words.stream().filter(interesting)`: `filter` keeps the elements that a predicate accepts, and `anyMatch` asks whether any element passes ([streams](/do-you-know-java-streams#anatomy) are taught a few chapters later). Filtering the list with `interesting` keeps `Filter`, `reduce` and `gather`, and filtering with `boring` keeps the other four: the empty string, `map`, the blank string and `fold`. The stream's `anyMatch(isFold)` prints `true`.

`Predicate.not(String::isBlank)` is the idiom to remember. A method reference has no type until it is assigned to a functional interface, and even then it is an object, so the expression `!String::isBlank` is not legal Java: the operator `!` needs a `boolean`. Before Java 11 there was no `Predicate.not`, and `String.isBlank` arrived in the same release, so the usual Java 8 spelling was a lambda such as `s -> !s.isEmpty()`, or the clumsier `String::isEmpty` cast to `Predicate<String>` and then inverted with `negate()`.

Combined predicates short-circuit exactly like `&&` and `||`. `a.and(b)` does not evaluate `b` when `a` is false, and `a.or(b)` does not evaluate `b` when `a` is true. The second half of the program makes this visible with a predicate that prints a line whenever it runs. Testing `"map"` prints `false` and no line from the expensive check, because `"map"` already fails `longWord`. Testing `"reduce"` runs the expensive check once and prints `true`. So put the cheap tests first.

<details><summary>What the program prints</summary>

```text id="algebra-out" output-of="predicatealgebra"
[Filter, reduce, gather]
[, map,   , fold]
true
false
  expensive check of 'reduce'
true
```

</details>

The rules are short. `a.and(b)` behaves as `x -> a.test(x) && b.test(x)`, `a.or(b)` as `x -> a.test(x) || b.test(x)`, and `a.negate()` as `x -> !a.test(x)`. `Predicate.isEqual(v)` tests with `v.equals(x)`, and `Predicate.isEqual(null)` accepts exactly the null references. The parameter of `and` and `or` has the type `Predicate<? super T>`, so a predicate on `Object` can be joined to a predicate on `String`.

Method chains have no operator precedence. In plain Java, `a || b && c` means `a || (b && c)` because `&&` binds more tightly than `||`. The chain `a.or(b).and(c)` is evaluated strictly from left to right and means `(a || b) && c`. To get the other grouping, nest the call, as `interesting` does with `longWord.or(capital)` inside `and`.

<Quiz id="q2" />

## Other combinators in the JDK {#other-combinators}

A few more default and static methods complete the built-in toolkit. `Consumer.andThen` runs two actions on the same value, one after the other, for example printing a message and recording it. `BiFunction.andThen` post-processes the result of a two-argument function. There is no `BiFunction.compose`, since the single result of a one-argument function cannot fill two parameters. `BinaryOperator.minBy` and `maxBy` turn a `Comparator` into an operator that keeps the smaller or larger of two values, which is the shape a [reduction](/stream-terminal-operations#reduce) needs.

<details><summary>The three combinators in a program</summary>

```java id="others"
        List<String> audit = new ArrayList<>();
        Consumer<String> print = s -> System.out.println("print " + s);
        Consumer<String> record = audit::add;
        Consumer<String> both = print.andThen(record);
        both.accept("posted");

        BiFunction<Integer, Integer, Integer> area = (w, h) -> w * h;
        BiFunction<Integer, Integer, String> label =
                area.andThen(a -> a + " m²");

        BinaryOperator<String> longer = BinaryOperator.maxBy(
                Comparator.comparingInt(String::length));
```

```text id="others-out" output-of="othercombinators"
print posted
[posted]
20 m²
gather
```

</details>

In that program, one call to `both.accept("posted")` prints the word and adds it to an audit list. The area function followed by a labelling step turns 4 and 5 into the string "20 m²", and the operator built by `maxBy` with a comparator on lengths picks "gather" over "map".

The list below shows what each interface offers; [functional interfaces](/java-functional-interfaces#defaults-statics) printed the same map from the running JDK. For the interfaces in the list, a method that is not listed does not exist, which explains many compile errors when a chain is built on the wrong interface.

- `Function`: `andThen` and `compose`; static `identity`.
- `UnaryOperator`: `andThen` and `compose`, inherited from `Function`; static `identity`.
- `BiFunction`: `andThen`.
- `BinaryOperator`: `andThen`, inherited from `BiFunction`; static `minBy` and `maxBy`.
- `Predicate`: `and`, `or` and `negate`; static `not` and `isEqual`.
- `BiPredicate`: `and`, `or` and `negate`.
- `Consumer` and `BiConsumer`: `andThen`.
- `IntConsumer`, `LongConsumer` and `DoubleConsumer`: `andThen`.
- `Supplier`: none.
- `IntUnaryOperator`, `LongUnaryOperator` and `DoubleUnaryOperator`: `andThen` and `compose`; static `identity`.
- `IntPredicate`, `LongPredicate` and `DoublePredicate`: `and`, `or` and `negate`.

`Comparator` has the richest set of all, from `comparing` and `thenComparing` to `reversed` and `nullsFirst`, and the [next chapter](/comparators-the-functional-way) is devoted to it.

## Higher-order functions {#higher-order}

A **higher-order function** takes functions as arguments, returns a function, or both. `andThen` is one, and so is any method you write that does the same. Here are three small ones.

```java id="hof"
    /** Applies f twice. */
    static <T> UnaryOperator<T> twice(UnaryOperator<T> f) {
        return x -> f.apply(f.apply(x));
    }

    /** Applies f n times. */
    static <T> UnaryOperator<T> times(int n, UnaryOperator<T> f) {
        UnaryOperator<T> result = UnaryOperator.identity();
        for (int i = 0; i < n; i++) {
            UnaryOperator<T> soFar = result;
            result = x -> f.apply(soFar.apply(x));
        }
        return result;
    }

    /** Lifts a function on elements to a function on lists. */
    static <A, B> Function<List<A>, List<B>> onEach(Function<A, B> f) {
        return list -> list.stream().map(f).toList();
    }
```

With `inc` defined as `x -> x + 1`, the program prints `2 10 4`: `twice(inc).apply(0)` is 2, `times(10, inc).apply(0)` is 10, and `twice(twice(inc)).apply(0)` is 4. `twice` and `times` transform a function into a stronger version of itself, and applying `twice` to its own result doubles the effect again. `onEach(String::length)` turns the list `["a", "bb", "ccc"]` into `[1, 2, 3]`. It **lifts** a function on elements into a function on whole lists, which is the idea behind `Stream.map` and, much later, behind the word [functor](/monoids-functors-monads).

Notice the local variable `soFar` in `times`. Each new lambda must call the function built in the previous round, but `result` is reassigned in the loop, so it is not effectively final and a lambda may not capture it (the capture rule is explained in [nested classes and lambdas](/packages-nested-classes-and-access-control-in-java#capture)). Copying it into a fresh variable on each pass fixes that. The copy also captures the right value. If a lambda could refer to `result` itself, every layer would call the final `result`, which is the lambda itself, and the function would recurse until the stack overflowed.

<Quiz id="q3" />

## Function factories {#factories}

A method that returns a function configured by its arguments is a **function factory**. The returned lambda captures the arguments, so each call produces an independent, specialised function. The factory `discount(percent)` returns a `DoubleUnaryOperator` whose body is `price -> price * factor`, and `between(lo, hi)` returns an `IntPredicate`.

<details><summary>Two factories and their use</summary>

```java id="factories"
    static DoubleUnaryOperator discount(double percent) {
        double factor = 1 - percent / 100;       // computed once
        return price -> price * factor;
    }

    static IntPredicate between(int lo, int hi) {
        return x -> lo <= x && x <= hi;
    }

        DoubleUnaryOperator sale = discount(20);
        DoubleUnaryOperator clearance =
                discount(50).andThen(discount(10));
        IntPredicate teen = between(13, 19);
```

```text id="factories-out" output-of="factories"
64.0 36.0
[13, 19]
```

</details>

`discount(20)` is a function that takes 20 percent off, so it maps a price of 80 to 64. `discount(50).andThen(discount(10))` takes half off and then another 10 percent, which maps 80 to 40 and then to 36. The predicate `between(13, 19)` keeps 13 and 19 from the list of 12, 13, 19 and 20, since both ends are included.

Factories are a good place for work that should happen once. `discount` computes its factor, $1 - 20/100 = 0.8$ for the sale, when the function is created, and each application then costs a single multiplication. They are also a good place for validation. A factory can reject a negative percentage at once, before any price is discounted, so that a bad configuration fails at start-up instead of in the middle of a calculation. The validation rules at the end of this chapter are all built by factories.

## Currying and partial application {#currying}

A function of two arguments can be turned into a function of one argument that returns a function of the other. This is **currying**, named after the logician Haskell Curry. Fixing some arguments of a function and leaving the rest open is **partial application**. The two ideas are related, but partial application does not need a curried function. The helpers below convert in both directions and fix the first argument of any `BiFunction`, and the calls after them use the helpers.

```java id="curry"
    static <A, B, C> Function<A, Function<B, C>> curry(
            BiFunction<A, B, C> f) {
        return a -> b -> f.apply(a, b);
    }

    static <A, B, C> BiFunction<A, B, C> uncurry(
            Function<A, Function<B, C>> f) {
        return (a, b) -> f.apply(a).apply(b);
    }

    static <A, B, C> Function<B, C> partial(
            BiFunction<A, B, C> f, A a) {
        return b -> f.apply(a, b);
    }

        Function<Integer, Function<Integer, Integer>> add =
                a -> b -> a + b;
        Function<Integer, Integer> addTen = add.apply(10);

        BiFunction<String, Integer, String> repeat = String::repeat;
        Function<Integer, String> stars = partial(repeat, "*");
        Function<String, Function<Integer, String>> curried =
                curry(repeat);
```

`add` is a curried addition: `add.apply(10)` is a function that adds ten, so `addTen.apply(32)` is 42. `stars` is `String.repeat` with its first argument fixed to `"*"`, so `stars.apply(5)` is `*****`. `curried.apply("ab").apply(2)` is `abab`, and `uncurry(add).apply(2, 3)` turns the curried addition back into a two-argument one and gives 5.

The types show what happened. `curry` turns a `BiFunction<A, B, C>` into a `Function<A, Function<B, C>>`, so a curried function of three arguments has the type `Function<A, Function<B, Function<C, R>>>` and is called as `f.apply(a).apply(b).apply(c)`. Java's syntax makes such functions awkward to write and to call, so curried types rarely appear in Java APIs. Partial application, on the other hand, is everywhere. It is usually written as a lambda that captures some values, or as a [bound method reference](/java-method-references#bound-unbound): `prefix::concat` is `String.concat` with its receiver fixed to `prefix`.

<Quiz id="q4" />

## Pipelines built from a list {#pipelines}

When the steps of a transformation are data, for instance a list of clean-up rules read from configuration, the whole pipeline can be built by folding the list with `andThen`, starting from `Function.identity()`.

```java id="pipeline"
    static final List<Function<String, String>> CLEANUP = List.of(
            String::strip,
            s -> s.replaceAll("\\s+", " "),
            s -> s.toLowerCase(Locale.ROOT),
            s -> s.replaceAll("[^a-z0-9 ]", ""));

    static final Function<String, String> CLEAN = CLEANUP.stream()
            .reduce(Function.identity(), Function::andThen);
```

`reduce` is covered properly in the chapter on [terminal operations](/stream-terminal-operations#reduce). Here it starts with `identity` and joins each rule onto the chain with `Function::andThen`, so `CLEAN` is identity followed by the four rules in list order. Applied to `"  Hello,   World! "` it gives `hello world`, and applied to `Java`, a tab and `25 LTS!!` it gives `java 25 lts`.

![At the top, reduce(identity, Function::andThen). Below it five stages stacked vertically with the value each produces: identity passes "  Hello,   World! " through, strip gives "Hello,   World!", collapse spaces gives "Hello, World!", lowercase gives "hello, world!", and drop symbols gives "hello world".](figures/pipeline-fold.svg)

*Figure 2. CLEAN is the list of rules folded with andThen, starting from identity. Each stage receives what the previous one returned.*

`Function.identity()` is the right starting value because composing anything with it changes nothing, and it gives the right answer for an empty list: no rules, no change. Two laws make this fold safe:

- Composition is **associative**: $(h \circ g) \circ f = h \circ (g \circ f)$. A chain can be split and regrouped anywhere, so it does not matter how `reduce` pairs the neighbours.
- `identity` is a **neutral element**: $\mathit{id} \circ f = f = f \circ \mathit{id}$.

A set with an associative operation and a neutral element is called a [monoid](/monoids-functors-monads), and functions from a type to itself form one under composition. Composition is not commutative, though. The order of the list matters, as the quiz below shows.

> [!DEEPER] Going deeper
> Because composition is a monoid, folding a list with `Function::andThen` from `Function.identity()` gives the same function even on a parallel stream, which splits the list, folds the pieces separately and joins the partial chains. A parallel `reduce` keeps the encounter order of the list, so the missing commutativity does no harm. Both laws can be checked with [property-based tests](/testing-functional-java#laws) that compose random choices among small functions such as `x -> x + 1`, `x -> x * 2` and `x -> -x` and compare the results for random integers. Laws stated this way are the most useful kind of test for a combinator library.

<Quiz id="q5" />

## Decorators {#decorators}

A **decorator** takes a function and returns a new function of the same type that does the same thing plus something else: logging, timing, caching, retrying or checking its arguments. Because the result has the same type as the input, decorators stack. This is the Decorator design pattern, familiar from [Java's I/O streams](/traditional-java-io), without the classes; [functional design patterns](/functional-design-patterns) revisits it alongside the other classic patterns. The three decorators here log a call, time it, and cache results. The code below shows `logged` and `memoized` and then stacks them; `timed`, in the full program, measures the call in a `try` block and reports the elapsed time in `finally`.

```java id="decorators"
    static <T, R> Function<T, R> logged(String name, Function<T, R> f) {
        return x -> {
            R result = f.apply(x);
            System.out.println(name + "(" + x + ") = " + result);
            return result;
        };
    }

    static <T, R> Function<T, R> memoized(Function<T, R> f) {
        Map<T, R> cache = new HashMap<>();
        return x -> {
            R hit = cache.get(x);
            if (hit == null) {
                hit = f.apply(x);
                cache.put(x, hit);
            }
            return hit;
        };
    }

        Function<Integer, Integer> square = memoized(
                logged("square", Decorators::slowSquare));
        Function<Integer, Integer> fast = timed(square, d ->
                System.out.println("  fast? " + (d.toMillis() < 20)));

        fast.apply(7);      // computed, logged, slow
        fast.apply(7);      // cached: no log, fast
```

<details><summary>Full program</summary>

```java id="decorators-full"
package vf.ch06;

import java.time.Duration;
import java.util.HashMap;
import java.util.Map;
import java.util.function.Consumer;
import java.util.function.Function;

public class Decorators {

    static <T, R> Function<T, R> logged(String name, Function<T, R> f) {
        return x -> {
            R result = f.apply(x);
            System.out.println(name + "(" + x + ") = " + result);
            return result;
        };
    }

    static <T, R> Function<T, R> timed(Function<T, R> f,
                                       Consumer<Duration> report) {
        return x -> {
            long start = System.nanoTime();
            try {
                return f.apply(x);
            } finally {
                long elapsed = System.nanoTime() - start;
                report.accept(Duration.ofNanos(elapsed));
            }
        };
    }

    static <T, R> Function<T, R> memoized(Function<T, R> f) {
        Map<T, R> cache = new HashMap<>();
        return x -> {
            R hit = cache.get(x);
            if (hit == null) {
                hit = f.apply(x);
                cache.put(x, hit);
            }
            return hit;
        };
    }

    static int slowSquare(int x) {
        try {
            Thread.sleep(50);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
        return x * x;
    }

    public static void main(String[] args) {
        Function<Integer, Integer> square = memoized(
                logged("square", Decorators::slowSquare));
        Function<Integer, Integer> fast = timed(square, d ->
                System.out.println("  fast? " + (d.toMillis() < 20)));

        fast.apply(7);      // computed, logged, slow
        fast.apply(7);      // cached: no log, fast
    }
}
```

```text id="decorators-out" output-of="decorators"
square(7) = 49
  fast? false
  fast? true
```

</details>

`slowSquare` sleeps for 50 milliseconds before it returns the square, and the reporter passed to `timed` prints whether a call took less than 20 milliseconds. The first call of `fast.apply(7)` misses the cache, so it reaches `logged`, which prints `square(7) = 49`, and it is slow, so the reporter prints `fast? false`. The second call is answered by the cache, which returns 49 before the logging decorator is reached, and the reporter prints `fast? true`.

![Three nested boxes. The outer box is timed, the middle box is memoized with a small cache table holding 7 maps to 49, and the inner box is logged, which wraps slowSquare. A first arrow, labelled first call, passes through all three boxes down to slowSquare and comes back with 49, printing square(7) = 49 on the way. A second arrow, labelled second call, enters timed and memoized and turns back at the cache with 49, without reaching logged.](figures/decorator-layers.svg)

*Figure 3. The stack built by memoized(logged(...)) inside timed. The second call stops at the cache, so nothing is logged.*

The order of decorators matters. Wrapping `logged` around `memoized` instead would log every call, cache hits included, and the output would show `square(7) = 49` twice. A good habit is to read a stack from the outside in, as the path a call takes: whatever sits outside the cache runs on every call, and whatever sits inside it runs only on a miss.

<Quiz id="q6" />

## Memoization and the computeIfAbsent trap {#memoization}

`memoized` caches the results of a function, a technique called **memoization**. It is correct only for pure functions, because a stored result is valid only if calling the function again would return the same value. It also has a well-known trap when the function is recursive. `Map.computeIfAbsent`, which looks up a key and computes and stores the value only when it is missing, seems like the perfect tool:

```java id="memo"
    static final Map<Integer, Long> CACHE = new HashMap<>();

    static long fibBroken(int n) {
        if (n < 2) {
            return n;
        }
        return CACHE.computeIfAbsent(n,
                k -> fibBroken(k - 1) + fibBroken(k - 2));  // recursive
    }

    static final Map<Integer, Long> MEMO = new HashMap<>();

    static long fib(int n) {
        if (n < 2) {
            return n;
        }
        Long known = MEMO.get(n);
        if (known != null) {
            return known;
        }
        long value = fib(n - 1) + fib(n - 2);   // may add other entries
        MEMO.put(n, value);                     // then add this one
        return value;
    }
```

The mapping function given to `computeIfAbsent` must not modify the map. A recursive memoized function does exactly that. The mapping function for 30 calls `fibBroken(29)`, which goes deeper and adds entries of its own while the insertion of 30 is still in progress. Since Java 9, `HashMap` detects this: as soon as an inner call has added an entry, the outer call that is still computing sees that the map changed and throws a `ConcurrentModificationException`, which is what the program reports first. `ConcurrentHashMap` may throw an `IllegalStateException` with the message "Recursive update", and in Java 8 it could even loop forever. In every case the contract of `computeIfAbsent` is broken. The fix separates the lookup from the insertion. `fib` first asks the map, computes the value with ordinary recursion if it is missing, and stores it afterwards, when no other insertion is in progress.

<details><summary>What the program prints</summary>

```text id="memo-out" output-of="memoize"
computeIfAbsent: java.util.ConcurrentModificationException
fib(90) = 2880067194370816120
```

</details>

With memoization the naive Fibonacci function, which makes an exponential number of calls, needs only one computation per value of `n`, and `fib(90)` returns 2880067194370816120 at once. Without the cache, `fib(30)` alone would make more than a million calls. Memoization in general, from [thread-safe memoizing suppliers](/laziness-and-memoization#memoizing-supplier) to recursion in depth, has its home in the chapter on [laziness and memoization](/laziness-and-memoization), and [dynamic programming](/backtracking-and-dynamic-programming) is the same idea applied to algorithms.

The usual pitfalls with memoization come up in interviews:

- The function must be pure. Caching a function that reads the clock or a database returns stale answers.
- A plain `HashMap` cache is not thread-safe. Two threads that call the decorated function at the same time can corrupt it ([memoizing a function](/laziness-and-memoization#memoizing-function) shows a safe version).
- The cache grows without bound. A memoized function that sees many distinct arguments keeps every result alive, which is a memory leak in a long-running program.
- Keys must not change after they are stored, or their `equals` and `hashCode` stop finding the entry.
- Recursion inside `computeIfAbsent` breaks the map, as shown above.

> [!DEEPER] Going deeper
> Decorating a recursive function from the outside caches less than it seems. For `memoized(f)` where `f` calls itself directly, only the outer call goes through the cache; the recursive calls inside `f` go straight to `f` and are not cached at all. To memoize every level, the recursion must call the memoized version, which is why `fib` above consults `MEMO` itself. The cache in `memoized` also uses `get` returning `null` to mean "absent", so a function that returns `null` is recomputed on every call; `containsKey` or a wrapper value avoids that.
>
> The return type `long` sets a limit. The largest Fibonacci number that fits is $F_{92} = 7540113804746346429$; $F_{93}$ exceeds $2^{63} - 1$, and `fib(93)` silently overflows to a negative number.

<Quiz id="q7" />

## Decorators that handle failure {#failure}

The decorators so far added behaviour around a function that always succeeds. Real functions fail, and failure handling is one of the best uses of decoration, because it is exactly the kind of concern that clutters the code it protects. Two decorators cover most needs. `recover` catches a `RuntimeException` and turns it into a value computed from the exception, so a function that may throw becomes one that always returns. `retrying` calls the function again, but only for failures that a second attempt might fix. That decision is a `Predicate` on the exception, supplied by the caller, because only the caller knows which failures are transient.

<details><summary>The two decorators and their use</summary>

```java id="recovery"
    static <T, R> Function<T, R> recover(
            Function<T, R> f,
            Function<? super RuntimeException, ? extends R> fallback) {
        return x -> {
            try {
                return f.apply(x);
            } catch (RuntimeException e) {
                return fallback.apply(e);
            }
        };
    }

    static <T, R> Function<T, R> retrying(
            int attempts,
            Predicate<? super RuntimeException> transientFailure,
            Function<T, R> f) {
        return x -> {
            for (int i = 1; ; i++) {
                try {
                    return f.apply(x);
                } catch (RuntimeException e) {
                    if (i >= attempts || !transientFailure.test(e)) {
                        throw e;               // give up, or not ours
                    }
                }
            }
        };
    }
```

```java id="recovery-use"
        Function<String, Integer> parse =
                recover(Integer::parseInt, e -> -1);
        System.out.println(List.of("12", "x", "7").stream()
                .map(parse).toList());

        Function<String, String> robust = retrying(5,
                e -> e instanceof IllegalStateException,
                Recovery::fetch);
        System.out.println(robust.apply("ok") + " after " + calls
                + " calls");
        try {
            robust.apply("");
        } catch (IllegalArgumentException e) {
            System.out.println("not retried: " + e.getMessage());
        }
```

```text id="recovery-out" output-of="recovery"
[12, -1, 7]
OK after 3 calls
not retried: empty key
```

</details>

`recover(Integer::parseInt, e -> -1)` maps the strings `"12"`, `"x"` and `"7"` to `[12, -1, 7]`. In the retry example the lookup function `fetch` counts its calls and fails with a timeout unless the count is a multiple of 3. With up to five attempts and a predicate that retries only `IllegalStateException`, the lookup times out twice and succeeds on the third call, so the program prints `OK after 3 calls`. An empty key makes `fetch` throw an `IllegalArgumentException`, which the predicate rejects, so it is rethrown at once without another attempt.

The loop in `retrying` counts attempts from 1 and gives up when the count reaches the limit or when the failure is not transient, rethrowing the exception in both cases. Retrying a non-transient failure would only repeat the same error and delay the report.

> [!WARNING]
> A `recover` that catches every `RuntimeException` also catches the `NullPointerException` caused by a bug and turns it into a plausible-looking default. Recover only from the failures you expect, which usually means checking the exception's type in the fallback, and let the others propagate. The chapter on [errors as values](/errors-as-values) shows a more principled alternative, functions that return their failures, and checked exceptions, which a plain `Function` cannot throw, are the subject of [checked exceptions and lambdas](/checked-exceptions-and-lambdas).

## Point-free style {#point-free}

Code that builds functions only by combining other functions, without ever naming the argument, is written in **point-free** style. The "points" are the arguments. Sometimes it is the clearest way to say something. With `STRIP` and `LOWER` defined as named functions, normalising a string is `STRIP.andThen(LOWER)`, which reads exactly like its description, while the version with the argument, `s -> s.strip().toLowerCase(Locale.ROOT)`, spells out the plumbing that the composition hides.

Point-free style has a cost in Java that it does not have in languages built for it. Every composition needs a method call, method references cannot be negated or combined with operators, and type inference often needs help. Pushed too far, it produces code like `keep1` below, which says no more than `keep2` and is much harder to read.

<details><summary>Point-free and plain, side by side</summary>

```java id="pointfree"
        Function<String, String> normalize1 =
                s -> s.strip().toLowerCase(Locale.ROOT);
        Function<String, String> normalize2 = STRIP.andThen(LOWER);

        Predicate<String> keep1 = Predicate.not(
                STRIP.andThen(LOWER).andThen(BLANK::test)::apply);
        Predicate<String> keep2 = s -> !s.isBlank();
```

```text id="pointfree-out" output-of="pointfree"
[map, fold]
[map, fold]
```

</details>

Both pipelines keep `"  Map "` and `" FOLD"`, drop the empty and the blank string, and print `[map, fold]`. `keep1` needs `BLANK::test` to turn a `Predicate` into a `Function` and then `::apply` to turn the composed `Function` back into a `Predicate`, a method reference to a method reference. A useful rule: compose named functions, and write a lambda when the function would otherwise be assembled from anonymous fragments. If a composed expression needs a type witness, a cast or a method reference to a method reference, write the lambda.

## Designing interfaces that compose {#combinator-interfaces}

The JDK's functional interfaces follow one design, and your own interfaces can follow it too:

- a single abstract method, so that lambdas and method references implement the interface;
- static factories for common instances, which also give validation a home;
- default methods, called **combinators**, that build new instances from existing ones, each returning a lambda;
- private helper methods (Java 9) for anything the defaults share.

The result is a small language for one domain, in which rules are values that can be created, named, combined and passed around. The `Pricing` interface from the chapter on [interfaces](/java-interfaces-and-abstract-classes#static-private) is an example. It has the factories `none()` and `percentOff(p)`, which rejects a percentage outside 0 to 100 through a private helper, and the combinators `then` and `atLeast`. Notice that `checked` runs inside the returned lambda, so `percentOff(150)` is created without complaint and throws only when a price is applied. To fail at start-up, as the [factories](#factories) section recommends, call `checked(percent)` before the `return` and let the lambda capture the result. A sale of 30 percent off, then 10 percent off, with a floor of 50, takes a price of 100 to 63 and a price of 60 to 50. Because `Pricing` has the same shape as `DoubleUnaryOperator`, the method reference `sale::apply` converts one into the other. The program prints the sale applied to 100 and to 60, then the same sale used as a `DoubleUnaryOperator` on 200, which gives 126, and finally `Pricing.none()` applied to 9.99, which leaves it unchanged.

<details><summary>The Pricing interface</summary>

```java id="pricing"
    @FunctionalInterface
    interface Pricing {
        double apply(double price);

        static Pricing none() {                     // static factories
            return price -> price;
        }

        static Pricing percentOff(double percent) {
            return price -> price * (1 - checked(percent) / 100);
        }

        default Pricing then(Pricing next) {     // default combinator
            return price -> next.apply(apply(price));
        }

        default Pricing atLeast(double floor) {
            return then(price -> Math.max(price, floor));
        }

        private static double checked(double percent) {  // Java 9
            if (percent < 0 || percent > 100) {
                throw new IllegalArgumentException(
                        "percent: " + percent);
            }
            return percent;
        }
    }

        Pricing sale = Pricing.percentOff(30)
                              .then(Pricing.percentOff(10))
                              .atLeast(50);
        DoubleUnaryOperator asOperator = sale::apply;
```

```text id="pricing-out" output-of="pricing"
63.0 50.0 126.0 9.99
```

</details>

The `Report` interface in [the same chapter](/java-interfaces-and-abstract-classes#combinators) used the design too. The next section builds a larger example of it, a validation library in one interface, along the lines of the `LineValidator` from [functional interfaces](/java-functional-interfaces#validator-case-study). A `Rule<T>` checks a value and returns the list of problems it finds, and an empty list means the value is valid. Here is its core:

```java id="rule"
/** A check that returns the problems it finds; empty means valid. */
@FunctionalInterface
public interface Rule<T> {

    List<String> check(T value);

    static <T> Rule<T> valid() {                  // the identity
        return value -> List.of();
    }

    static <T> Rule<T> of(Predicate<? super T> ok, String message) {
        return value -> ok.test(value) ? List.of() : List.of(message);
    }

    default Rule<T> and(Rule<? super T> other) {
        return value -> {
            List<String> problems = new ArrayList<>(check(value));
            problems.addAll(other.check(value));
            return List.copyOf(problems);
        };
    }

    default Rule<T> when(Predicate<? super T> condition) {
        return value -> condition.test(value)
                ? check(value) : List.of();
    }

}
```

`valid()` is the rule that never complains, and `of` builds a rule from a predicate and a message. The combinator `and` runs both rules and collects all their problems. Unlike `Predicate.and`, it does not short-circuit, because the point of validation is to report everything at once. `when(condition)` applies a rule only to values that satisfy the condition. The full interface adds three more combinators: `all(rules...)` folds any number of rules with `and`, starting from `valid()`, exactly as the pipeline was folded from `identity`; `unless(condition)` is `when(condition.negate())`; and `forField(name, getter)` applies a rule for one type to a field of another type, putting the field's name in front of each message.

<details><summary>The complete Rule interface</summary>

```java id="rule-full"
package vf.ch06.tally;

import java.util.ArrayList;
import java.util.List;
import java.util.function.Function;
import java.util.function.Predicate;

/** A check that returns the problems it finds; empty means valid. */
@FunctionalInterface
public interface Rule<T> {

    List<String> check(T value);

    static <T> Rule<T> valid() {                  // the identity
        return value -> List.of();
    }

    static <T> Rule<T> of(Predicate<? super T> ok, String message) {
        return value -> ok.test(value) ? List.of() : List.of(message);
    }

    default Rule<T> and(Rule<? super T> other) {
        return value -> {
            List<String> problems = new ArrayList<>(check(value));
            problems.addAll(other.check(value));
            return List.copyOf(problems);
        };
    }

    @SafeVarargs
    static <T> Rule<T> all(Rule<? super T>... rules) {
        Rule<T> result = valid();
        for (Rule<? super T> rule : rules) {
            result = result.and(rule);
        }
        return result;
    }

    default <S> Rule<S> forField(String name,
                                 Function<? super S, ? extends T> get) {
        return owner -> check(get.apply(owner)).stream()
                .map(problem -> name + ": " + problem)
                .toList();
    }

    default Rule<T> when(Predicate<? super T> condition) {
        return value -> condition.test(value)
                ? check(value) : List.of();
    }

    default Rule<T> unless(Predicate<? super T> condition) {
        return when(condition.negate());
    }
}
```

</details>

## Case study: a validation library {#validation}

The rules below check a posting, one line of a small ledger program that records amounts against accounts with a date. A posting is a record with a date, an account name such as `Expenses:Food`, and an amount. With the library in place the rules are a declaration instead of a procedure. Rules for strings, numbers and dates are defined once and reused through `forField`, and the rule that an expense must be positive applies only to accounts whose name starts with `Expenses`.

<details><summary>The posting rules and four postings</summary>

```java id="posting-rules"
    static final Rule<String> ACCOUNT =
            Rule.<String>of(s -> !s.isBlank(), "must not be blank")
                .and(Rule.of(s -> s.matches(
                        "(Assets|Liabilities|Equity|Income|Expenses)"
                        + "(:\\w+)*"), "unknown account type"));

    static final Rule<Double> AMOUNT =
            Rule.<Double>of(a -> a != 0, "must not be zero")
                .and(Rule.of(a -> Math.abs(a) < 1_000_000,
                             "suspiciously large"));

    static final Rule<LocalDate> DATE =
            Rule.of(d -> d.getYear() >= 2000, "before 2000");

    static final Rule<Posting> POSTING = Rule.all(
            ACCOUNT.forField("account", Posting::account),
            AMOUNT.forField("amount", Posting::amount),
            DATE.forField("date", Posting::date),
            Rule.<Posting>of(p -> p.amount() > 0,
                             "an expense must be positive")
                .when(p -> p.account().startsWith("Expenses")));

        List<Posting> postings = List.of(
                Posting.of("2026-02-03", "Expenses:Food", 98.0),
                Posting.of("1999-12-31", "Expens:Food", 0),
                Posting.of("2026-02-20", "Expenses:Rent", -950.0),
                Posting.of("2026-03-01", "Assets:Bank", 2_000_000));
        for (Posting p : postings) {
            List<String> problems = POSTING.check(p);
            System.out.println(p.date() + " " + p.account()
                    + (problems.isEmpty() ? ": ok" : ":"));
            problems.forEach(problem ->
                    System.out.println("    " + problem));
        }
```

```text id="posting-out" output-of="postingrules"
2026-02-03 Expenses:Food: ok
1999-12-31 Expens:Food:
    account: unknown account type
    amount: must not be zero
    date: before 2000
2026-02-20 Expenses:Rent:
    an expense must be positive
2026-03-01 Assets:Bank:
    amount: suspiciously large
```

</details>

The first posting, a food expense of 98, passes every rule. The second has three problems at once: its account `Expens:Food` has an unknown type, its amount is zero, and its date is before 2000. Each message carries the name of the field it concerns. The positive-expense rule does not fire for it, because the misspelt account does not start with `Expenses`. The third posting, rent of `-950.0` booked to an expense account, breaks only that rule, and the fourth, an amount of two million, is flagged as suspiciously large. A validation method written with `if` statements would either stop at the first problem or need a list passed through every check by hand.

The library obeys two laws that make it safe to restructure. `valid()` is a neutral element for `and`, and `and` is associative, because both reduce to joining lists of messages. Rules can therefore be grouped and regrouped freely, and `all` can start its fold from `valid()`. Property-based tests can check both laws for random rules and values, the same way as the composition laws. The chapter on [errors as values](/errors-as-values#validation) returns to this design as the `Validation` type, where it meets the other ways of representing failure.

<Quiz id="q8" />

## Exercise: allOf and anyOf {#exercise}

**Problem.** Write two static methods, `allOf` and `anyOf`, that take a `List<Predicate<T>>` and return one predicate: `allOf` accepts a value when every predicate in the list accepts it, and `anyOf` when at least one does. What should each return for an empty list?

> [!SOLUTION] Show solution
>
> 1. Treat each method as a fold, like the pipeline of functions. `allOf` joins the predicates with `Predicate::and`, and `anyOf` joins them with `Predicate::or`.
> 2. A fold needs a starting value that changes nothing when it is combined. For `and`, that is the predicate that accepts everything, `x -> true`, since $\mathit{true} \land p = p$. For `or`, it is the predicate that rejects everything, `x -> false`, since $\mathit{false} \lor p = p$.
> 3. So `allOf` is the stream of predicates reduced from `x -> true` with `Predicate::and`, and `anyOf` is the same stream reduced from `x -> false` with `Predicate::or`.
> 4. For an empty list the folds return their starting values: `allOf` of nothing accepts every value, and `anyOf` of nothing accepts none. This matches the logic of "all" and "some": every element of an empty list passes any test, and no element of it does.
> 5. Short-circuiting is kept. `p1.and(p2).and(p3)` stops at the first predicate that fails, exactly like a chain of `&&`.

Comparators are the richest combinator library in the JDK, and the [next chapter](/comparators-the-functional-way#keys) builds sort orders from key extractors, `thenComparing` and `reversed` in the same style.
