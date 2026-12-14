---
title: "Writing Your Own Collectors"
slug: "custom-collectors"
date: "2026-12-14"
updated: "2026-12-14"
description: "A collector is four functions and a set of flags. This chapter opens the Collector interface, explains its characteristics, builds collectors with Collector.of (top n, one-pass statistics, a read-only multimap, totals per currency), tests the combiner, and writes collectors out of other collectors."
tags: [java, streams, collectors, collector-of, characteristics, property-based-testing, welford, parallel-streams]
series: "Java"
series_order: 40
teaches: [collector-interface, collector-characteristics, collector-of, testing-collectors, composing-collectors]
mentions: [mutable-reduction-collect, collector-adapters, collectingandthen, teeing, concurrent-collectors, joining-collector, downstream-collectors, records, binary-heap, priority-queue-adt, property-based-testing, laws-as-tests, monoids, immutable-and-unmodifiable-views, bigdecimal-for-money, gatherer-interface, parallel-streams-forkjoin]
prerequisites: [mutable-reduction-collect, collector-adapters, teeing, generic-methods, hashmap-linkedhashmap-treemap]
merged_from: []
---

The collectors in `java.util.stream.Collectors`, combined with their adapters, answer most questions that a stream can be asked. When none of them fits, you can write your own. A collector you write works everywhere a built-in one does: as the argument of `collect`, as the downstream of `groupingBy`, as one side of `teeing`, and on a parallel stream. This chapter opens the `Collector` interface, builds several collectors with it, and shows how to test one, including a bug that ordinary example tests do not find.

