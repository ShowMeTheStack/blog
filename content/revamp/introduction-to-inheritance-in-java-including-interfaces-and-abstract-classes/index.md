---
title: "Inheritance and Polymorphism: extends, super, Overriding and Dynamic Dispatch"
slug: "introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes"
date: "2024-12-18T03:22:44.370Z"
updated: "2026-12-14"
description: "How one Java class extends another: what a subclass inherits, the rules for overriding, how dynamic dispatch picks a method body at run time while overloads, static methods and fields are fixed at compile time, how constructors run along the chain, and how upcasts and downcasts behave."
tags: [java, inheritance, polymorphism, method-overriding, dynamic-dispatch, constructors, casting]
series: "Java"
series_order: 7
teaches: [extends-and-super, method-overriding-rules, override-annotation, covariant-return-types, dynamic-method-dispatch, overload-resolution-vs-dispatch, static-method-hiding, field-hiding, constructor-chaining, overridable-calls-in-constructors, upcasting-downcasting]
mentions: [inheritance-overview, is-a-vs-has-a, object-class-methods, multiple-inheritance-of-type, interfaces-default-static-private-methods, access-modifier-matrix, method-overloading-resolution, default-constructor-vs-no-arg, varargs-methods, wrapper-classes-and-autoboxing, flexible-constructor-bodies, final-variables-methods-classes, instanceof-pattern-matching, sealed-classes, overloading-vs-overriding]
prerequisites: [introduction-to-object-oriented-programming-using-java, introduction-to-classes-objects-in-java]
merged_from: [introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes]
---

A library lends books and DVDs. Both have a catalog number and a title, both can be described in one line, and both earn a fine when they come back late. If a `Book` class and a `Dvd` class each declare those fields and methods, every change and every bug fix has to be made twice. Inheritance lets you write the shared part once, in a class `LibraryItem`, and declare `Book` and `Dvd` as kinds of `LibraryItem` that add or change only what is different about them.

