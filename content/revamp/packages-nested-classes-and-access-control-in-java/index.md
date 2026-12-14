---
title: "Packages, Access Control and Nested Classes"
slug: "packages-nested-classes-and-access-control-in-java"
date: "2024-12-18T04:26:56.227Z"
updated: "2026-12-14"
description: "How Java names and groups classes with packages and imports, how the four access levels decide which code may use a member (including the protected rule that interviewers ask about), the four kinds of nested class with capture and the hidden outer reference, and how modules add a boundary above packages."
tags: [java, packages, imports, access-modifiers, protected, nested-classes, inner-classes, anonymous-classes, java-modules]
series: "Java"
series_order: 11
teaches: [package-declaration, import-and-static-import, fully-qualified-names, access-modifier-matrix, protected-access-rule, package-private-default, static-nested-classes, inner-classes-and-outer-this, local-classes, anonymous-classes, effectively-final-capture, anonymous-class-vs-lambda, inner-class-memory-leaks, jpms-modules-overview]
mentions: [package-directory-layout, classpath, fully-qualified-class-names, encapsulation-overview, method-overriding-rules, static-fields-and-methods, lambda-expressions, lambda-this-and-scope, local-and-nested-records, records, enum-types, javap-disassembly, garbage-collection-intro]
prerequisites: [a-beginners-journey-into-java-writing-your-first-real-world-program, introduction-to-classes-objects-in-java, introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes, java-interfaces-and-abstract-classes]
merged_from: [packages-nested-classes-and-access-control-in-java]
---

A program of five classes can keep them all in one folder, and every class can use every other. A program of five hundred classes cannot work that way. Two teams will both want a class called `Item`, and code in one corner of the program will start to depend on helper methods in another corner that were never meant to be used from outside. Java answers these problems at several levels. Packages give every class a unique full name and group related classes. Access modifiers decide which code may use a class, field, method or constructor. Nested classes let a helper class live inside the one class that needs it. Modules, the newest level, decide which packages a library offers to the rest of the program.

