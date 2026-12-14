---
title: "Gatherers: Custom Intermediate Operations (Java 24+)"
slug: "stream-gatherers"
date: "2026-12-14"
updated: "2026-12-14"
description: "A gatherer is a user-defined intermediate operation for streams, final in Java 24. This chapter covers Stream.gather, the four functions of a Gatherer, the five built-in gatherers, and how to write stateful, short-circuiting and parallel gatherers of your own."
tags: [java, streams, gatherers, stream-gather, windowing, scan, fold, mapconcurrent, java-24]
series: "Java"
series_order: 41
teaches: [gatherer-interface, stream-gather, builtin-gatherers, gatherers-mapconcurrent, sequential-and-parallel-gatherers, greedy-integrators, gatherer-composition, gatherer-collector-or-mapmulti]
mentions: [collector-interface, mapmulti, takewhile-dropwhile, reduce, reduction-laws, encounter-order, laziness-and-short-circuiting, virtual-threads, records, unnamed-variables-and-patterns, property-based-testing, testing-combiners-in-parallel, structuredtaskscope, pipeline-stages, parallel-evaluation-internals, boxing-tax, jmh-benchmarking, monoids]
prerequisites: [collector-interface, mapmulti, takewhile-dropwhile, reduce, laziness-and-short-circuiting]
merged_from: []
---

