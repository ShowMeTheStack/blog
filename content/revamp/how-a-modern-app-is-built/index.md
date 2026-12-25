---
title: "DevOps, Microservices and How a Modern App Is Built"
slug: "how-a-modern-app-is-built"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a fix to an app's code reaches every user within minutes, why a bank has both a website and an app, how a big app is split into small services, who writes the software underneath, and every layer a chat message crosses on its way to a friend."
tags: [how-computers-work, devops, ci-cd, microservices, open-source, load-balancer, beginners]
series: "how-computers-work"
series_order: 34
teaches: [hcw-deployment, hcw-devops, hcw-ci-cd, hcw-repository, hcw-native-web-and-hybrid-apps, hcw-monolith-and-microservices, hcw-open-source, hcw-load-balancer, hcw-end-to-end-request]
mentions: [linux, android, chromium, firefox, sqlite, postgresql, rolling-update, health-check, round-robin, container, rest-api]
prerequisites: [apis-virtual-machines-and-the-cloud]
merged_from: []
---

Apps change all the time. A spelling mistake on a button disappears overnight, a new feature shows up on a Tuesday afternoon, and a chat message you send reaches a friend in another city before you have put the phone down. The previous chapter, [APIs, Virtual Machines, Containers and the Cloud](/apis-virtual-machines-and-the-cloud), described the building blocks behind this: programs that talk through APIs, containers that package a program with everything it needs, and rented computers in a cloud data centre. This chapter shows how teams use those blocks. It traces a change from the programmer's laptop to the servers, compares the kinds of apps on your phone, splits a large app into small cooperating programs, looks at who writes the software everyone depends on, and finally follows one message through every layer of the series.

## Shipping software by hand {#shipping-by-hand}

A program that works on its author's laptop is of no use to anyone else until it runs on the servers that users actually reach. Getting it there has a name.

> [!DEFINITION] Deployment
> Deployment is the work of moving a new version of a program from the developer's own computer onto the servers in the cloud where users reach it, and switching those servers over to the new version.

For a long time deployment was done by hand. A developer would finish a piece of work, often at the end of a week, and hand it to a separate operations team whose job was to keep the servers running. That team copied files, restarted programs and checked that nothing had gone wrong, frequently late on a Friday evening when fewer people were using the service. Everyone involved waited nervously to see whether the new version would hold up. If it failed, the fault had to be traced back to the developers, who might already have gone home. Even a tiny fix could take hours or days to reach users, and because each release was risky, teams released rarely, which made every release bigger and riskier still.

The code itself lives in one shared place.

> [!DEFINITION] Repository
> A repository is a shared store for a team's code that keeps every version ever saved. Each change is recorded with who made it and when, so the team can see what changed and return to any version saved before it if something goes wrong.

When a developer finishes a change, they send ("push") it to the repository. In the hand-operated world, that was where automation stopped.

## DevOps and the automated release line {#devops}

The modern answer is to let programs do the repetitive steps that people used to do by hand, every time, in the same order.

> [!DEFINITION] DevOps
> DevOps (from "development" and "operations") is a set of working practices that automate the building, testing and deployment of software, so that new versions reach users faster, more often and with fewer failures. The people who write the code and the people who run it work as one team.

The heart of DevOps is a chain of automatic steps that starts the moment a change is pushed to the repository. It has five stations.

1. **Write the code.** A developer makes a change and pushes it. This is the only step a person does.
2. **Compile.** A build server, a computer that does nothing but build and test the team's code, turns the source code into machine code, as described in [From Source Code to Machine Code](/from-source-code-to-machine-code). If the code contains a syntax error, compiling fails and the developer is told straight away.
3. **Test.** The build server runs the team's automated tests: hundreds or thousands of small programs, each of which checks one behaviour ("a new user can sign up", "the total on the receipt adds up") and reports pass or fail.
4. **Package.** Only if every test passes is the program packed into a container image, the finished container package ready to be started on any server, together with the libraries and settings it needs.
5. **Deploy.** The new container replaces the old one on the cloud servers. This can take a few minutes.

![Five stations stacked from top to bottom: write code, compile, test, package and deploy. A downward arrow joins each station to the next. From compile, test and package a side arrow leads to a box saying the line stops and the developer is told. A bracket marks every station after the first as automatic.](figures/release-line.svg)

*Figure 1. The automated release line. A person does only the first step; every later station runs by itself, and a failure at compile, test or package stops the change before it reaches a server.*

