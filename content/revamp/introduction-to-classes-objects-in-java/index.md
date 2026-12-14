---
title: "Classes and Objects: Fields, Constructors, static, final and Overloading"
slug: "introduction-to-classes-objects-in-java"
date: "2024-12-11T10:14:26.915Z"
updated: "2026-12-14"
description: "How a Java class is declared and how its objects come to life: fields and their default values, new, constructors and this, overload resolution, static members and class initialization, final, and the exact order in which an object is initialized."
tags: [java, classes, objects, constructors, static, final, overloading, initialization-order]
series: "Java"
series_order: 6
teaches: [class-declaration, new-and-heap-objects, default-field-values, constructors, default-constructor-vs-no-arg, this-keyword-and-shadowing, constructor-overloading, method-overloading-resolution, static-fields-and-methods, static-initializer-blocks, class-initialization-timing, final-variables-methods-classes, object-initialization-order, tostring-equals-hashcode-intro]
mentions: [instances-and-references, encapsulation-overview, references-not-pointers, garbage-collection-intro, definite-assignment, wrapper-classes-and-autoboxing, varargs-methods, access-modifier-matrix, overloading-vs-overriding, static-method-hiding, constructor-chaining, flexible-constructor-bodies, enum-singleton, designing-immutable-classes, equals-hashcode-contract, records]
prerequisites: [introduction-to-object-oriented-programming-using-java, java-control-flow-and-methods]
merged_from: [introduction-to-classes-objects-in-java]
---

The [previous chapter](/introduction-to-object-oriented-programming-using-java) described a class as a blueprint and an object as a thing built from it, with its own state, behaviour and identity. This chapter covers the mechanics behind that picture: what a class declaration may contain, what `new` does, how constructors set up an object, how the compiler chooses between methods that share a name, what `static` and `final` change, and the exact order in which Java runs initialization code. Overload resolution and initialization order are favourite sources of interview puzzles, and both follow a small number of precise rules.

The examples use a small library-lending theme (books, members, loans) where it fits. Every program is a single file that you can compile with `javac` and run with `java`.

## Declaring a class {#declaring}

A class declaration gives the class a name and a body in braces. The body declares the **members** of the class:

