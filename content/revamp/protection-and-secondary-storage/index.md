---
title: "Memory Protection and Secondary Storage: Disks, Optical Media and RAID"
slug: "protection-and-secondary-storage"
date: "2026-12-13"
updated: "2026-12-13"
description: "How the hardware keeps programs in separate address spaces and lets them share a page safely, and how the storage below main memory works: magnetic disks, their controller and buffer, optical discs and tape."
tags: [computer-architecture, memory-protection, privileged-instructions, page-tables, hard-disk, disk-controller, optical-disk, cd-rom, magnetic-tape, raid, risc-v]
series: "Computer Organization and Architecture"
series_order: 33
teaches: [system-and-user-spaces, disk-controller-and-buffer, optical-disks, magnetic-tape]
mentions: [dual-mode, privileged-instructions, page-table-entry, page-table-base-register, tlb, asid, hdd-geometry, seek-rotation-transfer, manchester-encoding, ecc, dma, raid-levels, ssd]
prerequisites: [virtual-memory, memory-and-io-around-the-processor]
merged_from: []
---

The [virtual-memory chapter](/virtual-memory) built the machinery that turns a virtual address into a physical one: a page table per program, a TLB that remembers recent translations, and a page fault when a page has to come in from disk. This chapter finishes the memory system. Its first part shows how the same machinery keeps programs apart and lets them share a page safely. Its second part goes to the bottom of the hierarchy: the disk a page fault waits for, then optical discs and magnetic tape.

**Prerequisites:** [virtual memory](/virtual-memory) for page tables, page-table entries and the TLB, and [memory and I/O around the processor](/memory-and-io-around-the-processor) for interrupts and DMA. Addresses are in hexadecimal. The example machine uses 8 KB pages (0x2000 bytes, 13 offset bits) and 4-byte page-table entries; RISC-V's own page size, 4 KiB, comes up where it matters.

## System space and user spaces {#user-spaces}

Several programs sit in main memory at once, and each was written as if it had the whole address space to itself. The routines of the operating system live in a separate virtual address space, the **system space**. Every user program has its own **user space**, described by its own page table.

