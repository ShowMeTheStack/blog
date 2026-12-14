---
title: "Exceptions: try, catch, finally, throws and try-with-resources"
slug: "java-exception-handling"
date: "2024-12-18T05:03:26.536Z"
updated: "2026-12-14"
description: "How Java reports and handles errors at run time: the Throwable hierarchy, checked and unchecked exceptions, try, catch and finally, custom and chained exceptions, stack traces, try-with-resources with suppressed exceptions, and the traps that interviewers like to ask about."
tags: [java, exceptions, exception-handling, try-catch-finally, try-with-resources, checked-exceptions, stack-traces]
series: "Java"
series_order: 12
teaches: [throwable-error-exception-hierarchy, checked-vs-unchecked, try-catch-finally, catch-ordering-compile-rule, multi-catch, throw-and-throws, custom-exceptions, exception-chaining-cause, try-with-resources, suppressed-exceptions, finally-overriding-return-or-throw, stack-traces, helpful-null-pointer-messages, exception-design-guidelines]
mentions: [wrapper-classes-and-autoboxing, static-initializer-blocks, class-initialization-timing, class-initialization-failures, method-overriding-rules, recursion-in-java, interfaces-default-static-private-methods, result-type, checked-exceptions-in-lambdas, junit-first-test]
prerequisites: [introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes, java-interfaces-and-abstract-classes, packages-nested-classes-and-access-control-in-java]
merged_from: [java-exception-handling]
---

A C function reports failure through its return value. `fopen` returns `NULL`, `scanf` returns how many items it read, and many system calls return `-1` and leave a code in `errno`. Nothing forces the caller to look, so a forgotten check lets the program carry on with bad data, and every caller that cannot deal with the failure has to pass the code up by hand. The [C chapter on input and output](/inputouput-in-c) shows what that looks like in practice.

Java reports failure with an **exception**: an object that describes what went wrong. When a method throws one, the method stops at that point, and so does each caller in turn, until some caller has a handler for that kind of exception. The normal path of the code is written once, without a check after every call, and the handling code sits where the program can actually do something about the problem. If no method handles the exception, the thread ends and the JVM prints a stack trace. Ignoring an error therefore takes a deliberate decision.

This chapter uses classes, inheritance and interfaces from the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes) and the [interfaces chapter](/java-interfaces-and-abstract-classes), since exceptions are ordinary classes arranged in a hierarchy.

## try, catch and finally {#try-catch-finally}

