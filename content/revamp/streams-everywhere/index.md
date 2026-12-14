---
title: "Streams Everywhere: Sources Across the JDK"
slug: "streams-everywhere"
date: "2026-12-14"
updated: "2026-12-14"
description: "Collections are only one source of streams. This chapter tours the stream sources of the JDK, from files, text, generators, dates and random numbers to iterators, HTTP responses, ZIP archives and processes, and shows which of them must be closed and why."
tags: [java, streams, files, nio, regex, random, iterators, http, zip, processes, try-with-resources]
series: "Java"
series_order: 43
teaches: [files-lines-walk-find, text-streams-lines-and-patterns, stream-iterate-generate-builder, stream-concat-pitfall, date-and-random-streams, bridging-iterators-to-streams, archive-and-process-streams, http-response-streams]
mentions: [try-with-resources, stream-onclose, path-and-files, chars-and-codepoints, text-blocks, regex-basics, matches-replaceall-split, takewhile-dropwhile, spliterator, source-splittability, uncheckedioexception-wrapping, java-net-http-client, jdk-httpserver, http-body-handlers, collectors-groupingby, records, java-time-local-types, duration-and-period, validation-accumulating-errors, unicode-and-charsets, map-filter-flatmap]
prerequisites: [stream-sources, intermediate-vs-terminal-ops, laziness-and-short-circuiting, stream-onclose, try-with-resources, path-and-files, primitive-streams]
merged_from: []
---

Collections are the most common source of streams, and almost every pipeline so far in this series has begun with `list.stream()`. The JDK offers many more. Wherever a sequence of values occurs naturally, such as the lines of a file, the entries of a directory tree, the matches of a regular expression, the days between two dates or the lines a child process prints, some method returns it as a stream. Knowing these methods lets you write a whole program as one pipeline, from input to result.

Each new source also raises two questions that a list never does. Does the stream hold a resource, such as an open file or a network connection, that someone must close? And does the stream know how many elements it has, which decides how well it splits for parallel work? This chapter answers the first question for every source it shows, and the second for the sources where it matters most: iterators, files and concat.

**Prerequisites:** [your first streams](/do-you-know-java-streams) for pipelines and laziness, [intermediate operations](/stream-intermediate-operations) for `takeWhile`, `flatMap` and `onClose`, [primitive streams](/primitive-streams) for `IntStream`, and try-with-resources from [exception handling](/java-exception-handling). The file examples use `Path` and `Files` from the [NIO chapter](/java-nio-building-scalable-and-high-performance-applications), and the readers of [classic Java I/O](/traditional-java-io) appear once or twice.

![Seven groups of stream sources, one per row. Files: Files.lines, list, walk and find, and BufferedReader.lines. Text: String.lines, Pattern.splitAsStream, Matcher.results and Scanner.tokens. Generated: Stream.iterate, generate, builder and concat. Values: LocalDate.datesUntil, RandomGenerator.ints, BitSet.stream and Arrays.stream. Iterators: StreamSupport with Spliterators. Outside the JVM: BodyHandlers.ofLines, ZipFile.stream and Process.inputReader. Processes: ProcessHandle.allProcesses. The Files row and the Outside the JVM row are outlined in orange because their streams are backed by a resource that must be closed, through the stream or through the object that made it. The Processes row has no orange outline.](figures/sources-map.svg)
*Figure 1. Stream sources across the JDK, grouped by where the elements come from. Orange rows are backed by a resource that must be closed, either through the stream or through the object that made it.*

## Files and directories {#files}

`Files.lines(path)` returns the lines of a text file as a `Stream<String>`. It reads lazily: lines come off the disk as the pipeline asks for them, so the file is never held in memory as a whole, and a file of several gigabytes is processed as easily as a short one.

The price of this laziness is that the stream keeps the file open for as long as the stream lives. A terminal operation reads the lines but does not close the stream. `Stream` implements `AutoCloseable`, and `Files.lines` registers an `onClose` action that closes the file, so the right way to use it is a try-with-resources statement. The book's example builds a tiny project in a temporary directory, with a README and two Java files, one of which contains a TODO comment, and runs three file streams over it:

```java id="files-src"
        long todos;
        try (Stream<String> lines =
                     Files.lines(root.resolve("src/main/App.java"))) {
            todos = lines.filter(l -> l.contains("TODO")).count();
        }                                       // closes the file
        List<String> javaFiles;
        try (Stream<Path> paths = Files.walk(root)) {
            javaFiles = paths
                    .filter(p -> p.toString().endsWith(".java"))
                    .map(p -> root.relativize(p).toString())
                    .sorted()
                    .toList();
        }
        try (Stream<Path> entries = Files.list(root)) {
            System.out.println(entries
                    .map(p -> p.getFileName().toString())
                    .sorted()
                    .toList());
        }
```

The program prints `TODO lines: 1`, then the two Java files as relative paths, then `[README.md, src]` for the top-level directory. Four methods of `Files` return streams, and they differ in what they visit:

- `Files.lines(path)` decodes the file as UTF-8, whatever the platform's default charset is. Pass a `Charset` as the second argument for any other encoding.
- `Files.walk(start)` visits a whole tree depth-first, and its first element is `start` itself. An overload takes a maximum depth, so `Files.walk(root, 1)` gives the start and its direct children. Symbolic links are not followed unless you pass `FileVisitOption.FOLLOW_LINKS`.
- `Files.list(dir)` gives only the entries directly inside one directory, without the directory itself, and never descends.
- `Files.find(start, maxDepth, matcher)` walks like `walk`, but its matcher is a `BiPredicate<Path, BasicFileAttributes>`. The attributes come from the walk itself, so the matcher can test a file's size, type or modification time without asking the file system again for every path.

For a small file, `Files.readAllLines(path)` and `Files.readString(path)`, the second added in Java 11, read everything at once into a `List<String>` or a `String`. They close the file before returning, so they need no try-with-resources, but they hold the whole file in memory.

The order of the entries inside one directory is whatever the file system returns, which differs between machines. That is why the example sorts before printing. A walk that prints in "directory order" can pass its tests on your laptop and fail on a build server.

Text that does not come from a file on disk, such as a resource inside a JAR, standard input or a socket, arrives through a `Reader`. Every `BufferedReader` has a `lines()` method for it. That stream has no close action of its own: closing it leaves the reader open, so the try-with-resources statement belongs around the reader.

<details><summary>BufferedReader.lines and the output of the files program</summary>

```java id="reader-src"
        Path readme = root.resolve("README.md");
        try (BufferedReader in = Files.newBufferedReader(readme)) {
            in.lines().forEach(System.out::println);
        }
```

```text id="files-out" output-of="filesources"
TODO lines: 1
[src/main/App.java, src/main/Util.java]
[README.md, src]
# Tally
```

</details>

> [!WARNING] Forgetting to close file streams
> A stream from `Files.lines`, `list`, `walk` or `find` keeps a file or directory handle open until the stream is closed, and a terminal operation does not close it. A loop that calls `Files.lines(p).count()` for thousands of files without try-with-resources can fail with "Too many open files" long before the garbage collector happens to release the leaked handles, because the operating system limits how many files one process may hold open. Streams over collections hold nothing and need no closing. For I/O, close whatever owns the resource. That is the stream itself for `Files.lines`, `list`, `walk` and `find` and for an HTTP body of lines. For `BufferedReader.lines` and `ZipFile.stream`, whose streams have no close action of their own, it is the reader or the `ZipFile`, including the reader that `Process.inputReader` returns.

![Four steps of a try-with-resources block around Files.lines, with a bar on the right showing how long the file is open. Step one, try with Files.lines: the file is opened. Step two, filter and count: lines are read as count pulls them. Step three, after count has returned: the stream and the file are still open. Step four, the closing brace: close runs the onClose action and the file is closed. The bar runs from step one to step four.](figures/file-lifetime.svg)
*Figure 2. The file opens when `Files.lines` is called and closes only when the stream is closed, at the end of the try block.*

**Errors before and during the stream.** `Files.lines` declares `throws IOException`, and that exception is thrown when the file is opened, for example a `NoSuchFileException` for a missing file. Once the stream exists, its lambdas cannot throw checked exceptions, so an I/O error while reading arrives as an `UncheckedIOException`, thrown by whichever operation was pulling lines at that moment. The most common case is a file that is not valid UTF-8. The word "café" saved in ISO-8859-1 stores é as the single byte `0xE9`, which UTF-8 does not accept on its own, so reading that file fails with an `UncheckedIOException` whose cause is a `MalformedInputException`. The fix is to name the file's real charset, as in `Files.lines(file, ISO_8859_1)`. The program below shows both kinds of failure, and the chapter on [checked exceptions and lambdas](/checked-exceptions-and-lambdas) discusses the general problem.

<details><summary>Full program: an error when opening and an error while reading</summary>

```java title="MalformedLines.java"
import java.io.IOException;
import java.io.UncheckedIOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import java.util.stream.Stream;

public class MalformedLines {
    public static void main(String[] args) throws IOException {
        try (Stream<String> lines = Files.lines(Path.of("missing.txt"))) {
            System.out.println(lines.count());
        } catch (IOException e) {                        // thrown when opening
            System.out.println("open: " + e.getClass().getSimpleName());
        }

        Path file = Path.of("latin1.txt");               // "café" in ISO-8859-1
        Files.write(file, new byte[] {'c', 'a', 'f', (byte) 0xE9, '\n'});
        try (Stream<String> lines = Files.lines(file)) { // decodes UTF-8
            List<String> all = lines.toList();
            System.out.println(all);
        } catch (UncheckedIOException e) {               // thrown while reading
            System.out.println("read: " + e.getClass().getSimpleName()
                    + " caused by " + e.getCause().getClass().getSimpleName());
        } finally {
            Files.delete(file);
        }
    }
}
```

```text output-of="MalformedLines"
open: NoSuchFileException
read: UncheckedIOException caused by MalformedInputException
```

</details>

<Quiz id="q1" />

## Text: lines, splits, matches and tokens {#text}

