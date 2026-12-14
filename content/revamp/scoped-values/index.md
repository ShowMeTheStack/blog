---
title: "Scoped Values: Implicit Context Without ThreadLocal"
slug: "scoped-values"
date: "2026-12-14"
updated: "2026-12-14"
description: "A scoped value binds a piece of context, such as the current user, for the length of one call and lets everything below that call read it. This chapter shows what goes wrong with ThreadLocal, how binding, rebinding and inheritance by structured subtasks work in Java 25, and how to migrate."
tags: [java, concurrency, scoped-values, threadlocal, structured-concurrency, virtual-threads, java-25]
series: "Java"
series_order: 68
teaches: [threadlocal-problems, scopedvalue-binding, scoped-value-rebinding, scoped-value-inheritance, threadlocal-to-scopedvalue-migration]
mentions: [virtual-threads, threadlocal-cost-with-virtual-threads, structuredtaskscope, executor-framework, monads, dependency-injection-with-functions, functional-core-imperative-shell, datetimeformatter, reference-types-soft-weak-phantom, checked-exceptions-in-lambdas]
prerequisites: [virtual-threads, structuredtaskscope, executor-framework]
merged_from: []
---

Some information belongs to a whole unit of work rather than to one method: the user who sent a request, the transaction it runs in, the deadline it has to meet. Passing such a value as a parameter through every method works, but it is tiresome, because most of those methods only hand the value on to the next one. For a long time Java's answer was `ThreadLocal`: store the value in the current thread and read it wherever it is needed.

Java 25 has a better answer for most of these cases. A **scoped value**, an instance of `java.lang.ScopedValue`, binds a value for the length of one method call, lets everything that call does read it, and removes the binding when the call returns. Code further down cannot change the binding, the binding cannot leak into the next task that the thread runs, and the subtasks of a structured scope share it without copying it. Scoped values became a final feature in Java 25 with JEP 506.

