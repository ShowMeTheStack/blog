---
title: "Immutable Updates: Withers, Builders and Lenses"
slug: "immutable-updates"
date: "2026-12-14"
updated: "2026-12-14"
description: "An immutable record cannot change, so an update builds a new record that differs from the old one in one place. This chapter writes withers and builders for records, turns deeply nested updates into composable lenses that obey three laws, looks at the proposed with expression, and ends with prisms and the wider family of optics."
tags: [java, records, immutability, withers, builder-pattern, lenses, optics, prisms]
series: "Java"
series_order: 54
teaches: [withers, record-builders, nested-immutable-updates, lenses, derived-record-creation, optics]
mentions: [records, compact-canonical-constructors, copyof-methods, persistent-data-structures, java-time-immutable-design, function-andthen-compose-identity, method-references, property-based-testing, sealed-interfaces-with-records, record-patterns, product-and-sum-types, optional, how-java-evolves]
prerequisites: [records, compact-canonical-constructors, designing-immutable-classes, function-andthen-compose-identity]
merged_from: []
---

The fields of a record are final, so a record whose components are themselves immutable cannot change, and the [previous chapter](/algebraic-data-types) built whole domain models out of such records. Sooner or later something in such a model changes: a customer moves, a salary is raised, a booking turns out to be wrong. An immutable value cannot change, so the program builds a new value that equals the old one except in one place. This chapter is about doing that correctly and readably, without a wall of constructor calls. It starts with the plain constructor, adds withers and builders, and then turns a nested update into a value of its own, called a lens.

