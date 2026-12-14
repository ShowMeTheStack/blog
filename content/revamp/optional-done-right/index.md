---
title: "Optional Done Right"
slug: "optional-done-right"
date: "2026-12-14"
updated: "2026-12-14"
description: "Optional puts the possibility of a missing result into a method's return type. This chapter creates, transforms and unpacks optionals without calling get, covers the primitive variants and the stream bridge, lists the anti-patterns, rebuilds Optional as a sealed Maybe type and checks the laws behind map and flatMap."
tags: [java, optional, null-safety, functional-programming, api-design, sealed-types, monads]
series: "Java"
series_order: 55
teaches: [optional-creation, optional-map-flatmap-filter, orelse-vs-orelseget, optional-stream, optional-primitive-variants, optional-anti-patterns, optional-api-guidelines, maybe-from-scratch, optional]
mentions: [null-pointer, helpful-null-pointer-messages, findfirst-vs-findany, map-filter-flatmap, primitive-streams, method-references, supplier-as-thunk, identity-vs-equality, java-serialization-basics, project-valhalla, sealed-interfaces-with-records, record-patterns, unnamed-variables-and-patterns, product-and-sum-types, function-andthen-compose-identity, functors, monads, property-based-testing]
prerequisites: [map-filter-flatmap, findfirst-vs-findany, sealed-interfaces-with-records, record-patterns, method-references]
merged_from: []
---