The [chapter on thinking in objects](/introduction-to-object-oriented-programming-using-java#is-a-has-a) introduced this as the is-a relationship. This chapter covers the mechanics Java gives it: `extends` and `super`, the rules for overriding a method, how the JVM chooses which method body runs, which decisions the compiler makes before the program starts, how constructors run along a chain of classes, and how casts move a reference up and down that chain.

**Prerequisites:** [Classes and objects](/introduction-to-classes-objects-in-java) for constructors, `this`, `static`, `final` and method overloading.

## Extending a class {#extends}

A class names its superclass with the keyword `extends`. The subclass receives the accessible fields and methods of the superclass as its own members, adds new ones, and may replace inherited methods with its own versions. In the program below, `LibraryItem` has two private fields, `catalogNumber` and `title`, a constructor that sets them, a method `describe()` that returns the two as one string, and a method `finePerDay()` that returns 2, the fine in rupees for each day an item is late. These are the two subclasses:

```java id="library-key"
class Book extends LibraryItem {
    private final String author;

    Book(int catalogNumber, String title, String author) {
        super(catalogNumber, title);
        this.author = author;
    }

    @Override
    String describe() { return super.describe() + " by " + author; }
}

class Dvd extends LibraryItem {
    Dvd(int catalogNumber, String title) {
        super(catalogNumber, title);
    }

    @Override
    int finePerDay() { return 10; }
}
```

<details><summary>Full program</summary>

```java title="Library.java"
class LibraryItem {
    private final int catalogNumber;
    private final String title;

    LibraryItem(int catalogNumber, String title) {
        this.catalogNumber = catalogNumber;
        this.title = title;
    }

    String describe() { return catalogNumber + " " + title; }

    int finePerDay() { return 2; }
}

class Book extends LibraryItem {
    private final String author;

    Book(int catalogNumber, String title, String author) {
        super(catalogNumber, title);
        this.author = author;
    }

    @Override
    String describe() { return super.describe() + " by " + author; }
}

class Dvd extends LibraryItem {
    Dvd(int catalogNumber, String title) {
        super(catalogNumber, title);
    }

    @Override
    int finePerDay() { return 10; }
}

public class Library {
    public static void main(String[] args) {
        Book dune = new Book(101, "Dune", "Frank Herbert");
        Dvd up = new Dvd(102, "Up");
        int daysLate = 3;
        System.out.println(dune.describe() + ", fine " + dune.finePerDay() * daysLate);
        System.out.println(up.describe() + ", fine " + up.finePerDay() * daysLate);
    }
}
```

</details>

`main` creates the book 101 and the DVD 102 and prints each description with the fine for 3 days:

```text output-of="Library"
101 Dune by Frank Herbert, fine 6
102 Up, fine 30
```

Four mechanisms are at work in this short program.

- `Book` declares no `finePerDay()`, so it uses the inherited one: 2 rupees a day, 6 for 3 days.
- `Dvd` **overrides** `finePerDay()` with its own version, which returns 10, so the fine for 3 days is 30.
- `Book` overrides `describe()`, and its version calls `super.describe()` to run the `LibraryItem` version first and then appends the author.
- Each constructor begins with `super(catalogNumber, title)`, which runs the `LibraryItem` constructor. Constructors are not inherited, so every class declares its own; [the section on constructors](#constructors) shows how they run along the chain.

**What a subclass inherits.** A subclass inherits the members of its superclass that it can access: public and protected members always, and package-private members (no modifier) when both classes are in the same package. Private members are not inherited. A `Book` object still contains the private fields `catalogNumber` and `title`, because the `LibraryItem` part of the object needs them (Figure 1), but code written in `Book` cannot name them and has to go through methods of `LibraryItem` such as `describe()`. The access levels are covered in [packages and access control](/packages-nested-classes-and-access-control-in-java#access-levels).

![A class diagram. Object is at the top. LibraryItem extends Object and has the private fields catalogNumber and title and the methods describe() and finePerDay(), which returns 2. Book and Dvd extend LibraryItem. Book adds the private field author and overrides describe(); Dvd adds no fields and overrides finePerDay(). Below, one Book object holds catalogNumber = 101 and title = "Dune", from LibraryItem, and author = "Frank Herbert", from Book.](figures/library-classes.svg)

*Figure 1. The classes of the library program. One Book object carries the fields of every class above it, including private ones it cannot name.*

**One superclass, and Object at the top.** A class names at most one superclass. A class without `extends`, such as `LibraryItem`, extends `java.lang.Object`, so every class has `Object` as an ancestor and every object has the methods `Object` declares, among them `toString`, `equals` and `hashCode`. Those methods, and the contract that ties `equals` to `hashCode`, are the subject of [the next chapter](/java-object-methods#object-methods).

Textbooks often name three shapes that a hierarchy can take. In single inheritance one class extends another, as `Book` extends `LibraryItem`. In multilevel inheritance the classes form a chain, as a `ReferenceBook extends Book` would. In hierarchical inheritance several classes extend the same one, as `Book` and `Dvd` both extend `LibraryItem`. These are shapes that ordinary `extends` declarations produce. The language itself has one rule: every class except `Object` has exactly one direct superclass.

**Why a class cannot have two superclasses.** Suppose a class `AudioBook` could extend both `Book` and `Dvd`. It would inherit `describe()` twice, once as overridden by `Book` and once unchanged through `Dvd`, and a call `audioBook.describe()` would have two candidates. It would also reach the fields of `LibraryItem` along two paths, and the language would have to say whether the object holds one copy of them or two. This is the **diamond problem**, named after the shape of the class diagram. Java avoids it for classes by allowing a single superclass. A class may still implement several interfaces, which gives multiple inheritance of type (and, since Java 8, of default method bodies) without inherited instance state; [abstract classes and interfaces](/java-interfaces-and-abstract-classes#interfaces) covers interfaces and [the rules Java uses](/java-interfaces-and-abstract-classes#resolution) when default methods meet in a diamond.

## Overriding a method {#overriding}

A subclass **overrides** an inherited instance method by declaring a method with the same signature, which in Java means the same name and the same parameter types. The compiler checks five rules.

1. **Same signature.** A different parameter list is legal, but it declares a new overload next to the inherited method and replaces nothing.
2. **Compatible return type.** If the overridden method returns a primitive type or `void`, the overriding method must return the same type. If it returns a reference type, the overriding method may return the same type or any subtype of it. A subtype return is called a **covariant return type**.
3. **No weaker access.** A public method must stay public, a protected one may stay protected or become public, and a package-private one may become anything except private. Code that calls the method through a superclass reference must still be allowed to call it.
4. **No new checked exceptions.** The overriding method may not declare a checked exception that the overridden method does not declare. It may declare fewer, or subclasses of the declared ones, and unchecked exceptions are not restricted. Checked exceptions are explained in [the exceptions chapter](/java-exception-handling#checked).
5. **Only overridable methods.** A `final` method cannot be overridden. A `static` method is not overridden but hidden, which the section on [compile-time decisions](#binding) shows. A `private` method is not inherited, so a method with the same signature in a subclass is a new, unrelated method.

The program below breaks each rule once. `javac` rejects it with five errors, one per line in `Book`: "attempting to assign weaker access privileges; was public", "return type long is not compatible with int", "overridden method does not throw IOException", "overridden method is final" and "method does not override or implement a method from a supertype".

<details><summary>Full program (does not compile)</summary>

```java title="OverrideRules.java"
import java.io.IOException;

class LibraryItem {
    public String describe() { return "item"; }
    int finePerDay() { return 2; }
    void save() { }
    final int catalogNumber() { return 101; }
}

class Book extends LibraryItem {
    String describe() { return "book"; }              // weaker access
    long finePerDay() { return 2L; }                   // different return type
    void save() throws IOException { }                 // new checked exception
    int catalogNumber() { return 102; }                // final in LibraryItem
    @Override String descibe() { return "typo"; }      // overrides nothing
}

public class OverrideRules {
    public static void main(String[] args) {
        System.out.println(new Book().describe());
    }
}
```

</details>

**The @Override annotation.** The last error comes from `@Override`. The annotation changes nothing at run time; it asks the compiler to confirm that the method really overrides something. Without it, the misspelt `descibe()` would compile as a new method, and every call to `describe()` would quietly keep running the superclass version. The same happens with a wrong parameter type, and the classic case is writing `equals(Book other)`, which overloads `Object`'s `equals(Object)` instead of overriding it, a mistake the [next chapter](/java-object-methods#writing-equals) returns to. Put `@Override` on every method that is meant to override.

**Covariant returns.** Suppose `LibraryItem` declares `LibraryItem copy()`. `Book` may override it as `Book copy()`, because a `Book` is a `LibraryItem` and every caller that expects a `LibraryItem` back is satisfied. A caller holding a `Book` reference then gets a `Book` without a cast. A caller holding a `LibraryItem` reference still sees the return type `LibraryItem`, although the object that comes back is a `Book`. The reverse is refused: an override may not widen `LibraryItem` to `Object`.

<details><summary>Full program: a covariant return type</summary>

```java title="Covariant.java"
class LibraryItem {
    LibraryItem copy() { return new LibraryItem(); }
}

class Book extends LibraryItem {
    String author = "Frank Herbert";

    @Override
    Book copy() {                       // returns a subtype of LibraryItem
        Book b = new Book();
        b.author = author;
        return b;
    }
}

public class Covariant {
    public static void main(String[] args) {
        Book original = new Book();
        Book copy = original.copy();        // no cast needed
        System.out.println(copy.author);

        LibraryItem item = original;
        LibraryItem anotherCopy = item.copy();
        System.out.println(anotherCopy.getClass().getSimpleName());
    }
}
```

```text output-of="Covariant.java"
Frank Herbert
Book
```

</details>

**What super refers to.** `super.describe()` runs the superclass's version of `describe()` on the current object. There is no separate `LibraryItem` object behind a `Book`: the book is one object, and `super` is that same object, with the search for the method starting in the superclass of the class where the call is written. Such a call is fixed when the code is compiled and is never redirected to an override. Only the direct superclass is reachable this way; Java has no `super.super.describe()`. The form `super.name` likewise names a superclass field that a subclass field with the same name hides.

Overriding and overloading are easy to confuse because both reuse a method name. The table puts them side by side.

| | Overloading | Overriding |
|---|---|---|
| Declared in | the same class or a subclass | a subclass |
| Parameter types | must differ | must be the same |
| Return type | any | the same, or a subtype for reference types |
| Chosen by | the compiler, from declared types | the JVM, from the object's class |
| Static methods | can be overloaded | are hidden instead |

<Quiz id="q1" />

## Dynamic dispatch {#dispatch}

Overriding pays off when code holds a reference whose declared type is the superclass. The loop below walks over an array of `Animal` references. Each element refers to an object of a different class, and each call `animal.sound()` runs a different body.

```java title="Zoo.java"
class Animal {
    void sound() { System.out.println("Some generic animal sound"); }
}

class Dog extends Animal {
    @Override
    void sound() { System.out.println("The dog barks"); }

    void fetch() { System.out.println("The dog fetches the ball"); }
}

class Cat extends Animal {
    @Override
    void sound() { System.out.println("The cat meows"); }
}

class Puppy extends Dog {
    void weep() { System.out.println("The puppy weeps"); }
}

public class Zoo {
    public static void main(String[] args) {
        Animal[] animals = { new Dog(), new Cat(), new Puppy(), new Animal() };
        for (Animal animal : animals) {
            animal.sound();
        }
    }
}
```

```text output-of="Zoo.java"
The dog barks
The cat meows
The dog barks
Some generic animal sound
```

Two types are involved in every call. The variable `animal` is declared as `Animal`; that is its **static type**, known to the compiler and fixed. The objects it refers to were created by `new Dog()`, `new Cat()` and so on. The class of the object it refers to at a given moment is the **runtime class**, which differs from one pass of the loop to the next while the static type stays `Animal`. Java uses the two for different jobs.

- The compiler uses the static type to decide whether a call is legal. `Animal` declares `sound()`, so `animal.sound()` compiles. `animal.fetch()` does not compile ("cannot find symbol"), even on a pass where the object is a `Dog`, because `Animal` declares no `fetch()`.
- The JVM uses the runtime class to decide which body runs. This is **dynamic dispatch**, also called late binding or runtime polymorphism.

The JVM finds the body by a search. It starts in the runtime class of the object and looks for a method with the signature the compiler chose. If that class does not declare one, it moves to the superclass, and so on up the chain towards `Object`, and the first declaration it finds runs. `Puppy` declares no `sound()`, so for the third element the search moves on to `Dog` and the output is "The dog barks" (Figure 2). The same search explains inherited methods that nobody overrides. If `Animal` also declared an `eat()` that no subclass overrides, the call `animal.eat()` on a `Dog` would run `Animal`'s body because the search finds it in `Animal`; the declared type of the reference plays no part in that.

![The Animal hierarchy: Animal extends Object, Dog and Cat extend Animal, Puppy extends Dog. Dog declares sound() and fetch(), Cat declares sound(), Puppy declares only weep(). An orange arrow goes from Puppy to Dog: the search for sound() on a Puppy object finds nothing in Puppy and runs Dog's sound(). Dog and Cat sharing Animal is the hierarchical shape; Puppy, Dog and Animal form the multilevel shape.](figures/dispatch-lookup.svg)

*Figure 2. Dynamic dispatch searches upwards from the object's class and runs the first matching method it finds.*

Code written against `Animal` therefore works unchanged with subclasses written years later. A method that feeds or describes every animal in an array needs no `if` per kind of animal, and adding a `Parrot` class adds a new behaviour without editing the loop.

> [!DEEPER] Going deeper
> In the class file, `animal.sound()` becomes an `invokevirtual` instruction that names `Animal.sound()`, the signature the compiler chose. The HotSpot JVM gives each class a method table in which an override occupies the same slot as the method it overrides, so a dispatched call costs a table lookup, and the just-in-time compiler usually removes even that when only one class ever reaches a given call. Static methods are called with `invokestatic`, and constructors and `super.m()` calls with `invokespecial`. None of these are dispatched, and neither are calls to private methods, whose target is fixed whichever instruction the compiler emits for them. The bytecode chapter, [lambdas under the hood](/lambdas-under-the-hood#javap), shows how to read these instructions with `javap`.

<Quiz id="q2" />

## Decided at compile time: overloads, static methods and fields {#binding}

Dispatch chooses a body for a signature, but the signature itself, and several other things, are settled by the compiler before the program runs. The program below mixes the cases that interviewers like to ask about. `Printer` has two overloads of `print` and `ColorPrinter` overrides only `print(Object)`. Both classes also declare a static method `kind()` and a field `name`.

```java title="Binding.java"
class Printer {
    final String name = "printer";

    static String kind() { return "Printer"; }

    void print(Object o) { System.out.println("Printer.print(Object): " + o); }

    void print(String s) { System.out.println("Printer.print(String): " + s); }
}

class ColorPrinter extends Printer {
    final String name = "color printer";

    static String kind() { return "ColorPrinter"; }

    @Override
    void print(Object o) { System.out.println("ColorPrinter.print(Object): " + o); }
}

public class Binding {
    public static void main(String[] args) {
        Printer p = new ColorPrinter();
        Object memo = "memo";
        p.print(memo);
        p.print("memo");
        System.out.println(p.name);
        System.out.println(((ColorPrinter) p).name);
        System.out.println(p.kind());
    }
}
```

```text output-of="Binding.java"
ColorPrinter.print(Object): memo
Printer.print(String): memo
printer
color printer
Printer
```

**Overloads are chosen by the compiler, bodies by the JVM.** The call `p.print(memo)` is settled in two steps (Figure 3). First the compiler picks the signature. It knows only the declared types: `p` is a `Printer` and `memo` is an `Object`, so among `Printer`'s methods named `print` only `print(Object)` applies, and that choice is written into the class file. The rules for choosing between overloads, exact matches and widening first, then boxing, then varargs, are in [classes and objects](/introduction-to-classes-objects-in-java#resolution). Then, at run time, the JVM dispatches that signature on the object, which is a `ColorPrinter`, so `ColorPrinter`'s override runs.

The second call passes a `String` literal, so the compiler picks `print(String)`. `ColorPrinter` does not override that method, and the search finds `Printer`'s body. The two calls use the same object and the same text; only the declared type of the argument differs. Overload selection never looks at the runtime class of an argument.

![Two stacked boxes for the call p.print(memo), where p is declared Printer and memo is declared Object. Compile time: javac looks only at the declared types, considers print(Object) and print(String), and chooses print(Object). Run time: the JVM sees that the object is a ColorPrinter, which overrides print(Object), and runs ColorPrinter's version.](figures/two-steps.svg)

*Figure 3. A call is settled in two steps: the compiler fixes the signature from declared types, then the JVM picks the body from the object's class.*

A common version of this mistake adds a method with a longer parameter list in the subclass, say `print(String, int, String)` in `ColorPrinter`. That declares a new overload and overrides nothing. Through a `Printer` reference the call does not compile, because the compiler searches `Printer` and finds no such method. Through a `ColorPrinter` reference it compiles, and like every other instance method it is still dispatched at run time: a subclass of `ColorPrinter` could override it. The labels "early binding" for overloads and "late binding" for overrides are therefore misleading. Every call to an overridable instance method is dispatched, and what the compiler fixes is which signature gets dispatched.

**Static methods are hidden.** A static method belongs to its class, and a call to it involves no object whose class could be consulted. `ColorPrinter.kind()` therefore **hides** `Printer.kind()` instead of overriding it. Java allows the call `p.kind()` through a reference, but the compiler uses only the declared type `Printer` and ignores the object, so the output is "Printer". Writing `Printer.kind()` makes that visible in the code. An instance method may not override a static one, and a static method may not hide an instance one; both are compile-time errors.

**Fields are hidden as well.** `ColorPrinter` declares its own `name`, so a `ColorPrinter` object holds two fields called `name`, one from each class. A field access is resolved from the declared type: `p.name` reads `Printer`'s field and prints "printer", and only after the cast to `ColorPrinter` does the access read "color printer". Inside a method, a field name refers to the field of the class where that method is written. Both fields here are `final`, and the subclass field still hides the superclass field; `final` forbids reassignment and has nothing to do with hiding. The cure is to keep fields private, never reuse a superclass field's name, and expose values through methods, which are dispatched.

<Quiz id="q3" />

> [!DEEPER] Going deeper
> Overload resolution runs in phases. Phase one considers only methods that apply without boxing, unboxing or varargs; phase two allows boxing and unboxing; phase three allows varargs. The first phase that finds a candidate wins. With `register(String, int)` and `register(String, Integer)`, the call `register("Dune", null)` is not ambiguous: `null` cannot be converted to `int`, so only the `Integer` version applies, and the call compiles. If that method then uses the parameter as an `int`, unboxing `null` throws a `NullPointerException` at run time. With `tag(String...)` and `tag(String, String)`, the call `tag("new", "fiction")` picks the fixed-arity method in phase one, and the varargs method is never even considered.

<details><summary>Full program: null and varargs in overload resolution (ends with a NullPointerException)</summary>

```java title="NullOverload.java"
public class NullOverload {
    static void register(String title, int copies) {
        System.out.println("register(String, int)");
    }

    static void register(String title, Integer copies) {
        System.out.println("register(String, Integer)");
        int total = copies + 1;
        System.out.println(total);
    }

    static void tag(String... labels) { System.out.println("tag(String...)"); }

    static void tag(String first, String second) { System.out.println("tag(String, String)"); }

    public static void main(String[] args) {
        tag("new", "fiction");
        register("Dune", 3);
        register("Dune", null);
    }
}
```

```text output-of="NullOverload.java"
tag(String, String)
register(String, int)
register(String, Integer)
```

</details>

<Quiz id="q4" />

## Constructors along the chain {#constructors}

Constructors are not inherited, but every object is built by a constructor of each class in its chain. Every constructor except `Object`'s calls exactly one other constructor, in one of three ways.

- **Explicit `super(...)`.** The subclass picks a superclass constructor and passes arguments, as `Book` does with `super(catalogNumber, title)`.
- **Explicit `this(...)`.** The constructor delegates to another constructor of the same class, which in turn calls a superclass constructor. A constructor contains at most one of these two calls.
- **Implicit `super()`.** If a constructor contains neither call, the compiler inserts `super()`, a call to the superclass's no-argument constructor. That constructor must exist and be accessible: either one the superclass declares, or the [default constructor](/introduction-to-classes-objects-in-java#default-constructor) that the compiler generates for a class that declares no constructor at all. If the subclass itself declares no constructor, its default constructor consists of just `super()`, so the same requirement applies.

The chain therefore climbs all the way to `Object` before any constructor body finishes, and the bodies complete from the top down: `Object`, then `LibraryItem`, then `Book`. The first program in the box below shows the order for a chain of three classes.

The rule about the no-argument constructor causes a classic compile error. Suppose `LibraryItem` declares only `LibraryItem(String title)`. Declaring that constructor stops the compiler from generating a default one, so `LibraryItem` has no no-argument constructor, and a subclass constructor `Book() { }` fails with "constructor LibraryItem in class LibraryItem cannot be applied to given types". The fix is an explicit `super(...)` with a title. A related error is a cycle of `this(...)` calls: if `Dvd()` calls `this(96)` and `Dvd(int minutes)` calls `this()`, the compiler rejects the class with "recursive constructor invocation", as it did for `Car` in [classes and objects](/introduction-to-classes-objects-in-java#chaining). The cycle never reaches run time.

<details><summary>Full programs: constructor chains, and two that do not compile</summary>

```java title="ChainDemo.java"
class Animal {
    Animal() { System.out.println("Animal constructor"); }
}

class Dog extends Animal {
    Dog() { System.out.println("Dog constructor"); }          // implicit super()
}

class GermanShepherd extends Dog {
    GermanShepherd() { System.out.println("GermanShepherd constructor"); }
}

class Vehicle {
    private final String make;
    private final String model;

    Vehicle(String make, String model) {
        this.make = make;
        this.model = model;
        System.out.println("Vehicle(make, model): " + make + " " + model);
    }
}

class Car extends Vehicle {
    private final int year;

    Car(String make, String model, int year) {
        super(make, model);                   // picks Vehicle's two-argument constructor
        this.year = year;
        System.out.println("Car(make, model, year): " + year);
    }

    Car(String make, int year) {
        this(make, "Unknown Model", year);    // chains to the constructor above
    }
}

public class ChainDemo {
    public static void main(String[] args) {
        new GermanShepherd();
        System.out.println();
        new Car("Toyota", "Camry", 2023);
        new Car("Ford", 2022);
    }
}
```

```text output-of="ChainDemo.java"
Animal constructor
Dog constructor
GermanShepherd constructor

Vehicle(make, model): Toyota Camry
Car(make, model, year): 2023
Vehicle(make, model): Ford Unknown Model
Car(make, model, year): 2022
```

```java title="ConstructorErrors.java"
class LibraryItem {
    LibraryItem(String title) { }
}

class Book extends LibraryItem {
    Book() { }                        // implicit super() needs LibraryItem()
}

class Dvd extends LibraryItem {
    Dvd() { this(96); }
    Dvd(int minutes) { this(); }      // each constructor calls the other
}

public class ConstructorErrors {
    public static void main(String[] args) {
        System.out.println(new Book());
    }
}
```

</details>

**Statements before super(...) in Java 25.** For most of Java's history, `super(...)` or `this(...)` had to be the very first statement of a constructor. Java 25 relaxes this with flexible constructor bodies (JEP 513). Statements may now come before the call, as long as they do not use the object under construction: they may not read its fields, call its instance methods or pass `this` anywhere. They may assign fields of the class being constructed that have no initializer. The usual use is to check or prepare arguments, for example to reject a blank title before passing it up, instead of letting the superclass constructor run first. The next section shows a second use.

<Quiz id="q5" />

## Overridable methods called from a constructor {#constructor-calls}

The order of construction has a surprising consequence. In the program below, the `LibraryItem` constructor calls `announce()`, which `Book` and `Dvd` override.

```java id="construction-key"
class LibraryItem {
    LibraryItem() { announce(); }

    void announce() { System.out.println("new item"); }
}

class Book extends LibraryItem {
    private String author = "unknown";

    Book(String author) {
        System.out.println("Book constructor body");
        this.author = author;
    }

    @Override
    void announce() { System.out.println("new book by " + author); }
}

class Dvd extends LibraryItem {
    private final int minutes;

    Dvd(int minutes) {
        this.minutes = minutes;     // allowed before super() since Java 25
        super();
    }

    @Override
    void announce() { System.out.println("new DVD, " + minutes + " minutes"); }
}
```

<details><summary>Full program</summary>

```java title="Construction.java"
class LibraryItem {
    LibraryItem() { announce(); }

    void announce() { System.out.println("new item"); }
}

class Book extends LibraryItem {
    private String author = "unknown";

    Book(String author) {
        System.out.println("Book constructor body");
        this.author = author;
    }

    @Override
    void announce() { System.out.println("new book by " + author); }
}

class Dvd extends LibraryItem {
    private final int minutes;

    Dvd(int minutes) {
        this.minutes = minutes;     // allowed before super() since Java 25
        super();
    }

    @Override
    void announce() { System.out.println("new DVD, " + minutes + " minutes"); }
}

public class Construction {
    public static void main(String[] args) {
        new Book("Frank Herbert");
        new Dvd(96);
    }
}
```

</details>

```text output-of="Construction.java"
new book by null
Book constructor body
new DVD, 96 minutes
```

The book announces itself with the author `null`, and Figure 4 traces why. When `new Book("Frank Herbert")` runs, the JVM first allocates the object with every field set to its default value, so `author` is `null`. The `Book` constructor begins with the implicit `super()`, which runs the `LibraryItem` constructor. That constructor calls `announce()`, and since the object is a `Book`, dynamic dispatch runs `Book`'s override, which reads `author` before anything has assigned it. Only after `super()` returns do `Book`'s field initializers run (setting `author` to "unknown") and then the rest of its constructor body, the order that [classes and objects](/introduction-to-classes-objects-in-java#init-order) drew for a single class. The value "unknown" is never seen by `announce()` at all.

![Six steps of new Book("Frank Herbert") with the value of author after each: object allocated with fields zeroed, null; Book constructor calls super(), null; LibraryItem() calls announce(), null; dispatch runs Book's announce(), which prints "new book by null", null; field initializer, "unknown"; constructor body, "Frank Herbert".](figures/construction-order.svg)

*Figure 4. During construction, the superclass constructor runs before the subclass has initialized its fields, yet dispatch already uses the subclass's methods.*

An overridden method called this way can see `null`, `0` or `false` in any field of the subclass, and a `final` field can even be observed with two different values, its default first and its assigned value later. If the override calls a method on such a field, the result is a `NullPointerException` from deep inside a constructor.

There are two remedies. The traditional one is to call only methods that cannot be overridden from a constructor: private, static or final methods. The Java 25 remedy is the one `Dvd` uses: it assigns `minutes` before calling `super()`, so by the time the `LibraryItem` constructor calls `announce()`, the field already holds 96. This is the only way to give a field its value before a superclass constructor runs. The first remedy works in every Java version and protects every subclass at once; the second is the one a subclass can apply when it cannot change its superclass.

<Quiz id="q6" />

## Upcasting, downcasting and instanceof {#casting}

A reference of a subclass type converts to a superclass type automatically. This **upcast** is always safe, since every `Book` is a `LibraryItem`, and it changes nothing about the object; it only narrows what the compiler lets you call through that reference.

Going the other way needs an explicit cast, `(Book) item`. This **downcast** compiles because a `LibraryItem` reference might refer to a `Book`. The JVM checks the cast when it runs, and if the object is not a `Book` (or a subclass of `Book`), it throws a `ClassCastException`. A cast between two classes where neither is a subclass of the other, such as from `Book` to `Dvd`, cannot succeed for any object, and the compiler rejects it outright with "incompatible types: Book cannot be converted to Dvd".

The operator `instanceof` asks the question before the cast: `item instanceof Book` is true when `item` refers to a `Book` or an object of a subclass of `Book`. It is false for `null`, while a cast of `null` to any reference type succeeds and yields `null`. The program in the box shows each case; the exception message names both classes.

<details><summary>Full program: casts that work, one that throws, and instanceof</summary>

```java title="Casts.java"
class LibraryItem { }

class Book extends LibraryItem {
    String author() { return "Frank Herbert"; }
}

class Dvd extends LibraryItem { }

public class Casts {
    public static void main(String[] args) {
        LibraryItem item = new Book();          // upcast: implicit, always safe
        Book book = (Book) item;                // downcast: explicit, checked at run time
        System.out.println(book.author());

        LibraryItem other = new Dvd();
        System.out.println(item instanceof Book);
        System.out.println(other instanceof Book);
        if (other instanceof Book) {
            System.out.println(((Book) other).author());   // skipped: other is a Dvd
        }

        LibraryItem nothing = null;
        System.out.println(nothing instanceof Book);
        Book stillNothing = (Book) nothing;    // casting null always succeeds
        System.out.println(stillNothing);

        try {
            Book wrong = (Book) other;
            System.out.println(wrong.author());
        } catch (ClassCastException e) {
            System.out.println(e.getMessage());
        }
    }
}
```

```text output-of="Casts.java"
Frank Herbert
true
false
false
null
class Dvd cannot be cast to class Book (Dvd and Book are in unnamed module of loader 'app')
```

</details>

A cast never converts an object. It changes only the static type of the reference, and with it which methods and fields the compiler lets you reach. Frequent downcasts are often a sign that a method belongs in the superclass, where dispatch would choose the right body without any test. Modern Java offers two tools for the cases where testing is the right design. Since Java 16, `item instanceof Book b` tests and casts in one step and binds the result to `b`, a pattern taught in [switch and pattern matching](/switch-and-pattern-matching#instanceof). Since Java 17, a [sealed class](/sealed-types#syntax) lists the only classes allowed to extend it, and since Java 21, pattern matching for `switch` lets the compiler check that a `switch` over a sealed type handles every one of them; that is the subject of [sealed types](/sealed-types#exhaustive).

<Quiz id="q7" />

**Problem.** Use the classes of the library program from the first section, where `Book` and `Dvd` extend `LibraryItem`, and assume `LibraryItem item = new Dvd(102, "Up");` has run. For each statement, say whether it compiles, and if it does, what it produces.

1. `item.finePerDay()`
2. `item.describe()`
3. `Book b = item;`
4. `Book b = (Book) item;`
5. `Dvd d = (Dvd) item;` followed by `d.finePerDay()`

> [!SOLUTION] Show solution
>
> 1. It compiles, because `LibraryItem` declares `finePerDay()`. Dispatch starts in `Dvd`, which overrides the method, so the result is 10.
> 2. It compiles and returns "102 Up". `Dvd` does not override `describe()`, so the search finds `LibraryItem`'s version.
> 3. It does not compile. Assigning a `LibraryItem` to a `Book` variable is a downcast, and a downcast needs an explicit cast.
> 4. It compiles, since a `LibraryItem` reference may refer to a `Book`, but it throws a `ClassCastException` when it runs, because the object is a `Dvd`.
> 5. Both compile and run. The cast succeeds because the object is a `Dvd`, and the call returns 10, the same value as in step 1: the cast changed the reference's static type, while the object, and therefore the method body, stayed the same.
