---
title: "Case Study: A Parser Combinator Library"
slug: "parser-combinators"
date: "2026-12-14"
updated: "2026-12-14"
description: "A parser is a function from text and a position to a value or a failure. This chapter grows a small parser combinator library in Java from that one idea, with error messages that give a line and a column, a recursive calculator grammar and a complete JSON parser."
tags: [java, parser-combinators, parsing, flatmap, sealed-interfaces, records, json, recursion, error-messages]
series: "Java"
series_order: 62
teaches: [parser-as-function, parser-primitives, parser-combinators-core, parse-error-positions, recursive-grammars-lazy-references, json-parser-with-combinators]
mentions: [context-free-grammar, recursive-descent, parser-generators, monads, applicatives, monoids, result-type, json-value-adt, supplier-as-thunk, sealed-interfaces-with-records, record-patterns, pattern-matching-switch, class-initialization-failures, helpful-null-pointer-messages, regex-basics, effectively-final-capture, property-based-testing, jmh-benchmarking]
prerequisites: [sealed-interfaces-with-records, record-patterns, pattern-matching-switch, result-type, supplier-as-thunk, json-value-adt]
merged_from: []
---

Sooner or later a program meets a text format that no library parses for it: a configuration file, a command line, a small query language, opening hours typed by a user. `String.split` and regular expressions work until the format nests, or until a user asks where in a long file the mistake is. A parser generator such as ANTLR handles large grammars, at the price of a grammar file, a build step and generated code.

This chapter builds the approach in between, a **parser combinator** library. A parser is an ordinary function, and a combinator is a higher-order function that takes parsers and returns a new parser. A grammar then becomes a handful of Java constants, and each constant reads almost like the grammar rule it implements. The core of the library is two small files, and it uses only ideas from earlier chapters: functional interfaces, sealed interfaces of records, pattern matching for `switch`, and the `Result` type. By the end of the chapter it evaluates arithmetic expressions and reads complete JSON documents, and its error messages name a line, a column and what would have been accepted there.

**Prerequisites:** [sealed types](/sealed-types) and [records](/java-records) for the result type, [type patterns](/switch-and-pattern-matching) and [record patterns](/record-and-unnamed-patterns) for taking results apart, [errors as values](/errors-as-values) for `Result`, and [laziness](/laziness-and-memoization) for a `Supplier` used as a thunk. Grammars and hand-written recursive descent are the subject of [Having fun with parsers](/having-fun-with-parsers). The code needs Java 21 or later, because it matches record patterns inside `switch`, which became final in Java 21.

## A parser is a function {#functions}

What does a parser do? It looks at some input, starting at a position, and either recognizes something there or does not. If it does, it produces a value, such as a number, a time or a list, and it tells the caller where the unread input begins, so that the next parser can continue from there. If it does not, it reports where it stopped and what it would have accepted.

That description is a function type, and in Java a function type is a functional interface. `Parser<T>` has a single abstract method, `parse(String input, int position)`, which returns a `ParseResult<T>`.

<details><summary>The Parser interface</summary>

```java id="parser-iface"
@FunctionalInterface
public interface Parser<T> {

    ParseResult<T> parse(String input, int position);
}
```

</details>

The result is one of exactly two things, each with its own data. A sealed interface of two records says precisely that, and it is a small [algebraic data type](/algebraic-data-types):

```java id="parse-result"
public sealed interface ParseResult<T> {

    /** The parser matched; the input continues at {@code next}. */
    record Success<T>(T value, int next) implements ParseResult<T> { }

    /** The parser did not match at {@code position}. */
    record Failure<T>(String message, int position,
                      Set<String> expected) implements ParseResult<T> {
        public Failure {
            expected = Collections.unmodifiableSet(
                    new LinkedHashSet<>(expected));  // keeps order
        }
    }
}
```

A `Success` carries the value and the position `next` where the rest of the input begins. A `Failure` carries the position where the parser gave up, the set of things it expected there, and an optional message for failures that are not about a missing token, such as a time slot that ends before it starts. The compact constructor copies the set into a `LinkedHashSet`, because the order in which alternatives were tried is the order in which an error message should list them.

The input is an ordinary `String` and the position is an `int`. Nothing is ever mutated. A parser does not advance a cursor; it returns the next position and leaves the caller to decide what to do with it. That is why a parser can sit in a `static final` constant, be shared between threads, and be combined freely with others.

Since `Parser` is a functional interface, any lambda of the right shape is a parser. Here is one that recognizes a single decimal digit, together with a short test on the input `"42"`:

```java id="first-digit"
public class FirstParser {

    static final Parser<Integer> DIGIT = (in, pos) ->
            pos < in.length() && Character.isDigit(in.charAt(pos))
                    ? new Success<>(in.charAt(pos) - '0', pos + 1)
                    : Failure.expected("digit", pos);

    public static void main(String[] args) {
        System.out.println(DIGIT.parse("42", 0));
        System.out.println(DIGIT.parse("42", 1));
        System.out.println(DIGIT.parse("42", 2));

        // Two digits by hand: the position is threaded through.
        if (DIGIT.parse("42", 0) instanceof Success<Integer>(
                        var a, var p)
                && DIGIT.parse("42", p) instanceof Success<Integer>(
                        var b, var q)) {
            System.out.println(10 * a + b + " ends at " + q);
        }
    }
}
```

<details><summary>What FirstParser prints</summary>

```text id="first-out" output-of="firstparser"
Success[value=4, next=1]
Success[value=2, next=2]
Failure[message=, position=2, expected=[digit]]
42 ends at 2
```

</details>

The first call matches the 4 at position 0 and reports that the input continues at position 1. The second call starts at 1 and ends at 2. At position 2 no input is left, so the parser fails there and says it expected a digit. The last test reads two digits by hand. It needs two calls and two `instanceof` record patterns, and it must pass the position `p` from the first result into the second call before it can print $10 \times 4 + 2 = 42$ and the end position 2.

![The input "42" drawn as two boxes with the positions 0, 1 and 2 marked between and around the characters. Below it, three calls of DIGIT. At position 0 it returns Success with value 4 and next 1. At position 1 it returns Success with value 2 and next 2. At position 2, the end of the input, it returns Failure at position 2 expecting a digit. An arrow shows next = 1 from the first call becoming the start of the second call.](figures/positions.svg)

