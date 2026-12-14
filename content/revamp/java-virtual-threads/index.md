---
title: "Virtual Threads: Thread-per-Request at Scale"
slug: "java-virtual-threads"
date: "2026-12-14"
updated: "2026-12-14"
description: "A virtual thread is a java.lang.Thread that parks on the heap instead of holding an operating-system thread while it waits. This chapter covers why thread-per-request stopped scaling, how virtual threads run on carrier threads, pinning, semaphores instead of pools, ThreadLocal costs, thread dumps, mapConcurrent and measured throughput."
tags: [java, concurrency, virtual-threads, project-loom, carrier-threads, pinning, semaphore, threadlocal, jfr, littles-law]
series: "Java"
series_order: 66
teaches: [thread-per-request-problem, carrier-threads-and-continuations, virtual-thread-executor, semaphores-not-pools, threadlocal-cost-with-virtual-threads, virtual-thread-observability, virtual-threads, pinning]
mentions: [executor-framework, executor-shutdown, java-semaphore, thread-pool-sizing, kernel-level-threads, green-threads, completablefuture-composition, gatherers-mapconcurrent, threadlocal-problems, jfr-recordings, class-initialization-timing, structuredtaskscope, reactive-vs-virtual-threads]
prerequisites: [java-thread-creation, executor-framework, completablefuture-composition, kernel-level-threads]
merged_from: []
---

A server that gives each request its own thread is the easiest kind of concurrent program to write. The code for one request is ordinary sequential Java that reads a row from a database, calls another service and writes the response. When it waits, it blocks, and the thread's stack remembers where it was, so stack traces make sense and a debugger can step through a request line by line. The trouble is the number of threads this model needs.

A **virtual thread** is a `java.lang.Thread` that costs about as much as a small object instead of an operating-system thread. When it blocks, it steps off the processor and leaves only a small heap object behind. Virtual threads became a standard feature in Java 21 (JEP 444), after previews in Java 19 and 20, and they let plain blocking code serve hundreds of thousands of concurrent requests. This chapter shows how to create them, how the JVM runs them, what can still go wrong, and what they buy when measured.

