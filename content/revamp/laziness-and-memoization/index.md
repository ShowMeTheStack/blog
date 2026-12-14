---
title: "Laziness and Memoization: Thunks, Holders and Stable Values"
slug: "laziness-and-memoization"
date: "2026-12-14"
updated: "2026-12-14"
description: "A Supplier delays a computation and a memoized supplier also remembers its result. This chapter covers lazy defaults and lazy logging, a thread-safe memoizing supplier with double-checked locking, memoized functions, the holder idiom and the stable values previewed in Java 25."
tags: [java, functional-programming, laziness, memoization, supplier, double-checked-locking, holder-idiom, stable-values, concurrency]
series: "Java"
series_order: 59
teaches: [supplier-as-thunk, lazy-defaults-and-logging, memoizing-supplier, holder-idiom, stable-values, strict-vs-lazy-evaluation]
mentions: [memoization, memoized-recursion, computeifabsent-memoization, call-by-need, lazy-cons-list, infinite-sequences, one-shot-streams, java-logical-operators-short-circuit, java-ternary-operator, orelse-vs-orelseget, volatile-in-java, java-memory-model-happens-before, class-initialization-timing, class-initialization-failures, enum-singleton, pinning, virtual-threads, countdownlatch, lru, pure-functions-and-referential-transparency]
prerequisites: [java-util-function, volatile-in-java, java-memory-model-happens-before, class-initialization-timing, lazy-cons-list]
merged_from: []
---

Java evaluates eagerly. Before a method starts, every argument has been computed, whether the method uses it or not. The rule is simple and predictable, and most of the time it is what you want. Sometimes, though, a value is expensive and often not needed at all: a default that matters only when a lookup fails, a log message that is written only at a verbose level, a configuration object that some runs never read. [Build your own lazy sequence](/build-your-own-lazy-sequence) delayed the elements of a sequence. This chapter delays single values and adds memory, so that a value computed once is not computed again. It builds a memoizing supplier that is safe under threads, memoizes functions, shows how the JVM's class initialization gives a lazy singleton for free, and looks at the stable values that Java 25 previews.

**Prerequisites:** [functional interfaces](/java-functional-interfaces) for `Supplier` and `Function`, [Java threads](/introduction-to-multithreading-in-java) for `synchronized`, `volatile` and the happens-before rule, and [build your own lazy sequence](/build-your-own-lazy-sequence) for call-by-need.

## A Supplier is a thunk {#thunks}

