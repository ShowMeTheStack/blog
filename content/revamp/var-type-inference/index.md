---
title: "Local Type Inference with var"
slug: "var-type-inference"
date: "2026-12-14"
updated: "2026-12-14"
description: "Since Java 10, var lets the compiler take a local variable's type from its initializer. This chapter gives the exact rules, shows what gets inferred with literals, diamonds, anonymous classes and mixed types, and explains when var makes code clearer and when it hides what a reader needs."
tags: [java, var, type-inference, local-variables, diamond, anonymous-classes, intersection-types, style]
series: "Java"
series_order: 16
teaches: [var-local-inference, var-rules-and-restrictions, var-with-diamond-and-anonymous-types, var-style-guidelines]
mentions: [target-typing, diamond-and-type-inference, anonymous-classes, intersection-types, compound-assignment-implicit-cast, try-with-resources, for-while-do-enhanced-for, method-overloading-resolution, java-ternary-operator, binary-numeric-promotion, local-and-nested-records, var-and-unnamed-lambda-parameters, record-patterns]
prerequisites: [anonymous-classes, try-with-resources, compound-assignment-implicit-cast, method-overloading-resolution]
merged_from: []
---

A declaration of a map from strings to numbers with explicit types names the type `HashMap<String, Integer>` twice, once for the variable and once for the object it is initialized with. Java has let the compiler work out types in other places for a long time: the type arguments of generic method calls since Java 5, the diamond `<>` since Java 7, and the parameter types of lambda expressions since Java 8. Local variables were the obvious gap, and Java 10 closed it. In a local variable declaration with an initializer, the word `var` asks the compiler to use the type of the initializer.

The feature is small, but it changes the look of a lot of code, and many later chapters of the series use it. This chapter states the rules precisely, shows what the compiler infers in the cases that surprise people, and then turns to the question that matters more in practice: when `var` helps a reader and when it hides something the reader needs.

