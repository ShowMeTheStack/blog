---
title: "Network Layers, Wireless and Firewalls"
slug: "network-layers-wireless-and-firewalls"
date: "2026-12-24"
updated: "2026-12-24"
description: "How the internet splits the work of sending a message into four layers, how the same bits travel over copper, glass and radio, what Wi-Fi passwords and cell towers do, and how firewalls and VPNs decide what gets through and who can see it."
tags: [how-computers-work, networks, network-layers, wi-fi, cellular, firewalls, vpn, beginners]
series: "how-computers-work"
series_order: 28
teaches: [hcw-network-layers, hcw-encapsulation, hcw-transmission-media, hcw-wi-fi-and-wpa, hcw-link-vs-end-to-end-encryption, hcw-cellular-and-handoff, hcw-firewall, hcw-port, hcw-vpn]
mentions: [http, dns, tcp, udp, ip-address, router, utf-8, https, osi-model, stateful-firewall, phishing]
prerequisites: [how-networks-connect-computers, routers-tcp-udp-and-dns, bytes-hex-text-and-images]
merged_from: []
---

You start a video call with a friend while sitting at home on Wi-Fi. Halfway through, you put on your shoes and walk out of the door. The Wi-Fi signal fades behind you, your phone moves the call onto the mobile network, and after a short pause your friend's face is back on the screen. The video app did nothing special to make that happen. It never asked whether its data was travelling by radio to the router in the hallway or by radio to a tower down the street, and nobody wrote one version of the app for Wi-Fi and another for cellular.

That works because the internet divides the job of communication into layers. The two previous chapters met the pieces one at a time: packets and IP addresses in [How Networks Connect Computers](/how-networks-connect-computers), and routers, TCP, UDP and DNS in [Routers, TCP, UDP and DNS](/routers-tcp-udp-and-dns). This chapter stacks those pieces into one model. It then looks closely at the bottom of the stack, where bits become electrical signals, light and radio waves, including Wi-Fi and cellular networks. After that come the guards that decide which traffic may pass, called firewalls, and a last section follows one short message through every layer.

## The four layers {#layers}

Sending a message across the world involves many separate jobs. Someone has to decide what the message says and how it is formatted. Someone has to cut it into packets, number them, and resend any that go missing. Someone has to find a route from one computer to another through thousands of networks. And something has to turn ones and zeros into a signal that can travel down a cable or through the air. If a single program did all of these jobs at once, every small change, such as a new kind of cable, would mean rewriting all of it.

The internet keeps these jobs apart. Each job belongs to its own group of protocols.

> [!DEFINITION] Protocol
> A protocol is an agreed set of rules for how computers exchange messages: what each message must look like, and what the receiver does when one arrives. HTTP, DNS, TCP, UDP and IP are all protocols.

> [!DEFINITION] Layer
> A layer is a group of protocols that all do the same kind of job. Each layer uses the services of the layer directly below it and offers its own services to the layer directly above it.

The usual description of the internet has four layers. From the top, closest to the person using the app, down to the hardware:

| Layer | Its job | Examples |
|---|---|---|
| Application | The content itself, and the rules for one kind of service | HTTP for web pages, DNS for looking up names, email protocols |
| Transport | Getting data from a program on one computer to a program on another, either reliably or quickly | TCP (reliable), UDP (fast) |
| Network | Getting each packet from one computer to another across many networks | IP addresses and routing |
| Physical | Turning bits into real signals and back | Copper wires, optical fiber, radio |

![Four boxes stacked on top of each other. From the top: Application, with the examples HTTP, DNS and email; Transport, with TCP and UDP; Network, with IP addresses and routing; Physical, with wires, radio and fiber. A double-headed arrow runs down the left side, labelled closer to people at the top and closer to hardware at the bottom.](figures/layers.svg)

*Figure 1. The four layers of the internet. Higher layers deal with meaning, lower layers with signals.*

The important promise is the one in the definition: a layer depends only on the service the layer below offers, whatever method that layer uses inside. TCP needs some way to get a packet to another computer, and IP provides it. TCP does not care how IP finds a route. IP in turn needs some way to move bits to the next device, and it does not care whether those bits travel as voltage, light or radio. As long as each layer keeps offering the same service to the layer above, its insides can be changed or replaced without disturbing anything else. Swapping Wi-Fi for cellular in the opening story is exactly such a replacement, at the bottom layer.

