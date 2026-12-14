---
title: "Thinking in Objects: From Procedures to Classes"
slug: "introduction-to-object-oriented-programming-using-java"
date: "2024-12-05T19:58:45.722Z"
updated: "2026-12-14"
description: "How object-oriented code differs from procedural code, what an object is, and a first look at encapsulation, inheritance, polymorphism and abstraction. The chapter ends with the design questions interviewers ask most: is-a or has-a, and composition or inheritance."
tags: [java, oop, objects, classes, encapsulation, inheritance, polymorphism, abstraction, composition]
series: "Java"
series_order: 5
teaches: [procedural-vs-object-oriented, object-state-and-behaviour, class-as-blueprint, instances-and-references, encapsulation-overview, inheritance-overview, polymorphism-overview, abstraction-overview, is-a-vs-has-a, composition-over-inheritance]
mentions: [struct-definition, references-not-pointers, garbage-collection-intro, constructors, this-keyword-and-shadowing, identity-vs-equality, access-modifier-matrix, extends-and-super, method-overriding-rules, override-annotation, dynamic-method-dispatch, upcasting-downcasting, method-overloading-resolution, abstract-classes, multiple-inheritance-of-type, varargs-methods, sealed-classes]
prerequisites: [basics-of-java-for-c-programmers, java-control-flow-and-methods]
merged_from: [introduction-to-object-oriented-programming-using-java]
---

The programs in the earlier chapters were built from static methods that take data as parameters, work on it and return a result. This style is called procedural programming, and it is how C programs are organised. It works well while a program is small. As the program grows, the data and the functions that are allowed to change it drift apart, and nothing in the language records which functions belong with which data. Object-oriented programming keeps them together. The program is made of objects, and each object holds some data together with the methods that work on that data.

This chapter gives an overview. It solves one small problem in both styles, explains what an object is, and introduces the four ideas that object-oriented design rests on: encapsulation, inheritance, polymorphism and abstraction. Each idea gets a short example here and a full chapter later in the series. The last sections take up a design question that comes up in almost every interview: when should one class extend another, and when should it hold a reference to the other instead?

**Prerequisites:** [Control flow and methods](/java-control-flow-and-methods) for static methods and pass-by-value, and [Java for C programmers](/basics-of-java-for-c-programmers) for references and garbage collection.

## One problem written two ways {#procedural-vs-oo}

A program needs the area and perimeter of two rectangles: a door 5 wide and 3 high, and a tile 4 wide and 2 high. In C, the natural solution is two functions and four variables.

```c title="rectangle.c"
#include <stdio.h>

double area(double width, double height) {
    return width * height;
}

double perimeter(double width, double height) {
    return 2 * (width + height);
}

int main(void) {
    double doorWidth = 5.0, doorHeight = 3.0;
    double tileWidth = 4.0, tileHeight = 2.0;

    printf("door area %.1f\n", area(doorWidth, doorHeight));
    printf("door perimeter %.1f\n", perimeter(doorWidth, doorHeight));
    printf("tile area %.1f\n", area(tileWidth, tileHeight));
    printf("mixed-up area %.1f\n", area(doorWidth, tileHeight));
    return 0;
}
```

The program prints a door area of 15.0, a door perimeter of 16.0 and a tile area of 8.0. The last call passes the door's width with the tile's height. The compiler accepts it, since both are `double` values, and the program prints an area of 10.0 for a rectangle that does not exist. Nothing in the code says that `doorWidth` and `doorHeight` describe the same rectangle. That knowledge lives only in the variable names.

