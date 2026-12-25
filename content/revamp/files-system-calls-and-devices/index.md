---
title: "Files, System Calls, Drivers and Many Cores"
slug: "files-system-calls-and-devices"
date: "2026-12-24"
updated: "2026-12-24"
description: "How apps reach their files through the operating system, why every program has to ask the kernel through system calls, how drivers, polling, interrupts and DMA let the computer talk to its devices, and what changes when a chip has several cores."
tags: [how-computers-work, file-system, system-calls, kernel-mode, device-drivers, interrupts, dma, multicore, threads, smt]
series: "how-computers-work"
series_order: 20
teaches: [hcw-files-and-folders, hcw-paths, hcw-file-handle, hcw-system-call, hcw-user-and-kernel-mode, hcw-kernel, hcw-device-driver, hcw-polling, hcw-interrupts, hcw-timer-interrupt, hcw-dma, hcw-multicore, hcw-threads, hcw-race-condition, hcw-smt]
mentions: [inode, file-extension, status-register, interrupt-handler, big-little, hyper-threading, memory-mapped-io]
prerequisites: [what-an-operating-system-does, ssds-file-systems-and-the-data-journey, risc-cisc-stacks-and-io]
merged_from: []
---

The [previous chapter](/what-an-operating-system-does) showed the operating system sharing one CPU and one memory among many programs. It starts the machine, turns programs into processes, gives each process turns on the CPU and gives each one a private view of memory. Programs also need things that live outside the CPU and RAM. A photo app needs the photo stored on the SSD, a music app needs the speaker, and a chat app needs the network.

This chapter follows those requests: files, the way apps name their data; system calls, the way a program asks the operating system for anything; the drivers that speak each device's language; the three ways a CPU and a device keep in touch; and chips with several cores, which really do run several programs at the same moment.

## Files and folders, seen from an app {#file-system}

The chapter on [SSDs and file systems](/ssds-file-systems-and-the-data-journey) looked at a file system from below. Storage is divided into numbered blocks, and the file system keeps records that say which blocks belong to which file. Apps never see block numbers. They see names, such as beach.jpg, inside folders, such as Vacation. This section looks at the file system from above, as the service the operating system offers to apps.

> [!DEFINITION] File
> A file is a sequence of bytes with a name, stored on a device that keeps its contents when the power is off, such as an SSD. Along with the bytes, the file system records the file's name, its size and where on the device its bytes are stored.

> [!DEFINITION] Folder (directory)
> A folder (the technical word is directory) groups files and further folders together. Since a folder can contain folders, the whole collection branches out like a family tree.

> [!DEFINITION] Root directory and path
> The root directory is the folder at the very top of the tree. It is not inside any other folder, and it is written as a single slash, /. A path names one place in the tree by listing the folders from the root down to the item, with a slash between each name and the next.

The path /Photos/Vacation/beach.jpg is a set of directions read from left to right: start at the root, go into Photos, go into Vacation, and there find beach.jpg. It has four parts, the root and three names. Figure 1 shows a small tree with this path drawn in blue.

![A folder tree: the root holds Photos, Music and Documents; Photos holds Vacation and selfie.jpg; Vacation holds beach.jpg and sunset.jpg. The path to beach.jpg is highlighted, and each item shows its record number.](figures/fs-tree.svg)
*Figure 1. A small folder tree. The blue line is the path /Photos/Vacation/beach.jpg; the record numbers on the right are used in the walk below.*

### A file is only bytes {#just-bytes}

The .jpg at the end of a name is called the **extension**. It is a hint, for people and for apps, about what the bytes inside probably are, and the storage device takes no notice of it. Renaming beach.jpg to beach.txt changes one name in the Vacation folder and leaves every byte of the photo as it was. A text editor that opens the renamed file shows a screen of nonsense characters, because the bytes still describe a photo.

Careful apps therefore look at the bytes themselves. Every JPEG photo begins with the two bytes 255 and 216 (FF and D8 in the [hexadecimal](/bytes-hex-text-and-images) shorthand), whatever the file happens to be called. A photo viewer that checks those two bytes can open a JPEG even when its extension is wrong, and can refuse a file that only pretends to be one.

### Opening a file, one folder at a time {#opening}

