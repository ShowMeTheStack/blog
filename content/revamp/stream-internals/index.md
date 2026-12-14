---
title: "Inside java.util.stream: Stages, Sinks and Spliterators"
slug: "stream-internals"
date: "2026-12-14"
updated: "2026-12-14"
description: "How the JDK runs a stream: a linked list of stages, a chain of sinks that the source pushes into, spliterators and their characteristics, the flags that let a pipeline skip work, and the task tree behind parallel evaluation."
tags: [java, streams, spliterator, sink, stream-flags, parallel-streams, fork-join, internals]
series: "Java"
series_order: 44
teaches: [pipeline-stages, sink-chain, spliterator, stream-flags, stateful-barriers, custom-spliterator, parallel-evaluation-internals]
mentions: [push-vs-pull-pipelines, laziness-and-short-circuiting, one-shot-streams, count-may-skip-pipeline, stream-tolist-vs-collectors-tolist, stateless-vs-stateful-operations, sorted-distinct-limit, three-argument-reduce, parallel-streams-forkjoin, source-splittability, primitive-streams, boxing-tax, stream-iterator-escape-hatch]
prerequisites: [push-vs-pull-pipelines, laziness-and-short-circuiting, stateless-vs-stateful-operations, three-argument-reduce]
merged_from: []
---

