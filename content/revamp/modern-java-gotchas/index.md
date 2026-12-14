---
title: "Java Gotchas III: Puzzlers on Lambdas, Streams, Records and Concurrency (Practice)"
slug: "modern-java-gotchas"
date: "2026-12-14"
updated: "2026-12-14"
description: "A predict-the-output checkpoint on modern Java: lambda capture and overloads, comparators that lie, one-shot streams and collection traps, records with mutable parts, pattern dominance, a counter that loses updates and a transfer that deadlocks. Every answer gives the rule and links the chapter that teaches it."
tags: [java, puzzles, gotchas, interview-preparation, practice, lambdas, streams, records, concurrency, deadlock]
series: "Java"
series_order: 80
teaches: [modern-java-puzzlers]
mentions: [effectively-final-capture, lambda-this-and-scope, method-references, lambda-overload-resolution, void-and-value-compatibility, checked-exceptions-in-lambdas, comparator-subtraction-overflow, consistent-with-equals, reversed-inference-trap, one-shot-streams, stream-debugging-with-peek, tomap-key-collisions, optional-anti-patterns, removeif-and-replaceall, iterators-and-fail-fast, collection-factories, stream-anti-pattern-gallery, records-with-mutable-components, record-equality-semantics, equals-hashcode-contract, pattern-dominance, pattern-matching-switch, volatile-in-java, atomic-variables-and-cas, java-memory-model-happens-before, race-condition, lock-ordering, deadlock-definition]
prerequisites: [java-gotchas, java-gotchas-objects-and-exceptions, introduction-to-functional-programming-in-java, comparators-the-functional-way, stream-anti-patterns, java-records, multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism]
merged_from: []
---

The first two puzzle sets, on [expressions, types, strings and boxing](/java-gotchas) and on [classes, initialization and exceptions](/java-gotchas-objects-and-exceptions), tested the core language. This set tests what arrived from Java 8 onward: lambdas and method references, comparators built from functions, streams, records and pattern matching. It ends with the two concurrency mistakes that interviewers ask about most often, a counter that loses updates and two threads that wait for each other forever.

Each section holds one short program or a list of short items. Predict the output, open the output box to check, and then read the solution, which gives the rule and links the chapter that teaches it. Nothing here is new material, so when a solution feels unfamiliar, the link leads to the full explanation.

## Five questions for modern Java code {#method}

The puzzles in this chapter look different from each other, but almost every one of them turns on one of five questions.

1. **When does this code run?** A lambda body runs when someone calls the method of its functional interface, which may happen later, many times or never. A stream does nothing until a terminal operation starts it, and the terminal operation may skip work it can do without.
2. **What did the lambda capture?** A lambda copies the values of the local variables it uses, which is why they must be effectively final. It reads fields through `this`, so it sees later changes to them. A bound method reference such as `name::toUpperCase` evaluates its receiver once, when the reference is created.
3. **What is the target type?** A lambda has no type of its own. The variable, parameter or cast it appears in decides which functional interface it implements, and an overloaded method offers the compiler several targets to choose from.
4. **Who else holds a reference?** A record, a set or a sorted collection is only as stable as the objects inside it. Changing an object after handing it over changes it for every holder.
5. **Which thread sees what?** A read-modify-write such as `count++` is several steps, and two threads can interleave them. `volatile` makes writes visible to other threads, but it cannot turn several steps into one indivisible step.

## Lambdas and what they capture {#capture-puzzles}

