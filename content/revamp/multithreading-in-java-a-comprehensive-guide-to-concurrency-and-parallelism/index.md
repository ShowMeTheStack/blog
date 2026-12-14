---
title: "java.util.concurrent: Locks, Synchronizers, Atomics and Executors"
slug: "multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism"
date: "2024-11-22T04:04:14.273Z"
updated: "2026-12-14"
description: "The java.util.concurrent toolkit: explicit and read-write locks, conditions, latches, barriers and semaphores, atomic variables and compare-and-set, and executors from thread pools and futures to scheduled tasks and fork/join. It also shows how a bank transfer deadlocks and how lock ordering fixes it."
tags: [java, concurrency, java-util-concurrent, reentrantlock, deadlock, countdownlatch, cyclicbarrier, semaphore, atomics, cas, executorservice, thread-pool, future, forkjoinpool]
series: "Java"
series_order: 29
teaches: [reentrantlock, readwritelock, condition-objects, cyclicbarrier, countdownlatch, java-semaphore, executor-framework, thread-pool-sizing, atomic-variables-and-cas, callable-and-future, executor-shutdown, scheduled-executors, fork-join-pool]
mentions: [intrinsic-locks, wait-notify, java-memory-model-happens-before, thread-interruption, deadlock-definition, coffman-conditions, lock-ordering, trylock, reentrant-mutex, rwlock, writer-starvation, counting-semaphore, compare-and-swap, atomic-rmw-and-spinlocks, thread-pools, virtual-threads, pinning, completablefuture-composition, parallel-streams-forkjoin]
prerequisites: [java-thread-creation, intrinsic-locks, wait-notify, java-memory-model-happens-before, thread-interruption]
merged_from: [multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism]
---