A `Supplier<T>` is a computation that has not happened yet. Pass one to a method in place of a value, and the method decides whether and when to run it by calling `get()`. Functional programmers call such a suspended computation a **thunk**, and the [trampolines](/recursion-folds-and-trampolines#trampolines) of the previous chapter were built from thunks. The two logging methods below differ only in what they receive: `logEager` gets a finished string, and `logLazy` gets a recipe for one.

```java id="thunks-expensive"
    static String expensive(String label) {
        System.out.println("  computing " + label);
        return label.toUpperCase();
    }

    static void logEager(boolean enabled, String message) {
        if (enabled) {
            System.out.println("  log: " + message);
        }
    }

    static void logLazy(boolean enabled, Supplier<String> message) {
        if (enabled) {
            System.out.println("  log: " + message.get());
        }
    }
```

Java already has a few thunks built into the language. The right operand of `&&` and `||` and the two branches of `?:` are evaluated only when they are needed, as [operators and expressions](/java-operators-and-expressions) showed. With a `Supplier` you can write such short-circuiting operators yourself. The demo's `and` takes two suppliers and returns `a.get() ? b.get() : false`, so it calls the second supplier only when the first returns true.

The demo calls the eager logger with logging disabled, then the lazy logger disabled and enabled, then `and` with a false left side, and then runs one thunk twice. Last, it calls `Objects.requireNonNullElseGet` (Java 9), which builds its fallback only when its first argument is null.

<details><summary>The demo code</summary>

```java id="thunks-and"
    static boolean and(Supplier<Boolean> a, Supplier<Boolean> b) {
        return a.get() ? b.get() : false;
    }
```

```java id="thunks-demo"
        System.out.println("eager, disabled:");
        logEager(false, expensive("eager"));
        System.out.println("lazy, disabled:");
        logLazy(false, () -> expensive("lazy"));
        System.out.println("lazy, enabled:");
        logLazy(true, () -> expensive("lazy"));

        System.out.println("and(false, ...): " + and(
                () -> false, () -> expensive("right") != null));

        Supplier<String> thunk = () -> expensive("twice");
        System.out.println("a thunk run twice:");
        thunk.get();
        thunk.get();

        System.out.println("requireNonNullElseGet: "
                + Objects.requireNonNullElseGet("given",
                        () -> expensive("fallback")));
```

</details>

```text id="thunks-out" output-of="thunks"
eager, disabled:
  computing eager
lazy, disabled:
lazy, enabled:
  computing lazy
  log: LAZY
and(false, ...): false
a thunk run twice:
  computing twice
  computing twice
requireNonNullElseGet: given
```

Read the output line by line. The eager call computed a message that nobody printed, because the argument was evaluated before `logEager` could look at its flag. The lazy call computed nothing while logging was disabled, and once logging was enabled it computed the message at the moment it needed it. `and` never touched its right side, and `requireNonNullElseGet` returned `"given"` without building the fallback.

The thunk run twice shows the limit of a plain `Supplier`: it delays the work but keeps no result, so every `get()` computes again. Evaluating an expression each time its value is used is called **call-by-name**. Evaluating it at most once and remembering the value is **call-by-need**, which [the lazy sequence](/build-your-own-lazy-sequence#promise) used for its tails. For a cheap, pure computation, call-by-name is fine. For an expensive one, or one with side effects, you want the result **memoized**: computed on the first call and returned from storage on every later call (Figure 1).

![Two rows of three boxes, one box per call of get(), with time running from left to right. Top row, a plain Supplier, call-by-name: all three boxes say compute, and the row ends with the note: the source runs 3 times. Bottom row, a memoizing Lazy, call-by-need: the first box says compute and store, the second and third say return stored, and the row ends with the note: the source runs 1 time.](figures/thunk-vs-memo.svg)

*Figure 1. Three calls of get(). A plain Supplier computes on every call; a memoizing one computes once and then returns the stored value.*

## Lazy defaults and lazy logging {#defaults}

Many JDK methods come in pairs: one takes a value, the other a `Supplier` or a `Function` that computes it. The value version is shorter to write and eager, and the other is lazy. The program below counts, in a static field `built`, how often a default or a message is actually built: the helpers `build(name)` and `dump()` each add one to `built` and return a string, and `DEBUG` is `System.Logger.Level.DEBUG`, imported statically.

```java id="defaults"
        Optional<String> cached = Optional.of("cached");
        cached.orElse(build("default"));
        System.out.println("orElse built " + built);
        built = 0;
        cached.orElseGet(() -> build("default"));
        System.out.println("orElseGet built " + built);

        Map<String, String> names = new HashMap<>(Map.of("k", "v"));
        built = 0;
        names.getOrDefault("k", build("fallback"));
        names.computeIfAbsent("k", k -> build("fallback"));
        System.out.println("getOrDefault + computeIfAbsent built "
                + built);

        System.Logger log = System.getLogger("vf.ch34");
        System.out.println("DEBUG enabled: " + log.isLoggable(DEBUG));
        built = 0;
        log.log(DEBUG, "state: " + dump());
        System.out.println("string message built " + built);
        built = 0;
        log.log(DEBUG, () -> "state: " + dump());
        System.out.println("supplier message built " + built);
```

`Optional.orElse` receives a default that was built before the call, even though this `Optional` holds a value. `orElseGet` calls its supplier only when the `Optional` is empty, so here it builds nothing; [Optional done right](/optional-done-right) covers the pair in detail. Maps behave the same way. `getOrDefault` takes a fallback that is built before the map is consulted, while `computeIfAbsent` calls its function only for a missing key and then stores the result in the map. The key `"k"` is present, so the combined count is 1, and that one build comes from `getOrDefault`.

Logging is the other classic case. `System.Logger`, the logging facade built into the platform since Java 9, has an overload of `log` that takes a `Supplier<String>` and another that takes a supplier and a `Throwable`. Both are default methods that call `isLoggable(level)` first and call the supplier only when the level is enabled. `System.getLogger` is backed by `java.util.logging` unless a logging library plugs in its own implementation, and the default level there is INFO, so DEBUG messages are dropped.

<details><summary>The output</summary>

```text id="defaults-out" output-of="defaults"
orElse built 1
orElseGet built 0
getOrDefault + computeIfAbsent built 1
DEBUG enabled: false
string message built 1
supplier message built 0
```

</details>

The output confirms it. The logger reports DEBUG as disabled, the concatenated string ran `dump()` for a message that was thrown away, and the supplier never ran. A lambda is not entirely free: one that captures variables may allocate an object each time the expression is evaluated. In the hottest loops an explicit `if (log.isLoggable(DEBUG))` guard is therefore still the cheapest form. Everywhere else the supplier says the same thing with less noise.

The lazy forms in the JDK, and when their argument runs:

- `Optional.orElseGet` (Java 8): the `Supplier` of the default runs only when the `Optional` is empty.
- `Optional.or` (Java 9): the `Supplier` of another `Optional` runs only when this one is empty.
- `Map.computeIfAbsent` (Java 8): the `Function` of the key runs only for a missing key, and its result is stored.
- `Objects.requireNonNull` (Java 8): the `Supplier` of the message runs only when the object is null.
- `Objects.requireNonNullElseGet` (Java 9): the `Supplier` of the fallback runs only when the object is null.
- `System.Logger.log` (Java 9), and `java.util.logging.Logger.log`, `fine` and friends (Java 8): the `Supplier` of the message runs only when the level is loggable.

<Quiz id="q1" />

## A thread-safe memoizing Supplier {#memoizing-supplier}

To memoize a supplier, run it the first time `get()` is called, keep the result, and return the kept result afterwards. On one thread that takes three fields and an `if`:

```java id="naive"
    private final Supplier<? extends T> source;
    private T value;
    private boolean done;

    public NaiveLazy(Supplier<? extends T> source) {
        this.source = source;
    }

    @Override
    public T get() {
        if (!done) {            // two threads can both see false
            value = source.get();
            done = true;
        }
        return value;
    }
```

Shared between threads, this code is broken in two ways. First, two threads can both see `done == false` and both run the source. At best that wastes work. At worst the program now has two different "singletons", and code that compares them with `==` or locks on one of them misbehaves. Second, and less obviously, nothing guarantees that a thread which sees `done == true` also sees the `value` written before it. Without synchronization the compiler and the processor may reorder the two writes, so another thread can read `done` as true and `value` as null. The fix is **double-checked locking**, an idiom that is well known and often written wrong:

```java id="lazy"
    private final Object lock = new Object();
    private Supplier<? extends T> source;    // null once computed
    private volatile boolean done;
    private T value;                         // published by done

    private Lazy(Supplier<? extends T> source) {
        this.source = Objects.requireNonNull(source);
    }

    public static <T> Lazy<T> of(Supplier<? extends T> source) {
        return new Lazy<>(source);
    }

    @Override
    public T get() {
        if (!done) {                         // fast path: one read
            synchronized (lock) {
                if (!done) {                 // checked again, locked
                    value = source.get();
                    source = null;           // let it be collected
                    done = true;             // the volatile write
                }
            }
        }
        return value;
    }
```

Follow one call of `get()` in Figure 2. The first check reads the `volatile` field `done` without taking the lock, so once the value exists every `get()` costs one volatile read. If the value is not there yet, the thread takes the lock and checks `done` again, because another thread may have finished the computation while this one waited for the lock. Only a thread that still finds `done` false runs the source.

What makes the idiom correct is the order of the writes inside the lock. In the [Java memory model](/introduction-to-multithreading-in-java#happens-before), a write to a `volatile` field happens-before every later read of that field that sees the written value. Because `value` is written before `done`, a thread that reads `done` as true is guaranteed to see `value` and everything the value's constructor wrote. `value` itself needs no `volatile`, because the write to `done` publishes it. Three smaller choices are deliberate too.

- A separate `done` flag, rather than a test of `value != null`, lets `null` be a legitimate result that is memoized like any other.
- The source is set to `null` after use, so whatever its lambda captured can be garbage-collected.
- The lock is a private object, so no outside code can synchronize on it and cause a deadlock. If the source throws, `done` stays false, the exception reaches the caller, and the next `get()` tries again.

![A flowchart of Lazy.get(). The call first asks whether done is true, with one volatile read and no lock. Yes leads to a box on the right: return value. No leads down to: enter synchronized (lock). Then the question again: is done true now, checked under the lock. Yes leads right to: return value, another thread finished. No leads down to a box with three steps: value = source.get(), source = null, done = true, the volatile write. Last: leave the lock and return value.](figures/double-checked.svg)

*Figure 2. Double-checked locking in Lazy.get(). Only the first calls pass the lock; after the volatile write every call takes the short path at the top.*

A claim about thread safety deserves a test that could fail. The demo below starts 32 threads behind a `CountDownLatch`, so that all of them call `get()` at nearly the same moment. They are [virtual threads](/java-virtual-threads), a Java 21 feature; here they serve as cheap threads. The source sleeps for 50 milliseconds to hold the window open. Afterwards the demo counts how often the source ran and how many distinct objects the threads received, using an `IdentityHashMap` so that only the very same object counts as the same.

<details><summary>The race demo and its output</summary>

```java id="lazy-race"
        var runs = new AtomicInteger();
        Lazy<Config> config = Lazy.of(() -> {
            runs.incrementAndGet();
            sleep(50);                        // widen the window
            return new Config("app.properties");
        });

        int threads = 32;
        var start = new CountDownLatch(1);
        List<Config> seen = new ArrayList<>();
        List<Thread> workers = new ArrayList<>();
        for (int i = 0; i < threads; i++) {
            workers.add(Thread.ofVirtual().start(() -> {
                await(start);                 // all go at once
                Config c = config.get();
                synchronized (seen) {
                    seen.add(c);
                }
            }));
        }
        start.countDown();
        for (Thread w : workers) {
            w.join();
        }

        Map<Config, Boolean> distinct = new IdentityHashMap<>();
        seen.forEach(c -> distinct.put(c, true));
        System.out.println(seen.size() + " threads, "
                + distinct.size() + " instance, supplier ran "
                + runs.get() + " time");
        System.out.println(config);
```

```text id="lazy-race-out" output-of="lazy-race"
32 threads, 1 instance, supplier ran 1 time
Lazy[Config[source=app.properties]]
```

</details>

All 32 threads received one instance, and the supplier ran once. Against `NaiveLazy` the same demo can report the source running more than once, and how often varies from run to run, which is why a serious test of this kind repeats many rounds. Because a `Lazy` is itself a `Supplier`, lazy values also compose without being forced: its `map(f)` returns `Lazy.of(() -> f.apply(get()))`, and nothing runs until someone calls `get()` on the result.

> [!DEEPER] Going deeper
>
> **Other ways to initialize lazily.** Declaring the whole `get()` method `synchronized` is also correct and simpler, but every call then takes the lock, and under contention the threads queue for it. Double-checked locking without `volatile` is the famous broken version: it was broken under the memory model before Java 5 and is still broken today, for the reordering reason above. When recomputing is harmless, because the computation is pure and cheap, the lock can go: the single-check idiom keeps one check of a volatile field, and for a primitive other than long or double, whose plain writes may be torn, even the volatile can go. `String.hashCode` caches its hash this way in a plain field: two threads may both compute it, but they compute the same `int`, and an `int` write cannot be torn. Joshua Bloch's *Effective Java* names the three idioms: the holder class idiom for static fields, double-check for instance fields, and single-check (with a racy variant for primitives) when repeated initialization can be tolerated.
>
> **Retry or remember the failure.** `Lazy` retries a source that threw. That is right for transient failures such as a network timeout. A variant that stores the exception and rethrows it on every later call is right when the failure is permanent, such as a missing required setting, because retrying then only repeats the cost. Guava's `Suppliers.memoize` is a library version of `Lazy`.
>
> **Locks and virtual threads.** A virtual thread (Java 21) runs on top of an ordinary platform thread, called its carrier. Before Java 24, a virtual thread that blocked inside a `synchronized` block stayed attached to (pinned) its carrier, so no other virtual thread could use that carrier in the meantime. Since Java 24 (JEP 491) this no longer happens, as [virtual threads](/java-virtual-threads#pinning) explains, and in `Lazy` the lock is held only during the first computation anyway.

<Quiz id="q2" />

<Quiz id="q3" />

## Memoizing a function {#memoizing-function}

A memoized supplier remembers one value. A memoized function remembers one value per argument, in a map from arguments to results. The technique is general, and [backtracking and dynamic programming](/backtracking-and-dynamic-programming) uses it for algorithms. It pays off most for recursive functions whose calls overlap. [Recursion, folds and trampolines](/recursion-folds-and-trampolines#memoized) counted the calls of the textbook Fibonacci function. The naive version makes 2,692,537 calls for `fib(30)`, because it computes `fib(28)` twice, `fib(27)` three times, and so on. A version that keeps each result in a `HashMap` reaches `fib(90)` in 179 calls. That section derives both counts from the shape of the call tree. With the memo, the number of calls grows linearly with the argument instead of exponentially.

Memoization is correct only under three conditions.

- The function must be pure: the same argument always gives the same result, and no caller relies on a side effect. Memoizing a function that reads a clock or a database freezes its first answer.
- The arguments must be good map keys, with correct `equals` and `hashCode` (records provide both) and immutable state, because a key changed after insertion is lost in the map.
- Someone must think about memory. The cache grows with every distinct argument, so an unbounded memo on a function that keeps seeing new arguments is a memory leak. A bounded cache evicts entries: a `LinkedHashMap` created in access order (`new LinkedHashMap<>(16, 0.75f, true)`) that overrides `removeEldestEntry` gives a small least-recently-used cache; in its default insertion order the same override evicts the oldest insertion instead. Libraries such as Caffeine add size limits and expiry.

When threads share the memo, the map must be a `ConcurrentHashMap`. Its `computeIfAbsent` performs the whole look-up, compute and insert step atomically for one key, so the function runs at most once per key even when threads race. That makes a thread-safe memoizer three lines long. The program below also shows the one way to misuse it:

```java id="memo-core"
    static <K, V> Function<K, V> memoize(Function<K, V> f) {
        Map<K, V> cache = new ConcurrentHashMap<>();
        return key -> cache.computeIfAbsent(key, f);  // once per key
    }

    static final Map<Integer, Long> FIBS = new ConcurrentHashMap<>();

    static long fib(int n) {                          // do not do this
        if (n < 2) {
            return n;
        }
        return FIBS.computeIfAbsent(n, k -> fib(k - 1) + fib(k - 2));
    }
```

`main` memoizes a squaring function that counts its runs, calls it from 8 pool threads with the keys 1 to 100 each, and then tries `fib(30)`.

<details><summary>Full program and output</summary>

```java title="MemoFunction.java"
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.Function;

public class MemoFunction {

    static <K, V> Function<K, V> memoize(Function<K, V> f) {
        Map<K, V> cache = new ConcurrentHashMap<>();
        return key -> cache.computeIfAbsent(key, f);  // once per key
    }

    static final Map<Integer, Long> FIBS = new ConcurrentHashMap<>();

    static long fib(int n) {                          // do not do this
        if (n < 2) {
            return n;
        }
        return FIBS.computeIfAbsent(n, k -> fib(k - 1) + fib(k - 2));
    }

    public static void main(String[] args) {
        AtomicInteger runs = new AtomicInteger();
        Function<Integer, Integer> square = memoize(n -> {
            runs.incrementAndGet();
            return n * n;
        });
        try (ExecutorService pool = Executors.newFixedThreadPool(8)) {
            for (int t = 0; t < 8; t++) {
                pool.submit(() -> {
                    for (int n = 1; n <= 100; n++) {
                        square.apply(n);
                    }
                });
            }
        }                                             // waits for all
        System.out.println("800 calls, " + runs.get() + " computations");
        try {
            fib(30);
        } catch (IllegalStateException e) {
            System.out.println("fib(30): " + e);
        }
    }
}
```

```text id="memo-out" output-of="MemoFunction.java"
800 calls, 100 computations
fib(30): java.lang.IllegalStateException: Recursive update
```

</details>

The first line of the output reports 100 computations for 800 calls: each key was computed once, however the threads interleaved. The second line is the trap that [composing functions](/composing-functions#memoization) met with a `HashMap`. The function given to `computeIfAbsent` must not modify the same map, and a recursive memoized function does exactly that. Computing the entry for 30 calls `fib(29)`, which inserts entries of its own while the entry for 30 is still being computed. `HashMap` notices the change and throws `ConcurrentModificationException`. `ConcurrentHashMap` reserves a slot for 30 while it computes, and when the recursion reaches a key that falls into the same reserved slot it throws `IllegalStateException` with the message "Recursive update". With other keys the recursion might not collide and the call might seem to work, which is worse, because the contract is broken all the same.

The fix for recursion is the one the recursion chapter used. Look the key up, compute the value with ordinary recursive calls if it is missing, and store it afterwards with `put`. When threads share the map, store it with `putIfAbsent`; two threads may then compute the same value twice, which is harmless for a pure function.

One more difference between the two memoizers matters in interviews. `ConcurrentHashMap` does not store `null` values, so when the function given to `computeIfAbsent` returns `null`, nothing is recorded and the next call with that key runs the function again. `Lazy` memoizes `null` like any other result.

> [!DEEPER] Going deeper
>
> **Why the recursion fails at key 14.** A new `ConcurrentHashMap` has a table of 16 slots, and a small `Integer` key lands in slot $k \bmod 16$. `computeIfAbsent(30, ...)` places a reservation node in slot 14 and holds its lock while the function runs. The recursion then asks for 29, 28 and so on, each in an empty slot, until it reaches 14, whose slot $14 \bmod 16 = 14$ still holds the reservation for 30. The thread already owns that lock, and the map recognises the reservation and throws instead of waiting on itself. A recursive call on a different thread would block on the lock instead, and a function that takes a long time blocks other threads that need the same slot, which is why the documentation asks for a short, simple mapping function.

<Quiz id="q4" />

<Quiz id="q5" />

## The holder idiom {#holder}

For a lazily created `static` value, the JVM already does everything that `Lazy` does by hand. A class is initialized, which runs its static initializers, when it is first actively used: a static method is called, a static field that is not a compile-time constant is read or written, or an instance is created. Loading the class is not enough. The Java Language Specification requires initialization to happen exactly once, under a lock that the JVM holds for that class, and its results to be visible to every thread that uses the class afterwards; [classes and objects](/introduction-to-classes-objects-in-java#class-init) covered when initialization happens. Put the value in a nested class of its own, and it is created on first use:

```java id="holder"
/** An expensive shared object, created on first use. */
public final class Registry {

    private final Map<String, String> codes;

    private Registry() {
        System.out.println("  (building the registry)");
        codes = Map.of("EUR", "Euro", "USD", "US dollar");
    }

    private static final class Holder {
        static final Registry INSTANCE = new Registry();
    }

    public static Registry instance() {
        return Holder.INSTANCE;             // initializes Holder once
    }

    public static String version() {
        return "1.0";                       // does not touch Holder
    }

    public String name(String code) {
        return codes.getOrDefault(code, "?");
    }
}
```

`Registry.version()` initializes `Registry` but does not touch `Holder`, so it does not build the registry. The first call to `instance()` reads `Holder.INSTANCE`, which triggers the initialization of `Holder`, and the constructor runs. The demo prints the version, uses the registry twice, and compares two calls of `instance()` with `==` (Figure 3).

<details><summary>The demo and its output</summary>

```java id="holder-demo"
        System.out.println("version " + Registry.version());
        System.out.println("first use:");
        System.out.println(Registry.instance().name("EUR"));
        System.out.println("second use:");
        System.out.println(Registry.instance().name("USD"));
        System.out.println("same instance: "
                + (Registry.instance() == Registry.instance()));
```

```text id="holder-out" output-of="holder-demo"
version 1.0
first use:
  (building the registry)
Euro
second use:
US dollar
same instance: true
```

</details>

The line "(building the registry)" appears once, after "first use:" and before "Euro", and the last line reports the same instance. The code needs no `volatile` and no `synchronized`, because the JVM's initialization lock provides both the mutual exclusion and the happens-before edge. After initialization HotSpot's JIT compiler knows that `Holder` is initialized and treats its `static final` field as a constant, so in practice the idiom costs nothing on the fast path.

![Three rows, each a call on the left and what the JVM does on the right. Row one: Registry.version() initializes Registry and leaves Holder untouched. Row two, the first call of Registry.instance(): Holder is initialized, so new Registry() runs once. Row three, every later call of Registry.instance(): Holder is already initialized, and INSTANCE is returned.](figures/holder-timeline.svg)

*Figure 3. The holder idiom. The registry is built when Holder is first used, which is the first call of instance().*

The idiom has two limits. It works only for `static` values, one per holder class. And if the initializer throws, the class is [marked as erroneous](/java-exception-handling#static-init): the first use throws `ExceptionInInitializerError` wrapping the cause, and every later use throws `NoClassDefFoundError`, with no retry. For per-instance lazy fields, or computations that may fail transiently, use `Lazy`. An `enum` with a single constant is the other classic lazily created singleton, and [functional design patterns](/functional-design-patterns#singleton) compares the two.

<Quiz id="q6" />

## Stable values, a preview in Java 25 {#stable-values}

`Lazy` and the holder idiom each have a weakness. `Lazy` works anywhere, but the JIT does not treat its value as a constant: the field is not `final`, and HotSpot does not trust even `final` instance fields to stay constant. The holder idiom gets that constant treatment, but only for static fields, and it costs a class per value. Java 25 previews an API that combines the strengths of both, stable values (JEP 502).

> [!IMPORTANT]
> `java.lang.StableValue` is a preview API in Java 25. Code that uses it compiles and runs only when preview features are switched on with `--enable-preview` (for `javac` together with `--release 25`), and a preview API can still change or disappear in a later release.

A `StableValue<T>` is a holder whose contents can be set at most once. It is meant to be kept in a `final` field and filled on first use with `orElseSet`:

```java id="stable-field"
    static final class Service {
        private final StableValue<Config> config = StableValue.of();

        Config config() {
            return config.orElseSet(() -> new Config("app.properties"));
        }
    }
```

Its documentation guarantees what `Lazy` implements by hand. The supplier runs successfully at most once, even when threads race. A supplier that throws leaves the value unset, so a later call can try again. Setting the value happens-before every read that sees it. In addition, when the `StableValue` is reachable from a constant, such as a `static final` field, the JVM may treat its contents as a constant too, as it does for the holder idiom.

Three factories cover the common shapes. `StableValue.supplier` turns a `Supplier` into a memoizing one, and `StableValue.list` and `StableValue.map` create collections whose elements are each computed once, on first access. The demo checks that the service builds its config once, that the memoizing supplier returns the same object twice, that a list of 1,000 squares computes only the element that was read, and that `trySet` succeeds only the first time.

<details><summary>The factories, the demo and its output</summary>

```java id="stable-supplier"
    static final Supplier<Config> CONFIG =
            StableValue.supplier(() -> new Config("defaults"));
```

```java id="stable-list"
    static final List<String> SQUARES = StableValue.list(1_000, i -> {
        built++;
        return i + "^2=" + i * i;
    });
```

```java id="stable-demo"
        var service = new Service();
        System.out.println("set before use: " + service.config.isSet());
        service.config();
        service.config();
        System.out.println("built " + built + ", set now: "
                + service.config.isSet());

        built = 0;
        System.out.println((CONFIG.get() == CONFIG.get())
                + ", built " + built);

        built = 0;
        System.out.println(SQUARES.get(12) + " " + SQUARES.get(12)
                + ", built " + built + " of " + SQUARES.size());

        StableValue<String> once = StableValue.of();
        System.out.println(once.trySet("first") + " "
                + once.trySet("second") + " " + once.orElseThrow());
```

```text id="stable-out" output-of="stable-demo"
set before use: false
built 1, set now: true
true, built 1
12^2=144 12^2=144, built 1 of 1000
true false first
```

</details>

Each line of the output shows one guarantee: the config was built once although `config()` ran twice, the supplier returned the same object, reading element 12 twice built one element of the 1,000, and the second `trySet` returned false and left `"first"` in place. The whole Java 25 API is small.

| Method | What it does |
|---|---|
| `of()`, `of(value)` | an unset stable value, or one already set |
| `orElseSet(supplier)` | returns the contents, computing them once if unset |
| `trySet(value)`, `setOrThrow(value)` | sets the contents; false or an exception if already set |
| `orElseThrow()`, `orElse(other)`, `isSet()` | read the contents and never compute |
| `supplier(supplier)` | a memoizing `Supplier` |
| `list(size, function)`, `map(keys, function)` | elements computed on first access |
| `function(keys, f)`, `intFunction(size, f)` | a function memoized over a fixed set of inputs |

The API is still moving. JDK 26 renamed stable values to lazy constants in a second preview (JEP 526). `StableValue` became `LazyConstant`, the low-level methods `orElseSet`, `setOrThrow` and `trySet` were removed in favour of factories that take the computing function, the factories for lazy lists and maps moved to the `List` and `Map` interfaces, and `null` is no longer allowed as a computed value. Check the documentation of the release you use. The idea carries over unchanged: a value computed at most once, which the JVM may treat as a constant.

<Quiz id="q7" />

## Infinite structures, revisited {#infinite}

A stream is lazy but has no memory. It is consumed as it is traversed, and once one operation has been applied to a stream, applying another to the same stream throws, as [your first streams](/do-you-know-java-streams) showed; in the demo below the second `limit` already fails. [Build your own lazy sequence](/build-your-own-lazy-sequence) built the other kind of infinite structure, `LazySeq`, a lazy list whose tail is a memoized promise, computed once when first needed and then shared by everyone who holds the list. With `Lazy` in hand, the cell of such a list, here called `LazyList`, is a record whose `rest` is a `Lazy<LazyList<T>>`, and `iterate` returns at once because its tail only promises to call `iterate` again.

<details><summary>The lazy list type, a demo and its output</summary>

```java id="lazylist-type"
    record Empty<T>() implements LazyList<T> { }

    record Cons<T>(T head, Lazy<LazyList<T>> rest)
            implements LazyList<T> {
        public LazyList<T> tail() {
            return rest.get();
        }
    }

    static <T> LazyList<T> cons(T head, Supplier<LazyList<T>> tail) {
        return new Cons<>(head, Lazy.of(tail));
    }

    static <T> LazyList<T> iterate(T seed, UnaryOperator<T> next) {
        return cons(seed, () -> iterate(next.apply(seed), next));
    }
```

```java id="infinite-demo"
        LazyList<Integer> squares = LazyList.iterate(1, n -> n + 1)
                .map(n -> {
                    computed++;
                    return n * n;
                });
        System.out.println(squares.take(5) + ", computed " + computed);
        System.out.println(squares.take(5) + ", computed " + computed);
        System.out.println(squares.take(7) + ", computed " + computed);
        System.out.println("primes " + LazyList.primes().take(10));

        Stream<Integer> stream = Stream.iterate(1, n -> n + 1);
        System.out.println(stream.limit(5).toList());
        try {
            stream.limit(5).toList();
        } catch (IllegalStateException e) {
            System.out.println("stream again: " + e.getMessage());
        }
```

```text id="infinite-out" output-of="infinite-demo"
[1, 4, 9, 16, 25], computed 5
[1, 4, 9, 16, 25], computed 5
[1, 4, 9, 16, 25, 36, 49], computed 7
primes [2, 3, 5, 7, 11, 13, 17, 19, 23, 29]
[1, 2, 3, 4, 5]
stream again: stream has already been operated upon or closed
```

</details>

The demo maps a squaring function that counts its calls over the natural numbers and takes the first five squares twice and then seven. The counter reads 5 after the first traversal and still 5 after the second, which computed nothing, and 7 after the third, which computed only the 2 new squares. The same list type also runs the classic lazy prime sieve for the first ten primes (strictly a trial-division sieve that tests each number against the primes found so far, though it is often called the sieve of Eratosthenes). The stream, asked for a second traversal, refuses with an `IllegalStateException`. A stream suits a one-pass pipeline. A memoized lazy list suits a sequence that is read many times, and it keeps every element it has computed for as long as someone holds its first cell.

<Quiz id="q8" />

## Strictness, purity and when laziness helps {#strictness}

A function is **strict** in an argument if it always needs that argument's value. Evaluating such an argument early can change nothing but the timing. Java is a strict language, as [strict and lazy evaluation](/build-your-own-lazy-sequence#strict-lazy) noted: every argument is evaluated before the call, which is why `logEager` computed a message it never printed. Haskell is non-strict: an argument is evaluated only when, and if, its value is needed. `Supplier`, `Lazy`, lazy lists and streams let a Java program choose non-strict evaluation at specific places, explicitly, and the type in a signature tells the reader where.

That choice is safe only for pure computations. If a thunk has side effects, delaying it changes when they happen, and memoizing it changes how often. The thunk demo printed "computing twice" twice because the thunk ran twice; a memoized thunk would have printed it once. A lazy computation that reads a clock, a file or a mutable field returns whatever is true at the moment it is forced, which may not be the moment the programmer had in mind.

Laziness helps when it

- avoids work that is often unnecessary, such as defaults, disabled log messages and rarely used configuration,
- moves work off a critical path such as application startup,
- lets an infinite definition be consumed in part.

It hurts when

- every value is needed anyway, because each thunk costs an allocation and an indirection,
- it moves an exception or a slow computation to a surprising place, far from the code that caused it,
- a memoized structure holds memory that nobody will read again.

**Problem.** For each situation, pick the tool from this chapter that fits best and say why: (a) a `static` table of time-zone rules that is expensive to load and that many runs of the program never use; (b) a per-request object whose `Config` field should be parsed only if some handler asks for it, with requests served by many threads; (c) a pure function from a customer id to a discount, called with a few thousand distinct ids from many threads; (d) an expensive debug summary of a large object, passed to a logger.

> [!SOLUTION] Show solution
>
> 1. (a) The holder idiom. The value is `static`, the JVM's class initialization makes it lazy and thread-safe without any code, and after initialization HotSpot's JIT treats the field as a constant. If loading can fail transiently, use a `Lazy` in a static field instead, because a failed class initialization is never retried.
> 2. (b) A `Lazy<Config>` field, or a `StableValue<Config>` where preview features are acceptable. The value belongs to one instance, so a holder class cannot serve, and the double-checked locking in `Lazy` makes the first parse happen once even when threads race.
> 3. (c) A memoizing function backed by a `ConcurrentHashMap`, as in `memoize`. `computeIfAbsent` computes each id once, and a few thousand entries are a bounded memory cost. The function must not call itself through the same map.
> 4. (d) The `Supplier` overload of the logger, such as `log(DEBUG, () -> summary(obj))`. Nothing is memoized here; the point is that the summary is never built when DEBUG is disabled.

The next chapter, [monoids, functors and monads](/monoids-functors-monads), names the patterns behind `map` and `flatMap` that `Lazy`, `Optional` and streams share.