*Figure 1. A position is a gap between characters. Each success hands its next position to whoever parses next.*

That is the whole problem in miniature. Reading two digits took two calls, two pattern matches and careful bookkeeping of positions, and a date would need far more of the same. The rest of the chapter moves that bookkeeping into a few reusable functions, so that "a digit followed by a digit" can be written as just that.

## Primitive parsers {#primitives}

Four primitive parsers are enough to recognize text, and every other parser is a combination of them.

- `ch(c)` matches one given character, and `string(s)` matches a whole string, tested with `startsWith(s, pos)`. Both name what they expect in quotes, so that a failure can say `expected ':'`.
- `regex(r, name)` matches a [regular expression](/arrays-strings-and-stringbuilder-in-java) at the position. Numbers, names and times are tokens of this kind, and `name` is the word an error message uses for them.
- `eof()` succeeds, with an empty string, only at the end of the input. It lets a grammar say "and nothing else".

Two constant parsers complete the set. `succeed(v)` consumes nothing and always produces `v`, and `fail(message)` consumes nothing and always fails with that message.

The `regex` primitive compiles its pattern once, when the parser is built. Each call creates only a `Matcher`, restricts it to the region from the position to the end of the input, and calls `lookingAt()`, which asks whether the pattern matches at the start of that region. The method `find()` would be wrong here, because it searches forward and would silently skip characters.

