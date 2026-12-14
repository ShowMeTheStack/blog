---
title: "Rethinking Design Patterns with Lambdas, Records and Sealed Types"
slug: "functional-design-patterns"
date: "2026-12-14"
updated: "2026-12-14"
description: "Many classic design patterns were ways of passing a function or listing a closed set of cases in a language that had only classes. This chapter rewrites Strategy, Command, Template Method, Observer, Factory, Decorator, Chain of Responsibility, Visitor, Builder, Interpreter and Singleton with lambdas, records and sealed types, adds execute-around, and shows when the classic form is still the better choice."
tags: [java, functional-programming, design-patterns, observer, strategy, command, sealed-types, records]
series: "Java"
series_order: 61
teaches: [strategy-as-function, command-as-runnable, template-method-as-higher-order-function, factory-as-supplier, chain-of-responsibility-as-composition, visitor-as-pattern-switch, execute-around-pattern, patterns-that-remain, observer-pattern]
mentions: [decorator-pattern, decorators-as-functions, enum-singleton, holder-idiom, volatile-in-java, withers, record-builders, expression-problem, visitor-vs-pattern-switch, constructor-references, higher-order-functions, lambda-overload-resolution, try-with-resources, java-util-concurrent-flow, scopedvalue-binding, evaluator-with-pattern-switch, method-reference-or-lambda]
prerequisites: [lambda-expressions, functional-interface, method-references, records, sealed-interfaces-with-records, pattern-matching-switch, record-patterns, optional]
merged_from: []
---

The book *Design Patterns* by Gamma, Helm, Johnson and Vlissides appeared in 1994 and gave programmers names for 23 recurring designs: Strategy, Observer, Visitor, Builder and the rest. The patterns were written for C++ and Smalltalk as they were then, and many of them are ways of passing a **function**, or of listing a **closed set of cases**, in a language whose only tool for either job was the class. Two years later Peter Norvig showed that 16 of the 23 patterns became simpler or disappeared in dynamic languages such as Lisp and Dylan, thanks to features such as first-class functions, first-class types, macros and multimethods.

Java now has first-class functions (lambdas, Java 8), records (Java 16), sealed types (Java 17) and pattern matching for `switch` (Java 21), so much of Norvig's observation, the part that comes from first-class functions and closed sets of cases, now applies to Java too. This chapter takes the patterns one at a time. Each gets a *before*, the classic form, and an *after*, the functional one, and the two forms compute the same results. The problems the patterns solve are real, and their names remain the best way to talk about those problems. What changes is how much code a solution takes, and which mistakes it leaves possible.

**Prerequisites:** [lambda expressions](/introduction-to-functional-programming-in-java), [functional interfaces](/java-functional-interfaces), [method references](/java-method-references), [records](/java-records), [sealed types](/sealed-types), [pattern matching for switch](/switch-and-pattern-matching) and [Optional](/optional-done-right).

Figure 1 sorts the patterns of this chapter by what their classes really carry. That sorting is the rule behind every rewrite that follows.

![Three stacked boxes. First, classes that carry one method become functions: Strategy, Command when it is only run, Template Method, Observer, Factory, Decorator and Chain of Responsibility. Second, classes that list a closed set of cases become a sealed type and a switch: Visitor, Interpreter, Command when it must be undone, Composite and State. Third, classes that carry state, identity or several methods stay objects: Adapter, Facade, Proxy, Flyweight and Mediator. A note below says that Builder becomes a record with withers, Singleton becomes an enum or a holder, and execute-around came from functional programming.](figures/pattern-map.svg)

*Figure 1. What each pattern's classes carry decides its functional form.*

## Strategy: an algorithm as a function {#strategy}

A **strategy** is an algorithm that the program chooses at run time: how to compute a shipping cost, how to order a list, how often to retry a failed call. The classic form is an interface with one method and a class for each algorithm. A shop with two shipping rules, a flat charge of 500 and a charge of 100 plus 1 for every 10 grams, needs an interface `Shipping` and two classes, `Flat` and `ByWeight`, and the caller passes `new ByWeight()`.

<details><summary>The classic version: an interface and a class per rule</summary>

```java id="strategy-before"
interface Shipping {
    int cost(int grams);
}

class Flat implements Shipping {
    public int cost(int grams) {
        return 500;
    }
}

class ByWeight implements Shipping {
    public int cost(int grams) {
        return 100 + grams / 10;
    }
}
```

</details>

An interface with a single abstract method is a functional interface, so each class collapses into a lambda. The JDK already has `IntUnaryOperator`, a function from `int` to `int`, so the functional version needs no interface of its own:

```java id="strategy-after"
    static final IntUnaryOperator FLAT =
            grams -> 500;
    static final IntUnaryOperator
            BY_WEIGHT =
            grams -> 100 + grams / 10;

    static int checkout(
            int grams,
            IntUnaryOperator shipping) {
        return shipping
                .applyAsInt(grams);
    }
```

The caller passes `BY_WEIGHT` where it passed `new ByWeight()`. For a parcel of 2000 grams, `FLAT` charges 500 and `BY_WEIGHT` charges $100 + 2000/10 = 300$. The division is integer division, so a parcel of 2009 grams also costs 300: the remainder is discarded. Run on the same parcels, the classes and the lambdas give the same charges, which is how you check a refactoring of this kind.

