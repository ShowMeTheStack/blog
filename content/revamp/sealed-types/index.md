---
title: "Sealed Types: Closed Hierarchies and Exhaustiveness"
slug: "sealed-types"
date: "2026-12-14"
updated: "2026-12-14"
description: "A sealed class or interface lists the only types that may extend it, and both javac and the JVM enforce the list. This chapter covers sealed, permits, final and non-sealed, the package and module rules, exhaustive switches over sealed interfaces of records, reflection, and the choice between sealed types and enums."
tags: [java, sealed-classes, sealed-interfaces, permits, non-sealed, exhaustiveness, records, enums, sum-types, reflection]
series: "Java"
series_order: 50
teaches: [permits-final-non-sealed, inferred-permits, sealed-interfaces-with-records, exhaustiveness-checking, sealed-reflection, sealed-vs-enum, sum-types, sealed-classes]
mentions: [enum-types, tagged-unions, unions, records, compact-canonical-constructors, pattern-matching-switch, matchexception, expression-problem, product-and-sum-types, data-oriented-programming, visitor-vs-pattern-switch, jpms-modules-overview, anonymous-classes, local-classes, functional-interface, hidden-classes, constant-specific-class-bodies, bytecode-and-class-files]
prerequisites: [extends-and-super, upcasting-downcasting, abstract-classes, enum-types, records]
merged_from: []
---

A [record](/java-records) says that a value is made of several parts: a point is an `x` and a `y`. Most domains also need the other half of that sentence. A payment is a card payment, or a bank transfer, or cash. A shape is a circle or a rectangle. Until Java 17 the language could state the "and" precisely, but it had no way to state an "or" that means these cases and no others.

Sealed classes and interfaces fill that gap. They were previewed in Java 15 (JEP 360) and Java 16 (JEP 397) and became final in Java 17 (JEP 409). A sealed type names the subtypes it allows, and both the compiler and the JVM reject every other subtype. That looks like a small access-control feature. Its larger effect shows up in `switch`: once the compiler knows every case, it can check that your code handles each of them, and it can point to every place that needs work when a new case is added.

**Prerequisites:** [Inheritance](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes) for `extends`, `final` classes and casts, [abstract classes and interfaces](/java-interfaces-and-abstract-classes), [enums](/java-enums) and [records](/java-records).

## Open hierarchies and the missing "or" {#closed}

Before Java 17 a class or interface had two settings for inheritance. A `final` class has no subclasses at all. Every other class, and every interface, is open: any code that can see it may extend it. An enum offers a third option, a fixed set of instances, but all of its constants share the same fields. There was no way to declare "these three types and no others".

Here is what that costs. A payment interface has two implementations, both written as records, and a fee calculation must treat each kind of payment differently. A card pays 1.5 % of the amount and a transfer pays a flat fee of 25 cents.

```java id="open-model"
    interface Payment {}

    record Card(String last4) implements Payment {}

    record Transfer(String iban) implements Payment {}

    static long feeCents(Payment p, long amountCents) {
        if (p instanceof Card) {
            return amountCents * 15 / 1000;       // 1.5 %
        } else if (p instanceof Transfer) {
            return 25;                            // flat fee
        } else {
            throw new IllegalArgumentException(
                    "unknown payment: " + p);
        }
    }
```

The final `else` is there only because the compiler does not know what the author knows, namely that there are just two kinds of payment. A year later another team adds a third record, `GiftCard`, that implements `Payment` in another file, and nothing complains. A program that charges the fee on 10,000 cents for one payment of each kind prints this:

```text id="open-out" output-of="openhierarchy"
Card[last4=4242] -> 150
Transfer[iban=DE89370400440532013000] -> 25
Exception in thread "main" java.lang.IllegalArgumentException: unknown payment: GiftCard[code=XMAS-2026]
	at vf.ch26.OpenHierarchy.feeCents(OpenHierarchy.java:25)
	at vf.ch26.OpenHierarchy.main(OpenHierarchy.java:43)
```

The card pays $10\,000 \times 15 / 1000 = 150$ cents and the transfer pays its flat 25. The gift card falls through to the `else`, and the mistake is found at run time by whichever customer first pays with a gift card. Every `instanceof` chain over `Payment`, in every file of the program, has the same hidden gap, and no tool can list those chains for you.

<details><summary>OpenHierarchy.java in full</summary>