All four primitives are **atomic**: they either match completely or fail at the position where they started, without consuming anything. That property decides how [choice](#choice) behaves.

<details><summary>The primitives, and a test on "let x = 42"</summary>

```java id="primitives"
    static Parser<Character> ch(char c) {
        String name = "'" + c + "'";
        return (in, pos) -> pos < in.length() && in.charAt(pos) == c
                ? new Success<>(c, pos + 1)
                : Failure.expected(name, pos);
    }

    static Parser<String> string(String s) {
        String name = "'" + s + "'";
        return (in, pos) -> in.startsWith(s, pos)
                ? new Success<>(s, pos + s.length())
                : Failure.expected(name, pos);
    }

    /** Matches the regex at the position; the name is for errors. */
    static Parser<String> regex(String regex, String name) {
        Pattern pattern = Pattern.compile(regex);  // once, not per call
        return (in, pos) -> {
            Matcher m = pattern.matcher(in).region(pos, in.length());
            return m.lookingAt()
                    ? new Success<>(m.group(), m.end())
                    : Failure.expected(name, pos);
        };
    }

    static Parser<String> eof() {
        return (in, pos) -> pos == in.length()
                ? new Success<>("", pos)
                : Failure.expected("end of input", pos);
    }

    /** Consumes nothing and always succeeds with {@code value}. */
    static <T> Parser<T> succeed(T value) {
        return (in, pos) -> new Success<>(value, pos);
    }

    /** Consumes nothing and always fails with {@code message}. */
    static <T> Parser<T> fail(String message) {
        return (in, pos) -> Failure.because(message, pos);
    }
```

```java id="primitives-run"
        String in = "let x = 42";
        System.out.println(string("let").parse(in, 0));
        System.out.println(ch('x').parse(in, 4));
        System.out.println(regex("[0-9]+", "number").parse(in, 8));
        System.out.println(regex("[0-9]+", "number").parse(in, 0));
        System.out.println(eof().parse(in, 10));
```

```text id="primitives-out" output-of="primitivesdemo"
Success[value=let, next=3]
Success[value=x, next=5]
Success[value=42, next=10]
Failure[message=, position=0, expected=[number]]
Success[value=, next=10]
```

</details>

## Sequencing with map and flatMap {#sequencing}

A **combinator** builds a parser from other parsers. In this library the combinators are default methods of `Parser`, so that a grammar reads from left to right, in the same order as the text it describes.

The first two are familiar from `Optional`, `Stream` and `Result`. `map` transforms the value of a successful parse and leaves the position alone. `flatMap` uses the value to choose the next parser and runs that parser where the first one stopped. A failure passes through both unchanged, re-typed by `cast()`: a `Failure<T>` holds no `T`, so the same data can be the failure of any type.

```java id="flatmap-then"
    default <U> Parser<U> flatMap(
            Function<? super T, ? extends Parser<U>> f) {
        return (in, pos) -> switch (parse(in, pos)) {
            case Success<T>(var value, var next) ->
                    f.apply(value).parse(in, next);
            case Failure<T> failure -> failure.cast();
        };
    }

    /** This, then {@code next}; keeps what {@code next} produced. */
    default <U> Parser<U> then(Parser<U> next) {
        return flatMap(ignored -> next);
    }

    /** This, then {@code next}; keeps what this produced. */
    default Parser<T> skip(Parser<?> next) {
        return flatMap(value -> next.map(ignored -> value));
    }

    /** This, then {@code next}; combines both values. */
    default <U, R> Parser<R> and(Parser<U> next,
            BiFunction<? super T, ? super U, ? extends R> f) {
        return flatMap(a -> next.map(b -> f.apply(a, b)));
    }
```

The position threading of `FirstParser` now lives in exactly one place, the `Success` branch of `flatMap`. The three shortcuts below it cover sequencing in which the second parser does not depend on the first value: `then` keeps the right value, `skip` keeps the left one, and `and` combines both with a function. The two-digit test of `FirstParser` becomes the single expression `DIGIT.and(DIGIT, (a, b) -> 10 * a + b)`, and no position appears in it.

With these, a time of day and an opening slot such as `09:00-12:30` take one line each. `TIME` is a regular expression for hours from 00 to 23 and minutes from 00 to 59, mapped to a `LocalTime`. `SLOT` is a time, a dash that `skip(ch('-'))` requires and throws away, and a second time, combined into a `Slot` record by `and(TIME, Slot::new)`. `SLOTS` is any number of slots separated by commas.

`flatMap` earns its place when a grammar is **context sensitive**, that is, when what comes next depends on what was just read. A length-prefixed string such as `5:hello` (a simplified netstring; the real format also ends with a comma) announces its own length. Its parser reads the digits, converts them to an `int` `n`, requires a colon, and then uses `flatMap` to build, while parsing, a regular expression for exactly `n` characters. On `5:hi` the length promises 5 characters but only 2 follow, so the parser built for 5 fails at position 2, just after the colon.

<details><summary>The slot grammar and the netstring parser</summary>

```java id="slots"
    public record Slot(LocalTime from, LocalTime to) {
        public Slot {
            if (!to.isAfter(from)) {
                throw new IllegalArgumentException(
                        from + "-" + to + " ends before it starts");
            }
        }
    }

    static final Parser<LocalTime> TIME =
            regex("([01][0-9]|2[0-3]):[0-5][0-9]", "time")
                    .map(LocalTime::parse);

    static final Parser<Slot> SLOT =
            TIME.skip(ch('-')).and(TIME, Slot::new);

    static final Parser<List<Slot>> SLOTS =
            SLOT.sepBy(regex(",\\s*", "','"));

    static final Parser<Slot> CHECKED_SLOT =
            TIME.skip(ch('-')).and(TIME, List::of)
                .tryMap(t -> new Slot(t.get(0), t.get(1)))
                .label("time slot");
```

```java id="netstring"
    static final Parser<String> NETSTRING =
            regex("[0-9]+", "length").map(Integer::parseInt)
                    .skip(ch(':'))
                    .flatMap(n -> regex("(?s).{" + n + "}",
                                        n + " characters"));
```

</details>

## Choice and committed failure {#choice}

`or` tries a second parser when the first one fails, but only if the first one failed **without consuming input**, that is, at the position where it started. When both alternatives fail at the start, their failures are merged, so that the message names both of them.

```java id="or"
    /**
     * This, or else {@code other}. The alternative is tried only if
     * this parser failed without consuming input.
     */
    default Parser<T> or(Parser<T> other) {
        return (in, pos) -> switch (parse(in, pos)) {
            case Success<T> success -> success;
            case Failure<T> f when f.position() > pos -> f; // committed
            case Failure<T> f -> switch (other.parse(in, pos)) {
                case Success<T> success -> success;
                case Failure<T> g when g.position() > pos -> g;
                case Failure<T> g -> f.merge(g);
            };
        };
    }
```

A parser that got part of the way into the input is **committed**. Once `{"id"` has been read, the input is an object or it is wrong, and trying to read it as a number instead would only produce a worse error message. This is the rule of Haskell's Parsec library (Leijen and Meijer, 2001), and it is the most important design decision in this library. The positions make it cheap to implement: a failure after consumption is a failure at a position greater than the start, which is what the `when` guards test. `choice(p1, p2, ...)` folds a list of alternatives with `or`.

![Two panels, one above the other. Top: choice of 'Mon', 'Tue' and 'Wed' on the input Thu. Each alternative fails at position 0, where it started, so or tries the next one and merges the expected sets into expected 'Mon', 'Tue' or 'Wed' at 1:1. Bottom: ab.or(ac) on the input ac. The first alternative reads 'a' and moves to position 1, then fails there because it expected 'b'. Position 1 is greater than the start 0, so the failure is committed and ac is never tried; the message is expected 'b' at 1:2.](figures/choice.svg)

*Figure 2. Top: failures at the start are merged. Bottom: a failure after consuming input is committed, so `or` returns it at once.*

> [!WARNING] `or` does not backtrack
> Take `ab = ch('a').then(ch('b'))` and `ac = ch('a').then(ch('c'))`. On the input `"ac"`, the parser `ab.or(ac)` fails with "expected 'b'". The first alternative consumed the `a` and then failed at position 1, so it is committed, and `or` never tries `ac`. The fix is to **left-factor** the grammar, as you would factor $ab + ac$ into $a(b + c)$ in algebra: `ch('a').then(ch('b').or(ch('c')))` reads the shared `a` once and then chooses. Where factoring is impossible, a small `attempt` combinator can turn a committed failure back into one at the start, at the cost of reading the same input twice and of losing the precise message.

<details><summary>The two alternatives in code</summary>

```java id="commit"
        var ab = ch('a').then(ch('b'));
        var ac = ch('a').then(ch('c'));
        show(ab.or(ac), "ac");                  // does not try ac
```

</details>

<Quiz id="q1" />

## Repetition {#repetition}

`many` applies a parser as often as it succeeds and collects the values in a list. It is written as a loop, so a very long list does not exhaust the stack. It stops when the parser succeeds without consuming anything, because such a parser would succeed again at the same position for ever. And if the parser fails half-way through an element, `many` fails too, by the rule of committed failures.

The other repetition combinators are one-line compositions:

- `many1()` requires at least one element.
- `optional()` maps a success to `Optional.of(value)`. If the parser fails without consuming input, it succeeds with `Optional.empty()` and consumes nothing. A failure after consuming input is committed and passes through unchanged.
- `sepBy1(sep)` is one element followed by `sep.then(this).many()`, and `sepBy(sep)` adds the empty list as a fallback.
- `between(open, close)` is `open.then(this).skip(close)`, which keeps only the middle value.

<details><summary>many and the combinators built on it</summary>

```java id="many"
    /** Zero or more, as a list; a loop, so long inputs are fine. */
    default Parser<List<T>> many() {
        return (in, pos) -> {
            var values = new ArrayList<T>();
            int at = pos;
            while (true) {
                var result = parse(in, at);
                if (result instanceof Success<T>(var value, var next)
                        && next > at) {       // must make progress
                    values.add(value);
                    at = next;
                } else if (result instanceof Failure<T> f
                        && f.position() > at) {
                    return f.cast();          // failed half-way
                } else {
                    return new Success<>(List.copyOf(values), at);
                }
            }
        };
    }

    default Parser<List<T>> many1() {
        return and(many(), (first, rest) -> {
            var all = new ArrayList<T>(rest.size() + 1);
            all.add(first);
            all.addAll(rest);
            return List.copyOf(all);
        });
    }

    default Parser<Optional<T>> optional() {
        return this.<Optional<T>>map(Optional::of)
                   .or(succeed(Optional.empty()));
    }

    /** One or more, separated by {@code separator}. */
    default Parser<List<T>> sepBy1(Parser<?> separator) {
        return and(separator.then(this).many(), (first, rest) -> {
            var all = new ArrayList<T>(rest.size() + 1);
            all.add(first);
            all.addAll(rest);
            return List.copyOf(all);
        });
    }

    /** Zero or more, separated by {@code separator}. */
    default Parser<List<T>> sepBy(Parser<?> separator) {
        return sepBy1(separator).or(succeed(List.of()));
    }

    default Parser<T> between(Parser<?> open, Parser<?> close) {
        return open.then(this).skip(close);
    }
```

</details>

A short demo runs the pieces so far. `TIME` reads `09:30` and stops at position 5. `SLOTS` reads `09:00-12:30, 13:15-17:00` into a list of two `Slot` records and stops at position 24, the end of the input. `many` over netstrings reads `5:hello3:abc` into the list `[hello, abc]`. The short netstring `5:hi` fails as described above, and `ch('-').optional()` on `"42"` succeeds with `Optional.empty` at position 0, having consumed nothing.

<details><summary>The demo and its output</summary>

```java id="combinator-run"
        System.out.println(Slots.TIME.parse("09:30", 0));
        System.out.println(Slots.SLOT.parse("09:00-12:30", 0));
        System.out.println(Slots.SLOTS
                .parseAll("09:00-12:30, 13:15-17:00"));
        System.out.println(NETSTRING.many().parseAll("5:hello3:abc"));
        System.out.println(NETSTRING.parseAll("5:hi"));
        System.out.println(ch('-').optional().parse("42", 0));
```

```text id="combinator-out" output-of="combinatordemo"
Success[value=09:30, next=5]
Success[value=Slot[from=09:00, to=12:30], next=11]
Success[value=[Slot[from=09:00, to=12:30], Slot[from=13:15, to=17:00]], next=24]
Success[value=[hello, abc], next=12]
Failure[message=, position=2, expected=[5 characters]]
Success[value=Optional.empty, next=0]
```

</details>

> [!DEEPER] Going deeper
> **Why `many` uses `instanceof` instead of a pattern `switch`.** The loop needs guards that compare with `at`, the position it has reached. A guard in a `switch`, like a lambda body, may read only [effectively final](/packages-nested-classes-and-access-control-in-java#capture) local variables, and `at` changes on every pass, so `javac` rejects such a guard with "local variables referenced from a guard must be final or effectively final". An `if` with `instanceof` patterns has no such restriction.
>
> **Parsers are monads.** A parser is a function from an input to "a value and the rest of the input, or a failure". Philip Wadler noticed around 1990 that this type, with `succeed` as the way in and `flatMap` as the way to chain, is a [monad](/monoids-functors-monads#monads), and Graham Hutton and Erik Meijer's 1996 tutorial builds a whole combinator library on it. It is the same structure as `Optional`, `Stream` and `Result`. The monad laws hold: `succeed(a).flatMap(f)` parses exactly like `f.apply(a)`, `p.flatMap(Parser::succeed)` parses like `p`, and nested `flatMap` calls can be regrouped. `and` is the applicative combination of two independent parsers, and `or`, whose identity is a parser that always fails, makes parsers a monoid up to the wording of error messages (Haskell calls this an alternative). None of the vocabulary is needed to use the library, but it explains why so few combinators are enough.

## Error messages with positions {#errors}

A parser that only says "no" is of little use for input written by people. Each `Failure` already knows where it happened and what was expected. What remains is to keep that information intact as failures travel through the combinators, and to present it well.

Two small factory methods create failures: `Failure.expected(what, position)` names one thing that would have been accepted, and `Failure.because(message, position)` explains itself. `merge`, which `or` uses, takes the union of the expected sets of two failures at the same position.

Positions are offsets into the string, which suits the machine. People count lines and columns, starting at 1. Turning an offset into a line and a column needs a scan of the input up to the offset, which would be far too slow on every step, so the record `Position` computes it only when a message is actually printed. Its `of` method counts the newlines before the offset; the column is the offset minus the start of the current line, plus 1. `describe(input)` then writes the position, the reason and what was found instead, in the form `line:column: expected ..., found ...`.

Two more combinators improve messages:

- `label(name)` replaces the expected set of a parser that failed at its start with one name a reader understands, so a slot parser can say "expected time slot" instead of "expected time".
- `tryMap(f)` is `map` for functions that may throw. An exception from a validating constructor becomes a failure carrying the exception's message.

The constant `CHECKED_SLOT` uses both: it parses two times, builds the `Slot` through `tryMap`, and labels the whole rule "time slot". The demo below runs `parseAll`, which is the parser followed by `eof()`, starting at position 0, on a few mistakes. It prints each input, with newlines shown as `\n`, and the description of the failure. The first line uses a `choice` of `"Mon"`, `"Tue"` and `"Wed"`, the next three use `SLOTS`, the two after that `CHECKED_SLOT`, the seventh the two alternatives of the warning in the choice section, and the last line comes from the plain `SLOT`:

```text id="error-out" output-of="errordemo"
"Thu"                 1:1: expected 'Mon', 'Tue' or 'Wed', found 'T'
"09:00-12:30, 13:15"  1:19: expected '-', found end of input
"09:00-12:30; 13:15"  1:12: expected end of input, found ';'
"09:00-12:30,\n1:00"  2:1: expected time, found '1'
"noon"                1:1: expected time slot, found 'n'
"12:30-09:00"         1:1: 12:30-09:00 ends before it starts
"ac"                  1:2: expected 'b', found 'c'
SLOT threw: 12:30-09:00 ends before it starts
```

<details><summary>The failure methods, Position, label and tryMap</summary>

```java id="failures"
        static <T> Failure<T> expected(String what, int position) {
            return new Failure<>("", position, Set.of(what));
        }

        /** A failure that explains itself. */
        static <T> Failure<T> because(String message, int position) {
            return new Failure<>(message, position, Set.of());
        }

        /** The same failure, as the result of another type. */
        public <U> Failure<U> cast() {
            return new Failure<>(message, position, expected);
        }

        /** Two failures at the same position: either would do. */
        Failure<T> merge(Failure<T> other) {
            var both = new LinkedHashSet<>(expected);
            both.addAll(other.expected);
            return new Failure<>(message.isEmpty() ? other.message
                                                   : message,
                                 position, both);
        }

        /** Why it failed, without the position. */
        public String reason() {
            if (!message.isEmpty()) {
                return message;
            }
            var names = List.copyOf(expected);
            int last = names.size() - 1;
            return "expected " + (last == 0 ? names.get(0)
                    : String.join(", ", names.subList(0, last))
                      + " or " + names.get(last));
        }

        /** "line:column: reason" for this input. */
        public String describe(String input) {
            var at = Position.of(input, position);
            return at + ": " + reason() + (message.isEmpty()
                    ? ", found " + found(input) : "");
        }

        private String found(String input) {
            if (position >= input.length()) {
                return "end of input";
            }
            char c = input.charAt(position);
            return c == '\n' || c == '\r' ? "end of line"
                                          : "'" + c + "'";
        }
```

```java id="position"
public record Position(int line, int column) {

    public static Position of(String input, int offset) {
        int line = 1;
        int lineStart = 0;
        for (int i = 0; i < offset && i < input.length(); i++) {
            if (input.charAt(i) == '\n') {
                line++;
                lineStart = i + 1;
            }
        }
        return new Position(line, offset - lineStart + 1);
    }

    @Override
    public String toString() {
        return line + ":" + column;
    }
}
```

```java id="label-trymap"
    /** Names what this parser expects, if it fails at the start. */
    default Parser<T> label(String name) {
        return (in, pos) -> switch (parse(in, pos)) {
            case Failure<T> f when f.position() == pos
                                   && f.message().isEmpty() ->
                    Failure.expected(name, pos);
            case ParseResult<T> other -> other;
        };
    }

    /** Like map, but a function that throws makes the parse fail. */
    default <U> Parser<U> tryMap(Function<? super T, ? extends U> f) {
        return (in, pos) -> switch (parse(in, pos)) {
            case Success<T>(var value, var next) -> {
                try {
                    yield new Success<>(f.apply(value), next);
                } catch (RuntimeException e) {
                    yield Failure.because(e.getMessage(), pos);
                }
            }
            case Failure<T> failure -> failure.cast();
        };
    }
```

```java id="error-run"
    static void show(Parser<?> parser, String input) {
        var result = parser.parseAll(input);
        String shown = '"' + input.replace("\n", "\\n") + '"';
        System.out.printf("%-21s %s%n", shown,
                result instanceof Failure<?> f ? f.describe(input)
                                               : "ok");
    }

    public static void main(String[] args) {
        var day = choice(string("Mon"), string("Tue"), string("Wed"));
        show(day, "Thu");
        show(Slots.SLOTS, "09:00-12:30, 13:15");
        show(Slots.SLOTS, "09:00-12:30; 13:15");
        show(Slots.SLOTS, "09:00-12:30,\n1:00");
        show(Slots.CHECKED_SLOT, "noon");
        show(Slots.CHECKED_SLOT, "12:30-09:00");
```

```java id="error-throws"
        try {
            Slots.SLOT.parseAll("12:30-09:00");
        } catch (IllegalArgumentException e) {
            System.out.println("SLOT threw: " + e.getMessage());
        }
```

</details>

The first line shows merged alternatives, as in Figure 2. The second shows a failure at the end of the input: after the comma a second slot has begun, so its missing dash is a committed failure at column 19, just past the last character. The fourth line shows a line number. The input spans two lines, the comma's pattern has consumed the newline, and the mistake is the first character of line 2. The fifth line shows the label, and the sixth shows the `Slot` constructor's own message, delivered by `tryMap`.

The third line is the interesting one. A semicolon instead of a comma produces "expected end of input", although a comma would have been accepted as well. The reason is that `sepBy` **succeeded**: it parsed one slot, looked for a comma, did not find one, and stopped with a list of one slot. The knowledge that a comma would have been welcome was thrown away with that inner failure, and only the failure of `eof()` remains. Parsec keeps such knowledge in the success, as a set of "hints" that join the next failure at the same position, at the price of a third component in every `Success`.

> [!WARNING] A function that throws escapes the parser
> `map`, `and` and `flatMap` call your functions directly. If one of them throws, the exception is no parse failure: it leaves `parse` and unwinds the caller. `SLOT` uses `and(TIME, Slot::new)`, and the `Slot` constructor validates, so `SLOT.parseAll("12:30-09:00")` throws the exception that the last line of the output reports. Wrap every function that may throw in `tryMap`, including validating constructors, `LocalDate::parse` and `Integer::parseInt`.

A grammar stops at the first error, which is right for a configuration file and wrong for a loader that should report every bad record and keep the good ones. Recovery is a parser as well. Written as a lambda, like `DIGIT`, it runs the record parser; on success it wraps the value in `Result.ok`, and on failure it skips to the start of the next record and produces `Result.err` with the message. `many` over that parser then returns every record as a [result](/errors-as-values#result-type), good or bad.

<Quiz id="q2" />

## Recursive grammars and the forward-reference trap {#recursion}

Interesting formats nest. An arithmetic expression contains terms, a term contains factors, and a factor may be a whole expression in parentheses. A small calculator for integers with `+`, `-`, `*` and parentheses needs a few tokens and one more combinator. The tokens are `NUMBER` and `op(c, f)`, which reads the symbol `c` and produces the `BinaryOperator` `f`; each token skips the spaces after it. The new combinator, `chainLeft(operand, operator)`, parses an operand followed by any number of operator and operand pairs and folds them from the left, so that `10 - 4 - 3` means $(10 - 4) - 3 = 3$.

<details><summary>The tokens and chainLeft</summary>

```java id="chain"
    private static final Parser<String> WS = regex(" *", "space");

    private static <T> Parser<T> token(Parser<T> p) {
        return p.skip(WS);
    }

    private static Parser<BinaryOperator<Integer>> op(
            char symbol, BinaryOperator<Integer> f) {
        return token(ch(symbol)).map(c -> f);
    }

    private static final Parser<Integer> NUMBER =
            token(regex("[0-9]+", "number")).tryMap(Integer::parseInt);

    private record Step<T>(BinaryOperator<T> op, T right) { }

    /** operand (operator operand)*, folded from the left. */
    static <T> Parser<T> chainLeft(Parser<T> operand,
                                   Parser<BinaryOperator<T>> operator) {
        return operand.and(operator.and(operand, Step<T>::new).many(),
                (first, steps) -> {
                    T result = first;
                    for (var step : steps) {
                        result = step.op().apply(result, step.right());
                    }
                    return result;
                });
    }
```

</details>

A grammar rule such as `EXPR = EXPR '+' TERM` cannot be written directly, because `EXPR` would call itself at the same position before consuming anything and recurse until the stack overflows. This is the left recursion that [recursive descent](/having-fun-with-parsers) cannot handle either. `chainLeft` is the standard rewrite: a loop over `many` that keeps the left-to-right grouping.

The grammar has three rules, and they are circular. `EXPR` is made of `TERM`s, `TERM` of `FACTOR`s, and `FACTOR` contains `EXPR` inside parentheses. Written the obvious way, as static fields, one rule must refer to a field declared after it. A cut-down version with only `+` shows what happens:

<details><summary>The obvious version</summary>

```java id="calc-forward"
    static final Parser<Integer> FACTOR =
            NUMBER.or(EXPR.between(ch('('), ch(')')));     // EXPR?

    static final Parser<Integer> EXPR =
            FACTOR.skip(ch('+')).and(FACTOR, Integer::sum);
```

</details>

```text id="calc-forward-err" output-of="calcforward"
CalcForward.java:14: error: illegal forward reference
            NUMBER.or(EXPR.between(ch('('), ch(')')));     // EXPR?
                      ^
```

Java does not allow it. Inside the initializer of a static field, using the simple name of a static field declared later in the same class is an **illegal forward reference**. Reordering cannot help, because the references form a cycle. Moving the reference into a lambda does not help either, which surprises many people: the rule is about where the name appears in the source, and a lambda body inside a field initializer still counts as part of the initializer. A field that mentions itself in its own initializer, here inside `lazy(() -> EXPR)`, gets a different message for the same rule, "self-reference in initializer".

<details><summary>The lambda version and its error</summary>

```java id="calc-self"
    static final Parser<Integer> EXPR = NUMBER.or(
            lazy(() -> EXPR).between(ch('('), ch(')')));  // in a lambda
```

```text id="calc-self-err" output-of="calcself"
CalcSelf.java:15: error: self-reference in initializer
            lazy(() -> EXPR).between(ch('('), ch(')')));  // in a lambda
                       ^
```

</details>

The rule has a loophole: it applies only to simple names. Qualify the name with the class, as `BrokenCalc.EXPR`, and the compiler accepts it. That trades a compile-time error for a run-time one, because a static field holds `null` until its initializer has run. The first use of `BrokenCalc` triggers its [class initialization](/introduction-to-classes-objects-in-java). The initializer of `FACTOR` calls `between` on `BrokenCalc.EXPR`, which is still `null`, and the helpful `NullPointerException` message names the field. The JVM wraps that exception in an `ExceptionInInitializerError` and marks the class as failed. Every later attempt to use the class throws `NoClassDefFoundError`, whose message says only that the class could not be initialized, a classic puzzle in [class initialization failures](/java-gotchas-objects-and-exceptions#exceptions). Since Java 18 its cause is an `ExceptionInInitializerError` that names the original exception and the thread it was thrown in, so a full stack trace still leads back to the `NullPointerException`; before Java 18 that link was lost.

<details><summary>The qualified version, and what it throws twice</summary>

```java id="broken"
    static final Parser<Integer> FACTOR = NUMBER.or(
            BrokenCalc.EXPR.between(ch('('), ch(')')));   // still null

    static final Parser<Integer> EXPR =
            FACTOR.skip(ch('+')).and(FACTOR, Integer::sum);
```

```java id="broken-run"
        try {
            BrokenCalc.EXPR.parseAll("1+(2+3)");
        } catch (ExceptionInInitializerError e) {
            System.out.println(e);
            System.out.println("caused by: " + e.getCause());
        }
        try {
            BrokenCalc.EXPR.parseAll("1+2");
        } catch (NoClassDefFoundError e) {
            System.out.println("then: " + e);
        }
```

```text id="broken-out" output-of="brokencalcdemo"
java.lang.ExceptionInInitializerError
caused by: java.lang.NullPointerException: Cannot invoke "vf.ch37.Parser.between(vf.ch37.Parser, vf.ch37.Parser)" because "vf.ch37.BrokenCalc.EXPR" is null
then: java.lang.NoClassDefFoundError: Could not initialize class vf.ch37.BrokenCalc
```

</details>

What the grammar needs is a reference that is looked up when parsing, after the constants are built. That is a [thunk](/laziness-and-memoization#thunks): `lazy(supplier)` takes a `Supplier<Parser<T>>` and returns a parser whose `parse` method first calls `supplier.get()` and then parses with whatever parser the supplier returns. The supplier must not mention the field by its simple name, for the reason just seen. It can call a **method** that returns the field, because a method body is no initializer and runs long after the class is initialized. With that, the grammar is the three rules again, in the order that reads best:

```java id="calc-grammar"
    private static final Parser<Integer> FACTOR = NUMBER.or(
            lazy(Calc::expr).between(token(ch('(')), token(ch(')'))));

    private static final Parser<Integer> TERM =
            chainLeft(FACTOR, op('*', (a, b) -> a * b));

    private static final Parser<Integer> EXPR =
            chainLeft(TERM, op('+', Integer::sum)
                            .or(op('-', (a, b) -> a - b)));

    private static Parser<Integer> expr() {
        return EXPR;
    }
```

<details><summary>lazy</summary>

```java id="lazy"
    /** A parser that asks the supplier for the real one each time. */
    static <T> Parser<T> lazy(Supplier<Parser<T>> supplier) {
        return (in, pos) -> supplier.get().parse(in, pos);
    }
```

</details>

`lazy(Calc::expr)` is built while `EXPR` is still `null`, but it only stores the method reference. By the time anyone parses, the class is initialized and `expr()` returns the finished parser.

![A cycle of three boxes. EXPR points to TERM with the label chainLeft over + and -. TERM points to FACTOR with the label chainLeft over *. FACTOR points to NUMBER, and also back to EXPR along a dashed arrow labelled lazy(Calc::expr), looked up at parse time. Below, the order of static initialization: 1 FACTOR is built while EXPR is null, 2 TERM, 3 EXPR is assigned; parsing starts only after step 3.](figures/grammar-cycle.svg)

*Figure 3. The three rules form a cycle. The dashed edge is the lazy reference, which reads `EXPR` only when parsing, after all three fields are set.*

Precedence and associativity fall out of the structure. `*` binds tighter than `+` because it lives one level deeper in the grammar, so in `2 * (3 + 4) - 5` the product $2 \times 7 = 14$ is formed before 5 is subtracted, giving 9. `chainLeft` folds to the left, so `10 - 4 - 3` is 3 and never $10 - (4 - 3) = 9$. Of the demo's five inputs, two are wrong, and both messages show the committed rule at work. In `2 * (3 + 4` the parenthesized expression has consumed input, so the missing `)` at column 11 is the error. In `2 * + 3` the factor after `*` fails at its start, column 5, and the message lists both kinds of factor, "expected number or '('".

<details><summary>The calculator on five inputs</summary>

```java id="calc-run"
        for (String text : new String[] {
                "2 * (3 + 4) - 5", "10 - 4 - 3", "((7))",
                "2 * (3 + 4", "2 * + 3"}) {
            System.out.printf("%-16s %s%n", text, Calc.eval(text));
        }
```

```text id="calc-out" output-of="calcdemo"
2 * (3 + 4) - 5  Ok[value=9]
10 - 4 - 3       Ok[value=3]
((7))            Ok[value=7]
2 * (3 + 4       Err[error=1:11: expected ')', found end of input]
2 * + 3          Err[error=1:5: expected number or '(', found '+']
```

</details>

<Quiz id="q3" />

<Quiz id="q4" />

## A JSON parser {#json}

JSON, specified in RFC 8259, is the classic test for a parser library: small, fully specified, recursive, and with just enough lexical detail in its strings and numbers to be interesting. The target is the `Json` type built in [algebraic data types](/algebraic-data-types): six shapes, from `JsonNull` to `JsonObject`.

JSON allows whitespace (space, tab, carriage return and line feed) between any two tokens. The usual technique is to let each token consume the whitespace after it and to skip leading whitespace once, at the start of the document. With `token(p)` defined as `p.skip(WS)` and `sym(c)` as `token(ch(c))`, no grammar rule ever mentions whitespace again.

Literals and numbers are tokens with a value. `NULL` is `token(string("null"))` mapped to the JSON null, and `NUMBER` is a token of the RFC's number pattern mapped to a `BigDecimal`. The pattern allows no leading zeros, no leading `+` and no bare decimal point. `BigDecimal` accepts almost every string the pattern matches. The exception is an exponent outside the range of an `int`, such as `1e99999999999`, where it throws `NumberFormatException`. With a plain `map` that exception escapes the parser, as the warning in the error section describes, so a parser for untrusted input should build the number with `tryMap`.

Strings are the lexical core. A string is a quote, then any mixture of runs of ordinary characters and escape sequences, then a quote. Control characters must be escaped in JSON, so the character class for ordinary characters excludes them, along with the quote and the backslash. A `\u` escape with 4 hex digits yields one UTF-16 code unit; a character outside the Basic Multilingual Plane is written as two escapes, which concatenate to a valid surrogate pair. `label("string")` replaces the expectation of a quote with the word "string".

The containers are where the recursion is. An array is values separated by commas between brackets. An object is members between braces, where a member is a string, a colon and a value. Both refer to the value parser lazily, through the method `value()`, exactly as the calculator did. The value itself is a `choice` of the seven things a JSON value can begin with, and a document is leading whitespace, a value and the end of the input.

<details><summary>The complete JSON grammar</summary>

```java id="json-tokens"
    private static final Parser<String> WS =
            regex("[ \\t\\r\\n]*", "whitespace");

    /** A token is a parser followed by any amount of whitespace. */
    private static <T> Parser<T> token(Parser<T> p) {
        return p.skip(WS);
    }

    private static Parser<Character> sym(char c) {
        return token(ch(c));
    }

    private static final Parser<Json> NULL =
            token(string("null")).map(s -> Json.nul());
    private static final Parser<Json> TRUE =
            token(string("true")).map(s -> Json.bool(true));
    private static final Parser<Json> FALSE =
            token(string("false")).map(s -> Json.bool(false));

    private static final Parser<Json> NUMBER = token(regex(
            "-?(0|[1-9][0-9]*)(\\.[0-9]+)?([eE][+-]?[0-9]+)?",
            "number")).map(n -> new JsonNumber(new BigDecimal(n)));
```

```java id="json-strings"
    private static final Parser<String> ESCAPE = ch('\\').then(
            regex("[\"\\\\/bfnrt]", "escape").map(JsonParser::unescape)
            .or(ch('u').then(regex("[0-9a-fA-F]{4}", "4 hex digits"))
                       .map(hex -> Character.toString(
                               Integer.parseInt(hex, 16)))));

    private static final Parser<String> PLAIN =
            regex("[^\"\\\\\\x00-\\x1F]+", "character");

    private static final Parser<String> STRING_TEXT =
            PLAIN.or(ESCAPE).many()
                 .map(parts -> String.join("", parts))
                 .between(ch('"'), sym('"'))
                 .label("string");

    private static final Parser<Json> STRING =
            STRING_TEXT.map(Json::str);
```

```java id="json-containers"
    private static final Parser<Json> ARRAY =
            lazy(JsonParser::value)
                    .sepBy(sym(','))
                    .between(sym('['), sym(']'))
                    .map(JsonArray::new);

    private static final Parser<Map.Entry<String, Json>> MEMBER =
            STRING_TEXT.skip(sym(':'))
                       .and(lazy(JsonParser::value), Map::entry);

    private static final Parser<Json> OBJECT =
            MEMBER.sepBy(sym(','))
                  .between(sym('{'), sym('}'))
                  .map(JsonParser::object);

    private static final Parser<Json> VALUE =
            choice(NULL, TRUE, FALSE, NUMBER, STRING, ARRAY, OBJECT);

    /** A method may mention VALUE: it runs after VALUE is set. */
    private static Parser<Json> value() {
        return VALUE;
    }

    private static final Parser<Json> DOCUMENT =
            WS.then(VALUE).skip(eof());

    public static Result<Json, String> parse(String text) {
        return DOCUMENT.parse(text, 0).toResult(text);
    }
```

</details>

That is the complete parser, a few dozen lines of grammar in which each constant is recognizably a rule of the RFC. Its public `parse` method returns a `Result`, converted from the `ParseResult` by `toResult`, a `switch` that turns a failure into `Result.err(failure.describe(input))`. Callers outside the library see a message with a line and a column, and never the offsets or the parser types.

The demo parses a multi-line order document and prints its fields back as compact JSON, one per line. Then it tries five broken documents: a trailing comma, a missing colon, a missing comma on the second line, an unterminated string, and two documents where one is expected.

```text id="json-out" output-of="jsondemo"
id = 1042
customer = {"name":"Ada \"the Countess\"","vip":true}
lines = [{"sku":"TEA-01","total":12.50},{"sku":"CUP-02","total":8.25}]
note = null
1:7: expected 'null', 'true', 'false', number, string, '[' or '{', found ']'
1:7: expected ':', found '1'
2:15: expected ']', found '2'
1:11: expected '"', found end of input
1:5: expected end of input, found '['
```

<details><summary>The demo program</summary>

```java id="json-demo"
        String order = """
                {
                  "id": 1042,
                  "customer": {"name": "Ada \\"the Countess\\"",
                               "vip": true},
                  "lines": [{"sku": "TEA-01", "total": 12.50},
                            {"sku": "CUP-02", "total": 8.25}],
                  "note": null
                }
                """;
        Result<Json, String> parsed = JsonParser.parse(order);
        if (parsed instanceof Result.Ok<Json, String>(
                Json.JsonObject(var fields))) {
            fields.forEach((name, value) -> System.out.println(
                    name + " = " + JsonWriter.write(value)));
        }

        String[] broken = {
            "[1, 2,]",
            "{\"id\" 1042}",
            "{\n  \"lines\": [1 2]\n}",
            "\"caf\\u00e9",
            "[1] [2]",
        };
        for (String text : broken) {
            String outcome = JsonParser.parse(text)
                    .fold(json -> "ok", error -> error);
            System.out.println(outcome);
        }
```

</details>

The number `12.50` comes back as `12.50` because `BigDecimal` keeps the scale it was given. The first error lists all seven ways a JSON value can begin, in the order `choice` tried them, because after the comma a value is required and every alternative failed at its start. The third error is on line 2, column 15, where `2` follows `1` without a comma, and it shows the missing hint again: only `]` is named, although a comma would also have been accepted. The unterminated string fails at column 11, the end of the input.

A parser also has an unusually good test oracle, its printer. If you print any JSON value and parse the text, you must get the same value back. A [property-based test](/testing-functional-java#jqwik) can generate random values, recursively, with arbitrary Unicode strings, quotes, backslashes and surrogates included, and check that round trip thousands of times. Two details make the property exact. `BigDecimal.equals` compares the scale, so `1.50` and `1.5` differ, which is why the printer must keep the scale. And `JsonObject` keeps the insertion order of its members, but its `equals` is `Map.equals`, which ignores order, as JSON does.

<Quiz id="q5" />

<Quiz id="q6" />

## What combinators cost, and the alternatives {#performance}

Combinators trade speed for clarity. Every step of a combinator parser makes a few interface calls through lambdas and allocates a `Success` or `Failure` record. Every regular-expression token allocates a `Matcher`, a grammar that builds parsers inside `flatMap` builds them again for every record, and `or` may run an alternative that fails before the one that matches. A hand-written parser does little of that. None of these costs changes the shape of the work, though. A grammar without `attempt` never goes back over input it has consumed, so the parsing time grows in proportion to the input. A benchmark on a ledger format of dated transactions found the combinator version about twice as slow as a hand-written line-by-line parser of the same format, at both input sizes it tried.

> [!REALRUN] On a real machine
> With JMH on an Apple M3 Pro and JDK 25, both parsers read the same generated ledger, in which each transaction is a dated header line followed by two postings, and both built the same records. The average time per ledger of 1,000 or 10,000 transactions, in milliseconds, was:
>
> | Size | 1,000 | 10,000 |
> |---|---|---|
> | By hand | 1.18 | 11.8 |
> | Combinators | 2.55 | 25.7 |
> | Ratio | 2.15 | 2.19 |
>
> Ten times the input cost each parser about ten times as much. The absolute times depend on the machine and the JDK; the factor is what carries over.

When the cost matters, the remedies are, in order of effort:

- Build parsers once, in static constants, and avoid building them inside `flatMap` on hot paths.
- Make tokens bigger. One regular expression for a run of ordinary string characters does far fewer steps than `many` over single characters, which is why the JSON grammar has `PLAIN`.
- Write the hot rule by hand. A `Parser` is a lambda, so any rule can be replaced by a hand-written loop, as the recovery parser was.

Sometimes the right answer is a different tool. The three common ways to write a parser in Java compare as follows; [Having fun with parsers](/having-fun-with-parsers) covers the first and the third in detail.

| Approach | Strengths | Weaknesses |
|---|---|---|
| Hand-written recursive descent | usually fastest; full control over messages and recovery | grammar hidden in control flow; easy to get subtly wrong |
| Combinators | grammar is typed, testable Java; no build step | slower; left recursion must be rewritten; no grammar checks |
| Generator (ANTLR, JavaCC) | grammar as a document; ANTLR 4 accepts directly left-recursive rules (JavaCC, an LL generator, does not) | a build step, generated code and a second language |

As a rule of thumb, combinators suit configuration files, small languages and data formats you own, where messages matter more than raw speed. For a format with a large published grammar, such as SQL or a programming language, a generator pays for its build step. For a format parsed billions of times, write the parser by hand and test it against a combinator version that serves as its specification.

<Quiz id="q7" />

## Exercise: a power operator {#power}

**Problem.** Add a power operator `^` to the calculator that binds tighter than `*` and groups to the right, so that `2 ^ 3 ^ 2` means $2^{(3^2)}$. Describe the new rule and the combinator it needs, and compute the value of `2 ^ 3 ^ 2` with right grouping and with left grouping.

> [!SOLUTION] Show solution
>
> 1. Insert a level between `TERM` and `FACTOR`: `POWER` is `chainRight(FACTOR, op('^', ...))`, and `TERM` becomes `chainLeft(POWER, op('*', ...))`. A deeper level binds tighter, so `^` now binds tighter than `*`.
> 2. `chainRight` parses the same shape as `chainLeft`, an operand followed by operator and operand pairs, but folds the list from the right: walk the pairs backwards, combining each operand with the result so far.
> 3. With right grouping the exponent $3^2$ is computed first:
>
>    $$
>    2^{(3^2)} = 2^{9} = 512.
>    $$
>
> 4. With left grouping, which `chainLeft` would give, the result is much smaller:
>
>    $$
>    (2^3)^2 = 8^2 = 64.
>    $$
>
>    Mathematical convention groups powers to the right, so `chainRight` is the correct choice.

The next chapter takes the next step after parsing: it turns parsed text into a syntax tree of sealed records and writes [an interpreter over that tree](/interpreter-over-a-sealed-ast), with an evaluator, a printer and a type checker as pattern switches.
