---
title: "The Object Class: equals, hashCode, toString and Copying Objects"
slug: "java-object-methods"
date: "2026-12-14"
updated: "2026-12-14"
description: "Every Java class inherits equals, hashCode, toString and clone from Object. This chapter shows what the inherited versions do, how to write correct equals and hashCode methods and why they must agree, how to design toString, and how to copy objects without clone."
tags: [java, object-class, equals, hashcode, tostring, clone, copying-objects]
series: "Java"
series_order: 8
teaches: [object-class-methods, equals-hashcode-contract, identity-vs-equality, equals-contract-properties, hashcode-contract-rules, getclass-vs-instanceof-in-equals, tostring-design, objects-utility-methods, clone-and-cloneable, shallow-vs-deep-copy, copy-constructors-and-factories]
mentions: [dynamic-method-dispatch, method-overriding-rules, covariant-return-types, override-annotation, wrapper-classes-and-autoboxing, string-equality, hashset-linkedhashset-treeset, hashmap-internals-and-treeification, consistent-with-equals, records, records-with-mutable-components, defensive-copying, cleaner-vs-finalize, wait-notify]
prerequisites: [introduction-to-classes-objects-in-java, introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes]
merged_from: []
---

Every class you write extends `Object`, directly or through its superclasses, as the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#extends) showed. So every object already has an `equals` method, a `hashCode` method and a `toString` method before you write a line of code. The inherited versions work on object identity: two objects are equal only if they are the same object, and the text of an object is its class name and a number. That is rarely what a class such as `Book` needs. Replacing these methods carelessly causes common bugs, and the rules for replacing them correctly are a favourite interview topic.

This chapter shows what each method inherited from `Object` does, how to override `equals` and `hashCode` so that they keep their contracts, how to design `toString`, and how to copy objects. The examples use a small library: books with catalog numbers 101, 102 and so on, members and shelves.

## A book the set cannot find {#lost-book}