`Optional` has already appeared in this series as the result of [`findFirst`, `max` and `reduce`](/stream-terminal-operations#finding) and of the [prisms](/immutable-updates#optics) in the previous chapter, and [algebraic data types](/algebraic-data-types#generic) counted its values as $1 + T$: one empty value, or one value for each value of `T`. This chapter is about using it well. Most of that is knowing the narrow job `Optional` was designed for, and learning about a dozen methods that make the "test with `isPresent`, then call `get`" pattern unnecessary.

**Prerequisites:** [map and flatMap on streams](/stream-intermediate-operations#flatmap), [method references](/java-method-references), and [sealed interfaces of records](/sealed-types) with [record patterns](/record-and-unnamed-patterns) for the section that rebuilds `Optional`.

## Why Optional exists {#why}

A method that looks something up has two kinds of answer: the thing it found, or the news that there is no such thing. For most of Java's history the second answer was `null`. The running example of this chapter is a small staff directory that keeps names, managers and e-mail addresses in three maps. Ada runs the place, Bob and Dee report to her, and Cy reports to Bob. Only Ada and Dee have e-mail addresses. Here is a lookup written in the old style:

```java id="nulls"
    /** The manager's address, or null if any link is missing. */
    public String managerEmailOrNull(String id) {
        String boss = managers.get(id);
        if (boss == null) {
            return null;
        }
        String address = emails.get(boss);
        if (address == null) {
            return null;
        }
        return address.toLowerCase();
    }
```

Nothing in the signature says that the result can be `null`. The author knows and checks twice, but the caller has to read the comment, or the source, or find out in production. For Bob the method returns Ada's address. For Cy it returns `null`, because Cy's manager is Bob and Bob has no address. A caller who forgets the check and calls `endsWith(".org")` on Cy's result gets a `NullPointerException`. Since Java 14 (JEP 358, on by default since Java 15) its message says exactly which call returned `null`, but only after the program has failed.

With `Optional` the possibility of absence moves into the type. Each lookup returns `Optional<String>`, and the chain reads like a sentence: take the manager if there is one, then that person's address if there is one, then convert it to lower case.

```java id="find-chain"
    public Optional<String> name(String id) {
        return Optional.ofNullable(names.get(id));
    }

    public Optional<String> manager(String id) {
        return Optional.ofNullable(managers.get(id));
    }

    public Optional<String> email(String id) {
        return Optional.ofNullable(emails.get(id));
    }

    /** The manager's address, if every link exists. */
    public Optional<String> managerEmail(String id) {
        return manager(id)
                .flatMap(this::email)
                .map(String::toLowerCase);
    }
```

Now the forgetful caller does not get as far as a test run. `managerEmail("cy")` has type `Optional<String>`, and `Optional` has no `endsWith` method, so the compiler reports "cannot find symbol". The caller must decide what "no address" means. The demo below decides that it means "not `.org`": it maps the address to the result of `endsWith(".org")` and finishes with `orElse(false)`, so it prints `false` for Cy.

<details><summary>Both versions side by side, the compile error and the output</summary>

```java id="why-demo"
        System.out.println(dir.managerEmailOrNull("bob"));
        System.out.println(dir.managerEmailOrNull("cy"));
        try {
            boolean org = dir.managerEmailOrNull("cy").endsWith(".org");
            System.out.println(org);
        } catch (NullPointerException e) {
            System.out.println(e.getMessage());
        }

        System.out.println(dir.managerEmail("bob"));
        System.out.println(dir.managerEmail("cy"));
        boolean org = dir.managerEmail("cy")
                .map(address -> address.endsWith(".org"))
                .orElse(false);
        System.out.println(org);
```

```text id="why-out" output-of="whyoptional"
ada@example.org
null
Cannot invoke "String.endsWith(String)" because the return value of "vf.ch30.Directory.managerEmailOrNull(String)" is null
Optional[ada@example.org]
Optional.empty
false
```

```java id="forget"
        return dir.managerEmail("cy").endsWith(".org");
```

```text id="forget-err" output-of="forgetfulcaller"
ForgetfulCaller.java:8: error: cannot find symbol
        return dir.managerEmail("cy").endsWith(".org");
                                     ^
  symbol:   method endsWith(String)
  location: class Optional<String>
```

</details>

![Two rows of boxes. Top row, for Bob: manager("bob") gives Optional[ada], flatMap(email) gives Optional[ada@example.org], map(toLowerCase) gives Optional[ada@example.org]. Bottom row, for Cy: manager("cy") gives Optional[bob], flatMap(email) gives Optional.empty because Bob has no address, and map(toLowerCase) is skipped, so the result stays Optional.empty.](figures/optional-chain.svg)

*Figure 1. The chain of `managerEmail`. Each step runs only when the previous one produced a value; after the first empty result the rest of the chain passes the empty optional along.*

That is the whole purpose of `Optional`, and its designers stated it narrowly. Brian Goetz, Java's language architect, described it as "a limited mechanism for library method return types where there needed to be a clear way to represent 'no result', and using null for such was overwhelmingly likely to cause errors." The Javadoc's API note says the same and adds a rule: a variable whose type is `Optional` should never itself be `null`. `Optional` is therefore meant for return values. Fields, parameters and most other places that may hold `null` are better handled in other ways, which the [section on anti-patterns](#anti-patterns) describes, and [a later section](#maybe) rebuilds `Optional` as a small sealed type.

## Creating optionals {#creating}

There are three factory methods. `Optional.of(value)` wraps a value that must not be `null`. `Optional.empty()` returns the empty optional. `Optional.ofNullable(value)` is the bridge from the old world: it turns `null` into empty and anything else into a present optional. It is the one to use on the result of `Map.get`, on a getter of a legacy class, or on any other API that answers with `null`.

`Optional.of` is for values that you know are present, and it checks: `Optional.of(null)` throws a `NullPointerException` at once. That is useful, because the failure happens where the wrong assumption was made instead of somewhere later. `Optional` is a `final` class with no public constructor, so these three methods are the only way to make one.

Two optionals are equal when both are empty or when both hold equal values, and `toString` prints `Optional[tea]` or `Optional.empty`. The hash code of a present optional is the hash code of its value, and the hash code of the empty optional is 0.

<details><summary>The three factories, Optional.of(null), equality and the output</summary>

```java id="creating"
        Optional<String> tea = Optional.of("tea");
        Optional<String> nothing = Optional.empty();
        Optional<String> paris =
                Optional.ofNullable(capitals.get("France"));
        Optional<String> atlantis =
                Optional.ofNullable(capitals.get("Atlantis"));
        System.out.println(tea + " " + nothing);
        System.out.println(paris + " " + atlantis);

        try {
            Optional<String> oops =
                    Optional.of(capitals.get("Atlantis"));
            System.out.println(oops);
        } catch (NullPointerException e) {
            System.out.println("Optional.of(null): " + e);
        }

        System.out.println(tea.equals(Optional.of("tea")) + " "
                + nothing.equals(atlantis) + " "
                + nothing.hashCode());
```

```text id="creating-out" output-of="creating"
Optional[tea] Optional.empty
Optional[Paris] Optional.empty
Optional.of(null): java.lang.NullPointerException
true true 0
```

</details>

<Quiz id="q1" />

## map, flatMap and filter {#transforming}

`map(f)` applies a function to the value, if there is one, and wraps the result in a new optional. On an empty optional it does nothing and returns empty, so a chain of `map` calls never needs a check between the steps.

When the function itself returns an `Optional`, as every lookup in the directory does, `map` puts one optional inside another and gives `Optional<Optional<String>>`. That is almost never what you want. `flatMap(f)` applies the function and returns its result directly, without wrapping it again. It is the same flattening that [`Stream.flatMap`](/stream-intermediate-operations#flatmap) performs, for a container that holds at most one element. Since Java 9 its signature also accepts a function whose result is an optional of a subtype, so a function returning `Optional<Integer>` can feed an `Optional<Number>`.

`filter(p)` keeps the value only if it passes the test `p`, and turns a present optional that fails it into an empty one.

```java id="transforming"
        System.out.println(dir.name("bob").map(String::toUpperCase));
        System.out.println(dir.name("zed").map(String::toUpperCase));

        Optional<Optional<String>> nested =
                dir.manager("cy").map(dir::name);
        Optional<String> flat = dir.manager("cy").flatMap(dir::name);
        System.out.println(nested + " " + flat);

        System.out.println(dir.email("ada")
                .filter(address -> address.endsWith(".org")));
        System.out.println(dir.email("dee")
                .filter(address -> address.endsWith(".org")));

        Map<String, Integer> ages = Map.of("Ada", 36);
        System.out.println(dir.name("ada").map(ages::get));
        System.out.println(dir.name("bob").map(ages::get));
```

```text id="transforming-out" output-of="transforming"
Optional[BOB]
Optional.empty
Optional[Optional[Bob]] Optional[Bob]
Optional[ada@example.org]
Optional.empty
Optional[36]
Optional.empty
```

The output follows the code line by line. Bob's name becomes `BOB`, and the unknown id `zed` stays empty. Cy's manager mapped through `dir::name` gives the nested `Optional[Optional[Bob]]`, while `flatMap` gives `Optional[Bob]`. Ada's address passes the `.org` test, and Dee's `.com` address does not.

The last two lines show a rule of `map` that surprises people. If the function returns `null`, the result is an empty optional and no exception is thrown. `ages::get` returns `null` for Bob, who has no age in the map, so `map` gives `Optional.empty`. This lets `map` walk through getters and `Map.get` calls that answer `null`. [The section on laws](#laws) shows what this convenience costs. `flatMap` is stricter: its function must return an optional, and if it returns `null`, `flatMap` throws a `NullPointerException`.

<Quiz id="q2" />

## Getting the value out {#extracting}

Sooner or later the value has to leave the optional. Java 8 offered five ways to do it: `orElse`, `orElseGet`, `orElseThrow` with a supplier, `get` and `ifPresent`. Three later releases added more.

### orElse and orElseGet {#orelse}

`orElse(other)` returns the value, or `other` when the optional is empty. `orElseGet(supplier)` does the same with a default that is computed only when it is needed. The difference matters when the default is expensive to compute or has side effects. In this example the default is a slow search of an archive, which prints a line each time it runs:

```java id="orelse"
    static String archive(String id) {
        System.out.println("  (searching the archive for " + id + ")");
        return "former employee";
    }

        System.out.println("orElse:");
        String a = dir.name("ada").orElse(archive("ada"));
        System.out.println("orElseGet:");
        String b = dir.name("ada").orElseGet(() -> archive("ada"));
        String c = dir.name("zed").orElseGet(() -> archive("zed"));
        System.out.println(a + ", " + b + ", " + c);
```

```text id="orelse-out" output-of="extracting"
orElse:
  (searching the archive for ada)
orElseGet:
  (searching the archive for zed)
Ada, Ada, former employee
```

Ada is in the directory, yet `orElse` searches the archive for her anyway. Its argument is an ordinary method argument, and Java evaluates every argument before it calls the method, so `archive("ada")` runs before `orElse` has even looked at the optional. `orElseGet` receives a lambda instead of a value. The lambda is a recipe for the default, and `orElseGet` calls it only when the optional is empty, so the archive is searched only for Zed, who is missing.

![Three rows of three steps. First row, orElse with archive("ada") as its argument: archive("ada") runs first, then orElse sees Optional[Ada] and returns Ada, and the default is discarded. Second row, orElseGet with a lambda for Ada: the lambda is created but not called, orElseGet sees Optional[Ada] and returns Ada, and the lambda is never used. Third row, orElseGet for zed: orElseGet sees Optional.empty, the lambda runs archive("zed"), and the result is former employee.](figures/orelse-orelseget.svg)

*Figure 2. When the default is computed. `orElse` receives a finished value, so the work is done before the call; `orElseGet` receives a supplier and runs it only for an empty optional.*

> [!WARNING]
> `orElse` always evaluates its argument. Use it for constants and values you already have, such as `orElse("")`, `orElse(0)` or `orElse(List.of())`. Use `orElseGet` whenever the default is computed: a lookup, an allocation you care about, or anything with a side effect such as logging. A method call inside the parentheses of `orElse` is the warning sign.

The other three Java 8 methods are short to describe. `orElseThrow(supplier)` turns absence into an exception of your choice, such as an `IllegalArgumentException` with the message "no id zed". It is the right tool when a missing value is a bug or a bad request rather than a normal outcome. `get()` returns the value or throws `NoSuchElementException` with the message "No value present". `ifPresent(action)` runs an action only when there is a value and does nothing otherwise.

<details><summary>orElseThrow, get and ifPresent, with the rest of the output</summary>

```java id="extract-rest"
        try {
            String name = dir.name("zed").orElseThrow(
                    () -> new IllegalArgumentException("no id zed"));
            System.out.println(name);
        } catch (IllegalArgumentException e) {
            System.out.println(e);
        }

        try {
            System.out.println(dir.name("zed").get());
        } catch (NoSuchElementException e) {
            System.out.println(e);
        }

        dir.email("ada").ifPresent(System.out::println);
        dir.email("bob").ifPresent(System.out::println);
```

```text id="extract-rest-out" output-of="extracting"
java.lang.IllegalArgumentException: no id zed
java.util.NoSuchElementException: No value present
ada@example.org
```

</details>

<Quiz id="q3" />

### What Java 9, 10 and 11 added {#later-releases}

`Optional` was not finished in Java 8, and each of the next three releases filled a gap.

Java 9 added `or(supplier)`, which is `orElseGet` for optionals: when this optional is empty, it asks the supplier for another optional. That makes it the tool for a chain of fallbacks, each consulted only if the previous one found nothing. In the demo a small cache knows only Ada, so `cached(id).or(() -> dir.name(id))` gives `Optional[Ada (cached)]` for Ada, falls back to the directory for Bob, and stays empty for Zed. Java 9 also added `ifPresentOrElse(action, emptyAction)`, which completes `ifPresent` with an action for the empty case. For Ada it sends mail, and for Bob, who has no address, it posts a letter.

Java 10 added `orElseThrow()` with no arguments. It does exactly what `get()` does. It exists because `get` was a poor name: a method called `get` looks safe to call, while a method called `orElseThrow` tells the reader what happens when the optional is empty. Prefer it wherever you would have written `get()`.

Java 11 added `isEmpty()`, the negation of `isPresent()`, which reads better in a filter such as `filter(id -> dir.email(id).isEmpty())`. For the four staff members that filter keeps Bob and Cy.

<details><summary>or, ifPresentOrElse, orElseThrow() and isEmpty, with their output</summary>

```java id="fallback"
        for (String id : new String[] {"ada", "bob", "zed"}) {
            Optional<String> name = cached(id).or(() -> dir.name(id));
            System.out.println(id + ": " + name);
        }

        for (String id : new String[] {"ada", "bob"}) {
            dir.email(id).ifPresentOrElse(
                    to -> System.out.println("mail " + to),
                    () -> System.out.println("post a letter to " + id));
        }
```

```text id="fallback-out" output-of="fallbackchain"
ada: Optional[Ada (cached)]
bob: Optional[Bob]
zed: Optional.empty
mail ada@example.org
post a letter to bob
```

```java id="noarg"
        String boss = dir.manager("cy").orElseThrow();
        System.out.println(boss);
        try {
            dir.manager("ada").orElseThrow();
        } catch (NoSuchElementException e) {
            System.out.println(e);
        }
```

```text id="noarg-out" output-of="noargorelsethrow"
bob
java.util.NoSuchElementException: No value present
```

```java id="isempty"
        List<String> noEmail = ids.stream()
                .filter(id -> dir.email(id).isEmpty())
                .collect(Collectors.toList());
        System.out.println("no e-mail: " + noEmail);
```

```text id="isempty-out" output-of="isemptycheck"
no e-mail: [bob, cy]
```

</details>

## Optionals and streams {#streams}

A stream of lookups is a stream of optionals, and usually only the present values matter. In Java 8 that took two steps: `filter(Optional::isPresent)` followed by `map(Optional::get)`, an unsafe `get` that the filter made safe. Java 9 gave `Optional` a `stream()` method that returns a stream of zero or one elements, so `flatMap(Optional::stream)` does both steps at once. Mapping the four ids through `dir::email` and then flattening with `Optional::stream` keeps the two addresses that exist.

Seen as a stream, an optional also combines with everything streams can do. A list of suppliers of optionals becomes a lazy fallback chain of any length: map each supplier to its result, flatten with `Optional::stream`, and take `findFirst()`. Because streams process one element at a time, `findFirst` stops at the first source that finds something, and the later suppliers are never called. In the demo Bob has no address, so the first source is empty and the second, his manager's address, wins; the third source, a fixed office address, is never asked.

The opposite direction, from a stream to an optional, is what `findFirst`, `findAny`, `min`, `max` and the one-argument `reduce` do. Each returns an empty optional for an empty stream, and the caller handles both cases, for example with `ifPresentOrElse`, as the [first streams chapter](/do-you-know-java-streams#tour) did when it searched for the first even number. One trap belongs here: an optional cannot hold `null`, so `findFirst` throws a `NullPointerException` when the element it selects is `null`, as [terminal operations](/stream-terminal-operations#finding) showed.

<details><summary>The Java 8 and Java 9 versions, the fallback chain and the output</summary>

```java id="streams"
        List<String> before = ids.stream()
                .map(dir::email)
                .filter(Optional::isPresent)
                .map(Optional::get)
                .collect(toList());

        List<String> after = ids.stream()
                .map(dir::email)
                .flatMap(Optional::stream)
                .collect(toList());

        List<Supplier<Optional<String>>> sources = List.of(
                () -> dir.email("bob"),
                () -> dir.manager("bob").flatMap(dir::email),
                () -> Optional.of("office@example.org"));
        Optional<String> contact = sources.stream()
                .map(Supplier::get)
                .flatMap(Optional::stream)
                .findFirst();
        System.out.println(contact);

        long withEmail = Stream.of("ada", "bob", "cy", "dee")
                .flatMap(id -> dir.email(id).stream())
                .count();
        System.out.println(withEmail + " of 4 have an address");
```

```text id="streams-out" output-of="optionalstreams"
[ada@example.org, dee@example.com]
[ada@example.org, dee@example.com]
Optional[ada@example.org]
2 of 4 have an address
```

</details>

<Quiz id="q4" />

## OptionalInt, OptionalLong and OptionalDouble {#primitive}

The [primitive streams](/primitive-streams) return primitive optionals from `max`, `min`, `average`, `findFirst`, `findAny` and the one-argument `reduce`. These hold an `int`, `long` or `double` without boxing it. Their getters carry the type in their names: `getAsInt`, `getAsLong` and `getAsDouble`. They also have `orElse`, `orElseGet`, `orElseThrow`, `ifPresent`, `ifPresentOrElse`, `isPresent`, `isEmpty` and `stream`.

For the scores 72, 91 and 85, `max()` gives `OptionalInt[91]` and `average()` gives an `OptionalDouble` holding $248/3 \approx 82.67$, while `max()` of an empty array gives `OptionalInt.empty`. `nobody.orElse(-1)` then gives -1.

What the primitive optionals lack is the whole middle of the API: there is no `map`, `flatMap`, `filter` or `or`. A call such as `best.map(...)` on an `OptionalInt` fails to compile with "cannot find symbol". They exist so that a primitive stream can return a result without boxing it, and they were never meant to be computed with. To transform one, go through its `stream()`, which gives an `IntStream` with every stream operation, and come back with `findFirst()`. Mapping the best score through `s >= 90 ? "A" : "B"` this way gives `Optional[A]`, and `best.stream().boxed().findFirst()` turns the `OptionalInt` into an `Optional<Integer>`.

<details><summary>The primitive optionals, the missing map and the output</summary>

```java id="primitive"
        OptionalInt best = IntStream.of(scores).max();
        OptionalDouble mean = IntStream.of(scores).average();
        OptionalInt nobody = IntStream.of(none).max();
        System.out.println(best + " " + mean + " " + nobody);
        System.out.println(best.getAsInt() + " "
                + nobody.orElse(-1) + " "
                + mean.orElseThrow(IllegalStateException::new));

        Optional<String> grade = best.stream()
                .mapToObj(s -> s >= 90 ? "A" : "B")
                .findFirst();
        Optional<Integer> boxed = best.stream().boxed().findFirst();
        System.out.println(grade + " " + boxed);
```

```text id="primitive-out" output-of="primitiveoptionals"
OptionalInt[91] OptionalDouble[82.66666666666667] OptionalInt.empty
91 -1 82.66666666666667
Optional[A] Optional[91]
```

```java id="nomap"
        OptionalInt best = IntStream.of(72, 91, 85).max();
        var grade = best.map(s -> s >= 90 ? "A" : "B");
```

```text id="nomap-err" output-of="nomaponoptionalint"
NoMapOnOptionalInt.java:12: error: cannot find symbol
        var grade = best.map(s -> s >= 90 ? "A" : "B");
                        ^
  symbol:   method map((s)->s >= [...]: "B")
  location: variable best of type OptionalInt
```

</details>

<Quiz id="q5" />

## Five anti-patterns {#anti-patterns}

`Optional` is easy to use badly, and most misuse falls into five patterns. Each one has a simple repair.

**1. `isPresent` followed by `get`.** Code that tests `email.isPresent()` and then returns `email.get().toLowerCase()` is a `null` check in disguise, with a `get` that the compiler cannot prove is guarded. Almost every such pair is a `map` and an `orElse`: map the address with `String::toLowerCase` and finish with `orElse("(no e-mail)")`. A variant calls the same lookup twice, once to test and once to use. `filter` followed by `isPresent` does the same in one pass. A `get` without any test fails on an empty optional, as a puzzle in [modern Java gotchas](/modern-java-gotchas#stream-puzzles) shows.

**2. Optional parameters.** A method such as `greetBefore`, whose first parameter is an `Optional<String>` title, makes every caller wrap its argument, and it does not even prevent `null`: a caller can pass `null` for the optional itself, and the method now has three cases to handle. Two overloads, `greet(name)` and `greet(title, name)`, say the same thing more simply. A nullable parameter documented as such is the other option.

**3. Optional fields.** A field of type `Optional<String>` costs an extra object per instance, is not serializable, and can itself be set to `null`. The demo calls `setNickname(null)`, and the getter then returns `null` where its type promises an optional. Keep the field nullable and private, and let the getter return `Optional.ofNullable(nickname)`. Absence is then handled once, inside the class, and callers still get the type.

**4. Optional collections.** A collection already has a way to say "nothing": it is empty. An `Optional<List<String>>` has two ways, an empty optional and an empty list, and every caller must handle both. Return an empty collection, stream or array instead, for example with `REPORTS.getOrDefault(id, List.of())`. The reverse, a `List<Optional<String>>`, has the same problem; filter out the empty ones while building the list, with `flatMap(Optional::stream)`.

**5. `Optional.of` on a value that may be `null`.** `Optional.of(map.get(key))` throws when the key is missing, which is exactly the case the optional was meant to handle. Use `ofNullable`.

A sixth misuse is milder. Wrapping a variable with `ofNullable` and unwrapping it at once with `orElse("guest")`, only to replace a `null` with a default, creates an optional for a single line. `Objects.requireNonNullElse`, added in Java 9, takes the value and the default and says the same thing directly, and `requireNonNullElseGet` is its lazy form.

<details><summary>The five pairs and their output</summary>

```java id="anti"
    static String contactBefore(String id) {
        Optional<String> email = DIR.email(id);
        if (email.isPresent()) {
            return email.get().toLowerCase();
        }
        return "(no e-mail)";
    }

    static String contactAfter(String id) {
        return DIR.email(id)
                .map(String::toLowerCase)
                .orElse("(no e-mail)");
    }

    static String greetBefore(Optional<String> title, String name) {
        return title.map(t -> t + " " + name).orElse(name);
    }
    // greetBefore(Optional.empty(), "Ada"), or greetBefore(null, "Ada")

    static String greet(String name) {
        return name;
    }

    static String greet(String title, String name) {
        return title + " " + name;
    }

    static Optional<List<String>> reportsBefore(String id) {
        return Optional.ofNullable(REPORTS.get(id));
    }

    static List<String> reports(String id) {
        return REPORTS.getOrDefault(id, List.of());
    }

    static final class ProfileBefore {
        private Optional<String> nickname = Optional.empty();

        void setNickname(Optional<String> nickname) {
            this.nickname = nickname;
        }

        Optional<String> nickname() {
            return nickname;
        }
    }

    static final class Profile {
        private String nickname;          // null when not set

        void setNickname(String nickname) {
            this.nickname = nickname;
        }

        Optional<String> nickname() {
            return Optional.ofNullable(nickname);
        }
    }

    static boolean hasOrgManagerBefore(String id) {
        return DIR.managerEmail(id).isPresent()
                && DIR.managerEmail(id).get().endsWith(".org");
    }

    static boolean hasOrgManager(String id) {
        return DIR.managerEmail(id)
                .filter(address -> address.endsWith(".org"))
                .isPresent();
    }

    public static void main(String[] args) {
        System.out.println(contactBefore("ada") + " "
                + contactAfter("ada") + " " + contactAfter("bob"));
        System.out.println(greetBefore(Optional.of("Dr"), "Ada") + ", "
                + greet("Dr", "Ada") + ", " + greet("Ada"));
        System.out.println(reportsBefore("cy") + " " + reports("cy")
                + " " + reports("ada").size());
        Profile p = new Profile();
        ProfileBefore q = new ProfileBefore();
        q.setNickname(null);           // compiles, and breaks the field
        System.out.println(p.nickname() + " " + q.nickname());
        System.out.println(hasOrgManagerBefore("bob") + " "
                + hasOrgManager("bob") + " " + hasOrgManager("ada"));
    }
```

```text id="anti-out" output-of="antipatterns"
ada@example.org ada@example.org (no e-mail)
Dr Ada, Dr Ada, Ada
Optional.empty [] 2
Optional.empty null
true true false
```

</details>

The output shows each pair agreeing. The lines are, in order: Ada's contact from both versions and Bob's from the new one; the greeting from `greetBefore`, from `greet("Dr", "Ada")` and from `greet("Ada")`; Cy's reports from `reportsBefore` and from `reports`, followed by the number of Ada's reports, 2; the two nicknames; and whether Bob's manager has an `.org` address by both methods, followed by the same test for Ada, who has no manager. The fourth line is the broken field: the well-designed `Profile` reports `Optional.empty`, while `ProfileBefore` returns a plain `null` from a method whose return type is `Optional<String>`.

**Problem.** A method takes an `Optional<String> o`. When a value is present and longer than 3 characters, it returns `o.get().trim()`; otherwise it returns the empty string. The body tests `o.isPresent()` and the length of `o.get()` in an `if` statement. Rewrite it as a single expression without `isPresent` or `get`.

> [!SOLUTION] Show solution
>
> 1. The test on the length becomes a `filter`: `o.filter(s -> s.length() > 3)`. It keeps the string only when it is present and longer than 3 characters, which is exactly the condition of the `if`.
> 2. The work done on a present value becomes a `map`: `.map(String::trim)`. It runs only when the filter kept the value.
> 3. The `else` branch becomes the default: `.orElse("")`. The empty string is a constant, so `orElse` is right here and `orElseGet` is not needed.
> 4. Chained together, the expression is `o.filter(s -> s.length() > 3)` followed by `.map(String::trim)` and `.orElse("")`. The length is tested before trimming, as in the original, so `"  ab "` passes the filter and is returned as `"ab"`.

## Optional is a value-based class {#value-based}

The Javadoc calls `Optional` a *value-based* class. Its instances are immutable, they are equal when their contents are equal, and they have no identity that a program may rely on. Two optionals built from the same value are `equals`, but today they are two objects and `==` is false. A future Java with value objects (Project Valhalla) may make them the same object, so code that uses `==`, identity hash codes or `synchronized` on an optional is wrong in principle even when it happens to work. For the same reason, compare optionals with `equals` and never test for emptiness with `== Optional.empty()`; the Javadoc states that the empty instance is not guaranteed to be a singleton.

`Optional` is also deliberately not `Serializable`, because it was designed for return values and not for data that is stored. Writing one to an `ObjectOutputStream` throws `NotSerializableException`. Because the class is `final` and does not implement `Serializable`, no subclass could ever implement it, so the compiler rejects `a instanceof Serializable` for an `Optional<String> a` with "incompatible types". The same test compiles for a `List<String>`, because `List` is an interface and some class implementing it, such as `ArrayList`, is serializable. Since Java 16 (JEP 390), `javac` also warns about `synchronized` on an instance of a value-based class.

<details><summary>Identity, serialization and the synchronization warning, with the output</summary>

```java id="valuebased"
        Optional<String> a = Optional.of("tea");
        Optional<String> b = Optional.of("tea");
        System.out.println("equals: " + a.equals(b)
                + ", ==: " + (a == b));
        System.out.println("Serializable: "
                + Serializable.class.isAssignableFrom(Optional.class));
        try (var out = new ObjectOutputStream(
                new ByteArrayOutputStream())) {
            out.writeObject(a);
        } catch (IOException e) {
            System.out.println(e);
        }
```

The program also compiles a small class whose method runs `synchronized (o) { }` on an `Optional<String> o`, using the system Java compiler, and prints the compiler's diagnostic. The last line of the output is that `javac` warning; the code above does not print it.

```text id="valuebased-out" output-of="valuebased"
equals: true, ==: false
Serializable: false
java.io.NotSerializableException: java.util.Optional
WARNING: attempt to synchronize on an instance of a value-based class
```

```java id="serializable"
        return a instanceof Serializable;
```

```text id="serializable-err" output-of="serializableoptional"
SerializableOptional.java:11: error: incompatible types: Optional<String> cannot be converted to Serializable
        return a instanceof Serializable;
               ^
```

</details>

<Quiz id="q6" />

## Optional in API design {#api-design}

Where should `Optional` appear in the APIs you design? The JDK's own practice is a good guide, and it can be measured. A program can open the `jrt:` file system, load every public class of the exported packages of `java.base`, and ask each public method whether it returns an `Optional` and whether it takes one. On Java 25 the answer is that 83 public methods return an optional, among them `ProcessHandle.parent`, `ServiceLoader.findFirst`, `ModuleLayer.findModule`, `Runtime.Version.pre` and the `describeConstable` methods. Only 11 take one, all in the Class-File API (final in Java 24): ten static factories such as `InnerClassInfo.of` and one builder method, `CodeBuilder.exceptionCatch`. In each, the optional parameter mirrors an optional part of the class-file format. No public field anywhere has type `Optional`.

<details><summary>The scan and its output</summary>

```java id="jdk-scan"
    static Stream<Method> publicMethods(Class<?> c) {
        return Arrays.stream(c.getDeclaredMethods())
                .filter(m -> Modifier.isPublic(m.getModifiers()))
                .filter(m -> !m.isSynthetic() && !m.isBridge());
    }

    static boolean returnsOptional(Method m) {
        return m.getReturnType() == Optional.class;
    }

    static boolean takesOptional(Method m) {
        return Arrays.asList(m.getParameterTypes())
                .contains(Optional.class);
    }
```

```text id="jdk-out" output-of="jdkoptionals"
83 public methods return an Optional:
   23  java.lang
    9  java.lang.classfile
    9  java.lang.classfile.attribute
    1  java.lang.classfile.instruction
    1  java.lang.constant
    6  java.lang.foreign
    3  java.lang.invoke
   11  java.lang.module
    1  java.net
    2  java.security.interfaces
    1  java.security.spec
    8  java.util
    2  java.util.spi
    5  java.util.stream
    1  javax.net.ssl
11 public methods take an Optional:
    2  java.lang.classfile
    8  java.lang.classfile.attribute
    1  java.lang.classfile.instruction
```

</details>

The guidelines that follow from this practice and from the anti-patterns are these.

- Return `Optional` from methods whose result may be absent in normal operation: lookups, searches, and parsing that may find nothing. A method whose return type is `Optional` must never return `null`.
- Do not return `Optional` where absence is an error; throw an exception instead. Do not return it where an empty collection, stream or array can say "nothing".
- Do not use it for fields, parameters, collection elements or map values, and do not serialize it.
- Prefer `map`, `flatMap`, `filter`, `or` and the `orElse` family to `isPresent` and `get`, and prefer `orElseThrow()` to `get()`.
- In performance-critical code, remember that each present optional is an object. The JIT compiler often removes the allocation when the optional does not escape the method, as [performance of modern Java](/performance-of-modern-java) measures.

A record component that may be absent is a common special case. The accessor has the component's type, so a nullable `String` component has a `String` accessor, and an `Optional<String>` component makes the record unserializable. Three designs are reasonable. Many teams accept an `Optional` component in records that are never serialized. A second design keeps the component nullable and adds a method such as `nicknameIfAny()` that returns an optional. Often the best design is a sealed interface with one record per case, so that nothing optional is left.

<Quiz id="q7" />

## Maybe: Optional rebuilt as a sealed type {#maybe}

`Optional` is a final class with a nullable field, a design from Java 8, when the language had neither records nor sealed types. With them, "a value or nothing" can be written as what it is, a sum of two cases. Building it shows how small `Optional` really is, and where its design made choices that a new type might make differently. [Algebraic data types](/algebraic-data-types#generic) sketched the same sum as `Option`, with the cases `Some` and `None` and only `map` and `orElse`; here it is called `Maybe`, with the cases `Just` and `Nothing`, and it gets the rest of the API.

```java id="maybe-type"
/** A value that may be absent: Optional, rebuilt as a sum type. */
public sealed interface Maybe<T> {

    record Just<T>(T value) implements Maybe<T> {
        public Just {
            Objects.requireNonNull(value, "Just(null)");
        }
    }

    record Nothing<T>() implements Maybe<T> { }

    static <T> Maybe<T> just(T value) {
        return new Just<>(value);
    }

    static <T> Maybe<T> nothing() {
        return new Nothing<>();
    }

    static <T> Maybe<T> ofNullable(T value) {
        return value == null ? nothing() : just(value);
    }
```

`Just` refuses `null` in its compact constructor, so a `Maybe` never holds one. The three factories `just`, `nothing` and `ofNullable` mirror those of `Optional`. Every operation is a `switch` on `this`, and the compiler checks that both cases are handled. `map` wraps the function's result in `just`, `flatMap` returns it as it is, and the guard in `filter` keeps a `Just` that passes and turns every other `Just` into `Nothing`. The `filter` cases name their pattern variables `_`, an unnamed variable (Java 22), because they do not use them.

The extracting methods all follow from one method, `fold`, which takes one function for each case. `orElse(other)` is `fold(v -> v, () -> other)`, and `or`, `orElseGet`, `orElseThrow`, `stream` and `toOptional` are one-liners of the same kind. `Optional` has no `fold`, and it is the most useful method to add.

<details><summary>Full program: Maybe.java</summary>

```java id="maybe-full"
package vf.ch30;

import java.util.NoSuchElementException;
import java.util.Objects;
import java.util.Optional;
import java.util.function.Consumer;
import java.util.function.Function;
import java.util.function.Predicate;
import java.util.function.Supplier;
import java.util.stream.Stream;

/** A value that may be absent: Optional, rebuilt as a sum type. */
public sealed interface Maybe<T> {

    record Just<T>(T value) implements Maybe<T> {
        public Just {
            Objects.requireNonNull(value, "Just(null)");
        }
    }

    record Nothing<T>() implements Maybe<T> { }

    static <T> Maybe<T> just(T value) {
        return new Just<>(value);
    }

    static <T> Maybe<T> nothing() {
        return new Nothing<>();
    }

    static <T> Maybe<T> ofNullable(T value) {
        return value == null ? nothing() : just(value);
    }

    default <R> Maybe<R> map(Function<? super T, ? extends R> f) {
        return switch (this) {
            case Just<T>(var v) -> just(f.apply(v));
            case Nothing<T>() -> nothing();
        };
    }

    default <R> Maybe<R> flatMap(
            Function<? super T, ? extends Maybe<R>> f) {
        return switch (this) {
            case Just<T>(var v) -> Objects.requireNonNull(f.apply(v));
            case Nothing<T>() -> nothing();
        };
    }

    default Maybe<T> filter(Predicate<? super T> keep) {
        return switch (this) {
            case Just<T>(var v) when keep.test(v) -> this;
            case Just<T> _ -> nothing();
            case Nothing<T> _ -> this;
        };
    }

    default <R> R fold(Function<? super T, ? extends R> ifJust,
                       Supplier<? extends R> ifNothing) {
        return switch (this) {
            case Just<T>(var v) -> ifJust.apply(v);
            case Nothing<T>() -> ifNothing.get();
        };
    }

    default T orElse(T other) {
        return fold(v -> v, () -> other);
    }

    default T orElseGet(Supplier<? extends T> other) {
        return fold(v -> v, other);
    }

    default T orElseThrow() {
        return fold(v -> v, () -> {
            throw new NoSuchElementException("Nothing");
        });
    }

    default Maybe<T> or(Supplier<? extends Maybe<T>> other) {
        return fold(v -> this, other);
    }

    default boolean isPresent() {
        return this instanceof Just<T>;
    }

    default boolean isEmpty() {
        return !isPresent();
    }

    default void ifPresentOrElse(Consumer<? super T> action,
                                 Runnable otherwise) {
        switch (this) {
            case Just<T>(var v) -> action.accept(v);
            case Nothing<T>() -> otherwise.run();
        }
    }

    default Stream<T> stream() {
        return fold(Stream::of, Stream::empty);
    }

    default Optional<T> toOptional() {
        return fold(Optional::of, Optional::empty);
    }

    static <T> Maybe<T> from(Optional<T> optional) {
        return optional.map(Maybe::just).orElseGet(Maybe::nothing);
    }
}
```

</details>

Because `Maybe` is a sealed interface of records, callers can do something they cannot do with `Optional`: take it apart with a [record pattern](/record-and-unnamed-patterns). `Optional` has no deconstruction pattern, so a `switch` over one can only test its class. `describe` below switches with `case Just<String>(var id)` and `case Nothing<String>()`, with no `default`. Used side by side, the `Maybe` chain that looks up the manager of Cy's manager gives `Just[value=ada]`, and the matching `Optional` chain gives `Optional[ada]`.

The one deliberate difference is `null`. `Optional.map` turns a `null` result into empty. `Maybe.map` fails fast, because `Just` refuses `null`, and a function that may return `null` must say so with `flatMap` and `ofNullable`. With a map of floors that knows only Ada, `Optional.of("bob").map(floors::get)` is `Optional.empty`, while `Maybe.just("bob").map(floors::get)` throws a `NullPointerException` with the message `Just(null)`. The last line of the demo checks the round trip: converting an `Optional` to a `Maybe` and back gives an equal optional.

<details><summary>Pattern matching on Maybe, the side-by-side chains and the output</summary>

```java id="maybe-demo"
    static String describe(Maybe<String> boss) {
        return switch (boss) {
            case Just<String>(var id) -> "reports to " + id;
            case Nothing<String>() -> "reports to nobody";
        };
    }

        Maybe<String> m = manager("cy").flatMap(MaybeDemo::manager);
        Optional<String> o = Optional.ofNullable(MANAGERS.get("cy"))
                .flatMap(id -> Optional.ofNullable(MANAGERS.get(id)));
        System.out.println(m + " " + o);
        System.out.println(m.map(String::toUpperCase).orElse("-") + " "
                + o.map(String::toUpperCase).orElse("-"));
        System.out.println(describe(manager("bob")) + "; "
                + describe(manager("ada")));

        Map<String, Integer> floors = Map.of("ada", 3);
        System.out.println(Optional.of("bob").map(floors::get));
        try {
            System.out.println(Maybe.just("bob").map(floors::get));
        } catch (NullPointerException e) {
            System.out.println("Maybe.map: " + e.getMessage());
        }
        System.out.println(Maybe.just("bob")
                .flatMap(id -> Maybe.ofNullable(floors.get(id))));
        System.out.println(Maybe.from(o).toOptional().equals(o));
```

```text id="maybe-out" output-of="maybedemo"
Just[value=ada] Optional[ada]
ADA ADA
reports to ada; reports to nobody
Optional.empty
Maybe.map: Just(null)
Nothing[]
true
```

</details>

![Left, Optional: one final class with a private field value that may be null, and one shared EMPTY instance in the JDK's implementation, whose field is null. Right, Maybe: a sealed interface with two records below it, Just(T value) with value never null, and Nothing() with no components. Below, a comparison: pattern matching no for Optional and yes for Maybe; map with a null result gives empty for Optional and throws for Maybe; fold no and yes; known to the JDK everywhere and nowhere.](figures/optional-vs-maybe.svg)

*Figure 3. The same idea in two shapes. `Optional` hides its two cases behind a nullable field; `Maybe` names them as records, which is what makes pattern matching possible.*

The comparison ends in favour of `Optional`, because every library speaks it and none speaks `Maybe`. The exercise shows that `Optional` is a small sum type, and it makes the choices of its design visible. In the JDK's implementation the empty `Optional` is one shared instance (the Javadoc does not promise it), while `Maybe` makes a new `Nothing` each time, all of them equal. `Optional` is not serializable, while `Maybe` could be made so.

## Optional as a functor and a monad {#laws}

`map` and `flatMap` are more than conveniences. A type with a `map` that obeys two laws is called a *functor*, and a type with a `flatMap` that obeys three more is called a *monad*. The laws are what let you refactor a chain of calls without thinking about it.

The functor laws say that mapping the identity function changes nothing, and that mapping two functions one after the other gives the same result as mapping their composition:

$$
\begin{aligned}
o.\mathrm{map}(x \mapsto x) &= o,\\
o.\mathrm{map}(f).\mathrm{map}(g) &= o.\mathrm{map}(g \circ f).
\end{aligned}
$$

The monad laws say that `Optional.of` is a neutral wrapper on either side of `flatMap`, and that nested `flatMap` calls can be regrouped:

$$
\begin{aligned}
\mathrm{of}(x).\mathrm{flatMap}(h) &= h(x),\\
o.\mathrm{flatMap}(\mathrm{of}) &= o,
\end{aligned}
$$

$$
\begin{aligned}
&o.\mathrm{flatMap}(h).\mathrm{flatMap}(k)\\
&\quad = o.\mathrm{flatMap}(x \mapsto\\
&\qquad\quad h(x).\mathrm{flatMap}(k)).
\end{aligned}
$$

For example, with $o$ = `Optional.of("tea")`, $f$ = `String::length` and $g$ = `n -> n * 2`, both sides of the composition law give `Optional[6]`, because "tea" has 3 letters and $2 \times 3 = 6$. With a parser `parse` and a function `half` that halves even numbers, both groupings of `flatMap` turn `Optional.of("42")` into `Optional[21]`.

Property-based tests that try all five laws on many random values find that they hold for `Optional` and for `Maybe`, with one exception: functions that return `null`. Because `map` turns `null` into empty, a function that comes after a `null`-returning one is skipped, unless the two are composed first. Take `lost = s -> null` and `rescue = s -> s == null ? "found" : s`. Mapping them one after the other gives `Optional.empty`, because `rescue` never runs. Mapping their composition gives `Optional[found]`, because the composed function hands `null` to `rescue` directly.

![Two paths from Optional[tea]. Upper path: map(lost) gives Optional.empty, then map(rescue) is skipped, result Optional.empty. Lower path: map(lost.andThen(rescue)) runs lost, which returns null, and rescue, which turns null into found, result Optional[found]. The two results differ, so the composition law fails.](figures/composition-law.svg)

*Figure 4. The composition law fails only for a function that returns `null`. Mapping step by step stops at the `null`; mapping the composed function does not.*

<details><summary>The lawful cases, the broken law and the output</summary>

```java id="laws"
        Optional<String> tea = Optional.of("tea");
        Function<String, Integer> length = String::length;
        Function<Integer, Integer> twice = n -> n * 2;
        System.out.println(tea.map(length).map(twice) + " "
                + tea.map(length.andThen(twice)));

        Function<String, String> lost = s -> null;
        Function<String, String> rescue = s -> s == null ? "found" : s;
        System.out.println(tea.map(lost).map(rescue) + " "
                + tea.map(lost.andThen(rescue)));

        Function<String, Optional<Integer>> parse = s -> {
            try {
                return Optional.of(Integer.parseInt(s));
            } catch (NumberFormatException e) {
                return Optional.empty();
            }
        };
        Function<Integer, Optional<Integer>> half =
                n -> n % 2 == 0 ? Optional.of(n / 2) : Optional.empty();
        Optional<String> input = Optional.of("42");
        System.out.println(input.flatMap(parse).flatMap(half) + " "
                + input.flatMap(s -> parse.apply(s).flatMap(half)));
        System.out.println(Optional.of("42").flatMap(parse) + " "
                + parse.apply("42"));
```

```text id="laws-out" output-of="functorlaws"
Optional[6] Optional[6]
Optional.empty Optional[found]
Optional[21] Optional[21]
Optional[42] Optional[42]
```

</details>

This was a deliberate trade, made so that `map` could walk through `null`-returning getters. `Maybe` keeps the law by refusing such functions, and libraries such as Vavr keep it by allowing a present `null`. In practice, keep `null` out of the functions you pass to `map`, and the laws hold. [Monoids, functors and monads](/monoids-functors-monads) puts `Optional`, `Stream`, `CompletableFuture` and `Result` side by side under these laws, and [errors as values](/errors-as-values) builds a `Result` type that carries a reason for the failure where `Optional` carries only absence.

> [!DEEPER] Going deeper
> A counterexample to the composition law can be found automatically. A property-based test library such as jqwik can generate random functions, including functions that return `null`, and search for a pair `f`, `g` with `o.map(f).map(g)` different from `o.map(f.andThen(g))`. It finds one quickly: any `f` that returns `null` for the input, together with any `g` that returns something other than `null` for `null`. When the generated `f` never returns `null`, the search finds nothing. [Testing modern Java](/testing-functional-java) shows how to write such properties.
>
> `Maybe` can also make `Nothing` a single shared instance, as the JDK's `Optional` does internally, by returning one static `Nothing<Object>` from `nothing()` with an unchecked cast. The cast is safe because `Nothing` has no component of type `T`: there is no way to read a `T` out of it, so the same object can serve as a `Nothing<String>` and a `Nothing<Integer>`. `Collections.emptyList()` relies on the same argument.

<Quiz id="q8" />

## A last exercise: zip {#exercise}

Write `zip`, which takes an `Optional<A>`, an `Optional<B>` and a `BiFunction<A, B, C>`, and returns an `Optional<C>` that is present only when both inputs are. Use it with a parser that never throws to multiply the numbers in the texts "6" and "7", and then "6" and "seven".

> [!SOLUTION] Show solution
>
> 1. A present result needs both values, so the first optional must be unpacked and then the second. Unpacking the first with `flatMap` lets the inner step decide whether anything comes out at all.
> 2. Inside, `b.map(y -> f.apply(x, y))` gives a present optional exactly when `b` is present. If `a` is empty, the lambda never runs and the result is empty.
>
> ```java id="zip"
>     static <A, B, C> Optional<C> zip(Optional<A> a, Optional<B> b,
>             BiFunction<? super A, ? super B, ? extends C> f) {
>         return a.flatMap(x -> b.map(y -> f.apply(x, y)));
>     }
> ```
>
> 3. With `parseInt("6")` and `parseInt("7")` both present, the result is `Optional[42]`, since $6 \times 7 = 42$. With "seven", the parser returns empty, so `zip` returns `Optional.empty`.

The complete program below also contains the parser, and it sums the numbers in `List.of("1", "x", "3")` with `flatMap(Optional::stream)`, which drops the unreadable "x". It also shows `flatMap` failing on a function that returns `null`, `Objects.requireNonNullElse` replacing a one-line optional, and the comparison `Optional.empty() == Optional.empty()`, which prints `true` on today's JDK although the Javadoc does not promise it.

<details><summary>Full program: Recipes.java</summary>

```java title="Recipes.java"
import java.util.List;
import java.util.Objects;
import java.util.Optional;
import java.util.function.BiFunction;

public class Recipes {

    static Optional<Integer> parseInt(String text) {
        try {
            return Optional.of(Integer.parseInt(text.strip()));
        } catch (NumberFormatException e) {
            return Optional.empty();
        }
    }

    static <A, B, C> Optional<C> zip(Optional<A> a, Optional<B> b,
            BiFunction<? super A, ? super B, ? extends C> f) {
        return a.flatMap(x -> b.map(y -> f.apply(x, y)));
    }

    public static void main(String[] args) {
        System.out.println(zip(parseInt("6"), parseInt("7"), (x, y) -> x * y));
        System.out.println(zip(parseInt("6"), parseInt("seven"), (x, y) -> x * y));
        int sum = List.of("1", "x", "3").stream()
                .map(Recipes::parseInt)
                .flatMap(Optional::stream)
                .mapToInt(Integer::intValue)
                .sum();
        System.out.println("sum = " + sum);
        try {
            Optional.of("a").flatMap(s -> null);
        } catch (NullPointerException e) {
            System.out.println("flatMap returning null: NullPointerException");
        }
        String name = null;
        System.out.println(Objects.requireNonNullElse(name, "guest"));
        System.out.println(Optional.empty() == Optional.empty());
    }
}
```

```text id="recipes-out" output-of="recipes"
Optional[42]
Optional.empty
sum = 4
flatMap returning null: NullPointerException
guest
true
```

</details>

This chapter treated absence as a value without a reason. The [next chapter](/errors-as-values) keeps the same `map` and `flatMap` and replaces the empty case with an error that says what went wrong.
