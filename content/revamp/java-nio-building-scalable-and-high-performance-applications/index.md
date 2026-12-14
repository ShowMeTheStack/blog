---
title: "NIO: Paths, Files, Buffers, Channels and Memory-Mapped Files"
slug: "java-nio-building-scalable-and-high-performance-applications"
date: "2024-11-22T11:37:43.011Z"
updated: "2026-12-14"
description: "The java.nio packages give Java file paths as values, buffers with a position and a limit, channels that move whole buffers, hand-driven charset decoders and files mapped into memory. This chapter teaches each one with small verified programs and the mistakes interviewers ask about."
tags: [java, nio, nio2, path, files, bytebuffer, filechannel, zero-copy, memory-mapped-files, file-locking, charsets, asynchronousfilechannel]
series: "Java"
series_order: 27
teaches: [nio-vs-nio2, path-and-files, bytebuffer-position-limit-capacity, flip-clear-compact-rewind, direct-vs-heap-buffers, filechannel, transferto-zero-copy, scatter-gather, file-locking-semantics, charset-encoder-decoder, buffer-views, asynchronousfilechannel]
mentions: [byte-vs-character-streams, default-charset-utf8-jep400, char-is-utf16-code-unit, big-vs-little-endian, mmap, copy-on-write, countdownlatch, callable-and-future, anonymous-classes, garbage-collection-intro, flush-semantics, virtual-threads]
prerequisites: [byte-vs-character-streams, try-with-resources, default-charset-utf8-jep400, lambda-expressions]
merged_from: [java-nio-building-scalable-and-high-performance-applications]
---

The [classic I/O chapter](/traditional-java-io) moved bytes through streams. A stream hands over the bytes in order; apart from a small mark-and-reset window, you cannot step back or jump to a position. This chapter covers the other half of Java's I/O library, the packages under `java.nio`. They give you file paths as values, a buffer that remembers how far reading and writing have got, channels that move a whole buffer at a time, character decoders you can feed in pieces, and files mapped straight into memory.

Selectors and non-blocking sockets, the parts of NIO built for network servers, have their own chapter, [Non-blocking servers with NIO selectors](/java-nio-selectors). Everything here is about files and memory.

