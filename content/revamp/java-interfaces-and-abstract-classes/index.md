---
title: "Abstract Classes and Interfaces: Contracts, Default Methods and Interface Evolution"
slug: "java-interfaces-and-abstract-classes"
date: "2026-12-14"
updated: "2026-12-14"
description: "How Java describes a type without fully implementing it: abstract classes with state and constructors, interfaces as contracts that a class can combine, interface constants, and the default, static and private interface methods that let an interface evolve without breaking its implementations."
tags: [java, interfaces, abstract-classes, default-methods, multiple-inheritance, oop, interface-evolution]
series: "Java"
series_order: 9
teaches: [abstract-classes, multiple-inheritance-of-type, interface-constants, interface-evolution-problem, default-method-resolution-rules, interfaces-default-static-private-methods, interface-vs-abstract-class-choice]
mentions: [extends-and-super, dynamic-method-dispatch, method-overriding-rules, upcasting-downcasting, overridable-calls-in-constructors, constructor-chaining, object-class-methods, import-and-static-import, lambda-expressions, functional-interface, records, sealed-classes]
prerequisites: [extends-and-super, dynamic-method-dispatch, method-overriding-rules, object-class-methods]
merged_from: []
---

Some types describe an idea that is only partly known. Every shape has an area, but the formula depends on whether the shape is a circle or a rectangle, and an object that is merely "a shape" makes no sense. Java has two tools for types like this. An **abstract class** is a class that leaves some methods without a body and cannot be instantiated; it may still hold fields and run constructors. An **interface** names a set of operations that a class promises to provide, and a class may make that promise for several interfaces at once.

Since Java 8, interfaces can also carry method bodies, which changed how libraries grow over time and blurred the old line between the two tools. This chapter covers both tools, the rules for interface methods with bodies, and how to choose between an interface and an abstract class.

**Prerequisites:** [Inheritance and polymorphism](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes) for `extends`, `super`, overriding and dynamic dispatch, and [the Object class](/java-object-methods) for the methods every class inherits.

## Abstract classes {#abstract-classes}

A drawing program keeps a list of shapes and asks each one for its area. The code that loops over the list should not care which kind of shape it holds, so all shapes need a common type with an `area()` method. That type cannot compute an area itself. It can, however, hold what every shape shares, such as a name, and it can offer methods built on top of `area()`.

An abstract class expresses exactly this. The keyword `abstract` on the class means it cannot be instantiated, and `abstract` on a method means the method has no body and a subclass must supply one.

```java id="shape-core"
abstract class Shape {
    private final String name;

    protected Shape(String name) {      // runs when a subclass object is created
        this.name = name;
    }

    abstract double area();             // no body: every subclass decides

    String describe() {                 // concrete: shared by every shape
        return name + " with area " + "%.2f".formatted(area());
    }
}
```

`Circle` and `Rectangle` extend `Shape`. Each passes its name to the constructor with `super("circle")` or `super("rectangle")` and overrides `area()` with its own formula. A loop over a `Shape[]` holding a circle of radius 5 and a 4 by 6 rectangle prints `circle with area 78.54` and `rectangle with area 24.00`: $\pi \times 5^2 \approx 78.54$ and $4 \times 6 = 24$.

<details><summary>Full program</summary>

```java title="ShapesDemo.java"
abstract class Shape {
    private final String name;

    protected Shape(String name) {      // runs when a subclass object is created
        this.name = name;
    }

    abstract double area();             // no body: every subclass decides

    String describe() {                 // concrete: shared by every shape
        return name + " with area " + "%.2f".formatted(area());
    }
}

class Circle extends Shape {
    private final double radius;

    Circle(double radius) {
        super("circle");
        this.radius = radius;
    }

    @Override
    double area() {
        return Math.PI * radius * radius;
    }
}

class Rectangle extends Shape {
    private final double length;
    private final double width;

    Rectangle(double length, double width) {
        super("rectangle");
        this.length = length;
        this.width = width;
    }

    @Override
    double area() {
        return length * width;
    }
}

public class ShapesDemo {
    public static void main(String[] args) {
        Shape[] shapes = { new Circle(5.0), new Rectangle(4.0, 6.0) };
        for (Shape shape : shapes) {
            System.out.println(shape.describe());
        }
    }
}
```

```text output-of="ShapesDemo.java"
circle with area 78.54
rectangle with area 24.00
```

</details>