A factory assembly line is a good picture of this. A product moves from station to station, and some stations are inspection points. If an inspector finds a fault, the product is pulled off the line and sent back, and no customer ever receives it. In the release line the inspections are the compiler and the tests. A broken change never reaches the deploy station, the developer hears about the problem within minutes, while the change is still fresh in their mind, and users never see it.

> [!DEFINITION] CI/CD
> CI/CD stands for Continuous Integration and Continuous Deployment. Every change that is pushed is automatically built, tested and, if all is well, deployed. "Continuous" means that this happens for each change as it arrives, rather than once a month for a large bundle of changes.

With CI/CD, releasing becomes routine instead of rare and risky. Bugs are caught early, when a change is small and easy to understand, and a fix can go out the same afternoon. Some large companies deploy new versions hundreds of times a day.

DevOps ties together layers from earlier chapters: code written in a [programming language](/programming-languages-the-basics), a compiler, an [operating system](/what-an-operating-system-does) on every server, containers and the cloud, the [databases](/databases-tables-queries-and-indexes) the program stores its data in, and the APIs it talks through. What it adds is automation that runs the same checks in the same order every time.

## A typo fixed in nine minutes {#typo-fix}

Suppose a messaging app shows a button labelled "Recieve" where it should say "Receive". The fix is a change to one line of code. The table follows it through the release line.

| Time | What happens |
|---|---|
| 2:04 pm | The developer fixes the spelling and pushes the change to the repository. |
| 2:05 pm | The build server has compiled the new code; there are no syntax errors. |
| 2:09 pm | The build server has run the 312 automated tests, and every one of them passes. |
| 2:11 pm | The program has been packed into a new container image. |
| 2:13 pm | Every one of the 40 servers is now running the new container. |

Each station takes a few minutes: compiling takes 1 minute, the tests take 4, packaging takes 2 and deploying takes 2. From the push at 2:04 to the moment every user sees "Receive" at 2:13 is $1 + 4 + 2 + 2 = 9$ minutes.

Most of the 312 tests have nothing to do with the button. They check the login screen, the message list, the settings page and every other feature that already worked. They run anyway, because a change in one place can break something somewhere else by accident, and the tests are how the team finds out before users do. A test suite guards the old features as much as the new one.

Now suppose the developer's change had broken something, so that one test failed. The release line stops at the end of the test station, at 2:09 pm, 5 minutes after the push. The developer gets a message naming the failed test, nothing is packaged, and 0 of the 40 servers change. Users keep running the old version, misspelt button and all, until a corrected change passes every test.

> [!DEEPER] Going deeper
> Replacing the container on all 40 servers at the same moment would leave nobody to answer users for a short while. Real release lines therefore do a **rolling update**: they replace the containers in small batches while the other servers keep working. With batches of 10 servers and 30 seconds per batch, the update takes 4 batches, or 120 seconds in all, which is the 2 minutes of the deploy station. At every moment at least 30 servers are serving users. If the new version misbehaves on the first batch, the release line can stop and put the old container back before most users have seen the problem.

<Quiz id="q1" />

<Quiz id="q2" />

## Native apps, web apps and hybrid apps {#native-and-web}

Most banks offer both a website and a phone app that do nearly the same things. The website never asks you to update it, while the app regularly asks you to download a new version. The reason is that the two are different kinds of program.

> [!DEFINITION] Native app
> A native app is installed on the device and written specifically for one phone system, iOS or Android. It is compiled to machine code that runs directly on the phone's processor, so it is fast and can use all of the phone's hardware: the camera, GPS, motion sensors and so on. A new version has to be downloaded and installed.

> [!DEFINITION] Web app
> A web app runs inside a web browser and is built from HTML, CSS and JavaScript, the languages of [How the Web Works](/how-the-web-works). Nothing is installed: each time you visit, the browser fetches the app's code from a server and runs it. You always get the newest version, but the browser gives the app only limited access to the phone's hardware.

> [!DEFINITION] Hybrid app
> A hybrid app comes from an app store and sits on the phone the way a native app does, yet most of its screens are web code running inside a built-in browser view. One codebase serves both iOS and Android.

- **Native**: from an app store; written for one phone system; fastest; full hardware access; updates are downloaded.
- **Web**: opened from a web address; runs in any browser; speed varies; limited hardware access; updates arrive on the next visit.
- **Hybrid**: from an app store; one codebase for iOS and Android; speed in between; access to most of the hardware; updates are downloaded.