> [!DEEPER] Going deeper
> Other books count the layers differently. The internet's own reference description, written in 1989, also has four layers, but it calls the bottom one the link layer and the network layer the internet layer. Its link layer covers more than raw signals: it also includes the rules by which devices take turns on a shared cable or radio channel, such as those of Ethernet and Wi-Fi. An older international model, called the OSI model, splits the same work into seven layers. Its numbering survives in everyday speech among network engineers: "layer 3" means the network layer where IP lives, and "layer 7" means the application layer.

<Quiz id="q1" />

## Down the stack and back up {#down-and-up}

To see the layers at work, follow one request. You open a weather app, and it asks a server for today's forecast. On your phone, the request travels down the four layers. On the server, it travels back up.

On the way down, each layer adds a little information of its own in front of what it was given.

> [!DEFINITION] Header
> A header is a block of labels that a layer adds in front of the data it receives from the layer above. The data inside is carried untouched. Wrapping data in one header after another on the way down is called encapsulation.

1. **Application layer.** The app writes an HTTP request, a short piece of text that says in effect "please send the forecast for my town". Suppose the request is 100 bytes long.
2. **Transport layer.** TCP adds a header of at least 20 bytes. It holds the numbers that tell the two computers which program each piece belongs to, a sequence number that puts the pieces back in order, and a checksum for spotting damage on the way. The request is now 120 bytes.
3. **Network layer.** IP adds its own header, also at least 20 bytes. It holds the source IP address (your phone) and the destination IP address (the server). Now there are 140 bytes.
4. **Physical layer.** The 140 bytes become a signal: pulses of voltage on a copper wire, flashes of light in a glass fiber, or radio waves.

![Four rows, one per layer. The application row is a single box labelled request, 100 bytes. The transport row adds a box labelled TCP 20 to the left of the request, making 120 bytes. The network row adds a box labelled IP 20 to the left of those two, making 140 bytes. The physical row shows the same 140 bytes leaving as a square wave signal.](figures/wrapping.svg)

*Figure 2. Each layer wraps what it receives in its own header. The 100-byte request leaves the phone as 140 bytes.*

At the server the same layers act in the opposite order. The physical layer turns the signal back into bytes. The network layer checks that the destination address is the server's own and removes the IP header. The transport layer checks the checksum, uses the sequence number to put the data in the right place, removes the TCP header and hands the 100-byte request to the web server program. Only that program, at the top, reads what the request actually asks for.

The headers cost something. In this small example, 40 of the 140 bytes are labels, which is 28.6% of everything sent. Large transfers fill each packet as full as the link allows. A typical Ethernet or Wi-Fi link carries at most 1,500 bytes in one packet, so a full packet carries 1,460 bytes of data, and the same 40 bytes of labels are only 2.7% of it.

An everyday picture helps. Imagine mailing a long letter to a cousin in another country.

- **The letter itself** is the application layer: the words your cousin will actually read.
- **The page numbers and your return address** are the transport layer. A long letter may go out in several envelopes, and the numbers let your cousin read the pages in order and notice a missing one, while the return address says where to reply.
- **The envelope with your cousin's address** is the network layer: it is what the post office reads to choose a route.
- **The mail carriers, sorting machines, trucks and planes** are the physical layer: they move the envelopes.

The truck driver never opens the envelope, and you do not need to know which truck carried your letter. Each part of the system does its own job and trusts the others to do theirs.

