---
title: "Performance of Modern Java: JMH, Inlining, Boxing and Profiling"
slug: "performance-of-modern-java"
date: "2026-12-14"
updated: "2026-12-14"
description: "What do lambdas, streams, Optional, records and pattern switch really cost? This chapter shows how to measure with JMH, how the JIT compiler's inlining and escape analysis decide the answer, what the measurements say, and how to find the real problem with JDK Flight Recorder."
tags: [java, performance, jmh, jit, inlining, escape-analysis, boxing, parallel-streams, jfr, mission-control]
series: "Java"
series_order: 79
teaches: [jmh-benchmarking, lambda-cost-and-escape-analysis, inlining-and-megamorphic-call-sites, streams-vs-loops-performance, records-and-pattern-switch-performance, jfr-and-mission-control, performance-rulebook]
mentions: [benchmarking-pitfalls, jit, jit-compilation-tiers, boxing-tax, wrapper-classes-and-autoboxing, invokedynamic-and-bootstrap-methods, hidden-classes, heap-and-object-layout, optional-anti-patterns, sink-chain, mapmulti, stream-tolist-vs-collectors-tolist, typeswitch-bootstrap, visitor-vs-pattern-switch, nq-cost-model, source-splittability, virtual-threads, jfr-recordings]
prerequisites: [invokedynamic-and-bootstrap-methods, boxing-tax, parallel-streams-forkjoin, sealed-interfaces-with-records]
merged_from: []
---

Every chapter of this series has recommended code that reads well: small functions, values instead of mutation, pipelines instead of loops. The question that follows such advice in every code review is what it costs. This chapter answers it with measurements, and explains the machinery behind them: the just-in-time (JIT) compiler, which decides how fast functional Java runs.

Earlier chapters measured lambdas, boxing, collectors, gatherers, records and parallel streams at the point where each feature was introduced. Here those results come together, new benchmarks answer the questions they left open, and the last part shows how to find a real problem with a profiler. The measurements come from one laptop, and yours will differ. The ratios, and above all the reasons behind them, are what carry over.

