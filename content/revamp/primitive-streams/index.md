---
title: "Primitive Streams: IntStream, LongStream and DoubleStream"
slug: "primitive-streams"
date: "2026-12-14"
updated: "2026-12-14"
description: "IntStream, LongStream and DoubleStream carry numbers without boxing them. This chapter covers numeric ranges, sums, averages and summary statistics, crossing between object and primitive streams, chars versus code points, what boxing costs in a pipeline, everyday IntStream idioms and a Monte Carlo estimate of pi."
tags: [java, streams, intstream, longstream, doublestream, boxing, summary-statistics, unicode, code-points, monte-carlo]
series: "Java"
series_order: 42
teaches: [range-and-rangeclosed, summary-statistics, boxed-and-maptoobj, chars-and-codepoints, boxing-tax, primitive-streams]
mentions: [wrapper-classes-and-autoboxing, primitive-functional-specializations, primitive-stream-bridges, stream-iterate-generate-builder, optional, summarizing-collectors, mutable-reduction-collect, three-argument-reduce, reduction-laws, char-is-utf16-code-unit, parallel-array-operations, builtin-gatherers, date-and-random-streams, parallel-streams-forkjoin, source-splittability, jmh-benchmarking, stream-tolist-vs-collectors-tolist]
prerequisites: [primitive-stream-bridges, reduce, mutable-reduction-collect, wrapper-classes-and-autoboxing]
merged_from: []
---