No app touches the storage device itself. When the photo app wants beach.jpg it hands the whole path to the operating system, and the operating system does the walking. In the small file system of Figure 1, each folder is stored as a list of names, and next to each name is the number of that item's record. The record (the earlier chapter called it an inode) holds the item's size and the numbers of its blocks. The root folder's record is number 1, so the walk always has a place to start.

| Step | The OS reads | and finds | which leads to |
|---|---|---|---|
| 1 | the root folder, record 1 | the name Photos | record 5 |
| 2 | the folder Photos, record 5 | the name Vacation | record 12 |
| 3 | the folder Vacation, record 12 | the name beach.jpg | record 20 |
| 4 | record 20 | size 10,000 bytes, blocks 310, 311 and 517 | the data |

A block in this file system holds 4,096 bytes. Two full blocks hold 8,192 bytes, so the last 1,808 bytes of the photo need a third block, which is why record 20 lists three. With the record found, the operating system can copy the data blocks into RAM as the app asks for them. It does not hand the app the block numbers. It hands back a ticket.

> [!DEFINITION] File handle
> A file handle is a small number the operating system gives a program when it opens a file. The program shows the handle with each later request to read or write, like a cloakroom ticket, and the operating system uses it to find its notes about that open file: which file it is and how far the program has read.

So the app deals only in names and handles, and the operating system alone deals in blocks. That division has a second benefit. Because every open, read and write passes through the operating system, it can check each request against the file's permissions. A messaging app that tries to open the banking app's files is refused, because the operating system knows which app is asking and what that app may touch. The [next chapter](/protection-deadlock-and-a-day-in-the-os) looks at those permissions in detail. A file system is therefore two things at once: a layout of records and blocks on the device, and a service that the operating system runs for every app.

<Quiz id="q1" />

## System calls: how programs ask the operating system {#system-calls}

Opening a file is one of many jobs that an app cannot do alone. Drawing on the screen, playing a sound, sending a message over the network and asking for more memory all involve hardware or memory that the app does not own. The app has to ask the operating system to do the job for it.

The reason is safety. If every program could drive the hardware directly, one buggy or malicious app could overwrite other apps' files, scribble over the operating system's own memory, or take over the whole machine. To prevent that, the CPU itself runs in one of two modes, and it knows at every moment which mode it is in.

> [!DEFINITION] User mode and kernel mode
> In **user mode** the CPU runs ordinary programs. Some instructions are forbidden, and the program cannot reach devices or the memory of other programs; if it tries, the CPU stops it and hands control to the operating system. In **kernel mode** the CPU runs the operating system, with full access to all the hardware and all of memory.

> [!DEFINITION] Kernel
> The kernel is the central, privileged part of the operating system: the code that runs while the CPU is in kernel mode. Everyday phrases such as "the operating system does X" usually refer to the kernel.

> [!DEFINITION] System call
> A system call is a request from a program to the kernel for a service, such as reading a file or sending data over the network.

A program in user mode cannot simply jump into the kernel's code. Every real instruction set has a special instruction for this purpose, often called TRAP or SYSCALL. RISC-V names it ecall, ARM names it svc, and Intel and AMD processors name it syscall. [SimplePC](/instruction-sets-and-machine-code), with its 13 instructions, has no such instruction, because it runs one program with no operating system around it. A system call then goes like this:

1. The program puts its request into registers: which service it wants (read), which file (its handle), where in its own memory the bytes should go, and how many bytes it wants.
2. The program runs the trap instruction. The CPU switches to kernel mode and jumps to the kernel's system-call code, at an address the kernel chose when the machine started. The program cannot pick the address, so it cannot land in the middle of the kernel.
3. The kernel checks the request: is the handle real, does the memory belong to this program, and is the program allowed to do this?
4. The kernel does the work, usually by asking a device driver (next section).
5. The kernel puts the result in a register (the number of bytes read, or an error code), switches the CPU back to user mode and lets the program carry on with the instruction after the trap.

