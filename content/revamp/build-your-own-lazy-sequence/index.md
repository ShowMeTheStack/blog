---
title: "Build Your Own Lazy Sequence"
slug: "build-your-own-lazy-sequence"
date: "2026-12-14"
updated: "2026-12-14"
description: "A lazy list holds a value and a promise of the rest. This chapter builds one in Java, uses it for infinite sequences such as the primes, and compares it with chained iterators and with the push-based sink chain that the JDK's streams use."
tags: [java, streams, laziness, lazy-evaluation, call-by-need, infinite-sequences, iterator, sink, functional-programming]
series: "Java"
series_order: 36
teaches: [lazy-cons-list, iterator-based-pipeline, push-vs-pull-pipelines, infinite-sequences, call-by-need]
mentions: [laziness-and-short-circuiting, one-shot-streams, memoizing-supplier, strict-vs-lazy-evaluation, sink-chain, spliterator, property-based-testing, anonymous-classes, iterators-and-fail-fast, local-and-nested-records, java-memory-model-happens-before, boxing-cost-of-generic-functions]
prerequisites: [laziness-and-short-circuiting, intermediate-vs-terminal-ops, java-util-function, anonymous-classes]
merged_from: []
---

[Your first streams](/do-you-know-java-streams#laziness) showed laziness from the outside: a pipeline does nothing until a terminal operation asks for a result, elements travel through it one at a time, and it can stop early. This chapter looks at how that works from the inside, by building a lazy sequence in a little over a hundred lines of Java. We use it for two classic infinite computations, test it against the real `Stream`, and then compare it with two other designs for lazy pipelines: chained iterators, and the push-based chain of sinks that the JDK uses. You do not need any of this to use streams, but after building one yourself you can predict what a stream will compute and roughly what it will cost.

**Prerequisites:** [Your first streams](/do-you-know-java-streams) for pipelines and laziness, [functional interfaces](/java-functional-interfaces) for `Supplier`, `Function` and `Predicate`, and [anonymous classes](/packages-nested-classes-and-access-control-in-java#local-anonymous) and [iterators](/collections-in-java#iterators) for the second design.

## A list whose tail is a promise {#promise}

An ordinary linked list is a chain of cells. Each cell holds a value and a reference to the next cell, and the whole chain exists in memory before anyone reads it. A cell of a **lazy list** holds a value and a *promise* of the next cell: a function that produces the rest of the list when someone asks for it, and not before. In Java such a promise is a `Supplier<LazySeq<T>>`, a function without arguments whose `get()` returns the rest of the list.

![Two cells drawn as boxes split in two. The first cell holds the value 1 and a tail field; a solid arrow labelled evaluated leads from its tail to the second cell, which holds the value 2. The tail field of the second cell has a dashed arrow labelled promised that leads to a rounded box containing a lambda, the supplier that will build the third cell. A note under the drawing says that tail() runs the supplier once, keeps the cell it returns and drops the supplier.](figures/promise.svg)

*Figure 1. A lazy list after one tail has been read. The first tail is an evaluated cell; the second is still a promise.*

Here is the core of the class. The private constructor stores a head and a supplier, and `head()` returns the head or throws `NoSuchElementException` on the empty sequence. The whole class follows the listing.

```java id="lazyseq-core"
    private static final LazySeq<?> EMPTY = new LazySeq<>(null, null);

    private final T head;
    private Supplier<LazySeq<T>> tailSupplier;   // null once evaluated
    private LazySeq<T> tail;                     // the memoized tail

    @SuppressWarnings("unchecked")
    public static <T> LazySeq<T> empty() {
        return (LazySeq<T>) EMPTY;
    }

    public static <T> LazySeq<T> cons(T head,
                                      Supplier<LazySeq<T>> tail) {
        return new LazySeq<>(head, tail);
    }

    public boolean isEmpty() {
        return this == EMPTY;
    }

    public LazySeq<T> tail() {
        if (isEmpty()) {
            throw new NoSuchElementException("tail of empty sequence");
        }
        if (tailSupplier != null) {
            tail = tailSupplier.get();
            tailSupplier = null;                // let the lambda go
        }
        return tail;
    }
```

Two details matter.

First, `tail()` **memoizes** its result. The first call runs the supplier, keeps the cell it returns in the field `tail` and sets the supplier to `null`, so later calls return the stored cell and the lambda can be garbage-collected. A sequence that is read twice is therefore computed only once. Without memoization, every call of `tail()` would run its supplier again and rebuild everything after it. Evaluating an expression each time its value is used is called **call-by-name**. Evaluating it at most once, on first use, and remembering the value is called **call-by-need**, and a memoized promise like this tail is call-by-need.

Second, one empty sequence serves every element type. `EMPTY` is a `LazySeq<?>` with no head and no tail, `empty()` casts it to `LazySeq<T>`, and `isEmpty()` is an identity check with `==`. The cast is unchecked, but it is safe for the same reason as in `Collections.emptyList()`: the empty sequence holds no element that could have the wrong type, and `head()` refuses to return one.

**Building sequences.** Two factories create sequences. `of(1, 2, 3)` builds a finite sequence whose tails walk an array by index. `iterate(seed, next)` builds an infinite one: its head is `seed` and its tail is the promise `() -> iterate(next.apply(seed), next)`. A call such as `iterate(1, n -> n + 1)` allocates exactly one cell. The natural numbers then exist only as a head and a recipe for the rest, and each call of `tail()` turns one more step of the recipe into a cell. That is the whole trick behind infinite sequences: no code ever forces all the tails.

<details><summary>The full LazySeq class</summary>

```java id="lazyseq-full"
package vf.ch11;

import java.util.ArrayList;
import java.util.List;
import java.util.NoSuchElementException;
import java.util.function.BiFunction;
import java.util.function.Consumer;
import java.util.function.Function;
import java.util.function.Predicate;
import java.util.function.Supplier;
import java.util.function.UnaryOperator;

/** A pull-based, memoizing lazy sequence: its tail is a promise. */
public final class LazySeq<T> {

    private static final LazySeq<?> EMPTY = new LazySeq<>(null, null);

    private final T head;
    private Supplier<LazySeq<T>> tailSupplier;   // null once evaluated
    private LazySeq<T> tail;                     // the memoized tail

    private LazySeq(T head, Supplier<LazySeq<T>> tailSupplier) {
        this.head = head;
        this.tailSupplier = tailSupplier;
    }

    @SuppressWarnings("unchecked")
    public static <T> LazySeq<T> empty() {
        return (LazySeq<T>) EMPTY;
    }

    public static <T> LazySeq<T> cons(T head,
                                      Supplier<LazySeq<T>> tail) {
        return new LazySeq<>(head, tail);
    }

    public boolean isEmpty() {
        return this == EMPTY;
    }

    public T head() {
        if (isEmpty()) {
            throw new NoSuchElementException("head of empty sequence");
        }
        return head;
    }

    /** Computes the tail on first use and remembers it. */
    public LazySeq<T> tail() {
        if (isEmpty()) {
            throw new NoSuchElementException("tail of empty sequence");
        }
        if (tailSupplier != null) {
            tail = tailSupplier.get();
            tailSupplier = null;                // let the lambda go
        }
        return tail;
    }

    @SafeVarargs
    @SuppressWarnings("varargs")
    public static <T> LazySeq<T> of(T... values) {
        return fromIndex(values, 0);
    }

    private static <T> LazySeq<T> fromIndex(T[] values, int i) {
        return i == values.length ? empty()
                : cons(values[i], () -> fromIndex(values, i + 1));
    }

    public static <T> LazySeq<T> iterate(T seed,
                                         UnaryOperator<T> next) {
        return cons(seed, () -> iterate(next.apply(seed), next));
    }

    public <R> LazySeq<R> map(Function<? super T, ? extends R> f) {
        return isEmpty() ? empty()
                : cons(f.apply(head()), () -> tail().map(f));
    }

    public LazySeq<T> filter(Predicate<? super T> p) {
        LazySeq<T> s = this;
        while (!s.isEmpty() && !p.test(s.head())) {
            s = s.tail();                  // skip without recursion
        }
        if (s.isEmpty()) {
            return empty();
        }
        LazySeq<T> found = s;
        return cons(found.head(), () -> found.tail().filter(p));
    }

    public LazySeq<T> take(int n) {
        return n <= 0 || isEmpty() ? empty()
                : cons(head(), () -> tail().take(n - 1));
    }

    public LazySeq<T> takeWhile(Predicate<? super T> p) {
        return isEmpty() || !p.test(head()) ? empty()
                : cons(head(), () -> tail().takeWhile(p));
    }

    public void forEach(Consumer<? super T> action) {
        for (LazySeq<T> s = this; !s.isEmpty(); s = s.tail()) {
            action.accept(s.head());
        }
    }

    public <R> R foldLeft(R initial,
                          BiFunction<R, ? super T, R> f) {
        R acc = initial;
        for (LazySeq<T> s = this; !s.isEmpty(); s = s.tail()) {
            acc = f.apply(acc, s.head());
        }
        return acc;
    }

    public List<T> toList() {
        List<T> out = new ArrayList<>();
        forEach(out::add);
        return out;
    }
}
```

</details>

> [!DEEPER] Going deeper
> `tail()` is not thread-safe. If two threads call it at the same moment on a cell whose tail has not been computed, both can see a non-null supplier and both run it, so the work is done twice and the threads receive two different tail objects. Worse, the two plain writes in `tail()` may become visible to another thread in either order. A thread can see `tailSupplier == null` before it sees the new value of `tail`, and then it returns `null`. Declaring `tail()` `synchronized` fixes both problems at the cost of a lock on every call; a `volatile` field with double-checked locking pays for the lock only until the tail exists. [Laziness and memoization](/laziness-and-memoization#memoizing-supplier) builds such a thread-safe memoizing supplier, and [the threads chapter](/introduction-to-multithreading-in-java#happens-before) explains the happens-before rules behind it.
>
> Memoization also costs memory. Each cell keeps its evaluated tail alive, so a variable that refers to the first cell of a long sequence keeps every cell that has been forced reachable. Functional programmers call this *holding on to the head*. Code that walks a very long or infinite sequence should not keep a reference to the first cell longer than it needs one.

<Quiz id="q1" />

## Lazy operations {#operations}

Every operation returns a new sequence whose tail is, again, a promise:

```java id="lazyseq-ops"
    public <R> LazySeq<R> map(Function<? super T, ? extends R> f) {
        return isEmpty() ? empty()
                : cons(f.apply(head()), () -> tail().map(f));
    }

    public LazySeq<T> filter(Predicate<? super T> p) {
        LazySeq<T> s = this;
        while (!s.isEmpty() && !p.test(s.head())) {
            s = s.tail();                  // skip without recursion
        }
        if (s.isEmpty()) {
            return empty();
        }
        LazySeq<T> found = s;
        return cons(found.head(), () -> found.tail().filter(p));
    }

    public LazySeq<T> take(int n) {
        return n <= 0 || isEmpty() ? empty()
                : cons(head(), () -> tail().take(n - 1));
    }

    public LazySeq<T> takeWhile(Predicate<? super T> p) {
        return isEmpty() || !p.test(head()) ? empty()
                : cons(head(), () -> tail().takeWhile(p));
    }
```

`map` applies `f` to the head now and promises to map the tail later. `take(n)` copies the head and promises `take(n - 1)` of the tail, so after `n` cells it reaches the empty sequence even when the sequence it reads is infinite. `takeWhile(p)` ends at the first head that fails `p`. These two operations are how an infinite sequence becomes a finite one.

`filter` is different, because it cannot build a cell before it knows the cell's head. It must first find an element that passes the test, and it searches with a `while` loop. Only when the loop has found a match does it return a cell, whose tail promises to filter the rest, starting after the match. Two consequences follow. A call of `filter` does real work at once, up to the first match. And a filter that no element will ever pass, such as the naturals filtered by `n -> n < 0`, loops forever inside that call, because it can never build its first cell.

> [!WARNING] Recursion in lazy code
> The obvious recursive `filter` says: if the head passes, return a cell with it; otherwise return the filter of the tail. That version calls itself once for every element that fails the test. Filtering the naturals for multiples of 100,000 then makes one nested call for each of the 99,999 numbers before the first match, which overflows a default thread stack. Recursion suits lazy structures when each call builds one cell and returns, but a step that may skip an unbounded number of elements must use a loop. [Recursion, folds and trampolines](/recursion-folds-and-trampolines#trampolines) returns to this problem.

The program below puts the two versions side by side on a minimal lazy list of `int` values. The loop finds 100,000; the recursive version runs out of stack long before it gets there.

<details><summary>Full program: recursive and looping filter</summary>

```java title="NaiveFilter.java"
import java.util.function.IntPredicate;
import java.util.function.Supplier;

public class NaiveFilter {

    /** A minimal infinite lazy list of ints: a head and a memoized tail. */
    static final class Cell {
        final int head;
        private Supplier<Cell> next;
        private Cell tail;

        Cell(int head, Supplier<Cell> next) {
            this.head = head;
            this.next = next;
        }

        Cell tail() {
            if (next != null) {
                tail = next.get();
                next = null;
            }
            return tail;
        }
    }

    static Cell from(int n) {
        return new Cell(n, () -> from(n + 1));
    }

    // One nested call for every element that fails the test.
    static Cell filterRecursive(Cell s, IntPredicate p) {
        if (p.test(s.head)) {
            return new Cell(s.head, () -> filterRecursive(s.tail(), p));
        }
        return filterRecursive(s.tail(), p);
    }

    // Skips with a loop, as LazySeq.filter does.
    static Cell filterLoop(Cell s, IntPredicate p) {
        while (!p.test(s.head)) {
            s = s.tail();
        }
        Cell found = s;
        return new Cell(found.head, () -> filterLoop(found.tail(), p));
    }

    public static void main(String[] args) {
        IntPredicate multipleOf100k = n -> n % 100_000 == 0;
        System.out.println("loop: " + filterLoop(from(1), multipleOf100k).head);
        try {
            System.out.println("recursive: "
                    + filterRecursive(from(1), multipleOf100k).head);
        } catch (StackOverflowError e) {   // caught only to report it
            System.out.println("recursive: StackOverflowError");
        }
    }
}
```

```text id="naive-out" output-of="NaiveFilter.java"
loop: 100000
recursive: StackOverflowError
```

</details>

**Terminal operations** walk the sequence with a loop and force one tail per step. `forEach` passes every element to an action, `foldLeft(initial, f)` combines the elements from the left into an accumulator, and `toList` collects them into an `ArrayList` (all three are in the full class above). Their loops drive the whole evaluation: every promise in the chain runs because some terminal operation called `tail()`. On an infinite sequence they never finish, so they come after `take` or `takeWhile`.

<Quiz id="q2" />

## Laziness in action {#in-action}

With these pieces, infinite computations become ordinary code. The program below squares the odd natural numbers and counts how many times the squaring function runs. The counter is an `AtomicInteger` because a lambda cannot assign a local variable of the enclosing method (the locals it captures must be [effectively final](/packages-nested-classes-and-access-control-in-java#capture)), but it may call a method on an object it captured.

```java id="lazydemo"
package vf.ch11;

import java.util.concurrent.atomic.AtomicInteger;

public class LazyDemo {

    public static void main(String[] args) {
        AtomicInteger computed = new AtomicInteger();
        LazySeq<Integer> naturals = LazySeq.iterate(1, n -> n + 1);

        LazySeq<Integer> squaresOfOdds = naturals
                .filter(n -> n % 2 == 1)
                .map(n -> {
                    computed.incrementAndGet();
                    return n * n;
                });
        System.out.println("computed so far: " + computed.get());
        System.out.println(squaresOfOdds.take(5).toList());
        System.out.println("computed so far: " + computed.get());

        System.out.println(squaresOfOdds.take(5).toList());
        System.out.println("computed so far: " + computed.get());
    }
}
```

```text id="lazydemo-out" output-of="lazydemo"
computed so far: 1
[1, 9, 25, 49, 81]
computed so far: 6
[1, 9, 25, 49, 81]
computed so far: 6
```

The list is right, and the second traversal computed nothing new: every cell it visited had already been evaluated and memoized. The counts before it need a closer look. Before anything was taken, one square had already been computed, and after taking five, six had been.

The reason is that this design is lazy in the tail but strict in the head. `map` computes the head of its result when it creates the result, so `squaresOfOdds` already holds the square of 1 before `take` is called. Then `toList` walks `take(5)`. After it has added 81, the fifth element, it calls `tail()` once more to find out whether the sequence goes on. The tail of the last `take` cell is `tail().take(0)`, and computing `tail()` of the mapped cell for 81 builds the next mapped cell, whose head is the square of 11. Only then does `take(0)` return the empty sequence. To build that cell, the filter had to read the naturals up to 11.

![Four rows of numbers in boxes. Row one, the naturals forced by the search: 1 to 11. Row two, after filter, the odd numbers 1, 3, 5, 7, 9 and 11, each under its natural. Row three, after map, their squares 1, 9, 25, 49, 81 and 121; the counter runs once per box, six times. Row four, what take(5) returns: 1, 9, 25, 49 and 81. The box with 121 is highlighted: it was computed but is not returned.](figures/demo-trace.svg)

*Figure 2. The cells the first traversal builds. The last square is computed only to learn that the five-element sequence has ended.*

Two changes would bring the count down to five. A `take` that returns `cons(head(), LazySeq::empty)` when `n` is 1 never touches the tail of its last cell. A fully lazy design goes further and stores the head as a memoized promise as well, so that no element is computed until someone reads it. The JDK's streams avoid the question altogether, because they build no cells at all, as [the sink design](#sinks) shows.

**Problem.** Suppose `tail()` did not memoize: it ran the supplier on every call and kept nothing. What would the three counts printed by the program be?

> [!SOLUTION] Show solution
>
> 1. Creating `squaresOfOdds` computes the square of 1, as before, so the first count is 1.
> 2. In the first traversal, `toList` calls `tail()` once on each cell it visits, and each supplier calls `tail()` once on the cell below it. No tail is read twice, so memoization makes no difference yet and the second count is 6.
> 3. The second traversal builds new `take` cells over the same first mapped cell. Its head, 1, is stored, but every `tail()` call now runs its supplier again, and each supplier of a mapped cell calls `map` again. The squares of 3, 5, 7, 9 and 11 are computed a second time:
>
>    $$
>    6 + 5 = 11.
>    $$
>
> 4. The program prints 1, 6 and 11. That is call-by-name: the work is repeated on every reading. With memoization, call-by-need, the last count stays at 6.

<Quiz id="q3" />

## Infinite structures {#infinite}

Lazy sequences make some classic definitions almost literal. The sieve of Eratosthenes can be stated like this: the primes are 2, followed by the primes among the numbers that remain once the multiples of 2 are removed. The first number that remains, 3, is the next prime, its multiples are removed in turn, and so on. As a lazy sequence:

```java id="primes"
package vf.ch11;

public class Primes {

    static LazySeq<Integer> sieve(LazySeq<Integer> candidates) {
        int p = candidates.head();
        return LazySeq.cons(p, () -> sieve(
                candidates.tail().filter(n -> n % p != 0)));
    }

    public static void main(String[] args) {
        LazySeq<Integer> primes = sieve(LazySeq.iterate(2, n -> n + 1));
        System.out.println(primes.take(15).toList());

        record Pair(long a, long b) {}
        LazySeq<Long> fibonacci = LazySeq
                .iterate(new Pair(0, 1),
                         f -> new Pair(f.b(), f.a() + f.b()))
                .map(Pair::a);
        System.out.println(
                fibonacci.takeWhile(f -> f < 1_000).toList());
    }
}
```

```text id="primes-out" output-of="primes"
[2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47]
[0, 1, 1, 2, 3, 5, 8, 13, 21, 34, 55, 89, 144, 233, 377, 610, 987]
```

`sieve` receives candidates whose head is known to be prime. It returns a cell with that prime and promises to sieve the rest of the candidates after removing the prime's multiples. Each prime therefore adds one more `filter` to the chain that the remaining numbers pass through. In Figure 3, 4 is removed by the filter for 2, 9 by the filter for 3, and 25 survives the filters for 2 and 3 and is removed only by the filter for 5.

![A grid of the numbers 2 to 25 in four rows of six. The primes 2, 3, 5, 7, 11, 13, 17, 19 and 23 are filled in dark blue: each one starts a new filter. The even numbers from 4 to 24 are shaded grey, removed by the filter for 2; 9, 15 and 21 are shaded orange, removed by the filter for 3; 25 is shaded green, removed by the filter for 5.](figures/sieve.svg)

*Figure 3. Which filter removes each number. A composite number is removed by the filter of its smallest prime factor.*

**How an infinite sequence avoids running forever.** The candidates are all the integers from 2 upward, yet the program stops, because no code asks for more than a bounded number of tails. `take(15)` ends the walk after the fifteenth prime, and every tail beyond is a promise that nothing forces. Strictly, the program finds one prime more than it prints. For the same reason as the sixth square above, ending the walk forces the tail of the cell for 47, and the filters run until they find 53. Laziness only postpones work. A terminal operation on the whole infinite sequence, or a filter that no later element passes, still runs forever.

This sieve is famously not the real algorithm. The sieve of Eratosthenes crosses off multiples in an array, so each composite number is touched only by its prime factors. The lazy version tests each candidate against every smaller prime until one divides it, which is trial division, and a poor version of it: a prime is tested against every smaller prime, while ordinary trial division stops at the square root of the candidate. It slows down quickly as the primes grow.

Fibonacci numbers are a sequence of pairs: each pair $(a, b)$ is followed by $(b, a + b)$, starting from $(0, 1)$, and the first component of each pair is a Fibonacci number. A small local record `Pair` holds the two values. (A record is a compact class for a fixed group of values, standard since Java 16; [records](/java-records) get their own chapter.) `takeWhile` ends the sequence at the first value that is not below 1000, so the last number printed is 987. To learn that 987 is the last, `takeWhile` had to compute and test the next value, 1597.

<Quiz id="q4" />

## Testing against the real Stream {#testing}

A home-made sequence is useful only if it behaves like the stream operations it imitates. An example-based test checks a few inputs that someone picked by hand. A **property-based test** states a property that must hold for every input and lets a library generate many random inputs to try it on. The tests for `LazySeq` use the library jqwik, which tries each property up to 1000 times by default; when a parameter has fewer possible values than that, such as `k` from 1 to 5 below, jqwik tries each value once instead. AssertJ provides the assertions, and [testing modern Java](/testing-functional-java#jqwik) introduces both.

The central property says that for any list of integers `xs` and any limit `n` from 0 to 20, filtering for multiples of three, doubling and taking `n` elements gives the same list with `LazySeq` as with `Stream`. The real stream acts as a reference implementation, an *oracle*, for the home-made one.

<details><summary>The property test</summary>

```java id="props-agree"
    @Property
    void agreesWithStreams(@ForAll List<Integer> xs,
                           @ForAll @IntRange(max = 20) int n) {
        assertThat(seq(xs).filter(x -> x % 3 == 0).map(x -> x * 2)
                          .take(n).toList())
                .isEqualTo(xs.stream().filter(x -> x % 3 == 0)
                          .map(x -> x * 2).limit(n).toList());
    }
```

</details>

Two more properties complete the test class. `foldLeft` with addition must give the same sum as the stream, and filtering the naturals for multiples of 100,000 and taking `k` of them, for `k` from 1 to 5, must return `k` elements without overflowing the stack. The last property is the recursion pitfall above, written down so that it cannot come back. Together they give much more confidence than a handful of examples. They check the values, though, and leave the amount of work unchecked. A version of `LazySeq` that computed everything eagerly would pass the first two properties, which is why the counter in the previous section is a test of a different kind.

## A second design: chained iterators {#iterators}

A lazy list builds a cell for every element. A second design builds nothing per element: each operation wraps the `Iterator` of the stage before it and does its work inside `hasNext()` and `next()`. `map` is easy. Its `hasNext()` asks the input, and its `next()` returns `f.apply(in.next())`.

`filter` is harder, because `hasNext()` cannot answer without looking ahead for a matching element, and the element it finds must be kept for the following call of `next()`:

```java id="iter-filter"
    static <T> Iterator<T> filter(Iterator<T> in, Predicate<T> p) {
        return new Iterator<>() {
            private T next;
            private boolean ready;

            public boolean hasNext() {
                while (!ready && in.hasNext()) {
                    T candidate = in.next();
                    if (p.test(candidate)) {
                        next = candidate;
                        ready = true;
                    }
                }
                return ready;
            }

            public T next() {
                if (!hasNext()) {
                    throw new NoSuchElementException();
                }
                ready = false;
                return next;
            }
        };
    }
```

The two fields make the iterator a small state machine. `ready` says whether `next` holds an element that has been found but not yet returned. `hasNext()` searches only when nothing is ready, so calling it twice in a row does not skip an element, and `next()` calls `hasNext()` itself, so a caller may call `next()` without asking first. Both rules belong to the `Iterator` contract, and breaking them is the classic mistake in hand-written iterators. The anonymous class uses the diamond, `new Iterator<>()`, which anonymous classes allow since Java 9.

The full program wraps the iterator of the words one, two, three and four first in a filter for words longer than three letters and then in a map to upper case. Draining the result prints THREE and FOUR.

<details><summary>Full program</summary>

```java id="iter-full"
package vf.ch11;

import java.util.Iterator;
import java.util.List;
import java.util.NoSuchElementException;
import java.util.function.Function;
import java.util.function.Predicate;

/** A second design: every operation wraps the previous Iterator. */
public class IteratorPipeline {

    static <T, R> Iterator<R> map(Iterator<T> in, Function<T, R> f) {
        return new Iterator<>() {
            public boolean hasNext() {
                return in.hasNext();
            }

            public R next() {
                return f.apply(in.next());
            }
        };
    }

    static <T> Iterator<T> filter(Iterator<T> in, Predicate<T> p) {
        return new Iterator<>() {
            private T next;
            private boolean ready;

            public boolean hasNext() {
                while (!ready && in.hasNext()) {
                    T candidate = in.next();
                    if (p.test(candidate)) {
                        next = candidate;
                        ready = true;
                    }
                }
                return ready;
            }

            public T next() {
                if (!hasNext()) {
                    throw new NoSuchElementException();
                }
                ready = false;
                return next;
            }
        };
    }

    public static void main(String[] args) {
        Iterator<String> words =
                List.of("one", "two", "three", "four").iterator();
        Iterator<String> result =
                map(filter(words, s -> s.length() > 3),
                    String::toUpperCase);
        while (result.hasNext()) {
            System.out.println(result.next());
        }
    }
}
```

```text id="iter-out" output-of="iterpipeline"
THREE
FOUR
```

</details>

This is a **pull** design. The consumer at the end asks for an element, and the request travels back up the chain to the source. The lazy list is a pull design too, with `tail()` as the request. The iterator chain allocates no cells, but every stage pays two calls per element, `hasNext()` and `next()`, and every stage that must remember something between calls becomes a state machine like `filter`. An iterator can also be drained only once. Guava's `Iterators` utilities work this way.

<Quiz id="q5" />

## A third design: pushing into sinks {#sinks}

The JDK chose the opposite direction. A **push** design connects the stages as a chain of consumers, called **sinks**, and lets the source push elements into the first one. Each stage does its work and passes the result on to the next sink:

```java id="push-sink"
    interface Sink<T> {
        void accept(T element);

        default boolean cancellationRequested() {
            return false;
        }
    }

    static <T> Sink<T> limit(long n, Sink<T> down) {
        return new Sink<>() {
            long seen;

            public void accept(T t) {
                if (seen++ < n) {
                    down.accept(t);
                }
            }

            public boolean cancellationRequested() {
                return seen >= n || down.cancellationRequested();
            }
        };
    }
```

`map` and `filter` are even shorter. The `accept` of `map` passes `f.apply(t)` downstream, and the `accept` of `filter` passes `t` on only when the predicate holds. There is no look-ahead, because a filter that rejects an element simply does nothing with it. Short-circuiting works backwards. A stage that has had enough, such as `limit`, answers `true` to `cancellationRequested()`, every stage above it forwards the question, and the source asks it before pushing each element.

The full program builds the chain filter, map, `limit(1)` into a list, and drives it with a loop over the words one, two, three and four that prints each word before pushing it. It prints push one, push two and push three, and then the list `[THREE]`. The word four is never pushed: once THREE had reached the list, the limit stage had seen as many elements as it wanted, so the source's next check found the cancellation request and left the loop.

<details><summary>Full program</summary>

```java id="push-full"
package vf.ch11;

import java.util.ArrayList;
import java.util.List;
import java.util.function.Function;
import java.util.function.Predicate;

/** A third design, like the JDK's: the source pushes into a chain. */
public class PushPipeline {

    interface Sink<T> {
        void accept(T element);

        default boolean cancellationRequested() {
            return false;
        }
    }

    static <T, R> Sink<T> map(Function<T, R> f, Sink<R> down) {
        return new Sink<>() {
            public void accept(T t) {
                down.accept(f.apply(t));
            }

            public boolean cancellationRequested() {
                return down.cancellationRequested();
            }
        };
    }

    static <T> Sink<T> filter(Predicate<T> p, Sink<T> down) {
        return new Sink<>() {
            public void accept(T t) {
                if (p.test(t)) {
                    down.accept(t);
                }
            }

            public boolean cancellationRequested() {
                return down.cancellationRequested();
            }
        };
    }

    static <T> Sink<T> limit(long n, Sink<T> down) {
        return new Sink<>() {
            long seen;

            public void accept(T t) {
                if (seen++ < n) {
                    down.accept(t);
                }
            }

            public boolean cancellationRequested() {
                return seen >= n || down.cancellationRequested();
            }
        };
    }

    public static void main(String[] args) {
        List<String> out = new ArrayList<>();
        Sink<String> chain = filter(s -> s.length() > 3,
                map(String::toUpperCase,
                    limit(1, out::add)));

        for (String s : List.of("one", "two", "three", "four")) {
            if (chain.cancellationRequested()) {
                break;                     // the source stops pushing
            }
            System.out.println("push " + s);
            chain.accept(s);
        }
        System.out.println(out);
    }
}
```

```text id="push-out" output-of="pushpipeline"
push one
push two
push three
[THREE]
```

</details>

![Two chains of four boxes. Top, pull: source, filter, map and a consumer loop. Arrows labelled hasNext() and next() run from the consumer back towards the source, and the elements come back from left to right. Bottom, push: a source loop, filter, map and limit. Arrows labelled accept(t) run from the source to the right, and a dashed arrow labelled cancellationRequested() runs back along the bottom from limit to the source.](figures/pull-push.svg)

*Figure 4. In a pull design the consumer drives; in a push design the source drives and listens for a request to stop.*

A source loop with one `accept` call per stage is easy for the JIT compiler to inline, and the JDK's pipelines check the cancellation flag only when they contain a short-circuiting operation; otherwise the source pushes every element in one tight loop. The real implementation, in [Inside java.util.stream](/stream-internals#sink-chain), has a `Sink` interface that extends `Consumer`, adds `accept` overloads for `int`, `long` and `double` for the primitive streams, and has two more methods, `begin(size)` before the first element and `end()` after the last. These let a stage such as `sorted` collect everything and push it downstream only at the end. Its source is a `Spliterator`, which can also split the input for parallel streams.

<Quiz id="q6" />

## Comparing the three designs {#comparison}

| | Lazy list | Chained iterators | Sinks (JDK) |
|---|---|---|---|
| Direction | pull | pull | push |
| Allocates per element | a cell and a lambda at every stage | nothing extra | nothing extra |
| Zip two sequences in step | easy | easy | hard: one side must be pulled |
| Can be read again | yes, memoized | no | no |
| Look-ahead in `filter` | a loop | a state machine | not needed |
| Short-circuiting | stop reading | stop reading | cancellation flag |
| Splitting for parallelism | no | no | through a `Spliterator` |

Push has a price too. A sink chain cannot read two sources in step, because each source wants to run its own loop, so code that zips two streams has to pull from one of them through `iterator()`. Turning a push pipeline back into a pull one, as `Stream.iterator()` does, needs a buffer for the elements that one push sends down at once.

The great strength of the lazy list is that it is a value. It can be shared, read again and passed around, and every reader sees the same elements. A stream can be traversed only once, and a second terminal operation on it throws `IllegalStateException`, as [your first streams](/do-you-know-java-streams#one-shot) showed. The weakness of the lazy list is the allocation of a cell and a lambda for every element at every stage of the pipeline. In a benchmark that summed the squares of the first multiples of three from an infinite source, the lazy list took about twice as long as the equivalent stream, and a plain loop was several times faster than both.

> [!REALRUN] On a real machine
> The benchmark wrote the same pipeline three ways and measured it with JMH on an Apple M3 Pro with JDK 25:
>
> ```java id="bench-three"
>     @Benchmark
>     public long lazySeq() {
>         return LazySeq.iterate(1L, x -> x + 1)
>                 .filter(x -> x % 3 == 0)
>                 .map(x -> x * x)
>                 .take(n)
>                 .foldLeft(0L, Long::sum);
>     }
>
>     @Benchmark
>     public long stream() {
>         return Stream.iterate(1L, x -> x + 1)
>                 .filter(x -> x % 3 == 0)
>                 .map(x -> x * x)
>                 .limit(n)
>                 .reduce(0L, Long::sum);
>     }
>
>     @Benchmark
>     public long loop() {
>         long sum = 0;
>         int taken = 0;
>         for (long x = 1; taken < n; x++) {
>             if (x % 3 == 0) {
>                 sum += x * x;
>                 taken++;
>             }
>         }
>         return sum;
>     }
> ```
>
> Average time per run in microseconds:
>
> | `n` | `LazySeq` | `Stream` | loop |
> |---|---|---|---|
> | 1,000 | 31.7 | 13.7 | 1.35 |
> | 100,000 | 2934 | 1372 | 161 |
>
> `LazySeq` took 2.3 and 2.1 times as long as `Stream`. Both box every element as a `Long`, but only `LazySeq` also allocates a cell and a capturing lambda per element in each of its stages: `iterate` builds one for every number, and `filter`, `map` and `take` build one more each for every multiple of three that gets through. The loop works on primitive `long` values and allocates nothing; the stream took 10.1 and 8.5 times as long as the loop. [Primitive streams](/primitive-streams#boxing) remove the boxing from stream code.

## Strict and lazy evaluation {#strict-lazy}

Java is a *strict* language: the arguments of a method are evaluated before the method runs. Haskell is *non-strict* by default: an expression is evaluated only when its value is needed, and GHC, its standard compiler, evaluates it at most once, which is call-by-need. Laziness separates what a computation is (all the primes) from how much of it you need (the first fifteen), which is a useful kind of modularity: `sieve` knows nothing about fifteen, and `take` knows nothing about primes.

Java offers laziness where you ask for it. A `Supplier` is an unevaluated expression, a memoized supplier such as the tail of `LazySeq` is call-by-need, and a stream is a lazy pipeline. The price is that the order and timing of evaluation become harder to see, which matters as soon as the code has side effects. `LazySeq.of` shows the danger. Its unforced tails read the array only when they are forced, so a program that builds a sequence from an array and then changes the array's second element before reading the sequence sees the new value. Streams over the JDK's collections and arrays behave the same way: a change to the source made after the pipeline is built but before the terminal operation starts is seen, and the rule of [*non-interference*](/stream-intermediate-operations#non-interference) forbids changing the source while the pipeline runs. Lambdas passed to lazy APIs should be pure for the same reason. [Laziness and memoization](/laziness-and-memoization#thunks) continues with thunks, lazy defaults and thread-safe memoization.

<Quiz id="q7" />

## Exercises: extending LazySeq {#exercises}

These exercises extend the three designs. The first two are good interview warm-ups.

- Add `drop(int n)`, `zip(LazySeq<U>, BiFunction)` and `append(Supplier<LazySeq<T>>)` to `LazySeq`, each with a property test against the equivalent stream code.
- Make the head lazy as well, by storing a memoized `Supplier<T>` for it, and show that `take(5)` of a mapped sequence now runs the function only five times.
- Add `flatMap`, and make sure it stays lazy when the inner sequences are infinite.
- Write `limit` and `skip` for the iterator design, and `skip` and `peek` for the sink design.
- Use `iterate` and `takeWhile` to produce the Collatz sequence of a number, and decide how to include the final 1.
- Make `tail()` thread-safe without taking a lock on every call once the tail has been computed.
- Add `sorted` to the sink design. Decide what `accept` must do, and what must happen at the end of the input; then compare your answer with the `begin` and `end` methods of the JDK's `Sink` in [Inside java.util.stream](/stream-internals#sink-chain).

The next chapter, [intermediate operations](/stream-intermediate-operations), returns to the real `Stream` and looks at each operation through the properties that this chapter has made visible: whether it keeps state, whether it can stop early, and what it does to the order of elements.
