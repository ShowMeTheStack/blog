---
title: "Stream Anti-Patterns, and When to Use a Loop"
slug: "stream-anti-patterns"
date: "2026-12-14"
updated: "2026-12-14"
description: "Eleven common mistakes in Java stream code, each paired with a replacement that a property test shows to be equivalent, and five questions that decide when a plain loop is the better choice."
tags: [java, streams, anti-patterns, refactoring, property-based-testing, loops, code-style]
series: "Java"
series_order: 46
teaches: [stream-anti-pattern-gallery, loop-test, proving-refactorings-safe, stream-style-conventions]
mentions: [count-may-skip-pipeline, stream-debugging-with-peek, short-circuiting-operations, stateful-barriers, collectors-groupingby, mutable-reduction-collect, three-argument-reduce, parallel-reduction-correctness, boxing-tax, wrapper-classes-and-autoboxing, optional-stream, arraylist-vs-linkedlist, non-interference-and-statelessness, property-based-testing, builtin-gatherers, checked-exceptions-in-lambdas, stream-tolist-vs-collectors-tolist, immutable-and-unmodifiable-views, foreach-vs-foreachordered, streams-vs-loops-performance, loop-to-stream-conversions, pin-then-move-refactoring]
prerequisites: [laziness-and-short-circuiting, reduce, mutable-reduction-collect, collectors-groupingby, primitive-streams, parallel-streams-forkjoin]
merged_from: []
---

The chapters before this one showed what streams do well. This one is about how they are misused. Every pattern below appears regularly in real code. Most of them compile, most even give the right answer, and yet each is slower, more fragile or harder to read than the code that should replace it.

Each pattern is shown as a pair of methods: the anti-pattern, whose name ends in `Before`, and its replacement, whose name ends in `After`. A property test runs both methods of each pair that is meant to be equivalent on many generated inputs and checks that they agree, so you can apply the replacements with confidence. The chapter then turns the question around and asks when a plain loop beats any stream.

