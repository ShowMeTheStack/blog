---
title: "Collectors in Depth: Grouping, Partitioning, toMap and teeing"
slug: "collectors-in-depth"
date: "2026-12-14"
updated: "2026-12-14"
description: "A collector is a ready-made recipe for collect. This chapter covers the collectors in java.util.stream.Collectors: lists, sets and maps, duplicate keys and merge functions, summaries, grouping with downstream collectors, partitioning, the adapters, teeing, concurrent collectors, and how each one treats null."
tags: [java, streams, collectors, groupingby, partitioningby, tomap, teeing, downstream-collectors]
series: "Java"
series_order: 39
teaches: [tomap-key-collisions, summarizing-collectors, joining-collector, downstream-collectors, multi-level-grouping, collector-adapters, collectingandthen, teeing, concurrent-collectors, tounmodifiable-collectors, collectors-groupingby, collectors-tolist-toset-tomap, groupingby-partitioningby-joining]
mentions: [mutable-reduction-collect, stream-tolist-vs-collectors-tolist, collector-characteristics, records, optional, hashmap-linkedhashmap-treemap, enumset-and-enummap, map-merge-idioms, parallel-streams-forkjoin, immutable-and-unmodifiable-views, collection-factories, map-entry-comparators]
prerequisites: [mutable-reduction-collect, reduce, hashmap-linkedhashmap-treemap, comparator-key-extractors]
merged_from: []
---

