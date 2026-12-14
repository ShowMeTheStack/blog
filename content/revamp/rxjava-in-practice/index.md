---
title: "RxJava in Practice: Operators, Schedulers and Backpressure Strategies"
slug: "rxjava-in-practice"
date: "2026-12-14"
updated: "2026-12-14"
description: "What an operator is, and how RxJava's operators transform, combine and time streams; subjects, schedulers, backpressure strategies, retries and fallbacks, testing on a virtual clock, and how it all maps to Project Reactor and Spring WebFlux."
tags: [java, rxjava, reactive-programming, operators, schedulers, backpressure, project-reactor]
series: "Java"
series_order: 70
teaches: [observable-vs-flowable, core-operators-map-filter-flatmap, merge-and-combine, debounce-throttle, distinctuntilchanged, subjects, subscribeon-vs-observeon, schedulers-io-computation-single, backpressure-strategies, error-handling-retry-fallback, blocking-subscribe-and-daemon-threads, testing-with-testscheduler, project-reactor-mono-flux, webflux-overview]
mentions: [reactive-streams-specification, java-util-concurrent-flow, publisher-subscriber-subscription-request, backpressure, hot-vs-cold-streams, submissionpublisher, event-loop-model, executor-framework, countdownlatch, map-filter-flatmap, laziness-and-short-circuiting, virtual-threads, reactive-vs-virtual-threads, junit-first-test]
prerequisites: [reactive-programming-in-java, multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism, stream-intermediate-operations]
merged_from: []
---

The [previous chapter](/reactive-programming-in-java) introduced the Reactive Streams protocol through the JDK's `java.util.concurrent.Flow` interfaces. A publisher pushes items to a subscriber, the subscriber says how many it can take with `request(n)`, and the stream ends with one `onComplete` or one `onError`. Writing a real pipeline directly on those interfaces is hard work, because every stage has to track demand, pass cancellation upstream and stay correct when signals arrive on different threads.

RxJava is a library that does this work once. It provides a few stream types and several hundred tested stages called operators, such as `map`, `debounce` and `retry`, which you chain into a pipeline. This chapter builds two operators by hand to show what an operator is, then uses RxJava 3 for the operator families that matter in practice and in interviews. Time-based operators run on a virtual clock, which is also how such code is tested. The last section maps everything to Project Reactor, the library under Spring WebFlux.

RxJava is one jar plus the small jar that holds the Reactive Streams interfaces. With Maven or Gradle you add the dependency `io.reactivex.rxjava3:rxjava`, which brings the second jar along; by hand, you put both jars on the class path.

## What an operator is {#what-an-operator-is}

An operator needs little machinery. The program below defines a one-method interface `Source<T>`: a source is something you subscribe to with a consumer, and subscribing makes it push its items into that consumer. `map` and `filter` are default methods that return a new source. The new source does nothing until someone subscribes to it. Then it subscribes to the source it was built from and passes each item on, transformed or tested.

```java title="MiniRx.java"
import java.util.function.Consumer;
import java.util.function.Function;
import java.util.function.Predicate;

public class MiniRx {
    interface Source<T> {
        void subscribe(Consumer<T> downstream);

        default <R> Source<R> map(Function<T, R> f) {
            return down -> subscribe(x -> down.accept(f.apply(x)));
        }

        default Source<T> filter(Predicate<T> keep) {
            return down -> subscribe(x -> { if (keep.test(x)) down.accept(x); });
        }
    }

    public static void main(String[] args) {
        Source<Integer> numbers = down -> {
            System.out.println("source starts");
            for (int i = 1; i <= 4; i++) down.accept(i);
        };
        Source<Integer> pipeline = numbers.map(n -> n * 10).filter(n -> n > 15);
        System.out.println("pipeline built");
        pipeline.subscribe(n -> System.out.println("first got " + n));
        pipeline.subscribe(n -> System.out.println("second got " + n));
    }
}
```

```text output-of="MiniRx"
pipeline built
source starts
first got 20
first got 30
first got 40
source starts
second got 20
second got 30
second got 40
```

Three facts in this output hold for every RxJava pipeline.

