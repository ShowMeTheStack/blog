---
title: "The Collections Framework: Lists, Sets, Queues and Maps"
slug: "collections-in-java"
date: "2024-11-29T04:55:09.434Z"
updated: "2026-12-14"
description: "How Java's collection interfaces and classes work and what their operations cost: lists, sets, queues, deques and maps, ordering with Comparable and Comparator, iterators and fail-fast behaviour, sequenced collections, the inside of HashMap, and the collections for threads, weak keys and read-only access."
tags: [java, collections, java-collections-framework, list, set, map, hashmap, iterator, concurrenthashmap]
series: "Java"
series_order: 25
teaches: [collection-interface-hierarchy, arraylist-vs-linkedlist, hashset-linkedhashset-treeset, deque-arraydeque, hashmap-linkedhashmap-treemap, comparable-and-comparator, navigable-sets-and-maps, iterators-and-fail-fast, big-o-of-collection-operations, hashmap-internals-and-treeification, synchronized-vs-concurrent-collections, weakhashmap-identityhashmap, sequenced-collections]
mentions: [equals-hashcode-contract, binary-heap, bst-property, linked-list-vs-array, amortized-loop-counting, consistent-with-equals, map-compute-family, immutable-and-unmodifiable-views, defensive-copying, generic-classes, lambda-expressions, four-kinds-of-method-references, java-memory-model-happens-before, bigdecimal-scale-and-rounding]
prerequisites: [generics-in-java, java-object-methods, introduction-to-functional-programming-in-java]
merged_from: [collections-in-java]
---

An array has a fixed length and offers little beyond indexing. It cannot grow, it has no search or sorted order, and inserting in the middle means moving elements by hand. The Java Collections Framework in `java.util` fills that gap. It defines a few interfaces that describe what a group of objects can do (a list keeps positions, a set refuses duplicates, a map finds values by key), several classes for each interface with different costs, and the helper classes `Collections` and `Arrays` for sorting, searching and wrapping.

This chapter covers the interfaces and the main classes, looks inside `HashMap`, compares costs, and ends with the collections meant for threads, for weak and identity keys, and for read-only access. It uses generics from [the generics chapter](/generics-in-java), lambdas and method references from [the functional chapters](/introduction-to-functional-programming-in-java), and the `equals` and `hashCode` contract from [the Object chapter](/java-object-methods).

## The interface hierarchy {#hierarchy}

Code that uses a collection should depend on what the collection does, so that the data structure can be changed in one place. That is why the framework is built from interfaces. A variable is declared with the interface type and created with a class, as in `List<String> titles = new ArrayList<>();`. Switching to a `LinkedList` later changes only the right-hand side.

`Collection<E>` is the root for groups of elements. It holds the operations every group has: `add`, `remove`, `contains`, `size`, `isEmpty`, `clear`, `iterator` and `toArray`. It extends `Iterable<E>`, which is what lets any collection appear in a for-each loop. Three interfaces refine it:

- `List` keeps elements in positions 0, 1, 2 and so on, and allows duplicates. It adds `get(i)`, `set(i, e)`, `add(i, e)`, `remove(i)` and `indexOf`.
- `Set` holds no two equal elements. `SortedSet` and `NavigableSet` keep them in order.
- `Queue` hands elements out in a defined order, and `Deque` (a double-ended queue) works at both ends.

`Map<K, V>` forms a separate tree. A map stores key-value pairs with unique keys. It is not a `Collection`, although its `keySet()`, `values()` and `entrySet()` methods return collections that view its contents.

![A tree of interfaces and classes. Iterable is at the top, Collection below it, and under Collection three columns: List with ArrayList and LinkedList; Set with HashSet, LinkedHashSet and SortedSet, then NavigableSet and TreeSet below SortedSet; Queue with PriorityQueue and Deque, and under Deque ArrayDeque and LinkedList. A separate tree below starts at Map, with HashMap, LinkedHashMap and SortedMap, then NavigableMap and TreeMap. Interfaces are white boxes and classes grey boxes. A dot marks the types that are sequenced since Java 21: List, LinkedHashSet, SortedSet, Deque, LinkedHashMap and SortedMap.](figures/hierarchy.svg)

*Figure 1. The main collection interfaces and the classes this chapter uses. LinkedList appears twice because it is both a List and a Deque.*

Some interface methods are documented as optional. A collection that does not support one throws `UnsupportedOperationException`; `List.of(1, 2).add(3)` is the usual example. The classes `Vector`, `Stack` and `Hashtable` date from Java 1.0, before the framework existed, and lock on every call. New code uses `ArrayList`, `ArrayDeque` and `HashMap` (or `ConcurrentHashMap`) instead. Finally, `Collections` with an s is a class of static helpers such as `Collections.sort` and `Collections.unmodifiableList`, while `Collection` is the interface.

## Lists: ArrayList and LinkedList {#lists}

An `ArrayList` stores references in an array that is usually longer than the list. The size is the number of slots in use and the capacity is the array's length. `get(i)` and `set(i, e)` index the array directly and cost $O(1)$. Appending writes the next free slot. When the array is full, `ArrayList` allocates a new array half as long again, copies the references across and carries on. A list made with `new ArrayList<>()` gets capacity 10 at its first `add`, then 15, 22 and 33. Filling a new list with 33 elements therefore copies $10 + 15 + 22 = 47$ references in total, about 1.4 per element. That is what "appending is $O(1)$ amortized" means: averaged over many appends, each one costs a constant amount of work. [Performance of algorithms](/performance-of-algorithms) explains amortized cost in general.

