---
title: "TCP Sockets in Java: Echo Server, Chat and File Transfer"
slug: "socket-programming-in-java-understanding-tcp-communication"
date: "2026-08-06T03:50:20.932Z"
updated: "2026-12-14"
description: "TCP gives a Java program a reliable, ordered byte stream between two sockets. This chapter builds an echo server, a chat server and a file transfer on ServerSocket and Socket, and covers framing, timeouts, dead peers, Nagle's algorithm, flow control, virtual threads and TLS."
tags: [java, networking, tcp, sockets, serversocket, framing, timeouts, keepalive, nagle, virtual-threads, tls]
series: "Java"
series_order: 75
teaches: [serversocket-accept, socket-streams, thread-per-connection, line-based-framing, message-boundaries-in-byte-streams, length-prefixed-framing-data-streams, connect-and-read-timeouts, dead-peer-detection-keepalive, tcp-nodelay-nagle, tls-sslsocket, virtual-threads-for-servers, flow-control-backpressure]
mentions: [socket-address-ip-port, binding-loopback-vs-wildcard, three-way-handshake, half-close, udp-vs-tcp, charset-explicit-encoding, data-streams, try-with-resources, virtual-thread-executor, virtual-threads, synchronized-vs-concurrent-collections, end-to-end-integrity-hash, virtual-threads-vs-selectors]
prerequisites: [socket-address-ip-port, datagramsocket-and-datagrampacket, java-thread-creation, virtual-threads, data-streams, try-with-resources]
merged_from: [socket-programming-in-java-understanding-tcp-communication]
---

In the UDP chapter every send was one datagram that could be lost, duplicated or reordered, so the programs numbered and acknowledged their own messages. TCP gives a program a **connection** instead: a reliable, ordered stream of bytes in each direction between two sockets. Java exposes it with two classes. A `ServerSocket` waits for clients, and a `Socket` is one end of an established connection.

This chapter builds three programs on TCP: an echo server, a chat server and a file transfer. On the way it covers three properties of TCP that every application has to handle: TCP keeps no message boundaries, it does not notice a peer that silently disappears, and it makes a fast writer wait for a slow reader. Every example is one program. The server binds to the loopback address with port 0, scripted clients run in the same program, and everything is closed before the program exits. On a real network the server and its clients are separate programs on different machines, and only the address changes.

**Prerequisites:** [UDP sockets in Java](/socket-programming-in-java-understanding-udp-communication) for ports, loopback and port 0, [TCP](/introduction-to-tcp-transmission-control-protocol) for the handshake and connection teardown, [Java threads](/introduction-to-multithreading-in-java) and [virtual threads](/java-virtual-threads), and [classic I/O](/traditional-java-io) for readers, writers and Data streams.

## Listening sockets and connected sockets {#accept}

A TCP server uses two kinds of socket. A **listening socket**, a `ServerSocket`, is bound to a local address and port and only waits for clients. Each time a client connects, the server gets a new **connected socket**, a `Socket`, for that one conversation, and the listening socket goes on waiting for the next client.

A connection is set up in four steps:

1. The server calls `new ServerSocket(0, 50, loopback)`. This binds the socket to the loopback address and to a free port that the operating system picks (port 0 asks for one), and starts listening. The second argument is the **backlog**, the length of the queue of connections that are complete but not yet accepted. It is a hint that the operating system may round or cap, and a constructor without it uses 50.
2. A client calls `new Socket(host, port)`. The constructor returns once the three-way handshake has completed. The client's own port is an ephemeral port that the operating system chooses.
3. The server's kernel completes the handshake without any help from the server program and puts the new connection in the listener's queue.
4. The server calls `accept()`, which blocks until the queue holds a connection, removes it and returns a new `Socket` for it.

Every connected socket on the server has the listener's local port. What tells two connections apart is the **4-tuple** of local address, local port, remote address and remote port, as [the UDP chapter](/socket-programming-in-java-understanding-udp-communication#sockets) introduced it. Two clients on the same machine have the same remote address but different ephemeral ports. In Figure 1 the listener is on port 5000, and the clients connect from ports 50001 and 50002. Both connected sockets have local port 5000, and their 4-tuples differ in the last field.

![The server machine holds a listening socket on port 5000 with its accept queue, and two connected sockets created by accept. The first connected socket has the 4-tuple local port 5000, remote port 50001, matching client A, and the second has local port 5000, remote port 50002, matching client B. Arrows show a new connection entering the queue and accept taking it out.](figures/connection.svg)

*Figure 1. One listening socket, two connected sockets. All three use local port 5000; the remote port tells the connections apart.*

