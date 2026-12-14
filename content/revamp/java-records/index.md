---
title: "Records: Transparent Carriers for Immutable Data"
slug: "java-records"
date: "2026-12-14"
updated: "2026-12-14"
description: "A record is a class whose state is exactly the values in its header. This chapter covers what the compiler generates, compact and flexible constructors, the exact equality rules, shallow immutability, and how records behave in serialization, reflection and bytecode."
tags: [java, records, immutability, compact-constructor, equals, hashcode, serialization, reflection, invokedynamic]
series: "Java"
series_order: 49
teaches: [record-components-and-accessors, compact-canonical-constructors, flexible-constructor-bodies, record-equality-semantics, records-with-mutable-components, records-with-interfaces-and-generics, local-and-nested-records, record-serialization, record-reflection, objectmethods-bootstrap, records]
mentions: [equals-hashcode-contract, defensive-copying, effectively-final-capture, java-serialization-basics, deserialization-security, invokedynamic-and-bootstrap-methods, javap-disassembly, product-and-sum-types, record-builders]
prerequisites: [equals-hashcode-contract, designing-immutable-classes, effectively-final-capture]
merged_from: []
---

An immutable class takes a surprising amount of code: private final fields, a constructor, one accessor per field, and hand-written `equals`, `hashCode` and `toString` that must stay in step with the fields. A **record** declares all of that in one line. It is a class whose state is exactly the list of values in its header and whose equality is the equality of those values, so that the identity of a particular object carries no meaning in the program.

Records became a standard feature in Java SE 16 (JEP 395), after previews in Java SE 14 and 15 (JEPs 359 and 384). Together with [sealed types](/sealed-types) and [pattern matching](/switch-and-pattern-matching) they are the base of the data-oriented style that the next chapters build.

**Prerequisites:** [Classes and objects](/introduction-to-classes-objects-in-java) for constructors and `final`, [the Object class](/java-object-methods) for the `equals` and `hashCode` contract, and [immutability](/immutability-in-java) for defensive copies.

## The problem records solve {#problem}

Here is a two-dimensional point written the way Java programmers wrote data classes for twenty years. The class is final, its fields are private and final, its `equals` compares both coordinates, its `hashCode` agrees with `equals`, and `toString` prints both values. It is correct, it behaves well in a `HashSet`, and it takes about forty lines to say that a point has an `x` and a `y`.

<details><summary>The hand-written class in full</summary>

```java id="point-class"
public final class PointClass {

    private final int x;
    private final int y;

    public PointClass(int x, int y) {
        this.x = x;
        this.y = y;
    }

    public int getX() {
        return x;
    }

    public int getY() {
        return y;
    }

    @Override
    public boolean equals(Object o) {
        if (this == o) {
            return true;
        }
        if (!(o instanceof PointClass)) {
            return false;
        }
        PointClass other = (PointClass) o;
        return x == other.x && y == other.y;
    }

    @Override
    public int hashCode() {
        return Objects.hash(x, y);
    }

    @Override
    public String toString() {
        return "PointClass[x=" + x + ", y=" + y + "]";
    }
}
```

</details>

The same data as a record is `public record Point(int x, int y) {}`. The one line also says more than the class does. A reader of the class has to check every method to learn that it is only data: that `equals` really compares both fields, that `hashCode` agrees with it, and that no setter hides further down. For the record, the language guarantees all of this.

Boilerplate was never the real problem, since an IDE can generate it. The trouble is that generated code looks like any other code, so it drifts. Someone adds a field `z` to the class and forgets to add it to `equals`, and months later two different points count as one in a set. A record cannot drift, because its methods are derived from the header each time the record is compiled.

Because the guarantee comes from the language, tools can rely on it. The compiler can take a record apart in a [record pattern](/record-and-unnamed-patterns), the serialization machinery can rebuild one through its constructor, and reflection can list its components in order. Each of these appears later in this chapter.

## Anatomy of a record {#anatomy}

A record declaration names the record and lists its **components** in the **record header**, the parenthesised list after the name. From the header of `Point` the compiler derives a complete class:

- a `private final` field for each component, with the component's name and type;
- a public **accessor** method for each component, with the same name: the accessor for `x` is `x()`, and there is no `get` prefix;
- a **canonical constructor**, whose parameters match the components in order and which assigns the fields;
- `equals`, `hashCode` and `toString`, all defined in terms of every component.

The class is implicitly `final`, and its superclass is `java.lang.Record`, in the same way that every enum extends `java.lang.Enum`.

![At the top, the record header record Point(int x, int y). An arrow leads down to four groups of generated members: two private final int fields x and y; two public accessors x() and y(); the canonical constructor Point(int x, int y); and the three methods equals, hashCode and toString, which use all components. Below, the class is shown as final and extending java.lang.Record.](figures/record-anatomy.svg)

*Figure 1. One header, a whole class. Every generated member is derived from the component list.*

Using a record looks like using any class:

