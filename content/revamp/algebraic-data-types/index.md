---
title: "Algebraic Data Types in Java"
slug: "algebraic-data-types"
date: "2026-12-14"
updated: "2026-12-14"
description: "Records are products, sealed interfaces are sums, and counting the values of a type shows which states a model should not allow. This chapter builds three models (shapes, a JSON value, an order lifecycle), compares functions with methods and the Visitor pattern with switch, and ends with recursive and generic types and the algebra behind them."
tags: [java, algebraic-data-types, records, sealed-types, pattern-matching, data-oriented-programming, expression-problem, visitor-pattern, state-machines, persistent-data-structures]
series: "Java"
series_order: 53
teaches: [product-and-sum-types, data-oriented-programming, illegal-states-unrepresentable, json-value-adt, state-machine-adt, expression-problem, visitor-vs-pattern-switch, recursive-adts, generic-adts, algebra-of-types]
mentions: [records, sealed-classes, sum-types, tagged-unions, unions, exhaustiveness-checking, sealed-interfaces-with-records, inferred-permits, record-patterns, unnamed-variables-and-patterns, guarded-patterns, compact-canonical-constructors, nan-infinity, copyof-methods, structural-recursion, folds, persistent-data-structures, optional, either-type, result-type, type-erasure, visitor-as-pattern-switch, enum-types]
prerequisites: [records, sealed-classes, pattern-matching-switch, record-patterns]
merged_from: []
---

[Records](/java-records) let Java say that a value is made of this *and* that. [Sealed interfaces](/sealed-types) let it say that a value is this *or* that, from a closed list. [Pattern matching](/switch-and-pattern-matching) takes both apart again, and the compiler checks that no case is forgotten. Records became final in Java 16, sealed types in Java 17, and pattern matching for `switch` together with [record patterns](/record-and-unnamed-patterns) in Java 21. Used together, they let Java model data the way functional languages have done for decades, with **algebraic data types**.

This chapter adds no new syntax. It is about design: how to choose the types of a domain, how to write operations over them, and how to notice when a type allows values that the domain forbids.

**Prerequisites:** [records](/java-records), [sealed types](/sealed-types), [switch and type patterns](/switch-and-pattern-matching), and [record patterns and `_`](/record-and-unnamed-patterns).

## Counting the values of a type {#counting}

