---
title: "HTTP in Java: HttpClient and the JDK HTTP Server"
slug: "http-client-and-server"
date: "2026-12-14"
updated: "2026-12-14"
description: "HTTP is a request and response protocol on top of TCP, and the JDK ships both ends of it. This chapter builds small servers with HttpServer and talks to them with HttpClient: handlers, routing, status codes, body handlers, timeouts, sendAsync and handlers on virtual threads."
tags: [java, http, httpclient, httpserver, networking, rest, completablefuture, virtual-threads]
series: "Java"
series_order: 77
teaches: [http-request-response-model, jdk-httpserver, java-net-http-client, http-body-handlers, httpclient-sendasync, http-server-on-virtual-threads]
mentions: [http-methods-safety-idempotency, http-response-streams, completablefuture-composition, completablefuture-timeouts, virtual-thread-executor, executor-shutdown, thread-per-connection, binding-loopback-vs-wildcard, try-with-resources, records, restcontroller-and-request-mapping]
prerequisites: [serversocket-accept, socket-streams, completablefuture-composition, virtual-thread-executor, try-with-resources]
merged_from: []
---

Most programs that talk over a network speak HTTP. A browser loading a page, a phone app that lists your library loans and one service asking another for a price all send an HTTP request and wait for an HTTP response. The [TCP chapter](/socket-programming-in-java-understanding-tcp-communication) built servers on raw sockets, where the two sides had to invent their own message format and [their own framing](/socket-programming-in-java-understanding-tcp-communication#framing). HTTP is a message format that everyone already agrees on, and the JDK ships both ends of it: `java.net.http.HttpClient` sends requests, and `com.sun.net.httpserver.HttpServer` answers them.

Every program in this chapter is one file. It starts a small server on the loopback address, sends that server a few requests with the client, prints what came back and stops the server. The server asks the operating system for port 0, which means "any free port", so the programs never collide with anything else on the machine and nothing keeps listening after they exit. On a real network the server and the client would be separate programs on different machines, and the code on each side would stay the same.

**Prerequisites:** [TCP sockets in Java](/socket-programming-in-java-understanding-tcp-communication) for connections, ports and the loopback address, [CompletableFuture](/completablefuture-async-pipelines) for asynchronous pipelines, and [virtual threads](/java-virtual-threads) for the last server.

## HTTP in one page {#http-basics}

HTTP runs on top of a TCP connection ([how TCP sets one up](/introduction-to-tcp-transmission-control-protocol)). The client opens the connection and sends a **request**. The server sends back exactly one **response** to it. In HTTP/1.1 both messages are plain text up to the body, which makes them easy to read (Figure 1).

A request starts with a **request line** of three parts: the method (`GET`), the target, which is a path with an optional query string after a question mark (`/books?id=101`), and the protocol version. Header lines follow, one `Name: value` pair per line; header names are case-insensitive. An empty line ends the headers, and the optional body comes after it. A `GET` normally has no body, while a `POST` carries the data it submits.

A response has the same shape. Its first line is the **status line**: the version, a three-digit status code and a short reason phrase such as `OK`. Then come headers, an empty line and the body.

![Two boxes of monospaced text. The request box shows the request line GET /books?id=101 HTTP/1.1, the header lines Host: library.example and Accept: text/plain, and an empty line that ends the headers; the request has no body. The response box shows the status line HTTP/1.1 200 OK, the header lines Content-Type: text/plain and Content-Length: 14, an empty line, and the body 101 The Hobbit, which is 14 bytes long. Labels on the right name each part.](figures/http-message.svg)

*Figure 1. One request and its response. The empty line separates the headers from the body; Content-Length says where the body ends.*

The connection stays open after a response, because HTTP/1.1 reuses one connection for many requests by default. So the receiver needs to know where a body ends. There are two ways to tell it. The sender either states the size in a `Content-Length` header, as in Figure 1, or uses **chunked** transfer encoding, where the body travels in pieces, each preceded by its size, and a piece of size 0 marks the end. Chunked encoding lets a server start sending before it knows how long the body will be.

**Status codes.** The first digit gives the class of the response, and a client must understand at least the class. A client that receives a code it does not know, such as 299, treats it like the first code of its class, here 200.

| Class | Meaning | Common codes |
|---|---|---|
| 1xx | informational, the exchange continues | 100 Continue, 101 Switching Protocols |
| 2xx | success | 200 OK, 201 Created, 204 No Content |
| 3xx | redirection, look elsewhere | 301 Moved Permanently, 304 Not Modified |
| 4xx | client error, the request is wrong | 400 Bad Request, 404 Not Found, 405 Method Not Allowed |
| 5xx | server error, the server failed | 500 Internal Server Error, 503 Service Unavailable |

The difference between 4xx and 5xx tells you whom to blame. A 4xx response means the client should change the request before trying again. A 5xx response means the request may have been fine and the server failed to handle it.

**Methods, safe and idempotent.** A method is **safe** if the client asks for no change on the server, so a safe request only reads. A method is **idempotent** if sending the same request twice has the same effect on the server's state as sending it once.

| Method | Use | Safe | Idempotent |
|---|---|---|---|
| GET | read | yes | yes |
| HEAD | read headers only | yes | yes |
| OPTIONS | list allowed methods | yes | yes |
| PUT | replace with the body | no | yes |
| DELETE | remove | no | yes |
| POST | create, process | no | no |
| PATCH | change a part | no | no |

A particular `PATCH` may happen to be idempotent, but HTTP does not promise it.

Idempotence is a statement about the server's state, and it says nothing about the response. Deleting book 101 twice may return 204 the first time and 404 the second, yet after either request the book is gone. The property matters when a connection breaks before the response arrives. The client then cannot know whether the server acted. Sending a `PUT` or `DELETE` again is harmless, while sending a `POST` again may create a second loan. Every safe method is idempotent, but `PUT` and `DELETE` show that the converse fails. The [UDP chapter](/socket-programming-in-java-understanding-udp-communication#retries) met the same property when a client sent a timed-out request again.

<Quiz id="q1" />

## A minimal server {#minimal-server}

`HttpServer` lives in the `jdk.httpserver` module, in the package `com.sun.net.httpserver`, and has been part of the JDK since Java 6. It belongs to the JDK rather than to the Java SE specification, but it is a supported and exported API, unlike the internal `sun.*` packages. A server needs an address to listen on, at least one **context** that maps a path to a handler, and a call to `start()`. The first program does all three and then sends four requests to itself.

```java id="hello-main"
    public static void main(String[] args) throws IOException, InterruptedException {
        HttpServer server = HttpServer.create(
                new InetSocketAddress(InetAddress.getLoopbackAddress(), 0), 0);   // port 0: any free port
        server.createContext("/hello", exchange -> {
            String text = "You sent " + exchange.getRequestMethod() + " " + exchange.getRequestURI();
            byte[] body = text.getBytes(StandardCharsets.UTF_8);
            exchange.getResponseHeaders().set("Content-Type", "text/plain; charset=utf-8");
            exchange.sendResponseHeaders(200, body.length);
            exchange.getResponseBody().write(body);
            exchange.close();                                    // always end the exchange
        });
        server.start();
        String base = "http://127.0.0.1:" + server.getAddress().getPort();
        try (HttpClient client = HttpClient.newHttpClient()) {
            for (String path : new String[] {"/hello", "/hello/again?lang=en", "/helloworld", "/missing"}) {
                HttpRequest request = HttpRequest.newBuilder(URI.create(base + path)).build();
                HttpResponse<String> response = client.send(request, BodyHandlers.ofString());
                System.out.println(path + " -> " + response.statusCode() + " " + response.version()
                        + ", " + response.headers().firstValue("Content-Type").orElse("no type"));
                System.out.println("    " + response.body());
            }
        } finally {
            server.stop(0);
        }
    }
```

<details><summary>Full program</summary>

```java id="hello-full" title="HelloHttp.java"
import com.sun.net.httpserver.HttpServer;
import java.io.IOException;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.URI;
import java.net.http.HttpClient;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.net.http.HttpResponse.BodyHandlers;
import java.nio.charset.StandardCharsets;

public class HelloHttp {
    public static void main(String[] args) throws IOException, InterruptedException {
        HttpServer server = HttpServer.create(
                new InetSocketAddress(InetAddress.getLoopbackAddress(), 0), 0);   // port 0: any free port
        server.createContext("/hello", exchange -> {
            String text = "You sent " + exchange.getRequestMethod() + " " + exchange.getRequestURI();
            byte[] body = text.getBytes(StandardCharsets.UTF_8);
            exchange.getResponseHeaders().set("Content-Type", "text/plain; charset=utf-8");
            exchange.sendResponseHeaders(200, body.length);
            exchange.getResponseBody().write(body);
            exchange.close();                                    // always end the exchange
        });
        server.start();
        String base = "http://127.0.0.1:" + server.getAddress().getPort();
        try (HttpClient client = HttpClient.newHttpClient()) {
            for (String path : new String[] {"/hello", "/hello/again?lang=en", "/helloworld", "/missing"}) {
                HttpRequest request = HttpRequest.newBuilder(URI.create(base + path)).build();
                HttpResponse<String> response = client.send(request, BodyHandlers.ofString());
                System.out.println(path + " -> " + response.statusCode() + " " + response.version()
                        + ", " + response.headers().firstValue("Content-Type").orElse("no type"));
                System.out.println("    " + response.body());
            }
        } finally {
            server.stop(0);
        }
    }
}
```

</details>

Here is what each step does.

- `HttpServer.create(address, 0)` opens the listening socket. The address is the loopback address with port 0, so the operating system picks a free port, and `server.getAddress().getPort()` reports which one. The second argument is the [backlog](/socket-programming-in-java-understanding-tcp-communication#accept), the number of connections that may wait to be accepted; 0 asks for the system's default.
- `createContext("/hello", handler)` connects a path to an `HttpHandler`. That interface has one method, `handle(HttpExchange)`, which may throw `IOException`, so a lambda can implement it.
- An `HttpExchange` is one request together with its response. The handler reads the request through `getRequestMethod()`, `getRequestURI()`, `getRequestHeaders()` and `getRequestBody()`, and writes the response through `getResponseHeaders()`, `sendResponseHeaders(...)` and `getResponseBody()`.
- `start()` starts a background thread, the dispatcher, which accepts connections and hands each request to the matching handler. `stop(0)` closes the listening socket and all open connections; its argument is the most seconds to wait for exchanges that are still running.
- The client half sends a `GET` for each path and prints the status code, the protocol version, the `Content-Type` header and the body. [The client section](#client) explains it.

```text id="hello-out" output-of="HelloHttp"
/hello -> 200 HTTP_1_1, text/plain; charset=utf-8
    You sent GET /hello
/hello/again?lang=en -> 200 HTTP_1_1, text/plain; charset=utf-8
    You sent GET /hello/again?lang=en
/helloworld -> 200 HTTP_1_1, text/plain; charset=utf-8
    You sent GET /helloworld
/missing -> 404 HTTP_1_1, text/html
    <h1>404 Not Found</h1>No context found for request
```

The request for `/hello/again?lang=en` reached the same handler, because a context matches every path that begins with its own path, and `getRequestURI()` returned the path together with the query string. When several contexts match, the one with the longest path wins. Up to Java 26 the built-in server compares plain strings, so on the Java 25 used here `/helloworld` reached the handler as well, although it is a different word. Java 27 switched to matching whole path segments, so there `/hello` no longer matches `/helloworld`; the API allows either rule, so a handler that cares checks the path itself. The request for `/missing` matched no context, so the server answered by itself with a 404 and a short HTML page, and no handler of ours ran. The version `HTTP_1_1` comes up again in [the last section](#beyond).

### What a handler must do {#contract}

Every handler goes through the same steps in the same order (Figure 2). It reads what it needs from the request, sets the response headers, calls `sendResponseHeaders(status, length)`, writes the body and closes the exchange.

![A vertical flow of five boxes joined by arrows: read the request (method, URI, headers, body); set response headers; sendResponseHeaders(status, length), which writes the status line and headers; write the body to getResponseBody(); close the exchange. Beside the third box, three cases for length: a positive n sends Content-Length: n and exactly n bytes must follow; 0 sends the body chunked, of any length; −1 means there is no body.](figures/exchange.svg)

*Figure 2. The steps of a handler. After sendResponseHeaders the status and headers are on the wire and can no longer change.*

`sendResponseHeaders` writes the status line and the headers to the connection at once, which is why every header must be set before it. Its second argument says how the body will be framed, and it is easy to misread.

- A positive length $n$ sends `Content-Length: n`, and the handler must then write exactly $n$ bytes.
- A length of 0 means "unknown length". The server uses chunked encoding, and the handler may write any number of bytes, including none.
- A length of −1 means "no body at all", which is right for a 204 response or a reply to `HEAD`.

The last step matters most. Closing the exchange, or the stream from `getResponseBody()`, ends the response; with chunked encoding it sends the final chunk of size 0. A handler that forgets to close leaves the client waiting for the rest of a body that never comes, and the connection cannot be reused. Exceptions are the usual way to forget, which is why [the next program](#routing) catches them inside the handler.

One more default deserves attention now. Unless you give the server an executor, every handler runs on the dispatcher thread itself, one exchange at a time. A handler that sleeps or waits on a slow database therefore stalls every other client. [Handlers on virtual threads](#virtual-threads) fixes that with one line.

<Quiz id="q2" />

<Quiz id="q3" />

## Routing and query parameters {#routing}

A context only gives you a path prefix. Everything below it, such as which method was used, what follows the prefix and what the query string says, is up to the handler. A small library service shows the usual pattern: one context for `/books`, a switch on the method, and the query string for the book's catalogue number.

```java id="books-handler"
    static void handleBooks(HttpExchange exchange) throws IOException {
        Reply reply;
        try {
            reply = switch (exchange.getRequestMethod()) {
                case "GET" -> find(query(exchange.getRequestURI().getRawQuery()).get("id"));
                case "POST" -> add(exchange);
                default -> {
                    exchange.getResponseHeaders().set("Allow", "GET, POST");
                    yield new Reply(405, "use GET or POST");
                }
            };
        } catch (NumberFormatException e) {
            reply = new Reply(400, "bad id");
        } catch (RuntimeException e) {
            reply = new Reply(500, "server error: " + e.getClass().getSimpleName());
        }
        byte[] body = reply.text().getBytes(StandardCharsets.UTF_8);
        exchange.getResponseHeaders().set("Content-Type", "text/plain; charset=utf-8");
        exchange.sendResponseHeaders(reply.status(), body.length);
        try (OutputStream out = exchange.getResponseBody()) {
            out.write(body);
        }
    }
```

The handler builds a `Reply`, a [record](/java-records) holding a status code and a text, and sends it in one place at the end, so there is exactly one call to `sendResponseHeaders` on every path through the code.

- A `GET` reads the `id` parameter from the query string. The helper `query` splits the **raw** query on `&` and `=` and decodes each part with `URLDecoder`. Decoding has to come after splitting: `getQuery()` decodes first, so a title sent as `Tom%26Jerry` would turn into `Tom&Jerry` and be split in the wrong place.
- A `POST` reads the request body with `getRequestBody().readAllBytes()`, expects `id,title`, stores the book and answers 201 with a `Location` header that points at the new book.
- Any other method gets 405 together with an `Allow` header that lists the methods that work, as HTTP requires for that status.
- A `NumberFormatException` from a bad id becomes 400. Any other `RuntimeException` becomes 500, because it means the handler has a bug.

The full program also registers a second context, `/crash`, whose handler throws an exception that nothing catches, and sends a mix of good and bad requests.

<details><summary>Full program</summary>

```java id="books-full" title="LibraryServer.java"
import com.sun.net.httpserver.HttpExchange;
import com.sun.net.httpserver.HttpServer;
import java.io.IOException;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.URI;
import java.net.URLDecoder;
import java.net.http.HttpClient;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;

public class LibraryServer {
    record Reply(int status, String text) { }

    private static final Map<Integer, String> CATALOG = new ConcurrentHashMap<>(
            Map.of(101, "The Hobbit", 102, "Dune"));

    static void handleBooks(HttpExchange exchange) throws IOException {
        Reply reply;
        try {
            reply = switch (exchange.getRequestMethod()) {
                case "GET" -> find(query(exchange.getRequestURI().getRawQuery()).get("id"));
                case "POST" -> add(exchange);
                default -> {
                    exchange.getResponseHeaders().set("Allow", "GET, POST");
                    yield new Reply(405, "use GET or POST");
                }
            };
        } catch (NumberFormatException e) {
            reply = new Reply(400, "bad id");
        } catch (RuntimeException e) {
            reply = new Reply(500, "server error: " + e.getClass().getSimpleName());
        }
        byte[] body = reply.text().getBytes(StandardCharsets.UTF_8);
        exchange.getResponseHeaders().set("Content-Type", "text/plain; charset=utf-8");
        exchange.sendResponseHeaders(reply.status(), body.length);
        try (OutputStream out = exchange.getResponseBody()) {
            out.write(body);
        }
    }

    static Reply find(String id) {
        String title = CATALOG.get(Integer.parseInt(id));
        return title == null ? new Reply(404, "no book " + id) : new Reply(200, id + " " + title);
    }

    static Reply add(HttpExchange exchange) throws IOException {
        String form = new String(exchange.getRequestBody().readAllBytes(), StandardCharsets.UTF_8);
        String[] fields = form.split(",", 2);       // "103,Emma" -> ["103", "Emma"]
        int id = Integer.parseInt(fields[0]);
        CATALOG.put(id, fields[1]);
        exchange.getResponseHeaders().set("Location", "/books?id=" + id);
        return new Reply(201, "added " + id);
    }

    static Map<String, String> query(String rawQuery) {
        Map<String, String> params = new HashMap<>();
        if (rawQuery == null) {
            return params;
        }
        for (String pair : rawQuery.split("&")) {
            String[] keyValue = pair.split("=", 2);
            String value = keyValue.length == 2 ? keyValue[1] : "";
            params.put(URLDecoder.decode(keyValue[0], StandardCharsets.UTF_8),
                    URLDecoder.decode(value, StandardCharsets.UTF_8));
        }
        return params;
    }

    static String send(HttpClient client, String base, String[] call) throws InterruptedException {
        HttpRequest.BodyPublisher body = call[2].isEmpty()
                ? HttpRequest.BodyPublishers.noBody()
                : HttpRequest.BodyPublishers.ofString(call[2]);
        HttpRequest request = HttpRequest.newBuilder(URI.create(base + call[1]))
                .method(call[0], body)
                .build();
        try {
            HttpResponse<String> response = client.send(request, HttpResponse.BodyHandlers.ofString());
            String extra = response.headers().firstValue("Location")
                    .or(() -> response.headers().firstValue("Allow"))
                    .map(value -> "  [" + value + "]").orElse("");
            return response.statusCode() + " " + response.body() + extra;
        } catch (IOException e) {
            return "no response: " + e.getClass().getSimpleName();
        }
    }

    public static void main(String[] args) throws IOException, InterruptedException {
        HttpServer server = HttpServer.create(
                new InetSocketAddress(InetAddress.getLoopbackAddress(), 0), 0);
        server.createContext("/books", LibraryServer::handleBooks);
        server.createContext("/crash", exchange -> {
            throw new IllegalStateException("a bug in the handler");
        });
        server.start();
        String base = "http://127.0.0.1:" + server.getAddress().getPort();
        String[][] calls = {
            {"GET", "/books?id=101", ""},
            {"GET", "/books?id=999", ""},
            {"GET", "/books?id=abc", ""},
            {"POST", "/books", "103,Emma"},
            {"GET", "/books?id=103", ""},
            {"DELETE", "/books?id=101", ""},
            {"POST", "/books", "104"},
            {"GET", "/crash", ""},
        };
        try (HttpClient client = HttpClient.newHttpClient()) {
            try {
                for (String[] call : calls) {
                    System.out.println(call[0] + " " + call[1] + " -> " + send(client, base, call));
                }
            } finally {
                server.stop(0);
            }
            System.out.println("after stop: " + send(client, base, calls[0]));
        }
    }
}
```

</details>

```text id="books-out" output-of="LibraryServer"
GET /books?id=101 -> 200 101 The Hobbit
GET /books?id=999 -> 404 no book 999
GET /books?id=abc -> 400 bad id
POST /books -> 201 added 103  [/books?id=103]
GET /books?id=103 -> 200 103 Emma
DELETE /books?id=101 -> 405 use GET or POST  [GET, POST]
POST /books -> 500 server error: ArrayIndexOutOfBoundsException
GET /crash -> no response: IOException
after stop: no response: ConnectException
```

Each line shows a different status code at work. Book 999 got a 404 from our handler: the route exists and the book does not. That is the same code the server sends for a path with no context, and only the body tells the two apart. The form `104` has no comma, so `fields[1]` threw `ArrayIndexOutOfBoundsException` and the catch-all turned it into a 500. A 500 is the server admitting a bug; the right fix is to check the form and answer 400.

The `/crash` request shows what happens without that catch-all. The handler threw, the server closed the connection without writing a status line, and the client got an `IOException` instead of a response. After `stop(0)` nothing listens on the port any more, so the last request was refused at once with a `ConnectException`.

<Quiz id="q4" />

## The client: HttpClient and HttpRequest {#client}

`java.net.http.HttpClient` became a standard API in Java 11 (JEP 321) after incubating in Java 9 and 10, and it replaces the old `HttpURLConnection` for new code. It speaks HTTP/1.1 and HTTP/2 and offers a blocking and an asynchronous way to send.

An `HttpClient` is immutable and thread-safe and owns a pool of connections and the threads that serve them, so a program builds one and shares it. Since Java 21 it is `AutoCloseable`: `close()` waits for requests in flight to finish and then releases its resources, which is why the programs here open the client in try-with-resources. `HttpClient.newHttpClient()` gives the defaults, and `HttpClient.newBuilder()` sets options:

- `connectTimeout(Duration)` limits how long opening a connection may take ([timeouts](#timeouts)).
- `followRedirects(...)` defaults to `NEVER`, so a 301 comes back to your code as a 301. Use `HttpClient.Redirect.NORMAL` to follow redirects.
- `version(...)` defaults to `HTTP_2`, which the client tries and falls back from.
- `executor(...)`, `proxy(...)`, `authenticator(...)` and `cookieHandler(...)` cover the rest.

An `HttpRequest` is immutable too, so one request can be sent many times. `HttpRequest.newBuilder(uri)` starts with `GET`; `POST(publisher)`, `PUT(publisher)`, `DELETE()` and `method(name, publisher)` change the method. `header(name, value)` adds a header, and `timeout(Duration)` limits the wait for this request. A **body publisher** supplies the request body: `BodyPublishers.ofString`, `ofByteArray`, `ofFile`, `ofInputStream` and `noBody()`. The library program used `ofString` for its `POST` and `noBody()` for the rest. The client does not guess a `Content-Type`, so set it yourself when the server cares.

`client.send(request, bodyHandler)` blocks until the response has arrived and returns an `HttpResponse<T>` with `statusCode()`, `headers()`, `body()`, `version()` and `uri()`. A 404 or a 500 is a complete and valid response from the client's point of view, and `send` returns it normally. It throws `IOException` only when there is no response at all, as with the refused connection and the crashed handler above. So code that calls `send` must look at `statusCode()` before it trusts the body.

> [!DEEPER] Going deeper
>
> - **A body handler can choose by status.** A `BodyHandler` is called with a `ResponseInfo` that holds the status code and the headers, and it returns the subscriber that will consume the body. A lambda can therefore save the body to a file when the status is 200 and discard it otherwise, using the matching factory methods of `BodySubscribers`.
> - **Headers the client owns.** The client writes the framing and connection headers itself. Setting `Content-Length`, `Host` or `Connection` with `header(...)` throws `IllegalArgumentException`.
> - **Quiet retries.** When a reused connection turns out to have been closed by the server, the client sends the request again on a new connection, but by default only for methods it may safely repeat, such as `GET`. This is the idempotence rule from [the first section](#http-basics) at work inside the library.
> - **Which thread runs your callbacks.** The client completes the futures of `sendAsync` on its own executor, a pool it creates unless the builder's `executor(...)` supplies one. A slow `thenApply` attached to such a future occupies one of those threads; `thenApplyAsync` with an executor of your own moves the work elsewhere, as [the CompletableFuture chapter](/completablefuture-async-pipelines#threads) explains.

### Body handlers {#body-handlers}

The second argument of `send` says what to do with the bytes of the body. A `BodyHandler<T>` first sees the status code and the headers, and then turns the body into a value of type `T`. The JDK provides the common ones in `HttpResponse.BodyHandlers`, and the next program uses five of them on the same request to a server that sends a five-line catalogue in CSV.

```java id="client-key"
    static void tour(HttpClient client, URI catalog) throws IOException, InterruptedException {
        HttpRequest request = HttpRequest.newBuilder(catalog)
                .header("Accept", "text/csv")
                .timeout(Duration.ofSeconds(5))
                .build();                                        // GET is the default method
        HttpResponse<String> whole = client.send(request, BodyHandlers.ofString());
        System.out.println("ofString: " + whole.body().length() + " chars, transfer-encoding "
                + whole.headers().firstValue("Transfer-Encoding").orElse("none"));
        HttpResponse<Stream<String>> lines = client.send(request, BodyHandlers.ofLines());
        try (Stream<String> stream = lines.body()) {
            System.out.println("ofLines: " + stream.filter(line -> line.contains("Java")).toList());
        }
        HttpResponse<InputStream> raw = client.send(request, BodyHandlers.ofInputStream());
        try (InputStream in = raw.body()) {
            System.out.println("ofInputStream: " + new String(in.readNBytes(14), StandardCharsets.UTF_8));
        }
        HttpResponse<Path> saved = client.send(request, BodyHandlers.ofFile(Path.of("catalog.csv")));
        System.out.println("ofFile: " + Files.size(saved.body()) + " bytes in " + saved.body());
        HttpResponse<Void> status = client.send(request, BodyHandlers.discarding());
        System.out.println("discarding: status " + status.statusCode() + ", body " + status.body());
    }
```

<details><summary>Full program</summary>

```java id="client-full" title="BodyHandlersDemo.java"
import com.sun.net.httpserver.HttpServer;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.URI;
import java.net.http.HttpClient;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.net.http.HttpResponse.BodyHandlers;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.Duration;
import java.util.List;
import java.util.stream.Stream;

public class BodyHandlersDemo {
    private static final List<String> BOOKS = List.of(
            "101,The Hobbit", "102,Dune", "103,Emma", "104,Java Concurrency in Practice",
            "105,Effective Java");

    public static void main(String[] args) throws IOException, InterruptedException {
        HttpServer server = HttpServer.create(
                new InetSocketAddress(InetAddress.getLoopbackAddress(), 0), 0);
        server.createContext("/catalog", exchange -> {
            exchange.getResponseHeaders().set("Content-Type", "text/csv; charset=utf-8");
            exchange.sendResponseHeaders(200, 0);          // 0: length unknown, send chunks
            try (OutputStream out = exchange.getResponseBody()) {
                for (String line : BOOKS) {
                    out.write((line + "\n").getBytes(StandardCharsets.UTF_8));
                    out.flush();
                }
            }
        });
        server.start();
        URI catalog = URI.create("http://127.0.0.1:" + server.getAddress().getPort() + "/catalog");

        try (HttpClient client = HttpClient.newBuilder()
                .connectTimeout(Duration.ofSeconds(2))
                .build()) {
            tour(client, catalog);
        } finally {
            server.stop(0);
        }
    }

    static void tour(HttpClient client, URI catalog) throws IOException, InterruptedException {
        HttpRequest request = HttpRequest.newBuilder(catalog)
                .header("Accept", "text/csv")
                .timeout(Duration.ofSeconds(5))
                .build();                                        // GET is the default method
        HttpResponse<String> whole = client.send(request, BodyHandlers.ofString());
        System.out.println("ofString: " + whole.body().length() + " chars, transfer-encoding "
                + whole.headers().firstValue("Transfer-Encoding").orElse("none"));
        HttpResponse<Stream<String>> lines = client.send(request, BodyHandlers.ofLines());
        try (Stream<String> stream = lines.body()) {
            System.out.println("ofLines: " + stream.filter(line -> line.contains("Java")).toList());
        }
        HttpResponse<InputStream> raw = client.send(request, BodyHandlers.ofInputStream());
        try (InputStream in = raw.body()) {
            System.out.println("ofInputStream: " + new String(in.readNBytes(14), StandardCharsets.UTF_8));
        }
        HttpResponse<Path> saved = client.send(request, BodyHandlers.ofFile(Path.of("catalog.csv")));
        System.out.println("ofFile: " + Files.size(saved.body()) + " bytes in " + saved.body());
        HttpResponse<Void> status = client.send(request, BodyHandlers.discarding());
        System.out.println("discarding: status " + status.statusCode() + ", body " + status.body());
    }
}
```

</details>

```text id="client-out" output-of="BodyHandlersDemo"
ofString: 85 chars, transfer-encoding chunked
ofLines: [104,Java Concurrency in Practice, 105,Effective Java]
ofInputStream: 101,The Hobbit
ofFile: 85 bytes in catalog.csv
discarding: status 200, body null
```

The server's handler called `sendResponseHeaders(200, 0)` because it wrote the catalogue line by line, so the client saw `transfer-encoding chunked` and no `Content-Length`.

- `ofString()` collects the whole body in memory and decodes it with the charset named in `Content-Type`, or UTF-8 when there is none. It is the simplest choice for small responses.
- `ofLines()` gives a lazy `Stream<String>` that yields lines as they arrive. The program filters for titles with "Java" without ever holding the whole body. The [streams chapter](/streams-everywhere#http) treats responses as stream sources in more detail.
- `ofInputStream()` hands over the raw bytes for your own parser. The program read the first 14 bytes and closed the stream.
- `ofFile(path)` writes the body straight to a file and returns its `Path`.
- `discarding()` throws the body away when only the status matters, and its body is `null`.

The stream from `ofLines()` and the `InputStream` from `ofInputStream()` are open resources tied to the connection. Close them, which try-with-resources does here, or read them to the end; otherwise the connection stays busy and cannot serve the next request.

| Response | Body handler |
|---|---|
| small text or JSON | `ofString()` |
| large text, processed line by line | `ofLines()` |
| large, or binary with your own parser | `ofInputStream()` |
| a download to keep | `ofFile(path)` |
| only the status matters | `discarding()` |

<Quiz id="q5" />

<Quiz id="q6" />

## Asynchronous requests with sendAsync {#async}

`send` blocks the calling thread until the response is there. `sendAsync` takes the same arguments and returns a `CompletableFuture<HttpResponse<T>>` at once; the client's own threads complete it when the response arrives. Everything from the [CompletableFuture chapter](/completablefuture-async-pipelines) then applies: [`thenApply`](/completablefuture-async-pipelines#transform) transforms the response, [`exceptionally`](/completablefuture-async-pipelines#errors) turns a failure into a value, and `join` waits for the result.

The main use is **fan-out**: start several requests, then collect the answers. The next program's server has a context `/wait` whose handler sleeps for the number of milliseconds given in the query string and then replies. The server gives each exchange its own virtual thread with `setExecutor` (the full program shows the line, and [Handlers on virtual threads](#virtual-threads) explains it), so the sleeping handlers can run at the same time; on the default dispatcher thread they would run one after another. The client sends four requests, the last one too slow for its timeout of 1 s.

```java id="fanout-key"
    static void fanOut(HttpClient client, String base) {
        List<String> paths = List.of("/wait?ms=300", "/wait?ms=100", "/wait?ms=0", "/wait?ms=3000");
        List<CompletableFuture<String>> replies = new ArrayList<>();
        for (String path : paths) {
            HttpRequest request = HttpRequest.newBuilder(URI.create(base + path))
                    .timeout(Duration.ofSeconds(1))
                    .build();
            replies.add(client.sendAsync(request, BodyHandlers.ofString())
                    .thenApply(response -> response.statusCode() + " " + response.body())
                    .exceptionally(error -> "failed: " + unwrap(error).getClass().getSimpleName()));
        }
        System.out.println("sent " + paths.size() + " requests without waiting");
        for (int i = 0; i < paths.size(); i++) {                 // join in a fixed order
            System.out.println(paths.get(i) + " -> " + replies.get(i).join());
        }
    }
```

<details><summary>Full program</summary>

```java id="fanout-full" title="FanOut.java"
import com.sun.net.httpserver.HttpExchange;
import com.sun.net.httpserver.HttpServer;
import java.io.IOException;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.URI;
import java.net.http.HttpClient;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.net.http.HttpResponse.BodyHandlers;
import java.nio.charset.StandardCharsets;
import java.time.Duration;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;

public class FanOut {
    public static void main(String[] args) throws Exception {
        ExecutorService handlers = Executors.newVirtualThreadPerTaskExecutor();
        HttpServer server = HttpServer.create(
                new InetSocketAddress(InetAddress.getLoopbackAddress(), 0), 0);
        server.setExecutor(handlers);                  // one virtual thread per exchange
        server.createContext("/wait", FanOut::handleWait);
        server.start();
        String base = "http://127.0.0.1:" + server.getAddress().getPort();

        try (HttpClient client = HttpClient.newHttpClient()) {
            fanOut(client, base);
        } finally {
            server.stop(0);
            handlers.shutdownNow();                      // interrupt the 3000 ms sleeper
        }

        System.out.println("default executor: " + pairUp(null));
        try (ExecutorService virtual = Executors.newVirtualThreadPerTaskExecutor()) {
            System.out.println("virtual threads: " + pairUp(virtual));
        }
    }

    static void fanOut(HttpClient client, String base) {
        List<String> paths = List.of("/wait?ms=300", "/wait?ms=100", "/wait?ms=0", "/wait?ms=3000");
        List<CompletableFuture<String>> replies = new ArrayList<>();
        for (String path : paths) {
            HttpRequest request = HttpRequest.newBuilder(URI.create(base + path))
                    .timeout(Duration.ofSeconds(1))
                    .build();
            replies.add(client.sendAsync(request, BodyHandlers.ofString())
                    .thenApply(response -> response.statusCode() + " " + response.body())
                    .exceptionally(error -> "failed: " + unwrap(error).getClass().getSimpleName()));
        }
        System.out.println("sent " + paths.size() + " requests without waiting");
        for (int i = 0; i < paths.size(); i++) {                 // join in a fixed order
            System.out.println(paths.get(i) + " -> " + replies.get(i).join());
        }
    }

    static void handleWait(HttpExchange exchange) throws IOException {
        String ms = exchange.getRequestURI().getQuery().substring("ms=".length());
        try {
            Thread.sleep(Long.parseLong(ms));
            reply(exchange, "waited " + ms + " ms");
        } catch (InterruptedException e) {
            exchange.close();
        }
    }

    // /wait blocks until /release arrives (or 1 s passes). Both handlers must run at the same time.
    static String pairUp(ExecutorService executor) throws IOException, InterruptedException {
        CountDownLatch started = new CountDownLatch(1);
        CountDownLatch released = new CountDownLatch(1);
        HttpServer server = HttpServer.create(
                new InetSocketAddress(InetAddress.getLoopbackAddress(), 0), 0);
        server.setExecutor(executor);                  // null keeps the default
        server.createContext("/wait", exchange -> {
            started.countDown();
            try {
                boolean ok = released.await(1, TimeUnit.SECONDS);
                reply(exchange, ok ? "released" : "gave up after 1 s");
            } catch (InterruptedException e) {
                exchange.close();
            }
        });
        server.createContext("/release", exchange -> {
            released.countDown();
            reply(exchange, "ok");
        });
        server.start();
        String base = "http://127.0.0.1:" + server.getAddress().getPort();
        try (HttpClient client = HttpClient.newHttpClient()) {
            CompletableFuture<HttpResponse<String>> waiting = client.sendAsync(
                    HttpRequest.newBuilder(URI.create(base + "/wait")).build(), BodyHandlers.ofString());
            started.await(5, TimeUnit.SECONDS);
            client.send(HttpRequest.newBuilder(URI.create(base + "/release")).build(),
                    BodyHandlers.ofString());
            return waiting.join().body();
        } finally {
            server.stop(0);
        }
    }

    static void reply(HttpExchange exchange, String text) throws IOException {
        byte[] body = text.getBytes(StandardCharsets.UTF_8);
        exchange.sendResponseHeaders(200, body.length);
        try (OutputStream out = exchange.getResponseBody()) {
            out.write(body);
        }
    }

    static Throwable unwrap(Throwable error) {
        return error instanceof CompletionException && error.getCause() != null ? error.getCause() : error;
    }
}
```

</details>

```text id="fanout-out" output-of="FanOut"
sent 4 requests without waiting
/wait?ms=300 -> 200 waited 300 ms
/wait?ms=100 -> 200 waited 100 ms
/wait?ms=0 -> 200 waited 0 ms
/wait?ms=3000 -> failed: HttpTimeoutException
default executor: gave up after 1 s
virtual threads: released
```

The first line was printed before any reply came back, because each `sendAsync` returned a future immediately. All four requests were then in flight together, and the server handled them on separate threads, so the three that succeeded were done after about 300 ms, the longest of their waits, instead of the $300 + 100 + 0 = 400$ ms that three blocking calls in a row would take (Figure 3). The replies completed in the order 0, 100, 300, but the program printed them in list order, because it joined the futures in list order and `join` on a future that has already completed returns at once. Printing from a `thenAccept` on each future would show completion order instead, and that order would depend on timing.

![A timeline from 0 to 1 s. Four bars start together at time 0, one per request. The bar for ms=0 ends almost at once, the bar for ms=100 ends at 100 ms, the bar for ms=300 ends at 300 ms, and the bar for ms=3000 is cut off at 1 s by the request timeout and marked HttpTimeoutException. Below, the program joins the futures in list order: 300, 100, 0, 3000. The first join waits until 300 ms, the next two return at once, and the last waits until the timeout at 1 s.](figures/fanout.svg)

*Figure 3. Fan-out with sendAsync against a server that runs each handler on its own thread. The requests overlap, so the wait is the longest one; joining in list order fixes the printing order.*

`exceptionally` kept the timeout from spoiling the other results: the failed request became the text `failed: HttpTimeoutException`. The exception reaches a dependent stage wrapped in a `CompletionException`, which is why the program unwraps it before printing its class. To wait for a whole batch, [`CompletableFuture.allOf(...)`](/completablefuture-async-pipelines#combine) completes when every future has.

**Blocking or asynchronous?** Both styles share the same client and the same connections. `sendAsync` fits when a program composes several calls into a pipeline, or when the calling thread must not block, as with an [event loop](/java-nio-selectors#reactor). On a [virtual thread](/java-virtual-threads) a blocking `send` costs little, so a server that already gives each request its own virtual thread can call `send` directly and keep straight-line code; fan-out then means one virtual thread per call.

### Timeouts {#timeouts}

There are two separate timeouts, and neither is set by default, so a request can wait forever.

- The **connect timeout**, set with `connectTimeout(...)` on the client builder, limits how long opening the TCP connection may take. When it expires, the request fails with `HttpConnectTimeoutException`.
- The **request timeout**, set with `timeout(...)` on each request, limits how long the client waits for the response. When it expires, the request fails with `HttpTimeoutException`, the parent class of the connect exception and itself a subclass of `IOException`. The request for `/wait?ms=3000` above met this one. Up to Java 25 this timeout stops when the status line and headers have arrived, so a body read through `ofInputStream()` or `ofLines()` that stalls halfway is not covered; Java 26 extended the request timeout to cover the response body.

On the loopback address a closed port refuses a connection at once, as the `ConnectException` in the library program showed. The connect timeout matters on real networks, where a firewall may drop packets silently and [an attempt to connect](/socket-programming-in-java-understanding-tcp-communication#timeouts) can otherwise hang for a long time.

A client's timeout does not stop the server. When the client gave up on `/wait?ms=3000`, the handler went on sleeping until the program shut down the server's executor and interrupted it. A server that does expensive work needs limits of its own.

<Quiz id="q7" />

## Handlers on virtual threads {#virtual-threads}

The fan-out worked because that server ran each handler on its own thread. With the default executor, the four sleeping handlers would have run one after another on the dispatcher thread. `setExecutor`, called before `start()`, chooses where handlers run:

- No executor, or `null`: every handler runs on the dispatcher thread, one exchange at a time.
- A fixed pool such as `Executors.newFixedThreadPool(16)` runs up to 16 handlers at once. Each one blocked in a database call or a sleep holds a whole platform thread, so a busy server needs a large pool.
- The executor from `newVirtualThreadPerTaskExecutor()` in `Executors` (Java 21) gives every exchange a new [virtual thread](/java-virtual-threads#creating). A virtual thread that blocks parks cheaply and gives its carrier thread back to others, so handlers can use plain blocking code and still number in the thousands.

The last two lines of the output come from an experiment that shows the difference between the first and the third choice. The method `pairUp` starts a server with two contexts. The handler for `/wait` signals that it has started and then waits, for at most 1 s, until a second handler for `/release` has run. The client sends `/wait`, waits until that handler has started, and then sends `/release`. Both handlers must run at the same time for `/wait` to succeed (Figure 4).

![Two timelines. Top, the default executor: one dispatcher thread runs the /wait handler, which waits for 1 s and replies "gave up after 1 s"; the /release request arrives meanwhile but waits in line and runs only afterwards. Bottom, the virtual-thread executor: the /wait handler runs on one virtual thread and the /release handler on a second one at the same time; /release counts down the latch and /wait replies "released" at once.](figures/executors.svg)

*Figure 4. The pairing experiment. With one dispatcher thread, /release cannot run while /wait is waiting for it.*

With the default executor, the `/wait` handler occupied the only thread, the `/release` request sat in line behind it, and `/wait` gave up after 1 s. With a virtual thread per exchange, `/release` ran at once and `/wait` answered `released`. Any handler that waits for another request, or simply blocks for a long time, needs an executor that runs handlers concurrently. When the program ends, it stops the server first, so that no new exchanges start, and then closes or shuts down the executor.

<Quiz id="q8" />

## Serving files: SimpleFileServer and jwebserver {#file-server}

Java 18 added a ready-made static file server (JEP 408). The command `jwebserver` serves the current directory on the loopback address and port 8000; `-p` picks another port, `-d` another directory and `-b` another address to bind. The same server is available as an API in the class `SimpleFileServer`: `createFileServer` takes an address, a root directory and a logging level and returns an ordinary `HttpServer`, `createFileHandler(root)` returns a handler you can mount under a context of your own server, and `createOutputFilter` logs each request. The root must be an absolute path.

It answers only `GET` and `HEAD`, speaks only HTTP/1.1, lists directories and guesses each file's `Content-Type` from its extension. It has no HTTPS. Its job is prototyping, testing and looking at a folder of HTML in a browser, and JEP 408 states that it is not meant for production. Binding it to all interfaces with `-b` would expose the directory to everyone on the network.

## HTTP/2, and what a framework adds {#beyond}

HTTP/2 keeps the methods, status codes and headers of HTTP/1.1 and changes how they travel. Messages become binary frames, many requests share one connection as separate streams instead of waiting for each other, and headers are compressed. The JDK client prefers HTTP/2 and finds out whether the server speaks it.

- Over `https`, client and server agree on HTTP/2 during the TLS handshake (ALPN).
- Over plain `http`, the client sends its first request as HTTP/1.1 with an `Upgrade: h2c` header. A server that supports HTTP/2 in cleartext answers 101 Switching Protocols and continues in HTTP/2; any other server ignores the header and answers in HTTP/1.1. The current HTTP/2 standard deprecates this upgrade because few servers ever supported it, but the JDK client still offers it.

`HttpServer` speaks only HTTP/1.1, which is why every response in this chapter reported `HTTP_1_1`. A client that should not even offer the upgrade can be built with `version(HttpClient.Version.HTTP_1_1)`.

That limit is one of several reasons `HttpServer` is a tool for tests, small internal endpoints, demos and learning, and is rarely used as the public face of a service. It routes only by path prefix, has no JSON, validation or request parsing, runs handlers on one thread unless told otherwise, offers few limits and little hardening, and needs a hand-built `SSLContext` for HTTPS through its subclass `HttpsServer`. It does have a simple filter chain for cross-cutting work such as logging.

A web framework adds what every service ends up writing: routes with path variables such as `/books/{id}`, conversion between JSON and objects, validation with errors mapped to 400 responses, security, HTTP/2 and TLS configuration, metrics and health checks, and test support. [The Spring Boot guide](/the-ultimate-spring-boot-guide-from-fundamentals-to-production-ready-rest-apis) builds such a service. Underneath, it still reads a request line and headers and writes a status code, headers and a body, exactly as the handlers in this chapter do.

**Problem.** Add `DELETE` to the library handler so that `DELETE /books?id=101` removes book 101. A client sends that request twice in a row. Which status codes should the two responses carry, is the method still idempotent, and what must change in the 405 response?

> [!SOLUTION] Show solution
>
> 1. Add a case to the switch: `case "DELETE"` parses the id and calls `CATALOG.remove(id)`, which returns the old title or `null`.
> 2. The first request finds the book and removes it. It answers 204 No Content with no body: return `new Reply(204, "")`, and change the length argument of the one send line from `body.length` to `body.length == 0 ? -1 : body.length`. A length of −1 means no body; a length of 0 would ask for a chunked body, which a 204 must not have, and the JDK server overrides it to −1 and logs a warning.
> 3. The second request finds nothing. It answers 404, or 204 again if the service treats "already gone" as success; both conventions are common.
> 4. The method is still idempotent. After one request or after two, the server's state is the same: book 101 is absent. Only the responses differ, and idempotence says nothing about responses.
> 5. The `Allow` header of the 405 response must now list `GET, POST, DELETE`, because it has to name every method the resource supports.
