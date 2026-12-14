---
title: "UDP Sockets in Java: Datagrams, a Chat Server and Reliable File Transfer"
slug: "socket-programming-in-java-understanding-udp-communication"
date: "2025-07-21T02:22:03.960Z"
updated: "2026-12-14"
description: "UDP sends separate datagrams that may be lost, duplicated or reordered. This chapter uses DatagramSocket and DatagramPacket to build an echo service, a chat server with its own protocol and keep-alive, and a stop-and-wait file transfer with sequence numbers, retransmission and an end-to-end hash."
tags: [java, networking, udp, sockets, datagramsocket, chat-server, file-transfer, stop-and-wait, arq]
series: "Java"
series_order: 74
teaches: [socket-address-ip-port, datagramsocket-and-datagrampacket, binding-loopback-vs-wildcard, receive-timeouts, application-protocol-design, keepalive-and-timeout-cleanup, stop-and-wait-arq, sequence-numbers-and-acks, chunking-and-mtu, end-to-end-integrity-hash, charset-explicit-encoding]
mentions: [udp-vs-tcp, udp-header, udp-size-limits-mtu, ip-fragmentation, internet-checksum, quic-over-udp, port-demultiplexing, well-known-ports, sliding-window, go-back-n-vs-selective-repeat, virtual-threads, volatile-in-java, try-with-resources, bytebuffer-position-limit-capacity, path-and-files, default-charset-utf8-jep400]
prerequisites: [java-thread-creation, volatile-in-java, virtual-threads, try-with-resources, bytebuffer-position-limit-capacity]
merged_from: [socket-programming-in-java-understanding-udp-communication]
---

A UDP program sends separate messages called datagrams. Each datagram is addressed on its own, and the network may lose, duplicate or reorder any of them. This chapter uses Java's `DatagramSocket` and `DatagramPacket` to build three programs of growing difficulty: an echo service, a chat server with its own small protocol, and a file transfer that adds acknowledgements, sequence numbers and retransmission so that a whole file arrives intact.

Every program here is one file that runs its server and its clients together on one machine. On a real network they would be separate programs on different computers, with the same socket code.

