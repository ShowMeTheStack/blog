---
title: "How Networks Connect Computers: LANs, Packets and IP Addresses"
slug: "how-networks-connect-computers"
date: "2026-12-24"
updated: "2026-12-24"
description: "How two computers send bits to each other, how a home network and the Internet are put together, why data travels in small numbered packets, and how every device gets an address that packets can find."
tags: [how-computers-work, networks, lan, ethernet, wi-fi, bandwidth, latency, internet, packets, ip-address, dhcp, nat]
series: "how-computers-work"
series_order: 26
teaches: [hcw-network, hcw-protocol, hcw-lan, hcw-ethernet-and-wifi, hcw-bandwidth, hcw-latency, hcw-internet, hcw-isp, hcw-cdn, hcw-packet, hcw-packet-switching, hcw-ip-address, hcw-ipv4, hcw-ipv6, hcw-dhcp, hcw-nat, hcw-private-address]
mentions: [hcw-router, hcw-port, circuit-switching, arpanet, tcp-ip, world-wide-web, nat-hole-punching, error-detection]
prerequisites: [linkers-loaders-and-interpreters, bytes-hex-text-and-images, counting-in-binary, the-memory-hierarchy-and-caches]
merged_from: []
---

Almost everything you do on a phone involves a second machine. A chat message goes to a friend's phone, a map arrives from a computer that stores the roads, a weather app asks a distant computer for today's forecast, and a video call sends pictures of your face to another screen many times a second. A computer on its own can still calculate, keep files and play the songs already stored on it. Connected to other computers, it becomes a way to reach people and information anywhere.

Text, pictures and sound are all stored as bits, as the chapter on [bytes, text and images](/bytes-hex-text-and-images) showed. So every one of those tasks comes down to one problem: moving bits from one machine to another. They are the same bits and signals the earlier chapters used inside one machine; on a network they travel farther. This chapter starts with two computers and one wire, grows that into a home network and then into the Internet, and then explains two ideas that make it all work: cutting data into small packets, and giving every device an address.

## Two computers and a wire {#two-computers}

