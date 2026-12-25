---
title: "APIs, Virtual Machines, Containers and the Cloud"
slug: "apis-virtual-machines-and-the-cloud"
date: "2026-12-24"
updated: "2026-12-24"
description: "How programs ask each other for things through APIs, who asks and who answers, and where the answering computers live: virtual machines, containers and the rented data centres people call the cloud."
tags: [how-computers-work, abstraction, api, rest, client-server, virtual-machines, containers, cloud, beginners]
series: "how-computers-work"
series_order: 33
teaches: [hcw-abstraction, hcw-api, hcw-rest-api, hcw-http-methods, hcw-client-server, hcw-virtual-machine, hcw-hypervisor, hcw-container, hcw-cloud-computing, hcw-elasticity]
mentions: [json, http-status-codes, virtual-memory, docker, data-centre, outage]
prerequisites: [joins-nosql-and-databases-at-scale]
merged_from: []
---

Open a weather app and it tells you that London is at 15 °C and partly cloudy. Your phone has no thermometer outside in London and no weather satellite. The forecast came from somewhere else, and if you ask where, the usual answer is "from the cloud". That answer sounds like magic, and it hides a good deal of ordinary machinery.

This chapter opens up that machinery. It starts with the idea that holds every layer of this series together, then shows how one program asks another for information, who does the asking and who does the answering, and finally where the answering computers actually live: inside virtual machines, inside containers, and inside the huge rented buildings that people call the cloud.

## The idea behind every layer {#abstraction}

Think back over the climb so far. The series began with [electricity and switches](/electricity-and-the-transistor), combined switches into [logic gates](/logic-gates-and-boolean-logic), combined gates into circuits that add and [memory that remembers](/registers-addresses-and-ram), and built a [CPU](/inside-the-cpu-simplepc) that follows instructions. An [operating system](/what-an-operating-system-does) then shared that CPU among programs, [programming languages](/programming-languages-the-basics) and [compilers](/from-source-code-to-machine-code) let people write instructions in something close to English, [networks](/how-networks-connect-computers) connected computers, the [web](/how-the-web-works) ran on top of the networks, and [databases](/databases-tables-queries-and-indexes) kept huge amounts of data in order.

Each step repeated the same move. A new layer let people stop thinking about the layer underneath and work with something simpler. Someone designing a logic gate thinks about on and off and does not track individual electrons. A programmer writes "add these two numbers" and does not think about which gates fire. You read a web page without thinking about the packets that carried it. This move has a name.

> [!DEFINITION] Abstraction
> An abstraction is a simpler way of using something that hides the details of how it works. In a computer, each layer is an abstraction over the layer below it: it offers a small set of easy operations and keeps the messy details out of sight.

![Nine stacked bars that get wider toward the top. From the bottom: electricity; transistors and logic gates; circuits and memory; CPU and instruction set; operating system; languages and compilers; networks, the web and security; databases; applications. Text above and below the stack reads: each layer uses the one below and hides its details.](figures/layers.svg)

*Figure 1. The layers of this series. Each one is built from the layer under it and lets the layer above forget the details.*

Many computer scientists call abstraction the most powerful idea in computing, and the stack in Figure 1 shows why. No single person understands every layer in full detail. A hardware engineer may spend a whole career on transistors and circuits. An operating-system developer works on scheduling and memory. A web developer writes pages and connects them to services. Each of them trusts the layers below to do their job and offers a clean layer to the people above. This division of labour is what lets thousands of people, most of whom never meet, build systems that no single person could ever hold in their head.

Every hidden layer keeps running underneath. When you watch a video, electrons still flow through transistors, the operating system still schedules programs and packets still cross the network. You simply do not have to think about them. When a lower layer fails, for example when a disk fills up or a cable comes loose, the problem shows up in the layers above as an error message, and someone has to look under the abstraction to fix it.

<Quiz id="q1" />

