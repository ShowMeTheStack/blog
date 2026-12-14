---
title: "Non-Blocking Servers with NIO Selectors"
slug: "java-nio-selectors"
date: "2026-12-14"
updated: "2026-12-14"
description: "A selector lets one thread serve many sockets by asking the operating system which ones are ready. This chapter builds a non-blocking echo server step by step: the select loop, keys, framing, partial writes, per-client errors, shutdown, and how it compares with Netty and virtual threads."
tags: [java, nio, selectors, non-blocking-io, sockets, reactor-pattern, socketchannel, epoll, netty, virtual-threads]
series: "Java"
series_order: 76
teaches: [selectable-channels-nonblocking-mode, selector-select-loop, selectionkey-interest-and-ready-sets, reactor-pattern, per-connection-buffers, partial-reads-and-writes, op-write-and-backpressure, message-framing-over-tcp, selector-wakeup-and-shutdown, epoll-kqueue-under-the-hood, netty-overview, virtual-threads-vs-selectors]
mentions: [thread-per-connection, line-based-framing, length-prefixed-framing-data-streams, message-boundaries-in-byte-streams, half-close, flow-control-backpressure, direct-vs-heap-buffers, volatile-in-java, carrier-threads-and-continuations, virtual-thread-executor, try-with-resources, charset-explicit-encoding]
prerequisites: [thread-per-connection, bytebuffer-position-limit-capacity, flip-clear-compact-rewind, line-based-framing, virtual-threads]
merged_from: []
---