**Prerequisites:** [Threads](/threads) for kernel-level and user-level threads, [the Executor framework](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#executors) for `ExecutorService`, `Future` and `Semaphore`, and [CompletableFuture](/completablefuture-async-pipelines) for asynchronous pipelines.

## The thread-per-request problem {#problem}

Most requests spend nearly all their time waiting for a database, the network or a disk. A request that takes 200 ms may use the processor for 2 ms of that, which is 1% of its life. How many requests are in progress at once follows from **Little's law**, a result from queueing theory that holds for any stable system:

$$
L = \lambda W
$$

Here $L$ is the average number of requests in progress, $\lambda$ the arrival rate and $W$ the average time a request spends in the system. At 2,000 requests per second and 200 ms each,

$$
L = 2000 \times 0.2 = 400,
$$

so a server with one thread per request has 400 threads at any moment, nearly all of them blocked. At 20,000 requests per second the same arithmetic gives 4,000 threads.

A **platform thread**, the kind Java has always had, is a thin wrapper around an operating-system thread. The kernel creates it with a system call, keeps scheduling data for it, switches to and from it with a kernel context switch, and reserves a stack for it, by default 1 MB of address space on 64-bit Linux. Reserved address space is different from memory in use. A page of the stack becomes resident only when the thread touches it, and a thread blocked in a shallow call has touched only a few pages of 4 KB. So 10,000 platform threads reserve $10\,000 \times 1\text{ MB} \approx 10\text{ GB}$ of address space without using anywhere near that much RAM. What limits platform threads in practice is the kernel's work per thread (creation, scheduling, context switches) and its limits on the number of threads, which apply to the whole system and to each user. A server runs a few thousand of them comfortably, but a few hundred thousand overwhelm the kernel.

So servers keep their threads in a **pool** of fixed size. When every pooled thread is blocked, new requests wait in the pool's queue even though the processor is idle. The program below shows the effect in miniature. Each request sleeps for 200 ms, standing in for a database call, and 100 such requests are served first by a pool of 10 platform threads and then by one virtual thread per request.

```java id="pool-request"
    /** A request that spends all its time waiting, like most do. */
    static Callable<Integer> request(int id) {
        return () -> {
            Thread.sleep(WAIT);          // the database, the network
            return id;
        };
    }

    static long millisToServe(ExecutorService executor, int count)
            throws InterruptedException {
        List<Callable<Integer>> requests = IntStream.range(0, count)
                .mapToObj(PoolVersusVirtual::request)
                .toList();
        long start = System.nanoTime();
        try (executor) {                 // close() waits for all
            executor.invokeAll(requests);
        }
        return (System.nanoTime() - start) / 1_000_000;
    }
```

`millisToServe` hands every request to an executor with `invokeAll`, which waits for all the results, and closes the executor, which also waits. The `main` method calls it once with `Executors.newFixedThreadPool(10)` and once with `newVirtualThreadPerTaskExecutor()`. Elapsed times vary from run to run, so the program prints a verdict instead of milliseconds.

<details><summary>Full program</summary>

```java id="pool-full"
package vf.ch42;

import java.time.Duration;
import java.util.List;
import java.util.concurrent.Callable;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.stream.IntStream;

/** A hundred blocking requests: a pool of ten threads, or one each. */
public class PoolVersusVirtual {

    static final Duration WAIT = Duration.ofMillis(200);

    /** A request that spends all its time waiting, like most do. */
    static Callable<Integer> request(int id) {
        return () -> {
            Thread.sleep(WAIT);          // the database, the network
            return id;
        };
    }

    static long millisToServe(ExecutorService executor, int count)
            throws InterruptedException {
        List<Callable<Integer>> requests = IntStream.range(0, count)
                .mapToObj(PoolVersusVirtual::request)
                .toList();
        long start = System.nanoTime();
        try (executor) {                 // close() waits for all
            executor.invokeAll(requests);
        }
        return (System.nanoTime() - start) / 1_000_000;
    }

    public static void main(String[] args) throws Exception {
        long pooled = millisToServe(
                Executors.newFixedThreadPool(10), 100);
        long virtual = millisToServe(
                Executors.newVirtualThreadPerTaskExecutor(), 100);
        System.out.println("100 requests, each waiting 200 ms");
        System.out.println("pool of 10 platform threads: "
                + (pooled >= 2_000 ? "at least 2 s (10 rounds)"
                                   : "UNEXPECTED " + pooled));
        System.out.println("one virtual thread each:     "
                + (virtual < 1_000 ? "under 1 s (one round)"
                                   : "UNEXPECTED " + virtual));
    }
}
```

</details>

```text id="pool-out" output-of="poolversusvirtual"
100 requests, each waiting 200 ms
pool of 10 platform threads: at least 2 s (10 rounds)
one virtual thread each:     under 1 s (one round)
```

With 10 threads the 100 requests are served in $100 / 10 = 10$ rounds, so the batch takes at least $10 \times 200 = 2000$ ms. With a thread each, all 100 requests wait at the same time and the batch takes one round. The processor did almost nothing in either case; the pool size set the limit.

![Two timelines on a common axis from 0 to 2000 ms. Top: a pool of 10 platform threads serves the 100 requests in ten consecutive boxes of 200 ms, each holding 10 requests, so the batch ends at 2000 ms. Bottom: with one virtual thread per request, a single box of 200 ms holds all 100 requests.](figures/pool-vs-virtual.svg)

*Figure 1. The same 100 requests of 200 ms each. A pool of 10 serves them in ten rounds; virtual threads serve them in one.*

The traditional way around this limit is asynchronous programming: never block, return a `CompletableFuture` or register a callback, and let a few threads run whichever continuation is ready. It scales, and [the CompletableFuture chapter](/completablefuture-async-pipelines) shows how to do it well. It also gives up what made thread-per-request pleasant. A request becomes a chain of lambdas instead of a sequence of statements, loops and `try` blocks must be rebuilt from combinators, and a stack trace shows the pool's internals instead of the request. Virtual threads keep the blocking style and make the thread cheap instead.

**Problem.** A service receives 500 requests per second, and each spends 300 ms waiting for a database. How many requests are in progress on average? What happens with a pool of 100 threads? And what happens with a virtual thread per request if the database allows only 50 connections?

> [!SOLUTION] Show solution
>
> 1. By Little's law, the number in progress is
>
>    $$
>    L = 500 \times 0.3 = 150.
>    $$
>
> 2. A pool of 100 threads holds only 100 of these requests. Each thread completes one request every 0.3 s, so the pool serves at most
>
>    $$
>    \frac{100}{0.3} \approx 333
>    $$
>
>    requests per second. Requests arrive at 500 per second, so the queue grows without bound while the processor is nearly idle.
>
> 3. With a virtual thread per request, all 150 requests can wait at once, and the database becomes the limit. With 50 connections, at most
>
>    $$
>    \frac{50}{0.3} \approx 167
>    $$
>
>    requests per second can complete, so requests pile up waiting for a connection. Virtual threads remove the limit on threads. They cannot add capacity to the database; they make the real bottleneck visible.

<Quiz id="q1" />

## Creating virtual threads {#creating}

A virtual thread is an instance of `java.lang.Thread`, so there is no new class to learn, only new ways to create one. `Thread.ofVirtual()` returns a builder: `name(...)` sets a name, `start(task)` creates and starts the thread, `unstarted(task)` creates it in state `NEW`, and `factory()` returns a `ThreadFactory` for APIs that take one. `Thread.startVirtualThread(task)` is the one-line form. A name with a counter, `name("fetch-", 0)`, gives the threads of a factory the names fetch-0, fetch-1 and so on.

Some properties are fixed by the design. A virtual thread is always a daemon thread, so it never keeps the JVM alive. Its priority is always `Thread.NORM_PRIORITY`, which is 5, and `setPriority` is silently ignored. Calling `setDaemon(false)` throws `IllegalArgumentException`.

<details><summary>Each way to create one, and the fixed properties, with output</summary>

```java id="creating-start"
        Thread t = Thread.ofVirtual()
                .name("greeter")
                .start(() -> System.out.println("hello from "
                        + Thread.currentThread().getName()));
        t.join();

        Thread quick = Thread.startVirtualThread(() -> { });
        quick.join();

        Thread later = Thread.ofVirtual().unstarted(() -> { });
        System.out.println("unstarted: " + later.getState());

        System.out.println("virtual: " + t.isVirtual()
                + ", daemon: " + t.isDaemon()
                + ", priority: " + t.getPriority());
        try {
            later.setDaemon(false);
        } catch (IllegalArgumentException e) {
            System.out.println("setDaemon(false): " + e.getMessage());
        }
        later.setPriority(Thread.MAX_PRIORITY);  // silently ignored
        System.out.println("priority after setPriority(10): "
                + later.getPriority());

        ThreadFactory factory = Thread.ofVirtual()
                .name("fetch-", 0)             // fetch-0, fetch-1, ...
                .factory();
        Thread first = factory.newThread(() -> { });
        System.out.println("from a factory: " + first.getName()
                + ", " + first.getState());
```

```text id="creating-out" output-of="creating"
hello from greeter
unstarted: NEW
virtual: true, daemon: true, priority: 5
setDaemon(false): 'false' not legal for virtual threads
priority after setPriority(10): 5
from a factory: fetch-0, NEW
```

</details>

Most code submits tasks to an `ExecutorService`, and the factory method `newVirtualThreadPerTaskExecutor()` in `Executors` returns one that starts a new virtual thread for every task. Since Java 19 an `ExecutorService` is [`AutoCloseable`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#shutdown), and `close` waits until every submitted task has finished, so a try-with-resources block is a scope that no task outlives:

```java id="creating-executor"
        try (ExecutorService executor =
                     Executors.newVirtualThreadPerTaskExecutor()) {
            List<Future<Integer>> squares = IntStream.rangeClosed(1, 10)
                    .mapToObj(i -> executor.submit(() -> i * i))
                    .toList();
            int sum = 0;
            for (Future<Integer> f : squares) {
                sum += f.get();
            }
            System.out.println("sum of squares: " + sum);
        }                                     // waits for every task
```

The ten tasks compute the squares of 1 to 10 at the same time, and the program prints that their sum is 385.

This executor does not pool. Every task gets a fresh thread, which ends with the task. Pooling exists to spread the cost of creating an expensive resource over many uses, and a virtual thread is cheap: creating one costs about as much as allocating a small object. A pool of virtual threads would only add a queue and a limit, and [a semaphore](#semaphore) gives a better limit when one is needed.

> [!WARNING]
> Do not pool virtual threads. Passing `Thread.ofVirtual().factory()` to `newFixedThreadPool(200, ...)` compiles and runs, and it combines the drawbacks of both kinds of thread. The 200 virtual threads live as long as the pool, so `ThreadLocal` values leak from one task to the next, and a queue sits in front of them, so concurrency is limited exactly as with platform threads. Create one virtual thread per task and let it end with the task.

Because virtual threads are daemons, a `main` method that starts some and returns may end the program before they print anything: the JVM exits as soon as only daemon threads remain. Wait for them with `join`, or start them from an executor inside try-with-resources. A virtual thread also has no name unless you give it one, so `getName()` returns the empty string and a log line that prints only the thread name says nothing. The program below starts three unnamed virtual threads, waits for them, and then prints what each one recorded about itself, in a fixed order.

<details><summary>A first virtual-thread program that waits for its threads</summary>

```java id="hello" title="VirtualHello.java"
import java.util.ArrayList;
import java.util.List;

public class VirtualHello {
    public static void main(String[] args) throws InterruptedException {
        String[] report = new String[3];
        List<Thread> threads = new ArrayList<>();
        for (int i = 0; i < report.length; i++) {
            int id = i;
            threads.add(Thread.ofVirtual().start(() -> {
                Thread me = Thread.currentThread();
                report[id] = "task " + id + ": name='" + me.getName()
                        + "', virtual=" + me.isVirtual()
                        + ", daemon=" + me.isDaemon();
            }));
        }
        for (Thread t : threads) {
            t.join();              // daemons: main must wait for them
        }
        for (String line : report) {
            System.out.println(line);
        }
    }
}
```

```text id="hello-out" output-of="VirtualHello"
task 0: name='', virtual=true, daemon=true
task 1: name='', virtual=true, daemon=true
task 2: name='', virtual=true, daemon=true
```

</details>

<Quiz id="q2" />

## How virtual threads work {#carriers}

A virtual thread is a `Runnable` plus a **continuation**, an object that can run code, stop in the middle and later resume exactly where it stopped. Continuations are an internal JDK class (`jdk.internal.vm.Continuation`) without a public API, but the idea is simple. Running a continuation pushes its frames onto the stack of the thread that runs it. **Yielding** copies those frames into a **stack chunk**, an ordinary object on the heap, and returns. Resuming copies the frames back, lazily, a few at a time.

The threads that run continuations are called **carrier threads**. They are ordinary platform threads, the workers of a dedicated `ForkJoinPool`, one per processor core by default. Starting a virtual thread submits it to that pool. When a worker picks it up, the virtual thread is **mounted**: its frames are on the worker's stack, and `Thread.currentThread()` returns the virtual thread instead of the worker. When the virtual thread blocks, for example in `Thread.sleep`, a socket read or a lock from `java.util.concurrent`, the JDK code for that operation parks the virtual thread instead of the carrier. It yields the continuation, which **unmounts** the virtual thread and frees the worker for another one. When the reason for waiting goes away (a timer fires, data arrives, a lock is released), the virtual thread is submitted to the pool again, and it usually resumes on a different carrier.

![Two carrier threads, carrier 1 and carrier 2, at the top, labelled as ForkJoinPool workers. Carrier 1 has virtual thread A mounted and carrier 2 has virtual thread B mounted. An arrow from A leads down into a heap region, where A's frames become A's stack chunk when A parks. Next to it in the heap is C's stack chunk, a thread that parked earlier. A dashed arrow leads from C's stack chunk back up to the carriers: when C can continue, any free carrier mounts it.](figures/carriers.svg)

*Figure 2. Carriers run whichever virtual thread is ready. A thread that parks is copied to the heap, and when it can continue, any free carrier mounts it again.*

In the terms of the [threads chapter](/threads#threading-models), this is the many-to-many model: many user-level threads multiplexed by the JVM onto a few kernel threads. Switching from one virtual thread to another happens in user space by copying frames, which costs much less than a kernel context switch, although it is not free.

A thread's `toString` shows the mounting. For a mounted virtual thread it names the carrier after an `@`; for an unmounted one it shows only the state. Thread identifiers and worker numbers vary between runs, so the program's `normalize` method replaces every run of digits with `N`:

```java id="carrier-peek"
        var gate = new CountDownLatch(1);
        Thread vt = Thread.ofVirtual().name("peek").start(() -> {
            Thread me = Thread.currentThread();
            System.out.println("mounted:   " + normalize(me));
            System.out.println("current thread is virtual: "
                    + me.isVirtual());
            try {
                gate.await();              // parks: unmounts
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        });
        while (vt.getState() != Thread.State.WAITING) {
            Thread.onSpinWait();           // until it has parked
        }
        System.out.println("parked:    " + normalize(vt));
        gate.countDown();
        vt.join();
        System.out.println("finished:  " + normalize(vt));
```

```text id="carrier-out" output-of="carrierpeek"
mounted:   VirtualThread[#N,peek]/runnable@ForkJoinPool-N-worker-N
current thread is virtual: true
parked:    VirtualThread[#N,peek]/waiting
finished:  VirtualThread[#N,peek]/terminated
```

While the virtual thread prints the first line, it runs on a `ForkJoinPool` worker. While it waits on the latch, it has no carrier at all: it is a stack chunk on the heap, reachable from the latch that will wake it. A parked virtual thread costs memory in proportion to the depth of its stack, usually a few hundred bytes to a few kilobytes, and no operating-system resources, which is why a million waiting virtual threads are affordable. Stack chunks are heap objects, so a huge number of parked threads also means work for the garbage collector.

Not every blocking operation can unmount. Most file-system I/O cannot, because the operating system offers no general way to wait for it without blocking a thread. On Java 25 an ordinary file read or write simply holds its carrier while it blocks, on the assumption that local file access is brief. If as many slow file operations are in progress as there are carriers, for example on a network file system, no other virtual thread runs until one of them finishes. For a few operations expected to block for long, such as `FileChannel.force`, synchronous writes, host-name lookups and `Process.waitFor`, the scheduler **compensates** instead, by temporarily adding a carrier to the pool. (Java 21 compensated for ordinary file I/O as well; later releases dropped that.) Socket I/O and the blocking classes of `java.util.concurrent` unmount, while file reads and writes hold the carrier.

> [!DEEPER] Going deeper
> The scheduler reads three system properties once, when the first virtual thread is created. They are set on the command line and are rarely needed outside experiments and as a last resort for code that pins carriers:
>
> | Property | Meaning and default |
> |---|---|
> | `jdk.virtualThreadScheduler.parallelism` | carriers that run virtual threads; the number of processors |
> | `jdk.virtualThreadScheduler.maxPoolSize` | the most carriers the pool may have while it compensates for blocked ones; the larger of the parallelism and 256 |
> | `jdk.virtualThreadScheduler.minRunnable` | carriers kept available while some are blocked; half the parallelism, at least 1 |
>
> Java has scheduled threads in user space before. Some early JVMs ran **green threads**, scheduled by the JVM on a single kernel thread, the many-to-one model of the [threads chapter](/threads#threading-models). Green threads could not use more than one processor, and one blocking system call stopped all of them, so Java moved to one kernel thread per `Thread`. Virtual threads return to user-level scheduling with the many-to-many model, and the JDK's blocking operations were rewritten so that they park the virtual thread instead of blocking the kernel thread underneath.

<Quiz id="q3" />

## Pinning {#pinning}

A virtual thread that blocks while it cannot unmount is **pinned**: it keeps its carrier, and that carrier can run nothing else until the thread continues. With one carrier per core, a few pinned threads can stall every virtual thread in the program.

Up to and including Java 23, the most common cause was `synchronized`. The JVM recorded the carrier thread as the owner of a monitor, so a virtual thread that blocked while holding a monitor, or while waiting to enter one, could not let go of its carrier, and `Object.wait` pinned too. Many libraries replaced `synchronized` with `ReentrantLock` for this reason. JEP 491, delivered in Java 24, changed the JVM so that monitors belong to the virtual thread itself. A virtual thread now unmounts when it blocks inside `synchronized`, when it waits to enter a `synchronized` block, and in `Object.wait`.

Two causes remain, and JEP 491 names them. A virtual thread cannot unmount while a **native frame** is on its stack, because the JVM cannot copy frames it did not create. It also cannot unmount while it runs, or waits for, a **class initializer** (a `static` block).

An experiment checks all three places. It blocks one virtual thread on a latch inside a `synchronized` block, inside a `static` initializer, or inside a Java method that C's `qsort` calls back through the foreign function and memory API (final in Java 22, JEP 454), so that native frames sit between Java frames. Then it asks whether a second virtual thread can run at all. With many carriers the second thread would always run, so each check runs in a fresh JVM with exactly one carrier (the scheduler properties `parallelism` and `maxPoolSize` both set to 1).

<details><summary>The three blocking places, the probe and the single-carrier launcher</summary>

```java id="pin-check"
    /** Blocks while holding a monitor. */
    static void inSynchronized() {
        Object lock = new Object();
        synchronized (lock) {
            awaitGate();
        }
    }

    /** Blocks inside a class initializer. */
    static final class Slow {
        static {
            awaitGate();
        }

        static void touch() { }
    }

    /** Blocks in a Java callback called by C's qsort. */
    @SuppressWarnings("restricted")
    static void inNativeCallback() throws Throwable {
        Linker c = Linker.nativeLinker();
        MethodHandle qsort = c.downcallHandle(
                c.defaultLookup().findOrThrow("qsort"),
                FunctionDescriptor.ofVoid(ValueLayout.ADDRESS,
                        ValueLayout.JAVA_LONG, ValueLayout.JAVA_LONG,
                        ValueLayout.ADDRESS));
        var intPtr = ValueLayout.ADDRESS
                .withTargetLayout(ValueLayout.JAVA_INT);
        MethodHandle compare = MethodHandles.lookup().findStatic(
                PinningCheck.class, "compare", MethodType.methodType(
                        int.class, MemorySegment.class,
                        MemorySegment.class));
        try (Arena arena = Arena.ofConfined()) {
            MemorySegment callback = c.upcallStub(compare,
                    FunctionDescriptor.of(ValueLayout.JAVA_INT,
                            intPtr, intPtr), arena);
            MemorySegment ints =
                    arena.allocateFrom(ValueLayout.JAVA_INT, 2, 1);
            qsort.invokeExact(ints, 2L, 4L, callback);
        }
    }

    static int compare(MemorySegment a, MemorySegment b) {
        awaitGate();                     // blocks under qsort's frame
        return Integer.compare(a.get(ValueLayout.JAVA_INT, 0),
                               b.get(ValueLayout.JAVA_INT, 0));
    }

    /** Blocks one virtual thread, then asks whether another can run. */
    static boolean othersRun(Runnable blocker) throws Exception {
        Thread blocked = Thread.ofVirtual().start(blocker);
        while (blocked.getState() == Thread.State.NEW
                || blocked.getState() == Thread.State.RUNNABLE) {
            Thread.onSpinWait();         // until it blocks
        }
        var ran = new CountDownLatch(1);
        Thread.ofVirtual().start(ran::countDown);
        boolean others = ran.await(1, TimeUnit.SECONDS);
        gate.countDown();                // release the blocked thread
        blocked.join();
        return others;
    }
```

```java id="one-carrier"
    static String runOnOneCarrier(String where) throws Exception {
        String java = Path.of(System.getProperty("java.home"),
                              "bin", "java").toString();
        List<String> command = List.of(java,
                "-Djdk.virtualThreadScheduler.parallelism=1",
                "-Djdk.virtualThreadScheduler.maxPoolSize=1",
                "--enable-native-access=ALL-UNNAMED",
                "-cp", System.getProperty("java.class.path"),
                PinningCheck.class.getName(), where);
        Process p = new ProcessBuilder(command)
                .redirectError(ProcessBuilder.Redirect.DISCARD)
                .start();
        String out = new String(p.getInputStream().readAllBytes());
        p.waitFor();
        return out.strip();
    }
```

</details>

```text id="one-carrier-out" output-of="onecarrier"
synchronized  -> other virtual threads still run
initializer   -> PINNED: nothing else ran for 1 s
native        -> PINNED: nothing else ran for 1 s
```

On Java 25 the monitor no longer pins: the thread blocked inside `synchronized` unmounted, and the only carrier ran the other thread. The class initializer and the native callback both pin. In those two cases the other thread did not run until the probe gave up after a second and released the blocked thread. On Java 21 the first line would report pinning as well.

![Three rows, one per blocking place, each showing what the single carrier runs over time. Row synchronized: the blocked thread B runs briefly, unmounts, and the other thread runs at once. Row class initializer: B runs, then stays mounted and holds the carrier for the full 1 s wait, and only then does the other thread run. Row native callback: the same as the class initializer.](figures/pinning.svg)

*Figure 3. One carrier, one blocked virtual thread B and one other virtual thread. Only the pinned cases keep the carrier busy for the whole wait.*

> [!WARNING]
> Keep blocking work out of `static` initializers, especially in classes that many threads touch at startup, and out of callbacks from native code. Such code does not deadlock by itself, but each blocked virtual thread holds a carrier, and with one carrier per core a few of them can stop everything.

### Finding pinning with JFR {#jfr-pinning}

Java Flight Recorder emits a `jdk.VirtualThreadPinned` event whenever a virtual thread parks while pinned for longer than a threshold, 20 ms in the default configuration. The event records the blocking operation, the reason for the pinning, the carrier and a stack trace. A recording usually starts from the command line or with `jcmd`, and the `jdk.jfr` API can also record from inside a program. The program below parks a virtual thread for at least 100 ms twice, once inside `synchronized` and once in a class initializer, and prints the events it recorded.

<details><summary>Recording pinning events from inside the program, with output</summary>

```java id="pinned-events"
        try (var recording = new Recording()) {
            recording.enable("jdk.VirtualThreadPinned")
                     .withThreshold(Duration.ofMillis(20));
            recording.start();

            var released = new CountDownLatch(1);
            Object lock = new Object();
            blockBriefly(() -> {               // parks holding a lock
                synchronized (lock) {
                    await(released);
                }
            }, released);
            blockBriefly(Config::load, opened); // parks in <clinit>

            recording.stop();
            recording.dump(file);
        }
        List<RecordedEvent> events = RecordingFile.readAllEvents(file);
        System.out.println(events.size() + " pinned event(s)");
        for (RecordedEvent e : events) {
            System.out.println(e.getEventType().getName());
            System.out.println("  operation: "
                    + e.getString("blockingOperation"));
            System.out.println("  reason:    "
                    + e.getString("pinnedReason"));
            System.out.println("  at least the threshold: "
                    + (e.getDuration().toMillis() >= 20));
        }
```

```text id="pinned-events-out" output-of="pinnedevents"
1 pinned event(s)
jdk.VirtualThreadPinned
  operation: LockSupport.park
  reason:    VM call to vf.ch42.PinnedEvents$Config.<clinit> on stack
  at least the threshold: true
```

</details>

There is one event. The thread parked inside `synchronized` was not pinned, so JFR had nothing to report. The class initializer produced an event whose reason names the class and its `<clinit>` method, the JVM's name for a static initializer. A native frame reports the reason "Native or VM frame on stack". In production, the event's stack trace points at the line to fix.

Older articles recommend the system property `jdk.tracePinnedThreads`, which printed a stack trace whenever a thread pinned. It was removed in Java 24 together with the monitor pinning it mostly reported, and setting it on Java 25 prints nothing even when a thread pins. Use the JFR event instead.

<Quiz id="q4" />

## Blocking is cheap again {#direct}

Take a small service call: find the owner of an account, then its balance, and summarize them, or explain what is missing. The service blocks for 20 ms per call, standing in for the network, and throws `IOException` when it has no record. Written for a small pool of platform threads, the summary must not block, so each call is wrapped in a `CompletableFuture` and the logic is spread over [`thenCompose`](/completablefuture-async-pipelines#compose), `thenApply` and [`exceptionally`](/completablefuture-async-pipelines#errors).

<details><summary>The blocking service and the callback chain</summary>

```java id="direct-service"
    /** A slow remote service with blocking calls. */
    static final class Bank {
        private final Map<String, String> owners =
                Map.of("A-1", "Ada", "A-2", "Grace");
        private final Map<String, BigDecimal> balances =
                Map.of("A-1", new BigDecimal("120.50"));

        String owner(String account) throws IOException {
            return lookup(owners, account);
        }

        BigDecimal balance(String account) throws IOException {
            return lookup(balances, account);
        }

        private static <V> V lookup(Map<String, V> m, String key)
                throws IOException {
            try {
                Thread.sleep(Duration.ofMillis(20));  // the network
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                throw new IOException("interrupted", e);
            }
            V v = m.get(key);
            if (v == null) {
                throw new IOException("no record for " + key);
            }
            return v;
        }
    }
```

```java id="direct-async"
    /** Asynchronous wrappers, as a callback library would offer. */
    static CompletableFuture<String> ownerAsync(String account,
                                                ExecutorService ex) {
        return CompletableFuture.supplyAsync(() -> {
            try {
                return bank.owner(account);
            } catch (IOException e) {
                throw new UncheckedIOException(e);
            }
        }, ex);
    }

    static CompletableFuture<String> summaryAsync(String account,
                                                  ExecutorService ex) {
        return ownerAsync(account, ex)
                .thenCompose(owner -> balanceAsync(account, ex)
                        .thenApply(b -> owner + " has " + b))
                .exceptionally(e -> "unavailable: " + rootMessage(e));
    }
```

</details>

On a virtual thread the same logic is plain Java:

```java id="direct"
    /** The same logic, written as if nothing were slow. */
    static String summary(String account) {
        try {
            String owner = bank.owner(account);
            BigDecimal balance = bank.balance(account);
            return owner + " has " + balance;
        } catch (IOException e) {
            return "unavailable: " + e.getMessage();
        }
    }
```

The direct version has a `try` block where the chain has `exceptionally`, and a checked `IOException` where the chain must wrap the exception in an unchecked one to pass it through the future and unwrap it again at the end. It runs from top to bottom, so there is no ordering to get wrong. Both versions give the same answers for three accounts: Ada's balance for the first, and an explanation of the missing record for the other two.

<details><summary>Running both versions side by side, with output</summary>

```java id="direct-run"
        try (var ex = Executors.newVirtualThreadPerTaskExecutor()) {
            List<CompletableFuture<String>> chained = accounts.stream()
                    .map(a -> summaryAsync(a, ex))
                    .toList();
            List<Future<String>> direct = accounts.stream()
                    .map(a -> ex.submit(() -> summary(a)))
                    .toList();
            for (int i = 0; i < accounts.size(); i++) {
                System.out.println(chained.get(i).join() + " | "
                        + direct.get(i).get());
            }
        }
```

```text id="direct-out" output-of="directstyle"
Ada has 120.50 | Ada has 120.50
unavailable: no record for A-2 | unavailable: no record for A-2
unavailable: no record for A-3 | unavailable: no record for A-3
```

</details>

The chained form still suits pipelines whose shape is the point, with fan-out, timeouts and fallbacks combined as values, and [structured concurrency](/structured-concurrency#vs-cf) offers a structured alternative. The reason most code was written in callback style, that blocking a thread is expensive, is gone. A hundred thousand virtual threads that each sleep for one second finish within a few seconds, instead of the hundred thousand seconds they would need one after another, and the next program checks it.

<details><summary>A hundred thousand blocking tasks, with output</summary>

```java id="many"
        int tasks = 100_000;
        var done = new LongAdder();
        long start = System.nanoTime();
        try (var ex = Executors.newVirtualThreadPerTaskExecutor()) {
            for (int i = 0; i < tasks; i++) {
                ex.submit(() -> {
                    Thread.sleep(Duration.ofSeconds(1));
                    done.increment();
                    return null;
                });
            }
        }
        long seconds = (System.nanoTime() - start) / 1_000_000_000;
```

```text id="many-out" output-of="manythreads"
100000 tasks finished
in under 5 s: they all waited at the same time
```

</details>

Virtual threads do not make code faster. A virtual thread runs code at the same speed as a platform thread and does not add processors. What it changes is how many tasks can be waiting at once, so it raises throughput when the work is many tasks that spend most of their time blocked, which is typical of servers. For work that keeps the processor busy, use a pool sized to the number of cores, or a [parallel stream](/parallel-streams). A million virtual threads that compute would just take turns on the same cores.

<Quiz id="q5" />

## Limiting concurrency with a semaphore {#semaphore}

A fixed thread pool did two jobs at once. It ran tasks, and it limited how many ran at the same time. Often the limit was the real purpose: a database that allows 20 connections, or a partner API that accepts 10 calls at once. With a virtual thread per task the first job remains and the second is gone, so the limit must be stated explicitly.

The tool is [`java.util.concurrent.Semaphore`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#semaphore), available since Java 5: a counter of **permits**. `acquire` takes a permit and blocks while none is left, and `release` gives it back. A **bulkhead** wraps any call in the two:

```java id="bulkhead"
/** Lets at most {@code limit} callers into a resource at once. */
public final class Bulkhead {

    private final Semaphore permits;

    public Bulkhead(int limit) {
        this.permits = new Semaphore(limit, true);    // fair: FIFO
    }

    public <T> T call(Callable<T> action) throws Exception {
        permits.acquire();               // a virtual thread just parks
        try {
            return action.call();
        } finally {
            permits.release();
        }
    }
}
```

For a virtual thread, waiting for a permit costs what any other blocking costs: a parked stack chunk. The limit applies to the scarce resource instead of to the threads, and it applies exactly where the resource is used. A task that calls two services can pass through two bulkheads with different limits, which a single pool could never express.

In the next program, 20 virtual threads share a quote service that allows 3 calls at a time. The service counts how many callers are inside at once and remembers the largest count, which never exceeds 3.

<details><summary>Twenty callers and a limit of three, with output</summary>

```java id="throttle-service"
    /** Counts how many callers are inside at once. */
    static final class RateService {
        final AtomicInteger inside = new AtomicInteger();
        final AtomicInteger mostInside = new AtomicInteger();

        String quote(int id) throws InterruptedException {
            int now = inside.incrementAndGet();
            mostInside.accumulateAndGet(now, Math::max);
            try {
                Thread.sleep(Duration.ofMillis(30));
                return "quote-" + id;
            } finally {
                inside.decrementAndGet();
            }
        }
    }
```

```java id="throttle-use"
        var service = new RateService();
        var bulkhead = new Bulkhead(3);
        try (var ex = Executors.newVirtualThreadPerTaskExecutor()) {
            List<Future<String>> quotes = IntStream.range(0, 20)
                    .mapToObj(i -> ex.submit(() ->
                            bulkhead.call(() -> service.quote(i))))
                    .toList();
            System.out.println(quotes.getFirst().get() + " ... "
                    + quotes.getLast().get());
        }
        System.out.println("never more than 3 inside: "
                + (service.mostInside.get() <= 3));
```

```text id="throttle-out" output-of="throttle"
quote-0 ... quote-19
never more than 3 inside: true
```

</details>

The semaphore is **fair** (the `true` in its constructor), so waiting callers receive permits in the order they asked. Without fairness a newly arrived caller can take a permit ahead of one that has waited longer, which is faster on average but can leave an unlucky caller waiting for a long time. The [placement of the calls](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#semaphore) matters too. `acquire` comes before the `try`, because a caller interrupted while waiting never received a permit and must not release one. `release` sits in `finally`, because a permit that is not returned when the call throws is lost for good, and after `limit` such failures nobody gets in.

## ThreadLocal with millions of threads {#threadlocal}

Virtual threads support `ThreadLocal` and `InheritableThreadLocal` exactly as platform threads do, but what a thread-local value is good for changes. With a pool, a thread lives as long as the program and runs thousands of tasks, so a `ThreadLocal` often served as a cache: one expensive object that is not thread-safe per pooled thread, reused by every task that thread runs. `DecimalFormat` and `SimpleDateFormat` are the classic examples.

With a virtual thread per task, every task has a new thread, and a new thread starts with an empty `ThreadLocal`. The cache still works, in the sense that every call gets a formatter, but it no longer caches anything. The next program formats 10,000 amounts through a `ThreadLocal<DecimalFormat>` and counts the formatters it built. A pool of 4 threads builds at most 4, and a virtual thread per task builds 10,000, one per task.

<details><summary>A thread-local cache under a pool and under virtual threads, with output</summary>

```java id="local-cache"
    static final AtomicInteger built = new AtomicInteger();

    /** DecimalFormat is not thread-safe, so each thread gets one. */
    static final ThreadLocal<DecimalFormat> FORMAT =
            ThreadLocal.withInitial(() -> {
                built.incrementAndGet();         // expensive to build
                return new DecimalFormat("#,##0.00");
            });

    static String format(double amount) {
        return FORMAT.get().format(amount);
    }

    static int formattersBuilt(ExecutorService executor, int tasks) {
        built.set(0);
        try (executor) {
            for (int i = 0; i < tasks; i++) {
                double amount = i * 1.5;
                executor.submit(() -> format(amount));
            }
        }
        return built.get();
    }

    public static void main(String[] args) {
        int pooled = formattersBuilt(
                Executors.newFixedThreadPool(4), 10_000);
        int virtual = formattersBuilt(
                Executors.newVirtualThreadPerTaskExecutor(), 10_000);
        System.out.println("pool of 4 threads, 10,000 tasks: "
                + (pooled <= 4 ? "at most 4 formatters" : pooled));
        System.out.println("virtual thread per task:         "
                + virtual + " formatters");
    }
```

```text id="local-cache-out" output-of="localcache"
pool of 4 threads, 10,000 tasks: at most 4 formatters
virtual thread per task:         10000 formatters
```

</details>

Each of those formatters became garbage as soon as its task ended. The cost grows with the number of threads instead of the number of cores, so with a million concurrent requests a million formatters are alive at once, each a few hundred bytes to a few kilobytes of heap. Nothing here is a leak, and a test with a fixed number of tasks would not reveal it; the memory is proportional to concurrency, which is now large. `InheritableThreadLocal` costs more, because every new thread copies its parent's values, so the cost is paid again at every thread creation. Three rules follow.

- Do not use `ThreadLocal` to cache objects that are expensive to build. Share one immutable, thread-safe object instead, such as a `java.time.format.DateTimeFormatter`, or create a cheap object for each use.
- Where an object that is not thread-safe must be reused, pool the object explicitly instead of the thread.
- Keep thread-local values for what they do well: context that belongs to one task, such as the current user or transaction. [Scoped values](/scoped-values#threadlocal), final in Java 25, are an immutable replacement designed for exactly this, with a lifetime bounded by a block of code.

<Quiz id="q6" />

## Thread dumps and JFR events {#observe}

A traditional thread dump (`jstack`, or `jcmd <pid> Thread.print`) lists platform threads only, and with a million virtual threads a flat list would be useless anyway. The JDK therefore has a second kind of thread dump, which groups threads by the **thread container** that started them and can be written as JSON for tools to read. A container is an executor, a structured task scope, or the root container for threads started directly. For a running process, `jcmd <pid> Thread.dump_to_file` followed by a file name writes one, and the option `-format=json` selects JSON.

The same dump is available from inside a program through the platform MXBean `HotSpotDiagnosticMXBean` in package `com.sun.management`. Its `dumpThreads` method, added in Java 21, takes an absolute path to a file that does not exist yet, and a format. The next program starts three virtual threads from an executor, waits until all three are parked on a latch, writes a JSON dump, and prints only what does not vary between runs.

<details><summary>Taking a JSON thread dump and summarizing it, with output</summary>

```java id="thread-dump"
        try (var ex = Executors.newVirtualThreadPerTaskExecutor()) {
            for (int i = 0; i < 3; i++) {
                ex.submit(() -> {
                    workers.add(Thread.currentThread());
                    release.await();             // park, and wait
                    return null;
                });
            }
            awaitParked(workers, 3);
            var bean = ManagementFactory.getPlatformMXBean(
                    HotSpotDiagnosticMXBean.class);
            bean.dumpThreads(json.toAbsolutePath().toString(),
                             ThreadDumpFormat.JSON);
            release.countDown();
        }
```

```java id="thread-dump-summary"
    /** Prints each container's name, parent and virtual threads. */
    static void summarize(String json) {
        Pattern container = Pattern.compile(
                "\"container\": \"([^\"@]+)[^\"]*\",\\s*"
                + "\"parent\": \"?([^\",]+)");
        Matcher m = container.matcher(json);
        List<Integer> starts = new ArrayList<>();
        List<String> names = new ArrayList<>();
        while (m.find()) {
            starts.add(m.start());
            names.add(m.group(1) + " (parent " + m.group(2) + ")");
        }
        starts.add(json.length());
        for (int i = 0; i < names.size(); i++) {
            String part = json.substring(starts.get(i),
                                         starts.get(i + 1));
            long virtual = count(part, "\"virtual\": true");
            if (virtual > 0) {
                System.out.println(names.get(i));
                System.out.println("  virtual threads: " + virtual
                        + ", parked in CountDownLatch.await: "
                        + count(part, "CountDownLatch.await("));
            }
        }
    }
```

```text id="thread-dump-out" output-of="threaddump"
java.util.concurrent.ThreadPerTaskExecutor (parent <root>)
  virtual threads: 3, parked in CountDownLatch.await: 3
```

</details>

The class `ThreadPerTaskExecutor` is the one behind `newVirtualThreadPerTaskExecutor`, and its parent is the root container because `main` created it. The dump lists every thread with its state, its stack and, for a parked thread, what it is parked on, so in a server it shows which requests are stuck and where. The JDK contains no JSON library, so the program reads the dump with a regular expression.

JFR records a small family of events for virtual threads. The start and end events are off in the default configuration, because a busy server would record millions of them.

| Event | Recorded when |
|---|---|
| `jdk.VirtualThreadStart`, `jdk.VirtualThreadEnd` | a virtual thread starts or ends; disabled by default |
| `jdk.VirtualThreadPinned` | it parks while pinned for longer than the threshold, 20 ms by default |
| `jdk.VirtualThreadSubmitFailed` | starting or unparking it failed, for example because the scheduler was shut down |

## Streams on virtual threads: mapConcurrent {#mapconcurrent}

`Gatherers.mapConcurrent`, final in Java 24 with the rest of the [stream gatherers](/stream-gatherers#map-concurrent), applies a blocking function to the elements of a stream on virtual threads, with a limit on how many run at once. It is a small, safe way to use virtual threads from a stream, for example to fetch a hundred URLs ten at a time. Three of its properties are worth checking.

First, it keeps encounter order. A stream of 300, 10, 200 and 5, where each element sleeps that many milliseconds, comes out in exactly that order, however long each element took. Second, with a limit of 4 it never runs more than 4 elements at once, and it does run that many: the test function waits at a `CyclicBarrier` of 4 parties, which trips only when 4 calls wait at the same time, under a timeout of 5 seconds.

Third, and less obvious, the limit also counts elements that have finished but whose results are not yet delivered. The implementation keeps up to `maxConcurrency` tasks in a queue, and when the queue is full it waits for the oldest one, because that result must be emitted next. A slow first element therefore holds back new work even when every later element has finished. The experiment uses a limit of 4 and five tasks. It makes task 0 wait until tasks 1 to 3 have started, and each task reports whether task 0 had already finished when it started.

<details><summary>Order, bound and head-of-line waiting, with output</summary>

```java id="map-concurrent"
        List<Integer> results = Stream.of(300, 10, 200, 5)
                .gather(Gatherers.mapConcurrent(4,
                        MapConcurrentDemo::sleepThenReturn))
                .toList();
        System.out.println("results: " + results);  // input order

        var inside = new AtomicInteger();
        var mostInside = new AtomicInteger();
        var barrier = new CyclicBarrier(4);   // trips when 4 arrive
        var allMet = new AtomicBoolean(true);
        long count = IntStream.range(0, 12).boxed()
                .gather(Gatherers.mapConcurrent(4, i -> {
                    mostInside.accumulateAndGet(
                            inside.incrementAndGet(), Math::max);
                    try {
                        barrier.await(5, TimeUnit.SECONDS);
                    } catch (InterruptedException
                             | BrokenBarrierException
                             | TimeoutException e) {
                        allMet.set(false);
                    }
                    inside.decrementAndGet();
                    return i;
                }))
                .count();
        System.out.println(count + " elements, 4 at a time met at the "
                + "barrier: " + allMet.get());
        System.out.println("never more than 4 at once: "
                + (mostInside.get() <= 4));

        var othersStarted = new CountDownLatch(3);
        var firstDone = new AtomicBoolean();
        IntStream.range(0, 5).boxed()
                .gather(Gatherers.mapConcurrent(4, i -> {
                    if (i == 0) {                // the slow one
                        await(othersStarted);
                        firstDone.set(true);
                        return "task 0 done";
                    }
                    boolean late = firstDone.get();
                    othersStarted.countDown();
                    return "task " + i + (late
                            ? " started after task 0 finished"
                            : " started while task 0 ran");
                }))
                .forEach(System.out::println);
```

```text id="map-concurrent-out" output-of="mapconcurrent"
results: [300, 10, 200, 5]
12 elements, 4 at a time met at the barrier: true
never more than 4 at once: true
task 0 done
task 1 started while task 0 ran
task 2 started while task 0 ran
task 3 started while task 0 ran
task 4 started after task 0 finished
```

</details>

Tasks 1 to 3 started while task 0 ran and finished at once, but task 4 started only after task 0 was done.

![Five rows for tasks 0 to 4 under mapConcurrent with a limit of 4. Task 0 has a long bar. Tasks 1 to 3 have short bars that start with it and finish early, marked as finished with their results held. A dashed vertical line marks the moment task 0 finishes, and task 4's bar starts only at that line.](figures/head-of-line.svg)

*Figure 4. Head-of-line blocking in mapConcurrent. Finished results still occupy their slots until the oldest result is delivered.*

This is **head-of-line blocking**, the price of keeping order with bounded memory. For inputs with a few very slow elements, a larger `maxConcurrency` hides it. Two more details matter. `mapConcurrent` is a sequential gatherer, so in a parallel stream it does not multiply its concurrency by the number of stream threads. And if the function throws, the exception is rethrown from the stream when its element's turn comes, and the tasks still in progress are cancelled by interrupting them.

<Quiz id="q7" />

## Platform versus virtual threads, measured {#measured}

The first program of the chapter gave a rough verdict. A JMH benchmark gives numbers: $N$ tasks that each block for 10 ms, the way a remote call would, run either on a fixed pool of 200 platform threads, a common size for a server's request pool, or with one virtual thread each, for $N$ of 1,000 and 10,000.

Little's law predicts the pool's time. With 1,000 tasks the pool needs $1000 / 200 = 5$ rounds of 10 ms, so at least 50 ms. With 10,000 tasks it needs 50 rounds, so at least 500 ms. Each measured round cost a little more than 10 ms, because waking threads and handing over work take time. The virtual threads ran every task in a single round, and ten times the tasks cost them less than two milliseconds more, the cost of creating and scheduling nine thousand more threads. At 10,000 tasks the virtual threads were about forty times faster. The gap grows with $N$, because the pool's time is proportional to $N / 200$, while the virtual threads' time stays nearly constant until the processor, instead of the waiting, becomes the limit.

> [!REALRUN] On a real machine
> The two benchmark methods; the pool is created once per trial, and each call runs one batch of $N$ tasks:
>
> ```java id="bench"
>     @Benchmark
>     public long pool200() throws Exception {
>         return sum(pool.invokeAll(work));
>     }
>
>     @Benchmark
>     public long virtual() throws Exception {
>         try (var ex = Executors.newVirtualThreadPerTaskExecutor()) {
>             return sum(ex.invokeAll(work));
>         }
>     }
> ```
>
> On an Apple M3 Pro with JDK 25, JMH (average time, three forks) measured these times per batch:
>
> | Tasks | Pool of 200 | Virtual thread each |
> |---|---|---|
> | 1,000 | 63.6 ms | 12.5 ms |
> | 10,000 | 593.3 ms | 14.3 ms |
>
> The pool's rounds cost 12.7 ms and 11.9 ms each, and the virtual threads were 5.1 and 41.6 times faster.

Nothing about this is specific to sleeping. Replace the sleep with a socket read, a JDBC query through a driver that uses `java.util.concurrent` locks, or a call with `java.net.http.HttpClient`, and the shape is the same. Replace it with computation, and the difference disappears.

<Quiz id="q8" />

## Choosing a way to run tasks {#choosing}

| When the tasks | Use |
|---|---|
| mostly wait (I/O, remote calls, locks) | a virtual thread per task |
| must not overwhelm a resource | a virtual thread per task, and a `Semaphore` around the resource |
| mostly compute | a pool sized to the cores, or a parallel stream |
| are a stream of blocking lookups | `Gatherers.mapConcurrent` |
| form a pipeline of asynchronous stages | `CompletableFuture`, or structured concurrency |
| block in native code or class initializers | platform threads, or move the blocking out |

A last exercise. The account summary of the [direct-style section](#direct) fetches the owner and then the balance, one after the other, so it pays for two round trips. Rewrite it so that both calls run at the same time, still in direct style, and make sure the caller sees the service's own `IOException` instead of a wrapper.

> [!SOLUTION] Show solution
>
> 1. Open a virtual-thread-per-task executor in try-with-resources and submit both calls, `bank.owner(account)` and `bank.balance(account)`, as two tasks. Both threads now wait on the network at the same time.
> 2. Call `get` on each future. When a task threw, `get` throws `ExecutionException`, whose cause is the service's exception.
> 3. Catch `ExecutionException` and rethrow the cause when it is an `IOException`, so the caller's `catch (IOException e)` stays as it was. `get` can also throw `InterruptedException`; restore the flag with `Thread.currentThread().interrupt()` and throw an `IOException`, as `lookup` does, so the request is reported as unavailable.
> 4. One loose end remains. If the owner lookup fails, nothing cancels the balance call. It runs to the end, and the executor's `close` at the end of the try-with-resources block waits for it, so the caller sees the failure only after the slower call has finished. [Structured concurrency](/structured-concurrency#cancellation) treats such a group of subtasks as one unit, in which the failure of one subtask cancels its siblings.
