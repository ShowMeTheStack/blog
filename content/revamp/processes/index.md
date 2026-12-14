---
title: "What Is a Process, and a C Program in Memory"
slug: "processes"
date: "2024-01-10T04:33:34.640Z"
updated: "2026-12-13"
description: "A process is a program in execution: an address space, a CPU state and the operating system's record of it. This chapter separates the program from its processes, shows why many processes can share one copy of the code, and reads a real process's memory map."
tags: [operating-systems, process, address-space, virtual-memory, memory-layout, shared-pages, proc-maps]
series: "Operating Systems"
series_order: 6
teaches: [process-vs-program, shared-text-pages, multiple-instances]
mentions: [process-memory-layout, pcb, process-tree, page-protection-bits, shared-pages, logical-vs-physical-address, virtual-memory-intuition, stack-frame, stack-overflow, malloc, demand-paging, copy-on-write, fork, aslr, proc-self-maps, proportional-set-size, segmentation-fault, string-literal, shared-libraries]
prerequisites: [how-do-computers-work, why-os, you-cannot-get-it-everywhere-scopes]
merged_from: [processes]
---

The earlier chapters described [what an operating system does](/why-os), [the kinds of systems that exist](/the-mandatory-multis) and [how a kernel is built](/a-brief-on-kinds-of-os-kernels). From here on the central object is the **process**. The opening question is simple: what is the difference between a program sitting on the disk and the same program while it runs?

