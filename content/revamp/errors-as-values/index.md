---
title: "Errors as Values: Result, Either and Validation"
slug: "errors-as-values"
date: "2026-12-14"
updated: "2026-12-14"
description: "Failures that happen every day, such as bad input, read better as returned values than as thrown exceptions. This chapter builds Result, Either and Validation as sealed interfaces of records, chains them railway-style, collects every error of a form or a file, and shows where exceptions still belong."
tags: [java, functional-programming, error-handling, result, either, validation, sealed-types, exceptions]
series: "Java"
series_order: 56
teaches: [cost-of-exceptions, result-type, railway-oriented-programming, either-type, validation-accumulating-errors, results-in-streams, exceptions-to-results-at-the-boundary, when-exceptions-are-right]
mentions: [checked-vs-unchecked, stack-traces, sealed-interfaces-with-records, exhaustiveness-checking, record-patterns, unnamed-variables-and-patterns, optional, optional-map-flatmap-filter, map-filter-flatmap, invariance, type-witnesses, generic-adts, groupingby-partitioningby-joining, teeing, downstream-collectors, thread-interruption, applicatives, monads, lifting-into-result, exception-design-guidelines, try-with-resources]
prerequisites: [sealed-interfaces-with-records, record-patterns, pattern-matching-switch, optional, map-filter-flatmap, checked-vs-unchecked]
merged_from: []
---

Java has one built-in way to report a failure: throw an exception. That works well for failures that should not happen at all, such as a bug or a disk that disappears in the middle of a write. It works less well for failures that happen every day, such as a user who types `80x` into a port field. Those are ordinary outcomes of the operation, and a program is easier to read when it returns, stores and combines them like any other result.

This chapter builds three small types that do this. `Result` holds a value or an error. `Either` holds one of two values and does not say which of them is a failure. `Validation` holds a value or every error that prevented it. Each is a sealed interface of two records, built from scratch, and at the end they import a bank statement and report every problem in it with its line number.

**Prerequisites:** [sealed interfaces of records](/sealed-types), [pattern matching for switch](/switch-and-pattern-matching) with [record patterns](/record-and-unnamed-patterns), [Optional](/optional-done-right), and the difference between [checked and unchecked exceptions](/java-exception-handling).

## What exceptions cost {#exception-costs}

Here is an ordinary method that reads a port number, and a stream that applies it to five inputs:

```java id="costs"
    /** Nothing in this signature says that it can fail. */
    static int port(String text) {
        int port = Integer.parseInt(text.strip());
        if (port < 1 || port > 65_535) {
            throw new IllegalArgumentException("out of range: " + port);
        }
        return port;
    }

        List<String> inputs =
                List.of("8080", "80x", "443", "", "70000");
        try {
            List<Integer> ports = inputs.stream()
                    .map(ExceptionCosts::port)
                    .toList();
            System.out.println("ports: " + ports);
        } catch (RuntimeException e) {
            System.out.println("gave up: " + e.getMessage());
        }
```

The method is short and clear, yet it has four problems, all caused by throwing exceptions for failures that the caller expects.

**The signature does not mention failure.** `int port(String)` promises an `int`. `NumberFormatException` and `IllegalArgumentException` are unchecked, so the compiler does not ask callers to handle them, and a reader has to find them in the bodies of `port` and `Integer.parseInt`.

**Control jumps.** A `throw` leaves the method, and every method between it and the nearest matching `catch`, without returning. The code around a call does not show where control will land.

**One failure ends everything.** Of the five inputs, `"80x"` and the empty string are not numbers and 70000 is out of range, so three fail and two are good. The stream stops at the first exception, and the program prints a single line, `gave up: For input string: "80x"`. The good port computed before the failure is lost, the one after it is never computed, and the other two problems are never found.

**Creating an exception is expensive.** An exception records the call stack when it is constructed, one frame for each active method, and it pays for this whether or not anyone ever reads the trace. A small recursive method `thrownAt(depth, withTrace)` makes the size visible: it calls itself until `depth` reaches 0 and then creates an exception. On HotSpot, the usual JVM, an exception created 50 calls deep holds 52 frames, one for each of the 51 active calls of `thrownAt` and one for `main`. The cost grows with the depth of the stack.

<details><summary>Counting the frames, with the output</summary>

```java id="frames-deep"
    static Exception thrownAt(int depth, boolean withTrace) {
        if (depth > 0) {
            return thrownAt(depth - 1, withTrace);
        }
        return withTrace
                ? new RuntimeException("deep")
                : new RuntimeException("deep", null, false, false) { };
    }
```

```java id="frames-main"
        System.out.println(thrownAt(50, true).getStackTrace().length
                + " frames recorded");
        System.out.println(thrownAt(50, false).getStackTrace().length
                + " frames recorded");
```

```text id="costs-out" output-of="exceptioncosts"
gave up: For input string: "80x"
52 frames recorded
0 frames recorded
```

</details>

The second exception in that program is made with the protected four-argument constructor of `RuntimeException`, whose arguments are the message, the cause, whether suppressed exceptions are enabled, and whether the stack trace is writable. With the last argument `false` it records 0 frames, which makes it cheap and also removes the one thing that makes an exception useful for debugging. Because the constructor is protected, the program calls it through an anonymous subclass with an empty body.

> [!DEEPER] Going deeper
> The time goes into `Throwable.fillInStackTrace`, which every constructor calls unless the trace is switched off. It walks the frames of the current thread into an internal array. The `StackTraceElement` objects, with class names, method names and line numbers, are built later, and only when `getStackTrace` or `printStackTrace` asks for them. Overriding `fillInStackTrace` to return `this` without walking the stack is the older way to make a cheap exception, and frameworks that throw exceptions as a control-flow signal do exactly that.
>
> HotSpot has a related optimization. When compiled code throws the same implicit exception, such as a `NullPointerException` or an `ArithmeticException`, many times at one place, the JIT may replace it with a preallocated exception that has no stack trace at all. That is why a production log sometimes shows a `NullPointerException` with no trace. The JVM option `-XX:-OmitStackTraceInFastThrow` turns the optimization off.