The update difference follows directly from where the code lives. A web app's code sits on the company's server, so when the developers change the server, every visitor gets the new version on their next visit. A native app is a compiled program stored on your phone, so a new version is a new program that has to be downloaded. So the website of a bank counts as a web app, while its phone app is either native or hybrid, and that is why the app asks for updates.

The line between the kinds is blurry. Many apps that look native are thin wrappers around a web view, and some programming tools let a team write an app once and produce both an iOS and an Android version from it. From the outside you often cannot tell which kind you are using.

All three kinds have one thing in common: each is a client. The code on your phone, whether native, web or hybrid, draws the screen and sends requests through APIs over the Internet to servers, which do the real work and send back the answers.

<Quiz id="q3" />

## From one big program to many small services {#microservices}

Early web applications were usually built as one large program that did everything: it drew the pages, applied the business rules (who may book what, how much it costs) and read and wrote the database.

> [!DEFINITION] Monolith
> A monolith is an application built as one single program that contains the user interface, the business rules and the database access together.

A monolith is simple to start with, but it becomes hard to manage as it grows. Large applications reach millions of lines of code. A small change to one feature can break an unrelated feature, because both live in the same program and share its data. And any update, even the typo fix of the last section, means rebuilding and redeploying the entire application.

A restaurant kitchen shows both the problem and the cure. Picture a kitchen with a single cook who makes every dish. When orders pile up, that cook is the bottleneck, and if the cook falls ill, the kitchen closes. A busy restaurant instead organises its kitchen into stations: a grill station, a salad station, a dessert station. Every station keeps its own equipment and makes one kind of dish. If desserts are in demand, a second dessert cook can join without disturbing the grill, and if the salad cook goes home early, the grill keeps working. The lone cook is the monolith; the stations are microservices.

> [!DEFINITION] Microservices
> Microservices is a way of building an application from many small, independent programs called services. Each service does one job, usually runs in its own container, and talks to the other services only through their APIs.

Because each service is a separate program, it can be written, tested, deployed and scaled on its own, each through its own release line. The team that looks after payments can release a new version without touching the code that draws maps. If one service crashes, the others keep running.

## A ride-sharing app as six services {#ride-sharing}

A ride-sharing app makes a good example. Behind the single icon on your phone are six services, each a separate program in its own container.

| Service | Its one job |
|---|---|
| User | accounts and profiles of riders and drivers |
| Ride | matching a rider with a nearby driver |
| Payment | charging the rider's card |
| Rating | stars and reviews after a trip |
| Notification | push alerts to phones ("your driver is arriving") |
| Map | routes and arrival times |

![The Ride service in the centre with four arrows going out to User, Payment, Map and Notification around it. Payment has a further arrow to Notification, and Rating has an arrow to User. Six boxes and six arrows in total.](figures/ride-services.svg)

*Figure 2. The six services of a ride-sharing app. An arrow from one box to another means the first service calls the second through its API.*

When you ask for a ride, the Ride service asks User who you are, asks Map for a route and an arrival time, asks Payment to charge your card at the end of the trip, and asks Notification to alert you and the driver. Payment also calls Notification to send you a receipt, and Rating calls User to attach your review to the driver's profile. That makes 6 calls between the 6 services, and every call goes through an API, usually a REST API of the kind described in the previous chapter.

Now suppose the Notification service crashes. Exactly 2 of the 6 calls fail: the one from Ride and the one from Payment. Ride still matches you with a driver and Payment still charges your card; you just do not get the push alert, and the app can show the driver's position on the screen instead. User, Map and Rating are not affected at all. In a monolith the same crash would be a crash of the whole program, and nobody could book a ride until it restarted.

Scaling works the same way. Suppose, to keep the arithmetic friendly, that one running copy of any of the services needs 1 GB of memory, so one copy of the equivalent monolith, which holds all six parts, needs 6 GB. On New Year's Eve, ride requests triple. Suppose the matching work in the Ride service is the only part that then needs more copies, and the other five services have spare capacity and keep one copy each.

| | Normal day | Rides triple |
|---|---|---|
| Monolith | 1 copy, 6 GB | 3 copies of everything, 18 GB |
| Microservices | 1 copy of each, 6 GB | 3 of Ride, 1 of each other, 8 GB |

The monolith has to be copied whole, because the matching code cannot be separated from the rest. With services, only the busy one is copied, and the same extra capacity costs 8 GB instead of 18 GB.

Microservices change how people work as well as how programs run. Each service can belong to a different team. The teams agree on the APIs between their services, such as which requests the Payment service accepts and what it answers, and then each team works on its own side of that agreement without needing to know how the others' code works inside. This is the idea of abstraction from the previous chapter, a simple interface that hides the details behind it, applied to people instead of circuits.

