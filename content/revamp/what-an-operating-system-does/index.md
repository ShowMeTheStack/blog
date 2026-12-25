---
title: "What an Operating System Does: Booting, Processes and Virtual Memory"
slug: "what-an-operating-system-does"
date: "2026-12-24"
updated: "2026-12-24"
description: "How one processor appears to run many apps at once: how the operating system starts when you press the power button, how it turns programs into processes and gives each a turn, and how virtual memory gives every process its own private memory."
tags: [how-computers-work, operating-system, booting, firmware, processes, scheduling, round-robin, context-switch, virtual-memory, paging, tlb, page-fault, beginners]
series: "how-computers-work"
series_order: 19
teaches: [hcw-what-an-os-does, hcw-booting, hcw-firmware-and-bootloader, hcw-process, hcw-process-states-and-pcb, hcw-time-sharing, hcw-round-robin, hcw-context-switch, hcw-virtual-memory, hcw-pages-and-page-tables, hcw-address-translation, hcw-tlb, hcw-page-fault-and-thrashing]
mentions: [bios, uefi, pid, mmu, swapping, priorities, timer-interrupt, deadlock]
prerequisites: [risc-cisc-stacks-and-io, inside-the-cpu-simplepc, registers-addresses-and-ram, the-memory-hierarchy-and-caches]
merged_from: []
---

Your phone plays music while you type a message. At the same moment the clock on the screen ticks over, the map keeps track of where you are, and the phone stays ready to ring. The earlier chapters of this series built a processor that has one program counter and one set of registers and carries out one instruction at a time. How can a machine like that keep so many things going?

It cannot, at least not truly at the same instant. A piece of software, the operating system, makes it look that way. This chapter follows the operating system from the moment you press the power button. It shows how a stored program becomes a running process, how the processes take turns on the processor, what the system saves and restores at every turn, and how each process is given a private memory of its own.

## One processor, many programs {#one-cpu}

A processor core fetches an instruction, decodes it, executes it and moves on to the next one, as the [SimplePC chapters](/inside-the-cpu-simplepc) showed. A core has one program counter, one set of registers and one ALU, so it follows one stream of instructions. Every SimplePC program we ran had the whole machine to itself, and it had to handle every detail of the hardware on its own.

A phone runs dozens of programs, and none of them was written with the others in mind. Something has to decide which program uses the processor now, where in memory each program lives, and which program may use the screen, the storage or the network. That something is a program too.

> [!DEFINITION] Operating system
> The operating system (OS) is the program in charge of the computer's hardware, which it shares out among all the other programs on their behalf. It chooses who uses the processor and when, hands each program its own part of memory, and controls how programs reach files and devices. It starts running when the machine is switched on and keeps running until it is switched off.

An airport with a single runway makes a useful picture. Many planes want to land and take off, but only one can use the runway at a time. The air-traffic controller decides the order, sends each plane to a free parking stand at the terminal and keeps planes far enough apart that they cannot collide. The operating system does the same three jobs for programs: it **schedules** them on the processor, **allocates** memory and devices to them, and **protects** them from one another. It stands between the apps and the hardware, and every phone, tablet, laptop and server runs one: Android or iOS on a phone, Windows, macOS or Linux on a laptop.

Modern phones have several cores, so a few programs really do run at the same moment. There are still far more programs than cores, and each core still follows one stream of instructions, so the sharing described in this chapter happens on every core. The impression that everything runs at once is created by software.

<Quiz id="q1" />

## Booting: how the operating system starts {#booting}

When you press the power button, electricity reaches the processor and it needs a first instruction to fetch. That instruction cannot come from RAM. As the chapter on [registers and RAM](/registers-addresses-and-ram) explained, RAM is volatile: it loses its contents the moment the power is cut, so at power-on it holds nothing useful. The first instructions must come from memory that keeps its contents without power.