**Prerequisites:** [your first streams](/do-you-know-java-streams) for laziness and formatting, [terminal operations](/stream-terminal-operations) for `count`, `reduce` and `collect`, [grouping with collectors](/collectors-in-depth#grouping), [primitive streams](/primitive-streams) and [parallel streams](/parallel-streams).

Figure 1 sorts the eleven patterns by the harm they do. Three give wrong or fragile results, five waste work, and three add steps that a reader has to see through.

![Three boxes stacked from top to bottom. Wrong or fragile results: accumulating into an outside collection, doing real work in peek, isPresent followed by get. Wasted work: sorting before filtering, counting to test whether something exists, a stream inside a stream, building a collection with reduce, boxing arithmetic. Noise: collecting and then streaming again, a stream just to call forEach, streaming over indexes for no reason.](figures/gallery-map.svg)
*Figure 1. The eleven anti-patterns of this chapter, grouped by the harm they do.*

## Results built by side effects {#side-effects}

A stream pipeline is meant to compute a value: a list, a number, a map. The first two patterns use a stream as a disguised loop and do the real work in a **side effect**, a change to some state outside the pipeline. Both methods of each pair are below.

```java id="ap-side"
    static List<String> upperBefore(List<String> words) {
        List<String> result = new ArrayList<>();
        words.stream()
             .filter(w -> w.length() > 3)
             .forEach(w -> result.add(w.toUpperCase()));
        return result;
    }

    static List<String> upperAfter(List<String> words) {
        return words.stream()
                .filter(w -> w.length() > 3)
                .map(String::toUpperCase)
                .toList();
    }

    static int lengthsBefore(List<String> words) {
        int[] total = {0};
        words.stream()
             .peek(w -> total[0] += w.length())     // work in peek
             .count();                              // may skip it!
        return total[0];
    }

    static int lengthsAfter(List<String> words) {
        return words.stream()
                .mapToInt(String::length)
                .sum();
    }
```

### Accumulating into an outside collection {#outside-collection}

`upperBefore` creates an empty list, streams the words and adds to the list from inside `forEach`. The stream itself produces nothing, and the result appears through a side effect. `upperAfter` lets the stream produce the list. It is shorter, and a reader sees in one expression where the result comes from.

The outside list also breaks under parallel execution. On a parallel stream, `forEach` runs its lambda on several threads at once, and `ArrayList.add` called from several threads can lose elements, leave `null` gaps or throw `ArrayIndexOutOfBoundsException`, as [parallel streams](/parallel-streams#shared-state) showed. Wrapping the list with `Collections.synchronizedList` stops the corruption, but the elements then arrive in whatever order the threads happen to finish. A collector has neither problem: each thread fills its own container, and the containers are merged in encounter order.

A side effect at the very end of a pipeline is a different matter. Printing each result, writing it to a file or sending it to a service is what `forEach` is for, as long as the lambda does not build the value the method returns. The harm starts when a lambda changes state that the program reads afterwards. A related rule, [non-interference](/stream-intermediate-operations#non-interference), forbids changing the stream's own source while the pipeline runs: adding to `words` from inside a pipeline over `words` ends, for an `ArrayList`, in a `ConcurrentModificationException`.

One difference between `upperBefore` and `upperAfter` is easy to miss. `upperBefore` returns an `ArrayList` that the caller may change, while `toList()` (Java 16) returns an [unmodifiable list](/immutability-in-java#views). A caller that adds to the result gets an `UnsupportedOperationException` after the refactoring. When callers need a mutable list, end the pipeline with `Collectors.toCollection(ArrayList::new)` instead.

### Doing real work in peek {#peek}

`lengthsBefore` adds up the word lengths inside `peek` and calls `count()` only to make the pipeline run. This version gives a wrong answer. Since Java 9, `count()` may return without running the pipeline when it can compute the count directly from the source, as [the chapter on terminal operations](/stream-terminal-operations#count) explains. In the JDK's implementation, a list knows its size and `peek` cannot change the number of elements, so the stream returns the size of the list and never calls the lambda. The total stays at 0.

For the three words map, filter and reduce, `lengthsBefore` returns 0 while `lengthsAfter` returns $3 + 6 + 6 = 15$. Now put a filter in front of the `peek`. The stream can no longer know how many elements survive, so it must run the pipeline to count them, and the same `peek` suddenly computes the right total of 15. A result that depends on whether an optimization applies is fragile: a harmless edit elsewhere in the pipeline changes what the method computes. On Java 8, where `count()` always traversed the stream, `lengthsBefore` returned the correct total, and it broke silently when the code moved to a newer JDK.

Two smaller signs point the same way. The one-element array `int[] total` exists only because a lambda may not assign to a local variable of the enclosing method, so the code is working against the language. And `peek` exists for [debugging](/do-you-know-java-streams#debugging); its own documentation warns that the action may not run for elements the stream does not need to produce.

<details><summary>A program that shows both behaviours of peek</summary>

```java title="PeekCount.java"
import java.util.List;

public class PeekCount {
    public static void main(String[] args) {
        List<String> words = List.of("map", "filter", "reduce");

        int[] total = {0};
        long n = words.stream()
                .peek(w -> total[0] += w.length())
                .count();
        System.out.println("peek, count:         count " + n
                + ", total " + total[0]);

        total[0] = 0;
        n = words.stream()
                .filter(w -> !w.isEmpty())
                .peek(w -> total[0] += w.length())
                .count();
        System.out.println("filter, peek, count: count " + n
                + ", total " + total[0]);

        int sum = words.stream().mapToInt(String::length).sum();
        System.out.println("mapToInt, sum:       total " + sum);
    }
}
```

```text output-of="PeekCount"
peek, count:         count 3, total 0
filter, peek, count: count 3, total 15
mapToInt, sum:       total 15
```

</details>

> [!DEEPER] Going deeper
> The rule behind both patterns is written down in the package documentation of `java.util.stream`, in its section on side effects: the lambdas passed to stream operations should not change state outside the pipeline, because the library may run them on any thread, in any order, or not at all. Whether `count()` may skip the work depends on a flag the source sets, called SIZED ([stream flags](/stream-internals#flags)). A list sets it, and `peek`, `map` and `sorted` keep it because they never change the number of elements. `filter`, `flatMap` and `takeWhile` clear it, which is why a filter in front of the `peek` brings the side effect back. `forEach` makes no ordering promise even on a sequential stream; [forEachOrdered](/stream-terminal-operations#foreach) does.

<Quiz id="q1" />

<Quiz id="q2" />

## Work the pipeline did not need {#wasted-work}

The next three patterns give the right result and waste work, often far more of it than the code suggests.

```java id="ap-wasted"
    static List<String> sortFirstBefore(List<String> words) {
        return words.stream()
                .sorted()                           // sorts everything
                .filter(w -> w.startsWith("f"))
                .toList();
    }

    static List<String> sortFirstAfter(List<String> words) {
        return words.stream()
                .filter(w -> w.startsWith("f"))     // shrink first
                .sorted()
                .toList();
    }

    static boolean anyLongBefore(List<String> words) {
        return words.stream()
                .filter(w -> w.length() > 6)
                .count() > 0;                       // counts them all
    }

    static boolean anyLongAfter(List<String> words) {
        return words.stream()
                .anyMatch(w -> w.length() > 6);   // stops at the first
    }
```

### Sorting before filtering {#sort-late}

`sorted` is a [stateful barrier](/stream-intermediate-operations#barrier-cost): it must see every element before it can pass on the first one, so it buffers and sorts its whole input. In `sortFirstBefore` it sorts all the words and then the filter throws most of them away. `sortFirstAfter` filters first and sorts only the survivors.

The two methods always return the same list. A filter tests each element on its own and keeps the survivors in their order, so filtering and sorting can be done in either order. This gives the general rule: move filters and other steps that shrink the stream early, and put stateful or expensive steps as late as possible. The rule holds only for steps that can trade places in this way, and [a worked problem below](#proving) shows one that cannot.

![Two columns. Left, sort then filter: 1,000 words enter sorted, which makes 8,681 comparisons, and the filter then keeps the 33 words that start with f. Right, filter then sort: the filter keeps 33 words, and sorted makes only 124 comparisons. Both columns end with the same 33 words in the same order, and a note says that filtering first makes about 70 times fewer comparisons.](figures/sort-late.svg)
*Figure 2. Sorting before or after the filter: the same 33 words come out, at very different cost.*

### Counting to find out whether something exists {#count-exists}

`count() > 0` visits every element to answer a yes-or-no question. `anyMatch` stops at the first element that matches, and its name says what the code means. On an infinite stream the difference is between an answer and a program that never returns.

### A stream inside a stream {#nested}

The third pattern hides a loop inside a loop.

```java id="ap-nested"
    static Map<Integer, List<String>> nestedBefore(
            List<String> words) {
        return words.stream()
                .map(String::length)
                .distinct()
                .collect(java.util.stream.Collectors.toMap(
                        len -> len,
                        len -> words.stream()     // a stream per key:
                                .filter(w -> w.length() == len)
                                .toList()));         // O(n * keys)
    }

    static Map<Integer, List<String>> nestedAfter(
            List<String> words) {
        return words.stream()
                .collect(groupingBy(String::length, toList()));
    }
```

`nestedBefore` first finds the distinct lengths, then streams the whole list once more for every length to pick out the words of that length. With $n$ words and $k$ distinct lengths, that is $n$ length calls for the first pass and $k \times n$ for the inner passes. `groupingBy` puts every word into its group in one pass of $n$ calls. Nested streams over the same data are almost always a grouping in disguise.

### Measuring the waste {#measured}

To see the sizes, a small program counts the work each version does on 1,000 random words whose lengths cycle through 1 to 10. A counting comparator records the comparisons of `sorted`, and a counting length method records how often each version asks for a word's length.

| Pattern | Before | After |
|---|---|---|
| Sorting before filtering | 8,681 comparisons | 124 comparisons |
| Counting to test existence | 1,000 words tested | 7 words tested |
| A stream inside a stream | 11,000 length calls | 1,000 length calls |

Only 33 of the words start with f. Sorting $n$ elements takes roughly $n \log_2 n$ comparisons, which is about 9,966 for 1,000 words and about 166 for 33, so the measured counts are of the expected size, and filtering first makes about 70 times fewer comparisons. The first word longer than 6 letters is the seventh, since the lengths run 1, 2, 3 and so on, and `anyMatch` stops there. The nested version makes $1000 + 10 \times 1000 = 11000$ length calls, exactly the $n + k \times n$ of the analysis.

<details><summary>The measuring program and its output</summary>

The counter is a side effect, which this chapter warns against in real logic; here it only measures a sequential stream.

```java title="WorkCount.java"
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.Map;
import java.util.Random;
import java.util.stream.Collectors;

public class WorkCount {
    static long work;                  // a counter for measuring, nothing else

    static int length(String w) {
        work++;
        return w.length();
    }

    public static void main(String[] args) {
        Random random = new Random(42);
        List<String> words = new ArrayList<>();
        for (int i = 0; i < 1000; i++) {
            StringBuilder w = new StringBuilder();
            for (int j = 0; j <= i % 10; j++) {          // lengths 1 to 10
                w.append((char) ('a' + random.nextInt(26)));
            }
            words.add(w.toString());
        }
        Comparator<String> counting = (a, b) -> {
            work++;
            return a.compareTo(b);
        };

        work = 0;
        List<String> sortFirst = words.stream()
                .sorted(counting)
                .filter(w -> w.startsWith("f"))
                .toList();
        System.out.println("sort, then filter:      " + work
                + " comparisons");
        work = 0;
        List<String> filterFirst = words.stream()
                .filter(w -> w.startsWith("f"))
                .sorted(counting)
                .toList();
        System.out.println("filter, then sort:      " + work
                + " comparisons, " + filterFirst.size()
                + " words, same: " + filterFirst.equals(sortFirst));

        work = 0;
        boolean found = words.stream()
                .filter(w -> length(w) > 6)
                .count() > 0;
        System.out.println("count() > 0:            " + work
                + " words tested, " + found);
        work = 0;
        found = words.stream().anyMatch(w -> length(w) > 6);
        System.out.println("anyMatch:               " + work
                + " words tested, " + found);

        work = 0;
        Map<Integer, List<String>> nested = words.stream()
                .map(WorkCount::length)
                .distinct()
                .collect(Collectors.toMap(
                        len -> len,
                        len -> words.stream()
                                .filter(w -> length(w) == len)
                                .toList()));
        System.out.println("stream inside a stream: " + work
                + " length calls, " + nested.size() + " keys");
        work = 0;
        Map<Integer, List<String>> grouped = words.stream()
                .collect(Collectors.groupingBy(WorkCount::length));
        System.out.println("groupingBy:             " + work
                + " length calls, same: " + grouped.equals(nested));
    }
}
```

```text output-of="WorkCount"
sort, then filter:      8681 comparisons
filter, then sort:      124 comparisons, 33 words, same: true
count() > 0:            1000 words tested, true
anyMatch:               7 words tested, true
stream inside a stream: 11000 length calls, 10 keys
groupingBy:             1000 length calls, same: true
```

</details>

<Quiz id="q3" />

<Quiz id="q4" />

## Detours that add nothing {#detours}

The next two patterns give the right answer at nearly the right cost. Their harm is to the reader, who has to work out that an extra step does nothing.

```java id="ap-detours"
    static List<String> twoPassBefore(List<String> words) {
        List<String> longOnes = words.stream()
                .filter(w -> w.length() > 3)
                .toList();
        return longOnes.stream()                    // stream again
                .sorted()
                .toList();
    }

    static List<String> twoPassAfter(List<String> words) {
        return words.stream()
                .filter(w -> w.length() > 3)
                .sorted()
                .toList();
    }

    static void printBefore(List<String> words) {
        words.stream().forEach(System.out::println);
    }

    static void printAfter(List<String> words) {
        words.forEach(System.out::println);
    }
```

### Collecting, then streaming again {#two-pass}

`twoPassBefore` collects the long words into a list only to stream that list again. The list costs an allocation and a copy, and it splits one pipeline into two for no reason. An intermediate list is useful when it has a name and a purpose: it is used more than once, or it is a value the reader should know about. Since a stream can be traversed only once, a list is also the right tool when the same elements are needed twice. None of that applies here.

### A stream just to call forEach {#stream-foreach}

`Iterable.forEach` has existed since Java 8, so every collection already has a `forEach` method, and a plain for-each loop is just as good. A stream with nothing but `forEach` builds pipeline machinery and uses none of it. There is also a small difference in guarantees: `forEach` on a list visits the elements in list order, while `Stream.forEach` promises no order at all, even though a sequential stream happens to keep it.

## Habits from loops and null checks {#habits}

Programmers who learned Java with index loops and explicit null checks often carry those habits into streams. The next pair of patterns shows two of them.

```java id="ap-habits"
    static List<String> indexesBefore(List<String> words) {
        return IntStream.range(0, words.size())
                .mapToObj(words::get)             // indexes for nothing
                .map(String::strip)
                .toList();
    }

    static List<String> indexesAfter(List<String> words) {
        return words.stream()
                .map(String::strip)
                .toList();
    }

    static List<Integer> optionalGetBefore(
            List<Optional<Integer>> xs) {
        return xs.stream()
                .filter(Optional::isPresent)
                .map(Optional::get)
                .toList();
    }

    static List<Integer> optionalGetAfter(
            List<Optional<Integer>> xs) {
        return xs.stream()
                .flatMap(Optional::stream)
                .toList();
    }
```

### Streaming over indexes for no reason {#indexes}

`indexesBefore` streams the numbers $0$ to $n - 1$ and looks each word up by its index. When only the elements are used, stream the elements. Indexes are sometimes necessary, for example to compare an element with its neighbours, and [the loop test](#loop-test) below deals with that case.

The index version is also slow on lists without fast random access. A [LinkedList](/collections-in-java#lists) answers `get(i)` by walking from the nearer end, which takes $\min(i,\, n - 1 - i)$ steps. Over the whole list that adds up to about $n^2/4$ steps. For $n = 1000$ the total $S$ is

$$
\begin{aligned}
S &= \sum_{i=0}^{999} \min(i,\, 999 - i)\\
  &= 2\,(0 + 1 + \dots + 499)\\
  &= 249500.
\end{aligned}
$$

The iterator behind `stream()` moves one step per element, so it takes about 1,000 steps for the same list.

### isPresent followed by get {#optional-get}

`optionalGetBefore` keeps the non-empty optionals and then unwraps them. It works, but the `get` is safe only because of the filter on the line above it. If someone later removes or changes that filter, `get` throws `NoSuchElementException`. `Optional.stream` (Java 9) turns an optional into a stream of zero or one element, so `flatMap(Optional::stream)` says "keep the values that are there" in one step and has no `get` that could fail. Outside streams the same advice holds: when an empty optional would be a bug and you really need the value, `orElseThrow()` (Java 10) says so more clearly than `get`. The [Optional chapter](/optional-done-right) has more of these idioms.

<Quiz id="q5" />

## Reductions that fight the API {#reductions}

The last two patterns of the gallery misuse `reduce`. The first builds a collection with it, and the second does arithmetic on boxed numbers.

```java id="ap-reduce"
    static List<Integer> reduceListBefore(List<Integer> xs) {
        return xs.stream().reduce(new ArrayList<Integer>(),
                (acc, x) -> {
                    List<Integer> next = new ArrayList<>(acc);  // copy!
                    next.add(x * 2);
                    return (ArrayList<Integer>) next;
                },
                (a, b) -> {
                    a.addAll(b);
                    return a;
                });
    }

    static List<Integer> reduceListAfter(List<Integer> xs) {
        return xs.stream().map(x -> x * 2).toList();
    }

    static int boxedSumBefore(List<Integer> xs) {
        return xs.stream()
                .map(x -> x * x)                  // boxes every result
                .reduce(0, Integer::sum);
    }

    static int boxedSumAfter(List<Integer> xs) {
        return xs.stream()
                .mapToInt(x -> x * x)
                .sum();
    }
```

### Building a collection with reduce {#reduce-list}

`reduce` combines immutable values, such as numbers and strings, into one value. A list built with `reduce` can go wrong in two ways. If the accumulator adds to the identity list, every chunk of a parallel stream adds to that one shared list, and the result is corrupted. If the accumulator copies the list at each step to stay correct, as `reduceListBefore` does, the work grows with the square of the input.

Step $i$ copies the $i$ elements collected so far, so $n$ elements cost

$$
0 + 1 + \dots + (n - 1) = \frac{n(n-1)}{2}
$$

element copies. For 1,000 elements that is 499,500 copies and 1,000 discarded lists, all to build a list that `map` and `toList` write once per element. Mutable containers belong in [collect](/stream-terminal-operations#mutable), which gives each thread its own container and merges them at the end, and this particular reduction is just a `map`. The cast to `ArrayList<Integer>` is one more warning sign: the identity's type forces the accumulator to return an `ArrayList`, so the code has to cast its way through.

> [!DEEPER] Going deeper
> The combiner of `reduceListBefore` adds to its first argument. That is safe only while the first argument is never the identity itself. In a parallel run, a chunk that receives no elements returns the identity unchanged. With no filter in front of the `reduce`, chunks are never empty here, but add one and a chunk whose elements are all filtered out returns the shared identity, which `a.addAll(b)` then changes. Every later use of the identity sees the extra elements. The [laws of reduction](/stream-terminal-operations#laws) rule this out: the identity must stay an identity, so nothing may modify it.

### Boxing arithmetic {#boxing}

On a `Stream<Integer>`, `map(x -> x * x)` unboxes each element, multiplies, and boxes the result into an `Integer` object. The language guarantees cached objects only for values from -128 to 127 (the [Integer cache](/basics-of-java-for-c-programmers#integer-cache)); with the default settings, every other result is a new object unless the JIT manages to remove the allocation. `reduce(0, Integer::sum)` then unboxes and boxes again for every partial sum. `mapToInt` switches to an `IntStream` once, and `sum` adds plain `int` values. Both versions do `int` arithmetic, so they overflow in exactly the same way and always return the same result. Switch to a primitive stream as soon as a pipeline starts doing arithmetic ([what boxing costs](/primitive-streams#boxing)).

> [!REALRUN] On a real machine
> The book's JMH benchmark for this pattern sums squares three ways: with the boxed pipeline of `boxedSumBefore` over a `List<Integer>`, with `IntStream` over an `int[]`, and with a plain loop. On an Apple M3 Pro with JDK 25 (three forks, five one-second measurements each), the average times per call were:
>
> | Version | 1,000 values | 100,000 values |
> |---|---|---|
> | boxed `Stream<Integer>` | 3.37 µs | 404.7 µs |
> | `IntStream` | 0.170 µs | 19.4 µs |
> | loop | 0.104 µs | 18.8 µs |
>
> At 100,000 values the boxed pipeline is about 21 times slower than `IntStream`, and `IntStream` is only about 3% slower than the loop. The `IntStream` version reads an `int[]`, so it also avoids unboxing the stored elements. `boxedSumAfter` still reads a `List<Integer>` and saves only the boxing of the intermediate results, so expect a smaller gain from that change alone.

<Quiz id="q6" />

## Proving that a refactoring is safe {#proving}

Each `After` method claims to compute exactly what its `Before` computed. A few hand-written examples make that plausible, but they rarely include the inputs where two versions differ. A **property-based test** states a fact that must hold for every input and lets a library generate the inputs. The book uses jqwik, which [the testing chapter](/testing-functional-java#jqwik) introduces properly. Here is the heart of the test for the gallery:

```java id="test-core"
    @Property
    void refactoringsPreserveResults(
            @ForAll @Size(max = 30)
            List<@AlphaChars @StringLength(max = 9) String> words,
            @ForAll @Size(max = 30)
            List<@IntRange(min = -100, max = 100) Integer> xs) {
        assertThat(Gallery.upperAfter(words))
                .isEqualTo(Gallery.upperBefore(words));
        assertThat(Gallery.nestedAfter(words))
                .isEqualTo(Gallery.nestedBefore(words));
        assertThat(Gallery.reduceListAfter(xs))
                .isEqualTo(Gallery.reduceListBefore(xs));
    }

    @Property
    void peekIsNotReliable(
            @ForAll @Size(min = 1, max = 10)
            List<@StringLength(min = 1, max = 5) String> ws) {
        // The "before" loses its side effect: count() skips peek.
        assertThat(Gallery.lengthsBefore(ws)).isZero();
        assertThat(Gallery.lengthsAfter(ws)).isPositive();
    }
```

The annotations describe the inputs. `words` is a list of at most 30 words of up to 9 letters, and `xs` is a list of at most 30 integers between -100 and 100. jqwik calls each property method with 1,000 generated inputs by default, and when one fails it shrinks the failing input to a small counterexample before reporting it. The first property compares every pair that is meant to be equivalent; the full class below lists all nine. The second property does the opposite for the `peek` pair: it records that the two methods differ, so the difference is documented and checked instead of forgotten. The two printing methods are left out, since they produce output instead of a value.

<details><summary>The full test class</summary>

```java id="test-full"
package vf.ch21;

import static org.assertj.core.api.Assertions.assertThat;

import java.util.List;
import java.util.Optional;
import net.jqwik.api.ForAll;
import net.jqwik.api.Property;
import net.jqwik.api.constraints.AlphaChars;
import net.jqwik.api.constraints.IntRange;
import net.jqwik.api.constraints.Size;
import net.jqwik.api.constraints.StringLength;

/** Every "after" must compute exactly what its "before" computed. */
class GalleryTest {

    @Property
    void refactoringsPreserveResults(
            @ForAll @Size(max = 30)
            List<@AlphaChars @StringLength(max = 9) String> words,
            @ForAll @Size(max = 30)
            List<@IntRange(min = -100, max = 100) Integer> xs) {
        assertThat(Gallery.upperAfter(words))
                .isEqualTo(Gallery.upperBefore(words));
        assertThat(Gallery.twoPassAfter(words))
                .isEqualTo(Gallery.twoPassBefore(words));
        assertThat(Gallery.sortFirstAfter(words))
                .isEqualTo(Gallery.sortFirstBefore(words));
        assertThat(Gallery.anyLongAfter(words))
                .isEqualTo(Gallery.anyLongBefore(words));
        assertThat(Gallery.indexesAfter(words))
                .isEqualTo(Gallery.indexesBefore(words));
        assertThat(Gallery.nestedAfter(words))
                .isEqualTo(Gallery.nestedBefore(words));
        assertThat(Gallery.reduceListAfter(xs))
                .isEqualTo(Gallery.reduceListBefore(xs));
        assertThat(Gallery.boxedSumAfter(xs))
                .isEqualTo(Gallery.boxedSumBefore(xs));
        var optionals = xs.stream()
                .map(x -> x % 2 == 0 ? Optional.of(x)
                                     : Optional.<Integer>empty())
                .toList();
        assertThat(Gallery.optionalGetAfter(optionals))
                .isEqualTo(Gallery.optionalGetBefore(optionals));
    }

    @Property
    void peekIsNotReliable(
            @ForAll @Size(min = 1, max = 10)
            List<@StringLength(min = 1, max = 5) String> ws) {
        // The "before" loses its side effect: count() skips peek.
        assertThat(Gallery.lengthsBefore(ws)).isZero();
        assertThat(Gallery.lengthsAfter(ws)).isPositive();
    }

    @org.junit.jupiter.api.Test
    void examples() {
        assertThat(Gallery.upperAfter(List.of("map", "filter")))
                .containsExactly("FILTER");
    }
}
```

</details>

The same technique works for any refactoring of your own, and Figure 3 shows its shape. Keep the old method in the test sources for a while, and state as a property that the new method agrees with it on generated inputs. That turns "I think this is equivalent" into evidence, and it finds the inputs, such as empty lists, where two versions part ways. Once the property has passed for a while, the old method can be deleted. The [refactoring katas](/refactoring-katas) apply this "pin, then move" approach to larger changes.

![A generator produces random lists, here the empty list, the list cat, ox and the list map, filter. Each list goes to both the old method and the new method. A comparison box checks that the two results are equal. When they differ, the failing list is shrunk to a small counterexample and reported.](figures/property-test.svg)
*Figure 3. A property test of a refactoring: the same generated input goes to the old and the new method, and the results must be equal.*

A property is only as strong as its comparison and its generator. `isEqualTo` compares values, so it cannot see that `upperAfter` returns an unmodifiable list where `upperBefore` returned a mutable one, or that the map values of `nestedBefore` are a different list class from those of `nestedAfter`. It says nothing about speed or about output printed along the way. It also never tests inputs the generator does not produce: these generators make no `null` elements, so behaviour with nulls is not covered.

**Problem.** To sort late, a teammate changes `xs.stream().sorted().limit(3).toList()` into `xs.stream().limit(3).sorted().toList()`. Would a property test comparing the two versions pass? Give a small counterexample, or explain why none exists.

> [!SOLUTION] Show solution
>
> 1. The original sorts all the elements and keeps the first three, so it returns the three smallest elements in order. The new version keeps the first three elements of the input and sorts only those.
> 2. The two agree only when the first three elements happen to be the three smallest, so a counterexample needs a small element after position three.
> 3. Take the list 3, 1, 2, 0. The original sorts it to 0, 1, 2, 3 and returns 0, 1, 2. The new version keeps 3, 1, 2 and returns 1, 2, 3.
> 4. The property test fails and reports a short list of this kind. A filter may move in front of `sorted` because it tests each element on its own. `limit` depends on position, so moving it changes which elements survive.

<Quiz id="q7" />

## The loop test {#loop-test}

Streams are not always better than loops. Before writing a stream, ask five questions.

1. **Is it a transformation of a collection into a result?** Filtering, mapping, grouping, counting and finding suit a stream. Printing, updating state or calling services for their effects is probably a loop or a `forEach`.
2. **Does it need to look at neighbours or indexes?** Pairs of adjacent elements and sliding windows call for a [gatherer](/stream-gatherers#windows) or a loop. Arbitrary index arithmetic calls for a loop.
3. **Does it need to exit early under complex conditions, or change several variables?** A loop says this directly; a stream has to simulate it.
4. **Does it throw checked exceptions?** A loop handles them naturally, while a stream needs one of the workarounds of [checked exceptions and lambdas](/checked-exceptions-and-lambdas).
5. **Would a reader understand it faster as a stream?** This question matters most, and the answer depends on the team.

![A flowchart of the five questions. A transformation of a collection into a result leads on to the next question; work done for its effects leads to a loop or forEach. Neighbours or indexes lead to a loop or a gatherer. Complex early exits or several changing variables lead to a loop. Checked exceptions lead to a loop. Finally, if a reader would understand a stream faster, write a stream; otherwise write a loop.](figures/loop-test.svg)
*Figure 4. The loop test as a flowchart. A "yes" to any of the three middle questions points to a loop, and the last question decides the rest.*

Here is a case where the loop wins: finding the first position at which three consecutive values increase. It needs indexes, neighbours and an early return, and a loop expresses all three directly.

```java id="loop-src"
    /** Index of the first run of three increasing values, or -1. */
    static int firstRising(List<Integer> xs) {
        for (int i = 0; i + 2 < xs.size(); i++) {
            if (xs.get(i) < xs.get(i + 1)
                    && xs.get(i + 1) < xs.get(i + 2)) {
                return i;
            }
        }
        return -1;
    }
```

For the values 5, 3, 4, 6, 2 the method returns 1, because 3, 4, 6 is the first increasing run and it starts at index 1. A stream version needs `IntStream.range` over the indexes, a filter that reads three elements by index, and `findFirst` with `orElse(-1)`. That is a little shorter, but no clearer, since the indexes are still there. With `Gatherers.windowSliding(3)` (Java 24) the stream works on windows of three values, which reads well, but a window carries no index. The code must count the windows before the first rising one with `takeWhile`, turn that count into -1 when no window rises, and handle the single short window that a list of fewer than three values produces. All three versions give the same answers in the program below, and the loop is still the easiest to check.

<details><summary>The book's program, and three versions side by side</summary>

```java id="loop-full"
package vf.ch21;

import java.util.List;

public class LoopOrStream {

    /** Index of the first run of three increasing values, or -1. */
    static int firstRising(List<Integer> xs) {
        for (int i = 0; i + 2 < xs.size(); i++) {
            if (xs.get(i) < xs.get(i + 1)
                    && xs.get(i + 1) < xs.get(i + 2)) {
                return i;
            }
        }
        return -1;
    }

    public static void main(String[] args) {
        System.out.println(firstRising(List.of(5, 3, 4, 6, 2)));
    }
}
```

```text id="loop-out" output-of="looporstream"
1
```

```java title="FirstRising.java"
import java.util.List;
import java.util.stream.Gatherers;
import java.util.stream.IntStream;

public class FirstRising {
    static boolean rising(List<Integer> w) {
        return w.size() == 3 && w.get(0) < w.get(1) && w.get(1) < w.get(2);
    }

    static int withLoop(List<Integer> xs) {
        for (int i = 0; i + 2 < xs.size(); i++) {
            if (rising(xs.subList(i, i + 3))) {
                return i;
            }
        }
        return -1;
    }

    static int withRange(List<Integer> xs) {
        return IntStream.range(0, Math.max(0, xs.size() - 2))
                .filter(i -> rising(xs.subList(i, i + 3)))
                .findFirst()
                .orElse(-1);
    }

    static int withGatherer(List<Integer> xs) {
        long skipped = xs.stream()
                .gather(Gatherers.windowSliding(3))
                .takeWhile(w -> !rising(w))
                .count();
        return skipped < xs.size() - 2 ? (int) skipped : -1;
    }

    public static void main(String[] args) {
        List<List<Integer>> inputs = List.of(List.of(5, 3, 4, 6, 2),
                List.of(1, 2, 3), List.of(3, 2, 1), List.of(1, 2));
        for (List<Integer> xs : inputs) {
            System.out.println(xs + ": loop " + withLoop(xs)
                    + ", range " + withRange(xs)
                    + ", gatherer " + withGatherer(xs));
        }
    }
}
```

```text output-of="FirstRising"
[5, 3, 4, 6, 2]: loop 1, range 1, gatherer 1
[1, 2, 3]: loop 0, range 0, gatherer 0
[3, 2, 1]: loop -1, range -1, gatherer -1
[1, 2]: loop -1, range -1, gatherer -1
```

</details>

Speed is missing from the five questions on purpose. A well-written stream and a well-written loop usually run at similar speeds, and the anti-patterns above cost far more than the choice between them.

> [!REALRUN] On a real machine
> The book's JMH benchmark counts two-letter words by their first letter, once with `groupingBy(..., counting())` and once with a loop that calls `Map.merge`. On an Apple M3 Pro with JDK 25, the average times per call were 9.69 µs for the collector and 6.65 µs for the loop at 1,000 words, and 799.9 µs and 687.4 µs at 100,000 words. The loop is about 16% faster on the large input, a real but modest gap next to the factor of 21 between boxed and primitive data in the previous section.

<Quiz id="q8" />

## Team conventions {#conventions}

Stream code stays readable when a team agrees on a few conventions. These are the ones this series follows, and they make a good starting point.

- One operation per line, with the dots aligned, as in [the formatting advice](/do-you-know-java-streams#debugging) of the first streams chapter.
- Method references where they only name an operation, and a named method for any lambda longer than two lines.
- No side effects in intermediate operations, and no `forEach` that builds a result.
- Primitive streams for arithmetic.
- `toList()` for results, and an explicit collector when a particular collection type is required.
- No pipeline longer than about eight steps without an intermediate result that has a meaningful name.

Static analysis tools such as IntelliJ IDEA's inspections and SonarQube detect several of the patterns in this chapter automatically, which keeps the conventions from depending on every reviewer's memory. The [modern gotchas](/modern-java-gotchas#gallery-puzzles) chapter returns to the gallery as predict-the-output puzzles.

## A last exercise: a crude detector {#detector}

**Problem.** Suppose you write a small script that scans Java source files line by line with two regular expressions, one for `.count() > 0` and one for `.stream().forEach(`. What does it miss, and what does it flag wrongly?

> [!SOLUTION] Show solution
>
> 1. Two patterns that do the job on the simple cases are `\.count\(\)\s*>\s*0` and `\.stream\(\)\s*\.forEach\(`.
> 2. It misses every other spelling of the same idea: `count() >= 1`, `count() != 0` and `0 < s.count()`. It also misses pipelines formatted one operation per line, the style recommended above, because `.stream()` and `.forEach(` then sit on different lines, and a script that reads line by line never sees them together.
> 3. It flags text that only looks like code, such as the same characters inside a comment or a string literal.
> 4. It flags calls that are not stream calls at all. A class of your own may have a cheap `count()` method, or a `stream()` method that returns something other than a `java.util.stream.Stream`. A regular expression sees only characters and knows nothing about types.
> 5. To do better, a tool must parse the code and resolve the types of the expressions, which is what IDE inspections and Error Prone do.

The next chapter, [immutability](/immutability-in-java), looks at the values that streams work best with: objects that cannot change after they are built.
