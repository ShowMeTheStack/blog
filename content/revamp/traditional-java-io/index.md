---
title: "Classic Java I/O: Byte Streams, Character Streams and Decorators"
slug: "traditional-java-io"
date: "2025-02-05T08:01:11.030Z"
updated: "2026-12-14"
description: "How the java.io package reads and writes bytes and text: charsets and the UTF-8 default, the four base classes, partial reads, decorators and bridges, buffering, closing and flushing, data streams, serialization and its dangers, and the console."
tags: [java, java-io, streams, charsets, utf-8, decorator-pattern, buffering, serialization]
series: "Java"
series_order: 26
teaches: [byte-vs-character-streams, unicode-and-charsets, default-charset-utf8-jep400, inputstream-outputstream-api, reader-writer-api, decorator-pattern, bridge-classes-inputstreamreader, buffering, try-with-resources-for-io, data-streams, mark-and-reset, console-io, partial-reads, flush-semantics, java-serialization-basics, transient-fields, serialversionuid, deserialization-security]
mentions: [char-is-utf16-code-unit, try-with-resources, suppressed-exceptions, syscall-cost, file-descriptors, fflush, int-for-eof, anonymous-classes, scanner-input-pitfalls, record-serialization, path-and-files, stream-sources, struct-serialization-portability]
prerequisites: [java-exception-handling, arrays-strings-and-stringbuilder-in-java, packages-nested-classes-and-access-control-in-java]
merged_from: [traditional-java-io]
---

A program that keeps a library catalog has to save it somewhere and read it back the next time it starts. In C that work goes through `FILE *` and functions such as `fgets` and `fwrite`, as the [C chapter on files](/files-as-databases-writing-and-reading-files) shows. Java's original answer is the package `java.io`. It treats every source and destination, whether a file, an array in memory, the keyboard or a network connection, as a **stream**: a sequence of bytes or characters that a program reads or writes in order, from the start to the end.

