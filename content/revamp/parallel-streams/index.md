---
title: "Parallel Streams: When They Pay Off and How They Fail"
slug: "parallel-streams"
date: "2026-12-14"
updated: "2026-12-14"
description: "A parallel stream splits its source, runs the pieces on the common fork/join pool and combines the results. This chapter shows when that pays off, which sources and operations spoil it, why shared mutable state and broken reductions give wrong answers, and how to use custom pools, tune the common pool and work on arrays in parallel."
tags: [java, streams, parallel-streams, fork-join, common-pool, performance, concurrency]
series: "Java"
series_order: 45
teaches: [parallel-streams-forkjoin, nq-cost-model, source-splittability, parallel-ordering-costs, parallel-reduction-correctness, custom-pool-for-parallel-streams, common-pool-tuning, parallel-array-operations]
mentions: [spliterator, parallel-evaluation-internals, fork-join-pool, amdahls-law, concurrency-vs-parallelism, race-condition, reduction-laws, encounter-order, sorted-distinct-limit, stateful-barriers, concurrent-collectors, virtual-threads, gatherers-mapconcurrent, async-variants-and-threads, jmh-benchmarking, benchmarking-pitfalls, prefix-sums]
prerequisites: [spliterator, parallel-evaluation-internals, reduction-laws, encounter-order, race-condition]
merged_from: []
---

Every stream can run in parallel. Call `parallel()` on a stream, or `parallelStream()` on a collection, and the same pipeline runs on several cores. On the right problem this gives a speed-up close to the number of cores for one extra word of code. On the wrong problem the pipeline becomes slower, and sometimes its answer becomes wrong. This chapter explains how to tell the two cases apart, and it backs each claim with a measurement.

