---
title: "Generics in Depth: Inference, Intersection Types, Recursive Bounds and Reading JDK Signatures"
slug: "generics-in-depth"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to read the JDK's generic signatures, repair inference failures with type witnesses, and use intersection types, recursive bounds and wildcard capture. The chapter then looks at what erasure leaves at run time (bridge methods, heap pollution, reflectable signatures) and designs two small generic APIs."
tags: [java, generics, wildcards, pecs, type-inference, type-witness, intersection-types, recursive-bounds, wildcard-capture, bridge-methods, heap-pollution, safevarargs, reflection]
series: "Java"
series_order: 24
teaches: [bridge-methods, heap-pollution, reflection-and-generic-signatures, generics-for-functional-apis, reading-jdk-generic-signatures, type-witnesses, intersection-types, recursive-type-bounds, wildcard-capture]
mentions: [generic-methods, bounded-type-parameters, multiple-bounds, invariance, wildcards-extends-super, pecs, type-erasure, reifiable-types, generic-array-creation, parametric-polymorphism, raw-types-and-casts, diamond-and-type-inference, target-typing, lambda-expressions, method-references, functional-interface, comparator-key-extractors, collectors-groupingby, records, serializable-lambdas, javap-disassembly, covariant-return-types, varargs-methods, dynamic-method-dispatch, reflection-class-forname]
prerequisites: [generic-methods, wildcards-extends-super, pecs, type-erasure, lambda-expressions, functional-interface, method-references]
merged_from: []
---

