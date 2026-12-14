---
title: "Intermediate Operations: filter, map, flatMap, mapMulti and Friends"
slug: "stream-intermediate-operations"
date: "2026-12-14"
updated: "2026-12-14"
description: "Every intermediate operation of a Java stream, with what it does, what it costs and where it surprises people: filter and map, flatMap and mapMulti, distinct and sorted, limit and skip, takeWhile and dropWhile, peek, the primitive bridges and the mode switches. It closes with nested data, a data-cleaning case study and multi-key sorting."
tags: [java, streams, flatmap, mapmulti, takewhile, sorted, distinct, peek, short-circuiting, non-interference]
series: "Java"
series_order: 37
teaches: [mapmulti, takewhile-dropwhile, skip-and-limit, stateless-vs-stateful-operations, short-circuiting-operations, stream-mode-switches, stream-onclose, primitive-stream-bridges, multi-key-sorting, map-filter-flatmap, sorted-distinct-limit, non-interference-and-statelessness]
mentions: [encounter-order, intermediate-vs-terminal-ops, laziness-and-short-circuiting, stream-debugging-with-peek, count-may-skip-pipeline, consistent-with-equals, stable-sorting, comparator-key-extractors, optional-stream, stream-flags, custom-spliterator, gatherer-collector-or-mapmulti, try-with-resources, iterators-and-fail-fast, primitive-streams, records]
prerequisites: [intermediate-vs-terminal-ops, laziness-and-short-circuiting, lambda-expressions, comparator-key-extractors]
merged_from: []
---

An intermediate operation turns one stream into another. Most of a pipeline's work is described in the chain of intermediate operations between the source and the terminal operation. [Your first streams](/do-you-know-java-streams#laziness) showed that these operations are lazy: nothing runs until a terminal operation asks for elements. This chapter takes the intermediate operations of `Stream` one at a time: what each does, what it costs and where it surprises people. Gatherers, the user-defined intermediate operations of Java 24, have [their own chapter](/stream-gatherers).

Most examples use a small order model. An `Order` has a customer name and a list of items, and an `Item` has a product code (`sku`), a quantity and a price in cents. The sample has three orders: ada buys 3 pens at 150 cents each and 1 bottle of ink at 900 cents, alan's order is empty, and grace buys 2 pads, 1 pen and 10 clips. The model uses records (Java 16): `record Point(int x, int y)` declares a class with final fields `x` and `y`, accessors `x()` and `y()`, and `equals`, `hashCode` and `toString` built from both fields. [Records](/java-records) treats them fully.

<details><summary>The order model and its sample data</summary>

```java id="order-full"
package vf.ch12;

import java.util.List;

public record Order(String customer, List<Item> items) {

    public record Item(String sku, int quantity, long cents) {}

    public static List<Order> sample() {
        return List.of(
                new Order("ada", List.of(new Item("pen", 3, 150),
                                         new Item("ink", 1, 900))),
                new Order("alan", List.of()),
                new Order("grace", List.of(new Item("pad", 2, 400),
                                           new Item("pen", 1, 150),
                                           new Item("clip", 10, 5))));
    }
}
```

</details>

**Prerequisites:** [Your first streams](/do-you-know-java-streams) for pipelines, laziness and encounter order, [lambda expressions](/introduction-to-functional-programming-in-java) and [method references](/java-method-references), and [comparators](/comparators-the-functional-way) for `Comparator.comparing`.

## Three properties of every operation {#properties}

Three properties decide how an operation behaves inside a pipeline, and they explain most of the surprises later in this chapter.

- **Stateless or stateful.** A stateless operation, such as `filter` or `map`, decides what to do with an element by looking at that element alone. A stateful operation, such as `distinct` or `sorted`, has to remember something about the elements it has already seen. The most demanding stateful operations must see every element before they can pass on the first one, and they are called **barriers**.
- **Short-circuiting or not.** A short-circuiting operation, such as `limit` or `takeWhile`, can finish before its input does. This is what lets a pipeline over an infinite source terminate.
- **Order-sensitive or not.** Some operations are defined in terms of the encounter order, the order in which the source presents its elements. `limit(n)` keeps the *first* n elements and `takeWhile` keeps the *leading* elements that match. On a stream without a defined order they still run, but "first" no longer means anything useful.

| Operation | Kind | Order |
|---|---|---|
| `filter`, `map`, `peek` | stateless | ignored |
| `flatMap`, `mapMulti` | stateless | ignored |
| bridges such as `mapToInt` | stateless | ignored |
| `distinct` | stateful | keeps the first |
| `sorted` | stateful, full barrier | defines it |
| `limit` | stateful, short-circuits | from the front |
| `skip` | stateful | from the front |
| `takeWhile` | stateful, short-circuits | leading run |
| `dropWhile` | stateful | leading run |

