---
title: "CompletableFuture: Asynchronous Pipelines"
slug: "completablefuture-async-pipelines"
date: "2026-12-14"
updated: "2026-12-14"
description: "A CompletableFuture is a result that is not there yet, with steps attached that run when it arrives. This chapter builds pipelines with thenApply, thenCompose, thenCombine, allOf and anyOf, and covers the parts that are easy to get wrong: the common pool, wrapped exceptions, timeouts, threads and cancellation."
tags: [java, concurrency, completablefuture, asynchronous-programming, futures, executors, error-handling, timeouts, cancellation]
series: "Java"
series_order: 65
teaches: [supplyasync-and-executors, thenapply-thencompose, thencombine-allof-anyof, completablefuture-error-handling, completablefuture-timeouts, async-variants-and-threads, completablefuture-cancellation, callbacks-and-futures, completablefuture-composition]
mentions: [callable-and-future, executor-framework, fork-join-pool, countdownlatch, thread-interruption, parallel-streams, monads, applicatives, railway-oriented-programming, checked-exceptions-in-lambdas, virtual-threads, structuredtaskscope]
prerequisites: [callable-and-future, executor-framework, lambda-expressions, functional-interface]
merged_from: []
---

Programs spend much of their time waiting: for a database, for a web service, for a file on a slow disk. The simplest way to wait is to block a thread until the answer is there, and [virtual threads](/java-virtual-threads) have made that cheap again. For most of Java's history, though, a waiting thread was expensive, because every Java thread was an operating-system thread with a stack of its own. The JDK's answer was to keep the caller from waiting: start the work, describe what should happen to its result, and let the result arrive when it arrives.

`CompletableFuture`, added in Java 8, is that description. It is a value that stands for a result not yet known, and it has operations you know from `Optional` and `Stream`: `thenApply` plays the part of `map`, `thenCompose` the part of `flatMap`, and failures travel on a separate track. This chapter builds pipelines with it and looks closely at the parts that are easy to get wrong: threads, failures, timeouts and cancellation.

**Prerequisites:** [the concurrency guide](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism) for executors, `Future` and `CountDownLatch`, and [functional interfaces](/java-functional-interfaces) for `Supplier`, `Function` and `Consumer`. [Optional](/optional-done-right) helps with the comparison to `map` and `flatMap`.

## Three ways to wait for a reply {#waiting}

Suppose a method needs a user's details from a remote service, and the reply takes a while. There are three ways to write the code that uses the reply.

**Blocking.** The caller sends the request, and its thread waits until the reply arrives. The code reads from top to bottom. The cost is the thread, which keeps its stack while it does nothing. A blocked thread uses no CPU time; it wastes memory and a share of the limited number of threads a machine can run, which matters to a server with thousands of requests in flight.

**Callbacks.** The caller passes a function along with the request and moves on at once. When the reply arrives, some other thread calls the function with it. The trouble starts when steps depend on each other: the second request must be sent from inside the first callback, the third from inside the second, and every level needs its own way to report an error. Combining two independent replies needs shared state and a count of who has arrived. The code grows into deep nesting.

**Futures.** The request returns at once with an object that stands for the reply that will come. The caller attaches the next steps to that object, and they run when the reply arrives. A future is an ordinary value: a method can return it, combine it with others, or hand it to a framework that responds when it completes. The code is flat, as with blocking, and the caller's thread is free, as with callbacks.

Asynchronous code changes who waits. If the work behind a future is itself a blocking call, a thread is blocked for the whole call; it is simply a thread other than the caller's. Only when the work is truly non-blocking, so that the reply arrives as an event, does no thread wait at all. Figure 1 compares the three cases, and [the section on executors](#starting) shows why it matters.

![Three timelines with two lanes each. In the first, Future.get, the caller is blocked in get until the reply arrives while a worker is blocked in the remote call. In the second, supplyAsync around a blocking call, the caller is free, a worker is blocked in the remote call and then runs the next step. In the third, a callback API adapted with complete, the caller is free and no thread waits until the reply arrives, when an I/O thread runs the next step.](figures/who-waits.svg)

*Figure 1. Who waits for a slow reply. Wrapping a blocking call in a future frees the caller and blocks a worker instead; only a non-blocking source leaves every thread free.*

## From Future to CompletableFuture {#from-future}

Java 5 introduced `java.util.concurrent.Future`, a handle to a result that an executor computes on another thread. Its only way to obtain the result is `get`, which blocks. The caller may do other work first, but sooner or later it must wait, and every step that needs the result comes after that wait. `CompletableFuture` lets the caller attach the next step instead.

In the program below, `price("coffee")` stands for a slow remote call and returns 600 cents (six letters times 100), and `withTax` adds 20 percent, so both versions print 720. The `Future` version calls `get` and blocks. The `CompletableFuture` version calls `thenApply(OldFuture::withTax)`, which does not wait: it registers a function to run when the price is known and returns at once with a new future for the taxed price. The final `join` is there only because `main` must wait to print.

<details><summary>Future and CompletableFuture side by side</summary>

```java id="oldfuture-future"
        ExecutorService pool = Executors.newFixedThreadPool(2);
        Future<Integer> price = pool.submit(() -> price("coffee"));
        // ... other work; then the caller must block to go on:
        int total = withTax(price.get());
        System.out.println("Future:            " + total);
        pool.shutdown();
```

```java id="oldfuture-completable"
        CompletableFuture<Integer> total = CompletableFuture
                .supplyAsync(() -> price("coffee"))
                .thenApply(OldFuture::withTax);
        // ... the next step is attached; nobody is blocked yet
        System.out.println("CompletableFuture: " + total.join());
```

```text id="oldfuture-out" output-of="oldfuture"
Future:            720
CompletableFuture: 720
```

</details>

The name says what else is new. A `Future` is completed by the executor that runs its task and by nothing else. A `CompletableFuture` can be completed by any code that holds it, exactly once:

```java id="manual"
        CompletableFuture<String> answer = new CompletableFuture<>();
        System.out.println("done?     " + answer.isDone());
        System.out.println("getNow:   " + answer.getNow("not yet"));

        Thread worker = new Thread(() -> answer.complete("42"));
        worker.start();
        System.out.println("join:     " + answer.join());

        System.out.println("again?    " + answer.complete("43"));
        System.out.println("still:    " + answer.join());
        worker.join();
```

<details><summary>Output</summary>

```text id="manual-out" output-of="manual"
done?     false
getNow:   not yet
join:     42
again?    false
still:    42
```

</details>