**Prerequisites:** [Records](/java-records#compact) for canonical and compact constructors, [immutability](/immutability-in-java) for `List.copyOf` and structural sharing, and [composing functions](/composing-functions#andthen-compose) for `andThen`.

## The update problem {#update-problem}

The examples use a model with three levels. A department has a name, a manager and a list of staff. Each employee has a name, an address and a salary, and each address has a street, a city and a postal code. All three are records whose compact constructors validate their components: blank text is rejected and other text is stripped of surrounding spaces, a salary may not be negative, and a department keeps an unmodifiable copy of its staff list. The sample department, Research, is managed by Ada, who lives in Paris, and has two members of staff, Alan and Grace.

<details><summary>The three records and the sample department</summary>

```java id="address-full"
package vf.ch29;

public record Address(String street, String city, String zip) {

    public Address {
        street = requireText(street, "street");
        city = requireText(city, "city");
        zip = requireText(zip, "zip");
    }

    public Address withStreet(String street) {
        return new Address(street, city, zip);
    }

    public Address withCity(String city) {
        return new Address(street, city, zip);
    }

    public Address withZip(String zip) {
        return new Address(street, city, zip);
    }

    static String requireText(String s, String what) {
        if (s == null || s.isBlank()) {
            throw new IllegalArgumentException(what + " is blank");
        }
        return s.strip();
    }
}
```

```java id="employee-full"
package vf.ch29;

import java.util.Objects;

public record Employee(String name, Address address, int salary) {

    public Employee {
        name = Address.requireText(name, "name");
        Objects.requireNonNull(address, "address");
        if (salary < 0) {
            throw new IllegalArgumentException("negative salary");
        }
    }

    public Employee withName(String name) {
        return new Employee(name, address, salary);
    }

    public Employee withAddress(Address address) {
        return new Employee(name, address, salary);
    }

    public Employee withSalary(int salary) {
        return new Employee(name, address, salary);
    }
}
```

```java id="department-full"
package vf.ch29;

import java.util.List;
import java.util.Objects;

public record Department(String name, Employee manager,
                         List<Employee> staff) {

    public Department {
        name = Address.requireText(name, "name");
        Objects.requireNonNull(manager, "manager");
        staff = List.copyOf(staff);
    }

    public Department withName(String name) {
        return new Department(name, manager, staff);
    }

    public Department withManager(Employee manager) {
        return new Department(name, manager, staff);
    }

    public Department withStaff(List<Employee> staff) {
        return new Department(name, manager, staff);
    }
}
```

```java id="sample-full"
package vf.ch29;

import java.util.List;

/** Sample data for the examples of this chapter. */
public final class Sample {

    private Sample() {
    }

    public static Department research() {
        var ada = new Employee("Ada",
                new Address("12 Rue Mercière", "Paris", "75002"), 7200);
        var alan = new Employee("Alan",
                new Address("3 King's Parade", "Cambridge", "CB2 1SJ"),
                6100);
        var grace = new Employee("Grace",
                new Address("1 Navy Way", "Arlington", "22202"), 6400);
        return new Department("Research", ada, List.of(alan, grace));
    }
}
```

</details>

Ignore the `with` methods in these records for now; the next section is about them. Suppose Ada moves to Lyon. With mutable objects you would fetch her address object and call a setter on it. With records, every record on the path from the department down to the city has to be rebuilt, and every component along the way copied by hand:

```java id="byhand"
    static Department relocateByHand(Department d, String city) {
        Employee m = d.manager();
        Address a = m.address();
        return new Department(d.name(),
                new Employee(m.name(),
                        new Address(a.street(), city, a.zip()),
                        m.salary()),
                d.staff());
    }
```

The method is correct, but it is fragile. Every component of every record on the path is listed, in the order of the record header. `Address` has three `String` components in a row, so a call that passes `city` and `a.street()` in swapped positions compiles without complaint and builds a wrong address. Adding a component to `Address` breaks every call of this kind in the program, including code that has nothing to do with the new component. And the one argument that matters, `city`, is buried in the middle of the copying. The rest of the chapter removes this boilerplate one layer at a time.

## Withers {#withers}

The first step is to write each copy once, inside the record. A **wither** is a method named `with` followed by a component name that returns a copy of the record with that one component replaced. `Address` has `withStreet`, `withCity` and `withZip`, and `Employee` and `Department` have one wither per component in the same style. The body of `withCity` is the single line `return new Address(street, city, zip);`, in which the parameter `city` shadows the field and the other two names are the record's own fields.

Every wither calls the canonical constructor, so every copy passes through the record's validation. A wither cannot produce an address with a blank city, and a city given with spaces around it is stripped like any other. The naming convention is the one `java.time` has used since Java 8, a style it took over from Joda-Time: `date.withDayOfMonth(1)` returns a `LocalDate` set to the first of the month and leaves `date` as it was ([immutability](/immutability-in-java#java-time)). With withers the relocation becomes one expression:

```java id="withers"
    static Department relocate(Department d, String city) {
        return d.withManager(
                d.manager().withAddress(
                        d.manager().address().withCity(city)));
    }
```

The expression reads from the inside out. The innermost call builds the new address, the middle call builds a new manager around it, and the outer call builds a new department around the new manager.

Withers also combine well with streams. To give every member of staff a raise, `raiseStaff` maps `withSalary` over the staff list and puts the new list back with `withStaff`. The program below moves Ada to Lyon, prints her new and her old address, compares the wither version with the hand-written one, checks whether the staff list was copied, and gives the staff a 10 percent raise.

<details><summary>The full program, with raiseStaff</summary>

```java id="nested-full"
package vf.ch29;

/** Moving the manager of a department to Lyon, three ways. */
public class NestedUpdate {

    static Department relocateByHand(Department d, String city) {
        Employee m = d.manager();
        Address a = m.address();
        return new Department(d.name(),
                new Employee(m.name(),
                        new Address(a.street(), city, a.zip()),
                        m.salary()),
                d.staff());
    }

    static Department relocate(Department d, String city) {
        return d.withManager(
                d.manager().withAddress(
                        d.manager().address().withCity(city)));
    }

    static Department raiseStaff(Department d, int percent) {
        return d.withStaff(d.staff().stream()
                .map(e -> e.withSalary(e.salary() * (100 + percent)
                                       / 100))
                .toList());
    }

    public static void main(String[] args) {
        Department before = Sample.research();
        Department after = relocate(before, "Lyon");
        System.out.println(after.manager().address());
        System.out.println(before.manager().address());
        System.out.println(
                after.equals(relocateByHand(before, "Lyon")));
        System.out.println(after.staff() == before.staff());
        System.out.println(raiseStaff(before, 10).staff().stream()
                .map(Employee::salary).toList());
    }
}
```

</details>

```text id="nested-out" output-of="nestedupdate"
Address[street=12 Rue Mercière, city=Lyon, zip=75002]
Address[street=12 Rue Mercière, city=Paris, zip=75002]
true
true
[6710, 7040]
```

The first line is the new address. The second shows that the original department still says Paris: nothing was changed, and a new department was built beside the old one. The third shows that the two relocations give equal departments, because records compare component by component.

The fourth line is the interesting one. The staff list of the new department is the same object as the staff list of the old one, so `==` gives `true`. `withManager` passed the existing list to the constructor, and the constructor's `List.copyOf` returned that list unchanged. The JDK does this for lists made by `List.of` or `List.copyOf`. Its documentation describes it as an implementation note, not a guarantee, and a `Collections.unmodifiableList` view or a `Stream.toList()` result is copied ([copyOf](/immutability-in-java#copyof)). An immutable update rebuilds only the records on the path to the change and shares everything else, as Figure 1 shows. This is the [structural sharing](/immutability-in-java#persistent) of persistent data structures, and it is what keeps immutable updates cheap: moving Ada costs three small objects, however many people work in the department.

![Two columns of boxes. On the left, the old Department points to the old Employee Ada, which points to the old Address with city Paris. On the right, the new Department points to a new Employee, which points to a new Address with city Lyon; the three new boxes are shaded. In the middle, the staff list Alan, Grace is pointed to by both departments, and the street and zip strings are pointed to by both addresses.](figures/nested-sharing.svg)
*Figure 1. Relocating the manager builds new records only on the path to the city; the staff list and, in the JDK, the untouched strings are shared.*

The last line of the output comes from integer arithmetic. `raiseStaff` computes `salary * (100 + percent) / 100`, multiplying before dividing, so Alan's 6100 becomes $6100 \times 110 / 100 = 6710$ and Grace's 6400 becomes $6400 \times 110 / 100 = 7040$. Integer division throws away the remainder, so the order of the two operations matters for salaries that are not multiples of 100, and the product can overflow an `int` for very large salaries.

> [!WARNING]
> A wither call on a line of its own, such as `d.withName("Physics");`, compiles and has no visible effect. It builds a new department and throws it away, and `d` still refers to the old one. Assign the result, as in `d = d.withName("Physics");`, or pass it on. `javac` does not warn about the discarded value.

<Quiz id="q1" />

### Coupled components {#coupled}

Each wither changes one component and validates the result. That is usually what you want, until an invariant ties two components together. `DateRange(start, end)` requires that `end` is not before `start`, and it has the two obvious withers, `withStart` and `withEnd`. Moving a range from March to May with two wither calls fails when the start is set first, because for one step the range runs from the first of May back to the end of March:

```java id="range-use"
        var march = new DateRange(LocalDate.of(2026, 3, 1),
                                  LocalDate.of(2026, 3, 31));
        try {                                  // move it to May...
            march.withStart(LocalDate.of(2026, 5, 1))
                 .withEnd(LocalDate.of(2026, 5, 31));
        } catch (IllegalArgumentException e) {
            System.out.println("rejected: " + e.getMessage());
        }
        System.out.println(march.withEnd(LocalDate.of(2026, 5, 31))
                                .withStart(LocalDate.of(2026, 5, 1)));
        System.out.println(march.shiftedBy(Period.ofMonths(2)));
```

```text id="range-out" output-of="daterangedemo"
rejected: end 2026-03-31 before start 2026-05-01
DateRange[start=2026-05-01, end=2026-05-31]
DateRange[start=2026-05-01, end=2026-05-31]
```

The first line is the rejection of that intermediate range. Setting the end first happens to work for this move, as the second line shows, because the intermediate range from March to the end of May is valid. The same order fails when a range moves earlier: moving May back to March with the end set first creates a range from the start of May to the end of March. No fixed order of wither calls is safe in both directions (Figure 2).

![A month axis March, April, May. Row one: the original range covers March. Row two: setting the start first gives an arrow from the start of May back to the end of March, marked rejected. Row three: setting the end first gives a valid bar from March to the end of May. Row four: then setting the start gives a bar covering May. Row five: shiftedBy moves both ends at once to a bar covering May.](figures/daterange-steps.svg)
*Figure 2. Two withers pass through an intermediate range; shiftedBy changes both ends in one constructor call.*

The cure is an operation that changes the coupled components together and is named after what it means instead of after the fields. `shiftedBy(Period)` adds the period to both ends and calls the constructor once, so the half-updated range never exists. It produced the third line of the output.

<details><summary>DateRange with its withers and shiftedBy</summary>

```java id="daterange-full"
package vf.ch29;

import java.time.LocalDate;
import java.time.Period;
import java.util.Objects;

public record DateRange(LocalDate start, LocalDate end) {

    public DateRange {
        Objects.requireNonNull(start);
        Objects.requireNonNull(end);
        if (end.isBefore(start)) {
            throw new IllegalArgumentException(
                    "end " + end + " before start " + start);
        }
    }

    public DateRange withStart(LocalDate start) {
        return new DateRange(start, end);
    }

    public DateRange withEnd(LocalDate end) {
        return new DateRange(start, end);
    }

    /** Changes both ends at once, so no half-updated range exists. */
    public DateRange shiftedBy(Period period) {
        return new DateRange(start.plus(period), end.plus(period));
    }
}
```

</details>

The general rule follows. When an invariant spans several components, offer one method for each meaningful change of those components, such as shifting, resizing or swapping, and keep single-component withers for the components that are free. Withers have one more cost: they are tedious to write for a record with many components, and standard Java has no way to generate them. Many teams write withers only for the few components that actually change. [Derived record creation](#derived) is a proposal to remove this cost.

<Quiz id="q2" />

## Builders for records {#builders}

Withers help once a value exists. Creating a value can be a problem of its own when a record has many components and several of them have sensible defaults. A call such as `new ServerConfig("h", 443, t, true, 100)` says nothing about which argument is which, and two `int` arguments in swapped order still compile. A family of overloaded constructors, one for each combination of defaults, grows quickly and still gives the arguments no names. The classic answer is a **builder**: a small mutable object with one named method per component, whose `build` method calls the canonical constructor.

`ServerConfig` has five components: a host, a port, a timeout, a TLS flag and a connection limit. Its compact constructor rejects a null host or timeout, a port outside the range 1 to 65535, and a connection limit below 1. Here is its builder, with the setters for the timeout, the TLS flag and the limit left out because they follow the pattern of `port`:

```java id="builder-short"
    public static final class Builder {
        private final String host;
        private int port = 8080;
        private Duration timeout = Duration.ofSeconds(30);
        private boolean tls;
        private int maxConnections = 100;

        private Builder(String host) {
            this.host = host;
        }

        public Builder port(int port) {
            this.port = port;
            return this;
        }

        public ServerConfig build() {        // validation happens here
            return new ServerConfig(host, port, timeout, tls,
                                    maxConnections);
        }
    }
```

The fields of the builder hold the defaults: port 8080, a timeout of 30 seconds, no TLS and at most 100 connections. The host has no sensible default, so it is a parameter of the factory `ServerConfig.builder(host)` instead of a setter that a caller might forget; the private constructor makes that factory the only way in. Each setter returns `this`, so the calls chain.

A builder is mutable, and deliberately so. It is a short-lived scratch pad that lives in a local variable of the code building the value and never escapes into the domain, so its mutability cannot leak, and the fact that it is not thread-safe does not matter. Validation stays in one place: `build` calls the canonical constructor, which checks the whole record at once. That also avoids the trap of the previous section, because the half-updated state lives in the builder, where no invariant applies.

The record's `toBuilder` method turns the builder into an update tool: copy a record into a builder, change what you like, and build again. The method `with(Consumer<Builder> changes)` wraps the three steps into one call. A `Consumer` takes a value and returns nothing ([functional interfaces](/java-functional-interfaces#four-families)), so the caller passes a lambda that calls setters on the builder, and the record is validated once, after all the changes.

<details><summary>The full ServerConfig record and the demo</summary>

```java id="serverconfig-full"
package vf.ch29;

import java.time.Duration;
import java.util.Objects;
import java.util.function.Consumer;

public record ServerConfig(String host, int port, Duration timeout,
                           boolean tls, int maxConnections) {

    public ServerConfig {
        Objects.requireNonNull(host, "host");
        Objects.requireNonNull(timeout, "timeout");
        if (port < 1 || port > 65_535) {
            throw new IllegalArgumentException("port " + port);
        }
        if (maxConnections < 1) {
            throw new IllegalArgumentException("maxConnections");
        }
    }

    public static Builder builder(String host) {
        return new Builder(host);
    }

    public Builder toBuilder() {
        return new Builder(host).port(port).timeout(timeout).tls(tls)
                                .maxConnections(maxConnections);
    }

    /** Copy into a builder, adjust, build: one update, one check. */
    public ServerConfig with(Consumer<Builder> changes) {
        Builder b = toBuilder();
        changes.accept(b);
        return b.build();
    }

    public static final class Builder {
        private final String host;
        private int port = 8080;
        private Duration timeout = Duration.ofSeconds(30);
        private boolean tls;
        private int maxConnections = 100;

        private Builder(String host) {
            this.host = host;
        }

        public Builder port(int port) {
            this.port = port;
            return this;
        }

        public Builder timeout(Duration timeout) {
            this.timeout = timeout;
            return this;
        }

        public Builder tls(boolean tls) {
            this.tls = tls;
            return this;
        }

        public Builder maxConnections(int maxConnections) {
            this.maxConnections = maxConnections;
            return this;
        }

        public ServerConfig build() {        // validation happens here
            return new ServerConfig(host, port, timeout, tls,
                                    maxConnections);
        }
    }
}
```

```java id="builderdemo-full"
package vf.ch29;

import java.time.Duration;

public class BuilderDemo {

    public static void main(String[] args) {
        ServerConfig dev = ServerConfig.builder("localhost").build();
        ServerConfig prod = ServerConfig.builder("api.example.org")
                .port(443)
                .tls(true)
                .timeout(Duration.ofSeconds(5))
                .build();
        ServerConfig busy = prod.with(b -> b.maxConnections(1000));

        System.out.println(dev);
        System.out.println(busy);
        try {
            prod.with(b -> b.port(0).tls(false));
        } catch (IllegalArgumentException e) {
            System.out.println("rejected: " + e.getMessage());
        }
    }
}
```

```text id="builder-out" output-of="builderdemo"
ServerConfig[host=localhost, port=8080, timeout=PT30S, tls=false, maxConnections=100]
ServerConfig[host=api.example.org, port=443, timeout=PT5S, tls=true, maxConnections=1000]
rejected: port 0
```

</details>

The demo builds a development configuration from the defaults and a production configuration with its own host, port, TLS flag and timeout. It derives a busier configuration with `prod.with(b -> b.maxConnections(1000))`, and it tries an update that sets the port to 0, which `build` rejects with the message `port 0`. The update `prod.with(b -> b.port(0).tls(false))` leaves `prod` untouched whether or not it succeeds, since the changes were made to a fresh builder.

Builders are worth their code when a record has many components, when several of them are optional, or when a value is assembled step by step, as when a configuration file is parsed line by line. For a small record, a constructor, a [static factory](/java-records#flexible) with a meaningful name and a few withers are simpler.

> [!DEEPER] Going deeper
> Annotation processors can write this code for you. Lombok's `@Builder` generates a builder (with `toBuilder = true` it also generates `toBuilder`), and its `@With` generates withers; both work on records. A staged or step builder goes further and makes required components part of the types: `builder()` returns an object whose only method is `host(...)`, which returns an object with the next required method, so a missing required value is a compile-time error. The price is one interface per stage. Whatever generates the builder, keep the validation in the record's canonical constructor, so that constructors, withers, builders and `with` updates all pass through the same checks.

<Quiz id="q3" />

## Deeply nested updates {#nested}

Look again at `relocate`. It is correct, and far better than the version with constructors, but it has a telling shape. The path to the city appears twice: once going down to read the current values (`d.manager().address()`), and once coming back up to put the new values in (`withManager`, `withAddress`). Each extra level adds one step in each direction, and the two halves must stay in step with each other. Updating the city of the second member of staff adds a list index to both halves and a list copy in the middle: read the employee at index 1, build a changed employee, copy the list with that element replaced, and pass the new list to `withStaff`.

The underlying problem is that the path itself is not a value. You cannot store "the manager's city" in a variable, pass it to a method, or build "the salary of the second member of staff" out of smaller paths. The reading half of a path can already be a value: `Function` objects composed with `andThen` go from `Department::manager` to `Employee::address` to `Address::city`. What is missing is the writing half, travelling together with the reading half.

## Lenses {#lenses}

A **lens** is exactly that pair: a function that gets a part out of a whole, and a function that returns a new whole with the part replaced. Here it is as a generic record, where `S` is the type of the whole and `A` the type of the part:

```java id="lens"
public record Lens<S, A>(Function<S, A> getter,
                         BiFunction<S, A, S> setter) {

    public static <S, A> Lens<S, A> of(Function<S, A> getter,
                                       BiFunction<S, A, S> setter) {
        return new Lens<>(getter, setter);
    }

    public A get(S whole) {
        return getter.apply(whole);
    }

    public S set(S whole, A part) {
        return setter.apply(whole, part);
    }

    public S modify(S whole, UnaryOperator<A> change) {
        return set(whole, change.apply(get(whole)));
    }

    /** Focuses first on A, then, inside A, on B. */
    public <B> Lens<S, B> andThen(Lens<A, B> inner) {
        return new Lens<>(
                whole -> inner.get(get(whole)),
                (whole, b) -> modify(whole, a -> inner.set(a, b)));
    }

}
```

`set` is a wither that takes the whole as an argument. `modify` is the everyday operation: get the part, apply a function to it, and set the result. The full record, in the box below, also rejects null functions in its compact constructor and adds a lens into lists.

A lens for a record component is built from the component's accessor and its wither, both of which already exist. `CITY` is made from `Address::city` as the getter and `Address::withCity` as the setter. The second method reference fits `BiFunction<Address, String, Address>` because it is a reference to an instance method through its class: its first argument becomes the receiver, so `(a, c) -> a.withCity(c)` is what it means ([method references](/java-method-references#four-kinds)).

So far this is only packaging. The power of lenses is that they compose. If one lens focuses on an `A` inside an `S`, and another on a `B` inside an `A`, together they focus on a `B` inside the `S`. In `andThen`, the getter goes down through both lenses, and the setter modifies the outer part by setting the inner one: `modify(whole, a -> inner.set(a, b))`. Composing three lenses gives `MANAGER_CITY`, and its setter does exactly what `relocate` did by hand, reading down the path and rebuilding on the way back up (Figure 3). The difference is that the path is now written once, as a constant, and can be reused, passed around and composed further.

![Four boxes stacked vertically: Department, Employee, Address and the String city. Between each pair the lens name MANAGER, ADDRESS or CITY is written. Down arrows on the left are labelled with the accessors manager(), address() and city(); up arrows on the right are labelled with the withers withManager, withAddress and withCity. Below, the composed lens is written as MANAGER.andThen(ADDRESS).andThen(CITY).](figures/lens-compose.svg)
*Figure 3. A composed lens reads down the path with the accessors and writes back up with the withers.*

<details><summary>The full Lens record and the lenses of the example</summary>

```java id="lens-full"
package vf.ch29;

import java.util.ArrayList;
import java.util.List;
import java.util.Objects;
import java.util.function.BiFunction;
import java.util.function.Function;
import java.util.function.UnaryOperator;

/** A first-class getter and "setter" for a part A of a whole S. */
public record Lens<S, A>(Function<S, A> getter,
                         BiFunction<S, A, S> setter) {

    public Lens {
        Objects.requireNonNull(getter);
        Objects.requireNonNull(setter);
    }

    public static <S, A> Lens<S, A> of(Function<S, A> getter,
                                       BiFunction<S, A, S> setter) {
        return new Lens<>(getter, setter);
    }

    public A get(S whole) {
        return getter.apply(whole);
    }

    public S set(S whole, A part) {
        return setter.apply(whole, part);
    }

    public S modify(S whole, UnaryOperator<A> change) {
        return set(whole, change.apply(get(whole)));
    }

    /** Focuses first on A, then, inside A, on B. */
    public <B> Lens<S, B> andThen(Lens<A, B> inner) {
        return new Lens<>(
                whole -> inner.get(get(whole)),
                (whole, b) -> modify(whole, a -> inner.set(a, b)));
    }

    /** Focuses on element i of a list; the list must be long enough. */
    public static <T> Lens<List<T>, T> index(int i) {
        return new Lens<>(
                list -> list.get(i),
                (list, t) -> {
                    var copy = new ArrayList<>(list);
                    copy.set(i, t);
                    return List.copyOf(copy);
                });
    }
}
```

```java id="hrlenses-full"
package vf.ch29;

import java.util.List;

/** Lenses for the records of this chapter. */
public final class HrLenses {

    private HrLenses() {
    }

    public static final Lens<Department, Employee> MANAGER =
            Lens.of(Department::manager, Department::withManager);

    public static final Lens<Department, List<Employee>> STAFF =
            Lens.of(Department::staff, Department::withStaff);

    public static final Lens<Employee, Address> ADDRESS =
            Lens.of(Employee::address, Employee::withAddress);

    public static final Lens<Employee, Integer> SALARY =
            Lens.of(Employee::salary, Employee::withSalary);

    public static final Lens<Address, String> CITY =
            Lens.of(Address::city, Address::withCity);

    public static final Lens<Department, String> MANAGER_CITY =
            MANAGER.andThen(ADDRESS).andThen(CITY);
}
```

</details>

Lenses need not stop at records. `Lens.index(i)` focuses on one element of a list. It reads with `get(i)` and writes by copying the list into an `ArrayList`, replacing one element and freezing the result with `List.copyOf`. Each set therefore copies the whole list, which is fine for a list of staff and wrong inside a loop over a long list. The index lens is also partial: for an index past the end of the list, both reading and writing throw `IndexOutOfBoundsException`. With it, "the salary of the second member of staff" is a composition of three lenses, and a raise is one call to `modify`:

```java id="lensdemo-use"
        System.out.println(MANAGER_CITY.get(research));
        Department moved = MANAGER_CITY.set(research, "Lyon");
        System.out.println(moved.manager().address());

        var secondSalary = STAFF.andThen(Lens.index(1)).andThen(SALARY);
        Department raised = secondSalary.modify(research, s -> s + 500);
        System.out.println(secondSalary.get(research) + " -> "
                           + secondSalary.get(raised));
```

The program prints Paris, then the moved manager's address with the city Lyon, and then `6400 -> 6900`: Grace, at index 1, earned 6400 and gets $6400 + 500 = 6900$ in the new department, while `research` itself still says 6400.

<details><summary>The full LensDemo program and its output</summary>

```java id="lensdemo-full"
package vf.ch29;

import static vf.ch29.HrLenses.ADDRESS;
import static vf.ch29.HrLenses.CITY;
import static vf.ch29.HrLenses.MANAGER_CITY;
import static vf.ch29.HrLenses.SALARY;
import static vf.ch29.HrLenses.STAFF;

public class LensDemo {

    public static void main(String[] args) {
        Department research = Sample.research();
        System.out.println(MANAGER_CITY.get(research));
        Department moved = MANAGER_CITY.set(research, "Lyon");
        System.out.println(moved.manager().address());

        var secondSalary = STAFF.andThen(Lens.index(1)).andThen(SALARY);
        Department raised = secondSalary.modify(research, s -> s + 500);
        System.out.println(secondSalary.get(research) + " -> "
                           + secondSalary.get(raised));

        var address = ADDRESS.get(research.manager());
        var set = CITY.set(address, " Lyon ");      // normalized by
        System.out.println("[" + CITY.get(set) + "]");  // the record
    }
}
```

```text id="lensdemo-out" output-of="lensdemo"
Paris
Address[street=12 Rue Mercière, city=Lyon, zip=75002]
6400 -> 6900
[Lyon]
```

</details>

<Quiz id="q4" />

### The lens laws {#laws}

A pair of functions is not automatically a good lens. You expect a lens to behave like a field: reading what you have just written gives it back, and writing twice is the same as writing once. Three laws make that precise:

- **Get-set.** Setting what you got changes nothing: `set(s, get(s))` equals `s`.
- **Set-get.** You get back what you set: `get(set(s, a))` equals `a`.
- **Set-set.** The second set wins: `set(set(s, a), b)` equals `set(s, b)`.

Laws like these are what property-based tests are for. Such a test states a property for all inputs, and a library such as jqwik generates hundreds of random inputs and looks for one that breaks it; [testing modern Java](/testing-functional-java#jqwik) covers the technique. With a generator for random departments, the three laws of `MANAGER_CITY` become three short properties:

<details><summary>The three laws as jqwik properties</summary>

```java id="laws"
    static final Lens<Department, String> LENS = HrLenses.MANAGER_CITY;

    @Property
    void getSet(@ForAll("departments") Department d) {
        assertThat(LENS.set(d, LENS.get(d))).isEqualTo(d);
    }

    @Property
    void setGet(@ForAll("departments") Department d,
                @ForAll("words") String city) {
        assertThat(LENS.get(LENS.set(d, city))).isEqualTo(city);
    }

    @Property
    void setSet(@ForAll("departments") Department d,
                @ForAll("words") String c1,
                @ForAll("words") String c2) {
        assertThat(LENS.set(LENS.set(d, c1), c2))
                .isEqualTo(LENS.set(d, c2));
    }
```

</details>

The properties pass, for `MANAGER_CITY` and for the indexed salary lens. The `words` generator that feeds these properties produces city names of one to twelve letters, with no spaces. Give the lens a city with spaces around it, and set-get fails, because `Address` strips its components in the constructor. The last lines of `LensDemo` set the city `" Lyon "` and read back `[Lyon]`, without the spaces.

That is a property of the record, and the lens is not at fault. Normalization means that some values you might set are not values the record can hold. Get-set and set-set still hold, since a value read from a record is already normal and the second set replaces the first either way. A lens through a normalizing constructor obeys set-get only for values that are already normal. A setter that rejects values obeys the laws only for the values it accepts: setting a blank city, or a negative salary through `SALARY`, throws `IllegalArgumentException` instead of returning a record. Know which of your lenses have such restrictions, and say so in their documentation.

> [!DEEPER] Going deeper
> The laws come from research on bidirectional programming, where a "get" computes a view of some data and a "putback" pushes an edited view back into the data; Foster and his coauthors stated them for their lens combinators in 2005. Two more facts follow from the definition in this chapter. The identity lens, with getter `s -> s` and setter `(s, a) -> a`, is a neutral element: `identity().andThen(l)` behaves like `l`. And `andThen` is associative, so the grouping of `MANAGER.andThen(ADDRESS).andThen(CITY)` does not matter. Do you need a library? The `Lens` record is a few dozen lines, and a lens per component is one more line. Libraries add generated lenses, usually through an annotation processor, and the larger family of optics described at the end of this chapter. Weigh that convenience against an extra build-time dependency.

<Quiz id="q5" />

## Derived record creation, a candidate feature {#derived}

The Java language designers know that withers are boilerplate, and they have proposed a language feature to replace them. JEP 468, Derived Record Creation, describes an expression that creates a new record from an existing one, naming only the components that change. In the JEP's syntax, the relocation of an address reads `home with { city = "Lyon"; }`.

The JEP defines the expression precisely. The expression on the left must have a record type, and the block on the right is called the transformation block. Before the block runs, a local variable is declared for each component of the record, with the component's name and type, and initialized by calling that component's accessor on the original record. The block runs and may assign any of these variables. Then a new record is created as if by `new`, with the variables as arguments in the order of the record header. Because that calls the canonical constructor, the compact constructor runs and the result is validated like any other record. A few rules complete the picture: if the original record is `null`, the expression throws `NullPointerException`; the block may not `return`, nor `break`, `continue` or `yield` out of the expression; and the expression is not a statement, so a `with` expression whose result is thrown away does not compile.

The JEP's examples show what the feature would solve. A block may update several components at once, as in `p with { x *= 2; y *= 2; }`, which removes the coupled-component problem of `DateRange`. `with` expressions may be nested inside the block to update nested records, which covers the relocation of a manager. And inside a record's own methods, `this with { im = -im; }` returns a changed copy of the current record.

Status in Java 25: JEP 468 is a candidate, a proposal on the OpenJDK backlog that no release targets. Java 25 does not contain it, either as a final feature or as a preview feature. `javac` from Java 25 reads `with` as an ordinary identifier, so the line fails to parse: after `Address moved = home` it expects a semicolon, and it reports three syntax errors for the one line. Adding `--enable-preview` changes nothing.

<details><summary>The with expression and what javac says about it</summary>

```java id="withexpr"
package vf.ch29;

public class WithExpression {

    static Address move(Address home) {
        Address moved = home with { city = "Lyon"; };   // JEP 468
        return moved;
    }
}
```

```text id="withexpr-err" output-of="withexpression"
WithExpression.java:8: error: ';' expected
        Address moved = home with { city = "Lyon"; };   // JEP 468
                            ^
WithExpression.java:8: error: not a statement
        Address moved = home with { city = "Lyon"; };   // JEP 468
                             ^
WithExpression.java:8: error: ';' expected
        Address moved = home with { city = "Lyon"; };   // JEP 468
                                 ^
```

</details>

Because the JEP is still a candidate, its syntax and meaning may change before it is delivered, if it is delivered at all. Until then, write withers for the components that change, use builders for records with many components, and use lenses when updates are deeply nested. None of these becomes wrong if `with` expressions arrive; they will only become shorter. The [road ahead](/java-road-ahead#amber) chapter returns to this and other proposals.

<Quiz id="q6" />

## Optics in one page {#optics}

A lens focuses on a part that is always there: every employee has an address. Sum types have parts that are there only sometimes. A `Payment` is either a `Card` with a number or `Cash` without one, so "the card number of a payment" may not exist. The optic for that case is a **prism**: a function `preview` that tries to extract the part and returns an `Optional`, and a function `review` that builds a whole from a part. `Optional` is a container that holds one value or none; [the next chapter](/optional-done-right) is devoted to it.

`Prism.modify` previews the whole, and if the part is there it changes the part and reviews it into a new whole; otherwise it returns the whole unchanged. Here `Payment` is a [sealed interface](/sealed-types#records) with just two records, smaller than the payment models of the pattern-matching chapters. Its prism `CARD` uses the record pattern `instanceof Card(var n)` ([record patterns](/record-and-unnamed-patterns#record-patterns), Java 21) to preview and the constructor reference `Card::new` to review.

<details><summary>Prism, Payment and the masking demo</summary>

```java id="prism"
/** Focuses on one alternative A of a sum type S, if it is there. */
public record Prism<S, A>(Function<S, Optional<A>> preview,
                          Function<A, S> review) {

    public S modify(S whole, UnaryOperator<A> change) {
        return preview.apply(whole)
                .map(a -> review.apply(change.apply(a)))
                .orElse(whole);
    }
}
```

```java id="payment"
public sealed interface Payment {
    record Card(String number) implements Payment { }
    record Cash() implements Payment { }

    Prism<Payment, String> CARD = new Prism<>(
            p -> p instanceof Card(var n) ? Optional.of(n)
                                          : Optional.empty(),
            Card::new);
}
```

```java id="prismdemo-full"
package vf.ch29;

import java.util.function.UnaryOperator;

public class PrismDemo {

    public static void main(String[] args) {
        UnaryOperator<String> mask = n -> "*".repeat(n.length() - 4)
                + n.substring(n.length() - 4);
        System.out.println(Payment.CARD.modify(
                new Payment.Card("4111111111111111"), mask));
        System.out.println(
                Payment.CARD.modify(new Payment.Cash(), mask));
    }
}
```

```text id="prism-out" output-of="prismdemo"
Card[number=************1111]
Cash[]
```

</details>

The demo masks a card number, keeping only the last four digits. Through the prism, the test card number of 16 digits becomes twelve stars followed by `1111`, and a `Cash` payment comes back as it was. The masking function itself assumes at least four characters: for a shorter number, `repeat` receives a negative count and throws `IllegalArgumentException`.

Lenses and prisms are the two basic optics, and they match the two halves of the [algebra of types](/algebraic-data-types): a lens focuses on one factor of a product, a prism on one alternative of a sum. The family has further members (Figure 4). An **iso** converts losslessly between two representations of the same data, such as a record and a pair of its components. A **traversal** focuses on many parts at once, such as every salary in a department, and generalizes `List.replaceAll`. An **optional**, also called an affine traversal, focuses on at most one part; a lens followed by a prism gives one, such as the card number of an order's payment. Any two of these five optics compose, and the result is the most specific kind that covers both: two lenses give a lens, two prisms give a prism, and a lens with a prism gives an optional. Each kind obeys laws in the style of the lens laws. In Haskell and Scala, optics come as libraries, and their laws connect them to the [functors](/monoids-functors-monads#functors) of a later chapter.

![Five boxes. Top left: Lens, one part that is always there, a factor of a product. Top right: Prism, one part that may be there, an alternative of a sum. Arrows from both lead to a middle box: Optional, a lens then a prism, at most one part. Bottom left: Traversal, many parts at once. Bottom right: Iso, the same data in two shapes.](figures/optics-family.svg)
*Figure 4. The basic optics and how a lens and a prism compose into an optional.*

> [!DEEPER] Going deeper
> Prisms have laws too. Reviewing a part and previewing it again gives the part back: `preview(review(a))` is `Optional.of(a)`. And when `preview(s)` gives some part `a`, then `review(a)` rebuilds `s`. `CARD` obeys both, because `Card` stores its number unchanged. A prism through a normalizing record would break the first law in the same way that `Address` breaks set-get.

<Quiz id="q7" />

## Choosing an update technique {#choosing}

| Technique | Good for | Watch out for |
|---|---|---|
| Constructor | records with few components | swapped arguments of the same type |
| Withers | one or two components at a time, `java.time`-style APIs | invariants spanning components; written by hand |
| Named update | coupled components, such as `shiftedBy` | one method per kind of change |
| Builder, `toBuilder` | many or optional components, step-by-step assembly | mutable, so keep it local; validation only in `build` |
| Lens | deep or repeated paths, updates inside lists | laws fail for normalizing or rejecting setters |
| Prism | one alternative of a sum type | leaves the other alternatives unchanged |
| `with` expression | all of the above, if it arrives | a candidate JEP, absent from Java 25 |

## A last exercise: moving everyone {#exercise}

**Problem.** Using the lenses of this chapter, write `relocateAll(Department d, String city)`, which moves the manager and every member of staff to `city`. Which part of the job is something a single lens cannot express, and why?

> [!SOLUTION] Show solution
> 1. The manager is one part that is always there, so `MANAGER_CITY.set(d, city)` moves her.
> 2. The staff are many parts. A lens focuses on exactly one part, so "the city of every member of staff" is a traversal. Without a traversal type, use the `STAFF` lens on the whole list and map over it: define `EMP_CITY` as `ADDRESS.andThen(CITY)`, then call `STAFF.modify(d, staff -> ...)` with a function that streams the list, maps each employee with `e -> EMP_CITY.set(e, city)` and collects with `toList()`.
> 3. Apply the two steps one after the other. Their order does not matter, because the two lenses focus on disjoint parts of the department, the manager and the staff list.
> 4. Validation comes for free: a blank `city` throws `IllegalArgumentException` from the `Address` constructor in the first step, and the department's constructor copies the new staff list with `List.copyOf`, so the result is as immutable as the input.