These properties decide whether a pipeline can run on an infinite source, how much memory it needs and how well it runs in parallel. The JDK tracks them as internal flags on each stage ([stream internals](/stream-internals#flags)).

## filter and map {#filter-map}

`filter` keeps the elements for which a predicate returns true, and `map` replaces each element with the result of a function. They are the two operations you will write most often, and they usually appear together. The program below keeps the orders that have items and maps each one to its customer. It then maps every order to its list of items and every list to its size. Each `map` may change the element type, and the comments show the type of the stream after each step.

```java id="filter-map"
package vf.ch12;

import java.util.List;

public class FilterMap {

    public static void main(String[] args) {
        List<Order> orders = Order.sample();
        List<String> customersWithItems = orders.stream()
                .filter(o -> !o.items().isEmpty())
                .map(Order::customer)
                .toList();
        System.out.println(customersWithItems);

        List<Integer> sizes = orders.stream()
                .map(Order::items)            // Stream<List<Item>>
                .map(List::size)              // Stream<Integer>
                .toList();
        System.out.println(sizes);
    }
}
```

It prints `[ada, grace]` and then `[2, 0, 3]`. Alan's order is empty, so it fails the filter, and the sizes are those of the three item lists in their original order.

<details><summary>Output</summary>

```text id="filter-map-out" output-of="filtermap"
[ada, grace]
[2, 0, 3]
```

</details>

Filter early, so that later stages see fewer elements, and keep each step to one idea: two `map` calls with method references read better than one `map` with a complicated lambda, and after JIT compilation they are usually no slower.

## flatMap: one element to many {#flatmap}

`map` produces exactly one output for each input. When one input stands for several outputs, such as an order for its items or a line for its words, `map` would give a stream of lists or a stream of streams. `flatMap` takes a function that returns a stream for each element and concatenates those streams into one (Figure 1).

![Three order boxes labelled ada, alan and grace. Below each, its inner stream: pen and ink under ada, an empty group under alan, and pad, pen and clip under grace. Below that, one flat row of five items in order: pen, ink, pad, pen, clip.](figures/flatmap-marbles.svg)

*Figure 1. flatMap maps each order to a stream of its items and concatenates the streams. The empty order contributes nothing.*

```java id="flatmap-three"
        List<String> skus = orders.stream()
                .flatMap(o -> o.items().stream())  // one stream
                .map(Order.Item::sku)
                .toList();

        List<String> words = Stream.of("to be", "or not", "to be")
                .flatMap(line -> Arrays.stream(line.split(" ")))
                .toList();

        List<Integer> numbers = Stream.of("1", "two", "3", "")
                .map(FlatMap::parse)          // Stream<Optional<..>>
                .flatMap(Optional::stream)    // drop the empties
                .toList();
```

The three results are `[pen, ink, pad, pen, clip]`, `[to, be, or, not, to, be]` and `[1, 3]`. Alan's order contributes an empty inner stream, which simply disappears, so `flatMap` can also act as a filter. The third pipeline uses this with `Optional`. An `Optional<T>` holds either one value or none ([Optional done right](/optional-done-right) covers it), and `Optional.stream()`, added in Java 9, turns it into a stream of one or zero elements. `parse` returns an empty `Optional` for text that is not a number, so `flatMap(Optional::stream)` keeps the successes and drops the failures without a single `if`.

<details><summary>Full program and output</summary>

```java id="flatmap-full"
package vf.ch12;

import java.util.Arrays;
import java.util.List;
import java.util.Optional;
import java.util.stream.Stream;

public class FlatMap {

    static Optional<Integer> parse(String s) {
        try {
            return Optional.of(Integer.parseInt(s));
        } catch (NumberFormatException e) {
            return Optional.empty();
        }
    }

    public static void main(String[] args) {
        List<Order> orders = Order.sample();
        List<String> skus = orders.stream()
                .flatMap(o -> o.items().stream())  // one stream
                .map(Order.Item::sku)
                .toList();
        System.out.println(skus);

        List<String> words = Stream.of("to be", "or not", "to be")
                .flatMap(line -> Arrays.stream(line.split(" ")))
                .toList();
        System.out.println(words);

        List<Integer> numbers = Stream.of("1", "two", "3", "")
                .map(FlatMap::parse)          // Stream<Optional<..>>
                .flatMap(Optional::stream)    // drop the empties
                .toList();
        System.out.println(numbers);
    }
}
```

```text id="flatmap-out" output-of="flatmap"
[pen, ink, pad, pen, clip]
[to, be, or, not, to, be]
[1, 3]
```

</details>

The difference between `map` and `flatMap` is a classic interview question, and the types give the answer. If `f` turns a `T` into an `R`, then `map(f)` turns a `Stream<T>` into a `Stream<R>`. If `f` turns a `T` into a `Stream<R>`, then `map(f)` gives a `Stream<Stream<R>>`, and `flatMap(f)` removes one level of nesting to give a `Stream<R>`. A common slip is `map(line -> line.split(" "))`, which produces a `Stream<String[]>` of arrays where a stream of words was wanted.

<Quiz id="q1" />

## mapMulti {#mapmulti}

`flatMap` creates a new stream for every input element, even when that stream holds only zero or one element. `mapMulti`, added in Java 16, avoids those streams. Its argument is a `BiConsumer` that receives the element and a downstream consumer, and it pushes any number of results into that consumer, usually from a loop or an `if`. The example lists the bulk lines of each order, the items bought three or more at a time:

```java id="mapmulti-expand"
        List<String> bulkLines = orders.stream()
                .<String>mapMulti((order, downstream) -> {
                    for (Order.Item item : order.items()) {
                        if (item.quantity() >= 3) {
                            downstream.accept(order.customer() + ":"
                                    + item.sku());
                        }
                    }
                })
                .toList();
```

The result is `[ada:pen, grace:clip]`. The explicit type argument in `.<String>mapMulti` is needed because the compiler cannot infer the result type from a lambda that only calls `accept`. Without it the element type is inferred as `Object`, and assigning to a `List<String>` does not compile. `mapMulti` can also test a type and cast in one step: a lambda that calls `down.accept(s)` only when `o instanceof String s` matches turns a `Stream<Object>` into a `Stream<String>` with no cast anywhere, which `filter` followed by `map` cannot do.

<details><summary>Full program and output</summary>

```java id="mapmulti-full"
package vf.ch12;

import java.util.List;
import java.util.stream.Stream;

public class MapMulti {

    public static void main(String[] args) {
        List<Order> orders = Order.sample();
        List<String> bulkLines = orders.stream()
                .<String>mapMulti((order, downstream) -> {
                    for (Order.Item item : order.items()) {
                        if (item.quantity() >= 3) {
                            downstream.accept(order.customer() + ":"
                                    + item.sku());
                        }
                    }
                })
                .toList();
        System.out.println(bulkLines);

        List<String> strings = Stream.<Object>of(1, "two", 3.0, "four")
                .<String>mapMulti((o, down) -> {
                    if (o instanceof String s) {
                        down.accept(s);
                    }
                })
                .toList();
        System.out.println(strings);
    }
}
```

```text id="mapmulti-out" output-of="mapmulti"
[ada:pen, grace:clip]
[two, four]
```

</details>

When every inner stream is tiny, creating those streams is where `flatMap` spends its time: expanding each integer into zero, one or two integers, `mapMulti` ran three to four times as fast (box below). Use `mapMulti` when each element produces a few computed results, and `flatMap` when each element already has a collection or stream to hand over. Neither can carry state from one element to the next; that is the job of [gatherers](/stream-gatherers#choosing).

> [!REALRUN] On a real machine
> The benchmark kept the integers whose remainder modulo 3 is 1 or 2, emitted the negated value as well for remainder 2, and summed everything. Measured with JMH on an Apple M3 Pro under JDK 25 (average time, 3 forks of 5 one-second iterations), `flatMap` took 8.28 µs per run over 1,000 integers and `mapMulti` 2.31 µs. Over 100,000 integers the times were 840 µs and 218 µs.

### Where flatMap is lazier {#laziness}

A second difference, invisible in a benchmark, matters when a later stage short-circuits. The next program expands each of the ids 1, 2 and 3 into a thousand readings, once with a method that returns a stream and once with one that pushes into a consumer, and counts the readings produced. Both versions feed `limit(3)`:

```java id="laziness-compare"
        produced = 0;
        List<String> viaFlatMap = Stream.of(1, 2, 3)
                .flatMap(MultiLaziness::readings)
                .limit(3)
                .toList();
        System.out.println(viaFlatMap + " produced " + produced);

        produced = 0;
        List<String> viaMapMulti = Stream.of(1, 2, 3)
                .<String>mapMulti(MultiLaziness::readings)
                .limit(3)
                .toList();
        System.out.println(viaMapMulti + " produced " + produced);
```

Both lists are `[1/0, 1/1, 1/2]`, but the first line reports 3 readings produced and the second 1,000. `flatMap` pulls from the inner stream one element at a time and asks downstream after each one whether it wants more. After three readings `limit` says no, and the inner stream is abandoned. This [pull-based](/build-your-own-lazy-sequence#iterators) `flatMap` dates from JDK 10 (in Java 9, and Java 8 before OpenJDK 8u222, it pushed each inner stream in full like `mapMulti`), and the specification promises neither behaviour. `mapMulti` hands its consumer to your loop, and the loop has no way to ask. The stream checks for cancellation only between upstream elements, so id 1 produces all 1,000 readings and `limit` throws 997 of them away. The rest of the stream is still cut short: ids 2 and 3 never run (Figure 2).

![Two panels. In the top panel, flatMap: id 1 has a strip of readings of which only the first three are made and pulled by limit; the rest of the strip is never made, and ids 2 and 3 never run. In the bottom panel, mapMulti: id 1's loop makes the whole strip, limit keeps the first three and drops the other 997, and ids 2 and 3 never run.](figures/pull-vs-push.svg)

*Figure 2. flatMap lets limit pull readings one at a time; a mapMulti loop pushes all of them before the stream can stop it.*

<details><summary>Full program and output</summary>

```java id="laziness-full"
package vf.ch12;

import java.util.List;
import java.util.function.Consumer;
import java.util.stream.IntStream;
import java.util.stream.Stream;

public class MultiLaziness {

    static int produced;

    /** Each id expands to 1,000 readings, counted as produced. */
    static Stream<String> readings(int id) {
        return IntStream.range(0, 1_000)
                .peek(i -> produced++)
                .mapToObj(i -> id + "/" + i);
    }

    static void readings(int id, Consumer<String> downstream) {
        for (int i = 0; i < 1_000; i++) {
            produced++;
            downstream.accept(id + "/" + i);
        }
    }

    public static void main(String[] args) {
        produced = 0;
        List<String> viaFlatMap = Stream.of(1, 2, 3)
                .flatMap(MultiLaziness::readings)
                .limit(3)
                .toList();
        System.out.println(viaFlatMap + " produced " + produced);

        produced = 0;
        List<String> viaMapMulti = Stream.of(1, 2, 3)
                .<String>mapMulti(MultiLaziness::readings)
                .limit(3)
                .toList();
        System.out.println(viaMapMulti + " produced " + produced);

        String first = Stream.of("a", "b")
                .flatMap(s -> Stream.iterate(s, t -> t + s))
                .filter(t -> t.length() == 4)
                .findFirst()
                .orElseThrow();
        System.out.println(first);
    }
}
```

```text id="laziness-out" output-of="multilaziness"
[1/0, 1/1, 1/2] produced 3
[1/0, 1/1, 1/2] produced 1000
aaaa
```

</details>

The difference turns from a cost into a hang when the expansion is infinite. In the same program, `flatMap` expands `"a"` with `Stream.iterate(s, t -> t + s)` into `a`, `aa`, `aaa` and so on forever, and a pipeline that filters for length 4 and calls `findFirst` still returns `aaaa`, because since JDK 10 `flatMap` pulls only what is asked for. The same expansion written as a `mapMulti` loop would never return. Use `mapMulti` for small, bounded expansions, and `flatMap` when an expansion is large or unbounded and downstream may stop early.

<Quiz id="q2" />

## distinct and sorted {#distinct-sorted}

`distinct` removes duplicates as defined by `equals` and `hashCode`. For records, equal means equal components, so the points `Point(1, 2)`, `Point(3, 4)` and `Point(1, 2)` become two. On an ordered stream `distinct` keeps the first occurrence of each element. To do that it remembers every distinct element it has passed on, in a hash set that grows with the number of distinct elements. To remove duplicates by a key rather than by full equality, write a small `distinctBy` gatherer; the JDK does not provide one, and [gatherers](/stream-gatherers#stateless-stateful) builds it.

`sorted()` sorts by natural order, and `sorted(comparator)` by the comparator it is given. On an ordered stream the sort is stable: elements that compare as equal keep their encounter order. The words `gather`, `map`, `flatMap` and `fold`, sorted by length and then alphabetically, come out as `map`, `fold`, `gather`, `flatMap`.

`sorted` is the strongest kind of stateful operation, a **full barrier**. It cannot pass on its first element until it has seen the last one, because the last one might be the smallest. A `peek` placed before `sorted` makes the barrier visible:

```java id="barrier"
        Stream.of("c", "a", "b")
                .peek(s -> System.out.println("before sorted: " + s))
                .sorted()
                .forEach(s -> System.out.println("after sorted: " + s));
```

All three `before sorted` lines print before the first `after sorted` line (Figure 3). Everywhere else in a pipeline, elements travel down one at a time; at a barrier the flow stops until the input is exhausted. So `sorted` never produces anything on an infinite stream, and it buffers its whole input in memory. Put it as late in the pipeline as possible, after the filters that shrink the data.

![A sequence diagram with three lifelines: peek, sorted and forEach. The elements c, a and b travel from peek to sorted one after another. A band marks the moment sorted has seen the last element. Only then do a, b and c travel from sorted to forEach.](figures/barrier.svg)

*Figure 3. sorted is a full barrier: every element passes peek before the first one leaves sorted.*

<details><summary>Full program and output</summary>

```java id="distinct-sorted-full"
package vf.ch12;

import java.util.Comparator;
import java.util.List;
import java.util.stream.Stream;

public class DistinctSorted {

    record Point(int x, int y) {}

    public static void main(String[] args) {
        List<Point> unique = Stream.of(
                        new Point(1, 2), new Point(3, 4),
                        new Point(1, 2))
                .distinct()                   // uses equals/hashCode
                .toList();
        System.out.println(unique);

        List<String> byLength =
                Stream.of("gather", "map", "flatMap", "fold")
                .sorted(Comparator.comparingInt(String::length)
                        .thenComparing(Comparator.naturalOrder()))
                .toList();
        System.out.println(byLength);

        Stream.of("c", "a", "b")
                .peek(s -> System.out.println("before sorted: " + s))
                .sorted()
                .forEach(s -> System.out.println("after sorted: " + s));
    }
}
```

```text id="distinct-sorted-out" output-of="distinctsorted"
[Point[x=1, y=2], Point[x=3, y=4]]
[map, fold, gather, flatMap]
before sorted: c
before sorted: a
before sorted: b
after sorted: a
after sorted: b
after sorted: c
```

</details>

> [!DEEPER] Going deeper
> `distinct().sorted()` and `sorted().distinct()` give the same result for well-behaved types, but they do different work. Sorting by natural order sets the stream's internal `SORTED` flag, and a `distinct` that sees this flag knows that equal elements are now next to each other. It keeps no hash set at all and compares each element with the previous one using `equals`, in constant memory. With six `Tag` records whose `hashCode` counts its calls, `distinct().sorted()` calls `hashCode` 6 times and `sorted().distinct()` calls it 0 times.
>
> The shortcut assumes that elements which are equal also compare as equal. The documentation of `Comparable` calls this being **consistent with equals** and strongly recommends it without requiring it. A `Word` record whose natural order compares lengths alone breaks it. For the words `ab`, `cd`, `ab`, all of length 2, the stable sort leaves them in their original order, the adjacent-only `distinct` finds no equal neighbours, and the duplicate survives: `sorted().distinct()` returns three words where `distinct().sorted()` returns two. Passing the same ordering as `sorted(Comparator.naturalOrder())` removes the duplicate again, because only the no-argument `sorted()` sets the flag. After a comparator the stream cannot know what order the elements are in, and `distinct` goes back to hashing. `BigDecimal` is the best-known JDK type whose natural order is inconsistent with equals: `1.0` and `1.00` compare as equal but are not `equals`. Make a natural order consistent with `equals`, and express partial orders as named comparators.

<details><summary>The Tag and Word experiment</summary>

```java id="sorted-distinct-full"
package vf.ch12;

import java.util.Comparator;
import java.util.List;
import java.util.stream.Stream;

public class SortedDistinct {

    static int hashCalls;

    /** A tag whose hashCode is counted. */
    record Tag(String name) implements Comparable<Tag> {
        @Override
        public int hashCode() {
            hashCalls++;
            return name.hashCode();
        }

        @Override
        public int compareTo(Tag other) {
            return name.compareTo(other.name);
        }
    }

    /** Natural order by length only: inconsistent with equals. */
    record Word(String text) implements Comparable<Word> {
        @Override
        public int compareTo(Word other) {
            return Integer.compare(text.length(),
                                   other.text.length());
        }
    }

    public static void main(String[] args) {
        List<Tag> tags = Stream.of("b", "a", "c", "a", "b", "a")
                .map(Tag::new).toList();
        hashCalls = 0;
        List<Tag> hashed = tags.stream().distinct().sorted().toList();
        int first = hashCalls;
        hashCalls = 0;
        List<Tag> sorted = tags.stream().sorted().distinct().toList();
        System.out.println(hashed + " hashCode calls: " + first);
        System.out.println(sorted + " hashCode calls: " + hashCalls);

        List<Word> words = Stream.of("ab", "cd", "ab")
                .map(Word::new).toList();
        System.out.println(
                words.stream().distinct().sorted().toList());
        System.out.println(
                words.stream().sorted().distinct().toList());
        System.out.println(words.stream()
                .sorted(Comparator.naturalOrder())
                .distinct().toList());
    }
}
```

```text id="sorted-distinct-out" output-of="sorteddistinct"
[Tag[name=a], Tag[name=b], Tag[name=c]] hashCode calls: 6
[Tag[name=a], Tag[name=b], Tag[name=c]] hashCode calls: 0
[Word[text=ab], Word[text=cd]]
[Word[text=ab], Word[text=cd], Word[text=ab]]
[Word[text=ab], Word[text=cd]]
```

</details>

<Quiz id="q3" />

## limit and skip {#limit-skip}

`limit(n)` passes the first n elements and then short-circuits, and `skip(n)` discards the first n elements and passes the rest. Together they cut a page out of a sequence. The method `page(items, number, size)` returns `items.stream()` followed by `skip((long) number * size)`, `limit(size)` and `toList()`. The cast to `long` stops the product overflowing `int` before it reaches `skip`, which takes a `long`. Over the numbers 1 to 11 with pages of 4, pages 0, 1 and 2 are `[1, 2, 3, 4]`, `[5, 6, 7, 8]` and `[9, 10, 11]`, and page 3 is empty.

<details><summary>Full program, output and a few combinations at the jshell prompt</summary>

```java id="limit-skip-full"
package vf.ch12;

import java.util.List;
import java.util.stream.IntStream;

public class LimitSkip {

    static <T> List<T> page(List<T> items, int number, int size) {
        return items.stream()
                .skip((long) number * size)
                .limit(size)
                .toList();
    }

    public static void main(String[] args) {
        List<Integer> items =
                IntStream.rangeClosed(1, 11).boxed().toList();
        for (int n = 0; n < 4; n++) {
            System.out.println("page " + n + ": " + page(items, n, 4));
        }
    }
}
```

```text id="limit-skip-out" output-of="limitskip"
page 0: [1, 2, 3, 4]
page 1: [5, 6, 7, 8]
page 2: [9, 10, 11]
page 3: []
```

```console id="ops-jsh"
jshell> Stream.of(List.of(1, 2), List.of(3), List.<Integer>of()).flatMap(List::stream).toList()
$1 ==> [1, 2, 3]

jshell> Stream.of(4, 1, 4, 2, 1).distinct().toList()
$2 ==> [4, 1, 2]

jshell> Stream.of(4, 1, 4, 2, 1).sorted().toList()
$3 ==> [1, 1, 2, 4, 4]

jshell> Stream.of(1, 2, 3, 4, 5).skip(1).limit(3).toList()
$4 ==> [2, 3, 4]

jshell> Stream.of(1, 2, 3, 10, 4).takeWhile(x -> x < 5).toList()
$5 ==> [1, 2, 3]

jshell> Stream.of(1, 2, 3, 10, 4).dropWhile(x -> x < 5).toList()
$6 ==> [10, 4]
```

</details>

On a sequential stream both operations are cheap, but `skip` still has to *produce* every element it skips: `page(items, 1000, 4)` makes the source produce 4,000 elements and throws them away. That is fine for a list in memory; for a database, ask the database for the page. In parallel streams, `limit` and `skip` on ordered data are among the most expensive operations, because the threads must agree on which elements count as first ([parallel streams](/parallel-streams#ordering)).

## What stateful operations cost {#stateful-cost}

Stateful operations range from `limit`, which remembers one counter, to `sorted`, which remembers everything. Two experiments make the costs concrete.

### A barrier stops short-circuiting {#barrier-cost}

A comparator that counts its calls shows what three ways of finding small elements do with 10,000 random integers. `min` compares each element with the smallest so far, which takes $n - 1$ comparisons, 9,999 here. `sorted().findFirst()` asks for the same element, but `findFirst` cannot short-circuit through a barrier: `sorted` has to sort all 10,000 elements first, which took 120,308 comparisons, close to $n \log_2 n \approx 133{,}000$. That is about 12 times the work for the same answer. `sorted().limit(10)` costs exactly the same 120,308 comparisons, because `limit` stops only what comes after the barrier. Short-circuiting travels upstream until it meets a full barrier and stops there.

For the smallest or largest element, use `min` or `max`. For the k smallest of many, use a collector or gatherer that keeps only k elements ([custom collectors](/custom-collectors#top-n)), and write `sorted().limit(k)` only when the input is small or you need all of it sorted anyway.

### distinct is no barrier, but it remembers {#distinct-memory}

`distinct` passes each new element on at once, so it works on infinite streams, but it cannot know that no new elements are coming. The second experiment's stream cycles through 0, 1 and 2 forever; to keep it finite, its source throws an exception after a million elements. `distinct().limit(3)` returns `[0, 1, 2]` after pulling 3 elements. `distinct().limit(4)` gives up after 1,000,000 pulls: `distinct` rejects every further element as a duplicate, `limit` waits for a fourth element that never comes, and without the guard the program would spin forever at full speed, using no extra memory, which makes the bug hard to spot. `takeWhile`, and `filter` followed by `findFirst`, fail in the same way: a short-circuiting operation finishes only if the elements it waits for exist.

<details><summary>Full program and output</summary>

```java id="stateful-cost-full"
package vf.ch12;

import java.util.Comparator;
import java.util.List;
import java.util.Random;
import java.util.stream.Stream;

public class StatefulCost {

    static long comparisons;

    static final Comparator<Integer> COUNTING = (a, b) -> {
        comparisons++;
        return Integer.compare(a, b);
    };

    static int pulled;

    /** 0, 1, 2, 0, 1, 2, ... that gives up after a million pulls. */
    static Stream<Integer> cycle() {
        return Stream.iterate(0, i -> (i + 1) % 3)
                .map(i -> {
                    if (++pulled == 1_000_000) {
                        throw new IllegalStateException("gave up");
                    }
                    return i;
                });
    }

    public static void main(String[] args) {
        List<Integer> data = new Random(42).ints(10_000, 0, 1_000_000)
                .boxed().toList();

        comparisons = 0;
        data.stream().min(COUNTING);
        System.out.printf("min()                  %,7d%n",
                comparisons);
        comparisons = 0;
        data.stream().sorted(COUNTING).findFirst();
        System.out.printf("sorted().findFirst()   %,7d%n",
                comparisons);
        comparisons = 0;
        data.stream().sorted(COUNTING).limit(10).toList();
        System.out.printf("sorted().limit(10)     %,7d%n",
                comparisons);

        pulled = 0;
        System.out.println(cycle().distinct().limit(3).toList()
                + " after " + pulled + " pulls");
        pulled = 0;
        try {
            cycle().distinct().limit(4).toList();
        } catch (IllegalStateException e) {
            System.out.printf("limit(4): %s after %,d pulls%n",
                    e.getMessage(), pulled);
        }
    }
}
```

```text id="stateful-cost-out" output-of="statefulcost"
min()                    9,999
sorted().findFirst()   120,308
sorted().limit(10)     120,308
[0, 1, 2] after 3 pulls
limit(4): gave up after 1,000,000 pulls
```

</details>

- `limit` and `skip` remember a counter. On an infinite stream `limit` ends it, and `skip` is harmless.
- `takeWhile` and `dropWhile` remember one flag. `takeWhile` ends an infinite stream if some element fails the predicate.
- `distinct` remembers every distinct element, or only the previous one after `sorted()`. It passes elements on, but a later `limit` that asks for too many hangs.
- `sorted` remembers every element and on an infinite stream never emits anything.

<Quiz id="q4" />

## takeWhile and dropWhile {#takewhile}

`takeWhile` and `dropWhile` arrived in Java 9. `takeWhile` passes elements as long as a predicate holds and stops at the first element for which it fails. `dropWhile` discards elements as long as the predicate holds and passes everything from the first failure on. They are the positional relatives of `filter`: `filter` tests every element, while `takeWhile` stops looking at the first failure (Figure 4).

![Four rows of marbles under the predicate x less than 5. The source row is 1, 2, 3, 10, 4. The takeWhile row keeps 1, 2 and 3 and then stops at 10. The dropWhile row keeps 10 and 4. The filter row keeps 1, 2, 3 and 4, skipping only 10.](figures/while-marbles.svg)

*Figure 4. takeWhile keeps the leading run, dropWhile keeps the rest, and filter tests every element.*

For the source 1, 2, 3, 10, 4 and the predicate `x < 5`, `takeWhile` gives 1, 2, 3, `dropWhile` gives 10, 4, and `filter` gives 1, 2, 3, 4. The 4 after the 10 passes `filter` but comes too late for `takeWhile`. The same pair splits a log at its first error: over the lines `INFO start`, `INFO load`, `ERROR disk full`, `INFO retry` and `ERROR again`, a `takeWhile` that stops at the first line starting with `ERROR` keeps the first two lines, and a `dropWhile` with the same predicate keeps the last three.

Because `takeWhile` short-circuits, it stops an infinite stream at a condition where `limit` stops it at a count. `Stream.iterate(1, x -> x * 2)` followed by `takeWhile(x -> x < 1_000)` produces the ten powers of two from 1 to 512.

On input sorted by the key the predicate tests, a predicate such as `x < 5` stays false once it has turned false, so `takeWhile` and `filter` keep the same elements and `takeWhile` wins because it stops reading. On input sorted by another key they differ.

> [!WARNING]
> On an ordered stream, the elements before the first failure are well defined. On an unordered stream, such as one over a `Set`, they are not. For an unordered stream the specification lets `takeWhile(x -> x < 10)` over `Set.of(1, 2, 3, 10, 11, 12)` return any subset of 1, 2 and 3, including none. The JDK, run sequentially, returns those that come before the first larger element in the set's iteration order, and that order changes from run to run. Sort first, or use `filter`, which does not depend on order.

<details><summary>Full program and output</summary>

```java id="take-drop-full"
package vf.ch12;

import java.util.List;
import java.util.Set;
import java.util.stream.Stream;

public class TakeDropWhile {

    public static void main(String[] args) {
        List<String> log = List.of("INFO start", "INFO load",
                "ERROR disk full", "INFO retry", "ERROR again");

        List<String> beforeError = log.stream()
                .takeWhile(line -> !line.startsWith("ERROR"))
                .toList();
        List<String> fromError = log.stream()
                .dropWhile(line -> !line.startsWith("ERROR"))
                .toList();
        System.out.println(beforeError);
        System.out.println(fromError);

        List<Integer> powers = Stream.iterate(1, x -> x * 2)
                .takeWhile(x -> x < 1_000)
                .toList();
        System.out.println(powers);

        Set<Integer> numbers = Set.of(1, 2, 3, 10, 11, 12);
        List<Integer> small = numbers.stream()
                .takeWhile(x -> x < 10)        // depends on set order!
                .toList();
        System.out.println(small.size() <= 3);
    }
}
```

```text id="take-drop-out" output-of="takedropwhile"
[INFO start, INFO load]
[ERROR disk full, INFO retry, ERROR again]
[1, 2, 4, 8, 16, 32, 64, 128, 256, 512]
true
```

</details>

<Quiz id="q5" />

## peek, and when it does not run {#peek}

`peek` runs an action on each element and passes the element on unchanged. Use it only for debugging, because the stream may skip operations whose results cannot change the outcome. Over a list of the three words `map`, `filter` and `reduce`, a pipeline of `peek` and `count` prints nothing from `peek` and returns 3. The stream knows its size from the list, nothing in the pipeline can change that size, and since Java 9 `count` returns it without visiting the elements. Put a `filter` that keeps words longer than three letters before the `peek`, and the size is no longer known, so the elements are visited: `peek` prints `filter` and `reduce`, and `count` returns 2.

<details><summary>Full program and output</summary>

```java id="peek-pitfall-full"
package vf.ch12;

import java.util.List;

public class PeekPitfall {

    public static void main(String[] args) {
        List<String> words = List.of("map", "filter", "reduce");
        long n = words.stream()
                .peek(w -> System.out.println("peek " + w))
                .count();                  // may skip the pipeline
        System.out.println("count = " + n);

        long m = words.stream()
                .filter(w -> w.length() > 3)
                .peek(w -> System.out.println("peek " + w))
                .count();              // must evaluate: size unknown
        System.out.println("count = " + m);
    }
}
```

```text id="peek-pitfall-out" output-of="peekpitfall"
count = 3
peek filter
peek reduce
count = 2
```

</details>

The documentation permits this explicitly: an action in `peek`, like a lambda in `map`, may run fewer times than you expect, or not at all. On JDK 25 three rules explain when it runs, and the box below shows them on a list of 6 numbers.

- **A known size skips the traversal.** `count()` returns the size without visiting anything when the whole pipeline keeps the size known. `map` keeps it, and so does `sorted`, so `sorted().count()` does not even sort. `skip` and `limit` on a sized stream compute the new size by arithmetic. Only operations whose output size depends on the elements (`filter`, `distinct`, `flatMap`, `mapMulti` and the two `while` operations) force a traversal. [Terminal operations](/stream-terminal-operations#count) returns to `count`.
- **Short-circuiting stops early.** `findFirst` needs one element, `anyMatch` stops at the first match, and `limit(2)` stops after two elements. `peek` sees only what was pulled.
- **A barrier pulls everything.** Behind `sorted`, even `findFirst` makes `peek` see all six elements.

None of these rules is a promise; they are optimizations the specification permits, and they have changed between releases. A silent debugging aid is an inconvenience, while program logic that silently does not run is a bug.

> [!REALRUN] On a real machine
> The method `probe` puts a counting `peek` directly after the list `[5, 3, 8, 1, 9, 2]`, applies a terminal operation, and prints the result and how often `peek` ran:
>
> ```java id="peek-probe"
>     /** Runs a terminal operation and reports how often peek ran. */
>     static void probe(String label,
>                       Function<Stream<Integer>, Object> terminal) {
>         peeked = 0;
>         Stream<Integer> watched = List.of(5, 3, 8, 1, 9, 2).stream()
>                 .peek(x -> peeked++);
>         Object result = terminal.apply(watched);
>         System.out.printf("%-26s %-10s peek ran %d%n",
>                 label, result, peeked);
>     }
> ```
>
> ```java id="peek-cases"
>         probe("count()", s -> s.count());
>         probe("map(..).count()", s -> s.map(x -> x * 2).count());
>         probe("sorted().count()", s -> s.sorted().count());
>         probe("skip(2).count()", s -> s.skip(2).count());
>         probe("filter(..).count()",
>               s -> s.filter(x -> x > 2).count());
>         probe("distinct().count()", s -> s.distinct().count());
>         probe("findFirst()", s -> s.findFirst().orElseThrow());
>         probe("anyMatch(x -> x > 7)", s -> s.anyMatch(x -> x > 7));
>         probe("sorted().findFirst()",
>               s -> s.sorted().findFirst().orElseThrow());
>         probe("limit(2).toList()", s -> s.limit(2).toList());
> ```
>
> On JDK 25 it prints the following. `anyMatch(x -> x > 7)` stops at the third element, 8.
>
> ```text id="peek-runs-out" output-of="peekruns"
> count()                    6          peek ran 0
> map(..).count()            6          peek ran 0
> sorted().count()           6          peek ran 0
> skip(2).count()            4          peek ran 0
> filter(..).count()         4          peek ran 6
> distinct().count()         6          peek ran 6
> findFirst()                5          peek ran 1
> anyMatch(x -> x > 7)       true       peek ran 3
> sorted().findFirst()       1          peek ran 6
> limit(2).toList()          [5, 3]     peek ran 2
> ```

<Quiz id="q6" />

## Non-interference and stateless behaviour {#non-interference}

The lambdas and method references passed to stream operations are called **behavioural parameters**, and the `java.util.stream` documentation puts two requirements on them. They must be **non-interfering**, which means they must not modify the stream's source while the pipeline runs. And they should be **stateless**: their result must not depend on state that can change while the pipeline runs, such as a set that earlier elements filled. A pipeline whose parameters obey both rules is safe to run in parallel and to optimize: given a deterministic terminal operation (not `findAny` or `forEach`) and, for a reduction, an associative function, it gives the same result sequentially or in parallel, whatever the stream decides to skip.

```java title="NonInterference.java"
import java.util.ArrayList;
import java.util.ConcurrentModificationException;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.stream.Stream;

public class NonInterference {
    public static void main(String[] args) {
        List<Integer> numbers = new ArrayList<>(List.of(1, 2, 3));
        try {
            numbers.stream().map(n -> n * 10)
                   .forEach(numbers::add);     // modifies the source
        } catch (ConcurrentModificationException e) {
            System.out.println(e.getClass().getSimpleName());
        }
        System.out.println(numbers);

        Set<Integer> seen = new HashSet<>();   // state shared by all calls
        List<Integer> risky = Stream.of(3, 1, 3, 2, 1)
                .filter(seen::add).toList();   // stateful predicate
        List<Integer> safe = Stream.of(3, 1, 3, 2, 1).distinct().toList();
        System.out.println(risky + " " + safe);
    }
}
```

The first pipeline adds to the list it is streaming. The list's spliterator hands over the three elements it saw at the start, so 10, 20 and 30 are added, and only at the end does it notice that the list has changed and throw `ConcurrentModificationException`. By then the list is already `[1, 2, 3, 10, 20, 30]`. The check is best-effort, and other sources may not make it at all. For well-behaved sources such as the JDK's collections, changes made before the terminal operation starts are allowed and are seen by the stream; changes made while it runs are interference.

The second pipeline gives the right answer, `[3, 1, 2]`, the same as `distinct`, and it is still wrong. `filter(seen::add)` depends on a `HashSet` that earlier elements filled. In parallel, several threads would call `add` on an unsynchronized set at once, and even with a concurrent set the stream would no longer keep the *first* occurrence of each value. `distinct` does the same job and stays correct in parallel. When a lambda needs to remember earlier elements, use a stateful operation that the stream manages: `distinct`, `sorted`, a [collector](/collectors-in-depth) or a [gatherer](/stream-gatherers).

<details><summary>Output</summary>

```text id="non-interference-out" output-of="NonInterference.java"
ConcurrentModificationException
[1, 2, 3, 10, 20, 30]
[3, 1, 2] [3, 1, 2]
```

</details>

<Quiz id="q7" />

## Bridges to primitive streams {#bridges}

`mapToInt`, `mapToLong` and `mapToDouble` turn a stream of objects into a stream of primitives, which has numeric terminal operations such as `sum` and `average` and avoids boxing every number. `mapToObj` goes the other way, and `boxed` wraps each primitive in its wrapper class. The total quantity over all orders is a `flatMap` to the items, then `mapToInt(Order.Item::quantity)` and `sum()`, which gives $3 + 1 + 2 + 1 + 10 = 17$. `IntStream.rangeClosed(1, 3)` followed by `mapToObj(i -> "#" + i)` gives the labels `#1`, `#2` and `#3`, and `IntStream.of(3, 1, 2).sorted().boxed()` gives a `Stream<Integer>` of 1, 2 and 3. `flatMapToInt`, `mapMultiToInt` and their `long` and `double` variants complete the set, and [primitive streams](/primitive-streams#crossing) covers them in depth.

<details><summary>Full program and output</summary>

```java id="bridges-full"
package vf.ch12;

import java.util.List;
import java.util.stream.IntStream;

public class Bridges {

    public static void main(String[] args) {
        List<Order> orders = Order.sample();
        int totalQuantity = orders.stream()
                .flatMap(o -> o.items().stream())
                .mapToInt(Order.Item::quantity)       // to IntStream
                .sum();

        List<String> labels = IntStream.rangeClosed(1, 3)
                .mapToObj(i -> "#" + i)               // back to objects
                .toList();

        List<Integer> boxed = IntStream.of(3, 1, 2)
                .sorted()
                .boxed()                              // Stream<Integer>
                .toList();
        System.out.println(totalQuantity + " " + labels + " " + boxed);
    }
}
```

```text id="bridges-out" output-of="bridges"
17 [#1, #2, #3] [1, 2, 3]
```

</details>

## Mode switches and resources {#mode-switches}

Four more intermediate operations leave the elements alone and change a property of the whole pipeline.

- `parallel()` and `sequential()` set the execution mode of the *entire* pipeline, including the stages before the call. If both appear, the last call wins. [Parallel streams](/parallel-streams#nq-model) discusses when parallel execution pays off.
- `unordered()` declares that the order of the results does not matter, which can make `distinct`, `limit` and `skip` cheaper in parallel.
- `onClose(Runnable)` registers an action to run when the stream is closed. Streams over I/O resources, such as the one `Files.lines` returns, use it to close the file, which is why they belong in a try-with-resources statement ([streams everywhere](/streams-everywhere#files)).

`Stream` implements `AutoCloseable`, so the try-with-resources statement from [exception handling](/java-exception-handling) closes it at the end of the block and runs the registered actions: a stream of `"a"` and `"b"` with an `onClose` action that prints `closed` prints `a`, `b` and then `closed`. A terminal operation does not close a stream. Most streams hold no resource, but one that wraps a file must be closed by its user.

<details><summary>Full program and output</summary>

```java id="resources-full"
package vf.ch12;

import java.util.stream.Stream;

public class Resources {

    public static void main(String[] args) {
        try (Stream<String> lines = Stream.of("a", "b")
                .onClose(() -> System.out.println("closed"))) {
            lines.forEach(System.out::println);
        }
    }
}
```

```text id="resources-out" output-of="resources"
a
b
closed
```

</details>

## flatMap over nested and recursive data {#nested}

The examples so far flattened one level, orders into items. Three deeper shapes are worth recognizing.

**Maps of lists.** A map from team names to member lists is flattened by streaming its entries and flat-mapping each entry's list. The inner lambda can still see the entry, so each result combines the outer key with the inner value. With the teams core (ada and alan), ops (grace) and an empty team, the result is `[ada@core, alan@core, grace@ops]`. This is the stream form of a nested loop whose body uses both loop variables, and the empty team again contributes nothing.

**Trees.** A tree is a value that contains more values of its own type, and flattening it is naturally recursive: a node's stream is the node itself followed by the flattened streams of its children. A `Category` record with a name and a list of children writes this as `Stream.concat` of `Stream.of(this)` and the children's stream after `flatMap(Category::flatten)`. For a root `all` with children `food` (holding `fruit` and `bread`) and `drink` (holding `tea`), the names come out as `[all, food, fruit, bread, drink, tea]`, a depth-first, pre-order walk. The walk is lazy (since JDK 10), so a short-circuiting terminal operation stops it early. Each level of the tree adds a level of nested streams, so a degenerate tree tens of thousands of levels deep can overflow the call stack; for such data an explicit stack in a loop, or a [custom spliterator](/stream-internals#custom-spliterator), is safer.

**Chains of optional values.** When a lookup may fail and the record it finds has an optional part, applying `flatMap(Optional::stream)` twice flattens both levels of absence. Looking up `ada` (found, lives in London), `alan` (found, no address) and `nobody` (not found) and keeping the cities gives `[London]`. The program's comments give the element type after each step, the easiest way to follow a pipeline that mixes streams and optionals.

<details><summary>Full program and output</summary>

```java id="nested-full"
package vf.ch12;

import java.util.List;
import java.util.Map;
import java.util.Optional;
import java.util.TreeMap;
import java.util.stream.Stream;

public class Nested {

    record Category(String name, List<Category> children) {

        static Category of(String name, Category... children) {
            return new Category(name, List.of(children));
        }

        /** This category and all its descendants, depth-first. */
        Stream<Category> flatten() {
            return Stream.concat(Stream.of(this),
                    children.stream().flatMap(Category::flatten));
        }
    }

    record Address(String city) {}

    record Customer(String name, Optional<Address> address) {}

    static Optional<Customer> find(String name) {
        return switch (name) {
            case "ada" -> Optional.of(new Customer("ada",
                    Optional.of(new Address("London"))));
            case "alan" -> Optional.of(new Customer("alan",
                    Optional.empty()));
            default -> Optional.empty();
        };
    }

    public static void main(String[] args) {
        Map<String, List<String>> teams = new TreeMap<>(Map.of(
                "core", List.of("ada", "alan"),
                "ops", List.of("grace"),
                "empty", List.of()));
        List<String> memberships = teams.entrySet().stream()
                .flatMap(e -> e.getValue().stream()
                        .map(member -> member + "@" + e.getKey()))
                .toList();
        System.out.println(memberships);

        Category root = Category.of("all",
                Category.of("food", Category.of("fruit"),
                                    Category.of("bread")),
                Category.of("drink", Category.of("tea")));
        List<String> names = root.flatten()
                .map(Category::name)
                .toList();
        System.out.println(names);

        List<String> cities = Stream.of("ada", "alan", "nobody")
                .map(Nested::find)                // Optional<Customer>
                .flatMap(Optional::stream)        // Customer
                .map(Customer::address)           // Optional<Address>
                .flatMap(Optional::stream)        // Address
                .map(Address::city)
                .toList();
        System.out.println(cities);
    }
}
```

```text id="nested-out" output-of="nested"
[ada@core, alan@core, grace@ops]
[all, food, fruit, bread, drink, tea]
[London]
```

</details>

## Case study: cleaning a messy data set {#clean-data}

This customer export from another system has comment lines, a header, a blank line, stray spaces, inconsistent case, a duplicate written differently, an invalid email address and a line that is not a record at all:

```java id="clean-raw"
    static final String EXPORT = """
            # customer export, generated 2026-03-04
            name,email,country

              Ada Lovelace , ADA@example.org ,GB
            Alan Turing,alan@example.org,gb
            # duplicate of Ada, differently written
            ada lovelace,ada@example.org , GB
            Grace Hopper,grace@example,US
            Edsger Dijkstra,edsger@example.org,NL
            broken line without commas
            Barbara Liskov,barbara@example.org,us
            """;
```

The goal is a list of unique, valid customers, sorted by country and then by name. The parsing method is written for `mapMulti`. It passes a `Customer` record to its consumer only when the line has three fields and a valid email address. On the way it normalizes names to title case, email addresses to lower case and countries to upper case. The pipeline reads as a numbered list of cleaning steps that uses almost every operation of this chapter:

```java id="clean-pipeline"
        List<Customer> clean = EXPORT.lines()
                .map(String::strip)                   // 1. normalize
                .filter(l -> !l.isEmpty())            // 2. cheap drops
                .filter(l -> !l.startsWith("#"))
                .skip(1)                              // 3. the header
                .<Customer>mapMulti(CleanData::parse) // 4. parse, drop
                .distinct()                           // 5. duplicates
                .sorted(Comparator.comparing(Customer::country)
                        .thenComparing(Customer::name)) // 6. order
                .toList();
```

Of the 11 lines, four customers survive: Ada Lovelace and Alan Turing from GB, Edsger Dijkstra from NL and Barbara Liskov from US. The comment lines and the blank line go in step 2, the header in step 3, and the broken line and Grace's address, whose domain has no dot, in step 4. The second Ada survives parsing, but after normalization her record equals the first one, so `distinct` removes her in step 5. That works only because normalization comes before `distinct`; deduplicating the raw strings would have kept both.

<details><summary>Full program and output</summary>

```java id="clean-full"
package vf.ch12;

import java.util.Arrays;
import java.util.Comparator;
import java.util.List;
import java.util.Locale;
import java.util.function.Consumer;
import java.util.stream.Collectors;

/** Turning a messy export into clean, unique, sorted records. */
public class CleanData {

    static final String EXPORT = """
            # customer export, generated 2026-03-04
            name,email,country

              Ada Lovelace , ADA@example.org ,GB
            Alan Turing,alan@example.org,gb
            # duplicate of Ada, differently written
            ada lovelace,ada@example.org , GB
            Grace Hopper,grace@example,US
            Edsger Dijkstra,edsger@example.org,NL
            broken line without commas
            Barbara Liskov,barbara@example.org,us
            """;

    record Customer(String name, String email, String country) {}

    static void parse(String line, Consumer<Customer> out) {
        String[] f = line.split(",");
        if (f.length != 3) {
            return;                                  // drop the row
        }
        String email = f[1].strip().toLowerCase(Locale.ROOT);
        if (!email.matches("[^@]+@[^@]+\\.[a-z]+")) {
            return;                                  // invalid email
        }
        out.accept(new Customer(titleCase(f[0].strip()), email,
                f[2].strip().toUpperCase(Locale.ROOT)));
    }

    static String titleCase(String name) {
        return Arrays.stream(name.split("\\s+"))
                .map(w -> w.substring(0, 1).toUpperCase(Locale.ROOT)
                        + w.substring(1).toLowerCase(Locale.ROOT))
                .collect(Collectors.joining(" "));
    }

    public static void main(String[] args) {
        List<Customer> clean = EXPORT.lines()
                .map(String::strip)                   // 1. normalize
                .filter(l -> !l.isEmpty())            // 2. cheap drops
                .filter(l -> !l.startsWith("#"))
                .skip(1)                              // 3. the header
                .<Customer>mapMulti(CleanData::parse) // 4. parse, drop
                .distinct()                           // 5. duplicates
                .sorted(Comparator.comparing(Customer::country)
                        .thenComparing(Customer::name)) // 6. order
                .toList();
        clean.forEach(c -> System.out.printf("%-2s %-16s %s%n",
                c.country(), c.name(), c.email()));
    }
}
```

```text id="clean-out" output-of="cleandata"
GB Ada Lovelace     ada@example.org
GB Alan Turing      alan@example.org
NL Edsger Dijkstra  edsger@example.org
US Barbara Liskov   barbara@example.org
```

</details>

Three rules produced this order of steps.

- **Cheap filters first.** Dropping blank and comment lines costs a character test, while parsing costs a split and a regular expression. Each line removed early is work saved in every later step.
- **Normalize before comparing.** `distinct` uses `equals` and `sorted` uses the comparator, and both must see values in a canonical form.
- **Barriers last.** `sorted` buffers everything it receives, so it should receive as little as possible.

> [!WARNING]
> `skip(1)` is positional. It removes the header only because the comment and blank lines were filtered out first, which makes the header the first remaining line. Move `skip(1)` before the filters and it removes the first comment instead; the header is then parsed as a customer named Name, and only the email check happens to reject it. When you can, recognize a header by its content rather than by its position.

<Quiz id="q8" />

## Sorting by several keys {#multi-key-sort}

[Comparators, the functional way](/comparators-the-functional-way#keys) builds comparators in detail; here is the pattern stream code uses most, a comparator built from several keys, each with its own direction and rule for missing values. Five tasks have a project, a priority, an owner that may be `null`, and a title. The comparator `triage` groups by project; within a project it puts priority 1 before priority 2; among equal priorities it puts owned tasks before unowned ones, alphabetically by owner; and finally it orders by title in reverse.

<details><summary>Full program and output</summary>

```java id="multi-key-full"
package vf.ch12;

import static java.util.Comparator.comparing;
import static java.util.Comparator.comparingInt;
import static java.util.Comparator.naturalOrder;
import static java.util.Comparator.nullsLast;
import static java.util.Comparator.reverseOrder;

import java.util.Comparator;
import java.util.List;

public class MultiKeySort {

    record Task(String project, int priority, String owner,
                String title) {}

    public static void main(String[] args) {
        List<Task> tasks = List.of(
                new Task("tally", 2, "ada", "parse ledger"),
                new Task("web", 1, null, "fix login"),
                new Task("tally", 1, "alan", "balance report"),
                new Task("web", 1, "grace", "cache headers"),
                new Task("tally", 2, null, "import csv"));
        Comparator<Task> triage =
                comparing(Task::project)                 // group
                .thenComparing(comparingInt(Task::priority))
                .thenComparing(Task::owner,
                               nullsLast(naturalOrder())) // unowned
                .thenComparing(Task::title, reverseOrder());

        List<String> board = tasks.stream()
                .sorted(triage)
                .map(t -> "%-5s P%d %-5s %s".formatted(t.project(),
                        t.priority(),
                        t.owner() == null ? "-" : t.owner(),
                        t.title()))
                .toList();
        board.forEach(System.out::println);
    }
}
```

```text id="multi-key-out" output-of="multikeysort"
tally P1 alan  balance report
tally P2 ada   parse ledger
tally P2 -     import csv
web   P1 grace cache headers
web   P1 -     fix login
```

</details>

Each `thenComparing` is consulted only when all the keys before it are equal. `nullsLast(naturalOrder())` wraps the owner's comparator so that a missing owner sorts after every present one, where a plain `naturalOrder()` would throw a `NullPointerException`. In the result, the tally project's two tasks of priority 2 are ordered by owner, ada's before the unowned one, and in the web project grace's task comes before the unowned one.

A named comparator, built once and passed to `sorted`, documents the order and can be tested on its own. Since `sorted` is stable, elements equal on every key keep their original order. When a key needs the reverse direction, put `reverseOrder()` inside `nullsLast`. Writing `nullsLast(naturalOrder()).reversed()` reverses the null rule as well and moves the missing values to the front.

## Choosing the right operation {#choosing}

The table maps common intentions to the operation that expresses them, and to the one that is often used instead but fits worse.

| You want to | Use | Rather than |
|---|---|---|
| keep some elements | `filter` | `flatMap` to an empty stream |
| transform each element | `map` | `peek` with a mutation |
| turn each element into the elements of a collection | `flatMap` | nested `forEach` |
| turn each element into a few computed values | `mapMulti` | `flatMap` of `Stream.of` |
| keep the elements of one subtype | `mapMulti`, or `filter` then `map` with a cast | an unchecked cast |
| remove equal elements | `distinct` | a `HashSet` in a lambda |
| remove elements with an equal key | a `distinctBy` gatherer you write | `distinct` on a projection |
| take a prefix by count | `limit` | a counter in a lambda |
| take a prefix by condition, on ordered data | `takeWhile` | `filter`, which never stops |
| drop a prefix by condition | `dropWhile` | `skip` with a computed count |
| sort | `sorted`, late in the pipeline | sorting a collected list and streaming it again |
| do `int` arithmetic | `mapToInt` | `map` to `Integer` |
| look at elements while debugging | `peek` | a `map` that returns its argument |
| carry state across elements | a gatherer or a collector | shared mutable state |

When no row fits, the job is often not an intermediate operation at all. Anything that must see every element to produce one result, such as a total or a map of groups, belongs in a reduction or a collector at the end of the pipeline, and that is where [terminal operations](/stream-terminal-operations) takes over.