## APIs: how programs ask each other for things {#apis}

Back to the weather app. The phone gets its forecast by sending a message over the Internet to a computer run by a weather company, which sends the forecast back. That raises a practical question: how does the app know what to ask for, and in what form? The weather company publishes the rules.

> [!DEFINITION] API
> An API (Application Programming Interface) is a published set of rules that says how one program may ask another program for data or for a service. It lists which requests are allowed, what information each request must include, and what form the answer will take. It works as a contract between the two programs.

A restaurant menu is a good picture of an API. The menu lists the dishes you can order. You place an order, the kitchen cooks it, and a waiter carries the plate out to you. You never need to know the recipes, the brand of the oven or how many cooks are working tonight. The kitchen could replace every oven next week and you would not notice, as long as the menu stays the same and the dishes keep arriving.

| In the restaurant | In software |
|---|---|
| the menu | the API: the list of requests you may make |
| your order | a request from your app |
| the kitchen | the server program that does the work |
| the waiter bringing the plate | the response coming back to your app |

APIs are everywhere once you look for them. A maps app asks a map company's API for a route. A ride-sharing app asks a payment company's API to charge your card at the end of the trip. A social media app asks its own company's API for the next batch of posts in your feed. In each case the app knows only the menu; the system behind it stays hidden.

An API is the same idea as the abstractions in Figure 1, applied to programs that talk to each other. The operating system gives programs simple operations such as "open this file" in place of raw hardware, and a programming language gives people readable statements in place of machine code. An API gives one program a short menu of things it can ask another program to do. The caller says what it wants, and the program behind the API decides how to do it. The caller depends only on the contract, so the weather company can move its servers, rewrite its software or change its database without breaking a single app.

<Quiz id="q2" />

## REST APIs: a request and its reply {#rest}

There are several styles of API. The one most web and mobile apps use is called REST.

> [!DEFINITION] REST and REST API
> REST stands for Representational State Transfer. The reply to a request carries a representation of the thing you asked about, a snapshot of its current state, such as today's weather in one city. A REST API is a web API built in this style: apps send requests to fixed web addresses using the methods of HTTP, and the replies are usually written in JSON.

You do not need to remember what the letters stand for. The computer scientist Roy Fielding described the style and gave it this name in his doctoral thesis in 2000. What matters is that a REST request is an ordinary HTTP request, the same kind of message your browser sends for a web page (HTTP was introduced in the chapter on [routers, TCP and DNS](/routers-tcp-udp-and-dns)). Figure 2 shows the weather app's request and the server's reply.

![At the top, three boxes in a row: your app, the API and the weather server. A blue arrow marked request runs from the app over the top to the server, and a green arrow marked response runs back underneath to the app. Below, a blue card shows the request: GET /weather?city=London, then the headers Host: api.weatherservice.com and Accept: application/json. A green card shows the response: the status 200 OK and a JSON object with city London, temperature 15, unit Celsius, condition Partly cloudy and humidity 65.](figures/rest-exchange.svg)

*Figure 2. One REST exchange. The app sends a short request; the server answers with a status line and the data in JSON.*

> [!DEFINITION] Headers
> Headers are extra lines of information attached to a request or a response, describing the message rather than forming its main content. They work like the address and the return address written on an envelope.

Each part of the request has a job.

| Part | In the example | What it means |
|---|---|---|
| method | `GET` | "send me something"; GET retrieves data |
| path | `/weather` | which thing (which resource) the app wants |
| parameter | `?city=London` | a detail of the request: which city |
| header | `Host: api.weatherservice.com` | which server the request is for |
| header | `Accept: application/json` | the app would like the answer in JSON |

