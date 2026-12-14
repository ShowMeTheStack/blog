---
title: "Generics: Type Parameters, Bounds, Wildcards and Erasure"
slug: "generics-in-java"
date: "2024-11-26T10:03:45.701Z"
updated: "2026-12-14"
description: "Generics let one class or method work for many types while the compiler checks every use. This chapter covers generic classes and methods, inference, bounds, why a List<Integer> is not a List<Number>, wildcards and PECS, and what erasure leaves at run time."
tags: [java, generics, type-parameters, wildcards, pecs, type-erasure, variance, bounded-types]
series: "Java"
series_order: 23
teaches: [raw-types-and-casts, generic-classes, generic-methods, diamond-and-type-inference, bounded-type-parameters, multiple-bounds, invariance, array-covariance-arraystoreexception, wildcards-extends-super, pecs, type-erasure, reifiable-types, generic-array-creation, parametric-polymorphism]
mentions: [wrapper-classes-and-autoboxing, lambda-expressions, functional-interface, method-references, static-nested-classes, comparable-and-comparator, var-with-diamond-and-anonymous-types, type-witnesses, recursive-type-bounds, reading-jdk-generic-signatures, heap-pollution, bridge-methods, wildcard-capture, reflection-and-generic-signatures]
prerequisites: [lambda-expressions, functional-interface, wrapper-classes-and-autoboxing, static-nested-classes]
merged_from: [generics-in-java]
---

A list that can hold anything gives no guarantee about what comes out of it. Before generics, every Java collection worked that way: it stored `Object` references, and the code that read an element had to cast it back to the type it hoped was there. A wrong guess compiled without complaint and failed later, at run time, often far from the line that put the wrong object in.

Generics, added in Java 5 in 2004, let a class or method take a type as a parameter. A `List<String>` is a list whose element type is `String`, and the compiler checks every `add` and every `get` against that type. The same `ArrayList` code serves strings, integers and books, and the compiler still catches each misuse. Writing code once so that it works uniformly for every type is called **parametric polymorphism**. It sits beside the two kinds you already know: overriding, where a subclass replaces a method, and overloading, where several methods share a name.

This chapter builds generics from the ground up: generic classes and methods, type inference, bounds, the subtyping rules that most newcomers find surprising (why a `List<Integer>` is not a `List<Number>`), wildcards and the PECS rule for choosing them, and erasure, which explains what generics can and cannot do at run time.

