---
title: "Refactoring Katas: From Legacy Java to Modern Java"
slug: "refactoring-katas"
date: "2026-12-14"
updated: "2026-12-14"
description: "Ten small refactorings that turn the most common shapes of legacy Java into modern Java, each pinned first by a characterization test. Some rewrites that look obviously right change behaviour; the tests catch some of these changes, and the chapter shows where they stay silent."
tags: [java, refactoring, characterization-test, property-based-testing, legacy-code, modern-java, katas]
series: "Java"
series_order: 81
teaches: [pin-then-move-refactoring, legacy-to-modern-katas]
mentions: [proving-refactorings-safe, property-based-testing, collectors-groupingby, map-merge-idioms, optional-map-flatmap-filter, sealed-interfaces-with-records, instanceof-pattern-matching, pattern-matching-switch, record-patterns, exhaustiveness-checking, case-null, visitor-vs-pattern-switch, compact-canonical-constructors, withers, validation-accumulating-errors, callbacks-and-futures, completablefuture-composition, virtual-thread-executor, scopedvalue-binding, scoped-value-rebinding, threadlocal-to-scopedvalue-migration, builtin-gatherers, strategy-as-function]
prerequisites: [property-based-testing, collectors-groupingby, optional-map-flatmap-filter, pattern-matching-switch, sealed-interfaces-with-records, validation-accumulating-errors, completablefuture-composition, virtual-threads, scopedvalue-binding, builtin-gatherers, strategy-as-function]
merged_from: []
---

A kata is a small exercise that you practise until the moves become automatic. This chapter collects ten of them: the refactorings you meet most often when a Java 8 code base meets the language of the earlier chapters. Loops become collectors, null checks become `Optional` chains, class hierarchies become sealed types or plain functions, and callbacks become straight-line code on virtual threads. Each kata has three parts: the legacy code as it is usually found, the refactoring as a few small named steps, and the modern result.

Every target of these katas has its own chapter, which each kata links. Here the ideas are recapped in a sentence or two, and the time goes into the moves themselves and into the places where a rewrite that looks obviously right changes what the program does.

