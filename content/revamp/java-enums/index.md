---
title: "Enums: Type-Safe Constants with Fields, Methods and EnumMap"
slug: "java-enums"
date: "2026-12-14"
updated: "2026-12-14"
description: "A Java enum is a class with a fixed set of instances. This chapter shows why enums replace int constants, what the compiler generates for them, how constants carry fields and their own methods, how switch, EnumSet and EnumMap work with them, and why a one-constant enum is the safest singleton."
tags: [java, enums, enumset, enummap, switch, singleton, oop]
series: "Java"
series_order: 10
teaches: [enum-types, enum-fields-constructors-methods, constant-specific-class-bodies, enum-switch, enumset-and-enummap, enum-values-valueof-ordinal, enum-singleton]
mentions: [enum-declaration, final-constants, if-switch-switch-expressions, switch-expressions-and-yield, exhaustiveness-checking, sealed-vs-enum, anonymous-classes, abstract-classes, interface-constants, varargs-methods, identity-vs-equality, java-serialization-basics, reflective-instantiation, hashmap-internals-and-treeification]
prerequisites: [introduction-to-classes-objects-in-java, java-control-flow-and-methods, java-interfaces-and-abstract-classes]
merged_from: []
---

A library program needs names for small, fixed sets of choices: the genres a book can belong to, the states a loan passes through, the floors where the shelves stand. C gives such names to integers, and Java code written before Java 5 did the same with `static final int` constants. Java 5 added enums, which make each set of choices a type of its own. The compiler then rejects a value from the wrong set, every constant knows its own name, and a constant can carry data and behaviour like any other object.

This chapter starts from the problems of integer constants and shows what an enum really is: a class with a fixed set of instances. It then covers the methods every enum gets, fields and constructors, switching over enums, the two collections built for enums, constants with their own method bodies, enums that implement interfaces, and the enum singleton. The examples use the library programs of the earlier chapters, with genres and loan statuses.

