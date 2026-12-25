---
title: "Routers, TCP, UDP and DNS"
slug: "routers-tcp-udp-and-dns"
date: "2026-12-24"
updated: "2026-12-24"
description: "How routers pass packets across the internet one hop at a time, how TCP makes delivery reliable, why live video and games prefer the lighter UDP, how DNS turns a name into an address, and what a browser and a web server say to each other."
tags: [how-computers-work, networking, routers, tcp, udp, dns, http, beginners]
series: "how-computers-work"
series_order: 27
teaches: [hcw-router, hcw-hop, hcw-routing-table, hcw-traceroute, hcw-packet-loss-and-corruption, hcw-tcp, hcw-three-way-handshake, hcw-sequence-numbers, hcw-acknowledgments, hcw-checksum, hcw-flow-control, hcw-udp, hcw-tcp-vs-udp, hcw-dns, hcw-domain-names, hcw-dns-resolver, hcw-dns-caching, hcw-http, hcw-http-status-codes]
mentions: [https, time-to-live, longest-prefix-match, bgp, port, quic, congestion-control]
prerequisites: [how-networks-connect-computers]
merged_from: []
---

You send a photo to a friend in another city. The [previous chapter](/how-networks-connect-computers) showed that your phone cuts the photo into packets, each carrying the IP address of the device it is meant for. Several questions remain. Who carries a packet to a phone hundreds of kilometres away? What happens when a packet is lost or damaged? When you type a website's name, how does your phone find the address behind it? And how do your browser and a web server understand each other? The answers are routers, two delivery services called TCP and UDP, a naming system called DNS, and the language of the web, HTTP.

## Routers pass packets along {#routers}

A packet carries its destination address, but it cannot move by itself. The machines that move it are routers. The Wi-Fi box in your home contains one, your internet service provider (ISP) runs many, and the large companies that carry traffic between cities and countries run many more.

> [!DEFINITION] Router
> A router is a device connected to several network links. For each packet that arrives, it reads the destination IP address and sends the packet out on the link that leads closer to that address.

The postal service works the same way. A letter to a village abroad goes from the local post office to a sorting centre, then to an airport, then to an office in the other country. Each office only needs to know which office comes next.

> [!DEFINITION] Hop
> Each time a packet passes through a router, it makes one hop. The number of hops on a path is the number of routers the packet passes through.

