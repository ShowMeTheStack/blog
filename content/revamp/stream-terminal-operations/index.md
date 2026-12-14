---
title: "Terminal Operations and Reduction"
slug: "stream-terminal-operations"
date: "2026-12-14"
updated: "2026-12-14"
description: "A terminal operation runs a stream pipeline and decides what comes back. This chapter covers every terminal operation of Stream, from forEach and the matching methods to toList, reduce and collect, and the laws a reduction must obey to stay correct in parallel."
tags: [java, streams, terminal-operations, reduce, collect, reduction, foreach, tolist, short-circuiting, monoid]
series: "Java"
series_order: 38
teaches: [foreach-vs-foreachordered, matching-on-empty-streams, findfirst-vs-findany, count-may-skip-pipeline, three-argument-reduce, mutable-reduction-collect, reduction-laws, stream-iterator-escape-hatch, reduce, stream-tolist-vs-collectors-tolist]
mentions: [optional, collectors-tolist-toset-tomap, joining-collector, collector-interface, spliterator, stream-flags, monoids, parallel-streams-forkjoin, parallel-reduction-correctness, function-andthen-compose-identity, comparator-key-extractors, immutable-and-unmodifiable-views, stream-anti-pattern-gallery, records, bridging-iterators-to-streams]
prerequisites: [intermediate-vs-terminal-ops, laziness-and-short-circuiting, encounter-order, map-filter-flatmap, takewhile-dropwhile]
merged_from: []
---

A stream pipeline does nothing until a terminal operation asks for a result. Writing `words.stream().filter(...).map(...)` only describes the work. The terminal operation at the end pulls the elements through the pipeline and decides what you get back: nothing but side effects, a yes-or-no answer, one element, a count, an array or a list, or any single value built by combining the elements. This chapter goes through all of them. The most flexible one, `collect` with a `Collector`, gets [a chapter of its own](/collectors-in-depth). Here the subject is everything else, and the idea that unites most terminal operations, which is **reduction**.

**Prerequisites:** [your first streams](/do-you-know-java-streams) for the parts of a pipeline, laziness and encounter order, and [intermediate operations](/stream-intermediate-operations) for `filter`, `map`, `limit` and `takeWhile`.

Figure 1 sorts the terminal operations of `Stream` by what they return. The three matching operations and the two finding operations are **short-circuiting**: they may return before they have seen every element, which matters for long and infinite streams.

![The terminal operations of Stream in seven groups by result: no result (forEach, forEachOrdered), a boolean (anyMatch, allMatch, noneMatch), an Optional (findFirst, findAny, min, max, reduce with only an operator), a long (count), an array or list (toArray, toList), any value built by combining (reduce with an identity, collect), and the elements handed back (iterator, spliterator). The matching and finding operations are marked as short-circuiting.](figures/terminal-ops-map.svg)
*Figure 1. The terminal operations of Stream, grouped by what they return. Outlined in orange: the short-circuiting ones.*

<details><summary>Every terminal operation of Stream, listed by the running JDK</summary>

The book program behind this list asks the JDK by reflection for every instance method of `Stream` that does not return a stream, leaving out `close`, `isParallel`, `iterator` and `spliterator`.

```text id="api-out" output-of="terminalapi"
allMatch        Predicate<? super T>
anyMatch        Predicate<? super T>
collect         Collector<? super T, A, R>
collect         Supplier<R>, BiConsumer<R, ? super T>, BiConsumer<R, R>
count
findAny
findFirst
forEach         Consumer<? super T>
forEachOrdered  Consumer<? super T>
max             Comparator<? super T>
min             Comparator<? super T>
noneMatch       Predicate<? super T>
reduce          BinaryOperator<T>
reduce          T, BinaryOperator<T>
reduce          U, BiFunction<U, ? super T, U>, BinaryOperator<U>
toArray
toArray         IntFunction<A[]>
toList
```

</details>

All of these date from Java 8, when streams arrived, except `toList`, which was added in Java 16.

## forEach and forEachOrdered {#foreach}

`forEach` performs an action on every element. `forEach` and `forEachOrdered` are the only terminal operations that exist purely for their side effects. `forEach` makes no promise about order. On a parallel stream several threads process elements as they become available, so the action may run for the third element before the first, and it may run on several threads at the same moment. `forEachOrdered` processes the elements one at a time in encounter order, even on a parallel stream, and gives up some parallelism to do so.

```java id="foreach-src"
        steps.stream()
             .forEach(s -> System.out.println("any:     " + s));
        steps.parallelStream()
             .forEachOrdered(s -> System.out.println("ordered: " + s));
```

With `steps` holding parse, validate and post, both statements print the three steps in that order, once with the prefix `any:` and once with `ordered:`. The first stream is sequential. A sequential `forEach` visits the elements in order in practice, although its specification does not promise it. The second stream is parallel, and there only `forEachOrdered` keeps the order; with `forEach` in its place the three lines could come out in any order and change from run to run.