Inserting or removing anywhere else costs more. `add(i, e)` moves every element from position i onwards one slot to the right, and `remove(i)` moves them one slot left. In a list of 1000 elements, `add(0, e)` moves all 1000 and an append moves none. The cost is $O(n - i)$.

A `LinkedList` is a doubly linked list. Each element sits in its own node object with references to the previous and the next node, and the list remembers its first and last nodes. Adding or removing at either end changes a few references and costs $O(1)$, and so does inserting or removing at a position that an iterator has already reached. Reaching a position is the slow part: `get(i)` starts from the nearer end and follows links one at a time, so the middle of $n$ nodes is about $n/2$ steps away, which is $O(n)$. The [linked-list chapter](/introduction-to-linked-lists) builds one from scratch.

![Top: an ArrayList holding A to F in slots 0 to 5 of an 8-slot array. Calling add(2, X) moves C, D, E and F one slot right, into slots 3 to 6, and puts X in slot 2. Bottom: a LinkedList of six nodes A to F joined by links in both directions, with first pointing at A and last at F. get(2) starts at first and follows 2 links, from A to B to C.](figures/list-costs.svg)

*Figure 2. Inserting at position 2. The ArrayList shifts the 4 elements after the position; the LinkedList walks to the position link by link.*

In practice `ArrayList` is the default. Moving a block of references is one fast array copy, the array is contiguous memory that caches handle well, and every `LinkedList` node is an extra object with two links. `LinkedList` pays off only when a program inserts and removes at an iterator's position in a long list. For work at the two ends, `ArrayDeque` is faster still.

> [!WARNING] remove(int) or remove(Object)
> `List` has two `remove` methods. `remove(int index)` removes by position and `remove(Object o)` removes the first equal element. For a `List<Integer>`, `list.remove(1)` calls the `int` version, because the compiler prefers a method that needs no boxing. To remove the element whose value is 1, write `list.remove(Integer.valueOf(1))`.

<Quiz id="q1" />

## Sets: HashSet, LinkedHashSet and TreeSet {#sets}

A set answers one question quickly: is this element already here? The three general-purpose sets answer it in different ways, and the difference is visible when you print them. The program below puts the same five words, one of them twice, into each kind of set.

```java title="SetOrders.java"
import java.math.BigDecimal;
import java.util.*;

public class SetOrders {
    public static void main(String[] args) {
        List<String> words = List.of("pear", "fig", "kiwi", "apple", "fig");
        Set<String> hashed = new HashSet<>(words);
        Set<String> linked = new LinkedHashSet<>(words);
        Set<String> sorted = new TreeSet<>(words);
        System.out.println("HashSet        " + hashed);
        System.out.println("LinkedHashSet  " + linked);
        System.out.println("TreeSet        " + sorted);

        Set<String> byLength = new TreeSet<>(Comparator.comparingInt(String::length));
        byLength.addAll(words);
        System.out.println("by length      " + byLength);
        System.out.println("contains plum? " + byLength.contains("plum"));

        List<BigDecimal> prices = List.of(new BigDecimal("2.0"), new BigDecimal("2.00"));
        System.out.println("HashSet size   " + new HashSet<>(prices).size());
        System.out.println("TreeSet size   " + new TreeSet<>(prices).size());
    }
}
```

```text output-of="SetOrders"
HashSet        [apple, pear, kiwi, fig]
LinkedHashSet  [pear, fig, kiwi, apple]
TreeSet        [apple, fig, kiwi, pear]
by length      [fig, pear, apple]
contains plum? true
HashSet size   2
TreeSet size   1
```

