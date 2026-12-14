---
title: "The Functional Collections API: removeIf, compute, merge and Sequenced Collections"
slug: "functional-collections-api"
date: "2026-12-14"
updated: "2026-12-14"
description: "Java 8 gave lists and maps methods that take functions: removeIf, replaceAll, compute, merge and their relatives. This chapter states their exact rules for missing keys and null values, builds the counting and grouping idioms on them, uses sequenced collections functionally, and shows when to change a collection in place and when to build a new one."
tags: [java, collections, removeif, replaceall, map, compute, merge, computeifabsent, getordefault, sequenced-collections, linkedhashmap, concurrentmodificationexception, functional-programming]
series: "Java"
series_order: 48
teaches: [removeif-and-replaceall, map-compute-family, map-merge-idioms, getordefault-and-putifabsent, collections-api-vs-streams]
mentions: [iterators-and-fail-fast, sequenced-collections, hashmap-linkedhashmap-treemap, computeifabsent-memoization, memoization, collectors-groupingby, immutable-and-unmodifiable-views, unnamed-variables-and-patterns, lru, lambda-expressions, method-references, comparable-and-comparator]
prerequisites: [hashmap-linkedhashmap-treemap, iterators-and-fail-fast, lambda-expressions, method-references, collectors-groupingby]
merged_from: []
---