[Generics in Java](/generics-in-java) introduced type parameters, bounds, wildcards and erasure, together with the rule that connects them: a parameter that produces values gets `? extends`, and a parameter that consumes values gets `? super`. That rule is called [PECS](/generics-in-java#pecs), for "producer extends, consumer super". It is enough to use generic classes. It is not yet enough to read the Javadoc of the JDK's functional APIs, where one method can carry several type parameters and wildcards, or to make sense of the compiler's messages when inference gives up.

This chapter covers the rest. It reads JDK signatures one type parameter at a time, repairs the inference failures that lambdas cause, and explains intersection types, recursive bounds and wildcard capture. Then it looks at what erasure leaves behind at run time: bridge methods, heap pollution, and the generic signatures that reflection can still read. Two small case studies, a generic pipeline and a type-safe event bus, put all of it to work.

**Prerequisites:** [generic methods, wildcards, PECS and erasure](/generics-in-java), [lambda expressions](/introduction-to-functional-programming-in-java), [functional interfaces](/java-functional-interfaces) and [method references](/java-method-references).

## Reading a signature one type parameter at a time {#signatures}

A `Function<T, R>` consumes a `T` and produces an `R`. A method that accepts a function should therefore accept one whose input type is `T` or a supertype of `T`, and whose output type is `R` or a subtype of `R`. Suppose the values are `Integer`s and the caller wants a `CharSequence` back. A function that accepts any `Object` can certainly accept an `Integer`, and a function that returns a `String` gives the caller a `CharSequence`. Written as a parameter type, this is `Function<? super T, ? extends R>`, the most common shape in the functional parts of the JDK.

![On the left, under the heading "? super T: T or above", three boxes stacked from bottom to top: Integer = T, Number and Object, joined by upward arrows that mean "is a subtype of". The function may accept any type on this stack, and here it accepts Object, at the top. In the middle, a box labelled Function<Object, String>. On the right, under the heading "? extends R: R or below", a second stack from bottom to top: String, CharSequence = R and Object. The function may return R or any type below it, and here it returns String; the Object box at the top is greyed and dashed, because Object is above R and is not an allowed result. Thick arrows run from Integer into the function and from the function to String.](figures/function-variance.svg)

*Figure 1. A function parameter may accept more than the elements need and return less than the caller allows.*

Type theory has names for the two directions. A function type is contravariant in its argument: if `B` is a subtype of `A`, a function that accepts any `A` can stand in for a function that accepts only `B`s. It is covariant in its result: a function that returns `B`s can stand in for one that returns `A`s. C# and Kotlin let the author of a function type declare this once, as `Func<in T, out TResult>` or `Function1<in P1, out R>`. Java has only use-site variance, so every method that takes a function writes the wildcards itself.

Here are five signatures as the Javadoc shows them, with modifiers left out:

```text
// java.util.function.Function<T, R>
<V> Function<T, V> andThen(
    Function<? super R, ? extends V> after)

// java.util.Collections
<T extends Object & Comparable<? super T>>
T max(Collection<? extends T> coll)

// java.util.Comparator
<T, U extends Comparable<? super U>>
Comparator<T> comparing(
    Function<? super T, ? extends U>
        keyExtractor)

// java.util.stream.Stream<T>
<R> Stream<R> map(
    Function<? super T, ? extends R> mapper)

// java.util.stream.Collectors
<T, K> Collector<T, ?, Map<K, List<T>>>
groupingBy(
    Function<? super T, ? extends K>
        classifier)
```

Read each one in three steps. First find where each type variable comes from: the class or interface, or the method's own list in angle brackets. Then ask, for each parameter, what it consumes and what it produces. Look at the result type last.

**`andThen`.** `T` and `R` belong to the receiver, a `Function<T, R>`, and `V` is the method's own. The argument `after` runs on the receiver's output, so it consumes an `R` and may accept any supertype of `R`. It produces the final values, so it may return any subtype of `V`. The result is a plain `Function<T, V>`. Take a `Function<String, Integer>` called `length`, written as `String::length`, and a `Function<Object, String>` called `describe` that wraps anything in angle brackets. Then `length.andThen(describe)` can be assigned to a `Function<String, CharSequence>`: `Object` is a supertype of `Integer`, the compiler infers `V = CharSequence` from the target, and `String` is a subtype of it. Applied to `"lambda"`, the composed function returns `<6>`.

**`Collections.max`.** The collection only produces elements, so its type is `Collection<? extends T>`. The bound on `T` says that a `T` can be compared with some supertype of itself; [recursive bounds](#recursive-bounds) explains why `? super T` is needed, and [intersection types](#intersection) explains the `Object &` in front.

**`comparing`.** The key extractor consumes the elements being sorted and produces keys of type `U`, and `U` must be comparable with itself or with a supertype. It is the same recursive bound as in `max`.

**`Stream.map` and `groupingBy`.** [Streams](/do-you-know-java-streams) come later in the series, but their signatures read the same way. The mapper consumes the stream's `T`s and produces `R`s, and the result is a `Stream<R>`. The classifier of [`groupingBy`](/collectors-in-depth#grouping) consumes elements and produces keys, and the collector builds a `Map<K, List<T>>`. The `?` in the middle of `Collector<T, ?, ...>` is the type of the collector's private working state, which the caller never touches.

That `?` is a deliberate exception to the rule from [Generics](/generics-in-java#pecs) that wildcards belong in parameter types and return types stay concrete.

<details><summary>Full program: andThen and Collections.max in use</summary>

```java title="Signatures.java"
import java.time.LocalDate;
import java.util.Collections;
import java.util.List;
import java.util.function.Function;

public class Signatures {
    public static void main(String[] args) {
        Function<String, Integer> length = String::length;
        Function<Object, String> describe = o -> "<" + o + ">";
        Function<String, CharSequence> lengthTag = length.andThen(describe);
        System.out.println(lengthTag.apply("lambda"));

        List<LocalDate> dueDates = List.of(LocalDate.of(2025, 3, 1),
                                           LocalDate.of(2025, 2, 14));
        LocalDate last = Collections.max(dueDates);
        System.out.println(last);
    }
}
```

```text output-of="Signatures"
<6>
2025-03-01
```

</details>

> [!DEEPER] Going deeper
> A generic method such as `<T> T pick(T x)` works the same way for every `T`. Without casts or reflection it cannot create a `T` or call anything beyond the methods of `Object`. It can ask what its argument is (with `instanceof` or `getClass()`), but it cannot turn the answer into a different `T` without a cast. This near-uniformity is called parametric polymorphism, and it lets a signature promise a great deal: a method of this type that returns normally can only return its argument or `null`. The wildcards in `Function<? super T, ? extends R>` are the Liskov substitution principle written out for functions: a function may replace another if it accepts at least as much and returns at most as much.

<Quiz id="q1" />

## When inference fails: type witnesses {#witnesses}

For a call of a generic method, the compiler infers the type arguments from the arguments and also from the target type, which is the type the surrounding code expects: the declared type of a variable being assigned (since Java 5) or, since Java 8, the parameter type of the method that receives the result. An implicitly typed lambda such as `s -> s.length()` contributes nothing of its own, because its parameter type is itself waiting to be inferred.

The two meet in a classic failure, sorting strings by length with the longest first. The declaration `Comparator<String> byLengthDesc` is initialised with `Comparator.comparing(s -> s.length())`, followed by `.reversed()`. It does not compile.

The target type `Comparator<String>` applies to the whole expression, whose outermost call is `reversed()`. That method is not generic: it returns a `Comparator<T>` for whatever `T` its receiver has. The receiver, the `comparing(...)` call, stands in front of a dot, and an expression in that position has no target type. The compiler must infer `comparing`'s `T` from the lambda alone, finds no information there, and falls back on the bound of `T`, which is `Object`. Inside the lambda `s` is then an `Object`, which has no `length()` method, so javac reports `cannot find symbol`, and for the assignment it adds that a `Comparator<Object>` cannot be converted to a `Comparator<String>`. Without `.reversed()` the same `comparing` call compiles, because it is then the outermost expression and receives the target type directly.

<details><summary>The failing declaration and javac's messages</summary>

```java id="reversed-broken"
    Comparator<String> byLengthDesc =
            Comparator.comparing(s -> s.length()).reversed();
```

```text id="reversed-error" output-of="reversed"
ReversedInference.java:10: error: cannot find symbol
            Comparator.comparing(s -> s.length()).reversed();
                                       ^
  symbol:   method length()
  location: variable s of type Object
ReversedInference.java:10: error: incompatible types: Comparator<Object> cannot be converted to Comparator<String>
            Comparator.comparing(s -> s.length()).reversed();
                                                          ^
```

</details>

There are three fixes, from the noisiest to the neatest.

1. Give the lambda parameter an explicit type: `comparing((String s) -> s.length())`.
2. Supply the type arguments yourself: `Comparator.<String, Integer>comparing` followed by the lambda. Explicit type arguments on a call are called a **type witness** ([Generics](/generics-in-java#inference) introduced the term). The syntax needs something in front of the dot, a class name for a static method or an expression such as `this` for an instance method; a bare `<String>comparing(...)` is not legal Java.
3. Use a method reference: `comparing(String::length).reversed()`. `String::length` names its class, so it carries the type that the lambda lacked.

A type witness always works, but a method reference is usually the clearest fix. Before Java 8, witnesses were needed far more often. A call such as `printAll(Collections.emptyList())`, where `printAll` takes a `List<String>`, inferred `List<Object>` in Java 7 and failed, and `Collections.<String>emptyList()` was the cure. Java 8 made a method argument a target type, so that call now compiles as written. A receiver still gets no target type, and the same trap returns in `thenComparing` chains, which [the comparators chapter](/comparators-the-functional-way#inference) collects.

<details><summary>The three fixes in code, and their output</summary>

```java id="witness-fixes"
        // 1. give the lambda parameter an explicit type
        Comparator<String> a =
                Comparator.comparing((String s) -> s.length())
                          .reversed();

        // 2. give the generic method explicit type arguments
        Comparator<String> b =
                Comparator.<String, Integer>comparing(s -> s.length())
                          .reversed();

        // 3. use a method reference, which carries its own types
        Comparator<String> c =
                Comparator.comparing(String::length).reversed();
```

Sorting `fold`, `map`, `closure` and `lambda` with the first comparator, and checking that the other two give the same order, prints:

```text id="witness-out" output-of="witness"
[closure, lambda, fold, map]
true
```

</details>

<Quiz id="q2" />

## Intersection types {#intersection}

An intersection type `A & B` is the type of values that are both an `A` and a `B`. You cannot write an intersection type as the declared type of a variable (a variable declared with `var` can still receive one, as the end of this section shows), but you meet them in three places.

**In bounds.** A [multiple bound](/generics-in-java#bounds) such as `T extends Number & Comparable<? super T>` accepts only types that are both numbers and comparable, such as `Integer` and `BigDecimal`. `AtomicInteger` is a `Number` but not `Comparable`, so it is rejected. Inside the method a `T` has the methods of both types, so `x.doubleValue()` and `x.compareTo(y)` both compile. At most one of the types may be a class, and it must come first; the others are interfaces. A bound that is a type variable, as in `<U, T extends U>`, cannot have further parts.

**Erasure uses the leftmost bound.** A type variable erases to the first type of its bound, and this explains the `Object &` in `Collections.max`. With the bound `<T extends Comparable<? super T>>`, the method would erase to one that returns a `Comparable`. But `Collections.max` existed before generics (Java 1.2), as `Object max(Collection coll)`, and code compiled in those years calls exactly that method. Putting `Object` first keeps the old erasure, and with it binary compatibility, while `& Comparable<? super T>` keeps the check at compile time. The program below declares the same method both ways and asks reflection for the erased return types.

<details><summary>Full program: erasure takes the leftmost bound</summary>

```java title="ErasedMax.java"
import java.util.Collection;
import java.util.Collections;

public class ErasedMax {
    static <T extends Comparable<? super T>> T maxA(Collection<? extends T> xs) {
        return Collections.max(xs);
    }

    static <T extends Object & Comparable<? super T>> T maxB(Collection<? extends T> xs) {
        return Collections.max(xs);
    }

    public static void main(String[] args) throws NoSuchMethodException {
        for (String name : new String[] {"maxA", "maxB"}) {
            System.out.println(name + " returns "
                    + ErasedMax.class.getDeclaredMethod(name, Collection.class).getReturnType());
        }
        System.out.println("Collections.max returns "
                + Collections.class.getMethod("max", Collection.class).getReturnType());
    }
}
```

```text output-of="ErasedMax"
maxA returns interface java.lang.Comparable
maxB returns class java.lang.Object
Collections.max returns class java.lang.Object
```

</details>

**In casts.** Since Java 8 a cast can name an intersection, and a lambda can take it as its target type. One of the types must be a functional interface, and the others must not add abstract methods; in practice they are marker interfaces such as `Serializable`. The cast `(Runnable & Serializable)` in front of a lambda produces an object that is both. A program that tests a plain `Runnable` lambda and a cast one with `instanceof Serializable` prints `false true`. Serializing lambdas is fragile and rarely a good idea, but the construct appears in library code; [lambdas under the hood](/lambdas-under-the-hood#serializable) shows how it is compiled.

<details><summary>The cast in code, and its output</summary>

```java id="intersection-cast"
        Runnable plain = () -> System.out.println("plain");
        Runnable portable = (Runnable & Serializable)
                () -> System.out.println("both");
```

The program then prints `plain instanceof Serializable` and `portable instanceof Serializable`:

```text id="intersection-out" output-of="intersection"
false true
```

</details>

The compiler also forms intersections on its own. The elements of `List.of(1, "one")` are an `Integer` and a `String`, which share several interfaces, so the inferred element type is an intersection of `Object` and those interfaces. [Local type inference](/var-type-inference#intersection) describes what a variable declared with `var` receives in such cases.

<Quiz id="q3" />

## Recursive bounds {#recursive-bounds}

A bound may mention the type variable it bounds. `<T extends Comparable<T>>` reads as "a `T` that can be compared with other `T`s", and it looks right, but it is too strict, as [Generics](/generics-in-java#bounds) noted. `LocalDate` implements `Comparable<ChronoLocalDate>`, through the interface `ChronoLocalDate`, because a date can be compared with a date of any calendar system. A `LocalDate` is therefore not a `Comparable<LocalDate>`, and a method with the strict bound rejects a `List<LocalDate>`. javac explains that the inference variable `T` has incompatible equality constraints, `ChronoLocalDate` and `LocalDate`.

<details><summary>The strict version and javac's message</summary>

```java id="strict-bound"
    static <T extends Comparable<T>> T maxStrict(Collection<T> xs) {
        return xs.iterator().next();
    }

    static LocalDate latest(List<LocalDate> dates) {
        return maxStrict(dates);           // rejected: see text
    }
```

```text id="strict-error" output-of="strict-bound"
StrictBound.java:16: error: method maxStrict in class StrictBound cannot be applied to given types;
        return maxStrict(dates);           // rejected: see text
               ^
  required: Collection<T>
  found:    List<LocalDate>
  reason: inference variable T has incompatible equality constraints ChronoLocalDate,LocalDate
  where T is a type-variable:
    T extends Comparable<T> declared in method <T>maxStrict(Collection<T>)
```

</details>

The fix is PECS once more. `compareTo` consumes its argument, so a `T` only needs to be comparable with some supertype of itself:

```java id="recursive-max"
    static <T extends Comparable<? super T>>
            T max(Collection<? extends T> xs) {
        T best = null;
        for (T x : xs) {
            if (best == null || x.compareTo(best) > 0) {
                best = x;
            }
        }
        return best;
    }

    public static void main(String[] args) {
        List<LocalDate> dates = List.of(LocalDate.of(2024, 3, 1),
                                        LocalDate.of(2025, 9, 16),
                                        LocalDate.of(2023, 9, 19));
        LocalDate latest = max(dates);    // LocalDate is a Comparable
                                          // <ChronoLocalDate>
```

Here `T` is inferred as `LocalDate`, and the bound is satisfied through `ChronoLocalDate`, a supertype of `LocalDate`. The program prints the latest date, followed by the maximum of `"b"`, `"c"` and `"a"`:

<details><summary>Output</summary>

```text id="recursive-out" output-of="recursive-bounds"
2025-09-16 c
```

</details>

`Collections.max`, `Comparator.naturalOrder` and `Comparator.comparing` all use this bound. When you write a method that compares elements, copy it.

> [!DEEPER] Going deeper
> The best-known recursive bound in the JDK is in the declaration of `Enum<E extends Enum<E>>`. Every enum, say `Genre`, is compiled as a class `Genre extends Enum<Genre>`, so the `compareTo(E)` it inherits becomes `compareTo(Genre)`, and an enum constant can only be compared with constants of its own type. The same device, sometimes called a self type, appears in builder hierarchies such as `Builder<B extends Builder<B>>`, whose methods return `B` so that a chain of calls on a subclass keeps the subclass's type.

<Quiz id="q4" />

## Wildcard capture and helper methods {#capture}

A parameter of type `List<?>` accepts a list of anything, which makes it the natural type for a utility that swaps two elements. Reading from such a list is fine, but the obvious implementation does not compile: `list.set(i, list.get(j))` is rejected with "Object cannot be converted to `CAP#1`".

<details><summary>The draft and javac's message</summary>

```java id="swap-draft"
    static void swap(List<?> list, int i, int j) {
        Object first = list.get(i);            // reading is fine...
        list.set(i, list.get(j));              // ...writing is not
        list.set(j, first);
    }
```

```text id="swap-draft-error" output-of="swap-draft"
SwapDraft.java:11: error: incompatible types: Object cannot be converted to CAP#1
        list.set(i, list.get(j));              // ...writing is not
                            ^
  where CAP#1 is a fresh type-variable:
    CAP#1 extends Object from capture of ?
SwapDraft.java:12: error: incompatible types: Object cannot be converted to CAP#1
        list.set(j, first);
                    ^
  where CAP#1 is a fresh type-variable:
    CAP#1 extends Object from capture of ?
Note: Some messages have been simplified; recompile with -Xdiags:verbose to get full output
```

</details>

When the compiler meets an expression whose type contains a wildcard, it replaces each `?` with a fresh type variable of its own, called a capture variable and printed as `CAP#1`. It stands for "one particular type, unknown here". A value read from the list can only be used as an `Object`, and the compiler cannot prove that an `Object` has the unknown type, so it refuses to write it back. This is the price of the safety that [invariance](/generics-in-java#variance) buys.

The cure is a private generic helper. When a `List<?>` is passed to a method that takes a `List<T>`, the compiler captures the unknown type as `T`, and inside the helper the element type has a name:

```java id="swap-capture"
    /** Public API: works for a list of anything. */
    public static void swap(List<?> list, int i, int j) {
        swapHelper(list, i, j);                // captures ? as T
    }

    private static <T> void swapHelper(List<T> list, int i, int j) {
        T first = list.get(i);
        list.set(i, list.get(j));
        list.set(j, first);
    }
```

Swapping positions 0 and 2 of `[a, b, c]` and positions 0 and 1 of `[1, 2, 3]` prints `[c, b, a] [2, 1, 3]`.

<details><summary>Output</summary>

```text id="swap-out" output-of="swap"
[c, b, a] [2, 1, 3]
```

</details>

Callers see the simple wildcard signature, and the type variable stays an implementation detail. `Collections.swap` has exactly this public signature, `swap(List<?> list, int i, int j)`, for the same reason: a type parameter that appears only once in a signature carries no information, and a wildcard says so more clearly ([type parameter or wildcard](/generics-in-java#pecs)). Capture names one unknown type at a time. When two arguments must have the same element type, a helper cannot join two separate wildcards, and the public signature needs a type variable.

<Quiz id="q5" />

## Bridge methods {#bridges}

After erasure, a class `Box<T>` with a method `set(T value)` has a method that takes an `Object`. Now let a subclass fix the type argument, as in `class IntBox extends Box<Integer>`, and override `set(Integer value)`. In the source this is an override. In the class files, `Box.set` takes an `Object` and `IntBox.set` takes an `Integer`. The JVM identifies a method by its name and its descriptor, which lists the erased parameter and return types, so it would see two unrelated methods. A call `box.set(7)` through a `Box<Integer>` reference is compiled as a call of `Box.set(Object)` and would never reach `IntBox`'s method.

To keep overriding working, javac adds a method to `IntBox` that has the erased signature and forwards the call. This is a **bridge method**. `javap -p -v IntBox` shows it among the class's methods ([lambdas under the hood](/lambdas-under-the-hood#javap) explains how to read javap's output); here are its lines:

```text id="bridge-javap"
  void set(java.lang.Object);
    descriptor: (Ljava/lang/Object;)V
    flags: (0x1040) ACC_BRIDGE, ACC_SYNTHETIC
    Code:
      stack=2, locals=2, args_size=2
         0: aload_0
         1: aload_1
         2: checkcast     #27                 // class java/lang/Integer
         5: invokevirtual #29                 // Method set:(Ljava/lang/Integer;)V
         8: return
```

The flags mark the method as a bridge and as synthetic, which means the compiler generated it and it has no source code. The body loads `this` and the argument, casts the argument to `Integer`, and calls `set(Integer)`. Dynamic dispatch on `box.set(7)` finds `IntBox.set(Object)`, the bridge, and the bridge forwards to the method you wrote.

![A call box.set(7) on a variable of static type Box<Integer> is compiled as invokevirtual Box.set(Object). At run time the object is an IntBox, so dispatch selects IntBox.set(Object), the bridge, drawn with a dashed border and the label "bridge, synthetic". The bridge runs checkcast Integer and then calls IntBox.set(Integer), the method in the source. A second path starts from a raw call set("seven"): it reaches the same bridge, whose checkcast fails and throws ClassCastException before IntBox.set(Integer) runs.](figures/bridge.svg)

*Figure 2. The bridge receives every call made through the erased signature and casts before it forwards.*

The cast in the bridge is a cast you never wrote. Through a raw `Box` reference, `raw.set("seven")` compiles with only an unchecked warning, reaches the bridge, and fails there with a `ClassCastException`. The stack trace names `IntBox.set`, although no line of `IntBox` contains a cast. The program below shows the bridge through reflection (`Method.isBridge()`), a normal call, and that failing raw call.

<details><summary>Full program: a bridge at work</summary>

```java title="Bridges.java"
import java.lang.reflect.Method;

class Box<T> {
    private T value;
    void set(T value) { this.value = value; }
}

class IntBox extends Box<Integer> {
    @Override
    void set(Integer value) {
        System.out.println("IntBox.set(" + value + ")");
        super.set(value);
    }
}

public class Bridges {
    @SuppressWarnings({"rawtypes", "unchecked"})
    public static void main(String[] args) throws NoSuchMethodException {
        Method bridge = IntBox.class.getDeclaredMethod("set", Object.class);
        System.out.println(bridge + " bridge=" + bridge.isBridge());
        Box<Integer> box = new IntBox();
        box.set(7);                    // compiled as a call of Box.set(Object)
        Box raw = box;
        try {
            raw.set("seven");          // reaches the bridge, which casts to Integer
        } catch (ClassCastException e) {
            System.out.println(e.getMessage());
        }
    }
}
```

```text output-of="Bridges"
void IntBox.set(java.lang.Object) bridge=true
IntBox.set(7)
class java.lang.String cannot be cast to class java.lang.Integer (java.lang.String and java.lang.Integer are in module java.base of loader 'bootstrap')
```

</details>

Bridges appear wherever a method in the source overrides another whose erasure differs. A class `Version implements Comparable<Version>` gets a bridge `compareTo(Object)`. A [covariant return type](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#overriding) works the same way: a subclass that overrides `Object name()` with `String name()` gets a bridge `Object name()` that calls the `String` version.

## Heap pollution and @SafeVarargs {#heap-pollution}

**Heap pollution** is a state in which a variable of a parameterized type refers to an object that is not of that type, for example a `List<String>` variable that refers to a list holding an `Integer`. The compiler's checks rule it out everywhere except where it issued an unchecked warning: at raw types, at unchecked casts, and at varargs parameters whose element type is not reifiable. The damage shows up later and somewhere else, as a `ClassCastException` at a cast the compiler inserted, on a line that has no cast in the source.

The classic route is the generic array. `new T[n]` is illegal, as [generics in Java](/generics-in-java#reifiable) explains. An array records its element type at run time and checks every store against it (`ArrayStoreException`), but `T` is erased, so the JVM would have no element type to give the array; the language forbids the expression rather than silently create an `Object[]`. A common workaround casts an `Object[]`:

```java title="HeapPollution.java"
import java.util.List;

public class HeapPollution {
    @SuppressWarnings("unchecked")
    static <T> T[] toArray(List<T> list) {
        T[] array = (T[]) new Object[list.size()];   // really an Object[]
        for (int i = 0; i < array.length; i++) {
            array[i] = list.get(i);
        }
        return array;
    }

    public static void main(String[] args) {
        List<String> words = List.of("map", "fold");
        Object[] objects = toArray(words);           // no cast needed: fine
        System.out.println(objects.length + " " + objects[0]);
        try {
            String[] strings = toArray(words);       // javac adds a cast to String[]
            System.out.println(strings.length);
        } catch (ClassCastException e) {
            System.out.println(e.getMessage());
        }
    }
}
```

Inside `toArray`, `T[]` erases to `Object[]`, so the cast does nothing at run time and the method returns an `Object[]`. The first call stores the result in an `Object[]` variable, nothing is checked, and the program prints `2 map`. In the second call the caller expects a `String[]`, so javac inserts a cast to `String[]` at the call site. The object is an `Object[]`, and the cast fails; `[Ljava.lang.Object;` in the message is the JVM's name for an array of `Object`. The annotation `@SuppressWarnings("unchecked")` hid the warning without making the method safe.

<details><summary>Output</summary>

```text output-of="HeapPollution"
2 map
class [Ljava.lang.Object; cannot be cast to class [Ljava.lang.String; ([Ljava.lang.Object; and [Ljava.lang.String; are in module java.base of loader 'bootstrap')
```

</details>

A correct version gets the array's run-time type from the caller. `list.toArray(String[]::new)` (the `Collection.toArray(IntFunction)` method, Java 11) receives a function that creates the right array, a `Class<T>` argument can be passed to `Array.newInstance`, and often the simplest fix is to return a `List<T>` instead of an array.

**Varargs.** A varargs parameter `T...` is an array that the compiler creates at each call site. When the element type is not reifiable, as in `List<String>...`, the array created is a plain `List[]`, and the method can store any list in it through an `Object[]` alias. javac warns at the declaration ("Possible heap pollution from parameterized vararg type") and at every call ("unchecked generic array creation"); by default it prints only a note, and `-Xlint:unchecked` shows the warnings in full.

<details><summary>Full program: polluting a varargs array, and javac's warnings</summary>

```java title="VarargsPollution.java"
import java.util.List;

public class VarargsPollution {
    static String firstOfFirst(List<String>... lists) {
        Object[] array = lists;            // a List<String>[] is an Object[]
        array[0] = List.of(42);            // stores a List<Integer>: heap pollution
        return lists[0].get(0);            // the cast to String that javac added fails
    }

    @SafeVarargs
    static <T> List<T> listOf(T... items) {
        return List.of(items);             // only reads the array: safe
    }

    public static void main(String[] args) {
        System.out.println(listOf("map", "fold"));
        try {
            firstOfFirst(List.of("a"), List.of("b"));
        } catch (ClassCastException e) {
            System.out.println(e.getMessage());
        }
    }
}
```

```text output-of="VarargsPollution"
[map, fold]
class java.lang.Integer cannot be cast to class java.lang.String (java.lang.Integer and java.lang.String are in module java.base of loader 'bootstrap')
```

Compiled with the option `-Xlint:unchecked`, the program gets two warnings:

```text id="varargs-lint"
VarargsPollution.java:4: warning: [unchecked] Possible heap pollution from parameterized vararg type List<String>
    static String firstOfFirst(List<String>... lists) {
                                               ^
VarargsPollution.java:18: warning: [unchecked] unchecked generic array creation for varargs parameter of type List<String>[]
            firstOfFirst(List.of("a"), List.of("b"));
                        ^
2 warnings
```

</details>

`@SafeVarargs` (Java 7) is the author's promise that the method neither writes into its varargs array nor lets the array escape, by returning it or handing it to code that might. With the promise in place, javac drops the warnings at the declaration and at the call sites. The annotation is allowed only on methods that cannot be overridden: static methods, final instance methods and constructors, and since Java 9 private instance methods. `List.of`, `Arrays.asList`, `Stream.of` and `EnumSet.of` carry it. The promise is not checked, so it is only as good as the method body.

> [!DEEPER] Going deeper
> Returning the varargs array is the subtle way to break the promise. A method `<T> T[] asArray(T... items)` that returns `items` looks harmless, and it is when called with concrete types. Called from inside another generic method, such as `<T> T[] pickTwo(T a, T b)`, the compiler creates the varargs array with the erasure of `T`, an `Object[]`, and a caller who stores the result of `pickTwo("x", "y")` in a `String[]` gets the same `ClassCastException` as `toArray` above.

<Quiz id="q6" />

## What reflection can still see {#reflection}

Erasure removes type arguments from objects, but it does not remove them from declarations. A class file records the full generic signature of each field, method and superclass, because the compiler needs those signatures to compile other code against the class, and reflection can read them. Reflection, the API that inspects classes while a program runs, has [its own chapter](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#reflection); here it is enough that `Catalog.class.getDeclaredField("titles")` returns a `Field` object describing the field `titles`.

```java title="GenericSignatures.java"
import java.lang.reflect.Field;
import java.lang.reflect.ParameterizedType;
import java.lang.reflect.Type;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;

public class GenericSignatures {
    static class Catalog {
        List<String> titles = new ArrayList<>();
        Map<Integer, List<String>> waitingLists;
    }

    public static void main(String[] args) throws NoSuchFieldException {
        Field titles = Catalog.class.getDeclaredField("titles");
        System.out.println(titles.getType());          // erased
        System.out.println(titles.getGenericType());   // declared
        Field waiting = Catalog.class.getDeclaredField("waitingLists");
        ParameterizedType map = (ParameterizedType) waiting.getGenericType();
        for (Type argument : map.getActualTypeArguments()) {
            System.out.println("  argument: " + argument);
        }
        Object list = new Catalog().titles;            // the object itself
        System.out.println(list.getClass().getGenericSuperclass());
    }
}
```

`getType()` returns the erased type, `interface java.util.List`. `getGenericType()` returns a `Type`, and for this field it prints `java.util.List<java.lang.String>`: the declaration is complete. When the declared type has type arguments, the `Type` is a `ParameterizedType`, whose `getActualTypeArguments()` gives `Integer` and `List<String>` for the map. The last line asks the object instead of the declaration. The list is an `ArrayList`, and its generic superclass prints as `java.util.AbstractList<E>`, with the type variable `E` of `ArrayList`'s own declaration. Nothing in the object says that it holds strings.

<details><summary>Output</summary>

```text output-of="GenericSignatures"
interface java.util.List
java.util.List<java.lang.String>
  argument: class java.lang.Integer
  argument: java.util.List<java.lang.String>
java.util.AbstractList<E>
```

</details>

This is how a framework learns that a field holds a `List<String>`: a JSON library or a dependency-injection container reads `getGenericType()` of the field, or `getGenericParameterTypes()` and `getGenericReturnType()` of a method, and walks the `ParameterizedType`. Only the type arguments of a particular object, chosen at a `new` expression, are gone.

> [!DEEPER] Going deeper
> Libraries that need a full generic type at a call site use a trick called a super type token. An anonymous subclass such as `new TypeRef<List<String>>() {}` is a class declaration, and its superclass `TypeRef<List<String>>` is recorded in its class file. A constructor in `TypeRef` calls `getClass().getGenericSuperclass()`, casts it to `ParameterizedType` and keeps the first type argument. Jackson's `TypeReference` and Gson's `TypeToken` work this way.

<Quiz id="q7" />

## Case study: a generic pipeline {#pipeline}

The best way to consolidate these rules is to design a small API with them. `Pipeline<T>` is a miniature of the [Streams API](/do-you-know-java-streams): it wraps a list and offers `map`, `filter`, `flatMap` and `fold`. For each method the design question is the same: which parameters produce values for the pipeline, which consume values from it, and what the result type should be.

A first draft declares every function parameter with exact type arguments, such as `<R> Draft<R> map(Function<T, R> f)`. It works with the functions its author tested, and fails the first time someone maps a `Draft<Integer>` with a `Function<Object, String>` that can describe anything: javac reports that a `Function<Object,String>` cannot be converted to a `Function<Integer,R>`. The fix belongs in the signature, and the caller should not have to change.

<details><summary>The draft and javac's message</summary>

```java id="pipeline-draft"
    static final class Draft<T> {
        private final List<T> items;

        Draft(List<T> items) {
            this.items = items;
        }

        <R> Draft<R> map(Function<T, R> f) {   // no wildcards
            return new Draft<>(items.stream().map(f).toList());
        }
    }

    static Draft<String> describeAll(Draft<Integer> ints) {
        Function<Object, String> describe = o -> "<" + o + ">";
        return ints.map(describe);             // rejected
    }
```

```text id="pipeline-draft-error" output-of="pipeline-draft"
PipelineDraft.java:24: error: method map in class Draft<T> cannot be applied to given types;
        return ints.map(describe);             // rejected
                   ^
  required: Function<Integer,R>
  found:    Function<Object,String>
  reason: cannot infer type-variable(s) R
    (argument mismatch; Function<Object,String> cannot be converted to Function<Integer,R>)
  where R,T are type-variables:
    R extends Object declared in method <R>map(Function<T,R>)
    T extends Object declared in class Draft
```

</details>

The corrected design applies PECS to every parameter:

- `of(Iterable<? extends T> source)` is the static factory. The source produces elements, so any iterable of `T` or of a subtype will do.
- `map` takes a `Function<? super T, ? extends R>` and returns a `Pipeline<R>`, exactly like `Stream.map`.
- `filter` takes a `Predicate<? super T>` and returns a `Pipeline<T>`, since a predicate only consumes.
- `flatMap` takes a function that consumes a `T` and produces an `Iterable` of `R`s. Its parameter type nests one wildcard inside another, and Figure 3 reads it from the outside in.
- `fold(R initial, f)` combines the elements into one value. Its `f` is a `BiFunction` whose two inputs are `? super R` (the accumulator) and `? super T` (an element) and whose output is `? extends R`.
- `forEach` takes a `Consumer<? super T>`, and `toList()` returns a `List<T>`.

The results are `Pipeline<R>`, `Pipeline<T>` and `List<T>`, without wildcards, as the rule from the [signatures section](#signatures) recommends.

![The flatMap parameter type, Function<? super T, ? extends Iterable<? extends R>>, printed in two lines at the top, with its three wildcards in three colours. A panel for the outer level, the function: ? super T "consumes a T, so a supertype is fine", and ? extends Iterable<...> "produces an iterable, so a List is fine". A panel for the inner level, inside the iterable: ? extends R "produces R values, so a subtype is fine". A last panel shows the demo's function digits, a Function<Integer, List<Integer>> with R = Number: Integer fits ? super Integer, List<Integer> fits ? extends Iterable, and Integer fits ? extends Number.](figures/flatmap-signature.svg)

*Figure 3. Each wildcard in the flatMap parameter answers the producer-or-consumer question at its own level.*

With these signatures, functions written for supertypes plug in wherever they make sense:

```java id="pipeline-demo"
        List<Integer> sizes = List.of(3, 14, 15, 92, 6);

        Function<Object, String> describe = o -> "<" + o + ">";
        Predicate<Number> big = n -> n.doubleValue() > 10;
        Function<Integer, List<Integer>> digits = n ->
                n.toString().chars().map(c -> c - '0').boxed().toList();
        BiFunction<Integer, Number, Integer> sum =
                (acc, n) -> acc + n.intValue();

        List<String> tags = Pipeline.of(sizes)
                .filter(big)                   // Predicate<Number>
                .map(describe)                 // Function<Object, ...>
                .toList();
        Pipeline<Number> allDigits = Pipeline.of(sizes)
                .flatMap(digits);        // List<Integer> -> Number
        int total = allDigits.fold(0, sum);  // BiFunction<?, Number, ?>
```

The function `digits` splits a number into its decimal digits with a short stream chain. The calls to `filter`, `map` and `flatMap` are ones that the draft would have rejected. The `fold` call happens to fit exact types, since `sum` is precisely a `BiFunction<Integer, Number, Integer>` and the pipeline holds `Number`s; the wildcards in `fold` matter for a function such as a `BiFunction<Number, Object, Integer>`, which the exact signature would refuse. The filter keeps the sizes above 10, which are 14, 15 and 92, and `describe` turns them into `<14>`, `<15>` and `<92>`. In `flatMap`, the target type `Pipeline<Number>` makes the compiler infer `R = Number`, and the `List<Integer>` that `digits` returns qualifies as an `Iterable<? extends Number>`. The digits of the five sizes are 3, 1, 4, 1, 5, 9, 2 and 6, and `fold` with the accumulator type `Integer` adds them to 31.

<details><summary>Output, and the Pipeline class</summary>

```text id="pipeline-out" output-of="pipeline-demo"
[<14>, <15>, <92>]
3 1 4 1 5 9 2 6 = 31
```

```java id="pipeline-full"
/** A small eager pipeline over a list, with PECS in every signature. */
public final class Pipeline<T> {

    private final List<T> items;

    private Pipeline(List<T> items) {
        this.items = items;
    }

    public static <T> Pipeline<T> of(Iterable<? extends T> source) {
        List<T> copy = new ArrayList<>();
        source.forEach(copy::add);             // T or any subtype
        return new Pipeline<>(copy);
    }

    public <R> Pipeline<R> map(Function<? super T, ? extends R> f) {
        List<R> out = new ArrayList<>(items.size());
        for (T item : items) {
            out.add(f.apply(item));
        }
        return new Pipeline<>(out);
    }

    public Pipeline<T> filter(Predicate<? super T> keep) {
        List<T> out = new ArrayList<>();
        for (T item : items) {
            if (keep.test(item)) {
                out.add(item);
            }
        }
        return new Pipeline<>(out);
    }

    public <R> Pipeline<R> flatMap(
            Function<? super T, ? extends Iterable<? extends R>> f) {
        List<R> out = new ArrayList<>();
        for (T item : items) {
            f.apply(item).forEach(out::add);
        }
        return new Pipeline<>(out);
    }

    public <R> R fold(R initial,
                      BiFunction<? super R, ? super T, ? extends R> f) {
        R acc = initial;
        for (T item : items) {
            acc = f.apply(acc, item);
        }
        return acc;
    }

    public void forEach(Consumer<? super T> action) {
        items.forEach(action);
    }

    public List<T> toList() {
        return List.copyOf(items);
    }
}
```

</details>

## Case study: a type-safe event bus {#event-bus}

The second case study combines PECS with type tokens, the `Class<T>` objects that stand in for a type at run time. An event bus lets parts of a program react to events without knowing about each other: handlers subscribe to a type of event, and publishers publish events without knowing who listens. The events here come from a ledger program and are an interface `LedgerEvent` with two records: `PostingAdded`, which holds an account name and an amount, and `PostingRemoved`, which holds an account name. A record is a compact class whose fields are listed in its header and which gets a constructor, accessors such as `amount()` and a `toString` automatically; [records](/java-records#anatomy) have their own chapter.

The subscription method is where the types must be right. A handler subscribed to `PostingAdded` must accept a `PostingAdded`, so it may be a `Consumer<PostingAdded>`, a `Consumer<LedgerEvent>` or a `Consumer<Object>`. A draft whose parameters are a `Class<E>` and a plain `Consumer<E>` rejects the call `subscribe(PostingAdded.class, trace)` with a `Consumer<Object>`, because `E` cannot be both `PostingAdded` and `Object`.

<details><summary>The draft and javac's message</summary>

```java id="bus-draft"
    static <E> void subscribe(Class<E> type, Consumer<E> handler) {
        // ...
    }

    static void register(Consumer<Object> trace) {
        subscribe(PostingAdded.class, trace);   // E = PostingAdded?
    }                                           // or Object?
```

```text id="bus-draft-error" output-of="bus-draft"
BusDraft.java:16: error: method subscribe in class BusDraft cannot be applied to given types;
        subscribe(PostingAdded.class, trace);   // E = PostingAdded?
        ^
  required: Class<E>,Consumer<E>
  found:    Class<PostingAdded>,Consumer<Object>
  reason: inference variable E has incompatible equality constraints Object,PostingAdded
  where E is a type-variable:
    E extends Object declared in method <E>subscribe(Class<E>,Consumer<E>)
```

</details>

The real bus declares the handler as `Consumer<? super E>` and keeps all handlers in one map:

```java id="bus-core"
    private final Map<Class<?>, List<Consumer<Object>>> handlers =
            new HashMap<>();

    public <E> void subscribe(Class<E> type,
                              Consumer<? super E> handler) {
        handlers.computeIfAbsent(type, t -> new ArrayList<>())
                .add(event -> handler.accept(type.cast(event)));
    }
```

Handlers of different types must share one map, and its value type is the honest one: handlers that accept any `Object`. What is stored is never the caller's handler itself. It is the small lambda in `subscribe`, which accepts an `Object`, converts it with `type.cast(event)` and only then calls the real handler. `Class.cast` checks the object at run time and returns it as an `E`, so there is no unchecked cast anywhere, and the public API is fully type-safe.

`publish(Object event)` delivers an event to the handlers registered for its class, for every superclass and for every interface, and returns the number of deliveries. It collects the types by walking up from the event's class: the class, its interfaces, then its superclass and that class's interfaces, up to `Object`. A record's superclass is `java.lang.Record`, which therefore appears in the walk, with no handlers.

![Two columns, one per published event. Left, PostingAdded: four boxes from top to bottom, PostingAdded, LedgerEvent, Record and Object, joined by downward arrows that follow the walk. Next to PostingAdded are the handlers totals and trace, next to LedgerEvent the handler audit, Record has none, and next to Object the handler trace again. A counter at the bottom reads 4 deliveries. Right, PostingRemoved: the boxes PostingRemoved (no handler), LedgerEvent (audit), Record (none) and Object (trace), and the counter reads 2 deliveries.](figures/event-bus.svg)

*Figure 4. publish walks from the event's class towards Object and calls the handlers registered at each step.*

The demo subscribes a `Consumer<Object>` named `trace` to `Object`, a `Consumer<LedgerEvent>` named `audit` to `LedgerEvent`, a `Consumer<PostingAdded>` named `totals` to `PostingAdded`, and `trace` a second time to `PostingAdded`, which only the wildcard allows. Publishing one `PostingAdded` makes 4 deliveries, and one `PostingRemoved` makes 2. `trace` sees the `PostingAdded` twice, and handlers for more specific types run first, because the walk starts at the event's own class. `EventBus` is ordinary single-threaded code; making it safe for concurrent publishers is a job for [the threads chapters](/introduction-to-multithreading-in-java).

<details><summary>The events, publish, the demo and its output</summary>

```java id="bus-events"
    interface LedgerEvent {}

    record PostingAdded(String account, double amount)
            implements LedgerEvent {}

    record PostingRemoved(String account) implements LedgerEvent {}
```

```java id="bus-publish"
    /** Returns the number of handlers that received the event. */
    public int publish(Object event) {
        int delivered = 0;
        for (Class<?> type : typesOf(event.getClass())) {
            for (Consumer<Object> h
                    : handlers.getOrDefault(type, List.of())) {
                h.accept(event);
                delivered++;
            }
        }
        return delivered;
    }

    /** The class, its superclasses, and all their interfaces. */
    private static Set<Class<?>> typesOf(Class<?> type) {
        Set<Class<?>> all = new LinkedHashSet<>();
        for (Class<?> c = type; c != null; c = c.getSuperclass()) {
            all.add(c);
            addInterfaces(c, all);
        }
        return all;
    }

    private static void addInterfaces(Class<?> c, Set<Class<?>> all) {
        for (Class<?> i : c.getInterfaces()) {
            if (all.add(i)) {
                addInterfaces(i, all);
            }
        }
    }
```

```java id="bus-demo"
        EventBus bus = new EventBus();
        Consumer<Object> trace =
                e -> System.out.println("trace:  " + e);
        Consumer<LedgerEvent> audit =
                e -> System.out.println("audit:  "
                        + e.getClass().getSimpleName());
        Consumer<PostingAdded> totals =
                e -> System.out.println("totals: +" + e.amount());

        bus.subscribe(Object.class, trace);
        bus.subscribe(LedgerEvent.class, audit);
        bus.subscribe(PostingAdded.class, totals);
        bus.subscribe(PostingAdded.class, trace);   // Consumer<Object>

        int a = bus.publish(new PostingAdded("Expenses:Food", 12.5));
        int b = bus.publish(new PostingRemoved("Expenses:Food"));
```

```text id="bus-out" output-of="event-bus-demo"
totals: +12.5
trace:  PostingAdded[account=Expenses:Food, amount=12.5]
audit:  PostingAdded
trace:  PostingAdded[account=Expenses:Food, amount=12.5]
audit:  PostingRemoved
trace:  PostingRemoved[account=Expenses:Food]
delivered 4 and 2
```

</details>

<Quiz id="q8" />

## A last exercise: zip {#zip}

**Problem.** Add a method `zip` to `Pipeline<T>` that combines the elements of this pipeline and another one pairwise with a function, and stops at the end of the shorter pipeline. It has two type parameters of its own, `U` for the other pipeline's elements and `R` for the results. Its parameter `other` has the type `Pipeline<? extends U>`, its parameter `f` is a `BiFunction` whose inputs are `? super T` and `? super U` and whose output is `? extends R`, and it returns a `Pipeline<R>`. Justify each wildcard, and say why the result has none.

> [!SOLUTION] Show solution
>
> 1. `other` only produces values for `zip`: each of its elements is read and handed to `f`. A producer gets `extends`, so `Pipeline<? extends U>` accepts a `Pipeline<Integer>` when `U` is `Number`.
> 2. `f` consumes one element of this pipeline, a `T`, so any function that accepts a supertype of `T` will do: `? super T`.
> 3. `f` also consumes one element of `other`, a `U`, so its second input is `? super U` for the same reason.
> 4. `f` produces the results, so it may return any subtype of `R`: `? extends R`.
> 5. The result is a `Pipeline<R>` without a wildcard. A wildcard there would push the uncertainty onto every caller, who could then no longer pass the result where a `Pipeline<R>` is expected.

The next chapter, [the collections framework](/collections-in-java), is full of such signatures: `addAll(Collection<? extends E>)`, `Collections.sort(List<T>)` with its recursive bound, and comparators that accept supertypes all follow the rules of this chapter.