**Prerequisites:** [Collectors in depth](/collectors-in-depth) for the ready-made collectors and their adapters, and [terminal operations](/stream-terminal-operations#mutable) for the three-argument form of `collect`. Some examples use records, small immutable classes declared by their components; records arrived in Java 16, and [Records](/java-records) covers them.

## The Collector interface {#collector-interface}

A `Collector<T, A, R>` takes elements of type `T`, gathers them in a mutable container of type `A` (the accumulation), and produces a result of type `R`. It consists of four functions and a set of flags:

- `supplier()` returns a `Supplier<A>` that creates a new, empty container.
- `accumulator()` returns a `BiConsumer<A, T>` that adds one element to a container.
- `combiner()` returns a `BinaryOperator<A>` that merges two containers, for parallel streams.
- `finisher()` returns a `Function<A, R>` that turns the final container into the result.
- `characteristics()` returns a set of flags that allow the stream to skip or reorder work.

The first three are the three arguments of `collect(supplier, accumulator, combiner)`. A collector adds the finisher and the flags and packs everything into one object that can be named, stored and passed around. Each method returns a function: the stream calls `supplier()` once to obtain the supplier, and then calls the supplier as often as it needs a fresh container. The interface and the class `Collectors` both arrived in Java 8.

**How the stream calls the parts.** On a sequential stream, `collect` asks the supplier for one container, calls the accumulator once for each element in encounter order, and calls the finisher once at the end. The combiner is never called. On a parallel stream, the input is split into pieces. Each piece gets its own container from the supplier and fills it with the accumulator. The combiner then merges containers pairwise, with the container of the earlier piece always on the left, until one is left, and the finisher runs once on it. Figure 1 shows both runs for three words.

![Two panels, one above the other. Top, a sequential run: the supplier makes one empty builder, the accumulator adds map, filter and reduce in order, and the finisher turns the builder into the string map -> filter -> reduce. Bottom, a parallel run: the input is split into two pieces, map and filter in the first and reduce in the second; each piece fills its own builder, the combiner merges the left builder with the right one, and the finisher produces the same string.](figures/collector-flow.svg)

*Figure 1. The four functions of a joining collector on a sequential stream (top) and on a parallel stream split into two pieces (bottom). Only the parallel run calls the combiner.*

This has an uncomfortable consequence. A collector that is tested only on sequential streams can pass every test with a broken combiner, because the combiner never runs. The most common bugs in custom collectors hide there.

Here is a first draft of `Collectors.joining`, written as a class. The container is a `StringBuilder`. The accumulator writes the separator before every element except the first, and the combiner writes one separator between two non-empty halves:

```java id="draft-core"
public final class JoiningDraft
        implements Collector<String, StringBuilder, String> {
    @Override
    public BiConsumer<StringBuilder, String> accumulator() {
        return (sb, s) -> {                          // add one element
            if (!sb.isEmpty()) {
                sb.append(separator);
            }
            sb.append(s);
        };
    }

    @Override
    public BinaryOperator<StringBuilder> combiner() {
        return (left, right) -> {                    // merge two
            if (!left.isEmpty() && !right.isEmpty()) {
                left.append(separator);
            }
            return left.append(right);
        };
    }
}
```

The rest of the class stores the separator in a field, supplies `StringBuilder::new` as the supplier and `StringBuilder::toString` as the finisher, and declares no characteristics. `isEmpty` on a `StringBuilder` arrived in Java 15. Collecting the words `map`, `filter` and `reduce` with the separator ` -> ` gives `map -> filter -> reduce`, as expected. The draft has a bug all the same, and the section on [testing](#testing) finds it.

<details><summary>The whole draft class, and the first use</summary>

```java id="draft-full"
/** A first draft of Collectors.joining, by hand. It has a bug. */
public final class JoiningDraft
        implements Collector<String, StringBuilder, String> {

    private final String separator;

    public JoiningDraft(String separator) {
        this.separator = separator;
    }

    @Override
    public Supplier<StringBuilder> supplier() {       // a new container
        return StringBuilder::new;
    }

    @Override
    public BiConsumer<StringBuilder, String> accumulator() {
        return (sb, s) -> {                          // add one element
            if (!sb.isEmpty()) {
                sb.append(separator);
            }
            sb.append(s);
        };
    }

    @Override
    public BinaryOperator<StringBuilder> combiner() {
        return (left, right) -> {                    // merge two
            if (!left.isEmpty() && !right.isEmpty()) {
                left.append(separator);
            }
            return left.append(right);
        };
    }

    @Override
    public Function<StringBuilder, String> finisher() {
        return StringBuilder::toString;              // the result
    }

    @Override
    public Set<Characteristics> characteristics() {
        return Set.of();                             // none apply
    }
}
```

```java id="joining-use"
        String s = Stream.of("map", "filter", "reduce")
                .collect(new JoiningDraft(" -> "));
```

```text id="joining-use-out" output-of="joiningcollector"
map -> filter -> reduce
```

</details>

<Quiz id="q1" />

## Characteristics {#characteristics}

The characteristics are the constants of the enum `Collector.Characteristics`. Each one gives the stream permission to skip work or to change the way it runs:

- **IDENTITY_FINISH**: the finisher is the identity function and the container is itself the result, so the stream may skip the finisher and return the container, cast to `R`.
- **UNORDERED**: the result does not depend on the order in which the elements arrive, so the stream may feed them and merge partial results in any order.
- **CONCURRENT**: the accumulator may be called from several threads at once on one shared container, so a parallel stream may fill a single container instead of one per piece, and nothing needs to be merged.

The built-in collectors declare them as follows. The program in the box prints each collector's characteristics as a sorted set, so they appear in the order in which the enum declares them:

```text id="chars-out" output-of="characteristics"
toList()              [IDENTITY_FINISH]
toSet()               [UNORDERED, IDENTITY_FINISH]
joining()             []
counting()            []
groupingByConcurrent  [CONCURRENT, UNORDERED, IDENTITY_FINISH]
```

<details><summary>The program that prints the characteristics</summary>

```java id="chars-src"
        for (var entry : new Object[][] {
                {"toList()", Collectors.toList()},
                {"toSet()", Collectors.toSet()},
                {"joining()", Collectors.joining()},
                {"counting()", Collectors.counting()},
                {"groupingByConcurrent",
                        Collectors.groupingByConcurrent(
                                Object::hashCode)}}) {
            Collector<?, ?, ?> c = (Collector<?, ?, ?>) entry[1];
            System.out.printf("%-21s %s%n", entry[0],
                    new java.util.TreeSet<>(c.characteristics()));
        }
```

</details>

`toList()` returns its `ArrayList` container as the result, so it is `IDENTITY_FINISH`. `toSet()` is also `UNORDERED`, because a set has no order to preserve. `joining()` and `counting()` declare nothing, because both have real finishers: `joining` turns a `StringBuilder` into a `String`, and `counting` turns a one-element `long` array into a `Long`. `groupingByConcurrent` declares all three. It fills one `ConcurrentHashMap` from every thread, and with its default downstream `toList()` the map is the result.

Characteristics are promises, and the stream trusts them without checking. A flag that is not true therefore gives wrong results, so a characteristic should be declared only when it holds. A collector that declares `CONCURRENT` while it fills a plain `HashMap` corrupts the map on a parallel stream. A collector that declares `IDENTITY_FINISH` while it has a real finisher returns the raw container. The program below shows the second case. It wraps `toList()` with a finisher that takes the size of the list, but copies the characteristics of `toList()`, including `IDENTITY_FINISH`. The stream skips the finisher and returns the `ArrayList` itself. Assigned to an `Integer`, the result fails with a `ClassCastException` at the assignment, far from the real mistake. When in doubt, declare no characteristics at all; an empty set is always correct.

<details><summary>A collector that wrongly claims IDENTITY_FINISH</summary>

```java title="FinishFlag.java"
import java.util.ArrayList;
import java.util.List;
import java.util.function.Function;
import java.util.stream.Collector;
import java.util.stream.Collectors;
import java.util.stream.Stream;

public class FinishFlag {

    // Adds a finisher but copies the characteristics: a bug.
    static <T, A, R, S> Collector<T, A, S> brokenThen(
            Collector<T, A, R> c, Function<R, S> after) {
        return Collector.of(c.supplier(), c.accumulator(), c.combiner(),
                c.finisher().andThen(after),
                c.characteristics().toArray(Collector.Characteristics[]::new));
    }

    public static void main(String[] args) {
        Collector<String, ?, List<String>> plain = Collector.of(
                ArrayList::new, List::add,
                (a, b) -> {
                    a.addAll(b);
                    return a;
                });
        System.out.println("no finisher: " + plain.characteristics());

        Object raw = Stream.of("a", "b", "c")
                .collect(brokenThen(Collectors.toList(), List::size));
        System.out.println("broken:      " + raw + " ("
                + raw.getClass().getSimpleName() + ")");
        try {
            Integer n = Stream.of("a", "b", "c")
                    .collect(brokenThen(Collectors.toList(), List::size));
            System.out.println("as Integer:  " + n);
        } catch (ClassCastException e) {
            System.out.println("as Integer:  ClassCastException");
        }
        Integer size = Stream.of("a", "b", "c")
                .collect(Collectors.collectingAndThen(
                        Collectors.toList(), List::size));
        System.out.println("fixed:       " + size);
    }
}
```

```text output-of="FinishFlag.java"
no finisher: [IDENTITY_FINISH]
broken:      [a, b, c] (ArrayList)
as Integer:  ClassCastException
fixed:       3
```

</details>

`CONCURRENT` on its own does not make the stream share one container. The stream shares a container only when it is parallel, the collector is `CONCURRENT`, and either the collector is `UNORDERED` or the stream is unordered, as [Collectors in depth](/collectors-in-depth#concurrent) demonstrates. On an ordered stream, a shared container would lose the encounter order that the stream promises.

<Quiz id="q2" />

## Building collectors with Collector.of {#collector-of}

Writing a class with five methods for every collector is heavy. The static factory method `Collector.of` builds a collector from lambdas instead, and it comes in two forms.

- The first form takes a supplier, an accumulator and a combiner, followed by any number of characteristics. It has no finisher, so the container is the result, and `Collector.of` adds `IDENTITY_FINISH` to the flags by itself. The first line printed by the program in the previous section shows this.
- The second form takes a finisher between the combiner and the characteristics. It uses exactly the flags it is given, so with none given the set is empty.

A method that returns a collector usually declares the type `Collector<T, ?, R>`. Callers care about what goes in and what comes out. The wildcard keeps the container type private, so it can change later without breaking any caller. The built-in collectors are declared the same way.

### Top n with a heap {#top-n}

Finding the 3 largest of a million elements does not require sorting the million. It is enough to keep the best 3 seen so far in a min-heap, a priority queue whose head is the smallest of the elements kept. Each new element enters the heap, and if the heap then holds 4, the head is removed. The container is a `PriorityQueue` ordered by the caller's comparator:

```java id="topn"
    /** The n largest elements, largest first. */
    public static <T> Collector<T, ?, List<T>> topN(
            int n, Comparator<? super T> order) {
        return Collector.<T, PriorityQueue<T>, List<T>>of(
                () -> new PriorityQueue<>(order),       // a min-heap
                (heap, t) -> keep(heap, t, n),
                (a, b) -> {
                    b.forEach(t -> keep(a, t, n));
                    return a;
                },
                heap -> {
                    List<T> result = new ArrayList<>(heap);
                    result.sort(order.reversed());
                    return List.copyOf(result);
                });
    }

    private static <T> void keep(PriorityQueue<T> heap, T t, int n) {
        heap.offer(t);
        if (heap.size() > n) {
            heap.poll();
        }
    }
```

The type arguments written before `of`, `<T, PriorityQueue<T>, List<T>>`, name the container type, which the compiler cannot infer from the lambdas alone. The combiner pours every element of the right heap into the left one through `keep`, so the merged heap again holds at most n elements. The finisher copies the heap into a list, sorts it largest first with `order.reversed()`, and returns an unmodifiable copy. Since the finisher does real work, the collector declares no characteristics. Each element costs $O(\log n)$ time, and the heap never holds more than $n + 1$ elements, so the memory stays small however long the stream is.

A program collects six operation names by length with `topN(3, ...)`: `map` (3 letters), `flatMap` (7), `gather` (6), `fold` (4), `collectingAndThen` (17) and `teeing` (6). Figure 2 follows the heap, and the result is `[collectingAndThen, flatMap, teeing]`. Two of the words have 6 letters. The heap keeps `teeing` and drops `gather`, because `gather` was at the head when `teeing` arrived, and a newcomer that only ties with the head does not move above it. Which of two tied elements survives therefore depends on the order in which they arrive, a detail that returns in the section on [testing](#testing).

![Six rows, one per arriving word, each showing the word with its length, the heap after it, and the word evicted. map 3 gives heap map. flatMap 7 gives map, flatMap. gather 6 gives map, flatMap, gather. fold 4 evicts map and leaves fold, flatMap, gather. collectingAndThen 17 evicts fold and leaves gather, flatMap, collectingAndThen. teeing 6 evicts gather and leaves teeing, flatMap, collectingAndThen. The finisher sorts the heap into collectingAndThen, flatMap, teeing.](figures/topn-heap.svg)

*Figure 2. topN with n = 3 over six words ordered by length. The head of the min-heap, drawn first in each row, is evicted when a fourth element arrives.*

[Gatherers](/stream-gatherers#parallel), the subject of the next chapter, can keep the same heap and emit the kept elements as a stream. The collector returns them as a list. The choice depends on what the pipeline does next.

<Quiz id="q3" />

### Mean and variance in one pass {#welford}

The sample variance of $n$ values is the sum of their squared deviations from the mean, divided by $n - 1$. Computed from this definition, it needs two passes over the data: one to find the mean and one to add up the squared deviations. A stream can be traversed only once. The usual one-pass shortcut, the sum of the squares minus the square of the sum divided by $n$, subtracts two huge and nearly equal numbers when the values are large and close together, and it can lose every significant digit (the box below shows it happen).

Welford's algorithm, published in 1962, keeps three numbers: the count $n$, the running mean $\bar{x}$, and $M_2$, the sum of squared deviations from the current mean. Adding a value $x$ updates them as follows, and the variance is $M_2 / (n - 1)$ at any point:

$$
\begin{aligned}
n' &= n + 1,\\
\delta &= x - \bar{x},\\
\bar{x}' &= \bar{x} + \delta / n',\\
M_2' &= M_2 + \delta\,(x - \bar{x}').
\end{aligned}
$$

For the values 2, 4 and 6, the first value gives $n = 1$, mean 2 and $M_2 = 0$. Adding 4 gives $\delta = 2$, mean 3 and $M_2 = 0 + 2 \cdot 1 = 2$. Adding 6 gives $\delta = 3$, mean 4 and $M_2 = 2 + 3 \cdot 2 = 8$. The variance is $8 / 2 = 4$, which agrees with the definition: the deviations from 4 are $-2$, 0 and 2.

Two partial results also merge exactly. For parts $a$ and $b$, with $\delta = \bar{x}_b - \bar{x}_a$:

$$
\begin{aligned}
n &= n_a + n_b,\\
\bar{x} &= \bar{x}_a + \delta\, n_b / n,\\
M_2 &= M_{2,a} + M_{2,b} + \delta^2 n_a n_b / n.
\end{aligned}
$$

Merging the part $\{2, 4\}$ ($n = 2$, mean 3, $M_2 = 2$) with $\{6\}$ ($n = 1$, mean 6, $M_2 = 0$) gives $\delta = 3$, mean $3 + 3 \cdot 1/3 = 4$ and $M_2 = 2 + 0 + 9 \cdot 2 \cdot 1/3 = 8$, the same as adding the values one by one. An update for one element and an exact merge of two parts are precisely an accumulator and a combiner.

The state is a record `Stats` with the components `count`, `mean` and `m2`, a method `add` for the update and a method `merge` for the merge, and `variance()` returns $M_2 / (n - 1)$, or 0 for fewer than two values. A record is immutable, but the accumulator is a `BiConsumer`, which returns nothing, so it cannot hand back a new `Stats`. The container must be a mutable object that holds the current record, and the simplest one is a one-element array:

```java id="stats-core"
    public static Collector<Double, ?, Stats> stats() {
        return Collector.of(
                () -> new Stats[] {Stats.EMPTY},       // a mutable box
                (box, x) -> box[0] = box[0].add(x),
                (a, b) -> {
                    a[0] = a[0].merge(b[0]);
                    return a;
                },
                box -> box[0]);
    }
```

Each call of the accumulator replaces `box[0]` with a new record, the combiner merges the right box's record into the left box, and the finisher unwraps the record. A local variable could not play the role of the box. A lambda may only read local variables that are effectively final, and one variable would in any case be shared by every container of a parallel run. `merge` returns the other side when one side is empty, because on a parallel stream both pieces may be empty, for example after a `filter`, and the merge formula would then divide 0 by 0.

The values 1 to 10, collected as a parallel stream, give `n=10 mean=5.50 variance=9.1667`. The exact sample variance is $82.5 / 9 = 55/6$, about 9.1667.

<details><summary>The Stats record, and the program that uses both collectors</summary>

```java id="stats-full"
    /** Mean and variance in one pass (Welford), parallel-safe. */
    public record Stats(long count, double mean, double m2) {

        static final Stats EMPTY = new Stats(0, 0, 0);

        Stats add(double x) {
            long n = count + 1;
            double delta = x - mean;
            double newMean = mean + delta / n;
            return new Stats(n, newMean, m2 + delta * (x - newMean));
        }

        Stats merge(Stats o) {
            if (count == 0) {
                return o;
            }
            if (o.count == 0) {
                return this;
            }
            long n = count + o.count;
            double delta = o.mean - mean;
            return new Stats(n, mean + delta * o.count / n,
                    m2 + o.m2 + delta * delta * count * o.count / n);
        }

        public double variance() {
            return count < 2 ? 0 : m2 / (count - 1);
        }
    }
```

```java id="usethem"
        List<String> longest = List.of("map", "flatMap", "gather",
                                       "fold", "collectingAndThen",
                                       "teeing")
                .stream()
                .collect(MoreCollectors.topN(3,
                        Comparator.comparingInt(String::length)));

        MoreCollectors.Stats stats = IntStream.rangeClosed(1, 10)
                .mapToObj(i -> (double) i)
                .parallel()
                .collect(MoreCollectors.stats());
```

```text id="usethem-out" output-of="usethem"
[collectingAndThen, flatMap, teeing]
n=10 mean=5.50 variance=9.1667
```

</details>

> [!DEEPER] Going deeper
> Take the four values $10^9 + 4$, $10^9 + 7$, $10^9 + 13$ and $10^9 + 16$. Their mean is $10^9 + 10$, the deviations are $-6$, $-3$, 3 and 6, and the sample variance is $(36 + 9 + 9 + 36)/3 = 30$. The sum-of-squares shortcut in `double` arithmetic gives $-170.67$, a negative variance. Each square is close to $10^{18}$, where neighbouring `double` values lie 128 apart, so the rounding error of the squares is far larger than the variance itself. Welford's update works with the deviations, which are small, and gives exactly 30. The merge formula for two parts comes from Chan, Golub and LeVeque, who also showed that merging partial results pairwise, as a parallel stream does, keeps the rounding error small.

<details><summary>The cancellation program and its output</summary>

```java title="Cancellation.java"
public class Cancellation {

    public static void main(String[] args) {
        double[] xs = {1e9 + 4, 1e9 + 7, 1e9 + 13, 1e9 + 16};
        int n = xs.length;

        double sum = 0;
        double sumOfSquares = 0;
        for (double x : xs) {
            sum += x;
            sumOfSquares += x * x;
        }
        double naive = (sumOfSquares - sum * sum / n) / (n - 1);

        long count = 0;
        double mean = 0;
        double m2 = 0;
        for (double x : xs) {
            count++;
            double delta = x - mean;
            mean += delta / count;
            m2 += delta * (x - mean);
        }
        System.out.println("sum of squares: " + naive);
        System.out.println("Welford:        " + m2 / (count - 1));
    }
}
```

```text output-of="Cancellation.java"
sum of squares: -170.66666666666666
Welford:        30.0
```

</details>

<Quiz id="q4" />

## Testing a collector {#testing}

A collector has one obligation that example tests rarely check: its combiner must agree with its accumulator. Collecting a list in one piece must give the same result as collecting any split of it in two pieces and merging them. The documentation of `Collector` calls this the associativity constraint, and it adds an identity constraint: merging with an empty container must change nothing. A test can check the first directly, by calling the collector's functions by hand:

```java id="split-core"
    /** Collects the list in one piece, and split at `cut`, merged. */
    static <T, A, R> void assertSplitAgrees(
            Collector<T, A, R> c, List<T> items, int cut) {
        Supplier<A> supplier = c.supplier();
        BiConsumer<A, T> add = c.accumulator();
        BinaryOperator<A> merge = c.combiner();
        Function<A, R> finish = c.finisher();

        A whole = supplier.get();
        items.forEach(t -> add.accept(whole, t));

        A left = supplier.get();
        A right = supplier.get();
        items.subList(0, cut).forEach(t -> add.accept(left, t));
        items.subList(cut, items.size())
             .forEach(t -> add.accept(right, t));

        assertThat(finish.apply(merge.apply(left, right)))
                .isEqualTo(finish.apply(whole));
    }
```

The method collects the whole list into one container, collects the parts on either side of `cut` into two more, merges those two, and compares the finished results. A property-based testing library such as jqwik calls it with many generated lists and cut points; the property for `topN` in the box below asks for lists of up to 200 small integers. [Testing modern Java](/testing-functional-java#jqwik) shows how to set such tests up.

<details><summary>The jqwik property for topN</summary>

```java id="split-full"
    @Property
    void topNSplitsCorrectly(
            @ForAll @Size(max = 200)
            List<@IntRange(max = 50) Integer> xs,
            @ForAll @IntRange(max = 200) int cut,
            @ForAll @IntRange(min = 1, max = 10) int n) {
        assertSplitAgrees(
                MoreCollectors.topN(n,
                        Comparator.<Integer>naturalOrder()),
                xs, Math.min(cut, xs.size()));
    }
```

</details>

No library is needed to see the idea at work. The program in the next box runs the draft joining collector from the first section over four short lists, with a comma as the separator. It tries every cut of each list and reports the cuts that disagree with the whole, and it also prints `String.join`, which is known to be right, next to the draft's result:

```text output-of="SplitCheck.java"
[x, y]    whole [x,y]  join [x,y]  bad cuts []
[, x]     whole [x]  join [,x]  bad cuts []
[x, ]     whole [x,]  join [x,]  bad cuts [1]
[x, , y]  whole [x,,y]  join [x,,y]  bad cuts [1]
```

<details><summary>The split test without a library</summary>

```java title="SplitCheck.java"
import java.util.List;
import java.util.stream.Collector;
import java.util.stream.IntStream;

public class SplitCheck {

    // The draft's rule: write a separator when the builder is not empty.
    static Collector<String, StringBuilder, String> draft() {
        return Collector.of(StringBuilder::new,
                (sb, s) -> {
                    if (!sb.isEmpty()) {
                        sb.append(',');
                    }
                    sb.append(s);
                },
                (left, right) -> {
                    if (!left.isEmpty() && !right.isEmpty()) {
                        left.append(',');
                    }
                    return left.append(right);
                },
                StringBuilder::toString);
    }

    // Collects xs[0, cut) and xs[cut, n) separately, then merges.
    static String split(List<String> xs, int cut) {
        Collector<String, StringBuilder, String> c = draft();
        StringBuilder left = c.supplier().get();
        StringBuilder right = c.supplier().get();
        xs.subList(0, cut).forEach(s -> c.accumulator().accept(left, s));
        xs.subList(cut, xs.size())
                .forEach(s -> c.accumulator().accept(right, s));
        return c.finisher().apply(c.combiner().apply(left, right));
    }

    public static void main(String[] args) {
        List<List<String>> inputs = List.of(List.of("x", "y"),
                List.of("", "x"), List.of("x", ""), List.of("x", "", "y"));
        for (List<String> xs : inputs) {
            String whole = xs.stream().collect(draft());
            List<Integer> badCuts = IntStream.rangeClosed(0, xs.size())
                    .filter(cut -> !split(xs, cut).equals(whole))
                    .boxed().toList();
            System.out.printf("%-9s whole [%s]  join [%s]  bad cuts %s%n",
                    xs, whole, String.join(",", xs), badCuts);
        }
    }
}
```

</details>

The output shows two different failures. For `[x, ]`, the string "x" followed by the empty string, the whole list gives `x,`, which is right, but the split after the first element gives `x`. The right half has collected only an empty string, so its builder is empty, and the combiner leaves out the separator. Here the combiner disagrees with the accumulator, and the split test catches it. For `[, x]`, every cut agrees, and yet the result `x` is wrong, because joining an empty string and "x" with a comma gives `,x`. After the empty string has been appended, the builder is still empty, so the accumulator skips the separator before "x". The accumulator and the combiner make the same mistake, so they agree with each other, and only the comparison with a known-good implementation reveals it. Figure 3 traces both lists.

![Two panels, one above the other. Top, the list of an empty string and x: collected whole, the empty string leaves the builder empty, so no separator is written before x and the result is x, while the correct result is ,x; every split gives the same wrong x. Bottom, the list of x and an empty string, split at cut 1: the whole run gives x, (correct), the left piece holds x, the right piece's builder is empty after the empty string, and the combiner sees an empty right side and writes no separator, so the merged result is x.](figures/split-bug.svg)

*Figure 3. The draft's two failures. Top: the accumulator is wrong, and the split test cannot see it. Bottom: the combiner disagrees with the accumulator at cut 1.*

Both failures have one cause. The draft decides whether to write a separator by asking whether the builder holds any characters, while the right question is whether it has received any elements. `StringJoiner`, which the real `Collectors.joining` uses, counts elements. The fixed collector delegates to it: its supplier is `() -> new StringJoiner(separator)`, its accumulator `StringJoiner::add`, its combiner `StringJoiner::merge` and its finisher `StringJoiner::toString`. On the list of an empty string and "x", the draft gives `[x]`, while the fixed collector and `Collectors.joining` both give `[,x]`.

<details><summary>The fixed collector, and the comparison with the draft</summary>

```java id="fixed-core"
public final class JoiningCollector
        implements Collector<String, StringJoiner, String> {
    @Override
    public Supplier<StringJoiner> supplier() {
        return () -> new StringJoiner(separator);
    }

    @Override
    public BiConsumer<StringJoiner, String> accumulator() {
        return StringJoiner::add;          // counts elements, not chars
    }

    @Override
    public BinaryOperator<StringJoiner> combiner() {
        return StringJoiner::merge;
    }
```

```java id="joining-bug"
        var items = java.util.List.of("", "x");
        System.out.println("draft:   [" + items.stream()
                .collect(new JoiningDraft(",")) + "]");
        System.out.println("fixed:   [" + items.stream()
                .collect(new JoiningCollector(",")) + "]");
        System.out.println("joining: [" + items.stream()
                .collect(java.util.stream.Collectors.joining(","))
                + "]");
```

```text id="joining-bug-out" output-of="joiningcollector"
draft:   [x]
fixed:   [,x]
joining: [,x]
```

</details>

> [!WARNING]
> Example-based tests miss the corners. Few people write a test whose input contains an empty string, and the draft passes every example most people think of. Collectors, gatherers and other reusable functions have input spaces too large to cover by hand. Test their laws, such as the split law above, with generated inputs, and compare the results with a simple reference implementation wherever one exists.

> [!DEEPER] Going deeper
> The property for `topN` uses integers in natural order, where two elements that compare as equal are also equal. With ties that can be told apart, the split law fails. Collected whole, the six words of Figure 2 give `teeing` as the third element. Split after the fourth word and merged, they give `gather` instead (the program below tries every cut). The combiner pours the right heap into the left one in the heap's internal array order, so which tied element survives depends on where the input was cut, and a parallel stream may cut it anywhere. The `Collector` documentation requires a split computation to produce an equal result, so this `topN` is correct only when elements that compare as equal are interchangeable. A comparator that breaks every tie, such as `comparingInt(String::length)` followed by `thenComparing(Comparator.naturalOrder())`, makes the kept elements unique, and every split then agrees.

<details><summary>topN split at every cut</summary>

```java title="TieSplit.java"
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.PriorityQueue;
import java.util.stream.Collector;

public class TieSplit {

    // The chapter's topN: a min-heap that keeps the n largest elements.
    static <T> Collector<T, ?, List<T>> topN(
            int n, Comparator<? super T> order) {
        return Collector.<T, PriorityQueue<T>, List<T>>of(
                () -> new PriorityQueue<>(order),
                (heap, t) -> keep(heap, t, n),
                (a, b) -> {
                    b.forEach(t -> keep(a, t, n));
                    return a;
                },
                heap -> {
                    List<T> result = new ArrayList<>(heap);
                    result.sort(order.reversed());
                    return List.copyOf(result);
                });
    }

    static <T> void keep(PriorityQueue<T> heap, T t, int n) {
        heap.offer(t);
        if (heap.size() > n) {
            heap.poll();
        }
    }

    // Collects items[0, cut) and items[cut, n) separately, then merges.
    static <T, A, R> R split(Collector<T, A, R> c, List<T> items, int cut) {
        A left = c.supplier().get();
        A right = c.supplier().get();
        items.subList(0, cut).forEach(t -> c.accumulator().accept(left, t));
        items.subList(cut, items.size())
                .forEach(t -> c.accumulator().accept(right, t));
        return c.finisher().apply(c.combiner().apply(left, right));
    }

    public static void main(String[] args) {
        List<String> words = List.of("map", "flatMap", "gather", "fold",
                "collectingAndThen", "teeing");
        Comparator<String> byLength = Comparator.comparingInt(String::length);
        System.out.println("whole:    "
                + words.stream().collect(topN(3, byLength)));
        for (int cut = 0; cut <= words.size(); cut++) {
            System.out.println("cut at " + cut + ": "
                    + split(topN(3, byLength), words, cut));
        }
    }
}
```

```text output-of="TieSplit.java"
whole:    [collectingAndThen, flatMap, teeing]
cut at 0: [collectingAndThen, flatMap, teeing]
cut at 1: [collectingAndThen, flatMap, teeing]
cut at 2: [collectingAndThen, flatMap, teeing]
cut at 3: [collectingAndThen, flatMap, teeing]
cut at 4: [collectingAndThen, flatMap, gather]
cut at 5: [collectingAndThen, flatMap, teeing]
cut at 6: [collectingAndThen, flatMap, teeing]
```

</details>

<Quiz id="q5" />

## A multimap with a read-only result {#multimap}

Grouping with `groupingBy` and the downstream `mapping(value, toList())` builds a multimap, a map from each key to a list of values. Its result has two drawbacks. Nothing promises that the map and its lists are read-only (in the JDK they are a HashMap of ArrayLists that any caller can change, as [Collectors in depth](/collectors-in-depth#mutability) showed), and the keys come out in the iteration order of a `HashMap`, which is unspecified. A dedicated collector fixes both. Its container is a `LinkedHashMap`, which keeps the keys in the order in which they were first met, and its finisher copies every list with `List.copyOf` (Java 10) and wraps the map with `Collections.unmodifiableMap`:

```java id="multimap"
    public static <T, K, V> Collector<T, ?, Map<K, List<V>>> toMultimap(
            Function<? super T, ? extends K> key,
            Function<? super T, ? extends V> value) {
        return Collector.<T, LinkedHashMap<K, List<V>>,
                          Map<K, List<V>>>of(
                LinkedHashMap::new,
                (map, t) -> map
                        .computeIfAbsent(key.apply(t),
                                         k -> new ArrayList<>())
                        .add(value.apply(t)),
                (left, right) -> {
                    right.forEach((k, vs) -> left
                            .computeIfAbsent(k, x -> new ArrayList<>())
                            .addAll(vs));
                    return left;
                },
                map -> {
                    LinkedHashMap<K, List<V>> frozen =
                            new LinkedHashMap<>();
                    map.forEach((k, vs) ->
                            frozen.put(k, List.copyOf(vs)));
                    return Collections.unmodifiableMap(frozen);
                });
    }
```

Three details are worth noticing. As in `topN`, the explicit type arguments name the container type. The combiner merges the right map into the left one key by key, appending lists. The left container always covers the earlier elements, so each key's values stay in encounter order, and keys first met in the right piece come after those of the left piece, even on a parallel stream. Finally, the finisher does real work, so the collector declares no characteristics; the form of `Collector.of` with a finisher and no flags gives exactly that.

The map returned by `unmodifiableMap` is a [read-only view](/immutability-in-java#views). It is as good as immutable because nothing else holds a reference to `frozen`, and the lists inside are immutable copies. `Map.copyOf` would not do here, because the maps it returns have an unspecified iteration order, which would lose the first-encounter order of the keys. `List.copyOf` also rejects `null`, so a `null` value makes the finisher throw a `NullPointerException`. Collected over six sales, the multimap of products by region lists North first, then South, then West, the order in which the regions first appear. The copy costs one pass over the collected values. That is the usual price of a read-only result, and it is paid once, at the end, instead of by every caller that would otherwise copy the lists defensively.

<details><summary>The six sales and the multimap they give</summary>

```java id="multimap-use"
        var productsByRegion = sales.stream()
                .collect(Multimap.toMultimap(Sale::region,
                                             Sale::product));
```

```text id="multimap-out" output-of="combinatorsdemo"
{North=[pens, ink, pads], South=[ink, pens], West=[pens]}
```

The sales are `Sale(region, product, units)` records: North pens 40, South ink 5, North ink 12, West pens 25, South pens 60 and North pads 3.

</details>

<Quiz id="q6" />

## Collectors from collectors {#combinators}

The adapters of [Collectors in depth](/collectors-in-depth#adapters), such as `filtering`, `mapping` and `collectingAndThen`, take a collector and return a new one. Writing such a combinator yourself shows how little is involved. Here is `filtering`, rebuilt from the parts of the collector it wraps. Only the accumulator changes, and the supplier, combiner, finisher and characteristics pass through:

```java id="onlyif"
    /** Collectors.filtering, written from the parts of a collector. */
    public static <T, A, R> Collector<T, A, R> onlyIf(
            Predicate<? super T> test, Collector<T, A, R> downstream) {
        var add = downstream.accumulator();
        return Collector.of(
                downstream.supplier(),
                (acc, t) -> {
                    if (test.test(t)) {
                        add.accept(acc, t);
                    }
                },
                downstream.combiner(),
                downstream.finisher(),
                downstream.characteristics()
                        .toArray(Collector.Characteristics[]::new));
    }
```

The call to `toArray` turns the set of characteristics into the array that the varargs parameter of `Collector.of` expects. Copying the flags is safe here, because `onlyIf` changes neither the container nor the finisher.

[`Collectors.teeing`](/collectors-in-depth#teeing), added in Java 12, feeds every element to two collectors and merges their two results. Three collectors need no new machinery: tee the second and third collectors into a pair, then tee the first with that pair. In `teeing3`, a private record serves as the pair, and a small functional interface `Merger3` takes the three results. A third combinator, `mapResult`, applies a function to a collector's result. It is `collectingAndThen` under a name that reads better in a chain, and the method reference `after::apply` adapts the function, whose type has wildcards, to the exact type that `collectingAndThen` demands.

<details><summary>teeing3 and mapResult</summary>

```java id="teeing3"
    @FunctionalInterface
    public interface Merger3<A, B, C, R> {
        R merge(A a, B b, C c);
    }

    private record Pair<B, C>(B b, C c) {}

    /** Three results in one pass, by nesting teeing. */
    public static <T, A, B, C, R> Collector<T, ?, R> teeing3(
            Collector<? super T, ?, A> first,
            Collector<? super T, ?, B> second,
            Collector<? super T, ?, C> third,
            Merger3<? super A, ? super B, ? super C, R> merger) {
        return Collectors.teeing(first,
                Collectors.teeing(second, third, Pair<B, C>::new),
                (a, pair) -> merger.merge(a, pair.b(), pair.c()));
    }
```

```java id="mapresult"
    /** Applies a function to a collector's result. */
    public static <T, R, S> Collector<T, ?, S> mapResult(
            Collector<T, ?, R> collector,
            Function<? super R, ? extends S> after) {
        return Collectors.collectingAndThen(collector, after::apply);
    }
```

</details>

All three combinators work together on the six sales of the previous section. One pass computes the number of sales, the mean number of units, and the list of large sales, those with at least 25 units, and a second collector finds the region of the sale with the most units. The program prints `6 sales, mean 24.2, 3 large` and `busiest: South`. The mean is $145 / 6$, rounded to one decimal, and the large sales are those of 40, 25 and 60 units.

<details><summary>The combinators in use</summary>

```java id="combinators-use"
        String summary = sales.stream()
                .collect(Combinators.teeing3(
                        counting(),
                        averagingInt(Sale::units),
                        Combinators.onlyIf(s -> s.units() >= 25,
                                           toList()),
                        (n, avg, big) -> "%d sales, mean %.1f, %d large"
                                .formatted(n, avg, big.size())));
        String busiest = sales.stream()
                .collect(Combinators.mapResult(
                        Collectors.maxBy(
                                Comparator.comparingInt(Sale::units)),
                        best -> best.map(Sale::region).orElse("-")));
```

```text id="combinators-out" output-of="combinatorsdemo"
6 sales, mean 24.2, 3 large
busiest: South
```

</details>

These combinators compose because a collector is only data, four functions and a set of flags. Anything that takes those parts apart and puts them together again is still a collector, so it works downstream of `groupingBy`, inside `teeing` and on parallel streams.

> [!WARNING]
> Characteristics do not always survive wrapping. `onlyIf` may copy them because it keeps the container and the finisher. A combinator that adds a finisher must drop `IDENTITY_FINISH`, or the stream skips the new finisher and returns the raw container, which is the failure shown in [Characteristics](#characteristics). `collectingAndThen` removes the flag, and so must any combinator you write.

<Quiz id="q7" />

## Totals per currency {#money}

The last collector comes from a small ledger program that records amounts of money with their currencies. Adding euros to dollars is always a mistake, so the collector sums the amounts per currency in a `TreeMap`, which keeps the currencies sorted, and returns the map read-only. The amounts are `BigDecimal` values, exact decimal numbers covered in [Dates, money and big numbers](/dates-money-and-big-numbers):

<details><summary>The totals collector and its output</summary>

```java id="totals"
    /** Sums amounts per currency; never mixes currencies. */
    static Collector<Money, ?, Map<String, BigDecimal>> totals() {
        return Collector.of(
                TreeMap<String, BigDecimal>::new,
                (sums, m) -> sums.merge(m.currency(), m.amount(),
                                        BigDecimal::add),
                (a, b) -> {
                    b.forEach((cur, amt) ->
                            a.merge(cur, amt, BigDecimal::add));
                    return a;
                },
                Collections::unmodifiableMap);
    }
```

```text id="totals-out" output-of="moneytotals"
{EUR=49.75, USD=10.30}
```

</details>

The accumulator calls `Map.merge`, which stores the amount for a new currency and adds it to the running total otherwise, and the combiner merges the right map into the left in the same way. For the amounts 42.50 EUR, 10.00 USD, 7.25 EUR, 0.10 USD and 0.20 USD, the collector gives 49.75 euros and 10.30 dollars. With `BigDecimal`, $0.10 + 0.20$ is exactly $0.30$, so the dollar total is exact; in `double` arithmetic, `0.1 + 0.2` is 0.30000000000000004. The finisher `Collections::unmodifiableMap` changes the type of the result, so the collector declares no characteristics.

<Quiz id="q8" />

## Collectors are monoids with a finisher {#monoids}

Strip a collector down to its supplier and its combiner, and what remains is a monoid: an empty container that changes nothing when it is merged with another, and an associative way to merge two containers. The accumulator is "merge with a one-element container", done efficiently, and the finisher turns the final container into the view the caller wants. This is why a correct collector runs in parallel without any extra code. The stream may cut the input anywhere, fill containers independently and merge them in any grouping, and associativity guarantees that every grouping gives the same result. Apart from false characteristics such as a `CONCURRENT` flag on a plain `HashMap`, every parallel bug in a custom collector breaks one of these laws, the same identity and associativity laws that [reduction](/stream-terminal-operations#laws) obeys, and each law can be written as a test. `assertSplitAgrees` tests associativity at one cut. [Monoids, functors and monads](/monoids-functors-monads#monoids) studies the structure in general.

A collector consumes the whole stream and produces one value at the end. It cannot pass elements on while the stream runs; everything it produces appears only once, when the stream ends. [Gatherers](/stream-gatherers#interface), final in Java 24, have the same shape of supplier (there called the initializer), integrator, combiner and finisher, and they can emit elements downstream, which makes them custom intermediate operations.

**Problem.** A collector groups consecutive equal elements into runs, so that `[a, a, b, a]` becomes `[[a, a], [b], [a]]`. Its container is a list of runs, and the accumulator appends an element to the last run if it is equal to that run's elements, and starts a new run otherwise. Can it have a correct combiner, and what must the combiner do?

> [!SOLUTION] Show solution
>
> 1. Split `[a, a, b, a]` after the first element. The left container holds the run `[a]`, and the right container holds `[a]`, `[b]` and `[a]`.
> 2. Appending the right runs to the left runs gives `[[a], [a], [b], [a]]`, which has 4 runs where the whole list has 3. Plain concatenation is wrong, because a cut can fall inside a run.
> 3. The combiner must therefore look at the seam. If the left container's last run and the right container's first run hold equal elements, it joins those two runs into one and then appends the remaining right runs; otherwise it appends all the right runs. If either side is empty, it returns the other side.
> 4. This combiner is associative, because the seam test only compares the elements on either side of each cut, and so every split gives the same runs as the whole list. A correct combiner is possible. The collector must not declare `UNORDERED`, because the runs depend on the order of the elements.