A named interface is still worth keeping when its name documents the role better than a generic one, and it is necessary when a strategy needs several methods, such as a cost *and* a delivery estimate. Such an interface is no longer functional, so a lambda cannot implement it; a record holding two functions is the functional alternative ([choosing an interface](/java-functional-interfaces#choosing) discusses the trade-off). The strategy you use most often is a `Comparator`, and [comparators, the functional way](/comparators-the-functional-way) shows how far composing such functions can go.

> [!WARNING]
> During a migration it is tempting to keep both `checkout(int, Shipping)` and `checkout(int, IntUnaryOperator)`. An implicitly typed lambda such as `g -> 500` fits both interfaces, so a call with one does not compile: javac reports "reference to checkout is ambiguous". With `-Xlint:overloads` it even warns at the declaration that the two methods are "potentially ambiguous". Give the new method a different name while the old one lives. [Lambdas and overloaded methods](/lambda-expressions-in-depth#overloads) explains the resolution rules.

<details><summary>Two overloads that a lambda cannot choose between</summary>

```java title="AmbiguousCheckout.java"
import java.util.function.IntUnaryOperator;

public class AmbiguousCheckout {
    interface Shipping {
        int cost(int grams);
    }

    static int checkout(int grams, Shipping shipping) {
        return shipping.cost(grams);
    }

    static int checkout(int grams, IntUnaryOperator shipping) {
        return shipping.applyAsInt(grams);
    }

    public static void main(String[] args) {
        System.out.println(checkout(2000, g -> 500));
    }
}
```

```console output-of="ambiguous_errors"
$ javac -Xlint:overloads AmbiguousCheckout.java
AmbiguousCheckout.java:12: warning: [overloads] checkout(int,IntUnaryOperator) in AmbiguousCheckout is potentially ambiguous with checkout(int,Shipping) in AmbiguousCheckout
    static int checkout(int grams, IntUnaryOperator shipping) {
               ^
AmbiguousCheckout.java:17: error: reference to checkout is ambiguous
        System.out.println(checkout(2000, g -> 500));
                           ^
  both method checkout(int,Shipping) in AmbiguousCheckout and method checkout(int,IntUnaryOperator) in AmbiguousCheckout match
1 error
1 warning
```

</details>

<Quiz id="q1" />

## Command: a Runnable, or a record {#command}

A **command** packages a request as an object, so that it can be queued, logged, retried or undone. The classic form is an interface with `execute` and `undo` and a class per command. Each command object holds a reference to the thing it changes: an `Append` command holds the shared `StringBuilder` of a document and the text to add, and its `undo` shortens the buffer by the length of that text. That undo is correct only if the commands are undone in exactly the reverse order, because it trusts that its own text is still at the end of the buffer.

<details><summary>The classic version: commands that mutate a shared buffer</summary>

```java id="command-before"
interface EditCommand {
    void execute();
    void undo();
}

class Append implements EditCommand {
    private final StringBuilder doc;
    private final String text;

    Append(StringBuilder doc, String text) {
        this.doc = doc;
        this.text = text;
    }

    public void execute() { doc.append(text); }

    public void undo() {
        doc.setLength(doc.length() - text.length());
    }
}
```

</details>

If a command is only ever run, it is a `Runnable`, and a queue of commands is a `List<Runnable>`. That is the [deferred execution](/lambda-expressions-in-depth#deferred) of lambdas, and the [command interpreter](/lambda-expressions-in-depth#command-interpreter) used exactly that form. If a command must also be undone, stored or inspected, the functional answer is the opposite of a lambda: make the command **data**. A sealed interface of records lists the commands, and pure functions apply them and compute their inverses (Java 21, for the record patterns in `switch`):

```java id="edit-after"
/** Commands as data: they can be applied, inverted, logged, stored. */
public sealed interface Edit {
    record Insert(int at, String text) implements Edit { }
    record Delete(int at, String text) implements Edit { }

    static String apply(String doc, Edit edit) {
        return switch (edit) {
            case Insert(int at, String t) ->
                    doc.substring(0, at) + t + doc.substring(at);
            case Delete(int at, String t) ->
                    doc.substring(0, at)
                    + doc.substring(at + t.length());
        };
    }

    static Edit inverse(Edit edit) {
        return switch (edit) {
            case Insert(int at, String t) -> new Delete(at, t);
            case Delete(int at, String t) -> new Insert(at, t);
        };
    }
}
```

`Insert(at, text)` puts the text before position `at`, and `Delete(at, text)` removes as many characters as the text has, starting at `at`. The inverse of an insert is the delete of the same text at the same place, and the inverse of a delete is the insert of the text it removed. Both switches are exhaustive without a `default`, because the interface is sealed: adding a third kind of edit makes them stop compiling until they handle it.

A history is then a list of values that you can print, save or replay. The program below applies three edits to an empty document and then undoes them by applying their inverses in reverse order:

```java id="edit-use"
        List<Edit> history = List.of(new Edit.Insert(0, "Hello"),
                new Edit.Insert(5, ", world"), new Edit.Delete(0, "H"));
        String doc = "";
        for (Edit e : history) {
            doc = Edit.apply(doc, e);
        }
        System.out.println(doc + "  " + history.getLast());

        var undo = new ArrayList<>(history.reversed());
        undo.replaceAll(Edit::inverse);
        for (Edit e : undo) {
            doc = Edit.apply(doc, e);
            System.out.println("'" + doc + "'");
        }
```

```text id="edit-out"
ello, world  Delete[at=0, text=H]
'Hello, world'
'Hello'
''
```

The first line shows the document after all three edits and the last edit as the record's own `toString`. `getLast` and `reversed` come from the sequenced collections of Java 21. `List.of` is unmodifiable, so the program copies the reversed view into an `ArrayList` before `replaceAll` turns each edit into its inverse. The undo list is `Insert(0, "H")`, `Delete(5, ", world")` and `Delete(0, "Hello")`, and the second of these removes 7 characters starting at position 5.

![Two columns of document states. Left, applying the history: the empty document, then "Hello" after Insert(0, "Hello"), then "Hello, world" after Insert(5, ", world"), then "ello, world" after Delete(0, "H"). Right, undoing with the inverses, newest first: from "ello, world", Insert(0, "H") gives "Hello, world", Delete(5, ", world") gives "Hello", and Delete(0, "Hello") gives the empty document again.](figures/edit-history.svg)

*Figure 2. The edits applied in order, and their inverses applied in reverse order.*

The records do not hold the document, so they cannot corrupt it, and a test can check a law: an edit followed by its inverse leaves the document unchanged. The law holds for edits that are valid on the document they are applied to. `apply` does not check that a `Delete` names the text that is really there; a `Delete(0, "X")` applied to "Hello" removes the "H", and its inverse then inserts "X". A production editor would validate edits before applying them. [Interpreter over a sealed AST](/interpreter-over-a-sealed-ast) takes this commands-as-data style to its conclusion.

<Quiz id="q2" />

## Template method: a higher-order function {#template-method}

A **template method** fixes the skeleton of an algorithm in a base class and lets subclasses fill in the steps. The classic report generator below has a `final` method `render` that writes a title, one line per item and a footer. The title and the line format are abstract hooks, and the footer is a hook with a default, `n + " items"`. A price report is a subclass that supplies the two abstract hooks.

<details><summary>The classic version: an abstract class with hooks</summary>

```java id="template-before"
abstract class Report<T> {
    /** The template: the fixed skeleton of the algorithm. */
    final String render(List<T> items) {
        var sb = new StringBuilder(title()).append('\n');
        for (T item : items) {
            sb.append("  ").append(line(item)).append('\n');
        }
        return sb.append(footer(items.size())).toString();
    }

    abstract String title();                  // the hooks
    abstract String line(T item);
    String footer(int n) { return n + " items"; }
}

class PriceReport extends Report<Integer> {
    String title() { return "Prices"; }
    String line(Integer cents) { return cents / 100.0 + " EUR"; }
}
```

</details>

The steps are functions, so pass them as functions. The skeleton becomes a static generic method, and the subclass becomes a call:

```java id="template-after"
    static <T> String render(String title, Function<T, String> line,
                             List<T> items) {
        return items.stream()
                .map(item -> "  " + line.apply(item) + "\n")
                .collect(Collectors.joining("", title + "\n",
                        items.size() + " items"));
    }

    // at the call site, the hooks are just arguments:
    static String prices(List<Integer> cents) {
        return render("Prices", c -> c / 100.0 + " EUR", cents);
    }
```

`Collectors.joining` takes a delimiter, a prefix and a suffix; here the delimiter is empty, the title is the prefix and the footer is the suffix. For the prices 1250 and 99 the report is the title line, then `"  12.5 EUR"` and `"  0.99 EUR"`, then `2 items`. For an empty list `joining` still writes the prefix and the suffix, so the report is the title and `0 items`, exactly what the classic version prints. The amounts show a limit of the example rather than of the pattern: dividing by `100.0` gives a `double`, which prints 12.5 instead of 12.50. Real money code uses [BigDecimal](/dates-money-and-big-numbers) and a formatter.

The functional form has three advantages. A report needs no class, so a one-off report costs one line. The steps can vary independently, where subclasses combine them in a fixed way. And the template no longer depends on inheritance, so a class that uses it remains free to extend something else.

The classic form is still reasonable when there are many hooks with sensible defaults. The functional `render` above dropped the footer hook and always writes the count, and adding it back means one more parameter for every caller. A long list of function parameters is harder to read than an abstract class with a few overrides. The middle ground is a record whose components are functions, with a static factory that fills in the defaults.

<Quiz id="q3" />

## Observer: a list of consumers {#observer}

An **observer** registers interest in events and is called when they happen: a price display that updates when a price changes, a log that records every order, a button's click handler. The object that publishes the events is the **subject**. The classic form needs a listener interface for every kind of event, here `PriceListener` with a method `priceChanged(symbol, cents)`, and a subject `Ticker` that keeps a list of listeners with `addListener`, `removeListener` and `publish`.

<details><summary>The classic version: a listener interface and a subject</summary>

```java id="observer-before"
interface PriceListener {
    void priceChanged(String symbol, int cents);
}

class Ticker {
    private final List<PriceListener> listeners = new ArrayList<>();

    void addListener(PriceListener l) { listeners.add(l); }

    void removeListener(PriceListener l) { listeners.remove(l); }

    void publish(String symbol, int cents) {
        for (PriceListener l : listeners) {
            l.priceChanged(symbol, cents);
        }
    }
}
```

</details>

A `Consumer<T>` is a listener for any event type `T`, so one generic class serves every subject. Instead of a `remove` method, `subscribe` returns the action that undoes the subscription:

```java id="topic-after"
/** Any event type, any subscribers, and no listener interfaces. */
public final class Topic<T> {
    private final List<Consumer<? super T>> subscribers =
            new CopyOnWriteArrayList<>();

    /** Subscribes, and returns the action that unsubscribes. */
    public Runnable subscribe(Consumer<? super T> subscriber) {
        subscribers.add(subscriber);
        return () -> subscribers.remove(subscriber);
    }

    public void publish(T event) {
        subscribers.forEach(s -> s.accept(event));
    }
}
```

The wildcard in `Consumer<? super T>` lets a more general consumer subscribe: a `Consumer<Object>` that logs anything can listen to a `Topic<Price>`, which is the "consumer super" half of the [wildcard rule](/generics-in-java#pecs). The demo below publishes events of type `record Price(String symbol, int cents)`. It subscribes two consumers, a method reference that records every price in a list and a lambda that prints it. After the price 1250 it runs the printing subscriber's unsubscribe action, and then it publishes 1300:

<details><summary>The demo and its output</summary>

```java id="topic-use"
        var prices = new Topic<Price>();
        List<Price> history = new ArrayList<>();

        prices.subscribe(history::add);
        Runnable stop = prices.subscribe(p -> System.out.println(
                p.symbol() + " is now " + p.cents() / 100.0));

        prices.publish(new Price("ACME", 1250));
        stop.run();
        prices.publish(new Price("ACME", 1300));
        System.out.println(history.size() + " prices recorded");
```

```text id="topic-out"
ACME is now 12.5
2 prices recorded
```

</details>

The printing subscriber sees only the first price, so one line says the price is now 12.5. The recording subscriber stays, so 2 prices are recorded.

Returning a `Runnable` does more than save a method. With a `remove` method that takes the consumer, the natural call `prices.remove(history::add)` silently does nothing. On HotSpot, the standard JVM, each evaluation of the bound method reference `history::add` creates a new object, and lambda objects do not override `equals` (the language promises neither, as the box below explains), so the new object is not equal to the one that was added and `remove` finds nothing to remove (Figure 3). The unsubscribe action captured the exact object that was added, so it always removes the right one.

![At the top left, subscribe(history::add) creates Consumer A, and an arrow takes A into the subscriber list. At the top right, remove(history::add) creates a second object, Consumer B. Both objects point to the same history list in the middle. Under B, a note says that no element of the list equals B, so remove returns false and A stays subscribed. A note at the bottom says that subscribe returns a Runnable that holds A, and running it removes exactly A.](figures/method-ref-identity.svg)

*Figure 3. Two evaluations of the same method reference are two objects, so remove finds nothing.*

The copy-on-write list fixes a second trap. A subscriber may unsubscribe while an event is being delivered, for example a listener that wants only one event. With an `ArrayList`, removing an element during a for-each loop usually makes the next step of the iterator throw `ConcurrentModificationException`, and the subscribers after it miss the event. When the removed subscriber was the second to last, the loop instead ends early without any exception, and the last subscriber is skipped silently. A `CopyOnWriteArrayList` iterates over a snapshot and copies its array on every change, which suits a list that is read on every event and changed rarely. The program below shows both traps.

<details><summary>Both traps, in one program</summary>

```java title="UnsubscribeTrap.java"
import java.util.ArrayList;
import java.util.ConcurrentModificationException;
import java.util.List;
import java.util.concurrent.CopyOnWriteArrayList;
import java.util.function.Consumer;

public class UnsubscribeTrap {
    public static void main(String[] args) {
        List<String> history = new ArrayList<>();
        Consumer<String> first = history::add;
        Consumer<String> second = history::add;
        System.out.println("same object: " + (first == second)
                + ", equal: " + first.equals(second));

        List<Consumer<String>> listeners = new ArrayList<>();
        listeners.add(history::add);
        boolean removed = listeners.remove((Consumer<String>) history::add);
        System.out.println("removed: " + removed
                + ", still subscribed: " + listeners.size());

        System.out.println("ArrayList: " + deliver(new ArrayList<>()));
        System.out.println("CopyOnWriteArrayList: "
                + deliver(new CopyOnWriteArrayList<>()));
    }

    /** Three listeners; the first one unsubscribes itself when it is called. */
    static String deliver(List<Consumer<String>> listeners) {
        List<String> seen = new ArrayList<>();
        listeners.add(new Consumer<String>() {
            public void accept(String event) {
                seen.add("once");
                listeners.remove(this);
            }
        });
        listeners.add(event -> seen.add("log"));
        listeners.add(event -> seen.add("audit"));
        try {
            for (Consumer<String> listener : listeners) {
                listener.accept("tick");
            }
            return seen + ", listeners left: " + listeners.size();
        } catch (ConcurrentModificationException e) {
            return seen + ", then ConcurrentModificationException";
        }
    }
}
```

```text output-of="UnsubscribeTrap"
same object: false, equal: false
removed: false, still subscribed: 1
ArrayList: [once], then ConcurrentModificationException
CopyOnWriteArrayList: [once, log, audit], listeners left: 2
```

</details>

Three more properties of the pattern come up in design reviews and interviews. Delivery is synchronous: `publish` runs every subscriber on the publisher's thread, one after another, so a slow subscriber delays the rest. An exception thrown by one subscriber leaves `forEach` and the remaining subscribers miss the event, unless `publish` catches it. And a subscriber that is never unsubscribed stays reachable from the subject, together with everything it refers to; this leak is known as the lapsed listener problem. The JDK's own `java.util.Observable` class, which had none of these answers, has been deprecated since Java 9. For events that cross threads, where a fast publisher must not swamp a slow subscriber, the standard form of this pattern is the `Flow` API with backpressure, taught in [reactive programming in Java](/reactive-programming-in-java).

> [!DEEPER] Going deeper
> The Java Language Specification leaves the identity of lambda and method reference objects open: evaluating one may create a new object or return an existing one. In practice, HotSpot creates a new object every time a capturing expression is evaluated, because each captures its own values; `history::add` captures `history`. A non-capturing lambda such as `s -> s.isEmpty()` is usually one shared object per place in the source, but two such lambdas written in two places are still two different objects. Code that compares functional objects with `==` or `equals` is therefore relying on behaviour that the language does not promise. Keep the object you registered, or return a handle as `Topic` does.

<Quiz id="q4" />

## Factory: a Supplier or a constructor reference {#factory}

A **factory** creates objects without the caller naming their class. The classic form is a factory interface and a factory class per product: `ShapeFactory` with a method `create(double size)`, and `CircleFactory` and `SquareFactory` that create a `Circle` and a `Square`. A program that picks the shape by name keeps a map from names to factory objects.

A [constructor reference](/java-method-references#four-kinds) *is* a factory, so a registry of products becomes a map of references, and the factory classes disappear:

<details><summary>Before and after: factory classes, then constructor references</summary>

```java id="factory-before"
interface ShapeFactory {
    Shape create(double size);
}

class CircleFactory
        implements ShapeFactory {
    public Shape create(double s) {
        return new Shape.Circle(s);
    }
}

class SquareFactory
        implements ShapeFactory {
    public Shape create(double s) {
        return new Shape.Square(s);
    }
}
```

```java id="factory-after"
    static final Map<String,
            DoubleFunction<Shape>>
            SHAPES = Map.of(
        "circle", Shape.Circle::new,
        "square", Shape.Square::new);

    static Shape make(String kind,
                      double size) {
        return SHAPES.get(kind)
                     .apply(size);
    }
```

</details>

`Shape` here is a sealed interface with two records, `Circle(double r)` and `Square(double side)`, so `Shape.Circle::new` is a function from a `double` to a `Shape`. The type of the factory follows from the constructor's parameters: a `Supplier<T>` for no arguments, a `Function` or a primitive variant such as `DoubleFunction` for one, a `BiFunction` for two. The JDK uses this form itself. `Collectors.toCollection(TreeSet::new)` takes a supplier of the collection to fill, and `toArray(String[]::new)` takes a function from a length to an array.

One edge needs care. `SHAPES.get("triangle")` returns `null`, so `make` throws a `NullPointerException` for an unknown name. A real registry checks the lookup and throws an exception that names the bad key. A factory *class* is still the right tool when creation needs configuration or caching, or when several related products must be created to match one another, which is what the classic Abstract Factory pattern is for.

## Decorator: function composition {#decorator}

A **decorator** wraps an object to add behaviour while keeping its interface. Java's I/O library is built this way: a `BufferedReader` wraps another `Reader` and adds buffering, as [classic Java I/O](/traditional-java-io) explains. The classic form needs a base decorator class that holds the wrapped object, and a subclass per behaviour. For a text formatter with a "trim" and a "shout" behaviour, that is an interface `Formatter`, a `Plain` formatter, an abstract `FormatterDecorator`, and the two subclasses `Trimmed` and `Shouting`, used as `new Shouting(new Trimmed(new Plain()))`.

When the interface is a function, wrapping is composition:

<details><summary>Before and after: wrapper classes, then andThen</summary>

```java id="decorator-before"
interface Formatter {
    String format(String s);
}

class Plain implements Formatter {
    public String format(String s) { return s; }
}

abstract class FormatterDecorator implements Formatter {
    protected final Formatter inner;
    FormatterDecorator(Formatter inner) { this.inner = inner; }
}

class Trimmed extends FormatterDecorator {
    Trimmed(Formatter inner) { super(inner); }
    public String format(String s) { return inner.format(s).strip(); }
}

class Shouting extends FormatterDecorator {
    Shouting(Formatter inner) { super(inner); }
    public String format(String s) {
        return inner.format(s).toUpperCase() + "!";
    }
}

// usage: new Shouting(new Trimmed(new Plain())).format("  hi ")
```

```java id="decorator-after"
    static final UnaryOperator<String> TRIMMED = String::strip;
    static final UnaryOperator<String> SHOUTING =
            s -> s.toUpperCase() + "!";

    static String after(String s) {
        return TRIMMED.andThen(SHOUTING).apply(s);
    }
```

</details>

Both versions turn `"  hi "` into `"HI!"`: first the spaces go, then the text is upper-cased and gets an exclamation mark. The order of `andThen` is the order of application, which is easier to read than nested constructors that apply from the inside out. The order also changes the result: `SHOUTING.andThen(TRIMMED)` applied to the same input shouts first, giving `"  HI !"`, and then trims, giving `"HI !"` with the space still inside.

Decorators that add cross-cutting behaviour, such as logging, timing, retries or caching, are higher-order functions that take a function and return a wrapped one; [composing functions](/composing-functions#decorators) builds several. The classic form keeps its place for interfaces with many methods. `InputStream` has `read`, `skip`, `available`, `close` and more, and a `BufferedInputStream` must wrap all of them, which a single function cannot express.

<Quiz id="q5" />

## Chain of responsibility: functions that may answer {#chain}

A **chain of responsibility** passes a request along a list of handlers until one of them handles it. A help desk bot is a small example: one handler answers greetings, another answers the word "help", and anything else is unhandled. The classic form links handler objects, each with a reference to the next one. Each handler's `tryHandle` returns an answer, or `null` to mean "not mine, pass it on".

<details><summary>The classic version: a linked list of handlers</summary>

```java id="chain-before"
abstract class Handler {
    private Handler next;

    Handler then(Handler next) { this.next = next; return next; }

    String handle(String request) {
        String answer = tryHandle(request);
        if (answer != null) return answer;
        if (next != null) return next.handle(request);
        return "unhandled: " + request;
    }

    abstract String tryHandle(String request);  // null = pass it on
}

class Greeting extends Handler {
    String tryHandle(String r) {
        return r.startsWith("hello") ? "hi there" : null;
    }
}

class Help extends Handler {
    String tryHandle(String r) {
        return r.equals("help") ? "try 'hello'" : null;
    }
}
```

</details>

A handler that may or may not produce an answer is a function that returns an `Optional`. `Optional.or`, added in Java 9, tries an alternative only when the first result is empty, which is exactly "pass it on":

```java id="chain-after"
    interface Rule extends Function<String, Optional<String>> {
        /** Tries this rule, then the other one. */
        default Rule orElse(Rule other) {
            return r -> apply(r).or(() -> other.apply(r));
        }
    }

    static final Rule GREETING = r -> r.startsWith("hello")
            ? Optional.of("hi there") : Optional.empty();
    static final Rule HELP = r -> r.equals("help")
            ? Optional.of("try 'hello'") : Optional.empty();

    static final Rule CHAIN = GREETING.orElse(HELP);

    static String handle(String request) {
        return CHAIN.apply(request).orElse("unhandled: " + request);
    }
```

Two methods named `orElse` appear here, and they do different things. `Rule.orElse` is a combinator defined in the interface: it builds a new rule from two rules. In `handle`, `orElse` is the method of `Optional`, which supplies the fallback answer when every rule came back empty.

When the handlers form a list that is configured at run time, a stream finds the first answer. `Optional.stream` (also Java 9) turns each result into a stream of zero or one element, and `findFirst` stops at the first element, so the rules after the one that answered are never applied:

<details><summary>The list version and the output of both versions</summary>

```java id="chain-list"
    static String firstMatch(List<Rule> rules, String request) {
        return rules.stream()
                .flatMap(rule -> rule.apply(request).stream())
                .findFirst()
                .orElse("unhandled: " + request);
    }
```

```text id="chain-out"
hi there | hi there
try 'hello' | try 'hello'
unhandled: bye | unhandled: bye
```

</details>

The output shows the composed chain on the left and the list version on the right, for the requests "hello, world", "help" and "bye" (Figure 4).

![Three requests enter a chain of two rule boxes, GREETING then HELP, followed by a fallback box. "hello, world" is answered by GREETING with "hi there" and never reaches HELP. "help" gets an empty result from GREETING, passes on, and HELP answers "try 'hello'". "bye" gets empty results from both rules and reaches the fallback, "unhandled: bye".](figures/chain.svg)

*Figure 4. An empty Optional passes the request on; the first present answer ends the chain.*

The functional versions remove two traps of the classic one. The first is `null` as the signal for "not mine", which a handler can return by accident. The second is the mutable `next` field: `a.then(b)` followed by `b.then(a)` makes a cycle, and an unhandled request then recurses until a `StackOverflowError`. A rule built with `orElse` is immutable and refers only to rules that already existed, so it cannot form a cycle. `Optional.or` is the "alternative" operation of [the patterns behind the types](/monoids-functors-monads#glossary).

<Quiz id="q6" />

## Visitor: sealed types and pattern switch {#visitor}

The **visitor** was the classic way to add operations to a closed hierarchy without changing its classes. Every class gets an `accept(Visitor v)` method that calls "its" method on the visitor, and the visitor interface has one method per class, so each operation is a class that implements the visitor. This technique, double dispatch, uses two virtual calls, so the method that runs depends on both the visitor and the node's actual class. [Algebraic data types](/algebraic-data-types) shows a full visitor for a small expression language next to its replacement: a sealed interface of records and a `switch` with a case per record, such as the `eval` function in the [interpreter section](#interpreter) below.

The replacement keeps what made the visitor valuable. The visitor interface lists every class, so a new class breaks every visitor until it is handled; an exhaustive `switch` over a sealed type fails to compile in the same way. It removes the rest: the `accept` methods, the double dispatch, and the inability to look at a node and its children at once. A visitor sees one node at a time, while a nested record pattern such as `case Plus(Num(int a), Num(int b))` matches a whole shape in one case.

For hierarchies that you control and can seal, the visitor is obsolete. It remains where a hierarchy must stay open to classes written by others, in code that must run on Java versions before 21, and in APIs designed before pattern matching, such as the `ElementVisitor` of the annotation processing API. The trade-off between organizing operations as methods inside the classes and as functions over them is the expression problem, also explained in [algebraic data types](/algebraic-data-types).

## Builder: records and withers {#builder}

A **builder** assembles an object step by step, usually an immutable one with several optional parts. The classic form mirrors every field of the product in a mutable companion class. An HTTP call with a URL, a method that defaults to GET and a timeout that defaults to 10 seconds gets a nested `Builder` with a setter-like method per field and a `build` method, used as `HttpCall.builder(url).method("POST")`, then `.timeout(...)`, then `.build()`.

A record with a static factory for the defaults and a **wither** for each optional component covers most uses in half the code, with `equals`, `hashCode` and `toString` included. A wither returns a copy of the record with one component changed, as [immutable updates](/immutable-updates#withers) explains in depth.

<details><summary>Before and after: a builder class, then a record with withers</summary>

```java id="builder-before"
final class HttpCall {
    private final String url, method;
    private final Duration timeout;

    private HttpCall(Builder b) {
        url = b.url; method = b.method; timeout = b.timeout;
    }

    static Builder builder(String url) { return new Builder(url); }

    static final class Builder {
        private final String url;
        private String method = "GET";
        private Duration timeout = Duration.ofSeconds(10);

        private Builder(String url) {
            this.url = Objects.requireNonNull(url);
        }
        Builder method(String m) { method = m; return this; }
        Builder timeout(Duration t) { timeout = t; return this; }
        HttpCall build() { return new HttpCall(this); }
    }
}
```

```java id="builder-after"
    record Request(String url, String method, Duration timeout) {
        Request {
            Objects.requireNonNull(url);
        }

        static Request get(String url) {
            return new Request(url, "GET", Duration.ofSeconds(10));
        }

        Request withMethod(String m) {
            return new Request(url, m, timeout);
        }

        Request withTimeout(Duration t) {
            return new Request(url, method, t);
        }
    }

    // Request.get(url).withMethod("POST").withTimeout(...)
```

</details>

`Request.get(url).withMethod("POST")` followed by `.withTimeout(Duration.ofSeconds(2))` gives the same values as the builder chain with the same arguments: a POST with a timeout of 2 seconds. Every wither goes through the canonical constructor, so every step produces a valid value; a builder, by contrast, may hold an invalid state until `build` checks it. Each wither allocates a new record, which costs little for a record of a few components.

Builders remain the better choice for records with many components, where a call to the canonical constructor becomes a long list of arguments that are easy to swap. They are also better for invariants that span several components and can only be checked once all of them are set, and for construction in several stages. [Builders for records](/immutable-updates#builders) compares the two approaches in detail.

## Interpreter: an algebraic data type {#interpreter}

The **interpreter** pattern represents a small language as a class hierarchy, with an `interpret` method in every class. For arithmetic with numbers, variables and addition, that is an abstract class `Expression` with subclasses `Num`, `Var` and `Plus`, and each subclass evaluates itself in an environment that maps variable names to values.

The functional form separates the language, a sealed interface of records, from what you do with it, a function per operation:

<details><summary>Before and after: an interpret method per class, then one function</summary>

```java id="interpreter-before"
abstract class Expression {
    abstract int interpret(Map<String, Integer> env);
}

class Num extends Expression {
    private final int value;
    Num(int value) { this.value = value; }
    int interpret(Map<String, Integer> env) { return value; }
}

class Var extends Expression {
    private final String name;
    Var(String name) { this.name = name; }
    int interpret(Map<String, Integer> env) { return env.get(name); }
}

class Plus extends Expression {
    private final Expression left, right;
    Plus(Expression l, Expression r) { left = l; right = r; }
    int interpret(Map<String, Integer> env) {
        return left.interpret(env) + right.interpret(env);
    }
}
```

```java id="interpreter-after"
    sealed interface Expr {
        record Num(int value) implements Expr { }
        record Var(String name) implements Expr { }
        record Plus(Expr left, Expr right) implements Expr { }
    }

    static int eval(Expr e, Map<String, Integer> env) {
        return switch (e) {
            case Expr.Num(int v) -> v;
            case Expr.Var(String name) -> env.get(name);
            case Expr.Plus(Expr l, Expr r) ->
                    eval(l, env) + eval(r, env);
        };
    }
```

</details>

The expression $2 + x$ is a `Plus` whose left side is `Num(2)` and whose right side is `Var("x")`, and in an environment where $x = 5$ both versions give $2 + 5 = 7$. In both, an unbound variable makes `env.get` return `null`, and unboxing that `null` to an `int` throws a `NullPointerException`; a real interpreter reports the missing name instead.

This is the expression problem again. Languages gain operations (evaluating, printing, simplifying, type checking) much more often than they gain node types, and that is the case where functions win: a new operation is one new function, and the classes do not change. [Interpreter over a sealed AST](/interpreter-over-a-sealed-ast) builds a complete interpreter in this style, with an optimizer and a type checker.

## Execute around: lending a resource {#execute-around}

Some patterns come from functional programming rather than being replaced by it. **Execute around**, also called the **loan pattern**, handles code that must always be surrounded by the same set-up and tear-down. Without it, every use repeats the ceremony: a method that counts users and a method that counts orders each open a connection, query it inside `try`, and close it in `finally`.

With it, a higher-order method owns the ceremony and lends the resource to a function for the duration of the call:

```java id="around-after"
    /** Opens, lends the connection to the body, and always closes. */
    static <R> R withConnection(String name,
                                Function<Connection, R> body) {
        Connection c = new Connection(name);
        try {
            return body.apply(c);
        } finally {
            c.close();
        }
    }
```

The `Connection` in the program is a small stand-in that prints "open" when it is created and "close" when it is closed, and whose `query` throws an `IllegalArgumentException` for a blank query. The program runs the repetitive `countUsers` once, then the orders query through `withConnection`, then a blank query that fails.

<details><summary>The repetitive version, the calls, and the output</summary>

```java id="around-before"
    static String countUsers() {
        Connection c = new Connection("db");
        try {
            return c.query("count users");
        } finally {
            c.close();
        }
    }

    static String countOrders() {
        Connection c = new Connection("db");
        try {
            return c.query("count orders");
        } finally {
            c.close();
        }
    }
```

```java id="around-use"
        String orders =
                withConnection("db", c -> c.query("count orders"));
        System.out.println(orders);
        try {
            withConnection("db", c -> c.query(" "));
        } catch (IllegalArgumentException e) {
            System.out.println("failed: " + e.getMessage());
        }
```

```text id="around-out"
open db
close db
db answers count users
open db
close db
db answers count orders
open db
close db
failed: empty query
```

</details>

In every case the connection is closed before the answer is printed, and it is closed even when the body throws: the last call prints "close db" before "failed: empty query". The caller cannot forget to close the connection, because it never opens it.

[Try-with-resources](/java-exception-handling#try-with-resources) also guarantees the close, but only for `AutoCloseable` objects, and the caller still creates the resource and could keep it after the block. Execute-around also fits ceremonies that are not about closing: a transaction that commits or rolls back, a lock that must be released, a timer, a retry loop. `ScopedValue.where(key, value).run(task)`, final in Java 25, has the same shape, as [scoped values](/scoped-values#binding) shows.

The loan has two leaks to watch for. A body can still store the connection in a field or return it, and whoever uses it later finds it closed. More subtly, a body that returns a lazy value, such as a `Stream` over the rows of the connection, escapes the loan: the stream runs only after `withConnection` has returned and closed the connection. Consume the stream inside the body and return the collected result.

<Quiz id="q7" />

## Singleton: an enum, or a holder {#singleton}

A **singleton** is a class with exactly one instance. The classic lazy and thread-safe form is double-checked locking, the idiom behind the memoizing `Lazy` of [laziness and memoization](/laziness-and-memoization#memoizing-supplier): read the field without a lock, and only if it is `null`, lock and check again before creating the instance.

<details><summary>Double-checked locking, and its two replacements</summary>

```java id="singleton-before"
final class Config {
    private static volatile Config instance;

    final Map<String, String> values = Map.of("mode", "prod");

    private Config() { }

    static Config get() {
        Config c = instance;              // one volatile read
        if (c == null) {
            synchronized (Config.class) {
                c = instance;             // check again, locked
                if (c == null) {
                    c = new Config();
                    instance = c;
                }
            }
        }
        return c;
    }
}
```

```java id="singleton-after"
    enum Settings {
        INSTANCE;

        final Map<String, String> values = Map.of("mode", "prod");
    }

    // or, if creation is expensive and must be lazy: the holder idiom
    static Map<String, String> values() {
        return Holder.VALUES;         // loads Holder on first call
    }

    private static final class Holder {
        static final Map<String, String> VALUES = load();

        private static Map<String, String> load() {
            return Map.of("mode", "prod");
        }
    }
```

</details>

For an object with ordinary fields, double-checked locking is correct only because `instance` is `volatile`. Without it, the write of the reference may become visible to another thread before the writes made by the constructor, so that thread can see a non-null `instance` whose fields are still unset, and it skips the lock that would have made it wait. The `volatile` write publishes the finished object safely, a guarantee that holds since the Java memory model was revised in Java 5 ([the threads chapter](/introduction-to-multithreading-in-java#volatile) explains happens-before). The local variable `c` makes the common path cost a single `volatile` read.

There are simpler answers. An `enum` with one constant is created once, thread-safely, during class initialization, and it stays single through serialization and reflection, both of which can make a second instance of a classic singleton; [the enum singleton](/java-enums#singleton) shows all three effects. The enum is lazy as well: its constant is created when the enum class is first used, typically at the first read of `Settings.INSTANCE`. The **holder idiom** is for a class that cannot be an enum, or for one whose other static members are used earlier and would otherwise trigger the creation. It gets the same guarantee from the rule that a class is initialized on its first use, under a lock that the JVM itself takes: `Holder` is initialized only when `values()` first reads `Holder.VALUES`. [Laziness and memoization](/laziness-and-memoization#holder) shows the holder idiom at work.

Better still, question the singleton. A single instance that is created once at start-up and passed as a parameter, or a pure function that needs no instance at all, is easier to test than a global that every class reaches for.

> [!DEEPER] Going deeper
> Before Java 5, double-checked locking was broken even with `volatile`, because the old memory model allowed a `volatile` write to be reordered with the ordinary writes before it. The revised model (JSR 133) gave a `volatile` write the release semantics the idiom needs: everything the creating thread wrote before `instance = c` is visible to a thread that reads `instance` and sees the new object. Final fields have a guarantee of their own: a thread that sees a reference to a properly constructed object also sees the values of its `final` fields, with or without `volatile`. Double-checked locking over an object whose fields are all `final` therefore works without `volatile`, but the argument is subtle enough that the `volatile` version, or better the holder idiom, is the one to write. The holder idiom avoids the whole question, because class initialization already includes the necessary locking.

<Quiz id="q8" />

## Patterns that remain {#remaining}

Not every pattern was a workaround. Several solve problems of structure that functions do not change, and some become easier to write without changing their nature:

| Pattern | In functional Java |
|---|---|
| Adapter | Unchanged in purpose; a method reference is often the whole adapter ([adapting interfaces](/java-functional-interfaces#adapting)). |
| Facade | Unchanged: a simple interface in front of a complex subsystem. |
| Proxy | Unchanged; the `InvocationHandler` of a dynamic proxy is a functional interface, so it can be a lambda. |
| Composite | A recursive algebraic data type, such as a tree of records like the [`FileTree`](/recursion-folds-and-trampolines#recursive-data) of files and directories. |
| State | A sum type of states and a transition function, or one record type per state. |
| Iterator | Streams and spliterators; rarely written by hand ([build your own lazy sequence](/build-your-own-lazy-sequence)). |
| Memento | A record of immutable values is a ready-made snapshot; records are only shallowly immutable, so copy mutable components (for example with `List.copyOf`) in the compact constructor. |
| Flyweight | Unchanged; immutable values are safe to share, and records make sharing easier to reason about. |
| Mediator | Unchanged, though often built from consumers like `Topic`. |

The general rule behind the whole chapter follows from Figure 1. When a pattern's classes exist only to carry one method, replace them with a function. When they exist only to list a closed set of cases, replace them with a sealed type and a `switch`. When they carry real state, identity or a protocol of several methods, keep the objects, and keep the pattern's name either way, because it tells the next reader what the code is for.

## A last exercise: timing and caching {#exercise}

Suppose you have two decorators written as higher-order functions, like the ones in [composing functions](/composing-functions#decorators): `timed(f)`, which returns a function that measures and logs how long each call to `f` takes, and `cached(f)`, which returns a function that remembers results by argument, as in [memoizing a function](/laziness-and-memoization#memoizing-function). Both can wrap the same slow function `f`, as `cached(timed(f))` or as `timed(cached(f))`. What does each order measure, and which one is right?

> [!SOLUTION] Show solution
> 1. In `cached(timed(f))` the cache is outside. A call whose result is cached returns from the cache and never reaches the timer, so only the real computations are timed. The log shows how long `f` takes, which is what you want when tuning `f` itself.
> 2. In `timed(cached(f))` the timer is outside, so every call is timed, cache hits included. The log shows what callers actually wait, which is what you want when measuring the effect of the cache.
> 3. Neither order is wrong; they answer different questions. The order of wrapping is the order of application from the outside in, so choose it by asking which behaviour should see every call. The same reasoning applies to logging and retries: a retry outside a cache retries lookups, and a retry inside it retries only computations.
