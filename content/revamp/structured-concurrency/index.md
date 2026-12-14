---
title: "Structured Concurrency with StructuredTaskScope"
slug: "structured-concurrency"
date: "2026-12-14"
updated: "2026-12-14"
description: "Structured concurrency ties every concurrent subtask to a block of code, so that a method cannot return while work it started is still running. This chapter shows how unstructured code fails and then teaches StructuredTaskScope, a preview API in Java 25: fork and join, joiners, cancellation and timeouts, thread dumps, and the comparison with CompletableFuture."
tags: [java, concurrency, structured-concurrency, structuredtaskscope, virtual-threads, cancellation, completablefuture, preview]
series: "Java"
series_order: 67
teaches: [unstructured-concurrency-failures, structuredtaskscope, joiners, structured-cancellation-and-timeouts, task-tree-observability, concurrency-as-scoped-expression]
mentions: [callable-and-future, countdownlatch, executor-shutdown, completablefuture-composition, completablefuture-cancellation, suppressed-exceptions, virtual-thread-observability, scoped-value-inheritance, applicatives, parallel-streams-forkjoin]
prerequisites: [virtual-threads, completablefuture-cancellation, thread-interruption, executor-framework, try-with-resources]
merged_from: []
---

A method that calls two other methods finishes after both of them. If the first call throws, the second never runs, and the exception reaches the caller. When the method returns, nothing it started is still running. Sequential code gives this guarantee without any effort from the programmer.

Concurrent code has not had it. A method that submits two tasks to an executor can return, or throw, while one of the tasks is still running, and nothing in the language connects the task to the method that started it. **Structured concurrency** restores the guarantee: the subtasks that a block of code starts live inside that block, like its local variables, and the block does not finish until they have finished. Java supports it with `StructuredTaskScope`, a preview API in Java 25.

This chapter first reproduces the failures of unstructured code. It then covers the scope API, its policies (called joiners), cancellation and timeouts, what a scope adds to a thread dump, and how it compares with [CompletableFuture](/completablefuture-async-pipelines). Every example orders its events with latches instead of sleeps, so each prints the same output on every run.

