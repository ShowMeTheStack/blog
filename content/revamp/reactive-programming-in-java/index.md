---
title: "Reactive Programming in Java: Reactive Streams, the Flow API and Backpressure"
slug: "reactive-programming-in-java"
date: "2024-11-22T10:40:07.455Z"
updated: "2026-12-14"
description: "Reactive streams push values to a consumer only as fast as it asks for them. This chapter explains what a waiting thread costs, backpressure, the Flow interfaces and SubmissionPublisher, hot and cold sources, event loops, and when virtual threads are the simpler choice."
tags: [java, reactive-streams, flow-api, backpressure, submissionpublisher, event-loop, virtual-threads, rxjava]
series: "Java"
series_order: 69
teaches: [blocking-vs-nonblocking-io, reactive-streams-specification, java-util-concurrent-flow, publisher-subscriber-subscription-request, backpressure, hot-vs-cold-streams, event-loop-model, reactive-vs-virtual-threads, when-not-to-go-reactive, submissionpublisher, flow-processor]
mentions: [callbacks-and-futures, completablefuture-composition, observer-pattern, thread-per-request-problem, virtual-threads, countdownlatch, reactor-pattern, observable-vs-flowable, project-reactor-mono-flux, webflux-overview, subscribeon-vs-observeon, backpressure-strategies]
prerequisites: [completablefuture-composition, virtual-threads, countdownlatch, observer-pattern]
merged_from: [reactive-programming-in-java]
---

A `CompletableFuture` delivers one value, once. Many sources deliver a sequence of values over time instead: price ticks, log lines, messages from a queue, the chunks of an HTTP response body. A `Stream` is also a sequence, but its terminal operation pulls the elements, so when the next element has not arrived yet, the only thing a stream can do is block the thread that runs it. Reactive programming is the style of writing code that reacts to values as they arrive. Java 9 added a small set of interfaces for it, `java.util.concurrent.Flow`, copied from an industry standard called Reactive Streams.

This chapter starts with the problem that made reactive programming popular, a thread that waits for I/O. It then builds the protocol between a producer and a consumer, works through the one implementation the JDK provides, and ends with the question that matters most since Java 21: when are virtual threads the simpler answer? The operators and schedulers of RxJava are the subject of the [next chapter](/rxjava-in-practice).