The reply starts with a status. The number 200 with the words "OK" means the request worked. If the app had asked for a city the service does not know, the status would be 404 "Not Found" instead. After the status comes the data, written in JSON, the same text format of named values inside curly braces that you met with the document databases in the [previous chapter](/joins-nosql-and-databases-at-scale). The app reads two values from it, the temperature 15 and the condition "Partly cloudy", and shows "15 °C, partly cloudy" next to a little cloud icon. It can show the humidity of 65 percent too, or ignore it. You never see the request or the reply. The app sends one, reads the other and draws the result, all in a fraction of a second.

HTTP has a handful of methods, and four of them cover almost everything a REST API does.

| Method | Meaning | Example | SQL twin |
|---|---|---|---|
| GET | retrieve | today's weather | SELECT |
| POST | create | add a comment | INSERT |
| PUT | update | rename your profile | UPDATE |
| DELETE | remove | delete an address | DELETE |

The four methods do the same four jobs as the four SQL commands from the [database chapter](/databases-tables-queries-and-indexes), and very often a database is what sits behind a REST API. Suppose the weather app lets you save favourite places. When you add a place called Home, the app sends a POST request; the server turns it into an INSERT, stores a new row and answers with the status 201 "Created". When the app later sends a GET for your saved places, the server runs a SELECT and turns the rows it gets back into JSON. The API is a friendly front door to the database, and the app never writes a line of SQL.

This is how a great deal of modern business software is put together. A flight-booking website owns no aeroplane seats; it asks each airline's API which seats are free and books them through the same API. An online shop does not handle card payments itself; it calls a payment company's API. A restaurant's website shows a map by calling a mapping company's API. Companies build products by joining other companies' APIs, much as children build models from LEGO bricks that all share the same studs.

<Quiz id="q3" />

## Clients and servers {#clients-servers}

The weather exchange has two sides, and they have standard names.

> [!DEFINITION] Client and server
> A client is whatever makes a request: an app or a browser, or the phone or laptop it runs on. A server is whatever answers: a program that waits for requests, does the work and replies, or the computer that program runs on.

In everyday use the phone plays the client and a computer in a data centre plays the server. When you watch a video, your phone asks a video server for the next few seconds of film. Share a holiday picture and the phone uploads it for a storage server to keep. When you search the web, your browser sends your words to a search company's server and gets a page of results back.

Client and server are roles, and the same program can play both. The weather company's server answers your phone, but to build the forecast it may itself ask another company's API for satellite data. For that second request it is the client.

A single server often looks after thousands or even millions of clients. It can do this because of the process and thread machinery of the [operating system](/what-an-operating-system-does). The server program runs many workers at once, each handling one request, and the operating system shares the CPU cores among them. Requests that arrive while every worker is busy wait in a short queue, as Figure 3 shows.

![On the left, four client boxes labelled phone, laptop, tablet and phone, each with an arrow pointing to one large server box on the right. Inside the server, a row of small boxes holds the waiting requests, and below it four boxes labelled worker 1 to worker 4 each handle one request at a time.](figures/clients-server.svg)

*Figure 3. Many clients, one server. Each worker handles one request at a time; the others wait their turn in a queue.*

Some friendly numbers show how far this goes. A millisecond is one thousandth of a second. Suppose answering one forecast request takes the server 2 milliseconds of work. One worker then answers 500 requests every second, so 8,000 waiting requests take it 16 seconds. With 16 workers sharing the load, the same 8,000 requests are done in one second, and that is 480,000 requests a minute. A phone with the weather app open asks for an update perhaps once a minute, so this one server could keep 480,000 phones up to date. A company with a few dozen such servers can serve millions of people.

<Quiz id="q4" />

## Virtual machines: a computer inside a computer {#virtual-machines}

Where does the weather server run? If the company rents its servers from a cloud provider, as many companies now do, the server is almost never a physical box set aside for that company. It is a pretend computer made of software.

Imagine a program that behaves exactly like a whole computer. It offers a CPU, memory and a disk, you can install an operating system on it, and that operating system can run ordinary programs. None of those programs can tell that the computer underneath them is not real hardware.

