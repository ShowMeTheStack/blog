---
title: "Your First Streams: Internal Iteration, Pipelines and Laziness"
slug: "do-you-know-java-streams"
date: "2024-11-22T05:28:35.206Z"
updated: "2026-12-14"
description: "A stream describes a computation over a sequence of elements and runs it only when a terminal operation asks for a result. This chapter covers internal iteration, the parts of a pipeline, laziness and short-circuiting, single use, encounter order, debugging, and how to turn common loops into pipelines."
tags: [java, streams, stream-api, functional-programming, laziness, pipelines, declarative-programming]
series: "Java"
series_order: 35
teaches: [stream-sources, intermediate-vs-terminal-ops, laziness-and-short-circuiting, stream-debugging-with-peek, external-vs-internal-iteration, streams-are-not-collections, one-shot-streams, encounter-order, loop-to-stream-conversions]
mentions: [imperative-vs-declarative, map-filter-flatmap, stateless-vs-stateful-operations, non-interference-and-statelessness, reduce, stream-tolist-vs-collectors-tolist, collectors-groupingby, optional, primitive-streams, parallel-streams-forkjoin, stream-iterate-generate-builder, map-entry-comparators, records, text-blocks, stream-gather]
prerequisites: [lambda-expressions, method-references, functional-interface, comparable-and-comparator]
merged_from: [do-you-know-java-streams]
---

A loop says how to walk through a collection: start at the beginning, fetch the next element, test it, put it somewhere, stop at the end. A stream says what should happen to the elements and leaves the walking to the library. The Streams API arrived in Java 8 (JEP 107), and it is where most Java programmers first use functional programming every day. It is also where many misunderstandings begin, because a stream looks like a collection and behaves quite differently.

This chapter builds the idea from the operations you will use most: how a pipeline is put together, when it actually runs, why it runs only once, in what order the elements arrive, and how to read and debug stream code. It ends with five loops turned into pipelines and a small log-file analysis. The chapters after this one go through every operation in detail.

**Prerequisites:** [lambdas](/introduction-to-functional-programming-in-java) and [method references](/java-method-references), since every stream operation takes a function; [functional comparators](/comparators-the-functional-way) for sorting; and [the collections framework](/collections-in-java), where most streams start.

## External and internal iteration {#internal-iteration}

Suppose you want the squares of the even numbers in a list. The classic loop creates a result list, walks the input, tests each number and adds the square of every even one. The stream version states the same steps as a chain of calls. Here are both in one program:

```java title="EvenSquares.java"
import java.util.ArrayList;
import java.util.List;

public class EvenSquares {
    public static void main(String[] args) {
        List<Integer> numbers = List.of(1, 2, 3, 4, 5, 6);

        // external iteration: the loop fetches every element itself
        List<Integer> loopResult = new ArrayList<>();
        for (int n : numbers) {
            if (n % 2 == 0) {
                loopResult.add(n * n);
            }
        }

        // internal iteration: the stream is told what to do with each element
        List<Integer> streamResult = numbers.stream()
                .filter(n -> n % 2 == 0)
                .map(n -> n * n)
                .toList();

        System.out.println(loopResult + " " + streamResult);
    }
}
```

Both lists print as `[4, 16, 36]`. The loop is **external iteration**: your code asks the list for each element (the enhanced `for` uses an `Iterator` behind the scenes) and decides what to do with it, so the loop owns the process. The stream is **internal iteration**: you give the library a description of the work, which is to keep the even numbers, square them and collect them into a list, and the library performs the iteration.

