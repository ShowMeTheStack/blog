---
title: "Immutability: Unmodifiable Views, Immutable Classes and Persistent Structures"
slug: "immutability-in-java"
date: "2026-12-14"
updated: "2026-12-14"
description: "An object that cannot change can be shared, cached and read from many threads without locks. This chapter separates unmodifiable views from immutable copies, explains the rules of List.of and copyOf, builds immutable classes with defensive copies and safe publication, and shows how persistent data structures make updates cheap."
tags: [java, immutability, collections, list-of, copyof, defensive-copy, safe-publication, java-time, persistent-data-structures]
series: "Java"
series_order: 47
teaches: [why-immutability, collection-factories, copyof-methods, designing-immutable-classes, defensive-copying, java-time-immutable-design, safe-publication, persistent-data-structures, immutable-and-unmodifiable-views]
mentions: [final-variables-methods-classes, string-immutability, java-memory-model-happens-before, volatile-in-java, tounmodifiable-collectors, stream-tolist-vs-collectors-tolist, java-time-local-types, records, withers, linked-list-vs-array]
prerequisites: [final-variables-methods-classes, java-memory-model-happens-before, stream-tolist-vs-collectors-tolist]
merged_from: []
---

The number 42 never becomes 43, and an `Integer` that holds 42 never does either. A `LocalDate` for 1 March stays 1 March, and the next day is a different `LocalDate` object. Values that cannot change are easy to reason about: what you checked about them once stays true, you can hand them to any method or thread, and nobody can change them behind your back. This chapter is about building objects and collections with that property in Java, and about the places where the language makes it harder than it should be.

The chapter starts with a bug that immutability prevents, then separates the several kinds of read-only collection in the JDK, designs an immutable class step by step, looks at what `final` guarantees to other threads, and ends with persistent data structures, which make immutable updates cheap. [Records](/java-records), two chapters on, automate most of the class design.