The [previous chapter](/introduction-to-multithreading-in-java) built everything from three tools: [`Thread`](/introduction-to-multithreading-in-java#creating), [the intrinsic lock behind `synchronized`](/introduction-to-multithreading-in-java#synchronized), and [`wait`/`notify`](/introduction-to-multithreading-in-java#wait-notify). With those you can write any concurrent program, but some common needs are awkward. A thread cannot give up after waiting 50 ms for a lock, a monitor has only one wait queue, and a program that starts a new thread for every task soon has thousands of them.

The package `java.util.concurrent`, added in Java 5 and designed by Doug Lea, fills these gaps. It has explicit locks with timeouts and several condition queues, synchronizers that make threads wait for each other in common patterns, atomic variables that update a value without any lock, and executors that run tasks on a reusable pool of threads. This chapter takes them in that order. The examples come from a small library and a bank: clerks lend the last copies of a book, accounts transfer money, and services start before the lending desk opens.

**Prerequisites:** [Java threads](/introduction-to-multithreading-in-java) for `synchronized`, `wait`/`notify`, [happens-before](/introduction-to-multithreading-in-java#happens-before) and [interruption](/introduction-to-multithreading-in-java#interruption), and [lambdas](/introduction-to-functional-programming-in-java), which every example uses to describe a task.

## Explicit locks with ReentrantLock {#reentrantlock}

A `ReentrantLock` does what `synchronized` does, mutual exclusion plus the same [happens-before edge](/introduction-to-multithreading-in-java#happens-before) from each release of the lock to the next acquisition, but through method calls instead of a block. Because the program now calls `unlock()` itself, the call must sit in a `finally` clause. Otherwise an exception thrown inside the critical section leaves the lock held forever, and every later thread that asks for it waits with no end.

```java id="lock-idiom"
    static void deposit(int amount) {
        lock.lock();
        try {
            balance += amount;
            System.out.println("deposit " + amount + ", hold count " + lock.getHoldCount());
        } finally {
            lock.unlock();
        }
    }

    static void depositTwice(int amount) {
        lock.lock();
        try {
            deposit(amount);              // takes the lock this thread already holds
            deposit(amount);
        } finally {
            lock.unlock();
        }
    }
```

The `lock()` call stays outside the `try`. If it sat inside and failed, the `finally` clause would call `unlock()` on a lock the thread does not hold, which throws `IllegalMonitorStateException` and hides the first error.

**Reentrant** means a thread may take a lock it already holds. The lock counts how many times its owner has taken it, and it becomes free only when the count drops back to zero. The full program below calls `deposit(50)` directly and then `depositTwice(100)`. The first deposit reports a hold count of 1, and the two nested deposits report 2, because `depositTwice` already holds the lock. An [intrinsic lock](/introduction-to-multithreading-in-java#synchronized) is reentrant in the same way; without that, a `synchronized` method calling another `synchronized` method of the same object would deadlock with itself.

What `ReentrantLock` adds is control over waiting:

- `tryLock()` takes the lock if it is free and returns `false` at once if it is not. `tryLock(50, TimeUnit.MILLISECONDS)` waits at most that long.
- `lockInterruptibly()` waits like `lock()`, but another thread can interrupt the wait with `interrupt()`. A thread blocked on entry to a `synchronized` block cannot be interrupted.
- `newCondition()` creates a wait queue, and one lock can have several, as a [later section](#conditions) shows.
- `new ReentrantLock(true)` creates a **fair** lock, which hands the lock to the thread that has waited longest. The default lock is not fair: a thread that arrives just as the lock is released may take it ahead of the queue, which is faster on average and can starve an unlucky thread. Even a fair lock lets the untimed `tryLock()` take a free lock ahead of waiting threads.

| | `synchronized` | `ReentrantLock` |
|---|---|---|
| Release | automatic at the end of the block, even on an exception | `unlock()` in `finally` |
| Reentrant | yes | yes, with a hold count |
| Give up if busy | no | `tryLock()`, with or without a timeout |
| Interruptible while waiting for the lock | no | `lockInterruptibly()` |
| Fairness | never | optional |
| Wait queues | one per object (`wait`, `notify`) | any number (`newCondition`) |
| Shape | one block or method | `lock` and `unlock` may be in different methods |

Use `synchronized` when the block form is enough, because it cannot leak a lock. Use `ReentrantLock` when you need one of the extra rows.

<details><summary>Full program</summary>

```java title="LockBasics.java"
import java.util.concurrent.locks.ReentrantLock;

public class LockBasics {
    private static final ReentrantLock lock = new ReentrantLock();
    private static int balance = 1000;

    static void deposit(int amount) {
        lock.lock();
        try {
            balance += amount;
            System.out.println("deposit " + amount + ", hold count " + lock.getHoldCount());
        } finally {
            lock.unlock();
        }
    }

    static void depositTwice(int amount) {
        lock.lock();
        try {
            deposit(amount);              // takes the lock this thread already holds
            deposit(amount);
        } finally {
            lock.unlock();
        }
    }

    public static void main(String[] args) throws InterruptedException {
        deposit(50);
        depositTwice(100);
        System.out.println("balance: " + balance);

        lock.lock();
        try {
            Thread clerk = new Thread(() ->
                System.out.println("tryLock while main holds it: " + lock.tryLock()));
            clerk.start();
            clerk.join();
        } finally {
            lock.unlock();
        }
        System.out.println("fair: " + lock.isFair());
    }
}
```

```text output-of="LockBasics"
deposit 50, hold count 1
deposit 100, hold count 2
deposit 100, hold count 2
balance: 1250
tryLock while main holds it: false
fair: false
```

</details>

> [!DEEPER] Going deeper
> The locks and synchronizers of `java.util.concurrent` are not built on intrinsic locks. Most of them are built on `AbstractQueuedSynchronizer`: each holds a private inner class, usually called `Sync`, that extends it. The synchronizer keeps one `int` of state (for a lock, the hold count; for a latch, the count), changes it with compare-and-set, and parks waiting threads in a FIFO queue with `LockSupport.park`. A free lock is taken with a single compare-and-set, and a thread sleeps only when it has to wait. The mutex chapter shows the same design [in C](/mutexes).

<Quiz id="q1" />

## Deadlock in a bank transfer {#deadlock}

A transfer touches two accounts, so it needs both of their locks. The natural code takes the source's lock and then the target's:

```java id="transfer-bad"
        // Locks the source, then the target: two opposite transfers can deadlock.
        void transfer(Account target, int amount) throws InterruptedException {
            synchronized (this) {
                synchronized (target) {
                    if (balance >= amount) {
                        balance -= amount;
                        target.balance += amount;
                    }
                }
            }
        }
```

Suppose thread A-to-B runs `a.transfer(b, 100)` while thread B-to-A runs `b.transfer(a, 50)`. A-to-B locks account A, B-to-A locks account B, and then each asks for the lock the other holds. Neither can continue, and neither will release what it holds. That is a **deadlock**. All four [necessary conditions](/deadlock#conditions) hold: each lock is held by one thread at a time (mutual exclusion), each thread holds one lock while it waits for another (hold and wait), no thread can take a lock away from another (no preemption), and the two threads form a cycle in which each waits for the other (circular wait, Figure 1, top). Real code deadlocks this way only now and then, when the timing is unlucky. The full program adds two lines that use a latch from a [later section](#latch-barrier); they make each thread wait until the other holds its first lock, so this demonstration deadlocks every time. The JVM can find such cycles: the full program asks the `ThreadMXBean` of `java.lang.management`, which reports each thread and the thread it waits for.

The usual fix is **lock ordering**. Give every account a unique id and always lock the account with the smaller id first, whatever the direction of the transfer. Both threads now ask for account 1 first. Whichever gets it also gets account 2, finishes and releases both, so no cycle can form and the circular-wait condition is broken (Figure 1, bottom).

```java id="transfer-ordered"
    static void transfer(Account from, Account to, int amount) {
        Account first = from.id < to.id ? from : to;    // always lock the smaller id first
        Account second = from.id < to.id ? to : from;
        synchronized (first) {
            synchronized (second) {
                if (from.balance >= amount) {
                    from.balance -= amount;
                    to.balance += amount;
                }
            }
        }
    }
```

In the full program, two threads make 1,000 transfers of 1 rupee each, in opposite directions, between two accounts that start with 1,000 rupees. It always finishes, both accounts end at 1,000, and the total stays 2,000. Reading a balance also takes the lock, because an unsynchronised read has [no happens-before edge](/introduction-to-multithreading-in-java#happens-before) to the last write and may see a stale value.

![Top: thread A-to-B holds account A and waits for account B; thread B-to-A holds account B and waits for account A. The four arrows form a cycle. Bottom: with lock ordering both threads request account 1 first; A-to-B holds 1 and 2, and B-to-A waits for 1 while holding nothing, so there is no cycle.](figures/deadlock.svg)

*Figure 1. Opposite transfers deadlock when each thread locks its source first (top). Locking the smaller id first breaks the cycle (bottom).*

When no global order exists, for example when the locks are chosen at run time from user input, `tryLock` with a timeout is the other fix. A thread that cannot get its second lock releases its first, waits a short random time and tries again. This breaks hold and wait instead. It may retry many times, but it never waits forever while holding a lock. The [synchronization practice](/synchronization-practice) chapter proves why ordering works and applies it to more problems.

<details><summary>Full programs</summary>

```java title="DeadlockDemo.java"
import java.lang.management.ManagementFactory;
import java.lang.management.ThreadInfo;
import java.lang.management.ThreadMXBean;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.CountDownLatch;

public class DeadlockDemo {
    static final CountDownLatch bothHoldFirstLock = new CountDownLatch(2);

    static class Account {
        private final String name;
        private int balance;

        Account(String name, int balance) {
            this.name = name;
            this.balance = balance;
        }

        // Locks the source, then the target: two opposite transfers can deadlock.
        void transfer(Account target, int amount) throws InterruptedException {
            synchronized (this) {
                bothHoldFirstLock.countDown();
                bothHoldFirstLock.await();     // make sure the other thread holds its first lock
                synchronized (target) {
                    if (balance >= amount) {
                        balance -= amount;
                        target.balance += amount;
                    }
                }
            }
        }
    }

    public static void main(String[] args) throws InterruptedException {
        Account a = new Account("A", 1000);
        Account b = new Account("B", 1000);
        start("A-to-B", () -> a.transfer(b, 100));
        start("B-to-A", () -> b.transfer(a, 50));

        ThreadMXBean threads = ManagementFactory.getThreadMXBean();
        long[] ids = null;
        for (int tries = 0; ids == null && tries < 200; tries++) {
            Thread.sleep(10);
            ids = threads.findDeadlockedThreads();
        }
        List<String> report = new ArrayList<>();
        for (ThreadInfo info : threads.getThreadInfo(ids)) {
            report.add(info.getThreadName() + " waits for a lock held by " + info.getLockOwnerName());
        }
        Collections.sort(report);
        report.forEach(System.out::println);
    }

    interface Transfer {
        void run() throws InterruptedException;
    }

    static void start(String name, Transfer transfer) {
        Thread thread = new Thread(() -> {
            try {
                transfer.run();
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        }, name);
        thread.setDaemon(true);          // lets the JVM exit although these threads never finish
        thread.start();
    }
}
```

```text output-of="DeadlockDemo"
A-to-B waits for a lock held by B-to-A
B-to-A waits for a lock held by A-to-B
```

```java title="OrderedTransfer.java"
public class OrderedTransfer {
    static class Account {
        private final int id;
        private int balance;

        Account(int id, int balance) {
            this.id = id;
            this.balance = balance;
        }

        synchronized int balance() {
            return balance;
        }
    }

    static void transfer(Account from, Account to, int amount) {
        Account first = from.id < to.id ? from : to;    // always lock the smaller id first
        Account second = from.id < to.id ? to : from;
        synchronized (first) {
            synchronized (second) {
                if (from.balance >= amount) {
                    from.balance -= amount;
                    to.balance += amount;
                }
            }
        }
    }

    public static void main(String[] args) throws InterruptedException {
        Account a = new Account(1, 1000);
        Account b = new Account(2, 1000);
        Thread t1 = new Thread(() -> { for (int i = 0; i < 1000; i++) transfer(a, b, 1); });
        Thread t2 = new Thread(() -> { for (int i = 0; i < 1000; i++) transfer(b, a, 1); });
        t1.start();
        t2.start();
        t1.join();
        t2.join();
        System.out.println("A: " + a.balance() + ", B: " + b.balance());
        System.out.println("total: " + (a.balance() + b.balance()));
    }
}
```

```text output-of="OrderedTransfer"
A: 1000, B: 1000
total: 2000
```

</details>

<Quiz id="q2" />

## Read-write locks {#readwritelock}

Many shared structures are read far more often than they are written, such as a table of fines per book that changes once a day and is consulted on every return. Readers do not disturb each other, so making them take turns wastes time. A `ReadWriteLock` has two locks that work together: any number of threads may hold the read lock at once, while the write lock is exclusive and excludes readers too. `ReentrantReadWriteLock` is the standard implementation. A reader wraps its lookup in `readLock().lock()` and `readLock().unlock()`, and a writer does the same with `writeLock()`, each with the usual `finally`.

The full program checks four properties while two reader threads hold the read lock and then while `main` holds one lock or the other:

- both readers hold the read lock at the same time, and the lock reports 2 readers;
- another thread's `writeLock().tryLock()` fails while they read;
- a thread holding the read lock cannot **upgrade** to the write lock. Here `tryLock()` returns `false`, and a plain `lock()` would wait forever for a read lock that its own thread holds;
- a thread holding the write lock may **downgrade** by taking the read lock before releasing the write lock.

A read-write lock pays off only when reads are frequent and fairly long and writes are rare. For short reads its extra bookkeeping costs more than an ordinary lock saves. The classic difficulty, writers waiting forever behind a stream of readers, is treated in [the readers-writers problem](/readers-writers-problem). The API leaves the order unspecified for the default non-fair lock. OpenJDK reduces the problem with a heuristic that makes a new reader wait when the thread at the head of the queue wants to write; `new ReentrantReadWriteLock(true)` gives a guaranteed arrival order.

<details><summary>Full program</summary>

```java title="ReadWriteDemo.java"
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.locks.ReadWriteLock;
import java.util.concurrent.locks.ReentrantReadWriteLock;

public class ReadWriteDemo {
    private static final ReentrantReadWriteLock rw = new ReentrantReadWriteLock();
    private static final Map<Integer, Integer> fines = new HashMap<>();

    static Integer fineFor(int bookId) {
        rw.readLock().lock();
        try {
            return fines.get(bookId);
        } finally {
            rw.readLock().unlock();
        }
    }

    static void setFine(int bookId, int rupees) {
        rw.writeLock().lock();
        try {
            fines.put(bookId, rupees);
        } finally {
            rw.writeLock().unlock();
        }
    }

    public static void main(String[] args) throws InterruptedException {
        setFine(101, 20);
        CountDownLatch reading = new CountDownLatch(2);
        CountDownLatch done = new CountDownLatch(1);
        Runnable reader = () -> {
            rw.readLock().lock();
            try {
                fineFor(101);
                reading.countDown();
                done.await();
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            } finally {
                rw.readLock().unlock();
            }
        };
        Thread r1 = new Thread(reader);
        Thread r2 = new Thread(reader);
        r1.start();
        r2.start();
        reading.await();
        System.out.println("readers holding the lock at once: " + rw.getReadLockCount());
        System.out.println("writer gets in while they read: " + rw.writeLock().tryLock());
        done.countDown();
        r1.join();
        r2.join();

        rw.readLock().lock();
        System.out.println("upgrade read to write: " + rw.writeLock().tryLock());
        rw.readLock().unlock();

        rw.writeLock().lock();
        System.out.println("downgrade write to read: " + rw.readLock().tryLock());
        rw.writeLock().unlock();
        rw.readLock().unlock();
        System.out.println("fine for 101: " + fineFor(101));
    }
}
```

```text output-of="ReadWriteDemo"
readers holding the lock at once: 2
writer gets in while they read: false
upgrade read to write: false
downgrade write to read: true
fine for 101: 20
```

</details>

> [!DEEPER] Going deeper
> `StampedLock` (Java 8) adds an optimistic read. `tryOptimisticRead()` returns a stamp without locking anything; the reader copies the fields it needs and then calls `validate(stamp)`, which is true if no writer took the lock in between. If the check fails, the reader retries with a real read lock. Optimistic reads cost almost nothing when writes are rare, but a `StampedLock` is not reentrant and has no conditions, so it suits small, self-contained classes such as a point with two coordinates.

## Condition objects {#conditions}

A bounded buffer makes producers wait while it is full and consumers wait while it is empty. With `wait` and `notify` both kinds of thread wait in the single wait set of one monitor, so a `notify` after a `put` may wake another producer instead of a consumer. That is why the [previous chapter](/introduction-to-multithreading-in-java#wait-notify) needed `notifyAll`, which wakes every waiter so that the right one can proceed.

A `Condition` is a wait queue that belongs to a lock, created with `lock.newCondition()`. A buffer can have one condition for "not full" and another for "not empty", so each signal reaches only a thread that can use it:

```java id="buffer-put"
    void put(int item) throws InterruptedException {
        lock.lock();
        try {
            while (items.size() == capacity) {
                notFull.await();          // releases the lock while waiting
            }
            items.add(item);
            notEmpty.signal();            // wakes one consumer, never a producer
        } finally {
            lock.unlock();
        }
    }
```

`take()` mirrors it: it waits on `notEmpty` while the queue is empty, removes an item and signals `notFull`. The rules match those for `wait` and `notify`. The thread must hold the lock to call `await` or `signal`, or it gets `IllegalMonitorStateException`. `await` releases the lock, sleeps, and takes the lock back before it returns. The condition is tested in a `while` loop, because the thread may wake without a signal (a spurious wakeup) or find that another thread took the item first. In the full program a producer puts the numbers 1 to 10 into a buffer of capacity 2 and a consumer adds up what it takes. The total is always 55, the sum $1 + 2 + \dots + 10$, so no item is lost or taken twice.

![A lock guards a buffer with capacity 2 that holds two items, so it is full. Below the lock are two separate wait queues: notFull, holding producers P1 and P2, and notEmpty, which has no waiters. A take signals notFull and wakes a producer; a put signals notEmpty and wakes a consumer.](figures/conditions.svg)

*Figure 2. One lock, two condition queues. Each signal goes to the queue whose threads can make progress.*

This is how `ArrayBlockingQueue` is written inside, so production code usually takes a `BlockingQueue` instead of writing the buffer by hand. The idea behind it is the [bounded-buffer problem](/bounded-buffer-problem).

<details><summary>Full program</summary>

```java title="BoundedBuffer.java"
import java.util.ArrayDeque;
import java.util.Queue;
import java.util.concurrent.locks.Condition;
import java.util.concurrent.locks.ReentrantLock;

public class BoundedBuffer {
    private final Queue<Integer> items = new ArrayDeque<>();
    private final int capacity;
    private final ReentrantLock lock = new ReentrantLock();
    private final Condition notFull = lock.newCondition();
    private final Condition notEmpty = lock.newCondition();

    BoundedBuffer(int capacity) {
        this.capacity = capacity;
    }

    void put(int item) throws InterruptedException {
        lock.lock();
        try {
            while (items.size() == capacity) {
                notFull.await();          // releases the lock while waiting
            }
            items.add(item);
            notEmpty.signal();            // wakes one consumer, never a producer
        } finally {
            lock.unlock();
        }
    }

    int take() throws InterruptedException {
        lock.lock();
        try {
            while (items.isEmpty()) {
                notEmpty.await();
            }
            int item = items.remove();
            notFull.signal();
            return item;
        } finally {
            lock.unlock();
        }
    }

    public static void main(String[] args) throws InterruptedException {
        BoundedBuffer buffer = new BoundedBuffer(2);
        int[] sum = new int[1];
        Thread producer = new Thread(() -> {
            try {
                for (int i = 1; i <= 10; i++) buffer.put(i);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        });
        Thread consumer = new Thread(() -> {
            try {
                for (int i = 1; i <= 10; i++) sum[0] += buffer.take();
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        });
        producer.start();
        consumer.start();
        producer.join();
        consumer.join();
        System.out.println("sum of the 10 items taken: " + sum[0]);
    }
}
```

```text output-of="BoundedBuffer"
sum of the 10 items taken: 55
```

</details>

## CountDownLatch and CyclicBarrier {#latch-barrier}

Two synchronizers make threads wait until something has happened elsewhere. They look alike and differ in who waits for whom.

A **CountDownLatch** starts with a count. `countDown()` lowers it by one, and `await()` blocks until it reaches zero. The threads that count down do not wait; usually one thread waits for several others. When the library system starts, the catalog, member and fine services load in parallel, and the lending desk opens only when all three are ready. The main thread creates `new CountDownLatch(3)`, each service thread calls `countDown()` in a `finally` clause, so that a service that fails cannot leave the desk waiting forever, and `main` calls `await()`. A latch is one-shot. Once the count is zero it stays zero: a further `countDown()` does nothing and every later `await()` returns at once.

A **CyclicBarrier** is created for a fixed number of parties, the threads that must meet. Each party calls `await()` and blocks until all of them have arrived; then all are released together. The barrier then resets by itself and can be used again, which is the "cyclic" in its name. An optional **barrier action** runs once per round, in the last thread to arrive, before any thread is released, so it sees every result written before the `await` calls. In the full program three workers sum the numbers 1 to 12 in slices of four. The barrier action adds the three partial sums and prints 78. The workers then reuse the same barrier for a second phase that adds squares, and the action prints 650, which is $1^2 + 2^2 + \dots + 12^2$.

![Top, CountDownLatch: three service threads each call countDown and carry on; the count falls from 3 to 2 to 1 to 0, and the main thread blocked in await continues when it reaches 0. Bottom, CyclicBarrier: three worker threads arrive at await at different times and wait; when the third arrives the barrier action runs, all three continue, and the same barrier is used again for phase 2.](figures/latch-barrier.svg)

*Figure 3. A latch lets one thread wait for events counted by others. A barrier makes a group wait for each other, round after round.*

| | `CountDownLatch` | `CyclicBarrier` |
|---|---|---|
| Who waits | usually one thread, for others | every party, for the rest |
| Reusable | no | yes, it resets after each round |
| Action on release | none | optional barrier action |
| If a thread fails | the count may never reach zero | the barrier breaks: waiting parties get `BrokenBarrierException` |

If one party of a barrier is interrupted or times out, the barrier is **broken**: every thread waiting at it, and every thread that arrives later, gets `BrokenBarrierException` until someone calls `reset()`. When the number of parties changes from round to round, `Phaser` (Java 7) does the same job with parties that register and deregister.

<details><summary>Full programs</summary>

```java title="StartupLatch.java"
import java.util.List;
import java.util.concurrent.CountDownLatch;

public class StartupLatch {
    public static void main(String[] args) throws InterruptedException {
        List<String> services = List.of("catalog", "members", "fines");
        CountDownLatch ready = new CountDownLatch(services.size());

        for (String service : services) {
            new Thread(() -> {
                try {
                    Thread.sleep(50);                // pretend to load data
                } catch (InterruptedException e) {
                    Thread.currentThread().interrupt();
                } finally {
                    ready.countDown();               // in finally: a failure must not hang main
                }
            }, service).start();
        }

        ready.await();                               // blocks until the count reaches 0
        System.out.println("count after await: " + ready.getCount());
        ready.countDown();                           // no effect: the count stays at 0
        ready.await();                               // returns at once: a latch cannot be reset
        System.out.println("all " + services.size() + " services ready, desk opens");
    }
}
```

```text output-of="StartupLatch"
count after await: 0
all 3 services ready, desk opens
```

```java title="PhasedSum.java"
import java.util.concurrent.BrokenBarrierException;
import java.util.concurrent.CyclicBarrier;

public class PhasedSum {
    static final int WORKERS = 3;
    static final long[] partial = new long[WORKERS];
    static int phase = 1;

    public static void main(String[] args) throws InterruptedException {
        // The barrier action runs once per phase, in the last thread to arrive,
        // before any waiting thread is released.
        CyclicBarrier barrier = new CyclicBarrier(WORKERS, () -> {
            long total = 0;
            for (long p : partial) total += p;
            System.out.println("phase " + phase + ": total = " + total);
            phase++;
        });

        Thread[] workers = new Thread[WORKERS];
        for (int w = 0; w < WORKERS; w++) {
            int id = w;
            workers[w] = new Thread(() -> {
                try {
                    int from = id * 4 + 1, to = id * 4 + 4;      // worker 0: 1..4, worker 1: 5..8, worker 2: 9..12
                    long sum = 0;
                    for (int n = from; n <= to; n++) sum += n;
                    partial[id] = sum;
                    barrier.await();                             // phase 1 ends here
                    long squares = 0;
                    for (int n = from; n <= to; n++) squares += (long) n * n;
                    partial[id] = squares;
                    barrier.await();                             // the same barrier, reused for phase 2
                } catch (InterruptedException | BrokenBarrierException e) {
                    Thread.currentThread().interrupt();
                }
            });
            workers[w].start();
        }
        for (Thread worker : workers) worker.join();
    }
}
```

```text output-of="PhasedSum"
phase 1: total = 78
phase 2: total = 650
```

</details>

<Quiz id="q3" />

## Semaphore {#semaphore}

A `Semaphore` holds a number of **permits**. `acquire()` takes one, waiting while none is left, and `release()` returns one. A semaphore with 2 permits lets at most two threads into a section at once, which models a pool of identical resources: two printers, ten database connections, a limit on calls to a slow service. The theory of [counting semaphores](/semaphores) is the same in Java; what needs care is the code around the calls.

```java id="semaphore-print"
    static void print(String document) throws InterruptedException {
        printers.acquire();                  // outside try: if this throws, we hold no permit
        try {
            int now = printing.incrementAndGet();
            mostAtOnce.accumulateAndGet(now, Math::max);
            Thread.sleep(30);                // the printer is busy
            printing.decrementAndGet();
        } finally {
            printers.release();              // only reached after a successful acquire
        }
    }
```

`acquire()` comes before the `try` for the same reason as `lock()`. If it sat inside and the waiting thread were interrupted, `acquire()` would throw `InterruptedException`, and the `finally` clause would release a permit the thread never had. Unlike a lock, a semaphore has no owner and does not complain: any thread may call `release()`, and each call adds a permit, even beyond the starting number. In the full program five print jobs share 2 printers and the count of jobs printing at once never exceeds 2. Then one stray `release()` raises the available permits to 3, and from then on three threads can be inside a section meant for two.

`tryAcquire()` returns at once (or after a timeout) instead of waiting, `acquire(n)` takes several permits together, and `new Semaphore(2, true)` makes the semaphore fair.

<details><summary>Full program</summary>

```java title="PrintQueue.java"
import java.util.concurrent.Semaphore;
import java.util.concurrent.atomic.AtomicInteger;

public class PrintQueue {
    static final Semaphore printers = new Semaphore(2);
    static final AtomicInteger printing = new AtomicInteger();
    static final AtomicInteger mostAtOnce = new AtomicInteger();

    static void print(String document) throws InterruptedException {
        printers.acquire();                  // outside try: if this throws, we hold no permit
        try {
            int now = printing.incrementAndGet();
            mostAtOnce.accumulateAndGet(now, Math::max);
            Thread.sleep(30);                // the printer is busy
            printing.decrementAndGet();
        } finally {
            printers.release();              // only reached after a successful acquire
        }
    }

    public static void main(String[] args) throws InterruptedException {
        Thread[] jobs = new Thread[5];
        for (int i = 0; i < jobs.length; i++) {
            String document = "report-" + (i + 1);
            jobs[i] = new Thread(() -> {
                try {
                    print(document);
                } catch (InterruptedException e) {
                    Thread.currentThread().interrupt();
                }
            });
            jobs[i].start();
        }
        for (Thread job : jobs) job.join();
        System.out.println("jobs printed: " + jobs.length);
        System.out.println("never more than 2 at once: " + (mostAtOnce.get() <= 2));

        printers.release();                  // a release with no acquire adds a permit
        System.out.println("permits after a stray release: " + printers.availablePermits());
    }
}
```

```text output-of="PrintQueue"
jobs printed: 5
never more than 2 at once: true
permits after a stray release: 3
```

</details>

<Quiz id="q4" />

## Atomic variables and compare-and-set {#atomics}

A lock is a heavy tool for a single counter. The class `AtomicInteger` and its relatives in `java.util.concurrent.atomic` update one variable atomically without locking, using the processor's **compare-and-set** (CAS) instruction. `compareAndSet(expected, newValue)` sets the variable to `newValue` only if it still holds `expected`, and returns whether it did, all as one indivisible step. If the stock of a book is 5, then `compareAndSet(5, 4)` succeeds and returns `true`. Repeating the same call returns `false` and leaves the value at 4, because the variable no longer holds 5.

Any update can be built from CAS with a retry loop: read the value, compute the new one, and try to swap it in. If another thread changed the value in the meantime, the CAS fails and the loop tries again with a fresh read. Here eight clerks each try to lend one of the last 3 copies of a book:

```java id="cas-loop"
    static boolean takeOne(AtomicInteger copies) {
        while (true) {
            int current = copies.get();
            if (current == 0) {
                return false;                         // nothing left to lend
            }
            if (copies.compareAndSet(current, current - 1)) {
                return true;                          // nobody changed it in between
            }
            // another thread won the race: read again and retry
        }
    }
```

Exactly 3 loans succeed and 0 copies are left, on every run. No thread ever blocks: a thread whose CAS fails has lost only one attempt, and another thread made progress, so the code is called **lock-free**. The ready-made methods cover most needs without a hand-written loop: `incrementAndGet`, `getAndAdd`, `updateAndGet` and `accumulateAndGet` (the last two since Java 8, taking a function that may run more than once and so must have no side effects). There are also `AtomicLong`, `AtomicBoolean`, `AtomicReference` and arrays such as `AtomicIntegerArray`. The [previous chapter](/introduction-to-multithreading-in-java#volatile) showed that `volatile` makes `count++` visible to other threads but does not make it atomic; an `AtomicInteger` gives both.

CAS loops have a cost under heavy contention, since all threads hammer the same memory location and many attempts fail. `LongAdder` (Java 8) spreads the count over several cells, so that threads mostly update different cells, and adds them up when `sum()` is called. In the full program the eight clerks also count 100,000 visits each into a `LongAdder`, which reports 800,000 after they finish. It is the better choice for statistics counters that are written often and read rarely. `sum()` is exact only when no thread is adding at that moment, so a `LongAdder` cannot replace an `AtomicInteger` in a check such as `takeOne`.

> [!DEEPER] Going deeper
> CAS has a blind spot called the **ABA problem**. A thread reads the value A and is delayed. Meanwhile other threads change the value to B and back to A. The delayed thread's CAS succeeds, because the value is A again, although the state it read has changed. For a counter that is harmless, but in a lock-free stack built from nodes, A might be a node that was popped, reused and pushed back with a different successor, and the CAS links the stack to a stale node. `AtomicStampedReference` pairs the reference with an integer stamp; the code passes a new stamp (for example the old one plus 1) with every update, so the CAS compares both and the A-B-A history is detected. On the hardware side, x86 implements CAS with a locked `cmpxchg` instruction, ARM with a load-exclusive/store-exclusive pair or, since version 8.1 of the architecture, a single `cas` instruction, and RISC-V with a load-reserved/store-conditional pair, whose cache traffic is covered in [the cache coherence chapter](/a-primer-on-cache-coherence-protocols).

<details><summary>Full program</summary>

```java title="LastCopies.java"
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.LongAdder;

public class LastCopies {
    static boolean takeOne(AtomicInteger copies) {
        while (true) {
            int current = copies.get();
            if (current == 0) {
                return false;                         // nothing left to lend
            }
            if (copies.compareAndSet(current, current - 1)) {
                return true;                          // nobody changed it in between
            }
            // another thread won the race: read again and retry
        }
    }

    public static void main(String[] args) throws InterruptedException {
        AtomicInteger copies = new AtomicInteger(3);
        AtomicInteger loans = new AtomicInteger();
        LongAdder visits = new LongAdder();
        Thread[] clerks = new Thread[8];
        for (int i = 0; i < clerks.length; i++) {
            clerks[i] = new Thread(() -> {
                for (int n = 0; n < 100_000; n++) visits.increment();
                if (takeOne(copies)) loans.incrementAndGet();
            });
            clerks[i].start();
        }
        for (Thread clerk : clerks) clerk.join();
        System.out.println("loans: " + loans.get() + ", copies left: " + copies.get());
        System.out.println("visits counted: " + visits.sum());

        AtomicInteger stock = new AtomicInteger(5);
        System.out.println("CAS 5 -> 4: " + stock.compareAndSet(5, 4));
        System.out.println("CAS 5 -> 4 again: " + stock.compareAndSet(5, 4) + ", value " + stock.get());
    }
}
```

```text output-of="LastCopies"
loans: 3, copies left: 0
visits counted: 800000
CAS 5 -> 4: true
CAS 5 -> 4 again: false, value 4
```

</details>

<Quiz id="q5" />

## The Executor framework {#executors}

Creating a platform thread is expensive. Each one is an operating-system thread with [its own stack](/inside-the-jvm-memory-class-loading-and-gc#frames), typically 1 MB of reserved memory, so a server that starts a thread per request pays that cost every time and can run out of threads under load. A **thread pool** keeps a few threads alive and feeds them tasks from a queue, which also caps how many tasks run at once. The general idea is described in the [OS chapter on threads](/multithreading-and-synchronization).

Java separates what to run from how to run it. An `Executor` has one method, `execute(Runnable)`. An `ExecutorService` adds task results, waiting and shutdown. The class `Executors` has factory methods for common pools:

| Factory | Threads and queue | Note |
|---|---|---|
| `newFixedThreadPool(n)` | exactly n; unbounded queue | a backlog can fill the heap |
| `newCachedThreadPool()` | no limit, idle ones end after 60 s; no queue | a burst creates thousands of threads |
| `newSingleThreadExecutor()` | 1; unbounded queue | tasks run one at a time, in order |
| `newScheduledThreadPool(n)` | n; delay queue | see [scheduled executors](#scheduled) |
| `newWorkStealingPool()` | one per processor; a deque each | a `ForkJoinPool`, see [below](#forkjoin) |

Behind the first three is `ThreadPoolExecutor`, which has a core size, a maximum size, a queue and a rejection policy. A new task goes through the steps of Figure 4 in order. One consequence surprises many people: a pool creates threads beyond the core size only when the queue is full, so with an unbounded queue the maximum size never matters. Another is visible in the full program below. A fixed pool of 4 starts a new thread for each of its first 4 tasks even if earlier threads are already idle, and then reuses those threads, so 8 tasks always run on exactly 4 threads.

![A flowchart for a task submitted to a ThreadPoolExecutor. If fewer than core threads are running, a new thread starts with the task. Otherwise the task is offered to the queue; if the queue accepts it, the task waits there. If the queue is full and fewer than max threads are running, a new thread starts. Otherwise the rejection policy runs, which by default throws RejectedExecutionException.](figures/pool-flow.svg)

*Figure 4. The order in which a ThreadPoolExecutor places a new task.*

For a server, build the pool yourself with a bounded queue, such as `new ArrayBlockingQueue<>(100)`, and choose a rejection policy. The default `AbortPolicy` throws `RejectedExecutionException`; `CallerRunsPolicy` runs the task in the submitting thread, which slows the submitter down and so pushes back on whoever is sending work. A cached pool is the riskier default for request handling, because nothing limits its threads.

<details><summary>Full program</summary>

```java title="PoolReuse.java"
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public class PoolReuse {
    public static void main(String[] args) {
        Set<String> workers = ConcurrentHashMap.newKeySet();
        try (ExecutorService pool = Executors.newFixedThreadPool(4)) {
            for (int task = 1; task <= 8; task++) {
                pool.execute(() -> workers.add(Thread.currentThread().getName()));
            }
        }   // close() waits for all 8 tasks to finish
        System.out.println("8 tasks ran on " + workers.size() + " threads");
    }
}
```

```text output-of="PoolReuse"
8 tasks ran on 4 threads
```

</details>

## Sizing a thread pool {#sizing}

How many threads a pool should have depends on what its tasks do. A **CPU-bound** task computes all the time, so more threads than processors only add switching: use one thread per processor, often plus one so that a processor stays busy when a thread stalls on a page fault. `Runtime.getRuntime()` reports the processor count through `availableProcessors()`.

An **I/O-bound** task spends most of its time waiting for a disk, a database or the network, and while it waits its processor is free for another thread. If each task waits for time $W$ and computes for time $C$, then one processor can keep $1 + W/C$ threads busy. With $N$ processors and a target utilisation $U$ between 0 and 1, the rule from Goetz's *Java Concurrency in Practice* is

$$
\text{threads} = N \cdot U \cdot \left(1 + \frac{W}{C}\right).
$$

On 8 processors, tasks that wait 90 ms for a database and compute for 10 ms call for $8 \cdot 1 \cdot (1 + 90/10) = 80$ threads at full utilisation. The formula gives a starting point to measure from, because $W$ and $C$ change with load. It also ignores other limits: if the database accepts only 20 connections, a pool of 80 threads leaves 60 of them waiting for a connection, and the right size is 20.

**Problem.** A report service runs on 4 processors. Each request computes for 50 ms and waits 150 ms for storage. The service should use at most half of the processor time, because another program shares the machine. How many threads should its pool have?

> [!SOLUTION] Show solution
>
> 1. The ratio of waiting to computing is
>
>    $$
>    \frac{W}{C} = \frac{150}{50} = 3.
>    $$
>
> 2. The target utilisation is $U = 0.5$ and $N = 4$, so
>
>    $$
>    \text{threads} = 4 \cdot 0.5 \cdot (1 + 3) = 8.
>    $$
>
> 3. Half of 4 processors is the time of 2 processors. Each of those keeps $1 + 3 = 4$ requests in progress, one computing and three waiting, and $2 \cdot 4 = 8$.

<Quiz id="q6" />

## Callable and Future {#futures}

A `Runnable` returns nothing and cannot throw a checked exception. A `Callable<V>` returns a value of type `V` and may throw any exception. Submitting a callable with `submit()` returns at once with a `Future<V>`, a handle for a result that may not exist yet:

```java id="future-get"
            Future<Integer> broken = pool.submit(() -> {
                throw new IllegalStateException("catalog offline");
            });
            try {
                broken.get();                         // the task's exception comes out here
            } catch (ExecutionException e) {
                System.out.println("get threw ExecutionException, cause: " + e.getCause());
            }
```

`get()` blocks until the task finishes and then returns its result. If the task threw, `get()` throws `ExecutionException`, and `getCause()` gives the original exception. The full program prints that cause, `IllegalStateException: catalog offline`. `get(20, TimeUnit.MILLISECONDS)` gives up with `TimeoutException`, and `cancel(true)` [interrupts](/introduction-to-multithreading-in-java#interruption) a task that is running. `invokeAll` submits a list of callables and returns their futures once all are done; in the program three callables return fines of 100, 200 and 300 rupees, and the total is 600.

The exception behaviour is a classic trap. A task given to `execute()` that throws ends its worker thread; the thread's uncaught-exception handler prints the stack trace and the pool starts a replacement. The same task given to `submit()` prints nothing at all, because the exception is stored in the `Future`. If no one calls `get()`, the failure disappears silently. Either keep the futures and call `get()`, or catch and log exceptions inside the task.

Because `get()` blocks, a thread that needs ten results waits for each in turn, and a future has no way to say "when this finishes, do that". [CompletableFuture](/completablefuture-async-pipelines) adds exactly that kind of composition.

<details><summary>Full program</summary>

```java title="FutureDemo.java"
import java.util.List;
import java.util.concurrent.Callable;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

public class FutureDemo {
    public static void main(String[] args) throws Exception {
        try (ExecutorService pool = Executors.newFixedThreadPool(3)) {
            List<Callable<Integer>> fines = List.of(() -> 100, () -> 200, () -> 300);
            int total = 0;
            for (Future<Integer> f : pool.invokeAll(fines)) total += f.get();
            System.out.println("total fines: " + total);

            Future<Integer> broken = pool.submit(() -> {
                throw new IllegalStateException("catalog offline");
            });
            try {
                broken.get();                         // the task's exception comes out here
            } catch (ExecutionException e) {
                System.out.println("get threw ExecutionException, cause: " + e.getCause());
            }

            CountDownLatch never = new CountDownLatch(1);
            Future<?> stuck = pool.submit(() -> { never.await(); return null; });
            try {
                stuck.get(20, TimeUnit.MILLISECONDS);
            } catch (TimeoutException e) {
                System.out.println("no result within 20 ms");
            }
            System.out.println("cancelled: " + stuck.cancel(true) + ", done: " + stuck.isDone());
        }
    }
}
```

```text output-of="FutureDemo"
total fines: 600
get threw ExecutionException, cause: java.lang.IllegalStateException: catalog offline
no result within 20 ms
cancelled: true, done: true
```

</details>

## Shutting down an executor {#shutdown}

Pool threads made by `Executors` are ordinary [non-daemon](/introduction-to-multithreading-in-java#daemon) threads. The core threads of a fixed or scheduled pool never time out, so a program that never shuts such a pool down never exits (a cached pool lets the program end only after its threads have been idle for 60 s). Three methods end a pool's life: two stop it and one waits for it.

- `shutdown()` stops accepting tasks; queued and running tasks still finish. A later `execute()` or `submit()` throws `RejectedExecutionException`.
- `shutdownNow()` also interrupts the running tasks and returns the tasks that were still queued, which never start. A task that ignores interruption keeps running.
- `awaitTermination(timeout, unit)`, called after `shutdown()` or `shutdownNow()`, waits until every task has finished and returns `false` if the timeout passes first. Without a shutdown request it simply waits out the whole timeout.

Since Java 19 `ExecutorService` is `AutoCloseable`, and `close()` calls `shutdown()` and then waits for all tasks to finish. That makes try-with-resources the simplest correct form, and the other pool programs in this chapter use it; the program below calls the methods by hand to show each step. If the thread waiting in `close()` is interrupted, it calls `shutdownNow()`.

In the full program a single-thread pool runs a long task while three more wait in the queue. After `shutdown()` a new task is rejected, `shutdownNow()` hands back the 3 queued tasks and interrupts the long one, and `awaitTermination` returns `true`.

<details><summary>Full program</summary>

```java title="ShutdownDemo.java"
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.RejectedExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;

public class ShutdownDemo {
    public static void main(String[] args) throws InterruptedException {
        ExecutorService pool = Executors.newSingleThreadExecutor();
        CountDownLatch started = new CountDownLatch(1);
        AtomicBoolean interrupted = new AtomicBoolean();
        pool.execute(() -> {
            started.countDown();
            try {
                Thread.sleep(60_000);                 // a long task
            } catch (InterruptedException e) {
                interrupted.set(true);
            }
        });
        started.await();
        for (int i = 0; i < 3; i++) pool.execute(() -> System.out.println("never runs"));

        pool.shutdown();                              // no new tasks; queued ones would still run
        try {
            pool.execute(() -> System.out.println("too late"));
        } catch (RejectedExecutionException e) {
            System.out.println("rejected after shutdown");
        }
        List<Runnable> queued = pool.shutdownNow();   // interrupt the worker, hand back the queue
        System.out.println("queued tasks handed back: " + queued.size());
        System.out.println("terminated: " + pool.awaitTermination(5, TimeUnit.SECONDS));
        System.out.println("long task interrupted: " + interrupted.get());
    }
}
```

```text output-of="ShutdownDemo"
rejected after shutdown
queued tasks handed back: 3
terminated: true
long task interrupted: true
```

</details>

## Scheduled executors {#scheduled}

A `ScheduledExecutorService` runs tasks later or repeatedly. `schedule(task, 3, SECONDS)` runs a task once after 3 seconds. For repeated tasks there are two methods that differ in how they measure the period:

- `scheduleAtFixedRate` takes the task, an initial delay, a period and a time unit, and aims at start times spaced by the period. If one run takes longer than the period, the next starts late, but two runs of the same task never overlap.
- `scheduleWithFixedDelay` takes the same arguments and waits the given delay after each run ends before starting the next.

The trap is what happens when a periodic task throws. The executor stops running it, prints nothing and leaves no trace except in the `ScheduledFuture` that the scheduling call returned. In the full program a reminder task runs every 10 ms and throws on its third run. `get()` on its future then throws `ExecutionException` with the message "mail server down", and after five more periods the run count is still 3. Wrap the body of a periodic task in `try`/`catch` and log the failure unless stopping on the first error is what you want. A scheduler must also be shut down like any pool; by default `shutdown()` cancels the periodic tasks.

<details><summary>Full program</summary>

```java title="PeriodicFailure.java"
import java.util.concurrent.ExecutionException;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.ScheduledFuture;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;

public class PeriodicFailure {
    public static void main(String[] args) throws InterruptedException {
        AtomicInteger runs = new AtomicInteger();
        try (ScheduledExecutorService timer = Executors.newScheduledThreadPool(1)) {
            ScheduledFuture<?> reminders = timer.scheduleAtFixedRate(() -> {
                if (runs.incrementAndGet() == 3) {
                    throw new IllegalStateException("mail server down");
                }
            }, 0, 10, TimeUnit.MILLISECONDS);
            try {
                reminders.get();                      // waits until the periodic task stops
            } catch (ExecutionException e) {
                System.out.println("stopped by: " + e.getCause().getMessage());
            }
            Thread.sleep(50);                         // five more periods pass
            System.out.println("runs: " + runs.get() + ", done: " + reminders.isDone());
        }
    }
}
```

```text output-of="PeriodicFailure"
stopped by: mail server down
runs: 3, done: true
```

</details>

<Quiz id="q7" />

## ForkJoinPool and work stealing {#forkjoin}

Some problems split naturally: to sum a million numbers, sum each half and add the two results. A `ForkJoinPool` (Java 7) runs such divide-and-conquer tasks. A task extends `RecursiveTask<V>` when it returns a value, or `RecursiveAction` when it does not, and puts its logic in `compute()`. Small pieces are solved directly; larger ones split.

```java id="fork-compute"
    @Override
    protected Long compute() {
        if (to - from <= THRESHOLD) {                 // small enough: just loop
            leaves.incrementAndGet();
            long sum = 0;
            for (int i = from; i < to; i++) sum += numbers[i];
            return sum;
        }
        int mid = (from + to) >>> 1;
        ForkJoinSum left = new ForkJoinSum(numbers, from, mid);
        left.fork();                                  // push the left half on this worker's deque
        long right = new ForkJoinSum(numbers, mid, to).compute();
        return left.join() + right;                   // wait for the left half (or run it here)
    }
```

The pattern is fork one half, compute the other half in the current thread, then join the forked half. Forking both halves and joining both would leave the current thread with nothing to do. With 1,000,000 numbers and a threshold of 10,000, the range halves 7 times before the pieces are small enough, so there are $2^7 = 128$ leaf tasks of about 7,800 numbers each, and the sum is 500,000,500,000, which is $n(n+1)/2$ for $n = 1{,}000{,}000$.

What makes this efficient is **work stealing**. Each worker thread has its own double-ended queue of tasks. A worker pushes the tasks it forks onto the top of its own deque and pops from the top, so it works on the newest, smallest pieces, whose data is still in its cache. A worker with an empty deque steals from the bottom of another worker's deque, where the oldest and largest tasks sit, so one theft moves a big piece of work and thieves rarely meet the owner at the same end. A worker waiting in `join()` keeps working while it waits: it runs other tasks, often the very task it is waiting for.

![Two worker deques. Worker 1's deque holds, from bottom to top, a task for 500,000 numbers, one for 250,000 and one for 125,000; worker 1 pushes and pops at the top. Worker 2's deque is empty, so worker 2 steals the 500,000-number task from the bottom of worker 1's deque.](figures/work-stealing.svg)

*Figure 5. The owner works at the top of its deque; an idle worker steals the oldest, largest task from the bottom.*

Every JVM has a shared `ForkJoinPool.commonPool()`, whose parallelism is one less than the number of processors, because the thread that submits work usually helps too. Parallel streams use it, as [parallel streams](/parallel-streams#how-parallel) explains, and so do the asynchronous methods of `CompletableFuture` when no executor is given. Tasks in it should compute and avoid blocking: a task that waits for the network holds one of only a few shared threads.

<details><summary>Full program</summary>

```java title="ForkJoinSum.java"
import java.util.concurrent.ForkJoinPool;
import java.util.concurrent.RecursiveTask;
import java.util.concurrent.atomic.AtomicInteger;

public class ForkJoinSum extends RecursiveTask<Long> {
    static final int THRESHOLD = 10_000;
    static final AtomicInteger leaves = new AtomicInteger();
    private final long[] numbers;
    private final int from, to;                       // the half-open range [from, to)

    ForkJoinSum(long[] numbers, int from, int to) {
        this.numbers = numbers;
        this.from = from;
        this.to = to;
    }

    @Override
    protected Long compute() {
        if (to - from <= THRESHOLD) {                 // small enough: just loop
            leaves.incrementAndGet();
            long sum = 0;
            for (int i = from; i < to; i++) sum += numbers[i];
            return sum;
        }
        int mid = (from + to) >>> 1;
        ForkJoinSum left = new ForkJoinSum(numbers, from, mid);
        left.fork();                                  // push the left half on this worker's deque
        long right = new ForkJoinSum(numbers, mid, to).compute();
        return left.join() + right;                   // wait for the left half (or run it here)
    }

    public static void main(String[] args) {
        long[] numbers = new long[1_000_000];
        for (int i = 0; i < numbers.length; i++) numbers[i] = i + 1;
        try (ForkJoinPool pool = new ForkJoinPool()) {
            long sum = pool.invoke(new ForkJoinSum(numbers, 0, numbers.length));
            System.out.println("sum: " + sum + ", leaf tasks: " + leaves.get());
        }
    }
}
```

```text output-of="ForkJoinSum"
sum: 500000500000, leaf tasks: 128
```

</details>

<Quiz id="q8" />

## Choosing a tool {#choosing}

| Need | Tool |
|---|---|
| Mutual exclusion, simple block | `synchronized` |
| Mutual exclusion with timeout, interruption, fairness or several conditions | `ReentrantLock` |
| Many readers, rare writers | `ReentrantReadWriteLock`, or `StampedLock` |
| One thread waits for N events | `CountDownLatch` |
| N threads meet, round after round | `CyclicBarrier`, or `Phaser` |
| At most N threads in a section | `Semaphore` |
| One shared counter or reference | `AtomicInteger`, `AtomicReference`; `LongAdder` for hot counters |
| Run many independent tasks | `ExecutorService` with a sized pool |
| Results and failures of tasks | `Callable` and `Future` |
| Delayed or periodic work | `ScheduledExecutorService` |
| Recursive divide and conquer | `ForkJoinPool` with `RecursiveTask` |

Two later chapters build on this one. Virtual threads (Java 21) make a thread cheap enough to start one per task, so that blocking code no longer needs a carefully sized pool; [Virtual threads](/java-virtual-threads) covers them, including why `synchronized` is no longer a problem for them since Java 24. [CompletableFuture](/completablefuture-async-pipelines) turns the blocking `Future` of this chapter into a pipeline of steps that run when their inputs are ready.

As a last exercise, take the transfer of the [deadlock section](#deadlock) and rewrite it with one `ReentrantLock` per account and `tryLock` with a timeout, so that it works even when the accounts have no ids. Count how often a thread has to give up and retry when two threads transfer in opposite directions a million times.