The memory management unit finds the current [page table](/virtual-memory#translation) through the **page-table base register**, which holds the table's starting address. Suppose program A's table starts at 0x600000 and program B's at 0x680000, and both programs use the virtual address 0x6004. With 8 KB pages, $0x6004 = 3 \times 0x2000 + 4$, so the address is page 3, offset 4.

- While A runs, the register holds 0x600000. Entry 3 of A's table (at 0x60000C) holds frame 0x51, so the physical address is $0x51 \times 0x2000 + 4 = 0xA2004$.
- While B runs, the register holds 0x680000. Entry 3 of B's table holds frame 0x19E, so the same virtual address goes to $0x19E \times 0x2000 + 4 = 0x33C004$.

![The virtual address 0x6004 splits into page 3 and offset 4. On the left, A runs: the base register holds 0x600000, entry 3 of A's page table holds frame 0x51, and the physical address is 0xA2004. On the right, B runs: the base register holds 0x680000, entry 3 of B's table holds frame 0x19E, and the physical address is 0x33C004.](figures/user-spaces.svg)

*Figure 1. One virtual address in two user spaces. Only the base register differs.*

So the operating system switches spaces by loading one register. Memory holds pages of many spaces at once, but the processor reaches only the space whose table the register names, and a program cannot form an address that lands in another program's frames.

[The TLB](/virtual-memory#tlb-consistency) needs care at such a switch, because its entries were filled from the old table. Either the operating system flushes the TLB when it changes the register, or each TLB entry carries an **address-space identifier** ([ASID](/paging-and-the-tlb#asid)) and a lookup hits only when the entry's ASID matches the running program's.

In RISC-V the page-table base register is the `satp` control and status register. It holds the physical page number of the root table, an ASID field and the translation mode (Sv32 on 32-bit machines, Sv39 or Sv48 on 64-bit ones). Pages are 4 KiB, so the same address 0x6004 would be page 6, offset 4 there; the idea of the example does not change.

> [!DEEPER] Going deeper
> Hamacher's picture puts the operating system in a separate virtual space. Most modern kernels instead map themselves into the upper part of every process's address space, using page-table entries that user mode may not touch (the U bit is clear in RISC-V, the U/S bit in x86). A system call then needs no change of table, which makes it cheaper. The protection still comes from the entries' permission bits and the processor's mode. After the Meltdown attack showed that a speculative read could leak kernel data through the cache, many kernels went back to two tables per process, a full one for the kernel and a reduced one for user mode, switched on every kernel entry and exit, which brings back the cost of a switch. MIPS32 takes a third route: the upper 2 GB of the address space (the segments kseg0, kseg1 and kseg2) are fixed by the architecture as kernel space, and a user-mode access there raises an address-error exception without consulting any table.

## Supervisor mode and privileged instructions {#privileged}

If a user program could load the base register, it could point the MMU at any table, including the operating system's, and the separation of the previous section would be worthless. The processor therefore runs in one of two modes, at least. The operating system runs in **supervisor mode**. User programs run in **user mode**.

Some instructions are **privileged**: they run only in supervisor mode. Loading the page-table base register is one of them; others turn interrupts on and off, start I/O directly or halt the processor. When a user program tries one, the processor does not execute it. It raises an [exception](/exceptions-and-long-latency-pipelines#exception-classes), switches to supervisor mode and jumps to the operating system's handler, which usually ends the program.

RISC-V has three privilege levels: machine mode (M) for firmware, supervisor mode (S) for the kernel and user mode (U). An attempt to read or write `satp` from U-mode raises an **illegal-instruction exception** (cause 2 in `scause`). In MIPS32 the mode is a bit of the Status register in coprocessor 0, and a user-mode `mtc0` raises a coprocessor-unusable exception. Classic MIPS has no hardware page-table walker (Release 5 added an optional one): the TLB is refilled by an operating-system handler, and the current space is selected by the ASID in the EntryHi register rather than by a base register, but the rule is the same, since only the kernel may write those registers. The [operating-systems view of dual-mode operation](/why-os#dual-mode) covers how the kernel uses the two modes for system calls and timer interrupts.

The program below tries the x86-64 version of the forbidden instruction, reading the base register CR3, from an ordinary user program. Linux turns the processor's exception into a signal, and the program catches the signal so it can report what happened.

```c title="priv.c"
#define _POSIX_C_SOURCE 200809L
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>

static sigjmp_buf env;
static volatile sig_atomic_t caught;
static unsigned long base;
static void on_trap(int sig) { caught = sig; siglongjmp(env, 1); }

int main(void)
{
    signal(SIGSEGV, on_trap);
    signal(SIGILL, on_trap);
    puts("user mode: read the page-table base register CR3");
    fflush(stdout);
    if (sigsetjmp(env, 1) == 0)
        __asm__ volatile("mov %%cr3, %0" : "=r"(base));  /* x86-64 */
    if (caught)
        printf("trap: %s, the instruction did not run\n",
               caught == SIGSEGV ? "SIGSEGV" : "SIGILL");
    else
        printf("got %#lx\n", base);
    return 0;
}
```

> [!REALRUN] On a real machine
> On an x86-64 Linux machine, compiled with gcc and with clang, the read of CR3 traps:
>
> ```text output-of="priv.c"
> user mode: read the page-table base register CR3
> trap: SIGSEGV, the instruction did not run
> ```
>
> x86 reports a privileged instruction in user mode as a general-protection fault, which Linux delivers as SIGSEGV. The same program with `csrr` reading `satp`, built for 64-bit RISC-V Linux and run in the QEMU user-mode emulator, prints `trap: SIGILL`: the illegal-instruction exception becomes SIGILL.

<Quiz id="q1" />

## Sharing a page with different permissions {#shared-page}

Separation is the default, but programs sometimes need to share: two programs running the same library code, or a producer and a consumer exchanging data. The operating system shares a page by putting the same frame number into an entry of each program's table.

Each [page-table entry](/virtual-memory#pte) carries, besides the valid bit and the frame number, **access-control bits** that say what the program may do with the page: read and write, or read only. The bits belong to the entry, so the same frame can be writable through one table and read-only through another.

Take a page that the operating system lets A and B share, A with read and write access and B with read access only. For A it is page 8, for B page 2, and both entries hold frame 0x77, which starts at $0x77 \times 0x2000 = 0xEE000$.

- A reads 0x10010, which is page 8, offset 0x10. The physical address is $0xEE000 + 0x10 = 0xEE010$.
- B reads 0x4010, which is page 2, offset 0x10. The physical address is again 0xEE010, the same byte.
- B now writes to 0x4010. Its entry allows reading only, so the MMU raises an exception and the write does not happen. A can write the same byte through its own entry.

![On the left, A uses 0x10010, page 8 offset 0x10; entry 8 of A's table holds frame 0x77 with read and write allowed, and A's store is allowed. On the right, B uses 0x4010, page 2 offset 0x10; entry 2 of B's table holds frame 0x77 with read only, and B's store raises an exception. Both arrows reach the frame that starts at 0xEE000 and the byte 0xEE010.](figures/shared-page.svg)

*Figure 2. A shared page: one frame, two entries, two permissions.*

[RISC-V's page-table entry](/virtual-memory#riscv-pte) has separate R, W and X bits for read, write and execute, and a U bit that marks a page user-accessible. A store to a page whose W bit is clear raises a **store page fault** (cause 15); a load from a page without R raises a [load page fault](/virtual-memory#page-fault) (cause 13). The two spaces of the example replay in Arkitek's virtual-memory lab with 8 KB pages: in A's space the store to 0x10010 goes through, and in B's space the load of 0x4010 reaches 0xEE010 while the store faults.

<ArkitekReplay input="verify/arkitek/space-a.json" label="Replay A's space in Arkitek" />

<ArkitekReplay input="verify/arkitek/space-b.json" label="Replay B's space in Arkitek" />

On Linux a program can ask for exactly this arrangement inside one process. The program below creates a page-sized memory object, which stands for one frame, and maps it twice: once readable and writable (A's view), once read-only (B's view). The kernel makes two page-table entries that point to the same frame with different permission bits.

```c title="shared.c"
#define _GNU_SOURCE
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
static sigjmp_buf env;
static volatile sig_atomic_t faulted;
static void on_fault(int sig) { (void)sig; faulted = 1; siglongjmp(env, 1); }

int main(void)
{
    long page = sysconf(_SC_PAGESIZE);
    int fd = memfd_create("frame", 0);          /* stands for one frame */
    if (fd < 0 || ftruncate(fd, page) != 0) return 1;
    char *a = mmap(NULL, page, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    char *b = mmap(NULL, page, PROT_READ, MAP_SHARED, fd, 0);
    if (a == MAP_FAILED || b == MAP_FAILED || a == b) return 1;
    a[0x10] = 'A';                                /* A's view: read/write */
    printf("A wrote 'A', B reads '%c'\n", b[0x10]); /* B's view: read only */
    signal(SIGSEGV, on_fault);
    if (sigsetjmp(env, 1) == 0) b[0x10] = 'B';
    printf("B's write %s, byte %c\n", faulted ? "faulted" : "worked", a[0x10]);
    return 0;
}
```

```text output-of="shared.c"
A wrote 'A', B reads 'A'
B's write faulted, byte A
```

The byte A wrote is visible through B's view, so both views reach one frame. B's write faulted and left the byte unchanged, so the permission is a property of the view.

<Quiz id="q2" />

> [!ARKITEK] Practice in Arkitek
> - [Protection and shared pages](arkitek:topic/vm-protect) steps two processes through user and supervisor pages, a shared read-only code frame and a store into code that is refused.
> - [Protection and the page fault](arkitek:lesson/m18-protect) walks through which permission bit refuses each kind of access, then follows a page fault from the trap to the retried instruction.
> - [Writing into code](arkitek:exercise/m18-x-protect) asks what a user program's store into its own read-only code page leads to.

## Secondary storage below main memory {#secondary}

The [memory hierarchy](/memory-and-io-around-the-processor#hierarchy) runs from registers through the static-RAM caches to the dynamic-RAM main memory. Each level down is larger and cheaper per bit, and slower. Semiconductor memory costs too much per bit to hold everything a computer stores, so the bulk of it goes on **secondary storage**: magnetic disks, optical discs and magnetic tape. Their cost per bit is far lower, and their access times are measured in milliseconds rather than nanoseconds.

The rest of this chapter takes the three in turn from the device's point of view. Disk scheduling, solid-state drives and the RAID levels are covered in [the storage chapter](/storage) and in [disk management and RAID](/disk-management-swap-space-and-raid#raid); this chapter recaps only what the hardware view needs.

## Recording bits on a magnetic surface {#recording}

A hard disk has one or more **platters** on a common **spindle** that turns at constant speed. Each platter carries a thin magnetic film on both sides, and each surface has its own **read/write head**. All the heads sit on one comb-like arm that moves them radially, so they move together. [Inside a hard disk](/storage#hdd-geometry) draws the mechanics.

The head is a small magnetic yoke wound with a coil, with a narrow air gap facing the film. To write, the drive sends current pulses through the coil, and the field in the gap magnetizes the film passing beneath it in one direction or the other. To read, the same head is used: the moving film induces a voltage in the coil. The voltage appears only when the magnetization *changes*. A long stretch magnetized in one direction passes the head and produces no signal at all.

That has a consequence for encoding. Take the bits 1 0 1 1 0 0 1 and the plain scheme, one magnetic state for 1 and the other for 0, held for the whole bit time (called **NRZ**, non-return to zero). A pulse appears only where neighbouring bits differ. Between 1 1 or 0 0 nothing happens, so the reader cannot tell one bit from two by the signal alone; it must count bit times with a **clock**. Early drives recorded the clock on a separate track. Today's codes combine clock and data, and the simplest is **phase encoding**, also called **Manchester encoding**: the magnetization changes in the middle of every bit, upwards for a 1 and downwards for a 0 in our convention. The change in the middle of each bit is the clock.

![The bits 1 0 1 1 0 0 1 recorded two ways. The plain NRZ waveform is high for 1 and low for 0 and changes only 4 times. The phase-encoded waveform rises in the middle of each 1 and falls in the middle of each 0, and also changes at the boundary between two equal bits, 9 changes in all. Dots mark every change.](figures/encoding.svg)

*Figure 3. Plain recording and phase encoding of the same 7 bits. Only the dots produce a signal.*

The program below builds both waveforms as half-bit levels and counts their changes.

<details><summary>Full program</summary>

```c title="manchester.c"
#include <stdio.h>

int main(void)
{
    const int bits[] = {1, 0, 1, 1, 0, 0, 1};
    enum { N = sizeof bits / sizeof bits[0] };
    int nrz[2 * N], man[2 * N];
    for (int i = 0; i < N; i++) {
        nrz[2 * i] = nrz[2 * i + 1] = bits[i];  /* level for the whole bit */
        man[2 * i] = !bits[i];                  /* 1: low then high */
        man[2 * i + 1] = bits[i];               /* 0: high then low */
    }
    int tn = 0, tm = 0;
    for (int k = 1; k < 2 * N; k++) {
        tn += nrz[k] != nrz[k - 1];
        tm += man[k] != man[k - 1];
    }
    printf("half-bit levels\n  NRZ        ");
    for (int k = 0; k < 2 * N; k++) printf("%d", nrz[k]);
    printf("\n  Manchester ");
    for (int k = 0; k < 2 * N; k++) printf("%d", man[k]);
    printf("\ntransitions: NRZ %d, Manchester %d\n", tn, tm);
    return 0;
}
```

</details>

```text output-of="manchester.c"
half-bit levels
  NRZ        11001111000011
  Manchester 01100101101001
transitions: NRZ 4, Manchester 9
```

Phase encoding pays for its built-in clock with space. A bit can need two changes, one at its boundary and one in its middle, and the film can hold only so many changes per millimetre, so each bit needs more room than in NRZ. Real drives use denser run-length-limited codes, which guarantee a change often enough to keep the clock without one in every bit; they are beyond this chapter.

<Quiz id="q3" />

## Disk, drive and controller {#disk-system}

The spinning platters drag air with them, and the air pressure lifts the head off the surface while a spring pushes it back. The two balance, so the head **flies** at a tiny, steady height. The closer the head, the smaller each magnetized spot can be, so flying height sets the density. Most drives use **Winchester technology**: the platters and heads are sealed in a filtered enclosure. With no dust inside, the heads can fly closer, data can be packed more densely, and the surface is safer. A head that does touch the surface (a **head crash**) scrapes the film off and destroys the data there.

A disk system has three parts.

- The **disk** is the stack of platters.
- The **disk drive** is the mechanism: the motor that spins the disk, the arm that moves the heads, and the electronics that read and write.
- The **disk controller** connects the drive to the computer and controls the whole system. Its work is the subject of [a later section](#controller).

## Tracks, sectors and formatting {#organization}

Each surface is divided into concentric **tracks**, and each track into **sectors**. The tracks at the same radius on all surfaces form a **cylinder**, and all of them can be read without moving the arm. A disk address names the surface, the track and the sector, and every read or write starts at a sector boundary.

A sector on the surface holds more than its data:

1. a **header** that identifies the sector, so the controller can check it has found the right one;
2. the data, 512 bytes or more (4096 on newer drives);
3. **ECC** bits, an error-correcting code computed from the data, which lets the controller detect and correct errors when it reads;
4. a small **gap** before the next sector.

**Formatting** writes the headers, the ECC fields and the gaps, so the capacity after formatting, the space left for data, is the real capacity. Formatting also finds bad sectors and takes them out of use.

The simple picture gives every track the same number of sectors. Real drives put more sectors on the longer outer tracks, in [zones](/storage#zones), and present the disk to the operating system as a numbered array of [logical blocks](/storage#lba); the examples here keep one count per track.

**Problem.** A disk has 6 platters, both sides used, 50,000 tracks per surface, 1000 sectors per track and 512 bytes per sector. What is its capacity, and how many bits does an address of the form (surface, track, sector) need?

> [!SOLUTION] Show solution
>
> 1. Six platters with two sides give 12 surfaces, and 50,000 tracks per surface give 50,000 cylinders.
> 2. The capacity is
>
>    $$
>    \begin{aligned}
>    &12 \times 50000 \times 1000 \times 512\\
>    &= 307{,}200{,}000{,}000\ \text{bytes},
>    \end{aligned}
>    $$
>
>    about 307 GB.
> 3. The surface field must hold 12 values. $2^3 = 8$ is too few and $2^4 = 16$ is enough, so it needs 4 bits.
> 4. The track field must hold 50,000 values. $2^{15} = 32768$ is too few, so it needs 16 bits ($2^{16} = 65536$).
> 5. The sector field must hold 1000 values, and $2^{10} = 1024$, so 10 bits.
> 6. In total $4 + 16 + 10 = 30$ bits, which fits in a 32-bit word.

## Access time: seek, rotation and transfer {#access-time}

Once the controller has an address, two delays come before any data moves. The **seek time** moves the head to the right track; it depends on where the head is now, and the average is 5 to 8 ms on typical drives. Then comes the **rotational delay**, or latency: waiting for the sector to come round under the head. The sector can be anywhere from zero to one full revolution away, so on average the wait is half a revolution. Seek time plus rotational delay is the **disk access time**. Then the **transfer** itself takes as long as the sectors need to pass under the head.

A disk turning at $r$ revolutions per minute makes one revolution in $60/r$ seconds. The [storage chapter](/storage#access-time) derives the three terms and their usual pitfalls; here they are applied to one drive.

**The running example.** The disk of the previous problem turns at 7200 rpm and has an average seek of 6.5 ms. A program reads 4 KB, that is 8 sectors, from a random place.

1. One revolution takes $60/7200$ s $= 8.333$ ms, so the disk makes 120 revolutions a second.
2. The average rotational delay is half a revolution, 4.167 ms.
3. The 8 sectors are 8 of the 1000 on the track, so the transfer takes $\frac{8}{1000} \times 8.333 = 0.067$ ms.
4. The total is

   $$
   6.5 + 4.167 + 0.067 = 10.73\ \text{ms}.
   $$

The transfer can be checked through the rate. A track holds $1000 \times 512 = 512000$ bytes, and 120 tracks pass the head each second, so the head reads 61.44 MB/s (MB here is $10^6$ bytes). At that rate 4096 bytes take 0.067 ms, as before.

![Two bars on one time scale. Top, a random 4 KB read of 10.73 ms: seek 6.5 ms, rotation 4.167 ms and a sliver of transfer, 0.067 ms. Bottom, the average when 75 percent of reads need no seek, 5.86 ms: seek 1.625 ms on average, rotation 4.167 ms and transfer 0.067 ms.](figures/access-time.svg)

*Figure 4. Where the time of a 4 KB read goes, for a random read and when most reads stay on the same cylinder.*

Seek and rotation together take 10.667 ms, 99.4 percent of the total; the access time is 160 times the transfer time. Divided by the whole 10.73 ms, the 4096 bytes come out at only 0.38 MB/s, although the head reads at 61.44 MB/s. A larger transfer spreads the access time over more bytes. Reading a whole track costs $6.5 + 4.167 + 8.333 = 19$ ms and delivers 26.9 MB/s. This is why the operating system orders requests to keep the head near its data ([disk scheduling](/storage#disk-scheduling)) and why pages are large enough to amortize a disk access.

The program below computes the running example's numbers, including two that come next.

```c title="disk.c"
#include <stdio.h>

int main(void)
{
    const double surfaces = 12, tracks = 50000, sectors = 1000, bytes = 512;
    const double rpm = 7200, seek_ms = 6.5;
    double rot_ms = 60000.0 / rpm;                 /* one revolution */
    double track_bytes = sectors * bytes;
    double rate = track_bytes / (rot_ms / 1000);   /* bytes per second */
    double xfer_ms = 8 / sectors * rot_ms;         /* 4 KB = 8 sectors */
    double random_ms = seek_ms + rot_ms / 2 + xfer_ms;
    double near_ms = 0.75 * (rot_ms / 2)
                   + 0.25 * (seek_ms + rot_ms / 2) + xfer_ms;
    double buffer_ms = 0.4 * (4096 / 600e6 * 1000) + 0.6 * random_ms;

    printf("capacity          %.0f B\n", surfaces * tracks * sectors * bytes);
    printf("one revolution    %.3f ms\n", rot_ms);
    printf("transfer rate     %.2f MB/s\n", rate / 1e6);
    printf("random 4 KB read  %.2f ms, %.2f MB/s useful\n",
           random_ms, 4096 / random_ms / 1000);
    printf("whole track       %.2f ms\n", seek_ms + rot_ms / 2 + rot_ms);
    printf("75%% same cylinder %.2f ms\n", near_ms);
    printf("40%% buffer hits   %.2f ms\n", buffer_ms);
    return 0;
}
```

```text output-of="disk.c"
capacity          307200000000 B
one revolution    8.333 ms
transfer rate     61.44 MB/s
random 4 KB read  10.73 ms, 0.38 MB/s useful
whole track       19.00 ms
75% same cylinder 5.86 ms
40% buffer hits   6.44 ms
```

> [!DEEPER] Going deeper
> The 19 ms for a whole track assumes the read must start at the track's first sector. Many drives read a whole track starting with whichever sector arrives first (a zero-latency or read-on-arrival read), because the sectors can be put in order in the buffer. The rotational delay then disappears and the track costs $6.5 + 8.333 = 14.83$ ms, or 34.5 MB/s. For a single sector the trick saves nothing, since the wanted sector still has to come round.

**Problem.** This is the kind of question Hamacher's Example 8.6 asks, with the running example's numbers. The same disk serves a long sequence of 4 KB reads. In 75 percent of them the next block lies on the same cylinder, so no seek is needed. What is the average time per read, and how much faster is it than random reads?

> [!SOLUTION] Show solution
>
> 1. On the same cylinder only the rotational delay is paid, 4.167 ms.
> 2. In the other 25 percent the read pays seek and rotation, $6.5 + 4.167 = 10.667$ ms.
> 3. Every read also transfers its 8 sectors, so the transfer is added once:
>
>    $$
>    \begin{aligned}
>    &0.75 \times 4.167 + 0.25 \times 10.667\\
>    &\quad + 0.067\\
>    &= 3.125 + 2.667 + 0.067\\
>    &= 5.86\ \text{ms}.
>    \end{aligned}
>    $$
>
> 4. Compared with the random case, $10.73 / 5.86 = 1.83$ times faster.
> 5. Access still takes 5.792 of the 5.86 ms, 98.9 percent. The largest part is now the rotational delay, which staying on the cylinder does not remove.

<Quiz id="q4" />

## The data buffer {#data-buffer}

The disk connects to the computer through a standard interconnect such as **SATA** (Serial ATA) or **SCSI** (Small Computer System Interface). Data comes off a track at the speed set by rotation, but the interconnect is usually faster; a SATA link moves up to 600 MB/s. The disk unit therefore contains a semiconductor **data buffer**, a few megabytes in the textbook's era and tens to hundreds of megabytes on current drives. Data read from the track goes into the buffer first and then crosses the interconnect at its full speed.

The buffer also works as a **cache** for the disk. If the requested data is already in the buffer, it reaches main memory in microseconds with no mechanical delay. Because of spatial locality, the controller reads ahead: having positioned the head, it keeps reading the following sectors, often the rest of the track, in the hope that they are asked for next.

**Problem.** The disk of the running example sits on a 600 MB/s SATA link, and 40 percent of its 4 KB reads find their data in the buffer. A hit costs only the transfer over the link; a miss costs the full random read of 10.73 ms. What is the average time per read?

> [!SOLUTION] Show solution
>
> 1. A hit moves 4096 bytes at $600 \times 10^6$ bytes/s:
>
>    $$
>    \frac{4096}{600 \times 10^{6}}\ \text{s} = 6.83\ \mu\text{s}.
>    $$
>
> 2. Weight hit and miss by their rates, as for a cache:
>
>    $$
>    \begin{aligned}
>    &0.4 \times 0.00683 + 0.6 \times 10.73\\
>    &= 0.0027 + 6.44 \approx 6.44\ \text{ms}.
>    \end{aligned}
>    $$
>
> 3. The hits contribute almost nothing. The average is set by the miss rate, so raising the hit rate is what helps, the same lesson as the [average memory access time](/caching-and-performance-of-cpus#hit-rate-and-penalty) of a cache.

<Quiz id="q5" />

## The disk controller {#controller}

The controller sits between the drive and the computer. To the operating system it looks like any I/O interface: a set of registers that software loads. Three of them describe a transfer.

- **Main memory address**: the address of the first byte of the block in memory.
- **Disk address**: the location of the first sector on the disk.
- **Word count**: the number of words to transfer.

The operating system loads these registers and starts the transfer. The controller then moves the data between its buffer and main memory by **DMA**, direct memory access, without the processor copying each word, and raises an interrupt when it is done; [DMA and interrupts](/memory-and-io-around-the-processor#dma) were introduced with the I/O system.

The disk address the operating system gives is *logical*. The controller maps it to a physical sector, and when a sector goes bad it quietly substitutes one of a pool of **spare sectors**, so the operating system keeps seeing an unbroken range of addresses. [Bad-block sparing and slipping](/disk-management-swap-space-and-raid#bad-blocks) shows the operating system's side.

On the drive side, the controller has four jobs.

1. **Seek**: move the head to the track of the requested sector.
2. **Read**: assemble the serial bits from the head into words and place them in the buffer, as many as the word count says.
3. **Write**: the same control, with data flowing the other way.
4. **Error checking**: compute the ECC of the data just read and compare it with the ECC stored on the disk. If they differ and the error is correctable, correct it; if not, report the failure to the operating system with an interrupt.

## Floppy disks and RAID {#raid}

The **floppy disk** was a flexible plastic diskette in a protective envelope. It was cheap and portable, but small, slow and less reliable than a hard disk, and CDs, DVDs and flash cards replaced it.

However good one disk gets, its access time stays in milliseconds, because it is mechanical. In 1988 researchers at Berkeley proposed **RAID**, a redundant array of inexpensive disks, which makes several disks work in parallel and look like one.

- **RAID 0** stripes a file across the disks: consecutive pieces go to different disks, and all of them transfer at once. Four disks like the running example's deliver $4 \times 61.44 = 245.76$ MB/s on a large transfer. The seek and the rotational delay do not shrink, so a single small read still takes about 10.73 ms.
- **RAID 1** keeps the same data on two disks, called mirrors, so either can fail without loss.
- The higher levels store parity instead of a full copy. Their layouts, the small-write penalty and rebuilds are worked through in [RAID: many disks, one reliable store](/disk-management-swap-space-and-raid#raid).

<Quiz id="q6" />

## Optical disks {#optical}

A **CD** (compact disc) is a disc of clear **polycarbonate** plastic, which makes up most of its 1.2 mm thickness. On top lies a thin reflecting layer of aluminium, then a protective acrylic layer, then the label. The data is a pattern of tiny **pits** pressed into the polycarbonate; the flat areas between pits are **lands**.

A laser shines up from below, through the plastic, and the aluminium reflects it to a detector. Seen from the laser, a pit is a bump that stands a quarter wavelength closer. The spot is wider than a pit, so over a pit part of the light reflects from the pit and part from the land beside it; the two travel half a wavelength apart and partly cancel, and a pit returns dim light while a land returns bright light. Each change between dim and bright, at a pit edge, is read as a 1 and a stretch without a change as 0s, which recalls the magnetic head that senses only changes.

![Top, a CD in cross-section: label, acrylic, a thin aluminium layer and the thick polycarbonate base, 1.2 mm in all; a pit is a dip in the polycarbonate that the laser below sees as a bump. Three laser beams come up from below: on a land the reflection is bright, on a pit it is dim because the reflections from pit and land partly cancel, and at a pit edge the change from one to the other is read as a 1. Bottom, a CD-ROM Mode 1 sector of 2352 bytes: 16 bytes of header, 2048 data bytes and 288 bytes of error detection and correction.](figures/optical.svg)

*Figure 5. A CD in cross-section and the layout of a CD-ROM Mode 1 sector.*

The pattern of edges is not the data itself. Each data byte is recorded as a 14-bit code (eight-to-fourteen modulation), chosen so that edges are never too close together for the optics and never so far apart that the reader loses its clock. Errors are corrected by separate codes: an interleaved Reed-Solomon code that every CD uses, which repairs the bursts a scratch causes, and in a CD-ROM a further layer inside each sector.

A CD has a single **spiral** track. Each 360-degree turn of the spiral is called a track; the turns are 1.6 µm apart, there are more than 15,000 of them, and the unrolled spiral is over 5 km long. The data is in sectors. A CD-ROM **Mode 1** sector is 2352 bytes: a 16-byte header (synchronization and the sector's address), 2048 bytes of data, and 288 bytes for error detection and correction. Outer turns are longer and hold more sectors.

The original drive, called **1X**, reads 75 sectors per second, $75 \times 2048 = 153600$ bytes per second, which is 150 KB/s with KB $= 1024$ bytes. A 48X drive reads 48 times as fast. Even so, an optical disc is much slower than a hard disk: a seek takes around 100 ms (several hundred on early drives), and the rate is a few megabytes per second. A CD is small, cheap and removable, which made it the standard way to distribute software, games and music for many years.

**Problem.** A file fills 36,000 Mode 1 sectors. How many bytes of data does it hold, how much of the disc does it occupy, and how long does a 48X drive take to read it? What does the familiar 650 MB of a 74-minute CD correspond to?

> [!SOLUTION] Show solution
>
> 1. Data: $36000 \times 2048 = 73{,}728{,}000$ bytes.
> 2. On the disc: $36000 \times 2352 = 84{,}672{,}000$ bytes. Data is $2048/2352 = 87.1$ percent of each sector.
> 3. A 48X drive reads $48 \times 75 = 3600$ sectors per second, so the file takes $36000 / 3600 = 10$ s. At 1X it would take 480 s, 8 minutes.
> 4. A 74-minute disc holds
>
>    $$
>    74 \times 60 \times 75 = 333000\ \text{sectors},
>    $$
>
>    and $333000 \times 2048 = 681{,}984{,}000$ bytes. In units of $2^{20}$ bytes that is 650.4 MB, the figure printed on the box.

### CD-R, CD-RW and DVD {#recordable}

A **CD-ROM** is made by pressing: a master disc gives a mould, and the mould stamps out copies. This pays only for many identical copies.

A **CD-R** can be written once by the user. Instead of pits it has a layer of organic dye; the writing laser burns spots into the dye that reflect less light. The change cannot be undone, so the data is permanent.

A **CD-RW** uses a metal alloy that can be in two states. Heated above its melting point, about 500 °C, and cooled quickly, it becomes **amorphous** and absorbs light, which plays the part of a pit. Held at about 200 °C for a while, it returns to the **crystalline** state, which reflects and plays the part of a land, and that is how the disc is erased. The laser therefore has three power levels: high to write, middle to erase and low to read.

The **DVD** (1996) has the size of a CD but packs the data tighter. A red laser of 635 nm wavelength lets pits be as short as 0.4 µm and turns of the spiral lie 0.74 µm apart, which gives a single-sided, single-layer disc 4.7 GB. Two layers, read by refocusing the laser, give 8.5 GB (DVD-9); two sides give 9.4 GB (DVD-10); both together give 17 GB (DVD-18). Blu-ray later pushed the same idea further with a blue-violet laser.

<Quiz id="q7" />

## Magnetic tape {#tape}

**Magnetic tape** uses the same recording principle as the disk, on a magnetic film coated onto a thin plastic tape. In the classic open-reel format the tape has 7 or 9 tracks across its width, each with its own head, so the bits of one character are written side by side in one column across the tape.

One of the bits is a **parity** bit. With even parity it makes the number of 1s in the column even. The character A is 0100 0001 in ASCII, with two 1s, so its parity bit is 0; C is 0100 0011, with three 1s, so its parity bit is 1. A column with an odd count on reading shows that a bit was lost.

Data is grouped into **records** separated by **record gaps**, and a **file mark** identifies the start of a file. The tape can start and stop only in a gap, and the gap is long enough for the tape to come to full speed before the next record arrives. Access is therefore **sequential**: reaching a record means winding past everything before it.

Hamacher describes backup cartridges holding 8 mm video tape with 2 to 5 GB at a few hundred KB/s. Those numbers are long out of date. Tape is still the cheapest medium per bit for archives and backups that are rarely read: an LTO-9 cartridge holds 18 TB uncompressed and streams at about 400 MB/s, but finding a file on it can still take a minute or more of winding.

<Quiz id="q8" />

## Disk, optical disc and tape side by side {#comparison}

| | access | rate | typical use |
|---|---|---|---|
| hard disk | seek 5 to 8 ms | tens to hundreds of MB/s | online storage |
| CD and DVD | seek of about 100 ms | a few MB/s | distribution |
| tape | sequential, seconds to minutes | high once streaming | backup and archive |

Hamacher closes with magnetic disks as the main secondary storage and flash memory beginning to compete. That competition is now settled for most computers: laptops, phones and most servers' boot and working storage use solid-state drives, which have no seek and no rotation ([solid-state drives and flash](/storage#ssd)). Hard disks keep the bulk, cheap-per-byte tier of data centres, and tape keeps the archive.

## Practice problems {#practice}

**Problem 1.** A disk has 4 surfaces, 2000 tracks per surface and 500 sectors of 512 bytes per track. What is its capacity, and how many bits does each field of a (surface, track, sector) address need?

> [!SOLUTION] Show solution
>
> 1. The capacity is $4 \times 2000 \times 500 \times 512 = 2{,}048{,}000{,}000$ bytes, about 2.05 GB.
> 2. Surface: 4 values need 2 bits.
> 3. Track: $2^{10} = 1024 < 2000 \le 2048 = 2^{11}$, so 11 bits.
> 4. Sector: $2^{8} = 256 < 500 \le 512 = 2^{9}$, so 9 bits.
> 5. In total $2 + 11 + 9 = 22$ bits.

**Problem 2.** A RISC-V machine with Sv32 translation (4 KiB pages) runs program A of the first section. A's code uses the virtual address 0x6004. Which page and offset is that, and what must the kernel change when it switches from A to B?

> [!SOLUTION] Show solution
>
> 1. With 12 offset bits, $0x6004 = 6 \times 0x1000 + 4$: page 6, offset 4.
> 2. To switch spaces the kernel writes `satp` with the root page number of B's table. If the processor tags TLB entries with B's ASID, the old entries can stay; otherwise the kernel flushes the TLB (`sfence.vma`) so that no translation of A's survives.
> 3. Both steps are privileged, which is why only the kernel can make them.

**Problem 3.** Why does a drive with read-ahead into its buffer help a program that reads a file sequentially, but not one that reads random 4 KB blocks?

> [!SOLUTION] Show solution
>
> 1. After positioning the head for one block, the drive keeps reading the following sectors into its buffer at no extra positioning cost.
> 2. A sequential reader asks for those sectors next, so its requests hit in the buffer and take microseconds.
> 3. A random reader's next block is almost never among them, so every request still pays a seek and a rotational delay of about 10.7 ms on the running example's disk.

The next chapter, [a cache for a given workload](/design-a-cache-for-a-workload), returns to the top of the hierarchy and puts the memory-system chapters to work in a design study.