**Prerequisites:** [Inside java.util.stream](/stream-internals#parallel) for spliterators and how a pipeline is split into leaves, [terminal operations](/stream-terminal-operations#laws) for the laws a reduction must obey, and [synchronization](/synchronization#read-modify-write) for why two threads that update one variable lose updates.

## How a parallel stream runs {#how-parallel}

A parallel stream does three things. It splits its source into pieces with the spliterator's `trySplit`, it runs each piece through the ordinary sequential pipeline as a task on the common fork/join pool, and it combines the partial results. A sum adds the partial sums, and `toList` joins the partial lists in encounter order. Figure 1 shows the shape for a sum of the numbers 1 to 8 split into four pieces.

![A tree with the range 1 to 8 at the top. It splits into 1 to 4 and 5 to 8, and each of those splits again into two pieces of two numbers: 1 and 2, 3 and 4, 5 and 6, 7 and 8. Each piece is summed by a thread: main sums 1 and 2 to 3, worker 1 sums 3 and 4 to 7, worker 2 sums 5 and 6 to 11, worker 3 sums 7 and 8 to 15. Below, the partial sums are combined pairwise: 3 plus 7 is 10, 11 plus 15 is 26, and 10 plus 26 is 36.](figures/fork-join.svg)

*Figure 1. A parallel sum splits the source, sums each piece on some thread, then combines the partial sums pairwise.*

The pool is a `ForkJoinPool` (Java 7), a thread pool built for tasks that split into subtasks; its home is [java.util.concurrent](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#forkjoin). Each worker thread keeps its own queue of tasks. A task that splits pushes one half onto its worker's queue and keeps working on the other half, and a worker whose queue is empty steals a task from another worker's queue. Work stealing lets pieces of unequal cost balance out, and the Mandelbrot case study below depends on it.

The stream does not cut the input into one piece per thread. It computes a target piece size, the estimated number of elements divided by four times the pool's parallelism, and keeps halving until no piece is larger than that. For a million elements in a pool of parallelism 4 the target is 62,500, and the range halves four times into 16 pieces of exactly that size. [Inside java.util.stream](/stream-internals#parallel) traces this tree step by step.

The program below records which threads take part in a parallel sum. Thread names end in a number that changes from run to run, so the lambda replaces the trailing digits with N before it adds the name to a concurrent set.

```java id="how-src"
        Set<String> threads = ConcurrentHashMap.newKeySet();
        long sum = IntStream.range(0, 1_000_000)
                .parallel()
                .peek(i -> threads.add(Thread.currentThread().getName()
                        .replaceAll("\\d+$", "N")))
                .asLongStream()
                .sum();
```

It prints the sum, 499999500000, and two names, `ForkJoinPool.commonPool-worker-N` and `main`. The calling thread is a worker too: while the pool's threads run some pieces, `main` runs pieces of its own instead of waiting for the result. By default the common pool has one thread fewer than the machine has processors, and at least one, so together with the caller a parallel stream uses as many threads as there are processors.

The common pool is shared by the whole JVM. Every parallel stream uses it, and so does every `CompletableFuture` stage started without an executor ([CompletableFuture](/completablefuture-async-pipelines#threads)). A long parallel computation on a server therefore slows down unrelated requests that need the same pool. The sections on custom pools and on tuning return to this problem.

<Quiz id="q1" />

## When parallel pays off: the N × Q model {#nq-model}

Splitting the source, scheduling tasks, waking threads and combining results cost time whether the pipeline does much work or little. Parallelism pays only when the work it shares out is larger than this fixed cost. Doug Lea, the author of the fork/join framework, puts it as a rule of thumb. Let N be the number of elements and Q the cost of processing one element. Parallelism can pay off only when N × Q, the sequential running time, is large: roughly 100 microseconds or more, within a factor of ten either way.

- Summing a thousand integers has N small and Q tiny. Parallel is slower.
- Rendering a thousand images has N small and Q huge. Parallel wins.
- Summing a hundred million integers has N huge and Q tiny. Parallel can win, if the source splits well.

A simple model makes the rule concrete. Suppose a parallel run costs a fixed $c$ microseconds plus the sequential work shared among $P$ threads:

$$
T_{\text{par}} = c + \frac{NQ}{P}.
$$

Take $c = 20$ µs and $P = 8$. A pipeline over 1,000 elements at 0.01 µs each does 10 µs of work sequentially. In parallel it takes $20 + 1.25 = 21.25$ µs, about twice as long. With 100,000 elements the sequential time is 1,000 µs and the parallel time $20 + 125 = 145$ µs, nearly 7 times faster. Parallel wins exactly when $NQ > c + NQ/P$, that is, when

$$
NQ > \frac{cP}{P-1} = \frac{20 \cdot 8}{7} \approx 23 \text{ µs}.
$$

Figure 2 shows the same pattern measured on a laptop, for N from 100 to a million and two costs per element: squaring a number, and a loop of a hundred arithmetic steps. Where the sequential work takes less than about 12 µs, the parallel version is 2 to 240 times slower. Where it takes half a millisecond or more, the parallel version is 4 to 7 times faster.

![A grid with three rows and two columns. Rows are N = 100, N = 10,000 and N = 1,000,000; columns are a cheap element (x times x) and a costly element (100 steps). Cells compare the parallel stream with the sequential one. N = 100: cheap 240 times slower, costly 2.1 times slower. N = 10,000: cheap 4.2 times slower, costly 5.4 times faster. N = 1,000,000: cheap 4.2 times faster, costly 7.2 times faster. Slower cells are shaded red and faster cells green.](figures/nq-grid.svg)

*Figure 2. Parallel versus sequential for growing N and two costs per element, measured with JMH on one laptop.*

The model has a ceiling as well. Whatever part of a computation stays sequential, such as the first split at the top of the tree or the final combine, limits the speed-up however many threads join in. This is Amdahl's law, derived in [the CPU performance equation](/the-cpu-performance-equation#amdahl-multicore). With 8 threads and a sequential share of 10%, the speed-up is at most $1/(0.1 + 0.9/8) \approx 4.7$.

A large N × Q is necessary, and three properties of the pipeline decide the rest.

- **The source.** It must split cheaply and evenly. The next section compares sources.
- **The operations.** Stateless operations such as `filter` and `map` parallelize well. On an ordered stream, `sorted`, `distinct` and `limit` are barriers that buffer or coordinate ([intermediate operations](/stream-intermediate-operations#barrier-cost)).
- **The terminal operation.** Combining must be cheap. Adding two partial sums costs almost nothing, while merging two large maps can cost as much as building them. In a measured report that grouped two million postings by account, a parallel `groupingBy` was about 5 times faster than the sequential one with 20 accounts, and barely faster with 20,000 accounts, where the shared map of `groupingByConcurrent` won by more than a factor of 2 ([concurrent collectors](/collectors-in-depth#concurrent)).

**Problem.** Use the model with $c = 20$ µs and $P = 8$. Estimate the speed-up for rendering 100 images that take 100 µs each. Then find the smallest sequential time $NQ$ at which a parallel run with $P = 4$ threads breaks even.

> [!SOLUTION] Show solution
>
> 1. The sequential time is $NQ = 100 \cdot 100 = 10\,000$ µs.
> 2. The parallel time is
>
>    $$
>    T_{\text{par}} = 20 + \frac{10\,000}{8} = 1270 \text{ µs}.
>    $$
>
> 3. The speed-up is $10\,000 / 1270 \approx 7.9$, close to the 8 threads because the fixed cost is small next to the work.
> 4. With $P = 4$, parallel breaks even when $NQ = c + NQ/4$, so
>
>    $$
>    NQ = \frac{cP}{P-1} = \frac{20 \cdot 4}{3} \approx 26.7 \text{ µs}.
>    $$

<Quiz id="q2" />

## Sources that split and sources that do not {#sources}

An array or an `ArrayList` splits in constant time. The two halves are index ranges, so splitting a piece of 1,000 elements gives elements 0 to 499 and 500 to 999 without touching any element. `IntStream.range` and `LongStream.range` split the same way. These sources also know the exact size of every piece (the spliterator [characteristics](/stream-internals#characteristics) `SIZED` and `SUBSIZED`), so `toArray` and `toList` can [write each piece straight into its own slot](/stream-internals#parallel-collect) of the result.

A `LinkedList` has no index. To split it, its spliterator walks the list from the front, copies a batch of elements into an array and hands the array off as the new piece: 1,024 elements the first time, and 1,024 more on each later split. `Stream.iterate(0, x -> x + 1)` is worse, because each element is computed from the one before it, so no thread can start in the middle. The JDK splits it the same way, by computing a prefix and copying it into an array, and the copying costs about as much as the work it was meant to share. Every source built from an `Iterator` behaves like this ([bridging from iterators](/streams-everywhere#bridge)). Hash-based sets and maps split their bucket table into halves, which is cheap, but the halves can hold unequal numbers of elements, because elements fill the buckets unevenly. A `TreeMap` or `TreeSet` splits at the root of its tree, which gives roughly equal halves.

![Three rows. Top, an array of eight cells, 0 to 7, split in one step into the index ranges 0 to 3 and 4 to 7. Middle, a linked list of eight nodes joined by arrows; to split, a thread walks from the head and copies the first nodes into a separate batch array. Bottom, Stream.iterate: each element is computed from the previous one, x0 to x1 to x2 and so on, so the first elements must be computed one by one and copied into a batch before any second thread can start.](figures/sources.svg)

*Figure 3. An array splits by arithmetic on indexes; a linked list and Stream.iterate must be walked and copied.*

From best to worst for parallel work:

- **Splits well:** arrays, `ArrayList`, `IntStream.range` and `LongStream.range`.
- **Splits, but less evenly:** `HashSet`, `HashMap`, `TreeSet`, `TreeMap` and `ConcurrentHashMap`.
- **Splits badly:** `LinkedList`, `Stream.iterate`, and sources that come from an iterator, such as `BufferedReader.lines()`.

Measured on a million elements, the same pipeline ran about 4 times faster in parallel over an `ArrayList` and about 5 times faster over a range, while over a `LinkedList` and over `Stream.iterate` the parallel version was slower than the sequential one (the iterate pipeline also needs `limit`, whose ordered version adds the cost described in the next section). Before reaching for `parallel()`, look at the source.

> [!REALRUN] On a real machine
>
> These numbers were measured with [JMH](/performance-of-modern-java#jmh) (Java Microbenchmark Harness) on an Apple M3 Pro under JDK 25.0.4: 3 forks, 3 warm-up iterations of 1 s, then 5 measured iterations of 1 s each, average time per call. JMH runs each benchmark in a fresh JVM, warms it up until the JIT compiler has done its work, and keeps the result alive so the compiler cannot delete the computation.
>
> **The threshold.** A loop, a sequential stream and a parallel stream sum $f(i)$ for $i < N$, where the cheap $f$ squares $i$ and the costly one runs a hundred steps of hashing arithmetic. Times in microseconds per call:
>
> | N | cost | loop | sequential | parallel |
> |---|---|---|---|---|
> | 100 | cheap | 0.0342 | 0.0763 | 18.38 |
> | 100 | costly | 11.22 | 11.60 | 23.88 |
> | 10,000 | cheap | 5.30 | 5.38 | 22.51 |
> | 10,000 | costly | 1155 | 1152 | 214.8 |
> | 1,000,000 | cheap | 531.0 | 532.2 | 126.5 |
> | 1,000,000 | costly | 115336 | 115915 | 16118 |
>
> A nearly empty parallel pipeline costs about 18 µs here, the $c$ of the model. The cheap element costs about 0.53 ns per element sequentially for the largest N, and the costly one about 116 ns.
>
> ```java id="threshold-src"
>     @Benchmark
>     public long loop() {
>         long sum = 0;
>         for (int i = 0; i < n; i++) {
>             sum += f.applyAsInt(i);
>         }
>         return sum;
>     }
>
>     @Benchmark
>     public long sequential() {
>         return IntStream.range(0, n).map(f).asLongStream().sum();
>     }
>
>     @Benchmark
>     public long parallel() {
>         return IntStream.range(0, n).parallel()
>                 .map(f).asLongStream().sum();
>     }
> ```
>
> **The sources.** A million boxed integers, each mapped to $x^2 \bmod 1\,000\,003$ and summed, in milliseconds per call:
>
> | source | sequential | parallel |
> |---|---|---|
> | `ArrayList` | 0.777 | 0.187 |
> | `LinkedList` | 1.896 | 2.286 |
> | `Stream.iterate(...).limit(n)` | 3.495 | 3.688 |
> | `IntStream.range(...).boxed()` | 2.366 | 0.456 |
>
> **The grouping.** Two million postings grouped by account with `summingLong`, in milliseconds per call, sequentially and in parallel with `groupingBy`, and in parallel with `groupingByConcurrent`:
>
> | accounts | sequential | parallel | concurrent |
> |---|---|---|---|
> | 20 | 23.34 | 4.56 | 58.49 |
> | 20,000 | 54.37 | 45.39 | 18.51 |
>
> With 20 accounts every thread updates the same 20 entries of the shared concurrent map and the threads contend for them; with 20,000 accounts, merging large per-thread maps dominates and sharing one map wins.
>
> A single run timed with `System.currentTimeMillis()`, the way many tutorials compare sequential and parallel code, measures none of this. The first run of a pipeline also pays for class loading, JIT compilation and starting the common pool's threads, the clock ticks in whole milliseconds, and whichever version runs first is penalized. [Profiling](/profiling-for-performance-tuning-in-c#benchmark-pitfalls) lists the same traps for C.

<Quiz id="q3" />

## What encounter order costs {#ordering}

A parallel stream keeps the encounter order wherever the result depends on it. `toList` returns elements in source order, `findFirst` returns the first match in that order, and `limit(10)` takes the first ten elements. Keeping that promise costs time, because threads must buffer results or wait for the pieces to their left. When the order does not matter, the pipeline should say so.

```java id="ordering-src"
        List<Integer> data = IntStream.range(0, 1_000).boxed().toList();
        int first = data.parallelStream()
                .filter(x -> x % 7 == 3)
                .findFirst().orElseThrow();       // always 3
        int any = data.parallelStream()
                .filter(x -> x % 7 == 3)
                .findAny().orElseThrow();         // some match
        List<Integer> ordered = data.parallelStream()
                .map(x -> x * 2)
                .toList();                     // encounter order kept
        long distinct = data.parallelStream()
                .map(x -> x % 100)
                .unordered()                      // order not needed
                .distinct()
                .count();
```

The program prints 3 for `first`, true for the check that `any` leaves remainder 3 when divided by 7, the list [0, 2, 4, 6, 8] for the first five elements of `ordered`, and 100 for the number of distinct remainders. `findFirst` must return 3 even if another thread found 10 or 17 earlier, so it waits until every piece to the left of a match has reported that it holds none. `findAny` returns whichever match some thread finds first, so it can stop sooner, and different runs may return different elements. `unordered()` removes the promise from the stream. Then `distinct` may keep any one copy of each value, and `limit(n)` may take any n elements ([distinct and sorted](/stream-intermediate-operations#distinct-sorted), [limit and skip](/stream-intermediate-operations#limit-skip)).

`forEach` on a parallel stream calls its action as elements become available, in no particular order and from several threads at once. `forEachOrdered` keeps encounter order and gives up much of the parallelism to do so. Collecting with `toList` or `collect` keeps the order at little cost, because each piece builds its own partial result and the pieces are joined left to right.

A classic interview question asks why `limit(10)` can be slower in parallel than sequentially on an ordered stream. A sequential stream stops after ten elements. A parallel stream has threads working on pieces all over the source, and it must still return the first ten in encounter order, so it buffers what the pieces produce and tracks how many elements lie to the left of each piece, then throws most of that work away. On an unordered stream any ten elements will do, and the cost disappears. `skip` has the same problem ([limit and skip](/stream-intermediate-operations#limit-skip)).

<Quiz id="q4" />

## Correctness: no shared mutable state {#shared-state}

A sequential pipeline with side effects is bad style, and a parallel one is a bug. The classic mistake collects results into a list that lives outside the stream:

```java id="side-src"
    static List<Integer> unsafe() {
        List<Integer> evens = new ArrayList<>();   // not thread-safe
        IntStream.range(0, 100_000).parallel()
                .filter(i -> i % 2 == 0)
                .forEach(evens::add);                  // data race!
        return evens;
    }
    static List<Integer> safe() {
        return IntStream.range(0, 100_000).parallel()
                .filter(i -> i % 2 == 0)
                .boxed()
                .toList();                      // the stream builds it
    }
```

`ArrayList.add` is not thread-safe. It reads the current size, stores the element at that index and writes back the size plus one, and the three steps are not atomic, a read-modify-write race of the kind [synchronization](/synchronization#read-modify-write) analyses and [Java threads](/introduction-to-multithreading-in-java#race) demonstrates with a shared counter. Figure 4 shows two threads interleaving: both read size 5, both store at index 5, and both write size 6, so one of the two elements is lost. When the internal array fills up and one thread replaces it with a larger one, another thread can combine the new, larger size with the old, shorter array and write past its end, which throws `ArrayIndexOutOfBoundsException`. So the unsafe list sometimes holds fewer than 50,000 elements, sometimes contains `null` entries, sometimes the call throws, and sometimes, by luck, the result is right. Which of these happens changes from run to run, so the program prints only the safe result.

![Two threads, A and B, each adding one element to the same ArrayList whose size is 5. Time runs downward in four steps. Step 1: A reads size 5 and B reads size 5. Step 2: A stores its element at index 5. Step 3: B stores its element at index 5, overwriting A's element. Step 4: A writes size 6 and B writes size 6. Result: the list has size 6, holds B's element at index 5, and A's element is lost.](figures/race.svg)

*Figure 4. Two unsynchronized calls of add can both use index 5, and one element disappears.*

The exception people often expect, `ConcurrentModificationException`, is not among the outcomes. That exception comes from an iterator that notices its collection changed underneath it. Nothing iterates over `evens` here, and `ArrayList` makes no attempt to detect concurrent calls of `add`.

Wrapping the list in `Collections.synchronizedList` would make the code correct and slow, since every element then waits for one lock. The right fix lets the stream build the list. `safe()` returns all 50,000 even numbers on every run, in order, because each piece fills its own partial list and the stream joins the partial lists. The same fix applies to a `StringBuilder` filled by `forEach`, a counter kept in a one-element array, or a `HashMap` updated from a lambda: replace the side effect with `collect`, `reduce`, `count` or `sum`.

The second rule concerns reductions. A parallel `reduce(identity, op)` starts every piece from the identity and combines the partial results with `op`. The result equals the sequential one only if the identity really is an identity, so that `op(identity, x)` equals `x`, and `op` is associative, so that `op(op(a, b), c)` equals `op(a, op(b, c))`. [Terminal operations](/stream-terminal-operations#laws) states these laws, and parallel execution is where breaking them shows. The program below compares a sequential and a parallel reduction of the numbers 1 to 1,000 for three choices.

```java title="ReductionLaws.java"
import java.util.function.IntBinaryOperator;
import java.util.stream.IntStream;

public class ReductionLaws {
    static void compare(String label, int identity, IntBinaryOperator op) {
        int sequential = IntStream.rangeClosed(1, 1000)
                .reduce(identity, op);
        int parallel = IntStream.rangeClosed(1, 1000).parallel()
                .reduce(identity, op);
        System.out.println(label + ": sequential " + sequential
                + ", parallel agrees: " + (sequential == parallel));
    }

    public static void main(String[] args) {
        compare("sum from 0", 0, Integer::sum);       // a true identity
        compare("sum from 10", 10, Integer::sum);     // 10 is no identity
        compare("subtraction", 0, (a, b) -> a - b);   // not associative
    }
}
```

```text output-of="ReductionLaws"
sum from 0: sequential 500500, parallel agrees: true
sum from 10: sequential 500510, parallel agrees: false
subtraction: sequential -500500, parallel agrees: false
```

The sum from 0 agrees. Starting the sum at 10 adds 10 once sequentially, but in parallel every piece starts from its own 10, so a split into 16 pieces gives 500,660. Subtraction is not associative: $(10 - 5) - 2 = 3$ but $10 - (5 - 2) = 7$, so the parallel result depends on where the range was split. The program prints only whether the results agree, because the parallel values depend on the number of processors. A custom collector needs a correct combiner for the same reason ([testing a collector](/custom-collectors#testing)). Code that is merely bad style when it runs sequentially becomes wrong when it runs in parallel.

<Quiz id="q5" />

## Running in a custom pool {#custom-pool}

A parallel stream runs its tasks in the fork/join pool of the thread that starts it. From an ordinary thread that is the common pool. From inside a task of another `ForkJoinPool` it is that pool. Submitting the whole pipeline as a task to a pool of your own therefore isolates it from the common pool and limits its parallelism:

```java id="custom-src"
        try (ForkJoinPool pool = new ForkJoinPool(2)) {
            long sum = pool.submit(() ->
                    LongStream.rangeClosed(1, 1_000_000)
                              .parallel()
                              .sum()).get();
            System.out.println(sum);
        }
```

It prints 500000500000. The stream also sizes its pieces from the pool it runs in: with parallelism 2 the target is a million divided by 8, so the range is cut into 8 pieces of 125,000 elements, and at most two threads of the pool work on them.

This technique works and is widely used, but it relies on an implementation detail: the stream documentation does not promise which pool a parallel stream uses. Keep it for isolating a long computation from the rest of an application, and use an ordinary executor for work that is concurrent rather than parallel ([concurrency and parallelism](/synchronization#concurrency-vs-parallelism) are different things). Since Java 19, `ForkJoinPool` is `AutoCloseable`, and `close` waits for the submitted tasks to finish before it shuts the pool down, so try-with-resources cleans up. In older code, call `shutdown()` in a `finally` block.

## Parallel streams and virtual threads {#virtual-threads}

Parallel streams and virtual threads solve different problems. A parallel stream speeds up computation by keeping several cores busy. It performs badly when the work waits, because a common-pool worker blocked on a network call is a core doing nothing, and the pool has only about one thread per core. Virtual threads, final in Java 21, make waiting cheap: thousands of blocked virtual threads cost little memory and occupy no core while they wait ([virtual threads](/java-virtual-threads)).

Consider 100 remote calls that each wait 50 ms, on a machine with 8 processors. A parallel stream has 8 threads, the 7 workers of the common pool and the caller, so the calls run in about $\lceil 100/8 \rceil = 13$ rounds, roughly 650 ms. On virtual threads all 100 calls can wait at the same time, and the whole batch takes about 50 ms.

- CPU-bound work on large, splittable data calls for a parallel stream.
- I/O-bound work, such as remote calls, database queries or file reads, calls for virtual threads, for example through `Gatherers.mapConcurrent` (Java 24), which runs a function on virtual threads with a limit on how many run at once ([mapConcurrent](/stream-gatherers#map-concurrent), examined further in [streams on virtual threads](/java-virtual-threads#mapconcurrent)).
- Small data of either kind calls for a sequential stream.

## Case study: the Mandelbrot set {#mandelbrot}

The earlier sections mostly said when not to go parallel. This section takes a problem that satisfies every rule and measures the result. The Mandelbrot set is the set of points $c$ of the complex plane for which iterating $z \mapsto z^2 + c$ from $z = 0$ never leaves the disc of radius 2. To draw it, each pixel is mapped to a point $c$, and a function `escape` counts the iterations until $z$ leaves the disc, stopping at a maximum. With $z = x + iy$ and $c = c_x + i c_y$, one step computes the new real part $x^2 - y^2 + c_x$ and the new imaginary part $2xy + c_y$.

Check the problem against the rules. N × Q is large, because each pixel costs up to the maximum number of iterations and an image has thousands of pixels. The pixels are independent, so there is no shared mutable state, and `escape` is a pure function, so the parallel image must equal the sequential one. The natural source, a range of row indexes, splits perfectly. Combining is trivial, because `toList` keeps the rows in encounter order. Each element of the stream is one row, rendered as characters:

```java id="mandel-src"
    static String row(int r, int width, int height, int max) {
        double cy = -1.2 + 2.4 * r / (height - 1);
        StringBuilder line = new StringBuilder(width);
        for (int c = 0; c < width; c++) {
            double cx = -2.1 + 3.0 * c / (width - 1);
            int n = escape(cx, cy, max);
            line.append(n == max ? '@'
                    : SHADES.charAt(Math.min(n / 2, 8)));
        }
        return line.toString();
    }
    public static List<String> render(int width, int height,
            int max, boolean parallel) {
        IntStream rows = IntStream.range(0, height);
        return (parallel ? rows.parallel() : rows)
                .mapToObj(r -> row(r, width, height, max))
                .toList();
    }
```

Its `main` method renders a 64 × 21 image in parallel, prints it, checks that the sequential rendering is identical, and then prints the work spent on each quarter of the rows of a taller image (the full program is below).

```text id="mandel-out" output-of="mandelbrot"
           .....................................................
         ........................::::::-==-:::::................
        .....................::::::::::-=+#+--:::::.............
      ....................::::::::::--*######=-::::::...........
     ..................::::::::------=+#@@@@#==-----:::.........
     ...............:::::::::--=%@###@@@@@@@@@@@#+#%#-::........
    ............::::::::::---=#%#@@@@@@@@@@@@@@@@@#*=-:::.......
   ......:::::::-=+=-=#+=--==##@@@@@@@@@@@@@@@@@@@@@##=:::......
   ..::::::::::---=#@#@@@##**@@@@@@@@@@@@@@@@@@@@@@@@*-:::......
   :::::::----=*+*#@@@@@@@@@#@@@@@@@@@@@@@@@@@@@@@@@%-:::::.....
   @@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@#+--:::::.....
   :::::::----=*+*#@@@@@@@@@#@@@@@@@@@@@@@@@@@@@@@@@%-:::::.....
   ..::::::::::---=#@#@@@##**@@@@@@@@@@@@@@@@@@@@@@@@*-:::......
   ......:::::::-=+=-=#+=--==##@@@@@@@@@@@@@@@@@@@@@##=:::......
    ............::::::::::---=#%#@@@@@@@@@@@@@@@@@#*=-:::.......
     ...............:::::::::--=%@###@@@@@@@@@@@#+#%#-::........
     ..................::::::::------=+#@@@@#==-----:::.........
      ....................::::::::::--*######=-::::::...........
        .....................::::::::::-=+#+--:::::.............
         ........................::::::-==-:::::................
           .....................................................
parallel equals sequential: true
iterations per quarter of the rows: [64027, 528894, 528894, 64027]
```

<details><summary>Full program</summary>

```java id="mandel-full"
package vf.ch20;

import java.util.List;
import java.util.stream.Collectors;
import java.util.stream.IntStream;

public class Mandelbrot {

    /** Iterations until z escapes the radius-2 disc, at most max. */
    static int escape(double cx, double cy, int max) {
        double x = 0, y = 0;
        int n = 0;
        while (n < max && x * x + y * y <= 4) {
            double t = x * x - y * y + cx;
            y = 2 * x * y + cy;
            x = t;
            n++;
        }
        return n;
    }

    static final String SHADES = " .:-=+*%#";

    static String row(int r, int width, int height, int max) {
        double cy = -1.2 + 2.4 * r / (height - 1);
        StringBuilder line = new StringBuilder(width);
        for (int c = 0; c < width; c++) {
            double cx = -2.1 + 3.0 * c / (width - 1);
            int n = escape(cx, cy, max);
            line.append(n == max ? '@'
                    : SHADES.charAt(Math.min(n / 2, 8)));
        }
        return line.toString();
    }

    public static List<String> render(int width, int height,
            int max, boolean parallel) {
        IntStream rows = IntStream.range(0, height);
        return (parallel ? rows.parallel() : rows)
                .mapToObj(r -> row(r, width, height, max))
                .toList();
    }

    /** Total iterations spent on each quarter of the rows. */
    static List<Long> workPerQuarter(int width, int height, int max) {
        return IntStream.range(0, height).boxed()
                .collect(Collectors.groupingBy(
                        r -> 4 * r / height,
                        Collectors.summingLong(r -> IntStream
                                .range(0, width)
                                .map(c -> escape(
                                        -2.1 + 3.0 * c / (width - 1),
                                        -1.2 + 2.4 * r / (height - 1),
                                        max))
                                .asLongStream().sum())))
                .values().stream().toList();
    }

    public static void main(String[] args) {
        List<String> image = render(64, 21, 200, true);
        image.forEach(l -> System.out.println(l.stripTrailing()));
        System.out.println("parallel equals sequential: "
                + image.equals(render(64, 21, 200, false)));
        System.out.println("iterations per quarter of the rows: "
                + workPerQuarter(64, 400, 200));
    }
}
```

</details>

An `@` marks a point that survived all 200 iterations and is taken to be inside the set; the other characters, from a blank through `.` and `:` to `#`, show how long a point lasted before it escaped. The picture is identical in parallel and sequentially, as purity promised.

The last line shows the one difficulty of this problem: the work is badly unbalanced. The program also renders a taller image of 64 × 400 pixels and adds up the iterations spent on each quarter of its rows. Points inside the set run to the maximum and points far outside escape at once, so the two middle quarters cost 528,894 iterations each and the two outer quarters 64,027 each, more than 8 times less. Figure 5 draws the four quarters to scale.

![A bar chart of the iterations spent on each quarter of the rows of a 64 by 400 Mandelbrot image. Quarter 1: 64,027. Quarter 2: 528,894. Quarter 3: 528,894. Quarter 4: 64,027. The middle bars are about eight times as tall as the outer ones. A note says that with one band per thread, the run lasts as long as a middle band, so the speed-up is at most 2.24.](figures/mandelbrot-work.svg)

*Figure 5. Iterations per quarter of the rows. The middle quarters hold almost all the work.*

A hand-written solution that gives each of four threads one equal band of rows would leave the threads with the outer bands idle for most of the run. Such a run lasts as long as its most expensive band, so its speed-up is at most the total work divided by the work of the largest band:

$$
\frac{2 \cdot (64\,027 + 528\,894)}{528\,894} \approx 2.24.
$$

More cores do not raise this bound, because the largest band does not get any smaller. The parallel stream avoids the trap through the fork/join design of the first section. It cuts the rows into about four pieces per thread, and a thread that finishes its pieces steals unstarted ones from busier threads, so the expensive middle rows end up shared among all the threads.

> [!REALRUN] On a real machine
>
> A JMH benchmark (same Apple M3 Pro, JDK 25 and settings as above) renders square images of 100 × 100 and 1000 × 1000 pixels with at most 1,000 iterations per pixel, in three versions: sequential, rows in parallel as above, and four equal bands of rows with one task each, which is what a hand-written "one slice per core" solution does on four cores:
>
> ```java id="bands-src"
>     /** Four equal bands of rows, one task each. */
>     @Benchmark
>     public List<int[]> bands() {
>         int band = (size + 3) / 4;
>         return IntStream.range(0, 4).parallel()
>                 .mapToObj(b -> IntStream
>                         .range(b * band, Math.min(size, (b + 1) * band))
>                         .mapToObj(this::row).toList())
>                 .flatMap(List::stream)
>                 .toList();
>     }
> ```
>
> Milliseconds per image:
>
> | size | sequential | bands | rows |
> |---|---|---|---|
> | 100 | 5.538 | 2.634 | 0.904 |
> | 1000 | 550.7 | 263.2 | 78.59 |
>
> For the large image the row-parallel version is 7.0 times faster than the sequential one, and the band version only 2.09 times. For the 100 × 100 image the four bands hold 77,023, 974,592, 974,592 and 77,023 iterations, which caps the band version at 2.16; it reaches 2.10. The row version gains 6.1 times on the small image, less than on the large one, because the fixed cost of splitting and scheduling weighs more when there is a hundred times less work. The band version gains the same on both sizes, since its limit is the imbalance, and the imbalance does not depend on the size.

<Quiz id="q6" />

## Tuning the common pool {#tuning}

The common pool reads four system properties when it is created, and never again. Their names all start with `java.util.concurrent.ForkJoinPool.common` followed by a dot and one of these suffixes:

- `parallelism`: the number of worker threads, by default one fewer than the number of available processors, and at least one.
- `threadFactory`: the class name of a factory for its worker threads.
- `exceptionHandler`: the class name of a handler for exceptions that its workers do not catch.
- `maximumSpares`: how many extra threads the pool may create to keep its parallelism while some workers are blocked (default 256).

They are normally set on the command line with a `-D` option, because by the time `main` runs, some library may already have used the pool. A program can set one itself only if nothing has touched `ForkJoinPool` yet. The first program below sets the parallelism to 3 on its very first line and prints `common pool parallelism: 3`.

Since Java 19, `setParallelism` changes the parallelism of a running pool, including the common pool, and the `ForkJoinPool` documentation now recommends it over the property. The two do not mix: once the property has fixed the common pool's size, `setParallelism` refuses with an `UnsupportedOperationException` whose message is "Cannot override System property", which is the second line the first program prints. On a pool of your own the method simply works and returns the previous value. The second program creates a pool of 4, shrinks it to 2, prints `was 4, now 2`, and still computes the sum 500000500000.

<details><summary>The two programs and their output</summary>

```java id="preset-src"
        // Must run before anything touches ForkJoinPool:
        System.setProperty(
                "java.util.concurrent.ForkJoinPool.common.parallelism",
                "3");
        System.out.println("common pool parallelism: "
                + ForkJoinPool.getCommonPoolParallelism());
        try {
            ForkJoinPool.commonPool().setParallelism(2);
        } catch (UnsupportedOperationException e) {
            System.out.println("setParallelism: " + e.getMessage());
        }
```

```text id="preset-out" output-of="preset"
common pool parallelism: 3
setParallelism: Cannot override System property
```

```java id="tuning-src"
        try (ForkJoinPool pool = new ForkJoinPool(4)) {
            System.out.println("parallelism: " + pool.getParallelism());
            int previous = pool.setParallelism(2);
            System.out.println("was " + previous + ", now "
                    + pool.getParallelism());
            long sum = pool.submit(() -> LongStream
                    .rangeClosed(1, 1_000_000).parallel().sum()).get();
            System.out.println("sum: " + sum);
        }
```

```text id="tuning-out" output-of="tuning"
parallelism: 4
was 4, now 2
sum: 500000500000
```

</details>

Three cautions apply before you turn any of these knobs.

- **The common pool is global.** Its size affects every parallel stream, every `CompletableFuture` without an executor and every library that uses the pool. To limit one pipeline, use a pool of your own.
- **Splitting is decided separately.** A stream started from an ordinary thread takes its target piece count from a value that the stream classes compute once, from the common pool's parallelism at that moment. Calling `setParallelism` on the common pool later changes how many threads run the pieces, but not how many pieces there are. A stream started inside a pool of your own reads that pool's current parallelism, as in the second program.
- **More threads do not help CPU-bound work.** A pool larger than the number of cores only adds switching between threads. If the work waits, the remedy is virtual threads, as the section on [virtual threads](#virtual-threads) explained.

<Quiz id="q7" />

## Parallel array operations {#arrays}

When the data is already in an array and the result belongs in one, three families of methods in `java.util.Arrays`, all present since Java 8, do the parallel work in place, without a pipeline of your own and without boxing. Each is overloaded for primitive and object arrays.

`parallelPrefix` replaces every element with the combination of all the elements up to and including it. This operation is called a scan or prefix sum, and it turns account movements into running balances: the movements 5000, −1200, −300, 2500, −4000 and 800 become the balances 5000, 3800, 3500, 6000, 2000 and 2800. A scan works with any associative operator. A running maximum is a scan with `Math::max`, and its result is always sorted.

`parallelSetAll` computes each element from its index, so `parallelSetAll(squares, i -> i * i)` fills an array of 10 with 0, 1, 4 and so on up to 81. In the JDK source this method is literally a parallel stream, a parallel `forEach` over `IntStream.range(0, n)`. That is safe, although `forEach` has a side effect, because every index writes a different element.

`parallelSort` sorts in place. For `int`, `long`, `float` and `double` arrays it runs a parallel version of the dual-pivot quicksort that `Arrays.sort` uses, once the array is longer than 4,096 elements and the common pool has more than one thread; `byte`, `short` and `char` arrays are sorted sequentially, exactly as `Arrays.sort` sorts them. For objects it runs a parallel merge sort that is stable, like `Arrays.sort` for objects, and it falls back to the sequential sort for 8,192 elements or fewer. A parallel `sorted()` ends up in the same place, since it collects the elements into an array and calls `Arrays.parallelSort` on it. The program below checks that both agree with `Arrays.sort` on a million random integers.

<details><summary>Full program and its output</summary>

```java id="arrays-src"
package vf.ch20;

import java.util.Arrays;
import java.util.Random;
import java.util.stream.IntStream;

public class ArraysParallel {

    public static void main(String[] args) {
        long[] movements = {5_000, -1_200, -300, 2_500, -4_000, 800};
        long[] balances = movements.clone();
        Arrays.parallelPrefix(balances, Long::sum);
        System.out.println(Arrays.toString(balances));

        int[] squares = new int[10];
        Arrays.parallelSetAll(squares, i -> i * i);
        System.out.println(Arrays.toString(squares));

        int[] data = new Random(42).ints(1_000_000).toArray();
        int[] bySort = data.clone();
        int[] byParallelSort = data.clone();
        int[] byStream = IntStream.of(data).parallel()
                .sorted().toArray();
        Arrays.sort(bySort);
        Arrays.parallelSort(byParallelSort);
        System.out.println("parallelSort agrees: "
                + Arrays.equals(bySort, byParallelSort));
        System.out.println("parallel sorted() agrees: "
                + Arrays.equals(bySort, byStream));

        long[] running = new Random(7).longs(1_000_000, -100, 100)
                .toArray();
        Arrays.parallelPrefix(running, Math::max);
        System.out.println("running max at the end: "
                + running[running.length - 1] + ", sorted: "
                + IntStream.range(1, running.length).allMatch(
                        i -> running[i - 1] <= running[i]));
    }
}
```

```text id="arrays-out" output-of="arrays"
[5000, 3800, 3500, 6000, 2000, 2800]
[0, 1, 4, 9, 16, 25, 36, 49, 64, 81]
parallelSort agrees: true
parallel sorted() agrees: true
running max at the end: 99, sorted: true
```

</details>

> [!WARNING]
> `parallelPrefix` cuts the array into segments, scans each segment, and then combines the segment totals with the same operator. It groups the operations differently from a left-to-right loop. For an associative operator such as `+`, `max` or string concatenation the grouping does not matter. Floating-point `+` is the exception: rounding makes `(a + b) + c` and `a + (b + c)` differ in the last bits, so a parallel scan or reduce over `double` values can differ slightly from the loop. For subtraction, or for the average of two values, the grouping matters, and the result differs from the sequential loop without any error.

Prefer these methods when the input is an array and the result is the same array: they need no pipeline of your own, write in place and never box. Prefer a parallel stream when the computation has several stages, filters elements, changes the element type, or produces something other than an array.

**Problem.** An array holds 1,000 ones. A sequential loop that replaces each element by the previous result minus the element gives 1, 0, −1 and so on. In JDK 25, `parallelPrefix` halves the array until no segment is longer than the larger of 16 and $n/(8p)$ elements, where $n$ is the length and $p$ the common pool's parallelism. It scans the first segment directly. It reduces every other segment on its own to a total, combines the totals with the same operator, and scans each later segment starting from the combined value; the third segment, for example, starts from the operator applied to the totals of the first two. Show that `parallelPrefix(a, (x, y) -> x - y)` must disagree with the loop for this array on every machine.

> [!SOLUTION] Show solution
>
> 1. The loop gives element $j$ the value $1 - j$. If the first two segments have lengths $a$ and $b$, the loop's running value after them is $1 - (a + b - 1) = 2 - a - b$.
> 2. Since $p \ge 1$, the segment limit is at most
>
>    $$
>    \max\!\left(16, \frac{1000}{8}\right) = 125,
>    $$
>
>    which is less than 1,000, so there are at least 8 segments. A piece is halved only while it is longer than the limit, which is at least 16, so every segment has at least 8 elements. In particular a third segment exists, and $b \ge 8$.
> 3. The first segment is scanned directly, so its total is its last value, $2 - a$. The second segment reduced on its own gives $1 - (b - 1) = 2 - b$.
> 4. The third segment therefore starts from
>
>    $$
>    (2 - a) - (2 - b) = b - a,
>    $$
>
>    while the loop has $2 - a - b$ at that point. The two are equal only when $b = 1$, which step 2 rules out.
> 5. Where the common pool's parallelism is 1, as on a machine with one or two processors, the segments hold 125 elements each, and the third segment starts from 0 instead of $-248$.

The next chapter, [stream anti-patterns](/stream-anti-patterns), collects the mistakes this chapter warned about, together with the sequential ones, and asks when a plain loop is the clearer choice.

<Quiz id="q8" />