**Prerequisites:** [Classes and objects](/introduction-to-classes-objects-in-java#final) for `final` fields and variables, [Java threads](/introduction-to-multithreading-in-java#happens-before) for happens-before and `volatile`, and [terminal operations](/stream-terminal-operations#tolist) for `Stream.toList()`.

## An immutable-looking class that is not {#aliasing}

Here is a class that a reviewer might well call immutable. Its fields are `private` and `final`, it has no setters, and the class itself is `final`:

```java id="meeting"
    static final class Meeting {
        private final String title;
        private final Date start;           // final, but Date is not

        Meeting(String title, Date start) {
            this.title = title;
            this.start = start;
        }

        Date start() {
            return start;
        }

        @Override
        public String toString() {
            return title + " at " + start.toInstant();
        }
    }
```

A caller schedules a stand-up for 9:00 on 2 March, then reuses the same `Date` variable for the next day's review, which is a natural thing to do with a variable. Later, some code that only wanted to read the stand-up's start time calls `setTime(0)` on what the accessor returned:

```java id="bug"
    public static void main(String[] args) {
        Date when = Date.from(Instant.parse("2026-03-02T09:00:00Z"));
        Meeting standup = new Meeting("Stand-up", when);

        when.setTime(when.getTime() + 24 * 60 * 60 * 1000);
        Meeting review = new Meeting("Review", when);  // tomorrow
        System.out.println(standup);
        System.out.println(review);

        standup.start().setTime(0);         // through the accessor
        System.out.println(review);
    }
```

```text id="bug-out" output-of="aliasingbug"
Stand-up at 2026-03-03T09:00:00Z
Review at 2026-03-03T09:00:00Z
Review at 1970-01-01T00:00:00Z
```

The stand-up moved to 3 March together with the review, and a change made through the stand-up's accessor moved the review to time zero, which `Date` counts as midnight on 1 January 1970 (UTC). One `Date` object is shared by the caller's variable `when` and by the `start` field of both meetings, as Figure 1 shows. Two or more names for one mutable object are called **aliases**, and every change through one alias is seen through all the others.

![The variable when in main, the start field of the Stand-up meeting and the start field of the Review meeting are drawn as three boxes on the left. All three have arrows to a single Date object on the right. The Date first holds 2 March 9:00, then 3 March 9:00 after when.setTime, then time 0 after standup.start().setTime(0).](figures/aliasing.svg)

*Figure 1. Three references, one mutable Date. Every setTime call is visible through all three.*

The `final` keyword protected the reference stored in each field: `start` will always refer to the same `Date`. It says nothing about the object at the other end of the reference, and `Date` is mutable. No single line is wrong. The bug comes from the combination of lines that may be far apart in a large program, and this is what makes shared mutable state expensive.

An object whose observable state cannot change after construction is **immutable**. Immutability pays off in four ways.

- **Local reasoning.** An invariant checked once, in the constructor, holds for the life of the object. You never have to ask who else holds a reference.
- **Free sharing.** Immutable objects can be passed, returned, cached and stored in several places without copying. The JDK shares `String` literals, small `Integer` values and empty lists across a whole program for this reason.
- **Thread safety.** An object that cannot change cannot be seen half-changed. Any number of threads can read it without locks, which is why a [parallel stream](/parallel-streams#shared-state) is safe when its functions touch only immutable data.
- **Identity stops mattering.** For an immutable object only the value counts: two equal `LocalDate` objects are interchangeable. Such objects make safe map keys and set elements, because their hash codes cannot change while they sit in a hash table.

`String` is the classic example and a favourite interview question. Strings are immutable so that the JVM can share literals in the string pool, cache each string's hash code, and pass class names, file names and URLs to security checks without the risk that someone changes them after the check. The [strings chapter](/arrays-strings-and-stringbuilder-in-java#immutability) covers the pool and `StringBuilder`, the mutable companion used to build strings.

<Quiz id="q1" />

## Unmodifiable views and immutable copies {#views}

[The collections chapter](/collections-in-java#unmodifiable) fixed a leaking getter with a view and with a copy; this section explains how the two differ. Java's collection interfaces have no separate read-only types. Every `List` has an `add` method, and an implementation that does not support it throws `UnsupportedOperationException`; the Javadoc calls such methods optional operations. This design kept the number of interfaces small, but it means that "read-only" is a property of an object and cannot be seen in its type. There are several kinds of it.

The oldest is the **unmodifiable view**, returned by `Collections.unmodifiableList` and its siblings for sets, maps and the sorted, navigable and (since Java 21) sequenced types. It is a wrapper that rejects every mutator and forwards every read to the collection inside it. `List.copyOf`, added in Java 10, makes an **immutable copy** instead:

```java id="views"
    public static void main(String[] args) {
        List<String> source = new ArrayList<>(List.of("Ada", "Alan"));
        List<String> view = Collections.unmodifiableList(source);
        List<String> copy = List.copyOf(source);

        source.add("Grace");
        System.out.println("view: " + view);
        System.out.println("copy: " + copy);
    }
```

```text id="views-out" output-of="viewsvscopies"
view: [Ada, Alan, Grace]
copy: [Ada, Alan]
view.add: UnsupportedOperationException
```

The third line comes from a call to `view.add("Linus")` in the full program, which throws. Nobody can change the list through the view, but anyone who holds the original can change it behind the view, and the view shows the change. The copy is a snapshot whose contents were fixed at the moment of copying.

![Left: the variable source points to an ArrayList holding Ada, Alan and Grace. The variable view points to a wrapper box labelled unmodifiable view, which has an arrow to the same ArrayList. Right: the variable copy points to a separate unmodifiable list holding Ada and Alan, with no arrow to the ArrayList.](figures/views-vs-copies.svg)

*Figure 2. A view forwards to the list it wraps. A copy owns its own elements.*

A third kind is `Arrays.asList`, which returns a fixed-size list backed by the array. It rejects `add` and `remove` but allows `set`, and a `set` writes straight through to the array.

<details><summary>Arrays.asList writes through to the array</summary>

```java id="aslist"
        String[] array = {"x", "y"};
        List<String> fixedSize = Arrays.asList(array);
        fixedSize.set(0, "X");              // allowed: writes through
        System.out.println(Arrays.toString(array));
        try {
            fixedSize.add("z");             // size is fixed
        } catch (UnsupportedOperationException e) {
            System.out.println("add: UnsupportedOperationException");
        }
```

```text id="aslist-out" output-of="viewsvscopies"
[X, y]
add: UnsupportedOperationException
```

</details>

The table compares the five common ways to get a list. The column "live" says whether the list shows later changes to its source; the lists marked "no" there are copies. `unmodifiableList` is the method of `Collections`.

| List | Allows | Live |
|---|---|---|
| `new ArrayList<>(c)` | every change, nulls | no |
| `Arrays.asList(a)` | `set` only, nulls | yes |
| `unmodifiableList(l)` | no changes, nulls | yes |
| `stream.toList()` | no changes, nulls | no |
| `List.of`, `copyOf` | no changes, no nulls | no |

Each has its uses. A view fits a class that owns a mutable collection, keeps changing it, and wants to hand out a live read-only window on it. A copy fits whenever you want a value, something that will hold the same elements tomorrow.

> [!WARNING]
> Unmodifiable is a weaker promise than immutable. `Collections.unmodifiableList(list)` protects `list` only from the code that receives the view. If the caller keeps a reference to `list`, the view changes whenever the caller's list does, and a class that stores such a view in a field has the same aliasing bug as `Meeting`. Either copy, or make sure that nobody else can reach the wrapped list, which is what a collector finished with `Collections::unmodifiableMap` in `collectingAndThen` does in [the collectors chapter](/collectors-in-depth#mutability).

None of these kinds makes the elements immutable. A `List.of` of `Date` objects is a fixed sequence of mutable objects, and anyone can still call `setTime` on them. A collection is **deeply immutable** only if its elements are immutable too; otherwise it is only **shallowly immutable**.

<Quiz id="q2" />

## Collection factories: List.of, Set.of and Map.of {#factories}

Before Java 9, a small constant list needed `Arrays.asList`, a constant set needed a `HashSet` and several `add` calls, and a constant map needed a static initializer block. Java 9 (JEP 269) added static factory methods to the interfaces themselves: `List.of("Mon", "Tue", "Wed")`, `Set.of(2, 3, 5, 7)` and `Map.of("http", 80, "https", 443)`.

`List.of` and `Set.of` take any number of elements. `Map.of` takes up to ten key and value pairs as alternating arguments, through eleven overloads for zero to ten pairs, because Java cannot declare a variable number of pairs. For more pairs, `Map.ofEntries` takes any number of entries, which `Map.entry(key, value)` creates.

<details><summary>The factories in one program</summary>

```java id="factories"
package vf.ch22;

import java.util.List;
import java.util.Map;
import java.util.Set;

public class Factories {

    public static void main(String[] args) {
        List<String> days = List.of("Mon", "Tue", "Wed");
        Set<Integer> primes = Set.of(2, 3, 5, 7);
        Map<String, Integer> ports = Map.of("http", 80, "https", 443);
        Map<String, Integer> more = Map.ofEntries(
                Map.entry("ssh", 22),
                Map.entry("smtp", 25),
                Map.entry("dns", 53));

        System.out.println(days + " " + days.get(0));
        System.out.println(primes.contains(5) + " " + primes.size());
        System.out.println(ports.get("https") + " " + more.get("dns"));
    }
}
```

```text id="factories-out" output-of="factories"
[Mon, Tue, Wed] Mon
true 4
443 53
```

</details>

All the results are unmodifiable, and all of them follow three rules that surprise people the first time.

- **No nulls.** Elements, keys and values may not be `null`. The factories throw `NullPointerException` when given one, and so do the queries: `days.contains(null)` throws instead of returning `false`. The `List` and `Set` contracts allow this, and the implementation chose to fail loudly.
- **No duplicates.** `Set.of` and `Map.of` reject a duplicate element or key with `IllegalArgumentException` instead of silently keeping one, since a duplicate in a literal is almost always a typo. `Set.copyOf` does accept duplicates, because a source collection may legitimately contain them, and keeps one of each.
- **No promised order.** The iteration order of `Set.of` and `Map.of` is unspecified, and the JDK deliberately changes it from one run of the JVM to the next.

<details><summary>The first two rules in jshell</summary>

```text id="factories-jsh" output-of="factories-jsh"
jshell> List<String> days = List.of("Mon", "Tue", "Wed")
days ==> [Mon, Tue, Wed]

jshell> days.add("Thu")
|  Exception java.lang.UnsupportedOperationException

jshell> List.of("Mon", null)
|  Exception java.lang.NullPointerException

jshell> days.contains(null)
|  Exception java.lang.NullPointerException

jshell> Set.of("x", "y", "x")
|  Exception java.lang.IllegalArgumentException: duplicate element: x

jshell> Map.of("k", 1, "k", 2)
|  Exception java.lang.IllegalArgumentException: duplicate key: k
```

</details>

The third rule is easy to check. The program below starts 10 child JVMs, each of which prints the same eight-element `Set.of("a", ..., "h")`, and collects the distinct orders they print. Within one run the order is stable; across runs it varies.

<details><summary>Ten JVMs, one Set.of</summary>

```java id="order"
package vf.ch22;

import java.nio.file.Path;
import java.util.HashSet;
import java.util.Set;

public class IterationOrder {

    static final Set<String> LETTERS =
            Set.of("a", "b", "c", "d", "e", "f", "g", "h");

    public static void main(String[] args) throws Exception {
        if (args.length > 0) {              // child: print and exit
            System.out.print(LETTERS);
            return;
        }
        String java = Path.of(System.getProperty("java.home"),
                              "bin", "java").toString();
        String classpath = System.getProperty("java.class.path");
        Set<String> orders = new HashSet<>();
        for (int run = 0; run < 10; run++) {
            Process child = new ProcessBuilder(java, "-cp", classpath,
                    "vf.ch22.IterationOrder", "child").start();
            orders.add(new String(child.getInputStream()
                                       .readAllBytes()));
            child.waitFor();
        }
        System.out.println("10 runs, more than one order: "
                + (orders.size() > 1));
    }
}
```

```text id="order-out" output-of="iterationorder"
10 runs, more than one order: true
```

</details>

The reason for the randomness is defensive. If the order never changed, programs would come to depend on it, and the JDK could never change its hashing. Randomizing the order makes such a dependency fail in your own tests instead of after an upgrade.

> [!TIP]
> A test that compares `set.toString()` or the keys of a `Map.of` with a fixed string passes or fails at random. Compare sets with sets, or sort before printing. When the order matters to the program itself, use a `List`, a `LinkedHashMap` or a `TreeMap`, wrapped or copied as described above.

The Javadoc also calls the results of the factories **value-based**: equal instances are interchangeable, and code must not depend on their identity. In practice, compare them with `equals`, never synchronize on one, and do not count on `==` telling two equal lists apart or treating them as the same.

> [!DEEPER] Going deeper
> The factories return small specialized classes nested in the package-private class `java.util.ImmutableCollections`. `List12` and `Set12` hold one or two elements in plain fields, with no array. `ListN`, `SetN` and `MapN` use one array; the set and map versions are open-addressing hash tables. A `SALT` value chosen at random when the JVM starts picks the slot where each iteration begins and the direction it walks in, and for a two-element `Set12` whether the elements come out in order or reversed. That is where the changing order comes from. The empty list, set and map are singletons, so `List.of() == List.of()` is `true` on current JDKs, although value-based means no program should rely on it. A two-element `List.of` costs one small object, where an `ArrayList` needs an object plus an array, a modification counter and spare capacity. The program below prints the class of each kind.

<details><summary>Which class each factory returns</summary>

```java id="inside"
        Object[] samples = {
            List.of(), List.of(1), List.of(1, 2), List.of(1, 2, 3),
            Set.of(1), Set.of(1, 2, 3),
            Map.of(), Map.of("k", 1), Map.of("k", 1, "l", 2),
        };
        for (Object sample : samples) {
            System.out.println(sample.getClass().getName()
                    .replace("java.util.", ""));
        }
        System.out.println(List.of() == List.of());
```

```text id="inside-out" output-of="inside"
ImmutableCollections$ListN
ImmutableCollections$List12
ImmutableCollections$List12
ImmutableCollections$ListN
ImmutableCollections$Set12
ImmutableCollections$SetN
ImmutableCollections$MapN
ImmutableCollections$Map1
ImmutableCollections$MapN
true
```

</details>

<Quiz id="q3" />

## copyOf and the unmodifiable collectors {#copyof}

Java 10 added `List.copyOf`, `Set.copyOf` and `Map.copyOf`, which make the same kind of collection as the factories from an existing collection, and three collectors that make it from a stream: `toUnmodifiableList`, `toUnmodifiableSet` and `toUnmodifiableMap`. They follow the factory rules: nulls are rejected, and set and map order is unspecified.

The Javadoc of `copyOf` adds one more promise. If the argument is already an unmodifiable collection of the right kind, `copyOf` may return it unchanged instead of copying. That makes defensive copying almost free when the caller already passed an immutable list. "Unmodifiable" is read narrowly here, though. The program below builds the same two-element list four ways and asks, for each one, whether `List.copyOf(list) == list`; then it puts a `null` into a `Stream.toList()` result.

<details><summary>The program that asks copyOf</summary>

```java id="copyof"
    public static void main(String[] args) {
        List<String> factory = List.of("a", "b");
        List<String> collected = Stream.of("a", "b")
                .collect(Collectors.toUnmodifiableList());
        List<String> streamed = Stream.of("a", "b").toList();
        List<String> view = Collections.unmodifiableList(
                new ArrayList<>(factory));

        show("List.of", factory);
        show("toUnmodifiableList", collected);
        show("Stream.toList", streamed);
        show("unmodifiableList", view);

        List<String> withNull = Stream.of("a", null).toList();
        System.out.println("Stream.toList keeps null: " + withNull);
        try {
            List.copyOf(withNull);
        } catch (NullPointerException e) {
            System.out.println("List.copyOf: NullPointerException");
        }
    }

    static void show(String label, List<String> list) {
        boolean same = List.copyOf(list) == list;
        System.out.printf("%-19s %s%n", label,
                same ? "returned as is" : "copied");
    }
```

</details>

```text id="copyof-out" output-of="copyofdemo"
List.of             returned as is
toUnmodifiableList  returned as is
Stream.toList       copied
unmodifiableList    copied
Stream.toList keeps null: [a, null]
List.copyOf: NullPointerException
```

`copyOf` recognizes only its own family: the results of the factories and of the unmodifiable collectors. A view from `Collections.unmodifiableList` is copied, because `copyOf` cannot know whether somebody still holds the list inside it. The third line needs an explanation. The result of `Stream.toList()` (Java 16) is an instance of the very same `ListN` class, yet it is copied. The last two lines show why: `Stream.toList()` permits `null` elements, while `List.copyOf` must reject them, so the JDK marks such lists as null-allowing and `copyOf` copies them, checking each element on the way.

This answers a practical question. `Stream.toList()` is the shortest way to get an unmodifiable list from a stream and is fine for most purposes. Prefer `collect(Collectors.toUnmodifiableList())` when the list goes on to code that calls `List.copyOf` on it, such as a record's compact constructor, and you want to avoid the second copy, or when a `null` element should be an error.

<Quiz id="q4" />

## Designing an immutable class {#design}

A class is immutable when no instance can change its observable state after construction. The recipe below follows Item 17 of Joshua Bloch's *Effective Java*, which counts `private` and `final` as two separate rules; rule 5 here is the functional style he recommends for operations that would otherwise modify the object.

1. **No mutators.** There are no setters and no methods that change a field.
2. **The class cannot be extended**, usually because it is `final`. Otherwise a subclass can add mutable state and be passed wherever the parent type is expected.
3. **All fields are `private` and `final`.** `final` documents the intent, lets the compiler enforce it, and brings the guarantee for threads described in [the next section](#publication).
4. **Exclusive access to mutable components.** If a field refers to a mutable object, no other code may hold a reference to that object, so the class copies it on the way in and on the way out.
5. **Changes return new objects.** An operation that would modify a mutable object returns a modified copy instead.

Rule 4 is the one people miss, because a class looks immutable without it. `Meeting` follows rules 1, 2, 3 and 5 and still broke. `BrokenPeriod` is a time period written with `java.util.Date`, as code before Java 8 had to be. Its constructor checks that the start is not after the end and stores both arguments, and its accessors return the fields. Two attacks break it: the caller changes the `Date` it passed in, or changes a `Date` an accessor returned. After either attack, `p.start().after(p.end())` prints `true`, so a period that the constructor would have rejected now exists.

<details><summary>BrokenPeriod and the two attacks</summary>

```java id="broken"
    /** Looks immutable: final class, final fields, no setters. */
    static final class BrokenPeriod {
        private final Date start;
        private final Date end;

        BrokenPeriod(Date start, Date end) {
            if (start.after(end)) {
                throw new IllegalArgumentException("start after end");
            }
            this.start = start;
            this.end = end;
        }

        Date start() { return start; }
        Date end()   { return end; }
    }
```

```java id="attack"
        Date start = new Date(1_000);
        Date end = new Date(2_000);
        BrokenPeriod p = new BrokenPeriod(start, end);
        end.setTime(0);                     // attack 1: the argument
        System.out.println(p.start().after(p.end()));
        p.end().setTime(5_000);             // attack 2: the accessor
        p.start().setTime(9_000);
        System.out.println(p.start().after(p.end()));
```

```text id="periods-out" output-of="periods"
true
true
false
2000 3000
```

The last two lines come from the same attacks on `SafePeriod`, and from `withEnd`.

</details>

The fix is a **defensive copy** of each `Date` on the way in and on the way out, with the copying done before the validation:

```java id="safe"
    /** Immutable: copies on the way in and on the way out. */
    static final class SafePeriod {
        private final Date start;
        private final Date end;

        SafePeriod(Date start, Date end) {
            this.start = new Date(start.getTime());    // copy first,
            this.end = new Date(end.getTime());
            if (this.start.after(this.end)) {          // then check
                throw new IllegalArgumentException("start after end");
            }
        }

        Date start() { return new Date(start.getTime()); }
        Date end()   { return new Date(end.getTime()); }

        SafePeriod withEnd(Date newEnd) {   // "change" = new object
            return new SafePeriod(start, newEnd);
        }
    }
```

The order of copying and checking matters. If the constructor checked the arguments first and copied them afterwards, another thread could change an argument in the gap between the two steps, and the object would store a value that was never checked. Copying first means that the check applies to exactly the values that are stored. For the same reason the copies use the `Date` constructor instead of `clone()`: the argument might be an instance of a malicious subclass of `Date` whose `clone` returns an object the attacker still controls.

`withEnd` shows rule 5, a "setter" that returns a new period and leaves the old one alone. Methods of this shape are called **withers**, and [a later chapter](/immutable-updates#withers) is devoted to them.

With immutable components almost all of this work disappears. The same period written with `LocalDate` needs no copies, because nobody can change a `LocalDate`, and as a record it needs no hand-written fields, accessors, `equals` or `hashCode` either. The compact constructor keeps only the checks.

<details><summary>The period as a record of LocalDate values</summary>

```java id="stay"
/** Immutable for free: every component is itself immutable. */
public record Stay(LocalDate start, LocalDate end) {

    public Stay {
        Objects.requireNonNull(start, "start");
        Objects.requireNonNull(end, "end");
        if (start.isAfter(end)) {
            throw new IllegalArgumentException("start after end");
        }
    }

    public Stay withEnd(LocalDate newEnd) {
        return new Stay(start, newEnd);
    }

    public long nights() {
        return ChronoUnit.DAYS.between(start, end);
    }
}
```

</details>

The practical advice is to build immutable objects out of immutable parts. Defensive copies are for the boundary with code you do not control and for the few mutable types you cannot avoid, such as arrays; [records with array components](/java-records#arrays) need the same copies.

**Problem.** A class `Student` has a field `private final List<Integer> grades`, initialized with a new `ArrayList`, a method `addGrade(int)` that appends, and a getter `getGrades()` that returns `grades`. Code outside the class calls `student.getGrades().add(75)`. What happens, and what is the smallest change to `getGrades` that stops it while still giving callers a list that will not change later?

> [!SOLUTION] Show solution
>
> 1. The getter returns the field itself, so the caller's `add(75)` changes the student's own list. A student with grades 90 and 85 now has 90, 85 and 75, although nobody called `addGrade`. The `final` on the field changes nothing, since it only fixes which list the field refers to.
> 2. Returning `Collections.unmodifiableList(grades)` makes `add` throw `UnsupportedOperationException`, but the caller's list would still change whenever the student later calls `addGrade`. That satisfies the first requirement only.
> 3. Returning `List.copyOf(grades)` gives the caller an unmodifiable snapshot: `add` throws, and later grades do not appear in it. That is the smallest change that meets both requirements. The copy is cheap for a short list and is made only when someone asks.
> 4. The constructor needs no copy here because the class creates its own `ArrayList`. If it accepted a list from the caller, it would also have to copy that list on the way in.

<Quiz id="q5" />

### Safe publication and final fields {#publication}

Immutability has a precise meaning for threads, and it depends on rule 3. Consider a `Config` class with two fields `host` and `port` that are not `final`. Thread A publishes a new configuration through a plain static field, with `current = new Config("db.local", 5432)`, while thread B reads `current` and returns `current.port`.

<details><summary>The Config class and a this-escape</summary>

```java id="unsafe"
    static class Config {                 // fields are not final
        String host;
        int port;

        Config(String host, int port) {
            this.host = host;
            this.port = port;
        }
    }

    static Config current;                // plain field, no lock

    static void reload() {                // thread A
        current = new Config("db.local", 5432);
    }

    static int port() {                   // thread B: may see 0
        Config c = current;
        return c == null ? -1 : c.port;
    }
```

```java id="escape"
    static final class Listener {
        private final String name;

        Listener(String name, java.util.List<Listener> registry) {
            registry.add(this);           // 'this' escapes here...
            this.name = name;             // ...before this line runs
        }
    }
```

</details>

It looks impossible for thread B to see a `Config` whose port is 0, yet the Java Memory Model allows it. Without synchronization there is no [happens-before](/introduction-to-multithreading-in-java#happens-before) relation between A's writes and B's reads, so the compiler and the processor may let B see the write to `current` before the writes to the fields of the new object. B then reads the default value 0 from a field that the constructor has, from A's point of view, already set (Figure 3). The object has been **published unsafely**.

![Two columns, thread A and thread B, with time running down. Thread A, in program order: allocate a Config with port 0, write port = 5432, write current = the new object. Thread B: read current, read c.port. A dashed arrow shows that B may see the write of current before the write of port, so it reads 0. A note at the bottom says that with final fields, the field writes are frozen when the constructor ends and any thread that sees the reference also sees 5432.](figures/publication.svg)

*Figure 3. Unsafe publication. Without final fields or synchronization, thread B can see the reference before the field values.*

The Java Language Specification gives `final` fields a special guarantee. Once a constructor finishes, any thread that obtains a reference to the object sees the values the constructor assigned to its `final` fields, and everything reachable through those fields as of that moment, without any synchronization. The specification describes this as a **freeze** of the final fields at the end of the constructor. HotSpot implements it by keeping the field writes ahead of any write that publishes the object, adding a store-store barrier on processors that need one, such as ARM. So if `host` and `port` were `final`, thread B could never see port 0. It might still see an older `Config` instead of the newest one; if it must see the latest, declare `current` as `volatile`, which also makes the field values visible, or guard it with a lock.

The guarantee has one condition: `this` must not **escape** during construction. If the constructor hands `this` to other code before it finishes, as the `Listener` in the box above does by adding itself to a registry before assigning `name`, that code may see the field unassigned. Registering listeners, starting threads and calling overridable methods from a constructor are the usual ways this happens. The cure is a static factory method that constructs the object first and registers it afterwards.

<Quiz id="q6" />

## java.time as a case study {#java-time}

The date and time API of Java 8 (JEP 150, package `java.time`) is the JDK's best example of immutable design, and it was designed that way because its predecessors were not. `java.util.Date` is mutable, as `Meeting` showed. `Calendar` is mutable and confusing, with months numbered from 0. `SimpleDateFormat` is mutable and not thread-safe, so a formatter kept in a static field and shared between threads produces wrong dates under load. In `java.time` every central type is immutable, and so is `DateTimeFormatter`, which can therefore live in a constant and be used from the threads of a parallel stream. The types themselves are taught in [the dates chapter](/dates-money-and-big-numbers#local-types); here the interest is in the design.

<details><summary>A formatter shared by threads, and a chain of new values</summary>

```java id="javatime"
public class JavaTimeDemo {

    private static final DateTimeFormatter DAY =   // shared, safely
            DateTimeFormatter.ofPattern("EEE d MMM", Locale.UK);

    public static void main(String[] args) {
        LocalDate due = LocalDate.of(2026, 1, 31);
        due.plusMonths(1);                  // result thrown away!
        System.out.println(due);

        LocalDate next = due.plusMonths(1);             // clamped
        LocalDate quarterEnd = due.withMonth(3)
                .with(TemporalAdjusters.lastDayOfMonth());
        LocalDateTime start = next.atTime(9, 30);
        ZonedDateTime inParis = start.atZone(ZoneId.of("Europe/Paris"));
        ZonedDateTime end = inParis.plus(Duration.ofMinutes(45));
        System.out.println(next + " " + quarterEnd);
        System.out.println(end.toInstant());

        List<String> labels = due.datesUntil(quarterEnd.plusDays(1))
                .parallel()
                .filter(d -> d.getDayOfMonth() == 1)
                .map(DAY::format)       // one formatter, all threads
                .toList();
        System.out.println(labels);
    }
}
```

```text id="javatime-out" output-of="javatimedemo"
2026-01-31
2026-02-28 2026-03-31
2026-02-28T09:15:00Z
[Sun 1 Feb, Sun 1 Mar]
```

</details>

Every operation returns a new object, so operations chain naturally. In the program above, `due` is 31 January 2026. `due.plusMonths(1)` gives 28 February, because February 2026 has no 31st and the day is clamped to the last valid one. A meeting at 9:30 on that day in Paris, where clocks run one hour ahead of UTC in winter, starts at 8:30 UTC, and adding a `Duration` of 45 minutes gives the instant 09:15 UTC. Every intermediate value remains valid and unchanged.

The API also shows good naming. Its method prefixes form a small vocabulary that tells you, before you read any documentation, what a method does and that it leaves its receiver alone:

| Prefix | Meaning | Example |
|---|---|---|
| `of` | static factory from parts, validating | `LocalDate.of(2026, 3, 1)` |
| `from` | static factory converting another type | `LocalDate.from(zdt)` |
| `parse` | static factory from text | `Duration.parse("PT45M")` |
| `get` | read a part | `date.getMonth()` |
| `is` | query | `date.isLeapYear()` |
| `with` | copy with one part replaced | `date.withDayOfMonth(1)` |
| `plus`, `minus` | copy with an amount added or removed | `date.plusWeeks(2)` |
| `to` | convert to another type | `zdt.toLocalDate()` |
| `at` | combine with more information | `date.atTime(9, 30)` |

These names are worth borrowing for your own immutable types.

> [!WARNING]
> Mutable APIs train you to call a method for its effect, so the statement `due.plusMonths(1);` looks correct and does nothing. The first line of the output above is still `2026-01-31`, because `plusMonths` returned a new date and the statement threw it away. The same happens with `name.toUpperCase();` on a `String`. `javac` does not warn about it. Static analysis can: Error Prone's `ReturnValueIgnored` check knows the `java.time` and `String` methods, and its `@CheckReturnValue` annotation marks your own.

## Effectively immutable objects and the cost of copying {#costs}

Not every object that behaves immutably is immutable by construction. An object is **effectively immutable** if its class could change it but nothing ever does after the object has been published. Before Java 10 this was the usual way to hold a collection in an immutable class: a `Roster` class copies the caller's names into a private `ArrayList` and hands out only `Collections.unmodifiableList` views of it. The list inside is mutable, but it is private, it is a copy, and only a read-only view ever leaves the object, so nothing can change it.

Effectively immutable objects are as safe as immutable ones once they are published safely. `Roster` itself is covered by the `final` field guarantee, because its list is created in the constructor and is reachable through a `final` field. The guarantee does not reach state held in non-`final` fields or written after the constructor, such as a `Date` that nobody changes once it is shared, or an object filled in by setters and then handed over. Such an object, built in one thread and handed to another, must be **published safely**: through a `volatile` or `final` field, under a lock, through a concurrent collection, or before the other thread is started. These are the ways one would pass objects between threads anyway.

The same idea at the scale of a method is one of the most useful patterns in this chapter: **build mutably, publish immutably**. A local mutable collection cannot be aliased, because no other code can see it, so a method can fill an `ArrayList` in a loop and return `List.copyOf(result)`. Collectors work this way inside: they accumulate into a mutable container and, for the unmodifiable collectors, freeze it in the finishing step. `StringBuilder` and `String` are the same pair.

<details><summary>Roster, build-then-freeze, and the cost of appending</summary>

```java id="effective"
    /** Effectively immutable: a mutable list that nobody mutates. */
    static final class Roster {
        private final List<String> names;

        Roster(Collection<String> names) {
            this.names = new ArrayList<>(names);   // private copy
        }

        List<String> names() {
            return Collections.unmodifiableList(names);
        }
    }

    static List<String> squares(int n) {
        List<String> result = new ArrayList<>();   // mutable, local
        for (int i = 1; i <= n; i++) {
            result.add(i + "^2=" + i * i);
        }
        return List.copyOf(result);                // frozen on exit
    }

    /** Element copies made by n appends to an immutable list. */
    static long copiesForAppends(int n) {
        List<Integer> list = List.of();
        long copies = 0;
        for (int i = 0; i < n; i++) {
            List<Integer> next = new ArrayList<>(list); // copy all...
            next.add(i);                               // ...add one
            copies += list.size();
            list = Collections.unmodifiableList(next);
        }
        return copies;
    }
```

```text id="effective-out" output-of="effectivelyimmutable"
[Ada, Alan]
[1^2=1, 2^2=4, 3^2=9, 4^2=16]
     10 appends:             45 element copies
  1,000 appends:        499,500 element copies
 10,000 appends:     49,995,000 element copies
```

</details>

Immutability has costs, but they are smaller than intuition suggests and concentrated in one place. Allocation is cheap on the JVM: a new small object is a pointer bump in a buffer that belongs to the thread, and short-lived objects die young and cost the garbage collector very little. The JIT's escape analysis removes many such allocations entirely. What is expensive is **copying**. Updating one element of an immutable array-based list means copying all the others, and doing that in a loop turns linear work into quadratic work. The method `copiesForAppends` in the box above builds a list of $n$ elements one append at a time, copying the whole list before each append. The $i$-th append (counting from 0) copies $i$ elements, so the total is

$$
0 + 1 + \cdots + (n-1) = \frac{n(n-1)}{2}.
$$

For 10 appends that is 45 element copies, for 1,000 appends 499,500, and for 10,000 appends 49,995,000. Ten times more appends cost about a hundred times more copying.

The fixes follow from the patterns above. Build a batch mutably and freeze it once, or use a data structure that does not copy everything on each update, which is the subject of the next section. When an algorithm really is a tight loop over mutable state, such as an in-place sort, keep the mutation, keep it local, and expose an immutable result.

<Quiz id="q7" />

## Persistent data structures {#persistent}

A `List.of` is immutable, but it is poor at producing modified versions of itself, because a new version shares nothing with the old one. Functional languages use a different kind of structure, called **persistent**: every operation returns a new version, the old versions remain valid, and versions share most of their memory.

The simplest persistent structure is the singly linked list. Each cell of the class `PersistentList<T>` is an object with three `final` fields: a `head` element, a `tail` that is the rest of the list, and the `size`. One shared empty list ends every list. Prepending creates one new cell that points at the existing list, which does not change and can therefore be shared by any number of new lists:

```java id="sharing"
    public static void main(String[] args) {
        PersistentList<String> base = PersistentList.of("b", "c", "d");
        PersistentList<String> withA = base.prepend("a");
        PersistentList<String> withZ = base.prepend("z");
        System.out.println(base + " " + withA + " " + withZ);
        System.out.println("tails shared: "
                + (withA.tail() == base && withZ.tail() == base));

        PersistentList<String> changed = withA.set(1, "B");
        System.out.println(withA + " -> " + changed);
        System.out.println("suffix shared: "
                + (changed.tail().tail() == withA.tail().tail()));
    }
```

`set(index, value)` copies only the cells before the index, creates one cell for the new value, and shares every cell after it. Both checks in the program print `true`, and the four lists print as `(b c d)`, `(a b c d)`, `(z b c d)` and `(a B c d)`.

<details><summary>PersistentList: fields, prepend and set, and the demo's output</summary>

```java id="plist"
public final class PersistentList<T> implements Iterable<T> {

    private static final PersistentList<Object> EMPTY =
            new PersistentList<>(null, null, 0);

    private final T head;
    private final PersistentList<T> tail;
    private final int size;

    /** O(1): the new cell points at this list, which is shared. */
    public PersistentList<T> prepend(T value) {
        Objects.requireNonNull(value, "value");
        return new PersistentList<>(value, this, size + 1);
    }

    /** Copies the cells before index; shares all cells after it. */
    public PersistentList<T> set(int index, T value) {
        Objects.checkIndex(index, size);
        if (index == 0) {
            return tail.prepend(value);
        }
        return tail.set(index - 1, value).prepend(head);
    }
}
```

```text id="sharing-out" output-of="persistentlistdemo"
(b c d) (a b c d) (z b c d)
tails shared: true
(a b c d) -> (a B c d)
suffix shared: true
```

</details>

![Cells drawn as boxes with arrows to the next cell. A shared chain b, c, d is labelled base. A cell a labelled withA and a cell z labelled withZ both point to the b cell. Above them, two new cells drawn in white, a and B, form the list changed: a points to B, and B points to the existing c cell. A legend says that white cells are new and that seven cells hold four lists, where separate copies would need fifteen.](figures/persistent-sharing.svg)

*Figure 4. Four versions of a list in seven cells. Only the white cells were created by set.*

Figure 4 counts the cells. `base` has 3 cells, `withA` and `withZ` add 1 each, and `changed` adds 2, so the four versions use 7 cells between them. Four separate copies would need $3 + 4 + 4 + 4 = 15$ cells. This is **structural sharing**, and it is safe only because no cell can ever change. A mutable linked list could not share its tail, since changing the tail through one list would change the others.

The linked list makes prepending and taking the tail $O(1)$, but indexing, `set` and appending are $O(n)$, the usual [trade-off of linked lists](/introduction-to-linked-lists). Practical persistent collections use wide trees instead. The vectors of Clojure, Scala and the Java library Vavr store elements in the leaves of a tree with 32 children per node, indexed by position; their hash maps use the same shape indexed by the bits of each key's hash, a **hash array mapped trie**. An update copies only the path from the root to one leaf, about $\log_{32} n$ nodes. Since $32^6 = 2^{30}$, which is more than a billion, six levels suffice for a billion elements, so updates are effectively constant time while every old version stays valid. The JDK itself has no persistent collections. When you need many versions of a large collection, use a library such as Vavr or PCollections; when you need one version of any size, `List.copyOf` is hard to beat.

> [!DEEPER] Going deeper
> A persistent queue can be built from two persistent lists: a front list to take from and a back list, kept in reverse order, to add to. `enqueue` prepends to the back list in $O(1)$. `dequeue` takes the head of the front list, and when the front is empty it first reverses the back list into a new front, which costs $O(k)$ for $k$ elements. Each element is reversed at most once on its way through, so a sequence of operations costs $O(1)$ per operation on average. That amortized bound assumes each version is used once. Because old versions stay valid, a program can call `dequeue` many times on the same old version whose front is empty and pay for the full reversal every time. Chris Okasaki's *Purely Functional Data Structures* shows how lazy evaluation restores the bound in that case, and Phil Bagwell's paper *Ideal Hash Trees* introduced the hash array mapped trie.

<Quiz id="q8" />

## A last exercise: Meeting without the bug {#exercise}

**Problem.** Rewrite `Meeting` from the start of the chapter so that neither the caller's variable nor the accessor can move a meeting. Which parts of `SafePeriod`'s defensive code do you still need?

> [!SOLUTION] Show solution
>
> 1. Replace `java.util.Date` with `java.time.Instant`, which is immutable. Then `when` in the caller can no longer be changed: computing the next day is `when.plus(Duration.ofDays(1))`, which returns a new `Instant` and leaves the stand-up's start alone.
> 2. Write the class as a record with the components `String title` and `Instant start`. The record gives `private final` fields, an accessor per component, `equals`, `hashCode` and `toString`, and it is implicitly `final`.
> 3. The accessor `start()` returns the `Instant` itself. No copy is needed because nobody can call a mutator on it, and `Instant` has none.
> 4. None of `SafePeriod`'s copies remain. What remains is validation: a compact constructor can reject a `null` title or start with `Objects.requireNonNull`. If the record held a mutable component, such as a `List`, the compact constructor would still need `List.copyOf`.

[Records](/java-records) make this the normal way to write data classes. Before them, the [next chapter](/functional-collections-api) looks at the functional methods of the collections API, such as `removeIf` and `merge`, which modify mutable collections in place and work well with the build-mutably, publish-immutably pattern.
