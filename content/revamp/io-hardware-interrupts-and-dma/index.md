---
title: "I/O Hardware: Ports, Polling, Interrupts and DMA"
slug: "io-hardware-interrupts-and-dma"
date: "2026-12-13"
updated: "2026-12-13"
description: "How the CPU talks to devices through buses, controllers and device registers, and how it learns that a device is done: polling, interrupts and DMA, followed through one NVMe read. The second half covers the interface applications see: block and character devices, ioctl, poll, and clocks and timers."
tags: [operating-systems, io, interrupts, dma, polling, pcie, nvme, device-drivers, timers]
series: "Operating Systems"
series_order: 42
teaches: [buses-controllers, io-ports-registers, application-io-interface]
mentions: [polling, interrupts, vectored-interrupts, interrupt-chaining, nonmaskable-interrupt, msi-x, dma-cycle-stealing-burst, scatter-gather-dma, memory-mapped-vs-port-mapped-io, nvme-queues, block-devices, character-devices, ioctl, poll-select, sockets, programmable-interval-timer, timer-slack, iommu, timer-interrupt, page-fault, device-driver]
prerequisites: [why-os, storage, memory-mapped-files-and-kernel-memory]
merged_from: []
---

A keyboard delivers a few bytes per second and an NVMe SSD several gigabytes per second, yet the operating system handles both with the same few hardware ideas: a way to connect a device, registers through which the CPU talks to it, and three ways to move data and learn that the device has finished: polling, interrupts and direct memory access (DMA), in which the controller copies data to and from memory by itself. This chapter follows them from a single register bit up to a real NVMe read, and then turns to the interface that applications see.