> [!DEFINITION] Virtual machine
> A virtual machine (VM) is a computer made entirely of software, with a pretend processor, pretend memory and a pretend disk. It runs its own operating system and programs, and one physical computer can run many virtual machines at the same time.

> [!DEFINITION] Hypervisor
> A hypervisor is the software in charge of virtual machines: it builds them, starts and stops them and gives each VM its share of the real CPU, memory and storage. It also keeps the VMs apart so that none of them can see into another.

There are three main reasons to use virtual machines.

1. **Isolation.** A crash or a virus inside a VM stays inside that VM. The real machine and the other VMs carry on, so a VM is a safe, sealed room in which to run something risky.
2. **Compatibility.** If you need a program that runs only on a different operating system, you can create a VM with that operating system and run the program there, without replacing the operating system on your own computer.
3. **Efficiency.** Most small servers sit idle for much of the day. A company that needs 20 servers can run 20 virtual servers on one powerful machine instead of buying 20 physical ones, and fill that machine's time properly.

The hypervisor divides the real machine among its VMs in the same way that the operating system divides the CPU and memory among its processes. There are two kinds of hypervisor. A Type 2 hypervisor is an ordinary program running on top of a normal operating system, such as an app on a laptop that runs Windows inside a Mac. A Type 1 hypervisor runs directly on the hardware with no operating system underneath it. It wastes less of the machine, and it is what many cloud providers use. The names come from a 1973 thesis by Robert Goldberg, which classified the two arrangements.

Virtual machines may remind you of [virtual memory](/what-an-operating-system-does). With virtual memory, each process believes it has the whole memory to itself, while the operating system quietly shares one physical memory among all of them. With virtual machines, each operating system believes it has a whole computer to itself, while the hypervisor quietly shares one physical machine among all of them. It is the same trick one level further up.

The trick has a cost. Each VM is a full computer, so each one carries a complete operating system of its own. The next section looks at what that costs and at a lighter alternative.

> [!DEEPER] Going deeper
> In 1974 Gerald Popek and Robert Goldberg wrote down what a hypervisor must provide. A program must behave in a VM exactly as on the real machine (equivalence), the hypervisor must stay in charge of the real resources (resource control), and most instructions must run directly on the real CPU at full speed, with only the sensitive ones, such as those that change memory mappings or talk to devices, handed to the hypervisor (efficiency). They also gave a simple test that tells whether an instruction set allows it. Many older processors broke their rules, so early PC hypervisors had to rewrite parts of the guest's code as it ran. Modern processors from Intel, AMD, Arm and the RISC-V designs add special hardware support, which is why today's VMs run almost as fast as the bare machine. The [RISC-V series](/build-a-tiny-hypervisor-1) builds a tiny hypervisor using that support.

<Quiz id="q5" />

## Containers: lighter than virtual machines {#containers}

A virtual machine's operating system brings its own kernel, its own file system and its own device drivers. Run ten VMs and you run ten copies of an operating system, each taking memory and disk space before any app has done anything useful.

Some made-up but realistic round numbers show the cost. Suppose a copy of an operating system needs 2 gigabytes of memory and each app with its libraries needs 1 gigabyte. Ten apps in ten VMs need ten operating-system copies, 20 gigabytes, plus 10 gigabytes for the apps, 30 gigabytes in all. Most of that memory holds the same operating system ten times over.

> [!DEFINITION] Container
> A container is a self-contained package holding an app and everything it depends on: its code, its libraries and its settings files. It does not hold a whole operating system. All the containers on a machine share the kernel of the machine's one operating system.

> [!DEFINITION] Container runtime
> A container runtime is the program that starts, stops and keeps apart the containers on a machine. Docker is the best-known example.

With containers, the same ten apps need one operating system, 2 gigabytes, plus the same 10 gigabytes for the apps, 12 gigabytes in all, which saves 18 gigabytes. A container also starts about as quickly as an ordinary program, because there is no operating system to boot inside it.