- **fields**, variables that every object of the class carries (its state);
- **methods**, code that works on that state (its behaviour);
- **member types**, classes and interfaces declared inside the class, which have their own [chapter](/packages-nested-classes-and-access-control-in-java#nested).

The body may also contain constructors, instance initializer blocks and static initializer blocks. They are declared in the body but are not members: they are never inherited, and other code cannot call them by name like a method. Access modifiers such as `public` and `private` are not members either. They are keywords written in front of a declaration to say which code may use it. The previous chapter used `private` to hide fields, and the rules for all four access levels are in the chapter on [packages and access control](/packages-nested-classes-and-access-control-in-java#access-levels).

The program below declares two classes in one file, `Main.java`.

```java title="Main.java"
public class Main {
    public static void main(String[] args) {
        Person alice = new Person();
        alice.name = "Alice";
        alice.age = 25;
        alice.introduce();

        Person bob = new Person();
        bob.name = "Bob";
        bob.age = 30;
        bob.introduce();

        Person nobody = new Person();
        nobody.introduce();
    }
}

class Person {
    String name;
    int age;

    void introduce() {
        System.out.println("Hi, I'm " + name + " and I'm " + age + " years old.");
    }
}
```

<details><summary>Output</summary>

```text output-of="Main.java"
Hi, I'm Alice and I'm 25 years old.
Hi, I'm Bob and I'm 30 years old.
Hi, I'm null and I'm 0 years old.
```

</details>

A source file may hold any number of top-level classes, but at most one of them may be `public`, and the file must then be named after that class, as [the first chapter](/a-beginners-journey-into-java-writing-your-first-real-world-program#main-method) explained. Here `Main` is public, so the file is `Main.java`. `Person` has no access modifier, which makes it package-private: any class in the same package may use it, and both classes here sit in the same unnamed package. The `java` launcher can start any class that has a `main` method, public or not.

The fields `name` and `age` have no modifier either, which is why `main` can assign them directly. Well-designed classes make their fields private and set them through constructors and methods. The short programs in this chapter often leave fields package-private to stay small.

## Creating objects with new {#new}

The expression `new Person()` does three things. It allocates a fresh object on the heap, with room for every instance field of `Person`. It sets each field to a default value and runs a constructor. Finally it yields a reference to the new object, which the program stores in a variable. The variable `alice` holds only that reference; the object itself lives on the heap. Figure 1 shows `main` just after the third object was created.

![On the left, the stack frame of main holds three variables, alice, bob and nobody. An arrow from each leads to its own Person object on the heap on the right. The first object holds name "Alice" and age 25, the second name "Bob" and age 30, and the third name null and age 0.](figures/heap-objects.svg)

*Figure 1. Three references in the stack frame of main and three Person objects on the heap. The third object still holds the default values of its fields.*

The three `new` expressions made three separate objects, each with its own copy of `name` and `age`. The assignment `alice.age = 25` changes only the object that `alice` refers to. Copying a reference, as in `Person other = alice;`, creates no object: both variables then refer to the same one, as the chapter on [references in Java](/basics-of-java-for-c-programmers#references) explains. An object that the program can no longer reach becomes eligible for [garbage collection](/basics-of-java-for-c-programmers#gc), and the collector reclaims its memory at some later time of its own choosing; Java has no `free` or `delete`.

### Default values {#defaults}

The third object was never given a name or an age, and yet `nobody.introduce()` printed `Hi, I'm null and I'm 0 years old.` Every field of a new object starts with a default value before any of your code runs:

| Field type | Default value |
|---|---|
| `byte`, `short`, `int`, `long` | 0 |
| `float`, `double` | 0.0 |
| `boolean` | `false` |
| `char` | the character with code 0, `'\u0000'` |
| any reference type (`String`, arrays, classes) | `null` |

Array elements get the same defaults. Local variables get no default at all. A local variable must be assigned before it is read, and the compiler checks this rule, called [definite assignment](/basics-of-java-for-c-programmers#definite-assignment), along every path through the method. Reading a local that might not have a value is a compile error. The program `LocalDefault.java` below has an `int` field `copies` and an `int` local `loans` and prints both; javac accepts the field and rejects the local with "variable loans might not have been initialized".

<details><summary>Programs: every default value, and a local without one</summary>

```java title="Defaults.java"
public class Defaults {
    byte smallCount;
    int copies;
    long totalLoans;
    double fine;
    boolean overdue;
    char grade;
    String title;
    int[] shelves;

    public static void main(String[] args) {
        Defaults d = new Defaults();
        System.out.println("byte    " + d.smallCount);
        System.out.println("int     " + d.copies);
        System.out.println("long    " + d.totalLoans);
        System.out.println("double  " + d.fine);
        System.out.println("boolean " + d.overdue);
        System.out.println("char    code " + (int) d.grade);
        System.out.println("String  " + d.title);
        System.out.println("int[]   " + d.shelves);
    }
}
```

```text output-of="Defaults.java"
byte    0
int     0
long    0
double  0.0
boolean false
char    code 0
String  null
int[]   null
```

This one does not compile:

```java title="LocalDefault.java"
public class LocalDefault {
    int copies;

    void show() {
        int loans;
        System.out.println(copies);
        System.out.println(loans);
    }

    public static void main(String[] args) {
        new LocalDefault().show();
    }
}
```

</details>

The two rules have different reasons. A field may be assigned in any constructor or method, in any order, so the compiler cannot tell in general whether it has a value by the time it is read; clearing the memory of every new object gives each object a known starting state. A local variable lives inside one method, so the compiler can check every path, and a local read before it is assigned almost always signals a mistake.

<Quiz id="q1" />

## Constructors {#constructors}

An object whose fields must be filled in one by one after `new` can be used half-built, as `nobody` was. A **constructor** runs as part of `new` and puts the object into a valid state before any other code can see it. It is declared like a method with two differences: its name is the name of the class, and it declares no return type, which rules out `void` as well.

A constructor is not a method. It is not a member of the class, it is not inherited, and only `new` or another constructor can invoke it. A declaration such as `void Car() { ... }` has a return type, so it declares an ordinary method that happens to be called `Car`, and `new Car()` never runs it.

### The default constructor {#default-constructor}

`Person` declares no constructor at all, yet `new Person()` compiled. When a class declares no constructor, the compiler adds one, called the **default constructor**. It takes no parameters, has the same access as the class, and does nothing except call the no-argument constructor of the superclass (for `Person`, the one in `Object`).

The default constructor exists only when you write no constructor. A constructor that you write yourself without parameters is a **no-argument constructor**. It looks the same from outside, but it is yours, and the difference matters as soon as a class gets its first constructor with parameters: from then on the compiler adds nothing. A `Member` class that declares only `Member(String name)` cannot be created with `new Member()`. javac reports "constructor Member in class Member cannot be applied to given types", followed by "required: String" and "found: no arguments". If code still needs the no-argument form, the class must declare it explicitly.

<details><summary>Full program (does not compile)</summary>

```java title="NoDefault.java"
class Member {
    String name;

    Member(String name) {
        this.name = name;
    }
}

public class NoDefault {
    public static void main(String[] args) {
        Member member = new Member();
        System.out.println(member.name);
    }
}
```

</details>

<Quiz id="q2" />

### this and shadowing {#this}

Inside a constructor or an instance method, the keyword `this` is a reference to the current object: the object being constructed, or the object on which the method was called. It has the type of the class and can be used like any other reference. `this.year` is the field `year` of the current object, and `this` itself can be passed to a method or returned.

Its most common job is to resolve **shadowing**. When a parameter or a local variable has the same name as a field, the simple name means the parameter within its scope; the parameter shadows the field. The usual style gives constructor parameters the names of the fields they initialize and writes `this.model = model;`, where the left side is the field and the right side is the parameter.

> [!WARNING] Assigning a parameter to itself
> Leaving out `this` compiles without complaint. In the constructor `CatalogEntry(String title, int copies)`, the statement `title = title;` assigns the parameter to itself and leaves the field at its default value. The program below prints `null, 3`: the copies were stored through `this.copies`, and the title was lost. Many IDEs flag a self-assignment, but javac accepts it silently.

<details><summary>Full program</summary>

```java title="CatalogEntry.java"
public class CatalogEntry {
    String title;
    int copies;

    CatalogEntry(String title, int copies) {
        title = title;
        this.copies = copies;
    }

    public static void main(String[] args) {
        CatalogEntry book = new CatalogEntry("Dune", 3);
        System.out.println(book.title + ", " + book.copies);
    }
}
```

```text output-of="CatalogEntry.java"
null, 3
```

</details>

A static method has no current object, so `this` cannot appear in one. The [section on static members](#static) comes back to that rule.

### Overloaded constructors and this(...) {#chaining}

A class may declare several constructors as long as their parameter lists differ, which is called constructor overloading. `new` chooses one from its arguments, with the same rules as [method overloading](#resolution). Constructors of one class usually share most of their work, and copies of the same assignments in each of them tend to drift apart over time. Instead, one constructor can call another constructor of the same class with `this(...)`:

```java title="Car.java"
public class Car {
    String model;
    int year;

    Car() {
        this("Unknown", 2000);
    }

    Car(String model) {
        this(model, 2022);
    }

    Car(String model, int year) {
        this.model = model;
        this.year = year;
    }

    void displayInfo() {
        System.out.println(model + " - " + year);
    }

    public static void main(String[] args) {
        new Car().displayInfo();
        new Car("Honda").displayInfo();
        new Car("Toyota", 2021).displayInfo();
    }
}
```

<details><summary>Output</summary>

```text output-of="Car.java"
Unknown - 2000
Honda - 2022
Toyota - 2021
```

</details>

The two-argument constructor does the real work. `new Car("Honda")` runs `Car(String)`, which passes the model and a default year of 2022 to the two-argument constructor; `new Car()` passes "Unknown" and 2000. The three cars print as `Unknown - 2000`, `Honda - 2022` and `Toyota - 2021`. A later change to how a car is set up, such as checking that the year is plausible, now goes in one place.

Two rules apply to `this(...)`. A constructor can delegate to only one other constructor, and the calls may not form a cycle: if `Car()` called `this("x")` and `Car(String)` called `this()`, javac would reject the code with "recursive constructor invocation". Before Java 25 the call also had to be the very first statement of the constructor. Java 25 made flexible constructor bodies final: statements may now come before `this(...)` or `super(...)` as long as they do not read the object under construction or call its methods (they may assign its own fields that have no initializer), which allows a constructor to check its arguments first. The [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#constructors) covers the `super(...)` side of the chain.

A constructor may also be `private`. Then only code inside the class can create objects, which lets the class control creation. `java.lang.Math` has only a private constructor, because it holds nothing but static methods and nobody should create a `Math` object. Other classes keep their constructors private and hand out objects through a static method, which can check its arguments, return a cached object, or always return the same single instance (a singleton; the [enums chapter](/java-enums#singleton) shows the simplest safe way to write one).

## Method overloading {#overloading}

Methods can share a name too. Two methods of a class are **overloaded** when they have the same name and different parameter lists: a different number of parameters, different types, or the same types in a different order. The **signature** of a method is its name together with its parameter types, and a class may not declare two methods with the same signature. The return type is not part of the signature, so declaring `int add(int a, int b)` and `double add(int a, int b)` in one class is a compile error ("method add(int,int) is already defined in class Calculator"). Parameter names do not count either.

The program below collects three classic cases. `add(int, int)` and `add(double, double)` differ in their types, `print(String)` and `print(String, int)` in their number of parameters, and `show(String, int)` and `show(int, String)` in their order. Each call goes to the method whose parameters fit its arguments, so `calc.add(5, 3)` prints `Integer Addition: 8` and `calc.add(5.5, 3.2)` prints `Double Addition: 8.7`.

<details><summary>Full program and output</summary>

```java title="Overloads.java"
class Calculator {
    int add(int a, int b) {
        return a + b;
    }

    double add(double a, double b) {
        return a + b;
    }
}

class Printer {
    void print(String message) {
        System.out.println(message);
    }

    void print(String message, int times) {
        for (int i = 0; i < times; i++) {
            System.out.println(message);
        }
    }
}

class Display {
    void show(String message, int count) {
        System.out.println("Message: " + message + ", Count: " + count);
    }

    void show(int count, String message) {
        System.out.println("Count: " + count + ", Message: " + message);
    }
}

public class Overloads {
    public static void main(String[] args) {
        Calculator calc = new Calculator();
        System.out.println("Integer Addition: " + calc.add(5, 3));
        System.out.println("Double Addition: " + calc.add(5.5, 3.2));

        Printer printer = new Printer();
        printer.print("Hello, World!");
        printer.print("Java is fun!", 3);

        Display display = new Display();
        display.show("Overloading", 2);
        display.show(5, "Method");
    }
}
```

```text output-of="Overloads.java"
Integer Addition: 8
Double Addition: 8.7
Hello, World!
Java is fun!
Java is fun!
Java is fun!
Message: Overloading, Count: 2
Count: 5, Message: Method
```

This one does not compile, because the two methods differ only in their return type:

```java title="Duplicate.java"
class Calculator {
    int add(int a, int b) {
        return a + b;
    }

    double add(int a, int b) {
        return a + b;
    }
}

public class Duplicate {
    public static void main(String[] args) {
        System.out.println(new Calculator().add(5, 3));
    }
}
```

</details>

The compiler resolves overloading on its own, from the declared types of the arguments at the call site, and writes its choice into the class file before the program ever runs. That is the main difference from overriding, where the JVM chooses a method at run time from the class of the actual object, as the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#binding) shows.

### How the compiler chooses an overload {#resolution}

When the argument types match one method exactly, the choice is clear. Often they match none exactly, and several methods could accept them after a conversion: an `int` argument can widen to `long`, be boxed to `Integer`, or be collected into an `int...` parameter. Java settles this with three phases, tried in order (Figure 2), which make precise the rule of thumb from [overloading and varargs](/java-control-flow-and-methods#varargs).

1. **Phase 1** allows only conversions that need neither boxing nor varargs: an exact match, a widening primitive conversion (`int` to `long` or `double`, `char` to `int`), or a widening reference conversion (`String` to `Object`).
2. **Phase 2** runs only when Phase 1 found no applicable method. It also allows [boxing and unboxing](/basics-of-java-for-c-programmers#boxing) (`int` to `Integer`, `Integer` to `int`).
3. **Phase 3** runs only when Phase 2 found nothing either. It also lets a varargs method take a variable number of arguments.

The first phase that finds an applicable method ends the search, and later phases are never tried. When that phase finds several methods, the compiler picks the **most specific** one, the method whose parameter types could each be passed on to the corresponding parameters of every other candidate. When no single method is most specific, the call is ambiguous and does not compile.

![Three stacked boxes joined by downward arrows labelled nothing applicable. Phase 1 allows an exact match and widening; the example take(n) chooses take(long). Phase 2 adds boxing and unboxing; take(5.0) chooses take(Object). Phase 3 adds varargs; take(n, n) chooses take(int...). A box at the bottom says that within the first phase with candidates the most specific method wins, and if none is most specific the call is ambiguous.](figures/overload-phases.svg)

*Figure 2. The three phases of overload resolution, with the calls from Pick.java. A later phase runs only when the earlier ones found nothing.*

The phases give the usual rule of thumb: widening beats boxing, and boxing beats varargs. They also have a historical reason. Boxing and varargs arrived together in Java 5, and keeping them out of Phase 1 meant that every call written for an older version still chose the same method.

```java title="Pick.java"
public class Pick {
    static void take(long x)    { System.out.println("long"); }
    static void take(Integer x) { System.out.println("Integer"); }
    static void take(Object x)  { System.out.println("Object"); }
    static void take(int... xs) { System.out.println("int..."); }

    public static void main(String[] args) {
        int n = 5;
        take(n);                    // phase 1: int widens to long
        take(Integer.valueOf(n));   // phase 1: Integer is an exact match
        take(5.0);                  // phase 2: boxed to Double, an Object
        take(n, n);                 // phase 3: only the varargs method fits
        take('A');                  // phase 1: char widens to long
    }
}
```

<details><summary>Output</summary>

```text output-of="Pick.java"
long
Integer
Object
int...
long
```

</details>

The program prints long, Integer, Object, int... and long, one per line. In `take(n)`, Phase 1 finds only `take(long)`, because reaching `Integer` or `Object` from an `int` needs boxing. For `take(Integer.valueOf(n))`, Phase 1 finds both `take(Integer)` and `take(Object)`, and `Integer` is more specific because an `Integer` can be passed where an `Object` is expected. No method accepts a `double` in Phase 1, since `double` does not widen to `long`, so `take(5.0)` reaches Phase 2, where the value is boxed to `Double`; a `Double` is an `Object` but not an `Integer`. Two arguments fit only the varargs method. Finally, `take('A')` prints long because `char` widens to `long` in Phase 1, before boxing to `Character` is ever considered.

One common way to get an ambiguous call is two candidates that each fit better in a different position. With `fine(int days, long rupees)` and `fine(long days, int rupees)`, the call `fine(3, 10)` finds both in Phase 1, each after one widening, and neither is more specific than the other. javac reports "reference to fine is ambiguous". Writing the second argument as `10L` removes the tie, because only `fine(int, long)` then applies. The literal `null` is another classic case: it fits every reference type, so a call with `null` compiles only when one candidate's parameter type is a subtype of all the others.

<details><summary>Full program (does not compile)</summary>

```java title="Ambiguous.java"
public class Ambiguous {
    static void fine(int days, long rupees) {
        System.out.println("int, long");
    }

    static void fine(long days, int rupees) {
        System.out.println("long, int");
    }

    public static void main(String[] args) {
        fine(3, 10);
    }
}
```

</details>

<Quiz id="q3" />

## static fields and methods {#static}

So far every field belonged to an object, and each `Person` had its own `name`. A field declared `static` belongs to the class itself. It exists exactly once, however many objects there are, even when there are none. Such fields are also called class variables, and the others instance variables. A `static` method likewise belongs to the class and is called through the class name, as in `Counter.displayCount()` or `Math.max(3, 7)`; every method in [control flow and methods](/java-control-flow-and-methods#methods) was of this kind.

```java title="Counter.java"
public class Counter {
    static final int MAX_COUNT = 5;
    static int total = 0;          // one copy for the class
    int mine = 0;                  // one copy per object

    void increment() {
        if (total < MAX_COUNT) {
            total++;
            mine++;
        } else {
            System.out.println("Maximum count reached: " + MAX_COUNT);
        }
    }

    static void displayCount() { System.out.println("Current count: " + total); }

    public static void main(String[] args) {
        Counter first = new Counter();
        Counter second = new Counter();
        for (int i = 0; i < 3; i++) {
            first.increment();
            second.increment();
        }
        Counter.displayCount();
        System.out.println("first: " + first.mine + ", second: " + second.mine);
    }
}
```

<details><summary>Output</summary>

```text output-of="Counter.java"
Maximum count reached: 5
Current count: 5
first: 3, second: 2
```

</details>

The loop makes 6 calls to `increment`, alternating between the two objects. The first 5 succeed and raise `total` to the limit. The sixth call, the third on `second`, finds `total` already at 5 and prints `Maximum count reached: 5` instead. Then the program prints `Current count: 5` and `first: 3, second: 2`. Each object counted its own successful calls in `mine`, while both updated the same `total`, as Figure 3 shows.

![At the top, a box for the class Counter holds MAX_COUNT = 5 and total = 5, a single copy. Below it are two object boxes: first with mine = 3 and second with mine = 2. A dashed arrow from each object box leads up to the class box, labelled shares.](figures/static-vs-instance.svg)

*Figure 3. The state after the loop in Counter.java. Static fields exist once, in the class; every object has its own instance fields.*

A static method runs without a current object. It has no `this`, so it cannot use an instance field or an instance method by its simple name: there would be no way to know which object's field is meant. A static `main` that writes `instanceCounter++` for an instance field `instanceCounter` fails with "non-static variable instanceCounter cannot be referenced from a static context". The fix is to go through an object, as in `counter.mine++`, or to make the field static if it really belongs to the class. The other direction is always allowed: instance methods may use static members freely, as `increment` does.

<details><summary>Full program (does not compile)</summary>

```java title="StaticContext.java"
public class StaticContext {
    int instanceCounter = 0;
    static int staticCounter = 0;

    public static void main(String[] args) {
        staticCounter++;
        instanceCounter++;
        System.out.println(staticCounter);
    }
}
```

</details>

This also explains why `main` is static. The launcher calls `main` before any object of the class exists, so the classic entry point must be a method that needs no object. Java 25 also accepts an instance `main` method, for which the launcher first creates an object with the no-argument constructor, as [the first chapter](/a-beginners-journey-into-java-writing-your-first-real-world-program#compact-source) shows.

A static method can also be called through a reference, as in `first.displayCount()`. The compiler then uses only the declared type of the reference to find the method and ignores the object, which may even be `null`. Calling static methods through the class name avoids that confusion. Static methods are not overridden either: a subclass that declares a static method with the same signature hides the superclass method, a difference the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#binding) explains.

> [!WARNING] Static fields keep objects alive
> A static field lives as long as its class, which in an ordinary application means until the program ends, so whatever it refers to stays reachable. A static `List` that grows on every request and is never cleared keeps every object in it, and everything those objects refer to, in memory until the program ends, the reachable-but-unused leak described in [garbage collection](/basics-of-java-for-c-programmers#gc). Keep static fields for data that really belongs to the whole program, and remove entries from static collections once they are no longer needed.

<Quiz id="q4" />

<Quiz id="q8" />

## Static initializers and class initialization {#class-init}

A static field can be initialized in its declaration, as in `static int total = 0;`. When the setup needs more than one expression, a **static initializer**, a block written `static { ... }` in the class body, can run any code. The static field initializers and static blocks of a class together form its initialization code, which runs exactly once, in the order in which the pieces appear in the source.

The interesting question is when it runs. A JVM first **loads** a class (reads its class file), then **links** it (verifies it and creates its static fields with default values), and only then **initializes** it (runs the initialization code); [inside the JVM](/inside-the-jvm-memory-class-loading-and-gc#class-loading) describes the three steps. JVMs differ in when they load a class, but initialization happens at a precisely defined moment: just before the first **active use** of the class, which is one of these:

- creating an instance with `new`;
- calling a static method declared in the class;
- assigning a static field declared in the class, or reading one that is not a constant variable;
- initializing a subclass, which initializes the superclass first;
- a reflective call such as `Class.forName("Database")`;
- starting the class as the program's main class.

Using an inherited static member through a subclass name, as in `Sub.inheritedField`, initializes only the class that declares it.

Other uses do not initialize a class: declaring a variable of its type, creating an array of it, or reading a **constant variable**, which is a `static final` field of primitive type or `String` whose initializer is a compile-time constant. The compiler copies the value of a constant variable into every class that reads it, so reading it does not touch the declaring class at run time.

```java title="ClassInit.java"
class Database {
    static final int MAX_CONNECTIONS = 10;    // a constant variable
    static String dbName;

    static {
        dbName = "CustomerDB";
        System.out.println("Database initialized");
    }

    static void connect() {
        System.out.println("Connecting to " + dbName);
    }
}

public class ClassInit {
    public static void main(String[] args) {
        System.out.println("main starts");
        System.out.println("limit " + Database.MAX_CONNECTIONS);
        Database[] pool = new Database[3];
        System.out.println("array of " + pool.length);
        Database.connect();
        Database.connect();
    }
}
```

<details><summary>Output</summary>

```text output-of="ClassInit.java"
main starts
limit 10
array of 3
Database initialized
Connecting to CustomerDB
Connecting to CustomerDB
```

</details>

The program prints `main starts` first. Reading `Database.MAX_CONNECTIONS` prints `limit 10` without initializing `Database`, because the compiler copied the value 10 into `ClassInit`. Creating an array of 3 `Database` references prints `array of 3`, and the class is still not initialized: no `Database` object exists, only 3 slots holding `null`. The first call to `connect` is an active use, so `Database initialized` appears just before the first `Connecting to CustomerDB`. The second call finds the class already initialized and prints only its own line.

If the initialization code throws an exception, the use that triggered initialization fails with `ExceptionInInitializerError`, which wraps the original exception. The class is then marked as failed, and every later attempt to use it throws `NoClassDefFoundError`. The [exceptions chapter](/java-exception-handling#static-init) works through that case. It is one reason to keep static initializers short and free of work that can fail.

## final fields, methods and classes {#final}

`final` means that something cannot be changed after a certain point, and what cannot change depends on where the keyword appears.

- A **final variable**, whether a local variable, a parameter or a field, can be assigned only once, as for the [final locals](/basics-of-java-for-c-programmers#final) of Java for C programmers. A final instance field must be assigned exactly once by the end of every constructor: in its declaration, in an instance initializer block or in the constructor itself. A final field declared without a value, such as `catalogNumber` below, is called a blank final.
- A **final method** cannot be overridden in a subclass.
- A **final class** cannot be extended. `String` and `Integer` are final, so no subclass can change how they behave while still passing as a `String` or an `Integer`.

```java title="FinalDemo.java"
import java.util.ArrayList;
import java.util.List;

public class FinalDemo {
    static final int LOAN_DAYS = 14;    // one constant for the class
    final int catalogNumber;            // blank final: set once per object
    final List<String> borrowers = new ArrayList<>();

    FinalDemo(int catalogNumber) {
        this.catalogNumber = catalogNumber;
    }

    public static void main(String[] args) {
        FinalDemo book = new FinalDemo(101);
        book.borrowers.add("Asha");     // the list object can change
        book.borrowers.add("Ravi");
        System.out.println(book.catalogNumber + " " + book.borrowers
                + " for " + LOAN_DAYS + " days");
        // book.borrowers = new ArrayList<>();   does not compile
        // book.catalogNumber = 102;             does not compile
    }
}
```

<details><summary>Output, and the reassignment that does not compile</summary>

```text output-of="FinalDemo.java"
101 [Asha, Ravi] for 14 days
```

```java title="FinalReassign.java"
import java.util.ArrayList;
import java.util.List;

public class FinalReassign {
    final List<String> borrowers = new ArrayList<>();

    public static void main(String[] args) {
        FinalReassign book = new FinalReassign();
        book.borrowers = new ArrayList<>();
    }
}
```

</details>

The program prints `101 [Asha, Ravi] for 14 days`; `borrowers` is an `ArrayList`, a growable list from the [collections framework](/collections-in-java#lists). Either commented line, put back into the code, is rejected with "cannot assign a value to final variable" followed by the name of the field.

> [!IMPORTANT] A final reference does not make an object immutable
> `final` applies to the variable, and the variable holds a reference. `book.borrowers` will always refer to the same `ArrayList`, but that list is an ordinary mutable object, and `add` changes it freely. An immutable object needs much more: every field private and final, no method that changes state, a class that cannot be extended (declared `final`, or with only private constructors), and no mutable object shared with outside code, whether it comes in through a constructor argument or goes out through a return value. The chapter on [immutability in Java](/immutability-in-java) designs such classes.

A constant for the whole program belongs in a `static final` field named in UPPER_SNAKE_CASE, as `LOAN_DAYS` is. A plain `final` instance field such as `final double PI = 3.14159;` would give every object its own copy of the same value. `LOAN_DAYS` is also a constant variable in the sense of the [previous section](#class-init), so its value is copied into every class that reads it. After a change to its value, every class that reads it must be recompiled as well as the class that declares it.

<Quiz id="q5" />

## The order of object initialization {#init-order}

With static and instance initialization both in play, this is the complete order in which Java runs code for `new`:

1. If the class is not initialized yet, initialize it: its superclass first, then its own static field initializers and static blocks in source order. This happens once per class.
2. Allocate the object and set every instance field to its default value.
3. Call the constructor that the arguments select. If it calls `this(...)`, continue in that constructor, and so on until a constructor does not.
4. That constructor calls the superclass constructor through `super(...)`, written or implicit, which runs steps 3 to 6 for the superclass.
5. Run the instance field initializers and instance initializer blocks in source order.
6. Run the rest of that constructor's body, then the rest of each constructor that delegated to it with `this(...)`.

Since Java 25, statements written before a `this(...)` or `super(...)` call run before that call, in steps 3 and 4. They may not read the object under construction or call its methods; they may only assign its fields that have no initializer, so they never see it half-built.

An instance initializer is a bare block `{ ... }` in the class body. The compiler copies it, together with every instance field initializer, into each constructor that calls `super(...)`, right after that call. Few classes need one now that constructors can delegate, but it shows up in puzzles. The program below prints a line from every place where initialization code can sit.

```java title="InitOrder.java"
class Book {
    static String shelf = InitOrder.log("static field initializer");
    String title = InitOrder.log("instance field initializer");

    static { InitOrder.log("static block"); }

    { InitOrder.log("instance block"); }

    Book() {
        this("untitled");
        InitOrder.log("no-arg constructor body");
    }

    Book(String title) {
        InitOrder.log("one-arg constructor body");
    }
}

public class InitOrder {
    static String log(String s) { System.out.println(s); return s; }

    public static void main(String[] args) {
        log("-- new Book()");
        new Book();
        log("-- new Book(\"Dune\")");
        new Book("Dune");
    }
}
```

```text output-of="InitOrder.java"
-- new Book()
static field initializer
static block
instance field initializer
instance block
one-arg constructor body
no-arg constructor body
-- new Book("Dune")
instance field initializer
instance block
one-arg constructor body
```

The first `new Book()` is the first active use of `Book`, so the two static lines come first, in source order, and never again. `Book()` delegates to `Book(String)`, so the instance initializers run once, inside `Book(String)` right after its implicit `super()`, and the one-argument body prints before the rest of the no-argument body. The second object skips class initialization and starts directly at the instance initializers. Figure 4 lays out the same sequence.

![A vertical flow of seven boxes for new Book(). A dashed box at the top, marked once per class, holds the static field initializer and the static block in source order. Then: allocate the object with every field at its default; Book() runs this("untitled"); Book(String) calls super(), which runs Object(); the instance field initializer and the instance block in source order; the rest of the Book(String) body; the rest of the Book() body.](figures/init-order.svg)

*Figure 4. What new Book() runs, in order. The dashed step happens only for the first active use of the class.*

Source order inside each group is the rule behind the classic puzzles. Code that runs during class initialization and reads a static field declared further down, for example through a method call, sees that field's default value. (Reading it directly by its simple name is rejected by the compiler as an illegal forward reference.) A constructor called from a static initializer, for example to create a single shared instance, is the usual way this happens. The next quiz question is one such puzzle.

<Quiz id="q6" />

## toString, equals and hashCode {#object-methods}

Every class extends `Object`, directly or through its superclasses, and inherits a few methods from it. Three of them decide how objects print and compare:

- `toString()` returns a text form of the object. The version in `Object` gives the class name, an `@` and the hash code in hexadecimal, which is rarely useful. String concatenation and `println` call `toString` automatically, so overriding it is the usual way to make objects print well.
- `equals(Object)` says whether two objects are equal. The version in `Object` is the same test as `==`: an object equals only itself.
- `hashCode()` returns an `int` that hash-based collections use to locate objects. Equal objects must return equal hash codes.

Two `Reader` objects created with the same id 7 and the same name are still two objects, so in the program below `a == b` and `a.equals(b)` are both `false`, while the overridden `toString` prints `Reader 7 (Asha)`. The `@Override` annotation asks the compiler to check that the method really overrides a method of a superclass. Writing `equals` and `hashCode` correctly takes care, because the two must obey a joint contract, and [the Object methods chapter](/java-object-methods#hashcode-contract) is devoted to it.

<details><summary>Full program and output</summary>

```java title="Equality.java"
class Reader {
    int id;
    String name;

    Reader(int id, String name) {
        this.id = id;
        this.name = name;
    }

    @Override
    public String toString() {
        return "Reader " + id + " (" + name + ")";
    }
}

public class Equality {
    public static void main(String[] args) {
        Reader a = new Reader(7, "Asha");
        Reader b = new Reader(7, "Asha");
        System.out.println(a == b);
        System.out.println(a.equals(b));
        System.out.println(a);
    }
}
```

```text output-of="Equality.java"
false
false
Reader 7 (Asha)
```

</details>

<Quiz id="q7" />

## A first look at records {#records}

Many classes exist only to carry a few values. They need a constructor that copies its arguments into private final fields, an accessor for each field, and `equals`, `hashCode` and `toString` based on those fields. Since Java 16 a **record** declares all of that in one line. `record Loan(int book, int member) {}` is a final class with two private final fields, a constructor that takes both values, the accessors `book()` and `member()`, and `equals`, `hashCode` and `toString` that compare and print the field values. `new Loan(101, 7)` prints as `Loan[book=101, member=7]` and equals any other `Loan` with the same two numbers. [Java records](/java-records) covers them fully, including compact constructors that validate their arguments.

<details><summary>Full program and output</summary>

```java title="LoanRecord.java"
record Loan(int book, int member) {}

public class LoanRecord {
    public static void main(String[] args) {
        Loan loan = new Loan(101, 7);
        System.out.println(loan);
        System.out.println(loan.book() + " " + loan.member());
        System.out.println(loan.equals(new Loan(101, 7)));
    }
}
```

```text output-of="LoanRecord.java"
Loan[book=101, member=7]
101 7
true
```

</details>

A record applies several ideas from this chapter at once: a canonical constructor, final fields and generated `Object` methods. The [next chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes) builds one class on another with `extends`, which adds `super(...)` to the constructor chain described here and lets the JVM, instead of the compiler, choose which method runs.