Before the worker runs, `isDone` is false and `getNow("not yet")` returns its argument. `join` waits until the worker calls `complete("42")`. The second call, `complete("43")`, returns false and changes nothing: the first completion wins for good. (Only `obtrudeValue` and `obtrudeException` overwrite it, and they exist for error recovery.) That makes a completed future safe to share between threads, and makes `CompletableFuture` an adapter for any callback API: create an incomplete future, complete it from the callback, and return it. [The thenCompose section](#compose) does exactly that.

Other languages call the two sides a *promise* (the side that completes) and a *future* (the side that reads). Java puts both in one class. The interface it implements, `CompletionStage`, declares the chaining methods. Returning a `CompletableFuture` as a `CompletionStage` does not protect it, though: `toCompletableFuture()` on it returns the same object, which the caller can then complete. To hand out a stage that really cannot be completed from outside, return `minimalCompletionStage()` (Java 9).

<Quiz id="q1" />

## Starting work: supplyAsync, runAsync and executors {#starting}

Two static factories start asynchronous work. `supplyAsync` runs a `Supplier` and completes the future with its result. `runAsync` runs a `Runnable` and completes a `CompletableFuture<Void>` with `null` when it finishes. Each has a second form that takes the `Executor` to run on.

<details><summary>supplyAsync and runAsync, with and without an executor</summary>

```java id="asyncbasics"
        CompletableFuture<Integer> answer =
                CompletableFuture.supplyAsync(() -> 6 * 7);
        CompletableFuture<Void> audit =
                CompletableFuture.runAsync(() -> log.add("audited"));

        ExecutorService io = Executors.newFixedThreadPool(4);
        CompletableFuture<String> page =
                CompletableFuture.supplyAsync(() -> "<html>", io);

        System.out.println(answer.join() + " " + audit.join()
                + " " + log + " " + page.join());
        io.shutdown();
```

```text id="asyncbasics-out" output-of="asyncbasics"
42 null [audited] <html>
```

</details>

Without an executor, the work runs in `ForkJoinPool.commonPool()`, the same pool that runs [parallel streams](/parallel-streams#how-parallel). By default its parallelism is one less than the number of processors the JVM sees (`Runtime.availableProcessors()`), with a minimum of 1: 7 workers when the JVM sees 8 processors. A [system property](/parallel-streams#tuning), `ForkJoinPool.common.parallelism` in the package `java.util.concurrent`, can set it at startup. Everything in the JVM shares it. That is right for short computations and wrong for anything that blocks.

A common misunderstanding is that while a `CompletableFuture` waits for its data, no thread is blocked. The next program tests it. Its supplier makes a blocking call that never returns, standing in for a remote service that does not answer, and `main` waits until the worker has reached that call and then looks at the worker:

```java title="StillBlocked.java"
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CountDownLatch;

public class StillBlocked {

    public static void main(String[] args) throws InterruptedException {
        CountDownLatch reply = new CountDownLatch(1); // never opens
        CompletableFuture<Thread> worker = new CompletableFuture<>();
        CompletableFuture<String> userDetails =
                CompletableFuture.supplyAsync(() -> {
                    worker.complete(Thread.currentThread());
                    try {
                        reply.await();                   // a blocking call
                    } catch (InterruptedException e) {
                        Thread.currentThread().interrupt();
                    }
                    return "Asha";
                });
        userDetails.thenAccept(d -> System.out.println("User details: " + d));

        Thread w = worker.join();
        while (w.getState() != Thread.State.WAITING) {
            Thread.sleep(10);
        }
        System.out.println("worker: " + w.getState() + ", daemon " + w.isDaemon());
        System.out.println("main returns, and the JVM exits anyway");
    }
}
```

```text id="stillblocked-out" output-of="StillBlocked"
worker: WAITING, daemon true
main returns, and the JVM exits anyway
```

The worker is in state `WAITING`, parked inside `await` for as long as the call lasts. The future did not remove the wait; it moved it from the caller to a common-pool worker. A server that starts one such call per request runs out of workers as soon as 7 replies are slow, and then nothing else on the common pool can run.

The second lesson is the daemon flag. Common-pool workers are daemon threads, and the JVM exits when its last non-daemon thread ends, so it exited as soon as `main` returned, with the worker still blocked, and a later reply would never reach the `thenAccept` callback. A `main` that attaches callbacks must `join` the final future.

The program below starts one blocking task for each common-pool worker, then submits one more task that only counts down a latch. That task did not start within 500 ms, because it waited for a free worker. The same task on its own executor ran at once, and the common-pool task ran once the blocking calls returned.

<details><summary>Saturating the common pool</summary>

```java id="pitfall-saturate"
        int workers = ForkJoinPool.getCommonPoolParallelism();
        CountDownLatch busy = new CountDownLatch(workers);
        CountDownLatch gate = new CountDownLatch(1);
        for (int i = 0; i < workers; i++) {
            CompletableFuture.runAsync(() -> {
                busy.countDown();
                blockOn(gate);              // e.g. a slow HTTP call
            });
        }
        busy.await();                       // every worker is blocked

        CountDownLatch ran = new CountDownLatch(1);
        CompletableFuture.runAsync(ran::countDown);
        System.out.println("one more task started while they block: "
                + ran.await(500, MILLISECONDS));
```

```java id="pitfall-isolate"
        ExecutorService io = Executors.newFixedThreadPool(4);
        CountDownLatch ranOnIo = new CountDownLatch(1);
        CompletableFuture.runAsync(ranOnIo::countDown, io);
        System.out.println("same task on its own executor: "
                + ranOnIo.await(5, SECONDS));

        gate.countDown();                   // the blocking calls return
        System.out.println("common-pool task once a worker was free: "
                + ran.await(5, SECONDS));
        io.shutdown();
```

```text id="pitfall-out" output-of="pitfall"
one more task started while they block: false
same task on its own executor: true
common-pool task once a worker was free: true
```

</details>

The pool did not add a worker to make up for the blocked ones. A [`ForkJoinPool`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#forkjoin) does that only for code that announces it is about to block, through `ForkJoinPool.managedBlock`. `CountDownLatch.await` and `Thread.sleep` make no such announcement.

> [!WARNING]
> Every `supplyAsync` and every `*Async` method called without an executor, and every parallel stream, share the same few threads. A few blocking calls there can stall unrelated work across the whole application, and the symptom, work that is slow for no visible reason, is hard to trace. Give blocking work an executor of its own: a fixed pool sized for the expected number of waits or, since Java 21, a [virtual thread](/java-virtual-threads#creating) per task. Keep the common pool for computation.

> [!DEEPER] Going deeper
> The default executor changed in JDK 25. In older JDKs such as JDK 21, `CompletableFuture` used the common pool only if its parallelism was greater than 1. Otherwise, which is the default on a machine with one or two cores, it started a new thread for every asynchronous task. JDK 25 always uses the common pool: the class obtains it through an internal method, `ForkJoinPool.asyncCommonPool()`, which raises a parallelism of 0 (possible only when a system property sets it) to 2. Timeouts and delays moved as well. The common pool's own delay scheduler, a single daemon thread, now fires them.

<Quiz id="q2" />

## Transforming: thenApply, thenAccept and thenRun {#transform}

A pipeline of futures is built before any value exists. In the next program the source is a future nobody has completed yet, with three steps attached, one for each shape of function. Before `complete` is called, nothing has run and the log is empty. Completing the source with the order `"3 coffee"` sends the value through all three steps.

<details><summary>A pipeline that runs only when its source completes</summary>

```java id="transforming"
        CompletableFuture<String> order = new CompletableFuture<>();

        CompletableFuture<Integer> quantity =            // Function
                order.thenApply(s -> Integer.parseInt(s.split(" ")[0]));
        CompletableFuture<Void> logged =                 // Consumer
                quantity.thenAccept(q -> log.add("quantity " + q));
        CompletableFuture<Void> done =                   // Runnable
                logged.thenRun(() -> log.add("order logged"));

        System.out.println("before: " + quantity.isDone() + " " + log);
        order.complete("3 coffee");
        done.join();
        System.out.println("after:  " + quantity.join() + " " + log);
```

```text id="transforming-out" output-of="transforming"
before: false []
after:  3 [quantity 3, order logged]
```

</details>

The three methods differ only in the shape of the function they accept, and so in the type of the future they return:

- `thenApply` takes a `Function` from `T` to `U` and returns `CompletableFuture<U>`.
- `thenAccept` takes a `Consumer<T>` and returns `CompletableFuture<Void>`.
- `thenRun` takes a `Runnable` and returns `CompletableFuture<Void>`.

The declared parameter types use the usual wildcards, such as `Function<? super T, ? extends U>`, so a function written for a supertype also fits.

`thenApply` is `map`: it transforms the value inside the future without taking it out. `thenAccept` and `thenRun` end a chain with a side effect, but they still return a future, which completes when the side effect has happened. Returning that future, instead of discarding it, lets the caller wait for the effect and learn whether it failed.

## Chaining dependent steps: thenCompose {#compose}

Often the next step is itself asynchronous. Looking up a user's orders needs the user first, and both lookups take time. The program below starts from a callback API, `findUser` and `findOrders`, each of which answers on a thread of its own. The first half of `main` uses the callbacks directly. The second half adapts each call to a future and chains the two:

```java id="callbackchain-key"
    // The adapter: an incomplete future, completed from the callback.
    static CompletableFuture<String> user(int id) {
        CompletableFuture<String> result = new CompletableFuture<>();
        findUser(id, result::complete);
        return result;
    }

    public static void main(String[] args) throws InterruptedException {
        CountDownLatch printed = new CountDownLatch(1);
        findUser(7, user ->
                findOrders(user, orders -> {     // a callback inside a callback
                    System.out.println("callbacks:   " + orders);
                    printed.countDown();
                }));
        printed.await();

        CompletableFuture<List<String>> flat =
                user(7).thenCompose(CallbackChain::orders);
        System.out.println("thenCompose: " + flat.join());
    }
```

<details><summary>Full program and output</summary>

```java title="CallbackChain.java"
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CountDownLatch;
import java.util.function.Consumer;

public class CallbackChain {

    // A callback API: each answer arrives later, on a thread of its own.
    static void findUser(int id, Consumer<String> onUser) {
        new Thread(() -> onUser.accept("user" + id)).start();
    }

    static void findOrders(String user, Consumer<List<String>> onOrders) {
        List<String> orders = List.of(user + "-A", user + "-B");
        new Thread(() -> onOrders.accept(orders)).start();
    }

    // The adapter: an incomplete future, completed from the callback.
    static CompletableFuture<String> user(int id) {
        CompletableFuture<String> result = new CompletableFuture<>();
        findUser(id, result::complete);
        return result;
    }

    static CompletableFuture<List<String>> orders(String user) {
        CompletableFuture<List<String>> result = new CompletableFuture<>();
        findOrders(user, result::complete);
        return result;
    }

    public static void main(String[] args) throws InterruptedException {
        CountDownLatch printed = new CountDownLatch(1);
        findUser(7, user ->
                findOrders(user, orders -> {     // a callback inside a callback
                    System.out.println("callbacks:   " + orders);
                    printed.countDown();
                }));
        printed.await();

        CompletableFuture<List<String>> flat =
                user(7).thenCompose(CallbackChain::orders);
        System.out.println("thenCompose: " + flat.join());
    }
}
```

```text id="callbackchain-out" output-of="CallbackChain"
callbacks:   [user7-A, user7-B]
thenCompose: [user7-A, user7-B]
```

</details>

Both halves print the same two orders. In the callback version the second request is sent from inside the first callback, and the printing happens one level deeper. A third dependent step would add a third level, and no level can report a failure. The adapted version is one flat expression whose value is the result, and a failure in either lookup would travel along it as the failure of the future.

The step from a user to the orders is a function that returns a future. With `thenApply`, the result would be a future whose value is another future, which must be joined twice. `thenCompose` takes a function that returns a `CompletionStage` and flattens the two layers into one, as Figure 2 shows.

![Top: user(7).thenApply(orders) gives an outer CompletableFuture holding an inner CompletableFuture holding the list user7-A, user7-B, which needs two joins. Bottom: user(7).thenCompose(orders) gives one CompletableFuture holding the list, which needs one join.](figures/apply-vs-compose.svg)

*Figure 2. A function that returns a future, applied with thenApply and with thenCompose.*

<details><summary>The same chain with supplyAsync, both ways</summary>

```java id="chaining-steps"
    static CompletableFuture<String> userName(int id) {
        return CompletableFuture.supplyAsync(() -> "user" + id);
    }

    static CompletableFuture<List<String>> orders(String user) {
        return CompletableFuture.supplyAsync(
                () -> Arrays.asList(user + "-A", user + "-B"));
    }
```

```java id="chaining-compose"
        CompletableFuture<CompletableFuture<List<String>>> nested =
                userName(7).thenApply(Chaining::orders);

        CompletableFuture<List<String>> flat =
                userName(7).thenCompose(Chaining::orders);

        System.out.println(nested.join().join());
        System.out.println(flat.join());
```

```text id="chaining-out" output-of="chaining"
[user7-A, user7-B]
[user7-A, user7-B]
```

</details>

This is `flatMap` under another name, as in [the monads chapter](/monoids-functors-monads#monads): `Optional` stops at the first empty step, and `CompletableFuture` waits for the previous step. The rule for choosing is the same as for streams. If the function returns a plain value, use `thenApply`; if it returns a future, use `thenCompose`. A future of a future in a method signature is almost always a `thenApply` that should have been a `thenCompose`. The rare exception is an outer completion that means something of its own, such as "the request was accepted", around an inner one that means "the work has finished".

<Quiz id="q3" />

## Combining independent results: thenCombine, allOf and anyOf {#combine}

`thenCompose` is for steps that depend on each other. Independent results should be computed at the same time and combined when both are there, which is what `thenCombine` does for two futures. In the program below, `price("tea")` and `rate("USD")` have both started before `thenCombine` is called, and `BigDecimal::multiply` runs once, when the later of the two completes. The price is 3.50 and the rate is 1.10, and the product, 3.8500, has four decimal places because `BigDecimal` multiplication adds the scales of its operands. The siblings `thenAcceptBoth` and `runAfterBoth` take a `BiConsumer` and a `Runnable`.

For more than two futures there is `allOf`, which returns a `CompletableFuture<Void>` that completes when all its arguments have completed. It returns no values, because its arguments may have different types. For futures of one type, a short helper called `sequence` collects the values in order; once `allOf` has completed, every `join` returns at once. The prices of tea, coffee and cocoa come back as 3.50, 6.50 and 5.50.

<details><summary>thenCombine, allOf and the sequence helper</summary>

```java id="combining-combine"
        CompletableFuture<BigDecimal> inDollars = price("tea")
                .thenCombine(rate("USD"), BigDecimal::multiply);
        System.out.println("tea in USD: " + inDollars.join());
```

```java id="combining-sequence"
    static <T> CompletableFuture<List<T>> sequence(
            List<CompletableFuture<T>> futures) {
        return CompletableFuture
                .allOf(futures.toArray(new CompletableFuture<?>[0]))
                .thenApply(ignored -> futures.stream()
                        .map(CompletableFuture::join)   // all are done
                        .collect(Collectors.toList()));
    }
```

```java id="combining-allof"
        List<CompletableFuture<BigDecimal>> prices =
                Arrays.asList(price("tea"), price("coffee"),
                              price("cocoa"));
        System.out.println("all prices: " + sequence(prices).join());
```

```text id="combining-out" output-of="combining"
tea in USD: 3.8500
all prices: [3.50, 6.50, 5.50]
```

</details>

Two details come up in interviews. First, every future must be started before any is waited for. The list of price futures exists before `sequence` is called, so the calls run at the same time; creating and joining them one at a time would run them one after another. Second, if any future fails, `allOf` fails too, with a `CompletionException` that holds one of the failures, but only after *all* of the futures have completed. It neither stops early nor cancels the others.

`anyOf` completes as soon as the first of its arguments completes. It returns a `CompletableFuture<Object>`, since the arguments need not have a common type, so the result must be cast. Completing includes failing: if the first future to finish fails, `anyOf` fails, even when a slower one would have succeeded. In the program below, a mirror that throws at once beats a working mirror that is delayed by 2 seconds, and the race fails.

<details><summary>anyOf, and a race that the failure wins</summary>

```java id="anyof-anyof"
        Executor later = CompletableFuture.delayedExecutor(2, SECONDS);
        CompletableFuture<String> slow = CompletableFuture
                .supplyAsync(() -> "slow mirror", later);
        CompletableFuture<String> fast =
                CompletableFuture.supplyAsync(() -> "fast mirror");

        CompletableFuture<Object> first =
                CompletableFuture.anyOf(slow, fast);
        String winner = (String) first.join();       // Object: cast
        System.out.println("first: " + winner);
```

```java id="anyof-fails"
        CompletableFuture<String> broken = CompletableFuture
                .supplyAsync(() -> { throw new IllegalStateException(
                        "mirror down"); });
        CompletableFuture<String> working = CompletableFuture
                .supplyAsync(() -> "slow mirror", later);

        String outcome = CompletableFuture.anyOf(broken, working)
                .handle((value, error) -> error == null
                        ? "first: " + value
                        : "first to finish failed: " + error.getCause())
                .join();
        System.out.println(outcome);
```

```text id="anyof-out" output-of="anyof"
first: fast mirror
first to finish failed: java.lang.IllegalStateException: mirror down
```

</details>

A race between replicas usually wants the first *successful* answer. The JDK has no method for it, and [the last section](#rates) writes one. The two-future siblings of `anyOf`, namely `applyToEither`, `acceptEither` and `runAfterEither`, behave the same way in OpenJDK, but their specification promises less: when only one of the two fails, it makes no guarantee whether the dependent stage fails or succeeds.

<Quiz id="q4" />

## Errors travel on a second track {#errors}

A future completes either with a value or with an exception, which makes it a railway in the sense of [errors as values](/errors-as-values#railway). When a step throws, its future completes exceptionally, and every later step that transforms the value is skipped. Parsing `"x"` with `Integer.parseInt` inside `supplyAsync` and attaching two `thenApply` steps leaves both steps unrun.

![Two tracks. parse("x") on the value track throws and drops to the error track. The two thenApply steps on the value track, n * 2 and n + 1, are skipped. exceptionally with e -> 8080 leads back to the value track, which ends with 8080. Notes: handle takes both tracks and returns one value; whenComplete looks and passes the outcome on.](figures/error-track.svg)

*Figure 3. A failed step moves the pipeline to the error track, where transforming steps are skipped until a handler returns a value.*

Three methods work on the error track. `exceptionally` is *recover*: it turns an exception into a value and passes a value through untouched, so `parse("80x").exceptionally(e -> 8080)` yields 8080. `handle` is *fold*: its function receives the value and the exception, the exception is non-null exactly when the future failed, and the function returns the new result either way. `whenComplete` observes both and passes the outcome on unchanged, so a failed future stays failed. It suits logging and metrics.

<details><summary>Skipped steps, exceptionally, handle and whenComplete</summary>

```java id="errors-skip"
        AtomicInteger stagesRun = new AtomicInteger();
        CompletableFuture<Integer> result = parse("x")
                .thenApply(n -> { stagesRun.incrementAndGet();
                                  return n * 2; })
                .thenApply(n -> { stagesRun.incrementAndGet();
                                  return n + 1; });
        settle(result);
        System.out.println("failed: "
                + result.isCompletedExceptionally()
                + ", stages run: " + stagesRun.get());
```

```java id="errors-exceptionally"
        int port = parse("80x").exceptionally(e -> 8080).join();
        System.out.println("exceptionally: " + port);
```

```java id="errors-handle"
        for (String text : Arrays.asList("42", "4x2")) {
            String shown = parse(text).handle((value, error) ->
                    error == null ? "value " + value
                                  : "error " + describe(error)).join();
            System.out.println("handle: " + shown);
        }
```

```java id="errors-whencomplete"
        List<String> audit = new CopyOnWriteArrayList<>();
        CompletableFuture<Integer> audited = parse("x")
                .whenComplete((value, error) -> audit.add(error == null
                        ? "ok" : describe(unwrap(error))));
        settle(audited);
        System.out.println("whenComplete: " + audit + ", still failed: "
                + audited.isCompletedExceptionally());
```

</details>

**The CompletionException wrapper.** A handler does not always receive the exception that was thrown. Whether it sees a wrapper depends on where the exception came from, and the rule is easiest to see side by side. The next part of the program fails one future with `completeExceptionally`, attaches a step to it, and lets a supplier throw the same exception. Its code comes first, then the output of the whole program:

```java id="errors-wrapping"
        IllegalStateException boom = new IllegalStateException("boom");
        CompletableFuture<Integer> direct = new CompletableFuture<>();
        direct.completeExceptionally(boom);
        CompletableFuture<Integer> thrown = CompletableFuture
                .supplyAsync(() -> { throw boom; });

        for (CompletableFuture<Integer> f : Arrays.asList(
                direct, direct.thenApply(n -> n), thrown)) {
            String seen = f.handle((v, e) -> describe(e)).join();
            System.out.println("handle sees " + seen);
        }
```

```text id="errors-out" output-of="errors"
failed: true, stages run: 0
exceptionally: 8080
handle: value 42
handle: error CompletionException(NumberFormatException)
whenComplete: [NumberFormatException], still failed: true
handle sees IllegalStateException
handle sees CompletionException(IllegalStateException)
handle sees CompletionException(IllegalStateException)
```

An exception passed to `completeExceptionally` is stored as it is, and a handler attached directly to that future sees it bare. An exception thrown by a step, including the supplier of `supplyAsync`, is stored wrapped in a `CompletionException`, and so is an exception that reaches a future from an earlier stage. The earlier lines show the same rule: the `NumberFormatException` from `parseInt` reached `handle` inside a wrapper, and `whenComplete` printed the bare exception only because it unwrapped it first.

`join` throws the `CompletionException`. `get`, which `Future` declares, throws a checked `ExecutionException` with the real cause instead. Code that inspects exceptions should unwrap first, with a helper that returns the cause of a `CompletionException` and any other exception unchanged.

<details><summary>The unwrap helper</summary>

```java id="errors-unwrap"
    static Throwable unwrap(Throwable error) {
        return error instanceof CompletionException
                && error.getCause() != null ? error.getCause() : error;
    }
```

</details>

> [!WARNING]
> A handler that tests `e instanceof IOException` is almost always wrong, because `e` is usually the wrapper. Test `unwrap(e)` instead. The same applies to a `switch` over the exception type and to tests, which should assert on the cause of the exception that `join` throws.

**Recovering asynchronously.** `exceptionally` recovers with a value that is already known. Often the recovery is itself asynchronous: when the primary database fails, read from the replica, which returns a future. Before Java 12 the only way was a `handle` that returns a future, followed by `thenCompose(Function.identity())` to flatten it. Java 12 added `exceptionallyCompose`, which is to `exceptionally` what `thenCompose` is to `thenApply`, and `exceptionallyAsync`, which runs the recovery function on an executor.

<details><summary>Falling back to a replica, before and after Java 12</summary>

```java id="fallback8"
    static CompletableFuture<String> read() {
        return primary()
                .handle((value, error) -> error == null
                        ? CompletableFuture.completedFuture(value)
                        : replica())
                .thenCompose(Function.identity());
    }
```

```java id="fallback12"
    static CompletableFuture<String> read() {
        return primary().exceptionallyCompose(error -> replica());
    }
```

```java id="fallback-async"
        String cached = primary()
                .exceptionallyAsync(error -> "from cache")
                .join();
```

```text id="fallback-out" output-of="fallback"
from replica
from cache
```

</details>

<Quiz id="q5" />

## Timeouts: orTimeout and completeOnTimeout {#timeouts}

A remote call that never answers leaves its future incomplete forever, and every step attached to it waits with it. Java 8 offered only `get(timeout, unit)`, which blocks the caller. Java 9 added two deadlines that do not block. `orTimeout` completes the future exceptionally with a `TimeoutException` if it has not completed in time, and `completeOnTimeout` completes it with a default value instead. In the program below, futures that nobody completes reach their 300 ms deadlines and end with each outcome, while a fast future given a deadline of 5 seconds keeps its own value.

Both methods return the future they are called on, with a consequence worth seeing. The last part of the program starts a slow call on its own executor and bounds it with `orTimeout`:

<details><summary>orTimeout, completeOnTimeout and a task that keeps running</summary>

```java id="timeouts-or"
        CompletableFuture<String> noReply = new CompletableFuture<>();
        System.out.println("orTimeout:         " + outcome(
                noReply.orTimeout(300, MILLISECONDS)));
```

```java id="timeouts-complete"
        CompletableFuture<String> slow = new CompletableFuture<>();
        CompletableFuture<String> fast =
                CompletableFuture.supplyAsync(() -> "fresh");
        System.out.println("completeOnTimeout: " + outcome(
                slow.completeOnTimeout("default", 300, MILLISECONDS)));
        System.out.println("completeOnTimeout: " + outcome(
                fast.completeOnTimeout("default", 5, SECONDS)));
```

```java id="timeouts-keeps"
        ExecutorService io = Executors.newFixedThreadPool(2);
        CountDownLatch gate = new CountDownLatch(1);
        CountDownLatch finished = new CountDownLatch(1);
        CompletableFuture<String> work = CompletableFuture.supplyAsync(
                () -> {
                    CommonPoolPitfall.blockOn(gate);  // slow call
                    finished.countDown();
                    return "late result";
                }, io);
        CompletableFuture<String> bounded =
                work.orTimeout(300, MILLISECONDS);
        System.out.println("bounded:           " + outcome(bounded)
                + ", same future: " + (bounded == work));

        gate.countDown();                    // the slow call returns
        System.out.println("task ran to the end anyway: "
                + finished.await(5, SECONDS));
        System.out.println("its result:        " + outcome(work));
        io.shutdown();
```

```text id="timeouts-out" output-of="timeouts"
orTimeout:         error TimeoutException
completeOnTimeout: value default
completeOnTimeout: value fresh
bounded:           error TimeoutException, same future: true
task ran to the end anyway: true
its result:        error TimeoutException
```

</details>

The bounded future reported a `TimeoutException`, and `bounded == work` was true. After the slow call was released, the task ran to its end, and its result was thrown away because the future was already complete. A timeout completes the *future*, and the *task* that was meant to complete it carries on: it bounds how long the caller waits, and does nothing to limit the work. To stop the work as well, the task itself must be able to stop, which is the subject of [cancellation](#cancel).

Java 9 also added the parts that timeouts are built from. `delayedExecutor(delay, unit)` returns an executor that runs each task after a delay, which is how the `anyOf` example made one mirror slow. `completeAsync(supplier, executor)` completes an existing future from a supplier run on an executor. `failedFuture` and `completedStage` create finished futures, and `minimalCompletionStage` returns a new stage that completes with the same outcome but supports only the `CompletionStage` methods. Its `complete`, `join`, `get` and similar methods throw `UnsupportedOperationException`, so code that receives it can attach steps and cannot complete it.

<Quiz id="q6" />

## Which thread runs each step {#threads}

Almost every method comes in three forms: `thenApply(f)`, `thenApplyAsync(f)` and `thenApplyAsync(f, executor)`. They differ in the thread that runs `f`, and for the plain form the rule surprises many people. Thread names change from run to run, so the next program gives each thread it creates a role and prints the role of the current thread inside each step. It attaches a plain step before and after its source completes, then the two `Async` forms, then a plain step to a task still running on its own executor, and finally a step after a timeout.

<details><summary>The program that names each thread's role</summary>

```java id="which-roles"
    static final Map<Thread, String> ROLES = new ConcurrentHashMap<>();

    static String role() {
        Thread t = Thread.currentThread();
        if (ROLES.containsKey(t)) {
            return ROLES.get(t);
        }
        if (t instanceof ForkJoinWorkerThread w
                && w.getPool() == ForkJoinPool.commonPool()) {
            return "a common-pool worker";
        }
        return "a JDK timer thread";   // the only other kind here
    }

    static Thread withRole(String role, Runnable body) {
        Thread thread = new Thread(body);
        ROLES.put(thread, role);
        return thread;
    }
```

```java id="which-rule"
        CompletableFuture<String> source = new CompletableFuture<>();
        CompletableFuture<String> early =
                source.thenApply(s -> role());       // attached first

        Thread completer = withRole("the completing thread",
                () -> source.complete("x"));
        completer.start();
        completer.join();

        CompletableFuture<String> late =
                source.thenApply(s -> role());       // already done
        System.out.println("attached before completion: "
                + early.join());
        System.out.println("attached after completion:  "
                + late.join());
```

```java id="which-async"
        System.out.println("thenApplyAsync(f):          "
                + source.thenApplyAsync(s -> role()).join());
        System.out.println("thenApplyAsync(f, mine):    "
                + source.thenApplyAsync(s -> role(), mine).join());
```

```java id="which-executor"
        CountDownLatch gate = new CountDownLatch(1);
        CompletableFuture<String> onMine = CompletableFuture
                .supplyAsync(() -> {
                    CommonPoolPitfall.blockOn(gate);
                    return "x";
                }, mine)
                .thenApply(s -> role());            // attached first
        gate.countDown();
        System.out.println("after supplyAsync(s, mine): "
                + onMine.join());
```

```java id="which-timeout"
        String afterTimeout = new CompletableFuture<String>()
                .orTimeout(100, MILLISECONDS)
                .handle((value, error) -> role())
                .join();
        System.out.println("after a timeout:            "
                + afterTimeout);
```

</details>

It prints one role per line:

```text id="which-out" output-of="whichthread"
attached before completion: the completing thread
attached after completion:  the caller
thenApplyAsync(f):          a common-pool worker
thenApplyAsync(f, mine):    my executor's thread
after supplyAsync(s, mine): my executor's thread
after a timeout:            a JDK timer thread
```

The output confirms a short rule, which Figure 4 draws:

- A **plain step** runs on the thread that completes the future it is attached to, when that happens later, or on the thread that attaches it, if the future is already complete.
- An **Async step without an executor** runs in the default executor, the common pool.
- An **Async step with an executor** runs on that executor.

The specification is looser than this rule. It says only that a plain step may run on the thread that completes the future or on any other thread that calls a completion method. The rule above describes what OpenJDK does, which is one more reason to keep code independent of the thread of a plain step.

![Four rows. f.thenApply(g) with f already complete: g runs on the caller, at once. f.thenApply(g) with f completing later: g runs on the thread that completes f. f.thenApplyAsync(g): a common-pool worker. f.thenApplyAsync(g, ex): a thread of ex. Note: after a timeout, the JDK's timer thread completes f.](figures/which-thread.svg)

*Figure 4. The thread that runs a step g attached to a future f.*

The first rule has two consequences. A plain step attached to a `supplyAsync` task may run on the pool's worker or on the caller, depending on whether the task has finished when the step is attached, so code must not depend on which. And a plain step inherits the thread of whatever completed its source: the executor's thread, the thread of an HTTP client's callback or, after a timeout, the single thread that fires `CompletableFuture` timeouts.

> [!WARNING]
> A plain step after a remote call runs on the thread that completed the call. That thread may belong to a small pool that a library needs for its own I/O, or it may be the single timer thread that fires every `CompletableFuture` timeout and delay in the JVM. Blocking or slow work there delays everything else that thread serves. Use the `Async` form with an explicit executor for any step that blocks or computes for long.

The `Async` forms have a cost: each hands the step to an executor, which takes a queue operation and usually a thread switch. For a cheap step such as a field access or a small calculation, the plain form is faster.

<Quiz id="q7" />

## Cancellation and its limits {#cancel}

`Future.cancel(mayInterruptIfRunning)` asks for a task to be stopped. A `FutureTask` from an `ExecutorService` honours the argument and interrupts the thread running the task. A `CompletableFuture` cannot: any code may complete it, so it does not know which thread, if any, is working on it, and its documentation says the argument has no effect. The next program starts a task on its own executor that blocks in `CountDownLatch.await`, which throws at once if its thread is interrupted, attaches a dependent stage `length`, and calls `cancel(true)` on the task while it waits.

<details><summary>The cancellation program</summary>

```java id="cancel-cancel"
        CountDownLatch started = new CountDownLatch(1);
        CountDownLatch gate = new CountDownLatch(1);
        CountDownLatch finished = new CountDownLatch(1);
        AtomicBoolean interrupted = new AtomicBoolean();
        CompletableFuture<String> task = CompletableFuture.supplyAsync(
                () -> {
                    started.countDown();
                    try {
                        gate.await();       // throws if interrupted
                    } catch (InterruptedException e) {
                        interrupted.set(true);
                    }
                    finished.countDown();
                    return "result";
                }, io);
        CompletableFuture<Integer> length =
                task.thenApply(String::length);

        started.await();
        System.out.println("cancel(true) returned "
                + task.cancel(true));
        gate.countDown();
        System.out.println("task ran to the end:  "
                + finished.await(5, SECONDS));
        System.out.println("task was interrupted: "
                + interrupted.get());
```

```java id="cancel-states"
        System.out.println("task:   cancelled " + task.isCancelled()
                + ", failed " + task.isCompletedExceptionally());
        System.out.println("  join  throws " + thrownBy(task::join));
        System.out.println("  get   throws " + thrownByGet(task));
        System.out.println("length: cancelled " + length.isCancelled()
                + ", failed " + length.isCompletedExceptionally());
        System.out.println("  join  throws " + thrownBy(length::join));
        System.out.println("  get   throws " + thrownByGet(length));
```

</details>

Its output:

```text id="cancel-out" output-of="cancellation"
cancel(true) returned true
task ran to the end:  true
task was interrupted: false
task:   cancelled true, failed true
  join  throws CancellationException(CancellationException)
  get   throws CancellationException(CancellationException)
length: cancelled false, failed true
  join  throws CompletionException(CancellationException)
  get   throws ExecutionException(CancellationException)
```

The task was never interrupted; it ran to its end, and its result was discarded. What `cancel` does is complete the future with a `CancellationException`, much like `completeExceptionally`. The cancelled future reports both cancelled and completed exceptionally, and `join` and `get` both throw a `CancellationException` without a `CompletionException` around it. In JDK 25 the thrown exception is a new one whose cause is the stored exception, so that its stack trace shows where the caller waited, which is why the output shows one inside the other. JDK 21 still threw the stored exception itself.

The dependent stage `length` was not cancelled. It failed like any step whose source failed, and follows the rules of [the errors section](#errors): `join` throws a `CompletionException` and `get` an `ExecutionException`, each with the cancellation as its cause. Cancellation also travels only downstream: cancelling `length` would leave `task` untouched.

Java 19 added three methods to `Future` that describe the outcome without catching anything. `state()` returns `RUNNING`, `SUCCESS`, `FAILED` or `CANCELLED`, and `resultNow` and `exceptionNow` return the value or the exception of a finished future. They suit a `switch`. The dependent of a cancelled future reports `FAILED`, and `exceptionNow` throws an `IllegalStateException` for a cancelled future, so the `CANCELLED` branch must not call it.

<details><summary>state(), resultNow and exceptionNow in a switch</summary>

```java id="states"
        CompletableFuture<Integer> running = new CompletableFuture<>();
        CompletableFuture<Integer> cancelled =
                new CompletableFuture<>();
        cancelled.cancel(false);
        List<CompletableFuture<Integer>> futures = List.of(
                running,
                CompletableFuture.completedFuture(42),
                CompletableFuture.failedFuture(
                        new IllegalStateException("boom")),
                cancelled,
                cancelled.thenApply(n -> n + 1));
        for (CompletableFuture<Integer> f : futures) {
            System.out.println(inspect(f));
        }
```

```text id="states-out" output-of="futurestates"
RUNNING
SUCCESS 42
FAILED java.lang.IllegalStateException: boom
CANCELLED
FAILED java.util.concurrent.CancellationException
```

</details>

To stop the work itself, the work must cooperate. Run it on a thread you control and interrupt that thread, or pass it a flag or a future that it checks between steps. This is laborious, and it is one of the main reasons for [structured concurrency](/structured-concurrency#cancellation), a preview API in Java 25, where cancelling a scope interrupts every task inside it.

<Quiz id="q8" />

## A monad over time {#monad}

[The monads chapter](/monoids-functors-monads#monads) described a monad as a context with two operations: one that puts a plain value into the context, and a `flatMap` that sequences steps and lets the type decide what happens between them. For `CompletableFuture` the context is time, because the value may not exist yet. `completedFuture` puts a value into the context, `thenApply` is `map`, `thenCompose` is `flatMap`, and what happens between two steps is waiting. The failure track makes it a railway as well, with `exceptionally` as recover and `handle` as fold.

The independent combinations are the [applicative](/monoids-functors-monads#applicatives) operations: `thenCombine` is `map2`, and `sequence` turns a list of futures into a future of a list, like the `sequence` of [errors as values](/errors-as-values#results-in-streams).

The functor and monad laws hold when outcomes are compared as a value or an unwrapped cause (a step may add a `CompletionException` wrapper, as [the errors section](#errors) showed) and when the functions given to `thenCompose` report failure by returning a failed future rather than by throwing. Unlike `Optional`, a future treats `null` as an ordinary value. The laws are what make refactoring safe: a chain of `thenCompose` calls can be split into methods or regrouped without changing what it computes. It will not necessarily keep the same threads.

## Exchange rates from three providers {#rates}

A ledger that records postings in several currencies needs current exchange rates. Several providers offer them, each answering over the network slowly and sometimes not at all, so asking all at once and combining the answers suits `CompletableFuture`.

A `Rate` is a record of two currencies, a value and the name of its source, and a `RateProvider` is anything that can fetch one, possibly blocking and possibly throwing `IOException` or `InterruptedException`. For the demonstration, a fake provider sleeps for a fixed time and then answers or fails, with no randomness. Fetching wraps the blocking call in `supplyAsync` on an executor meant for blocking. A `Supplier` cannot throw checked exceptions, so they are wrapped in `CompletionException`, the wrapper that `CompletableFuture` itself uses (see [checked exceptions and lambdas](/checked-exceptions-and-lambdas)), and an `InterruptedException` first restores the thread's interrupt flag.

<details><summary>Rate, RateProvider, the fake provider and fetch</summary>

```java id="fx-rate"
/** How many units of `to` one unit of `from` buys, from one source. */
public record Rate(Currency from, Currency to, BigDecimal value,
                   String source) { }
```

```java id="fx-provider"
/** A source of exchange rates; implementations may block. */
public interface RateProvider {
    String name();
    Rate fetch(Currency from, Currency to)
            throws IOException, InterruptedException;
}
```

```java id="fx-fake"
/** A simulated provider: fixed latency, a fixed rate, or a failure. */
public record FakeProvider(String name, Duration latency,
                           BigDecimal value, boolean fails)
        implements RateProvider {

    public FakeProvider {
        Objects.requireNonNull(name, "name");
        Objects.requireNonNull(latency, "latency");
        Objects.requireNonNull(value, "value");
    }

    @Override
    public Rate fetch(Currency from, Currency to)
            throws IOException, InterruptedException {
        Thread.sleep(latency.toMillis());
        if (fails) {
            throw new IOException(name + " unavailable");
        }
        return new Rate(from, to, value, name);
    }

    /** A provider that answers {@code value} after {@code latency}. */
    public static FakeProvider up(String name, Duration latency,
                                  String value) {
        return new FakeProvider(name, latency, new BigDecimal(value),
                false);
    }

    /** A provider that fails after {@code latency}. */
    public static FakeProvider down(String name, Duration latency) {
        return new FakeProvider(name, latency, BigDecimal.ZERO, true);
    }
}
```

```java id="fx-fetch"
    /** One provider's answer, fetched on the blocking executor. */
    static CompletableFuture<Rate> fetch(RateProvider provider,
            Currency from, Currency to, Executor executor) {
        return CompletableFuture.supplyAsync(() -> {
            try {
                return provider.fetch(from, to);
            } catch (IOException e) {
                throw new CompletionException(e);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                throw new CompletionException(e);
            }
        }, executor);
    }
```

</details>

Three strategies build on `fetch`.

- **The median.** Every provider is asked, and the median of the answers that arrive protects against one provider with a wrong rate. Each fetch becomes a future of an `Optional`, which `handle` makes empty on failure, and after `allOf` the present values are collected in provider order.
- **The first success.** The first provider to succeed wins, and the result fails only when every provider has failed, which is the method that `anyOf` is not. It completes a fresh future from the callbacks of all the fetches. `complete` ignores every call after the first, so no lock is needed, and an atomic counter notices the last failure.
- **A deadline with a fallback.** `orTimeout` bounds the primary strategy, and `exceptionallyCompose` switches to another strategy when the primary fails or misses the deadline. The fallback is a `Supplier`, so it starts only if it is needed.

<details><summary>The three strategies</summary>

```java id="fx-median"
    /** The median of every rate that arrives; failures are skipped. */
    public CompletableFuture<Rate> median(Currency from, Currency to) {
        List<CompletableFuture<Optional<Rate>>> answers = providers
                .stream()
                .map(p -> fetch(p, from, to, executor)
                        .handle((rate, error) -> error == null
                                ? Optional.of(rate)
                                : Optional.<Rate>empty()))
                .toList();
        return CompletableFuture
                .allOf(answers.toArray(CompletableFuture<?>[]::new))
                .thenApply(ignored -> answers.stream()
                        .map(CompletableFuture::join)   // never throws
                        .flatMap(Optional::stream)
                        .toList())
                .thenApply(rates -> medianOf(from, to, rates));
    }
```

```java id="fx-medianof"
    static Rate medianOf(Currency from, Currency to, List<Rate> rates) {
        if (rates.isEmpty()) {
            throw new CompletionException(new IOException(
                    "no provider answered for " + from + "/" + to));
        }
        List<BigDecimal> sorted = rates.stream().map(Rate::value)
                .sorted().toList();
        int mid = sorted.size() / 2;
        BigDecimal value = sorted.size() % 2 == 1 ? sorted.get(mid)
                : sorted.get(mid - 1).add(sorted.get(mid))
                        .divide(BigDecimal.valueOf(2));
        String sources = rates.stream().map(Rate::source)
                .collect(Collectors.joining(", ", "median of ", ""));
        return new Rate(from, to, value, sources);
    }
```

```java id="fx-first"
    /** The first rate to arrive; fails only if every provider fails. */
    public CompletableFuture<Rate> firstSuccessful(Currency from,
                                                   Currency to) {
        CompletableFuture<Rate> first = new CompletableFuture<>();
        AtomicInteger failures = new AtomicInteger();
        for (RateProvider provider : providers) {
            fetch(provider, from, to, executor)
                    .whenComplete((rate, error) -> {
                        if (error == null) {
                            first.complete(rate);  // first one wins
                        } else if (failures.incrementAndGet()
                                   == providers.size()) {
                            first.completeExceptionally(new IOException(
                                    "all " + providers.size()
                                    + " providers failed"));
                        }
                    });
        }
        return first;
    }
```

```java id="fx-fallback"
    /** Tries `primary` within `deadline`, then `fallback`. */
    public static CompletableFuture<Rate> withFallback(
            CompletableFuture<Rate> primary, Duration deadline,
            Supplier<CompletableFuture<Rate>> fallback) {
        return primary
                .orTimeout(deadline.toMillis(), MILLISECONDS)
                .exceptionallyCompose(error -> fallback.get());
    }
```

</details>

The demonstration runs each strategy against fake providers on a cached thread pool. Quick providers answer after 20 ms and slow ones after 5 seconds, and the deadline is 400 ms, far from both. The three providers `ecb`, `fed` and `boe` answer 1.0850, 1.0870 and 1.0830.

<details><summary>The demonstration and its output</summary>

```java id="fxdemo-median"
        FxRates all = new FxRates(List.of(ecb, fed, boe), io);
        FxRates fedDown = new FxRates(
                List.of(ecb, down("fed", quick), boe), io);
        System.out.println("median:   " + show(all.median(EUR, USD)));
        System.out.println("fed down: "
                + show(fedDown.median(EUR, USD)));
```

```java id="fxdemo-first"
        FxRates race = new FxRates(List.of(down("ecb", quick),
                up("fed", slow, "1.0870"), boe), io);
        FxRates none = new FxRates(List.of(
                down("ecb", quick), down("fed", quick)), io);
        System.out.println("first:    "
                + show(race.firstSuccessful(EUR, USD)));
        System.out.println("none:     "
                + show(none.firstSuccessful(EUR, USD)));
```

```java id="fxdemo-fallback"
        FxRates hanging = new FxRates(
                List.of(up("ecb", slow, "1.0850")), io);
        FxRates backup = new FxRates(
                List.of(up("backup", quick, "1.0845")), io);
        Rate cached = new Rate(EUR, USD, new BigDecimal("1.0800"),
                               "cache");
        CompletableFuture<Rate> rate = FxRates
                .withFallback(hanging.median(EUR, USD),
                        Duration.ofMillis(400),
                        () -> backup.firstSuccessful(EUR, USD))
                .exceptionally(error -> cached);
        System.out.println("timeout:  " + show(rate));

        CompletableFuture<Rate> last = FxRates
                .withFallback(none.median(EUR, USD),
                        Duration.ofMillis(400),
                        () -> none.firstSuccessful(EUR, USD))
                .exceptionally(error -> cached);
        System.out.println("nothing:  " + show(last));
```

```text id="fxdemo-out" output-of="fxdemo"
median:   EUR/USD 1.0850 (median of ecb, fed, boe)
fed down: EUR/USD 1.0840 (median of ecb, boe)
first:    EUR/USD 1.0830 (boe)
none:     failed: all 2 providers failed
timeout:  EUR/USD 1.0845 (backup)
nothing:  EUR/USD 1.0800 (cache)
```

</details>

Each result follows from the latencies. The median of the three rates is 1.0850. With `fed` down, the median of the remaining two is their average, 1.0840. In the race, `ecb` failed first and `fed` was slow, so `boe` won with 1.0830, and with two failing providers the race failed. A single slow provider missed the deadline and the backup answered with 1.0845. When nobody answered at all, the fallback race failed too, and `exceptionally` returned the cached rate, 1.0800. [Structured concurrency](/structured-concurrency#joiners), a preview API in Java 25, rebuilds this feature so that the slow fetches are cancelled automatically.

**Problem.** Three futures are combined with `allOf`. The first fails with an `IllegalStateException` after 1 second, and the other two succeed after 2 and 3 seconds. When does the `allOf` future complete, what does its `join` throw, and what happens to the two slower futures?

> [!SOLUTION] Show solution
>
> 1. `allOf` completes when every argument has completed, whether with a value or with an exception. The last argument completes at
>
>    $$
>    \max(1, 2, 3) = 3 \text{ seconds},
>    $$
>
>    so the combined future completes then, although the failure was known after 1 second.
>
> 2. One argument failed, so the combined future completes exceptionally, and `join` throws a `CompletionException` whose cause is the `IllegalStateException`. With several failures, the cause would be one of them.
>
> 3. Nothing happens to the slower futures. `allOf` neither cancels them nor stops early, and they complete with their values after 2 and 3 seconds. A caller that wants to fail fast attaches a handler to each future that completes a shared result future exceptionally on the first failure, in the style of the first-success strategy above.

The next chapter, [virtual threads](/java-virtual-threads), returns to the simplest way to wait, a blocked thread, and makes it cheap enough that many of these pipelines can be written as plain sequential code again.