Streams compute a new result from a collection. A good deal of everyday code does something smaller: it changes a collection that it owns. It drops expired entries from a cache, adds one to a counter in a map, or sorts a list before printing it. For these jobs Java 8 gave the collection interfaces a set of methods that take functions. They were added as default methods, so every existing implementation received them without a change ([the evolution problem](/java-interfaces-and-abstract-classes#evolution) explains the mechanism). Java 21 then filled a gap that had existed since the collections framework arrived in Java 1.2: one common way to reach the first and last elements of a collection that has an order.

These methods are small and you will use them daily. Several of them have edge cases with missing keys, null values and changes made during iteration that interviewers like to ask about, so this chapter states each rule precisely and shows it in a run.

**Prerequisites:** [the collections framework](/collections-in-java) (lists, [maps](/collections-in-java#maps) and [iterators](/collections-in-java#iterators)), [lambda expressions](/introduction-to-functional-programming-in-java), [method references](/java-method-references) and [your first streams](/do-you-know-java-streams).

## removeIf, replaceAll, sort and forEach {#bulk}

Removing the elements that match a condition used to need an explicit iterator, because removing through the list inside a for-each loop over the same list is an error ([the next section](#modifying-while-iterating) shows what goes wrong). Since Java 8, `Collection.removeIf` takes a predicate and does the iteration itself. Both methods below remove the blank strings from a list of names; `isBlank` is true for a string that is empty or contains only white space.

```java id="before-after"
    static void removeBlanks(List<String> names) {
        Iterator<String> it = names.iterator();
        while (it.hasNext()) {
            if (it.next().isBlank()) {
                it.remove();
            }
        }
    }

    static void removeBlanksModern(List<String> names) {
        names.removeIf(String::isBlank);
    }
```

The second version is shorter and states its intent. On an `ArrayList` it is also much faster, as [the next subsection](#removeif-cost) works out.

Three more methods complete the set. `List.replaceAll` replaces every element with the result of a function, `List.sort` sorts the list in place with a comparator, and `Iterable.forEach` runs an action for each element. The list returned by `names()` holds `"grace"`, `"alan"`, an empty string, `"ada"`, `"linus"`, a single space and `"barbara"`:

```java id="bulk"
        List<String> names = names();
        boolean removed = names.removeIf(String::isBlank);
        names.replaceAll(n -> n.substring(0, 1).toUpperCase()
                              + n.substring(1));
        names.sort(Comparator.comparing(String::length)
                             .thenComparing(Comparator.naturalOrder()));
        names.forEach(n -> System.out.print(n + " "));
        System.out.println(removed);
```

```text id="bulk-out" output-of="bulkops"
Ada Alan Grace Linus Barbara true
```

`removeIf` returns `true` when it removed at least one element, which is the `true` at the end of the line. `replaceAll` takes a `UnaryOperator<E>`, a function from the element type to the same type, so it can capitalize the names but cannot turn them into their lengths; for a result of a different type, use a stream. The comparator sorts by length and breaks the tie between Grace and Linus alphabetically, a chain that [Comparators, the functional way](/comparators-the-functional-way) builds step by step. `List.sort(null)` sorts by the natural order. Since Java 8, `Collections.sort` simply calls `List.sort`, and `ArrayList` sorts its internal array directly without copying it.

`forEach` does the same as an enhanced `for` loop. Prefer the loop when the body is more than a single method call, or when it needs `break`, a checked exception or a local variable that changes. A lambda can do none of these: it cannot leave the loop early, `Consumer.accept` declares no checked exceptions, and a lambda may only read local variables that are effectively final ([capturing variables](/introduction-to-functional-programming-in-java#capture) explains why).

### Why removeIf is faster on an ArrayList {#removeif-cost}

An `ArrayList` keeps its elements in an array without gaps. `Iterator.remove` deletes one element by copying every element after it one place to the left. In the names list the empty string sits at index 2, so removing it moves the 4 elements after it. The single space is then at index 4 of a list of 6, so removing it moves 1 more element: 5 moves in all.

OpenJDK's `ArrayList.removeIf` works in two passes. It first tests every element and records which ones to remove, then copies each survivor straight to its final place in one sweep. Only the survivors after the first removed element move, and each moves once: here `"ada"`, `"linus"` and `"barbara"`, 3 moves.

![Two panels for the list grace, alan, empty string, ada, linus, single space, barbara. Top, Iterator.remove: removing the empty string shifts 4 elements left, then removing the space shifts 1 more, 5 moves in total. Bottom, removeIf: both blanks are marked first, then ada, linus and barbara each move once to their final places, 3 moves.](figures/removeif-shifts.svg)

*Figure 1. Iterator.remove shifts the tail after every removal; removeIf moves each survivor at most once.*

The gap grows quickly with the size of the list. Take a list of 1,000 elements and remove every second one, the elements at odd indices. When the iterator removes the $k$-th of them, $k - 1$ elements are already gone, so this element sits at index $k$ of a list of $1001 - k$ elements, and $1000 - 2k$ elements move. Over all 500 removals:

$$
\begin{aligned}
\sum_{k=1}^{500} (1000 - 2k) &= 500 \cdot 1000 - 500 \cdot 501\\
&= 249\,500 \text{ moves.}
\end{aligned}
$$

With `removeIf`, the 499 survivors after index 1 move once each, 499 moves in all, about 500 times fewer. In general, removing a fixed fraction of $n$ elements one at a time costs a number of moves proportional to $n^2$, while `removeIf` costs $O(n)$; both call the predicate $n$ times. [Performance of algorithms](/performance-of-algorithms) explains these growth rates. A `LinkedList` gains little from `removeIf`, because its iterator removes a node in constant time by relinking the neighbours, so the explicit loop is already linear.

<Quiz id="q1" />

## Changing a list while you loop over it {#modifying-while-iterating}

A for-each loop over a list is compiled into calls on an `Iterator`: `hasNext()` before every step and `next()` to fetch the element. The `ArrayList` iterator keeps a cursor, the index of the next element, and `hasNext()` only checks whether the cursor differs from the current size. To notice changes, the iterator also remembers the list's modification count, a counter that every structural change (an add or a remove, but not a `set`) increases. When `next()` finds that the count has changed, it throws `ConcurrentModificationException`. Iterators that behave this way are called fail-fast; [the collections chapter](/collections-in-java#iterators) introduces them.

Suppose a loop over [1, 2, 3, 4] removes the even numbers through the list. After 2 is removed, the list is [1, 3, 4], the cursor is 2 and the size is 3. `hasNext()` returns true, and the following `next()` finds the changed count and throws.

Now remove 3 instead, the second-to-last element. The list becomes [1, 2, 4], the cursor is 3 and the size is also 3, so `hasNext()` returns false and the loop ends quietly: no exception, and 4 is never visited. The detection is best-effort. The Javadoc warns that fail-fast behaviour cannot be guaranteed and should be used only to detect bugs, so a program must never rely on the exception.

![Two panels. Top: after removing 2 from 1, 2, 3, 4 the list is 1, 3, 4 with the cursor at 2 and size 3, so hasNext is true and next throws ConcurrentModificationException. Bottom: after removing 3 the list is 1, 2, 4 with the cursor at 3 and size 3, so hasNext is false and the loop ends without visiting 4.](figures/cme-cursor.svg)

*Figure 2. The cursor and the size decide whether the loop throws or silently stops early.*

<details><summary>The exception and the silent skip, in two programs</summary>

The first program removes the even numbers inside the loop:

```java id="cme"
        List<Integer> numbers = new ArrayList<>(List.of(1, 2, 3, 4));
        try {
            for (Integer n : numbers) {
                if (n % 2 == 0) {
                    numbers.remove(n);      // structural change
                }
            }
        } catch (ConcurrentModificationException e) {
            System.out.println("for-each: " + e);
        }
```

The second program removes 3 inside a for-each loop, and then does the same inside `ArrayList.forEach`:

```java title="SilentSkip.java"
import java.util.ArrayList;
import java.util.ConcurrentModificationException;
import java.util.List;

public class SilentSkip {
    public static void main(String[] args) {
        List<Integer> numbers = new ArrayList<>(List.of(1, 2, 3, 4));
        List<Integer> visited = new ArrayList<>();
        for (Integer n : numbers) {
            visited.add(n);
            if (n == 3) {
                numbers.remove(n);          // the second-to-last element
            }
        }
        System.out.println("for-each visited " + visited + ", left " + numbers);

        List<Integer> again = new ArrayList<>(List.of(1, 2, 3, 4));
        try {
            again.forEach(n -> {
                if (n == 3) {
                    again.remove(n);
                }
            });
        } catch (ConcurrentModificationException e) {
            System.out.println("forEach: " + e + ", left " + again);
        }
    }
}
```

```text output-of="SilentSkip"
for-each visited [1, 2, 3], left [1, 2, 4]
forEach: java.util.ConcurrentModificationException, left [1, 2, 4]
```

</details>

The second program shows that `ArrayList.forEach` is stricter than the for-each loop. Its loop stops as soon as the modification count changes, and it then throws, so the same removal that the for-each loop let pass makes `forEach` throw. The fix in every case is `removeIf`, or `Iterator.remove`, which removes through the iterator and keeps the iterator's own count in step with the list.

`removeIf` has a trap of its own, the opposite one. On an unmodifiable collection such as `List.of(1, 3, 5)` it throws `UnsupportedOperationException` even when no element matches, because the collection refuses the operation itself ([unmodifiable views and immutable copies](/immutability-in-java#views) covers them):

<details><summary>removeIf on List.of, and the output of both pitfalls</summary>

```java id="immutable"
        List<Integer> fixed = List.of(1, 3, 5);
        try {
            fixed.removeIf(n -> n % 2 == 0);    // nothing matches...
        } catch (UnsupportedOperationException e) {
            System.out.println("removeIf: " + e);
        }
```

```text id="pitfalls-out" output-of="foreachpitfalls"
for-each: java.util.ConcurrentModificationException
removeIf: java.lang.UnsupportedOperationException
```

</details>

> [!DEEPER] Going deeper
> `Arrays.asList` returns a fixed-size list backed by an array: you may replace its elements, but you may not add or remove any. Its class overrides `replaceAll`, but it inherits the default `removeIf` of `Collection`, which walks an iterator and calls `remove` only for an element that matches. So `removeIf` on `Arrays.asList(1, 3, 5)` returns false when nothing matches and throws only when something does, while `replaceAll` works. `List.of` rejects both operations whatever the elements are.

<details><summary>Fixed-size and unmodifiable lists side by side</summary>

```java title="FixedSizeLists.java"
import java.util.Arrays;
import java.util.List;

public class FixedSizeLists {
    public static void main(String[] args) {
        List<Integer> fixedSize = Arrays.asList(1, 3, 5);
        System.out.println("removeIf, no match: " + fixedSize.removeIf(n -> n % 2 == 0));
        fixedSize.replaceAll(n -> n * 10);
        System.out.println("replaceAll: " + fixedSize);
        try {
            fixedSize.removeIf(n -> n > 20);
        } catch (UnsupportedOperationException e) {
            System.out.println("removeIf, a match: " + e);
        }

        List<Integer> immutable = List.of(1, 3, 5);
        try {
            immutable.replaceAll(n -> n * 10);
        } catch (UnsupportedOperationException e) {
            System.out.println("List.of replaceAll: " + e);
        }
    }
}
```

```text output-of="FixedSizeLists"
removeIf, no match: false
replaceAll: [10, 30, 50]
removeIf, a match: java.lang.UnsupportedOperationException: remove
List.of replaceAll: java.lang.UnsupportedOperationException
```

</details>

<Quiz id="q2" />

## The functional methods of Map {#map-methods}

`Map` received the most useful additions. The classic API offered `get`, `put`, `containsKey` and `remove`, so updating one value took a `get`, a null check, a computation and a `put`: four steps, two lookups, and a race if another thread shared the map. Each Java 8 method below does such an update in one call. The example is a `TreeMap` of fruit stock, which keeps its keys in sorted order:

```java id="map-calls"
        Map<String, Integer> stock = new TreeMap<>(
                Map.of("apple", 3, "pear", 0, "plum", 7));
        int kiwis = stock.getOrDefault("kiwi", 0);
        stock.forEach((fruit, n) ->
                System.out.print(fruit + "=" + n + " "));
        System.out.println("| kiwi=" + kiwis);

        stock.putIfAbsent("kiwi", 5);           // added
        stock.putIfAbsent("apple", 99);         // apple stays 3
        stock.computeIfPresent("pear", (k, n) -> n == 0 ? null : n);
        stock.compute("plum", (k, n) -> n == null ? 1 : n - 1);
        System.out.println(stock);
```

```text id="map-out" output-of="mapmethods"
apple=3 pear=0 plum=7 | kiwi=0
{apple=3, kiwi=5, plum=6}
```

`getOrDefault` replaces the pattern "get, then check for null" for reads: there are no kiwis, so `kiwis` is 0. `Map.forEach` passes each key and value to a `BiConsumer`, with no `Map.Entry` in sight. The four update calls differ in when they act:

- `putIfAbsent(k, v)` stores `v` only when the key has no value. The kiwi is added with 5, and the apple keeps its 3.
- `computeIfPresent(k, f)` calls `f(k, old)` only when the key has a value.
- `compute(k, f)` always calls `f`, passing `null` as the old value when the key is missing. Here the plum goes from 7 to 6.
- `computeIfAbsent(k, f)` calls `f(k)` only when the key has no value, stores the result and returns it. When the key has a value, it returns that value and does nothing else.

In `computeIfPresent` and `compute`, a function that returns `null` removes the key; in `computeIfAbsent`, a `null` result records nothing. That is how the pear disappeared: it had 0, and its function returned `null`.

Two more methods complete the set. `Map.replaceAll(f)` replaces every value by `f(key, value)`, and `merge(k, v, f)` stores `v` when the key is missing and otherwise replaces the old value by `f(old, v)`. The rest of the program groups fruit by initial with `computeIfAbsent`, multiplies all the stock by 10, and merges 5 into the kiwi and into a new fig:

<details><summary>The rest of the program and its output</summary>

```java id="map-rest"
        Map<String, List<String>> byInitial = new TreeMap<>();
        for (String fruit : List.of("apple", "avocado", "plum")) {
            byInitial.computeIfAbsent(fruit.substring(0, 1),
                                      k -> new ArrayList<>())
                     .add(fruit);
        }
        System.out.println(byInitial);

        stock.replaceAll((fruit, n) -> n * 10);
        stock.merge("kiwi", 5, Integer::sum);
        stock.merge("fig", 5, Integer::sum);
        System.out.println(stock);
```

```text id="map-rest-out" output-of="mapmethods"
{a=[apple, avocado], p=[plum]}
{apple=30, fig=5, kiwi=55, plum=60}
```

</details>

The kiwi had 50 after `replaceAll`, so `merge` stores $50 + 5 = 55$; the fig was missing, so `merge` stores 5. The table summarizes what each method does. The three `compute` methods and `merge` return the value now stored for the key, or `null` when the key ends up absent; `putIfAbsent` returns the previous value instead.

| Method | Key absent | Key present |
|---|---|---|
| `getOrDefault(k, d)` | returns `d` | returns the value |
| `putIfAbsent(k, v)` | stores `v`, returns `null` | returns the value, stores nothing |
| `computeIfAbsent(k, f)` | stores and returns `f(k)`; a `null` result stores nothing | returns the value |
| `computeIfPresent(k, f)` | returns `null` | stores `f(k, old)`; `null` removes |
| `compute(k, f)` | stores `f(k, null)`; `null` stores nothing | stores `f(k, old)`; `null` removes |
| `merge(k, v, f)` | stores `v` | stores `f(old, v)`; `null` removes |

`Map` has no `removeIf` of its own, and a classic interview question asks how to remove entries while looping over a map. The answer is to call `removeIf` on one of the map's views. `values()`, `keySet()` and `entrySet()` are views backed by the map, and removing an element through a view removes the whole entry from the map, so `stock.values().removeIf(n -> n == 0)` drops every fruit that is out of stock.

<details><summary>Removing entries through the views</summary>

```java title="ValuesRemoveIf.java"
import java.util.Map;
import java.util.TreeMap;

public class ValuesRemoveIf {
    public static void main(String[] args) {
        Map<String, Integer> stock = new TreeMap<>(
                Map.of("apple", 3, "fig", 0, "pear", 0, "plum", 7));
        stock.values().removeIf(n -> n == 0);                  // through the values view
        System.out.println(stock);
        stock.entrySet().removeIf(e -> e.getKey().startsWith("a"));
        System.out.println(stock);
    }
}
```

```text output-of="ValuesRemoveIf"
{apple=3, plum=7}
{plum=7}
```

</details>

### Missing keys and null values {#nulls}

A `HashMap` lets a key be mapped to `null`, so "absent" needs a definition. For `putIfAbsent`, `computeIfAbsent`, `computeIfPresent`, `compute` and `merge`, a key mapped to `null` counts as absent. The exception that catches people out is `getOrDefault`: it checks `containsKey`, so for a key mapped to `null` it returns the stored `null`, and the default goes unused. `merge` does not accept a `null` value at all and throws `NullPointerException`. `Collectors.toMap` refuses null values as well, as [collectors and null](/collectors-in-depth#null) shows.

<details><summary>The null rules in jshell</summary>

```text id="nulls-jsh" output-of="nulls"
jshell> Map<String, Integer> m = new HashMap<>()
m ==> {}

jshell> m.put("a", null)
$1 ==> null

jshell> m.getOrDefault("a", 0)
$2 ==> null

jshell> m.putIfAbsent("a", 1)
$3 ==> null

jshell> m.merge("b", null, Integer::sum)
|  Exception java.lang.NullPointerException
```

</details>

The jshell output leaves one effect unseen: `putIfAbsent("a", 1)` returned `null` because the old value was `null`, and it did store 1. The program below checks the rules on a key mapped to `null` one by one, including functions that return `null`:

<details><summary>Every rule on a key mapped to null</summary>

```java title="NullRules.java"
import java.util.HashMap;
import java.util.Map;

public class NullRules {
    public static void main(String[] args) {
        Map<String, Integer> m = new HashMap<>();
        m.put("a", null);                     // the key is there, its value is null
        System.out.println("getOrDefault: " + m.getOrDefault("a", 0));
        System.out.println("putIfAbsent: " + m.putIfAbsent("a", 1) + " " + m);
        m.put("a", null);
        System.out.println("merge: " + m.merge("a", 1, Integer::sum) + " " + m);
        System.out.println("computeIfAbsent: " + m.computeIfAbsent("b", k -> null)
                + " " + m.containsKey("b"));
        System.out.println("compute: " + m.compute("c", (k, v) -> null)
                + " " + m.containsKey("c"));
        System.out.println("computeIfPresent: " + m.computeIfPresent("a", (k, v) -> null)
                + " " + m);
    }
}
```

```text output-of="NullRules"
getOrDefault: null
putIfAbsent: null {a=1}
merge: 1 {a=1}
computeIfAbsent: null false
compute: null false
computeIfPresent: null {}
```

</details>

`ConcurrentHashMap` avoids the question: it rejects `null` keys and values everywhere, so a `null` from `get` always means that the key is absent.

<Quiz id="q3" />

### putIfAbsent or computeIfAbsent {#putifabsent-vs-computeifabsent}

The two methods look alike but differ in two ways. `putIfAbsent(k, v)` receives a ready-made value, so the argument is evaluated on every call, even when the key already exists, while `computeIfAbsent(k, f)` runs `f` only when the key is missing. They also return different things. `putIfAbsent` returns the old value, which is `null` whenever it inserted, while `computeIfAbsent` returns the value now in the map. That makes `computeIfAbsent` the right tool for a map whose values are lists: you get the list back and add to it. The same line written with `putIfAbsent` throws on the first insertion of every key:

<details><summary>The putIfAbsent trap</summary>

```java title="PutIfAbsentTrap.java"
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;

public class PutIfAbsentTrap {
    public static void main(String[] args) {
        Map<String, List<String>> byInitial = new TreeMap<>();
        byInitial.computeIfAbsent("a", k -> new ArrayList<>()).add("apple");
        byInitial.computeIfAbsent("a", k -> new ArrayList<>()).add("avocado");
        System.out.println(byInitial);

        Map<String, List<String>> broken = new TreeMap<>();
        try {
            broken.putIfAbsent("a", new ArrayList<>()).add("apple");
        } catch (NullPointerException e) {
            System.out.println(e.getMessage());
        }
        System.out.println(broken);
    }
}
```

```text output-of="PutIfAbsentTrap"
{a=[apple, avocado]}
Cannot invoke "java.util.List.add(Object)" because the return value of "java.util.Map.putIfAbsent(Object, Object)" is null
{a=[]}
```

</details>

The message comes from helpful `NullPointerException` messages, on by default since Java 15, and names the call whose result was `null`. The last line shows the state left behind: the empty list was stored, and the `add` never happened.

<Quiz id="q4" />

### Atomicity, and functions that change the map {#atomicity}

On a `HashMap` or a `TreeMap`, none of these methods is thread-safe, like everything else in those classes. On a `ConcurrentHashMap`, the Javadoc promises that `computeIfAbsent`, `computeIfPresent`, `compute` and `merge` run atomically, with the function applied at most once per call. That makes `counts.merge(word, 1L, Long::sum)` on a `ConcurrentHashMap` a correct concurrent counter, as long as the function is short and does not touch the map. The same line on a shared `HashMap` loses counts when two threads update at once. [Synchronized wrappers and concurrent collections](/collections-in-java#concurrent) in the collections chapter covers concurrent collections.

The functions passed to these methods must not change the map themselves. A natural way to break that rule is memoization by recursion, caching each Fibonacci number in a map while computing it, a trap that [composing functions](/composing-functions#memoization) met with a memoizing decorator:

```java id="memo-broken"
    static final Map<Integer, BigInteger> CACHE = new HashMap<>();

    static BigInteger fib(int n) {          // do not do this
        if (n < 2) {
            return BigInteger.valueOf(n);
        }
        return CACHE.computeIfAbsent(n,
                k -> fib(k - 1).add(fib(k - 2)));   // recursion!
    }
```

The call for `n` runs the function, and the function recursively inserts the entries for smaller numbers while the outer `computeIfAbsent` is still in progress. `HashMap` detects this since Java 9 and `TreeMap` since Java 15; both throw `ConcurrentModificationException`. The `HashMap` of Java 8 could silently corrupt itself instead, keeping an entry that `get` could not find afterwards. `ConcurrentHashMap` throws `IllegalStateException` with the message "Recursive update" when the recursion reaches the part of the table that the outer call has locked. With few keys the recursion may never reach that part of the table, and the call returns normally, so a quick test that passes proves nothing. The fix is to do the recursion outside the map method: look the value up with `get`, compute it on a miss, and `put` it afterwards.

<details><summary>The fixed memo, and the broken one on three kinds of map</summary>

```java id="memo-fixed"
    static final Map<Integer, BigInteger> MEMO = new HashMap<>();

    static BigInteger fibFixed(int n) {
        if (n < 2) {
            return BigInteger.valueOf(n);
        }
        BigInteger cached = MEMO.get(n);
        if (cached == null) {
            cached = fibFixed(n - 1).add(fibFixed(n - 2));
            MEMO.put(n, cached);            // after the recursion
        }
        return cached;
    }
```

```text id="memo-out" output-of="memo"
fib: ConcurrentModificationException
fibFixed(90) = 2880067194370816120
```

```java title="RecursiveUpdate.java"
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;
import java.util.concurrent.ConcurrentHashMap;

public class RecursiveUpdate {
    static long fib(Map<Integer, Long> cache, int n) {
        if (n < 2) {
            return n;
        }
        return cache.computeIfAbsent(n, k -> fib(cache, k - 1) + fib(cache, k - 2));
    }

    public static void main(String[] args) {
        List<Map<Integer, Long>> caches =
                List.of(new HashMap<>(), new TreeMap<>(), new ConcurrentHashMap<>());
        for (Map<Integer, Long> cache : caches) {
            String name = cache.getClass().getSimpleName();
            try {
                System.out.println(name + ": " + fib(cache, 30));
            } catch (RuntimeException e) {
                System.out.println(name + ": " + e);
            }
        }
    }
}
```

```text output-of="RecursiveUpdate"
HashMap: java.util.ConcurrentModificationException
TreeMap: java.util.ConcurrentModificationException
ConcurrentHashMap: java.lang.IllegalStateException: Recursive update
```

</details>

The fixed version prints the 90th Fibonacci number, 2,880,067,194,370,816,120, after computing each smaller one once. Memoization itself, including [memoizing suppliers](/laziness-and-memoization#memoizing-supplier) that are safe under threads, is the subject of [Laziness and memoization](/laziness-and-memoization#memoizing-function).

<Quiz id="q5" />

## Counting, grouping and multimaps {#idioms}

Most real uses of the map methods follow a handful of idioms. The first is counting: `merge(word, 1, Integer::sum)` reads as "count one more for this word". For a new word `merge` stores 1, and otherwise it stores the old count plus 1. The second is the multimap, a map from a key to several values. `computeIfAbsent` creates each list the first time its key appears and returns it, so `add` can be chained onto the call. The lambda's parameter is `_`, an unnamed variable (final in Java 22, and covered in [lambda expressions in depth](/lambda-expressions-in-depth#var-unnamed)), which says that the key is not needed to make an empty list. The words are "to be or not to be that is it":

```java id="merge-count"
        Map<String, Integer> counts = new TreeMap<>();
        for (String word : WORDS) {
            counts.merge(word, 1, Integer::sum);
        }

        Map<Integer, List<String>> byLength = new TreeMap<>();
        for (String word : WORDS) {
            byLength.computeIfAbsent(word.length(),
                                     _ -> new ArrayList<>())
                    .add(word);
        }
```

![Six rows, one per word of to, be, or, not, to, be. Each row shows what merge does and the map afterwards: the first four words are absent and get 1; the second to is present and becomes 1 + 1 = 2; the second be becomes 2. The final map is be=2, not=1, or=1, to=2.](figures/merge-counting.svg)

*Figure 3. The counting loop for the first six words.*

After all nine words, "to" and "be" have the count 2 and the other five words have 1. The multimap groups the words by length: seven words of length 2 in the order they came, "not" under 3 and "that" under 4.

The counting loop does the job of `groupingBy` with a `counting()` collector from [grouping with collectors](/collectors-in-depth#grouping), and the program prints the same counts both ways. The two are interchangeable when the input is a stream that you consume once. The loop is the better choice when counts arrive over time, as events in a long-running program, because a collector needs the whole input in one pass. The collector is the better choice when the whole input is at hand, particularly in parallel.

The third idiom keeps the best value per key: `merge` with `Math::max`, or with any `BinaryOperator` that picks one of two values, such as the one returned by `BinaryOperator.minBy`. Values that are themselves collections can be merged too, as long as the function returns a new collection instead of modifying one that may be shared or immutable; the `union` helper copies its first argument into a new `TreeSet`. And since a `null` result removes the key, `merge` can count down and drop entries that reach zero, as `sumOrRemove` does for a shopping cart.

<details><summary>Best value, union and counting down, with the full output</summary>

```java id="merge-rest"
        Map<String, Long> same = WORDS.stream()
                .collect(groupingBy(w -> w, TreeMap::new, counting()));

        Map<String, Integer> best = new TreeMap<>();
        record Score(String player, int points) {}
        List<Score> scores = List.of(new Score("ada", 7),
                new Score("bob", 4), new Score("ada", 9));
        for (Score s : scores) {
            best.merge(s.player(), s.points(), Math::max);
        }

        Map<String, Set<String>> tags = new TreeMap<>();
        tags.merge("java", Set.of("jvm"), MergeIdioms::union);
        tags.merge("java", Set.of("lambda", "jvm"), MergeIdioms::union);

        Map<String, Integer> cart = new TreeMap<>(
                Map.of("apple", 2, "pear", 1));
        cart.merge("pear", -1, MergeIdioms::sumOrRemove);
        cart.merge("apple", -1, MergeIdioms::sumOrRemove);
        System.out.println(cart);
```

```java id="merge-helpers"
    static <T> Set<T> union(Set<T> a, Set<T> b) {
        Set<T> result = new TreeSet<>(a);
        result.addAll(b);
        return result;
    }

    static Integer sumOrRemove(Integer a, Integer b) {
        int sum = a + b;
        return sum == 0 ? null : sum;       // null removes the key
    }
```

```text id="merge-out" output-of="mergeidioms"
{be=2, is=1, it=1, not=1, or=1, that=1, to=2}
{be=2, is=1, it=1, not=1, or=1, that=1, to=2}
{2=[to, be, or, to, be, is, it], 3=[not], 4=[that]}
{ada=9, bob=4}
{java=[jvm, lambda]}
{apple=1}
```

</details>

For the scores ada 7, bob 4 and ada 9, `best` ends with ada 9 and bob 4. Merging the tag sets {jvm} and {lambda, jvm} gives {jvm, lambda}. The cart {apple=2, pear=1} loses its pear and keeps 1 apple.

The idioms also nest. Running balances per account and per currency fit in a `Map<String, Map<String, BigDecimal>>`. To post an amount, `computeIfAbsent` creates the inner map the first time an account appears and returns it, and a `merge` with `BigDecimal::add` adds the amount under its currency. A query chains two `getOrDefault` calls with `Map.of()` and `BigDecimal.ZERO` as the defaults, so an account or currency that has never been seen needs no null check.

> [!WARNING] merge with a shared, mutable value
> A merge function that adds the new set into the old one with `a.addAll(b)` and returns `a` looks efficient. But the first set stored for each key is the caller's own object, and the next merge modifies it. If that object came from `Set.of`, `addAll` throws `UnsupportedOperationException`; if the caller still uses it, the caller sees it change. Either return a new collection, as `union` does, or let `computeIfAbsent` store a collection that the map owns and add to that.

<Quiz id="q6" />

## Sequenced collections used functionally {#sequenced}

Java 21 added three interfaces, `SequencedCollection`, `SequencedSet` and `SequencedMap`, for the collections with a defined encounter order: lists, deques, sorted sets, `LinkedHashSet`, and sorted and linked maps. [The collections chapter](/collections-in-java#sequenced) introduces them; this section shows how they combine with the functional style. Before Java 21, each of these collections had its own way to reach its last element, and a `LinkedHashSet` had none except iterating to the end. Now `getLast()` works on all of them, and code that needs only the ends of a collection can accept any of them as a `SequencedCollection`.

<details><summary>The last element before Java 21, and since</summary>

```java id="last-legacy"
            String l = list.get(list.size() - 1);
            String d = deque.getLast();
            String s = sorted.last();
            String h = null;                    // no direct way
            for (Iterator<String> it = linked.iterator();
                    it.hasNext(); ) {
                h = it.next();
            }
```

```java id="last-modern"
            String l = list.getLast();
            String d = deque.getLast();
            String s = sorted.getLast();
            String h = linked.getLast();
```

</details>

`reversed()` returns a view in the opposite order, and the view writes through: adding at the front of the reversed list adds at the end of the original. For linked sets and maps the new methods also control the order. `addFirst` and `addLast` on a `LinkedHashSet` move an element that is already present, while plain `add` leaves it where it is. On a `LinkedHashMap`, `putFirst` and `putLast` do the same for keys, `firstEntry` and `lastEntry` read the two ends, and `pollFirstEntry` and `pollLastEntry` remove an end and return it:

```java id="seq-map"
        SequencedMap<String, Integer> scores = new LinkedHashMap<>();
        scores.put("ada", 7);
        scores.put("bob", 4);
        scores.putFirst("cy", 9);       // new key, at the front
        scores.putLast("ada", 8);       // existing key, moved
        System.out.println(scores + " " + scores.firstEntry()
                + " " + scores.lastEntry());
        System.out.println(scores.pollFirstEntry() + " " + scores);
        System.out.println(scores.reversed() + " "
                + scores.sequencedKeySet().reversed());
```

![Five rows of chips for a LinkedHashMap. Start: ada=7, bob=4. putFirst cy 9 adds cy at the front. putLast ada 8 replaces the value of ada and moves it to the end, giving cy=9, bob=4, ada=8. pollFirstEntry removes and returns cy=9, leaving bob=4, ada=8. reversed is a view showing ada=8, bob=4.](figures/sequenced-map-moves.svg)

*Figure 4. The map after each call of the program above.*

`putLast("ada", 8)` both replaces the value and moves the key to the end. `pollFirstEntry()` removes the front entry and returns it. `reversed()` and `sequencedKeySet().reversed()` are views in the opposite order, so no entries are copied.

<details><summary>The rest of the program: ends, a reversed list and a linked set</summary>

```java id="seq-rest"
    static <E> String ends(SequencedCollection<E> items) {
        return items.isEmpty() ? "empty"
                : items.getFirst() + ".." + items.getLast();
    }

        List<Integer> numbers = new ArrayList<>(List.of(1, 2, 3));
        List<Integer> backwards = numbers.reversed();   // a view
        backwards.addFirst(4);          // = numbers.addLast(4)
        System.out.println(numbers + " " + backwards);
        System.out.println(ends(numbers) + " " + ends(backwards));

        SequencedSet<String> recent = new LinkedHashSet<>(
                List.of("a.txt", "b.txt", "c.txt"));
        recent.addFirst("c.txt");       // moves an existing element
        recent.addLast("d.txt");
        System.out.println(recent + " first=" + recent.getFirst());
```

```text id="seq-out" output-of="sequenceddemo"
[1, 2, 3, 4] [4, 3, 2, 1]
1..4 4..1
[c.txt, a.txt, b.txt, d.txt] first=c.txt
{cy=9, bob=4, ada=8} cy=9 ada=8
cy=9 {bob=4, ada=8}
{ada=8, bob=4} [ada, bob]
```

</details>

Not every sequenced collection supports every method. A sorted set's order is decided by its comparator, so `addFirst` throws `UnsupportedOperationException` on a `TreeSet` and on its reversed view. `getFirst` on an empty collection throws `NoSuchElementException`. The entries returned by `firstEntry` are snapshots, and `setValue` on them throws. Finally, `Collections` gained `unmodifiableSequencedCollection` and its set and map counterparts, also in Java 21, which are read-only views like the other unmodifiable views.

<details><summary>Where sequenced operations stop</summary>

```text id="seq-jsh" output-of="sequenced"
jshell> var sorted = new TreeSet<>(List.of(3, 1, 2))
sorted ==> [1, 2, 3]

jshell> sorted.addFirst(0)
|  Exception java.lang.UnsupportedOperationException

jshell> var map = new LinkedHashMap<>(Map.of("k", 1))
map ==> {k=1}

jshell> map.firstEntry().setValue(2)
|  Exception java.lang.UnsupportedOperationException: not supported

jshell> List.of().getFirst()
|  Exception java.util.NoSuchElementException

jshell> var deque = new ArrayDeque<>(List.of(1, 2))
deque ==> [1, 2]

jshell> var ro = Collections.unmodifiableSequencedCollection(deque)
ro ==> [1, 2]

jshell> ro.removeFirst()
|  Exception java.lang.UnsupportedOperationException
```

```java title="SortedEnds.java"
import java.util.List;
import java.util.NavigableSet;
import java.util.TreeSet;

public class SortedEnds {
    public static void main(String[] args) {
        NavigableSet<Integer> sorted = new TreeSet<>(List.of(3, 1, 2));
        System.out.println(sorted.reversed() + " first=" + sorted.reversed().getFirst());
        try {
            sorted.reversed().addFirst(0);
        } catch (UnsupportedOperationException e) {
            System.out.println("addFirst: " + e);
        }
    }
}
```

```text output-of="SortedEnds"
[3, 2, 1] first=3
addFirst: java.lang.UnsupportedOperationException
```

</details>

<Quiz id="q7" />

### A least-recently-used cache {#lru-cache}

`putLast` and `pollFirstEntry` are enough for a classic interview exercise: a cache that holds at most a fixed number of entries and, when full, evicts the one used longest ago. Keep the entries in a `LinkedHashMap` ordered from the oldest use to the newest. Every `put` and every successful `get` moves the key to the end with `putLast`, and when the map grows past its capacity, `pollFirstEntry` drops the entry at the front. With capacity 3, put ada, bob and cy; a `get` of ada moves ada to the end; putting dan makes 4 entries, so bob, now at the front, is evicted and the cache holds cy, ada and dan.

<details><summary>The cache, in the Java 21 style and the classic style</summary>

```java title="LruCache.java"
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.SequencedMap;

public class LruCache<K, V> {
    private final SequencedMap<K, V> entries = new LinkedHashMap<>();
    private final int capacity;

    LruCache(int capacity) {
        this.capacity = capacity;
    }

    V get(K key) {
        V value = entries.get(key);
        if (value != null) {
            entries.putLast(key, value);              // move to the most recent end
        }
        return value;
    }

    void put(K key, V value) {
        entries.putLast(key, value);                  // add, or move an existing key
        if (entries.size() > capacity) {
            entries.pollFirstEntry();                 // evict the least recent
        }
    }

    public static void main(String[] args) {
        LruCache<String, Integer> cache = new LruCache<>(3);
        cache.put("ada", 1);
        cache.put("bob", 2);
        cache.put("cy", 3);
        cache.get("ada");
        cache.put("dan", 4);
        System.out.println("putLast/pollFirstEntry: " + cache.entries);

        Map<String, Integer> classic = new LinkedHashMap<>(16, 0.75f, true) {
            @Override
            protected boolean removeEldestEntry(Map.Entry<String, Integer> eldest) {
                return size() > 3;
            }
        };
        classic.put("ada", 1);
        classic.put("bob", 2);
        classic.put("cy", 3);
        classic.get("ada");
        classic.put("dan", 4);
        System.out.println("access order:           " + classic);
    }
}
```

```text output-of="LruCache"
putLast/pollFirstEntry: {cy=3, ada=1, dan=4}
access order:           {cy=3, ada=1, dan=4}
```

</details>

This version cannot store `null` values, because its `get` uses `null` to mean a miss.

> [!DEEPER] Going deeper
> Before Java 21 the standard answer, the one [the collections chapter](/collections-in-java#maps) built for book covers, used the `LinkedHashMap` constructor that takes an initial capacity, a load factor and an `accessOrder` flag. With the flag set to `true`, the map moves an entry to the end on every `get`, and an override of `removeEldestEntry` that returns `size() > capacity` evicts the front entry after each insertion. The program above builds that version as well and prints the same map. One consequence is easy to miss: in an access-ordered map, a `get` that moves an entry is a structural modification, so a `get` inside a loop over the map makes the iterator throw `ConcurrentModificationException` at its next step.

## In place or a new collection {#in-place-or-stream}

The methods of this chapter overlap with streams: both can filter, transform, count and group. The deciding question is almost always whether you want to change a collection or produce a new one. With a list of users, `users.removeIf(u -> !u.active())` changes the list, which someone else may share. A stream with `filter(User::active)` and `toList()` leaves the source untouched and returns a new, unmodifiable list. In a functional design the second is the default ([Immutability](/immutability-in-java)), and the first is for collections that one owner deliberately keeps mutable, such as a cache, a buffer or an accumulating map. When such a collection must leave its owner, the [build mutably, publish immutably](/immutability-in-java#costs) pattern hands out a copy, such as `List.copyOf(result)`.

<details><summary>Both versions in code</summary>

```java id="in-place"
        List<User> users = users();
        users.removeIf(u -> !u.active());       // changes users
```

```java id="new-list"
        List<User> all = users();
        List<User> active = all.stream()        // all is untouched
                .filter(User::active)
                .toList();
```

```text id="cos-out" output-of="collectionsorstreams"
true 3
```

</details>

| Task | In place | New result |
|---|---|---|
| Drop elements | `removeIf` | `filter`, then `toList` |
| Transform elements, same type | `replaceAll` | `map`, then `toList` |
| Transform to another type | not possible | `map` |
| Sort | `List.sort` | `sorted` |
| Count or group, all at once | a loop with `merge` | `groupingBy` |
| Count or group, over time | `merge`, `computeIfAbsent` | not a fit |
| First or last element | `getFirst`, `getLast` | `findFirst`, `reduce((a, b) -> b)` |
| Update one key | `compute`, `merge` | not a fit |

Two rules of thumb follow. Use the collection methods when the collection is yours, a local variable or a private field, and the change is the point. Use a stream when the source must stay unchanged, when the result has a different shape, or when the result goes back to a caller.

<Quiz id="q8" />

**Problem.** A `TreeMap<String, Integer>` holds {apple=3, pear=0, plum=7}. Apply, in order: `merge("pear", 4, Integer::sum)`; `computeIfPresent` on apple with a function that returns `null` when the count is above 2 and the count otherwise; `compute` on kiwi with a function that returns 1 for a missing count and the count plus 1 otherwise; `putIfAbsent("plum", 0)`; and finally `replaceAll` with a function that doubles every count. What does the map hold, and what did `putIfAbsent` return?

> [!SOLUTION] Show solution
>
> 1. `merge` finds pear present with 0 and stores $0 + 4 = 4$: {apple=3, pear=4, plum=7}.
> 2. Apple has 3, which is above 2, so the function returns `null` and apple is removed: {pear=4, plum=7}.
> 3. Kiwi is absent, so `compute` passes `null` and stores 1: {kiwi=1, pear=4, plum=7}.
> 4. Plum is present, so `putIfAbsent` stores nothing and returns the current value, 7.
> 5. `replaceAll` doubles every value:
>
>    $$
>    \begin{aligned}
>    \text{kiwi: } 1 \cdot 2 &= 2,\\
>    \text{pear: } 4 \cdot 2 &= 8,\\
>    \text{plum: } 7 \cdot 2 &= 14.
>    \end{aligned}
>    $$
>
> 6. The map holds {kiwi=2, pear=8, plum=14}, and `putIfAbsent` returned 7.

The counting map and the cache in this chapter are mutable objects kept private by their owner. The next chapter, [Records](/java-records), turns to the opposite kind of value: small immutable carriers of data whose equality, hash code and string form the compiler writes for you.