None of this makes exceptions wrong. It makes them the wrong tool for failures that belong to the ordinary outcomes of an operation, and the section on [when exceptions are still right](#when-exceptions) returns to where they belong.

<Quiz id="q1" />

## Result: a value or an error {#result-type}

An operation that may fail has two kinds of outcome: a value of type `T` or an error of type `E`. That sentence describes a sum type, and [sealed types](/sealed-types#records) showed how to write one in Java, as a sealed interface with one record per alternative.

```java id="result-type"
/** The outcome of a computation: a value, or why there is none. */
public sealed interface Result<T, E> {

    record Ok<T, E>(T value) implements Result<T, E> {
        public Ok {
            Objects.requireNonNull(value, "value");
        }
    }

    record Err<T, E>(E error) implements Result<T, E> {
        public Err {
            Objects.requireNonNull(error, "error");
        }
    }

    static <T, E> Result<T, E> ok(T value) {
        return new Ok<>(value);
    }

    static <T, E> Result<T, E> err(E error) {
        return new Err<>(error);
    }
```

Both records reject `null` in their compact constructors, because an `Ok` that holds nothing, or an `Err` that does not say what went wrong, would bring back the ambiguity the type exists to remove. The static factories `ok` and `err` read better than the constructors and let the compiler infer both type arguments from the return type. The type uses records (Java 16) and sealed interfaces (Java 17). Its methods below use pattern matching for switch with record patterns (Java 21) and the unnamed variable `_` (Java 22), so the code needs Java 22 or later.

The port reader can now say in its signature that it can fail, and why. Parsing and the range check become two methods that each return a `Result`, and `port` chains them:

```java id="port-result"
    static Result<Integer, String> parseInt(String text) {
        try {
            return ok(Integer.parseInt(text.strip()));
        } catch (NumberFormatException e) {
            return err("not a number: '" + text + "'");
        }
    }

    static Result<Integer, String> inRange(int port) {
        return port >= 1 && port <= 65_535
                ? ok(port)
                : err("out of range: " + port);
    }

    static Result<Integer, String> port(String text) {
        return parseInt(text).flatMap(ResultDemo::inRange);
    }
```

`parseInt` is where a JDK exception becomes a value: it catches `NumberFormatException` and returns an `Err` with a message. `inRange` does not throw at all; a port must lie between 1 and 65535, the largest value of a 16-bit port field. The error type here is `String`, a message for a person, which is fine for a small program. The [railway](#railway) section uses the better choice for larger ones, a sealed interface of error records that code can inspect.

A `Result` cannot be used by accident. There is no `getValue()` that throws on an `Err`; to reach the value, the code must say what happens in the other case, and a `switch` with record patterns does that, with the compiler checking that both cases are present. A method that handles only `Ok` does not compile, and javac reports that "the switch expression does not cover all possible input values".

<details><summary>The switch that forgets Err, and the compiler's answer</summary>

```java id="forgot"
    static int portOrDie(Result<Integer, String> port) {
        return switch (port) {
            case Result.Ok<Integer, String>(var p) -> p;
        };
    }
```

```text id="forgot-err" output-of="forgoterr"
ForgotErr.java:8: error: the switch expression does not cover all possible input values
        return switch (port) {
               ^
```

</details>

This is the most important difference from an unchecked exception. The failure is part of the type, and reaching the value without handling it does not compile, although Java still lets a caller discard a returned `Result` unread.

## Working with results {#working-with-results}

Writing a `switch` at every use of a `Result` would be tiresome. A handful of default methods capture the common cases, and each is a two-case `switch` written once. The two most important are `map` and `flatMap`:

```java id="map-flatmap"
    default <U> Result<U, E> map(Function<? super T, ? extends U> f) {
        return switch (this) {
            case Ok<T, E>(var value) -> new Ok<>(f.apply(value));
            case Err<T, E>(var error) -> new Err<>(error);
        };
    }

    default <U> Result<U, E> flatMap(
            Function<? super T, ? extends Result<U, E>> f) {
        return switch (this) {
            case Ok<T, E>(var value) -> f.apply(value);
            case Err<T, E>(var error) -> new Err<>(error);
        };
    }
```

**map** applies a function to the value of an `Ok` and passes an `Err` through untouched. The function never sees an error and never needs to. Notice that the `Err` case builds a new `Err` instead of returning `this`. Here `this` is a `Result<T, E>` while the method must return a `Result<U, E>`, and although both hold the same error, they are different types, which Java will not convert into each other without an unchecked cast.

**flatMap** is for a next step that can fail as well. Applying `inRange` to a parsed number with `map` would give a `Result` nested inside a `Result`. `flatMap` takes a function that itself returns a `Result` and returns that result directly. In `port`, when parsing fails, `inRange` never runs and the parse error is the outcome. This is the same `flatMap` that [Optional](/optional-done-right) and [streams](/stream-intermediate-operations#flatmap) have, with the same meaning: apply a function that returns a container, and do not nest the containers.

**fold** leaves the `Result`. Every result must eventually become something else, such as a message or a line of output. `fold(onOk, onErr)` takes one function for each case and returns what the matching one returns: the `switch` of the previous section, written as a method. The demo below sends three inputs through `port`, maps a good port to a URL and folds both cases into a line. It prints `ok:    http://localhost:8080` for the first input, `error: not a number: '80x'` for the second, and `error: out of range: 70000` for the third.

The error side has operations too. `mapError` transforms an error and passes a value through, the mirror image of `map`. `recover` turns an error into a value, so its result is always an `Ok`. `orElse` and `toOptional` leave the `Result` when a default or an `Optional` is enough. On the input `"eighty"`, `mapError` adds a `config: ` prefix to the message, `recover(e -> 80)` gives `Ok[value=80]`, `orElse(80)` gives 80, and `toOptional()` gives an empty `Optional`.

<details><summary>fold, recover, orElse and toOptional, with the demo and its output</summary>

```java id="fold-recover"
    default <R> R fold(Function<? super T, ? extends R> onOk,
                       Function<? super E, ? extends R> onErr) {
        return switch (this) {
            case Ok<T, E>(var value) -> onOk.apply(value);
            case Err<T, E>(var error) -> onErr.apply(error);
        };
    }

    default Result<T, E> recover(Function<? super E, ? extends T> f) {
        return switch (this) {
            case Ok<T, E> ok -> ok;
            case Err<T, E>(var error) -> new Ok<>(f.apply(error));
        };
    }

    default T orElse(T other) {
        return switch (this) {
            case Ok<T, E>(var value) -> value;
            case Err<T, E> _ -> other;
        };
    }

    default Optional<T> toOptional() {
        return fold(Optional::of, _ -> Optional.empty());
    }
```

```java id="result-demo"
        for (String input : List.of("8080", "80x", "70000")) {
            String line = port(input)
                    .map(p -> "http://localhost:" + p)
                    .fold(url -> "ok:    " + url,
                          why -> "error: " + why);
            System.out.println(line);
        }

        Result<Integer, String> bad = port("eighty");
        System.out.println(bad.mapError(e -> "config: " + e));
        System.out.println(bad.recover(e -> 80));
        System.out.println(bad.orElse(80) + " " + bad.toOptional());
```

```text id="result-demo-out" output-of="resultdemo"
ok:    http://localhost:8080
error: not a number: '80x'
error: out of range: 70000
Err[error=config: not a number: 'eighty']
Ok[value=80]
80 Optional.empty
```

</details>

`orElse` uses the unnamed pattern `Err<T, E> _`, which says that only the presence of an error matters. The finished type adds three conveniences that later sections use, `isOk`, `stream` and `orElseThrow`, and comes to about 130 lines in which every method is a pattern `switch` or a call to one.

> [!WARNING]
> `orElse` evaluates its argument. `result.orElse(expensiveDefault())` computes the default even when the result is an `Ok`, exactly as `Optional.orElse` does. When the default is costly or has side effects, compute it only in the error case, for example with `fold(v -> v, e -> expensiveDefault())`.

<Quiz id="q2" />

## Railway-oriented programming {#railway}

A program that uses `Result` consistently has a recognizable shape, usually drawn as a railway with two tracks. Values travel on the upper track. Each step is a switch that either sends its result onward on the upper track or diverts it to the lower track, where errors travel. Once on the lower track, a result stays there and passes every later step. At the end, `fold` joins the two tracks.

Take a money transfer given as a command such as `checking savings 120.00`. The command must be parsed into three words, validated (two different accounts and a positive amount), and posted, which fails when the source account does not have the money. What can go wrong is written down first, as data: a sealed interface `TransferError` with three records, `Malformed` holding the command, `Invalid` holding a reason, and `Declined` holding the account and the missing amount. Each step is then an ordinary method that returns a `Result` with this error type, and the transfer is three switches on one line of track, followed by an exhaustive `switch` that turns each kind of error into a message:

```java id="railway"
    static Result<Receipt, TransferError> transfer(
            String command, Map<String, BigDecimal> balances) {
        return parse(command)
                .flatMap(Railway::validate)
                .flatMap(t -> post(t, balances));
    }

    static String explain(TransferError error) {
        return switch (error) {
            case Malformed(var text) -> "cannot read '" + text + "'";
            case Invalid(var reason) -> "invalid: " + reason;
            case Declined(var account, var missing) ->
                    account + " is short by " + missing;
        };
    }
```

![A railway diagram. A solid upper track carries values from left to right through three switch boxes labelled parse, validate and post. Below each switch a curved branch leads down to a dashed lower track, labelled Err, which carries errors. Under the three branches are the error kinds each switch can produce: Malformed under parse, Invalid under validate and Declined under post. On the right both tracks end in a tall box labelled fold, which joins them.](figures/railway-transfer.svg)

*Figure 1. The transfer as a railway. Each step keeps a value on the upper track or diverts an error to the lower one; fold joins the tracks at the end.*

The demo runs five commands against an account `checking` that holds 300.00:

| Command | Leaves at | Prints |
|---|---|---|
| `checking savings 120.00` | (stays on) | `done: 180.00 left` |
| `checking savings` | parse | `cannot read 'checking savings'` |
| `checking checking 5` | validate | `invalid: same account twice` |
| `checking savings -5` | validate | `invalid: amount must be positive` |
| `checking savings 500.00` | post | `checking is short by 200.00` |

After a failure, no further step runs. There is no `if` in `transfer` and no `try`, yet every failure is handled, and the method reads as the happy path. Because `explain` switches over a sealed type, a fourth kind of error would not compile until someone decides what to say about it. Each command starts from the same balance of 300.00, since `post` computes the new balance without storing it.

<details><summary>The error type, the three steps and the demo, with the output</summary>

```java id="transfer-error"
/** Everything that can go wrong with a transfer, as data. */
public sealed interface TransferError {
    record Malformed(String command) implements TransferError { }
    record Invalid(String reason) implements TransferError { }
    record Declined(String account, BigDecimal missing)
            implements TransferError { }
}
```

```java id="railway-steps"
    static Result<Request, TransferError> parse(String command) {
        String[] w = command.strip().split("\\s+");
        return w.length == 3
                ? ok(new Request(w[0], w[1], w[2]))
                : err(new Malformed(command));
    }

    static Result<Transfer, TransferError> validate(Request r) {
        if (r.from().equals(r.to())) {
            return err(new Invalid("same account twice"));
        }
        return Result.attempt(() -> new BigDecimal(r.amount()))
                .<TransferError>mapError(
                        _ -> new Invalid("bad amount " + r.amount()))
                .flatMap(n -> n.signum() > 0
                        ? ok(new Transfer(r.from(), r.to(), n))
                        : err(new Invalid("amount must be positive")));
    }

    static Result<Receipt, TransferError> post(
            Transfer t, Map<String, BigDecimal> balances) {
        BigDecimal left = balances.getOrDefault(t.from(),
                BigDecimal.ZERO).subtract(t.amount());
        return left.signum() >= 0
                ? ok(new Receipt(t, left))
                : err(new Declined(t.from(), left.negate()));
    }
```

```java id="railway-run"
        var balances = Map.of("checking", new BigDecimal("300.00"));
        for (String command : List.of(
                "checking savings 120.00",
                "checking savings",
                "checking checking 5",
                "checking savings -5",
                "checking savings 500.00")) {
            System.out.println(transfer(command, balances).fold(
                    r -> "done: " + r.balanceLeft() + " left",
                    Railway::explain));
        }
```

```text id="railway-out" output-of="railway"
done: 180.00 left
cannot read 'checking savings'
invalid: same account twice
invalid: amount must be positive
checking is short by 200.00
```

</details>

One detail of `validate` is worth a closer look. It turns the amount into a `BigDecimal` with `Result.attempt`, which runs code that may throw and returns any exception as an `Err` (the [boundary](#boundary) section shows how), and then maps that error to an `Invalid`. The call is written `.<TransferError>mapError(...)` with an explicit type witness. Without it, Java infers `Result<BigDecimal, Invalid>` from the lambda, and because generic types are [invariant](/generics-in-java#variance), that is not a `Result<BigDecimal, TransferError>`. The rest of the chain would then carry the narrower error type, and the method's `return` would not compile.

Every operation of the previous section has a place in the picture. `map` lays a one-track function on the upper track, `flatMap` installs a switch, `mapError` works on the lower track only, and `recover` connects the lower track back to the upper one.

![Four small railway diagrams in a grid, each with a solid value track on top and a dashed error track below. map(f): a box f sits on the value track only. flatMap(f): a box f on the value track with a branch curving down to the error track. mapError(g): a box g sits on the error track only. recover(g): the error track curves up through a box g and joins the value track.](figures/railway-adapters.svg)

*Figure 2. The four adapters. The solid line is the value track and the dashed line the error track.*

Why not throw a checked exception instead? It puts the failure in the signature, which solves the first of the four problems and none of the others: control still jumps, the first failure still ends a stream, and the stack is still recorded. Worse, the standard functional interfaces cannot throw checked exceptions, so such a method cannot be passed to `map` at all. [Checked exceptions and lambdas](/checked-exceptions-and-lambdas) is about that problem, and one of its solutions is to lift such a method into a `Result`.

<Quiz id="q3" />

## Either versus Result {#either}

[Algebraic data types](/algebraic-data-types) built `Either<L, R>`, a `Left` or a `Right` with `fold` and `map`. Structurally, `Result` is the same type, a sum of two generic records, and a conversion in each direction loses nothing. The copy of `Either` used here adds `flatMap` on the right side, `mapLeft` and `swap`.

The differences are in the names. `Either` is neutral: `Left` and `Right` mean nothing, so the type does not say which side is a failure. Putting the "right" answer on the right, the side that `map` and `flatMap` work on, is only a convention, and `Either` is just as useful when neither side is an error. `Result` states its purpose, and a reader who has never seen the type can guess what `Result<Port, String>` means.

The conversions show the one trap. The error is the first type argument of `Either` but the second of `Result`, so a `Result<T, E>` corresponds to an `Either<E, T>`:

- `toEither` is `result.fold(Right::new, Left::new)`;
- `toResult` is `either.fold(Result::err, Result::ok)`.

Both type parameters are often `String`, so a conversion that forgets the swap still compiles and silently turns error messages into values. Converted correctly, `port("8080")` becomes `Right[value=8080]` and comes back as `Ok[value=8080]`. Swapping the `Either` made from `port("80x")` moves its message to the right side, where code would treat it as a value: `Right[value=not a number: '80x']`.

An `Either` that is not about errors reads naturally where a `Result` would call one of the two cases a failure. An account can be given by number or by name, so `accountKey("1042")` is a `Left` holding the number 1042, and `accountKey("Assets:Checking")` is a `Right` holding the name.

<details><summary>The added Either methods and the demo, with the output</summary>

```java id="either-more"
    default <S> Either<L, S> flatMap(
            Function<? super R, ? extends Either<L, S>> f) {
        return fold(Left::new, f::apply);
    }

    default <K> Either<K, R> mapLeft(
            Function<? super L, ? extends K> f) {
        return fold(l -> new Left<>(f.apply(l)), Right::new);
    }

    default Either<R, L> swap() {
        return fold(Right::new, Left::new);
    }
```

```java id="either-demo"
    static <T, E> Either<E, T> toEither(Result<T, E> result) {
        return result.fold(Right::new, Left::new);
    }

    static <L, R> Result<R, L> toResult(Either<L, R> either) {
        return either.fold(Result::err, Result::ok);
    }

    /** Neither side is an error: an id is a number or a name. */
    static Either<Integer, String> accountKey(String text) {
        return text.chars().allMatch(Character::isDigit)
                ? new Left<>(Integer.parseInt(text))
                : new Right<>(text);
    }

        Result<Integer, String> port = ResultDemo.port("8080");
        Either<String, Integer> same = toEither(port);
        System.out.println(port + " -> " + same + " -> "
                + toResult(same));
        System.out.println(toEither(ResultDemo.port("80x")).swap());
        for (String key : List.of("1042", "Assets:Checking")) {
            String how = accountKey(key).fold(
                    n -> "by number " + n, s -> "by name " + s);
            System.out.println(how);
        }
```

```text id="either-out" output-of="eitherdemo"
Ok[value=8080] -> Right[value=8080] -> Ok[value=8080]
Right[value=not a number: '80x']
by number 1042
by name Assets:Checking
```

</details>

Use `Result` for operations that succeed or fail, as the rest of this series does. Keep `Either` for a genuine choice between two kinds of value, and for code that must work with a library that uses it.

<Quiz id="q4" />

## Validation: collecting every error {#validation}

A sign-up form has a user name, an e-mail address and an age. Validated with `Result` and `flatMap`, it reports the first problem and stops, because `flatMap` runs the next step only when the previous one succeeded. That is right for the transfer, where validating a command that could not be parsed makes no sense. It is wrong for the form, whose three checks do not depend on each other: the person filling it in wants to hear about all three problems at once.

A `Validation<E, T>` is a `Result` whose error side is a non-empty list. `Valid` holds a value. `Invalid` holds a `List<E>`, which its compact constructor copies and refuses to accept when empty. The method `errors()` returns the errors, or an empty list for a valid value. The error type comes first, as in `Either`. `map`, `mapError` and `fold` work as they do for `Result`. What is new is the way two validations combine: if both are valid, a function combines their values, and otherwise the result is invalid and holds the errors of both, in order.

```java id="map2"
    /** Independent checks: both run, and all their errors are kept. */
    static <E, A, B, R> Validation<E, R> map2(
            Validation<E, A> va, Validation<E, B> vb,
            BiFunction<? super A, ? super B, ? extends R> f) {
        if (va instanceof Valid<E, A>(var a)
                && vb instanceof Valid<E, B>(var b)) {
            return new Valid<>(f.apply(a, b));
        }
        return new Invalid<>(concat(List.of(va, vb)));
    }

    private static <E> List<E> concat(
            List<? extends Validation<E, ?>> checks) {
        List<E> errors = new ArrayList<>();
        for (var check : checks) {
            errors.addAll(check.errors());
        }
        return errors;
    }
```

The two `instanceof` record patterns joined by `&&` read as "if both are valid". Because `errors()` of a valid check is empty, concatenating the errors of every input gives exactly the errors that exist. The same idea gives `map3` and `map4`. Java cannot abstract over the number of arguments of a generic function, so libraries write these methods out up to some fixed number, with small interfaces such as `Function3` for the combining function. An instance form, `combine`, calls `map2(this, other, f)` in the style of `CompletableFuture.thenCombine`.

The form's checks are three small functions. The user name must be 3 to 16 lowercase letters or digits, starting with a letter. The e-mail address must contain exactly one `@`, not at the start, and at least one character between the `@` and the first dot after it. These two are independent tests of a string. The age check has two steps that do depend on each other, since there is no point checking the range of something that is not a number, so it uses `flatMap`, which `Validation` also has and which stops at the first error exactly as `Result`'s does. Combining the three checks is a single call to `map3` with `Signup::new` as the combining function. For comparison, a method `firstProblem` chains the same three checks with `Result.flatMap`.

![Two panels. Top panel, titled "map3: every check runs": three boxes for the inputs user Ada!, email ada.site and age twelve, each marked as failing, with arrows leading down into one result box that says Invalid with 3 errors, listing user: 3 to 16 lowercase letters or digits, email: not an address and age: not a number. Bottom panel, titled "flatMap: stops at the first error": the same three boxes joined left to right; the user box fails, and the email and age boxes are greyed out and marked as skipped. The result box says Err with 1 error, the user message.](figures/validation-vs-flatmap.svg)

*Figure 3. The same bad sign-up checked two ways. Independent checks combined with map3 report every problem; a chain of flatMap calls stops at the first.*

On the input `Ada!`, `ada.site` and `twelve`, the combined version reports three errors, one for each field, while the chained version reports only the user name. The combined version is also shorter, and it shows the structure of the form: three independent fields, and a constructor to call when all are present. A user `bob` who gives his age as 12 gets the single error `age: must be 18 or over`.

<details><summary>The Validation type, its flatMap and the sign-up checks, with the output</summary>

```java id="validation-type"
/** A value, or every reason it is not valid (never an empty list). */
public sealed interface Validation<E, T> {

    record Valid<E, T>(T value) implements Validation<E, T> {
        public Valid {
            Objects.requireNonNull(value, "value");
        }
    }

    record Invalid<E, T>(List<E> errors) implements Validation<E, T> {
        public Invalid {
            errors = List.copyOf(errors);
            if (errors.isEmpty()) {
                throw new IllegalArgumentException("no errors");
            }
        }
    }

    static <E, T> Validation<E, T> valid(T value) {
        return new Valid<>(value);
    }

    static <E, T> Validation<E, T> invalid(E error) {
        return new Invalid<>(List.of(error));
    }

    /** The errors, or an empty list when valid. */
    default List<E> errors() {
        return switch (this) {
            case Valid<E, T> _ -> List.of();
            case Invalid<E, T>(var errors) -> errors;
        };
    }

    /** A dependent check: runs only if this one passed. */
    default <U> Validation<E, U> flatMap(
            Function<? super T, ? extends Validation<E, U>> f) {
        return switch (this) {
            case Valid<E, T>(var value) -> f.apply(value);
            case Invalid<E, T>(var errors) -> new Invalid<>(errors);
        };
    }
```

```java id="signup"
    static Validation<String, String> user(String s) {
        return s.matches("[a-z][a-z0-9]{2,15}")
                ? valid(s)
                : invalid("user: 3 to 16 lowercase letters or digits");
    }

    static Validation<String, String> email(String s) {
        int at = s.indexOf('@');
        return at > 0 && at == s.lastIndexOf('@')
                       && s.indexOf('.', at) > at + 1
                ? valid(s)
                : invalid("email: not an address: " + s);
    }

    static Validation<String, Integer> age(String s) {
        return Validation.fromResult(ResultDemo.parseInt(s))
                .mapError(e -> "age: " + e)
                .flatMap(n -> n >= 18
                        ? valid(n)
                        : invalid("age: must be 18 or over"));
    }

    static Validation<String, Signup> signup(String user, String email,
                                             String age) {
        return Validation.map3(user(user), email(email), age(age),
                               Signup::new);
    }

    static Result<Signup, List<String>> firstProblem(
            String user, String email, String age) {
        return user(user).toResult().flatMap(u ->
               email(email).toResult().flatMap(e ->
               age(age).toResult().map(a -> new Signup(u, e, a))));
    }

        System.out.println(show(signup("ada", "ada@site.org", "36")));
        System.out.println(show(signup("Ada!", "ada.site", "twelve")));
        System.out.println(show(signup("bob", "bob@site.org", "12")));
        System.out.println(firstProblem("Ada!", "ada.site", "twelve"));
```

```text id="signup-out" output-of="signupcheck"
valid: Signup[user=ada, email=ada@site.org, age=36]
invalid:
  user: 3 to 16 lowercase letters or digits
  email: not an address: ada.site
  age: not a number: 'twelve'
invalid:
  age: must be 18 or over
Err[error=[user: 3 to 16 lowercase letters or digits]]
```

</details>

A list of validations combines in the same way. `sequence` turns a `List<Validation<E, T>>` into a `Validation<E, List<T>>`: the list of values when every check passed, and every error of every check when any of them failed. The statement import at the end of the chapter uses it on the rows of a file.

Why does `flatMap` stop while `map2` keeps going? With `flatMap`, the second step is a function of the first value, so it cannot even be called until the first step has succeeded. With `map2`, both inputs are given up front and neither depends on the other, so both can run and both sets of errors can be kept. Types with a lawful `flatMap` are called [monads](/monoids-functors-monads#monads), and types whose independent values combine with a `map2` are called [applicative functors](/monoids-functors-monads#applicatives). Every monad is applicative, because `map2` can be written with `flatMap`, and that version is exactly the fail-fast `firstProblem`. `Validation` deliberately makes the other choice: its `map2` disagrees with its own `flatMap` in order to keep every error. The errors must combine associatively, as list concatenation does, so `map2(map2(a, b), c)` and `map2(a, map2(b, c))` give the same errors in the same order. [Monoids, functors and monads](/monoids-functors-monads) gives these ideas their names and laws.

<Quiz id="q5" />

## Results in streams {#results-in-streams}

Mapping a stream of inputs through a function that returns a `Result` gives a stream of results. Nothing is lost and every input has an outcome; what remains is to separate the outcomes. For the five inputs of the first section, `port` gives two `Ok` results, 8080 and 443, and three `Err` results.

The first tool is [`partitioningBy`](/collectors-in-depth#partitioning) with `Result::isOk` as the predicate. It works, but both halves are still lists of `Result`, and every consumer has to unwrap each element again although it already knows which case it holds. A collector that unwraps while it separates is better. [`teeing`](/collectors-in-depth#teeing) (Java 12) sends each element to two collectors at once, and `flatMapping` (Java 9) lets each of them keep only the elements it wants, as streams of zero or one element:

```java id="splitting"
    record Split<T, E>(List<T> oks, List<E> errors) { }

    static <T, E> Collector<Result<T, E>, ?, Split<T, E>> splitting() {
        return teeing(
                flatMapping(Result::stream, toList()),
                flatMapping(r -> r.fold(_ -> Stream.<E>empty(),
                                        Stream::of),
                            toList()),
                Split::new);
    }
```

`Result::stream` is one of the three conveniences: a stream holding the value of an `Ok`, or an empty stream for an `Err`. The second collector does the opposite with `fold`. Collecting the five results with `splitting()` gives the ports `[8080, 443]` and the three error messages, each list in input order.

With `Result::stream`, keeping only the successes is a `flatMap`, exactly like `flatMap(Optional::stream)`. Summing the good ports this way gives 8523. Sometimes a partial result is useless, and a batch should succeed as a whole or not at all. Then the list of results should become a result of a list. That is `sequence` again, written for `Result` as a loop that returns the first `Err` it meets, since a `Result` has room for only one error. On the five inputs it returns `Err[error=not a number: '80x']`, and on the inputs 22, 80 and 443 it returns `Ok[value=[22, 80, 443]]`.

<details><summary>partitioningBy, flatMap and sequence, with the output</summary>

```java id="stream-sequence"
    /** All Ok: the list of values. Otherwise: the first Err. */
    static <T, E> Result<List<T>, E> sequence(
            List<Result<T, E>> results) {
        List<T> values = new ArrayList<>();
        for (var result : results) {
            switch (result) {
                case Result.Ok<T, E>(var value) -> values.add(value);
                case Result.Err<T, E>(var error) -> {
                    return Result.err(error);
                }
            }
        }
        return Result.ok(List.copyOf(values));
    }
```

```java id="stream-main"
        List<Result<Integer, String>> results =
                Stream.of("8080", "80x", "443", "", "70000")
                      .map(ResultDemo::port)
                      .toList();

        Map<Boolean, List<Result<Integer, String>>> byOutcome =
                results.stream().collect(partitioningBy(Result::isOk));
        System.out.println(byOutcome.get(true));

        Split<Integer, String> split =
                results.stream().collect(splitting());
        System.out.println("ports  " + split.oks());
        System.out.println("errors " + split.errors());

        int sum = results.stream()
                .flatMap(Result::stream)
                .mapToInt(Integer::intValue)
                .sum();
        System.out.println("sum of good ports: " + sum);

        System.out.println(sequence(results));
        System.out.println(sequence(Stream.of("22", "80", "443")
                .map(ResultDemo::port).toList()));
```

```text id="stream-out" output-of="streamresults"
[Ok[value=8080], Ok[value=443]]
ports  [8080, 443]
errors [not a number: '80x', not a number: '', out of range: 70000]
sum of good ports: 8523
Err[error=not a number: '80x']
Ok[value=[22, 80, 443]]
```

</details>

The three shapes answer three questions. `splitting` says which inputs failed and which did not. `flatMap(Result::stream)` gives what can be used and drops the errors, so use it only where that is acceptable, or after logging them. `sequence` says whether all of it can be used, with `Result` for the first error or `Validation` for all of them.

<Quiz id="q6" />

## From exceptions to results at the boundary {#boundary}

The JDK and nearly every library report failure by throwing. A program that uses results inside therefore has a boundary where exceptions become results, and usually a second one where results become exceptions, HTTP responses or exit codes again. Both should be thin and explicit.

`Result.attempt` runs a `Callable` and turns any exception into an `Err`. It suits calls where anything that goes wrong is a failure of the operation: reading a file that does not exist gives an `Err` holding a `NoSuchFileException`. It catches `Exception` and lets every `Error` propagate, because a `StackOverflowError` or an `OutOfMemoryError` is not a result and should not be dressed up as one. It also treats `InterruptedException` with care. A blocking method that throws it has already cleared the thread's [interrupt flag](/introduction-to-multithreading-in-java#interruption), which is how one thread asks another to stop, so `attempt` sets the flag again before it returns the `Err`. Otherwise the request to stop would be lost without a trace.

For parsing, `attempt` catches too much. When `LocalDate.parse` throws a `DateTimeParseException`, that is an expected failure. When the same call throws a `NullPointerException`, the caller has a bug, and turning it into an `Err` would hide it. The helper `catching` catches only the exception type it is given and lets everything else propagate:

```java id="catching"
    /** Catches only the expected failure; bugs still propagate. */
    static <T, X extends RuntimeException> Result<T, X> catching(
            Class<X> expected, Supplier<? extends T> action) {
        try {
            return Result.ok(action.get());
        } catch (RuntimeException e) {
            if (expected.isInstance(e)) {
                return Result.err(expected.cast(e));
            }
            throw e;
        }
    }

    static Result<LocalDate, String> date(String text) {
        return catching(DateTimeParseException.class,
                        () -> LocalDate.parse(text))
                .mapError(e -> "not a date: " + text);
    }
```

`date("2026-02-28")` gives an `Ok`, and `date("2026-02-30")` gives an `Err`, because `LocalDate.parse` knows that February has no 30th day. `date(null)` escapes as a `NullPointerException` with the message `text`, from a null check inside the JDK. A boundary that lets bugs through is doing its job. The `mapError` in `date` replaces the exception with a domain error at once. An `Exception` is a poor error type to pass around: its hierarchy is open, so no `switch` over it can be exhaustive, and its message was written for a developer, while the error should speak to the person who typed the date.

An `Optional` is a result whose error carries no information, and converting one means supplying it: a lookup of `"GBP"` in a map of exchange rates turns the empty `Optional` into `Err[error=no entry for GBP]`. At the other edge, a framework may expect an exception. `orElseThrow`, which takes a function from the error to an exception, leaves the world of values and builds the exception only when there is an error. Calling it with `IllegalArgumentException::new` on the result of `port("80x")` throws an `IllegalArgumentException` whose message is the parse error.

<details><summary>attempt, the Optional lookup and the demo, with the output</summary>

```java id="attempt"
    /** Runs {@code action}, turning any exception into an Err. */
    static <T> Result<T, Exception> attempt(
            Callable<? extends T> action) {
        try {
            return ok(action.call());
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();   // keep the signal
            return err(e);
        } catch (Exception e) {
            return err(e);
        }
    }
```

```java id="boundary-main"
    static <K, V> Result<V, String> lookup(Map<K, V> map, K key) {
        return Optional.ofNullable(map.get(key))
                .<Result<V, String>>map(Result::ok)
                .orElseGet(() -> Result.err("no entry for " + key));
    }

        Result<String, Exception> file = Result.attempt(
                () -> Files.readString(Path.of("no-such-file.csv")));
        System.out.println(file.mapError(e ->
                e.getClass().getSimpleName() + ": " + e.getMessage()));

        System.out.println(date("2026-02-28") + " "
                           + date("2026-02-30"));
        try {
            date(null);
        } catch (NullPointerException bug) {
            System.out.println("a bug is still an exception: " + bug);
        }

        var rates = Map.of("USD", 0.92);
        System.out.println(lookup(rates, "USD") + " "
                           + lookup(rates, "GBP"));

        try {
            int port = ResultDemo.port("80x")
                    .orElseThrow(IllegalArgumentException::new);
            System.out.println(port);
        } catch (IllegalArgumentException e) {
            System.out.println("thrown at the edge: " + e.getMessage());
        }
```

```text id="boundary-out" output-of="boundary"
Err[error=NoSuchFileException: no-such-file.csv]
Ok[value=2026-02-28] Err[error=not a date: 2026-02-30]
a bug is still an exception: java.lang.NullPointerException: text
Ok[value=0.92] Err[error=no entry for GBP]
thrown at the edge: not a number: '80x'
```

</details>

> [!DEEPER] Going deeper
> Two signatures here repay a careful reading. `catching` is declared for `X extends RuntimeException` because its action is a `Supplier`, and `Supplier.get` cannot throw a checked exception, so only unchecked ones can arrive. `orElseThrow` has a type parameter `X extends Exception`, takes a function from `E` to `X`, and declares `throws X`. The compiler infers `X` from the argument. With `IllegalArgumentException::new` it infers an unchecked type, so callers need no `try`; with a checked exception type, callers must handle it. The `throw` itself sits inside an arm of the `switch` expression, which is legal because an arm may complete by throwing.

<Quiz id="q7" />

## When exceptions are still right {#when-exceptions}

Results replace exceptions that are used as return values. Exceptions remain the right tool in four situations.

- **Bugs.** A `null` where none is allowed, an index out of range or an `IllegalStateException` from a broken invariant cannot be handled meaningfully by any caller, and the stack trace is exactly what the person fixing the bug needs.
- **Broken invariants in constructors.** A constructor cannot return a `Result`. A `Money` or `Account` class that throws on invalid arguments is correct, because inside the program an invalid account is a bug. For input that comes from outside, a factory method that returns a `Result` or a `Validation` can sit in front of the constructor, as the statement import below does.
- **Failures nobody nearby can handle.** When the database is down, the method that runs a query can do nothing useful, and neither can its caller or its caller's caller. An exception carries the failure to the one place that can act, perhaps a request handler that answers with HTTP status 503, without every layer in between mentioning it.
- **Resources.** try-with-resources closes files and connections on every exit, including exceptional ones. Code that manages resources should keep that guarantee and turn the outcome into a `Result` afterwards.

The dividing question is whether the immediate caller will want to decide what happens next. If so, return a `Result`. If the only sensible reaction is to abandon the current unit of work, throw. The [exception design guidelines](/java-exception-handling#guidelines) still apply to everything that stays an exception.

> [!WARNING]
> `Result<T, Exception>` is what `attempt` returns, and it should travel no further than the expression that called `attempt`. Passed around, it keeps the worst property of exceptions, an open set of failures that no `switch` can cover, and adds the inconvenience of results. Convert it to a domain error type with `mapError` in the same expression.

<Quiz id="q8" />

## Libraries, and choosing a representation {#choosing}

The JDK contains no `Result`, `Either` or `Validation`. `Optional` is the nearest relative, and it cannot say why a value is missing. The types in this chapter are small enough to copy into a project, which is what many teams do. Open-source libraries offer richer versions; Vavr, the best-known functional library for Java, has an either type, a type that captures a thrown exception, and an accumulating validation. Names and conventions differ between libraries, most visibly in which type argument is the error. Before adopting one, check whether its types are sealed, so that pattern matching over them is exhaustive, whether its error type is yours or fixed to `Throwable`, and whether the whole team will use it, since a result type that half of the code base ignores does more harm than none.

| When the failure is | Use |
|---|---|
| a bug or a broken invariant | an unchecked exception |
| unrecoverable nearby (I/O, the database is down) | an exception, caught at the top of the unit of work |
| an absence that needs no explanation | `Optional` |
| an expected outcome with a reason | `Result<T, E>` with a sealed error type |
| one of several independent problems | `Validation<E, T>` |
| a choice between two kinds of value | `Either<L, R>` |
| thrown by a library | `attempt` or `catching`, then `mapError` |

## Importing a bank statement {#statement-import}

Banks let customers download a statement as a CSV file, and a small ledger program should be able to import it. Each row has five fields (date, description, amount, currency, and the account to book against) and becomes a transaction between that account and the bank account. The importer must report every problem with its line number, so that the file can be fixed in one pass, and it imports nothing unless everything is valid, because half a statement is worse than none.

An error is a record `ImportError(line, field, message)`. The domain types `Account` and `Money` already validate themselves by throwing, so the field checks call their constructors and parsers through a small helper that catches exactly the two exception types those throw, `IllegalArgumentException` and `DateTimeException`. A row combines four independent checks with `map4`: date, description, money and account. The money check combines amount and currency and then, with `flatMap`, refuses an amount with more decimals than the currency allows, since `Money` would silently round `12.345` EUR. A row with the wrong number of fields reports only that problem. Finally, `sequence` turns the row validations into one validation of the whole file.

<details><summary>The row, money and file checks, and the demo, with the output</summary>

```java id="import-row"
    public static Validation<ImportError, List<Transaction>> read(
            Account bank, List<String> lines) {
        if (lines.isEmpty() || !lines.getFirst().strip()
                                        .equals(HEADER)) {
            return invalid(new ImportError(1, "header",
                    "expected " + HEADER));
        }
        var rows = IntStream.range(1, lines.size())
                .filter(i -> !lines.get(i).isBlank())
                .mapToObj(i -> row(bank, i + 1, lines.get(i)))
                .toList();
        return Validation.sequence(rows);
    }

    public static Validation<ImportError, Transaction> row(
            Account bank, int line, String text) {
        String[] f = text.split(",", -1);
        if (f.length != 5) {
            return invalid(new ImportError(line, "row",
                    "expected 5 fields, found " + f.length));
        }
        return Validation.map4(
                date(line, f[0]), description(line, f[1]),
                money(line, f[2], f[3]), account(line, f[4]),
                (date, what, amount, other) -> new Transaction(
                        date, what, new Cleared(date),
                        List.of(new Posting(other, amount.negate()),
                                new Posting(bank, amount))));
    }

    public static Validation<ImportError, Money> money(
            int line, String amount, String currency) {
        var number = field(line, "amount", "not a number", amount,
                           BigDecimal::new);
        var code = field(line, "currency", "unknown currency",
                         currency, Currency::getInstance);
        return number.combine(code, (n, c) -> exact(line, n, c))
                     .flatMap(checked -> checked);
    }

    /** Money would round 12.345 EUR silently; refuse it instead. */
    private static Validation<ImportError, Money> exact(
            int line, BigDecimal n, Currency c) {
        return n.scale() <= c.getDefaultFractionDigits()
                ? valid(new Money(n, c))
                : invalid(new ImportError(line, "amount",
                        "too many decimals for " + c + ": " + n));
    }
```

```java id="import-files"
    static final String GOOD = """
            date,description,amount,currency,account
            2026-03-02,Farmers market,-31.20,EUR,Expenses:Food:Groceries
            2026-03-05,Salary,2500.00,EUR,Income:Salary

            2026-03-31,Rent,-950,EUR,Expenses:Rent
            """;

    static final String BAD = """
            date,description,amount,currency,account
            2026-03-02,Farmers market,-31.20,EUR,Expenses:Food:Groceries
            2026-02-30,Bakery,-4.10,EUR,Expenses:Food
            2026-03-05, ,12.345,EUR,Expenses:food
            2026-03-06,Taxi,-18.00,EURO,Expenses:Travel
            2026-03-07,Refund,EUR,Assets:Card
            """;
```

```text id="import-out" output-of="importdemo"
3 imported
  2026-03-02 Farmers market: Expenses:Food:Groceries 31.20 EUR
  2026-03-05 Salary: Income:Salary -2500.00 EUR
  2026-03-31 Rent: Expenses:Rent 950.00 EUR
nothing imported, 6 errors
  line 3, date: not a date '2026-02-30'
  line 4, description: empty
  line 4, amount: too many decimals for EUR: 12.345
  line 4, account: not an account 'Expenses:food'
  line 5, currency: unknown currency 'EURO'
  line 6, row: expected 5 fields, found 4
nothing imported, 1 error
  line 1, header: expected date,description,amount,currency,account
```

</details>

The bad statement has a header and five rows, and the importer finds six errors:

| Line | Field | Problem |
|---|---|---|
| 3 | date | `2026-02-30` is not a date |
| 4 | description | empty |
| 4 | amount | too many decimals for EUR: `12.345` |
| 4 | account | `Expenses:food` is not an account name |
| 5 | currency | unknown currency `EURO` |
| 6 | row | expected 5 fields, found 4 |

Line 4 has three problems, and all three are reported. Line 3 has the right shape for a date and still names a day that does not exist. In the good statement a blank line is skipped but still counted, so the rent row counts as line 5, the number an editor would show. A file whose first line is not the expected header gets a single error for line 1 and no row checks at all.

**Problem.** Write `map2` for `Result`, using `flatMap` and `map`. Which error does it report when both arguments fail, and why can it not report both?

> [!SOLUTION] Show solution
>
> 1. Take the first result's value with `flatMap`, then the second's with `map`, and apply the combining function to both: `ra.flatMap(a -> rb.map(b -> g(a, b)))`, where `g(a, b)` stands for `f.apply(a, b)`.
> 2. If `ra` is an `Err`, `flatMap` returns it at once and the lambda never runs, so `rb` is never looked at.
> 3. If `ra` is an `Ok` and `rb` is an `Err`, `map` passes the `Err` of `rb` through.
> 4. When both fail, the result is therefore the error of `ra`. A `Result` holds a single error, so even a version written with a `switch` over both arguments would have to choose one; keeping both needs an error type that can hold several, which is what `Validation` provides.