**Prerequisites:** [What an operating system does](/why-os) for the timer interrupt and kernel mode, [Mass storage](/storage) for disks and SSDs, and [memory-mapped I/O](/memory-mapped-files-and-kernel-memory#mmio) for device registers at physical addresses.

## Ports, buses and controllers {#ports-buses-controllers}

A device connects to the computer at a **port**, such as a serial port or a USB socket. When several devices share one set of wires, the connection is a **bus**: the wires together with a protocol that says which messages may be sent and when. Devices can also form a **daisy chain**, in which device A plugs into B, B into C, and C into the computer; the chain behaves like a bus.

A **controller** is the electronics that operates a port, a bus or a device. A serial-port controller is a single chip on the motherboard. A SAS disk needs a separate host bus adapter, a circuit board with its own processor and memory that speaks the SAS protocol. Most disks and [SSDs](/storage#ftl) also contain a controller of their own, which handles details such as [bad-sector mapping](/disk-management-swap-space-and-raid#bad-blocks) and caching.

![A block diagram of a PC. At the top, the CPU with its cache connects to a memory controller, which connects to main memory. Below them runs the PCIe bus. On the PCIe bus sit a graphics controller driving a monitor, an NVMe SSD, a SATA or SAS controller with two disks behind it, and an expansion bus interface. Behind the expansion bus interface a slower expansion bus connects the keyboard and the USB ports.](figures/pc-bus.svg)

*Figure 1. A typical PC bus structure. Fast devices sit on PCIe, and slow devices sit behind an interface on a slower bus.*

In Figure 1 the CPU reaches memory through the memory controller, and the fast devices sit on the **PCIe** bus.

### PCI Express lanes and links {#pcie}

PCI Express sends data over **lanes**. A lane has two pairs of wires, one for each direction, so data flows both ways at once (full duplex). Lanes are grouped into a **link**: a link with 4 lanes is called x4, links have from 1 to 32 lanes, and graphics cards normally use x16.

Each PCIe generation roughly doubles the data rate of a lane. Generation 2 runs at 5 gigatransfers per second (GT/s), generation 3 at 8 GT/s and generation 4 at 16 GT/s, where one transfer is one bit on one lane. Generations 3 to 5 send every 128 data bits with 2 extra bits that let the receiver find the start of each block, so 128 of every 130 bits carry data. Generation 2 used 10 bits for every 8, which is why 8 GT/s still doubled the data rate.

**Problem.** What is the most a Gen 4 x4 link, the usual link of an NVMe SSD, can carry in each direction?

> [!SOLUTION] Show solution
>
> 1. Multiply the transfer rate by the number of lanes and keep the data fraction:
>
>    $$
>    16 \times 4 \times \tfrac{128}{130} \approx 63.0\ \text{Gbit/s}.
>    $$
>
> 2. Divide by 8 bits per byte:
>
>    $$
>    \tfrac{63.0}{8} \approx 7.88\ \text{GB/s}.
>    $$
>
> 3. That is 7.88 GB/s in each direction at once. A Gen 3 x4 link carries half as much, 3.94 GB/s. When the two ends support different generations, the link runs at the speed both support.

Every PCI device has an address of the form domain:bus:device.function, such as `0000:02:00.0`. The domain is usually 0000, the bus ranges from 0 to 255, the device from 0 to 31 and the function from 0 to 7, since one card can offer several functions. Bus 00 is the root bus, on which the host bridge and built-in controllers such as USB and SATA appear. A **bridge** connects one bus to another: a bridge at 01.1 on bus 00 opens bus 02, and the SSD on that bus at device 00, function 0 has the address `0000:02:00.0`. On Intel desktops some bridges belong to the CPU's own PCIe lanes, while others belong to the **chipset**, a support chip on the motherboard with its own link to the CPU, behind which sit the slower devices and extra lanes.

<Quiz id="q1" />

## Device registers: I/O ports and memory-mapped I/O {#registers}

The CPU never touches a device directly. It reads and writes a few registers of the controller, each 1 to 4 bytes wide:

- **data-in**, which the host reads to get input;
- **data-out**, which the host writes to send output;
- **status**, whose bits the host reads to learn whether a command has finished, a byte is ready or an error occurred;
- **control**, which the host writes to start a command or change the device's mode.

Some controllers also contain a FIFO (first in, first out) buffer that holds several bytes in arrival order, so that a short burst is not lost when the host is slow to read.

There are two ways to reach these registers. With **I/O instructions**, x86 CPUs use the instructions `in` and `out`, which take a port number in a separate I/O address space. The traditional PC assignments are still in use: the DMA controller from port 0x00, the interrupt controller at 0x20 and 0x21, the timer at 0x40 to 0x43, the keyboard controller at 0x60 and 0x64, and the first serial port at 0x3F8 to 0x3FF. With **memory-mapped I/O**, the registers get ordinary physical addresses and the CPU uses ordinary loads and stores, as the chapter on [memory-mapped files](/memory-mapped-files-and-kernel-memory#mmio) showed for the register range of an NVMe controller. Memory-mapped I/O suits devices with many registers or memory of their own, such as a graphics card.

> [!DEEPER] Going deeper: what the two schemes cost
>
> - **Protection.** Both schemes are kernel-only. Port instructions are privileged unless the kernel grants specific ports, and memory-mapped registers are protected by page tables like any physical memory.
> - **Caching.** Memory-mapped registers must be mapped uncached, or a polling loop would keep reading a stale cached copy of the status register.
> - **Address space.** The x86 port space has only 65,536 ports and needs special instructions, so modern devices such as NVMe controllers are memory-mapped only.
> - **In xv6.** The teaching kernel xv6 runs on RISC-V, which has no port space at all. Its [memory map](xv6:concept/memory-mapped-vs-port-mapped-io) places the serial port's registers and the virtual disk's registers at fixed physical addresses, and the kernel reads and writes them with ordinary loads and stores.
>
> The hardware side of this comparison is covered in [Memory and I/O around the processor](/memory-and-io-around-the-processor#mmio-vs-pmio).

## Polling: the busy-bit handshake {#polling}

The simplest way to coordinate the host and a controller is a **handshake** on two bits. The controller's status register has a **busy** bit, which is 1 while the controller is working, and an **error** bit. The command register has a **write** bit and a **command-ready** bit. To send the byte H, the host and the controller take these steps:

1. The host reads the busy bit again and again until it is 0.
2. The host sets the write bit in the command register and puts H in the data-out register.
3. The host sets the command-ready bit. The host's part is done.
4. The controller notices command-ready and sets busy.
5. The controller reads the command register, sees a write, takes H from data-out and sends it to the device.
6. The controller clears command-ready, clears the error bit to report success, and clears busy.

The host waited only in step 1, in a loop that reads, tests and branches. This is **busy waiting**, or **polling**. One poll takes three instructions:

```text
loop: load r1, STATUS    ; read the status register
      and  r1, BUSY      ; keep only the busy bit
      bnz  loop          ; still busy: read again
```

The `and` isolates the busy bit. Here busy is bit 0 and error is bit 1, so the mask BUSY is 0000 0001. If the status is 0000 0011 (busy and error both 1), the AND gives 0000 0001, which is not zero, and the branch jumps back. When the controller clears busy, the status is 0000 0010, the AND gives 0, and the loop ends.

For a fast device the loop runs only a few times and polling is the cheapest method. For a slow device the CPU wastes millions of iterations, while polling only now and then can lose data when a serial port's small FIFO overflows. The alternative is for the controller to tell the CPU, which is an interrupt. The processor side of polling is covered in [Memory and I/O around the processor](/memory-and-io-around-the-processor#polling).

> [!DEEPER] Going deeper: polling in xv6
>
> The teaching kernel xv6 polls in one place. [uartputc_sync()](xv6:kernel/uart.c#uartputc_sync) reads the serial port's line-status register in an empty loop until its transmit-holding-empty bit is set, and only then writes the byte, which is the loop of this section with the busy bit turned around into a ready bit. The kernel's own messages and the echo of typed characters go out this way. Ordinary writes by programs to the console do not: they sleep and let the serial port's interrupt wake them, as the next section describes.

> [!PROSES] Practice in Proses
> - [Device registers, bit by bit](proses:topic/io-registers) steps a message through the registers.
> - [Polling: the CPU waits on the status register](proses:topic/io-polling) shows the status reads piling up.
> - [Counting the status reads](proses:exercise/ios-x-poll-reads) asks how many reads one transfer takes.

<Quiz id="q2" />

## Interrupts {#interrupts}

The CPU has an **interrupt-request line** that it checks after every instruction. Figure 2 shows one complete interrupt cycle.

![A timeline with two columns, the CPU on the left and the controller on the right, and time running downwards. The driver writes a command into the controller's registers and the CPU goes on running another program, checking the interrupt-request line after each instruction, while the controller performs the I/O. Five labelled stages follow. Raise: the I/O finishes or fails and the controller signals the line. Catch: the CPU finishes the current instruction and saves the program counter and flags. Dispatch: the interrupt number indexes the vector table and leads directly to the handler. Handle: the handler takes the data, wakes the waiting process and tells the controller to drop the interrupt. Return: the saved state is restored and the program continues where it stopped.](figures/interrupt-cycle.svg)

*Figure 2. One interrupt cycle. The CPU does other work until the controller raises the interrupt.*

1. **Raise.** While the CPU runs another program, the I/O finishes or fails and the controller signals the line.
2. **Catch.** The CPU completes its current instruction, notices the line and saves the program counter and flags.
3. **Dispatch.** The interrupt's number, its **vector**, indexes a table of handler addresses, so no device has to be polled.
4. **Handle.** The handler collects the data, wakes the waiting process and tells the controller to withdraw the interrupt.
5. **Return.** The saved state is restored and the program continues, unaware of the interruption.

The CPU enters kernel mode on the way in, as for the [timer interrupt](/why-os#timer-interrupt); the handler is kernel code.

### What the interrupt hardware provides {#interrupt-features}

A modern operating system needs four things from the interrupt hardware:

- a way to **defer** interrupts while the kernel does critical work;
- **dispatch** to the right handler without polling every device;
- **priority levels**, so that urgent interrupts can preempt less urgent ones;
- a way for an instruction to get the kernel's attention, an **exception** or **trap**, as in a page fault, a division by zero or a [system call](/system-calls#entry).

Most CPUs have two interrupt-request lines. The **nonmaskable** line is reserved for events such as unrecoverable memory errors. The **maskable** line carries device interrupts, and the CPU can switch it off during critical code. The CPU and an **interrupt controller** chip (the APIC on x86 PCs) provide these features together.

### The vector table and interrupt chaining {#vector-table}

On x86 the **interrupt vector table** has 256 entries, each giving the address of a handler. Vectors 0 to 31 are reserved for exceptions and the nonmaskable interrupt, which cannot be masked; vectors 32 to 255 are available for maskable interrupts, mostly from devices. Exceptions use the same table: division by zero is vector 0 and a page fault is vector 14.

Suppose a network card raises its line and the interrupt controller delivers vector 41. The CPU does not search for 41; it computes the entry's address. In 64-bit mode an entry is 16 bytes, so entry 41 sits at the table's base plus

$$
41 \times 16 = 656 \text{ bytes}.
$$

A machine can have more devices than vectors. Then each entry points to a list of handlers, which is called **interrupt chaining**. On an interrupt at entry 41, the disk handler finds that its controller did not interrupt; the network handler finds that its controller did and services it. Chaining is a compromise between a huge table and one search over every device. The hardware side of vectored interrupts is covered in [Memory and I/O around the processor](/memory-and-io-around-the-processor#vectored).

### Priority levels {#interrupt-priority}

Suppose a program is running when a disk interrupt arrives. The disk handler runs, and while it runs, interrupts at the disk's level and below are masked. A timer interrupt arrives, at a higher level: it preempts the disk handler, runs, and the disk handler resumes where it stopped. A keyboard interrupt then arrives at a lower level. It is held, without being lost, and its handler runs after the disk handler finishes. Only then does the program continue. Whatever the levels, higher ones cut in and lower ones wait.

> [!DEEPER] Going deeper: short handlers, deferred work and interrupt storms
>
> - **Two halves.** A handler runs with some interrupts masked, so it must be short. Kernels split the work: the first-level handler acknowledges the device and queues the work, and a second-level part (softirqs, tasklets and threaded handlers in Linux) does the rest with interrupts enabled.
> - **Storms.** A device that interrupts faster than the CPU can handle the interrupts leaves no time for useful work, a condition called receive livelock in networking. Network drivers in Linux (NAPI) therefore switch from interrupts to polling when traffic is heavy and back when it is light.
> - **Coalescing.** Many controllers can wait until several operations have completed, or a short time has passed, before raising one interrupt.
> - **Latency.** The time from the device's signal to the first instruction of the handler is the interrupt latency, which matters most in [real-time systems](/real-time-scheduling#interrupt-latency).
>
> xv6 on RISC-V has no table of vectors: every interrupt enters one trap routine, and [devintr()](xv6:kernel/trap.c#devintr) sorts it out in software. It reads the cause; for a device interrupt it asks the interrupt controller which device raised it ([plic_claim()](xv6:kernel/plic.c#plic_claim)), calls [uartintr()](xv6:kernel/uart.c#uartintr) or [virtio_disk_intr()](xv6:kernel/virtio_disk.c#virtio_disk_intr), and finally tells the controller that the device may interrupt again ([plic_complete()](xv6:kernel/plic.c#plic_complete)). The timer interrupt is told apart by its cause and goes to [clockintr()](xv6:kernel/trap.c#clockintr).

<Quiz id="q3" />

## Polling or interrupts: a worked comparison {#poll-vs-interrupt}

Which method wins depends on how busy the device is.

**Problem.** A 2 GHz CPU executes $2 \times 10^9$ cycles per second. When busy, a device delivers 8 MB/s (1 MB = $10^6$ bytes) in 8-byte words. The device is busy 10% of the time, and nobody knows when. One poll costs 250 cycles and one interrupt 750 cycles. What fraction of the CPU does each method use, and at what busy fraction do they cost the same?

> [!SOLUTION] Show solution
>
> 1. While busy, the device delivers
>
>    $$
>    \tfrac{8 \times 10^6}{8} = 10^6 \text{ words/s}.
>    $$
>
> 2. Polling cannot know when the next word will arrive, so it must poll $10^6$ times per second whether the device is busy or idle:
>
>    $$
>    \begin{aligned}
>    10^6 \times 250 &= 2.5 \times 10^8 \text{ cycles/s}\\
>    &= 12.5\% \text{ of the CPU}.
>    \end{aligned}
>    $$
>
> 3. An interrupt occurs only for a word that actually arrives, 10% of $10^6$, which is $10^5$ per second:
>
>    $$
>    \begin{aligned}
>    10^5 \times 750 &= 7.5 \times 10^7 \text{ cycles/s}\\
>    &= 3.75\% \text{ of the CPU}.
>    \end{aligned}
>    $$
>
> 4. The cost of interrupts grows with the busy fraction $b$, reaching 37.5% when the device is always busy, while polling stays at 12.5%. They are equal when
>
>    $$
>    b \times 750 = 250, \quad b = \tfrac{1}{3}.
>    $$
>
> 5. Interrupts win here. A device busy more than a third of the time is cheaper to poll.

The trap is to count polls only while the device is busy, which gives 1.25%. The CPU cannot know when data will come, so it must keep polling through the idle 90% as well.

![A graph of CPU share against the fraction of time the device is busy, from 0 to 1. Polling is a horizontal line at 12.5 percent. Interrupts are a straight line from 0 percent at 0 to 37.5 percent at 1. The lines cross at a busy fraction of one third. At a busy fraction of 0.1, the polling line is at 12.5 percent and the interrupt line at 3.75 percent.](figures/poll-vs-interrupt.svg)

*Figure 3. CPU share of polling and interrupts against the busy fraction. Below one third interrupts are cheaper, above it polling is.*

Proses models one transfer, unit by unit, with the CPU spinning on the status register while each unit is in progress, so polling costs about the device's time plus one poll. At 0.5 µs a poll and 4 µs an interrupt, interrupts win once the device takes more than 3.5 µs a unit.

<ProsesReplay input="verify/proses/crossover.json" label="Replay the polling and interrupt crossover in Proses" />

> [!PROSES] Practice in Proses
> - [Polling, interrupts and DMA compared](proses:topic/io-xfer-compare) sweeps the device's speed.
> - [When do interrupts pay?](proses:exercise/ios-x-crossover) asks which device speeds favour interrupts.

<Quiz id="q4" />

## NVMe: queues, doorbells and per-CPU interrupts {#nvme}

An NVMe SSD shows how modern hardware combines these ideas. The driver and the controller share **queue pairs** in host memory. The driver puts commands in a **submission queue** (SQ), and the controller puts results in a **completion queue** (CQ). Both are rings: after the last slot comes slot 0 again.

![Host memory holds a submission queue and a completion queue, each a ring of 8 slots numbered 0 to 7. The submission queue has a new read command in slot 3 and its tail pointer at slot 4. The NVMe controller below has two doorbell registers. Step 1, in the legend, is the driver writing the command into slot 3; arrows show: 2, the driver writes 4 to the SQ tail doorbell; 3, the controller fetches the command by DMA and performs the read; 4, the controller writes a completion entry into the completion queue by DMA and sends the queue's interrupt; 5, the handler reads the completion and writes the new head to the CQ head doorbell.](figures/nvme-queues.svg)

*Figure 4. One command through an NVMe queue pair. The doorbells are memory-mapped registers in the controller.*

1. The driver writes a 64-byte read command, holding the disk block, the length and the address of the buffer, into the slot at the tail, slot 3, and moves the tail to 4.
2. The controller does not yet know about it, so the driver writes 4 into the controller's **SQ tail doorbell** register. This is a single memory-mapped store meaning "new commands up to slot 4".
3. The controller fetches the command by [DMA](#dma), reading host memory itself without the CPU, and performs the read.
4. It writes a completion entry into the CQ, again by DMA, and sends that queue's interrupt.
5. The interrupt handler reads the completion and writes the new head into the **CQ head doorbell**, which tells the controller that the slot may be reused.

Queue pair 0 is the **admin queue**, used for commands that manage the controller, such as creating queues. Linux gives every CPU its own I/O queue pair with its own interrupt, so CPUs do not compete for a queue: the driver still takes a per-queue lock to submit, but another CPU almost never holds it. A controller that offers fewer queues than there are CPUs makes several CPUs share one, and they then contend for its lock.

NVMe interrupts travel as **MSI-X** messages (message-signalled interrupts, extended): the device does not pull a wire but writes a small message over PCIe to an address that the interrupt controller watches. Each message is a single event, which is why Linux lists these interrupts as *edge* interrupts.

> [!REALRUN] On a real machine
>
> A desktop PC with a 32-thread Intel CPU and three NVMe SSDs shows this PCI tree (filtered, lines cut at 76 characters). The Kingston SSD sits on bus 02 behind bridge 01.1, one of the CPU's own links; the other two SSDs sit behind the chipset bridges 1b.4 and 1d.4.
>
> ```text
> -[0000:00]-+-00.0  Intel Corporation Raptor Lake-S Host Bridge/DRAM Controll
>            +-01.0-[01]--+-00.0  NVIDIA Corporation GA102 [GeForce RTX 3080 1
>            +-01.1-[02]----00.0  Kingston Technology Company, Inc. KC3000/FUR
>            +-14.0  Intel Corporation Raptor Lake USB 3.2 Gen 2x2 (20 Gb/s) X
>            +-17.0  Intel Corporation Raptor Lake SATA AHCI Controller
>            +-1b.4-[04]----00.0  ADATA Technology Co., Ltd. XPG GAMMIXS1 1L,
>            +-1c.4-[07]--+-00.0  NVIDIA Corporation GA106 [GeForce RTX 3060 L
>            +-1d.4-[09]----00.0  Phison Electronics Corporation E18 PCIe4 NVM
> ```
>
> The Kingston and Phison links run at 16 GT/s with width 4 (Gen 4 x4, up to 7.88 GB/s) and the XPG link at 8 GT/s (Gen 3, 3.94 GB/s). Each Gen 4 controller has 33 interrupt lines, one admin queue and 32 I/O queues for 32 CPUs; the XPG has 9, so 4 CPUs share each of its queues. The Kingston queue that serves CPU 3, delivered to CPU 3:
>
> ```text
> 181: PCI-MSIX-0000:02:00.0 16-edge nvme0q16
> ```
>
> A C program pinned to CPU 3 made random 4 KiB reads from a file on that SSD, bypassing the page cache, and counted CPU 3's NVMe interrupts, first one read at a time and then 32 submitted and awaited together:
>
> ```text
> depth  1:  20000 reads,  20000 NVMe interrupts on CPU 3, 1.00 reads per interrupt
> depth 32:  64000 reads,  63656 NVMe interrupts on CPU 3, 1.01 reads per interrupt
> ```
>
> Every read raised one interrupt on the CPU that asked for it, even in batches of 32, because the SSD finishes them at slightly different times. When the fio benchmark kept 32 reads in flight continuously through io_uring for 5 seconds, 1,594,288 reads raised 531,038 interrupts, about 3 reads per interrupt: completions arrived so close together that each handler run found several in the completion queue.

<details><summary>Full program</summary>

```c title="irqcount.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/aio_abi.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#define BS 4096
#define CPU 3
#define MAXD 64

static long nvme_irqs(void)  /* sum CPU 3's column over the NVMe lines */
{
    FILE *f = fopen("/proc/interrupts", "r");
    char line[8192];
    long sum = 0;
    if (!f || !fgets(line, sizeof line, f)) return -1;   /* header */
    while (fgets(line, sizeof line, f)) {
        char *p = strchr(line, ':');
        if (!strstr(line, "nvme") || !p) continue;
        p++;
        for (int c = 0; c <= CPU; c++) {
            long v = strtol(p, &p, 10);
            if (c == CPU) sum += v;
        }
    }
    fclose(f);
    return sum;
}

static unsigned seed = 12345;
static long nblocks;

static off_t random_offset(void)
{
    seed = seed * 1103515245u + 12345u;
    return (off_t)((seed >> 4) % (unsigned long)nblocks) * BS;
}

/* depth 1: one pread at a time. depth d > 1: d reads submitted in one
   io_submit call (Linux native AIO), then wait for all d to complete. */
static int run(int fd, long reads, int depth, char *buf)
{
    if (depth == 1) {
        for (long i = 0; i < reads; i++)
            if (pread(fd, buf, BS, random_offset()) != BS) return -1;
        return 0;
    }
    aio_context_t ctx = 0;
    struct iocb cb[MAXD], *cbp[MAXD];
    struct io_event ev[MAXD];
    if (syscall(SYS_io_setup, depth, &ctx) != 0) return -1;
    for (long done = 0; done < reads; done += depth) {
        for (int i = 0; i < depth; i++) {
            memset(&cb[i], 0, sizeof cb[i]);
            cb[i].aio_fildes = (unsigned)fd;
            cb[i].aio_lio_opcode = IOCB_CMD_PREAD;
            cb[i].aio_buf = (unsigned long)(buf + (size_t)i * BS);
            cb[i].aio_nbytes = BS;
            cb[i].aio_offset = random_offset();
            cbp[i] = &cb[i];
        }
        if (syscall(SYS_io_submit, ctx, depth, cbp) != depth) return -1;
        if (syscall(SYS_io_getevents, ctx, depth, depth, ev, NULL) != depth) return -1;
    }
    syscall(SYS_io_destroy, ctx);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 4) { fprintf(stderr, "usage: irqcount FILE READS DEPTH\n"); return 2; }
    long reads = atol(argv[2]);
    int depth = atoi(argv[3]);
    if (depth < 1 || depth > MAXD || reads % depth != 0) return 2;
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(CPU, &set);
    if (sched_setaffinity(0, sizeof set, &set) != 0) { perror("affinity"); return 1; }
    int fd = open(argv[1], O_RDONLY | O_DIRECT);   /* bypass the page cache */
    struct stat st;
    char *buf;
    if (fd < 0 || fstat(fd, &st) != 0) { perror(argv[1]); return 1; }
    if (posix_memalign((void **)&buf, BS, (size_t)MAXD * BS) != 0) return 1;
    nblocks = st.st_size / BS;
    long before = nvme_irqs();
    if (run(fd, reads, depth, buf) != 0) { perror("read"); return 1; }
    long irqs = nvme_irqs() - before;
    printf("depth %2d: %6ld reads, %6ld NVMe interrupts on CPU %d, %.2f reads per interrupt\n",
           depth, reads, irqs, CPU, irqs > 0 ? (double)reads / irqs : 0.0);
    free(buf);
    return 0;
}
```

</details>

What about polling? The Linux NVMe driver can reserve **poll queues**, which have no interrupt at all: a program asks for [polled I/O](/the-kernel-io-subsystem#io-uring) and the CPU spins on the completion queue. The machine above reserves 0, so every completion arrives by interrupt. As the worked comparison showed, polling pays for a device that is almost always busy.

<Quiz id="q5" />

## Direct memory access {#dma}

In the handshake the CPU moved every byte itself, which is **programmed I/O** (PIO). It suits a keyboard but wastes the CPU on a disk. A **direct memory access** (DMA) controller moves the data between the device and memory on its own; the CPU only sets up the transfer and handles one notification at the end.

To start a transfer, the driver writes a **DMA command block** in memory, holding the source, the destination and the byte count, and gives its address to the DMA engine. Suppose the source is device block 5000, the destination is physical address 0x10000 and the count is 8192 bytes. The engine moves the bytes and decrements the count, and when the count reaches 0 it raises a single interrupt for all 8192 bytes.

That works when the buffer is one piece of physical memory, but a process's buffer is contiguous only in virtual memory; its pages can lie anywhere. **Scatter-gather** DMA handles this with a list of (address, length) pieces, for example one piece of 4096 bytes and two of 2048. One command carries the whole list: the device sends its 8192 bytes in one run, the engine scatters them over the three pieces, and there is still only one interrupt.

A device that can start transfers on the bus by itself is a **bus master**. Fast devices such as NVMe SSDs are bus masters with a DMA engine built into their controller.

### A DMA transfer step by step {#dma-steps}

![A CPU with its cache, main memory holding a buffer at address X, a DMA controller and a disk controller with its disk, all on one memory bus. Numbered steps: 1, the device driver is told to read disk data into buffer X; 2, the driver tells the disk controller to transfer 4 words to address X, and the CPU goes on with other work; 3, the disk controller starts DMA by raising the DMA-request line; 4, the DMA controller takes the bus and answers on the DMA-acknowledge line; 5, the words go into X one bus cycle at a time while the count falls 3, 2, 1, 0, and each word takes a bus cycle away from the CPU; 6, when the count reaches 0 the DMA controller interrupts the CPU.](figures/dma-steps.svg)

*Figure 5. A DMA transfer of 4 words. The CPU gives one command and takes one interrupt, and never touches the words.*

In Figure 5 the driver gives the disk controller the buffer address X and a count of 4 words and turns to other work. The disk controller raises the **DMA-request** line, and the DMA controller takes the memory bus and answers on **DMA-acknowledge**. Each word then goes into X while the count falls to 3, 2, 1 and 0. Every word takes one bus cycle that the CPU could have used, which is called **cycle stealing**; the CPU keeps running from its cache and stalls only when it needs main memory during a stolen cycle. At count 0 the DMA controller interrupts the CPU once for the whole transfer. Bus arbitration, and cycle stealing versus burst mode, are covered in [Memory and I/O around the processor](/memory-and-io-around-the-processor#dma).

Some systems give DMA engines physical addresses; others translate a device's addresses as the MMU translates a process's. Classic systems called this direct virtual memory access (DVMA); today's PCs have an **IOMMU**. Translation lets a scatter-gather buffer look contiguous to the device, and it confines each device to the memory the kernel has mapped for it, which blocks a faulty or malicious device from writing anywhere. Because device registers and memory are themselves memory-mapped, one bus master can also write directly into another device, a peer-to-peer transfer that bypasses main memory. In every case the kernel decides which memory a device may reach. Usually it programs DMA itself; user-space drivers, such as those that run NVMe SSDs or network cards without a kernel driver, may program it only after the kernel has confined the device with the IOMMU, since a device that can write any physical address can overwrite the kernel.

<Quiz id="q6" />

### DMA cost: a worked example {#dma-cost}

**Problem.** Take the CPU and the device of the polling comparison, but now the device is always busy. DMA moves blocks of 8 KB, here 8000 bytes. Setting up one transfer costs 2000 cycles and the interrupt at the end of each block 750 cycles. The memory bus performs $2 \times 10^8$ word transfers per second. What fraction of the CPU does DMA use, how does that compare with polling and with one interrupt per word, and what fraction of bus cycles is stolen?

> [!SOLUTION] Show solution
>
> 1. The device delivers $8 \times 10^6$ bytes per second, so there are
>
>    $$
>    \tfrac{8 \times 10^6}{8000} = 1000 \text{ blocks/s}.
>    $$
>
> 2. Each block costs $2000 + 750 = 2750$ cycles, so DMA uses, in cycles per second and then as a share of the CPU,
>
>    $$
>    \begin{aligned}
>    1000 \times 2750 &= 2.75 \times 10^6\\
>    &= 0.1375\%.
>    \end{aligned}
>    $$
>
> 3. For an always-busy device, one interrupt per word costs 37.5% and polling 12.5%. DMA is about 270 times cheaper than interrupts per word and about 90 times cheaper than polling:
>
>    $$
>    \begin{aligned}
>    \tfrac{7.5 \times 10^8}{2.75 \times 10^6} &\approx 273,\\
>    \tfrac{2.5 \times 10^8}{2.75 \times 10^6} &\approx 91.
>    \end{aligned}
>    $$
>
> 4. The words still cross the bus, $10^6$ of them per second, so the stolen share of bus cycles is
>
>    $$
>    \tfrac{10^6}{2 \times 10^8} = 0.5\%.
>    $$
>
> 5. The CPU's share is 0.1375% and the bus's 0.5%. One interrupt now covers 1000 words.

Two traps are common. Charging an interrupt per word under DMA gives 37.6%, but the interrupt comes only at count 0. Treating DMA as free ignores the setup, the interrupt and the stolen bus cycles, which are small but real.

### One NVMe read, from doorbell to interrupt {#nvme-read}

A single NVMe read combines the mechanisms of this chapter: memory-mapped I/O starts it with one doorbell store, DMA carries the command, the data and the completion, and an interrupt ends it. For a read issued on CPU 3 that interrupt is queue 16's MSI-X message to CPU 3, the counter that rose in the experiment above.

> [!DEEPER] Going deeper: a DMA queue in xv6
>
> The teaching kernel xv6 reads its virtual disk through a queue much like NVMe's, in miniature. [virtio_disk_rw()](xv6:kernel/virtio_disk.c#virtio_disk_rw) describes one block with three chained descriptors in memory: a request header, the buffer, and a one-byte status that the device fills in. It adds the chain to the ring of available requests and then writes to a memory-mapped notify register, the counterpart of the NVMe doorbell. The device reads the descriptors and puts the block into the buffer by DMA while the caller sleeps, and [virtio_disk_intr()](xv6:kernel/virtio_disk.c#virtio_disk_intr) runs at the end, acknowledges the device and wakes the caller.

> [!PROSES] Practice in Proses
> - [DMA: the data goes straight to memory](proses:topic/io-dma) shows the set-up and the one interrupt.
> - [DMA in blocks](proses:exercise/ios-x-dma-blocks) counts interrupts for different block sizes.
> - [The CPU's share with DMA](proses:exercise/ios-x-dma-busy) computes the share, as above.

## The application I/O interface {#app-io-interface}

An application calls `open`, `read` and `write` and should not care whether the bytes come from an SSD, a keyboard or a network card. The kernel's **I/O subsystem** offers a few standard interfaces, one per kind of device, and each **device driver** hides its controller's peculiarities behind the interface of its kind. A new device needs only a new driver, one per operating system, since each has its own driver interface.

Devices differ in six ways:

| Aspect | Variation | Example |
|:--|:--|:--|
| Data-transfer mode | character or block | terminal; disk |
| Access method | sequential or random | modem; CD-ROM |
| Transfer schedule | synchronous or asynchronous | tape; keyboard |
| Sharing | dedicated or sharable | tape; keyboard |
| Speed | latency, seek time, transfer rate, delay between operations | |
| Direction | read only, write only, or both | CD-ROM; graphics controller; disk |

The operating system groups devices into a few kinds, each with one interface: block devices, character devices, memory-mapped file access, network sockets, and clocks and timers. For anything that does not fit, UNIX and Linux provide a back door, `ioctl` (I/O control).

### Block and character devices {#block-char}

A **block device**, such as a disk or an SSD, supports `read`, `write` and `seek` on fixed-size blocks, and any block can be reached directly. Programs such as databases that manage their own caching can bypass parts of the stack: **raw I/O** treats the disk as a plain array of blocks without a file system, and **direct I/O** (`O_DIRECT` on Linux) keeps the file but skips the [page cache](/the-kernel-io-subsystem#caching), the part of RAM in which the kernel keeps file pages. Both are still block I/O. A third access method [maps a file into memory](/memory-mapped-files-and-kernel-memory#mmap) and uses loads and stores, with pages brought in on demand.

A **character device**, such as a keyboard or a mouse, supports `get` and `put` of one character at a time. It is a stream with no seeking; libraries add line editing on top so that a program receives a whole line.

On UNIX, devices appear as files in `/dev`. The program below reports the type and the device numbers of a few of them, and then uses `ioctl` with the command `FIONREAD` to ask how many bytes are waiting in a pipe.

```c title="devinfo.c"
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

static void show(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0) { perror(path); return; }
    char type = S_ISBLK(st.st_mode) ? 'b' : S_ISCHR(st.st_mode) ? 'c' : '-';
    printf("%-15s %c %4u, %u\n", path, type,
           major(st.st_rdev), minor(st.st_rdev));
}

int main(void)
{
    show("/dev/null");      show("/dev/zero");
    show("/dev/nvme0");     show("/dev/nvme0n1");
    show("/dev/nvme0n1p1");
    int p[2], n = 0;
    if (pipe(p) != 0 || write(p[1], "hello", 5) != 5) return 1;
    if (ioctl(p[0], FIONREAD, &n) != 0) return 1; /* bytes waiting */
    printf("FIONREAD on a pipe: %d bytes waiting\n", n);
    return 0;
}
```

On a Linux machine with an NVMe SSD it prints:

```text output-of="devinfo"
/dev/null       c    1, 3
/dev/zero       c    1, 5
/dev/nvme0      c  240, 0
/dev/nvme0n1    b  259, 1
/dev/nvme0n1p1  b  259, 2
FIONREAD on a pipe: 5 bytes waiting
```

The letter is the type, `b` for block and `c` for character. The namespace `nvme0n1` and its partition are block devices, while `nvme0` is the NVMe controller itself, a character device that receives management commands. In place of a size, a device shows two numbers: the **major number** selects the driver and the **minor number** one device of that driver. Major 1 is the memory-device driver, whose minors 3 and 5 are `/dev/null` and `/dev/zero`, two devices with no hardware behind them. Major 259 (`blkext`) hands out numbers on demand, so the namespace and its partition are two devices of one driver. Block and character majors are separate tables: on Linux, character major 7 is the virtual-console driver and block major 7 the loop driver.

`ioctl(fd, command, argp)` passes a command number and a pointer to the driver behind a file descriptor, so an application can send any request the driver understands, such as `FIONREAD` above or a request for the size of a disk.

<Quiz id="q7" />

### Network devices and poll {#sockets-poll}

A network interface has no seeking, and data arrives when the other side sends it, so network I/O uses the **socket** interface: create a socket, connect it or listen on it, then send and receive. With `select` or `poll` the program hands the kernel a set of descriptors and learns which have data to read or room to write, so one thread can serve many sockets. The same calls work on pipes and FIFOs; [interprocess communication](/interprocess-communication#pipes-fifos) covers pipes and [sockets](/interprocess-communication#sockets).

Each open file has a **wait queue**, a list of threads sleeping on it. `poll` puts the calling thread on the wait queue of every descriptor in its set and sleeps, burning no CPU, until the first ready descriptor wakes it. `poll` reports readiness only; the thread must still call `read` to get the data.

The program describes each descriptor with a `struct pollfd` holding three fields. It fills in `fd` and `events`, the conditions it is waiting for, and the kernel fills in `revents`, the conditions that occurred. Both are bit masks: on Linux, `POLLIN` (data to read) is 0x001, `POLLOUT` (room to write) 0x004 and `POLLHUP` (the other end closed) 0x010. `poll` returns the number of entries whose `revents` is not 0, 0 on a timeout, and -1 on an error.

Below, a child writes `B` into pipe B at 200 ms and `A` into pipe A at 500 ms, and the parent polls both, first with a 100 ms timeout and then with 1000 ms. After reading a pipe the parent sets its descriptor to -1, which `poll` ignores; otherwise the pipe would report `POLLHUP` once the child exits.

```c id="pollpipes-core"
    struct pollfd fds[2] = {{a[0], POLLIN, 0}, {b[0], POLLIN, 0}};
    int timeout = 100, left = 2;
    while (left > 0) {
        int n = poll(fds, 2, timeout);
        printf("%4ld ms  poll returned %d", elapsed_ms(), n);
        for (int i = 0; i < 2; i++) {
            char c;
            if ((fds[i].revents & POLLIN) && read(fds[i].fd, &c, 1) == 1) {
                printf("  pipe %c ready", c);
                fds[i].fd = -1;        /* poll skips negative descriptors */
                left--;
            }
        }
        printf("\n");
        timeout = 1000;
    }
```

<details><summary>Full program</summary>

```c title="pollpipes.c"
#define _POSIX_C_SOURCE 200809L
#include <poll.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static struct timespec t0;

static long elapsed_ms(void)    /* rounded to the nearest millisecond */
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return ((t.tv_sec - t0.tv_sec) * 1000000000L
            + (t.tv_nsec - t0.tv_nsec) + 500000) / 1000000;
}

static void sleep_ms(long ms)
{
    struct timespec d = {ms / 1000, (ms % 1000) * 1000000L};
    nanosleep(&d, NULL);
}

int main(void)
{
    int a[2], b[2];
    if (pipe(a) != 0 || pipe(b) != 0) return 1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    if (fork() == 0) {                 /* child: writes B at 200 ms, A at 500 ms */
        sleep_ms(200);
        if (write(b[1], "B", 1) != 1) return 1;
        sleep_ms(300);
        if (write(a[1], "A", 1) != 1) return 1;
        return 0;
    }
    close(a[1]);
    close(b[1]);
    struct pollfd fds[2] = {{a[0], POLLIN, 0}, {b[0], POLLIN, 0}};
    int timeout = 100, left = 2;
    while (left > 0) {
        int n = poll(fds, 2, timeout);
        printf("%4ld ms  poll returned %d", elapsed_ms(), n);
        for (int i = 0; i < 2; i++) {
            char c;
            if ((fds[i].revents & POLLIN) && read(fds[i].fd, &c, 1) == 1) {
                printf("  pipe %c ready", c);
                fds[i].fd = -1;        /* poll skips negative descriptors */
                left--;
            }
        }
        printf("\n");
        timeout = 1000;
    }
    return 0;
}
```

</details>

It prints:

```text output-of="pollpipes"
 100 ms  poll returned 0
 200 ms  poll returned 1  pipe B ready
 501 ms  poll returned 1  pipe A ready
```

The first call timed out; the second returned as soon as B was written, with `revents` equal to `POLLIN` for B and 0 for A.

## Clocks and timers {#clocks-timers}

Clocks and timers have three jobs: give the current time, give the elapsed time, and set a timer that triggers operation X at time T. The hardware for the third job is a **programmable interval timer**: the kernel loads a count, the timer counts down and raises an interrupt at 0, either once or periodically. The scheduler uses it to end a [time slice](/why-os#timer-interrupt), the I/O subsystem to flush dirty buffers to disk periodically, and the network code to give up on slow operations.

There are far more timer requests than hardware timers, so the kernel keeps the requests in a list sorted by expiry time and loads the hardware timer for the earliest; when it fires, the kernel serves that request and reloads the timer for the next. These are **virtual clocks**.

**Problem.** A machine has one countdown timer. At time 0, P1 asks for an alarm in 40 ms, P2 in 15 ms and P3 in 70 ms. At time 22, P4 asks for an alarm in 10 ms. When does each process get its signal, how many times is the timer loaded, and with which counts?

> [!SOLUTION] Show solution
>
> 1. Convert each delay into an absolute time: P1 at 40, P2 at 15, P3 at 70. The sorted list is 15, 40, 70, and the timer is loaded with $15 - 0 = 15$ (load 1).
> 2. At time 15 the timer fires and P2 gets its signal. The next entry is 40, so the count is $40 - 15 = 25$ (load 2). Loading 40 would be the mistake of putting an absolute time into a countdown timer.
> 3. At time 22, P4's request becomes $22 + 10 = 32$, which is now the earliest entry, while the timer is still counting towards 40. The timer is reloaded at once with $32 - 22 = 10$ (load 3).
> 4. At 32 P4 is signalled and the timer gets $40 - 32 = 8$ (load 4). At 40 P1 is signalled and the timer gets $70 - 40 = 30$ (load 5). At 70 P3 is signalled and the list is empty.
>
> | Time | Event | Load |
> |:--|:--|:--|
> | 0 | P1, P2, P3 ask; list 15, 40, 70 | 15 |
> | 15 | P2 signalled | 25 |
> | 22 | P4 asks; list 32, 40, 70 | 10 |
> | 32 | P4 signalled | 8 |
> | 40 | P1 signalled | 30 |
> | 70 | P3 signalled | none |
>
> 5. The order is P2, P4, P1, P3, with 4 interrupts and 5 loads. The count is always the earliest time in the list minus the current time, and a new request that becomes the earliest forces an immediate reload. Forgetting that reload would signal P4 at 40 together with P1, 8 ms late, after only 3 loads.

### Tick resolution and timer slack {#tick-resolution}

Older PCs had a hardware clock that ticked 18 to 60 times per second, very coarse for a CPU that runs millions of instructions per tick. A timer cannot fire between two ticks, so the tick length, together with the cost of managing virtual clocks, limits a timer's precision. A time of day kept by counting ticks also **drifts**: every tick that is missed or handled late loses that much time. Most computers therefore also have a high-resolution counter that only counts; it gives exact elapsed times but raises no interrupts. On x86 it is the time-stamp counter (TSC).

**Problem.** A timer interrupts every 4 ms, at 0, 4, 8, 12 and so on, and the kernel checks its timer list only at ticks, so a sleeping process wakes at the first tick at or after its due time. Process A asks at time 9 to sleep 10 ms, B at time 16 to sleep 4 ms, and C at time 17 to sleep 0.5 ms. When does each wake, and how late?

> [!SOLUTION] Show solution
>
> 1. A is due at $9 + 10 = 19$. That is not a tick, so A wakes at the next tick, 20, which is 1 ms late.
> 2. B is due at $16 + 4 = 20$, which is a tick, so B wakes on time.
> 3. C is due at $17 + 0.5 = 17.5$ and wakes at 20, 2.5 ms late: it asked for 0.5 ms and slept 3 ms.
> 4. All three wake at the same tick. The delay ranges from 0 to just under one tick, here under 4 ms, and it hurts short sleeps the most.

The tick rate of Linux is chosen when the kernel is built, from 100, 250, 300 and 1000 times per second. The desktop of the box below ticks 1000 times per second and uses the TSC as its clock source. Sleeps, however, use high-resolution timers programmed for the exact expiry, so the delay is in microseconds. The remaining delay is deliberate: by default Linux may postpone a wakeup by up to 50 µs, the **timer slack**, so that nearby wakeups can share one interrupt. A process can lower its slack with `prctl`.

> [!REALRUN] On a real machine
>
> A program pinned to one CPU asks for the resolution of three clocks and then sleeps 200 times for 1 ms with the default slack and again with a slack of 1 ns. On the same Linux desktop it printed:
>
> ```text
> CLOCK_REALTIME                  1 ns
> CLOCK_MONOTONIC                 1 ns
> CLOCK_MONOTONIC_COARSE    1000000 ns
> slack  50000 ns: late by min 5.5  avg 52.6  max 58.2 us
> slack      1 ns: late by min 1.1  avg 4.6  max 13.7 us
> ```
>
> `CLOCK_REALTIME` is the time of day, which can jump when the clock is set, and `CLOCK_MONOTONIC` counts from boot and never goes back; both read the TSC and report 1 ns. The coarse clock is a cheap variant updated only at ticks, so its resolution is one tick, 1 ms. With the default slack the sleeps woke about 50 µs late on average, and with a slack of 1 ns only a few microseconds late.

<details><summary>Full program</summary>

```c title="tres.c"
#define _GNU_SOURCE
#include <stdio.h>
#include <sys/prctl.h>
#include <time.h>

static void resolution(clockid_t id, const char *name)
{
    struct timespec r;
    clock_getres(id, &r);
    printf("%-24s %8ld ns\n", name, r.tv_sec * 1000000000L + r.tv_nsec);
}

static void lateness(void)          /* 200 sleeps of 1 ms: how late do they wake? */
{
    double sum = 0, lo = 1e9, hi = 0;
    for (int i = 0; i < 200; i++) {
        struct timespec a, b, d = {0, 1000000};
        clock_gettime(CLOCK_MONOTONIC, &a);
        nanosleep(&d, NULL);
        clock_gettime(CLOCK_MONOTONIC, &b);
        double us = (b.tv_sec - a.tv_sec) * 1e6
                    + (b.tv_nsec - a.tv_nsec) / 1e3 - 1000;
        sum += us;
        if (us < lo) lo = us;
        if (us > hi) hi = us;
    }
    printf("slack %6d ns: late by min %.1f  avg %.1f  max %.1f us\n",
           prctl(PR_GET_TIMERSLACK, 0, 0, 0, 0), lo, sum / 200, hi);
}

int main(void)
{
    resolution(CLOCK_REALTIME, "CLOCK_REALTIME");
    resolution(CLOCK_MONOTONIC, "CLOCK_MONOTONIC");
    resolution(CLOCK_MONOTONIC_COARSE, "CLOCK_MONOTONIC_COARSE");
    lateness();                                /* default timer slack */
    prctl(PR_SET_TIMERSLACK, 1UL, 0, 0, 0);    /* ask for 1 ns of slack */
    lateness();
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: the timer in xv6
>
> xv6 keeps no sorted list of timers. [clockintr()](xv6:kernel/trap.c#clockintr) counts one tick on one CPU, wakes every process sleeping on the tick counter, and loads the timer for the next interrupt a fixed interval ahead, about a tenth of a second on the emulated machine. A process that sleeps, as in [sys_pause()](xv6:kernel/sysproc.c#sys_pause), wakes at every tick and checks whether enough ticks have passed, so its sleep ends on a tick, as in the second problem above.

<Quiz id="q8" />

## Where the next chapter begins {#next}

In this chapter a program mostly called read, write or poll and then waited for the answer. [The kernel I/O subsystem](/the-kernel-io-subsystem) takes up the other side: blocking, nonblocking and asynchronous calls, and the buffering, caching, spooling and scheduling that the kernel performs between the application and the driver.

## Sources {#sources}

- A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, 10th edition, Chapter 12 (I/O Systems), for the bus structure, handshake, interrupt cycle, DMA steps, device characteristics and timers.
- NVM Express Base Specification; PCI Express Base Specification.
- Intel 64 and IA-32 Architectures Software Developer's Manual, Volume 3, for the interrupt descriptor table.
- Linux manual pages poll(2), ioctl(2), clock_getres(2), prctl(2) and io_submit(2).