This chapter covers the classic stream classes: the charsets that turn bytes into characters, the four abstract base classes, the decorator design that stacks features such as buffering and compression, the rules for closing and flushing, binary data, object serialization and the console. It uses try-with-resources from the [exceptions chapter](/java-exception-handling#try-with-resources) and `char` values and code points from the [strings chapter](/arrays-strings-and-stringbuilder-in-java#code-points).

## Bytes, characters and charsets {#charsets}

A file holds bytes, values from 0 to 255, and nothing else. Whether those bytes are a photo, an archive or a line of text depends on how a program interprets them, so Java has two families of streams. **Byte streams**, the subclasses of `InputStream` and `OutputStream`, pass bytes through unchanged, which is what images, archives and every binary format need. **Character streams**, the subclasses of `Reader` and `Writer`, added in Java 1.1, deliver and accept `char` values and translate between characters and bytes at the boundary.

The translation needs a rule. Unicode gives every character a number called its **code point**: `c` is U+0063 and `é` is U+00E9. A **charset**, or character encoding, says how code points become bytes. Three common charsets differ in how many bytes they spend:

- **UTF-8** uses 1 to 4 bytes per code point. The 128 ASCII characters take one byte each, with the same values as in ASCII, so English text looks identical in both. `é` takes two bytes, `€` three and an emoji four.
- **UTF-16** uses 2 bytes for code points up to U+FFFF and 4 bytes, a surrogate pair, above that. A Java `char` is one UTF-16 code unit, so a `Reader` returns an emoji as two `char` values.
- **ISO-8859-1**, also called Latin-1, uses one byte per code point and can store only the first 256 code points.

The program below encodes the word "café" with each of them and then decodes the UTF-8 bytes with the wrong charset.

```java title="Charsets.java"
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;
import java.util.HexFormat;

public class Charsets {
    public static void main(String[] args) {
        String word = "café";
        HexFormat hex = HexFormat.ofDelimiter(" ");
        Charset[] charsets = {StandardCharsets.UTF_8, StandardCharsets.UTF_16,
                              StandardCharsets.UTF_16BE, StandardCharsets.ISO_8859_1};
        for (Charset charset : charsets) {
            byte[] bytes = word.getBytes(charset);
            System.out.printf("%-10s %2d bytes: %s%n", charset, bytes.length, hex.formatHex(bytes));
        }
        byte[] utf8 = word.getBytes(StandardCharsets.UTF_8);
        String misread = new String(utf8, StandardCharsets.ISO_8859_1);
        System.out.print("read back as ISO-8859-1: " + misread.length() + " chars,");
        for (int i = 0; i < misread.length(); i++) {
            System.out.printf(" U+%04X", (int) misread.charAt(i));
        }
        System.out.println();
        System.out.println("default charset: " + Charset.defaultCharset());
    }
}
```

```text id="charsets-out"
UTF-8       5 bytes: 63 61 66 c3 a9
UTF-16     10 bytes: fe ff 00 63 00 61 00 66 00 e9
UTF-16BE    8 bytes: 00 63 00 61 00 66 00 e9
ISO-8859-1  4 bytes: 63 61 66 e9
read back as ISO-8859-1: 5 chars, U+0063 U+0061 U+0066 U+00C3 U+00A9
default charset: UTF-8
```

The three ASCII letters are the same single bytes in UTF-8 and Latin-1, and `é` is the pair `c3 a9` in UTF-8. The charset named UTF-16 puts a **byte order mark**, `fe ff`, in front of the data to say that the bytes are big-endian; UTF-16BE fixes the order by its name and writes no mark. Decoding with the wrong charset does not fail. Latin-1 turns each byte into one character, so the two bytes of `é` become U+00C3 and U+00A9, and a reader sees "cafÃ©". Garbled text of this kind is called mojibake. Bytes do not record their charset, so the program has to know it.

![Four rows of boxes for the word café. The top row shows the four code points U+0063, U+0061, U+0066 and U+00E9. Below it, UTF-8 gives five bytes, 63 61 66 C3 A9, with the last two bracketed under é. UTF-16BE gives eight bytes, two per letter. ISO-8859-1 gives four bytes, 63 61 66 E9.](figures/charsets.svg)

*Figure 1. One word, three charsets. Only the letter é is encoded differently by each.*

**The default charset.** Many constructors and methods take no charset: `new FileReader(name)`, `new InputStreamReader(in)` and `String.getBytes()`, for example. They use the **default charset**. Since Java 18 (JEP 400) it is UTF-8 on every operating system, as the last line of the output shows. Before Java 18 it came from the operating system's locale, so the same program wrote UTF-8 on a typical Linux machine and windows-1252 on many Windows machines, and a file written on one was garbled on the other. Two things still follow the operating system: `System.out` and `System.err` encode with the console's charset, and the system property `native.encoding` names the platform's own charset.

The safe habit is to name the charset in every call that converts, with a constant such as `StandardCharsets.UTF_8`. The code then documents the file format and behaves the same on older JVMs. Prefer the overloads that take a `Charset` object to those that take a name such as `"UTF-8"`: a misspelt name is found only at run time, and the name-taking constructors of the bridge classes declare the checked `UnsupportedEncodingException`.

> [!DEEPER] Going deeper
> Encoding can meet a character that the charset cannot represent, such as `€` in Latin-1. `String.getBytes` and the writers replace it with the charset's replacement byte, `?` for Latin-1, without any error. Decoding bytes that are not valid in the charset gives the replacement character U+FFFD. Code that must reject bad data uses a `CharsetDecoder` set to report errors, which the [NIO chapter](/java-nio-building-scalable-and-high-performance-applications) covers.

<Quiz id="q1" />

## The four base classes {#base-classes}

Every stream class in `java.io` extends one of four abstract classes:

| | Bytes | Characters |
|---|---|---|
| Input | `InputStream` | `Reader` |
| Output | `OutputStream` | `Writer` |

The basic input method is the same in both families. `InputStream.read()` returns the next byte as an `int` from 0 to 255, or -1 at the end of the stream, and `Reader.read()` returns the next `char` as an `int` from 0 to 65535, or -1. The result is an `int` because a byte has 256 possible values and the end of the stream needs one more. A classic bug stores the result in a `byte` before testing it: the data byte 255 then becomes the `byte` -1, and the loop stops in the middle of the file. C has the same trap with `getc` and `EOF`.

The methods you will use most are these, with the release that added the newer ones:

| Method | What it does |
|---|---|
| `read()` | all input classes: one byte or `char`, or -1 at the end |
| `read(array)`, `read(array, off, len)` | all input classes: stores some data in the array and returns the count, or -1 |
| `readAllBytes`, `readNBytes` | read to the end, or until a requested count (`InputStream`, Java 9) |
| `transferTo` | copies the rest of the stream to an output given as its argument (`InputStream` 9, `Reader` 10) |
| `skip(n)` | all input classes: skips up to n and returns how many |
| `available()`, `ready()` | whether a read can proceed without waiting (`InputStream`, `Reader`) |
| `write(int)` | all output classes: one byte (the low 8 bits) or one `char` |
| `write(array)`, `write(str)` | all output classes: writes an array, a slice or (for `Writer`) a `String` |
| `flush()` | all output classes: passes buffered data on toward the destination |
| `close()` | all four: releases the resource, and closes any wrapped stream |

`available()` and `ready()` do not detect the end of a stream. A result of 0 or `false` only means that no data is waiting right now, which is normal for a keyboard or a network connection, so a loop such as `while (reader.ready())` can stop before the input is over. The only end-of-stream signals are -1 from `read` and `null` from `readLine`.

The concrete classes fall into three groups. Some read and write a real resource, such as `FileInputStream` and `FileOutputStream`. Some work on memory: `ByteArrayInputStream`, `ByteArrayOutputStream`, `StringReader`, `StringWriter`, `CharArrayReader` and `CharArrayWriter`. The rest wrap another stream and add a feature, and those are the subject of the [decorators section](#decorators). Figures 2 and 3 show how the classes are related.

![Two class trees. InputStream has the subclasses FileInputStream, ByteArrayInputStream, ObjectInputStream, SequenceInputStream and FilterInputStream; FilterInputStream has BufferedInputStream, DataInputStream, PushbackInputStream and InflaterInputStream, which has GZIPInputStream. OutputStream has FileOutputStream, ByteArrayOutputStream, ObjectOutputStream and FilterOutputStream; FilterOutputStream has BufferedOutputStream, DataOutputStream, PrintStream and DeflaterOutputStream, which has GZIPOutputStream.](figures/byte-hierarchy.svg)

*Figure 2. The main byte stream classes. Decorators extend FilterInputStream and FilterOutputStream; the object streams extend the base classes directly.*

![Two class trees. Reader has the subclasses InputStreamReader, which has FileReader; BufferedReader, which has LineNumberReader; StringReader; CharArrayReader; and FilterReader, which has PushbackReader. Writer has OutputStreamWriter, which has FileWriter; BufferedWriter; PrintWriter; StringWriter; CharArrayWriter; and FilterWriter.](figures/char-hierarchy.svg)

*Figure 3. The main character stream classes. BufferedReader, BufferedWriter and PrintWriter extend Reader and Writer directly, and FileReader and FileWriter are subclasses of the bridge classes.*

<Quiz id="q2" />

## read returns what is available {#partial-reads}

`read(buffer)` asks for up to `buffer.length` bytes and returns how many it actually stored. It waits until at least one byte is available or the stream ends, and then it returns with what it has. It may therefore return fewer bytes than requested although more data will follow: a pipe or a network connection returns what has arrived so far, the keyboard returns one line at a time, and a stream built from other streams may return only what one of them holds. Only -1 means the end. Correct code reads in a loop until -1 and uses the count that each call returns.

```java title="PartialReads.java"
import java.io.*;

public class PartialReads {
    public static void main(String[] args) throws IOException {
        try (FileOutputStream out = new FileOutputStream("data.bin")) {
            out.write(new byte[10_000]);                      // 10,000 zero bytes
        }
        try (FileInputStream in = new FileInputStream("data.bin")) {
            byte[] buffer = new byte[4096];
            int n;
            while ((n = in.read(buffer)) != -1) {
                System.out.println("file: read returned " + n);
            }
        }
        byte[] eight = new byte[8];
        System.out.println("joined: read returned " + joined().read(eight));
        System.out.println("joined: readNBytes returned " + joined().readNBytes(eight, 0, 8));
    }

    static InputStream joined() {                             // 3 bytes, then 5 more
        return new SequenceInputStream(new ByteArrayInputStream(new byte[3]),
                                       new ByteArrayInputStream(new byte[5]));
    }
}
```

```text id="partial-out"
file: read returned 4096
file: read returned 4096
file: read returned 1808
joined: read returned 3
joined: readNBytes returned 8
```

The 10,000-byte file arrives in chunks of 4096, 4096 and 1808 bytes, since $4096 + 4096 + 1808 = 10000$. The last chunk fills only the first 1808 places of the buffer, and the rest still holds data from the previous read, which is why the loop must use `n` and not `buffer.length`. A `SequenceInputStream` reads its streams one after another, and its `read(array)` takes data from the current stream only, so it returned 3 although 5 more bytes were ready. `readNBytes(array, off, len)` repeats the read until it has `len` bytes or the stream ends, and it returned 8. Use it, or `readAllBytes()`, when a format needs an exact number of bytes.

Reads from a regular file usually fill the buffer until the last chunk, but no specification promises it, and code that relies on it breaks as soon as the same method receives a socket.

<Quiz id="q3" />

## Decorators: stacking features {#decorators}

Suppose the catalog is stored compressed, as `catalog.csv.gz` in UTF-8, and the program wants it line by line. That takes four features: reading bytes from a file, decompressing them, decoding them into characters, and splitting the characters into lines with a buffer. A separate class for each combination of features would multiply quickly. `java.io` uses the **decorator pattern** instead.

> [!DEFINITION] Decorator
> A decorator is an object that has the same type as the object it wraps, holds a reference to it, forwards each call to it, and adds some behaviour before or after forwarding. Because a decorator has that type itself, it can be wrapped again, and code that uses the outermost object does not know how many layers lie below.

Each stream's constructor takes the layer below it, so the four features become four objects in a stack, built from the inside out:

![A stack of four boxes, read from bottom to top. FileInputStream reads compressed bytes from catalog.csv.gz. GZIPInputStream turns them into plain bytes. InputStreamReader with UTF-8 decodes the bytes into chars. BufferedReader at the top keeps a buffer of chars and offers readLine, which returns a String such as 101,Clean Code,2. Arrows between the layers point upward and are labelled with what flows: compressed bytes, plain bytes, chars.](figures/stack.svg)

*Figure 4. Reading compressed text. Each layer accepts what the layer below delivers.*

The order follows from what each layer accepts. `GZIPInputStream` needs the compressed bytes, so it sits directly on the file stream, and the reader must sit above it, because compressed data is not text. An `InputStreamReader` placed directly on the file would decode compressed bytes as characters and produce garbage. Writing mirrors the stack: a `BufferedWriter` on an `OutputStreamWriter` on a `GZIPOutputStream` on a `FileOutputStream`:

```java id="stack-key"
        try (FileOutputStream file = new FileOutputStream("catalog.csv.gz");
             GZIPOutputStream zipped = new GZIPOutputStream(file);
             Writer text = new BufferedWriter(new OutputStreamWriter(zipped, StandardCharsets.UTF_8))) {
            text.write(catalog);
        }
```

Each constructor receives the layer below it, so the innermost object is created first; the [closing section](#closing) explains why the two byte streams are declared separately. The program in the [mark and reset section](#mark-reset) builds both stacks.

`java.io` gives decorators four base classes, `FilterInputStream`, `FilterOutputStream`, `FilterReader` and `FilterWriter`. Each keeps the wrapped object in a protected field (`in` or `out`) and forwards the methods to it, so a new decorator overrides only what it changes. One exception matters for speed: `FilterOutputStream` turns `write(array, off, len)` into one `write(int)` call per byte, so an output decorator should also override the array method. This one counts how often it is asked to read and remembers the largest request:

```java id="counting-stream"
class CountingInputStream extends FilterInputStream {
    private long calls;
    private int largest;

    CountingInputStream(InputStream in) {
        super(in);                       // FilterInputStream keeps it in the field in
    }

    @Override
    public int read() throws IOException {
        calls++;
        return in.read();
    }

    @Override
    public int read(byte[] b, int off, int len) throws IOException {
        calls++;
        largest = Math.max(largest, len);
        return in.read(b, off, len);
    }

    long calls() { return calls; }
    int largest() { return largest; }
}
```

Being an `InputStream`, it fits anywhere in a stack; the [buffering section](#buffering) places it under a buffer. The pattern appears outside I/O as well. `Collections.unmodifiableList` wraps a list and forwards the reading methods, and the [functional design patterns chapter](/functional-design-patterns) builds decorators from plain functions.

<Quiz id="q4" />

## Bridges between bytes and characters {#bridges}

Two decorators cross from one family to the other. `InputStreamReader` is a `Reader` that wraps an `InputStream` and decodes bytes into characters, and `OutputStreamWriter` is a `Writer` that wraps an `OutputStream` and encodes characters into bytes. They are the only places where a charset is applied, so they are where to name it. `FileReader` and `FileWriter` are subclasses of the two bridges that open the file stream themselves. Before Java 11 they always used the default charset, which is why older code wraps a `FileInputStream` in an `InputStreamReader` just to choose the charset; since Java 11 both take a `Charset` argument.

A bridge also keeps state between reads. A character that takes several bytes may be split across two reads from the stream below, and the decoder holds the first bytes until the rest arrive. Decoding each chunk separately with `new String(chunk, charset)` breaks every character that straddles a chunk boundary.

## Buffering and system calls {#buffering}

A `FileInputStream` has no buffer. Each call to `read()` asks the operating system for one byte through a [system call](/system-calls), which enters the kernel and returns, at a cost far above copying one byte. A `BufferedInputStream` reads a large block into an array of its own and answers single-byte reads from that array, calling the stream below only when the array is empty. The program below counts calls to a file stream, once without a buffer and once with one, using the `CountingInputStream` from the [decorators section](#decorators) on a file of 1 MiB. It counts 1048577 reads without the buffer and 129 reads with it.

<details><summary>Full program and output</summary>

```java title="ReadCount.java"
import java.io.*;

class CountingInputStream extends FilterInputStream {
    private long calls;
    private int largest;

    CountingInputStream(InputStream in) {
        super(in);                       // FilterInputStream keeps it in the field in
    }

    @Override
    public int read() throws IOException {
        calls++;
        return in.read();
    }

    @Override
    public int read(byte[] b, int off, int len) throws IOException {
        calls++;
        largest = Math.max(largest, len);
        return in.read(b, off, len);
    }

    long calls() { return calls; }
    int largest() { return largest; }
}

public class ReadCount {
    public static void main(String[] args) throws IOException {
        try (FileOutputStream out = new FileOutputStream("book.bin")) {
            out.write(new byte[1_048_576]);                  // 1 MiB
        }
        try (CountingInputStream raw = new CountingInputStream(new FileInputStream("book.bin"))) {
            while (raw.read() != -1) { }
            System.out.println("unbuffered: " + raw.calls() + " reads from the file");
        }
        try (CountingInputStream counter = new CountingInputStream(new FileInputStream("book.bin"));
             InputStream buffered = new BufferedInputStream(counter)) {
            while (buffered.read() != -1) { }
            System.out.println("buffered:   " + counter.calls() + " reads of up to "
                    + counter.largest() + " bytes");
        }
    }
}
```

```text id="readcount-out"
unbuffered: 1048577 reads from the file
buffered:   129 reads of up to 8192 bytes
```

</details>

Without a buffer, each of the 1,048,576 bytes costs one read, and one more read returns -1. With the buffer, each read from the file asks for 8192 bytes, so $1048576 / 8192 = 128$ reads fetch the data and a 129th finds the end. Every counted read is one system call, about 8000 times fewer with the buffer. A byte-by-byte copy without buffers pays twice, one read and one write per byte.

The output classes work the same way. `BufferedOutputStream` and `BufferedWriter` collect small writes and pass them down when the buffer is full, on `flush()` and on `close()`. `BufferedReader` keeps a buffer of `char`s and adds `readLine()`, which returns a line without its line terminator, and `BufferedWriter` adds `newLine()`, which writes the platform's line separator. One buffer per stack is enough; a second buffer only copies the data again.

> [!DEEPER] Going deeper
> A bulk read that asks for at least as many bytes as the buffer holds does not need it, and `BufferedInputStream` passes such a request straight to the stream below when no mark is set. A loop that calls `read(array)` with an array of 8 KiB or more is therefore about as fast with or without the buffer. The buffer pays off for small reads: single bytes, `readInt` on a `DataInputStream`, or a parser that asks for a few bytes at a time.

<Quiz id="q5" />

### mark and reset {#mark-reset}

A buffer also lets a stream step back. `mark(limit)` remembers the current position, and `reset()` returns to it, provided no more than `limit` bytes have been read since the mark. Only streams that keep the data can do this, and `markSupported()` says which ones: `BufferedInputStream`, `ByteArrayInputStream`, `BufferedReader` and `StringReader` return `true`, while `FileInputStream` returns `false`, and `reset()` on such a stream throws an `IOException`.

The typical use is to look at the first bytes of a file, its magic number, before deciding how to read it. Every gzip file begins with the bytes `1f 8b`. The program below writes the catalog once as plain text and once compressed, through the writing stack described under Figure 4. Its `open` method marks the start, reads two bytes, resets, and adds a `GZIPInputStream` only for compressed input. Both files give the same first line. `PushbackInputStream` offers the same look-ahead differently, with `unread` to push bytes back.

<details><summary>Full program</summary>

```java title="Sniff.java"
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.zip.GZIPInputStream;
import java.util.zip.GZIPOutputStream;

public class Sniff {
    public static void main(String[] args) throws IOException {
        String catalog = "101,Clean Code,2\n102,Dune,1\n";
        try (Writer plain = new OutputStreamWriter(new FileOutputStream("catalog.csv"),
                                                   StandardCharsets.UTF_8)) {
            plain.write(catalog);
        }
        try (FileOutputStream file = new FileOutputStream("catalog.csv.gz");
             GZIPOutputStream zipped = new GZIPOutputStream(file);
             Writer text = new BufferedWriter(new OutputStreamWriter(zipped, StandardCharsets.UTF_8))) {
            text.write(catalog);
        }
        for (String name : new String[] {"catalog.csv", "catalog.csv.gz"}) {
            try (BufferedReader reader = open(name)) {
                System.out.println("  first line: " + reader.readLine());
            }
        }
    }

    static BufferedReader open(String name) throws IOException {
        InputStream in = new BufferedInputStream(new FileInputStream(name));
        in.mark(2);                                   // remember this position
        boolean gzip = in.read() == 0x1f && in.read() == 0x8b;
        in.reset();                                   // back to the first byte
        System.out.println(name + (gzip ? ": gzip" : ": plain"));
        if (gzip) {
            try {
                in = new GZIPInputStream(in);         // reads the header now
            } catch (IOException e) {
                in.close();
                throw e;
            }
        }
        return new BufferedReader(new InputStreamReader(in, StandardCharsets.UTF_8));
    }
}
```

```text id="sniff-out"
catalog.csv: plain
  first line: 101,Clean Code,2
catalog.csv.gz: gzip
  first line: 101,Clean Code,2
```

</details>

## Closing a stack {#closing}

A stream that is not closed keeps its **file descriptor**, the operating system's handle for the open file. Each process may hold only a limited number of them, and a program that opens files in a loop without closing them eventually fails with "Too many open files". The garbage collector may release an unreachable stream's descriptor at some point, but nothing says when. An output stream that is not closed also loses whatever is still in its buffer. Forgetting `close()` is therefore mainly a leak of operating-system resources and of data; the memory is the smaller loss.

Try-with-resources closes the stack for you, as the [exceptions chapter](/java-exception-handling#try-with-resources) explains; before Java 7 the same job took a `finally` block with a `null` check and a second `try` around `close()`. Closing a decorator closes the object it wraps, so closing the outermost layer closes the whole stack, and closing a stream twice does nothing. The remaining question is which layers to declare as resources. A layer whose constructor can fail after the layer below it has been opened must be declared separately. `GZIPInputStream` reads the gzip header in its constructor and throws a `ZipException` if the data is not gzip. When a resource is declared as a `GZIPInputStream` built around a `new FileInputStream(name)` in the same expression, the file stream is already open when that happens, and since the resource variable was never assigned, nothing closes it. The program below shows the difference with a source that reports when it is closed.

<details><summary>Full program</summary>

```java title="LeakyChain.java"
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.zip.GZIPInputStream;

public class LeakyChain {
    static InputStream source(String label) {          // plain text, not gzip
        byte[] text = "101,Clean Code,2\n".getBytes(StandardCharsets.UTF_8);
        return new FilterInputStream(new ByteArrayInputStream(text)) {
            @Override
            public void close() throws IOException {
                System.out.println(label + ": source closed");
                super.close();
            }
        };
    }

    public static void main(String[] args) {
        try (InputStream in = new GZIPInputStream(source("one resource"))) {
            System.out.println(in.read());
        } catch (IOException e) {
            System.out.println("one resource: " + e.getMessage());
        }
        try (InputStream raw = source("two resources");
             InputStream in = new GZIPInputStream(raw)) {
            System.out.println(in.read());
        } catch (IOException e) {
            System.out.println("two resources: " + e.getMessage());
        }
    }
}
```

```text id="leaky-out"
one resource: Not in GZIP format
two resources: source closed
two resources: Not in GZIP format
```

</details>

With one resource, the source is never closed. With two, try-with-resources closes the source before the `catch` clause runs. `GZIPOutputStream`, `ObjectOutputStream` and `ObjectInputStream` do read or write a header in their constructors, so they get their own declaration like `GZIPInputStream`. The constructors of `BufferedReader`, `BufferedInputStream` and the bridges do no I/O and cannot fail that way, so nesting them inside one declaration is safe.

## flush, close and durability {#flush}

`flush()` passes everything buffered in a stack down to the operating system. It does not put the data on the disk. The operating system keeps written data in its page cache and writes it to the device later, so flushed data survives a crash of the Java program but can be lost if the machine loses power first. A program that needs the data on the device, such as a database log, calls `sync()` on the stream's `FileDescriptor` (`out.getFD().sync()`) or `force(true)` on a `FileChannel`. `close()` flushes first and then releases the resource. The C library makes the same distinction between `fflush` and `fsync`, as the [C input and output chapter](/inputouput-in-c) shows.

The program below, shown in full under this section, checks the file size after each step. A line written to a `BufferedWriter` leaves the file empty until `flush()`: after `write` the file holds 0 bytes, after `flush` 13.

The second pair of checks uses a `PrintWriter` created with automatic flushing turned on: after `print` the file still holds 0 bytes, and after `println` it holds 26. A `PrintWriter` flushes automatically only in `println`, `printf` and `format`, so `print("loan 102 out\n")` stays in the buffer although it ends with a newline, and the `println` that follows sends both lines. A `PrintStream`, the class of `System.out`, also flushes on every newline it writes when automatic flushing is on.

The next check shows a trap: `println` threw nothing, and `checkError()` returned `true`. The printing and writing methods of `PrintWriter` and `PrintStream` never throw `IOException`. They record the failure in a flag that only `checkError()` reveals, so a program that writes a report with a `PrintWriter` to a full disk finishes without any sign of trouble unless it asks. Use them for the console, and check `checkError()` or use a `BufferedWriter`, which throws, where a failed write matters.

The program's last statement wraps `System.out` in a `PrintWriter` and closes it, which closes `System.out` itself, and the program's final `println` prints nothing. The same happens to `System.in` when a `Scanner` or `BufferedReader` around it is closed. Wrappers around the standard streams are therefore left open and kept out of try-with-resources.

<details><summary>Full program and output</summary>

```java title="FlushDemo.java"
import java.io.*;
import java.nio.charset.StandardCharsets;

public class FlushDemo {
    public static void main(String[] args) throws IOException {
        File log = new File("app.log");
        try (BufferedWriter writer = new BufferedWriter(new FileWriter(log, StandardCharsets.UTF_8))) {
            writer.write("loan 101 out\n");
            System.out.println("after write:   " + log.length() + " bytes in the file");
            writer.flush();
            System.out.println("after flush:   " + log.length() + " bytes in the file");
        }
        try (PrintWriter auto = new PrintWriter(new FileWriter(log, StandardCharsets.UTF_8), true)) {
            auto.print("loan 102 out\n");
            System.out.println("after print:   " + log.length() + " bytes in the file");
            auto.println("loan 103 out");
            System.out.println("after println: " + log.length() + " bytes in the file");
        }

        OutputStream full = new OutputStream() {          // a disk that is always full
            @Override
            public void write(int b) throws IOException {
                throw new IOException("disk full");
            }
        };
        PrintWriter quiet = new PrintWriter(full);
        quiet.println("loan 104 out");
        System.out.println("println threw nothing; checkError() = " + quiet.checkError());

        new PrintWriter(System.out).close();              // closes System.out too
        System.out.println("this line is never printed");
    }
}
```

```text id="flush-out"
after write:   0 bytes in the file
after flush:   13 bytes in the file
after print:   0 bytes in the file
after println: 26 bytes in the file
println threw nothing; checkError() = true
```

</details>

<Quiz id="q6" />

## Data streams {#data-streams}

Text is easy to inspect but slow to parse and loose about types. `DataOutputStream` writes Java primitives in a fixed binary format, and `DataInputStream` reads them back: an `int` is 4 bytes, a `long` 8, a `double` 8 and a `boolean` 1, always most significant byte first (big-endian), on every platform. The file stores no names or types, so the reader must call the matching methods in the same order. Reading past the end throws `EOFException`, which is how a data stream reports the end.

`writeUTF` stores a string as a 2-byte length followed by the characters in **modified UTF-8**, which differs from standard UTF-8 in two ways. The character U+0000 takes two bytes, `c0 80`, so that the encoded text never contains a zero byte, and a character above U+FFFF is written as its two surrogates of three bytes each, six bytes where UTF-8 uses four. The length field also limits a string to 65,535 encoded bytes. Other languages' UTF-8 decoders do not expect this format, so `writeUTF` suits files that only Java reads.

The program writes one loan record, a catalog number, a flag and a title, and reads it back:

<details><summary>Full program</summary>

```java title="DataDemo.java"
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.HexFormat;

public class DataDemo {
    public static void main(String[] args) throws IOException {
        try (DataOutputStream out = new DataOutputStream(
                new BufferedOutputStream(new FileOutputStream("loan.bin")))) {
            out.writeInt(101);                    // catalog number: 4 bytes
            out.writeBoolean(true);               // on loan: 1 byte
            out.writeUTF("Clean Code");           // length in 2 bytes, then the text
            System.out.println("bytes written: " + out.size());
        }
        try (FileInputStream raw = new FileInputStream("loan.bin")) {
            System.out.println("first 7 bytes: " + hex(raw.readNBytes(7)));
        }
        try (DataInputStream in = new DataInputStream(
                new BufferedInputStream(new FileInputStream("loan.bin")))) {
            System.out.println(in.readInt() + " " + in.readBoolean() + " " + in.readUTF());
            in.readInt();                         // nothing is left
        } catch (EOFException e) {
            System.out.println("EOFException: no more data");
        }
        System.out.println("writeUTF(\"\\0\"):  " + hex(writeUtf("\0"))
                + "   UTF-8: " + hex("\0".getBytes(StandardCharsets.UTF_8)));
        System.out.println("writeUTF(emoji): " + writeUtf("😀").length + " bytes"
                + "   UTF-8: " + "😀".getBytes(StandardCharsets.UTF_8).length + " bytes");
    }

    static byte[] writeUtf(String s) throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        new DataOutputStream(bytes).writeUTF(s);
        return bytes.toByteArray();
    }

    static String hex(byte[] bytes) {
        return HexFormat.ofDelimiter(" ").formatHex(bytes);
    }
}
```

```text id="data-out"
bytes written: 17
first 7 bytes: 00 00 00 65 01 00 0a
101 true Clean Code
EOFException: no more data
writeUTF("\0"):  00 02 c0 80   UTF-8: 00
writeUTF(emoji): 8 bytes   UTF-8: 4 bytes
```

</details>

The record takes $4 + 1 + 2 + 10 = 17$ bytes. Its first bytes are 101 as the big-endian `int` `00 00 00 65`, then `01` for `true`, then the length 10 as `00 0a`. A C program that writes a `struct` with `fwrite` depends on the compiler's padding and the machine's byte order, as the [C chapter on files](/files-as-databases-writing-and-reading-files) explains; a data stream fixes both.

## Serialization {#serialization}

Data streams write primitives one field at a time. `ObjectOutputStream` writes a whole object, with every object it refers to, in one call to `writeObject`, and `ObjectInputStream.readObject` rebuilds the copy. A class takes part by implementing `java.io.Serializable`, a **marker interface** with no methods: it only gives permission. Writing an object whose class does not implement it throws `NotSerializableException`.

The stream records each class's name and version number and each object's field values. An object reached twice is written once, and later references point back to it, so shared objects and cycles come back with the same shape. Reading does not run the constructor of a serializable class; it creates the object and sets the fields directly. Only the no-argument constructor of the nearest superclass that is not serializable, often `Object`, runs. Two kinds of field are skipped. `static` fields belong to the class and are never written, and fields marked `transient` are left out on purpose, for secrets, caches and values that cannot be serialized. After reading, a transient field holds its default value, `null`, 0 or `false`, because neither its initializer nor any constructor of the class runs.

A class can take over part of the work with two private methods whose exact signatures the serialization code looks for by reflection. The `@Serial` annotation, added in Java 14, marks them for readers and tools. A plain `javac` run does not check it, so a misspelt method name compiles and is silently ignored; the compiler's serial warnings (`-Xlint:serial`) catch some wrong signatures. In the `Member` class below, `writeObject` and `readObject` first call the default mechanism for the ordinary fields. Then they store the member's photo path as text, because `java.nio.file.Path` is not serializable, and `readObject` checks the invariant that a constructor would otherwise check.

```java id="serial-key"
class Member implements Serializable {
    @Serial
    private static final long serialVersionUID = 1L;
    private final String name;
    private final int fine;                     // whole rupees
    private transient String sessionToken;      // never written
    private transient Path photo;               // Path is not Serializable

    @Serial
    private void writeObject(ObjectOutputStream out) throws IOException {
        out.defaultWriteObject();               // name and fine
        out.writeUTF(photo.toString());
    }

    @Serial
    private void readObject(ObjectInputStream in) throws IOException, ClassNotFoundException {
        in.defaultReadObject();
        if (fine < 0) {
            throw new InvalidObjectException("negative fine " + fine);
        }
        photo = Path.of(in.readUTF());
    }
```

The program writes a waiting list that holds the same member twice, and then an object of a second class, `Intruder`, and reads both back:

```text id="serial-out"
Asha owes 20, photo photos/asha.jpg, token null
same object twice: true
a new object: true
Intruder rejected: filter status: REJECTED
```

<details><summary>Full program</summary>

```java title="SerialDemo.java"
import java.io.*;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;

class Member implements Serializable {
    @Serial
    private static final long serialVersionUID = 1L;
    private final String name;
    private final int fine;                     // whole rupees
    private transient String sessionToken;      // never written
    private transient Path photo;               // Path is not Serializable

    Member(String name, int fine, String sessionToken, Path photo) {
        this.name = name;
        this.fine = fine;
        this.sessionToken = sessionToken;
        this.photo = photo;
    }

    @Serial
    private void writeObject(ObjectOutputStream out) throws IOException {
        out.defaultWriteObject();               // name and fine
        out.writeUTF(photo.toString());
    }

    @Serial
    private void readObject(ObjectInputStream in) throws IOException, ClassNotFoundException {
        in.defaultReadObject();
        if (fine < 0) {
            throw new InvalidObjectException("negative fine " + fine);
        }
        photo = Path.of(in.readUTF());
    }

    @Override
    public String toString() {
        return name + " owes " + fine + ", photo " + photo + ", token " + sessionToken;
    }
}

class Intruder implements Serializable {
}

public class SerialDemo {
    public static void main(String[] args) throws IOException, ClassNotFoundException {
        Member asha = new Member("Asha", 20, "s3cret", Path.of("photos", "asha.jpg"));
        List<Member> queue = new ArrayList<>(List.of(asha, asha));
        try (FileOutputStream file = new FileOutputStream("queue.ser");
             ObjectOutputStream out = new ObjectOutputStream(file)) {
            out.writeObject(queue);
            out.writeObject(new Intruder());
        }
        ObjectInputFilter allowed =
                ObjectInputFilter.Config.createFilter("java.util.ArrayList;java.lang.Object;Member;!*");
        try (FileInputStream file = new FileInputStream("queue.ser");
             ObjectInputStream in = new ObjectInputStream(file)) {
            in.setObjectInputFilter(allowed);
            List<?> copy = (List<?>) in.readObject();
            System.out.println(copy.get(0));
            System.out.println("same object twice: " + (copy.get(0) == copy.get(1)));
            System.out.println("a new object: " + (copy.get(0) != asha));
            in.readObject();
        } catch (InvalidClassException e) {
            System.out.println("Intruder rejected: " + e.getMessage());
        }
    }
}
```

</details>

The copy has the name, the fine and the photo, and the transient token is `null`. Both list entries are one object, as in the original, and that object is new. The last line comes from a filter, explained [below](#untrusted).

### serialVersionUID {#uid}

Every serializable class has a version number, `serialVersionUID`. A class that does not declare one gets a number computed from its name, fields, methods and interfaces, so almost any edit, even adding a public method, changes it, and two compilers can produce different numbers for the same source. When reading, the number in the stream must equal the number of the class on the reader's classpath, or `readObject` throws `InvalidClassException`. Declaring the field, as `Member` does with the value `1L`, makes the version a decision of the programmer. A compatible change, such as adding a field, keeps the number, and old data then reads with the new field at its default value; an incompatible change gets a new number.

The run below uses a smaller `Member` with only a `name` field and `serialVersionUID = 1L` (version 1), and a program `Store` that saves one member or loads it back. Version 2 changes the number to `2L` and adds an `int fine` field, and it cannot read the saved object. Version 3 adds the same field but keeps `1L`, and it reads the old object with a fine of 0.

<details><summary>Compiling and running the three versions</summary>

```console id="uid-out"
$ javac -d out1 v1/Member.java Store.java
$ java -cp out1 Store save
saved Asha
$ javac -d out2 v2/Member.java Store.java
$ java -cp out2 Store load
Member; local class incompatible: stream classdesc serialVersionUID = 1, local class serialVersionUID = 2
$ javac -d out3 v3/Member.java Store.java
$ java -cp out3 Store load
loaded Asha owes 0
```

</details>

### Deserializing untrusted data {#untrusted}

`readObject` creates objects of whatever classes the stream names, provided they are serializable and on the classpath, and it runs their `readObject` methods before the caller sees the result. An attacker who controls the bytes can therefore choose which code runs. Libraries contain serializable classes whose `readObject` methods, combined in the right order (a "gadget chain"), end up executing arbitrary commands. Attacks of this kind on Java servers that accepted serialized objects from the network were widespread from 2015 onward.

The defence added in Java 9 (JEP 290) is `ObjectInputFilter`. A filter sees each class before an object of it is created and can allow or reject it; the pattern in the program allows `ArrayList`, `Object` (for the array inside the list) and `Member`, and `!*` rejects everything else, which is why `Intruder` failed with `InvalidClassException`. A filter for the whole JVM can be set with the system property `jdk.serialFilter`, and Java 17 (JEP 415) added filter factories that choose a filter per stream. An allow-list is the reliable kind of filter, since a deny-list always misses some class.

The better advice is to avoid Java serialization for data that crosses a trust boundary or must outlive the program's classes. Formats such as JSON, CSV or Protocol Buffers are read by code that creates only the objects it means to, validates every field and works in other languages too. Records, available since Java 16, are serialized differently: reading one goes through its canonical constructor, so its validation runs, as [the records chapter](/java-records) shows.

<Quiz id="q7" />

## Console input and output {#console}

`System.in` is an `InputStream` connected to the program's standard input, and `System.out` and `System.err` are `PrintStream`s. To read text, wrap `System.in` in a `Scanner` or in a `BufferedReader` on an `InputStreamReader`. A `Scanner`, introduced in the [control flow chapter](/java-control-flow-and-methods#scanner), splits input into tokens and converts them, which suits small interactive programs. A `BufferedReader` only returns lines, but it is much faster on large input, and it reports read errors as `IOException`; a `Scanner` swallows them, and only its `ioException()` method reveals the last one. Programs that read large input files from standard input, as programming contests do, use `BufferedReader` for that reason.

The program below reads titles until a line `exit` or the end of the input. Given the lines `Dune`, `Clean Code`, `exit` and one more line, it prints the first two titles and stops, leaving the last line unread.

<details><summary>Full program and output</summary>

```java title="ConsoleLines.java"
import java.io.BufferedReader;
import java.io.Console;
import java.io.IOException;
import java.io.InputStreamReader;

public class ConsoleLines {
    public static void main(String[] args) throws IOException {
        // Not closed on purpose: closing it would close System.in for the whole program.
        BufferedReader in = new BufferedReader(new InputStreamReader(System.in));
        int count = 0;
        String line;
        while ((line = in.readLine()) != null && !line.equals("exit")) {
            count++;
            System.out.println("title " + count + ": " + line.strip());
        }
        System.out.println(count + " titles read");

        Console console = System.console();
        System.out.println("console: " + (console == null ? "none" : "present"));
    }
}
```

```text id="console-out"
title 1: Dune
title 2: Clean Code
2 titles read
console: none
```

</details>

`System.console()` gives a `Console` for interactive use, with `readLine` and `readPassword`, which does not echo what the user types. When the input comes from a pipe or a file, as in the run above, there is no terminal, and `System.console()` returned `null`. Code that uses the console therefore checks for `null` and falls back to `System.in`.

## From java.io to java.nio.file {#files-bridge}

Java 7 added the package `java.nio.file`, whose class `Files` opens the same classic streams from a `Path` in one call. `Files.newBufferedReader(path)` and `Files.newBufferedWriter(path)` return a buffered reader or writer that uses UTF-8 when no charset is given, independent of the default charset, and `Files.newInputStream` and `Files.newOutputStream` return byte streams. For small files, `Files.readAllLines`, `Files.readString` and `Files.writeString` (the last two since Java 11) do the whole job, and `Files.lines` returns a stream of lines that must be closed, as the [streams chapter](/do-you-know-java-streams) explains. The program below saves the catalog as CSV and reads it back this way.

<details><summary>Full program</summary>

```java title="CatalogCsv.java"
import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;

public class CatalogCsv {
    public static void main(String[] args) throws IOException {
        Path file = Path.of("catalog.csv");
        try (BufferedWriter out = Files.newBufferedWriter(file)) {      // UTF-8; truncates the file
            out.write("101,Clean Code,2");
            out.newLine();
            out.write("102,Dune,1");
            out.newLine();
        }
        try (BufferedReader in = Files.newBufferedReader(file)) {       // UTF-8
            String line;
            while ((line = in.readLine()) != null) {
                String[] fields = line.split(",");
                System.out.println("book " + fields[0] + ", " + fields[2] + " copies: " + fields[1]);
            }
        }
        List<String> lines = Files.readAllLines(file);
        System.out.println(lines.size() + " lines, " + Files.size(file) + " bytes");
    }
}
```

```text id="csv-out"
book 101, 2 copies: Clean Code
book 102, 1 copies: Dune
2 lines, 28 bytes
```

</details>

## Exercise: a compressed log that survives a crash {#log-exercise}

A server writes its event log as gzip-compressed UTF-8 text, one event per line, and an event must not be lost if the server process crashes right after logging it. Give the stack of classes from the file up, say which layers must be declared as separate resources in the try-with-resources statement, and say what the program calls after each event. One fact you need: `GZIPOutputStream.flush()` pushes out the compressed bytes only when the stream was created with `syncFlush` set to `true`, through the constructor `GZIPOutputStream(out, true)`.

> [!SOLUTION] Show solution
>
> 1. The file layer is a `FileOutputStream` opened in append mode, declared as its own resource.
> 2. Above it comes a `GZIPOutputStream`, declared separately as well. Compression must sit below the encoding, because it works on bytes.
> 3. An `OutputStreamWriter` with `StandardCharsets.UTF_8` turns characters into bytes, and a `BufferedWriter` on top collects small writes. These two can be created in one declaration, since their constructors do no I/O.
> 4. After each event the program calls `newLine()` and then `flush()`. A plain `flush()` on a `GZIPOutputStream` keeps data that the compressor has not yet emitted, so the stream must be created with `syncFlush` set to `true` (the constructor `GZIPOutputStream(out, true)`), which makes `flush()` push the compressed bytes out.
> 5. The flushed bytes then reach the operating system and survive a crash of the process. Surviving a power failure as well would need `getFD().sync()` on the file stream after each flush.

The [NIO chapter](/java-nio-building-scalable-and-high-performance-applications) continues with the other half of `java.nio`: paths and file attributes, buffers with their position and limit, channels, and memory-mapped files.