A `Stream<Integer>` carries `Integer` objects. Each arithmetic step unboxes them, computes with plain `int` values and boxes the result again, and a boxed value outside the small cache of `Integer` objects is a new allocation. For numeric work the Streams API therefore has three specialized streams, `IntStream`, `LongStream` and `DoubleStream`, whose elements are primitives. They mirror `Stream` almost operation for operation, take the [primitive functional interfaces](/java-functional-interfaces#primitive-specializations) (`IntPredicate`, `IntUnaryOperator`, `IntBinaryOperator` and their `long` and `double` relatives) instead of the generic ones, and add the terminal operations that only make sense for numbers.

**Prerequisites:** [intermediate operations](/stream-intermediate-operations#bridges) for the bridges `mapToInt` and `boxed`, [terminal operations](/stream-terminal-operations#reduce) for `reduce` and the three-argument `collect`, and [wrapper classes and autoboxing](/basics-of-java-for-c-programmers#boxing) for what a box is.

## Three streams for eight primitive types {#why}

Java has eight primitive types but only three primitive streams. Four of the other five are covered by widening. A `char`, `short` or `byte` widens to an `int` without losing anything, so an `IntStream` carries them perfectly well, and a `float` widens to a `double`, so `DoubleStream` covers it. `boolean` widens to nothing and has no primitive stream at all. A test on each element is usually a `filter` or an `anyMatch`; when you need the truth values themselves, use a `Stream<Boolean>`, or map them to 0 and 1 in an `IntStream` when you want to count them. A separate `CharStream` or `FloatStream` would have doubled the size of the API for little gain. The price is a small inconvenience you will meet in the [section on text](#text): a stream of characters hands you `int` values, which you must cast back to `char` to print them as letters.

Each primitive stream has the same shape as `Stream`. `IntStream` has `filter`, `map`, `limit`, `sorted`, `distinct`, `reduce`, `anyMatch` and the rest, with `int` in place of `T`. What it adds is a set of numeric sources (ranges), numeric terminal operations (`sum`, `average`, `summaryStatistics`) and a few conversion methods. What it lacks is everything that needs an element type of its own: there is no `IntStream.toList()` and no `collect(Collector)`, because a `List<int>` cannot exist in Java. The [section on crossing](#crossing) shows how to get back to objects when you need them.

## Numeric sources: range, rangeClosed and iterate {#sources}

Most counting loops have a stream form. `IntStream.range(a, b)` produces the integers from `a` up to but excluding `b`, the same half-open interval that array indexes use, and `IntStream.rangeClosed(a, b)` includes `b`. So `range(0, 5)` gives 0, 1, 2, 3 and 4, five elements, and `rangeClosed(1, 5)` gives 1 to 5, again five elements. Since Java 9, `iterate` also has a three-argument form, a seed, a condition and a step, which reads exactly like the head of a `for` loop. `generate` repeats a supplier forever, so it needs a `limit`:

```java id="ranges-src"
        IntStream halfOpen = IntStream.range(0, 5);          // 0..4
        IntStream closed = IntStream.rangeClosed(1, 5);      // 1..5
        LongStream big = LongStream.rangeClosed(1, 20);
        IntStream evens = IntStream.iterate(0, i -> i < 10, i -> i + 2);
        IntStream ones = IntStream.generate(() -> 1).limit(3);
        System.out.println(halfOpen.boxed().toList() + " "
                + closed.boxed().toList());
        System.out.println(big.reduce(1, (a, b) -> a * b) + " "
                + evens.boxed().toList() + " " + ones.sum());

        IntStream.range(0, 3)
                 .mapToObj(i -> "row " + i)
                 .forEach(System.out::println);
```

<details><summary>Output</summary>

```text id="ranges-out" output-of="ranges"
[0, 1, 2, 3, 4] [1, 2, 3, 4, 5]
2432902008176640000 [0, 2, 4, 6, 8] 3
row 0
row 1
row 2
```

</details>

The product of `LongStream.rangeClosed(1, 20)` is $20! = 2432902008176640000$. It is the largest factorial that fits in a `long`: $21!$ is about $5.1 \times 10^{19}$, beyond the `long` maximum of about $9.2 \times 10^{18}$. The same product over an `IntStream` would have overflowed long before, since $13!$ already exceeds the `int` maximum. The evens are 0, 2, 4, 6 and 8, because the condition `i < 10` stops the stream before 10, and the three ones sum to 3.

The precise rule for the size of a range is simple. `range(a, b)` has $b - a$ elements when $a < b$ and is empty otherwise, so `range(5, 5)` and `range(7, 3)` are both empty without any error. `rangeClosed(a, b)` has $b - a + 1$ elements when $a \le b$. A range never runs backwards: to count down, map an ascending range, for example `range(0, n).map(i -> n - 1 - i)`.

The last three lines of the listing show the most common use of a range in object code. `IntStream.range(0, n).mapToObj(...)` is the stream replacement for an indexed loop that builds one object per index. Use it when the index itself is the data. When you only need the elements of a list, stream the list.

Arrays of primitives stream with `Arrays.stream(int[])` or `IntStream.of(...)`. The trap here is `Stream.of(int[])`, which gives a stream with one element, the array itself, as [your first streams](/do-you-know-java-streams#sources) showed. Random numbers come from the `ints`, `longs` and `doubles` methods of a random generator, which [streams everywhere](/streams-everywhere#more) covers with the other JDK sources.

> [!DEEPER] Going deeper
> A range knows its exact size and splits into two parts of known size in constant time, which makes it the best possible source for a [parallel stream](/parallel-streams#sources). `iterate` is the opposite: each element depends on the one before, so the stream cannot be split without computing the elements first. When an `iterate` produces evenly spaced numbers, as the evens above do, a range followed by `map(i -> 2 * i)` gives the same elements and splits well.

<Quiz id="q1" />

## Numeric terminal operations {#terminals}

Primitive streams add `sum`, `average` and `summaryStatistics`, and their `min` and `max` need no comparator, because numbers already have an order. Take a week of temperatures, 12, 15, 9, 21, 18, 7 and 14 degrees:

```java id="numbers-src"
        int[] temps = {12, 15, 9, 21, 18, 7, 14};
        int total = IntStream.of(temps).sum();
        OptionalDouble mean = IntStream.of(temps).average();
        OptionalInt hottest = IntStream.of(temps).max();
        IntSummaryStatistics stats = IntStream.of(temps)
                .summaryStatistics();
        System.out.println(total + " " + mean + " " + hottest);
        System.out.println(stats);

        OptionalDouble none = IntStream.empty().average();
        int zero = IntStream.empty().sum();
        System.out.println(none + " " + zero);
```

```text id="numbers-out" output-of="numbers"
96 OptionalDouble[13.714285714285714] OptionalInt[21]
IntSummaryStatistics{count=7, sum=96, min=7, average=13.714286, max=21}
OptionalDouble.empty 0
```

The seven temperatures add up to 96, and $96 / 7 = 13.714285714285714$. The result types are primitive too. `average` returns an `OptionalDouble` and `max` an `OptionalInt`, which hold a `double` or an `int` without boxing it in an `Optional<Double>` or `Optional<Integer>`. You read them with `getAsDouble()`, `getAsInt()` or `orElse(...)`. The `toString` of `IntSummaryStatistics` rounds the average to six decimal places, while the statistic itself is the full `double`.

**Why `sum` returns a plain `int` and `average` an `OptionalDouble`.** The sum of no numbers is 0, the identity of addition, so `sum()` always has an answer, exactly like `reduce(0, Integer::sum)`. The average of no numbers would be $0/0$, which is undefined, so `average()` on an empty stream returns an empty `OptionalDouble`. `min()` and `max()` are empty for the same reason: there is no smallest element of nothing. [Stream internals](/stream-internals#primitive) shows that the JDK implements `sum()` as exactly that `reduce`.

**One pass for everything.** `summaryStatistics()` computes the count, sum, minimum, maximum and average in a single pass, which matters when the source is expensive or can be read only once. The listing above streams the array four times, which is fine for an array and wasteful for a file. The collector `summarizingInt` computes the same statistics per group, as [the collectors chapter](/collectors-in-depth#summaries) shows, and `LongSummaryStatistics` and `DoubleSummaryStatistics` are the versions for the other two streams. `IntSummaryStatistics` is itself an `IntConsumer` with a `combine` method, so a loop can feed it values with `accept`, and two partial results computed on different threads can be merged, which is how `summaryStatistics()` works on a parallel stream. One more return type is worth remembering: `count()` returns a `long` on every kind of stream, while `sum()` returns the stream's own element type.

Two details of these operations are classic interview questions, and a small program shows both:

```java title="NumericEdges.java"
import java.util.IntSummaryStatistics;
import java.util.stream.DoubleStream;
import java.util.stream.IntStream;

public class NumericEdges {
    public static void main(String[] args) {
        int big = Integer.MAX_VALUE;
        System.out.println("int sum:    " + IntStream.of(big, 1).sum());
        System.out.println("long sum:   " + IntStream.of(big, 1).asLongStream().sum());
        System.out.println("stats sum:  " + IntStream.of(big, 1).summaryStatistics().getSum());
        System.out.println("average:    " + IntStream.of(big, 1).average().getAsDouble());

        IntSummaryStatistics none = IntStream.empty().summaryStatistics();
        System.out.println(none);
        System.out.println("max of empty: " + IntStream.empty().max());

        double loop = 0;
        for (int i = 0; i < 10; i++) {
            loop += 0.1;
        }
        double stream = DoubleStream.generate(() -> 0.1).limit(10).sum();
        System.out.println("ten times 0.1: loop " + loop + ", stream " + stream);
    }
}
```

<details><summary>Output</summary>

```text output-of="NumericEdges"
int sum:    -2147483648
long sum:   2147483648
stats sum:  2147483648
average:    1.073741824E9
IntSummaryStatistics{count=0, sum=0, min=2147483647, average=0.000000, max=-2147483648}
max of empty: OptionalInt.empty
ten times 0.1: loop 0.9999999999999999, stream 1.0
```

</details>

**`IntStream.sum()` overflows silently.** It returns an `int`, so the largest `int`, 2147483647, plus 1 wraps around to $-2147483648$ with no exception, just as `int` addition does in [the operators chapter](/java-operators-and-expressions#overflow). Widening first with `asLongStream()` gives the true total, 2147483648. `IntSummaryStatistics` keeps its sum in a `long`, so `getSum()` is also right, and `average()` of an `IntStream` sums in a `long` internally, so it gives $1.073741824 \times 10^{9}$ with no overflow. Use `asLongStream()` or `mapToLong` before `sum()` whenever the total can exceed about two billion. A `LongStream` can overflow too, but only past about $9.2 \times 10^{18}$.

**Statistics of an empty stream are not empty.** `IntSummaryStatistics` has no optional parts. For an empty stream the count is 0, the sum is 0 and the average is reported as 0.0, while the minimum is `Integer.MAX_VALUE` and the maximum is `Integer.MIN_VALUE`. These starting values make the first real element replace both, which is how the accumulator works, but they are not a minimum and a maximum of anything. Check `getCount() > 0` before you trust `getMin()`, or use `min()`, which returns an empty `OptionalInt` when there is nothing to report.

> [!DEEPER] Going deeper
> The last line of the program shows that `DoubleStream.sum()` is more careful than a loop. Adding 0.1 ten times in a `double` gives 0.9999999999999999, because 0.1 has no exact binary representation and each addition rounds. The JDK's `DoubleStream.sum()` and `average()` use compensated (Kahan) summation, which carries the rounding error of each step in a second variable and feeds it back into the next one; here the result rounds to exactly 1.0. The Javadoc only promises that an implementation *may* reduce the error this way, and it warns that the order of the additions can change the result, since floating-point addition is not associative. A parallel `DoubleStream` adds in a different order from a sequential one, so their sums may differ in the last bits.

The book's running ledger example, a small program that records postings to accounts, keeps money as a `long` number of cents, which makes totals exact. `mapToLong` gives the overall total, and `summarizingLong` inside a `groupingBy` gives statistics per account:

<details><summary>Statistics over amounts in cents</summary>

```java id="cents-src"
        long total = postings.stream()
                .mapToLong(Posting::cents)
                .sum();
        Map<String, LongSummaryStatistics> byAccount = postings.stream()
                .collect(groupingBy(Posting::account, TreeMap::new,
                                    summarizingLong(Posting::cents)));
```

```text id="cents-out" output-of="cents"
total 2273.70
Expenses:Food  n=3 min=98.00 avg=124.57 max=151.20
Expenses:Rent  n=2 min=950.00 avg=950.00 max=950.00
```

</details>

<Quiz id="q2" />

## Crossing between object and primitive streams {#crossing}

Real pipelines start with objects, turn to numbers for arithmetic and sometimes turn back. Four kinds of operation cross the boundary, and Figure 1 draws them.

- `mapToInt`, `mapToLong` and `mapToDouble` go from a `Stream<T>` to a primitive stream. `flatMapToInt` and its siblings do the same for a function that returns a stream per element.
- `boxed()` goes back from a primitive stream to a stream of wrappers, `Stream<Integer>`, `Stream<Long>` or `Stream<Double>`. It is the same as `mapToObj(Integer::valueOf)`.
- `mapToObj(f)` goes from a primitive stream to a `Stream<U>` of any type you compute, such as labels built from numbers.
- `asLongStream()` and `asDoubleStream()` widen one primitive stream into another. There is no method that narrows, because narrowing can lose information; write it out with `mapToInt(d -> (int) d)` so that the cast is visible. Widening is not always exact either: `asDoubleStream()` on a `LongStream` rounds every value above $2^{53}$ that a `double` cannot represent, just as a `long`-to-`double` conversion does, so 9007199254740993 becomes 9007199254740992.0.

![Stream of T at the top and IntStream, LongStream and DoubleStream in a row below it. Downward arrows from Stream of T to each primitive stream are labelled mapToInt, mapToLong and mapToDouble; upward arrows are labelled boxed or mapToObj. Along the bottom, IntStream widens to LongStream with asLongStream and LongStream widens to DoubleStream with asDoubleStream; IntStream has asDoubleStream too. A note says that narrowing has no method and needs mapToInt with a cast.](figures/crossings.svg)

*Figure 1. The operations that cross between the four kinds of stream. Widening is one-way.*

The program below uses each crossing once:

```java id="convert-src"
        List<Integer> boxed = IntStream.rangeClosed(1, 3)
                .boxed()                        // IntStream -> Stream
                .toList();
        List<String> labels = IntStream.rangeClosed(1, 3)
                .mapToObj(i -> "item-" + i)     // IntStream -> Stream
                .toList();
        long sumOfSquares = IntStream.rangeClosed(1, 100_000)
                .asLongStream()                    // widen before
                .map(i -> i * i)                   // it overflows
                .sum();
        double mean = Stream.of("a", "bb", "ccc")
                .mapToInt(String::length)       // Stream -> IntStream
                .average()
                .orElse(0);
        System.out.println(boxed + " " + labels + " " + sumOfSquares
                + " " + mean);

        long wrong = IntStream.rangeClosed(1, 100_000)
                .map(i -> i * i)                   // int overflow!
                .asLongStream()
                .sum();
        System.out.println(wrong + " != " + sumOfSquares);
```

<details><summary>Output</summary>

```text id="convert-out" output-of="conversions"
[1, 2, 3] [item-1, item-2, item-3] 333338333350000 2.0
18104913692784 != 333338333350000
```

</details>

The first line prints `[1, 2, 3]`, the labels `item-1` to `item-3`, the sum of squares and the mean length 2.0 of the three strings. To get a `List` out of a primitive stream you must box first, `boxed().toList()`, or collect into an array with `toArray()`, which returns an `int[]` without boxing anything.

**Sorting in descending order.** `IntStream.sorted()` takes no comparator, because a primitive stream can only sort in natural order. For descending order, box and pass a comparator, as in `boxed().sorted(reverseOrder())` with `Comparator.reverseOrder`, or sort ascending into an array and read it from the end. Negating every element, sorting and negating back is a known trick, but it breaks for `Integer.MIN_VALUE`, whose negation is `Integer.MIN_VALUE` again.

**Widen before the arithmetic overflows.** The order of `asLongStream()` and `map` in `sumOfSquares` matters. The sum of the squares from 1 to $n$ is $n(n+1)(2n+1)/6$, which for $n = 100000$ is 333338333350000, and the correct pipeline prints exactly that. The wrong pipeline squares in `int` first. A square fits in an `int` only up to $46340^2 = 2147395600$; already $46341^2 = 2147488281$ is larger than the maximum 2147483647, so every square from there on wraps around, and widening the damaged values to `long` afterwards cannot repair them. The wrong pipeline prints 18104913692784 with no error at all. The rule is to widen with `asLongStream()` or `mapToLong` *before* any step whose result can leave the `int` range.

<Quiz id="q3" />

<Quiz id="q4" />

## Streams over text: chars and codePoints {#text}

A Java `char` is a 16-bit UTF-16 **code unit**, as [the chapter on primitive types](/basics-of-java-for-c-programmers#primitives) explained. Unicode has more than 65536 characters, so a character outside the first 65536 code points, the Basic Multilingual Plane, takes two code units, called a **surrogate pair**. Most emoji are such characters. `String` therefore offers two streams. `chars()` returns an `IntStream` of the code units, and `codePoints()` returns an `IntStream` of the Unicode **code points**, one per character as Unicode counts them.

For text in most European languages the two agree. For a string made of `a`, the grinning face emoji `U+1F600` and `b` they do not:

```java id="text-src"
        String s = "a\uD83D\uDE00b";      // 'a', one emoji, 'b'
        long units = s.chars().count();          // UTF-16 code units
        long points = s.codePoints().count();    // Unicode code points
        System.out.println(units + " units, " + points
                + " code points");

        String hex = s.codePoints()
                .mapToObj(cp -> "U+%04X".formatted(cp))
                .collect(Collectors.joining(" "));
        System.out.println(hex);

        long vowels = "Functional Java".chars()
                .map(Character::toLowerCase)
                .filter(c -> "aeiou".indexOf(c) >= 0)
                .count();
        System.out.println(vowels + " vowels");
```

<details><summary>Output</summary>

```text id="text-out" output-of="text"
4 units, 3 code points
U+0061 U+1F600 U+0062
6 vowels
```

</details>

The string has 4 code units but 3 code points, and `s.length()` also reports 4, because `length()` counts code units. Figure 2 shows where the extra unit comes from: the emoji is stored as the two surrogates `D83D` and `DE00`, and `codePoints()` joins them back into one element. The rule is to use `codePoints()` whenever you count, reverse, truncate or transform characters as a reader sees them, and to keep `chars()` for processing that only looks at ASCII. Counting the vowels of `"Functional Java"` is such a case, and it finds 6.

![The string a, grinning face, b. Top row, the three code points U+0061, U+1F600 and U+0062. Bottom row, the four UTF-16 code units 0061, D83D, DE00 and 0062; the emoji's code point spans the two middle units, the high and the low surrogate. Labels: codePoints() gives 3 elements, chars() gives 4.](figures/code-units.svg)

*Figure 2. One emoji, one code point, two code units.*

Two smaller traps come from `chars()` handing out `int` values. `"abc".chars().forEach(System.out::print)` prints `979899`, the three character codes run together, because `print(int)` is the overload that gets chosen. Cast inside the lambda, `c -> System.out.print((char) c)`, to print `abc`. And turning code points back into a `String` needs `appendCodePoint`, since `append(int)` would append the number. The program in the box below reverses the example string both ways. Reversing by code points keeps the emoji intact. Reversing by code units puts the low surrogate before the high one, which leaves two unpaired surrogates and no emoji. `StringBuilder.reverse()` already treats surrogate pairs as units, so it gets this right on its own.

<details><summary>Printing chars and reversing by code points</summary>

```java title="CodePoints.java"
import java.util.stream.Collectors;
import java.util.stream.IntStream;

public class CodePoints {
    static String hex(IntStream values) {
        return values.mapToObj(v -> "%04X".formatted(v))
                .collect(Collectors.joining(" "));
    }

    public static void main(String[] args) {
        "abc".chars().forEach(System.out::print);
        System.out.println();
        "abc".chars().forEach(c -> System.out.print((char) c));
        System.out.println();

        String s = "a\uD83D\uDE00b";    // 'a', one emoji, 'b'
        int[] points = s.codePoints().toArray();
        String byPoints = IntStream.range(0, points.length)
                .map(i -> points[points.length - 1 - i])
                .collect(StringBuilder::new,
                         StringBuilder::appendCodePoint,
                         StringBuilder::append)
                .toString();
        char[] units = s.toCharArray();
        String byUnits = IntStream.range(0, units.length)
                .mapToObj(i -> String.valueOf(units[units.length - 1 - i]))
                .collect(Collectors.joining());
        System.out.println("by code points: " + hex(byPoints.chars()));
        System.out.println("by code units:  " + hex(byUnits.chars()));
        System.out.println("StringBuilder:  "
                + hex(new StringBuilder(s).reverse().chars()));
    }
}
```

```text output-of="CodePoints"
979899
abc
by code points: 0062 D83D DE00 0061
by code units:  0062 DE00 D83D 0061
StringBuilder:  0062 D83D DE00 0061
```

</details>

> [!DEEPER] Going deeper
> A surrogate pair is computed from the code point by plain arithmetic. Subtract `0x10000` from the code point, which leaves a 20-bit number, here `0xF600`. Its top 10 bits, `0x3D`, are added to `0xD800` to give the high surrogate `0xD83D`, and its low 10 bits, `0x200`, are added to `0xDC00` to give the low surrogate `0xDE00`. The two ranges of surrogates are reserved and never stand for characters on their own, which is how `codePoints()` recognises a pair, and `Character.toChars(0x1F600)` does the computation for you.
>
> A code point is still not always what a reader calls one character. A letter with a combining accent (`e` followed by `U+0301`) is two code points that display as one `é`, and a national flag is two "regional indicator" code points. These user-perceived characters are called grapheme clusters, and in a Java regex `\X` matches one of them. For counting letters that a person typed, code points are the minimum and grapheme clusters are the correct unit.

There is more on Java strings, the string pool and `StringBuilder` in [the chapter on arrays and strings](/arrays-strings-and-stringbuilder-in-java#code-points).

<Quiz id="q5" />

## What boxing costs in a pipeline {#boxing}

The [boxing cost of generic functional interfaces](/java-functional-interfaces#boxing-cost) compounds inside a stream pipeline, because every stage passes objects. Consider the sum of squares of a list of numbers, written three ways: as a `Stream<Integer>` with `map` and `reduce(0, Integer::sum)`, as an `IntStream` with `map` and `sum()`, and as a plain `for` loop over an `int[]`. In the boxed version, `map(x -> x * x)` unboxes `x`, multiplies, and boxes the square into a new `Integer`. The `Integer` cache is guaranteed to hold the values from $-128$ to 127, and by default holds no others, as [the Integer cache section](/basics-of-java-for-c-programmers#integer-cache) explained, so for numbers up to 999, whose squares run up to 998001, almost every square is a fresh object. `reduce` then unboxes the running total and the square and boxes their sum again. The `IntStream` version does the same arithmetic on plain `int` values in registers and allocates nothing per element.

Measured with a proper benchmark harness, the boxed stream is about twenty times slower than the `IntStream`, and the `IntStream` is about as fast as the hand-written loop once the input is large. On a small input of 1000 numbers the stream machinery shows as a fixed setup cost of a few dozen nanoseconds, which the loop does not pay. The exact figures are in the box below.

> [!REALRUN] On a real machine
> The book's JMH benchmark runs the three versions over `values`, an `int[]` holding `i % 1000` for each index, and over the same numbers as a `List<Integer>`:
>
> ```java id="bench-src"
>     @Benchmark
>     public int boxedStream() {
>         return boxedValues.stream()
>                 .map(x -> x * x)
>                 .reduce(0, Integer::sum);
>     }
>
>     @Benchmark
>     public int intStream() {
>         return IntStream.of(values)
>                 .map(x -> x * x)
>                 .sum();
>     }
>
>     @Benchmark
>     public int loop() {
>         int sum = 0;
>         for (int x : values) {
>             sum += x * x;
>         }
>         return sum;
>     }
> ```
>
> On an Apple M3 Pro with JDK 25 (average time per call, microseconds):
>
> | size | boxed stream | IntStream | loop |
> |---|---|---|---|
> | 1000 | 3.373 µs | 0.170 µs | 0.104 µs |
> | 100000 | 404.7 µs | 19.41 µs | 18.80 µs |
>
> At 100000 elements the boxed stream takes 20.9 times as long as the `IntStream`, about 4 ns per element against 0.19 ns, and the `IntStream` is within 3.3% of the loop. At 1000 elements the `IntStream` costs 0.066 µs more than the loop, the fixed setup of the pipeline.

The practical rule is this: as soon as a pipeline starts doing arithmetic, switch to a primitive stream with `mapToInt`, `mapToLong` or `mapToDouble`, and stay there until the end. `reduce(0, Integer::sum)` on a `Stream<Integer>` is almost always better written as `mapToInt(Integer::intValue).sum()`, or better still with the `mapToInt` placed at the first step that produces a number. [The performance chapter](/performance-of-modern-java#streams-loops) measures boxing outside streams and explains how to benchmark without fooling yourself.

<Quiz id="q6" />

## IntStream idioms {#idioms}

Much array and index code has a compact form with `IntStream`. Four idioms come up again and again: the index of the maximum, all pairs of indices, counting into an array and prefix sums with sliding windows. The listing below works on eight days of temperatures, 12, 15, 11, 18, 21, 19, 14 and 16 degrees:

```java id="idioms-src"
        int[] temps = {12, 15, 11, 18, 21, 19, 14, 16};
        int warmest = IntStream.range(0, temps.length)
                .reduce((i, j) -> temps[j] > temps[i] ? j : i)
                .orElseThrow();
        int[] prefix = new int[temps.length + 1];
        System.arraycopy(temps, 0, prefix, 1, temps.length);
        Arrays.parallelPrefix(prefix, Integer::sum);
        // sum of temps[i..j) is prefix[j] - prefix[i]
        int k = 3;
        double[] movingAverage = IntStream
                .rangeClosed(0, temps.length - k)
                .mapToDouble(i -> (prefix[i + k] - prefix[i])
                                  / (double) k)
                .toArray();
```

**The index of the maximum.** `max()` gives the largest value, but often the question is *where* it is. Reducing the range of indices, keeping whichever index points to the larger value, answers that without boxing. The warmest day is day 4, with 21 degrees. With the strict `>`, ties go to the earlier index, as a loop with `if (temps[j] > temps[best])` would decide them; with `>=`, the later index wins.

**Prefix sums.** A prefix-sum array holds at position $j$ the sum of the first $j$ elements, with a leading 0. For the temperatures it is 0, 12, 27, 38, 56, 77, 96, 110, 126. `Arrays.parallelPrefix` computes it in place, in parallel for large arrays, which is allowed because addition is associative, the law that [the terminal operations chapter](/stream-terminal-operations#laws) requires of every reduction. The leading zero makes every range sum one subtraction: the sum of `temps[i]` up to but excluding `temps[j]` is `prefix[j] - prefix[i]`.

**Sliding windows.** With prefix sums every window costs one subtraction, however wide it is. A three-day moving average is a range of window start positions, 0 to $8 - 3 = 5$, each mapped to its mean. Figure 3 shows the window that starts at day 3: $96 - 38 = 58$, so its mean is $58 / 3 \approx 19.3$. The six means, rounded to one decimal, are 12.7, 14.7, 16.7, 19.3, 18.0 and 16.3.

![Top row: the eight temperatures 12, 15, 11, 18, 21, 19, 14, 16 at days 0 to 7, with days 3, 4 and 5 (18, 21, 19) highlighted as one window. Bottom row: the prefix sums 0, 12, 27, 38, 56, 77, 96, 110, 126 at positions 0 to 8. Arrows mark prefix[6] = 96 and prefix[3] = 38, and the window sum is 96 minus 38, which is 58.](figures/prefix-window.svg)

*Figure 3. A window sum is the difference of two prefix sums.*

The same windows can be built with `Gatherers.windowSliding` (Java 24), which [the gatherers chapter](/stream-gatherers#windows) introduces. It is simpler for objects and for streams you cannot index. For arrays of numbers prefix sums are faster: each window costs $O(1)$ instead of $O(k)$, and nothing is boxed.

**All pairs.** Nested ranges produce every pair of indices with $i < j$, such as every match of a round-robin tournament. The inner range starts at `i + 1`, so no pair appears twice and nobody plays themselves; four players give $4 \cdot 3 / 2 = 6$ matches. `IntStream.flatMap` must return another `IntStream`, so to produce objects the outer range uses `mapToObj` to make a `Stream<String>` per index, and `flatMap(Function.identity())` flattens them.

**Counting into an array.** Counting letters needs 26 counters, and an `int[26]` is simpler and faster than a map. The three-argument `collect` from [mutable reduction](/stream-terminal-operations#mutable) works on primitive streams too, with an `int[]` as the container. Its combiner adds two count arrays element by element, so the pipeline stays correct in parallel. The filter keeps only ASCII letters, so the index `c - 'a'` cannot leave the array; `Character.isLetter` alone would also accept a letter such as `é`, whose index would be far outside it. For the text "Functional Programming in Java", the letters seen at least three times are a and n, four times each, and i, three times.

**Filling arrays.** `Arrays.setAll(array, i -> ...)` fills an existing array from a function of the index, and `Arrays.parallelSetAll` does the same in parallel. They are the array counterparts of `IntStream.range(0, n).map(f).toArray()`, which allocates a new array instead. The parallel versions belong with the other [parallel array operations](/parallel-streams#arrays).

<details><summary>The other idioms in code, and the output of all of them</summary>

```java id="idioms-more"
        List<String> players = List.of("Ann", "Bob", "Cy", "Di");
        int n = players.size();
        List<String> matches = IntStream.range(0, n)
                .mapToObj(i -> IntStream.range(i + 1, n)
                        .mapToObj(j -> players.get(i) + "-"
                                       + players.get(j)))
                .flatMap(Function.identity())
                .toList();

        int[] freq = "Functional Programming in Java".chars()
                .filter(c -> c < 128 && Character.isLetter(c))
                .map(Character::toLowerCase)
                .collect(() -> new int[26],
                         (counts, c) -> counts[c - 'a']++,
                         (a, b) -> Arrays.setAll(a, i -> a[i] + b[i]));

        int[] squares = new int[8];
        Arrays.setAll(squares, i -> i * i);
        double[] halves = new double[5];
        Arrays.parallelSetAll(halves, i -> Math.pow(0.5, i));
```

```text id="idioms-out" output-of="idioms"
[Ann-Bob, Ann-Cy, Ann-Di, Bob-Cy, Bob-Di, Cy-Di]
warmest day: 4 (21 degrees)
letters seen 3+ times: a=4 i=3 n=4
[0, 1, 4, 9, 16, 25, 36, 49]
[1.0, 0.5, 0.25, 0.125, 0.0625]
prefix sums: [0, 12, 27, 38, 56, 77, 96, 110, 126]
3-day means: [12.7, 14.7, 16.7, 19.3, 18.0, 16.3]
```

</details>

**Problem.** Using the prefix sums of the temperatures, find the start of the three-day window with the highest total, with one `IntStream` pipeline over the window positions. What is the start, and what is the total?

> [!SOLUTION] Show solution
>
> 1. The window starting at $i$ sums to `prefix[i + 3] - prefix[i]`, and the starts run from 0 to 5. Reduce the starts the way the warmest day was found, keeping the start with the larger window sum:
>
>    reduce `rangeClosed(0, 5)` with `(i, j) -> sum(j) > sum(i) ? j : i`, where `sum(i)` is the subtraction above.
>
> 2. The six window sums are the differences of prefix sums three apart:
>
>    $$
>    \begin{aligned}
>    38 - 0 &= 38, & 56 - 12 &= 44,\\
>    77 - 27 &= 50, & 96 - 38 &= 58,\\
>    110 - 56 &= 54, & 126 - 77 &= 49.
>    \end{aligned}
>    $$
>
> 3. The largest is 58, at start 3, the days with 18, 21 and 19 degrees. With the strict `>`, a tie would keep the earlier window.

<Quiz id="q7" />

## Worked example: estimating π {#monte-carlo}

Monte Carlo methods estimate a quantity by averaging over random samples, and primitive streams of random numbers are made for them. A quarter of the unit circle fills the part of the unit square where $x^2 + y^2 \le 1$, and its area is $\pi/4$. That gives two estimates of π, drawn in Figure 4. The first averages the height of the quarter circle, $\sqrt{1 - x^2}$, over random $x$ between 0 and 1: the mean height is the area. The second throws random darts at the square and counts how many land inside the circle: the fraction inside is the area. Either result times 4 estimates π.

![A unit square with corners at 0 and 1 on both axes and the quarter circle x squared plus y squared equals 1 drawn inside it. Filled dots inside the arc are hits, hollow dots outside are misses. At x = 0.6 a vertical line rises to the arc at height 0.8, the square root of 1 minus 0.36. Labels: area pi over 4; darts count hits; heights average the arc.](figures/darts.svg)

*Figure 4. Two estimates of π/4: the fraction of darts under the arc, and the mean height of the arc.*

Random experiments should still be reproducible, so the program does not call `Math.random()`. It creates a generator by algorithm name with `RandomGeneratorFactory`, added in Java 17 with the `RandomGenerator` interface (JEP 356), and seeds it with 42. With the same algorithm and seed, a generator produces the same sequence on every run:

```java id="montecarlo-src"
    static RandomGenerator seeded() {
        return RandomGeneratorFactory.of("L64X128MixRandom").create(42);
    }

    /** Four times the mean height of a quarter circle. */
    static double byArea(int n) {
        return 4 * seeded().doubles(n)
                .map(x -> Math.sqrt(1 - x * x))
                .average()
                .orElseThrow();
    }

    /** Four times the fraction of darts inside the quarter circle. */
    static double byDarts(int n) {
        double[] u = seeded().doubles(2L * n).toArray();
        long hits = IntStream.range(0, n)
                .filter(i -> {
                    double x = u[2 * i];
                    double y = u[2 * i + 1];
                    return x * x + y * y <= 1;
                })
                .count();
        return 4.0 * hits / n;
    }
```

The area estimate is a single primitive pipeline: `doubles(n)` gives a `DoubleStream` of `n` random numbers in $[0, 1)$, `map` turns each into a height and `average` takes the mean. Darts need two random numbers each, and a `DoubleStream` cannot pair up consecutive elements by itself (on a `Stream<Double>`, `Gatherers.windowFixed(2)` can, at the price of boxing every number). This version draws $2n$ numbers into an array and streams over the dart indices, reading the coordinates at $2i$ and $2i + 1$. The `main` method runs both for $n$ = 100, 10000 and 1000000:

| n | area | error | darts | error |
|---|---|---|---|---|
| 100 | 3.064850 | 0.076743 | 3.080000 | 0.061593 |
| 10000 | 3.149997 | 0.008404 | 3.146000 | 0.004407 |
| 1000000 | 3.142924 | 0.001331 | 3.139616 | 0.001977 |

<details><summary>The full program and its output</summary>

```java id="montecarlo-main"
    public static void main(String[] args) {
        System.out.printf("%10s %10s %9s %10s %9s%n",
                "n", "area", "error", "darts", "error");
        for (int n = 100; n <= 10_000_000; n *= 100) {
            double a = byArea(n);
            double d = byDarts(n);
            System.out.printf("%,10d %10.6f %9.6f %10.6f %9.6f%n",
                    n, a, Math.abs(a - Math.PI),
                    d, Math.abs(d - Math.PI));
        }
        System.out.println("same seed, same answer: "
                + (byArea(1_000) == byArea(1_000)));
    }
```

```text id="montecarlo-out" output-of="montecarlo"
         n       area     error      darts     error
       100   3.064850  0.076743   3.080000  0.061593
    10,000   3.149997  0.008404   3.146000  0.004407
 1,000,000   3.142924  0.001331   3.139616  0.001977
same seed, same answer: true
```

</details>

Both estimates approach π, but slowly. The error of a Monte Carlo estimate shrinks like $1/\sqrt{n}$, so a hundred times more samples cut the typical error by a factor of 10 and buy about one more correct digit. The area column shrinks roughly that way, from 0.077 to 0.0084 to 0.0013; the darts column is less regular. A single run proves little about which method is better: with this seed the darts are closer at 10000 samples and the heights at 1000000, and another seed could reverse both. In theory averaging heights wins, because every sample contributes a fraction instead of a plain yes or no, which gives it the smaller variance.

> [!DEEPER] Going deeper
> The variances can be computed exactly. One height sample is $4\sqrt{1 - x^2}$; its mean is π and its mean square is $16 \cdot E[1 - x^2] = 16 \cdot 2/3$, so its variance is $32/3 - \pi^2 \approx 0.797$. One dart is 4 with probability $\pi/4$ and 0 otherwise, so its variance is $16 \cdot (\pi/4)(1 - \pi/4) = \pi(4 - \pi) \approx 2.697$. The standard error of a mean of $n$ samples is the square root of the variance divided by $n$: at $n = 10000$ that is about 0.0089 for heights and 0.0164 for darts. The observed errors, 0.0084 and 0.0044, are of that size, the darts simply being lucky with this seed.

**Random generators are not thread-safe.** Most `RandomGenerator` implementations, including `L64X128MixRandom`, are not safe to share between threads. A lambda that calls `generator.nextDouble()` from a parallel stream shares one generator among several threads, and the results are then neither correct nor reproducible. Draw the numbers with the generator's own stream methods, such as `doubles(n)`, or give each parallel task its own generator.

<Quiz id="q8" />

## A last exercise: darts in parallel {#exercise}

Make the dart estimate run in parallel while giving the same answer on every run, whatever the number of cores. Split the darts into a fixed number of chunks, say 16, independent of the machine. Give each chunk its own generator, created from a seed derived from the chunk index, such as `42 + chunk`. Count the hits of each chunk as a `long`, and add the counts with a parallel `IntStream.range(0, 16)`, `mapToLong(...)` and `sum()`. Integer addition is associative and exact, so the total is the same in whatever order the chunks finish. The answer will differ from the sequential version's, because the random numbers differ, but it will not change from run to run. How [parallel streams](/parallel-streams) split and schedule such work is the subject of a later chapter; the next one, [streams everywhere](/streams-everywhere), tours the other sources of streams in the JDK, from files and archives to random numbers and processes.