**Prerequisites:** [threads and `volatile`](/introduction-to-multithreading-in-java), [virtual threads](/java-virtual-threads#creating) (used here only as cheap threads, started with `Thread.ofVirtual().start(...)`), [try-with-resources](/java-exception-handling), and [`ByteBuffer`](/java-nio-building-scalable-and-high-performance-applications) for the binary packet format near the end.

## Sockets, addresses and ports {#sockets}

A **socket** is an endpoint that the operating system creates for a program. The program holds it as an object and sends and receives data through it. A socket is *bound* to a local **socket address**, a pair of an IP address and a port number. The IP address selects the machine, or more exactly one of its network interfaces, and the port selects the socket on that machine. A port is a 16-bit number, so it ranges from 0 to 65,535.

IANA, which assigns port numbers, divides them into three ranges: ports 0 to 1,023 are system ports for well-known services (on Linux, binding one needs special privileges), 1,024 to 49,151 are registered ports, and 49,152 to 65,535 are dynamic ports that nobody registers. Port 0 itself is reserved and is never a destination. When a program binds a socket to port 0, it asks the operating system to choose any free port, called an **ephemeral port**. Linux picks ephemeral ports from 32,768 to 60,999 by default, and the program learns which one it got from `getLocalPort()`. Every program in this chapter binds to port 0, so two runs never compete for a fixed port number.

![A client machine with two sockets, on ports 50001 and 50002, and a server machine with one socket on port 7000. A line joins each client socket to the server socket. The two TCP connections are listed as tuples of client address, client port, server address and server port, which differ only in the client port. For UDP, the single server socket receives datagrams from both client sockets.](figures/sockets-and-ports.svg)

*Figure 1. One server socket address, two TCP connections. The client port is the only value that tells the two connections apart.*

A socket address names one end of a conversation. A TCP connection has two ends, so it is identified by four values: the local IP address, the local port, the remote IP address and the remote port (plus the protocol, when TCP and UDP are counted together). In Figure 1 a client machine opens two connections to port 7000 of a server. Both arrive at the same server socket address, yet they are different connections because their client ports, 50001 and 50002, differ. This is how one server port serves thousands of clients at once.

A UDP socket has no connections. The server's one socket on port 7000 receives datagrams from both client sockets, and each datagram carries its source address and port, so the server knows where to reply. The phrase "a socket is an IP address plus a port" mixes up the two ideas: the IP address and port form the socket's address, while the socket is the operating-system object behind it.

<Quiz id="q1" />

## TCP and UDP side by side {#tcp-udp}

Java offers sockets for both transport protocols of the internet.

| | TCP | UDP |
|---|---|---|
| What you send | a byte stream with no message boundaries | datagrams; each `receive` returns exactly one |
| Connection | set up with a handshake before data flows | none; each datagram is addressed on its own |
| Lost data | retransmitted | lost |
| Order and duplicates | delivered in order, without duplicates | may arrive out of order, or twice |
| Flow control | the receiver advertises how much it can buffer | none |
| Congestion control | the sender slows down when the network drops packets | none |
| Header | 20 bytes or more | 8 bytes |

TCP's promise is precise. The bytes it delivers arrive in order, without gaps or duplicates, or the connection fails with an error. It cannot promise delivery itself, since no protocol can deliver across a cut cable, and a successful `write` only means that the bytes reached the sending machine's own buffer. Two of TCP's mechanisms are often confused. Flow control protects the receiver: the receiver advertises a window of free buffer space, and the sender never has more unacknowledged bytes in flight than that window. Congestion control protects the network: the sender shrinks its own sending rate when packets are lost or delayed. [Introduction to TCP](/introduction-to-tcp-transmission-control-protocol) and [TCP flow and congestion control](/getting-a-feel-of-tcp-flow-control-and-congestion-control) cover both.

UDP adds very little to IP: port numbers, a length and a checksum. The checksum lets the receiving operating system discard a damaged datagram, so damage turns into loss. Retransmission, ordering and pacing are left to the application, which often suits it. A game or a voice call would rather skip a late packet than wait for it, a DNS query fits in one datagram and is cheap to repeat, and QUIC, the transport under HTTP/3, builds its own reliability and encryption on top of UDP. [UDP, the User Datagram Protocol](/udp-user-datagram-protocol) explains the header and the checksum in detail.

<Quiz id="q2" />

## A first datagram {#first-datagram}

Two classes do the work. A `DatagramSocket` is the endpoint: you bind it, send through it and receive from it. A `DatagramPacket` is a datagram together with the byte array that holds it. For sending, you build the packet from the bytes and the destination address. For receiving, you give `receive` a packet with an empty buffer, and it fills in the bytes, the length and the sender's address.

The first program creates a server socket and a client socket in one thread and sends one datagram each way.

```java title="EchoOnce.java"
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import static java.nio.charset.StandardCharsets.UTF_8;

public class EchoOnce {
    public static void main(String[] args) throws Exception {
        InetAddress loopback = InetAddress.getLoopbackAddress();
        try (DatagramSocket server = new DatagramSocket(0, loopback);
             DatagramSocket client = new DatagramSocket(0, loopback)) {
            byte[] hello = "hello".getBytes(UTF_8);
            client.send(new DatagramPacket(hello, hello.length, server.getLocalSocketAddress()));

            DatagramPacket request = new DatagramPacket(new byte[1024], 1024);
            server.receive(request);
            String text = new String(request.getData(), 0, request.getLength(), UTF_8);
            System.out.println("server got " + text + " (" + request.getLength() + " bytes) from "
                    + request.getAddress().getHostAddress());

            byte[] reply = ("echo: " + text).getBytes(UTF_8);
            server.send(new DatagramPacket(reply, reply.length, request.getSocketAddress()));

            DatagramPacket answer = new DatagramPacket(new byte[1024], 1024);
            client.receive(answer);
            System.out.println("client got " + new String(answer.getData(), 0, answer.getLength(), UTF_8));
        }
    }
}
```

```text id="echo-once-out"
server got hello (5 bytes) from 127.0.0.1
client got echo: hello
```

No second thread is needed, because the operating system keeps a receive queue for each socket: the client's datagram waits in the server's queue until `server.receive` takes it, and the reply waits in the client's queue. A `receive` on an empty queue blocks until a datagram arrives. Three details matter in every UDP program.

- **The length.** `receive` fills the buffer from the start and sets `getLength()` to the size of the datagram, here 5 bytes. The array still has 1,024 bytes, and the bytes after the first five are zeros here, or left over from an earlier datagram when a buffer is reused, so the text must be decoded from the first `getLength()` bytes only.
- **The reply address.** The server learns where to reply from the packet itself: `request.getSocketAddress()` is the client's IP address and ephemeral port.
- **The charset.** A protocol must fix its character encoding, because the program at the other end may be written in another language or run with other defaults. Since Java 18 the default charset is UTF-8 on every platform, but the code names `UTF_8` anyway, so the protocol does not depend on the Java version. Characters and bytes are counted differently: "café" is 4 characters but 5 bytes in UTF-8, because "é" takes two bytes, and a datagram's size limit counts bytes.

### Loopback or the wildcard address {#binding}

Both sockets are bound to `InetAddress.getLoopbackAddress()`, the IPv4 loopback address that the first output line shows. Loopback traffic never leaves the machine: the operating system passes the datagram from one socket to the other without a network card, so no other computer can reach a socket bound there. That makes loopback right for tests and for services meant only for local programs.

The constructors `new DatagramSocket()` and `new DatagramSocket(port)` bind instead to the **wildcard address** (all zeros in IPv4, `::` in IPv6), which means every interface of the machine. A server that other computers must reach binds the wildcard or one interface address, and the firewall and the program's own checks decide what it accepts. Binding to loopback does not make a UDP server refuse anything, since there are no connections to refuse; the operating system simply drops any packet from the network that claims a loopback destination.

Prefer `getLoopbackAddress()` to looking up the name `localhost`. On some machines that name resolves to the IPv6 loopback `::1` first, so a client may send to `::1` while the server is bound to the IPv4 loopback, and nothing arrives. `getLoopbackAddress()` does no lookup.

> [!DEEPER] Going deeper
> Since Java 15, `DatagramSocket` and `MulticastSocket` are implemented on top of NIO's `DatagramChannel`. One consequence is that a virtual thread blocked in `receive` releases its carrier thread, which is why the servers in this chapter can run on virtual threads. For a server that handles many sockets from one thread without blocking, `DatagramChannel` can be registered with a selector; [non-blocking servers with selectors](/java-nio-selectors#selector) shows how. A `DatagramSocket` may be shared between threads: one thread can block in `receive` while another sends. The chat server below sends from two threads, always while holding the server's lock, so its sends never interleave with changes to its member list.

<Quiz id="q3" />

## Datagram sizes and timeouts {#limits}

A datagram has edges. Each `send` produces one datagram, and each `receive` returns exactly one, whole or cut short, never the end of one joined to the start of the next.

**Truncation is silent.** If the packet's buffer is shorter than the datagram, Java copies as many bytes as fit, sets `getLength()` to the buffer size and discards the rest. There is no exception and no flag. A receiver must therefore use a buffer larger than any message its protocol allows; with one byte more than the protocol's maximum, a completely full buffer signals a datagram that was too long.

**The largest datagram** follows from the headers (Figure 2). The IPv4 header has a 16-bit total-length field, so an IPv4 packet is at most 65,535 bytes. Subtracting the 20-byte IPv4 header and the 8-byte UDP header leaves the largest UDP payload over IPv4:

$$
65{,}535 - 20 - 8 = 65{,}507 \text{ bytes}.
$$

IPv6 counts its 40-byte header outside its own length field, so over IPv6 the limit is $65{,}535 - 8 = 65{,}527$ bytes. A Java program that tries to send more gets an exception from `send`.

**What fits in one frame** is a much smaller number, and it is the one to design for. An Ethernet link carries IP packets of at most 1,500 bytes, its MTU (maximum transmission unit). The largest UDP payload that crosses Ethernet in one piece over IPv4 is therefore

$$
1{,}500 - 20 - 8 = 1{,}472 \text{ bytes}.
$$

A larger datagram is cut into IP fragments, and losing any one of them loses the whole datagram. Routers never fragment IPv6 packets, and every IPv6 link must carry packets of at least 1,280 bytes, which gives $1{,}280 - 40 - 8 = 1{,}232$ bytes as a payload size that works on every path. Protocols that care about loss keep their datagrams near 1,200 bytes or below, and the file transfer later in this chapter uses chunks of 1,000 bytes.

![Three bars, each split into an IP header, an 8-byte UDP header and the payload. The largest IPv4 packet, 65,535 bytes, has a 20-byte header and leaves 65,507 bytes of payload. An IPv4 packet that fits an Ethernet frame with an MTU of 1,500 bytes leaves 1,472 bytes. An IPv6 packet on a link with the minimum MTU of 1,280 bytes has a 40-byte header and leaves 1,232 bytes.](figures/datagram-sizes.svg)

*Figure 2. The headers decide the largest payload: for a whole IPv4 packet, for one Ethernet frame, and for any IPv6 link.*

**Receive timeouts.** By default `receive` waits forever. `setSoTimeout(ms)` sets a limit, and when it expires `receive` throws `SocketTimeoutException`. The socket stays open and usable, and a timeout of 0 means waiting forever. Every UDP client needs a timeout, because a lost request, a lost reply and a slow server look the same to the client: nothing arrives.

The next program checks these rules. It sends a 300-byte datagram to a socket that receives into a 256-byte buffer, sends the largest IPv4 datagram and one a byte longer, and waits 200 ms for a datagram that never comes.

```text id="limits-out"
sent 300 bytes, received 256
cafe with an accent: 4 chars, 5 bytes in UTF-8
sent 65507 bytes, received 65507
sending 65508 bytes: SocketException: Message too long
nothing within 200 ms: Receive timed out
socket still open: true
connected socket: PortUnreachableException
```

<details><summary>Full program</summary>

```java id="limits-full"
import java.io.IOException;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.PortUnreachableException;
import java.net.SocketAddress;
import java.net.SocketTimeoutException;
import static java.nio.charset.StandardCharsets.UTF_8;

public class DatagramLimits {
    public static void main(String[] args) throws IOException {
        InetAddress loopback = InetAddress.getLoopbackAddress();
        try (DatagramSocket receiver = new DatagramSocket(0, loopback);
             DatagramSocket sender = new DatagramSocket(0, loopback)) {
            SocketAddress to = receiver.getLocalSocketAddress();

            // A 300-byte datagram arrives in a 256-byte buffer: the rest is gone.
            sender.send(new DatagramPacket(new byte[300], 300, to));
            DatagramPacket small = new DatagramPacket(new byte[256], 256);
            receiver.receive(small);
            System.out.println("sent 300 bytes, received " + small.getLength());

            // Characters are not bytes.
            String word = "café";
            System.out.println("cafe with an accent: " + word.length() + " chars, "
                    + word.getBytes(UTF_8).length + " bytes in UTF-8");

            // The largest UDP payload over IPv4, and one byte more.
            int max = 65_535 - 20 - 8;
            sender.send(new DatagramPacket(new byte[max], max, to));
            DatagramPacket big = new DatagramPacket(new byte[max + 1], max + 1);
            receiver.receive(big);
            System.out.println("sent " + max + " bytes, received " + big.getLength());
            try {
                sender.send(new DatagramPacket(new byte[max + 1], max + 1, to));
            } catch (IOException e) {
                System.out.println("sending " + (max + 1) + " bytes: " + e.getClass().getSimpleName()
                        + ": " + e.getMessage());
            }

            // Waiting for a datagram that never comes.
            receiver.setSoTimeout(200);
            try {
                receiver.receive(small);
            } catch (SocketTimeoutException e) {
                System.out.println("nothing within 200 ms: " + e.getMessage());
            }
            System.out.println("socket still open: " + !receiver.isClosed());
        }

        // A connected socket hears about a closed port.
        try (DatagramSocket probe = new DatagramSocket(0, loopback)) {
            int closedPort;
            try (DatagramSocket gone = new DatagramSocket(0, loopback)) {
                closedPort = gone.getLocalPort();
            }
            probe.connect(loopback, closedPort);
            probe.setSoTimeout(200);
            probe.send(new DatagramPacket(new byte[1], 1));
            try {
                probe.receive(new DatagramPacket(new byte[16], 16));
            } catch (PortUnreachableException e) {
                System.out.println("connected socket: PortUnreachableException");
            } catch (SocketTimeoutException e) {
                System.out.println("connected socket: no error reported");
            }
        }
    }
}
```

</details>

The first line shows the truncation: 44 bytes disappeared without any error. The 65,507-byte datagram arrives whole, since loopback is not limited to Ethernet's 1,500 bytes, while one byte more is refused by the operating system before anything is sent.

> [!DEEPER] Going deeper
> `DatagramSocket.connect(address, port)` sends nothing over the network. It fixes the peer: `send` may then omit the address, and `receive` discards datagrams from anyone else. It also lets the operating system report network errors to the program. When a datagram reaches a machine where no socket is bound to its port, that machine usually answers with an ICMP "port unreachable" message, and a connected socket turns it into a `PortUnreachableException` on a later `receive`, as the last line of the output shows. An unconnected socket never learns about it, and many firewalls drop ICMP messages, so a program must still rely on its timeouts.

**Problem.** A game server sends position updates over IPv4 on Ethernet. Each update takes 24 bytes, and each datagram starts with a 16-byte header of the game's own protocol. How many updates fit in one datagram without fragmentation?

> [!SOLUTION] Show solution
>
> 1. The largest UDP payload in one Ethernet frame over IPv4 is
>
>    $$
>    1{,}500 - 20 - 8 = 1{,}472 \text{ bytes}.
>    $$
>
> 2. The game's header leaves $1{,}472 - 16 = 1{,}456$ bytes for updates.
>
> 3. Dividing by the size of one update,
>
>    $$
>    1{,}456 / 24 = 60.67,
>    $$
>
>    so 60 whole updates fit. They use $60 \times 24 = 1{,}440$ bytes, and with the header the payload is $1{,}456$ bytes.

<Quiz id="q4" />

## Timeouts, retries and late replies {#retries}

When a client's timer expires, sending the request again is the obvious step, but the timeout does not say whether the request was lost, the reply was lost or the server is slow. In the last two cases the server has already done the work, and a reply may still arrive.

That late reply causes a classic bug. Suppose a client sends request A, times out, gives up on A and sends request B. The late reply to A arrives now, and a client that takes whatever arrives next treats it as the reply to B. Every answer after that is off by one. The fix is to number the requests: the client puts an id in each request, the server copies the id into its reply, and the client discards every reply whose id is not the one it is waiting for.

The next program runs this protocol. The server uppercases the text and copies the id, so `1 hello` comes back as `1 HELLO`. To make the problem appear on loopback, the server is rigged to answer its first request after 300 ms, while the client waits only 200 ms for each reply.

```java id="echo-call"
    static String call(DatagramSocket client, SocketAddress server, int id, String text) throws IOException {
        byte[] request = (id + " " + text).getBytes(UTF_8);
        System.out.println("send #" + id + " " + text);
        for (int attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
            if (attempt > 1) {
                System.out.println("  resend #" + id);
            }
            client.send(new DatagramPacket(request, request.length, server));
            try {
                while (true) {
                    DatagramPacket reply = new DatagramPacket(new byte[512], 512);
                    client.receive(reply);
                    String[] parts = new String(reply.getData(), 0, reply.getLength(), UTF_8).split(" ", 2);
                    if (Integer.parseInt(parts[0]) == id) {
                        System.out.println("  reply #" + id + " " + parts[1]);
                        return parts[1];
                    }
                    System.out.println("  ignore stale reply #" + parts[0]);
                }
            } catch (SocketTimeoutException e) {
                System.out.println("  no reply within " + TIMEOUT_MS + " ms");
            }
        }
        throw new IOException("no reply to #" + id + " after " + MAX_ATTEMPTS + " attempts");
    }
```

The client sends `#1`, hears nothing for 200 ms and sends `#1` again. The server, still asleep, answers the first copy at about 300 ms, and the client accepts that reply and moves on to `#2`. Meanwhile the second copy of `#1` has been waiting in the server's queue ahead of `#2`, so the server answers it next. That reply is read while the client waits for `#2`, and the id check throws it away (Figure 3). In all, the server answered 3 requests for the client's 2 calls.

![Two time lines, client on the left and server on the right. The client sends 1 hello; the server sleeps 300 ms before answering. At 200 ms the client times out and sends 1 hello again. The server answers the first copy with 1 HELLO, which the client accepts. The server then answers the second copy with another 1 HELLO, which waits in the client's queue. The client sends 2 world, then reads the queued 1 HELLO, ignores it as stale, and accepts 2 WORLD.](figures/late-reply.svg)

*Figure 3. A late reply arrives twice. The id in the reply lets the client recognise the second copy as stale.*

<details><summary>Full program and its output</summary>

```java id="echo-full"
import java.io.IOException;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.SocketAddress;
import java.net.SocketTimeoutException;
import static java.nio.charset.StandardCharsets.UTF_8;

public class ReliableEcho {
    static final int TIMEOUT_MS = 200;
    static final int SLOW_REPLY_MS = 300;
    static final int MAX_ATTEMPTS = 3;

    private final DatagramSocket socket;
    private volatile boolean running = true;
    private int answered;

    ReliableEcho(DatagramSocket socket) {
        this.socket = socket;
    }

    // The server: "7 hello" comes back as "7 HELLO". The first reply is late on purpose.
    void serve() {
        boolean first = true;
        while (running) {
            DatagramPacket request = new DatagramPacket(new byte[512], 512);
            try {
                socket.receive(request);
                String[] parts = new String(request.getData(), 0, request.getLength(), UTF_8).split(" ", 2);
                if (first) {
                    first = false;
                    Thread.sleep(SLOW_REPLY_MS);
                }
                byte[] reply = (parts[0] + " " + parts[1].toUpperCase()).getBytes(UTF_8);
                socket.send(new DatagramPacket(reply, reply.length, request.getSocketAddress()));
                answered++;
            } catch (IOException e) {
                if (running) {
                    System.out.println("server error: " + e.getMessage());
                }
            } catch (InterruptedException e) {
                return;
            }
        }
    }

    void stop() {
        running = false;
        socket.close();   // a thread blocked in receive() gets a SocketException
    }

    static String call(DatagramSocket client, SocketAddress server, int id, String text) throws IOException {
        byte[] request = (id + " " + text).getBytes(UTF_8);
        System.out.println("send #" + id + " " + text);
        for (int attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
            if (attempt > 1) {
                System.out.println("  resend #" + id);
            }
            client.send(new DatagramPacket(request, request.length, server));
            try {
                while (true) {
                    DatagramPacket reply = new DatagramPacket(new byte[512], 512);
                    client.receive(reply);
                    String[] parts = new String(reply.getData(), 0, reply.getLength(), UTF_8).split(" ", 2);
                    if (Integer.parseInt(parts[0]) == id) {
                        System.out.println("  reply #" + id + " " + parts[1]);
                        return parts[1];
                    }
                    System.out.println("  ignore stale reply #" + parts[0]);
                }
            } catch (SocketTimeoutException e) {
                System.out.println("  no reply within " + TIMEOUT_MS + " ms");
            }
        }
        throw new IOException("no reply to #" + id + " after " + MAX_ATTEMPTS + " attempts");
    }

    public static void main(String[] args) throws Exception {
        InetAddress loopback = InetAddress.getLoopbackAddress();
        ReliableEcho server = new ReliableEcho(new DatagramSocket(0, loopback));
        Thread serverThread = Thread.ofVirtual().start(server::serve);
        try (DatagramSocket client = new DatagramSocket(0, loopback)) {
            client.setSoTimeout(TIMEOUT_MS);
            SocketAddress to = server.socket.getLocalSocketAddress();
            call(client, to, 1, "hello");
            call(client, to, 2, "world");
        }
        server.stop();
        serverThread.join();
        System.out.println("server answered " + server.answered + " requests");
    }
}
```

```text id="echo-out"
send #1 hello
  no reply within 200 ms
  resend #1
  reply #1 HELLO
send #2 world
  ignore stale reply #1
  reply #2 WORLD
server answered 3 requests
```

</details>

Two rules of protocol design follow from this run.

- **A retried request may be executed twice.** Echoing twice is harmless, because the request is *idempotent*: doing it twice has the same effect as doing it once. A request such as "add 100 rupees to the fines of member 101" is not idempotent. The server must remember the ids it has already executed and answer a repeated id from that memory instead of executing the request again.
- **Retries need a limit and a growing delay.** The client gives up after `MAX_ATTEMPTS` attempts and reports an error. Real clients also double the timeout after each failure and add a small random amount, so that many clients that failed together do not all retry at the same moment.

The server runs on its own virtual thread and loops on `receive`. It stops in a way that every server in this chapter copies. The stopping thread sets the `volatile` field `running` to false and closes the socket. Closing the socket makes a `receive` blocked in another thread throw a `SocketException`, and the loop checks `running` to tell this planned stop from a real error. Without `volatile`, the server thread might keep reading a stale `true` ([the Java memory model](/introduction-to-multithreading-in-java#volatile) explains why), and without closing the socket, it would stay blocked in `receive` forever.

<Quiz id="q5" />

## A chat server and its protocol {#chat}

A chat server forwards each message from a member to everybody. Over UDP no connections tell the server who is present, so membership must be part of the application protocol, and designing that protocol is most of the work.

The protocol here is text, one command per datagram, in UTF-8, and at most 1,024 bytes long.

| Client sends | Reply to the sender | Others hear |
|---|---|---|
| `JOIN name` | `WELCOME name` or `ERROR` | `* name joined` |
| `MSG text` | `name: text` | `name: text` |
| `LIST` | `MEMBERS alice, bob` | nothing |
| `PING` | `PONG` | nothing |
| `LEAVE` | `BYE name` | `* name left` |

A few decisions make this protocol dependable.

- **Every command gets a reply.** A client that hears nothing knows that its command or the answer was lost, and can repeat the command after a timeout. The scripted users in the program rely on this: each waits for its reply before taking the next step, which also makes the run repeatable.
- **A member is identified by its socket address**, the IP address and port its datagrams come from. This is convenient but weak, because UDP source addresses can be forged on many networks; a real service adds a session token or authentication.
- **Input is checked.** An empty or taken name is refused, a `MSG` from an address that has not joined gets `ERROR join first`, and an unknown command gets an error reply instead of being dropped silently.

The dispatch method is the protocol written as code. It runs while holding the server's lock, because a second thread, the sweeper shown in the next section, also changes the member map.

```java id="chat-handle"
    private synchronized void handle(String line, SocketAddress from) {
        String[] parts = line.split(" ", 2);
        String arg = parts.length > 1 ? parts[1] : "";
        Member sender = members.get(from);
        if (sender != null) {
            sender.lastSeen = System.nanoTime();         // any datagram is a sign of life
        }
        switch (parts[0]) {
            case "JOIN" -> join(from, arg);
            case "MSG" -> {
                if (sender == null) {
                    send(from, "ERROR join first");
                } else {
                    sendToAll(null, sender.name + ": " + arg);
                }
            }
            case "LIST" -> send(from, "MEMBERS " + String.join(", ", names()));
            case "PING" -> send(from, "PONG");
            case "LEAVE" -> leave(from, sender);
            default -> send(from, "ERROR unknown command");
        }
    }
```

**Fan-out is unicast.** The method `sendToAll` loops over the members and sends one datagram to each, so a message to a room of $n$ members costs $n$ datagrams. Two other mechanisms deliver one datagram to many receivers, and neither is used here. A **broadcast** goes to every machine on the local network: the socket needs the SO_BROADCAST option, which a `DatagramSocket` has switched on by default and a `DatagramChannel` must enable with `setOption` and `StandardSocketOptions.SO_BROADCAST`, and it sends to the all-ones address or to the subnet's broadcast address. Routers do not forward broadcasts, and IPv6 has none. A **multicast** goes to the members of a group address (in IPv4, an address whose first byte is 224 to 239; in IPv6, one beginning with `ff`). Receivers join the group with `MulticastSocket.joinGroup` or `DatagramChannel.join`, the sender sends a single copy, and the network replicates it as far as the routers are configured to. Both suit discovery on a local network, such as finding a printer, better than a chat across the internet.

<Quiz id="q6" />

## Keep-alive and silent members {#keepalive}

A UDP server gets no signal when a client crashes or loses its network; the client simply stops sending. The protocol therefore needs a **keep-alive**: each client sends `PING` at a fixed interval, every datagram from a member refreshes its `lastSeen` time, and a sweeper thread removes the members that have been silent for longer than a timeout and tells the others. The timeout should span several ping intervals, so that one or two lost pings do not evict a member that is still there. A chat client might ping every 15 seconds against a timeout of 45 seconds; the program scales this down to a timeout of 400 ms with a sweep every 100 ms, so that it finishes quickly.

The sweeper is a second thread, and starting it safely needs care.

- **Start a thread only after the state it reads is ready.** The server's `start()` method sets `running = true` and only then starts the receiver and the sweeper. A loop that tests `running` before anyone has set it reads `false` and ends at once. That is what happens when a cleanup thread is started from a constructor and the flag is set later, in another method.
- **Make the flag `volatile` and guard the shared map.** The flag `running` is written by one thread and read by others, so it is `volatile`. The member map is changed by both the receiver and the sweeper, so `handle` and `sweep` are both `synchronized`.
- **Measure intervals with `System.nanoTime()`.** `System.currentTimeMillis()` is wall-clock time and jumps when the clock is adjusted. `nanoTime` is meant for elapsed time: it is unrelated to the wall clock, never runs backwards on the usual JVMs and operating systems, and is used by subtracting two values, as the sweeper does.

In the scripted run, alice, bob and carol join, and carol first tries the name alice. Alice sends one message. Then alice and bob each send a `PING` every 100 ms for 8 rounds, while carol sends nothing. Bob asks for the member list and leaves, carol tries to send a message, and alice leaves. Each user then prints what it heard.

```text id="chat-out"
alice <- WELCOME alice
alice <- * bob joined
alice <- * carol joined
alice <- alice: hi all
alice <- * carol timed out
alice <- * bob left
alice <- BYE alice
bob <- WELCOME bob
bob <- * carol joined
bob <- alice: hi all
bob <- * carol timed out
bob <- MEMBERS alice, bob
bob <- BYE bob
carol <- ERROR name taken
carol <- WELCOME carol
carol <- alice: hi all
carol <- ERROR join first
PONGs: alice 8, bob 8
members at the end: []
```

Carol's last datagram was her `JOIN`. The sweeper looks every 100 ms, so it removes her at the first sweep after 400 ms of silence, between 400 and about 500 ms after she joined, and alice and bob are told. By the time bob asks, the list holds only alice and bob, and carol's later `MSG` is refused because the server has forgotten her. Carol herself is never told, and a client that suspects it was dropped can simply send `JOIN` again. Alice and bob each received 8 `PONG` replies, which the program counts instead of printing.

<details><summary>Full program</summary>

```java id="chat-full"
import java.io.IOException;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.SocketAddress;
import java.net.SocketTimeoutException;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import static java.nio.charset.StandardCharsets.UTF_8;

public class ChatServer {
    static final long TIMEOUT_MS = 400;
    static final long SWEEP_MS = 100;

    private static final class Member {
        final String name;
        long lastSeen = System.nanoTime();

        Member(String name) {
            this.name = name;
        }
    }

    private final DatagramSocket socket;
    private final Map<SocketAddress, Member> members = new LinkedHashMap<>();   // guarded by this
    private volatile boolean running;
    private Thread receiver;
    private Thread sweeper;

    ChatServer(DatagramSocket socket) {
        this.socket = socket;
    }

    void start() {
        running = true;                                  // set before either thread can read it
        receiver = Thread.ofVirtual().start(this::receiveLoop);
        sweeper = Thread.ofVirtual().start(this::sweepLoop);
    }

    void stop() throws InterruptedException {
        running = false;
        sweeper.interrupt();
        socket.close();
        receiver.join();
        sweeper.join();
    }

    private void receiveLoop() {
        while (running) {
            DatagramPacket packet = new DatagramPacket(new byte[1024], 1024);
            try {
                socket.receive(packet);
                handle(new String(packet.getData(), 0, packet.getLength(), UTF_8), packet.getSocketAddress());
            } catch (IOException e) {
                if (running) {
                    System.out.println("server error: " + e.getMessage());
                }
            }
        }
    }

    private synchronized void handle(String line, SocketAddress from) {
        String[] parts = line.split(" ", 2);
        String arg = parts.length > 1 ? parts[1] : "";
        Member sender = members.get(from);
        if (sender != null) {
            sender.lastSeen = System.nanoTime();         // any datagram is a sign of life
        }
        switch (parts[0]) {
            case "JOIN" -> join(from, arg);
            case "MSG" -> {
                if (sender == null) {
                    send(from, "ERROR join first");
                } else {
                    sendToAll(null, sender.name + ": " + arg);
                }
            }
            case "LIST" -> send(from, "MEMBERS " + String.join(", ", names()));
            case "PING" -> send(from, "PONG");
            case "LEAVE" -> leave(from, sender);
            default -> send(from, "ERROR unknown command");
        }
    }

    private void join(SocketAddress from, String name) {
        if (name.isBlank()) {
            send(from, "ERROR empty name");
            return;
        }
        if (names().contains(name)) {
            send(from, "ERROR name taken");
            return;
        }
        members.put(from, new Member(name));
        send(from, "WELCOME " + name);
        sendToAll(from, "* " + name + " joined");
    }

    private void leave(SocketAddress from, Member sender) {
        if (sender != null) {
            members.remove(from);
            send(from, "BYE " + sender.name);
            sendToAll(null, "* " + sender.name + " left");
        }
    }

    private void sweepLoop() {
        while (running) {
            try {
                Thread.sleep(SWEEP_MS);
            } catch (InterruptedException e) {
                return;
            }
            sweep();
        }
    }

    private synchronized void sweep() {
        long now = System.nanoTime();
        List<Member> silent = new ArrayList<>();
        members.values().removeIf(m -> {
            boolean gone = now - m.lastSeen > TIMEOUT_MS * 1_000_000;
            if (gone) {
                silent.add(m);
            }
            return gone;
        });
        for (Member m : silent) {
            sendToAll(null, "* " + m.name + " timed out");
        }
    }

    private List<String> names() {
        List<String> names = new ArrayList<>();
        for (Member m : members.values()) {
            names.add(m.name);
        }
        return names;
    }

    // Unicast fan-out: one datagram per member.
    private void sendToAll(SocketAddress except, String text) {
        for (SocketAddress address : members.keySet()) {
            if (!address.equals(except)) {
                send(address, text);
            }
        }
    }

    private void send(SocketAddress to, String text) {
        byte[] bytes = text.getBytes(UTF_8);
        try {
            socket.send(new DatagramPacket(bytes, bytes.length, to));
        } catch (IOException e) {
            System.out.println("send failed: " + e.getMessage());
        }
    }

    // ---------------------------------------------------------------- scripted users

    static final class User implements AutoCloseable {
        final String name;
        final DatagramSocket socket;
        final SocketAddress server;
        final List<String> heard = new ArrayList<>();
        int pongs;

        User(String name, SocketAddress server) throws IOException {
            this.name = name;
            this.server = server;
            this.socket = new DatagramSocket(0, InetAddress.getLoopbackAddress());
            socket.setSoTimeout(2000);
        }

        // Send one command and read until the reply that starts with `expect` arrives.
        void say(String command, String expect) throws IOException {
            byte[] bytes = command.getBytes(UTF_8);
            socket.send(new DatagramPacket(bytes, bytes.length, server));
            String line;
            do {
                line = read();                           // notices that arrive first are recorded too
            } while (!line.startsWith(expect));
        }

        String read() throws IOException {
            DatagramPacket packet = new DatagramPacket(new byte[1024], 1024);
            socket.receive(packet);
            String line = new String(packet.getData(), 0, packet.getLength(), UTF_8);
            if (line.equals("PONG")) {
                pongs++;
            } else {
                heard.add(line);
            }
            return line;
        }

        void drain() throws IOException {
            socket.setSoTimeout(200);
            try {
                while (true) {
                    read();
                }
            } catch (SocketTimeoutException e) {
                socket.setSoTimeout(2000);
            }
        }

        @Override
        public void close() {
            socket.close();
        }
    }

    public static void main(String[] args) throws Exception {
        ChatServer server = new ChatServer(new DatagramSocket(0, InetAddress.getLoopbackAddress()));
        server.start();
        SocketAddress address = server.socket.getLocalSocketAddress();
        try (User alice = new User("alice", address);
             User bob = new User("bob", address);
             User carol = new User("carol", address)) {
            alice.say("JOIN alice", "WELCOME");
            bob.say("JOIN bob", "WELCOME");
            carol.say("JOIN alice", "ERROR");
            carol.say("JOIN carol", "WELCOME");
            alice.say("MSG hi all", "alice: hi all");
            for (int round = 0; round < 8; round++) {    // carol stays silent for 800 ms
                alice.say("PING", "PONG");
                bob.say("PING", "PONG");
                Thread.sleep(100);
            }
            bob.say("LIST", "MEMBERS");
            bob.say("LEAVE", "BYE");
            carol.say("MSG still here?", "ERROR");
            alice.say("LEAVE", "BYE");
            for (User user : List.of(alice, bob, carol)) {
                user.drain();
                for (String line : user.heard) {
                    System.out.println(user.name + " <- " + line);
                }
            }
            System.out.println("PONGs: alice " + alice.pongs + ", bob " + bob.pongs);
        }
        server.stop();
        System.out.println("members at the end: " + server.names());
    }
}
```

</details>

<Quiz id="q7" />

## Stop-and-wait: a reliable file transfer {#stop-and-wait}

The last program sends a file over UDP and makes sure that every byte arrives exactly once and in order. The simplest scheme for this is **stop-and-wait ARQ** (automatic repeat request). The sender sends one packet and waits for the receiver to acknowledge it. If no acknowledgement arrives within a timeout, it sends the same packet again, and only after the acknowledgement does it send the next packet.

Each packet starts with a 5-byte header, made of a 1-byte type and a 4-byte sequence number, followed by the payload (Figure 4). The sender numbers its packets 0, 1, 2 and so on. Packet 0 is `INFO`, which carries the file name, the size and a hash, then come `DATA` packets with chunks of the file, and the last packet is `DONE`. The receiver answers each packet with an `ACK` that carries the same sequence number.

![Top: the packet layout. A DATA packet has a 1-byte type, a 4-byte sequence number and a chunk of up to 1,000 bytes; an ACK has the type and the same sequence number, 5 bytes in all. Below, a time line with the sender on the left and the receiver on the right. DATA 1 is acknowledged. The first DATA 2 is lost; after 200 ms the sender resends it and ACK 2 comes back. DATA 3 arrives and is stored, but ACK 3 is lost; after 200 ms the sender resends DATA 3, the receiver recognises the old sequence number, skips storing it and sends ACK 3 again.](figures/stop-and-wait.svg)

*Figure 4. The packet layout, and stop-and-wait recovering from a lost packet and from a lost acknowledgement.*

Sequence numbers are needed in both directions, for two different failures.

- **A lost ACK makes the sender repeat data.** The receiver has already stored packet 3, but the sender cannot know that, so it sends packet 3 again. The sequence number lets the receiver see that 3 is old, skip storing it and acknowledge it again. Without the number, it would write the chunk twice.
- **A late ACK can match the wrong packet.** If the ACK for packet 2 is only delayed, the sender times out and resends 2, and then two ACKs for 2 arrive, the second one after the sender has moved on to 3. If ACKs carried no number, the sender would take the second ACK as the acknowledgement of 3, and if packet 3 had been lost, the sender would move on to 4 without ever resending 3. The receiver, still waiting for 3, would refuse every copy of 4, and the transfer would fail although the link works. With the number, the sender ignores every ACK for another packet, as the echo client [ignored the stale reply](#retries).

For stop-and-wait on a single link that never reorders packets, a sequence number of one bit would be enough; this is the alternating-bit protocol. On the internet packets can be delayed and reordered, so the program uses a full 32-bit number.

On loopback with only one packet in flight nothing is lost (loopback drops datagrams only when a receiver's buffer is full), so the program loses two on purpose: the sender skips its first copy of `DATA 2`, and the receiver skips its first `ACK 3`. Here is the sender's loop.

```java id="send-reliably"
        void sendReliably(byte[] bytes, String what) throws IOException {
            int seq = ByteBuffer.wrap(bytes).getInt(1);
            DatagramPacket packet = new DatagramPacket(bytes, bytes.length, receiver);
            for (int attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
                String label = (attempt == 1 ? "S: " : "S: resend ") + what;
                if (dropOnce.remove(seq)) {
                    log(label + ", lost");
                } else {
                    log(label);
                    socket.send(packet);
                }
                if (awaitAck(seq)) {
                    return;
                }
                log("S: no ACK " + seq + " within " + TIMEOUT_MS + " ms");
            }
            throw new IOException("gave up on " + what);
        }
```

`awaitAck` waits until a deadline 200 ms after the send and returns true only for an `ACK` whose sequence number is `seq`. Any other datagram is logged and ignored, and the wait continues towards the same deadline, so a stream of stray datagrams cannot keep the sender waiting forever. The echo client earlier restarts its 200 ms wait after each stale reply, which is harmless with one stale reply but is the weakness this deadline removes. The receiver keeps the sequence number it expects next. A packet with that number is stored and acknowledged, and a packet with a smaller number is a duplicate, which is only acknowledged again. The program prints both sides' log.

```text id="transfer-out"
S: INFO 0 (2400 bytes)
R: got INFO outbox/notes.txt -> inbox/notes.txt, ACK 0
S: got ACK 0
S: DATA 1 (1000 bytes)
R: got DATA 1 (1000 bytes), ACK 1
S: got ACK 1
S: DATA 2 (1000 bytes), lost
S: no ACK 2 within 200 ms
S: resend DATA 2 (1000 bytes)
R: got DATA 2 (1000 bytes), ACK 2
S: got ACK 2
S: DATA 3 (400 bytes)
R: got DATA 3 (400 bytes), ACK 3 lost
S: no ACK 3 within 200 ms
S: resend DATA 3 (400 bytes)
R: duplicate 3, ACK 3 again
S: got ACK 3
S: DONE 4
R: got DONE 4, 2400 bytes, SHA-256 matches, ACK 4
S: got ACK 4
S: transfer complete
files identical: true
../../.bashrc would be saved as inbox/.bashrc
```

<details><summary>Full program</summary>

```java id="transfer-full"
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.SocketAddress;
import java.net.SocketTimeoutException;
import java.nio.ByteBuffer;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.HexFormat;
import java.util.List;
import java.util.Set;
import static java.nio.charset.StandardCharsets.UTF_8;

public class FileTransfer {
    static final byte INFO = 1, DATA = 2, DONE = 3, ACK = 4;
    static final int CHUNK = 1000;
    static final int TIMEOUT_MS = 200;
    static final int MAX_ATTEMPTS = 5;

    static final List<String> log = Collections.synchronizedList(new ArrayList<>());

    static void log(String line) {
        log.add(line);
    }

    static byte[] packet(byte type, int seq, byte[] payload) {
        return ByteBuffer.allocate(5 + payload.length).put(type).putInt(seq).put(payload).array();
    }

    static String sha256(Path file) throws IOException, NoSuchAlgorithmException {
        MessageDigest md = MessageDigest.getInstance("SHA-256");
        try (InputStream in = Files.newInputStream(file)) {
            byte[] chunk;
            while ((chunk = in.readNBytes(CHUNK)).length > 0) {
                md.update(chunk);
            }
        }
        return HexFormat.of().formatHex(md.digest());
    }

    // Keep only the last name element: "../../x" must not escape the inbox.
    static Path safeTarget(Path inbox, String announced) throws IOException {
        Path name = Path.of(announced).getFileName();
        if (name == null || name.toString().equals("..") || name.toString().equals(".")) {
            throw new IOException("bad file name: " + announced);
        }
        return inbox.resolve(name);
    }

    // ---------------------------------------------------------------- the sender

    static final class Sender {
        final DatagramSocket socket;
        final SocketAddress receiver;
        final Set<Integer> dropOnce;                     // sequence numbers whose first copy is "lost"

        Sender(DatagramSocket socket, SocketAddress receiver, Set<Integer> dropOnce) {
            this.socket = socket;
            this.receiver = receiver;
            this.dropOnce = dropOnce;
        }

        void send(Path file) throws IOException, NoSuchAlgorithmException {
            long size = Files.size(file);
            String info = file + "\n" + size + "\n" + sha256(file);
            int seq = 0;
            sendReliably(packet(INFO, seq++, info.getBytes(UTF_8)), "INFO 0 (" + size + " bytes)");
            try (InputStream in = Files.newInputStream(file)) {
                byte[] chunk;
                while ((chunk = in.readNBytes(CHUNK)).length > 0) {
                    sendReliably(packet(DATA, seq, chunk), "DATA " + seq + " (" + chunk.length + " bytes)");
                    seq++;
                }
            }
            sendReliably(packet(DONE, seq, new byte[0]), "DONE " + seq);
            log("S: transfer complete");                // only after DONE is acknowledged
        }

        void sendReliably(byte[] bytes, String what) throws IOException {
            int seq = ByteBuffer.wrap(bytes).getInt(1);
            DatagramPacket packet = new DatagramPacket(bytes, bytes.length, receiver);
            for (int attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
                String label = (attempt == 1 ? "S: " : "S: resend ") + what;
                if (dropOnce.remove(seq)) {
                    log(label + ", lost");
                } else {
                    log(label);
                    socket.send(packet);
                }
                if (awaitAck(seq)) {
                    return;
                }
                log("S: no ACK " + seq + " within " + TIMEOUT_MS + " ms");
            }
            throw new IOException("gave up on " + what);
        }

        boolean awaitAck(int seq) throws IOException {
            long deadline = System.nanoTime() + TIMEOUT_MS * 1_000_000L;
            while (true) {
                long left = (deadline - System.nanoTime()) / 1_000_000;
                if (left <= 0) {
                    return false;
                }
                socket.setSoTimeout((int) left);           // a stray reply does not restart the clock
                DatagramPacket reply = new DatagramPacket(new byte[16], 16);
                try {
                    socket.receive(reply);
                } catch (SocketTimeoutException e) {
                    return false;
                }
                ByteBuffer in = ByteBuffer.wrap(reply.getData(), 0, reply.getLength());
                if (reply.getLength() == 5 && in.get() == ACK && in.getInt() == seq) {
                    log("S: got ACK " + seq);
                    return true;
                }
                log("S: ignore stray reply");             // wrong type or an old sequence number
            }
        }
    }

    // ---------------------------------------------------------------- the receiver

    static final class Receiver {
        final DatagramSocket socket;
        final Path inbox;
        final Set<Integer> dropAckOnce;
        volatile boolean running = true;
        SocketAddress peer;
        int expected;
        long size;
        String hash;
        Path target;
        Path partial;
        OutputStream out;
        MessageDigest md;
        long received;

        Receiver(DatagramSocket socket, Path inbox, Set<Integer> dropAckOnce) {
            this.socket = socket;
            this.inbox = inbox;
            this.dropAckOnce = dropAckOnce;
        }

        void run() {
            while (running) {
                DatagramPacket packet = new DatagramPacket(new byte[5 + CHUNK], 5 + CHUNK);
                try {
                    socket.receive(packet);
                    handle(packet);
                } catch (IOException | NoSuchAlgorithmException e) {
                    if (running) {
                        log("R: error: " + e.getMessage());
                    }
                }
            }
        }

        void handle(DatagramPacket packet) throws IOException, NoSuchAlgorithmException {
            SocketAddress from = packet.getSocketAddress();
            if (peer != null && !peer.equals(from)) {
                return;                                   // a stranger's datagram
            }
            ByteBuffer in = ByteBuffer.wrap(packet.getData(), 0, packet.getLength());
            byte type = in.get();
            int seq = in.getInt();
            byte[] payload = new byte[in.remaining()];
            in.get(payload);
            if (seq < expected) {                         // a copy we already have: our ACK was lost
                log("R: duplicate " + seq + ", ACK " + seq + " again");
                ack(seq, from);
                return;
            }
            if (seq > expected) {
                return;                                   // cannot happen with one packet in flight
            }
            String done = switch (type) {
                case INFO -> startFile(from, new String(payload, UTF_8));
                case DATA -> appendChunk(payload);
                case DONE -> finishFile();
                default -> throw new IOException("unknown type " + type);
            };
            expected++;
            if (dropAckOnce.remove(seq)) {
                log("R: got " + done + ", ACK " + seq + " lost");
            } else {
                log("R: got " + done + ", ACK " + seq);
                ack(seq, from);
            }
        }

        String startFile(SocketAddress from, String info) throws IOException, NoSuchAlgorithmException {
            String[] lines = info.split("\n");
            peer = from;
            target = safeTarget(inbox, lines[0]);
            size = Long.parseLong(lines[1]);
            hash = lines[2];
            partial = inbox.resolve(target.getFileName() + ".part");
            out = Files.newOutputStream(partial);
            md = MessageDigest.getInstance("SHA-256");
            return "INFO " + lines[0] + " -> " + target;
        }

        String appendChunk(byte[] chunk) throws IOException {
            out.write(chunk);
            md.update(chunk);
            received += chunk.length;
            return "DATA " + (expected) + " (" + chunk.length + " bytes)";
        }

        String finishFile() throws IOException {
            out.close();
            boolean sameHash = HexFormat.of().formatHex(md.digest()).equals(hash);
            if (received != size || !sameHash) {
                Files.delete(partial);
                throw new IOException("integrity check failed");
            }
            Files.move(partial, target);
            return "DONE " + expected + ", " + received + " bytes, SHA-256 matches";
        }

        void ack(int seq, SocketAddress to) throws IOException {
            byte[] bytes = packet(ACK, seq, new byte[0]);
            socket.send(new DatagramPacket(bytes, bytes.length, to));
        }

        void stop() {
            running = false;
            socket.close();
        }
    }

    public static void main(String[] args) throws Exception {
        Path outbox = Files.createDirectories(Path.of("outbox"));
        Path inbox = Files.createDirectories(Path.of("inbox"));
        StringBuilder text = new StringBuilder();
        for (int i = 1; i <= 100; i++) {
            text.append("line %03d: stop and wait\n".formatted(i));   // 24 bytes per line
        }
        Path file = Files.writeString(outbox.resolve("notes.txt"), text, UTF_8);

        InetAddress loopback = InetAddress.getLoopbackAddress();
        Receiver receiver = new Receiver(new DatagramSocket(0, loopback), inbox, new HashSet<>(Set.of(3)));
        Thread receiverThread = Thread.ofVirtual().start(receiver::run);
        try (DatagramSocket socket = new DatagramSocket(0, loopback)) {
            Sender sender = new Sender(socket, receiver.socket.getLocalSocketAddress(), new HashSet<>(Set.of(2)));
            sender.send(file);
        }
        receiver.stop();
        receiverThread.join();
        log.forEach(System.out::println);
        System.out.println("files identical: " + (Files.mismatch(file, inbox.resolve("notes.txt")) == -1));
        System.out.println("../../.bashrc would be saved as " + safeTarget(inbox, "../../.bashrc"));
    }
}
```

</details>

The first copy of `DATA 2` is lost, so no ACK comes back, and after 200 ms the sender resends it. `DATA 3` arrives, but its ACK is lost. The sender resends `DATA 3`, and the receiver recognises sequence number 3 as one it already has, acknowledges it again and does not write the chunk a second time. The sender reports success only after `DONE` is acknowledged, because only then does it know that the receiver has the whole file and has checked it.

Stop-and-wait is simple but slow. The sender has at most one chunk in flight, so it moves one chunk per round trip, whatever the speed of the link. With 1,000-byte chunks and a round trip of 50 ms, the throughput is

$$
\frac{1{,}000 \text{ bytes}}{0.05 \text{ s}} = 20{,}000 \text{ bytes/s},
$$

even on a gigabit link. Sliding-window protocols such as Go-Back-N and selective repeat keep several packets in flight to fill the link, and TCP uses a window too; [TCP flow and congestion control](/getting-a-feel-of-tcp-flow-control-and-congestion-control) compares them.

**Problem.** A sender uses stop-and-wait with 1,200-byte chunks over a path with an 80 ms round trip. Nothing is lost. How long does it take to send a 6,000,000-byte file, counting only the `DATA` packets, and what throughput does that give?

> [!SOLUTION] Show solution
>
> 1. The file needs
>
>    $$
>    6{,}000{,}000 / 1{,}200 = 5{,}000 \text{ chunks}.
>    $$
>
> 2. Each chunk costs one round trip, so the transfer takes
>
>    $$
>    5{,}000 \times 0.08 \text{ s} = 400 \text{ s}.
>    $$
>
> 3. The throughput is one chunk per round trip:
>
>    $$
>    \frac{1{,}200 \text{ bytes}}{0.08 \text{ s}} = 15{,}000 \text{ bytes/s}.
>    $$
>
>    The speed of the link does not appear anywhere in the calculation.

<Quiz id="q8" />

## Chunks, hashes and file names {#integrity}

A few more details make the transfer safe.

**Read the file in chunks.** The sender reads with `in.readNBytes(CHUNK)`, which keeps reading until it has `CHUNK` bytes or the file ends, and it stops when the method returns an empty array. Reading the whole file with a single `read(buffer)` into an array as large as the file fails in two ways: `read` may return fewer bytes than were asked for, and an array has an `int` length, so a file over 2 GB cannot be held at all. The 2,400-byte test file becomes $\lceil 2{,}400 / 1{,}000 \rceil = 3$ chunks of 1,000, 1,000 and 400 bytes. With its header each `DATA` packet is at most 1,005 bytes, well below the 1,232 bytes that fit in one IPv6 packet on any link.

**Check the whole file end to end.** UDP's 16-bit checksum catches most damaged datagrams, but it is weak, it is optional in IPv4, and it says nothing about mistakes in the programs at either end, such as a chunk written twice or one skipped. The sender therefore puts the SHA-256 hash of the file in `INFO`. The receiver hashes each chunk as it accepts it, so duplicates are never hashed or written, writes the data to a `.part` file, and on `DONE` compares the size and the hash before it renames the file to its real name. This is the end-to-end argument: only the endpoints can check that the transfer as a whole is correct, whatever the layers below promise. MD5 would also catch accidental damage, but it is broken against deliberate tampering, so SHA-256 is the better default. Against an attacker who can change packets, a hash sent over the same channel proves nothing, since the attacker can change the hash as well; that needs a signature or an encrypted channel such as DTLS.

**Treat the file name as untrusted input.** The name in `INFO` comes from the network. A receiver that saves to `new File(inbox, name)` lets a sender write anywhere it likes with a name such as `../../.bashrc`. This receiver keeps only the last element of the path with `Path.getFileName()`, refuses `.` and `..`, and resolves the result inside its inbox, as the last line of the output shows. It also accepts packets only from the address that sent `INFO`, so a stranger cannot inject chunks into a transfer.

**The last ACK needs care too.** If the ACK for `DONE` is lost, the sender resends `DONE` to a receiver that may already consider the transfer finished. The receiver therefore keeps answering duplicates for a while after the transfer, as this one does until the program stops it. TCP handles the same problem with its TIME_WAIT state.

## From stop-and-wait to TCP {#beyond}

The file transfer is a small version of what TCP does inside the operating system: sequence numbers, acknowledgements, retransmission on timeout and duplicate detection. TCP adds a sliding window, flow control, congestion control and a byte stream without message boundaries. [The TCP chapter](/socket-programming-in-java-understanding-tcp-communication) builds the same echo server, chat and file transfer on top of it.

**Problem.** Change the file transfer so that the receiver also loses its first `ACK 0`. Which lines of the log change, and why does the receiver not open its `.part` file twice?

> [!SOLUTION] Show solution
>
> 1. The receiver accepts `INFO 0`, opens the `.part` file, moves its expected number to 1 and drops its `ACK 0`. The log shows `ACK 0 lost` on the receiver's `INFO` line.
>
> 2. The sender hears nothing for 200 ms, logs `no ACK 0 within 200 ms` and resends `INFO 0`.
>
> 3. The receiver sees sequence number 0, which is smaller than the 1 it expects, so it logs a duplicate and sends `ACK 0` again without calling `startFile`. The `.part` file is opened only once.
>
> 4. The sender logs `got ACK 0` and continues as before, so the rest of the log is unchanged.