**Prerequisites:** [Virtual threads](/java-virtual-threads) for the thread-per-task style, [structured concurrency](/structured-concurrency#scope) for `StructuredTaskScope`, and [the executor framework](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#executors) for thread pools.

## The trouble with ThreadLocal {#threadlocal}

A `ThreadLocal<T>` is a variable with one value per thread. `set(v)` stores a value for the current thread, `get()` returns the current thread's value, and `remove()` deletes it. When nothing has been set, `get()` returns `null`, or the result of a supplier if the variable was created with `ThreadLocal.withInitial(...)`. Two threads that call `get` on the same `ThreadLocal` object each see their own value. The class has been part of Java since version 1.2, and frameworks use it to carry the current user, the open transaction or the locale of a request.

Three properties of `ThreadLocal` cause most of its problems. The first two show up in a small request handler:

```java id="tl-mutable-leak"
    static final ThreadLocal<String> USER = new ThreadLocal<>();

    static String handle(String user) {
        USER.set(user);
        try {
            audit();
            return "report for " + USER.get();
        } finally {
            USER.remove();
        }
    }

    static void audit() {
        // ... far away, in a library, a "temporary" change:
        USER.set("admin");
    }

    static String serve(String user) {
        if (user != null) {
            USER.set(user);                // ...and never removed
        }
        return "served " + USER.get();
    }
```

**Anyone can change it.** `handle` stores the user, calls an audit routine and then builds a report. Far away, the audit routine switches the user "temporarily" and forgets to switch back. Nothing in `handle` suggests that its variable could change between two of its own lines, yet `handle("ann")` returns `report for admin`. Every method that can reach `USER` can also write it, so to know what `USER.get()` returns in `handle`, a reader has to inspect every method that `handle` calls.

**It lives as long as the thread.** `serve` sets the user only when one is given, and never removes it. In a thread pool, one thread serves task after task, and the value stays with the thread. On a single-thread executor, `serve("ann")` followed by `serve(null)` prints `served ann` twice, so the second task, which has no user at all, runs as ann. The `finally` block with `remove()` in `handle` prevents this. It is easy to forget, and no compiler checks that it is there.

![Two rows share one time axis that is split into task A, which serves ann, and task B, which has no user, both run by the same pool thread. In the ThreadLocal row, a bar labelled USER = ann starts in task A and runs to the end of task B, with the notes "set, never removed" and "B still sees ann". In the ScopedValue row, a bar labelled USER = ann covers only a call inside task A, with the note "bound for one call", and task B shows "unbound".](figures/lifetimes.svg)

*Figure 1. One pool thread runs two tasks. A thread-local value outlives the task that set it, while a scoped binding ends with the call that made it.*

**Inheriting it copies it.** An `InheritableThreadLocal` is copied into every thread that the current thread creates, at the moment the new thread is created, whether or not the new thread ever reads it. For each new thread the JDK calls the method `childValue` with the parent's value, and by default `childValue` returns the parent's object itself. The demo overrides it to count the calls:

```java id="tl-copies"
    static final AtomicInteger COPIES = new AtomicInteger();

    static final InheritableThreadLocal<List<String>> TRAIL =
            new InheritableThreadLocal<>() {
                @Override
                protected List<String> childValue(List<String> parent) {
                    COPIES.incrementAndGet();
                    return parent;         // the same mutable list!
                }
            };
```

The main thread sets `TRAIL` to a list, starts a thousand platform threads that do nothing, waits for them, and prints `copies made: 1000, values used: 0`. Then one more thread adds `"child"` to its inherited list, and the main thread prints `parent now sees: [main, child]`. Because `childValue` handed over the same reference, parent and child share one mutable list. With virtual threads, where a server may create a thread for every request or every subtask, each thread creation pays for every inheritable value that the creating thread holds.

<details><summary>The full program and its output</summary>

```java id="tl-full"
package vf.ch44;

import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicInteger;

/** The three problems of ThreadLocal, each shown deterministically. */
public class ThreadLocalProblems {

    static final ThreadLocal<String> USER = new ThreadLocal<>();

    static String handle(String user) {
        USER.set(user);
        try {
            audit();
            return "report for " + USER.get();
        } finally {
            USER.remove();
        }
    }

    static void audit() {
        // ... far away, in a library, a "temporary" change:
        USER.set("admin");
    }

    static String serve(String user) {
        if (user != null) {
            USER.set(user);                // ...and never removed
        }
        return "served " + USER.get();
    }

    static final AtomicInteger COPIES = new AtomicInteger();

    static final InheritableThreadLocal<List<String>> TRAIL =
            new InheritableThreadLocal<>() {
                @Override
                protected List<String> childValue(List<String> parent) {
                    COPIES.incrementAndGet();
                    return parent;         // the same mutable list!
                }
            };

    public static void main(String[] args) throws Exception {
        System.out.println(handle("ann"));

        try (ExecutorService pool =
                     Executors.newSingleThreadExecutor()) {
            System.out.println(pool.submit(() -> serve("ann")).get());
            System.out.println(pool.submit(() -> serve(null)).get());
        }

        TRAIL.set(new ArrayList<>(List.of("main")));
        List<Thread> children = new ArrayList<>();
        for (int i = 0; i < 1_000; i++) {
            children.add(Thread.ofPlatform().start(() -> { }));
        }
        for (Thread child : children) {
            child.join();
        }
        System.out.println("copies made: " + COPIES.get()
                           + ", values used: 0");
        Thread writer = Thread.ofPlatform()
                .start(() -> TRAIL.get().add("child"));
        writer.join();
        System.out.println("parent now sees: " + TRAIL.get());
    }
}
```

```text id="tl-out" output-of="threadlocalproblems"
report for admin
served ann
served ann
copies made: 1000, values used: 0
parent now sees: [main, child]
```

</details>

> [!WARNING] Two more ThreadLocal traps
>
> - An `InheritableThreadLocal` is copied when a thread is created, and submitting a task to an existing thread copies nothing. A pool creates its worker threads once, so tasks submitted later, from other requests, see whatever value the creating thread held back then.
> - `get()` returns `null` both when nothing was set and when `null` was set, so a caller cannot tell "no user" from "the user was explicitly cleared".

> [!DEEPER] Going deeper: where thread-local values live
>
> Each `Thread` object has its own map from `ThreadLocal` objects to values, so `get` and `set` need no locking. The map refers to its keys through weak references and to its values through ordinary strong references. When a `ThreadLocal` object becomes unreachable, its entry's key is cleared, but the value stays in the map until a later `get`, `set` or `remove` on that thread happens to clean the stale entry, or until the thread ends. In an application server whose pool threads outlive a redeployed application, such a value can keep the application's classes, and with them its whole [class loader](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#unloading), in memory. [Reference types](/inside-the-jvm-memory-class-loading-and-gc#references) covers weak references.
>
> Virtual threads support thread-local variables, and each virtual thread has its own map. A thread-local cache that cost little with two hundred pool threads costs a great deal with a million virtual threads, which [Virtual threads](/java-virtual-threads#threadlocal) discusses. A thread built with a `Thread.Builder` (Java 21) can skip the inheritance copy with `inheritInheritableThreadLocals(false)`.

<Quiz id="q1" />

## Binding a scoped value {#binding}

A scoped value is declared once, usually as a `private static final` field, because whoever can reach the field can read the value. A scoped value has no `set` method. A value is **bound** for the length of a call: `ScopedValue.where(key, value)` returns a `ScopedValue.Carrier`, whose `run` method executes a `Runnable` and whose `call` method executes an operation that returns a result, each with the binding in place. Any code that the operation calls, however deep, reads the value with `get`.

```java id="sv-basics"
    static final ScopedValue<String> USER = ScopedValue.newInstance();

    static String greet() {
        return "hello, " + USER.get();
    }

    public static void main(String[] args) throws Exception {
        ScopedValue.where(USER, "ann")
                   .run(() -> System.out.println(greet()));
        String answer = ScopedValue.where(USER, "bob")
                                   .call(() -> greet());
        System.out.println(answer);

        System.out.println("bound: " + USER.isBound()
                           + ", orElse: " + USER.orElse("nobody"));
        try {
            greet();
        } catch (NoSuchElementException e) {
            System.out.println("get: " + e.getMessage());
        }
    }
```

`greet` has no parameter and still sees `ann` inside the first binding and `bob` inside the second, so the program prints `hello, ann` and then `hello, bob`. When `run` or `call` returns, normally or by throwing, the binding is gone. Outside every binding the value is **unbound**: `isBound()` returns `false`, `orElse("nobody")` returns its argument, and `get()` throws `NoSuchElementException` with the message "ScopedValue not bound". `orElseThrow` takes a supplier and throws the exception it supplies, for code that wants its own error.

The rest of the program, in the box below, shows three finer points of the rules.

- **Checked exceptions keep their type.** `call` accepts a `ScopedValue.CallableOp<T, X>`, whose method declares `throws X`, and the compiler infers `X` from the lambda. An `IOException` thrown inside therefore leaves `call` as an `IOException`, and the caller can catch exactly that type. A plain `Callable` would widen it to `Exception` ([checked exceptions and lambdas](/checked-exceptions-and-lambdas) explains why that hurts).
- **`null` can be bound.** A bound `null` is still bound: inside `where(USER, null)`, `isBound()` is `true` and `get()` returns `null`. A scoped value can therefore tell "bound to nothing" from "not bound", which a `ThreadLocal` cannot.
- **`orElse(null)` throws** a `NullPointerException`. Java 25 made this change; the earlier previews accepted `null` there.

Several values are bound at once by chaining: `where(A, a).where(B, b).run(op)` binds both for the same call.

Whoever holds the `ScopedValue` object can both read it and bind it. A common design therefore keeps the field private and gives other code a static method that only reads it, so that the owning class decides where the value is bound. The server example near the end of this chapter has such a `current()` method; its field stays public only because the server, a different class, binds it.

<details><summary>The full program and its output</summary>

```java id="sv-full"
package vf.ch44;

import java.io.IOException;
import java.util.NoSuchElementException;

/** Declaring, binding and reading a scoped value. */
public class ScopedBasics {

    static final ScopedValue<String> USER = ScopedValue.newInstance();

    static String greet() {
        return "hello, " + USER.get();
    }

    static String load(String name) throws IOException {
        if (name.isEmpty()) {
            throw new IOException("no name");
        }
        return USER.get() + " loaded " + name;
    }

    public static void main(String[] args) throws Exception {
        ScopedValue.where(USER, "ann")
                   .run(() -> System.out.println(greet()));
        String answer = ScopedValue.where(USER, "bob")
                                   .call(() -> greet());
        System.out.println(answer);

        System.out.println("bound: " + USER.isBound()
                           + ", orElse: " + USER.orElse("nobody"));
        try {
            greet();
        } catch (NoSuchElementException e) {
            System.out.println("get: " + e.getMessage());
        }

        try {
            ScopedValue.where(USER, "cy").call(() -> load(""));
        } catch (IOException e) {        // the checked type survives
            System.out.println("call threw " + e);
        }

        System.out.println(ScopedValue.where(USER, null)
                .call(() -> USER.isBound() + " " + USER.get()));
        try {
            USER.orElse(null);
        } catch (NullPointerException e) {
            System.out.println("orElse(null) throws NPE");
        }
    }
}
```

```text id="sv-out" output-of="scopedbasics"
hello, ann
hello, bob
bound: false, orElse: nobody
get: ScopedValue not bound
call threw java.io.IOException: no name
true null
orElse(null) throws NPE
```

</details>

Scoped values were incubated in Java 20 and previewed in Java 21, 22, 23 and 24, so blog posts and libraries written in those years show slightly different APIs. Since Java 25 the feature is final and needs no `--enable-preview` flag.

> [!DEEPER] Going deeper: what changed during the previews
>
> The incubator (JEP 429, Java 20) lived in the module `jdk.incubator.concurrent`. The previews (JEPs 446, 464, 481 and 487) moved the class into `java.lang`. Early previews also had static shortcuts `ScopedValue.runWhere` and `ScopedValue.callWhere`, and JEP 487 in Java 24 removed them, leaving the single `where(...).run` and `where(...).call` style. JEP 506 in Java 25 kept the API and made `orElse` reject `null`.

## Rebinding and nested scopes {#rebinding}

A bound value can be bound again for a nested call. Inside that call the new value **shadows** the old one, as a local variable declared in an inner block shadows an outer one, and when the call returns the old value is back. The example keeps a log in which each line is indented by `DEPTH` and starts with the current user:

```java id="rebind-nested"
    static final ScopedValue<String> USER = ScopedValue.newInstance();
    static final ScopedValue<Integer> DEPTH = ScopedValue.newInstance();

    static final List<String> LOG = new ArrayList<>();

    static void log(String event) {
        LOG.add("  ".repeat(DEPTH.orElse(0)) + USER.get() + ": "
                + event);
    }

    static void request() {
        log("reads the ledger");
        ScopedValue.where(USER, "system")          // rebind...
                   .where(DEPTH, DEPTH.get() + 1)
                   .run(() -> log("rotates the journal"));
        log("writes the report");                  // ...and revert
    }

    public static void main(String[] args) {
        ScopedValue.where(USER, "ann").where(DEPTH, 0)
                   .run(Rebinding::request);
        LOG.forEach(System.out::println);
        System.out.println("after: bound " + USER.isBound());
    }
```

Run with `USER` bound to `ann` and `DEPTH` to 0, `request` leaves three log lines: `ann: reads the ledger`, then `system: rotates the journal` indented by one level, then `ann: writes the report`. After the outer `run` returns, the program prints `after: bound false`. The journal is rotated as `system`, and the report is written as `ann` again, although no code restored anything.

![Four columns show the bindings of one thread as a stack of (USER, DEPTH) pairs. While the ledger is read the stack holds ann, 0 and the log says ann. While the journal is rotated a highlighted pair system, 1 sits on top of ann, 0 and the log says system. While the report is written the stack holds ann, 0 again and the log says ann. After run returns the stack is empty and USER is unbound.](figures/binding-stack.svg)

*Figure 2. The bindings of a thread form a stack. A nested `where(...).run` pushes a pair and its return pops it.*

The precise rule is that a callee can change the value seen by itself and its callees, and never the value its caller sees. The bindings of a thread form a stack that grows and shrinks with its calls: each `where(...).run` or `where(...).call` pushes, and its return pops, also when the operation throws. This is what makes a scoped value easy to reason about: in `request`, `USER.get()` returns the same value on its last line as on its first, whatever `log` and the nested call do.

<details><summary>The full program and its output</summary>

```java id="rebind-full"
package vf.ch44;

import java.util.ArrayList;
import java.util.List;

/** Nested bindings: an inner scope shadows, and then reverts. */
public class Rebinding {

    static final ScopedValue<String> USER = ScopedValue.newInstance();
    static final ScopedValue<Integer> DEPTH = ScopedValue.newInstance();

    static final List<String> LOG = new ArrayList<>();

    static void log(String event) {
        LOG.add("  ".repeat(DEPTH.orElse(0)) + USER.get() + ": "
                + event);
    }

    static void request() {
        log("reads the ledger");
        ScopedValue.where(USER, "system")          // rebind...
                   .where(DEPTH, DEPTH.get() + 1)
                   .run(() -> log("rotates the journal"));
        log("writes the report");                  // ...and revert
    }

    public static void main(String[] args) {
        ScopedValue.where(USER, "ann").where(DEPTH, 0)
                   .run(Rebinding::request);
        LOG.forEach(System.out::println);
        System.out.println("after: bound " + USER.isBound());
    }
}
```

```text id="rebind-out" output-of="rebinding"
ann: reads the ledger
  system: rotates the journal
ann: writes the report
after: bound false
```

</details>

> [!WARNING] An immutable binding can hold a mutable value
>
> The binding cannot change, but the object it refers to can. Binding a `List` that callees add to brings back the first problem of `ThreadLocal`, and when subtasks share the list, a data race as well. Bind immutable values such as strings and records. When callees must report something back, prefer returning a value; if that is impossible, bind an object made for it, such as the thread-safe counter in the section on [migration](#migration).

<Quiz id="q2" />

### A deadline that can only shrink {#deadline}

Rebinding lets a callee narrow the context for its own callees, which is exactly what a deadline needs.

**Problem.** Write a method `within(limit, task)` that runs `task` with a deadline `limit` from now and a method `remaining()` that returns the time left. A nested `within` may shorten the deadline but never extend it: inside a `within` of 10 seconds, a nested `within` of 60 seconds must still end after at most 10 seconds, while a nested one of 2 seconds gets 2 seconds.

> [!SOLUTION] Show solution
>
> 1. Store the deadline as an `Instant` in a private `ScopedValue<Instant>` called `DEADLINE`. An absolute time is the right thing to bind, because a remaining duration would go stale as soon as time passes.
> 2. In `within`, compute the wanted deadline `Instant.now().plus(limit)`. If a deadline is already bound, keep whichever of the two is earlier; if none is bound, use the wanted one. `DEADLINE.orElse(wanted)` gives the outer deadline or the wanted one, and `isBefore` picks the earlier.
> 3. Bind the chosen instant with `where(DEADLINE, chosen).call(...)` around the task. Because the binding is nested, the shorter deadline applies only inside the inner call, and the outer deadline is back when it returns.
> 4. `remaining()` returns `Duration.between` applied to the current instant and `DEADLINE.get()`. Called outside every `within`, it throws, which is right: there is no deadline to report.
>
> Inside a `within` of 10 seconds, a nested `within` of 60 seconds wants a deadline 60 seconds away. The outer one is about 10 seconds away and earlier, so the inner call keeps the outer deadline. A nested `within` of 2 seconds wants a deadline that is earlier than the outer one and gets it. After both inner calls return, the outer deadline of about 10 seconds is in force again.

<details><summary>A complete version and its output</summary>

```java title="Deadline.java"
import java.time.Duration;
import java.time.Instant;
import java.util.concurrent.Callable;

public class Deadline {
    private static final ScopedValue<Instant> DEADLINE =
            ScopedValue.newInstance();

    static <T> T within(Duration limit, Callable<T> task) throws Exception {
        Instant wanted = Instant.now().plus(limit);
        Instant outer = DEADLINE.orElse(wanted);
        Instant chosen = wanted.isBefore(outer) ? wanted : outer;
        return ScopedValue.where(DEADLINE, chosen).call(task::call);
    }

    static Duration remaining() {
        return Duration.between(Instant.now(), DEADLINE.get());
    }

    static boolean atMost(long seconds) {
        return remaining().compareTo(Duration.ofSeconds(seconds)) <= 0;
    }

    public static void main(String[] args) throws Exception {
        within(Duration.ofSeconds(10), () -> {
            System.out.println("outer, at most 10 s: " + atMost(10));
            within(Duration.ofSeconds(60), () -> {
                System.out.println("asked 60 s, at most 10 s: " + atMost(10));
                return null;
            });
            within(Duration.ofSeconds(2), () -> {
                System.out.println("asked 2 s, at most 2 s: " + atMost(2));
                return null;
            });
            System.out.println("back out, more than 2 s: " + !atMost(2));
            return null;
        });
        System.out.println("bound after: " + DEADLINE.isBound());
    }
}
```

```text output-of="deadline"
outer, at most 10 s: true
asked 60 s, at most 10 s: true
asked 2 s, at most 2 s: true
back out, more than 2 s: true
bound after: false
```

</details>

## Inheritance by structured subtasks {#inheritance}

A scoped value is bound per thread, and a new thread starts with nothing bound. There is one exception: the subtasks forked in a [`StructuredTaskScope`](/structured-concurrency#scope) see the bindings of the thread that opened the scope. They do not copy them. Opening a scope captures a reference to the owner's current bindings, and every subtask thread starts from that reference.

> [!IMPORTANT] Preview in Java 25
>
> Scoped values are final in Java 25, but `StructuredTaskScope` is still a preview API there (JEP 505), so the next program compiles only with `javac --release 25 --enable-preview` and runs only with `java --enable-preview`. The API may still change in a later release.

```java id="inherit"
    static final ScopedValue<String> USER = ScopedValue.newInstance();

    static String task(String what) {
        return what + " by " + USER.get();
    }

    static String audit() throws InterruptedException {
        try (var scope = StructuredTaskScope.open()) {  // grandchild
            var entry = scope.fork(() -> task("audit entry"));
            scope.join();
            return entry.get();
        }
    }

    static List<String> request() throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                Joiner.<String>allSuccessfulOrThrow())) {
            scope.fork(() -> task("ledger read"));
            scope.fork(() -> ScopedValue.where(USER, "system")
                    .call(() -> task("journal rotated")));
            scope.fork(Inheritance::audit);
            return scope.join().map(Subtask::get).toList();
        }
    }

    public static void main(String[] args) throws Exception {
        ScopedValue.where(USER, "ann").call(Inheritance::request)
                   .forEach(System.out::println);
    }
```

The program prints `ledger read by ann`, `journal rotated by system` and `audit entry by ann`. All three subtasks start with `ann`. The second rebinds the value for its own work, which affects only that subtask. The third, `audit`, opens a scope of its own, and its subtask, a grandchild of the request, still sees `ann`. Bindings flow down the whole task tree.

![A task tree. At the top the request thread holds USER = ann. Three subtasks hang below it: ledger read sees ann, journal rotated rebinds USER to system for itself, and audit sees ann. Below audit a grandchild, audit entry, also sees ann. In a separate row at the bottom, labelled as started outside any scope, an executor task and a plain thread both show unbound.](figures/task-tree.svg)

*Figure 3. Subtasks of a scope share the owner's bindings at every depth. Threads started any other way begin with nothing bound.*

This sharing is safe because of the rule of [structured concurrency](/structured-concurrency#rules): the scope is closed before the owner's `call` returns, so no subtask can outlive the binding it inherited. One case would break that rule, and the scope refuses it. Suppose a thread opens a scope, then rebinds a value and forks a subtask inside the new binding. The new binding ends when the inner `run` returns, before the scope closes, so the subtask could still be running after its binding was gone. `fork` detects that the bindings differ from the ones captured when the scope was opened and throws `StructureViolationException` with the message "Scoped value bindings have changed".

<details><summary>The refused fork, the full program and its output</summary>

```java id="inherit-violation"
        ScopedValue.where(USER, "ann").call(() -> {
            try (var scope = StructuredTaskScope.open()) {
                ScopedValue.where(USER, "mallory").run(() -> {
                    try {
                        scope.fork(() -> task("sneaky"));
                    } catch (StructureViolationException e) {
                        System.out.println("fork refused: "
                                           + e.getMessage());
                    }
                });
                scope.join();
            }
            return null;
        });
```

```java id="inherit-full"
package vf.ch44p;

import java.util.List;
import java.util.concurrent.StructureViolationException;
import java.util.concurrent.StructuredTaskScope;
import java.util.concurrent.StructuredTaskScope.Joiner;
import java.util.concurrent.StructuredTaskScope.Subtask;

/** Subtasks see the bindings of the thread that opened the scope. */
public class Inheritance {

    static final ScopedValue<String> USER = ScopedValue.newInstance();

    static String task(String what) {
        return what + " by " + USER.get();
    }

    static String audit() throws InterruptedException {
        try (var scope = StructuredTaskScope.open()) {  // grandchild
            var entry = scope.fork(() -> task("audit entry"));
            scope.join();
            return entry.get();
        }
    }

    static List<String> request() throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                Joiner.<String>allSuccessfulOrThrow())) {
            scope.fork(() -> task("ledger read"));
            scope.fork(() -> ScopedValue.where(USER, "system")
                    .call(() -> task("journal rotated")));
            scope.fork(Inheritance::audit);
            return scope.join().map(Subtask::get).toList();
        }
    }

    public static void main(String[] args) throws Exception {
        ScopedValue.where(USER, "ann").call(Inheritance::request)
                   .forEach(System.out::println);

        ScopedValue.where(USER, "ann").call(() -> {
            try (var scope = StructuredTaskScope.open()) {
                ScopedValue.where(USER, "mallory").run(() -> {
                    try {
                        scope.fork(() -> task("sneaky"));
                    } catch (StructureViolationException e) {
                        System.out.println("fork refused: "
                                           + e.getMessage());
                    }
                });
                scope.join();
            }
            return null;
        });
    }
}
```

```text id="inherit-out" output-of="inheritance"
ledger read by ann
journal rotated by system
audit entry by ann
fork refused: Scoped value bindings have changed
```

</details>

### Threads that inherit nothing {#not-inherited}

Threads that are not subtasks of a scope inherit nothing. A task submitted to an executor, a thread started with `Thread.ofVirtual().start(...)`, and an [asynchronous stage](/completablefuture-async-pipelines#threads) of a `CompletableFuture` all run with no bindings. When such a task needs the context, read the value on the submitting side and bind it again inside the task:

```java id="carry"
    /** Rebinds the caller's values around a task for another thread. */
    static <T> Callable<T> carrying(Callable<T> task) {
        String user = USER.get();                  // read here...
        return () -> ScopedValue.where(USER, user) // ...bind there
                                .call(task::call);
    }
```

Inside a binding of `ann`, the demo submits the task `who`, which returns `USER.orElse("(unbound)")`, to a virtual-thread executor and gets `(unbound)`. The same task wrapped by `carrying` returns `ann`. A plain virtual thread started inside the binding again sees `(unbound)`.

<details><summary>The full program and its output</summary>

```java id="carry-full"
package vf.ch44;

import java.util.concurrent.Callable;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Only structured subtasks inherit bindings; other threads do not. */
public class NotInherited {

    static final ScopedValue<String> USER = ScopedValue.newInstance();

    static String who() {
        return USER.orElse("(unbound)");
    }

    /** Rebinds the caller's values around a task for another thread. */
    static <T> Callable<T> carrying(Callable<T> task) {
        String user = USER.get();                  // read here...
        return () -> ScopedValue.where(USER, user) // ...bind there
                                .call(task::call);
    }

    public static void main(String[] args) throws Exception {
        ScopedValue.where(USER, "ann").call(() -> {
            try (ExecutorService pool =
                         Executors.newVirtualThreadPerTaskExecutor()) {
                System.out.println("executor: "
                        + pool.submit(NotInherited::who).get());
                var carried = carrying(NotInherited::who);
                System.out.println("carried:  "
                        + pool.submit(carried).get());
            }
            String[] seen = new String[1];
            Thread t = Thread.ofVirtual().start(() -> seen[0] = who());
            t.join();
            System.out.println("thread:   " + seen[0]);
            return null;
        });
    }
}
```

```text id="carry-out" output-of="notinherited"
executor: (unbound)
carried:  ann
thread:   (unbound)
```

</details>

> [!DEEPER] Going deeper: why reading and inheriting are cheap
>
> In the OpenJDK implementation, the bindings of a thread are an immutable linked list. `where(...).run` pushes a node and pops it on the way out, and inheriting the bindings copies one reference, however many values are bound. `get` searches the list once and then keeps the result in a small per-thread cache, so repeated reads in a loop are fast. The cache has 16 entries by default; in the current release, the JDK's tuning property `java.lang.ScopedValue.cacheSize` sets it to a power of 2 from 2 to 16. The practical advice is to bind few values and to group related ones in a record.

<Quiz id="q3" />

<Quiz id="q4" />

## Migrating from ThreadLocal {#migration}

Most uses of `ThreadLocal` for context have the same shape: `set` at the top of a unit of work, `get` anywhere below, and `remove` in a `finally` block. That bracket is exactly what `where(...).call` expresses. Take a transfer that records its transaction identifier in one thread-local variable and counts its queries in another, where each `query()` increments the counter with `QUERIES.set(QUERIES.get() + 1)` and the transfer removes both in a `finally`. Migrated, it reads:

```java id="migration-after"
    static final class After {
        private static final ScopedValue<String> TX =
                ScopedValue.newInstance();
        private static final ScopedValue<AtomicInteger> QUERIES =
                ScopedValue.newInstance();

        static String transfer(String tx) {
            var queries = new AtomicInteger();
            return ScopedValue.where(TX, tx).where(QUERIES, queries)
                    .call(() -> {
                        query();
                        query();
                        return TX.get() + ": " + queries.get()
                               + " queries";
                    });
        }

        static void query() {
            QUERIES.get().incrementAndGet();   // mutate, not rebind
        }
    }
```

Both versions print `tx-1: 2 queries`. The transaction identifier becomes a binding, and the `try`/`finally` block disappears with it. The query counter is the interesting part. In the old code a callee wrote a new value back into the thread-local variable. A scoped value cannot be written, so the binder creates a counter object, binds it, and reads it at the end. The flow of information is now visible in one place.

<details><summary>The ThreadLocal version and the output of both</summary>

```java id="migration-before"
    static final class Before {
        private static final ThreadLocal<String> TX =
                new ThreadLocal<>();
        private static final ThreadLocal<Integer> QUERIES =
                ThreadLocal.withInitial(() -> 0);

        static String transfer(String tx) {
            TX.set(tx);
            try {
                query();
                query();
                return TX.get() + ": " + QUERIES.get() + " queries";
            } finally {
                TX.remove();
                QUERIES.remove();
            }
        }

        static void query() {
            QUERIES.set(QUERIES.get() + 1);    // callee writes back
        }
    }

    public static void main(String[] args) {
        System.out.println("before: " + Before.transfer("tx-1"));
        System.out.println("after:  " + After.transfer("tx-1"));
    }
```

```text id="migration-out" output-of="migration"
before: tx-1: 2 queries
after:  tx-1: 2 queries
```

</details>

The migration follows four steps.

1. Each `set` with its matching `remove` becomes `where(...).run` or `where(...).call` around the code between them. A `set` without a `remove` is a leak today, so first find where its unit of work really ends.
2. A `set` further down becomes a nested rebinding if it is a temporary change. If a callee reports something back, the callee should return a value, or the caller binds a holder object as above.
3. An `InheritableThreadLocal` used to reach worker threads becomes a structured scope. Tasks for an executor carry their values explicitly, as `carrying` does.
4. Per-thread caches, such as a `ThreadLocal<SimpleDateFormat>`, are not context: they exist because a class is not thread-safe. Keep them, or replace the class with an immutable one such as `DateTimeFormatter` from [java.time](/dates-money-and-big-numbers).

A `ThreadLocal` that is set in one method and read in a method that the first one does not call, for example set by a filter and read by a later callback, cannot become a scoped value directly: the code must first be restructured so that the reading happens inside a call made by the setting code. Kata 8 of the [refactoring katas](/refactoring-katas#context) works through such a migration.

<Quiz id="q5" />

## Scoped values as implicit context {#implicit-context}

There is a purely functional way to give a whole computation access to an environment: make the computation a function of the environment. The `Reader<E, A>` record in the next program wraps a `Function<E, A>` from an environment `E` to a result `A`. Its static method `ask()` returns the environment itself, `map` transforms a result, `flatMap` passes the same environment to two steps in a row, and `local` runs a reader in a modified environment. Here is a two-level report, written once with readers and once with a scoped value:

```java id="reader-both"
    static Reader<Env, String> amount(BigDecimal value) {
        return Reader.<Env>ask()
                .map(env -> value + " " + env.currency());
    }

    static Reader<Env, String> report(BigDecimal value) {
        return Reader.<Env>ask().flatMap(env -> amount(value)
                .map(a -> env.user() + " owes " + a));
    }

    static final ScopedValue<Env> ENV = ScopedValue.newInstance();

    static String amountSv(BigDecimal value) {
        return value + " " + ENV.get().currency();
    }

    static String reportSv(BigDecimal value) {
        return ENV.get().user() + " owes " + amountSv(value);
    }
```

For an environment with user `ann` and currency `EUR`, both versions return `ann owes 12.50 EUR`. With the currency changed to `USD`, once through `local` and once through a nested binding, both return `ann owes 12.50 USD`.

<details><summary>The Reader record, the full program and its output</summary>

```java id="reader-full"
package vf.ch44;

import java.math.BigDecimal;
import java.util.function.Function;

/** The same report, with an explicit reader and with a scoped value. */
public class ReaderPattern {

    record Env(String user, String currency) { }

    /** A computation that needs an environment E to produce an A. */
    record Reader<E, A>(Function<E, A> run) {
        static <E> Reader<E, E> ask() {
            return new Reader<>(e -> e);
        }

        <B> Reader<E, B> map(Function<? super A, ? extends B> f) {
            return new Reader<>(e -> f.apply(run.apply(e)));
        }

        <B> Reader<E, B> flatMap(Function<? super A, Reader<E, B>> f) {
            return new Reader<>(
                    e -> f.apply(run.apply(e)).run.apply(e));
        }

        /** Runs this reader in a modified environment. */
        Reader<E, A> local(Function<E, E> change) {
            return new Reader<>(e -> run.apply(change.apply(e)));
        }
    }

    static Reader<Env, String> amount(BigDecimal value) {
        return Reader.<Env>ask()
                .map(env -> value + " " + env.currency());
    }

    static Reader<Env, String> report(BigDecimal value) {
        return Reader.<Env>ask().flatMap(env -> amount(value)
                .map(a -> env.user() + " owes " + a));
    }

    static final ScopedValue<Env> ENV = ScopedValue.newInstance();

    static String amountSv(BigDecimal value) {
        return value + " " + ENV.get().currency();
    }

    static String reportSv(BigDecimal value) {
        return ENV.get().user() + " owes " + amountSv(value);
    }

    public static void main(String[] args) {
        var env = new Env("ann", "EUR");
        var value = new BigDecimal("12.50");
        System.out.println(report(value).run().apply(env));
        System.out.println(ScopedValue.where(ENV, env)
                .call(() -> reportSv(value)));

        Function<Env, Env> toUsd = e -> new Env(e.user(), "USD");
        System.out.println(report(value).local(toUsd).run().apply(env));
        System.out.println(ScopedValue.where(ENV, env).call(() ->
                ScopedValue.where(ENV, toUsd.apply(ENV.get()))
                           .call(() -> reportSv(value))));
    }
}
```

```text id="reader-out" output-of="readerpattern"
ann owes 12.50 EUR
ann owes 12.50 EUR
ann owes 12.50 USD
ann owes 12.50 USD
```

</details>

A computation that needs a read-only environment is a function from `E` to `A`. Composing such functions so that each one receives the same environment gives the **reader monad** ([monads](/monoids-functors-monads) introduces the pattern). A scoped value is the same idea built into the runtime:

| Reader | Scoped value |
|---|---|
| `ask()` returns the environment | `ENV.get()` |
| `flatMap` passes it to the next step | an ordinary method call |
| `local(change)` runs a step in a changed environment | a nested `where(ENV, ...).call(...)` |
| `run().apply(env)` supplies the environment | the outer `where(ENV, env).call(...)` |

The two styles trade different things. `Reader<Env, String>` says in its type that the report needs an environment, while `reportSv(BigDecimal)` does not, and calling it outside a binding fails only at run time. In exchange, the methods between the binding and the reading need no change at all. This is the trade-off of [functional architecture](/functional-architecture#di) one level down: pass dependencies explicitly where they shape the design, and use a scoped value for thin, pervasive context that every layer would otherwise have to forward.

<Quiz id="q6" />

## One binding per request in a server {#server}

Tally is a small ledger program that records postings to accounts and serves them [over HTTP](/http-client-and-server#minimal-server), with [a pure core and a thin server around it](/functional-architecture#core-shell). One of its routes reports an account's total in the caller's own currency, and a journal records who added each entry. The context is a record with a scoped value as a static field, and `current()` reads it with `orElseThrow`. The server binds one context per request, built from two request headers, before it runs the request, so nothing between the handler and the route passes the context on. A request with an unknown currency code is answered with status 400 (Bad Request) before any handler runs. After the `catch`, the server method writes the status and body of `response` back to the client.

<details><summary>The context record, the binding in the server, the route and the demo's output</summary>

```java id="tally-context"
public record RequestContext(String user, Currency base) {

    public static final ScopedValue<RequestContext> CURRENT =
            ScopedValue.newInstance();

    public RequestContext {
        Objects.requireNonNull(user, "user");
        Objects.requireNonNull(base, "base");
    }

    /** The context of the request this thread is serving. */
    public static RequestContext current() {
        return CURRENT.orElseThrow(() -> new IllegalStateException(
                "not serving a request"));
    }

    /** From request headers; a missing header takes a default. */
    public static RequestContext of(String user, String currency) {
        return new RequestContext(
                user == null ? "anonymous" : user,
                Currency.getInstance(currency == null ? "EUR"
                                                      : currency));
    }
}
```

```java id="tally-exchange"
    private void exchange(HttpExchange ex) throws IOException {
        var request = new Request(ex.getRequestMethod(),
                ex.getRequestURI().toString(),
                new String(ex.getRequestBody().readAllBytes(),
                           StandardCharsets.UTF_8));
        var headers = ex.getRequestHeaders();
        Response response;
        try {
            var context = RequestContext.of(
                    headers.getFirst("X-User"),
                    headers.getFirst("X-Currency"));
            response = ScopedValue
                    .where(RequestContext.CURRENT, context)
                    .call(() -> apply(request));
        } catch (IllegalArgumentException e) {
            response = new Response(400, "unknown currency");
        }
    }
```

```java id="tally-total"
    static Response total(Ledger ledger, String account) {
        List<Optional<Money>> amounts = ledger
                .select(line -> line.account().isUnder(account))
                .stream()
                .map(line -> inBase(ledger, line))
                .toList();
        if (amounts.stream().anyMatch(Optional::isEmpty)) {
            return new Response(409, "no price for "
                    + RequestContext.current().base());
        }
        return new Response(200, account + " " + amounts.stream()
                .flatMap(Optional::stream)
                .reduce(Money::plus)
                .map(Money::toString)
                .orElse("0"));
    }

    /** Deep in the call chain; no parameter carries the currency. */
    static Optional<Money> inBase(Ledger ledger, Line line) {
        Currency base = RequestContext.current().base();
        return ledger.convert(line.amount(), base, line.date());
    }
```

```text id="tally-out" output-of="contextdemo"
ann GET /total?account=Expenses:Food -> 200
  Expenses:Food 460.20 EUR
bob GET /total?account=Expenses:Food -> 409
  no price for USD
ann POST /transactions -> 201
  added 1 entry
bob GET /total?account=Expenses:Food -> 200
  Expenses:Food 497.02 USD
- GET /total?account=Expenses -> 400
  unknown currency
journal: ann added P 2026-01-01 EUR 1.0841 USD
```

</details>

The route reads the currency at the bottom of the call chain, in the method that converts each amount with the ledger's exchange-rate entries. In the demo, the user ann sees her food expenses in euros. The user bob asks in dollars and gets status 409 (Conflict), because the ledger has no rate from euros to dollars yet. Then ann posts one, the journal records that she did, and bob's next request succeeds. Each request ran on its own virtual thread with its own binding, and nothing had to be removed afterwards. The pure core is unchanged: the scoped value lives only in the server around it, and a test can call the route without a server by binding a context itself.

## Choosing between ThreadLocal and ScopedValue {#choosing}

The two mechanisms answer the same question, how deep code gets at a value it was not passed, with different guarantees:

| | `ThreadLocal` | `ScopedValue` |
|---|---|---|
| Change the value | any code, any time, with `set` | only by a nested binding, for a nested call |
| Lifetime | until `remove` or the thread ends | exactly one `run` or `call` |
| Child threads | copied at creation if inheritable | shared by scope subtasks, others get nothing |
| Cost of a new thread | one copy per inheritable value | one reference |
| Unset versus `null` | indistinguishable | `isBound` tells them apart |
| Good for | per-thread caches of unsafe objects | request context, transactions, deadlines |

Virtual threads change only part of this picture. When every request runs on a fresh virtual thread, a forgotten `remove()` no longer leaks into the next request, because the thread ends with the request. Any callee can still overwrite the value, however, and an inheritable value is still copied into every thread the request creates, so the first and third problems remain. Logging libraries show the same pattern: the mapped diagnostic context of SLF4J and Logback, which adds fields such as a request identifier to every log line, lives in a thread-local map, so any code can change it, and a forgotten `MDC.clear()` leaks it into the next task on a pool thread.

A scoped value follows the call stack, and that is also its limit. Callbacks that run later on another thread, such as the asynchronous stages of a `CompletableFuture` or the operators of a reactive pipeline that has switched threads, run outside the call that made the binding and see nothing, so their context has to be captured and passed explicitly, as `carrying` does. The next chapter, [reactive programming](/reactive-programming-in-java), works with exactly such pipelines, where data flows between threads rather than down one call stack.

<Quiz id="q7" />