The program below gives `Book` an `equals` method that compares catalog numbers, so two `Book` objects with catalog number 101 count as equal. It puts one of them in a `HashSet`, a collection that is meant to hold no two equal elements, and then asks the set whether it contains the other. The declaration `Set<Book>` names a set of `Book` objects; the type in angle brackets is a type argument, explained in the [generics chapter](/generics-in-java#generic-classes).

```java title="LostBook.java"
import java.util.HashSet;
import java.util.Set;

class Book {
    private final int catalogNumber;

    Book(int catalogNumber) {
        this.catalogNumber = catalogNumber;
    }

    @Override
    public boolean equals(Object o) {
        return o instanceof Book && ((Book) o).catalogNumber == catalogNumber;
    }
}   // no hashCode: Book keeps the one it inherits from Object

public class LostBook {
    public static void main(String[] args) {
        Book first = new Book(101);
        Book second = new Book(101);
        System.out.println(first == second);
        System.out.println(first.equals(second));
        Set<Book> shelf = new HashSet<>();
        shelf.add(first);
        System.out.println(shelf.contains(second));
        System.out.println(first);
    }
}
```

```text output-of="LostBook"
false
true
false
Book@404b9385
```

The first line says that `first` and `second` are different objects. The second says that they are equal, as our `equals` intends. The third line is the surprise: the set holds a book equal to `second` and still answers `false`. The last line is the inherited `toString`; the digits after `@` change from run to run.

The cause is the missing `hashCode`. A `HashSet` uses an object's hash code to decide where to store it and where to look for it, and only then calls `equals`. `Book` inherits `hashCode` from `Object`, which almost always gives two different objects different hash codes, so the set looks for `second` in the wrong place and never compares it with `first`. The fix is a `hashCode` method of three lines, and the sections below explain why it is needed and how to write it.

## What every class inherits from Object {#object-methods}

`java.lang.Object` is the root of the class hierarchy. A class without an `extends` clause extends `Object` directly, and arrays are objects too. `Object` declares 11 methods, if you count the 3 overloads of `wait` separately:

| Method | Default | Override? |
|---|---|---|
| `equals` | Same object only | For value classes |
| `hashCode` | Identity-based number | With `equals` |
| `toString` | Class name, `@`, hash in hex | Almost always |
| `getClass` | Run-time class | No (final) |
| `clone` | Field-by-field copy, if allowed | Rarely |
| `finalize` | Nothing; deprecated for removal | No |
| `wait`, `notify`, `notifyAll` | Thread coordination | No (final) |

`clone` and `finalize` are `protected`; the others are `public`. Code outside a class cannot call `clone` on its objects unless the class overrides it as `public`, which is why [copying](#copying) needs extra work. `wait`, `notify` and `notifyAll` coordinate threads that share an object and are taught in the [multithreading chapter](/introduction-to-multithreading-in-java#wait-notify). The final methods cannot be overridden, so the methods a class can change are `equals`, `hashCode`, `toString`, `clone` and `finalize`.

`getClass()` returns the `Class` object for the run-time type, the same answer whatever the declared type of the reference. `Object ref = new Book(101);` followed by `ref.getClass().getName()` gives `"Book"`. This matters in `equals`, as a [later section](#getclass-vs-instanceof) shows.

## Identity and equality {#identity}

Java has two questions that sound alike. **Identity** asks whether two references point to the same object, and the `==` operator answers it. **Equality** asks whether two objects represent the same value, and the `equals` method answers it, in whatever way the class defines.

For a primitive such as `int`, `==` compares values, because the variable holds the value. For a reference type, the variable holds a reference to an object on the heap, so `==` compares the references. Two `new Book(101)` expressions create two objects; the references differ, and `==` gives `false` even though everything inside the objects is the same.

![Top panel: references first and second each point to their own Book object, both showing catalog number 101; first == second is false and first.equals(second) is true. Bottom panel: references first and third point to one Book object with catalog number 101; first == third is true and first.equals(third) is true.](figures/identity.svg)

*Figure 1. Two objects with equal contents, and one object reached through two references.*

The `equals` in `Object` is simply `return this == obj;`, so a class that does not override it uses identity for equality as well. Many classes in the JDK do override it:

- `String` compares the characters, so `new String("Dune").equals("Dune")` is true while `==` on the same pair is false. The [strings chapter](/arrays-strings-and-stringbuilder-in-java#pool) explains the string pool, which makes `==` on string literals look as if it works.
- The wrapper classes such as `Integer` and `Double` compare the wrapped values. `==` on two `Integer` objects compares references. After autoboxing it is true for 127, because small values come from a cache, and false for 128 with default settings, as the [primitives chapter](/basics-of-java-for-c-programmers#integer-cache) explains.
- Lists, sets and maps compare their elements, and the `java.time` classes compare the fields they hold: a `ZonedDateTime` compares its date-time, offset and zone, so two values for the same instant in different zones are not equal, and `isEqual` is the method that compares instants.

Some classes do not override it. `StringBuilder` keeps identity equality, so two builders with the same text are not equal. Arrays do not override it either: `a.equals(b)` on two arrays is `a == b`, and comparing contents needs `Arrays.equals(a, b)`.

In practice, compare objects with `equals`. `==` on references is right only when identity is what you mean: checking for `null`, comparing enum constants (each constant is a single object), or the shortcut inside an `equals` method.

<Quiz id="q1" />

## The equals contract {#equals-contract}

Collections rely on `equals`. `HashSet` and `HashMap` use it to decide whether an element or key is already present, and `List.contains`, `indexOf` and `remove` call it on every element they inspect. They can only work if `equals` behaves like a sensible equality, and the Javadoc of `Object.equals` spells out what that means. For non-null references `x`, `y` and `z`:

1. **Reflexive**: `x.equals(x)` is true.
2. **Symmetric**: `x.equals(y)` is true exactly when `y.equals(x)` is true.
3. **Transitive**: if `x.equals(y)` and `y.equals(z)` are true, then `x.equals(z)` is true.
4. **Consistent**: repeated calls give the same answer as long as neither object changes in a way that equals looks at.
5. **Null**: `x.equals(null)` is false, and it returns false rather than throwing.

The first three are the rules of any equivalence relation, the same rules that `=` follows in mathematics. Reflexivity is hard to break by accident. Symmetry and transitivity break easily when objects of different classes are compared, which is the subject of the [getClass section](#getclass-vs-instanceof). Consistency breaks when equality depends on something outside the objects, such as the time, a random number or a network lookup. The null rule protects callers: `equals` must check for `null` before it reads a field of the argument.

A sixth rule lives in the contract of `hashCode`: objects that are equal must have equal hash codes. It is the rule that `LostBook` breaks. Sorted sets and maps such as `TreeSet` compare elements with a comparison method instead of `equals`, and the [comparators chapter](/comparators-the-functional-way#equals) explains why that comparison should agree with `equals`.

A small example shows what a symmetry violation does. Suppose a class `Title` compares its text with another `Title` ignoring case, and someone adds "convenience" by also returning true when the argument is a `String` with the same text. Then `title.equals("dune")` can be true while `"dune".equals(title)` is false, because `String.equals` knows nothing about `Title`. `List.contains(o)` is specified to call `o.equals(element)`, so a list holding `title` answers false to `contains("dune")`, while a loop that calls `element.equals(o)` on the same list finds a match. The answer depends on which object happens to be on the left.

<Quiz id="q2" />

## Writing equals step by step {#writing-equals}

Here is a complete `Book` with a catalog number and a title. Two books are equal when both fields are equal. The `equals` method follows four steps, marked in the comments.

```java id="book-key"
final class Book {
    private final int catalogNumber;
    private final String title;
    @Override
    public boolean equals(Object o) {
        if (this == o) return true;                  // 1. the same object
        if (!(o instanceof Book)) return false;      // 2. null or another type
        Book other = (Book) o;                       // 3. cast
        return catalogNumber == other.catalogNumber  // 4. compare the fields
                && title.equals(other.title);
    }
    @Override
    public int hashCode() {
        return Objects.hash(catalogNumber, title);
    }
}
```

<details><summary>Full program</summary>

```java title="BookDemo.java"
import java.util.HashSet;
import java.util.Objects;
import java.util.Set;

final class Book {
    private final int catalogNumber;
    private final String title;

    Book(int catalogNumber, String title) {
        this.catalogNumber = catalogNumber;
        this.title = Objects.requireNonNull(title, "title");
    }

    @Override
    public boolean equals(Object o) {
        if (this == o) return true;                  // 1. the same object
        if (!(o instanceof Book)) return false;      // 2. null or another type
        Book other = (Book) o;                       // 3. cast
        return catalogNumber == other.catalogNumber  // 4. compare the fields
                && title.equals(other.title);
    }

    @Override
    public int hashCode() {
        return Objects.hash(catalogNumber, title);
    }

    @Override
    public String toString() {
        return "Book[" + catalogNumber + ", " + title + "]";
    }
}

public class BookDemo {
    public static void main(String[] args) {
        Book dune = new Book(101, "Dune");
        Book copy = new Book(101, "Dune");
        Book emma = new Book(102, "Emma");
        System.out.println(dune.equals(copy) + " " + copy.equals(dune));
        System.out.println(dune.equals(emma) + " " + dune.equals(null));
        System.out.println(dune.hashCode() + " " + copy.hashCode());
        Set<Book> shelf = new HashSet<>();
        shelf.add(dune);
        shelf.add(copy);
        System.out.println(shelf.size() + " " + shelf.contains(new Book(101, "Dune")));
        System.out.println(dune);
        try {
            new Book(103, null);
        } catch (NullPointerException e) {
            System.out.println("rejected: " + e.getMessage());
        }
    }
}
```

```text output-of="BookDemo"
true true
false false
2145828 2145828
1 true
Book[101, Dune]
rejected: title
```

</details>

**The signature.** The parameter type must be `Object`, because that is the method that `HashSet`, `List` and every other caller invoke. A method `public boolean equals(Book other)` compiles, but it is an overload, a second method next to the inherited `equals(Object)`, and collections never call it. The [`@Override` annotation](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#overriding) turns this mistake into a compile error ("method does not override or implement a method from a supertype"), so always write it.

**Step 1, the same object.** If `o` is this very object, the answer is true without looking at any field. The check is cheap and makes reflexivity obvious.

**Step 2, null and type.** `o instanceof Book` is false when `o` is `null`, so this one test covers the null rule and rejects objects of unrelated classes.

**Step 3, the cast.** After the test the cast cannot fail.

**Step 4, the fields.** Compare every field that takes part in the class's notion of value, and no others. The comparison depends on the type of the field:

- `int`, `long`, `char`, `boolean` and the other primitives that are not floating point: `==`.
- `double` and `float`: `Double.compare(a, b) == 0` (or `Float.compare`). Plain `==` treats `NaN` as unequal to itself and `0.0` as equal to `-0.0`, which breaks reflexivity for `NaN`; `Double.equals` and `Double.compare` treat `NaN` as equal to `NaN` and `0.0` as different from `-0.0`.
- References that are never null: `a.equals(b)`. `Book`'s constructor rejects a null title, so `title.equals(other.title)` is safe.
- References that may be null: `Objects.equals(a, b)`, described [below](#objects-helpers).
- Arrays: `Arrays.equals(a, b)`.

Compare cheap fields, and fields most likely to differ, first; `&&` stops at the first false.

Since Java 16, pattern matching for `instanceof` does steps 2 and 3 in one expression: `o instanceof Book other` tests the type and, if the test passes, declares `other` already cast. A whole `equals` can then be written as `return o instanceof Book other && ...`, a form the following programs use. Patterns are taught in the [pattern matching chapter](/switch-and-pattern-matching#instanceof).

The full program prints `true true` for `dune.equals(copy)` and `copy.equals(dune)`, false for `emma` and for `null`, the same hash code 2145828 for both equal books, and a set size of 1 after adding both. The `hashCode` method is the subject of the [hashCode section](#hashcode-contract).

<Quiz id="q3" />

## getClass() or instanceof {#getclass-vs-instanceof}

`Book` above is `final`, so every object that passes `o instanceof Book` is exactly a `Book`. The trouble starts when a class can have subclasses and a subclass adds a field that should take part in equality. Here `Book` is not final, and `AudioBook` extends it with a narrator:

```java id="symmetry-key"
class Book {
    private final int catalogNumber;
    @Override
    public boolean equals(Object o) {
        return o instanceof Book other && catalogNumber == other.catalogNumber;
    }
}
class AudioBook extends Book {
    private final String narrator;
    @Override
    public boolean equals(Object o) {
        return o instanceof AudioBook other && super.equals(other)
                && narrator.equals(other.narrator);
    }
}
```

<details><summary>Full program</summary>

```java title="Symmetry.java"
class Book {
    private final int catalogNumber;

    Book(int catalogNumber) { this.catalogNumber = catalogNumber; }

    @Override
    public boolean equals(Object o) {
        return o instanceof Book other && catalogNumber == other.catalogNumber;
    }

    @Override
    public int hashCode() { return Integer.hashCode(catalogNumber); }
}

class AudioBook extends Book {
    private final String narrator;

    AudioBook(int catalogNumber, String narrator) {
        super(catalogNumber);
        this.narrator = narrator;
    }

    @Override
    public boolean equals(Object o) {
        return o instanceof AudioBook other && super.equals(other)
                && narrator.equals(other.narrator);
    }
}

public class Symmetry {
    public static void main(String[] args) {
        Book paper = new Book(101);
        AudioBook audio = new AudioBook(101, "Kiran");
        System.out.println("paper.equals(audio): " + paper.equals(audio));
        System.out.println("audio.equals(paper): " + audio.equals(paper));
    }
}
```

```text output-of="Symmetry"
paper.equals(audio): true
audio.equals(paper): false
```

</details>

With `paper = new Book(101)` and `audio = new AudioBook(101, "Kiran")`, the program prints `true` for `paper.equals(audio)` and `false` for `audio.equals(paper)`. An `AudioBook` is a `Book`, so `Book.equals` accepts it and compares catalog numbers; a plain `Book` is not an `AudioBook`, so `AudioBook.equals` rejects it. Symmetry is broken.

An obvious repair makes `AudioBook.equals` ignore the narrator when the other object is a plain `Book`. That restores symmetry and breaks transitivity. Take `kiran = new AudioBook(101, "Kiran")`, `paper = new Book(101)` and `meera = new AudioBook(101, "Meera")`: `kiran.equals(paper)` and `paper.equals(meera)` are both true, but `kiran.equals(meera)` is false, because both are audiobooks and the narrators differ.

The other way to write the type test compares run-time classes: `equals` first returns false for `null`, then returns false when `getClass() != o.getClass()`. Now a `Book` never equals an `AudioBook`, in either direction, so the contract holds. The price is paid by subclasses that add no state at all. If `LoanableBook extends Book` only adds a method, a `LoanableBook` with catalog number 101 is still never equal to a `Book` with catalog number 101, and a `HashSet<Book>` holding one will not find the other. Code written for `Book` behaves differently when handed a subclass object, which goes against the substitution principle that inheritance is supposed to provide: a subclass object should work wherever its superclass is expected.

There is no way to extend a class that can be instantiated and has its own `equals`, add a field to equality, and keep both the contract and substitutability. The usual choices are:

1. Make the class `final` and use `instanceof`, as `Book` above does. Records, which come up [at the end](#records-finalize), take this route.
2. Use `instanceof` and declare `equals` and `hashCode` `final` in the superclass, so subclasses may add fields but those fields never take part in equality.
3. Use `getClass()` when objects of different subclasses must never be equal, and accept the effect on substitution.
4. Use composition: an `AudioBook` that holds a `Book` field and a narrator, rather than extending `Book`, can define its own equality and offer the `Book` through a method.

In an interview, "`instanceof` with a final class, or `getClass()` when subclasses add state" is a good short answer, followed by the symmetry example.

> [!DEEPER] Going deeper
> The JDK contains a known case. `java.sql.Timestamp` extends `java.util.Date` and adds a nanoseconds field, and its documentation warns that `Timestamp.equals(Object)` is not symmetric with `Date.equals(Object)`. Mixing the two types in one collection gives exactly the behaviour of the `AudioBook` example.
>
> Another known trap is `java.net.URL.equals`, which resolves host names through the network to decide whether two URLs are equal. Its answer can depend on the network and change over time, which breaks consistency, and it is slow. `java.net.URI` compares the text and is the usual choice for keys.

<Quiz id="q4" />

## The hashCode contract {#hashcode-contract}

A hash code is an `int` that summarises an object. Hash-based collections use it to split their elements into many small groups called buckets: an element is stored in the bucket its hash code selects, and a lookup computes the hash code of the object it is looking for, goes to that bucket, and calls `equals` only on the few elements there. That is how `contains` on a large `HashSet` takes about the same time as on a small one. How buckets are organised and resized is covered in the [collections chapter](/collections-in-java#hashmap-internals).

The Javadoc of `Object.hashCode` states three rules:

1. During one execution of a program, `hashCode` returns the same value for an object each time, as long as nothing that `equals` uses has changed. It may differ between runs.
2. If `a.equals(b)`, then `a.hashCode() == b.hashCode()`.
3. Unequal objects may have equal hash codes. Different hash codes for unequal objects make hash tables faster, but they are not required.

Rule 2 is the one `LostBook` breaks. Its `equals` says the two books are equal, but the inherited `hashCode` comes from object identity, so the two books usually land in different buckets, and even when they share one, the set compares the stored hash codes first and never calls `equals` on them. Overriding `equals` creates the obligation to override `hashCode` with the same fields.

![Two rows of eight buckets. In the top row, without hashCode, first sits in one bucket and second, although equal, hashes to a different empty bucket, so contains is false. In the bottom row, with hashCode, first and second hash to the same bucket, where equals finds the match and contains is true.](figures/hash-lookup.svg)

*Figure 2. A HashSet uses the hash code to pick a bucket and equals to search it.*

Rule 3 means collisions are allowed, and they happen. A `String` hash code is computed from its characters as $s_0 \cdot 31^{n-1} + s_1 \cdot 31^{n-2} + \dots + s_{n-1}$ in `int` arithmetic, where $s_i$ is the code of the $i$-th character. For two-character strings this is $31 s_0 + s_1$. With `'A'` = 65, `'a'` = 97 and `'B'` = 66:

$$
\begin{aligned}
\texttt{"Aa"} &: 31 \cdot 65 + 97 = 2112,\\
\texttt{"BB"} &: 31 \cdot 66 + 66 = 2112.
\end{aligned}
$$

Both strings have hash code 2112, and a set holding both still works, because `equals` tells them apart inside the bucket. In the extreme case, `return 42;` is a legal `hashCode`: equal objects get equal hash codes, so rule 2 holds. But every object lands in the same bucket, and each lookup has to call `equals` on every element, so a set of a million books becomes a slow list.

A good `hashCode` uses exactly the fields that `equals` compares. `Objects.hash(catalogNumber, title)` does this for `Book`. It starts from 1 and, for each value in order, multiplies the running result by 31 and adds the value's hash code. An `Integer` hashes to its own value, and the title "Dune" (character codes 68, 117, 110, 101) hashes to

$$
\begin{aligned}
&68 \cdot 31^3 + 117 \cdot 31^2\\
&\quad + 110 \cdot 31 + 101 = 2141736,
\end{aligned}
$$

so the book's hash code is

$$
\begin{aligned}
r_1 &= 31 \cdot 1 + 101 = 132,\\
r_2 &= 31 \cdot 132 + 2141736 = 2145828,
\end{aligned}
$$

the number `BookDemo` printed for both copies of the book. Multiplying by 31 makes the result depend on the order of the values, so `Objects.hash(1, 2)` and `Objects.hash(2, 1)` differ. For longer strings the arithmetic overflows and wraps around, which is fine: a hash code only has to be consistent, and the number carries no meaning of its own.

> [!DEEPER] Going deeper
> Why can `LostBook`'s `contains` return true at all? The identity hash codes of two objects are usually different but nothing guarantees it. The `Collection` documentation allows hash-based collections to skip `equals` when two hash codes differ, and the JDK's `HashMap`, which backs `HashSet`, does so: it stores each entry's hash code and compares it before calling `equals`, so a lookup with a different hash code fails even when both objects happen to land in the same bucket. Only if the two identity hash codes are exactly equal does the set call `equals` and find the book. That is rare enough that the bug looks deterministic, and it is still a bug.
>
> The multiplier 31 is an odd prime, and `31 * h` can be computed as `(h << 5) - h`. An even multiplier would lose information when the multiplication overflows, since multiplying by 2 shifts the top bit out.

<Quiz id="q5" />

## The Objects helper methods {#objects-helpers}

The class `java.util.Objects`, added in Java 7, collects static methods that make `equals`, `hashCode` and `toString` shorter and safe for `null`.

- `Objects.equals(a, b)` is true when both are `null`, false when exactly one is, and `a.equals(b)` otherwise. Use it for fields that may be null.
- `Objects.hash(values...)` computes the combined hash code shown above. It takes a variable number of arguments, so each call creates an array and boxes primitives; in code that hashes millions of objects, writing out the `31 * result + ...` steps by hand avoids that cost. An array field that `equals` compares with `Arrays.equals` must be hashed with `Arrays.hashCode(array)`: passed to `Objects.hash`, the array contributes its identity hash code, and two equal objects get different hash codes.
- `Objects.hashCode(o)` is 0 for `null` and `o.hashCode()` otherwise. It is the single-value version, and it is not the same as `Objects.hash` with one argument: `Objects.hash(101)` is $31 \cdot 1 + 101 = 132$, while `Objects.hashCode(101)` is 101. Either is a valid hash code, as long as one class uses one of them consistently.
- `Objects.requireNonNull(obj, message)` returns `obj`, or throws a `NullPointerException` with the given message when `obj` is null. `Book`'s constructor uses it, so a book with a null title fails at once, and `BookDemo` prints `rejected: title`, instead of failing later inside `equals`. Java 9 added `Objects.requireNonNullElse`, which takes a fallback value as its second argument and returns it in place of null.
- `Objects.toString(o)` returns `"null"` for null and `o.toString()` otherwise; `Objects.toString(o, "none")` lets you choose the text for null.

With these, in a class whose title may be null, the title comparison becomes `Objects.equals(title, other.title)`, and `hashCode` stays `Objects.hash(catalogNumber, title)`, which handles a null title by counting it as 0.

## Designing toString {#tostring}

`Object.toString` returns the class name, an `@`, and the hash code in hexadecimal. That is the `Book@404b9385` that `LostBook` printed. The number is `Integer.toHexString(hashCode())`, so it uses the class's own `hashCode` if there is one. A class that overrides `hashCode` with `Objects.hash` but not `toString` prints `Book@20be24` for the book above, because 2145828 is `20be24` in hexadecimal.

Java calls `toString` in more places than you might expect: string concatenation with `+`, `System.out.println(Object)`, string formatting with `%s`, debuggers, log messages and exception messages. In concatenation and in `println`, a null reference prints as `null`, because both go through `String.valueOf`. A good `toString` therefore pays off every time something goes wrong.

Guidelines for writing one:

- Include the class name and the fields that identify the object, as `Book[101, Dune]` does. A reader of a log line should know what object it was.
- Keep it short and on one line. Leave out passwords, card numbers and other secrets, and large collections, which make the output unreadable.
- Do not make other code parse it. If the information matters, provide accessor methods; if the format must be fixed, document it and treat it as part of the class's interface.
- Beware of cycles. If a `Member` prints its `Loan` objects and each `Loan` prints its `Member`, calling `toString` on either recurses until a `StackOverflowError`.
- Arrays do not override `toString`, so printing an `int[]` gives something like `[I@` and a hash code. Use `Arrays.toString` for one dimension and `Arrays.deepToString` for nested arrays.

<Quiz id="q6" />

## Mutable fields in equals and hashCode {#mutable-keys}

The consistency rules say that `equals` and `hashCode` may change their answers when the fields they use change. That is legal, but a hash-based collection does not notice the change. The program below puts a `Member`, whose equality depends on an email address, into a set and then changes the address.

```java title="MutableKey.java"
import java.util.HashSet;
import java.util.Set;

class Member {
    private String email;

    Member(String email) { this.email = email; }

    void setEmail(String email) { this.email = email; }

    @Override
    public boolean equals(Object o) {
        return o instanceof Member other && email.equals(other.email);
    }

    @Override
    public int hashCode() { return email.hashCode(); }
}

public class MutableKey {
    public static void main(String[] args) {
        Set<Member> members = new HashSet<>();
        Member asha = new Member("asha@lib.in");
        members.add(asha);
        asha.setEmail("asha@mail.in");                 // changes the hash code
        System.out.println(members.contains(asha));
        members.add(asha);
        System.out.println(members.size());
    }
}
```

```text output-of="MutableKey"
false
2
```

The set stored `asha` in the bucket chosen by the old hash code. After the change, `contains(asha)` computes the new hash code and looks in a different bucket, so the set cannot find the very object it holds. Adding `asha` again succeeds, and the set now contains the same object twice, which a set is never supposed to do. `remove(asha)` would now remove only the second entry; the first stays in the set, and no lookup through `asha` can reach it.

There are two ways to stay safe. The better one is to base `equals` and `hashCode` on fields that never change, ideally `final` fields, as in `Book`. If a key object really must change, remove it from the collection, change it, and add it again. The same problem affects map keys and sorted sets, where the order comes from a comparison instead of a hash code; the [collections chapter](/collections-in-java#maps) returns to it, and the [immutability chapter](/immutability-in-java#design) shows how to design classes whose objects cannot change.

## Copying objects {#copying}

Assignment copies a reference: after `Shelf other = shelf;` both variables point to the same shelf, as the [methods chapter](/java-control-flow-and-methods#pass-by-value) showed for arguments. Sometimes you need a real copy, for example to hand a caller an object it can change without changing yours. Java offers `clone()`, and the usual alternatives are copy constructors and static factory methods.

**clone and Cloneable.** `Object.clone()` is a `protected` method that creates a new object of the same run-time class and copies every field into it, without running a constructor. It does this only if the class implements the interface `Cloneable`; otherwise it throws `CloneNotSupportedException`. `Cloneable` declares no methods at all. It is a **marker interface**: implementing it only switches on the copying behaviour of `Object.clone`. Interfaces in general are the subject of the [next chapter](/java-interfaces-and-abstract-classes#interfaces).

To make `clone` usable from outside, a class implements `Cloneable`, overrides `clone` as `public` with its own return type (a covariant return, as the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes#overriding) described), calls `super.clone()`, and catches the exception, which is a checked exception: the compiler insists that the code handle it, as the [exceptions chapter](/java-exception-handling#checked) explains. `Shelf` below does this, and also offers a copy constructor and a static factory.

```java id="shelf-key"
class Shelf implements Cloneable {
    private final String label;
    private final String[] titles;
    Shelf(Shelf other) {                         // copy constructor: deep
        this(other.label, other.titles.clone());
    }
    static Shelf copyOf(Shelf other) {           // static factory: same idea
        return new Shelf(other);
    }
    @Override
    public Shelf clone() {                       // Object.clone: shallow
        try {
            return (Shelf) super.clone();
        } catch (CloneNotSupportedException e) {
            throw new AssertionError(e);         // cannot happen: Shelf is Cloneable
        }
    }
}
```

The program creates shelf A with the titles Dune and Emma, makes a clone, a copy with the copy constructor and a copy with the factory, and then replaces the first title of the original with Ulysses.

<details><summary>Full program</summary>

```java title="Copies.java"
import java.util.Arrays;

class Shelf implements Cloneable {
    private final String label;
    private final String[] titles;

    Shelf(String label, String[] titles) {
        this.label = label;
        this.titles = titles;
    }

    Shelf(Shelf other) {                         // copy constructor: deep
        this(other.label, other.titles.clone());
    }

    static Shelf copyOf(Shelf other) {           // static factory: same idea
        return new Shelf(other);
    }

    @Override
    public Shelf clone() {                       // Object.clone: shallow
        try {
            return (Shelf) super.clone();
        } catch (CloneNotSupportedException e) {
            throw new AssertionError(e);         // cannot happen: Shelf is Cloneable
        }
    }

    void replace(int slot, String title) {
        titles[slot] = title;
    }

    @Override
    public String toString() {
        return label + " " + Arrays.toString(titles);
    }
}

public class Copies {
    public static void main(String[] args) {
        Shelf original = new Shelf("A", new String[] {"Dune", "Emma"});
        Shelf shallow = original.clone();
        Shelf deep = new Shelf(original);
        Shelf viaFactory = Shelf.copyOf(original);
        original.replace(0, "Ulysses");
        System.out.println("original: " + original);
        System.out.println("shallow:  " + shallow);
        System.out.println("deep:     " + deep);
        System.out.println("factory:  " + viaFactory);
    }
}
```

</details>

```text output-of="Copies"
original: A [Ulysses, Emma]
shallow:  A [Ulysses, Emma]
deep:     A [Dune, Emma]
factory:  A [Dune, Emma]
```

**Shallow and deep copies.** The clone changed together with the original. `Object.clone` copied the field `titles`, and that field holds a reference, so the clone and the original share one array. A copy that duplicates the fields but shares the objects they refer to is a **shallow copy**. The copy constructor calls `titles.clone()` and so gets its own array; a copy that also duplicates the mutable objects reachable from the fields is a **deep copy**.

![Three Shelf objects after the original replaced Dune with Ulysses. The original and its shallow clone both point to one shared array holding Ulysses and Emma. The deep copy points to its own array holding Dune and Emma.](figures/shallow-deep.svg)

*Figure 3. The shallow clone shares the array with the original; the deep copy has its own.*

A deep copy only needs to go as deep as the mutable parts. The array is mutable, so it is copied. The `String` objects inside it are immutable, so both arrays can safely refer to the same strings.

**Why clone is avoided.** `clone` looks convenient, but it has several problems, and many style guides, *Effective Java* among them, recommend against it:

- It is shallow by default. Making it deep means assigning new objects to the copy's fields after `super.clone()`.
- That assignment is impossible for `final` fields. In `Shelf`, writing `copy.titles = titles.clone();` inside `clone` fails with "cannot assign a value to final variable titles". A class has to choose between `final` fields and a deep `clone`.
- No constructor runs, so validation and other work done in constructors is skipped.
- The checked `CloneNotSupportedException` has to be caught even when it cannot happen.
- `Cloneable` has no `clone` method, so you cannot call `clone` through a `Cloneable` reference, and every superclass must implement `clone` correctly for a subclass to do so.

Arrays are the exception: every array has a public `clone()` that returns the right type and throws nothing, and `titles.clone()` is the normal way to copy an array. For an array of references it is still a shallow copy.

**Copy constructors and static factories.** A copy constructor such as `Shelf(Shelf other)` is an ordinary constructor that takes an object of the same class. It works with `final` fields, runs the class's validation, throws no checked exception, and states exactly how deep the copy goes. A static factory such as `Shelf.copyOf(other)` does the same job with a name, and it may return an existing object or a subclass when that makes sense. The JDK uses both: `new ArrayList<>(list)` is a copy constructor and `List.copyOf(list)` is a factory. The interview answer to "how do you copy an object in Java?" is a copy constructor or factory, with the shallow-versus-deep decision made explicitly for each mutable field. Copies made this way when data enters or leaves an object are called defensive copies, and the [immutability chapter](/immutability-in-java#design) uses them to keep a class immutable.

<Quiz id="q7" />

## Records, finalize and the rest of Object {#records-finalize}

**Records.** Since Java 16, a record declares a class whose objects are just their values, and the compiler writes `equals`, `hashCode` and `toString` for it. The declaration `record Book(int number, String title) {}` gets an `equals` that compares both components, a matching `hashCode`, and a `toString` that prints `Book[number=101, title=Dune]`. Records are final, so the subclass problems of `equals` do not arise. One caution: a component that is an array is compared with the array's own `equals`, which is identity, as the [records chapter](/java-records#mutable) shows. That chapter [covers record equality](/java-records#equality) in full.

**finalize.** `Object.finalize()` was meant to let an object release resources before the garbage collector reclaimed it. The collector gives no guarantee when it runs finalizers, or whether it runs them at all, and finalizers slow down collection and can bring a dead object back to life. The method was deprecated in Java 9 and deprecated for removal in Java 18. Resources are released with try-with-resources, taught in the [exceptions chapter](/java-exception-handling#try-with-resources), and the `Cleaner` class described in the [JVM chapter](/inside-the-jvm-memory-class-loading-and-gc#cleaner) covers the rare remaining cases.

**One more exercise.** A `Loan` records the catalog number of a book (an `int`), the email of the member (a `String`, never null) and the fine in rupees (an `int` that grows while the loan is overdue). Two loans with the same book and member are the same loan, whatever the fine. Write `equals` and `hashCode`, and decide whether a `Loan` makes a safe key in a `HashMap`.

> [!SOLUTION] Show solution
>
> 1. What makes two loans the same is the pair (catalog number, email). The fine is state that changes, and it must stay out of both methods.
> 2. `equals` takes `Object`, checks `this == o`, then `o instanceof Loan other`, and returns true when `catalogNumber == other.catalogNumber` and `email.equals(other.email)`. If `Loan` is not `final`, either make it `final` or use the `getClass()` test.
> 3. `hashCode` uses the same two fields: `Objects.hash(catalogNumber, email)`.
> 4. Declare `catalogNumber` and `email` `final`. Then the hash code can never change, and a `Loan` is a safe `HashMap` key even though its fine changes. If the fine were part of `equals`, every overdue day would change the hash code and the loan would get lost in the map, as the `Member` did.

The next chapter turns to [abstract classes and interfaces](/java-interfaces-and-abstract-classes), the kind of type that `Cloneable` is, and the [collections chapter](/collections-in-java) puts `equals` and `hashCode` to work in every hash-based set and map.
