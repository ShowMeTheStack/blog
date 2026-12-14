---
title: "Java Threads: Creation, Races, synchronized, wait/notify and the Java Memory Model"
slug: "introduction-to-multithreading-in-java"
date: "2025-01-19T02:44:03.593Z"
updated: "2026-12-14"
description: "How to create, start and join Java threads, why unsynchronized updates get lost, how synchronized, wait and notify work, the six thread states, the happens-before rules of the Java Memory Model, volatile, interruption and daemon threads."
tags: [java, multithreading, threads, synchronized, wait-notify, java-memory-model, volatile]
series: "Java"
series_order: 28
teaches: [java-thread-creation, runnable-vs-thread, lambda-runnable, join, intrinsic-locks, object-vs-class-locks, wait-notify, java-memory-model-happens-before, volatile-in-java, thread-interruption]
mentions: [thread-vs-process, kernel-level-threads, race-condition, monitor, condition-variable, producer-consumer, reentrant-mutex, fences-and-acquire-release, anonymous-classes, lambda-expressions, virtual-threads]
prerequisites: [introduction-to-functional-programming-in-java, packages-nested-classes-and-access-control-in-java, java-exception-handling, collections-in-java]
merged_from: [introduction-to-multithreading-in-java]
---

A thread is one path of execution inside a process: it has its own program counter, registers and stack, and it shares the heap and everything else in the process with the other threads. The [chapter on threads](/threads) explains how the operating system schedules them. The threads in this chapter are platform threads: in the standard JVM, each one you create with `new Thread(...)` or `Thread.ofPlatform()` is backed by one [kernel thread](/threads#kernel-level-threads), and the operating system decides which threads run on which cores. Java 21 added a second kind, virtual threads, many of which share a few kernel threads; they have a [chapter of their own](/java-virtual-threads).

Threads let a program stay responsive while slow work runs in the background, and let one computation use every core of the machine. Every Java program already runs several threads: your code starts on the `main` thread, and the JVM runs its own threads beside it for garbage collection and compilation. The price of sharing memory is that threads must coordinate whenever they touch the same data. This chapter shows how to start threads of your own, why two threads that update the same variable can lose updates, how `synchronized`, `wait` and `notify` fix that and let threads wait for each other, and which rules (the Java Memory Model) decide what one thread can see of another thread's writes. The examples use lambdas from the [chapter on functional programming](/introduction-to-functional-programming-in-java) and a queue from the [collections chapter](/collections-in-java#queues).

## Creating and starting threads {#creating}

A `Thread` object stands for a thread, and the code the thread runs is the `run()` method of a `Runnable`. `Runnable` is an interface with that one method and no parameters or result. There are four common ways to put the two together, and the program below uses all four to add up the numbers from 1 to 1,000,000,000. Each thread sums one quarter of the range, 250,000,000 numbers, into its own slot of an array, and `main` adds the four partial sums at the end.

```java title="SumFour.java"
public class SumFour {
    static final long N = 1_000_000_000L, QUARTER = N / 4;
    static final long[] partial = new long[4];   // one slot per thread

    static void sumPart(int part) {
        long sum = 0;
        for (long i = part * QUARTER + 1; i <= (part + 1) * QUARTER; i++) sum += i;
        partial[part] = sum;
    }

    static class PartZero extends Thread {       // way 1
        @Override public void run() { sumPart(0); }
    }

    static class PartOne implements Runnable {   // way 2
        @Override public void run() { sumPart(1); }
    }

    public static void main(String[] args) throws InterruptedException {
        Thread[] threads = { new PartZero(), new Thread(new PartOne()),
            new Thread(() -> sumPart(2)),               // way 3
            Thread.ofPlatform().name("part-3").unstarted(() -> sumPart(3)) }; // way 4
        for (Thread t : threads) t.start();
        for (Thread t : threads) t.join();
        long total = partial[0] + partial[1] + partial[2] + partial[3];
        System.out.println("threads: " + total);
        System.out.println("formula: " + N * (N + 1) / 2);
    }
}
```

```text output-of="SumFour.java"
threads: 500000000500000000
formula: 500000000500000000
```

The four threads agree with the formula $n(n+1)/2$, which gives 500,000,000,500,000,000 for $n = 10^9$. The four ways differ in where the code lives.

1. **Subclass `Thread`** and override `run()`. This is the oldest form. It ties the task to the thread mechanism, and since Java has single inheritance, the class cannot extend anything else.
2. **Implement `Runnable`** and pass the object to the `Thread` constructor. The task is now a separate object that knows nothing about threads, so it can extend another class, and the same task can later be handed to a thread pool (the [next chapter](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#executors)). This is the usual choice when the task is a class of its own.
3. **Pass a lambda.** `Runnable` has one abstract method, so it is a functional interface, and a lambda can stand for it (Java 8). Older code uses an [anonymous class](/packages-nested-classes-and-access-control-in-java#local-anonymous) for the same thing; the lambda is shorter and does the same job.
4. **Use the builder** returned by `Thread.ofPlatform()` (Java 21), which builds the platform threads described at the start of the chapter. It sets the name, daemon status and other properties in one expression, and ends with `unstarted(task)`, which returns a new thread, or `start(task)`, which also starts it.

Each thread writes only its own array slot, and `main` reads the slots only after `join()` has returned for every thread. That order matters: the section on the [memory model](#happens-before) explains why `join()` guarantees that `main` sees the values the threads wrote.

## start, run and join {#start-join}

Creating a `Thread` object does not create an operating-system thread. `start()` does that: it asks the JVM to create the new thread, and the new thread then calls `run()`. Calling `run()` yourself is an ordinary method call, so the code runs on the calling thread, and nothing happens in parallel. A thread can be started only once; a second `start()` throws `IllegalThreadStateException`, even after the thread has finished. The short program below shows both.

<details><summary>Full program</summary>

```java title="StartVsRun.java"
public class StartVsRun {
    public static void main(String[] args) throws InterruptedException {
        Runnable job = () -> System.out.println("job runs on " + Thread.currentThread().getName());
        Thread worker = new Thread(job, "worker");

        worker.run();                    // an ordinary call: runs on main
        worker.start();                  // a new thread calls run()
        worker.join();

        try {
            worker.start();              // a thread can be started only once
        } catch (IllegalThreadStateException e) {
            System.out.println("second start(): " + e.getClass().getSimpleName());
        }
    }
}
```

```text output-of="StartVsRun.java"
job runs on main
job runs on worker
second start(): IllegalThreadStateException
```

</details>

`t.join()` makes the calling thread wait until `t` has terminated. `join(millis)` waits at most that long and then returns whether or not `t` has finished, so the caller checks `t.isAlive()` afterwards. Both throw the checked `InterruptedException` if the waiting thread is interrupted, which is why `main` in SumFour declares `throws InterruptedException`.

Once several threads run, the order in which their statements execute is not fixed. The JVM leaves scheduling to the operating system, which preempts threads at any point. Thread priorities (`setPriority`, from `Thread.MIN_PRIORITY` = 1 through the default `NORM_PRIORITY` = 5 to `MAX_PRIORITY` = 10) are hints that the scheduler may ignore, so a correct program must not depend on them. If you need an order, you have to create it with `join` or with the tools in the rest of this chapter.

<Quiz id="q1" />

## Lost updates {#race}

When two threads update the same variable without coordination, the result depends on timing. This is a [race condition](/synchronization), and `count++` is the classic case. It looks like one operation, but it is three: read `count` into a register, add one to the register, and write the register back. The table shows two threads, T1 and T2, each incrementing a counter that starts at 10. The T1 and T2 columns show what each thread does with its own register, and the last column shows the counter in memory.

| Step | T1 | T2 | counter |
|---|---|---|---|
| 1 | reads 10 | | 10 |
| 2 | | reads 10 | 10 |
| 3 | adds 1, holds 11 | | 10 |
| 4 | | adds 1, holds 11 | 10 |
| 5 | writes 11 | | 11 |
| 6 | | writes 11 | 11 |

Two increments ran, so the counter should be 12, but it is 11: T2's write replaced T1's. On a machine with a single core, this interleaving needs the operating system to switch threads between a read and the matching write. On a multicore machine no switch is needed at all. T1 and T2 run at the same moment on two cores, and both can read 10 before either writes. The JIT compiler makes it worse, because it may keep the counter in a register for many iterations and write it back much later.

The program below runs this experiment with two threads that each increment a shared `static int` 1,000,000 times. It then repeats the experiment with three kinds of locking, which the next two sections explain. Each line reports whether all 2,000,000 updates arrived.

```java title="Counters.java"
public class Counters {
    static final int TIMES = 1_000_000;
    static int plain, ownLock, sharedLock, classLock;

    synchronized void addOwn() { ownLock++; }              // locks this object
    synchronized void addShared() { sharedLock++; }        // locks this object
    static synchronized void addClass() { classLock++; }   // locks Counters.class

    static void twoThreads(Runnable job) throws InterruptedException {
        Thread a = new Thread(job), b = new Thread(job);
        a.start(); b.start(); a.join(); b.join();
    }

    static String verdict(int n) { return n == 2 * TIMES ? n + ", none lost" : "updates lost"; }

    public static void main(String[] args) throws InterruptedException {
        twoThreads(() -> { for (int i = 0; i < TIMES; i++) plain++; });
        System.out.println("no lock:           " + verdict(plain));
        twoThreads(() -> { Counters mine = new Counters();      // each thread: its own object
                           for (int i = 0; i < TIMES; i++) mine.addOwn(); });
        System.out.println("own object each:   " + verdict(ownLock));
        Counters shared = new Counters();
        twoThreads(() -> { for (int i = 0; i < TIMES; i++) shared.addShared(); });
        System.out.println("one shared object: " + verdict(sharedLock));
        twoThreads(() -> { for (int i = 0; i < TIMES; i++) addClass(); });
        System.out.println("class lock:        " + verdict(classLock));
    }
}
```

```text output-of="Counters.java"
no lock:           updates lost
own object each:   updates lost
one shared object: 2000000, none lost
class lock:        2000000, none lost
```

The program prints a verdict instead of the count, because the count changes from run to run. On a multicore machine the total without a lock usually ends well below 2,000,000, and a run that loses nothing is possible but rare. A race that shows up only now and then is still a bug, and it tends to appear under load in production rather than on the developer's laptop.

## synchronized and intrinsic locks {#synchronized}

Every Java object carries a lock, called its **intrinsic lock** or **monitor lock**. A `synchronized` block names the object whose lock it takes, as in `synchronized (shelf) { ... }`. A thread that reaches the block acquires the lock, runs the body and releases the lock when it leaves, whether it leaves normally or by an exception. A thread that arrives while another thread holds the lock waits in the BLOCKED state until the lock is free. A `synchronized` instance method is shorthand for a method whose whole body is `synchronized (this) { ... }`, and a `static synchronized` method locks the `Class` object of its class, so `addClass()` in Counters behaves like a body wrapped in `synchronized (Counters.class)`.

Three rules decide whether locking works.

- **One lock per piece of shared data, used everywhere.** A lock excludes only threads that ask for the same lock. Every read and every write of a shared variable must hold its lock. A getter that reads a counter without `synchronized` can return a stale value even if every increment is synchronized, because without the lock nothing orders its read after the writes (the [memory model section](#happens-before) makes this precise).
- **Compound actions need one critical section.** Suppose a library has one copy left and two clerks run `if (available > 0) available--;` at the same time. If the test and the decrement are each made thread-safe on their own, both clerks can still pass the test before either decrements, and the library lends a copy it does not have. The test and the update must sit inside one `synchronized` block on the same lock.
- **Intrinsic locks are reentrant.** A thread that already holds a lock can acquire it again, for example when one synchronized method calls another synchronized method on the same object. The JVM counts the acquisitions and frees the lock when the count returns to zero. Without reentrancy, a thread would block on a lock it holds itself. The [chapter on mutexes](/mutexes) covers reentrant locks in general.

A synchronized method holds the lock for its whole body; a synchronized block can hold it for only the lines that touch shared data. Shorter critical sections mean less waiting, so the usual advice is to keep slow work, such as I/O, outside them.

> [!DEEPER] Going deeper
> Many classes lock on a private object, created with `new Object()` and kept in a `private final` field, instead of on `this`. Code outside the class can then not take the same lock by accident or on purpose, so it cannot hold up the class or join its locking in ways the class does not expect. Do not lock on a string literal or a small boxed `Integer`: string literals are interned and `Integer.valueOf` caches small values, so unrelated code in the same JVM may be locking on the very same object. Locking also has a cost even without contention, and the JVM reduces it with lock elision (a lock on an object that never escapes the thread is removed) and lock coarsening (adjacent synchronized regions on the same lock are merged).

## Object locks and class locks {#object-class-locks}

The three locked lines of Counters differ only in which lock each thread takes. Figure 1 shows the locks involved.

![On the left, five pieces of code; on the right, the three locks they take. a.addShared() and synchronized (a) both take the lock of object a. b.addOwn() takes the lock of object b. Counters.addClass() and synchronized (Counters.class) both take the lock of the Counters class object.](figures/locks.svg)

*Figure 1. Each synchronized method or block takes the lock of one object. Instance methods take the lock of the object they are called on; static methods take the lock of the class object.*

- **Own object each.** Each thread creates its own Counters object and calls `addOwn()` on it, so each thread takes a different lock. The two locks never exclude each other, and both threads update the same `static` field, so updates are lost exactly as with no lock at all.
- **One shared object.** Both threads call `addShared()` on the same object, so they need the same lock, and only one of them can be inside the method at a time. All 2,000,000 updates arrive.
- **Class lock.** `addClass()` is `static synchronized`, so both threads need the lock of `Counters.class`, and there is only one such object per class. All updates arrive.

The first case is a classic interview question: a `synchronized` instance method does not protect a `static` field, because each instance has its own lock. By the same rule, a `static synchronized` method and a `synchronized` instance method of the same class can run at the same time, since one holds the class lock and the other an instance lock. Instance locks are the right tool for instance fields: if each Counters object had its own counter field, one thread per object could update it with no interference, and two threads on one object would exclude each other.

<Quiz id="q2" />

## Waiting for a condition: wait, notify and notifyAll {#wait-notify}

Locks stop threads from getting in each other's way, but threads also have to wait for each other. A library clerk puts returned books on a small shelf, and a shelver takes them off and puts them away. When the shelf is full the clerk must wait, and when it is empty the shelver must wait. Checking the shelf in a loop wastes a core, and checking every few milliseconds with `sleep` reacts late. This is the [bounded-buffer problem](/bounded-buffer-problem), and the tool for it is a [monitor](/monitors) with condition variables. In Java every object is a monitor with one built-in wait set, used through three methods of `Object`.

- `wait()` may be called only by a thread that holds the object's lock. It releases the lock and suspends the thread in the object's wait set, as one atomic step, so no notification can slip in between. Before `wait()` returns, the thread must get the lock back.
- `notify()` moves one thread, chosen arbitrarily, from the wait set to the group of threads competing for the lock. The caller keeps the lock until it leaves its synchronized code, so the woken thread cannot run until then.
- `notifyAll()` moves every waiting thread. They then take the lock one at a time.

Calling any of the three without holding the object's lock throws `IllegalMonitorStateException`. Figure 2 shows the parts of a monitor and how threads move between them.

![A monitor drawn as three areas. The entry set holds threads B and C, which want the lock. The owner area holds thread A, which holds the lock. The wait set holds thread D, which called wait. Arrows: from the entry set to the owner, labelled acquire; from the owner to the wait set, labelled wait releases the lock; from the wait set back to the entry set, labelled notify, notifyAll, timeout, interrupt; and from the owner out of the monitor, labelled leave synchronized.](figures/monitor.svg)

*Figure 2. A Java monitor. A notified thread does not run at once; it goes back to compete for the lock.*

The shelf below keeps its books in an `ArrayDeque` and holds at most two of them. The clerk puts books 101 to 106 on it, and the shelver takes six books off. Both methods are `synchronized`, so both use the shelf's own lock and its one wait set.

```java id="shelf-core"
    synchronized void put(int book) throws InterruptedException {
        while (books.size() == capacity) {
            wait();                          // full: release the lock and sleep
        }
        books.add(book);
        notifyAll();                         // the shelf is not empty any more
    }

    synchronized int take() throws InterruptedException {
        while (books.isEmpty()) {
            wait();                          // empty: release the lock and sleep
        }
        int book = books.remove();
        notifyAll();                         // the shelf is not full any more
        return book;
    }
```

<details><summary>Full program</summary>

```java title="ReturnShelf.java"
import java.util.ArrayDeque;
import java.util.Queue;

public class ReturnShelf {
    private final Queue<Integer> books = new ArrayDeque<>();
    private final int capacity;

    ReturnShelf(int capacity) {
        this.capacity = capacity;
    }

    synchronized void put(int book) throws InterruptedException {
        while (books.size() == capacity) {
            wait();                          // full: release the lock and sleep
        }
        books.add(book);
        notifyAll();                         // the shelf is not empty any more
    }

    synchronized int take() throws InterruptedException {
        while (books.isEmpty()) {
            wait();                          // empty: release the lock and sleep
        }
        int book = books.remove();
        notifyAll();                         // the shelf is not full any more
        return book;
    }

    public static void main(String[] args) throws InterruptedException {
        ReturnShelf shelf = new ReturnShelf(2);
        StringBuilder shelved = new StringBuilder();
        Thread clerk = new Thread(() -> {
            try {
                for (int book = 101; book <= 106; book++) shelf.put(book);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        });
        Thread shelver = new Thread(() -> {
            try {
                for (int i = 0; i < 6; i++) shelved.append(shelf.take()).append(' ');
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        });
        clerk.start();
        shelver.start();
        clerk.join();
        shelver.join();
        System.out.println("shelved in order: " + shelved.toString().strip());
    }
}
```

</details>

```text output-of="ReturnShelf.java"
shelved in order: 101 102 103 104 105 106
```

The books come off in the order they went on, whatever the timing, because the queue is first in, first out and both methods hold the shelf's lock while they touch it. How often each thread had to wait does change from run to run, which is why the program prints only the order.

**Always wait in a `while` loop.** When `wait()` returns, the condition the thread waited for may be false again, for three reasons:

- The specification allows **spurious wakeups**: `wait()` may return although nobody called `notify`.
- Between the `notify` and the moment the woken thread gets the lock back, **another thread may get there first**. A second shelver could take the book that was announced.
- With one wait set per object, clerks waiting for "not full" and shelvers waiting for "not empty" wait in the same place, so `notifyAll()` also wakes threads whose condition has not changed.

The `while` loop checks the condition again after every wakeup and goes back to waiting if it is still false. An `if` would carry on and add a book to a full shelf.

**notify or notifyAll.** `notify()` wakes an arbitrary waiter, which need not be the one that can make progress. Take a shelf of capacity one with one clerk and two shelvers, S1 and S2, using `notify()` in both methods:

1. The shelf is empty, so S1 and S2 call `take()` and wait.
2. The clerk puts a book and its `notify()` wakes S1. The clerk tries to put a second book, finds the shelf full and waits. S2 and the clerk are now in the wait set.
3. S1 takes the book and calls `notify()`, which may wake S2 instead of the clerk. S1 loops, finds the shelf empty and waits.
4. S2 wakes, finds the shelf empty and waits.

All three threads now wait, and no thread is left to notify anyone. With `notifyAll()` the clerk would have woken in step 3. Use `notify()` only when every waiting thread waits for the same condition and any one of them can use the notification; otherwise use `notifyAll()`. The next chapter's [`Condition` objects](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#conditions) give one lock several wait sets, so a clerk can wake only shelvers. Java's notify keeps the lock with the notifier, which the [monitors chapter](/monitors#signal-semantics) calls signal-and-continue semantics.

The interview question "what is the difference between `wait` and `sleep`?" comes down to the lock:

| | `wait()` | `Thread.sleep(ms)` |
|---|---|---|
| Belongs to | `Object`, called on the lock object | `Thread`, a static method |
| Needs the lock | yes, or `IllegalMonitorStateException` | no |
| While suspended | releases that object's lock | keeps every lock it holds |
| Ends when | notified, interrupted, or its timeout passes | the time passes, or interrupted |

<Quiz id="q3" />

## Thread states {#thread-states}

`t.getState()` returns one of six values of the enum `Thread.State`, and thread dumps from tools such as `jstack` show the same names. Figure 3 shows how a thread moves between them.

![State diagram. NEW goes to RUNNABLE on start. RUNNABLE goes to TERMINATED when run ends. RUNNABLE goes to BLOCKED when the lock is busy and back when it gets the lock. RUNNABLE goes to WAITING on wait or join and to TIMED_WAITING on sleep or a timed wait; both come back to RUNNABLE when they wake. A thread woken from wait goes from WAITING or TIMED_WAITING to BLOCKED, because it must reacquire the lock.](figures/states.svg)

*Figure 3. The six states of Thread.State. A thread that wakes up from wait() passes through BLOCKED on its way back to RUNNABLE.*

- **NEW**: created; `start()` has not been called yet.
- **RUNNABLE**: running on a core or ready to run. The JVM does not separate the two. A thread stuck in a blocking read from a socket or a file is also RUNNABLE, since it waits inside the operating system and the JVM does not see the wait.
- **BLOCKED**: waiting to acquire an intrinsic lock, either to enter synchronized code or to get the lock back after `wait()`.
- **WAITING**: waiting with no time limit, in `wait()`, `join()` or `LockSupport.park()`.
- **TIMED_WAITING**: the same with a time limit: `sleep(ms)`, `wait(ms)`, `join(ms)`.
- **TERMINATED**: `run()` has returned or thrown.

The program below drives one thread, `reader`, through every state except RUNNABLE, which it passes through too briefly to catch reliably. The reader's body, `readerBody`, takes the lock and calls `lock.wait()`. Once notified, it calls `Thread.sleep(10_000)` while still holding the lock, and if it is interrupted, it restores its interrupt flag and prints it. The helper `show` polls `getState()` until the thread reaches the expected state and then prints a line, so the output is the same on every run.

```java id="states-main"
    public static void main(String[] args) throws InterruptedException {
        Thread reader = new Thread(ThreadStates::readerBody);
        show(reader, Thread.State.NEW, "created, start() not called yet");
        synchronized (lock) {
            reader.start();
            show(reader, Thread.State.BLOCKED, "wants the lock that main holds");
        }
        show(reader, Thread.State.WAITING, "inside lock.wait()");
        synchronized (lock) {
            lock.notify();
            show(reader, Thread.State.BLOCKED, "notified, but main still holds the lock");
        }
        show(reader, Thread.State.TIMED_WAITING, "inside Thread.sleep(10_000)");
        reader.interrupt();
        reader.join();
        show(reader, Thread.State.TERMINATED, "run() has returned");
    }
```

<details><summary>Full program</summary>

```java title="ThreadStates.java"
public class ThreadStates {
    static final Object lock = new Object();

    static void show(Thread t, Thread.State expected, String why) {
        while (t.getState() != expected) Thread.onSpinWait();   // poll until it gets there
        System.out.printf("%-13s  %s%n", expected, why);
    }

    static void readerBody() {
        synchronized (lock) {
            try {
                lock.wait();                         // releases the lock while waiting
                Thread.sleep(10_000);                // keeps the lock while sleeping
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();  // restore the flag
                System.out.println("reader: interrupted, flag set again = "
                        + Thread.currentThread().isInterrupted());
            }
        }
    }

    public static void main(String[] args) throws InterruptedException {
        Thread reader = new Thread(ThreadStates::readerBody);
        show(reader, Thread.State.NEW, "created, start() not called yet");
        synchronized (lock) {
            reader.start();
            show(reader, Thread.State.BLOCKED, "wants the lock that main holds");
        }
        show(reader, Thread.State.WAITING, "inside lock.wait()");
        synchronized (lock) {
            lock.notify();
            show(reader, Thread.State.BLOCKED, "notified, but main still holds the lock");
        }
        show(reader, Thread.State.TIMED_WAITING, "inside Thread.sleep(10_000)");
        reader.interrupt();
        reader.join();
        show(reader, Thread.State.TERMINATED, "run() has returned");
    }
}
```

</details>

```text output-of="ThreadStates.java"
NEW            created, start() not called yet
BLOCKED        wants the lock that main holds
WAITING        inside lock.wait()
BLOCKED        notified, but main still holds the lock
TIMED_WAITING  inside Thread.sleep(10_000)
reader: interrupted, flag set again = true
TERMINATED     run() has returned
```

The fourth line is the one people get wrong. A notified thread does not go straight from WAITING to RUNNABLE: it needs the lock back first, and main still holds it, so the reader is BLOCKED until main leaves its synchronized block. The fifth line shows the difference from `wait()`: the reader sleeps while holding the lock, so any other thread that wanted the lock would be BLOCKED for the whole ten seconds.

<Quiz id="q4" />

## Visibility and reordering {#visibility}

Locks also decide what one thread can see of another thread's writes. Each core has its own caches, which the hardware keeps coherent, but in front of them sits a store buffer that holds a core's writes before they reach the cache; the JIT compiler keeps variables in registers; and both the compiler and the processor reorder memory operations that look independent within one thread. The [chapter on synchronization](/synchronization#store-buffer) shows the store buffer at work. Within one thread none of this is visible, since the thread always sees its own writes in order. Between threads, without synchronization, Java does not promise that a write is ever seen by another thread, or that two writes are seen in the order they were made.

The classic demonstration is a stop flag. A worker spins in `while (!stop) { }` and `main` sets `stop = true` a second later. Nothing in the loop body writes `stop`, and no synchronization connects the threads, so the JIT compiler may read the field once and turn the loop into `if (!stop) while (true) { }`. The program below tries this with a plain `boolean` and with a `volatile boolean`. It makes each worker a daemon thread (see [daemon threads](#daemon)), so that a worker that never stops cannot keep the JVM running.

<details><summary>Full program</summary>

```java title="StopFlag.java"
public class StopFlag {
    static boolean plainStop;
    static volatile boolean volatileStop;

    static boolean stops(Runnable spin, Runnable requestStop) throws InterruptedException {
        Thread worker = new Thread(spin);
        worker.setDaemon(true);          // a daemon thread does not keep the JVM alive
        worker.start();
        Thread.sleep(1000);              // let the loop run for a second
        requestStop.run();
        worker.join(2000);               // wait at most two seconds for it to end
        return !worker.isAlive();
    }

    public static void main(String[] args) throws InterruptedException {
        boolean plain = stops(() -> { while (!plainStop) { } }, () -> plainStop = true);
        System.out.println("plain flag:    worker stopped = " + plain);
        boolean marked = stops(() -> { while (!volatileStop) { } }, () -> volatileStop = true);
        System.out.println("volatile flag: worker stopped = " + marked);
    }
}
```

</details>

> [!REALRUN] On a real machine
> On an x86-64 Linux machine with many cores and JDK 25, StopFlag printed:
>
> ```text output-of="StopFlag.java"
> plain flag:    worker stopped = false
> volatile flag: worker stopped = true
> ```
>
> The worker with the plain flag was still spinning two seconds after `main` had set the flag, and it would have spun forever if it had not been a daemon. The Java language allows both outcomes for the plain flag, so another JVM or another run may stop it; the `volatile` flag is guaranteed to stop the worker.

Reordering is just as surprising. Let `x` and `y` start at 0, let one thread run `x = 1; r1 = y;` and another run `y = 1; r2 = x;`. Every interleaving of the four statements ends with at least one of `r1` and `r2` equal to 1, yet real hardware also produces $r_1 = r_2 = 0$, because each write can wait in its core's store buffer while the read that follows it goes ahead. The [litmus test in the synchronization chapter](/synchronization#litmus-test) runs exactly this experiment.

## The Java Memory Model and happens-before {#happens-before}

The Java Memory Model, the part of the language specification that was rewritten for Java 5, does not describe caches or store buffers. It defines a relation between actions called **happens-before**: if action A happens-before action B, then B sees the effects of A and of everything that happened-before A. These are the edges you will use:

- **Program order.** Each action in a thread happens-before every later action in the same thread.
- **Monitor lock.** Releasing a lock happens-before every later acquisition of the same lock.
- **Volatile variable.** A write to a volatile field happens-before every later read of that field that sees the write.
- **Thread start.** `t.start()` happens-before every action of `t`.
- **Thread termination.** Every action of `t` happens-before another thread returns from `t.join()` (or sees `t.isAlive()` return false).
- **Interruption.** `t.interrupt()` happens-before `t` notices the interrupt, through an `InterruptedException`, `isInterrupted` or `interrupted`.
- **Transitivity.** If A happens-before B and B happens-before C, then A happens-before C.

Figure 4 shows three of these edges joining two threads.

![Two timelines, main on the left and worker t on the right. main calls t.start(), and a start edge goes to the worker's first action, run() begins. The worker computes result = work() and then writes the volatile flag ready = true; a volatile edge goes from that write to main's read of ready, which sees true. main then uses result. The worker's run() ends, and a join edge goes to main's t.join() returns.](figures/happens-before.svg)

*Figure 4. Happens-before edges between two threads. Combined with program order, they guarantee that main sees result.*

Two accesses to the same variable form a **data race** when at least one is a write and neither happens-before the other. The memory model's central promise is that a program without data races behaves as if the threads' actions were interleaved one at a time in some order, so the reasoning with tables like the one in the section on [lost updates](#race) is valid. Once a program has a data race, it can see stale values and reordered writes.

The edges explain the earlier programs. In SumFour, each thread's write to `partial[i]` comes before the end of its `run()`, and `main` reads the slot after `join()`, so the termination edge orders the write before the read. In Counters, the locked versions are correct for two reasons: the lock lets one thread in at a time, and each release happens-before the next acquisition, so every thread sees the latest count. A getter without the lock has no edge to the writers, which is why it can return a stale value.

<Quiz id="q5" />

## volatile {#volatile}

Marking a field `volatile` gives every read and write of it the volatile edge. A thread that reads a volatile field sees the latest write to it, and it also sees every write the writing thread made before that volatile write. That second part makes the publish pattern work: a worker fills in a result in plain fields and then sets `volatile boolean ready = true`; another thread that reads `ready` as true is guaranteed to see the complete result, as in Figure 4. Reads and writes of `volatile long` and `volatile double` are also atomic, which plain 64-bit fields do not promise.

`volatile` does not make compound actions atomic. `count++` on a volatile field is still a volatile read followed by a volatile write, and another thread can write in between, so updates are lost just as before. The short program below shows it.

<details><summary>Full program</summary>

```java title="VolatileCount.java"
public class VolatileCount {
    static volatile int count;                  // every read and write goes to shared memory

    public static void main(String[] args) throws InterruptedException {
        Runnable job = () -> {
            for (int i = 0; i < 1_000_000; i++) count++;   // still read, add, write
        };
        Thread a = new Thread(job), b = new Thread(job);
        a.start(); b.start(); a.join(); b.join();
        System.out.println(count == 2_000_000 ? "no updates lost" : "updates lost");
    }
}
```

```text output-of="VolatileCount.java"
updates lost
```

</details>

Use `volatile` for a flag or a reference that one thread writes and others read, where each write stands alone. For a counter, use `synchronized` or an atomic class such as `AtomicInteger`, which the [next chapter](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#atomics) covers.

> [!DEEPER] Going deeper
> Double-checked locking is the classic case where `volatile` is required. A lazily created singleton checks `if (instance == null)` without the lock, then takes the lock and checks again before calling the constructor. Without `volatile` on `instance`, the write of the reference can become visible before the writes the constructor made, so another thread can see a non-null reference to an object whose fields still hold default values. With `volatile`, the reference is published by a volatile write, and the reader's volatile read sees the finished object. A simpler lazy singleton keeps the instance in a static field of a nested holder class: the JVM runs a class's static initializer [exactly once, under its own lock](/inside-the-jvm-memory-class-loading-and-gc#class-loading), before any thread can use the class, so no explicit locking is needed. Fields declared `final` get a separate guarantee: once a constructor finishes without letting `this` escape, every thread that sees the object sees the final fields as the constructor set them, even without synchronization (the basis of the [immutable objects](/immutability-in-java) idea). Under the hood, the JVM implements volatile and lock semantics with the processor's acquire and release orderings and memory fences, which the [chapter on cache coherence](/a-primer-on-cache-coherence-protocols) explains.

<Quiz id="q6" />

## Stopping a thread: interruption {#interruption}

Java has no safe way to kill a thread from outside. The old `Thread.stop` could leave objects half-updated in the middle of a synchronized method, and in current JDKs it only throws `UnsupportedOperationException`. Stopping is cooperative instead: one thread asks, and the target thread checks and ends itself.

The standard request is **interruption**. `t.interrupt()` sets the target's interrupt flag. What happens next depends on what the target is doing.

- If it is blocked in `sleep`, `wait` or `join` (and in most blocking methods of `java.util.concurrent`), that method wakes up, clears the flag and throws `InterruptedException`.
- If it is running ordinary code, nothing happens until the code checks the flag, usually as the loop condition `!Thread.currentThread().isInterrupted()`, or until it next calls `sleep`, `wait` or `join`, which then throws `InterruptedException` at once without blocking. The static method `Thread.interrupted()` checks and clears the flag in one step.

Because the exception clears the flag, code that catches `InterruptedException` and cannot pass it on to its caller (a `run()` method cannot throw a checked exception) should restore the flag with `Thread.currentThread().interrupt()`. Code further up the call stack, or the loop condition, then still sees the request. An empty catch block swallows the request, and the thread carries on as if nothing had happened. The reader in ThreadStates follows this rule, and its output shows the flag set again after the catch.

A `volatile boolean` stop flag, as in StopFlag, also works, but only while the thread runs ordinary code. A thread asleep or waiting does not look at the flag until it wakes up, while an interrupt wakes it at once.

<Quiz id="q7" />

## Daemon threads {#daemon}

The JVM exits when every thread that is not a **daemon thread** has ended, or when some thread calls `System.exit`. A daemon thread is a background helper that should not keep the program alive; the JDK's own helper threads, such as the Reference Handler, are daemons. Call `setDaemon(true)` before `start()`, or use `Thread.ofPlatform().daemon()`; calling `setDaemon` on a thread that is alive (started and not yet terminated) throws `IllegalThreadStateException`. A new thread inherits daemon status from the thread that creates it, so threads created by `main` are not daemons unless you say so.

When the JVM exits, daemon threads are abandoned wherever they are, and their `finally` blocks do not run. StopFlag relies on this to exit while the plain-flag worker is still spinning. For the same reason, a daemon thread should not do work that must be completed, such as writing a file.

## Where synchronized runs out {#limits}

Intrinsic locks and `wait`/`notify` are enough for every problem in this chapter, but they have limits. A thread cannot give up waiting for a busy lock after a timeout, cannot be interrupted while BLOCKED, and cannot try a lock without waiting for it. Each object has only one wait set, which is why the shelf needs `notifyAll` as soon as it has several clerks or shelvers. Creating a thread for every task is expensive, and counting with a lock is slower than it needs to be. The [next chapter](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism) covers the `java.util.concurrent` answers: [`ReentrantLock`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#reentrantlock) with `tryLock` and several `Condition` objects, atomic variables, latches, barriers and semaphores, and [executors](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#executors) that reuse a pool of threads. It also takes up the [bank-account transfer](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#deadlock), where two threads that each hold one lock and want the other's end in [deadlock](/deadlock).

As a last exercise, go back to the shelf and change both `notifyAll()` calls to `notify()`. With one clerk and one shelver the program still works, since only one other thread can be waiting at any time. Then set the capacity to one, add a second shelver and let the clerk put twelve books, and use the four steps in the [section on wait and notify](#wait-notify) to find the moment at which all three threads can end up waiting.