Text is sequences at every level. A document is a sequence of lines, a line is a sequence of fields, and a field is a sequence of characters. The JDK has a stream for each level. The book's example works on a text block of two ledger postings, each with a date, an account and an amount:

```java id="text-src"
        String text = """
                2026-01-05 Expenses:Food 124.50
                2026-02-03 Expenses:Food 98.00
                """;
        long nonBlank = text.lines()                         // Java 11
                .filter(l -> !l.isBlank())
                .count();

        List<String> fields = Pattern.compile("\\s+")
                .splitAsStream("2026-01-05   Expenses:Food  124.50")
                .toList();

        List<String> amounts = Pattern.compile("\\d+\\.\\d{2}")
                .matcher(text)
                .results()                                   // Java 9
                .map(MatchResult::group)
                .toList();

        List<String> tokens = new Scanner("a b  c")
                .tokens()                                    // Java 9
                .toList();
```

Printed on one line, the four results are the count 2, the three fields of the posting, the two amounts `124.50` and `98.00`, and the tokens `[a, b, c]`.

- `String.lines()`, added in Java 11, splits a string at every line terminator, which may be `\n`, `\r` or `\r\n`. It is the right way to process a multi-line string, text blocks included. A terminator at the very end does not produce an empty last line, so the text block, which ends with a newline, has exactly two lines.
- `Pattern.splitAsStream(input)` is `String.split` as a lazy stream. The fields come out one at a time, so a very long input is never first turned into an array of every piece. The pattern `\s+` treats a whole run of whitespace as one separator, which is why the three spaces after the date produce no empty fields.
- `Matcher.results()`, added in Java 9, streams every match of a regular expression as a `MatchResult`. A match result carries the matched text (`group()`), its capturing groups and its position (`start()` and `end()`). `Scanner.findAll(pattern)`, also from Java 9, does the same for any input a `Scanner` can read.
- `Scanner.tokens()`, from Java 9, streams the tokens of a `Scanner`'s input. Tokens are separated by whitespace by default, so the two spaces between `b` and `c` give no empty token.

