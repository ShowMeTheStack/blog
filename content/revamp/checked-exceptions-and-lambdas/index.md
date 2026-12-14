---
title: "Checked Exceptions and Lambdas"
slug: "checked-exceptions-and-lambdas"
date: "2026-12-14"
updated: "2026-12-14"
description: "A lambda passed to a stream cannot throw IOException, and declaring it on the enclosing method does not help. This chapter explains why, compares wrapping, throwing functional interfaces, lifting into Result and the sneaky throw, shows how Files.lines reports errors in the middle of a stream, and ends with a way to choose."
tags: [java, functional-programming, exceptions, checked-exceptions, lambdas, streams, uncheckedioexception, result]
series: "Java"
series_order: 57
teaches: [checked-exceptions-in-lambdas, uncheckedioexception-wrapping, throwing-functional-interfaces, lifting-into-result, sneaky-throw, checked-exception-strategy]
mentions: [checked-vs-unchecked, throw-and-throws, multi-catch, exception-chaining-cause, functional-interface, designing-custom-functional-interfaces, method-references, intermediate-vs-terminal-ops, laziness-and-short-circuiting, type-erasure, generic-methods, result-type, exceptions-to-results-at-the-boundary, files-lines-walk-find, unicode-and-charsets, charset-encoder-decoder, thread-interruption, callable-and-future, exception-design-guidelines]
prerequisites: [checked-vs-unchecked, functional-interface, intermediate-vs-terminal-ops, result-type, type-erasure]
merged_from: []
---

Java makes a method either catch a checked exception or declare it, and the compiler enforces both. The rule was designed for calls that happen where they are written. A lambda is written in one place and called in another, later, perhaps on another thread, so the rule has nowhere to attach. Every Java programmer meets the consequence on the first day with streams: a lambda that reads a file does not compile inside `map`.

This chapter explains exactly why the compiler refuses that lambda, then works through four ways out: wrapping the exception in an unchecked one, functional interfaces that declare an exception type, lifting the call into a `Result`, and the "sneaky throw", which works and should still be avoided. It then looks at how the JDK's own `Files.lines` reports an I/O error in the middle of a stream, and ends with three questions that choose a technique.