**Prerequisites:** [CompletableFuture](/completablefuture-async-pipelines) for callbacks on one asynchronous value, [virtual threads](/java-virtual-threads#problem) for the thread-per-request problem, and [java.util.concurrent](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism) for executors, `BlockingQueue` and `CountDownLatch`.

## What a waiting thread costs {#blocking}

A server that handles each request on its own thread spends most of that thread's life waiting: for the database, for another service, for the client to send more bytes. While a thread waits in a blocking call such as `InputStream.read` or `BlockingQueue.take`, the operating system takes it off the CPU and parks it until the data arrives. A parked thread uses no CPU time. Its costs lie elsewhere, as the [virtual threads chapter](/java-virtual-threads#problem) showed:

- **Memory.** Each platform thread has its own stack, and on 64-bit Linux the JVM reserves 1 MB for it by default. Only the pages the thread actually touches become resident, but the reservations and the kernel's per-thread structures limit how many threads a machine can hold.
- **Scheduling.** Every time a parked thread is woken, the kernel must switch it onto a core, which takes time and disturbs the caches. With thousands of threads these switches add up.
- **A fixed supply.** Thread pools are sized in hundreds. When every pooled thread is waiting, new requests queue up even though the CPU is idle.

The program in the box below makes the first point visible: a thread that has waited for half a second has used no measurable CPU time.

> [!REALRUN] On a real machine
> A handler thread blocks on `take` until the main thread puts a reply into the queue 500 ms later. In between, the main thread asks the JVM for the handler's state and for the CPU time it has used so far.
>
> ```java title="BlockedThread.java"
> import java.lang.management.ManagementFactory;
> import java.lang.management.ThreadMXBean;
> import java.util.concurrent.ArrayBlockingQueue;
> import java.util.concurrent.BlockingQueue;
>
> public class BlockedThread {
>     public static void main(String[] args) throws Exception {
>         ThreadMXBean mx = ManagementFactory.getThreadMXBean();
>         BlockingQueue<String> reply = new ArrayBlockingQueue<>(1);
>         Thread handler = new Thread(() -> {
>             try {
>                 System.out.println("handler got " + reply.take());
>             } catch (InterruptedException e) {
>                 Thread.currentThread().interrupt();
>             }
>         });
>         handler.start();
>         Thread.sleep(500);                  // the reply takes 500 ms
>         long cpu = mx.getThreadCpuTime(handler.threadId()) / 1_000_000;
>         System.out.println("handler state: " + handler.getState());
>         System.out.println("handler CPU time in 500 ms: " + cpu + " ms");
>         reply.put("row 42");
>         handler.join();
>     }
> }
> ```
>
> On a Linux machine it printed:
>
> ```text id="blocked-out"
> handler state: WAITING
> handler CPU time in 500 ms: 0 ms
> handler got row 42
> ```
>
> The state `WAITING` means the thread is parked, and the CPU time is below one millisecond: for half a second the thread held its memory without using the processor.

How many threads does a server need? [Little's law](/java-virtual-threads#problem) answers the question: the average number of requests inside a system equals the rate at which they arrive times the average time each one spends inside. A service that receives 2,000 requests per second, each of which waits 50 ms for a database, has on average

$$
2000 \times 0.05 = 100
$$

requests waiting at any moment, and with one thread per request, 100 parked threads. If each request also needs 1 ms of CPU time, the CPU work amounts to $2000 \times 0.001 = 2$ cores. The waiting threads outnumber the busy cores by 50 to 1, and a slower database makes the ratio worse: at 500 ms per call the same load keeps 1,000 threads parked.

**Non-blocking I/O** removes the waiting thread. The program starts an operation, registers what should happen when it completes, and returns its thread to other work. The operating system reports readiness for many connections at once (Java exposes this through the NIO selectors of [a later chapter](/java-nio-selectors#selector)), and a callback continues the work on whichever thread is free. What is suspended and later resumed is the task, while the thread moves on to other tasks.

For one value a callback is enough, and [CompletableFuture](/completablefuture-async-pipelines#waiting) composes such callbacks. A sequence of values over time needs more: the consumer must receive each value, learn whether the sequence ended or failed, and tell the producer how much it can take. The rest of the chapter builds that.

<Quiz id="q1" />

## Push, pull and backpressure {#backpressure}

A consumer can receive a sequence in two ways. It can **pull**: ask for the next element when it is ready, as `Iterator.next` and `BlockingQueue.take` do. Or it can be **pushed** to: it registers a callback, and the producer calls it for each element, as in the [observer pattern](/functional-design-patterns#observer).

Pulling lets the consumer set the pace, but a pull that asks for an element that has not arrived yet must block, and before virtual threads that meant holding an expensive thread. Pushing needs no waiting thread at all, which is why event-driven systems push. Pushing, however, lets the producer set the pace. Suppose a sensor pushes 10 readings per second to a consumer that can handle 4 per second. The surplus of 6 readings per second has to go somewhere, and the producer has three choices, all of them bad:

1. **Buffer without limit.** After one minute the buffer holds $6 \times 60 = 360$ readings, after an hour 21,600, and in the end memory runs out.
2. **Drop readings.** The consumer sees only 4 of every 10.
3. **Block inside the callback.** The producer's thread stalls, and so does everything else that thread serves.

**Backpressure** is a way for a slow consumer to tell a fast producer how much it can take. Reactive Streams provides it by combining the two styles. Elements are pushed, but only after the consumer has asked for them with a signal that says how many it can take, `request(n)`. Demand flows upstream, from consumer to producer, elements flow downstream, and the producer may never send more than has been requested. A consumer that requests one element at a time gets the pacing of pull without blocking a thread, and one that requests `Long.MAX_VALUE` gets plain push.

Backpressure does not make the surplus disappear. It moves the decision to the source, which knows whether it can slow down and which elements it can afford to lose. A file reader can simply read more slowly. A sensor that cannot slow down still has to choose between a bounded buffer and dropping readings, but now it knows exactly how far behind the consumer is.

## The Flow interfaces and their protocol {#flow}

Reactive Streams began in late 2013 as a joint effort by engineers from several companies whose streaming libraries handled backpressure in incompatible ways. The first stable release, in 2015, had four interfaces in the package `org.reactivestreams`, a specification of the rules, and a test kit that checks implementations against them. Java 9 copied the four interfaces into the class `java.util.concurrent.Flow`, method for method, so that the JDK can speak the protocol without depending on a library (JEP 266).

| Interface | Methods | Role |
|---|---|---|
| `Publisher<T>` | `subscribe(Subscriber<? super T>)` | the source of elements |
| `Subscriber<T>` | `onSubscribe`, `onNext`, `onError`, `onComplete` | the consumer, which receives the signals |
| `Subscription` | `request(long n)`, `cancel()` | links one publisher to one subscriber and carries demand back |
| `Processor<T, R>` | those of both | a `Subscriber<T>` and a `Publisher<R>` at once, a stage in the middle |

The interfaces are simple, but the protocol between them has several dozen rules. These are the ones every user needs:

- A subscriber receives `onSubscribe` exactly once, before anything else.
- Then it receives any number of `onNext` calls, but never more in total than it has requested. Demand adds up: two calls of `request(2)` allow four elements.
- Then it receives at most one of `onError` and `onComplete`, and after that nothing. An error is a terminal signal that ends the stream. Recovering from an error, for example by retrying, means subscribing again, which starts a new stream.
- Signals to one subscriber never overlap, even when they come from different threads, so a subscriber needs no locks to protect its own fields.
- A call of `request(n)` with `n` zero or negative breaks the protocol, and the publisher answers it with `onError` and an `IllegalArgumentException`.
- `cancel()` asks the publisher to stop. A few elements that were already on their way may still arrive.
- A total demand of `Long.MAX_VALUE` counts as unbounded.

![A sequence diagram with two vertical lifelines, Publisher on the left and Subscriber on the right. From top to bottom: subscribe from Subscriber to Publisher, onSubscribe back, request(2) to the publisher, onNext(1) and onNext(2) to the subscriber, request(2), onNext(3), onNext(4), request(2), onNext(5) and onComplete. Requests are drawn in orange from right to left, signals in blue from left to right. Beside the publisher's lifeline the outstanding demand is written after each step: 2, 1, 0, 2, 1, 0, 2, 1.](figures/request-sequence.svg)

*Figure 1. The signals between a publisher of the integers 1 to 5 and a subscriber that requests two at a time. The demand beside the publisher never goes below zero.*

<Quiz id="q2" />

## A publisher written by hand {#range-publisher}

A publisher that obeys the rules for the simplest possible source, a range of integers, shows what the rules mean in code. `RangePublisher` publishes the integers from `from` to `to`. For each subscriber it creates a `Range` subscription that keeps, besides the subscriber, four fields: the next value `next`, the outstanding `demand`, and two flags, `emitting` and `stopped`. All the work happens in `request`:

```java id="range-request"
        public void request(long n) {
            if (stopped) {
                return;
            }
            if (n <= 0) {                      // rule 3.9
                stopped = true;
                subscriber.onError(new IllegalArgumentException(
                        "request must be positive: " + n));
                return;
            }
            demand = demand + n < 0 ? Long.MAX_VALUE : demand + n;
            if (emitting) {       // called from inside onNext:
                return;           // the loop below will see the demand
            }
            emitting = true;
            while (demand > 0 && next <= to && !stopped) {
                demand--;
                subscriber.onNext(next++);
            }
            if (next > to && !stopped) {
                stopped = true;
                subscriber.onComplete();
            }
            emitting = false;
        }
```

<details><summary>Full program</summary>

```java id="range-full"
public final class RangePublisher implements Flow.Publisher<Integer> {

    private final int from;
    private final int to;

    public RangePublisher(int from, int to) {
        this.from = from;
        this.to = to;
    }

    @Override
    public void subscribe(Flow.Subscriber<? super Integer> subscriber) {
        Objects.requireNonNull(subscriber);
        subscriber.onSubscribe(new Range(subscriber));
    }

    private final class Range implements Flow.Subscription {
        private final Flow.Subscriber<? super Integer> subscriber;
        private int next = from;
        private long demand;
        private boolean emitting;
        private boolean stopped;

        Range(Flow.Subscriber<? super Integer> subscriber) {
            this.subscriber = subscriber;
        }

        @Override
        public void request(long n) {
            if (stopped) {
                return;
            }
            if (n <= 0) {                      // rule 3.9
                stopped = true;
                subscriber.onError(new IllegalArgumentException(
                        "request must be positive: " + n));
                return;
            }
            demand = demand + n < 0 ? Long.MAX_VALUE : demand + n;
            if (emitting) {       // called from inside onNext:
                return;           // the loop below will see the demand
            }
            emitting = true;
            while (demand > 0 && next <= to && !stopped) {
                demand--;
                subscriber.onNext(next++);
            }
            if (next > to && !stopped) {
                stopped = true;
                subscriber.onComplete();
            }
            emitting = false;
        }

        @Override
        public void cancel() {
            stopped = true;
        }
    }
}
```

</details>

Three details carry the rules. The demand is added with a check for overflow, so that it stops at `Long.MAX_VALUE`, the value that means unbounded. A request of zero or less stops the subscription and signals `onError`. When the range is used up, the publisher calls `onComplete` without waiting for another request, which is allowed because completion needs no demand.

The `emitting` flag matters most. A subscriber usually requests more from inside `onNext`, so `request` is called again while the loop of the first call is still running. Without the flag, that inner call would start a second loop and call `onNext` again, recursively, and a range of a million elements would overflow the stack. With the flag, the inner call only adds to the demand, and the loop that is already running delivers it. The specification requires exactly this: the recursion between `request` and `onNext` must be bounded.

A subscriber to try it on, `TraceSubscriber`, requests elements in batches, cancels after a limit, and records every signal it sends or receives. The demo subscribes one that requests batches of 2 with a limit of 100 to the range 1 to 5, and another that requests batches of 2 with a limit of 3 to the range from 1 to a million:

<details><summary>TraceSubscriber and the demo</summary>

```java id="trace-subscriber"
    @Override
    public void onSubscribe(Flow.Subscription subscription) {
        this.subscription = subscription;
        trace.add("onSubscribe");
        requestBatch();
    }

    @Override
    public void onNext(T item) {
        trace.add(String.valueOf(item));
        received++;
        leftInBatch--;
        if (received == limit) {
            trace.add("cancel");
            subscription.cancel();
        } else if (leftInBatch == 0) {
            requestBatch();
        }
    }

    @Override
    public void onError(Throwable error) {
        trace.add("onError " + error.getMessage());
    }

    @Override
    public void onComplete() {
        trace.add("onComplete");
    }

    private void requestBatch() {
        leftInBatch = batch;
        trace.add("request(" + batch + ")");
        subscription.request(batch);
    }
```

```java id="flow-demo"
        TraceSubscriber<Integer> all = new TraceSubscriber<>(2, 100);
        new RangePublisher(1, 5).subscribe(all);
        System.out.println(String.join(" ", all.trace()));

        TraceSubscriber<Integer> three = new TraceSubscriber<>(2, 3);
        new RangePublisher(1, 1_000_000).subscribe(three);
        System.out.println(String.join(" ", three.trace()));
```

</details>

```text id="flow-demo-out" output-of="flowdemo"
onSubscribe request(2) 1 2 request(2) 3 4 request(2) 5 onComplete
onSubscribe request(2) 1 2 request(2) 3 cancel
```

The first trace is the protocol of Figure 1. The publisher sent two elements, waited for the next request, sent two more, and then sent the last one and completed. The second subscriber cancelled after 3 of a million elements, and the publisher produced nothing more. Cancellation travels the same way as demand, from the subscriber back to the publisher, and it is how a consumer says that it wants nothing more.

> [!WARNING]
> `RangePublisher` is correct only because it is single-threaded: it emits on the thread that calls `request` and assumes that `request` and `cancel` are never called at the same time. A publisher whose elements come from another thread must handle `request` and `cancel` arriving while it is in the middle of `onNext`, without ever overlapping two signals or losing a request. That takes careful lock-free code, and it is the reason the reactive libraries exist. In the JDK, use `SubmissionPublisher`.

<Quiz id="q3" />

## SubmissionPublisher {#submission-publisher}

`SubmissionPublisher<T>` is the JDK's publisher. A producer hands it elements with `submit`, from any thread. The publisher keeps a separate buffer for each subscriber and delivers from that buffer, as far as the subscriber has requested, by running tasks on an `Executor`: the common [`ForkJoinPool`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#forkjoin), unless the constructor names another. Since delivery happens on other threads, a program that prints what a subscriber received must first wait for the stream to end.

The subscriber `Collecting` in the next program requests one element at a time, adds each to a list, and counts down a [`CountDownLatch`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#latch-barrier) in `onComplete` and `onError`. The main thread waits on the latch, and because a count-down [happens before](/introduction-to-multithreading-in-java#happens-before) the `await` that it releases, the main thread also sees the list's contents safely. Two such subscribers on a publisher of three exchange rates both receive all three, in order, followed by `onComplete`, because the producer called `close`. For a subscriber that only needs each element, `consume` is a shortcut: it subscribes a consumer with unbounded demand and returns a `CompletableFuture` that completes when the stream does. Submitting the numbers 1 to 100 and adding them up with `consume` gives 5050.

<details><summary>Collecting, the demo and its output</summary>

```java id="collecting"
    private final List<T> items = new ArrayList<>();
    private final CountDownLatch finished = new CountDownLatch(1);
    private volatile String ending = "still running";
    private Flow.Subscription subscription;

    @Override
    public void onSubscribe(Flow.Subscription subscription) {
        this.subscription = subscription;
        subscription.request(1);
    }

    @Override
    public void onNext(T item) {
        items.add(item);
        subscription.request(1);        // ready for one more
    }

    @Override
    public void onError(Throwable error) {
        ending = "onError " + error.getClass().getSimpleName();
        finished.countDown();
    }

    @Override
    public void onComplete() {
        ending = "onComplete";
        finished.countDown();
    }

    /** Waits for onComplete or onError; then the items are safe. */
    public List<T> await() throws InterruptedException {
        finished.await();
        return items;
    }
```

```java id="submission-demo"
        SubmissionPublisher<String> prices =
                new SubmissionPublisher<>();
        Collecting<String> first = new Collecting<>();
        Collecting<String> second = new Collecting<>();
        prices.subscribe(first);
        prices.subscribe(second);

        for (String price : List.of("1.0850", "1.0862", "1.0847")) {
            prices.submit(price);
        }
        prices.close();

        System.out.println("first:   " + first.await()
                + " then " + first.ending());
        System.out.println("second:  " + second.await()
                + " then " + second.ending());

        SubmissionPublisher<Integer> numbers =
                new SubmissionPublisher<>();
        int[] sum = new int[1];
        CompletableFuture<Void> done =
                numbers.consume(n -> sum[0] += n);
        for (int n = 1; n <= 100; n++) {
            numbers.submit(n);
        }
        numbers.close();
        done.join();
        System.out.println("consume: sum " + sum[0]);
```

```text id="submission-out" output-of="submission"
first:   [1.0850, 1.0862, 1.0847] then onComplete
second:  [1.0850, 1.0862, 1.0847] then onComplete
consume: sum 5050
```

</details>

### Buffers: submit waits, offer drops {#submit-offer}

The no-argument constructor gives each subscriber a buffer of `Flow.defaultBufferSize()` elements, which is 256. The other constructors take a capacity and round it up to a power of two: a requested capacity of 3 becomes 4, a capacity of 5 becomes 8, and 100 becomes 128.

The publisher never grows a buffer beyond its capacity. When a subscriber's buffer is full, only two of the three choices of the [backpressure section](#backpressure) remain, waiting and dropping, and the two publishing methods choose differently. `offer` never blocks. If the element was buffered, it returns a positive estimate of the lag, the number of elements the slowest subscriber has not yet taken. If it was not, it returns the number of drops as a negative number. A handler, called for each subscriber that could not take the element, can record the loss and return `true` to try once more. Here a subscriber that never requests anything has a buffer of 4, and the producer offers six elements:

```java id="buffer-offer"
        SubmissionPublisher<Integer> p =
                new SubmissionPublisher<>(executor, 4);
        Idle idle = new Idle();
        p.subscribe(idle);
        idle.subscribed.await();
        List<Integer> dropped = new ArrayList<>();
        List<Integer> results = new ArrayList<>();
        for (int item = 1; item <= 6; item++) {
            results.add(p.offer(item, (subscriber, lost) -> {
                dropped.add(lost);
                return false;                   // do not retry
            }));
        }
        System.out.println("offer returned " + results
                + ", dropped " + dropped);
```

<details><summary>Full program</summary>

```java id="buffer-full"
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Flow;
import java.util.concurrent.ForkJoinPool;
import java.util.concurrent.SubmissionPublisher;

public class BufferDemo {

    /** Subscribes and requests nothing: items wait in the buffer. */
    static final class Idle implements Flow.Subscriber<Integer> {
        final CountDownLatch subscribed = new CountDownLatch(1);
        public void onSubscribe(Flow.Subscription s) {
            subscribed.countDown();
        }
        public void onNext(Integer item) { }
        public void onError(Throwable error) { }
        public void onComplete() { }
    }

    public static void main(String[] args) throws Exception {
        try (SubmissionPublisher<Integer> p =
                new SubmissionPublisher<>()) {
            System.out.println("default capacity: "
                    + p.getMaxBufferCapacity() + ", common pool: "
                    + (p.getExecutor() == ForkJoinPool.commonPool()));
        }
        for (int asked : new int[] {1, 3, 5, 100}) {
            try (SubmissionPublisher<Integer> p =
                    new SubmissionPublisher<>(Runnable::run, asked)) {
                System.out.println("asked for " + asked + ", got "
                        + p.getMaxBufferCapacity());
            }
        }

        ExecutorService executor = Executors.newSingleThreadExecutor();
        SubmissionPublisher<Integer> p =
                new SubmissionPublisher<>(executor, 4);
        Idle idle = new Idle();
        p.subscribe(idle);
        idle.subscribed.await();
        List<Integer> dropped = new ArrayList<>();
        List<Integer> results = new ArrayList<>();
        for (int item = 1; item <= 6; item++) {
            results.add(p.offer(item, (subscriber, lost) -> {
                dropped.add(lost);
                return false;                   // do not retry
            }));
        }
        System.out.println("offer returned " + results
                + ", dropped " + dropped);
        p.close();
        executor.shutdown();
    }
}
```

</details>

```text id="buffer-out" output-of="buffer"
default capacity: 256, common pool: true
asked for 1, got 1
asked for 3, got 4
asked for 5, got 8
asked for 100, got 128
offer returned [1, 2, 3, 4, -1, -1], dropped [5, 6]
```

The first lines print the default capacity and the rounding. In the last line, the first four offers returned the lag 1, 2, 3 and 4 as the buffer filled. The fifth and sixth found it full; each returned −1, one drop, and the handler recorded the elements 5 and 6.

`submit` does the opposite: it blocks the producing thread until every subscriber has room. That is backpressure reaching all the way back to the producer. In the next program a producer thread submits six elements into a buffer of 4 for a subscriber that has requested nothing. The producer stops after four elements in the state `WAITING` and finishes as soon as the subscriber requests six:

<details><summary>A producer blocked in submit</summary>

```java id="submit-blocks"
        AtomicInteger submitted = new AtomicInteger();
        Thread producer = new Thread(() -> {
            for (int item = 1; item <= 6; item++) {
                publisher.submit(item);          // may block
                submitted.incrementAndGet();
            }
        });
        producer.start();
        while (submitted.get() < 4
                || producer.getState() != Thread.State.WAITING) {
            Thread.sleep(1);                     // poll: is it stuck?
        }
        System.out.println("producer is waiting after "
                + submitted.get() + " items");

        slow.subscription.request(6);            // make room
        producer.join();
        System.out.println("after request(6): submitted "
                + submitted.get() + " items");
```

```text id="submit-out" output-of="submitblocks"
producer is waiting after 4 items
after request(6): submitted 6 items
subscriber received 6
```

</details>

Which method to use depends on the source. A producer that can slow down, such as a file reader, should use `submit`. A producer that cannot, such as a sensor or a market feed, must use `offer` and decide what to lose. An overload of `offer` with a timeout waits for a bounded time before it drops.

![A producer box on the left sends elements to a SubmissionPublisher, which holds one buffer of four cells for its subscriber; the cells contain 1, 2, 3 and 4 and the subscriber on the right has requested 0. Below, two outcomes for element 5. On the left, offer(5) returns -1 and element 5 goes to the drop handler. On the right, submit(5) parks the producer thread until the subscriber calls request.](figures/full-buffer.svg)

*Figure 2. A full buffer of capacity 4. The method the producer calls decides whether element 5 is dropped or the producer waits.*

<Quiz id="q4" />

### Closing a publisher {#closing}

A publisher ends a stream with `close` or with `closeExceptionally`, which takes a `Throwable`. The difference matters for elements that are still buffered. In the next experiment the publisher holds 6 elements for a subscriber that has requested 2, and then it is closed.

- After `close`, the subscriber requests 10 more, receives all 6 elements, and then gets `onComplete`. Closing lets the buffer drain first.
- `closeExceptionally` does not wait. It signals `onError` at once, and the 4 elements still in the buffer are discarded, even when the subscriber asks for them afterwards.
- Either way the publisher refuses new elements: `submit` throws an `IllegalStateException` with the message `Closed`. A subscriber that arrives later is told at once that the stream has ended.

<details><summary>The closing experiment and its output</summary>

```java id="close-demo"
        SubmitBlocks.Manual a = new SubmitBlocks.Manual();
        SubmissionPublisher<Integer> p = backlog(executor, a);
        p.close();
        a.subscription.request(10);        // still wants the rest
        a.finished.await();
        System.out.println("close:              received "
                + a.received.get() + ", then onComplete");

        SubmitBlocks.Manual b = new SubmitBlocks.Manual();
        SubmissionPublisher<Integer> q = backlog(executor, b);
        while (b.received.get() < 2) {
            Thread.sleep(1);               // let the two arrive
        }
        q.closeExceptionally(new IllegalStateException("feed down"));
        b.finished.await();
        b.subscription.request(10);
        System.out.println("closeExceptionally: received "
                + b.received.get() + ", then onError");

        try {
            p.submit(7);
        } catch (IllegalStateException e) {
            System.out.println("submit after close: " + e.getMessage());
        }
        Collecting<Integer> late = new Collecting<>();
        p.subscribe(late);
        System.out.println("late subscriber:    " + late.await()
                + " then " + late.ending());
```

```text id="close-out" output-of="close"
close:              received 6, then onComplete
closeExceptionally: received 2, then onError
submit after close: Closed
late subscriber:    [] then onComplete
```

</details>

`SubmissionPublisher` is `AutoCloseable`, so try-with-resources can close it, as the program of the [hot and cold section](#hot-cold) does.

### Processors {#processors}

A `Processor` sits between a publisher and a subscriber. The simplest way to write one is to extend `SubmissionPublisher`, which provides the publishing half with its buffers and its thread safety, and to add the subscribing half. `MapProcessor` applies a function to every element:

```java id="map-processor"
public final class MapProcessor<T, R> extends SubmissionPublisher<R>
        implements Flow.Processor<T, R> {

    private final Function<? super T, ? extends R> function;
    private Flow.Subscription subscription;

    @Override
    public void onNext(T item) {
        R result;
        try {
            result = function.apply(item);
        } catch (RuntimeException e) {
            subscription.cancel();              // stop upstream
            closeExceptionally(e);              // tell downstream
            return;
        }
        submit(result);          // blocks while downstream is full
        subscription.request(1);
    }
}
```

Its `onSubscribe` requests 1 element, `onError` calls `closeExceptionally`, and `onComplete` calls `close`. Backpressure passes through it unchanged. The processor holds one element at a time and asks upstream for the next only after `submit` has accepted the result, which happens only when downstream has room. While downstream is full, `submit` blocks the pool thread that delivered `onNext`. That is the third choice of the [backpressure section](#backpressure) on a small scale. It is tolerable here because upstream never has more than one element outstanding. A processor that must never block would use `offer` and decide what to drop. A failure travels both ways: the processor cancels its upstream subscription and closes its downstream exceptionally.

The demo connects a `SubmissionPublisher<String>` to a `MapProcessor` that applies `BigDecimal::new`, and that to a `Collecting` sink. Three rate strings come out as `[1.0850, 1.0862, 1.0847]` followed by `onComplete`. When the first string is `n/a`, the sink receives nothing and then `onError` with a `NumberFormatException`: the processor stopped at the bad element and cancelled the rest of the stream.

<details><summary>The full processor, the demo and its output</summary>

```java id="map-full"
public final class MapProcessor<T, R> extends SubmissionPublisher<R>
        implements Flow.Processor<T, R> {

    private final Function<? super T, ? extends R> function;
    private Flow.Subscription subscription;

    public MapProcessor(Executor executor, int capacity,
                        Function<? super T, ? extends R> function) {
        super(executor, capacity);
        this.function = function;
    }

    @Override
    public void onSubscribe(Flow.Subscription subscription) {
        this.subscription = subscription;
        subscription.request(1);
    }

    @Override
    public void onNext(T item) {
        R result;
        try {
            result = function.apply(item);
        } catch (RuntimeException e) {
            subscription.cancel();              // stop upstream
            closeExceptionally(e);              // tell downstream
            return;
        }
        submit(result);          // blocks while downstream is full
        subscription.request(1);
    }

    @Override
    public void onError(Throwable error) {
        closeExceptionally(error);
    }

    @Override
    public void onComplete() {
        close();
    }
}
```

```java id="processor-demo"
        SubmissionPublisher<String> source =
                new SubmissionPublisher<>();
        MapProcessor<String, BigDecimal> parse = new MapProcessor<>(
                ForkJoinPool.commonPool(), 16, BigDecimal::new);
        Collecting<BigDecimal> sink = new Collecting<>();
        source.subscribe(parse);
        parse.subscribe(sink);

        lines.forEach(source::submit);
        source.close();
        List<BigDecimal> rates = sink.await();
        System.out.println(rates + " then " + sink.ending());
```

```text id="processor-out" output-of="processordemo"
[1.0850, 1.0862, 1.0847] then onComplete
[] then onError NumberFormatException
```

</details>

![Two marble diagrams. In the top one, an upstream timeline carries the marbles "1.0850", "1.0862" and "1.0847" and ends with a vertical bar for completion; a box labelled map(BigDecimal::new) sits below it, and the downstream timeline carries 1.0850, 1.0862, 1.0847 and the bar. In the bottom one, the upstream timeline carries "n/a", then grey marbles "1.0862" and "1.0847" marked cancelled; the downstream timeline carries only a cross for onError.](figures/map-marbles.svg)

*Figure 3. Marble diagrams of the processor. Time runs left to right, a bar is onComplete and a cross is onError, which ends the stream.*

<Quiz id="q5" />

## Hot and cold publishers {#hot-cold}

When a second subscriber arrives, a publisher behaves in one of two ways. A **cold** publisher starts a new run of its data for each subscriber, from the beginning. Subscribing to `RangePublisher` twice gives two independent ranges, because each call of `subscribe` creates a new `Range` with its own `next`. A database query that runs when someone subscribes, or a file that is read once per subscriber, is cold. A **hot** publisher has one live source that produces whether or not anyone listens, and a subscriber sees only the elements published after it joined. Mouse clicks, price ticks and a `SubmissionPublisher` fed by a running producer are hot.

The program below shows both with `SubmissionPublisher`. It passes `Runnable::run` as the executor, which runs each delivery on the thread that calls `submit`, so the output does not depend on thread timing.

```java title="HotAndCold.java"
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.SubmissionPublisher;

public class HotAndCold {
    public static void main(String[] args) {
        List<Integer> early = new ArrayList<>(), late = new ArrayList<>();
        try (var feed = new SubmissionPublisher<Integer>(Runnable::run, 8)) {
            feed.consume(early::add);              // joins before tick 1
            List.of(1, 2).forEach(feed::submit);
            feed.consume(late::add);               // joins after tick 2
            List.of(3, 4).forEach(feed::submit);
        }
        System.out.println("hot:  early " + early + ", late " + late);
        System.out.println("cold: first " + coldRun() + ", second " + coldRun());
    }

    static List<Integer> coldRun() {               // a new producer per subscriber
        List<Integer> seen = new ArrayList<>();
        try (var run = new SubmissionPublisher<Integer>(Runnable::run, 8)) {
            run.consume(seen::add);
            List.of(1, 2, 3, 4).forEach(run::submit);
        }
        return seen;
    }
}
```

```text output-of="HotAndCold.java"
hot:  early [1, 2, 3, 4], late [3, 4]
cold: first [1, 2, 3, 4], second [1, 2, 3, 4]
```

The hot feed has one producer, and `late` joined after ticks 1 and 2 had been delivered, so it never receives them. Each call of `coldRun` creates its own producer for one subscriber, so both cold subscribers see the whole sequence.

![Marble diagrams on two panels. Hot panel: the feed timeline carries ticks 1, 2, 3, 4; the early subscriber's timeline carries 1, 2, 3, 4; the late subscriber's timeline starts with a subscribe marker between ticks 2 and 3 and carries only 3 and 4. Cold panel: the first subscriber's timeline carries 1, 2, 3, 4 starting at its subscribe marker; the second subscriber subscribes later and its timeline also carries 1, 2, 3, 4, shifted to the right.](figures/hot-cold.svg)

*Figure 4. A hot publisher shares one live sequence, so a late subscriber misses what came before. A cold publisher plays the whole sequence for each subscriber.*

The difference has practical consequences. Subscribing twice to a cold source that sends an HTTP request sends the request twice. Subscribing late to a hot source loses data, which is acceptable for prices and wrong for orders. The libraries provide operators that share one subscription to a cold source among many subscribers, which turns it hot (`share` in RxJava and Reactor), and operators that keep past elements for subscribers that arrive late (`replay`, `cache`). The [next chapter](/rxjava-in-practice#subjects) uses them.

<Quiz id="q6" />

## Event loops {#event-loop}

Non-blocking I/O needs someone to notice that data has arrived. An **event loop** is a thread that does this and little else: it repeatedly takes the next event from a queue (a socket became readable, a timer fired, a reply arrived) and runs the handler registered for it. Handlers must be short and must never block, because while one handler runs, every other event waits.

![Two timelines over 0 to 60 ms for one event-loop thread with four queued events A, B, C and D, each needing 5 ms of CPU. Top, with callbacks: A from 0 to 5, B from 5 to 10, C from 10 to 15, D from 15 to 20. Bottom, with a blocking call in B: A from 0 to 5, B from 5 to 50 of which 40 ms are spent blocked, C from 50 to 55, D from 55 to 60.](figures/event-loop.svg)

*Figure 5. One event loop and four events. A single blocking call in B delays every event behind it.*

In Figure 5, four events wait in the queue and each handler needs 5 ms of CPU. With callbacks the loop finishes them at 5, 10, 15 and 20 ms. If B's handler makes a blocking database call that takes 40 ms, the loop thread sits in that call, and C and D finish at 55 and 60 ms instead of 15 and 20, and D three times later, while the loop thread did no work for 40 ms. Written with a callback, B would register interest in the reply and return, and its remaining work would join the queue as a new event when the reply arrived.

How many loops does a server run? Node.js runs JavaScript on a single event loop, which is where the picture of reactive code as single-threaded comes from. The JVM frameworks run a small group of loops, about one per core. Netty, the networking library under many Java servers, defaults to twice as many loops as cores, and Reactor Netty, the server that Spring WebFlux uses by default, to one per core with a minimum of four. Each connection stays on one loop for its whole life, so its events are handled in order without locks, while the other loops serve other connections.

The reactive libraries do not bring an event loop of their own. An RxJava or Reactor pipeline runs on the thread that emits its elements, and for a source such as `Observable.just` that is the thread that calls `subscribe`. The pipeline in the next program is therefore synchronous: every element passes through `map`, `filter` and the subscriber on the main thread, and `subscribe` returns only after the last one. A pipeline moves to other threads only when it is told to, with [`subscribeOn` and `observeOn` in RxJava](/rxjava-in-practice#schedulers) or `subscribeOn` and `publishOn` in Reactor, or when a source such as a timer emits on a scheduler thread.

<details><summary>An RxJava pipeline without a scheduler</summary>

```java id="rx-sync"
import io.reactivex.rxjava3.core.Observable;

public class RxSync {
    public static void main(String[] args) {
        Thread caller = Thread.currentThread();
        Observable.just("input1", "input2", "input3")
                .map(String::toUpperCase)
                .filter(input -> input.startsWith("I"))
                .subscribe(input -> System.out.println(input
                        + " on the calling thread: "
                        + (Thread.currentThread() == caller)));
        System.out.println("subscribe returned");
    }
}
```

```text id="rx-sync-out"
INPUT1 on the calling thread: true
INPUT2 on the calling thread: true
INPUT3 on the calling thread: true
subscribe returned
```

</details>

Mixing the two styles is the most common mistake in reactive web servers. A blocking call inside a handler that runs on an event loop stalls every connection assigned to that loop, exactly as in Figure 5. Blocking libraries, such as JDBC and most client SDKs, must therefore be moved to a separate pool (in Reactor, `Schedulers.boundedElastic()`) or replaced by non-blocking ones, such as the R2DBC database drivers, which publish rows one at a time. A WebFlux handler that returns a `Mono` frees its thread only if everything underneath it is non-blocking.

<Quiz id="q7" />

## The reactive landscape {#landscape}

Almost nobody writes `Flow` code by hand. The interfaces are an interoperability layer, and applications use a library that implements the protocol and adds what `Flow` leaves out: hundreds of operators in the style of `Stream` (map, filter, flatMap, windows, retries, timeouts), schedulers that decide which threads run which stages, and debugging tools. The two best known on the JVM are RxJava and Project Reactor. Both implement the `org.reactivestreams` interfaces, and the reactive-streams library contains `FlowAdapters`, which converts between those and `Flow`.

| Idea | JDK `Flow` | RxJava 3 | Project Reactor |
|---|---|---|---|
| many elements, with backpressure | `Flow.Publisher` | `Flowable` | `Flux` |
| many elements, no backpressure | none | `Observable` | none |
| at most one element | none | `Single`, `Maybe` | `Mono` |
| a hot source to push into | `SubmissionPublisher` | `PublishProcessor` | `Sinks.many()` |
| choosing threads | the `Executor` | `Schedulers` | `Schedulers` |

RxJava's `Observable` has no backpressure at all. It suits sources such as UI events that cannot be slowed down anyway, and it never turns into a `Flowable` by itself: converting one needs [`toFlowable` with an explicit strategy](/rxjava-in-practice#backpressure) for the surplus. Even with a `Flowable`, the default subscribers of the libraries request `Long.MAX_VALUE` at the start, so a program shows backpressure only when its subscriber, or an operator in between, requests in smaller amounts.

Inside the JDK, the most visible user of `Flow` is the [HTTP client](/http-client-and-server#client) of `java.net.http` (Java 11). An `HttpRequest.BodyPublisher` is a `Flow.Publisher<ByteBuffer>`, and an `HttpResponse.BodySubscriber` is a `Flow.Subscriber<List<ByteBuffer>>`, so request and response bodies stream with backpressure.

The operators will look familiar: lazy pipelines as with [streams](/do-you-know-java-streams), a `flatMap` that is the bind of [monads](/monoids-functors-monads), and errors that travel on their own track as in [errors as values](/errors-as-values). What the libraries add is time, and demand that flows back. Spring WebFlux builds web applications on Reactor, and [the Spring Boot guide](/the-ultimate-spring-boot-guide-from-fundamentals-to-production-ready-rest-apis) shows where it fits next to Spring MVC.

## Reactive streams or virtual threads? {#virtual-threads}

Reactive programming became popular to solve one problem: a server that dedicates a platform thread to each request runs out of threads long before it runs out of CPU, as the arithmetic of the [first section](#blocking) showed. A reactive pipeline waits without holding a thread. The price is paid in the code. Every step becomes an operator, loops and `try` blocks become combinators, and a stack trace shows the library's scheduler instead of your call chain.

Virtual threads, final in Java 21, remove that reason in most programs. A virtual thread that blocks in a JDK call usually [unmounts from its carrier thread](/java-virtual-threads#carriers) and costs a little heap memory instead of a reserved stack, so a thread per request is affordable again and code can wait in the plain way. Backpressure needs no protocol either: a bounded `BlockingQueue` provides it, because `put` blocks when the queue is full, and blocking is now cheap. Here is the processor pipeline of the previous section in this direct style, with a virtual thread as the consumer:

```java id="queue-style"
        BlockingQueue<String> queue = new ArrayBlockingQueue<>(16);
        List<BigDecimal> rates = new ArrayList<>();

        Thread consumer = Thread.ofVirtual().start(() -> {
            try {
                for (String line = queue.take(); !line.equals(END);
                     line = queue.take()) {
                    rates.add(new BigDecimal(line));  // plain code
                }
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        });
        for (String line : List.of("1.0850", "1.0862", "1.0847")) {
            queue.put(line);              // blocks while queue is full
        }
        queue.put(END);
        consumer.join();
        System.out.println(rates);
```

`END` is a constant, the empty string, that the producer puts into the queue last. A `BlockingQueue` has no `onComplete`, so the end of the stream has to travel as an ordinary element, a marker often called a poison pill. The program prints `[1.0850, 1.0862, 1.0847]`, like the processor pipeline. It is ordinary code made of a loop, a `try` and a constructor call. A debugger steps through it, and a stack trace names its lines.

| Reactive streams fit when | Virtual threads fit when |
|---|---|
| the data really is a stream of events over time, with operators such as windows, sampling or merging | each request is a sequence of calls that each return one answer |
| a framework or library you already use is reactive from end to end | the code is written in direct style, with ordinary loops and `try` |
| elements must be dropped or sampled when the consumer falls behind | blocking the producer is an acceptable form of backpressure |

The two are not rivals everywhere. A virtual thread can consume a reactive stream by blocking on it, and a reactive pipeline can run blocking code on an executor of virtual threads. For new code that does not process streams of events, start with virtual threads; [structured concurrency](/structured-concurrency), a preview API in Java 25, adds a way to manage a group of them together.

<Quiz id="q8" />

## When not to go reactive {#when-not}

Reactive code is a tool for waiting efficiently on many things at once. Several common situations gain nothing from it:

- **CPU-bound work.** Reactive code saves threads that wait. It does nothing for work that keeps the cores busy, and its per-element overhead makes such work slower. A pool sized to the number of cores, or a [parallel stream](/parallel-streams), is the right tool.
- **Request and response over blocking libraries.** JDBC and most client SDKs block. Wrapping them in a reactive type moves the blocking to another pool, adds overhead, and leaves the number of waiting threads where it was. Virtual threads give the same scalability with the original code.
- **Moderate load.** A service with a few hundred concurrent requests fits comfortably in a pool of platform threads.
- **Code that people must debug and maintain.** Stack traces lose the call chain, values kept in a `ThreadLocal` (a logging context, a transaction) [do not follow a pipeline across threads](/scoped-values#choosing), and every developer on the team has to learn the operators and the protocol.

Reactive streams pay off where the earlier sections pointed: data that arrives as events over time and needs operators that know about time, a stack that is non-blocking from the socket to the database, sources that must drop or sample under load, and bodies that stream with backpressure, as in the HTTP client.

**Problem.** A sensor produces 50 readings per second and cannot slow down. It publishes them with `offer` to a `SubmissionPublisher` created with a capacity of 50, and the one subscriber processes 30 readings per second. Ignoring the reading the subscriber is working on, how long after the start does the first drop happen, and what fraction of the readings is lost from then on?

> [!SOLUTION] Show solution
>
> 1. The capacity is rounded up to a power of two, so the buffer holds 64 readings.
>
> 2. The buffer fills at the difference of the two rates:
>
>    $$
>    50 - 30 = 20 \text{ readings per second}.
>    $$
>
> 3. It is full after
>
>    $$
>    \frac{64}{20} = 3.2 \text{ s},
>    $$
>
>    and the next `offer` returns a negative number.
>
> 4. From then on the buffer accepts only as many readings as the subscriber removes, 30 per second, so 20 of every 50 are dropped:
>
>    $$
>    \frac{20}{50} = 0.4 = 40\%.
>    $$
>
> 5. A bigger buffer only delays the first drop. With a capacity of 1,000, which rounds up to 1,024, the drops start after 51.2 s and the lost fraction is still 40%. Only a faster subscriber, or one that does less work per reading, changes the fraction.