```java id="open-full"
package vf.ch26;

import java.util.List;

public class OpenHierarchy {

    interface Payment {}

    record Card(String last4) implements Payment {}

    record Transfer(String iban) implements Payment {}

    static long feeCents(Payment p, long amountCents) {
        if (p instanceof Card) {
            return amountCents * 15 / 1000;       // 1.5 %
        } else if (p instanceof Transfer) {
            return 25;                            // flat fee
        } else {
            throw new IllegalArgumentException(
                    "unknown payment: " + p);
        }
    }

    // Added a year later, in another file, by another team:
    record GiftCard(String code) implements Payment {}

    public static void main(String[] args) {
        List<Payment> payments = List.of(new Card("4242"),
                new Transfer("DE89370400440532013000"),
                new GiftCard("XMAS-2026"));
        for (Payment p : payments) {
            System.out.println(p + " -> " + feeCents(p, 10_000));
        }
    }
}
```

</details>

Java programmers had workarounds. An abstract class with a package-private constructor can be extended only inside its package, but that does not work for interfaces, and it still tells the compiler nothing about which subclasses exist. The Visitor pattern makes the set of cases part of an interface, at the price of a lot of ceremony; [the design patterns chapter](/functional-design-patterns#visitor) compares it with the modern form. What was missing was a plain declaration that a type has exactly these subtypes. Such a declaration serves two groups of people. The author of the type controls who may extend it, and every user of the type gets a list of cases that the compiler can check code against.

## sealed, permits, final and non-sealed {#syntax}

A sealed class names its permitted direct subclasses in a `permits` clause, which comes after any `extends` and `implements` clauses. Here is the root of a small fleet of vehicles:

```java id="vehicle"
public abstract sealed class Vehicle permits Car, Truck, Bike {

    private final String id;

    Vehicle(String id) {
        this.id = Objects.requireNonNull(id);
    }

    public String id() {
        return id;
    }
}
```

Each permitted subclass must extend the sealed class directly, and it must say how it continues the hierarchy, with exactly one of three modifiers:

| Modifier | What it promises | In the fleet |
|---|---|---|
| `final` | The branch ends here: no further subclasses. | `Car` |
| `sealed` | The branch continues, again with a fixed list in its own `permits` clause. | `Truck`, which permits `DumpTruck` and `TankTruck` |
| `non-sealed` | The branch is open again: anyone may extend it, as with an ordinary class. | `Bike`, extended by `CargoBike` |

`DumpTruck` and `TankTruck` are both `final`, like `Car`. `CargoBike` is an ordinary class in another package, `vf.ch26.bikes`, and it needs nobody's permission because `Bike` is non-sealed. Figure 1 shows the whole hierarchy.

<details><summary>Car, Truck, Bike and CargoBike in full</summary>

```java id="car"
public final class Car extends Vehicle {

    public Car(String id) {
        super(id);
    }
}
```

```java id="truck"
public sealed class Truck extends Vehicle
        permits DumpTruck, TankTruck {

    Truck(String id) {
        super(id);
    }
}
```

```java id="bike"
public non-sealed class Bike extends Vehicle {

    public Bike(String id) {
        super(id);
    }
}
```

```java id="cargo"
// Another package, no permission needed: Bike is non-sealed.
public class CargoBike extends Bike {

    public CargoBike(String id) {
        super(id);
    }
}
```

</details>

![A tree with sealed Vehicle at the top. Arrows lead to its three permitted subclasses: final Car, sealed Truck and non-sealed Bike. Truck has arrows to final DumpTruck and final TankTruck. Bike has an arrow to a dashed box labelled CargoBike and others. Every box except the dashed one is shaded, marking the part of the hierarchy known to the compiler.](figures/vehicle-hierarchy.svg)

*Figure 1. The Vehicle hierarchy. Arrows point from a type to its permitted subtypes; everything except the dashed box is known to the compiler.*

The closed part of the hierarchy is everything the compiler can list: `Car`, `Truck` with its two subclasses, and `Bike` itself. Below `Bike` the hierarchy is open, and new subclasses may appear in any package.

### What the compiler checks {#rules}

The rules are few, and javac reports each one with a direct message.

- A class that is not in the `permits` list cannot extend the sealed class, even in the same package. A class `Van` that extends `Vehicle` is rejected because it is "not listed in its 'permits' clause".
- A permitted subclass must choose one of the three modifiers. A plain `class Go implements Signal {}` is rejected with "sealed, non-sealed or final modifiers expected". The compiler will not pick a default, because each modifier is a different promise, and a default would close or open a branch without anyone deciding.
- Every class named in `permits` must really extend the sealed class directly, or the clause is invalid.
- A sealed class must have at least one permitted subclass.
- A sealed interface follows the same rules, except that its permitted subtypes may be classes or interfaces. An interface cannot be `final`, so a permitted subinterface is either `sealed` or `non-sealed`.

<details><summary>Two rejected declarations and javac's messages</summary>

```java id="van"
public final class Van extends Vehicle {   // not in the permits list

    public Van(String id) {
        super(id);
    }
}
```

```text id="van-err" output-of="van"
Van.java:5: error: class is not allowed to extend sealed class: Vehicle (as it is not listed in its 'permits' clause)
public final class Van extends Vehicle {   // not in the permits list
             ^
```

```java id="signal"
sealed interface Signal permits Stop, Go {}

final class Stop implements Signal {}

class Go implements Signal {}        // final? sealed? non-sealed?
```

```text id="signal-err" output-of="signal"
Signal.java:9: error: sealed, non-sealed or final modifiers expected
class Go implements Signal {}        // final? sealed? non-sealed?
^
```

</details>

Records and enums never need a modifier. A record is implicitly `final`. An enum is implicitly `final`, or implicitly `sealed` when one of its constants has a body, as [the enum section](#enums) explains. Old code keeps compiling as well: `sealed`, `permits` and `non-sealed` are contextual keywords, special only inside a class or interface declaration, so a variable named `sealed` is still legal.

<Quiz id="q1" />

### Choosing a modifier {#choosing}

`final` is the normal choice for a leaf, and records make that choice for you. Use `sealed` for a branch that has cases of its own. Use `non-sealed` only when extension by others is the point, such as a `Bike` category that plug-ins may refine. It is a deliberate opening in the wall: code that receives a `Vehicle` knows that it is a `Car`, a `Truck` or a `Bike`, but the kinds of `Bike` stay open forever.

Notice also that `Truck` is not abstract. Its constructor is package-private, so code outside `vf.ch26.fleet` cannot write `new Truck(...)`, but code inside the package can, and such an object is a case of its own beside the two subclasses. If that is not what you mean, make the sealed class `abstract`, as `Vehicle` is.

A common interview question asks how `sealed` differs from `final`. A `final` class permits no subclasses at all, and a `sealed` class permits a fixed list of named ones. Neither modifier restricts who may create instances; both control only who may extend the type. `non-sealed` is the third member of the family and cannot stand alone: it is allowed only on a direct subtype of a sealed type, where it gives up the parent's control over that one branch.

<Quiz id="q2" />

## Inferred permits in one source file {#inferred}

When the sealed type and all of its subtypes are declared in the same source file, the `permits` clause may be left out. The compiler then permits exactly the subtypes declared in that file that extend the sealed type directly. A single-file program shows it. It declares a sealed interface `Edit` without a `permits` clause, followed by three records `Insert`, `Delete` and `Undo` that implement it, and asks the class at run time what it permits. It prints `true` for `isSealed()` and then the three records (javac records them in file order, and this JDK reports them in that order).

<details><summary>Edits.java and its output</summary>

```java id="edits-full"
import java.util.Arrays;

public class Edits {

    public static void main(String[] args) {
        System.out.println(Edit.class.isSealed());
        System.out.println(
                Arrays.toString(Edit.class.getPermittedSubclasses()));
    }
}

sealed interface Edit {}                        // no permits clause

record Insert(int at, String text) implements Edit {}

record Delete(int from, int to) implements Edit {}

record Undo() implements Edit {}
```

```text id="edits-out" output-of="edits"
true
[class Insert, class Delete, class Undo]
```

</details>

The most common form of the same idea nests the subtypes inside the sealed interface itself, so that the declaration reads like a definition. The payment model in [the section on records](#records) uses that form.

Inference looks at one source file and nothing else. A record in another file of the same package implements the interface in vain, because nothing in the interface's own file mentions it. A `Voucher` record declared that way gets the same "not listed in its 'permits' clause" message as `Van`.

<details><summary>Voucher.java and javac's message</summary>

```java id="voucher"
// Same package as Payment, but a different compilation unit:
record Voucher(String code) implements Payment {}
```

```text id="voucher-err" output-of="voucher"
Voucher.java:6: error: class is not allowed to extend sealed class: Payment (as it is not listed in its 'permits' clause)
record Voucher(String code) implements Payment {}
^
```

</details>

Which style should you use? For a small family of types that are always read together, a nested or single-file declaration without `permits` is compact, and it cannot go out of date. For a public type whose subclasses are substantial classes in their own files, write the `permits` clause. It is the one place where a reader sees the whole family, and it documents the intent.

<Quiz id="q3" />

## Package and module rules {#constraints}

A sealed type and its permitted subtypes are meant to be written and compiled together, by the same people. Java draws that boundary with the units of code ownership it already has, packages and [modules](/packages-nested-classes-and-access-control-in-java#modules):

- In a named module, the permitted subtypes must be in the same module as the sealed type, but they may be in different packages.
- In the unnamed module, which holds all code on the class path, they must be in the same package as the sealed type.

![Two panels. On top, the class path: one dashed outline labelled unnamed module holds two package boxes. The sealed interface Depot sits in package depot and permits Crane in package yard; the arrow between them is red and crossed out. Below it, a solid outline labelled named module fleet holds the same two packages, and the arrow from Depot to Crane is green.](figures/module-rules.svg)

*Figure 2. On the class path a sealed type may permit only classes of its own package; inside a named module, any package of the same module will do.*

A sealed interface `Depot` in package `vf.ch26.depot` that permits a class `Crane` from package `vf.ch26.yard` is rejected at its `permits` clause, before the compiler even looks at `Crane`. The message is worded oddly: "class Depot in unnamed module cannot extend a sealed class in a different package". It names `Depot` as the class that cannot extend anything, although `Depot` is the sealed type. What it means is that `Depot`, in the unnamed module, may not permit a subclass from another package. The same two packages compile without complaint once they are placed in one named module with a `module-info.java`.

<details><summary>Depot.java and javac's message</summary>

```java id="depot"
public sealed interface Depot permits vf.ch26.yard.Crane {}
```

```text id="depot-err" output-of="depot"
Depot.java:5: error: class Depot in unnamed module cannot extend a sealed class in a different package
public sealed interface Depot permits vf.ch26.yard.Crane {}
                                                  ^
```

</details>

The rule does not stop `CargoBike` from living in another package. It extends `Bike`, which is non-sealed and so has no list to obey; the class that `Vehicle` permits is `Bike`, and `Bike` is in the package of `Vehicle`.

### Local classes, anonymous classes and lambdas {#loopholes}

Every permitted subtype must have a name that a `permits` clause can list. Local and anonymous classes have no such name, so they cannot extend a sealed type, and this holds even inside the sealed type's own file. The one exception is made by the compiler itself: the body of an enum constant is an anonymous class, and an enum with such bodies is implicitly sealed with exactly those anonymous classes as its permitted subclasses, as [the reflection section](#reflection) shows. javac says that "anonymous classes must not extend sealed classes" and that "local classes must not extend sealed classes".

<details><summary>Loopholes.java and javac's messages</summary>

```java id="loopholes"
    Payment anonymous = new Payment() {};

    void local() {
        final class Coupon implements Payment {}
    }
```

```text id="loopholes-err" output-of="loopholes"
Loopholes.java:7: error: anonymous classes must not extend sealed classes
    Payment anonymous = new Payment() {};
                                      ^
Loopholes.java:10: error: local classes must not extend sealed classes
        final class Coupon implements Payment {}
              ^
```

</details>

> [!WARNING]
> A sealed interface cannot be a functional interface. A lambda is an instance of a class that the JVM creates at run time ([lambdas under the hood](/lambdas-under-the-hood#hidden) shows how), and that class is in nobody's `permits` list. So a sealed interface `Discount` with a single abstract method is still not a functional interface, and assigning a lambda to it fails with "Discount is not a functional interface". If callers should pass behaviour, keep the interface open, or seal it and offer a permitted `final` class that wraps a `Function` or a `LongUnaryOperator`.

<details><summary>SealedLambda.java and javac's message</summary>

```java id="lambda"
sealed interface Discount permits NoDiscount {
    long apply(long cents);                  // one abstract method
}

final class NoDiscount implements Discount {
    public long apply(long cents) {
        return cents;
    }
}

class SealedLambda {
    Discount half = cents -> cents / 2;      // but no lambda
}
```

```text id="lambda-err" output-of="sealedlambda"
SealedLambda.java:16: error: incompatible types: Discount is not a functional interface
    Discount half = cents -> cents / 2;      // but no lambda
                    ^
```

</details>

<Quiz id="q4" />

## A sealed interface of records {#records}

A sealed class is useful, but the combination that the following chapters build on is a sealed interface whose permitted subtypes are records. Here is `Payment` again, sealed this time:

```java id="payment"
/** How a customer pays: exactly one of three ways. */
public sealed interface Payment {

    record Card(String last4) implements Payment {
        public Card {
            if (!last4.matches("\\d{4}")) {
                throw new IllegalArgumentException("last4: " + last4);
            }
        }
    }

    record Transfer(String iban) implements Payment {
        public Transfer {
            Objects.requireNonNull(iban, "iban");
        }
    }

    record Cash() implements Payment {}
}
```

Each part has one job. The interface is the "or": a payment is one of three things. Each record is an "and": a card is its last four digits, a transfer is its IBAN, and cash carries no data at all. Records are implicitly `final`, so they need no modifier. Nested types of an interface are implicitly `public` and `static`, so the declarations stay short. Each record checks its own data in its [compact constructor](/java-records#compact), and the `permits` clause is inferred because all three records live in the file of `Payment`.

Notice what the interface does not declare: no `fee()` method, no `describe()`, nothing at all. The payment types are pure data, and operations on them are written outside, as functions that take a `Payment`. You could instead put an abstract `feeCents` method on the interface and implement it in each record. That is the classic object-oriented design, and for some operations it is the better one; [algebraic data types](/algebraic-data-types) weighs the two designs as the expression problem. The next section shows what makes the functional style safe in Java.

## Exhaustive switches {#exhaustive}

Because `Payment` is sealed, the compiler knows the complete list of its subtypes, so it can check that a `switch` over a `Payment` handles every one of them. Type patterns in `switch` became final in Java 21 (JEP 441). With them, the fee calculation becomes:

```java id="fee-switch"
    static long feeCents(Payment p, long amountCents) {
        return switch (p) {                // no default branch
            case Card c -> amountCents * 15 / 1000;
            case Transfer t -> 25;
            case Cash c -> 0;
        };
    }
```

The method has no `default` branch and no `throw`, and it needs neither. Each `case` matches one permitted type and gives it a name (`case Card c`), which is called a type pattern; [the next chapter](/switch-and-pattern-matching#pattern-switch) covers the syntax in full. For the same 10,000 cents the card pays 150, the transfer 25 and cash 0.

<details><summary>PaymentFees.java and its output</summary>

```java id="fees-full"
package vf.ch26;

import java.util.List;

import vf.ch26.Payment.Card;
import vf.ch26.Payment.Cash;
import vf.ch26.Payment.Transfer;

public class PaymentFees {

    static long feeCents(Payment p, long amountCents) {
        return switch (p) {                // no default branch
            case Card c -> amountCents * 15 / 1000;
            case Transfer t -> 25;
            case Cash c -> 0;
        };
    }

    public static void main(String[] args) {
        List<Payment> payments = List.of(new Card("4242"),
                new Transfer("DE89370400440532013000"), new Cash());
        for (Payment p : payments) {
            System.out.println(p + " -> " + feeCents(p, 10_000));
        }
    }
}
```

```text id="fees-out" output-of="paymentfees"
Card[last4=4242] -> 150
Transfer[iban=DE89370400440532013000] -> 25
Cash[] -> 0
```

</details>

The important part is what happens when a case is missing. Leave out `Cash`, and the method no longer compiles:

```text id="fees-incomplete-err" output-of="feesincomplete"
FeesIncomplete.java:11: error: the switch expression does not cover all possible input values
        return switch (p) {                // Cash is missing
               ^
```

<details><summary>FeesIncomplete.java</summary>

```java id="fees-incomplete"
    static long feeCents(Payment p, long amountCents) {
        return switch (p) {                // Cash is missing
            case Card c -> amountCents * 15 / 1000;
            case Transfer t -> 25;
        };
    }
```

</details>

Think of the `switch` as a claim, "these cases cover every payment", and of the compiler as the reader who checks the claim against the `permits` list, as in Figure 3. The same check runs again whenever the model changes. Add a fourth record to `Payment`, and every `switch` over payments that lacks the new case stops compiling, each with its own error message. The gift card's run-time failure becomes a list of compile errors, one for each place that needs a new case.

![On the left, the permits list of Payment: Card, Transfer, Cash. On the right, the cases of a switch: case Card and case Transfer. Lines connect Card to case Card and Transfer to case Transfer. Cash has no partner and is marked in red with the compiler's message that the switch does not cover all possible input values.](figures/exhaustive-check.svg)

*Figure 3. The compiler pairs each permitted subtype with a case. A subtype left without a case is a compile error.*

A case covers subclasses too. A `case Bike b` handles every `CargoBike`, so a `switch` over `Vehicle` with cases for `Car`, `Truck` and `Bike` is complete although new kinds of bike may appear at any time. The compiler unfolds a sealed type into its permitted subtypes only when the type is abstract or an interface, because only then does every value belong to one of the subtypes.

> [!WARNING]
> A `default` branch switches the check off. A `default`, or a `case Payment p` that matches every payment, makes any `switch` complete, so the compiler has nothing left to check. When a new payment type arrives, the `default` handles it silently, and often wrongly. Over a sealed type, list the cases and leave the `default` out.

Sealing informs the type checker in smaller ways too. A cast from an open interface to an unrelated non-final class, such as `(Number) payment`, normally compiles, because some subclass of `Number` might implement the interface. For the sealed `Payment` the compiler can see that none of the permitted records is a `Number`, and it reports incompatible types.

Exhaustiveness has more to it than this: `switch` statements as well as expressions, `null`, guards, nested record patterns, and the question of what happens when a class file changes after the `switch` was compiled (the answer is a [`MatchException`](/switch-and-pattern-matching#match-exception)). [Switch expressions and type patterns](/switch-and-pattern-matching) covers each of them.

<Quiz id="q5" />

<Quiz id="q6" />

## Sealing at run time {#reflection}

Two methods of `java.lang.Class`, both added in Java 17, describe sealing at run time. `isSealed()` tells you whether a class or interface is sealed, and `getPermittedSubclasses()` returns its permitted direct subtypes as an array, or `null` if it is not sealed. With them, a short recursive method can print a hierarchy: for each type it prints a kind and the simple name, and for a sealed type it then visits each permitted subtype with deeper indentation. Run on `Vehicle`, on `Payment`, on the JDK interface `java.lang.constant.ConstantDesc`, on a small enum `Coin` and on `String`, it prints:

```text id="hierarchy-out" output-of="hierarchyprinter"
sealed Vehicle
  final Car
  sealed Truck
    final DumpTruck
    final TankTruck
  non-sealed Bike
sealed Payment
  record Card
  record Transfer
  record Cash
[ClassDesc, MethodHandleDesc, MethodTypeDesc, Double, DynamicConstantDesc, Float, Integer, Long, String]
true [class vf.ch26.HierarchyPrinter$Coin$1]
null
```

<details><summary>HierarchyPrinter.java in full</summary>

```java id="hp-full"
package vf.ch26;

import java.lang.constant.ConstantDesc;
import java.lang.reflect.Modifier;
import java.util.Arrays;

import vf.ch26.fleet.Vehicle;

public class HierarchyPrinter {

    static void print(Class<?> type, String indent) {
        System.out.println(indent + kind(type) + " "
                + type.getSimpleName());
        if (type.isSealed()) {
            for (Class<?> sub : type.getPermittedSubclasses()) {
                print(sub, indent + "  ");
            }
        }
    }

    static String kind(Class<?> type) {
        if (type.isSealed()) {
            return "sealed";
        } else if (type.isRecord()) {
            return "record";
        } else if (Modifier.isFinal(type.getModifiers())) {
            return "final";
        } else {
            return "non-sealed";  // a permitted subtype, neither of
        }                         // the above
    }

    enum Coin {
        HEADS,
        TAILS { @Override public String toString() { return "tails"; } }
    }

    public static void main(String[] args) {
        print(Vehicle.class, "");
        print(Payment.class, "");
        System.out.println(Arrays.stream(
                        ConstantDesc.class.getPermittedSubclasses())
                .map(Class::getSimpleName).toList());
        System.out.println(Coin.class.isSealed() + " "
                + Arrays.toString(Coin.class.getPermittedSubclasses()));
        System.out.println(String.class.getPermittedSubclasses());
    }
}
```

</details>

Four details in this output deserve a closer look.

- The subtypes appear in `permits` order, or in file order when the clause is inferred. That is what javac writes and what HotSpot returns, but the documentation of `getPermittedSubclasses` leaves the order unspecified, so code should not depend on it.
- There is no `isNonSealed` method. `non-sealed` leaves no trace in the class file, so the program infers it: a permitted subtype that is neither sealed nor final must be non-sealed.
- The JDK uses sealing itself. `ConstantDesc` permits exactly nine types, the kinds of constant that a class file can load, and three of them (`ClassDesc`, `MethodHandleDesc` and `MethodTypeDesc`) are sealed in turn.
- The last two lines come from `Coin` and from `String`. `Coin` has the constants `HEADS` and `TAILS`, and `TAILS` has a body that overrides `toString`. An enum whose constants have bodies is sealed, with one anonymous subclass per such constant, here `Coin$1` (the only anonymous classes allowed to extend a sealed type). A class that is not sealed returns `null` rather than an empty array, so code that loops over the result must test for `null` first.

One more subtlety comes from the documentation of `getPermittedSubclasses`: if a permitted subclass cannot be loaded, the method silently leaves it out of the array. A missing JAR file on the class path therefore makes a hierarchy look smaller than it is, and no exception tells you so.

Sealing is enforced below the compiler as well. In the class file it is an attribute named `PermittedSubclasses` that lists the permitted subtypes by name; no access flag marks a class as sealed. When the JVM loads a class, it checks every direct supertype that carries the attribute and refuses to define the class if the class is not on the list. A sealed hierarchy therefore stays closed against bytecode generators, other JVM languages and class files built by older compilers, as well as against Java source. The `non-sealed` modifier, by contrast, leaves nothing behind: at run time `Bike` is simply a class that is not final.

> [!REALRUN] On a real machine
> `javap -v` on `Vehicle` and `Bike`, compiled with JDK 25, keeping only the class line, the flags and the sealing attribute:
>
> ```text id="attr-out" output-of="permittedattribute"
> public abstract class vf.ch26.fleet.Vehicle
> flags: (0x0421) ACC_PUBLIC, ACC_SUPER, ACC_ABSTRACT
> PermittedSubclasses:
>   vf/ch26/fleet/Car
>   vf/ch26/fleet/Truck
>   vf/ch26/fleet/Bike
>
> public class vf.ch26.fleet.Bike extends vf.ch26.fleet.Vehicle
> flags: (0x0021) ACC_PUBLIC, ACC_SUPER
> ```
>
> The flags of `Vehicle` say `ACC_ABSTRACT` and nothing about sealing; the attribute does the work. The class file of `Bike` does not mention `non-sealed` at all. The Class-File API, final in Java 24 (JEP 484), can build a class file that javac would refuse to produce, a `final` class that claims to implement `Payment`. The JVM refuses to define it:
>
> ```java id="forge"
>         // A class file that javac would never produce:
>         // final class Forged implements Payment {}
>         byte[] bytes = ClassFile.of().build(
>                 ClassDesc.of("vf.ch26.Forged"),
>                 cls -> cls.withFlags(ClassFile.ACC_FINAL)
>                           .withInterfaceSymbols(
>                                   ClassDesc.of("vf.ch26.Payment")));
>         try {
>             MethodHandles.lookup().defineClass(bytes);
>         } catch (IncompatibleClassChangeError e) {
>             System.out.println(e.getMessage());
>         }
> ```
>
> ```text id="forge-out" output-of="forgery"
> Failed listed permitted subclass check: class vf.ch26.Forged is not a permitted subclass of vf.ch26.Payment
> ```

## Sealed types and enums {#enums}

[Enums](/java-enums) and sealed types both describe a fixed set of alternatives, and the difference between them is what is fixed. An enum fixes the set of instances: there is one `ACTIVE`, forever, and every constant has the same fields. A sealed type fixes the set of types: there can be any number of `Suspended` values, each with its own date and reason, and each type has its own components.

Nothing stops you from using both. A permitted subtype may be an enum, which is the natural way to express several cases that carry no data:

```java id="member-status"
/** The state of a club membership. */
public sealed interface MemberStatus {

    /** The states that carry no data. */
    enum Basic implements MemberStatus { ACTIVE, LAPSED }

    record Suspended(LocalDate until, String reason)
            implements MemberStatus {
        public Suspended {
            Objects.requireNonNull(until, "until");
            Objects.requireNonNull(reason, "reason");
        }
    }

    record Closed(LocalDate on) implements MemberStatus {}
}
```

A `switch` over `MemberStatus` can name the enum constants and the record types side by side, `case Basic.ACTIVE` next to `case Suspended s`, and the compiler still checks that every case is covered. Qualified enum constants as case labels of such a switch arrived with Java 21 (JEP 441). For an active member, a lapsed one, one suspended until 1 June 2026 for unpaid fees and one closed on 31 December 2025, the `describe` method returns four matching lines.

<details><summary>The describe method and its output</summary>

```java id="describe"
    static String describe(MemberStatus status) {
        return switch (status) {
            case Basic.ACTIVE -> "active";
            case Basic.LAPSED -> "lapsed, may renew";
            case Suspended s -> "suspended until " + s.until()
                    + " (" + s.reason() + ")";
            case Closed c -> "closed on " + c.on();
        };
    }
```

```text id="members-out" output-of="memberships"
active
lapsed, may renew
suspended until 2026-06-01 (unpaid fees)
closed on 2025-12-31
```

</details>

A rule of thumb for choosing between the two:

| Use an enum when | Use a sealed type when |
|---|---|
| every alternative has the same data, or none | the alternatives carry different data |
| one instance per alternative is enough | each alternative has many values |
| you need ordering, `values()`, `EnumSet` or `EnumMap` | you need records, generics or nested hierarchies |
| the alternatives are names, such as days or states | the alternatives are shapes of data, such as events or messages |

An enum is in fact a special, very efficient case of a sealed hierarchy. As the reflection output showed, an enum whose [constants have bodies](/java-enums#constant-bodies) is compiled as a sealed class whose permitted subclasses are those bodies, and an enum without constant bodies is simply `final`. In an interview, the short answer to "sealed type or enum?" is that an enum fixes the instances and a sealed type fixes the types, and the two combine when some cases carry no data.

<Quiz id="q7" />

## Sum types and tagged unions {#sum-types}

[Records](/java-records#product) count their values by multiplying: a record of two `boolean`s has $2 \times 2 = 4$ values. Count the values of a sealed type and you add instead. A value of `MemberStatus` is `ACTIVE`, or `LAPSED`, or some `Suspended`, or some `Closed`, so the number of values is

$$
1 + 1 + |\mathtt{Suspended}| + |\mathtt{Closed}|,
$$

where $|T|$ stands for the number of values of the type $T$. That is why types built with "or" are called **sum types**. Figure 4 puts the two counts side by side.

![On the left, a product: record Flags(boolean a, boolean b) drawn as a two by two grid of four cells, one per combination of a and b, with the label 2 × 2 = 4. On the right, a sum: a sealed interface Lamp drawn as a column of blocks, OFF and ON from the enum and four blocks for record Dimmed(boolean warm, boolean low), with the label 1 + 1 + 4 = 6.](figures/sum-and-product.svg)

*Figure 4. A record multiplies the counts of its components; a sealed type adds the counts of its cases.*

Sum types have other names in other languages: tagged unions, variants, discriminated unions. The word "tagged" is the important one. A [C union](/you-need-structures#unions) stores one of several things in the same memory, and nothing records which one, so reading it is a guess unless the programmer [keeps a tag beside it by hand](/you-need-structures#tagged-unions). A tagged union stores the tag next to the data. In Java the tag comes free, because every object knows its class: `instanceof` and `switch` read the tag, and the type system makes sure you can reach a card's digits only after checking that the payment is a `Card`.

Products and sums together are [algebraic data types](/algebraic-data-types), and pattern matching is the matching tool for taking them apart, with one `case` per summand and one binding per component.

**Problem.** A delivery service models a time slot as a sealed interface `Slot` with three permitted subtypes, all nested inside it: an enum `Basic` with the constants `ASAP` and `PICKUP`, a record `Morning(boolean weekend)`, and a record `Evening` with the two `boolean` components `weekend` and `express`. Ignoring `null`, how many values does `Slot` have? The team then adds a fourth record, `Locker(boolean large)`. How many values are there now, and what happens to a `switch` expression over `Slot` that has no `default` and was complete before?

> [!SOLUTION] Show solution
>
> 1. The enum contributes one value per constant, so `Basic` gives 2.
> 2. `Morning` has one `boolean` component, so it has 2 values.
> 3. `Evening` has two `boolean` components, so it has $2 \times 2 = 4$ values.
> 4. A sealed type adds the counts of its cases:
>
>    $$
>    |\mathtt{Slot}| = 2 + 2 + 4 = 8.
>    $$
>
> 5. `Locker` has one `boolean` component, so it adds 2 values:
>
>    $$
>    8 + 2 = 10.
>    $$
>
> 6. The permitted subtypes are inferred from the file, so `Locker` joins the list as soon as it is declared there. The old `switch` has no case for it, and the compiler rejects the switch with "the switch expression does not cover all possible input values" until someone adds a `case Locker l`. A switch with a `default` would compile unchanged and send every locker slot to the `default`.

<Quiz id="q8" />

The [next chapter](/switch-and-pattern-matching) takes the `switch` from this chapter apart: switch expressions and `yield`, type patterns for `instanceof` and `switch`, guards, `null`, the order of cases, and what happens at run time when a sealed hierarchy changes after the switch was compiled.