The chapter assumes classes, constructors and `static` from the [classes chapter](/introduction-to-classes-objects-in-java), and subclasses from the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes), which the `protected` level depends on, and interfaces from the [interfaces chapter](/java-interfaces-and-abstract-classes#interfaces), which local and anonymous classes often implement.

## Packages and imports {#packages}

The [first chapter](/a-beginners-journey-into-java-writing-your-first-real-world-program#packages-on-disk) showed the disk side of packages: a class of package `library.model` is compiled to `library/model/Book.class` below a root folder, `javac -d out` builds that tree, and the class path tells the JVM where the root is. This section covers what packages mean in the language.

**The package declaration.** The line `package com.example.animals;` must be the first statement of a source file; only comments may come before it. A file has at most one package declaration, and every class in the file belongs to that package. A file without one belongs to the unnamed package. That is fine for a one-file program, but no class in a named package can refer to a class of the unnamed package, so real projects always declare packages. Package names are lowercase by convention and begin with a reversed internet domain that the authors control, such as `com.example` or `org.apache`, so that names chosen by different organisations do not collide.

Packages do not nest in the language. The names `com.example` and `com.example.animals` share a prefix and sit in nested folders, but they are two unrelated packages, and neither has any special access to the other.

**Fully qualified names.** Every class has a full name made of its package name, a dot and its simple name: `com.example.animals.Animal`, `java.util.ArrayList`. Code can always use the full name. An **import declaration** only lets the file write the simple name instead. It has no effect at run time: the compiler replaces each simple name with the full one, and the class file contains only full names. There are three classic forms:

- A **single-type import**, `import java.util.ArrayList;`, makes one class available by its simple name.
- An **on-demand import**, `import java.util.*;`, makes every public class of that one package available as it is needed. It does not reach into subpackages: `java.util.*` does not import `java.util.function.Function`, because `java.util.function` is a different package.
- A **static import**, `import static java.lang.Math.max;`, makes a static member usable without its class name, so the code can write `max(7, 12)`. The form `import static java.lang.Math.*;` imports every static member of `Math`.

Two packages need no import at all: `java.lang`, which holds `String`, `System`, `Math` and the wrapper classes, and the file's own package.

```java title="Imports.java"
import java.awt.*;
import java.util.*;
import java.util.List;

import static java.lang.Math.max;
import static java.lang.Math.PI;

public class Imports {
    public static void main(String[] args) {
        List<String> titles = new ArrayList<>();
        titles.add("Dune");
        titles.add("Emma");
        Point desk = new Point(3, 4);
        java.time.DayOfWeek closed = java.time.DayOfWeek.SUNDAY;

        System.out.println(titles + " at desk " + desk.x + "," + desk.y);
        System.out.println(max(7, 12) + " " + PI);
        System.out.println("Closed on " + closed);
    }
}
```

The two on-demand imports both offer a type called `List`: `java.awt` has a class `List` (a list box for windows) and `java.util` has the interface `List`. With only the wildcards, the name is ambiguous and the file does not compile. A single-type import always wins over on-demand imports, so the third line settles the question in favour of `java.util.List`, while `Point` still arrives through `java.awt.*`. `DayOfWeek` is used by its full name without any import, and `max` and `PI` come from the static imports.

<details><summary>Output, and the error without the third import</summary>

```text output-of="Imports.java"
[Dune, Emma] at desk 3,4
12 3.141592653589793
Closed on SUNDAY
```

With the line `import java.util.List;` deleted, javac reports:

```text output-of="imports-ambiguous"
Imports.java:9: error: reference to List is ambiguous
        List<String> titles = new ArrayList<>();
        ^
  both interface java.util.List in java.util and class java.awt.List in java.awt match
1 error
```

</details>

Many teams avoid on-demand imports for this reason: a library that adds a class in a later release can make a name ambiguous in code that compiled before. Static imports are best kept for constants and a few well-known helpers, because a reader who sees `max(...)` cannot tell where it was declared without checking the imports.

**Module imports.** Java 25 added a fourth form. The declaration `import module java.base;` imports every public type of every package that the module `java.base` exports, which covers `java.util`, `java.io`, `java.time`, `java.nio.file` and many more; modules are explained in the [last section](#modules). The compact source files of the first chapter import `java.base` this way automatically. When two module imports offer the same simple name, as `java.base` and `java.desktop` both do for `List`, the name is ambiguous, and a single-type import or an on-demand package import settles it, since both take precedence over a module import.

<Quiz id="q1" />

## Four access levels {#access-levels}

The [OOP chapter](/introduction-to-object-oriented-programming-using-java#encapsulation) argued that a class should guard its own state. Access modifiers are how the compiler enforces that. Every member of a class (field, method, constructor or nested class) has one of four access levels. Three have keywords, and the fourth is what a member gets when it has no modifier.

- **private**: only code inside the same top-level class may use the member.
- **package-private** (no modifier): code in any class of the same package may use it.
- **protected**: code in the same package may use it, and so may subclasses in other packages, under a rule explained [below](#protected).
- **public**: any code may use it, subject to the module boundaries of the [last section](#modules).

Package-private access is often called "default access", but `default` is not an access modifier. In Java that word labels the fallback case of a `switch` and marks a [default method](/java-interfaces-and-abstract-classes#evolution) in an interface; to give a member package access, you write no modifier at all.

![A table with four rows, public, protected, package-private and private, and four columns: inside the class, same package, subclass in another package, and any other class. public has yes in all four cells. protected has yes, yes, a yes with a footnote, and no; the footnote says the subclass may use the member only through this, super or a reference whose type is the subclass or below it. package-private has yes, yes, no, no. private has yes and three noes.](figures/access-matrix.svg)

*Figure 1. Who may use a member at each access level. Each row allows everything the row below it allows.*

Read Figure 1 from the bottom up and each level adds to the one below. In particular, `protected` is wider than package-private, which many people get backwards in interviews: a protected member is visible to its whole package as well as to subclasses elsewhere.

Four more rules complete the picture.

- **Private access is decided by class.** A method of `Animal` may read the private fields of another `Animal` object passed to it. The `equals` methods of the [Object chapter](/java-object-methods#writing-equals) rely on this when they compare `other.title` with `title`.
- **Top-level classes have only two levels.** A class that is not nested is either `public` or package-private; `private class Hidden` at the top of a file is rejected with "modifier private not allowed here". A file may hold at most one public top-level class, and the file must then carry that class's name. Nested classes may use all four levels.
- **Interface members are public by default.** Abstract, default and static methods of an interface are public even without the keyword, and its fields are public constants; the exception is the private interface method, covered in the [interfaces chapter](/java-interfaces-and-abstract-classes#static-private).
- **Overriding cannot reduce access.** As the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#overriding) explains, an override may keep or widen the access of the method it replaces.

### A zoo in three packages {#zoo}

A small project shows every column of Figure 1. The class `Animal` in package `com.example.animals` has one method at each level. `Vet` lives in the same package. `Dog`, in package `com.example.pets`, extends `Animal`. `ZooKeeper` and `Main`, in package `com.example.zoo`, are unrelated to `Animal` and live in a third package.

![Three package boxes. The box com.example.animals holds Animal, with its four methods name() public, diet() protected, enclosure() package-private and chipId() private, and Vet. The box com.example.pets holds Dog, with an arrow "extends" to Animal. The box com.example.zoo holds ZooKeeper and Main. Beside each class outside Animal, a label lists what it may call: Vet may call name, diet and enclosure; Dog may call name and diet; ZooKeeper may call only name.](figures/zoo-packages.svg)

*Figure 2. The zoo project. Each class sees fewer of Animal's methods the further it is from Animal.*

```java title="Animal.java"
package com.example.animals;

public class Animal {
    private final String name;

    public Animal(String name) {
        this.name = name;
    }

    public String name() {            // public: every class
        return name;
    }

    protected String diet() {         // protected: package and subclasses
        return "mixed food";
    }

    String enclosure() {              // package-private: this package only
        return "north pen";
    }

    private String chipId() {         // private: this class only
        return "chip-" + name.toLowerCase();
    }
}
```

<details><summary>Vet.java, Dog.java, ZooKeeper.java and Main.java</summary>

```java title="Vet.java"
package com.example.animals;

public class Vet {
    public String checkUp(Animal patient) {
        return patient.name() + " eats " + patient.diet()
                + " in the " + patient.enclosure();
    }
}
```

```java title="Dog.java"
package com.example.pets;

import com.example.animals.Animal;

public class Dog extends Animal {
    public Dog(String name) {
        super(name);
    }

    public String shareBowl(Dog other) {
        return name() + " and " + other.name() + " share " + other.diet();
    }
}
```

```java title="ZooKeeper.java"
package com.example.zoo;

import com.example.animals.Animal;

public class ZooKeeper {
    public void feed(Animal animal) {
        System.out.println("Feeding " + animal.name());
    }
}
```

```java title="Main.java"
package com.example.zoo;

import com.example.animals.Vet;
import com.example.pets.Dog;

public class Main {
    public static void main(String[] args) {
        Dog rex = new Dog("Rex");
        new ZooKeeper().feed(rex);
        System.out.println(new Vet().checkUp(rex));
        System.out.println(rex.shareBowl(new Dog("Bella")));
    }
}
```

</details>

The sources sit in `src/com/example/animals`, `src/com/example/pets` and `src/com/example/zoo`. From the project folder, one `javac` command compiles them all into `out`, and `java` starts the class that has the `main` method, named by its full name:

```console id="zoo-session"
$ javac -d out $(find src -name '*.java')
$ java -cp out com.example.zoo.Main
Feeding Rex
Rex eats mixed food in the north pen
Rex and Bella share mixed food
```

`Vet` calls `diet()` and `enclosure()` on an `Animal` reference, which is allowed because it shares the package with `Animal`. `Dog` calls `name()`, which is public, and `diet()` on another `Dog`, which a subclass may do. `ZooKeeper` uses only `name()`. Nobody outside `Animal` calls `chipId()`.

A class in `com.example.zoo` that tries all four methods on an `Animal` gets one compile error for each method that is not public: "diet() has protected access in Animal", "enclosure() is not public in Animal; cannot be accessed from outside package" and "chipId() has private access in Animal". The message for package-private access is worded differently from the other two, which is worth knowing when reading compiler output.

<details><summary>The class that tries all four, and javac's errors</summary>

```java title="Intruder.java"
package com.example.zoo;

import com.example.animals.Animal;

public class Intruder {
    public void inspect(Animal animal) {
        System.out.println(animal.name());        // public: compiles
        System.out.println(animal.diet());        // protected
        System.out.println(animal.enclosure());   // package-private
        System.out.println(animal.chipId());      // private
    }
}
```

```text output-of="zoo-intruder"
src/com/example/zoo/Intruder.java:8: error: diet() has protected access in Animal
        System.out.println(animal.diet());        // protected
                                 ^
src/com/example/zoo/Intruder.java:9: error: enclosure() is not public in Animal; cannot be accessed from outside package
        System.out.println(animal.enclosure());   // package-private
                                 ^
src/com/example/zoo/Intruder.java:10: error: chipId() has private access in Animal
        System.out.println(animal.chipId());      // private
                                 ^
3 errors
```

</details>

**Choosing a level.** Give each member the narrowest level that works. Fields are private, and other classes reach them through methods. Helper classes and methods that collaborate inside one package stay package-private, which keeps them out of the package's public face. A protected member is a promise to every subclass anyone will ever write, anywhere, so it is part of the class's published contract and needs the same care as a public one. Public is for the operations the class exists to offer.

<Quiz id="q2" />

## The protected rule {#protected}

The protected column of Figure 1 carries a condition. A subclass in another package may use a protected instance member only on objects of its own type. In `Puppy` below, the first two calls compile and the third does not:

```java title="Puppy.java"
package com.example.pets;

import com.example.animals.Animal;

public class Puppy extends Animal {
    public Puppy(String name) {
        super(name);
    }

    public String compare(Puppy sibling, Animal stranger) {
        String mine = diet();                 // through this: compiles
        String theirs = sibling.diet();       // through a Puppy: compiles
        return stranger.diet();               // through an Animal: error
    }
}
```

javac rejects the last line with "diet() has protected access in Animal", the same message an unrelated class gets. The precise rule: outside the package of the class `C` that declares a protected instance field or method, the member may be used only inside the body of a subclass `S`, and only through `this`, `super`, or a reference whose type is `S` or a subclass of `S`. `Puppy` may call `diet()` on itself and on any `Puppy`. Through an `Animal` reference it may not, because that object could be a `Dog` or a plain `Animal`, which belong to other parts of the hierarchy.

<details><summary>javac's error for Puppy</summary>

```text output-of="zoo-puppy"
src/com/example/pets/Puppy.java:13: error: diet() has protected access in Animal
        return stranger.diet();               // through an Animal: error
                       ^
1 error
```

</details>

The reason for the rule is that protected members belong to the relationship between a class and its own subclasses. Without the condition, anyone could write a subclass of `Animal` only to call `diet()` on every animal in the program, and protected access would be almost as open as public access. `Vet` is not limited this way, because it gets its access from the package, which has no condition.

The rule explains a classic puzzle from the [Object chapter](/java-object-methods#copying). Every class is a subclass of `Object`, and `Object.clone()` is protected. In a class of your own, calling `book.clone()` on a variable `book` of type `Object` therefore fails with "clone() has protected access in Object": your class is a subclass of `Object`, but the call goes through an `Object` reference. A class that wants to be cloned implements `Cloneable` and overrides `clone()` as a public method, as the [Object chapter](/java-object-methods#copying) shows.

> [!DEEPER] Going deeper: constructors and static members
>
> **Protected constructors.** A subclass in another package may call a protected constructor of its superclass only through `super(...)` in its own constructor, or by creating an anonymous subclass with `new Base() { }`. A plain `new Base()` in that subclass fails with "Base() has protected access in Base", because the object created would be a `Base` and not part of the subclass's own type.
>
> **Protected static members.** The own-type condition applies only to instance members. Inside a subclass in another package, a protected static field or method can be used through any qualifier, including the superclass's name, as in `Counter.created`.
>
> **Within the package.** Every class in the declaring package may use a protected member through any reference, subclass or not, because protected includes package access.

<Quiz id="q3" />

## Nested classes {#nested}

A **nested class** is a class declared inside another class or inside a block. Nesting puts a helper next to the only code that uses it, gives it access to the outer class's private members, and lets the helper be private itself. Java has four kinds, and the terms matter in interviews, so Figure 3 sorts them.

![A tree. The root "nested class" splits into "static nested class", declared static as a member, and "inner class", every nested class that is not static. Inner class splits into three: member inner class, declared as a member without static, which always has an enclosing instance; local class, declared in a block; and anonymous class, declared and created in one expression. A note under local and anonymous classes says they have an enclosing instance only when declared in an instance method, constructor or instance initializer, and none in a static method such as main. A side note says nested interfaces, enums and records are always static, and since Java 16 they may also be local.](figures/nested-kinds.svg)

*Figure 3. The four kinds of nested class. Only the inner classes can have an enclosing instance.*

Two facts hold for all of them. First, private access covers the whole top-level class: a nested class may use every private member of the class around it, and the outer class may use the private members of its nested classes. Second, nested interfaces, [enums](/java-enums#enum-type) and records are implicitly static, because they cannot hold a reference to an outer object. Since Java 16 they may also be declared locally inside a method, and they are static there too; [local records](/java-records#local) are the common case.

> [!DEEPER] Going deeper: nestmates
>
> Before Java 11 the JVM's access checks ignored nesting: every nested class became an ordinary class file, and a private member was private to its class file. To let `Shelf` and `Shelf$Slot` use each other's private members, javac generated hidden package-private methods with names like `access$000` that forwarded the call. Since Java 11, a class file lists its nestmates (a `NestMembers` attribute in the outer class), and the JVM itself allows private access between them, so the forwarding methods are gone. `javap -v` on an outer class shows the attribute.

### Static nested and inner classes {#inner}

A **static nested class** is declared with `static` inside another class. It is an ordinary class whose name happens to include the outer class's name, such as `Shelf.Sign`, and it can be created without any `Shelf` object. It can use the outer class's static members directly, and its instance members only through a reference to some `Shelf`. Typical uses are helpers that belong with one class: a builder, the node of a linked list, or `Map.Entry` in the JDK.

An **inner class** (a member class without `static`) is different: each of its objects belongs to one object of the outer class, called its enclosing instance, and its code can use that object's fields directly. The class `Shelf` below holds a room name and an array of titles; its constructor and its own `describe()` method, which returns a line such as "Fiction shelf, 3 books", are in the full program.

```java id="shelf-key"
    static class Sign {                        // static nested class
        String describe() {
            return "Quiet, please";
        }
    }

    class Slot {                               // inner class
        private final int position;

        Slot(int position) { this.position = position; }

        String describe() {
            return titles[position] + " on the " + Shelf.this.describe();
        }
    }

    public static void main(String[] args) {
        Shelf fiction = new Shelf("Fiction", "Dune", "Emma", "Ulysses");
        Shelf.Slot slot = fiction.new Slot(1);
        Shelf.Sign sign = new Shelf.Sign();
        System.out.println(slot.describe());
        System.out.println(sign.describe());
    }
}
```

The program prints "Emma on the Fiction shelf, 3 books" and then "Quiet, please". Three pieces of syntax are new.

- **`fiction.new Slot(1)`** creates a `Slot` whose enclosing instance is `fiction`. Inside an instance method of `Shelf`, a plain `new Slot(1)` means `this.new Slot(1)`.
- **`titles[position]`** reads the `titles` field of the enclosing `Shelf`, even though it is private.
- **`Shelf.this`** is the enclosing instance itself. It is needed here because `Slot` has its own `describe()`: an unqualified `describe()` inside `Slot` calls `Slot.describe()` again, and the program dies with a StackOverflowError.

The static nested `Sign` needs no shelf at all: `new Shelf.Sign()` works from anywhere that can see it. The reverse is not true. Writing `new Shelf.Slot(1)` in the static `main` fails with "non-static variable this cannot be referenced from a static context", because there is no `Shelf` for the slot to belong to.

<details><summary>Full program</summary>

```java title="Shelf.java"
public class Shelf {
    private final String room;
    private final String[] titles;

    public Shelf(String room, String... titles) {
        this.room = room;
        this.titles = titles;
    }

    String describe() {
        return room + " shelf, " + titles.length + " books";
    }

    static class Sign {                        // static nested class
        String describe() {
            return "Quiet, please";
        }
    }

    class Slot {                               // inner class
        private final int position;

        Slot(int position) { this.position = position; }

        String describe() {
            return titles[position] + " on the " + Shelf.this.describe();
        }
    }

    public static void main(String[] args) {
        Shelf fiction = new Shelf("Fiction", "Dune", "Emma", "Ulysses");
        Shelf.Slot slot = fiction.new Slot(1);
        Shelf.Sign sign = new Shelf.Sign();
        System.out.println(slot.describe());
        System.out.println(sign.describe());
    }
}
```

```text output-of="Shelf"
Emma on the Fiction shelf, 3 books
Quiet, please
```

</details>

Until Java 16 an inner class could not declare static members other than constants. That restriction was lifted together with the arrival of records, so an inner class may now have, for example, a static counter of its instances.

**Which one to choose.** Make a nested class static unless its objects really need the outer object. A static nested class is simpler to create, can be used without an outer object, and carries no hidden reference, which matters for memory as the section on [the hidden outer reference](#hidden-reference) shows.

<Quiz id="q4" />

<Quiz id="q5" />

### Local and anonymous classes {#local-anonymous}

A **local class** is declared inside a block, usually a method body, and can be used only in that block, after its declaration. An **anonymous class** has no name at all: one expression declares the class and creates its only object. In the program below, a library desk computes late fines with three versions of a small interface.

```java title="FineDesk.java"
public class FineDesk {
    interface FinePolicy {                       // nested interface
        int fine(int daysLate);
    }

    public static void main(String[] args) {
        int perDay = 5;                          // effectively final

        class Flat implements FinePolicy {       // local class
            public int fine(int daysLate) {
                return daysLate * perDay;
            }
        }
        FinePolicy capped = new FinePolicy() {   // anonymous class
            public int fine(int daysLate) {
                return Math.min(daysLate * perDay, 20);
            }
        };
        FinePolicy doubled = days -> 2 * days * perDay;   // lambda
        FinePolicy[] policies = {new Flat(), capped, doubled};
        for (FinePolicy policy : policies) {
            System.out.println(policy.fine(2) + " " + policy.fine(6));
        }
    }
}
```

For 2 days late the three policies charge 10, 10 and 20 rupees, and for 6 days 30, 20 and 60: the flat fine is 5 rupees a day, the capped fine stops at 20, and the doubled one charges twice the flat rate.

<details><summary>Output</summary>

```text output-of="FineDesk"
10 30
10 20
20 60
```

</details>

`Flat` is an ordinary class with a name, so the method could create as many `Flat` objects as it likes, but no code outside `main` can mention it. The anonymous class after `new FinePolicy()` implements `FinePolicy` and is instantiated once, on the spot. An anonymous class extends exactly one class or implements exactly one interface. It cannot declare a constructor, because a constructor needs the class's name; arguments in `new Base(args) { ... }` go to the superclass constructor, and setup code goes in an instance initializer block. The last policy is a **lambda**, a shorter way to write the same thing, previewed here and taught in the [functional programming chapter](/introduction-to-functional-programming-in-java#anonymous-to-lambda).

`main` is static, so `Flat` and the anonymous class have no enclosing instance, even though both are inner classes by the definition of Figure 3. Declared inside an instance method, they would have one.

### Effectively final capture {#capture}

Both classes and the lambda read `perDay`, a local variable of `main`. Using a local variable of the enclosing method this way is called **capturing** it, and Java allows it only for variables that are final or **effectively final**: declared without `final`, but never assigned again after initialization. Before Java 8, a captured variable had to be declared `final` explicitly; Java 8 accepted effectively final variables, which made lambdas practical.

Adding a single line `perDay++;` after the declaration breaks all three captures. javac reports "local variables referenced from an inner class must be final or effectively final" for `Flat` and the anonymous class, and the same message with "a lambda expression" for the lambda.

<details><summary>javac's errors with perDay++ added</summary>

```text output-of="capture-error"
FineDesk.java:12: error: local variables referenced from an inner class must be final or effectively final
                return daysLate * perDay;
                                  ^
FineDesk.java:17: error: local variables referenced from an inner class must be final or effectively final
                return Math.min(daysLate * perDay, 20);
                                           ^
FineDesk.java:20: error: local variables referenced from a lambda expression must be final or effectively final
        FinePolicy doubled = days -> 2 * days * perDay;   // lambda
                                                ^
3 errors
```

</details>

The reason is that the captured object may outlive the method. `capped` could be returned from `main` or stored in a field, and then the local variable `perDay` no longer exists once the method returns. So javac does not let the object refer to the variable. It gives the anonymous class a hidden field and copies the value of `perDay` into it when the object is created, as the [next section](#hidden-reference) shows. If `perDay` could change afterwards, the method and the object would hold two different values under one name. Requiring effectively final variables makes the copy indistinguishable from the original.

Three consequences follow, and each is a common interview question.

- **The object behind a captured reference may change.** Capturing an array `int[] count = {0}` and running `count[0]++` inside an anonymous class compiles, because the variable `count` still refers to the same array. This works as a counter in single-threaded code; with threads it needs the tools of the [concurrency chapters](/introduction-to-multithreading-in-java#race), such as [atomic variables](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#atomics).
- **Fields are not captured.** An inner class in an instance method reaches the outer object's fields through its enclosing instance, so those fields may change freely.
- **A changing variable can be copied first.** Inside a loop whose counter changes, `int day = i;` gives each iteration a fresh effectively final variable that a class or lambda may capture.

<Quiz id="q6" />

### Anonymous classes and lambdas {#anonymous-vs-lambda}

Before Java 8, anonymous classes were the usual way to pass behaviour to a method: a comparison, a callback, a task. Lambdas now cover most of those uses, but the two are not interchangeable.

- **What they can implement.** A lambda implements only a functional interface, one with a single abstract method. An anonymous class can extend a class (abstract or not), implement an interface with several abstract methods, and declare fields and extra methods.
- **What `this` means.** Inside an anonymous class, `this` is the anonymous object. Inside a lambda, `this` is the enclosing object, exactly as in the code around the lambda.
- **Names.** A method of an anonymous class may declare a parameter with the same name as a local variable outside it, which then hides the outer variable. A lambda parameter may not: `daysLate -> ...` next to a local `daysLate` fails with "variable daysLate is already defined in method main(String[])".
- **What javac produces.** Every anonymous class becomes a separate class file, and each evaluation of the expression creates a new object. A lambda body becomes a private method of the enclosing class, and the JVM builds the object at run time; [lambdas under the hood](/lambdas-under-the-hood#bodies) shows how.

Choose a lambda when the interface is functional and the code is short. Choose an anonymous class when you need state, several methods, a superclass, or a `this` that refers to the object itself.

<Quiz id="q7" />

## The hidden outer reference {#hidden-reference}

An inner object can read its enclosing instance's fields because javac stores a reference to that instance in a hidden field of the inner object. The class-file disassembler `javap`, introduced in the [first chapter](/a-beginners-journey-into-java-writing-your-first-real-world-program#jdk-jvm) and used in depth in [lambdas under the hood](/lambdas-under-the-hood#javap), shows the hidden fields. Its option `-p` lists private members too.

```console id="javap-session"
$ javac -d out Shelf.java FineDesk.java
$ ls out
FineDesk$1.class
FineDesk$1Flat.class
FineDesk$FinePolicy.class
FineDesk.class
Shelf$Sign.class
Shelf$Slot.class
Shelf.class
$ javap -p -cp out 'Shelf$Slot' 'FineDesk$1'
Compiled from "Shelf.java"
class Shelf$Slot {
  private final int position;
  final Shelf this$0;
  Shelf$Slot(Shelf, int);
  java.lang.String describe();
}
Compiled from "FineDesk.java"
class FineDesk$1 implements FineDesk$FinePolicy {
  final int val$perDay;
  FineDesk$1();
  public int fine(int);
}
```

The file names follow a scheme. A member class `Slot` of `Shelf` becomes `Shelf$Slot`, an anonymous class gets a number (`FineDesk$1`), and a local class gets a number and its name (`FineDesk$1Flat`). The lambda produced no class file at all. Inside `Shelf$Slot`, javac added the field `this$0` of type `Shelf`, and the constructor takes the `Shelf` as an extra first parameter; `fiction.new Slot(1)` passes `fiction` there. `FineDesk$1`, created in the static `main`, has no `this$0`, but it has `val$perDay`, the copy of the captured local variable. javap prints its constructor as `FineDesk$1()` because javac records a source-level signature without the extra parameter. The real constructor, shown by `javap -v`, takes an `int`: creating the object passes the current value of `perDay`, and the constructor stores it in `val$perDay`.

![Left: a variable named cache points to a Slot object with two fields: position, holding 1, and the hidden field that javac adds. An arrow from the hidden field leads to a Shelf object with the fields room and titles, and titles points to an array of three strings. A dashed outline around the Shelf and its array is labelled "kept alive by the Slot". Top right: a Sign object with no outgoing arrow, labelled "no reference to any Shelf".](figures/hidden-reference.svg)

*Figure 4. A reachable Slot keeps its Shelf reachable through the hidden field. A Sign object holds no reference to any Shelf.*

This hidden field is the source of a classic memory leak. The garbage collector, introduced in the [Java for C programmers chapter](/basics-of-java-for-c-programmers#gc), frees an object only when nothing reachable refers to it; the [JVM chapter](/inside-the-jvm-memory-class-loading-and-gc#roots) treats reachability from GC roots in depth. As long as a `Slot` is reachable, its `Shelf` is reachable too, together with everything the shelf refers to. Programs leak this way when they hand an inner object to something long-lived: an event listener registered with a window that stays open, a task kept in a queue, or an entry in a static cache. The outer object may be large, and the code that drops its last visible reference to it has no idea that a small inner object still holds it.

The cures follow from Figure 4. Make the nested class static and pass it the few values it needs, or unregister the listener when the outer object is finished. The same hidden reference also makes serialization of an inner object write out its enclosing object as well, which is rarely intended.

> [!DEEPER] Going deeper: when javac leaves the hidden field out
>
> Since Java 18, javac omits the `this$0` field from an inner class that never uses its enclosing instance. A member inner class whose methods touch no outer field or method, or an anonymous class in an instance method that uses nothing from the outer object, has no such field in its class file, so it cannot cause this leak. Its constructor still takes the outer object as a parameter, and the language rule is unchanged: creating it still needs an enclosing instance. A class that does use the outer object, such as `Slot`, keeps the field, and so does a serializable inner class, because removing the field would change its serialized form.

## Modules: a boundary above packages {#modules}

Access levels stop at the package. A public class in a library's internal package is as visible as the library's real API, because `public` means every class in every package. Large libraries, and the JDK itself, had internal packages that users came to depend on, so they could never be changed. Java 9 added the **Java Platform Module System** to close that gap.

A **module** is a named set of packages with a descriptor, `module-info.java`, in the root of its source folder. The descriptor states the module's name, the modules it **requires**, and the packages it **exports**. Public types in exported packages are usable by modules that require this one. Public types in every other package are inaccessible from outside the module, at compile time and at run time, and also to reflection unless the package is explicitly opened. This is called **strong encapsulation**.

In the example below, module `zoo` has two packages: `com.example.zoo.api`, which it exports, and `com.example.zoo.internal`, which holds a public class `Schedule` that it keeps for itself. Module `app` requires `zoo` and calls a public method of the class `Visitors` in the exported package, which in turn calls `Schedule`.

```console id="modules-session"
$ cat src/zoo/module-info.java
module zoo {
    exports com.example.zoo.api;
}
$ cat src/app/module-info.java
module app {
    requires zoo;
}
$ javac -d out --module-source-path src -m zoo,app
$ java -p out -m app/com.example.app.Main
The zoo opens at 9
```

`--module-source-path src` tells javac that each folder under `src` is one module, and `-m zoo,app` compiles both. To run, `-p out` (the module path) replaces the class path, and `-m app/com.example.app.Main` names the module and its main class. When a class in `app` imports `com.example.zoo.internal.Schedule` directly, javac refuses with "package com.example.zoo.internal is not visible", adding that the package "is declared in module zoo, which does not export it". The class `Schedule` is public, but its package is not exported.

<details><summary>The class that reaches into the internal package, and javac's error</summary>

```java title="Snoop.java"
package com.example.app;

import com.example.zoo.internal.Schedule;

public class Snoop {
    public static void main(String[] args) {
        System.out.println(Schedule.openingHour());
    }
}
```

```console id="snoop-session"
$ javac -d out/app -p out src/app/module-info.java src/app/com/example/app/*.java
src/app/com/example/app/Snoop.java:3: error: package com.example.zoo.internal is not visible
import com.example.zoo.internal.Schedule;
                      ^
  (package com.example.zoo.internal is declared in module zoo, which does not export it)
1 error
```

</details>

The JDK is split into modules the same way: `java.base` holds `java.lang`, `java.util` and the other core packages and is required by every module automatically, while `java.desktop`, `java.sql` and others are separate. The JDK's internal packages, such as `jdk.internal.misc` and `sun.nio.ch`, are not exported. Up to Java 16, an option could still let class-path code reach the internals that existed in Java 8 by reflection; Java 17 removed that option, so today only a command-line flag such as `--add-exports` or `--add-opens` opens an internal package, on purpose. An ordinary program on the class path lives in the **unnamed module**, which reads every module but still sees only exported packages.

Most applications still run from the class path, as every other program in this chapter does. Modules matter most for library authors, who can finally hide their internals, and for building small runtime images that contain only the modules a program needs.

> [!DEEPER] Going deeper: the rest of module-info
>
> A descriptor can say more than `requires` and `exports`. `requires transitive zoo` passes the dependency on: any module that requires this one can use `zoo`'s exported packages too. `exports com.example.zoo.api to app` exports a package to named modules only. `opens com.example.zoo.model` allows deep reflection on a package at run time (frameworks that read private fields need this) without exporting it at compile time. `uses` and `provides ... with` connect a module to service implementations found at run time, the mechanism behind the [ServiceLoader](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#serviceloader) of the plugin chapter.

<Quiz id="q8" />

## Exercise: access levels for a loan desk {#exercise}

The package `library.loans` holds a class `LoanDesk`. Choose an access level for each of the following and give a reason.

1. The field that holds the current loans.
2. `checkOut(...)`, called by the application's `main` in package `library.app`.
3. `fineFor(...)`, a calculation that the class `Reports` in the same package also needs.
4. `onOverdue(...)`, a method that does nothing in `LoanDesk` and that branch libraries override in their own subclasses in other packages.
5. A class `Entry` that pairs a book with a member, used only inside `LoanDesk`.

> [!SOLUTION] Show solution
>
> 1. **private.** Other classes should go through methods such as `checkOut`, so that `LoanDesk` keeps its rules, for example a limit on loans per member, in one place.
> 2. **public.** It is called from another package, and it is the operation the class exists to offer. The class `LoanDesk` itself must be public too.
> 3. **package-private.** `Reports` is in the same package, and nothing outside the package needs the calculation, so it stays out of the public face of the package.
> 4. **protected.** Subclasses in other packages must override it, which needs at least protected access; nothing else should call it. It is now part of the class's contract with every future subclass, so its parameters must be chosen with care.
> 5. **private static nested class.** Only `LoanDesk` uses it, so private; an `Entry` does not need a `LoanDesk` object of its own, so static, which also avoids the hidden outer reference.