**Prerequisites:** [wrapper classes and autoboxing](/basics-of-java-for-c-programmers#boxing), [static nested classes](/packages-nested-classes-and-access-control-in-java#nested), and lambdas with [functional interfaces](/java-functional-interfaces), since several examples pass a `Function` or a `Predicate`.

## Raw types and casts {#raw-types}

Here is the problem generics solve, in the form Java code had before them. A list of borrower names receives a catalog number by mistake:

```java title="RawNames.java"
import java.util.ArrayList;
import java.util.List;

public class RawNames {
    public static void main(String[] args) {
        List names = new ArrayList();          // raw type: holds Objects
        names.add("Asha");
        names.add("Ravi");
        names.add(101);                        // a catalog number, by mistake
        try {
            for (Object item : names) {
                String name = (String) item;   // the cast is only a promise
                System.out.println(name.toUpperCase());
            }
        } catch (ClassCastException e) {
            System.out.println("ClassCastException: " + e.getMessage());
        }
    }
}
```

The program compiles. It prints ASHA and RAVI, and then the cast of the third element throws a `ClassCastException`, because an `Integer` is not a `String`. The bug is the `add(101)`, but the failure appears at the cast, which in a large program may be in another class written by someone else. C programmers know the same pattern from containers of `void *`, where [the caller casts back](/function-pointers-are-easy) and nothing checks the cast.

A **raw type** is the name of a generic type used without type arguments: `List` instead of `List<String>`. Raw types exist only so that code written before Java 5 still compiles. The compiler knows that a raw `add` skips its checks and says so with an **unchecked warning**. By default it prints a two-line note; with `-Xlint:unchecked` it names every unchecked call. The warning comes from using the raw type, and it disappears as soon as the list gets a type argument.

With a type argument the mistake becomes a compile error at the line that makes it. After `List<String> names = new ArrayList<>();` the call `names.add(101)` is rejected with "incompatible types: int cannot be converted to String", and the loop can declare `String name` directly, with no cast.

<details><summary>The output, the unchecked warnings and the compile error</summary>

```text output-of="RawNames"
ASHA
RAVI
ClassCastException: class java.lang.Integer cannot be cast to class java.lang.String (java.lang.Integer and java.lang.String are in module java.base of loader 'bootstrap')
```

```java title="GenericNames.java"
import java.util.ArrayList;
import java.util.List;

public class GenericNames {
    public static void main(String[] args) {
        List<String> names = new ArrayList<>();
        names.add("Asha");
        names.add("Ravi");
        names.add(101);                        // rejected by the compiler
        for (String name : names) {
            System.out.println(name.toUpperCase());
        }
    }
}
```

```console output-of="raw_lint"
$ javac -Xlint:unchecked RawNames.java
RawNames.java:7: warning: [unchecked] unchecked call to add(E) as a member of the raw type List
        names.add("Asha");
                 ^
  where E is a type-variable:
    E extends Object declared in interface List
RawNames.java:8: warning: [unchecked] unchecked call to add(E) as a member of the raw type List
        names.add("Ravi");
                 ^
  where E is a type-variable:
    E extends Object declared in interface List
RawNames.java:9: warning: [unchecked] unchecked call to add(E) as a member of the raw type List
        names.add(101);                        // a catalog number, by mistake
                 ^
  where E is a type-variable:
    E extends Object declared in interface List
3 warnings
$ javac GenericNames.java
GenericNames.java:9: error: incompatible types: int cannot be converted to String
        names.add(101);                        // rejected by the compiler
                  ^
Note: Some messages have been simplified; recompile with -Xdiags:verbose to get full output
1 error
```

</details>

> [!DEEPER] Going deeper
> A raw type switches off generics for everything reached through it, including members that have nothing to do with the missing type argument. If a class `Shelf<T>` has a method `List<String> names()`, then on a raw `Shelf` that method returns a raw `List`, and `String s = raw.names().get(0)` no longer compiles without a cast. Raw types are also how pre-generic and generic code meet: a `List<String>` can be passed where a raw `List` is expected, and the reverse direction compiles with an unchecked warning. New code has no reason to write a raw type. The one place where the bare name is still required is a class literal such as `List.class`.

<Quiz id="q1" />

## Generic classes and generic methods {#generic-classes}

A **generic class** declares one or more **type parameters** in angle brackets after its name. Inside the class, a type parameter is used like any other type. The program below declares a one-slot `Box<T>` and a generic method `swap`:

```java title="BoxAndSwap.java"
import java.util.Arrays;

class Box<T> {                                  // T: the class's type parameter
    private T content;
    void set(T content) { this.content = content; }
    T get() { return content; }
}

public class BoxAndSwap {
    static <T> void swap(T[] items, int i, int j) {   // T: this method's own
        T held = items[i];
        items[i] = items[j];
        items[j] = held;
    }

    public static void main(String[] args) {
        Box<String> title = new Box<>();
        title.set("Dune");
        Box<Integer> copies = new Box<>();
        copies.set(3);                          // 3 is boxed to an Integer
        System.out.println(title.get().toUpperCase() + " " + (copies.get() + 2));

        String[] shelf = {"Dune", "Emma", "Ulysses"};
        swap(shelf, 0, 2);
        System.out.println(Arrays.toString(shelf));
    }
}
```

The program prints `DUNE 5` and `[Ulysses, Emma, Dune]`. `title.get()` has type `String`, so `toUpperCase()` needs no cast, and `copies.get() + 2` unboxes the stored `Integer` 3 and adds 2.

The vocabulary matters in interviews. In `class Box<T>`, `T` is a **type parameter**. `Box<String>` is a **parameterized type**, and `String` is its **type argument**. One class, compiled once, serves every parameterization. The usual names are single capital letters: `T` for a type, `E` for an element, `K` and `V` for a key and a value, `R` for a result.

Type arguments must be reference types. `Box<int>` does not compile; you write `Box<Integer>` and let [autoboxing](/basics-of-java-for-c-programmers#boxing) convert between `int` and `Integer`, as `copies.set(3)` does. For the same reason `swap` accepts an `Integer[]` but rejects an `int[]`. Since the class is shared by every parameterization, its static members cannot mention `T`: a field `static T shared` does not compile, because there is only one such field for `Box<String>` and `Box<Integer>` together.

A class may have several type parameters, as in `HashMap<K, V>`, and interfaces can be generic in the same way, as in an `interface Pair<K, V>`. A class that implements a generic interface either passes its own parameters on, as in `class Entry<K, V> implements Pair<K, V>`, or fixes them, as a class `Score` does when it implements `Pair<String, Integer>`. You have already used generic interfaces: `Function<T, R>`, `Predicate<T>` and `Comparable<T>` are all declared this way. Enums cannot be generic: `enum Kind<T>` does not compile, although an enum may implement a parameterized interface such as `Supplier<String>`. Annotation interfaces cannot declare type parameters either, and the erasure section explains why exception classes cannot.

A **generic method** declares its own type parameters in angle brackets before the return type, as `swap` above does with `<T>` between `static` and `void`. That `T` belongs to the method alone, is chosen afresh at every call, and has nothing to do with the `T` of `Box`. A static method cannot use the type parameter of its class, so a static utility that needs one declares it this way. Instance methods can be generic too, and a constructor can declare type parameters of its own, although that is rare.

## Type inference and the diamond {#inference}

You rarely write the type arguments of a generic method call. The compiler **infers** them from the arguments, and also from the **target type**, the type the result is assigned to or passed to. Here are three small generic methods and five calls to them. The calls and the last statement run inside `main`:

```java id="gm"
    static <T> T firstOr(List<T> items, T fallback) {
        return items.isEmpty() ? fallback : items.get(0);
    }

    static <T> Predicate<T> not(Predicate<T> p) {
        return x -> !p.test(x);
    }

    static <A, B, C> Function<A, C> pipe(Function<A, B> f,
                                         Function<B, C> g) {
        return a -> g.apply(f.apply(a));
    }

        String s = firstOr(List.of("x", "y"), "none");   // T = String
        Integer n = firstOr(List.of(), 0);              // T = Integer
        List<String> empty = Collections.emptyList(); // from target
        Predicate<String> blank = not(String::isEmpty);   // T = String
        Function<String, Integer> len = pipe(String::strip,
                                             String::length);
        System.out.println(s + " " + n + " " + empty + " "
                + blank.test("") + " " + len.apply("  four  "));
```

Each line uses a different source of information. In the first call both arguments are strings, so `T` is `String`. In the second the empty list says nothing, but the fallback `0` makes `T` an `Integer`. `Collections.emptyList()` has no arguments at all, so its `T` comes entirely from the variable it is assigned to. In the last two calls the method references have no type of their own, so the compiler infers the method's type parameters and the references' types together. The last statement prints the five results on one line, testing `blank` on the empty string: `x 0 [] false 4`. The last value is the length of `"  four  "` after `strip` removes the spaces.

<details><summary>Output</summary>

```text id="gm-out" output-of="generic-methods"
x 0 [] false 4
```

</details>

When inference needs help, a **type witness** names the type arguments explicitly, written before the method name: `Collections.<String>emptyList()`. Cases where inference picks the wrong type, and the witness is the cure, are in [Generics in depth](/generics-in-depth#witnesses).

The **diamond** `<>` applies the same idea to constructors. Since Java 7, `List<String> names = new ArrayList<>();` takes the type argument from the declared type, so it is written once. Since Java 9 the diamond also works with anonymous classes, as in `new Comparator<>() { ... }`. The diamond needs a target to infer from. With `var list = new ArrayList<>();` there is none, and the compiler settles on `ArrayList<Object>`, which [var with the diamond](/var-type-inference#diamond) shows in detail.

<Quiz id="q2" />

## Bounded type parameters {#bounds}

Inside `swap`, a `T` can only be moved around, because the compiler knows nothing about it except that it is some `Object`. To call `compareTo` on a `T`, the method must promise that every `T` has one. An **upper bound** makes that promise: `<T extends Comparable<T>>` accepts only types that implement `Comparable<T>`, the interface whose `compareTo` returns a negative number, zero or a positive number ([Comparable and Comparator](/collections-in-java#comparing)). In a bound, `extends` means "extends or implements", for classes and interfaces alike.

A type parameter can have several bounds, joined with `&`. At most one of them may be a class, and the class must come first: `<T extends Number & Comparable<T>>` compiles, and the same bounds in the other order do not. The program below uses one bound and then two:

```java title="Bounds.java"
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public class Bounds {
    static <T extends Comparable<T>> T max(List<T> items) {
        T best = items.get(0);
        for (T item : items) {
            if (item.compareTo(best) > 0) best = item;   // compareTo needs the bound
        }
        return best;
    }

    static <T extends Number & Comparable<T>> double median(List<T> values) {
        List<T> sorted = new ArrayList<>(values);
        Collections.sort(sorted);                       // uses Comparable
        int n = sorted.size();
        double upper = sorted.get(n / 2).doubleValue();  // uses Number
        double lower = sorted.get((n - 1) / 2).doubleValue();
        return (lower + upper) / 2;
    }

    public static void main(String[] args) {
        System.out.println(max(List.of(3, 8, 5)) + " " + max(List.of("pear", "fig", "plum")));
        System.out.println(median(List.of(7, 2, 9, 4)) + " " + median(List.of(2.5, 1.5, 9.0)));
    }
}
```

It prints `8 plum` and then `5.5 2.5`. The same `max` finds the largest `Integer` and the alphabetically last `String`, because both classes implement `Comparable` of themselves. `median` needs both bounds: `Comparable` for sorting and `Number` for `doubleValue()`. It sorts a copy, so the caller's list is left alone and an unmodifiable list from `List.of` works. For the values 7, 2, 9 and 4 the sorted copy is 2, 4, 7, 9, the two middle values are 4 and 7, and the median is

$$
\frac{4 + 7}{2} = 5.5.
$$

For an odd count, `n / 2` and `(n - 1) / 2` name the same index, so the median of 2.5, 1.5 and 9.0 is the middle value 2.5. On an empty list, both methods throw an `IndexOutOfBoundsException` from `get(0)`.

Only type parameters have upper bounds of this kind. There is no `<T super Integer>`; a lower bound exists only for wildcards, which come two sections later.

<details><summary>Output</summary>

```text output-of="Bounds"
8 plum
5.5 2.5
```

</details>

> [!DEEPER] Going deeper
> The bound `<T extends Comparable<T>>` is too strict for some classes. `LocalDate` implements `Comparable<ChronoLocalDate>`, which it shares with the dates of other calendar systems, and it does not implement `Comparable<LocalDate>`. So `max` above rejects a `List<LocalDate>`: the compiler reports that `T` would have to be both `ChronoLocalDate` and `LocalDate`. The fix is the bound the JDK itself uses, `<T extends Comparable<? super T>>`, which accepts any `T` that can be compared with `T` or with one of its supertypes. The `? super` part is a wildcard (the next sections), and bounds that mention the variable they bound are the subject of [Generics in depth](/generics-in-depth#recursive-bounds).

<Quiz id="q3" />

## Invariance and array covariance {#variance}

An `Integer` is a `Number`. Is a list of `Integer`s a list of `Number`s? Java gives different answers for arrays and for generic types, and the difference explains the rest of the chapter.

Arrays say yes: an `Integer[]` can be assigned to a `Number[]` variable. Arrays are **covariant**, which means the array types follow the subtyping of their element types. The price is a check at run time:

```java id="variance-arrays"
        Integer[] ints = {1, 2, 3};
        Number[] numbers = ints;            // arrays are covariant
        try {
            numbers[0] = 3.14;          // compiles; fails at run time
        } catch (ArrayStoreException e) {
            System.out.println("ArrayStoreException: "
                    + e.getMessage());
        }
```

The store compiles, because the static type is `Number[]` and `3.14` is a `Double`, which is a `Number`. It fails when it runs and prints `ArrayStoreException: java.lang.Double`, because the actual array object was created as an `Integer[]`. Every array knows its element type at run time, and the JVM checks every store into it.

Generic types say no. A `List<Integer>` is not a `List<Number>`, and the compiler refuses `List<Number> numbers = ints;` outright with "incompatible types". Generic types are **invariant**: `List<A>` and `List<B>` are unrelated unless `A` and `B` are the same type, whatever the relation between `A` and `B`. That is what makes generics safe. If the assignment were allowed, the next line could call `numbers.add(3.14)` and put a `Double` into a list of `Integer`s. Unlike an array, a generic list cannot catch that at run time, because it does not know its element type (the reason is erasure, later in this chapter). So the compiler forbids the assignment instead.

The same rule answers a classic interview question. A `List<String>` cannot be passed to a parameter of type `List<Object>`, even though every `String` is an `Object`, because the method could add an `Integer` to it.

![Two panels. Top: Integer[] is a subtype of Number[], which is a subtype of Object[]; the assignment compiles and a wrong store throws ArrayStoreException at run time. Bottom: List<Integer>, List<Number> and List<Object> have no subtype relation with one another. List<Integer> and List<Number> are both subtypes of List<? extends Number>. List<Integer>, List<Number> and List<Object> are all subtypes of List<? super Integer>.](figures/variance.svg)

*Figure 1. Arrays are covariant and checked at run time. Parameterized types are invariant; wildcard types are the common supertypes that bring the flexibility back.*

<details><summary>The rejected assignment, the compiler's message and the program's output</summary>

```java id="invariant"
        List<Integer> ints = new ArrayList<>();
        List<Number> numbers = ints;       // if this compiled...
        numbers.add(3.14);             // ...ints would hold a Double
```

```text id="invariant-err" output-of="invariant-lists"
InvariantLists.java:12: error: incompatible types: List<Integer> cannot be converted to List<Number>
        List<Number> numbers = ints;       // if this compiled...
                               ^
```

```text id="variance-out" output-of="variance"
ArrayStoreException: java.lang.Double
1 [1, 2, 3, 4]
```

</details>

Three words describe these relations. A generic type is **covariant** if `Integer` being a subtype of `Number` makes `G<Integer>` a subtype of `G<Number>`, **contravariant** if it makes `G<Number>` a subtype of `G<Integer>`, and **invariant** if neither holds. Java arrays are covariant, Java generic types are invariant, and wildcards let you ask for covariance or contravariance at the place where you need it.

<Quiz id="q4" />

## Wildcards: ? extends, ? super and ? {#wildcards}

Invariance is safe but rigid. A method that sums a list of numbers should accept a `List<Integer>` and a `List<Double>`, and a method that adds integers to a list should accept a `List<Integer>`, a `List<Number>` or a `List<Object>`. A **wildcard**, written `?`, stands for one unknown type, and a bound on the wildcard says what is known about it. The program below uses all three forms:

```java title="WildcardRules.java"
import java.util.ArrayList;
import java.util.List;

public class WildcardRules {
    static void show(List<?> items) {                     // some unknown type
        for (Object item : items) System.out.print(item + ";");
        System.out.println();
    }

    static double sum(List<? extends Number> numbers) {   // reads Numbers
        double total = 0;
        for (Number n : numbers) total += n.doubleValue();
        return total;
    }

    static void addTwo(List<? super Integer> shelf) {     // writes Integers
        shelf.add(101); shelf.add(102);
    }

    public static void main(String[] args) {
        List<Integer> ids = new ArrayList<>(List.of(7, 8));
        List<Object> things = new ArrayList<>(List.of("pen"));
        addTwo(ids);
        addTwo(things);
        show(ids);
        show(things);
        System.out.println(sum(ids) + " " + sum(List.of(1.5, 2.5)));
    }
}
```

<details><summary>Output</summary>

```text output-of="WildcardRules"
7;8;101;102;
pen;101;102;
218.0 4.0
```

</details>

**`? extends Number`** means "some subtype of `Number`, I do not know which". Every element is at least a `Number`, so reading `Number`s is safe, and `sum` accepts both a `List<Integer>` and a `List<Double>`. Adding is not safe: the list might be a `List<Double>`, so `numbers.add(1)` does not compile. The only value you can add is `null`, which belongs to every reference type. Such a list is not read-only, though. `remove`, `clear` and `add(null)` all compile, because they never put a new `Number` into the list.

**`? super Integer`** means "some supertype of `Integer`", such as `Integer`, `Number` or `Object`, or an interface that `Integer` implements, such as `Comparable<Integer>`. Whichever it is, an `Integer` fits, so `addTwo` can add 101 and 102 to `ids` and to `things`. Reading is the weak side: an element is known only to be an `Object`, so `Integer i = shelf.get(0)` does not compile.

**`?`** on its own, the unbounded wildcard, is short for `? extends Object`. `show` can read every element as an `Object` and accepts a list of anything, but it cannot add anything except `null`.

The output confirms it: `ids` grows from 7 and 8 to 7, 8, 101, 102, and its sum is 218.0, while `things` holds `pen` followed by the same two numbers. All lists here are `ArrayList` copies. A list from `List.of` is unmodifiable and throws an `UnsupportedOperationException` on any `add`, including `add(null)`, whatever its declared type says.

A wildcard type is a supertype of the parameterized types it covers. `List<Integer>` and `List<Double>` are both subtypes of `List<? extends Number>`, which is why the calls compile (Figure 1).

<details><summary>What a ? extends list still lets you change</summary>

```java title="ExtendsView.java"
import java.util.ArrayList;
import java.util.List;

public class ExtendsView {
    public static void main(String[] args) {
        List<Integer> ids = new ArrayList<>(List.of(7, 8, 9));
        List<? extends Number> view = ids;
        // view.add(10);                    // does not compile: add(capture of ? extends Number)
        view.add(null);                     // compiles: null belongs to every type
        view.remove(Integer.valueOf(7));    // compiles: remove takes an Object
        System.out.println(ids);
        view.clear();                       // compiles
        System.out.println(ids.size());

        List<Integer> fixed = List.of(1, 2);
        List<? extends Number> numbers = fixed;
        try {
            numbers.add(null);              // compiles, but List.of lists refuse changes
        } catch (UnsupportedOperationException e) {
            System.out.println("UnsupportedOperationException");
        }
    }
}
```

```text output-of="ExtendsView"
[8, 9, null]
0
UnsupportedOperationException
```

</details>

**`List<Object>`, `List<?>` and raw `List`.** These three look alike and behave differently, which makes them a favourite interview question.

| Parameter type | Accepts a `List<String>`? | `add("x")` inside? | Checked by the compiler? |
|---|---|---|---|
| `List<Object>` | no (invariance) | yes | yes |
| `List<?>` | yes | no, only `null` | yes |
| raw `List` | yes | yes, with an unchecked warning | no |

`List<Object>` is a list that may hold anything, so you may add anything to it, but a `List<String>` is not one. `List<?>` is a list of one unknown type, so it accepts every list and lets you add nothing. A raw `List` accepts every list and lets you add anything, which is exactly how the `Integer` got into the names in the first section.

<Quiz id="q5" />

## PECS: producer extends, consumer super {#pecs}

Joshua Bloch gave the rule for choosing a wildcard a memorable name: **producer extends, consumer super**. If a parameter produces values of type `T` for your method, declare it `? extends T`. If it consumes values of type `T` from your method, declare it `? super T`. If it does both, use plain `T`.

The standard example copies from one list to another, and the JDK's `Collections.copy` is declared the same way. A `Function<T, R>` is the other natural case: it consumes a `T` and produces an `R`, so a method that accepts a function should accept `Function<? super T, ? extends R>`.

```java id="pecs"
    static <T> void copy(List<? super T> dest, List<? extends T> src) {
        for (T item : src) {        // src produces Ts
            dest.add(item);         // dest consumes Ts
        }
    }
    static <T, R> List<R> map(List<? extends T> items,
                              Function<? super T, ? extends R> f) {
        List<R> out = new ArrayList<>();
        for (T item : items) {
            out.add(f.apply(item));
        }
        return out;
    }

        List<Object> everything = new ArrayList<>();
        copy(everything, List.of(1, 2));
        copy(everything, List.of("three"));
        System.out.println(everything);

        Function<Object, String> describe = o -> "<" + o + ">";
        List<Integer> ints = List.of(1, 2, 3);

        List<String> viaWildcards = map(ints, describe);
        List<String> viaStream = ints.stream().map(describe).toList();
```

In `copy`, `src` produces and `dest` consumes, so the method can copy `Integer`s into a `List<Number>` or a `List<Object>`, which is every combination that is actually safe. The program copies `1` and `2` and then `"three"` into one `List<Object>` and prints `[1, 2, three]`. Notice also what `T` is for: it ties the two parameters together, saying that whatever `src` produces, `dest` can consume.

![Top: copy(dest, src). src is a List<Integer>, a producer, declared List<? extends T>; it hands Integer values to the loop, which hands them to dest, a List<Number>, a consumer, declared List<? super T>. Bottom: a stream of Integer flows into a Function<Object, String>, whose input type Object is a supertype of Integer (? super T) and whose output String is a subtype of the wanted CharSequence (? extends R).](figures/pecs.svg)

*Figure 2. A producer hands out values, so any subtype will do; a consumer takes values in, so any supertype will do.*

The `map` method shows why the function's wildcards matter. With a list of `Integer`s and a function that describes any `Object`, a strict version declared with `Function<T, R>` fails to compile: the compiler needs one `T` that is both `Integer` (from the list) and `Object` (from the function), and there is none. With the wildcards, `T` is `Integer`, and a `Function<Object, String>` is acceptable because its input type is a supertype of `Integer`. The `? extends R` half helps when the caller wants a wider result. Assigning `map(ints, describe)` to a `List<CharSequence>` makes `R` equal to `CharSequence`, and the function, which produces `String`s, still fits because `String` is a subtype of `CharSequence`. The lower half of Figure 2 shows this case. The last line does the same with a stream, whose `map` is declared with exactly this parameter type; streams have [their own chapters](/do-you-know-java-streams#anatomy). Both lists are `[<1>, <2>, <3>]`.

<details><summary>The strict version, the compiler's message and the output</summary>

```java id="strict"
    static <T, R> List<R> mapStrict(List<T> items, Function<T, R> f) {
        List<R> out = new ArrayList<>();
        for (T item : items) {
            out.add(f.apply(item));
        }
        return out;
    }
```

```java id="strict-call"
        Function<Object, String> describe = o -> "<" + o + ">";
        List<Integer> ints = List.of(1, 2, 3);
        List<String> out = mapStrict(ints, describe);  // T = ?
```

```text id="strict-err" output-of="strict-map"
StrictMap.java:17: error: method mapStrict in class StrictMap cannot be applied to given types;
        List<String> out = mapStrict(ints, describe);  // T = ?
                           ^
  required: List<T>,Function<T,R>
  found:    List<Integer>,Function<Object,String>
  reason: inference variable T has incompatible equality constraints Object,Integer
  where T,R are type-variables:
    T extends Object declared in method <T,R>mapStrict(List<T>,Function<T,R>)
    R extends Object declared in method <T,R>mapStrict(List<T>,Function<T,R>)
```

```text id="pecs-out" output-of="pecs"
[1, 2, three]
[<1>, <2>, <3>] [<1>, <2>, <3>]
```

</details>

**Type parameter or wildcard?** If a type parameter appears only once in a method's signature, replace it with a wildcard. A `sum` declared with `<T extends Number>` and a parameter `List<T>` accepts exactly the same arguments as the `sum` above with its parameter `List<? extends Number>`, and the wildcard version says so with less. Keep a named type parameter when it links two things: two parameters, as in `copy`, or a parameter and the return type, as in `firstOr`.

> [!WARNING] Wildcards in return types
> Wildcards belong in parameter types. A method that returns `List<? extends Number>` forces every caller to deal with a wildcard: they cannot add to the list or pass it where a `List<Number>` is needed. Return concrete types such as `List<R>`, and accept wildcard types.

<Quiz id="q6" />

## Erasure {#erasure}

Java implements generics by **erasure**: the compiler checks the type arguments and then removes them. In the class file, each type parameter is replaced by its **erasure**, which is its first bound, or `Object` when it has none, and each parameterized type such as `List<String>` becomes plain `List`. Where generic code returns a `T` to a caller who expects a `String`, the compiler inserts the cast that you used to write by hand. The cast is still there; you no longer write it, and the compiler has proved it cannot fail as long as no unchecked warning was ignored.

![Top, the source: class Box<T> with a field T content, a method void set(T content) and a method T get(), and a caller that writes String s = title.get(). An arrow labelled "javac erases T to Object" points down to the class file: class Box with Object content, void set(Object content), Object get(), and the caller String s = (String) title.get(), where the cast was inserted by the compiler.](figures/erasure.svg)

*Figure 3. Erasure. The class file holds one `Box` with `Object` in place of `T`, and the compiler inserts the cast at each call site that needs a `String`.*

So at run time a `List<String>` and a `List<Integer>` are both simply `ArrayList`s, and a function object does not know its type arguments:

```java id="erasure"
    static <T> List<T> onlyOfType(List<?> items, Class<T> type) {
        List<T> out = new ArrayList<>();
        for (Object item : items) {
            if (type.isInstance(item)) {
                out.add(type.cast(item));
            }
        }
        return out;
    }
        Function<String, Integer> length = String::length;
        Function<Integer, Integer> negate = x -> -x;
        List<String> strings = new ArrayList<>();
        List<Integer> integers = new ArrayList<>();
        System.out.println(strings.getClass() == integers.getClass());
        System.out.println(length instanceof Function<?, ?>);
```

Both lines print `true`: the two lists share one class, and the only question `instanceof` can ask about a function is whether it is a `Function` of some kind. Generic code therefore cannot ask "is this object a `T`?" When it must, it takes a `Class<T>` object, a **type token**, which does exist at run time. `onlyOfType` uses the token's `isInstance` and `cast` methods. Given the list `1, "two", 3.0, 4, "five"`, it returns `[1, 4]` for `Integer.class` and `[two, five]` for `String.class`.

<details><summary>The output, and what the compiler wrote into Box's class file</summary>

```text id="erasure-out" output-of="erasure"
true
true
-3
[1, 4] [two, five]
```

The JDK tool `javap` ([Lambdas under the hood](/lambdas-under-the-hood#javap) teaches it) prints a class file's members; with `-s` it adds each member's descriptor, the erased type the JVM actually uses. The signature lines still show `T`, because the compiler keeps the generic declaration as metadata for the compiler and for [reflection](/generics-in-depth#reflection), but every descriptor says `Object`:

```console output-of="erasure_javap"
$ javap -s -p Box
Compiled from "BoxAndSwap.java"
class Box<T> {
  private T content;
    descriptor: Ljava/lang/Object;
  Box();
    descriptor: ()V

  void set(T);
    descriptor: (Ljava/lang/Object;)V

  T get();
    descriptor: ()Ljava/lang/Object;
}
```

</details>

**Why erasure?** When generics arrived, a great deal of existing code and every existing library used raw collections. Erasure let old and new code share the same `ArrayList` class, so a library could adopt generics without breaking the programs that called it, and old class files kept running on the new JVM. The cost is that type arguments do not exist at run time, and the following rules all come from that:

- **No overloading on type arguments.** Two methods whose parameters differ only in their type arguments, such as `apply(Function<String, Integer> f)` and `apply(Function<Integer, Integer> f)`, have the same erasure, and the compiler rejects them with "name clash ... have the same erasure". The same holds for `List<String>` and `List<Integer>`. Give the methods different names.
- **No run-time tests of `T`.** `obj instanceof T`, `T.class` and `new T()` do not compile, because there is no `T` left to test or construct. Pass a `Class<T>` or a `Supplier<T>` instead.
- **One static state.** `Box<String>` and `Box<Integer>` are the same class, which is why static members cannot use `T`.
- **No generic exceptions.** A class that extends `Throwable` cannot have type parameters. A `catch` clause tests the class of the thrown object at run time, and it could not tell an `Oops<String>` from an `Oops<Integer>`.
- **Erasure follows the first bound.** In `<T extends Number & Comparable<T>>`, `T` erases to `Number`, so a method `largest` with that type parameter, which takes a `List<T>` and returns a `T`, has the erased signature `Number largest(List xs)`. Where the body calls `compareTo` on a `T`, the compiler inserts a cast to `Comparable`.

<details><summary>The name clash, as the compiler reports it</summary>

```java id="same-erasure"
    static void apply(Function<String, Integer> f) { }
    static void apply(Function<Integer, Integer> f) { } // erasure!
```

```text id="same-erasure-err" output-of="same-erasure"
SameErasure.java:10: error: name clash: apply(Function<Integer,Integer>) and apply(Function<String,Integer>) have the same erasure
    static void apply(Function<Integer, Integer> f) { } // erasure!
                ^
```

</details>

> [!DEEPER] Going deeper
> Other languages chose differently. C++ templates generate a separate copy of the code for each type argument at compile time, which allows `vector<int>` with no boxing but enlarges the program. C# keeps type arguments at run time (reified generics), so `typeof(T)` works there, and so does `new T()` when the type parameter is declared with a `new()` constraint. Java's erasure keeps one copy of the code and full compatibility, at the price of the rules above and of boxing for primitive values. Erasure also forces the compiler to add hidden **bridge methods** when a class extends or implements a parameterized type, such as `Comparable<Name>`, and overrides a method whose parameter or return type is a type variable: the class gets a synthetic `compareTo(Object)` that casts and calls `compareTo(Name)`. [Generics in depth](/generics-in-depth#bridges) walks through one, along with reading the generic declarations back through [reflection](/generics-in-depth#reflection).

<Quiz id="q7" />

## Reifiable types and why there is no new T[] {#reifiable}

A type is **reifiable** if its run-time representation carries all of its information. These types are reifiable:

- primitive types, and non-generic classes and interfaces such as `String`;
- raw types such as `List`;
- parameterized types whose type arguments are all unbounded wildcards, such as `List<?>`;
- arrays whose element type is reifiable, such as `int[]` or `List<?>[]`.

Type parameters such as `T` and parameterized types such as `List<String>` or `List<? extends Number>` are not reifiable, because erasure removed the part that distinguishes them.

Reifiability matters wherever the JVM must check a type at run time. The first place is array creation. An array checks every store against its element type, as the `ArrayStoreException` showed, so it must know that type exactly. For `new T[10]` the JVM does not know what `T` is, and for `new List<String>[3]` it would know only `List`. Suppose the second were allowed. Assign the array to an `Object[]` variable, store a `List<Integer>` into it, and the store check passes, because the element is a `List`. Later code reads a `List<String>` from the array and gets an `Integer` where it expected a `String`. To keep that from happening, the compiler reports "generic array creation" for both, and allows `new List<?>[3]`, which promises nothing about the elements.

The second place is `instanceof`. `o instanceof List<String>`, where `o` is an `Object`, is rejected with "Object cannot be safely cast to `List<String>`". Since Java 16 the compiler allows a non-reifiable type in `instanceof` when the static type already guarantees the type arguments, as in `list instanceof ArrayList<String>` with `list` declared as `List<String>`. Otherwise use a wildcard, `o instanceof List<?>`.

<details><summary>The three errors, as the compiler reports them</summary>

```java title="NotReifiable.java"
import java.util.List;

public class NotReifiable<T> {
    T[] items = new T[10];                         // generic array creation
    List<String>[] shelves = new List<String>[3];  // generic array creation
    List<?>[] anyShelves = new List<?>[3];         // fine: List<?> is reifiable

    boolean check(Object o) {
        return o instanceof List<String>;          // cannot be checked at run time
    }
}
```

```console output-of="not_reifiable"
$ javac NotReifiable.java
NotReifiable.java:4: error: generic array creation
    T[] items = new T[10];                         // generic array creation
                ^
NotReifiable.java:5: error: generic array creation
    List<String>[] shelves = new List<String>[3];  // generic array creation
                             ^
NotReifiable.java:9: error: Object cannot be safely cast to List<String>
        return o instanceof List<String>;          // cannot be checked at run time
               ^
3 errors
```

</details>

When generic code needs a collection of `T`, the usual answer is an `ArrayList<T>`. Generic containers that are built on arrays, `ArrayList` among them, keep an `Object[]` internally and cast each element to `T` when they hand it out; this is safe because the array never leaves the class. The cast from `Object` to `T` is unchecked, and the compiler warns about it. The accepted practice is to convince yourself that the cast cannot fail, then put `@SuppressWarnings("unchecked")` on the smallest declaration that contains it, often a single local variable, with a comment that says why it is safe. Suppressing a warning you have not understood hides the same kind of bug that raw types caused in the first section. A method that must produce a real `T[]` takes the information it lacks from the caller, as `Collection.toArray` does when you pass `String[]::new` (an [array constructor reference](/java-method-references#four-kinds)). Casting an `Object[]` to `T[]` and returning it looks like a shortcut and fails at the caller with a `ClassCastException`; [Generics in depth](/generics-in-depth#heap-pollution) takes that trap apart, together with the related warnings about heap pollution for generic varargs.

<Quiz id="q8" />

## A generic linked stack {#stack}

A stack of returned books shows a generic class doing real work. Each node holds one value and a link to the node below; `push` adds a node on top and `pop` removes it.

![A LinkedStack<String> after pushing Dune, Emma and Ulysses. The field top points to the node Ulysses, whose next points to Emma, whose next points to Dune, whose next is null. pop returns Ulysses and moves top to Emma.](figures/stack.svg)

*Figure 4. The linked stack after three pushes. Each `Node<T>` holds a value and the link to the node below it.*

<details><summary>Full program</summary>

```java title="LinkedStack.java"
public class LinkedStack<T> {
    private static class Node<T> {        // static: it cannot see the outer T
        final T value;
        final Node<T> next;

        Node(T value, Node<T> next) {
            this.value = value;
            this.next = next;
        }
    }

    private Node<T> top;                  // null when the stack is empty

    public void push(T value) {
        top = new Node<>(value, top);
    }

    public T pop() {
        if (top == null) {
            throw new IllegalStateException("stack is empty");
        }
        T value = top.value;
        top = top.next;
        return value;
    }

    public boolean isEmpty() {
        return top == null;
    }

    public static void main(String[] args) {
        LinkedStack<String> returns = new LinkedStack<>();
        returns.push("Dune");
        returns.push("Emma");
        returns.push("Ulysses");
        while (!returns.isEmpty()) {
            System.out.println(returns.pop());
        }
        LinkedStack<Integer> ids = new LinkedStack<>();
        ids.push(101);
        int top = ids.pop() + 1;          // no cast, unboxed to int
        System.out.println(top);
    }
}
```

```text output-of="LinkedStack"
Ulysses
Emma
Dune
102
```

</details>

The program pushes three titles and pops them in reverse order, printing Ulysses, Emma and Dune, and then uses a second stack of `Integer`s from which `ids.pop() + 1` gives 102 with no cast. One detail deserves attention. `Node` is a static nested class, so it has no enclosing `LinkedStack` instance and cannot use the outer class's `T`. It therefore declares a type parameter of its own. The two `T`s are different parameters that happen to share a name, and `Node<T> top` in the outer class connects them by passing the stack's `T` as the node's type argument. A non-static inner class could use the outer `T` directly, but each node would then carry a hidden reference to the stack, which a node does not need. In production code the JDK's `ArrayDeque` is the usual stack ([queues and deques](/collections-in-java#queues)).

**Exercise.** Add two methods to `LinkedStack<T>`: `pushAll`, which pushes every element of a given collection, and `popAll`, which pops every element into a given collection. A `LinkedStack<Number>` should accept a `List<Integer>` in `pushAll` and be able to empty itself into a `List<Object>` with `popAll`. Choose the parameter types.

> [!SOLUTION] Show solution
>
> 1. `pushAll` reads elements from its argument, so the argument is a producer of `T`. By PECS it is declared `pushAll(Iterable<? extends T> items)`, and the body pushes each item in turn. A `LinkedStack<Number>` then accepts a `List<Integer>`, because `List<Integer>` is a subtype of `Iterable<? extends Number>`.
> 2. `popAll` puts elements into its argument, so the argument is a consumer of `T`, declared `popAll(Collection<? super T> dest)`. The body pops while the stack is not empty and adds each value to `dest`, which may be a `List<Object>`.
> 3. With the strict types `Iterable<T>` and `Collection<T>`, both calls in the exercise fail to compile, because `List<Integer>` and `List<Object>` are not subtypes of `Iterable<Number>` and `Collection<Number>`. With the wildcards, pushing 1 and 2, then 2.5, and popping everything into a `List<Object>` gives `[2.5, 2, 1]`.

The signatures of the JDK use these same rules at a larger scale, and some of them, such as `Collections.max`, add bounds that refer to themselves. [Generics in depth](/generics-in-depth) reads those signatures, shows where inference gives up, and covers intersection types, wildcard capture, bridge methods and heap pollution.