A `try` block holds code that may throw. Each `catch` clause after it names an exception type and the code to run when an exception of that type, or of a subclass, comes out of the `try` block. A `finally` block holds code that runs when the `try` statement ends, however it ends. A `try` needs at least one `catch` or a `finally` (or a resource, as shown [later](#try-with-resources)); a bare `try { ... }` does not compile.

The program below is a small lending desk. `checkout` parses the number of copies a member wants and looks up the member's fine. `Integer.parseInt` throws a `NumberFormatException` for text that is not a number, and `fineFor` has a bug: for an unknown member it returns `null`, and assigning `null` to an `int` throws a `NullPointerException` when Java tries to unbox it. The `catch` clause handles only the first of these.

```java title="LoanDesk.java"
public class LoanDesk {
    static Integer fineFor(String member) {
        if (member.equals("asha")) return 0;
        if (member.equals("ravi")) return 40;
        return null;                         // unknown member: a bug
    }

    static void checkout(String member, String copies) {
        try {
            int count = Integer.parseInt(copies);
            int fine = fineFor(member);      // unboxing a null throws
            System.out.println(member + " borrows " + count + ", fine " + fine);
        } catch (NumberFormatException e) {
            System.out.println("bad count: " + e.getMessage());
        } finally {
            System.out.println("desk ready");
        }
    }

    public static void main(String[] args) {
        checkout("asha", "2");
        checkout("ravi", "two");
        checkout("zoe", "1");
        System.out.println("closing time");
    }
}
```

Compiled and run in a terminal, it prints:

```console id="loandesk-out"
$ javac LoanDesk.java
$ java LoanDesk
asha borrows 2, fine 0
desk ready
bad count: For input string: "two"
desk ready
desk ready
Exception in thread "main" java.lang.NullPointerException: Cannot invoke "java.lang.Integer.intValue()" because the return value of "LoanDesk.fineFor(String)" is null
	at LoanDesk.checkout(LoanDesk.java:11)
	at LoanDesk.main(LoanDesk.java:23)
```

The three calls take the three possible paths through a `try` statement, drawn in Figure 1.

- **No exception.** For asha the whole `try` block runs, the `catch` clause is skipped, and `finally` runs.
- **Caught.** For ravi, `parseInt` throws. The rest of the `try` block is skipped, so the fine is never looked up. The exception is a `NumberFormatException`, so the `catch` clause runs, then `finally`, and `checkout` returns normally. The program goes on.
- **Not caught.** For zoe, the `NullPointerException` matches no `catch` clause. The `finally` block still runs and prints `desk ready`, and then the exception leaves `checkout`. The call in `main` is not inside any `try`, so it leaves `main` too, the thread dies, and `closing time` is never printed.

![Three paths through a try statement. On the left, no exception: the try block runs to its end, the catch is skipped, finally runs and execution continues after the statement. In the middle, an exception that matches the catch: the rest of the try block is skipped, the catch runs, then finally, then execution continues. On the right, an exception that matches no catch: the rest of the try block is skipped, finally runs, and the exception continues to the caller.](figures/try-paths.svg)

*Figure 1. The three ways a try statement can end. Finally runs on all three paths.*

A `catch` clause matches when the thrown object is an instance of the named type, in the sense of `instanceof`. The clauses are tried from top to bottom and only the first match runs. Inside the clause, the parameter `e` refers to the exception object: `e.getMessage()` gives the message the code that threw it supplied, and printing `e` itself gives the class name followed by the message.

## Reading a stack trace {#stack-traces}

When an exception leaves `main`, the JVM's default handler prints the thread name, the exception and the **stack trace**: the chain of method calls that were active when the exception was created, innermost first. Each line names a method and the file and line where that method was executing. The trace above says the exception was created in `checkout` at line 11 of `LoanDesk.java`, the line that unboxes the fine, and that `checkout` had been called from `main` at line 23, the call for zoe. Reading a trace means finding the first line that belongs to your own code; lines that start with `java.base/` are inside the JDK and are rarely where the bug is.

Throwing an exception unwinds the stack. The JVM looks for a matching handler in the method that threw it, and if there is none, it discards that method's frame, runs any `finally` blocks it passes on the way, and looks in the caller. The stack trace is recorded when the exception object is created, so it still shows the frames that the search later discarded.

The first line of the trace also explains the cause. Since Java SE 14, the JVM can describe exactly which reference was `null`, and since Java SE 15 it does so by default. Here it says that the code tried to call `intValue()` on an `Integer` and that the `Integer` was the return value of `fineFor`. That call to `intValue()` does not appear in the source: it is the unboxing the compiler inserted for `int fine = fineFor(member)`. Unboxing a `null` wrapper is one of the most common sources of a `NullPointerException` in code that mixes `int` and `Integer`; the [chapter on primitive types](/basics-of-java-for-c-programmers) covers wrappers and autoboxing.

> [!DEEPER] Going deeper
>
> The helpful message names a local variable only when the class file contains local variable names, which `javac` writes only with the `-g` flag. Compiled without it, a local appears as `"<localN>"`, where N is its slot number, and a field or array element reached through that local shows the slot too, as in `"<local1>.title"` or `"<local2>[1]"`. Static fields and method return values are always named. Build tools usually compile with `-g`, so in an IDE the message shows the variable's name.
>
> A `StackOverflowError` from runaway [recursion](/java-control-flow-and-methods) has a trace in which the same line repeats, once per frame, because every frame was executing the same recursive call. The JVM prints at most a fixed number of frames, so a very deep trace is cut off.

<Quiz id="q1" />

## The exception class hierarchy {#hierarchy}

Only objects of class `Throwable` or one of its subclasses can be thrown or caught. `Throwable` holds what every exception carries: a message, an optional cause, the stack trace, and the list of suppressed exceptions that [try-with-resources](#try-with-resources) fills in. It has two direct subclasses, drawn in Figure 2.

![A class tree. Throwable at the top has two children, Error and Exception. Under Error are OutOfMemoryError, StackOverflowError and ExceptionInInitializerError, with their intermediate superclasses left out. Exception has the children IOException, a custom CatalogException and RuntimeException. IOException has the child FileNotFoundException. RuntimeException has the children NullPointerException, ArithmeticException, IllegalArgumentException and IllegalStateException, and IllegalArgumentException has the child NumberFormatException. Error, RuntimeException and everything below them are drawn as unchecked; Throwable, Exception, IOException, FileNotFoundException and CatalogException are drawn as checked.](figures/hierarchy.svg)

*Figure 2. Part of the Throwable hierarchy. Unchecked types have a dashed outline. Under Error, intermediate classes are left out: OutOfMemoryError and StackOverflowError extend VirtualMachineError, and ExceptionInInitializerError extends LinkageError.*

- **`Error`** describes a problem with the JVM or its environment that an ordinary program cannot fix: the heap is full (`OutOfMemoryError`), the stack is full (`StackOverflowError`), or a class could not be initialized (`ExceptionInInitializerError`, [below](#static-init)). Programs normally let errors end the thread.
- **`Exception`** describes a condition that a program may want to handle: a missing file, a malformed line of input, a broken network connection.
- **`RuntimeException`**, a subclass of `Exception`, describes conditions that usually mean a bug in the calling code: dereferencing `null`, an index outside an array, dividing an integer by zero, passing an argument a method does not accept.

Because a `catch` clause matches subclasses too, the place of a type in this tree decides what a clause catches. `catch (Exception e)` catches every `RuntimeException` but no `Error`, so it cannot catch an `OutOfMemoryError`; only a clause for `Throwable`, `Error`, `VirtualMachineError` or `OutOfMemoryError` itself can.

## Checked and unchecked exceptions {#checked}

Java divides throwables into two groups, and the compiler treats them differently.

- **Unchecked**: `RuntimeException`, `Error` and all their subclasses.
- **Checked**: every other throwable, which in practice means `Exception` and its subclasses outside `RuntimeException`, such as `IOException`.

> [!DEFINITION] The catch-or-declare rule
> If a statement can throw a checked exception, the compiler requires that the enclosing code either catches it, with a `catch` clause for that type or a supertype, or declares it, by listing that type or a supertype in the method's `throws` clause. Code that does neither does not compile. Unchecked exceptions are exempt from the rule.

The constructor `new FileReader(name)` is declared as `throws FileNotFoundException`, a subclass of `IOException`. A method that calls it without a `try` and without a `throws` clause is rejected with "unreported exception FileNotFoundException; must be caught or declared to be thrown". A call to `Integer.parseInt` compiles anywhere, although it can throw too, because `NumberFormatException` is unchecked.

<details><summary>Full program (does not compile)</summary>

```java title="CheckedRule.java"
import java.io.FileReader;

public class CheckedRule {
    static int copiesOf(String count) {
        return Integer.parseInt(count);      // may throw NumberFormatException
    }

    public static void main(String[] args) {
        System.out.println(copiesOf("3"));
        FileReader reader = new FileReader("catalog.csv");
    }
}
```

</details>

There are three ways to satisfy the rule. The method can catch the exception and recover, for example by using a default catalog. It can add `throws FileNotFoundException` (or `throws IOException`) to its own header, which moves the same obligation to every caller. Or it can catch the checked exception and throw a different one that fits its own interface better, a technique shown [below](#custom). A method that can throw two checked exceptions may also handle one and declare the other.

| | Checked | Unchecked |
|---|---|---|
| Classes | `Exception` and subclasses, minus `RuntimeException` | `RuntimeException`, `Error` and subclasses |
| Compiler | must be caught or declared | no requirement |
| Typical cause | the outside world: files, network, bad input data | a bug, or a broken JVM |
| Examples | `IOException`, `SQLException` | `NullPointerException`, `IllegalArgumentException` |

The usual design advice follows from the last two rows. Use a checked exception when a correct caller can still meet the condition and can reasonably recover, such as a file that may be missing. Use an unchecked exception for a broken precondition, which the caller should fix in its code rather than handle at run time. The rule also limits overriding: an overriding method may not declare checked exceptions broader than the method it overrides, as the [inheritance chapter](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes) explains. Checked exceptions also fit badly with lambdas, a problem with its own chapter, [checked exceptions and lambdas](/checked-exceptions-and-lambdas).

<Quiz id="q2" />

## Catch order and multi-catch {#catch-order}

Since the first matching clause wins, a clause for a supertype placed before a clause for its subtype would take every exception the second clause could ever see. The compiler treats that as an error. In the program below, `catch (Exception e)` already handles every `NumberFormatException`, so `javac` reports "exception NumberFormatException has already been caught" at the second clause, and the program does not compile. The fix is to put the more specific type first.

<details><summary>Full program (does not compile)</summary>

```java title="CatchOrder.java"
public class CatchOrder {
    public static void main(String[] args) {
        try {
            System.out.println(Integer.parseInt("two"));
        } catch (Exception e) {
            System.out.println("something failed");
        } catch (NumberFormatException e) {
            System.out.println("bad number");
        }
    }
}
```

</details>

The compiler checks catch clauses in one more way. A clause for a checked exception that the `try` block cannot throw is also an error: catching `IOException` around a call to `parseInt` gives "exception IOException is never thrown in body of corresponding try statement". Clauses for `Exception` and `Throwable` are always allowed, because those types include unchecked exceptions, which any code may throw.

<details><summary>Full program (does not compile)</summary>

```java title="NeverThrown.java"
import java.io.IOException;

public class NeverThrown {
    public static void main(String[] args) {
        try {
            System.out.println(Integer.parseInt("3"));
        } catch (IOException e) {
            System.out.println("cannot happen");
        }
    }
}
```

</details>

Since Java SE 7, one clause can catch several unrelated types, separated by `|`. A clause that lists `IOException | NumberFormatException` before its parameter `e` runs the same code for both. Inside it, the static type of `e` is the closest common supertype, here `Exception`, and `e` is implicitly `final`, so it cannot be reassigned. The alternatives must not be subclasses of one another. A clause that lists `NumberFormatException` and `IllegalArgumentException` together is rejected with "Alternatives in a multi-catch statement cannot be related by subclassing", because the first type is already covered by the second.

<details><summary>Full program (does not compile)</summary>

```java title="MultiCatchRelated.java"
public class MultiCatchRelated {
    public static void main(String[] args) {
        try {
            System.out.println(Integer.parseInt("two"));
        } catch (NumberFormatException | IllegalArgumentException e) {
            System.out.println("bad argument");
        }
    }
}
```

</details>

A clause like `catch (Exception e)` compiles anywhere, which makes it tempting. It catches every bug that throws a `RuntimeException` along with the one failure the author had in mind. If the clause then prints a generic message and carries on, a `NullPointerException` from a typo becomes a quiet wrong answer. Catch the specific types you can handle; a broad clause belongs only at the outermost layer of a program, where its job is to log the failure and keep a server or a user interface alive.

<Quiz id="q3" />

## throw, throws and your own exceptions {#custom}

The `throw` statement throws an exception object, as in `throw new IllegalStateException()`. It is a statement, executed at run time, and it ends the current block just as an exception from a called method would. The `throws` clause is part of a method's header: `throws CatalogException` after the parameter list of `parseCopies` below tells callers and the compiler which checked exceptions may come out of the method. A method may also list unchecked exceptions in its `throws` clause as documentation, but the compiler ignores them.

You define an exception type by extending `Exception` for a checked exception or `RuntimeException` for an unchecked one. A useful exception class has constructors that pass a message and a cause to the superclass, since `Throwable` already stores both. It can also carry fields with data for the handler, such as the catalog number that failed.

The **cause** links one exception to another. When a method catches a low-level exception and throws a higher-level one, it passes the original as the cause, so the information is kept. The program below reads the number of copies from a catalog line of the form number, title, copies. The low-level failure is a `NumberFormatException`; the caller, however, wants to know which catalog line was bad, so `parseCopies` throws a checked `CatalogException` with the line in its message and the parsing failure as its cause.

```java title="Catalog.java"
class CatalogException extends Exception {
    CatalogException(String message, Throwable cause) {
        super(message, cause);
    }
}

public class Catalog {
    static int parseCopies(String line) throws CatalogException {
        String[] fields = line.split(",");
        try {
            return Integer.parseInt(fields[2]);
        } catch (NumberFormatException e) {
            throw new CatalogException("bad catalog line: " + line, e);
        }
    }

    public static void main(String[] args) {
        try {
            System.out.println(parseCopies("101,Dune,3"));
            System.out.println(parseCopies("102,Emma,two"));
        } catch (CatalogException e) {
            e.printStackTrace(System.out);
        }
    }
}
```

```text output-of="Catalog"
3
CatalogException: bad catalog line: 102,Emma,two
	at Catalog.parseCopies(Catalog.java:13)
	at Catalog.main(Catalog.java:20)
Caused by: java.lang.NumberFormatException: For input string: "two"
	at java.base/java.lang.NumberFormatException.forInputString(NumberFormatException.java:67)
	at java.base/java.lang.Integer.parseInt(Integer.java:565)
	at java.base/java.lang.Integer.parseInt(Integer.java:662)
	at Catalog.parseCopies(Catalog.java:11)
	... 1 more
```

`printStackTrace` prints the whole chain. The outer exception comes first, then each cause after `Caused by:`. A cause's trace shares its outer frames with the trace above it, so Java prints only the frames that differ and then `... 1 more` for the shared frame, here `Catalog.main`. The line numbers inside `Integer.java` depend on the exact JDK build. In a real program the catch clause in `main` would report the problem to the user; printing the trace here shows the chain.

Building the new exception from `e.getMessage()` alone, without passing `e` itself, would keep the text of the message but lose the cause, its type and its stack trace, which is often the only record of where the failure began. Pass the caught exception as the cause whenever you translate one exception into another. This translation is how a layer keeps its interface clean: a catalog class should throw `CatalogException`, and its callers need not know whether the catalog came from a file, a database or a parser.

A `catch` clause may also rethrow the exception it caught with `throw e;`, after logging it or cleaning up. A `try` inside another `try` is fine too: an exception that the inner statement does not handle, or rethrows, goes on to the outer statement's clauses.

> [!DEEPER] Going deeper
>
> Since Java SE 7, the compiler rethrows precisely. If a clause catches a broad type such as `Exception` but its parameter is never reassigned, `throw e;` is treated as throwing only the checked exceptions the `try` block can actually throw, so the method's `throws` clause can list those narrower types. A method that only logs and rethrows therefore does not have to declare `throws Exception`.
>
> `Throwable` also has `getCause()`, `initCause()` for exception classes without a cause constructor, and `getStackTrace()`, which returns the frames as objects. Creating an exception records the whole stack, which makes exceptions expensive enough that using them for ordinary control flow, such as ending a loop, is a known performance mistake.

<Quiz id="q4" />

## When finally changes the outcome {#finally-traps}

A `finally` block runs after the `try` block or a `catch` clause has decided how the statement ends, whether by finishing, returning a value or throwing. Usually it then lets that outcome stand. If the `finally` block itself returns or throws, though, its own outcome replaces the earlier one.

**Problem.** What does each of these three methods return or throw?

```java id="finally-traps-key"
public class FinallyTraps {
    static int returnInFinally() {
        try {
            return 1;
        } finally {
            return 2;
        }
    }

    static int changeAfterReturn() {
        int copies = 5;
        try {
            return copies;
        } finally {
            copies = 99;
        }
    }

    static void throwInFinally() {
        try {
            throw new IllegalStateException("from try");
        } finally {
            throw new IllegalArgumentException("from finally");
        }
    }
```

> [!SOLUTION] Show solution
>
> 1. In `returnInFinally`, the `return 1` decides the outcome, then `finally` runs and its `return 2` replaces it. The method returns 2.
> 2. In `changeAfterReturn`, `return copies` evaluates `copies` and saves the value 5 before `finally` runs. Assigning 99 to the local variable afterwards cannot change a value that was already saved, so the method returns 5.
> 3. In `throwInFinally`, the `IllegalStateException` is on its way out when `finally` throws an `IllegalArgumentException`. The new exception replaces the old one, which is gone: the caller catches the one from `finally`, and its list of suppressed exceptions is empty.
>
> The full program prints:
>
> ```text output-of="FinallyTraps"
> 2
> 5
> from finally, suppressed 0
> due today
> ```
>
> The last line comes from a fourth method in the full program, which returns a `StringBuilder` holding the word due and appends the word today to it in `finally`. The saved return value is a reference, so `finally` cannot make the method return a different object, but it can still change the object that reference points to.

<details><summary>Full program</summary>

```java title="FinallyTraps.java"
public class FinallyTraps {
    static int returnInFinally() {
        try {
            return 1;
        } finally {
            return 2;
        }
    }

    static int changeAfterReturn() {
        int copies = 5;
        try {
            return copies;
        } finally {
            copies = 99;
        }
    }

    static void throwInFinally() {
        try {
            throw new IllegalStateException("from try");
        } finally {
            throw new IllegalArgumentException("from finally");
        }
    }

    static StringBuilder appendAfterReturn() {
        StringBuilder note = new StringBuilder("due");
        try {
            return note;
        } finally {
            note.append(" today");
        }
    }

    public static void main(String[] args) {
        System.out.println(returnInFinally());
        System.out.println(changeAfterReturn());
        try {
            throwInFinally();
        } catch (RuntimeException e) {
            System.out.println(e.getMessage() + ", suppressed " + e.getSuppressed().length);
        }
        System.out.println(appendAfterReturn());
    }
}
```

</details>

A `return` in `finally` is worse than the first method suggests: it also discards an exception. If the `try` block throws and `finally` returns, the method returns normally and the exception disappears without a trace. The compiler accepts both forms; `javac -Xlint:finally` warns that the "finally clause cannot complete normally". Keep `finally` for cleanup, and make sure the cleanup itself cannot throw, or catch what it throws.

**When finally does not run.** The usual statement that `finally` always runs needs three exceptions. `System.exit` stops the JVM inside the `try` block, so the `finally` block never starts. A JVM that is killed by the operating system, crashes or loses power runs nothing more. And a `try` block that never finishes, because it loops forever or waits forever, never reaches its `finally`.

<details><summary>Full program</summary>

```java title="ExitSkipsFinally.java"
public class ExitSkipsFinally {
    public static void main(String[] args) {
        try {
            System.out.println("in try");
            System.exit(0);
        } finally {
            System.out.println("in finally");
        }
    }
}
```

```text output-of="ExitSkipsFinally.java"
in try
```

</details>

<Quiz id="q5" />

## try-with-resources {#try-with-resources}

Files, sockets and database connections hold resources of the operating system and must be closed even when the code that uses them fails. Before Java SE 7 that took a `finally` block with a `null` check and a second `try` around `close()`, because `close()` can throw as well. The pattern was long, and it had a subtle fault: an exception from `close()` in `finally` replaced the exception that had made the body fail, exactly as in `throwInFinally` above.

The **try-with-resources** statement does this work. Resources are declared in parentheses after `try`, separated by semicolons; each must implement the interface `AutoCloseable`, whose one method is `void close() throws Exception`. (`java.io.Closeable`, which the I/O classes implement, is a subinterface whose `close` throws only `IOException`.) When the block ends, normally or by an exception, the resources that were opened are closed automatically, in the reverse order of their declaration. Since Java SE 9, an existing variable can be named in the parentheses, as in `try (ledger) { ... }`, provided it is `final` or effectively final.

The program below uses a small `Resource` class that prints `open` in its constructor and `close` in `close()`; the resource named ledger also throws an `IllegalStateException` from `close()`. The body of the statement throws an `IllegalArgumentException`.

```java id="resources-key"
public class Resources {
    public static void main(String[] args) {
        try (Resource catalog = new Resource("catalog", false);
             Resource ledger = new Resource("ledger", true)) {
            System.out.println("working");
            throw new IllegalArgumentException("body failed");
        } catch (IllegalArgumentException e) {
            System.out.println("caught " + e.getMessage());
            for (Throwable s : e.getSuppressed()) {
                System.out.println("suppressed " + s.getMessage());
            }
        } finally {
            System.out.println("finally");
        }
    }
}
```

```text output-of="Resources"
open catalog
open ledger
working
close ledger
close catalog
caught body failed
suppressed close failed: ledger
finally
```

<details><summary>Full program</summary>

```java title="Resources.java"
class Resource implements AutoCloseable {
    private final String name;
    private final boolean failOnClose;

    Resource(String name, boolean failOnClose) {
        this.name = name;
        this.failOnClose = failOnClose;
        System.out.println("open " + name);
    }

    @Override
    public void close() {
        System.out.println("close " + name);
        if (failOnClose) {
            throw new IllegalStateException("close failed: " + name);
        }
    }
}

public class Resources {
    public static void main(String[] args) {
        try (Resource catalog = new Resource("catalog", false);
             Resource ledger = new Resource("ledger", true)) {
            System.out.println("working");
            throw new IllegalArgumentException("body failed");
        } catch (IllegalArgumentException e) {
            System.out.println("caught " + e.getMessage());
            for (Throwable s : e.getSuppressed()) {
                System.out.println("suppressed " + s.getMessage());
            }
        } finally {
            System.out.println("finally");
        }
    }
}
```

</details>

Three rules can be read off the output, and Figure 3 shows them on a timeline.

- The ledger, declared last, is closed first, and the catalog is still closed after the ledger's `close()` has thrown.
- Both resources are closed before the `catch` clause and the `finally` block run, so a handler never sees an open resource.
- The exception from the body is the one that propagates. The exception from `close()` is attached to it as a **suppressed exception**, and `getSuppressed()` returns it. Nothing is lost, and the primary failure stays in front.

![A timeline from left to right. Open catalog, open ledger, then the body prints working and throws IllegalArgumentException "body failed", which becomes the primary exception. Close ledger throws IllegalStateException "close failed: ledger", which is attached to the primary exception as suppressed. Close catalog succeeds. The catch clause receives the primary exception with one suppressed exception, and then finally runs.](figures/twr-timeline.svg)

*Figure 3. The order of events in the Resources program. The close failure is attached to the body's exception instead of replacing it.*

If the body finishes normally and a `close()` throws, that exception becomes the primary one and propagates. If a resource's constructor throws, the resources declared before it are closed, and the block never runs. The method `addSuppressed` that try-with-resources uses is public, so your own cleanup code can attach secondary failures in the same way.

**What it compiles to.** For one resource, the compiler generates code equivalent to the following. It runs the body, saves any exception it throws as the primary exception, and in `finally` closes the resource, attaching a failure of `close()` to the primary exception if there is one. The generated code for several resources nests one such block per resource, which produces the reverse closing order.

<details><summary>Full program: try-with-resources written out by hand</summary>

```java title="TwrByHand.java"
class Resource implements AutoCloseable {
    private final String name;

    Resource(String name) {
        this.name = name;
        System.out.println("open " + name);
    }

    @Override
    public void close() {
        System.out.println("close " + name);
        throw new IllegalStateException("close failed: " + name);
    }
}

public class TwrByHand {
    public static void main(String[] args) {
        try {
            final Resource ledger = new Resource("ledger");
            Throwable primary = null;
            try {
                System.out.println("working");
                throw new IllegalArgumentException("body failed");
            } catch (Throwable t) {
                primary = t;
                throw t;
            } finally {
                if (ledger != null) {
                    if (primary != null) {
                        try {
                            ledger.close();
                        } catch (Throwable closeFailure) {
                            primary.addSuppressed(closeFailure);
                        }
                    } else {
                        ledger.close();
                    }
                }
            }
        } catch (IllegalArgumentException e) {
            System.out.println("caught " + e.getMessage());
            for (Throwable s : e.getSuppressed()) {
                System.out.println("suppressed " + s.getMessage());
            }
        }
    }
}
```

```text output-of="TwrByHand.java"
open ledger
working
close ledger
caught body failed
suppressed close failed: ledger
```

The statement `throw t;` compiles without a `throws Throwable` clause. Since Java SE 7 the compiler rethrows precisely: the `try` block can throw only unchecked exceptions, so rethrowing `t` cannot throw a checked one (the Going deeper box in [throw, throws and your own exceptions](#custom) explains this).

</details>

<Quiz id="q6" />

## Exceptions during class initialization {#static-init}

A class is initialized when the program first uses it: its static fields get their values and its static blocks run, as the [classes chapter](/introduction-to-classes-objects-in-java) describes. If that code throws an exception, the JVM wraps it in an `ExceptionInInitializerError` and throws that at the first use; an `Error` thrown there, such as an `OutOfMemoryError`, propagates unchanged. The class is then marked as failed, and every later use throws a `NoClassDefFoundError` with the message "Could not initialize class" and the class name. The static code is never tried again.

In the program below, `LoanRules` computes a constant with `Integer.parseInt("fourteen")`. The first access to `LoanRules.LOAN_DAYS` throws an `ExceptionInInitializerError` whose cause is the `NumberFormatException`; the second access throws a `NoClassDefFoundError`, whose cause records the first failure.

<details><summary>Full program and output</summary>

```java title="StaticInit.java"
class LoanRules {
    static final int LOAN_DAYS = Integer.parseInt("fourteen");
}

public class StaticInit {
    public static void main(String[] args) {
        for (int attempt = 1; attempt <= 2; attempt++) {
            try {
                System.out.println(LoanRules.LOAN_DAYS);
            } catch (ExceptionInInitializerError | NoClassDefFoundError e) {
                System.out.println("attempt " + attempt + ": " + e);
                System.out.println("  cause: " + e.getCause());
            }
        }
    }
}
```

```text output-of="StaticInit.java"
attempt 1: java.lang.ExceptionInInitializerError
  cause: java.lang.NumberFormatException: For input string: "fourteen"
attempt 2: java.lang.NoClassDefFoundError: Could not initialize class LoanRules
  cause: java.lang.ExceptionInInitializerError: Exception java.lang.NumberFormatException: For input string: "fourteen" [in thread "main"]
```

</details>

When the failing class is the one that holds `main`, nothing can catch the error. The JVM initializes the class before it calls `main`, so not a single statement of `main` runs, and the launcher reports `ExceptionInInitializerError` with the `NumberFormatException` as its cause.

<details><summary>Full program and output</summary>

```java title="LoanLimits.java"
public class LoanLimits {
    static final int MAX_LOANS = Integer.parseInt("five");

    public static void main(String[] args) {
        System.out.println("max loans: " + MAX_LOANS);
    }
}
```

```console id="loanlimits-out"
$ javac LoanLimits.java
$ java LoanLimits
Exception in thread "main" java.lang.ExceptionInInitializerError
Caused by: java.lang.NumberFormatException: For input string: "five"
	at java.base/java.lang.NumberFormatException.forInputString(NumberFormatException.java:67)
	at java.base/java.lang.Integer.parseInt(Integer.java:565)
	at java.base/java.lang.Integer.parseInt(Integer.java:662)
	at LoanLimits.<clinit>(LoanLimits.java:2)
```

</details>

The frame `<clinit>` in the trace is the class initializer, the method the compiler builds from all static field initializers and static blocks. Static initialization code should therefore do little that can fail. Reading a configuration file, for example, belongs in a method that can throw an ordinary exception at a moment the program chooses.

<Quiz id="q7" />

## Guidelines for using exceptions {#guidelines}

The mechanics are small; most of the skill is in deciding where to throw and where to catch. These guidelines are the ones interviewers expect you to know, and each has a reason.

- **Prevent what you can.** When a condition is expected, such as an empty field in a form, test for it before the operation instead of catching the exception afterwards: check for `null`, check an index against the length, check a divisor for zero.
- **Throw early.** Check arguments at the start of a public method and throw `IllegalArgumentException`, `IllegalStateException` or `NullPointerException` (through `Objects.requireNonNull`) with a message that names the bad value. A failure close to its cause has a short, readable stack trace.
- **Catch late.** Catch an exception where the program can do something useful about it: retry, use a default, report to the user. A method that can only log and rethrow should not catch at all, or the same failure is logged several times.
- **Do not swallow exceptions.** An empty `catch` block makes a failure invisible, and the program continues with whatever state the failed code left behind. If ignoring an exception really is correct, say why in a comment and name the variable `ignored`, or, since Java SE 22, use the unnamed variable `_`, as in `catch (NumberFormatException _)`.
- **Translate at layer boundaries,** keeping the cause, as `Catalog` does. Callers then see exceptions that match the level of the method they called.
- **Choose checked or unchecked deliberately.** Checked for conditions a correct caller must expect and can handle; unchecked for bugs and broken preconditions. A design question to try: should a `LoanLimitExceededException`, thrown when a member already has the maximum number of books, be checked? It is a normal business situation that the desk must handle, which argues for checked, or for a method such as `canBorrow` that the caller tests first.
- **Do not use exceptions for ordinary control flow.** They are slow to create, and a reader expects them only on the failure path.
- **Release resources with try-with-resources.** Cleanup code that runs only on the success path leaks the resource whenever something fails.
- **Catch broad types only at the top,** in `main`, a request handler or a thread's run loop, where the job is to log the failure with its stack trace and keep the program alive.

Exceptions are one way to report failure. Another treats the failure as an ordinary return value, a `Result` that holds either a value or an error, so the type of a method shows that it can fail. That style, and when to choose it over exceptions, is the subject of [errors as values](/errors-as-values).

<Quiz id="q8" />

A failing unit test is also an exception: when an assertion fails, the testing library throws an `AssertionError` and the test runner prints its stack trace. The next chapter, [build tools](/java-build-tools-maven-gradle), sets up a Maven project with a first JUnit test, so those traces will look familiar.