Each service, small as it is, uses the whole stack of this series: it is written in a programming language, compiled, packed into a container, shipped by its own CI/CD release line to cloud servers, stores its data in a database and talks through APIs.

<Quiz id="q4" />

<Quiz id="q5" />

## Open source: software anyone can read {#open-source}

So far this chapter has described what teams build. A large part of the software they build on was written by people outside any one company.

> [!DEFINITION] Open source
> Software is open source when its source code is published for anyone to see. Anyone may read it, change it and share it, under the conditions of the licence that comes with it. Much open-source software is written by communities of volunteers and companies around the world.

Open-source software still comes with rules set by its licence: some licences let you use the code in anything, while others require that if you share a changed version, you share your changes as source code too.

Open-source software sits at every layer of the stack.

| Layer | Open-source example |
|---|---|
| Operating system | Linux, the kernel (the core of an operating system, the part that controls the hardware) behind most of the world's servers and every Android phone |
| Phone system | Android, whose core is open source and built on the Linux kernel |
| Browser | Firefox, and Chromium, the engine inside Chrome, Edge and several other browsers |
| Database | PostgreSQL, and SQLite, which ships inside nearly every smartphone |
| Programming languages | the compilers and interpreters for Python, JavaScript, Rust and Go |

The Linux kernel has an unusual origin. In 1991 Linus Torvalds, a computer science student at the University of Helsinki in Finland, began writing a small operating system kernel as a hobby and posted it on the Internet for others to try. Thousands of developers in dozens of countries now work on it, and it runs on machines as different as smart televisions, most of the world's servers and the small helicopter that flew on Mars.

Three reasons explain why so much important software is built this way. When many people can read the code, bugs are found and fixed faster, because more eyes look at every line. When a user needs a feature, they can add it themselves instead of waiting for a vendor. And because no single company controls the code, nobody can withdraw it or change the terms overnight. A typical app today uses open-source software at every layer: the server's operating system, the language and its libraries, the database, and the build and deployment tools of its release line.

<Quiz id="q6" />

## Sending a message, step by step {#sending-a-message}

Every layer of this series now has a name. One ordinary action, sending a chat message to a friend, uses nearly all of them in under a second.

1. **The tap.** You press "Send". The touchscreen senses your finger and turns the touch into an electrical signal, and the [operating system](/what-an-operating-system-does) turns that signal into an event that it delivers to the messaging app.
2. **The request.** The app packs your text into an API request that says, in effect, "store this message from User A to User B".
3. **The trip.** The request is encrypted with [HTTPS](/encryption-https-and-passwords), split into [packets](/how-networks-connect-computers) and passed from router to router across the Internet to the company's servers.
4. **The arrival.** The server that receives it may be a physical machine, a virtual machine or a container in a cloud data centre. Its operating system collects the packets, puts them back together in order and hands the complete request to the messaging service.
5. **The checks.** The messaging service, a program written in a programming language and compiled to machine code, checks that the request is well formed and that User A is allowed to message User B.
6. **The storage.** The service sends an insert query to the [database](/databases-tables-queries-and-indexes), which writes the message to storage through the operating system's [file system](/ssds-file-systems-and-the-data-journey).
7. **The alert.** The server makes another API call across the Internet to send a notification to your friend's phone.
8. **The delivery.** Your friend's phone receives the notification, asks the server for the message, decrypts it and shows it on the screen.

![Three lanes side by side labelled your phone, the cloud and your friend's phone. Numbered steps run down the lanes: 1 tap and 2 request on your phone, an arrow labelled 3 HTTPS packets to the cloud, 4 arrival, 5 checks and 6 storage in the cloud, an arrow labelled 7 notify to the friend's phone, and 8 delivery there. Each step names the layer of the computer it uses.](figures/message-lanes.svg)

*Figure 3. The eight steps of sending a message, laid out in three lanes. Each step names the layer it relies on, from the touchscreen hardware to the database.*

Two details are easy to miss. First, because the request is encrypted, the routers that pass it along cannot read your message; they see only where the packets are going. Second, nothing in the list is special to messaging. Ordering food, booking a ride or checking the weather follows the same pattern: a client builds an API request, the Internet carries it, a service checks and stores or looks up data, and an answer comes back the same way.

<Quiz id="q7" />

## Many servers behind a load balancer {#load-balancer}