**Prerequisites:** [what lambdas cost](/lambdas-under-the-hood#cost), [boxing in primitive streams](/primitive-streams#boxing) and [parallel streams](/parallel-streams#nq-model).

## Benchmarking correctly with JMH {#jmh}

The obvious way to time a piece of code is to call `System.nanoTime()` before and after it, in a loop inside `main`. It almost always gives the wrong answer, for three reasons.

- **Warm-up.** The JVM starts by interpreting bytecode. A method that runs often is compiled, first quickly by the C1 compiler, whose code also records a profile of what the method does, and later by the optimizing C2 compiler, which uses that profile. A long-running loop can even be replaced by compiled code while it runs, which is called on-stack replacement. The first thousands of calls measure the interpreter and the compilers instead of your code. [How computers work](/how-do-computers-work#jit) introduces just-in-time compilation, and [the JVM chapter](/inside-the-jvm-memory-class-loading-and-gc#jit) its tiers and deoptimization.
- **The optimizer.** C2 removes computations whose results are never used, and computes in advance whatever depends only on constants. A timing loop that ignores its results can be optimized down to nothing.
- **The run.** Compilation decisions, memory layout and garbage collection differ from one JVM run to the next, so one run is one sample.

![A time line from left to right. The first stretch is labelled interpreter, the second C1 at tier 3, which compiles quickly and records a profile, and the third C2 at tier 4, which optimizes with that profile. Below it a staircase shows the time per call falling at each change of tier. Two brackets under the staircase mark the JMH warm-up iterations, which are thrown away, and the measured iterations, which come after the last drop. A note says that each fork repeats the whole line in a fresh JVM.](figures/warmup.svg)

*Figure 1. Why the first calls are slow, and which part of the run JMH measures.*

The Java Microbenchmark Harness (JMH), an OpenJDK project, handles all three problems. A benchmark is a class whose `@Benchmark` methods JMH calls in a loop that it generates. Annotations say how long to warm up, how long to measure and in how many fresh JVMs, called **forks**. Fields of a `@State` class hold the inputs, and a `@Setup` method prepares them outside the measured time. A `@Param` field (used by most benchmarks below) runs the whole benchmark once per listed value. Here is the start of a benchmark that contains two classic mistakes:

```java id="pitfall-src"
@State(Scope.Thread)
@BenchmarkMode(Mode.AverageTime)
@OutputTimeUnit(TimeUnit.NANOSECONDS)
@Warmup(iterations = 3, time = 1)
@Measurement(iterations = 5, time = 1)
@Fork(1)
public class PitfallBenchmark {

    int[] data;
    double x;

    static int sumOfSquares(int[] values) {
        int sum = 0;
        for (int v : values) {
            sum += v * v;
        }
        return sum;
    }

    @Benchmark
    public void discarded() {
        sumOfSquares(data);           // result unused: dead code
    }

    @Benchmark
    public int returned() {
        return sumOfSquares(data);    // JMH consumes the result
    }
```

Each method runs in a fresh JVM, warms up for three one-second iterations, then measures five and reports the average time per call in nanoseconds. The setup method fills `data` with `i % 100` for each of its 1,000 indices and sets `x` to 1.0001. The runs quoted in this chapter raised the forks to three with JMH's `-f` option. JMH's `-prof gc` option adds its allocation profiler, which reports the bytes allocated per call.

<details><summary>Full program</summary>

```java id="pitfall-full"
package vf.bench.ch46;

import java.util.concurrent.TimeUnit;
import org.openjdk.jmh.annotations.Benchmark;
import org.openjdk.jmh.annotations.BenchmarkMode;
import org.openjdk.jmh.annotations.Fork;
import org.openjdk.jmh.annotations.Measurement;
import org.openjdk.jmh.annotations.Mode;
import org.openjdk.jmh.annotations.OutputTimeUnit;
import org.openjdk.jmh.annotations.Scope;
import org.openjdk.jmh.annotations.Setup;
import org.openjdk.jmh.annotations.State;
import org.openjdk.jmh.annotations.Warmup;

/** Two broken benchmarks and their fixes. */
@State(Scope.Thread)
@BenchmarkMode(Mode.AverageTime)
@OutputTimeUnit(TimeUnit.NANOSECONDS)
@Warmup(iterations = 3, time = 1)
@Measurement(iterations = 5, time = 1)
@Fork(1)
public class PitfallBenchmark {

    int[] data;
    double x;

    @Setup
    public void setup() {
        data = new int[1_000];
        for (int i = 0; i < data.length; i++) {
            data[i] = i % 100;
        }
        x = 1.000_1;
    }

    static int sumOfSquares(int[] values) {
        int sum = 0;
        for (int v : values) {
            sum += v * v;
        }
        return sum;
    }

    @Benchmark
    public void discarded() {
        sumOfSquares(data);           // result unused: dead code
    }

    @Benchmark
    public int returned() {
        return sumOfSquares(data);    // JMH consumes the result
    }

    static final double FIXED = 1.000_1;

    static double poly(double v) {      // 16 steps of Horner's rule
        double r = 0;
        for (int i = 0; i < 16; i++) {
            r = r * v + i;
        }
        return r;
    }

    @Benchmark
    public double polyConstant() {
        return poly(FIXED);             // known when compiling
    }

    @Benchmark
    public double polyVariable() {
        return poly(x);                 // read from the state
    }

    @Benchmark
    public double logConstant() {
        return Math.log(FIXED);
    }

    @Benchmark
    public double logVariable() {
        return Math.log(x);
    }
}
```

</details>

### Dead code and constant folding {#dead-code}

Both methods compute the same sum of squares over the thousand elements. `discarded` ignores the result, and `returned` returns it. JMH consumes every returned value in a way the compiler cannot see through. A method with several results takes a `Blackhole` parameter instead and passes each result to its `consume` method.

On the test machine, `discarded` took under a nanosecond, about 220 times less than `returned`. No processor adds a thousand squares in a nanosecond. The compiler removed the loop because nothing used its result, an optimization called **dead-code elimination**.

The same benchmark has a second pair of methods. Both evaluate a polynomial with 16 terms by Horner's rule, once as `poly(FIXED)` on a `static final` constant and once as `poly(x)` on the state field. The constant version was about 12 times faster, because the compiler evaluated the polynomial while compiling. This is **constant folding**, and it measures nothing about the polynomial. A third pair does the same with `Math.log`, and there the result surprises: the logarithm of the constant cost about as much as the logarithm of the field, and was even 14 percent slower in this run. The compiler calls an intrinsic routine for the logarithm and does not fold it.

So whether the compiler folds a computation depends on the operation, the JDK and the processor. The only safe rule is to take every input of a benchmark from state that the compiler cannot predict, and to return or consume every result. JMH's own samples document two more traps. A loop written inside a benchmark method can be unrolled and vectorized in ways the real code never is, so let JMH do the looping. And give the measured code the data sizes that production sees. The same traps exist in C, as [the benchmark pitfalls of C programs](/profiling-for-performance-tuning-in-c#benchmark-pitfalls) show.

> [!WARNING]
> A microbenchmark isolates a few lines, and that isolation is what makes it unrepresentative. In a real application the same lines share the JIT compiler's profile with the rest of the program, compete for caches and see other data. The section on [inlining](#inlining) shows a case where the difference is a factor of five to six. Use microbenchmarks to compare alternatives and to understand mechanisms, and use a [profiler on the real program](#jfr) to decide what to optimize.

<Quiz id="q1" />

## What a lambda costs, and escape analysis {#escape}

[Lambdas under the hood](/lambdas-under-the-hood#cost) split the cost of a lambda into three parts. **Linkage** runs once per lambda expression, when its `invokedynamic` instruction first executes and a hidden class is spun; it matters for startup. **Creation** happens each time a capturing lambda is evaluated, and allocates an object. **Invocation** is an interface call. Measured there, creating a capturing lambda cost less than half a nanosecond more than returning the cached non-capturing one, and calling any of them cost the same, about a nanosecond. That benchmark handed every lambda to a `Blackhole`, so the object had to exist. In ordinary code most short-lived objects never leave the method that creates them, and there the JIT compiler's escape analysis takes over.

> [!DEFINITION] Escape analysis
> After inlining, C2 asks of each allocation whether the new object can **escape**: be stored in a field or an array, be returned, or be passed to a method that was not inlined. If it cannot, the object is not needed as an object. The compiler keeps its fields in registers, which is called **scalar replacement**, and never allocates it.

A chain of `Optional`s is the textbook case. This method creates two `Optional`s, a capturing lambda and two `Integer`s for every element:

```java id="escape-src"
    static long weighted(int[] values, int weight) {
        long total = 0;
        for (int v : values) {
            total += Optional.of(v)    // Integer, Optional
                    .map(x -> x * weight)  // lambda, Integer, Optional
                    .orElse(0);
        }
        return total;
    }
```

The benchmark's array holds 10,000 values from 1,000 to 1,999, so every value and every product lies outside the [Integer cache](/basics-of-java-for-c-programmers#integer-cache) from -128 to 127, and each box would be a new object. On a 64-bit JVM with [compressed pointers](/inside-the-jvm-memory-class-loading-and-gc#heap), each of the five objects takes 16 bytes: a 12-byte header and one 4-byte field, an `int` or a compressed reference. That is 80 bytes per element if nothing is optimized away.

![Left, without escape analysis: one element of the loop allocates five boxes in a row, an Integer, an Optional, a lambda that holds weight, a second Integer and a second Optional, each labelled 16 bytes, and a brace under them says 80 bytes per element on the heap. Right, with escape analysis: the same chain after inlining is reduced to two values in registers, v and v times weight, and the label says 0 bytes on the heap.](figures/escape.svg)

*Figure 2. The objects of one loop iteration, before and after scalar replacement.*

The benchmark runs `weighted` twice, once normally and once in a fork started with `-XX:-DoEscapeAnalysis`, and compares both with a loop that multiplies `int`s. With escape analysis, the `Optional` version was about 1.5 times as slow as the loop, and the allocation profiler showed that it allocates nothing per call. Without escape analysis it was about 8.4 times slower again, and allocated the 80 bytes per element.

So the `Optional` that [Optional done right](/optional-done-right) warns about as an allocation usually is not one, once the code is hot and inlined. Escape analysis has limits, and they explain most surprises:

- It works only on code that C2 has compiled, so cold code allocates.
- It works only within what was inlined. An object passed to a method that the compiler did not inline escapes.
- An object stored anywhere, in a collection, in a field or in a lambda that is itself kept, escapes by definition.

<details><summary>Full program</summary>

```java id="escape-full"
package vf.bench.ch46;

import java.util.Optional;
import java.util.concurrent.TimeUnit;
import org.openjdk.jmh.annotations.Benchmark;
import org.openjdk.jmh.annotations.BenchmarkMode;
import org.openjdk.jmh.annotations.Fork;
import org.openjdk.jmh.annotations.Measurement;
import org.openjdk.jmh.annotations.Mode;
import org.openjdk.jmh.annotations.OutputTimeUnit;
import org.openjdk.jmh.annotations.Scope;
import org.openjdk.jmh.annotations.Setup;
import org.openjdk.jmh.annotations.State;
import org.openjdk.jmh.annotations.Warmup;

/** An Optional and a capturing lambda per element, with and without
 *  escape analysis. */
@State(Scope.Benchmark)
@BenchmarkMode(Mode.AverageTime)
@OutputTimeUnit(TimeUnit.MICROSECONDS)
@Warmup(iterations = 3, time = 1)
@Measurement(iterations = 5, time = 1)
@Fork(1)
public class EscapeBenchmark {

    int[] data;
    int weight = 3;

    @Setup
    public void setup() {
        data = new int[10_000];
        for (int i = 0; i < data.length; i++) {
            data[i] = 1_000 + i % 1_000;
        }
    }

    static long weighted(int[] values, int weight) {
        long total = 0;
        for (int v : values) {
            total += Optional.of(v)    // Integer, Optional
                    .map(x -> x * weight)  // lambda, Integer, Optional
                    .orElse(0);
        }
        return total;
    }

    static long weightedLoop(int[] values, int weight) {
        long total = 0;
        for (int v : values) {
            total += v * weight;
        }
        return total;
    }

    @Benchmark
    public long plainLoop() {
        return weightedLoop(data, weight);
    }

    @Benchmark
    public long optional() {
        return weighted(data, weight);
    }

    @Benchmark
    @Fork(value = 1, jvmArgsAppend = "-XX:-DoEscapeAnalysis")
    public long optionalNoEA() {
        return weighted(data, weight);
    }
}
```

</details>

> [!REALRUN] On a real machine
> JMH on an Apple M3 Pro with JDK 25: three forks, each with three warm-up and five measured iterations of one second. Average time per call, with the error JMH reports.
>
> `PitfallBenchmark`, in nanoseconds per call:
>
> | Method | Time |
> |---|---|
> | `discarded` | 0.472 ± 0.018 |
> | `returned` | 103.6 ± 2.7 |
> | `polyConstant` | 0.279 ± 0.002 |
> | `polyVariable` | 3.34 ± 0.11 |
> | `logConstant` | 5.88 ± 0.42 |
> | `logVariable` | 5.16 ± 0.25 |
>
> `EscapeBenchmark` over 10,000 elements, in microseconds per call:
>
> | Method | Time |
> |---|---|
> | `plainLoop` | 5.52 ± 0.29 |
> | `optional` | 8.09 ± 0.05 |
> | `optionalNoEA` | 68.2 ± 16.1 |

<Quiz id="q2" />

## Inlining and megamorphic call sites {#inlining}

**Inlining** copies the body of a called method into its caller. It is the most important optimization of the JIT compiler because it enables the others: escape analysis, constant folding and loop optimizations work only on code they can see. For a static or private method inlining is easy. For an interface call such as `f.applyAsInt(v)`, the compiler must know which class `f` is. It usually cannot prove that, so it uses the **type profile**: while a method runs in the interpreter and in C1's code, the JVM records which receiver classes each call site has seen.

- A call site that has seen one class is **monomorphic**. C2 inlines that class's method behind a cheap class check.
- A call site that has seen two classes is **bimorphic**. C2 inlines both, with a test that picks one.
- A call site that has seen more is **megamorphic**. C2 emits a real interface call and inlines nothing.

If a class the profile never saw arrives later, the check fails and the compiled code hits an uncommon trap: the JVM deoptimizes the method, continues it in the interpreter with the updated profile, and recompiles it later, now as bimorphic or megamorphic.

![The call site f.applyAsInt(v) at the top, then three rows. Monomorphic, one class seen: an arrow to class check, body inlined. Bimorphic, two classes seen: an arrow to class test, two bodies inlined. Megamorphic, three or more seen: an arrow to interface call, nothing inlined, drawn in red.](figures/call-sites.svg)

*Figure 3. What C2 does with an interface call site, depending on how many receiver classes its profile has seen.*

Functional code is full of interface call sites, and many of them live in the library. A stream's `map` stage calls its function from the `accept` method of the sink that `map` creates, as [stream internals](/stream-internals#sink-chain) shows. That method's bytecode has a single type profile for the whole JVM, and every place the compiler inlines or compiles it reads that profile, so its call site records every function that any part of the program passes to `IntStream.map`. This program runs one pipeline with one function, then with two alternating, and so on:

```java id="probe-src"
    static final IntUnaryOperator[] OPS = {
        x -> x + 1, x -> x * 3, x -> x ^ 7, x -> x - 5
    };

    static long workload(int kinds) {
        int[] data = new int[1_000];
        long total = 0;
        for (int round = 0; round < 20_000; round++) {
            IntUnaryOperator op = OPS[round % kinds];
            total += IntStream.of(data).map(op).sum();
        }
        return total;
    }
```

The program runs each version in a child JVM with the JIT compiler's diagnostic log switched on: `-XX:+UnlockDiagnosticVMOptions` and `-XX:+PrintInlining`, plus `-XX:-TieredCompilation` so that only C2 compiles and `-Xbatch` so that compilation happens at a predictable point. The log has one line per inlining decision. The program keeps the lines that inline one of its own lambdas and the lines that report an interface call to `applyAsInt` that could not be inlined, and prints a verdict:

```text id="probe-out" output-of="probe"
1 lambda  through map: inlined 1 lambda body
2 lambdas through map: inlined 2 lambda bodies
3 lambdas through map: not inlined: virtual call
4 lambdas through map: not inlined: virtual call
```

The output matches the rule of Figure 3. One or two lambdas are inlined into the stream's sink, three or more are not. A JMH benchmark measures what that costs. Its setup method first runs the pipeline, and a plain helper loop `sum(values, f)` that calls `f.applyAsInt` itself, with one, two or four different lambdas, so that both shared call sites have seen that many. Then JMH measures both with the first lambda only. With one or two lambdas in the profile, the helper and the stream ran at about the same speed. With four, both became five to six times slower (5.1 times for the helper, 5.8 for the stream), although the measured code was identical in all three cases.

This effect is called **profile pollution**, and it is why a microbenchmark of a stream pipeline is almost always too optimistic. In the benchmark the pipeline is the only one in the JVM, and every call site in the stream library is monomorphic. In an application hundreds of pipelines share the same library code, and the hottest call sites in `map`, `filter` and `reduce` become megamorphic within seconds. The same holds for your own higher-order helpers: a `sum(values, f)` called with many different functions is as polluted as the JDK's.

A polluted pipeline still runs at a reasonable speed. Each stage then costs one interface call per element, a few nanoseconds, where a monomorphic pipeline could be compiled into the equivalent of a plain loop. For most code the difference is too small to notice. For the few loops that dominate a profile, it can be recovered: a call written inside a `for` loop in the method that owns the computation is monomorphic by construction, because it is a call site of its own.

<details><summary>The benchmark that pollutes the profile</summary>

```java id="mega-src"
    static final IntUnaryOperator[] OPS = {
        x -> x + 1, x -> x * 3, x -> x ^ 7, x -> x - 5
    };

    static int sum(int[] values, IntUnaryOperator f) {
        int total = 0;
        for (int v : values) {
            total += f.applyAsInt(v);       // the shared call site
        }
        return total;
    }

    @Setup
    public void pollute() {
        data = IntStream.range(0, 10_000).toArray();
        for (int round = 0; round < 2_000; round++) {
            for (int k = 0; k < seen; k++) {
                sum(data, OPS[k]);
                IntStream.of(data).map(OPS[k]).sum();
            }
        }
    }

    @Benchmark
    public int loop() {
        return sum(data, OPS[0]);
    }

    @Benchmark
    public int stream() {
        return IntStream.of(data).map(OPS[0]).sum();
    }
```

</details>

<details><summary>Full program</summary>

```java id="probe-full"
package vf.ch46;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.nio.file.Path;
import java.util.List;
import java.util.Set;
import java.util.TreeSet;
import java.util.function.IntUnaryOperator;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import java.util.stream.IntStream;

/**
 * Runs one stream pipeline in a child JVM that prints its inlining
 * decisions, after the pipeline has seen one, two or four lambdas,
 * and reports what the JIT compiler did with the lambda call.
 */
public class InliningProbe {

    static final IntUnaryOperator[] OPS = {
        x -> x + 1, x -> x * 3, x -> x ^ 7, x -> x - 5
    };

    static long workload(int kinds) {
        int[] data = new int[1_000];
        long total = 0;
        for (int round = 0; round < 20_000; round++) {
            IntUnaryOperator op = OPS[round % kinds];
            total += IntStream.of(data).map(op).sum();
        }
        return total;
    }

    static final List<String> FLAGS = List.of(
            "-Xbatch",                        // compile in foreground
            "-XX:-TieredCompilation",         // C2 only
            "-XX:+UnlockDiagnosticVMOptions",
            "-XX:+PrintInlining");

    static final Pattern OURS =
            Pattern.compile("InliningProbe\\$\\$Lambda/0x[0-9a-f]+");

    record Verdict(Set<String> inlined, boolean virtualCall) {
        @Override
        public String toString() {
            if (virtualCall && inlined.isEmpty()) {
                return "not inlined: virtual call";
            }
            String what = inlined.size() == 1
                    ? " lambda body" : " lambda bodies";
            return "inlined " + inlined.size() + what
                    + (virtualCall ? ", plus a virtual call" : "");
        }
    }

    static Verdict probe(int kinds)
            throws IOException, InterruptedException {
        Path java = Path.of(System.getProperty("java.home"),
                "bin", "java");
        List<String> command = new java.util.ArrayList<>();
        command.add(java.toString());
        command.addAll(FLAGS);
        command.addAll(List.of("-cp",
                System.getProperty("java.class.path"),
                InliningProbe.class.getName(),
                Integer.toString(kinds)));
        Process child = new ProcessBuilder(command)
                .redirectErrorStream(true).start();
        Set<String> inlined = new TreeSet<>();
        boolean virtualCall = false;
        try (BufferedReader out = new BufferedReader(
                new InputStreamReader(child.getInputStream()))) {
            String line;
            while ((line = out.readLine()) != null) {
                if (line.contains("IntUnaryOperator::applyAsInt")
                        && line.contains("virtual call")) {
                    virtualCall = true;
                }
                if (line.contains("inline (hot)")) {
                    Matcher m = OURS.matcher(line);
                    while (m.find()) {
                        inlined.add(m.group());
                    }
                }
            }
        }
        if (child.waitFor() != 0) {
            throw new IllegalStateException("child JVM failed");
        }
        return new Verdict(inlined, virtualCall);
    }

    public static void main(String[] args) throws Exception {
        if (args.length == 1) {                   // the child JVM
            System.out.println(workload(Integer.parseInt(args[0])));
            return;
        }
        for (int kinds : new int[] {1, 2, 3, 4}) {
            System.out.printf("%d lambda%s through map: %s%n",
                    kinds, kinds == 1 ? " " : "s", probe(kinds));
        }
    }
}
```

</details>

> [!DEEPER] Going deeper
> Each line of the `PrintInlining` log is one decision at one call site. A success names the lambda's hidden class, `InliningProbe$$Lambda/0x...`, followed by `inline (hot)` and the type profile the decision was based on. A failure names the interface method, `IntUnaryOperator::applyAsInt`, followed by `failed to inline: virtual call`. The number after `@` is the bytecode index of the call inside the sink's `accept` method. `-XX:+PrintCompilation` adds a line for each compiled method with its tier, 3 for C1 with full profiling and 4 for C2, and a `%` for on-stack replacement. The output of both flags is interleaved with other threads' output and changes from run to run, which is why the program extracts a verdict instead of printing the log. `PrintInlining` is a diagnostic flag; both flags are meant for experiments like this one.
>
> Size matters too. C2 inlines a method of at most 35 bytes of bytecode wherever it is called (`MaxInlineSize`), and a hot method of up to 325 bytes (`FreqInlineSize`); a larger method stays a call even when its call site is monomorphic. Lambda bodies and small accessors are far below both limits.
>
> The three-way rule has one refinement. When a single receiver class accounts for at least 90 percent of a megamorphic site's profile, C2 still inlines that class's method behind a check and sends the rest through the interface call. With four lambdas sharing the calls evenly, no class comes close, so nothing is inlined.

<Quiz id="q3" />

## Streams, loops, boxing and collectors {#streams-loops}

The stream chapters measured streams against loops several times. Side by side, the results tell one story. The stream machinery costs a fixed amount per pipeline and very little per element. Boxing, extra objects per element and megamorphic calls cost per element, and those are what to look for. The table collects the measured gaps, rounded:

| Comparison | Measured gap | Measured in |
|---|---|---|
| `IntStream` against a `for` loop, 100,000 elements | about the same (3 percent) | [primitive streams](/primitive-streams#boxing) |
| the same, 1,000 elements | 1.6 times slower | [primitive streams](/primitive-streams#boxing) |
| `Stream<Integer>` against `IntStream` | about 20 times slower | [primitive streams](/primitive-streams#boxing) |
| a fold with `BinaryOperator<Integer>` against `IntBinaryOperator` | 24 times slower at 1,000 elements, 18 times at 100,000 | [functional interfaces](/java-functional-interfaces#boxing-cost) |
| `Stream.iterate` over `Long` against a loop over `long` | 8.5 to 10 times slower | [a lazy sequence](/build-your-own-lazy-sequence#comparison) |
| `flatMap` against `mapMulti`, small expansions | 3.6 to 3.8 times slower | [mapMulti](/stream-intermediate-operations#mapmulti) |
| `comparing` against `comparingInt`, sorting 10,000 records | about 10 percent slower | [comparators](/comparators-the-functional-way#primitive-keys) |
| `groupingBy` with `counting()` against a loop with `merge` | the loop took 31 percent less time at 1,000 words, 14 percent at 100,000 | [collectors](/collectors-in-depth#loops) |
| `collect(Collectors.toList())` against `toList()`, 100 elements | 2.4 times slower | [terminal operations](/stream-terminal-operations#tolist) |
| a moving average with a running-sum gatherer against a loop | 4.6 to 4.7 times slower | [gatherers](/stream-gatherers#measuring) |
| the same with `windowSliding` against a loop | 25 to 49 times slower | [gatherers](/stream-gatherers#measuring) |

The [parallel threshold benchmark](#parallel) below adds a third data set for the first rows. Over 10,000 or a million elements, a sequential `IntStream` was within 2 percent of the loop, for cheap and for costly work alike. Over a hundred elements of cheap work it took about twice as long, because building the pipeline costs more than the work.

Boxing appears in almost every row, and it is the cost that functional Java pays most often without noticing. Escape analysis can remove a box that does not escape, but a value stored in a `List<Integer>`, passed through a pipeline stage that was not inlined, or returned from a megamorphic call is a real object. The rules of [primitive streams](/primitive-streams) follow: switch to `mapToInt`, `mapToLong` or `mapToDouble` as soon as a pipeline does arithmetic, use the primitive functional interfaces in hot numeric code, and when a profiler shows `java.lang.Integer` at the top of the allocation list, as it does in [the JFR section](#jfr), look for the boxing.

A collector does what a loop with a mutable container does: create the container, add each element and perhaps finish. The abstraction adds a few interface calls per element, which the JIT compiler handles well, so the differences come from what each version does. The `groupingBy` gap comes from that machinery around each element (a pipeline stage, the classifier call, a lookup of the group's container), since `counting()` adds into a primitive `long` per group. `toList()` wins because it knows the size and copies one array, and `windowSliding` loses because it creates a list per window. A collector is worth what it buys: it composes, it runs in parallel with a correct combiner, and it states intent. A loop wins when it does less work, with fewer boxes and fewer intermediate objects, and that is what to look for when a collector shows up in a profile.

## Records, pattern switch and visitors {#dispatch}

[Records](/java-records#compiled) (Java 16) are ordinary final classes with generated members. Their `equals` and `toString` cost about the same as hand-written ones, and their `hashCode` was about six times faster than the common `Objects.hash`, which boxes the fields and allocates a varargs array. There is no performance reason to avoid them.

The data-oriented style of [algebraic data types](/algebraic-data-types) raises a different question: what does a pattern `switch` (Java 21) over a sealed hierarchy cost, compared with the code it replaces? A benchmark computes the total area of 10,000 shapes of four record types, in four ways. The first is the pattern `switch`:

```java id="switch-src"
    static double area(Shape s) {
        return switch (s) {
            case Circle c -> Math.PI * c.r() * c.r();
            case Square q -> q.side() * q.side();
            case Rect r -> r.w() * r.h();
            case Tri t -> 0.5 * t.b() * t.h();
        };
    }
```

The second is the chain of `instanceof` tests it replaces. The third is a Visitor, where each shape's `accept` method calls the visitor method for its own type. The fourth is an ordinary `area()` method on the interface, the object-oriented way. Each runs over two arrays: one where the four types are mixed at random, and one that holds only triangles, the last type in the chain.

<details><summary>The instanceof chain and the visitor</summary>

```java id="dispatch-alt"
    static double areaChain(Shape s) {
        if (s instanceof Circle c) {
            return Math.PI * c.r() * c.r();
        } else if (s instanceof Square q) {
            return q.side() * q.side();
        } else if (s instanceof Rect r) {
            return r.w() * r.h();
        } else if (s instanceof Tri t) {
            return 0.5 * t.b() * t.h();
        }
        throw new IllegalArgumentException("unknown shape");
    }

    static final Visitor AREA = new Visitor() {
        public double circle(Circle c) {
            return Math.PI * c.r() * c.r();
        }
        public double square(Square q) {
            return q.side() * q.side();
        }
        public double rect(Rect r) {
            return r.w() * r.h();
        }
        public double tri(Tri t) {
            return 0.5 * t.b() * t.h();
        }
    };
```

</details>

On the triangles-only array all four took the same time, within 3 percent: every call site saw one class, and the compiler inlined everything. On the mixed array, the virtual method and the visitor were 3.7 and 3.6 times slower than the switch and 7.4 and 7.1 times slower than the chain, because `area()` and `accept` are megamorphic interface calls with four receivers. The pattern switch was twice as slow as the hand-written chain on the mixed array.

Two conclusions follow. First, the pattern switch needs no performance argument against the Visitor. It is shorter, the compiler checks it for exhaustiveness, and on data with several types it was faster, because a chain of type tests on a sealed hierarchy involves no megamorphic call. Second, the gap between the switch and the chain comes from how the `typeSwitch` bootstrap method links the switch, which [record and unnamed patterns](/record-and-unnamed-patterns#compiled) shows in bytecode. That is the JDK's business and may change in any release without recompiling your code. Rewriting switches as hand-written chains would tune the code to one JDK's linkage and give up the compiler's exhaustiveness check, since a chain needs a `throw` for the case that cannot happen. The sensible response is to keep the switch and to measure a hot dispatch loop on the JDK you run.

<Quiz id="q4" />

## When parallel streams pay off {#parallel}

[Parallel streams](/parallel-streams#nq-model) gave Doug Lea's rule of thumb: parallelism can pay off only when $N \times Q$, the number of elements times the cost of each, is large, at least tens of microseconds and more realistically milliseconds of sequential work. The threshold benchmark tests the rule with a loop, a sequential stream and a parallel stream over $N$ = 100, 10,000 and 1,000,000 elements, for two per-element costs $Q$. The cheap function is `x * x`. The costly one runs 100 steps of integer hash mixing on its argument.

Figure 4 puts the six cases on one axis, the sequential time, with the speedup of the parallel stream over the sequential stream on the other.

![A chart with the sequential time per run on a logarithmic horizontal axis from 0.01 microseconds to 1,000,000 microseconds, and the parallel speedup on a logarithmic vertical axis, with a horizontal line at speedup 1 separating wins above from losses below. Three points lie below the line: 100 cheap elements at 0.076 microseconds, where parallel is 241 times slower; 10,000 cheap elements at 5.4 microseconds, 4.2 times slower; and 100 costly elements at 11.6 microseconds, 2.1 times slower. Three points lie above it: 1,000,000 cheap elements at 532 microseconds, 4.2 times faster; 10,000 costly elements at 1,152 microseconds, 5.4 times faster; and 1,000,000 costly elements at 115,915 microseconds, 7.2 times faster. A dashed line at speedup 1 separates the wins from the losses; the crossover lies between 100 costly elements and 1,000,000 cheap elements.](figures/threshold.svg)

*Figure 4. Parallel against sequential: the crossover is an amount of sequential work.*

Parallel lost wherever the sequential work took about ten microseconds or less: by 241 times for 100 cheap elements, where starting the fork/join tasks is the whole cost, and by 4.2 times for 10,000 cheap elements. It won wherever the sequential work took half a millisecond or more: 4.2 times faster for a million cheap elements, 5.4 times for 10,000 costly ones and 7.2 times for a million costly ones.

The crossover is an amount of work, and the number of elements alone does not decide it: 10,000 elements lost with cheap work and won with costly work. On this machine it lay somewhere between about 12 and 500 microseconds of sequential work, in agreement with Lea's rule. The other parallel experiments of the series add the conditions that $N \times Q$ alone does not capture:

- [The source must split well](/parallel-streams#sources). An `ArrayList` and a range sped up; a `LinkedList` and `Stream.iterate` did not.
- Uneven work must be divisible into many more pieces than there are threads, as it was for [the Mandelbrot set](/parallel-streams#mandelbrot).
- Combining must be cheap, which it was not for large maps.

These results also come from an otherwise idle machine, which is why their error margins are narrow. On a busy server a parallel stream competes for the same cores as everything else in the process.

<details><summary>The threshold benchmark</summary>

```java id="threshold-src"
    static int cheap(int x) {
        return x * x;
    }

    static int costly(int x) {            // about a hundred steps
        int h = x;
        for (int i = 0; i < 100; i++) {
            h = (h * 31 + i) ^ (h >>> 7);
        }
        return h;
    }

    @Benchmark
    public long loop() {
        long sum = 0;
        for (int i = 0; i < n; i++) {
            sum += f.applyAsInt(i);
        }
        return sum;
    }

    @Benchmark
    public long sequential() {
        return IntStream.range(0, n).map(f).asLongStream().sum();
    }

    @Benchmark
    public long parallel() {
        return IntStream.range(0, n).parallel()
                .map(f).asLongStream().sum();
    }
```

</details>

> [!REALRUN] On a real machine
> The same machine and settings as before (Apple M3 Pro, JDK 25, three forks). Times in microseconds per call, with the error JMH reports in the first two tables.
>
> `MegamorphicBenchmark`, by the number of lambdas the setup ran:
>
> | Seen | `loop` | `stream` |
> |---|---|---|
> | 1 | 2.72 ± 0.07 | 2.97 ± 0.08 |
> | 2 | 2.71 ± 0.09 | 3.05 ± 0.23 |
> | 4 | 13.8 ± 3.2 | 17.1 ± 1.3 |
>
> `DispatchBenchmark` over 10,000 shapes, mixed or triangles only:
>
> | Method | Mixed | Triangles |
> |---|---|---|
> | `patternSwitch` | 24.9 ± 1.2 | 7.14 ± 0.15 |
> | `instanceofChain` | 12.4 ± 0.3 | 7.21 ± 0.11 |
> | `visitor` | 88.3 ± 0.5 | 7.01 ± 0.02 |
> | `virtualMethod` | 91.7 ± 0.9 | 7.00 ± 0.01 |
>
> `ThresholdBenchmark`, by $N$ and $Q$:
>
> | $N$, $Q$ | Loop | Sequential | Parallel |
> |---|---|---|---|
> | 100 cheap | 0.0342 | 0.0763 | 18.4 |
> | 100 costly | 11.2 | 11.6 | 23.9 |
> | 10,000 cheap | 5.30 | 5.38 | 22.5 |
> | 10,000 costly | 1,155 | 1,152 | 215 |
> | 1,000,000 cheap | 531 | 532 | 126 |
> | 1,000,000 costly | 115,336 | 115,915 | 16,118 |

<Quiz id="q5" />

## Profiling with JFR and JDK Mission Control {#jfr}

A benchmark answers a question you already have. A profiler finds the questions worth asking, by showing where a real program spends its time and its memory. **JDK Flight Recorder** (JFR) is built into the JVM and has been part of OpenJDK since Java 11 (JEP 328). It records hundreds of event types, from method samples and allocations to garbage collections, lock contention and the [pinning of virtual threads](/java-virtual-threads#jfr-pinning), with an overhead low enough for production. The usual way to use it is from the command line. Start a recording with the JVM, or attach one to a running process with `jcmd`, then read the file with the `jfr` tool, whose `view` command (Java 21) has predefined reports:

```console
java -XX:StartFlightRecording=filename=app.jfr,settings=profile ...
jcmd <pid> JFR.start settings=profile
jcmd <pid> JFR.dump filename=app.jfr
jfr view hot-methods app.jfr
jfr view allocation-by-class app.jfr
jfr print --events jdk.ObjectAllocationSample app.jfr
```

The `hot-methods` view ranks methods by how often a sampled thread was executing them, and `allocation-by-class` ranks classes by allocation pressure. **JDK Mission Control** (JMC), a separate desktop application, opens the same files and shows them graphically: flame graphs of hot methods, allocations by class and by stack trace, garbage collections along a time line, and automated analysis pages that point at likely problems. For an investigation of any size it is the tool to use.

The `jdk.jfr` API can also record from inside a program, which makes a self-contained experiment. This program profiles the allocations of a boxed pipeline:

```java id="alloc-src"
    static int workload() {
        return IntStream.range(0, 2_000_000)
                .boxed()                         // an Integer each
                .map(i -> i % 500 + 200)         // and another
                .reduce(0, Integer::sum);        // and another
    }

    public static void main(String[] args) throws Exception {
        Path file = Files.createTempFile("ch46-", ".jfr");
        int sum;
        try (Recording recording = new Recording()) {
            recording.enable("jdk.ObjectAllocationSample")
                    .with("throttle", "off");      // every sample
            recording.start();
            sum = workload();
            recording.stop();
            recording.dump(file);
        }
```

It enables one event type, `jdk.ObjectAllocationSample` (Java 16), and turns off its throttle, the limit on samples per second that the JDK's predefined settings set to 150 (`default`) or 300 (`profile`), so that no sample is dropped however fast the program allocates. The JVM does not record every allocation, which would be far too expensive. It samples them: each event names the class of one allocated object and carries a `weight` in bytes that stands for the allocations around it. Summing the weights of many samples per class, thread or stack trace gives a statistically accurate picture of the allocation pressure. The program reads the file back with `RecordingFile`, groups the events by class with `groupingBy` and `summingLong`, and prints only what is stable from run to run:

```text id="alloc-out" output-of="alloc"
sum 899000000
top allocated class: java.lang.Integer
more than half of the sampled bytes: true
```

`java.lang.Integer` is the top allocated class, as it would be in a real application with this problem, and the recording's stack traces, which JMC shows for every class, lead to the line that boxes. The exact percentages vary because the samples do. The same API with `RecordingStream` (Java 14, JEP 349) delivers events to a callback while the program runs, which is how monitoring agents consume JFR.

<details><summary>Full program</summary>

```java id="alloc-full"
package vf.ch46;

import static java.util.stream.Collectors.groupingBy;
import static java.util.stream.Collectors.summingLong;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Comparator;
import java.util.List;
import java.util.Map;
import java.util.stream.IntStream;
import jdk.jfr.Recording;
import jdk.jfr.consumer.RecordedEvent;
import jdk.jfr.consumer.RecordingFile;

/** Records allocation samples in-process, then reads them back. */
public class AllocationProfile {

    static int workload() {
        return IntStream.range(0, 2_000_000)
                .boxed()                         // an Integer each
                .map(i -> i % 500 + 200)         // and another
                .reduce(0, Integer::sum);        // and another
    }

    public static void main(String[] args) throws Exception {
        Path file = Files.createTempFile("ch46-", ".jfr");
        int sum;
        try (Recording recording = new Recording()) {
            recording.enable("jdk.ObjectAllocationSample")
                    .with("throttle", "off");      // every sample
            recording.start();
            sum = workload();
            recording.stop();
            recording.dump(file);
        }
        List<RecordedEvent> events = RecordingFile.readAllEvents(file);
        Map<String, Long> bytes = events.stream()
                .filter(e -> e.getEventType().getName()
                        .equals("jdk.ObjectAllocationSample"))
                .collect(groupingBy(
                        e -> e.getClass("objectClass").getName(),
                        summingLong(e -> e.getLong("weight"))));
        long total = bytes.values().stream()
                .mapToLong(Long::longValue).sum();
        Map.Entry<String, Long> top = bytes.entrySet().stream()
                .max(Comparator.comparingLong(Map.Entry::getValue))
                .orElseThrow();
        Files.delete(file);
        System.out.println("sum " + sum);
        System.out.println("top allocated class: " + top.getKey());
        System.out.println("more than half of the sampled bytes: "
                + (2 * top.getValue() > total));
    }
}
```

</details>

> [!DEEPER] Going deeper
> Why not use the sampling profiler of an IDE? For a first look it is fine. Many profilers, however, sample only at **safepoints**, places where the JVM can stop a thread, so they never attribute time to the code between two safepoints. The classic symptom is a profile that blames the wrong method in a tight loop. JFR records where each thread is at the moment of the sample. Since JDK 25 (JEP 518) it finishes walking the stack at the thread's next safepoint, but starts from the recorded position, so the sample is not biased toward safepoints. It also records allocation and garbage-collection events that CPU profilers do not have, and works the same on a laptop and in production. Whatever the tool, profile the real program under a realistic load rather than a microbenchmark of it.

<Quiz id="q6" />

## The practical rulebook {#rulebook}

The measurements of this chapter, and of the chapters it draws on, reduce to a few rules.

| Rule | Evidence |
|---|---|
| Write the clear version first, and profile the real program before changing it. | Most differences are nanoseconds per element; [a profile](#jfr) shows the few that matter. |
| Benchmark with JMH, with inputs from state and every result consumed. | [Dead code and constant folding](#dead-code). |
| Use lambdas and `Optional` freely in code that runs hot. | [Escape analysis](#escape) removes short-lived objects. |
| Stay primitive in numeric pipelines. | Boxing cost up to 24 times ([the table](#streams-loops)). |
| Expect library call sites to be megamorphic in a real application. | [Profile pollution](#inlining) cost five to six times. |
| For the one loop that dominates a profile, a plain loop or a helper with its own call site is a legitimate optimization. | A monomorphic call site [is inlined](#inlining). |
| Prefer collectors and `toList()`, and watch what they allocate. | [Collectors](#streams-loops). |
| Use records and pattern `switch` without hesitation. | As fast as a Visitor or a virtual call, or faster ([dispatch](#dispatch)). |
| Go parallel only for large $N \times Q$, splittable sources and cheap combining, and measure. | The crossover is an [amount of work](#parallel). |
| Use virtual threads for work that waits, and parallel streams for work that computes. | [Virtual threads](/java-virtual-threads#measured). |

<Quiz id="q7" />

### A last exercise {#exercise}

Look again at `workload` in the JFR program. Before escape analysis removes anything, how many `Integer` objects can it create, and why is the printed sum 899,000,000?

> [!SOLUTION] Show solution
>
> 1. `boxed()` turns each of the 2,000,000 values into an `Integer`. The values 0 to 127 come from the Integer cache, so it creates
>
>    $$
>    2{,}000{,}000 - 128 = 1{,}999{,}872
>    $$
>
>    new objects.
>
> 2. `map(i -> i % 500 + 200)` returns values from 200 to 699, all outside the cache, so it creates 2,000,000 more.
>
> 3. `reduce(0, Integer::sum)` boxes every partial sum. The first is $0 + 200 = 200$ and the sums only grow, so all 2,000,000 are new objects. The total is
>
>    $$
>    \begin{aligned}
>    &1{,}999{,}872 + 2 \times 2{,}000{,}000\\
>    &= 5{,}999{,}872.
>    \end{aligned}
>    $$
>
> 4. The range holds $2{,}000{,}000 / 500 = 4{,}000$ full cycles of `i % 500`, each summing $0 + 1 + \dots + 499 = 124{,}750$. Adding 200 per element gives
>
>    $$
>    \begin{aligned}
>    &4{,}000 \times 124{,}750 + 200 \times 2{,}000{,}000\\
>    &= 899{,}000{,}000,
>    \end{aligned}
>    $$
>
>    which fits in an `int`, whose largest value is 2,147,483,647.
>
> Almost six million objects for one sum is why `Integer` tops the allocation profile. Replacing `boxed().map(...).reduce(...)` with `map(...).sum()` on the `IntStream` removes all of them.

The next chapter, [puzzlers on lambdas, streams, records and concurrency](/modern-java-gotchas), collects short programs whose output surprises even experienced programmers.