A C [structure](/you-need-structures#struct-definition) fixes this particular slip by putting both sides into one value. The functions still live apart from the structure, though. Any code that can see the structure's definition can set its width to -2 (C programmers hide the definition behind an opaque pointer type to prevent that), and a reader who wants to know what can be done with a rectangle has to search the whole program for functions that take one.

Here is the same program in Java, written with a class.

```java title="RectangleDemo.java"
class Rectangle {
    private double width;
    private double height;

    Rectangle(double width, double height) {
        this.width = width;
        this.height = height;
    }

    double area() {
        return width * height;
    }

    double perimeter() {
        return 2 * (width + height);
    }
}

public class RectangleDemo {
    public static void main(String[] args) {
        Rectangle door = new Rectangle(5.0, 3.0);
        Rectangle tile = new Rectangle(4.0, 2.0);
        System.out.println("door area " + door.area() + ", perimeter " + door.perimeter());
        System.out.println("tile area " + tile.area());
    }
}
```

The class `Rectangle` declares two fields, `width` and `height`, and two methods. The block named `Rectangle(...)` with no return type is a **constructor**: `new Rectangle(5.0, 3.0)` creates an object, runs the constructor to fill in its fields, and returns a reference to it. Inside the constructor, `this.width` is the field of the object being built and plain `width` is the parameter. The call `door.area()` runs `area` on the door object, and inside `area` the names `width` and `height` mean that object's fields. The mixed-up call from the C program cannot be written, because `area` takes no arguments. The program prints a door area of 15.0, a perimeter of 16.0 and a tile area of 8.0. The word `private` means that only code inside `Rectangle` can use the fields, which the section on [encapsulation](#encapsulation) explains. Constructors and `this` are covered in detail in the [chapter on classes and objects](/introduction-to-classes-objects-in-java#constructors).

![Two panels. Top, procedural: four loose variables doorWidth 5.0, doorHeight 3.0, tileWidth 4.0 and tileHeight 2.0, and two separate functions, area and perimeter. Arrows lead from the variables to the functions, and a red dashed arrow from tileHeight to area marks the mixed-up call area(doorWidth, tileHeight), which compiles. Bottom, object-oriented: two objects, door with width 5.0 and height 3.0, and tile with width 4.0 and height 2.0. Each object box holds its fields and the methods area() and perimeter().](figures/procedural-vs-oo.svg)

*Figure 1. Procedural code passes loose data to separate functions; object-oriented code keeps each rectangle's data and methods in one object.*

The two styles differ in how they organise a program, and they can compute exactly the same things. Procedural code is organised around steps: functions receive data and transform it. Object-oriented code is organised around things: each class describes one kind of thing and the operations allowed on it. The table compares the two.

| | Procedural | Object-oriented |
|---|---|---|
| Unit of code | function | class (fields and methods together) |
| Data | passed from function to function | held inside objects |
| Who may change the data | any code that can see it | the object's own methods, if the fields are private |
| Adding a new operation | write one new function | add a method to every class concerned |
| Adding a new kind of data | change every function that handles the kinds | write one new class |

The last two rows show that neither style is better for every program. A short script or a numerical routine is often clearest as a few functions, and Java itself keeps procedural methods such as `Math.sqrt` that belong to no object. Objects pay off when a program has many kinds of data, each with rules about how it may change, because each rule then lives in one class.

## Objects: state, behaviour and identity {#objects}

An object has three properties.

- **State**: the current values of its fields. The door's state is a width of 5.0 and a height of 3.0.
- **Behaviour**: the methods that can be called on it, here `area()` and `perimeter()`. Behaviour may read the state, change it, or both.
- **Identity**: each object is a distinct thing in memory. Two objects can have identical state and still be two objects.

A **class** is the blueprint for objects of one type. It says which fields every object of that type has and which methods can be called on it, but it holds no particular width or height. Each `new` expression creates a fresh **instance** of the class with its own copy of every field (fields declared `static`, which the [next chapter](/introduction-to-classes-objects-in-java#static) introduces, are shared by all instances), so one class can produce any number of objects. In the rectangle program, `Rectangle` is one class and the door and the tile are two instances of it.

As the [chapter for C programmers](/basics-of-java-for-c-programmers#references) explained, a variable of a class type does not contain an object. It contains a **reference** to an object, or `null`. Assigning one such variable to another copies the reference, so both variables then lead to the same object. The next program uses that fact on a small library shelf.

```java title="Shelf.java"
class Book {
    private String title;
    private int copies;

    Book(String title, int copies) {
        this.title = title;
        this.copies = copies;
    }

    void lend() {
        copies--;
    }

    String describe() {
        return title + " (" + copies + " on the shelf)";
    }
}

public class Shelf {
    public static void main(String[] args) {
        Book first = new Book("Dune", 3);
        Book second = new Book("Dune", 3);
        Book alias = first;
        alias.lend();
        System.out.println(first.describe());
        System.out.println(second.describe());
        System.out.println((first == alias) + " " + (first == second));
    }
}
```

The program prints `Dune (2 on the shelf)`, then `Dune (3 on the shelf)`, then `true false`. The statement `Book alias = first;` creates no new book. It copies the reference, so `alias` and `first` lead to one object, and lending through `alias` changes the state that `first` sees. The variable `second` refers to a different object that started with the same state. Applied to references, `==` compares identity: it is true only when both sides refer to the same object. Whether two different objects hold equal values is a separate question, which the `equals` method answers; the [chapter on the Object class](/java-object-methods#identity) covers it.

![Three reference variables on the left: first, alias and second. Arrows from first and alias both lead to one Book object on the heap with title "Dune" and copies 2. The arrow from second leads to a second Book object with title "Dune" and copies 3. Notes below read: first == alias is true, first == second is false.](figures/references.svg)

*Figure 2. Two references to one object, and a second object with the same starting state.*

An object stays alive as long as the program can still reach it by following references from a variable in use, such as a local variable of a running method or a static field. Once it can no longer be reached, even if other unreachable objects still refer to it, the [garbage collector](/basics-of-java-for-c-programmers#gc) may reclaim its memory, so a Java program never frees an object itself.

> [!DEFINITION] Class, object, instance
> A **class** declares the fields and methods that its objects have. An **object**, also called an **instance** of the class, is created with `new` and has its own values for the fields. Variables of a class type hold references to objects, and `==` on two references is true only when they refer to the same object.

<Quiz id="q1" />

## Encapsulation: an object guards its own state {#encapsulation}

A bank account's balance must never be negative. If every class in the program can assign the balance field, the rule holds only as long as every line of code that touches the field remembers it. **Encapsulation** puts the rule in one place. The fields are private, and the only way to change them is through the class's own methods, which check each change before making it.

```java id="account-key"
class BankAccount {
    private String holder;
    private int balance;          // whole rupees, never negative

    boolean setHolder(String newHolder) {
        if (newHolder == null || newHolder.isBlank()) {
            return false;         // refuse, keep the old name
        }
        holder = newHolder;
        return true;
    }

    boolean withdraw(int amount) {
        if (amount <= 0 || amount > balance) {
            return false;
        }
        balance -= amount;
        return true;
    }
}
```

The listing leaves out the constructor, the getters `getHolder` and `getBalance`, and `deposit`, which refuses an amount that is zero or negative. Each method that changes the account returns `true` if it made the change and `false` if it refused. The full program opens an account for Asha, deposits 500 rupees, then tries a deposit of -50 (refused), a withdrawal of 800 (refused, since only 500 are in the account), a withdrawal of 200 (made) and a rename to an empty name (refused). It ends with 300 rupees in the account. A constructor cannot return `false`, so the full program's constructor throws an exception when the name is blank, and a finished class would usually do the same in every method that gets a bad argument; [exceptions](/java-exception-handling#custom) have their own chapter.

<details><summary>Full program and output</summary>

```java title="Bank.java"
class BankAccount {
    private String holder;
    private int balance;          // whole rupees, never negative

    BankAccount(String holder) {
        if (holder == null || holder.isBlank()) {
            throw new IllegalArgumentException("holder needs a name");
        }
        this.holder = holder;
    }

    String getHolder() {
        return holder;
    }

    int getBalance() {
        return balance;
    }

    boolean setHolder(String newHolder) {
        if (newHolder == null || newHolder.isBlank()) {
            return false;         // refuse, keep the old name
        }
        holder = newHolder;
        return true;
    }

    boolean deposit(int amount) {
        if (amount <= 0) {
            return false;
        }
        balance += amount;
        return true;
    }

    boolean withdraw(int amount) {
        if (amount <= 0 || amount > balance) {
            return false;
        }
        balance -= amount;
        return true;
    }
}

public class Bank {
    public static void main(String[] args) {
        BankAccount account = new BankAccount("Asha");
        System.out.println("deposit 500: " + account.deposit(500));
        System.out.println("deposit -50: " + account.deposit(-50));
        System.out.println("withdraw 800: " + account.withdraw(800));
        System.out.println("withdraw 200: " + account.withdraw(200));
        System.out.println("rename to \"\": " + account.setHolder(""));
        System.out.println(account.getHolder() + " has " + account.getBalance() + " rupees");
    }
}
```

```text output-of="Bank"
deposit 500: true
deposit -50: false
withdraw 800: false
withdraw 200: true
rename to "": false
Asha has 300 rupees
```

</details>

A **getter** is a method that returns the value of a field, and a **setter** is a method that changes one. A setter earns its place when it checks the new value, as `setHolder` does. A setter that stores whatever it receives makes the field public in all but name. Many fields need no setter at all: `balance` has none and changes only through `deposit` and `withdraw`, whose names describe what happens to an account.

To see what the word `private` buys, suppose `balance` were declared without it. Any class in the same package could then write `account.balance = -500;`, and the account would hold a value its own methods would never allow. With `private`, javac rejects that line with the message "balance has private access in BankAccount".

<details><summary>Full program (does not compile)</summary>

```java title="BrokenAccess.java"
class BankAccount {
    private int balance;

    int getBalance() {
        return balance;
    }
}

public class BrokenAccess {
    public static void main(String[] args) {
        BankAccount account = new BankAccount();
        account.balance = -500;
        System.out.println(account.getBalance());
    }
}
```

</details>

Encapsulation gives two benefits. The rule about the balance is written once, in the class that owns the balance, so no caller can break it. The representation can also change without touching any caller: the class could store paise in a `long` instead of rupees in an `int`, and every call to `deposit` would still compile and mean the same thing. Java has four access levels (`public`, `protected`, `private`, and package-private access when no modifier is written), and the [chapter on packages and access control](/packages-nested-classes-and-access-control-in-java#access-levels) gives the full table.

> [!WARNING]
> Access modifiers protect a design from mistakes in ordinary code. They are not a security mechanism. Code with enough privileges can read a private field through [reflection](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#reflection), and the field's value sits in the process's memory like any other data. Keeping a password in a private field does not keep it secret from an attacker who can run code in the same JVM.

<Quiz id="q2" />

## Inheritance: a class built on another {#inheritance}

Cars and bikes both have a make, and both can start and stop. Writing those parts twice would mean fixing every bug twice. **Inheritance** lets a class reuse another: `class Bike extends Vehicle` makes `Bike` a **subclass** of the **superclass** `Vehicle`. A subclass gets the superclass's fields and methods, adds its own, and may **override** a method by giving its own version of it.

In the program below, `Vehicle` has a private field `make`, a getter `getMake()`, and methods `start()` and `stop()` that print a general message. `Car` adds a field for the number of seats and overrides only `start()`. Here are `Bike` and the main method.

```java id="fleet-key"
class Bike extends Vehicle {
    Bike(String make) {
        super(make);
    }

    @Override
    void start() {
        System.out.println(getMake() + ": kick start");
    }

    @Override
    void stop() {
        System.out.println(getMake() + ": disc brakes on");
    }
}

public class Fleet {
    public static void main(String[] args) {
        Vehicle[] fleet = { new Car("Toyota", 5), new Bike("Yamaha") };
        for (Vehicle v : fleet) {
            v.start();
            v.stop();
        }
    }
}
```

The constructor's first statement, `super(make)`, runs the constructor of `Vehicle`, which stores the make. The annotation `@Override` asks the compiler to confirm that the superclass really has a method with this signature, so a misspelled `strat()` is reported as an error instead of quietly becoming a new method.

<details><summary>Full program</summary>

```java title="Fleet.java"
class Vehicle {
    private String make;

    Vehicle(String make) {
        this.make = make;
    }

    String getMake() {
        return make;
    }

    void start() {
        System.out.println(make + ": engine starts");
    }

    void stop() {
        System.out.println(make + ": brakes on");
    }
}

class Car extends Vehicle {
    private int seats;

    Car(String make, int seats) {
        super(make);
        this.seats = seats;
    }

    @Override
    void start() {
        System.out.println(getMake() + ": push-button start, " + seats + " seats");
    }
}

class Bike extends Vehicle {
    Bike(String make) {
        super(make);
    }

    @Override
    void start() {
        System.out.println(getMake() + ": kick start");
    }

    @Override
    void stop() {
        System.out.println(getMake() + ": disc brakes on");
    }
}

public class Fleet {
    public static void main(String[] args) {
        Vehicle[] fleet = { new Car("Toyota", 5), new Bike("Yamaha") };
        for (Vehicle v : fleet) {
            v.start();
            v.stop();
        }
    }
}
```

</details>

What exactly does a subclass inherit? It inherits the superclass's public and protected members, and its package-private members when both classes are in the same package. Private members are not inherited. A `Bike` object still contains the `make` field that `Vehicle` declared, since the superclass's constructor stored a value in it, but code written in `Bike` cannot name that field, which is why `Bike` calls `getMake()`. Constructors are not inherited at all: `Bike` has only the constructors it declares, so each subclass writes its own and passes the superclass's share of the work on with `super(...)`.

Every class except `Object` extends exactly one class; a class without an `extends` clause extends `Object`, so every class sits in one tree with `Object` at the root. Java leaves out multiple inheritance of classes mainly because two superclasses could each supply fields and constructors, and the object would need two copies or a rule to merge them. A class may instead implement any number of interfaces, which carry no instance fields; if two of them supply a method body with the same signature, the class must override it. The [abstraction](#abstraction) section introduces interfaces. The rules for [overriding](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#overriding), `super` and [constructor chaining](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#constructors) are the subject of the inheritance chapter.

## Polymorphism: one call, different behaviour {#polymorphism}

The loop in `main` declares `v` with the type `Vehicle`, yet the array holds a `Car` and a `Bike`. A superclass variable may refer to an object of any subclass, because every car is a vehicle. The loop prints:

```text output-of="Fleet"
Toyota: push-button start, 5 seats
Toyota: brakes on
Yamaha: kick start
Yamaha: disc brakes on
```

The same statement `v.start()` ran the car's version on the first pass and the bike's on the second. The second line shows the inherited `stop()` of `Vehicle`, which `Car` did not override. Two steps produce this behaviour. At compile time, the compiler uses the declared type `Vehicle` to check that the call is allowed: `Vehicle` has a `start()` method. At run time, the JVM looks at the class of the object that `v` refers to and runs that class's version of the method. This run-time choice is called **dynamic dispatch**, and the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#dispatch) shows how the JVM finds the method.

**Polymorphism**, Greek for "many forms", is the ability of one piece of code to work with objects of many classes, each responding in its own way. The loop never mentions `Car` or `Bike`. If a `Truck` subclass is added later, the loop handles trucks without a single change.

Assigning a subclass object to a superclass variable, called an **upcast**, needs no cast. The other direction is different. `Car car = vehicle;` does not compile, because the variable `vehicle` might refer to a bike; javac reports "incompatible types: Vehicle cannot be converted to Car". An explicit **downcast**, `Car car = (Car) vehicle;`, does compile. The JVM then checks the object's class when the cast runs, and if the object is not a `Car` it throws a `ClassCastException`. The [section on casting](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#casting) shows how `instanceof` avoids that.

<details><summary>Full programs: a missing cast and a failing downcast</summary>

```java title="NoCast.java"
class Vehicle {
}

class Car extends Vehicle {
}

public class NoCast {
    public static void main(String[] args) {
        Vehicle vehicle = new Car();
        Car car = vehicle;            // no cast: rejected by javac
        System.out.println(car);
    }
}
```

```java title="Casts.java"
class Vehicle {
}

class Car extends Vehicle {
}

class Bike extends Vehicle {
}

public class Casts {
    public static void main(String[] args) {
        System.setErr(System.out);    // show the uncaught exception on standard output
        Vehicle vehicle = new Bike(); // upcast: automatic
        System.out.println("vehicle holds a Bike");
        Car car = (Car) vehicle;      // downcast: compiles, fails at run time
        System.out.println("not reached");
    }
}
```

```text output-of="Casts.java"
vehicle holds a Bike
Exception in thread "main" java.lang.ClassCastException: class Bike cannot be cast to class Car (Bike and Car are in unnamed module of loader 'app')
	at Casts.main(Casts.java:15)
```

</details>

Java also has polymorphism that the compiler resolves. **Overloading** gives several methods the same name with different parameter lists, as in `println(int)` and `println(String)`, and the compiler picks one from the argument types, by [rules of its own](/introduction-to-classes-objects-in-java#resolution). [Generic types](/generics-in-java), such as a list that can hold any one element type, are a third form. In interviews, "polymorphism" without a qualifier usually means overriding with dynamic dispatch. The [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#binding) shows how overload resolution and dispatch interact.

<Quiz id="q3" />

<Quiz id="q4" />

## Abstraction: what an object does, without how {#abstraction}

A person using a TV remote presses the power button and does not need to know how the TV turns itself on. **Abstraction** applies the same idea to code. A class offers a small set of operations that say what it can do and hides how it does them, so callers depend only on the operations.

Java's main tool for abstraction is the **interface**: a type that declares methods, usually without bodies. A class that `implements` the interface supplies the bodies, and a variable of the interface type can refer to an object of any class that implements it. An interface's bodiless methods are implicitly public, and an overriding method may not reduce access, so the implementing methods must be declared `public`. (Since Java 8 an interface may also contain default and static methods with bodies, and since Java 9 private ones; the [interfaces chapter](/java-interfaces-and-abstract-classes#static-private) covers them.) Here a `Remote` works with any `Device`.

```java id="remote-key"
interface Device {
    void powerButton();
}

class Remote {
    private Device device;

    Remote(Device device) {
        this.device = device;
    }

    void pair(Device newDevice) {
        device = newDevice;
    }

    void pressPower() {
        device.powerButton();
    }
}
```

In the full program, `Television` and `AirConditioner` both implement `Device`, and each keeps a private on/off flag. The main method pairs a remote with a television and presses power twice, then pairs it with an air conditioner and presses once. It prints `TV on`, `TV off` and `AC on`. The code of `Remote` mentions neither class. A `Projector` that implements `Device` would work with the same remote, unchanged.

<details><summary>Full program and output</summary>

```java title="Living.java"
interface Device {
    void powerButton();
}

class Remote {
    private Device device;

    Remote(Device device) {
        this.device = device;
    }

    void pair(Device newDevice) {
        device = newDevice;
    }

    void pressPower() {
        device.powerButton();
    }
}

class Television implements Device {
    private boolean on;

    public void powerButton() {
        on = !on;
        System.out.println("TV " + (on ? "on" : "off"));
    }
}

class AirConditioner implements Device {
    private boolean on;

    public void powerButton() {
        on = !on;
        System.out.println("AC " + (on ? "on" : "off"));
    }
}

public class Living {
    public static void main(String[] args) {
        Remote remote = new Remote(new Television());
        remote.pressPower();
        remote.pressPower();
        remote.pair(new AirConditioner());
        remote.pressPower();
    }
}
```

```text output-of="Living"
TV on
TV off
AC on
```

</details>

An **abstract class** is the other tool. It can hold fields and finished methods like any class, and it can also declare methods without bodies that every concrete (non-abstract) subclass must supply. The [zoo](#zoo) at the end of this chapter uses one. The [chapter on abstract classes and interfaces](/java-interfaces-and-abstract-classes#choosing) compares the two in full.

Abstraction and encapsulation are easy to confuse, and interviewers often ask for the difference. Abstraction is a design decision about what the outside world sees: which operations exist and what they promise. Encapsulation is the mechanism that keeps the outside world from reaching past those operations, with private fields and methods that check their input. An ATM shows both. Its buttons and screen are the abstraction (withdraw, check balance), and the locked case around the cash and the computer is the encapsulation.

| Idea | In one line | Java tools, and the example here |
|---|---|---|
| Encapsulation | an object keeps its own state valid | `private` fields and methods that check (`BankAccount`) |
| Inheritance | a class reuses and specialises another | `extends`, `super`, `@Override` (`Car`, `Bike`) |
| Polymorphism | one call runs the actual object's method | overriding, interface types (the fleet loop) |
| Abstraction | callers rely on what an object does | interfaces, abstract classes (`Remote`, `Device`) |

The full treatment is spread over the next few chapters: [classes and objects](/introduction-to-classes-objects-in-java), [inheritance](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes), [abstract classes and interfaces](/java-interfaces-and-abstract-classes) and [access control](/packages-nested-classes-and-access-control-in-java).

<Quiz id="q5" />

## is-a or has-a {#is-a-has-a}

Classes relate to each other in two main ways. In an **is-a** relationship, every object of one class is also an object of another: every car is a vehicle, and every television is a device. Java expresses it with `extends`, or with `implements` for an interface. In a **has-a** relationship, one object holds a reference to another as a field: a remote has a device, and a zoo has animals.

The quick test is to say the sentence aloud. "A car is a vehicle" is true in every situation the program cares about. "A television is a remote control" is false, so a design with `class Television extends RemoteControl` is wrong, however convenient it looks. It would give every television all the methods of a remote, and it would let a television be passed to any method that expects a remote. The design in the [abstraction](#abstraction) section keeps the two apart: `Television` is a `Device`, and a `Remote` has a `Device`.

![Two diagrams. Top, is-a: a box Vehicle with boxes Car and Bike below it; lines from Car and Bike join and rise to Vehicle, ending in a hollow triangle labelled extends. Bottom, has-a: a box Remote joined to a box Device, marked interface, by an arrow labelled has a. Below Device, boxes Television and AirConditioner are joined to it by dashed lines ending in a hollow triangle labelled implements.](figures/is-a-has-a.svg)

*Figure 3. Solid lines with a hollow triangle show extends, dashed ones show implements, and the open arrow shows a field (has-a).*

The sentence test has a stricter form, which interviewers know as the Liskov substitution principle: code written for the superclass must still behave correctly when it receives a subclass object. A square is a rectangle in geometry, but suppose `Rectangle` had methods `setWidth` and `setHeight`. A `Square` subclass would have to change both sides in each method to stay square. Code that sets the width to 5 and the height to 3 and expects an area of 15 would then get 9, since the second call made both sides 3. So `Square extends Rectangle` fails the stricter test, although the sentence sounds right.

<Quiz id="q6" />

## Composition over inheritance {#composition}

**Composition** builds a class out of objects it holds in fields, and the class passes calls on to those objects where needed (this passing on is called **delegation**). The `Remote` is composed with a `Device`. A classic design book from 1994, *Design Patterns* by Gamma, Helm, Johnson and Vlissides, put the advice in a phrase: favour object composition over class inheritance. There are three reasons.

First, a subclass exposes every public method of its superclass, whether it makes sense or not. The JDK's own `java.util.Stack` extends `Vector`, a resizable array class. A stack should allow only push, pop and peek at the top, yet every `Stack` object also has `Vector`'s `add(int, E)`, which inserts an element in the middle. A stack class that held its elements in a private list and offered only the stack operations could never be misused that way. The JDK documentation now recommends `ArrayDeque` for stacks.

Second, a subclass depends on how its superclass is implemented as well as on what the superclass promises. Suppose a subclass of a set class counts elements by overriding both `add`, which adds one element, and `addAll`, which adds several, each adding to a counter. If the superclass's `addAll` happens to call `add` once per element, every element added through `addAll` is counted twice: adding 3 elements reports 6. The JDK's `HashSet` behaves exactly so, because its `addAll` comes from `AbstractCollection`, which calls `add` in a loop. A class that wraps a set and forwards to it has no such problem, since it never sees the set's internal calls.

Third, composition can change at run time. The remote switched from the television to the air conditioner with one call to `pair`. A class's superclass is fixed when the class is compiled.

Inheritance remains the right tool for a genuine is-a relationship, especially when the superclass was designed for extension and documents which methods subclasses may override. Since Java 17, a [sealed class](/sealed-types#syntax) can also list exactly which subclasses it permits. Inheriting from a class written by someone else for some other purpose, only to reuse a few of its methods, is the case composition handles better.

<Quiz id="q7" />

## A zoo that uses every idea {#zoo}

The last program brings the four ideas and both relationships together in a small zoo. Figure 4 shows its classes.

![A class diagram. An abstract class Animal, its name in italics, has private fields name, diet and weight and the methods getWeight, setWeight, sound (abstract, in italics) and describe. Lion and Elephant are joined to Animal by lines ending in a hollow triangle, labelled extends; each shows its method sound. Above, a class Zoo with private fields name and animals and the methods dailyRound and totalWeight points to Animal with an arrow labelled has many.](figures/zoo.svg)

*Figure 4. The zoo program: two is-a arrows into the abstract Animal, and one has-a arrow from Zoo. A minus sign marks a private field.*

`Animal` is declared `abstract class Animal`. An abstract class cannot be instantiated with `new`, and it may declare **abstract methods**, which have no body and must be implemented by every concrete subclass. Every animal has a sound, but there is no general animal sound, so `sound()` is abstract, and `Lion` and `Elephant` each supply one. `Animal` keeps its name, diet and weight in private fields, and its constructor and `setWeight` both refuse a weight that is zero or negative. Abstract classes are covered in [their own chapter](/java-interfaces-and-abstract-classes#abstract-classes). The method `describe()` is written once in `Animal` and calls `sound()`, which dispatch sends to the lion's or the elephant's version. Here is the zoo itself.

```java id="zoo-key"
class Zoo {
    private String name;
    private Animal[] animals;         // a zoo has animals

    Zoo(String name, Animal... animals) {
        this.name = name;
        this.animals = Arrays.copyOf(animals, animals.length);
    }

    void dailyRound() {
        System.out.println(name + ":");
        for (Animal animal : animals) {
            System.out.println("  " + animal.describe());
        }
    }

    double totalWeight() {
        double total = 0;
        for (Animal animal : animals) {
            total += animal.getWeight();
        }
        return total;
    }
}
```

The constructor takes the animals as a [varargs](/java-control-flow-and-methods#varargs) parameter, which arrives as an array. If the zoo stored that array directly, a caller who passed in an array of its own could later replace an animal behind the zoo's back, because both would hold references to the same array. `Arrays.copyOf` gives the zoo an array of its own. The animals themselves are still shared. In `main`, the variable `leo` keeps a reference to the lion after it goes into the zoo, so when `main` changes Leo's weight, the zoo sees the new weight too.

The program creates Leo, a lion of 190.5 kg, and Mala, an elephant of 1200 kg. The daily round prints one line per animal, and the total weight is 1390.5 kg. Setting Leo's weight to -5 is refused. Setting it to 195 is accepted, and the zoo's total becomes 1395.0 kg.

<details><summary>Full program and output</summary>

```java title="ZooDemo.java"
import java.util.Arrays;

abstract class Animal {
    private String name;
    private String diet;
    private double weight;            // kilograms, always positive

    Animal(String name, String diet, double weight) {
        if (weight <= 0) {
            throw new IllegalArgumentException("weight must be positive");
        }
        this.name = name;
        this.diet = diet;
        this.weight = weight;
    }

    double getWeight() {
        return weight;
    }

    boolean setWeight(double newWeight) {
        if (newWeight <= 0) {
            return false;
        }
        weight = newWeight;
        return true;
    }

    abstract String sound();          // no body: each kind of animal supplies one

    String describe() {
        return name + ": " + diet + ", " + weight + " kg, says " + sound();
    }
}

class Lion extends Animal {
    Lion(String name, double weight) {
        super(name, "carnivore", weight);
    }

    @Override
    String sound() {
        return "roar";
    }
}

class Elephant extends Animal {
    Elephant(String name, double weight) {
        super(name, "herbivore", weight);
    }

    @Override
    String sound() {
        return "trumpet";
    }
}

class Zoo {
    private String name;
    private Animal[] animals;         // a zoo has animals

    Zoo(String name, Animal... animals) {
        this.name = name;
        this.animals = Arrays.copyOf(animals, animals.length);
    }

    void dailyRound() {
        System.out.println(name + ":");
        for (Animal animal : animals) {
            System.out.println("  " + animal.describe());
        }
    }

    double totalWeight() {
        double total = 0;
        for (Animal animal : animals) {
            total += animal.getWeight();
        }
        return total;
    }
}

public class ZooDemo {
    public static void main(String[] args) {
        Lion leo = new Lion("Leo", 190.5);
        Zoo zoo = new Zoo("City Zoo", leo, new Elephant("Mala", 1200.0));
        zoo.dailyRound();
        System.out.println("total " + zoo.totalWeight() + " kg");
        System.out.println("Leo to -5 kg: " + leo.setWeight(-5));
        System.out.println("Leo to 195 kg: " + leo.setWeight(195.0));
        System.out.println("total " + zoo.totalWeight() + " kg");
    }
}
```

```text output-of="ZooDemo"
City Zoo:
  Leo: carnivore, 190.5 kg, says roar
  Mala: herbivore, 1200.0 kg, says trumpet
total 1390.5 kg
Leo to -5 kg: false
Leo to 195 kg: true
total 1395.0 kg
```

</details>

Each idea appears in a definite place. Encapsulation is the private weight, checked by both the constructor and the setter, and the copied array. Inheritance is `Lion extends Animal` and `Elephant extends Animal`. Polymorphism is `describe()` calling `sound()` without knowing which animal it has. Abstraction is the abstract `sound()`, which says that every animal makes a sound and leaves the sound to the subclass. Has-a is the zoo's array of animals.

<Quiz id="q8" />

## Exercise: design a lending library {#exercise}

**Problem.** A library lends books and DVDs. Every item has a catalog number, such as 101, and a title; a book also has an author, and a DVD has a running time. Books are lent for 14 days and DVDs for 7. Members borrow items, and a loan records which member has which item and when it is due. A member may hold at most 3 loans at a time. Choose the classes, say which relationships are is-a and which are has-a, decide where the 3-loan rule lives, and name two tempting designs that would be wrong.

> [!SOLUTION] Show solution
>
> 1. List the nouns that carry data and rules: `LibraryItem`, `Book`, `Dvd`, `Member`, `Loan` and `Library`.
> 2. Is-a: a book is a library item and a DVD is a library item, so `Book extends LibraryItem` and `Dvd extends LibraryItem`. `LibraryItem` holds the catalog number and the title in private fields. It can be abstract, since every real item is either a book or a DVD.
> 3. Polymorphism: `LibraryItem` declares `loanDays()`. `Book` returns 14 and `Dvd` returns 7, so the code that computes a due date calls `item.loanDays()` and never asks which kind of item it has.
> 4. Has-a: a `Loan` has a `Member`, a `LibraryItem` and a due date; the `Library` has its items and its loans.
> 5. Encapsulation: the method that creates a loan, for example `checkout` in `Library`, counts the member's current loans and refuses a new one when the member already has 3. Because the list of loans is private, no other code can add a loan without passing that check.
> 6. Wrong designs: `Member extends Library`, since a member is not a library, and `Loan extends Book`, since a loan is a record about a book and would wrongly inherit its author and title.

The [next chapter](/introduction-to-classes-objects-in-java) opens up the class itself: fields and their default values, constructors and `this`, static members, `final`, overloading, and the order in which a new object is initialised.