![Three bands for the app, the kernel and the SSD, with numbered arrows: the app traps into the kernel with a read request, the kernel checks it, the driver asks the SSD for a block, the kernel copies the data into the app's memory, and the call returns to the app.](figures/syscall.svg)
*Figure 2. One read system call. The dashed line is the boundary between user mode and kernel mode; the only ways across it are the trap going down and the return coming back.*

### A photo viewer's conversation with the kernel {#conversation}

Suppose the photo viewer reads beach.jpg in pieces of 4,096 bytes. Its whole conversation with the kernel is six system calls.

| Call | The program asks | The kernel answers |
|---|---|---|
| open | open /Photos/Vacation/beach.jpg for reading | handle 3 |
| read | up to 4,096 bytes from handle 3 | 4,096 bytes |
| read | up to 4,096 bytes from handle 3 | 4,096 bytes |
| read | up to 4,096 bytes from handle 3 | 1,808 bytes |
| read | up to 4,096 bytes from handle 3 | 0 bytes |
| close | close handle 3 | done |

The three pieces add up to the whole photo: $4{,}096 + 4{,}096 + 1{,}808 = 10{,}000$ bytes. The answer 0 is how a program learns that it has reached the end of a file, so the viewer makes one more read than there are pieces. The handle 3 is typical of Linux and macOS: a program starts life with handles 0, 1 and 2 already open (one for its input and two for its output, normal messages and error messages), and the operating system gives out the lowest handle that is free.

Each crossing of the boundary costs time, because the CPU has to switch modes and the kernel has to check the request. Programs therefore ask for large pieces. Reading the same photo one byte per call would take 10,001 read calls instead of 4.

> [!REALRUN] On a real machine
> A short program on Linux wrote a 10,000-byte file starting with the bytes 255 and 216, then opened it and read it in pieces of 4,096 bytes, exactly as in the table. The kernel handed back handle 3, and the four reads returned 4,096, 4,096, 1,808 and 0 bytes.

Everyday actions are system calls underneath: opening or saving a file, drawing pixels on the screen, playing a sound, sending or receiving data over the network, asking for more memory (say 1,000 more bytes for a longer message), and checking the time. Every one of them passes the same checkpoint, so the kernel can check permission each time. When a phone asks "Allow this app to use the camera?", the answer is stored by the operating system and checked on every system call that would turn the camera on.

<Quiz id="q2" />

## Device drivers: translators for hardware {#drivers}

The kernel now has to talk to the device. Hardware comes in endless variety: printers from dozens of makers, Wi-Fi chips, cameras, keyboards, screens and SSDs, each built to its own design.

> [!DEFINITION] Device driver
> A device driver is a piece of code, written for one model or family of hardware, that lets the operating system use that hardware. It converts the operating system's general requests into the precise signals the device expects.

The kernel speaks in general terms: "store these bytes", "show this picture", "print this page". Each device speaks its own language, made of particular voltage levels on particular wires, careful timing, and commands and data in its own formats. The driver translates between the two, like an interpreter at a meeting. Two printers from different makers both receive "print this page" from the operating system, and their drivers send each printer a different stream of commands. The app that printed the page, and the kernel underneath it, are the same in both cases. Only the driver differs.

Each component usually needs its own driver: one for the screen, one for the keyboard, one for the Wi-Fi chip, one for the camera, one for the printer. Plugging a new kind of printer into a laptop can mean installing a new driver before it works. Phones rarely ask for this, because their hardware is fixed when they are built. The maker ships the drivers for the screen, camera, GPS receiver and fingerprint sensor inside the operating system, and the owner never sees them. Drivers usually run in kernel mode with full access to the machine, so a faulty driver can bring the whole system down.

<Quiz id="q3" />

## Polling: asking again and again {#polling}

A driver sends a command to a device, and then the device has to do its work. Devices are slow compared with a CPU. Take a friendly CPU that runs one billion instructions every second (real ones manage several times more) and a quick typist who presses 5 keys every second. Between two keys there are 200 milliseconds, and in that time the CPU could run

$$\frac{1{,}000{,}000{,}000}{5} = 200{,}000{,}000 \text{ instructions.}$$

So the question is how the CPU finds out that something has happened at the device. The simplest answer is to keep asking. A device has a small **status register**, a register the CPU can read at a fixed address, just like the magic address 63 where a SimplePC program [writes to the display](/risc-cisc-stacks-and-io). Reading the keyboard's status register tells the CPU whether a key is waiting.

> [!DEFINITION] Polling
> Polling means the CPU reads a device's status register over and over to see whether the device has something for it.

Polling is like waiting for a parcel by looking out of the window every 30 seconds. If the parcel arrives after 2 hours, you have looked 240 times, and 239 of those looks found an empty street.

The CPU's version is worse. If one "is there a key yet?" check takes 10 instructions, the CPU makes 20,000,000 checks between two keypresses, and 19,999,999 of them find nothing. Polling is simple and the CPU notices a key almost at once, but it burns CPU time even when nothing arrives.

<Quiz id="q4" />

## Interrupts: the device rings the doorbell {#interrupts}

A doorbell solves the parcel problem. You get on with your day, and the delivery driver rings when the parcel is there. Computers have the same idea, built into the CPU's hardware.

> [!DEFINITION] Interrupt
> An interrupt tells the CPU that some event needs attention now. A device raises it (or the CPU's own hardware does), and the CPU records where it was, runs a short piece of operating system code for the event, and then resumes exactly where it stopped.

> [!DEFINITION] Interrupt handler
> The interrupt handler, also called an interrupt service routine, is the short piece of operating system code that deals with one kind of event, such as a keypress.

Figure 3 follows one keypress with small numbers. Program A is running the instructions at addresses 20, 21, 22 and onward, with the values 7 and 3 in its registers R0 and R1.

1. While the CPU is running the instruction at address 22, the user presses h, and the keyboard sends a signal on its interrupt wire.
2. The CPU finishes the instruction at 22. It never stops halfway through one.
3. The CPU keeps a note of the program counter, which already holds 23, the next instruction of A, and jumps to the keyboard handler at address 200.
4. The handler saves that PC value and the registers R0 and R1 in memory. It reads the key's code from the keyboard, 104 for h in the [ASCII code](/bytes-hex-text-and-images), and puts it in a buffer in memory where the app will find it.
5. The handler restores R0, R1 and the program counter. A carries on at 23, with 7 and 3 still in its registers, and cannot tell that anything happened.

![Time runs downward. Program A runs addresses 20, 21 and 22; the keyboard's interrupt arrives; the handler at addresses 200 to 203 saves the PC value 23 and the registers, reads the key h with code 104, stores it and returns; A carries on at 23, 24 and 25.](figures/interrupt.svg)
*Figure 3. A keypress interrupts program A after its instruction at address 22. The handler saves the PC value 23 and the registers, stores the key, restores them, and A continues at 23.*

Saving the program counter and the registers is exactly the bookkeeping of a [context switch](/what-an-operating-system-does), done for a very short visit. Keyboards are only one source of interrupts. A mouse that moves, a network card that receives a packet, an SSD that finishes a job and a timer that runs out all raise interrupts too.

### The timer interrupt and the scheduler {#timer}

The previous chapter's scheduler gives each process a short turn on the CPU. While a program is running, though, the CPU is running the program's instructions and the operating system's code is not running at all. So how does the scheduler ever get the CPU back?

The operating system relies on a hardware timer. Before the operating system hands the CPU to a program, it sets the timer to fire after a short time, for example 10 milliseconds. When the time is up, the timer raises an interrupt, the CPU jumps to the operating system's handler, and that handler calls the scheduler. The scheduler picks the next process to run and performs a context switch. With 10-millisecond turns the timer fires 100 times a second, and at one billion instructions a second each turn is 10,000,000 instructions long.

Without interrupts the scheduler could not take the CPU back. A program stuck in an endless loop would keep the CPU forever, and the operating system would never run again. The timer interrupt is what lets the operating system share one CPU fairly.

<Quiz id="q5" />

## Direct memory access: a courier for bulk data {#dma}

Large transfers raise a different problem. Suppose a video player needs the next 1 MB, which is 1,000,000 bytes, of a film from the SSD. If the CPU had to carry every byte itself, it would need at least one load and one store per byte, so at least 2,000,000 instructions, about 2 milliseconds of a one-billion-instruction CPU spent doing nothing but copying. The CPU would be working as a very expensive courier.

> [!DEFINITION] Direct memory access (DMA)
> Direct memory access lets a device move data to or from RAM without the CPU handling each byte. A small piece of hardware, the DMA controller, does the copying, and it raises an interrupt when it has finished.

With DMA the same transfer goes like this (Figure 4):

1. The CPU, running the SSD's driver, writes three settings into the DMA controller: the source is the SSD, the destination is RAM beginning at address 50,000, and the size is 1,000,000 bytes.
2. The CPU goes back to other work, such as running other processes.
3. The DMA controller moves the bytes from the SSD into RAM, filling the addresses from 50,000 to $50{,}000 + 1{,}000{,}000 - 1 = 1{,}049{,}999$.
4. When the last byte has arrived, the controller raises an interrupt that says "done".
5. The interrupt handler tells the operating system, which wakes up the video player that was waiting for the data.

![The CPU sends settings to the DMA controller (from the SSD, to address 50,000, size 1,000,000) and goes back to other programs; the bytes flow from the SSD through the controller into RAM addresses 50,000 to 1,049,999; the controller sends a Done interrupt back to the CPU.](figures/dma.svg)
*Figure 4. A DMA transfer. The CPU's whole part is step 1 and the short handler after step 4.*

The CPU's share of the job has shrunk from millions of instructions to a few settings and one short interrupt handler. DMA is why a phone can download a large update in the background while you play a game without the game slowing down: the network card and the DMA controller do the carrying, and the CPU stays with the game.

### Choosing among the three {#choosing}

A real computer uses all three methods at once, each where it fits best.

| Method | What the CPU does | Best for | Examples |
|---|---|---|---|
| Polling | checks the status again and again | devices whose data comes at a steady, very high rate | some network cards in busy servers |
| Interrupts | nothing until the signal, then runs a short handler | events that come at unpredictable times | keys, mouse moves, a packet arriving, the timer |
| DMA | a few settings, then one interrupt at the end | moving large blocks of data | reading a video from the SSD, a download arriving |

Polling suits the server because a busy server's network card receives packets so often that a check nearly always finds one, and checking is then cheaper than an interrupt per packet.

<Quiz id="q6" />

## Many cores: real parallel work {#many-cores}

With one CPU, the operating system creates an illusion: programs take very short turns, so quickly that they all seem to run at once. A chip with several cores turns the illusion into fact.

> [!DEFINITION] Multi-core processor
> A multi-core processor has two or more independent cores on one chip. Each core is a complete CPU that fetches, decodes and executes its own stream of instructions.

Each core has its own registers, its own ALU, its own [pipeline](/the-cpu-at-work-and-speed-tricks) and its own small, fast L1 and L2 caches. The cores share the larger L3 cache and the RAM, as Figure 5 shows (the levels of cache come from the [memory hierarchy chapter](/the-memory-hierarchy-and-caches)). The scheduler places different processes on different cores, and those processes really do run at the same moment.

![A processor chip holding four cores in a grid, running the browser, music, messages and a game; each core has its own registers, ALU and L1 and L2 caches; below them an L3 cache shared by all four cores, and outside the chip RAM, shared by all four.](figures/cores.svg)
*Figure 5. Four cores on one chip. Each core has its own registers, ALU and small caches; the L3 cache and the RAM are shared.*

The difference shows in a small example. Four jobs each need 2 seconds of CPU time. One core has to run them one after another, or in turns, so the last one finishes after 8 seconds. Four cores can run one job each, and all four are done after 2 seconds.

Core counts appear in every phone and laptop advert. Most phones today have 6 or 8 cores: Apple's A17 Pro has 6 and Qualcomm's Snapdragon 8 Gen 3 has 8. Laptops have 8 to 16 or more: Apple's M1 has 8 and the largest M3 Max has 16. The cores on one chip are usually not all alike.

> [!DEFINITION] big.LITTLE
> big.LITTLE is a design that puts powerful, power-hungry cores and small, efficient cores on the same chip. The operating system runs demanding work on the big cores and light background work on the small ones, which saves battery.

The M1's 8 cores are 4 performance cores and 4 efficiency cores, and the Snapdragon 8 Gen 3's 8 cores come in three sizes: 1 very fast, 5 fast and 2 efficient. An "8-core" advert counts physical cores of every size.

## Threads: several workers inside one process {#threads}

Cores can also work together on one program, if that program is split into threads.

> [!DEFINITION] Thread
> A thread is a single line of execution inside a process. All the threads of a process share its code, its data and its open files, and each thread has its own program counter, its own registers and its own stack.

| Shared by all threads | Owned by each thread |
|---|---|
| the program's code | its program counter |
| the program's data in memory | its registers |
| the open files and their handles | its stack |

A web browser uses threads all the time. One thread lays out and draws the page while another downloads an image, so the page keeps scrolling while the picture arrives. Starting a thread is much cheaper than starting a process, because there is no new memory space to set up and no files to reopen. The new thread simply gets a program counter, registers and a stack inside the process that already exists. The scheduler treats threads much as it treats processes: each gets turns on a core, and two threads of the same process can run on two different cores at the same moment.

### Race conditions {#races}

Sharing memory is the great convenience of threads, because nothing has to be copied from one thread to another. It is also their great danger. Suppose a counter of likes in memory holds 5, and two threads each add one like. To the CPU, "add one" is three steps: read the counter into a register, add 1 to the register, and write the register back. If the two threads' steps interleave badly, this happens:

| Step | Thread 1 | Thread 2 | Counter in memory |
|---|---|---|---|
| 1 | reads 5 | | 5 |
| 2 | | reads 5 | 5 |
| 3 | adds 1, has 6 | | 5 |
| 4 | | adds 1, has 6 | 5 |
| 5 | writes 6 | | 6 |
| 6 | | writes 6 | 6 |

Two likes were added and the counter went up by one. The correct answer is 7, and one update has been lost.

> [!DEFINITION] Race condition
> A race condition is a bug in which the result depends on the exact timing of threads that change the same data. The program is right in some runs and wrong in others.

The six steps can be interleaved in 20 different orders, and only 2 of them give 7: the two orders in which one thread finishes all three of its steps before the other thread starts. Which order actually happens depends on interrupts, the scheduler and what the other cores are doing, so the bug can stay hidden through many test runs and then appear on a user's phone. Programs prevent it by letting only one thread at a time run the three steps, using a lock; the next chapter shows what can go wrong when threads wait for each other's locks.

<Quiz id="q7" />

## Simultaneous multithreading {#smt}

Even a busy core spends part of its time waiting. It may wait for data that missed every cache and has to come from RAM, or for its pipeline to refill after a wrong [branch prediction](/the-cpu-at-work-and-speed-tricks). During those waits, most of the core's machinery stands idle.

> [!DEFINITION] Simultaneous multithreading (SMT)
> Simultaneous multithreading lets one physical core run two (or more) threads at once. The core keeps a separate program counter and set of registers for each thread, while the threads share the ALU, the pipeline and the caches. Intel calls its version Hyper-Threading.

When one thread stalls, the core fills the idle parts with instructions from the other thread. The operating system sees each physical core as two **logical cores** and schedules a thread on each, so four physical cores with SMT appear to the operating system as $4 \times 2 = 8$ cores.

The gain is real but far from double, because the two threads compete for one ALU, one pipeline and one set of caches. A gain of roughly 15 to 30 percent is typical, and Intel reported up to 30 percent on server programs for its first Hyper-Threading chips. Say each core finishes 100 units of work per second. Four cores without SMT finish 400 units. With a 20 percent gain from SMT they finish 480, and across the typical range somewhere from 460 to 520. Eight separate cores would finish 800.

Real chips mix the ideas of this chapter. Intel's Core i7-1360P laptop chip has 4 performance cores with Hyper-Threading and 8 efficiency cores without it, so its operating system sees $4 \times 2 + 8 = 16$ logical cores.

<Quiz id="q8" />

## Going further {#going-further}

The [next chapter](/protection-deadlock-and-a-day-in-the-os) looks at how permissions are checked and what goes wrong when threads wait for each other's locks, and then follows an operating system through one ordinary day. For the full machinery behind this chapter, the operating systems series covers [system calls](/system-calls), [interrupts and DMA](/io-hardware-interrupts-and-dma), [threads](/threads) and how a [file system stores its files](/file-system-implementation-and-allocation).