A useful question about any type you design is how many different values it has. A `boolean` has 2 values and an enum with four constants has 4. A record has one value for every combination of its components, so `record Flags(boolean a, boolean b)` has $2 \times 2 = 4$ values. That multiplication is why records are called **product types** (see [records as product types](/java-records#product)). A sealed interface works the other way. Every value is exactly one of the permitted alternatives, so the counts add, and a sealed interface that permits `Flags` and a four-constant enum has $4 + 4 = 8$ values. Such types are **sum types**, the tagged unions of [sealed types](/sealed-types#sum-types) (C builds them [by hand](/you-need-structures#tagged-unions)).

Counting is the quickest way to find **illegal states**, values that the type allows but the domain does not. Take a contact with an optional email and an optional phone, written as a record `ContactRecord` with two `String` components, `email` and `phone`, where `null` means "missing". To keep the numbers small, suppose there are only $E = 3$ possible email addresses and $P = 2$ phone numbers. The email field is an address or nothing, so it has $E + 1 = 4$ values, and the phone field has $P + 1 = 3$. The record has

$$
(E + 1)(P + 1) = EP + E + P + 1
$$

values, which is $4 \times 3 = 12 = 6 + 3 + 2 + 1$ here. The four terms of the expanded product read as *both*, *email only*, *phone only* and *neither*. The last term, the single 1, is a contact you cannot contact. The domain says it must not exist and the type says it may, so every method that receives a `ContactRecord` has to decide what to do about it, possibly each in its own way.

![A grid with four columns for the email field (none, e1, e2, e3) and three rows for the phone field (none, p1, p2), twelve cells in all. The six cells with an email and a phone are labelled both, the three cells in the no-phone row with an email are email only, the two cells in the no-email column with a phone are phone only, and the single corner cell with neither is drawn dashed in red as the illegal state. Below, the counts: the record has (3 + 1) × (2 + 1) = 12 values, which split as 6 + 3 + 2 + 1, and the sealed Contact keeps 6 + 3 + 2 = 11 of them.](figures/counting.svg)

*Figure 1. The values of the nullable record for three emails and two phones. The sealed type keeps every cell except the dashed corner.*

The algebra also suggests the fix: write down only the terms you want, as a sum of products.

```java id="contact-src"
public sealed interface Contact {

    record EmailOnly(String email) implements Contact {
        public EmailOnly {
            Objects.requireNonNull(email);
        }
    }

    record PhoneOnly(String phone) implements Contact {
        public PhoneOnly {
            Objects.requireNonNull(phone);
        }
    }

    record Both(String email, String phone) implements Contact {
        public Both {
            Objects.requireNonNull(email);
            Objects.requireNonNull(phone);
        }
    }

    static String describe(Contact contact) {
        return switch (contact) {
            case EmailOnly(var email) -> "write to " + email;
            case PhoneOnly(var phone) -> "call " + phone;
            case Both(var email, var phone) ->
                    "call " + phone + " or write to " + email;
        };
    }
```

Now the count is $E + P + EP$, which is $3 + 2 + 6 = 11$, exactly the contacts that can be reached. Nothing needs checking, because nothing wrong can be written. The compact constructors only reject `null`, and `describe` names each case with a record pattern, so each arm has exactly the data that belongs to it.

Forms, databases and JSON documents still arrive with optional fields. What changes is where you deal with them: once, at the boundary, in a function that turns loose data into a precise type or refuses. `Contact.of(email, phone)` returns a `Both`, an `EmailOnly` or a `PhoneOnly`, and throws `IllegalArgumentException` with the message "no way to reach them" when both arguments are `null`. The rest of the program never meets the contact that cannot be contacted.

<details><summary>The nullable record, Contact.of and the demo, with the output</summary>

```java id="record-before"
/** A contact with an optional email and an optional phone. */
public record ContactRecord(String email, String phone) {
    // email == null means "no email"; phone == null means "no phone".
    // Nothing stops both from being null.
}
```

```java id="contact-of"
    /** Validation at the boundary: nullable fields in, Contact out. */
    static Contact of(String email, String phone) {
        if (email != null && phone != null) {
            return new Both(email, phone);
        } else if (email != null) {
            return new EmailOnly(email);
        } else if (phone != null) {
            return new PhoneOnly(phone);
        }
        throw new IllegalArgumentException("no way to reach them");
    }
```

```java id="contact-use"
        var unreachable = new ContactRecord(null, null);  // compiles
        System.out.println(unreachable);

        System.out.println(Contact.describe(
                Contact.of("ada@example.org", null)));
        System.out.println(Contact.describe(
                Contact.of("ada@example.org", "+44 20 7946 0000")));
        try {
            Contact.of(null, null);
        } catch (IllegalArgumentException e) {
            System.out.println("rejected: " + e.getMessage());
        }
```

```text id="contact-out" output-of="contactdemo"
ContactRecord[email=null, phone=null]
write to ada@example.org
call +44 20 7946 0000 or write to ada@example.org
rejected: no way to reach them
```

</details>

<Quiz id="q1" />

## Data-oriented programming {#dop}

The style of this chapter has a name in the Java world, **data-oriented programming**. Brian Goetz, Java's language architect, summarised it in four principles in 2022, and each has a direct translation into code.

- **Model the data, the whole data, and nothing but the data.** Each record holds what one case needs, and the sealed interface lists all the cases. Persistence, formatting and business rules live elsewhere.
- **Data is immutable.** Model data as records, whose state is exactly their components, visible to everyone and fixed at construction.
- **Validate at the boundary.** Check invariants in compact constructors, and convert loose input into precise types in one place. Inside the boundary, a value that exists is a valid value.
- **Make illegal states unrepresentable.** Prefer a type in which a wrong value cannot be written to code that checks for wrong values. Counting values is how you find them.

The fourth principle changes code the most. A classic design for a network connection is a class with a status enum (`DISCONNECTED`, `CONNECTING`, `CONNECTED`, `FAILED`) and three more fields, each with a comment: the attempt number is "meaningful only while connecting", the session id is "non-null only when connected", and the error is "set only when failed". The comments carry the real design, and the compiler cannot read them. Nothing prevents a connected connection without a session. The type has four statuses times every combination of three independent fields, while the domain has exactly four shapes.

As an algebraic data type, each comment becomes a type. The state is a sealed interface `State` with four records, `Disconnected()`, `Connecting(int attempt)`, `Connected(String sessionId)` and `Failed(String error)`. The events are a second sum type, `Event`, with `Dial()`, `Established(String sessionId)`, `Fault(String message)` and `HangUp()`. The whole state machine is then one pure function from a state and an event to the next state:

```java id="next-src"
    /** The whole state machine: one pure function. */
    public static State next(State state, Event event) {
        record Step(State state, Event event) { }
        return switch (new Step(state, event)) {
            case Step(Disconnected _, Dial _),
                 Step(Failed _, Dial _) -> new Connecting(1);
            case Step(Connecting _, Established(var id)) ->
                    new Connected(id);
            case Step(Connecting(var n), Fault _)
                    when n < MAX_ATTEMPTS -> new Connecting(n + 1);
            case Step(Connecting _, Fault(var message)) ->
                    new Failed(message);
            case Step(Connected _, HangUp _) -> new Disconnected();
            case Step(var unchanged, var ignored) -> unchanged;
        };
    }
```

A local record `Step` pairs the state with the event, so that one `switch` with nested record patterns can match both at once. Read the cases as a transition table: each case names a state, an event and what follows. The first case lists two patterns separated by a comma, which is allowed because they bind no variables; the unnamed pattern `_` of Java 22 makes that possible. The guard `when n < MAX_ATTEMPTS`, with `MAX_ATTEMPTS` equal to 3, is the retry limit. The last case matches every pair and leaves the state unchanged. Without it the switch would not be exhaustive, and the compiler would reject it.

Figure 2 replays six events. The two faults raise the attempt from 1 to 3, the stray dial reaches the last case and changes nothing, and the hang-up returns the connection to `Disconnected`. A third fault at attempt 3 would fail the guard, because 3 is not less than 3, and the connection would move to `Failed`.

![Four state boxes: Connecting(n) at the top, Disconnected on the left, Failed(error) on the right and Connected(id) at the bottom. Dial leads from Disconnected and from Failed to Connecting with n = 1. Fault with n < 3 loops on Connecting and adds 1 to n, and Fault with n = 3 leads to Failed. Established leads from Connecting to Connected, and HangUp from Connected back to Disconnected. A note says that every other pair leaves the state unchanged. A panel below lists the replay from Disconnected: Dial gives Connecting(1), two faults give Connecting(2) and Connecting(3), Established(s-42) gives Connected(s-42), Dial leaves Connected(s-42), and HangUp gives Disconnected.](figures/connection.svg)

*Figure 2. The connection's transitions, drawn from the cases of `next`, and the replay of six events.*

<details><summary>The state and event types and the replay, with the output</summary>

```java id="conn-types"
    public sealed interface State { }

    public record Disconnected() implements State { }

    public record Connecting(int attempt) implements State { }

    public record Connected(String sessionId) implements State { }

    public record Failed(String error) implements State { }

    public sealed interface Event { }
    public record Dial() implements Event { }
    public record Established(String sessionId) implements Event { }
    public record Fault(String message) implements Event { }
    public record HangUp() implements Event { }
```

```java id="conn-run"
        List<Event> events = List.of(
                new Dial(), new Fault("timeout"), new Fault("timeout"),
                new Established("s-42"), new Dial(), new HangUp());
        State state = new Disconnected();
        for (Event event : events) {
            state = Connection.next(state, event);
            System.out.printf("%-28s -> %s%n", event, state);
        }
```

```text id="conn-out" output-of="connectiondemo"
Dial[]                       -> Connecting[attempt=1]
Fault[message=timeout]       -> Connecting[attempt=2]
Fault[message=timeout]       -> Connecting[attempt=3]
Established[sessionId=s-42]  -> Connected[sessionId=s-42]
Dial[]                       -> Connected[sessionId=s-42]
HangUp[]                     -> Disconnected[]
```

</details>

The classic State pattern spreads the same transition table over one class per state; here it is one function you can read from top to bottom. The [expression problem](#expression-problem) below explains when each organisation is better, and [functional design patterns](/functional-design-patterns) revisits the classic patterns.

<Quiz id="q2" />

## Shapes, validated and total {#shapes}

Shapes are the usual first example of sealed types, and most versions stop at `area`. A real model also validates the data, makes every operation total (it returns a result for every value of the type), and makes operations that produce shapes return valid shapes. The data is a sealed interface `Shape` with a nested `Point(double x, double y)` and three permitted records: a `Circle` with a centre and a radius, a `Rectangle` with a corner, a width and a height, and a `Triangle` with three corners.

<details><summary>The Shape type</summary>

```java id="shape-src"
/** A plane figure. The data, and only the data. */
public sealed interface Shape {

    record Point(double x, double y) {
        public Point {
            if (!Double.isFinite(x) || !Double.isFinite(y)) {
                throw new IllegalArgumentException("not finite");
            }
        }
    }

    record Circle(Point center, double radius) implements Shape {
        public Circle {
            Objects.requireNonNull(center);
            requirePositive(radius, "radius");
        }
    }

    record Rectangle(Point corner, double width, double height)
            implements Shape {
        public Rectangle {
            Objects.requireNonNull(corner);
            requirePositive(width, "width");
            requirePositive(height, "height");
        }
    }

    record Triangle(Point a, Point b, Point c) implements Shape {
        public Triangle {
            double twiceArea = (b.x() - a.x()) * (c.y() - a.y())
                             - (c.x() - a.x()) * (b.y() - a.y());
            if (twiceArea == 0) {
                throw new IllegalArgumentException("degenerate");
            }
        }
    }

    private static void requirePositive(double d, String what) {
        if (!(d > 0) || Double.isInfinite(d)) {    // also rejects NaN
            throw new IllegalArgumentException(what + " = " + d);
        }
    }
}
```

</details>

Three details are easy to miss. `Point` is nested in the interface but does not implement it, so the [inferred `permits` list](/sealed-types#inferred) contains only the three records. The radius, width and height go through `requirePositive`, which tests `!(d > 0)` instead of the more natural-looking `d <= 0`. Every comparison with `NaN` is false, so `d <= 0` would let `NaN` through, while `!(d > 0)` rejects it together with zero and negative numbers; a second test rejects infinity. And a triangle whose corners lie on one line is rejected, as illegal as a negative radius.

The operations live outside the data, as functions in their own class, `Geometry`. Each is a `switch` that the compiler checks for completeness, and each case takes its record apart with a pattern, skipping the components it does not need with `_`:

```java id="area-src"
    public static double area(Shape shape) {
        return switch (shape) {
            case Circle(_, var r) -> Math.PI * r * r;
            case Rectangle(_, var w, var h) -> w * h;
            case Triangle(var a, var b, var c) -> Math.abs(
                    (b.x() - a.x()) * (c.y() - a.y())
                    - (c.x() - a.x()) * (b.y() - a.y())) / 2;
        };
    }

    public static double perimeter(Shape shape) {
        return switch (shape) {
            case Circle(_, var r) -> 2 * Math.PI * r;
            case Rectangle(_, var w, var h) -> 2 * (w + h);
            case Triangle(var a, var b, var c) ->
                    distance(a, b) + distance(b, c) + distance(c, a);
        };
    }
```

The triangle's area is half the absolute value of the cross product of two edges, the expression that the constructor compares with zero. Operations that produce shapes go through the canonical constructors, so a moved or boxed shape passes the same validation as a new one. `translate` moves every point, and `boundingBox` reaches through two levels of data in one step with the nested pattern `Circle(Point(var x, var y), var r)`.

The demo uses a circle of radius 1 at the origin, a 3 by 2 rectangle, and the right triangle with corners (0, 0), (4, 0) and (0, 3). Their areas are $\pi \approx 3.14$, $3 \times 2 = 6$ and $\tfrac{1}{2} \times 4 \times 3 = 6$, and their perimeters are $2\pi \approx 6.28$, $2(3 + 2) = 10$ and $3 + 4 + 5 = 12$. The circle's bounding box is the 2 by 2 square with its corner at (−1, −1). Moving all three shapes by (10, 10) leaves the total area at $\pi + 6 + 6 \approx 15.14$, and a triangle with corners (0, 0), (1, 1) and (2, 2) is rejected as degenerate.

<details><summary>translate, boundingBox and the demo, with the output</summary>

```java id="transform-src"
    public static Shape translate(Shape shape, double dx, double dy) {
        return switch (shape) {
            case Circle(var p, var r) -> new Circle(move(p, dx, dy), r);
            case Rectangle(var p, var w, var h) ->
                    new Rectangle(move(p, dx, dy), w, h);
            case Triangle(var a, var b, var c) -> new Triangle(
                    move(a, dx, dy), move(b, dx, dy), move(c, dx, dy));
        };
    }

    public static Rectangle boundingBox(Shape shape) {
        return switch (shape) {
            case Circle(Point(var x, var y), var r) ->
                    new Rectangle(new Point(x - r, y - r), 2 * r,
                                  2 * r);
            case Rectangle r -> r;
            case Triangle(var a, var b, var c) -> {
                double minX = Math.min(a.x(), Math.min(b.x(), c.x()));
                double minY = Math.min(a.y(), Math.min(b.y(), c.y()));
                double maxX = Math.max(a.x(), Math.max(b.x(), c.x()));
                double maxY = Math.max(a.y(), Math.max(b.y(), c.y()));
                yield new Rectangle(new Point(minX, minY),
                                    maxX - minX, maxY - minY);
            }
        };
    }
```

```java id="shapes-use"
        List<Shape> shapes = List.of(
                new Circle(new Point(0, 0), 1),
                new Rectangle(new Point(1, 1), 3, 2),
                new Triangle(new Point(0, 0), new Point(4, 0),
                             new Point(0, 3)));
        for (Shape s : shapes) {
            System.out.printf("%-9s area %5.2f  perimeter %5.2f%n",
                    s.getClass().getSimpleName(), Geometry.area(s),
                    Geometry.perimeter(s));
            System.out.println("  box " + Geometry.boundingBox(s));
        }
        double total = shapes.stream()
                .map(s -> Geometry.translate(s, 10, 10))
                .mapToDouble(Geometry::area)
                .sum();
        System.out.printf("total area after moving: %.2f%n", total);
        try {
            new Triangle(new Point(0, 0), new Point(1, 1),
                         new Point(2, 2));
        } catch (IllegalArgumentException e) {
            System.out.println("rejected: " + e.getMessage());
        }
```

```text id="shapes-out" output-of="shapesdemo"
Circle    area  3.14  perimeter  6.28
  box Rectangle[corner=Point[x=-1.0, y=-1.0], width=2.0, height=2.0]
Rectangle area  6.00  perimeter 10.00
  box Rectangle[corner=Point[x=1.0, y=1.0], width=3.0, height=2.0]
Triangle  area  6.00  perimeter 12.00
  box Rectangle[corner=Point[x=0.0, y=0.0], width=4.0, height=3.0]
total area after moving: 15.14
rejected: degenerate
```

</details>

> [!DEEPER] Going deeper
> The degenerate test compares a `double` with zero exactly. For (0, 0), (1, 1) and (2, 2) the arithmetic is exact and the test fires. The points (0, 0), (0.1, 0.7) and (0.3, 2.1) also lie on one line, $y = 7x$, but none of these decimals is exact in binary, and rounding leaves twice the area at about $2.8 \times 10^{-17}$ instead of 0. The constructor accepts them as a triangle with an area of about $1.4 \times 10^{-17}$. A production model would compare with a tolerance scaled to the size of the coordinates, or keep exact coordinates in `BigDecimal` or integers. Floating point also limits totality. The bounding box of a circle with radius $10^{308}$ needs a width of $2 \times 10^{308}$, which overflows to infinity, so the `Rectangle` constructor throws; and moving the triangle (0, 0), ($10^{-10}$, 0), (0, $10^{-10}$) by ($10^{10}$, $10^{10}$) rounds its three corners to one point, so `translate` throws "degenerate". The same caution applies to every invariant that a constructor checks on floating-point data.

<Quiz id="q3" />

## A JSON value {#json}

The JSON specification already describes an algebraic data type. A JSON value is `null`, a Boolean, a number, a string, an array of values, or an object that maps strings to values: six alternatives, two of them recursive. Translated line by line, `Json` is a sealed interface with six permitted types.

- `JsonNull` is an enum with the single constant `INSTANCE`. Enums may implement sealed interfaces, and a one-constant enum has exactly one value and exactly one instance, so it can be compared with `==`. A record without components would also have one value, but `new` could create many equal instances.
- `JsonBool(boolean value)` and `JsonString(String value)` wrap their Java counterparts.
- `JsonNumber(BigDecimal value)` keeps a [`BigDecimal`](/dates-money-and-big-numbers), because JSON numbers are decimal text and `12.50` should not become `12.5`.
- `JsonArray(List<Json> elements)` copies its list with `List.copyOf`.
- `JsonObject(Map<String, Json> fields)` copies its map into a `LinkedHashMap` and wraps the copy as unmodifiable, because `Map.copyOf` would lose the order of the fields.

Static factories (`nul()`, `bool`, `num`, `str`, `arr`, `obj`) make values pleasant to build.

<details><summary>The Json type and its factories</summary>

```java id="json-src"
/** A JSON value: exactly one of six shapes. */
public sealed interface Json {

    enum JsonNull implements Json { INSTANCE }

    record JsonBool(boolean value) implements Json { }

    record JsonNumber(BigDecimal value) implements Json {
        public JsonNumber {
            Objects.requireNonNull(value);
        }
    }

    record JsonString(String value) implements Json {
        public JsonString {
            Objects.requireNonNull(value);
        }
    }

    record JsonArray(List<Json> elements) implements Json {
        public JsonArray {
            elements = List.copyOf(elements);
        }
    }

    record JsonObject(Map<String, Json> fields) implements Json {
        public JsonObject {
            var copy = new LinkedHashMap<String, Json>();
            fields.forEach((key, value) -> copy.put(
                    Objects.requireNonNull(key),
                    Objects.requireNonNull(value)));
            fields = Collections.unmodifiableMap(copy);  // keeps order
        }
    }
```

```java id="json-factories"
    static Json nul() {
        return JsonNull.INSTANCE;
    }

    static Json bool(boolean b) {
        return new JsonBool(b);
    }

    static Json num(String n) {
        return new JsonNumber(new BigDecimal(n));
    }

    static Json str(String s) {
        return new JsonString(s);
    }

    static Json arr(Json... elements) {
        return new JsonArray(List.of(elements));
    }

    /** obj("a", x, "b", y): alternating keys and values. */
    static Json obj(Object... keysAndValues) {
        var fields = new LinkedHashMap<String, Json>();
        for (int i = 0; i < keysAndValues.length; i += 2) {
            fields.put((String) keysAndValues[i],
                       (Json) keysAndValues[i + 1]);
        }
        return new JsonObject(fields);
    }
```

</details>

A function over the whole type follows the grammar, with one case per alternative and a recursive call wherever the type refers to itself. The printer is a direct transcription:

```java id="print-src"
    public static String print(Json json) {
        return switch (json) {
            case JsonNull _ -> "null";
            case JsonBool(var b) -> String.valueOf(b);
            case JsonNumber(var n) -> n.toPlainString();
            case JsonString(var s) -> quote(s);
            case JsonArray(var elements) -> elements.stream()
                    .map(JsonPrinter::print)
                    .collect(joining(",", "[", "]"));
            case JsonObject(var fields) -> fields.entrySet().stream()
                    .map(f -> quote(f.getKey()) + ":"
                              + print(f.getValue()))
                    .collect(joining(",", "{", "}"));
        };
    }
```

Only strings need care: `quote` escapes quotes, backslashes and control characters.

Reading from a document means following a path that might not exist. `JsonQuery.at(json, "lines.1.sku")` splits the path at the dots and answers with an `Optional<Json>`, chaining the steps with [`flatMap`](/optional-done-right#transforming). Each step is a pattern match in a helper called `child`: into an object by key, into an array by index when a guard confirms a valid index, and otherwise through a `default` to an empty `Optional`. On an order document with an id of 1042, a customer, two order lines and a `null` note, `lines.1.sku` finds `CUP-02`, the SKU of the second line, and `lines.7.sku` finds nothing.

<details><summary>quote, at, the order document and the demo, with the output</summary>

```java id="quote-src"
    static String quote(String s) {
        var out = new StringBuilder("\"");
        s.chars().forEach(c -> out.append(switch (c) {
            case '"' -> "\\\"";
            case '\\' -> "\\\\";
            case '\n' -> "\\n";
            case '\t' -> "\\t";
            default -> c < 0x20 ? "\\u%04x".formatted(c)
                                : Character.toString(c);
        }));
        return out.append('"').toString();
    }
```

```java id="at-src"
    /** Follows a path such as "orders.0.total"; empty if absent. */
    public static Optional<Json> at(Json json, String path) {
        Optional<Json> current = Optional.of(json);
        for (String step : path.split("\\.")) {
            current = current.flatMap(j -> child(j, step));
        }
        return current;
    }

    private static Optional<Json> child(Json json, String step) {
        return switch (json) {
            case JsonObject(var fields) ->
                    Optional.ofNullable(fields.get(step));
            case JsonArray(var elements) when isIndex(step, elements) ->
                    Optional.of(elements.get(Integer.parseInt(step)));
            default -> Optional.empty();
        };
    }
```

```java id="json-build"
        Json order = obj(
                "id", num("1042"),
                "customer", obj("name", str("Ada \"the Countess\""),
                                "vip", bool(true)),
                "lines", arr(
                    obj("sku", str("TEA-01"), "total", num("12.50")),
                    obj("sku", str("CUP-02"), "total", num("8.25"))),
                "note", nul());

        System.out.println(JsonPrinter.print(order));
        System.out.println(JsonQuery.at(order, "customer.name"));
        System.out.println(JsonQuery.at(order, "lines.1.sku"));
        System.out.println(JsonQuery.at(order, "lines.7.sku"));
```

```text id="json-out" output-of="jsondemo"
{"id":1042,"customer":{"name":"Ada \"the Countess\"","vip":true},"lines":[{"sku":"TEA-01","total":12.50},{"sku":"CUP-02","total":8.25}],"note":null}
Optional[JsonString[value=Ada "the Countess"]]
Optional[JsonString[value=CUP-02]]
Optional.empty
```

</details>

> [!WARNING] A default hides new alternatives
> The `default` in `child` is safe today, because only objects and arrays have children. Suppose a later version adds a seventh alternative, say a `JsonRaw` that wraps pre-rendered text. The printer, whose `switch` lists all six cases, stops compiling, which is exactly what you want. `child` compiles as before and silently treats the new case as a leaf, which may or may not be right. The last case of the connection's `next`, which matches every pair, behaves the same way: a new state or event would be ignored without a word from the compiler. Use a `default` or a catch-all pattern only where you are sure that every future alternative belongs in it. Otherwise list the cases, even when several of them share one arm.

<Quiz id="q4" />

## An order lifecycle with typed states {#order}

The connection's `next` accepts any state with any event and ignores the pairs that make no sense. Sometimes you want a program in which a nonsensical transition cannot even be written. The technique is to give each state its own type, and to put each transition only on the types from which it is allowed.

An online order is drafted, placed, paid, shipped and delivered. It can be cancelled, but only before it ships. From `Paid` on, each state is a record that contains the state it came from, so the history is part of the value, and each transition is a method that returns the next state's type, as Figure 3 shows.

- A `Draft` holds lines; `add(line)` returns a new draft and `place(id, date)` a `Placed`.
- A `Placed` holds the id, the lines and the date; `pay(ref)` returns a `Paid`.
- A `Paid` holds the `Placed` and a payment reference; `ship(tracking)` returns a `Shipped`.
- A `Shipped` holds the `Paid` and a tracking number; `deliver(date)` returns a `Delivered`.
- A `Cancelled` holds the state it cancelled and a reason.

There is no status field and no `if` that checks one. The ability to cancel is a second, smaller sealed interface, `Cancellable`, which extends `Order` and is implemented only by `Placed` and `Paid`. Its default method `cancel(reason)` creates the `Cancelled` state, and the component of `Cancelled` that records what was cancelled has the type `Cancellable`.

![Draft, Placed and Paid in the top row, joined by arrows labelled place and pay; Draft also has a loop labelled add. A dashed box labelled sealed Cancellable surrounds Placed and Paid, and an arrow labelled cancel leads from each of them down to Cancelled, which holds a Cancellable and a reason. An arrow labelled ship leads from Paid down to Shipped in the bottom row, and an arrow labelled deliver from Shipped to Delivered. Each box names what the state holds: Paid holds the Placed, Shipped holds the Paid, and Delivered holds the Shipped. Shipped and Delivered have no cancel arrow.](figures/order.svg)

*Figure 3. Every transition is a method on the state it starts from, and only the two cancellable states can be cancelled.*

<details><summary>The order states</summary>

```java id="order-src"
    record Draft(List<Line> lines) implements Order {
        public Draft {
            lines = List.copyOf(lines);
        }

        public Draft add(Line line) {
            var more = new ArrayList<>(lines);
            more.add(line);
            return new Draft(more);
        }

        public Placed place(String id, LocalDate on) {
            return new Placed(id, lines, on);
        }
    }

    /** The states from which an order may still be cancelled. */
    sealed interface Cancellable extends Order {
        default Cancelled cancel(String reason) {
            return new Cancelled(this, reason);
        }
    }

    record Placed(String id, List<Line> lines, LocalDate on)
            implements Cancellable {
        public Placed {
            lines = List.copyOf(lines);
            if (lines.isEmpty()) {
                throw new IllegalArgumentException("empty order " + id);
            }
        }

        public Paid pay(String paymentRef) {
            return new Paid(this, paymentRef);
        }
    }

    record Paid(Placed order, String paymentRef)
            implements Cancellable {
        public Shipped ship(String tracking) {
            return new Shipped(this, tracking);
        }
    }

    record Shipped(Paid order, String tracking) implements Order {
        public Delivered deliver(LocalDate on) {
            return new Delivered(this, on);
        }
    }

    record Delivered(Shipped order, LocalDate on) implements Order { }

    record Cancelled(Cancellable from, String reason)
            implements Order { }
```

</details>

A program that tries to ship a placed order before it is paid does not compile:

```text id="ship-err" output-of="shiptooearly"
ShipTooEarly.java:15: error: cannot find symbol
        var shipped = placed.ship("1Z-4472");     // not paid yet!
                            ^
  symbol:   method ship(String)
  location: variable placed of type Placed
```

A `Placed` has no `ship` method, so javac reports "cannot find symbol". Building the cancelled state directly for a shipped order fails too, because `Cancelled` wants a `Cancellable`: "Shipped cannot be converted to Cancellable". The rules "pay before shipping" and "no cancelling after shipping" are enforced by the same mechanism that stops you from calling `length()` on an `int`.

Code that must handle an order in any state, a report for example, uses the sealed interface and nested record patterns. Because each state contains its predecessor, a pattern can reach back through the whole chain: `Shipped(Paid(var p, _), var tracking)` binds the `Placed` inside the `Paid` inside the `Shipped`. The demo takes order A-17 through every state and cancels it once before and once after payment, printing lines such as "A-17 cancelled, refund card-9912: out of stock". `describe` has one case for a cancelled `Placed` and one for a cancelled `Paid`, and the two are exhaustive together because `Cancellable` is sealed too.

<details><summary>The cancellation that does not compile, describe and the demo, with the output</summary>

```java id="cancel-src"
        return new Cancelled(shipped, "changed my mind");
```

```text id="cancel-err" output-of="canceltoolate"
CancelTooLate.java:11: error: incompatible types: Shipped cannot be converted to Cancellable
        return new Cancelled(shipped, "changed my mind");
                             ^
Note: Some messages have been simplified; recompile with -Xdiags:verbose to get full output
```

```java id="describe-src"
    static String describe(Order order) {
        return switch (order) {
            case Draft(var lines) -> "draft of " + lines.size();
            case Placed p -> "placed " + p.id() + " on " + p.on();
            case Paid(var p, var ref) -> p.id() + " paid by " + ref;
            case Shipped(Paid(var p, _), var tracking) ->
                    p.id() + " shipped, tracking " + tracking;
            case Delivered(Shipped(Paid(var p, _), _), var on) ->
                    p.id() + " delivered on " + on;
            case Cancelled(Placed p, var why) ->
                    p.id() + " cancelled before payment: " + why;
            case Cancelled(Paid(var p, var ref), var why) ->
                    p.id() + " cancelled, refund " + ref + ": " + why;
        };
    }
```

```java id="order-use"
        var draft = new Draft(List.of())
                .add(new Line("TEA-01", 2))
                .add(new Line("CUP-02", 1));
        var placed = draft.place("A-17", LocalDate.of(2026, 5, 1));
        var paid = placed.pay("card-9912");
        var delivered = paid.ship("1Z-4471")
                            .deliver(LocalDate.of(2026, 5, 4));
        var cancelled = placed.cancel("customer changed mind");
        var refunded = paid.cancel("out of stock");

        for (Order o : List.<Order>of(draft, placed, paid, delivered,
                                      cancelled, refunded)) {
            System.out.println(Order.describe(o));
        }
```

```text id="order-out" output-of="orderdemo"
draft of 2
placed A-17 on 2026-05-01
A-17 paid by card-9912
A-17 delivered on 2026-05-04
A-17 cancelled before payment: customer changed mind
A-17 cancelled, refund card-9912: out of stock
```

</details>

Typed states check the transitions that the code performs, but not data that arrives from outside. An order loaded from a database is a row with a status column, and turning it back into a `Paid` needs a run-time decision, made once, at the boundary. Typed states suit domains whose transitions are the heart of the matter and happen in code. When states are mostly stored and reported, one record with a sum-typed status component is simpler.

<Quiz id="q5" />

## Operations as functions or as methods {#expression-problem}

Every operation so far has been a function outside the data, such as `Geometry.area` or `JsonPrinter.print`. The object-oriented tradition puts operations inside the data, as abstract methods that each record implements. A sealed interface `Figure` would declare `area()` and `perimeter()`, and its records `Circle` and `Square` would each implement both.

<details><summary>The shapes with methods</summary>

```java id="figure-src"
/** The same idea as Shape, with the operations as methods. */
public sealed interface Figure {

    double area();

    double perimeter();                 // and so on, for each operation

    record Circle(double radius) implements Figure {
        public double area() {
            return Math.PI * radius * radius;
        }

        public double perimeter() {
            return 2 * Math.PI * radius;
        }
    }

    record Square(double side) implements Figure {
        public double area() {
            return side * side;
        }

        public double perimeter() {
            return 4 * side;
        }
    }
}
```

</details>

Both designs are valid, type-safe Java. They differ in what is easy to change. Picture a table with a row for each alternative and a column for each operation, where yes marks code that exists:

| | area | perimeter | new op |
|---|---|---|---|
| `Circle` | yes | yes | no |
| `Square` | yes | yes | no |
| new case | no | no | no |

With methods, the code is organised by row. Adding an alternative is local: you write one new class with all its methods (and add it to the `permits` clause, if the interface has one). Adding an operation touches every class. With functions, the code is organised by column. Adding an operation is local: you write one function with all its cases. Adding an alternative touches every function.

This trade-off is known as the **expression problem**, a name Philip Wadler gave it in 1998, and no simple organisation of code makes both directions easy at once. Sealed types change how hard the hard direction is. When you add an alternative to a sealed interface, every exhaustive `switch` that does not handle it stops compiling. If a sealed `Tile` with `Square` and `Triangle` gains a `Hexagon`, an `area` function written before the hexagon existed is rejected with "the switch expression does not cover all possible input values". The compiler produces a to-do list of every place that must change, which turns the hard direction from a search into a checklist. This is why data-oriented Java leans towards functions.

<details><summary>The new Hexagon and the compiler's answer</summary>

```java id="tile-src"
    sealed interface Tile {
        record Square(double side) implements Tile { }
        record Triangle(double side) implements Tile { }
        record Hexagon(double side) implements Tile { }    // new today
    }

    static double area(Tile tile) {
        return switch (tile) {      // written before Hexagon existed
            case Tile.Square s -> s.side() * s.side();
            case Tile.Triangle t ->
                    Math.sqrt(3) / 4 * t.side() * t.side();
        };
    }
```

```text id="tile-err" output-of="newvariant"
NewVariant.java:14: error: the switch expression does not cover all possible input values
        return switch (tile) {      // written before Hexagon existed
               ^
```

</details>

A practical rule follows. When the alternatives are stable and the operations grow (syntax trees, protocol messages, JSON, domain events), use a sealed interface and functions with `switch`. When the operations are stable and alternatives are added often, especially by other people (plugins, drivers, widgets), use an open interface with methods and do not seal it. Operations that truly belong to the data, such as derived properties or `compareTo`, live in the record either way.

<Quiz id="q6" />

## The Visitor pattern and switch {#visitor}

Before Java had pattern matching, the standard way to write operations as functions over a closed hierarchy was the **Visitor pattern**. Much existing code uses it, and it shows exactly what pattern matching replaced. Take a small arithmetic language with numbers, sums, products and negation. The expression interface has one method, `accept`, which takes a `Visitor<R>`. The visitor has one method per alternative (`visitNum`, `visitAdd`, `visitMul`, `visitNeg`), each record implements `accept` by calling its own method, as in `v.visitAdd(this)`, and an evaluator is a class `Eval` that implements `Visitor<Integer>`.

<details><summary>The expressions with a Visitor</summary>

```java id="visitor-src"
    public interface Expr {
        <R> R accept(Visitor<R> visitor);
    }

    public interface Visitor<R> {
        R visitNum(Num num);
        R visitAdd(Add add);
        R visitMul(Mul mul);
        R visitNeg(Neg neg);
    }

    public record Num(int value) implements Expr {
        public <R> R accept(Visitor<R> v) { return v.visitNum(this); }
    }

    public record Add(Expr left, Expr right) implements Expr {
        public <R> R accept(Visitor<R> v) { return v.visitAdd(this); }
    }

    // Mul and Neg are written the same way.
    public record Mul(Expr left, Expr right) implements Expr {
        public <R> R accept(Visitor<R> v) { return v.visitMul(this); }
    }

    public record Neg(Expr operand) implements Expr {
        public <R> R accept(Visitor<R> v) { return v.visitNeg(this); }
    }

    public static final class Eval implements Visitor<Integer> {
        public Integer visitNum(Num n) {
            return n.value();
        }

        public Integer visitAdd(Add a) {
            return a.left().accept(this) + a.right().accept(this);
        }

        public Integer visitMul(Mul m) {
            return m.left().accept(this) * m.right().accept(this);
        }

        public Integer visitNeg(Neg n) {
            return -n.operand().accept(this);
        }
    }
```

</details>

The Visitor is an elaborate way of getting the compiler to tell you which case you are in. The call to `accept` selects a method by the type of the expression, and the call back into the visitor selects one by the operation, a technique called **double dispatch**. Because the `Visitor` interface lists every alternative, a new alternative breaks every visitor, just as a new case breaks an exhaustive `switch`. The price is ceremony: an interface, an `accept` in every class and a class for every operation. With a sealed interface and pattern matching, the same operation is a `switch`:

```java id="expr-src"
public sealed interface Expr {
    record Num(int value) implements Expr { }
    record Add(Expr left, Expr right) implements Expr { }
    record Mul(Expr left, Expr right) implements Expr { }
    record Neg(Expr operand) implements Expr { }

    static int eval(Expr e) {
        return switch (e) {
            case Num(var n) -> n;
            case Add(var l, var r) -> eval(l) + eval(r);
            case Mul(var l, var r) -> eval(l) * eval(r);
            case Neg(var x) -> -eval(x);
        };
    }
}
```

A visitor also sees one node at a time, so a rule that looks at a node and its children needs a nested visitor or a chain of `instanceof` tests. Nested patterns state such rules directly, one rule per case, as the simplifier in [record and unnamed patterns](/record-and-unnamed-patterns#simplify) showed. `ExprOps` adds a printer `show` and a one-pass simplifier in that style. For $1 \times (2 + 0) + -(-3)$, `eval` gives 5. The simplifier folds $2 + 0$ to 2, rewrites $1 \times 2$ to 2 and $-(-3)$ to 3, and then folds $2 + 3$, so it also ends at 5. For comparison, the visitor-based `Eval` gives $-1$ for $2 + (-3)$.

<details><summary>show, simplify and the demo, with the output</summary>

```java id="show-src"
    static String show(Expr e) {
        return switch (e) {
            case Num(var n) when n < 0 -> "(" + n + ")";
            case Num(var n) -> String.valueOf(n);
            case Add(var l, var r) -> show(l) + " + " + show(r);
            case Mul(var l, var r) -> factor(l) + " * " + factor(r);
            case Neg(Num(var n)) -> "-" + n;
            case Neg(var x) -> "-(" + show(x) + ")";
        };
    }

    private static String factor(Expr e) {
        return e instanceof Add ? "(" + show(e) + ")" : show(e);
    }
```

```java id="simplify-src"
    /** One bottom-up pass of algebraic simplification. */
    static Expr simplify(Expr e) {
        return switch (e) {
            case Add(var l, var r) -> switch (new Add(simplify(l),
                                                      simplify(r))) {
                case Add(Num(var a), Num(var b)) -> new Num(a + b);
                case Add(Num(var z), var x) when z == 0 -> x;
                case Add(var x, Num(var z)) when z == 0 -> x;
                case Add a -> a;
            };
            case Mul(var l, var r) -> switch (new Mul(simplify(l),
                                                      simplify(r))) {
                case Mul(Num(var z), _) when z == 0 -> new Num(0);
                case Mul(_, Num(var z)) when z == 0 -> new Num(0);
                case Mul(Num(var one), var x) when one == 1 -> x;
                case Mul(var x, Num(var one)) when one == 1 -> x;
                case Mul m -> m;
            };
            case Neg(Neg(var x)) -> simplify(x);
            case Neg(var x) -> new Neg(simplify(x));
            case Num n -> n;
        };
    }
```

```java id="exprops-use"
        Expr e = new Add(new Mul(new Num(1), new Add(new Num(2),
                                                     new Num(0))),
                         new Neg(new Neg(new Num(3))));
        var visitorExpr = new VisitorExpr.Add(
                new VisitorExpr.Num(2), new VisitorExpr.Num(-3));
        System.out.println(show(e) + " = " + Expr.eval(e));
        System.out.println(show(simplify(e)));
        System.out.println(visitorExpr.accept(new VisitorExpr.Eval()));
```

```text id="exprops-out" output-of="exprops"
1 * (2 + 0) + -(-3) = 5
5
-1
```

</details>

For closed hierarchies in code you control, the Visitor has no advantage left. It keeps its place where a hierarchy cannot be sealed, in code that must run on Java versions before 21, and in APIs built on it, such as `ElementVisitor` in annotation processing. The [interpreter case study](/interpreter-over-a-sealed-ast) builds a complete language the pattern-matching way.

## Recursive types: lists and trees {#recursive}

The JSON type showed that an alternative may contain values of the type being defined. The two most basic recursive types are the list and the tree.

A list of `int` values is either empty, or a first element followed by a list. In Java that sentence becomes a sealed interface `IntList` with two records, `Nil()` and `Cons(int head, IntList tail)`. Every function over the list has the same shape as the definition, with a case for `Nil` and a case that handles the head and recurses on the tail. `sum` returns 0 for `Nil` and `head + sum(tail)` for a `Cons`, so the list 3, 1, 4 has the sum 8 and the length 3. The shape is regular enough to be captured once as a [fold](/recursion-folds-and-trampolines#folds), and that chapter also answers the obvious worry: this naive recursion overflows the stack for a list of a million elements.

<details><summary>The IntList type</summary>

```java id="list-src"
/** A list is either empty, or a first element and the rest. */
public sealed interface IntList {
    record Nil() implements IntList { }
    record Cons(int head, IntList tail) implements IntList { }

    static IntList of(int... values) {
        IntList list = new Nil();
        for (int i = values.length - 1; i >= 0; i--) {
            list = new Cons(values[i], list);
        }
        return list;
    }

    static int sum(IntList list) {
        return switch (list) {
            case Nil() -> 0;
            case Cons(var head, var tail) -> head + sum(tail);
        };
    }

    static int length(IntList list) {
        return switch (list) {
            case Nil() -> 0;
            case Cons(_, var tail) -> 1 + length(tail);
        };
    }
}
```

</details>

A binary search tree is either a leaf, or a node with a value and two subtrees. Insertion does not modify the tree. It returns a new one:

```java id="tree-src"
    record Leaf() implements IntTree { }

    record Node(IntTree left, int value, IntTree right)
            implements IntTree { }

    static IntTree insert(IntTree tree, int x) {
        return switch (tree) {
            case Leaf() -> new Node(tree, x, tree);
            case Node(var l, var v, var r) when x < v ->
                    new Node(insert(l, x), v, r);   // r is shared
            case Node(var l, var v, var r) when x > v ->
                    new Node(l, v, insert(r, x));   // l is shared
            case Node n -> n;                       // already there
        };
    }

    static boolean contains(IntTree tree, int x) {
        return switch (tree) {
            case Leaf() -> false;
            case Node(var l, var v, _) when x < v -> contains(l, x);
            case Node(_, var v, var r) when x > v -> contains(r, x);
            case Node _ -> true;
        };
    }
```

Insertion looks expensive, but it rebuilds only the nodes on the path from the root to the insertion point and shares every other subtree with the original, as the comments in `insert` say. Figure 4 shows this for a tree built from 50, 30, 70, 20, 40, 60 and 80, into which 65 is inserted. The new 50, 70 and 60 are copies, 65 is the only new value, and the whole subtree under 30 and the 80 are shared. In a balanced tree of $n$ values the path, and so the number of new nodes, has about $\log_2 n$ nodes. The original tree remains valid and unchanged, and both trees can be used at the same time, from any number of threads, without locking. This is the structural sharing of [persistent data structures](/immutability-in-java#persistent), and immutable recursive data provides it for free.

![Two binary search trees that share nodes. The old root 50 has children 30 and 70; 30 has children 20 and 40; 70 has children 60 and 80. The new root 50, on the right, points with dashed edges to the same 30 and to a new 70. The new 70 points to the same 80 and to a new 60, whose right child is a new 65. A legend marks the old 50, 70 and 60 as only in the old tree, 30, 20, 40 and 80 as shared by both trees, and the new 50, 70, 60 and 65 as new.](figures/tree-sharing.svg)

*Figure 4. Inserting 65 copies the path 50, 70, 60 and adds one node; everything else is shared between the old tree and the new one.*

The demo prints the in-order traversal 20, 30, 40, 50, 60, 65, 70, 80 with a depth of 4, confirms that the old tree still does not contain 65, and checks with `==` that both trees have the same left subtree object. Recursive data also suits [property-based tests](/testing-functional-java): for random lists of values, the in-order traversal is sorted and insertion leaves the original tree unchanged.

<details><summary>depth, inOrder and the demo, with the output</summary>

```java id="depth-src"
    static int depth(IntTree tree) {
        return switch (tree) {
            case Leaf() -> 0;
            case Node(var l, _, var r) ->
                    1 + Math.max(depth(l), depth(r));
        };
    }

    static List<Integer> inOrder(IntTree tree) {
        var out = new ArrayList<Integer>();
        walk(tree, out);
        return List.copyOf(out);
    }

    private static void walk(IntTree tree, List<Integer> out) {
        if (tree instanceof Node(var l, var v, var r)) {
            walk(l, out);
            out.add(v);
            walk(r, out);
        }
    }
```

```java id="recursive-use"
        var list = IntList.of(3, 1, 4);
        System.out.println(list);
        System.out.println("sum " + IntList.sum(list)
                           + ", length " + IntList.length(list));

        var tree = IntTree.of(50, 30, 70, 20, 40, 60, 80);
        var bigger = IntTree.insert(tree, 65);
        System.out.println(IntTree.inOrder(bigger)
                           + ", depth " + IntTree.depth(bigger));
        System.out.println("old tree unchanged: "
                           + !IntTree.contains(tree, 65));
        var oldLeft = ((Node) tree).left();
        var newLeft = ((Node) bigger).left();
        System.out.println("left subtree shared: "
                           + (oldLeft == newLeft));
```

```text id="recursive-out" output-of="recursivedemo"
Cons[head=3, tail=Cons[head=1, tail=Cons[head=4, tail=Nil[]]]]
sum 8, length 3
[20, 30, 40, 50, 60, 65, 70, 80], depth 4
old tree unchanged: true
left subtree shared: true
```

</details>

<Quiz id="q7" />

## Generic types: Option, Either and Tree {#generic}

Records and sealed interfaces can be generic, so the most reusable algebraic data types are containers with a fixed shape and any contents. The simplest is a value that may be absent, $1 + T$ in the counting of the [first section](#counting):

```java id="option-src"
public sealed interface Option<T> {
    record Some<T>(T value) implements Option<T> {
        public Some {
            Objects.requireNonNull(value);
        }
    }

    record None<T>() implements Option<T> { }

    default <R> Option<R> map(Function<? super T, ? extends R> f) {
        return switch (this) {
            case Some<T>(var v) -> new Some<>(f.apply(v));
            case None<T>() -> new None<>();
        };
    }

    default T orElse(T fallback) {
        return this instanceof Some<T>(var v) ? v : fallback;
    }
}
```

`Some` refuses `null`, so absence is always written `None`. `map` and `orElse` are default methods that switch on `this`, and the generic record pattern `Some<T>(var v)` binds the value. This is the idea behind `java.util.Optional`, which is a final class with a nullable field instead of a sealed interface for historical reasons: it arrived in Java 8, long before sealed types. [Optional done right](/optional-done-right) shows how to use the real one well.

Where `Option` says "a value or nothing", `Either<L, R>` says "a value of one type or a value of another", $L + R$. Its records are `Left` and `Right`; by convention the left holds a failure and the right a success. `fold` takes one function per side and applies the one that matches, and `map` transforms a `Right` and passes a `Left` through. A function that can fail returns an `Either` instead of throwing, like the demo's `parseAge`. Mapping "add one year" over the results for "36", "-1" and "old" and folding them gives "next year: 37", "error: negative age: -1" and "error: not a number: old". Here `Either` is only a modelling example; [errors as values](/errors-as-values#either) builds the full API, with a `Result` type and a `Validation` that collects every error instead of stopping at the first.

The generic `Tree<T>` stores its values in the leaves: it is a `Leaf` with a value, or a `Branch` with two subtrees. Its `fold` replaces every leaf by a function of its value and every branch by a function of the two results, which is enough to count the leaves, join them, or draw the tree's shape. For the tree with "fold" on the left and a branch with "the" and "tree" on the right, mapping `String::length` and folding gives the shape `(4 (3 4))`, folding with 1 per leaf and `Integer::sum` counts 3 leaves, and folding with concatenation gives "fold the tree".

<details><summary>Either, Tree, parseAge and the demo, with the output</summary>

```java id="either-src"
/** Exactly one of two things: by convention, Left is the failure. */
public sealed interface Either<L, R> {
    record Left<L, R>(L value) implements Either<L, R> { }
    record Right<L, R>(R value) implements Either<L, R> { }

    default <T> T fold(Function<? super L, ? extends T> ifLeft,
                       Function<? super R, ? extends T> ifRight) {
        return switch (this) {
            case Left<L, R>(var l) -> ifLeft.apply(l);
            case Right<L, R>(var r) -> ifRight.apply(r);
        };
    }

    default <S> Either<L, S> map(Function<? super R, ? extends S> f) {
        return switch (this) {
            case Left<L, R>(var l) -> new Left<>(l);
            case Right<L, R>(var r) -> new Right<>(f.apply(r));
        };
    }
}
```

```java id="gtree-src"
/** A binary tree with values at the leaves. */
public sealed interface Tree<T> {
    record Leaf<T>(T value) implements Tree<T> { }
    record Branch<T>(Tree<T> left, Tree<T> right) implements Tree<T> { }

    default <R> Tree<R> map(Function<? super T, ? extends R> f) {
        return switch (this) {
            case Leaf<T>(var v) -> new Leaf<>(f.apply(v));
            case Branch<T>(var l, var r) ->
                    new Branch<>(l.map(f), r.map(f));
        };
    }

    /** Replaces every Leaf with f and every Branch with combine. */
    default <R> R fold(Function<? super T, ? extends R> f,
                       BinaryOperator<R> combine) {
        return switch (this) {
            case Leaf<T>(var v) -> f.apply(v);
            case Branch<T>(var l, var r) ->
                    combine.apply(l.fold(f, combine),
                                  r.fold(f, combine));
        };
    }
}
```

```java id="generic-use"
    static Either<String, Integer> parseAge(String text) {
        try {
            int age = Integer.parseInt(text.strip());
            return age >= 0 ? new Right<>(age)
                            : new Left<>("negative age: " + age);
        } catch (NumberFormatException e) {
            return new Left<>("not a number: " + text);
        }
    }

        Option<String> name = new Some<>("ada");
        Option<String> nobody = new None<>();
        System.out.println(name.map(String::length) + " "
                           + nobody.map(String::length).orElse(0));

        for (String input : new String[] {"36", "-1", "old"}) {
            String message = parseAge(input).map(a -> a + 1).fold(
                    error -> "error: " + error,
                    next -> "next year: " + next);
            System.out.println(message);
        }

        Tree<String> t = new Branch<>(new Leaf<>("fold"),
                new Branch<>(new Leaf<>("the"), new Leaf<>("tree")));
        String shape = t.map(String::length).fold(String::valueOf,
                (l, r) -> "(" + l + " " + r + ")");
        System.out.println(shape);
        System.out.println(t.fold(s -> 1, Integer::sum) + " leaves, "
                           + t.fold(s -> s, (a, b) -> a + " " + b));

        var none = new None<String>();
        System.out.println(none.equals(new None<Integer>()));
```

```text id="generic-out" output-of="genericdemo"
Some[value=3] 0
next year: 37
error: negative age: -1
error: not a number: old
(4 (3 4))
3 leaves, fold the tree
true
```

</details>

The last line of the demo shows a detail of generic records: `new None<String>()` equals `new None<Integer>()`. Record equality compares components, and [type arguments are erased](/generics-in-java) at run time. That is even correct, because there is only one "nothing", and it is why `None` could be a single shared instance behind an unchecked cast, as `Collections.emptyList()` is in the JDK.

## The algebra of types {#algebra}

Write $|T|$ for the number of values of a type $T$. Records multiply and sealed interfaces add:

$$
\begin{aligned}
|\,\mathtt{record}(A, B)\,| &= |A| \times |B|,\\
|\,A \text{ or } B\,| &= |A| + |B|.
\end{aligned}
$$

Both operations have identities. A record with no components, or an enum with one constant, has exactly one value. It is the **unit type**, written 1, and $A \times 1 = A$, because a component that can hold only one value carries no information. A type with no values, written 0, is the identity for sums, $A + 0 = A$. In Java an enum with no constants is such a type, if you ignore `null`. Functions fit in too. A function from $A$ to $B$ chooses one of $|B|$ results for each of the $|A|$ arguments, so there are $|B|^{|A|}$ of them. From `boolean` to `boolean` there are $2^2 = 4$: the identity, negation, always `true` and always `false`. This is why type theorists call function types exponentials.

The laws of school arithmetic hold for types, where "equal" means "convertible back and forth without losing information". The law that matters most in practice is distributivity:

$$
A \times (B + C) = A \times B + A \times C.
$$

It says that a record with a sum-typed component can always be turned into a sum of records, and back. One record with the common data and a status sum is the left side. The order lifecycle, with one record per state, is the right side. The algebra says that both hold the same information, so choosing between them is a decision about which code should be easy to write.

Recursive types are equations. A list of $A$ is empty, or an $A$ and a list:

$$
L = 1 + A \times L.
$$

Substituting the right side for $L$ again and again gives $L = 1 + A + A^2 + A^3 + \cdots$. A list is empty, or has one element, or two, or three, and so on, which is exactly what a list is. For $A$ = `boolean` there is 1 empty list, there are 2 lists of length one and 4 of length two.

Finally, the counting explains why an exhaustive `switch` is the natural way to consume a sum. To use a value of $A + B$ you must say what to do with an $A$ and what to do with a $B$, which is a pair of functions. In the algebra,

$$
C^{A + B} = C^A \times C^B.
$$

A `switch` over a sealed type is exactly that product of cases, and leaving a case out is as wrong as dropping a factor from a product.

**Problem.** `A`, `B` and `C` are enums with 2, 3 and 4 constants. Show by counting that `record P(Either<A, B> e, C c)` holds the same information as a sealed interface of two records, and name the records. Then count the functions from `Either<A, B>` to `boolean` in two ways.

> [!SOLUTION] Show solution
>
> 1. Ignoring `null`, `Either<A, B>` has $|A| + |B| = 2 + 3 = 5$ values, so
>
>    $$
>    |P| = 5 \times 4 = 20.
>    $$
>
> 2. Distributivity gives $(A + B) \times C = A \times C + B \times C$. The right side is a sealed interface with two records, `PA(A a, C c)` and `PB(B b, C c)`, and its count is
>
>    $$
>    2 \times 4 + 3 \times 4 = 8 + 12 = 20.
>    $$
>
> 3. The conversion is a `switch` in each direction. A `P` whose `e` is a `Left` holding `a` becomes `PA(a, c)`, one whose `e` is a `Right` holding `b` becomes `PB(b, c)`, and the reverse switch rebuilds the `Either`. Nothing is lost either way.
> 4. A function from `Either<A, B>` to `boolean` picks one of 2 results for each of 5 arguments:
>
>    $$
>    2^5 = 32.
>    $$
>
> 5. Counted as a pair of functions, one from `A` and one from `B`:
>
>    $$
>    2^2 \times 2^3 = 4 \times 8 = 32,
>    $$
>
>    as $C^{A + B} = C^A \times C^B$ says.

<Quiz id="q8" />

## Choosing a model {#choosing}

The decisions of this chapter fit in one table.

| When the data is | Model it as |
|---|---|
| this *and* that | a record (a product) |
| this *or* that, from a fixed list | a sealed interface of records (a sum) |
| one of several constants without data | an enum (a sum of units) |
| exactly one thing | a one-constant enum, or a record without components |
| possibly absent | a sum with an empty case, or [`Optional`](/optional-done-right#api-design) as a method's return type |
| a success or a failure | `Either` or [`Result`](/errors-as-values) |
| defined in terms of itself | a recursive sealed interface |
| states with typed transitions | one record per state, with transitions as methods that return the next state |
| states you mostly store and report | one record with a sum-typed status component |

Immutable records raise a new question as soon as they nest: how do you change one field deep inside an order or a JSON document without rebuilding every level by hand? [Immutable updates](/immutable-updates) answers it with withers, builders and lenses.