The difference looks cosmetic in a short example. It matters because whoever controls the iteration decides how it happens. When the library controls it, it can push each element through all the steps at once instead of making one pass per step, stop as soon as the answer is known, skip work whose result nobody uses, and split the work across threads. Your code states what is wanted, and the library decides how to compute it. This is the [declarative style](/introduction-to-functional-programming-in-java#imperative-declarative) applied to collections.

<details><summary>The same comparison with a hand-driven Iterator</summary>

Here the loop calls `hasNext` and `next` itself, and the stream adds up the lengths of the words longer than three letters with `mapToInt` and `sum`:

```java id="iter-external"
        // external iteration: your code drives the loop
        int total = 0;
        for (Iterator<String> it = words.iterator(); it.hasNext();) {
            String w = it.next();
            if (w.length() > 3) {
                total += w.length();
            }
        }
```

```java id="iter-internal"
        // internal iteration: the library drives, you say what to do
        int sum = words.stream()
                .filter(w -> w.length() > 3)
                .mapToInt(String::length)
                .sum();
```

With the words map, filter, reduce and fold, both give 16:

```text id="iter-out" output-of="iteration"
16 16
```

</details>

## The anatomy of a pipeline {#anatomy}

Every stream computation, however long, has the same three parts.

- A **source** produces the elements: a collection, an array, a generator, a file.
- Zero or more **intermediate operations** turn the stream into another stream. `filter`, `map` and `sorted` are examples. Each returns a new `Stream`, which is why the calls can be chained.
- Exactly one **terminal operation** produces a result or a side effect: a list, a count, a sum, or an action per element with `forEach`. After it, the stream is finished.

```java id="anatomy-pipeline"
        List<String> result = languages.stream()    // 1. source
                .filter(s -> s.length() > 4)        // 2. intermediate
                .map(String::toUpperCase)           //    operations
                .sorted()
                .toList();                          // 3. terminal
```

The list `languages` holds Java, Kotlin, Scala, Clojure and Groovy. The filter keeps the four names longer than four letters, `map` turns them into upper case, `sorted` puts them in alphabetical order, and `toList` collects them into `[CLOJURE, GROOVY, KOTLIN, SCALA]`. `Stream.toList()` arrived in Java 16 and returns a list that cannot be modified.

![Five boxes stacked from top to bottom and joined by arrows. The first box is the source, languages.stream(), carrying Java Kotlin Scala Clojure Groovy. Then filter(s -> s.length() > 4) leaves Kotlin Scala Clojure Groovy, map(String::toUpperCase) gives KOTLIN SCALA CLOJURE GROOVY, and sorted() gives CLOJURE GROOVY KOTLIN SCALA. The last box is the terminal operation toList(). A bracket on the right marks the source, the three intermediate operations and the terminal operation, and a note at the bottom says that nothing runs until toList() asks for the result.](figures/pipeline.svg)

*Figure 1. The parts of a pipeline, with the elements that leave each stage.*

The terminal operation is the trigger. Intermediate operations only record what should be done. Until a terminal operation asks for a result, nothing is read from the source and no lambda runs. A quick way to tell the two kinds apart is the return type: an intermediate operation returns a `Stream`, and a terminal operation returns something else, such as a `List`, a `long`, an `Optional` or `void`.

A statement such as `list.stream().map(String::trim);` compiles and runs, and it does nothing at all. It builds the description of a pipeline, throws the description away, and leaves `list` unchanged.

<details><summary>A filter that never runs</summary>

The lambda in this filter would print a line for every element, but the program never calls a terminal operation:

```java id="anatomy-nothing"
        Stream<String> pending = languages.stream()
                .filter(s -> {
                    System.out.println("never printed");
                    return true;
                });
        // no terminal operation: nothing happens
```

The whole program prints the sorted list and then only the line it prints itself after building the pipeline:

```text id="anatomy-out" output-of="anatomy"
[CLOJURE, GROOVY, KOTLIN, SCALA]
pipeline built: true
```

</details>

<Quiz id="q1" />

## Streams are not collections {#not-collections}

Streams and collections both hold "some elements", so it is easy to think of a stream as a kind of collection. The comparison below shows why that picture misleads.

| Property | Collection | Stream |
|---|---|---|
| Storage | holds its elements | holds none; carries them from a source through the pipeline |
| Changing | a mutable one can be changed in place | never modifies its source; each operation makes a new stream |
| Evaluation | the elements exist before you use them | lazy; elements are computed when the terminal operation needs them |
| Size | finite | may be infinite, as long as something stops it |
| Traversal | as often as you like | once |

A stream over a list does not copy the list, and `list.stream().sorted()` does not sort `list`; it describes a sorted sequence of the same elements. Collections are for storing and accessing data, and streams are for computing with it. The two meet at the ends of most pipelines: a collection is the usual source, and a new collection is the usual result.

<Quiz id="q2" />

## Where streams come from {#sources}

The sources you will use most often are these.

- `collection.stream()` works for every list, set and queue.
- `Arrays.stream(array)` works for arrays of objects and of int, long and double values, and `Arrays.stream(array, from, to)` takes a range of indexes.
- `Stream.of(a, b, c)` takes explicit values, `Stream.empty()` gives no elements, and `Stream.ofNullable(x)` (Java 9) gives one element, or none when `x` is null.
- A map is not a collection, but its three views are: `keySet()`, `values()` and `entrySet()` each have a `stream()` method.
- `IntStream.range(0, n)` gives the numbers 0 to n − 1, the stream version of a counting loop. It belongs to `IntStream`, a stream of primitive `int` values; `Stream` itself has no `range` method.

<details><summary>Every source in one program</summary>

```java id="sources"
        List<String> list = List.of("a", "b", "c");
        Stream<String> fromCollection = list.stream();

        String[] array = {"x", "y", "z"};
        Stream<String> fromArray = Arrays.stream(array);
        Stream<String> partOfArray = Arrays.stream(array, 1, 3);

        Stream<String> fromValues = Stream.of("p", "q");
        Stream<String> nothing = Stream.empty();
        Stream<String> maybe = Stream.ofNullable(System.getenv("NOPE"));

        IntStream indexes = IntStream.range(0, 3);        // 0, 1, 2

        Map<String, Integer> ages = new TreeMap<>(
                Map.of("Ada", 36, "Alan", 41));
        Stream<Map.Entry<String, Integer>> entries =
                ages.entrySet().stream();
```

The program then collects each stream into a list and prints it. The environment variable `NOPE` is not set, so `maybe` is empty:

```text id="sources-out" output-of="sources"
[a, b, c] [x, y, z] [y, z] [p, q] [] []
[0, 1, 2] [Ada=36, Alan=41]
```

</details>

For an array of objects, `Stream.of(array)` and `Arrays.stream(array)` give the same stream, because `Stream.of` takes a variable number of arguments and an array passed there becomes its elements. For an array of primitives they differ, and this is a classic trap. An `int[]` is not an array of objects, so `Stream.of(marks)` receives a single argument, the array itself, and produces a stream with one element of type `int[]`. `Arrays.stream(marks)` produces an `IntStream` of the numbers in the array.

<details><summary>Stream.of and Arrays.stream on two arrays</summary>

```java title="ArraySources.java"
import java.util.Arrays;
import java.util.stream.Stream;

public class ArraySources {
    public static void main(String[] args) {
        String[] names = {"Asha", "Bilal", "Chen"};
        int[] marks = {70, 85, 90};

        long a = Stream.of(names).count();      // varargs: the array's elements
        long b = Arrays.stream(names).count();  // the same three names
        long c = Stream.of(marks).count();      // one element: the int[] itself
        int d = Arrays.stream(marks).sum();     // an IntStream of three ints

        System.out.println(a + " " + b + " " + c + " " + d);
    }
}
```

```text output-of="ArraySources"
3 3 1 245
```

</details>

The counts are 3 for both string streams and 1 for `Stream.of(marks)`, while `Arrays.stream(marks)` adds the three marks to 245.

Streams can also be generated. `Stream.iterate(seed, next)` applies a function again and again, and `Stream.generate(supplier)` calls a supplier for each element. Both are infinite, so they need `limit` or a short-circuiting operation to stop. For random numbers, create one generator and ask it for a stream, as in `random.ints(5, 0, 100)`; a lambda that calls `new Random()` for every element builds a new generator each time. Many more sources exist across the JDK, from the lines of a file to the matches of a regular expression, and [Streams everywhere](/streams-everywhere) tours them.

## Laziness: one element at a time {#laziness}

How does a pipeline actually run? You might expect it to work like a series of loops: filter every element, then map every survivor, then collect. Printing from inside the lambdas shows what really happens. The second pipeline uses `peek`, which runs an action on each element as it passes and leaves the stream unchanged:

```java id="laziness"
        List<String> result = List.of("one", "two", "three", "four")
                .stream()
                .filter(s -> {
                    System.out.println("filter " + s);
                    return s.length() > 3;
                })
                .map(s -> {
                    System.out.println("map    " + s);
                    return s.toUpperCase();
                })
                .toList();
        System.out.println(result);

        String first = List.of("one", "two", "three", "four")
                .stream()
                .peek(s -> System.out.println("looked at " + s))
                .filter(s -> s.startsWith("t"))
                .findFirst()
                .orElse("none");
        System.out.println(first);
```

```text id="laziness-out" output-of="laziness"
filter one
filter two
filter three
map    three
filter four
map    four
[THREE, FOUR]
looked at one
looked at two
two
```

The stream takes one element and pushes it through the whole pipeline before it touches the next: `three` is filtered and then mapped before `four` is even looked at. This is **vertical** execution, as opposed to the **horizontal**, stage-by-stage execution of separate loops. Figure 2 numbers the calls both ways. Vertical execution means that no intermediate lists are built, however many operations the pipeline has.

![Two grids with rows one, two, three, four and columns filter and map; each cell holds the position of that call in time, and a dash where map is never called. Left, separate loops: filter is called 1, 2, 3, 4 for the four words, then map 5 for three and 6 for four. Right, one stream: filter 1 for one, 2 for two, 3 for three, map 4 for three, filter 5 for four, map 6 for four. One and two fail the filter, so map is never called for them in either grid.](figures/vertical.svg)

*Figure 2. The same six calls in two orders. Separate loops finish one stage before the next starts; a stream finishes one element before the next starts.*

Vertical execution also lets a stream stop early. A **short-circuiting** operation can produce its result without seeing every element. `findFirst` needs only one element, so the stream stops pulling as soon as one element gets through the filter. The `peek` lines show that only `one` and `two` were read; `three` and `four` were never touched. Short-circuiting is what makes infinite streams usable: `Stream.iterate(1, x -> x * 2).limit(8)` stops after eight elements.

![Four elements, one, two, three and four, wait in the source. A peek stage marks one and two as looked at; three and four are drawn dashed because they are never read. The filter s.startsWith("t") drops one and lets two through. findFirst receives two and stops the stream, so the result is two.](figures/shortcircuit.svg)

*Figure 3. findFirst stops the stream after the first element that reaches it.*

Two consequences matter in practice. First, printing from inside `filter` or `map` while you debug does not change how the stream is evaluated. The trace shows exactly the order that laziness produces, which is why it is useful. Second, some operations cannot work one element at a time. `sorted` cannot emit the smallest element before it has seen all of them, so it collects the whole stream at that point and only then passes elements on. Operations like `sorted` and `distinct` that must remember earlier elements are called stateful, and [intermediate operations](/stream-intermediate-operations#stateful-cost) shows what they cost. In front of a `sorted`, even a `findFirst` has to wait until every element has been read.

<Quiz id="q3" />

<Quiz id="q4" />

## One stream, one traversal {#one-shot}

A stream can be traversed only once. After a terminal operation, every further operation on the same stream object fails:

```java id="oneshot-reuse"
        Stream<String> words = Stream.of("map", "filter", "reduce");
        System.out.println(words.count());
        try {
            words.count();                       // a second terminal op
        } catch (IllegalStateException e) {
            System.out.println(e.getMessage());
        }
```

The first `count` prints 3. The second throws an `IllegalStateException` with the message "stream has already been operated upon or closed". The same exception comes from an intermediate operation on a used stream, and from an attempt to build two pipelines on one stream object: once `words.map(...)` has been called, `words.filter(...)` fails too. A stream cannot be split into two branches.

The rule has a reason. Some sources cannot be read twice, such as a network connection or the lines of a large file that is not kept in memory. A stream therefore promises nothing about reading its source again, and it forbids a second traversal outright. If you need the same pipeline twice, keep the source and create a new stream each time. A `Supplier<Stream<String>>` makes that explicit: each call to `get` gives a fresh stream.

<details><summary>A supplier of fresh streams</summary>

```java id="oneshot-supplier"
        List<String> source = List.of("map", "filter", "reduce");
        Supplier<Stream<String>> fresh = source::stream;
        System.out.println(fresh.get().count() + " "
                + fresh.get().filter(s -> s.length() > 3).count());
```

The program prints the first count, the exception's message, and then the two counts from the supplier's streams:

```text id="oneshot-out" output-of="oneshot"
3
stream has already been operated upon or closed
3 2
```

</details>

> [!WARNING]
> Because a stream is used up by its terminal operation, a field of type `Stream` is almost always a bug, and so is a variable that holds a stream for later. Store collections, or suppliers of streams, and create each stream where it is consumed. Returning a `Stream` from a method is fine when the caller is expected to build a pipeline on it straight away.

<details><summary>Streams at the jshell prompt</summary>

jshell is a quick place to check what a stream does. The third line reuses the stream `s` and fails; the last line takes eight elements from an infinite stream:

```text id="jsh-first" output-of="first-jsh"
jshell> var s = Stream.of(3, 1, 2)
s ==> java.util.stream.ReferencePipeline$Head@...

jshell> s.map(x -> x * 10).toList()
$1 ==> [30, 10, 20]

jshell> s.toList()
|  Exception java.lang.IllegalStateException: stream has already been operated upon or closed

jshell> Stream.of(3, 1, 2).sorted().toList()
$3 ==> [1, 2, 3]

jshell> Stream.iterate(1, x -> x * 2).limit(8).toList()
$4 ==> [1, 2, 4, 8, 16, 32, 64, 128]
```

</details>

<Quiz id="q5" />

## Encounter order {#encounter-order}

A stream has an **encounter order** if its source has one. A `List` does: elements come in index order. A `TreeSet` does: elements come sorted. A `HashSet` does not: its iteration order depends on the hash codes and the size of its table, and the specification leaves it open. Operations that depend on position, such as `limit`, `skip` and `findFirst`, respect the encounter order when there is one. Here `numbers` is `List.of(5, 3, 9, 1, 7)`:

```java id="order"
        Set<Integer> hashed = new HashSet<>(numbers);   // no order
        Set<Integer> sorted = new TreeSet<>(numbers);   // sorted

        System.out.println(numbers.stream().limit(3).toList());
        System.out.println(sorted.stream().limit(3).toList());
        System.out.println(
                hashed.stream().sorted().limit(3).toList());
```

<details><summary>The output</summary>

The program prints:

```text id="order-out" output-of="order"
[5, 3, 9]
[1, 3, 5]
[1, 3, 5]
```

</details>

From the list, the first three elements are 5, 3 and 9, in index order. From the `TreeSet` they are 1, 3 and 5, the three smallest. The `HashSet` has no order of its own, so "the first three" means nothing until `sorted` imposes one, and then the result is again 1, 3 and 5.

Other unordered sources are the views of a `HashMap` and the immutable sets and maps made by `Set.of` and `Map.of`, whose iteration order can change from one run of the JVM to the next. Most intermediate operations keep the order they receive: `filter` and `map` preserve it, and `sorted` replaces it with a new one. In a parallel stream, keeping the order costs time, which is why `findAny` exists next to `findFirst`; [parallel streams](/parallel-streams#ordering) explains the trade.

<Quiz id="q6" />

## A first real pipeline: counting words {#word-count}

Here is a complete task: find the five most frequent words in a text, ignoring case and punctuation, with ties broken alphabetically. The text is the opening of *A Tale of Two Cities*, held in a [text block](/arrays-strings-and-stringbuilder-in-java#text-blocks), the string literal over several lines between triple quotes that Java 15 made standard.

```java id="wordcount"
        var top = Arrays.stream(TEXT.split("[^A-Za-z]+"))
                .filter(w -> !w.isEmpty())
                .map(w -> w.toLowerCase(Locale.ROOT))
                .collect(groupingBy(w -> w, counting()))
                .entrySet().stream()
                .sorted(Map.Entry.<String, Long>comparingByValue()
                        .reversed()
                        .thenComparing(Map.Entry.comparingByKey()))
                .limit(5)
                .map(e -> e.getKey() + " " + e.getValue())
                .toList();
```

Read it from top to bottom as a description.

- Split the text at every run of characters that are not letters. A text that began with punctuation would leave an empty first word, which the filter drops.
- Convert each word to lower case. `Locale.ROOT` makes the result independent of the machine's language settings.
- Group equal words and count each group, which gives a `Map<String, Long>` from word to count. [Collectors in depth](/collectors-in-depth#grouping) explains `groupingBy` and `counting`.
- Stream over the entries of that map, sort them by count with the largest first, and break ties by the word, using the [Map.Entry comparators](/comparators-the-functional-way#entries).
- Keep five entries and format each as the word and its count.

The words it, of, the and was each appear 6 times, so they fill the first four places in alphabetical order. Three words appear 2 times, age, epoch and times, and age takes the fifth place because it comes first alphabetically.

<details><summary>Full program and its output</summary>

```java id="wordcount-full"
package vf.ch10;

import static java.util.stream.Collectors.counting;
import static java.util.stream.Collectors.groupingBy;

import java.util.Arrays;
import java.util.Locale;
import java.util.Map;

public class WordCount {

    static final String TEXT = """
            It was the best of times, it was the worst of times,
            it was the age of wisdom, it was the age of foolishness,
            it was the epoch of belief, it was the epoch of incredulity
            """;

    public static void main(String[] args) {
        var top = Arrays.stream(TEXT.split("[^A-Za-z]+"))
                .filter(w -> !w.isEmpty())
                .map(w -> w.toLowerCase(Locale.ROOT))
                .collect(groupingBy(w -> w, counting()))
                .entrySet().stream()
                .sorted(Map.Entry.<String, Long>comparingByValue()
                        .reversed()
                        .thenComparing(Map.Entry.comparingByKey()))
                .limit(5)
                .map(e -> e.getKey() + " " + e.getValue())
                .toList();
        top.forEach(System.out::println);
    }
}
```

```text id="wordcount-out" output-of="wordcount"
it 6
of 6
the 6
was 6
age 2
```

</details>

The task needs two pipelines joined in the middle. `collect` ends the first one and produces a map, and `entrySet().stream()` starts a second one over that map. The break is unavoidable: no count is final until every word has been seen. An imperative version needs a map, a loop to fill it, a list of entries, a sort with a comparator and a second loop, and it is several times as long.

## Formatting and debugging stream code {#debugging}

Stream code is easy to read when it is laid out consistently. Three conventions help.

- Put one operation on each line, with the dots aligned under each other. The pipeline then reads like a list of steps.
- Keep lambdas short, or use method references. When a step needs more than a line or two, move it into a method with a good name.
- Give the result a name. Assign it to a well-named variable or return it, and do not chain further logic onto the result of a long pipeline in the same expression.

A pipeline of more than eight or ten steps is usually doing two jobs, and it can often be split into two methods that each return a meaningful intermediate result.

Stream code has no loop variable to inspect and no loop body to step through, so it feels harder to debug at first. Three techniques cover most needs. The first is `peek`, which exists for this purpose:

```java id="debug-peek"
        int total = lines.stream()
                .map(String::strip)
                .peek(s -> System.out.println("stripped: " + s))
                .map(s -> s.split(" ")[1])
                .filter(s -> s.chars().allMatch(Character::isDigit))
                .peek(s -> System.out.println("numeric:  " + s))
                .mapToInt(Integer::parseInt)
                .sum();
```

<details><summary>The input and the output</summary>

The input lines are `"  apples 3"`, `"pears x"` and `" plums 5 "`. The program prints the trace, the total, and then the list from the named-pieces version below:

```text id="debug-out" output-of="debugging"
stripped: apples 3
numeric:  3
stripped: pears x
stripped: plums 5
numeric:  5
8
[3, 5]
```

</details>

Because of vertical execution, the trace interleaves the stages. The line for `pears x` is stripped and then silently dropped by the filter, which you can see because no `numeric:` line follows it. The total of the two counts that pass is 8. Use `peek` only for debugging and never for work the program depends on: a stream may skip elements, or skip the whole pipeline when it can compute the result without them. Since Java 9, `count()` [skips the pipeline](/stream-terminal-operations#count) when it can read the size from the source, as with a list and no `filter`, so a `peek` before it prints nothing. [Intermediate operations](/stream-intermediate-operations#peek) has the full story.

The second technique is to break a pipeline into named pieces. A named `Stream` holds nothing yet, so end a piece with `toList()` to get a list you can inspect in a debugger. The third is your IDE: IntelliJ IDEA has a stream debugger that shows the elements at every stage of a pipeline at a breakpoint, and every IDE lets you set breakpoints inside lambda bodies.

<details><summary>The pipeline broken into named pieces</summary>

```java id="debug-named"
        Stream<String> stripped = lines.stream().map(String::strip);
        Stream<String> counts = stripped.map(s -> s.split(" ")[1]);
        List<String> numeric = counts
                .filter(s -> s.chars().allMatch(Character::isDigit))
                .toList();                      // inspect this list
```

</details>

Printing for debugging is harmless. What does not belong in a pipeline is a side effect that the result depends on, such as a lambda that appends to a `StringBuilder` declared outside the stream. In the program below, the first version works, with a trailing space, but its result depends on the order in which `forEach` calls the lambda, and that order is unspecified for a parallel stream; worse, a `StringBuilder` is not safe to use from several threads at once. The second version lets `Collectors.joining` build the string. It has no shared state and no trailing separator, and it gives the same result in a parallel stream, as the third line of output shows. Functions passed to a stream should not modify state outside it, and they must never modify the stream's own source; [intermediate operations](/stream-intermediate-operations#non-interference) states these rules precisely.

<details><summary>Appending to a shared builder, and joining instead</summary>

```java title="JoinNotAppend.java"
import java.util.List;
import java.util.stream.Collectors;

public class JoinNotAppend {
    public static void main(String[] args) {
        List<Integer> numbers = List.of(1, 2, 3, 4, 5);

        // a side effect: every element changes a builder outside the stream
        StringBuilder shared = new StringBuilder();
        numbers.stream().forEach(n -> shared.append(n).append(' '));
        System.out.println("[" + shared + "]");

        // no shared state: the stream builds the result itself
        String joined = numbers.stream()
                .map(String::valueOf)
                .collect(Collectors.joining(" "));
        System.out.println("[" + joined + "]");

        String parallel = numbers.parallelStream()
                .map(String::valueOf)
                .collect(Collectors.joining(" "));
        System.out.println("[" + parallel + "]");
    }
}
```

```text output-of="JoinNotAppend"
[1 2 3 4 5 ]
[1 2 3 4 5]
[1 2 3 4 5]
```

</details>

## A short tour of the rest of the API {#tour}

This chapter uses only a few operations. Each group below has a chapter of its own; here is what each one is for.

**Intermediate operations.** Besides `filter`, `map` and `sorted` there are `distinct`, `limit`, `skip`, `takeWhile`, `dropWhile`, `peek` and `flatMap`. `map` turns each element into exactly one new element, while `flatMap` turns each element into a stream of elements and joins those streams into one. That makes `flatMap` the replacement for a loop nested inside a loop. With three students' scores as a list of lists, `flatMap(List::stream)` gives one stream of all the scores, and a filter then finds those above 80. On the same data, `map(List::size)` gives one number per student. [Intermediate operations](/stream-intermediate-operations#flatmap) covers them all.

<details><summary>Nested loops and flatMap on student scores</summary>

```java title="ScoresFlatMap.java"
import java.util.ArrayList;
import java.util.List;

public class ScoresFlatMap {
    public static void main(String[] args) {
        List<List<Integer>> scores = List.of(
                List.of(55, 78, 89),
                List.of(68, 74, 85),
                List.of(91, 88, 76));
        int threshold = 80;

        List<Integer> loopHigh = new ArrayList<>();
        for (List<Integer> student : scores) {
            for (int score : student) {
                if (score > threshold) {
                    loopHigh.add(score);
                }
            }
        }

        List<Integer> streamHigh = scores.stream()
                .flatMap(List::stream)
                .filter(score -> score > threshold)
                .toList();
        System.out.println(loopHigh + " " + streamHigh);

        List<Integer> sizes = scores.stream().map(List::size).toList();
        long flat = scores.stream().flatMap(List::stream).count();
        System.out.println("map: " + sizes + ", flatMap: " + flat + " scores");
    }
}
```

```text output-of="ScoresFlatMap"
[89, 85, 91, 88] [89, 85, 91, 88]
map: [3, 3, 3], flatMap: 9 scores
```

</details>

**Terminal operations.** `forEach`, `count`, `toList`, `collect`, `reduce`, `findFirst`, `findAny`, `anyMatch`, `allMatch`, `noneMatch`, `min` and `max` all end a pipeline. `reduce` folds the elements together with an operator; `reduce(0, Integer::sum)` adds them up. It is the wrong tool for an average, which needs a sum and a count at the same time; `IntStream.average()` or the `averagingInt` collector computes one directly. `toList()` returns an unmodifiable list, while the older `collect(Collectors.toList())` [makes no promise](/stream-terminal-operations#tolist) about whether its list can be modified. [Terminal operations](/stream-terminal-operations) covers them.

**Collectors.** `collect` takes a recipe that builds a result: a list, a set, a map, a string, or a grouping. The program below drops failed payments, groups the rest by category and adds up the amounts in each group, giving Clothing 500 and Food 550 rupees. Each payment is a record (Java 16), a short way to write a class that only carries values; the compiler generates the constructor, one accessor per component and `toString`. [Records](/java-records) covers them. The program asks for a `TreeMap` so that the categories print in alphabetical order. [Collectors in depth](/collectors-in-depth) covers the rest.

**Optional.** `findFirst` may find nothing, so it returns an `Optional`, a box that holds one value or none. `ifPresentOrElse` (Java 9) takes one action for a present value and another for an empty box, so the caller handles both cases without a null check. The same program uses it twice, once with a match and once without. [Optional done right](/optional-done-right) covers `Optional` fully.

<details><summary>Payments grouped by category, and two searches</summary>

```java title="CategoryTotals.java"
import java.util.List;
import java.util.Map;
import java.util.TreeMap;
import java.util.stream.Collectors;

public class CategoryTotals {
    record Payment(String category, int rupees, boolean succeeded) {}

    public static void main(String[] args) {
        List<Payment> payments = List.of(
                new Payment("Food", 250, true),
                new Payment("Electronics", 2000, false),
                new Payment("Food", 300, true),
                new Payment("Clothing", 500, true),
                new Payment("Food", 100, false));

        Map<String, Integer> totals = payments.stream()
                .filter(Payment::succeeded)
                .collect(Collectors.groupingBy(Payment::category, TreeMap::new,
                        Collectors.summingInt(Payment::rupees)));
        System.out.println(totals);

        payments.stream()
                .filter(p -> !p.succeeded())
                .findFirst()
                .ifPresentOrElse(p -> System.out.println("first failure: " + p),
                        () -> System.out.println("no failures"));
        payments.stream()
                .filter(p -> p.succeeded() && p.rupees() > 1000)
                .findFirst()
                .ifPresentOrElse(p -> System.out.println("large: " + p),
                        () -> System.out.println("no large successful payment"));
    }
}
```

```text output-of="CategoryTotals"
{Clothing=500, Food=550}
first failure: Payment[category=Electronics, rupees=2000, succeeded=false]
no large successful payment
```

</details>

**Primitive streams.** `IntStream`, `LongStream` and `DoubleStream` carry primitive values without boxing them and add `sum` and `average`; `IntStream` and `LongStream` also have `range`. `mapToInt` crosses from a `Stream` to an `IntStream`, and `boxed` crosses back. [Primitive streams](/primitive-streams) covers them.

**Parallel streams.** Calling `parallelStream()` instead of `stream()`, or adding `.parallel()`, runs the same pipeline on several threads of the common fork-join pool. Without shared state, and with associative functions and ordered operations (not `findAny` or `forEach`), the result is the same, as the joining example showed. It is [faster only when](/parallel-streams#nq-model) there is a lot of data, the work per element is expensive enough, and the source splits well; an `ArrayList` or an array splits well and a `LinkedList` badly. On a small list a parallel stream is usually slower. A single run timed with `System.currentTimeMillis` cannot settle the question, because the first run also pays for class loading and JIT compilation. [Parallel streams](/parallel-streams) measures it properly.

## Five loops turned into streams {#conversions}

Most stream code you write at first replaces a loop you would otherwise have written. The conversions follow a few patterns, and once you recognize them you can read a pipeline as a loop and write a loop as a pipeline. All five examples work on the same five orders, each with an id, a customer, an amount in cents and a paid flag:

| id | customer | cents | paid |
|---|---|---|---|
| o1 | ada | 1250 | yes |
| o2 | alan | 900 | no |
| o3 | ada | 4000 | yes |
| o4 | grace | 300 | yes |
| o5 | alan | 2100 | yes |

The program declares each order as a record, `record Order(...)` with those four components, like `Payment` above.

### Accumulate: a sum over a condition {#accumulate}

The most common loop declares an accumulator, walks the list, tests a condition and adds to the accumulator. Each part becomes one step. The `if` becomes `filter`, reading the field becomes `mapToInt`, and `+=` becomes `sum`, which already knows the starting value and the operator. There is no variable to initialize wrongly and no `return` to forget. For the orders above, both versions give 7650 cents, the four paid amounts added up.

<details><summary>The loop and the pipeline</summary>

```java id="c1-loop"
    static int paidTotalLoop(List<Order> orders) {
        int total = 0;
        for (Order o : orders) {
            if (o.paid()) {
                total += o.cents();
            }
        }
        return total;
    }
```

```java id="c1-stream"
    static int paidTotal(List<Order> orders) {
        return orders.stream()
                .filter(Order::paid)
                .mapToInt(Order::cents)
                .sum();
    }
```

</details>

### Index: a map from a key {#index}

Filling a map in a loop becomes a collector. `Collectors.toMap` takes one function for the key and one for the value, and [`Function.identity()`](/composing-functions#andthen-compose) is the function that returns its argument, here the order itself. The two versions differ in one important way. When two orders share an id, the loop silently keeps the last one, because `put` replaces the old value, while `toMap` throws an `IllegalStateException` for the duplicate key. The stream version is stricter, which is usually what you want from an index. [Collectors in depth](/collectors-in-depth#tomap) shows how to pass a merge function when duplicates are expected.

<details><summary>The loop and the pipeline</summary>

```java id="c2-loop"
    static Map<String, Order> byIdLoop(List<Order> orders) {
        Map<String, Order> index = new HashMap<>();
        for (Order o : orders) {
            index.put(o.id(), o);
        }
        return index;
    }
```

```java id="c2-stream"
    static Map<String, Order> byId(List<Order> orders) {
        return orders.stream()
                .collect(Collectors.toMap(Order::id,
                                          Function.identity()));
    }
```

</details>

<Quiz id="q7" />

### Search: the first match {#search}

A loop that returns from the middle becomes `filter` followed by `findFirst`. The loop needs a value that means "not found", and `null` is the traditional and dangerous choice, since a caller who forgets to check gets a `NullPointerException` later. The stream returns an `Optional`, whose type tells the caller to handle the empty case. The stream version stops at the first match exactly as the loop does, thanks to vertical execution: orders after the match are never examined. Looking for the first unpaid order above 500 cents, both find o2.

<details><summary>The loop and the pipeline</summary>

```java id="c3-loop"
    static Order firstLargeUnpaidLoop(List<Order> orders) {
        for (Order o : orders) {
            if (!o.paid() && o.cents() > 500) {
                return o;
            }
        }
        return null;                         // the caller must check
    }
```

```java id="c3-stream"
    static Optional<Order> firstLargeUnpaid(List<Order> orders) {
        return orders.stream()
                .filter(o -> !o.paid() && o.cents() > 500)
                .findFirst();
    }
```

</details>

### Nest: a loop inside a loop {#nest}

Two nested loops that produce one result per inner iteration become `flatMap`: each outer element maps to a stream of results, and `flatMap` joins them. Generating every unordered pair of names is a typical case, where the inner loop starts after the outer index. For ada, alan and grace both versions give ada+alan, ada+grace and alan+grace. This is the one conversion here where the stream is not clearly better. The indexes are still there, hidden in a range and a `subList`, and a reader has to work harder to see the triangle of pairs.

<details><summary>The loop and the pipeline</summary>

```java id="c4-loop"
    static List<String> pairsLoop(List<String> names) {
        List<String> pairs = new ArrayList<>();
        for (int i = 0; i < names.size(); i++) {
            for (int j = i + 1; j < names.size(); j++) {
                pairs.add(names.get(i) + "+" + names.get(j));
            }
        }
        return pairs;
    }
```

```java id="c4-stream"
    static List<String> pairs(List<String> names) {
        return IntStream.range(0, names.size())
                .boxed()
                .flatMap(i -> names.subList(i + 1, names.size())
                        .stream()
                        .map(other -> names.get(i) + "+" + other))
                .toList();
    }
```

</details>

### When the loop stays {#loop-stays}

The last example finds the order after which a running total first exceeds a limit. With a limit of 5000 cents, the total is 1250 after o1, 2150 after o2 and 6150 after o3, so the answer is o3. The loop is short and obvious. A stream version needs the running total, which is state carried from one element to the next, and streams have no natural place for it. A lambda [cannot assign to a local variable](/packages-nested-classes-and-access-control-in-java#capture) of the enclosing method, and smuggling the total into a one-element array makes the pipeline wrong the moment it runs in parallel. Java 24's [gatherers](/stream-gatherers#fold-scan) give such state a proper home with `Gatherers.scan`, but even then the loop is easier to read.

<details><summary>The loop that stays, and the output of all five</summary>

```java id="c5-loop"
    /** The order after which the running total passes a limit. */
    static Optional<String> overLimitAfter(List<Order> orders,
                                           int limit) {
        int running = 0;
        for (Order o : orders) {
            running += o.cents();
            if (running > limit) {
                return Optional.of(o.id());
            }
        }
        return Optional.empty();
    }
```

Each line prints the loop's result next to the stream's, or whether the two agree:

```text id="conversions-out" output-of="conversions"
1. 7650 7650
2. true
3. o2 o2
4. [ada+alan, ada+grace, alan+grace] true
5. o3
```

</details>

> [!TIP]
> Prefer a stream when the loop filters, maps, accumulates, builds an index, searches or flattens. Keep the loop when its body carries state from one iteration to the next, when it must stop on a condition that depends on that state, when it throws checked exceptions, or when it updates several results at once. If a pipeline works only because a lambda updates a mutable holder, the loop was the better choice.

<Quiz id="q8" />

## Case study: a log file {#log-analysis}

The last example puts most of the chapter to work: an application log, one line of which is damaged, and four questions about it. The log is a text block so that the program stands alone; in real code the lines would come from `Files.lines`, opened in a try-with-resources block because that stream keeps the file open. Each line has a timestamp, a level, a component in brackets and a message, and one line was cut off by a crash.

The first step turns lines into values. A record `Entry` holds the time, level, component and message, and a parser returns an `Optional<Entry>`: a present entry for a good line, and an empty one for a line that does not match the expected format. Loading is then a three-step pipeline. `Optional::stream` (Java 9) turns a present `Optional` into a stream of one element and an empty one into an empty stream, so `flatMap(Optional::stream)` keeps the good entries and drops the rest in one step.

<details><summary>The log, the parser and the loader</summary>

```java id="log-data"
    static final String LOG = """
            2026-03-04T09:14:58 INFO  [web] Request GET /accounts
            2026-03-04T09:15:02 ERROR [db] Connection refused
            2026-03-04T09:15:03 WARN  [db] Retrying in 1s
            2026-03-04T09:15:04 ERROR [db] Connection refused
            this line was cut off by a crash
            2026-03-04T09:47:30 INFO  [web] Request GET /reports
            2026-03-04T10:02:11 ERROR [web] Timeout calling rates API
            2026-03-04T10:02:12 INFO  [web] Request GET /accounts
            2026-03-04T10:30:00 ERROR [db] Connection refused
            2026-03-04T11:05:45 WARN  [web] Slow response: 2300 ms
            2026-03-04T11:06:01 ERROR [web] Timeout calling rates API
            """;
```

```java id="log-parse"
    record Entry(LocalDateTime time, String level, String component,
                 String message) {}

    static final Pattern LINE = Pattern.compile(
            "(\\S+) (\\w+)\\s+\\[(\\w+)] (.*)");

    static Optional<Entry> parse(String line) {
        Matcher m = LINE.matcher(line);
        if (!m.matches()) {
            return Optional.empty();              // skip bad lines
        }
        return Optional.of(new Entry(LocalDateTime.parse(m.group(1)),
                m.group(2), m.group(3), m.group(4)));
    }
```

```java id="log-load"
        List<Entry> entries = LOG.lines()
                .map(LogAnalysis::parse)
                .flatMap(Optional::stream)
                .toList();
        long skipped = LOG.lines().count() - entries.size();
```

</details>

`LOG.lines()` is called twice in the loader. A stream can be traversed only once, so counting the lines needs a new stream from the same source; the source, a string, can be read as often as you like.

With the entries in a list, each question is one pipeline. How many entries are there per level? Group by level and count, with a `TreeMap` so that the levels print in order. When do the errors happen? Filter the errors first, then group them by hour. Which errors are the most frequent? That is the word-count pattern again, applied to messages instead of words. What was the first error after ten o'clock? That is a search, which stops at the first match and formats it, or reports that there was none.

<details><summary>The four queries and the output</summary>

```java id="log-levels"
        Map<String, Long> byLevel = entries.stream()
                .collect(groupingBy(Entry::level, TreeMap::new,
                                    counting()));
```

```java id="log-hours"
        Map<Integer, Long> errorsPerHour = entries.stream()
                .filter(e -> e.level().equals("ERROR"))
                .collect(groupingBy(e -> e.time().getHour(),
                                    TreeMap::new, counting()));
```

```java id="log-top"
        List<String> topErrors = entries.stream()
                .filter(e -> e.level().equals("ERROR"))
                .collect(groupingBy(Entry::message, counting()))
                .entrySet().stream()
                .sorted(Map.Entry.<String, Long>comparingByValue()
                        .reversed()
                        .thenComparing(Map.Entry.comparingByKey()))
                .limit(2)
                .map(e -> e.getValue() + "x " + e.getKey())
                .toList();
```

```java id="log-first"
        String firstAfterTen = entries.stream()
                .filter(e -> e.time().getHour() >= 10)
                .filter(e -> e.level().equals("ERROR"))
                .findFirst()
                .map(e -> e.time().toLocalTime() + " " + e.message())
                .orElse("none");
```

```text id="log-out" output-of="loganalysis"
10 entries, 1 skipped
by level:  {ERROR=5, INFO=3, WARN=2}
errors/h:  {9=2, 10=2, 11=1}
top error: 3x Connection refused
top error: 2x Timeout calling rates API
after 10:  10:02:11 Timeout calling rates API
```

</details>

Of the 11 lines, 10 parse and 1 is skipped. There are 5 errors, 2 of them in the nine o'clock hour, 2 at ten and 1 at eleven, and the connection failure accounts for 3 of them. The first error after ten o'clock is the rates timeout at 10:02:11.

Four questions take four pipelines, without a loop, an index or a temporary collection outside the grouping maps. Parsing is kept apart from querying: once the lines are records, the queries never look at strings again. Parse once at the edge of the program, then work with values; later chapters on records and data-oriented design build on that habit.

> [!WARNING]
> The loader skips malformed lines, and it also reports how many it skipped. The report matters as much as the skipping. A loader that silently drops what it cannot parse turns a corrupted file into reports that look plausible and are wrong. At the least, count the rejected lines and show the count; better, keep them with their line numbers so that someone can look at them.

The next chapter, [Build your own lazy sequence](/build-your-own-lazy-sequence), takes laziness apart by building it: a small list whose tail is computed only when someone asks for it, enough to hold an infinite sequence of primes, followed by the two ways a real pipeline can move its elements, pulled through iterators or pushed through sinks.