**Prerequisites:** [virtual threads](/java-virtual-threads), since every subtask runs on one; [CompletableFuture](/completablefuture-async-pipelines) for `thenCombine` and `cancel`; [interrupts](/introduction-to-multithreading-in-java#interruption); [executors, futures and latches](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism); and [try-with-resources](/java-exception-handling).

## Orphans, lost failures and lost cancellation {#unstructured}

A page of a web shop shows a user and the user's orders. The two lookups are independent, so the program runs them at the same time. Here is the classic version, with an executor and two futures. The user service is down, so `user()` throws at once:

```java id="orphans-page"
    static String user() throws IOException {
        throw new IOException("user service down");
    }

    static Page page(ExecutorService pool, SlowTask orders)
            throws InterruptedException, ExecutionException {
        Future<String> user = pool.submit(() -> user());
        Future<String> list = pool.submit(orders::fetch);
        return new Page(user.get(), list.get());
    }
```

To make the trouble visible, the orders lookup is a `SlowTask`. Its `fetch` method counts down a latch called `started` and then blocks on a second latch, `release`, until the demo lets it go. The task records whether it finished or was interrupted; its `finished` flag stands for any side effect a task can have, such as a sent e-mail or a written audit record. The demo calls `page`, prints the failure, waits until the orders task is running and looks at it. It then repeats the experiment with `CompletableFuture`, where the page is `user.thenCombine(orders, Page::new)`, and finally calls `cancel(true)` on the orders future.

<details><summary>SlowTask and the full program</summary>

```java id="slowtask"
package vf.ch43;

import java.util.concurrent.CountDownLatch;

/**
 * A task that blocks until it is released or interrupted, and records
 * which of the two happened. Latches, not sleeps, decide the order.
 */
final class SlowTask {
    final CountDownLatch started = new CountDownLatch(1);
    final CountDownLatch release = new CountDownLatch(1);
    volatile boolean interrupted;
    volatile boolean finished;

    String fetch() throws InterruptedException {
        started.countDown();
        try {
            release.await();              // the "remote call"
        } catch (InterruptedException e) {
            interrupted = true;
            throw e;
        }
        finished = true;                  // e.g. an e-mail was sent
        return "3 orders";
    }

    String fetchUnchecked() {
        try {
            return fetch();
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            return "interrupted";
        }
    }

    boolean isRunning() {
        return started.getCount() == 0 && !finished && !interrupted;
    }
}
```

```java id="orphans-full"
package vf.ch43;

import java.io.IOException;
import java.io.UncheckedIOException;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;

/** Two ways to leave a task running after its caller has given up. */
public class Orphans {

    record Page(String user, String orders) { }

    static String user() throws IOException {
        throw new IOException("user service down");
    }

    static Page page(ExecutorService pool, SlowTask orders)
            throws InterruptedException, ExecutionException {
        Future<String> user = pool.submit(() -> user());
        Future<String> list = pool.submit(orders::fetch);
        return new Page(user.get(), list.get());
    }

    static CompletableFuture<Page> page(
            CompletableFuture<String> user,
            CompletableFuture<String> orders) {
        return user.thenCombine(orders, Page::new);
    }

    public static void main(String[] args) throws Exception {
        var orders = new SlowTask();
        try (ExecutorService pool = Executors.newCachedThreadPool()) {
            try {
                page(pool, orders);
            } catch (ExecutionException e) {
                System.out.println("page failed: " + e.getCause());
            }
            orders.started.await();
            System.out.println("orders still running: "
                               + orders.isRunning());
            orders.release.countDown();   // let the orphan finish
        }                                 // close() waits for it
        System.out.println("orders finished anyway: "
                           + orders.finished);

        var orders2 = new SlowTask();
        try (ExecutorService pool = Executors.newCachedThreadPool()) {
            var list = CompletableFuture.supplyAsync(
                    orders2::fetchUnchecked, pool);
            var user = CompletableFuture.supplyAsync(() -> {
                try {
                    return user();
                } catch (IOException e) {
                    throw new UncheckedIOException(e);
                }
            }, pool);
            var page = page(user, list);
            orders2.started.await();
            try {
                user.join();
            } catch (CompletionException e) {
                System.out.println("user failed; page done: "
                                   + page.isDone());
            }
            System.out.println("cancel(true): " + list.cancel(true)
                               + ", page done: " + page.isDone()
                               + ", still running: "
                               + orders2.isRunning());
            orders2.release.countDown();
        }
        System.out.println("interrupted: " + orders2.interrupted
                           + ", finished anyway: "
                           + orders2.finished);
    }
}
```

</details>

```text id="orphans-out" output-of="orphans"
page failed: java.io.IOException: user service down
orders still running: true
orders finished anyway: true
user failed; page done: false
cancel(true): true, page done: true, still running: true
interrupted: false, finished anyway: true
```

The first three lines come from the executor version. The page has failed and `page` has returned, but the orders task is still running. When it is released, it finishes its work for a page that nobody will see. It has become an **orphan**: a task whose caller has gone. Nothing stopped it, because nothing connects it to `page`. The executor belongs to `main`, and its `close` method (Java 19) waits for the orphan only because `main` happens to close it. Had the executor been shared, as executors in servers usually are, the orphan would have run on unnoticed.

The last three lines show two facts about `CompletableFuture` that are easy to get wrong. First, `thenCombine` does not fail fast. The user lookup has failed, yet the page is not done, because a combined future completes only when both of its inputs have completed; [`allOf`](/completablefuture-async-pipelines#combine) behaves the same way. Second, `cancel(true)` returns `true` and lets the page complete, but the orders task keeps running and later finishes. The flag's name promises an interrupt, and `CompletableFuture` [ignores it](/completablefuture-async-pipelines#cancel), because a future has no link to the thread that will complete it.

These are the failure modes of unstructured concurrency:

- **Orphans.** A task outlives the operation that started it, uses resources and has effects that nobody asked for.
- **No short-circuit.** When one part fails, the caller still waits for the others, although their results can no longer be used.
- **Lost cancellation.** Cancelling the caller does not cancel its tasks, and cancelling a future does not stop its work.
- **Leaks.** A thread pool that is created per request and never shut down keeps its threads, and a forgotten pool of non-daemon threads can stop a program from exiting.
- **No structure to observe.** A thread dump lists pool threads but does not say which request a thread is working for.

All of them have one cause: the lifetime of a task is not tied to any part of the program text. Sequential programming solved the same problem long ago. A `goto` can jump anywhere, while a block, a loop and a method call each have one entry and one exit, so a reader can reason about each piece alone; Edsger Dijkstra argued for that discipline in 1968. Structured concurrency applies the same rule to threads: **a task that starts subtasks does not finish until they have finished** (Figure 1).

![Two timelines. Unstructured: the user lookup fails, the page returns, and the orders lookup keeps running as an orphan. Structured: the orders lookup is interrupted and the page returns after both subtasks end.](figures/lifetimes.svg)

*Figure 1. Lifetimes, left to right. Without a scope the page returns while its orders task runs on; with a scope the failure interrupts the sibling, and the page returns only after both subtasks have ended.*

<Quiz id="q1" />

## Open, fork, join, close {#scope}

> [!IMPORTANT]
> `StructuredTaskScope` is a preview API in Java 25 (JEP 505), in its fifth preview. It was incubated in Java 19 and 20 and previewed in Java 21 to 24; JEP 505 redesigned it, replacing the public constructors and the `ShutdownOnFailure` and `ShutdownOnSuccess` subclasses with static `open` methods and joiners. Preview APIs must be switched on: compile with `javac --release 25 --enable-preview` and run with `java --enable-preview`. Code written for the earlier previews does not compile on Java 25, and later releases changed the API again (see [the end of the joiners section](#custom-joiner)), so check the Javadoc of your JDK.

<details><summary>Code written for the Java 21 to 24 previews, and the Java 25 compiler's answer</summary>

```java id="oldapi"
package vf.ch43p;

import java.util.concurrent.StructuredTaskScope;

public class OldApi {

    String both() throws Exception {      // the JDK 21-24 previews
        try (var scope = new StructuredTaskScope.ShutdownOnFailure()) {
            var a = scope.fork(() -> "a");
            var b = scope.fork(() -> "b");
            scope.join().throwIfFailed();
            return a.get() + b.get();
        }
    }
}
```

```text id="oldapi-err" output-of="oldapi"
OldApi.java:10: error: cannot find symbol
        try (var scope = new StructuredTaskScope.ShutdownOnFailure()) {
                                                ^
  symbol:   class ShutdownOnFailure
  location: interface StructuredTaskScope
Note: OldApi.java uses preview features of Java SE 25.
Note: Recompile with -Xlint:preview for details.
```

</details>

Here is the page again, written first sequentially and then with a scope. The two methods have the same shape:

```java id="firstscope-page"
    static Page sequential(int id) throws IOException {
        User user = findUser(id);
        List<Order> orders = findOrders(id);
        return new Page(user, orders);
    }

    static Page page(int id) throws InterruptedException {
        try (var scope = StructuredTaskScope.open()) {
            Subtask<User> user = scope.fork(() -> findUser(id));
            Subtask<List<Order>> orders =
                    scope.fork(() -> findOrders(id));
            scope.join();          // both succeed, or one fails
            return new Page(user.get(), orders.get());
        }
    }
```

The structured version has four steps.

1. **Open** a scope in a try-with-resources statement. The thread that opens it is the scope's **owner**.
2. **Fork** subtasks. Each `fork` starts a new thread, by default a virtual thread, and returns a `Subtask`, a handle to a result that does not exist yet. Forking is cheap, and so is blocking inside a subtask.
3. **Join.** `join` waits until the subtasks are done, or until the scope's policy decides that the outcome is known. With `open()` the policy is "all must succeed": if one subtask fails, the others are interrupted and `join` throws `StructuredTaskScope.FailedException`, with the subtask's exception as its cause.
4. **Close**, at the end of the block. `close` cancels whatever is still running and waits until every thread of the scope has finished. Only then does control leave the block.

The last step carries the guarantee. Whether the block ends with a return, an exception or an interrupt, no subtask outlives it (Figure 2). The demo calls `page(42)`, which prints the same page as the sequential version, and `page(7)`, for which `findUser` throws an `IOException`. That failure reaches the caller as a `FailedException`, which is unchecked, so `page` does not declare `IOException`. It declares only `InterruptedException`, which `join` throws if the owner is interrupted while it waits.

<details><summary>The full program and its output</summary>

```java id="firstscope-full"
package vf.ch43p;

import java.io.IOException;
import java.util.List;
import java.util.concurrent.StructuredTaskScope;
import java.util.concurrent.StructuredTaskScope.FailedException;
import java.util.concurrent.StructuredTaskScope.Subtask;

/** The shape of every structured task: open, fork, join, use. */
public class FirstScope {

    record User(int id, String name) { }

    record Order(String id) { }

    record Page(User user, List<Order> orders) { }

    static User findUser(int id) throws IOException {
        if (id == 7) {
            throw new IOException("no user " + id);
        }
        return new User(id, "Ada");
    }

    static List<Order> findOrders(int id) {
        return List.of(new Order("A-1"), new Order("A-2"));
    }

    static Page sequential(int id) throws IOException {
        User user = findUser(id);
        List<Order> orders = findOrders(id);
        return new Page(user, orders);
    }

    static Page page(int id) throws InterruptedException {
        try (var scope = StructuredTaskScope.open()) {
            Subtask<User> user = scope.fork(() -> findUser(id));
            Subtask<List<Order>> orders =
                    scope.fork(() -> findOrders(id));
            scope.join();          // both succeed, or one fails
            return new Page(user.get(), orders.get());
        }
    }

    public static void main(String[] args) throws Exception {
        System.out.println(sequential(42));
        System.out.println(page(42));
        try {
            page(7);
        } catch (FailedException e) {
            System.out.println("failed: " + e.getCause());
        }
    }
}
```

```text id="firstscope-out" output-of="firstscope"
Page[user=User[id=42, name=Ada], orders=[Order[id=A-1], Order[id=A-2]]]
Page[user=User[id=42, name=Ada], orders=[Order[id=A-1], Order[id=A-2]]]
failed: java.io.IOException: no user 7
```

</details>

![The owner opens the scope, forks two subtasks and waits in join until both are done; close at the end of the try block finds no running subtask.](figures/scope-lifecycle.svg)

*Figure 2. The four steps on a timeline. Both subtask bars lie inside the try block, which is the whole promise of a scope.*

A `Subtask<T>` is also a `Supplier<T>`. After `join`, its `state()` is `SUCCESS`, `FAILED` or `UNAVAILABLE`. Its `get()` returns the result of a successful subtask and `exception()` the exception of a failed one; calling the method that does not match the state throws `IllegalStateException`. `UNAVAILABLE` means that the subtask did not complete before the scope was cancelled, or that it was never started because the scope was already cancelled when it was forked.

### The rules of a scope {#rules}

A scope is strict about who may do what, and when, because the guarantee depends on it. The next program breaks each rule on purpose, inside a helper `rule` that prints the exception it catches. In order, it calls `get` before `join`, forks after `join`, forks from a thread other than the owner, forks without ever joining, and throws from the block before it reaches `join`.

<details><summary>The program that breaks the rules</summary>

```java id="scoperules"
package vf.ch43p;

import java.util.concurrent.StructuredTaskScope;
import java.util.concurrent.atomic.AtomicReference;

/** Each rule of a scope, broken on purpose. */
public class ScopeRules {

    interface Body {
        void run() throws Exception;
    }

    static void rule(String name, Body body) {
        try {
            body.run();
            System.out.println(name + ": fine");
        } catch (Exception e) {
            System.out.println(name + "\n  "
                               + e.getClass().getSimpleName() + ": "
                               + e.getMessage());
        }
    }

    public static void main(String[] args) {
        rule("get before join", () -> {
            try (var scope = StructuredTaskScope.open()) {
                var task = scope.fork(() -> "x");
                task.get();
            }
        });
        rule("fork after join", () -> {
            try (var scope = StructuredTaskScope.open()) {
                scope.join();
                scope.fork(() -> "x");
            }
        });
        rule("fork elsewhere", () -> {
            var error = new AtomicReference<RuntimeException>();
            try (var scope = StructuredTaskScope.open()) {
                Thread other = Thread.ofVirtual().start(() -> {
                    try {
                        scope.fork(() -> "x");
                    } catch (RuntimeException e) {
                        error.set(e);
                    }
                });
                other.join();
                scope.join();
            }
            throw error.get();
        });
        rule("no join", () -> {
            try (var scope = StructuredTaskScope.open()) {
                scope.fork(() -> "x");
            }
        });
        rule("throw before join", () -> {
            try (var scope = StructuredTaskScope.open()) {
                scope.fork(() -> "x");
                throw new IllegalArgumentException("bad input");
            } catch (IllegalArgumentException e) {
                System.out.println("suppressed: "
                                   + e.getSuppressed()[0]
                                           .getMessage());
                throw e;
            }
        });
    }
}
```

</details>

```text id="scoperules-out" output-of="scoperules"
get before join
  IllegalStateException: join not called
fork after join
  IllegalStateException: Already joined or scope is closed
fork elsewhere
  WrongThreadException: Current thread not owner
no join
  IllegalStateException: Owner did not join after forking
suppressed: Owner did not join after forking
throw before join
  IllegalArgumentException: bad input
```

A result can be read only after `join`, so no code can wait on one subtask and forget the others. `fork` and `join` belong to the owner thread, and a scope is joined once; a different thread that calls `fork` gets a `WrongThreadException`. A scope whose owner forks and never joins is a bug, and `close` reports it with an `IllegalStateException` after cancelling and waiting as usual. The last case is the common one in real code: the block throws before it reaches `join`. The subtasks are still cancelled and awaited, and the scope's complaint is attached to the real exception as a [suppressed exception](/java-exception-handling#try-with-resources), so nothing is lost. In the output, the `suppressed:` line belongs to this last case. Its `catch` block prints the line before `rule` prints the case's name.

> [!DEEPER] Going deeper: how a scope keeps its threads
> Each scope owns a thread flock, an internal JDK object that holds a set of threads and their owner. `fork` starts a thread in the flock, and `close` shuts the flock, interrupts its unfinished threads and waits until the set is empty. Flocks nest. A scope opened inside a subtask belongs to that subtask's thread, so the scopes of a program form a tree whose root is the thread that opened the outermost one. Closing a scope while a scope opened after it is still open throws `StructureViolationException`, and so does forking in a scope after the owner has rebound a [scoped value](/scoped-values#inheritance) since the scope was opened. The memory effects follow the shape of a method call: everything the owner did before `fork` happens-before the subtask's work, and everything a successful subtask did happens-before the owner reads its result with `get()`. A subtask that was interrupted by cancellation may still be running when `join` returns; only `close` waits for it.

<Quiz id="q2" />

## Joiners: the policy of a scope {#joiners}

"All must succeed" is one policy among several. A scope's policy is a **joiner**, an object passed to `open`. The joiner sees each subtask as it is forked and as it completes, decides when the scope should be cancelled, and produces the value that `join` returns. The interface `StructuredTaskScope.Joiner<T, R>` has five factory methods in Java 25:

- `awaitAllSuccessfulOrThrow()`: `join` returns `null`. The scope is cancelled and `join` throws when a subtask fails. This is the policy of `open()`.
- `allSuccessfulOrThrow()`: `join` returns a stream of the subtasks, in fork order. The scope is cancelled and `join` throws when a subtask fails.
- `anySuccessfulResultOrThrow()`: `join` returns the first successful result. The scope is cancelled on the first success, and `join` throws only if every subtask fails.
- `awaitAll()`: `join` returns `null`. A failed subtask never cancels the scope and never makes `join` throw.
- `allUntil(predicate)`: `join` returns a stream of all subtasks, in fork order. The scope is cancelled when the predicate accepts a completed subtask.

The first two differ only in their result. Use `awaitAllSuccessfulOrThrow` when the subtasks return different types and you keep their `Subtask` handles, as `page` does. Use `allSuccessfulOrThrow` when they all return the same type. `anySuccessfulResultOrThrow` suits redundant sources, where the same question goes to several servers and the first answer is enough; as soon as one subtask succeeds, the others are interrupted. Here are both, with a price lookup and with two mirrors, of which the first never answers:

```java id="joiner-all-any"
    static List<BigDecimal> prices(List<String> items)
            throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                Joiner.<BigDecimal>allSuccessfulOrThrow())) {
            for (String item : items) {
                scope.fork(() -> price(item));
            }
            return scope.join()            // Stream<Subtask<T>>
                    .map(Subtask::get)     // in fork order
                    .toList();
        }
    }

    static String mirror(SlowTask slow) throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                Joiner.<String>anySuccessfulResultOrThrow())) {
            scope.fork(slow::fetch);               // never answers
            scope.fork(() -> "fast mirror");
            return scope.join();                   // the first result
        }
    }
```

The explicit type argument `<BigDecimal>` on the factory call fixes the subtask type of the scope, so only subtasks that return a `BigDecimal` can be forked. The stream arrives in fork order rather than completion order, so the prices of tea, milk and bread come back as `[3.20, 1.10, 2.45]` without any sorting. The call to `mirror` returns `"fast mirror"`, and the slow mirror is interrupted as soon as the fast one has answered.

Look at the order of the forks in `mirror`. Had the fast mirror been forked first, it could have finished and cancelled the scope before the second `fork`, which would then have returned an `UNAVAILABLE` subtask without starting a thread. Both outcomes are correct; forking the slow mirror first only makes the demonstration print the same line on every run.

`awaitAll` and `allUntil` never throw because a subtask failed. They suit work done for its effects, such as notifications, where one failure should not stop the rest. `awaitAll` returns `null`, so you keep the handles; `allUntil` returns every subtask and cancels the scope when its predicate accepts a completed subtask. With a predicate that is always `false` it simply waits for all of them. The full program sends three notifications this way, one of which fails, and prints each subtask's state with an exhaustive `switch` over `Subtask.State`. Because that switch has no `default`, a fourth state in a later release would be a compile-time error instead of a silent gap.

<details><summary>The full program and its output</summary>

```java id="joinertour"
package vf.ch43p;

import java.io.IOException;
import java.math.BigDecimal;
import java.util.List;
import java.util.Map;
import java.util.concurrent.StructuredTaskScope;
import java.util.concurrent.StructuredTaskScope.Joiner;
import java.util.concurrent.StructuredTaskScope.Subtask;

/** The five joiners of JDK 25, one small task each. */
public class JoinerTour {

    static final Map<String, BigDecimal> PRICES = Map.of(
            "tea", new BigDecimal("3.20"),
            "milk", new BigDecimal("1.10"),
            "bread", new BigDecimal("2.45"));

    static BigDecimal price(String item) {
        return PRICES.get(item);
    }

    static List<BigDecimal> prices(List<String> items)
            throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                Joiner.<BigDecimal>allSuccessfulOrThrow())) {
            for (String item : items) {
                scope.fork(() -> price(item));
            }
            return scope.join()            // Stream<Subtask<T>>
                    .map(Subtask::get)     // in fork order
                    .toList();
        }
    }

    static String mirror(SlowTask slow) throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                Joiner.<String>anySuccessfulResultOrThrow())) {
            scope.fork(slow::fetch);               // never answers
            scope.fork(() -> "fast mirror");
            return scope.join();                   // the first result
        }
    }

    static String send(String to) throws IOException {
        if (to.equals("bob")) {
            throw new IOException("bob: mailbox full");
        }
        return "sent to " + to;
    }

    static void notifyAll(List<String> people)
            throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                Joiner.<String>allUntil(subtask -> false))) {
            for (String to : people) {
                scope.fork(() -> send(to));
            }
            scope.join().forEach(s -> System.out.println(
                    switch (s.state()) {
                        case SUCCESS -> "  " + s.get();
                        case FAILED ->
                            "  " + s.exception().getMessage();
                        case UNAVAILABLE -> "  (cancelled)";
                    }));
        }
    }

    public static void main(String[] args) throws Exception {
        System.out.println(prices(List.of("tea", "milk", "bread")));
        var slow = new SlowTask();
        System.out.println(mirror(slow) + "; slow mirror interrupted: "
                           + slow.interrupted);
        notifyAll(List.of("ann", "bob", "cy"));
        try (var scope = StructuredTaskScope.open(
                Joiner.<String>awaitAll())) {
            Subtask<String> ok = scope.fork(() -> send("ann"));
            Subtask<String> bad = scope.fork(() -> send("bob"));
            System.out.println("join: " + scope.join() + ", "
                               + ok.state() + ", " + bad.state());
        }
    }
}
```

```text id="joinertour-out" output-of="joinertour"
[3.20, 1.10, 2.45]
fast mirror; slow mirror interrupted: true
  sent to ann
  bob: mailbox full
  sent to cy
join: null, SUCCESS, FAILED
```

</details>

<Quiz id="q3" />

### A joiner of your own {#custom-joiner}

A joiner implements up to three methods. `onFork` runs on the owner's thread as each subtask is forked, and `onComplete` runs on the subtask's thread as it completes; both return `true` to cancel the scope. `result` runs on the owner's thread inside `join`, and what it returns is what `join` returns. If it throws, `join` throws a `FailedException` that wraps the exception.

A **quorum read** is a policy the JDK does not provide: ask several replicas, and accept the answer once $n$ of them have given it. The `Quorum` joiner holds the number `needed`, two concurrent queues for results and errors, and an `AtomicInteger` that counts successes. Here are its two methods:

```java id="quorum-methods"
    /** Runs on the subtask's thread, possibly many at once. */
    @Override
    public boolean onComplete(Subtask<? extends T> subtask) {
        if (subtask.state() == Subtask.State.FAILED) {
            errors.add(subtask.exception());
            return false;
        }
        results.add(subtask.get());
        return successes.incrementAndGet() >= needed;   // cancel?
    }

    /** Runs on the owner's thread, inside join(). */
    @Override
    public List<T> result() {
        if (results.size() < needed) {
            var e = new IllegalStateException("only " + results.size()
                    + " of " + needed + " results");
            errors.forEach(e::addSuppressed);
            throw e;
        }
        return results.stream().limit(needed).toList();
    }
```

Since `onComplete` can run on several threads at once, the joiner keeps its state in concurrent collections and an atomic counter. Two subtasks may both complete before the cancellation takes effect, so `result` takes the first `needed` results instead of assuming that there are exactly that many. When the subtasks run out first, `result` throws, with every failure attached as a suppressed exception.

The demo reads a balance from three replicas, `r1`, `down-r2` and `r3`, plus a lagging replica that would block forever. With a quorum of 2, the read returns two copies of `balance=100` as soon as two replicas agree, and the lagging replica is interrupted (Figure 3). With a quorum of 3 and no lagging replica, the read is impossible because one of the three replicas is down, and `join` throws a `FailedException` whose cause reports `only 2 of 3 results`.

<details><summary>The full joiner, the demo and its output</summary>

```java id="quorum-full"
package vf.ch43p;

import java.util.List;
import java.util.Queue;
import java.util.concurrent.ConcurrentLinkedQueue;
import java.util.concurrent.StructuredTaskScope.Joiner;
import java.util.concurrent.StructuredTaskScope.Subtask;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * A custom joiner: the first {@code needed} successful results. It
 * cancels the scope as soon as it has them, and fails if the subtasks
 * run out first.
 */
public final class Quorum<T> implements Joiner<T, List<T>> {
    private final int needed;
    private final Queue<T> results = new ConcurrentLinkedQueue<>();
    private final Queue<Throwable> errors =
            new ConcurrentLinkedQueue<>();
    private final AtomicInteger successes = new AtomicInteger();

    public Quorum(int needed) {
        if (needed < 1) {
            throw new IllegalArgumentException("needed < 1");
        }
        this.needed = needed;
    }

    /** Runs on the subtask's thread, possibly many at once. */
    @Override
    public boolean onComplete(Subtask<? extends T> subtask) {
        if (subtask.state() == Subtask.State.FAILED) {
            errors.add(subtask.exception());
            return false;
        }
        results.add(subtask.get());
        return successes.incrementAndGet() >= needed;   // cancel?
    }

    /** Runs on the owner's thread, inside join(). */
    @Override
    public List<T> result() {
        if (results.size() < needed) {
            var e = new IllegalStateException("only " + results.size()
                    + " of " + needed + " results");
            errors.forEach(e::addSuppressed);
            throw e;
        }
        return results.stream().limit(needed).toList();
    }
}
```

```java id="quorumdemo"
package vf.ch43p;

import java.io.IOException;
import java.util.List;
import java.util.concurrent.StructuredTaskScope;
import java.util.concurrent.StructuredTaskScope.FailedException;

/** Reads a balance from replicas and trusts it once two agree. */
public class QuorumDemo {

    static String read(String replica) throws IOException {
        if (replica.startsWith("down")) {
            throw new IOException(replica + " unreachable");
        }
        return "balance=100";
    }

    static List<String> quorumRead(int needed, SlowTask lagging,
                                   List<String> replicas)
            throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                new Quorum<String>(needed))) {
            if (lagging != null) {
                scope.fork(lagging::fetch);
            }
            for (String replica : replicas) {
                scope.fork(() -> read(replica));
            }
            return scope.join();
        }
    }

    public static void main(String[] args) throws Exception {
        var lagging = new SlowTask();
        System.out.println(quorumRead(2, lagging,
                List.of("r1", "down-r2", "r3")));
        System.out.println("lagging replica interrupted: "
                           + lagging.interrupted);
        try {
            quorumRead(3, null, List.of("r1", "down-r2", "r3"));
        } catch (FailedException e) {
            System.out.println(e.getCause().getMessage() + "; "
                    + e.getCause().getSuppressed()[0].getMessage());
        }
    }
}
```

```text id="quorumdemo-out" output-of="quorumdemo"
[balance=100, balance=100]
lagging replica interrupted: true
only 2 of 3 results; down-r2 unreachable
```

</details>

![Four subtasks on a timeline: r1 succeeds, down-r2 fails, r3 succeeds second and the scope is cancelled, which interrupts the lagging replica.](figures/quorum.svg)

*Figure 3. A quorum of 2. The order in which r1, down-r2 and r3 complete can vary from run to run; the result is the same, because the joiner counts successes.*

> [!WARNING]
> A joiner holds the state of one scope. Create a new one for each `open`, as the factories do, and never keep one in a field to share between scopes. Keep business rules out of joiners as well: a joiner should say when the scope is done, as generally as possible, and the code after `join` should decide what the results mean.

> [!DEEPER] Going deeper: the API after Java 25
> Structured concurrency was previewed again in Java 26 (JEP 525) and Java 27 (JEP 533), and both rounds changed the API of this chapter. In Java 26, `allSuccessfulOrThrow` returns a list of results instead of a stream of subtasks, `anySuccessfulResultOrThrow` is renamed `anySuccessfulOrThrow`, a new `Joiner` method `onTimeout` lets a joiner produce a result when a timeout expires, and the two-argument `open` takes a `UnaryOperator` instead of a `Function`. In Java 27, `StructuredTaskScope` and `Joiner` gain a third type parameter for the exception that `join` can throw, the factories `allSuccessfulOrThrow`, `anySuccessfulOrThrow` and `awaitAllSuccessfulOrThrow` make `join` throw `ExecutionException` when the outcome is an exception, `awaitAll` is removed, `onTimeout` is replaced by `timeout`, and a new static `open` takes only the configuration function, with the default policy. JEP 543, targeted to Java 28, makes the API final without further change. The examples here are Java 25 code. The shape they teach, open, fork, join and close in one block, has stayed the same in every round.

<Quiz id="q4" />

## Cancellation and timeouts {#cancellation}

**Cancelling** a scope does three things: it stops new subtasks from starting, it interrupts the threads of subtasks that have not completed, and it wakes the owner in `join`. A subtask that completes after that point is not reported to the joiner and stays `UNAVAILABLE`. A scope is cancelled by its joiner, by the expiry of its timeout, or by `close`.

The first case is the failure from the start of the chapter, now inside a scope. One subtask blocks on its latch, and the other waits until its sibling is busy and then throws. The joiner of `open()` cancels the scope, so the sibling is interrupted and never performs its side effect, which is the reverse of what happened to the orphan.

A timeout is part of the scope's configuration. The two-argument `open` takes a function that receives the default configuration and returns a changed one; `withTimeout`, `withName` and `withThreadFactory` each return a new configuration. When the timeout expires, the scope is cancelled and `join` throws `StructuredTaskScope.TimeoutException`:

```java id="cancel-timeout"
        var stuck = new SlowTask();
        try (var scope = StructuredTaskScope.open(
                Joiner.<String>awaitAll(),
                cf -> cf.withTimeout(Duration.ofMillis(200)))) {
            scope.fork(stuck::fetch);
            scope.join();
        } catch (TimeoutException e) {
            System.out.println("timed out; stuck task interrupted: "
                               + stuck.interrupted);
        }
```

The only subtask here would wait forever, so after 200 milliseconds the scope is cancelled, the stuck task is interrupted, and the program prints that the scope timed out and the stuck task was interrupted. The clock decides only when that line appears. What it says cannot differ between runs, because the latch is never released and the task can end only by being interrupted.

Cancellation also flows from the outside in. If the owner is interrupted while it waits in `join`, then `join` throws `InterruptedException` and `close` cancels the subtasks on the way out of the block. A request that is cancelled therefore cancels everything it started. The full program shows this with an owner on its own virtual thread, which `main` interrupts once the child task has started; both the owner's `join` and the child report the interrupt.

An interrupt is a request, and the interrupted code decides how to honour it. A subtask that ignores it, or needs time to clean up, delays `close`, which waits for it regardless. In the last case of the program, a subtask called `stubborn` waits on a latch that is never released and, once interrupted, spins for 50 milliseconds of clean-up before it sets a flag. After the block, the owner sees that the clean-up has finished, because `close` waited for it.

<details><summary>All four cancellation cases and their output</summary>

```java id="cancellation"
package vf.ch43p;

import java.io.IOException;
import java.time.Duration;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.StructuredTaskScope;
import java.util.concurrent.StructuredTaskScope.FailedException;
import java.util.concurrent.StructuredTaskScope.Joiner;
import java.util.concurrent.StructuredTaskScope.TimeoutException;

/** Four ways a scope stops its subtasks, shown with latches. */
public class Cancellation {

    static void failure() throws InterruptedException {
        var sibling = new SlowTask();
        try (var scope = StructuredTaskScope.open()) {
            scope.fork(sibling::fetch);
            scope.fork(() -> {
                sibling.started.await();       // the sibling is busy
                throw new IOException("rates down");
            });
            scope.join();
        } catch (FailedException e) {
            System.out.println("failed: " + e.getCause().getMessage());
        }
        System.out.println("sibling interrupted: "
                           + sibling.interrupted + ", finished: "
                           + sibling.finished);
    }

    static void timeout() throws InterruptedException {
        var stuck = new SlowTask();
        try (var scope = StructuredTaskScope.open(
                Joiner.<String>awaitAll(),
                cf -> cf.withTimeout(Duration.ofMillis(200)))) {
            scope.fork(stuck::fetch);
            scope.join();
        } catch (TimeoutException e) {
            System.out.println("timed out; stuck task interrupted: "
                               + stuck.interrupted);
        }
    }

    static void owner() throws InterruptedException {
        var child = new SlowTask();
        var joinInterrupted = new CountDownLatch(1);
        Thread owner = Thread.ofVirtual().start(() -> {
            try (var scope = StructuredTaskScope.open()) {
                scope.fork(child::fetch);
                scope.join();
            } catch (InterruptedException e) {
                joinInterrupted.countDown();
            }
        });
        child.started.await();
        owner.interrupt();                     // cancel from above
        owner.join();
        System.out.println("owner's join interrupted: "
                           + (joinInterrupted.getCount() == 0)
                           + ", child interrupted: "
                           + child.interrupted);
    }

    static volatile boolean cleanedUp;

    static String stubborn(CountDownLatch started) {
        started.countDown();
        try {
            new CountDownLatch(1).await();     // wait forever...
        } catch (InterruptedException e) {
            // ...until interrupted; then clean up before leaving
            long until = System.nanoTime() + 50_000_000;
            while (System.nanoTime() < until) {
                Thread.onSpinWait();
            }
            cleanedUp = true;
        }
        return "done";
    }

    static void stubbornClose() throws InterruptedException {
        var started = new CountDownLatch(1);
        try (var scope = StructuredTaskScope.open()) {
            scope.fork(() -> stubborn(started));
            scope.fork(() -> {
                started.await();
                throw new IOException("give up");
            });
            scope.join();
        } catch (FailedException e) {
            System.out.println("after close, cleaned up: "
                               + cleanedUp);
        }
    }

    public static void main(String[] args) throws Exception {
        failure();
        timeout();
        owner();
        stubbornClose();
    }
}
```

```text id="cancellation-out" output-of="cancellation"
failed: rates down
sibling interrupted: true, finished: false
timed out; stuck task interrupted: true
owner's join interrupted: true, child interrupted: true
after close, cleaned up: true
```

</details>

> [!WARNING]
> A subtask must let an interrupt end it. Code that catches `InterruptedException` and carries on, or loops on a busy condition without checking `Thread.interrupted()`, keeps a cancelled scope open and blocks its owner in `close`. If you must catch the exception, restore the flag with `Thread.currentThread().interrupt()` and return.

A timeout starts when the scope is opened, so it covers the forking as well as the wait in `join`. It bounds one scope. For a deadline shared by nested scopes, such as the end of an HTTP request, compute each scope's timeout from the deadline with `Duration.between`, from the current instant to the deadline. A scoped value, the subject of [the next chapter](/scoped-values#deadline), can carry that deadline down to the inner scopes without extra parameters.

<Quiz id="q5" />

## The task tree in a thread dump {#observability}

Because scopes nest, the threads of a structured program form a tree: the owner of each scope, the subtasks it forked, the scopes that those subtasks opened, and so on. The JDK's thread dump, introduced with [virtual threads](/java-virtual-threads#observe), shows that tree. For a running program, the `jcmd` tool writes the dump as JSON with its `Thread.dump_to_file` command, and a program can take the same dump of itself through `HotSpotDiagnosticMXBean.dumpThreads`.

The example builds a small tree. A scope named `fx-rates` forks one subtask per currency-rate provider, and each subtask calls `fetch`, which opens a scope named `fetch-ECB` or `fetch-FED` with two subtasks of its own. `withName` gives each scope a name for monitoring. A latch that counts down from 6 makes sure that all the subtask threads are running when the dump is taken: the two `fetch` subtasks and their four leaves.

<details><summary>The dump command, the program's scopes and its output</summary>

```console
$ jcmd <pid> Thread.dump_to_file -format=json threads.json
```

```java id="scopetree-dump"
    static String fetch(String provider) throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                Joiner.<String>awaitAllSuccessfulOrThrow(),
                cf -> cf.withName("fetch-" + provider))) {
            scope.fork(ScopeTree::leaf);          // e.g. the request
            scope.fork(ScopeTree::leaf);          // e.g. the audit log
            READY.countDown();
            scope.join();
            return provider;
        }
    }

    static Path dump() throws IOException {
        Path file = Files.createTempDirectory("dump")
                         .resolve("threads.json");
        ManagementFactory
                .getPlatformMXBean(HotSpotDiagnosticMXBean.class)
                .dumpThreads(file.toString(), ThreadDumpFormat.JSON);
        return file;
    }
```

```java id="scopetree-main"
        try (var scope = StructuredTaskScope.open(
                Joiner.<String>awaitAllSuccessfulOrThrow(),
                cf -> cf.withName("fx-rates"))) {
            scope.fork(() -> fetch("ECB"));
            scope.fork(() -> fetch("FED"));
            READY.await();            // all six threads are running
            file = dump();
            RELEASE.countDown();
            scope.join();
        }
```

```text id="scopetree-out" output-of="scopetree"
fx-rates: owner main, 2 threads
  fetch-ECB: owner a subtask of fx-rates, 2 threads
  fetch-FED: owner a subtask of fx-rates, 2 threads
```

</details>

The dump lists **thread containers**. Each container has a name, a parent, an owner thread, and its threads with their stacks. Every scope is a container whose parent is the scope that contains it and whose owner is the thread that opened it. The rest of the program reads just enough of the JSON to print the containers under `fx-rates`, and the result is the tree of Figure 4.

![A tree: main owns scope fx-rates with two subtask threads; each subtask owns a scope, fetch-ECB or fetch-FED, with two leaf threads.](figures/task-tree.svg)

*Figure 4. The containers that the dump reports under fx-rates, with their owners.*

The real dump holds more: the root container with `main` and the JVM's own threads, a container for the carrier threads of virtual threads, and one for each executor. Those are flat lists. Only the scopes carry their structure into the dump; here it shows that the two `fetch` scopes are owned by subtasks of `fx-rates`, which is owned by `main`. In a server, the owner of the top scope is the thread that handles a request, so a dump answers the question that unstructured code cannot: which request is this thread working for? Naming the subtask threads makes the answer easier to read. Pass `withThreadFactory` a factory made from a builder such as `Thread.ofVirtual().name("fx-", 0)`, and the threads are called `fx-0`, `fx-1` and so on.

## Structured concurrency and CompletableFuture {#vs-cf}

[CompletableFuture pipelines](/completablefuture-async-pipelines) solve a related problem, so it helps to write the page both ways. The futures version has to fail fast by hand: a `whenComplete` callback on the user future cancels the orders future when the user lookup fails, since `thenCombine` would otherwise wait for the orders. The scope version is the `page` method from before.

<details><summary>Both versions and their output</summary>

```java id="sidebyside"
package vf.ch43p;

import java.io.IOException;
import java.io.UncheckedIOException;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.StructuredTaskScope;
import java.util.concurrent.StructuredTaskScope.FailedException;

/** One page, loaded with futures and with a scope. */
public class SideBySide {

    record Page(String user, String orders) { }

    static String user(boolean up) throws IOException {
        if (!up) {
            throw new IOException("user service down");
        }
        return "Ada";
    }

    static String userUnchecked(boolean up) {
        try {
            return user(up);
        } catch (IOException e) {
            throw new UncheckedIOException(e);
        }
    }

    static Page withFutures(ExecutorService pool, boolean up,
                            SlowTask orders) {
        var list = CompletableFuture.supplyAsync(
                orders::fetchUnchecked, pool);
        var user = CompletableFuture.supplyAsync(
                () -> userUnchecked(up), pool)
                .whenComplete((u, e) -> {
                    if (e != null) {
                        list.cancel(true);    // fail fast, by hand
                    }
                });
        return user.thenCombine(list, Page::new).join();
    }

    static Page withScope(boolean up, SlowTask orders)
            throws InterruptedException {
        try (var scope = StructuredTaskScope.open()) {
            var list = scope.fork(orders::fetch);
            var user = scope.fork(() -> user(up));
            scope.join();
            return new Page(user.get(), list.get());
        }
    }

    static Throwable root(Throwable e) {
        return e.getCause() == null ? e : root(e.getCause());
    }

    static String fate(SlowTask t) {
        return t.interrupted ? "interrupted"
             : t.finished ? "finished" : "still running";
    }

    public static void main(String[] args) throws Exception {
        var ok = new SlowTask();
        ok.release.countDown();
        System.out.println("scope:   " + withScope(true, ok));

        var orders1 = new SlowTask();
        try (var pool = Executors.newVirtualThreadPerTaskExecutor()) {
            try {
                withFutures(pool, false, orders1);
            } catch (CompletionException e) {
                orders1.started.await();
                System.out.println("futures: " + root(e).getMessage()
                        + "; orders " + fate(orders1));
            }
            orders1.release.countDown();
        }

        var orders2 = new SlowTask();
        try {
            withScope(false, orders2);
        } catch (FailedException e) {
            System.out.println("scope:   " + e.getCause()
                    .getMessage() + "; orders " + fate(orders2));
        }
    }
}
```

```text id="sidebyside-out" output-of="sidebyside"
scope:   Page[user=Ada, orders=3 orders]
futures: user service down; orders still running
scope:   user service down; orders interrupted
```

</details>

Both versions produce the page when the services are up, and both report the failure when the user service is down. They differ in what happens to the orders task afterwards. The futures leave it running, because `cancel(true)` does not interrupt, while the scope interrupts it and waits for it. The rest of the comparison:

| | `CompletableFuture` | `StructuredTaskScope` |
|---|---|---|
| Style | callbacks chained on a value that arrives later | direct style: fork, block in `join`, use the results |
| Lifetime | unbounded; a future outlives its creator | bounded by a block |
| Failure | `thenCombine` and `allOf` wait for all inputs | the joiner cancels the rest at once |
| Cancellation | `cancel` completes the future; the work goes on | interrupts every unfinished subtask |
| Timeouts | `orTimeout`, `completeOnTimeout`, per future | `withTimeout`, per scope |
| Threads | any executor; no thread waits for a callback | one thread per subtask, usually virtual; the owner blocks |
| Context | nothing is inherited | subtasks inherit scoped values |
| Thread dump | pool threads, unrelated to the request | a tree of scopes and owners |
| Status | final since Java 8 | preview in Java 25 |

`CompletableFuture` remains the right tool when nothing may block: a callback-driven library, a GUI thread, an event loop, or a pipeline that reacts to values as they arrive and has no natural owner. Its combinators also compose futures that you did not create. Structured concurrency fits the common server case better, where one request fans out into a few blocking calls and must not return until they are settled. With virtual threads, blocking in `join` costs almost nothing, and the direct style reads like the sequential code it replaces.

<Quiz id="q6" />

## Concurrency as a scoped expression {#expression}

A scope that returns a value from its block behaves like an expression: it takes inputs, produces an output and leaves nothing running behind it. Two small helpers make this explicit. The first, `Par.both`, evaluates two computations at the same time and combines their values:

```java id="par-both"
    /** Runs a and b at the same time, then combines their values. */
    public static <A, B, R> R both(Callable<A> a, Callable<B> b,
            BiFunction<? super A, ? super B, ? extends R> f)
            throws InterruptedException {
        try (var scope = StructuredTaskScope.open()) {
            Subtask<A> x = scope.fork(a);
            Subtask<B> y = scope.fork(b);
            scope.join();
            return f.apply(x.get(), y.get());
        }
    }
```

Its companion `Par.map` applies a function to every element of a list, with one subtask per element, and uses `allSuccessfulOrThrow` so that the results come back in list order. Because each call returns only after its threads are gone, the calls nest like any other expressions, and the nesting is the task tree. The demo looks up three accounts concurrently, and each lookup runs a balance query and an owner query concurrently.

<details><summary>Par.map, the nested demo and its output</summary>

```java id="par-map"
    /** Like xs.stream().map(f).toList(), one thread per element. */
    public static <T, R> List<R> map(List<T> xs,
            Task<? super T, ? extends R> f)
            throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                Joiner.<R>allSuccessfulOrThrow())) {
            for (T x : xs) {
                scope.fork(() -> f.apply(x));
            }
            return scope.join().map(Subtask::get).toList();
        }
    }
```

```java id="pardemo"
        List<String> accounts = List.of("Assets:Checking",
                "Assets:Savings", "Liabilities:Card");
        List<String> lines = Par.map(accounts, account ->
                Par.both(() -> balance(account),
                         () -> owner(account),
                         (b, o) -> account + " " + b + " (" + o + ")"));
        lines.forEach(System.out::println);
```

```text id="pardemo-out" output-of="pardemo"
Assets:Checking 976 (me)
Assets:Savings 0 (me)
Liabilities:Card -300 (bank)
```

</details>

For tasks without side effects, `both(a, b, f)` has the same value as `f.apply(a.call(), b.call())`, and `Par.map(xs, f)` has the same value as `xs.stream().map(f).toList()`. Both equations can be checked as property-based tests. Concurrency changes when the work happens and leaves the meaning of the expression alone, as `parallel()` did for [streams](/parallel-streams). The helper `both` has the shape of `Validation.map2` from [errors as values](/errors-as-values#validation): two independent computations combined by a function, which is the applicative pattern of [the chapter on functors and monads](/monoids-functors-monads#applicatives). Their independence is what makes it safe to run the two at once.

`CompletableFuture.thenCombine` has the same signature, but a future is a value that can escape, be stored and be completed by anyone, so its meaning depends on everything else that holds it. A scope cannot escape its block. That is why a scope is as easy to reason about as the sequential code it replaces, while a future, a value that lives in time, asks the reader to track every place it travels.

<Quiz id="q7" />

**Problem.** A dashboard needs a user, the user's orders and a list of recommendations. Recommendations are optional: if that service fails, the dashboard shows an empty list, and the other two lookups go on. If the user or the orders lookup fails, the whole dashboard fails at once. How would you write it with one scope, and which joiner would you use?

> [!SOLUTION] Show solution
>
> 1. The user and the orders must both succeed, and a failure of either should cancel the rest. That is the policy of `open()`, the `awaitAllSuccessfulOrThrow` joiner.
> 2. Under that joiner a failed recommendations subtask would cancel the scope too, so make that subtask unable to fail. Fork a lambda that calls the recommendations service, catches its exception and returns an empty list. Let an `InterruptedException` through (or restore the interrupt flag and return), so that cancellation still ends the subtask.
> 3. After `join`, read the three handles with `get()`. The recommendations handle always holds a list, possibly an empty one.
> 4. The alternative, `awaitAll()` with a check of each state after `join`, gives up the second rule: a failed user lookup would no longer cancel the orders lookup. One scope with `open()` and the fallback inside the optional subtask keeps both rules.

The subtasks of a scope also see the scoped values that their owner has bound, which is how the context of a request, such as the current user or a deadline, reaches every thread of the tree. [Scoped values](/scoped-values#inheritance) are the subject of the next chapter.