```java id="point-demo"
package vf.ch25;

import java.util.HashSet;
import java.util.Set;

public class PointDemo {

    public static void main(String[] args) {
        Point p = new Point(3, 4);
        Point q = new Point(3, 4);

        System.out.println(p);                  // toString
        System.out.println(p.x() + ", " + p.y()); // accessors
        System.out.println(p.equals(q));        // equals
        System.out.println(p == q);             // still two objects
        Set<Point> visited = new HashSet<>();   // hashCode
        visited.add(p);
        System.out.println(visited.contains(q));
    }
}
```

```text id="point-demo-out" output-of="pointdemo"
Point[x=3, y=4]
3, 4
true
false
true
```

The fourth line deserves a second look. Two records with equal components are equal, but they are still two objects on the heap, and `==` compares references as it always does. Records give a class value *semantics*: equality, hashing and printing depend on the contents only. They do not give it value *identity*, so `p == q` is false here. Project Valhalla's value classes, described in [the road ahead](/java-road-ahead), aim to close that gap.

The generated members are defaults. A record may declare any of them itself: an accessor (which must be `public`, return the component's exact type and have no `throws` clause), the canonical constructor, and `equals`, `hashCode` and `toString`. It may also add static fields, static methods, instance methods and nested types. It may not add instance fields or instance initializers, because then its state would no longer be the header.

<Quiz id="q1" />

## Compact canonical constructors {#compact}

A record that accepted any combination of values would be of limited use. A range whose lower bound exceeds its upper bound, an email address without an `@` and a fraction with a zero denominator should all be impossible to create. The place to enforce that is the canonical constructor, and records give it a short form.

A **compact constructor** is a canonical constructor written without a parameter list. The parameters are implied by the header, and the compiler appends the field assignments at the end of the body:

```java id="range"
package vf.ch25;

import java.io.Serializable;

public record Range(int lo, int hi) implements Serializable {

    public Range {                              // compact constructor
        if (lo > hi) {
            throw new IllegalArgumentException(
                    "empty range: " + lo + " > " + hi);
        }
    }

    public int length() {
        return hi - lo;
    }

    public boolean contains(int value) {
        return lo <= value && value < hi;
    }
}
```

The range is half-open: it contains `lo` and stops before `hi`, so a range from 2 to 5 contains 2, 3 and 4 and has length 3. (`Serializable` is there for the [serialization](#serialization) section.) After the body runs, the compiler-generated code does `this.lo = lo; this.hi = hi;`. Written out in full, the same constructor declares the parameters and makes those assignments itself:

<details><summary>The canonical constructor in full form</summary>

```java id="range-explicit"
public record RangeExplicit(int lo, int hi) {

    public RangeExplicit(int lo, int hi) {   // canonical, in full
        if (lo > hi) {
            throw new IllegalArgumentException(
                    "empty range: " + lo + " > " + hi);
        }
        this.lo = lo;
        this.hi = hi;
    }
}
```

</details>

A record may declare one of the two forms, and only one. The compact form is almost always the better choice: it contains exactly the interesting part, the validation, and it cannot forget an assignment. Either form must be at least as accessible as the record itself, so a public record has a public canonical constructor.

### Normalizing values {#normalize}

Inside a compact constructor the parameters are ordinary local variables, and the body may assign new values to them. Whatever value a parameter holds when the body ends is what goes into the field. That makes the compact constructor the natural place to **normalize** data, that is, to bring every equivalent input into one standard form:

```java id="email"
package vf.ch25;

import java.util.Locale;
import java.util.Objects;

public record Email(String address) {

    public Email {
        Objects.requireNonNull(address, "address");
        address = address.strip().toLowerCase(Locale.ROOT);
        if (!address.matches("[^@\\s]+@[^@\\s]+\\.[^@\\s]+")) {
            throw new IllegalArgumentException(
                    "not an email: " + address);
        }
    }
}
```

Every `Email` in the program is now stripped of surrounding spaces and in lower case, so `new Email(" Ada@Example.ORG ")` equals `new Email("ada@example.org")`. Normalizing once in the constructor, instead of in every place that compares addresses, is what makes the generated `equals` correct for the domain.

What a compact constructor cannot do is assign the fields itself. The line `this.address = address;` inside it is a compile-time error ("cannot assign a value to final variable address"), because the compiler has reserved that assignment for the end of the body, and a final field may be assigned only once. In a canonical constructor written in full the situation is reversed: there the assignments are the programmer's job, and leaving one out is the error.

> [!WARNING]
> Reassigning a parameter makes it no longer *effectively final*, and a lambda can capture only effectively final locals ([capture rules](/packages-nested-classes-and-access-control-in-java)). A compact constructor that first normalizes `description` and then uses it inside a lambda does not compile. Validate with a plain loop instead, or copy the normalized value into a new local variable and capture that.

The excerpt below is from a bookkeeping record whose constructor strips the description and then checks that the totals per currency are zero; javac rejects it at the use inside the lambda.

<details><summary>The rejected constructor and the compiler's message</summary>

```java id="draft"
        description = description.strip();      // normalization
        totals.forEach((currency, total) -> {
            if (total.signum() != 0) {
                throw new IllegalArgumentException(
                        "unbalanced: " + description);   // rejected
            }
        });
```

```text id="draft-err" output-of="draft"
TransactionDraft.java:20: error: local variables referenced from a lambda expression must be final or effectively final
                        "unbalanced: " + description);   // rejected
                                         ^
```

</details>

<Quiz id="q2" />

## More constructors, factories and flexible bodies {#flexible}

A record may declare more constructors, but each of them must delegate, directly or through another constructor, to the canonical one with an explicit `this(...)` call. The rule guarantees that every record instance passes through the canonical constructor and its validation; no other path exists.

Until Java SE 25 the call `this(...)` had to be the first statement of a constructor. A constructor that accepted the text `"3/4"` had to squeeze all its parsing into the argument expressions of `this(...)`, or give up and become a static method. Java SE 25 made **flexible constructor bodies** final (JEP 513, after previews in Java SE 22, 23 and 24). Statements may now come before the explicit constructor call, as long as they do not use the object being constructed. The rule holds for every class, so a subclass constructor can also check its arguments before it calls `super(...)`.

```java id="fraction-core"
public record Fraction(int num, int den) {

    public Fraction {
        if (den == 0) {
            throw new ArithmeticException("zero denominator");
        }
        int g = gcd(Math.abs(num), Math.abs(den)) * Integer.signum(den);
        num /= g;                              // store in lowest terms
        den /= g;
    }

    public Fraction(String text) {
        String[] parts = text.split("/");       // before this(...):
        if (parts.length != 2) {                // legal since Java 25
            throw new IllegalArgumentException(
                    "not a fraction: " + text);
        }
        this(Integer.parseInt(parts[0].strip()),
             Integer.parseInt(parts[1].strip()));
    }
}
```

The compact constructor rejects a zero denominator and divides both parts by their greatest common divisor, with the sign of the denominator folded into the divisor, so the stored denominator is always positive and equal fractions have equal components. The `String` constructor splits and checks its input before it calls `this(...)`, which is the part that needs Java SE 25. The private `gcd` helper and two more methods are in the full listing:

<details><summary>The full record and a short demo</summary>

```java id="fraction-full"
package vf.ch25;

public record Fraction(int num, int den) {

    public Fraction {
        if (den == 0) {
            throw new ArithmeticException("zero denominator");
        }
        int g = gcd(Math.abs(num), Math.abs(den)) * Integer.signum(den);
        num /= g;                              // store in lowest terms
        den /= g;
    }

    public Fraction(String text) {
        String[] parts = text.split("/");       // before this(...):
        if (parts.length != 2) {                // legal since Java 25
            throw new IllegalArgumentException(
                    "not a fraction: " + text);
        }
        this(Integer.parseInt(parts[0].strip()),
             Integer.parseInt(parts[1].strip()));
    }

    public static Fraction of(int whole) {
        return new Fraction(whole, 1);
    }

    public Fraction plus(Fraction o) {
        return new Fraction(num * o.den + o.num * den, den * o.den);
    }

    private static int gcd(int a, int b) {
        return b == 0 ? Math.max(a, 1) : gcd(b, a % b);
    }
}
```

```java id="fraction-demo"
package vf.ch25;

public class FractionDemo {

    public static void main(String[] args) {
        System.out.println(new Fraction(6, -8));
        System.out.println(new Fraction(" 2 / 4 "));
        System.out.println(
                new Fraction(1, 2).equals(new Fraction("2/4")));
        System.out.println(Fraction.of(1).plus(new Fraction(1, 3)));
    }
}
```

```text id="fraction-demo-out" output-of="fractiondemo"
Fraction[num=-3, den=4]
Fraction[num=1, den=2]
true
Fraction[num=4, den=3]
```

</details>

`Fraction.of` and `plus` show the other common way to offer more ways of creating a record: **static factory methods**. A factory has a name that says what it does (`of`, `parse`, `zero`), it can return a cached instance, and it still ends in the canonical constructor, because it calls `new`. Because that constructor normalizes, `new Fraction(1, 2)` and `new Fraction("2/4")` are equal, and arithmetic results come out reduced with no extra effort.

![Four ways to obtain a Fraction, drawn as arrows into one box. new Fraction(1, 2) goes straight in. new Fraction("2/4") first runs its parsing statements, then calls this(2, 4). Fraction.of(1) calls new Fraction(1, 1). If Fraction implemented Serializable, deserializing one would call the canonical constructor with the values read. Inside the box, the compact body validates and normalizes; below it, the generated field assignments store num and den.](figures/canonical-funnel.svg)

*Figure 2. Every path into a record ends in its canonical constructor, so its checks run for every instance.*

**Problem.** What does `new Fraction(-4, -6)` store?

> [!SOLUTION] Show solution
>
> 1. The denominator is not zero, so no exception is thrown.
> 2. The divisor is the greatest common divisor of the absolute values, times the sign of the denominator:
>
>    $$
>    \begin{aligned}
>    g &= \gcd(4, 6) \cdot \operatorname{sign}(-6)\\
>      &= 2 \cdot (-1) = -2.
>    \end{aligned}
>    $$
>
> 3. Dividing both parameters by $g$ gives
>
>    $$
>    \begin{aligned}
>    \text{num} &= \frac{-4}{-2} = 2,\\
>    \text{den} &= \frac{-6}{-2} = 3.
>    \end{aligned}
>    $$
>
> 4. The record stores `Fraction[num=2, den=3]`: lowest terms, positive denominator.

> [!DEEPER] Going deeper
> The statements before an explicit constructor call form the constructor's *prologue*, and the Java Language Specification calls the place where they run an *early construction context*. Code there may compute with the constructor's parameters, declare local variables and throw exceptions. It may not read fields of `this`, call instance methods or pass `this` anywhere, because the object is not yet initialized. The compiler enforces these rules. The JVM had always accepted bytecode of this shape, so the feature needed no change to the class-file format.

## Equality, hash codes and toString {#equality}

The generated members follow a precise specification, written in the documentation of `java.lang.Record`:

- **`equals`** returns true when the other object is a record of the *same class* and every pair of corresponding components is equal. Reference components are compared with `Objects.equals`. Primitive components are compared as the wrapper class's `compare` method would compare them, so for `double` and `float` components `NaN` equals `NaN`, and `0.0` differs from `-0.0`.
- **`hashCode`** combines the hash codes of all components. The formula is unspecified, so a program may rely only on the contract: equal records have equal hash codes.
- **`toString`** gives the record's name followed by `name=value` pairs in square brackets, as in `Point[x=3, y=4]`. This format is also unspecified and is meant for people, so no program should parse it.

The rule for primitives surprises people who expect `==`. On `double` values, `==` follows the IEEE 754 standard, where `NaN == NaN` is false and `0.0 == -0.0` is true. Record equality gives the opposite answer in both cases. The reason is the `equals` contract from [the Object class](/java-object-methods): `equals` must be reflexive, and a record holding `NaN` that was not equal to itself could not be found by `list.contains(r)` even in a list that holds `r`, and a second record built from the same `NaN` could never find the first in a `HashSet`. `Double.compare` orders `NaN` as equal to itself and treats the two zeros as different, which keeps `equals` and `hashCode` consistent.

<details><summary>A jshell session with records</summary>

```text id="basics-jsh" output-of="basics"
jshell> record Point(int x, int y) {}
|  created record Point

jshell> var p = new Point(3, 4)
p ==> Point[x=3, y=4]

jshell> p.x()
$1 ==> 3

jshell> p.equals(new Point(3, 4))
$2 ==> true

jshell> new Point(3, 4).hashCode() == p.hashCode()
$3 ==> true

jshell> record Temp(double celsius) {}
|  created record Temp

jshell> new Temp(Double.NaN).equals(new Temp(Double.NaN))
$4 ==> true

jshell> new Temp(0.0).equals(new Temp(-0.0))
$5 ==> false

jshell> Point.class.getSuperclass()
$6 ==> class java.lang.Record
```

</details>

A record may override any of the three methods, and occasionally it should; arrays are the main reason. An override should keep the promise the language makes: a record equals another record exactly when their components are equal.

<Quiz id="q3" />

### Arrays in records {#arrays}

Arrays do not override `equals`, so a record with an array component compares that component by identity. Worse, the generated accessor returns the record's own array, so anyone can change the record's contents:

```java id="samples"
public class Pitfalls {
    record Samples(int[] values) {}
    public static void main(String[] args) {
        int[] data = {1, 2, 3};
        var a = new Samples(data);
        var b = new Samples(new int[] {1, 2, 3});
        System.out.println(a.equals(b));         // false: identity
        data[0] = 99;
        System.out.println(a.values()[0]);       // 99: shared array
    }
}
```

Two samples with the same numbers are unequal, and changing the caller's array after construction changes the record. Both problems have one cure: copy the array on the way in, copy it on the way out, and define equality, hashing and printing by content with the `Arrays` helpers.

<details><summary>A record that copies its array and compares contents</summary>

```java id="safe-samples"
    record SafeSamples(int[] values) {

        SafeSamples {
            values = values.clone();            // copy in
        }

        @Override
        public int[] values() {
            return values.clone();              // copy out
        }

        @Override
        public boolean equals(Object o) {
            return o instanceof SafeSamples s
                    && Arrays.equals(values, s.values);
        }

        @Override
        public int hashCode() {
            return Arrays.hashCode(values);
        }

        @Override
        public String toString() {
            return "SafeSamples" + Arrays.toString(values);
        }
    }
```

</details>

That is a lot of code for a record. Usually the better fix is to avoid the array and use an immutable `List`, which already compares by content.

## Mutable components and shallow immutability {#mutable}

Records are **shallowly immutable**. Their fields are final, so a field always refers to the same object, but the objects the fields refer to are whatever they are. A record that stores a caller's `ArrayList` changes whenever the caller changes the list. The idiom is a defensive, immutable copy in the compact constructor:

```java id="team"
import java.util.ArrayList;
import java.util.List;
public class Pitfalls {
    record Team(String name, List<String> members) {

        Team {
            members = List.copyOf(members);     // immutable copy
        }
    }
    public static void main(String[] args) {
        List<String> people = new ArrayList<>(List.of("Ada", "Alan"));
        Team team = new Team("core", people);
        people.add("Grace");                     // no effect on team
        System.out.println(team.members());
    }
}
```

The team still has two members after the caller adds a third name to its own list. Without the copy it would print three names, because the record and the caller would share one list.

<details><summary>Output of the full program with both pitfalls</summary>

Both excerpts above, and the SafeSamples record, are parts of one program. Its third line of output comes from these statements in main, which build two SafeSamples from equal arrays:

```java id="safe-demo"
        var c = new SafeSamples(new int[] {1, 2, 3});
        var d = new SafeSamples(new int[] {1, 2, 3});
        System.out.println(c.equals(d) + " " + c);
```

```text id="pitfalls-out" output-of="pitfalls"
false
99
true SafeSamples[1, 2, 3]
[Ada, Alan]
```

</details>

`List.copyOf` (Java SE 10) returns its argument unchanged when it is already an unmodifiable list, such as one made by `List.of`, so the copy costs nothing in the common case. It throws `NullPointerException` on `null` elements, which is usually what a record wants. Because the copy is unmodifiable, `team.members().add("Grace")` throws `UnsupportedOperationException`, and the accessor can hand out the list without a second copy. [Immutability](/immutability-in-java) covers unmodifiable collections in depth.

![Two panels. Top, without a copy: the caller's variable people and the record's members field both point to the same ArrayList holding Ada, Alan and Grace, so the add through people shows in the record. Bottom, with List.copyOf: people points to an ArrayList holding Ada, Alan and Grace, and the record's members field points to a separate unmodifiable list holding Ada and Alan.](figures/shallow-copy.svg)

*Figure 3. A final field fixes which object the record refers to. Only a copy makes the record independent of the caller's list.*

So can a record be mutable? Its fields can never be reassigned, and nothing in the language allows it. Whether the record as a whole is immutable depends on its components. A record made of `int`, `String`, `LocalDate` and other immutable records is deeply immutable. A record that holds a mutable list or array is only as immutable as its constructor and accessors make it. The danger is greatest in hash-based collections: if a record's list changes after the record went into a `HashSet`, its hash code changes, and the set can no longer find it, the same failure as any [mutable key](/java-object-methods).

<Quiz id="q4" />

## Interfaces, generics and static members {#interfaces}

A record cannot extend a class, since it already extends `Record`, but it can implement any number of interfaces, declare static fields and static methods, add instance methods, and be generic. The record `Pair<A, B>(A first, B second)` below has a generic method that returns a new pair with a different second component, since the record itself cannot change.

A record that implements `Comparable` gets a natural ordering. In the `Version` record below, a static comparator built from accessor method references ([comparators](/comparators-the-functional-way)) does the work, a static `parse` method acts as a factory, and `toString` is overridden to print a version the way people write it. Sorting by the components compares patch numbers as integers, so patch ten comes after patch two. Sorting the strings compares characters and would put patch ten first.

<details><summary>Pair, Version and the sort</summary>

```java id="pair"
    public record Pair<A, B>(A first, B second) {

        public <C> Pair<A, C> withSecond(C newSecond) {
            return new Pair<>(first, newSecond);
        }
    }
```

```java id="version"
    public record Version(int major, int minor, int patch)
            implements Comparable<Version> {

        private static final Comparator<Version> ORDER =
                Comparator.comparingInt(Version::major)
                          .thenComparingInt(Version::minor)
                          .thenComparingInt(Version::patch);

        public static Version parse(String text) {
            int[] n = Stream.of(text.split("\\."))
                    .mapToInt(Integer::parseInt).toArray();
            return new Version(n[0], n[1], n[2]);
        }

        @Override
        public int compareTo(Version other) {
            return ORDER.compare(this, other);
        }

        @Override
        public String toString() {
            return major + "." + minor + "." + patch;
        }
    }
```

```java id="version-sort"
        List<Version> versions = Stream.of(
                        "21.0.2", "8.0.402", "21.0.10", "17.0.9")
                .map(Version::parse)
                .sorted()
                .toList();
```

```text id="generics-out" output-of="generics"
Pair[first=answer, second=42] -> Pair[first=answer, second=42.0]
[8.0.402, 17.0.9, 21.0.2, 21.0.10]
```

</details>

In the full example, calling `withSecond(42.0)` on `new Pair<>("answer", 42)` gives `Pair[first=answer, second=42.0]`: the type argument changes from `Integer` to `Double`, and the original pair is untouched.

The most important interface a record implements is a *sealed* one. That is how records become the alternatives of a sum type, such as a `Shape` that is either a `Circle` or a `Square`, and it is the subject of [sealed types](/sealed-types) and [algebraic data types](/algebraic-data-types).

## Nested and local records {#local}

A record declared inside a class is implicitly `static`: it never holds a reference to an enclosing instance, so it can be created without one. A record can also be declared inside a method. Such a **local record** is the right tool for intermediate data that only one method needs, such as a pair of values in the middle of a stream pipeline, where the alternatives are an anonymous `Map.Entry` or an array. In the method below, a local record `CityTotal` names the city and its sales total between the grouping step and the sort.

<details><summary>A local record in a stream pipeline</summary>

```java id="local"
    static List<String> topCities(List<Sale> sales, int n) {
        record CityTotal(String city, long cents) {}   // local record

        Map<String, Long> totals = sales.stream()
                .collect(groupingBy(Sale::city,
                                    summingLong(Sale::cents)));

        return totals.entrySet().stream()
                .map(e -> new CityTotal(e.getKey(), e.getValue()))
                .sorted(Comparator.comparingLong(CityTotal::cents)
                                  .reversed())
                .limit(n)
                .map(t -> t.city() + " " + t.cents() / 100)
                .toList();
    }
```

For those four sales the output is:

```text id="local-out" output-of="localrecords"
[Oslo 370, Lima 300]
```

</details>

For four sales (Oslo tea 12000 cents, Lima tea 30000, Oslo cake 25000, Pune cake 8000) the method returns `[Oslo 370, Lima 300]`. Oslo's two sales add up to the largest total, so it comes first even though Lima has the largest single sale. Compared with `Map.Entry`, the local record gives the two values names (`city()` and `cents()` instead of `getKey()` and `getValue()`) and a readable `toString` when debugging.

Local records are implicitly static too, and that has a consequence that interviewers like to ask about. A local *class* can use the effectively final local variables of the enclosing method, because it captures them. A local *record* cannot use them at all: everything it needs must come in through its components. The same release that made records final, Java SE 16, also allowed local interfaces and local enums, and it relaxed an old rule so that inner classes may declare static members, including nested records.

<Quiz id="q5" />

## What records are not {#restrictions}

Records are deliberately restricted. Each rule protects the guarantee that a record's state is its header and nothing else.

- **No extra instance fields or instance initializers.** All state is in the header. Static fields are fine.
- **No inheritance.** A record cannot extend a class, and no class can extend a record, because it is `final`. It cannot be `abstract`. One record cannot extend another, so `record Point3D(...) extends Point` is a syntax error.
- **No field assignment in a compact constructor.** The compiler assigns the fields at the end of its body. Only a canonical constructor written in full assigns them itself, and no other code can, since the fields are `final`.
- **Accessors keep their shape.** An explicit accessor must be `public`, return the component's exact type and declare no `throws` clause.
- **No native methods**, since their behaviour would hide state outside the header.
- **Some names are taken.** A component cannot be called `clone`, `finalize`, `getClass`, `hashCode`, `notify`, `notifyAll`, `toString` or `wait`, the eight no-argument methods of `Object`, because its accessor would clash with them.

<details><summary>The compiler enforcing the rules in jshell</summary>

```text id="restrictions-jsh" output-of="restrictions"
jshell> record Counter(int start) { int current; }
|  Error:
|  field declaration must be static
|    (consider replacing field with record component)
|  record Counter(int start) { int current; }
|                                  ^------^

jshell> record Counter(int start) { static int created; }
|  created record Counter

jshell> record Loud(String text) {
   ...>     public Loud { this.text = text.toUpperCase(); }
   ...> }
|  Error:
|  cannot assign a value to final variable text
|      public Loud { this.text = text.toUpperCase(); }
|                    ^-------^

jshell> class Point3D extends Point {}
|  Error:
|  cannot inherit from final Point
|  class Point3D extends Point {}
|                        ^---^
|  constructor Point in record Point cannot be applied to given types;
|    required: int,int
|    found:    no arguments
|    reason: actual and formal argument lists differ in length
|  class Point3D extends Point {}
|  ^

jshell> record Point3D(int x, int y, int z) extends Point {}
|  Error:
|  '{' expected
|  record Point3D(int x, int y, int z) extends Point {}
|                                     ^
```

</details>

Records are also not JavaBeans. The accessor for `name` is `name()`, there are no setters, and the compiler generates no constructor without arguments (one you declare must still delegate to the canonical constructor). Most modern libraries understand records, but code that finds properties by looking for `get` prefixes will not see them.

A frequent interview question compares records with ordinary classes and with Lombok, a popular annotation processor that generates members for a class during compilation. The Lombok column describes its `@Value` annotation.

| | Record | Class | Lombok |
|---|---|---|---|
| Members made by | language | programmer | processor |
| Accessor for `name` | `name()` | any | `getName()` |
| Can extend a class | no | yes | yes |
| Extra instance fields | no | yes | yes |
| Record patterns | yes | no | no |
| Deserializing runs the constructor | yes | no | no |

Lombok's `@Data` goes further and generates setters for non-final fields, which gives a mutable class with value-style `equals`; a record can never be that. A record is the right choice when the type *is* its data. A class is the right choice when the type has an identity that outlives changes to its state, such as a bank account or a database entity, or when it needs a superclass.

<Quiz id="q6" />

## Records and serialization {#serialization}

[Java serialization](/traditional-java-io) of ordinary classes has a well-known weakness. Deserialization creates the object without running any constructor of the class and then sets its fields straight from the byte stream, so a crafted stream can produce objects that break every rule the constructors enforce. Records close this hole. A serializable record is written as its component values and read back by calling its canonical constructor, so the validation runs again on every deserialization.

The program below serializes `Range(1, 5)`, then edits the bytes so that the two values are swapped and `lo > hi`, as an attacker might. The two `int` values are the last eight bytes of the stream, written in order of their field names, so `hi` comes before `lo`.

```java id="tamper"
    public static void main(String[] args) throws Exception {
        byte[] data = serialize(new Range(1, 5));
        System.out.println("round trip: " + deserialize(data));
        // The field values are the last 8 bytes, by name: hi, then lo.
        // Swap them so that lo > hi, as a malicious stream might.
        var tail = ByteBuffer.wrap(data, data.length - 8, 8);
        int hi = tail.getInt(data.length - 8);
        int lo = tail.getInt(data.length - 4);
        tail.putInt(data.length - 8, lo).putInt(data.length - 4, hi);

        try {
            deserialize(data);
        } catch (java.io.InvalidObjectException e) {
            System.out.println("rejected: " + e.getMessage());
        }
    }
```

The round trip prints `Range[lo=1, hi=5]`. The tampered stream is refused with the compact constructor's own message, `empty range: 5 > 1`, wrapped in an `InvalidObjectException`.

<details><summary>The helper methods and the output</summary>

```java id="serialization-full"
public class SerializationDemo {

    static byte[] serialize(Object o) throws IOException {
        var bytes = new ByteArrayOutputStream();
        try (var out = new ObjectOutputStream(bytes)) {
            out.writeObject(o);
        }
        return bytes.toByteArray();
    }

    static Object deserialize(byte[] data)
            throws IOException, ClassNotFoundException {
        try (var in = new ObjectInputStream(
                new ByteArrayInputStream(data))) {
            return in.readObject();
        }
    }
```

```text id="serialization-out" output-of="serialization"
round trip: Range[lo=1, hi=5]
rejected: empty range: 5 > 1
```

</details>

Records also ignore the customization hooks that make class serialization hard to reason about: `readObject`, `writeObject`, `readObjectNoData` and `serialPersistentFields` have no effect on a record. Only `writeReplace` and `readResolve` still work. If a program must use Java serialization at all, records are the safest thing to serialize, and formats such as JSON map onto records in the same way.

> [!DEEPER] Going deeper
> The serialization specification matches the values in the stream to the record's components *by name*. A component that the stream lacks gets its type's default value (zero, false or null), and a value in the stream that matches no component is ignored; then the canonical constructor decides whether the result is acceptable. A record's `serialVersionUID` is zero unless the record declares one, and the usual requirement that the stream's and the class's serial version UIDs match is waived for records. Together these rules let a record gain or lose a component between versions of a program while its constructor still has the final say. An `ObjectInputFilter` is still worth setting on any stream from outside, because the record's constructor runs only after the stream has named the classes to load.

<Quiz id="q7" />

## Records and reflection {#reflection}

Because a record's structure is fixed by its header, reflection can describe it completely. `Class.isRecord()` tells whether a class is a record, and `Class.getRecordComponents()` returns the components in declaration order as `RecordComponent` objects, each with its name, type, generic type, annotations and accessor method. That is enough to write general-purpose tools. A minimal CSV writer needs a dozen lines: the header is the component names joined by commas, and a row calls each accessor through reflection and joins the values.

<details><summary>A CSV writer for any record</summary>

```java id="csv"
public final class CsvWriter {

    public static String header(Class<? extends Record> type) {
        return Stream.of(type.getRecordComponents())
                .map(RecordComponent::getName)
                .collect(Collectors.joining(","));
    }

    public static String row(Record record) {
        return Stream.of(record.getClass().getRecordComponents())
                .map(c -> String.valueOf(value(c, record)))
                .collect(Collectors.joining(","));
    }

    private static Object value(RecordComponent c, Record r) {
        try {
            return c.getAccessor().invoke(r);
        } catch (IllegalAccessException | InvocationTargetException e) {
            throw new IllegalStateException(e);
        }
    }
```

```java id="csv-use"
        System.out.println(header(Range.class));
        List.of(new Range(0, 10), new Range(5, 7))
            .forEach(r -> System.out.println(row(r)));
        System.out.println(Range.class.isRecord());
```

```text id="csv-out" output-of="csv"
lo,hi
0,10
5,7
true
```

</details>

JSON libraries, object mappers and test-data generators use the same API, and [the reflection chapter](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection) builds a larger tool on it. In practice:

- **JSON.** Jackson (since its release 2.12) and recent versions of Gson create records through the canonical constructor and read them through the accessors, so validation in a compact constructor also validates incoming JSON.
- **Annotations.** An annotation on a component, such as a Bean Validation `@NotNull`, is copied to the field, the accessor and the canonical constructor's parameter, wherever the annotation's `@Target` allows it to go.
- **Persistence.** A JPA entity cannot be a record, because entities need a constructor without arguments and mutable state, and they have identity by design. Records work well as query results, as data transfer objects and, in recent Hibernate versions, as embeddable values.

Support arrived at different times in different libraries, so the documentation of the versions in use is the final word.

## How records are compiled {#compiled}

The disassembler `javap` shows what the compiler generates for the one-line `Point` (reading `javap` output is covered in [lambdas under the hood](/lambdas-under-the-hood)). The fields, the constructor and the accessors are ordinary members with ordinary bytecode. The generated `toString`, `equals` and `hashCode` are different: each body loads its arguments, makes one `invokedynamic` call and returns, and the implementation is not in the class file at all.

> [!REALRUN] On a real machine
> `javap -p` and the body of `toString` from `javap -c`, for `Point` compiled with JDK 25:
>
> ```text id="javap-out" output-of="javap"
> Compiled from "Point.java"
> public final class vf.ch25.Point extends java.lang.Record {
>   private final int x;
>   private final int y;
>   public vf.ch25.Point(int, int);
>   public final java.lang.String toString();
>   public final int hashCode();
>   public final boolean equals(java.lang.Object);
>   public int x();
>   public int y();
> }
> ...
>   public final java.lang.String toString();
>     Code:
>          0: aload_0
>          1: invokedynamic #16,  0  // InvokeDynamic #0:toString:(Lvf/ch25/Point;)Ljava/lang/String;
>          6: areturn
> ```

The first time a call site such as `toString` runs, the JVM calls its bootstrap method, `ObjectMethods.bootstrap` from the package `java.lang.runtime`. The class file passes it the record class, the component names as one string (`"x;y"`) and method handles for the fields. The bootstrap method builds a method handle that performs the operation for this record and returns it in a call site. From then on the JVM calls that handle directly, and the JIT compiler can inline it like ordinary code. This is the same linking mechanism that lambdas use.

![A sequence in three rows. Row one: the first call p.toString() reaches the invokedynamic instruction, whose call site is not yet linked. Row two: the JVM calls ObjectMethods.bootstrap with the method name toString, the class Point, the names "x;y" and handles for the fields x and y; the bootstrap returns a call site holding a method handle that builds the string. Row three: later calls of p.toString() go straight to the linked method handle.](figures/objectmethods-bootstrap.svg)

*Figure 4. The generated methods are linked on first use. The class file holds only the recipe: the names and the field handles.*

The design keeps class files small, and it lets the JDK improve the implementations in later releases without recompiling anyone's code: records compiled years ago get the improvements automatically.

The generated methods are also fast. Measured against a final class with the usual hand-written methods, a three-component record has an `equals` and a `toString` that cost about the same, and a `hashCode` about six times faster than one written with `Objects.hash`. Records do not use a special trick for this. `Objects.hash` takes varargs, so every call allocates an array and boxes the `int` component, and a hand-written `31 * h + ...` would match the record. Generated code is about as fast as typical hand-written code, and it is always correct.

> [!REALRUN] On a real machine
> A JMH benchmark on an Apple M3 Pro with JDK 25 compared a record with components `String`, `int` and `String` against an equivalent final class that computes its hash with `Objects.hash`. Average time per call in nanoseconds:
>
> | Operation | Hand-written class | Record |
> |---|---|---|
> | `equals` | 4.79 | 5.04 |
> | `hashCode` | 15.44 | 2.60 |
> | `toString` | 11.61 | 11.70 |


<Quiz id="q8" />

## Records as product types {#product}

A type can be seen as the set of its possible values. A `boolean` has 2 values and a `byte` has 256. The record `record Flags(boolean a, boolean b)` has one value for every combination of an `a` and a `b`, which is $2 \times 2 = 4$ values. In general, the number of values of a record is the *product* of the numbers of values of its components, which is why type theorists call records, tuples and C's [structures](/you-need-structures) **product types**.

Records are *nominal* product types. `Point(3, 4)` and `Range(3, 4)` have the same shape, but they are different types, and the names of the components carry meaning. That separates records from the anonymous tuples of some other languages, and it was a deliberate choice of Java's designers, who preferred names to positions.

The other half of the algebra, where the number of values is a *sum*, comes from [sealed types](/sealed-types) in the next chapter; together the two give [algebraic data types](/algebraic-data-types).

**Problem.** How many values does `record Cell(boolean alive, byte age)` have? How many does it have if a compact constructor rejects negative ages?

> [!SOLUTION] Show solution
>
> 1. A `boolean` has 2 values and a `byte` has $2^8 = 256$ values, from $-128$ to $127$.
> 2. Without restrictions the record has one value per pair:
>
>    $$
>    2 \times 256 = 512.
>    $$
>
> 3. Rejecting negative ages leaves the $128$ ages from $0$ to $127$, so the constructor allows
>
>    $$
>    2 \times 128 = 256
>    $$
>
>    values. A compact constructor shrinks the set of values a type can hold, which is exactly what validation means.