> [!DEFINITION] Firmware and bootloader
> **Firmware** is a small program stored in a non-volatile memory chip that is soldered onto the main board. It is the first software that runs when the machine is switched on. PC firmware has long gone by the name BIOS (Basic Input/Output System); newer PCs use its modern replacement, UEFI. A **bootloader** is a program that locates the operating system on the drive, loads it into RAM and hands it control. On phones the whole start-up program is usually called the bootloader; on PCs the firmware either does this job itself or loads a separate bootloader that does.

Starting the machine is a relay race. Each runner does a short stretch and hands the baton to the next:

1. The processor starts fetching instructions from the firmware chip.
2. The firmware checks the hardware: that the RAM works and that the storage drive is connected.
3. The firmware (or the bootloader it loads) finds the operating system on the storage drive, which is an SSD in a laptop and flash memory in a phone, and copies the first part of it into RAM.
4. It sets the program counter to the operating system's first instruction. From that instruction on, the operating system is in charge.
5. The operating system finds out what hardware is present, loads the programs that know how to talk to each device, builds the records it needs to manage processes and memory, and finally shows the lock screen, the home screen or a login prompt.

![Four boxes stacked from top to bottom and joined by downward arrows. The first box reads power button pressed. The second reads firmware, run from a chip on the main board, which checks the RAM and the storage. The third reads bootloader, which copies the operating system from storage into RAM and jumps to its first instruction. The fourth reads operating system, which sets up the devices and shows the home screen. The arrows are labelled the processor starts, the firmware hands over, and jump to the operating system's first instruction. A line under the boxes says that each stage hands control to the next.](figures/boot-relay.svg)

*Figure 1. Booting as a relay. Each stage does its part and hands control to the next.*

The word "booting" comes from "bootstrapping", the old joke about lifting yourself off the ground by pulling on your own boot straps. A computer can only run programs that are already in memory, so a small program that is always there has to bring in the large one that runs everything else.

A processor that carries out billions of instructions per second still needs several seconds to start a phone, and the reason is storage. The operating system's files can add up to hundreds of megabytes, and they have to be read from the drive into RAM before they can run. Suppose 600 MB of system files must be read. An older hard disk that reads about 100 MB per second needs 6 seconds for that alone; an SSD that reads about 3,000 MB per second needs 0.2 seconds, which is 30 times faster. Real start-up also waits for devices to wake up, but the speed of the drive sets the pace, which is why replacing a hard disk with an SSD makes an old laptop start so much faster, while a faster processor would hardly help.

<Quiz id="q2" />

## Processes: programs that are running {#processes}

A program sitting on the storage drive is a file full of machine code. By itself it does nothing, in the same way that a recipe in a cookbook cooks nothing. When you tap an app's icon, the operating system copies the program's instructions into RAM, gives it memory to work in and starts the processor on its first instruction. From then on the program is running.

> [!DEFINITION] Process
> A **process** is a program in the middle of being run. Each process has a set of register values of its own (the program counter among them) and a region of memory that belongs to it alone. The operating system gives every process a unique number, its process ID or **PID**.

The difference between the two words matters. One program can give rise to several processes: start the same app twice and the operating system keeps two processes, each with its own pages, data and place in the code, just as two cooks can follow the same recipe in two kitchens.

For each process the operating system has to remember five things: the code, the data the process works with (its variables, the pictures it shows, the text it is editing), the values of its registers including the program counter, its state, and its PID. It keeps them together in one record.

> [!DEFINITION] Process control block
> The **process control block** (PCB) is the operating system's record of one process. It holds the PID, the process's state, the saved register values (program counter included) and a description of the memory the process owns.

On a core only one process runs at a time. Every other process is in one of two other states. A **ready** process could run right now and is waiting for its turn. A **waiting** process cannot run until something outside the processor happens: data has to arrive from the storage drive or the network, or the user has to touch the screen. Figure 2 shows how a process moves between the three states.

![Three rounded boxes labelled ready, running and waiting. An arrow from ready to running is labelled the scheduler picks it. An arrow from running back to ready is labelled its turn ends. An arrow from running down to waiting is labelled it needs data from the drive or the network. An arrow from waiting to ready is labelled the data arrives.](figures/process-states.svg)

*Figure 2. The three states of a process and the events that move it from one to another.*

A snapshot of three PCBs on a phone might look like this (PC is short for program counter):

| Process (PID) | State | Saved PC |
|---|---|---|
| Music (311) | Ready | 5,120 |
| Messages (312) | Running | in use |
| Weather (313) | Waiting | 940 |

Messages is the one process whose register values are in the processor right now. The music player's values, its saved program counter among them, sit in its PCB in RAM, ready to be put back. The weather widget is waiting for the network: it asked the network for a forecast and will not be given a turn until the reply arrives. The SimplePC programs of the earlier chapters were processes too; they were simply the only process the machine had.

<Quiz id="q3" />

## The scheduler: taking turns {#scheduler}

The operating system shares the processor by switching quickly. It lets one process run for a very short time, then the next, then the next, and goes round again. A chess master playing a simultaneous exhibition does the same: thirty opponents sit at thirty boards, and the master walks along the row making one move at each board. Every player sees a game in progress, although the master is only ever at one board.

> [!DEFINITION] Time-sharing, scheduler and time slice
> **Time-sharing**, also called multitasking, gives the processor to many processes in short turns, one after another in quick succession. The **scheduler** is the part of the operating system that chooses which process runs next and for how long. It keeps the ready processes in a waiting line called the **ready queue**. The length of one turn is the **time slice** (or quantum).

Time slices are short, typically somewhere from a few milliseconds up to about 100 milliseconds. A millisecond (ms) is a thousandth of a second. With slices of 10 ms, the processor can give out 100 slices every second. If three busy programs share it, each one gets a turn every 30 ms, which is about 33 turns per second. People cannot notice gaps that short, so all three programs seem to run without a break. On a busy phone the operating system switches between processes hundreds or even thousands of times per second.

The simplest rule for choosing the next process is to take turns in a fixed order.

> [!DEFINITION] Round-robin scheduling
> In **round-robin** scheduling every process gets the same time slice. The scheduler takes the process at the front of the ready queue and lets it run for one slice. If the process still has work left, it goes to the back of the queue; if it has finished, it leaves.

Take three processes that are all ready at time 0, in the order A, B, C. Process A needs 30 ms of processor time in total, B needs 10 ms and C needs 20 ms. The slice is 10 ms.

| Time (ms) | Runs | Afterwards |
|---|---|---|
| 0 to 10 | A | 20 ms left |
| 10 to 20 | B | finished |
| 20 to 30 | C | 10 ms left |
| 30 to 40 | A | 10 ms left |
| 40 to 50 | C | finished |
| 50 to 60 | A | finished |

![A time line from 0 to 60 milliseconds with tick marks every 10 milliseconds. Six coloured blocks of equal width sit on it, labelled A, B, C, A, C and A. Dashed markers above the line show that B finishes at 20 milliseconds, C at 50 and A at 60.](figures/round-robin.svg)

*Figure 3. Round-robin with 10 ms slices. The short job B finishes first even though it was second in line.*

B, the shortest job, is done after 20 ms. A long job cannot hold the processor for its whole length, so short jobs get through quickly, which is exactly what makes a phone feel responsive.

Real operating systems add **priorities** to this picture. A process that handles your typing is favoured, so that a letter appears the instant you press a key. A music player has to deliver the next bit of sound on time or you hear a click. A backup of your photos can run whenever nothing more urgent is waiting. Schedulers in real systems mix turn-taking with priorities like these.

<Quiz id="q4" />

## Context switching: saving one program and resuming another {#context-switch}

When a slice ends, process A is in the middle of its work. Its registers hold numbers it is calculating with, and its program counter points at the next instruction it would run. The registers are part of the processor and are shared by every process, and process B is about to need them. If the operating system simply let B start, A's values would be overwritten and its work would be lost.

> [!DEFINITION] Context switch
> A **context switch** pauses one process and resumes another. The operating system saves the register values (the "context") of the process that stops and loads the register values of the process that starts.

A switch from A to B goes like this:

1. Copy every register of A, including the program counter and the flags, into A's PCB in RAM.
2. Mark A as ready.
3. Let the scheduler pick the next process from the ready queue; here it picks B.
4. Load B's saved register values from B's PCB into the processor, program counter included.
5. Continue at the instruction B's program counter points to.

From B's point of view nothing has happened. Its registers hold exactly what they held when it was paused, and it carries on with the next instruction as if it had never stopped. A bookmark does the same for a reader who puts one book down to read another.

> [!DEEPER] Going deeper
> A running process does not hand the processor back by itself, so the operating system needs a way to take it back. A small timer in the hardware sends the processor an interrupt at regular moments. An interrupt is a signal that makes the processor stop what it is doing and jump into the operating system, which can then decide whether the current slice is over. The [next chapter](/files-system-calls-and-devices) looks at interrupts more closely. A process that asks for data from the drive gives up the processor earlier, because it would only sit idle until the data arrives.

A context switch takes a few microseconds on a modern processor (a microsecond, µs, is a millionth of a second). That time is pure overhead: no program gets any work done while registers are being copied. The overhead is what stops the operating system from making the slices tiny. The share of time lost is the switch time divided by the slice time plus the switch time.

- With a 1 µs slice and a 1 µs switch, half of all the processor's time, 50%, goes on switching.
- With a 10 ms slice, which is 10,000 µs, and a 5 µs switch, the share is 5 out of 10,005, about 0.05%. At 100 switches per second that is 500 µs of switching in every second, half a millisecond.

A slice of around 10 ms balances the two sides: it is long enough that switching costs almost nothing, and short enough that every program seems to run continuously.

<Quiz id="q5" />

## Virtual memory: a private address space for every process {#virtual-memory}

Many processes sit in RAM at the same time, and each one was written as if it had the memory to itself, starting at address 0. If the music player and the messaging app both used address 1,000 for their own data, they would overwrite each other. Worse, a program with a bug could scribble over another program's memory, or over the operating system itself.

The fix is to stop letting programs use real memory addresses at all. Each process gets its own private range of addresses, and the hardware, set up by the operating system, quietly translates every one of them into a real address in RAM.

The contacts list on your phone works the same way. You and a friend can both have a contact called "Mom". The name is the same in both phones, but each phone's list turns it into a different real phone number. In the same way, address 1,000 in the music player and address 1,000 in the messaging app lead to two different places in RAM.

> [!DEFINITION] Virtual memory
> With **virtual memory**, every process uses its own private **virtual addresses**. The operating system and the processor's hardware translate each virtual address into a **physical address**, the real position of the byte in RAM. The same virtual address, used by two different processes, can lead to two different physical bytes.

### Pages, frames and the page table {#pages}

A list that translated every single address would be as large as memory itself. Instead, memory is cut into equal chunks, and the system translates whole chunks.

> [!DEFINITION] Page, frame and page table
> A **page** is a fixed-size block of a process's virtual addresses, typically 4 KB, which is 4,096 bytes. A **frame** is a chunk of physical RAM of the same size. The **page table** is a list kept by the operating system for each process; it says which frame holds each of that process's pages. The **memory management unit** (MMU) is the hardware in the processor that looks up the page table and translates the address on every single memory access.

Figure 4 shows two processes, each with three pages: page 0 holds the program's code, page 1 its data and page 2 its stack (the area that keeps track of function calls, from the [previous chapter](/risc-cisc-stacks-and-io)). RAM has nine frames. The pages of the two processes are scattered over the frames in no particular order, and three frames are still free.

![On the left, process A, the music player, has pages 0, 1 and 2. On the right, process B, messages, has pages 0, 1 and 2. In the middle, RAM is a column of nine frames numbered 0 to 8. Arrows from A go from page 0 to frame 2, page 1 to frame 5 and page 2 to frame 8. Arrows from B go from page 0 to frame 3, page 1 to frame 6 and page 2 to frame 0. Frames 1, 4 and 7 are shaded as free. Each process's arrows are labelled with the name of its page table.](figures/page-tables.svg)

*Figure 4. Two page tables. Each process sees pages 0, 1 and 2; the page tables send them to different frames in RAM.*

Translation always moves whole pages. A byte that sits 100 bytes into its page sits 100 bytes into the frame as well. That distance from the start of the page is called the **offset**, and translation leaves it unchanged.

### Translating an address step by step {#translation}

Suppose the music player (process A) reads the byte at virtual address 5,000. The MMU does three things.

1. **Split the address into a page number and an offset.** Divide by the page size: 5,000 divided by 4,096 is 1 with remainder 904. So the address is on page 1, at offset 904.
$$5000 = 1 \times 4096 + 904$$
2. **Look up the page in the page table.** A's page table says page 1 is in frame 5.
3. **Rebuild the address in the frame.** Frame 5 starts at $5 \times 4096 = 20480$. Adding the offset gives the physical address $20480 + 904 = 21384$.

Now suppose the messaging app (process B) reads its own virtual address 5,000. The first step is the same: page 1, offset 904. But B's page table sends page 1 to frame 6, which starts at $6 \times 4096 = 24576$, so the physical address is $24576 + 904 = 25480$. The same virtual address in two processes ends up at two different bytes of RAM, and neither process can reach the other's data.

<Quiz id="q6" />

### Why pages are 4 KB {#page-size}

The page size is a tug of war between two kinds of waste.

**Large pages waste memory.** Memory is handed out a whole page at a time. With 1 MB pages, a process that needs 100 bytes for a small buffer still gets a full page of 1,048,576 bytes, and 1,048,476 of them sit unused. With 4 KB pages the same request wastes 3,996 bytes.

**Small pages make the page table huge.** Every page needs its own line in a page table. With pages of only 64 bytes, covering 8 GB of RAM takes 134,217,728 pages, more than 134 million lines to store and search. With 4 KB pages the same 8 GB is 2,097,152 pages, about 2 million.

A page of 4 KB sits comfortably between the two, and it has been the usual size for decades, since long before smartphones and the web.

### What virtual memory buys {#benefits}

Translating every address costs effort, and it pays back in three ways.

- **Isolation.** A process can only reach the frames its own page table lists. If the music player crashes, its bad writes cannot land in the messaging app's memory, so the messaging app carries on.
- **Simplicity.** Programmers can write each program as though its memory starts at address 0 and belongs to it alone. The operating system decides where in RAM the pages really go.
- **More memory than RAM.** A page does not have to be in RAM at all. The operating system can move pages that have not been used for a while out to the storage drive and bring them back when they are needed.

> [!DEFINITION] Paging (swapping)
> **Paging**, also called swapping, is moving pages between RAM and the storage drive. It lets the processes together use more memory than the RAM holds, at the price of speed.

### The TLB: remembering recent translations {#tlb}

The page table itself lives in RAM. Without help, every memory access would need two trips to RAM: one to read the page table and one to reach the actual byte. That would make every program about half as fast.

> [!DEFINITION] TLB
> The **translation lookaside buffer** (TLB) is a small, fast memory inside the MMU that keeps the most recent translations. When the translation for a page is in the TLB (a **hit**), the MMU uses it at once. When it is not (a **miss**), the MMU reads the page table in RAM and stores the answer in the TLB for next time.

Think of a librarian who writes the shelf numbers of the books people asked for this week on a sticky note. Most requests are for the same few books, so the librarian rarely has to walk to the big catalogue. The TLB holds only a small number of translations, but hit rates above 99 percent are normal, because programs keep using the same few pages for a while. This is the same habit, locality, that makes the [caches](/the-memory-hierarchy-and-caches) of an earlier chapter work, and the TLB is in fact a cache of translations. With a 99% hit rate, the average access needs 1.01 trips to RAM instead of 2.

### Page faults and thrashing {#page-faults}

Sometimes a process uses a page that is not in RAM, because the operating system moved it out to the drive or has not loaded it yet.

> [!DEFINITION] Page fault
> A **page fault** happens when a process uses a page that is not in RAM. The MMU cannot translate the address, so it raises an interrupt: a signal that stops the processor's current work and hands control to the operating system.

The operating system then

1. finds a free frame, or chooses a page to move out of RAM, writing it to the drive first if it has changed;
2. reads the needed page from the drive into that frame;
3. updates the page table;
4. runs the instruction that faulted again, and this time it succeeds.

A page fault is normal operation; the program has done nothing wrong and never notices it, except for the delay. The delay is large because a storage drive is far slower than RAM. Suppose RAM is full, so the operating system first writes out an idle page, taking about 50 µs, and then reads in the wanted page, taking another 50 µs. The fault costs $50 + 50 = 100$ µs. A 3 GHz processor that finishes about one instruction per tick runs about 3 instructions per nanosecond (a billionth of a second), and 100 µs is 100,000 nanoseconds, so the faulting process loses the time of about 300,000 instructions. While it waits, the operating system marks it as waiting and lets other processes run.

> [!DEFINITION] Thrashing
> **Thrashing** happens when the running processes need far more memory than the RAM holds. Page faults come one after another, and the computer spends its time moving pages back and forth instead of running programs.

A thrashing computer does not slow down gently. The storage light stays on, every click takes seconds, and the whole machine seems to crawl. The programs are still making progress, a little at a time, which sets thrashing apart from the deadlock of a later chapter, where nothing moves at all. Adding RAM cures it, and this is why a computer with more memory often feels faster even with the same processor. Phones avoid thrashing in a different way: when memory runs short, the operating system closes apps you have not used for a while, which is why an app you return to sometimes starts again from its opening screen.

<Quiz id="q7" />

## Exercise: two translations {#exercise}

Use the page tables of Figure 4, with 4 KB pages of 4,096 bytes.

1. The messaging app (process B) reads virtual address 10,000. Which page and offset is that, and what is the physical address?
2. The music player (process A) reads virtual address 3,000. What is the physical address?

> [!SOLUTION] Show solution
> 1. **Split 10,000.** $10000 = 2 \times 4096 + 1808$, so the address is on page 2 at offset 1,808. B's page table sends page 2 to frame 0, which starts at $0 \times 4096 = 0$. The physical address is $0 + 1808 = 1808$.
> 2. **Split 3,000.** The address is smaller than 4,096, so it is on page 0 and the offset is the whole address: $3000 = 0 \times 4096 + 3000$. A's page table sends page 0 to frame 2, which starts at $2 \times 4096 = 8192$. The physical address is $8192 + 3000 = 11192$.
>
> In both cases the offset passes through unchanged; only the page number is swapped for a frame number.

## Going further {#going-further}

The next chapter, [Files, System Calls, Drivers and Many Cores](/files-system-calls-and-devices), looks at the other services of the operating system: how it organises files, how a program asks it for help, and how it talks to devices and to several cores at once. For the same ideas at the depth of a university course, the operating systems series covers [process states, PCBs and context switches](/process-states-pcb-and-context-switch), [priority and round-robin scheduling](/priority-and-round-robin-scheduling), [paging and the TLB](/paging-and-the-tlb) and [thrashing](/frame-allocation-and-thrashing).