Two rules follow. An action passed to `forEach` on a parallel stream must be safe to call from several threads at once. And when you want a result, use a terminal operation that returns one. A `forEach` that adds to an outside list or increments an outside counter is the most common mistake in stream code. It breaks as soon as someone makes the stream parallel, and `toList()` or `count()` says the same thing more briefly. The chapter on [stream anti-patterns](/stream-anti-patterns#side-effects) collects more of these.

`list.forEach(...)` called directly on a collection is a different method, `Iterable.forEach`. It is not a stream operation, and on a list it visits the elements in list order.

## Matching: anyMatch, allMatch and noneMatch {#matching}

Matching operations answer a yes-or-no question about the elements, and all three short-circuit. `anyMatch` stops at the first element that matches. `allMatch` stops at the first element that fails the test, and `noneMatch` stops at the first element that passes it.

```java id="matching-src"
        boolean anyFailed = scores.stream().anyMatch(s -> s < 65);
        boolean allPassed = scores.stream().allMatch(s -> s >= 65);
        boolean noPerfect = scores.stream().noneMatch(s -> s == 100);

        Stream<Integer> none = Stream.empty();
        System.out.println(Stream.<Integer>empty().anyMatch(s -> true)
                + " " + Stream.<Integer>empty().allMatch(s -> false)
                + " " + none.noneMatch(s -> true));
```

For the scores 72, 88, 95 and 64 the first three lines give `true false true`: one score is below 65, so not all passed, and no score is 100. The last statement prints `false true true`, and it surprises people the first time.

`anyMatch` on an empty stream is false because there is no element that matches. `allMatch` on an empty stream is true whatever the predicate, even `s -> false`, because there is no element that fails. This is **vacuous truth**, the same logic by which "every unicorn in this room is purple" is true: a claim about every element can only be refuted by an element, and an empty stream has none. `noneMatch` is true for the same reason.

It is the right answer because it keeps simple identities valid for every stream, empty ones included. `allMatch(p)` always equals `!anyMatch(p.negate())`, and `noneMatch(p)` always equals `!anyMatch(p)`. The price is a common bug: a validation such as `orders.stream().allMatch(Order::isValid)` accepts an empty list. If an empty input is an error in your program, check `isEmpty()` separately.

Short-circuiting also explains how much work each call does. For the scores above, `anyMatch(s -> s < 65)` reads all four elements because the only low score comes last, while `noneMatch(s -> s == 100)` must read all four because only a perfect score could settle the question early.

<Quiz id="q1" />

## Finding an element: findFirst, findAny, min and max {#finding}

`findFirst` returns the first element in encounter order and `findAny` returns some element. Both short-circuit, and both return an [`Optional`](/optional-done-right) because the stream may be empty. In the book's example the words are fold, gather, map and reduce. Filtering for words longer than 4 characters, `findFirst` gives `Optional[gather]`, `findAny` gives some element (it reports only that one is present), and a filter for words longer than 10 gives `Optional.empty`.

On a sequential stream `findAny` usually returns the first element too, but it is allowed not to. On a parallel stream it returns whichever match some thread finds first, which is cheaper than coordinating the threads to establish which match comes first. Use `findAny` when any match is as good as another, and `findFirst` when position matters. On a source without an encounter order, such as a `HashSet`, the specification lets `findFirst` return any element (the JDK returns the first one the set's iterator yields, and that order is itself unspecified), so `findFirst` there is no more predictable than `findAny`.

`count`, `min` and `max` complete this group. `count` returns a `long`. `min` and `max` take a `Comparator` ([comparators, the functional way](/comparators-the-functional-way)) and return an `Optional`, empty for an empty stream. For the four words, `count()` is 4, the shortest word by length is map, and the largest in natural order is reduce. When several elements tie for the minimum or maximum, the specification does not say which one you get; the [reduce cookbook](#cookbook) shows how to write the rule yourself.

<details><summary>The finding program and its output</summary>

```java id="finding-src"
        Optional<String> firstLong = words.stream()
                .filter(w -> w.length() > 4)
                .findFirst();
        Optional<String> anyLong = words.stream()
                .filter(w -> w.length() > 4)
                .findAny();                    // any match will do
        Optional<String> none = words.stream()
                .filter(w -> w.length() > 10)
                .findFirst();

        long count = words.stream().count();
        Optional<String> shortest = words.stream()
                .min(Comparator.comparingInt(String::length));
        Optional<String> last = words.stream()
                .max(Comparator.naturalOrder());
```

```text id="finding-out" output-of="finding"
Optional[gather] true Optional.empty
4 map reduce
```

</details>

Null elements are a trap here. An `Optional` cannot hold `null`, so `findFirst` and `findAny` throw a `NullPointerException` when the element they select is `null`. The same holds for `min`, `max` and the one-argument `reduce` when their result is `null`. The program below shows `findFirst` failing on a list whose first element is `null`, while `toList()` keeps that `null` without complaint.

<details><summary>Null elements and terminal operations</summary>

```java title="NullResults.java"
import java.util.Arrays;
import java.util.List;
import java.util.stream.Collectors;

public class NullResults {
    public static void main(String[] args) {
        List<String> names = Arrays.asList(null, "ada");
        System.out.println("toList: " + names.stream().toList());
        try {
            names.stream().findFirst();
        } catch (NullPointerException e) {
            System.out.println("findFirst: NullPointerException");
        }
        try {
            names.stream().collect(Collectors.toUnmodifiableList());
        } catch (NullPointerException e) {
            System.out.println("toUnmodifiableList: NullPointerException");
        }
    }
}
```

```text output-of="NullResults"
toList: [null, ada]
findFirst: NullPointerException
toUnmodifiableList: NullPointerException
```

</details>

<Quiz id="q2" />

## How count can skip the pipeline {#count}

Since Java 9 the specification of `count` carries a note that surprises people who put side effects in a pipeline: an implementation may choose not to execute the pipeline at all if it can compute the count directly from the source. In that case no element is traversed and no intermediate operation runs. The [peek section](/stream-intermediate-operations#peek) of the previous chapter ran into this rule; this section shows where it comes from.

The JDK does this when the stream knows its exact size. A source such as a `List`, an array or `Stream.of` knows its size, and operations that produce exactly one output per input, such as `map`, `peek` and `sorted`, keep that knowledge. Operations whose output count depends on the element values, such as `filter`, `flatMap`, `distinct` and `takeWhile`, lose it, and then `count` must walk the elements. On a sequential stream, `limit` and `skip` keep it in current JDKs, because the new size follows from the old one.

```java title="CountSkip.java"
import java.util.List;
import java.util.concurrent.atomic.AtomicInteger;

public class CountSkip {
    public static void main(String[] args) {
        List<String> words = List.of("fold", "map", "scan");
        AtomicInteger peeks = new AtomicInteger();

        long sized = words.stream()
                .peek(w -> peeks.incrementAndGet())
                .map(String::toUpperCase)
                .count();
        System.out.printf("count %d, peek ran %d times%n", sized, peeks.get());

        peeks.set(0);
        long filtered = words.stream()
                .peek(w -> peeks.incrementAndGet())
                .filter(w -> w.length() > 3)
                .count();
        System.out.printf("count %d, peek ran %d times%n", filtered, peeks.get());
    }
}
```

The first pipeline prints `count 3, peek ran 0 times`. The list has three elements and `map` cannot change that, so `count` answers from the list's size, and neither `peek` nor `map` ever runs. The second pipeline prints `count 2, peek ran 3 times`: after a `filter` the size is unknown, so every element flows through. In Java 8 the first pipeline would also have run `peek` three times. The lesson is broader than `count`. An intermediate operation runs only when the terminal operation needs its result, so a side effect inside `peek` or `map` may happen fewer times than there are elements, or not at all. Use `peek` for debugging output, and never for work the program depends on.

> [!DEEPER] Going deeper
> Each stage of a pipeline carries flags, and the one that matters here is SIZED. `List.of(...).stream()` starts with SIZED set, `map` and `peek` preserve it, and `filter` clears it. `count` checks the flag on the last stage and, if it is set, returns the source spliterator's exact size. `sorted` preserves SIZED too, so on a sequential stream `list.stream().sorted().count()` does not sort anything: with elements that count their comparisons it makes 0 comparisons, where sorting the same three elements into a list makes 4. The same kind of reasoning lets the JDK skip work elsewhere. A stream from a `TreeSet` that uses natural ordering carries the SORTED flag, so a natural-order `sorted()` on it does nothing and also makes 0 comparisons. [Stream internals](/stream-internals#flags) shows the flags and how each operation changes them.

<Quiz id="q3" />

## toList() and Collectors.toList() {#tolist}

Two terminal operations produce a list, and they do not produce the same kind of list.

```java id="collecting-src"
        List<String> viaToList = Stream.of("b", "a").toList();
        List<String> viaCollector = Stream.of("b", "a")
                .collect(Collectors.toList());

        try {
            viaToList.add("c");
        } catch (UnsupportedOperationException e) {
            System.out.println("toList(): unmodifiable");
        }
        viaCollector.add("c");           // works today, not promised
        System.out.println("toList collector: " + viaCollector);

        List<String> withNull = Stream.of("a", null, "b").toList();
        System.out.println("toList() keeps nulls: " + withNull);
```

The program prints `toList(): unmodifiable`, then `toList collector: [b, a, c]`, then `toList() keeps nulls: [a, null, b]`.

`Stream.toList()`, added in Java 16, returns an **unmodifiable** list: `add`, `set` and `remove` throw `UnsupportedOperationException`. `Collectors.toList()`, available since Java 8, returns a list about which the Javadoc promises nothing: no guarantee of its type, mutability, serializability or thread safety. Today it is an `ArrayList`, which is why the `add` above works, but code that relies on it relies on an accident of the implementation. A third choice, `Collectors.toUnmodifiableList()` from Java 10, is unmodifiable like `toList()` but rejects `null` elements with a `NullPointerException`, as the [null program](#finding) showed.

Side by side:

- `toList()`: you cannot add to the list, and `null` elements are allowed.
- `Collectors.toList()`: whether you can add is unspecified (an `ArrayList` today), and `null` elements are allowed.
- `Collectors.toUnmodifiableList()`: you cannot add to the list, and a `null` element throws `NullPointerException`.

Prefer `toList()`. It is shorter, it is faster, and an unmodifiable result cannot be changed by accident somewhere far from where it was made. When you need a mutable list, ask for one explicitly with `Collectors.toCollection(ArrayList::new)`, covered with the other collectors in [collectors in depth](/collectors-in-depth#collections). One interview trap follows from the first two items: replacing `collect(Collectors.toList())` with `toList()` in old code compiles without a warning, but if some later line adds to the list, the program now fails at run time with `UnsupportedOperationException`. Also keep in mind that an unmodifiable list is not the same as an immutable value, since its elements may themselves be mutable; [immutability in Java](/immutability-in-java#views) draws that line.

`toArray()` produces an array. Without an argument it returns an `Object[]`, and with an array constructor reference such as `String[]::new` it returns an array of the right type.

<details><summary>The array calls and the full output</summary>

```java id="collecting-array"
        String[] array = Stream.of("x", "y").toArray(String[]::new);
        Object[] objects = Stream.of("x", "y").toArray();
```

```text id="collecting-out" output-of="collecting"
toList(): unmodifiable
toList collector: [b, a, c]
toList() keeps nulls: [a, null, b]
[x, y] Object[]
```

</details>

> [!REALRUN] On a real machine
> A JMH benchmark in the book maps every element of a list with `x -> x + 1` and collects the result three ways: with `toList()`, with `Collectors.toList()` and with `Collectors.toUnmodifiableList()`. On an Apple M3 Pro with JDK 25, the average times per call, in microseconds, for lists of 100 and of 100000 elements were:
>
> | Call | 100 | 100000 |
> |---|---|---|
> | `toList()` | 0.146 | 336 |
> | `toList` collector | 0.352 | 466 |
> | unmodifiable collector | 0.388 | 469 |
>
> For 100 elements `toList()` took less than half the time of the collector. For 100000 elements the collectors were about 1.4 times slower. `toList()` knows the size of a sized stream in advance and can fill one array, while the collectors grow an `ArrayList` and, for the unmodifiable variant, copy it once more at the end.

<Quiz id="q4" />

## Reduction with reduce {#reduce}

Most terminal operations are special cases of one idea: combine all the elements into a single value, two at a time. Summing numbers combines them with `+`. Finding a maximum combines them with `max`. Even counting combines a 1 for each element with `+`. This is **reduction**, and `reduce` is its general form. It comes in three variants.

```java id="reduce-src"
        int sum = numbers.stream().reduce(0, Integer::sum);
        int product = numbers.stream().reduce(1, (a, b) -> a * b);

        Optional<Integer> max = numbers.stream().reduce(Integer::max);
        Optional<Integer> ofNothing =
                List.<Integer>of().stream().reduce(Integer::max);

        int totalLength = List.of("map", "filter", "reduce").stream()
                .reduce(0,
                        (acc, word) -> acc + word.length(), // add
                        Integer::sum);                      // combine
```

With `numbers` holding 3, 1, 4, 1, 5, 9, 2 and 6, the program prints `31 6480 Optional[9] Optional.empty 15`.

**With an identity.** `reduce(identity, op)` starts from the identity and combines each element into the running result, from left to right. The sum starts at 0 and adds the eight numbers to get 31; the product starts at 1 and multiplies them to get 6480. The identity is also the result for an empty stream, which is why it must be the operator's neutral element: 0 for addition, 1 for multiplication, the empty string for concatenation.

**Without an identity.** Some operations have no identity, or none you would want as an answer. For a maximum over `int`, `Integer.MIN_VALUE` is a true identity, but `reduce(Integer.MIN_VALUE, Integer::max)` returns `Integer.MIN_VALUE` for an empty stream, which looks like a real maximum. For a maximum of strings by length, or of any objects under a `Comparator`, there is no identity at all. `reduce(op)` takes only the operator and returns an `Optional`: `Optional[9]` for the numbers and `Optional.empty` for an empty list. That is why `reduce(Integer::max)` returns an `Optional` while `reduce(0, Integer::sum)` returns a plain `int`.

**With a combiner.** The first two variants produce a value of the same type as the elements. The third can produce a different type. Its **accumulator** has the type `(U, T) -> U` and combines the running result with the next element, here a running total of lengths with the next word. Its **combiner** has the type `(U, U) -> U` and merges two partial results, which a parallel stream computes separately on different chunks. The lengths 3, 6 and 6 give 15.

This form is powerful but rarely the most readable choice. The same 15 comes from `mapToInt(String::length).sum()`: map to the type you want first, then reduce. Keep the three-argument `reduce` for cases where the mapping cannot be separated from the combining, and remember that its combiner must agree with its accumulator, a rule the [laws section](#laws) states exactly.

## Mutable reduction with collect {#mutable}

`reduce` is designed for **immutable** values: each step returns a new result and leaves its arguments alone. For a result you build up by mutation, such as a `StringBuilder`, a list or a map, that is either wasteful or wrong. The three-argument form of `collect` performs a **mutable reduction**. A supplier creates a fresh container, an accumulator adds one element to a container, and a combiner pours one container into another.

```java id="mutable-src"
        StringBuilder joined = Stream.of("a", "b", "c")
                .collect(StringBuilder::new,       // new container
                         StringBuilder::append,    // add an element
                         StringBuilder::append);   // merge two

        ArrayList<String> upper = Stream.of("x", "y")
                .map(String::toUpperCase)
                .collect(ArrayList::new, ArrayList::add,
                         ArrayList::addAll);

        String slow = Stream.of("a", "b", "c")
                .reduce("", String::concat);  // a new String each time
```

The program prints `abc [X, Y] abc`. The accumulator and combiner of `collect` are `BiConsumer`s: they return nothing and change their first argument. In parallel, each chunk gets its own container from the supplier, so no two threads touch the same container, and the combiner merges the containers at the end (Figure 2).

![Mutable reduction of a, b, c in two chunks. The supplier gives each chunk an empty StringBuilder. The accumulator appends a and b into the first builder and c into the second. The combiner appends the second builder into the first, giving abc.](figures/mutable-collect.svg)
*Figure 2. collect in parallel: one fresh container per chunk, then a merge.*

The `reduce` version gives the right answer, but it creates a new string at every step. Joining $n$ one-character strings this way copies $1 + 2 + \dots + n = n(n+1)/2$ characters. For 1000 strings that is 500500 character copies, where the mutable reduction appends 1000 characters into one builder. The cost grows as $O(n^2)$ for `reduce` and $O(n)$ for `collect`.

The wrong way to fix this is to pass a mutable identity to `reduce`, for example a `new StringBuilder()` with `StringBuilder::append` as accumulator and combiner. It compiles and works sequentially. In parallel, every chunk starts from the same identity object, so all threads append into one shared builder at once, and the result is garbled. The functions passed to `reduce` must not modify their arguments, and results built by mutation belong in `collect`. In practice you will rarely write either version for strings: `Collectors.joining` packages exactly this mutable reduction ([collectors in depth](/collectors-in-depth#summaries)), and [writing your own collectors](/custom-collectors#collector-interface) shows how to package one of your own.

## The laws of reduction {#laws}

A sequential stream computes a reduction from left to right, $((e \oplus a_1) \oplus a_2) \oplus a_3$ and so on, where $e$ is the identity and $\oplus$ the operator. No law is needed for that to give the expected answer. A parallel stream splits the elements into chunks, reduces each chunk starting from the identity, and then combines the partial results. That gives the same answer only if two laws hold.

> [!DEFINITION] The two laws of reduction
> **Associativity:** for all $a$, $b$ and $c$,
>
> $$(a \oplus b) \oplus c = a \oplus (b \oplus c).$$
>
> **Identity:** for all $a$, $e \oplus a = a$ and $a \oplus e = a$.
>
> An associative operator with an identity is called a **monoid**. Integers with $+$ and 0, strings with concatenation and `""`, lists with append and the empty list, and functions with composition and `Function.identity()` are all monoids.

Monoids are the reason reductions can run in parallel, and they return in [custom collectors](/custom-collectors#monoids) and [monoids, functors and monads](/monoids-functors-monads#monoids). Commutativity, $a \oplus b = b \oplus a$, is not required. On an ordered stream, `reduce` combines the partial results in encounter order, so string concatenation, which is associative but not commutative, gives the same string in parallel.

Figure 3 shows what goes wrong when the identity is not neutral. Take the elements 1, 2, 3 and 4 with the operator `+` and the "identity" 10. Sequentially, 10 is added once and the result is 20. In parallel with two chunks, each chunk starts from 10, so 10 is added twice and the result is 30.

![Two ways to reduce 1, 2, 3, 4 with plus and starting value 10. Sequential: 10 plus 1 is 11, plus 2 is 13, plus 3 is 16, plus 4 is 20. Parallel with two chunks: the first chunk gives 10 plus 1 plus 2 equals 13, the second gives 10 plus 3 plus 4 equals 17, and combining gives 30.](figures/parallel-reduce.svg)
*Figure 3. A false identity is counted once per chunk.*

The book runs two such reductions over the numbers 1 to 100, sequentially and in parallel:

```java id="laws-src"
        int sequential = IntStream.rangeClosed(1, 100).boxed()
                .reduce(10, Integer::sum);          // 10 is no identity
        int parallel = IntStream.rangeClosed(1, 100).boxed()
                .parallel()
                .reduce(10, Integer::sum);

        int seqMinus = IntStream.rangeClosed(1, 100).boxed()
                .reduce(0, (a, b) -> a - b);        // not associative
        int parMinus = IntStream.rangeClosed(1, 100).boxed()
                .parallel()
                .reduce(0, (a, b) -> a - b);
```

It prints `sequential: 5060` and `parallel agrees: false` for the first pair, then `sequential: -5050` and `parallel agrees: false` for the second. In the first case 10 is not an identity for addition, so the parallel result is $5050 + 10k$ for $k$ chunks, and $k$ depends on the machine. In the second case subtraction is not associative: $(1 - 2) - 3 = -4$ but $1 - (2 - 3) = 2$.

Both reductions give the expected answer sequentially and a different, machine-dependent answer in parallel. Such a bug is hard to find, because tests that run sequentially pass, and the failure appears only after someone adds `.parallel()`. Use only associative operators and true identities, even in code that is sequential today. To add a starting value, add it after the reduction, as in `reduce(0, Integer::sum) + 10`.

The three-argument `reduce` has one more law, because its accumulator and combiner are different functions. The identity must be an identity for the combiner, and the combiner must be **compatible** with the accumulator: for every partial result $u$ and element $t$,

$$\text{comb}\big(u,\ \text{acc}(e, t)\big) = \text{acc}(u, t).$$

In words, accumulating $t$ into $u$ directly must give the same result as accumulating $t$ into a fresh identity and then combining. For the word-length example, $u + (0 + \text{len}(t)) = u + \text{len}(t)$, so the law holds.

**Worked problem.** A sum of squares is written as `reduce(0, (a, b) -> a + b * b)`. What does it return for the elements 1, 2, 3 and 4 sequentially, and in parallel if the stream splits them into the chunks 1, 2 and 3, 4? How do you fix it?

> [!SOLUTION] Show solution
> 1. Sequentially the stream folds from the left: $0 + 1^2 = 1$, then $1 + 2^2 = 5$, then $5 + 3^2 = 14$, then $14 + 4^2 = 30$. The answer 30 is correct.
> 2. In parallel, the first chunk gives $0 + 1^2 + 2^2 = 5$ and the second gives $0 + 3^2 + 4^2 = 25$.
> 3. The same operator then combines the partial results and squares its second argument again: $5 + 25^2 = 630$.
> 4. The operator breaks both laws. It is not associative, since $(a \oplus b) \oplus c = a + b^2 + c^2$ while $a \oplus (b \oplus c) = a + (b + c^2)^2$. And 0 is not a left identity, since $0 \oplus a = a^2$.
> 5. The fix separates the two jobs with the three-argument form, with the accumulator `(s, x) -> s + x * x` and the combiner `Integer::sum`. Now the partial results combine by addition, $5 + 25 = 30$, and the compatibility law holds: $u + (0 + t^2) = u + t^2$.

> [!REALRUN] On a real machine
> The same two parallel reductions over 1 to 100, with a line that works out how many chunks the first one used:
>
> ```java title="LawsRun.java"
> import java.util.stream.IntStream;
>
> public class LawsRun {
>     public static void main(String[] args) {
>         int sum = IntStream.rangeClosed(1, 100).boxed().parallel()
>                 .reduce(10, Integer::sum);
>         int minus = IntStream.rangeClosed(1, 100).boxed().parallel()
>                 .reduce(0, (a, b) -> a - b);
>         int cores = Runtime.getRuntime().availableProcessors();
>         System.out.println("processors:   " + cores);
>         System.out.println("identity 10:  " + sum);
>         System.out.println("chunks:       " + (sum - 5050) / 10);
>         System.out.println("subtraction:  " + minus);
>     }
> }
> ```
>
> ```text output-of="LawsRun"
> processors:   32
> identity 10:  6050
> chunks:       100
> subtraction:  0
> ```
>
> On a Linux machine with 32 processors and JDK 25, the common pool split the 100 numbers all the way down to chunks of one element, so the false identity was added 100 times: $5050 + 10 \times 100 = 6050$. The subtraction gave 0 where the sequential answer is -5050. On a machine with fewer processors the pool makes fewer chunks and the first number comes out smaller, so the same program gives a different wrong answer on a different machine.

<Quiz id="q5" />

## A reduce cookbook {#cookbook}

The laws are easy to state and easy to forget when a real problem arrives. Here are four reductions that come up in practice, each with its identity and operator spelled out, and each safe to run in parallel.

**The maximum by a key, keeping the first on ties.** `max(Comparator)` returns some maximal element when several tie, and which one is not specified. When the rule matters, write it into the operator. The operator `(a, b) -> b.score() > a.score() ? b : a` replaces the running best only when the new element is strictly better, so it keeps the earliest of equal elements. For the players ada with 7, alan with 9 and grace with 9 it returns alan. It is associative, because any grouping picks the highest score and, among equals, the leftmost player. It also works in parallel, because the partial results are combined in encounter order.

**Merging maps.** Monthly totals per category, each a map, combine into a yearly total by adding the values that share a key. The identity is the empty map. The operator must not modify either argument, since the identity is shared by every chunk in a parallel reduction and the inputs may be unmodifiable, so it copies its left argument into a new `TreeMap` and merges the right one into the copy. Three months with food 120, then food 80 and rent 950, then rent 950 give food 200 and rent 1900. Copying at every step makes this quadratic in the worst case. For a few maps that does not matter; for many, a mutable reduction or `Collectors.toMap` with a merge function is the better tool.

**Composing functions.** Functions form a monoid under composition, with `Function.identity()` as the neutral element ([composing functions](/composing-functions#andthen-compose)). A list of text transformations therefore reduces to a single transformation, with `Function.identity()` as the identity and `Function::andThen` as the operator. Composition is associative but not commutative, so this reduction depends on encounter order, which `reduce` respects sequentially and in parallel. Strip, replace spaces with hyphens and lower-case turn `"  Stream Gatherers "` into `stream-gatherers`.

<details><summary>The first three recipes in code, and the output of all four</summary>

```java id="cookbook-more"
    /** The highest score; on a tie, the player who came first. */
    static Optional<Player> best(List<Player> players) {
        return players.stream()
                .reduce((a, b) -> b.score() > a.score() ? b : a);
    }

    static final BinaryOperator<Map<String, Integer>> MERGE =
            (a, b) -> {
                Map<String, Integer> sum = new TreeMap<>(a);  // copy
                b.forEach((k, v) -> sum.merge(k, v, Integer::sum));
                return sum;
            };

    static Map<String, Integer> totals(
            List<Map<String, Integer>> parts) {
        return parts.stream().reduce(Map.of(), MERGE);
    }

    static UnaryOperator<String> pipeline(
            List<UnaryOperator<String>> fs) {
        Function<String, String> all = fs.stream()
                .map(f -> (Function<String, String>) f)
                .reduce(Function.identity(), Function::andThen);
        return all::apply;
    }
```

The `map` step in `pipeline` only adjusts the static type: `andThen` on a `UnaryOperator` returns a `Function`, so the reduction has to run over `Function`s.

```text id="cookbook-out" output-of="cookbook"
Optional[Player[name=alan, score=9]]
{food=200, rent=1900}
stream-gatherers
Range[min=-2, max=17] true
Range[min=1, max=4]
```

</details>

**An immutable value with a combining method.** The cleanest reductions use a small [record](/java-records) whose `union` or `plus` method is the operator. The minimum and maximum of a list of integers, found in one pass, form a range, and the identity is the empty range, which is contained in every other range:

```java id="cookbook-value"
    record Range(int min, int max) {
        static final Range EMPTY =
                new Range(Integer.MAX_VALUE, Integer.MIN_VALUE);

        static Range of(int x) {
            return new Range(x, x);
        }

        Range union(Range o) {
            return new Range(Math.min(min, o.min),
                    Math.max(max, o.max));
        }
    }

    static Range range(List<Integer> xs) {
        return xs.stream()
                .map(Range::of)
                .reduce(Range.EMPTY, Range::union);
    }
```

`EMPTY` is a true identity because its minimum is the largest `int` and its maximum the smallest, so `EMPTY.union(r)` returns `r` for every range `r`. `union` is associative because `Math.min` and `Math.max` are. For the list 4, -2, 17 and 8 the result is `Range[min=-2, max=17]`; the range of an empty list is `EMPTY` itself; and the same reduction over 1, 2, 3 and 4 in parallel gives `Range[min=1, max=4]`, as the laws promise.

Before you write a `reduce`, answer three questions. What is the result for an empty stream? That is your identity, and if there is none, use the one-argument form. Does combining in a different grouping give the same result? That is associativity. Does the operator leave its arguments alone? If it cannot, you want `collect`. A record with a combining method answers all three in one place, and it can be property-tested, as [testing modern Java](/testing-functional-java#laws) shows.

<Quiz id="q6" />

## Terminal operations on infinite streams {#infinite}

An infinite stream is safe exactly as long as its terminal operation stops. Whether it stops depends on the operation and on the elements:

- **Any operation, after a bound.** Every terminal operation stops when a `limit`, or a `takeWhile` whose condition eventually fails, sits upstream of it.
- **Short-circuiting operations, when an element decides.** `findFirst`, `findAny` and `anyMatch` stop at the first match, `allMatch` stops at the first element that fails, and `noneMatch` at the first element that passes. If no element ever decides, they run forever.
- **Never stop.** `count`, `reduce`, `collect`, `toList`, `toArray`, `min`, `max` and `forEach` need every element, and an infinite stream always has another one.

Figure 4 shows where the book's examples stop on the natural numbers 1, 2, 3 and so on. The first square above 500 is found at 23, since $23^2 = 529$. The first multiple of 97 is 97 itself. `allMatch(n -> n < 1_000)` stops at 1000, the first element that fails. A fourth call, `anyMatch(n -> n < 0)`, would never return, because no natural number settles the question; with `limit(10_000)` in front it asks about the first ten thousand only, which is a different question, but one with an answer (false). `noneMatch` on the same unbounded stream has the same problem.

![The natural numbers on a line with stopping points: findFirst of the first square above 500 stops at 23 because 23 squared is 529; anyMatch for a multiple of 97 stops at 97; allMatch of n less than 1000 stops at 1000. A filter for n less than 10 followed by toList never stops: the arrow runs on past the right edge.](figures/infinite-stops.svg)
*Figure 4. Where each short-circuiting call stops on the natural numbers, and the call that never does.*

<details><summary>The infinite-stream program and its output</summary>

```java id="infinite-src"
    static Stream<Integer> naturals() {
        return Stream.iterate(1, n -> n + 1);
    }

        Optional<Integer> firstSquareOver500 = naturals()
                .map(n -> n * n)
                .filter(sq -> sq > 500)
                .findFirst();                       // stops at 529
        boolean hasMultipleOf97 = naturals()
                .anyMatch(n -> n % 97 == 0);        // stops at 97
        boolean allSmall = naturals()
                .allMatch(n -> n < 1_000);          // stops at 1000
        boolean hasNegative = naturals()
                .limit(10_000)                      // bounded first
                .anyMatch(n -> n < 0);
        List<Integer> firstFive = naturals().limit(5).toList();
```

```text id="infinite-out" output-of="infinite"
Optional[529] true false false [1, 2, 3, 4, 5]
```

</details>

A filter does not make a stream finite. `naturals().filter(n -> n < 10).toList()` never returns. The filter passes exactly nine elements, but the stream cannot know that no later element will pass, so `toList` keeps asking forever. Use `takeWhile(n -> n < 10)`, which stops at the first element that fails, whenever the input is ordered so that no later element can qualify.

Overflow can make an infinite stream stop where you did not expect it. `Stream.iterate(1, n -> n * 2)` doubles an `int` each time. The calls `allMatch(n -> n > 0)` and `filter(n -> n <= 0).findFirst()` look as if they could never finish, yet both return after 32 elements. The values run 1, 2, 4 and so on up to $2^{30}$, and the next doubling overflows to $-2^{31} = -2147483648$. By contrast, `Stream.generate(() -> "x").findAny()` returns at once, because the first element already decides it.

<details><summary>Overflow stops an infinite stream</summary>

```java title="Overflow.java"
import java.util.concurrent.atomic.AtomicInteger;
import java.util.stream.Stream;

public class Overflow {
    public static void main(String[] args) {
        AtomicInteger seen = new AtomicInteger();
        boolean allPositive = Stream.iterate(1, n -> n * 2)
                .peek(n -> seen.incrementAndGet())
                .allMatch(n -> n > 0);
        System.out.println(allPositive + " after " + seen.get() + " elements");

        int firstNonPositive = Stream.iterate(1, n -> n * 2)
                .filter(n -> n <= 0)
                .findFirst()
                .orElseThrow();
        System.out.println("first non-positive: " + firstNonPositive);

        String any = Stream.generate(() -> "x").findAny().orElseThrow();
        System.out.println("findAny on generate: " + any);
    }
}
```

```text output-of="Overflow"
false after 32 elements
first non-positive: -2147483648
findAny on generate: x
```

</details>

<Quiz id="q7" />

## Escape hatches: iterator and spliterator {#escape}

Two terminal operations compute no result at all. They hand the elements back to you, one at a time, under your control. `iterator()` returns an ordinary `Iterator`, and `spliterator()` returns the stream's underlying `Spliterator`, the object that [stream internals](/stream-internals#spliterators) takes apart. Both are lazy: as long as the pipeline has no operation that must see every element first, such as `sorted`, an element is computed only when you ask for it, so they work on infinite streams too. Like every terminal operation, each consumes the stream, which cannot be used again afterwards.

The iterator does the one thing a pipeline cannot do: walk two streams in lockstep. The Streams API has no `zip` operation, but two iterators and a loop are enough. In the book's example the month labels jan, feb and mar come from a finite stream and the totals from the infinite `Stream.iterate(100, x -> x + 25)`. The loop is driven by the finite stream, so the infinite one is asked for exactly three elements, and the program prints jan 100, feb 125 and mar 150.

The spliterator is useful for splitting off a head. `tryAdvance` consumes one element if there is one, and `forEachRemaining` processes the rest. A header row is the classic case: the first element of a list of CSV lines becomes the column names, and the rest are data rows. The book's example takes the spliterator straight from the list. On a stream, such as `lines.stream()` for a list `lines`, `spliterator()` returns the same kind of object and is used the same way.

<details><summary>The escape-hatch program and its output</summary>

```java id="escape-src"
        Iterator<String> labels = Stream.of("jan", "feb", "mar")
                .iterator();
        Iterator<Integer> totals = Stream.iterate(100, x -> x + 25)
                .iterator();
        while (labels.hasNext()) {                 // two streams,
            System.out.println(labels.next() + " "  // one loop
                    + totals.next());
        }

        Spliterator<String> rows = List.of("date,amount",
                "2026-01-05,124.50", "2026-02-03,98.00").spliterator();
        String[] header = new String[1];
        rows.tryAdvance(h -> header[0] = h);       // take one element
        System.out.println("columns: " + header[0]);
        rows.forEachRemaining(r -> System.out.println("row:     " + r));
```

```text id="escape-out" output-of="escape"
jan 100
feb 125
mar 150
columns: date,amount
row:     2026-01-05,124.50
row:     2026-02-03,98.00
```

</details>

Both hatches have a price. They turn internal iteration back into external iteration, and with it come the loop, the mutable state and the lost chance to run in parallel. Use them at the edges of a program, to connect a stream to code that expects an iterator or to take a stream apart in a way no operation supports, and return to a pipeline as soon as you can. `StreamSupport.stream(spliterator, false)` turns a spliterator back into a stream when you need one, and [streams everywhere](/streams-everywhere#bridge) uses the same bridge to make streams from iterators.

## A last exercise: the average length {#exercise}

Compute the average length of the words map, filter, reduce and collect with a single `reduce`, without `mapToInt`, in a way that is correct in parallel and gives no number at all for an empty list.

> [!SOLUTION] Show solution
> 1. An average is not itself a monoid: the average of two averages is wrong when the groups have different sizes. Reduce to something that is, the pair (sum of lengths, count of words), and divide only at the end.
> 2. The identity is the pair (0, 0), and the operator adds pairs component by component: $(s_1, c_1) \oplus (s_2, c_2) = (s_1 + s_2,\ c_1 + c_2)$. It is associative because addition is, and $(0, 0)$ is neutral.
> 3. Map each word to the pair (its length, 1), then reduce with the identity and the operator. The lengths 3, 6, 6 and 7 give the pair (22, 4).
> 4. Divide: $22 / 4 = 5.5$. For an empty list the pair stays (0, 0), and returning an empty `OptionalDouble` avoids dividing by zero, just as [`IntStream.average()`](/primitive-streams#terminals) does.
> 5. Written as a record `SumCount` with a `ZERO` constant and a `plus` method, the reduction is the [cookbook](#cookbook) pattern again. The program below prints the pair `SumCount[sum=22, count=4]` and the average `OptionalDouble[5.5]`, agrees in parallel, and gives `OptionalDouble.empty` for an empty list.

<details><summary>The solution as a program</summary>

```java title="AverageLength.java"
import java.util.List;
import java.util.OptionalDouble;

public class AverageLength {
    record SumCount(long sum, long count) {
        static final SumCount ZERO = new SumCount(0, 0);

        static SumCount of(String word) {
            return new SumCount(word.length(), 1);
        }

        SumCount plus(SumCount other) {
            return new SumCount(sum + other.sum, count + other.count);
        }

        OptionalDouble average() {
            return count == 0 ? OptionalDouble.empty()
                              : OptionalDouble.of((double) sum / count);
        }
    }

    public static void main(String[] args) {
        List<String> words = List.of("map", "filter", "reduce", "collect");
        SumCount total = words.stream()
                .map(SumCount::of)
                .reduce(SumCount.ZERO, SumCount::plus);
        System.out.println(total + " " + total.average());

        SumCount inParallel = words.parallelStream()
                .map(SumCount::of)
                .reduce(SumCount.ZERO, SumCount::plus);
        System.out.println("parallel agrees: " + inParallel.equals(total));
        System.out.println("empty: " + SumCount.ZERO.average());
    }
}
```

```text output-of="AverageLength"
SumCount[sum=22, count=4] OptionalDouble[5.5]
parallel agrees: true
empty: OptionalDouble.empty
```

</details>

The next chapter, [collectors in depth](/collectors-in-depth), takes `collect` with a `Collector` apart: grouping, partitioning, `toMap` and its key collisions, and the collectors that package the mutable reductions of this chapter.
