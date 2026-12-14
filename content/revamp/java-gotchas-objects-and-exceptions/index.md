---
title: "Java Gotchas II: Puzzlers on Classes, Initialization, Inheritance and Exceptions (Practice)"
slug: "java-gotchas-objects-and-exceptions"
date: "2026-12-14"
updated: "2026-12-14"
description: "Eighteen predict-the-output and does-it-compile puzzles on initialization order, constructors, overloading and overriding, hiding, equals and hashCode, access control and exceptions, each answered with the rule behind it."
tags: [java, gotchas, puzzles, practice, interview, initialization-order, overloading, overriding, exceptions]
series: "Java"
series_order: 18
teaches: [overloading-vs-overriding, constructor-and-initialization-order, exception-flow-in-finally, class-initialization-failures, objects-and-exceptions-puzzles]
mentions: [object-initialization-order, class-initialization-timing, static-initializer-blocks, default-field-values, this-keyword-and-shadowing, constructor-chaining, flexible-constructor-bodies, overridable-calls-in-constructors, method-overloading-resolution, dynamic-method-dispatch, covariant-return-types, upcasting-downcasting, static-method-hiding, field-hiding, static-fields-and-methods, final-variables-methods-classes, equals-hashcode-contract, access-modifier-matrix, inner-classes, try-catch-finally, finally-overriding-return-or-throw, try-with-resources, suppressed-exceptions, helpful-null-pointer-messages, checked-vs-unchecked]
prerequisites: [introduction-to-classes-objects-in-java, introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes, java-object-methods, packages-nested-classes-and-access-control-in-java, java-exception-handling]
merged_from: []
---

This chapter is the second predict-the-output checkpoint of the course. [Java Gotchas I](/java-gotchas) tested expressions, types, strings and boxing. The problems here test what the chapters on classes, inheritance, the Object class, packages and exceptions taught: the order in which classes and objects are initialized, how constructors chain, which overload the compiler picks and which override the JVM runs, hiding, `equals` and `hashCode`, access control, nested classes, and the paths an exception takes through `finally` and try-with-resources.

Every problem is a complete program for Java 25. Some print something, and some are rejected by the compiler on purpose. Read the program, write down exactly what it prints or which line `javac` refuses, and only then open the solution. Each solution states the rule behind the answer and links the chapter that teaches it, so a wrong prediction tells you what to reread. The longer programs sit behind a "Show the program" link; open it before you predict.

**Prerequisites:** [Classes and Objects](/introduction-to-classes-objects-in-java), [Inheritance and Polymorphism](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes), [The Object Class](/java-object-methods), [Packages, Access Control and Nested Classes](/packages-nested-classes-and-access-control-in-java) and [Exceptions](/java-exception-handling).

## Initialization and constructors {#initialization}

A single `new` expression runs code from many places: the static initializers of each class in the chain the first time the class is used, and then the field initializers, instance blocks and constructor bodies of every class from the top of the chain down. The first problems ask in which order, and what a constructor may do before its superclass is ready.

**Problem 1.** What does this program print?

```java title="InitOrder.java"
class LibraryItem {
    static { System.out.println("LibraryItem static block"); }
    { System.out.println("LibraryItem instance block"); }
    LibraryItem() { System.out.println("LibraryItem()"); }
}

class Book extends LibraryItem {
    static { System.out.println("Book static block"); }
    private int copies = count("Book field");
    { System.out.println("Book instance block"); }
    Book() { System.out.println("Book() with " + copies + " copy"); }

    static int count(String where) { System.out.println(where); return 1; }
}

public class InitOrder {
    public static void main(String[] args) {
        System.out.println("main starts");
        new Book();
        System.out.println("second book");
        new Book();
    }
}
```