- **Building a pipeline runs nothing.** The expression `numbers.map(...).filter(...)` only creates two wrapper objects, so `pipeline built` appears before the source starts. Building the chain is called *assembly*; the work happens at *subscription*.
- **Subscribing travels upstream and items travel downstream.** `pipeline.subscribe` calls the filter's source, which subscribes to the map's source, which subscribes to `numbers`. Only then does the loop push 1, 2, 3 and 4 into the chain. The map turns them into 10, 20, 30 and 40, and the filter passes the three that are greater than 15.
- **Each subscription is a separate run.** The second subscriber makes the source start again from the beginning. A source that does its work once per subscriber is called [*cold*](/reactive-programming-in-java#hot-cold). The hot sources in the [section on subjects](#subjects) are the exception.

![Four boxes stacked from top to bottom: the source numbers, then map(n times 10), then filter(n greater than 15), then the subscriber. On the left, arrows labelled subscribe point upward, from the subscriber back to the source. On the right, arrows point downward and carry the items: 1, 2, 3, 4 leave the source, 10, 20, 30, 40 leave the map, and 20, 30, 40 reach the subscriber.](figures/operator-chain.svg)

*Figure 1. Subscription travels upstream, from the subscriber to the source; items travel downstream. Each operator is a subscriber to the stage above it and a source for the stage below it.*

A real operator has more to do. It must forward `onError` and `onComplete`, pass `request(n)` and cancellation upstream, and must not call its downstream from two threads at the same time. These rules come from the [Reactive Streams specification](/reactive-programming-in-java#flow), and RxJava's `map` is the idea above with all of them handled.

## Observable, Flowable and the other stream types {#stream-types}

RxJava's most common type is `Observable<T>`, a source of zero or more items followed by at most one terminal signal. `Observable.create` builds one from a lambda that receives an *emitter*, the object you push items into. The program below makes a small price feed, keeps the prices of at least 100 and formats them.

```java title="FirstRx.java"
import io.reactivex.rxjava3.core.Observable;

public class FirstRx {
    public static void main(String[] args) {
        Observable<Integer> prices = Observable.create(emitter -> {
            System.out.println("connecting to the price feed");
            emitter.onNext(120);
            emitter.onNext(95);
            emitter.onNext(210);
            emitter.onComplete();
        });
        Observable<String> pipeline = prices
                .filter(p -> p >= 100)
                .map(p -> "price " + p);
        System.out.println("pipeline built");
        pipeline.subscribe(
                s -> System.out.println("A: " + s),
                e -> System.out.println("A failed: " + e.getMessage()),
                () -> System.out.println("A: done"));
        System.out.println("first subscribe returned");
        pipeline.subscribe(s -> System.out.println("B: " + s));
    }
}
```

```text output-of="first"
pipeline built
connecting to the price feed
A: price 120
A: price 210
A: done
first subscribe returned
connecting to the price feed
B: price 120
B: price 210
```

As in the hand-built version, the pipeline is assembled first, each `subscribe` runs the creation lambda again, and only 120 and 210 pass the filter. Two points are new.

`subscribe` takes up to three lambdas: one for each item (`onNext`), one for an error (`onError`) and one for normal completion (`onComplete`). Subscriber B passes only the first. If B's stream failed, the error would have nowhere to go, so RxJava would wrap it in an `OnErrorNotImplementedException` and hand it to its global error handler, which prints the stack trace. Real code should always pass an error lambda.

The whole run happens on the main thread, inside the call to `subscribe`, which is why `first subscribe returned` comes after A is done. RxJava creates no threads unless an operator or a scheduler asks for them, as the [section on schedulers](#schedulers) shows.

RxJava has five stream types. They share most operators and differ in how many items they carry and in whether they support backpressure.

| Type | Carries | Backpressure | Typical use |
|---|---|---|---|
| `Observable<T>` | any number of items, then complete or error | no | user-interface events, small streams |
| `Flowable<T>` | any number of items, then complete or error | yes, `request(n)` | file lines, database rows, network messages |
| `Single<T>` | exactly one item, or an error | not needed | one HTTP call or one lookup by key |
| `Maybe<T>` | zero or one item, or an error | not needed | a cache lookup that can miss |
| `Completable` | no item, only complete or error | not needed | a write that only succeeds or fails |

`Flowable` implements the Reactive Streams `Publisher` interface, so it is the type that works with other libraries and, through `FlowAdapters` in the Reactive Streams jar, with the JDK's `Flow`. `Observable` has the same operators but no `request(n)`. It pushes items as fast as its source produces them, and its subscribers receive a `Disposable` for cancelling instead of a `Subscription` for requesting.

You choose between the two when you choose the type. An `Observable` does not turn into a `Flowable` when its consumer falls behind. The RxJava documentation suggests `Observable` for streams of at most about 1000 items and for user-interface events, which cannot be slowed down anyway, and `Flowable` for 10,000 items or more and for any source that can be asked to slow down, such as a file or a database cursor. The method `toFlowable(strategy)` converts an `Observable`, and the [backpressure section](#backpressure) shows what each strategy does.

<Quiz id="q1" />

## Transforming: map, flatMap, concatMap and switchMap {#flatmap}

`map` turns each item into exactly one new item, immediately. Often the new value is not ready at once. For each order id you might have to call a service, and the call is asynchronous, so it returns an `Observable` of its own. `flatMap` takes a function that returns an `Observable` for each item, subscribes to each of these *inner* streams, and merges their items into one output stream. Its relatives differ in when they subscribe to the inner streams and so in the order of the results.

In the program for this section the source emits the order ids 1, 2 and 3 at once. Looking up order 1 takes 300 ms, order 2 takes 100 ms and order 3 takes 250 ms. The delays run on a `TestScheduler`, a clock that moves only when the program moves it (the [section on time](#time) explains it), so the printed times are exact.

| Operator | Results, with the time in ms | Rule |
|---|---|---|
| `map` | order 1, order 2, order 3 | one result per item, at once, in order |
| `flatMap` | order 2 at 100, order 3 at 250, order 1 at 300 | subscribes to every inner stream at once; results come as they finish |
| `concatMap` | order 1 at 300, order 2 at 400, order 3 at 650 | one inner stream at a time, in source order |
| `flatMap(f, 2)` | order 2 at 100, order 1 at 300, order 3 at 350 | at most 2 inner streams at once; order 3 starts when order 2 finishes |
| `switchMap` | order 3 at 250 | a new item cancels the inner stream of the previous item |

`flatMap` is the usual choice when the calls are independent and the order of results does not matter, but given 1000 ids it starts 1000 calls at once. The second argument, `maxConcurrency`, limits how many inner streams are active, and with a limit of 2 order 3 waits until order 2 is done, so it starts at 100 and finishes at $100 + 250 = 350$. `concatMap` keeps the source order but runs the calls one after another, so the last result arrives at $300 + 100 + 250 = 650$ instead of 300. `switchMap` keeps only the newest: each new item unsubscribes from the previous inner stream, which cancels the request behind it. Since all three ids arrive at once, only order 3 survives. The search example later in this chapter is where `switchMap` belongs.

A classic interview question asks how `map` and `flatMap` differ. The function given to `map` returns a value; the one given to `flatMap` returns a stream, which `flatMap` subscribes to and flattens. Using `map` with a function that returns an `Observable` gives an `Observable<Observable<String>>`, a stream of streams nobody subscribed to. The same distinction holds for [`Stream.map` and `Stream.flatMap`](/stream-intermediate-operations), where the inner streams are lists rather than asynchronous calls.

<details><summary>Full program</summary>

```java title="Transform.java"
import io.reactivex.rxjava3.core.Observable;
import io.reactivex.rxjava3.observers.TestObserver;
import io.reactivex.rxjava3.schedulers.TestScheduler;
import java.util.function.BiFunction;
import java.util.concurrent.TimeUnit;

public class Transform {
    static final TimeUnit MS = TimeUnit.MILLISECONDS;

    // Looking up order 1 takes 300 ms, order 2 takes 100 ms, order 3 takes 250 ms.
    static Observable<String> lookup(int id, TestScheduler clock) {
        long ms = switch (id) {
            case 1 -> 300;
            case 2 -> 100;
            default -> 250;
        };
        return Observable.timer(ms, MS, clock).map(x -> "order " + id + " at " + clock.now(MS));
    }

    static void show(String name, BiFunction<Observable<Integer>, TestScheduler, Observable<String>> op) {
        TestScheduler clock = new TestScheduler();
        TestObserver<String> results = op.apply(Observable.just(1, 2, 3), clock).test();
        clock.advanceTimeBy(1, TimeUnit.SECONDS);
        System.out.println(name + ": " + results.values());
    }

    public static void main(String[] args) {
        show("map", (ids, clock) -> ids.map(id -> "order " + id));
        show("flatMap", (ids, clock) -> ids.flatMap(id -> lookup(id, clock)));
        show("concatMap", (ids, clock) -> ids.concatMap(id -> lookup(id, clock)));
        show("flatMap, at most 2", (ids, clock) -> ids.flatMap(id -> lookup(id, clock), 2));
        show("switchMap", (ids, clock) -> ids.switchMap(id -> lookup(id, clock)));
    }
}
```

```text output-of="transform"
map: [order 1, order 2, order 3]
flatMap: [order 2 at 100, order 3 at 250, order 1 at 300]
concatMap: [order 1 at 300, order 2 at 400, order 3 at 650]
flatMap, at most 2: [order 2 at 100, order 1 at 300, order 3 at 350]
switchMap: [order 3 at 250]
```

</details>

> [!DEEPER] Going deeper
> `Observable.flatMap` has no concurrency limit by default, while `Flowable.flatMap` subscribes to at most 128 inner streams at a time and requests 128 items ahead from each, the default buffer size that `Flowable.bufferSize()` reports. `concatMapEager` is a middle ground between `flatMap` and `concatMap`: it subscribes to all inner streams at once, as `flatMap` does, but buffers results so that it can emit them in source order, as `concatMap` does. In the example it would emit order 1, 2 and 3 all at 300 ms. `flatMapSingle` and `flatMapCompletable` are the same operator for functions that return a `Single` or a `Completable`.

<Quiz id="q2" />

## Combining streams: merge, concat, zip and combineLatest {#combining}

Many programs have several sources: two price feeds, a user and their settings, the fields of a form. Four operators combine them and differ in when they emit. In the program for this table, source A ticks every 300 ms and emits A1, A2 and A3; source B ticks every 500 ms and emits B1 and B2. Each item is shown with the time at which it was produced.

| Operator | Output | Rule |
|---|---|---|
| `merge` | A1@300, B1@500, A2@600, A3@900, B2@1000 | every item of every source, as it arrives |
| `concat` | A1@300, A2@600, A3@900, B1@1400, B2@1900 | subscribes to B only after A completes, so B's ticks start at 900 |
| `zip` | A1@300+B1@500, A2@600+B2@1000 | pairs the first items, then the second items; A3 has no partner |
| `combineLatest` | A1@300+B1@500, A2@600+B1@500, A3@900+B1@500, A3@900+B2@1000 | the latest of each source whenever either emits, once both have emitted |

`merge` suits sources of the same kind, such as two feeds of prices for the same share. `concat` is for sources that must run in sequence, such as a cached page followed by a fresh one. `zip` waits for one item from each source and suits parallel calls whose answers belong together: the pair for A2 waits until B2 arrives at 1000. `combineLatest` keeps the latest value of each source and recomputes whenever either changes, which is what a form needs when it enables a Save button only while every field is valid. It emits nothing until each source has produced a value, which is why its first output is at 500.

<details><summary>Full program</summary>

```java title="Combine.java"
import io.reactivex.rxjava3.core.Observable;
import io.reactivex.rxjava3.observers.TestObserver;
import io.reactivex.rxjava3.schedulers.TestScheduler;
import java.util.concurrent.TimeUnit;

public class Combine {
    static final TimeUnit MS = TimeUnit.MILLISECONDS;
    static final TestScheduler clock = new TestScheduler();
    static long start;

    // A ticks every 300 ms (A1, A2, A3); B ticks every 500 ms (B1, B2). Each value carries its time.
    static Observable<String> ticks(String name, long period, int count) {
        return Observable.interval(period, MS, clock).take(count)
                .map(i -> name + (i + 1) + "@" + (clock.now(MS) - start));
    }

    static void show(String name, Observable<String> combined) {
        start = clock.now(MS);
        TestObserver<String> seen = combined.test();
        clock.advanceTimeBy(2, TimeUnit.SECONDS);
        System.out.println(name + ": " + seen.values());
    }

    public static void main(String[] args) {
        show("merge", Observable.merge(ticks("A", 300, 3), ticks("B", 500, 2)));
        show("concat", Observable.concat(ticks("A", 300, 3), ticks("B", 500, 2)));
        show("zip", Observable.zip(ticks("A", 300, 3), ticks("B", 500, 2), (a, b) -> a + "+" + b));
        show("combineLatest", Observable.combineLatest(ticks("A", 300, 3), ticks("B", 500, 2),
                (a, b) -> a + "+" + b));
    }
}
```

```text output-of="combine"
merge: [A1@300, B1@500, A2@600, A3@900, B2@1000]
concat: [A1@300, A2@600, A3@900, B1@1400, B2@1900]
zip: [A1@300+B1@500, A2@600+B2@1000]
combineLatest: [A1@300+B1@500, A2@600+B1@500, A3@900+B1@500, A3@900+B2@1000]
```

</details>

## Time: debounce, throttleFirst and sample {#time}

Search-as-you-type is the standard time-based problem. A user types the word reactive one key at a time. Calling the server on every keystroke wastes calls on prefixes nobody wants, and the answers can arrive out of order. Three operators thin out a fast stream, each by a different rule:

- `debounce(300, MILLISECONDS)` emits an item only after 300 ms pass with no newer item. It waits for a pause.
- `throttleFirst(300, MILLISECONDS)` emits an item and then ignores everything for the next 300 ms.
- `sample(300, MILLISECONDS)` looks at the stream every 300 ms and emits the latest item if a new one arrived since its last look. `throttleLast` is another name for the same operator.

Testing such code against the real clock is slow and flaky. RxJava's `TestScheduler` is a virtual clock that stands still until the program moves it with `advanceTimeTo` or `advanceTimeBy`. Every time-based operator has an overload that takes a scheduler as its last argument and runs its timers there. Given a test scheduler, a program can deliver keystrokes at exact virtual times and print the same output on every run.

The keystrokes come from a `PublishSubject`, a source you push items into by hand (the [section on subjects](#subjects) covers it). The user types r, re and rea at 0, 100 and 200 ms, then reac and react at 700 and 800. At 1450 the query is reacti, at 1550 the user deletes the i to get react again, and at 2000 the query is reactive. The pipeline waits for a pause of 300 ms, drops a query equal to the one before it, and asks a server that answers after 700 ms. Each `doOnNext` logs a stage with the virtual time.

```java id="search-pipeline"
        TestObserver<String> shown = keys
                .debounce(300, MS, clock)
                .doOnNext(q -> log("debounce: " + q))
                .distinctUntilChanged()
                .doOnNext(q -> log("search: " + q))
                .switchMap(q -> Observable.just("results for " + q).delay(700, MS, clock))
                .doOnNext(r -> log("shown: " + r))
                .test();
```

```text output-of="search"
t=500 debounce: rea
t=500 search: rea
t=1100 debounce: react
t=1100 search: react
t=1800 shown: results for react
t=1850 debounce: react
t=2300 debounce: reactive
t=2300 search: reactive
t=3000 shown: results for reactive
assertions passed
throttleFirst: [r, reac, reacti, reactive]
sample: [rea, react, reacti, react, reactive]
```

The log follows from the rules.

- At 500, which is 300 ms after the keystroke at 200, `debounce` emits rea and the request for rea starts. It would finish at $500 + 700 = 1200$.
- At 1100, 300 ms after the keystroke at 800, `debounce` emits react. `switchMap` unsubscribes from the request for rea, which is still running, and starts one for react. The results for rea are never shown, which is what the user wants after typing on.
- At 1850 `debounce` emits react a second time. `distinctUntilChanged` compares it with the last query it let through, finds the two equal, and drops it, so no request is sent.
- reactive is emitted at 2300 and its results arrive at 3000.

The last two lines of the output come from the other two operators, each subscribed to the same keystrokes. `throttleFirst` emits r, reac, reacti and reactive, the first keystroke of each burst. `sample` emits rea, react, reacti, react and reactive at its ticks at 300, 900, 1500, 1800 and 2100; at the ticks at 600 and 1200 nothing new had arrived.

![Four columns with time running downward from 0 to 2400 ms. The first column shows the eight keystrokes as labelled marbles: r, re, rea, reac, react, reacti, react and reactive. The other three columns are the outputs. debounce(300) emits rea, react, react and reactive, each 300 ms after the last keystroke of a burst. throttleFirst(300) emits r, reac, reacti and reactive, at the first keystroke of each burst. sample(300) emits rea, react, reacti, react and reactive at some of its ticks, which are marked every 300 ms.](figures/time-operators.svg)

*Figure 2. The same keystrokes through three time-based operators. debounce waits for a pause, throttleFirst takes the first item of a burst, and sample takes the latest item at each tick.*

`debounce` suits inputs where only the settled value matters, such as a search box. `throttleFirst` suits inputs where the first event counts, such as a Pay button clicked twice. `sample` suits a fast sensor or price feed shown at a fixed rate. All three discard items, so they are tools for thinning events. For data that must all be processed, use backpressure instead.

`distinctUntilChanged` drops an item that equals the previous one, using `equals`, or compares keys when you pass it a function such as `order -> order.id()`. It remembers only the last item, so its memory use is constant. The operator `distinct` drops any item seen before and remembers all of them. On a stream of random `double` prices `distinctUntilChanged` drops practically nothing, because two equal random doubles in a row almost never occur.

### Testing with TestScheduler and TestObserver {#testing}

The search program is already a test. Calling `test()` on a stream subscribes a `TestObserver`, which records every item, error and completion and offers assertions such as `assertValues`, `assertComplete`, `assertError` and `assertNoErrors`. The program ends by asserting with `assertValues` that exactly the results for react and for reactive were shown, and with `assertComplete` that the stream completed after the subject did. The line `assertions passed` is printed only because both held; a failed assertion throws an `AssertionError`. In a [JUnit test method](/testing-functional-java#concurrent), the same lines run without the printing.

The program passes its clock to every time-based operator. Code that uses the default schedulers can be tested too, by swapping them through the hooks in `RxJavaPlugins` and restoring them with `RxJavaPlugins.reset()`, but passing the scheduler in is simpler. For a `Flowable`, `test(3)` subscribes a `TestSubscriber` that requests only 3 items at first, which is how the backpressure examples below are written.

<details><summary>Full program</summary>

```java title="Search.java"
import io.reactivex.rxjava3.core.Observable;
import io.reactivex.rxjava3.observers.TestObserver;
import io.reactivex.rxjava3.schedulers.TestScheduler;
import io.reactivex.rxjava3.subjects.PublishSubject;
import java.util.List;
import java.util.concurrent.TimeUnit;

public class Search {
    static final TimeUnit MS = TimeUnit.MILLISECONDS;
    static final TestScheduler clock = new TestScheduler();

    static void log(String what) {
        System.out.println("t=" + clock.now(MS) + " " + what);
    }

    public static void main(String[] args) {
        PublishSubject<String> keys = PublishSubject.create();
        TestObserver<String> shown = keys
                .debounce(300, MS, clock)
                .doOnNext(q -> log("debounce: " + q))
                .distinctUntilChanged()
                .doOnNext(q -> log("search: " + q))
                .switchMap(q -> Observable.just("results for " + q).delay(700, MS, clock))
                .doOnNext(r -> log("shown: " + r))
                .test();
        TestObserver<String> first = keys.throttleFirst(300, MS, clock).test();
        TestObserver<String> sampled = keys.sample(300, MS, clock).test();

        List<String> typed = List.of("r", "re", "rea", "reac", "react", "reacti", "react", "reactive");
        List<Long> at = List.of(0L, 100L, 200L, 700L, 800L, 1450L, 1550L, 2000L);
        for (int i = 0; i < typed.size(); i++) {
            clock.advanceTimeTo(at.get(i), MS);
            keys.onNext(typed.get(i));
        }
        clock.advanceTimeTo(3500, MS);
        keys.onComplete();

        shown.assertValues("results for react", "results for reactive").assertComplete();
        System.out.println("assertions passed");
        System.out.println("throttleFirst: " + first.values());
        System.out.println("sample: " + sampled.values());
    }
}
```

</details>

<Quiz id="q3" />

## Subjects: hot streams you push into {#subjects}

Every source so far was cold. A *subject* is both an `Observable` and an `Observer`. You call `onNext`, `onError` and `onComplete` on it yourself, and it passes each item to all the subscribers it has at that moment, so one item reaches many subscribers. A subject is hot: an item pushed before you subscribe is gone, unless the subject keeps it for latecomers. The four subjects differ in what they hand a subscriber, and the difference shows most clearly for a late one.

In the program for this table, an early subscriber joins first. The subject then receives online and typing, a late subscriber joins, and the subject receives idle and completes. The `BehaviorSubject` was created with the starting value offline.

| Subject | Early subscriber gets | Late subscriber gets | Typical use |
|---|---|---|---|
| `PublishSubject` | online, typing, idle | idle | events such as clicks and keystrokes |
| `BehaviorSubject` | offline, online, typing, idle | typing, idle | a current state, such as a user's status |
| `ReplaySubject` | online, typing, idle | online, typing, idle | a history that every newcomer needs |
| `AsyncSubject` | idle | idle | only the final value, sent on completion |

A subject is a convenient bridge from callback code, such as a listener, into a pipeline; a chat client's typing indicator is a `PublishSubject` of typing events followed by `debounce`. Subjects come with three cautions.

- A subject has no backpressure. Its `Flowable` counterparts are the *processors*, such as `PublishProcessor` and `BehaviorProcessor`. The JDK's `SubmissionPublisher` from the [previous chapter](/reactive-programming-in-java#submission-publisher) is a hot publisher of the same kind, with a bounded buffer per subscriber.
- Calls to `onNext` must not overlap. When several threads push into one subject, wrap it with `toSerialized()`.
- A `ReplaySubject` created with `create()` keeps every item forever. For a long-lived stream, use `createWithSize` or `createWithTime` to bound it.

A class usually keeps its subject private and exposes it as an `Observable`, or through `hide()`, so that only the owner can push items.

<details><summary>Full program</summary>

```java title="Subjects.java"
import io.reactivex.rxjava3.observers.TestObserver;
import io.reactivex.rxjava3.subjects.AsyncSubject;
import io.reactivex.rxjava3.subjects.BehaviorSubject;
import io.reactivex.rxjava3.subjects.PublishSubject;
import io.reactivex.rxjava3.subjects.ReplaySubject;
import io.reactivex.rxjava3.subjects.Subject;

public class Subjects {
    static void show(String name, Subject<String> status) {
        TestObserver<String> early = status.test();
        status.onNext("online");
        status.onNext("typing");
        TestObserver<String> late = status.test();
        status.onNext("idle");
        status.onComplete();
        System.out.println(name + ": early " + early.values() + ", late " + late.values());
    }

    public static void main(String[] args) {
        show("PublishSubject", PublishSubject.create());
        show("BehaviorSubject", BehaviorSubject.createDefault("offline"));
        show("ReplaySubject", ReplaySubject.create());
        show("AsyncSubject", AsyncSubject.create());
    }
}
```

```text output-of="subjects"
PublishSubject: early [online, typing, idle], late [idle]
BehaviorSubject: early [offline, online, typing, idle], late [typing, idle]
ReplaySubject: early [online, typing, idle], late [online, typing, idle]
AsyncSubject: early [idle], late [idle]
```

</details>

> [!DEEPER] Going deeper
> A cold source can be made hot without a subject. `share()` connects one upstream subscription to all current subscribers: the first subscriber starts the source, later ones join the running stream, and the source is disposed when the last one leaves. `publish()` returns a `ConnectableObservable` that starts only when `connect()` is called, and `replay(1).refCount()` gives late subscribers the latest item, much like a `BehaviorSubject`. This is how two screens can share one network call instead of making two.

<Quiz id="q4" />

## Schedulers: subscribeOn and observeOn {#schedulers}

A *scheduler* is RxJava's name for a place where work runs: a pool of threads or a single thread, with a way to submit tasks to it, much like an [executor](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#executors). The ones you use most are these.

| Scheduler | Threads | Use it for |
|---|---|---|
| `Schedulers.io()` | a cached pool that grows as needed and reuses idle threads | blocking I/O: files, JDBC, blocking HTTP clients |
| `Schedulers.computation()` | a fixed pool with one thread per CPU core | CPU-bound work; default for `interval`, `timer`, `delay`, `debounce` |
| `Schedulers.single()` | one shared thread | work that must run in order on one thread |
| `Schedulers.trampoline()` | the current thread, with a queue | tests, and avoiding deep recursion |
| `Schedulers.from(executor)` | your own executor | an existing pool, or virtual threads |

Two operators move work onto a scheduler, and they behave differently.

- `subscribeOn(s)` decides on which thread the subscription is made, and so where a cold source does its work. Because subscription travels upstream (Figure 1), its position in the chain does not matter. If a chain has several, the one closest to the source wins.
- `observeOn(s)` changes the thread for everything below it. Items are queued and delivered to the stages downstream on a thread of `s`. Its position matters, and every `observeOn` switches threads again.

The program below records, for each stage, the thread pool that ran it. It removes the number at the end of each thread's name so that the output is the same on every run, and it adds "(daemon)" for daemon threads.

```java title="Threads.java"
import io.reactivex.rxjava3.core.Observable;
import io.reactivex.rxjava3.schedulers.Schedulers;
import java.util.Map;
import java.util.concurrent.ConcurrentSkipListMap;

public class Threads {
    static final Map<String, String> ranOn = new ConcurrentSkipListMap<>();

    static void record(String stage) {
        Thread t = Thread.currentThread();
        String pool = t.getName().replaceAll("-\\d+$", "") + (t.isDaemon() ? " (daemon)" : "");
        ranOn.merge(stage, pool, (a, b) -> a.equals(b) ? a : a + ", " + b);
    }

    public static void main(String[] args) {
        Observable.range(1, 6)
                .map(n -> { record("1 map"); return n * n; })
                .observeOn(Schedulers.computation())
                .filter(n -> { record("2 filter"); return n % 2 == 0; })
                .subscribeOn(Schedulers.io())
                .subscribeOn(Schedulers.single())
                .blockingSubscribe(n -> record("3 subscriber"));
        ranOn.forEach((stage, pool) -> System.out.println(stage + ": " + pool));
    }
}
```

```text output-of="threads"
1 map: RxCachedThreadScheduler (daemon)
2 filter: RxComputationThreadPool (daemon)
3 subscriber: main
```

Each stage ran on exactly one pool. The map ran on `RxCachedThreadScheduler`, the thread name of the io pool. `subscribeOn(io)` is closer to the source than `subscribeOn(single)`, so the single scheduler's thread only passed the subscription on, and the io thread made the subscription to `range` and ran the source and the map. The filter is below `observeOn(computation)` and ran on `RxComputationThreadPool`. The subscriber ran on main, because `blockingSubscribe` delivers items on the thread that calls it.

![Four columns, one per thread, with time running downward: main, single, io and computation, the last three marked daemon. main calls subscribe; the single thread only passes the subscription on, along an arrow labelled subscribeOn; an io thread runs the source range and the map. An arrow through the observeOn queue carries items to the computation thread, which runs the filter, and an arrow through the blockingSubscribe queue carries them back to main, which runs the subscriber.](figures/schedulers.svg)

*Figure 3. Where each stage of the Threads pipeline ran. subscribeOn chose the thread of the source; observeOn and blockingSubscribe each hand items to another thread through a queue.*

`subscribeOn` has no effect on where a hot source emits: a subject emits on whichever thread calls `onNext`, and `interval` on its own scheduler. Interviewers like to ask what `subscribeOn` does at the end of a chain. It does the same as at the start, because it acts on the subscription, which always travels up to the source.

<Quiz id="q5" />

## Why main must wait {#main-wait}

The output above marks both RxJava pools as [daemon threads](/introduction-to-multithreading-in-java#daemon). The JVM exits when its last non-daemon thread ends, and daemon threads do not keep it running. So when a pipeline runs on RxJava's schedulers, `main` must wait for it, or the JVM can exit before the pipeline produces anything. The program below starts a one-second timer and returns, and the timer never fires.

<details><summary>Full program</summary>

```java title="NoWait.java"
import io.reactivex.rxjava3.core.Observable;
import java.util.concurrent.TimeUnit;

public class NoWait {
    public static void main(String[] args) {
        Observable.timer(1, TimeUnit.SECONDS)
                .subscribe(x -> System.out.println("timer fired"));
        System.out.println("main returns");
    }
}
```

```text output-of="nowait"
main returns
```

</details>

There are three ways to wait.

- **Blocking operators.** `blockingSubscribe`, `blockingFirst`, `blockingLast`, and `blockingGet` on a `Single`, block the calling thread until the stream is done. They are right in `main` and in tests. Inside a pipeline, or on a thread that serves many requests, they defeat the purpose of the library.
- **A latch.** A [`CountDownLatch`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#latch-barrier) of one, counted down in both `onComplete` and `onError`, lets `main` call `await` after an ordinary `subscribe`.
- **Nothing, in a long-running process.** A server or a GUI application keeps running anyway. There you keep the `Disposable` that `subscribe` returns and call `dispose()` when the result is no longer wanted, for example when a screen closes.

A common broken version of the search demo has two bugs at once. It produces the keystrokes with `Observable.just`, which emits all eight strings and completes at the same instant. `debounce` emits the item it holds when its source completes, so it passes only the last one, reactive, at once. Then the search request for reactive starts on a scheduler thread, but `main` has already returned, so the JVM exits before the result arrives and nothing is printed. Replaying the keystrokes on a virtual clock, as the search program does, fixes both.

<Quiz id="q6" />

## Flowable and backpressure strategies {#backpressure}

Backpressure, recalled from the [previous chapter](/reactive-programming-in-java#backpressure): the subscriber's `request(n)` limits how many more items the publisher may send. A `Flowable` built on a source that can pause, such as `Flowable.range`, a file read line by line with `Flowable.generate`, or a database cursor, honours `request(n)` by itself. Some sources cannot pause: mouse clicks, a sensor, a socket that keeps receiving, or any `Observable`. They produce items whether or not anyone requested them, and the program has to decide what happens to the surplus. That decision is the *backpressure strategy*.

The program for this table converts an `Observable` of 10 items, which ignores demand, to a `Flowable` with each strategy. Each subscriber requests 3 items, records what it has, and then requests 5 more.

| Source or strategy | After requesting 3 | After 5 more | What happened |
|---|---|---|---|
| `Flowable.range(1, 10)` | 1, 2, 3 | 1 to 8 | range honours demand: it sent 3, waited, then sent 5 |
| `BUFFER` | 1, 2, 3 | 1 to 8 | the 7 unrequested items waited in an unbounded queue |
| `DROP` | 1, 2, 3 | 1, 2, 3 | items 4 to 10 arrived with no demand and were thrown away |
| `LATEST` | 1, 2, 3 | 1, 2, 3, 10 | only the newest unrequested item was kept |
| `ERROR` | 1, 2, 3 | 1, 2, 3, then `MissingBackpressureException` | item 4 arrived with no demand |
| `onBackpressureBuffer(4)` | 1, 2, 3 | 1, 2, 3, then `MissingBackpressureException` | items 4 to 7 filled the buffer and item 8 overflowed it |

The same strategies exist as operators on any `Flowable`: `onBackpressureBuffer`, `onBackpressureDrop` and `onBackpressureLatest`. They are also the second argument of `Flowable.create`, which builds a `Flowable` from an emitter. The choice depends on the data.

- **Buffer** when every item matters and bursts are short. An unbounded buffer trades memory for completeness and ends in an `OutOfMemoryError` if the consumer never catches up, so production code gives it a capacity and decides what happens on overflow. With a capacity of 4, the buffer filled with items 4 to 7, and item 8 failed the stream at once, ahead of the buffered items.
- **Drop** when gaps are harmless, such as mouse movements or frequent sensor readings.
- **Latest** when only the current value matters, such as a price shown on a screen.
- **Error** when a surplus means a bug, so that the program fails loudly.

A strategy matters only where unrequested items can arrive, and on a source that honours demand it does harm. Putting `onBackpressureBuffer()` between `Flowable.range` and `observeOn` makes the operator request every item from `range` at once, so all of them pile up in its unbounded queue while `observeOn` takes 128 at a time from it. Without the operator, `range` sends exactly what `observeOn` requests, 128 and then more as it delivers them, and nothing waits in memory.

<details><summary>Full program</summary>

```java title="Backpressure.java"
import io.reactivex.rxjava3.core.BackpressureStrategy;
import io.reactivex.rxjava3.core.Flowable;
import io.reactivex.rxjava3.core.Observable;
import io.reactivex.rxjava3.subscribers.TestSubscriber;

public class Backpressure {
    // A subscriber that asks for 3 items at first; errors is a protected field of TestSubscriber.
    static class Slow extends TestSubscriber<Integer> {
        Slow() { super(3); }

        String error() {
            return errors.isEmpty() ? "" : ", then " + errors.get(0).getClass().getSimpleName();
        }
    }

    // Subscribe, look at what arrived, then ask for 5 more.
    static void show(String name, Flowable<Integer> source) {
        Slow slow = new Slow();
        source.subscribe(slow);
        String first = slow.values().toString();
        slow.request(5);
        System.out.println(name + ": " + first + " -> " + slow.values() + slow.error());
    }

    public static void main(String[] args) {
        Observable<Integer> burst = Observable.range(1, 10);   // pushes 10 items, ignoring demand
        show("Flowable.range", Flowable.range(1, 10));
        show("BUFFER", burst.toFlowable(BackpressureStrategy.BUFFER));
        show("DROP", burst.toFlowable(BackpressureStrategy.DROP));
        show("LATEST", burst.toFlowable(BackpressureStrategy.LATEST));
        show("ERROR", burst.toFlowable(BackpressureStrategy.ERROR));
        show("onBackpressureBuffer(4)", burst.toFlowable(BackpressureStrategy.MISSING).onBackpressureBuffer(4));
        System.out.println("Flowable.bufferSize(): " + Flowable.bufferSize());
    }
}
```

```text output-of="backpressure"
Flowable.range: [1, 2, 3] -> [1, 2, 3, 4, 5, 6, 7, 8]
BUFFER: [1, 2, 3] -> [1, 2, 3, 4, 5, 6, 7, 8]
DROP: [1, 2, 3] -> [1, 2, 3]
LATEST: [1, 2, 3] -> [1, 2, 3, 10]
ERROR: [1, 2, 3] -> [1, 2, 3], then MissingBackpressureException
onBackpressureBuffer(4): [1, 2, 3] -> [1, 2, 3], then MissingBackpressureException
Flowable.bufferSize(): 128
```

</details>

<Quiz id="q7" />

## Errors: fallbacks and retry {#errors}

An error is a terminal event. Once `onError` is called the stream is over, and no later item is delivered. Error operators therefore do not resume the failed stream; they replace it with something else: a fallback item, a fallback stream, or a fresh subscription to the same source. The program for this section uses a quote service, built with `Observable.defer` so that each subscription calls the service again. Its first two calls time out and its third answers.

- `retry(2)` resubscribes up to 2 times after the first failure. The output shows attempts 1, 2 and 3, and then the subscriber gets quote 42.
- `retry(1)` followed by `onErrorReturnItem("cached quote")` makes two attempts, both of which fail. The fallback item replaces the error, and the stream completes normally.
- Mapping the items 1, 2, 0 and 4 with `n -> 12 / n`, followed by `onErrorResumeNext`, gives 12 and 6 and then fails on the division by zero. The fallback stream supplies -1 and completes, and the item 4 is never processed, because the original stream ended at the error.

A retry is a resubscription. It works because the source is cold: each subscription runs the `defer` lambda again and makes a new call. Retrying a stream built on a subject that has already failed only receives the same error again. Against a real service, retries also need a pause and a limit, which `retryWhen` provides; without a delay, a service that is down receives a burst of identical failing calls.

<details><summary>Full program</summary>

```java title="Errors.java"
import io.reactivex.rxjava3.core.Observable;
import java.io.IOException;
import java.util.concurrent.atomic.AtomicInteger;

public class Errors {
    static final AtomicInteger attempts = new AtomicInteger();

    // A quote service that times out on its first two calls and answers on the third.
    static final Observable<String> quote = Observable.defer(() -> {
        int n = attempts.incrementAndGet();
        System.out.println("  attempt " + n);
        return n < 3 ? Observable.error(new IOException("timeout " + n)) : Observable.just("quote 42");
    });

    public static void main(String[] args) {
        System.out.println("retry(2):");
        quote.retry(2).subscribe(q -> System.out.println("  got " + q),
                e -> System.out.println("  failed: " + e.getMessage()));

        attempts.set(0);
        System.out.println("retry(1), then a fallback:");
        quote.retry(1).onErrorReturnItem("cached quote")
                .subscribe(q -> System.out.println("  got " + q));

        System.out.println("an error ends the stream:");
        Observable.just(1, 2, 0, 4).map(n -> 12 / n)
                .onErrorResumeNext(e -> Observable.just(-1))
                .subscribe(n -> System.out.println("  got " + n), e -> System.out.println("  failed"),
                        () -> System.out.println("  done"));
    }
}
```

```text output-of="errors"
retry(2):
  attempt 1
  attempt 2
  attempt 3
  got quote 42
retry(1), then a fallback:
  attempt 1
  attempt 2
  got cached quote
an error ends the stream:
  got 12
  got 6
  got -1
  done
```

</details>

> [!DEEPER] Going deeper
> An error can also occur after the subscriber has stopped listening, for example when a `flatMap` disposes its other inner streams after one of them failed and a second one fails too. The Reactive Streams rules allow only one terminal signal, so RxJava cannot deliver the second error. It wraps the error in an `UndeliverableException` and passes it to `RxJavaPlugins.onError`, which by default prints the stack trace and hands the error to the thread's uncaught-exception handler. Applications usually install a handler with `RxJavaPlugins.setErrorHandler` that logs such errors, because they are normally harmless leftovers of a cancelled operation.

<Quiz id="q8" />

## Project Reactor and Spring WebFlux {#reactor}

Project Reactor is the other major Reactive Streams library for Java, and the one under Spring WebFlux. It has two types instead of five. `Flux<T>` carries any number of items and always supports backpressure, like `Flowable`. `Mono<T>` carries zero or one item and covers `Single`, `Maybe` and `Completable`, with `Mono<Void>` in the role of `Completable`. Most operators have the same names (`map`, `filter`, `flatMap`, `concatMap`, `switchMap`, `merge`, `zip`, `combineLatest`, `distinctUntilChanged`, `retry`, `onBackpressureDrop`), and those that differ are these.

| RxJava 3 | Reactor |
|---|---|
| `Flowable`, `Observable` | `Flux` |
| `Single`, `Maybe`, `Completable` | `Mono` |
| `observeOn` | `publishOn` |
| `Schedulers.io()` | `Schedulers.boundedElastic()` |
| `Schedulers.computation()` | `Schedulers.parallel()` |
| `debounce` | `sampleTimeout` |
| `throttleFirst` | `sampleFirst` |
| `onErrorReturnItem` | `onErrorReturn` |
| `onErrorResumeNext` | `onErrorResume` |
| `PublishSubject`, `ReplaySubject` | `Sinks.many().multicast()`, `Sinks.many().replay()` |
| `blockingFirst`, `blockingLast` | `blockFirst`, `blockLast` |
| `TestScheduler` with `test()` | `StepVerifier.withVirtualTime` |

Unlike RxJava's io pool, `boundedElastic` caps its number of threads.

Spring WebFlux lets a controller method return a `Mono<Order>` or a `Flux<Order>` instead of an `Order`. It usually runs on Netty with a small set of [event-loop threads](/reactive-programming-in-java#event-loop), about one per CPU core, and each of them serves many connections. That design pays off only if nothing on the path blocks. A JDBC query or a `Thread.sleep` inside a handler blocks an event-loop thread and stalls every request that thread serves. Blocking calls must be moved off the event loop with `subscribeOn(Schedulers.boundedElastic())`, or replaced by non-blocking drivers. For SQL databases that means R2DBC, which emits rows, or objects mapped from rows, as they are requested; a JDBC `ResultSet` is a blocking cursor and does not belong in a reactive stream. Since Java 21, [virtual threads](/reactive-programming-in-java#virtual-threads) let ordinary blocking code on Spring MVC serve many concurrent requests too, which leaves reactive libraries their real strength: streams of events in time, combined, thinned out and given backpressure. The [Spring Boot guide](/the-ultimate-spring-boot-guide-from-fundamentals-to-production-ready-rest-apis) builds REST APIs in the classic, blocking style.

## A last exercise {#exercise}

A stock monitor merges two price feeds. Feed A emits every 400 ms and feed B every 700 ms, both starting at time 0, so their first items arrive at 400 and 700 ms. The monitor applies `debounce` to the merged stream to "wait until the price is stable".

**Problem.** (a) Which items does `debounce(250, MILLISECONDS)` pass during the first 2500 ms, and when? (b) What does `debounce(450, MILLISECONDS)` pass, and what does that say about the monitor?

> [!SOLUTION] Show solution
>
> 1. List the arrivals up to 2500 ms in time order. A arrives at multiples of 400 and B at multiples of 700:
>
>    $$
>    \begin{aligned}
>    \text{A: } & 400,\ 800,\ 1200,\\
>               & 1600,\ 2000,\ 2400\\
>    \text{B: } & 700,\ 1400,\ 2100
>    \end{aligned}
>    $$
>
> 2. `debounce(250)` passes an item only if the next item arrives more than 250 ms later, and it emits the item 250 ms after its arrival. The gaps after A1 at 400, A2 at 800, A4 at 1600 and B3 at 2100 are 300, 400, 400 and 300 ms; every other gap is 100 or 200 ms. So the passing items are
>
>    $$
>    \begin{aligned}
>    &\text{A1 at } 400 + 250 = 650,\\
>    &\text{A2 at } 800 + 250 = 1050,\\
>    &\text{A4 at } 1600 + 250 = 1850,\\
>    &\text{B3 at } 2100 + 250 = 2350.
>    \end{aligned}
>    $$
>
>    A6 arrived at 2400, and its pause has not ended by 2500. Four of the 9 arrivals passed.
>
> 3. The pattern of arrivals repeats every 2800 ms, the least common multiple of 400 and 700, and the longest gap in it is 400 ms. `debounce(450)` needs a gap longer than 450 ms, so it passes nothing at all, ever.
>
> 4. `debounce` waits for a quiet feed, and a busy feed is never quiet, so the monitor cannot detect a stable price this way. To show a calm price at a steady rate, `sample` is the right operator. To react only to large moves, a `filter` on the difference from the last reported price does the job.

<details><summary>Full program</summary>

```java title="Feeds.java"
import io.reactivex.rxjava3.core.Observable;
import io.reactivex.rxjava3.schedulers.TestScheduler;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.TimeUnit;

public class Feeds {
    static final TimeUnit MS = TimeUnit.MILLISECONDS;

    public static void main(String[] args) {
        for (long window : new long[] {250, 450}) {
            TestScheduler clock = new TestScheduler();
            Observable<String> a = Observable.interval(400, MS, clock).map(i -> "A" + (i + 1));
            Observable<String> b = Observable.interval(700, MS, clock).map(i -> "B" + (i + 1));
            List<String> passed = new ArrayList<>();
            Observable.merge(a, b)
                    .debounce(window, MS, clock)
                    .subscribe(x -> passed.add(x + "@" + clock.now(MS)));
            clock.advanceTimeTo(2500, MS);
            System.out.println("debounce(" + window + "): " + passed);
        }
    }
}
```

```text output-of="feeds"
debounce(250): [A1@650, A2@1050, A4@1850, B3@2350]
debounce(450): []
```

</details>