**Prerequisites:** property-based tests with jqwik, from [Testing modern Java](/testing-functional-java#jqwik). Each kata names the chapter that teaches its target.

## Pin, then move {#method}

Refactoring means changing the structure of code without changing what it does, and "without changing what it does" needs evidence. Before the first edit, write a **characterization test**: a test that records what the legacy code does now, right or wrong, so that every later step can be checked against it. Michael Feathers named the idea in *Working Effectively with Legacy Code* (2004). The method has two halves:

- **Pin.** Keep the legacy method and write a test that compares it with the new one.
- **Move.** Change the new method in small, named steps, and run the test after every step.

Property-based testing makes pinning cheap. A property is a statement that must hold for every input; jqwik generates the inputs, and when one fails it shrinks it to a small counterexample before reporting it. [Stream anti-patterns](/stream-anti-patterns#proving) used such a property to show that one loop rewrite was safe. Here the same idea becomes the method for every kata. This is the property for the first kata, which totals the quantity shipped per product code. It works on two small records, `Line(sku, qty)` for one order line and `Order(shipped, lines)` for an order, and compares three methods of `SkuTotals` that the next section shows: `legacy`, an intermediate `step2` and the final `modern`:

```java id="sku-property"
    @Property
    void modernMatchesLegacy(
            @ForAll("orders") List<Order> orders) {
        var expected = SkuTotals.legacy(orders);
        assertThat(SkuTotals.step2(orders))
                .isEqualTo(expected);
        assertThat(SkuTotals.modern(orders))
                .isEqualTo(expected);
    }

    @Provide
    Arbitrary<List<Order>> orders() {
        Arbitrary<Line> line = Combinators.combine(
                Arbitraries.of("ant", "bee", "cat"),
                Arbitraries.integers().between(0, 50))
            .as(Line::new);
        Arbitrary<Order> order = Combinators.combine(
                Arbitraries.of(true, false),
                line.list().ofMaxSize(4))
            .as(Order::new);
        return order.list().ofMaxSize(6);
    }
```

`@Property` makes jqwik call the method with many generated inputs, and `@ForAll("orders")` takes them from the `@Provide` method of that name. The generator builds order lines from just three product codes, so keys collide often, and gives each line a quantity between 0 and 50. An order is shipped or not and has at most four lines, and a list has at most six orders, including the empty list. The property compares the legacy method with the final version and with an intermediate step.

The test has the same shape in every kata: *for all inputs, the modern result equals the legacy one*. The thought goes into the generator. It must produce the awkward cases, such as empty lists, nulls at every level, repeated keys, the shortest input and the inputs that make a call fail, because those are where rewrites go wrong. Where inputs cannot be generated, a table of examples does the same job. When the last step is done and the test still passes, delete the legacy method and keep a test of the new code in its place, as Figure 1 shows.

![A flow from top to bottom. The legacy method and the characterization test are pinned together at the start. Below it come three refactoring steps, each with a run of the test beside it that must pass before the next step. After the last step the legacy method is deleted and the test stays as a regression test of the modern code.](figures/pin-then-move.svg)

*Figure 1. Pin, then move: the legacy method stays until the last step, and the test runs after every step.*

<Quiz id="q1" />

## Nested loops to a collector {#loops}

The legacy method totals the quantity shipped per product code (SKU), sorted by code. It uses the records `Line` and `Order` from the property above. The method is correct, and the reader has to execute it in their head to find that out:

```java id="sku-legacy"
    static Map<String, Integer> legacy(
            List<Order> orders) {
        Map<String, Integer> totals =
                new TreeMap<>();
        for (Order o : orders) {
            if (!o.shipped()) {
                continue;
            }
            for (Line l : o.lines()) {
                Integer t =
                    totals.get(l.sku());
                totals.put(l.sku(),
                    t == null ? l.qty()
                        : t + l.qty());
            }
        }
        return totals;
    }
```

The refactoring takes three steps.

1. **Stream the outer loop.** The `continue` becomes `filter`, and the inner loop becomes `flatMap`, which turns each order into the stream of its lines.
2. **Replace get-then-put by `merge`.** `Map.merge(key, value, Integer::sum)` stores the value when the key is absent and adds it to the old value otherwise, as [the functional collections chapter](/functional-collections-api#map-methods) explains. This intermediate form still fills a map from `forEach`, a side effect that [Collectors in depth](/collectors-in-depth#mutability) warns against. That is acceptable in an intermediate step, because step 3 removes it.
3. **Let a collector own the map.** `groupingBy` with a `TreeMap::new` factory and a `summingInt` downstream ([grouping](/collectors-in-depth#grouping)) builds the totals and keeps the sorted order that the legacy code relied on.

```java id="sku-steps"
    static Map<String, Integer> step2(
            List<Order> orders) {
        Map<String, Integer> totals =
                new TreeMap<>();
        orders.stream()
            .filter(Order::shipped)
            .flatMap(o -> o.lines().stream())
            .forEach(l -> totals.merge(
                l.sku(), l.qty(),
                Integer::sum));
        return totals;
    }

    static Map<String, Integer> modern(
            List<Order> orders) {
        return orders.stream()
            .filter(Order::shipped)
            .flatMap(o -> o.lines()
                           .stream())
            .collect(groupingBy(
                Line::sku,
                TreeMap::new,
                summingInt(Line::qty)));
    }
```

Figure 2 follows three orders through the pipeline. The first is shipped with ant 3 and bee 2, the second is not shipped and has ant 5, and the third is shipped with ant 4 and cat 1. The filter drops the second order, `flatMap` produces four lines, and the collector adds the two ant lines to $3 + 4 = 7$. All three versions return `{ant=7, bee=2, cat=1}`.

![Three orders at the top: order A shipped with lines ant 3 and bee 2, order B not shipped with ant 5 (greyed out), order C shipped with ant 4 and cat 1. An arrow labelled filter, then flatMap leads down to four lines: ant 3, bee 2, ant 4, cat 1. A second arrow labelled groupingBy into a TreeMap, summingInt per code leads down to ant 7, bee 2, cat 1.](figures/sku-pipeline.svg)

*Figure 2. The modern pipeline on three orders. The unshipped order is filtered out and the two ant lines are summed.*

The property checks the intermediate step as well as the result. It would not notice one tempting simplification: dropping the `TreeMap::new` factory still passes `isEqualTo`, because `Map.equals` compares entries and a `HashMap` with the same entries equals the `TreeMap`. If callers depend on the iteration order, the test has to say so, for example by also comparing the lists of keys.

<Quiz id="q2" />

## A null-check pyramid to an Optional chain {#nulls}

Every level of the data may be missing, so every level gets an `if`. The modern version reads as the sentence you would say: take the customer's address's city, if it is not blank, cleaned up, or else `"UNKNOWN"`. Both versions are shown together:

```java id="city"
    static String legacy(Customer c) {
        if (c != null) {
            Address a = c.address();
            if (a != null) {
                String s = a.city();
                if (s != null
                    && !s.isBlank()) {
                    return s.strip()
                        .toUpperCase();
                }
            }
        }
        return "UNKNOWN";
    }

    static String modern(Customer c) {
        return Optional.ofNullable(c)
            .map(Customer::address)
            .map(Address::city)
            .filter(s -> !s.isBlank())
            .map(String::strip)
            .map(String::toUpperCase)
            .orElse("UNKNOWN");
    }
```

1. **Wrap the entry point** in `Optional.ofNullable`.
2. **Turn each getter and its check into `map`.** When the function passed to `map` returns `null`, the result is an empty `Optional`, so the null tests disappear ([Optional done right](/optional-done-right)).
3. **Turn the remaining condition into `filter`** and the final `return` into `orElse`.

The characterization property generates customers with `null` injected at each of the three levels (the customer, the address and the city) and cities made of letters, spaces and tabs, so that both the null branches and the blank branch run. The chain keeps the legacy order: `filter` tests the city before `strip`, as the legacy condition does. Here the order happens not to change the result, because `isBlank` and `strip` use the same definition of white space. With a test such as `isEmpty` it would: `" "` is not empty, but its stripped form is.

The chain is a local repair. The lasting fix is to stop storing `null`: make `address()` return an `Optional<Address>`, or model a missing address as one case of a sealed type. With an `Optional`-returning getter, the step for that level becomes `flatMap(Customer::address)`, since `map` would produce an `Optional` inside an `Optional`.

<Quiz id="q3" />

## An instanceof ladder to a pattern switch {#ladder}

A method that tests the type of its argument, casts, and falls through to an exception is a sealed type waiting to be declared. The legacy method and the final version:

```java id="area"
    static double legacy(Object s) {
        if (s instanceof Circle) {
            Circle c = (Circle) s;
            return Math.PI * c.r() * c.r();
        } else if (s instanceof Rect) {
            Rect r = (Rect) s;
            return r.w() * r.h();
        } else if (s instanceof Square) {
            Square q = (Square) s;
            return q.side() * q.side();
        }
        throw new IllegalArgumentException(
                "unknown shape: " + s);
    }

    static double modern(Shape s) {
        return switch (s) {
            case Circle(var r) -> Math.PI * r * r;
            case Rect(var w, var h) -> w * h;
            case Square(var a) -> a * a;
        };
    }
```

1. **Declare the closed set.** Introduce a sealed interface `Shape` that permits `Circle`, `Rect` and `Square`, and make the three classes records that implement it ([sealed types](/sealed-types#records), Java 17; records, Java 16).
2. **Use type patterns.** `s instanceof Circle c` tests and binds in one go (Java 16), which removes the casts. Nothing else changes.
3. **Switch over the sealed type** with record patterns (Java 21), and change the parameter from `Object` to `Shape`.

<details><summary>The sealed interface, and the method after step 2</summary>

```java id="area-types"
    public sealed interface Shape
            permits Circle, Rect, Square { }

    public record Circle(double r) implements Shape { }

    public record Rect(double w, double h) implements Shape { }

    public record Square(double side) implements Shape { }
```

```java id="area-step2"
    static double step2(Object s) {
        if (s instanceof Circle c) {
            return Math.PI * c.r() * c.r();
        } else if (s instanceof Rect r) {
            return r.w() * r.h();
        }
        else if (s instanceof Square q) {
            return q.side() * q.side();
        }
        throw new IllegalArgumentException(
                "unknown shape: " + s);
    }
```

</details>

The `throw` has disappeared without moving anywhere. The switch is exhaustive over a sealed type ([exhaustive switches](/sealed-types#exhaustive) and [exhaustiveness in pattern switches](/switch-and-pattern-matching#exhaustiveness)), so the compiler proves that the "unknown shape" case cannot occur, and it will point at this switch when someone adds a fourth shape. The property generates all three shapes and compares the three versions. Because each version computes the same expression in the same order, the `double` results are equal exactly, so the test needs no tolerance.

Two behaviours do change, and a careful refactoring says so. A caller that passes something other than a shape used to get an `IllegalArgumentException` at run time and now gets a compile error, which is the point of the kata. A caller that passes `null` used to get the same `IllegalArgumentException` and now gets a `NullPointerException`, because a pattern `switch` without a [`case null`](/switch-and-pattern-matching#case-null) label throws on a null selector. The generator never produces `null`, so the property is silent about this. If `null` can reach the method, add an example for it to the test, and decide whether the new exception is acceptable.

<Quiz id="q4" />

## A visitor hierarchy to a sealed switch {#visitor}

The Visitor pattern was Java's way of adding operations to a closed hierarchy without editing it. It costs an `accept` method in every class, a visitor interface with one method per class, and a class per operation. The legacy code here is an expression tree with three node classes, `Num`, `Add` and `Mul`, and two visitors, `Eval` and `Show`.

<details><summary>The legacy tree and its Eval visitor</summary>

```java id="legacy-expr"
public interface LegacyExpr {
    <R> R accept(Visitor<R> v);

    interface Visitor<R> {
        R num(Num n);
        R add(Add a);
        R mul(Mul m);
    }

    final class Num implements LegacyExpr {
        final int value;
        Num(int value) { this.value = value; }
        public <R> R accept(Visitor<R> v) {
            return v.num(this);
        }
    }

    final class Add implements LegacyExpr {
        final LegacyExpr left, right;
        Add(LegacyExpr l, LegacyExpr r) {
            left = l;
            right = r;
        }
        public <R> R accept(Visitor<R> v) {
            return v.add(this);
        }
    }
    // Mul is Add with another name.

    final class Eval implements Visitor<Integer> {
        public Integer num(Num n) {
            return n.value;
        }
        public Integer add(Add a) {
            return a.left.accept(this)
                 + a.right.accept(this);
        }
        public Integer mul(Mul m) {
            return m.left.accept(this)
                 * m.right.accept(this);
        }
    }
```

</details>

With sealed records the tree is plain data, and each visitor becomes one function with one case per record, as [algebraic data types](/algebraic-data-types) explains. `Expr.eval` and `Expr.show` replace the two visitor classes:

<details><summary>The sealed tree, with eval and show as functions</summary>

```java id="expr-modern"
public sealed interface Expr {
    record Num(int value) implements Expr { }
    record Add(Expr left, Expr right) implements Expr { }
    record Mul(Expr left, Expr right) implements Expr { }

    static int eval(Expr e) {
        return switch (e) {
            case Num(var v) -> v;
            case Add(var l, var r) -> eval(l) + eval(r);
            case Mul(var l, var r) -> eval(l) * eval(r);
        };
    }

    static String show(Expr e) {
        return switch (e) {
            case Num(var v) -> Integer.toString(v);
            case Add(var l, var r) ->
                    "(" + show(l) + " + " + show(r) + ")";
            case Mul(var l, var r) ->
                    show(l) + " * " + show(r);
        };
    }
}
```

</details>

1. **Seal the hierarchy and make the nodes records,** keeping `accept` for now so that old visitors still compile.
2. **Rewrite one visitor at a time as a switch,** and let the old visitor class delegate to it, so that callers can move gradually.
3. **Delete `accept` and the visitor interface** when no caller is left. The compiler lists any caller you missed.

The property generates random trees up to depth four, converts each one to the legacy classes, and checks that `eval` and `show` agree with the `Eval` and `Show` visitors. That includes the `int` overflow of large products, which both versions share. The trade-off of the pattern survives the refactoring: adding an operation is still cheap (one new function), and adding a node type still makes the compiler reject every operation that does not handle it, which the visitor interface used to enforce.

## A JavaBean to a record with invariants {#beans}

A JavaBean has a no-argument constructor and a setter for every field, so its rules cannot live in it. They live in a service, which every caller must remember to call, and a setter call one line after the check can break them again. Here the bean is a hotel booking with a guest and two dates, and the service method computes the number of nights after three checks.

<details><summary>The bean, and the checks in the service</summary>

```java id="booking-bean"
public class BookingBean {
    private String guest;
    private LocalDate from;
    private LocalDate to;

    public String getGuest() { return guest; }
    public void setGuest(String g) { guest = g; }
    public LocalDate getFrom() { return from; }
    public void setFrom(LocalDate f) { from = f; }
    public LocalDate getTo() { return to; }
    public void setTo(LocalDate t) { to = t; }

    /** In BookingService, far from the bean. */
    public static long nights(BookingBean b) {
        if (b.getGuest() == null || b.getGuest().isBlank()) {
            throw new IllegalArgumentException("guest required");
        }
        if (b.getFrom() == null || b.getTo() == null) {
            throw new IllegalArgumentException("dates required");
        }
        if (!b.getTo().isAfter(b.getFrom())) {
            throw new IllegalArgumentException("empty stay");
        }
        return ChronoUnit.DAYS.between(b.getFrom(), b.getTo());
    }
}
```

</details>

A record with a compact constructor ([records](/java-records#compact)) makes the rules part of the type. An invalid `Booking` cannot be constructed, so `nights()` needs no checks, and every method that receives a `Booking` can trust it.

<details><summary>The record that cannot hold an invalid stay</summary>

```java id="booking-record"
public record Booking(String guest, LocalDate from, LocalDate to) {
    public Booking {
        if (guest == null || guest.isBlank()) {
            throw new IllegalArgumentException("guest required");
        }
        if (from == null || to == null) {
            throw new IllegalArgumentException("dates required");
        }
        if (!to.isAfter(from)) {
            throw new IllegalArgumentException("empty stay");
        }
        guest = guest.strip();
    }

    public long nights() {
        return ChronoUnit.DAYS.between(from, to);
    }

    public Booking withTo(LocalDate newTo) {
        return new Booking(guest, from, newTo);
    }
}
```

</details>

1. **Make the fields final** and set them in one constructor. Each group of setter calls becomes a constructor call.
2. **Move the checks from the service into the constructor,** in the same order and with the same messages.
3. **Turn the class into a record,** and replace the setters that callers still need with withers ([immutable updates](/immutable-updates#withers)). `withTo` builds a new `Booking`, so the checks run again for the changed date.

The characterization property runs both versions on generated guests (including blank and padded names and `null`) and dates (including `null` and equal dates), and compares the outcome as a string such as `"ok 3"` or `"error empty stay"`. A second property checks the new guarantee: every `Booking` that exists has at least one night.

The record also strips the guest's name, which the bean never did. The outcome string contains only the number of nights, so the property cannot see that `guest()` now returns `"Ada"` where `getGuest()` returned `" Ada "`. When you choose what a characterization test compares, include everything a caller can observe, or write down what you chose to leave out.

## Exception-driven validation to Validation {#validation}

The legacy sign-up check throws at the first problem, so a user who made three mistakes learns about them one submission at a time. It checks that the name is not blank, that the email contains an `@`, and that the age is a number of at least 18.

<details><summary>The legacy check, which throws</summary>

```java id="signup-legacy"
    static User legacy(Form f) {
        if (f.name() == null || f.name().isBlank()) {
            throw new IllegalArgumentException("name is required");
        }
        if (f.email() == null || !f.email().contains("@")) {
            throw new IllegalArgumentException("email needs an @");
        }
        int age;
        try {
            age = Integer.parseInt(f.age());
        } catch (NumberFormatException e) {
            throw new IllegalArgumentException("age is not a number");
        }
        if (age < 18) {
            throw new IllegalArgumentException("must be 18 or over");
        }
        return new User(f.name().strip(), f.email(), age);
    }
```

</details>

The `Validation` type of [Errors as values](/errors-as-values#validation) holds either a valid value or a non-empty list of errors. With it, each field gets its own check, and `map3` runs all three and keeps every error. A small helper, `number`, parses the text and returns `Validation.invalid` with the message `"age is not a number"` when the text is not an integer:

```java id="signup-checks"
    static Validation<String, String> name(String s) {
        return s == null || s.isBlank()
                ? Validation.invalid("name is required")
                : Validation.valid(s.strip());
    }

    static Validation<String, String> email(String s) {
        return s == null || !s.contains("@")
                ? Validation.invalid("email needs an @")
                : Validation.valid(s);
    }

    static Validation<String, Integer> age(String s) {
        return number(s).flatMap(n -> n < 18      // dependent
                ? Validation.invalid("must be 18 or over")
                : Validation.valid(n));
    }

    static Validation<String, User> modern(Form f) {
        return Validation.map3(                   // independent
                name(f.name()), email(f.email()), age(f.age()),
                User::new);
    }
```

1. **Extract one method per field** that returns a `Validation` instead of throwing.
2. **Chain dependent checks with `flatMap`.** The age is compared with 18 only if it is a number, so a form with age `"x"` reports that it is not a number and nothing more about the age.
3. **Combine independent checks with `map3`,** which accumulates the errors of all three.

For a form with a blank name, the email `ada.example.org` and the age 17, the legacy check reports only `name is required`. The modern check reports all three problems: the name, the missing `@` and the age under 18.

<details><summary>The demo and its output</summary>

```java id="signup-use"
        var form = new Form(" ", "ada.example.org", "17");
        try {
            Signup.legacy(form);
        } catch (IllegalArgumentException e) {
            System.out.println("legacy: " + e.getMessage());
        }
        System.out.println("modern: " + Signup.modern(form).errors());
```

```text id="signup-out" output-of="signupdemo"
legacy: name is required
modern: [name is required, email needs an @, must be 18 or over]
```

</details>

This kata changes behaviour on purpose, so the characterization test must say exactly what is preserved. A valid form gives the same user, and for an invalid form the *first* error equals the legacy exception's message. A second property checks that the number of errors equals the number of field checks that fail.

<details><summary>The property that pins the first error</summary>

```java id="signup-property"
    @Property
    void firstErrorIsTheLegacyMessage(@ForAll("forms") Form f) {
        String legacy;
        try {
            legacy = "ok " + Signup.legacy(f);
        } catch (IllegalArgumentException e) {
            legacy = e.getMessage();
        }
        String modern = Signup.modern(f).fold(
                (User u) -> "ok " + u,
                errors -> errors.getFirst());
        assertThat(modern).isEqualTo(legacy);
    }
```

</details>

<Quiz id="q5" />

## Callbacks to CompletableFuture to virtual threads {#callbacks}

Asynchronous APIs from before Java 8 push results into callbacks. A callback interface with two methods, `onSuccess` and `onFailure`, is not a functional interface, so every call needs an anonymous class. Three calls, each made inside the previous one's success callback, nest three deep, although only the first is a real dependency, and each level repeats the error handling. The example finds a user by id, then that user's orders and discount, and formats a summary.

<details><summary>The callback interface and the legacy pyramid</summary>

```java id="callback-api"
    /** The legacy API: nothing is returned, results are pushed. */
    public interface Callback<T> {
        void onSuccess(T value);
        void onFailure(Exception e);
    }
```

```java id="summary-legacy"
    static void legacy(CallbackClient client, int id,
                       Callback<String> done) {
        client.findUser(id, new Callback<>() {
            public void onSuccess(String user) {
                client.findOrders(user, new Callback<>() {
                    public void onSuccess(List<Integer> orders) {
                        client.findDiscount(user, new Callback<>() {
                            public void onSuccess(Integer pct) {
                                done.onSuccess(
                                        format(user, orders, pct));
                            }
                            public void onFailure(Exception e) {
                                done.onFailure(e);
                            }
                        });
                    }
                    public void onFailure(Exception e) {
                        done.onFailure(e);
                    }
                });
            }
            public void onFailure(Exception e) {
                done.onFailure(e);
            }
        });
    }
```

</details>

This kata has two destinations, reached one after the other.

1. **Adapt the callback API once.** One generic method, `adapt`, turns any callback call into a `CompletableFuture` that completes normally on success and exceptionally on failure.
2. **Flatten the pyramid.** `thenCompose` sequences the dependent call, and `thenCombine` runs the two independent calls together ([chaining](/completablefuture-async-pipelines#compose) and [combining](/completablefuture-async-pipelines#combine)). Errors travel down the pipeline, with no handler per level.
3. **Block, on a virtual thread.** The callbacks existed to avoid blocking a scarce platform thread. A [virtual thread](/java-virtual-threads#direct) (Java 21) is cheap to block, so the code can call the service directly. It reads from top to bottom, and exceptions and the debugger work as usual.

```java id="summary-future"
    static CompletableFuture<String> future(CallbackClient client,
                                            int id) {
        return adapt((Callback<String> cb) -> client.findUser(id, cb))
            .thenCompose(user ->
                adapt((Callback<List<Integer>> cb) ->
                        client.findOrders(user, cb))
                .thenCombine(
                    adapt((Callback<Integer> cb) ->
                            client.findDiscount(user, cb)),
                    (orders, pct) -> format(user, orders, pct)));
    }
```

<details><summary>The adapter, and the blocking version of step 3</summary>

```java id="summary-adapt"
    static <T> CompletableFuture<T> adapt(
            Consumer<Callback<T>> call) {
        var future = new CompletableFuture<T>();
        call.accept(new Callback<>() {
            public void onSuccess(T value) {
                future.complete(value);
            }
            public void onFailure(Exception e) {
                future.completeExceptionally(e);
            }
        });
        return future;
    }
```

```java id="summary-blocking"
    static String blocking(int id) {
        String user = Services.user(id);
        List<Integer> orders = Services.orders(user);
        int pct = Services.discountPercent(user);
        return format(user, orders, pct);
    }
```

</details>

After step 3, concurrency lives in one place, the caller. It submits one task per customer to a virtual-thread-per-task executor and reads the results in submission order, so the output is deterministic. For the ids 1, 2, 7 and 12 it prints three summaries and `failed: no user 7`, because the fake user service has no user for an id that is divisible by 7 or not positive.

<details><summary>The caller and its output</summary>

```java id="summary-run"
    static List<String> summaries(List<Integer> ids)
            throws InterruptedException {
        try (var executor =
                 Executors.newVirtualThreadPerTaskExecutor()) {
            List<Future<String>> futures = ids.stream()
                .map(id -> executor.submit(
                        () -> Summary.blocking(id)))
                .toList();
            return futures.stream()            // submission order
                .map(SummaryDemo::outcome)
                .toList();
        }
    }

    static String outcome(Future<String> f) {
        try {
            return f.get();
        } catch (ExecutionException e) {
            return "failed: " + e.getCause().getMessage();
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            return "interrupted";
        }
    }
```

```text id="summary-out" output-of="summarydemo"
user1 owes 67
user2 owes 63
failed: no user 7
user12 owes 16
```

</details>

The characterization test must be as deterministic as the demo. It waits for each legacy callback with a `CountDownLatch`, never with `sleep`, and compares the three styles for every id from -2 to 60, which is 63 ids, including the ones that fail. Step 2 also changed something: it fetches the orders and the discount concurrently where the legacy code fetched them one after the other. That is safe here only because the two calls are independent reads. Neither needs the other's result, and neither has a side effect that the other could observe. A pair such as "reserve the stock" and "charge the card" would change behaviour if it ran concurrently.

<Quiz id="q6" />

## ThreadLocal context to ScopedValue {#context}

The current user is passed to deep code through a `ThreadLocal`. The code is disciplined: every `set` is paired with a restore in a `finally`, including a temporary switch to the `"system"` user while a cache is written.

<details><summary>The legacy audit with a ThreadLocal</summary>

```java id="audit-legacy"
public final class LegacyAudit {
    static final ThreadLocal<String> USER = new ThreadLocal<>();

    static String handle(String user, String path) {
        USER.set(user);
        try {
            return render(path);
        } finally {
            USER.remove();
        }
    }

    static String render(String path) {
        String seen = audit("GET " + path);
        String previous = USER.get();
        USER.set("system");                 // run as system
        try {
            return seen + "; " + audit("cache " + path);
        } finally {
            USER.set(previous);
        }
    }

    private LegacyAudit() { }

    static String audit(String action) {
        String user = USER.get();
        return (user == null ? "anonymous" : user)
                + " " + action;
    }
}
```

</details>

That discipline is exactly what a [`ScopedValue`](/scoped-values#binding), final in Java 25, turns into structure. A binding lasts for one call and ends with it, and [rebinding](/scoped-values#rebinding) is a nested `where`:

<details><summary>The modern audit with a ScopedValue</summary>

```java id="audit-modern"
    static final ScopedValue<String> USER =
            ScopedValue.newInstance();

    static String handle(String user, String path) {
        if (user == null) {                  // legacy: anonymous
            return render(path);
        }
        return ScopedValue.where(USER, user)
                .call(() -> render(path));
    }

    static String render(String path) {
        String seen = audit("GET " + path);
        return ScopedValue.where(USER, "system")   // rebind
                .call(() -> seen + "; " + audit("cache " + path));
    }

    static String audit(String action) {
        return USER.orElse("anonymous") + " " + action;
    }
```

</details>

1. **Audit the thread-local.** Every `set` must be undone in a `finally` of the same method. A `set` without one, such as a per-thread cache or context set in one filter and removed in another, cannot become a scoped value until it is restructured ([migrating from ThreadLocal](/scoped-values#migration)).
2. **Replace the declaration and the reads.** `USER.get()` followed by a null check becomes `USER.orElse("anonymous")`.
3. **Replace each set-try-finally with `where(...).call(...)`,** the outer one and the nested rebinding alike.

The first draft of step 3 was the one-liner `ScopedValue.where(USER, user).call(...)`, and the property found its bug at once. The legacy code treated a `null` user as anonymous, because `ThreadLocal.get` cannot tell "set to `null`" from "not set". `ScopedValue.where` accepts `null`, and `orElse` then returns the bound `null`. For a request without a user to the path `/`, the legacy code produces `anonymous GET /; system cache /` and the draft produces `null GET /; system cache /`.

<details><summary>The draft, and the example that pins the difference</summary>

```java id="audit-draft"
    static String draft(String user, String path) {
        return ScopedValue.where(USER, user)
                .call(() -> render(path));
    }
```

```java id="audit-test"
    @Example
    void draftDiffersOnlyForANullUser() {
        assertThat(LegacyAudit.handle(null, "/"))
                .isEqualTo("anonymous GET /; system cache /");
        assertThat(Audit.draft(null, "/"))
                .isEqualTo("null GET /; system cache /");
    }
```

</details>

The modern `handle` therefore leaves the value unbound for a `null` user. The property also checks that nothing is left bound after a request, which is the leak a forgotten `remove` causes when a thread-local lives on a pooled thread.

> [!DEEPER] Going deeper
> A servlet filter that calls `USER.set(user)` before passing the request on, with a second filter that calls `USER.remove()` afterwards, cannot be translated line by line. A scoped value has no "set now, undo later": the binding exists only while one call runs. The restructuring is to find that call. In a filter chain it is the call that passes the request on, so one filter wraps `chain.doFilter(request, response)` in `ScopedValue.where(USER, user).call(...)`, and the second filter disappears. It has to be `call`: its operation may throw the checked exceptions that `doFilter` declares, and the `Runnable` that `run` takes may not. Code that needs the value after the call returns, such as a cache that should survive between requests, was never context. It belongs in an object that is passed or injected, or in a `ThreadLocal` that stays.

<Quiz id="q7" />

## Window and accumulator loops to gatherers {#windows}

Two loops run over sensor readings. One computes the sum of every three consecutive readings, and the other computes the running total. Both carry state from one element to the next, which is what [gatherers](/stream-gatherers#builtins), final in Java 24, were added for. The window loop and its modern form:

```java id="readings"
    static List<Integer> sums3(
            List<Integer> xs) {
        List<Integer> out =
                new ArrayList<>();
        for (int i = 0;
             i + 3 <= xs.size(); i++) {
            int sum = 0;
            for (int j = i; j < i + 3;
                 j++) {
                sum += xs.get(j);
            }
            out.add(sum);
        }
        return out;
    }

    static List<Integer> sums3Modern(
            List<Integer> xs) {
        return xs.stream()
            .gather(Gatherers
                .windowSliding(3))
            .filter(w -> w.size() == 3)
            .map(Readings::sum)
            .toList();
    }
```

<details><summary>The running total, as a loop and with scan</summary>

```java id="totals"
    static List<Integer> totals(
            List<Integer> xs) {
        List<Integer> out =
                new ArrayList<>();
        int total = 0;
        for (int x : xs) {
            total += x;
            out.add(total);
        }
        return out;
    }

    static List<Integer> totalsModern(
            List<Integer> xs) {
        return xs.stream()
            .gather(Gatherers.scan(
                () -> 0, Integer::sum))
            .toList();
    }
```

</details>

1. **Name the shape of each loop.** A window that slides one element at a time is `Gatherers.windowSliding`, and a running accumulation is `Gatherers.scan`.
2. **Replace the loop** with the gatherer, and the inner summing loop with a function on the window.
3. **Match the edge cases,** which is where this kata bites.

For the readings 4, 1, 3 and 2 there are two windows of three, which sum to $4 + 1 + 3 = 8$ and $1 + 3 + 2 = 6$, and the running totals are 4, 5, 8 and 10 (Figure 3).

![Top: the four readings 4, 1, 3, 2 with two brackets for the sliding windows; the first window 4, 1, 3 sums to 8 and the second window 1, 3, 2 sums to 6. Middle: the running totals 4, 5, 8, 10 under the readings. Bottom: a single reading 5; the index loop produces no sums, windowSliding(3) produces one short window holding 5 alone, which sums to 5, and the filter on window size removes it.](figures/windows.svg)

*Figure 3. Sliding windows and running totals for four readings, and the short window that a single reading produces.*

The first draft had no `filter`, and jqwik rejected it, shrinking the counterexample to a single reading, the list `[0]`:

<details><summary>The draft, and the shrunk counterexample as an example test</summary>

```java id="readings-draft"
    static List<Integer> sums3Draft(
            List<Integer> xs) {
        return xs.stream()
            .gather(Gatherers
                .windowSliding(3))
            .map(Readings::sum)
            .toList();
    }
```

```java id="readings-shrunk"
    /** What jqwik reported for the draft, after shrinking. */
    @Example
    void draftKeepsAShortWindow() {
        List<Integer> xs = List.of(0);
        assertThat(Readings.sums3(xs)).isEmpty();
        assertThat(Readings.sums3Draft(xs)).containsExactly(0);
    }
```

</details>

The index loop produces no sums when there are fewer than three readings. `windowSliding(3)` produces one short window instead: its contract is that a non-empty stream shorter than the window still yields one window with all its elements. An empty stream yields no window at all, so only lists of one or two readings show the difference. Neither behaviour is wrong, but they differ. Example tests with readings of realistic length would have passed; the generator's preference for small lists is what found the difference. The `filter(w -> w.size() == 3)` restores the legacy behaviour. The running total needs no repair, because `scan` emits the new state after each element, exactly as the loop appends `total`, and emits nothing for an empty list.

<Quiz id="q8" />

## A strategy hierarchy to a map of functions {#strategy}

The legacy pricing code is an abstract class `Discount` with one abstract method, `apply(long cents)`, a subclass per rule, and a factory `forCode` that switches on a code. `NONE` leaves the price alone, `TEN` takes off a tenth, and `BULK` takes 1,000 cents off a price of 10,000 cents or more.

<details><summary>The legacy class hierarchy and its factory</summary>

```java id="discount-legacy"
abstract class Discount {
    abstract long apply(long cents);

    static Discount forCode(String code) {
        switch (code) {
            case "NONE": return new NoDiscount();
            case "TEN":  return new TenPercent();
            case "BULK": return new Bulk();
            default: throw new IllegalArgumentException(
                    "unknown code " + code);
        }
    }
}

class NoDiscount extends Discount {
    long apply(long cents) { return cents; }
}

class TenPercent extends Discount {
    long apply(long cents) { return cents - cents / 10; }
}

class Bulk extends Discount {
    long apply(long cents) {
        return cents >= 10_000 ? cents - 1_000 : cents;
    }
}
```

</details>

Each subclass is a function in disguise ([strategy as a function](/functional-design-patterns#strategy)), and the factory is a lookup table:

<details><summary>The map from code to function</summary>

```java id="discount-modern"
final class Discounts {
    static final Map<String, LongUnaryOperator> BY_CODE = Map.of(
            "NONE", cents -> cents,
            "TEN",  cents -> cents - cents / 10,
            "BULK", cents -> cents >= 10_000 ? cents - 1_000 : cents);

    static LongUnaryOperator forCode(String code) {
        return Optional.ofNullable(BY_CODE.get(code))
                .orElseThrow(() -> new IllegalArgumentException(
                        "unknown code " + code));
    }

    private Discounts() { }
}
```

</details>

1. **Check that the strategies are functions:** one method, no fields, no state. If they carry configuration, a lambda can capture it. If they have several methods, keep the classes or use a record of functions.
2. **Replace each subclass by a lambda** of the matching functional interface, here `LongUnaryOperator`.
3. **Replace the factory switch by a map lookup,** keeping the exception for unknown codes.

The property compares the price, or the class of the exception, for every code and amount, including an unknown code, a code in the wrong case such as `"ten"`, and `null`. The last case deserves a closer look. The legacy `switch` on a `null` string throws `NullPointerException`, and so does `get(null)` on a map made by `Map.of` (Java 9) in the JDK's implementation, although the `Map` interface lists that exception as optional, so the two agree, but by coincidence. A `HashMap` would have returned `null` from `get(null)`, and `forCode` would have turned that into an `IllegalArgumentException` with the message `unknown code null`. The test turns the coincidence into a documented fact.

> [!DEEPER] Going deeper
> An `enum` whose constants each carry a `LongUnaryOperator` is the other common target of this kata, with `Discount.valueOf(code)` as the factory. It also matches the legacy code on the edge cases, for its own reasons: `valueOf(null)` throws `NullPointerException`, and an unknown or wrongly cased name such as `"ten"` throws `IllegalArgumentException`, though with the message "No enum constant" followed by the class and the name. An enum suits a closed set of codes known at compile time, and it gives `switch` exhaustiveness and `EnumMap` for free. A map suits codes that are loaded from configuration or registered at run time.

## The ten katas at a glance {#glance}

- **Nested loops, get-then-put:** `flatMap` and `groupingBy`; keep the map type if order matters ([Collectors in depth](/collectors-in-depth)).
- **A null-check pyramid:** an `Optional` chain; better, no nulls in the model ([Optional done right](/optional-done-right)).
- **An `instanceof` ladder:** a sealed type and a pattern `switch`; the `throw` disappears, and `null` now throws `NullPointerException` ([Switch and pattern matching](/switch-and-pattern-matching)).
- **A visitor:** sealed records and one function per visitor ([Algebraic data types](/algebraic-data-types)).
- **A JavaBean and checks in a service:** a record with a compact constructor; compare everything callers can see ([Records](/java-records)).
- **Throwing at the first error:** `Validation`; pin the first error ([Errors as values](/errors-as-values)).
- **Nested callbacks:** `thenCompose`, then blocking code on virtual threads ([CompletableFuture](/completablefuture-async-pipelines) and [virtual threads](/java-virtual-threads)).
- **`ThreadLocal` set and remove:** `ScopedValue.where`; beware `null` ([Scoped values](/scoped-values)).
- **Index-window loops:** `windowSliding` and `scan`; beware short input ([Gatherers](/stream-gatherers)).
- **Strategy subclasses:** a map of lambdas; `null` agrees by coincidence ([Functional design patterns](/functional-design-patterns)).

Three of the ten rewrites that looked obviously right hid a surprise on an edge input. The properties caught two of them, the `null` binding and the short window. For the third, a lookup that agrees on `null` only by coincidence, the property now pins the agreement. Two other behaviour changes, the `NullPointerException` of the pattern switch and the stripped guest name, slipped past their properties, because the generator or the comparison left them out.

## Two katas to practise {#practice}

**The most expensive order per customer.** A legacy loop keeps a `HashMap` from customer to order. For each order it looks up the customer's current best and replaces it when the new order's amount is strictly larger. Refactor the loop into a single collector, and write the characterization property. One collector gives you `Optional` values that you then have to unwrap, and another does not. Which is which?

> [!SOLUTION] Show solution
> 1. Name the comparator once: `byAmount` compares orders by their amount.
> 2. `groupingBy` by customer, with `maxBy(byAmount)` as the downstream, returns a map from customer to `Optional<Order>`. The `Optional`s are never empty, because `groupingBy` creates a group only when an element arrives, but the type does not know that. Wrapping `maxBy` in `collectingAndThen` with `Optional::get` unwraps them.
> 3. `toMap` by customer, with the order itself as the value and `BinaryOperator.maxBy(byAmount)` as the merge function, returns a map from customer to `Order` directly. When two orders of a customer collide, the merge function keeps the larger.
> 4. Ties decide whether the rewrite is faithful. The legacy loop replaces only on a strictly larger amount, so it keeps the first of two equal orders. In the JDK's implementation, `BinaryOperator.maxBy` returns its first argument when the comparator says the two are equal, and `Collectors.maxBy` reduces with it, so both collectors keep the first order on a sequential stream. The documentation does not promise this, which is one more reason for the property to pin it. A legacy loop written with `>=` keeps the last one instead, and neither collector matches it.
> 5. The property must therefore generate customers with several orders and repeated amounts, and compare whole orders, since comparing only the amounts would hide a tie resolved the other way.

**Batches of four.** A legacy loop splits sensor readings into batches of four, and the last batch may be shorter. It walks the list with an index that advances by four and copies each sublist from the index to four places further on, or to the end of the list if that comes first. Rewrite it with a gatherer, decide what the characterization property must generate, and answer the question this chapter keeps asking: does this kata have the short-window surprise of the window loops?

> [!SOLUTION] Show solution
> 1. The shape is a fixed window: consecutive, non-overlapping groups. The gatherer is `Gatherers.windowFixed(4)`, so the modern method streams the readings, gathers them with it and collects the windows with `toList()`.
> 2. The contract of `windowFixed` is that the last window may hold fewer elements than the window size, and that an empty stream yields no window. For ten readings both versions give batches of sizes 4, 4 and 2, since $10 = 4 + 4 + 2$.
> 3. For fewer than four readings, say three, the loop runs once and copies one batch of three, and `windowFixed(4)` yields one window of three. For an empty list, the loop does not run and the gatherer yields nothing. So the two agree everywhere, and no `filter` is needed: the short-window surprise belonged to sliding windows, where the loop's condition demanded full windows.
> 4. The generator should still produce the lists that would expose a difference: the empty list, lengths one to three, an exact multiple of four and one more than a multiple. A property with lists of at most a dozen readings covers all of them.