> [!SOLUTION] Show solution
>
> 1. The JVM initializes `InitOrder` to run its `main`, and `main` prints `main starts`. `Book` and `LibraryItem` are still uninitialized: a class is initialized at its first active use, such as the first `new`, the first call of a static method or the first use of a static field that is not a constant. Starting the program or loading a class file is not enough.
> 2. The first `new Book()` is that use. A class's superclass is initialized before the class itself, so the static block of `LibraryItem` runs, then the static block of `Book`. Each runs once for the whole program.
> 3. Now the object is built. The `Book()` constructor starts with an implicit `super()`. The `LibraryItem()` constructor in turn calls `Object()`, then runs the instance initializers of `LibraryItem` (its instance block), then its own body.
> 4. Control returns to `Book()`. Its field initializers and instance blocks run in the order they appear in the source, so the initializer of `copies` prints `Book field` before the instance block prints. Only then does the body run, and by that time `copies` already holds `1`.
> 5. The second `new Book()` repeats step 3 and step 4. The static blocks do not run again.
>
> <details><summary>Output</summary>
>
> ```text id="initorder-out" output-of="InitOrder"
> main starts
> LibraryItem static block
> Book static block
> LibraryItem instance block
> LibraryItem()
> Book field
> Book instance block
> Book() with 1 copy
> second book
> LibraryItem instance block
> LibraryItem()
> Book field
> Book instance block
> Book() with 1 copy
> ```
>
> </details>
>
> Home chapter: [static initializers and class initialization](/introduction-to-classes-objects-in-java#class-init) and [the order of object initialization](/introduction-to-classes-objects-in-java#init-order).

Figure 1 draws the rule from Problem 1 for any two-level chain. A longer chain repeats the middle steps once per class, from `Object` downwards.

![Two groups of boxes joined by downward arrows. Once per class, at its first active use: the LibraryItem static initializers, then the Book static initializers. Every time new Book() runs: Book() starts and calls super(); the LibraryItem field initializers and instance blocks run in text order; the rest of the LibraryItem() body runs; the Book field initializers and instance blocks run in text order; the rest of the Book() body runs.](figures/init-order.svg)

*Figure 1. Static initialization happens once per class, superclass first. Object initialization runs from the top of the chain down, and within each class the field initializers and instance blocks run before the rest of the constructor body.*

**Problem 2.** The superclass constructor below calls a method that the subclass overrides. What are the four lines of output?

```java title="EarlyCall.java"
class LibraryItem {
    LibraryItem() {
        System.out.println("LibraryItem()");
        describe();
    }

    void describe() { System.out.println("an item"); }
}

class Book extends LibraryItem {
    private String title = "Dune";
    private int copies = 3;
    private final String format = "paperback";

    Book() { System.out.println("Book(): " + title); }

    @Override
    void describe() {
        System.out.println(title + ", " + copies + " copies, " + format);
    }
}

public class EarlyCall {
    public static void main(String[] args) {
        new Book().describe();
    }
}
```

> [!SOLUTION] Show solution
>
> 1. `new Book()` enters `Book()`, which calls `super()` first. `LibraryItem()` prints `LibraryItem()` and calls `describe()`.
> 2. `describe()` is an instance method, so the call is dispatched on the class of the object. The object is a `Book` from the moment it is allocated, even while the superclass constructor runs, so `Book.describe()` runs.
> 3. The field initializers of `Book` have not run yet; they run only after `super()` returns (Figure 1). The fields still hold their default values, so `title` is `null` and `copies` is `0`.
> 4. `format` prints `paperback` all the same. A `final` field initialized with a compile-time constant is a constant variable, and the compiler replaces every use of it with the value, so `describe()` never reads the field. Remove `final` and the line becomes `null, 0 copies, null`.
> 5. After `super()` returns, the initializers run, the body prints `Book(): Dune`, and the explicit call in `main` sees every field set.
>
> <details><summary>Output, and the output without final</summary>
>
> ```text id="earlycall-out" output-of="EarlyCall"
> LibraryItem()
> null, 0 copies, paperback
> Book(): Dune
> Dune, 3 copies, paperback
> ```
>
> ```text id="earlycallmutable-out"
> LibraryItem()
> null, 0 copies, null
> Book(): Dune
> Dune, 3 copies, paperback
> ```
>
> </details>
>
> The rule for your own classes: a constructor should call only methods that cannot be overridden, that is `private`, `static` or `final` ones. A subclass method that runs this early sees a half-built object, and with a method call on `title` it would throw a `NullPointerException`.
>
> Home chapter: [overridable methods called from a constructor](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#constructor-calls).

**Problem 3.** The constructor takes a name and a loan count. What does `main` print?

<details><summary>Show the program</summary>

```java title="Member.java"
public class Member {
    private String name;
    private int loans;

    public Member(String name, int loans) {
        name = name;
        this.loans = loans;
    }

    public String describe() {
        return name + " has " + loans + " loans";
    }

    public static void main(String[] args) {
        Member asha = new Member("Asha", 2);
        System.out.println(asha.describe());
    }
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. Inside the constructor the parameter `name` shadows the field `name`, so the simple name `name` means the parameter on both sides of `name = name`. The statement assigns the parameter to itself.
> 2. The field is never assigned and keeps its default value `null`. The count is assigned through `this.loans` and is correct.
> 3. The program prints `null has 2 loans`. `javac` accepts the self-assignment without a warning; most IDEs flag it.
>
> <details><summary>Output</summary>
>
> ```text id="member-out" output-of="Member"
> null has 2 loans
> ```
>
> </details>
>
> The fix is `this.name = name;`, where `this.name` names the field of the current object.
>
> Home chapter: [this and shadowing](/introduction-to-classes-objects-in-java#this).

**Problem 4.** `LibraryItem` has a single constructor, which takes a title. Does `Dvd` compile?

<details><summary>Show the program</summary>

```java title="Dvd.java"
class LibraryItem {
    private final String title;

    LibraryItem(String title) {
        this.title = title;
    }
}

public class Dvd extends LibraryItem {
    private final int minutes;

    Dvd(int minutes) {
        this.minutes = minutes;
    }

    public static void main(String[] args) {
        System.out.println(new Dvd(120).minutes);
    }
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. A constructor that does not begin with `this(...)` or `super(...)` gets an implicit `super()`, a call to the superclass constructor with no arguments.
> 2. `LibraryItem` has no such constructor. The compiler generates a default constructor only for a class that declares none, and `LibraryItem` declares one.
> 3. So `javac` rejects the program. The error points at the `Dvd` constructor, although the missing piece is in `LibraryItem`:
>
> <details><summary>The compiler's message</summary>
>
> ```console id="dvd-out"
> $ javac Dvd.java
> Dvd.java:12: error: constructor LibraryItem in class LibraryItem cannot be applied to given types;
>     Dvd(int minutes) {
>                      ^
>   required: String
>   found:    no arguments
>   reason: actual and formal argument lists differ in length
> 1 error
> ```
>
> </details>
>
> 4. The fix is to pass a title up with `super(title)`, or to give `LibraryItem` a no-argument constructor if an item without a title makes sense.
>
> Home chapter: [constructors along the chain](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#constructors).

**Problem 5.** Each constructor delegates to the other. Does the program compile, and if it does, what happens when it runs?

<details><summary>Show the program</summary>

```java title="LoopingLoan.java"
public class LoopingLoan {
    private String member;

    LoopingLoan() {
        this("guest");
        System.out.println("no-arg constructor");
    }

    LoopingLoan(String member) {
        this();
        this.member = member;
    }

    public static void main(String[] args) {
        new LoopingLoan();
    }
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. The two `this(...)` calls form a cycle: each constructor can only finish after the other one has.
> 2. The compiler follows the `this(...)` calls between the constructors of a class and refuses any cycle, so the program never runs and no `StackOverflowError` can happen:
>
> <details><summary>The compiler's message</summary>
>
> ```console id="loopingloan-out"
> $ javac LoopingLoan.java
> LoopingLoan.java:10: error: recursive constructor invocation
>         this();
>         ^
> 1 error
> ```
>
> </details>
>
> 3. A recursive ordinary method compiles and overflows the stack at run time. Constructors get the stricter check because every chain of `this(...)` calls must end in a constructor that calls `super(...)`.
> 4. A cycle cannot be broken with a condition either. A `this(...)` call placed inside an `if` does not compile, because an explicit constructor call must be a statement of the constructor body itself. The way out is one constructor that does the work, with the others delegating to it.
>
> Home chapter: [overloaded constructors and this(...)](/introduction-to-classes-objects-in-java#chaining).

**Problem 6.** Before Java 25, the first statement of a constructor body had to be the `this(...)` or `super(...)` call whenever there was one. Does this program compile under Java 25, and what does it print?

<details><summary>Show the program</summary>

```java title="EarlyCheck.java"
class LibraryItem {
    LibraryItem(String title) {
        System.out.println("LibraryItem(" + title + ")");
    }
}

class Dvd extends LibraryItem {
    Dvd(String title, int minutes) {
        if (minutes <= 0) {
            throw new IllegalArgumentException("minutes = " + minutes);
        }
        System.out.println("checked " + minutes);
        super(title);
    }
}

public class EarlyCheck {
    public static void main(String[] args) {
        new Dvd("Dune", 155);
        try {
            new Dvd("Blank", 0);
        } catch (IllegalArgumentException e) {
            System.out.println("refused: " + e.getMessage());
        }
    }
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. It compiles. Java 25 made flexible constructor bodies final (JEP 513): statements may come before an explicit `super(...)` or `this(...)` call, as long as they do not use the object under construction. They may check and compute with the arguments, call static methods and print; they may not read fields, call instance methods or pass `this` anywhere. They may also assign the class's own fields that have no initializer.
> 2. The first `Dvd` passes the check, prints `checked 155`, and then the superclass constructor prints `LibraryItem(Dune)`.
> 3. The second `Dvd` is refused before any superclass code runs, which is what the feature is for: no half-built object exists when the argument is bad.
>
> <details><summary>Output</summary>
>
> ```text id="earlycheck-out" output-of="earlycheck-25"
> checked 155
> LibraryItem(Dune)
> refused: minutes = 0
> ```
>
> </details>
>
> 4. Some rules did not change. A constructor still contains at most one explicit constructor call, so `super(...)` followed by `this(...)` is an error; a constructor that delegates with `this(...)` reaches `super(...)` through the constructor it calls. The call cannot sit inside an `if` or a loop, and reading `this.minutes` before `super(...)` is still a compile error.
>
> Home chapter: [constructors along the chain](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#constructors).

<Quiz id="q1" />

<Quiz id="q2" />

## Overloading and overriding {#overloading}

Two separate decisions are made for a call such as `target.method(argument)`. The compiler chooses the method signature, using only the static types of the target and the arguments. When the program runs, the JVM chooses which body to execute for that signature, using the class of the object the target refers to. Most puzzles about polymorphism mix the two decisions.

**Problem 7.** `ColorPrinter` overrides one method of `Printer` and adds an overload. What are the five lines of output?

```java title="Dispatch.java"
class Printer {
    void print(Object item) { System.out.println("Printer: Object"); }
    void print(String text) { System.out.println("Printer: String"); }
}

class ColorPrinter extends Printer {
    @Override
    void print(Object item) { System.out.println("ColorPrinter: Object"); }
    void print(Integer copies) { System.out.println("ColorPrinter: Integer"); }
}

public class Dispatch {
    public static void main(String[] args) {
        Printer printer = new ColorPrinter();
        Object memo = "memo";
        printer.print("memo");
        printer.print(memo);
        printer.print(42);
        printer.print(null);
        ((ColorPrinter) printer).print(42);
    }
}
```

> [!SOLUTION] Show solution
>
> 1. `printer.print("memo")`. The static type of `printer` is `Printer`, so the compiler looks only at `print(Object)` and `print(String)`. Both accept a `String`, and `print(String)` is the more specific, so the signature is `print(String)`. `ColorPrinter` does not override it, and the inherited body prints `Printer: String`.
> 2. `printer.print(memo)`. The static type of `memo` is `Object`, although it refers to a string. Only `print(Object)` accepts an `Object`. At run time the object is a `ColorPrinter`, which overrides that method: `ColorPrinter: Object`.
> 3. `printer.print(42)`. Neither method of `Printer` accepts an `int` without boxing. With boxing, `42` becomes an `Integer` and `print(Object)` fits. `print(Integer)` exists only in `ColorPrinter`, so it is invisible through a `Printer` reference. The JVM then runs the override: `ColorPrinter: Object`.
> 4. `printer.print(null)`. `null` fits both methods, and `String` is more specific than `Object`: `Printer: String`.
> 5. `((ColorPrinter) printer).print(42)`. Through a `ColorPrinter` reference the candidates include `print(Integer)`, which is more specific than `print(Object)` after boxing: `ColorPrinter: Integer`.
>
> <details><summary>Output</summary>
>
> ```text id="dispatch-out" output-of="Dispatch"
> Printer: String
> ColorPrinter: Object
> ColorPrinter: Object
> Printer: String
> ColorPrinter: Integer
> ```
>
> </details>
>
> "Overloads bind early and overrides bind late" is a common summary, and it is misleading. Every call of a non-private instance method, except one written as `super.method(...)`, is dispatched at run time; what the compiler fixes is only the signature. A method that only `ColorPrinter` declares, called through `printer`, does not compile at all (`cannot find symbol`), because the compiler searches the static type.
>
> Home chapter: [decided at compile time](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#binding) and [dynamic dispatch](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#dispatch).

Figure 2 follows the third call of Problem 7 through both decisions.

![At the top, the call printer.print(42), with static type Printer and object ColorPrinter. The first box, compile time: javac looks only at the methods of Printer, print(Object) and print(String); in Phase 1 nothing fits without boxing; in Phase 2 the argument is boxed to Integer and print(Object) fits; the class file records print(Object). An arrow leads to the second box, run time: the JVM looks up print(Object) in the class of the object, ColorPrinter, which overrides it, and runs that body. print(Integer) is never a candidate.](figures/compile-run.svg)

*Figure 2. The compiler chooses the signature from the static type; the JVM chooses the body from the object's class.*

**Problem 8.** Four overloads of `take` compete for six calls. Which one does each call choose?

```java title="Phases.java"
public class Phases {
    static void take(long n)    { System.out.println("long"); }
    static void take(Integer n) { System.out.println("Integer"); }
    static void take(Object n)  { System.out.println("Object"); }
    static void take(int... n)  { System.out.println("int..."); }

    public static void main(String[] args) {
        Integer boxed = 5;
        take(5);
        take('A');
        take(boxed);
        take(5.0);
        take();
        take(5, 6);
    }
}
```

> [!SOLUTION] Show solution
>
> The compiler searches in three phases and stops at the first phase that finds any applicable method; within that phase it takes the most specific one.
>
> - Phase 1 allows only exact matches and widening (`int` to `long`, `Integer` to `Object`), with no boxing, unboxing or varargs.
> - Phase 2 adds boxing and unboxing.
> - Phase 3 adds varargs.
>
> 1. `take(5)`. In Phase 1, `int` widens to `long`, so the answer is `long`. `take(Integer)` looks closer, but it needs boxing and is never considered, because Phase 1 already found a method.
> 2. `take('A')`. A `char` also widens to `long`: `long`.
> 3. `take(boxed)`. In Phase 1, `Integer` matches `take(Integer)` exactly and `take(Object)` by widening; `Integer` is more specific: `Integer`. Reaching `take(long)` would need unboxing.
> 4. `take(5.0)`. A `double` does not widen to `long`, so Phase 1 finds nothing. Phase 2 boxes it to `Double`, which only `take(Object)` accepts: `Object`.
> 5. `take()` and `take(5, 6)`. Only the varargs method accepts zero or two arguments: `int...` twice.
>
> <details><summary>Output</summary>
>
> ```text id="phases-out" output-of="Phases"
> long
> long
> Integer
> Object
> int...
> int...
> ```
>
> </details>
>
> In short, widening beats boxing, and any fixed-arity method beats varargs. This is why overloads `m(String...)` and `m(String, String)` are not ambiguous for a call with two strings: the fixed-arity one wins in Phase 1.
>
> Home chapter: [how the compiler chooses an overload](/introduction-to-classes-objects-in-java#resolution).

**Problem 9.** `Loan` has two constructors that differ only in `int` versus `Integer`. Which constructor runs for each call, and does the call with `null` compile?

<details><summary>Show the program</summary>

```java title="NullLoan.java"
class Loan {
    private final int days;

    Loan(String member, Integer days) {
        System.out.println("(String, Integer)");
        this.days = days;
    }

    Loan(String member, int days) {
        System.out.println("(String, int)");
        this.days = days;
    }
}

public class NullLoan {
    public static void main(String[] args) {
        new Loan("Asha", 14);
        new Loan("Ravi", Integer.valueOf(7));
        try {
            new Loan("Mira", null);
        } catch (RuntimeException e) {
            System.out.println(e.getClass().getSimpleName());
        }
    }
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. `new Loan("Asha", 14)` matches `(String, int)` exactly in Phase 1.
> 2. `new Loan("Ravi", Integer.valueOf(7))` matches `(String, Integer)` exactly in Phase 1.
> 3. `null` cannot be converted to `int` in any phase, so `(String, int)` is not applicable at all. Only `(String, Integer)` remains, and with one candidate there is nothing ambiguous: the call compiles.
> 4. That constructor prints its line and then assigns `days` to an `int` field, which unboxes `null` and throws a `NullPointerException`.
>
> <details><summary>Output</summary>
>
> ```text id="nullloan-out" output-of="NullLoan"
> (String, int)
> (String, Integer)
> (String, Integer)
> NullPointerException
> ```
>
> </details>
>
> A call is ambiguous only when two or more methods are applicable in the same phase and neither is more specific than the other. A quiz question below has such a case.
>
> Home chapter: [how the compiler chooses an overload](/introduction-to-classes-objects-in-java#resolution).

**Problem 10.** `BookShelf` overrides `take()` with a narrower return type. Does the program compile, and what does it print?

<details><summary>Show the program</summary>

```java title="Covariant.java"
class Item { public String toString() { return "an item"; } }
class Book extends Item { public String toString() { return "a book"; } }
class Dvd extends Item { public String toString() { return "a dvd"; } }

class Shelf {
    Item take() { return new Item(); }
}

class BookShelf extends Shelf {
    @Override
    Book take() { return new Book(); }
}

public class Covariant {
    public static void main(String[] args) {
        Shelf shelf = new BookShelf();
        Item item = shelf.take();
        Book book = new BookShelf().take();
        System.out.println(item + ", " + book);
        try {
            Dvd dvd = (Dvd) item;
            System.out.println(dvd);
        } catch (ClassCastException e) {
            System.out.println(e.getMessage());
        }
    }
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. It compiles. An overriding method may return a subtype of the overridden method's return type; this is a covariant return type.
> 2. `shelf.take()` has the static type `Shelf`, so its result is typed `Item`, but the call is dispatched to `BookShelf.take()` and the object is a `Book`: `a book`.
> 3. `new BookShelf().take()` has the static type `BookShelf`, whose `take()` returns `Book`, so the assignment to `Book` needs no cast. This is the benefit of the covariant return.
> 4. The cast `(Dvd) item` compiles, because an `Item` variable could refer to a `Dvd`. At run time it refers to a `Book`, so the cast throws a `ClassCastException` whose message names both classes.
>
> <details><summary>Output</summary>
>
> ```text id="covariant-out" output-of="Covariant"
> a book, a book
> class Book cannot be cast to class Dvd (Book and Dvd are in unnamed module of loader 'app')
> ```
>
> </details>
>
> Test before a downcast. Since Java 16, `if (item instanceof Dvd dvd)` tests and casts in one step.
>
> Home chapter: [overriding a method](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#overriding) and [upcasting, downcasting and instanceof](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#casting).

<Quiz id="q3" />

## Static members and hiding {#hiding}

Static methods and fields belong to a class, and fields of any kind are never dispatched. A subclass that declares a static method or a field with the same name as an inherited one hides it, and the compiler picks a hidden member from the static type, just as it picks an overload.

**Problem 11.** Both classes declare a field `name` and a static method `kind()`. What are the five lines of output?

```java title="Hiding.java"
class Shelf {
    final String name = "shelf";
    static String kind() { return "Shelf.kind"; }
    String label() { return "Shelf.label " + name; }
}

class TopShelf extends Shelf {
    final String name = "top shelf";
    static String kind() { return "TopShelf.kind"; }
    @Override
    String label() { return "TopShelf.label " + name; }
}

public class Hiding {
    public static void main(String[] args) {
        Shelf shelf = new TopShelf();
        System.out.println(shelf.name);
        System.out.println(shelf.kind());
        System.out.println(shelf.label());
        System.out.println(((TopShelf) shelf).name);
        Shelf nothing = null;
        System.out.println(nothing.kind());
    }
}
```

> [!SOLUTION] Show solution
>
> 1. `shelf.name`. A `TopShelf` object contains two fields called `name`, one declared in each class. Field access is resolved from the static type, `Shelf`: `shelf`. Declaring the fields `final` changes nothing here, since `final` forbids reassignment and does not prevent hiding.
> 2. `shelf.kind()`. A static method is bound by the compiler to the class of the static type, and the object is never consulted: `Shelf.kind`. Writing `Shelf.kind()` calls the same method and makes that visible.
> 3. `shelf.label()`. An instance method, overridden, so the JVM runs `TopShelf.label()`, which reads the `name` declared in `TopShelf`: `TopShelf.label top shelf`.
> 4. After the cast, the static type is `TopShelf`, so its field is chosen: `top shelf`.
> 5. `nothing.kind()` does not throw. The compiler turns it into a call of `Shelf.kind()`; the reference is evaluated and then ignored, so its being `null` does not matter: `Shelf.kind`.
>
> <details><summary>Output</summary>
>
> ```text id="hiding-out" output-of="Hiding"
> shelf
> Shelf.kind
> TopShelf.label top shelf
> top shelf
> Shelf.kind
> ```
>
> </details>
>
> Only instance methods are dispatched on the object. Keep fields `private` and reach them through methods, and call static methods through the class name; then hiding cannot surprise you.
>
> Home chapter: [decided at compile time: overloads, static methods and fields](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#binding).

<Quiz id="q4" />

<Quiz id="q5" />

## equals and hashCode {#equals}

Collections compare elements with `equals(Object)`, and hash-based collections also use `hashCode()`. Both are inherited from `Object`, where they compare identity, so a class that wants value equality must override both, with exactly the right signatures.

**Problem 12.** Two `Book` objects have the same catalog number. What are the four lines of output?

```java title="LostBook.java"
import java.util.HashSet;
import java.util.List;
import java.util.Set;

class Book {
    private final int catalogNo;

    Book(int catalogNo) { this.catalogNo = catalogNo; }

    public boolean equals(Book other) {
        return other != null && catalogNo == other.catalogNo;
    }
}

public class LostBook {
    public static void main(String[] args) {
        Book first = new Book(101);
        Book second = new Book(101);
        Object sameBook = second;
        System.out.println(first.equals(second));
        System.out.println(first.equals(sameBook));
        System.out.println(List.of(first).contains(second));
        Set<Book> shelf = new HashSet<>(List.of(first, second));
        System.out.println(shelf.size());
    }
}
```

> [!SOLUTION] Show solution
>
> 1. `equals(Book)` has a different parameter type from `Object.equals(Object)`, so it overloads `equals` instead of overriding it. A `Book` now has two `equals` methods.
> 2. `first.equals(second)`. The argument's static type is `Book`, both methods apply, and `equals(Book)` is the more specific: `true`.
> 3. `first.equals(sameBook)`. The argument's static type is `Object`, so only the inherited `equals(Object)` applies, and it compares identity: `false`.
> 4. `contains` is written against `Object` and calls `equals(Object)`, which again compares identity: `false`.
> 5. `HashSet` uses `hashCode()` and `equals(Object)`, both inherited from `Object` and both based on identity, so the two books are two elements: `2`.
>
> <details><summary>Output</summary>
>
> ```text id="lostbook-out" output-of="LostBook"
> true
> false
> false
> 2
> ```
>
> </details>
>
> 6. With `@Override` on the method, `javac` would have caught the mistake: it reports that the method does not override or implement a method from a supertype. The correct version overrides `equals(Object)` and also overrides `hashCode()`, because equal objects must have equal hash codes. With only `equals` fixed, `contains` finds the book, but the set still almost always keeps both copies, since their identity hash codes differ and the set never compares them with `equals`.
>
> <details><summary>The corrected Book and its output</summary>
>
> ```java title="FixedBook.java"
> import java.util.HashSet;
> import java.util.List;
> import java.util.Set;
>
> class Book {
>     private final int catalogNo;
>
>     Book(int catalogNo) { this.catalogNo = catalogNo; }
>
>     @Override
>     public boolean equals(Object other) {
>         return other instanceof Book book && catalogNo == book.catalogNo;
>     }
>
>     @Override
>     public int hashCode() {
>         return Integer.hashCode(catalogNo);
>     }
> }
>
> public class FixedBook {
>     public static void main(String[] args) {
>         Book first = new Book(101);
>         Book second = new Book(101);
>         Object sameBook = second;
>         System.out.println(first.equals(second));
>         System.out.println(first.equals(sameBook));
>         System.out.println(List.of(first).contains(second));
>         Set<Book> shelf = new HashSet<>(List.of(first, second));
>         System.out.println(shelf.size());
>     }
> }
> ```
>
> ```text id="fixedbook-out" output-of="FixedBook"
> true
> true
> true
> 1
> ```
>
> </details>
>
> Home chapter: [a book the set cannot find](/java-object-methods#lost-book), [writing equals step by step](/java-object-methods#writing-equals) and [the hashCode contract](/java-object-methods#hashcode-contract).

<Quiz id="q6" />

## Access control and nested classes {#access}

The compiler checks access class by class and package by package. Two rules surprise people most: what `protected` allows from another package, and the enclosing object that an inner class needs.

**Problem 13.** `LibraryItem` lives in package `library`, and its subclass `Dvd` in package `branch`. Which of the three `println` lines in `Dvd` compile?

<details><summary>Show the two files</summary>

```java id="protected-library" title="library/LibraryItem.java"
package library;

public class LibraryItem {
    protected String shelf = "A1";
}
```

```java id="protected-branch" title="branch/Dvd.java"
package branch;

import library.LibraryItem;

public class Dvd extends LibraryItem {
    void compare(Dvd other, LibraryItem item) {
        System.out.println(shelf);
        System.out.println(other.shelf);
        System.out.println(item.shelf);
    }
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. `shelf` means `this.shelf`, read through a `Dvd`. It compiles.
> 2. `other.shelf` is read through a reference of type `Dvd`. It compiles.
> 3. `item.shelf` is read through a reference of type `LibraryItem`, and it does not compile. Outside the package `library`, a subclass may use a protected instance member only through references of its own type or of its subclasses. `item` might refer to a `Book` or another kind of item, and the rule gives `Dvd` access only to the protected state of `Dvd` objects.
>
> <details><summary>The compiler's message</summary>
>
> ```console id="protected-out"
> $ javac -d out library/LibraryItem.java branch/Dvd.java
> branch/Dvd.java:9: error: shelf has protected access in LibraryItem
>         System.out.println(item.shelf);
>                                ^
> 1 error
> ```
>
> </details>
>
> 4. Inside the package `library`, every class may use `shelf` through any reference, because protected access includes package access. A class in another package that is not a subclass cannot use it at all.
>
> Home chapter: [the protected rule](/packages-nested-classes-and-access-control-in-java#protected).

**Problem 14.** `Entry` is an inner class and `Index` a static nested class. Does `Catalog` compile?

<details><summary>Show the program</summary>

```java title="Catalog.java"
public class Catalog {
    private String owner = "main branch";

    class Entry {
        void show() { System.out.println("entry of " + owner); }
    }

    static class Index {
        void show() { System.out.println("index"); }
    }

    public static void main(String[] args) {
        Catalog catalog = new Catalog();
        Catalog.Entry entry = catalog.new Entry();
        entry.show();
        Catalog.Entry orphan = new Catalog.Entry();
        new Catalog.Index().show();
    }
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. Every instance of an inner class holds a reference to an instance of its enclosing class; that is how `show()` can read `owner`. `catalog.new Entry()` supplies that instance explicitly and compiles.
> 2. `new Catalog.Entry()` inside the static method `main` has no enclosing instance to use, because a static method has no `this`. `javac` rejects it, and its message talks about `this`:
>
> <details><summary>The compiler's message</summary>
>
> ```console id="catalog-out"
> $ javac Catalog.java
> Catalog.java:16: error: non-static variable this cannot be referenced from a static context
>         Catalog.Entry orphan = new Catalog.Entry();
>                                ^
> 1 error
> ```
>
> </details>
>
> 3. `Index` is a static nested class, needs no `Catalog` object, and `new Catalog.Index()` is fine anywhere. Make a nested class `static` unless it really uses the outer object; an inner-class object that uses its outer object, as `Entry` does through `owner`, also keeps that outer object reachable for as long as the inner object is reachable.
> 4. Had `Entry` been declared `private`, `Catalog` itself could still use it freely, but code in any other top-level class could not even name it; `javac` would report that `Catalog.Entry` has private access in `Catalog`.
>
> Home chapter: [static nested and inner classes](/packages-nested-classes-and-access-control-in-java#inner).

<Quiz id="q7" />

## Exceptions {#exceptions}

An exception can be caught, replaced, discarded or attached to another exception. The last problems follow exceptions through `finally`, try-with-resources, a broad `catch` and a static initializer.

**Problem 15.** What are the three lines of output?

```java title="FinallyWins.java"
public class FinallyWins {
    static int copies() {
        int copies = 1;
        try { return copies; }
        finally { copies = 2; }
    }

    static int swallow() {
        try { throw new IllegalStateException("lost"); }
        finally { return 3; }
    }

    static void replace() {
        try { throw new IllegalStateException("from try"); }
        finally { throw new RuntimeException("from finally"); }
    }

    public static void main(String[] args) {
        System.out.println(copies());
        System.out.println(swallow());
        try {
            replace();
        } catch (RuntimeException e) {
            System.out.println(e.getMessage() + ", suppressed " + e.getSuppressed().length);
        }
    }
}
```

> [!SOLUTION] Show solution
>
> 1. `copies()`. `return copies` evaluates the expression and saves the result, `1`, before `finally` runs. The assignment in `finally` changes the local variable, which nobody reads afterwards, so the method returns `1`. Had `copies` referred to a mutable object, changes to that object in `finally` would be visible, because only the reference is saved.
> 2. `swallow()`. The `try` block throws, `finally` runs, and its `return 3` replaces the pending exception. The exception disappears without a trace. `javac` accepts this; its optional lint check `-Xlint:finally` warns that the `finally` clause cannot complete normally.
> 3. `replace()`. The exception thrown by `finally` replaces the one from `try`, which is lost. The caller sees `from finally`, and `getSuppressed()` returns an empty array: the runtime records suppressed exceptions only in try-with-resources, or when code calls `addSuppressed` itself.
>
> <details><summary>Output</summary>
>
> ```text id="finallywins-out" output-of="FinallyWins"
> 1
> 3
> from finally, suppressed 0
> ```
>
> </details>
>
> Keep `finally` for cleanup, and do not return or throw from it.
>
> Home chapter: [when finally changes the outcome](/java-exception-handling#finally-traps).

**Problem 16.** Both resources fail when they are closed, and the body fails too. What does the program print?

<details><summary>Show the program</summary>

```java title="Suppressed.java"
public class Suppressed {
    static class Gate implements AutoCloseable {
        private final String name;

        Gate(String name) {
            this.name = name;
            System.out.println("open " + name);
        }

        @Override
        public void close() {
            System.out.println("close " + name);
            throw new IllegalStateException("close " + name + " failed");
        }
    }

    public static void main(String[] args) {
        try (Gate first = new Gate("A"); Gate second = new Gate("B")) {
            throw new RuntimeException("body failed");
        } catch (RuntimeException e) {
            System.out.println("caught " + e.getMessage());
            for (Throwable s : e.getSuppressed()) {
                System.out.println("suppressed " + s.getMessage());
            }
        }
    }
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. Resources are opened in the order they are declared, A then B, and closed in the reverse order, B then A.
> 2. The resources are closed as soon as the body ends, before the `catch` clause of the same statement runs. So both `close` lines come before `caught`.
> 3. The body's exception is the primary one and reaches the `catch`. Each exception thrown by a `close` is attached to it with `addSuppressed`, in the order the closes happened.
>
> <details><summary>Output</summary>
>
> ```text id="suppressed-out" output-of="Suppressed"
> open A
> open B
> close B
> close A
> caught body failed
> suppressed close B failed
> suppressed close A failed
> ```
>
> </details>
>
> Compare the third method of Problem 15, where `finally` threw and the first exception was lost. Try-with-resources keeps every failure; Figure 3 puts the four cases side by side.
>
> Home chapter: [try-with-resources](/java-exception-handling#try-with-resources).

![Four cards. First: try returns x and finally assigns to x; the caller gets the value saved when return ran, and the assignment is too late. Second: try throws and finally returns; the exception is discarded without a trace and the caller gets finally's value. Third: try throws and finally throws; finally's exception replaces the first, which is lost, and nothing is suppressed. Fourth, try-with-resources where the body and close both throw: the body's exception reaches the caller, and each close failure is attached to it and comes back from getSuppressed().](figures/finally-flow.svg)

*Figure 3. A `return` or `throw` in `finally` overrides whatever the `try` block did. Try-with-resources keeps the body's exception and attaches close failures to it.*

**Problem 17.** `titleLength` is called twice inside a `try` that catches `Exception`. What does the program print?

<details><summary>Show the program</summary>

```java title="BroadCatch.java"
public class BroadCatch {
    static int titleLength(String title) {
        return title.length();
    }

    public static void main(String[] args) {
        try {
            System.out.println(titleLength("Dune"));
            System.out.println(titleLength(null));
        } catch (Exception e) {
            System.out.println("caught " + e);
        }
    }
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. The first call prints `4`.
> 2. The second call throws a `NullPointerException` inside `titleLength`. It is a `RuntimeException`, and every `RuntimeException` is an `Exception`, so the broad `catch` takes it.
> 3. Printing the exception shows its class and its message. Since Java 15 the JVM gives each `NullPointerException` that it throws itself a helpful message, naming the operation that failed and the expression that was `null`. The parameter appears as `<parameter1>` because the JVM takes variable names from the class file's local-variable table, which `javac` writes only when it compiles with `-g`.
>
> <details><summary>Output, and the output when compiled with -g</summary>
>
> ```text id="broadcatch-out" output-of="BroadCatch"
> 4
> caught java.lang.NullPointerException: Cannot invoke "String.length()" because "<parameter1>" is null
> ```
>
> ```console id="broadcatch-g-out"
> $ javac -g BroadCatch.java
> $ java BroadCatch
> 4
> caught java.lang.NullPointerException: Cannot invoke "String.length()" because "title" is null
> ```
>
> </details>
>
> 4. The trap is the broad `catch`. It handles a programming error, which should be fixed, exactly like an expected failure. Catch the specific exceptions you can do something about and let bugs surface. An empty `catch` block is worse still, because the program carries on as if nothing had happened.
> 5. The compiler's rule concerns only checked exceptions: a method must catch or declare them, or `javac` reports an unreported exception. Unchecked exceptions such as `NullPointerException` need neither. `catch (Exception e)` catches both kinds; only `catch (Throwable t)` would also catch an `Error`.
>
> Home chapter: [checked and unchecked exceptions](/java-exception-handling#checked), [reading a stack trace](/java-exception-handling#stack-traces) and [guidelines for using exceptions](/java-exception-handling#guidelines).

**Problem 18.** The class's own `main` tries to catch the error that its static block throws. What appears on the terminal?

```java title="LoanRules.java"
public class LoanRules {
    static {
        System.out.println("LoanRules static block");
        if (true) {
            throw new IllegalStateException("rules file missing");
        }
    }

    public static void main(String[] args) {
        try {
            System.out.println("main starts");
            new LoanRules();
        } catch (ExceptionInInitializerError e) {
            System.out.println("caught " + e.getCause().getMessage());
        }
    }
}
```

> [!SOLUTION] Show solution
>
> 1. Calling a static method is an active use of its class, so the JVM must initialize `LoanRules` before it can call `main`. The static block runs first, prints its line and throws.
> 2. The JVM wraps the exception in an `ExceptionInInitializerError`. `main` never starts, so its `try` and `catch` cannot help, and neither `main starts` nor `caught` is printed. The launcher reports the uncaught error with its cause:
>
> <details><summary>The terminal</summary>
>
> ```console id="loanrules-out"
> $ javac LoanRules.java
> $ java LoanRules
> LoanRules static block
> Exception in thread "main" java.lang.ExceptionInInitializerError
> Caused by: java.lang.IllegalStateException: rules file missing
> 	at LoanRules.<clinit>(LoanRules.java:5)
> ```
>
> </details>
>
> 3. The `if (true)` is there for the compiler. A static initializer must be able to complete normally, and a bare `throw` as its last statement is rejected with "initializer must be able to complete normally". The condition hides the throw from that check.
> 4. To catch the error, the failing initializer must belong to another class. The first use of that class then throws a catchable `ExceptionInInitializerError` with the original exception as its cause. The class is left in an erroneous state and is never initialized again, so every later use throws `NoClassDefFoundError`:
>
> <details><summary>The catchable form and its output</summary>
>
> ```java title="RulesTwice.java"
> class LoanRules {
>     static final int MAX_LOANS = Integer.parseInt("five");
> }
>
> public class RulesTwice {
>     public static void main(String[] args) {
>         for (int attempt = 1; attempt <= 2; attempt++) {
>             try {
>                 System.out.println(LoanRules.MAX_LOANS);
>             } catch (ExceptionInInitializerError e) {
>                 System.out.println(attempt + ": " + e + ", cause " + e.getCause());
>             } catch (NoClassDefFoundError e) {
>                 System.out.println(attempt + ": " + e);
>             }
>         }
>     }
> }
> ```
>
> ```text id="rulestwice-out" output-of="RulesTwice"
> 1: java.lang.ExceptionInInitializerError, cause java.lang.NumberFormatException: For input string: "five"
> 2: java.lang.NoClassDefFoundError: Could not initialize class LoanRules
> ```
>
> </details>
>
> `MAX_LOANS` is `static final`, but its initializer calls a method, so it is not a compile-time constant and reading it is an active use of `LoanRules`. A field initialized with a literal would have been copied into `RulesTwice` by the compiler, and `LoanRules` would never have been initialized at all.
>
> Home chapter: [exceptions during class initialization](/java-exception-handling#static-init).

Figure 4 shows the states a class passes through, and why the second attempt in the catchable form gets a different error.

![A class starts not initialized. Its first active use moves it to initializing, where the static initializers run. If they complete, the class is initialized. If they throw, the class becomes erroneous: the triggering use gets ExceptionInInitializerError with the cause, and every later use gets NoClassDefFoundError, "Could not initialize class".](figures/class-init-states.svg)

*Figure 4. A class is initialized at most once. If its static initializers fail, it stays erroneous for the rest of the program.*

> [!DEEPER] Going deeper
>
> A common way to avoid failing static initializers is to load the resource lazily: a static field that starts as `null`, and a static method that loads the rules when it finds `null`. That check is not thread-safe. Two threads can both see `null` and both load the rules, and without synchronization one of them may even see a partly built object. The class-initialization rules from Figure 4 give a safe lazy form for free, the holder idiom: put the field in a private static nested class, and read it through a static method of the outer class. The nested class is initialized at the first call, the JVM runs its initializer exactly once and makes other threads wait for it, and a failure there surfaces as the errors of Problem 18 at the call site, where it can be handled. Threads and the memory model come in [Introduction to Multithreading](/introduction-to-multithreading-in-java), whose [section on volatile](/introduction-to-multithreading-in-java#volatile) returns to lazy initialization and the holder idiom.

<Quiz id="q8" />

The puzzles in this chapter all come from the object-oriented core of the language. The next chapter, [Why Java Turned Functional](/introduction-to-functional-programming-in-java), starts the functional part of the course, and after the chapters on streams, records and concurrency, [a second set of modern puzzles](/modern-java-gotchas) tests lambdas, streams, records and concurrency in the same format.