[The terminal operation `collect`](/stream-terminal-operations#mutable) builds a result from three functions: a supplier that creates an empty container, an accumulator that adds one element to it, and a combiner that merges two containers in a parallel run. Writing those functions for every grouping would be tedious, so the Streams API bundles them, together with an optional finishing step, into one object of type `Collector`. The class `Collectors` offers about thirty ready-made collectors, and they compose. Grouping employees by department is one collector, counting is another, and "how many employees work in each department" is the first with the second plugged into it.

This chapter covers the ready-made collectors and the ways they combine. [Writing your own collectors](/custom-collectors) then opens the `Collector` interface from the inside.

**Prerequisites:** [Terminal operations and reduction](/stream-terminal-operations) for `collect` and `reduce`, [the collections framework](/collections-in-java) for `HashMap`, `LinkedHashMap` and `TreeMap`, and [comparators](/comparators-the-functional-way) for `comparingInt`.

## The staff list {#staff}

Almost every example in this chapter runs over the same seven employees. `Employee` is a record, a class declared by its components: the compiler generates a constructor, an accessor per component (`name()`, `salary()` and so on) and `equals`, `hashCode` and `toString`. Records arrived in Java 16, and [Records](/java-records) covers them in full. `Employee.sample()` returns this list, in this order:

| Name | Department | City | Salary | Age |
|:--|:--|:--|--:|--:|
| Ada | Eng | London | 120 | 36 |
| Alan | Eng | London | 110 | 41 |
| Grace | Eng | New York | 150 | 85 |
| Edsger | Research | Austin | 130 | 72 |
| Barbara | Research | Boston | 140 | 86 |
| Linus | Ops | Portland | 95 | 55 |
| Margaret | Ops | Boston | 125 | 88 |

<details><summary>The Employee record</summary>

```java id="employee"
package vf.ch14;

import java.util.List;

public record Employee(String name, String dept, String city,
                       int salary, int age) {

    public static List<Employee> sample() {
        return List.of(
                new Employee("Ada", "Eng", "London", 120, 36),
                new Employee("Alan", "Eng", "London", 110, 41),
                new Employee("Grace", "Eng", "New York", 150, 85),
                new Employee("Edsger", "Research", "Austin", 130, 72),
                new Employee("Barbara", "Research", "Boston", 140, 86),
                new Employee("Linus", "Ops", "Portland", 95, 55),
                new Employee("Margaret", "Ops", "Boston", 125, 88));
    }
}
```

</details>

The examples import the factory methods statically, so `groupingBy(...)` in a listing means `Collectors.groupingBy(...)`.

## Lists, sets and other collections {#collections}

The simplest collectors put the elements into a collection. `toList()` and `toSet()` choose the implementation themselves, and their documentation promises nothing about its type, mutability, serializability or thread safety. Today they return an `ArrayList` and a `HashSet`, but code that relies on that relies on an accident. `toCollection` takes a supplier, usually a constructor reference such as `TreeSet::new`, and gives exactly the collection you ask for. The `toUnmodifiableList`, `toUnmodifiableSet` and `toUnmodifiableMap` collectors, added in Java 10, return results that cannot be changed and throw a `NullPointerException` on a `null` element.

For a plain list at the end of a pipeline, the terminal operation `Stream.toList()` from Java 16 is usually the better choice. Its result is unmodifiable, and unlike `toUnmodifiableList()` it accepts `null` elements; [terminal operations](/stream-terminal-operations#tolist) compares the three ways to end a pipeline with a list.

Calling a method that changes an unmodifiable list, such as `add`, throws `UnsupportedOperationException`. The list collectors earn their place inside grouping, where they collect each group and a terminal operation cannot be used, as the sections below show.

<details><summary>A first program: a filtered list, a set without duplicates and a partition</summary>

```java id="first-collectors"
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;
import java.util.stream.Collectors;

public class FirstCollectors {
    public static void main(String[] args) {
        List<Integer> numbers = List.of(10, 15, 20, 25, 30);
        List<Integer> large = numbers.stream()
                .filter(n -> n > 20)
                .collect(Collectors.toList());
        List<Integer> fixed = numbers.stream()
                .filter(n -> n > 20)
                .toList();
        Set<String> names = List.of("Alice", "Bob", "Alice", "Charlie").stream()
                .collect(Collectors.toCollection(TreeSet::new));
        Map<Boolean, List<Integer>> split = numbers.stream()
                .collect(Collectors.partitioningBy(n -> n > 20));
        System.out.println(large + " " + large.equals(fixed) + " " + names);
        System.out.println(split);
        try {
            fixed.add(99);
        } catch (UnsupportedOperationException e) {
            System.out.println("Stream.toList() result is unmodifiable");
        }
    }
}
```

```text id="first-collectors-out" output-of="first-collectors"
[25, 30] true [Alice, Bob, Charlie]
{false=[10, 15, 20], true=[25, 30]}
Stream.toList() result is unmodifiable
```

The two lists are equal, and only the second one promises to stay as it is. The `TreeSet` drops the second "Alice" and keeps the names sorted, where a `HashSet` would print them in an unspecified order.

</details>

## toMap and duplicate keys {#tomap}

`toMap` takes two functions, one that computes the key of an element and one that computes its value. `toMap(Employee::name, Employee::salary)` maps each name to a salary, and `Function.identity()` as the value function maps each name to the employee itself.

Two situations make `toMap` throw. The first is a duplicate key. The listing below asks for a map from department to name, although several employees share a department, and then shows the remedy:

```java id="tomap-src"
        try {
            staff.stream()
                 .collect(toMap(Employee::dept, Employee::name));
        } catch (IllegalStateException e) {
            System.out.println(e.getMessage());
        }
        Map<String, String> namesByDept = staff.stream()
                .collect(toMap(Employee::dept,
                               Employee::name,
                               (a, b) -> a + ", " + b,   // merge
                               TreeMap::new));           // map type
        namesByDept.forEach((d, n) -> System.out.println(d + ": " + n));
```

The two-argument `toMap` throws an `IllegalStateException` whose message names the key and both values: "Duplicate key Eng (attempted merging values Ada and Alan)". A unit test with one employee per department passes, and the same code fails the first time real data has two. The three-argument form takes a **merge function** that decides what happens when two elements have the same key, and the four-argument form also takes a map factory, here `TreeMap::new` for sorted keys. Joining the names with a comma gives one line per department:

<details><summary>The output</summary>

```text id="tomap-out" output-of="tomap"
Duplicate key Eng (attempted merging values Ada and Alan)
Eng: Ada, Alan, Grace
Ops: Linus, Margaret
Research: Edsger, Barbara
```

</details>

> [!WARNING] toMap and null values
>
> The second situation is a `null` value: `toMap` rejects it with a `NullPointerException`, although `HashMap` itself allows `null` values. A value function that can return `null` needs a decision first: filter those elements out, map `null` to a placeholder, or, if `null` values really mean something, use the three-argument `collect` with `HashMap::new` and `put`.

When several elements per key should be kept, a merge function that concatenates is the wrong tool. Grouping, the subject of [a later section](#grouping), collects them properly.

<Quiz id="q1" />

### Merge functions and map order {#merge}

A merge function receives two values for the same key and returns the one to keep. A merge that records its calls, `(a, b) -> "(" + a + "+" + b + ")"`, shows which is which: the three Eng names come out as `((Ada+Alan)+Grace)`. The merge is a left fold in encounter order. The value already in the map is always `a`, and the newcomer is `b`. That fixes the meaning of the common policies: `(a, b) -> a` keeps the first element with each key, `(a, b) -> b` keeps the last, and `BinaryOperator.maxBy(comparator)` keeps the best. Like any [reduction operator](/stream-terminal-operations#laws), a merge must be associative, and all three are.

The map factory decides two things besides the type of the map: the iteration order of the result, and which keys count as equal. The program below counts the words of a list in which "Fig" and "fig" both occur. With `String::toLowerCase` as the key function and a `LinkedHashMap`, the keys keep the order in which they first appeared, `{pear=2, fig=2, apple=1, kiwi=1}`. With the words themselves as keys and a `TreeMap` built on `String.CASE_INSENSITIVE_ORDER`, the result is `{apple=1, Fig=2, kiwi=1, pear=2}`. A `TreeMap` finds keys by `compare` and ignores `equals`, so "Fig" and "fig" become one key, their counts are merged and the first spelling is kept. That is a neat way to merge keys by a looser equality, and a trap when it happens by accident.

Parallel streams keep the same meaning. `toMap` builds one map per subtask and merges the maps in encounter order, so a merge that keeps the first value keeps the first in encounter order, sequential or parallel. The program checks this on the integers below 100,000 keyed by their remainder modulo 7: both runs keep the values 0 to 6. `toConcurrentMap` makes no such promise. All threads insert into one shared map, the thread that reaches a key first decides what "first" means, and the result can differ from run to run. With a concurrent collector, use only merges whose result does not depend on order, such as a sum or a maximum.

<details><summary>The merge experiments and their output</summary>

```java id="tomapmerge-src"
        Map<String, String> folded = staff.stream()
                .collect(toMap(Employee::dept, Employee::name,
                               (a, b) -> "(" + a + "+" + b + ")",
                               TreeMap::new));
        folded.forEach((d, n) -> System.out.println(d + " " + n));
        List<String> words =
                List.of("pear", "Fig", "apple", "fig", "Pear", "kiwi");
        Map<String, Integer> firstSeen = words.stream()
                .collect(toMap(String::toLowerCase, w -> 1,
                               Integer::sum, LinkedHashMap::new));
        Map<String, Integer> caseBlind = words.stream()
                .collect(toMap(w -> w, w -> 1, Integer::sum,
                        () -> new TreeMap<>(
                                String.CASE_INSENSITIVE_ORDER)));
        System.out.println(firstSeen);
        System.out.println(caseBlind);
        Map<Integer, Integer> sequential = IntStream.range(0, 100_000)
                .boxed()
                .collect(toMap(i -> i % 7, i -> i, (a, b) -> a));
        Map<Integer, Integer> parallel = IntStream.range(0, 100_000)
                .boxed()
                .parallel()
                .collect(toMap(i -> i % 7, i -> i, (a, b) -> a));
        System.out.println("parallel keeps the first: "
                + sequential.equals(parallel) + " " + parallel);
```

```text id="tomapmerge-out" output-of="tomapmerge"
Eng ((Ada+Alan)+Grace)
Ops (Linus+Margaret)
Research (Edsger+Barbara)
{pear=2, fig=2, apple=1, kiwi=1}
{apple=1, Fig=2, kiwi=1, pear=2}
parallel keeps the first: true {0=0, 1=1, 2=2, 3=3, 4=4, 5=5, 6=6}
```

</details>

<Quiz id="q2" />

## Summaries and joined strings {#summaries}

A family of collectors reduces the elements to one number or one element.

- `counting()` returns the number of elements as a `Long`.
- `summingInt`, `summingLong` and `summingDouble` add up a numeric key, and `averagingInt` and its siblings average one, always as a `Double`.
- `summarizingInt` computes the count, sum, minimum, average and maximum in one pass and returns them in an `IntSummaryStatistics`.
- `minBy` and `maxBy` take a comparator and return an `Optional`, a box that holds one value or none, which stays empty for an empty stream. [Optional done right](/optional-done-right) covers it.

Over the staff list, counting gives 7, summing the salaries gives 870, and averaging the ages gives about 66.14. Summarizing the salaries adds a minimum of 95, an average of about 124.29 and a maximum of 150, and the oldest employee is Margaret. On a whole stream the terminal operations say the same thing more briefly: `count()`, `mapToInt(Employee::salary).sum()` and `max(...)`. The collectors exist so that the same summaries can be computed for every group, which is where they appear in the rest of this chapter.

`joining` concatenates a stream of strings, with an optional separator, prefix and suffix. Over the first three names, `joining()` gives `AdaAlanGrace`, `joining(", ")` gives `Ada, Alan, Grace`, and `joining(", ", "[", "]")` gives `[Ada, Alan, Grace]`. Internally it appends to one mutable buffer (a `StringJoiner` for the forms with a separator), which is [mutable reduction](/stream-terminal-operations#mutable) in a package. It never produces a trailing separator, the classic bug of the hand-written loop. The elements must already be strings, or other character sequences, so a stream of employees is mapped to names first.

<details><summary>The summary and joining programs, with their output</summary>

```java id="summaries-src"
        long headcount = staff.stream().collect(counting());
        int payroll = staff.stream()
                .collect(summingInt(Employee::salary));
        double meanAge = staff.stream()
                .collect(averagingInt(Employee::age));
        IntSummaryStatistics pay = staff.stream()
                .collect(summarizingInt(Employee::salary));
        var oldest = staff.stream()
                .collect(maxBy(Comparator.comparingInt(Employee::age)));
```

```text id="summaries-out" output-of="summaries"
7 870 66.14285714285714
IntSummaryStatistics{count=7, sum=870, min=95, average=124.285714, max=150}
Margaret
```

```java id="joining-src"
        String plain = staff.stream().map(Employee::name)
                .limit(3).collect(joining());
        String listed = staff.stream().map(Employee::name)
                .limit(3).collect(joining(", "));
        String framed = staff.stream().map(Employee::name)
                .limit(3).collect(joining(", ", "[", "]"));
```

```text id="joining-out" output-of="joining"
AdaAlanGrace
Ada, Alan, Grace
[Ada, Alan, Grace]
```

</details>

## Grouping {#grouping}

`groupingBy` is the most important collector. Given a **classifier** function, it produces a map from each distinct key to the elements with that key. `groupingBy(Employee::dept)` gives a `Map<String, List<Employee>>` with three entries. By default each group is a `List`. The second form takes a **downstream collector** that decides what each group becomes: a count, a sum, a set, or anything else a collector can produce. Figure 1 follows the elements through `groupingBy(Employee::dept, counting())`.

![Seven employee chips at the top, coloured by department: Ada, Alan and Grace in Eng, Edsger and Barbara in Research, Linus and Margaret in Ops. An arrow labelled with the classifier Employee::dept leads to three buckets that list the names of each department. A second arrow, labelled downstream counting(), turns each bucket into a count: Eng 3, Ops 2, Research 2. The bottom line shows the resulting map.](figures/grouping-downstream.svg)

*Figure 1. The classifier sorts the elements into buckets, and the downstream collector runs once per bucket.*

The third form also takes a map factory. Because the downstream collector can itself be a `groupingBy`, grouping nests to any depth. Grouping by department and then by city gives a two-level map:

```java id="grouping-src"
        Map<String, Long> countByDept = staff.stream()
                .collect(groupingBy(Employee::dept, counting()));
        Map<String, Integer> payrollByDept = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                                    summingInt(Employee::salary)));
        System.out.println(new TreeMap<>(countByDept) + " "
                + payrollByDept);
        Map<String, Map<String, Long>> deptThenCity = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         groupingBy(Employee::city, TreeMap::new,
                                    counting())));
        deptThenCity.forEach((dept, cities) ->
                System.out.println(dept + " -> " + cities));
```

```text id="grouping-out" output-of="grouping"
{Eng=3, Ops=2, Research=2} {Eng=380, Ops=220, Research=270}
Eng -> {London=2, New York=1}
Ops -> {Boston=1, Portland=1}
Research -> {Austin=1, Boston=1}
```

Without a map factory, `groupingBy` returns a map whose type the documentation leaves open (a `HashMap` in current JDKs), so its order is unspecified, which is why the program copies `countByDept` into a `TreeMap` before printing it. Pass `TreeMap::new` whenever the order of the keys matters. Reading nested collectors as a tree, as in Figure 2, gives the result type level by level.

![On the left, three boxes connected by arrows from top to bottom: groupingBy by dept with TreeMap::new, groupingBy by city with TreeMap::new, and counting(). On the right of each box is the part of the result type it produces: Map of String to, Map of String to, Long. Below, the result for the staff list: Eng maps to London 2 and New York 1, Ops maps to Boston 1 and Portland 1, Research maps to Austin 1 and Boston 1.](figures/collector-tree.svg)

*Figure 2. Each level of the collector adds one level to the result type, so the outer map's values are maps of counts.*

A group exists only if some element had its key, so `groupingBy` never creates an empty group. The downstream collector can still produce an empty result for a group, as `filtering` does in a later section, so this guarantee holds for the collector that receives the elements directly. A classifier that returns `null` throws a `NullPointerException` with the message "element cannot be mapped to a null key".

### Pivot tables {#pivot}

A two-level grouping is a table. The outer keys are the rows, the inner keys are the columns, and the innermost collector computes the cells. With `summingInt(Employee::salary)` at the bottom of the department-then-city grouping, and the set of all cities collected into a `TreeSet` for the columns, the program prints the salary totals as a grid:

| | Austin | Boston | London | New York | Portland |
|:--|--:|--:|--:|--:|--:|
| Eng | - | - | 230 | 150 | - |
| Ops | - | 125 | - | - | 95 |
| Research | 130 | 140 | - | - | - |

Only the cells that have data exist in the maps, and the printing code fills the gaps with a dash. Whenever a grouped result feeds a table, decide explicitly what a missing combination means: here it is a dash, and in a report of sums it would often be zero, read with `getOrDefault`.

<details><summary>The pivot program and its output</summary>

```java id="pivot-src"
        Map<String, Map<String, Integer>> table = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         groupingBy(Employee::city, TreeMap::new,
                                    summingInt(Employee::salary))));

        var columns = new TreeSet<String>();
        table.values().forEach(row -> columns.addAll(row.keySet()));
        System.out.printf("%-9s", "");
        columns.forEach(c -> System.out.printf("%9.9s", c));
        System.out.println();
        table.forEach((dept, row) -> {
            System.out.printf("%-9s", dept);
            columns.forEach(c -> System.out.printf("%9s",
                    row.containsKey(c) ? row.get(c) : "-"));
            System.out.println();
        });
```

```text id="pivot-out" output-of="pivot"
            Austin   Boston   London New York Portland
Eng              -        -      230      150        -
Ops              -      125        -        -       95
Research       130      140        -        -        -
```

</details>

<Quiz id="q3" />

## Partitioning {#partitioning}

`partitioningBy` is grouping by a predicate. The result is a `Map<Boolean, ...>` that always has exactly two keys, `true` and `false`, even when one of the groups is empty. Partitioning the staff by `e.age() >= 80`, with `mapping(Employee::name, toList())` downstream, puts Grace, Barbara and Margaret on the `true` side and the other four on the `false` side.

The difference from `groupingBy` shows when a group is empty. The program filters the staff to those who earn more than 1,000, which is nobody, and then partitions by the same predicate with `counting()` downstream. The result is `{false=0, true=0}`: both keys are present with a count of zero. A `groupingBy` with the same boolean classifier would return an empty map, because it creates a key only for an element that has it. Code that reads `result.get(true)` from a partition never has to handle a missing key, and that is the usual answer to the interview question of when to prefer `partitioningBy`. The other half of the answer is that it accepts only a predicate, so it always splits in two.

<details><summary>The partitioning program and its output</summary>

```java id="partition-src"
        Map<Boolean, List<String>> seniors = staff.stream()
                .collect(partitioningBy(e -> e.age() >= 80,
                         mapping(Employee::name, toList())));
        Map<Boolean, Long> overBudget = staff.stream()
                .filter(e -> e.salary() > 1_000)
                .collect(partitioningBy(e -> e.age() >= 80,
                                        counting()));
```

```text id="partition-out" output-of="partitioning"
{false=[Ada, Alan, Edsger, Linus], true=[Grace, Barbara, Margaret]}
{false=0, true=0}
```

</details>

<Quiz id="q4" />

## Adapting a downstream collector {#adapters}

Most of the power of `Collectors` lies in its **adapters**, collectors that transform another collector so that a downstream collector computes exactly the value each group needs.

**`mapping`** applies a function to each element before passing it to a downstream collector, like `Stream.map` inside a group. With `mapping(Employee::name, toList())` downstream, each department maps to the list of its names.

**`filtering`** (Java 9) applies a predicate inside each group. That differs from filtering the stream before grouping, and the difference is instructive:

```java id="filtering-src"
        Map<String, List<String>> filterFirst = staff.stream()
                .filter(e -> e.salary() >= 130)
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         mapping(Employee::name, toList())));
        Map<String, List<String>> filterInside = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         filtering(e -> e.salary() >= 130,
                                   mapping(Employee::name, toList()))));
```

![Two panels. Top panel, filter first, then group: the filter keeps Grace, Edsger and Barbara, whose salaries are at least 130, and the grouping then produces Eng with Grace and Research with Edsger and Barbara; there is no Ops key, drawn as a dashed empty slot. Bottom panel, group first, filtering inside: the grouping sees all seven employees, so the map has Eng with Grace, Ops with an empty list, and Research with Edsger and Barbara.](figures/filter-vs-filtering.svg)

*Figure 3. Filtering before grouping removes the Ops group; filtering inside the group keeps it and leaves it empty.*

Filtering first removed every Ops employee before the grouping saw them, so there is no Ops key at all, as Figure 3 shows. Filtering inside kept the group and emptied it. Which one you want depends on the question: "the well-paid people, by department" or "for each department, its well-paid people". Reports usually want the second, so that every department appears.

**`flatMapping`** (Java 9) is `Stream.flatMap` inside a group: it collects the elements of the stream that a function returns for each element. The program uses it to collect the set of initials in each department, so Eng gets A and G.

**`collectingAndThen`** applies a finishing function to a collector's result. Two uses are common. The first unwraps an `Optional` that cannot be empty: `maxBy` downstream returns an `Optional` for each department, and since every group has at least one element, `best -> best.orElseThrow().name()` safely turns it into the name of the top earner, which gives Grace, Margaret and Barbara. The second makes a result unmodifiable, with `List::copyOf` as the finisher of `toList()`.

**`reducing`** is [`Stream.reduce`](/stream-terminal-operations#reduce) as a collector, with an identity, an optional mapper and an operator. `reducing(0, Employee::age, Integer::sum)` adds up the ages in each department: 162 for Eng, 143 for Ops and 158 for Research. For sums, `summingInt` says the same thing more clearly, so `reducing` is for combinations that have no dedicated collector.

<details><summary>All the adapters in one program, with the output</summary>

```java id="adapters-src"
        Map<String, List<String>> namesByDept = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         mapping(Employee::name, toList())));
        Map<String, TreeSet<Character>> initials = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         flatMapping(e -> e.name().chars()
                                 .limit(1).mapToObj(c -> (char) c),
                                 toCollection(TreeSet::new))));
        Map<String, String> topEarner = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         collectingAndThen(
                                 maxBy(Comparator.comparingInt(
                                         Employee::salary)),
                                 best -> best.orElseThrow().name())));
        List<String> frozen = staff.stream().map(Employee::name)
                .collect(collectingAndThen(toList(), List::copyOf));
        Map<String, Integer> totalAge = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         reducing(0, Employee::age, Integer::sum)));
```

The output has one line for `namesByDept`, two for the filtering pair above, then the initials, the top earners with the size of the frozen list, and the age totals:

```text id="adapters-out" output-of="adapters"
{Eng=[Ada, Alan, Grace], Ops=[Linus, Margaret], Research=[Edsger, Barbara]}
{Eng=[Grace], Research=[Edsger, Barbara]}
{Eng=[Grace], Ops=[], Research=[Edsger, Barbara]}
{Eng=[A, G], Ops=[L, M], Research=[B, E]}
{Eng=Grace, Ops=Margaret, Research=Barbara} 7
{Eng=162, Ops=143, Research=158}
```

</details>

<Quiz id="q5" />

## Two results in one pass: teeing {#teeing}

Sometimes two summaries of the same elements are needed, such as a minimum and a maximum, or a count and an average. `teeing`, added in Java 12, sends every element to two collectors and combines their two results with a function, in a single pass over the stream. The name comes from the Unix command `tee`, which copies its input to two destinations.

Many questions are a ratio of two counts over the same elements, and `teeing` with `filtering` on one side answers both counts in one pass. Figure 4 computes the share of employees aged 60 or older.

![The staff stream of 7 employees splits into two collectors. The left collector, filtering by age at least 60 with counting downstream, produces 4. The right collector, counting, produces 7. Both results flow into the merger, which computes 100.0 times 4 divided by 7, giving 57.1 percent.](figures/teeing.svg)

*Figure 4. teeing feeds each element to both collectors and hands the two results to a merger.*

With minimum and maximum the two sides are `minBy(byAge)` and `maxBy(byAge)`, and the merger can build a small record such as `Range(youngest, oldest)`, which here holds 36 and 88. A record suits the merger well, because the pair of results usually deserves a name. Since `teeing` is an ordinary collector, it also works downstream. Inside `groupingBy` it computes its pair once per group, here the lowest and highest earner of each department and the gap between them:

```java id="teeing-src"
    record Spread(String lowest, String highest, int gap) {}
        Comparator<Employee> bySalary =
                Comparator.comparingInt(Employee::salary);
        Map<String, Spread> spreads = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                        teeing(minBy(bySalary), maxBy(bySalary),
                               (lo, hi) -> new Spread(
                                   lo.orElseThrow().name(),
                                   hi.orElseThrow().name(),
                                   hi.orElseThrow().salary()
                                   - lo.orElseThrow().salary()))));
        spreads.forEach((d, s) -> System.out.println(d + " " + s));
```

| Department | Lowest | Highest | Gap |
|:--|:--|:--|--:|
| Eng | Alan | Grace | 40 |
| Ops | Linus | Margaret | 30 |
| Research | Edsger | Barbara | 10 |

The `orElseThrow` calls are safe for the reason given for `collectingAndThen`: `groupingBy` never creates an empty group, so every `minBy` has found something.

`teeing` saves a traversal, but it does no less work, because every element still goes to both accumulators. That matters when the source can be read only once, such as lines from a file or rows from a database cursor. Over a list, two separate `collect` calls are as fast and often clearer. `teeing` takes exactly two collectors; for three or more, nest them, as the [one-pass report](#report) does.

<details><summary>The teeing programs and their output</summary>

```java id="teeing-range-src"
    record Range(int youngest, int oldest) {}
        Comparator<Employee> byAge =
                Comparator.comparingInt(Employee::age);
        Range ages = staff.stream()
                .collect(teeing(
                        minBy(byAge),
                        maxBy(byAge),
                        (min, max) -> new Range(
                                min.orElseThrow().age(),
                                max.orElseThrow().age())));
        String summary = staff.stream()
                .collect(teeing(counting(),
                                averagingInt(Employee::salary),
                                (n, avg) -> n + " people, mean "
                                        + avg));
```

```text id="teeing-range-out" output-of="teeing"
Range[youngest=36, oldest=88] 7 people, mean 124.28571428571429
```

```java id="teeing-share-src"
        double seniorShare = staff.stream()
                .collect(teeing(
                        filtering(e -> e.age() >= 60, counting()),
                        counting(),
                        (seniors, all) -> 100.0 * seniors / all));
        System.out.printf("%.1f%% are 60 or older%n", seniorShare);
```

```text id="teeing-share-out" output-of="teeingdeep"
57.1% are 60 or older
Eng Spread[lowest=Alan, highest=Grace, gap=40]
Ops Spread[lowest=Linus, highest=Margaret, gap=30]
Research Spread[lowest=Edsger, highest=Barbara, gap=10]
```

</details>

> [!DEEPER] Going deeper: what teeing declares
>
> A collector carries a set of characteristics that tell the stream how it may be run; [Writing your own collectors](/custom-collectors#characteristics) defines them. A `teeing` collector always has a finisher, the merger, so it never declares `IDENTITY_FINISH`, and it declares `UNORDERED` only when both of its collectors do. The same reasoning answers a common check question: `toList()` finished by `List::copyOf` and `toUnmodifiableList()` behave the same way, since both give an unmodifiable list in encounter order and both throw a `NullPointerException` on a `null` element, because `List.copyOf` rejects `null` too.

<Quiz id="q6" />

## Concurrent collectors {#concurrent}

On a parallel stream, an ordinary `groupingBy` builds a separate map for each piece of the split source and then merges the maps, which for large maps can cost as much as the grouping itself. `groupingByConcurrent` and `toConcurrentMap` instead let all threads insert into one shared `ConcurrentMap`. Grouping the integers below 100,000 by their last digit with `groupingByConcurrent` and `counting()` gives ten keys with 10,000 elements each. Figure 5 contrasts the two strategies.

![Two panels. Top panel, groupingBy on a parallel stream: the source is split into four pieces, each piece fills its own HashMap, and the maps are merged pairwise into one result. Bottom panel, groupingByConcurrent: the four pieces all insert into a single shared ConcurrentHashMap, and no merging step follows.](figures/parallel-collect.svg)

*Figure 5. A parallel groupingBy fills one map per piece and merges them; a concurrent collector shares one map.*

The price is order. The elements in each group are no longer in encounter order, because the threads insert them as they go. Use the concurrent versions only for parallel streams, only when the order within groups does not matter, and only after measuring, as [Parallel streams](/parallel-streams#nq-model) explains. The default map of `groupingByConcurrent` is a `ConcurrentHashMap`, whose key order is unspecified; for sorted keys, pass `ConcurrentSkipListMap::new`, the concurrent counterpart of `TreeMap`, as the map factory.

Whether a parallel `collect` shares one container or builds one per piece is decided by the collector's [characteristics](/custom-collectors#characteristics). Characteristics are flags a collector declares about itself: `CONCURRENT` says that its accumulator may be called from several threads on one shared container, and `UNORDERED` says that its result does not depend on the order of the elements. The stream uses one shared container only if the collector is `CONCURRENT` and, in addition, either the collector is `UNORDERED` or the stream is unordered. The built-in concurrent collectors declare both, so they always qualify. A program that counts how often a map factory is called makes the rule visible: plain `groupingBy` reports several containers, and `groupingByConcurrent` reports exactly one. A collector of your own that declares only `CONCURRENT` gets several containers on an ordered stream, because sharing one would lose the encounter order the stream promises. Calling `unordered()` on the stream gives the permission, and the container is shared.

<details><summary>The concurrent programs and their output</summary>

```java id="concurrent-src"
        ConcurrentMap<Integer, Long> byLastDigit = numbers
                .parallelStream()
                .collect(groupingByConcurrent(n -> n % 10, counting()));
```

```text id="concurrent-out" output-of="concurrent"
0=10000 ... 9=10000 (10 keys)
```

```java id="concurrent-details-src"
        numbers.parallelStream().collect(groupingBy(n -> n % 10,
                () -> { containers.incrementAndGet();
                        return new HashMap<>(); },
                counting()));
        System.out.println("groupingBy:           " + verdict());

        numbers.parallelStream().collect(groupingByConcurrent(
                n -> n % 10,
                () -> { containers.incrementAndGet();
                        return new ConcurrentHashMap<>(); },
                counting()));
        System.out.println("groupingByConcurrent: " + verdict());
        Collector<Integer, Queue<Integer>, Queue<Integer>> queue =
                Collector.of(
                        () -> { containers.incrementAndGet();
                                return new ConcurrentLinkedQueue<>(); },
                        Queue::add,
                        (a, b) -> { a.addAll(b); return a; },
                        Characteristics.CONCURRENT,
                        Characteristics.IDENTITY_FINISH);
        numbers.parallelStream().collect(queue);
        System.out.println("CONCURRENT, ordered:   " + verdict());
        numbers.parallelStream().unordered().collect(queue);
        System.out.println("CONCURRENT, unordered: " + verdict());
```

The program prints verdicts rather than counts, because the number of pieces depends on the number of cores:

```text id="concurrent-details-out" output-of="concurrentdetails"
groupingBy:           several containers
groupingByConcurrent: one container
CONCURRENT, ordered:   several containers
CONCURRENT, unordered: one container
```

</details>

<Quiz id="q7" />

## Who may change the result? {#mutability}

The documentation of `groupingBy` makes no guarantees on the type, mutability, serializability or thread safety of the map it returns. In practice it is a `HashMap`, or whatever the factory creates, full of `ArrayList`s, and anyone who holds the result can change it. After collecting names by department into a `TreeMap`, `byDept.get("Ops").add("Nobody")` compiles and works, and so does `byDept.remove("Research")`.

For a result that is returned or stored in a field, that is rarely wanted. Freezing it takes two steps, one for each level. `toUnmodifiableList()` as the downstream makes each group read-only, and `collectingAndThen` wraps the whole map:

```java id="mutability-src"
        Map<String, List<String>> frozen = staff.stream()
                .collect(collectingAndThen(
                        groupingBy(Employee::dept, TreeMap::new,
                                   mapping(Employee::name,
                                           toUnmodifiableList())),
                        Collections::unmodifiableMap));
```

`Collections::unmodifiableMap` returns a view over the `TreeMap`, so the sorted order survives. A view is read-only only if nobody else keeps a reference to the map inside it, and `collectingAndThen` guarantees exactly that, because the `TreeMap` never escapes the collector. The tempting alternative, `Map.copyOf`, copies into an immutable map whose iteration order is unspecified. `Map.copyOf`, `Map.of` and `toUnmodifiableMap` all produce such maps, and the JDK deliberately varies their order from run to run so that nobody comes to depend on it. If the order of a sorted or linked map matters, wrap it instead of copying it; [Immutability](/immutability-in-java#views) explains views and copies in detail. Records make good elements for such results: a frozen map of records cannot be changed at any level, as long as the records themselves hold only immutable values.

<details><summary>The program that changes, freezes and copies the result</summary>

```java id="mutability-full-src"
        Map<String, List<String>> byDept = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         mapping(Employee::name, toList())));
        byDept.get("Ops").add("Nobody");         // compiles, and works
        byDept.remove("Research");               // so does this
        System.out.println(byDept);
        Map<String, List<String>> copied = Map.copyOf(frozen);
```

```text id="mutability-out" output-of="resultmutability"
{Eng=[Ada, Alan, Grace], Ops=[Linus, Margaret, Nobody]}
inner list: unmodifiable
outer map:  unmodifiable
TreeMap order kept by unmodifiableMap: [Eng, Ops, Research]
Map.copyOf result is sorted: false
```

</details>

## Collectors and null {#null}

The collectors do not agree on `null`, and the documentation states the rules in scattered places. A small program collects the list `["b", null, "a"]` (made with `Arrays.asList`, since `List.of` rejects `null`) with each collector and prints the result or the exception:

| Collector | Result for `["b", null, "a"]` |
|:--|:--|
| `toList()`, `Stream.toList()`, `toSet()` | the `null` is kept |
| `toUnmodifiableList()` | `NullPointerException` |
| `joining(",")` | `b,null,a` |
| `counting()` | 3 |
| `partitioningBy(Objects::isNull)` | the `null` lands in the `true` group |
| `groupingBy(s -> s)` | `NullPointerException` (null key) |
| `toMap(s -> s, s -> 1)` | a map with a `null` key |
| `toMap(s -> "k" + s, s -> s)` | `NullPointerException` (null value) |
| `minBy(nullsFirst(...))` | `Optional.empty` |
| `Stream.min(nullsFirst(...))` | `NullPointerException` |

The tolerant collectors accept `null` because the containers they use do, and `joining` turns it into the four letters "null", which is rarely what a report wants. The strict ones reject it: the unmodifiable collectors refuse `null` elements, `groupingBy` a `null` key and `toMap` a `null` value, although `toMap` accepts a `null` key because `HashMap` does.

The surprising one is `minBy`. With a comparator that puts `null` first, the minimum is `null`, and the collector wraps its result with `Optional.ofNullable`, so it returns an empty `Optional`. The terminal operation `Stream.min` with the same comparator throws a `NullPointerException` instead. So an empty result from `minBy` no longer proves that the group was empty. The practical rule is simpler than the table: decide what `null` means before the collector sees it. Filter it out, replace it with a real value such as "unknown", or model absence with `Optional`.

<details><summary>The program behind the table, with its output</summary>

```java id="nulltable-src"
        List<String> data = Arrays.asList("b", null, "a");
        Comparator<String> nullsFirst =
                Comparator.nullsFirst(Comparator.naturalOrder());

        row("toList()", () -> data.stream().collect(toList()));
        row("Stream.toList()", () -> data.stream().toList());
        row("toSet()", () -> data.stream().collect(toSet()));
        row("toUnmodifiableList()",
            () -> data.stream().collect(toUnmodifiableList()));
        row("joining(\",\")",
            () -> data.stream().collect(joining(",")));
        row("counting()", () -> data.stream().collect(counting()));
        row("partitioningBy(isNull)", () -> data.stream()
                .collect(partitioningBy(Objects::isNull)));
        row("groupingBy(s -> s)",
            () -> data.stream().collect(groupingBy(s -> s)));
        row("toMap(s -> s, s -> 1)",
            () -> data.stream().collect(toMap(s -> s, s -> 1)));
        row("toMap(s -> \"k\" + s, s -> s)", () -> data.stream()
                .collect(toMap(s -> "k" + s, s -> s)));
        row("minBy(nullsFirst)",
            () -> data.stream().collect(minBy(nullsFirst)));
        row("Stream.min(nullsFirst)",
            () -> data.stream().min(nullsFirst));
```

```text id="nulltable-out" output-of="nulltable"
toList()                     [b, null, a]
Stream.toList()              [b, null, a]
toSet()                      [null, a, b]
toUnmodifiableList()         throws NullPointerException
joining(",")                 b,null,a
counting()                   3
partitioningBy(isNull)       {false=[b, a], true=[null]}
groupingBy(s -> s)           throws NullPointerException
toMap(s -> s, s -> 1)        {null=1, a=1, b=1}
toMap(s -> "k" + s, s -> s)  throws NullPointerException
minBy(nullsFirst)            Optional.empty
Stream.min(nullsFirst)       throws NullPointerException
```

</details>

<Quiz id="q8" />

## A collector, toMap or a loop? {#loops}

A collector does the same work as a hand-written loop with `Map.merge`: look up the key, then create or update the entry. [The functional collections API](/functional-collections-api#idioms) teaches `merge` and `computeIfAbsent`. Measured on the same counting task, the loop is somewhat faster on small inputs and the gap shrinks as the input grows. The difference is the machinery around each element: a pipeline stage, the classifier call and a lookup of the group's container before the downstream accumulator runs. The counting itself is cheap, since `counting()` adds into a primitive `long` per group and boxes a `Long` once per group at the end. The collector is shorter, composes and runs in parallel, so reach for the loop only when a profiler points at that line.

> [!REALRUN] On a real machine
>
> A JMH benchmark counted 1,000 and 100,000 random two-letter words by their first letter, once with the collector and once with the loop, on an Apple M3 Pro with JDK 25 (3 forks, 5 measurements of 1 s each):
>
> ```java id="bench-src"
>     @Benchmark
>     public Map<Character, Long> collector() {
>         return words.stream()
>                 .collect(groupingBy(w -> w.charAt(0), counting()));
>     }
>
>     @Benchmark
>     public Map<Character, Long> loop() {
>         Map<Character, Long> counts = new HashMap<>();
>         for (String w : words) {
>             counts.merge(w.charAt(0), 1L, Long::sum);
>         }
>         return counts;
>     }
> ```
>
> For 1,000 words the collector took 9.69 µs per run and the loop 6.65 µs, so the loop needed about 31 percent less time. For 100,000 words the collector took 799.9 µs and the loop 687.4 µs, about 14 percent less.

Many questions can be answered by `toMap` with a merge function, by `groupingBy` with a downstream collector, or by a loop with `Map.merge`; counting words works all three ways. The choice is mostly about what the code says to its reader:

| Situation | Prefer |
|:--|:--|
| Exactly one value per key, and a duplicate would be a bug | `toMap` without a merge function, so duplicates fail loudly |
| One value per key, combined by a simple operator (sum, maximum, latest) | `toMap` with a merge function such as `Integer::sum` |
| Many values per key, kept or summarized | `groupingBy` with a downstream collector |
| Groups nested two or more levels deep | nested `groupingBy`, or a record as a composite key |
| Both sides of a yes or no split must appear | `partitioningBy` |
| Updating an existing map, or several maps at once | a loop with `merge` or `computeIfAbsent` |
| Early exit, checked exceptions or index arithmetic | a loop |

Two rules of thumb sit behind the table. First, `toMap` thinks in single values and `groupingBy` in collections: a merge function that concatenates lists or builds sets by hand is a sign that `groupingBy` with `toList()` or `toSet()` would say it better. Second, a collector creates a map and cannot add to one you already have. When the result must be merged into existing state, the loop is the honest description of what happens.

## A grouping cookbook {#cookbook}

These recipes answer questions that come up again and again, each with a single `collect` call over the staff list; the program and its output follow the list.

1. **The top two of each group.** `groupingBy` has no "top n" downstream, but `collectingAndThen(toList(), ...)` can sort each group's list and keep the first two. Each group is held in full, which is fine for small groups; [Writing your own collectors](/custom-collectors#top-n) builds a heap-based collector that keeps only n elements.
2. **Several statistics per group.** `summarizingInt(Employee::salary)` downstream gives the minimum, mean and maximum of each department at once: 110, about 126.7 and 150 for Eng.
3. **A histogram.** The classifier `e.salary() / 25 * 25` rounds each salary down to its band of 25, and a `TreeMap` lists the bands in order. Nobody earns less than 75, and the empty bands do not appear.
4. **Grouping by an enum.** An `EnumMap` keeps enum keys in declaration order. The map factory must be the lambda `() -> new EnumMap<>(Band.class)`, because `EnumMap` has no constructor without arguments and `EnumMap::new` does not compile.
5. **A composite key.** A record such as `DeptCity(dept, city)` groups by two properties in one flat map, since a record brings `equals` and `hashCode` with it. A record is not `Comparable`, so a sorted map needs a comparator built with `comparing` and `thenComparing`.
6. **Grouping by date.** `YearMonth::from` is a ready-made month key, and ISO week numbers come from `IsoFields.WEEK_OF_WEEK_BASED_YEAR`. Week 1 of a year may begin in December of the year before, so weeks from several years need `IsoFields.WEEK_BASED_YEAR` in the key as well.
7. **A frequency table, most frequent first.** Counting is one grouping, and ordering by count is a second pipeline over the entries, collected into a `LinkedHashMap` to keep the new order. The `toMap` overload that takes a map factory also demands a merge function, so `(a, b) -> a` appears although it is never called.
8. **Inverting a map.** A map from name to city, inverted, is a multimap from city to names: group the entries by value and map them to keys. The names within each city are sorted, because the original `HashMap` has no defined order.
9. **One string per group.** `mapping(Employee::name, joining(", "))` downstream gives each department its roster as one string.
10. **A partition of groups.** Partitioning and grouping nest in either direction. Headcount per department, split at age 60, shows Eng and Ops on both sides, while Research has nobody under 60 and is missing from the `false` side.

<details><summary>The ten recipes as one program, with the output</summary>

```java id="cookbook-src"
package vf.ch14;

import static java.util.stream.Collectors.collectingAndThen;
import static java.util.stream.Collectors.counting;
import static java.util.stream.Collectors.groupingBy;
import static java.util.stream.Collectors.joining;
import static java.util.stream.Collectors.mapping;
import static java.util.stream.Collectors.partitioningBy;
import static java.util.stream.Collectors.summarizingInt;
import static java.util.stream.Collectors.toList;
import static java.util.stream.Collectors.toMap;

import java.time.LocalDate;
import java.time.YearMonth;
import java.time.temporal.IsoFields;
import java.util.Comparator;
import java.util.EnumMap;
import java.util.IntSummaryStatistics;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;
import java.util.function.Function;

/** Ten grouping recipes over the sample staff. */
public class Cookbook {

    enum Band {
        UNDER_40, UP_TO_60, OVER_60;

        static Band of(int age) {
            return age < 40 ? UNDER_40 : age <= 60 ? UP_TO_60 : OVER_60;
        }
    }

    record DeptCity(String dept, String city) {}

    public static void main(String[] args) {
        List<Employee> staff = Employee.sample();

        Map<String, List<String>> topTwoEarners = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         collectingAndThen(toList(), group ->
                                 group.stream()
                                      .sorted(Comparator.comparingInt(
                                              Employee::salary)
                                              .reversed())
                                      .limit(2)
                                      .map(Employee::name)
                                      .toList())));
        System.out.println("1  " + topTwoEarners);

        Map<String, IntSummaryStatistics> payStats = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                                    summarizingInt(Employee::salary)));
        payStats.forEach((d, s) -> System.out.printf(
                "2  %-8s min %d, mean %.1f, max %d%n",
                d, s.getMin(), s.getAverage(), s.getMax()));

        Map<Integer, Long> salaryBands = staff.stream()
                .collect(groupingBy(e -> e.salary() / 25 * 25,
                                    TreeMap::new, counting()));
        System.out.println("3  " + salaryBands);

        Map<Band, List<String>> byBand = staff.stream()
                .collect(groupingBy(e -> Band.of(e.age()),
                                    () -> new EnumMap<>(Band.class),
                                    mapping(Employee::name, toList())));
        byBand.forEach((band, names) ->
                System.out.println("4  " + band + " " + names));

        Map<DeptCity, Long> byDeptAndCity = staff.stream()
                .collect(groupingBy(
                        e -> new DeptCity(e.dept(), e.city()),
                        () -> new TreeMap<>(Comparator
                                .comparing(DeptCity::dept)
                                .thenComparing(DeptCity::city)),
                        counting()));
        byDeptAndCity.forEach((k, n) ->
                System.out.println("5  " + k + " = " + n));

        List<LocalDate> hires = List.of(LocalDate.of(2026, 1, 5),
                LocalDate.of(2026, 1, 7), LocalDate.of(2026, 1, 19),
                LocalDate.of(2026, 2, 2), LocalDate.of(2026, 2, 4));
        Map<YearMonth, Long> perMonth = hires.stream()
                .collect(groupingBy(YearMonth::from, TreeMap::new,
                                    counting()));
        Map<Integer, Long> perWeek = hires.stream()
                .collect(groupingBy(
                        d -> d.get(IsoFields.WEEK_OF_WEEK_BASED_YEAR),
                        TreeMap::new, counting()));
        System.out.println("6  " + perMonth + " " + perWeek);

        List<String> words = List.of("map", "fold", "map", "scan",
                                     "fold", "map", "zip");
        Map<String, Long> byFrequency = words.stream()
                .collect(groupingBy(Function.identity(), counting()))
                .entrySet().stream()
                .sorted(Map.Entry.<String, Long>comparingByValue()
                        .reversed()
                        .thenComparing(Map.Entry.comparingByKey()))
                .collect(toMap(Map.Entry::getKey, Map.Entry::getValue,
                               (a, b) -> a, LinkedHashMap::new));
        System.out.println("7  " + byFrequency);

        Map<String, String> cityOf = staff.stream()
                .collect(toMap(Employee::name, Employee::city));
        Map<String, List<String>> peopleIn = cityOf.entrySet().stream()
                .collect(groupingBy(Map.Entry::getValue, TreeMap::new,
                         mapping(Map.Entry::getKey,
                                 collectingAndThen(toList(),
                                         l -> l.stream().sorted()
                                               .toList()))));
        peopleIn.forEach((city, names) ->
                System.out.println("8  " + city + " " + names));

        Map<String, String> rosters = staff.stream()
                .collect(groupingBy(Employee::dept, TreeMap::new,
                         mapping(Employee::name, joining(", "))));
        System.out.println("9  " + rosters);

        Map<Boolean, Map<String, Long>> seniorByDept = staff.stream()
                .collect(partitioningBy(e -> e.age() >= 60,
                         groupingBy(Employee::dept, TreeMap::new,
                                    counting())));
        System.out.println("10 " + seniorByDept);
    }
}
```

```text id="cookbook-out" output-of="cookbook"
1  {Eng=[Grace, Ada], Ops=[Margaret, Linus], Research=[Barbara, Edsger]}
2  Eng      min 110, mean 126.7, max 150
2  Ops      min 95, mean 110.0, max 125
2  Research min 130, mean 135.0, max 140
3  {75=1, 100=2, 125=3, 150=1}
4  UNDER_40 [Ada]
4  UP_TO_60 [Alan, Linus]
4  OVER_60 [Grace, Edsger, Barbara, Margaret]
5  DeptCity[dept=Eng, city=London] = 2
5  DeptCity[dept=Eng, city=New York] = 1
5  DeptCity[dept=Ops, city=Boston] = 1
5  DeptCity[dept=Ops, city=Portland] = 1
5  DeptCity[dept=Research, city=Austin] = 1
5  DeptCity[dept=Research, city=Boston] = 1
6  {2026-01=3, 2026-02=2} {2=2, 4=1, 6=2}
7  {map=3, fold=2, scan=1, zip=1}
8  Austin [Edsger]
8  Boston [Barbara, Margaret]
8  London [Ada, Alan]
8  New York [Grace]
8  Portland [Linus]
9  {Eng=Ada, Alan, Grace, Ops=Linus, Margaret, Research=Edsger, Barbara}
10 {false={Eng=2, Ops=1}, true={Eng=1, Ops=1, Research=2}}
```

</details>

**Problem.** Given the three sentences "lambda expressions are concise", "expressions are powerful" and "functional programming is fun", print every word with the number of times it occurs, most frequent first, and words with the same count in alphabetical order.

> [!SOLUTION] Show solution
>
> 1. Split each sentence into words with `flatMap`, so that the stream holds single words.
> 2. Count the words with `groupingBy`, using `Function.identity()` as the classifier and `counting()` downstream. The result is a map of unspecified type and order (a `HashMap` in current JDKs).
> 3. Sort the entries by count in descending order and break ties by the word, so that the output no longer depends on the map's order.
>
> ```java id="word-frequency"
> import java.util.Arrays;
> import java.util.List;
> import java.util.Map;
> import java.util.function.Function;
> import java.util.stream.Collectors;
>
> public class WordFrequency {
>     public static void main(String[] args) {
>         List<String> sentences = List.of(
>                 "lambda expressions are concise",
>                 "expressions are powerful",
>                 "functional programming is fun");
>         Map<String, Long> counts = sentences.stream()
>                 .flatMap(s -> Arrays.stream(s.split(" ")))
>                 .collect(Collectors.groupingBy(Function.identity(),
>                                                Collectors.counting()));
>         counts.entrySet().stream()
>                 .sorted(Map.Entry.<String, Long>comparingByValue()
>                         .reversed()
>                         .thenComparing(Map.Entry.comparingByKey()))
>                 .forEach(e -> System.out.println(e.getKey() + ": " + e.getValue()));
>     }
> }
> ```
>
> ```text id="word-frequency-out" output-of="word-frequency"
> are: 2
> expressions: 2
> concise: 1
> fun: 1
> functional: 1
> is: 1
> lambda: 1
> powerful: 1
> programming: 1
> ```
>
> 4. "are" and "expressions" occur twice each, once in each of the first two sentences, and the other seven words occur once. Without the tie-breaker the seven single words would come out in the `HashMap`'s order, which can change between JDK releases.

## One report, one pass {#report}

A realistic report asks several questions of the same data. The input here is twelve order lines from three months, each with a date, a region, a product, a quantity and a unit price in `long` cents, which keeps every total exact. Asked one question at a time, the report needs four passes: the grand total, revenue per region and month, the best-selling products, and the change from month to month.

Four passes are fine for a list. If the orders arrive as a stream that can be read only once, every question must be answered in the same pass. Collectors make that possible because they are values that can be named, reused and plugged into each other. The result types come first, as records, and the collector is built from named parts:

- `REVENUE` is `summingLong(Order::revenue)`.
- `BEST_PRODUCT` groups by product with `REVENUE` downstream and is finished by `collectingAndThen` with the entry of largest revenue, the alphabetically first product winning a tie so that a `HashMap`'s order never decides.
- `ROW` pairs the two with `teeing(REVENUE, BEST_PRODUCT, Row::new)`.
- `REPORT` is an outer `teeing` that sends each order to `ROW` for the overall figures and to an inner `teeing`, which sends it on to a grouping by region with `ROW` downstream and to a grouping by month with `REVENUE` downstream.

Read as a tree, `REPORT` uses `ROW` twice and, counting the uses inside `ROW`, `REVENUE` five times. Every part is a proper collector whose combiner merges sums and maps correctly, so the same call works on a parallel stream and gives an equal `Report` record. For the twelve orders the total revenue is 1,033.50, and the best product overall is Paper.

<details><summary>The one-pass report and its output</summary>

```java id="order-src"
    record Order(LocalDate date, String region, String product,
                 int quantity, long unitCents) {

        long revenue() {
            return quantity * unitCents;
        }

        YearMonth month() {
            return YearMonth.from(date);
        }
    }
```

```java id="report-src"
    record Row(long revenue, String bestProduct) {}

    record Report(Row overall, Map<String, Row> regions,
                  Map<YearMonth, Long> months) {}
    static final Collector<Order, ?, Long> REVENUE =
            summingLong(Order::revenue);

    static final Comparator<Map.Entry<String, Long>> BY_REVENUE =
            Map.Entry.<String, Long>comparingByValue()
                    .thenComparing(Map.Entry::getKey,
                                   Comparator.reverseOrder());

    static final Collector<Order, ?, String> BEST_PRODUCT =
            collectingAndThen(
                    groupingBy(Order::product, REVENUE),
                    byProduct -> byProduct.entrySet().stream()
                            .max(BY_REVENUE)
                            .orElseThrow()
                            .getKey());

    static final Collector<Order, ?, Row> ROW =
            teeing(REVENUE, BEST_PRODUCT, Row::new);
    static final Collector<Order, ?, Report> REPORT =
            teeing(ROW,
                   teeing(groupingBy(Order::region, TreeMap::new, ROW),
                          groupingBy(Order::month, TreeMap::new,
                                     REVENUE),
                          Map::entry),
                   (all, split) -> new Report(all, split.getKey(),
                                              split.getValue()));
        Report report = orders.stream().collect(REPORT);
        Report again = orders.parallelStream().collect(REPORT);
```

```text id="report-out" output-of="onepassreport"
All        1,033.50  Paper
North        348.00  Pens
South        408.00  Paper
West         277.50  Ink
2026-01      247.50
2026-02      384.00
2026-03      402.00
parallel gives the same report: true
```

</details>

The report also shows where collectors stop. No built-in collector compares neighbouring elements, so the change from one month to the next is computed from the sorted month totals afterwards, by a loop or by a `collectingAndThen` finisher on the month grouping; [gatherers](/stream-gatherers#windows) can compare neighbours inside a stream with `Gatherers.windowSliding`. And beyond three or four parts, nested `teeing` becomes harder to read than a collector written for the purpose, which is where [the next chapter](/custom-collectors) begins.