At the level of characters, `chars()` and `codePoints()` return an `IntStream`; the [primitive streams](/primitive-streams#text) chapter explains why `codePoints()` is the safe choice for text that may contain emoji or other characters outside the 16-bit range.

Two details of these methods catch people out. The first concerns line endings. On a file written with Windows line endings, `split("\n")` leaves a carriage return at the end of every line, while `lines()` removes it. A field that ends in an invisible `\r` then fails every `equals` test. The second concerns separators at the start. When the input begins with a separator, both `split` and `splitAsStream` produce an empty first field, although they drop empty fields at the end. A row that starts with two spaces splits on `\s+` into four fields, the first one empty; stripping the row first gives the expected three. The program below shows both.

<details><summary>Full program: line endings and a leading separator</summary>

```java title="TextTraps.java"
import java.util.List;
import java.util.regex.Pattern;

public class TextTraps {
    public static void main(String[] args) {
        String text = "alpha\r\nbeta\n\ngamma\n";
        List<String> lines = text.lines().toList();
        String[] parts = text.split("\n");
        System.out.println(lines.size() + " lines: " + lines);
        System.out.println(parts.length + " parts, first ends in CR: "
                + parts[0].endsWith("\r"));

        Pattern spaces = Pattern.compile("\\s+");
        String row = "  2026-01-05 Food 124.50";
        List<String> raw = spaces.splitAsStream(row).toList();
        List<String> stripped = spaces.splitAsStream(row.strip()).toList();
        System.out.println(raw.size() + " fields: " + raw);
        System.out.println(stripped.size() + " fields: " + stripped);
    }
}
```

```text output-of="TextTraps"
4 lines: [alpha, beta, , gamma]
4 parts, first ends in CR: true
4 fields: [, 2026-01-05, Food, 124.50]
3 fields: [2026-01-05, Food, 124.50]
```

</details>

Both methods give 4 elements for the string with the Windows ending, an empty line and a final newline: the empty line in the middle is kept and the final newline adds nothing. Only the parts from `split` still carry the carriage return.

<Quiz id="q2" />

## Generated streams: iterate, generate and Stream.Builder {#generated}

Some streams have no underlying data at all. Each element is computed at the moment the pipeline asks for it.

```java id="gen-src"
        List<Integer> doubling = Stream.iterate(1, x -> x * 2)
                .limit(6).toList();
        List<Integer> bounded = Stream.iterate(1, x -> x <= 100,
                                               x -> x * 3)
                .toList();
        Random random = new Random(42);
        List<Integer> dice =
                Stream.generate(() -> random.nextInt(6) + 1)
                      .limit(5).toList();

        Stream.Builder<String> builder = Stream.builder();
        builder.add("built").add("by").add("hand");
        List<String> built = builder.build().toList();
```

The four lists are the powers of two from 1 to 32, the powers of three from 1 to 81, five dice rolls `[3, 4, 1, 3, 1]`, and the three words `built`, `by` and `hand`.

- `Stream.iterate(seed, next)` produces the seed, then `next` applied to the seed, then `next` applied to that, and so on forever. The stream is infinite and ordered, so it needs `limit` or a short-circuiting operation to end; here `limit(6)` keeps the first six powers of two.
- `Stream.iterate(seed, hasNext, next)`, added in Java 9, behaves like the loop `for (x = seed; hasNext(x); x = next(x))`. The condition is tested before every element, the seed included, so the stream is empty when the seed already fails. With the condition `x <= 100` and tripling, the stream stops after 81 because the next value, 243, fails the test. On a sequential stream it gives the same elements as the two-argument form followed by `takeWhile(hasNext)`.
- `Stream.generate(supplier)` calls the supplier once for every element the pipeline pulls. Its stream is infinite and, unlike that of `iterate`, unordered: the elements have no positions the stream must keep, so a parallel `limit` may take whichever generated elements are ready first.
- `Stream.builder()` collects elements one at a time with `add`, which returns the builder so that calls chain, or with `accept`. Then `build()` turns them into a stream. A builder builds only once, and adding an element after `build()` throws `IllegalStateException`. A builder suits elements that arrive from code that is not a loop over a collection, such as a callback or a recursive walk.

**One random generator for all the elements.** The dice come from a single `Random` with seed 42, created before the pipeline and captured by the lambda. A version often seen in tutorials creates the generator inside the lambda, as in `() -> new Random().nextInt(100)`. That lambda builds a new `Random` for every element. Each new generator is seeded with a value that is very likely to differ from every other one, so the numbers still look random, but the program now allocates and seeds an object per element, and no seed can reproduce a run. The quality guarantees of a generator describe the sequence that one generator produces, and the first values of many separate generators are a different thing.

Create one generator outside the pipeline, or ask the generator itself for a stream. `random.ints(5, 1, 7)` gives five `int`s from 1 to 6, because the first bound is inclusive and the second exclusive. With seed 42 it rolls the same five dice as the `generate` version, which the program below confirms. When several threads draw numbers, as in a parallel stream, call `ThreadLocalRandom.current()` inside the lambda each time so that every thread uses its own generator. A `ThreadLocalRandom` stored in a variable and shared between threads is a misuse.

<details><summary>Full program: the same dice from generate and from ints</summary>

```java title="RandomStreams.java"
import java.util.List;
import java.util.Random;
import java.util.stream.Stream;

public class RandomStreams {
    public static void main(String[] args) {
        Random random = new Random(42);              // one generator
        List<Integer> generated =
                Stream.generate(() -> random.nextInt(6) + 1)
                      .limit(5).toList();

        Random again = new Random(42);               // same seed
        List<Integer> streamed = again.ints(5, 1, 7) // 5 values in 1..6
                                      .boxed().toList();

        System.out.println(generated + " " + streamed);
    }
}
```

```text output-of="RandomStreams"
[3, 4, 1, 3, 1] [3, 4, 1, 3, 1]
```

</details>

<Quiz id="q3" />

<Quiz id="q4" />

## Joining streams with concat {#concat}

`Stream.concat(first, second)` joins two streams lazily: it produces the elements of the first, then those of the second, and reads neither until a terminal operation asks. The result is ordered if both inputs are ordered and parallel if either is parallel, and closing it closes both inputs. In the book's example, joining a stream of `a` and `b` with a stream of `c` gives `[a, b, c]`.

Joining two streams this way costs almost nothing. Joining many streams one at a time in a loop is different, because every call wraps the result of the previous one:

```java id="deep-src"
        Runnable build = () -> {
            try {
                Stream<Integer> deep = Stream.empty();
                for (int i = 0; i < 100_000; i++) {
                    deep = Stream.concat(deep, Stream.of(i));
                }
                System.out.println(deep.count());
            } catch (StackOverflowError e) {
                System.out.println("StackOverflowError");
            }
        };
        Thread small = new Thread(null, build, "deep", 256 * 1024);
        small.start();
        small.join();
```

This prints `StackOverflowError`, and the stream is never counted. Each `concat` wraps its two arguments, so the loop builds a chain of wrappers as deep as the number of iterations, shown in Figure 3. That depth costs in two ways.

- **Stack.** Reading an element from the outermost wrapper recurses through every level to the innermost stream. Even building the chain recurses, because each new wrapper asks the chain below it for its combined characteristics and size.
- **Time.** Because each new `concat` walks the whole chain built so far, $n$ calls cost about $1 + 2 + \dots + n = n(n+1)/2$ steps, which grows like $n^2$. For 100,000 calls that is about 5 billion steps.

The example runs the loop on a thread with a 256 KiB stack so that it fails at once. On the default stack, once the JIT compiler has shrunk the frames, the same loop can run for minutes before it overflows.

![Left: the chain built by three calls of concat in a loop. Each concat node has the previous chain as its left child and one single-element stream as its right child, so the tree leans left and is as deep as the number of calls; the empty stream sits at the bottom. Right: the same three streams put into one stream and joined with flatMap, a single level with three children.](figures/deep-concat.svg)
*Figure 3. Repeated `concat` builds a chain as deep as the number of calls (left); `flatMap` over a stream of streams stays one level deep (right).*

The `concat` Javadoc warns about exactly this. To combine many streams, put them in a stream and flatten it, as in `Stream.of(a, b, c).flatMap(s -> s)`, or collect the parts into a list first and stream the list once.

> [!DEEPER] Going deeper
> Why does `concat` take exactly two streams, and why is it still useful? It keeps each input's spliterator, so the result can report an exact size when both inputs know theirs, and it keeps short-circuiting intact: `findFirst` on a concatenation reads one element. Before Java 10, `flatMap` did not short-circuit inside an inner stream. It pushed every element of the inner stream downstream, so a `flatMap` whose inner stream was infinite never finished, even under `findFirst`. That bug was fixed in Java 10, and today `flatMap` is the general tool, while `concat` remains convenient for joining a small, fixed number of streams.

<Quiz id="q5" />

## Dates, random numbers, bit sets and enums {#more}

A few more sources turn values that are not collections into streams:

```java id="dates-random-src"
        List<LocalDate> mondays = LocalDate.of(2026, 1, 5)
                .datesUntil(LocalDate.of(2026, 2, 1), Period.ofWeeks(1))
                .toList();
        List<Integer> lottery = RandomGeneratorFactory
                .of("L64X128MixRandom").create(42)
                .ints(1, 50)
                .distinct()
                .limit(6)
                .sorted()
                .boxed()
                .toList();
```

- `LocalDate.datesUntil(end)`, added in Java 9, streams every day from the start date up to the end date, which is excluded. An overload takes a step as a `Period`. Here weekly steps from Monday, 5 January 2026, to 1 February 2026 give the four Mondays of January 2026: the 5th, 12th, 19th and 26th.
- The package `java.util.random`, added in Java 17, introduced the `RandomGenerator` interface. `Random`, `ThreadLocalRandom` and `SplittableRandom` implement it, and so do newer algorithms such as `L64X128MixRandom`, which `RandomGeneratorFactory` creates by name. Every generator has `ints`, `longs` and `doubles` methods in four shapes: an infinite stream, a stream of a given length, and each of those between an inclusive origin and an exclusive bound. Here `ints(1, 50)` is an endless stream of numbers from 1 to 49, and the pipeline keeps the first six different ones and sorts them. With seed 42 the result is always `[17, 20, 22, 27, 31, 32]`.
- `BitSet.stream()` streams the indexes of the set bits, from lowest to highest, as an `IntStream`. A bit set with bits 3 and 7 set gives `[3, 7]`.
- Any array streams with `Stream.of` or `Arrays.stream`, including the array an enum's `values()` returns. `EnumSet.allOf(Weekday.class).stream()` does the same in declaration order.

The lottery pipeline puts `distinct` before `limit`, and the order matters in two ways. Written as `limit(6).distinct()`, it would take six draws and then drop repeats, which can leave fewer than six numbers. And `distinct` on an infinite stream ends only if enough distinct values exist. `ints(1, 5)` can produce only 1, 2, 3 and 4, so `ints(1, 5).distinct().limit(6)` waits forever for a fifth value that never comes.

<details><summary>Bit sets and enums, and the program's output</summary>

```java id="misc-src"
        BitSet flags = new BitSet();
        flags.set(3);
        flags.set(7);
        List<Integer> setBits = flags.stream().boxed().toList();
        List<Weekday> days = Stream.of(Weekday.values()).toList();
```

```text id="more-out" output-of="moresources"
[2026-01-05, 2026-01-12, 2026-01-19, 2026-01-26]
[17, 20, 22, 27, 31, 32]
[3, 7] [MON, TUE, WED, THU, FRI]
[from, an, iterator]
```

</details>

<Quiz id="q6" />

## Bridging from iterators {#bridge}

Older APIs, and some libraries, hand out an `Iterator` or an `Iterable` and no stream, and neither interface has a `stream()` method. Two classes bridge the gap. `Spliterators` wraps an iterator in a `Spliterator`, the [source abstraction](/stream-internals#spliterators) that every stream is built on, and `StreamSupport` makes a stream from that spliterator:

```java id="bridge-src"
        Iterator<String> legacy = List.of("from", "an", "iterator")
                .iterator();
        Stream<String> bridged = StreamSupport.stream(
                Spliterators.spliteratorUnknownSize(legacy,
                        Spliterator.ORDERED),
                false);                           // sequential
```

`bridged.toList()` gives `[from, an, iterator]`. The two arguments carry information that the stream cannot discover for itself.

- The **characteristics** tell the stream what it may assume about the elements ([characteristics](/stream-internals#characteristics) lists all eight). `ORDERED` says the iterator's order means something, so operations such as `findFirst` and `limit` must respect it. Others include `NONNULL`, `DISTINCT` and `SORTED`. The stream trusts them, so a false claim gives wrong results: with `DISTINCT`, for example, the stream may skip the work of `distinct()`.
- The **boolean** asks for a sequential stream (`false`) or a parallel one (`true`).

For an `Iterable`, pass `iterable.spliterator()` to `StreamSupport.stream` directly. The default `spliterator()` of `Iterable` also has an unknown size; collections override it with a spliterator that knows its size, which is why `list.stream()` needs none of this. An old `Enumeration`, still returned by a few APIs such as `ClassLoader.getResources`, first becomes an iterator with `asIterator()`, added in Java 9.

The bridged stream is as lazy as the iterator and uses it up. Nobody else should touch the iterator while the stream runs, and the stream, like every stream, can be consumed only once.

**Why an unknown size splits badly.** A parallel stream divides its source into pieces for several threads, which requires cutting the source in two again and again. An iterator can only be walked from the front, so its spliterator can split only by copying a batch of elements from the front into an array, and it cannot say how many elements remain. The pieces come out uneven, the copying costs time, and `count()` must walk every element. A bridged iterator is therefore a poor source for a [parallel stream](/parallel-streams#sources), and the `false` argument keeps it sequential. The [stream internals](/stream-internals#parallel) chapter shows how splitting works.

> [!DEEPER] Going deeper
> The JDK's iterator spliterator copies 1024 elements in its first split, 2048 in the next, and so on, growing by 1024 each time, so a long iterator does end up spread across threads, at the cost of copying. File sources show the contrast between a good and a poor parallel source. Since Java 9, `Files.lines` splits a file in UTF-8, US-ASCII or ISO-8859-1 by byte position at line breaks, so it divides evenly without reading ahead. `BufferedReader.lines()` is built on the iterator bridge shown above and splits only by copying batches.

<Quiz id="q7" />

## Streams over HTTP {#http}

The HTTP client in `java.net.http`, added in Java 11, decides what a response body becomes through a **body handler**. One of them, `BodyHandlers.ofLines()`, delivers the body as a `Stream<String>` of lines that are read as they arrive, so a large export can be processed without holding it in memory. To stay self-contained, the book's example starts its own small server, built into the JDK, on the loopback address and a free port chosen by the operating system. The server code is in the box below; the [HTTP client and server](/http-client-and-server#body-handlers) chapter covers both sides of HTTP properly, body handlers included. Here the subject is the client:

```java id="client-src"
            try (HttpClient client = HttpClient.newHttpClient()) {
                var request = HttpRequest.newBuilder(uri).build();
                HttpResponse<Stream<String>> response = client.send(
                        request, HttpResponse.BodyHandlers.ofLines());
                System.out.println("status " + response.statusCode());
                try (Stream<String> lines = response.body()) {
                    Map<String, Long> totals = lines
                            .skip(1)                          // header
                            .map(line -> line.split(","))
                            .collect(Collectors.groupingBy(
                                    f -> f[1], TreeMap::new,
                                    Collectors.summingLong(f ->
                                            Long.parseLong(f[2]))));
                    System.out.println(totals);
                }
            }
```

The server sends a CSV export with a header row and five postings, each an amount in cents for an account. The client skips the header, groups the rows by account into a `TreeMap` so that the keys print in order, and sums the cents. It prints `status 200` and then the map of totals, `Groceries=9435`, `Rent=120000` and `Transport=2400`, where the groceries total is $4250 + 1875 + 3310 = 9435$ cents.

- `send` returns as soon as the status line and the headers have arrived. The lines of the body are read only while the pipeline pulls them.
- The charset comes from the `charset` parameter of the response's `Content-Type` header, and is UTF-8 when the header names none.
- Until the body stream is closed or read to the end, it holds on to the connection. That is why it sits in its own try-with-resources block. The `HttpClient` itself has been `AutoCloseable` since Java 21.

> [!WARNING] A stream over a connection can fail halfway
> A network response can break in the middle when the connection drops. The lambdas cannot throw `IOException`, so the failure surfaces as an `UncheckedIOException` from whatever operation was pulling lines at that moment, possibly after half of the data has been processed. When partial results would do harm, such as postings already written to a database, collect the lines first and act afterwards, or use `BodyHandlers.ofString()` for small bodies.

<details><summary>The server of the example, and the output</summary>

```java id="server-src"
    static HttpServer startServer() throws IOException {
        var address = new InetSocketAddress(
                InetAddress.getLoopbackAddress(), 0);   // any free port
        HttpServer server = HttpServer.create(address, 0);
        server.createContext("/export.csv", exchange -> {
            byte[] body = CSV.getBytes(StandardCharsets.UTF_8);
            exchange.getResponseHeaders()
                    .set("Content-Type", "text/csv");
            exchange.sendResponseHeaders(200, body.length);
            try (var out = exchange.getResponseBody()) {
                out.write(body);
            }
        });
        server.start();
        return server;
    }
```

```text id="http-out" output-of="httplines"
status 200
{Groceries=9435, Rent=120000, Transport=2400}
```

</details>

## Archives {#zip}

A ZIP file is a sequence of entries, and `ZipFile.stream()` returns them as a `Stream<ZipEntry>`; `JarFile.stream()` does the same for JAR files. The book's example first writes a small archive with three entries: the ledger of January (two lines), the ledger of February (three lines) and a README. Streaming the entries, keeping files whose names start with `ledger/` and sorting the names is then an ordinary pipeline. Any single entry can be opened with `getInputStream` and read by lines, and the February ledger has 3 lines.

- `ZipFile.stream()` reads only the archive's central directory, the table of contents at the end of a ZIP file. It is cheap even for a large archive, and nothing is decompressed until some entry's input stream is read.
- The stream of entries must be used before the `ZipFile` is closed. Once the archive is closed, using the stream throws `IllegalStateException`.

There is a second, often more convenient, route. The ZIP file system provider mounts an archive as a `FileSystem`, and since Java 13 the call `FileSystems.newFileSystem(zipPath)` does so in one step. Every file stream from the [first section](#files) then works inside the archive unchanged. The example walks the archive from its root, keeps the `.txt` files and adds up their line counts, which gives $2 + 3 = 5$ lines; the README is not a `.txt` file.

Both the file system and the walk are resources, and one try-with-resources statement declares them both. Resources close in reverse order, so the walk closes first and the file system second, which is the order they need. The helper that counts the lines of one entry uses `Files.lines` in a try block of its own and wraps an `IOException` in an `UncheckedIOException`, because the lambda passed to `mapToLong` cannot throw a checked exception.

<details><summary>The archive program and its output</summary>

```java id="zip-src"
        try (ZipFile zip = new ZipFile(zipPath.toFile())) {
            List<String> ledgers = zip.stream()
                    .filter(e -> !e.isDirectory())
                    .map(ZipEntry::getName)
                    .filter(name -> name.startsWith("ledger/"))
                    .sorted()
                    .toList();
            System.out.println(ledgers);

            ZipEntry feb = zip.getEntry("ledger/2026-02.txt");
            try (var in = new BufferedReader(new InputStreamReader(
                    zip.getInputStream(feb), StandardCharsets.UTF_8))) {
                System.out.println("February lines: "
                        + in.lines().count());
            }
        }
        try (FileSystem fs = FileSystems.newFileSystem(zipPath);
             Stream<Path> paths = Files.walk(fs.getPath("/"))) {
            long lines = paths
                    .filter(p -> p.toString().endsWith(".txt"))
                    .mapToLong(ZipEntries::countLines)
                    .sum();
            System.out.println("ledger lines in the archive: " + lines);
        }
```

```java id="zip-count"
    static long countLines(Path p) {
        try (Stream<String> lines = Files.lines(p)) {
            return lines.count();
        } catch (IOException e) {
            throw new java.io.UncheckedIOException(e);
        }
    }
```

```text id="zip-out" output-of="zipentries"
[ledger/2026-01.txt, ledger/2026-02.txt]
February lines: 3
ledger lines in the archive: 5
```

</details>

## Processes {#processes}

The operating system's processes form a stream too. `ProcessHandle`, added in Java 9, represents a native process. `ProcessHandle.allProcesses()` streams a snapshot of every process the current one is allowed to see, and `children()` and `descendants()` stream the processes started from a given one. What the snapshot contains depends on the machine and on the operating system's permissions, so the book's example checks only something that is always true: the running JVM finds itself in the stream, and the program prints `this JVM is in allProcesses: true`.

A child process's output is a stream of lines as well. `Process.inputReader()`, added in Java 17, returns a `BufferedReader` over the child's standard output, and `outputWriter()` returns a writer to its standard input. The example starts a second JVM running `Echo`, a small class that streams its standard input with `lines()`, upper-cases each line and prints it. The parent writes three lines to the child and streams back the replies:

```java id="child-src"
        String java = ProcessHandle.current().info().command()
                .orElse("java");
        Process child = new ProcessBuilder(java, "-cp",
                System.getProperty("java.class.path"),
                Echo.class.getName())
                .redirectError(ProcessBuilder.Redirect.INHERIT)
                .start();
        System.out.println("child is our descendant: "
                + ProcessHandle.current().descendants()
                        .anyMatch(p -> p.pid() == child.pid()));
        try (var toChild = child.outputWriter()) {
            toChild.write("filter\nmap\nreduce\n");
        }
        List<String> replies;
        try (var fromChild = child.inputReader()) {
            replies = fromChild.lines().toList();
        }
```

The program prints `child is our descendant: true` and then `[FILTER, MAP, REDUCE], exit code 0`. The order of the two try blocks is the point of the example, and Figure 4 follows it.

![Two boxes, the parent JVM on the left and the child JVM running Echo on the right. An upper arrow from the parent to the child is labelled outputWriter, the child's standard input, carrying filter, map and reduce. A lower arrow from the child back to the parent is labelled inputReader, the child's standard output, carrying FILTER, MAP and REDUCE. Below, three steps in order: the parent writes and closes the writer; the child reads to the end of its input, replies and exits; the parent's lines stream ends when the child's output closes.](figures/process-pipes.svg)
*Figure 4. Parent and child are joined by two pipes. Closing the writer is what lets both sides finish.*

Closing the writer closes the child's standard input, which ends the child's own stream of input lines. The child then prints its last reply and exits, which closes its standard output, and `lines()` in the parent ends. Had the parent tried to read all the replies before closing the writer, the child would wait for the end of its input and the parent for the end of the child's output, and both processes would wait for each other forever.

A related hang needs no end-of-input at all. A pipe holds only a limited amount of data. If the parent writes a large input without reading, and the child writes its replies without the parent reading them, both block as soon as their pipes are full. Three short lines fit easily; for large data, write from one thread and read from another. The example sends the child's standard error to the parent's with `Redirect.INHERIT` for the same reason, since an error pipe that nobody reads can fill up too.

> [!DEEPER] Going deeper
> Is `allProcesses()` lazy? Its Javadoc calls the stream a snapshot and says that processes may start and end while the stream is in use, so a handle obtained from it may refer to a process that has already terminated. Check `isAlive()`, and read `info()` defensively: every field of `ProcessHandle.Info` is an `Optional` that is empty when the operating system does not reveal it. The Javadoc does not require closing the stream; the example uses try-with-resources anyway, a habit that costs nothing. One more detail concerns charsets. `inputReader()` decodes the child's output with the operating system's native encoding, the charset named by the `native.encoding` system property, because that is what other programs usually write. When you know the child writes UTF-8, say so with `inputReader(StandardCharsets.UTF_8)`.

<details><summary>The process snapshot, and the program's output</summary>

```java id="handles-src"
        long me = ProcessHandle.current().pid();
        boolean listed;
        try (Stream<ProcessHandle> all = ProcessHandle.allProcesses()) {
            listed = all.anyMatch(p -> p.pid() == me);
        }
```

```text id="proc-out" output-of="processes"
this JVM is in allProcesses: true
child is our descendant: true
[FILTER, MAP, REDUCE], exit code 0
```

</details>

<Quiz id="q8" />

## Loading a ledger file in one pipeline {#ledger}

In real programs these sources end up feeding ordinary pipelines. The book's ledger program, which records postings to accounts, keeps its data in a text file with one posting per line: a date, an account and an amount, separated by spaces. Blank lines are allowed, and lines that start with `#` are comments. Loading the file is one pipeline over `Files.lines`:

1. `map(String::strip)` removes leading and trailing whitespace.
2. A `filter` drops empty lines and comment lines.
3. `map(l -> l.split("\\s+"))` splits each line into its fields.
4. A second `map` builds a `Posting` record from the three fields, parsing the date and the amount.
5. `toList()` collects the postings.

A bank's CSV export differs in two ways: its first row is a header, which `skip(1)` removes, and its fields are separated by commas. A ledger file with a comment, two postings and a blank line between them loads as two postings, and a CSV file with one data row loads as one.

<details><summary>The two loaders and their output</summary>

```java id="ledger-src"
    static List<Posting> load(Path file) {
        try (Stream<String> lines = Files.lines(file)) {
            return lines
                    .map(String::strip)
                    .filter(l -> !l.isEmpty() && !l.startsWith("#"))
                    .map(l -> l.split("\\s+"))
                    .map(f -> new Posting(LocalDate.parse(f[0]), f[1],
                                          Double.parseDouble(f[2])))
                    .toList();
        } catch (IOException e) {
            throw new UncheckedIOException(e);
        }
    }
```

```java id="ledger-csv"
    static List<Posting> loadCsv(Path file) {
        try (Stream<String> lines = Files.lines(file)) {
            return lines
                    .skip(1)                         // the header row
                    .map(l -> l.split(","))
                    .map(f -> new Posting(LocalDate.parse(f[0].strip()),
                                          f[1].strip(),
                                          Double.parseDouble(f[2])))
                    .toList();
        } catch (IOException e) {
            throw new UncheckedIOException(e);
        }
    }
```

```text id="ledger-out" output-of="ledgerfile"
2026-01-05 Expenses:Food    124.50
2026-01-20 Expenses:Rent    950.00
2026-02-03 Expenses:Food     98.00
```

</details>

Both loaders stop with an exception at the first malformed line. That suits a program reading its own files, but it is the wrong behaviour for an import, where the user wants to see every bad line at once. The chapter on [errors as values](/errors-as-values#validation) introduces a `Validation` type that collects every error, and uses it to [import a bank statement](/errors-as-values#statement-import) that reports every bad row with its line number.

**A last exercise.** Using a stream of dates, count the Fridays that fall on the 13th of a month between 1 January 2026 and 31 December 2030, both included.

> [!SOLUTION] Show solution
>
> 1. The source is `start.datesUntil(end)` with `start` set to 1 January 2026. The end date is excluded, so `end` must be 1 January 2031 for 31 December 2030 to count.
> 2. Keep the 13th of each month with `filter(d -> d.getDayOfMonth() == 13)`.
> 3. Keep the Fridays with `filter(d -> d.getDayOfWeek() == FRIDAY)`, using the `DayOfWeek` constant.
> 4. Finish with `count()`.
>
> The five years contain 1826 days, of which 60 are the 13th of a month, and 9 of those are Fridays: in February, March and November of 2026, August of 2027, October of 2028, April and July of 2029, and September and December of 2030. A cheaper source visits only the thirteenths, with `datesUntil(end, Period.ofMonths(1))` starting on 13 January 2026, which streams the 60 dates directly.