`HashSet` keeps its elements in a hash table; underneath it is a `HashMap` whose keys are the elements. It finds an element by its hash code and confirms the match with `equals`, which is why the element class needs both methods to agree, as the [Object chapter](/java-object-methods#hashcode-contract) explains. A class that overrides `equals` without `hashCode` gives a set that cannot find equal elements. The iteration order follows the hash table and is unspecified: it depends on the hash codes and the table size, and it can change as the set grows.

`LinkedHashSet` adds a linked list through its entries, so it iterates in insertion order. Adding "fig" a second time did not move it from second place. `TreeSet` keeps its elements in a red-black tree, a balanced [binary search tree](/binary-search-trees), so it iterates in sorted order, and `add`, `remove` and `contains` cost $O(\log n)$ where the hash sets have expected $O(1)$.

A `TreeSet` calls neither `equals` nor `hashCode`. It decides where an element belongs, and whether it is already present, by comparing it with elements in the tree. The next section explains how objects are compared, and with it the last four lines of the output.

<Quiz id="q2" />

## Comparable and Comparator {#comparing}

A class with one natural order implements `Comparable<T>` and its single method `compareTo`. The call `a.compareTo(b)` returns a negative number when `a` comes first, zero when the two are equal in the ordering, and a positive number when `a` comes second. `String` compares character by character, `Integer` numerically and `LocalDate` chronologically, which is why `new TreeSet<>(words)` sorted the words. A `TreeSet` of a class with no natural order throws `ClassCastException` on the first `add`, and with natural ordering it rejects `null` with a `NullPointerException`.

A `Book` class ordered by catalog number would implement `compareTo` as `Integer.compare(number, other.number)`. Writing `number - other.number` looks equivalent but overflows when the two values are far apart, and the result then has the wrong sign. The same bug appears in C comparators ([function pointers](/function-pointers-are-easy)), and [Comparators, the functional way](/comparators-the-functional-way#bugs) collects it with two other classic comparator bugs.

A `Comparator<T>` is an ordering kept outside the class, so one class can be sorted in many ways. It is a functional interface, so a lambda or a factory method creates one: `Comparator.comparingInt(String::length)` orders strings by length, `thenComparing(...)` breaks ties with a second key, and `reversed()` flips the order. `list.sort(cmp)` sorts a list, and `new TreeSet<>(cmp)` and `new TreeMap<>(cmp)` use the comparator instead of the natural order. The [functional comparators chapter](/comparators-the-functional-way#api) covers the whole API.

The `compareTo` contract requires the sign to flip when the arguments are swapped and the order to be transitive. It also strongly recommends that `compareTo` returns 0 exactly when `equals` returns true, which is called being consistent with equals. When an ordering is not, sorted sets and maps follow the ordering. The output shows two cases. The length comparator treats "pear" and "kiwi" as the same element, so the tree keeps "pear", drops "kiwi" and even reports that it contains "plum", a word that was never added. `BigDecimal.compareTo` ignores the scale while `equals` does not, so 2.0 and 2.00 are two elements in a `HashSet` and one in a `TreeSet`. A `TreeMap` behaves the same way: a `put` whose key compares as equal to an existing key replaces that entry's value and keeps the old key.

<Quiz id="q3" />

## Queues, deques and priority queues {#queues}

`Queue` methods come in two forms that differ only in how they report failure.

| Operation | Throws | Returns false or null |
|---|---|---|
| insert at the tail | `add(e)` | `offer(e)` |
| remove the head | `remove()` | `poll()` |
| look at the head | `element()` | `peek()` |

`offer` returns false when a queue with a size limit is full, and `poll` and `peek` return null when the queue is empty. The throwing forms suit code that expects the queue to have room or an element at that point, and the other forms suit code that checks. `Deque` has each method for both ends (`offerFirst`, `pollLast`, `peekFirst` and so on) and adds the stack methods `push`, `pop` and `peek`, which work at the front.

`ArrayDeque` implements `Deque` with a circular array: the head and tail indices move around the array, so nothing is ever shifted and both ends cost amortized $O(1)$. It is the class to use for a stack and for a first-in, first-out queue in single-threaded code, and it is faster than `Stack` and `LinkedList` for both jobs. It refuses `null` elements, because `poll` and `peek` use null to mean empty.

`PriorityQueue` hands out the smallest element first, by natural order or by a comparator. It is a binary heap stored in an array, so `offer` and `poll` cost $O(\log n)$ and `peek` costs $O(1)$. Heap order only promises that each element is no larger than its two children, so printing the queue or iterating over it does not give sorted order; only repeated `poll` calls do. `remove(Object)` and `contains` search the whole array and cost $O(n)$. The [heaps chapter](/heaps-priority-queues-and-heapsort) explains how the heap is kept in order.

The next program keeps a waiting list for a popular book and an undo stack, both as `ArrayDeque`, and then prints a `PriorityQueue` of due dates in two ways.

<details><summary>Full program</summary>

```java title="WaitingList.java"
import java.util.*;

public class WaitingList {
    public static void main(String[] args) {
        Queue<String> waiting = new ArrayDeque<>();      // first in, first out
        waiting.offer("asha");
        waiting.offer("ravi");
        waiting.offer("meera");
        System.out.println("peek " + waiting.peek() + ", poll " + waiting.poll() + ", left " + waiting);

        Deque<String> undo = new ArrayDeque<>();         // last in, first out
        undo.push("borrow 101");
        undo.push("borrow 104");
        undo.push("return 101");
        System.out.println("pop " + undo.pop() + ", then peek " + undo.peek());

        Queue<String> empty = new ArrayDeque<>();
        System.out.println("poll on empty: " + empty.poll());
        try {
            empty.remove();
        } catch (NoSuchElementException e) {
            System.out.println("remove on empty: NoSuchElementException");
        }

        Queue<Integer> dueInDays = new PriorityQueue<>(List.of(9, 4, 7, 1, 5));
        System.out.println("printed " + dueInDays);
        List<Integer> polled = new ArrayList<>();
        while (!dueInDays.isEmpty()) {
            polled.add(dueInDays.poll());
        }
        System.out.println("polled  " + polled);
    }
}
```

```text output-of="WaitingList"
peek asha, poll asha, left [ravi, meera]
pop return 101, then peek borrow 104
poll on empty: null
remove on empty: NoSuchElementException
printed [1, 4, 7, 9, 5]
polled  [1, 4, 5, 7, 9]
```

</details>

The printed order `[1, 4, 7, 9, 5]` is the heap's array: 1 at the root, 4 and 7 as its children, and 9 and 5 as the children of 4. Each parent is smaller than its children, which is all a heap guarantees.

## Maps: HashMap, LinkedHashMap and TreeMap {#maps}

The core `Map` operations are `put(k, v)`, which returns the value previously stored under `k` or null, `get(k)`, which returns null for a missing key, and `containsKey`, `remove` and `size`. When null values are allowed, a null from `get` is ambiguous, and `containsKey` or `getOrDefault(k, fallback)` tells the two cases apart. To visit every pair, loop over `entrySet()` and call `getKey()` and `getValue()` on each `Map.Entry`; looping over `keySet()` and calling `get` for each key repeats a lookup per key. The functional methods `computeIfAbsent`, `merge` and `forEach` are covered in [the functional collections API](/functional-collections-api#map-methods).

The three maps mirror the three sets, and each set is in fact built on the matching map. `HashMap` has expected $O(1)$ operations and unspecified order, and it allows one null key and any number of null values. `TreeMap` keeps the keys sorted with $O(\log n)$ operations, using `compareTo` or a comparator, and with natural ordering it rejects a null key. `LinkedHashMap` is a `HashMap` with a doubly linked list through its entries, which by default keeps insertion order. Created with `new LinkedHashMap<>(16, 0.75f, true)`, it keeps access order instead: every `get` or `put` of a key moves its entry to the end, so the first entry is the least recently used. The map calls `removeEldestEntry` after inserting each new key, and overriding it turns the map into an LRU (least recently used) cache. The whole cache is a small subclass:

```java title="LruCache.java" id="lru-recent"
    static class Recent<K, V> extends LinkedHashMap<K, V> {
        private final int capacity;

        Recent(int capacity) {
            super(16, 0.75f, true);              // true: iterate in access order
            this.capacity = capacity;
        }

        @Override
        protected boolean removeEldestEntry(Map.Entry<K, V> eldest) {
            return size() > capacity;            // asked after each new entry
        }
    }
```

<details><summary>Full program</summary>

```java title="LruCache.java"
import java.util.LinkedHashMap;
import java.util.Map;

public class LruCache {
    static class Recent<K, V> extends LinkedHashMap<K, V> {
        private final int capacity;

        Recent(int capacity) {
            super(16, 0.75f, true);              // true: iterate in access order
            this.capacity = capacity;
        }

        @Override
        protected boolean removeEldestEntry(Map.Entry<K, V> eldest) {
            return size() > capacity;            // asked after each new entry
        }
    }

    public static void main(String[] args) {
        Recent<Integer, String> covers = new Recent<>(3);
        covers.put(101, "Dune");
        covers.put(104, "Emma");
        covers.put(110, "Ulysses");
        covers.get(101);                         // 101 becomes the most recent
        covers.put(115, "Beloved");              // too many: the eldest, 104, goes
        System.out.println(covers);
        System.out.println("first " + covers.firstEntry() + ", last " + covers.lastEntry());
        System.out.println("reversed keys " + covers.reversed().keySet());
        System.out.println("put(110, ...) returned " + covers.put(110, "Ulysses, 2nd ed."));
        System.out.println("get(999) returned " + covers.get(999));
        System.out.println(covers.keySet());
    }
}
```

```text output-of="LruCache"
{110=Ulysses, 101=Dune, 115=Beloved}
first 110=Ulysses, last 115=Beloved
reversed keys [115, 101, 110]
put(110, ...) returned Ulysses
get(999) returned null
[101, 115, 110]
```

</details>

The full program makes a cache of at most three book covers and prints the lines shown in its box. After `get(101)`, book 101 is more recent than 104 and 110, so adding 115 evicts 104. The second `put(110, ...)` returns the old value and moves 110 to the most recent end, while the failed `get(999)` changes nothing.

A key must not change in a way that affects `equals` and `hashCode`, or `compareTo` in a `TreeMap`, while it is in a map. The map would search the wrong bucket or the wrong branch of the tree and lose the entry. The [Object chapter](/java-object-methods#mutable-keys) shows this bug with a `HashSet`.

## Navigable sets and maps {#navigable}

`TreeSet` and `TreeMap` implement `NavigableSet` and `NavigableMap`, which search relative to a value that need not be present. `floor(x)` returns the greatest element less than or equal to `x`, `ceiling(x)` the least element greater than or equal to `x`, and `lower(x)` and `higher(x)` are the strict versions. Each returns null when no such element exists. Range views follow one rule: the lower bound is included and the upper bound is excluded unless a boolean argument says otherwise. `headSet(to)` is everything below `to`, `tailSet(from)` is everything from `from` upwards, and `subSet(from, to)` is the half-open range between them. The map methods have the same names ending in `Key` or `Entry` (`floorKey`, `ceilingEntry`), and the map views are `headMap`, `tailMap` and `subMap`. `first()`, `last()`, `pollFirst()` and `descendingSet()` complete the set.

```java title="FineBands.java"
import java.util.*;

public class FineBands {
    public static void main(String[] args) {
        NavigableSet<Integer> shelf = new TreeSet<>(List.of(101, 104, 110, 115, 120));
        System.out.println("floor(112)   " + shelf.floor(112));
        System.out.println("ceiling(112) " + shelf.ceiling(112));
        System.out.println("lower(110)   " + shelf.lower(110));
        System.out.println("higher(110)  " + shelf.higher(110));
        System.out.println("headSet(110)       " + shelf.headSet(110));
        System.out.println("headSet(110, true) " + shelf.headSet(110, true));
        System.out.println("tailSet(110)       " + shelf.tailSet(110));
        System.out.println("subSet(104, 115)   " + shelf.subSet(104, 115));

        SortedSet<Integer> early = shelf.headSet(110);
        shelf.add(102);
        System.out.println("view after add     " + early);

        NavigableMap<Integer, Integer> finePerDay = new TreeMap<>();
        finePerDay.put(1, 2);      // 1 to 7 days late: 2 rupees a day
        finePerDay.put(8, 5);      // 8 to 14 days late: 5 rupees a day
        finePerDay.put(15, 10);    // 15 days or more: 10 rupees a day
        for (int days : List.of(3, 8, 20)) {
            System.out.println(days + " days late: " + finePerDay.floorEntry(days).getValue() + " a day");
        }
    }
}
```

```text output-of="FineBands"
floor(112)   110
ceiling(112) 115
lower(110)   104
higher(110)  115
headSet(110)       [101, 104]
headSet(110, true) [101, 104, 110]
tailSet(110)       [110, 115, 120]
subSet(104, 115)   [104, 110]
view after add     [101, 102, 104]
3 days late: 2 a day
8 days late: 5 a day
20 days late: 10 a day
```

![A number line with the shelf's catalog numbers 101, 104, 110, 115 and 120. A query at 112 has an arrow left to 110 labelled floor and an arrow right to 115 labelled ceiling. Below, three bars: headSet(110) runs from 101 to an open circle at 110 and holds 101 and 104; tailSet(110) starts at a filled circle at 110 and holds 110, 115 and 120; subSet(104, 115) runs from a filled circle at 104 to an open circle at 115 and holds 104 and 110.](figures/navigable.svg)

*Figure 3. floor and ceiling around 112, and the three range views. A filled circle is an included bound, an open circle an excluded one.*

The views are live: they read through to the set, so 102, added after `early` was created, appears in it. Adding an element outside a view's range through the view throws `IllegalArgumentException`. The fine table shows a common `NavigableMap` pattern: each key is the start of a band, and `floorEntry(days)` finds the band that contains a value, so 8 days falls in the band that starts at 8 and 20 days in the band that starts at 15.

<Quiz id="q4" />

## Iterators and fail-fast behaviour {#iterators}

An `Iterator` walks a collection with `hasNext()` and `next()`, and its `remove()` deletes the element that `next()` returned last. The for-each loop is shorthand for exactly this: `for (Integer days : loans)` calls `loans.iterator()` and then loops on `hasNext` and `next`. A `ListIterator`, from `list.listIterator()`, can also move backwards, replace the current element with `set` and insert with `add`.

Most `java.util` collections keep a modification count, which every structural change such as `add`, `remove` or `clear` increases; `set` does not count. An iterator records the count when it is created and compares it on each `next()`. If anything other than the iterator itself has changed the collection, `next()` throws `ConcurrentModificationException`. This is called fail-fast behaviour, and it happens in a single thread as easily as with several.

```java title="RemoveWhileIterating.java"
import java.util.*;
import java.util.concurrent.CopyOnWriteArrayList;

public class RemoveWhileIterating {
    public static void main(String[] args) {
        List<Integer> loans = new ArrayList<>(List.of(3, 12, 7, 15, 9));
        try {
            for (Integer days : loans) {
                if (days > 10) loans.remove(days);
            }
        } catch (ConcurrentModificationException e) {
            System.out.println("for-each threw CME, list is now " + loans);
        }
        for (Iterator<Integer> it = loans.iterator(); it.hasNext(); ) {
            if (it.next() > 10) it.remove();
        }
        System.out.println("after Iterator.remove: " + loans);

        List<Integer> copy = new CopyOnWriteArrayList<>(List.of(3, 12, 7));
        for (Integer days : copy) {
            copy.add(days * 2);
        }
        System.out.println("copy-on-write: " + copy);
        copy.removeIf(days -> days > 10);
        System.out.println("removeIf: " + copy);
    }
}
```

```text output-of="RemoveWhileIterating"
for-each threw CME, list is now [3, 7, 15, 9]
after Iterator.remove: [3, 7, 9]
copy-on-write: [3, 12, 7, 6, 24, 14]
removeIf: [3, 7, 6]
```

The for-each loop removed 12 through the list itself (`days` is an `Integer`, so this is `remove(Object)`), and the next call to `next()` saw the changed count and threw, leaving `[3, 7, 15, 9]`. `Iterator.remove` updates the iterator's own record and is safe, and `removeIf` does the same job in one line. Fail-fast checking is a best-effort aid for finding bugs. Because the check happens only in `next()`, some removals slip past it (question 5 below shows one), so no program should rely on catching the exception.

A `CopyOnWriteArrayList` behaves differently. Its iterator reads a snapshot, the array as it was when the loop began, so the loop above added three doubled values without visiting them and without an exception. The iterators of the `java.util.concurrent` collections are often called fail-safe; the package documentation calls most of them weakly consistent. They never throw `ConcurrentModificationException`, and they may or may not show changes made during the loop.

<Quiz id="q5" />

## Sequenced collections {#sequenced}

Before Java 21 there was no common way to ask an ordered collection for its first or last element. A list used `get(0)` and `get(size() - 1)`, a `Deque` used `getFirst`, a `SortedSet` used `first()`, and a `LinkedHashSet` had to be iterated to the end. Java 21 added three interfaces above the ordered types (JEP 431), marked with dots in Figure 1.

- `SequencedCollection` has `getFirst`, `getLast`, `addFirst`, `addLast`, `removeFirst`, `removeLast`, and `reversed()`, which returns a reverse-ordered view. `List` and `Deque` extend it, and `LinkedHashSet` and `SortedSet` are sequenced through `SequencedSet`.
- `SequencedMap` has `firstEntry`, `lastEntry`, `pollFirstEntry`, `pollLastEntry`, `putFirst`, `putLast`, `reversed()` and sequenced views of its keys, values and entries. `LinkedHashMap` and `SortedMap`, and so `TreeMap`, are sequenced maps.

`HashSet` and `HashMap` have no defined order and are not sequenced. A method that would break a collection's own ordering throws `UnsupportedOperationException`: a `TreeSet` decides positions itself, so `addFirst` on it throws. In the LRU program, `firstEntry()` and `lastEntry()` name the least and the most recently used entries, and `reversed()` lists the keys from most to least recent without copying the map.

## Inside HashMap {#hashmap-internals}

A `HashMap` relies on two rules from the Object chapter: equal keys must have equal hash codes, and a key's hash code must not change while the key is in the map. This section shows why.

A `HashMap` is an array of buckets, called the table, whose length $n$ is always a power of two (16 by default). A call to `put(k, v)` takes three steps:

1. Compute `h = k.hashCode()` and spread it with `h ^ (h >>> 16)`, which mixes the high 16 bits into the low 16.
2. Pick the bucket at index `hash & (n - 1)`. For $n = 16$ this keeps the low 4 bits, which is the remainder of a non-negative hash divided by 16.
3. Search the entries already in that bucket. If one has the same hash and a key that is `==` or `equals` to `k`, its value is replaced. Otherwise a new entry joins the bucket.

`get(k)` repeats the same steps and returns the value of the matching entry. Two keys in the same bucket are a collision; they share the bucket as a short linked list, and lookups tell them apart with `equals`. The program in the box below computes the bucket indices the same way; its output is shown under it.

<details><summary>Full program</summary>

```java title="BucketIndex.java"
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public class BucketIndex {
    static int spread(Object key) {          // what HashMap does with hashCode()
        int h = key.hashCode();
        return h ^ (h >>> 16);
    }

    public static void main(String[] args) {
        for (Object key : List.of("Aa", "BB", 101, 117, 133)) {
            int hash = spread(key);
            System.out.printf("%-3s hashCode %4d   of 16: %2d   of 32: %2d%n",
                    key, key.hashCode(), hash & 15, hash & 31);
        }
        Map<String, Integer> copies = new HashMap<>();
        copies.put("Aa", 1);
        copies.put("BB", 2);
        System.out.println("Aa -> " + copies.get("Aa") + ", BB -> " + copies.get("BB"));
    }
}
```

</details>

```text output-of="BucketIndex"
Aa  hashCode 2112   of 16:  0   of 32:  0
BB  hashCode 2112   of 16:  0   of 32:  0
101 hashCode  101   of 16:  5   of 32:  5
117 hashCode  117   of 16:  5   of 32: 21
133 hashCode  133   of 16:  5   of 32:  5
Aa -> 1, BB -> 2
```

"Aa" and "BB" are a well-known pair of strings with the same hash code, 2112, so they always share a bucket, and the map keeps them apart with `equals`. The catalog numbers 101, 117 and 133 differ by 16, so in a table of 16 buckets all three land in bucket 5.

![Left: a table of 16 buckets numbered 0 to 15. Bucket 0 holds a chain Aa then BB, bucket 5 a chain 101, 117, 133, and the other buckets are empty. Right: the table after it doubles to 32 buckets. Bucket 0 still holds Aa and BB, bucket 5 holds 101 and 133, and 117 has moved to bucket 21.](figures/hashmap-buckets.svg)

*Figure 4. Collisions share a bucket. After the table doubles, each entry stays at index i or moves to i + 16.*

**Load factor and resizing.** The load factor, 0.75 by default, is the ratio of entries to buckets at which the table grows. A default `HashMap` creates its table of 16 at the first `put`, with a threshold of $16 \times 0.75 = 12$ entries. The 13th entry doubles the table to 32 buckets, with a new threshold of 24, and moves every entry to its new bucket. With a power-of-two table that decision is cheap: the index gains one more bit of the hash, so each entry either stays at index $i$ or moves to $i + 16$. In the output, 101 and 133 stay in bucket 5 and 117 moves to bucket 21. One resize costs $O(n)$, but because the table doubles, `put` stays $O(1)$ amortized, as appending to an `ArrayList` does. When the number of entries is known in advance, size the map for it. `new HashMap<>(100)` is a trap: it creates 128 buckets with a threshold of 96, so the 97th entry still triggers a resize. Since Java 19, `HashMap.newHashMap(100)` computes a table large enough for 100 entries.

**Tree bins.** A poor `hashCode`, or keys chosen by an attacker, can put many keys in one bucket, and every lookup then walks a long list. Since Java 8 (JEP 180), when a bucket that already holds 8 entries receives another, `HashMap` turns that bucket into a red-black tree, provided the table has at least 64 buckets; a smaller table is doubled instead. A tree bin turns back into a list when a resize leaves it with 6 entries or fewer. For keys that implement `Comparable`, a lookup in a tree bin costs $O(\log n)$, so the worst case of a lookup is $O(\log n)$ instead of $O(n)$.

> [!DEEPER] Going deeper
> - The spreading step exists because the index uses only the low bits of the hash. The keys 5 and 65541 differ only in bit 16 ($65541 = 65536 + 5$), so without spreading both would land in bucket 5 of 16. With it, the hash of 65541 becomes 65540 and lands in bucket 4.
> - A tree bin orders keys by hash first, then by `compareTo` when the keys are `Comparable` and of the same class. Keys that are not comparable fall back to their class names and identity hash codes for insertion, and a lookup may then have to search both subtrees, so for such keys with equal hashes the worst case remains $O(n)$. `String` and the wrapper classes are comparable, which protects the common cases.
> - `HashSet` stores each element as a key of its internal `HashMap` with one shared dummy value. A null key has hash 0 and always lives in bucket 0.
> - Interviewers often ask what happens on a collision. The answer has three parts: both entries share the bucket, `equals` separates them on lookup, and a bucket that grows past 8 entries in a table of at least 64 buckets becomes a tree.

<Quiz id="q6" />

## The cost of common operations {#big-o}

The table collects the costs from the sections above, with $n$ the number of elements. "Expected" assumes hash codes that spread keys evenly over the buckets. [Performance of algorithms](/performance-of-algorithms) defines the notation.

| Collection | Cheap | Expensive |
|---|---|---|
| ArrayList | `get`, `set`, append: $O(1)$, append amortized | `add(i, e)`, `remove(i)`: $O(n - i)$; `contains`: $O(n)$ |
| LinkedList | add or remove at an end or at an iterator: $O(1)$ | `get(i)`, `contains`: $O(n)$ |
| ArrayDeque | add or remove at an end: $O(1)$ amortized | `contains`, `remove(Object)`: $O(n)$ |
| PriorityQueue | `peek`: $O(1)$; `offer`, `poll`: $O(\log n)$ | `contains`, `remove(Object)`: $O(n)$ |
| HashSet, HashMap, LinkedHashSet, LinkedHashMap | `add`, `remove`, `contains`, `get`, `put`: $O(1)$ expected | worst case $O(\log n)$ with `Comparable` keys, $O(n)$ otherwise |
| TreeSet, TreeMap | `size`: $O(1)$; iteration: $O(1)$ amortized per element | every lookup and update, including `floor` and `ceiling`: $O(\log n)$ |
| CopyOnWriteArrayList | `get`, iteration: $O(1)$ per element, no locking | every write copies the array: $O(n)$ |

Big-O hides constant factors, and they matter. `ArrayList` beats `LinkedList` on nearly every workload, and `HashMap` beats `TreeMap` unless the program needs sorted order or range queries.

<Quiz id="q7" />

## Synchronized wrappers and concurrent collections {#concurrent}

None of the general-purpose classes above is safe for several threads at once. Two threads calling `put` on a `HashMap` at the same time can lose an entry or corrupt the table, and two threads calling `add` on an `ArrayList` can lose elements or throw `ArrayIndexOutOfBoundsException`. [Java threads](/introduction-to-multithreading-in-java#race) explains why. This section lists the tools.

`Collections.synchronizedList(list)`, `synchronizedMap` and their relatives return a wrapper whose every method locks the wrapper object. Each single call is then safe, but two problems remain. A loop over the collection is many calls, so the program must hold the lock for the whole loop with `synchronized (list) { ... }`. And a check followed by an action, such as `if (!map.containsKey(k)) map.put(k, v)`, is two locked calls with a gap in which another thread can act. The legacy `Vector` and `Hashtable` have the same one-lock design built in, so only one thread at a time can use them.

The collections in `java.util.concurrent` are designed for sharing.

- `ConcurrentHashMap` reads without locking. Since Java 8, a `put` into an empty bucket installs the entry with a single [compare-and-set (CAS)](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#atomics) instruction, and a `put` into an occupied bucket locks only that bucket's first entry, so threads working on different buckets do not wait for each other. Java 7 instead split the map into 16 segments, each with its own lock. The map offers atomic compound operations (`putIfAbsent`, `computeIfAbsent`, `merge`) and weakly consistent iterators, and it rejects null keys and values: in a shared map a null from `get` could not distinguish a missing key from a key mapped to null, and a follow-up `containsKey` could be out of date by the time it ran. `Hashtable` also rejects nulls, while `HashMap` allows them and is not thread-safe at all.
- `CopyOnWriteArrayList` and `CopyOnWriteArraySet` copy the whole array on every write, which costs $O(n)$, so reads and iteration need no lock and every iterator sees a snapshot. They suit lists that are read far more often than they change, such as a list of event listeners. Their iterators do not support `remove`.
- The `BlockingQueue` classes, such as `ArrayBlockingQueue`, make a consumer wait until an element arrives; the [java.util.concurrent chapter](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#conditions) builds one from a lock and conditions. `ConcurrentSkipListMap` is a sorted concurrent map.

<details><summary>Full program</summary>

```java title="SharedCollections.java"
import java.util.*;
import java.util.concurrent.ConcurrentHashMap;

public class SharedCollections {
    public static void main(String[] args) {
        List<String> clerks = Collections.synchronizedList(new ArrayList<>());
        clerks.add("asha");
        clerks.add("ravi");
        synchronized (clerks) {                     // a loop is many calls: hold the lock for all of them
            for (String clerk : clerks) {
                System.out.println("on duty: " + clerk);
            }
        }

        Map<Integer, Integer> copies = new ConcurrentHashMap<>();
        copies.merge(101, 1, Integer::sum);         // atomic read-modify-write
        copies.merge(101, 1, Integer::sum);
        copies.putIfAbsent(104, 3);
        copies.putIfAbsent(104, 9);                 // 104 is present: no change
        System.out.println("101 -> " + copies.get(101) + ", 104 -> " + copies.get(104));
        try {
            copies.put(110, null);
        } catch (NullPointerException e) {
            System.out.println("put(110, null) threw NullPointerException");
        }
    }
}
```

```text output-of="SharedCollections"
on duty: asha
on duty: ravi
101 -> 2, 104 -> 3
put(110, null) threw NullPointerException
```

</details>

<Quiz id="q8" />

## WeakHashMap and IdentityHashMap {#special-maps}

`WeakHashMap` holds its keys through weak references, so an entry does not keep its key alive. When the garbage collector finds that no ordinary (strong) reference to a key remains, it clears the weak reference, and the map drops the entry the next time it is used. This suits data attached to objects that the map does not own, such as metadata about objects managed elsewhere, which should disappear with them. Three cautions apply.

- A string literal is interned: the JVM keeps it reachable for as long as the class that uses it is loaded. A literal used as a key therefore stays in a `WeakHashMap` for good.
- Values are held strongly. A value that refers to its own key keeps the key reachable, and that entry is never removed.
- `System.gc()` is only a request, and the moment an entry disappears cannot be predicted, so a `WeakHashMap` is no substitute for a cache with a size limit.

Weak references and the collector are covered in [inside the JVM](/inside-the-jvm-memory-class-loading-and-gc#references).

`IdentityHashMap` compares keys with `==` and hashes them with `System.identityHashCode`, ignoring the keys' own `equals` and `hashCode`. It deliberately breaks the general `Map` contract, which is defined in terms of `equals`. It is meant for algorithms that track objects themselves, such as a deep copy or a serializer that must remember which objects of a possibly cyclic graph it has already visited.

<details><summary>Full program</summary>

```java title="SpecialMaps.java"
import java.util.*;

public class SpecialMaps {
    public static void main(String[] args) throws InterruptedException {
        String first = new String("Dune");
        String second = new String("Dune");             // equal, but a different object
        Map<String, Integer> byEquals = new HashMap<>();
        Map<String, Integer> byIdentity = new IdentityHashMap<>();
        byEquals.put(first, 1);
        byEquals.put(second, 2);
        byIdentity.put(first, 1);
        byIdentity.put(second, 2);
        System.out.println("HashMap size " + byEquals.size() + ", IdentityHashMap size " + byIdentity.size());

        Map<Object, String> weak = new WeakHashMap<>();
        Object cover = new Object();
        String title = "Emma";                          // a literal: interned by the JVM
        weak.put(cover, "new object key");
        weak.put(title, "literal key");
        cover = null;
        title = null;                                   // neither variable refers to its key now
        for (int tries = 0; tries < 50 && weak.size() > 1; tries++) {
            System.gc();                                // a request, not a command
            Thread.sleep(20);
        }
        System.out.println("WeakHashMap still holds " + weak.values());
    }
}
```

```text output-of="SpecialMaps"
HashMap size 1, IdentityHashMap size 2
WeakHashMap still holds [literal key]
```

</details>

In the output, two equal strings are one key in the `HashMap` and two keys in the `IdentityHashMap`. After a few requests for collection, the entry whose key was a new `Object` has gone, and the entry with the literal key remains.

## Unmodifiable views and copies {#unmodifiable}

A class that stores a list and returns it from a getter lets every caller change it. In the program below, a caller adds 999 to a member's loans through `leakyLoans()`, and the member cannot stop it. There are two fixes.

- `Collections.unmodifiableList(list)` returns a read-only view. Writes through the view throw `UnsupportedOperationException`, but changes to the underlying list show through it.
- `List.copyOf(list)` (Java 10) returns an unmodifiable copy that later changes do not affect, and `List.of(...)` (Java 9) builds one from values. Both reject null elements, and even `contains(null)` on them throws `NullPointerException`. They are unmodifiable only one level deep: mutable elements can still change.

`Arrays.asList(array)` is a third kind: a fixed-size list backed by the array, where `set` works and writes through to the array while `add` and `remove` throw. The [immutability chapter](/immutability-in-java#views) treats these differences in depth.

<details><summary>Full program</summary>

```java title="LeakyGetter.java"
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

class Member {
    private final List<Integer> loans = new ArrayList<>();

    void borrow(int catalogNumber) { loans.add(catalogNumber); }

    List<Integer> leakyLoans() { return loans; }

    List<Integer> loansView() { return Collections.unmodifiableList(loans); }

    List<Integer> loansCopy() { return List.copyOf(loans); }
}

public class LeakyGetter {
    public static void main(String[] args) {
        Member asha = new Member();
        asha.borrow(101);
        asha.leakyLoans().add(999);                     // a caller edits Member's own list
        List<Integer> view = asha.loansView();
        List<Integer> copy = asha.loansCopy();
        asha.borrow(102);
        System.out.println("view " + view + ", copy " + copy);
        try {
            view.add(103);
        } catch (UnsupportedOperationException e) {
            System.out.println("view.add threw UnsupportedOperationException");
        }
        try {
            copy.contains(null);
        } catch (NullPointerException e) {
            System.out.println("copy.contains(null) threw NullPointerException");
        }
    }
}
```

```text output-of="LeakyGetter"
view [101, 999, 102], copy [101, 999]
view.add threw UnsupportedOperationException
copy.contains(null) threw NullPointerException
```

</details>

The view shows book 102, borrowed after the view was taken, and the copy does not.

## Choosing a collection {#choosing}

Most choices come down to three questions. Are elements found by position, by value or by key? Must the order be insertion order, sorted order, or does order not matter? Will several threads share the collection? `ArrayList`, `HashSet` and `HashMap` are the defaults. The linked versions add insertion order, the tree versions add sorting and range queries, `ArrayDeque` serves stacks and queues, `PriorityQueue` serves smallest-first processing, and the concurrent classes serve shared data.

**Problem.** A library keeps four groups of data. (a) The members waiting for a popular book, served in order of arrival. (b) The catalog, looked up by catalog number and printed in catalog-number order. (c) The members who borrowed something today, each listed once, in the order they first came in. (d) The overdue loans, where the loan due earliest is handled first. Choose a collection for each.

> [!SOLUTION] Show solution
> 1. (a) needs first-in, first-out order, so use an `ArrayDeque<Member>` through the `Queue` interface: `offer` at the tail and `poll` at the head, both $O(1)$.
> 2. (b) needs lookup by key and sorted keys, so use a `TreeMap<Integer, Book>`. `get` costs $O(\log n)$ and iteration follows catalog numbers; `subMap` also gives any range of numbers. A `HashMap` would look up faster but would have to be sorted before every printout.
> 3. (c) needs uniqueness and insertion order, so use a `LinkedHashSet<Member>`. A member who borrows twice is added once, and `Member` must implement `equals` and `hashCode` consistently.
> 4. (d) needs the smallest element first, so use a `PriorityQueue<Loan>` ordered by due date with a comparator. `poll` returns the earliest loan in $O(\log n)$; iterating over the queue would not give due-date order.

The next chapter, [classic Java I/O](/traditional-java-io), saves a catalog like this one to a file and reads it back.
