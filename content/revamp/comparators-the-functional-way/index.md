---
title: "Comparators, the Functional Way"
slug: "comparators-the-functional-way"
date: "2026-12-14"
updated: "2026-12-14"
description: "Since Java 8 a comparator is described rather than written: a key, a direction, a tie-breaker and a rule for nulls, combined with small library methods. This chapter builds orderings that way and takes apart the classic comparator bugs."
tags: [java, comparator, comparable, sorting, thenComparing, stable-sort, treeset, treemap, collator, functional-programming]
series: "Java"
series_order: 33
teaches: [comparator-key-extractors, thencomparing-chains, reversed-inference-trap, nulls-first-and-last, map-entry-comparators, stable-sorting, comparator-subtraction-overflow, consistent-with-equals]
mentions: [comparable-and-comparator, qsort-comparator, safe-comparator-without-overflow, primitive-functional-specializations, target-typing, type-witnesses, wildcards-extends-super, invariance, hashset-linkedhashset-treeset, hashmap-linkedhashmap-treemap, equals-hashcode-contract, wrapper-classes-and-autoboxing, records, stability, jmh-benchmarking, functional-interface]
prerequisites: [comparable-and-comparator, lambda-expressions, method-references, generic-methods]
merged_from: []
---

A `Comparator<T>` is an object with one abstract method, `compare(a, b)`. It returns a negative number when `a` comes before `b`, zero when the two are equal in this order, and a positive number when `a` comes after `b`. The interface arrived with the collections framework in Java 1.2, and for years programmers implemented `compare` by hand, usually in an anonymous class. Its partner `Comparable` is implemented by a class itself and gives it one natural order through `compareTo`; a comparator is a separate object, so one class can have any number of orders, including classes you cannot change. [The collections chapter](/collections-in-java#comparing) covers both in their classic form.

Java 8 added static factory methods and default methods to `Comparator`, and since then you rarely write `compare` yourself. You describe an ordering by combining small pieces: the key to compare by, the direction, what decides a tie, and where nulls go. Each piece is a function, and the library does the error-prone part. This chapter goes through those pieces, then through the bugs that hand-written comparators still produce, and ends with a sort order that the user chooses while the program runs.

**Prerequisites:** [Comparable and Comparator](/collections-in-java#comparing) in their classic form, [lambda expressions](/introduction-to-functional-programming-in-java), [method references](/java-method-references) and [generic methods](/generics-in-java).

## Five people to sort {#people}

Most programs in this chapter sort the same five people. `Person` is a record: a compact class declaration whose fields are the values listed in its header, and which automatically gets a constructor and one accessor per field, such as `age()`. Records were introduced briefly in [classes and objects](/introduction-to-classes-objects-in-java#records) and have [their own chapter](/java-records); here it is enough to read `Person::age` as "the age of a person". The record overrides `toString` to print the first and the last name, so a list of people prints as `[Grace Hopper, Ada Lovelace]`.

| Last | First | Age | City | Nickname |
|---|---|---|---|---|
| Hopper | Grace | 85 | New York | Amaze |
| Lovelace | Ada | 36 | London | `null` |
| Turing | Alan | 41 | London | Prof |
| Hopper | Edward | 40 | Boston | `null` |
| Liskov | Barbara | 86 | Boston | Barb |

The list always starts in this order, which matters once [stable sorting](#stable) comes up. Many programs end with `people.stream().sorted(order).toList()`, which returns a new list sorted by `order` and leaves the original list alone. [Streams](/do-you-know-java-streams) are the subject of the next part of the series.

<details><summary>The Person record and its sample data</summary>

```java id="person"
package vf.ch07;

import java.util.List;

public record Person(String last, String first, int age, String city,
                     String nickname) {

    public static List<Person> sample() {
        return List.of(
                new Person("Hopper", "Grace", 85, "New York", "Amaze"),
                new Person("Lovelace", "Ada", 36, "London", null),
                new Person("Turing", "Alan", 41, "London", "Prof"),
                new Person("Hopper", "Edward", 40, "Boston", null),
                new Person("Liskov", "Barbara", 86, "Boston", "Barb"));
    }

    @Override
    public String toString() {
        return first + " " + last;
    }
}
```

</details>

## Building comparators from keys {#keys}

Almost every ordering compares objects by one of their properties: people by age, files by size, words by length. The static method `Comparator.comparing` takes a function that extracts that property, called the **key extractor**, and returns a comparator that compares two objects by their keys. The key type must be `Comparable`, because the comparator calls `compareTo` on the keys. In effect, `comparing(Person::last)` is the comparator `(a, b) -> a.last().compareTo(b.last())`, implemented once in the library.

Its primitive variants `comparingInt`, `comparingLong` and `comparingDouble` take a key extractor that returns a primitive value and compare the keys with `Integer.compare` and its relatives, so no key is boxed. Two default methods combine comparators, in the style of the combinators of [composing functions](/composing-functions#combinator-interfaces): `thenComparing` adds a second key that breaks ties, and `reversed()` flips an order. Three orderings built from these pieces:

```java id="basics"
        Comparator<Person> byAge = Comparator.comparingInt(Person::age);
        Comparator<Person> byName =
                Comparator.comparing(Person::last)
                          .thenComparing(Person::first);
        Comparator<Person> byCityThenOldest =
                Comparator.comparing(Person::city)
                          .thenComparing(byAge.reversed());
```

The program prints the five people sorted by each of them (the third line shows city and first name):

```text id="basics-out" output-of="basics"
[Ada Lovelace, Edward Hopper, Alan Turing, Grace Hopper, Barbara Liskov]
[Edward Hopper, Grace Hopper, Barbara Liskov, Ada Lovelace, Alan Turing]
[Boston:Barbara, Boston:Edward, London:Alan, London:Ada, New York:Grace]
```

Read the output against the table. The first line is in order of age: 36, 40, 41, 85, 86. The second line sorts by last name; the two Hoppers tie, so their first names decide, and Edward comes before Grace. The third line sorts by city and, within one city, by age with the oldest first. In Boston, Barbara (86) comes before Edward (40), and in London, Alan (41) comes before Ada (36). Each line states its ordering directly, and there is no `compare` method whose logic a reader has to check.

![Two cards at the top: Barbara Liskov, Boston, 86, and Edward Hopper, Boston, 40. Below them, the first box compares by city: Boston against Boston gives 0, a tie. An arrow on the right of that box leads to a note saying that a result other than 0 is returned at once. An arrow down, labelled "tie: ask the next comparator", leads to the second box, the reversed age comparator: 86 against 40 puts Barbara first. The result at the bottom is Boston:Barbara, then Boston:Edward.](figures/then-comparing.svg)

*Figure 1. How `byCityThenOldest` compares two people from Boston. The second comparator runs only because the first one reports a tie.*

**The rule.** `first.thenComparing(second)` is the comparator that calls `first.compare(a, b)` and returns that result if it is not zero. Only when `first` reports a tie does it call `second.compare(a, b)`. A longer chain gives a **lexicographic order**, the order of words in a dictionary: the first key decides, and each later key matters only among elements that tie on every earlier key.

`thenComparing` comes in three forms. It accepts a whole comparator (as `byAge.reversed()` above), a key extractor (as `Person::first`), or a key extractor together with a comparator for that key, which the next section needs. The primitive forms `thenComparingInt`, `thenComparingLong` and `thenComparingDouble` match the primitive factories.

<Quiz id="q1" />

## The scope of reversed {#reversed}

`reversed()` is a default method, so it reverses the comparator it is called on. At the end of a chain, that comparator is the whole chain, including every key before it. A reader who sees `.reversed()` at the end of a line easily assumes that it applies to the last key only:

```java id="scope"
        // reverses the WHOLE chain: last names descending, too
        Comparator<Person> wrong = Comparator.comparing(Person::last)
                .thenComparing(Person::first)
                .reversed();
        // reverses only the second key
        Comparator<Person> right = Comparator.comparing(Person::last)
                .thenComparing(Person::first,
                               Comparator.reverseOrder());
```

```text id="scope-out" output-of="scope"
[Alan Turing, Ada Lovelace, Barbara Liskov, Grace Hopper, Edward Hopper]
[Grace Hopper, Edward Hopper, Barbara Liskov, Ada Lovelace, Alan Turing]
```

The first comparator was meant to sort by last name and then by first name in descending order. Because `reversed()` was called on the whole chain, the last names are reversed too, and Turing comes first. The reversed comparator computes `compare(b, a)` where the original computed `compare(a, b)`, so every key and every tie-breaker before it flips.

The second comparator uses the two-argument `thenComparing(key, comparator)`, which orders by a key using the given comparator for the keys. `Comparator.reverseOrder()` is the natural order of a `Comparable` type, reversed, so only the first names are compared backwards: the Hoppers stay at the front, with Grace before Edward. The matching `comparing(key, comparator)` does the same for the first key. The comparator passed in can be any order for the key: a reversed order, a case-insensitive order, or an order that [handles nulls](#nulls).

![Two panels. The top panel shows the chain comparing by last name, then by first name, followed by reversed(); a dashed frame around the first two lines shows that reversed() flips both keys, and the result is Alan Turing, Ada Lovelace, Barbara Liskov, Grace Hopper, Edward Hopper. The bottom panel shows comparing by last name, then thenComparing with the first name and Comparator.reverseOrder(); the dashed frame surrounds only the second key, and the result is Grace Hopper, Edward Hopper, Barbara Liskov, Ada Lovelace, Alan Turing.](figures/reversed-scope.svg)

*Figure 2. The scope of a reversal is the expression it is applied to.*

Another way to reverse a single key is to reverse that key's comparator before it joins the chain, as `byCityThenOldest` did with `thenComparing(byAge.reversed())`. In every form the rule is the same as for parentheses in arithmetic: `reversed()` applies to the expression it is called on, and nothing else.

A small ledger program that records postings to accounts uses the two-argument form for its report, which lists postings by account, then by amount with the largest first, then by date. The comparator says the same thing in the same order:

<details><summary>A three-key report order</summary>

```java id="report-order"
    static final Comparator<Posting> REPORT_ORDER =
            comparing(Posting::account)
                    .thenComparing(Posting::amount, reverseOrder())
                    .thenComparing(Posting::date);
```

```text id="report-out" output-of="report"
Expenses:Food    151.20  2026-03-04
Expenses:Food     98.00  2026-01-20
Expenses:Food     98.00  2026-02-03
Expenses:Rent    950.00  2026-01-05
Expenses:Rent    950.00  2026-02-20
```

</details>

The two food postings of 98.00 tie on account and amount, so the date decides between them.

<Quiz id="q2" />

## Inference in comparator chains {#inference}

The examples use method references such as `Person::last`, and the choice matters. Written with lambdas, the `byName` comparator does not compile:

```java id="chain"
    Comparator<Person> byName =
            Comparator.comparing(p -> p.last())
                      .thenComparing(p -> p.first());
```

The compiler reports `cannot find symbol` for `p.last()` and adds the detail that explains it: `location: variable p of type Object`.

<details><summary>The compiler's messages in full</summary>

```text id="chain-err" output-of="chain"
ChainInference.java:10: error: cannot find symbol
            Comparator.comparing(p -> p.last())
                                       ^
  symbol:   method last()
  location: variable p of type Object
ChainInference.java:11: error: cannot find symbol
                      .thenComparing(p -> p.first());
                                           ^
  symbol:   method first()
  location: variable p of type Object
ChainInference.java:11: error: incompatible types: no instance(s) of type variable(s) U exist so that Comparator<Object> conforms to Comparator<Person>
                      .thenComparing(p -> p.first());
                                    ^
  where U,T are type-variables:
    U extends Comparable<? super U> declared in method <U>thenComparing(Function<? super T,? extends U>)
    T extends Object declared in interface Comparator
```

</details>

A lambda gets its parameter types from its target type, the functional interface that the context expects ([target typing](/introduction-to-functional-programming-in-java#target-typing)). When `comparing(p -> p.last())` is assigned directly to a variable of type `Comparator<Person>`, that type is the target, the compiler infers that the type variable `T` of `comparing` is `Person`, and `p` is a `Person`. In the chain, the call `comparing(...)` is no longer the value being assigned. It is the receiver of `.thenComparing(...)`, and Java infers the type arguments of a receiver from the receiver's own arguments only, without looking at where the whole expression goes. A lambda without parameter types tells the compiler nothing about `T`, so `T` becomes `Object`, and `Object` has no method `last()`. The last message follows from the first two: the chain now has type `Comparator<Object>`, and because generic types are [invariant](/generics-in-java#variance), that is not a `Comparator<Person>`.

There are three fixes, and all of them compile:

- a method reference, `Person::last`, which names its class, so the compiler can infer `T` from it;
- a lambda with an explicit parameter type, `(Person p) -> p.last()`;
- a type witness that states the type arguments, as in `Comparator.<Person, String>comparing` ([type witnesses](/generics-in-depth#witnesses) are treated in depth there).

Only the first link of the chain needs the help. Once `comparing(...)` has the type `Comparator<Person>`, every later `thenComparing` is a call on a receiver of known type, and its lambdas get `Person` from it. This is also why the problem shows up in chains and wherever the call has no target type, such as `var c = comparing(p -> p.last())`: a single `comparing(p -> p.last())` assigned to a `Comparator<Person>`, or passed to `sort`, compiles. The same rule explains the type witness in the [map entries](#entries) example below.

<details><summary>The three fixes in one program</summary>

```java title="InferenceFixes.java"
import java.util.Comparator;
import java.util.List;

public class InferenceFixes {

    record Person(String last, String first) {}

    public static void main(String[] args) {
        Comparator<Person> byReference =
                Comparator.comparing(Person::last)
                          .thenComparing(Person::first);
        Comparator<Person> byTypedLambda =
                Comparator.comparing((Person p) -> p.last())
                          .thenComparing(p -> p.first());
        Comparator<Person> byWitness =
                Comparator.<Person, String>comparing(p -> p.last())
                          .thenComparing(p -> p.first());

        List<Person> people = List.of(new Person("Hopper", "Grace"),
                new Person("Hopper", "Edward"),
                new Person("Liskov", "Barbara"));
        for (Comparator<Person> order
                : List.of(byReference, byTypedLambda, byWitness)) {
            System.out.println(people.stream().sorted(order)
                    .map(Person::first).toList());
        }
    }
}
```

```text output-of="InferenceFixes"
[Edward, Grace, Barbara]
[Edward, Grace, Barbara]
[Edward, Grace, Barbara]
```

</details>

> [!DEEPER] Going deeper
> Why does a method reference help where a lambda does not? When Java chooses and types a generic method call, it first decides which arguments are *pertinent to applicability*, that is, which ones may contribute to inferring the type variables. A lambda whose parameters have no declared types is left out: its parameter types are supposed to come from the result of inference, so it cannot also feed into it. The same holds for an *inexact* method reference, one whose name refers to several overloaded methods. An *exact* method reference such as `Person::last`, where only one method of that name exists, is pertinent: the compiler already knows that it takes a `Person` and returns a `String`, and from `Function<? super T, ? extends U>` it concludes that `T` is `Person` and `U` is `String`. An explicitly typed lambda is pertinent for the same reason. So if `Person` gained an overloaded `last(Locale)`, the method reference would become inexact, and the chain would fail exactly like the lambda version.

<Quiz id="q3" />

## Nulls first or last {#nulls}

Real data has gaps: two of the five people have no nickname. `comparing(Person::nickname)` would call `compareTo` on a null key and throw a `NullPointerException` as soon as the sort compares one of them. `Comparator.nullsFirst(c)` and `Comparator.nullsLast(c)` wrap a comparator `c` so that null sorts before, or after, every other value. Two nulls are equal to each other, and two non-null values are compared by `c`. If `c` itself is null, all non-null values are considered equal.

The wrappers work in two places. Around the comparator for a key, they handle a missing property. Around the comparator for the elements, they handle null elements in a list. The program does both:

<details><summary>Nulls in keys and in elements</summary>

```java id="nulls"
        Comparator<Person> byNickname =
                comparing(Person::nickname, nullsLast(naturalOrder()));
        System.out.println(people.stream().sorted(byNickname)
                .map(p -> p.first() + "=" + p.nickname()).toList());

        List<String> words = new ArrayList<>(
                java.util.Arrays.asList("pear", null, "apple", null));
        words.sort(nullsFirst(Comparator.<String>naturalOrder()));
        System.out.println(words);
```

```text id="nulls-out" output-of="nulls"
[Grace=Amaze, Barbara=Barb, Alan=Prof, Ada=null, Edward=null]
[null, null, apple, pear]
```

</details>

The nickname order is Amaze, Barb and Prof, followed by Ada and Edward, whose nicknames are null. Those two tie, and they keep the order they had in the input, which is [stability](#stable) at work. The word list `pear, null, apple, null` sorted with `nullsFirst` becomes `[null, null, apple, pear]`.

`naturalOrder()` is the comparator that calls `compareTo`, and `reverseOrder()` is its reverse. They are what you pass to `nullsFirst`, `nullsLast` or the two-argument `comparing` when the key is already `Comparable`.

<Quiz id="q4" />

## Text in a human language {#text}

The natural order of `String` compares two strings character by character, using the UTF-16 code units that Java stores for each character. Every capital letter of the English alphabet has a smaller code than every lower-case one: `A` is 65, `Z` is 90, `a` is 97 and `z` is 122. Letters outside the English alphabet come later still; `ä` is 228. So `"Zoo"` sorts before `"apple"`, and `"äpfel"` lands after `"zebra"`. That is fine for identifiers and keys, and wrong for names and words that a person reads.

Two library comparators help. `String.CASE_INSENSITIVE_ORDER` compares the strings as if both were in one case. A `java.text.Collator` compares by the rules of a language, chosen with a `Locale`. The program sorts six words in four ways:

| Comparator | Order |
|---|---|
| `naturalOrder()` | Apple, Zoo, apple, banana, zebra, äpfel |
| `CASE_INSENSITIVE_ORDER` | Apple, apple, banana, zebra, Zoo, äpfel |
| German `Collator` | äpfel, apple, Apple, banana, zebra, Zoo |
| `reverseOrder()` | äpfel, zebra, banana, apple, Zoo, Apple |

<details><summary>The program and its output</summary>

```java id="text"
        Comparator<String> natural = Comparator.naturalOrder();
        Comparator<String> ignoreCase = String.CASE_INSENSITIVE_ORDER;
        Comparator<Object> german = Collator.getInstance(Locale.GERMAN);
```

```text id="text-out" output-of="text"
[Apple, Zoo, apple, banana, zebra, äpfel]
[Apple, apple, banana, zebra, Zoo, äpfel]
[äpfel, apple, Apple, banana, zebra, Zoo]
[äpfel, zebra, banana, apple, Zoo, Apple]
```

</details>

The case-insensitive order treats `Apple` and `apple` as equal, so they keep their input order, but it still puts `äpfel` last, because `ä` is not an `a` in any case. Only the collator places `äpfel` where a German reader expects it, next to `apple`. At its first level of comparison it treats `ä` as `a`, so it compares `äpfel` with `apple` as if the word were `apfel`, and `f` comes before `p`. Case counts only when everything else is equal, which is why `apple` and `Apple` end up side by side, lower case first.

`Collator` implements `Comparator<Object>`, which is why the program's variable has that type. It can still sort a stream of strings, because `sorted` accepts a `Comparator<? super T>` and `Object` is a supertype of `String` ([wildcards](/generics-in-java#wildcards)).

> [!DEEPER] Going deeper
> A collator's strength sets which differences count. At `PRIMARY` strength only base letters count, so `a`, `ä` and `A` are equal. `SECONDARY` also distinguishes accents, `TERTIARY` also distinguishes case, and `IDENTICAL` distinguishes any remaining difference; `TERTIARY` is the default. `setStrength(Collator.PRIMARY)` gives a comparison that ignores both case and accents, which suits searching. A sort compares each string many times, and a collator analyses both strings on every call. `getCollationKey(s)` does the analysis once and returns a `CollationKey` whose comparisons are cheap, which pays off for long lists. Finally, `String.compareTo` compares UTF-16 code units rather than Unicode code points. A character outside the Basic Multilingual Plane, such as an emoji, is stored as two surrogate code units, and surrogates have smaller codes than some ordinary characters near the end of the plane, such as the full-width letters, so code unit order and code point order disagree for those characters.

## Map entries {#entries}

To sort the entries of a map, `Map.Entry` offers four static factories: `comparingByKey()` and `comparingByValue()` for keys and values that are `Comparable`, and a version of each that takes a comparator. The classic use is a "top N" report. This program counts the words of the sentence "the quick fox and the lazy dog and the cat" in a `TreeMap` and lists the three most frequent words, breaking ties alphabetically:

<details><summary>The top three words</summary>

```java id="entries"
        var top = counts.entrySet().stream()
                .sorted(Map.Entry.<String, Integer>comparingByValue()
                        .reversed()
                        .thenComparing(Map.Entry.comparingByKey()))
                .limit(3)
                .toList();
```

```text id="entries-out" output-of="entries"
[the=3, and=2, cat=1]
```

</details>

The counts come from `counts.merge(w, 1, Integer::sum)`, which stores 1 for a new word and adds 1 otherwise. The word `the` occurs 3 times and `and` occurs 2 times. The five remaining words occur once each, and `comparingByKey()` breaks that tie alphabetically, so `cat` wins over `dog`, `fox`, `lazy` and `quick`, and the program prints `[the=3, and=2, cat=1]`.

The type witness `<String, Integer>` in front of `comparingByValue()` is needed for the reason given in the [inference](#inference) section. `comparingByValue()` is the receiver of `.reversed()`, so it gets no target type, the compiler infers `Object` for the key type, and the chain does not compile. The argument `Map.Entry.comparingByKey()` needs no witness, because as an argument it has a target type.

## Stable sorting {#stable}

A sort is **stable** if elements that compare as equal keep their relative order from the input. `List.sort`, `Collections.sort` and `Arrays.sort` for arrays of objects are guaranteed to be stable. They use TimSort, a merge sort that takes advantage of runs that are already in order. `Stream.sorted` is stable on an ordered stream ([encounter order](/do-you-know-java-streams#encounter-order)), such as the stream of a list; on an unordered stream, such as the stream of a `HashSet`, it promises nothing. `Arrays.sort` for arrays of primitives uses a quicksort and is not stable, which does no harm, since two equal `int` values cannot be told apart.

Stability makes it possible to sort by several keys in several passes, starting with the least significant key:

<details><summary>Two passes over the people</summary>

```java id="stable"
        List<Person> people = new ArrayList<>(Person.sample());
        people.sort(Comparator.comparingInt(Person::age));  // 1st pass
        people.sort(Comparator.comparing(Person::city));    // 2nd pass
        // equal cities keep the age order of the first pass
```

```text id="stable-out" output-of="stability"
[Boston:40, Boston:86, London:36, London:41, New York:85]
```

</details>

![Three columns of five boxes each. Input: New York:85, London:36, London:41, Boston:40, Boston:86. Pass 1, by age: London:36, Boston:40, London:41, New York:85, Boston:86. Pass 2, by city: Boston:40, Boston:86, London:36, London:41, New York:85. Boxes are coloured by city. A note says that within Boston 40 stays before 86, as after pass 1.](figures/stable-passes.svg)

*Figure 3. A stable sort by city keeps the age order of the first pass inside each city.*

The first pass orders everyone by age. The second pass sorts by city alone, so the two Boston entries tie, and the stable sort keeps them in the order the first pass left them: 40 before 86. The result is the order of a single comparator that compares by city and then by age. In general, stable passes by the keys $k_n, \dots, k_2, k_1$, in that order, give the same result as one sort by $k_1$, then $k_2$, up to $k_n$. The least significant key goes first because the last pass has the final word. Radix sort is built on the same idea ([sorting](/introduction-to-sorting)).

A single chained comparator is usually clearer, and one sort is cheaper than several. Stability is what makes several passes useful when the keys arrive one at a time, as in a table whose column headers the user clicks in turn: each click sorts by one column, and the previous order survives inside the ties. Stability also explains two outputs earlier in the chapter: Ada before Edward among the null nicknames, and `Apple` before `apple` in the case-insensitive order.

<Quiz id="q5" />

## Three classic bugs {#bugs}

The combinators remove most chances to get an order wrong. Three mistakes survive in real code: comparing by subtraction, using a comparator that disagrees with `equals`, and changing an object's key while a sorted collection holds it. The inference failure of the previous sections is a fourth, milder one, because it fails at compile time.

### Comparing by subtraction {#subtraction}

A comparator only has to return a number with the right sign, so `(a, b) -> a - b` looks like a neat shortcut for integers. It is negative when `a < b`, zero when they are equal and positive when `a > b`, but only as long as the subtraction does not overflow. A Java `int` has 32 bits and holds the values from $-2^{31}$ to $2^{31} - 1$, that is, from $-2147483648$ to $2147483647$; a result outside that range wraps around ([overflow](/java-operators-and-expressions#overflow)). The program sorts the five values 5, `MIN_VALUE`, 0, `MAX_VALUE` and $-5$, once with the subtraction and once with `Integer::compare`:

```text id="subtraction-out" output-of="subtraction"
broken:  [0, 5, 2147483647, -2147483648, -5]
correct: [-2147483648, -5, 0, 5, 2147483647]
```

<details><summary>Full program</summary>

```java id="subtraction-full"
package vf.ch07;

import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public class SubtractionBug {

    public static void main(String[] args) {
        List<Integer> values = List.of(5, Integer.MIN_VALUE, 0,
                                       Integer.MAX_VALUE, -5);
        Comparator<Integer> broken = (a, b) -> a - b;   // overflows!
        Comparator<Integer> correct = Integer::compare;

        List<Integer> a = new ArrayList<>(values);
        a.sort(broken);
        List<Integer> b = new ArrayList<>(values);
        b.sort(correct);
        System.out.println("broken:  " + a);
        System.out.println("correct: " + b);
    }
}
```

</details>

The broken comparator puts 0 before `MIN_VALUE`, the smallest `int`. Comparing 0 with it computes

$$
\begin{aligned}
0 - (-2^{31}) &= 2^{31} \\
&\to 2^{31} - 2^{32} = -2^{31},
\end{aligned}
$$

because $2^{31}$ does not fit and wraps around by $2^{32}$. The result is negative, so the comparator claims that 0 comes first.

Worse, the subtraction comparator is not even a consistent order. It says that `MAX_VALUE` comes after 0 (the difference is $2147483647$) and that 0 comes after $-1$ (the difference is 1). By transitivity `MAX_VALUE` should come after $-1$, but `MAX_VALUE` minus $-1$ is $2^{31}$, which wraps to $-2147483648$, so the comparator says it comes before.

![Three boxes in a triangle: MAX_VALUE at the top, 0 at the bottom left and −1 at the bottom right. Arrows point from the value the subtraction comparator puts first: from 0 to MAX_VALUE, labelled MAX − 0 = 2147483647; from −1 to 0, labelled 0 − (−1) = 1; and from MAX_VALUE to −1, labelled MAX − (−1), which wraps to −2147483648. The three arrows form a cycle.](figures/subtraction-cycle.svg)

*Figure 4. The subtraction comparator orders three values in a circle, so no sorted order of them exists.*

With a cycle like this, no correct sorted order exists, and what a sort returns depends on the algorithm and on the input order. TimSort sometimes notices the contradiction and throws an `IllegalArgumentException` with the message "Comparison method violates its general contract!". The documentation of `List.sort` calls that exception optional, so a broken comparator can just as well return a wrongly ordered list without complaint, as above.

<details><summary>The cycle and two floating-point traps, printed</summary>

```java title="SubtractionTraps.java"
import java.util.Comparator;

public class SubtractionTraps {

    public static void main(String[] args) {
        Comparator<Integer> bySubtraction = (a, b) -> a - b;
        int max = Integer.MAX_VALUE;
        System.out.println(bySubtraction.compare(max, 0) > 0);
        System.out.println(bySubtraction.compare(0, -1) > 0);
        System.out.println(bySubtraction.compare(max, -1) > 0);
        System.out.println(bySubtraction.compare(max, -1));

        Comparator<Double> byCast = (a, b) -> (int) (a - b);
        System.out.println(byCast.compare(0.5, 0.2));

        System.out.println(Double.compare(0.0, -0.0) + " "
                + Double.compare(Double.NaN, Double.NaN));
        System.out.println((0.0 == -0.0) + " "
                + (Double.NaN == Double.NaN));
    }
}
```

```text output-of="SubtractionTraps"
true
true
false
-2147483648
0
1 0
true false
```

</details>

The fix is to compare instead of subtracting: `Integer.compare(a, b)` (available since Java 7), `Long.compare`, `comparingInt`, or any factory from this chapter. None of them subtracts. Subtraction is safe only when both values are known to be small, such as ages, and even then the safe forms cost nothing. C programmers meet the same bug in [qsort comparators](/function-pointers-are-easy#safe-comparator).

Floating-point keys have their own trap. `(a, b) -> (int) (a - b)` is wrong even without overflow: $0.5 - 0.2 = 0.3$, which the cast truncates to 0, so 0.5 and 0.2 count as equal. `Double.compare` is correct, and it is also a proper total order where `==` is not: it puts $-0.0$ before $0.0$ and treats `NaN` as equal to itself and larger than every other value, while `0.0 == -0.0` is true and `NaN == NaN` is false.

> [!DEFINITION] The comparator contract
> For all `a`, `b` and `c`: `compare(a, b)` and `compare(b, a)` have opposite signs, or are both zero; if `compare(a, b) > 0` and `compare(b, c) > 0`, then `compare(a, c) > 0`; and if `compare(a, b) == 0`, then `compare(a, c)` and `compare(b, c)` have the same sign. A comparator that breaks any of these rules makes the result of a sort, and the contents of a sorted collection, unpredictable.

<Quiz id="q6" />

### Inconsistent with equals {#equals}

`TreeSet` and `TreeMap` ([sets](/collections-in-java#sets) and [maps](/collections-in-java#maps)) keep their elements in a search tree ordered by the comparator, and they use the comparator *instead of* `equals`: two elements that compare as equal are the same element. A comparator that ignores part of the data therefore merges elements that are different:

```java id="treeset"
        TreeSet<String> byLength =
                new TreeSet<>(Comparator.comparingInt(String::length));
        byLength.addAll(
                List.of("map", "fold", "zip", "lambda", "flat"));
        System.out.println(byLength);

        TreeSet<String> fixed = new TreeSet<>(
                Comparator.comparingInt(String::length)
                          .thenComparing(Comparator.naturalOrder()));
        fixed.addAll(List.of("map", "fold", "zip", "lambda", "flat"));
        System.out.println(fixed);
```

The first set prints `[map, fold, lambda]`. The word `zip` has the same length as `map` and `flat` the same length as `fold`, so `addAll` found an "equal" element already present each time and dropped the newcomer. The second comparator adds the natural order as a tie-breaker, which makes it consistent with `equals` for strings, and the set prints all five words: `[map, zip, flat, fold, lambda]`.

A comparator is **consistent with equals** if `compare(a, b) == 0` holds exactly when `a.equals(b)` is true. The `Set` interface is specified in terms of `equals`, so a `TreeSet` with an inconsistent comparator still behaves predictably, but it no longer obeys the `Set` contract: a `HashSet` and a `TreeSet` given the same elements can end up with different contents.

The JDK has a well-known example. For `BigDecimal`, `equals` compares the value and the scale, so `1.0` and `1.00` are different, while `compareTo` compares only the value and returns 0. A `HashSet` of the two holds 2 elements; a `TreeSet` holds 1. A `TreeMap` behaves the same way for keys: `put` with a key that compares as equal to an existing key keeps the existing key object and replaces its value. In a `TreeMap` built with `String.CASE_INSENSITIVE_ORDER`, putting `"Apple"` with 1 and then `"APPLE"` with 2 leaves one entry, `{Apple=2}`, and `get("apple")` returns 2.

<details><summary>BigDecimal in two sets, and a case-insensitive map</summary>

```java title="ConsistentWithEquals.java"
import java.math.BigDecimal;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.TreeMap;
import java.util.TreeSet;

public class ConsistentWithEquals {

    public static void main(String[] args) {
        BigDecimal one = new BigDecimal("1.0");
        BigDecimal alsoOne = new BigDecimal("1.00");
        System.out.println(one.equals(alsoOne) + " " + one.compareTo(alsoOne));

        Set<BigDecimal> hashed = new HashSet<>(List.of(one, alsoOne));
        Set<BigDecimal> sorted = new TreeSet<>(List.of(one, alsoOne));
        System.out.println(hashed.size() + " " + sorted.size());

        TreeMap<String, Integer> stock =
                new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
        stock.put("Apple", 1);
        stock.put("APPLE", 2);
        System.out.println(stock + " " + stock.get("apple"));
    }
}
```

```text output-of="ConsistentWithEquals"
false 0
2 1
{Apple=2} 2
```

</details>

Sometimes the inconsistency is exactly what the program wants. A map of HTTP header names should treat `Content-Type` and `content-type` as one key, and a case-insensitive `TreeMap` does that. The bug is to forget which rule a collection follows: hash-based collections use `equals` and `hashCode` ([the Object class](/java-object-methods#hashcode-contract)), and sorted collections use the comparator.

<Quiz id="q7" />

### Changing a key inside a sorted collection {#mutable-keys}

A `TreeSet` finds an element by walking down its tree, turning left or right as the comparator says. It places each element when the element is added and never looks at it again. If the key of an object changes while the set holds it, the element stays in a place that no longer matches its key, and searches go past it.

The program below keeps three tasks in a `TreeSet` ordered by priority, with priorities 1, 2 and 3, and then raises the priority of the `email` task from 1 to 5 while it is in the set. The set still prints `[email:5, backup:2, report:3]`, because iteration follows the tree and the tree was not rearranged. `contains(email)` returns false, and so does `remove(email)`. Then `add(email)` returns true, and the same object is in the set twice.

The search shows why. It starts at the root of the tree, which holds `backup` with priority 2. The key 5 is larger, so the search goes right, to `report` with priority 3; 5 is larger again, so it goes right once more and finds nothing. The `email` node is on the left of the root, where priority 1 belonged.

<details><summary>A task whose priority changes inside a TreeSet</summary>

```java title="MutableKey.java"
import java.util.Comparator;
import java.util.TreeSet;

public class MutableKey {

    static final class Task {
        private final String name;
        private int priority;

        Task(String name, int priority) {
            this.name = name;
            this.priority = priority;
        }

        String name() { return name; }
        int priority() { return priority; }
        void setPriority(int priority) { this.priority = priority; }

        @Override
        public String toString() { return name + ":" + priority; }
    }

    public static void main(String[] args) {
        TreeSet<Task> queue = new TreeSet<>(Comparator
                .comparingInt(Task::priority)
                .thenComparing(Task::name));
        Task email = new Task("email", 1);
        queue.add(email);
        queue.add(new Task("backup", 2));
        queue.add(new Task("report", 3));

        email.setPriority(5);                // the key changes in place
        System.out.println(queue);
        System.out.println(queue.contains(email));
        System.out.println(queue.remove(email));
        System.out.println(queue.add(email));
        System.out.println(queue);
    }
}
```

```text output-of="MutableKey"
[email:5, backup:2, report:3]
false
false
true
[email:5, backup:2, report:3, email:5]
```

</details>

The rule is simple to state: the fields a comparator reads must not change while the object is in a sorted collection. To change one, remove the object, change it, and add it again; better still, make the keys immutable, which records encourage. A `PriorityQueue` has the same weakness, since its heap is not reordered when an element changes, and so do `HashSet` and `HashMap` when a field used by `hashCode` changes ([mutable fields in equals and hashCode](/java-object-methods#mutable-keys)).

## Worked example: user-selectable sort orders {#sort-spec}

Tables in user interfaces, command-line tools and web APIs often let the user choose the order, as in a query string `?sort=city,-age`: by city, then by age in descending order. Because comparators are values that compose, turning such a specification into a comparator takes a dozen lines. The program keeps a map `KEYS` from each name a user may type (`last`, `first`, `age`, `city`) to the comparator for that key, and `parse` does the rest:

```java id="parse"
    /** Parses a spec such as "city,-age"; "-" means descending. */
    static Comparator<Person> parse(String spec) {
        return Stream.of(spec.split(","))
                .map(String::strip)
                .filter(key -> !key.isEmpty())
                .map(SortSpec::keyComparator)
                .reduce((a, b) -> 0, Comparator::thenComparing);
    }

    static Comparator<Person> keyComparator(String key) {
        boolean descending = key.startsWith("-");
        String name = descending ? key.substring(1) : key;
        Comparator<Person> order = KEYS.get(name);
        if (order == null) {
            throw new IllegalArgumentException("unknown sort key '"
                    + name + "'; expected one of "
                    + KEYS.keySet().stream().sorted().toList());
        }
        return descending ? order.reversed() : order;
    }
```

The specification is split at the commas, blanks are stripped and empty pieces dropped. Each remaining piece becomes its comparator, reversed if it starts with a minus sign. Here `reversed()` is applied to one key's comparator before it joins the chain, which is the scope rule of the [earlier section](#reversed) used on purpose. Finally `reduce` combines the comparators from left to right with `thenComparing`, starting from `(a, b) -> 0` ([reduction](/stream-terminal-operations#reduce) has its own chapter), the same fold from a neutral element as the [pipelines built from a list](/composing-functions#pipelines) of the previous chapter.

Three details make this robust. The starting comparator `(a, b) -> 0` reports a tie for every pair, so it is the identity of `thenComparing`: putting it in front of any comparator `c` gives an order that behaves exactly like `c`. An empty specification therefore yields a comparator under which all elements tie, and because the sort is stable the input order comes out unchanged. Unknown keys are rejected with a message that lists the valid ones, instead of being ignored. And because the allowed keys are data, a user can never sort by a property that the program did not choose to expose, which matters when the specification arrives in an HTTP request.

For `"city,-age"` the program prints Barbara, Edward, Alan, Ada, Grace: Boston first, oldest first within it. The empty specification prints the people in input order, and `"city,height"` stops with an error message that names the unknown key `height` and lists the four valid ones.

<details><summary>Full program and output</summary>

```java id="sortspec-full"
package vf.ch07;

import java.util.Comparator;
import java.util.Map;
import java.util.stream.Stream;

public class SortSpec {

    static final Map<String, Comparator<Person>> KEYS = Map.of(
            "last", Comparator.comparing(Person::last),
            "first", Comparator.comparing(Person::first),
            "age", Comparator.comparingInt(Person::age),
            "city", Comparator.comparing(Person::city));

    /** Parses a spec such as "city,-age"; "-" means descending. */
    static Comparator<Person> parse(String spec) {
        return Stream.of(spec.split(","))
                .map(String::strip)
                .filter(key -> !key.isEmpty())
                .map(SortSpec::keyComparator)
                .reduce((a, b) -> 0, Comparator::thenComparing);
    }

    static Comparator<Person> keyComparator(String key) {
        boolean descending = key.startsWith("-");
        String name = descending ? key.substring(1) : key;
        Comparator<Person> order = KEYS.get(name);
        if (order == null) {
            throw new IllegalArgumentException("unknown sort key '"
                    + name + "'; expected one of "
                    + KEYS.keySet().stream().sorted().toList());
        }
        return descending ? order.reversed() : order;
    }

    public static void main(String[] args) {
        for (String spec : new String[] {"city,-age", "-age", "",
                                         "last,first"}) {
            System.out.printf("%-12s %s%n", "\"" + spec + "\"",
                    Person.sample().stream().sorted(parse(spec))
                            .map(Person::first).toList());
        }
        try {
            parse("city,height");
        } catch (IllegalArgumentException e) {
            System.out.println(e.getMessage());
        }
    }
}
```

```text id="sortspec-out" output-of="sortspec"
"city,-age"  [Barbara, Edward, Alan, Ada, Grace]
"-age"       [Barbara, Grace, Alan, Edward, Ada]
""           [Grace, Ada, Alan, Edward, Barbara]
"last,first" [Edward, Grace, Barbara, Ada, Alan]
unknown sort key 'height'; expected one of [age, city, first, last]
```

</details>

<Quiz id="q8" />

## Primitive keys {#primitive-keys}

`comparing(Person::age)` also works for an `int` property: the compiler boxes each `int` into an `Integer`, which is `Comparable`. The price is paid on every comparison, and a sort of $n$ elements makes up to about $n \log_2 n$ comparisons, roughly 20 million for a million elements. `Integer.valueOf` is guaranteed to cache the boxes for values from $-128$ to $127$ ([the Integer cache](/basics-of-java-for-c-programmers#integer-cache)) and may cache more, but by default a key outside that range needs a new object each time, unless the JIT compiler manages to remove the allocation. `comparingInt(Person::age)` passes the two `int` keys straight to `Integer.compare`, and the same reasoning applies to `comparingLong` and `comparingDouble`. The primitive functional interfaces behind them, such as `ToIntFunction`, exist for the same reason ([functional interfaces](/java-functional-interfaces#primitive-specializations)).

In a benchmark that sorts records by an `int` key both ways, the boxed version took about 10 percent longer for 10,000 elements, although the error margins of the two results overlap, and for 1,000,000 elements the gap shrank to about 1.5 percent, well inside the margins, because most of the time there goes into the sort itself and its memory accesses. The gain is modest, but the primitive factory costs nothing in readability, so use it whenever the key is a primitive.

> [!REALRUN] On a real machine
> JMH measured the two sorts on an Apple M3 Pro with JDK 25 (3 forks, 5 measurements of 1 second each), in milliseconds per sort. The keys are random values below one million, so the `Integer` cache does not help:
>
> ```java id="bench"
>     @Benchmark
>     public List<Person> boxedKey() {
>         List<Person> copy = new ArrayList<>(people);
>         copy.sort(Comparator.comparing(Person::age));   // Integer keys
>         return copy;
>     }
>
>     @Benchmark
>     public List<Person> intKey() {
>         List<Person> copy = new ArrayList<>(people);
>         copy.sort(Comparator.comparingInt(Person::age)); // int keys
>         return copy;
>     }
> ```
>
> | Elements | `comparing`, ms | `comparingInt`, ms |
> |---|---|---|
> | 10,000 | 0.564 ± 0.044 | 0.513 ± 0.040 |
> | 1,000,000 | 177.2 ± 3.9 | 174.6 ± 5.0 |

## The complete Comparator API {#api}

The whole interface fits on one screen. The list below was printed from a Java 25 JDK by reflection, sorted with a comparator chain of its own (by kind, then by name, then by number of parameters). The abstract `compare` and the redeclared `equals` date from Java 1.2; every default and static method was added in Java 8. That is the interface as of Java 25. Java 26 added two more default methods, `min(a, b)` and `max(a, b)`, which return the smaller or the larger of two arguments under the comparator, and the first argument when the two tie.

<details><summary>Every method of Comparator</summary>

```text id="api-out" output-of="api"
abstract compare(T, T)
abstract equals(Object)
default reversed()
default thenComparing(Comparator<? super T>)
default thenComparing(Function<? super T, ? extends U>)
default thenComparing(Function<? super T, ? extends U>, Comparator<? super U>)
default thenComparingDouble(ToDoubleFunction<? super T>)
default thenComparingInt(ToIntFunction<? super T>)
default thenComparingLong(ToLongFunction<? super T>)
static  comparing(Function<? super T, ? extends U>)
static  comparing(Function<? super T, ? extends U>, Comparator<? super U>)
static  comparingDouble(ToDoubleFunction<? super T>)
static  comparingInt(ToIntFunction<? super T>)
static  comparingLong(ToLongFunction<? super T>)
static  naturalOrder()
static  nullsFirst(Comparator<? super T>)
static  nullsLast(Comparator<? super T>)
static  reverseOrder()
```

</details>

Two abstract methods might seem to disqualify `Comparator` as a [functional interface](/java-functional-interfaces#functional-interface), which must have exactly one. They do not, because `equals` is a public method of `Object`, and an interface that redeclares a public `Object` method does not count it as abstract: every implementation inherits `equals` from `Object` anyway. The interface redeclares it only to document what equality of two comparators means.

## A last exercise: reading a sort specification {#exercise}

**Problem.** With the `SortSpec` parser of the worked example, in what order does the specification `"-city,first"` put the five people? Give their first names.

> [!SOLUTION] Show solution
>
> 1. The specification has two keys: `-city`, the city comparator reversed, and `first`, the first-name comparator. The chain is the reversed city order, then the first name.
> 2. Cities in descending order are New York, London, Boston. New York has only Grace.
> 3. London has Ada and Alan. They tie on the city, so the first name decides, and Ada comes before Alan because `d` comes before `l`.
> 4. Boston has Barbara and Edward, and the first name puts Barbara first.
> 5. The order is Grace, Ada, Alan, Barbara, Edward.

Every comparator in this chapter was a lambda or a method reference. The next chapter, [lambdas under the hood](/lambdas-under-the-hood), shows what the compiler turns `Person::age` into, and [why a lambda that captures nothing](/lambdas-under-the-hood#allocation) is usually created only once.