**Prerequisites:** [How a Computer Runs a Program](/how-do-computers-work#loading) for how a program is loaded into memory, [What an Operating System Does](/why-os) for user mode, kernel mode and the idea of virtual memory, and [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#memory-layout) for the text, data, bss, heap and stack regions of a C program.

## A program on disk and a program running {#program-vs-process}

Suppose you write a C program and compile it. The disk now holds a file called `hello`. That file is a sequence of bytes: machine instructions, some initial data and a header that says where each part goes. On its own the file does nothing. It sits on the disk like a book on a shelf that nobody is reading.

Now you type `./hello` and press Enter. The operating system reads the file, sets up memory for it, copies or maps the instructions and data into that memory, and points the CPU at the first instruction. From that moment the program uses memory, takes turns on the CPU, perhaps prints to the screen, and its state changes with every instruction.

> [!DEFINITION] Process
> A **process** is a program in execution: one running instance of a program together with everything needed to continue running it, namely its memory, the state of the CPU while it runs, and the resources the operating system keeps for it.

The program is a passive thing, a file. The process is an active thing, with memory and a CPU state that change from moment to moment. Two consequences follow, and both come up in interviews.

- One program can give rise to many processes. Three terminals running `bash` are three processes made from one file.
- One process can also run more than one program during its life. A process can replace the program it runs with another one (the `exec` call), which is how a shell starts your program, as [the chapter on creating processes](/processes-creating-processes) shows.

![Left: a file called hello on the disk, holding code and initial data. An arrow labelled "./hello: load and run" leads right to a process. The process has three parts: its memory (code, data, heap, stack), the CPU state (PC, SP and other registers) and the operating system's record (PID, state, open files). The file is marked passive and the process active.](figures/program-vs-process.svg)

*Figure 1. A program is a file. Running it creates a process, which owns memory, a CPU state and an entry in the operating system's tables.*

## What a process owns {#what-a-process-owns}

A process needs three groups of things, and a useful exercise is to ask, for each, what would be lost if the operating system forgot it.

**Its memory.** The process has its own memory, called its **address space**. It holds the program's code, its global and static data, the heap that `malloc` hands out, and the stack of function calls. These regions are described [below](#layout).

**Its CPU state.** While the process runs, the CPU registers hold its values. Two registers matter most. The **program counter** (PC) holds the address of the next instruction to execute, and the **stack pointer** (SP) marks the top of the stack. If the operating system pauses the process to run another one, it must save all of these values somewhere, because the next process will overwrite the registers. Without them the process could not continue from where it stopped. This save and load is [the context switch](/why-os#context-switch), taken apart step by step in [The Life of a Process](/process-states-pcb-and-context-switch#context-switch-steps).

**The operating system's record of it.** The kernel gives every process a number, the **process ID** or PID, and records its state (running, or waiting for the CPU, or waiting for a disk), the files it has open, its parent process and the user it runs for. The structure that holds this record is the **process control block**, the subject of [The Life of a Process](/process-states-pcb-and-context-switch#pcb).

So a process is more than its code. It is the code plus everything required to run that code at this particular moment.

<Quiz id="q1" />

## One program, many processes {#many-instances}

There is one `bash` file on a Linux disk, yet you can open three terminal windows and each one runs `bash`. That gives three processes, with PIDs such as 1201, 1202 and 1203.

- **The code is identical** in the three, since all three came from the same file. The instructions are the same bytes.
- **The data and the stack are separate.** In the first terminal you may be in your home directory, in the second in `/tmp`. A shell variable set in one terminal is unknown to the other two. Each process has its own copy of every global variable, its own heap and its own stack.
- **Each process follows its own path.** One shell may be running a long build while another sits idle, waiting for you to type.

A web browser shows the same pattern. Chrome usually starts a separate process for each site or tab group, so a crash in one tab leaves the others running, although all of them run the same program.

The rule to remember is that the program exists once and the processes can be many. Every instance has the same code, and every instance has private data. The next two sections explain how the operating system arranges both at once: private data through separate address spaces, and a single copy of the code through shared pages.

## Each process has its own address space {#address-spaces}

If many processes are in memory at the same time, can one of them read or overwrite another's variables? It cannot. Each process sees memory as if it owned all of it, from address 0 upward.

Here is a small example with friendly numbers. Process A stores the value 7 at address `0x4000`. Process B stores 99 at the very same address `0x4000`. When A reads `0x4000` it gets 7, and when B reads `0x4000` it gets 99. Neither has disturbed the other.

This works because the addresses a program uses are **virtual addresses**. On every memory access, the hardware translates the virtual address into a physical address in RAM, using a table that the operating system keeps for each process. A's page at `0x4000` is mapped to one physical frame of RAM and B's page at `0x4000` to a different frame, so the same virtual address leads to two different places. [What an Operating System Does](/why-os#translation) introduced this idea; the translation itself is the subject of [Addresses, Protection and Contiguous Memory Allocation](/understanding-memory-in-computing-from-physical-to-virtual) and [Paging, the Frame Table and the TLB](/paging-and-the-tlb#pages-frames).

![Two columns, the virtual address spaces of process A and process B, each with a code page and a data page at 0x4000. Between them a column of physical RAM frames. The code pages of A and B both point to frame 3. A's data page at 0x4000, holding 7, points to frame 5. B's data page at 0x4000, holding 99, points to frame 8.](figures/address-spaces.svg)

*Figure 2. Same virtual addresses, different physical frames for the data. The code pages of both processes map to one physical frame.*

The same table that keeps processes apart also protects the system. A process can reach only the physical frames that its own table lists, so a wild pointer in one program cannot overwrite another program or the kernel. The kernel alone can change these tables, because the instructions that do so are privileged and run only in kernel mode.

<Quiz id="q2" />

> [!PROSES] Practice in Proses
> - [The same address in two processes](proses:topic/p01-memory-private) runs a parent and a child that print the same address and different values, with the page-to-frame table of each beside the code. The program uses `fork`, which [the chapter on creating processes](/processes-creating-processes) explains; here, read it as starting a copy of the running program.
> - [A memory of one's own](proses:lesson/os-memory) is a seven-minute lesson on why one address can mean two different places.
>
> New to Proses? [Watching an OS Work](/proses-the-os-workbench) shows how to use it.

## Shared code pages {#shared-text}

Look again at Figure 2. The two code pages point to the same physical frame. Processes made from the same program can share one physical copy of the code, because nobody is allowed to change it. The operating system loads the code pages read-only, so no process can write into them, and a page that cannot change can safely be seen by many processes at once. Data, heap and stack pages are written all the time, so each process gets its own.

With three `bash` processes, the code of `bash` is in RAM once rather than three times. The same holds for **shared libraries**. Almost every program on Linux uses the C library, so its code is mapped into almost every process, yet the machine keeps a single copy of those pages in RAM.

**Problem.** Ten students log in to one server and each starts the same editor. The editor's code is 8 MB. Each running editor also has 2 MB of its own data, heap and stack. How much RAM do the ten editors need without sharing, and how much with shared code pages?

> [!SOLUTION] Show solution
>
> 1. Without sharing, every process has its own copy of everything:
>
>    $$
>    10 \times (8 + 2) = 100 \text{ MB}.
>    $$
>
> 2. With sharing, the code is in RAM once and only the private part is repeated:
>
>    $$
>    8 + 10 \times 2 = 28 \text{ MB}.
>    $$
>
> 3. Sharing saves $100 - 28 = 72$ MB, and the saving grows with every extra user, since each one adds only 2 MB.

### Two copies of one program {#twin-run}

The program below shows both halves of the story. It stores a number from its command line in a global variable, waits one second so that a second copy has time to start, then prints its PID, the address and value of the global, and how much of its code the kernel charges to it. Here is the part that matters; the full program, including the function that reads the kernel's accounting, follows.

```c id="twin-core"
int value;                     /* one global, at one address */

int main(int argc, char *argv[]) {
    value = argc > 1 ? atoi(argv[1]) : 7;
    sleep(1);                  /* by now both copies are running */
    printf("pid %d: value at %p is %d, code share %ld kB\n",
           (int)getpid(), (void *)&value, value, code_pss_kb());
    fflush(stdout);
    sleep(1);                  /* stay alive while the other looks */
    return 0;
}
```

<details><summary>Full program</summary>

```c title="twin.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* this process's share of its own code: Pss of the first r-xp mapping */
static long code_pss_kb(void) {
    FILE *f = fopen("/proc/self/smaps", "r");
    char line[256];
    long kb = -1;
    int in_code = 0;
    while (f != NULL && fgets(line, sizeof line, f) != NULL) {
        if (!in_code && strstr(line, " r-xp ") != NULL)
            in_code = 1;
        else if (in_code && sscanf(line, "Pss: %ld", &kb) == 1)
            break;
    }
    if (f != NULL)
        fclose(f);
    return kb;
}

int value;                     /* one global, at one address */

int main(int argc, char *argv[]) {
    value = argc > 1 ? atoi(argv[1]) : 7;
    sleep(1);                  /* by now both copies are running */
    printf("pid %d: value at %p is %d, code share %ld kB\n",
           (int)getpid(), (void *)&value, value, code_pss_kb());
    fflush(stdout);
    sleep(1);                  /* stay alive while the other looks */
    return 0;
}
```

</details>

The "code share" is the **proportional set size** (Pss) of the program's code. The kernel counts each resident page in full for a process that maps it alone, and divides it equally among the processes that share it. A Pss smaller than the resident size therefore means that the pages are shared.

> [!REALRUN] On a real machine
> The program was built with gcc as `twin_gcc`, with the flag `-no-pie`, which loads the program at the same fixed address in every run, so that the two copies can be compared address for address. The small PIDs come from running inside a container with its own PID numbering. First one copy alone, then two copies started together:
>
> ```text
> $ ./twin_gcc 7
> pid 3: value at 0x404074 is 7, code share 4 kB
> $ ./twin_gcc 7 & sleep 0.2; ./twin_gcc 99; wait
> pid 3: value at 0x404074 is 7, code share 2 kB
> pid 5: value at 0x404074 is 99, code share 2 kB
> ```
>
> Both processes used the address `0x404074` and each read back its own value, 7 and 99. The program's code is one 4 kB page; alone, the process was charged all of it, and with two copies running each was charged half, because both mapped the same physical page. A small program that printed the same figures for every code mapping reported the C library's code as 1184 kB resident with a Pss of only 10 kB, which means that on average more than a hundred processes on the machine were mapping those pages at that moment.

> [!DEEPER] Going deeper
> The `p` in a mapping's permissions, as in `r-xp`, means a **private** mapping, and that applies to the data pages too. When the program starts, its data page is mapped from the file like the code, and RAM holds it once. At the first write, the kernel gives the writing process its own copy of that page and changes only that process's table. This is **copy-on-write**, and it is also how a new process created with `fork` can start by sharing every page with its parent; [Demand Paging, Page Faults and Copy-on-Write](/demand-paging-and-copy-on-write#copy-on-write) explains the mechanism, and [Shared Pages and Page-Table Structures](/page-table-structures-and-sharing#shared-pages) treats shared pages in general. The teaching kernel xv6 does not do this: its [kfork](xv6:kernel/proc.c#kfork) calls [uvmcopy](xv6:kernel/vm.c#uvmcopy), which allocates a new page and copies the bytes for every page of the parent, so an xv6 child starts with a full private copy.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## The address space, region by region {#layout}

The C chapter on [where variables live](/you-cannot-get-it-everywhere-scopes#memory-layout) places each kind of object in a region of the process. Here is the same picture from the operating system's side, from low addresses to high, with the access each region allows.

- **Text**, the machine instructions. Read and execute.
- **Rodata**, read-only data: string literals such as `"hello"` and `const` globals. Read only.
- **Data**, globals and statics with a nonzero initial value. Read and write.
- **Bss**, globals and statics that start at zero, with no initializer or with `= 0`. Read and write.
- **Heap**, the memory `malloc` hands out. It starts above bss and grows toward higher addresses.
- A large gap. **Shared libraries** such as the C library are mapped into this middle range, each with its own text, rodata and data.
- **Stack**, one frame per active function call. It starts near the top of the user range and grows toward lower addresses.
- **Kernel**. The top part of the address space belongs to the kernel. Code running in user mode cannot access it; any attempt traps.

The heap grows up and the stack grows down, toward each other, and the gap between them leaves both room to grow.

![A tall column of memory regions, low addresses at the bottom. From the bottom: text (r-x), rodata (r--), data (rw-), bss (rw-), heap (rw-) with an upward arrow, a gap containing the C library's code (r-x) and data (rw-), the stack (rw-) with a downward arrow, and the kernel at the top marked "no access from user mode". Friendly addresses on the left: text at 1000, rodata 2000, data 3000, bss 4000, heap 5000, the C library 7000 and the stack 9000.](figures/layout.svg)

*Figure 3. The address space of a C program from the operating system's view, with the permissions of each region.*

Text, rodata, data and the size of bss come from the executable file. The heap and the stack are created when the process starts. Notice where `printf` and `malloc` live: a dynamically linked program, the default on Linux, contains only a small stub for each library function. The code of `printf` itself sits in the C library's own text mapping, shared with every other process. Only a statically linked program copies the library code into its own text.

**Bss costs nothing in the file**, as the `big` array of [Loading a program](/how-do-computers-work#loading) already showed. The data region must be stored in the executable, value by value, because the loader has to copy those values into memory. Bss is all zeros, so the file records only its size, and the loader maps that many bytes of zero-filled memory when the process starts. Here is the measurement as a problem.

**Problem.** Two programs differ in one line. The first declares `int big[1000000];` at file scope, the second `int big[1000000] = {1};`. Built on the same 64-bit Linux machine with 4-byte `int`, the first executable is 15,984 bytes. Estimate the size of the second.

> [!SOLUTION] Show solution
>
> 1. In the first program the array has no initializer, so it goes to bss and the file records only its size.
>
> 2. In the second program one element is nonzero, so the whole array goes to the data region, and the file must store every element, zeros included:
>
>    $$
>    1\,000\,000 \times 4 = 4\,000\,000 \text{ bytes}.
>    $$
>
> 3. The rest of the program is the same, about 16,000 bytes, so the second file should be about
>
>    $$
>    \begin{aligned}
>    4\,000\,000 &+ 16\,000 \\
>    &= 4\,016\,000 \text{ bytes}.
>    \end{aligned}
>    $$
>
> 4. On the machine where the first file measured 15,984 bytes, the second measured exactly 4,016,000 bytes, about 250 times larger. Once they run, both processes have 4,000,000 bytes of array in their address space, and RAM is used only for the pages that the program touches.

> [!DEEPER] Going deeper: the same picture in a small kernel
> The teaching kernel xv6 draws a process differently, and the comment at [the top of its layout description](xv6:kernel/memlayout.h#L54) lists it from address zero: text, then data and bss, then a fixed-size stack, then a heap that grows up, and at the very top a page of saved registers and the trampoline page used to enter the kernel. The loader [kexec](xv6:kernel/exec.c#kexec) builds the stack as a single page with a guard page below it, which [uvmclear](xv6:kernel/vm.c#uvmclear) makes inaccessible to the program, so a runaway stack faults instead of running into the data. The stack sits below the heap here, where Linux puts it far above. The code starts at address zero, so that address is mapped, and a read through a null pointer is not stopped as it is on Linux.

## Reading a process's map {#proc-maps}

Linux shows every process's address space as a text file. `/proc/self/maps` lists, one line per mapping, the address range, the permissions and the file the mapping comes from, for whichever process opens it. The program below prints the address of one object of each kind, then reads that file and prints the range, the permissions and the last part of the file name from each line. Here is the reading loop:

```c id="maps-loop"
    FILE *f = fopen("/proc/self/maps", "r");     /* the kernel's list */
    char line[512], range[64], perms[8], path[256];
    while (f != NULL && fgets(line, sizeof line, f) != NULL) {
        path[0] = '\0';
        sscanf(line, "%63s %7s %*s %*s %*s %255s", range, perms, path);
        char *name = strrchr(path, '/');
        printf("%s %s %s\n", range, perms, name ? name + 1 : path);
    }
```

<details><summary>Full program</summary>

```c title="maps.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int counter = 5;               /* data */
int total;                     /* bss */

int main(void) {
    int x = 10;                                  /* stack */
    int *p = malloc(sizeof *p);                  /* heap */
    printf("main    %p\n", (void *)main);
    printf("\"hi\"    %p\n", (void *)"hi");
    printf("counter %p\n", (void *)&counter);
    printf("total   %p\n", (void *)&total);
    printf("heap    %p\n", (void *)p);
    printf("x       %p\n", (void *)&x);
    printf("printf  %p\n\n", (void *)printf);

    FILE *f = fopen("/proc/self/maps", "r");     /* the kernel's list */
    char line[512], range[64], perms[8], path[256];
    while (f != NULL && fgets(line, sizeof line, f) != NULL) {
        path[0] = '\0';
        sscanf(line, "%63s %7s %*s %*s %*s %255s", range, perms, path);
        char *name = strrchr(path, '/');
        printf("%s %s %s\n", range, perms, name ? name + 1 : path);
    }
    if (f != NULL)
        fclose(f);
    free(p);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> Built with gcc on an x86-64 Linux machine, where the program file is called `maps_gcc`:
>
> ```text
> $ ./maps_gcc
> main    0x5f407186d239
> "hi"    0x5f407186e010
> counter 0x5f4071870010
> total   0x5f4071870018
> heap    0x5f409954c010
> x       0x7ffeedb4b61c
> printf  0x75000ce64080
>
> 5f407186c000-5f407186d000 r--p maps_gcc
> 5f407186d000-5f407186e000 r-xp maps_gcc
> 5f407186e000-5f407186f000 r--p maps_gcc
> 5f407186f000-5f4071870000 r--p maps_gcc
> 5f4071870000-5f4071871000 rw-p maps_gcc
> 5f409954c000-5f409956d000 rw-p [heap]
> 75000ce00000-75000ce28000 r--p libc.so.6
> 75000ce28000-75000cfc0000 r-xp libc.so.6
> 75000cfc0000-75000d00e000 r--p libc.so.6
> 75000d00e000-75000d012000 r--p libc.so.6
> 75000d012000-75000d014000 rw-p libc.so.6
> 75000d014000-75000d021000 rw-p
> 75000d0e9000-75000d0ec000 rw-p
> 75000d112000-75000d114000 rw-p
> 75000d114000-75000d118000 r--p [vvar]
> 75000d118000-75000d11a000 r--p [vvar_vclock]
> 75000d11a000-75000d11c000 r-xp [vdso]
> 75000d11c000-75000d11d000 r--p ld-linux-x86-64.so.2
> 75000d11d000-75000d14c000 r-xp ld-linux-x86-64.so.2
> 75000d14c000-75000d157000 r--p ld-linux-x86-64.so.2
> 75000d157000-75000d159000 r--p ld-linux-x86-64.so.2
> 75000d159000-75000d15a000 rw-p ld-linux-x86-64.so.2
> 75000d15a000-75000d15b000 rw-p
> 7ffeedb2c000-7ffeedb4d000 rw-p [stack]
> ffffffffff600000-ffffffffff601000 --xp [vsyscall]
> ```
>
> Every printed address falls inside the mapping with the expected permissions: `main` in the program's `r-xp` page, the literal `"hi"` in the `r--p` page after it, `counter` and `total` together in the one `rw-p` page, the heap block in `[heap]`, `x` in `[stack]`, and `printf` inside the C library's `r-xp` mapping. A second run printed a different address on every line, in the same order, and `main` again ended in `239`.

The program file appears five times. The first `r--p` page holds the file's headers and the tables the dynamic linker reads, the `r-xp` page is the text, the next `r--p` page is rodata, and the `rw-p` page holds data and bss together, since this program has only a few bytes of each. The fourth mapping, read-only, holds addresses that the dynamic linker filled in at startup and then write-protected. The C library and the dynamic linker `ld-linux` follow the same pattern. `[vdso]` is a small piece of code the kernel maps into every process so that calls such as reading the clock can run without entering the kernel. The lines without a name are zero-filled memory, for example the C library's own bss. File-backed and anonymous mappings like these are made with `mmap`, the subject of [Mapping a file into memory](/memory-mapped-files-and-kernel-memory#mmap).

**Why the addresses change.** Linux places the program, the heap, the libraries and the stack at random positions in each run, a defence called **address space layout randomization** (ASLR). An attacker who wants to overwrite a return address or jump into library code needs to know where those things are, and randomization makes the location a guess. The program moves as a whole, by a multiple of the page size, so the last three hex digits (the offset inside a 4 KB page) and the distances between its own objects stay fixed. [Pointers in C](/an-introduction-to-pointers#printing-addresses) and [Secure Coding in C](/secure-coding-in-c) take the security side further.

<Quiz id="q6" />

## Who enforces read-only {#protection}

The list above says that text is `r-x` and rodata is `r--`. Something must stop a buggy program from writing there. The memory of a process is divided into **pages**, usually 4 KB each, and the operating system's page table maps each page to a frame of RAM. Each entry of that table carries, next to the frame number, a few protection bits.

- **R**: the page may be read.
- **W**: the page may be written.
- **X**: instructions on the page may be executed.
- **V** (valid): the entry holds a frame at all. [What an Operating System Does](/why-os#pte-bits) called this the present bit.

The kernel keeps permissions at two levels. For each region it records what the region allows: text read and execute, rodata read only, and data, bss, heap and stack read and write. These are the permissions that `/proc/self/maps` shows. The page-table entries are filled in from those records, and often lazily: a page of bss, heap or stack gets a valid entry only when the process first touches it. A rodata page might have the entry "frame 7, R = 1, W = 0, X = 0". Only the kernel can change these entries.

On every access, while translating the address, the CPU checks the bits. A store to a page with W = 0, or any access through an entry with V = 0, is stopped before it happens, and the CPU raises a **page fault**, an exception that transfers control to the kernel. The kernel then checks the access against the region that contains the address.

- **The region forbids the access.** A write into text or rodata, or any access to an address outside every region, breaks the rules of the process's own address space. The kernel ends the process with the signal SIGSEGV, and the shell reports "Segmentation fault".
- **The region allows the access.** The page may not have been loaded yet (the first touch of a bss, heap or stack page, or a page moved out to disk), or it may be a copy-on-write data page, mapped with W = 0 until its first write. The kernel fixes the entry and restarts the instruction, and the program never notices.

A page fault is therefore a routine hardware event, and a segmentation fault is the kernel's verdict on a fault that the region does not allow. [Demand Paging, Page Faults and Copy-on-Write](/demand-paging-and-copy-on-write#demand-paging) treats the routine case, and [Paging, the Frame Table and the TLB](/paging-and-the-tlb) the page tables themselves, with their [protection bits](/paging-and-the-tlb#protection-bits) and [valid-invalid bit](/paging-and-the-tlb#valid-invalid).

The classic way to see this is the difference between a character array and a pointer to a string literal:

```c title="lit.c"
#include <stdio.h>

int main(void) {
    char t[] = "hi";           /* an array on the stack: a copy */
    t[0] = 'H';
    printf("%s\n", t);
    fflush(stdout);            /* print it before the crash */

    char *s = "hi";            /* a pointer to the literal itself */
    s[0] = 'H';                /* a write to a read-only page */
    printf("%s\n", s);
    return 0;
}
```

```text output-of="lit"
Hi
```

The first half works. `t` is an array of 3 bytes in `main`'s stack frame, and each time `main` runs, the bytes `h`, `i` and `\0` are written into it, a private copy of the literal. Changing a copy on a writable stack page is allowed, and the program prints `Hi`. The second half fails. `s` is an 8-byte pointer on the stack that holds the address of the literal in rodata, and no copy is made. The store `s[0] = 'H'` hits a page with W = 0 in a region that forbids writing, so the kernel ends the process, and the second `printf` never runs. The shell prints `Segmentation fault (core dumped)` after the `Hi`; "core dumped" means that a copy of the process's memory may have been written to a file for a debugger.

The compiler said nothing, because by its type the line is valid C. The C standard makes modifying a string literal undefined behaviour. In an unoptimized build, such as this one, the read-only page turns that into an immediate crash. An optimizing compiler may instead delete the store, since the program has no defined meaning: built with clang and `-O2`, the same program printed `hi` on its second line and exited normally. Declaring the pointer as `const char *s` lets the compiler reject the assignment before the program ever runs.

> [!DEEPER] Going deeper
> - Remove the `fflush(stdout)` and the result depends on where the output goes. On a terminal, `stdout` is line-buffered, so `Hi` is printed at the newline and appears before the crash. Redirected to a file or a pipe, `stdout` is fully buffered; `Hi` is still waiting in the process's buffer when the kernel ends the process, and the file stays empty. A process that dies by a signal never flushes its buffers. This matters again when [`fork` copies a process](/processes-creating-processes#buffering), buffer included.
> - Real x86-64 page-table entries have no separate R bit: a present page is readable. They have a writable bit, a user bit (whether user mode may touch the page at all) and an NX bit that forbids execution. The user bit is what keeps the kernel's part of the address space out of reach of user code.
> - The RISC-V page tables of xv6 carry the same bits. Every page that [uvmalloc](xv6:kernel/vm.c#uvmalloc) maps for a program is readable and marked for user mode, and [flags2perm](xv6:kernel/exec.c#flags2perm) adds execute for a code segment and write for a data segment, so code pages are never writable.

<Quiz id="q7" />

## Stack down, heap up {#growth}

The claim that the stack grows down and the heap grows up can be measured. This program calls a function recursively and, at each depth, prints how far below the previous call's local variable the new one lies. Then it asks `malloc` for three blocks of 100 bytes and prints the distances between them. The addresses are converted to integers with `uintptr_t` before subtracting, because C defines pointer subtraction only within one array.

```c title="grow.c"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static uintptr_t prev;         /* where the caller's local was */

void dive(int depth) {
    int local = depth;
    uintptr_t here = (uintptr_t)&local;
    if (depth > 1)
        printf("depth %d: %ld bytes below depth %d\n",
               depth, (long)(prev - here), depth - 1);
    prev = here;
    if (depth < 4)
        dive(depth + 1);
}

int main(void) {
    dive(1);
    char *a = malloc(100), *b = malloc(100), *c = malloc(100);
    printf("b - a = %ld bytes\n", (long)((uintptr_t)b - (uintptr_t)a));
    printf("c - b = %ld bytes\n", (long)((uintptr_t)c - (uintptr_t)b));
    free(a);
    free(b);
    free(c);
    return 0;
}
```

```text output-of="grow"
depth 2: 64 bytes below depth 1
depth 3: 64 bytes below depth 2
depth 4: 64 bytes below depth 3
b - a = 112 bytes
c - b = 112 bytes
```

**The stack.** Every call to `dive` gets a new frame below the previous one, so each new `local` sits at a lower address. That is what "the stack grows down" means. The distance is the size of one frame of `dive`: the local variables, a copy of the parameter, the saved return address, the caller's saved frame pointer and padding, because x86-64 keeps the stack aligned to 16 bytes at every call. The size depends on the compiler and its options. This build of `grow.c` with gcc used 64 bytes per frame, and the same source built with clang used 32. C itself says nothing about direction; downward stacks are a convention of the processor and its calling rules, shared by x86-64 and ARM64.

**Problem.** A simpler version of `dive`, with only `int local` and no `here`, printed the address of `local` at each depth. Depth 1 ended in `b0014` and depth 2 in `affe4` (the leading digits were equal). How large is one frame?

> [!SOLUTION] Show solution
>
> 1. Subtract in hexadecimal. The two addresses differ only in their last five digits:
>
>    $$
>    \mathtt{0xb0014} - \mathtt{0xaffe4} = \mathtt{0x30}.
>    $$
>
> 2. Convert to decimal: $\mathtt{0x30} = 3 \times 16 = 48$ bytes.
>
> 3. Depth 2 is 48 bytes below depth 1, so one frame of that `dive` is 48 bytes, a multiple of 16 as the alignment rule requires. Depths 3 and 4 continued in steps of 48.

**The heap.** Each block came at a higher address than the one before, so the heap grew up. But the blocks are 112 bytes apart, although each request was for 100. The C library's `malloc` on Linux keeps an 8-byte header just before every block, holding the block's size, so that `free(a)` can read the size at `a - 8` and knows how much memory to take back. It also keeps every block a multiple of 16 bytes, so that every address it returns is a multiple of 16 and can hold any type.

![A strip of heap memory, drawn without scale. Block a: an 8-byte header labelled "size", then 100 bytes of data starting at the address a ending in 6010, then 4 bytes of padding, 112 bytes in all. Block b starts with its own header, and its data begins at the address ending in 6080. A bracket under block a reads 112 bytes = 0x70, and below it: 8 + 100 = 108, rounded up to 112.](figures/malloc-chunks.svg)

*Figure 4. Three blocks of 100 bytes. Each takes a header and padding, so consecutive blocks are 112 bytes apart.*

$$
\begin{aligned}
8 + 100 &= 108,\\
\lceil 108 / 16 \rceil \times 16 &= 7 \times 16 = 112.
\end{aligned}
$$

So each block takes 112 bytes, of which 4 are padding, and in hexadecimal 112 is `0x70`. If `a` ends in `6010`, then `b` ends in `6080` and `c` in `60f0`. Consecutive requests usually come out in a row like this, but C does not promise it; once some blocks are freed, a new block can land in a gap between older ones. [Dynamic Memory in C](/dynamic-memory-in-c#malloc-free) covers `malloc` and `free` from the programmer's side.

**When they run out of room.** On Linux the main thread's stack is limited to 8 MB by default. A recursion with no base case adds frames until it crosses that limit, and the process gets a segmentation fault: a **stack overflow**. A large local array does the same in one step. A recursion 100,000 calls deep with a 1 KB local array in each frame needs about 100 MB of stack, and in a test it crashed while the same program at depth 1,000 ran fine. Large arrays belong on the heap; [Recursion in C](/recursion-in-c) discusses the recursive case.

<Quiz id="q8" />

> [!PROSES] Practice in Proses
> - [A process's address space](proses:topic/p02-layout) steps three small C programs one line at a time, so you see each call push a frame down and each `malloc` carve a block up.
> - [How deep the stack goes](proses:exercise/proc-x-frames) asks for the number of frames at the deepest point of a recursive call.

## Where every variable goes {#placement}

[Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#memory-layout) places each kind of C object in a region, and [its exercise](/you-cannot-get-it-everywhere-scopes#exercise) practises the rule. The table repeats the result with one more column: the permissions of the `/proc/self/maps` line that will contain the object.

| What | Region | Map permissions | Lifetime |
|---|---|---|---|
| machine instructions | text | `r-xp` | whole run |
| string literals, `const` globals | rodata | `r--p` | whole run |
| globals and statics with a nonzero value | data | `rw-p` | whole run |
| globals and statics with no value or `= 0` | bss | `rw-p` | whole run |
| local variables and parameters | stack | `rw-p` | until the function returns |
| memory from `malloc` | heap | `rw-p` | until `free` |

**Problem.** Suppose the `maps` program [above](#proc-maps) also contained the lines below. Say which line of its map would contain each of these: `limit`, the characters of `"ok"`, the array `name`, the 64 bytes that `q` points to, and the code of `strlen`.

```c id="maps-problem"
int limit = 3;
const char *msg = "ok";

void work(void) {
    char name[64];
    char *q = malloc(64);
```

> [!SOLUTION] Show solution
>
> 1. `limit` has a nonzero initial value, so it is in data, on the program's own `rw-p` line, the one that held `counter` in the run.
> 2. The characters of `"ok"` are a string literal in rodata, on the program's `r--p` line just after its `r-xp` line, where `"hi"` was.
> 3. `name` is an ordinary local array, so it is in `work`'s frame on the `[stack]` line, like `x`.
> 4. The 64 bytes from `malloc` are on the `[heap]` line. The pointer `q` itself is a local, on `[stack]`.
> 5. `strlen` is a C library function, so its code is on the `r-xp` line of `libc.so.6`, like `printf`.
>
> The pointer `msg` itself is the tricky case. Its initial value is an address, which is nonzero, so the pointer is in data on the `rw-p` line, while the characters it points to are in rodata.

> [!PROSES] Practice in Proses
> - [Where each thing lives](proses:exercise/proc-x-where) asks you to place a global, a local, a `malloc` block and the code in text, data, heap or stack.
> - [A program and its address space](proses:lesson/proc-space) is a seven-minute lesson that ties the regions to the picture above.

## Where processes come from {#process-tree}

Apart from the first few, every process is created by another process, its **parent**, and the new process is the parent's **child**. When Linux boots, the kernel creates two processes itself. PID 1, on most current distributions `systemd`, is the root of every user process. PID 2, `kthreadd`, is the parent of the kernel's own threads, which `ps -ef` lists with their names in brackets, such as `[kworker/0:1]`. PID 0 is the idle task, which runs when nothing else can, and it is never listed. `systemd` starts the services, among them a `login` program that asks for your name and password on a console and `sshd`, which accepts logins over the network. When you log in, the login program starts a shell such as `bash` for you, and when you type `./hello` in that shell, the shell creates a new process to run your program.

![A tree of processes. At the root, systemd with PID 1. Its children: login (PID 700) and sshd (PID 600). Under login, bash (PID 1201), and under that bash, hello (PID 1250). Under sshd, a per-connection sshd (PID 1190) and under it a second bash (PID 1202).](figures/process-tree.svg)

*Figure 5. User processes form a tree with PID 1 at its root.*

Because each process has exactly one parent, the processes form a tree, and every user process descends from PID 1. The command `ps -ef` lists every process with its parent's PID in the `PPID` column, where PID 1 and PID 2 show a parent of 0, and `pstree` draws the tree. How a shell creates a child and loads a new program into it, with the calls `fork`, `exec` and `wait`, is the subject of [fork, exec, wait and Shell Plumbing](/processes-creating-processes#fork-exec-wait), which returns to [the process tree](/processes-creating-processes#process-tree) and to [orphans](/processes-creating-processes#zombies-orphans), children whose parent has exited.

A process does not run all the time from birth to exit. It waits for the CPU, waits for the disk, runs for a while and eventually terminates, and the operating system must save its CPU state each time it is paused. [The Life of a Process](/process-states-pcb-and-context-switch#five-states) follows those states and the process control block that records them.