The first program tests [capture](/introduction-to-functional-programming-in-java#capture) and [the meaning of this inside a lambda](/lambda-expressions-in-depth#this-and-scope). Predict the three lines.

```java title="CapturePuzzles.java"
import java.util.ArrayList;
import java.util.List;
import java.util.function.Supplier;

public class CapturePuzzles {
    private String name = "ada";

    void run() {
        List<Supplier<Integer>> tens = new ArrayList<>();
        for (int n : List.of(1, 2, 3)) {
            tens.add(() -> n * 10);
        }
        System.out.println("A " + tens.get(0).get() + " " + tens.get(2).get());

        Supplier<Object> lambda = () -> this;
        Supplier<Object> anonymous = new Supplier<>() {
            public Object get() { return this; }
        };
        System.out.println("B " + (lambda.get() == this) + " " + (anonymous.get() == this));

        Supplier<String> reference = name::toUpperCase;
        Supplier<String> call = () -> name.toUpperCase();
        name = "grace";
        System.out.println("C " + reference.get() + " " + call.get());
    }

    public static void main(String[] args) {
        new CapturePuzzles().run();
    }
}
```

<details><summary>Output</summary>

```text output-of="CapturePuzzles"
A 10 30
B true false
C ADA GRACE
```

</details>

> [!SOLUTION] Show solution
> 1. **A prints `10 30`.** An enhanced `for` loop declares a fresh variable `n` for every iteration, and nothing assigns to it afterwards, so each `n` is effectively final. Each lambda captures its own copy, 1, 2 or 3, when it is created, and `get()` multiplies that copy by 10 later. A classic counting loop is different: it has one variable `i` that `i++` keeps changing, so a lambda may not capture it (item 1 of the next list).
> 2. **B prints `true false`.** A lambda body is not a class body: names and `this` inside it mean exactly what they mean in the surrounding code, so `this` is the `CapturePuzzles` object whose `run` method created the lambda. An anonymous class is a class of its own, and `this` in its method is the anonymous object. (The diamond `new Supplier<>() { ... }` on an anonymous class compiles since Java 9.)
> 3. **C prints `ADA GRACE`.** `name::toUpperCase` is a bound method reference. Java evaluates the receiver `name` when the reference is created, keeps that string, `"ada"`, and calls `toUpperCase` on it whenever `get` runs. The lambda instead reads the field each time it runs, through `this`, so it sees `"grace"` (Figure 1). Assigning the field after the lambda exists is allowed: the lambda captured `this`, and `this` never changes. See [method references](/java-method-references#four-kinds) for the four kinds of reference and [when each one evaluates its receiver](/java-method-references#eager-receiver).

![Two columns, one for the method reference and one for the lambda, followed through three steps. At creation time the method reference stores the string "ada" itself, while the lambda stores only the reference this, which points to the object whose field name holds "ada". Then name is set to "grace", which changes the field but not the stored string. At call time the method reference calls toUpperCase on "ada" and returns ADA, and the lambda reads the field through this and returns GRACE.](figures/capture-timeline.svg)

*Figure 1. A bound method reference stores its receiver when it is created; a lambda reads the field when it runs.*

**Does it compile?** Each item is the body of `main` in a class of its own, with the imports it needs. Decide which compile, and say why the others do not.

1. A classic loop `for (int i = 0; i < 3; i++)` whose body is `tasks.add(() -> i);`.
2. `int x = 1;` followed by the lambda `x -> x + 1` assigned to a `Function<Integer, Integer>`.
3. A `Runnable` written as `() -> log.add("done")`, where `log` is a `List<String>`.
4. `Runnable answer = () -> 42;`
5. The lambda `() -> System.out.println("run")` assigned to an `Object` variable.
6. `var length = (String s) -> s.length();`
7. A `Function<Path, String>` written as `path -> Files.readString(path)`.

<details><summary>javac's verdicts</summary>

```text output-of="compile_puzzles"
Puzzle1.java:9: error: local variables referenced from a lambda expression must be final or effectively final
Puzzle2.java:6: error: variable x is already defined in method main(String[])
Puzzle3.java compiles
Puzzle4.java:3: error: incompatible types: lambda body is not compatible with a void functional interface
Puzzle5.java:3: error: incompatible types: Object is not a functional interface
Puzzle6.java:3: error: cannot infer type for local variable length
Puzzle7.java:7: error: unreported exception IOException; must be caught or declared to be thrown
```

</details>

> [!SOLUTION] Show solution
> 1. **Fails.** `i++` assigns to `i` on every pass, so `i` is not effectively final, and javac rejects the capture. Copy the value into a local declared inside the body, `int index = i;`, and capture `index`, which is a new effectively final variable on every pass.
> 2. **Fails.** A lambda's parameters live in the same scope as the code around the lambda, so they may not reuse the name of a local variable that is already there. An anonymous class could shadow `x`; a lambda cannot ([scope and shadowing](/lambda-expressions-in-depth#this-and-scope)).
> 3. **Compiles.** `log.add` returns a `boolean`, but a method call can stand alone as a statement, so the lambda is compatible with the `void` method `run` and the result is thrown away ([void compatibility](/lambda-expressions-in-depth#void-compatibility)).
> 4. **Fails.** `42` cannot stand alone as a statement, so a lambda whose body is `42` fits only a method that returns a value. `Supplier<Integer> answer = () -> 42;` compiles.
> 5. **Fails.** A lambda needs a functional interface as its target, and `Object` is not one. A cast gives it a target: `(Runnable) () -> ...` compiles and can then be stored in the `Object` variable.
> 6. **Fails.** `var` takes its type from the initializer, and a lambda gets its type from the declared type of the variable. Here each waits for the other, so javac reports that it cannot infer the type ([target typing](/introduction-to-functional-programming-in-java#target-typing)).
> 7. **Fails.** `Files.readString` throws the checked `IOException`, and `Function.apply` declares no checked exceptions, so the lambda may not throw it. [Checked exceptions and lambdas](/checked-exceptions-and-lambdas) compares the ways out, from `UncheckedIOException` to result types.

> [!DEEPER] Going deeper
> A lambda captures the value of a local variable, copied into the object that represents the lambda when that object is created. The lambda may run much later, even on another thread after the method that declared the variable has returned. If the variable could still change, the copy and the original would disagree; requiring effectively final variables makes the copy indistinguishable from the original. Fields are not copied, because the lambda reaches them through `this`, which is why fields bring back the usual problems of shared mutable state. The same reasoning explains two common workarounds. An `AtomicInteger` or a one-element array `int[] total = {0}` can be captured because the reference never changes while the object it points to does. The atomic is safe to update from several threads; the array is not, and in a parallel stream its updates are lost. Either one usually signals that the code wants a reduction such as `sum()` or `count()` instead.

<Quiz id="q1" />

## Lambdas and overloaded methods {#overload-puzzles}

`ExecutorService.submit` is overloaded. `submit(Runnable)` returns a `Future<?>`, and `submit(Callable<T>)` returns a `Future<T>`. `Runnable.run` returns nothing and declares no checked exceptions; `Callable.call` returns a value and may throw any `Exception`. The three calls below run on a single-thread executor opened in a try-with-resources statement (an `ExecutorService` is `AutoCloseable` since Java 19). Afterwards the program calls `get()` on each future, prints the second result, and for the third catches the `ExecutionException` and prints `failed: ` followed by the message of its cause. Which overload does each call choose, and what is printed?

```java id="submit"
            Future<?> ran = pool.submit(() -> System.out.println("hi"));
            Future<String> called = pool.submit(() -> "a value");
            Future<Object> failing = pool.submit(() -> {
                throw new Exception("checked exceptions are fine here");
            });
```

<details><summary>Output</summary>

```text id="submit-out" output-of="overloads"
hi
a value
failed: checked exceptions are fine here
```

</details>

> [!SOLUTION] Show solution
> 1. **The first call chooses `Runnable`.** Its body is a `void` method call. That fits `run`, which returns nothing; it could fit `call` only if it produced a value, which it does not. The task prints `hi` when the pool runs it.
> 2. **The second call chooses `Callable`.** The body `"a value"` is an expression that cannot stand alone as a statement, so it fits only a method that returns a value. The future is a `Future<String>`, and `get()` returns `a value`.
> 3. **The third call chooses `Callable`.** A body that only throws never completes normally, so it is compatible with both interfaces. In such a tie the compiler prefers the overload whose functional interface returns a value, provided the lambda is explicitly typed, and a lambda with no parameters counts as explicitly typed. The choice is lucky, because `Runnable.run` could not throw the checked `Exception`. The exception travels inside the future, and `get()` rethrows it wrapped in an `ExecutionException`, which the program unwraps to print `failed: checked exceptions are fine here`.
> 4. **The preference needs explicit types.** With two overloads `process(Function<String, Integer>)` and `process(Consumer<String>)`, the call `process((String s) -> s.length())` picks the `Function`, because the compiler can check the body against both targets before it chooses. The same call with an inferred parameter, `process(s -> s.length())`, does not compile (the box below), because the type of `s` would depend on the overload being chosen. Two overloads of the same shape, such as `run(Supplier<String>)` and `run(Callable<String>)`, make even `run(() -> "x")` ambiguous. A cast settles a single call, but the real fix belongs to the API designer: methods that take functional interfaces of the same shape should have different names ([lambdas and overloads](/lambda-expressions-in-depth#overloads)).

<details><summary>The call with an inferred parameter type</summary>

```java id="implicit"
        process(s -> s.length());            // implicitly typed
```

```text id="implicit-err" output-of="implicit-ambiguous"
ImplicitAmbiguous.java:14: error: reference to process is ambiguous
        process(s -> s.length());            // implicitly typed
        ^
  both method process(Function<String,Integer>) in ImplicitAmbiguous and method process(Consumer<String>) in ImplicitAmbiguous match
```

</details>

<Quiz id="q2" />

## Comparators that lie {#comparator-puzzles}

These three puzzles come from [the three classic comparator bugs](/comparators-the-functional-way#bugs). First, a `TreeSet` ordered by string length receives five words. What does `byLength` contain afterwards?

```java id="treeset"
        TreeSet<String> byLength =
                new TreeSet<>(Comparator.comparingInt(String::length));
        byLength.addAll(
                List.of("map", "fold", "zip", "lambda", "flat"));
```

Second, take the five people of the comparator chapter: Grace Hopper, Ada Lovelace, Alan Turing, Edward Hopper and Barbara Liskov, in that order, where `toString` prints the first name and then the last. Predict the order that each comparator gives.

```java id="scope"
        Comparator<Person> wrong = Comparator.comparing(Person::last)
                .thenComparing(Person::first)
                .reversed();
        Comparator<Person> right = Comparator.comparing(Person::last)
                .thenComparing(Person::first,
                               Comparator.reverseOrder());
```

Third, the list 5, `Integer.MIN_VALUE`, 0, `Integer.MAX_VALUE`, -5 is sorted twice, once with the comparator `(a, b) -> a - b` and once with `Integer::compare`. Do the two sorts agree?

<details><summary>Output</summary>

The `TreeSet` program prints `byLength` and then, on its second line, a set built from the same words with a tie-breaker added:

```text id="treeset-out" output-of="equals-consistency"
[map, fold, lambda]
[map, zip, flat, fold, lambda]
```

The two comparators of the second puzzle, used to sort the five people:

```text id="scope-out" output-of="reversed-scope"
[Alan Turing, Ada Lovelace, Barbara Liskov, Grace Hopper, Edward Hopper]
[Grace Hopper, Edward Hopper, Barbara Liskov, Ada Lovelace, Alan Turing]
```

The two comparators of the third puzzle and the two sorted lists:

```java id="bug"
        Comparator<Integer> broken = (a, b) -> a - b;   // overflows!
        Comparator<Integer> correct = Integer::compare;
```

```text id="bug-out" output-of="subtraction-bug"
broken:  [0, 5, 2147483647, -2147483648, -5]
correct: [-2147483648, -5, 0, 5, 2147483647]
```

</details>

> [!SOLUTION] Show solution
> 1. **`byLength` is `[map, fold, lambda]`.** A `TreeSet` decides membership with its comparator alone and never calls `equals`. `zip` has the same length as `map`, so the comparator returns 0, the set treats `zip` as a duplicate and `add` returns false; `flat` loses to `fold` the same way (Figure 2). A comparator that ignores part of the data is *inconsistent with equals*. Adding a tie-breaker, here `thenComparing` with `Comparator.naturalOrder()`, makes the order total and keeps all five words, which is the second output line.
> 2. **`reversed()` reverses the whole chain it is called on.** The first comparator therefore sorts last names in descending order (Turing, Lovelace, Liskov, Hopper) and also first names in descending order, which puts Grace Hopper before Edward Hopper. The two-argument `thenComparing(key, comparator)` reverses only the first names, giving Grace Hopper, Edward Hopper, Barbara Liskov, Ada Lovelace, Alan Turing ([the scope of reversed](/comparators-the-functional-way#reversed)).
> 3. **No.** An `int` holds values from $-2^{31}$ to $2^{31} - 1$, and subtraction wraps around modulo $2^{32}$. Comparing 0 with `MIN_VALUE` computes
>
>    $$
>    \begin{aligned}
>    0 - (-2^{31}) &= 2^{31}\\
>    &\equiv -2^{31} \pmod{2^{32}},
>    \end{aligned}
>    $$
>
>    a negative result, so the broken comparator says that 0 comes before the smallest `int`. In the same way `MAX_VALUE - MIN_VALUE` is $2^{32} - 1$, which wraps to $-1$, so the largest value "comes before" the smallest. Such a comparator is no order at all (it is not transitive), so the exact output depends on the sorting algorithm, and on longer lists `List.sort` may throw an `IllegalArgumentException` whose message says that the comparison method violates its general contract. `Integer.compare` and `Comparator.comparingInt` never subtract ([comparing by subtraction](/comparators-the-functional-way#subtraction)).

![Five words enter a TreeSet ordered by length, one after another. map (length 3) is added. fold (length 4) is added. zip (length 3) compares equal to map, so it is rejected. lambda (length 6) is added. flat (length 4) compares equal to fold, so it is rejected. The set ends as map, fold, lambda.](figures/treeset-length.svg)

*Figure 2. A `TreeSet` keeps one element per comparator value, so words with equal lengths are lost.*

> [!DEEPER] Going deeper
> The comparator chapter lists a fourth trap that fails silently: [changing a key inside a sorted collection](/comparators-the-functional-way#mutable-keys). A `TreeSet` places an element when it is added and never looks at it again, so changing the field the comparator reads leaves the element in a position that its new value contradicts, and later lookups walk past it. The records section below shows the same failure in a `HashSet`, where the hash code plays the part of the key. The rule for both is the same: treat whatever a collection uses to place an element as immutable while the element is inside.

<Quiz id="q3" />

## Streams and collections {#stream-puzzles}

This program tests [one-shot streams](/do-you-know-java-streams#one-shot), [real work done in peek](/stream-anti-patterns#peek), [toMap and duplicate keys](/collectors-in-depth#tomap), `Optional.get` and two collection traps. The helper `attempt` runs an action and prints either `no exception` or the exception that escaped. Predict all eight lines.

```java title="StreamPuzzles.java"
import java.util.*;
import java.util.stream.*;

public class StreamPuzzles {
    static void attempt(String label, Runnable action) {
        try { action.run(); System.out.println(label + " no exception"); }
        catch (RuntimeException e) { System.out.println(label + " " + e); }
    }

    public static void main(String[] args) {
        List<String> words = List.of("map", "fold", "zip", "flat");
        Stream<String> longOnes = words.stream().filter(w -> w.length() > 3);
        System.out.println("A " + longOnes.count());
        attempt("B", () -> longOnes.count());
        int[] letters = {0};
        long n = words.stream().peek(w -> letters[0] += w.length()).count();
        System.out.println("C " + n + " " + letters[0]);
        attempt("D", () -> words.stream().collect(Collectors.toMap(String::length, w -> w)));
        Optional<String> q = words.stream().filter(w -> w.startsWith("q")).findFirst();
        attempt("E", () -> q.get());
        attempt("F", () -> Arrays.asList("map", "fold").removeIf(w -> w.length() > 3));
        List<String> shelf = new ArrayList<>(words);
        attempt("G", () -> shelf.forEach(w -> { if (w.equals("fold")) shelf.remove(w); }));
        System.out.println("H " + shelf);
    }
}
```

<details><summary>Output</summary>

```text output-of="StreamPuzzles"
A 2
B java.lang.IllegalStateException: stream has already been operated upon or closed
C 4 0
D java.lang.IllegalStateException: Duplicate key 3 (attempted merging values map and zip)
E java.util.NoSuchElementException: No value present
F java.lang.UnsupportedOperationException: remove
G java.util.ConcurrentModificationException
H [map, zip, flat]
```

</details>

> [!SOLUTION] Show solution
> 1. **A prints `2`.** Only `fold` and `flat` are longer than three letters.
> 2. **B throws `IllegalStateException`.** A stream is a one-shot pipeline: once a terminal operation has run, the stream is used up, and a second terminal operation on the same object fails. `longOnes` names a stream, which is easy to mistake for a collection. To run a pipeline twice, keep the list and call `stream()` again, or keep a `Supplier<Stream<String>>`.
> 3. **C prints `4 0`.** The source is a list of known size and nothing in the pipeline can change the number of elements, so `count()` takes the size from the source and skips the pipeline altogether, as the documentation of `Stream.count` allows since Java 9. The `peek` action never runs. Put a `filter` before `count` and the elements flow through `peek` again. `peek` exists for debugging, and real work hidden in it depends on what the library chooses to skip.
> 4. **D throws `IllegalStateException: Duplicate key 3`.** `toMap` without a merge function refuses two values for one key, and `map` and `zip` both have length 3. Pass a merge function such as `(a, b) -> a`, or group with `groupingBy` when every value should be kept. The message has named the key and both values since Java 9; in Java 8 it printed one of the values where the key should be.
> 5. **E throws `NoSuchElementException: No value present`.** No word starts with `q`, so the `Optional` is empty, and `get()` on an empty `Optional` throws. Java 10 added `orElseThrow()`, which does exactly the same but says in its name that it can throw. Prefer `orElse`, `orElseGet`, `map` or `ifPresent`, which handle both cases ([Optional done right](/optional-done-right)).
> 6. **F throws `UnsupportedOperationException`.** `Arrays.asList` returns a fixed-size list backed by the array: `set` works, but adding and removing do not. `removeIf` removes through the list's iterator, so it throws as soon as it finds a match, here `fold`. With no match it would return false and nothing would throw. `List.of` is stricter, as the quiz below asks ([removeIf](/functional-collections-api#bulk)).
> 7. **G throws `ConcurrentModificationException`.** `ArrayList.forEach` checks whether the list was structurally modified while it ran, and removing `fold` from inside the action is such a modification. The iterators of `ArrayList` are fail-fast in the same way. Write `shelf.removeIf(w -> w.equals("fold"))` instead ([changing a list while you loop over it](/functional-collections-api#modifying-while-iterating)).
> 8. **H prints `[map, zip, flat]`.** The exception only reports the modification. `fold` was removed before `forEach` noticed and stopped, and it stays removed.

> [!DEEPER] Going deeper
> The skipped `peek` in line C follows from stream flags. A list's spliterator reports `SIZED`, and `peek` and `map` keep that flag because they never change the number of elements, while `filter` and `flatMap` clear it. When the flag survives to `count()`, the size is known without traversal. The same freedom lets a pipeline skip `map` calls under `count()`, and it lets short-circuiting operations such as `findFirst` stop early. [Stream internals](/stream-internals#flags) shows the flags in the source. The practical rule does not depend on these details: a lambda passed to a stream should compute a value and change nothing, because the library decides how often, in what order and on which thread it runs.

<Quiz id="q4" />

## Five more from the anti-pattern gallery {#gallery-puzzles}

Each item below comes from [the stream anti-pattern gallery](/stream-anti-patterns). Every one of them computes the right answer, or seems to. Say what is wrong and what to write instead.

1. A test for a long word written as `filter(w -> w.length() > 6)` followed by `count() > 0`.
2. A pipeline that calls `sorted()` and then filters out most of the elements.
3. A `reduce` whose identity is `new ArrayList<Integer>()` and whose accumulator copies the list, adds one doubled element to the copy and returns it.
4. `filter(Optional::isPresent)` followed by `map(Optional::get)` on a stream of `Optional<Integer>`.
5. For every distinct word length, a second stream over the whole list that collects the words of that length into the value of a map.

> [!SOLUTION] Show solution
> 1. **It visits every element.** `count()` must look at the whole stream, while `anyMatch(w -> w.length() > 6)` stops at the first match and states the question directly ([counting to find out whether something exists](/stream-anti-patterns#count-exists)).
> 2. **It sorts elements that are thrown away.** The result is the same either way, but filtering first leaves fewer elements to sort. Put stateful and expensive operations as late as possible ([sorting before filtering](/stream-anti-patterns#sort-late)).
> 3. **It copies the list at every step.** For $n$ elements that is quadratic work, and a version that mutated the identity instead would be wrong in parallel, because every thread would share the one identity list. `reduce` is for immutable values; mutable containers belong in `collect`, and this particular pipeline is simply `map(x -> x * 2).toList()` ([building a collection with reduce](/stream-anti-patterns#reduce-list)).
> 4. **It takes two steps and keeps a `get` that could throw.** `flatMap(Optional::stream)`, available since Java 9, keeps the values that are present in one step, and no `get` is left to fail if someone later deletes the filter ([isPresent followed by get](/stream-anti-patterns#optional-get)).
> 5. **It streams the whole list once per key.** With $n$ words and $k$ distinct lengths that is $O(n \cdot k)$ work for what `groupingBy(String::length)` computes in a single pass. A stream over the same data nested inside another stream is almost always a grouping in disguise ([a stream inside a stream](/stream-anti-patterns#nested)).

<Quiz id="q5" />

## Records and patterns {#record-puzzles}

Records became a standard feature in Java 16, and pattern matching for `switch`, including guards written with `when`, in Java 21. This program tests what a record promises about its components and how a pattern `switch` picks a case. Predict the five lines.

```java title="RecordPuzzles.java"
import java.util.*;

public class RecordPuzzles {
    record Loan(String member, List<String> books) {}
    record Tag(String label, int[] codes) {}

    public static void main(String[] args) {
        List<String> books = new ArrayList<>(List.of("101"));
        Loan loan = new Loan("asha", books);
        books.add("102");
        System.out.println("A " + loan);
        System.out.println("B " + loan.equals(new Loan("asha", List.of("101", "102"))));
        Tag first = new Tag("new", new int[] {7});
        Tag second = new Tag("new", new int[] {7});
        System.out.println("C " + first.equals(second));
        Set<Loan> open = new HashSet<>(List.of(loan));
        books.add("103");
        System.out.println("D " + open.contains(loan) + " " + open.size());
        Object code = 42;
        String size = switch (code) {
            case Integer i when i > 40 -> "big";
            case Integer i -> "small";
            default -> "other";
        };
        System.out.println("E " + size);
    }
}
```

Then a sixth question: does the `switch` still compile if the two `Integer` cases change places, so that `case Integer i` comes first?

<details><summary>Output, and javac on the swapped cases</summary>

```text output-of="RecordPuzzles"
A Loan[member=asha, books=[101, 102]]
B true
C false
D false 1
E big
```

```text output-of="dominance"
Dominated.java:5: error: this case label is dominated by a preceding case label
            case Integer i when i > 40 -> "big";
                 ^
```

</details>

> [!SOLUTION] Show solution
> 1. **A prints `Loan[member=asha, books=[101, 102]]`.** The fields of a record are final, but a final field only fixes which object it refers to. The record holds the caller's `ArrayList`, and the caller added `"102"` through its own reference to that list. Records are shallowly immutable. A compact constructor that copies the list, `books = List.copyOf(books);`, cuts the link ([mutable components](/java-records#mutable)).
> 2. **B prints `true`.** A record's `equals` compares its components with their own `equals`, and `List.equals` compares elements in order whatever the list implementation is, so an `ArrayList` equals a `List.of` with the same elements.
> 3. **C prints `false`.** Arrays do not override `equals`, so the record compares the two array references, and two arrays with the same contents are still two objects. Override `equals`, `hashCode` and `toString` with the `Arrays` methods, or store a `List<Integer>` ([arrays in records](/java-records#arrays)).
> 4. **D prints `false 1`.** The `HashSet` put `loan` in the bucket chosen by its hash code at the moment it was added. Adding `"103"` changed the list's hash code, and with it the record's, so `contains` looks under the new hash code and finds nothing, although the very same object is still in the set and the size is still 1. `remove` fails in the same way. Elements of hash-based collections must keep their hash codes while they are inside ([mutable fields in equals and hashCode](/java-object-methods#mutable-keys)).
> 5. **E prints `big`.** A pattern `switch` tries its cases from top to bottom and takes the first one that matches, and 42 is an `Integer` greater than 40.
> 6. **The swapped version does not compile.** `case Integer i` matches every `Integer`, so a guarded `Integer` case after it could never be reached, and javac reports that it is dominated. A case must come before every case that matches all of its values; in practice, guarded and more specific cases come first ([pattern dominance](/switch-and-pattern-matching#dominance)). A related trap: a pattern `switch` on a `null` reference throws `NullPointerException` unless it has a [`case null`](/switch-and-pattern-matching#case-null).

<Quiz id="q6" />

## A volatile counter {#volatile-puzzle}

Two threads each call `visit()` once. `visits` is `volatile`, so every read sees the most recent write. The method spells `visits++` out in its three steps, and a `Phaser` makes both threads finish their read before either one writes. What does the program print?

```java title="LostUpdate.java"
import java.util.concurrent.Phaser;
import java.util.concurrent.atomic.AtomicInteger;

public class LostUpdate {
    static volatile int visits = 0;
    static final AtomicInteger atomicVisits = new AtomicInteger();
    static final Phaser bothHaveRead = new Phaser(2);

    static void visit() {
        int seen = visits;                     // visits++, step 1: read
        bothHaveRead.arriveAndAwaitAdvance();  // force the unlucky timing
        visits = seen + 1;                     // steps 2 and 3: add, write
        atomicVisits.incrementAndGet();        // one indivisible step
    }

    public static void main(String[] args) throws InterruptedException {
        Thread first = new Thread(LostUpdate::visit);
        Thread second = new Thread(LostUpdate::visit);
        first.start();
        second.start();
        first.join();
        second.join();
        System.out.println("volatile " + visits + ", atomic " + atomicVisits.get());
    }
}
```

<details><summary>Output</summary>

```text output-of="LostUpdate"
volatile 1, atomic 2
```

</details>

> [!SOLUTION] Show solution
> 1. **The program prints `volatile 1, atomic 2`.** Both threads read 0, both compute 1 and both write 1, so one of the two visits is lost (Figure 3). Each read did see the latest write, exactly as `volatile` promises; the problem is that another write came between a thread's read and its own write.
> 2. **`visits++` on a `volatile` field compiles to the same three steps.** Java gives a `volatile` field visibility and ordering: a write happens-before every later read of that field. It does not make a read-modify-write indivisible. The `Phaser` only forces the unlucky timing that a busy counter meets by chance; with millions of increments from several threads, the total usually comes out short and changes from run to run.
> 3. **`incrementAndGet` is one atomic step.** It performs the read, the add and the write as one indivisible operation, so no increment is lost. Depending on the processor, the JVM uses a single atomic add instruction or a compare-and-set that retries if another thread changed the value in between. `synchronized` around the increment works too, and `LongAdder` scales better when many threads count at once ([atomics](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#atomics)).
> 4. **`volatile` is the right tool when there is one writer,** such as a `volatile boolean running` flag that one thread sets and others read ([volatile and happens-before](/introduction-to-multithreading-in-java#volatile)).

![Two threads on a shared time axis, with the value of visits in a third column. The first thread reads 0, then the second thread reads 0, and both wait at the phaser. Then each writes the value it read plus one, so visits goes from 0 to 1 and stays at 1, and one increment is lost. Below, two incrementAndGet calls run as single steps and take the atomic counter from 0 to 1 to 2.](figures/lost-update.svg)

*Figure 3. Two read-add-write sequences interleaved: the second write overwrites the first, and one increment is lost.*

> [!DEEPER] Going deeper
> Visibility is the half of the problem that `volatile` does solve. Without it, a thread that loops on `while (!stopped)` may never see another thread set `stopped = true`, because the just-in-time compiler is allowed to read the field once and keep the value in a register. Declaring the flag `volatile`, or reading and writing it under the same lock, gives the write a happens-before edge to later reads. Atomicity needs more: a lock, or a hardware instruction such as an atomic add or a compare-and-set, which the `java.util.concurrent.atomic` classes use. The two properties are independent, which is why the interview question "is `volatile` enough for a counter?" has a short answer: only if one thread does all the writing.

<Quiz id="q7" />

## Two clerks, two accounts {#deadlock-puzzle}

The last program is the series' [bank transfer](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#deadlock). `transfer` locks the source account and then the destination account. Clerk 1 moves 100 from savings (account 1) to current (account 2), while clerk 2 moves 200 from current to savings; both accounts start with 500. A `CountDownLatch` makes each clerk take its first lock before either one asks for its second. The main thread then waits briefly, asks the JVM's `ThreadMXBean` which threads are deadlocked, prints their states sorted by name, and prints both balances. The threads are daemon threads, so the program can exit even if they never finish. What does it print?

```java id="transfer"
    static void transfer(Account from, Account to, int amount) {
        synchronized (from) {
            bothHoldOne.countDown();
            awaitQuietly();                 // each clerk now holds one lock
            synchronized (to) {
                from.balance -= amount;
                to.balance += amount;
            }
        }
    }
```

<details><summary>Full program</summary>

```java title="Transfer.java"
import java.lang.management.ManagementFactory;
import java.lang.management.ThreadInfo;
import java.lang.management.ThreadMXBean;
import java.util.Arrays;
import java.util.Comparator;
import java.util.concurrent.CountDownLatch;

public class Transfer {
    static final class Account {
        private final int id;
        private int balance;

        Account(int id, int balance) {
            this.id = id;
            this.balance = balance;
        }
    }

    static final CountDownLatch bothHoldOne = new CountDownLatch(2);

    static void transfer(Account from, Account to, int amount) {
        synchronized (from) {
            bothHoldOne.countDown();
            awaitQuietly();                 // each clerk now holds one lock
            synchronized (to) {
                from.balance -= amount;
                to.balance += amount;
            }
        }
    }

    static void awaitQuietly() {
        try {
            bothHoldOne.await();
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }

    public static void main(String[] args) throws InterruptedException {
        Account savings = new Account(1, 500);
        Account current = new Account(2, 500);
        Thread clerk1 = new Thread(() -> transfer(savings, current, 100), "clerk-1");
        Thread clerk2 = new Thread(() -> transfer(current, savings, 200), "clerk-2");
        clerk1.setDaemon(true);             // let the JVM exit although they are stuck
        clerk2.setDaemon(true);
        clerk1.start();
        clerk2.start();

        ThreadMXBean threads = ManagementFactory.getThreadMXBean();
        long[] stuck = null;
        for (int tries = 0; stuck == null && tries < 100; tries++) {
            clerk1.join(50);
            stuck = threads.findDeadlockedThreads();
        }
        ThreadInfo[] infos = threads.getThreadInfo(stuck);
        Arrays.sort(infos, Comparator.comparing(ThreadInfo::getThreadName));
        for (ThreadInfo info : infos) {
            System.out.println(info.getThreadName() + " " + info.getThreadState()
                    + ", waiting for a lock held by " + info.getLockOwnerName());
        }
        System.out.println("balances " + savings.balance + " and " + current.balance);
    }
}
```

</details>

<details><summary>Output</summary>

```text output-of="Transfer"
clerk-1 BLOCKED, waiting for a lock held by clerk-2
clerk-2 BLOCKED, waiting for a lock held by clerk-1
balances 500 and 500
```

</details>

> [!SOLUTION] Show solution
> 1. **Both clerks are `BLOCKED`, each waiting for the other, and the balances are still 500 and 500.** Clerk 1 holds the lock of savings and waits for current; clerk 2 holds the lock of current and waits for savings. Neither transfer completes, so no balance changes (Figure 4).
> 2. **All four conditions for deadlock hold.** A monitor admits one thread at a time (mutual exclusion), each clerk keeps its first lock while it waits for the second (hold and wait), the JVM never takes a monitor away from a thread (no preemption), and the waits form a cycle (circular wait). A thread blocked on `synchronized` cannot time out and cannot be interrupted, so without the daemon flags this program would never end ([deadlock](/deadlock#abba)).
> 3. **The latch makes the deadlock certain; real code deadlocks only when the timing is unlucky.** Without it, one clerk usually finishes both locks before the other starts, and the program works. That is why lock-order bugs pass tests and appear under load.
> 4. **The fix is one global lock order.** If every transfer locks the account with the smaller id first, both clerks start with savings. The second clerk then waits while holding nothing, the first finishes, and the balances end as $500 - 100 + 200 = 600$ and $500 + 100 - 200 = 400$ (the box below). Other fixes are `ReentrantLock.tryLock` with a timeout, which gives up and retries instead of waiting forever, or a single lock for all accounts, which is simple and serializes every transfer ([lock ordering](/synchronization-practice#lock-ordering)).

<details><summary>The transfer with ordered locks</summary>

```java title="OrderedTransfer.java"
public class OrderedTransfer {
    static final class Account {
        private final int id;
        private int balance;

        Account(int id, int balance) {
            this.id = id;
            this.balance = balance;
        }
    }

    static void transfer(Account from, Account to, int amount) {
        Account lower = from.id < to.id ? from : to;    // one global order:
        Account higher = from.id < to.id ? to : from;   // smaller id first
        synchronized (lower) {
            synchronized (higher) {
                from.balance -= amount;
                to.balance += amount;
            }
        }
    }

    public static void main(String[] args) throws InterruptedException {
        Account savings = new Account(1, 500);
        Account current = new Account(2, 500);
        Thread clerk1 = new Thread(() -> transfer(savings, current, 100), "clerk-1");
        Thread clerk2 = new Thread(() -> transfer(current, savings, 200), "clerk-2");
        clerk1.start();
        clerk2.start();
        clerk1.join();
        clerk2.join();
        System.out.println("balances " + savings.balance + " and " + current.balance);
    }
}
```

```text output-of="OrderedTransfer"
balances 600 and 400
```

</details>

![Top: a cycle of four boxes. Clerk 1 holds account 1 and waits for account 2, and clerk 2 holds account 2 and waits for account 1, which closes the cycle. Bottom: with ordered locks both clerks ask for account 1 first. Clerk 1 holds both accounts, and clerk 2 waits for account 1 while holding nothing, so there is no cycle.](figures/deadlock-cycle.svg)

*Figure 4. Opposite lock orders close a cycle of waits; one global order leaves the second clerk waiting with empty hands.*

> [!DEEPER] Going deeper
> A hung JVM tells you about its deadlock if you ask. [`jcmd <pid> Thread.print`](/java-toolbox#jcmd) (or the older `jstack <pid>`) prints every thread's stack and ends with a section headed "Found one Java-level deadlock", which names each thread, the lock it waits for and the thread that holds it. That is the same information `ThreadMXBean.findDeadlockedThreads` returned above, and it covers both `synchronized` monitors and `java.util.concurrent` locks such as `ReentrantLock`. Ordering by id needs a unique, stable key per lock; when two objects can have equal keys, the classic remedy is a third tie-breaking lock taken first.

<Quiz id="q8" />

**A last puzzle.** Three accounts, with ids 1, 2 and 3, and three clerks that transfer at the same time from 1 to 2, from 2 to 3 and from 3 to 1, each using the ordered `transfer`. Which lock does each clerk take first, and can the three of them deadlock?

> [!SOLUTION] Show solution
> 1. The clerk moving money from 1 to 2 locks 1 and then 2. The clerk moving from 2 to 3 locks 2 and then 3. The clerk moving from 3 to 1 locks 1 and then 3, because 1 is the smaller id even though it is the destination.
> 2. They cannot deadlock. Every clerk takes its locks in increasing order, so a clerk that waits is always waiting for a lock with a larger id than any lock it holds. A cycle of waits would have to lead from larger ids back to a smaller one somewhere, which never happens. At worst a clerk waits for another to finish.
> 3. Without the ordering, the three transfers lock 1, 2 and 3 first and then each waits for the next account, which closes a cycle through all three clerks. Ordering breaks circular wait however many accounts and threads take part.

The [refactoring katas](/refactoring-katas) that follow turn several of these traps around: each starts from legacy code and moves it, one tested step at a time, to the modern form these puzzles reward.