The [TCP chapter](/socket-programming-in-java-understanding-tcp-communication#threads) served each client with its own thread. A thread blocked in `read` is easy to reason about, but every platform thread is an operating-system thread, and a server runs out of them long before it runs out of network capacity. Java 1.4 (2002) added another way in the package `java.nio.channels`: put the sockets in non-blocking mode and let one thread ask the operating system which of them are ready. The object that answers that question is a **selector**.

Picture a receptionist in an office with many rooms. Walking from room to room to ask whether anyone needs help wastes the day, and hiring a receptionist for every room wastes money. So each room gets a bell. The receptionist sits at the desk, waits until some bell rings, and goes only to the rooms that rang. The selector is the receptionist, each channel registered with it has a bell, and the thread that runs the selector serves whichever channels rang.

This chapter builds one echo server on a selector, then looks at what the JDK does underneath, how Netty packages the same design, and when virtual threads make a hand-written selector loop unnecessary.

**Prerequisites:** [TCP sockets in Java](/socket-programming-in-java-understanding-tcp-communication) for `ServerSocket`, thread-per-connection servers and line framing; [the NIO chapter](/java-nio-building-scalable-and-high-performance-applications) for `ByteBuffer` with its position, limit, `flip()` and `compact()`; [virtual threads](/java-virtual-threads) for the last section.

## Three ways to wait for many sockets {#waiting}

A chat or notification server may hold 10,000 open connections, and at any moment almost all of them are silent. The design question is how the program waits for the few that have something to say.

1. **One blocking thread per connection.** Each thread sits in `read` until its client sends something. The code is plain sequential Java, but each platform thread reserves its own stack, 1 MB of address space by default on 64-bit Linux, and the kernel must create, schedule and switch between all of them.
2. **Polling.** One thread puts every socket in non-blocking mode and asks each in turn whether anything has arrived. Every call returns at once, so one thread serves all the sockets, but when nobody is talking it keeps circling the list and burns a whole core.
3. **Readiness notification.** One thread gives the kernel the list of sockets once and then makes a single blocking call that returns the ready ones as soon as there is at least one. The thread sleeps while the server is idle.

A selector provides the third way, the receptionist waiting for bells.

## Non-blocking channels {#nonblocking}

The channels that a selector can watch extend `SelectableChannel`. For networking these are `ServerSocketChannel`, which listens and accepts, `SocketChannel`, which carries one TCP connection, and `DatagramChannel` for UDP; the two ends of a `Pipe` are selectable too. `FileChannel` is missing from the list. As far as the kernel is concerned a regular file is always ready, so file channels are always blocking.

A selectable channel starts in blocking mode, where it behaves like the sockets of the TCP chapter. After `configureBlocking(false)` every operation returns at once with whatever it could do:

| Call | Blocking mode | Non-blocking mode |
|---|---|---|
| `accept()` | waits for a client | returns `null` if nobody is waiting |
| `read(buf)` | waits for at least one byte | returns 0 if nothing has arrived |
| `write(buf)` | waits until every byte is written | writes what fits, possibly nothing |
| `connect(addr)` | waits for the handshake | starts it; `true` only if it finished at once |

In both modes `read` returns -1 when the peer has closed its side of the connection, which is called end of stream. A non-blocking `write` returns the number of bytes it took, which can be fewer than the buffer holds; the rest stays in the buffer between its position and its limit, waiting to be written later.

The program below tries each answer. It binds a listening channel to the loopback address with port 0, so the operating system picks a free port, and connects a client to it from the same program.

```java title="NonBlockingBasics.java"
import java.net.*;
import java.nio.ByteBuffer;
import java.nio.channels.*;
import java.nio.charset.StandardCharsets;

public class NonBlockingBasics {
    public static void main(String[] args) throws Exception {
        try (ServerSocketChannel server = ServerSocketChannel.open()) {
            server.bind(new InetSocketAddress(InetAddress.getLoopbackAddress(), 0));
            server.configureBlocking(false);
            System.out.println("accept, nobody waiting: " + server.accept());
            try (SocketChannel client = SocketChannel.open(server.getLocalAddress())) {
                SocketChannel conn;
                while ((conn = server.accept()) == null) { }   // poll until it arrives
                System.out.println("accepted channel is blocking: " + conn.isBlocking());
                conn.configureBlocking(false);
                ByteBuffer buf = ByteBuffer.allocate(16);
                System.out.println("read, no data yet: " + conn.read(buf));
                client.write(ByteBuffer.wrap("hello".getBytes(StandardCharsets.UTF_8)));
                while (conn.read(buf) == 0) { }                // poll again
                System.out.println("bytes read after the client wrote: " + buf.position());
                conn.close();
            }
        }
    }
}
```

```text output-of="NonBlockingBasics"
accept, nobody waiting: null
accepted channel is blocking: true
read, no data yet: 0
bytes read after the client wrote: 5
```

Three details matter later. The channel that `accept` returns starts in blocking mode even though the listening channel is non-blocking, so the server must switch each accepted channel itself. A read with nothing to read returns 0 at once. And the two `while` loops are polling: the thread spins in them, calling into the kernel until something happens. That is harmless in a short demonstration but wastes a whole core in a server whose clients are quiet for minutes. A selector replaces those loops with one call that sleeps.

> [!DEEPER] Going deeper
>
> A client can connect without blocking as well. On a non-blocking `SocketChannel`, `connect` usually returns `false`, which means the handshake has started. Register the channel for `OP_CONNECT`; when the selector reports it, call `finishConnect()`, which returns `true` or throws the connection's error (a `ConnectException` when the server refused), and then change the interest to `OP_READ`. Calling `finishConnect()` in a loop until it returns `true` also works, but it is polling again.
>
> Non-blocking and asynchronous are different models. A non-blocking call does what it can right now and returns, and the program must come back later for the rest. An asynchronous call, such as `read` on an `AsynchronousSocketChannel` (Java 7), starts the operation and returns, and the result arrives later through a `Future` or a `CompletionHandler`. Selectors work only with non-blocking channels.

## The selector and its keys {#selector}

A selector is created with `Selector.open()`, and a channel joins it with `register(selector, ops, att)`. The channel must already be non-blocking, or `register` throws `IllegalBlockingModeException`, and it cannot be switched back to blocking mode while it stays registered. The call returns a **SelectionKey**, the record of one channel's membership in one selector; in the office it is the bell. A key holds three things.

- The **interest set** lists the operations the selector should watch for on this channel. It is read with `interestOps()` and replaced with `interestOps(int)`.
- The **ready set** lists the operations the channel was found ready for at the last selection. It is read with `readyOps()` or with the tests `isAcceptable()`, `isReadable()`, `isWritable()` and `isConnectable()`.
- The **attachment** is any object the program wants back when the key comes up, given as the third argument of `register` or set later with `attach`, and read with `attachment()`.

Both sets are bit masks in an `int`, built from four constants: `OP_READ` is 1, `OP_WRITE` is 4, `OP_CONNECT` is 8 and `OP_ACCEPT` is 16. A key that watches for reads and writes has the interest set $1 + 4 = 5$, written `OP_READ | OP_WRITE` in code. Each channel permits only some operations, listed by `validOps()`: a `ServerSocketChannel` can only accept, while a `SocketChannel` can connect, read and write. Registering for an operation outside `validOps()` throws `IllegalArgumentException`.

![A table with one row per constant: OP_ACCEPT 16, OP_CONNECT 8, OP_WRITE 4, OP_READ 1. The interest column ticks OP_WRITE and OP_READ, so the interest set is 1 + 4 = 5. The ready column ticks only OP_WRITE, so the ready set is 4 and the loop calls write().](figures/selection-key.svg)

*Figure 1. One key's interest set and ready set as bits. Bit 1, with value 2, is unused.*

The ready set is a hint. It says that the channel looked ready when the selector checked, and the operation may still find nothing by the time it runs. Code has to cope with an `accept` that returns `null` and a `read` that returns 0 even when the key said ready.

**Three sets of keys.** A selector keeps three sets:

- the **key set**, every key currently registered, returned by `keys()`;
- the **selected-key set**, the keys found ready, returned by `selectedKeys()`;
- the **cancelled-key set**, keys that were cancelled but not yet deregistered, which the program cannot see.

A selection operation such as `select()` works in three steps. It first deregisters the channels of cancelled keys. It then asks the operating system which channels are ready for an operation in their interest sets. For each ready channel it adds the key to the selected-key set, or, if the key is already there, adds the new bits to the key's ready set. Finally it returns the number of keys whose ready sets changed, which can be 0.

The selector never removes a key from the selected-key set because it was handled (only a cancelled key leaves it, at the next selection); the program must remove handled keys, usually with the iterator's `remove()`. A key left behind still looks ready on the next pass, with its old ready bits, so the server calls `accept` when nobody is waiting or reads a channel with nothing to read.

`select()` blocks until at least one key is selected, another thread calls `wakeup()`, or the thread is interrupted. `select(timeout)` also returns when the timeout in milliseconds runs out, and `selectNow()` never blocks. Since Java 11 each has a form that takes an action, such as `select(key -> handle(key))`, which calls the action for every ready key without adding keys to the selected-key set, so nothing has to be removed.

<Quiz id="q1" />

<Quiz id="q2" />

## The reactor pattern {#reactor}

The structure a selector leads to has a name: the **reactor pattern**, described by Douglas Schmidt for event-driven servers. One thread runs an event loop. A *demultiplexer*, here the selector, waits for events on many sources at once. A *dispatcher* looks at each event and calls the *handler* for it, and each handler does a short piece of work and returns to the loop. Figure 2 draws the loop; the receptionist's desk is `select()`.

![Four channels are registered with the selector: the server for ACCEPT, clients 1 and 2 for READ, client 3 for WRITE. An arrow leads to selector.select(), which sleeps until a channel is ready, then to the selected keys, client 2 readable and client 3 writable, and then to one handler per key, accept(), read() or write(). An arrow on the left leads back to select().](figures/reactor-loop.svg)

*Figure 2. The event loop of a reactor. Each pass handles every selected key and then selects again.*

The server built in this chapter, EchoReactor, keeps the selector and the listening channel in fields, registers the listening channel for `OP_ACCEPT` in its constructor, and runs this loop on one thread:

```java id="reactor-loop"
    void run() {
        try (selector; server) {
            while (running) {
                selector.select();                      // sleep until a channel is ready
                Iterator<SelectionKey> it = selector.selectedKeys().iterator();
                while (it.hasNext()) {
                    SelectionKey key = it.next();
                    it.remove();                        // select() never removes it for us
                    try {
                        if (key.isAcceptable()) accept();
                        else if (key.isReadable()) read(key);
                        else if (key.isWritable()) write(key);
                    } catch (IOException e) {
                        if (!(key.attachment() instanceof Connection c)) throw e;  // the listener
                        failures.add("client " + c.id + " failed: " + e);   // this client only
                        key.channel().close();          // closing also cancels the key
                    }
                }
            }
            for (SelectionKey key : selector.keys()) key.channel().close();
        } catch (IOException e) {
            throw new UncheckedIOException(e);
        }
    }
```

Each pass sleeps in `select()`, then walks the selected keys and removes each one before handling it. The listening channel's key comes up as acceptable, and `accept()` takes the new connection: it checks for `null`, switches the channel to non-blocking mode and registers it for `OP_READ` with a new `Connection` object as its attachment. Every other key belongs to a client and is readable or writable, never both, because the server watches one of the two at a time ([partial writes](#op-write) explains why). The `catch` block and the final loop belong to the sections on [errors](#errors) and [shutdown](#shutdown).

**Handlers must not block.** The selector thread serves every connection, so a handler that sleeps, waits for a lock or makes a blocking database call stalls all the clients for that long. Slow work goes to a pool of worker threads. A worker puts its result in a concurrent queue and calls `selector.wakeup()`, and the loop takes results from the queue after each `select()` and writes them out itself. Netty and most other reactor frameworks are organised this way.

## Per-connection state as attachments {#attachments}

A thread-per-connection server keeps each client's state in the local variables of that client's thread. A reactor has one thread for everybody, so each connection's state has to live in an object, and the key's attachment is where the loop finds it again. EchoReactor's attachment holds an id and two buffers:

```java id="reactor-connection"
    static final class Connection {               // per-connection state, the key's attachment
        final int id;
        final ByteBuffer in = ByteBuffer.allocate(BUFFER_SIZE);    // bytes not yet framed
        final ByteBuffer out = ByteBuffer.allocate(BUFFER_SIZE);   // echoes not yet written
        boolean waitedForWrite;

        Connection(int id) {
            this.id = id;
        }
    }
```

`BUFFER_SIZE` is 256, so the input buffer holds up to 256 bytes that do not yet form a complete line, and the output buffer up to 256 bytes of echoes the socket has not taken yet. The flag records whether the connection ever had to wait for the socket.

Fixed buffers give a hard bound on memory: every connection costs 512 bytes of buffer space whatever its client does, so 10,000 connections need 5,120,000 bytes, about 5 MB. The bound depends on two rules from the next two sections. A line longer than the input buffer is a protocol error, and the server stops reading from a client whose echoes have not been written yet.

These are heap buffers. A direct buffer from `ByteBuffer.allocateDirect` lives outside the Java heap, which saves the JDK a copy when the kernel reads into it, but costs more to allocate, so servers pool and reuse them, as Netty does. No method frees a direct buffer; its memory is released after the garbage collector finds it unreachable ([the NIO chapter](/java-nio-building-scalable-and-high-performance-applications#heap-and-direct) compares the two kinds).

## Framing a byte stream {#framing}

TCP delivers [a stream of bytes](/socket-programming-in-java-understanding-tcp-communication#framing) and keeps no record of where the sender's messages began and ended. One `read` may return half a message, exactly one, or two messages and the start of a third. A thread-per-connection server hides this behind `BufferedReader.readLine()`, which keeps calling `read` until it sees a newline. A reactor cannot block until a line is complete, so it keeps the bytes of an unfinished line in the connection's input buffer and, each time more bytes arrive, cuts off every complete line.

```java id="reactor-read"
    void read(SelectionKey key) throws IOException {
        SocketChannel ch = (SocketChannel) key.channel();
        Connection c = (Connection) key.attachment();
        if (ch.read(c.in) == -1) {                      // the client closed its side
            closedAtEof++;
            ch.close();
            return;
        }
        c.in.flip();                                    // the bytes are position..limit
        for (int i = c.in.position(); i < c.in.limit(); i++) {
            if (c.in.get(i) == '\n') {                  // a whole line ends at i
                c.out.put(c.in.slice(c.in.position(), i + 1 - c.in.position()));
                c.in.position(i + 1);
                linesEchoed++;
            }
        }
        c.in.compact();                                 // keep the unfinished line
        if (!c.in.hasRemaining()) throw new IOException("line longer than " + BUFFER_SIZE);
        c.out.flip();
        write(key);                                     // try now; most writes finish here
    }
```

Between calls the input buffer is in write mode: its position marks where the next byte will go. `read` appends whatever has arrived. `flip()` switches to read mode, so the bytes waiting to be framed lie between position and limit. The loop looks for newline bytes with the absolute `get(i)`, which leaves the position alone. For each newline it copies the line, from the position through the newline, into the output buffer with `slice(index, length)` (Java 13), and moves the position past the newline. [`compact()`](/java-nio-building-scalable-and-high-performance-applications#buffer-operations) then moves the unfinished bytes to the front of the buffer and returns it to write mode. If no room is left after that, the buffer is full of one unfinished line, and the handler throws an `IOException` that closes the connection. A line of exactly 256 bytes, newline included, is still accepted: it fills the buffer, but its newline is found and the line is cut off before the check.

**Problem.** A client sends `hi\n` and then `there\n`, 9 bytes in all, and the server's three reads on that connection return 2, 4 and 3 bytes. What does each call of the read handler echo, and what stays in the input buffer?

> [!SOLUTION] Show solution
>
> 1. Read 1 brings `h i`. There is no newline, so nothing is echoed, and `compact()` keeps the 2 bytes `hi` at the front of the buffer.
> 2. Read 2 brings `\n t h e`, so the buffer holds 6 bytes. The newline is at index 2, so the 3 bytes `hi\n` are copied out and echoed. `compact()` keeps `the`, 3 bytes.
> 3. Read 3 brings `r e \n`, so the buffer again holds 6 bytes, `there\n`, with the newline at index 5. All 6 bytes are one line and are echoed, and nothing is kept.
> 4. In total
>
>    $$
>    3 + 6 = 9
>    $$
>
>    bytes go back in two lines, exactly what the client sent, although no read lined up with a message.

![Three panels. Read 1 brings h and i; no newline, nothing echoed, hi kept. Read 2 brings newline, t, h, e; the buffer holds h, i, newline, t, h, e; hi plus newline is echoed and the is kept. Read 3 brings r, e, newline; the buffer holds there plus newline, which is echoed, and nothing is kept.](figures/framing.svg)

*Figure 3. Three reads of the same 9 bytes. A line leaves the buffer only when its newline has arrived.*

**Decode only complete frames.** EchoReactor copies bytes and never decodes them. A server that needs the text must turn bytes into characters with an explicit charset, and only for complete lines. In UTF-8 a character takes up to 4 bytes, so a read can end in the middle of one: `é` is the 2 bytes `0xC3 0xA9`, and a read that ends after `0xC3` holds half a character. Decoding each read on its own, as `new String(buffer.array(), ...)` does, turns the halves into replacement characters, and without a charset argument it uses the JVM's default charset, UTF-8 since Java 18 but changeable at startup. Splitting on the newline first is safe, because the byte `0x0A` never occurs inside a multi-byte UTF-8 character; decode each finished line with `StandardCharsets.UTF_8`.

**Length-prefixed frames.** Line framing needs a delimiter that never occurs inside a message. Binary protocols put the length first instead: each frame is a 4-byte length followed by that many bytes. Only the framing loop changes. After `flip()`, while at least 4 bytes remain, the server reads the length with `getInt(position())`, which does not move the position. If the length plus 4 bytes are present it takes the frame; otherwise it stops and waits for more. Check that the length is at least 0 and at most a fixed maximum before allocating anything, since a corrupt or hostile header can claim close to 2 GB or be negative.

<Quiz id="q3" />

## Partial writes and OP_WRITE {#op-write}

Writing has the mirror image of the framing problem. In non-blocking mode `write` copies only what fits into the socket's send buffer and returns the count, so when the client or the network is slow it takes part of the data or none of it. The rest must be kept and written when the socket has room again, and interest in `OP_WRITE` asks the selector to say when that is.

Why not register every client for `OP_WRITE` from the start? Because a socket's send buffer is nearly always empty, so the channel is nearly always writable. A selector watching `OP_WRITE` on an idle connection reports it ready on every call, so `select()` returns at once and the loop spins with nothing to do, polling like the first program. The rule is to watch `OP_WRITE` only while output is waiting.

```java id="reactor-write"
    void write(SelectionKey key) throws IOException {
        Connection c = (Connection) key.attachment();
        ((SocketChannel) key.channel()).write(c.out);
        if (c.out.hasRemaining()) {                     // the socket took only part
            if (!c.waitedForWrite) {
                c.waitedForWrite = true;
                connectionsThatWaited++;
            }
            key.interestOps(SelectionKey.OP_WRITE);     // stop reading until it drains
        } else {
            c.out.clear();
            key.interestOps(SelectionKey.OP_READ);
        }
    }
```

EchoReactor writes optimistically. As soon as a read produces echoes, the read handler calls `write` directly, and almost always the socket takes everything. Only when bytes are left over does the key switch to `OP_WRITE`. When the selector later reports the channel writable, the loop calls `write` again, and once the output buffer is empty the key switches back to `OP_READ`. Figure 4 shows the two states.

![Two states. Reading: interest OP_READ, output empty. Draining: interest OP_WRITE, output pending. An arrow labelled "write() left bytes behind" goes from Reading to Draining, and one labelled "write() emptied the buffer" goes back. Both states lead down to Closed, key cancelled, when read() returns -1 or an IOException is thrown.](figures/write-states.svg)

*Figure 4. The interest set of one connection over its life.*

**Backpressure.** While output is waiting, the key does not watch `OP_READ`. Without that rule, a client that sends lines but never reads its echoes would make the server read without limit and pile the echoes up in memory. With the rule, the client's bytes stay in the kernel's buffers, and when those fill up, TCP's flow control stops the client from sending more, and the client's own `write` blocks or returns 0. The slow party waits, and the server's memory for the connection stays at 512 bytes. A server that must keep reading while output waits, for example to notice a cancel command, uses a bounded output queue instead and stops reading when the queue is full.

The interest set can also be changed one bit at a time. Since Java 11, `interestOpsOr(OP_WRITE)` adds a bit and `interestOpsAnd(~OP_WRITE)` clears one; EchoReactor simply sets the whole set because it watches one operation at a time.

<Quiz id="q4" />

<Quiz id="q5" />

## One client fails, the server carries on {#errors}

In a thread-per-connection server an exception ends only that connection's thread. In a reactor every connection shares one thread, so an exception that escapes a handler ends the loop and stops the server for everybody. Yet a client that goes away abruptly is routine. When it closes a socket that still has unread data, its system sends a reset, and the server's next read throws `SocketException` with the message "Connection reset". A client whose machine loses power sends nothing at all, so the server learns of it only when a write fails or an idle timeout expires (the section on [shutting down](#shutdown) shows `select(timeout)` for such periodic checks).

EchoReactor therefore catches `IOException` around the handlers of each key, records the failure, and closes that client's channel. Closing a channel cancels all of its keys. The key becomes invalid at once, so `isValid()` returns false; it goes into the cancelled-key set, and the next `select()` deregisters it. A separate call to `key.cancel()` after `close()` adds nothing. The reverse is different: `cancel()` alone stops watching the channel but leaves the connection open.

Two traps sit nearby. After a handler has closed a channel, any further use of its key, such as `interestOps(...)` or `isWritable()`, throws `CancelledKeyException`, so a loop that tests several readiness bits on one key must check `key.isValid()` between the tests. And a `catch` around the whole loop, instead of around each key, ends the server at the first reset.

The listening channel's key has no `Connection` attachment, so an exception from `accept` is rethrown and EchoReactor stops. A production server survives passing accept failures, such as running out of file descriptors, by logging them and pausing before it accepts again, and it also catches a `RuntimeException` per key, so that a bug triggered by one client's data costs only that client its connection.

<Quiz id="q6" />

## Waking the selector and shutting down {#shutdown}

A thread blocked in `select()` with only idle clients can sleep for ever. Another thread stops it with `wakeup()`. If the selector thread is inside `select()`, that call returns at once, with 0 if no channel was ready. If it is not, the next `select()` returns immediately instead, so a wakeup that arrives between two passes of the loop is not lost. Several calls to `wakeup()` between two selections count as one.

EchoReactor's `stop()` method, called from the main thread, does two things: `running = false; selector.wakeup();`. The field `running` is `volatile`, so the selector thread sees the new value ([the multithreading chapter](/introduction-to-multithreading-in-java#volatile) explains why that is needed), and the wakeup makes the loop reach its `while (running)` test even if no client ever sends another byte. The loop then closes every channel still registered, and try-with-resources closes the listening channel and the selector. Closing a selector deregisters its channels but leaves them open, which is why the explicit loop is there.

The same pair, a thread-safe hand-off followed by a wakeup, is how any other thread talks to a selector thread, because the key sets and the attachments are not thread-safe and belong to the selector thread alone. The worker results of the [reactor section](#reactor) travel this way. Registering a new channel from another thread is allowed, but the new key takes part only from the next selection, so that thread should call `wakeup()` as well.

Closing the selector from another thread also ends a blocked `select()`, but every later use of the selector then throws `ClosedSelectorException`; interrupting the selector thread ends it too and leaves the interrupt status set. The flag and the wakeup are the cleaner way to stop. A loop with periodic work, such as closing connections idle for too long, uses `select(timeout)` so that it wakes at least once per period.

<Quiz id="q7" />

## The whole server, run {#run}

The full program drives the server with four scripted clients in the same process, on the loopback address. On a real network the clients would be separate programs on other machines; here `main` plays them so that the program checks itself and exits.

- ana sends half a line, `hel`. ben then sends two lines in one write and reads both echoes, and after that ana sends the rest of her line.
- cy sends one line, reads its echo and then closes its socket with a reset instead of a normal close.
- dee writes 2,000 lines of 100 bytes each, 200,000 bytes in all, from a writer thread, and starts reading only after 300 ms.
- The server asks for an 8 KB send buffer on every accepted socket, and dee asks for an 8 KB receive buffer, so that the echoes back up after a few kilobytes.

The clients that close normally shut down their output and then wait until the server has closed the connection, the [half-close of the TCP chapter](/socket-programming-in-java-understanding-tcp-communication#echo), so the server has counted every end of stream before `main` stops it.

<details><summary>Full program</summary>

```java title="EchoReactor.java"
import java.io.*;
import java.net.*;
import java.nio.ByteBuffer;
import java.nio.channels.*;
import java.nio.charset.StandardCharsets;
import java.util.*;

public class EchoReactor {
    static final int BUFFER_SIZE = 256;

    static final class Connection {               // per-connection state, the key's attachment
        final int id;
        final ByteBuffer in = ByteBuffer.allocate(BUFFER_SIZE);    // bytes not yet framed
        final ByteBuffer out = ByteBuffer.allocate(BUFFER_SIZE);   // echoes not yet written
        boolean waitedForWrite;

        Connection(int id) {
            this.id = id;
        }
    }

    private final Selector selector;
    private final ServerSocketChannel server;
    private volatile boolean running = true;
    private int nextId = 1;
    private int linesEchoed, closedAtEof, connectionsThatWaited;
    private final List<String> failures = new ArrayList<>();

    EchoReactor() throws IOException {
        selector = Selector.open();
        server = ServerSocketChannel.open();
        server.bind(new InetSocketAddress(InetAddress.getLoopbackAddress(), 0));
        server.configureBlocking(false);
        server.register(selector, SelectionKey.OP_ACCEPT);
    }

    void run() {
        try (selector; server) {
            while (running) {
                selector.select();                      // sleep until a channel is ready
                Iterator<SelectionKey> it = selector.selectedKeys().iterator();
                while (it.hasNext()) {
                    SelectionKey key = it.next();
                    it.remove();                        // select() never removes it for us
                    try {
                        if (key.isAcceptable()) accept();
                        else if (key.isReadable()) read(key);
                        else if (key.isWritable()) write(key);
                    } catch (IOException e) {
                        if (!(key.attachment() instanceof Connection c)) throw e;  // the listener
                        failures.add("client " + c.id + " failed: " + e);   // this client only
                        key.channel().close();          // closing also cancels the key
                    }
                }
            }
            for (SelectionKey key : selector.keys()) key.channel().close();
        } catch (IOException e) {
            throw new UncheckedIOException(e);
        }
    }

    void accept() throws IOException {
        SocketChannel ch = server.accept();
        if (ch == null) return;                         // nobody was waiting after all
        ch.configureBlocking(false);
        ch.setOption(StandardSocketOptions.SO_SNDBUF, 8192);   // small, so writes fill up
        ch.register(selector, SelectionKey.OP_READ, new Connection(nextId++));
    }

    void read(SelectionKey key) throws IOException {
        SocketChannel ch = (SocketChannel) key.channel();
        Connection c = (Connection) key.attachment();
        if (ch.read(c.in) == -1) {                      // the client closed its side
            closedAtEof++;
            ch.close();
            return;
        }
        c.in.flip();                                    // the bytes are position..limit
        for (int i = c.in.position(); i < c.in.limit(); i++) {
            if (c.in.get(i) == '\n') {                  // a whole line ends at i
                c.out.put(c.in.slice(c.in.position(), i + 1 - c.in.position()));
                c.in.position(i + 1);
                linesEchoed++;
            }
        }
        c.in.compact();                                 // keep the unfinished line
        if (!c.in.hasRemaining()) throw new IOException("line longer than " + BUFFER_SIZE);
        c.out.flip();
        write(key);                                     // try now; most writes finish here
    }

    void write(SelectionKey key) throws IOException {
        Connection c = (Connection) key.attachment();
        ((SocketChannel) key.channel()).write(c.out);
        if (c.out.hasRemaining()) {                     // the socket took only part
            if (!c.waitedForWrite) {
                c.waitedForWrite = true;
                connectionsThatWaited++;
            }
            key.interestOps(SelectionKey.OP_WRITE);     // stop reading until it drains
        } else {
            c.out.clear();
            key.interestOps(SelectionKey.OP_READ);
        }
    }

    void stop() {                                       // called by another thread
        running = false;
        selector.wakeup();
    }

    public static void main(String[] args) throws Exception {
        EchoReactor reactor = new EchoReactor();
        int port = ((InetSocketAddress) reactor.server.getLocalAddress()).getPort();
        Thread loop = new Thread(reactor::run);
        loop.start();

        try (Client ana = new Client("ana", port); Client ben = new Client("ben", port)) {
            ana.send("hel");                            // half a line
            ben.send("a\nb\n");                         // two lines in one write
            ben.receive(2);
            ana.send("lo\n");                           // the rest of ana's line
            ana.receive(1);
        }
        try (Client cy = new Client("cy", port)) {
            cy.send("hi\n");
            cy.receive(1);
            cy.reset();
        }
        slowReader(port, 2000);

        reactor.stop();
        loop.join();
        System.out.println("server: " + (reactor.nextId - 1) + " connections, "
                + reactor.linesEchoed + " lines echoed, "
                + reactor.closedAtEof + " closed at end of stream");
        System.out.println("server: connections that waited for OP_WRITE: "
                + reactor.connectionsThatWaited);
        reactor.failures.forEach(f -> System.out.println("server: " + f));
    }

    // dee writes all its lines on one thread and starts reading only after a pause
    static void slowReader(int port, int lines) throws Exception {
        try (Socket socket = new Socket()) {
            socket.setReceiveBufferSize(8192);           // small, so the echoes back up
            socket.connect(new InetSocketAddress(InetAddress.getLoopbackAddress(), port));
            Thread writer = new Thread(() -> {
                try {
                    OutputStream out = new BufferedOutputStream(socket.getOutputStream());
                    for (int i = 0; i < lines; i++) out.write(line(i).getBytes(StandardCharsets.UTF_8));
                    out.flush();
                    socket.shutdownOutput();
                } catch (IOException e) {
                    throw new UncheckedIOException(e);
                }
            });
            writer.start();
            Thread.sleep(300);
            BufferedReader in = new BufferedReader(
                    new InputStreamReader(socket.getInputStream(), StandardCharsets.UTF_8));
            int inOrder = 0;
            for (int i = 0; i < lines; i++) {
                if ((in.readLine() + "\n").equals(line(i))) inOrder++;
            }
            while (in.read() != -1) { }                  // wait for the server's close
            writer.join();
            System.out.println("dee sent " + lines + " lines of " + line(0).length()
                    + " bytes and got " + inOrder + " back in order");
        }
    }

    static String line(int i) {                          // 100 bytes: 4 digits, 95 x's, newline
        return "%04d".formatted(i) + "x".repeat(95) + "\n";
    }

    static final class Client implements AutoCloseable {
        private final String name;
        private final Socket socket;
        private final BufferedReader in;
        private boolean reset;

        Client(String name, int port) throws IOException {
            this.name = name;
            socket = new Socket(InetAddress.getLoopbackAddress(), port);
            in = new BufferedReader(
                    new InputStreamReader(socket.getInputStream(), StandardCharsets.UTF_8));
        }

        void send(String text) throws IOException {
            socket.getOutputStream().write(text.getBytes(StandardCharsets.UTF_8));
            System.out.println(name + " sent \"" + text.replace("\n", "\\n") + "\"");
        }

        void receive(int lines) throws IOException {
            for (int i = 0; i < lines; i++) {
                System.out.println(name + " got \"" + in.readLine() + "\"");
            }
        }

        void reset() throws IOException {
            socket.setSoLinger(true, 0);                 // close() now sends a reset
            reset = true;
            System.out.println(name + " reset the connection");
        }

        @Override
        public void close() throws IOException {
            if (!reset) {
                socket.shutdownOutput();                 // "no more lines from me"
                while (in.read() != -1) { }              // wait for the server's close
            }
            socket.close();
        }
    }
}
```

</details>

```text output-of="EchoReactor"
ana sent "hel"
ben sent "a\nb\n"
ben got "a"
ben got "b"
ana sent "lo\n"
ana got "hello"
cy sent "hi\n"
cy got "hi"
cy reset the connection
dee sent 2000 lines of 100 bytes and got 2000 back in order
server: 4 connections, 2004 lines echoed, 3 closed at end of stream
server: connections that waited for OP_WRITE: 1
server: client 3 failed: java.net.SocketException: Connection reset
```

Each line confirms a section of the chapter.

- ben's two echoes arrived while ana's line was half sent. One thread served both connections, and ana's `hel` waited in her input buffer until `lo\n` completed it; her line went out in two pieces and came back as one echo, while ben's two lines went out in one write and came back as two.
- The server counted 4 connections and $1 + 2 + 1 + 2000 = 2004$ lines, and saw end of stream 3 times, once per normal close.
- cy's reset reached the server as a `SocketException` on client 3. The server closed that channel and went on to serve dee.
- Only dee's connection had to wait for `OP_WRITE`. Its 200,000 bytes of echoes were far more than the small socket buffers could hold while dee was not reading, so the server stopped reading from dee, waited for room, and still returned every line in order.

## Underneath: epoll and kqueue {#epoll}

A selector is a thin layer over the operating system's readiness interface, and every `select()` is at least one [system call](/system-calls). The JDK chooses the implementation through `SelectorProvider`: on Linux it uses **epoll**, on macOS and the BSDs **kqueue**, and Windows has an implementation of its own.

The older Unix calls `select` and `poll` take the whole list of watched descriptors on every call, so each call costs time proportional to the number of connections $n$ even when only one is ready. epoll splits the work into three calls:

- `epoll_create` makes a kernel object that holds the interest list;
- `epoll_ctl` adds, changes or removes one descriptor, once, when the program registers a channel or changes its interest;
- `epoll_wait` sleeps until some descriptors are ready and returns only those.

The network stack puts a descriptor on the epoll object's ready list when a packet arrives for it, so a wait costs time proportional to the number of ready descriptors instead of the number watched. kqueue has the same shape, with one call, `kevent`, that both changes the interest list and waits.

The mapping to Java is direct. `register` and `interestOps(int)` become `epoll_ctl` calls, which the JDK queues and applies at the start of the next selection; `select()` becomes `epoll_wait`; and the descriptors it returns become the selected-key set. Because each selection is a system call, a reactor handles every ready key before it selects again.

Java's selectors are **level-triggered**: a channel with unread data is reported ready at every selection until the data has been read. epoll and kqueue can also run edge-triggered, reporting only changes, which saves calls but obliges the program to drain every socket completely each time. Level triggering is why EchoReactor can read at most 256 bytes and leave the rest in the kernel for the next pass without losing anything.

> [!DEEPER] Going deeper
>
> `wakeup()` has to interrupt a thread that is blocked inside the kernel. The JDK registers one extra descriptor of its own with epoll or kqueue, an eventfd or a pipe, and `wakeup()` writes to it, which makes it readable and ends the wait. That is why a wakeup with no thread selecting is remembered: the descriptor stays readable until the next selection consumes it.
>
> The same machinery serves virtual threads. Since Java 21, a virtual thread that reads from a `java.net.Socket` with no data waiting does not block its carrier thread. The JDK sets the socket to non-blocking mode underneath, registers it with an internal poller built on epoll or kqueue, and parks the virtual thread; the poller unparks it when data arrives.

## Netty, and virtual threads today {#today}

Few applications write selector loops by hand. **Netty**, the networking library under gRPC for Java, Elasticsearch's transport layer and Spring WebFlux's default server, packages the pieces of this chapter. An `EventLoopGroup` holds a few event loops, each one thread with its own selector serving many channels; a new connection is handed to one loop for its whole life, so its handlers always run on the same thread and need no locks. Each channel has a `ChannelPipeline` of handlers, with framing as a decoder at the front, such as `LineBasedFrameDecoder` or `LengthFieldBasedFrameDecoder`. Buffers are pooled `ByteBuf` objects with separate reader and writer indexes, so there is no `flip()`. Writes go into an outbound queue that Netty drains with `OP_WRITE` as above, and a channel reports itself unwritable when the queue passes a high-water mark, the application's backpressure signal. On Linux Netty can also call epoll directly through its native transport.

Since Java 21 there is a second way to serve many connections with plain code: one [virtual thread](/java-virtual-threads) per connection, running [the blocking loop of the TCP chapter](/socket-programming-in-java-understanding-tcp-communication#threads). The handler of such a server is short:

```java id="virtual-serve"
    static void serve(Socket socket) {
        try (socket;
             BufferedReader in = new BufferedReader(
                     new InputStreamReader(socket.getInputStream(), StandardCharsets.UTF_8));
             OutputStream out = socket.getOutputStream()) {
            String line;
            while ((line = in.readLine()) != null) {    // parks this virtual thread
                out.write((line + "\n").getBytes(StandardCharsets.UTF_8));  // parks if slow
            }
        } catch (IOException e) {
            System.out.println("connection failed: " + e);  // only this client is lost
        }
    }
```

<details><summary>Full program and output</summary>

```java title="VirtualEcho.java"
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.*;

public class VirtualEcho {
    public static void main(String[] args) throws Exception {
        ServerSocket server = new ServerSocket(0, 50, InetAddress.getLoopbackAddress());
        try (ExecutorService connections = Executors.newVirtualThreadPerTaskExecutor()) {
            Thread acceptor = Thread.ofVirtual().start(() -> acceptLoop(server, connections));
            int port = server.getLocalPort();
            try (Client ana = new Client("ana", port); Client ben = new Client("ben", port)) {
                ana.send("hel");
                ben.send("a\nb\n");
                ben.receive(2);
                ana.send("lo\n");
                ana.receive(1);
            }
            server.close();                             // accept() fails, the acceptor ends
            acceptor.join();
        }                                               // close() waits for every connection
    }

    static void acceptLoop(ServerSocket server, ExecutorService connections) {
        try {
            while (true) {
                Socket socket = server.accept();
                connections.submit(() -> serve(socket));    // one virtual thread each
            }
        } catch (IOException e) {
            if (!server.isClosed()) throw new UncheckedIOException(e);
        }
    }

    static void serve(Socket socket) {
        try (socket;
             BufferedReader in = new BufferedReader(
                     new InputStreamReader(socket.getInputStream(), StandardCharsets.UTF_8));
             OutputStream out = socket.getOutputStream()) {
            String line;
            while ((line = in.readLine()) != null) {    // parks this virtual thread
                out.write((line + "\n").getBytes(StandardCharsets.UTF_8));  // parks if slow
            }
        } catch (IOException e) {
            System.out.println("connection failed: " + e);  // only this client is lost
        }
    }

    static final class Client implements AutoCloseable {
        private final String name;
        private final Socket socket;
        private final BufferedReader in;

        Client(String name, int port) throws IOException {
            this.name = name;
            socket = new Socket(InetAddress.getLoopbackAddress(), port);
            in = new BufferedReader(
                    new InputStreamReader(socket.getInputStream(), StandardCharsets.UTF_8));
        }

        void send(String text) throws IOException {
            socket.getOutputStream().write(text.getBytes(StandardCharsets.UTF_8));
            System.out.println(name + " sent \"" + text.replace("\n", "\\n") + "\"");
        }

        void receive(int lines) throws IOException {
            for (int i = 0; i < lines; i++) {
                System.out.println(name + " got \"" + in.readLine() + "\"");
            }
        }

        @Override
        public void close() throws IOException {
            socket.shutdownOutput();                     // "no more lines from me"
            while (in.read() != -1) { }                  // wait for the server's close
            socket.close();
        }
    }
}
```

```text output-of="VirtualEcho"
ana sent "hel"
ben sent "a\nb\n"
ben got "a"
ben got "b"
ana sent "lo\n"
ana got "hello"
```

</details>

Run with the same ana and ben exchange, this server prints the same six lines as the reactor. When `readLine` finds no data, the virtual thread parks and the JDK's poller watches the socket, so the readiness machinery of this chapter is still at work inside the JDK. Framing is `readLine` again, partial writes hide inside a blocking `write`, backpressure comes free because a thread blocked in `write` is not reading, and an exception ends only its own connection's thread.

So why write a selector loop today? Four reasons remain.

- **Memory per idle connection.** EchoReactor's idle connection costs a key and 512 bytes of buffers. A parked virtual thread keeps its stack frames on the heap, and its `BufferedReader` and the decoder under it hold buffers of their own, tens of kilobytes in all with the default sizes. That matters for a million mostly idle connections, hardly for a few thousand.
- **Coordination across connections.** A chat broadcast, a game tick or a proxy copying bytes between two sockets acts on many connections at once. A reactor's single thread sees all of them without locks.
- **Frameworks.** Netty, Vert.x and the reactive stacks are built on selectors, and their users get a reactor without writing one.
- **Control.** A reactor decides exactly when to read and write and how large each buffer is.

For a new service whose requests do blocking work, such as a database query, a virtual thread per connection gives most of a reactor's scalability with the code of the TCP chapter, and it is now the usual choice. So the interview question "reactor or thread per connection?" has a two-part answer: a reactor for many mostly idle connections, where memory or coordination across connections dominates, and thread per connection, now on virtual threads, for requests that do blocking work, where simple sequential code matters more.

<Quiz id="q8" />

## A last exercise: from echo to chat {#exercise}

Turn EchoReactor into a chat server: every complete line from one client goes to every other connected client. What has to change in the write path, and what should happen when one receiver reads slowly?

> [!SOLUTION] Show solution
>
> 1. Output no longer comes only from the connection's own input, so one fixed output buffer per connection is not enough. Give each connection a queue of `ByteBuffer`s to send, and append a line from ana to the queues of all the other connections.
> 2. For each receiver whose queue was empty, try to write at once. If bytes are left, add `OP_WRITE` to its interest set with `interestOpsOr(OP_WRITE)`; the write handler drains the queue and clears the bit with `interestOpsAnd(~OP_WRITE)` when the queue is empty. Do not rewind one shared buffer for each receiver: a partial write to one receiver leaves the position in the middle of the line. Give each receiver its own view of the bytes with `duplicate()`, or its own copy.
> 3. Backpressure changes. Stopping the sender's reads whenever any receiver is behind would let one slow receiver stall the whole room. Give each queue a limit instead, and when a receiver's queue is full, either disconnect that receiver, which is what most chat servers do, or drop messages for it. A queue must never grow without bound.
> 4. A receiver can be closed earlier in the same pass of the loop, for example because its own read failed. Skip any receiver whose key is no longer valid, and catch write failures per receiver so that one broken receiver does not stop the broadcast to the others.