**Prerequisites:** [checked and unchecked exceptions](/java-exception-handling#checked), [functional interfaces](/java-functional-interfaces), [laziness in streams](/do-you-know-java-streams#laziness), [the Result type](/errors-as-values#result-type) and [erasure](/generics-in-java#erasure).

## Why a Function cannot throw IOException {#why}

Here is the obvious code for reading a list of files. The method even declares `throws IOException`, as a careful programmer would:

```java id="lambda-throws"
    static List<String> readAll(List<Path> paths) throws IOException {
        Function<Path, String> read = path -> Files.readString(path);
        return paths.stream().map(read).toList();
    }
```

The compiler rejects the lambda with "unreported exception IOException; must be caught or declared to be thrown". Writing the method reference `Files::readString` directly inside `map` fails as well, with a message worded differently: "incompatible thrown types IOException in functional expression". The box below has both programs and the compiler's exact output.

<details><summary>The method-reference version, and both compiler messages</summary>

```text id="lambda-throws-err" output-of="lambdathrows"
LambdaThrows.java:14: error: unreported exception IOException; must be caught or declared to be thrown
        Function<Path, String> read = path -> Files.readString(path);
                                                              ^
```

```java id="methodref-throws"
    static List<String> readAll(List<Path> paths) throws IOException {
        return paths.stream().map(Files::readString).toList();
    }
```

```text id="methodref-throws-err" output-of="methodrefthrows"
MethodRefThrows.java:13: error: incompatible thrown types IOException in functional expression
        return paths.stream().map(Files::readString).toList();
                                  ^
```

</details>

> [!IMPORTANT]
> A lambda body, or the method that a method reference names, may throw only the checked exceptions that the target functional interface's method declares. `Function.apply` declares none.

The `throws` clause of `readAll` is irrelevant, because the lambda's body is not part of `readAll`. It becomes the body of `apply`, a separate method that `map` will call at a time that `map` chooses. Figure 1 shows the call stack at the moment the read fails.

![A call stack at the moment Files.readString fails, newest frame on top. From the top: Files.readString(path), which throws IOException; the lambda body, which is the method Function.apply and declares nothing; the map step inside the stream, which declares nothing; toList(), the terminal operation, which declares nothing; and readAll(paths) at the bottom, which declares throws IOException. A red arrow on the right runs from the top frame down to the bottom one.](figures/where-it-runs.svg)

*Figure 1. The lambda runs inside the stream's machinery. Between the failing read and the `throws` clause of `readAll` lie three frames that declare no checked exception.*

This is more than a technicality. In a stream, the time `map` chooses is during the terminal operation, `toList` here. The terminal operation may run in a different method from the one that built the pipeline, because a method can return a stream and let its caller finish it, and in a parallel stream the lambda runs on a worker thread. If the compiler let the lambda throw, the exception would surface somewhere that had never declared it, and the compiler could no longer promise that every checked exception is handled or declared.

Could `Function` have declared a generic exception, as in `R apply(T t) throws X`? During the design of Java 8 the language team explored exactly that, under the name **exception transparency**, and dropped it. Every functional interface and every stream operation would have needed an extra type parameter, and since one ordinary type parameter holds only one exception type (as the section on [throwing interfaces](#throwing-interfaces) shows), the proposal also needed a new kind of type parameter standing for a set of exception types. The team judged the added complexity not worth it. So no interface in `java.util.function` declares a checked exception, and the rest of this chapter is about living with that.

Some functional interfaces outside that package do declare one. `Callable.call` is declared `throws Exception`, and so is `AutoCloseable.close`. A lambda such as `() -> Files.readString(path)` therefore compiles when it is passed to `executor.submit`, because it targets `Callable`, as the [overload rules](/lambda-expressions-in-depth#overloads) explain. The executor runs it later on a pool thread, and it solves the question of where the exception should go in its own way: it catches whatever `call` throws, keeps it in the `Future`, and `Future.get` rethrows it wrapped in an `ExecutionException` (see [Callable and Future](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#futures)). A lambda may also catch the exception itself with a `try` inside its body. That is where the first technique starts.

> [!DEEPER] Going deeper
> The two failing examples live in separate files for a reason. `javac` reports the method reference's error while it attributes types, and it skips the later flow analysis that finds the lambda's error when attribution has already failed, so with both in one file only one message appears. The Java Language Specification states the rule in its section on exception checking: a lambda body may throw a checked exception only if the function type of the target allows it, and for a method reference the thrown types of the referenced method must be compatible with the function type's `throws` clause.

<Quiz id="q1" />

<Quiz id="q2" />

## Wrapping, and unwrapping later {#wrapping}

The simplest way out is to catch the checked exception inside the lambda and throw an unchecked exception that carries it as its cause. For I/O, Java 8 added `java.io.UncheckedIOException` for exactly this purpose. Its constructor takes an `IOException`, and it overrides `getCause()` to return `IOException` instead of `Throwable`, a covariant return type, so the original exception comes back out with its type intact.

Writing the same `try` in every lambda would be tedious, so write it once, in an adapter that turns a throwing function into a standard `Function`. Wrapping is half of the technique. The other half is unwrapping at the boundary, where the pipeline ends and ordinary code resumes, so that callers see the checked exception that the method declares:

```java id="adapter-unwrap"
    @FunctionalInterface
    interface IOFunction<T, R> {
        R apply(T t) throws IOException;
    }

    static <T, R> Function<T, R> unchecked(IOFunction<T, R> f) {
        return t -> {
            try {
                return f.apply(t);
            } catch (IOException e) {
                throw new UncheckedIOException(e);
            }
        };
    }

    static List<String> readAll(List<Path> paths) throws IOException {
        try {
            return paths.stream()
                    .map(unchecked(Files::readString))
                    .toList();
        } catch (UncheckedIOException e) {
            throw e.getCause();
        }
    }
```

`IOFunction` is a functional interface of our own whose method declares `IOException`, so `Files::readString` fits it. `unchecked` returns a lambda that calls it and wraps any `IOException`. `readAll` is the boundary: its `try` surrounds the whole pipeline including `toList`, and `throw e.getCause()` throws the original exception again. Because `getCause()` is declared to return `IOException`, the `throw` needs no cast, and the clause `throws IOException` covers it. The [functional interfaces chapter](/java-functional-interfaces#custom) wrote the same adapter as a default method of `IOFunction`.

The demo works on four files, `a.txt`, `b.txt`, `missing.txt` and `c.txt`, of which the third does not exist. Each of the others holds the text "contents of" followed by its letter. The second half of the demo shows a trap that laziness sets:

```java id="wrap-use"
        try {
            System.out.println(readAll(paths.subList(0, 2)));
            System.out.println(readAll(paths));
        } catch (IOException e) {
            System.out.println(TempFiles.describe(e));
        }
        Stream<String> contents;
        try {
            contents = paths.stream().map(unchecked(Files::readString));
        } catch (UncheckedIOException e) {
            contents = Stream.empty();              // never happens
        }
        try {
            contents.forEach(System.out::println);
        } catch (UncheckedIOException e) {
            System.out.println("later: " + TempFiles.describe(e));
        }
```

`TempFiles.describe` is a small helper of the demo that prints an exception's class and message, followed by its causes after `<-`, with temporary directories cut from file names. The output:

```text id="wrap-out" output-of="wrapping"
[contents of a, contents of b]
NoSuchFileException: missing.txt
contents of a
contents of b
later: UncheckedIOException <- NoSuchFileException: missing.txt
```

The first call reads the first two files and prints them as a list. The second call meets `missing.txt`, and its caller catches a plain `NoSuchFileException`, a subclass of `IOException`, as though no stream had been involved.

The last three lines come from the second half. The `try` must surround the terminal operation, because that is when the lambdas run. `map` only records the function, so the first `try`, around the code that builds the pipeline, has nothing to catch, and its handler never runs. The exception arrives in the second `try`, from `forEach`, after two files have already been printed. Figure 2 follows the four files.

![Two boxes, one above the other. The upper box is the first try, which builds the stream with map(unchecked(Files::readString)); it reads nothing, so its catch never runs. An arrow leads down to the lower box, the second try, which calls forEach. Inside it, four rows show the four files in order: a.txt is read and printed, b.txt is read and printed, missing.txt throws UncheckedIOException, and c.txt is never read. The second try catches the exception.](figures/lazy-try.svg)

*Figure 2. Building a stream runs none of its lambdas. The exception comes out of the terminal operation, after some elements were already processed.*

That last point matters for every stream over I/O. When the exception arrives, part of the work is done. If partial processing would be harmful, for example when each element is written to a database, read and validate everything first and process it afterwards. In a parallel stream the exception reaches the caller of the terminal operation in the same way, but other elements may have been processed before the stream stopped, in no fixed order.

**Other checked exceptions.** The JDK has a dedicated unchecked twin only for `IOException`. For others, such as `SQLException` or `URISyntaxException`, define a small unchecked class of your own instead of throwing a bare `RuntimeException`. The boundary can then catch exactly what it wrapped and nothing else, and a `getCause()` override with the precise return type makes the unwrapping as clean as above.

`InterruptedException` needs one more step. The method that throws it, such as `Thread.sleep`, clears the thread's interrupt flag as it throws, so a lambda that wraps it must first restore the flag with `Thread.currentThread().interrupt()`, as the [interruption rules](/introduction-to-multithreading-in-java#interruption) require. Otherwise the request to stop is lost.

<details><summary>A wrapper for URISyntaxException, and wrapping InterruptedException</summary>

```java title="WrapOthers.java"
import java.net.URI;
import java.net.URISyntaxException;
import java.util.List;

public class WrapOthers {

    /** An unchecked carrier for URISyntaxException, and for nothing else. */
    static final class BadLinkException extends RuntimeException {
        BadLinkException(URISyntaxException cause) {
            super(cause);
        }

        @Override
        public URISyntaxException getCause() {
            return (URISyntaxException) super.getCause();
        }
    }

    static URI toUri(String text) {
        try {
            return new URI(text);
        } catch (URISyntaxException e) {
            throw new BadLinkException(e);
        }
    }

    static List<URI> parseAll(List<String> links) throws URISyntaxException {
        try {
            return links.stream().map(WrapOthers::toUri).toList();
        } catch (BadLinkException e) {
            throw e.getCause();
        }
    }

    static void pause(long millis) {
        try {
            Thread.sleep(millis);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();     // restore the flag first
            throw new IllegalStateException("interrupted", e);
        }
    }

    public static void main(String[] args) {
        try {
            System.out.println(parseAll(List.of("https://example.org/a", "/books/101")));
            System.out.println(parseAll(List.of("/books/101", "two words")));
        } catch (URISyntaxException e) {
            System.out.println("bad link: " + e.getMessage());
        }
        Thread.currentThread().interrupt();         // someone asked this thread to stop
        try {
            List.of(10L, 20L).forEach(WrapOthers::pause);
        } catch (IllegalStateException e) {
            System.out.println(e.getMessage() + ", flag set again: "
                    + Thread.currentThread().isInterrupted());
        }
    }
}
```

```text output-of="WrapOthers.java"
[https://example.org/a, /books/101]
bad link: Illegal character in path at index 3: two words
interrupted, flag set again: true
```

The space in "two words" is not allowed in a URI, so the second list fails and the caller catches the original `URISyntaxException`. Before the loop of pauses, `main` sets its own interrupt flag, so the first `sleep` throws at once; `pause` restores the flag before it wraps the exception, and the handler sees it set.

</details>

<Quiz id="q3" />

## Functional interfaces that throw {#throwing-interfaces}

In your own higher-order methods you are not bound by `java.util.function`. A functional interface can take the exception type as a type parameter. `ThrowingFunction` has three type parameters, `T`, `R` and `X extends Exception`, and the single method `R apply(T t) throws X`. A method that accepts such a function declares `throws X` in turn, so the exception passes through it and stays checked:

```java id="mapall"
    static <T, R, X extends Exception> List<R> mapAll(
            List<T> items,
            ThrowingFunction<? super T, ? extends R, X> f) throws X {
        List<R> results = new ArrayList<>(items.size());
        for (T item : items) {
            results.add(f.apply(item));
        }
        return results;
    }
```

The compiler infers `X` from the function passed in. With `Files::readString`, `X` is `IOException`, and the caller of `mapAll` must catch or declare it, exactly as if it had called `Files.readString` itself. With `String::length`, which throws nothing checked, the function puts no constraint on `X`. The Java Language Specification resolves an inference variable that appears in a `throws` clause and has no lower bound to `RuntimeException`, so mapping `String::length` over "tea" and "coffee" needs no `try` at all and gives `[3, 6]`.

<details><summary>ThrowingFunction, both calls of mapAll, and the output</summary>

```java id="throwing-type"
/** A function that may throw the checked exception X. */
@FunctionalInterface
public interface ThrowingFunction<T, R, X extends Exception> {
    R apply(T t) throws X;
}
```

```java id="throwing-use"
        List<Integer> lengths = mapAll(List.of("tea", "coffee"),
                                       String::length);
        System.out.println(lengths);
        try {
            System.out.println(mapAll(paths, Files::readString));
        } catch (IOException e) {
            System.out.println(TempFiles.describe(e));
        }
```

```text id="throwing-out" output-of="throwing"
[3, 6]
NoSuchFileException: missing.txt
```

</details>

This is the most precise of the techniques. The checked exception is never hidden, and a function that throws nothing costs its callers nothing. It has two limits. First, it works only for code you write: `Stream.map` will never accept a `ThrowingFunction`. Second, one type parameter holds one exception type. A lambda that throws two unrelated checked exceptions, such as `IOException` and `URISyntaxException`, makes `X` their closest common supertype, `Exception`, and a multi-catch of the two no longer satisfies the compiler, which reports "unreported exception Exception; must be caught or declared to be thrown". In practice such APIs accept `Exception` and let the caller sort out the cases.

<details><summary>Two checked exceptions in one lambda, and the compiler's message</summary>

```java id="two-exceptions"
        try {
            List<URI> links = Throwing.mapAll(files,
                    file -> new URI(Files.readString(file).strip()));
        } catch (IOException | URISyntaxException e) {
            System.out.println(e);
        }
```

```text id="two-exceptions-err" output-of="twoexceptions"
TwoExceptions.java:16: error: unreported exception Exception; must be caught or declared to be thrown
            List<URI> links = Throwing.mapAll(files,
                                             ^
```

</details>

> [!DEEPER] Going deeper
> A second exception parameter, as in a `ThrowingFunction2` whose method is declared `throws X1, X2`, does not rescue the example. The inference rules bound every checked exception that the lambda throws by every exception variable, so `X1` and `X2` both become `Exception` again, and the same multi-catch fails with the same message. Only a fully written target type separates them: explicit type arguments at the call site, or a lambda first assigned to a variable whose type names both exceptions. The program below writes all four type arguments, the last two being `IOException` and `URISyntaxException`, and then each exception can be caught on its own.

<details><summary>Two exception parameters with explicit type arguments</summary>

```java title="ExplicitTypes.java"
import java.io.IOException;
import java.net.URI;
import java.net.URISyntaxException;
import java.util.ArrayList;
import java.util.List;

public class ExplicitTypes {

    @FunctionalInterface
    interface ThrowingFunction2<T, R, X1 extends Exception,
                                X2 extends Exception> {
        R apply(T t) throws X1, X2;
    }

    static <T, R, X1 extends Exception, X2 extends Exception> List<R> mapAll2(
            List<T> items, ThrowingFunction2<T, R, X1, X2> f) throws X1, X2 {
        List<R> results = new ArrayList<>();
        for (T item : items) {
            results.add(f.apply(item));
        }
        return results;
    }

    /** Throws IOException for a blank line, URISyntaxException for a bad link. */
    static URI link(String line) throws IOException, URISyntaxException {
        if (line.isBlank()) {
            throw new IOException("blank line");
        }
        return new URI(line.strip());
    }

    public static void main(String[] args) {
        List<List<String>> files = List.of(
                List.of("/a", "/b"), List.of("/a", " "), List.of("a b"));
        for (List<String> lines : files) {
            try {
                List<URI> links = ExplicitTypes
                        .<String, URI, IOException, URISyntaxException>mapAll2(
                                lines, line -> link(line));
                System.out.println(links);
            } catch (IOException | URISyntaxException e) {
                System.out.println(e.getClass().getSimpleName() + ": "
                        + e.getMessage());
            }
        }
    }
}
```

```text output-of="ExplicitTypes.java"
[/a, /b]
IOException: blank line
URISyntaxException: Illegal character in path at index 1: a b
```

</details>

<Quiz id="q4" />

## Lifting into Result {#lifting}

Wrapping and throwing both stop at the first failure. Often that is the wrong behaviour. A batch job that reads a thousand files should report the three that failed and process the rest, so the failure has to become a value. The chapter on [errors as values](/errors-as-values#result-type) built the type for that: `Result<T, E>` is a sealed interface with two records, `Ok` holding a value and `Err` holding an error. This chapter uses a copy of it.

**Lifting** a throwing function means turning it into a total function, one that returns a value for every input, here a `Result`, instead of throwing. `liftIO` lifts a function that throws `IOException` and keeps that precise type as the error type. A lifted function is an ordinary `Function`, so it goes straight into `map`. Below is `liftIO`, followed by the lines of the demo that use it on the four files:

```java id="liftio-use"
    static <T, R> Function<T, Result<R, IOException>> liftIO(
            ThrowingFunction<? super T, ? extends R, IOException> f) {
        return t -> {
            try {
                return Result.ok(f.apply(t));
            } catch (IOException e) {
                return Result.err(e);
            }
        };
    }

        List<Result<Long, IOException>> sizes = paths.stream()
                .map(liftIO(Files::size))
                .toList();
        Map<Boolean, List<Result<Long, IOException>>> split =
                sizes.stream()
                     .collect(partitioningBy(r -> r instanceof Ok));
        System.out.println(split.get(true).size() + " read, "
                + split.get(false).size() + " failed");
        long total = sizes.stream()
                .mapToLong(r -> r.orElse(0L))
                .sum();
        System.out.println("total " + total + " bytes");
```

The stream never throws. The failures travel through it as data and can be counted, partitioned, replaced by a default or reported afterwards. On the same four files, `partitioningBy` separates 3 results that are `Ok` from 1 that is an `Err`, and `orElse(0L)` counts the missing file as zero bytes. The program prints "3 read, 1 failed" and "total 39 bytes", for three files of 13 bytes each. A `fold` over the results then prints one line per file, with "skipped" and the exception for the missing one.

The general version, `lift`, uses [`Result.attempt`](/errors-as-values#boundary), a static factory that runs a `Callable` and returns an `Ok` with its value or an `Err` with whatever `Exception` it threw. Its error type is therefore `Exception`. Because `attempt` catches every `Exception`, lifting `Integer::parseInt` also turns the unchecked `NumberFormatException` for the input "80a" into an `Err`. Catching that broadly is right at a boundary such as a batch job. Deep inside a library it is wrong, because it would also swallow programming errors such as a `NullPointerException`. The [errors-as-values chapter](/errors-as-values#railway) goes further, with `flatMap` chains, error accumulation and railway diagrams.

<details><summary>lift, the fold over the results, and the full output</summary>

```java id="lift"
    static <T, R> Function<T, Result<R, Exception>> lift(
            ThrowingFunction<? super T, ? extends R, ?> f) {
        return t -> Result.attempt(() -> f.apply(t));
    }
```

```java id="lift-fold"
        for (Result<Long, IOException> r : sizes) {
            String line = r.fold(
                    n -> n + " bytes",
                    e -> "skipped: " + TempFiles.describe(e));
            System.out.println(line);
        }
        Function<String, Result<Integer, Exception>> port =
                lift(Integer::parseInt);
        System.out.println(port.apply("8080") + " "
                + port.apply("80a").mapError(TempFiles::describe));
```

```text id="lifting-out" output-of="lifting"
3 read, 1 failed
total 39 bytes
13 bytes
13 bytes
skipped: NoSuchFileException: missing.txt
13 bytes
Ok[value=8080] Err[error=NumberFormatException: For input string: "80a"]
```

</details>

<Quiz id="q5" />

## The sneaky throw, and why not {#sneaky}

There is a trick that makes checked exceptions disappear altogether. It rests on a fact about the platform: checked exceptions exist only in the compiler. A class file records each method's `throws` clause, but the JVM never checks it, and its `athrow` instruction throws any `Throwable` from any method. The trick also exploits [erasure](/generics-in-java#erasure): a cast to a type variable checks nothing at run time, and the compiler can be persuaded to infer that type variable as `RuntimeException`:

```java id="sneaky"
    @SuppressWarnings("unchecked")
    static <X extends Throwable> RuntimeException sneakyThrow(
            Throwable t) throws X {
        throw (X) t;                  // erased: the cast checks nothing
    }

    static <T, R> Function<T, R> sneaky(
            ThrowingFunction<? super T, ? extends R, ?> f) {
        return t -> {
            try {
                return f.apply(t);
            } catch (Exception e) {
                throw Sneaky.<RuntimeException>sneakyThrow(e);
            }
        };
    }
```

`sneakyThrow` claims to throw `X`. The call site sets `X` to `RuntimeException` with an explicit type argument, so the compiler asks for no `try`. At run time the cast `(X) t` has been erased to a cast to `Throwable`, the bound of `X`, which always succeeds, and the original `IOException` flies out unchanged. The method is declared to return `RuntimeException` only so that the caller can write `throw sneakyThrow(e)`, which tells the compiler that the line never completes normally. Lombok's `@SneakyThrows` annotation relies on the same trick.

The trick works, but it breaks the promise that checked exceptions make. The `IOException` is now thrown by code whose signature says that it cannot be. A handler for `RuntimeException`, the kind a framework puts around every task, does not see it; only a `catch (Exception e)` further out does. The demo nests both handlers around a stream that reads the four files with `sneaky(Files::readString)`. The inner handler is skipped, and the outer one reports a `NoSuchFileException` that is an instance of `IOException`.

A caller who knows perfectly well that files may be missing is not even allowed to say so. A `catch (IOException e)` around the call is rejected with "exception IOException is never thrown in body of corresponding try statement", because the compiler believes that the `try` block cannot throw it.

<details><summary>The two handlers with the output, and the rejected catch</summary>

```java id="sneaky-use"
        try {
            try {
                paths.stream().map(sneaky(Files::readString)).toList();
            } catch (RuntimeException e) {
                System.out.println("a RuntimeException handler");
            }
        } catch (Exception e) {
            System.out.println("escaped: " + TempFiles.describe(e));
            System.out.println("an IOException? "
                    + (e instanceof IOException));
        }
```

```text id="sneaky-out" output-of="sneaky"
escaped: NoSuchFileException: missing.txt
an IOException? true
```

```java id="catch-sneaky"
        try {
            paths.stream()
                 .map(Sneaky.sneaky(Files::readString))
                 .toList();
        } catch (IOException e) {
            System.out.println("missing file");
        }
```

```text id="catch-sneaky-err" output-of="catchsneaky"
CatchSneaky.java:17: error: exception IOException is never thrown in body of corresponding try statement
        } catch (IOException e) {
          ^
```

</details>

Sneaky throwing leaves the exceptions in the program and hides them from the type system, which was the only part of a checked exception that helped anyone. A codebase that wants no checked exceptions is better served by wrapping them in unchecked exceptions, which every handler understands.

<Quiz id="q6" />

## How Files.lines reports I/O errors {#files-lines}

The JDK faced the same problem in its own stream sources, and its answer is instructive. [`Files.lines`](/streams-everywhere#files) declares `throws IOException`, but only for what can go wrong while opening the file, such as a missing file. Everything after that happens inside the stream. Its documentation says that a later I/O error, including a malformed or unmappable byte sequence, is wrapped in an `UncheckedIOException` and thrown from the `Stream` method that caused the read, and that an error while closing the file is reported the same way. The JDK chose wrapping.

The interesting question is when the exception arrives. A file that is not valid in its [charset](/traditional-java-io#charsets) makes a reliable test. The demo writes the lines "line 1", "line 2", "line 3", each followed by a newline and so 7 bytes long, then the byte `0xFF`, which can never occur in UTF-8, and reads it with `Files.lines`, which decodes UTF-8 by default:

```java id="lines-small"
        Path small = fileWithBadByte(3);
        try (Stream<String> lines = Files.lines(small)) {
            lines.forEach(line -> System.out.println("read " + line));
        } catch (UncheckedIOException e) {
            System.out.println(TempFiles.describe(e));
        }
```

Not one line is printed. The program prints only the exception and its cause, a `MalformedInputException` whose message is "Input length = 1". The reader under the stream decodes the file in blocks, and when a block contains a bad byte, the decoder refuses the whole block, including the good lines in front of the bad byte. The three good lines take 21 bytes, all in the first block, so the stream fails before it delivers any of them.

In OpenJDK each block is 8,192 bytes. With 100,000 good lines before the bad byte, the good lines take 1,088,895 bytes (the Problem at the end of this section shows how to count them). The first 132 blocks hold 1,081,344 bytes, which contain lines 1 to 99,313 completely, and the next block holds the remaining 7,551 bytes of good lines followed by the bad byte. The stream therefore delivers 99,313 lines and fails with 687 good lines never delivered, as Figure 3 shows.

![A file of 100,000 good lines followed by the byte 0xFF, drawn as a bar that is not to scale. The left part is 132 full blocks of 8,192 bytes, which decode cleanly and deliver lines 1 to 99,313. A break mark separates it from the next block, drawn enlarged on the right: 7,551 bytes of good lines, then the bad byte. The whole block is refused, and none of its 687 good lines reaches the stream.](figures/lines-blocks.svg)

*Figure 3. The decoder refuses the whole block that holds the bad byte, so the stream fails up to a block early.*

The other entry points behave differently. `Files.readAllLines` reads eagerly and throws the checked `MalformedInputException` directly, and `Files.lines` on a missing file throws the checked `NoSuchFileException` from the call itself, before any stream exists. If damaged input should be tolerated, configure the decoder to replace bad bytes with the replacement character U+FFFD instead of reporting them. The box below does this with `CodingErrorAction.REPLACE` on the large file and finds one line containing U+FFFD, without an exception.

<details><summary>The large file, the checked entry points, the replacing decoder, and the full output</summary>

```java id="lines-rest"
        Path large = fileWithBadByte(100_000);
        int[] seen = {0};
        try (Stream<String> lines = Files.lines(large)) {
            lines.forEach(line -> seen[0]++);
        } catch (UncheckedIOException e) {
            System.out.println("failed after " + seen[0] + " of "
                    + "100000 good lines");
        }
        try {
            Files.readAllLines(small);
        } catch (IOException e) {
            System.out.println("readAllLines: "
                    + TempFiles.describe(e));
        }
        try (Stream<String> lines = Files.lines(small.resolveSibling(
                "no-such-file.txt"))) {
            System.out.println(lines.count());
        } catch (IOException e) {
            System.out.println("opening: " + TempFiles.describe(e));
        }
        var decoder = StandardCharsets.UTF_8.newDecoder()
                .onMalformedInput(CodingErrorAction.REPLACE);
        try (var reader = new BufferedReader(new InputStreamReader(
                Files.newInputStream(large), decoder))) {
            System.out.println(reader.lines()
                    .filter(line -> line.contains("�"))
                    .count() + " line with U+FFFD, and no exception");
        }
```

```text id="lines-out" output-of="linesfailure"
UncheckedIOException <- MalformedInputException: Input length = 1
failed after 99313 of 100000 good lines
readAllLines: MalformedInputException: Input length = 1
opening: NoSuchFileException: no-such-file.txt
1 line with U+FFFD, and no exception
```

</details>

The lesson carries over to every stream over I/O, including [HTTP bodies read as lines](/streams-everywhere#http). The error arrives from the terminal operation as an `UncheckedIOException`, possibly after some elements were processed, and possibly without some good elements that came before the fault. If partial processing would be harmful, read and validate first, then process. Catch `UncheckedIOException` around the terminal operation and unwrap it with `getCause()`.

**Problem.** A file holds the lines "line 1" to "line 50000", each followed by a newline, and then the byte `0xFF`. With blocks of 8,192 bytes, how many lines does `Files.lines` deliver before the exception, and how many good lines are lost?

> [!SOLUTION] Show solution
>
> 1. Count the bytes. The line for $n$ is "line ", the digits of $n$ and a newline, so it takes 6 bytes plus one per digit. Group the lines by their number of digits:
>
>    $$
>    \begin{aligned}
>    9 \times 7 &= 63\\
>    90 \times 8 &= 720\\
>    900 \times 9 &= 8100\\
>    9000 \times 10 &= 90000\\
>    40001 \times 11 &= 440011
>    \end{aligned}
>    $$
>
>    The good lines take $538894$ bytes, so the bad byte sits at offset 538,894, counting from 0.
>
> 2. Find the block that holds it. Since $538894 / 8192 \approx 65.8$, it lies in block 65, counting from 0, which starts at
>
>    $$
>    65 \times 8192 = 532480.
>    $$
>
> 3. The lines that end within the first 532,480 bytes are delivered. Lines 1 to 9,999 take $63 + 720 + 8100 + 90000 = 98883$ bytes. The rest of the delivered blocks hold
>
>    $$
>    \begin{aligned}
>    532480 - 98883 &= 433597\\
>    &= 39417 \times 11 + 10
>    \end{aligned}
>    $$
>
>    bytes, which is 39,417 complete lines of 11 bytes and the first 10 bytes of the next one.
>
> 4. The stream delivers $9999 + 39417 = 49416$ lines, and $50000 - 49416 = 584$ good lines are lost.

<details><summary>A program that writes such files and counts the lines delivered</summary>

```java title="BlockEarly.java"
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.UncheckedIOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.stream.Stream;

public class BlockEarly {

    /** "line 1" to "line n", then the byte 0xFF, which UTF-8 never uses. */
    static Path write(int n) throws IOException {
        var bytes = new ByteArrayOutputStream();
        for (int i = 1; i <= n; i++) {
            bytes.writeBytes(("line " + i + "\n")
                    .getBytes(StandardCharsets.US_ASCII));
        }
        bytes.write(0xFF);
        bytes.write('\n');
        return Files.write(Path.of("lines-" + n + ".txt"), bytes.toByteArray());
    }

    public static void main(String[] args) throws IOException {
        for (int n : new int[] {3, 50_000, 100_000}) {
            Path file = write(n);
            long goodBytes = Files.size(file) - 2;
            int[] seen = {0};
            try (Stream<String> lines = Files.lines(file)) {
                lines.forEach(line -> seen[0]++);
                System.out.println(n + " lines: no error");
            } catch (UncheckedIOException e) {
                System.out.println(n + " good lines in " + goodBytes
                        + " bytes: " + seen[0] + " delivered, "
                        + (n - seen[0]) + " lost");
            }
            Files.delete(file);
        }
    }
}
```

```text output-of="BlockEarly.java"
3 good lines in 21 bytes: 0 delivered, 3 lost
50000 good lines in 538894 bytes: 49416 delivered, 584 lost
100000 good lines in 1088895 bytes: 99313 delivered, 687 lost
```

The middle line agrees: 49,416 lines delivered and 584 lost, as the solution found.

</details>

<Quiz id="q7" />

## Choosing a strategy {#strategy}

No single technique wins everywhere. Three questions choose one, as Figure 4 shows.

![A decision tree drawn as a staircase of three questions on the left with answers on the right. First question: can the caller act on the failure? If no, wrap it in an unchecked exception. If yes, the second question: is every item's outcome needed? If yes, lift into Result. If no, the third question: is the higher-order method your own? If yes, use a throws X type parameter. If no, write a plain loop, or wrap and unwrap at the boundary.](figures/strategy.svg)

*Figure 4. Three questions that choose a technique. The sneaky throw is not on the tree.*

If no caller can do anything specific about the failure, such as a missing configuration file at startup or a disk error in a batch job, wrap it and let it propagate to the top-level handler that logs it and stops. If callers need to know which items failed, make the failures values with `Result`. If a single failure should stop the work and callers must handle it, keep the exception checked. In your own APIs, use a `throws X` type parameter. With the Stream API, either wrap and unwrap at the boundary or write a plain `for` loop, in which checked exceptions work exactly as they always did. The loop is often the clearest choice.

Should your own APIs throw checked exceptions at all? For I/O and other recoverable conditions that callers must think about, checked exceptions are still Java's idiom, and the JDK keeps adding methods that throw them. What has changed is the cost: a method that throws a checked exception is awkward to call from a lambda. If your method is likely to be used as a method reference in a pipeline, consider offering a variant that returns a `Result` or an [`Optional`](/optional-done-right#api-design) next to the throwing one. The [guidelines for exceptions](/java-exception-handling#guidelines) and the section on [when exceptions are still right](/errors-as-values#when-exceptions) help with that choice.

<Quiz id="q8" />

The next chapter, [Recursion, Folds and Trampolines](/recursion-folds-and-trampolines), meets another place where the JVM shapes functional style: the call stack, and why deep recursion in Java runs out of it.