[Writing your own collectors](/custom-collectors#collector-interface) showed that the end of a pipeline is open: any reduction you can describe with a supplier, an accumulator, a combiner and a finisher plugs into `collect`. The middle of the pipeline had no such opening. If the operation you needed was missing from the fixed list (`map`, `filter`, `flatMap`, `sorted`, `distinct`, `limit`, `skip` and a few later additions), you had to leave the stream, collect into a list, loop over it, and start a new stream.

Java 24 closed that gap. A **gatherer** is a user-defined intermediate operation, and the new method `Stream.gather` plugs it into any pipeline, just as `collect` accepts any collector. Gatherers were a preview feature in Java 22 and Java 23 and became final in Java 24 through JEP 485, so everything here runs unchanged on Java 25.

**Prerequisites:** [custom collectors](/custom-collectors) for the four-function shape, [intermediate operations](/stream-intermediate-operations#mapmulti) for `mapMulti` and `takeWhile`, and [terminal operations](/stream-terminal-operations#laws) for `reduce` and its associativity law.

## The gap in the Stream API {#gap}

A sensor reports the readings 10, 14, 13, 19, 25 and 24. By how much did each reading change from the one before it? Every classic intermediate operation looks at one element at a time: `map` sees the 14 but cannot see the 10 that came before it. The usual workaround stops streaming the readings and streams their indexes instead. That is the first pipeline below. The second asks a gatherer to group the readings into overlapping pairs and maps each pair to its difference.

```java id="pairwise"
        List<Integer> byIndex = IntStream.range(1, readings.size())
                .mapToObj(i -> readings.get(i) - readings.get(i - 1))
                .toList();
        List<Integer> byWindow = readings.stream()
                .gather(Gatherers.windowSliding(2))
                .map(pair -> pair.get(1) - pair.get(0))
                .toList();
```

Both lists come out as 4, −1, 6, 6 and −1. The index version works only because `readings` is a `List` with fast random access. It would not work on the lines of a file, on `Stream.iterate`, or on any other source that is not already sitting in memory. It also hides the intent: the question was about neighbouring pairs, and the code talks about `i` and `i - 1`.

![Top row: six boxes holding the readings 10, 14, 13, 19, 25 and 24. Middle row: five overlapping brackets, one for each pair of neighbouring readings, [10, 14], [14, 13], [13, 19], [19, 25] and [25, 24], each with an arrow down to its difference. Bottom row: the differences 4, −1, 6, 6 and −1.](figures/pairwise.svg)

*Figure 1. windowSliding(2) turns six readings into five overlapping pairs, and map turns each pair into a difference.*

The same gap shows up in many ordinary tasks:

- **Windows:** insert database rows in batches of 500, or average the spending of the last three months.
- **Running values:** print the balance after each posting. A sequence of running totals is called a *prefix sum*.
- **Stateful filtering:** drop consecutive duplicates, or keep only the first order of each customer.
- **Stopping on a condition that includes the last element**, which `takeWhile` cannot do, because it stops before the first element that fails its test.
- **Concurrency:** call a slow service for each element, a few calls at a time, and keep the results in order.

Each of these needs an operation that remembers something between elements, may emit zero, one or many results for each input, and may emit more results when the input ends. A gatherer is exactly that kind of operation.

Why not collect into a list and loop? For a small, finite input that is sometimes the clearer code, and [stream anti-patterns](/stream-anti-patterns#loop-test) discusses when a loop wins. Collecting first gives up three things streams are good at: laziness (nothing runs until a terminal operation asks), short-circuiting (an infinite source is fine if the pipeline stops early) and composition (the operation can be named, reused and combined with others). A gatherer keeps all three.

## Stream.gather and the Gatherer interface {#interface}

On a `Stream<T>`, the method `gather` takes a `Gatherer<? super T, ?, R>` and returns a `Stream<R>`. It is an ordinary lazy intermediate operation. It can appear any number of times in a pipeline, and the element type of the stream it returns is whatever the gatherer emits. The interface `java.util.stream.Gatherer` has three type parameters:

| Parameter | Meaning | For `windowFixed(3)` over integers |
|---|---|---|
| `T` | type of the elements it receives | `Integer` |
| `A` | type of its private, mutable state | hidden, written `?` |
| `R` | type of the elements it emits | `List<Integer>` |

The state type is almost always a wildcard in signatures, as in `Gatherer<T, ?, R>`, because it is an implementation detail that the code using the gatherer never needs to see.

A gatherer is defined by four functions. Only the integrator must be supplied; the other three have defaults.

- **`initializer()`** returns a `Supplier<A>` that creates fresh state each time the gatherer is used. The default means "no state".
- **`integrator()`** is called once per input element with the state, the element, and a `Downstream` to push results into. It returns `true` to ask for more input and `false` to stop.
- **`combiner()`** returns a `BinaryOperator<A>` that merges two states, which lets the gatherer run in parallel. The default means "sequential only".
- **`finisher()`** returns a `BiConsumer` that is called once with the state and the downstream after the last element, and may push final results. The default does nothing.

The shape is the collector's shape with one important difference. A collector's accumulator can only update its container, and the result appears at the very end. An integrator can push results onward while the input is still flowing.

![A diagram of one gatherer. On the left, a box labelled initializer() produces a box labelled state A. Input elements arrive from the left into a central box labelled integrator(state, element, downstream), which reads and updates the state. An arrow labelled push(r) leads right to a box labelled downstream, the rest of the pipeline. Two return arrows go back: push returns false when the downstream wants no more, and the integrator returns false to stop the input. Below, a box labelled finisher(state, downstream) runs once after the last element and may push more. A side box labelled combiner(A, A) merges two states and is used only in parallel streams.](figures/anatomy.svg)

*Figure 2. The four functions of a gatherer and the two boolean signals that flow back upstream.*

Seen from the stream, a sequential run of a gatherer is just a loop. Written as a method, it is essentially the specification in the `Gatherer` documentation:

```java id="semantics"
    static <T, A, R> void gather(
            Gatherer<T, A, R> gatherer,
            Iterable<T> upstream,
            Gatherer.Downstream<? super R> downstream) {
        A state = gatherer.initializer().get();
        for (T element : upstream) {
            if (!gatherer.integrator()
                         .integrate(state, element, downstream)) {
                break;                          // short-circuit
            }
        }
        gatherer.finisher().accept(state, downstream);
    }
```

The `Downstream` is the rest of the pipeline. Its `push` method sends one element onward and returns `false` once the rest of the pipeline wants no more elements, for example because a later `limit` has what it needs. It also offers `isRejecting()`, which a gatherer can call before expensive work to learn that anything it pushes would be thrown away.

To see all four pieces in one place, here is the `map` operation written as a class. Only `integrator()` is written. The other three methods keep their defaults, and the state type is `Void` because there is no state.

```java id="mapgatherer"
public final class MapGatherer<T, R> implements Gatherer<T, Void, R> {

    private final Function<? super T, ? extends R> mapper;

    public MapGatherer(Function<? super T, ? extends R> mapper) {
        this.mapper = mapper;
    }

    @Override
    public Integrator<Void, T, R> integrator() {
        return (state, element, downstream) ->
                downstream.push(mapper.apply(element));
    }

    // initializer(), combiner() and finisher() keep their defaults:
    // no state, sequential only, nothing to do at the end.

    public static void main(String[] args) {
        List<Integer> lengths = Stream.of("map", "filter", "gather")
                .gather(new MapGatherer<String, Integer>(String::length))
                .toList();
        System.out.println(lengths);
    }
}
```

It prints `[3, 6, 6]`, the lengths of the three words. You will rarely write a gatherer as a class, because the static factories `Gatherer.of` and `Gatherer.ofSequential` build one from lambdas, as [writing your own gatherers](#writing) shows. It is still worth seeing once that a gatherer is an ordinary object with four methods.

<Quiz id="q1" />

## The built-in gatherers {#builtins}

The class `java.util.stream.Gatherers`, with an s at the end, provides five ready-made gatherers as static factory methods: `windowFixed`, `windowSliding`, `fold`, `scan` and `mapConcurrent`. A static import keeps pipelines short.

### windowFixed and windowSliding {#windows}

`windowFixed(n)` groups elements into consecutive, non-overlapping lists of size n. `windowSliding(n)` produces overlapping lists of size n that advance by one element at a time. Over the elements 1 to 7, `windowFixed(3)` emits [1, 2, 3], [4, 5, 6] and [7]. Over the elements 1 to 5, `windowSliding(3)` emits [1, 2, 3], [2, 3, 4] and [3, 4, 5].

![Three rows of boxes. First row: the elements 1 to 7 under the heading windowFixed(3), grouped into the windows [1, 2, 3], [4, 5, 6] and a short last window [7]. Second row: the elements 1 to 5 under the heading windowSliding(3), with three overlapping windows [1, 2, 3], [2, 3, 4] and [3, 4, 5], drawn one below the other, each one place further right. Third row: the elements 1 and 2 under the heading windowSliding(3) on a short stream, with a single window [1, 2].](figures/windows.svg)

*Figure 3. Fixed windows do not overlap and the last one may be short; sliding windows overlap, and a stream shorter than the window gives one window.*

A few edge cases are worth knowing by heart, because interviewers like them:

- The last fixed window may be shorter than the others, as [7] is above.
- A sliding window over a stream *shorter* than the window size produces one window holding everything: `windowSliding(3)` over 1 and 2 emits the single window [1, 2]. The result is not empty.
- An empty stream produces no windows at all.
- A window size below 1 throws `IllegalArgumentException` as soon as the gatherer is created, before any stream runs.
- Every window is an unmodifiable `List`. You can safely hand it to other code, but adding to it or sorting it in place throws `UnsupportedOperationException`.

The second case matters for the pairwise example. On a stream with a single reading, `windowSliding(2)` emits one window of size one, and `pair.get(1)` throws an `IndexOutOfBoundsException` (in JDK 25, the subclass `ArrayIndexOutOfBoundsException`). A pipeline that may see a single reading should keep only the windows of size two before it subtracts.

<details><summary>The windows program and a jshell session</summary>

```java id="windows"
        List<List<Integer>> fixed = Stream.of(1, 2, 3, 4, 5, 6, 7)
                .gather(Gatherers.windowFixed(3))
                .toList();
        List<List<Integer>> sliding = Stream.of(1, 2, 3, 4, 5)
                .gather(Gatherers.windowSliding(3))
                .toList();
        List<List<Integer>> tooShort = Stream.of(1, 2)
                .gather(Gatherers.windowSliding(3))
                .toList();
```

```text id="windows-out" output-of="windows"
fixed:     [[1, 2, 3], [4, 5, 6], [7]]
sliding:   [[1, 2, 3], [2, 3, 4], [3, 4, 5]]
too short: [[1, 2]]
```

```text id="windows-jshell" output-of="windows-jshell"
jshell> Stream.of(1, 2, 3, 4, 5).gather(windowFixed(2)).toList()
$1 ==> [[1, 2], [3, 4], [5]]

jshell> Stream.of(1, 2, 3, 4, 5).gather(windowSliding(4)).toList()
$2 ==> [[1, 2, 3, 4], [2, 3, 4, 5]]

jshell> var w = Stream.of("a", "b").gather(windowFixed(2)).toList();
w ==> [[a, b]]

jshell> w.getFirst().add("c")
|  Exception java.lang.UnsupportedOperationException

jshell> Stream.of(1, 2, 3).gather(windowFixed(0)).toList()
|  Exception java.lang.IllegalArgumentException: 'windowSize' must be greater than zero
```

</details>

<Quiz id="q2" />

### fold and scan {#fold-scan}

`fold` combines all elements into one value, from left to right, starting from an initial value that a supplier provides. It emits exactly one element, when the input ends. `scan` does the same work but emits *every* intermediate value.

```java id="foldscan"
        Optional<String> joined = Stream.of(1, 2, 3, 4)
                .gather(Gatherers.fold(() -> "#", (acc, n) -> acc + n))
                .findFirst();
        List<String> prefixes = Stream.of(1, 2, 3, 4)
                .gather(Gatherers.scan(() -> "#", (acc, n) -> acc + n))
                .toList();
        List<Integer> runningTotals = Stream.of(5, -2, 7, 1)
                .gather(Gatherers.scan(() -> 0, Integer::sum))
                .toList();
```

The fold gives `Optional[#1234]`: one string, which `findFirst` wraps in an `Optional`. The string scan gives `[#1, #12, #123, #1234]`, one prefix per input, and the running totals of 5, −2, 7 and 1 are 5, 3, 10 and 11.

![Two lanes over the input 5, −2, 7, 1. In the scan lane, the state starts at 0 and becomes 5, 3, 10 and 11; each new state is emitted at once, so the output is 5, 3, 10, 11. In the fold lane, the state goes through the same values, but nothing is emitted until the input ends, and then the single value 11 is emitted.](figures/scan-fold.svg)

*Figure 4. scan and fold do the same work. scan emits every state; fold emits only the last one, at the end.*

Two details complete the picture. On an empty stream, `fold` still emits one element, the initial value, while `scan` emits nothing. And whenever the input is not empty, the last element a scan emits equals the value the fold emits.

**fold versus reduce.** If `fold` sounds like `reduce`, it is, with one important difference. [`reduce(identity, op)`](/stream-terminal-operations#laws) requires `op` to be associative and `identity` to be a true identity, because a parallel stream may apply `op` to arbitrary chunks and then combine the chunk results. `fold` makes no such demand. It is a sequential gatherer that always runs from left to right in a single state, so the folding function can be anything, including one whose result type differs from the element type, as with the string built from integers above. Use `reduce` or a collector when the operation is associative and you want parallel speed-ups; use `fold` when the function is not associative or no combiner exists for its result type (`reduce` keeps encounter order too; what it needs is associativity, not commutativity).

<Quiz id="q3" />

### mapConcurrent {#map-concurrent}

`mapConcurrent(maxConcurrency, mapper)` applies a function to each element on up to `maxConcurrency` [virtual threads](/java-virtual-threads#mapconcurrent) at once (virtual threads are final since Java 21) and emits the results in the original order. It is made for functions that spend their time waiting: a remote call, a database query, a file download. In the program below a pretend lookup of user `id` sleeps 200 − 20 × id milliseconds, so later ids answer sooner, and `mapConcurrent(4, Concurrent::lookup)` runs up to four lookups at a time over the ids 1 to 8.

<details><summary>The mapConcurrent program and its output</summary>

```java id="concurrent-slow"
    // Pretend to call a remote service: later ids answer sooner.
    static String lookup(int id) {
        try {
            Thread.sleep(Duration.ofMillis(200 - 20L * id));
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            throw new IllegalStateException(e);
        }
        return "user-" + id;
    }
```

```java id="concurrent-use"
        List<String> users = List.of(1, 2, 3, 4, 5, 6, 7, 8).stream()
                .gather(Gatherers.mapConcurrent(4, Concurrent::lookup))
                .toList();
```

```text id="concurrent-out" output-of="concurrent"
[user-1, user-2, user-3, user-4, user-5, user-6, user-7, user-8]
faster than sequential: true
```

</details>

The results come out in order, user-1 to user-8, although user-8 finished its own lookup first. One after another, the eight sleeps add up to 880 ms. With four lookups in flight the run takes roughly a third of that; the program prints only whether it beat 700 ms, because exact timings vary from run to run.

> [!WARNING] Order preservation has a price
> Because results are emitted in encounter order, one slow element holds back everything behind it. If the first lookup takes ten seconds, nothing reaches the downstream for ten seconds, however quickly the others finish. `mapConcurrent` is the right tool for many similar calls. When latencies vary widely and you want each result as soon as it is ready, use a completion service, or [structured concurrency](/structured-concurrency) (a preview API in Java 25), instead.

Two more details from the specification matter in practice. If the function throws, the exception is rethrown at the point where that result would have been pushed (a `RuntimeException` as it is, anything else wrapped in one), and the remaining tasks are cancelled. If the downstream stops early, for example because of a `limit`, the tasks still in flight are cancelled on a best-effort basis by interrupting their threads.

> [!DEEPER] Going deeper
> The specification promises only the bound on concurrency and the order. In JDK 25 the implementation keeps a window of at most `maxConcurrency` tasks that have been started but not yet emitted. When the window is full, the gatherer waits for the oldest task, emits it, and then emits every task behind it that is already done. In the program above, lookups 1 to 4 start at time 0 and end at 180, 160, 140 and 120 ms. Lookup 5 cannot start until the window has room, so the gatherer waits for lookup 1 until 180 ms and emits users 1 to 4. Lookups 5 to 8 then start together and end at 280, 260, 240 and 220 ms, and the run is over at about 280 ms, a little under a third of 880. The slot that lookup 4 freed at 120 ms stays idle until 180 ms: a slow head of the window delays new work as well as results.

## Writing your own gatherers {#writing}

The five built-ins cover the most common cases. For everything else you build a gatherer with one of two families of static factory methods on `Gatherer`. The functions you pass decide what the gatherer can do.

| Factory | Arguments | Gives |
|---|---|---|
| `of` | integrator | stateless, parallel-capable |
| `of` | integrator, finisher | stateless, parallel-capable, emits at the end |
| `of` | initializer, integrator, combiner, finisher | stateful, parallel-capable |
| `ofSequential` | integrator | stateless, sequential |
| `ofSequential` | integrator, finisher | stateless, sequential, emits at the end |
| `ofSequential` | initializer, integrator | stateful, sequential |
| `ofSequential` | initializer, integrator, finisher | stateful, sequential, emits at the end |

The gatherers below come from one small utility class, `MoreGatherers`, that you can copy into your own projects.

### Stateless and stateful gatherers {#stateless-stateful}

`mapNotNull` maps each element and silently drops `null` results, something that would otherwise take a `map` followed by a `filter`. `distinctBy` keeps the first element for each key, like `distinct()` but with a key function you choose.

```java id="mapnotnull-distinctby"
    /** Maps each element and drops null results. Parallel-capable. */
    public static <T, R> Gatherer<T, ?, R> mapNotNull(
            Function<? super T, ? extends R> mapper) {
        return Gatherer.of(Integrator.ofGreedy(
                (_, element, downstream) -> {
                    R result = mapper.apply(element);
                    return result == null || downstream.push(result);
                }));
    }
    /** Keeps the first element for each key. */
    public static <T, K> Gatherer<T, ?, T> distinctBy(
            Function<? super T, ? extends K> key) {
        return Gatherer.ofSequential(
                HashSet<K>::new,                       // fresh state
                Integrator.ofGreedy((seen, element, downstream) ->
                        !seen.add(key.apply(element))  // seen before?
                                || downstream.push(element)));
    }
```

`mapNotNull` needs only an integrator, and because it is built with `Gatherer.of` it can run in parallel. Its state parameter is unused, so it is written as the unnamed variable `_`, final since Java 22 and covered in [record and unnamed patterns](/record-and-unnamed-patterns). The lambda returns `true` for a `null` result (skip it and keep going) and otherwise whatever `push` returns. Returning the result of `push` is the idiom you will write in almost every gatherer, because it passes the downstream's "I have had enough" signal back upstream. `Integrator.ofGreedy` is explained in [the section on short-circuiting](#short-circuit).

Suppose a map `stock` holds pen with 12 and ink with 0. Applied to the words pen, cap and ink with `stock::get`, `mapNotNull` gives [12, 0]. The word cap is not in the map, so `get` returns `null` and the gatherer drops it, while the 0 for ink is a real value and stays.

In `distinctBy`, the first argument, `HashSet<K>::new`, is the initializer. Every time the gatherer runs in a pipeline, the stream calls it to get a new, empty set. The integrator adds each element's key to the set and pushes the element only if `add` returned `true`, that is, if the key was new. Keyed by first letter, the words apple, avocado, banana and blueberry give [apple, banana]. It is sequential because "the first element for each key" depends on encounter order.

State that holds more than one value calls for a small class. A *local class*, declared inside the factory method, keeps the state private and can use the method's type parameters. `zipWithIndex` pairs each element with its position and needs a counter:

<details><summary>zipWithIndex and its output</summary>

```java id="zipwithindex"
    /** An element paired with its position in the stream. */
    public record Indexed<T>(long index, T value) {}

    public static <T> Gatherer<T, ?, Indexed<T>> zipWithIndex() {
        class Counter {
            long next;
        }
        return Gatherer.ofSequential(
                Counter::new,
                Integrator.ofGreedy((counter, element, downstream) ->
                        downstream.push(new Indexed<>(
                                counter.next++, element))));
    }
```

```text id="cookbook-out" output-of="cookbook"
[12, 0]
[apple, banana]
[Indexed[index=0, value=a], Indexed[index=1, value=b]]
[1, 2, 1, 3]
[[1, 2, 3], [7, 8], [12, 13, 14]]
```

</details>

`Indexed` is a record, the compact data carrier of Java 16 covered in [records](/java-records). For now read it as a class with two final fields, a constructor, accessors, `equals`, `hashCode` and a `toString` that prints `Indexed[index=0, value=a]`. The output above shows, line by line, the results of `mapNotNull`, `distinctBy`, `zipWithIndex`, and two gatherers that come later in this chapter.

### State comes from the initializer {#fresh-state}

It is tempting to create the state in the factory method and let the lambda capture it. A distinct gatherer written that way creates one `HashSet` when the factory runs, and every pipeline that uses the gatherer shares that set.

<details><summary>The broken and the fixed gatherer</summary>

```java id="captured-bad"
    static <T> Gatherer<T, ?, T> distinctBroken() {
        Set<T> seen = new HashSet<>();          // shared by every run!
        return Gatherer.ofSequential(
                (_, element, downstream) ->
                        !seen.add(element) || downstream.push(element));
    }
```

```java id="captured-good"
    static <T> Gatherer<T, ?, T> distinctFixed() {
        return Gatherer.<T, Set<T>, T>ofSequential(
                HashSet::new,                   // new state per run
                (seen, element, downstream) ->
                        !seen.add(element) || downstream.push(element));
    }
```

```text id="captured-out" output-of="captured"
broken, first run:  [a, b]
broken, second run: [c]
fixed,  first run:  [a, b]
fixed,  second run: [a, c]
```

</details>

The broken version works exactly once. Using one broken gatherer object on the stream a, b, a and then on the stream a, c gives [a, b] and then [c]: the second run "forgot" a because the set still remembered it from the first run. The fixed version passes `HashSet::new` as the initializer and gives [a, b] and [a, c].

> [!IMPORTANT] Create state in the initializer
> A gatherer is a reusable *description* of an operation, and every use of it must start from fresh state. Captured mutable state survives between runs, and in a parallel stream it would also be shared between threads without synchronization. The `Gatherer` contract says it directly: an implementation must not keep references to its state beyond the method call in which it received the state.

<Quiz id="q4" />

### Emitting at the end: the finisher {#finisher}

Some gatherers cannot decide what to emit until they have seen what comes next, or until the input ends. `chunkWhile` groups runs of consecutive elements that belong together, for example consecutive integers:

```java id="chunkwhile"
    public static <T> Gatherer<T, ?, List<T>> chunkWhile(
            BiPredicate<? super T, ? super T> together) {
        return Gatherer.<T, List<T>, List<T>>ofSequential(
                ArrayList::new,
                Integrator.ofGreedy((chunk, element, downstream) -> {
                    if (!chunk.isEmpty() && !together.test(
                            chunk.getLast(), element)) {
                        List<T> full = List.copyOf(chunk);
                        chunk.clear();
                        chunk.add(element);
                        return downstream.push(full);
                    }
                    chunk.add(element);
                    return true;
                }),
                (chunk, downstream) -> {             // finisher
                    if (!chunk.isEmpty()) {
                        downstream.push(List.copyOf(chunk));
                    }
                });
    }
```

The integrator emits a chunk only when an element arrives that does *not* belong to it. The last chunk never meets such an element, so without the finisher it would be lost. The finisher receives the state and the downstream once, after the last element, and flushes what is left. Over 1, 2, 3, 7, 8, 12, 13 and 14 with the test `b == a + 1`, the gatherer emits [1, 2, 3] and [7, 8] from the integrator and [12, 13, 14] from the finisher.

Note the defensive `List.copyOf`. The state list is reused for the next chunk, so pushing it directly would hand the downstream a list that is about to change. `List.copyOf` also rejects `null`, so this gatherer is meant for streams without `null` elements. The explicit type arguments on `ofSequential` fix the state type to `List<T>`, which `ArrayList::new` alone does not pin down.

## Greedy and short-circuiting gatherers {#short-circuit}

The integrator's `boolean` result is a two-way conversation between the gatherer and the stream.

- **Downstream to gatherer:** `push` returns `false` when later stages want no more elements. A gatherer that passes this on, by returning it, lets the whole pipeline stop.
- **Gatherer to upstream:** an integrator can return `false` on its own initiative, meaning "I am done, whatever comes next". That is how a gatherer short-circuits.

[`takeWhile`](/stream-intermediate-operations#takewhile) (Java 9) stops *before* the first element that fails its predicate, which is not always what you want. `takeUntilInclusive` passes elements through up to *and including* the first one that matches:

```java id="takeuntil"
    /** Passes elements up to and including the first that matches. */
    public static <T> Gatherer<T, ?, T> takeUntilInclusive(
            Predicate<? super T> stop) {
        return Gatherer.ofSequential(
                (_, element, downstream) ->
                        downstream.push(element)
                                && !stop.test(element));
    }
```

Because it can stop the stream, it works on infinite sources. In the program below, a `peek` counts how many elements `Stream.iterate(1, n -> n + 1)` is asked to produce; the pipeline squares them and gathers with `takeUntilInclusive(sq -> sq > 50)`.

<details><summary>The short-circuit program and its output</summary>

```java id="shortcircuit"
        List<Integer> squares = Stream.iterate(1, n -> n + 1)
                .peek(_ -> generated.incrementAndGet())
                .map(n -> n * n)
                .gather(takeUntilInclusive(sq -> sq > 50))
                .toList();
```

```text id="shortcircuit-out" output-of="shortcircuit"
[1, 4, 9, 16, 25, 36, 49, 64]
elements generated: 8
```

</details>

The result is the squares 1, 4, 9, 16, 25, 36, 49 and 64, and the source generated exactly 8 elements. The gatherer returned `false` after pushing 64, the first square above 50, and the stream stopped pulling from its source.

A gatherer that never starts a short-circuit itself, though it still honours the downstream's, is called **greedy**. Declaring its integrator with `Integrator.ofGreedy` does not change what it computes. It is a hint that lets the stream choose a cheaper evaluation strategy: the stream knows it can push elements through without asking after each one whether the gatherer wants to stop. Every gatherer in `MoreGatherers` except `takeUntilInclusive` is greedy and says so. `MapGatherer` and the two distinct gatherers of the captured-state example never stop on their own either, but they do not declare it, so the stream has to treat them as possibly short-circuiting.

> [!WARNING] Return what push returns
> The contract asks every integrator and finisher to stop pushing once `push` returns `false`. In JDK 25 the stream also checks the later stages between elements, so a gatherer that ignores `push` and returns `true` in a simple pipeline still stops after a later `limit(1)`: a test that ignored `push` pulled exactly one element from its source. The result of `push` matters most where a gatherer pushes several elements in one call, in a loop inside the integrator or the finisher, because the stream cannot step in until the call returns. An integrator that pushes an endless sequence for one input never returns at all. Return the result of `push`, or combine it with your own condition as `takeUntilInclusive` does.

<Quiz id="q5" />

<Quiz id="q6" />

## Parallel-capable gatherers {#parallel}

A gatherer with a combiner can run in parallel. The stream splits the input into chunks, gives each chunk its own state from the initializer, integrates the chunks independently, and merges the states pairwise with the combiner before the finisher runs once on the merged state. `topK` keeps the k largest elements in a small min-heap, like the [`topN` collector](/custom-collectors#top-n), and two heaps combine by pouring one into the other:

```java id="topk"
    public static <T> Gatherer<T, ?, T> topK(
            int k, Comparator<? super T> order) {
        if (k < 1) {
            throw new IllegalArgumentException("k must be positive");
        }
        return Gatherer.<T, PriorityQueue<T>, T>of(
                () -> new PriorityQueue<>(order),       // a min-heap
                Integrator.ofGreedy((heap, element, downstream) -> {
                    keep(heap, element, k);
                    return true;
                }),
                (left, right) -> {                      // combiner
                    right.forEach(element -> keep(left, element, k));
                    return left;
                },
                (heap, downstream) -> {                 // finisher
                    List<T> best = new ArrayList<>(heap);
                    best.sort(order.reversed());
                    for (T element : best) {
                        if (!downstream.push(element)) {
                            return;
                        }
                    }
                });
    }
```

The helper `keep` offers the element to the heap and, if the heap then holds more than k elements, polls the smallest one out. The integrator returns `true` because nothing can be emitted before the input ends; the finisher sorts the survivors largest first and pushes them, stopping as soon as `push` returns `false`.

![Two chunks of a parallel stream. Left chunk: 8, 3, 9, 1, integrated into the heap {8, 9}. Right chunk: 7, 5, 2, 6, integrated into the heap {6, 7}. Arrows lead from both heaps to a combiner box, which pours the right heap into the left and keeps {8, 9}. An arrow leads from the combiner to a finisher box, which emits 9, 8.](figures/parallel-topk.svg)

*Figure 5. topK with k = 2 in a parallel stream: each chunk gets its own heap, the combiner merges the heaps, and the finisher emits the result.*

The factory is the four-argument `Gatherer.of`, and the gatherer is used exactly like the others in sequential and parallel streams. The program in the box below takes a million values, (37 × i) mod 1,000,003 for i below 1,000,000, and asks for the top 3 both ways. Both runs give 1000002, 1000001 and 1000000.

<details><summary>The parallel program, its output and the property test</summary>

```java id="paralleltopk"
        List<Integer> sequential = IntStream.range(0, 1_000_000)
                .map(i -> (i * 37) % 1_000_003)
                .boxed()
                .gather(topK(3, Comparator.<Integer>naturalOrder()))
                .toList();

        List<Integer> parallel = IntStream.range(0, 1_000_000)
                .parallel()
                .map(i -> (i * 37) % 1_000_003)
                .boxed()
                .gather(topK(3, Comparator.<Integer>naturalOrder()))
                .toList();
```

```text id="paralleltopk-out" output-of="paralleltopk"
sequential: [1000002, 1000001, 1000000]
parallel:   [1000002, 1000001, 1000000]
```

```java id="topk-property"
    @Property
    void topKAgreesWithSortingInParallel(
            @ForAll @Size(max = 2_000) List<Integer> xs,
            @ForAll @IntRange(min = 1, max = 20) int k) {

        List<Integer> expected = xs.stream()
                .sorted(Comparator.reverseOrder())
                .limit(k)
                .toList();
        List<Integer> actual = xs.parallelStream()
                .gather(topK(k, Comparator.<Integer>naturalOrder()))
                .toList();

        assertThat(actual).isEqualTo(expected);
    }
```

</details>

A combiner has the same obligation as a [collector's combiner](/custom-collectors#testing): merging the states of two adjacent chunks must give the same result as integrating both chunks into one state. The property test in the box above checks exactly that for random lists of up to 2,000 integers and every k from 1 to 20, comparing the parallel `topK` with sorting and `limit`. [Testing modern Java](/testing-functional-java#jqwik) explains property-based tests and [how to test a combiner](/testing-functional-java#combiners).

A gatherer *without* a combiner is still allowed in a parallel stream, and using one is not an error. The upstream stages run in parallel as usual, and the gatherer processes their output one element at a time, in encounter order, in a single state. A position-counting gatherer built with `ofSequential` in a parallel stream of 1000 elements still numbers them 0 to 999 in order.

> [!DEEPER] Going deeper
> `Stream.gather` creates a pipeline stage of the package-private class `java.util.stream.GathererOp`, and a few details of it explain behaviour you can observe. The default initializer, combiner and finisher returned by `Gatherer.defaultInitializer()` and its siblings are singletons that the stream compares by identity: a default initializer means no state to create, a default finisher means nothing to do at the end, and a default combiner means "cannot run in parallel". `Gatherer.of(integrator)` supplies a special stateless combiner instead, which is why a stateless gatherer built with `of` parallelizes while the same lambda passed to `ofSequential` does not. In a parallel stream, a gatherer *with* a combiner is evaluated like a collector: split, integrate each chunk into its own state, combine. A gatherer *without* one gets a hybrid strategy modelled on `forEachOrdered`: the upstream work runs in parallel on the fork/join pool, and the results are fed in encounter order to a single state. Short-circuiting is propagated in both strategies by cancelling the tasks to the right of the one that stopped. A non-greedy integrator also marks the stage as short-circuiting, so the source is pulled one element at a time with a cancellation check in between; with a greedy one, and nothing else in the pipeline that short-circuits, the source pushes its elements in a tight loop. [Stream internals](/stream-internals#parallel) shows the stage and sink machinery underneath.

<Quiz id="q7" />

## Composing gatherers {#composition}

One more recipe from `MoreGatherers` removes repeats that directly follow each other, which is common when cleaning up event streams or sensor data. `deduplicateConsecutive` keeps the last element seen in a small state class and skips an element equal to it. Over 1, 1, 2, 2, 2, 1, 3 and 3 it gives [1, 2, 1, 3], where `distinct()` would give [1, 2, 3].

Gatherers compose. `Gatherer.andThen` joins two gatherers into one whose output is the second applied to the output of the first. Composing `deduplicateConsecutive()` with `windowSliding(2)` gives a gatherer that turns a sensor stream into pairs of successive *changes*. Over 3, 3, 5, 5, 5, 4, 4 and 9 it emits [3, 5], [5, 4] and [4, 9]. Writing the two `gather` calls one after the other gives the same lists.

<details><summary>The dedup recipe and the composition program</summary>

```java id="dedup"
    /** Drops elements equal to the element just before them. */
    public static <T> Gatherer<T, ?, T> deduplicateConsecutive() {
        class Last {
            boolean present;
            T value;
        }
        return Gatherer.ofSequential(
                Last::new,
                Integrator.ofGreedy((last, element, downstream) -> {
                    if (last.present
                            && Objects.equals(last.value, element)) {
                        return true;                // skip the repeat
                    }
                    last.present = true;
                    last.value = element;
                    return downstream.push(element);
                }));
    }
```

```java id="composition"
        Gatherer<Integer, ?, List<Integer>> pairsOfChanges =
                MoreGatherers.<Integer>deduplicateConsecutive()
                        .andThen(Gatherers.windowSliding(2));

        List<List<Integer>> changes = Stream.of(3, 3, 5, 5, 5, 4, 4, 9)
                .gather(pairsOfChanges)
                .toList();

        List<List<Integer>> same = Stream.of(3, 3, 5, 5, 5, 4, 4, 9)
                .gather(deduplicateConsecutive())
                .gather(Gatherers.windowSliding(2))
                .toList();
```

```text id="composition-out" output-of="composition"
[[3, 5], [5, 4], [4, 9]]
true
```

</details>

The composed result is an ordinary `Gatherer` that you can store in a field, return from a method, or compose further. Choose whichever form reads better: `andThen` is for building named, reusable operations, and consecutive `gather` calls are for one-off pipelines. The JDK treats the two forms the same way. When `gather` is called on a stream whose last stage is already a gather stage, it does not add a second stage; it replaces the last stage with one whose gatherer is `previous.andThen(next)`.

## Gatherer, collector or mapMulti? {#choosing}

Java now has three extension points that look similar. The decision is usually quick:

| You need to | `mapMulti` | Collector | Gatherer |
|---|---|---|---|
| turn one element into zero or more, independently | yes | | yes |
| remember state between elements | | yes | yes |
| produce a single final result | | yes | via `fold` |
| keep streaming afterwards | yes | | yes |
| stop the stream on its own decision | | | yes |
| work on infinite input when a later stage stops early | yes | | yes |
| run in parallel | yes | yes | stateless, or with a combiner |

Reach for [`mapMulti`](/stream-intermediate-operations#mapmulti) (Java 16) for stateless one-to-many expansion; it is the simplest and cheapest. Reach for a collector when the answer is one value at the end, such as a map, a sum or a report: counting elements per key is a job for `groupingBy` with `counting()`, even though a gatherer could do it. Reach for a gatherer when the result is still a stream and state, order or early termination matters.

<Quiz id="q8" />

## Measuring a gatherer {#measuring}

Gatherers are convenient, but their cost depends on what they allocate. A moving average over 100,000 values is a good test, because the obvious solution with `windowSliding` creates a new list for every window. For n elements and a window of size k that is about n × k element copies, so the work grows with the window. A custom gatherer can keep a running sum in a small ring buffer instead: each new value is added to the sum, the value that falls out of the window is subtracted, and the work per element stays constant whatever the window size.

In a benchmark that compares a plain loop, the ring-buffer gatherer and `windowSliding` followed by an average of each window, the loop is fastest because it adds plain longs and writes its results into one `double[]`. The ring-buffer gatherer is four to five times slower than the loop, because every result is boxed into a `Double` and collected into a list, and every element passes through the stream machinery (the [boxing tax](/primitive-streams#boxing)). Its cost, however, does not depend on the window size. `windowSliding` is another five to ten times slower and gets worse as the window grows. Use it for clarity on small inputs and small windows, and write a specialized gatherer when the data is large.

> [!REALRUN] On a real machine
> The two stream versions, as JMH benchmark methods:
>
> ```java id="bench-sliding"
>     @Benchmark
>     public List<Double> windowSliding() {
>         return values.stream()
>                 .gather(Gatherers.windowSliding(window))
>                 .map(w -> w.stream()
>                            .mapToInt(Integer::intValue)
>                            .average()
>                            .orElseThrow())
>                 .toList();
>     }
> ```
>
> ```java id="bench-running"
>     static Gatherer<Integer, ?, Double> movingAverage(int n) {
>         class State {
>             final int[] ring = new int[n];
>             long sum;
>             long count;
>         }
>         return Gatherer.ofSequential(
>                 State::new,
>                 Integrator.ofGreedy((s, value, downstream) -> {
>                     int slot = (int) (s.count++ % n);
>                     s.sum += value - s.ring[slot];  // O(1) per element
>                     s.ring[slot] = value;
>                     return s.count < n
>                             || downstream.push((double) s.sum / n);
>                 }));
>     }
> ```
>
> Average time per run over the 100,000 values, in microseconds, measured with JMH on JDK 25 on an Apple M3 Pro (5 forks, 5 measurement iterations of 1 s):
>
> | Window | loop | ring-buffer gatherer | windowSliding |
> |---|---|---|---|
> | 3 | 129.0 | 591.0 | 3207.0 |
> | 50 | 121.9 | 575.4 | 6023.1 |
>
> The gatherer costs 4.6 and 4.7 times the loop. `windowSliding` costs 5.4 times the gatherer at window 3 and 10.5 times at window 50.

## A gatherer is a state machine {#state-machine}

Strip away the Java types and a gatherer is a function

$$
\mathit{step} : S \times T \to S \times R^{*}
$$

from the current state and one input to a new state and a possibly empty sequence of outputs, plus a start state (the initializer) and a final flush (the finisher). Computer scientists call this a *Mealy machine*, and the Clojure community calls the same idea a *transducer*. Seen this way, `map` and `filter` are machines with a single state, `windowFixed` is a machine whose state is a partial window, and `scan` is the machine whose state *is* its output. Summing with `scan` gives the prefix sums of a sequence, the same computation as the running balance of a bank account.

The combiner adds one more requirement. To run in parallel, two partial states must merge associatively, and an initial state must change nothing when merged. That is the *monoid* structure that also makes [collectors parallelizable](/custom-collectors#monoids), and [monoids, functors and monads](/monoids-functors-monads#monoids) studies it on its own.

**A last exercise.** A gatherer `takeLast(n)` should emit only the last n elements of a finite stream. Which of the four functions does the real work, and what is its state?

> [!SOLUTION] Show solution
>
> 1. Until the input ends, no element is known to be among the last n, so the integrator cannot push anything. It only remembers.
> 2. The state is a queue of at most n elements, for example an `ArrayDeque`. The integrator adds each element at the back and, when the queue then holds more than n, removes the front. It returns `true`.
> 3. The finisher does the real work: after the last element it pushes the queued elements from front to back, stopping early if `push` returns `false`.
> 4. Without a combiner the gatherer is sequential, built with the three-argument `ofSequential`. A combiner would be possible (keep the last n of the left queue followed by the right queue), but the gain is small because the finisher must wait for the whole input anyway.

Gatherers exist only on `Stream<T>`: `IntStream`, `LongStream` and `DoubleStream` have no `gather`. The next chapter, [primitive streams](/primitive-streams), shows the boxing-free operations they offer instead.