The method `describe()` is written once in `Shape` and calls `area()`, which only the subclasses define. When it runs on a circle, dynamic dispatch picks `Circle`'s `area()`. A concrete method that fixes the steps of an algorithm and leaves some steps to subclasses is called the **template method** pattern, and it is the most common reason to write an abstract class. [Functional design patterns](/functional-design-patterns#template-method) later rewrites it with a function in place of the abstract method.

The rules are short.

- A class declared `abstract` cannot be instantiated with `new`, even if it has no abstract methods. It can still be the type of a variable, a parameter or an array, as `Shape[]` is above.
- A class that declares or inherits an abstract method without implementing it must itself be declared `abstract`. A concrete subclass must implement every inherited abstract method.
- An abstract class may have everything an ordinary class has: instance fields, constructors, static members, and concrete methods with any access level. Its constructors run as part of creating a subclass object, through [constructor chaining](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#constructors).
- An abstract method has no body and ends with a semicolon. It cannot be `private`, `static` or `final`, because each of those prevents a subclass from overriding it, and an abstract class cannot be `final`.

Breaking the first two rules gives these compiler errors:

<details><summary>Two classes the compiler rejects</summary>

```java id="newshape-src"
abstract class Shape {
    abstract double area();
}

class Triangle extends Shape {        // forgets area()
}

public class NewShape {
    public static void main(String[] args) {
        Shape shape = new Shape();    // Shape is abstract
    }
}
```

```console id="newshape-out"
$ javac NewShape.java
NewShape.java:5: error: Triangle is not abstract and does not override abstract method area() in Shape
class Triangle extends Shape {        // forgets area()
^
NewShape.java:10: error: Shape is abstract; cannot be instantiated
        Shape shape = new Shape();    // Shape is abstract
                      ^
2 errors
```

</details>

> [!DEEPER] Going deeper
>
> A constructor of an abstract class should not call an abstract method. The superclass constructor runs before the subclass's field initializers, so if `Shape`'s constructor called `area()`, `Circle`'s `area()` would run while `radius` still held its default value 0.0, and the circle would report an area of zero. The [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#constructor-calls) shows this trap with a running program.
>
> An abstract class with no abstract methods is legal and sometimes useful: it says "extend me, do not instantiate me" while giving every method a working body. A private constructor achieves something different, since it stops subclassing as well.

<Quiz id="q1" />

## Interfaces: contracts without state {#interfaces}

An abstract class is still a class, and a Java class extends exactly one superclass. Many types do not fit in a single family tree. A robot dog behaves like an animal and also like a machine with a battery, and code that recharges machines should be able to accept it without knowing it is a dog.

An **interface** is a reference type that lists operations without fixing how they work. A class that declares `implements` for an interface promises to provide every operation the interface lists, and the compiler holds it to the promise. In return, an object of the class can be used wherever the interface type is expected.

```java id="robotdog-key"
interface Animal {
    String sound();
}

interface Machine {
    int batteryPercent();
    void recharge();
}

class RobotDog extends Pet implements Animal, Machine {
    private int battery = 40;

    RobotDog(String name) {
        super(name);
    }

    @Override public String sound() { return "mechanical bark"; }
    @Override public int batteryPercent() { return battery; }
    @Override public void recharge() { battery = 100; }
    @Override String sleep() { return "powers down"; }
}
```

`Pet` is an abstract class with a `name` field, a constructor and an abstract `sleep()` method, so `RobotDog` extends one class and implements two interfaces. The program creates one robot dog named Rex and stores the same reference in three variables of types `Animal`, `Machine` and `Pet`. Through `machine` it reads the battery at 40, recharges it and reads 100; through `pet` it prints `Rex powers down`; and `animal instanceof Machine` is `true`, because the object behind the `Animal` reference also implements `Machine`.

<details><summary>Full program</summary>

```java title="RobotDogDemo.java"
interface Animal {
    String sound();
}

interface Machine {
    int batteryPercent();
    void recharge();
}

abstract class Pet {
    private final String name;

    protected Pet(String name) {
        this.name = name;
    }

    String name() {
        return name;
    }

    abstract String sleep();
}

class RobotDog extends Pet implements Animal, Machine {
    private int battery = 40;

    RobotDog(String name) {
        super(name);
    }

    @Override public String sound() { return "mechanical bark"; }
    @Override public int batteryPercent() { return battery; }
    @Override public void recharge() { battery = 100; }
    @Override String sleep() { return "powers down"; }
}

public class RobotDogDemo {
    public static void main(String[] args) {
        RobotDog rex = new RobotDog("Rex");
        Animal animal = rex;            // three views of one object
        Machine machine = rex;
        Pet pet = rex;

        System.out.println(animal.sound());
        System.out.println(machine.batteryPercent());
        machine.recharge();
        System.out.println(machine.batteryPercent());
        System.out.println(pet.name() + " " + pet.sleep());
        System.out.println(animal instanceof Machine);
        // animal.recharge();           // does not compile: Animal has no recharge()
    }
}
```

```text output-of="RobotDogDemo.java"
mechanical bark
40
100
Rex powers down
true
```

</details>

![One RobotDog object in the middle holds the fields name = "Rex" and battery = 100. Three reference variables point at it. The variable animal of type Animal can call sound(); machine of type Machine can call batteryPercent() and recharge(); pet of type Pet can call name() and sleep(). Above the object, the type RobotDog has one solid arrow to its superclass Pet, labelled extends, and two dashed arrows to the interfaces Animal and Machine, labelled implements.](figures/robotdog-views.svg)

*Figure 1. One object, three views. The declared type of a reference decides which methods the compiler allows; the object decides which body runs.*

Figure 1 shows the rule from the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#dispatch) applied to interfaces. The declared type of a reference decides which methods may be called through it, so `animal.recharge()` does not compile even though the object has a `recharge()` method. The class of the object decides which body runs when a call is allowed. A cast such as `(Machine) animal` compiles and succeeds here; on an object that does not implement `Machine` it would throw a `ClassCastException`.

The precise rules for interfaces are these.

- A method declared in an interface without a body is implicitly `public` and `abstract`. Writing those keywords is allowed but redundant.
- The implementing method must therefore be `public`. Leaving `public` off makes it package-private, which is weaker access, and javac rejects it with "attempting to assign weaker access privileges; was public".
- An interface has no instance fields and no constructors, so `new Animal()` does not compile. The interface has no state for a constructor to set up. An object of an interface type can still be created on the spot by an [anonymous class](/packages-nested-classes-and-access-control-in-java#local-anonymous) or a lambda, both of which define a class that implements the interface.
- A class may implement any number of interfaces, and an interface may extend any number of other interfaces, as in `interface Robot extends Animal, Machine`. An interface cannot extend a class.
- If two interfaces declare the same abstract method, such as `void reset()`, one public method in the class implements both. If they declare it with unrelated return types, such as `int size()` and `long size()`, no class can implement both, and javac reports that the types "both define size(), but with unrelated return types".
- An abstract class that implements an interface may leave some of its methods unimplemented; its first concrete subclass must supply them.

This is **multiple inheritance of type**: a `RobotDog` is an `Animal`, a `Machine` and a `Pet` at the same time. Java permits it for interfaces and forbids it for classes. The reason is the diamond problem, which the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#extends) introduced. If two superclasses both had a field `battery` and a method `recharge()`, a class extending both would face two copies of the state and two candidate bodies, with no good answer for either. An interface has no instance fields, so implementing it twice through different paths duplicates nothing. Interfaces with method bodies bring back the question of competing bodies, and the section on [which default wins](#resolution) gives Java's answer.

An interface may even declare nothing at all. `Cloneable` and `Serializable` have no methods; a class implements them to mark itself as allowing an operation, and the JDK tests the mark at run time. `Object.clone()` throws `CloneNotSupportedException` for an object whose class does not implement `Cloneable`, as [the Object class chapter](/java-object-methods#copying) shows, and [serialization](/traditional-java-io) refuses objects that are not `Serializable`. Such an empty interface is called a **marker interface**.

<Quiz id="q2" />

### Interface constants {#constants}

An interface may declare fields, but every field in an interface is implicitly `public`, `static` and `final`, and it must be initialized where it is declared. Such a field is a named constant shared by everyone, and no implementing class can assign to it. `int MAX_PLAYERS = 2;` in an interface means exactly `public static final int MAX_PLAYERS = 2;`.

A constant that belongs to the contract, such as the largest value a method accepts, can sensibly live in the interface. A common misuse is the **constant interface**: an interface with no methods, implemented only so that the class can write the constant names without a prefix.

<details><summary>A constant interface and the usual fix</summary>

```java title="ConstantsDemo.java"
interface GameSettings {                // the constant-interface anti-pattern
    int MAX_PLAYERS = 2;                // implicitly public static final
    String GAME_NAME = "Chess";
}

class ChessGame implements GameSettings {
    String settings() {
        return GAME_NAME + " for " + MAX_PLAYERS;
    }
}

final class ChessRules {                // the fix: a class that only holds constants
    private ChessRules() { }            // no instances
    static final int MAX_PLAYERS = 2;
    static final String GAME_NAME = "Chess";
}

public class ConstantsDemo {
    public static void main(String[] args) {
        System.out.println(new ChessGame().settings());
        System.out.println(ChessGame.MAX_PLAYERS);      // leaked into ChessGame
        System.out.println(ChessRules.GAME_NAME + " for " + ChessRules.MAX_PLAYERS);
    }
}
```

```text output-of="ConstantsDemo.java"
Chess for 2
2
Chess for 2
```

</details>

The shortcut has three costs. `implements` declares a type relationship, so every `ChessGame` now claims to be a `GameSettings`, which means nothing. The constants become part of `ChessGame`'s public interface: `ChessGame.MAX_PLAYERS` compiles, and so does the same name on every subclass, for as long as the class exists. And a later class that implements two such interfaces with a constant of the same name gets "reference to MAX_PLAYERS is ambiguous" wherever it uses the short name.

The usual fixes are to put a constant in the class it belongs to (as `Integer.MAX_VALUE` lives in `Integer`), to collect unrelated constants in a final class with a private constructor such as `ChessRules`, and to use an [enum](/java-enums) when the constants form a fixed set of choices. A static import, covered with [packages](/packages-nested-classes-and-access-control-in-java#packages), gives back the short names without the type relationship.

> [!DEEPER] Going deeper
>
> A `static final` field of primitive or `String` type initialized with a constant expression is a compile-time constant, and javac copies its value into every class that uses it. If a library changes `MAX_PLAYERS` from 2 to 4 and only the library is recompiled, client classes compiled earlier keep using 2 until they are recompiled too. This applies to constants in classes as well (the [classes chapter](/introduction-to-classes-objects-in-java#class-init) calls such fields constant variables), but interfaces made it common because constant interfaces were a popular habit before Java 5 added static imports.

<Quiz id="q3" />

## The evolution problem {#evolution}

A published interface has implementations that its author never sees. Adding an abstract method to it breaks all of them, in two different ways. A class that is recompiled no longer compiles, because it does not implement the new method. A class that was compiled earlier still loads, but a call to the new method on its objects fails at run time.

The terminal session below shows both. Version 1 of an interface `Shape` has only `double area();`, and a class `Square` implements it. `Main` creates a square of side 3. Version 2 adds the abstract method `String describe();`. `Main` is compiled against Version 2 and calls both methods on a square, using the `Square.class` file built against Version 1. Version 3 gives `describe()` a body instead.

```console id="evolve-out"
$ javac -d v1lib v1/Shape.java
$ javac -cp v1lib -d classes app/Square.java
$ javac -d v2lib v2/Shape.java
$ javac -cp v2lib:classes -d classes app/Main.java
$ java -cp v2lib:classes Main
9.0
Exception in thread "main" java.lang.AbstractMethodError: Receiver class Square does not define or inherit an implementation of the resolved method 'abstract java.lang.String describe()' of interface Shape.
	at Main.main(Main.java:5)
$ javac -cp v2lib -d recompiled app/Square.java
app/Square.java:1: error: Square is not abstract and does not override abstract method describe() in Shape
public class Square implements Shape {
       ^
1 error
$ javac -d v3lib v3/Shape.java
$ java -cp v3lib:classes Main
9.0
a shape with area 9.0
```

<details><summary>The three versions of Shape, Square and Main</summary>

```java id="evolve-v2"
public interface Shape {
    double area();
    String describe();                  // new abstract method
}
```

```java id="evolve-v3"
public interface Shape {
    double area();

    default String describe() {         // new method with a body
        return "a shape with area " + area();
    }
}
```

```java id="evolve-square"
public class Square implements Shape {
    private final double side;

    public Square(double side) {
        this.side = side;
    }

    @Override
    public double area() {
        return side * side;
    }
}
```

```java id="evolve-main"
public class Main {
    public static void main(String[] args) {
        Shape shape = new Square(3.0);
        System.out.println(shape.area());
        System.out.println(shape.describe());
    }
}
```

Version 1 is Version 3 without `describe()`.

</details>

With Version 2, the call to `area()` prints 9.0, and the call to `describe()` throws `AbstractMethodError`, because the old `Square.class` has no such method. Recompiling `Square` turns the run-time failure into a compile error. With Version 3 the same unchanged `Square.class` works, because the JVM finds the interface's body when the class has none.

![Three rows, one per version of the Shape interface, each with an arrow to its outcome. Version 1 declares area(), and Square.class compiles and runs. Version 2 adds the abstract method describe(); the old Square.class fails with AbstractMethodError, and Square.java does not compile. Version 3 adds describe() as a default method; the old Square.class runs and prints a shape with area 9.0.](figures/evolution.svg)

*Figure 2. Adding a method to a published interface. An abstract method breaks every existing implementation; a default method does not.*

Version 3 uses a **default method**, added in Java 8: an interface method with a body, marked `default`, that every implementing class inherits unless it overrides it. Java 8 needed it for the collections library. Lambdas called for new methods such as `forEach`, `removeIf` and `stream` on `Collection` and `Iterable`, and those interfaces had implementations everywhere outside the JDK. Every one of those methods was added as a default written in terms of `iterator()`, which all collections already had.

<details><summary>A collection class from before Java 8 on a modern JDK</summary>

The class below extends `AbstractCollection`, the JDK's partial implementation of `Collection`, and implements only `add`, `iterator` and `size`; the `<E>` after its name is a type parameter that stands for the element type, as the [generics chapter](/generics-in-java#generic-classes) explains. It is indented because it comes from inside a demo class, where `static` makes it behave like an ordinary top-level class. The calls after it use methods that Java 8 added to the interfaces. `s -> s.startsWith("r")` is a lambda expression, a compact way to pass a small function, introduced in [the functional programming chapter](/introduction-to-functional-programming-in-java).

```java id="legacy"
    /** A collection class written in 2005, never touched since. */
    static class Bag<E> extends AbstractCollection<E> {
        private final List<E> items = new ArrayList<E>();

        public boolean add(E e) {
            return items.add(e);
        }

        public Iterator<E> iterator() {
            return items.iterator();
        }

        public int size() {
            return items.size();
        }
    }
```

```java id="legacy-modern"
        Bag<String> bag = new Bag<>();
        bag.add("stream");
        bag.add("lambda");
        bag.add("record");

        bag.removeIf(s -> s.startsWith("r"));     // Collection, Java 8
        bag.forEach(s -> System.out.println(s));  // Iterable, Java 8
        System.out.println(bag.stream()           // Collection, Java 8
                .map(String::toUpperCase).toList());
```

```text id="legacy-out" output-of="legacybag"
stream
lambda
[STREAM, LAMBDA]
```

</details>

Your own interfaces can grow the same way. Here a `describe()` method is added to a shape interface in its second version; `Circle` keeps the default and `Square` overrides it. A `record` is a compact class whose fields are listed in its header, so `Circle` has one field `r`; records have [their own chapter](/java-records).

```java id="shapes-evolved"
    interface Shape {
        double area();                              // version 1

        default String describe() {              // added in version 2
            return "%s with area %.2f".formatted(
                    getClass().getSimpleName(), area());
        }
    }

    record Circle(double r) implements Shape {
        public double area() {
            return Math.PI * r * r;
        }
    }

    record Square(double side) implements Shape {
        public double area() {
            return side * side;
        }

        @Override
        public String describe() {               // may still override
            return "a square of side " + side;
        }
    }
```

For a circle of radius 1 and a square of side 2, the two calls print `Circle with area 3.14` and `a square of side 2.0`. A default method may call the interface's abstract methods, as `describe()` calls `area()`, because any object it runs on must implement them. Inside a default method, `this` is that object.

Three things a default method cannot do follow from what an interface is. It cannot use instance state, because the interface has no fields to hold any. It cannot be `final`, so an implementing class can always override it. And it cannot redefine `equals`, `hashCode` or `toString`: a default with one of those signatures is a compile error ("default method toString in interface Named overrides a member of java.lang.Object"), because the version inherited from `Object` would always win under the first rule of the next section.

<Quiz id="q4" />

## Which default wins? {#resolution}

Once interfaces carry bodies, a class can inherit the same method from several places: its superclass and one or more interfaces. Three rules, applied in order, decide which body the class gets.

**Rule 1: classes win.** A method declared in the class or in any of its superclasses takes priority over every interface default. Existing class hierarchies therefore keep their behaviour when an interface they implement later gains a default. **Rule 2: the most specific interface wins.** If one interface extends another and overrides its default, the subinterface's version is chosen.

The listings in this section are taken from inside one demo class, which is why they are indented and their classes are marked `static`. A `static` nested class behaves like an ordinary top-level class here; nested classes have [their own chapter](/packages-nested-classes-and-access-control-in-java#inner).

```java id="class-wins-specific"
    interface Greeter {
        default String greet() {
            return "hello from the interface";
        }
    }

    static class Base {
        public String greet() {
            return "hello from the class";
        }
    }

    static class Child extends Base implements Greeter { }

    interface Animal {
        default String sound() {
            return "...";
        }
    }

    interface Dog extends Animal {
        @Override
        default String sound() {
            return "woof";
        }
    }

    static class Puppy implements Animal, Dog { }  // Dog wins
```

`new Child().greet()` returns `"hello from the class"`, and `new Puppy().sound()` returns `"woof"`. Listing `Animal` next to `Dog` in the `implements` clause changes nothing, because `Dog` already extends `Animal`.

**Rule 3: otherwise the class must choose.** If two unrelated interfaces both provide a default with the same signature, the compiler refuses to guess. With `Left` and `Right` each returning a different `name()`, a class that implements both and declares nothing fails to compile:

```text id="conflict-err" output-of="conflict"
Conflict.java:15: error: types Left and Right are incompatible;
    static class Both implements Left, Right { }   // which name()?
           ^
  class Both inherits unrelated defaults for name() from types Left and Right
```

The class resolves the conflict by overriding the method. Inside the override, the form `X.super.m()` calls the default of a particular interface `X`:

```java id="explicit"
    interface Left {
        default String name() {
            return "left";
        }
    }

    interface Right {
        default String name() {
            return "right";
        }
    }

    static class Both implements Left, Right {
        @Override
        public String name() {                      // must resolve
            return Left.super.name() + "+" + Right.super.name();
        }
    }
```

`new Both().name()` returns `"left+right"`. The override may call one default, both, or neither.

Rule 3 also shows that a default method is not completely safe to add. If a class already implements `Left` and `Right`, and only `Left` has a default `name()`, adding the same default to `Right` in a later version makes the class stop compiling until it overrides `name()`.

<details><summary>The three classes run together</summary>

```text id="resolution-out" output-of="resolution"
hello from the class
woof
left+right
```

</details>

![Three stacked panels with small class diagrams. Rule 1, classes win: Child extends class Base, which declares greet(), and implements Greeter, which has a default greet(); Base is highlighted, and Child gets Base's greet(). Rule 2, the most specific interface wins: Dog extends Animal, both with a default sound(), and Puppy implements both; Dog is highlighted, and Puppy gets Dog's sound(). Rule 3, the class must choose: Both implements the unrelated interfaces Left and Right, each with a default name(), and must override name(). Solid arrows mean extends, dashed arrows mean implements.](figures/default-resolution.svg)

*Figure 3. The three resolution rules, applied in order.*

These rules settle the diamond problem for behaviour. A true diamond, where `Left` and `Right` both extend an interface `Top` with a default `name()` and neither overrides it, compiles without complaint: there is only one body, so nothing conflicts, and the class gets `Top`'s version. The compiler objects only when two different bodies reach the class and no rule picks one.

> [!DEEPER] Going deeper
>
> - **Rule 1 applies to abstract methods too.** If `Base` declares `public abstract String greet();`, then `Child extends Base implements Greeter` does not inherit `Greeter`'s default; javac reports that `Child` "does not override abstract method greet() in Base". A class can use this to force its subclasses to implement a method that an interface had defaulted.
> - **A default does not implement an abstract method of an unrelated interface.** If `Left` has a default `name()` and `Right` declares `String name();` without a body, a class implementing both must still override `name()`; javac reports that it "does not override abstract method name() in Right".
> - **`X.super` cannot skip past an override.** In `Puppy`, writing `Animal.super.sound()` is an error ("bad type qualifier Animal in default super call"; javac adds "redundant interface Animal is extended by Dog"), even though `Animal` is listed in `implements`, because `Dog` overrides `Animal`'s `sound()`. `X` must be a direct superinterface, one in the class's own `implements` clause, and its method must not be overridden by another direct supertype.

<Quiz id="q5" />

<Quiz id="q6" />

## Static and private interface methods {#static-private}

Interfaces may also contain **static methods** (since Java 8) and **private methods** (since Java 9). A static method belongs to the interface itself and is called through its name, which makes it the natural place for factory methods that return implementations, such as `Comparator.comparing` in the JDK. A private method can be called only from inside the interface, so several defaults or static methods can share code without adding it to the contract.

The interface below uses all three kinds. It describes a pricing rule, a function from a price to a new price. It has one abstract method, `apply`, so it is a **functional interface**, and its implementations can be written as lambda expressions: `price -> price` is an object whose `apply` returns its argument unchanged. The annotation `@FunctionalInterface` asks the compiler to check that the interface has exactly one abstract method. Lambdas and functional interfaces are taught properly in [the functional programming chapter](/introduction-to-functional-programming-in-java) and in [functional interfaces](/java-functional-interfaces); here they only make the listing short.

```java id="pricing"
    @FunctionalInterface
    interface Pricing {
        double apply(double price);

        static Pricing none() {                     // static factories
            return price -> price;
        }

        static Pricing percentOff(double percent) {
            return price -> price * (1 - checked(percent) / 100);
        }

        default Pricing then(Pricing next) {     // default combinator
            return price -> next.apply(apply(price));
        }

        default Pricing atLeast(double floor) {
            return then(price -> Math.max(price, floor));
        }

        private static double checked(double percent) {  // Java 9
            if (percent < 0 || percent > 100) {
                throw new IllegalArgumentException(
                        "percent: " + percent);
            }
            return percent;
        }
    }
```

The static methods `none` and `percentOff` create rules. The default methods `then` and `atLeast` build a new rule from an existing one. `a.then(b)` returns a new rule whose `apply` first runs `a` on the price and then passes the result to `b`. Inside that lambda, the bare `apply(price)` is the `apply` of `a`, the rule `then` was called on, and not the new rule calling itself. `r.atLeast(50)` is `r.then(...)` with a rule that raises any price below 50 to 50. The private static method `checked` validates a percentage for `percentOff` and is invisible outside the interface.

A sale that takes 30% off, then another 10%, and never goes below 50 turns a price of 100 into $100 \times 0.7 \times 0.9 = 63$. A price of 60 becomes $60 \times 0.7 \times 0.9 = 37.8$, which the floor raises to 50, and 200 becomes $200 \times 0.7 \times 0.9 = 126$. The program prints `63.0 50.0 126.0 9.99`, the last value coming from `none()` applied to 9.99.

<details><summary>Using the rules</summary>

`sale::apply` is a method reference (see [method references](/java-method-references)); it turns the same rule into the JDK's own `DoubleUnaryOperator`.

```java id="pricing-use"
        Pricing sale = Pricing.percentOff(30)
                              .then(Pricing.percentOff(10))
                              .atLeast(50);
        DoubleUnaryOperator asOperator = sale::apply;
        System.out.println(sale.apply(100) + " " + sale.apply(60) + " "
                + asOperator.applyAsDouble(200)
                + " " + Pricing.none().apply(9.99));
```

```text id="pricing-out" output-of="statics"
63.0 50.0 126.0 9.99
```

</details>

Static interface methods differ from static methods of classes in one respect: they are not inherited. A class `Special` that implements `Pricing` does not get a `Special.none()`, and an expression of the interface type cannot be used as the receiver either, so `sale.none()` fails with "illegal static interface method call". Outside the interface, a call must name the interface, as in `Pricing.none()`, or use a static import of `Pricing.none`; inside the interface's own methods the short name `none()` works.

<details><summary>The compiler's message for Special.none()</summary>

```java id="static-not-inherited"
    Pricing p = Special.none();     // statics are not inherited
```

```text id="static-not-inherited-err" output-of="staticnotinherited"
StaticNotInherited.java:21: error: cannot find symbol
    Pricing p = Special.none();     // statics are not inherited
                       ^
  symbol:   method none()
  location: class Special
```

</details>

The restriction is deliberate. If implementing classes inherited static methods, adding a static method to an interface could change which method an existing call in some implementing class refers to, which is the same kind of breakage default methods were designed to avoid.

The table lists every kind of member an interface can have.

| Member | Implicit modifiers | Body | Since |
|---|---|---|---|
| abstract method | `public abstract` | none | Java 1.0 |
| default method | `public` | yes | Java 8 |
| static method | `public` (or `private`) | yes | Java 8 |
| private method | none | yes | Java 9 |
| field | `public static final` | initializer | Java 1.0 |
| nested class, interface, enum or record | `public static` | yes | Java 1.1 (enums 5, records 16) |

A private method is either a private instance method, callable from defaults and other private instance methods, or a private static method, callable from any method of the interface. It cannot also be `default` or `abstract`. No interface member can be `protected`, and an interface method cannot be `final` or `synchronized`.

<Quiz id="q7" />

## Interface or abstract class? {#choosing}

With default methods, an interface can do most of what an abstract class can. The remaining differences decide which to use.

| Capability | Interface | Abstract class |
|---|---|---|
| A class may extend or implement several | yes | no, one superclass |
| Instance fields (state) | no, only constants | yes |
| Constructors | no | yes |
| Methods with bodies | default, static, private | any |
| `protected` or package-private members | no | yes |
| Method access | public, or private with a body | any access level |
| Implemented by a lambda | yes, if it has one abstract method | no |

The guidance follows from the table. Prefer an interface to describe what a type can do: a class can combine several, and a functional interface accepts a lambda. Choose an abstract class when implementations genuinely share state or construction logic, such as `Shape`'s `name` field, or when some members must be `protected`.

The two also combine well. A library can publish an interface as the type and add an abstract class that implements most of it, so that writing a new implementation takes only a few methods. The collections framework does this with `Collection` and `AbstractCollection`, `List` and `AbstractList`, and `Map` and `AbstractMap`. Clients write their code against the interface, and implementers extend the abstract class when it saves work, or implement the interface directly when their class already has a superclass.

> [!WARNING] Defaults are not a way to add state
>
> A default method that needs to remember something between calls has nowhere to keep it. Code that works around this with a static map from `this` to the stored value keeps every object alive in that map, which leaks memory, and breaks when several threads use it. If behaviour needs state, the state belongs in a class.

Two later features build on interfaces. A `sealed` interface (Java 17) lists the classes allowed to implement it, which suits a type with a fixed set of cases; see [sealed types](/sealed-types#syntax). And an interface that a [record](/java-records) implements gives a group of plain data classes a common type.

<Quiz id="q8" />

## Default methods that build new objects {#combinators}

The `then` and `atLeast` methods of `Pricing` return a new rule instead of computing a price. The same design works for any interface with one abstract method. The interface below comes from a small ledger program that records postings to accounts: a `Report` turns a list of postings into lines of text, a static factory makes the basic report, and two defaults wrap a report to add a title or keep only the first few lines.

<details><summary>The Report interface and its use</summary>

```java id="report"
/** A report turns postings into lines of text. */
@FunctionalInterface
public interface Report {

    List<String> render(List<Posting> postings);

    default Report titled(String title) {
        return postings -> {
            List<String> lines = new ArrayList<>();
            lines.add(title);
            lines.add("-".repeat(title.length()));
            lines.addAll(render(postings));
            return lines;
        };
    }

    default Report limit(int max) {
        return postings ->
                render(postings).stream().limit(max).toList();
    }

    static Report oneLinePerPosting() {
        return postings -> postings.stream()
                .map(p -> "%s %-14s %8.2f".formatted(
                        p.date(), p.account(), p.amount()))
                .toList();
    }
}
```

```java id="report-use"
        Report report = Report.oneLinePerPosting()
                              .limit(2)
                              .titled("First postings");
        report.render(ledger).forEach(System.out::println);
```

```text id="report-out" output-of="reportdemo"
First postings
--------------
2026-02-03 Expenses:Food     98.00
2026-02-20 Expenses:Rent    950.00
```

</details>

With three postings in the ledger, the report keeps two lines and puts a title above them. Each default returns a new `Report` that calls the old one, so reports are built by chaining calls, like the pricing rules. Designing interfaces in this style is the subject of [composing functions](/composing-functions).

**Problem.** Could `Report` have been an abstract class with the same methods? What would its users lose?

> [!SOLUTION] Show solution
>
> 1. The methods themselves would carry over. `titled` and `limit` become concrete methods, `oneLinePerPosting` stays static, and `render` becomes abstract.
> 2. A lambda can implement only an interface with a single abstract method, so every report would have to be written as a class, and the bodies of `titled`, `limit` and `oneLinePerPosting`, which return lambdas, would need classes too.
> 3. A class that already extends another class could no longer be a `Report`, because Java allows one superclass.
> 4. `Report` has no state and needs no constructor, so nothing on the abstract-class side of the table is gained. An interface is the better choice.