![Seven routers, R1 to R7, joined by links. Your phone connects to R1 and your friend's phone to R7. The path R1, R2, R4, R5, R7 is drawn thick; the other links, through R3 and R6, are drawn dashed.](figures/router-path.svg)

*Figure 1. A small network of routers. The packets of the photo take the thick path; the dashed links offer other ways through.*

Figure 1 shows a small network of seven routers, R1 to R7. Your phone is connected to R1 and your friend's phone to R7. The packets of your photo travel through R1, R2, R4, R5 and R7, which is 5 hops. No router on that path planned the whole route. R1 only decided that R2 was a good next step, then R2 chose R4, and so on. Every decision is local: a router asks itself only one question, which of my neighbours is the best next step for this destination?

Real paths are longer than this one. A packet that crosses a country usually passes through somewhere between ten and twenty routers, and none of them knows the complete route.

Because every router decides again for every packet, two packets of the same photo can take different paths. If R2 breaks down, R1 sends the next packets to R3 instead, and they reach your friend through R1, R3, R4, R5 and R7. The dashed links in Figure 1 are these other ways through. This is why one broken router or cable rarely cuts anyone off: the routers around it send traffic another way.

### Routing tables {#routing-tables}

A router decides where to send a packet by looking it up in a table.

> [!DEFINITION] Routing table
> A routing table is a router's list of rules. Each rule names a range of destination addresses and the neighbouring router that packets for those addresses should go to. A last rule covers every address that no other rule matches.

The routing table of R4 in Figure 1 might look like this. R4 reads the rules from the top and uses the first one that matches.

| Address starts with | Send to |
|---|---|
| 203 | R5 |
| 198 | R6 |
| anything else | R2 |

Your friend's phone has an address that starts with 203. When a packet for it reaches R4, the first rule matches, so R4 sends the packet to R5. A packet for an address starting with 198 matches the second rule and goes to R6. A packet for an address starting with 192 matches neither, so the last rule sends it to R2, back toward the wider internet, where routers with larger tables know more.

Two points about routing tables are easy to get wrong. The first is that a routing table is much smaller than a map of the internet. R4 knows its own neighbours and a few rules about which of them to use, and nothing about the routers beyond them. The second is that the rules keep changing. Routers exchange news with their neighbours all the time, and when a link appears, fails or becomes crowded, the rules are updated automatically.

Asking for directions in a strange town is similar: each person you ask points you one street further. The [folder paths](/files-system-calls-and-devices#file-system) of a file system work alike, followed one folder at a time. Routing also goes one level at a time. Your home router knows only the way to your ISP. The ISP's routers know a few large long-distance networks, called backbones, and a backbone router knows which other regions of the world it connects to.

> [!DEEPER] Going deeper
> Real routing tables compare bits. A rule covers every address whose first so many bits match a pattern, called a prefix; for example, a rule can cover all addresses that start with the three numbers 203, 0 and 113, which make up their first 24 bits. When several rules match, the router picks the most specific one, the rule with the longest matching prefix, so that rule beats a rule for 203 alone, which fixes only the first 8 bits. Routers inside one company's network share news about their links with routing protocols, and the large networks of the internet announce to each other which addresses they can reach with a protocol called BGP, the Border Gateway Protocol.

<Quiz id="q1" />

### Seeing the route with traceroute {#traceroute}

You can watch the hops yourself.

> [!DEFINITION] Traceroute
> Traceroute is a tool that lists the routers on the path to a destination, one line per router and a last line for the destination itself, together with the time each took to answer. On Windows it is called tracert.

Traceroute sends special test packets toward the destination and arranges for every router along the way to send a short reply back (the box below explains the trick). A traceroute from a home computer to the web server www.example.com could print the lines below. Each line gives the hop number, the address that answered and the time it took. The addresses are examples, and the middle of the list is left out.

```text
 1   192.168.1.1       1 ms
 2   10.0.0.1          5 ms
 3   198.51.100.1     12 ms
 4   198.51.100.65    15 ms
 ...
12   192.0.2.10       22 ms
```

Hop 1 is the home router, at the kind of private address you met in the previous chapter. Hop 2 is the ISP's gateway, the first router outside your home. The last line is the web server itself, so the test packets passed through 11 routers on the way.

The times are round trips: each one is how long a test packet took to reach that router plus the time the reply took to come back. They are measured in milliseconds (ms), thousandths of a second. The times grow as the packets travel further from home, from 1 ms at the first hop to 22 ms at the server. They do not grow evenly. Hop 2 adds 4 ms, hop 3 adds 7 ms and hop 4 adds only 3 ms, because some links are long cables between cities and others are short links inside one building. Network engineers use traceroute to find where a slow or broken connection goes wrong: the hop where the times suddenly jump, or where the replies stop, is the place to look.

> [!DEEPER] Going deeper
> Every IP packet carries a small counter called the time to live (TTL). Each router lowers it by 1, and a router that brings it to 0 throws the packet away and sends a short "time exceeded" message back to the sender. The counter stops a packet from circling forever when routing tables briefly disagree. Traceroute uses it on purpose. It first sends test packets with a TTL of 1, which the first router discards and reports; then a TTL of 2, which dies at the second router; and so on, until the destination itself answers. The TTL field is 8 bits wide, so it can hold at most 255. Some routers are set up to stay silent, and traceroute prints a star for those hops.

<Quiz id="q2" />

## Three things that go wrong on the way {#what-goes-wrong}

Routers do their best, but they promise nothing, and three things can happen to a packet on its way.

- **Loss.** A router that receives packets faster than it can send them on keeps a short waiting line, called a queue. When the queue is full, the router simply drops new packets.
- **Corruption.** Electrical interference, a weak radio signal or a faulty cable can flip a bit, so that a 0 arrives as a 1 or a 1 as a 0.
- **Reordering.** The packets of one message can take different routes, so a later packet can overtake an earlier one and arrive first.

A missing packet leaves a hole in a photo, a flipped bit can change a colour, and packets in the wrong order scramble it. Most programs need every byte, unchanged and in order, and they get it from a protocol called TCP.

> [!DEFINITION] Protocol
> A protocol is an agreed list of rules for how two machines exchange messages: which messages exist, what each one means, and in what order they are sent.

## TCP: reliable delivery {#tcp}

> [!DEFINITION] TCP
> TCP, the Transmission Control Protocol, is a protocol that runs on top of IP and gives two programs reliable, ordered delivery. It notices packets that were lost or damaged, sends them again, and puts the data back in the original order before handing it to the receiving app.

TCP runs only on the two machines at the ends, such as your phone and a web server. The routers in the middle still just forward packets.

### The three-way handshake {#handshake}

Before any data flows, TCP sets up a connection with three short messages, called the three-way handshake (Figure 2).

1. **SYN.** Your phone sends the server a message that means "I would like to connect, and my numbers start at 1,000". SYN is short for synchronize.
2. **SYN-ACK.** The server replies "I am ready. I received your starting number, and my numbers start at 5,000". ACK is short for acknowledgment, which means confirming that something arrived.
3. **ACK.** Your phone answers "I received your starting number too", and data can begin to flow.

![Two vertical timelines, your phone on the left and the server on the right. Three arrows cross between them from top to bottom: SYN from the phone saying its numbers start at 1,000, SYN-ACK from the server saying it got 1,000 and its numbers start at 5,000, and ACK from the phone saying it got 5,000. Below them a double arrow shows data flowing both ways.](figures/handshake.svg)

*Figure 2. The three-way handshake. Time runs downward.*

The handshake does two jobs. First, it confirms that both sides are alive and ready. If the server is switched off, or no program on it is accepting connections, your phone finds out at once instead of sending a large file to a machine that is not listening. The handshake costs one trip there and back, which takes milliseconds.

Second, both sides learn where the other's numbering starts, and that is what "synchronize" refers to. TCP numbers the data it sends, and from the handshake on, each side knows which numbers to expect. A packet whose number is far from the expected range is recognised as a stray copy from an old connection, or as a fake packet from an attacker, and it is ignored.

A connection is closed in a similar way. The side that has finished sends a message called FIN (for finish). The other side acknowledges it, and once it has finished sending as well, it sends its own FIN, which the first side acknowledges. After these 4 messages, both machines free the memory they kept for the connection.

> [!DEEPER] Going deeper
> TCP numbers bytes rather than whole packets. The SYN itself uses up one number, so if your phone's starting number is 1,000, its first byte of data is number 1,001, and the server's SYN-ACK acknowledges 1,001. An acknowledgment always names the next byte the receiver expects: after the bytes numbered 1,001 to 2,000 arrive, the receiver answers 2,001, and the phone's final ACK of the handshake says 5,001. Real starting numbers are not round numbers like 1,000. Each side picks an unpredictable 32-bit number so that an attacker cannot guess it and slip fake packets into the connection.

<Quiz id="q3" />

### Numbers, receipts and resends {#reliability}

Once a connection is open, TCP relies on four tools: sequence numbers, acknowledgments, checksums and flow control. The pictures for the first two number whole packets to stay simple; the box above explains that real TCP numbers bytes.

> [!DEFINITION] Sequence number
> A sequence number is a label on each packet that says where its data belongs in the stream. The receiver uses it to put the data back in order.

Think of a long letter with numbered pages. Suppose pages 50, 48 and 49 turn up in that order. You sort them into 48, 49, 50 before reading. The receiver's TCP does the same. It holds a packet that arrived early until the gap before it is filled, so the app always receives the data in the order it was sent.

> [!DEFINITION] Acknowledgment (ACK)
> An acknowledgment is a short message from the receiver to the sender that says "I received packet n".

Messaging apps show something similar: a tick appears when your message reaches the other phone. An ACK is much smaller than the packet it confirms.

The sender keeps a copy of every packet until it is acknowledged, and it starts a timer when it sends the packet. If no ACK arrives before the timer runs out, the sender assumes the packet was lost and sends the copy again. Figure 3 shows this. Packet 1 arrives and is acknowledged. Packet 2 is dropped by a crowded router, so no ACK 2 comes back. The phone's timer runs out, it sends packet 2 again, and this time ACK 2 arrives. The app on the server never notices the loss; packet 2 was simply a little late.

![Two vertical timelines, your phone and the server. Packet 1 goes across and ACK 1 comes back. Packet 2 stops halfway at a red cross. A bracket beside the phone's timeline marks the wait until the timer runs out. Then packet 2 is sent again and ACK 2 comes back.](figures/lost-packet.svg)

*Figure 3. A lost packet is sent again when its timer runs out.*

Sometimes it is the ACK that gets lost. The sender then sends a packet the receiver already has. The sequence number shows the receiver that this is a duplicate, so it throws the extra copy away and acknowledges again.

### Checksums catch damage {#checksum}

Resending solves loss. Damage needs a way to notice it first.

> [!DEFINITION] Checksum
> A checksum is a short number worked out from the data in a packet and sent along with it. The receiver computes the same number from the data that arrived. If the two numbers differ, the data was damaged on the way.

The simplest checksum adds up the values of all the bytes. Suppose a packet carries the three characters HI!. The chapter on [bytes and text](/bytes-hex-text-and-images) showed that each character is stored as a number: H is 72, I is 73 and ! is 33. Their sum, 178, travels with them. Now suppose interference flips one bit of the I, the bit worth 2, so that 73 arrives as 75 and the text reads HK!.

| Byte | Sent | Arrived |
|---|---|---|
| 1st | 72 | 72 |
| 2nd | 73 | 75 |
| 3rd | 33 | 33 |
| Sum | 178 | 180 |

The receiver adds up what arrived and gets 180, which differs from the 178 in the packet. It throws the packet away and does not acknowledge it, so the sender's timer runs out and the packet is sent again, exactly as for a lost packet.

A plain sum has blind spots. If H and I swap places on the way, the bytes still add up to 178 and the damage goes unnoticed. Real checksums are designed more carefully, but no short checksum catches every possible change; it catches the common kinds of damage.

> [!DEEPER] Going deeper
> TCP's real checksum adds the data in 16-bit pieces with a rule that carries the overflow back into the sum (called ones' complement addition), and sends a 16-bit result. Like the plain sum, it cannot notice two 16-bit pieces trading places. Wi-Fi and wired Ethernet links add a much stronger check of their own, called a cyclic redundancy check, to every frame they carry, so most damage is caught at the link before TCP ever sees it.

<Quiz id="q4" />

### Flow control and the window {#flow-control}

A large server can send data far faster than a cheap phone can take it in. The receiving phone puts arriving data in a buffer, a reserved piece of memory, until the app reads it. If the buffer fills up, newly arriving packets have nowhere to go and are dropped. The server would resend them, they would be dropped again, and the download would seem frozen. TCP prevents this with flow control.

> [!DEFINITION] Flow control and window size
> Flow control means that the receiver tells the sender how much it may send. The window size is the number of bytes the receiver can accept right now. The receiver puts its current window size in every ACK it sends.

Suppose the phone's buffer holds 64,000 bytes.

| Unread bytes | Window | Server |
|---|---|---|
| 0 | 64,000 | sends freely |
| 63,000 | 1,000 | slows down |
| 64,000 | 0 | stops sending |

When the buffer is empty, the phone announces a window of 64,000 bytes. If the app is busy and 63,000 bytes sit unread, the window shrinks to 1,000 bytes, and the server sends only that much more. A window of zero means "stop". The server then waits, and every so often it sends a tiny probe to ask whether the window has opened again. As soon as the app reads data from the buffer, the window grows and sending resumes. This negotiation is continuous and automatic, and it happens many times per second without anyone noticing.

TCP is the right choice whenever every byte matters: web pages, email, file downloads and text messages all use it. HTTP, the language of the web at the end of this chapter, runs on top of TCP.

> [!DEEPER] Going deeper
> The window field in a TCP packet is 16 bits wide, so on its own it can announce at most 65,535 bytes. Fast long-distance links need far more, so the two sides can agree during the handshake on a scale factor that multiplies the window. Flow control protects the receiver. A separate mechanism, congestion control, protects the routers in between: TCP slows down when packets start to go missing, because missing packets usually mean that queues somewhere on the path are full.

<Quiz id="q5" />

## UDP: fast but unreliable {#udp}

TCP's care has a price. The handshake costs a round trip before any data moves, and when a packet is lost, the data behind it waits until the resend arrives. For a file download that trade is right, since a slightly slower download is better than a broken file. For a live video call it is wrong.

A video call shows about 30 pictures, called frames, every second, so each frame is on the screen for about 33 ms. Suppose a packet of one frame is lost and its resend arrives 100 ms later. By then 3 newer frames have already been shown. The late frame is useless, and holding up the video to wait for it would only make the call freeze and stutter. For this kind of app, the internet offers a second, lighter service.

> [!DEFINITION] UDP
> UDP, the User Datagram Protocol, sends each packet (called a datagram) on its own. It sets up no connection and uses no acknowledgments, no ordering and no resending. It is lighter and faster than TCP, but packets can be lost, duplicated or arrive out of order, and the app has to cope with that.

UDP fits three kinds of job.

- **Speed matters more than perfection.** Live video and voice calls would rather skip a damaged moment than pause.
- **A few losses do no harm.** In an online game, the server sends every player's position many times per second. If one update is lost, the next one replaces it anyway.
- **The exchange is tiny.** A DNS lookup, coming up next, is one short question and one short answer. A handshake would take longer than the question itself, and if no answer comes back, the app simply asks again.

| | TCP | UDP |
|---|---|---|
| Sets up a connection first | yes, with the handshake | no |
| Lost packets are sent again | yes | no |
| Data arrives in order | yes | not guaranteed |
| Acknowledgments | yes | none |
| Damaged packets noticed | yes, by the checksum | yes, by a checksum, then dropped |
| Speed | slower to start, pauses for resends | faster and lighter |
| Typical uses | web pages, email, downloads, messages | video calls, games, live streaming, DNS |

TCP is like a tracked parcel that is signed for on delivery. UDP is like calling out to a friend across a room: quick, and if they did not hear you, you find out only because no answer comes. Neither protocol is better in general; each suits a different job.

Your phone uses both at the same moment. While a browser loads a page over TCP, a video call can stream over UDP, and the DNS lookups for the page go out over UDP as well. The port numbers you met in the previous chapter keep these conversations apart. DNS servers, for example, wait for questions on port 53, and web servers wait on port 80 for plain HTTP and port 443 for HTTPS.

> [!DEEPER] Going deeper
> UDP also serves as a base on which apps build their own rules. QUIC, the protocol under HTTP/3, runs over UDP and adds its own acknowledgments, resending and encryption inside the app, which lets it set up a connection faster than TCP and keep one lost packet from holding up unrelated data.

<Quiz id="q6" />

## DNS: the internet's phone book {#dns}

People remember names, and routers need numbers. A name such as www.example.com is easy to remember, while four numbers like those in the traceroute above are not. Routers prefer numbers because an IP address of the kind used in this chapter is always 4 bytes, a fixed size they can compare very quickly, while the name www.example.com is 15 characters long and other names are longer or shorter. Something has to translate between the two.

> [!DEFINITION] Domain name and DNS
> A domain name is a human-readable name for a place on the internet, such as example.com or google.com. DNS, the Domain Name System, is the worldwide system that translates domain names into IP addresses. It is spread over a very large number of servers that each hold a part of it.

The names example.com and example.org are reserved for use in examples, and the addresses in this chapter come either from blocks reserved the same way or from the private ranges of the previous chapter.

> [!DEFINITION] Cache and resolver
> A cache is a short-term memory of recent results, kept so that the same question does not have to be answered from scratch again. A DNS resolver is the DNS server that does the lookup on your behalf. It is usually run by your ISP, or it is a public resolver you chose.

When you type www.example.com, your phone finds the address in a few steps.

1. It checks its own cache of recent lookups.
2. If the name is not there, it asks its DNS resolver.
3. The resolver checks its own cache. If the name is not there either, the resolver finds the answer by asking other DNS servers, as the next sections explain.
4. The answer comes back with the address of www.example.com.
5. Your phone uses that address to open a TCP connection to the web server.

Most lookups take a few milliseconds, because the answer is usually already in a cache close to you.

### A tree of names {#name-tree}

Domain names are read from right to left. In www.example.com, the most general part is com, inside it is example, and inside that is www. Each part between dots is called a label.

> [!DEFINITION] Parts of a domain name
> The top-level domain (TLD) is the last label, such as com, org, net or edu, or a country code such as uk or jp. The second-level domain is the label before it, the name someone registered, such as example. A subdomain is a further division the owner creates, such as www or mail.

![A tree of names. At the top is the root. Below it are com, org and net. Below com are example and google, and below org is wikipedia. Below example are www and mail. The branch root, com, example, www is highlighted, and a note says that www.example.com is read from the bottom up.](figures/dns-tree.svg)

*Figure 4. Domain names form a tree. Reading the highlighted branch from the bottom gives www.example.com.*

All the names in the world form one tree (Figure 4), much like the [folder tree](/files-system-calls-and-devices#file-system) of a file system, with the difference that a domain name lists its parts from the bottom of the tree up, while a folder path lists them from the top down.

> [!DEFINITION] Root server
> A root server is a DNS server at the top of the tree. It does not know the address of any website; it knows which servers are responsible for each top-level domain.

There are 13 named root servers. Each name stands for a large group of machines, copied at many sites around the world, so that the top of the tree never depends on a single computer.

### Walking the tree {#resolver}

When the resolver does not have an answer in its cache, it walks down the tree, starting at the root (Figure 5).

> [!DEFINITION] Authoritative server
> The authoritative server for a domain is the server that holds the official answers for it. The owner of example.com chooses it, and here it is called ns1.example.com.

![Your phone on the left, the resolver in the middle and three servers on the right: a root server, a .com server and ns1.example.com. Numbered arrows show the order of the messages: 1 from the phone to the resolver, 2 and 3 between the resolver and the root server, 4 and 5 with the .com server, 6 and 7 with ns1.example.com, and 8 back to the phone with the answer.](figures/dns-walk.svg)

*Figure 5. The resolver climbs down the tree one level at a time and then answers the phone.*

1. Your phone asks the resolver for the address of www.example.com.
2. The resolver asks a root server.
3. The root server answers "I do not know, but this name ends in .com, so ask a .com server", and gives the address of one.
4. The resolver asks the .com server.
5. The .com server answers "the authoritative server for example.com is ns1.example.com", with its address.
6. The resolver asks ns1.example.com.
7. ns1.example.com answers with the address of www.example.com, the one that appeared as the last hop of the traceroute.
8. The resolver stores the answer in its cache and passes it to your phone.

The resolver asked 3 questions, and the whole lookup took 8 messages. Each server answered only for its own branch of the tree. The root server knows the servers for every top-level domain, the .com server knows who is responsible for each name ending in .com, and only ns1.example.com knows the address of www.example.com. No single machine knows every name.

Caching makes this fast. The owner of a domain decides how long others may keep each answer, for example 3,600 seconds, which is one hour. If 1,000 customers of the same ISP look up www.example.com within that hour, the resolver climbs the tree once, asking its 3 questions, and answers the other 999 from memory. Without the cache it would ask 3,000 questions. Answers are cached on your phone, in many home routers and at the ISP, so most lookups never reach a root server at all.

DNS is a live system rather than a printed book. When a site moves to a new address, caches keep the old answer until it expires, so the change takes up to the stored time to reach everyone. DNS answers billions of questions a day, and it is copied and cached so widely because apps find their servers by name: if DNS stopped everywhere, almost nothing on the internet would work, even with every server still running.

<Quiz id="q7" />

## HTTP: how a browser asks for a page {#http}

Once your phone knows the address and has a TCP connection to the server, the browser and the server still need a shared language for asking and answering. That language is HTTP.

> [!DEFINITION] HTTP
> HTTP, the Hypertext Transfer Protocol, is the protocol of the web. The browser sends a request, such as "give me the page /index.html", and the server sends back a response with a status code and the content.

A request for the main page of www.example.com is a few lines of plain text:

```text
GET /index.html HTTP/1.1
Host: www.example.com
```

GET is the method, which means "give me". /index.html is the path of the page on the server, and HTTP/1.1 is the version of the language. The Host line names the website, because one server often holds many websites.

The server's response could begin like this:

```text
HTTP/1.1 200 OK
Content-Type: text/html

<html><body>Hello, world!</body></html>
```

The first line is the status line, and its status code, 200 OK, says that everything went well. The next line is a header saying what kind of content follows, here a web page written in HTML. After a blank line comes the body, the page that the browser draws.

Status codes report what happened. Besides 200 OK, the one you will meet most often is 404 Not Found: no page exists at that path, perhaps because of a typing mistake in the link or because the page was removed.

> [!DEEPER] Going deeper
> The first digit of a status code gives its family. Codes in the 100s are information, the 200s mean success, the 300s send the browser elsewhere (301 Moved Permanently gives a page's new address), the 400s mean the request was at fault (404 is one of them), and the 500s mean the server failed, such as 500 Internal Server Error.

HTTP runs on top of TCP, because a web page needs every byte in the right order. The request and response above travel as plain text, so anyone who can see the packets on the way, on a public Wi-Fi network for example, can read them. HTTPS adds a layer of encryption that scrambles both so that only your browser and the server can read them. The S stands for secure, and a later chapter in this series explains the scrambling.

<Quiz id="q8" />

## Exercise: the first visit to a page {#exercise}

You type www.example.com into the browser of a phone that has never visited the site. A round trip between the phone and its resolver takes 10 ms, and a round trip between the phone and the web server takes 30 ms. The resolver already has the answer in its cache. Ignore the time the machines spend thinking.

1. List the steps the phone goes through before the first part of the page arrives, with the protocol each step uses.
2. How long does it take until the first part of the page arrives?
3. Suppose instead that the resolver's cache is empty, and each of its round trips to the root server, the .com server and ns1.example.com takes 20 ms. How long does it take now?

> [!SOLUTION] Show solution
> 1. **The steps.** First a DNS lookup, sent over UDP, to learn the server's address. Then the TCP handshake with the server. Then the HTTP request, sent over that TCP connection, and the beginning of the response.
> 2. **The cached case.** The DNS lookup is one round trip to the resolver, 10 ms. In the handshake, the SYN goes out and the SYN-ACK comes back, one round trip of 30 ms; the phone's ACK can travel together with the request. The request goes out and the first part of the page comes back, another 30 ms. In total
>
> $$10 + 30 + 30 = 70 \text{ ms}.$$
>
> 3. **The empty cache.** The resolver adds three round trips of 20 ms, which is 60 ms, before it can answer the phone, so the first part of the page arrives after $70 + 60 = 130$ ms. On the next visit, the phone's own cache skips the DNS step entirely.

## Going further {#going-further}

The next chapter, [Network Layers, Wireless and Firewalls](/network-layers-wireless-and-firewalls), shows how all these protocols stack on top of one another, how Wi-Fi and mobile networks carry them through the air, and how a firewall decides which packets may pass.