**Prerequisites:** [anonymous classes](/packages-nested-classes-and-access-control-in-java#local-anonymous), [try-with-resources](/java-exception-handling#try-with-resources), [compound assignment](/java-operators-and-expressions#compound-assignment) and [overloading](/introduction-to-classes-objects-in-java#resolution). Generic types appear only as you have used them so far: read `ArrayList<String>` as "an `ArrayList` that holds strings". How generics work is the subject of [generics in Java](/generics-in-java).

## var declares a static type {#static-type}

Here are four local variables declared with `var`. The comment after each one names the type the compiler gives it.

```java id="var-basics"
        var message = "hello";                  // String
        var count = 3;                          // int
        var names = new ArrayList<String>();    // ArrayList<String>
        var lengths = new HashMap<String, Integer>();
        names.add(message);
        lengths.put(message, message.length());
```

The type of `lengths` is `HashMap<String, Integer>`, the class named in the constructor call. In each line the compiler looks at the initializer, works out its static type, and gives the variable exactly that type, as if you had written it out. This happens once, at compile time, and the variable keeps that type for its whole life. `names` is an `ArrayList<String>` from its declaration to the end of its block, so `names.add(42)` is rejected just as it would be with the type written out.

![Three stacked boxes. The first shows the source line var names = new ArrayList<String>(). An arrow labelled "javac takes the type of the initializer" leads to the second box, which shows the declaration the compiler records: ArrayList<String> names = new ArrayList<String>(). An arrow labelled "every later use is checked against it" leads to the third box: names.add("Dune") is accepted, and names = "Dune" is rejected because a String is not an ArrayList<String>.](figures/static-type.svg)

*Figure 1. `var` is replaced by the initializer's type at compile time, and every later use is checked against that type.*

A common interview question asks whether `var` makes Java dynamically typed, as JavaScript or Python are. It does not. In a dynamically typed language a variable has no type of its own, and the value it holds decides what operations are allowed when the program runs. A Java variable declared with `var` has one static type, fixed by the compiler, and every use of it is checked against that type before the program runs. Assigning an `int` to a `var` that was initialized with a string is a compile-time error.

The type that `var` copies is the static type of the initializer, the type the compiler can see. The class of the object that will be there when the program runs does not matter. If a method `findTitle()` is declared to return `CharSequence`, then `var title = findTitle();` declares a `CharSequence`, even if the method actually returns a `String`, and calling a `String`-only method such as `strip()` on `title` does not compile.

Two more details follow from "the type of the initializer". First, for a constructor call the type is the class on the right, which is often more specific than the type you would have written. A variable `waitingList` initialized with `new ArrayList<String>()` is an `ArrayList<String>`, so assigning a `LinkedList<String>` to `waitingList` later fails, although both are lists. Second, `var` says nothing about whether the variable may change. A `var` variable can be reassigned like any other local, with a value of the same type. Write `final var` for a variable that is assigned once. A `final var` initialized with a constant, such as `final var ten = 10;`, is a constant variable like `final int ten = 10;`, so `byte b = ten;` compiles.

<details><summary>Both mistakes and the compiler's messages</summary>

```java title="NotDynamic.java"
import java.util.ArrayList;
import java.util.LinkedList;

public class NotDynamic {
    public static void main(String[] args) {
        var title = "Dune";
        title = 42;                                 // title is a String
        var waitingList = new ArrayList<String>();
        waitingList = new LinkedList<String>();     // waitingList is an ArrayList
        System.out.println(title + waitingList);
    }
}
```

```console id="not-dynamic-errors" output-of="not_dynamic_errors"
$ javac NotDynamic.java
NotDynamic.java:7: error: incompatible types: int cannot be converted to String
        title = 42;                                 // title is a String
                ^
NotDynamic.java:9: error: incompatible types: LinkedList<String> cannot be converted to ArrayList<String>
        waitingList = new LinkedList<String>();     // waitingList is an ArrayList
                      ^
2 errors
```

</details>

Because the type is settled before any code is generated, `var` leaves no trace in the class file. A method written with `var` compiles to the same bytecode as the same method with the types spelled out, so `var` costs nothing at run time and gains nothing either. It is a convenience for the person writing the source code.

> [!REALRUN] On a real machine
> Two copies of a small class `Loans`, one declaring its locals as `ArrayList<String>`, `int` and `String` and the other declaring the same locals with `var`, were compiled with JDK 25 and compared byte by byte:
>
> ```console id="same-bytes" output-of="same_bytes"
> $ javac explicit/Loans.java
> $ javac inferred/Loans.java
> $ cmp explicit/Loans.class inferred/Loans.class && echo "identical class files"
> identical class files
> ```

> [!DEEPER] Going deeper
> `var` is not a reserved keyword such as `int` or `class`. The language specification calls it a contextual keyword, and the proposal that introduced it called it a *reserved type name*. It may not be used as the name of a class, interface or type parameter, but it can still name a variable, a method or a package. The designers chose this so that existing code with a variable or method called `var` kept compiling when Java 10 arrived. They also considered adding `val` or `let` for variables that cannot change, as Scala and Kotlin have, and kept only `var`; `final var` covers that case.

<Quiz id="q1" />

## Where var is allowed {#allowed}

`var` replaces the type in four kinds of declaration:

- a local variable declaration with an initializer, inside a method, constructor or initializer block;
- the header of a basic `for` loop, as in `for (var i = 0; i < count; i++)`;
- the header of an enhanced `for` loop, as in `for (var entry : lengths.entrySet())`;
- a resource in try-with-resources, as in `try (var reader = ...)`.

Loops are where `var` helps most. Without it, the enhanced `for` over `lengths.entrySet()` needs `Map.Entry<String, Integer>` in its header, and with nested generic types the header can be longer than the loop body. The loop variable of an enhanced `for` gets the element type of the array or collection, here `Map.Entry<String, Integer>`.

> [!WARNING]
> In a basic `for` loop the counter's type comes from its start value, and the loop bound plays no part. In `for (var i = 0; i < limit; i++)` with a `long` limit of 3,000,000,000, `i` is an `int`. Its largest value is $2^{31} - 1 = 2147483647$, which is below the limit, so `i++` [wraps around](/java-operators-and-expressions#overflow) to a negative number and the condition never becomes false: the loop never ends. Write `var i = 0L` or `long i = 0` when the bound is a `long`.

<details><summary>The loops and the resource, continuing the program above</summary>

```java id="var-loops"
        for (var i = 0; i < count; i++) {           // int
            lengths.put(message + i, i);
        }
        for (var entry : lengths.entrySet()) {      // Map.Entry<..>
            if (entry.getValue() > 0) {
                System.out.print(entry.getKey() + " ");
            }
        }
        System.out.println();
```

```java id="var-resources"
        try (var reader = new BufferedReader(
                new StringReader("first\nsecond"))) {
            var first = reader.readLine();
            System.out.println(first);
        }
```

```java id="var-name"
        var var = "var is a reserved type name, not a keyword";
        System.out.println(var);
```

The program prints the keys whose value is positive, then the first line read, then the string held by the variable called `var`. The keys come out in the order of the `HashMap`, which is unspecified, so another JDK may list them differently.

```text id="var-basics-out" output-of="varbasics"
hello1 hello2 hello
first
var is a reserved type name, not a keyword
```

</details>

Two more places accept `var` and belong to later chapters. Since Java 11 it may declare the parameters of a lambda expression, which [lambda expressions in depth](/lambda-expressions-in-depth#var-unnamed) explains. Since Java 21 it may appear inside a record pattern, which [record and unnamed patterns](/record-and-unnamed-patterns#inference) covers.

## Where var is rejected, and why {#rejected}

Since the type comes from the initializer and from nothing else, the initializer must exist, and it must have a type that the compiler can work out without looking anywhere else. Nearly every restriction follows from that one rule. The jshell session below triggers the common errors one after another.

```text id="rules-jsh" output-of="rules"
jshell> var total;
|  Error:
|  cannot infer type for local variable total
|    (cannot use 'var' on variable without initializer)
|  var total;
|  ^--------^

jshell> var nothing = null;
|  Error:
|  cannot infer type for local variable nothing
|    (variable initializer is 'null')
|  var nothing = null;
|  ^-----------------^

jshell> var twice = (int x) -> x * 2;
|  Error:
|  cannot infer type for local variable twice
|    (lambda expression needs an explicit target-type)
|  var twice = (int x) -> x * 2;
|  ^---------------------------^

jshell> class Box { var size = 1; }
|  Error:
|  'var' is not allowed here
|  class Box { var size = 1; }
|              ^-^

jshell> var var = 42
var ==> 42
```

The first line has no initializer, so there is nothing to take a type from. In the second, `null` has a type of its own, the null type, but no variable can usefully have it, so the compiler refuses. A cast fixes it: `var none = (String) null;` declares a `String`. The third line is a lambda expression, a short function written inline, which [the functional chapters](/introduction-to-functional-programming-in-java#target-typing) introduce. A lambda has no type until the place it is assigned to gives it one, and `var` gives it none. Even the explicit parameter type `int x` does not help, because it fixes the parameter and leaves open which interface the lambda implements.

The fourth line puts `var` on a field. Fields, method parameters and return types are part of a class's interface to other code, and their types are meant to be written out, so `var` is not allowed there at all. The last line compiles: since `var` is a contextual keyword and not a reserved one, a variable may still be called `var`.

The same reasoning rules out the remaining cases, which the program below collects:

| Allowed | Rejected |
|---|---|
| `var count = 3;` | `var count;` |
| `var none = (String) null;` | `var nothing = null;` |
| `var codes = new int[] {101, 102};` | `var codes = {101, 102};` |
| `final var limit = 3;` | `var first = 1, second = 2;` |
| `var var = 42;` | `class var {}` |
| local variables, loop headers, resources | fields, parameters, return types, `catch` parameters |

An array initializer such as `{101, 102}` has no type until a declared array type gives it one, which is why `var` needs the full `new int[] {101, 102}`. A compound declaration with `var` is refused, so each variable needs its own declaration. Brackets after the name, as in `var shelf[]`, are refused because `var` must stand for the whole type. A method reference has no type of its own, just like a lambda. A variable cannot appear in its own initializer, because its type would depend on itself. A `catch` parameter must be declared with an exception type, since that type decides which exceptions the clause catches.

<details><summary>Every rejected case with the compiler's messages</summary>

```java title="Rejected.java"
public class Rejected {
    static class var { }                         // a class named var
    static void lend(var title) { }              // a parameter
    static var nextCode() { return 103; }        // a return type

    public static void main(String[] args) {
        var first = 101, second = 102;           // two variables at once
        var shelf[] = new int[3];                // brackets on the name
        try {
            lend("Dune");
        } catch (var e) {                        // a catch parameter
        }
    }
}
```

```java title="NoType.java"
public class NoType {
    public static void main(String[] args) {
        var codes = {101, 102};                  // an array initializer
        var larger = Math::max;                  // a method reference
        var count = count + 1;                   // refers to itself
        var none = (String) null;                // compiles: a String
        var numbers = new int[] {101, 102};      // compiles: an int[]
    }
}
```

javac stops after the errors in the structure of `Rejected.java`, so the type errors of `NoType.java` are in a file of their own.

```console id="rejected-errors" output-of="rejected_errors"
$ javac Rejected.java
Rejected.java:2: error: 'var' not allowed here
    static class var { }                         // a class named var
                 ^
  as of release 10, 'var' is a restricted type name and cannot be used for type declarations
Rejected.java:3: error: 'var' is not allowed here
    static void lend(var title) { }              // a parameter
                     ^
Rejected.java:4: error: 'var' is not allowed here
    static var nextCode() { return 103; }        // a return type
           ^
Rejected.java:7: error: 'var' is not allowed in a compound declaration
        var first = 101, second = 102;           // two variables at once
        ^
Rejected.java:8: error: 'var' is not allowed as an element type of an array
        var shelf[] = new int[3];                // brackets on the name
        ^
Rejected.java:11: error: 'var' is not allowed here
        } catch (var e) {                        // a catch parameter
                 ^
6 errors
$ javac NoType.java
NoType.java:3: error: cannot infer type for local variable codes
        var codes = {101, 102};                  // an array initializer
            ^
  (array initializer needs an explicit target-type)
NoType.java:4: error: cannot infer type for local variable larger
        var larger = Math::max;                  // a method reference
            ^
  (method reference needs an explicit target-type)
NoType.java:5: error: cannot infer type for local variable count
        var count = count + 1;                   // refers to itself
            ^
  (cannot use 'var' on self-referencing variable)
3 errors
```

</details>

<Quiz id="q2" />

## Literals decide the type {#literals}

With an explicit type, the declaration states what the variable holds. With `var`, the literal on the right decides, and the difference between `0` and `0.0` is easy to miss. In the jshell session below, a counter is declared and then a fraction is added to it, once with `+=` and once with a plain assignment.

```text id="inference-jsh" output-of="inference"
jshell> var total = 0;
total ==> 0

jshell> total += 2.5
$1 ==> 2

jshell> total = total + 2.5
|  Error:
|  incompatible types: possible lossy conversion from double to int
|  total = total + 2.5
|          ^---------^
```

The literal `0` is an `int`, so `total` is an `int`. The compound assignment `total += 2.5` compiles because, as [operators and expressions](/java-operators-and-expressions#compound-assignment) showed, `a += b` means `a = (int) (a + b)` for an `int` variable `a`. The sum $0 + 2.5 = 2.5$ is cast back to `int` and `total` becomes 2, with no error and no warning by default. The plain assignment on the next line has no hidden cast, so the compiler rejects it. Recent versions of javac can warn about the silent truncation when asked with `-Xlint:lossy-conversions`. With `int total = 0;` the trap is visible in the declaration; with `var total = 0;` it depends on the reader noticing that `0` is not `0.0`.

The same rule, "the type of the expression on the right", gives these results:

- `var ratio = 1 / 4;` is the `int` 0, because both operands are `int` and integer division drops the fraction. `var exact = 1 / 4.0;` is the `double` 0.25.
- `var letter = 'x';` is a `char`, but `var code = 'x' + 1;` is the `int` 121, since arithmetic promotes a `char` to `int`.
- `var copies = (byte) 7;` is a `byte`. Without the cast the literal is an `int`.
- `var big = 3_000_000_000L;` is a `long`. Without the `L` the program does not compile, because a literal without a suffix is an `int`, and javac reports "integer number too large".
- `var either = args.length > 0 ? 1 : 2L;` is a `long`. The two branches of the [conditional operator](/java-operators-and-expressions#ternary) are an `int` and a `long`, and binary numeric promotion makes the result a `long` whichever branch is taken.

You can check such claims by letting the compiler pick an overload. Overload resolution uses the static type of the argument, so a set of methods `type(int)`, `type(long)` and so on reports the type the compiler inferred.

<details><summary>A program that prints each inferred type</summary>

```java title="WhichType.java"
public class WhichType {
    static String type(byte value)   { return "byte"; }
    static String type(char value)   { return "char"; }
    static String type(int value)    { return "int"; }
    static String type(long value)   { return "long"; }
    static String type(double value) { return "double"; }

    public static void main(String[] args) {
        var ratio = 1 / 4;
        var exact = 1 / 4.0;
        var code = 'x' + 1;
        var letter = 'x';
        var copies = (byte) 7;
        var big = 3_000_000_000L;
        var either = args.length > 0 ? 1 : 2L;
        System.out.println("1 / 4          " + type(ratio) + " " + ratio);
        System.out.println("1 / 4.0        " + type(exact) + " " + exact);
        System.out.println("'x' + 1        " + type(code) + " " + code);
        System.out.println("'x'            " + type(letter) + " " + letter);
        System.out.println("(byte) 7       " + type(copies) + " " + copies);
        System.out.println("3_000_000_000L " + type(big) + " " + big);
        System.out.println("cond ? 1 : 2L  " + type(either) + " " + either);
    }
}
```

```text output-of="WhichType"
1 / 4          int 0
1 / 4.0        double 0.25
'x' + 1        int 121
'x'            char x
(byte) 7       byte 7
3_000_000_000L long 3000000000
cond ? 1 : 2L  long 2
```

</details>

<Quiz id="q3" />

<Quiz id="q4" />

## var with the diamond {#diamond}

The diamond lets you leave out the type arguments of a constructor call, because the compiler works them out from the declared type on the left and from the constructor's arguments. `List<String> strict = new ArrayList<>();` creates an `ArrayList<String>`. Combine `var` with an empty diamond and no constructor arguments, and the compiler has nothing to work from.

```java id="var-diamond"
        var loose = new ArrayList<>();          // ArrayList<Object>!
        loose.add("text");
        loose.add(42);                          // compiles: Object
        var strict = new ArrayList<String>();   // ArrayList<String>
        strict.add("text");
```

With no information about the element type, the compiler falls back to the most general type the type parameter allows, which for `ArrayList` is `Object`. A constructor argument can still supply the type: `var copy = new ArrayList<>(strict);` is an `ArrayList<String>`, because `strict` is one. The trap is a diamond whose arguments say nothing about the element type, most often an empty one. `loose` is therefore an `ArrayList<Object>` and accepts a string and an `Integer` side by side; printing both lists gives `[text, 42] [text]`. The mistake shows up only later, when code that expects strings gets an `Integer` out of the list.

![Two rows. Top row: List<String> strict = new ArrayList<>(). An arrow carries String from the declared type on the left into the empty diamond on the right, and the result reads ArrayList<String>. Bottom row: var loose = new ArrayList<>(). Both sides are empty, so the diamond falls back to Object and the result reads ArrayList<Object>, which accepts "text" and 42 alike.](figures/diamond.svg)

*Figure 2. The diamond takes its type argument from the declared type. With `var` and an empty diamond nothing supplies it, so the argument becomes `Object`.*

The rule of thumb is one shortcut per declaration. Write `var` with explicit type arguments, as in `var strict = new ArrayList<String>();`, or keep the declared type and the diamond, as in `List<String> strict = new ArrayList<>();`, but avoid using both at once. Factory methods behave the same way: `var empty = List.of();` is a `List<Object>`, because no argument says what the list should hold. How the compiler infers type arguments in general is part of [generics in Java](/generics-in-java#inference).

<Quiz id="q5" />

## Types you cannot write {#non-denotable}

Some expressions have a type that no declaration can name. Such types are called *non-denotable*. A variable with an explicit type cannot hold one exactly, but `var` can, because it copies whatever type the compiler computed.

### Anonymous classes {#anonymous}

An [anonymous class](/packages-nested-classes-and-access-control-in-java#local-anonymous) has a type with no name. With `var`, the variable gets that type, and so the members the anonymous class adds are visible through it.

```java id="var-anonymous"
        var counter = new Object() {            // a type with no name
            int hits;
            void hit() { hits++; }
        };
        counter.hit();
        counter.hit();
        System.out.println(counter.hits);       // members visible
```

The program prints 2. Declared as `Object counter = new Object() { ... };`, the same code would not compile at `counter.hit()`, because the static type `Object` has no method `hit`. The trick works only inside one method, since the type cannot leave it through a parameter or a return type. A local record, available since Java 16 and covered in [records](/java-records#local), says the same thing with a name and is usually the clearer choice.

### Intersection types {#intersection}

Some expressions combine values of different types. `List.of(1, "two")` builds a list from an `Integer` and a `String`, and the compiler has to choose one element type for it, so it looks for the most specific type that both values share. For an `Integer` and a `String` there is no single class below `Object` that both extend, but they implement several interfaces in common: `Serializable`, `Comparable` and the two interfaces `Constable` and `ConstantDesc` that Java 12 added for describing constants. The inferred type is all of these at once: a type that is an `Object`, a `Serializable`, a `Comparable` of something, a `Constable` and a `ConstantDesc`. Such a combination is called an *intersection type*, and Java writes it with `&` between the parts; [generics in depth](/generics-in-depth#intersection) shows the other places where intersection types appear.

![Two boxes at the top list the supertypes of Integer (Number, Comparable<Integer>) and of String (CharSequence, Comparable<String>). Arrows from both lead down to a box of the supertypes they share: Object, Serializable, Comparable<? extends …>, Constable and ConstantDesc. An arrow from that box leads to the result: the element type of List.of(1, "two") is the intersection of the shared types, which the compiler calls INT#1.](figures/intersection.svg)

*Figure 3. The element type of a list holding an `Integer` and a `String` is the intersection of the supertypes the two classes share.*

`List.of(1, "two")` is therefore a list of that intersection type, and `var mixed = List.of(1, "two");` gives `mixed` exactly that type. An element read from it can be stored in a variable of any one of the shared types, such as `Serializable`, `Comparable<?>` or `Constable`, but not in an `Integer` or a `String` variable without a cast.

<details><summary>Using the list of mixed types</summary>

```java id="var-intersection"
        var mixed = List.of(1, "two");      // List<Serializable & ...>
        Serializable first = mixed.get(0);
        Comparable<?> second = mixed.get(1);
        System.out.println(first + " " + second);
```

```text id="var-intersection-out" output-of="varinference"
1 two
```

</details>

### Asking the compiler {#ask}

When you are not sure what the compiler inferred, an IDE shows it when you hover over the variable. The compiler will also tell you if you ask it the right way: assign the variable to something of an unrelated type, such as `String`, and read the error message.

```text id="showtype-err" output-of="showtype"
ShowType.java:13: error: incompatible types: ArrayList<Object> cannot be converted to String
        String s1 = list;                   // what is list?
                    ^
ShowType.java:14: error: incompatible types: List<INT#1> cannot be converted to String
        String s2 = mixed;                  // and mixed?
                    ^
  where INT#1,INT#2 are intersection types:
    INT#1 extends Object,Serializable,Comparable<? extends INT#2>,Constable,ConstantDesc
    INT#2 extends Object,Serializable,Comparable<?>,Constable,ConstantDesc
```

<details><summary>The two declarations being asked about</summary>

```java id="showtype-src"
        var list = new ArrayList<>();
        var mixed = List.of(1, "two");
        String s1 = list;                   // what is list?
        String s2 = mixed;                  // and mixed?
```

</details>

The first message confirms the diamond result, `ArrayList<Object>`. In the second, `INT#1` is the compiler's name for the intersection type, and the `where` clause spells it out. `Comparable<? extends INT#2>` says the elements are comparable with something of a similar intersection type; the compiler stops the recursion one level down with `Comparable<?>`.

> [!DEEPER] Going deeper
> The precise rule for the inferred type is the *upward projection* of the initializer's type. Most of the time that is the type itself. It differs when the initializer's type mentions a wildcard that the compiler has turned into a fresh internal type, called a capture variable, such as the element type of a `List<?>`. A variable declared with `var` never receives such an internal type; the compiler replaces it by the nearest type you could have written. Reading an element of a `List<?>` into a `var` gives an `Object`. Wildcards and capture are covered in [generics in depth](/generics-in-depth#capture).

Lambda expressions and method references are the opposite case. They have no type of their own until a target type supplies one, so `var` cannot hold them at all. You declare the functional interface type instead, as the [functional chapters](/introduction-to-functional-programming-in-java#target-typing) will show. A cast also gives a lambda a target, but it only moves the type to a place where it is harder to read.

<Quiz id="q6" />

## When var helps and when it hides {#style}

Code is read far more often than it is written, and `var` saves writing. The question to ask each time is whether it also helps reading, or at least does not hurt it. The style guide that the OpenJDK team published for `var` gives four principles and seven guidelines. The six rules below are based on it and cover the cases that come up at this point in the series.

1. **Use it when the initializer shows the type.** A constructor call, a factory such as `List.of`, a literal or a cast already names the type, and repeating it on the left adds nothing.
2. **Write the type when it matters and the initializer does not show it.** A method name rarely says what the method returns.
3. **Choose names that carry the information the type no longer does**: `orders`, `revenue` and `loansByMember` tell a reader more than `data`, `result` and `map`.
4. **Keep scopes small.** A `var` declared three lines above its use is easy to follow; one declared forty lines above is not.
5. **Watch literals.** As the previous sections showed, `0` and `0.0`, `1 / 4` and `3_000_000_000L` decide the type.
6. **Remember that the type follows the initializer.** If a method that returned a list is changed to return something else, every `var` holding its result silently changes type, and the error, if any, appears far from the change. Keep explicit types where code meets other code.

Rule 2 is the one most often broken. The first two lines below come from a program that loads a list of orders and adds up their amounts. They compile and run, but a reader cannot tell what `data` and `result` are without opening `load` and `compute`. The last two lines say it in the declaration.

```java id="var-style"
        var data = load();                  // a List? a Set? of what?
        var result = compute(data);         // int? double? BigDecimal?
        List<Order> orders = load();
        BigDecimal revenue = compute(orders);
```

Where `var` does help is in removing noise that says nothing a reader needs. The library program below counts loans per member. With explicit types, `Map<String, Integer>` appears in the map's declaration and `Map.Entry<String, Integer>` in the second loop header. With `var`, the only type written out is the one in the constructor call, which defines the shape of the result, and the names do the explaining. Both versions print `asha 3`, `meera 1` and `ravi 1`, in that order, since a [`TreeMap`](/collections-in-java#maps) keeps its keys sorted.

<details><summary>The loan counter with explicit types and with var</summary>

```java title="LoanCounts.java"
import java.util.List;
import java.util.Map;
import java.util.TreeMap;

public class LoanCounts {
    public static void main(String[] args) {
        List<String> borrowers = List.of("asha", "ravi", "asha", "meera", "asha");
        Map<String, Integer> loans = new TreeMap<>();
        for (String member : borrowers) {
            loans.put(member, loans.getOrDefault(member, 0) + 1);
        }
        for (Map.Entry<String, Integer> entry : loans.entrySet()) {
            System.out.println(entry.getKey() + " " + entry.getValue());
        }
    }
}
```

```java title="LoanCountsVar.java"
import java.util.List;
import java.util.TreeMap;

public class LoanCountsVar {
    public static void main(String[] args) {
        var borrowers = List.of("asha", "ravi", "asha", "meera", "asha");
        var loans = new TreeMap<String, Integer>();
        for (var member : borrowers) {
            loans.put(member, loans.getOrDefault(member, 0) + 1);
        }
        for (var entry : loans.entrySet()) {
            System.out.println(entry.getKey() + " " + entry.getValue());
        }
    }
}
```

```text output-of="LoanCountsVar"
asha 3
meera 1
ravi 1
```

</details>

In the `var` version, `loans` is a `TreeMap<String, Integer>` where the explicit version declared a `Map<String, Integer>`. You may have learned to program to interfaces and declare the interface type. That advice protects the parts of a class that other code depends on, such as fields, parameters and return types. A local variable is not part of any interface, so the more specific type does no harm there.

<Quiz id="q7" />

## When var changes which method runs {#overloads}

Replacing an explicit type with `var` usually changes nothing but the text. It can change behaviour when the inferred type differs from the type that was written and the variable is later passed to an overloaded method, because the compiler chooses an overload by the static type of the argument.

**Problem.** A clerk program declares one list with an explicit interface type and one with `var`, and does the same for a fine in rupees. Predict the two lines it prints.

```java title="Overloads.java"
import java.util.ArrayList;
import java.util.List;

public class Overloads {
    static String describe(List<String> titles)      { return "List"; }
    static String describe(ArrayList<String> titles) { return "ArrayList"; }
    static String charge(int rupees)  { return "int " + rupees; }
    static String charge(long rupees) { return "long " + rupees; }

    public static void main(String[] args) {
        List<String> declared = new ArrayList<>();
        var inferred = new ArrayList<String>();
        System.out.println(describe(declared) + " " + describe(inferred));

        long fine = 5;
        var sameFine = 5;
        System.out.println(charge(fine) + " " + charge(sameFine));
    }
}
```

> [!SOLUTION] Show solution
>
> 1. `declared` has the static type `List<String>`, although the object is an `ArrayList`. Overload resolution happens at compile time and looks only at the static type, so `describe(declared)` calls `describe(List<String>)` and returns `List`.
> 2. `inferred` has the static type `ArrayList<String>`, the type of its initializer. Both overloads accept it, and the compiler picks the most specific one, `describe(ArrayList<String>)`, which returns `ArrayList`.
> 3. `fine` is declared `long`, so `charge(fine)` calls `charge(long)`. `sameFine` is initialized with the literal `5`, an `int`, so `charge(sameFine)` calls `charge(int)`.
> 4. The program prints `List ArrayList` on the first line and `long 5 int 5` on the second. Changing `List<String> declared` to `var declared = new ArrayList<String>();` would switch the first call to the other overload, and changing `long fine = 5;` to `var fine = 5;` would switch the third, both without any compiler message.

<details><summary>Output of Overloads.java</summary>

```text output-of="Overloads"
List ArrayList
long 5 int 5
```

</details>

Well-designed overloads do the same job for related types, so in most code this switch changes nothing visible. Where overloads do behave differently, as here, keep the explicit type. The [first gotchas chapter](/java-gotchas#arithmetic-puzzles) returns to `var` with a short puzzle among its predict-the-output exercises on types and boxing.

<Quiz id="q8" />