[Build your own lazy sequence](/build-your-own-lazy-sequence#sinks) compared three designs for lazy pipelines and ended with the one the JDK uses: the source pushes elements into a chain of sinks. This chapter opens `java.util.stream` and follows the real implementation, each part of which can be watched from outside with a small program. None of it is needed to use streams, but it explains behaviour you have already met, such as `peek` not running under `count`, and why some pipelines are cheap and others are not. Class names are those of JDK 25.

**Prerequisites:** [Your first streams](/do-you-know-java-streams) for laziness and short-circuiting, [intermediate operations](/stream-intermediate-operations#properties) for stateless and stateful operations, [reduction](/stream-terminal-operations#reduce) for the three-argument `reduce`, and the [push design](/build-your-own-lazy-sequence#sinks) that the JDK's sinks follow.

## A pipeline is a linked list of stages {#stages}

A stream looks like one object that you keep calling methods on. In fact every call to an intermediate operation creates a new stream object that points back to the one it was called on. The first object, created by the source, is the **head** of the pipeline, and each later object is a **stage**. The program below keeps every step in its own variable and prints the class of each object.

```java id="stages-src"
        Stream<String> head = words.stream();
        Stream<String> filtered = head.filter(w -> !w.isBlank());
        Stream<String> mapped = filtered.map(String::toUpperCase);
        Stream<String> distinct = mapped.distinct();
        Stream<String> sorted = distinct.sorted();
```

With `words` holding b, a, c and a, it prints the five class names and then the result of `sorted.toList()`:

```text id="stages-out" output-of="stages"
ReferencePipeline$Head
ReferencePipeline$2
ReferencePipeline$3
DistinctOps$1
SortedOps$OfRef
[A, B, C]
```

`ReferencePipeline` implements `Stream` for objects, and its nested class `Head` is the head. `IntPipeline`, `LongPipeline` and `DoublePipeline` play the same role for the primitive streams. `filter` and `map` each return an anonymous subclass of `ReferencePipeline.StatelessOp`, which is where the class names `$2` and `$3` come from. `distinct` and `sorted` return subclasses of `StatefulOp`, defined in the helper classes `DistinctOps` and `SortedOps`.

![Five boxes stacked from top to bottom: the head created by words.stream(), then filter, map, distinct and sorted, each labelled with its class name. An arrow runs from each box up to the box above it. The head is marked as the source, filter and map as stateless, distinct and sorted as stateful.](figures/stages.svg)

*Figure 1. Each stage points back to its upstream stage. Building this list runs no lambda.*

Building the list allocates a few small objects and does nothing else, which is why intermediate operations are cheap to call and why nothing happens until a terminal operation runs. Each stage also records a few bits of information about what it does to the stream, its **flags**, which a [later section](#flags) puts to work.

A stage can be linked only once. Each stage object has a flag that records whether it has already been used, either as the upstream of a new stage or by a terminal operation. A second use throws an `IllegalStateException` with the message "stream has already been operated upon or closed". That one flag is the whole mechanism behind the rule that a [stream can be used only once](/do-you-know-java-streams#one-shot), and it also catches code that calls two different operations on the same stream variable.

> [!DEEPER] Going deeper
> `ReferencePipeline$3` is the third anonymous class in the source file `ReferencePipeline.java`, and `ReferencePipeline$3$1` would be the first anonymous class inside it. The compiler numbers anonymous classes in source order, so the numbers change whenever the JDK source changes; the ones in this chapter are those of JDK 25. Only the shape is stable: one class per kind of stage, and one sink class inside each.

## The sink chain {#sink-chain}

The list of stages only describes the computation. When the terminal operation runs, the pipeline turns it into a chain of **sinks**, objects that receive elements one at a time. The chain is built backwards. It starts with the terminal operation's own sink, and the method `wrapSink` walks from the last stage to the first, letting each stage wrap the chain built so far in a sink of its own. For `map` the whole contribution is small: its stage has a method `opWrapSink(flags, sink)` that returns a new sink whose `accept(u)` is the single line `downstream.accept(mapper.apply(u))`. The sink of `filter` passes an element on only when the predicate holds.

A `Sink` is a `Consumer`, so it has `accept`, and it adds `begin`, `end` and `cancellationRequested`. In the order the source uses them:

- `begin(long size)` is called once before the first element, with the exact number of elements if it is known and $-1$ otherwise. A stage can prepare here; the sink of `sorted` allocates an array of exactly that size.
- `accept(t)` is called once per element.
- `end()` is called once after the last element. A stage that has been holding elements back can flush them here; the sink of `sorted` sorts its array and pushes everything downstream.
- `cancellationRequested()` asks whether any sink further down wants no more elements. A sink that has had enough, such as the one of `limit`, answers true, and the sinks above it pass the question along.

![Four boxes from top to bottom: the spliterator, the filter sink, the map sink and the toList sink. Solid arrows labelled accept run downwards from each box to the next. A dashed arrow runs back up along the left side, labelled cancellationRequested. A note on the right says that wrapSink builds the chain from the bottom up, and a note at the bottom says that one element travels the whole chain before the next is pushed.](figures/sinks.svg)

*Figure 2. The source pushes, every sink passes its result on, and a short-circuiting sink can ask the source to stop.*

With the chain in place, the terminal operation calls `copyInto`, which drives the source. It has two strategies. If no stage and no terminal operation can short-circuit, it calls `begin` with the exact size (or $-1$), lets the source push all of its elements in one call to `forEachRemaining`, and calls `end`. Otherwise it calls `begin`, then loops: it asks the first sink `cancellationRequested()`, and if nobody wants to stop it pushes exactly one element with `tryAdvance`; after the loop it calls `end`.

Either way, one element travels the whole chain before the next one is pushed. A stream with five stateless operations makes one pass over the data, with five calls per element and no intermediate collections. A common interview question asks whether `filter` followed by `map` walks the data twice. Because the stages are fused into one loop, it walks the data once.

## Spliterators {#spliterators}

The source of every stream is a `java.util.Spliterator`, a "splittable iterator" that arrived in Java 8 together with streams. It has two ways to deliver elements and one way to divide itself:

- `tryAdvance(action)` gives one element to `action`, if there is one, and returns whether there was.
- `forEachRemaining(action)` gives all remaining elements to `action`. A good spliterator implements it as a tight loop, which is much faster than repeated `tryAdvance`.
- `trySplit()` hands part of the remaining elements to a new spliterator, which another thread can process, or returns `null` if it will not split.

Two more methods describe the elements: `estimateSize()` returns how many remain (exactly, or as a guess), and `characteristics()` returns bit flags, described below.

The two strategies of `copyInto` can be watched with a wrapper that prints each traversal method the stream calls before passing the call on. The program wraps the spliterator of the list 1, 2, 3, 4, 5, 6 and runs three pipelines: a filter for even numbers ending in `toList()`, the same filter ending in `findFirst()`, and `limit(2)` ending in `toList()`.

```text id="traversal-out" output-of="traversal"
toList   : forEachRemaining
findFirst: tryAdvance
findFirst: tryAdvance
limit(2) : tryAdvance
limit(2) : tryAdvance
```

<details><summary>The logging wrapper and the three pipelines</summary>

```java id="logging-src"
/** Wraps a spliterator and reports how the stream uses it. */
public final class LoggingSpliterator<T> implements Spliterator<T> {

    private final Spliterator<T> inner;
    private final String name;

    public LoggingSpliterator(String name, Spliterator<T> inner) {
        this.name = name;
        this.inner = inner;
    }

    @Override
    public boolean tryAdvance(Consumer<? super T> action) {
        System.out.println(name + ": tryAdvance");
        return inner.tryAdvance(action);
    }

    @Override
    public void forEachRemaining(Consumer<? super T> action) {
        System.out.println(name + ": forEachRemaining");
        inner.forEachRemaining(action);
    }

    @Override
    public Spliterator<T> trySplit() {
        return null;                      // keep the log sequential
    }

    @Override
    public long estimateSize() {
        return inner.estimateSize();
    }

    @Override
    public int characteristics() {
        return inner.characteristics();
    }
}
```

```java id="traversal-src"
    static Stream<Integer> logged(String name) {
        return StreamSupport.stream(new LoggingSpliterator<>(name,
                List.of(1, 2, 3, 4, 5, 6).spliterator()), false);
    }

    public static void main(String[] args) {
        logged("toList   ").filter(x -> x % 2 == 0).toList();
        logged("findFirst").filter(x -> x % 2 == 0).findFirst();
        logged("limit(2) ").limit(2).toList();
    }
```

</details>

Collecting every element took a single `forEachRemaining`. `findFirst` and `limit` are short-circuiting, so those pipelines pulled one element at a time and stopped once they had their answer. `findFirst` stopped after the first even number, which is the second element: the 1 was pushed and rejected by the filter, the 2 reached the sink of `findFirst`, and the next `cancellationRequested()` returned true. `limit(2)` stopped after two elements. `StreamSupport.stream`, given a spliterator and a flag for parallel, turns any spliterator into a stream, and it is how the default `stream()` method of `Collection` is written.

<Quiz id="q1" />

### Characteristics {#characteristics}

A spliterator also reports **characteristics**, bit flags that describe its elements. There are eight: `ORDERED` (there is an encounter order), `DISTINCT` (no two elements are equal), `SORTED` (the elements come in sorted order), `SIZED` (`estimateSize` is exact), `SUBSIZED` (every spliterator split off is `SIZED` too), `NONNULL`, `IMMUTABLE` (the source cannot change) and `CONCURRENT` (the source may change safely during traversal). The program decodes the characteristics of eight sources, each holding 3, 1 and 2 where it holds data:

```text id="characteristics-out" output-of="characteristics"
ArrayList  ORDERED SIZED SUBSIZED
HashSet    DISTINCT SIZED
LinkedList ORDERED SIZED SUBSIZED
List.of    ORDERED SIZED SUBSIZED
TreeSet    DISTINCT ORDERED SIZED SORTED
filtered   ORDERED
iterate    IMMUTABLE ORDERED
range      DISTINCT IMMUTABLE NONNULL ORDERED SIZED SORTED SUBSIZED
```

<details><summary>The eight sources</summary>

```java id="characteristics-src"
        var sources = Map.of(
                "ArrayList", new ArrayList<>(data).spliterator(),
                "LinkedList", new LinkedList<>(data).spliterator(),
                "HashSet", new HashSet<>(data).spliterator(),
                "TreeSet", new TreeSet<>(data).spliterator(),
                "List.of", data.spliterator(),
                "range", IntStream.range(0, 3).spliterator(),
                "iterate", Stream.iterate(1, x -> x + 1).spliterator(),
                "filtered", data.stream().filter(x -> x > 1)
                        .spliterator());
```

</details>

A `HashSet` is `DISTINCT` but has no encounter order. It knows its size but is not `SUBSIZED`, because it splits by ranges of hash buckets, and nobody knows how many elements a range of buckets holds. A `TreeSet` is ordered, distinct and sorted. `IntStream.range` reports everything except `CONCURRENT`, and `Stream.iterate` knows nothing about its size. The `filtered` line shows that operations change what is known: after a `filter`, the stream is no longer `SIZED`, because nobody knows how many elements will pass.

`List.of` holds an immutable list without nulls, yet reports neither `IMMUTABLE` nor `NONNULL`. That is allowed. A characteristic is a promise, and a spliterator may promise less than is true; it only loses the optimizations that the promise would enable.

<Quiz id="q2" />

## Stream flags and optimizations {#flags}

When a pipeline is built, the characteristics of the source become **stream flags**, and each stage declares which flags it sets, preserves or clears. The flags at every stage are therefore known before a single element flows. The table lists what the common operations declare.

| Operation | Sets | Clears |
|---|---|---|
| `map`, `mapToObj` | | `SORTED`, `DISTINCT` |
| `filter` | | `SIZED` |
| `flatMap` | | `SORTED`, `DISTINCT`, `SIZED` |
| `distinct` | `DISTINCT` | `SIZED` |
| `sorted()` | `SORTED`, `ORDERED` | |
| `unordered` | | `ORDERED` |
| `limit`, `findFirst` | `SHORT_CIRCUIT` | |
| `findAny`, `anyMatch` | `SHORT_CIRCUIT` | `ORDERED` |

`map` must clear `SORTED` and `DISTINCT`, because a function can turn sorted elements into unsorted ones and distinct ones into equal ones, but it keeps `SIZED`, because it produces one output per input. `SHORT_CIRCUIT` is the flag that `copyInto` tests to choose between its two strategies.

Several operations look at the flags of their upstream stage and skip work they can prove unnecessary. The program below counts calls to `compareTo` and `hashCode` with a small record `Word` whose two methods increment a counter, and runs `sorted()` and `distinct()` over the same six words, once from a list and once from a set.

```text id="flags-out" output-of="flags"
sorted() on a list:    11 comparisons
sorted() on a TreeSet: 0 comparisons
distinct() on a list:  6 hash codes
distinct() on a Set:   0 hash codes
```

<details><summary>The counting record and the four measurements</summary>

```java id="flags-counting"
    static final AtomicInteger COMPARISONS = new AtomicInteger();
    static final AtomicInteger HASHES = new AtomicInteger();

    record Word(String text) implements Comparable<Word> {
        @Override
        public int compareTo(Word o) {
            COMPARISONS.incrementAndGet();
            return text.compareTo(o.text);
        }

        @Override
        public int hashCode() {
            HASHES.incrementAndGet();
            return text.hashCode();
        }
    }
```

```java id="flags-skip"
        COMPARISONS.set(0);
        list.stream().sorted().toList();
        System.out.println("sorted() on a list:    "
                + COMPARISONS.get() + " comparisons");
        COMPARISONS.set(0);
        treeSet.stream().sorted().toList();
        System.out.println("sorted() on a TreeSet: "
                + COMPARISONS.get() + " comparisons");

        HASHES.set(0);
        list.stream().distinct().toList();
        System.out.println("distinct() on a list:  "
                + HASHES.get() + " hash codes");
        HASHES.set(0);
        hashSet.stream().distinct().toList();
        System.out.println("distinct() on a Set:   "
                + HASHES.get() + " hash codes");
```

</details>

Sorting the list of pear, apple, fig, plum, kiwi and date took 11 comparisons, fewer than $n \log_2 n \approx 15.5$ for $n = 6$, because for small arrays the sort inserts each element into the sorted part with a binary search. A `TreeSet` is already sorted by natural order, so its stream carries the `SORTED` flag, and `sorted()` does nothing: `SortedOps` returns the downstream sink unwrapped, and no sorting sink exists at all. In the same way, `distinct()` on a list puts each of the 6 words into a `HashSet` and calls `hashCode` once per word, while `distinct()` on a stream that is already `DISTINCT` returns the downstream sink unwrapped. A third optimization appeared in [terminal operations](/stream-terminal-operations#count): `count()` on a `SIZED` pipeline returns the size without traversing anything, which is why `peek` did not run there.

> [!WARNING]
> Each of these optimizations is legal because the stream specification never promises that a lambda runs a particular number of times. Code whose correctness depends on side effects in `map`, `peek`, `compareTo` or `hashCode` can change its behaviour when the source changes, or with a new JDK, without any change in the code itself.

> [!DEEPER] Going deeper
> The `SORTED` stream flag means "sorted by natural order" and nothing else. A source spliterator that reports `SORTED` with a comparator (a `TreeSet` built with one) does not set the flag, `sorted(comparator)` clears it, and `sorted(comparator)` is never skipped, even on input that happens to be in that order. On a `TreeSet` of the six words, `sorted(Comparator.reverseOrder())` makes 5 comparisons: the sort finds one descending run of six elements and reverses it. The flags also change how `distinct` works. When its input carries `SORTED`, equal elements are neighbours, so `distinct` compares each element with the previous one using `equals` and calls `hashCode` 0 times. The two sorting sinks have one more detail that matters for [barriers](#barriers): their `cancellationRequested()` always answers false.

<details><summary>A program that checks the two claims of the box</summary>

```java title="FlagLimits.java"
import java.util.Comparator;
import java.util.List;
import java.util.TreeSet;
import java.util.concurrent.atomic.AtomicInteger;

public class FlagLimits {

    static final AtomicInteger COMPARISONS = new AtomicInteger();
    static final AtomicInteger HASHES = new AtomicInteger();

    record Word(String text) implements Comparable<Word> {
        @Override
        public int compareTo(Word other) {
            COMPARISONS.incrementAndGet();
            return text.compareTo(other.text);
        }

        @Override
        public int hashCode() {
            HASHES.incrementAndGet();
            return text.hashCode();
        }
    }

    public static void main(String[] args) {
        List<Word> words = List.of("pear", "apple", "fig", "plum", "kiwi", "date")
                .stream().map(Word::new).toList();
        TreeSet<Word> treeSet = new TreeSet<>(words);

        COMPARISONS.set(0);
        treeSet.stream().sorted().toList();
        System.out.println("TreeSet, sorted():                "
                + COMPARISONS.get() + " comparisons");
        COMPARISONS.set(0);
        treeSet.stream().sorted(Comparator.reverseOrder()).toList();
        System.out.println("TreeSet, sorted(reverseOrder()):  "
                + COMPARISONS.get() + " comparisons");

        HASHES.set(0);
        words.stream().distinct().toList();
        System.out.println("list, distinct():                 "
                + HASHES.get() + " hash codes");
        HASHES.set(0);
        words.stream().sorted().distinct().toList();
        System.out.println("list, sorted(), distinct():       "
                + HASHES.get() + " hash codes");
    }
}
```

```text id="flaglimits-out" output-of="FlagLimits.java"
TreeSet, sorted():                0 comparisons
TreeSet, sorted(reverseOrder()):  5 comparisons
list, distinct():                 6 hash codes
list, sorted(), distinct():       0 hash codes
```

</details>

<Quiz id="q3" />

## Stateful operations and barriers {#barriers}

A stateless stage's sink passes each element on at once. A stateful stage's sink keeps state, and uses `begin` to set it up and `end` to finish. The sink of `sorted` shows the pattern. In `begin` it allocates an array, of exactly the right length when the stream is `SIZED` and a growable list otherwise. In `accept` it only stores the element. In `end` it sorts, then calls the downstream sink's `begin`, pushes every element, and calls the downstream `end`. Nothing crosses a `sorted` stage before `end`, which is the [barrier](/stream-intermediate-operations#barrier-cost) seen from the inside.

The barrier also stops short-circuiting from travelling upstream. When the source asks the chain `cancellationRequested()`, the question reaches the sorting sink, which answers false, because it cannot finish without seeing every element. That is why `sorted().findFirst()` sorts the whole input. Inside `end` the sorting sink does check its downstream, so a `limit(3)` after `sorted` stops the pushing loop after three elements; the sort itself has already been paid for.

`distinct` is stateful in a milder way. Its sink keeps a `HashSet` of the elements seen so far and passes an element on only when `add` returns true, so it holds no element back and is no barrier. It does call the downstream `begin` with $-1$, because nobody knows how many elements will survive.

A parallel pipeline is cut into **segments** at each stateful stage, and a segment that ends in `sorted`, or in `distinct` or `limit` on an ordered stream, runs to completion across all threads before the next one begins. On an unordered stream, `distinct` and `limit` run lazily instead, which is why `unordered()` can make them cheap. That is why `sorted`, `distinct` and `limit` on an ordered stream are among the most expensive operations in [parallel streams](/parallel-streams#ordering).

## Writing your own spliterator {#custom-spliterator}

When a source has no stream method, you can write a spliterator for it and turn it into a stream with `StreamSupport.stream`. You implement four methods, `tryAdvance`, `trySplit`, `estimateSize` and `characteristics`, and override `forEachRemaining` when you can do better than its default, which calls `tryAdvance` in a loop. Two examples show the two ends of the range: a source that must be read in order, and one that splits well.

### A lazily paged source {#paged}

Remote APIs often return results in pages. A spliterator can fetch the next page only when the stream needs its elements. `PagedSpliterator` keeps an iterator over the current page; `tryAdvance` fetches pages until the iterator has an element or a page comes back empty, then passes one element on. It reports an unknown size (`Long.MAX_VALUE`), the characteristics `ORDERED` and `NONNULL`, and refuses to split, because pages must be fetched in order.

The demonstration uses an API with 5 pages of 3 numbers each, 0 to 14, that prints a line whenever a page is fetched, and asks for the first three odd numbers.

<details><summary>Full program and output</summary>

```java id="paged-full"
/** Streams the results of a paged API, fetching pages on demand. */
public final class PagedSpliterator<T> implements Spliterator<T> {

    private final IntFunction<List<T>> fetchPage;
    private int nextPage = 0;
    private Iterator<T> current = List.<T>of().iterator();
    private boolean exhausted;

    PagedSpliterator(IntFunction<List<T>> fetchPage) {
        this.fetchPage = fetchPage;
    }

    public static <T> Stream<T> stream(IntFunction<List<T>> pages) {
        return StreamSupport.stream(
                new PagedSpliterator<>(pages), false);
    }

    @Override
    public boolean tryAdvance(Consumer<? super T> action) {
        while (!current.hasNext()) {
            if (exhausted) {
                return false;
            }
            List<T> page = fetchPage.apply(nextPage++);
            exhausted = page.isEmpty();
            current = page.iterator();
        }
        action.accept(current.next());
        return true;
    }

    @Override
    public Spliterator<T> trySplit() {
        return null;                               // sequential only
    }

    @Override
    public long estimateSize() {
        return Long.MAX_VALUE;                     // unknown
    }

    @Override
    public int characteristics() {
        return ORDERED | NONNULL;
    }

    public static void main(String[] args) {
        IntFunction<List<Integer>> api = page -> {
            System.out.println("  fetching page " + page);
            return page < 5
                    ? IntStream.range(page * 3, page * 3 + 3)
                               .boxed().toList()
                    : List.of();
        };
        System.out.println(PagedSpliterator.stream(api)
                .filter(x -> x % 2 == 1)
                .limit(3)
                .toList());
    }
}
```

```text id="paged-out" output-of="paged"
  fetching page 0
  fetching page 1
[1, 3, 5]
```

</details>

The program fetches page 0 and page 1, then prints `[1, 3, 5]`. Only 2 of the 5 pages were fetched: `limit(3)` made the pipeline short-circuiting, so the stream pulled with `tryAdvance` and stopped as soon as the third odd number, 5, had reached the list. Without the `limit`, the stream would call `forEachRemaining`, whose default loops over `tryAdvance` until it returns false, and all pages would be fetched. The default is fine here, because fetching dominates the cost.

<Quiz id="q4" />

### A splittable range {#range}

A source that knows its size can split cheaply, which makes it a good basis for parallel streams. `RangeSpliterator` holds the longs from `from` (inclusive) to `to` (exclusive). Its `tryAdvance` hands out `from` and increments it, and `estimateSize` returns `to - from`. The interesting part is splitting:

```java id="range-key"
    @Override
    public Spliterator<Long> trySplit() {
        long size = to - from;
        if (size < 1_024) {
            return null;                   // too small to be worth it
        }
        long mid = from + size / 2;
        SPLITS.incrementAndGet();
        Spliterator<Long> prefix = new RangeSpliterator(from, mid);
        from = mid;                        // keep the second half
        return prefix;                     // hand out the first
    }

    @Override
    public int characteristics() {
        return ORDERED | SIZED | SUBSIZED | IMMUTABLE | NONNULL
                | DISTINCT;
    }
```

`trySplit` gives away the first half and keeps the second, so that encounter order is preserved: the part handed out is a prefix of what remains. For the range 0 to 1,000,000 the first split hands out 0 to 500,000 and keeps 500,000 to 1,000,000. It refuses to split a range of fewer than 1,024 elements, because a task for a few elements costs more than it saves. The characteristics are all true: a range has an exact size, so do its halves, and it holds no duplicates and no nulls. The full program sums the range sequentially and in parallel and prints `499999500000 true split`: the parallel sum equals the sequential one, $0 + 1 + \dots + 999{,}999 = 999{,}999 \times 1{,}000{,}000 / 2$, and the stream did call `trySplit`.

<details><summary>Full program and output</summary>

```java id="range-full"
/** The longs in [from, to), splittable in halves. */
public final class RangeSpliterator implements Spliterator<Long> {

    static final AtomicInteger SPLITS = new AtomicInteger();

    private long from;
    private final long to;

    RangeSpliterator(long from, long to) {
        this.from = from;
        this.to = to;
    }

    @Override
    public boolean tryAdvance(Consumer<? super Long> action) {
        if (from >= to) {
            return false;
        }
        action.accept(from++);
        return true;
    }

    @Override
    public Spliterator<Long> trySplit() {
        long size = to - from;
        if (size < 1_024) {
            return null;                   // too small to be worth it
        }
        long mid = from + size / 2;
        SPLITS.incrementAndGet();
        Spliterator<Long> prefix = new RangeSpliterator(from, mid);
        from = mid;                        // keep the second half
        return prefix;                     // hand out the first
    }

    @Override
    public long estimateSize() {
        return to - from;
    }

    @Override
    public int characteristics() {
        return ORDERED | SIZED | SUBSIZED | IMMUTABLE | NONNULL
                | DISTINCT;
    }

    public static void main(String[] args) {
        long sequential = StreamSupport.stream(
                new RangeSpliterator(0, 1_000_000), false)
                .mapToLong(Long::longValue).sum();
        long parallel = StreamSupport.stream(
                new RangeSpliterator(0, 1_000_000), true)
                .mapToLong(Long::longValue).sum();
        System.out.println(sequential + " " + (parallel == sequential)
                + " " + (SPLITS.get() > 0 ? "split" : "not split"));
    }
}
```

```text id="range-out" output-of="range"
499999500000 true split
```

</details>

> [!WARNING]
> Characteristics are promises, and the stream trusts them. A spliterator that reports `SIZED` must report its exact size, one that reports `SORTED` must deliver elements in the order of its `getComparator()`, and one that reports `DISTINCT` must never deliver two equal elements. The stream skips work on the strength of these flags, as the [previous section](#flags) showed, so a false characteristic gives wrong results or exceptions. When in doubt, report less.

You rarely need to write all of this by hand. `Spliterators.spliteratorUnknownSize` turns any `Iterator` into a spliterator ([bridging from iterators](/streams-everywhere#bridge)), and `Spliterators.AbstractSpliterator` asks you only for `tryAdvance` and splits by copying batches of elements into arrays. Both give poor parallel splits. Write your own class when the source can split itself in constant time, as a range or an array can.

## Tracing one evaluation end to end {#trace}

This section follows one terminal operation, `toList()` (Java 16), through all the parts. Four steps happen, in this order.

1. **Claim the pipeline.** The terminal operation checks the used flag of the [stages section](#stages): if it is set, it throws the `IllegalStateException`; otherwise it sets it. Most terminal operations do this in `AbstractPipeline.evaluate`, which then hands a terminal-operation object the source spliterator to evaluate sequentially or in parallel. `toArray`, and with it `toList()`, use the sibling method `evaluateToArrayNode`, which goes straight on to step 2.
2. **Choose a destination.** `toList()` is `toArray()` wrapped in an unmodifiable list, and `toArray` collects into a **node**, the package's internal container of results. Sequentially, the node is filled by a **node builder**, which is itself a sink. If the pipeline's output size is known exactly (the source is `SIZED` and no stage cleared the flag), the builder is a `FixedNodeBuilder`, an array of exactly that size; otherwise it is a growable `SpinedNodeBuilder`.
3. **Wrap the sinks.** `wrapSink` builds the chain of the [sink section](#sink-chain), ending in the node builder. A pipeline with no intermediate operations wraps nothing, so the node builder itself is the first sink.
4. **Push.** `copyInto` runs one of its two strategies.

Steps 2 and 3 can be observed from outside with a spliterator whose `forEachRemaining` prints the class of the consumer it receives, which is the first sink of the chain. The program streams b, a and c from a source that reports `SIZED` or does not, through zero operations or one, into `toList()`.

```text id="trace-out" output-of="trace"
sized source, toList():
  source pushes into: Nodes$FixedNodeBuilder
unsized source, toList():
  source pushes into: Nodes$SpinedNodeBuilder
sized source, map, toList():
  source pushes into: ReferencePipeline$3$1
sized source, filter, toList():
  source pushes into: ReferencePipeline$2$1
```

<details><summary>The probe spliterator and the four pipelines</summary>

```java id="probe-src"
/** Reports which consumer the stream hands to its source. */
public final class ProbeSpliterator<T> implements Spliterator<T> {

    private final List<T> items;
    private final boolean sized;
    private int next;

    public ProbeSpliterator(List<T> items, boolean sized) {
        this.items = items;
        this.sized = sized;
    }

    @Override
    public void forEachRemaining(Consumer<? super T> sink) {
        System.out.println("  source pushes into: "
                + sink.getClass().getName()
                        .replace("java.util.stream.", ""));
        while (next < items.size()) {
            sink.accept(items.get(next++));
        }
    }

    @Override
    public boolean tryAdvance(Consumer<? super T> sink) {
        if (next >= items.size()) {
            return false;
        }
        sink.accept(items.get(next++));
        return true;
    }

    @Override
    public Spliterator<T> trySplit() {
        return null;
    }

    @Override
    public long estimateSize() {
        return sized ? items.size() - next : Long.MAX_VALUE;
    }

    @Override
    public int characteristics() {
        return sized ? ORDERED | SIZED : ORDERED;
    }
}
```

```java id="trace-src"
        System.out.println("sized source, toList():");
        source(true).toList();
        System.out.println("unsized source, toList():");
        source(false).toList();
        System.out.println("sized source, map, toList():");
        source(true).map(String::toUpperCase).toList();
        System.out.println("sized source, filter, toList():");
        source(true).filter(s -> !s.equals("a")).toList();
```

</details>

Without operations, the source pushes straight into the node builder: a `FixedNodeBuilder` when the size is known and a `SpinedNodeBuilder` when it is not. With an operation, it pushes into that stage's sink (`ReferencePipeline$3$1` is the sink class inside the `map` stage, `ReferencePipeline$2$1` the one inside `filter`), and the builder sits at the end of the chain, out of the probe's sight. Which builder it is follows from the flags: `map` keeps `SIZED`, so its pipeline still ends in a fixed-size array, and `filter` clears it, so its pipeline ends in a spined buffer.

The fixed-size path is as cheap as collecting can be. The builder allocates its array once, in `begin`. `build()` returns the builder itself, since it already is a node, `asArray` returns the very array that was filled, and `toList` wraps that array in an unmodifiable list without copying it. That is why `toList()` on a sized pipeline beats `collect(Collectors.toList())`, whose `ArrayList` starts small and grows ([the two lists compared](/stream-terminal-operations#tolist)).

<Quiz id="q5" />

### A size that lies {#lying-size}

A `FixedNodeBuilder` trusts the size it was given, but it checks it. `begin` rejects a size different from the one it was created with, `accept` rejects an element beyond the end, and `end` rejects an array that was not filled. A source that claims more elements than it delivers therefore fails with an exception. The program below builds a spliterator over the three strings a, b and c with `Spliterators.spliterator`, giving it the list's iterator and the size 5, and calls `toList()`. The exception message reads `End size 3 is less than fixed size 5`.

<details><summary>The lying source</summary>

```java id="lying-src"
        List<String> three = List.of("a", "b", "c");
        Spliterator<String> liar = Spliterators.spliterator(
                three.iterator(), 5,                 // claims five
                Spliterator.ORDERED | Spliterator.SIZED);
        try {
            StreamSupport.stream(liar, false).toList();
        } catch (IllegalStateException e) {
            System.out.println(e.getMessage());
        }
```

```text id="lying-out" output-of="lying"
End size 3 is less than fixed size 5
```

</details>

Not every operation checks, and which ones notice follows from the flags. `count()` on the same stream answers from the size alone and returns the lie, 5. With a `filter(s -> true)` in front, the size is no longer known, so `count()` walks the elements and returns 3. `forEach` and `collect(Collectors.toList())` ignore the size passed to `begin` and see only the three elements. `map(...).toList()` keeps `SIZED`, ends in a `FixedNodeBuilder`, and fails like `toList()`.

<details><summary>A program that tries five terminal operations on the liar</summary>

```java title="SizePromises.java"
import java.util.List;
import java.util.Spliterator;
import java.util.Spliterators;
import java.util.stream.Collectors;
import java.util.stream.Stream;
import java.util.stream.StreamSupport;

public class SizePromises {

    /** Three elements from a source that claims five. */
    static Stream<String> liar() {
        Spliterator<String> spliterator = Spliterators.spliterator(
                List.of("a", "b", "c").iterator(), 5,
                Spliterator.ORDERED | Spliterator.SIZED);
        return StreamSupport.stream(spliterator, false);
    }

    public static void main(String[] args) {
        System.out.println("count():               " + liar().count());
        System.out.println("filter, count():       "
                + liar().filter(s -> true).count());
        System.out.print("forEach:              ");
        liar().forEach(s -> System.out.print(" " + s));
        System.out.println();
        System.out.println("collect(toList()):     "
                + liar().collect(Collectors.toList()));
        try {
            liar().map(String::toUpperCase).toList();
        } catch (IllegalStateException e) {
            System.out.println("map, toList():         " + e.getMessage());
        }
    }
}
```

```text id="promises-out" output-of="SizePromises.java"
count():               5
filter, count():       3
forEach:               a b c
collect(toList()):     [a, b, c]
map, toList():         End size 3 is less than fixed size 5
```

</details>

<Quiz id="q6" />

### Spined buffers {#spined}

When the size is unknown, results go into a `SpinedBuffer`: a list of **chunks** held by an array called the **spine**. The first chunk holds 16 elements. When it is full, a second chunk of 16 is added, then chunks of 32, 64, 128 and so on, each twice the size of the one before, up to $2^{30}$ elements. The spine starts with room for 8 chunks and is the only thing that is ever reallocated.

![A column of eight spine slots on the left. The first four slots have arrows to four horizontal bars on the right, whose lengths are proportional to their capacities: 16, 16, 32 and 64 elements. The last four slots are empty. A note at the bottom says that the four chunks hold 128 elements and that the next chunk would hold 128.](figures/spined.svg)

*Figure 3. A spined buffer with four chunks. Filling it never moves an element; only the small spine array grows.*

An `ArrayList` copies all of its elements every time it grows. A spined buffer never moves an element while it fills, and copies each element exactly once, at the end, when `asArray` concatenates the chunks into one array of exactly the right length. The four chunks of Figure 3 hold $16 + 16 + 32 + 64 = 128$ elements, and the next chunk would double the capacity to 256. The same class sits behind `Stream.builder()`, behind `sorted` on primitive streams of unknown size, and behind the `iterator()` of a pipeline with operations, where it holds elements that one push produced (a `flatMap` can produce many) but the caller has not asked for yet.

## How parallel evaluation works inside {#parallel}

A parallel terminal operation does not run the sink chain once. It runs it once per **leaf** of a tree of fork/join tasks. The tasks all extend `AbstractTask`, a `CountedCompleter` from `java.util.concurrent`, and they share one algorithm, in `AbstractTask.compute`:

1. Compute a **target size**: the estimated number of elements divided by four times the pool's parallelism, and at least 1. The root task computes it once, and every task in the tree uses the same value.
2. While the current piece's estimate is greater than the target size, and `trySplit` succeeds, make two child tasks, fork one of them for another worker to [steal](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#forkjoin), and continue splitting the other. The task alternates which child it forks, so that neither the left nor the right side of the input is always kept.
3. When a piece is small enough, or will not split, process it as a leaf: run the sequential evaluation of the [previous section](#trace) on that piece.
4. When both children of a task are complete, combine their results. For a reduction, the left result absorbs the right one through the operation's combiner.

"The pool" is the pool of the worker thread that runs the root task. When a plain thread such as `main` starts the stream, the tasks run in the common pool, and the target uses the common pool's parallelism. When the stream is started from inside a task of [another `ForkJoinPool`](/parallel-streams#custom-pool), that pool's parallelism is used. The consequence is predictable enough to test. The program `Leaves` uses a range spliterator that splits in exact halves (down to single elements) and records the size of every piece that reaches `forEachRemaining`, which only a leaf calls. It runs a parallel `reduce` over 1,000,000 elements in pools of 1, 2, 4 and 8 threads, counts how often the combiner runs, and finally runs 1,000,003 elements in a pool of 4. Each line shows the leaf sizes as a map from size to count.

```text id="leaves-out" output-of="leaves"
pool of 1: {250000=4}, 3 combines
pool of 2: {125000=8}, 7 combines
pool of 4: {62500=16}, 15 combines
pool of 8: {31250=32}, 31 combines
pool of 4: {31250=3, 31251=3, 62500=13}, 18 combines
```

<details><summary>The leaf probe and the measurement</summary>

```java id="leafprobe-src"
/** The longs in [from, to), split in exact halves; records leaves. */
public final class LeafProbe implements Spliterator<Long> {

    private final Queue<Long> leafSizes;       // shared, thread-safe
    private long from;
    private final long to;

    public LeafProbe(long from, long to, Queue<Long> leafSizes) {
        this.from = from;
        this.to = to;
        this.leafSizes = leafSizes;
    }

    @Override
    public void forEachRemaining(Consumer<? super Long> action) {
        leafSizes.add(to - from);              // a leaf task runs this
        while (from < to) {
            action.accept(from++);
        }
    }

    @Override
    public boolean tryAdvance(Consumer<? super Long> action) {
        if (from >= to) {
            return false;
        }
        action.accept(from++);
        return true;
    }

    @Override
    public Spliterator<Long> trySplit() {
        long size = to - from;
        if (size < 2) {
            return null;
        }
        long mid = from + size / 2;
        Spliterator<Long> prefix = new LeafProbe(from, mid, leafSizes);
        from = mid;
        return prefix;
    }

    @Override
    public long estimateSize() {
        return to - from;
    }

    @Override
    public int characteristics() {
        return ORDERED | SIZED | SUBSIZED | IMMUTABLE | NONNULL;
    }
}
```

```java id="leaves-src"
    static String leaves(int parallelism, long n)
            throws InterruptedException, ExecutionException {
        Queue<Long> sizes = new ConcurrentLinkedQueue<>();
        AtomicInteger combines = new AtomicInteger();
        try (ForkJoinPool pool = new ForkJoinPool(parallelism)) {
            long sum = pool.submit(() -> StreamSupport
                    .stream(new LeafProbe(0, n, sizes), true)
                    .reduce(0L, (acc, x) -> acc + x,
                            (a, b) -> {
                                combines.incrementAndGet();
                                return a + b;
                            })).get();
            if (sum != n * (n - 1) / 2) {
                throw new AssertionError(sum);
            }
        }
        var histogram = new TreeMap<Long, Integer>();
        sizes.forEach(s -> histogram.merge(s, 1, Integer::sum));
        return "pool of " + parallelism + ": " + histogram
                + ", " + combines + " combines";
    }
```

</details>

The output depends only on the pool sizes the program chooses. With parallelism $p$ the target size is $n / (4p)$. For a pool of 1 that is $1{,}000{,}000 / 4 = 250{,}000$: the root splits into two halves of 500,000, each half splits again, and the four quarters of 250,000 are not greater than the target, so they become leaves. A tree whose inner nodes all have two children has one inner node fewer than it has leaves, and the combiner runs once per inner node, so $k$ leaves need $k - 1$ combines: 3 for 4 leaves. Each doubling of the pool doubles the leaves, because the target halves. For these pool sizes the stream makes exactly $4p$ pieces. In general, halving stops at the first size not greater than the target, so there are at least $4p$ pieces and sometimes more. That is more pieces than the $p$ threads, so that a thread that finishes early can steal more work.

![A binary tree for a parallel sum of 1,000,000 elements in a pool of 1. The target size, 1,000,000 divided by 4, is 250,000. The root, 1,000,000 elements, is a combine node with two children of 500,000, each also a combine node, and each of those has two leaf children of 250,000. The three combine nodes are labelled combine and the four leaves are labelled leaf.](figures/leaves.svg)

*Figure 4. The task tree for a pool of 1. Four leaves run the sequential sink chain, and three inner tasks combine.*

The last line shows the strict comparison at work. For 1,000,003 elements in a pool of 4 the target is $1{,}000{,}003 / 16$, which is 62,500 in integer division. Halving splits an odd piece into a smaller prefix and a larger rest, and after four rounds of halving there are 13 pieces of 62,500 and 3 pieces of 62,501. Those 3 are larger than the target by one element, so each is split once more, into 31,250 and 31,251. The tree ends with $13 + 3 + 3 = 19$ leaves instead of 16, and 18 combines.

Two lessons follow for your own sources. First, the leaf sizes come from your `trySplit` and `estimateSize`: a source that halves exactly produces equal leaves, an uneven one produces uneven leaves, and the task tree cannot repair that. Second, there is little point in splitting below a few thousand elements yourself: for any large input the stream stops asking long before, which `RangeSpliterator` anticipates with its limit of 1,024.

<Quiz id="q7" />

### Collecting in parallel without combining {#parallel-collect}

For `toArray` and `toList`, the combining step can disappear entirely. When the pipeline's output size is known exactly and the source is also `SUBSIZED`, so that every piece knows its exact size and therefore its exact position, the stream allocates one array of the final size up front, and each leaf writes its elements directly at its own offset, leaving nothing to combine or copy. Without `SUBSIZED`, each leaf fills its own buffer, completed tasks join their children's results in **conc nodes** (cheap pairs that point to both halves), and at the end the tree of nodes is copied into one array, itself in parallel. This is why `SUBSIZED` is worth reporting from a custom spliterator whenever it is true, and why an `ArrayList` or an array makes parallel `toList()` so cheap.

## Primitive pipelines {#primitive}

`IntStream`, `LongStream` and `DoubleStream` are implemented by `IntPipeline`, `LongPipeline` and `DoublePipeline`, which mirror `ReferencePipeline`: the same kind of head, stateless and stateful stages, and the same `AbstractPipeline` machinery underneath. What changes is the shape of the data. Their sinks implement `Sink.OfInt` (or `OfLong`, `OfDouble`), with an `accept(int)`, and their sources are `Spliterator.OfInt`s, whose `forEachRemaining` takes an `IntConsumer`. From source to terminal operation, no element is boxed.

The next program builds `IntStream.range(0, 5)`, maps each element to its square, calls `boxed()`, and prints the classes: `IntPipeline$Head`, `IntPipeline$4` for `map`, and `IntPipeline$1` for `boxed`, followed by the list `[0, 1, 4, 9, 16]`.

<details><summary>Full program and output</summary>

```java id="primitive-src"
        IntStream head = IntStream.range(0, 5);
        IntStream squared = head.map(i -> i * i);
        var boxed = squared.boxed();
```

```text id="primitive-out" output-of="primitive"
IntPipeline$Head
IntPipeline$4
IntPipeline$1
[0, 1, 4, 9, 16]
```

</details>

Two details of the JDK source explain behaviour from [primitive streams](/primitive-streams). `boxed()` is `mapToObj(Integer::valueOf)` with different flags, which is why it is the same class as `mapToObj`. Boxing, unlike an arbitrary function, keeps elements sorted and distinct, so `boxed()` preserves `SORTED` and `DISTINCT` where `mapToObj` clears them. And `sum()` is `reduce(0, Integer::sum)`, an ordinary reduction in `int` arithmetic, which is why it [overflows silently](/primitive-streams#terminals) and why a parallel `sum()` runs through the task tree above like any other reduction.

> [!WARNING]
> Crossing shapes by accident compiles and boxes every element. Handing a plain `Consumer<Integer>` to a `Spliterator.OfInt`, or reading an `IntStream` through its `Iterator<Integer>`, are the usual ways. The JDK has a debugging switch for exactly this: set the system property `org.openjdk.java.util.stream.tripwire` to true when starting the JVM, and the stream classes log a warning whenever they box on your behalf.

<Quiz id="q8" />

## The pipeline as a query plan {#query-plan}

A pipeline is best read as a small program, built by the intermediate operations and compiled by the terminal operation. Compilation looks at the flags, drops stages that can do nothing (a `sorted` on sorted input), chooses bulk or one-at-a-time traversal, and fuses the stateless stages into one chain of calls that [the JIT compiler can inline](/performance-of-modern-java#inlining), much as a database plans a query. That is why stream code can come close to a hand-written loop, and why the library may run fewer lambdas than you wrote.

## Exercise: a range that splits unevenly {#exercise}

Change the splitting rule of the leaf probe so that `trySplit` hands out the first quarter of a piece (`size / 4` elements, rounded down) and keeps the other three quarters. Predict the leaf sizes and the number of combines for a parallel sum over 1,000,000 elements in a pool of 1.

> [!SOLUTION] Show solution
>
> 1. The target size is the same as before, because it depends only on the total and the pool:
>
>    $$
>    1{,}000{,}000 / 4 = 250{,}000.
>    $$
>
> 2. Every piece greater than 250,000 is split, whichever child continues and whichever is forked. The first split hands out 250,000, which is a leaf, and keeps 750,000.
>
> 3. Keep splitting the larger part, rounding the quarter down:
>
>    $$
>    \begin{aligned}
>    750{,}000 &= 187{,}500 + 562{,}500,\\
>    562{,}500 &= 140{,}625 + 421{,}875,\\
>    421{,}875 &= 105{,}468 + 316{,}407,\\
>    316{,}407 &= 79{,}101 + 237{,}306.
>    \end{aligned}
>    $$
>
>    The last part, 237,306, is not greater than the target, so it is a leaf.
>
> 4. The leaves are 250,000, 187,500, 140,625, 105,468, 79,101 and 237,306: six leaves of very different sizes, and therefore 5 combines. The largest leaf is more than three times the smallest, so with more threads one of them would finish long after the others.

<details><summary>A program that checks this prediction and the pool of 3</summary>

```java title="LeafCount.java"
import java.util.Queue;
import java.util.Spliterator;
import java.util.TreeMap;
import java.util.concurrent.ConcurrentLinkedQueue;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.ForkJoinPool;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.Consumer;
import java.util.stream.StreamSupport;

public class LeafCount {

    /** The longs in [from, to); trySplit hands out the first 1/divisor of the piece. */
    static final class Range implements Spliterator<Long> {
        private final Queue<Long> leafSizes;
        private final int divisor;
        private final long to;
        private long from;

        Range(long from, long to, int divisor, Queue<Long> leafSizes) {
            this.from = from;
            this.to = to;
            this.divisor = divisor;
            this.leafSizes = leafSizes;
        }

        @Override
        public void forEachRemaining(Consumer<? super Long> action) {
            leafSizes.add(to - from);             // only a leaf calls this
            while (from < to) {
                action.accept(from++);
            }
        }

        @Override
        public boolean tryAdvance(Consumer<? super Long> action) {
            if (from >= to) {
                return false;
            }
            action.accept(from++);
            return true;
        }

        @Override
        public Spliterator<Long> trySplit() {
            long size = to - from;
            if (size < divisor) {
                return null;
            }
            long cut = from + size / divisor;
            Spliterator<Long> prefix = new Range(from, cut, divisor, leafSizes);
            from = cut;
            return prefix;
        }

        @Override
        public long estimateSize() {
            return to - from;
        }

        @Override
        public int characteristics() {
            return ORDERED | SIZED | SUBSIZED | IMMUTABLE | NONNULL;
        }
    }

    static String leaves(int parallelism, int divisor, long n)
            throws InterruptedException, ExecutionException {
        Queue<Long> sizes = new ConcurrentLinkedQueue<>();
        AtomicInteger combines = new AtomicInteger();
        try (ForkJoinPool pool = new ForkJoinPool(parallelism)) {
            long sum = pool.submit(() -> StreamSupport
                    .stream(new Range(0, n, divisor, sizes), true)
                    .reduce(0L, Long::sum, (a, b) -> {
                        combines.incrementAndGet();
                        return a + b;
                    })).get();
            if (sum != n * (n - 1) / 2) {
                throw new AssertionError(sum);
            }
        }
        TreeMap<Long, Integer> histogram = new TreeMap<>();
        sizes.forEach(s -> histogram.merge(s, 1, Integer::sum));
        return "pool of " + parallelism + ", split 1/" + divisor + ": "
                + histogram + ", " + combines + " combines";
    }

    public static void main(String[] args) throws Exception {
        System.out.println(leaves(3, 2, 1_000_000));
        System.out.println(leaves(1, 4, 1_000_000));
    }
}
```

```text id="leafcount-out" output-of="LeafCount.java"
pool of 3, split 1/2: {62500=16}, 15 combines
pool of 1, split 1/4: {79101=1, 105468=1, 140625=1, 187500=1, 237306=1, 250000=1}, 5 combines
```

</details>

The [next chapter](/parallel-streams) turns these mechanics into practice: which sources split well, what ordering costs, and when a parallel stream pays off at all.