The name comes from shipping. Before standard shipping containers, every cargo was packed differently and loaded by hand. A shipping container has a standard size, stacks neatly and fits on any ship, train or lorry built for containers, whatever is packed inside. A software container works the same way. Whatever the app is written in and whatever libraries it needs, the package runs in the same way on a developer's laptop, on a test server and on the company's production servers in the cloud. That ends a very old complaint among programmers: "it works on my machine, so why not on yours?" The answer was usually a slightly different library or setting, and a container carries its own.

![Two stacks side by side. Left: hardware at the bottom, a hypervisor on it, and two virtual machines on top. Each virtual machine holds an app, its libraries and a guest operating system, Linux for the shop app and Windows for the chat app; a note says each VM carries a whole OS. Right: hardware, one operating system with a shared kernel, a container runtime, and two containers that each hold only an app and its libraries; a note says containers share one kernel.](figures/vm-vs-container.svg)

*Figure 4. The same two apps as virtual machines (left) and as containers (right). Each VM brings a complete operating system; the containers share one.*

Figure 4 shows the difference in where the walls are. A virtual machine is walled off at the level of the hardware, with a pretend processor, pretend memory and an operating system all of its own. A container is separated at the level of the app: it has its own files and libraries, but it shares the kernel with every other container on the machine.

| | Virtual machine | Container |
|---|---|---|
| carries | app, libraries and a whole operating system | app and libraries only |
| shares | only the physical hardware | the host's operating-system kernel |
| starts | like a computer booting | like a program opening |
| walls | stronger | weaker |
| good for | running code you do not trust, or a different operating system | running many small services cheaply |

The weaker walls are the price of the lighter weight. Because every container uses the same kernel, a flaw in that kernel can let one container affect the others, and every container must suit the host's operating system (Linux containers need a Linux kernel). A VM's walls are built by the hypervisor and the hardware, which makes VMs the safer choice for code you do not trust. Many organisations take both: they rent VMs from a cloud provider and run containers inside them, getting the strong walls of the VM between customers and the speed and convenience of containers within each one.

> [!DEEPER] Going deeper
> On Linux, a container is an ordinary process that the kernel has wrapped in two features. Namespaces give the process its own view of the system: its own list of processes, its own file tree, its own network addresses and its own host name, so it cannot see the processes or files of other containers. Control groups (cgroups) limit how much CPU time, memory and disk traffic the process may use, so one container cannot starve the rest. A container runtime such as Docker sets up these two features, unpacks the container's files and starts the app. Nothing is simulated, which is why containers are fast and why they all depend on the one kernel.

<Quiz id="q6" />

## The cloud {#cloud}

The weather forecast came from a data centre, a building full of ordinary computers that a company rents out.

> [!DEFINITION] Cloud computing
> Cloud computing means using someone else's computers, storage, databases and networks over the Internet. A cloud provider owns the machines, and you are billed only for what you consume, by the hour, the gigabyte or the request, much like electricity from the grid.

The cloud providers, companies such as Amazon, Google and Microsoft, run enormous buildings called data centres, each filled with many thousands of servers in long rows of racks. They rent those machines out, usually as virtual machines, containers and ready-made services such as databases, to anyone with a credit card.

Follow a photo you save "to the cloud". Your phone splits the photo into [packets](/how-networks-connect-computers) and sends them across the Internet, encrypted with [HTTPS](/encryption-https-and-passwords) so that nobody along the way can read them. They arrive at a data centre that might be in Virginia, in Ireland or in Singapore. There a server program, probably running in a VM or a container, writes the photo onto a hard drive or an [SSD](/ssds-file-systems-and-the-data-journey). Your photo is now a pattern of bits on a disk in a building you will never visit. Who may look at it, whether pressing delete really erases every copy, and which country's laws apply all depend on the provider's terms and on where that building stands. These are the same questions of ownership that came up with databases.