The steps above talk about "the server", but a popular app cannot run on one machine. Suppose, for round numbers, that one server can keep up with 5,000 people using the app at the same moment. If 2,000,000 people are online at once, the app needs $2{,}000{,}000 \div 5{,}000 = 400$ servers. Something has to decide which of those servers handles each request.

> [!DEFINITION] Load balancer
> A load balancer, which may be a dedicated device or an ordinary program, takes in the requests that arrive for a service and spreads them across several servers, so that no single server is overloaded. It checks the servers regularly and stops sending requests to any server that has failed.

A load balancer works like a police officer at a busy junction, waving each car into whichever lane is free and closing a lane that is blocked. The phone sends its request to the app's one public address; the load balancer receives it and chooses the server.

The simplest rule is **round robin**: hand the requests out in turn, like dealing cards round a table. Every few seconds the load balancer also sends each server a tiny **health check** request, and a server that fails to answer is skipped until it recovers.

![Twelve numbered requests on the left flow into a load balancer, which deals them to three servers A, B and C. Requests 1 to 6 go A, B, C, A, B, C. Server B then fails its health check and is marked with a cross, and requests 7 to 12 go A, C, A, C, A, C. Totals: A 5, B 2, C 5.](figures/round-robin.svg)

*Figure 4. Round robin with a failed server. After server B stops answering its health check, the load balancer deals the remaining requests to A and C only.*

In Figure 4 three servers share the work. Requests 1 to 6 go to A, B, C, A, B, C, two each. Then server B fails its health check. Requests 7 to 12 go to A and C in turn, so at the end A has handled 5 requests, B has handled 2 and C has handled 5. Nobody using the app noticed that B had failed; at worst a request that was in progress on B at the moment it failed had to be sent again.

Real load balancers often use smarter rules, such as sending each request to the server with the fewest requests in progress, but the job is the same: spread the work and route around failures. The rolling update from the typo example relies on this too. While a batch of servers is being switched to the new container, the load balancer sends requests only to the others.

With the load balancer in place, the whole path of a request can be laid out, with the chapter where each part was explained.

1. You and your phone's hardware: touchscreen, processor, memory ([the first chapters](/electricity-and-the-transistor) of the series, up to the CPU).
2. The phone's operating system: turns the touch into an event for the app ([What an Operating System Does](/what-an-operating-system-does)).
3. The app: a program in a programming language, compiled, that builds the API request ([Programming Languages](/programming-languages-the-basics), [Compilers](/from-source-code-to-machine-code)).
4. The Internet, with HTTPS: carries the encrypted packets ([How Networks Connect Computers](/how-networks-connect-computers), [Encryption and HTTPS](/encryption-https-and-passwords)).
5. The load balancer: picks a healthy server (this chapter).
6. The servers: run the service code on an operating system, in containers in the cloud ([APIs, Virtual Machines, Containers and the Cloud](/apis-virtual-machines-and-the-cloud)).
7. The database: stores the message ([Databases](/databases-tables-queries-and-indexes)).

The answer travels back along the same path in the other direction. No single layer could send a message on its own. The message is sent because each layer offers a simple service to the layer above it and trusts the layer below.

<Quiz id="q8" />

## A deploy while users are online {#exercise}

A messaging app runs on 40 servers behind a load balancer. Its release line replaces the containers 8 servers at a time, and each batch takes 30 seconds. While a batch is being replaced, the load balancer sends requests only to the other servers. During the update, 4,000 requests arrive every second, spread evenly over the servers that are serving. How long does the deploy take, how many servers serve users throughout, and how many requests per second does each of them handle?

> [!SOLUTION] Show solution
> 1. **Count the batches.** 40 servers in batches of 8 is $40 \div 8 = 5$ batches.
> 2. **Time the deploy.** Each batch takes 30 seconds, so the deploy takes $5 \times 30 = 150$ seconds, which is two and a half minutes.
> 3. **Count the servers serving.** At any moment one batch is being replaced, so $40 - 8 = 32$ servers are answering requests.
> 4. **Share out the requests.** The load balancer spreads 4,000 requests a second over those 32 servers: $4{,}000 \div 32 = 125$ requests per second each.
>
> Compared with batches of 10 (four batches, 30 servers serving), smaller batches make the update take longer but leave more servers to share the work, so each one is less busy.

## Going further {#going-further}

The next chapter, [Probability: Chance, Counting and Conditional Probability](/probability-for-everyone), turns from building software to reasoning about chance, the mathematics that machine learning rests on later in the series. The way HTTPS protects a request on its way to the load balancer is the subject of [The TLS 1.3 Handshake](/tls-1-3-handshake) in the cryptography series.