**Prerequisites:** [Classes and objects](/introduction-to-classes-objects-in-java) for constructors, `static` and `final`; [switch expressions](/java-control-flow-and-methods#switch-expressions) for arrow labels; [interfaces](/java-interfaces-and-abstract-classes) for `implements`.

## Constants as plain ints {#int-constants}

Before enums, the usual way to name a fixed set of values was a group of `static final int` fields, one per value. The program below names three genres this way, and two loan statuses as well. The method `genreName` turns a genre number into text with a switch expression.

```java title="IntGenres.java"
public class IntGenres {
    static final int FICTION = 0;      // genres as plain int constants
    static final int SCIENCE = 1;
    static final int HISTORY = 2;

    static final int ON_LOAN = 1;      // loan statuses, also plain ints
    static final int OVERDUE = 2;

    static String genreName(int genre) {
        return switch (genre) {
            case FICTION -> "fiction";
            case SCIENCE -> "science";
            case HISTORY -> "history";
            default -> "unknown genre " + genre;
        };
    }

    public static void main(String[] args) {
        System.out.println(genreName(SCIENCE));
        System.out.println(genreName(OVERDUE));   // a status, accepted as a genre
        System.out.println(genreName(42));        // any int is accepted
        System.out.println("stored as " + HISTORY);
    }
}
```

It prints `science`, `history`, `unknown genre 42` and `stored as 2`, one line per call. Each line exposes a weakness of the pattern.

- The parameter of `genreName` has type `int`, so the compiler accepts every `int`. Passing the loan status `OVERDUE` compiles, and because `OVERDUE` happens to be 2, the program calls an overdue loan a history book.
- Nothing stops a caller from passing a number that names no genre, such as 42. The method must check at run time and decide what to do with it.
- The value carries no name. Printing `HISTORY` prints 2, so logs and debuggers show numbers that a reader has to translate by hand.
- Nothing groups the constants. The compiler does not know that `FICTION`, `SCIENCE` and `HISTORY` belong together or that the list is complete, so it cannot warn when a switch forgets one.
- A `static final int` initialized with a constant expression is a compile-time constant, and javac copies its value into every class that uses it, as the [classes chapter](/introduction-to-classes-objects-in-java#class-init) explained. If the genres are renumbered, classes compiled against the old numbers keep the old numbers until they are recompiled.

[C enumerations](/if-you-are-bored-with-if-then-else-just-switch#enums) share these weaknesses, because a C enum only gives names to `int` values and any integer fits in an enum variable.

A Java enum removes all five. The declaration `enum Genre { FICTION, SCIENCE, HISTORY }` creates a new type, `Genre`, whose only values are those three constants, plus `null` as for every reference type. A method declared as `genreName(Genre genre)` cannot receive a loan status: passing `LoanStatus.ON_LOAN` to it fails with "incompatible types: LoanStatus cannot be converted to Genre". No code can make a `Genre` that is not one of the three, printing a constant prints its name, and a switch expression over a `Genre` is checked for completeness. Client code refers to the constant objects themselves, so adding a constant later does not change what the existing ones mean.

## An enum is a class {#enum-type}

An enum declaration is a special kind of class declaration. For `enum Genre { FICTION, SCIENCE, HISTORY }` the compiler produces a class named `Genre` with these properties:

- It extends `java.lang.Enum<Genre>`, which supplies `name()`, `ordinal()`, `toString()`, `equals`, `hashCode` and `compareTo`. A class has only [one superclass](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#extends), so an enum cannot extend any other class.
- Each constant is a `public static final` field of type `Genre`. When the class is initialized, each field is set to a new `Genre` object. These three objects are the only `Genre` objects that will ever exist.
- Its constructor is private. Code outside the enum cannot call it, and even code inside cannot write `new Genre()`: javac reports "enum classes may not be instantiated".
- It is implicitly `final`, so no class can extend it. Writing `class SpecialGenre extends Genre` gives "cannot inherit from final Genre" and "enum classes are not extensible". (Constants with their own bodies, later in this chapter, are the one exception, and the compiler creates those subclasses itself.)
- The compiler adds two static methods, `values()` and `valueOf(String)`.

![The class Genre holds three static final fields named FICTION, SCIENCE and HISTORY. Each field points to its own object on the heap. The objects hold name "FICTION" with ordinal 0, name "SCIENCE" with ordinal 1, and name "HISTORY" with ordinal 2. A local variable science, set by Genre.valueOf("SCIENCE"), points to the same SCIENCE object as the static field, so science == Genre.SCIENCE is true.](figures/enum-objects.svg)

*Figure 1. Each enum constant is one object, created when the class is initialized. Every reference to SCIENCE points at that one object.*

Because each constant is a single object, comparing enum values with `==` is safe and is the usual style. Two references to `Genre.SCIENCE` always point at the same object, however they were obtained: from the field, from `valueOf("SCIENCE")`, from the array that `values()` returns, or from a collection. The [identity versus equality](/java-object-methods#identity) distinction disappears, because `Enum.equals` is declared `final` and compares identity as well. `==` even has two small advantages. It cannot throw a NullPointerException when the left side is `null`, and comparing a `Genre` with a `LoanStatus` by `==` is a compile error ("incomparable types: Genre and LoanStatus"), where `equals` would quietly return false.

> [!DEEPER] Going deeper
> Running `javap -p` on the compiled `Genre` shows what javac generated: `final class Genre`, a superclass of `java.lang.Enum<Genre>`, three `public static final Genre` fields, a `private static final Genre[] $VALUES` array that holds the constants in order, the public static methods `values()` and `valueOf(java.lang.String)`, a private constructor, and a static initializer. The source declares a constructor with no parameters, but the real constructor also receives each constant's name and ordinal, which it passes on to the `Enum` constructor. The constants are created in that static initializer, which the JVM runs exactly once, on first use of the class, and with a lock that makes the creation safe when several threads touch `Genre` at the same moment. An enum declared inside another class is implicitly `static`, so it never holds a reference to an outer object; [nested classes](/packages-nested-classes-and-access-control-in-java#nested) come in the next chapter.

<Quiz id="q1" />

## The methods every enum gets {#built-ins}

The program below calls the methods that every enum has, on a `Genre` with three constants.

```java title="GenreBasics.java"
import java.util.Arrays;

enum Genre { FICTION, SCIENCE, HISTORY }

public class GenreBasics {
    public static void main(String[] args) {
        Genre[] all = Genre.values();
        System.out.println(Arrays.toString(all));
        for (Genre g : all) {
            System.out.println(g.ordinal() + " " + g.name());
        }
        Genre science = Genre.valueOf("SCIENCE");
        System.out.println(science == Genre.SCIENCE);
        System.out.println(science.compareTo(Genre.HISTORY));
        System.out.println(Genre.values() == Genre.values());
        try {
            Genre.valueOf("Science");
        } catch (IllegalArgumentException e) {
            System.out.println("IllegalArgumentException: " + e.getMessage());
        }
    }
}
```

```text output-of="GenreBasics"
[FICTION, SCIENCE, HISTORY]
0 FICTION
1 SCIENCE
2 HISTORY
true
-1
false
IllegalArgumentException: No enum constant Genre.Science
```

`values()` returns an array of all constants in declaration order. The array is a new copy on every call, which is why `Genre.values() == Genre.values()` prints false. A caller may change its copy without affecting anyone else, at the cost of one allocation per call, so code that loops over the constants very often keeps one copy in a static field. Both `values()` and `valueOf(String)` are written by the compiler into each enum and do not exist in the `Enum` class. Code that has only a `Class` object for some enum uses `getEnumConstants()` and the two-argument `Enum.valueOf(Class, String)` instead.

`ordinal()` is the position of a constant in the declaration, counting from 0. `name()` returns the identifier exactly as it is written in the source. `toString()` returns the name too unless the enum overrides it, while `name()` is `final` and always returns the identifier. Use `name()` when you need the identifier itself, to store it or to look the constant up again, and `toString()` for text meant for people.

`valueOf(String)` is the inverse of `name()`. It returns the constant whose name equals the argument exactly, including case. For any other string it throws IllegalArgumentException with the message shown, and for `null` it throws NullPointerException with the message "Name is null". Text typed by a user therefore needs a `try`/`catch` around `valueOf`. Normalizing the case first with `toUpperCase(Locale.ROOT)` lets "science" match SCIENCE, but a name that matches no constant still throws. A common bug is to override `toString()` to return friendly text such as "Science" and then pass that text back to `valueOf`, which compares names only.

`Enum` implements `Comparable`, and `compareTo` orders constants by ordinal. The specification promises only the sign of the result; the JDK returns the difference of the ordinals, so `SCIENCE.compareTo(HISTORY)` gives $1 - 2 = -1$, and the negative result means that SCIENCE comes first. Sorting a list of genres therefore puts them in declaration order; an alphabetical order needs a [comparator](/collections-in-java#comparing) on `name()`.

**Do not store ordinals.** An ordinal looks like a compact code to save in a file or a database column, but it depends on the order of the declaration, which programmers change freely. Suppose HISTORY is saved as 2 and someone later adds POETRY after FICTION. Now FICTION is 0, POETRY is 1 and SCIENCE is 2, so every saved history book is read back as a science book, and nothing reports an error. The Javadoc of `ordinal()` says that most programmers will have no use for the method; it exists for data structures such as `EnumSet` and `EnumMap`, which live in memory and are built with the current order. Store `name()` instead, or give the enum a field holding a stable code of your choice, as the next section shows.

<Quiz id="q2" />

<Quiz id="q3" />

## Fields, constructors and methods {#fields-methods}

An enum is a class, so its constants can carry data. In the library each genre has its own loan period and its own fine for every day a book is late. The data goes in parentheses after each constant, and Java passes it to the enum's constructor when it creates that constant.

```java id="genre-key"
enum Genre {
    FICTION(14, 2),                 // loan days, fine in rupees per late day
    SCIENCE(21, 1),
    REFERENCE(7, 10);

    private final int loanDays;
    private final int finePerDay;

    Genre(int loanDays, int finePerDay) {     // implicitly private
        this.loanDays = loanDays;
        this.finePerDay = finePerDay;
    }

    int fine(int daysKept) {
        int daysLate = Math.max(0, daysKept - loanDays);
        return daysLate * finePerDay;
    }

    String shelf() {
        return switch (this) {
            case FICTION -> "ground floor";
            case SCIENCE -> "first floor";
            case REFERENCE -> "reading room";
        };
    }
}
```

Four rules apply to an enum with members.

- The constants come first. When anything follows them, a semicolon must end the list of constants.
- The constructor is implicitly private. Writing `public` before it gives "modifier public not allowed here", and writing `private` is allowed but changes nothing. The constructor runs once per constant, in declaration order, while the class is initialized, so all three objects exist before any other code can use `Genre`.
- Fields should be `final`. A constant is shared by the whole program, so a mutable field in an enum is global mutable state.
- Methods are ordinary instance methods. In `Genre.FICTION.fine(20)` the method runs with `this` equal to FICTION and reads FICTION's fields.

For a book kept 20 days, fiction allows 14 days, so the book is $20 - 14 = 6$ days late and the fine is $6 \times 2 = 12$ rupees. Science allows 21 days, so the same 20 days cost nothing. A reference book is $20 - 7 = 13$ days late and owes $13 \times 10 = 130$ rupees. The full program prints these three fines next to each genre's shelf.

<details><summary>Full program</summary>

```java title="GenreFees.java"
enum Genre {
    FICTION(14, 2),                 // loan days, fine in rupees per late day
    SCIENCE(21, 1),
    REFERENCE(7, 10);

    private final int loanDays;
    private final int finePerDay;

    Genre(int loanDays, int finePerDay) {     // implicitly private
        this.loanDays = loanDays;
        this.finePerDay = finePerDay;
    }

    int fine(int daysKept) {
        int daysLate = Math.max(0, daysKept - loanDays);
        return daysLate * finePerDay;
    }

    String shelf() {
        return switch (this) {
            case FICTION -> "ground floor";
            case SCIENCE -> "first floor";
            case REFERENCE -> "reading room";
        };
    }
}

public class GenreFees {
    public static void main(String[] args) {
        int daysKept = 20;
        System.out.println("Each book kept for " + daysKept + " days:");
        for (Genre g : Genre.values()) {
            System.out.println(g + " (" + g.shelf() + "): fine "
                    + g.fine(daysKept) + " rupees");
        }
    }
}
```

```text output-of="GenreFees"
Each book kept for 20 days:
FICTION (ground floor): fine 12 rupees
SCIENCE (first floor): fine 0 rupees
REFERENCE (reading room): fine 130 rupees
```

</details>

A field also solves the storage problem of the previous section. Give each constant a code that you choose once and never change, save that code, and look the constant up by its code when reading the data back.

> [!DEEPER] Going deeper
> A lookup from a code back to a constant is usually a static map filled from `values()`. It cannot be filled by the constructor, because the constants are created before any static field that follows them has been initialized: when the constructor runs, the map field is still `null`. javac therefore refuses a constructor that touches a static field of its own enum, with "illegal reference to static field from initializer" (compile-time constants are the exception). Fill the map in a `static` block placed after the constants, or loop over `values()` inside the lookup method. A related rule: the arguments of a constant cannot name a constant declared after it, so `REQUESTED(ON_LOAN)` written before `ON_LOAN` gives "illegal forward reference".

## Switching over an enum {#enum-switch}

The `shelf` method above switches on `this` with the arrow labels and the switch expression of the [control-flow chapter](/java-control-flow-and-methods#switch-expressions). Three details are specific to enums.

The case labels name the constants without the type, as in `case FICTION`, because the selector already tells the compiler that the value is a `Genre`. Java 21 also accepts the qualified form `case Genre.FICTION`, which most code does not need. The classic form with colons works the same way, with `case FICTION:` and a `break` at the end of each group.

A switch expression over an enum is exhaustive when it has an arm for every constant, so `shelf` needs no `default`. Leaving one out is a compile error: without the REFERENCE arm, javac reports "the switch expression does not cover all possible input values". This is the main reason to write enum switch expressions without a `default`. When someone adds a constant to `Genre`, every such switch in the program stops compiling until it handles the new genre, whereas a `default` arm would hide all those places.

A switch statement is not checked this way. An enum switch statement, classic or arrow, may leave constants out, and when the selector matches no label, nothing happens. In both forms the selector must not be `null`: switching on a null `Genre` throws NullPointerException. A `case null` label, added in Java 21, is part of [pattern matching for switch](/switch-and-pattern-matching#case-null); a switch statement that uses it, or any pattern label, must cover every constant just like a switch expression.

> [!DEEPER] Going deeper
> Exhaustiveness is checked when the switch is compiled, but an enum can change later and be compiled on its own. Suppose a class `Shelf`, with one switch statement and one switch expression over `Genre`, was compiled when `Genre` had only FICTION and SCIENCE. Then POETRY is added and only `Genre.java` is recompiled. The old `Shelf` still runs. Its switch statement matches no label for POETRY and does nothing. The switch expression must produce a value, so javac had inserted a hidden default arm that throws, and the program stops with `java.lang.MatchException`. The same safety net is why a `default` is unnecessary in an exhaustive switch expression: the hidden one covers the case that the compiler could not see.

<Quiz id="q4" />

## EnumSet and EnumMap {#enumset-enummap}

Programs often need a set of constants (the genres on open shelves) or a value per constant (the number of returns per genre). Any `Set` or `Map` would do, but `java.util` has two classes made for enum elements and keys, `EnumSet` and `EnumMap`. The names in angle brackets, as in `EnumSet<Genre>`, say what the collection holds; they are type arguments, covered with [generics](/generics-in-java). A map stores one value per key: `put(key, value)` stores or replaces the value, and `getOrDefault(key, 0)` returns the stored value, or 0 when the key has none yet. The loop below therefore adds one to the count of each returned genre.

```java title="EnumCollections.java"
import java.util.EnumMap;
import java.util.EnumSet;

enum Genre { FICTION, POETRY, SCIENCE, HISTORY, REFERENCE }

public class EnumCollections {
    public static void main(String[] args) {
        EnumSet<Genre> openShelves = EnumSet.range(Genre.POETRY, Genre.HISTORY);
        EnumSet<Genre> closedShelves = EnumSet.complementOf(openShelves);
        EnumSet<Genre> picked = EnumSet.of(Genre.HISTORY, Genre.FICTION);
        System.out.println(openShelves);
        System.out.println(closedShelves);
        System.out.println(picked);

        Genre[] returned = { Genre.SCIENCE, Genre.FICTION, Genre.SCIENCE,
                             Genre.HISTORY, Genre.SCIENCE, Genre.FICTION };
        EnumMap<Genre, Integer> counts = new EnumMap<>(Genre.class);
        for (Genre g : returned) {
            counts.put(g, counts.getOrDefault(g, 0) + 1);
        }
        System.out.println(counts);
    }
}
```

```text output-of="EnumCollections"
[POETRY, SCIENCE, HISTORY]
[FICTION, REFERENCE]
[FICTION, HISTORY]
{FICTION=2, SCIENCE=3, HISTORY=1}
```

`EnumSet` has no public constructor. Its static factories build the set: `of(...)` takes the elements, `noneOf(Genre.class)` makes an empty set, `allOf(Genre.class)` a full one, `range(from, to)` takes every constant from `from` to `to`, both ends included, and `complementOf(s)` takes every constant missing from `s`. Whatever order the elements arrive in, an `EnumSet` iterates in declaration order. That is why `picked`, built from HISTORY and then FICTION, prints FICTION first.

Inside, an `EnumSet` is a bit vector: bit $i$ is 1 exactly when the constant with ordinal $i$ is in the set. For this five-constant `Genre`, `openShelves` holds POETRY, SCIENCE and HISTORY, which are bits 1, 2 and 3, so the whole set is the number $2 + 4 + 8 = 14$. Adding an element sets one bit, testing for one reads one bit, and `complementOf` flips the five bits, giving $31 - 14 = 17$, which is FICTION (1) plus REFERENCE (16). Set operations on two `EnumSet`s are single bitwise operations on whole words. This is the C style of combining [flags with `|`](/if-you-are-bored-with-if-then-else-just-switch#enum-values), with the types checked by the compiler and with readable output.

![A table with one row per Genre constant, FICTION to REFERENCE, with their ordinals 0 to 4 and the value of the bit each one owns. The open column shows the set openShelves: it has bits 1, 2 and 3 set, which, written with bit 0 on the right, is binary 01110, the number 14. The closed column shows its complement, which has bits 0 and 4 set, binary 10001, the number 17. The counts column is an EnumMap from Genre to Integer, an array of five slots indexed by ordinal. Slot 0 (FICTION) holds 2, slot 1 (POETRY) is empty, slot 2 (SCIENCE) holds 3, slot 3 (HISTORY) holds 1, slot 4 (REFERENCE) is empty.](figures/enumset-bits.svg)

*Figure 2. An EnumSet is one bit per constant; an EnumMap is one array slot per constant. The ordinal picks the bit or the slot.*

An `EnumMap` keeps its values in an array with one slot per constant, indexed by ordinal, so `get` and `put` index the array directly without computing any hash code. Its constructor takes the key class, `Genre.class`, because the map needs the number of constants to size the array even while it is empty. Iteration follows declaration order, which is why the counts print FICTION, SCIENCE, HISTORY. Null keys are refused with a NullPointerException; null values are allowed.

Compared with a `HashMap<Genre, Integer>`, an `EnumMap` is smaller, faster and predictable. A `HashMap` computes each key's hash code and searches a bucket, as [the collections chapter](/collections-in-java#hashmap-internals) explains, and `Enum.hashCode` is the identity hash code of the constant object, which can differ from one run of the program to the next, so the iteration order of a `HashMap` with enum keys is unspecified. Neither enum collection is synchronized; they are meant for use by one thread at a time, like `HashSet` and `HashMap`.

> [!DEEPER] Going deeper
> `EnumSet` is an abstract class, and the factories choose an implementation by the size of the enum. For an enum with up to 64 constants they return a `RegularEnumSet`, which stores the whole set in a single `long`. An enum with 65 or more constants gets a `JumboEnumSet`, backed by an array of `long` words. Both class names are internal details of the JDK and may change, but they explain why the Javadoc promises performance close to hand-written bit flags.

<Quiz id="q5" />

<Quiz id="q6" />

## Constants with their own method bodies {#constant-bodies}

A loan in the library moves through states. A member requests a book, the book goes on loan, the loan may become overdue, and it ends when the book is returned or declared lost. Not every move is allowed: a returned book cannot go back on loan as the same loan. Each status therefore needs its own answer to the question "which status may come next?".

![A state diagram of LoanStatus. Arrows go from REQUESTED to ON_LOAN; from ON_LOAN to OVERDUE, RETURNED and LOST; and from OVERDUE to RETURNED and LOST. RETURNED and LOST have no outgoing arrows; they are final states.](figures/loan-states.svg)

*Figure 3. The allowed moves between loan statuses. Each status declares its own set of next statuses.*

An enum can give each constant its own class body, written in braces after the constant. When the enum declares an abstract method, every constant must implement it in its body, or the enum does not compile.

```java id="loan-key"
enum LoanStatus {
    REQUESTED {
        Set<LoanStatus> next() { return EnumSet.of(ON_LOAN); }
    },
    ON_LOAN {
        Set<LoanStatus> next() { return EnumSet.of(OVERDUE, RETURNED, LOST); }
    },
    OVERDUE {
        Set<LoanStatus> next() { return EnumSet.of(RETURNED, LOST); }
    },
    RETURNED {
        Set<LoanStatus> next() { return EnumSet.noneOf(LoanStatus.class); }
    },
    LOST {
        Set<LoanStatus> next() { return EnumSet.noneOf(LoanStatus.class); }
    };

    abstract Set<LoanStatus> next();       // every constant must implement it

    boolean canMoveTo(LoanStatus target) {
        return next().contains(target);
    }
}
```

A call such as `status.next()` is an ordinary virtual call, [dispatched](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#dispatch) at run time to the body of whichever constant `status` holds. `canMoveTo` is shared by all constants and uses `next()`. In the full program, `ON_LOAN.canMoveTo(OVERDUE)` prints true and `RETURNED.canMoveTo(ON_LOAN)` prints false.

The bodies can name constants declared further down, as `REQUESTED` names `ON_LOAN`, because a method body runs only when it is called, long after all the constants exist. Passing `ON_LOAN` as a constructor argument of `REQUESTED` would fail with "illegal forward reference", since the arguments are evaluated while the constants are still being created.

Each body is an anonymous subclass of `LoanStatus` ([anonymous classes](/packages-nested-classes-and-access-control-in-java#local-anonymous) are covered in the next chapter), which javac compiles to classes named `LoanStatus$1`, `LoanStatus$2` and so on. So `OVERDUE.getClass()` prints `class LoanStatus$3`, and `OVERDUE.getClass() == LoanStatus.class` is false. The method `getDeclaringClass()` returns `LoanStatus` for every constant, with or without a body, and is the right way to ask which enum a constant belongs to.

A switch expression over `this` could compute the same sets, as `shelf` does in the previous section, and both forms force a new constant to be handled. A switch keeps the whole decision in one place, which reads well when the cases are short. Constant bodies keep each constant's behaviour next to the constant, which suits longer, per-constant logic, and they let a constant carry several related methods.

<details><summary>Full program</summary>

```java title="LoanStatusDemo.java"
import java.util.EnumSet;
import java.util.Set;

enum LoanStatus {
    REQUESTED {
        Set<LoanStatus> next() { return EnumSet.of(ON_LOAN); }
    },
    ON_LOAN {
        Set<LoanStatus> next() { return EnumSet.of(OVERDUE, RETURNED, LOST); }
    },
    OVERDUE {
        Set<LoanStatus> next() { return EnumSet.of(RETURNED, LOST); }
    },
    RETURNED {
        Set<LoanStatus> next() { return EnumSet.noneOf(LoanStatus.class); }
    },
    LOST {
        Set<LoanStatus> next() { return EnumSet.noneOf(LoanStatus.class); }
    };

    abstract Set<LoanStatus> next();       // every constant must implement it

    boolean canMoveTo(LoanStatus target) {
        return next().contains(target);
    }
}

public class LoanStatusDemo {
    public static void main(String[] args) {
        for (LoanStatus s : LoanStatus.values()) {
            System.out.println(s + " -> " + s.next());
        }
        System.out.println(LoanStatus.ON_LOAN.canMoveTo(LoanStatus.OVERDUE));
        System.out.println(LoanStatus.RETURNED.canMoveTo(LoanStatus.ON_LOAN));
        System.out.println(LoanStatus.OVERDUE.getClass());
        System.out.println(LoanStatus.OVERDUE.getDeclaringClass());
    }
}
```

```text output-of="LoanStatusDemo"
REQUESTED -> [ON_LOAN]
ON_LOAN -> [OVERDUE, RETURNED, LOST]
OVERDUE -> [RETURNED, LOST]
RETURNED -> []
LOST -> []
true
false
class LoanStatus$3
class LoanStatus
```

</details>

> [!DEEPER] Going deeper
> An enum whose constants have class bodies cannot be `final`, since the bodies are its subclasses. Since Java 17 such an enum is implicitly `sealed` instead: only its own constant bodies may extend it, so the type is still closed. Reflection confirms it, with `isSealed()` true and `Modifier.isFinal` false for `LoanStatus`. The anonymous classes themselves are not enum classes (`isEnum()` returns false for `OVERDUE.getClass()`), which is one more reason to use `getDeclaringClass()` when code needs the enum type of a constant, for example to build an `EnumSet` of the same type.

<Quiz id="q7" />

## Enums that implement interfaces {#interfaces}

An enum cannot extend a class, since it already extends `Enum`; the declaration `enum Genre extends Shelf` is rejected by the parser with "'{' expected". It can implement any number of interfaces, and then each constant is a value of the interface type as well.

This is useful when a set of constants is closed but the kind of thing they describe is open. In the program below, an interface `Fee` declares `int rupees()`. The enum `LibraryFee` has the constants LATE_RETURN (10 rupees) and LOST_CARD (50 rupees), and a second enum `EventFee` has WORKSHOP (200 rupees) and AUTHOR_TALK (100 rupees). A method `total(Fee... fees)` accepts constants of both enums in one call. `total(LATE_RETURN, WORKSHOP)` is $10 + 200 = 210$, and the total for LOST_CARD, LATE_RETURN and AUTHOR_TALK is $50 + 10 + 100 = 160$. Each enum stays a fixed set, while other enums or ordinary classes can join later by implementing `Fee`. The interface method is `public`, so the enum's implementation must be declared `public` too, as for any class that implements an interface.

<details><summary>Full program</summary>

```java title="FeeTotals.java"
interface Fee {
    int rupees();
}

enum LibraryFee implements Fee {
    LATE_RETURN(10), LOST_CARD(50);

    private final int rupees;

    LibraryFee(int rupees) { this.rupees = rupees; }

    public int rupees() { return rupees; }
}

enum EventFee implements Fee {
    WORKSHOP(200), AUTHOR_TALK(100);

    private final int rupees;

    EventFee(int rupees) { this.rupees = rupees; }

    public int rupees() { return rupees; }
}

public class FeeTotals {
    static int total(Fee... fees) {
        int sum = 0;
        for (Fee f : fees) {
            sum += f.rupees();
        }
        return sum;
    }

    public static void main(String[] args) {
        System.out.println(total(LibraryFee.LATE_RETURN, EventFee.WORKSHOP));
        System.out.println(total(LibraryFee.LOST_CARD, LibraryFee.LATE_RETURN,
                                 EventFee.AUTHOR_TALK));
    }
}
```

```text output-of="FeeTotals"
210
160
```

</details>

The [interfaces chapter](/java-interfaces-and-abstract-classes#constants) warned against interfaces that exist only to hold constants. When those constants form a set of choices, an enum is the replacement, and an interface is kept for what it does well: describing behaviour that the constants provide.

## The enum singleton {#singleton}

A singleton is a class with exactly one instance, such as the one catalog that hands out catalog numbers to new books. The [classes chapter](/introduction-to-classes-objects-in-java#chaining) mentioned the classic way to write one: a private constructor, and a static method that always returns the same instance. The usual code keeps that instance in a `static final` field, as `ClassicCatalog` does below. That version has two holes. Reflection can call a private constructor after `setAccessible(true)` and make a second object. And if the class implements `Serializable`, reading a saved instance back creates a new object, unless the class adds a special `readResolve` method.

An enum with a single constant has neither hole, and it is the shortest correct singleton in Java:

```java id="catalog-key"
enum Catalog {
    INSTANCE;

    private int nextNumber = 101;

    int assignNumber() {
        return nextNumber++;
    }
}
```

`Catalog.INSTANCE.assignNumber()` returns 101 and then 102. The full program also compares the enum with a classic `ClassicCatalog` written as above, and the results show the difference:

- After a serialization round trip, the enum gives back the same object, so the comparison with `INSTANCE` prints true, while the classic singleton gives back a new object and the comparison prints false. Serialization of an enum constant writes only its name, and reading it back calls `valueOf`, which can only return the existing constant.
- Reflection makes a second `ClassicCatalog` through its private constructor, so that comparison prints false too, while asking for an enum object throws IllegalArgumentException with the message "Cannot reflectively create enum objects": `Constructor.newInstance` checks for enum classes and refuses them.
- An enum cannot be cloned either: `Enum.clone()` is `final` and throws CloneNotSupportedException.
- The JVM creates the constant once, during class initialization, which is thread-safe without any locking in the code.

These guarantees are why an enum singleton is the standard answer to the interview question of how to write a singleton that survives reflection and serialization. It has limits. It cannot extend a class, its constructor cannot take arguments chosen at run time because the instance is created during class initialization, and serialization saves only the name, so `nextNumber` is not saved with it. Like any shared object, a singleton with mutable state such as `nextNumber` also needs [synchronization](/introduction-to-multithreading-in-java#synchronized) once several threads use it. [Serialization](/traditional-java-io) and [reflection](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#reflection) are covered in their own chapters, and [functional design patterns](/functional-design-patterns#singleton) returns to the singleton.

<details><summary>Full program</summary>

```java title="SingletonDemo.java"
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.ObjectInputStream;
import java.io.ObjectOutputStream;
import java.io.Serializable;
import java.lang.reflect.Constructor;

enum Catalog {
    INSTANCE;

    private int nextNumber = 101;

    int assignNumber() {
        return nextNumber++;
    }
}

class ClassicCatalog implements Serializable {
    static final ClassicCatalog INSTANCE = new ClassicCatalog();

    private ClassicCatalog() { }
}

public class SingletonDemo {
    public static void main(String[] args) throws Exception {
        System.out.println(Catalog.INSTANCE.assignNumber());
        System.out.println(Catalog.INSTANCE.assignNumber());

        System.out.println(roundTrip(Catalog.INSTANCE) == Catalog.INSTANCE);
        System.out.println(roundTrip(ClassicCatalog.INSTANCE) == ClassicCatalog.INSTANCE);

        Constructor<ClassicCatalog> classic = ClassicCatalog.class.getDeclaredConstructor();
        classic.setAccessible(true);
        System.out.println(classic.newInstance() == ClassicCatalog.INSTANCE);

        Constructor<Catalog> made = Catalog.class.getDeclaredConstructor(String.class, int.class);
        made.setAccessible(true);
        try {
            made.newInstance("COPY", 1);
        } catch (IllegalArgumentException e) {
            System.out.println("IllegalArgumentException: " + e.getMessage());
        }
    }

    static Object roundTrip(Object original) throws Exception {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        try (ObjectOutputStream out = new ObjectOutputStream(bytes)) {
            out.writeObject(original);
        }
        try (ObjectInputStream in = new ObjectInputStream(new ByteArrayInputStream(bytes.toByteArray()))) {
            return in.readObject();
        }
    }
}
```

```text output-of="SingletonDemo"
101
102
true
false
false
IllegalArgumentException: Cannot reflectively create enum objects
```

</details>

<Quiz id="q8" />

## Where an enum stops fitting {#beyond-enums}

An enum fits when the set of values is known when the program is compiled and every value has the same shape: the same fields, filled with different data. Two situations call for something else. If librarians must be able to add genres while the program runs, the genres are data, and they belong in a class with ordinary objects or in a database table. If the alternatives carry different data, such as a due date for a loan that is on loan and a replacement charge for a lost one, each alternative needs its own fields. Java 17 added sealed classes and interfaces for this case, and [sealed types](/sealed-types#enums) compares them with enums. The next chapter, on [packages, access control and nested classes](/packages-nested-classes-and-access-control-in-java), explains where an enum like `Genre` lives when it is declared inside another class.