Before the cloud, a company that wanted to offer an online service had to buy its own servers, set up a room for them with power and cooling, connect them to the Internet and keep them running. Choosing how many to buy was a gamble. If a million unexpected visitors turned up after a news story, there were too few servers and the site collapsed. With the cloud, the company rents more servers when demand rises and hands them back when it falls.

> [!DEFINITION] Elasticity
> Elasticity is the ability to add or remove computing resources automatically as demand changes. New servers can be running within minutes, and servers that are switched off stop costing money.

Think of a party. If you hold one big party a year, you rent 200 chairs for the day rather than buy them and store them for the other 364 days. The cloud does the same with servers, hour by hour. Without it, a company has to own enough servers for its busiest moment, perhaps one evening hour, and leave most of them idle for the rest of the day.

![A chart of one day from midnight to midnight. A red curve shows demand: low overnight, rising through the morning and afternoon, peaking in the evening and falling late at night. A blue shaded staircase shows the servers rented: 2 from midnight to 6 am, 4 until 3 pm, 8 until 10 pm and 4 until midnight. The staircase always stays above the demand curve, and the shaded area under it is what the bill counts.](figures/elasticity.svg)

*Figure 5. One day of a photo app on rented servers. The staircase steps up just before demand needs it and steps down as demand falls.*

Figure 5 follows a photo-sharing app through one day. Overnight 2 servers are enough. Before the morning rush the app adds servers to reach 4, before the evening peak it doubles to 8, and at 10 pm it drops back to 4. The provider bills by the server-hour, one server running for one hour, so the bill is the shaded area:

$$
\begin{aligned}
&2 \times 6 + 4 \times 9 + 8 \times 7 + 4 \times 2 \\
&= 12 + 36 + 56 + 8 = 112 \text{ server-hours.}
\end{aligned}
$$

A company that owned its servers would need 8 of them all day to survive the evening peak, which is $8 \times 24 = 192$ server-hours of machines. Renting saves 80 server-hours: the 112 rented server-hours are about 58% of the 192 owned ones. The sharper the peak, the bigger the saving.

Two cautions come with the convenience. First, the cloud is just someone else's computer. Underneath the rental agreement there are CPUs made of transistors, memory made of bits and operating systems scheduling programs: the whole stack of Figure 1, built at enormous scale and rented over a network. Second, a great many services rent from only a few providers. When one provider's data centres in a region fail, which happens from time to time, streaming services, banks, smart doorbells and office tools can all stop working together, sometimes for hours. Their users can only wait, because the problem sits in a building that none of those companies owns.

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: a ticket sale {#exercise}

A concert ticket website normally runs on 3 rented servers. On the day tickets go on sale, it needs 15 servers from 9 am to noon and 3 for the rest of the day. How many server-hours does it rent that day, and how many would it need if it owned enough servers for the peak all day?

> [!SOLUTION] Show solution
> 1. **The quiet hours.** Midnight to 9 am is 9 hours and noon to midnight is 12 hours, so the site runs 3 servers for $9 + 12 = 21$ hours: $3 \times 21 = 63$ server-hours.
> 2. **The sale.** From 9 am to noon is 3 hours at 15 servers: $15 \times 3 = 45$ server-hours.
> 3. **Renting.** The day costs $63 + 45 = 108$ server-hours.
> 4. **Owning the peak.** Owning 15 servers all day means $15 \times 24 = 360$ server-hours of machines, most of them idle. Renting uses about 30% of that.

## Going further {#going-further}

The next chapter, [DevOps, Microservices and How a Modern App Is Built](/how-a-modern-app-is-built), uses these pieces to follow a change from a programmer's laptop to millions of phones, and traces one message through every layer of the stack. For more depth, the operating systems series explains how an operating system virtualises the machine in [Protection and Virtualising Everything](/protection-virtual-everything).
