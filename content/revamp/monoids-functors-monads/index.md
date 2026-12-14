---
title: "The Patterns Behind the Types: Monoids, Functors and Monads"
slug: "monoids-functors-monads"
date: "2026-12-14"
updated: "2026-12-14"
description: "Reduce, map and flatMap follow three small patterns with names and laws: monoids, functors and monads, joined by applicatives for independent steps. This chapter shows each pattern in JDK code, states its laws, shows where Optional bends them, explains why Java cannot write one Functor interface, and turns the laws into property tests."
tags: [java, functional-programming, monoids, functors, monads, applicatives, higher-kinded-types, property-based-testing]
series: "Java"
series_order: 60
teaches: [monoids, functors, monads, applicatives, no-higher-kinded-types, laws-as-tests]
mentions: [reduce, reduction-laws, collector-interface, parallel-streams-forkjoin, sink-chain, optional, optional-map-flatmap-filter, result-type, validation-accumulating-errors, completablefuture-composition, function-andthen-compose-identity, currying-and-partial-application, property-based-testing, law-testing, summary-statistics]
prerequisites: [reduce, reduction-laws, map-filter-flatmap, optional, result-type, validation-accumulating-errors, records, sealed-classes, pattern-matching-switch, generic-methods]
merged_from: []
---

Words such as monoid, functor and monad come from abstract algebra and category theory, and many explanations of them start there. This chapter starts from Java code you have already written. You have called `reduce` with an identity, `map` on streams and optionals, `flatMap` to chain steps that may fail, and `Validation` to collect every error in a form. Each of these is an instance of a small pattern with a name, and each pattern comes with a few laws that say when code may be rearranged safely: when a reduction may run in parallel, when two `map` calls may be merged into one, and when a chain of steps may be split into methods.