Start with the smallest possible network: computer A and computer B, joined by one cable. A wants to send B the letter H. In the ASCII code from the chapter on [text as numbers](/bytes-hex-text-and-images#text), H is the number 72, which is the byte 01001000. A sends that byte one bit at a time by changing the voltage on the wire: a higher voltage for a 1 and a lower voltage for a 0, each held for the same short time. B measures the voltage at the same steady pace and writes down what it sees: low, high, low, low, high, low, low, low. It now holds 01001000, which is H.

Figure 1 shows the same eight bits on their way. This is the idea from [analog, digital and switches](/analog-digital-and-switches#digital), where a voltage stood for a bit inside a chip, and from [RAM](/registers-addresses-and-ram), where a tiny stored charge did. The difference is distance. The wire may be copper, as in most cables, or a thin glass fibre that carries flashes of light. Real cables use cleverer signal patterns than a plain high and low, so that they can send faster and survive electrical noise, but the principle stays the same: a physical change at one end, read back as bits at the other.

![Computer A on the left and computer B on the right, joined by a wire. Above the wire the eight bits of H travel from A to B, and a signal steps between a high level for each 1 and a low level for each 0. Under A is the label "sends 01001000" and under B "reads H".](figures/bits-on-a-wire.svg)
*Figure 1. A sends the letter H to B as eight voltage levels on one wire.*

> [!DEFINITION] Network
> A network is two or more machines connected so that they can send bits to each other.

Even this tiny network raises questions. How fast does A send, so that B samples each bit exactly once? How does B know where a message begins and ends, when the wire is also low between messages? What happens if A and B both start sending at the same moment? Both machines have to answer these questions in the same way, or the bits arrive as nonsense.

> [!DEFINITION] Protocol
> A protocol fixes in advance the rules for how data is formatted, sent and received. Any two devices that follow the same protocol can exchange data, whoever built them.

Protocols are the reason your phone, made by one company, can talk to a router made by a second and a server built by a third. A server is a computer whose job is to answer requests from other computers, for example one that stores a website or a video. None of them needs to know how the others work inside, in the way two strangers can exchange letters because both know where the address goes on an envelope. The Internet uses many protocols, each solving one part of the problem.

<Quiz id="q1" />

## Local networks at home {#lan}

A typical household has a few phones, a laptop, a tablet, a smart TV and perhaps a games console, and all of them want to reach each other and the world outside. Together they form a local network.

> [!DEFINITION] Local area network (LAN)
> A LAN links the devices of one small place, such as a home, an office or a school. A home LAN usually sits behind a single router.

At the centre of a home LAN is the router, the small box with blinking lights that the Internet company installs or posts to you. Every device in the home connects to it, and it connects the whole home to the outside. The next chapter shows how routers decide where each piece of data should go; in this chapter the router is simply the meeting point.

Devices reach the router in one of two ways.

> [!DEFINITION] Ethernet and Wi-Fi
> Ethernet is the standard for wired local networks: a cable runs from the device to the router, or to a switch, a box that joins several cables. Wi-Fi is the standard for wireless local networks: the device and the router exchange bits as radio waves.

Both carry the same bits; only the medium differs. A cable is usually faster and steadier, because walls and the neighbours' networks do not disturb it, while Wi-Fi lets a phone move from room to room. Figure 2 shows a typical home.

![A house outline. Inside, a router sits near the outer wall. Solid lines join it to a smart TV and a games console, labelled Ethernet cable. Dashed lines join it to two phones, a laptop and a tablet, labelled Wi-Fi radio. One thick line leaves the house through the wall to a cloud labelled the Internet, through the Internet provider.](figures/home-lan.svg)
*Figure 2. A home LAN: wired and wireless devices meet at the router, which is the home's only door to the Internet.*

## Bandwidth and latency {#speed}

Internet plans are sold by speed, and the speeds are counted in bits per second. The units grow by a factor of 1,000 at each step, the same decimal steps the storage units used.

| Unit | Name | Bits per second |
|---|---|---|
| Kbps | kilobits per second | 1,000 |
| Mbps | megabits per second | 1,000,000 |
| Gbps | gigabits per second | 1,000,000,000 |

Many wired Ethernet links in homes run at 1 Gbps, and home Wi-Fi commonly gives a few hundred Mbps, depending on the equipment and on how far the device is from the router.

Notice the small b in these units. Network speeds count bits, while file sizes count bytes, written with a capital B. A byte is 8 bits, so a 100 Mbps connection moves at most $100 \div 8 = 12.5$ megabytes per second. A 25 MB video clip is $25 \times 8 = 200$ megabits, and at 100 Mbps it takes at least $200 \div 100 = 2$ seconds to arrive. Reading Mbps as megabytes per second makes a download look eight times faster than it can be.

The word "fast" hides two separate ideas.

> [!DEFINITION] Bandwidth
> Bandwidth is the largest number of bits per second a connection can carry. In a picture of water pipes, it is the width of the pipe: a wider pipe delivers more water every second.

> [!DEFINITION] Latency
> Latency is the time one piece of data takes to travel from the sender to the receiver. It is usually measured in milliseconds (ms), thousandths of a second. In the pipe picture, it is the time one drop takes to get from one end to the other.

The two are independent. A satellite link can have high bandwidth and high latency: it delivers plenty of bits each second, but every bit makes a long trip up into space and back down. A slow cable between two machines in the same room has low bandwidth and low latency: few bits per second, but each one arrives almost at once.

Which one matters depends on what you are doing. Opening a web page is a conversation in rounds: the browser asks for the page, reads it, then asks for its pictures and other parts, and some of those requests can only be made after earlier answers arrive. Suppose a page needs 10 rounds, each round trip takes 80 ms, and the page holds 2 MB of data on a 100 Mbps connection.

- Waiting for the rounds costs $10 \times 80 = 800$ ms, almost a second.
- Moving the data costs $2 \times 8 \div 100 = 0.16$ seconds, which is 160 ms.

Doubling the bandwidth saves only 80 ms, while halving the latency saves 400 ms. For browsing, latency is what you feel.

A film is the opposite case. Suppose it streams at a steady 5 Mbps. A connection that carries only 4 Mbps cannot keep up, however short its latency, and the picture keeps stopping to wait for data. A 50 Mbps connection keeps up easily, even with long latency, because a delay of half a second before the film starts hardly matters.

| Activity | What matters most | Why |
|---|---|---|
| Browsing web pages | latency | many small requests, one after another |
| Streaming a film | bandwidth | a large, steady flow; a short delay at the start is fine |
| Video calls and online games | both | a steady flow, and every action must arrive at once |

The same trade-off appeared in [the memory hierarchy](/the-memory-hierarchy-and-caches#hierarchy), where registers answer almost instantly but hold very little and a disk holds a great deal but answers slowly. Networks also have wide links, quick links and expensive links that are both. The glass fibre cables between cities and continents have high bandwidth and low latency; satellites offer decent bandwidth with long delays.

> [!EXAMPLE] A game update
> A game update is 300 MB, and the connection is 50 Mbps. What is the shortest time the download can take?

> [!SOLUTION] Show solution
> 1. Convert the size to bits: $300 \times 8 = 2400$ megabits.
> 2. Divide by the speed: $2400 \div 50 = 48$ seconds.
> 3. The same answer the other way: 50 Mbps is $50 \div 8 = 6.25$ megabytes per second, and $300 \div 6.25 = 48$ seconds.

<Quiz id="q2" />

<Quiz id="q3" />

## The Internet: a network of networks {#internet}

A friend in another city has a LAN of her own. To send her a photo, your LAN and hers have to be joined, and so do the millions of other LANs in homes, offices, schools and data centres.

> [!DEFINITION] Internet
> The Internet is the worldwide network of networks. It joins millions of local networks, so that a device on any one of them can reach a device on any other. No single organisation controls it.

> [!DEFINITION] Internet service provider (ISP)
> An ISP is the company you pay for your connection. It brings a cable, a fibre or a radio link to your building, gives your router its public address (the [section on NAT](#nat) explains what that is), and carries your traffic to the rest of the Internet.

Your photo leaves the home through your router and enters your ISP's network. The ISP connects to larger regional and national networks, and those connect to backbones: bundles of optical fibre that run between cities, across continents and along the floor of the oceans. Near your friend, the photo comes down the same kind of chain: a backbone, her ISP, her router and finally her phone. Company and university networks join in the same way.

There is never only one chain. There are many backbones and many ISPs, joined to each other at many places, so between two homes there are usually several possible routes. If a cable is cut or a building loses power, the data takes another way. Figure 3 shows a route between two homes and the detour that data takes when one link breaks.

![Two homes, yours on the left and your friend's on the right. Each connects to its ISP. The ISPs connect to two backbones, an upper and a lower one, which are joined to each other. A cross marks a broken link on the upper path; a dashed path goes around it through the lower backbone. Above your ISP is a box labelled CDN copy of a video. A university network and a company network hang off the backbones.](figures/internet-route.svg)
*Figure 3. A network of networks. When the upper link breaks, data takes the lower path, and a popular video comes from a copy near your ISP.*

Distance costs time, so large services keep copies of their popular content close to the people who watch it.

> [!DEFINITION] Content delivery network (CDN)
> A CDN is a set of data centres, buildings full of computers, spread around the world, each holding copies of popular content such as videos, pictures and app downloads. A request is answered by a nearby copy instead of the original computer far away.

A popular video usually comes from a copy a few dozen kilometres away instead of from a computer across an ocean, which shortens the latency and keeps the ocean cables free for other traffic.

Many people assume that a company or a government is in charge of the Internet, but no one is: it is thousands of independent networks, owned by ISPs, universities, companies and governments, that have agreed to use the same protocols and to carry each other's traffic. Your LAN is yours; beyond your router the network belongs to your ISP, and beyond that to whoever owns the next link.

### Where the Internet came from {#history}

The design without a centre is older than the Internet itself. In 1969 the research agency of the US Department of Defense funded ARPANET, a network that linked four computers: at the University of California in Los Angeles and in Santa Barbara, at the University of Utah, and at the Stanford Research Institute. Its aim was to let researchers share these expensive machines. No computer was in charge, and each message was routed around links that were busy or broken.

In the 1970s Vint Cerf and Bob Kahn designed rules for joining separate networks into one, and those rules became the Internet Protocol (IP) and the Transmission Control Protocol (TCP) that every connected device still uses. In the 1980s universities and laboratories connected their own networks. In 1991 Tim Berners-Lee, working at the CERN laboratory near Geneva, released the World Wide Web, and by the middle of the 1990s ordinary households were going online. The principle has not changed since: the Internet is decentralised, with no master computer whose failure would stop it.

> [!DEEPER] Going deeper
> A popular story says ARPANET was built to survive a nuclear war. Its builders' aim was sharing scarce computers. The idea of a communication network that survives heavy damage came from Paul Baran's studies at the RAND Corporation in the early 1960s, which proposed cutting messages into blocks and passing them through a mesh of nodes, so that the network keeps working when nodes are destroyed. That idea, packet switching, is the subject of the next section, and ARPANET did use it.

<Quiz id="q4" />

## Packets: data in small pieces {#packets}

Suppose you send a 2 MB photo. That is 2,000,000 bytes, or $2{,}000{,}000 \times 8 = 16{,}000{,}000$ bits: sixteen million highs and lows on a wire. Sending them as one long, unbroken stream causes two problems.

The first problem is errors. A burst of electrical noise or a weak radio signal may change a few bits on the way, and if the photo is one stream, the receiver can only tell that something went wrong somewhere, so the whole photo has to be sent again. The second problem is sharing: while the sixteen million bits go out, they occupy the link, and everybody else has to wait.

> [!DEFINITION] Packet
> A packet is one small piece of a message that crosses a network by itself. A long message is cut into many packets, and the receiver puts them back together. Ethernet sets a common size limit of 1,500 bytes of data per packet.

Even if every packet carried a full 1,500 bytes of the photo, the photo would need 1,334 packets: 1,333 full ones, which hold 1,999,500 bytes, and a last one with the remaining 500 bytes. In practice each packet also spends some of its bytes on labels, so a few more are needed.

Suppose you post a friend a 120-page diary as 120 postcards, one page per card, each card numbered. If card 58 goes missing, your friend sees the gap between 57 and 59 and asks for it, and you post card 58 again. The other 119 cards are fine. Meanwhile the postal vans carry everybody else's mail alongside yours, and nobody waits for your diary to finish.

A packet carries labels, as each postcard carries an address and a page number:

- the **source address**, the device that sent it;
- the **destination address**, the device it is going to;
- a **sequence number**, its place in the message;
- an **error-check code**, a number computed from the data, which lets the receiver notice damage.

The error check works like this. The sender adds up the data's bytes, say 12, 200 and 7, and writes the sum, $12 + 200 + 7 = 219$, into the packet. If noise turns the 200 into 201 on the way, the receiver adds up what it got, finds $12 + 201 + 7 = 220$, sees that 220 is different from the 219 written in the packet, and knows that this one packet must be sent again. Real networks use cleverer codes that catch many more kinds of damage, but the idea is the same.

The labels go at the two ends of the packet, as Figure 4 shows. The header in front holds the addresses and the sequence number, the payload in the middle holds the data itself, and the trailer at the end holds the error-check code. Every protocol has its own exact format, but each carries enough to deliver the packet and check it. The labels play the same role as an instruction's [opcode next to its operands](/instruction-sets-and-machine-code#format), or a file's [name and size kept beside its contents](/ssds-file-systems-and-the-data-journey#inodes): data about the data, so that the machine knows what to do with the rest.

A short chat message shows the idea. The text "Running late, start without me" could travel as four packets:

| Packet | Data |
|---|---|
| 1 | "Running " |
| 2 | "late, " |
| 3 | "start " |
| 4 | "without me" |

Each packet finds its own way across the network, so packets of one message can take different routes and arrive in a different order. If they arrive as 3, 1, 4, 2, the receiver sorts them by sequence number and reads the message in its proper order.

![At the top, one packet drawn as a long bar split into three parts. The header on the left holds source address, destination address and sequence number 3. The payload in the middle holds the text "start ". The trailer on the right holds the error check. Below, four packets arrive in the order 3, 1, 4, 2 and are put back in the order 1, 2, 3, 4, spelling "Running late, start without me".](figures/packets.svg)
*Figure 4. The parts of a packet, and four packets that arrive out of order and are put back in order by their sequence numbers.*

The Internet's way of sharing wires has a name, and so does the older way it replaced.

> [!DEFINITION] Circuit switching and packet switching
> In circuit switching, a complete path from caller to receiver is reserved for the whole conversation, as on the old telephone network. In packet switching, nothing is reserved: each packet is sent on its own, the packets of many conversations share the same links, and the receiver puts each message back together.

On an old telephone call, the path belonged to the call until it ended, and during every pause it sat idle while nobody else could use it. With packet switching, thousands of conversations share the same wires, their packets mixed together the way cars from many different homes share one motorway. No capacity sits reserved and unused, which is why the Internet can carry so much traffic over the same cables.

| | Circuit switching | Packet switching |
|---|---|---|
| Path | reserved for the whole conversation | none reserved; each packet travels alone |
| During silence | the path sits idle | other packets use the link |
| Order of arrival | always in order | may arrive out of order and be re-sorted |
| Used by | the old telephone network | the Internet |

<Quiz id="q5" />

## IP addresses: finding the right computer {#ip-addresses}

A packet's header names its destination, so every device needs an address, as a letter needs a street address.

> [!DEFINITION] IP address
> An IP address is a number that labels one device on a network, so that packets can be delivered to it. IP stands for Internet Protocol. Every packet carries the IP address of its sender and the IP address of its destination.

The older and still most common form is IPv4. An IPv4 address is written as four numbers separated by dots, such as 192.168.1.37, and each number lies between 0 and 255. The reason for that range is that each number is one byte, and eight bits, as [counting in binary](/counting-in-binary) showed, hold 256 values, from 0 to 255. Four bytes make $4 \times 8 = 32$ bits. The table writes out the four bytes of 192.168.1.37 one by one.

| Number in the address | In binary |
|---|---|
| 192 | 11000000 |
| 168 | 10101000 |
| 1 | 00000001 |
| 37 | 00100101 |

Put side by side, the four bytes are the 32 bits that the computer actually stores and sends: 11000000101010000000000100100101. The dots and the decimal numbers are only there to make the address readable for people.

Each of the 32 bits doubles the number of possible patterns, so there are $2^{32} = 4{,}294{,}967{,}296$ IPv4 addresses, about 4.3 billion. When IPv4 was standardised in 1981 that seemed far more than enough. Today the phones, laptops, TVs, watches, cameras and doorbells of the world far outnumber it, and in 2011 the central pool of unused IPv4 addresses was handed out completely.

The replacement is IPv6, whose addresses are 128 bits long. That gives $2^{128}$, about $3.4 \times 10^{38}$, addresses. For every single IPv4 address there are $2^{128} \div 2^{32} = 2^{96}$ IPv6 addresses, about $7.9 \times 10^{28}$. An IPv6 address is written in [hexadecimal](/bytes-hex-text-and-images#hex): eight groups, each of four hex digits, with a colon between neighbouring groups. Each group is 16 bits, and $8 \times 16 = 128$. An example is `2001:0db8:00a4:0000:0000:0000:0000:002a`.

The move from IPv4 to IPv6 has been going on for many years and is far from finished. Most of the Internet runs both side by side, and a phone often has an IPv4 address and an IPv6 address at the same time.

> [!DEEPER] Going deeper
> Long IPv6 addresses have a shorter written form. Leading zeros in each group may be dropped, and one run of groups that are all zero may be replaced by two colons, so the example above is usually written `2001:db8:a4::2a`. Every address that starts with `2001:db8` belongs to a block set aside for examples and documentation, which is why it is used here: no real device has it.

<Quiz id="q6" />

### DHCP: borrowing an address {#dhcp}

Most people have never entered an IP address on their phone by hand. The phone gets one automatically when it joins a Wi-Fi network.

> [!DEFINITION] DHCP
> DHCP, the Dynamic Host Configuration Protocol, is the protocol that gives a device an IP address automatically when it joins a network. The DHCP server, usually inside the router, keeps a pool of free addresses and lends them out.

A hotel works the same way. At check-in you get a room key, you keep the room while you stay, and once you check out the hotel gives it to the next guest. Tomorrow you may be given a different room. When your phone arrives on the home network, four messages pass between it and the router.

| Step | Message | Meaning |
|---|---|---|
| 1 | DISCOVER | The phone, to everyone: "I am new here. Is there a DHCP server?" |
| 2 | OFFER | The router: "You can have 192.168.1.37 for 24 hours." |
| 3 | REQUEST | The phone: "I would like 192.168.1.37, please." |
| 4 | ACKNOWLEDGE | The router: "It is yours." |

The phone sends its first message to every device on the LAN at once, because it does not yet know which one is the server, or even its own address. Along with the address, the offer tells the phone the router's own address, so the phone knows where to send packets that are going out of the home.

> [!DEFINITION] Lease
> A lease is the time for which a DHCP address is lent. When it runs out, the address goes back into the pool unless the device has renewed it.

A phone that stays on the network renews its lease before it runs out. With a 24-hour lease it starts asking halfway through, after $24 \div 2 = 12$ hours, and the router usually agrees, so the phone keeps the same address. A phone that has left simply stops renewing, and its address returns to the pool for the next device. Because addresses are lent and returned, your phone's address is not permanent: it differs at a café, at school and at home, and even at home it can change from day to day.

Without DHCP, someone would have to pick a free address for every device and type it in by hand, and two devices given the same address by mistake would interfere with each other.

> [!DEEPER] Going deeper
> Why four messages and not three? A large network may have several DHCP servers, and all of them may answer the DISCOVER. The REQUEST, which is again sent to every device on the LAN, names the offer the phone accepted, so the other servers know they can put their offered addresses back in the pool. The standard also says what happens if the router does not answer a renewal: at seven eighths of the lease, after $24 \times 7 \div 8 = 21$ hours, the phone asks any DHCP server at all, and if the lease runs out with no answer, it stops using the address.

<Quiz id="q7" />

### NAT: one public address for the whole home {#nat}

IPv4 addresses have run out, yet a home with a dozen devices has all of them on the Internet. The trick is NAT.

The ISP gives the home a single public address, one that the whole Internet can reach, say 203.0.113.7, and inside the home the router lends out private addresses with DHCP: 192.168.1.20 for a phone, 192.168.1.21 for a laptop and 192.168.1.22 for the TV.

> [!DEFINITION] Private address
> A private address is an IP address that has meaning only inside one local network. Millions of homes use the same private addresses, such as 192.168.1.20, and packets addressed to them are never carried across the Internet.

> [!DEFINITION] NAT
> NAT, network address translation, is a job the router does: it rewrites the private addresses of outgoing packets into its own public address, and keeps track of each conversation so that replies reach the right device.

When the phone sends a packet to a video server, the router replaces the packet's source address, 192.168.1.20, with its own public address, 203.0.113.7, before sending it out. The server sees a packet from 203.0.113.7 and sends its reply to 203.0.113.7, so to the outside world the whole home looks like one machine. To hand each reply to the right device, the router uses a second number.

> [!DEFINITION] Port
> A port is a number that labels one conversation on a device, so that a device can hold several conversations at once, such as a video stream and a chat. A port number is 16 bits, from 0 to 65,535. A later chapter on firewalls gives the full picture.

The router keeps a NAT table with one row per conversation. Suppose the phone and the laptop each open a conversation, and both happen to choose port 3100:

| Inside | Outside |
|---|---|
| 192.168.1.20, port 3100 | 203.0.113.7, port 7001 |
| 192.168.1.21, port 3100 | 203.0.113.7, port 7002 |

Inside the home the two conversations cannot be confused, because their addresses differ. Outside they share one address, so the router gives each conversation its own outside port. A reply that arrives at 203.0.113.7, port 7002, matches the second row: the router rewrites its destination to 192.168.1.21, port 3100, and passes it to the laptop. A reply at port 7001 goes to the phone in the same way. An office telephone system works alike: callers dial the company's one main number, and the switchboard puts each call through to the right extension, say extension 214.

![At the top, a phone and a laptop, both using port 3100. In the middle, the router with its public address and a NAT table that maps the phone to outside port 7001 and the laptop to outside port 7002. At the bottom, the Internet and a video server. Orange arrows carry a reply for port 7002 up through the router to the laptop.](figures/nat.svg)
*Figure 5. NAT: two devices share one public address, and the outside port tells the router which device a reply belongs to.*

NAT has a side effect. A row exists only after a device inside the home has started a conversation, so a packet that arrives from outside without a matching row has nowhere to go and is dropped. Strangers on the Internet cannot start a connection to your devices; they can only reply to ones your devices started. That gives some protection, but NAT is no substitute for a real firewall, which a later chapter describes.

The same rule troubles games and calls that link two players directly: if both are behind NAT, neither router has a row for the other's first packet, so both are dropped. There are two common fixes. In hole punching, a shared server on the Internet tells each player the other's public address and port, and both send packets to each other at about the same time, so that each router creates a row that lets the other player's packets in. Where that fails, both players connect to a relay server, which passes their traffic along. When a games console warns about a "strict NAT type", it means that direct connections of this kind are likely to fail.

NAT is a main reason the Internet kept growing after IPv4 addresses ran out: a whole home, office or school uses one public address.

> [!DEEPER] Going deeper
> Three blocks of IPv4 addresses are reserved for private networks: every address that starts with 10, the addresses from 172.16.0.0 to 172.31.255.255, and every address that starts with 192.168. Home routers usually pick one of the 192.168 addresses. The public address 203.0.113.7 in this section comes from a small block set aside for examples, like the IPv6 one above.

<Quiz id="q8" />

## Going further {#going-further}

So far the router has been a box that passes packets out of the home. The next chapter, [routers, TCP, UDP and DNS](/routers-tcp-udp-and-dns), follows a packet from router to router across the Internet, shows how lost packets are noticed and sent again, and explains how a name typed into a browser becomes an IP address.