This trick of hiding detail inside layers has appeared many times in this series. Apps work with file names, while the numbered blocks on the drive stay hidden, as [the chapter on files and system calls](/files-system-calls-and-devices#file-system) showed. Programmers write in a programming language and let [the compiler](/from-source-code-to-machine-code) produce the machine code. The whole series is one tall stack: transistors make logic circuits, circuits make a CPU, the operating system runs on the CPU, programs run on the operating system, and protocols run inside programs. Networking adds four more floors at the top: HTTP on top of TCP, TCP on top of IP, and IP on top of the physical layer. A programmer building a chat app works with HTTP requests, far above the level of voltages.

<Quiz id="q2" />

## Copper, glass and radio {#media}

The physical layer has one job: to move bits from one device to the next one. Three kinds of medium do almost all of this work.

- **Copper wire.** An Ethernet cable carries bits as changes of voltage: one voltage level means 1, another means 0. Copper is cheap and works well over the length of a building.
- **Optical fiber.** A fiber is a strand of glass thinner than a hair. Bits travel as pulses of light, with light meaning 1 and darkness meaning 0. Fiber carries enormous amounts of data over long distances, so it forms the internet's backbone, including the cables laid across the ocean floor.
- **Radio.** Radio sends bits as electromagnetic waves through the air, with no cable at all. Wi-Fi uses radio, and so do the 4G and 5G mobile networks. A radio transmitter encodes bits by changing one property of its wave: its strength (amplitude), how quickly it wiggles (frequency), or the timing of its peaks (phase).

![Three rows each carry the bits 1 0 1 1 0, written above five columns. The copper row is a square wave, high for each 1 and low for each 0. The fiber row is a strip of five cells, bright yellow for each 1 and dark for each 0. The radio row is a wave whose swings are large for each 1 and small for each 0.](figures/media.svg)

*Figure 3. The same five bits, 10110, as voltage on copper, light in a fiber and the strength of a radio wave.*

Real equipment uses cleverer patterns, often packing several bits into each change of the signal, but the principle is the same in all three: the two ends agree on which states of the signal mean which bits. That agreement is the physical layer's whole service. The layers above receive bits and never learn which medium carried them.

> [!DEFINITION] Wi-Fi
> Wi-Fi is a wireless local network. Devices exchange data by radio with a nearby router (or a separate access point), which broadcasts and listens over a range of roughly one home or one floor of an office.

<Quiz id="q3" />

## Wi-Fi passwords and WPA {#wpa}

A signal on a wire reaches only the device at the other end of that wire. A radio signal reaches every device in range: your own laptop, but also the neighbour's laptop through the wall and a stranger's phone in the street outside. Without some protection, anyone nearby with the right receiver could record everything your devices send and receive.

> [!DEFINITION] WPA
> WPA (Wi-Fi Protected Access) is the standard that encrypts, or scrambles, the radio traffic between a device and its Wi-Fi router. The keys used for the scrambling are derived from the network's Wi-Fi password, so a neighbour who does not know the password receives only meaningless data.

> [!DEFINITION] Open network
> An open Wi-Fi network has no password. Its radio traffic is not encrypted, so anyone in range can read it.

WPA has a clear limit. It protects one hop, the stretch of radio between your device and the router. The router decrypts what it receives and sends it onward over the cable to your internet provider and beyond, exactly as your app handed it down. If the app sent plain, unencrypted data, that data is readable again on every link after the router.

> [!DEFINITION] Link encryption and end-to-end encryption
> **Link encryption** protects data over one link, such as the radio between your phone and the router, and is removed at the far end of that link. WPA is link encryption. **End-to-end encryption** is applied by the program on your device and removed only by the program at the final destination, so the data stays scrambled across every link in between. HTTPS, the secure form of HTTP, encrypts end to end between your browser and the website.

The two kinds of protection work together. WPA keeps the neighbours out of your home network, and HTTPS keeps your bank details private all the way to the bank, however many networks lie in between. A later chapter of this series explains how HTTPS scrambles data.

> [!WARNING]
> On open Wi-Fi in a cafe, hotel or airport, anyone nearby can capture the radio traffic. Only traffic that carries its own encryption, such as an HTTPS website or an app that encrypts its messages, stays private. Treat a network you do not control as public.

> [!DEEPER] Going deeper
> Most routers today use WPA2 or its successor WPA3. In the home ("personal") mode of WPA2, the key for each device is computed from the shared password and from values the device and router exchange in the open when the device joins. Anyone who knows the password, such as another cafe customer, and who records that exchange can compute the same key and read the device's traffic. WPA3 replaces the exchange with one in which each device ends up with its own key that a password-holding eavesdropper cannot compute, and it stops an attacker from testing millions of password guesses against a recording.

## Cell towers and handoffs {#cellular}

Away from Wi-Fi, a phone reaches the internet through the mobile network.

> [!DEFINITION] Cell tower (base station)
> A cell tower, also called a base station, is a fixed radio antenna that covers an area around it, called a cell. It links the phones inside its cell to the mobile operator's network.

The tower may be a few hundred metres away or several kilometres away. It receives your phone's radio signal and turns it into ordinary digital data. From there, the data travels over fiber to the operator's core network, a private backbone that belongs to the mobile company. The core network hands the data over to the public internet, where your packets are routed exactly like anyone else's.

![A vertical path of five boxes connected by arrows. Your phone connects by a dashed radio arrow to a cell tower; the tower connects by a fiber arrow to the mobile operator's core network; the core network connects by fiber to the internet backbone; the backbone connects to the website's server.](figures/cellular.svg)

*Figure 4. The path from a phone to a server over the mobile network. Only the first hop is radio.*

Cells are limited in size, so a moving phone keeps leaving one cell and entering the next.

> [!DEFINITION] Handoff (handover)
> A handoff is the transfer of a phone's connection from one cell tower to a neighbouring tower as the phone moves and the neighbour's signal becomes stronger. The network arranges it while the connection stays in use.

Suppose a highway has a tower about every 3 km. A phone in a car enters a new cell roughly every 3 km, so a 60 km drive involves about 20 handoffs. At 90 km/h, that is one every 2 minutes. Most handoffs go unnoticed, though one can cause a brief glitch in a phone call.

Mobile networks come in generations, and the two in wide use today are 4G and 5G. Much of 5G's extra speed comes from its use of higher radio frequencies, where there is plenty of room for more data. Higher frequencies come with a cost: those waves do not travel as far, and walls block them more easily. A tower using them covers a much smaller cell, so the towers must stand much closer together.

Small changes in reach make large changes in the number of towers. Picture each tower covering a square patch of land. If the reach drops from 3,000 m to 300 m, the patch becomes 10 times narrower in each direction. Ten small patches then fit along each side of one big patch, so covering the same land takes $10 \times 10 = 100$ small towers in place of one large one. That trade suits dense cities, where many people crowd into a small area and short distances are normal. In the countryside, the longer reach of 4G often wins.

<Quiz id="q4" />

## Moving from Wi-Fi to cellular {#switching}

Back to the video call from the start of the chapter. As you walk away from home, the Wi-Fi signal grows weaker, and at some point the phone gives up on it and switches to the mobile network. Phones prefer Wi-Fi when both are available, because data sent over home Wi-Fi does not count against a mobile data plan.

What changes in the switch is the physical layer: a different radio, different frequencies, and a tower at the other end in place of the home router. TCP, IP, DNS and HTTP stay exactly as they were. The video app sends the same requests in the same format to the same server.

There is one visible side effect. An IP address belongs to the network a device is attached to, so on the mobile network the phone receives a new address. A TCP connection is tied to the addresses at its two ends, so connections that were open over Wi-Fi may break, and the app has to open new ones from the new address. That reconnection is the short pause before your friend's face comes back. The app's code never changed; it simply asked the layers below for a fresh connection.

<Quiz id="q5" />

## Firewalls and ports {#firewalls}

Not all traffic that reaches a computer is welcome. Strangers on the internet constantly try to connect to every address they can find, looking for a service with a weak password or a known flaw, and malicious programs try to send data out. Every network that joins the internet therefore needs a guard.

> [!DEFINITION] Firewall
> A firewall is hardware or software that watches the traffic going into and out of a network or a single device and blocks connections that break its rules.

Firewalls live in two places. A home router has one built in, which guards the whole home network from the internet. The operating system on a laptop or phone has its own software firewall, which guards that one device, for example while it sits on a cafe's network among strangers.

To understand a firewall's rules, one more idea is needed. An IP address gets a packet to the right computer, but a computer runs many programs that talk on the network at the same time. Something must say which program each packet is for.

> [!DEFINITION] Port
> A port is a number that picks out one service on a device, meaning one program waiting for connections. If the IP address is the street address of an apartment building, the port is the apartment number inside it.

Some ports are fixed by convention so that everyone knows where to knock. Web servers wait on port 80 for plain HTTP and on port 443 for HTTPS, and mail servers receive email from each other on port 25. The TCP header from the [wrapping example](#down-and-up) carries the source and destination port numbers. Each is 16 bits long, so, as [counting in binary](/counting-in-binary) showed, it has $2^{16} = 65{,}536$ possible values, from 0 to 65,535.

A firewall rule describes a kind of traffic by its direction (coming in or going out), where it comes from, where it is going (address and port) and the type of connection. The firewall compares each new connection with its rules from the top, and the first rule that matches decides what happens. A small bakery runs one server that hosts its website and receives its email. The server's firewall has four rules:

| Rule | Direction | From | To port | Action |
|---|---|---|---|---|
| 1 | Inbound | Anywhere | 80 or 443 (web) | Allow |
| 2 | Inbound | Anywhere | 25 (mail) | Allow |
| 3 | Inbound | Anywhere | Any | Block |
| 4 | Outbound | This server | Any | Allow |

Six connections arrive. For each one, the firewall reads down the table and stops at the first rule that matches:

| Packet | What it is | Direction | Port | First match | Result |
|---|---|---|---|---|---|
| A | A customer opens the website securely | Inbound | 443 | Rule 1 | Allowed |
| B | An email arrives for the bakery | Inbound | 25 | Rule 2 | Allowed |
| C | A stranger tries to log in remotely | Inbound | 22 | Rule 3 | Blocked |
| D | The server downloads software updates | Outbound | 443 | Rule 4 | Allowed |
| E | A customer follows an old plain-web link | Inbound | 80 | Rule 1 | Allowed |
| F | A stranger tries to open a remote desktop | Inbound | 3389 | Rule 3 | Blocked |

Four connections get through and two are blocked. Rule 3 on its own would match every inbound connection, but it only ever sees the ones that rules 1 and 2 have not already allowed. That is how "block everything else" is usually written: as a broad rule placed after the specific ones.

Order matters a great deal. Suppose someone tidies the table and moves the block rule to the top. Which of the six connections still get through?

> [!SOLUTION] Show solution
> 1. The block rule is now rule 1: inbound, from anywhere, to any port, block.
> 2. Packets A, B, C, E and F are all inbound, so each one matches the new rule 1 first and is blocked. The allow rules for the web and mail ports are never reached.
> 3. Packet D is outbound, so it does not match the block rule. It falls through to the outbound rule and is allowed.
> 4. Only 1 connection gets through and 5 are blocked. The bakery's website and its email have both gone silent, although every rule in the table is still there.

> [!DEEPER] Going deeper
> When the server in packet D downloads its updates, the replies come back inbound, to a high-numbered port the server picked for that one connection. Taken literally, rule 3 would block them. Real firewalls are stateful: they keep a table of the connections that started from inside and let the replies belonging to those connections back in, while still blocking new inbound connections that no rule allows. Every home router works this way, which is why your laptop can browse the web while strangers cannot open connections to it.

<Quiz id="q6" />

## What a firewall cannot do, and VPNs {#vpn}

A firewall judges traffic by addresses, ports and directions. It does not understand what the traffic means. Suppose an email tricks you into visiting a fake bank website that asks for your password, a trick called phishing. Your browser connects to port 443, exactly like a visit to a real bank, so the firewall allows it. The firewall did its job correctly and the attack still worked. For that reason, security relies on several defences at once: firewalls to block unwanted connections, encryption to keep data private, software updates to repair known flaws, and people who know how to recognise a scam.

A different tool addresses a different problem: who can see your traffic on the way.

> [!DEFINITION] VPN
> A VPN (virtual private network) creates an encrypted tunnel from your device to a relay server, run by a VPN company or by your employer, and sends all of your traffic through that tunnel. The relay then forwards the traffic to its real destinations.

With a VPN switched on, anyone between you and the relay (the cafe's Wi-Fi, a stranger nearby, your internet provider) sees only scrambled data going to one address, the relay's. The websites you visit see the relay's IP address in place of yours. That is useful on networks you do not trust, and it is how many employees reach their company's internal network from home.

A VPN does not make you anonymous. The VPN company can see everything the cafe network would have seen: which sites you visit, and the content of any traffic that is not encrypted end to end. A VPN moves your trust from the local network to the VPN company, and it is worth using only when the company deserves that trust more than the network you are on.

<Quiz id="q7" />

## One message, every layer {#one-message}

All the pieces are now in place to follow one message from start to finish. You type "Happy birthday! 🎂" to a friend in a messaging app and tap Send.

![Two columns of boxes. Under Your phone, from top to bottom: App, 20 bytes of text; DNS, with the server's IP address; TCP, 1 numbered packet; IP, adds both addresses; Radio, sends signals. An arrow along the bottom, labelled routers along the way forward the packet, leads to the Server column, which reads from the bottom up: Physical, receives signals; IP, checks the address; TCP, checks and orders; App, reads the message; and at the top, To your friend, down an open link.](figures/message.svg)

*Figure 5. One message on its way down the layers of the phone and up the layers of the server. The numbered steps below follow the same path.*

1. **The app encodes the text.** The app turns the characters into bytes using UTF-8, the encoding from [the chapter on text as numbers](/bytes-hex-text-and-images#unicode). The message has 17 characters and takes 20 bytes: each of the 16 ordinary characters takes one byte (the letter H is 72), and the cake emoji takes 4 bytes. The app adds its own labels, such as who the message is for, and hands everything to the operating system.
2. **DNS finds the server.** The phone needs the IP address of the app's server. It asks DNS for the name messages.example.com and gets back the address shown in Figure 5. Both the name and the address come from ranges set aside for examples, so they belong to no real company.
3. **TCP prepares the delivery.** TCP opens a connection to the server, if one is not already open. The message, even with its labels, is far smaller than the 1,460 bytes of data one packet can carry, so it travels as a single packet. TCP adds its header with a sequence number and a checksum.
4. **IP adds the addresses.** The IP header names your phone's address as the source and the server's address as the destination.
5. **The physical layer sends it.** The phone's radio transmits the packet over Wi-Fi to your router, or over the mobile network to a tower. From there it travels through your internet provider, along fiber backbones, and perhaps through a cable under the sea.
6. **Routers forward it.** Each router along the way reads only the IP header and passes the packet one hop closer to the server.
7. **The server climbs back up.** The server's physical layer receives the signal, IP confirms the address, TCP checks the checksum and the order, and the messaging program at the top reads the message and its label naming your friend.
8. **The server passes it on.** Your friend's phone keeps a connection open to the server, so the server can send the message straight down that connection. The whole stack works again, in the other direction.
9. **The friend's app decodes it.** Your friend's phone climbs up the layers, and the app turns the 20 bytes back into "Happy birthday! 🎂" on the screen.

All of this usually takes a second or two. No layer knew the details of the others. The routers read only the IP headers, and the messaging app has no way of telling whether its bytes crossed the city by radio, copper or glass.

<Quiz id="q8" />

## Exercise: who can see what {#exercise}

You sit in an airport, connected to its open Wi-Fi network, with a VPN switched on. You read your email on the email provider's website, over HTTPS. For each of the following, say what they can learn: (a) a stranger nearby with a radio receiver, (b) the airport's network operator, (c) the VPN company, and (d) the email website.

> [!SOLUTION] Show solution
> 1. **The stranger nearby.** The open network adds no radio encryption, so the stranger can capture your packets. But the VPN has already scrambled everything inside its tunnel, so the stranger sees only scrambled data going to the VPN relay's address.
> 2. **The airport operator.** It sees the same as the stranger: that your device is connected, how much data it sends, and that all of it goes to one VPN relay. It cannot see which websites you visit.
> 3. **The VPN company.** The tunnel ends at its relay, so it can see that you connect to your email provider and when. It cannot read your email, because the HTTPS encryption runs end to end from your browser to the email website, inside the VPN tunnel.
> 4. **The email website.** It decrypts the HTTPS traffic, so it sees everything you do in your mailbox. It sees the VPN relay's IP address in place of yours, but it still knows who you are, because you logged in.

## Going further {#going-further}

The next chapter, [How the Web Works](/how-the-web-works), climbs to the top of the stack and looks at what travels inside all those HTTP requests: web addresses, the HTML, CSS and JavaScript of a page, and the cookies that let websites remember you. The operating systems series treats [firewalls](/authentication-and-security-defenses#firewalls) as one defence among many, and the cryptography series shows how a real VPN builds its encrypted tunnel in [WireGuard](/wireguard).