**Prerequisites:** [reduction with an identity](/stream-terminal-operations#reduce), [map and flatMap on streams](/stream-intermediate-operations#flatmap), [Optional](/optional-done-right), the Result and Validation types of [errors as values](/errors-as-values), and records, sealed interfaces and pattern `switch` from [sealed types](/sealed-types).

## Four maps, one pattern {#same-pattern}

Here is one operation, `map`, applied to four types that otherwise have little in common: a value that may be missing (`Optional`), a sequence of values (`Stream`), a value that will arrive later (`CompletableFuture`), and a value that may be an error. The last one is `Result`, the success-or-failure type of [errors as values](/errors-as-values#result-type), which holds either `Ok(value)` or `Err(error)`.

```java id="four"
        Function<String, Integer> length = String::length;

        Optional<Integer> a = Optional.of("functor").map(length);
        List<Integer> b = Stream.of("map", "it").map(length).toList();
        CompletableFuture<Integer> c = CompletableFuture
                .supplyAsync(() -> "later").thenApply(length);
        Result<Integer, String> d =
                Result.<String, String>ok("fine").map(length);

        System.out.println(a + " " + b + " " + c.join() + " " + d);
```

Each call takes the same function from `String` to `Integer` and applies it inside the container. The program prints `Optional[7] [3, 2] 5 Ok[value=4]`: "functor" has 7 letters, "map" and "it" have 3 and 2, "later" has 5 and "fine" has 4. Each result has the same kind of container as the input. `CompletableFuture` is the composable form of the [Future](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#futures) of the executor framework: `supplyAsync` runs a task in the background, `thenApply` applies a function to its result when it arrives, and `join` waits for that result. [CompletableFuture: asynchronous pipelines](/completablefuture-async-pipelines) covers it in full.

None of these results is surprising. Once you know the pattern, a new type that follows it, such as the parsers of the [parser combinator case study](/parser-combinators), needs no new intuition. Names for such patterns help in three ways.

- **Vocabulary.** Saying that `Result` is a monad tells a colleague that it has a `flatMap`, how that `flatMap` chains steps, and what it does on failure.
- **Laws.** Each pattern comes with rules, such as "two `map` calls equal one `map` of the composed function". The rules are what make refactorings safe and parallel reductions correct.
- **Design.** When you write your own type, the patterns tell you which operations it should have and how they must behave.

The chapter takes the patterns in this order: monoids combine values, functors transform values inside a context, monads chain computations that each produce a context, and applicatives combine computations that do not depend on one another.

## Monoids: combining with an identity {#monoids}

A **monoid** is a type with an operation that combines two values into one, and a special value that the operation leaves unchanged. Integers with `+` and 0 form a monoid, since $0 + a = a + 0 = a$. So do integers with `*` and 1, strings with concatenation and `""`, and lists with appending and the empty list. [Reduction](/stream-terminal-operations#laws) met the idea as the requirement for a correct `reduce`. The JDK never names the pattern, but it uses it everywhere: `String.join`, `Collectors.joining` and `reduce("", String::concat)` compute the same string because they use the same monoid. The first two are optimized ways of reducing with `""` and concatenation.

<details><summary>Three ways to join strings, and a sum</summary>

```java id="jdk"
        List<String> words = List.of("mon", "o", "id");
        int total = Stream.of(1, 2, 3, 4).reduce(0, Integer::sum);
        String glued = String.join("", words);
        String joined = words.stream().collect(Collectors.joining());
        String viaReduce = words.stream().reduce("", String::concat);
        System.out.println(total + " " + glued + " " + joined
                           + " " + viaReduce);
```

```text id="jdk-out" output-of="monoiddemo"
10 monoid monoid monoid
```

</details>

Written as a Java interface, a monoid is two methods, `empty` and `combine`:

```java id="monoid"
/** An associative operation with an identity element. */
public interface Monoid<T> {
    T empty();

    T combine(T a, T b);

    static <T> Monoid<T> of(T empty, BinaryOperator<T> combine) {
        record Simple<T>(T empty, BinaryOperator<T> op)
                implements Monoid<T> {
            public T combine(T a, T b) { return op.apply(a, b); }
        }
        return new Simple<>(empty, combine);
    }

    /** Combines from left to right, as a sequential stream does. */
    default T concat(List<T> values) {
        T acc = empty();
        for (T v : values) {
            acc = combine(acc, v);
        }
        return acc;
    }
```

The static factory `of` builds a monoid from an identity and an operator. A local record (records arrived in Java 16) is enough for the implementation, because a monoid is only data: a value and a function. The default method `concat` combines a list from left to right, starting from `empty()`, exactly as a sequential stream reduces. For an empty list the loop does not run and the result is the identity, so the empty case needs no special code.

The usual instances are one-liners, and two of them are less obvious. `endo` is the monoid of functions from a type to itself under composition, with `Function.identity()` as its identity, so combining a list of steps builds a pipeline. `merge` builds a monoid on maps out of a monoid on their values: combining two maps keeps every key and combines the values under keys that appear in both. Monoids compose, so you build the ones you need from simple ones.

<details><summary>The instances and a demonstration</summary>

```java id="instances"
    static Monoid<Integer> sum() { return of(0, Integer::sum); }

    static Monoid<Integer> product() { return of(1, (a, b) -> a * b); }

    static Monoid<Integer> max() {
        return of(Integer.MIN_VALUE, Math::max);
    }

    static Monoid<String> string() { return of("", String::concat); }

    static <T> Monoid<List<T>> list() {
        return of(List.of(), (a, b) -> {
            var all = new ArrayList<T>(a);
            all.addAll(b);
            return List.copyOf(all);
        });
    }

    static <T> Monoid<Function<T, T>> endo() {
        return of(Function.identity(), Function::andThen);
    }

    /** Maps merge key by key, combining clashing values with m. */
    static <K, V> Monoid<Map<K, V>> merge(Monoid<V> m) {
        return of(Map.of(), (a, b) -> {
            var all = new HashMap<K, V>(a);
            b.forEach((k, v) -> all.merge(k, v, m::combine));
            return Map.copyOf(all);
        });
    }
```

```java id="instances-demo"
        var ints = List.of(3, 1, 4, 1, 5);
        System.out.println(Monoid.sum().concat(ints) + " "
                + Monoid.product().concat(ints) + " "
                + Monoid.max().concat(ints) + " "
                + Monoid.max().concat(List.of()));
        System.out.println(Monoid.<Integer>list().concat(
                List.of(List.of(1, 2), List.of(), List.of(3))));

        List<Function<Integer, Integer>> steps =
                List.of(x -> x + 1, x -> x * 10, x -> x - 3);
        Function<Integer, Integer> all =
                Monoid.<Integer>endo().concat(steps);
        System.out.println(all.apply(4));

        var monday = Map.of("rent", 900, "food", 40);
        var tuesday = Map.of("food", 25, "books", 30);
        var week = Monoid.<String, Integer>merge(Monoid.sum())
                .concat(List.of(monday, tuesday));
        System.out.println(week.get("rent") + " " + week.get("food")
                           + " " + week.get("books"));
```

```text id="instances-out" output-of="monoiddemo"
14 60 5 -2147483648
[1, 2, 3]
47
900 65 30
```

</details>

Applied to the list 3, 1, 4, 1, 5, the sum monoid gives 14, the product monoid 60 and the max monoid 5. The max monoid uses `Integer.MIN_VALUE` as its identity, so for an empty list it returns $-2^{31} = -2147483648$. The steps `x -> x + 1`, `x -> x * 10` and `x -> x - 3` combined with `endo` give one function, which maps 4 to $(4 + 1) \cdot 10 - 3 = 47$. Merging Monday's expenses (rent 900, food 40) with Tuesday's (food 25, books 30) under the sum monoid gives rent 900, food $40 + 25 = 65$ and books 30.

> [!DEFINITION] The monoid laws
> A monoid is a type $T$ with an operation $\oplus$ and an element $e$ such that, for all $a$, $b$ and $c$ in $T$,
>
> $$
> \begin{aligned}
> &e \oplus a = a = a \oplus e\\
> &\quad\text{(identity)}\\
> &(a \oplus b) \oplus c = a \oplus (b \oplus c)\\
> &\quad\text{(associativity)}
> \end{aligned}
> $$

Associativity says that the grouping does not matter, so a long combination $a_1 \oplus a_2 \oplus \cdots \oplus a_n$ needs no parentheses and may be computed left to right, right to left, or in halves on different threads. The identity says what the combination of nothing is. Neither law says anything about order: $a \oplus b$ need not equal $b \oplus a$, and string concatenation is a monoid where it does not. A monoid that is also commutative may be combined in any order as well, which unordered parallel streams exploit.

The identity also explains why `Stream.max` returns an `Optional`. The max monoid on `int` has an identity only because `int` has a smallest value. `Stream.max` works with any `Comparator`, and most types have no smallest value: `BigInteger` has none, so `max` on it has no identity, and for an empty stream there is no value to return. Even `IntStream.max` returns an `OptionalInt`, because the answer `Integer.MIN_VALUE` for an empty stream could not be told apart from a stream whose largest element really is `Integer.MIN_VALUE`. The same holds for `reduce` with an operator and no identity, which returns an `Optional` for exactly that reason.

> [!DEEPER] Going deeper
> Overflow does not break the sum and product monoids on `int`. Java's `int` arithmetic wraps around modulo $2^{32}$, and addition and multiplication modulo $2^{32}$ are associative, so `Integer.MAX_VALUE + 1 - 1` gives the same result in either grouping although the intermediate sum overflows. The laws hold, and the property tests at the end of the chapter confirm it on random `int` values. Subtraction, by contrast, is not associative, since $(8 - 4) - 2 = 2$ but $8 - (4 - 2) = 6$, and 0 is an identity for it only on the right. `boolean` with `&&` and `true` is a monoid, and so is `boolean` with `||` and `false`. Set intersection is associative, but its identity would be the set of all values, which a `Set<String>` cannot hold. An associative operation without an identity is called a **semigroup**; `max` on `BigInteger` is another one, and `reduce` without an identity is the reduction of a semigroup.

<Quiz id="q1" />

### Associativity is what parallelism needs {#associativity}

A sequential stream reduces from left to right. A [parallel stream](/parallel-streams#how-parallel) splits its input, reduces the parts, and combines the partial results in a grouping that depends on how the input was split. The default method `concatBalanced` imitates that by combining the two halves of the list recursively. For a lawful monoid it gives the same answer as `concat`. For an operation that is not associative it may give a different one.

<details><summary>Combining halves first</summary>

```java id="balanced"
    /** Combines halves first, as a parallel stream may. */
    default T concatBalanced(List<T> values) {
        return switch (values.size()) {
            case 0 -> empty();
            case 1 -> values.getFirst();
            default -> {
                int mid = values.size() / 2;
                var left = values.subList(0, mid);
                var right = values.subList(mid, values.size());
                yield combine(concatBalanced(left),
                        concatBalanced(right));
            }
        };
    }
```

</details>

The classic trap is the average. Averaging two partial averages looks like a reasonable way to combine results, but it gives each half the same weight however many values it holds. Take 2, 4 and 9, whose true mean is $(2 + 4 + 9)/3 = 5$.

- From the left, the average of 2 and 4 is 3, and the average of 3 and 9 is 6.
- In halves, `concatBalanced` splits the list into [2] and [4, 9]. The average of 4 and 9 is 6.5, and the average of 2 and 6.5 is 4.25.

Neither answer is the mean. The cure is to combine something that is a monoid and to compute the average at the end. A running mean that carries a sum and a count can be combined exactly:

```java id="mean"
/** A running mean that carries enough data to be combined. */
public record Mean(double sum, long count) {
    public static final Mean EMPTY = new Mean(0, 0);
    public static final Monoid<Mean> MONOID =
            Monoid.of(EMPTY, Mean::plus);

    public static Mean of(double x) { return new Mean(x, 1); }

    public Mean plus(Mean other) {
        return new Mean(sum + other.sum, count + other.count);
    }

    public double value() {
        return count == 0 ? Double.NaN : sum / count;
    }
}
```

`Mean.of(x)` is the mean of one value, `plus` adds sums and counts, and `value` divides at the end. `EMPTY`, with sum 0 and count 0, is the identity, and its `value` is `NaN`, since an empty set of numbers has no mean. Adding sums and counts is associative, so every grouping of 2, 4 and 9 reaches sum 15 and count 3, and $15 / 3 = 5$ (Figure 1).

![Three panels. Left to right: 2 and 4 average to 3, then 3 and 9 average to 6. Halves first: 4 and 9 average to 6.5, then 2 and 6.5 average to 4.25. With Mean: the pairs (2, 1), (4, 1) and (9, 1) combine into (6, 2) and then (15, 3), or into (13, 2) and then (15, 3), so both groupings give 15 / 3 = 5.](figures/fold-groupings.svg)

*Figure 1. Averaging averages depends on the grouping. Carrying a sum and a count does not, because adding pairs is associative.*

The demo program averages 2, 4 and 9 both ways, groups a floating-point sum two ways, and lets a real parallel stream reduce one million `Mean` values through `collector()`, which is `Collectors.reducing` with the monoid's identity and operation. The parallel result is exact: the mean of the numbers 1 to 1,000,000 is $(1 + 1\,000\,000)/2 = 500000.5$.

<details><summary>The demonstration and everything the program prints</summary>

```java id="average"
        BinaryOperator<Double> average = (a, b) -> (a + b) / 2;
        var xs = List.of(2.0, 4.0, 9.0);
        System.out.println("left     " + xs.stream().reduce(average)
                .orElseThrow());
        System.out.println("balanced " + average.apply(2.0,
                average.apply(4.0, 9.0)));

        var means = xs.stream().map(Mean::of).toList();
        System.out.println("Mean     "
                + Mean.MONOID.concat(means).value() + " "
                + Mean.MONOID.concatBalanced(means).value());
        System.out.println(((0.1 + 0.2) + 0.3) + " "
                           + (0.1 + (0.2 + 0.3)));
        Mean big = IntStream.rangeClosed(1, 1_000_000).parallel()
                .mapToObj(Mean::of)
                .collect(Mean.MONOID.collector());
        System.out.println(big.count() + " values, mean "
                           + big.value());
```

```java id="collector"
    /** Every monoid is a collector, and a parallel-safe one. */
    default Collector<T, ?, T> collector() {
        return Collectors.reducing(empty(), this::combine);
    }
```

```text id="monoid-out" output-of="monoiddemo"
10 monoid monoid monoid
14 60 5 -2147483648
[1, 2, 3]
47
900 65 30
left     6.0
balanced 4.25
Mean     5.0 5.0
0.6000000000000001 0.6
1000000 values, mean 500000.5
```

</details>

The line `0.6000000000000001 0.6` is a warning about `double`. Floating-point addition rounds after every step, so it is only approximately associative: $(0.1 + 0.2) + 0.3$ gives `0.6000000000000001` while $0.1 + (0.2 + 0.3)$ gives `0.6` ([rounding](/know-your-floats-better#rounding) explains why). A parallel sum of doubles may therefore differ from the sequential sum in its last digits. That is usually acceptable, and it is why the property tests in [laws as tests](#laws-as-tests) check `Mean` with whole numbers, for which `double` addition is exact.

Making a result combinable by carrying more information is the most useful idea in this section. An average needs a sum and a count; a variance needs a sum of squares as well; "the top three" needs the top three of each part. `IntSummaryStatistics` is a monoid of this kind, and so is every collector, whose supplier gives the identity and whose combiner is the operation, as [writing your own collectors](/custom-collectors#monoids) shows.

<Quiz id="q2" />

## Functors: mapping inside a context {#functors}

Go back to the four `map` calls at the start of the chapter. Each type wraps its values in a context: possible absence for `Optional`, multiplicity for `Stream`, latency for `CompletableFuture`, possible failure for `Result`. (`Optional`, a box that holds one value or none, has its own chapter, [Optional done right](/optional-done-right).) `map` applies a plain function to the values and leaves the context as it is. It never turns an empty `Optional` into a full one, changes the length of a stream, or turns an error into a success. Mapping `String::length` over an empty `Optional`, an empty stream and `Result.err("no file")` prints `Optional.empty [] Err[error=no file]`.

<details><summary>Mapping over empty and failed values</summary>

```java id="shape"
        Optional<Integer> none = Optional.<String>empty().map(length);
        List<Integer> nothing = Stream.<String>empty().map(length)
                .toList();
        Result<Integer, String> failed =
                Result.<String, String>err("no file").map(length);
        System.out.println(none + " " + nothing + " " + failed);
```

```text id="functor-out" output-of="functordemo"
Optional[7] [3, 2] 5 Ok[value=4]
Optional.empty [] Err[error=no file]
```

</details>

A type with such a `map` is called a **functor**. On `CompletableFuture` the method is called `thenApply`, and it is the same operation: when the value arrives, apply the function to it. "Leaves the context as it is" is made precise by two laws.

> [!DEFINITION] The functor laws
> For every value $m$ of the functor type and all functions $f$ and $g$,
>
> $$
> \begin{aligned}
> &m.\mathrm{map}(x \to x) = m\\
> &\quad\text{(identity)}\\
> &m.\mathrm{map}(f).\mathrm{map}(g) = {}\\
> &m.\mathrm{map}(f.\mathrm{andThen}(g))\\
> &\quad\text{(composition)}
> \end{aligned}
> $$

The identity law says that `map` changes nothing but the values: no filtering, no reordering, no extra effects. The composition law says that mapping twice equals mapping once with the composed function. Read from right to left, it is a refactoring you make without a second thought, splitting one big lambda into two named steps. Read from left to right, it is an optimization called **fusion**: a stream runs two `map` stages in a single pass over the data, passing each element through both functions in turn ([the sink chain](/stream-internals#sink-chain) shows how). Both directions are correct only because the law holds.

Laws are claims about all values and all functions, which is the shape of a property test. The jqwik library generates random optionals, and also random pure functions, which return equal outputs for equal inputs as the laws assume. The chapter's tests check both laws for `Optional`, for `Stream` (by comparing the lists that the streams produce, since streams themselves cannot be compared), for `Result`, for `Validation`, and for `CompletableFuture` (by comparing the joined values). All of them pass, with one caveat for `Optional` that [where the JDK bends the laws](#law-breaks) explains.

<details><summary>The functor laws for Optional as properties</summary>

```java id="functor-laws"
    @Property
    void optionalIdentity(@ForAll Optional<Integer> o) {
        assertThat(o.map(x -> x)).isEqualTo(o);
    }

    @Property
    void optionalComposition(
            @ForAll Optional<Integer> o,
            @ForAll("functions") UnaryOperator<Integer> f,
            @ForAll("functions") UnaryOperator<Integer> g) {
        assertThat(o.map(f).map(g)).isEqualTo(o.map(f.andThen(g)));
    }

    /** Random, but pure: equal inputs always give equal outputs. */
    @Provide
    Arbitrary<UnaryOperator<Integer>> functions() {
        return Functions.function(UnaryOperator.class)
                .returning(Arbitraries.integers());
    }
```

</details>

<Quiz id="q3" />

## Monads: chaining steps that return a context {#monads}

Functors apply functions that return plain values. Real code is full of functions that return a value in a context: a lookup that may find nothing, a parse that may fail, a call that answers later. The next program has three such steps, each returning an `Optional`. `parseId` turns a string of digits into a number, `user` looks the number up in a map that holds user 1, ada, and user 2, alan, and `email` looks a name up in a map that knows only ada's address, ada@example.org.

<details><summary>The three steps</summary>

```java id="steps"
    static Optional<Integer> parseId(String s) {
        return s.matches("\\d+") ? Optional.of(Integer.parseInt(s))
                                 : Optional.empty();
    }

    static Optional<String> user(int id) {
        return Optional.ofNullable(USERS.get(id));
    }

    static Optional<String> email(String name) {
        return Optional.ofNullable(EMAILS.get(name));
    }
```

</details>

Chaining these steps with `map` does not work, because the contexts pile up. The expression `parseId("1").map(MonadDemo::user)` has the type `Optional<Optional<String>>` and prints `Optional[Optional[ada]]`. `flatMap` maps and then flattens the two layers into one, so the same chain written with `flatMap` prints `Optional[ada]` (Figure 2).

![Top row: Optional containing 1, an arrow labelled map(user), and an Optional box containing a second Optional box containing ada. Bottom row: Optional containing 1, an arrow labelled flatMap(user), and a single Optional box containing ada, with a note that flatMap is map followed by flattening the two layers into one.](figures/map-vs-flatmap.svg)

*Figure 2. Mapping a step that returns an Optional nests the boxes. flatMap removes the extra layer.*

A type with such a `flatMap`, together with a way to put a plain value into the context, is a **monad**. The operation that puts a value in is usually called unit: `Optional.of`, `Stream.of`, `CompletableFuture.completedFuture` and `Result.ok`. The same chain of three dependent steps can be written for all four types. The `Result` steps (`parseIdR`, `userR` and `emailR`, in the same file) say why they failed. The futures run the lookups asynchronously, with [`thenCompose`](/completablefuture-async-pipelines#compose) as their `flatMap`. The stream version fans out over two teams and their members.

```java id="chains"
        for (String input : List.of("1", "2", "x")) {
            Optional<String> o = parseId(input)
                    .flatMap(MonadDemo::user)
                    .flatMap(MonadDemo::email);
            Result<String, String> r = parseIdR(input)
                    .flatMap(MonadDemo::userR)
                    .flatMap(MonadDemo::emailR);
            System.out.println(input + ": " + o + "  " + r);
        }

        String viaFutures = CompletableFuture.completedFuture(1)
                .thenCompose(MonadDemo::userAsync)
                .thenCompose(MonadDemo::emailAsync)
                .join();
        List<String> viaStreams = Stream.of("core", "docs")
                .flatMap(team -> TEAMS.get(team).stream())
                .flatMap(name -> email(name).stream())
                .toList();
        System.out.println(viaFutures + " " + viaStreams);
```

<details><summary>What the program prints</summary>

```text id="chains-out" output-of="monaddemo"
Optional[Optional[ada]] Optional[ada]
1: Optional[ada@example.org]  Ok[value=ada@example.org]
2: Optional.empty  Err[error=no email for alan]
x: Optional.empty  Err[error=not an id: x]
ada@example.org [ada@example.org, ada@example.org]
```

</details>

The code has the same shape for all four types, and each type decides what "and then" means: stop at the first empty step, stop at the first error and keep it, wait for the previous step, or run the next step once for every element. For the input "1" every step succeeds and both chains end with ada's address. For "2" the user is alan, who has no address, so the `Optional` chain ends empty and the `Result` chain ends with `Err[error=no email for alan]`. For "x" the first step already fails, and the later steps never run (Figure 3). The stream finds ada through both teams, so it lists her address twice.

![Three rows, one per input. Input 1: parseId, user and email all succeed; Optional gives Optional[ada@example.org] and Result gives Ok[value=ada@example.org]. Input 2: parseId and user succeed, email fails; Optional gives Optional.empty and Result gives Err[error=no email for alan]. Input x: parseId fails and the other two steps are skipped; Optional gives Optional.empty and Result gives Err[error=not an id: x].](figures/chain-outcomes.svg)

*Figure 3. The same three-step chain for three inputs. A failed step ends the chain, and Result also says which step failed.*

This is the whole idea of a monad: a **programmable semicolon**, which sequences steps and lets the type decide what happens between them. For `Result` the decision takes two lines of a pattern `switch` (final in Java 21): an `Ok` passes its value to the next step, and an `Err` is copied through without calling the step. [Working with results](/errors-as-values#working-with-results) shows the code.

> [!DEFINITION] The monad laws
> Write $\mathit{unit}$ for the function that puts a plain value into the context. For every value $a$, every monadic value $m$, and all functions $f$ and $g$ that return monadic values,
>
> $$
> \begin{aligned}
> &\mathit{unit}(a).\mathrm{flatMap}(f) = f(a)\\
> &\quad\text{(left identity)}\\
> &m.\mathrm{flatMap}(\mathit{unit}) = m\\
> &\quad\text{(right identity)}\\
> &m.\mathrm{flatMap}(f).\mathrm{flatMap}(g) = {}\\
> &m.\mathrm{flatMap}(x \to f(x).\mathrm{flatMap}(g))\\
> &\quad\text{(associativity)}
> \end{aligned}
> $$

The identity laws say that unit adds no effect of its own: it is the "do nothing" step, as adding 0 is for integers. Associativity says that a chain of steps can be grouped either way, so you can move the last two steps of a chain into a method of their own without changing what the chain does. Every monad is also a functor, because `map` can be written with `flatMap` and unit:

$$
m.\mathrm{map}(f) = m.\mathrm{flatMap}(x \to \mathit{unit}(f(x)))
$$

The laws translate directly into properties. For `Result`, a small interface `Step` stands for a random function that returns a `Result`, and each law becomes one test method.

<details><summary>The monad laws for Result as properties</summary>

```java id="monad-laws"
    /** A random step that may fail. */
    interface Step
            extends Function<Integer, Result<Integer, String>> { }

    @Property
    void resultLeftIdentity(@ForAll int a, @ForAll("steps") Step f) {
        assertThat(Result.<Integer, String>ok(a).flatMap(f))
                .isEqualTo(f.apply(a));
    }

    @Property
    void resultRightIdentity(
            @ForAll("results") Result<Integer, String> m) {
        assertThat(m.flatMap(Result::ok)).isEqualTo(m);
    }

    @Property
    void resultAssociativity(
            @ForAll("results") Result<Integer, String> m,
            @ForAll("steps") Step f, @ForAll("steps") Step g) {
        assertThat(m.flatMap(f).flatMap(g))
                .isEqualTo(m.flatMap(x -> f.apply(x).flatMap(g)));
    }
```

</details>

<Quiz id="q4" />

### Where the JDK bends the laws {#law-breaks}

The JDK's types were designed for practical use, and `Optional` shows it. Its `map` treats a function that returns `null` as a function that returns nothing; the documentation says the result is wrapped as if by `Optional.ofNullable`. That is convenient with methods such as `Map.get`, but it breaks the composition law:

```java id="composition"
        Map<String, String> nicknames = Map.of("robert", "bob");
        Function<String, String> nickname = nicknames::get; // or null
        Function<String, String> orSame =
                s -> s == null ? "(no nickname)" : s;

        var twoSteps = Optional.of("alice").map(nickname).map(orSame);
        var oneStep =
                Optional.of("alice").map(nickname.andThen(orSame));
        System.out.println(twoSteps + " vs " + oneStep);
```

The program prints `Optional.empty` for the two steps and `Optional[(no nickname)]` for the single step. Mapping in two steps loses the value at the first `null`, so `orSame`, which was written to handle `null`, never runs. Mapping once with the composed function hands `null` to `orSame`, which turns it into a value.

The same asymmetry breaks left identity if you take `Optional.ofNullable` as unit. Take a step `describe` that turns its argument into text with `String.valueOf` and wraps it with `Optional.of`. Then `ofNullable(null).flatMap(describe)` is empty, while `describe.apply(null)` is `Optional[null]`, an `Optional` that holds the four-letter string "null". With `Optional.of` as unit the law holds for every value that `of` accepts, and `Optional.of(null)` throws a `NullPointerException`. `flatMap` is strict in the same direction: if its function returns `null` instead of an `Optional`, it throws `NullPointerException`.

`CompletableFuture` makes the opposite choice. For a future, `null` is an ordinary result, so the same two functions composed through `thenApply` agree, and both ways give `(no nickname)`. `thenApply` with a function that itself returns a future nests, exactly as `Optional.map` did, and `thenCompose` flattens. A failure passes through `thenCompose` unchanged, so left identity holds for failing steps too. For a step `fails` that always returns a failed future, `completedFuture(1).thenCompose(fails)` and `fails.apply(1)` both end in the state `FAILED` with the same exception. The program checks that with `state()` and `exceptionNow()`, which `Future` gained in Java 19.

<details><summary>Left identity, futures and failures in code</summary>

```java id="lawbreaks-rest"
        Function<String, Optional<String>> describe =
                s -> Optional.of(String.valueOf(s));
        String missing = null;
        var viaUnit = Optional.ofNullable(missing).flatMap(describe);
        System.out.println(viaUnit + " vs " + describe.apply(missing));
        var viaTwo = CompletableFuture.completedFuture("alice")
                .thenApply(nickname).thenApply(orSame);
        var viaOne = CompletableFuture.completedFuture("alice")
                .thenApply(nickname.andThen(orSame));
        System.out.println(viaTwo.join() + " vs " + viaOne.join());
        Function<String, CompletableFuture<String>> lookup =
                name -> CompletableFuture.supplyAsync(
                        () -> nicknames.getOrDefault(name, name));
        CompletableFuture<CompletableFuture<String>> mapped =
                CompletableFuture.completedFuture("robert")
                        .thenApply(lookup);
        CompletableFuture<String> bound =
                CompletableFuture.completedFuture("robert")
                        .thenCompose(lookup);
        System.out.println(mapped.join().join() + " " + bound.join());
        var boom = new IllegalStateException("boom");
        Function<Integer, CompletableFuture<Integer>> fails =
                i -> CompletableFuture.failedFuture(boom);
        var left =
                CompletableFuture.completedFuture(1).thenCompose(fails);
        var right = fails.apply(1);
        System.out.println(left.state() + " " + right.state() + " "
                + (left.exceptionNow() == right.exceptionNow()));
```

```text id="lawbreaks-out" output-of="lawbreaks"
Optional.empty vs Optional[(no nickname)]
Optional.empty vs Optional[null]
(no nickname) vs (no nickname)
bob bob
FAILED FAILED true
```

</details>

> [!WARNING] Optional.map and null
> Do not rely on a function passed to `Optional.map` ever seeing `null`. If a step can produce nothing, make that explicit by returning an `Optional` and using `flatMap`. Then both refactorings, splitting a `map` and merging two, are safe again, because the functions never meet `null` at all.

Streams are lawful as far as they can be compared, and the stream laws in the tests compare the lists that the streams produce. A `Stream` object is a one-shot pipeline rather than a value, and it has no meaningful `equals`.

<Quiz id="q5" />

## Applicatives: combining independent results {#applicatives}

A monadic chain is sequential. Each step receives the result of the previous one, so it cannot start, or even be chosen, before that result exists. Many computations are not like that. Checking a sign-up form, a smaller version of the one in [errors as values](/errors-as-values#validation), involves three checks that do not depend on one another: the name must not be blank, the age must be at least 18, and the email must contain `@`. Each check returns a `Result`, and `checked` turns a `Result` into a `Validation`.

<details><summary>The three checks</summary>

```java id="checks"
    static Result<String, String> name(String s) {
        return s.isBlank() ? Result.err("name is blank") : Result.ok(s);
    }

    static Result<Integer, String> age(int n) {
        return n >= 18 ? Result.ok(n) : Result.err("too young: " + n);
    }

    static Result<String, String> email(String s) {
        return s.contains("@") ? Result.ok(s)
                               : Result.err("bad email: " + s);
    }

    static <T> Validation<String, T> checked(Result<T, String> r) {
        return r.fold(Validation::valid, Validation::invalid);
    }
```

</details>

Chaining the checks with `flatMap` works, but it stops at the first failure, because a monad cannot know that the later steps did not need the earlier results. A user who filled in all three fields wrongly learns about one mistake per attempt. `Validation`, the type from [errors as values](/errors-as-values#validation) that holds either a value or a list of errors, has an operation that knows the checks are independent. `Validation.map2` combines two validations with a function of two arguments. If both are valid it applies the function, and otherwise it keeps the errors of both.

<details><summary>Validation and its map2</summary>

```java id="validation"
public sealed interface Validation<E, T> {
    record Valid<E, T>(T value) implements Validation<E, T> {
        public Valid { Objects.requireNonNull(value); }
    }
    record Invalid<E, T>(List<E> errors) implements Validation<E, T> {
        public Invalid {
            errors = List.copyOf(errors);
            if (errors.isEmpty()) {
                throw new IllegalArgumentException("no errors");
            }
        }
    }

    static <E, T> Validation<E, T> valid(T value) {
        return new Valid<>(value);
    }

    static <E, T> Validation<E, T> invalid(E error) {
        return new Invalid<>(List.of(error));
    }

    default <U> Validation<E, U> map(
            Function<? super T, ? extends U> f) {
        return switch (this) {
            case Valid<E, T>(var v) -> new Valid<>(f.apply(v));
            case Invalid<E, T>(var es) -> new Invalid<>(es);
        };
    }

    /** Combines two independent checks, keeping the errors of both. */
    static <E, A, B, R> Validation<E, R> map2(
            Validation<E, A> va, Validation<E, B> vb,
            BiFunction<? super A, ? super B, ? extends R> f) {
        return switch (va) {
            case Valid<E, A>(var a) -> vb.map(b -> f.apply(a, b));
            case Invalid<E, A>(var ea) -> switch (vb) {
                case Valid<E, B> ok -> new Invalid<>(ea);
                case Invalid<E, B>(var eb) ->
                        new Invalid<>(concat(ea, eb));
            };
        };
    }

}
```

</details>

A third argument needs no new machinery. `map3` first combines two validations into a validation of a function that waits for the third value, `c -> f.apply(a, b, c)`, and then applies that function with `map2` once more, using `Function::apply` to combine. This is [currying](/composing-functions#currying) put to work.

<details><summary>map3 built from map2</summary>

```java id="map3"
    interface Function3<A, B, C, R> { R apply(A a, B b, C c); }

    static <E, A, B, C, R> Validation<E, R> map3(
            Validation<E, A> va, Validation<E, B> vb,
            Validation<E, C> vc, Function3<A, B, C, R> f) {
        Validation<E, Function<C, R>> partial =
                Validation.map2(va, vb,
                        (a, b) -> c -> f.apply(a, b, c));
        return Validation.map2(partial, vc, Function::apply);
    }
```

</details>

With `map3` the form is checked both ways. The name is a single space, the age is 15 and the email is "ada":

```java id="form"
        String n = " ";
        int a = 15;
        String e = "ada";

        Result<Signup, String> firstError = name(n).flatMap(x ->
                age(a).flatMap(y ->
                email(e).map(z -> new Signup(x, y, z))));

        Validation<String, Signup> allErrors = map3(
                checked(name(n)), checked(age(a)), checked(email(e)),
                Signup::new);

        System.out.println(firstError);
        System.out.println(allErrors);
        System.out.println(map3(checked(name("Ada")), checked(age(36)),
                checked(email("ada@example.org")), Signup::new));
```

```text id="form-out" output-of="applicativedemo"
Err[error=name is blank]
Invalid[errors=[name is blank, too young: 15, bad email: ada]]
Valid[value=Signup[name=Ada, age=36, email=ada@example.org]]
```

The `flatMap` chain reports only that the name is blank. The `map3` version runs all three checks and reports all three errors, and valid input (Ada, 36, ada@example.org) produces the `Signup` record (Figure 4).

![Two panels for the same form with a blank name, age 15 and email ada. Top, the flatMap chain: the name check fails, the age and email checks are greyed out as never run, and the result is Err[error=name is blank]. Bottom, map3: all three checks run and fail, and their errors are joined into Invalid with the list name is blank, too young: 15, bad email: ada.](figures/first-vs-all-errors.svg)

*Figure 4. A monadic chain stops at the first error. An applicative combination runs every independent check and keeps every error.*

Other types have the same operation under other names. [`thenCombine`](/completablefuture-async-pipelines#combine) is `map2` for futures. Because neither future depends on the other, both can run at the same time (here `supplyAsync` has started both before `thenCombine` is called), and `thenCombine` applies the function once both have completed: a price of 120 and an exchange rate of 0.92 combine to $120 \times 0.92 = 110.4$. `Optional` has no `map2`, but one can be written with `flatMap` and `map`, since every monad gives an applicative. Applied to `Optional[2]` and `Optional[3]` with `Integer::sum` it gives `Optional[5]`, and with an empty second argument it gives an empty `Optional`. For streams, combining every element of one with every element of another gives all combinations, so the sizes S and M with the colours red and blue give four variants.

<details><summary>map2 for Optional, thenCombine and all combinations</summary>

```java id="optional-map2"
    static <A, B, R> Optional<R> map2(Optional<A> oa, Optional<B> ob,
            BiFunction<? super A, ? super B, ? extends R> f) {
        return oa.flatMap(a -> ob.map(b -> f.apply(a, b)));
    }
```

```java id="others"
        CompletableFuture<Integer> price =
                CompletableFuture.supplyAsync(() -> 120);
        CompletableFuture<Double> rate =
                CompletableFuture.supplyAsync(() -> 0.92);
        System.out.println(price.thenCombine(rate, (p, r) -> p * r)
                .join());

        System.out.println(map2(Optional.of(2), Optional.of(3),
                Integer::sum) + " " + map2(Optional.of(2),
                Optional.<Integer>empty(), Integer::sum));

        System.out.println(Stream.of("S", "M")
                .flatMap(size -> Stream.of("red", "blue")
                        .map(colour -> size + "/" + colour))
                .toList());
```

```text id="others-out" output-of="applicativedemo"
110.4
Optional[5] Optional.empty
[S/red, S/blue, M/red, M/blue]
```

</details>

> [!DEFINITION] Applicatives sit between functors and monads
> A functor maps a function of one argument over one context. An **applicative** maps a function of several arguments over several contexts, which is what `map2`, `map3` and `thenCombine` do. A monad adds dependency: the next context may be computed from the previous value.

Every monad gives an applicative (write `map2` with `flatMap`, as for `Optional` above), but the reverse is false, and that is useful. `Validation` can accumulate errors because it is not used as a monad. A `flatMap` for `Validation` would have to stop at the first `Invalid`, since the next step would need a value that does not exist (the `Validation` of [errors as values](/errors-as-values#validation) has such a `flatMap`, used only for checks that depend on each other). The general rule is to use the least powerful combinator that works: applicatives for independent steps, and monads only where one step truly needs the result of another.

<Quiz id="q6" />

## Why Java cannot write one Functor interface {#no-hkt}

If `Optional`, `Stream`, `CompletableFuture` and `Result` are all functors, why is there no `Functor` interface that they all implement? Because the interface cannot be written in Java. It would need a type parameter that is itself generic: a **type constructor** such as `Optional` without its `<T>`, which takes a type and gives a type. Java has no syntax for that. The declaration `interface HigherKinded<F<?>>` stops `javac` at the inner angle bracket with `> expected`. Nor can an ordinary type parameter be applied to arguments: writing `F<B>` for a type parameter `F` gives `unexpected type`, because `javac` requires a class there and finds a type parameter.

<details><summary>The two attempts and javac's errors</summary>

```java id="hk-src"
// "F is a type constructor, like Optional or List"
interface HigherKinded<F<?>> { }
```

```text id="hk-err" output-of="higherkinded"
HigherKinded.java:6: error: > expected
interface HigherKinded<F<?>> { }
                        ^
```

```java id="atp-src"
interface ApplyTypeParam<F> {
    <A, B> F<B> map(F<A> fa, Function<A, B> f);
}
```

```text id="atp-err" output-of="applytypeparam"
ApplyTypeParam.java:8: error: unexpected type
    <A, B> F<B> map(F<A> fa, Function<A, B> f);
                    ^
  required: class
  found:    type parameter F
  where F is a type-variable:
    F extends Object declared in interface ApplyTypeParam
```

</details>

Languages with **higher-kinded types**, such as Haskell and Scala, allow exactly this and write `map` once for every functor. Java's [generics](/generics-in-java#generic-classes) abstract over types, and they cannot abstract over type constructors. Every Java library that offers these patterns therefore repeats `map` and `flatMap` on each type, as the JDK does.

Libraries that want generic functor code anyway use the witness-type encoding of Yallop and White. The type `F<A>` is represented by an interface `Kind<F, A>`, where `F` is a **witness**: an ordinary type, never instantiated, that stands for the constructor. The functor interface then becomes an ordinary generic interface `Functor<F>`, whose `map` turns a `Kind<F, A>` into a `Kind<F, B>`. Each real type gets a witness (`OptionalW`, `ListW`), a wrapper record that implements `Kind`, and a `narrow` method that casts back. A method such as `lengths` is then written once for every functor. Applied to `Optional.of("kinds")` it gives `Optional[5]`, and applied to the list of "higher", "kinded" and "types" it gives `[6, 6, 5]`.

<details><summary>The witness encoding in full</summary>

```java id="hkt"
    /** Stands for F<A>: F is a "witness" type naming the container. */
    interface Kind<F, A> { }

    interface Functor<F> {
        <A, B> Kind<F, B> map(Kind<F, A> fa,
                              Function<? super A, ? extends B> f);
    }

    enum OptionalW { }         // witness types: never instantiated
    enum ListW { }

    record OptionalKind<A>(Optional<A> value)
            implements Kind<OptionalW, A> {
        static <A> Optional<A> narrow(Kind<OptionalW, A> kind) {
            return ((OptionalKind<A>) kind).value();
        }
    }

    record ListKind<A>(List<A> value) implements Kind<ListW, A> {
        static <A> List<A> narrow(Kind<ListW, A> kind) {
            return ((ListKind<A>) kind).value();
        }
    }

    static final Functor<OptionalW> OPTIONAL = new Functor<>() {
        public <A, B> Kind<OptionalW, B> map(Kind<OptionalW, A> fa,
                Function<? super A, ? extends B> f) {
            return new OptionalKind<B>(OptionalKind.narrow(fa).map(f));
        }
    };

    static final Functor<ListW> LIST = new Functor<>() {
        public <A, B> Kind<ListW, B> map(Kind<ListW, A> fa,
                Function<? super A, ? extends B> f) {
            List<B> mapped = ListKind.narrow(fa).stream()
                    .<B>map(f).toList();
            return new ListKind<>(mapped);
        }
    };

    /** Written once, for any functor. */
    static <F> Kind<F, Integer> lengths(Functor<F> functor,
                                        Kind<F, String> words) {
        return functor.map(words, String::length);
    }

        var fromOptional = lengths(OPTIONAL,
                new OptionalKind<>(Optional.of("kinds")));
        var fromList = lengths(LIST,
                new ListKind<>(List.of("higher", "kinded", "types")));
        Optional<Integer> o = OptionalKind.narrow(fromOptional);
        List<Integer> l = ListKind.narrow(fromList);
        System.out.println(o + " " + l);
```

```text id="hkt-out" output-of="hkt"
Optional[5] [6, 6, 5]
```

</details>

The encoding works, but it has costs: a wrapper around every value, a cast in every `narrow` that fails at run time if some other class implements the same `Kind`, signatures that hide the real types, and compiler messages that mention `Kind<OptionalW, Integer>`. Libraries such as HighJ build a whole hierarchy of functors, applicatives, monads and traversals this way. Most Java code, including Vavr and the JDK itself, prefers to repeat `map` and `flatMap` on each type. For application code that is the right choice. The patterns stay as a shared vocabulary and a set of laws, without an interface that names them.

> [!DEEPER] Going deeper
> The witness encoding comes from Jeremy Yallop and Leo White, "Lightweight Higher-Kinded Polymorphism" (FLOPS 2014), written for OCaml, whose core language has the same limitation: OCaml can abstract over a type constructor only through its module system, which is much heavier to use. Philip Wadler's tutorial "Monads for Functional Programming" (1995) is the classic introduction to monads as a way to structure programs with effects, and Conor McBride and Ross Paterson's "Applicative Programming with Effects" (2008) named applicatives. In Haskell the composition law is relied on so fully that the standard library of the GHC compiler carries a rewrite rule turning `map f . map g` into `map (f . g)`, which is the same fusion that a Java stream performs at run time.

<Quiz id="q7" />

## Laws as tests {#laws-as-tests}

Stating a law is useful only when something checks it. The laws in this chapter say "for all values and all functions", which is the shape of a property test. A helper states the monoid laws once, and each instance needs a short property:

```java id="monoid-laws"
    static <T> void assertMonoid(Monoid<T> m, T a, T b, T c) {
        // identity: empty changes nothing, on either side
        assertThat(m.combine(m.empty(), a)).isEqualTo(a);
        assertThat(m.combine(a, m.empty())).isEqualTo(a);
        // associativity: the grouping does not matter
        assertThat(m.combine(m.combine(a, b), c))
                .isEqualTo(m.combine(a, m.combine(b, c)));
    }

    @Property
    void sumIsAMonoid(@ForAll int a, @ForAll int b, @ForAll int c) {
        assertMonoid(Monoid.sum(), a, b, c);
    }
```

`@Property` tells jqwik to call the method many times with generated arguments, and `@ForAll` marks each generated parameter ([testing functional Java](/testing-functional-java#laws) develops property-based testing in full). The chapter's test suite applies the same helper to the product, maximum, string, list, map-merging and `Mean` monoids. It checks the function monoid point-wise, by applying both sides to a random argument, because functions cannot be compared with `equals`. The functor and monad laws are checked the same way for all four types, which raises the question of what "equal" means for each.

- For `Optional` and `Result`, it is `equals`.
- For streams, it is equality of the lists they produce.
- For futures, it is equality of outcomes: both sides complete with equal values, or both fail with the same cause. The tests generate failed futures too, and the three monad laws hold for them.

Three habits make such tests effective. First, generate functions as well as values: a law that holds for `x -> x + 1` may fail for a function that returns `null` or an empty result, and jqwik's `Functions` builds pure random functions from any generator of results. Second, generate every case of the type, including empty values, errors and failed futures, at sensible frequencies. Third, test your own types first. The JDK's types are what they are, while a `Result`, `Validation` or parser you wrote yourself is where a broken law hides, usually in the error case.

## A glossary of JDK methods {#glossary}

The names in this chapter appear in books, libraries and conference talks. The table translates them into JDK methods you already know. Folds, unfolds and the two morphisms come from [recursion, folds and trampolines](/recursion-folds-and-trampolines#morphisms), and sequence from [results in streams](/errors-as-values#results-in-streams).

| Name in functional programming | In the JDK and in this chapter |
|---|---|
| monoid: empty, combine | `reduce(identity, op)`, `Collectors.reducing`, `String.join`, a collector's supplier and combiner |
| fold, mconcat | `reduce`, `collect`, `Monoid.concat` |
| functor map, fmap | `Optional.map`, `Stream.map`, `thenApply`, `Result.map` |
| unit, pure, return | `Optional.of`, `Stream.of`, `completedFuture`, `Result.ok` |
| bind, flatMap | `Optional.flatMap`, `Stream.flatMap`, `thenCompose`, `Result.flatMap` |
| join, flatten | `flatMap(x -> x)`, `thenCompose(f -> f)` |
| applicative map2, liftA2 | `thenCombine`, `Validation.map2` |
| alternative | `Optional.or` (Java 9) |
| catMaybes | `flatMap(Optional::stream)` |
| mapMaybe | `mapMulti`, or `flatMap` to an `Optional` stream |
| sequence, traverse | `CompletableFuture.allOf` followed by `join`; collecting a list of `Result` values |
| either, catamorphism | `Result.fold`; a `switch` over a sealed type |
| unfold, anamorphism | `Stream.iterate`, `Stream.generate` |
| identity function | `Function.identity()` |
| composition | `andThen`, `compose` |
| product of folds | `Collectors.teeing` |

## Exercise: a variance monoid {#exercise}

**Problem.** A `Stats` record carries a count, a sum and a sum of squares, and its `combine` adds the three fields. Compute the variance of 2, 4 and 9 by combining the partial results for [2] and [4, 9], using the formula variance = (sum of squares / count) − mean². Then explain why a parallel stream that splits the list differently would give the same answer.

> [!SOLUTION] Show solution
>
> 1. Compute each part. The part [2] has count 1, sum 2 and sum of squares 4. The part [4, 9] has count 2, sum $4 + 9 = 13$ and sum of squares $16 + 81 = 97$.
> 2. Combine field by field:
>
>    $$
>    \begin{aligned}
>    \text{count} &= 1 + 2 = 3,\\
>    \text{sum} &= 2 + 13 = 15,\\
>    \text{squares} &= 4 + 97 = 101.
>    \end{aligned}
>    $$
>
> 3. The mean is $15 / 3 = 5$, and the variance is
>
>    $$
>    \frac{101}{3} - 5^2 = \frac{26}{3} \approx 8.67.
>    $$
>
> 4. Adding three fields is associative, and the record with count 0, sum 0 and sum of squares 0 is its identity, so `Stats` is a monoid. Any split of the list and any grouping of the partial results reach the same three totals, and the variance is computed from them only at the end.
> 5. With large or fractional values, the sum-of-squares formula subtracts two nearly equal numbers and loses precision in `double`. Welford's method, shown in [writing your own collectors](/custom-collectors#welford), keeps a running mean instead and is still combinable.

The same building blocks return in the next chapter, [functional design patterns](/functional-design-patterns), where strategies, commands and decorators become functions, and composition replaces much of the classic class machinery.