The address the listener binds to decides who can reach it, as in the UDP chapter. A socket bound to the [loopback address](/socket-programming-in-java-understanding-udp-communication#binding) accepts connections only from programs on the same machine. The constructor `new ServerSocket(port)` binds to the wildcard address, which means every network interface of the machine.

## An echo server {#echo}

The first server sends back every line that a client sends. It has the parts that every blocking TCP server has: an accept loop, a handler for each connection, and the socket's byte streams wrapped for text. This is the server side of the program:

```java id="echo-key"
    static void acceptLoop(ServerSocket listener) {
        try {
            while (true) {
                Socket connection = listener.accept();
                new Thread(() -> serve(connection)).start();
            }
        } catch (IOException e) {      // main closed the listener
            System.out.println("accept loop ended: " + e.getMessage());
        }
    }

    static void serve(Socket connection) {
        try (connection;
             BufferedReader in = new BufferedReader(new InputStreamReader(
                     connection.getInputStream(), StandardCharsets.UTF_8));
             Writer out = new BufferedWriter(new OutputStreamWriter(
                     connection.getOutputStream(), StandardCharsets.UTF_8))) {
            for (String line = in.readLine(); line != null; line = in.readLine()) {
                out.write("echo: " + line + "\n");
                out.flush();
            }
            out.write("server: end of stream, closing\n");   // readLine gave null
        } catch (IOException e) {
            System.out.println("connection failed: " + e.getMessage());
        }
    }
```

The accept loop hands each connection to a new thread and goes straight back to `accept`. When `main` closes the listener, the blocked `accept` throws a `SocketException` with the message "Socket closed", and the loop ends.

`getInputStream()` and `getOutputStream()` give byte streams. The handler wraps them in a reader and a writer and names the charset. Java 18 made UTF-8 the default charset, but the charset is part of the protocol, and both ends must use the same one whatever their defaults are. The `try (connection; ...)` header closes the socket on every path, including an exception.

Two details decide whether this server works at all:

- **Flush after each reply.** A `BufferedWriter` collects characters until its buffer is full. Without `flush()`, the reply stays in the server's memory while the client waits for it, and both sides wait forever. Closing the writer flushes it too, which is how the last line is sent.
- **Use a writer that reports errors.** `PrintWriter` is popular for sockets, but its methods never throw `IOException`. A failed write only sets a flag that `checkError()` reports, so a server that writes to a dead client with `PrintWriter` and never calls `checkError()` does not find out. `BufferedWriter` throws, and the handler's `catch` sees the failure. The exception comes on a later write. A write only copies bytes into the local send buffer, so the first write after the peer has closed usually succeeds; the peer's TCP answers it with a reset, and the next write throws.

What `readLine()` does at the end of a conversation depends on how the conversation ended. It returns `null` when the peer has closed its sending direction in the normal way, by sending a FIN segment. It throws an `IOException` with a message such as "Connection reset" when the peer's TCP aborted the connection with a reset (RST). If the peer simply vanished, for example because its machine lost power, nothing arrives at all and `readLine()` waits forever; the section on [timeouts](#timeouts) deals with that case.

The client in this program sends three lines, calls `socket.shutdownOutput()` and then reads until the end of the stream:

```text id="echo-out" output-of="EchoServer"
echo: red
echo: green
echo: blue
server: end of stream, closing
accept loop ended: Socket closed
```

`shutdownOutput()` is a **half-close**. It sends a FIN, so the server's `readLine()` returns `null` after the three lines, but the client can still read. The server writes its last line, closes its socket, and the client's next `readLine()` returns `null`. `close()` would end both directions at once, and a socket closed while unread data is still in its receive buffer sends a reset instead of a FIN, which the peer sees as "Connection reset". The FIN exchange itself is drawn in [the TCP chapter](/introduction-to-tcp-transmission-control-protocol).

<details><summary>Full program</summary>

```java title="EchoServer.java"
import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Writer;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.List;

public class EchoServer {
    public static void main(String[] args) throws Exception {
        InetAddress loopback = InetAddress.getLoopbackAddress();
        ServerSocket listener = new ServerSocket(0, 50, loopback);   // port 0: any free port
        Thread acceptor = new Thread(() -> acceptLoop(listener));
        acceptor.start();
        try {
            runClient(loopback, listener.getLocalPort());
        } finally {
            listener.close();      // accept() now throws and the loop ends
            acceptor.join();
        }
    }

    static void acceptLoop(ServerSocket listener) {
        try {
            while (true) {
                Socket connection = listener.accept();
                new Thread(() -> serve(connection)).start();
            }
        } catch (IOException e) {      // main closed the listener
            System.out.println("accept loop ended: " + e.getMessage());
        }
    }

    static void serve(Socket connection) {
        try (connection;
             BufferedReader in = new BufferedReader(new InputStreamReader(
                     connection.getInputStream(), StandardCharsets.UTF_8));
             Writer out = new BufferedWriter(new OutputStreamWriter(
                     connection.getOutputStream(), StandardCharsets.UTF_8))) {
            for (String line = in.readLine(); line != null; line = in.readLine()) {
                out.write("echo: " + line + "\n");
                out.flush();
            }
            out.write("server: end of stream, closing\n");   // readLine gave null
        } catch (IOException e) {
            System.out.println("connection failed: " + e.getMessage());
        }
    }

    static void runClient(InetAddress host, int port) throws IOException {
        try (Socket socket = new Socket(host, port);
             BufferedReader in = new BufferedReader(new InputStreamReader(
                     socket.getInputStream(), StandardCharsets.UTF_8));
             Writer out = new BufferedWriter(new OutputStreamWriter(
                     socket.getOutputStream(), StandardCharsets.UTF_8))) {
            for (String word : List.of("red", "green", "blue")) {
                out.write(word + "\n");
            }
            out.flush();
            socket.shutdownOutput();   // half-close: no more data from this side
            String reply;
            while ((reply = in.readLine()) != null) {
                System.out.println(reply);
            }
        }
    }
}
```

</details>

<Quiz id="q1" />

## One thread per connection {#threads}

A handler spends most of its life blocked in `readLine()`, waiting for its client. The accept loop must not wait with it, or the second client would not be accepted until the first one left. So the echo server gives every connection its own thread, the classic **thread-per-connection** design.

With platform threads this design has a cost. Every platform thread is an operating-system thread with its own stack, and on 64-bit Linux the JVM reserves 1 MB of address space for each stack by default. Ten thousand mostly idle connections mean ten thousand kernel threads for the scheduler to manage. A fixed thread pool caps the number of threads, but it also caps the number of conversations: with a pool of 100 threads, the 101st client waits in the pool's queue even when all 100 handlers are idle, each blocked on a client that has nothing to say.

[Virtual threads](/java-virtual-threads), final since Java 21, remove this trade-off. When a virtual thread blocks on a socket read, the JDK [parks it and frees its carrier thread](/java-virtual-threads#carriers) for other virtual threads, so a blocked handler costs a small heap object instead of a kernel thread. The handler code does not change; only the way the threads are created does:

```java id="many-key"
        try (ServerSocket listener = new ServerSocket(0, CLIENTS, loopback);
             ExecutorService handlers = Executors.newVirtualThreadPerTaskExecutor()) {
            Thread acceptor = Thread.ofVirtual().start(() -> {
                while (true) {
                    try {
                        Socket connection = listener.accept();
                        serverPorts.add(connection.getLocalPort());
                        clientPorts.add(connection.getPort());
                        handlers.submit(() -> serve(connection));
                    } catch (IOException e) {
                        return;                     // the listener was closed
                    }
                }
            });
```

The program starts 200 clients at once, each on its own virtual thread, and each sends a number and expects its square back. All 200 replies are correct. The server records the local and remote port of every accepted socket: it sees a single local port, the listener's, and 200 different client ports, which is the 4-tuple rule from Figure 1.

<details><summary>Full program</summary>

```java title="ManyClients.java"
import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Writer;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;

public class ManyClients {
    static final int CLIENTS = 200;

    public static void main(String[] args) throws Exception {
        InetAddress loopback = InetAddress.getLoopbackAddress();
        Set<Integer> clientPorts = ConcurrentHashMap.newKeySet();
        Set<Integer> serverPorts = ConcurrentHashMap.newKeySet();
        try (ServerSocket listener = new ServerSocket(0, CLIENTS, loopback);
             ExecutorService handlers = Executors.newVirtualThreadPerTaskExecutor()) {
            Thread acceptor = Thread.ofVirtual().start(() -> {
                while (true) {
                    try {
                        Socket connection = listener.accept();
                        serverPorts.add(connection.getLocalPort());
                        clientPorts.add(connection.getPort());
                        handlers.submit(() -> serve(connection));
                    } catch (IOException e) {
                        return;                     // the listener was closed
                    }
                }
            });
            List<Future<Boolean>> answers = new ArrayList<>();
            try (ExecutorService clients = Executors.newVirtualThreadPerTaskExecutor()) {
                for (int id = 0; id < CLIENTS; id++) {
                    int request = id;
                    answers.add(clients.submit(() -> ask(loopback, listener.getLocalPort(), request)));
                }
            }   // close() waits until every client task has finished
            int correct = 0;
            for (Future<Boolean> answer : answers) {
                if (answer.get()) {
                    correct++;
                }
            }
            listener.close();
            acceptor.join();
            System.out.println(CLIENTS + " clients, " + correct + " correct replies");
            System.out.println("server-side local ports in use: " + serverPorts.size()
                    + " (the listener's: " + serverPorts.contains(listener.getLocalPort()) + ")");
            System.out.println("distinct client ports: " + clientPorts.size());
        }
    }

    static void serve(Socket connection) {
        try (connection;
             BufferedReader in = new BufferedReader(new InputStreamReader(
                     connection.getInputStream(), StandardCharsets.UTF_8));
             Writer out = new BufferedWriter(new OutputStreamWriter(
                     connection.getOutputStream(), StandardCharsets.UTF_8))) {
            String line;
            while ((line = in.readLine()) != null) {
                int n = Integer.parseInt(line);
                out.write(n * n + "\n");
                out.flush();
            }
        } catch (IOException e) {
            System.out.println("connection failed: " + e.getMessage());
        }
    }

    static boolean ask(InetAddress host, int port, int n) throws IOException {
        try (Socket socket = new Socket(host, port);
             BufferedReader in = new BufferedReader(new InputStreamReader(
                     socket.getInputStream(), StandardCharsets.UTF_8));
             Writer out = new BufferedWriter(new OutputStreamWriter(
                     socket.getOutputStream(), StandardCharsets.UTF_8))) {
            out.write(n + "\n");
            out.flush();
            return Integer.parseInt(in.readLine()) == n * n;
        }
    }
}
```

```text id="many-out" output-of="ManyClients"
200 clients, 200 correct replies
server-side local ports in use: 1 (the listener's: true)
distinct client ports: 200
```

</details>

There are three ways to serve many connections in Java, and interviewers like to ask how they compare. Thread-per-connection on platform threads is the simplest code and works well up to a few thousand connections. A selector loop with non-blocking channels serves tens of thousands of connections on a handful of threads, but the code becomes a state machine, as [the selector chapter](/java-nio-selectors#reactor) shows. Thread-per-connection on virtual threads keeps the simple blocking code and scales like the selector loop for I/O-bound servers. It does not help a server whose handlers are busy computing, because such a server is limited by its processor cores. The selector chapter weighs [a reactor against virtual threads](/java-nio-selectors#today) in more detail.

<Quiz id="q2" />

## Message boundaries in a byte stream {#framing}

TCP delivers bytes reliably and in order, but it keeps no record of how they were written. If a client writes "red", "green" and "blue" in three calls, the server may receive all 12 bytes in one read, or "redgr" in one read and "eenblue" in the next. A single large write can also arrive in many reads. TCP cuts the stream into segments to suit the network and the receiver's buffer, and a read returns whatever has arrived so far, as Figure 2 shows. UDP was different: one `send` was one datagram, and one `receive` returned exactly that datagram.

![Top: the application writes red, green and blue in three calls. Middle: TCP carries one stream of 12 bytes with no marks between the words. Bottom left: the receiver may get all 12 bytes in one read, or redgr and then eenblue in two reads. Bottom right: with length prefixes the stream holds 4 bytes of length 3, then red, 4 bytes of length 5, then green, 4 bytes of length 4, then blue, 24 bytes in all, and the reader can find every message again.](figures/byte-stream.svg)

*Figure 2. Writes are not messages. A length prefix puts the boundaries into the stream itself.*

The program for this section makes the first case happen. It writes the three words with no framing, waits a moment and reads once: the single read returns all 12 bytes, "redgreenblue". An application therefore has to put the boundaries into the bytes itself. This is called **framing**, and there are two common ways to do it.

**Line-based framing** ends every message with a delimiter, usually a newline, and reads with `readLine()`. The echo server and the chat server below use it. It is simple and readable in a terminal, but a message cannot contain the delimiter unless the protocol escapes it. `readLine()` also has no length limit, so a client that sends gigabytes without a newline makes the server buffer all of it. Production servers cap the line length.

**Length-prefixed framing** sends the length of each message first, as a fixed-size number, and then the message bytes. The reader learns the size before the body, and the body may contain any bytes, which makes the method suitable for binary data. With `DataOutputStream` and `DataInputStream` the code is short:

```java id="framing-key"
    static void writeFrame(DataOutputStream out, String message) throws IOException {
        byte[] body = message.getBytes(StandardCharsets.UTF_8);
        out.writeInt(body.length);                // 4-byte big-endian length
        out.write(body);
    }

    static String readFrame(DataInputStream in) throws IOException {
        int length = in.readInt();                // EOFException if the stream ends here
        if (length < 0 || length > MAX_FRAME) {
            throw new IOException("bad frame length " + length);
        }
        byte[] body = new byte[length];
        in.readFully(body);                       // loops until all length bytes are in
        return new String(body, StandardCharsets.UTF_8);
    }
```

```text id="framing-out" output-of="Framing"
one read returned 12 bytes: redgreenblue
sent 24 bytes in 3 frames
frame: red
frame: green
frame: blue
```

Three words of 3, 5 and 4 bytes with a 4-byte prefix each take $12 + 3 \times 4 = 24$ bytes, and the reader recovers each word. Three rules from this code are worth remembering:

- **Count bytes.** The prefix is the length of the encoded bytes. "café" has 4 characters but 5 bytes in UTF-8, because "é" takes two.
- **Read fully.** `read(buffer)` may return fewer bytes than asked for, as the first read above shows from the other side. `readFully` keeps reading until the whole body is in, and throws `EOFException` if the stream ends first.
- **Check the length before allocating.** A buggy or hostile peer can send a negative length or one near two billion. The reader rejects anything outside the limits of its protocol, here 1 MiB.

`DataOutputStream.writeUTF` is a ready-made length-prefixed string: a 2-byte length and then the characters in a modified form of UTF-8. Its 2-byte length limits a string to 65,535 encoded bytes, which is enough for a file name and too little for a file.

<details><summary>Full program</summary>

```java title="Framing.java"
import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.List;

public class Framing {
    static final int MAX_FRAME = 1 << 20;     // refuse frames over 1 MiB

    public static void main(String[] args) throws Exception {
        InetAddress loopback = InetAddress.getLoopbackAddress();
        try (ServerSocket listener = new ServerSocket(0, 50, loopback);
             Socket client = new Socket(loopback, listener.getLocalPort());
             Socket server = listener.accept()) {
            // Three writes with no framing.
            OutputStream raw = client.getOutputStream();
            for (String word : List.of("red", "green", "blue")) {
                raw.write(word.getBytes(StandardCharsets.UTF_8));
            }
            Thread.sleep(200);                    // give all the bytes time to arrive
            byte[] buffer = new byte[1024];
            int n = server.getInputStream().read(buffer);
            System.out.println("one read returned " + n + " bytes: "
                    + new String(buffer, 0, n, StandardCharsets.UTF_8));

            // The same three messages, each with a length prefix.
            DataOutputStream out = new DataOutputStream(
                    new BufferedOutputStream(client.getOutputStream()));
            for (String word : List.of("red", "green", "blue")) {
                writeFrame(out, word);
            }
            out.flush();
            System.out.println("sent " + out.size() + " bytes in 3 frames");
            DataInputStream in = new DataInputStream(
                    new BufferedInputStream(server.getInputStream()));
            for (int i = 0; i < 3; i++) {
                System.out.println("frame: " + readFrame(in));
            }
        }
    }

    static void writeFrame(DataOutputStream out, String message) throws IOException {
        byte[] body = message.getBytes(StandardCharsets.UTF_8);
        out.writeInt(body.length);                // 4-byte big-endian length
        out.write(body);
    }

    static String readFrame(DataInputStream in) throws IOException {
        int length = in.readInt();                // EOFException if the stream ends here
        if (length < 0 || length > MAX_FRAME) {
            throw new IOException("bad frame length " + length);
        }
        byte[] body = new byte[length];
        in.readFully(body);                       // loops until all length bytes are in
        return new String(body, StandardCharsets.UTF_8);
    }
}
```

</details>

This program connects and accepts on one thread, with no server thread at all. That works because the kernel finishes the handshake on its own and parks the connection in the queue until `accept` collects it.

<Quiz id="q3" />

## Timeouts and dead peers {#timeouts}

Every blocking socket call can wait forever unless the program sets a limit. There are three situations to handle: a connection attempt that gets no answer, a read that gets no data, and a peer that has disappeared without a word.

**Connect.** When the target machine is up but nothing listens on the port, its kernel answers the SYN with a reset, and `connect` fails at once with a `ConnectException` whose message says "Connection refused". When the SYN gets no answer at all, because the machine is down, a firewall drops the packet, or the listener's queue is full, the client's kernel resends the SYN with doubling intervals. With Linux defaults it gives up after about two minutes (131 seconds on current kernels, 127 on older ones). `new Socket(host, port)` has no timeout of its own. To bound the wait, create an unconnected socket and call `socket.connect(address, 3000)` with a timeout in milliseconds; a `SocketTimeoutException` then reports the failure.

**Read.** `socket.setSoTimeout(200)` makes every blocking read on that socket wait at most 200 ms and then throw `SocketTimeoutException`. The socket stays open and usable. In a request-and-reply protocol a timeout leaves a trap behind: the late reply may still arrive, and the next read takes it as the reply to the next request. After a read timeout, either close the connection or tag every request with an identifier that the reply repeats, as the [UDP echo client](/socket-programming-in-java-understanding-udp-communication#retries) did.

**Dead peers.** A peer whose process exits, even by crashing, is noticed quickly, because its kernel closes the socket and sends a FIN or a reset. A machine that loses power, a pulled cable, or a NAT router that has dropped the connection's mapping sends nothing. A reader without a timeout then waits forever, and a writer finds out only when TCP's retransmissions give up, many minutes later. There are two remedies.

- **TCP keepalive.** With `socket.setKeepAlive(true)`, the kernel sends a probe after the connection has been idle for a while and declares the connection dead when several probes go unanswered. Keepalive is off by default. On Linux the defaults are 2 hours of idle time and then 9 probes 75 seconds apart, so a dead peer is detected after $7200 + 9 \times 75 = 7875$ seconds, more than two hours. Since Java 11, `ExtendedSocketOptions` sets the three values per socket: an idle time of 60 s and 5 probes 10 s apart detect the loss after $60 + 5 \times 10 = 110$ seconds.
- **Application heartbeats.** The protocol itself carries a small message such as `PING` every few seconds, like the [keep-alive of the UDP chat](/socket-programming-in-java-understanding-udp-communication#keepalive), and the receiver sets a read timeout of about three heartbeat intervals. Heartbeats also pass through proxies, and they detect a peer whose process hangs while its kernel still answers keepalive probes.

The program for this section shows each case on the loopback address. A connection to a closed port is refused at once. A listener with a backlog of 1 that never calls `accept` fills its queue, after which the next connect, with a 300 ms timeout, fails with "Connect timed out". A client whose peer never writes gets "Read timed out" after 200 ms, and its socket is still open. In the heartbeat test the client sends `PING` every 100 ms five times and then goes quiet without closing, as a machine that lost power would. The server, with a 300 ms read timeout, counts 5 heartbeats and then declares the peer dead. The last lines show that keepalive, `TCP_NODELAY` and the read timeout are all off by default.

<details><summary>Full program</summary>

```java title="Timeouts.java"
import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.ConnectException;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.net.SocketTimeoutException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import jdk.net.ExtendedSocketOptions;

public class Timeouts {
    public static void main(String[] args) throws Exception {
        InetAddress loopback = InetAddress.getLoopbackAddress();
        refused(loopback);
        connectTimeout(loopback);
        readTimeout(loopback);
        heartbeat(loopback);
        keepAlive();
    }

    // Nothing listens on the port: the kernel answers the SYN with a reset.
    static void refused(InetAddress loopback) throws IOException {
        int closedPort;
        try (ServerSocket probe = new ServerSocket(0, 1, loopback)) {
            closedPort = probe.getLocalPort();
        }
        try (Socket socket = new Socket()) {
            socket.connect(new InetSocketAddress(loopback, closedPort), 1000);
        } catch (ConnectException e) {
            System.out.println("closed port: " + e.getMessage());
        }
    }

    // A listener that never accepts: once its queue is full, SYNs get no answer.
    static void connectTimeout(InetAddress loopback) throws IOException {
        List<Socket> queued = new ArrayList<>();
        try (ServerSocket busy = new ServerSocket(0, 1, loopback)) {
            for (int i = 0; i < 10; i++) {
                Socket socket = new Socket();
                queued.add(socket);
                socket.connect(new InetSocketAddress(loopback, busy.getLocalPort()), 300);
            }
            System.out.println("queue never filled");
        } catch (SocketTimeoutException e) {
            System.out.println("full queue: " + e.getMessage());
        } finally {
            for (Socket socket : queued) {
                socket.close();
            }
        }
    }

    // The peer accepts and then says nothing.
    static void readTimeout(InetAddress loopback) throws IOException {
        try (ServerSocket listener = new ServerSocket(0, 50, loopback);
             Socket client = new Socket(loopback, listener.getLocalPort());
             Socket silent = listener.accept()) {
            client.setSoTimeout(200);
            try {
                client.getInputStream().read();
            } catch (SocketTimeoutException e) {
                System.out.println("silent peer: " + e.getMessage()
                        + ", socket still open: " + !client.isClosed());
            }
        }
    }

    // The client sends PING every 100 ms five times, then goes quiet without closing,
    // like a machine that lost power. The server allows 300 ms of silence.
    static void heartbeat(InetAddress loopback) throws Exception {
        try (ServerSocket listener = new ServerSocket(0, 50, loopback);
             Socket client = new Socket(loopback, listener.getLocalPort());
             Socket server = listener.accept()) {
            Thread heart = new Thread(() -> {
                try {
                    OutputStream out = client.getOutputStream();
                    for (int i = 0; i < 5; i++) {
                        out.write("PING\n".getBytes(StandardCharsets.UTF_8));
                        Thread.sleep(100);
                    }
                } catch (IOException | InterruptedException e) {
                    System.out.println("heartbeat stopped: " + e);
                }
            });
            heart.start();
            server.setSoTimeout(300);
            BufferedReader in = new BufferedReader(new InputStreamReader(
                    server.getInputStream(), StandardCharsets.UTF_8));
            int beats = 0;
            try {
                while (in.readLine() != null) {
                    beats++;
                }
                System.out.println("peer closed the connection");
            } catch (SocketTimeoutException e) {
                System.out.println(beats + " heartbeats, then 300 ms of silence: peer presumed dead");
            }
            heart.join();
        }
    }

    // TCP keepalive: off by default; the idle time and probe counts are per socket since Java 11.
    static void keepAlive() throws IOException {
        try (Socket socket = new Socket()) {
            System.out.println("defaults: keepalive " + socket.getKeepAlive()
                    + ", nodelay " + socket.getTcpNoDelay() + ", read timeout " + socket.getSoTimeout());
            socket.setKeepAlive(true);
            socket.setOption(ExtendedSocketOptions.TCP_KEEPIDLE, 60);
            socket.setOption(ExtendedSocketOptions.TCP_KEEPINTERVAL, 10);
            socket.setOption(ExtendedSocketOptions.TCP_KEEPCOUNT, 5);
            System.out.println("keepalive " + socket.getKeepAlive()
                    + ": idle " + socket.getOption(ExtendedSocketOptions.TCP_KEEPIDLE) + " s, "
                    + socket.getOption(ExtendedSocketOptions.TCP_KEEPCOUNT) + " probes "
                    + socket.getOption(ExtendedSocketOptions.TCP_KEEPINTERVAL) + " s apart");
        }
    }
}
```

```text id="timeouts-out" output-of="Timeouts"
closed port: Connection refused (connect failed)
full queue: Connect timed out
silent peer: Read timed out, socket still open: true
5 heartbeats, then 300 ms of silence: peer presumed dead
defaults: keepalive false, nodelay false, read timeout 0
keepalive true: idle 60 s, 5 probes 10 s apart
```

</details>

> [!DEEPER] Going deeper
> A read timeout of 0 means "wait forever", which is the default. A connect timeout of 0 means the same, and then only the operating system's SYN retries bound the wait. Keepalive probes carry no data: each is an empty segment with a sequence number one below the next byte the peer expects, which forces the peer's TCP to answer with an ACK if it is alive or a reset if it has rebooted and forgotten the connection. A peer behind a NAT router may lose its mapping after a few minutes of silence, long before the default 2 hours, which is why long-lived connections such as chat and database sessions send their own heartbeats or lower the idle time.

<Quiz id="q4" />

## Nagle's algorithm and TCP_NODELAY {#nagle}

A program that writes one byte at a time, such as a remote terminal sending keystrokes, would send a 40-byte header with every byte of data. **Nagle's algorithm** (1984) limits this waste: while some data the sender has sent is still unacknowledged, TCP holds back new small writes and collects them until the acknowledgement arrives or a full segment's worth has built up.

On its own this is harmless. The trouble comes from its interaction with **delayed acknowledgements** on the receiving side. A receiver does not acknowledge every segment at once. It waits a little, hoping to put the ACK on a reply instead of sending it alone. The standard allows a delay of up to 500 ms, and Linux, when it delays an ACK, waits at least 40 ms. Now consider a client that sends a request in two writes, a small header and then a small body, and then waits for the reply, as in Figure 3:

1. The header goes out at once, because nothing is unacknowledged.
2. The body is held back by Nagle's algorithm, because the header is unacknowledged.
3. The server's TCP delays its ACK, because the server program has no reply yet. It cannot reply until it has the body.
4. Both sides wait until the delayed-ACK timer fires, about 40 ms on Linux. Then the body goes out and the reply follows.

Every request pays that delay. On a loopback connection where a round trip takes microseconds, a few hundred requests then take seconds.

![A timeline with the client on the left and the server on the right. With Nagle's algorithm, the header segment crosses at once, the body waits at the client, the server delays its acknowledgement for about 40 ms, and only after the acknowledgement arrives does the body cross and the reply come back. With TCP_NODELAY, or with header and body written together, the header and body cross immediately and the reply returns at once.](figures/nagle.svg)

*Figure 3. The write-write-read pattern with Nagle's algorithm and delayed acknowledgements, and the same request without the stall.*

There are two fixes, and the first is usually better.

- **Write each message in one call.** Build the whole message in a buffer, for example a `BufferedOutputStream` or a `BufferedWriter`, and flush once. All programs in this chapter do this, so Nagle's algorithm never has a second small write to hold back.
- **Turn Nagle's algorithm off** with `socket.setTcpNoDelay(true)`. Every write is then sent as soon as possible, which suits protocols that exchange many small messages and care about latency, such as games, remote procedure calls and interactive sessions. The price is more small packets on the network. The option is off by default.

<Quiz id="q5" />

## A slow reader stops the writer {#flow-control}

Two different mechanisms slow a TCP sender down, and they are easy to confuse. **Flow control** protects the receiver. Every segment the receiver sends carries a window, the free space left in its receive buffer, and the sender may never have more unacknowledged data in flight than that window. **Congestion control** protects the network. The sender keeps its own congestion window, which it shrinks when packets are lost or delayed and grows when they are not. The sender respects the smaller of the two windows. [The flow and congestion control chapter](/getting-a-feel-of-tcp-flow-control-and-congestion-control) covers both in detail.

For a Java program, flow control shows up in a simple way. `write()` returns as soon as the bytes have been copied into the kernel's send buffer. If the reader stops reading, its receive buffer fills and its window drops to zero, the sender's send buffer fills next, and then `write()` blocks until the reader takes some data. TCP thus supplies **backpressure**: a fast producer cannot bury a slow consumer, because the producer's thread is made to wait.

The program for this section lets one thread write 64 MiB, in chunks of 64 KiB, to a peer that does not read for a second. Halfway through that second the writer has stopped making progress: it is blocked inside `write()` well before the total. When the reader starts, it receives all 67,108,864 bytes and the writer finishes.

<details><summary>Full program</summary>

```java title="Backpressure.java"
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.util.concurrent.atomic.AtomicLong;

public class Backpressure {
    static final int TOTAL = 64 * 1024 * 1024;      // 64 MiB
    static final int CHUNK = 64 * 1024;

    public static void main(String[] args) throws Exception {
        InetAddress loopback = InetAddress.getLoopbackAddress();
        try (ServerSocket listener = new ServerSocket(0, 50, loopback);
             Socket writerSide = new Socket(loopback, listener.getLocalPort());
             Socket readerSide = listener.accept()) {
            AtomicLong handedOver = new AtomicLong();
            Thread writer = new Thread(() -> {
                try {
                    OutputStream out = writerSide.getOutputStream();
                    byte[] chunk = new byte[CHUNK];
                    for (int sent = 0; sent < TOTAL; sent += CHUNK) {
                        out.write(chunk);                 // blocks while the buffers are full
                        handedOver.addAndGet(CHUNK);
                    }
                    writerSide.shutdownOutput();
                } catch (IOException e) {
                    System.out.println("writer failed: " + e.getMessage());
                }
            });
            writer.start();
            Thread.sleep(500);                            // the reader is busy elsewhere
            long before = handedOver.get();
            Thread.sleep(500);
            System.out.println("reader asleep, writer blocked: " + writer.isAlive()
                    + ", no progress in 500 ms: " + (handedOver.get() == before)
                    + ", stuck below the total: " + (before < TOTAL));
            InputStream in = readerSide.getInputStream();
            long received = in.transferTo(OutputStream.nullOutputStream());
            writer.join();
            System.out.println("reader woke up and received " + received + " bytes");
        }
    }
}
```

```text id="backpressure-out" output-of="Backpressure"
reader asleep, writer blocked: true, no progress in 500 ms: true, stuck below the total: true
reader woke up and received 67108864 bytes
```

</details>

Backpressure is welcome in a file transfer, where the sender should go no faster than the receiver's disk. It is a danger in a server that writes to many clients from one thread. A single client that stops reading, perhaps on a slow mobile link, blocks that thread inside `write()`, and every other client waits too. The chat server in the next section is designed around this problem.


## A chat server {#chat}

The chat server speaks a line-based protocol. A client sends `JOIN name`, `MSG text`, `LIST` or `LEAVE`. The server answers with `WELCOME`, `USERS ...`, `ERROR ...` or `BYE`, and broadcasts lines such as `* bob joined` and `alice: hello` to the other members. A TCP connection is the client's identity: the server knows who sent a line by the socket it arrived on, so a message carries no address and no session token.

Four design decisions each fix a classic bug of chat servers.

1. **Names are claimed atomically.** The map from names to clients is a `ConcurrentHashMap`, and `putIfAbsent` checks and inserts in one step. With `containsKey` followed by `put`, two clients that join as "alice" at the same moment can both pass the check, and the second silently replaces the first.
2. **Broadcasting never touches a socket.** Each client has an outbox queue and its own writer thread. `broadcast` only adds a line to each outbox, which takes microseconds and never blocks. A server that writes to every socket while holding a lock stalls everyone as soon as one client stops reading, as the previous section showed. The outbox is bounded: a client that falls 1,000 lines behind is disconnected.
3. **Write failures are noticed.** The writer uses a `BufferedWriter`, which throws once TCP knows the peer is gone (after the peer's reset, or when retransmissions give up for a machine that vanished). The writer then closes the socket, which makes the reader's blocked `readLine()` throw as well, and the reader removes the client from the map.
4. **Every exit path closes the socket.** On `LEAVE`, end of stream or an error, the reader removes the client, tells the others and queues a final marker; the writer sends what is left in the outbox and then closes the socket.

The heart of the server is joining and broadcasting:

```java id="chat-key"
    void join(Client me, String name) {
        if (me.name != null || name.isBlank()) {
            me.send("ERROR cannot join as '" + name + "'");
        } else if (clients.putIfAbsent(name, me) != null) {   // atomic check-and-insert
            me.send("ERROR name taken: " + name);
        } else {
            me.name = name;
            me.send("WELCOME " + name);
            broadcast("* " + name + " joined", me);
        }
    }

    void broadcast(String line, Client except) {
        for (Client client : clients.values()) {
            if (client != except) {
                client.send(line);                   // a queue add: no socket I/O here
            }
        }
    }
```

`me.send(line)` calls `offer` on the client's bounded queue and closes the socket if the queue is full. Figure 4 shows the threads and queues.

![Three clients, alice, bob and carol, each connected to the server by one TCP connection. Inside the server each connection has a reader thread and a writer thread with an outbox queue between broadcast and the socket. A shared map of names to clients sits in the middle. A message from alice goes from her reader thread to broadcast, which puts one copy into each outbox; each writer thread then writes its own copy to its own socket.](figures/chat.svg)

*Figure 4. One reader and one writer per client. Broadcast fills the outboxes, and the writers drain them at each client's own speed.*

The scripted run connects three users. Alice and Bob join, Carol tries to take the name "alice", Alice says hello, Bob lists the users and leaves:

```text id="chat-out" output-of="ChatServer"
alice <- WELCOME alice
bob   <- WELCOME bob
alice <- * bob joined
carol <- ERROR name taken: alice
alice <- alice: hello
bob   <- alice: hello
bob   <- USERS alice bob
bob   <- BYE
bob   <- (end of stream)
alice <- * bob left
```

Every line arrives in the same order on every run. The main thread drives the users one step at a time and waits for each expected line, so the output does not depend on thread scheduling. Carol is refused, and Alice keeps her name. After `LEAVE`, Bob's writer sends `BYE`, closes the socket, and Bob's next read returns the end of the stream. The readers and writers run on virtual threads, so an idle member costs two small heap objects instead of two kernel threads.

<details><summary>Full program</summary>

```java title="ChatServer.java"
import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Writer;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.TreeSet;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.LinkedBlockingQueue;

public class ChatServer {
    static final String CLOSE = "\u0000close";     // tells a writer to finish
    static final int MAX_BEHIND = 1000;            // lines queued for one client
    private final ConcurrentHashMap<String, Client> clients = new ConcurrentHashMap<>();

    static final class Client {
        final Socket socket;
        final BlockingQueue<String> outbox = new LinkedBlockingQueue<>(MAX_BEHIND);
        String name;                                // set once, by this client's reader

        Client(Socket socket) {
            this.socket = socket;
        }

        void send(String line) {                    // never blocks the caller
            if (!outbox.offer(line)) {
                closeQuietly(socket);               // too far behind: disconnect
            }
        }

        void writeLoop() {                          // one writer per client
            try (Writer out = new BufferedWriter(new OutputStreamWriter(
                    socket.getOutputStream(), StandardCharsets.UTF_8))) {
                for (String line = outbox.take(); !line.equals(CLOSE); line = outbox.take()) {
                    out.write(line + "\n");
                    out.flush();                    // throws if the peer is gone
                }
            } catch (IOException | InterruptedException e) {
                System.out.println("writer stopped: " + e.getMessage());
            } finally {                             // closing also wakes the reader
                closeQuietly(socket);
            }
        }
    }

    void serve(Socket socket) {
        Client me = new Client(socket);
        Thread.ofVirtual().start(me::writeLoop);
        try {
            BufferedReader in = new BufferedReader(new InputStreamReader(
                    socket.getInputStream(), StandardCharsets.UTF_8));
            String line;
            while ((line = in.readLine()) != null && !line.equals("LEAVE")) {
                handle(me, line);
            }
        } catch (IOException e) {
            System.out.println("reader stopped: " + e.getMessage());
        } finally {
            if (me.name != null && clients.remove(me.name, me)) {
                me.send("BYE");
                broadcast("* " + me.name + " left", me);
            }
            me.send(CLOSE);                         // the writer drains its queue and closes
        }
    }

    void handle(Client me, String line) {
        String[] parts = line.split(" ", 2);
        String arg = parts.length > 1 ? parts[1] : "";
        switch (parts[0]) {
            case "JOIN" -> join(me, arg);
            case "MSG" -> {
                if (me.name == null) {
                    me.send("ERROR join first");
                } else {
                    broadcast(me.name + ": " + arg, null);
                }
            }
            case "LIST" -> me.send("USERS " + String.join(" ", new TreeSet<>(clients.keySet())));
            default -> me.send("ERROR unknown command " + parts[0]);
        }
    }

    void join(Client me, String name) {
        if (me.name != null || name.isBlank()) {
            me.send("ERROR cannot join as '" + name + "'");
        } else if (clients.putIfAbsent(name, me) != null) {   // atomic check-and-insert
            me.send("ERROR name taken: " + name);
        } else {
            me.name = name;
            me.send("WELCOME " + name);
            broadcast("* " + name + " joined", me);
        }
    }

    void broadcast(String line, Client except) {
        for (Client client : clients.values()) {
            if (client != except) {
                client.send(line);                   // a queue add: no socket I/O here
            }
        }
    }

    static void closeQuietly(Socket socket) {
        try {
            socket.close();
        } catch (IOException e) {
            System.out.println("close failed: " + e.getMessage());
        }
    }

    // ---- a scripted run: three users on one machine
    static final class User implements AutoCloseable {
        final String label;
        final Socket socket;
        final BufferedReader in;
        final Writer out;

        User(String label, InetAddress host, int port) throws IOException {
            this.label = label;
            this.socket = new Socket(host, port);
            this.in = new BufferedReader(new InputStreamReader(
                    socket.getInputStream(), StandardCharsets.UTF_8));
            this.out = new BufferedWriter(new OutputStreamWriter(
                    socket.getOutputStream(), StandardCharsets.UTF_8));
        }

        void say(String line) throws IOException {
            out.write(line + "\n");
            out.flush();
        }

        void hear() throws IOException {
            String line = in.readLine();
            System.out.println(label + " <- " + (line == null ? "(end of stream)" : line));
        }

        @Override
        public void close() throws IOException {
            socket.close();
        }
    }

    public static void main(String[] args) throws Exception {
        ChatServer chat = new ChatServer();
        InetAddress loopback = InetAddress.getLoopbackAddress();
        try (ServerSocket listener = new ServerSocket(0, 50, loopback)) {
            Thread acceptor = Thread.ofVirtual().start(() -> {
                while (true) {
                    try {
                        Socket socket = listener.accept();
                        Thread.ofVirtual().start(() -> chat.serve(socket));
                    } catch (IOException e) {
                        return;                     // the listener was closed
                    }
                }
            });
            int port = listener.getLocalPort();
            try (User alice = new User("alice", loopback, port);
                 User bob = new User("bob  ", loopback, port);
                 User carol = new User("carol", loopback, port)) {
                alice.say("JOIN alice");
                alice.hear();
                bob.say("JOIN bob");
                bob.hear();
                alice.hear();
                carol.say("JOIN alice");
                carol.hear();
                alice.say("MSG hello");
                alice.hear();
                bob.hear();
                bob.say("LIST");
                bob.hear();
                bob.say("LEAVE");
                bob.hear();
                bob.hear();
                alice.hear();
            }
            listener.close();
            acceptor.join();
        }
    }
}
```

</details>

This server still trusts that a member who says nothing is alive. A real chat server adds a read timeout and a heartbeat, the exercise at the end of this chapter.

<Quiz id="q6" />

## File transfer {#file-transfer}

The file transfer sends one file over one connection with this wire format:

1. the file name, written with `writeUTF`;
2. the size in bytes, written with `writeLong` as 8 bytes;
3. the file's bytes;
4. the SHA-256 hash of those bytes, 32 bytes.

The receiver reads the header, saves exactly `size` bytes, compares the hashes and answers `OK` or `BAD HASH` with `writeUTF`. Here is the receiving side:

```java id="file-key"
            String claimed = in.readUTF();
            Path name = Path.of(claimed).getFileName();       // keep the last part only
            String last = name == null ? "" : name.toString();
            if (last.isEmpty() || last.equals(".") || last.equals("..")) {
                throw new IOException("unsafe file name " + claimed);
            }
            long size = in.readLong();
            MessageDigest sha = MessageDigest.getInstance("SHA-256");
            Path target = inbox.resolve(name);
            try (OutputStream fileOut = new DigestOutputStream(Files.newOutputStream(target), sha)) {
                copyExactly(in, fileOut, size);
            }
            byte[] expected = in.readNBytes(32);
            boolean intact = MessageDigest.isEqual(expected, sha.digest());
            System.out.println("receiver: \"" + claimed + "\" saved as " + target);
            System.out.println("receiver: " + Files.size(target) + " bytes, hash matches: " + intact);
            out.writeUTF(intact ? "OK" : "BAD HASH");
            out.flush();
```

Each line guards against a real failure.

- **The name is sanitised.** The sender chooses the name, and a name such as `../../etc/report.bin` would write outside the inbox, the same danger as in the [UDP file transfer](/socket-programming-in-java-understanding-udp-communication#integrity). `getFileName()` keeps only the last part, and the check rejects a name whose last part is empty, `.` or `..`, any of which would point at the inbox itself or its parent. The run sends exactly that hostile name, and the receiver saves the file as `inbox/report.bin`.
- **The size frames the data.** `copyExactly` reads in a loop until it has `size` bytes, since one `read` may return fewer, and throws `EOFException` if the connection ends early. Because the receiver knows where the file ends, the hash can follow on the same stream, and a connection that drops halfway is reported as an error instead of being saved as a short file.
- **The hash checks the whole path.** TCP's 16-bit checksum catches most corruption on the wire but not all of it, and it says nothing about bugs in either program or errors on either disk. A hash computed from the file the sender read and compared against the file the receiver wrote checks everything in between. SHA-256 is used because MD5, still common in such code, is broken against deliberate collisions.

The run transfers a 100,000-byte file. The receiver reports 100,000 bytes and a matching hash, and the sender gets `OK`. The sender's `transferTo` loop is flow-controlled as well: if the receiver's disk were slow, the sender's writes would block until it caught up.

<details><summary>Full program</summary>

```java title="FileTransfer.java"
import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.EOFException;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.DigestInputStream;
import java.security.DigestOutputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;

public class FileTransfer {
    public static void main(String[] args) throws Exception {
        Path source = Path.of("report.bin");
        byte[] data = new byte[100_000];
        for (int i = 0; i < data.length; i++) {
            data[i] = (byte) (i * 31);
        }
        Files.write(source, data);
        Path inbox = Files.createDirectories(Path.of("inbox"));
        InetAddress loopback = InetAddress.getLoopbackAddress();
        try (ServerSocket listener = new ServerSocket(0, 50, loopback)) {
            Thread receiver = new Thread(() -> receiveOne(listener, inbox));
            receiver.start();
            String reply = send(source, "../../etc/report.bin", loopback, listener.getLocalPort());
            receiver.join();
            System.out.println("sender: receiver replied " + reply);
        }
    }

    // Wire format: name (writeUTF), size (8 bytes), the bytes, SHA-256 of the bytes (32 bytes).
    static String send(Path file, String name, InetAddress host, int port)
            throws IOException, NoSuchAlgorithmException {
        try (Socket socket = new Socket(host, port)) {
            DataOutputStream out = new DataOutputStream(
                    new BufferedOutputStream(socket.getOutputStream()));
            DataInputStream in = new DataInputStream(socket.getInputStream());
            MessageDigest sha = MessageDigest.getInstance("SHA-256");
            out.writeUTF(name);
            out.writeLong(Files.size(file));
            try (InputStream fileIn = new DigestInputStream(Files.newInputStream(file), sha)) {
                fileIn.transferTo(out);
            }
            out.write(sha.digest());
            out.flush();
            return in.readUTF();
        }
    }

    static void receiveOne(ServerSocket listener, Path inbox) {
        try (Socket socket = listener.accept()) {
            DataInputStream in = new DataInputStream(
                    new BufferedInputStream(socket.getInputStream()));
            DataOutputStream out = new DataOutputStream(socket.getOutputStream());
            String claimed = in.readUTF();
            Path name = Path.of(claimed).getFileName();       // keep the last part only
            String last = name == null ? "" : name.toString();
            if (last.isEmpty() || last.equals(".") || last.equals("..")) {
                throw new IOException("unsafe file name " + claimed);
            }
            long size = in.readLong();
            MessageDigest sha = MessageDigest.getInstance("SHA-256");
            Path target = inbox.resolve(name);
            try (OutputStream fileOut = new DigestOutputStream(Files.newOutputStream(target), sha)) {
                copyExactly(in, fileOut, size);
            }
            byte[] expected = in.readNBytes(32);
            boolean intact = MessageDigest.isEqual(expected, sha.digest());
            System.out.println("receiver: \"" + claimed + "\" saved as " + target);
            System.out.println("receiver: " + Files.size(target) + " bytes, hash matches: " + intact);
            out.writeUTF(intact ? "OK" : "BAD HASH");
            out.flush();
        } catch (IOException | NoSuchAlgorithmException e) {
            System.out.println("receiver failed: " + e.getMessage());
        }
    }

    // Read exactly size bytes: a single read may return fewer.
    static void copyExactly(InputStream in, OutputStream out, long size) throws IOException {
        byte[] buffer = new byte[8192];
        long remaining = size;
        while (remaining > 0) {
            int n = in.read(buffer, 0, (int) Math.min(buffer.length, remaining));
            if (n == -1) {
                throw new EOFException(remaining + " bytes missing");
            }
            out.write(buffer, 0, n);
            remaining -= n;
        }
    }
}
```

```text id="file-out" output-of="FileTransfer"
receiver: "../../etc/report.bin" saved as inbox/report.bin
receiver: 100000 bytes, hash matches: true
sender: receiver replied OK
```

</details>

A simpler protocol would have the sender half-close after the file and the receiver read to the end of the stream. That works for one file, but the connection then cannot carry the hash after the data or a second file, and a truncated transfer looks like a complete one.

<Quiz id="q7" />

## TLS with SSLSocket {#tls}

TCP sends bytes as they are, so anyone on the path can read and change them. **TLS** adds encryption, integrity checks and authentication of the server by its TLS certificate. In Java, `SSLSocketFactory.getDefault()` gives a factory whose `createSocket(host, 443)` returns an `SSLSocket`. Its streams are used exactly like those of a plain socket, and the handshake runs at the first read or write, or when the program calls `startHandshake()`. A server uses an `SSLServerSocket`, which needs a keystore holding its certificate and private key. TLS 1.3 has been supported since Java 11.

The default factory checks that the server certificate chain leads to a trusted root, but a plain `SSLSocket` does not check that the certificate belongs to the host the program wanted to reach. An attacker holding any valid server certificate could then pose as the server. Setting the endpoint identification algorithm to `"HTTPS"` adds the host name check. The program for this section creates an unconnected socket from the default factory: it has TLS 1.3 and TLS 1.2 enabled, and the host name check is unset (`null`) until the program sets it. [`HttpClient`](/http-client-and-server#client) and `HttpsURLConnection` set it themselves, which is one reason to prefer them when the protocol is HTTP.

<details><summary>Full program</summary>

```java title="TlsDefaults.java"
import javax.net.ssl.SSLParameters;
import javax.net.ssl.SSLSocket;
import javax.net.ssl.SSLSocketFactory;

public class TlsDefaults {
    public static void main(String[] args) throws Exception {
        SSLSocketFactory factory = (SSLSocketFactory) SSLSocketFactory.getDefault();
        try (SSLSocket socket = (SSLSocket) factory.createSocket()) {   // not connected yet
            System.out.println("protocols: " + String.join(", ", socket.getEnabledProtocols()));
            SSLParameters params = socket.getSSLParameters();
            System.out.println("host name check: " + params.getEndpointIdentificationAlgorithm());
            params.setEndpointIdentificationAlgorithm("HTTPS");   // verify the name too
            socket.setSSLParameters(params);
            System.out.println("host name check: "
                    + socket.getSSLParameters().getEndpointIdentificationAlgorithm());
        }
    }
}
```

```text id="tls-out" output-of="TlsDefaults"
protocols: TLSv1.3, TLSv1.2
host name check: null
host name check: HTTPS
```

</details>

<Quiz id="q8" />

## Exercise: heartbeats for the chat server {#exercise}

The chat server removes a member only when its connection ends or a write fails. Extend the protocol so that it also removes a member whose machine has silently gone away. Each client sends `PING` every 10 seconds, and the server removes any member that has sent nothing for 30 seconds.

> [!SOLUTION] Show solution
>
> 1. In `serve`, call `socket.setSoTimeout(30_000)` before the read loop. The timeout applies to each read from the socket, so every line that arrives, including `PING`, starts the wait again.
> 2. In `handle`, add `case "PING" -> me.send("PONG");`. The reply lets the client detect a dead server in the same way.
> 3. Nothing else changes on the server. `SocketTimeoutException` is an `IOException`, so the existing `catch` ends the read loop, and the `finally` block removes the member, broadcasts `* name left` and queues the close marker.
> 4. The client sends `PING` from a scheduled task and sets its own read timeout of 30 seconds.
>
> The timeout of three heartbeat intervals tolerates a heartbeat or two that arrive late, for example while TCP retransmits a lost segment. With 10-second heartbeats a dead member is gone within 30 seconds, while TCP keepalive with Linux defaults would take more than two hours.

The servers in this chapter spend one thread per connection, which virtual threads make cheap. [Non-blocking servers with NIO selectors](/java-nio-selectors) take the other route and rewrite the echo server as a single event loop, where partial reads, partial writes and framing are handled by hand.