**Prerequisites:** [Classic Java I/O](/traditional-java-io) for byte and character streams and UTF-8, [exceptions](/java-exception-handling#try-with-resources) for try-with-resources, and [lambda expressions](/introduction-to-functional-programming-in-java) for one `forEach`.

## NIO in Java 1.4 and NIO.2 in Java 7 {#nio-and-nio2}

The name NIO, for "New I/O", covers two separate additions to the JDK. Java 1.4, released in 2002, added buffers, channels and charsets. Java 7, released in 2011, added a new file API and asynchronous channels; that second step is usually called NIO.2.

| Package | Since | Main types |
|---|---|---|
| `java.nio` | 1.4 | `ByteBuffer`, `CharBuffer`, `IntBuffer` and the other buffers |
| `java.nio.channels` | 1.4 | `FileChannel`, `SocketChannel`, `Selector` |
| `java.nio.charset` | 1.4 | `Charset`, `CharsetEncoder`, `CharsetDecoder` |
| `java.nio.file` | 7 | `Path`, `Files`, `FileSystem`, file attributes |
| `java.nio.channels` | 7 | `AsynchronousFileChannel`, `AsynchronousSocketChannel` |

Three words describe how an I/O call waits.

- A **blocking** call returns when it has done some work. A blocking `read` waits until at least one byte has arrived or the end of the file is reached.
- A **non-blocking** call does what it can at once and returns, possibly having done nothing. Only selectable channels, which are sockets and pipes, have a non-blocking mode.
- An **asynchronous** call starts the work and returns immediately, and the result arrives later through a `Future` or a callback.

A `FileChannel` is always blocking. NIO does not make file I/O faster by some trick of its own: `FileInputStream` and `FileChannel` end in the same system calls. The gains come from moving many bytes per call, from avoiding copies, and from operations that streams cannot express, such as reading at a given position, locking a region or mapping a file.

## Paths and the Files class {#path-and-files}

A `Path` names a file as a sequence of names, such as `library`, `data` and `catalog.csv`. It is absolute when it starts at a root such as `/`, and relative otherwise, in which case it is resolved against the current directory. Creating a `Path` never touches the disk; the static methods of `Files`, and a few `Path` methods such as `toRealPath`, do. `Path.of` arrived in Java 11. `Paths.get` from Java 7 does the same thing and is common in older code.

`java.io.File` also handles relative and absolute paths, and `file.toPath()` and `path.toFile()` convert between the two. What the newer API adds is error reporting and reach. `File.delete()` returns `false` and gives no reason, while `Files.delete` throws `NoSuchFileException` or `DirectoryNotEmptyException`. A `Path` also belongs to a `FileSystem`, so the same code can read inside a zip file opened with `FileSystems.newFileSystem`.

The program below builds a few paths and then writes and reads a small catalog of books.

```java id="files-tour"
        Path base = Path.of("library");
        Path catalog = base.resolve("data/catalog.csv");
        System.out.println(catalog + " absolute? " + catalog.isAbsolute());
        System.out.println("name " + catalog.getFileName() + ", parent " + catalog.getParent());
        System.out.println(Path.of("library/data/../logs/./app.log").normalize());
        System.out.println(catalog.relativize(base.resolve("logs/app.log")));

        Files.createDirectories(catalog.getParent());
        Files.writeString(catalog, "101,Dune\n102,Emma\n");
        Files.writeString(catalog, "103,Ulysses\n", StandardOpenOption.APPEND);
        List<String> lines = Files.readAllLines(catalog);
        System.out.println(lines.size() + " lines, " + Files.size(catalog) + " bytes");

        Path note = base.resolve("note.txt");
        Files.writeString(note, "Hello, world");
        Files.writeString(note, "Bye", StandardOpenOption.WRITE);
        System.out.println("note: " + Files.readString(note));
```

The path methods are pure string surgery. `resolve` appends a relative path, giving `library/data/catalog.csv`. `normalize` removes `.` names and folds `data/..` away, giving `library/logs/app.log`. `relativize` answers "how do I get from here to there" and prints `../../logs/app.log`: it treats both paths as plain name sequences and does not know that `catalog.csv` is a file, so it climbs two names before descending.

`Files.writeString` and `Files.readString` arrived in Java 11. They always use UTF-8 unless you pass a charset, and `readString` throws `MalformedInputException` on bytes that are not valid UTF-8. The write and the append leave 3 lines and 30 bytes in the catalog.

The last three lines hold the classic trap of this API. With no options, the write methods behave as if `CREATE`, `TRUNCATE_EXISTING` and `WRITE` were given. Passing any option replaces that whole default set. The second write passes only `WRITE`, so the file is opened without truncation, the three bytes `Bye` overwrite the start, and the program prints `note: Byelo, world`. Ask for exactly the options you mean.

`Files.walk(dir)` visits a directory tree depth first and returns a lazy `Stream<Path>` (more such [stream sources](/streams-everywhere#files) come later); `Files.list` lists one directory and `Files.lines` reads lines lazily. Each of these streams keeps a directory or file handle open until the stream is closed, so put it in try-with-resources. Without that, a long-running program slowly runs out of file descriptors. `Files.readAllLines` and `readString` read everything at once and close the file themselves. Other `Files` methods cover the remaining everyday work: `exists`, `size`, `isDirectory` and `getLastModifiedTime` for single attributes, `readAttributes` with `BasicFileAttributes.class` for all the basic attributes in one call, and `copy`, `move` and `delete` with options such as `REPLACE_EXISTING` and `ATOMIC_MOVE`. Without `REPLACE_EXISTING`, copying onto an existing file throws `FileAlreadyExistsException`.

<details><summary>Full program and output</summary>

```java title="FilesTour.java"
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardOpenOption;
import java.nio.file.attribute.BasicFileAttributes;
import java.util.List;
import java.util.stream.Stream;

public class FilesTour {
    public static void main(String[] args) throws IOException {
        Path base = Path.of("library");
        Path catalog = base.resolve("data/catalog.csv");
        System.out.println(catalog + " absolute? " + catalog.isAbsolute());
        System.out.println("name " + catalog.getFileName() + ", parent " + catalog.getParent());
        System.out.println(Path.of("library/data/../logs/./app.log").normalize());
        System.out.println(catalog.relativize(base.resolve("logs/app.log")));

        Files.createDirectories(catalog.getParent());
        Files.writeString(catalog, "101,Dune\n102,Emma\n");
        Files.writeString(catalog, "103,Ulysses\n", StandardOpenOption.APPEND);
        List<String> lines = Files.readAllLines(catalog);
        System.out.println(lines.size() + " lines, " + Files.size(catalog) + " bytes");

        Path note = base.resolve("note.txt");
        Files.writeString(note, "Hello, world");
        Files.writeString(note, "Bye", StandardOpenOption.WRITE);
        System.out.println("note: " + Files.readString(note));

        try (Stream<Path> paths = Files.walk(base)) {
            paths.sorted().forEach(p -> System.out.println("  " + p));
        }
        BasicFileAttributes attrs = Files.readAttributes(catalog, BasicFileAttributes.class);
        System.out.println("regular file? " + attrs.isRegularFile() + ", size " + attrs.size());
    }
}
```

```text output-of="FilesTour"
library/data/catalog.csv absolute? false
name catalog.csv, parent library/data
library/logs/app.log
../../logs/app.log
3 lines, 30 bytes
note: Byelo, world
  library
  library/data
  library/data/catalog.csv
  library/note.txt
regular file? true, size 30
```

</details>

The walk is sorted before printing because the order of directory entries depends on the file system.

<Quiz id="q1" />

## A ByteBuffer: capacity, limit and position {#buffer-state}

Channels never take a `byte[]`. They take a buffer, and the buffer records how far the last operation got, so that a partial read can be continued by the next read into the same buffer.

A buffer is a fixed-size block of one primitive type (`ByteBuffer` holds bytes, `CharBuffer` chars, `IntBuffer` ints, and so on) plus three indexes.

- The **capacity** is the number of elements. It is fixed when the buffer is created.
- The **limit** is the first index that must not be read or written.
- The **position** is the index of the next element to read or write.

They always satisfy $0 \le \text{position} \le \text{limit} \le \text{capacity}$, and `remaining()` is $\text{limit} - \text{position}$. The optional mark is covered in the next section.

Relative `put(b)` and `get()` use the element at the position and then advance the position. Absolute `put(i, b)` and `get(i)` use index `i` and leave the position alone. A relative `put` at the limit throws `BufferOverflowException`, a relative `get` at the limit throws `BufferUnderflowException`, and an absolute index outside the limit throws `IndexOutOfBoundsException`.

Take a buffer of capacity 8. `ByteBuffer.allocate(8)` starts with position 0 and limit 8: the buffer is ready to be filled. Putting the five bytes `ABCDE` moves the position to 5. To read them back, the limit must come down to 5 and the position must go back to 0. That is exactly what `flip()` does: it sets the limit to the current position and the position to 0. Now `remaining()` is 5, and two `get()` calls return `A` and `B` and leave the position at 2.

![Five rows show a buffer of 8 cells. Row one, after putting ABCDE: cells 0 to 4 hold A to E, position 5, limit 8. Row two, after flip: position 0, limit 5. Row three, after getting two bytes: A and B are greyed as read, position 2, limit 5. Row four, after compact: C, D, E have been copied to cells 0 to 2 and the old D and E stay behind them in grey, position 3, limit 8. Row five, after putting F and G and flipping: cells 0 to 4 hold C to G, position 0, limit 5.](figures/buffer-states.svg)

*Figure 1. One 8-byte buffer through put, flip, get, compact and a second fill. The triangle under a row marks the position and the red bar marks the limit.*

## flip, compact, clear and rewind {#buffer-operations}

Four methods move the indexes between filling and draining. None of them erases data, and each one discards the mark.

- `flip()`: position 0, limit becomes the old position. Use it when you have filled the buffer and want to drain it.
- `clear()`: position 0, limit becomes the capacity. Use it when you have drained everything and want to fill again.
- `compact()`: position becomes the old `remaining()`, limit becomes the capacity. Use it when you drained part of the buffer and must keep the rest.
- `rewind()`: position 0, limit unchanged. Use it when you want to read the same data again.

`compact()` is the only one that moves data. It copies the unread elements, those between position and limit, to the front of the buffer and sets the position just after them, so the next fill appends behind the bytes that were kept. `mark()` saves the current position, and `reset()` moves the position back to it; `reset()` throws `InvalidMarkException` if no mark is set.

The program `BufferStates` drives the buffer of Figure 1 and prints its indexes after every call.

```text output-of="BufferStates"
allocate(8)  position=0 limit=8 capacity=8
put ABCDE    position=5 limit=8 capacity=8
flip()       position=0 limit=5 capacity=8
get AB
after get    position=2 limit=5 capacity=8
compact()    position=3 limit=8 capacity=8
put FG       position=5 limit=8 capacity=8
flip()       position=0 limit=5 capacity=8
get CDEFG
rewind()     position=0 limit=5 capacity=8
clear()      position=0 limit=8 capacity=8
```

<details><summary>Full program</summary>

```java title="BufferStates.java"
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;

public class BufferStates {
    static void show(String step, ByteBuffer buf) {
        System.out.printf("%-12s position=%d limit=%d capacity=%d%n",
                step, buf.position(), buf.limit(), buf.capacity());
    }

    public static void main(String[] args) {
        ByteBuffer buf = ByteBuffer.allocate(8);
        show("allocate(8)", buf);
        buf.put("ABCDE".getBytes(StandardCharsets.US_ASCII));
        show("put ABCDE", buf);
        buf.flip();
        show("flip()", buf);
        System.out.println("get " + (char) buf.get() + (char) buf.get());
        show("after get", buf);
        buf.compact();
        show("compact()", buf);
        buf.put((byte) 'F').put((byte) 'G');
        show("put FG", buf);
        buf.flip();
        show("flip()", buf);
        StringBuilder text = new StringBuilder();
        while (buf.hasRemaining()) {
            text.append((char) buf.get());
        }
        System.out.println("get " + text);
        buf.rewind();
        show("rewind()", buf);
        buf.clear();
        show("clear()", buf);
    }
}
```

</details>

After the two reads, three bytes are unread. `compact()` copies `CDE` to indexes 0 to 2, sets the position to 3 and the limit back to 8. The puts of `F` and `G` land behind them, and the second flip makes all five bytes readable. Had the program called `clear()` where it calls `compact()`, the position would have gone to 0, `F` and `G` would have landed in cells 0 and 1, and after the flip the reader would have seen only `FG`: the unread `C`, `D` and `E` would be silently lost. `rewind()` after the drain sets the position to 0 and keeps the limit at 5, so the same five bytes can be read again; `flip()` at that point would have set the limit to 5 as well, but only by accident, because the position happened to be at the end. `clear()` finally makes the whole capacity writable again.

Two more mistakes are common. Forgetting `flip()` before handing a freshly filled buffer to a channel writes the bytes between the position and the limit, which is the unused tail of the buffer. Calling `flip()` twice sets the limit to the position left by the first flip, which is 0, so the buffer looks empty.

**Problem.** A `ByteBuffer` has capacity 10. A program puts 6 bytes, calls `flip()`, reads 4 bytes, calls `compact()`, puts 3 more bytes and calls `flip()`. What are the position, the limit and `remaining()` now?

> [!SOLUTION] Show solution
>
> 1. After 6 puts the position is 6 and the limit is 10. `flip()` sets the limit to 6 and the position to 0.
> 2. Reading 4 bytes moves the position to 4, so $6 - 4 = 2$ bytes are unread.
> 3. `compact()` copies those 2 bytes to the front, sets the position to 2 and the limit to 10.
> 4. Putting 3 bytes moves the position to $2 + 3 = 5$.
> 5. `flip()` sets the limit to 5 and the position to 0, so `remaining()` is $5 - 0 = 5$: the 2 kept bytes followed by the 3 new ones.

<Quiz id="q2" />

## Views, duplicates and byte order {#views}

A `ByteBuffer` also reads and writes the other primitive types: `putInt` writes four bytes, `getLong` reads eight, `putDouble` writes eight. The order of those bytes is the buffer's **byte order**, and it is `BIG_ENDIAN`, most significant byte first, on every platform until you change it. That keeps files and network messages portable. `order(ByteOrder.LITTLE_ENDIAN)` changes it, and `ByteOrder.nativeOrder()` reports the CPU's own order. In the program `ViewsAndOrder`, `putInt(0x1020304)`, a hexadecimal int whose leading zero is left out, stores the bytes `01 02 03 04` in big-endian order and `04 03 02 01` in little-endian order. The [instruction set chapter](/demystifying-instruction-set-architecture) explains where the two orders come from.

A **view buffer** reads the same bytes as another type. `asIntBuffer()`, `asCharBuffer()`, `asLongBuffer()` and their siblings return a buffer that starts at the byte buffer's current position and covers its remaining bytes, so its capacity is the remaining count divided by the element size. The contents are shared in both directions, while the view keeps its own position and limit and takes the byte order the byte buffer has when the view is created.

`ViewsAndOrder` puts an int in little-endian order, switches back to big-endian, calls `clear()` and makes an int view of the 8 bytes. The view has capacity 2, because $8 / 4 = 2$. `ints.put(1, 258)` writes the second int, which occupies bytes 4 to 7. Since 258 is 0x102, that is 1 × 256 + 2, it is stored big-endian as `00 00 01 02`. Reading `ints.get(0)` then interprets the little-endian bytes `04 03 02 01` as a big-endian int and returns 67305985, which is `0x4030201`. Mixing byte orders like this is the usual bug in hand-written binary file formats.

The `clear()` before `asIntBuffer()` matters. Right after the `putInt` the position is 4, and a view made then would cover only bytes 4 to 7.

Three more methods make a second buffer over the same contents with independent indexes. `duplicate()` covers the whole buffer, `slice()` covers the region from position to limit and numbers it from 0, and `asReadOnlyBuffer()` is a duplicate whose `put` methods throw `ReadOnlyBufferException`. None of them copies a byte, so a change through one is visible through the others. To copy, use `put(ByteBuffer)` or `get(byte[])`.

<details><summary>Full program and output</summary>

```java title="ViewsAndOrder.java"
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.IntBuffer;

public class ViewsAndOrder {
    static String hex(ByteBuffer buf, int count) {
        StringBuilder out = new StringBuilder();
        for (int i = 0; i < count; i++) {
            out.append(String.format("%02x ", buf.get(i)));
        }
        return out.toString().trim();
    }

    public static void main(String[] args) {
        ByteBuffer bytes = ByteBuffer.allocate(8);
        System.out.println("default order: " + bytes.order());
        bytes.putInt(0x1020304);
        System.out.println("big-endian:    " + hex(bytes, 4));
        bytes.clear();
        bytes.order(ByteOrder.LITTLE_ENDIAN).putInt(0x1020304);
        System.out.println("little-endian: " + hex(bytes, 4));

        bytes.order(ByteOrder.BIG_ENDIAN).clear();
        IntBuffer ints = bytes.asIntBuffer();
        ints.put(1, 258);
        System.out.println("view capacity " + ints.capacity() + ", bytes " + hex(bytes, 8));
        System.out.println("ints.get(0) = " + ints.get(0));

        ByteBuffer copy = bytes.duplicate();
        copy.position(6);
        System.out.println("duplicate position " + copy.position() + ", original " + bytes.position());

        ByteBuffer heap = ByteBuffer.allocate(16);
        ByteBuffer direct = ByteBuffer.allocateDirect(16);
        System.out.println("heap:   isDirect " + heap.isDirect() + ", hasArray " + heap.hasArray());
        System.out.println("direct: isDirect " + direct.isDirect() + ", hasArray " + direct.hasArray());
    }
}
```

```text output-of="ViewsAndOrder"
default order: BIG_ENDIAN
big-endian:    01 02 03 04
little-endian: 04 03 02 01
view capacity 2, bytes 04 03 02 01 00 00 01 02
ints.get(0) = 67305985
duplicate position 6, original 0
heap:   isDirect false, hasArray true
direct: isDirect true, hasArray false
```

</details>

<Quiz id="q3" />

## Heap buffers and direct buffers {#heap-and-direct}

`ByteBuffer.allocate(n)` makes a **heap buffer**, backed by an ordinary `byte[]` on the Java heap; `hasArray()` is true and `array()` returns that array. `ByteBuffer.allocateDirect(n)` makes a **direct buffer**, whose bytes live in native memory outside the heap; `isDirect()` is true and `hasArray()` is false. The last two lines of `ViewsAndOrder` print exactly that.

Direct buffers exist because of the garbage collector. The operating system reads into and writes from memory at a fixed address, but the collector may move a Java array to another address at any time. So when a heap buffer is passed to a channel, the JDK copies its bytes through a temporary direct buffer of its own, and only that one is handed to the system call. A direct buffer goes to the system call as it is, which saves one copy on every transfer.

The saving has a price.

- Allocating a direct buffer is slower than allocating an array, because it allocates native memory and fills it with zeros.
- Direct memory does not count against the heap size set with `-Xmx`. It has its own limit, `-XX:MaxDirectMemorySize`, which defaults to about the maximum heap size. Going over it throws an [`OutOfMemoryError`](/inside-the-jvm-memory-class-loading-and-gc#errors) whose message mentions direct buffer memory.
- There is no method to free a direct buffer. When the buffer object becomes unreachable and the collector notices, a [`Cleaner`](/inside-the-jvm-memory-class-loading-and-gc#cleaner) registered at allocation releases the native memory. A program that allocates many short-lived direct buffers can therefore run short of direct memory while the heap is almost empty, because the small buffer objects put little pressure on the heap; the JDK then forces a full collection before it gives up, which is slow.

Use heap buffers by default, and direct buffers for large buffers that are allocated once and reused for I/O, as servers do when they keep a pool of them. Measure before assuming either kind is faster.

## Charsets, encoders and decoders {#charsets}

A Java `char` is a UTF-16 code unit and a file holds bytes; a charset is the mapping between them. The word `Café` is 4 chars, but it is 5 bytes in UTF-8, because `é` takes two bytes, `C3 A9`. Since Java 18 the default charset is UTF-8 on every platform. Code that must also run on older JDKs, or that wants to be explicit, passes `StandardCharsets.UTF_8`.

There are two levels of API. The convenient one, `String.getBytes(charset)`, `new String(bytes, charset)` and `Charset.decode`, replaces bad input silently: an invalid byte sequence becomes the replacement character U+FFFD. The detailed one, a `CharsetDecoder` from `newDecoder()` or a `CharsetEncoder` from `newEncoder()`, reports errors by default: the one-argument `decode` throws a `CharacterCodingException`, and the three-argument form returns a `CoderResult` that describes the error. It can also work through its input in pieces.

Pieces matter whenever bytes arrive in chunks, from a channel, a socket or a protocol frame, because a chunk boundary can fall inside a multi-byte character. The program `DecodeInChunks` feeds the 5 bytes of `Café` through a 4-byte buffer.

```java id="decode-loop"
        CharsetDecoder decoder = StandardCharsets.UTF_8.newDecoder();
        ByteBuffer in = ByteBuffer.allocate(4);
        CharBuffer out = CharBuffer.allocate(16);
        int fed = 0;
        while (fed < utf8.length) {
            int n = Math.min(in.remaining(), utf8.length - fed);
            in.put(utf8, fed, n);
            fed += n;
            in.flip();
            decoder.decode(in, out, fed == utf8.length);
            System.out.println("fed " + fed + " bytes: " + out.position()
                    + " chars out, " + in.remaining() + " left over");
            in.compact();
        }
        decoder.flush(out);
```

The first chunk holds `C`, `a`, `f` and the first byte of `é`. `decode(in, out, false)` converts the three complete characters and stops at the lone byte, leaving it in `in`; the `false` says that more input may follow, so an incomplete sequence at the end is not an error. The run prints 3 chars out and 1 byte left over. `compact()` keeps that byte at the front, the next chunk appends the final byte, and the second call, with `endOfInput` true, produces the fourth character. `flush` lets decoders that keep internal state write their last characters.

The same program shows both error policies on the 4 bytes `C a f C3`. `new String` returns a string whose last char is U+FFFD, while the decoder throws `MalformedInputException` with the message `Input length = 1`. Use the decoder when bad input should stop the program, and the convenient methods when a replacement character is acceptable.

<details><summary>Full program and output</summary>

```java title="DecodeInChunks.java"
import java.nio.ByteBuffer;
import java.nio.CharBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.CharsetDecoder;
import java.nio.charset.StandardCharsets;

public class DecodeInChunks {
    public static void main(String[] args) {
        String title = "Café";
        byte[] utf8 = title.getBytes(StandardCharsets.UTF_8);
        System.out.println(title.length() + " chars, " + utf8.length + " bytes in UTF-8");

        CharsetDecoder decoder = StandardCharsets.UTF_8.newDecoder();
        ByteBuffer in = ByteBuffer.allocate(4);
        CharBuffer out = CharBuffer.allocate(16);
        int fed = 0;
        while (fed < utf8.length) {
            int n = Math.min(in.remaining(), utf8.length - fed);
            in.put(utf8, fed, n);
            fed += n;
            in.flip();
            decoder.decode(in, out, fed == utf8.length);
            System.out.println("fed " + fed + " bytes: " + out.position()
                    + " chars out, " + in.remaining() + " left over");
            in.compact();
        }
        decoder.flush(out);
        out.flip();
        System.out.println("decoded equals original? " + out.toString().equals(title));

        byte[] cut = {'C', 'a', 'f', (byte) 0xC3};
        String lenient = new String(cut, StandardCharsets.UTF_8);
        System.out.printf("new String: last char U+%04X%n", (int) lenient.charAt(3));
        try {
            StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(cut));
        } catch (CharacterCodingException e) {
            System.out.println("decoder: " + e);
        }
    }
}
```

```text output-of="DecodeInChunks"
4 chars, 5 bytes in UTF-8
fed 4 bytes: 3 chars out, 1 left over
fed 5 bytes: 4 chars out, 0 left over
decoded equals original? true
new String: last char U+FFFD
decoder: java.nio.charset.MalformedInputException: Input length = 1
```

</details>

<Quiz id="q4" />

## FileChannel: blocking reads and partial writes {#filechannel}

`FileChannel.open(path, options...)` opens a file for buffer-based I/O; `FileInputStream`, `FileOutputStream` and `RandomAccessFile` also return one from `getChannel()`. With no options the channel is opened for reading only. The options are the same `StandardOpenOption` values that `Files` uses: `READ`, `WRITE`, `APPEND`, `CREATE`, `CREATE_NEW`, `TRUNCATE_EXISTING`, and `SYNC` or `DSYNC` for writes that reach the storage device before the call returns.

Channels are not all two-way. The interfaces split the abilities: `ReadableByteChannel` has `read`, `WritableByteChannel` has `write`, `ByteChannel` has both, and `SeekableByteChannel` adds `position`, `size` and `truncate`. `FileChannel` implements all of them, but the options it was opened with decide what works: a `write` on a channel opened only for reading throws `NonWritableChannelException`.

A `FileChannel` is always blocking. It is not a `SelectableChannel` and has no `configureBlocking` method. A blocking call can still return before all the work is done. `read(buf)` returns the number of bytes it put into the buffer, which may be fewer than `remaining()`, and returns -1 at the end of the file. `write(buf)` returns the number of bytes it took. A blocking channel takes all of them unless its documentation says otherwise, but a socket channel in non-blocking mode takes only what fits in its send buffer, possibly nothing, and copy code written against `WritableByteChannel` cannot tell which kind it has. A correct copy therefore loops on both sides.

```java id="copy-loop"
        try (FileChannel in = FileChannel.open(from, READ);
             FileChannel out = FileChannel.open(to, WRITE, CREATE, TRUNCATE_EXISTING)) {
            ByteBuffer buf = ByteBuffer.allocateDirect(4096);
            while (in.read(buf) != -1) {
                reads++;
                buf.flip();
                while (buf.hasRemaining()) {
                    total += out.write(buf);
                }
                buf.clear();
            }
        }
```

The program `ChannelCopy` copies a 10,000-byte file with a 4096-byte buffer. It takes 3 reads, $4096 + 4096 + 1808 = 10000$ bytes, and a fourth call returns -1. The destination already held 20,000 bytes, and the copy is 10,000 bytes long only because of `TRUNCATE_EXISTING`; without it the last 10,000 old bytes would remain behind the copy. `clear()` is right here because the inner loop always drains the buffer. A loop that might leave bytes unwritten would call `compact()` instead.

A channel also has a **position**, the file offset where the next relative read or write happens, which `position()` reads and `position(p)` sets. `read(buf, p)` and `write(buf, p)` take an explicit offset and leave the channel's position alone, so several threads can use them on one channel at the same time. `size()` and `truncate(n)` read and cut the file length, and `force(true)` asks the operating system to write the file's data and metadata to the storage device. Closing a stream or channel only hands bytes to the operating system, as the [flush and durability section](/traditional-java-io) of the classic I/O chapter explains.

## transferTo and zero-copy {#zero-copy}

The copy loop moves every byte twice through the CPU. `read` copies data from the kernel's page cache, where the operating system keeps recently used file pages, into the program's buffer, and `write` copies it back into the kernel for the destination file. Each chunk also costs two [system calls](/system-calls).

`in.transferTo(position, count, out)` asks the kernel to move the bytes itself. On Linux the JDK uses a system call such as `sendfile`, so the data goes from the source's pages to the destination without ever entering the Java process. That is what **zero-copy** means: no copies through user memory, although the kernel and the disk controller still move the data. `transferFrom` is the mirror image, called on the destination.

![Two paths from a source file to a destination. Left, read and write: disk to page cache, page cache copied by the CPU into the Java buffer in user space, then copied by the CPU back to the kernel, then to the destination. Right, transferTo: disk to page cache, then the kernel moves the data straight to the destination; nothing crosses into user space.](figures/copy-paths.svg)

*Figure 2. A read and write loop copies every byte into the program and back. `transferTo` keeps the data inside the kernel.*

`transferTo` is allowed to move fewer bytes than asked, even between two files, so it also needs a loop.

```java id="transfer-loop"
            long position = 0;
            long size = in.size();
            while (position < size) {
                position += in.transferTo(position, size - position, out);
            }
```

In `ChannelCopy` it moves all 10,000 bytes, and `Files.mismatch` confirms that the copy is identical. For everyday copies, `Files.copy(source, target)` and `InputStream.transferTo(OutputStream)`, added in Java 9, are simpler and use the same machinery where they can.

<details><summary>Full program and output</summary>

```java title="ChannelCopy.java"
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.channels.FileChannel;
import java.nio.channels.NonWritableChannelException;
import java.nio.file.Files;
import java.nio.file.Path;
import static java.nio.file.StandardOpenOption.CREATE;
import static java.nio.file.StandardOpenOption.READ;
import static java.nio.file.StandardOpenOption.TRUNCATE_EXISTING;
import static java.nio.file.StandardOpenOption.WRITE;

public class ChannelCopy {
    static long copyWithBuffer(Path from, Path to) throws IOException {
        long total = 0;
        int reads = 0;
        try (FileChannel in = FileChannel.open(from, READ);
             FileChannel out = FileChannel.open(to, WRITE, CREATE, TRUNCATE_EXISTING)) {
            ByteBuffer buf = ByteBuffer.allocateDirect(4096);
            while (in.read(buf) != -1) {
                reads++;
                buf.flip();
                while (buf.hasRemaining()) {
                    total += out.write(buf);
                }
                buf.clear();
            }
        }
        System.out.println("buffer copy: " + reads + " reads");
        return total;
    }

    static long copyWithTransfer(Path from, Path to) throws IOException {
        try (FileChannel in = FileChannel.open(from, READ);
             FileChannel out = FileChannel.open(to, WRITE, CREATE, TRUNCATE_EXISTING)) {
            long position = 0;
            long size = in.size();
            while (position < size) {
                position += in.transferTo(position, size - position, out);
            }
            return position;
        }
    }

    public static void main(String[] args) throws IOException {
        Path source = Path.of("source.bin");
        byte[] data = new byte[10_000];
        for (int i = 0; i < data.length; i++) {
            data[i] = (byte) i;
        }
        Files.write(source, data);
        Files.write(Path.of("copy.bin"), new byte[20_000]);

        System.out.println("copied " + copyWithBuffer(source, Path.of("copy.bin")) + " bytes");
        System.out.println("copy size " + Files.size(Path.of("copy.bin")));
        System.out.println("transferTo moved " + copyWithTransfer(source, Path.of("copy2.bin")) + " bytes");
        System.out.println("identical? " + (Files.mismatch(source, Path.of("copy2.bin")) == -1));

        try (FileChannel readOnly = FileChannel.open(source, READ)) {
            readOnly.write(ByteBuffer.wrap(new byte[] {1}));
        } catch (NonWritableChannelException e) {
            System.out.println("write on a READ channel: " + e.getClass().getSimpleName());
        }
    }
}
```

```text output-of="ChannelCopy"
buffer copy: 3 reads
copied 10000 bytes
copy size 10000
transferTo moved 10000 bytes
identical? true
write on a READ channel: NonWritableChannelException
```

</details>

<Quiz id="q5" />

## Scatter and gather {#scatter-gather}

Many file formats and protocols put a fixed-size header in front of a variable body, and copying the two into one array just to write them is wasted work. Channels that implement `GatheringByteChannel` and `ScatteringByteChannel`, which includes `FileChannel` and the socket channels, take an array of buffers. A **gathering write** drains the buffers in order, as if they were one; a **scattering read** fills them in order, each one until it is full. Each is a single system call (`writev` and `readv` on Linux).

```java id="scatter-gather"
        ByteBuffer header = ByteBuffer.allocate(8);
        header.putInt(101).putInt(title.length).flip();
        ByteBuffer body = ByteBuffer.wrap(title);
        ByteBuffer[] parts = {header, body};

        long written = 0;
        try (FileChannel out = FileChannel.open(file, WRITE, CREATE, TRUNCATE_EXISTING)) {
            while (body.hasRemaining()) {
                written += out.write(parts);              // gather
            }
        }
```

The header holds two ints, the catalog number 101 and the title's length, so it is 8 bytes; the body is the 4 bytes of `Dune`. The gathering write puts 12 bytes in the file. Reading them back into an 8-byte buffer and a 16-byte buffer, the scattering read fills the first buffer completely and puts the remaining 4 bytes in the second, which is left with 12 bytes of room. The loop condition checks only the body, because the body is drained last.

Scatter splits by buffer size alone and parses nothing, so it suits fixed-size headers; a header whose length varies must be read and decoded before the program can size the next buffer.

<details><summary>Full program and output</summary>

```java title="ScatterGather.java"
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;
import static java.nio.file.StandardOpenOption.CREATE;
import static java.nio.file.StandardOpenOption.READ;
import static java.nio.file.StandardOpenOption.TRUNCATE_EXISTING;
import static java.nio.file.StandardOpenOption.WRITE;

public class ScatterGather {
    public static void main(String[] args) throws IOException {
        Path file = Path.of("record.bin");
        byte[] title = "Dune".getBytes(StandardCharsets.UTF_8);
        ByteBuffer header = ByteBuffer.allocate(8);
        header.putInt(101).putInt(title.length).flip();
        ByteBuffer body = ByteBuffer.wrap(title);
        ByteBuffer[] parts = {header, body};

        long written = 0;
        try (FileChannel out = FileChannel.open(file, WRITE, CREATE, TRUNCATE_EXISTING)) {
            while (body.hasRemaining()) {
                written += out.write(parts);              // gather
            }
        }
        System.out.println("gathered " + written + " bytes");

        ByteBuffer head = ByteBuffer.allocate(8);
        ByteBuffer rest = ByteBuffer.allocate(16);
        try (FileChannel in = FileChannel.open(file, READ)) {
            long read = in.read(new ByteBuffer[] {head, rest});   // scatter
            System.out.println("scattered " + read + " bytes: head " + head.position()
                    + ", rest " + rest.position() + " of " + rest.capacity());
        }
        head.flip();
        rest.flip();
        int id = head.getInt();
        int length = head.getInt();
        String text = StandardCharsets.UTF_8.decode(rest.limit(length)).toString();
        System.out.println("id " + id + ", length " + length + ", title " + text);
    }
}
```

```text output-of="ScatterGather"
gathered 12 bytes
scattered 12 bytes: head 8, rest 4 of 16
id 101, length 4, title Dune
```

</details>

## Memory-mapped files {#mapped}

A memory-mapped file is a range of a file that the operating system makes appear as ordinary memory in the process. The [memory-mapped files chapter](/memory-mapped-files-and-kernel-memory) of the operating systems series explains the mechanism, and [the virtual memory chapter](/understanding-memory-in-computing-from-physical-to-virtual) the page tables behind it; here is the short version. The first access to a page of the mapping causes a page fault, the kernel loads that page of the file into the page cache, and the page table now points the process's virtual page at that page cache page. From then on reads and writes are plain memory accesses with no system call. Written pages are marked dirty, and the kernel writes them back to the file later.

![Left, the Java process's virtual memory with the Java heap and a MappedByteBuffer region of three pages. Middle, the page cache in RAM with three file pages. Right, the file on disk. The mapped pages point directly at the page cache pages; the first access to a page loads it from disk by a page fault, dirty pages are written back later or when force() is called. Below, for comparison, a heap buffer receives a copy of the page cache data through read().](figures/mapped-page-cache.svg)

*Figure 3. A mapping shares the page cache pages with the kernel. A `read` into a heap buffer copies them instead.*

`FileChannel.map(mode, position, size)` returns a `MappedByteBuffer`, which is a direct buffer over the mapping. The mode is `READ_ONLY`, `READ_WRITE` (changes eventually reach the file), or `PRIVATE`, which is copy-on-write: changes stay in the process and never reach the file.

```java id="map-buffer"
        try (FileChannel ch = FileChannel.open(file, READ, WRITE, CREATE)) {
            System.out.println("size before map: " + ch.size());
            MappedByteBuffer map = ch.map(FileChannel.MapMode.READ_WRITE, 0, 16);
            System.out.println("size after map:  " + ch.size());
            map.putInt(0, 101);
            map.putInt(4, map.getInt(4) + 1);
            map.force();
        }
```

The program `MappedCounters` maps 16 bytes of an empty file. The file is 0 bytes before the call and 16 bytes after it, because the JDK grows a file to cover a writable mapping; the specification leaves this case unspecified, so code should set the size itself when it matters. The new bytes are zeros, which is why reading the whole file back shows the two ints followed by eight zero bytes. A program that maps more than it writes and then prints the file as text prints NUL characters for the same reason. `force()` writes the dirty pages to the storage device, just as `FileChannel.force` does for ordinary writes.

Mapping is fast for random access to large files that are read many times, such as indexes and database pages, because the data stays in the page cache and is never copied. For a single sequential pass, ordinary reads with a large buffer are about as fast, and a mapping has three costs to know.

- One `MappedByteBuffer` covers at most `Integer.MAX_VALUE` bytes, that is $2^{31} - 1 = 2147483647$ bytes, one byte short of 2 GiB, because buffer indexes are ints. Larger files need several mappings.
- There is no `unmap` method. The mapping lasts until the buffer object is garbage collected, so the address space and, on Windows, the file itself stay in use; Windows refuses to delete or truncate a file while it is mapped.
- If another program truncates the file, an access to a mapped page beyond the new end fails with an error from the virtual machine, or with a crash on some platforms.

Java 22 made the Foreign Function and Memory API final and added an overload `map(mode, offset, size, arena)` that returns a `MemorySegment` instead. Segments use `long` offsets, so there is no 2 GiB limit, and closing the `Arena` unmaps the segment at once; any later access through the segment throws `IllegalStateException`. One detail differs from buffers: the layout `ValueLayout.JAVA_INT` uses the CPU's byte order, while a `ByteBuffer` is big-endian until told otherwise, so code that mixes the two must choose an order explicitly.

<details><summary>Full program and output</summary>

```java title="MappedCounters.java"
import java.io.IOException;
import java.nio.MappedByteBuffer;
import java.nio.channels.FileChannel;
import java.nio.file.Files;
import java.nio.file.Path;
import static java.nio.file.StandardOpenOption.CREATE;
import static java.nio.file.StandardOpenOption.READ;
import static java.nio.file.StandardOpenOption.WRITE;

public class MappedCounters {
    public static void main(String[] args) throws IOException {
        Path file = Path.of("counters.bin");
        Files.deleteIfExists(file);
        try (FileChannel ch = FileChannel.open(file, READ, WRITE, CREATE)) {
            System.out.println("size before map: " + ch.size());
            MappedByteBuffer map = ch.map(FileChannel.MapMode.READ_WRITE, 0, 16);
            System.out.println("size after map:  " + ch.size());
            map.putInt(0, 101);
            map.putInt(4, map.getInt(4) + 1);
            map.force();
        }
        byte[] disk = Files.readAllBytes(file);
        StringBuilder hex = new StringBuilder();
        for (byte b : disk) {
            hex.append(String.format("%02x ", b));
        }
        System.out.println(disk.length + " bytes on disk: " + hex.toString().trim());
    }
}
```

```text output-of="MappedCounters"
size before map: 0
size after map:  16
16 bytes on disk: 00 00 00 65 00 00 00 01 00 00 00 00 00 00 00 00
```

</details>

<Quiz id="q6" />

## File locks {#file-locks}

A file lock coordinates separate programs that share a file, for example two copies of a tool that must not update the same data file at once. `channel.lock(position, size, shared)` locks a region and blocks until the lock is granted; `tryLock` with the same arguments returns `null` at once if another program holds an overlapping lock. `lock()` with no arguments locks the whole file exclusively. A `FileLock` is `AutoCloseable`, so try-with-resources releases it.

The semantics are the part interviewers ask about.

- **Locks belong to the whole JVM process.** They do not coordinate threads inside one JVM. A second overlapping lock requested from the same JVM, through the same channel or another one, throws `OverlappingFileLockException` instead of waiting. Threads should use the locks of `java.util.concurrent`.
- **Locks are often advisory.** On Linux and macOS the JDK uses the operating system's advisory locks, which keep out only programs that also ask for a lock; a program that simply opens the file and writes is not stopped. Windows enforces the locks.
- **Shared and exclusive.** A shared lock, for readers, needs a channel opened for reading and throws `NonReadableChannelException` otherwise; an exclusive lock needs a channel opened for writing.
- **Closing releases.** Closing a channel releases its locks, and on some systems closing any channel to the file releases every lock the JVM holds on it.

The program `FileLocks` locks bytes 0 to 49 of a 100-byte file exclusively, then locks bytes 50 to 99 through a second channel of the same JVM, which works because the regions do not overlap. A request for bytes 40 to 59 overlaps the first lock and throws `OverlappingFileLockException`. A shared lock requested on a channel opened only for writing throws `NonReadableChannelException`.

<details><summary>Full program and output</summary>

```java title="FileLocks.java"
import java.io.IOException;
import java.nio.channels.FileChannel;
import java.nio.channels.FileLock;
import java.nio.channels.NonReadableChannelException;
import java.nio.channels.OverlappingFileLockException;
import java.nio.file.Files;
import java.nio.file.Path;
import static java.nio.file.StandardOpenOption.READ;
import static java.nio.file.StandardOpenOption.WRITE;

public class FileLocks {
    public static void main(String[] args) throws IOException {
        Path file = Path.of("loans.db");
        Files.write(file, new byte[100]);
        try (FileChannel ch = FileChannel.open(file, READ, WRITE);
             FileChannel other = FileChannel.open(file, READ, WRITE)) {
            FileLock first = ch.lock(0, 50, false);
            System.out.println("bytes 0-49 locked, shared? " + first.isShared());
            try (FileLock second = other.tryLock(50, 50, false)) {
                System.out.println("bytes 50-99 locked through another channel: " + (second != null));
            }
            try {
                other.tryLock(40, 20, false);
            } catch (OverlappingFileLockException e) {
                System.out.println("bytes 40-59 from the same JVM: " + e.getClass().getSimpleName());
            }
            first.release();
            System.out.println("first lock valid after release? " + first.isValid());
        }
        try (FileChannel writeOnly = FileChannel.open(file, WRITE)) {
            writeOnly.lock(0, Long.MAX_VALUE, true);
        } catch (NonReadableChannelException e) {
            System.out.println("shared lock on a WRITE channel: " + e.getClass().getSimpleName());
        }
    }
}
```

```text output-of="FileLocks"
bytes 0-49 locked, shared? false
bytes 50-99 locked through another channel: true
bytes 40-59 from the same JVM: OverlappingFileLockException
first lock valid after release? false
shared lock on a WRITE channel: NonReadableChannelException
```

</details>

<Quiz id="q7" />

## AsynchronousFileChannel {#async}

`AsynchronousFileChannel`, added in Java 7, starts a read or write and returns before it finishes. It has no current position, so every call names its file offset. There are two ways to get the result.

- `read(buffer, position)` returns a `Future<Integer>` at once. The thread can do other work and later calls `get()`, which waits if the read has not finished and then returns the byte count.
- The four-argument `read` takes a buffer, a position, an attachment and a `CompletionHandler`. It returns nothing and calls the handler's `completed` or `failed` method on a pool thread when the operation ends. The attachment is any object you want handed to the handler.

With a handler, the thread that started the read must still wait for it before using the result or closing the channel. A `CountDownLatch` is the simple tool: the handler counts it down and the main thread waits in `await()`, which also guarantees that the main thread [sees what the handler wrote](/introduction-to-multithreading-in-java#happens-before). [`Future`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#futures) and [`CountDownLatch`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#latch-barrier) are taught properly in the java.util.concurrent chapter. `CompletionHandler` has two methods, so it is written as an [anonymous class](/packages-nested-classes-and-access-control-in-java#local-anonymous) and cannot be a lambda.

```java id="async-handler"
            CountDownLatch done = new CountDownLatch(1);
            ch.read(last, 18, "line 3", new CompletionHandler<Integer, String>() {
                @Override
                public void completed(Integer n, String label) {
                    last.flip();
                    result.set(label + ": " + n + " bytes, " + StandardCharsets.UTF_8.decode(last).toString().strip());
                    done.countDown();
                }

                @Override
                public void failed(Throwable exc, String label) {
                    result.set(label + " failed: " + exc);
                    done.countDown();
                }
            });
            done.await();
```

The program `AsyncRead` writes the 30-byte catalog from the Files section, reads it whole with a `Future`, which reports 30 bytes, and then reads from offset 18 with the handler above, which reports the 12 bytes of the third line. Waiting with `Thread.sleep` instead of a latch is a race: if the read takes longer than the sleep, the program reads an empty result or closes the channel under the operation.

The asynchronous channel does not make reads faster. On Linux and macOS the JDK implements this channel with a thread pool whose threads perform ordinary blocking reads; only on Windows does it use the operating system's own asynchronous I/O. The API pays off when the rest of a design is already built from callbacks or futures, as with [CompletableFuture pipelines](/completablefuture-async-pipelines). For new code, a [virtual thread](/java-virtual-threads) per task with a plain `FileChannel` or `Files` call gives the same concurrency with straight-line code.

<details><summary>Full program and output</summary>

```java title="AsyncRead.java"
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.channels.AsynchronousFileChannel;
import java.nio.channels.CompletionHandler;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardOpenOption;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.Future;
import java.util.concurrent.atomic.AtomicReference;

public class AsyncRead {
    public static void main(String[] args) throws IOException, InterruptedException, ExecutionException {
        Path file = Path.of("catalog.csv");
        Files.writeString(file, "101,Dune\n102,Emma\n103,Ulysses\n");
        try (AsynchronousFileChannel ch = AsynchronousFileChannel.open(file, StandardOpenOption.READ)) {
            ByteBuffer all = ByteBuffer.allocate(64);
            Future<Integer> pending = ch.read(all, 0);
            // the calling thread is free here until it asks for the result
            int count = pending.get();
            System.out.println("Future: " + count + " bytes");

            ByteBuffer last = ByteBuffer.allocate(64);
            AtomicReference<String> result = new AtomicReference<>();
            CountDownLatch done = new CountDownLatch(1);
            ch.read(last, 18, "line 3", new CompletionHandler<Integer, String>() {
                @Override
                public void completed(Integer n, String label) {
                    last.flip();
                    result.set(label + ": " + n + " bytes, " + StandardCharsets.UTF_8.decode(last).toString().strip());
                    done.countDown();
                }

                @Override
                public void failed(Throwable exc, String label) {
                    result.set(label + " failed: " + exc);
                    done.countDown();
                }
            });
            done.await();
            System.out.println("handler " + result.get());
        }
    }
}
```

```text output-of="AsyncRead"
Future: 30 bytes
handler line 3: 12 bytes, 103,Ulysses
```

</details>

<Quiz id="q8" />

Everything in this chapter blocked a thread, or handed the blocking to a pool. The [selectors chapter](/java-nio-selectors) uses the same buffers with socket channels in non-blocking mode, where one thread serves thousands of connections, and the [next chapter](/introduction-to-multithreading-in-java) begins the study of the threads that all of these designs depend on.
